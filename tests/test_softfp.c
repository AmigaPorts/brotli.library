/* core/softfp.c against the host's own floating point, bit for bit, and broc_log2(). */
#include <math.h>
#include <stdio.h>
#include <string.h>
#define SOFTFP_TEST
#include "../core/softfp.c"
#include "brocore.h"

static unsigned long long checks, failures;
static uint64_t seed = 88172645463325252ull;
static uint64_t rnd(void) { seed ^= seed << 13; seed ^= seed >> 7; seed ^= seed << 17; return seed; }

/* All kinds: any size, near each other, few bits, whole numbers, halfway cases. */
static double number(void)
{
    d64 r = { .u = rnd() };
    unsigned range = rnd() % 4;
    uint32_t e = range == 0 ? 1 + rnd() % 2046 : range == 1 ? 1023 - 3 + rnd() % 6 : 1023 - 60 + rnd() % 120;
    r.u = (r.u & (SIGN | (ONE - 1))) | (uint64_t)e << 52;
    switch (rnd() % 8) {
    case 0: r.u &= ~(uint64_t)0 << (rnd() % 53); break;
    case 1: r.u |= (ONE - 1) & ~(uint64_t)0 >> (12 + rnd() % 52); break;
    case 2: r.f = (double)(uint32_t)rnd(); break;
    case 3: r.f = (double)(int32_t)(rnd() % 2000) - 1000; break;
    case 4: r.f = (float)((int)(rnd() % 100000)) * 0.37f; break;
    }
    return r.f;
}

static void same(const char *what, double a, double b, double got, double want)
{
    d64 g = { got }, w = { want };
    if (!(w.u >> 52 & 0x7FF)) w.u &= SIGN;                /* too small: 0 */
    checks++;
    /* The smallest normal number can come from rounding up one that is not. */
    if (g.u != w.u && (w.u & ~SIGN) != ONE && failures++ < 20)
        printf("FAIL %s %a %a: %a, not %a\n", what, a, b, got, want);
}
static void samef(const char *what, double a, double b, float got, float want)
{
    f32 g = { got }, w = { want };
    if (!(w.u & 0x7F800000)) w.u &= 0x80000000;
    checks++;
    if (g.u != w.u && (w.u & 0x7FFFFFFF) != 0x00800000 && failures++ < 20)
        printf("FAIL %s %a %a: %a, not %a\n", what, a, b, (double)got, (double)want);
}
static void is(const char *what, double a, double b, long got, long want)
{
    checks++;
    if (got != want && failures++ < 20) printf("FAIL %s %a %a: %ld, not %ld\n", what, a, b, got, want);
}
#define SIGNOF(x) ((x) > 0) - ((x) < 0)

int main(int argc, char **argv)
{
    long i, n = argc > 1 ? atol(argv[1]) : 5000000;
    double worst = 0;
    for (i = 0; i < n; i++) {
        double a = number(), b = i % 16 ? number() : i % 32 ? 0.0 : i % 64 ? -0.0 : a;
        float fa = (float)a, fb = (float)b;
        uint32_t u = (uint32_t)rnd() >> rnd() % 32;
        if (i % 7 == 0) b = nextafter(a, i % 2 ? 1e300 : -1e300);
        if (i % 11 == 0) b = -b;
        if (a && !isnormal(a)) a = 1;
        if (b && !isnormal(b)) b = 1;
        same("add", a, b, test_adddf3(a, b), a + b);
        same("sub", a, b, test_subdf3(a, b), a - b);
        same("mul", a, b, test_muldf3(a, b), a * b);
        if (b) same("div", a, b, test_divdf3(a, b), a / b);
        is("compare", a, b, test_ltdf2(a, b), (a > b) - (a < b));
        samef("trunc", a, 0, test_truncdfsf2(a), (float)a);
        same("unsigned", u, 0, test_floatunsidf(u), (double)u);
        same("signed", (int32_t)u, 0, test_floatsidf((int32_t)u), (double)(int32_t)u);
        samef("unsigned f", u, 0, test_floatunsisf(u), (float)u);
        if (a > -1 && a < 4294967296.0) is("to unsigned", a, 0, test_fixunsdfsi(a), (uint32_t)a);
        if (a > -2147483649.0 && a < 2147483648.0) is("to signed", a, 0, test_fixdfsi(a), (int32_t)a);
        if (isfinite(fa) && isfinite(fb) && (!fa || isnormal(fa)) && (!fb || isnormal(fb))) {
            same("extend", fa, 0, test_extendsfdf2(fa), (double)fa);
            samef("add f", fa, fb, test_addsf3(fa, fb), fa + fb);
            samef("sub f", fa, fb, test_subsf3(fa, fb), fa - fb);
            samef("mul f", fa, fb, test_mulsf3(fa, fb), fa * fb);
            if (fb) samef("div f", fa, fb, test_divsf3(fa, fb), fa / fb);
            is("compare f", fa, fb, test_gesf2(fa, fb), (fa > fb) - (fa < fb));
        }
    }
    for (i = 256; i < 0xFFFFFFFFl; i += 1 + i / 100000) {
        double off = fabs(broc_log2((double)i) - log2((double)i));
        if (off > worst) worst = off;
    }
    checks++;
    if (worst > 5e-7) failures++;
    printf("floating point: %llu checks, %llu failures; log2 is within %.1e\n", checks, failures, worst);
    return failures ? 10 : 0;
}
