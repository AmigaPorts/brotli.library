/* The fixed files in tests/corpus, unpacked in small pieces, and what packing must give.
 *   test_corpus DIR        DIR ends with "/" or ":"
 *   test_corpus DIR unpack only the first part, without the packer
 *   test_corpus DIR make   write DIR/packed.txt again, for a new Brotli that packs
 *                          differently */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef __amigaos__
#include <proto/exec.h>
#include <proto/brotli.h>
struct Library *BrotliBase;
#else
#include <brotli/decode.h>
#include <brotli/encode.h>
#endif

static char path[200];
static const char *dir;
static int checks, failures;

static uint32_t crc(uint32_t c, const uint8_t *p, size_t n)
{
    static uint32_t table[256];
    if (!table[1]) {
        uint32_t i, k, t;
        for (i = 0; i < 256; i++) {
            for (t = i, k = 0; k < 8; k++) t = t & 1 ? t >> 1 ^ 0xEDB88320 : t >> 1;
            table[i] = t;
        }
    }
    for (c = ~c; n--; ) c = table[(c ^ *p++) & 255] ^ c >> 8;
    return ~c;
}

static FILE *open_in(const char *name, const char *mode)
{
    sprintf(path, "%s%s", dir, name);
    return fopen(path, mode);
}

static uint8_t *load(const char *name, size_t *size)
{
    FILE *f = open_in(name, "rb");
    uint8_t *p = NULL;
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    *size = ftell(f);
    rewind(f);
    p = malloc(*size + 1);
    if (p && fread(p, 1, *size, f) != *size) { free(p); p = NULL; }
    fclose(f);
    return p;
}

/* "ok", "error" or "cut", and what came out. */
static const char *unpack(const uint8_t *in, size_t n, const uint8_t *dict, size_t dict_size, int large,
                          size_t *size, uint32_t *sum)
{
    static uint8_t out[3000];
    BrotliDecoderState *s = BrotliDecoderCreateInstance(NULL, NULL, NULL);
    BrotliDecoderResult r = BROTLI_DECODER_RESULT_NEEDS_MORE_INPUT;
    size_t avail = 0;
    *size = 0;
    *sum = 0;
    if (!s) return "no memory";
    if (large) BrotliDecoderSetParameter(s, BROTLI_DECODER_PARAM_LARGE_WINDOW, 1);
    if (dict && !BrotliDecoderAttachDictionary(s, BROTLI_SHARED_DICTIONARY_RAW, dict_size, dict)) return "no dictionary";
    while (r == BROTLI_DECODER_RESULT_NEEDS_MORE_INPUT || r == BROTLI_DECODER_RESULT_NEEDS_MORE_OUTPUT) {
        size_t room = sizeof out;
        uint8_t *to = out;
        if (r == BROTLI_DECODER_RESULT_NEEDS_MORE_INPUT) {
            if (!n) break;
            avail = n < 1000 ? n : 1000;
            n -= avail;
        }
        r = BrotliDecoderDecompressStream(s, &avail, &in, &room, &to, NULL);
        *size += to - out;
        *sum = crc(*sum, out, to - out);
    }
    BrotliDecoderDestroyInstance(s);
    return r == BROTLI_DECODER_RESULT_SUCCESS ? "ok" : r == BROTLI_DECODER_RESULT_ERROR ? "error" : "cut";
}

static void files(void)
{
    char line[200], name[80], want[10], dict_name[80];
    FILE *f = open_in("manifest.txt", "r");
    if (!f) { printf("cannot open %s\n", path); failures++; return; }
    while (fgets(line, sizeof line, f)) {
        unsigned long want_size, want_sum;
        size_t n, size, dict_size = 0;
        uint32_t sum;
        uint8_t *in, *dict = NULL;
        const char *got, *d = strstr(line, " dict=");
        if (sscanf(line, "%79s %9s %lu %lx", name, want, &want_size, &want_sum) != 4) { failures++; break; }
        if (d && sscanf(d, " dict=%79s", dict_name) == 1) dict = load(dict_name, &dict_size);
        in = load(name, &n);
        checks++;
        if (!in || (d && !dict)) { printf("FAIL: cannot read %s\n", name); failures++; continue; }
        got = unpack(in, n, dict, dict_size, strstr(line, " large") != NULL, &size, &sum);
        if ((*want == 'e' ? !strcmp(got, "ok") : strcmp(got, want)) || (*want == 'o' && (size != want_size || sum != want_sum))) {
            printf("FAIL: %s: %s, %lu bytes, %08lx\n", name, got, (unsigned long)size, (unsigned long)sum);
            failures++;
        }
        free(in);
        free(dict);
    }
    fclose(f);
}

/* Packs what is in text-5.br and mixed.br, at the qualities that fit in 8 MB. */
static void packing(int make)
{
    static const char *const names[] = { "text-5.br", "mixed.br" };
    FILE *f = open_in("packed.txt", make ? "w" : "r");
    int i, q;
    if (!f) { printf("cannot open %s\n", path); failures++; return; }
    for (i = 0; i < 2; i++) {
        size_t n, size = 70000, cap = 80000;
        uint8_t *in = load(names[i], &n), *data = malloc(size), *out = malloc(cap);
        if (!in || !data || !out || !BrotliDecoderDecompress(n, in, &size, data)) { failures++; break; }
        for (q = 0; q <= 11; q++) {
            char want[100], got[100];
            size_t c = cap;
            if (q >= 7 && q <= 9) continue;
            if (!BrotliEncoderCompress(q, 18, BROTLI_MODE_GENERIC, q > 9 ? 20000 : size, data, &c, out)) c = 0;
            sprintf(got, "%s quality %d: %lu %08lx\n", names[i], q, (unsigned long)c, (unsigned long)crc(0, out, c));
            checks++;
            if (make) fputs(got, f);
            else if (!fgets(want, sizeof want, f) || strcmp(want, got)) { printf("FAIL: packed %s", got); failures++; }
        }
        free(in); free(data); free(out);
    }
    fclose(f);
}

int main(int argc, char **argv)
{
    if (argc < 2) return 20;
    dir = argv[1];
#ifdef __amigaos__
    BrotliBase = OpenLibrary((CONST_STRPTR)"brotli.library", 1);
    if (!BrotliBase) { printf("cannot open brotli.library\n"); return 20; }
#endif
    files();
    if (argc < 3 || strcmp(argv[2], "unpack")) packing(argc > 2 && !strcmp(argv[2], "make"));
#ifdef __amigaos__
    CloseLibrary(BrotliBase);
#endif
    printf("corpus: %d checks, %d failures\n", checks, failures);
    return failures ? 20 : 0;
}
