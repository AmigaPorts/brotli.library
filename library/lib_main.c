/* brotli.library: the whole API, the dictionary and the unpacker. The packing
 * functions pass calls on to brotlienc.library, which is opened for the first of them
 * and closed with the last user of this library. Without it they fail as Brotli's API
 * allows: NULL, 0 or BROTLI_FALSE.
 *
 * One copy of the code and data serves every opener. The entry points and their table
 * are generated from the SFD. */
#include <exec/execbase.h>
#include <exec/resident.h>
#include <exec/semaphores.h>
#include <proto/exec.h>
#include <brotli/decode.h>
#include <brotli/encode.h>

#include "common/dictionary.h"
#include "common/version.h"
#include "brotlienc.h"
#include "gateproto.h"
#include "libmem.h"

typedef char right_brotli_version[BROTLI_VERSION == BROTLI_VERSION_CHECK ? 1 : -1];

static const char libName[] = "brotli.library";
static const char libId[] = LIB_IDSTRING("brotli.library");
/* For the Version command, which looks for the tag. */
static const char verTag[] __attribute__((used)) = "$VER: " LIB_IDSTRING("brotli.library");

static struct SignalSemaphore lock;           /* for opening the packer */
static struct Library *EncBase;
static const struct brotlienc_api *volatile enc;
static volatile BOOL gaveUp;                  /* until the last user closes the library */

static const struct brotlienc_api *askEncoder(struct Library *base)
{
    const uint8_t *data = BrotliGetDictionary()->data;      /* before d0 is in use */
    register const struct brotlienc_api *result __asm("d0");
    register ULONG release __asm("d0") = BROTLIENC_RELEASE;
    register const uint8_t *dictionary __asm("a0") = data;
    register struct Library *a6 __asm("a6") = base;
    __asm volatile ("jsr a6@(-30:W)" : "=r" (result), "+r" (dictionary)
                    : "0" (release), "r" (a6) : "d1", "a1", "cc", "memory");
    return result;
}

/* The packer, or NULL if it is missing, from another release, or for a better CPU. The
 * next call tries again, as there may be more memory then. Not on a 68000 or 68010: the
 * released packer needs a 68020, and would be loaded each time only to refuse. */
static const struct brotlienc_api *encoder(void)
{
    if (!enc && !gaveUp) {
        ObtainSemaphore(&lock);
        if (!enc && !gaveUp) {
            struct Library *base = OpenLibrary((CONST_STRPTR)BROTLIENC_NAME, LIB_VERSION);
            if (base) {
                const struct brotlienc_api *api = askEncoder(base);
                if (api) {
                    EncBase = base;
                    enc = api;
                } else {
                    CloseLibrary(base);
                }
            }
            if (!enc && !(SysBase->AttnFlags & AFF_68020)) gaveUp = TRUE;
        }
        ReleaseSemaphore(&lock);
    }
    return enc;
}

#define PASS(call, otherwise) const struct brotlienc_api *e = encoder(); return e ? e->call : (otherwise)

uint32_t BrotliEncoderVersion(void) { PASS(Version(), 0); }
BrotliEncoderState *BrotliEncoderCreateInstance(brotli_alloc_func a, brotli_free_func f, void *o)
{
    PASS(CreateInstance(a, f, o), NULL);
}
BROTLI_BOOL BrotliEncoderCompress(int quality, int lgwin, BrotliEncoderMode mode, size_t size,
                                  const uint8_t *in, size_t *out_size, uint8_t *out)
{
    const struct brotlienc_api *e = encoder();
    if (e) return e->Compress(quality, lgwin, mode, size, in, out_size, out);
    *out_size = 0;
    return BROTLI_FALSE;
}
size_t BrotliEncoderMaxCompressedSize(size_t size) { PASS(MaxCompressedSize(size), 0); }
size_t BrotliEncoderEstimatePeakMemoryUsage(int quality, int lgwin, size_t size)
{
    PASS(EstimatePeakMemoryUsage(quality, lgwin, size), 0);
}
BrotliEncoderPreparedDictionary *BrotliEncoderPrepareDictionary(BrotliSharedDictionaryType type,
    size_t size, const uint8_t *data, int quality, brotli_alloc_func a, brotli_free_func f, void *o)
{
    PASS(PrepareDictionary(type, size, data, quality, a, f, o), NULL);
}

/* These need something that only the packer can have made, so it is open. The checks
 * are for programs that go on after getting NULL because it was missing. */
#define CALL(call, otherwise) return enc ? enc->call : (otherwise)

void BrotliEncoderDestroyInstance(BrotliEncoderState *s) { if (s && enc) enc->DestroyInstance(s); }
BROTLI_BOOL BrotliEncoderSetParameter(BrotliEncoderState *s, BrotliEncoderParameter p, uint32_t v)
{
    CALL(SetParameter(s, p, v), BROTLI_FALSE);
}
BROTLI_BOOL BrotliEncoderCompressStream(BrotliEncoderState *s, BrotliEncoderOperation op, size_t *avail_in,
    const uint8_t **next_in, size_t *avail_out, uint8_t **next_out, size_t *total)
{
    CALL(CompressStream(s, op, avail_in, next_in, avail_out, next_out, total), BROTLI_FALSE);
}
BROTLI_BOOL BrotliEncoderHasMoreOutput(BrotliEncoderState *s) { CALL(HasMoreOutput(s), BROTLI_FALSE); }
const uint8_t *BrotliEncoderTakeOutput(BrotliEncoderState *s, size_t *size) { CALL(TakeOutput(s, size), NULL); }
BROTLI_BOOL BrotliEncoderIsFinished(BrotliEncoderState *s) { CALL(IsFinished(s), BROTLI_FALSE); }
void BrotliEncoderDestroyPreparedDictionary(BrotliEncoderPreparedDictionary *d)
{
    if (d && enc) enc->DestroyPreparedDictionary(d);
}
BROTLI_BOOL BrotliEncoderAttachPreparedDictionary(BrotliEncoderState *s, const BrotliEncoderPreparedDictionary *d)
{
    CALL(AttachPreparedDictionary(s, d), BROTLI_FALSE);
}
size_t BrotliEncoderGetPreparedDictionarySize(const BrotliEncoderPreparedDictionary *d)
{
    CALL(GetPreparedDictionarySize(d), 0);
}

/* The last user closes the packer too, so that both can go when memory is short. If
 * another task gets in between and opens it again, "while" closes that one: it was not
 * the last user, as this one is still counted. exec calls this under Forbid(), but not
 * every emulation of it does. */
static BPTR LibClose(struct BroLibBase *base __asm("a6"))
{
    BPTR seg;
    Forbid();
    while (base->lib.lib_OpenCnt == 1 && EncBase) {
        struct Library *old = EncBase;
        enc = NULL;
        EncBase = NULL;
        CloseLibrary(old);
    }
    if (base->lib.lib_OpenCnt == 1) gaveUp = FALSE;
    seg = broLibClose(base);
    Permit();
    return seg;
}

static struct Library *LibInit(struct BroLibBase *base __asm("d0"), BPTR seg __asm("a0"),
                               struct ExecBase *sys __asm("a6"))
{
    struct Library *lib = broLibSetup(base, seg, sys, libName, libId);
    if (lib) InitSemaphore(&lock);
    return lib;
}

static const CONST_APTR vectors[] = {
    (APTR)broLibOpen, (APTR)LibClose, (APTR)broLibExpunge, (APTR)broLibReserved,
#include "functable.inc"
    (APTR)-1
};

/* RTF_AUTOINIT: data size, function table, data initialisation (none), init. */
static const APTR initTable[4] = {
    (APTR)sizeof(struct BroLibBase), (APTR)vectors, NULL, (APTR)LibInit
};

/* rt_Version must be the real version: ramlib checks it before the init. */
const struct Resident romTag __attribute__((used)) = {
    RTC_MATCHWORD, (struct Resident *)&romTag, (APTR)(&romTag + 1),
    RTF_AUTOINIT, LIB_VERSION, NT_LIBRARY, 0,
    (char *)libName, (char *)libId, (APTR)initTable
};
