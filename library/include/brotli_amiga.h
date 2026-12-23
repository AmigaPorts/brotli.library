/* Brotli's headers, as brotli.library needs them. <proto/brotli.h> includes this.
 * brotli/decode.h and brotli/encode.h are Brotli's own. */
#ifndef BROTLI_AMIGA_H
#define BROTLI_AMIGA_H
/* For BrotliEncoderEstimatePeakMemoryUsage() and
 * BrotliEncoderGetPreparedDictionarySize(). */
#ifndef BROTLI_BUILD_ENC_EXTRA_API
#define BROTLI_BUILD_ENC_EXTRA_API
#endif
#include <brotli/decode.h>
#include <brotli/encode.h>
#endif
