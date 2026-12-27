/* Just enough of a test framework. A test program is a main() with RUN() lines; it exits 1 if anything failed. */
#pragma once
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static int t_fails, t_here;
static const char *t_name;
#define CHECK(c) do { if (!(c)) { if (t_here++ < 5) printf("  %s:%d: %s: not true: %s\n", __FILE__, __LINE__, t_name, #c); } } while (0)
#define NEAR(a, b, tol) do { double a_ = (a), b_ = (b); if (!(fabs(a_ - b_) <= (tol))) { if (t_here++ < 5) printf("  %s:%d: %s: %s = %g, wanted %s = %g within %g\n", __FILE__, __LINE__, t_name, #a, a_, #b, b_, (double)(tol)); } } while (0)
#define RUN(f) do { t_here = 0; t_name = #f; f(); printf("%s %s\n", t_here ? "FAIL" : "ok  ", #f); t_fails += t_here > 0; } while (0)
#define DONE() return t_fails ? 1 : 0
/* Whole file, or exit. Free it yourself. */
static inline uint8_t *slurp(const char *path, size_t *n)
{
    FILE *f = fopen(path, "rb");
    if (!f) { printf("cannot open %s\n", path); exit(1); }
    fseek(f, 0, SEEK_END); long k = ftell(f); rewind(f);
    uint8_t *b = malloc((size_t)k + 1);
    if (fread(b, 1, (size_t)k, f) != (size_t)k) exit(1);
    fclose(f); *n = (size_t)k;
    return b;
}
/* Compares with golden/<name>.png in RGB565 steps and leaves out/<name>.565 behind for tools/view565.py. */
static inline int golden_diff(const uint16_t *px, const char *name, int tol)
{
    char p[512];
    snprintf(p, sizeof p, "%s/%s.565", TEST_OUT, name);
    FILE *f = fopen(p, "wb");
    if (f) { fwrite(px, 2, 480 * 480, f); fclose(f); }
    snprintf(p, sizeof p, "%s/%s.565", TEST_GOLDEN, name);
    size_t n; uint16_t *g = (uint16_t *)slurp(p, &n);
    int bad = 0;
    for (int i = 0; i < 480 * 480; i++) {
        int a = px[i], b = g[i];
        bad += abs((a >> 11) - (b >> 11)) > tol || abs((a >> 5 & 63) - (b >> 5 & 63)) > tol * 2 || abs((a & 31) - (b & 31)) > tol;
    }
    free(g);
    return bad;
}
