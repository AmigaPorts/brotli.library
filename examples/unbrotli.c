/* Unpacks a .br file, or anything else that comes in pieces: a page from a web server
 * that sends "Content-Encoding: br", say. unpack_piece() is the part to take over.
 *
 *   unbrotli FROM/A,TO/A
 *
 *   m68k-amigaos-gcc -O2 -o unbrotli unbrotli.c */
#include <dos/dos.h>
#include <proto/dos.h>
#include <proto/exec.h>
#include <proto/brotli.h>

struct Library *BrotliBase;

/* Unpacks what has arrived, and writes all that can be made of it. Any size of piece
 * will do. Returns 1 when the data is complete, 0 if more must come, -1 on an error. */
static int unpack_piece(BrotliDecoderState *s, const UBYTE *data, ULONG size, BPTR out)
{
    const uint8_t *in = data;
    size_t avail = size;
    BrotliDecoderResult r;

    do {
        size_t none = 0, n = 0;
        const uint8_t *p;
        /* Without a buffer for the output, it stays in the decoder's. */
        r = BrotliDecoderDecompressStream(s, &avail, &in, &none, NULL, NULL);
        p = BrotliDecoderTakeOutput(s, &n);             /* n was 0: all there is */
        if (n && Write(out, (APTR)p, n) != (LONG)n) return -1;
    } while (r == BROTLI_DECODER_RESULT_NEEDS_MORE_OUTPUT);

    return r == BROTLI_DECODER_RESULT_SUCCESS ? 1 : r == BROTLI_DECODER_RESULT_NEEDS_MORE_INPUT ? 0 : -1;
}

int main(void)
{
    static UBYTE buffer[2048];
    LONG args[2] = { 0, 0 }, n;
    struct RDArgs *rd = ReadArgs((CONST_STRPTR)"FROM/A,TO/A", args, NULL);
    BPTR in = 0, out = 0;
    int done = -1;

    if (!rd) { PrintFault(IoErr(), (CONST_STRPTR)"unbrotli"); return 20; }
    BrotliBase = OpenLibrary((CONST_STRPTR)"brotli.library", 1);
    if (!BrotliBase) PutStr((CONST_STRPTR)"This needs brotli.library.\n");
    else if (!(in = Open((CONST_STRPTR)args[0], MODE_OLDFILE)) || !(out = Open((CONST_STRPTR)args[1], MODE_NEWFILE)))
        PrintFault(IoErr(), (CONST_STRPTR)"unbrotli");
    else {
        BrotliDecoderState *s = BrotliDecoderCreateInstance(NULL, NULL, NULL);
        done = s ? 0 : -1;
        /* With a socket, this is recv(). */
        while (!done && (n = Read(in, buffer, sizeof buffer)) > 0)
            done = unpack_piece(s, buffer, n, out);
        BrotliDecoderDestroyInstance(s);
        if (done != 1) PutStr((CONST_STRPTR)"The data is damaged or not complete, or there is no memory or disk space.\n");
    }
    if (out) Close(out);
    if (in) Close(in);
    if (BrotliBase) CloseLibrary(BrotliBase);
    FreeArgs(rd);
    return done == 1 ? 0 : 20;
}
