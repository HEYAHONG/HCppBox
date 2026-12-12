/*
 * FIPS 205 Section 7 超树(Hypertree)。
 */
#ifndef HSLHDSA_HYPERTREE_C
#define HSLHDSA_HYPERTREE_C
#include "../hconstanttime.h"
#include "../hsecurezero.h"
#include "internal.h"

static void hslhdsa_ht_sign(hslhdsa_hash_ctx_t *hash,const uint8_t *message,const uint8_t *sk_seed,uint64_t tree_id,uint32_t leaf_id,uint8_t *signature)
{
    const hslhdsa_params_t *params=hash->params;
    size_t n=params->n;
    size_t xmss_signature_bytes=(params->wots_len+params->hm)*n;
    uint32_t leaf_mask=(1u << params->hm)-1;
    uint8_t root[HSLHDSA_MAX_N];
    hslhdsa_adrs_t adrs;
    uint8_t *current=signature;

    hslhdsa_adrs_init(&adrs,params->compressed_adrs);
    memcpy(root,message,n);

    for(uint32_t layer=0; layer<params->d; layer++)
    {
        hslhdsa_adrs_set_layer(&adrs,layer);
        hslhdsa_adrs_set_tree(&adrs,tree_id);
        hslhdsa_xmss_sign(hash,&adrs,root,sk_seed,leaf_id,current);
        if(layer<params->d-1)
        {
            hslhdsa_xmss_pk_from_sig(hash,&adrs,leaf_id,current,root,root);
            leaf_id=(uint32_t)(tree_id & leaf_mask);
            tree_id >>= params->hm;
        }
        current+=xmss_signature_bytes;
    }

    hsecure_zero(root,sizeof(root));
}

static bool hslhdsa_ht_verify(hslhdsa_hash_ctx_t *hash,const uint8_t *message,const uint8_t *signature,uint64_t tree_id,uint32_t leaf_id,const uint8_t *pk_root)
{
    const hslhdsa_params_t *params=hash->params;
    size_t n=params->n;
    size_t xmss_signature_bytes=(params->wots_len+params->hm)*n;
    uint32_t leaf_mask=(1u << params->hm)-1;
    uint8_t node[HSLHDSA_MAX_N];
    hslhdsa_adrs_t adrs;
    const uint8_t *current=signature;

    hslhdsa_adrs_init(&adrs,params->compressed_adrs);
    memcpy(node,message,n);

    for(uint32_t layer=0; layer<params->d; layer++)
    {
        hslhdsa_adrs_set_layer(&adrs,layer);
        hslhdsa_adrs_set_tree(&adrs,tree_id);
        hslhdsa_xmss_pk_from_sig(hash,&adrs,leaf_id,current,node,node);
        leaf_id=(uint32_t)(tree_id & leaf_mask);
        tree_id >>= params->hm;
        current+=xmss_signature_bytes;
    }

    bool result=(hconstant_time_memcmp(node,pk_root,n)==0);
    hsecure_zero(node,sizeof(node));
    return result;
}

#endif /* HSLHDSA_HYPERTREE_C */
