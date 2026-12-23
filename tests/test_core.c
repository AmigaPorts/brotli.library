/* What takes too long, or needs too much, for tests/test_library.c: every quality with
 * several windows, damaged input, and memory running out at every point. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <brotli/decode.h>
#include <brotli/encode.h>
#include "brocore.h"

#define N   150000
#define CAP 200000
static uint8_t src[N], packed[CAP], out[N + 1];
static long checks, failures;
#define CHECK(c) do { checks++; if (!(c) && failures++ < 20) \
    printf("FAIL line %d: %s\n", __LINE__, #c); } while (0)

static long live, countdown;
static void *limited(size_t n)
{
    void *p;
    if (countdown && !--countdown) { countdown = 1; return NULL; }   /* and all after it */
    p = malloc(n);
    if (p) { memset(p, 0xA5, n); live++; }
    return p;
}
static void release(void *p) { live--; free(p); }
static const broc_allocator hooks = { limited, release };

static void make_data(void)
{
    static const char *const words[] = { "<div class=\"", "amiga ", "copper ", "the ", "</a></li>\n",
        "library ", " information", "window.", "0123", "workbench " };
    unsigned r = 4711;
    size_t n = 0;
    while (n < N) {
        const char *w;
        r = r * 1103515245u + 12345u;
        for (w = words[(r >> 16) % 10]; *w && n < N; ) src[n++] = (uint8_t)*w++;
        if (!(r >> 22 & 15) && n < N) src[n++] = (uint8_t)(r >> 8);
    }
}

/* The packed size, or 0 on failure. */
static size_t pack(int quality, int lgwin, size_t n, size_t step)
{
    BrotliEncoderState *s = BrotliEncoderCreateInstance(NULL, NULL, NULL);
    const uint8_t *in = src;
    uint8_t *to = packed;
    size_t given = 0, avail = 0, room = CAP, total = 0;
    if (!s) return 0;
    BrotliEncoderSetParameter(s, BROTLI_PARAM_QUALITY, quality);
    BrotliEncoderSetParameter(s, BROTLI_PARAM_LGWIN, lgwin);
    while (!BrotliEncoderIsFinished(s)) {
        if (!avail && given < n) { avail = n - given < step ? n - given : step; given += avail; }
        if (!BrotliEncoderCompressStream(s, given == n ? BROTLI_OPERATION_FINISH : BROTLI_OPERATION_PROCESS,
                                         &avail, &in, &room, &to, &total)) { total = 0; break; }
    }
    BrotliEncoderDestroyInstance(s);
    return total;
}

static int unpack(size_t size, size_t n)
{
    size_t d = N;
    memset(out, 0, N);
    return BrotliDecoderDecompress(size, packed, &d, out) == BROTLI_DECODER_RESULT_SUCCESS &&
           d == n && !memcmp(out, src, n);
}

int main(void)
{
    static const int windows[] = { 10, 16, 22, 24 };
    int q, w;
    long i, stops = 0;
    size_t size;
    make_data();
    broc_set_allocator(&hooks);
    for (q = 0; q <= 11; q++)
        for (w = 0; w < 4; w++) {
            size_t n = q > 9 ? N / 3 : N;
            size = pack(q, windows[w], n, w & 1 ? 7001 : n);
            CHECK(size && size < n / 2 && unpack(size, n));
        }
    for (i = 0; i < 40; i++) { size = pack(5, 16, i, 100); CHECK(size && unpack(size, i)); }
    CHECK(live == 0);

    /* Out of memory: fails, frees everything and does not crash. */
    for (q = 0; q <= 11; q++) {
        size_t n = q > 9 ? 20000 : 100000;
        for (w = 0; w < 2; w++) {
            for (i = 1; i < 2000; i++) {
                countdown = i;
                size = pack(q, 18, n, w ? n : 9000);
                CHECK(live == 0);
                if (size) break;
                stops++;
            }
            countdown = 0;
            CHECK(i > 3 && i < 2000 && unpack(size, n));
        }
        /* In one call it stores the data instead, if it could start at all. */
        for (i = 1; i < 2000; i++) {
            size_t room = CAP;
            int ok;
            countdown = i;
            ok = BrotliEncoderCompress(q, 18, BROTLI_MODE_GENERIC, n, src, &room, packed);
            countdown = 0;
            CHECK(live == 0 && (i == 1 ? !ok && !room : ok && unpack(room, n)));
            stops++;
            if (ok && room < n) break;
        }
        CHECK(i > 3 && i < 2000);
    }
    size = pack(9, 18, N, N);
    for (i = 1; i < 100; i++) {
        countdown = i;
        w = unpack(size, N);
        CHECK(live == 0);
        if (w) break;
        stops++;
    }
    countdown = 0;
    CHECK(i > 1 && i < 100);

    for (i = 1; i < 100; i++) {
        BrotliEncoderPreparedDictionary *d;
        countdown = i;
        d = BrotliEncoderPrepareDictionary(BROTLI_SHARED_DICTIONARY_RAW, N, src, BROTLI_MAX_QUALITY, NULL, NULL, NULL);
        BrotliEncoderDestroyPreparedDictionary(d);
        CHECK(live == 0);
        if (d) break;
        stops++;
    }
    countdown = 0;
    CHECK(i > 1 && i < 100);

    /* Damaged and cut input: any result, but no crash and never more than fits. */
    for (i = 0; i < 20000; i++) {
        size_t at = (size_t)i * 7919 % size, d = N;
        uint8_t old = packed[at];
        packed[at] ^= 1 << i % 8;
        out[N] = 0x5A;
        BrotliDecoderDecompress(i % 3 ? size : at, packed, &d, out);
        CHECK(d <= N && out[N] == 0x5A);
        packed[at] = old;
    }
    CHECK(unpack(size, N) && live == 0);
    { size_t d = N - 1; CHECK(BrotliDecoderDecompress(size, packed, &d, out) == BROTLI_DECODER_RESULT_ERROR); }
    printf("core: %ld checks, %ld failures, %ld places to run out of memory\n", checks, failures, stops);
    return failures ? 10 : 0;
}
