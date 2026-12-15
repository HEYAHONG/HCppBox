#ifndef HFALCON_INNER_H__
#define HFALCON_INNER_H__

/*
 * Internal functions for Falcon. This is not the API intended to be
 * used by applications; instead, this internal API provides all the
 * primitives on which wrappers build to provide external APIs.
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

#include <stdint.h>
#include <string.h>

#include "../hkeccak.h"
#include "../hsecurezero.h"

typedef hkeccak_sponge_t hfalcon_shake256_context_t;

static inline int hfalcon_shake256_init(hfalcon_shake256_context_t *sc) {
    return hkeccak_sponge_init(sc, 136, 0x1f, 24);
}

static inline int hfalcon_shake256_inject(hfalcon_shake256_context_t *sc,
        const void *data, size_t len) {
    return hkeccak_sponge_absorb(sc, (const uint8_t *)data, len);
}

static inline int hfalcon_shake256_flip(hfalcon_shake256_context_t *sc) {
    return hkeccak_sponge_finish(sc);
}

static inline int hfalcon_shake256_extract(hfalcon_shake256_context_t *sc,
        void *output, size_t len) {
    return hkeccak_sponge_squeeze(sc, (uint8_t *)output, len);
}

static inline void hfalcon_shake256_release(hfalcon_shake256_context_t *sc) {
    hsecure_zero(sc, sizeof(*sc));
}

/* ==================================================================== */
/*
 * Encoding/decoding functions (codec.c).
 *
 * Encoding functions take as parameters an output buffer (out) with
 * a given maximum length (max_out_len); returned value is the actual
 * number of bytes which have been written. If the output buffer is
 * not large enough, then 0 is returned (some bytes may have been
 * written to the buffer). If 'out' is NULL, then 'max_out_len' is
 * ignored; instead, the function computes and returns the actual
 * required output length (in bytes).
 *
 * Decoding functions take as parameters an input buffer (in) with
 * its maximum length (max_in_len); returned value is the actual number
 * of bytes that have been read from the buffer. If the provided length
 * is too short, then 0 is returned.
 *
 * Values to encode or decode are vectors of integers, with N = 2^logn
 * elements.
 *
 * Three encoding formats are defined:
 *
 *   - modq: sequence of values modulo 12289, each encoded over exactly
 *     14 bits. The encoder and decoder verify that integers are within
 *     the valid range (0..12288). Values are arrays of uint16.
 *
 *   - trim: sequence of signed integers, a specified number of bits
 *     each. The number of bits is provided as parameter and includes
 *     the sign bit. Each integer x must be such that |x| < 2^(bits-1)
 *     (which means that the -2^(bits-1) value is forbidden); encode and
 *     decode functions check that property. Values are arrays of
 *     int8_t, corresponding to name 'trim_i8'.
 *
 *   - comp: variable-length encoding for signed integers; each integer
 *     uses a minimum of 9 bits, possibly more. This is normally used
 *     only for signatures.
 *
 */

size_t hfalcon_modq_encode(void *out, size_t max_out_len,
        const uint16_t *x, unsigned logn);
size_t hfalcon_trim_i8_encode(void *out, size_t max_out_len,
        const int8_t *x, unsigned logn, unsigned bits);
size_t hfalcon_comp_encode(void *out, size_t max_out_len,
        const int16_t *x, unsigned logn);

size_t hfalcon_modq_decode(uint16_t *x, unsigned logn,
        const void *in, size_t max_in_len);
size_t hfalcon_trim_i8_decode(int8_t *x, unsigned logn, unsigned bits,
        const void *in, size_t max_in_len);
size_t hfalcon_comp_decode(int16_t *x, unsigned logn,
        const void *in, size_t max_in_len);

/*
 * Number of bits for key elements, indexed by logn (1 to 10). This
 * is at most 8 bits for all degrees, but some degrees may have shorter
 * elements.
 */
extern const uint8_t hfalcon_max_fg_bits[];
extern const uint8_t hfalcon_max_FG_bits[];

/* ==================================================================== */
/*
 * Support functions used for both signature generation and signature
 * verification (common.c).
 */

/*
 * From a SHAKE256 context (must be already flipped), produce a new
 * point. This is the non-constant-time version, which may leak enough
 * information to serve as a stop condition on a brute force attack on
 * the hashed message (provided that the nonce value is known).
 */
void hfalcon_hash_to_point_vartime(hfalcon_shake256_context_t *sc,
        uint16_t *x, unsigned logn);

/*
 * Tell whether a given vector (2N coordinates, in two halves) is
 * acceptable as a signature. This compares the appropriate norm of the
 * vector with the acceptance bound. Returned value is 1 on success
 * (vector is short enough to be acceptable), 0 otherwise.
 */
int hfalcon_is_short(const int16_t *s1, const int16_t *s2, unsigned logn);

/*
 * Tell whether a given vector (2N coordinates, in two halves) is
 * acceptable as a signature. Instead of the first half s1, this
 * function receives the "saturated squared norm" of s1, i.e. the
 * sum of the squares of the coordinates of s1 (saturated at 2^32-1
 * if the sum exceeds 2^31-1).
 *
 * Returned value is 1 on success (vector is short enough to be
 * acceptable), 0 otherwise.
 */
int hfalcon_is_short_half(uint32_t sqn, const int16_t *s2, unsigned logn);

/* ==================================================================== */
/*
 * Signature verification functions (vrfy.c).
 */

/*
 * Convert a public key to NTT + Montgomery format. Conversion is done
 * in place.
 */
void hfalcon_to_ntt_monty(uint16_t *h, unsigned logn);

/*
 * Internal signature verification code:
 *   c0[]      contains the hashed nonce+message
 *   s2[]      is the decoded signature
 *   h[]       contains the public key, in NTT + Montgomery format
 *   logn      is the degree log
 *   tmp[]     temporary, must have at least 2*2^logn bytes
 * Returned value is 1 on success, 0 on error.
 *
 * tmp[] must have 16-bit alignment.
 */
int hfalcon_verify_raw(const uint16_t *c0, const int16_t *s2,
                                       const uint16_t *h, unsigned logn, uint8_t *tmp);

/*
 * Compute the public key h[], given the private key elements f[] and
 * g[]. This computes h = g/f mod phi mod q, where phi is the polynomial
 * modulus. This function returns 1 on success, 0 on error (an error is
 * reported if f is not invertible mod phi mod q).
 *
 * The tmp[] array must have room for at least 2*2^logn elements.
 * tmp[] must have 16-bit alignment.
 */
int hfalcon_compute_public(uint16_t *h,
        const int8_t *f, const int8_t *g, unsigned logn, uint8_t *tmp);

/*
 * Recompute the fourth private key element. Private key consists in
 * four polynomials with small coefficients f, g, F and G, which are
 * such that fG - gF = q mod phi; furthermore, f is invertible modulo
 * phi and modulo q. This function recomputes G from f, g and F.
 *
 * The tmp[] array must have room for at least 4*2^logn bytes.
 *
 * Returned value is 1 in success, 0 on error (f not invertible).
 * tmp[] must have 16-bit alignment.
 */
int hfalcon_complete_private(int8_t *G,
        const int8_t *f, const int8_t *g, const int8_t *F,
        unsigned logn, uint8_t *tmp);

/* ==================================================================== */
/*
 * Implementation of floating-point real numbers (hfalcon_fpr.h, hfalcon_fpr.c).
 */

/*
 * Real numbers are implemented by an extra header file, included below.
 * This is meant to support pluggable implementations. The default
 * implementation relies on the C type 'double'.
 *
 * The included file must define the following types, functions and
 * constants:
 *
 *   hfalcon_fpr
 *         type for a real number
 *
 *   hfalcon_fpr hfalcon_fpr_of(int64_t i)
 *         cast an integer into a real number; source must be in the
 *         -(2^63-1)..+(2^63-1) range
 *
 *   hfalcon_fpr hfalcon_fpr_scaled(int64_t i, int sc)
 *         compute i*2^sc as a real number; source 'i' must be in the
 *         -(2^63-1)..+(2^63-1) range
 *
 *   hfalcon_fpr hfalcon_fpr_ldexp(hfalcon_fpr x, int e)
 *         compute x*2^e
 *
 *   int64_t hfalcon_fpr_rint(hfalcon_fpr x)
 *         round x to the nearest integer; x must be in the -(2^63-1)
 *         to +(2^63-1) range
 *
 *   int64_t hfalcon_fpr_trunc(hfalcon_fpr x)
 *         round to an integer; this rounds towards zero; value must
 *         be in the -(2^63-1) to +(2^63-1) range
 *
 *   hfalcon_fpr hfalcon_fpr_add(hfalcon_fpr x, hfalcon_fpr y)
 *         compute x + y
 *
 *   hfalcon_fpr hfalcon_fpr_sub(hfalcon_fpr x, hfalcon_fpr y)
 *         compute x - y
 *
 *   hfalcon_fpr hfalcon_fpr_neg(hfalcon_fpr x)
 *         compute -x
 *
 *   hfalcon_fpr hfalcon_fpr_half(hfalcon_fpr x)
 *         compute x/2
 *
 *   hfalcon_fpr hfalcon_fpr_double(hfalcon_fpr x)
 *         compute x*2
 *
 *   hfalcon_fpr hfalcon_fpr_mul(hfalcon_fpr x, hfalcon_fpr y)
 *         compute x * y
 *
 *   hfalcon_fpr hfalcon_fpr_sqr(hfalcon_fpr x)
 *         compute x * x
 *
 *   hfalcon_fpr hfalcon_fpr_inv(hfalcon_fpr x)
 *         compute 1/x
 *
 *   hfalcon_fpr hfalcon_fpr_div(hfalcon_fpr x, hfalcon_fpr y)
 *         compute x/y
 *
 *   hfalcon_fpr hfalcon_fpr_sqrt(hfalcon_fpr x)
 *         compute the square root of x
 *
 *   int hfalcon_fpr_lt(hfalcon_fpr x, hfalcon_fpr y)
 *         return 1 if x < y, 0 otherwise
 *
 *   uint64_t hfalcon_fpr_expm_p63(hfalcon_fpr x)
 *         return exp(x), assuming that 0 <= x < log(2). Returned value
 *         is scaled to 63 bits (i.e. it really returns 2^63*exp(-x),
 *         rounded to the nearest integer). Computation should have a
 *         precision of at least 45 bits.
 *
 *   const hfalcon_fpr hfalcon_fpr_gm_tab[]
 *         array of constants for FFT / iFFT
 *
 *   const hfalcon_fpr hfalcon_fpr_p2_tab[]
 *         precomputed powers of 2 (by index, 0 to 10)
 *
 * Constants of type 'hfalcon_fpr':
 *
 *   hfalcon_fpr hfalcon_fpr_q                 12289
 *   hfalcon_fpr hfalcon_fpr_inverse_of_q      1/12289
 *   hfalcon_fpr hfalcon_fpr_inv_2sqrsigma0    1/(2*(1.8205^2))
 *   hfalcon_fpr hfalcon_fpr_inv_sigma[]       1/sigma (indexed by logn, 1 to 10)
 *   hfalcon_fpr hfalcon_fpr_sigma_min[]       1/sigma_min (indexed by logn, 1 to 10)
 *   hfalcon_fpr hfalcon_fpr_log2              log(2)
 *   hfalcon_fpr hfalcon_fpr_inv_log2          1/log(2)
 *   hfalcon_fpr hfalcon_fpr_bnorm_max         16822.4121
 *   hfalcon_fpr hfalcon_fpr_zero              0
 *   hfalcon_fpr hfalcon_fpr_one               1
 *   hfalcon_fpr hfalcon_fpr_two               2
 *   hfalcon_fpr hfalcon_fpr_onehalf           0.5
 *   hfalcon_fpr hfalcon_fpr_ptwo31            2^31
 *   hfalcon_fpr hfalcon_fpr_ptwo31m1          2^31-1
 *   hfalcon_fpr hfalcon_fpr_mtwo31m1          -(2^31-1)
 *   hfalcon_fpr hfalcon_fpr_ptwo63m1          2^63-1
 *   hfalcon_fpr hfalcon_fpr_mtwo63m1          -(2^63-1)
 *   hfalcon_fpr hfalcon_fpr_ptwo63            2^63
 */
#include "hfalcon_fpr.h"

/* ==================================================================== */
/*
 * RNG (rng.c).
 *
 * A PRNG based on ChaCha20 is implemented; it is seeded from a SHAKE256
 * context (flipped) and is used for bulk pseudorandom generation.
 * A system-dependent seed generator is also provided.
 */

/*
 * Structure for a PRNG. This includes a large buffer so that values
 * get generated in advance. The 'state' is used to keep the current
 * PRNG algorithm state (contents depend on the selected algorithm).
 *
 * The unions with 'dummy_u64' are there to ensure proper alignment for
 * 64-bit direct access.
 */
typedef struct {
    union {
        uint8_t d[512]; /* MUST be 512, exactly */
        uint64_t dummy_u64;
    } buf;
    size_t ptr;
    union {
        uint8_t d[256];
        uint64_t dummy_u64;
    } state;
} hfalcon_prng;

/*
 * Instantiate a PRNG. That PRNG will feed over the provided SHAKE256
 * context (in "flipped" state) to obtain its initial state.
 */
void hfalcon_prng_init(hfalcon_prng *p, hfalcon_shake256_context_t *src);

/*
 * Refill the PRNG buffer. This is normally invoked automatically, and
 * is declared here only so that hfalcon_prng_get_u64() may be inlined.
 */
void hfalcon_prng_refill(hfalcon_prng *p);

/*
 * Get a 64-bit random value from a PRNG.
 */
static inline uint64_t
hfalcon_prng_get_u64(hfalcon_prng *p) {
    size_t u;

    /*
     * If there are less than 9 bytes in the buffer, we refill it.
     * This means that we may drop the last few bytes, but this allows
     * for faster extraction code. Also, it means that we never leave
     * an empty buffer.
     */
    u = p->ptr;
    if (u >= (sizeof p->buf.d) - 9) {
        hfalcon_prng_refill(p);
        u = 0;
    }
    p->ptr = u + 8;

    return (uint64_t)p->buf.d[u + 0]
           | ((uint64_t)p->buf.d[u + 1] << 8)
           | ((uint64_t)p->buf.d[u + 2] << 16)
           | ((uint64_t)p->buf.d[u + 3] << 24)
           | ((uint64_t)p->buf.d[u + 4] << 32)
           | ((uint64_t)p->buf.d[u + 5] << 40)
           | ((uint64_t)p->buf.d[u + 6] << 48)
           | ((uint64_t)p->buf.d[u + 7] << 56);
}

/*
 * Get an 8-bit random value from a PRNG.
 */
static inline unsigned
hfalcon_prng_get_u8(hfalcon_prng *p) {
    unsigned v;

    v = p->buf.d[p->ptr ++];
    if (p->ptr == sizeof p->buf.d) {
        hfalcon_prng_refill(p);
    }
    return v;
}

/* ==================================================================== */
/*
 * FFT (falcon-fft.c).
 *
 * A real polynomial is represented as an array of N 'hfalcon_fpr' elements.
 * The FFT representation of a real polynomial contains N/2 complex
 * elements; each is stored as two real numbers, for the real and
 * imaginary parts, respectively. See falcon-fft.c for details on the
 * internal representation.
 */

/*
 * Compute FFT in-place: the source array should contain a real
 * polynomial (N coefficients); its storage area is reused to store
 * the FFT representation of that polynomial (N/2 complex numbers).
 *
 * 'logn' MUST lie between 1 and 10 (inclusive).
 */
void hfalcon_FFT(hfalcon_fpr *f, unsigned logn);

/*
 * Compute the inverse FFT in-place: the source array should contain the
 * FFT representation of a real polynomial (N/2 elements); the resulting
 * real polynomial (N coefficients of type 'hfalcon_fpr') is written over the
 * array.
 *
 * 'logn' MUST lie between 1 and 10 (inclusive).
 */
void hfalcon_iFFT(hfalcon_fpr *f, unsigned logn);

/*
 * Add polynomial b to polynomial a. a and b MUST NOT overlap. This
 * function works in both normal and FFT representations.
 */
void hfalcon_poly_add(hfalcon_fpr *a, const hfalcon_fpr *b, unsigned logn);

/*
 * Subtract polynomial b from polynomial a. a and b MUST NOT overlap. This
 * function works in both normal and FFT representations.
 */
void hfalcon_poly_sub(hfalcon_fpr *a, const hfalcon_fpr *b, unsigned logn);

/*
 * Negate polynomial a. This function works in both normal and FFT
 * representations.
 */
void hfalcon_poly_neg(hfalcon_fpr *a, unsigned logn);

/*
 * Compute adjoint of polynomial a. This function works only in FFT
 * representation.
 */
void hfalcon_poly_adj_fft(hfalcon_fpr *a, unsigned logn);

/*
 * Multiply polynomial a with polynomial b. a and b MUST NOT overlap.
 * This function works only in FFT representation.
 */
void hfalcon_poly_mul_fft(hfalcon_fpr *a, const hfalcon_fpr *b, unsigned logn);

/*
 * Multiply polynomial a with the adjoint of polynomial b. a and b MUST NOT
 * overlap. This function works only in FFT representation.
 */
void hfalcon_poly_muladj_fft(hfalcon_fpr *a, const hfalcon_fpr *b, unsigned logn);

/*
 * Multiply polynomial with its own adjoint. This function works only in FFT
 * representation.
 */
void hfalcon_poly_mulselfadj_fft(hfalcon_fpr *a, unsigned logn);

/*
 * Multiply polynomial with a real constant. This function works in both
 * normal and FFT representations.
 */
void hfalcon_poly_mulconst(hfalcon_fpr *a, hfalcon_fpr x, unsigned logn);

/*
 * Given f and g (in FFT representation), compute 1/(f*adj(f)+g*adj(g))
 * (also in FFT representation). Since the result is auto-adjoint, all its
 * coordinates in FFT representation are real; as such, only the first N/2
 * values of d[] are filled (the imaginary parts are skipped).
 *
 * Array d MUST NOT overlap with either a or b.
 */
void hfalcon_poly_invnorm2_fft(hfalcon_fpr *d,
        const hfalcon_fpr *a, const hfalcon_fpr *b, unsigned logn);

/*
 * Given F, G, f and g (in FFT representation), compute F*adj(f)+G*adj(g)
 * (also in FFT representation). Destination d MUST NOT overlap with
 * any of the source arrays.
 */
void hfalcon_poly_add_muladj_fft(hfalcon_fpr *d,
        const hfalcon_fpr *F, const hfalcon_fpr *G,
        const hfalcon_fpr *f, const hfalcon_fpr *g, unsigned logn);

/*
 * Multiply polynomial a by polynomial b, where b is autoadjoint. Both
 * a and b are in FFT representation. Since b is autoadjoint, all its
 * FFT coefficients are real, and the array b contains only N/2 elements.
 * a and b MUST NOT overlap.
 */
void hfalcon_poly_mul_autoadj_fft(hfalcon_fpr *a,
        const hfalcon_fpr *b, unsigned logn);

/*
 * Divide polynomial a by polynomial b, where b is autoadjoint. Both
 * a and b are in FFT representation. Since b is autoadjoint, all its
 * FFT coefficients are real, and the array b contains only N/2 elements.
 * a and b MUST NOT overlap.
 */
void hfalcon_poly_div_autoadj_fft(hfalcon_fpr *a,
        const hfalcon_fpr *b, unsigned logn);

/*
 * Perform an LDL decomposition of an auto-adjoint matrix G, in FFT
 * representation. On input, g00, g01 and g11 are provided (where the
 * matrix G = [[g00, g01], [adj(g01), g11]]). On output, the d00, l10
 * and d11 values are written in g00, g01 and g11, respectively
 * (with D = [[d00, 0], [0, d11]] and L = [[1, 0], [l10, 1]]).
 * (In fact, d00 = g00, so the g00 operand is left unmodified.)
 */
void hfalcon_poly_LDL_fft(const hfalcon_fpr *g00,
        hfalcon_fpr *g01, hfalcon_fpr *g11, unsigned logn);

/*
 * Apply "split" operation on a polynomial in FFT representation:
 * f = f0(x^2) + x*f1(x^2), for half-size polynomials f0 and f1
 * (polynomials modulo X^(N/2)+1). f0, f1 and f MUST NOT overlap.
 */
void hfalcon_poly_split_fft(hfalcon_fpr *f0, hfalcon_fpr *f1,
        const hfalcon_fpr *f, unsigned logn);

/*
 * Apply "merge" operation on two polynomials in FFT representation:
 * given f0 and f1, polynomials moduo X^(N/2)+1, this function computes
 * f = f0(x^2) + x*f1(x^2), in FFT representation modulo X^N+1.
 * f MUST NOT overlap with either f0 or f1.
 */
void hfalcon_poly_merge_fft(hfalcon_fpr *f,
        const hfalcon_fpr *f0, const hfalcon_fpr *f1, unsigned logn);

/* ==================================================================== */
/*
 * Key pair generation.
 */

/*
 * Generate a new key pair. Randomness is extracted from the provided
 * SHAKE256 context, which must have already been seeded and flipped.
 * The tmp[] array must have room for at least 28*2^logn bytes and be
 * aligned for the uint32_t, uint64_t and hfalcon_fpr types.
 *
 * The private key elements are written in f, g, F and G, and the
 * public key is written in h. Either or both of G and h may be NULL,
 * in which case the corresponding element is not returned (they can
 * be recomputed from f, g and F).
 *
 * tmp[] must have 64-bit alignment.
 */
void hfalcon_keygen(hfalcon_shake256_context_t *rng,
                                    int8_t *f, int8_t *g, int8_t *F, int8_t *G, uint16_t *h,
                                    unsigned logn, uint8_t *tmp);

/* ==================================================================== */
/*
 * Signature generation.
 */

/*
 * Compute a signature over the provided hashed message (hm); the
 * signature value is one short vector. This uses the raw private key.
 *
 * The sig[] and hm[] buffers may overlap.
 *
 * On successful output, the start of the tmp[] buffer contains the s1
 * vector (as int16_t elements).
 *
 * The minimal size (in bytes) of tmp[] is 72*2^logn bytes.
 *
 * tmp[] must have 64-bit alignment.
 */
void hfalcon_sign_dyn(int16_t *sig, hfalcon_shake256_context_t *rng,
                                      const int8_t *f, const int8_t *g,
                                      const int8_t *F, const int8_t *G,
                                      const uint16_t *hm, unsigned logn, uint8_t *tmp);

/*
 * Internal sampler engine. Exported for tests.
 *
 * hfalcon_sampler_context wraps around a source of random numbers (PRNG) and
 * the sigma_min value (nominally dependent on the degree).
 *
 * sampler() takes as parameters:
 *   ctx      pointer to the hfalcon_sampler_context structure
 *   mu       center for the distribution
 *   isigma   inverse of the distribution standard deviation
 * It returns an integer sampled along the Gaussian distribution centered
 * on mu and of standard deviation sigma = 1/isigma.
 *
 * gaussian0_sampler() takes as parameter a pointer to a PRNG, and
 * returns an integer sampled along a half-Gaussian with standard
 * deviation sigma0 = 1.8205 (center is 0, returned value is
 * nonnegative).
 */

typedef struct {
    hfalcon_prng p;
    hfalcon_fpr sigma_min;
} hfalcon_sampler_context;

int hfalcon_sampler(void *ctx, hfalcon_fpr mu, hfalcon_fpr isigma);

int hfalcon_gaussian0_sampler(hfalcon_prng *p);

/* ==================================================================== */

#endif
