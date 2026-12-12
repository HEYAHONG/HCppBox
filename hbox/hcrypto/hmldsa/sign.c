/*
 * ML-DSA密钥生成、签名与验签(FIPS 204 Algorithm 6/7/8)。
 */
#ifndef HMLDSA_SIGN_C
#define HMLDSA_SIGN_C
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include "params.h"
#include "packing.c"

const hmldsa_params_t hmldsa_params_44=
{
    4,4,2,39,78,(1 << 17),((HMLDSA_Q-1)/88),80,
    32,576,96,192,1312,2560,2420
};

const hmldsa_params_t hmldsa_params_65=
{
    6,5,4,49,196,(1 << 19),((HMLDSA_Q-1)/32),55,
    48,640,128,128,1952,4032,3309
};

const hmldsa_params_t hmldsa_params_87=
{
    8,7,2,60,120,(1 << 19),((HMLDSA_Q-1)/32),75,
    64,640,96,128,2592,4896,4627
};

typedef struct
{
    hmldsa_poly_t matrix[HMLDSA_MAX_K*HMLDSA_MAX_L];
    hmldsa_polyvecl_t l[4];
    hmldsa_polyveck_t k[6];
    hmldsa_poly_t challenge;
    uint8_t w1_encoded[HMLDSA_MAX_K*HMLDSA_MAX_POLYW1_BYTES];
    uint8_t seedbuf[HMLDSA_SEED_BYTES+HMLDSA_TR_BYTES+HMLDSA_SEED_BYTES+HMLDSA_RND_BYTES+64];
} hmldsa_workspace_t;

static void hmldsa_workspace_clear(hmldsa_workspace_t *workspace)
{
    if(workspace!=NULL)
    {
        hsecure_zero(workspace,sizeof(*workspace));
        hfree(workspace);
    }
}

static hmldsa_workspace_t *hmldsa_workspace_create(void)
{
    hmldsa_workspace_t *workspace=(hmldsa_workspace_t *)hmalloc(sizeof(hmldsa_workspace_t));
    if(workspace!=NULL)
    {
        memset(workspace,0,sizeof(*workspace));
    }
    return workspace;
}

static void hmldsa_hash_mu(uint8_t mu[64],const uint8_t tr[64],const uint8_t *ctx,size_t ctx_len,const uint8_t *message,size_t message_len)
{
    hmldsa_shake_ctx_t ctx_hash;
    uint8_t domain[2];

    domain[0]=0;
    domain[1]=(uint8_t)ctx_len;

    hmldsa_shake_init(&ctx_hash,HMLDSA_SHAKE256_RATE);
    hmldsa_shake_absorb(&ctx_hash,tr,HMLDSA_TR_BYTES);
    hmldsa_shake_absorb(&ctx_hash,domain,sizeof(domain));
    hmldsa_shake_absorb(&ctx_hash,ctx,ctx_len);
    hmldsa_shake_absorb(&ctx_hash,message,message_len);
    hmldsa_shake_finalize(&ctx_hash);
    hmldsa_shake_squeeze(&ctx_hash,mu,64);
    hsecure_zero(&ctx_hash,sizeof(ctx_hash));
}

static void hmldsa_hash_rhoprime(uint8_t rhoprime[64],const uint8_t key[32],const uint8_t rnd[32],const uint8_t mu[64])
{
    hmldsa_shake_ctx_t ctx;

    hmldsa_shake_init(&ctx,HMLDSA_SHAKE256_RATE);
    hmldsa_shake_absorb(&ctx,key,HMLDSA_SEED_BYTES);
    hmldsa_shake_absorb(&ctx,rnd,HMLDSA_RND_BYTES);
    hmldsa_shake_absorb(&ctx,mu,64);
    hmldsa_shake_finalize(&ctx);
    hmldsa_shake_squeeze(&ctx,rhoprime,64);
    hsecure_zero(&ctx,sizeof(ctx));
}

static void hmldsa_hash_challenge(uint8_t *ctilde,const uint8_t mu[64],const uint8_t *w1_encoded,size_t w1_length,size_t ctilde_length)
{
    hmldsa_shake_ctx_t ctx;

    hmldsa_shake_init(&ctx,HMLDSA_SHAKE256_RATE);
    hmldsa_shake_absorb(&ctx,mu,64);
    hmldsa_shake_absorb(&ctx,w1_encoded,w1_length);
    hmldsa_shake_finalize(&ctx);
    hmldsa_shake_squeeze(&ctx,ctilde,ctilde_length);
    hsecure_zero(&ctx,sizeof(ctx));
}

static bool hmldsa_keypair_internal(uint8_t *public_key,uint8_t *secret_key,const uint8_t seed[32],const hmldsa_params_t *params)
{
    uint8_t input[34];
    hmldsa_workspace_t *workspace=hmldsa_workspace_create();
    bool result=false;

    if(workspace==NULL)
    {
        return false;
    }

    memcpy(input,seed,HMLDSA_SEED_BYTES);
    input[HMLDSA_SEED_BYTES]=(uint8_t)params->k;
    input[HMLDSA_SEED_BYTES+1]=(uint8_t)params->l;
    hmldsa_shake256(workspace->seedbuf,HMLDSA_SEED_BYTES+64+HMLDSA_SEED_BYTES,input,sizeof(input));

    const uint8_t *rho=workspace->seedbuf;
    const uint8_t *rhoprime=rho+HMLDSA_SEED_BYTES;
    const uint8_t *key=rhoprime+64;

    hmldsa_matrix_expand(workspace->matrix,rho,params);

    for(int i=0; i<params->l; i++)
    {
        hmldsa_poly_uniform_eta(&workspace->l[0].vec[i],rhoprime,(uint16_t)i,params->eta);
    }
    for(int i=0; i<params->k; i++)
    {
        hmldsa_poly_uniform_eta(&workspace->k[0].vec[i],rhoprime,(uint16_t)(params->l+i),params->eta);
    }

    workspace->l[1]=workspace->l[0];
    hmldsa_polyvecl_ntt(&workspace->l[1],params->l);
    hmldsa_matrix_pointwise_montgomery(&workspace->k[2],workspace->matrix,&workspace->l[1],params);
    hmldsa_polyveck_invntt(&workspace->k[2],params->k);
    hmldsa_polyveck_add(&workspace->k[2],&workspace->k[2],&workspace->k[0],params->k);
    hmldsa_polyveck_reduce(&workspace->k[2],params->k);
    hmldsa_polyveck_caddq(&workspace->k[2],params->k);
    hmldsa_polyveck_power2round(&workspace->k[3],&workspace->k[1],&workspace->k[2],params->k);

    hmldsa_pack_pk(public_key,rho,&workspace->k[3],params);
    {
        uint8_t tr[HMLDSA_TR_BYTES];
        hmldsa_shake256(tr,sizeof(tr),public_key,params->public_key_bytes);
        hmldsa_pack_sk(secret_key,rho,key,tr,&workspace->k[1],&workspace->l[0],&workspace->k[0],params);
        hsecure_zero(tr,sizeof(tr));
    }

    result=true;
    hsecure_zero(input,sizeof(input));
    hmldsa_workspace_clear(workspace);
    return result;
}

static bool hmldsa_sign_internal(uint8_t *signature,const uint8_t *message,size_t message_len,const uint8_t *ctx,size_t ctx_len,const uint8_t *secret_key,const uint8_t rnd[32],const hmldsa_params_t *params)
{
    uint8_t mu[64];
    uint8_t ctilde[HMLDSA_MAX_CTILDE_BYTES];
    hmldsa_workspace_t *workspace=hmldsa_workspace_create();
    bool result=false;

    if(workspace==NULL)
    {
        return false;
    }

    uint8_t *rho=workspace->seedbuf;
    uint8_t *key=rho+HMLDSA_SEED_BYTES;
    uint8_t *tr=key+HMLDSA_SEED_BYTES;
    uint8_t *rhoprime=tr+HMLDSA_TR_BYTES;

    hmldsa_unpack_sk(rho,key,tr,&workspace->k[1],&workspace->l[0],&workspace->k[0],secret_key,params);

    hmldsa_hash_mu(mu,tr,ctx,ctx_len,message,message_len);
    hmldsa_hash_rhoprime(rhoprime,key,rnd,mu);
    hmldsa_matrix_expand(workspace->matrix,rho,params);

    hmldsa_polyvecl_ntt(&workspace->l[0],params->l);
    hmldsa_polyveck_ntt(&workspace->k[0],params->k);
    hmldsa_polyveck_ntt(&workspace->k[1],params->k);

    const uint32_t max_nonce=((uint32_t)UINT16_MAX-(uint32_t)params->l)/(uint32_t)params->l;
    for(uint32_t nonce=0; nonce<=max_nonce; nonce++)
    {
        for(int i=0; i<params->l; i++)
        {
            hmldsa_poly_uniform_gamma1(&workspace->l[1].vec[i],rhoprime,(uint16_t)(nonce*(uint32_t)params->l+(uint32_t)i),params->gamma1);
        }

        workspace->l[3]=workspace->l[1];
        hmldsa_polyvecl_ntt(&workspace->l[3],params->l);
        hmldsa_matrix_pointwise_montgomery(&workspace->k[2],workspace->matrix,&workspace->l[3],params);
        hmldsa_polyveck_invntt(&workspace->k[2],params->k);
        hmldsa_polyveck_caddq(&workspace->k[2],params->k);
        hmldsa_polyveck_decompose(&workspace->k[4],&workspace->k[3],&workspace->k[2],params->k,params->gamma2);
        hmldsa_polyveck_pack_w1(workspace->w1_encoded,&workspace->k[4],params->k,params->polyw1_bytes,params->gamma2);

        hmldsa_hash_challenge(ctilde,mu,workspace->w1_encoded,(size_t)params->k*params->polyw1_bytes,params->ctilde_bytes);
        hmldsa_poly_challenge(&workspace->challenge,ctilde,params->ctilde_bytes,params->tau);
        hmldsa_ntt(&workspace->challenge);

        bool rejected=false;
        for(int i=0; i<params->l; i++)
        {
            hmldsa_poly_pointwise_montgomery(&workspace->l[2].vec[i],&workspace->challenge,&workspace->l[0].vec[i]);
            hmldsa_invntt_tomont(&workspace->l[2].vec[i]);
            hmldsa_poly_add(&workspace->l[2].vec[i],&workspace->l[2].vec[i],&workspace->l[1].vec[i]);
            hmldsa_poly_reduce(&workspace->l[2].vec[i]);
            if(hmldsa_poly_chknorm(&workspace->l[2].vec[i],params->gamma1-params->beta))
            {
                rejected=true;
                break;
            }
        }
        if(rejected)
        {
            continue;
        }

        hmldsa_polyveck_pointwise_poly_montgomery(&workspace->k[5],&workspace->challenge,&workspace->k[0],params->k);
        hmldsa_polyveck_invntt(&workspace->k[5],params->k);
        hmldsa_polyveck_sub(&workspace->k[3],&workspace->k[3],&workspace->k[5],params->k);
        hmldsa_polyveck_reduce(&workspace->k[3],params->k);
        if(hmldsa_polyveck_chknorm(&workspace->k[3],params->k,params->gamma2-params->beta))
        {
            continue;
        }

        hmldsa_polyveck_pointwise_poly_montgomery(&workspace->k[5],&workspace->challenge,&workspace->k[1],params->k);
        hmldsa_polyveck_invntt(&workspace->k[5],params->k);
        hmldsa_polyveck_reduce(&workspace->k[5],params->k);
        if(hmldsa_polyveck_chknorm(&workspace->k[5],params->k,params->gamma2))
        {
            continue;
        }

        hmldsa_polyveck_add(&workspace->k[3],&workspace->k[3],&workspace->k[5],params->k);
        unsigned int hint_count=hmldsa_polyveck_make_hint(&workspace->k[5],&workspace->k[3],&workspace->k[4],params->k,params->gamma2);
        if(hint_count>(unsigned int)params->omega)
        {
            continue;
        }

        hmldsa_pack_sig(signature,ctilde,&workspace->l[2],&workspace->k[5],params);
        result=true;
        break;
    }

    if(!result)
    {
        memset(signature,0,params->signature_bytes);
    }
    hsecure_zero(mu,sizeof(mu));
    hsecure_zero(ctilde,sizeof(ctilde));
    hmldsa_workspace_clear(workspace);
    return result;
}

static bool hmldsa_verify_internal(const uint8_t *signature,const uint8_t *message,size_t message_len,const uint8_t *ctx,size_t ctx_len,const uint8_t *public_key,const hmldsa_params_t *params)
{
    uint8_t mu[64];
    uint8_t tr[HMLDSA_TR_BYTES];
    uint8_t ctilde[HMLDSA_MAX_CTILDE_BYTES];
    uint8_t expected[HMLDSA_MAX_CTILDE_BYTES];
    hmldsa_workspace_t *workspace=hmldsa_workspace_create();
    bool result=false;

    if(workspace==NULL)
    {
        return false;
    }

    uint8_t *rho=workspace->seedbuf;

    hmldsa_unpack_pk(rho,&workspace->k[0],public_key,params);
    if(!hmldsa_unpack_sig(ctilde,&workspace->l[0],&workspace->k[5],signature,params))
    {
        goto cleanup;
    }
    if(hmldsa_polyvecl_chknorm(&workspace->l[0],params->l,params->gamma1-params->beta))
    {
        goto cleanup;
    }

    hmldsa_shake256(tr,sizeof(tr),public_key,params->public_key_bytes);
    hmldsa_hash_mu(mu,tr,ctx,ctx_len,message,message_len);

    hmldsa_poly_challenge(&workspace->challenge,ctilde,params->ctilde_bytes,params->tau);
    hmldsa_ntt(&workspace->challenge);
    hmldsa_polyveck_shiftl(&workspace->k[0],params->k);
    hmldsa_polyveck_ntt(&workspace->k[0],params->k);
    hmldsa_polyveck_pointwise_poly_montgomery(&workspace->k[1],&workspace->challenge,&workspace->k[0],params->k);

    hmldsa_matrix_expand(workspace->matrix,rho,params);
    hmldsa_polyvecl_ntt(&workspace->l[0],params->l);
    hmldsa_matrix_pointwise_montgomery(&workspace->k[2],workspace->matrix,&workspace->l[0],params);
    hmldsa_polyveck_sub(&workspace->k[2],&workspace->k[2],&workspace->k[1],params->k);
    hmldsa_polyveck_reduce(&workspace->k[2],params->k);
    hmldsa_polyveck_invntt(&workspace->k[2],params->k);
    hmldsa_polyveck_caddq(&workspace->k[2],params->k);

    hmldsa_polyveck_use_hint(&workspace->k[3],&workspace->k[2],&workspace->k[5],params->k,params->gamma2);
    hmldsa_polyveck_pack_w1(workspace->w1_encoded,&workspace->k[3],params->k,params->polyw1_bytes,params->gamma2);
    hmldsa_hash_challenge(expected,mu,workspace->w1_encoded,(size_t)params->k*params->polyw1_bytes,params->ctilde_bytes);

    result=(hconstant_time_memcmp(expected,ctilde,params->ctilde_bytes)==0);

cleanup:
    hsecure_zero(mu,sizeof(mu));
    hsecure_zero(tr,sizeof(tr));
    hsecure_zero(ctilde,sizeof(ctilde));
    hsecure_zero(expected,sizeof(expected));
    hmldsa_workspace_clear(workspace);
    return result;
}

#endif /* HMLDSA_SIGN_C */
