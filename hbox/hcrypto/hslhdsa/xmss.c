/*
 * FIPS 205 Section 6 XMSS。
 */
#ifndef HSLHDSA_XMSS_C
#define HSLHDSA_XMSS_C
#include "../hsecurezero.h"
#include "internal.h"

static void hslhdsa_xmss_node(hslhdsa_hash_ctx_t *hash,hslhdsa_adrs_t *adrs,const uint8_t *sk_seed,uint32_t node_id,uint32_t height,uint8_t *node)
{
    if(height==0)
    {
        hslhdsa_adrs_set_type(adrs,HSLHDSA_ADRS_TYPE_WOTS_HASH);
        hslhdsa_adrs_set_keypair(adrs,node_id);
        hslhdsa_wots_pk_gen(hash,adrs,sk_seed,node);
    }
    else
    {
        uint8_t left[HSLHDSA_MAX_N];
        uint8_t right[HSLHDSA_MAX_N];
        hslhdsa_xmss_node(hash,adrs,sk_seed,2*node_id,height-1,left);
        hslhdsa_xmss_node(hash,adrs,sk_seed,2*node_id+1,height-1,right);
        hslhdsa_adrs_set_type(adrs,HSLHDSA_ADRS_TYPE_TREE);
        hslhdsa_adrs_set_tree_height(adrs,height);
        hslhdsa_adrs_set_tree_index(adrs,node_id);
        hslhdsa_hash_h(hash,adrs,left,right,node);
        hsecure_zero(left,sizeof(left));
        hsecure_zero(right,sizeof(right));
    }
}

static void hslhdsa_xmss_sign(hslhdsa_hash_ctx_t *hash,hslhdsa_adrs_t *adrs,const uint8_t *message,const uint8_t *sk_seed,uint32_t node_id,uint8_t *signature)
{
    const hslhdsa_params_t *params=hash->params;
    size_t n=params->n;
    uint32_t id=node_id;
    hslhdsa_adrs_t saved=*adrs;
    uint8_t *auth_path=signature+params->wots_len*n;

    hslhdsa_adrs_set_type(adrs,HSLHDSA_ADRS_TYPE_WOTS_HASH);
    hslhdsa_adrs_set_keypair(adrs,node_id);
    hslhdsa_wots_sign(hash,adrs,message,sk_seed,signature);

    *adrs=saved;
    for(uint32_t height=0; height<params->hm; height++)
    {
        hslhdsa_xmss_node(hash,adrs,sk_seed,id ^ 1,height,auth_path+height*n);
        id >>= 1;
    }
}

static void hslhdsa_xmss_pk_from_sig(hslhdsa_hash_ctx_t *hash,hslhdsa_adrs_t *adrs,uint32_t node_id,const uint8_t *signature,const uint8_t *message,uint8_t *public_key)
{
    const hslhdsa_params_t *params=hash->params;
    size_t n=params->n;
    const uint8_t *auth_path=signature+params->wots_len*n;
    uint8_t node[HSLHDSA_MAX_N];
    uint8_t parent[HSLHDSA_MAX_N];

    hslhdsa_adrs_set_type(adrs,HSLHDSA_ADRS_TYPE_WOTS_HASH);
    hslhdsa_adrs_set_keypair(adrs,node_id);
    hslhdsa_wots_pk_from_sig(hash,adrs,signature,message,node);

    hslhdsa_adrs_set_type(adrs,HSLHDSA_ADRS_TYPE_TREE);
    for(uint32_t height=0; height<params->hm; height++)
    {
        hslhdsa_adrs_set_tree_height(adrs,height+1);
        if((node_id & 1)==0)
        {
            node_id >>= 1;
            hslhdsa_adrs_set_tree_index(adrs,node_id);
            hslhdsa_hash_h(hash,adrs,node,auth_path+height*n,parent);
        }
        else
        {
            node_id=(node_id-1) >> 1;
            hslhdsa_adrs_set_tree_index(adrs,node_id);
            hslhdsa_hash_h(hash,adrs,auth_path+height*n,node,parent);
        }
        memcpy(node,parent,n);
    }
    memcpy(public_key,node,n);
    hsecure_zero(node,sizeof(node));
    hsecure_zero(parent,sizeof(parent));
}

#endif /* HSLHDSA_XMSS_C */
