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
#include <string.h>

#include "hmldsa/sign.c"

static bool hmldsa_random_bytes(uint8_t *buffer,size_t length)
{
    return hgetrandom(buffer,length,0)==(hgetrandom_ssize_t)length;
}

static bool hmldsa_keypair_generate(uint8_t *public_key,uint8_t *secret_key,const hmldsa_params_t *params)
{
    uint8_t seed[HMLDSA_SEED_BYTES];
    bool result;

    if((public_key==NULL) || (secret_key==NULL))
    {
        return false;
    }
    if(!hmldsa_random_bytes(seed,sizeof(seed)))
    {
        return false;
    }
    result=hmldsa_keypair_internal(public_key,secret_key,seed,params);
    hsecure_zero(seed,sizeof(seed));
    return result;
}

static bool hmldsa_keypair_derive(uint8_t *public_key,uint8_t *secret_key,const uint8_t *seed,const hmldsa_params_t *params)
{
    if((public_key==NULL) || (secret_key==NULL) || (seed==NULL))
    {
        return false;
    }
    return hmldsa_keypair_internal(public_key,secret_key,seed,params);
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

    if((signature==NULL) || (secret_key==NULL))
    {
        return false;
    }
    if(!hmldsa_message_arguments_valid(message,message_length,context,context_length))
    {
        return false;
    }

    if(randomizer==NULL)
    {
        if(!hmldsa_random_bytes(rnd,sizeof(rnd)))
        {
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
        return false;
    }
    if(!hmldsa_message_arguments_valid(message,message_length,context,context_length))
    {
        return false;
    }
    hmldsa_shake256(tr,sizeof(tr),public_key,params->public_key_bytes);
    hmldsa_hash_mu(mu,tr,context,context_length,message,message_length);
    hsecure_zero(tr,sizeof(tr));
    return true;
}

static bool hmldsa_sign_mu_value(uint8_t *signature,const uint8_t *mu,const uint8_t *secret_key,const uint8_t *randomizer,const hmldsa_params_t *params)
{
    uint8_t rnd[HMLDSA_RANDOMIZER_BYTES];
    bool result;

    if((signature==NULL) || (mu==NULL) || (secret_key==NULL))
    {
        return false;
    }

    if(randomizer==NULL)
    {
        if(!hmldsa_random_bytes(rnd,sizeof(rnd)))
        {
            return false;
        }
    }
    else
    {
        memcpy(rnd,randomizer,sizeof(rnd));
    }

    result=hmldsa_sign_internal(signature,mu,secret_key,rnd,params);
    hsecure_zero(rnd,sizeof(rnd));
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
        return false;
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
        return false;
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
        return false;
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
        return false;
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
        return false;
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
        return false;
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
        return false;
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
        return false;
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
        return false;
    }
    return hmldsa_sign_mu_value(signature,mu,secret_key,randomizer,&hmldsa_params_87);
}

bool hmldsa87_verify_mu(const uint8_t *signature,const uint8_t *mu,const uint8_t *public_key)
{
    return hmldsa_verify_mu_value(signature,mu,public_key,&hmldsa_params_87);
}
