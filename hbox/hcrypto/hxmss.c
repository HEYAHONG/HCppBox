/***************************************************************
 * Name:      hxmss.c
 * Purpose:   实现XMSS(RFC 8391)接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-16
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hxmss.h"
#include "../hdefaults.h"
#include "hsha.h"
#include "hsecurezero.h"
#include "hconstanttime.h"
#include "string.h"

#define HXMSS_ADRS_BYTES 32
#define HXMSS_W 16
#define HXMSS_LOG_W 4
#define HXMSS_MAX_WOTS_LEN 131
#define HXMSS_MAX_WOTS_SIG_BYTES (HXMSS_MAX_WOTS_LEN*HXMSS_MAX_N)

#define HXMSS_ADDR_TYPE_OTS 0
#define HXMSS_ADDR_TYPE_LTREE 1
#define HXMSS_ADDR_TYPE_HASHTREE 2

#define HXMSS_HASH_PADDING_F 0
#define HXMSS_HASH_PADDING_H 1
#define HXMSS_HASH_PADDING_HASH 2
#define HXMSS_HASH_PADDING_PRF 3
#define HXMSS_HASH_PADDING_PRF_KEYGEN 4

typedef enum
{
    HXMSS_HASH_SHA2=0,
    HXMSS_HASH_SHAKE128=1,
    HXMSS_HASH_SHAKE256=2
} hxmss_hash_kind_t;

typedef struct
{
    uint32_t oid;
    uint32_t n;
    uint32_t h;
    hxmss_hash_kind_t hash_kind;
    uint32_t len1;
    uint32_t len2;
    uint32_t len;
    uint32_t wots_sig_bytes;
    size_t public_key_bytes;
    size_t private_key_bytes;
    size_t signature_bytes;
} hxmss_params_t;

static bool hxmss_params_init(hxmss_params_t *params,uint32_t oid)
{
    if(params==NULL)
    {
        return false;
    }
    memset(params,0,sizeof(*params));
    if(oid<HXMSS_OID_SHA2_10_256 || oid>HXMSS_OID_SHAKE_20_512)
    {
        return false;
    }
    params->oid=oid;
    switch(oid)
    {
    case HXMSS_OID_SHA2_10_256:
    case HXMSS_OID_SHA2_16_256:
    case HXMSS_OID_SHA2_20_256:
        params->hash_kind=HXMSS_HASH_SHA2;
        params->n=32;
        break;
    case HXMSS_OID_SHA2_10_512:
    case HXMSS_OID_SHA2_16_512:
    case HXMSS_OID_SHA2_20_512:
        params->hash_kind=HXMSS_HASH_SHA2;
        params->n=64;
        break;
    case HXMSS_OID_SHAKE_10_256:
    case HXMSS_OID_SHAKE_16_256:
    case HXMSS_OID_SHAKE_20_256:
        params->hash_kind=HXMSS_HASH_SHAKE128;
        params->n=32;
        break;
    case HXMSS_OID_SHAKE_10_512:
    case HXMSS_OID_SHAKE_16_512:
    case HXMSS_OID_SHAKE_20_512:
        params->hash_kind=HXMSS_HASH_SHAKE256;
        params->n=64;
        break;
    default:
        return false;
    }
    switch(oid)
    {
    case HXMSS_OID_SHA2_10_256:
    case HXMSS_OID_SHA2_10_512:
    case HXMSS_OID_SHAKE_10_256:
    case HXMSS_OID_SHAKE_10_512:
        params->h=10;
        break;
    case HXMSS_OID_SHA2_16_256:
    case HXMSS_OID_SHA2_16_512:
    case HXMSS_OID_SHAKE_16_256:
    case HXMSS_OID_SHAKE_16_512:
        params->h=16;
        break;
    case HXMSS_OID_SHA2_20_256:
    case HXMSS_OID_SHA2_20_512:
    case HXMSS_OID_SHAKE_20_256:
    case HXMSS_OID_SHAKE_20_512:
        params->h=20;
        break;
    default:
        return false;
    }
    params->len1=(8*params->n)/HXMSS_LOG_W;
    params->len2=3;
    params->len=params->len1+params->len2;
    params->wots_sig_bytes=params->len*params->n;
    params->public_key_bytes=HXMSS_OID_BYTES+2*params->n;
    params->private_key_bytes=HXMSS_OID_BYTES+4+4*params->n;
    params->signature_bytes=4+params->n+(params->len+params->h)*params->n;
    return true;
}

static void hxmss_store_be32(uint8_t *output,uint32_t value)
{
    output[0]=(uint8_t)(value>>24);
    output[1]=(uint8_t)(value>>16);
    output[2]=(uint8_t)(value>>8);
    output[3]=(uint8_t)value;
}

static uint32_t hxmss_load_be32(const uint8_t *input)
{
    return ((uint32_t)input[0]<<24)|((uint32_t)input[1]<<16)|((uint32_t)input[2]<<8)|input[3];
}

static void hxmss_store_be_n(uint8_t *output,uint32_t length,uint64_t value)
{
    for(uint32_t i=0; i<length; i++)
    {
        output[length-1-i]=(uint8_t)value;
        value>>=8;
    }
}

static void hxmss_addr_to_bytes(uint8_t output[HXMSS_ADRS_BYTES],const uint32_t addr[8])
{
    for(size_t i=0; i<8; i++)
    {
        hxmss_store_be32(output+i*4,addr[i]);
    }
}

static void hxmss_addr_set_type(uint32_t addr[8],uint32_t type)
{
    addr[3]=type;
    addr[4]=0;
    addr[5]=0;
    addr[6]=0;
    addr[7]=0;
}

static void hxmss_addr_set_key_and_mask(uint32_t addr[8],uint32_t key_and_mask)
{
    addr[7]=key_and_mask;
}

static void hxmss_addr_copy_subtree(uint32_t out[8],const uint32_t in[8])
{
    out[0]=in[0];
    out[1]=in[1];
    out[2]=in[2];
}

static void hxmss_addr_set_ots(uint32_t addr[8],uint32_t ots)
{
    addr[4]=ots;
}

static void hxmss_addr_set_chain(uint32_t addr[8],uint32_t chain)
{
    addr[5]=chain;
}

static void hxmss_addr_set_hash(uint32_t addr[8],uint32_t hash)
{
    addr[6]=hash;
}

static void hxmss_addr_set_ltree(uint32_t addr[8],uint32_t ltree)
{
    addr[4]=ltree;
}

static void hxmss_addr_set_tree_height(uint32_t addr[8],uint32_t tree_height)
{
    addr[5]=tree_height;
}

static void hxmss_addr_set_tree_index(uint32_t addr[8],uint32_t tree_index)
{
    addr[6]=tree_index;
}

static void hxmss_core_hash(const hxmss_params_t *params,const uint8_t *input,size_t input_length,uint8_t *output)
{
    if(params->hash_kind==HXMSS_HASH_SHA2)
    {
        if(params->n==32)
        {
            hsha2_sha256(input,input_length,output);
        }
        else
        {
            hsha2_sha512(input,input_length,output);
        }
    }
    else if(params->hash_kind==HXMSS_HASH_SHAKE128)
    {
        hsha3_shake128(input,input_length,output,params->n);
    }
    else
    {
        hsha3_shake256(input,input_length,output,params->n);
    }
}

static void hxmss_prf(const hxmss_params_t *params,uint8_t *output,const uint8_t input[32],const uint8_t *key)
{
    uint8_t buffer[HXMSS_MAX_N+HXMSS_MAX_N+32];
    hxmss_store_be_n(buffer,params->n,HXMSS_HASH_PADDING_PRF);
    memcpy(buffer+params->n,key,params->n);
    memcpy(buffer+2*params->n,input,32);
    hxmss_core_hash(params,buffer,2*params->n+32,output);
}

static void hxmss_prf_keygen(const hxmss_params_t *params,uint8_t *output,const uint8_t *input,const uint8_t *key)
{
    uint8_t buffer[3*HXMSS_MAX_N+32];
    hxmss_store_be_n(buffer,params->n,HXMSS_HASH_PADDING_PRF_KEYGEN);
    memcpy(buffer+params->n,key,params->n);
    memcpy(buffer+2*params->n,input,params->n+32);
    hxmss_core_hash(params,buffer,3*params->n+32,output);
    hsecure_zero(buffer,3*params->n+32);
}

static void hxmss_thash_f(const hxmss_params_t *params,uint8_t *output,const uint8_t *input,const uint8_t *pub_seed,uint32_t addr[8])
{
    uint8_t buffer[3*HXMSS_MAX_N];
    uint8_t addr_bytes[HXMSS_ADRS_BYTES];
    uint8_t bitmask[HXMSS_MAX_N];
    hxmss_store_be_n(buffer,params->n,HXMSS_HASH_PADDING_F);
    hxmss_addr_set_key_and_mask(addr,0);
    hxmss_addr_to_bytes(addr_bytes,addr);
    hxmss_prf(params,buffer+params->n,addr_bytes,pub_seed);
    hxmss_addr_set_key_and_mask(addr,1);
    hxmss_addr_to_bytes(addr_bytes,addr);
    hxmss_prf(params,bitmask,addr_bytes,pub_seed);
    for(uint32_t i=0; i<params->n; i++)
    {
        buffer[2*params->n+i]=(uint8_t)(input[i]^bitmask[i]);
    }
    hxmss_core_hash(params,buffer,3*params->n,output);
}

static void hxmss_thash_h(const hxmss_params_t *params,uint8_t *output,const uint8_t *input,const uint8_t *pub_seed,uint32_t addr[8])
{
    uint8_t buffer[4*HXMSS_MAX_N];
    uint8_t addr_bytes[HXMSS_ADRS_BYTES];
    uint8_t bitmask[HXMSS_MAX_N];
    hxmss_store_be_n(buffer,params->n,HXMSS_HASH_PADDING_H);
    hxmss_addr_set_key_and_mask(addr,0);
    hxmss_addr_to_bytes(addr_bytes,addr);
    hxmss_prf(params,buffer+params->n,addr_bytes,pub_seed);
    hxmss_addr_set_key_and_mask(addr,1);
    hxmss_addr_to_bytes(addr_bytes,addr);
    hxmss_prf(params,bitmask,addr_bytes,pub_seed);
    for(uint32_t i=0; i<params->n; i++)
    {
        buffer[2*params->n+i]=(uint8_t)(input[i]^bitmask[i]);
    }
    hxmss_addr_set_key_and_mask(addr,2);
    hxmss_addr_to_bytes(addr_bytes,addr);
    hxmss_prf(params,bitmask,addr_bytes,pub_seed);
    for(uint32_t i=0; i<params->n; i++)
    {
        buffer[3*params->n+i]=(uint8_t)(input[params->n+i]^bitmask[i]);
    }
    hxmss_core_hash(params,buffer,4*params->n,output);
}

static void hxmss_hash_message(const hxmss_params_t *params,uint8_t *output,const uint8_t *r,const uint8_t *root,uint32_t idx,const uint8_t *message,size_t message_length)
{
    uint8_t prefix[HXMSS_MAX_N];
    uint8_t idx_bytes[HXMSS_MAX_N];
    hxmss_store_be_n(prefix,params->n,HXMSS_HASH_PADDING_HASH);
    hxmss_store_be_n(idx_bytes,params->n,idx);
    if(params->hash_kind==HXMSS_HASH_SHA2)
    {
        if(params->n==32)
        {
            hsha2_sha256_context_t ctx;
            hsha2_sha256_t digest;
            hsha2_sha256_starts(&ctx);
            hsha2_sha256_update(&ctx,prefix,params->n);
            hsha2_sha256_update(&ctx,r,params->n);
            hsha2_sha256_update(&ctx,root,params->n);
            hsha2_sha256_update(&ctx,idx_bytes,params->n);
            if(message_length>0)
            {
                hsha2_sha256_update(&ctx,message,message_length);
            }
            hsha2_sha256_finish(&ctx,digest);
            memcpy(output,digest,params->n);
            hsecure_zero(digest,sizeof(digest));
            hsecure_zero(&ctx,sizeof(ctx));
        }
        else
        {
            hsha2_sha512_context_t ctx;
            hsha2_sha512_t digest;
            hsha2_sha512_starts(&ctx);
            hsha2_sha512_update(&ctx,prefix,params->n);
            hsha2_sha512_update(&ctx,r,params->n);
            hsha2_sha512_update(&ctx,root,params->n);
            hsha2_sha512_update(&ctx,idx_bytes,params->n);
            if(message_length>0)
            {
                hsha2_sha512_update(&ctx,message,message_length);
            }
            hsha2_sha512_finish(&ctx,digest);
            memcpy(output,digest,params->n);
            hsecure_zero(digest,sizeof(digest));
            hsecure_zero(&ctx,sizeof(ctx));
        }
    }
    else if(params->hash_kind==HXMSS_HASH_SHAKE128)
    {
        hsha3_shake128_context_t ctx;
        hsha3_shake128_starts(&ctx);
        hsha3_shake128_update(&ctx,prefix,params->n);
        hsha3_shake128_update(&ctx,r,params->n);
        hsha3_shake128_update(&ctx,root,params->n);
        hsha3_shake128_update(&ctx,idx_bytes,params->n);
        if(message_length>0)
        {
            hsha3_shake128_update(&ctx,message,message_length);
        }
        hsha3_shake128_finish(&ctx,output,params->n);
        hsecure_zero(&ctx,sizeof(ctx));
    }
    else
    {
        hsha3_shake256_context_t ctx;
        hsha3_shake256_starts(&ctx);
        hsha3_shake256_update(&ctx,prefix,params->n);
        hsha3_shake256_update(&ctx,r,params->n);
        hsha3_shake256_update(&ctx,root,params->n);
        hsha3_shake256_update(&ctx,idx_bytes,params->n);
        if(message_length>0)
        {
            hsha3_shake256_update(&ctx,message,message_length);
        }
        hsha3_shake256_finish(&ctx,output,params->n);
        hsecure_zero(&ctx,sizeof(ctx));
    }
    hsecure_zero(prefix,sizeof(prefix));
    hsecure_zero(idx_bytes,sizeof(idx_bytes));
}

static void hxmss_wots_expand_seed(const hxmss_params_t *params,uint8_t *outseeds,const uint8_t *inseed,const uint8_t *pub_seed,uint32_t addr[8])
{
    uint8_t buffer[HXMSS_MAX_N+HXMSS_ADRS_BYTES];
    hxmss_addr_set_hash(addr,0);
    hxmss_addr_set_key_and_mask(addr,0);
    memcpy(buffer,pub_seed,params->n);
    for(uint32_t i=0; i<params->len; i++)
    {
        hxmss_addr_set_chain(addr,i);
        hxmss_addr_to_bytes(buffer+params->n,addr);
        hxmss_prf_keygen(params,outseeds+(size_t)i*params->n,buffer,inseed);
    }
    hsecure_zero(buffer,sizeof(buffer));
}

static void hxmss_wots_chain(const hxmss_params_t *params,uint8_t *output,const uint8_t *input,uint32_t start,uint32_t steps,const uint8_t *pub_seed,uint32_t addr[8])
{
    memcpy(output,input,params->n);
    for(uint32_t i=start; i<start+steps && i<HXMSS_W; i++)
    {
        hxmss_addr_set_hash(addr,i);
        hxmss_thash_f(params,output,output,pub_seed,addr);
    }
}

static void hxmss_wots_chain_lengths(const hxmss_params_t *params,uint8_t *lengths,const uint8_t *message)
{
    uint32_t in=0;
    uint32_t bits=0;
    uint8_t total=0;
    for(uint32_t i=0; i<params->len1; i++)
    {
        if(bits==0)
        {
            total=message[in];
            in++;
            bits=8;
        }
        bits-=HXMSS_LOG_W;
        lengths[i]=(uint8_t)((total>>bits)&(HXMSS_W-1));
    }
    uint32_t csum=0;
    for(uint32_t i=0; i<params->len1; i++)
    {
        csum+=(HXMSS_W-1)-lengths[i];
    }
    csum<<=4;
    uint8_t csum_bytes[2];
    csum_bytes[0]=(uint8_t)(csum>>8);
    csum_bytes[1]=(uint8_t)csum;
    uint32_t csum_bits=8;
    uint8_t csum_total=csum_bytes[0];
    uint32_t csum_in=1;
    for(uint32_t i=0; i<params->len2; i++)
    {
        if(csum_bits==0)
        {
            csum_total=csum_bytes[csum_in];
            csum_in++;
            csum_bits=8;
        }
        csum_bits-=HXMSS_LOG_W;
        lengths[params->len1+i]=(uint8_t)((csum_total>>csum_bits)&(HXMSS_W-1));
    }
}

static void hxmss_wots_pkgen(const hxmss_params_t *params,uint8_t *pk,const uint8_t *sk_seed,const uint8_t *pub_seed,uint32_t addr[8])
{
    hxmss_wots_expand_seed(params,pk,sk_seed,pub_seed,addr);
    for(uint32_t i=0; i<params->len; i++)
    {
        hxmss_addr_set_chain(addr,i);
        hxmss_wots_chain(params,pk+(size_t)i*params->n,pk+(size_t)i*params->n,0,HXMSS_W-1,pub_seed,addr);
    }
}

static void hxmss_wots_sign(const hxmss_params_t *params,uint8_t *sig,const uint8_t *message,const uint8_t *sk_seed,const uint8_t *pub_seed,uint32_t addr[8])
{
    uint8_t lengths[HXMSS_MAX_WOTS_LEN];
    hxmss_wots_chain_lengths(params,lengths,message);
    hxmss_wots_expand_seed(params,sig,sk_seed,pub_seed,addr);
    for(uint32_t i=0; i<params->len; i++)
    {
        hxmss_addr_set_chain(addr,i);
        hxmss_wots_chain(params,sig+(size_t)i*params->n,sig+(size_t)i*params->n,0,lengths[i],pub_seed,addr);
    }
    hsecure_zero(lengths,sizeof(lengths));
}

static void hxmss_wots_pk_from_sig(const hxmss_params_t *params,uint8_t *pk,const uint8_t *sig,const uint8_t *message,const uint8_t *pub_seed,uint32_t addr[8])
{
    uint8_t lengths[HXMSS_MAX_WOTS_LEN];
    hxmss_wots_chain_lengths(params,lengths,message);
    for(uint32_t i=0; i<params->len; i++)
    {
        hxmss_addr_set_chain(addr,i);
        hxmss_wots_chain(params,pk+(size_t)i*params->n,sig+(size_t)i*params->n,lengths[i],HXMSS_W-1-lengths[i],pub_seed,addr);
    }
    hsecure_zero(lengths,sizeof(lengths));
}

static void hxmss_ltree(const hxmss_params_t *params,uint8_t *leaf,uint8_t *wots_pk,const uint8_t *pub_seed,uint32_t addr[8])
{
    uint32_t length=params->len;
    uint32_t height=0;
    hxmss_addr_set_tree_height(addr,height);
    while(length>1)
    {
        uint32_t parent_nodes=length>>1;
        for(uint32_t i=0; i<parent_nodes; i++)
        {
            hxmss_addr_set_tree_index(addr,i);
            hxmss_thash_h(params,wots_pk+(size_t)i*params->n,wots_pk+(size_t)i*2*params->n,pub_seed,addr);
        }
        if((length&1)!=0)
        {
            memcpy(wots_pk+(size_t)(length>>1)*params->n,wots_pk+(size_t)(length-1)*params->n,params->n);
            length=(length>>1)+1;
        }
        else
        {
            length>>=1;
        }
        height++;
        hxmss_addr_set_tree_height(addr,height);
    }
    memcpy(leaf,wots_pk,params->n);
}

static void hxmss_gen_leaf(const hxmss_params_t *params,uint8_t *leaf,const uint8_t *sk_seed,const uint8_t *pub_seed,uint32_t ltree_addr[8],uint32_t ots_addr[8])
{
    uint8_t wots_pk[HXMSS_MAX_WOTS_SIG_BYTES];
    hxmss_wots_pkgen(params,wots_pk,sk_seed,pub_seed,ots_addr);
    hxmss_ltree(params,leaf,wots_pk,pub_seed,ltree_addr);
    hsecure_zero(wots_pk,sizeof(wots_pk));
}

static void hxmss_treehash(const hxmss_params_t *params,uint8_t *root,uint8_t *auth_path,const uint8_t *sk_seed,const uint8_t *pub_seed,uint32_t leaf_idx,const uint32_t subtree_addr[8])
{
    uint8_t stack[(HXMSS_MAX_HEIGHT+1)*HXMSS_MAX_N];
    uint32_t heights[HXMSS_MAX_HEIGHT+1];
    uint32_t offset=0;
    uint32_t ots_addr[8]= {0};
    uint32_t ltree_addr[8]= {0};
    uint32_t node_addr[8]= {0};
    hxmss_addr_copy_subtree(ots_addr,subtree_addr);
    hxmss_addr_copy_subtree(ltree_addr,subtree_addr);
    hxmss_addr_copy_subtree(node_addr,subtree_addr);
    hxmss_addr_set_type(ots_addr,HXMSS_ADDR_TYPE_OTS);
    hxmss_addr_set_type(ltree_addr,HXMSS_ADDR_TYPE_LTREE);
    hxmss_addr_set_type(node_addr,HXMSS_ADDR_TYPE_HASHTREE);
    uint32_t leaf_count=(uint32_t)1<<params->h;
    for(uint32_t idx=0; idx<leaf_count; idx++)
    {
        hxmss_addr_set_ltree(ltree_addr,idx);
        hxmss_addr_set_ots(ots_addr,idx);
        uint8_t *node=stack+(size_t)offset*params->n;
        hxmss_gen_leaf(params,node,sk_seed,pub_seed,ltree_addr,ots_addr);
        heights[offset]=0;
        offset++;
        if(auth_path!=NULL && ((leaf_idx^1u)==idx))
        {
            memcpy(auth_path,stack+(size_t)(offset-1)*params->n,params->n);
        }
        while(offset>=2 && heights[offset-1]==heights[offset-2])
        {
            uint32_t tree_idx=idx>>(heights[offset-1]+1);
            hxmss_addr_set_tree_height(node_addr,heights[offset-1]);
            hxmss_addr_set_tree_index(node_addr,tree_idx);
            hxmss_thash_h(params,stack+(size_t)(offset-2)*params->n,stack+(size_t)(offset-2)*params->n,pub_seed,node_addr);
            offset--;
            heights[offset-1]++;
            if(auth_path!=NULL && (((leaf_idx>>heights[offset-1])^1u)==tree_idx))
            {
                memcpy(auth_path+(size_t)heights[offset-1]*params->n,stack+(size_t)(offset-1)*params->n,params->n);
            }
        }
    }
    memcpy(root,stack,params->n);
    hsecure_zero(stack,sizeof(stack));
}

static bool hxmss_random_bytes(uint8_t *buffer,size_t length)
{
    if(hgetrandom(buffer,length,0)!=(hgetrandom_ssize_t)length)
    {
        hsecure_zero(buffer,length);
        return false;
    }
    return true;
}

bool hxmss_oid_is_supported(uint32_t oid)
{
    hxmss_params_t params;
    return hxmss_params_init(&params,oid);
}

size_t hxmss_public_key_size(uint32_t oid)
{
    hxmss_params_t params;
    if(!hxmss_params_init(&params,oid))
    {
        return 0;
    }
    return params.public_key_bytes;
}

size_t hxmss_private_key_size(uint32_t oid)
{
    hxmss_params_t params;
    if(!hxmss_params_init(&params,oid))
    {
        return 0;
    }
    return params.private_key_bytes;
}

size_t hxmss_signature_size(uint32_t oid)
{
    hxmss_params_t params;
    if(!hxmss_params_init(&params,oid))
    {
        return 0;
    }
    return params.signature_bytes;
}

bool hxmss_keypair_derand(uint32_t oid,uint8_t *public_key,size_t public_key_length,uint8_t *private_key,size_t private_key_length,const uint8_t *seed)
{
    hxmss_params_t params;
    if(!hxmss_params_init(&params,oid))
    {
        return false;
    }
    if(public_key==NULL || private_key==NULL || seed==NULL
            || public_key_length!=params.public_key_bytes || private_key_length!=params.private_key_bytes)
    {
        if((public_key!=NULL) && (public_key_length==params.public_key_bytes))
        {
            hsecure_zero(public_key,params.public_key_bytes);
        }
        if((private_key!=NULL) && (private_key_length==params.private_key_bytes))
        {
            hsecure_zero(private_key,params.private_key_bytes);
        }
        return false;
    }
    hxmss_store_be32(public_key,oid);
    hxmss_store_be32(private_key,oid);
    hxmss_store_be32(private_key+4,0);
    uint8_t *sk_seed=private_key+8;
    uint8_t *sk_prf=sk_seed+params.n;
    uint8_t *sk_root=sk_prf+params.n;
    uint8_t *sk_pub_seed=sk_root+params.n;
    uint8_t *pk_root=public_key+4;
    uint8_t *pk_pub_seed=pk_root+params.n;
    memcpy(sk_seed,seed,params.n);
    memcpy(sk_prf,seed+params.n,params.n);
    memcpy(sk_pub_seed,seed+2*params.n,params.n);
    memcpy(pk_pub_seed,sk_pub_seed,params.n);
    uint32_t subtree_addr[8]= {0};
    hxmss_treehash(&params,pk_root,NULL,sk_seed,pk_pub_seed,0,subtree_addr);
    memcpy(sk_root,pk_root,params.n);
    return true;
}

bool hxmss_keypair(uint32_t oid,uint8_t *public_key,size_t public_key_length,uint8_t *private_key,size_t private_key_length)
{
    hxmss_params_t params;
    if(!hxmss_params_init(&params,oid))
    {
        return false;
    }
    if(public_key==NULL || private_key==NULL
            || public_key_length!=params.public_key_bytes || private_key_length!=params.private_key_bytes)
    {
        if((public_key!=NULL) && (public_key_length==params.public_key_bytes))
        {
            hsecure_zero(public_key,params.public_key_bytes);
        }
        if((private_key!=NULL) && (private_key_length==params.private_key_bytes))
        {
            hsecure_zero(private_key,params.private_key_bytes);
        }
        return false;
    }
    uint8_t seed[3*HXMSS_MAX_N];
    if(!hxmss_random_bytes(seed,3*params.n))
    {
        hsecure_zero(seed,sizeof(seed));
        hsecure_zero(public_key,params.public_key_bytes);
        hsecure_zero(private_key,params.private_key_bytes);
        return false;
    }
    bool result=hxmss_keypair_derand(oid,public_key,public_key_length,private_key,private_key_length,seed);
    hsecure_zero(seed,sizeof(seed));
    if(!result)
    {
        hsecure_zero(public_key,params.public_key_bytes);
        hsecure_zero(private_key,params.private_key_bytes);
    }
    return result;
}

bool hxmss_sign(uint8_t *signature,size_t signature_length,const uint8_t *message,size_t message_length,uint8_t *private_key,size_t private_key_length)
{
    hxmss_params_t params;
    if(signature==NULL || private_key==NULL)
    {
        return false;
    }
    if(private_key_length<4U)
    {
        hsecure_zero(signature,signature_length);
        return false;
    }
    uint32_t oid=hxmss_load_be32(private_key);
    if(!hxmss_params_init(&params,oid))
    {
        hsecure_zero(signature,signature_length);
        return false;
    }
    if(signature_length!=params.signature_bytes)
    {
        return false;
    }
    if((message==NULL && message_length>0) || private_key_length!=params.private_key_bytes)
    {
        hsecure_zero(signature,signature_length);
        return false;
    }
    uint32_t idx=hxmss_load_be32(private_key+4);
    uint32_t max_leaves=(uint32_t)1<<params.h;
    if(idx>=max_leaves)
    {
        hsecure_zero(signature,signature_length);
        return false;
    }
    /* 先推进叶序号，保证任何后续失败或输出的签名都不会复用该叶节点。 */
    hxmss_store_be32(private_key+4,idx+1);
    const uint8_t *sk_seed=private_key+8;
    const uint8_t *sk_prf=sk_seed+params.n;
    const uint8_t *sk_root=sk_prf+params.n;
    const uint8_t *sk_pub_seed=sk_root+params.n;
    uint8_t idx32[32];
    hxmss_store_be_n(idx32,sizeof(idx32),idx);
    uint8_t r[HXMSS_MAX_N];
    hxmss_prf(&params,r,idx32,sk_prf);
    uint8_t message_hash[HXMSS_MAX_N];
    hxmss_hash_message(&params,message_hash,r,sk_root,idx,message,message_length);
    hxmss_store_be32(signature,idx);
    memcpy(signature+4,r,params.n);
    uint8_t *sig_ots=signature+4+params.n;
    uint8_t *auth_path=sig_ots+params.wots_sig_bytes;
    uint32_t ots_addr[8]= {0};
    hxmss_addr_set_type(ots_addr,HXMSS_ADDR_TYPE_OTS);
    hxmss_addr_set_ots(ots_addr,idx);
    hxmss_wots_sign(&params,sig_ots,message_hash,sk_seed,sk_pub_seed,ots_addr);
    uint32_t subtree_addr[8]= {0};
    uint8_t computed_root[HXMSS_MAX_N];
    hxmss_treehash(&params,computed_root,auth_path,sk_seed,sk_pub_seed,idx,subtree_addr);
    bool root_ok=(memcmp(computed_root,sk_root,params.n)==0);
    if(idx+1>=max_leaves)
    {
        /* 叶节点耗尽后清零私钥秘密字段，防止后续误用。 */
        hsecure_zero(private_key+8,private_key_length-8);
        hxmss_store_be32(private_key+4,max_leaves);
    }
    hsecure_zero(idx32,sizeof(idx32));
    hsecure_zero(r,sizeof(r));
    hsecure_zero(message_hash,sizeof(message_hash));
    hsecure_zero(computed_root,sizeof(computed_root));
    if(!root_ok)
    {
        hsecure_zero(signature,signature_length);
    }
    return root_ok;
}

static void hxmss_compute_root(const hxmss_params_t *params,uint8_t *root,const uint8_t *leaf,uint32_t leaf_idx,const uint8_t *auth_path,const uint8_t *pub_seed,uint32_t addr[8])
{
    uint8_t buffer[2*HXMSS_MAX_N];
    if((leaf_idx&1u)!=0)
    {
        memcpy(buffer,auth_path,params->n);
        memcpy(buffer+params->n,leaf,params->n);
    }
    else
    {
        memcpy(buffer,leaf,params->n);
        memcpy(buffer+params->n,auth_path,params->n);
    }
    auth_path+=params->n;
    for(uint32_t i=0; i<params->h-1; i++)
    {
        hxmss_addr_set_tree_height(addr,i);
        leaf_idx>>=1;
        hxmss_addr_set_tree_index(addr,leaf_idx);
        if((leaf_idx&1u)!=0)
        {
            hxmss_thash_h(params,buffer+params->n,buffer,pub_seed,addr);
            memcpy(buffer,auth_path,params->n);
        }
        else
        {
            hxmss_thash_h(params,buffer,buffer,pub_seed,addr);
            memcpy(buffer+params->n,auth_path,params->n);
        }
        auth_path+=params->n;
    }
    hxmss_addr_set_tree_height(addr,params->h-1);
    leaf_idx>>=1;
    hxmss_addr_set_tree_index(addr,leaf_idx);
    hxmss_thash_h(params,root,buffer,pub_seed,addr);
    hsecure_zero(buffer,sizeof(buffer));
}

bool hxmss_verify(const uint8_t *signature,size_t signature_length,const uint8_t *message,size_t message_length,const uint8_t *public_key,size_t public_key_length)
{
    hxmss_params_t params;
    if(signature==NULL || public_key==NULL)
    {
        return false;
    }
    if(message==NULL && message_length>0)
    {
        return false;
    }
    if(public_key_length<HXMSS_OID_BYTES)
    {
        return false;
    }
    uint32_t oid=hxmss_load_be32(public_key);
    if(!hxmss_params_init(&params,oid))
    {
        return false;
    }
    if(public_key_length!=params.public_key_bytes || signature_length!=params.signature_bytes)
    {
        return false;
    }
    const uint8_t *pk_root=public_key+4;
    const uint8_t *pk_seed=pk_root+params.n;
    uint32_t idx=hxmss_load_be32(signature);
    uint32_t max_leaves=(uint32_t)1<<params.h;
    if(idx>=max_leaves)
    {
        return false;
    }
    const uint8_t *r=signature+4;
    const uint8_t *sig_ots=signature+4+params.n;
    const uint8_t *auth_path=sig_ots+params.wots_sig_bytes;
    uint8_t message_hash[HXMSS_MAX_N];
    hxmss_hash_message(&params,message_hash,r,pk_root,idx,message,message_length);
    uint8_t wots_pk[HXMSS_MAX_WOTS_SIG_BYTES];
    uint8_t leaf[HXMSS_MAX_N];
    uint8_t root[HXMSS_MAX_N];
    uint32_t ots_addr[8]= {0};
    hxmss_addr_set_type(ots_addr,HXMSS_ADDR_TYPE_OTS);
    hxmss_addr_set_ots(ots_addr,idx);
    hxmss_wots_pk_from_sig(&params,wots_pk,sig_ots,message_hash,pk_seed,ots_addr);
    uint32_t ltree_addr[8]= {0};
    hxmss_addr_set_type(ltree_addr,HXMSS_ADDR_TYPE_LTREE);
    hxmss_addr_set_ltree(ltree_addr,idx);
    hxmss_ltree(&params,leaf,wots_pk,pk_seed,ltree_addr);
    uint32_t node_addr[8]= {0};
    hxmss_addr_set_type(node_addr,HXMSS_ADDR_TYPE_HASHTREE);
    hxmss_compute_root(&params,root,leaf,idx,auth_path,pk_seed,node_addr);
    bool ok=(hconstant_time_memcmp(root,pk_root,params.n)==0);
    hsecure_zero(message_hash,sizeof(message_hash));
    hsecure_zero(wots_pk,sizeof(wots_pk));
    hsecure_zero(leaf,sizeof(leaf));
    hsecure_zero(root,sizeof(root));
    return ok;
}


#undef HXMSS_ADRS_BYTES
#undef HXMSS_W
#undef HXMSS_LOG_W
#undef HXMSS_MAX_WOTS_LEN
#undef HXMSS_MAX_WOTS_SIG_BYTES
#undef HXMSS_ADDR_TYPE_OTS
#undef HXMSS_ADDR_TYPE_LTREE
#undef HXMSS_ADDR_TYPE_HASHTREE
#undef HXMSS_HASH_PADDING_F
#undef HXMSS_HASH_PADDING_H
#undef HXMSS_HASH_PADDING_HASH
#undef HXMSS_HASH_PADDING_PRF
#undef HXMSS_HASH_PADDING_PRF_KEYGEN
