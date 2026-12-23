// The headers from C++.
#include <stdio.h>
#include <string.h>
#include <proto/exec.h>
#include <proto/brotli.h>

struct Library *BrotliBase;

int main()
{
    static const char text[] = "Only Amiga makes it possible. Only Amiga makes it possible.";
    uint8_t packed[200], back[sizeof text];
    size_t n = sizeof packed, d = sizeof back;
    BrotliBase = OpenLibrary((CONST_STRPTR)"brotli.library", 1);
    if (!BrotliBase) return 20;
    bool ok = BrotliEncoderCompress(5, 16, BROTLI_MODE_TEXT, sizeof text, (const uint8_t *)text, &n, packed) &&
              n < sizeof text &&
              BrotliDecoderDecompress(n, packed, &d, back) == BROTLI_DECODER_RESULT_SUCCESS &&
              d == sizeof text && !memcmp(text, back, d);
    CloseLibrary(BrotliBase);
    printf("C++: %s\n", ok ? "ok" : "FAILED");
    return ok ? 0 : 20;
}
