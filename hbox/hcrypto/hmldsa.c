/***************************************************************
 * Name:      hmldsa.c
 * Purpose:   实现ML-DSA(FIPS 204)接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hmldsa.h"
#include "../hdefaults.h"
#include "hsecurezero.h"
#include "hconstanttime.h"
#include "hsha.h"
#include <string.h>

#include "hmldsa/sign.c"

static bool hmldsa_random_bytes(uint8_t *buffer,size_t length)
{
    if(hgetrandom(buffer,length,0)!=(hgetrandom_ssize_t)length)
    {
        hsecure_zero(buffer,length);
        return false;
    }
    return true;
}

static bool hmldsa_keypair_generate(uint8_t *public_key,uint8_t *secret_key,const hmldsa_params_t *params)
{
    uint8_t seed[HMLDSA_SEED_BYTES];
    bool result;

    if((public_key==NULL) || (secret_key==NULL))
    {
        if(public_key!=NULL)
        {
            hsecure_zero(public_key,params->public_key_bytes);
        }
        if(secret_key!=NULL)
        {
            hsecure_zero(secret_key,params->secret_key_bytes);
        }
        return false;
    }
    if(!hmldsa_random_bytes(seed,sizeof(seed)))
    {
        hsecure_zero(seed,sizeof(seed));
        hsecure_zero(public_key,params->public_key_bytes);
        hsecure_zero(secret_key,params->secret_key_bytes);
        return false;
    }
    result=hmldsa_keypair_internal(public_key,secret_key,seed,params);
    hsecure_zero(seed,sizeof(seed));
    if(!result)
    {
        hsecure_zero(public_key,params->public_key_bytes);
        hsecure_zero(secret_key,params->secret_key_bytes);
    }
    return result;
}

static bool hmldsa_keypair_derive(uint8_t *public_key,uint8_t *secret_key,const uint8_t *seed,const hmldsa_params_t *params)
{
    if((public_key==NULL) || (secret_key==NULL) || (seed==NULL))
    {
        if(public_key!=NULL)
        {
            hsecure_zero(public_key,params->public_key_bytes);
        }
        if(secret_key!=NULL)
        {
            hsecure_zero(secret_key,params->secret_key_bytes);
        }
        return false;
    }
    bool result=hmldsa_keypair_internal(public_key,secret_key,seed,params);
    if(!result)
    {
        hsecure_zero(public_key,params->public_key_bytes);
        hsecure_zero(secret_key,params->secret_key_bytes);
    }
    return result;
}

static bool hmldsa_public_key_from_secret_value(uint8_t *public_key,const uint8_t *secret_key,const hmldsa_params_t *params)
{
    uint8_t rho[HMLDSA_SEED_BYTES];
    uint8_t key[HMLDSA_SEED_BYTES];
    uint8_t tr[HMLDSA_TR_BYTES];
    hmldsa_workspace_t *workspace=NULL;
    bool result=false;

    if((public_key==NULL) || (secret_key==NULL) || (params==NULL))
    {
        if(public_key!=NULL)
        {
            hsecure_zero(public_key,params->public_key_bytes);
        }
        return false;
    }
    workspace=hmldsa_workspace_create();
    if(workspace==NULL)
    {
        hsecure_zero(public_key,params->public_key_bytes);
        return false;
    }
    hmldsa_unpack_sk(rho,key,tr,&workspace->k[1],&workspace->l[0],&workspace->k[0],secret_key,params);
    hmldsa_matrix_expand(workspace->matrix,rho,params);
    workspace->l[1]=workspace->l[0];
    hmldsa_polyvecl_ntt(&workspace->l[1],params->l);
    hmldsa_matrix_pointwise_montgomery(&workspace->k[2],workspace->matrix,&workspace->l[1],params);
    hmldsa_polyveck_invntt(&workspace->k[2],params->k);
    hmldsa_polyveck_add(&workspace->k[2],&workspace->k[2],&workspace->k[0],params->k);
    hmldsa_polyveck_reduce(&workspace->k[2],params->k);
    hmldsa_polyveck_caddq(&workspace->k[2],params->k);
    hmldsa_polyveck_power2round(&workspace->k[3],&workspace->k[1],&workspace->k[2],params->k);
    hmldsa_pack_pk(public_key,rho,&workspace->k[3],params);
    result=true;
    hmldsa_workspace_clear(workspace);
    hsecure_zero(rho,sizeof(rho));
    hsecure_zero(key,sizeof(key));
    hsecure_zero(tr,sizeof(tr));
    if(!result)
    {
        hsecure_zero(public_key,params->public_key_bytes);
    }
    return result;
}

static bool hmldsa_message_arguments_valid(const uint8_t *message,size_t message_length,const uint8_t *context,size_t context_length)
{
    if((message==NULL) && (message_length!=0))
    {
        return false;
    }
    if((context==NULL) && (context_length!=0))
    {
        return false;
    }
    if(context_length>HMLDSA_MAX_CONTEXT_BYTES)
    {
        return false;
    }
    return true;
}

static bool hmldsa_sign_message(uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *context,size_t context_length,const uint8_t *secret_key,const uint8_t *randomizer,const hmldsa_params_t *params)
{
    uint8_t rnd[HMLDSA_RANDOMIZER_BYTES];
    uint8_t mu[HMLDSA_MU_BYTES];
    bool result;

    if(signature==NULL)
    {
        return false;
    }
    if(secret_key==NULL)
    {
        hsecure_zero(signature,params->signature_bytes);
        return false;
    }
    if(!hmldsa_message_arguments_valid(message,message_length,context,context_length))
    {
        hsecure_zero(signature,params->signature_bytes);
        return false;
    }

    if(randomizer==NULL)
    {
        if(!hmldsa_random_bytes(rnd,sizeof(rnd)))
        {
            hsecure_zero(rnd,sizeof(rnd));
            hsecure_zero(signature,params->signature_bytes);
            return false;
        }
    }
    else
    {
        memcpy(rnd,randomizer,sizeof(rnd));
    }

    hmldsa_hash_mu(mu,secret_key+2*HMLDSA_SEED_BYTES,context,context_length,message,message_length);
    result=hmldsa_sign_internal(signature,mu,secret_key,rnd,params);
    hsecure_zero(mu,sizeof(mu));
    hsecure_zero(rnd,sizeof(rnd));
    if(!result)
    {
        hsecure_zero(signature,params->signature_bytes);
    }
    return result;
}

static bool hmldsa_verify_message(const uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *context,size_t context_length,const uint8_t *public_key,const hmldsa_params_t *params)
{
    uint8_t tr[HMLDSA_TR_BYTES];
    uint8_t mu[HMLDSA_MU_BYTES];
    bool result;

    if((signature==NULL) || (public_key==NULL))
    {
        return false;
    }
    if(!hmldsa_message_arguments_valid(message,message_length,context,context_length))
    {
        return false;
    }
    hmldsa_shake256(tr,sizeof(tr),public_key,params->public_key_bytes);
    hmldsa_hash_mu(mu,tr,context,context_length,message,message_length);
    result=hmldsa_verify_internal(signature,mu,public_key,params);
    hsecure_zero(tr,sizeof(tr));
    hsecure_zero(mu,sizeof(mu));
    return result;
}

static bool hmldsa_mu_value(const uint8_t *public_key,const uint8_t *message,size_t message_length,const uint8_t *context,size_t context_length,uint8_t *mu,const hmldsa_params_t *params)
{
    uint8_t tr[HMLDSA_TR_BYTES];

    if((public_key==NULL) || (mu==NULL))
    {
        if(mu!=NULL)
        {
            hsecure_zero(mu,HMLDSA_MU_BYTES);
        }
        return false;
    }
    if(!hmldsa_message_arguments_valid(message,message_length,context,context_length))
    {
        hsecure_zero(mu,HMLDSA_MU_BYTES);
        return false;
    }
    hmldsa_shake256(tr,sizeof(tr),public_key,params->public_key_bytes);
    hmldsa_hash_mu(mu,tr,context,context_length,message,message_length);
    hsecure_zero(tr,sizeof(tr));
    return true;
}

static bool hmldsa_prehash_digest(uint8_t *digest,size_t *digest_length,hmldsa_hash_algorithm_t hash_algorithm,const uint8_t *message,size_t message_length)
{
    static const uint8_t empty[1]={0};
    if(digest==NULL||digest_length==NULL) return false;
    *digest_length=0;
    if((message==NULL)&&(message_length!=0)) return false;
    if(message==NULL) message=empty;
    switch(hash_algorithm)
    {
    case HMLDSA_HASH_SHA256:
        if(hsha2_sha256(message,message_length,digest)!=0) return false;
        *digest_length=32;
        return true;
    case HMLDSA_HASH_SHA384:
        if(hsha2_sha384(message,message_length,digest)!=0) return false;
        *digest_length=48;
        return true;
    case HMLDSA_HASH_SHA512:
        if(hsha2_sha512(message,message_length,digest)!=0) return false;
        *digest_length=64;
        return true;
    case HMLDSA_HASH_SHA224:
        if(hsha2_sha224(message,message_length,digest)!=0) return false;
        *digest_length=28;
        return true;
    case HMLDSA_HASH_SHA512_224:
        if(hsha2_sha512_224(message,message_length,digest)!=0) return false;
        *digest_length=28;
        return true;
    case HMLDSA_HASH_SHA512_256:
        if(hsha2_sha512_256(message,message_length,digest)!=0) return false;
        *digest_length=32;
        return true;
    case HMLDSA_HASH_SHA3_224:
        if(hsha3_sha224(message,message_length,digest)!=0) return false;
        *digest_length=28;
        return true;
    case HMLDSA_HASH_SHA3_256:
        if(hsha3_sha256(message,message_length,digest)!=0) return false;
        *digest_length=32;
        return true;
    case HMLDSA_HASH_SHA3_384:
        if(hsha3_sha384(message,message_length,digest)!=0) return false;
        *digest_length=48;
        return true;
    case HMLDSA_HASH_SHA3_512:
        if(hsha3_sha512(message,message_length,digest)!=0) return false;
        *digest_length=64;
        return true;
    case HMLDSA_HASH_SHAKE128:
        if(hsha3_shake128(message,message_length,digest,32)!=0) return false;
        *digest_length=32;
        return true;
    case HMLDSA_HASH_SHAKE256:
        if(hsha3_shake256(message,message_length,digest,64)!=0) return false;
        *digest_length=64;
        return true;
    default:
        return false;
    }
}

static bool hmldsa_hash_mu_prehash(uint8_t mu[64],const uint8_t tr[64],const uint8_t *context,size_t context_length,hmldsa_hash_algorithm_t hash_algorithm,const uint8_t *message,size_t message_length)
{
    static const uint8_t oid_prefix[10]={0x06,0x09,0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x02};
    uint8_t digest[64];
    size_t digest_length=0;
    uint8_t oid[11];
    uint8_t domain[2];
    hmldsa_shake_ctx_t ctx_hash;

    if((hash_algorithm<HMLDSA_HASH_SHA256)||(hash_algorithm>HMLDSA_HASH_SHAKE256))
    {
        return false;
    }
    if(!hmldsa_prehash_digest(digest,&digest_length,hash_algorithm,message,message_length))
    {
        hsecure_zero(digest,sizeof(digest));
        return false;
    }
    memcpy(oid,oid_prefix,sizeof(oid_prefix));
    oid[sizeof(oid_prefix)]=(uint8_t)hash_algorithm;
    domain[0]=1;
    domain[1]=(uint8_t)context_length;

    hmldsa_shake_init(&ctx_hash,HMLDSA_SHAKE256_RATE);
    hmldsa_shake_absorb(&ctx_hash,tr,HMLDSA_TR_BYTES);
    hmldsa_shake_absorb(&ctx_hash,domain,sizeof(domain));
    hmldsa_shake_absorb(&ctx_hash,context,context_length);
    hmldsa_shake_absorb(&ctx_hash,oid,sizeof(oid));
    hmldsa_shake_absorb(&ctx_hash,digest,digest_length);
    hmldsa_shake_finalize(&ctx_hash);
    hmldsa_shake_squeeze(&ctx_hash,mu,64);
    hsecure_zero(&ctx_hash,sizeof(ctx_hash));
    hsecure_zero(digest,sizeof(digest));
    return true;
}

static bool hmldsa_prehash_sign_value(uint8_t *signature,const uint8_t *message,size_t message_length,hmldsa_hash_algorithm_t hash_algorithm,const uint8_t *context,size_t context_length,const uint8_t *secret_key,const uint8_t *randomizer,const hmldsa_params_t *params)
{
    uint8_t rnd[HMLDSA_RANDOMIZER_BYTES];
    uint8_t mu[HMLDSA_MU_BYTES];
    bool result=false;

    if(signature==NULL)
    {
        return false;
    }
    if(secret_key==NULL)
    {
        hsecure_zero(signature,params->signature_bytes);
        return false;
    }
    if(!hmldsa_message_arguments_valid(message,message_length,context,context_length))
    {
        hsecure_zero(signature,params->signature_bytes);
        return false;
    }
    if(!hmldsa_hash_mu_prehash(mu,secret_key+2*HMLDSA_SEED_BYTES,context,context_length,hash_algorithm,message,message_length))
    {
        hsecure_zero(mu,sizeof(mu));
        hsecure_zero(signature,params->signature_bytes);
        return false;
    }
    if(randomizer==NULL)
    {
        if(!hmldsa_random_bytes(rnd,sizeof(rnd)))
        {
            hsecure_zero(rnd,sizeof(rnd));
            hsecure_zero(mu,sizeof(mu));
            hsecure_zero(signature,params->signature_bytes);
            return false;
        }
    }
    else
    {
        memcpy(rnd,randomizer,sizeof(rnd));
    }
    result=hmldsa_sign_internal(signature,mu,secret_key,rnd,params);
    hsecure_zero(mu,sizeof(mu));
    hsecure_zero(rnd,sizeof(rnd));
    if(!result)
    {
        hsecure_zero(signature,params->signature_bytes);
    }
    return result;
}

static bool hmldsa_prehash_verify_value(const uint8_t *signature,const uint8_t *message,size_t message_length,hmldsa_hash_algorithm_t hash_algorithm,const uint8_t *context,size_t context_length,const uint8_t *public_key,const hmldsa_params_t *params)
{
    uint8_t tr[HMLDSA_TR_BYTES];
    uint8_t mu[HMLDSA_MU_BYTES];
    bool result=false;

    if((signature==NULL)||(public_key==NULL))
    {
        return false;
    }
    if(!hmldsa_message_arguments_valid(message,message_length,context,context_length))
    {
        return false;
    }
    hmldsa_shake256(tr,sizeof(tr),public_key,params->public_key_bytes);
    if(hmldsa_hash_mu_prehash(mu,tr,context,context_length,hash_algorithm,message,message_length))
    {
        result=hmldsa_verify_internal(signature,mu,public_key,params);
    }
    hsecure_zero(tr,sizeof(tr));
    hsecure_zero(mu,sizeof(mu));
    return result;
}

static bool hmldsa_sign_mu_value(uint8_t *signature,const uint8_t *mu,const uint8_t *secret_key,const uint8_t *randomizer,const hmldsa_params_t *params)
{
    uint8_t rnd[HMLDSA_RANDOMIZER_BYTES];
    bool result;

    if(signature==NULL)
    {
        return false;
    }
    if((mu==NULL) || (secret_key==NULL))
    {
        hsecure_zero(signature,params->signature_bytes);
        return false;
    }

    if(randomizer==NULL)
    {
        if(!hmldsa_random_bytes(rnd,sizeof(rnd)))
        {
            hsecure_zero(rnd,sizeof(rnd));
            hsecure_zero(signature,params->signature_bytes);
            return false;
        }
    }
    else
    {
        memcpy(rnd,randomizer,sizeof(rnd));
    }

    result=hmldsa_sign_internal(signature,mu,secret_key,rnd,params);
    hsecure_zero(rnd,sizeof(rnd));
    if(!result)
    {
        hsecure_zero(signature,params->signature_bytes);
    }
    return result;
}

static bool hmldsa_verify_mu_value(const uint8_t *signature,const uint8_t *mu,const uint8_t *public_key,const hmldsa_params_t *params)
{
    if((signature==NULL) || (mu==NULL) || (public_key==NULL))
    {
        return false;
    }
    return hmldsa_verify_internal(signature,mu,public_key,params);
}

static bool hmldsa_zero_signature(uint8_t *signature,const hmldsa_params_t *params)
{
    if(signature!=NULL)
    {
        hsecure_zero(signature,params->signature_bytes);
    }
    return false;
}

bool hmldsa44_keypair(uint8_t *public_key,uint8_t *secret_key)
{
    return hmldsa_keypair_generate(public_key,secret_key,&hmldsa_params_44);
}

bool hmldsa44_keypair_derand(uint8_t *public_key,uint8_t *secret_key,const uint8_t *seed)
{
    return hmldsa_keypair_derive(public_key,secret_key,seed,&hmldsa_params_44);
}

bool hmldsa44_sign(uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *secret_key)
{
    return hmldsa_sign_message(signature,message,message_length,NULL,0,secret_key,NULL,&hmldsa_params_44);
}

bool hmldsa44_sign_derand(uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *secret_key,const uint8_t *randomizer)
{
    if(randomizer==NULL)
    {
        return hmldsa_zero_signature(signature,&hmldsa_params_44);
    }
    return hmldsa_sign_message(signature,message,message_length,NULL,0,secret_key,randomizer,&hmldsa_params_44);
}

bool hmldsa44_sign_ctx(uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *context,size_t context_length,const uint8_t *secret_key)
{
    return hmldsa_sign_message(signature,message,message_length,context,context_length,secret_key,NULL,&hmldsa_params_44);
}

bool hmldsa44_sign_ctx_derand(uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *context,size_t context_length,const uint8_t *secret_key,const uint8_t *randomizer)
{
    if(randomizer==NULL)
    {
        return hmldsa_zero_signature(signature,&hmldsa_params_44);
    }
    return hmldsa_sign_message(signature,message,message_length,context,context_length,secret_key,randomizer,&hmldsa_params_44);
}

bool hmldsa44_verify(const uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *public_key)
{
    return hmldsa_verify_message(signature,message,message_length,NULL,0,public_key,&hmldsa_params_44);
}

bool hmldsa44_verify_ctx(const uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *context,size_t context_length,const uint8_t *public_key)
{
    return hmldsa_verify_message(signature,message,message_length,context,context_length,public_key,&hmldsa_params_44);
}

bool hmldsa44_prehash_sign(uint8_t *signature,const uint8_t *message,size_t message_length,hmldsa_hash_algorithm_t hash_algorithm,const uint8_t *context,size_t context_length,const uint8_t *secret_key)
{
    return hmldsa_prehash_sign_value(signature,message,message_length,hash_algorithm,context,context_length,secret_key,NULL,&hmldsa_params_44);
}

bool hmldsa44_prehash_sign_derand(uint8_t *signature,const uint8_t *message,size_t message_length,hmldsa_hash_algorithm_t hash_algorithm,const uint8_t *context,size_t context_length,const uint8_t *secret_key,const uint8_t *randomizer)
{
    if(randomizer==NULL)
    {
        return hmldsa_zero_signature(signature,&hmldsa_params_44);
    }
    return hmldsa_prehash_sign_value(signature,message,message_length,hash_algorithm,context,context_length,secret_key,randomizer,&hmldsa_params_44);
}

bool hmldsa44_prehash_verify(const uint8_t *signature,const uint8_t *message,size_t message_length,hmldsa_hash_algorithm_t hash_algorithm,const uint8_t *context,size_t context_length,const uint8_t *public_key)
{
    return hmldsa_prehash_verify_value(signature,message,message_length,hash_algorithm,context,context_length,public_key,&hmldsa_params_44);
}

bool hmldsa44_mu(const uint8_t *public_key,const uint8_t *message,size_t message_length,const uint8_t *context,size_t context_length,uint8_t *mu)
{
    return hmldsa_mu_value(public_key,message,message_length,context,context_length,mu,&hmldsa_params_44);
}

bool hmldsa44_sign_mu(uint8_t *signature,const uint8_t *mu,const uint8_t *secret_key)
{
    return hmldsa_sign_mu_value(signature,mu,secret_key,NULL,&hmldsa_params_44);
}

bool hmldsa44_sign_mu_derand(uint8_t *signature,const uint8_t *mu,const uint8_t *secret_key,const uint8_t *randomizer)
{
    if(randomizer==NULL)
    {
        return hmldsa_zero_signature(signature,&hmldsa_params_44);
    }
    return hmldsa_sign_mu_value(signature,mu,secret_key,randomizer,&hmldsa_params_44);
}

bool hmldsa44_verify_mu(const uint8_t *signature,const uint8_t *mu,const uint8_t *public_key)
{
    return hmldsa_verify_mu_value(signature,mu,public_key,&hmldsa_params_44);
}

bool hmldsa65_keypair(uint8_t *public_key,uint8_t *secret_key)
{
    return hmldsa_keypair_generate(public_key,secret_key,&hmldsa_params_65);
}

bool hmldsa65_keypair_derand(uint8_t *public_key,uint8_t *secret_key,const uint8_t *seed)
{
    return hmldsa_keypair_derive(public_key,secret_key,seed,&hmldsa_params_65);
}

bool hmldsa65_sign(uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *secret_key)
{
    return hmldsa_sign_message(signature,message,message_length,NULL,0,secret_key,NULL,&hmldsa_params_65);
}

bool hmldsa65_sign_derand(uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *secret_key,const uint8_t *randomizer)
{
    if(randomizer==NULL)
    {
        return hmldsa_zero_signature(signature,&hmldsa_params_65);
    }
    return hmldsa_sign_message(signature,message,message_length,NULL,0,secret_key,randomizer,&hmldsa_params_65);
}

bool hmldsa65_sign_ctx(uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *context,size_t context_length,const uint8_t *secret_key)
{
    return hmldsa_sign_message(signature,message,message_length,context,context_length,secret_key,NULL,&hmldsa_params_65);
}

bool hmldsa65_sign_ctx_derand(uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *context,size_t context_length,const uint8_t *secret_key,const uint8_t *randomizer)
{
    if(randomizer==NULL)
    {
        return hmldsa_zero_signature(signature,&hmldsa_params_65);
    }
    return hmldsa_sign_message(signature,message,message_length,context,context_length,secret_key,randomizer,&hmldsa_params_65);
}

bool hmldsa65_verify(const uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *public_key)
{
    return hmldsa_verify_message(signature,message,message_length,NULL,0,public_key,&hmldsa_params_65);
}

bool hmldsa65_verify_ctx(const uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *context,size_t context_length,const uint8_t *public_key)
{
    return hmldsa_verify_message(signature,message,message_length,context,context_length,public_key,&hmldsa_params_65);
}

bool hmldsa65_prehash_sign(uint8_t *signature,const uint8_t *message,size_t message_length,hmldsa_hash_algorithm_t hash_algorithm,const uint8_t *context,size_t context_length,const uint8_t *secret_key)
{
    return hmldsa_prehash_sign_value(signature,message,message_length,hash_algorithm,context,context_length,secret_key,NULL,&hmldsa_params_65);
}

bool hmldsa65_prehash_sign_derand(uint8_t *signature,const uint8_t *message,size_t message_length,hmldsa_hash_algorithm_t hash_algorithm,const uint8_t *context,size_t context_length,const uint8_t *secret_key,const uint8_t *randomizer)
{
    if(randomizer==NULL)
    {
        return hmldsa_zero_signature(signature,&hmldsa_params_65);
    }
    return hmldsa_prehash_sign_value(signature,message,message_length,hash_algorithm,context,context_length,secret_key,randomizer,&hmldsa_params_65);
}

bool hmldsa65_prehash_verify(const uint8_t *signature,const uint8_t *message,size_t message_length,hmldsa_hash_algorithm_t hash_algorithm,const uint8_t *context,size_t context_length,const uint8_t *public_key)
{
    return hmldsa_prehash_verify_value(signature,message,message_length,hash_algorithm,context,context_length,public_key,&hmldsa_params_65);
}

bool hmldsa65_mu(const uint8_t *public_key,const uint8_t *message,size_t message_length,const uint8_t *context,size_t context_length,uint8_t *mu)
{
    return hmldsa_mu_value(public_key,message,message_length,context,context_length,mu,&hmldsa_params_65);
}

bool hmldsa65_sign_mu(uint8_t *signature,const uint8_t *mu,const uint8_t *secret_key)
{
    return hmldsa_sign_mu_value(signature,mu,secret_key,NULL,&hmldsa_params_65);
}

bool hmldsa65_sign_mu_derand(uint8_t *signature,const uint8_t *mu,const uint8_t *secret_key,const uint8_t *randomizer)
{
    if(randomizer==NULL)
    {
        return hmldsa_zero_signature(signature,&hmldsa_params_65);
    }
    return hmldsa_sign_mu_value(signature,mu,secret_key,randomizer,&hmldsa_params_65);
}

bool hmldsa65_verify_mu(const uint8_t *signature,const uint8_t *mu,const uint8_t *public_key)
{
    return hmldsa_verify_mu_value(signature,mu,public_key,&hmldsa_params_65);
}

bool hmldsa87_keypair(uint8_t *public_key,uint8_t *secret_key)
{
    return hmldsa_keypair_generate(public_key,secret_key,&hmldsa_params_87);
}

bool hmldsa87_keypair_derand(uint8_t *public_key,uint8_t *secret_key,const uint8_t *seed)
{
    return hmldsa_keypair_derive(public_key,secret_key,seed,&hmldsa_params_87);
}

bool hmldsa87_sign(uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *secret_key)
{
    return hmldsa_sign_message(signature,message,message_length,NULL,0,secret_key,NULL,&hmldsa_params_87);
}

bool hmldsa87_sign_derand(uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *secret_key,const uint8_t *randomizer)
{
    if(randomizer==NULL)
    {
        return hmldsa_zero_signature(signature,&hmldsa_params_87);
    }
    return hmldsa_sign_message(signature,message,message_length,NULL,0,secret_key,randomizer,&hmldsa_params_87);
}

bool hmldsa87_sign_ctx(uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *context,size_t context_length,const uint8_t *secret_key)
{
    return hmldsa_sign_message(signature,message,message_length,context,context_length,secret_key,NULL,&hmldsa_params_87);
}

bool hmldsa87_sign_ctx_derand(uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *context,size_t context_length,const uint8_t *secret_key,const uint8_t *randomizer)
{
    if(randomizer==NULL)
    {
        return hmldsa_zero_signature(signature,&hmldsa_params_87);
    }
    return hmldsa_sign_message(signature,message,message_length,context,context_length,secret_key,randomizer,&hmldsa_params_87);
}

bool hmldsa87_verify(const uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *public_key)
{
    return hmldsa_verify_message(signature,message,message_length,NULL,0,public_key,&hmldsa_params_87);
}

bool hmldsa87_verify_ctx(const uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *context,size_t context_length,const uint8_t *public_key)
{
    return hmldsa_verify_message(signature,message,message_length,context,context_length,public_key,&hmldsa_params_87);
}

bool hmldsa87_prehash_sign(uint8_t *signature,const uint8_t *message,size_t message_length,hmldsa_hash_algorithm_t hash_algorithm,const uint8_t *context,size_t context_length,const uint8_t *secret_key)
{
    return hmldsa_prehash_sign_value(signature,message,message_length,hash_algorithm,context,context_length,secret_key,NULL,&hmldsa_params_87);
}

bool hmldsa87_prehash_sign_derand(uint8_t *signature,const uint8_t *message,size_t message_length,hmldsa_hash_algorithm_t hash_algorithm,const uint8_t *context,size_t context_length,const uint8_t *secret_key,const uint8_t *randomizer)
{
    if(randomizer==NULL)
    {
        return hmldsa_zero_signature(signature,&hmldsa_params_87);
    }
    return hmldsa_prehash_sign_value(signature,message,message_length,hash_algorithm,context,context_length,secret_key,randomizer,&hmldsa_params_87);
}

bool hmldsa87_prehash_verify(const uint8_t *signature,const uint8_t *message,size_t message_length,hmldsa_hash_algorithm_t hash_algorithm,const uint8_t *context,size_t context_length,const uint8_t *public_key)
{
    return hmldsa_prehash_verify_value(signature,message,message_length,hash_algorithm,context,context_length,public_key,&hmldsa_params_87);
}

bool hmldsa87_mu(const uint8_t *public_key,const uint8_t *message,size_t message_length,const uint8_t *context,size_t context_length,uint8_t *mu)
{
    return hmldsa_mu_value(public_key,message,message_length,context,context_length,mu,&hmldsa_params_87);
}

bool hmldsa87_sign_mu(uint8_t *signature,const uint8_t *mu,const uint8_t *secret_key)
{
    return hmldsa_sign_mu_value(signature,mu,secret_key,NULL,&hmldsa_params_87);
}

bool hmldsa87_sign_mu_derand(uint8_t *signature,const uint8_t *mu,const uint8_t *secret_key,const uint8_t *randomizer)
{
    if(randomizer==NULL)
    {
        return hmldsa_zero_signature(signature,&hmldsa_params_87);
    }
    return hmldsa_sign_mu_value(signature,mu,secret_key,randomizer,&hmldsa_params_87);
}

bool hmldsa87_verify_mu(const uint8_t *signature,const uint8_t *mu,const uint8_t *public_key)
{
    return hmldsa_verify_mu_value(signature,mu,public_key,&hmldsa_params_87);
}

bool hmldsa44_public_key_from_secret(uint8_t *public_key,const uint8_t *secret_key)
{
    return hmldsa_public_key_from_secret_value(public_key,secret_key,&hmldsa_params_44);
}

bool hmldsa65_public_key_from_secret(uint8_t *public_key,const uint8_t *secret_key)
{
    return hmldsa_public_key_from_secret_value(public_key,secret_key,&hmldsa_params_65);
}

bool hmldsa87_public_key_from_secret(uint8_t *public_key,const uint8_t *secret_key)
{
    return hmldsa_public_key_from_secret_value(public_key,secret_key,&hmldsa_params_87);
}
