/***************************************************************
 * Name:      hslhdsa.c
 * Purpose:   实现SLH-DSA(FIPS 205)接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hslhdsa.h"
#include "../hdefaults.h"
#include "hsecurezero.h"
#include <string.h>

#include "hslhdsa/params.c"
#include "hslhdsa/adrs.c"
#include "hslhdsa/hash.c"
#include "hslhdsa/wots.c"
#include "hslhdsa/fors.c"
#include "hslhdsa/xmss.c"
#include "hslhdsa/hypertree.c"
#include "hslhdsa/sign.c"

static bool hslhdsa_random_bytes(uint8_t *buffer,size_t length)
{
    if(hgetrandom(buffer,length,0)!=(hgetrandom_ssize_t)length)
    {
        hsecure_zero(buffer,length);
        return false;
    }
    return true;
}

static bool hslhdsa_keypair_generate(const hslhdsa_params_t *parameter_set,uint8_t *public_key,uint8_t *secret_key)
{
    uint8_t seed[3*HSLHDSA_MAX_N];

    if((public_key==NULL) || (secret_key==NULL))
    {
        if(public_key!=NULL)
        {
            hsecure_zero(public_key,parameter_set->public_key_bytes);
        }
        if(secret_key!=NULL)
        {
            hsecure_zero(secret_key,parameter_set->secret_key_bytes);
        }
        return false;
    }
    if(!hslhdsa_random_bytes(seed,parameter_set->seed_bytes))
    {
        hsecure_zero(seed,sizeof(seed));
        hsecure_zero(public_key,parameter_set->public_key_bytes);
        hsecure_zero(secret_key,parameter_set->secret_key_bytes);
        return false;
    }
    hslhdsa_keypair_internal(parameter_set,seed,public_key,secret_key);
    hsecure_zero(seed,sizeof(seed));
    return true;
}

static bool hslhdsa_keypair_derive(const hslhdsa_params_t *parameter_set,uint8_t *public_key,uint8_t *secret_key,const uint8_t *seed)
{
    if((public_key==NULL) || (secret_key==NULL) || (seed==NULL))
    {
        if(public_key!=NULL)
        {
            hsecure_zero(public_key,parameter_set->public_key_bytes);
        }
        if(secret_key!=NULL)
        {
            hsecure_zero(secret_key,parameter_set->secret_key_bytes);
        }
        return false;
    }
    hslhdsa_keypair_internal(parameter_set,seed,public_key,secret_key);
    return true;
}

static bool hslhdsa_message_valid(const uint8_t *message,size_t message_length)
{
    return (message!=NULL) || (message_length==0);
}

static bool hslhdsa_context_valid(const uint8_t *context,size_t context_length)
{
    if((context==NULL) && (context_length!=0))
    {
        return false;
    }
    return context_length<=HSLHDSA_MAX_CONTEXT_BYTES;
}

static bool hslhdsa_sign_message(const hslhdsa_params_t *parameter_set,uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *context,size_t context_length,const uint8_t *secret_key,const uint8_t *opt_rand)
{
    uint8_t randomizer[HSLHDSA_MAX_N];

    if(signature==NULL)
    {
        return false;
    }
    if(secret_key==NULL)
    {
        hsecure_zero(signature,parameter_set->signature_bytes);
        return false;
    }
    if(!hslhdsa_message_valid(message,message_length) || !hslhdsa_context_valid(context,context_length))
    {
        hsecure_zero(signature,parameter_set->signature_bytes);
        return false;
    }
    if(opt_rand==NULL)
    {
        if(!hslhdsa_random_bytes(randomizer,parameter_set->n))
        {
            hsecure_zero(randomizer,sizeof(randomizer));
            hsecure_zero(signature,parameter_set->signature_bytes);
            return false;
        }
    }
    else
    {
        memcpy(randomizer,opt_rand,parameter_set->n);
    }
    hslhdsa_sign_internal(parameter_set,secret_key,randomizer,context,context_length,message,message_length,signature);
    hsecure_zero(randomizer,sizeof(randomizer));
    return true;
}

static bool hslhdsa_verify_message(const hslhdsa_params_t *parameter_set,const uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *context,size_t context_length,const uint8_t *public_key)
{
    if((signature==NULL) || (public_key==NULL))
    {
        return false;
    }
    if(!hslhdsa_message_valid(message,message_length) || !hslhdsa_context_valid(context,context_length))
    {
        return false;
    }
    return hslhdsa_verify_internal(parameter_set,signature,context,context_length,message,message_length,public_key);
}

#define HSLHDSA_DEFINE_PARAMETER_SET(prefix,parameter_set) \
    bool prefix##_keypair(uint8_t *public_key,uint8_t *secret_key) \
    { \
        return hslhdsa_keypair_generate(&(parameter_set),public_key,secret_key); \
    } \
    bool prefix##_keypair_derand(uint8_t *public_key,uint8_t *secret_key,const uint8_t *seed) \
    { \
        return hslhdsa_keypair_derive(&(parameter_set),public_key,secret_key,seed); \
    } \
    bool prefix##_sign(uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *secret_key) \
    { \
        return hslhdsa_sign_message(&(parameter_set),signature,message,message_length,NULL,0,secret_key,NULL); \
    } \
    bool prefix##_sign_derand(uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *secret_key,const uint8_t *opt_rand) \
    { \
        if(opt_rand==NULL) \
        { \
            if(signature!=NULL) \
            { \
                hsecure_zero(signature,(parameter_set).signature_bytes); \
            } \
            return false; \
        } \
        return hslhdsa_sign_message(&(parameter_set),signature,message,message_length,NULL,0,secret_key,opt_rand); \
    } \
    bool prefix##_sign_ctx(uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *context,size_t context_length,const uint8_t *secret_key) \
    { \
        return hslhdsa_sign_message(&(parameter_set),signature,message,message_length,context,context_length,secret_key,NULL); \
    } \
    bool prefix##_sign_ctx_derand(uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *context,size_t context_length,const uint8_t *secret_key,const uint8_t *opt_rand) \
    { \
        if(opt_rand==NULL) \
        { \
            if(signature!=NULL) \
            { \
                hsecure_zero(signature,(parameter_set).signature_bytes); \
            } \
            return false; \
        } \
        return hslhdsa_sign_message(&(parameter_set),signature,message,message_length,context,context_length,secret_key,opt_rand); \
    } \
    bool prefix##_verify(const uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *public_key) \
    { \
        return hslhdsa_verify_message(&(parameter_set),signature,message,message_length,NULL,0,public_key); \
    } \
    bool prefix##_verify_ctx(const uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *context,size_t context_length,const uint8_t *public_key) \
    { \
        return hslhdsa_verify_message(&(parameter_set),signature,message,message_length,context,context_length,public_key); \
    }

HSLHDSA_DEFINE_PARAMETER_SET(hslhdsa_sha2_128s,hslhdsa_params_sha2_128s)

HSLHDSA_DEFINE_PARAMETER_SET(hslhdsa_sha2_128f,hslhdsa_params_sha2_128f)

HSLHDSA_DEFINE_PARAMETER_SET(hslhdsa_sha2_192s,hslhdsa_params_sha2_192s)

HSLHDSA_DEFINE_PARAMETER_SET(hslhdsa_sha2_192f,hslhdsa_params_sha2_192f)

HSLHDSA_DEFINE_PARAMETER_SET(hslhdsa_sha2_256s,hslhdsa_params_sha2_256s)

HSLHDSA_DEFINE_PARAMETER_SET(hslhdsa_sha2_256f,hslhdsa_params_sha2_256f)

HSLHDSA_DEFINE_PARAMETER_SET(hslhdsa_shake_128s,hslhdsa_params_shake_128s)

HSLHDSA_DEFINE_PARAMETER_SET(hslhdsa_shake_128f,hslhdsa_params_shake_128f)

HSLHDSA_DEFINE_PARAMETER_SET(hslhdsa_shake_192s,hslhdsa_params_shake_192s)

HSLHDSA_DEFINE_PARAMETER_SET(hslhdsa_shake_192f,hslhdsa_params_shake_192f)

HSLHDSA_DEFINE_PARAMETER_SET(hslhdsa_shake_256s,hslhdsa_params_shake_256s)

HSLHDSA_DEFINE_PARAMETER_SET(hslhdsa_shake_256f,hslhdsa_params_shake_256f)
