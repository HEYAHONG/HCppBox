/*
 * FFT code.
 *
 * ==========================(LICENSE BEGIN)============================
 *
 * Copyright (c) 2017-2019  Falcon Project
 *
 * Permission is hereby granted, free of charge, to any person obtaining
 * a copy of this software and associated documentation files (the
 * "Software"), to deal in the Software without restriction, including
 * without limitation the rights to use, copy, modify, merge, publish,
 * distribute, sublicense, and/or sell copies of the Software, and to
 * permit persons to whom the Software is furnished to do so, subject to
 * the following conditions:
 *
 * The above copyright notice and this permission notice shall be
 * included in all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,
 * EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF
 * MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.
 * IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY
 * CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,
 * TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE
 * SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
 *
 * ===========================(LICENSE END)=============================
 *
 * @author   Thomas Pornin <thomas.pornin@nccgroup.com>
 */

#include "inner.h"

/*
 * Rules for complex number macros:
 * --------------------------------
 *
 * Operand order is: destination, source1, source2...
 *
 * Each operand is a real and an imaginary part.
 *
 * All overlaps are allowed.
 */

/*
 * Addition of two complex numbers (d = a + b).
 */
#define HFALCON_FPC_ADD(d_re, d_im, a_re, a_im, b_re, b_im)   do { \
        hfalcon_fpr fpct_re, fpct_im; \
        fpct_re = hfalcon_fpr_add(a_re, b_re); \
        fpct_im = hfalcon_fpr_add(a_im, b_im); \
        (d_re) = fpct_re; \
        (d_im) = fpct_im; \
    } while (0)

/*
 * Subtraction of two complex numbers (d = a - b).
 */
#define HFALCON_FPC_SUB(d_re, d_im, a_re, a_im, b_re, b_im)   do { \
        hfalcon_fpr fpct_re, fpct_im; \
        fpct_re = hfalcon_fpr_sub(a_re, b_re); \
        fpct_im = hfalcon_fpr_sub(a_im, b_im); \
        (d_re) = fpct_re; \
        (d_im) = fpct_im; \
    } while (0)

/*
 * Multplication of two complex numbers (d = a * b).
 */
#define HFALCON_FPC_MUL(d_re, d_im, a_re, a_im, b_re, b_im)   do { \
        hfalcon_fpr fpct_a_re, fpct_a_im; \
        hfalcon_fpr fpct_b_re, fpct_b_im; \
        hfalcon_fpr fpct_d_re, fpct_d_im; \
        fpct_a_re = (a_re); \
        fpct_a_im = (a_im); \
        fpct_b_re = (b_re); \
        fpct_b_im = (b_im); \
        fpct_d_re = hfalcon_fpr_sub( \
                             hfalcon_fpr_mul(fpct_a_re, fpct_b_re), \
                             hfalcon_fpr_mul(fpct_a_im, fpct_b_im)); \
        fpct_d_im = hfalcon_fpr_add( \
                             hfalcon_fpr_mul(fpct_a_re, fpct_b_im), \
                             hfalcon_fpr_mul(fpct_a_im, fpct_b_re)); \
        (d_re) = fpct_d_re; \
        (d_im) = fpct_d_im; \
    } while (0)

/*
 * Squaring of a complex number (d = a * a).
 */
#define HFALCON_FPC_SQR(d_re, d_im, a_re, a_im)   do { \
        hfalcon_fpr fpct_a_re, fpct_a_im; \
        hfalcon_fpr fpct_d_re, fpct_d_im; \
        fpct_a_re = (a_re); \
        fpct_a_im = (a_im); \
        fpct_d_re = hfalcon_fpr_sub(hfalcon_fpr_sqr(fpct_a_re), hfalcon_fpr_sqr(fpct_a_im)); \
        fpct_d_im = hfalcon_fpr_double(hfalcon_fpr_mul(fpct_a_re, fpct_a_im)); \
        (d_re) = fpct_d_re; \
        (d_im) = fpct_d_im; \
    } while (0)

/*
 * Inversion of a complex number (d = 1 / a).
 */
#define HFALCON_FPC_INV(d_re, d_im, a_re, a_im)   do { \
        hfalcon_fpr fpct_a_re, fpct_a_im; \
        hfalcon_fpr fpct_d_re, fpct_d_im; \
        hfalcon_fpr fpct_m; \
        fpct_a_re = (a_re); \
        fpct_a_im = (a_im); \
        fpct_m = hfalcon_fpr_add(hfalcon_fpr_sqr(fpct_a_re), hfalcon_fpr_sqr(fpct_a_im)); \
        fpct_m = hfalcon_fpr_inv(fpct_m); \
        fpct_d_re = hfalcon_fpr_mul(fpct_a_re, fpct_m); \
        fpct_d_im = hfalcon_fpr_mul(hfalcon_fpr_neg(fpct_a_im), fpct_m); \
        (d_re) = fpct_d_re; \
        (d_im) = fpct_d_im; \
    } while (0)

/*
 * Division of complex numbers (d = a / b).
 */
#define HFALCON_FPC_DIV(d_re, d_im, a_re, a_im, b_re, b_im)   do { \
        hfalcon_fpr fpct_a_re, fpct_a_im; \
        hfalcon_fpr fpct_b_re, fpct_b_im; \
        hfalcon_fpr fpct_d_re, fpct_d_im; \
        hfalcon_fpr fpct_m; \
        fpct_a_re = (a_re); \
        fpct_a_im = (a_im); \
        fpct_b_re = (b_re); \
        fpct_b_im = (b_im); \
        fpct_m = hfalcon_fpr_add(hfalcon_fpr_sqr(fpct_b_re), hfalcon_fpr_sqr(fpct_b_im)); \
        fpct_m = hfalcon_fpr_inv(fpct_m); \
        fpct_b_re = hfalcon_fpr_mul(fpct_b_re, fpct_m); \
        fpct_b_im = hfalcon_fpr_mul(hfalcon_fpr_neg(fpct_b_im), fpct_m); \
        fpct_d_re = hfalcon_fpr_sub( \
                             hfalcon_fpr_mul(fpct_a_re, fpct_b_re), \
                             hfalcon_fpr_mul(fpct_a_im, fpct_b_im)); \
        fpct_d_im = hfalcon_fpr_add( \
                             hfalcon_fpr_mul(fpct_a_re, fpct_b_im), \
                             hfalcon_fpr_mul(fpct_a_im, fpct_b_re)); \
        (d_re) = fpct_d_re; \
        (d_im) = fpct_d_im; \
    } while (0)

/*
 * Let w = exp(i*pi/N); w is a primitive 2N-th root of 1. We define the
 * values w_j = w^(2j+1) for all j from 0 to N-1: these are the roots
 * of X^N+1 in the field of complex numbers. A crucial property is that
 * w_{N-1-j} = conj(w_j) = 1/w_j for all j.
 *
 * FFT representation of a polynomial f (taken modulo X^N+1) is the
 * set of values f(w_j). Since f is real, conj(f(w_j)) = f(conj(w_j)),
 * thus f(w_{N-1-j}) = conj(f(w_j)). We thus store only half the values,
 * for j = 0 to N/2-1; the other half can be recomputed easily when (if)
 * needed. A consequence is that FFT representation has the same size
 * as normal representation: N/2 complex numbers use N real numbers (each
 * complex number is the combination of a real and an imaginary part).
 *
 * We use a specific ordering which makes computations easier. Let rev()
 * be the bit-reversal function over log(N) bits. For j in 0..N/2-1, we
 * store the real and imaginary parts of f(w_j) in slots:
 *
 *    Re(f(w_j)) -> slot rev(j)/2
 *    Im(f(w_j)) -> slot rev(j)/2+N/2
 *
 * (Note that rev(j) is even for j < N/2.)
 */

/* see inner.h */
void
hfalcon_FFT(hfalcon_fpr *f, unsigned logn) {
    /*
     * FFT algorithm in bit-reversal order uses the following
     * iterative algorithm:
     *
     *   t = N
     *   for m = 1; m < N; m *= 2:
     *       ht = t/2
     *       for i1 = 0; i1 < m; i1 ++:
     *           j1 = i1 * t
     *           s = GM[m + i1]
     *           for j = j1; j < (j1 + ht); j ++:
     *               x = f[j]
     *               y = s * f[j + ht]
     *               f[j] = x + y
     *               f[j + ht] = x - y
     *       t = ht
     *
     * GM[k] contains w^rev(k) for primitive root w = exp(i*pi/N).
     *
     * In the description above, f[] is supposed to contain complex
     * numbers. In our in-memory representation, the real and
     * imaginary parts of f[k] are in array slots k and k+N/2.
     *
     * We only keep the first half of the complex numbers. We can
     * see that after the first iteration, the first and second halves
     * of the array of complex numbers have separate lives, so we
     * simply ignore the second part.
     */

    unsigned u;
    size_t t, n, hn, m;

    /*
     * First iteration: compute f[j] + i * f[j+N/2] for all j < N/2
     * (because GM[1] = w^rev(1) = w^(N/2) = i).
     * In our chosen representation, this is a no-op: everything is
     * already where it should be.
     */

    /*
     * Subsequent iterations are truncated to use only the first
     * half of values.
     */
    n = (size_t)1 << logn;
    hn = n >> 1;
    t = hn;
    for (u = 1, m = 2; u < logn; u ++, m <<= 1) {
        size_t ht, hm, i1, j1;

        ht = t >> 1;
        hm = m >> 1;
        for (i1 = 0, j1 = 0; i1 < hm; i1 ++, j1 += t) {
            size_t j, j2;

            j2 = j1 + ht;
            hfalcon_fpr s_re, s_im;

            s_re = hfalcon_fpr_gm_tab[((m + i1) << 1) + 0];
            s_im = hfalcon_fpr_gm_tab[((m + i1) << 1) + 1];
            for (j = j1; j < j2; j ++) {
                hfalcon_fpr x_re, x_im, y_re, y_im;

                x_re = f[j];
                x_im = f[j + hn];
                y_re = f[j + ht];
                y_im = f[j + ht + hn];
                HFALCON_FPC_MUL(y_re, y_im, y_re, y_im, s_re, s_im);
                HFALCON_FPC_ADD(f[j], f[j + hn],
                        x_re, x_im, y_re, y_im);
                HFALCON_FPC_SUB(f[j + ht], f[j + ht + hn],
                        x_re, x_im, y_re, y_im);
            }
        }
        t = ht;
    }
}

/* see inner.h */
void
hfalcon_iFFT(hfalcon_fpr *f, unsigned logn) {
    /*
     * Inverse FFT algorithm in bit-reversal order uses the following
     * iterative algorithm:
     *
     *   t = 1
     *   for m = N; m > 1; m /= 2:
     *       hm = m/2
     *       dt = t*2
     *       for i1 = 0; i1 < hm; i1 ++:
     *           j1 = i1 * dt
     *           s = iGM[hm + i1]
     *           for j = j1; j < (j1 + t); j ++:
     *               x = f[j]
     *               y = f[j + t]
     *               f[j] = x + y
     *               f[j + t] = s * (x - y)
     *       t = dt
     *   for i1 = 0; i1 < N; i1 ++:
     *       f[i1] = f[i1] / N
     *
     * iGM[k] contains (1/w)^rev(k) for primitive root w = exp(i*pi/N)
     * (actually, iGM[k] = 1/GM[k] = conj(GM[k])).
     *
     * In the main loop (not counting the final division loop), in
     * all iterations except the last, the first and second half of f[]
     * (as an array of complex numbers) are separate. In our chosen
     * representation, we do not keep the second half.
     *
     * The last iteration recombines the recomputed half with the
     * implicit half, and should yield only real numbers since the
     * target polynomial is real; moreover, s = i at that step.
     * Thus, when considering x and y:
     *    y = conj(x) since the final f[j] must be real
     *    Therefore, f[j] is filled with 2*Re(x), and f[j + t] is
     *    filled with 2*Im(x).
     * But we already have Re(x) and Im(x) in array slots j and j+t
     * in our chosen representation. That last iteration is thus a
     * simple doubling of the values in all the array.
     *
     * We make the last iteration a no-op by tweaking the final
     * division into a division by N/2, not N.
     */
    size_t u, n, hn, t, m;

    n = (size_t)1 << logn;
    t = 1;
    m = n;
    hn = n >> 1;
    for (u = logn; u > 1; u --) {
        size_t hm, dt, i1, j1;

        hm = m >> 1;
        dt = t << 1;
        for (i1 = 0, j1 = 0; j1 < hn; i1 ++, j1 += dt) {
            size_t j, j2;

            j2 = j1 + t;
            hfalcon_fpr s_re, s_im;

            s_re = hfalcon_fpr_gm_tab[((hm + i1) << 1) + 0];
            s_im = hfalcon_fpr_neg(hfalcon_fpr_gm_tab[((hm + i1) << 1) + 1]);
            for (j = j1; j < j2; j ++) {
                hfalcon_fpr x_re, x_im, y_re, y_im;

                x_re = f[j];
                x_im = f[j + hn];
                y_re = f[j + t];
                y_im = f[j + t + hn];
                HFALCON_FPC_ADD(f[j], f[j + hn],
                        x_re, x_im, y_re, y_im);
                HFALCON_FPC_SUB(x_re, x_im, x_re, x_im, y_re, y_im);
                HFALCON_FPC_MUL(f[j + t], f[j + t + hn],
                        x_re, x_im, s_re, s_im);
            }
        }
        t = dt;
        m = hm;
    }

    /*
     * Last iteration is a no-op, provided that we divide by N/2
     * instead of N. We need to make a special case for logn = 0.
     */
    if (logn > 0) {
        hfalcon_fpr ni;

        ni = hfalcon_fpr_p2_tab[logn];
        for (u = 0; u < n; u ++) {
            f[u] = hfalcon_fpr_mul(f[u], ni);
        }
    }
}

/* see inner.h */
void
hfalcon_poly_add(
    hfalcon_fpr *a, const hfalcon_fpr *b, unsigned logn) {
    size_t n, u;

    n = (size_t)1 << logn;
    for (u = 0; u < n; u ++) {
        a[u] = hfalcon_fpr_add(a[u], b[u]);
    }
}

/* see inner.h */
void
hfalcon_poly_sub(
    hfalcon_fpr *a, const hfalcon_fpr *b, unsigned logn) {
    size_t n, u;

    n = (size_t)1 << logn;
    for (u = 0; u < n; u ++) {
        a[u] = hfalcon_fpr_sub(a[u], b[u]);
    }
}

/* see inner.h */
void
hfalcon_poly_neg(hfalcon_fpr *a, unsigned logn) {
    size_t n, u;

    n = (size_t)1 << logn;
    for (u = 0; u < n; u ++) {
        a[u] = hfalcon_fpr_neg(a[u]);
    }
}

/* see inner.h */
void
hfalcon_poly_adj_fft(hfalcon_fpr *a, unsigned logn) {
    size_t n, u;

    n = (size_t)1 << logn;
    for (u = (n >> 1); u < n; u ++) {
        a[u] = hfalcon_fpr_neg(a[u]);
    }
}

/* see inner.h */
void
hfalcon_poly_mul_fft(
    hfalcon_fpr *a, const hfalcon_fpr *b, unsigned logn) {
    size_t n, hn, u;

    n = (size_t)1 << logn;
    hn = n >> 1;
    for (u = 0; u < hn; u ++) {
        hfalcon_fpr a_re, a_im, b_re, b_im;

        a_re = a[u];
        a_im = a[u + hn];
        b_re = b[u];
        b_im = b[u + hn];
        HFALCON_FPC_MUL(a[u], a[u + hn], a_re, a_im, b_re, b_im);
    }
}

/* see inner.h */
void
hfalcon_poly_muladj_fft(
    hfalcon_fpr *a, const hfalcon_fpr *b, unsigned logn) {
    size_t n, hn, u;

    n = (size_t)1 << logn;
    hn = n >> 1;
    for (u = 0; u < hn; u ++) {
        hfalcon_fpr a_re, a_im, b_re, b_im;

        a_re = a[u];
        a_im = a[u + hn];
        b_re = b[u];
        b_im = hfalcon_fpr_neg(b[u + hn]);
        HFALCON_FPC_MUL(a[u], a[u + hn], a_re, a_im, b_re, b_im);
    }
}

/* see inner.h */
void
hfalcon_poly_mulselfadj_fft(hfalcon_fpr *a, unsigned logn) {
    /*
     * Since each coefficient is multiplied with its own conjugate,
     * the result contains only real values.
     */
    size_t n, hn, u;

    n = (size_t)1 << logn;
    hn = n >> 1;
    for (u = 0; u < hn; u ++) {
        hfalcon_fpr a_re, a_im;

        a_re = a[u];
        a_im = a[u + hn];
        a[u] = hfalcon_fpr_add(hfalcon_fpr_sqr(a_re), hfalcon_fpr_sqr(a_im));
        a[u + hn] = hfalcon_fpr_zero;
    }
}

/* see inner.h */
void
hfalcon_poly_mulconst(hfalcon_fpr *a, hfalcon_fpr x, unsigned logn) {
    size_t n, u;

    n = (size_t)1 << logn;
    for (u = 0; u < n; u ++) {
        a[u] = hfalcon_fpr_mul(a[u], x);
    }
}

/* see inner.h */
void
hfalcon_poly_invnorm2_fft(hfalcon_fpr *d,
        const hfalcon_fpr *a, const hfalcon_fpr *b, unsigned logn) {
    size_t n, hn, u;

    n = (size_t)1 << logn;
    hn = n >> 1;
    for (u = 0; u < hn; u ++) {
        hfalcon_fpr a_re, a_im;
        hfalcon_fpr b_re, b_im;

        a_re = a[u];
        a_im = a[u + hn];
        b_re = b[u];
        b_im = b[u + hn];
        d[u] = hfalcon_fpr_inv(hfalcon_fpr_add(
                           hfalcon_fpr_add(hfalcon_fpr_sqr(a_re), hfalcon_fpr_sqr(a_im)),
                           hfalcon_fpr_add(hfalcon_fpr_sqr(b_re), hfalcon_fpr_sqr(b_im))));
    }
}

/* see inner.h */
void
hfalcon_poly_add_muladj_fft(hfalcon_fpr *d,
        const hfalcon_fpr *F, const hfalcon_fpr *G,
        const hfalcon_fpr *f, const hfalcon_fpr *g, unsigned logn) {
    size_t n, hn, u;

    n = (size_t)1 << logn;
    hn = n >> 1;
    for (u = 0; u < hn; u ++) {
        hfalcon_fpr F_re, F_im, G_re, G_im;
        hfalcon_fpr f_re, f_im, g_re, g_im;
        hfalcon_fpr a_re, a_im, b_re, b_im;

        F_re = F[u];
        F_im = F[u + hn];
        G_re = G[u];
        G_im = G[u + hn];
        f_re = f[u];
        f_im = f[u + hn];
        g_re = g[u];
        g_im = g[u + hn];

        HFALCON_FPC_MUL(a_re, a_im, F_re, F_im, f_re, hfalcon_fpr_neg(f_im));
        HFALCON_FPC_MUL(b_re, b_im, G_re, G_im, g_re, hfalcon_fpr_neg(g_im));
        d[u] = hfalcon_fpr_add(a_re, b_re);
        d[u + hn] = hfalcon_fpr_add(a_im, b_im);
    }
}

/* see inner.h */
void
hfalcon_poly_mul_autoadj_fft(
    hfalcon_fpr *a, const hfalcon_fpr *b, unsigned logn) {
    size_t n, hn, u;

    n = (size_t)1 << logn;
    hn = n >> 1;
    for (u = 0; u < hn; u ++) {
        a[u] = hfalcon_fpr_mul(a[u], b[u]);
        a[u + hn] = hfalcon_fpr_mul(a[u + hn], b[u]);
    }
}

/* see inner.h */
void
hfalcon_poly_div_autoadj_fft(
    hfalcon_fpr *a, const hfalcon_fpr *b, unsigned logn) {
    size_t n, hn, u;

    n = (size_t)1 << logn;
    hn = n >> 1;
    for (u = 0; u < hn; u ++) {
        hfalcon_fpr ib;

        ib = hfalcon_fpr_inv(b[u]);
        a[u] = hfalcon_fpr_mul(a[u], ib);
        a[u + hn] = hfalcon_fpr_mul(a[u + hn], ib);
    }
}

/* see inner.h */
void
hfalcon_poly_LDL_fft(
    const hfalcon_fpr *g00,
    hfalcon_fpr *g01, hfalcon_fpr *g11, unsigned logn) {
    size_t n, hn, u;

    n = (size_t)1 << logn;
    hn = n >> 1;
    for (u = 0; u < hn; u ++) {
        hfalcon_fpr g00_re, g00_im, g01_re, g01_im, g11_re, g11_im;
        hfalcon_fpr mu_re, mu_im;

        g00_re = g00[u];
        g00_im = g00[u + hn];
        g01_re = g01[u];
        g01_im = g01[u + hn];
        g11_re = g11[u];
        g11_im = g11[u + hn];
        HFALCON_FPC_DIV(mu_re, mu_im, g01_re, g01_im, g00_re, g00_im);
        HFALCON_FPC_MUL(g01_re, g01_im, mu_re, mu_im, g01_re, hfalcon_fpr_neg(g01_im));
        HFALCON_FPC_SUB(g11[u], g11[u + hn], g11_re, g11_im, g01_re, g01_im);
        g01[u] = mu_re;
        g01[u + hn] = hfalcon_fpr_neg(mu_im);
    }
}

/* see inner.h */
void
hfalcon_poly_split_fft(
    hfalcon_fpr *f0, hfalcon_fpr *f1,
    const hfalcon_fpr *f, unsigned logn) {
    /*
     * The FFT representation we use is in bit-reversed order
     * (element i contains f(w^(rev(i))), where rev() is the
     * bit-reversal function over the ring degree. This changes
     * indexes with regards to the Falcon specification.
     */
    size_t n, hn, qn, u;

    n = (size_t)1 << logn;
    hn = n >> 1;
    qn = hn >> 1;

    /*
     * We process complex values by pairs. For logn = 1, there is only
     * one complex value (the other one is the implicit conjugate),
     * so we add the two lines below because the loop will be
     * skipped.
     */
    f0[0] = f[0];
    f1[0] = f[hn];

    for (u = 0; u < qn; u ++) {
        hfalcon_fpr a_re, a_im, b_re, b_im;
        hfalcon_fpr t_re, t_im;

        a_re = f[(u << 1) + 0];
        a_im = f[(u << 1) + 0 + hn];
        b_re = f[(u << 1) + 1];
        b_im = f[(u << 1) + 1 + hn];

        HFALCON_FPC_ADD(t_re, t_im, a_re, a_im, b_re, b_im);
        f0[u] = hfalcon_fpr_half(t_re);
        f0[u + qn] = hfalcon_fpr_half(t_im);

        HFALCON_FPC_SUB(t_re, t_im, a_re, a_im, b_re, b_im);
        HFALCON_FPC_MUL(t_re, t_im, t_re, t_im,
                hfalcon_fpr_gm_tab[((u + hn) << 1) + 0],
                hfalcon_fpr_neg(hfalcon_fpr_gm_tab[((u + hn) << 1) + 1]));
        f1[u] = hfalcon_fpr_half(t_re);
        f1[u + qn] = hfalcon_fpr_half(t_im);
    }
}

/* see inner.h */
void
hfalcon_poly_merge_fft(
    hfalcon_fpr *f,
    const hfalcon_fpr *f0, const hfalcon_fpr *f1, unsigned logn) {
    size_t n, hn, qn, u;

    n = (size_t)1 << logn;
    hn = n >> 1;
    qn = hn >> 1;

    /*
     * An extra copy to handle the special case logn = 1.
     */
    f[0] = f0[0];
    f[hn] = f1[0];

    for (u = 0; u < qn; u ++) {
        hfalcon_fpr a_re, a_im, b_re, b_im;
        hfalcon_fpr t_re, t_im;

        a_re = f0[u];
        a_im = f0[u + qn];
        HFALCON_FPC_MUL(b_re, b_im, f1[u], f1[u + qn],
                hfalcon_fpr_gm_tab[((u + hn) << 1) + 0],
                hfalcon_fpr_gm_tab[((u + hn) << 1) + 1]);
        HFALCON_FPC_ADD(t_re, t_im, a_re, a_im, b_re, b_im);
        f[(u << 1) + 0] = t_re;
        f[(u << 1) + 0 + hn] = t_im;
        HFALCON_FPC_SUB(t_re, t_im, a_re, a_im, b_re, b_im);
        f[(u << 1) + 1] = t_re;
        f[(u << 1) + 1 + hn] = t_im;
    }
}
