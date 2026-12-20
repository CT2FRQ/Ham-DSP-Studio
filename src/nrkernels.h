/* V26 float32 kernels for the WDSP NR5/NR6 network. GPL-2.0-or-later.
 * Same network and weights; only the arithmetic changes (double -> float32 SIMD).
 * SSE2 is the x64 baseline. AVX2+FMA is selected at run time when available. */
#ifndef NR_KERNELS_H
#define NR_KERNELS_H
typedef struct {
    /* y[rows] += W[cols][rows] * x[cols]; W is stored column by column. */
    void (*mv)(float* y, const float* w, const float* x, int rows, int cols);
    /* GRU update of h[n] from input part gi[3n] and recurrent part gh[3n]. */
    void (*gru)(float* h, const float* gi, const float* gh, int n);
    /* y[f] += sum of w[0..4] * (e[f], o[f], e[f+1], o[f+1], e[f+2]) */
    void (*conv5)(float* y, const float* e, const float* o, const float* w, int n);
    /* transposed: spreads x over the even/odd accumulators */
    void (*convt5)(float* e, float* o, const float* x, const float* w, int n);
    const char* name;
} nr_kernels;
#ifdef __cplusplus
extern "C" {
#endif
const nr_kernels* nr_kernels_get(void);
/* 0 = automatic, 1 = force SSE2 (tests). */
const nr_kernels* nr_kernels_force(int level);
#ifdef __cplusplus
}
#endif
#endif
