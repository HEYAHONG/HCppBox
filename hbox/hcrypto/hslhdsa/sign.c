/*
 * FIPS 205 Section 9/10 密钥生成、签名与验签。
 */
#ifndef HSLHDSA_SIGN_C
#define HSLHDSA_SIGN_C
#include "../hsecurezero.h"
#include "internal.h"

static uint64_t hslhdsa_bytes_to_u64_be(const uint8_t *input,size_t length)
{
    uint64_t value=0;
    for(size_t i=0; i<length; i++)
    {
        value=(value << 8)+input[i];
    }
    return value;
}

static void hslhdsa_message_ids(const hslhdsa_params_t *params,const uint8_t *digest,uint64_t *tree_id,uint32_t *leaf_id)
{
    uint32_t tree_bits=params->h-params->hm;
    uint64_t tree_mask=(tree_bits>=64)?(~(uint64_t)0):(((uint64_t)1 << tree_bits)-1);
    uint64_t leaf_mask=((uint64_t)1 << params->hm)-1;
    const uint8_t *tree_bytes=digest+params->md_bytes;
    const uint8_t *leaf_bytes=tree_bytes+params->tree_id_bytes;
    *tree_id=hslhdsa_bytes_to_u64_be(tree_bytes,params->tree_id_bytes) & tree_mask;
    *leaf_id=(uint32_t)(hslhdsa_bytes_to_u64_be(leaf_bytes,params->leaf_id_bytes) & leaf_mask);
}

static void hslhdsa_sign_internal(const hslhdsa_params_t *params,const uint8_t *secret_key,const uint8_t *opt_rand,const uint8_t *context,size_t context_length,const uint8_t *message,size_t message_length,uint8_t *signature)
{
    size_t n=params->n;
    size_t fors_signature_bytes=(size_t)params->k*(params->a+1)*n;
    const uint8_t *sk_seed=secret_key;
    const uint8_t *sk_prf=secret_key+n;
    const uint8_t *pk_seed=secret_key+2*n;
    const uint8_t *pk_root=secret_key+3*n;
    uint8_t digest[HSLHDSA_MAX_M];
    uint8_t pk_fors[HSLHDSA_MAX_N];
    uint64_t tree_id=0;
    uint32_t leaf_id=0;
    hslhdsa_adrs_t adrs;
    hslhdsa_hash_ctx_t hash;

    hslhdsa_hash_init(&hash,params,pk_seed);
    hslhdsa_hash_prf_msg(&hash,sk_prf,opt_rand,context,context_length,message,message_length,signature);
    hslhdsa_hash_h_msg(&hash,signature,pk_seed,pk_root,context,context_length,message,message_length,digest);
    hslhdsa_message_ids(params,digest,&tree_id,&leaf_id);

    hslhdsa_adrs_init(&adrs,params->compressed_adrs);
    hslhdsa_adrs_set_tree(&adrs,tree_id);
    hslhdsa_adrs_set_type(&adrs,HSLHDSA_ADRS_TYPE_FORS_TREE);
    hslhdsa_adrs_set_keypair(&adrs,leaf_id);
    hslhdsa_fors_sign(&hash,&adrs,digest,sk_seed,signature+n);
    hslhdsa_fors_pk_from_sig(&hash,&adrs,signature+n,digest,pk_fors);
    hslhdsa_ht_sign(&hash,pk_fors,sk_seed,tree_id,leaf_id,signature+n+fors_signature_bytes);

    hsecure_zero(digest,sizeof(digest));
    hsecure_zero(pk_fors,sizeof(pk_fors));
    hslhdsa_hash_clear(&hash);
}

static bool hslhdsa_verify_internal(const hslhdsa_params_t *params,const uint8_t *signature,const uint8_t *context,size_t context_length,const uint8_t *message,size_t message_length,const uint8_t *public_key)
{
    size_t n=params->n;
    size_t fors_signature_bytes=(size_t)params->k*(params->a+1)*n;
    const uint8_t *pk_seed=public_key;
    const uint8_t *pk_root=public_key+n;
    uint8_t digest[HSLHDSA_MAX_M];
    uint8_t pk_fors[HSLHDSA_MAX_N];
    uint64_t tree_id=0;
    uint32_t leaf_id=0;
    hslhdsa_adrs_t adrs;
    hslhdsa_hash_ctx_t hash;
    bool result;

    hslhdsa_hash_init(&hash,params,pk_seed);
    hslhdsa_hash_h_msg(&hash,signature,pk_seed,pk_root,context,context_length,message,message_length,digest);
    hslhdsa_message_ids(params,digest,&tree_id,&leaf_id);

    hslhdsa_adrs_init(&adrs,params->compressed_adrs);
    hslhdsa_adrs_set_tree(&adrs,tree_id);
    hslhdsa_adrs_set_type(&adrs,HSLHDSA_ADRS_TYPE_FORS_TREE);
    hslhdsa_adrs_set_keypair(&adrs,leaf_id);
    hslhdsa_fors_pk_from_sig(&hash,&adrs,signature+n,digest,pk_fors);
    result=hslhdsa_ht_verify(&hash,pk_fors,signature+n+fors_signature_bytes,tree_id,leaf_id,pk_root);

    hsecure_zero(digest,sizeof(digest));
    hsecure_zero(pk_fors,sizeof(pk_fors));
    hslhdsa_hash_clear(&hash);
    return result;
}

static void hslhdsa_keypair_internal(const hslhdsa_params_t *params,const uint8_t *seed,uint8_t *public_key,uint8_t *secret_key)
{
    size_t n=params->n;
    const uint8_t *sk_seed=seed;
    const uint8_t *pk_seed=seed+2*n;
    hslhdsa_adrs_t adrs;
    hslhdsa_hash_ctx_t hash;

    memcpy(public_key,pk_seed,n);
    hslhdsa_hash_init(&hash,params,pk_seed);
    hslhdsa_adrs_init(&adrs,params->compressed_adrs);
    hslhdsa_adrs_set_layer(&adrs,params->d-1);
    hslhdsa_xmss_node(&hash,&adrs,sk_seed,0,params->hm,public_key+n);
    hslhdsa_hash_clear(&hash);

    memcpy(secret_key,seed,params->seed_bytes);
    memcpy(secret_key+params->seed_bytes,public_key+n,n);
}

#endif /* HSLHDSA_SIGN_C */
