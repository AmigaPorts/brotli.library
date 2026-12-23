/* Between brotli.library and brotlienc.library. Private: it can change with every
 * release, so nothing else may open brotlienc.library.
 *
 * brotlienc.library has one function, at -30:
 *   const struct brotlienc_api *get(ULONG release, const uint8_t *dictionary)(d0,a0)
 * It returns NULL if "release" is not its own. The functions in the table take their
 * arguments on the stack, as C does. They use the dictionary for as long as
 * brotli.library has brotlienc.library open. */
#ifndef BROTLIENC_H
#define BROTLIENC_H
#include <brotli/encode.h>
#include "version.h"

#define BROTLIENC_NAME    "brotlienc.library"
#ifndef BROTLIENC_RELEASE                     /* a test has its own */
#define BROTLIENC_RELEASE ((ULONG)LIB_VERSION << 16 | LIB_REVISION)
#endif

struct brotlienc_api {
    uint32_t (*Version)(void);
    BrotliEncoderState *(*CreateInstance)(brotli_alloc_func, brotli_free_func, void *);
    void (*DestroyInstance)(BrotliEncoderState *);
    BROTLI_BOOL (*SetParameter)(BrotliEncoderState *, BrotliEncoderParameter, uint32_t);
    BROTLI_BOOL (*CompressStream)(BrotliEncoderState *, BrotliEncoderOperation, size_t *,
                                  const uint8_t **, size_t *, uint8_t **, size_t *);
    BROTLI_BOOL (*HasMoreOutput)(BrotliEncoderState *);
    const uint8_t *(*TakeOutput)(BrotliEncoderState *, size_t *);
    BROTLI_BOOL (*IsFinished)(BrotliEncoderState *);
    BROTLI_BOOL (*Compress)(int, int, BrotliEncoderMode, size_t, const uint8_t *, size_t *, uint8_t *);
    size_t (*MaxCompressedSize)(size_t);
    size_t (*EstimatePeakMemoryUsage)(int, int, size_t);
    BrotliEncoderPreparedDictionary *(*PrepareDictionary)(BrotliSharedDictionaryType, size_t,
        const uint8_t *, int, brotli_alloc_func, brotli_free_func, void *);
    void (*DestroyPreparedDictionary)(BrotliEncoderPreparedDictionary *);
    BROTLI_BOOL (*AttachPreparedDictionary)(BrotliEncoderState *, const BrotliEncoderPreparedDictionary *);
    size_t (*GetPreparedDictionarySize)(const BrotliEncoderPreparedDictionary *);
};
#endif
