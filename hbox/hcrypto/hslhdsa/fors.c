/*
 * FIPS 205 Section 8 FORS。
 */
#ifndef HSLHDSA_FORS_C
#define HSLHDSA_FORS_C
#include "../hsecurezero.h"
#include "internal.h"

static void hslhdsa_fors_base_2b(const uint8_t *input,uint32_t bits,uint32_t *output,size_t output_length)
{
    size_t consumed=0;
    uint32_t accumulator=0;
    uint32_t available=0;
    uint32_t mask=(1u << bits)-1;
    for(consumed=0; consumed<output_length; consumed++)
    {
        while(available<bits)
        {
            accumulator=(accumulator << 8)+*input++;
            available+=8;
        }
        available-=bits;
        *output++=(accumulator >> available) & mask;
    }
}

static void hslhdsa_fors_sk_gen(hslhdsa_hash_ctx_t *hash,hslhdsa_adrs_t *adrs,const uint8_t *sk_seed,uint32_t id,uint8_t *output)
{
    hslhdsa_adrs_t sk_adrs=*adrs;
    hslhdsa_adrs_set_type(&sk_adrs,HSLHDSA_ADRS_TYPE_FORS_PRF);
    hslhdsa_adrs_copy_keypair(&sk_adrs,adrs);
    hslhdsa_adrs_set_tree_index(&sk_adrs,id);
    hslhdsa_hash_prf(hash,&sk_adrs,sk_seed,output);
}

static void hslhdsa_fors_node(hslhdsa_hash_ctx_t *hash,hslhdsa_adrs_t *adrs,const uint8_t *sk_seed,uint32_t node_id,uint32_t height,uint8_t *node)
{
    if(height==0)
    {
        uint8_t sk[HSLHDSA_MAX_N];
        hslhdsa_fors_sk_gen(hash,adrs,sk_seed,node_id,sk);
        hslhdsa_adrs_set_tree_height(adrs,0);
        hslhdsa_adrs_set_tree_index(adrs,node_id);
        hslhdsa_hash_f(hash,adrs,sk,hash->params->n,node);
        hsecure_zero(sk,sizeof(sk));
    }
    else
    {
        uint8_t left[HSLHDSA_MAX_N];
        uint8_t right[HSLHDSA_MAX_N];
        hslhdsa_fors_node(hash,adrs,sk_seed,2*node_id,height-1,left);
        hslhdsa_fors_node(hash,adrs,sk_seed,2*node_id+1,height-1,right);
        hslhdsa_adrs_set_tree_height(adrs,height);
        hslhdsa_adrs_set_tree_index(adrs,node_id);
        hslhdsa_hash_h(hash,adrs,left,right,node);
        hsecure_zero(left,sizeof(left));
        hsecure_zero(right,sizeof(right));
    }
}

static void hslhdsa_fors_sign(hslhdsa_hash_ctx_t *hash,hslhdsa_adrs_t *adrs,const uint8_t *md,const uint8_t *sk_seed,uint8_t *signature)
{
    const hslhdsa_params_t *params=hash->params;
    size_t n=params->n;
    uint32_t ids[HSLHDSA_MAX_K];
    uint32_t tree_step=1u << params->a;
    uint8_t *current=signature;

    hslhdsa_fors_base_2b(md,params->a,ids,params->k);

    for(uint32_t tree=0; tree<params->k; tree++)
    {
        uint32_t tree_base=tree*tree_step;
        uint32_t tree_offset=tree_base;
        uint32_t node_id=ids[tree];
        hslhdsa_fors_sk_gen(hash,adrs,sk_seed,node_id+tree_base,current);
        current+=n;

        for(uint32_t layer=0; layer<params->a; layer++)
        {
            uint32_t sibling=(node_id ^ 1)+tree_offset;
            hslhdsa_fors_node(hash,adrs,sk_seed,sibling,layer,current);
            node_id >>= 1;
            tree_offset >>= 1;
            current+=n;
        }
    }

    hsecure_zero(ids,sizeof(ids));
}

static void hslhdsa_fors_pk_from_sig(hslhdsa_hash_ctx_t *hash,hslhdsa_adrs_t *adrs,const uint8_t *signature,const uint8_t *md,uint8_t *public_key)
{
    const hslhdsa_params_t *params=hash->params;
    size_t n=params->n;
    uint32_t ids[HSLHDSA_MAX_K];
    uint32_t offset=0;
    uint32_t tree_step=1u << params->a;
    uint8_t roots[HSLHDSA_MAX_FORS_ROOTS];
    uint8_t node[HSLHDSA_MAX_N];
    uint8_t parent[HSLHDSA_MAX_N];
    const uint8_t *current=signature;
    hslhdsa_adrs_t pk_adrs;

    hslhdsa_fors_base_2b(md,params->a,ids,params->k);

    for(uint32_t tree=0; tree<params->k; tree++)
    {
        uint32_t id=ids[tree];
        uint32_t node_id=id+offset;

        hslhdsa_adrs_set_tree_height(adrs,0);
        hslhdsa_adrs_set_tree_index(adrs,node_id);
        hslhdsa_hash_f(hash,adrs,current,n,node);
        current+=n;

        for(uint32_t layer=0; layer<params->a; layer++)
        {
            const uint8_t *auth=current;
            current+=n;
            hslhdsa_adrs_set_tree_height(adrs,layer+1);
            if((id & 1)==0)
            {
                node_id >>= 1;
                hslhdsa_adrs_set_tree_index(adrs,node_id);
                hslhdsa_hash_h(hash,adrs,node,auth,parent);
            }
            else
            {
                node_id=(node_id-1) >> 1;
                hslhdsa_adrs_set_tree_index(adrs,node_id);
                hslhdsa_hash_h(hash,adrs,auth,node,parent);
            }
            memcpy(node,parent,n);
            id >>= 1;
        }
        memcpy(roots+tree*n,node,n);
        offset+=tree_step;
    }

    pk_adrs=*adrs;
    hslhdsa_adrs_set_type(&pk_adrs,HSLHDSA_ADRS_TYPE_FORS_ROOTS);
    hslhdsa_adrs_copy_keypair(&pk_adrs,adrs);
    hslhdsa_hash_t(hash,&pk_adrs,roots,params->k*n,public_key);

    hsecure_zero(ids,sizeof(ids));
    hsecure_zero(roots,sizeof(roots));
    hsecure_zero(node,sizeof(node));
    hsecure_zero(parent,sizeof(parent));
}

#endif /* HSLHDSA_FORS_C */
