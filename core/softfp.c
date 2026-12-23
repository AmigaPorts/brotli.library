/* Floating point for the packer, under the names GCC calls with -msoft-float. The
 * toolchain's own go through mathieeedoubbas.library, which each task would have to
 * open, and whose results can differ between machines. These are IEEE 754, rounding
 * to nearest, and need nothing. tests/test_softfp.c compares them with real hardware.
 *
 * Numbers too small for the normal range become 0. Infinity and NaN as inputs are not
 * supported, as the packer has none. */
#include <stdint.h>

#ifdef SOFTFP_TEST
#define FN(name) test_##name
#else
#define FN(name) __##name
#endif

typedef union { double f; uint64_t u; } d64;
typedef union { float f; uint32_t u; } f32;

#define SIGN  0x8000000000000000ull
#define ONE   0x0010000000000000ull        /* the bit above the stored fraction */
#define EXP(u)  ((int)((u) >> 52) & 0x7FF)
#define FRAC(u) (((u) & (ONE - 1)) | ONE)

double FN(adddf3)(double a, double b);
double FN(subdf3)(double a, double b);
double FN(muldf3)(double a, double b);
double FN(divdf3)(double a, double b);
double FN(floatunsidf)(uint32_t n);
double FN(floatsidf)(int32_t n);
uint32_t FN(fixunsdfsi)(double a);
int32_t FN(fixdfsi)(double a);
float FN(truncdfsf2)(double a);
double FN(extendsfdf2)(float a);
float FN(addsf3)(float a, float b);
float FN(subsf3)(float a, float b);
float FN(mulsf3)(float a, float b);
float FN(divsf3)(float a, float b);
float FN(floatunsisf)(uint32_t n);
float FN(floatsisf)(int32_t n);

/* m has its top bit at 62, with everything below bit 10 only for rounding. */
static double pack(uint64_t sign, int e, uint64_t m)
{
    d64 r;
    unsigned low = (unsigned)m & 0x3FF;
    m >>= 10;
    if (low > 0x200 || (low == 0x200 && (m & 1))) m++;  /* a carry goes into e below */
    if (e <= 0) r.u = sign;
    else {
        r.u = ((uint64_t)(uint32_t)(e - 1) << 52) + m;
        if (r.u >= 0x7FF0000000000000ull) r.u = 0x7FF0000000000000ull;
        r.u |= sign;
    }
    return r.f;
}

static double normalize(uint64_t sign, int e, uint64_t m)
{
    d64 zero = { .u = 0 };
    if (!m) return zero.f;
    if (!(m >> 32)) { m <<= 31; e -= 31; }
    while (!(m >> 47)) { m <<= 16; e -= 16; }
    while (!(m >> 62)) { m <<= 1; e--; }
    return pack(sign, e, m);
}

double FN(adddf3)(double fa, double fb)
{
    d64 a = { fa }, b = { fb };
    uint64_t ma, mb, sign;
    int ea, n;
    if ((a.u & ~SIGN) < (b.u & ~SIGN)) { d64 t = a; a = b; b = t; }
    if (!EXP(b.u)) {
        if (EXP(a.u)) return a.f;
        a.u &= b.u & SIGN;                              /* -0 only from two of them */
        return a.f;
    }
    sign = a.u & SIGN;
    ea = EXP(a.u);
    n = ea - EXP(b.u);
    ma = FRAC(a.u) << 9;                                /* top bit at 61 */
    mb = FRAC(b.u) << 9;
    if (n > 60) mb = 1;
    else if (n) mb = mb >> n | ((mb & (((uint64_t)1 << n) - 1)) != 0);
    if ((a.u ^ b.u) & SIGN) {
        ma -= mb;
        if (ma >> 61) return pack(sign, ea, ma << 1);
        return normalize(sign, ea + 1, ma);
    }
    ma += mb;
    return ma >> 62 ? pack(sign, ea + 1, ma) : pack(sign, ea, ma << 1);
}

double FN(subdf3)(double a, double b)
{
    d64 n = { b };
    n.u ^= SIGN;
    return FN(adddf3)(a, n.f);
}

/* 32 by 32 bits. A 68060 has no instruction for the whole result, and a 68000 only
 * for 16 by 16. */
static uint64_t mul(uint32_t a, uint32_t b)
{
    uint32_t al = a & 0xFFFF, ah = a >> 16, bl = b & 0xFFFF, bh = b >> 16;
    uint32_t low = al * bl, high = ah * bh, m1 = ah * bl, m2 = al * bh;
    m1 += low >> 16;                                    /* cannot overflow */
    m2 += m1 & 0xFFFF;
    high += (m1 >> 16) + (m2 >> 16);
    return (uint64_t)high << 32 | (m2 << 16 | (low & 0xFFFF));
}

double FN(muldf3)(double fa, double fb)
{
    d64 a = { fa }, b = { fb };
    uint64_t sign = (a.u ^ b.u) & SIGN, ma, mb, high, mid, low;
    uint32_t a1, a0, b1, b0;
    int e = EXP(a.u) + EXP(b.u) - 1023;
    if (!EXP(a.u) || !EXP(b.u)) { a.u = sign; return a.f; }
    ma = FRAC(a.u) << 11;                               /* top bit at 63 */
    mb = FRAC(b.u) << 10;                               /* 62: the product's is 125 or 126 */
    a1 = (uint32_t)(ma >> 32); a0 = (uint32_t)ma;
    b1 = (uint32_t)(mb >> 32); b0 = (uint32_t)mb;
    high = mul(a1, b1);
    low = a0 && b0 ? mul(a0, b0) : 0;
    mid = low >> 32;
    if (b0) { uint64_t p = mul(a1, b0); high += p >> 32; mid += (uint32_t)p; }
    if (a0) { uint64_t p = mul(a0, b1); high += p >> 32; mid += (uint32_t)p; }
    high += mid >> 32;
    high |= ((uint32_t)mid | (uint32_t)low) != 0;
    return high >> 62 ? pack(sign, e + 1, high) : pack(sign, e, high << 1);
}

double FN(divdf3)(double fa, double fb)
{
    d64 a = { fa }, b = { fb };
    uint64_t sign = (a.u ^ b.u) & SIGN, r, d, q = 0;
    int e = EXP(a.u) - EXP(b.u) + 1023, i;
    if (!EXP(a.u)) { a.u = sign; return a.f; }
    if (!EXP(b.u)) { a.u = sign | 0x7FF0000000000000ull; return a.f; }
    r = FRAC(a.u);
    d = FRAC(b.u);
    if (r < d) { r <<= 1; e--; }
    for (i = 0; i < 55; i++) {                          /* 53 bits and two for rounding */
        q <<= 1;
        if (r >= d) { r -= d; q |= 1; }
        r <<= 1;
    }
    return pack(sign, e, q << 8 | (r != 0));
}

double FN(floatunsidf)(uint32_t n)
{
    d64 r = { .u = 0 };
    int e = 1023 + 31;
    if (n) {
        if (!(n >> 16)) { n <<= 16; e -= 16; }
        while (!(n >> 31)) { n <<= 1; e--; }
        r.u = ((uint64_t)(uint32_t)(e - 1) << 52) + ((uint64_t)n << 21);
    }
    return r.f;
}

double FN(floatsidf)(int32_t n)
{
    d64 r;
    r.f = FN(floatunsidf)(n < 0 ? 0 - (uint32_t)n : (uint32_t)n);
    if (n < 0) r.u |= SIGN;
    return r.f;
}

/* Towards 0, for what fits. */
uint32_t FN(fixunsdfsi)(double fa)
{
    d64 a = { fa };
    int e = EXP(a.u) - 1023;
    if (e < 0 || a.u >> 63) return 0;
    if (e > 31) return 0xFFFFFFFF;
    return (uint32_t)(FRAC(a.u) >> 21) >> (31 - e);
}

int32_t FN(fixdfsi)(double fa)
{
    d64 a = { fa };
    uint32_t n;
    int negative = a.u >> 63 != 0;
    a.u &= ~SIGN;
    n = FN(fixunsdfsi)(a.f);
    if (n > 0x7FFFFFFF) return negative ? -0x7FFFFFFF - 1 : 0x7FFFFFFF;
    return negative ? -(int32_t)n : (int32_t)n;
}

float FN(truncdfsf2)(double fa)
{
    d64 a = { fa };
    f32 r;
    uint32_t sign = (uint32_t)(a.u >> 32) & 0x80000000;
    int e = EXP(a.u) - 1023 + 127;
    uint64_t m = FRAC(a.u);
    uint32_t n = (uint32_t)(m >> 29), low = (uint32_t)m & 0x1FFFFFFF;
    if (low > 0x10000000 || (low == 0x10000000 && (n & 1))) n++;
    if (e <= 0) r.u = sign;
    else if (e >= 255) r.u = sign | 0x7F800000;
    else {
        r.u = ((uint32_t)(e - 1) << 23) + n;
        if (r.u > 0x7F800000) r.u = 0x7F800000;
        r.u |= sign;
    }
    return r.f;
}

double FN(extendsfdf2)(float fa)
{
    f32 a = { fa };
    d64 r = { .u = (uint64_t)(a.u & 0x80000000) << 32 };
    if (a.u & 0x7F800000)
        r.u |= ((uint64_t)(a.u & 0x7FFFFFFF) << 29) + ((uint64_t)(1023 - 127) << 52);
    return r.f;
}

/* Through double: with more than twice the bits, rounding again changes nothing. */
float FN(addsf3)(float a, float b) { return FN(truncdfsf2)(FN(adddf3)(FN(extendsfdf2)(a), FN(extendsfdf2)(b))); }
float FN(subsf3)(float a, float b) { return FN(truncdfsf2)(FN(subdf3)(FN(extendsfdf2)(a), FN(extendsfdf2)(b))); }
float FN(mulsf3)(float a, float b) { return FN(truncdfsf2)(FN(muldf3)(FN(extendsfdf2)(a), FN(extendsfdf2)(b))); }
float FN(divsf3)(float a, float b) { return FN(truncdfsf2)(FN(divdf3)(FN(extendsfdf2)(a), FN(extendsfdf2)(b))); }
float FN(floatunsisf)(uint32_t n) { return FN(truncdfsf2)(FN(floatunsidf)(n)); }
float FN(floatsisf)(int32_t n) { return FN(truncdfsf2)(FN(floatsidf)(n)); }

/* Negative, 0 or positive, as a is to b. */
static int compare(double fa, double fb)
{
    d64 a = { fa }, b = { fb };
    int64_t x = a.u & SIGN ? -(int64_t)(a.u & ~SIGN) : (int64_t)a.u;
    int64_t y = b.u & SIGN ? -(int64_t)(b.u & ~SIGN) : (int64_t)b.u;
    return x < y ? -1 : x > y;
}
#define COMPARE(name) \
    int FN(name##df2)(double a, double b); \
    int FN(name##df2)(double a, double b) { return compare(a, b); } \
    int FN(name##sf2)(float a, float b); \
    int FN(name##sf2)(float a, float b) { return compare(FN(extendsfdf2)(a), FN(extendsfdf2)(b)); }
COMPARE(eq)
COMPARE(ne)
COMPARE(lt)
COMPARE(le)
COMPARE(gt)
COMPARE(ge)
