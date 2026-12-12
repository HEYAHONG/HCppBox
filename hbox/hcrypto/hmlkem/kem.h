#ifndef hmlkem768_KEM_H
#define hmlkem768_KEM_H
#include "params.h"
#include <stdint.h>

#define hmlkem768_CRYPTO_SECRETKEYBYTES  KYBER_SECRETKEYBYTES
#define hmlkem768_CRYPTO_PUBLICKEYBYTES  KYBER_PUBLICKEYBYTES
#define hmlkem768_CRYPTO_CIPHERTEXTBYTES KYBER_CIPHERTEXTBYTES
#define hmlkem768_CRYPTO_BYTES           KYBER_SSBYTES

#ifndef HMLKEM_ALGNAME
#define HMLKEM_ALGNAME "ML-KEM-768"
#endif

#define hmlkem768_CRYPTO_ALGNAME HMLKEM_ALGNAME

int hmlkem768_crypto_kem_keypair_derand(uint8_t *pk, uint8_t *sk, const uint8_t *coins);

int hmlkem768_crypto_kem_keypair(uint8_t *pk, uint8_t *sk);

int hmlkem768_crypto_kem_enc_derand(uint8_t *ct, uint8_t *ss, const uint8_t *pk, const uint8_t *coins);

int hmlkem768_crypto_kem_enc(uint8_t *ct, uint8_t *ss, const uint8_t *pk);

int hmlkem768_crypto_kem_dec(uint8_t *ss, const uint8_t *ct, const uint8_t *sk);

#endif
