/* Packing, with a check that Brotli lacks. If there is no memory for its first buffer,
 * 1.2.1 drops the data and reports success, with a valid file of nothing. */
#include <string.h>
#include "enc/state.h"
#include <brotli/encode.h>
#include "brocore.h"

/* Brotli's own, renamed by brocore.h. */
BROTLI_BOOL broc_unchecked_stream(BrotliEncoderState *s, BrotliEncoderOperation op, size_t *available_in,
    const uint8_t **next_in, size_t *available_out, uint8_t **next_out, size_t *total_out);

BROTLI_BOOL BrotliEncoderCompressStream(BrotliEncoderState *s, BrotliEncoderOperation op, size_t *available_in,
    const uint8_t **next_in, size_t *available_out, uint8_t **next_out, size_t *total_out)
{
    return broc_unchecked_stream(s, op, available_in, next_in, available_out, next_out, total_out) &&
           !BROTLI_IS_OOM(&s->memory_manager_);
}

/* The data as it is, in blocks of up to 64 KB. */
static size_t store(const uint8_t *in, size_t size, uint8_t *out)
{
    uint8_t *p = out;
    *p++ = 0x21; *p++ = 0x03;                           /* 1 KB window, padding */
    while (size) {
        uint32_t n = size > 0x10000 ? 0x10000 : (uint32_t)size, head = (n - 1) << 3 | 1UL << 19;
        *p++ = (uint8_t)head; *p++ = (uint8_t)(head >> 8); *p++ = (uint8_t)(head >> 16);
        memcpy(p, in, n);
        p += n; in += n; size -= n;
    }
    *p++ = 3;                                           /* the end */
    return p - out;
}

/* As Brotli's, but with the function above. */
BROTLI_BOOL BrotliEncoderCompress(int quality, int lgwin, BrotliEncoderMode mode, size_t input_size,
    const uint8_t input_buffer[BROTLI_ARRAY_PARAM(input_size)], size_t *encoded_size,
    uint8_t encoded_buffer[BROTLI_ARRAY_PARAM(*encoded_size)])
{
    size_t room = *encoded_size, most = BrotliEncoderMaxCompressedSize(input_size), total = 0;
    size_t avail_in = input_size, avail_out = room;
    const uint8_t *next_in = input_buffer;
    uint8_t *next_out = encoded_buffer;
    BROTLI_BOOL ok;
    BrotliEncoderState *s;
    if (!room) return BROTLI_FALSE;
    if (!input_size) {
        *encoded_size = 1;
        *encoded_buffer = 6;
        return BROTLI_TRUE;
    }
    s = BrotliEncoderCreateInstance(NULL, NULL, NULL);
    if (!s) {
        *encoded_size = 0;                              /* Brotli leaves it as it was */
        return BROTLI_FALSE;
    }
    BrotliEncoderSetParameter(s, BROTLI_PARAM_QUALITY, (uint32_t)quality);
    BrotliEncoderSetParameter(s, BROTLI_PARAM_LGWIN, (uint32_t)lgwin);
    BrotliEncoderSetParameter(s, BROTLI_PARAM_MODE, (uint32_t)mode);
    BrotliEncoderSetParameter(s, BROTLI_PARAM_SIZE_HINT, (uint32_t)input_size);
    if (lgwin > BROTLI_MAX_WINDOW_BITS) BrotliEncoderSetParameter(s, BROTLI_PARAM_LARGE_WINDOW, BROTLI_TRUE);
    ok = BrotliEncoderCompressStream(s, BROTLI_OPERATION_FINISH, &avail_in, &next_in, &avail_out, &next_out, &total) &&
         BrotliEncoderIsFinished(s) && !(most && total > most);
    BrotliEncoderDestroyInstance(s);
    if (!ok) {
        ok = most && room >= most;
        total = ok ? store(input_buffer, input_size, encoded_buffer) : 0;
    }
    *encoded_size = total;
    return ok;
}
