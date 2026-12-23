/* Calls every brotli.library vector and checks the results. Built for the Amiga
 * against the library, and for the host against the same sources directly.
 *   test_library              run the checks
 *   test_library missing      the same without a usable brotlienc.library
 *   test_library write FILE   write the test data packed at every quality
 *   test_library read FILE    unpack such a file and compare */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef __amigaos__
#include <exec/execbase.h>
#include <exec/memory.h>
#include <proto/exec.h>
#include <proto/brotli.h>
#include "version.h"
struct Library *BrotliBase;
#else
#include <brotli/decode.h>
#include <brotli/encode.h>
#endif

#define N     50000
#define CAP   60000

static int checks, failures;
#define CHECK(c) do { checks++; if (!(c)) { failures++; \
    printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)
/* What the rest of a test cannot do without. */
#define NEED(c) do { int before_ = failures; CHECK(c); if (failures != before_) return; } while (0)

static uint8_t *src, *cmp, *out;

static void make_data(void)
{
    static const char *const words[] = { "amiga ", "copper ", " information", "exec ",
        "library ", "<div class=\"", "</a></li>", "workbench " };
    unsigned r = 12345;
    int n = 0;
    while (n < N) {
        const char *w;
        r = (r * 1103515245u + 12345u) & 0x7FFFFFFFu;
        for (w = words[(r >> 16) & 7]; *w && n < N; ) src[n++] = *w++;
        if (((r >> 20) & 15) == 0 && n < N) src[n++] = (uint8_t)(r >> 8);
    }
}

/* The first n bytes of the data are in out. Clears them for the next check. */
static int same(size_t got, size_t n)
{
    int ok = got == n && !memcmp(out, src, n);
    memset(out, 0, N);
    return ok;
}

/* A program's own allocator, called back by the library. */
static int live, calls, refuse;
static void *my_alloc(void *opaque, size_t size)
{
    if (opaque != &live || refuse) return NULL;
    live++; calls++;
    return malloc(size);
}
static void my_free(void *opaque, void *p) { if (p) { live -= opaque == &live; free(p); } }

static size_t quality_size(int quality) { return quality > 9 ? 12000 : N; }

static size_t pack(int quality, size_t n)
{
    size_t c = CAP;
    return BrotliEncoderCompress(quality, 16, BROTLI_MODE_GENERIC, n, src, &c, cmp) ? c : 0;
}

/* Unpacks from cmp with small buffers. */
static int stream_out(BrotliDecoderState *s, size_t c, size_t n, size_t instep, size_t outstep)
{
    const uint8_t *in = cmp;
    uint8_t *to = out;
    size_t avail = 0, given = 0, room = 0, total = 0;
    BrotliDecoderResult r = BROTLI_DECODER_RESULT_NEEDS_MORE_INPUT;
    for (;;) {
        if (r == BROTLI_DECODER_RESULT_NEEDS_MORE_INPUT) {
            if (given == c) return 0;
            avail = c - given < instep ? c - given : instep;
            in = cmp + given;
            given += avail;
        } else if (r == BROTLI_DECODER_RESULT_NEEDS_MORE_OUTPUT) {
            if ((size_t)(to - out) == N) return 0;
            room = N - (to - out) < (long)outstep ? (size_t)(N - (to - out)) : outstep;
        } else {
            return r == BROTLI_DECODER_RESULT_SUCCESS && total == n && same(to - out, n);
        }
        r = BrotliDecoderDecompressStream(s, &avail, &in, &room, &to, &total);
    }
}

/* Fixed data, so that unpacking is also tested without the packer: "Amiga " and so on,
 * and a word of the built-in dictionary. */
static const uint8_t known[] = {
    0xa2, 0x08, 0x00, 0xbf, 0xc0, 0x06, 0x1c, 0x73, 0xe0, 0x83, 0x4c, 0x3f,
    0x9c, 0xc1, 0x48, 0xd3, 0x4e, 0x1e, 0x60, 0x8b, 0x3b, 0xad, 0x7e, 0x39,
    0x7c, 0x31, 0x0a
};
#define KNOWN "The information about Amiga Amiga Amiga Amiga Amiga Amiga is available"

static void test_unpacking(void)
{
    BrotliDecoderState *s;
    const uint8_t *in = known, *p;
    size_t avail = sizeof known, room = 0, d = N;
    CHECK(BrotliDecoderVersion() == 0x1002001);
    CHECK(BrotliDecoderDecompress(sizeof known, known, &d, out) == BROTLI_DECODER_RESULT_SUCCESS);
    CHECK(d == sizeof KNOWN - 1 && !memcmp(out, KNOWN, d));
    d = 20;
    CHECK(BrotliDecoderDecompress(sizeof known, known, &d, out) == BROTLI_DECODER_RESULT_ERROR && d == 20);
    d = N;
    CHECK(BrotliDecoderDecompress(sizeof known - 3, known, &d, out) == BROTLI_DECODER_RESULT_ERROR);

    s = BrotliDecoderCreateInstance(my_alloc, my_free, &live);
    NEED(s);
    CHECK(live > 0 && !BrotliDecoderIsUsed(s) && !BrotliDecoderIsFinished(s) && !BrotliDecoderHasMoreOutput(s));
    CHECK(BrotliDecoderSetParameter(s, BROTLI_DECODER_PARAM_LARGE_WINDOW, 1));
    CHECK(!BrotliDecoderSetParameter(s, (BrotliDecoderParameter)99, 1));
    CHECK(BrotliDecoderDecompressStream(s, &avail, &in, &room, NULL, NULL) == BROTLI_DECODER_RESULT_NEEDS_MORE_OUTPUT);
    CHECK(BrotliDecoderIsUsed(s) && BrotliDecoderHasMoreOutput(s) && !BrotliDecoderIsFinished(s));
    d = 10;
    p = BrotliDecoderTakeOutput(s, &d);
    CHECK(d == 10 && p && !memcmp(p, KNOWN, 10));
    d = 0;
    p = BrotliDecoderTakeOutput(s, &d);
    CHECK(d == sizeof KNOWN - 11 && p && !memcmp(p, &KNOWN[10], d));
    CHECK(BrotliDecoderDecompressStream(s, &avail, &in, &room, NULL, NULL) == BROTLI_DECODER_RESULT_SUCCESS);
    CHECK(BrotliDecoderIsFinished(s) && !avail && BrotliDecoderGetErrorCode(s) == BROTLI_DECODER_SUCCESS);
    BrotliDecoderDestroyInstance(s);
    CHECK(!live && calls > 1);
    BrotliDecoderDestroyInstance(NULL);

    refuse = 1;
    CHECK(!BrotliDecoderCreateInstance(my_alloc, my_free, &live));
    refuse = 0;
    CHECK(!BrotliDecoderCreateInstance(my_alloc, NULL, &live));

    /* Reserved bits set. */
    s = BrotliDecoderCreateInstance(NULL, NULL, NULL);
    NEED(s);
    memset(cmp, 0xFF, 40);
    in = cmp; avail = 40;
    CHECK(BrotliDecoderDecompressStream(s, &avail, &in, &room, NULL, NULL) == BROTLI_DECODER_RESULT_ERROR);
    CHECK(BrotliDecoderGetErrorCode(s) < 0);
    CHECK(!strncmp(BrotliDecoderErrorString(BrotliDecoderGetErrorCode(s)), "_ERROR_FORMAT_", 14));
    CHECK(!strcmp(BrotliDecoderErrorString(BROTLI_DECODER_NO_ERROR), "_NO_ERROR"));
    BrotliDecoderDestroyInstance(s);
}

static void test_one_call(void)
{
    int q;
    CHECK(BrotliEncoderVersion() == BrotliDecoderVersion());
    CHECK(BrotliEncoderMaxCompressedSize(N) > N && BrotliEncoderMaxCompressedSize(N) < CAP);
    for (q = 0; q <= 11; q++) {
        size_t n = quality_size(q), c = pack(q, n), d = N;
        CHECK(c && c < n / 2);
        CHECK(BrotliDecoderDecompress(c, cmp, &d, out) == BROTLI_DECODER_RESULT_SUCCESS && same(d, n));
    }
    { size_t c = 100; CHECK(!BrotliEncoderCompress(5, 16, BROTLI_MODE_TEXT, N, src, &c, cmp) && !c); }
    CHECK(BrotliEncoderEstimatePeakMemoryUsage(5, 16, N) > 100000);
    CHECK(BrotliEncoderEstimatePeakMemoryUsage(11, 22, N) > BrotliEncoderEstimatePeakMemoryUsage(1, 16, N));
}

static size_t meta_size, meta_got;
static uint8_t meta[20];
static void meta_start(void *opaque, size_t size) { if (opaque == &meta_size) meta_size = size; }
static void meta_chunk(void *opaque, const uint8_t *data, size_t size)
{
    if (opaque != &meta_size || meta_got + size > sizeof meta) return;
    memcpy(meta + meta_got, data, size);
    meta_got += size;
}

/* Packed in pieces: a flush after each, metadata, and both ways of getting the result. */
static void test_streams(void)
{
    static const uint8_t note[] = "a note";
    BrotliEncoderState *e;
    BrotliDecoderState *s;
    const uint8_t *in = src, *p;
    uint8_t *to = cmp;
    size_t avail = 20000, room = CAP, total = 0, c, n;
    int i;
    live = calls = 0;
    e = BrotliEncoderCreateInstance(my_alloc, my_free, &live);
    NEED(e);
    CHECK(BrotliEncoderSetParameter(e, BROTLI_PARAM_QUALITY, 6));
    CHECK(BrotliEncoderSetParameter(e, BROTLI_PARAM_LGWIN, 17));
    CHECK(BrotliEncoderSetParameter(e, BROTLI_PARAM_SIZE_HINT, N));
    CHECK(BrotliEncoderCompressStream(e, BROTLI_OPERATION_FLUSH, &avail, &in, &room, &to, &total));
    CHECK(!avail && total && total == CAP - room && !BrotliEncoderHasMoreOutput(e));
    CHECK(!BrotliEncoderSetParameter(e, BROTLI_PARAM_QUALITY, 5));      /* too late */
    in = note; avail = sizeof note;
    CHECK(BrotliEncoderCompressStream(e, BROTLI_OPERATION_EMIT_METADATA, &avail, &in, &room, &to, &total));
    CHECK(!avail);
    in = src + 20000; avail = N - 20000; c = CAP - room; room = 0;
    CHECK(BrotliEncoderCompressStream(e, BROTLI_OPERATION_FINISH, &avail, &in, &room, NULL, NULL));
    CHECK(!BrotliEncoderIsFinished(e));
    while (BrotliEncoderHasMoreOutput(e) || !BrotliEncoderIsFinished(e)) {
        n = 0;
        p = BrotliEncoderTakeOutput(e, &n);
        if (n && c + n <= CAP) { memcpy(cmp + c, p, n); c += n; }
        else if (!BrotliEncoderCompressStream(e, BROTLI_OPERATION_FINISH, &avail, &in, &room, NULL, NULL)) break;
    }
    CHECK(BrotliEncoderIsFinished(e) && !avail);
    BrotliEncoderDestroyInstance(e);
    BrotliEncoderDestroyInstance(NULL);
    CHECK(!live && calls > 3);

    for (i = 0; i < 3; i++) {
        static const size_t steps[3][2] = { { 1, 4000 }, { 700, 1 }, { 4096, 32768 } };
        s = BrotliDecoderCreateInstance(NULL, NULL, NULL);
        NEED(s);
        meta_size = meta_got = 0;
        BrotliDecoderSetMetadataCallbacks(s, meta_start, meta_chunk, &meta_size);
        CHECK(stream_out(s, c, N, steps[i][0], steps[i][1]));
        CHECK(meta_size == sizeof note && meta_got == sizeof note && !memcmp(meta, note, sizeof note));
        BrotliDecoderDestroyInstance(s);
    }

    /* Memory runs out in the middle. */
    e = BrotliEncoderCreateInstance(my_alloc, my_free, &live);
    NEED(e);
    refuse = 1;
    in = src; avail = N; to = cmp; room = CAP;
    CHECK(!BrotliEncoderCompressStream(e, BROTLI_OPERATION_FINISH, &avail, &in, &room, &to, NULL));
    refuse = 0;
    BrotliEncoderDestroyInstance(e);
    CHECK(!live);
}

/* The first 8000 bytes as a dictionary for the next 4000. */
static void test_dictionary(void)
{
    BrotliEncoderPreparedDictionary *dict;
    BrotliEncoderState *e;
    BrotliDecoderState *s;
    size_t plain = CAP, avail = 4000, room = CAP, total = 0;
    const uint8_t *in = src + 8000;
    uint8_t *to = cmp;
    CHECK(BrotliEncoderCompress(5, 16, BROTLI_MODE_GENERIC, 4000, in, &plain, cmp));
    live = 0;
    dict = BrotliEncoderPrepareDictionary(BROTLI_SHARED_DICTIONARY_RAW, 8000, src, BROTLI_MAX_QUALITY,
                                          my_alloc, my_free, &live);
    NEED(dict);
    CHECK(BrotliEncoderGetPreparedDictionarySize(dict) > 8000);
    e = BrotliEncoderCreateInstance(NULL, NULL, NULL);
    NEED(e);
    CHECK(BrotliEncoderSetParameter(e, BROTLI_PARAM_QUALITY, 5));
    CHECK(BrotliEncoderAttachPreparedDictionary(e, dict));
    CHECK(BrotliEncoderCompressStream(e, BROTLI_OPERATION_FINISH, &avail, &in, &room, &to, &total));
    CHECK(BrotliEncoderIsFinished(e) && total && total < plain);
    BrotliEncoderDestroyInstance(e);
    BrotliEncoderDestroyPreparedDictionary(dict);
    BrotliEncoderDestroyPreparedDictionary(NULL);
    CHECK(!live);

    s = BrotliDecoderCreateInstance(NULL, NULL, NULL);
    NEED(s);
    CHECK(BrotliDecoderAttachDictionary(s, BROTLI_SHARED_DICTIONARY_RAW, 8000, src));
    in = cmp; avail = total; room = N; to = out;
    CHECK(BrotliDecoderDecompressStream(s, &avail, &in, &room, &to, NULL) == BROTLI_DECODER_RESULT_SUCCESS);
    CHECK(to == out + 4000 && !memcmp(out, src + 8000, 4000));
    BrotliDecoderDestroyInstance(s);
    /* Without it, the same data must not come out. */
    room = N;
    CHECK(BrotliDecoderDecompress(total, cmp, &room, out) == BROTLI_DECODER_RESULT_ERROR ||
          room != 4000 || memcmp(out, src + 8000, 4000));
}

#ifdef __amigaos__
static struct Library *loaded(const char *name)
{
    struct Library *lib;
    Forbid();
    lib = (struct Library *)FindName(&SysBase->LibList, (CONST_STRPTR)name);
    Permit();
    return lib;
}

/* No packer: everything about it fails, and nothing crashes or stays in memory. The
 * first try may leave something of the system's behind, so it does not count. AROS
 * loses 8 KB each time a file is too large to load. */
static void test_missing(void)
{
    struct Library *enc;
    ULONG before = 0;
    int i;
    size_t c = CAP, avail = N, room = CAP;
    const uint8_t *in = src;
    uint8_t *to = cmp;
    CHECK(!BrotliEncoderVersion());
    CHECK(!BrotliEncoderCreateInstance(NULL, NULL, NULL));
    CHECK(!BrotliEncoderCompress(5, 16, BROTLI_MODE_GENERIC, N, src, &c, cmp) && !c);
    CHECK(!BrotliEncoderMaxCompressedSize(N) && !BrotliEncoderEstimatePeakMemoryUsage(5, 16, N));
    CHECK(!BrotliEncoderPrepareDictionary(BROTLI_SHARED_DICTIONARY_RAW, 100, src, 5, NULL, NULL, NULL));
    /* A program that did not look at the result. */
    CHECK(!BrotliEncoderSetParameter(NULL, BROTLI_PARAM_QUALITY, 5));
    CHECK(!BrotliEncoderCompressStream(NULL, BROTLI_OPERATION_FINISH, &avail, &in, &room, &to, NULL));
    CHECK(!BrotliEncoderHasMoreOutput(NULL) && !BrotliEncoderIsFinished(NULL) && !BrotliEncoderTakeOutput(NULL, &c));
    CHECK(!BrotliEncoderAttachPreparedDictionary(NULL, NULL) && !BrotliEncoderGetPreparedDictionarySize(NULL));
    BrotliEncoderDestroyInstance(NULL);
    BrotliEncoderDestroyPreparedDictionary(NULL);
    for (i = 0; i < 4; i++) {
        CloseLibrary(BrotliBase);
        BrotliBase = OpenLibrary((CONST_STRPTR)"brotli.library", LIB_VERSION);
        NEED(BrotliBase);
        CHECK(!BrotliEncoderVersion() && !BrotliEncoderVersion());
        /* One from another release can stay in memory, but closed. */
        enc = loaded("brotlienc.library");
        CHECK(!enc || !enc->lib_OpenCnt);
        if (!i) before = AvailMem(MEMF_ANY);
    }
    CHECK(AvailMem(MEMF_ANY) + 40000 > before);
}

/* d2-d7 and a2-a6 must survive a call. */
static int registers_kept(void)
{
    static ULONG before[11], after[11];
    static size_t size;
    static struct { struct Library *base; const uint8_t *in; size_t *size; uint8_t *out; } args;
    size = N;
    args.base = BrotliBase; args.in = known; args.size = &size; args.out = out;
    __asm volatile (
        "movem.l d2-d7/a2-a6,-(sp)\n\t"
        "lea     %2,a3\n\t"
        "move.l  #0x22222222,d2\n\tmove.l #0x33333333,d3\n\tmove.l #0x44444444,d4\n\t"
        "move.l  #0x55555555,d5\n\tmove.l #0x66666666,d6\n\tmove.l #0x77777777,d7\n\t"
        "move.l  #0x4A4A4A4A,a4\n\tmove.l #0x5A5A5A5A,a5\n\t"
        "move.l  %3,d0\n\t"
        "move.l  (a3),a6\n\tmove.l 4(a3),a0\n\tmove.l 8(a3),a1\n\tmove.l 12(a3),a2\n\t"
        "movem.l d2-d7/a2-a6,%0\n\t"
        "jsr     -36(a6)\n\t"
        "movem.l d2-d7/a2-a6,%1\n\t"
        "movem.l (sp)+,d2-d7/a2-a6"
        : "=m" (before), "=m" (after) : "m" (args), "i" (sizeof known)
        : "d0", "d1", "a0", "a1", "memory", "cc");
    return size == sizeof KNOWN - 1 && !memcmp(before, after, sizeof before);
}

static void test_base(void)
{
    struct Library *again;
    CHECK(BrotliBase->lib_Version == LIB_VERSION && BrotliBase->lib_Revision == LIB_REVISION);
    CHECK(BrotliBase->lib_Node.ln_Type == NT_LIBRARY);
    CHECK(!strncmp((char *)BrotliBase->lib_IdString, "brotli.library ", 15));
    CHECK(BrotliBase->lib_OpenCnt == 1);
    again = OpenLibrary((CONST_STRPTR)"brotli.library", LIB_VERSION);
    CHECK(again == BrotliBase && BrotliBase->lib_OpenCnt == 2);
    if (again) CloseLibrary(again);
    CHECK(BrotliBase->lib_OpenCnt == 1);
    CHECK(OpenLibrary((CONST_STRPTR)"brotli.library", LIB_VERSION + 1) == NULL);
    CHECK(registers_kept());
}

/* The packer comes with the first use and is closed with the last user. An expunge
 * waits for that, then takes both off the list. */
static void test_expunge(void)
{
    struct Library *enc;
    int round;
    CHECK(!loaded("brotlienc.library"));
    for (round = 0; round < 2; round++) {
        CHECK(pack(1, 1000));
        enc = loaded("brotlienc.library");
        NEED(enc);
        CHECK(enc->lib_OpenCnt == 1);
        { struct Library *again = OpenLibrary((CONST_STRPTR)"brotli.library", 1); if (again) CloseLibrary(again); }
        CHECK(enc->lib_OpenCnt == 1 && pack(1, 1000));      /* not the last user */
        Forbid();
        RemLibrary(enc);
        RemLibrary(BrotliBase);
        CHECK(loaded("brotli.library") == BrotliBase && loaded("brotlienc.library") == enc);
        CloseLibrary(BrotliBase);
        CHECK(!loaded("brotli.library") && !loaded("brotlienc.library"));
        Permit();
        BrotliBase = OpenLibrary((CONST_STRPTR)"brotli.library", LIB_VERSION);
        NEED(BrotliBase);
    }
}

/* The last user closes the packer. If another task uses the library just then, it opens
 * the packer again, and that must not stay open. Here CloseLibrary() is that task. */
static struct Library *watched;
static APTR closeOld;

static void close_original(struct Library *lib)
{
    register struct Library *a1 __asm("a1") = lib;
    register struct ExecBase *a6 __asm("a6") = SysBase;
    register APTR a0 __asm("a0") = closeOld;
    __asm volatile ("jsr (%1)" : "+r" (a1), "+a" (a0) : "r" (a6) : "d0", "d1", "cc", "memory");
}

static void close_patch(struct Library *lib __asm("a1"))
{
    if (lib && lib == watched) {
        struct Library *b;
        watched = NULL;
        b = OpenLibrary((CONST_STRPTR)"brotli.library", LIB_VERSION);
        CHECK(b == BrotliBase && BrotliEncoderVersion());
        if (b) close_original(b);
    }
    close_original(lib);
}

static void test_close(void)
{
    struct Library *enc;
    CHECK(pack(1, 1000));
    enc = watched = loaded("brotlienc.library");
    NEED(enc);
    Forbid();
    closeOld = SetFunction((struct Library *)SysBase, -414, (APTR)close_patch);
    CloseLibrary(BrotliBase);
    SetFunction((struct Library *)SysBase, -414, closeOld);
    CHECK(!watched && !enc->lib_OpenCnt);
    Permit();
    BrotliBase = OpenLibrary((CONST_STRPTR)"brotli.library", LIB_VERSION);
    CHECK(BrotliBase != NULL);
}
#endif

/* Every quality, each after its size. */
static int file_mode(const char *mode, const char *name)
{
    FILE *f = fopen(name, *mode == 'w' ? "wb" : "rb");
    int ok = 1, q;
    if (!f) return 0;
    for (q = 0; q <= 11 && ok; q++) {
        uint8_t head[4];
        size_t n = quality_size(q), c, d = N;
        if (*mode == 'w') {
            c = pack(q, n);
            head[0] = 0; head[1] = 0; head[2] = (uint8_t)(c >> 8); head[3] = (uint8_t)c;
            ok = c && fwrite(head, 1, 4, f) == 4 && fwrite(cmp, 1, c, f) == c;
        } else {
            ok = fread(head, 1, 4, f) == 4;
            c = ok ? (size_t)head[2] << 8 | head[3] : 0;
            ok = c && c <= CAP && fread(cmp, 1, c, f) == c &&
                 BrotliDecoderDecompress(c, cmp, &d, out) == BROTLI_DECODER_RESULT_SUCCESS && same(d, n);
        }
    }
    if (fclose(f)) ok = 0;
    printf("%s %s: %s\n", mode, name, ok ? "ok" : "FAILED");
    return ok;
}

int main(int argc, char **argv)
{
    int rc = 1, missing = argc == 2 && !strcmp(argv[1], "missing");
#ifdef __amigaos__
    BrotliBase = OpenLibrary((CONST_STRPTR)"brotli.library", LIB_VERSION);
    if (!BrotliBase) { printf("cannot open brotli.library\n"); return 20; }
#endif
    src = malloc(N);
    cmp = malloc(CAP);
    out = malloc(N);
    if (src && cmp && out) {
        make_data();
        if (argc == 3) {
            rc = !file_mode(argv[1], argv[2]);
        } else {
#ifdef __amigaos__
            test_base();
            if (missing) test_missing();
            else { test_expunge(); if (BrotliBase) test_close(); }
            if (!BrotliBase) return 20;
#endif
            test_unpacking();
            if (!missing) {
                test_one_call();
                test_streams();
                test_dictionary();
            }
            printf("library: %d checks, %d failures\n", checks, failures);
            rc = failures != 0;
        }
    }
    free(src);
    free(cmp);
    free(out);
#ifdef __amigaos__
    CloseLibrary(BrotliBase);
#endif
    return rc ? 20 : 0;
}
