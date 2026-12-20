#ifndef hmlkem768_SYMMETRIC_H
#define hmlkem768_SYMMETRIC_H
#include "fips202.h"
#include "params.h"
#include <stddef.h>
#include <stdint.h>


typedef shake128ctx xof_state;

void hmlkem768_kyber_shake128_absorb(xof_state *s,
        const uint8_t seed[KYBER_SYMBYTES],
        uint8_t x,
        uint8_t y);

void hmlkem768_kyber_shake256_prf(uint8_t *out, size_t outlen, const uint8_t key[KYBER_SYMBYTES], uint8_t nonce);

void hmlkem768_kyber_shake256_rkprf(uint8_t out[KYBER_SSBYTES], const uint8_t key[KYBER_SYMBYTES], const uint8_t input[KYBER_CIPHERTEXTBYTES]);

#define XOF_BLOCKBYTES SHAKE128_RATE

#define hash_h(out, in, inbytes) sha3_256(out, in, inbytes)
#define hash_g(out, in, inbytes) sha3_512(out, in, inbytes)
#define xof_absorb(state, seed, x, y) hmlkem768_kyber_shake128_absorb(state, seed, x, y)
#define xof_squeezeblocks(out, outblocks, state) shake128_squeezeblocks(out, outblocks, state)
#define xof_ctx_release(state) shake128_ctx_release(state)
#define prf(out, outbytes, key, nonce) hmlkem768_kyber_shake256_prf(out, outbytes, key, nonce)
#define rkprf(out, key, input) hmlkem768_kyber_shake256_rkprf(out, key, input)

#endif /* SYMMETRIC_H */
