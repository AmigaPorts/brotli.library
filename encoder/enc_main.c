/* brotlienc.library: the packer, for brotli.library only. See library/brotlienc.h. */
#include <exec/memory.h>
#include <exec/resident.h>
#include <exec/tasks.h>
#include <proto/exec.h>

#include "common/dictionary.h"
#include "brotlienc.h"
#include "libmem.h"

static const char libName[] = BROTLIENC_NAME;
static const char libId[] = LIB_IDSTRING("brotlienc.library");
static const char verTag[] __attribute__((used)) = "$VER: " LIB_IDSTRING("brotlienc.library");

/* Packing takes up to 5.5 KB of stack, more than a caller may have. So it gets one of
 * its own, for the time of the call. The program's allocation functions run on it too. */
#define STACK 10240UL

struct job {
    void (*run)(struct job *);
    BROTLI_BOOL result;
    BrotliEncoderState *state;
    BrotliEncoderOperation op;
    size_t *avail_in, *avail_out, *total;
    const uint8_t **next_in;
    uint8_t **next_out;
    int quality, lgwin;
    BrotliEncoderMode mode;
    size_t size;
    const uint8_t *in;
    uint8_t *out;
};

/* StackSwap() (V37) before and after job->run(job). In assembler, as the compiler
 * must not use the stack in between. */
void callOnStack(struct StackSwapStruct *stack, struct job *job);
__asm (
"       .text\n"
"       .even\n"
"       .globl  _callOnStack\n"
"_callOnStack:\n"
"       movem.l d2/a2/a6,-(sp)\n"
"       move.l  16(sp),d2\n"
"       move.l  20(sp),a2\n"
"       move.l  _SysBase,a6\n"
"       move.l  d2,a0\n"
"       jsr     -732(a6)\n"
"       move.l  a2,-(sp)\n"
"       move.l  (a2),a0\n"
"       jsr     (a0)\n"
"       addq.l  #4,sp\n"
"       move.l  d2,a0\n"
"       jsr     -732(a6)\n"
"       movem.l (sp)+,d2/a2/a6\n"
"       rts\n"
);

static BROTLI_BOOL withStack(struct job *job)
{
    struct StackSwapStruct s;
    UBYTE *mem = AllocMem(STACK, MEMF_PUBLIC);
    if (!mem) return BROTLI_FALSE;
    s.stk_Lower = mem;
    s.stk_Upper = (ULONG)mem + STACK;
    s.stk_Pointer = mem + STACK - 16;
    callOnStack(&s, job);
    FreeMem(mem, STACK);
    return job->result;
}

static void runStream(struct job *j)
{
    j->result = BrotliEncoderCompressStream(j->state, j->op, j->avail_in, j->next_in,
                                            j->avail_out, j->next_out, j->total);
}
static BROTLI_BOOL compressStream(BrotliEncoderState *state, BrotliEncoderOperation op, size_t *avail_in,
    const uint8_t **next_in, size_t *avail_out, uint8_t **next_out, size_t *total)
{
    struct job j = { .run = runStream, .state = state, .op = op, .avail_in = avail_in, .next_in = next_in,
                     .avail_out = avail_out, .next_out = next_out, .total = total };
    return withStack(&j);
}

static void runCompress(struct job *j)
{
    j->result = BrotliEncoderCompress(j->quality, j->lgwin, j->mode, j->size, j->in, j->avail_out, j->out);
}
static BROTLI_BOOL compress(int quality, int lgwin, BrotliEncoderMode mode, size_t size,
                            const uint8_t *in, size_t *out_size, uint8_t *out)
{
    struct job j = { .run = runCompress, .quality = quality, .lgwin = lgwin, .mode = mode, .size = size,
                     .in = in, .avail_out = out_size, .out = out };
    if (withStack(&j)) return BROTLI_TRUE;
    *out_size = 0;                                      /* also without a stack */
    return BROTLI_FALSE;
}

static const struct brotlienc_api api = {
    .Version = BrotliEncoderVersion,
    .CreateInstance = BrotliEncoderCreateInstance,
    .DestroyInstance = BrotliEncoderDestroyInstance,
    .SetParameter = BrotliEncoderSetParameter,
    .CompressStream = compressStream,
    .HasMoreOutput = BrotliEncoderHasMoreOutput,
    .TakeOutput = BrotliEncoderTakeOutput,
    .IsFinished = BrotliEncoderIsFinished,
    .Compress = compress,
    .MaxCompressedSize = BrotliEncoderMaxCompressedSize,
    .EstimatePeakMemoryUsage = BrotliEncoderEstimatePeakMemoryUsage,
    .PrepareDictionary = BrotliEncoderPrepareDictionary,
    .DestroyPreparedDictionary = BrotliEncoderDestroyPreparedDictionary,
    .AttachPreparedDictionary = BrotliEncoderAttachPreparedDictionary,
    .GetPreparedDictionarySize = BrotliEncoderGetPreparedDictionarySize
};

/* The dictionary must be set each time: brotli.library may have been unloaded and
 * loaded again elsewhere. Nobody is packing then, as it closes this library first.
 * BrotliSetDictionaryData() would keep the old one. */
static const struct brotlienc_api *Get(ULONG release __asm("d0"), const uint8_t *dictionary __asm("a0"))
{
    if (release != BROTLIENC_RELEASE) return NULL;
    ((BrotliDictionary *)BrotliGetDictionary())->data = dictionary;
    return &api;
}

static struct Library *LibInit(struct BroLibBase *base __asm("d0"), BPTR seg __asm("a0"),
                               struct ExecBase *sys __asm("a6"))
{
    /* StackSwap() needs 2.04. brotli.library then works without a packer. */
    if (sys->LibNode.lib_Version < 37) {
        SysBase = sys;
        FreeMem((char *)base - base->lib.lib_NegSize, base->lib.lib_NegSize + base->lib.lib_PosSize);
        return NULL;
    }
    return broLibSetup(base, seg, sys, libName, libId);
}

static const CONST_APTR vectors[] = {
    (APTR)broLibOpen, (APTR)broLibClose, (APTR)broLibExpunge, (APTR)broLibReserved,
    (APTR)Get, (APTR)-1
};
static const APTR initTable[4] = {
    (APTR)sizeof(struct BroLibBase), (APTR)vectors, NULL, (APTR)LibInit
};
const struct Resident romTag __attribute__((used)) = {
    RTC_MATCHWORD, (struct Resident *)&romTag, (APTR)(&romTag + 1),
    RTF_AUTOINIT, LIB_VERSION, NT_LIBRARY, 0,
    (char *)libName, (char *)libId, (APTR)initTable
};
