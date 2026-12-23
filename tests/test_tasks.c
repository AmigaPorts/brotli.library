/* Several processes with 4 KB of stack that open the library, pack for the first time
 * and unpack, all at once. Then both libraries must be free to go. */
#include <stdio.h>
#include <string.h>
#include <dos/dostags.h>
#include <exec/execbase.h>
#include <exec/memory.h>
#include <proto/dos.h>
#include <proto/exec.h>
#include <proto/brotli.h>

#define TASKS  4
#define ROUNDS 6
#define SIZE   20000UL

struct Library *BrotliBase;            /* the same for all of them */
static struct Task *parent;
static volatile ULONG started, done, good;

static int one(UBYTE *mem, int id, int round)
{
    UBYTE *in = mem, *packed = mem + SIZE, *out = mem + 2 * SIZE + 1000;
    size_t n = SIZE + 1000, d = SIZE, i;
    int ok;
    struct Library *lib;
    for (i = 0; i < SIZE; i++) in[i] = "the amiga workbench "[(i * (id + 3) >> 2) % 20] + (i % 97 == (size_t)id);
    lib = OpenLibrary((CONST_STRPTR)"brotli.library", 1);
    if (!lib) return 0;
    BrotliBase = lib;
    ok = BrotliEncoderCompress((id * 3 + round) % 10, 16, BROTLI_MODE_GENERIC, SIZE, in, &n, packed) &&
         n < SIZE / 2 && BrotliDecoderDecompress(n, packed, &d, out) == BROTLI_DECODER_RESULT_SUCCESS &&
         d == SIZE && !memcmp(in, out, SIZE);
    CloseLibrary(lib);
    return ok;
}

static void child(void)
{
    UBYTE *mem = AllocMem(3 * SIZE + 1000, MEMF_ANY);
    int id, round, ok = mem != NULL;
    Forbid(); id = started++; Permit();
    for (round = 0; round < ROUNDS && ok; round++) ok = one(mem, id, round);
    /* In quick succession, so that one opens the packer while another closes it. */
    for (round = 0; round < 200 && ok; round++) {
        struct Library *lib = OpenLibrary((CONST_STRPTR)"brotli.library", 1);
        if (!lib) { ok = 0; break; }
        BrotliBase = lib;
        ok = BrotliEncoderVersion() != 0;
        CloseLibrary(lib);
        if (round % 16 == id) Delay(1);
    }
    if (mem) FreeMem(mem, 3 * SIZE + 1000);
    Forbid();                          /* until this process has ended */
    good += ok;
    done++;
    Signal(parent, SIGBREAKF_CTRL_F);
}

static struct Library *loaded(const char *name)
{
    struct Library *lib;
    Forbid();
    lib = (struct Library *)FindName(&SysBase->LibList, (CONST_STRPTR)name);
    Permit();
    return lib;
}

int main(void)
{
    static const char *const names[] = { "brotli.library", "brotlienc.library" };
    int i, n = 0, left = 0;
    parent = FindTask(NULL);
    /* Loaded first: volamos before 0.28 can load a library twice if two tasks open it at
     * once. The packer is still opened by all of them together. */
    BrotliBase = OpenLibrary((CONST_STRPTR)"brotli.library", 1);
    if (!BrotliBase) { printf("FAIL: no brotli.library\n"); return 20; }
    CloseLibrary(BrotliBase);
    for (i = 0; i < TASKS; i++)
        n += CreateNewProcTags(NP_Entry, (ULONG)child, NP_StackSize, 4096, NP_Name, (ULONG)"brotli test",
                               TAG_DONE) != NULL;
    while ((int)done < n) Wait(SIGBREAKF_CTRL_F);
    for (i = 0; i < 2; i++) {
        struct Library *lib = loaded(names[i]);
        if (lib && lib->lib_OpenCnt) { printf("FAIL: %s is still open\n", names[i]); left++; }
    }
    /* What exec does when memory runs out. */
    { APTR p = AllocMem(0x7FFFFFF0, MEMF_ANY); if (p) FreeMem(p, 0x7FFFFFF0); }
    for (i = 0; i < 2; i++)
        if (loaded(names[i])) printf("%s stayed in memory\n", names[i]);
    printf("tasks: %d of %d ok\n", (int)good, TASKS);
    return good == TASKS && !left ? 0 : 20;
}
