#include "nrkernels.h"
#include <immintrin.h>
#ifdef _MSC_VER
#include <intrin.h>
#define TARGET_AVX2
#else
#include <cpuid.h>
#define TARGET_AVX2 __attribute__((target("avx2,fma")))
#endif
#include <math.h>

/* exp() for |x| <= 87, relative error about 1e-7 (Cephes polynomial). */
#define EXP_HI 87.0f
#define C_LOG2E 1.44269504088896341f
#define C_LN2HI 0.693359375f
#define C_LN2LO -2.12194440e-4f
static const float P[6] = {1.9875691500E-4f,1.3981999507E-3f,8.3334519073E-3f,4.1665795894E-2f,1.6666665459E-1f,5.0000001201E-1f};

/* ---------------- SSE2 ---------------- */
static __m128 exp4(__m128 x) {
    __m128 fx, z, y; __m128i n; int i;
    x = _mm_max_ps(_mm_min_ps(x, _mm_set1_ps(EXP_HI)), _mm_set1_ps(-EXP_HI));
    n = _mm_cvtps_epi32(_mm_mul_ps(x, _mm_set1_ps(C_LOG2E)));
    fx = _mm_cvtepi32_ps(n);
    x = _mm_sub_ps(x, _mm_mul_ps(fx, _mm_set1_ps(C_LN2HI)));
    x = _mm_sub_ps(x, _mm_mul_ps(fx, _mm_set1_ps(C_LN2LO)));
    z = _mm_mul_ps(x, x);
    y = _mm_set1_ps(P[0]);
    for (i = 1; i < 6; i++) y = _mm_add_ps(_mm_mul_ps(y, x), _mm_set1_ps(P[i]));
    y = _mm_add_ps(_mm_add_ps(_mm_mul_ps(y, z), x), _mm_set1_ps(1.0f));
    return _mm_mul_ps(y, _mm_castsi128_ps(_mm_slli_epi32(_mm_add_epi32(n, _mm_set1_epi32(127)), 23)));
}
static void gru_scalar(float* h, const float* gi, const float* gh, int n, int i) {
    for (; i < n; i++) {
        float r = 1.0f / (1.0f + expf(-(gi[i] + gh[i])));
        float z = 1.0f / (1.0f + expf(-(gi[n + i] + gh[n + i])));
        float c = tanhf(gi[2 * n + i] + r * gh[2 * n + i]);
        h[i] = (1.0f - z) * c + z * h[i];
    }
}
static void mv_sse2(float* y, const float* w, const float* x, int rows, int cols) {
    int i, j;
    for (j = 0; j + 3 < cols; j += 4) {
        const float *p = w + j * rows, *q = p + rows, *r = q + rows, *s = r + rows;
        __m128 a = _mm_set1_ps(x[j]), b = _mm_set1_ps(x[j + 1]), c = _mm_set1_ps(x[j + 2]), d = _mm_set1_ps(x[j + 3]);
        for (i = 0; i + 3 < rows; i += 4) {
            __m128 t = _mm_loadu_ps(y + i);
            t = _mm_add_ps(t, _mm_mul_ps(a, _mm_loadu_ps(p + i)));
            t = _mm_add_ps(t, _mm_mul_ps(b, _mm_loadu_ps(q + i)));
            t = _mm_add_ps(t, _mm_mul_ps(c, _mm_loadu_ps(r + i)));
            t = _mm_add_ps(t, _mm_mul_ps(d, _mm_loadu_ps(s + i)));
            _mm_storeu_ps(y + i, t);
        }
        for (; i < rows; i++) y[i] += p[i] * x[j] + q[i] * x[j + 1] + r[i] * x[j + 2] + s[i] * x[j + 3];
    }
    for (; j < cols; j++) { const float* p = w + j * rows; for (i = 0; i < rows; i++) y[i] += p[i] * x[j]; }
}
static void gru_sse2(float* h, const float* gi, const float* gh, int n) {
    const __m128 one = _mm_set1_ps(1.0f), two = _mm_set1_ps(2.0f), zero = _mm_setzero_ps();
    int i;
    for (i = 0; i + 3 < n; i += 4) {
        __m128 r = _mm_div_ps(one, _mm_add_ps(one, exp4(_mm_sub_ps(zero, _mm_add_ps(_mm_loadu_ps(gi + i), _mm_loadu_ps(gh + i))))));
        __m128 z = _mm_div_ps(one, _mm_add_ps(one, exp4(_mm_sub_ps(zero, _mm_add_ps(_mm_loadu_ps(gi + n + i), _mm_loadu_ps(gh + n + i))))));
        __m128 c = _mm_add_ps(_mm_loadu_ps(gi + 2 * n + i), _mm_mul_ps(r, _mm_loadu_ps(gh + 2 * n + i)));
        c = _mm_sub_ps(one, _mm_div_ps(two, _mm_add_ps(one, exp4(_mm_mul_ps(two, c)))));
        _mm_storeu_ps(h + i, _mm_add_ps(_mm_mul_ps(_mm_sub_ps(one, z), c), _mm_mul_ps(z, _mm_loadu_ps(h + i))));
    }
    gru_scalar(h, gi, gh, n, i);
}
static void conv5_sse2(float* y, const float* e, const float* o, const float* w, int n) {
    const __m128 a = _mm_set1_ps(w[0]), b = _mm_set1_ps(w[1]), c = _mm_set1_ps(w[2]), d = _mm_set1_ps(w[3]), g = _mm_set1_ps(w[4]);
    int f;
    for (f = 0; f + 3 < n; f += 4) {
        __m128 t = _mm_loadu_ps(y + f);
        t = _mm_add_ps(t, _mm_mul_ps(a, _mm_loadu_ps(e + f)));
        t = _mm_add_ps(t, _mm_mul_ps(b, _mm_loadu_ps(o + f)));
        t = _mm_add_ps(t, _mm_mul_ps(c, _mm_loadu_ps(e + f + 1)));
        t = _mm_add_ps(t, _mm_mul_ps(d, _mm_loadu_ps(o + f + 1)));
        t = _mm_add_ps(t, _mm_mul_ps(g, _mm_loadu_ps(e + f + 2)));
        _mm_storeu_ps(y + f, t);
    }
    for (; f < n; f++) y[f] += w[0] * e[f] + w[1] * o[f] + w[2] * e[f + 1] + w[3] * o[f + 1] + w[4] * e[f + 2];
}
static void axpy_sse2(float* y, const float* x, float w, int n) {
    const __m128 a = _mm_set1_ps(w); int f;
    for (f = 0; f + 3 < n; f += 4) _mm_storeu_ps(y + f, _mm_add_ps(_mm_loadu_ps(y + f), _mm_mul_ps(a, _mm_loadu_ps(x + f))));
    for (; f < n; f++) y[f] += w * x[f];
}
static void convt5_sse2(float* e, float* o, const float* x, const float* w, int n) {
    axpy_sse2(e, x, w[0], n); axpy_sse2(e + 1, x, w[2], n); axpy_sse2(e + 2, x, w[4], n);
    axpy_sse2(o, x, w[1], n); axpy_sse2(o + 1, x, w[3], n);
}

/* ---------------- AVX2 + FMA ---------------- */
TARGET_AVX2 static __m256 exp8(__m256 x) {
    __m256 fx, z, y; __m256i n; int i;
    x = _mm256_max_ps(_mm256_min_ps(x, _mm256_set1_ps(EXP_HI)), _mm256_set1_ps(-EXP_HI));
    n = _mm256_cvtps_epi32(_mm256_mul_ps(x, _mm256_set1_ps(C_LOG2E)));
    fx = _mm256_cvtepi32_ps(n);
    x = _mm256_fnmadd_ps(fx, _mm256_set1_ps(C_LN2HI), x);
    x = _mm256_fnmadd_ps(fx, _mm256_set1_ps(C_LN2LO), x);
    z = _mm256_mul_ps(x, x);
    y = _mm256_set1_ps(P[0]);
    for (i = 1; i < 6; i++) y = _mm256_fmadd_ps(y, x, _mm256_set1_ps(P[i]));
    y = _mm256_add_ps(_mm256_fmadd_ps(y, z, x), _mm256_set1_ps(1.0f));
    return _mm256_mul_ps(y, _mm256_castsi256_ps(_mm256_slli_epi32(_mm256_add_epi32(n, _mm256_set1_epi32(127)), 23)));
}
TARGET_AVX2 static void mv_avx2(float* y, const float* w, const float* x, int rows, int cols) {
    int i, j;
    for (j = 0; j + 3 < cols; j += 4) {
        const float *p = w + j * rows, *q = p + rows, *r = q + rows, *s = r + rows;
        __m256 a = _mm256_set1_ps(x[j]), b = _mm256_set1_ps(x[j + 1]), c = _mm256_set1_ps(x[j + 2]), d = _mm256_set1_ps(x[j + 3]);
        for (i = 0; i + 7 < rows; i += 8) {
            __m256 t = _mm256_loadu_ps(y + i);
            t = _mm256_fmadd_ps(a, _mm256_loadu_ps(p + i), t);
            t = _mm256_fmadd_ps(b, _mm256_loadu_ps(q + i), t);
            t = _mm256_fmadd_ps(c, _mm256_loadu_ps(r + i), t);
            t = _mm256_fmadd_ps(d, _mm256_loadu_ps(s + i), t);
            _mm256_storeu_ps(y + i, t);
        }
        for (; i < rows; i++) y[i] += p[i] * x[j] + q[i] * x[j + 1] + r[i] * x[j + 2] + s[i] * x[j + 3];
    }
    for (; j < cols; j++) { const float* p = w + j * rows; for (i = 0; i < rows; i++) y[i] += p[i] * x[j]; }
    _mm256_zeroupper();
}
TARGET_AVX2 static void gru_avx2(float* h, const float* gi, const float* gh, int n) {
    const __m256 one = _mm256_set1_ps(1.0f), two = _mm256_set1_ps(2.0f), zero = _mm256_setzero_ps();
    int i;
    for (i = 0; i + 7 < n; i += 8) {
        __m256 r = _mm256_div_ps(one, _mm256_add_ps(one, exp8(_mm256_sub_ps(zero, _mm256_add_ps(_mm256_loadu_ps(gi + i), _mm256_loadu_ps(gh + i))))));
        __m256 z = _mm256_div_ps(one, _mm256_add_ps(one, exp8(_mm256_sub_ps(zero, _mm256_add_ps(_mm256_loadu_ps(gi + n + i), _mm256_loadu_ps(gh + n + i))))));
        __m256 c = _mm256_fmadd_ps(r, _mm256_loadu_ps(gh + 2 * n + i), _mm256_loadu_ps(gi + 2 * n + i));
        c = _mm256_sub_ps(one, _mm256_div_ps(two, _mm256_add_ps(one, exp8(_mm256_mul_ps(two, c)))));
        _mm256_storeu_ps(h + i, _mm256_fmadd_ps(_mm256_sub_ps(one, z), c, _mm256_mul_ps(z, _mm256_loadu_ps(h + i))));
    }
    _mm256_zeroupper();
    gru_scalar(h, gi, gh, n, i);
}
TARGET_AVX2 static void conv5_avx2(float* y, const float* e, const float* o, const float* w, int n) {
    const __m256 a = _mm256_set1_ps(w[0]), b = _mm256_set1_ps(w[1]), c = _mm256_set1_ps(w[2]), d = _mm256_set1_ps(w[3]), g = _mm256_set1_ps(w[4]);
    int f;
    for (f = 0; f + 7 < n; f += 8) {
        __m256 t = _mm256_loadu_ps(y + f);
        t = _mm256_fmadd_ps(a, _mm256_loadu_ps(e + f), t);
        t = _mm256_fmadd_ps(b, _mm256_loadu_ps(o + f), t);
        t = _mm256_fmadd_ps(c, _mm256_loadu_ps(e + f + 1), t);
        t = _mm256_fmadd_ps(d, _mm256_loadu_ps(o + f + 1), t);
        t = _mm256_fmadd_ps(g, _mm256_loadu_ps(e + f + 2), t);
        _mm256_storeu_ps(y + f, t);
    }
    for (; f < n; f++) y[f] += w[0] * e[f] + w[1] * o[f] + w[2] * e[f + 1] + w[3] * o[f + 1] + w[4] * e[f + 2];
    _mm256_zeroupper();
}
TARGET_AVX2 static void axpy_avx2(float* y, const float* x, float w, int n) {
    const __m256 a = _mm256_set1_ps(w); int f;
    for (f = 0; f + 7 < n; f += 8) _mm256_storeu_ps(y + f, _mm256_fmadd_ps(a, _mm256_loadu_ps(x + f), _mm256_loadu_ps(y + f)));
    for (; f < n; f++) y[f] += w * x[f];
}
TARGET_AVX2 static void convt5_avx2(float* e, float* o, const float* x, const float* w, int n) {
    axpy_avx2(e, x, w[0], n); axpy_avx2(e + 1, x, w[2], n); axpy_avx2(e + 2, x, w[4], n);
    axpy_avx2(o, x, w[1], n); axpy_avx2(o + 1, x, w[3], n);
    _mm256_zeroupper();
}

static int has_avx2(void) {
#ifdef _MSC_VER
    int r[4];
    __cpuid(r, 0); if (r[0] < 7) return 0;
    __cpuid(r, 1); if (!(r[2] & (1 << 12)) || !(r[2] & (1 << 27)) || !(r[2] & (1 << 28))) return 0; /* FMA, OSXSAVE, AVX */
    if ((_xgetbv(0) & 6) != 6) return 0;              /* the OS saves the YMM registers */
    __cpuidex(r, 7, 0); return (r[1] & (1 << 5)) != 0;
#else
    __builtin_cpu_init();
    return __builtin_cpu_supports("avx2") && __builtin_cpu_supports("fma");
#endif
}
static const nr_kernels K_SSE2 = {mv_sse2, gru_sse2, conv5_sse2, convt5_sse2, "SSE2"};
static const nr_kernels K_AVX2 = {mv_avx2, gru_avx2, conv5_avx2, convt5_avx2, "AVX2"};
static const nr_kernels* chosen;
const nr_kernels* nr_kernels_force(int level) { chosen = (level == 0 && has_avx2()) ? &K_AVX2 : &K_SSE2; return chosen; }
const nr_kernels* nr_kernels_get(void) { return chosen ? chosen : nr_kernels_force(0); }
