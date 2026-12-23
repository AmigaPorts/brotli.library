/* What Brotli gets instead of the C library's memory and log2(). The makefiles
 * include this before each of its files, which stay unmodified. */
#ifndef BROCORE_H
#define BROCORE_H
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

typedef struct {
    void *(*alloc)(size_t size);  /* NULL on failure */
    void  (*release)(void *ptr);  /* never called with NULL */
} broc_allocator;

/* Install allocation hooks. Call once before any other call, never while other
 * tasks are inside the codec. NULL restores the C library, or with
 * BROC_NO_STDLIB makes every allocation fail. */
void broc_set_allocator(const broc_allocator *a);
void *broc_malloc(size_t size);
void  broc_free(void *ptr);

/* For whole numbers from 256 to 2^32 - 1, which is all the packer asks for. It is
 * within 0.0000005 of the real value, the same on every machine, and fast. */
double broc_log2(double v);

#ifdef BROC_WRAP
#undef log2
#define log2   broc_log2
#define malloc broc_malloc
#define free   broc_free
/* A library must not end its caller. With BROTLI_ENCODER_CLEANUP_ON_OOM all that is
 * left is a check marked "Should never happen". */
#ifndef BROTLI_ENCODER_CLEANUP_ON_OOM
#error Brotli would call exit() when memory runs out
#endif
#define exit(code) ((void)0)
/* brocore.c has another that does not need 5 KB of stack. */
#define BrotliDecoderDecompress broc_unused_decompress
/* bropack.c has others that notice when memory runs out. */
#define BrotliEncoderCompressStream broc_unchecked_stream
#define BrotliEncoderCompress broc_unused_compress
#endif
#endif
