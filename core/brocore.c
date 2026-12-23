/* Memory and one-call unpacking for Brotli. No AmigaOS calls: the library
 * installs exec-backed hooks. */
#include <string.h>
#include <brotli/decode.h>
#include "brocore.h"

static broc_allocator hooks;

#ifdef BROC_NO_STDLIB
static void *defaultAlloc(size_t size) { (void)size; return NULL; }
static void defaultRelease(void *ptr) { (void)ptr; }
#else
static void *defaultAlloc(size_t size) { return malloc(size); }
static void defaultRelease(void *ptr) { free(ptr); }
#endif

void broc_set_allocator(const broc_allocator *a)
{
    if (a && a->alloc && a->release) hooks = *a;
    else memset(&hooks, 0, sizeof hooks);
}

void *broc_malloc(size_t size)
{
    return hooks.alloc ? hooks.alloc(size) : defaultAlloc(size);
}

void broc_free(void *ptr)
{
    if (!ptr) return;
    if (hooks.release) hooks.release(ptr);
    else defaultRelease(ptr);
}

#ifndef BROC_NO_DECODER
/* As Brotli's own, but with the state in allocated memory: it has it on the stack,
 * which takes more than the 4 KB an Amiga program may have. */
BrotliDecoderResult BrotliDecoderDecompress(size_t encoded_size,
    const uint8_t encoded_buffer[BROTLI_ARRAY_PARAM(encoded_size)], size_t *decoded_size,
    uint8_t decoded_buffer[BROTLI_ARRAY_PARAM(*decoded_size)])
{
    size_t total = 0, room = *decoded_size;
    BrotliDecoderResult r = BROTLI_DECODER_RESULT_ERROR;
    BrotliDecoderState *s = BrotliDecoderCreateInstance(NULL, NULL, NULL);
    if (s) {
        r = BrotliDecoderDecompressStream(s, &encoded_size, &encoded_buffer, &room, &decoded_buffer, &total);
        BrotliDecoderDestroyInstance(s);
    }
    *decoded_size = total;
    return r == BROTLI_DECODER_RESULT_SUCCESS ? r : BROTLI_DECODER_RESULT_ERROR;
}
#endif
