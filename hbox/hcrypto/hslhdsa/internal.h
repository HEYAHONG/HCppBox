/*
 * SLH-DSA(FIPS 205)内部接口。
 */
#ifndef HSLHDSA_INTERNAL_H
#define HSLHDSA_INTERNAL_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include "../hsha.h"
#include "params.h"

/* FIPS 205 Section 4.3: 未压缩地址长度为32字节,压缩地址长度为22字节。 */
#define HSLHDSA_ADRS_BYTES 32
#define HSLHDSA_COMPRESSED_ADRS_BYTES 22

typedef struct
{
    uint8_t bytes[HSLHDSA_ADRS_BYTES];
    bool compressed;
} hslhdsa_adrs_t;

static void hslhdsa_adrs_init(hslhdsa_adrs_t *adrs,bool compressed);
static size_t hslhdsa_adrs_length(const hslhdsa_adrs_t *adrs);
static void hslhdsa_adrs_set_layer(hslhdsa_adrs_t *adrs,uint32_t layer);
static void hslhdsa_adrs_set_tree(hslhdsa_adrs_t *adrs,uint64_t tree);
static void hslhdsa_adrs_set_type(hslhdsa_adrs_t *adrs,uint32_t type);
static void hslhdsa_adrs_set_keypair(hslhdsa_adrs_t *adrs,uint32_t keypair);
static void hslhdsa_adrs_copy_keypair(hslhdsa_adrs_t *destination,const hslhdsa_adrs_t *source);
static void hslhdsa_adrs_set_chain(hslhdsa_adrs_t *adrs,uint32_t chain);
static void hslhdsa_adrs_set_tree_height(hslhdsa_adrs_t *adrs,uint32_t height);
static void hslhdsa_adrs_set_hash(hslhdsa_adrs_t *adrs,uint32_t hash);
static void hslhdsa_adrs_set_tree_index(hslhdsa_adrs_t *adrs,uint32_t index);

#define HSLHDSA_ADRS_TYPE_WOTS_HASH 0
#define HSLHDSA_ADRS_TYPE_WOTS_PK 1
#define HSLHDSA_ADRS_TYPE_TREE 2
#define HSLHDSA_ADRS_TYPE_FORS_TREE 3
#define HSLHDSA_ADRS_TYPE_FORS_ROOTS 4
#define HSLHDSA_ADRS_TYPE_WOTS_PRF 5
#define HSLHDSA_ADRS_TYPE_FORS_PRF 6

typedef struct
{
    const hslhdsa_params_t *params;
    hsha3_context_t shake;
    hsha2_sha256_context_t sha256;
    hsha2_sha512_context_t sha512;
    hsha3_context_t scratch_shake;
    hsha2_sha256_context_t scratch_sha256;
    hsha2_sha512_context_t scratch_sha512;
} hslhdsa_hash_ctx_t;

static void hslhdsa_hash_init(hslhdsa_hash_ctx_t *hash,const hslhdsa_params_t *params,const uint8_t *pk_seed);
static void hslhdsa_hash_clear(hslhdsa_hash_ctx_t *hash);
static void hslhdsa_hash_f(hslhdsa_hash_ctx_t *hash,const hslhdsa_adrs_t *adrs,const uint8_t *message,size_t message_length,uint8_t *output);
static void hslhdsa_hash_t(hslhdsa_hash_ctx_t *hash,const hslhdsa_adrs_t *adrs,const uint8_t *message,size_t message_length,uint8_t *output);
static void hslhdsa_hash_h(hslhdsa_hash_ctx_t *hash,const hslhdsa_adrs_t *adrs,const uint8_t *left,const uint8_t *right,uint8_t *output);
static void hslhdsa_hash_prf(hslhdsa_hash_ctx_t *hash,const hslhdsa_adrs_t *adrs,const uint8_t *sk_seed,uint8_t *output);
static void hslhdsa_hash_prf_msg(hslhdsa_hash_ctx_t *hash,const uint8_t *sk_prf,const uint8_t *opt_rand,const uint8_t *context,size_t context_length,const uint8_t *message,size_t message_length,uint8_t *output);
static void hslhdsa_hash_h_msg(hslhdsa_hash_ctx_t *hash,const uint8_t *r,const uint8_t *pk_seed,const uint8_t *pk_root,const uint8_t *context,size_t context_length,const uint8_t *message,size_t message_length,uint8_t *output);

static void hslhdsa_wots_chain(hslhdsa_hash_ctx_t *hash,hslhdsa_adrs_t *adrs,const uint8_t *input,uint8_t start,uint8_t steps,uint8_t *output);
static void hslhdsa_wots_pk_gen(hslhdsa_hash_ctx_t *hash,hslhdsa_adrs_t *adrs,const uint8_t *sk_seed,uint8_t *public_key);
static void hslhdsa_wots_sign(hslhdsa_hash_ctx_t *hash,hslhdsa_adrs_t *adrs,const uint8_t *message,const uint8_t *sk_seed,uint8_t *signature);
static void hslhdsa_wots_pk_from_sig(hslhdsa_hash_ctx_t *hash,hslhdsa_adrs_t *adrs,const uint8_t *signature,const uint8_t *message,uint8_t *public_key);

static void hslhdsa_xmss_node(hslhdsa_hash_ctx_t *hash,hslhdsa_adrs_t *adrs,const uint8_t *sk_seed,uint32_t node_id,uint32_t height,uint8_t *node);
static void hslhdsa_xmss_sign(hslhdsa_hash_ctx_t *hash,hslhdsa_adrs_t *adrs,const uint8_t *message,const uint8_t *sk_seed,uint32_t node_id,uint8_t *signature);
static void hslhdsa_xmss_pk_from_sig(hslhdsa_hash_ctx_t *hash,hslhdsa_adrs_t *adrs,uint32_t node_id,const uint8_t *signature,const uint8_t *message,uint8_t *public_key);

static void hslhdsa_ht_sign(hslhdsa_hash_ctx_t *hash,const uint8_t *message,const uint8_t *sk_seed,uint64_t tree_id,uint32_t leaf_id,uint8_t *signature);
static bool hslhdsa_ht_verify(hslhdsa_hash_ctx_t *hash,const uint8_t *message,const uint8_t *signature,uint64_t tree_id,uint32_t leaf_id,const uint8_t *pk_root);

static void hslhdsa_fors_sign(hslhdsa_hash_ctx_t *hash,hslhdsa_adrs_t *adrs,const uint8_t *md,const uint8_t *sk_seed,uint8_t *signature);
static void hslhdsa_fors_pk_from_sig(hslhdsa_hash_ctx_t *hash,hslhdsa_adrs_t *adrs,const uint8_t *signature,const uint8_t *md,uint8_t *public_key);

static void hslhdsa_sign_internal(const hslhdsa_params_t *params,const uint8_t *secret_key,const uint8_t *opt_rand,const uint8_t *context,size_t context_length,const uint8_t *message,size_t message_length,uint8_t *signature);
static bool hslhdsa_verify_internal(const hslhdsa_params_t *params,const uint8_t *signature,const uint8_t *context,size_t context_length,const uint8_t *message,size_t message_length,const uint8_t *public_key);
static void hslhdsa_keypair_internal(const hslhdsa_params_t *params,const uint8_t *seed,uint8_t *public_key,uint8_t *secret_key);

#endif /* HSLHDSA_INTERNAL_H */
