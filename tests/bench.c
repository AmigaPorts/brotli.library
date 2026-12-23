/* Times brotli.library on emulated and real
 * Amigas (Kickstart 2.0 up). bench.dat must be in the current directory.
 *   bench [LIBRARY] [CACHES] [QUICK]
 * LIBRARY is another file than brotli.library. CACHES turns the CPU's caches on
 * for the run, for a machine started without SetPatch. QUICK leaves out
 * quality 5.
 * Ctrl-C stops it. release/BENCH.txt is the guide for users, and tools/bench.py
 * runs this in emulators and reads its output. */
#include <string.h>
#include <exec/execbase.h>
#include <exec/memory.h>
#include <devices/timer.h>
#include <dos/dos.h>
#include <proto/dos.h>
#include <proto/exec.h>
#include <proto/brotli.h>
#include <proto/timer.h>

#define CHUNK (128UL * 1024)

extern struct ExecBase *SysBase;
struct Library *BrotliBase;
struct Device *TimerBase;

static const int qualities[] = { 0, 1, 2, 5 };
#define QUALITIES (sizeof qualities / sizeof *qualities)

/* dos.library's output: printf() would need the maths libraries. Every number
 * is a longword. */
#define say(fmt, ...) do { LONG a_[] = { __VA_ARGS__ }; \
    VPrintf((CONST_STRPTR)(fmt), a_); Flush(Output()); } while (0)

typedef unsigned long long ticks;

static ULONG rate;                  /* E-clock ticks in a second */
static ticks now(void)
{
    struct EClockVal e;
    rate = ReadEClock(&e);
    return (ticks)e.ev_hi << 32 | e.ev_lo;
}

static int stopped(void)
{
    static int stop;
    if (!stop && (SetSignal(0, SIGBREAKF_CTRL_C) & SIGBREAKF_CTRL_C)) {
        say("*** stopped\n", 0);
        stop = 1;
    }
    return stop;
}

/* movec cacr,d0; rte. Supervisor() calls it. The bits differ between CPUs. */
static const UWORD read_cacr[] = { 0x4E7A, 0x0002, 0x4E73 };

/* Whether the CPU's own library is there, and the data cache in copyback mode:
 * on a 68040 or 68060 the speeds depend on both. The cache can still be
 * write-through for some addresses, if the MMU tables say so. */
static void say_cpu(void)
{
    static const char *const names[] = { "68060.library", "68040.library", "mmu.library" };
    ULONG cacr = CacheControl(0, 0), i;
    UWORD attn = SysBase->AttnFlags;
    say("CPU: %s (flags %04lx), exec %ld.%ld\n",
        (LONG)(attn & 0x80 ? "68060" : attn & AFF_68040 ? "68040" : attn & AFF_68030 ? "68030" :
               attn & AFF_68020 ? "68020" : attn & AFF_68010 ? "68010" : "68000"),
        attn, SysBase->LibNode.lib_Version, SysBase->LibNode.lib_Revision);
    if (attn & AFF_68020)
        say("CACR register: %08lx\n", Supervisor((ULONG (*)())(ULONG)read_cacr));
    say("data cache %s, copyback %s\n", (LONG)(cacr & CACRF_EnableD ? "on" : "off"),
        (LONG)(cacr & CACRF_CopyBack ? "on" : "off"));
    for (i = 0; i < sizeof names / sizeof *names; i++) {
        struct Library *lib;
        LONG version = 0, revision = 0;
        Forbid();
        lib = (struct Library *)FindName(&SysBase->LibList, (CONST_STRPTR)names[i]);
        if (lib) { version = lib->lib_Version; revision = lib->lib_Revision; }
        Permit();
        if (lib) say("%s %ld.%ld\n", (LONG)names[i], version, revision);
    }
}

/* Speed in hundredths of a KB/s. */
static ULONG speed(ULONG bytes, ticks t) { return t ? (ticks)bytes * 100 * rate / 1024 / t : 0; }

static char *src, *dst, *back;
static ULONG cap;

/* Whether bench.dat is whole and the right one: other data has other speeds. */
static int data_ok(BPTR f)
{
    ULONG n, i, chunks = 0, a = 0, b = 0;
    while (Read(f, &n, 4) == 4) {
        if (n != CHUNK || Read(f, src, n) != (LONG)n) return 0;
        for (i = 0; i < n; i++) b += a += (UBYTE)src[i];
        chunks++;
    }
    return chunks == 2 && b == 0x9dd97e18UL;
}

/* Memory as the library itself gets it, and the most that was in use at a time. */
static ULONG used, peak;
static void *get(void *opaque, size_t n)
{
    ULONG *p = AllocMem(n + 8, MEMF_PUBLIC);
    (void)opaque;
    if (!p) return NULL;
    *p = n + 8;
    used += n + 8;
    if (used > peak) peak = used;
    return p + 2;
}
static void put(void *opaque, void *p)
{
    ULONG *q = (ULONG *)p - 2;
    (void)opaque;
    if (!p) return;
    used -= *q;
    FreeMem(q, *q);
}

/* From src to dst. The packed size, or 0 without memory. */
static ULONG pack(int quality, ULONG n)
{
    BrotliEncoderState *s = BrotliEncoderCreateInstance(get, put, NULL);
    const uint8_t *in = (uint8_t *)src;
    uint8_t *out = (uint8_t *)dst;
    size_t avail = n, room = cap, total = 0;
    if (!s) return 0;
    BrotliEncoderSetParameter(s, BROTLI_PARAM_QUALITY, quality);
    BrotliEncoderSetParameter(s, BROTLI_PARAM_LGWIN, 17);
    BrotliEncoderSetParameter(s, BROTLI_PARAM_SIZE_HINT, n);
    if (!BrotliEncoderCompressStream(s, BROTLI_OPERATION_FINISH, &avail, &in, &room, &out, &total) ||
        !BrotliEncoderIsFinished(s)) total = 0;
    BrotliEncoderDestroyInstance(s);
    return total;
}

/* From dst to back. The unpacked size, or 0. */
static ULONG unpack(ULONG packed, ULONG n)
{
    BrotliDecoderState *s = BrotliDecoderCreateInstance(get, put, NULL);
    const uint8_t *in = (uint8_t *)dst;
    uint8_t *out = (uint8_t *)back;
    size_t room = n, avail = packed, total = 0;
    if (!s) return 0;
    if (BrotliDecoderDecompressStream(s, &avail, &in, &room, &out, &total) != BROTLI_DECODER_RESULT_SUCCESS) {
        BrotliDecoderErrorCode e = BrotliDecoderGetErrorCode(s);
        if (e > BROTLI_DECODER_ERROR_ALLOC_CONTEXT_MODES || e < BROTLI_DECODER_ERROR_ALLOC_BLOCK_TYPE_TREES)
            total = 1;                                    /* not for lack of memory */
    }
    BrotliDecoderDestroyInstance(s);
    return total;
}

/* All of the data at one quality, with a window of 128 KB. Each call is repeated for
 * half a second, so that a fast machine is timed well too. 0: no result for this
 * quality; -1: give up. */
static int run_quality(BPTR f, int quality)
{
    ULONG n, in = 0, out = 0, permille, p, u, pack_peak = 0, unpack_peak = 0;
    ticks packing = 0, unpacking = 0, start, t;

    say("quality %ld: ", quality);
    Seek(f, 0, OFFSET_BEGINNING);
    while (Read(f, &n, 4) == 4 && n <= CHUNK && Read(f, src, n) == (LONG)n) {
        ULONG packed, len, times = 0;
        peak = 0;
        start = now();
        do {
            packed = pack(quality, n);
            times++;
            t = now() - start;
        } while (packed && t < rate / 2);
        if (!packed) { say("not enough memory\n", 0); return 0; }
        packing += t / times;
        if (peak > pack_peak) pack_peak = peak;
        if (stopped()) return -1;
        memset(back, 0, n);
        peak = times = 0;
        start = now();
        do {
            len = unpack(packed, n);
            times++;
            t = now() - start;
        } while (len && t < rate / 2);
        unpacking += t / times;
        if (peak > unpack_peak) unpack_peak = peak;
        if (!len) { say("not enough memory\n", 0); return 0; }
        if (len != n || memcmp(src, back, n)) { say("WRONG DATA\n", 0); return -1; }
        in += n;
        out += packed;
        if (stopped()) return -1;
    }
    if (in != 2 * CHUNK) { say("cannot read bench.dat\n", 0); return -1; }
    permille = 1000 - (out * 125 + in / 16) / (in / 8);      /* below 32 bits */
    p = speed(in, packing);
    u = speed(in, unpacking);
    say("saves %ld.%ld%%, packs %lu.%02lu KB/s, unpacks %lu.%02lu KB/s, memory %lu + %lu KB\n",
        permille / 10, permille % 10, p / 100, p % 100, u / 100, u % 100,
        (pack_peak + 1023) >> 10, (unpack_peak + 1023) >> 10);
    return 1;
}

int main(int argc, char **argv)
{
    static struct timerequest req;
    const ULONG caches = CACRF_EnableI | CACRF_EnableD | CACRF_IBE | CACRF_DBE | CACRF_CopyBack;
    LONG args[3] = { 0, 0, 0 };                           /* LIBRARY, CACHES, QUICK */
    struct RDArgs *rd;
    ULONG i, before = 0;
    int rc = 20;
    BPTR f = 0;

    (void)argv;
    if (!argc) return 20;                                 /* Workbench: there is no output */
    rd = ReadArgs((CONST_STRPTR)"LIBRARY,CACHES/S,QUICK/S", args, NULL);
    if (!rd) { PrintFault(IoErr(), (CONST_STRPTR)"bench"); return 20; }
    BrotliBase = OpenLibrary(args[0] ? (CONST_STRPTR)args[0] : (CONST_STRPTR)"brotli.library", 1);
    if (!BrotliBase) {
        say("cannot open brotli.library: is the right build in LIBS:?\n", 0);
        FreeArgs(rd);
        return 20;
    }
    if (!OpenDevice((CONST_STRPTR)TIMERNAME, UNIT_ECLOCK, (struct IORequest *)&req, 0)) {
        TimerBase = req.tr_node.io_Device;
        cap = CHUNK + 1000;
        src = AllocMem(CHUNK, MEMF_PUBLIC);
        back = AllocMem(CHUNK, MEMF_PUBLIC);
        dst = AllocMem(cap, MEMF_PUBLIC);
        f = Open((CONST_STRPTR)"bench.dat", MODE_OLDFILE);
        if (args[1]) before = CacheControl(caches, caches);
        if (!src || !back || !dst) say("not enough memory\n", 0);
        else if (!f) say("cannot open bench.dat: it must be in the current directory\n", 0);
        else if (!data_ok(f)) say("bench.dat is damaged or incomplete: copy it again\n", 0);
        else {
            if (!BrotliEncoderVersion()) {               /* also loads it, before the timing */
                say("cannot open brotlienc.library: it must be of the same release\n", 0);
                goto end;
            }
            say("%s", (LONG)BrotliBase->lib_IdString);
            say_cpu();
            say("free memory: %lu KB, largest piece %lu KB; data in %s RAM\n", AvailMem(0) >> 10,
                AvailMem(MEMF_LARGEST) >> 10, (LONG)(TypeOfMem(src) & MEMF_CHIP ? "chip" : "fast"));
            rc = 0;
            for (i = 0; i < QUALITIES - (args[2] ? 1 : 0); i++)
                if (run_quality(f, qualities[i]) < 0) { rc = 10; break; }
        }
    end:
        if (args[1]) CacheControl(before, caches);
        if (f) Close(f);
        if (dst) FreeMem(dst, cap);
        if (back) FreeMem(back, CHUNK);
        if (src) FreeMem(src, CHUNK);
        CloseDevice((struct IORequest *)&req);
    }
    CloseLibrary(BrotliBase);
    FreeArgs(rd);
    return rc;
}
