/***************************************************************
 * Name:      hhmacdrbg_kdf.c
 * Purpose:   实现HMAC-DRBG KDF接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hhmacdrbg_kdf.h"
#include "hkdf_common.h"

typedef struct
{
    hhkdf_hash_t hash;
    size_t length;
    uint8_t k[HHKDF_MAX_HASH_LENGTH];
    uint8_t v[HHKDF_MAX_HASH_LENGTH];
} hhmacdrbg_kdf_state_t;

static int hhmacdrbg_kdf_update_step(hhmacdrbg_kdf_state_t *state,uint8_t inbyte,const uint8_t *in1,size_t in1_length,const uint8_t *in2,size_t in2_length,const uint8_t *in3,size_t in3_length)
{
    uint8_t new_k[HHKDF_MAX_HASH_LENGTH];
    uint8_t new_v[HHKDF_MAX_HASH_LENGTH];
    int ret=-1;

    hkdf_common_hmac_context_t ctx;
    ret=hkdf_common_hmac_starts(&ctx,state->hash,state->k,state->length);
    if(ret==0)
    {
        ret=hkdf_common_hmac_update(&ctx,state->hash,state->v,state->length);
    }
    if(ret==0)
    {
        ret=hkdf_common_hmac_update(&ctx,state->hash,&inbyte,1);
    }
    if(ret==0)
    {
        ret=hkdf_common_hmac_update(&ctx,state->hash,in1,in1_length);
    }
    if(ret==0)
    {
        ret=hkdf_common_hmac_update(&ctx,state->hash,in2,in2_length);
    }
    if(ret==0)
    {
        ret=hkdf_common_hmac_update(&ctx,state->hash,in3,in3_length);
    }
    if(ret==0)
    {
        ret=hkdf_common_hmac_finish(&ctx,state->hash,new_k);
    }
    else
    {
        hsecure_zero(&ctx,sizeof(ctx));
    }

    if(ret==0)
    {
        ret=hkdf_common_hmac_starts(&ctx,state->hash,new_k,state->length);
    }
    if(ret==0)
    {
        ret=hkdf_common_hmac_update(&ctx,state->hash,state->v,state->length);
    }
    if(ret==0)
    {
        ret=hkdf_common_hmac_finish(&ctx,state->hash,new_v);
    }
    else
    {
        hsecure_zero(&ctx,sizeof(ctx));
    }

    if(ret==0)
    {
        memcpy(state->k,new_k,state->length);
        memcpy(state->v,new_v,state->length);
    }
    hsecure_zero(new_k,sizeof(new_k));
    hsecure_zero(new_v,sizeof(new_v));
    return ret;
}

static int hhmacdrbg_kdf_update(hhmacdrbg_kdf_state_t *state,const uint8_t *in1,size_t in1_length,const uint8_t *in2,size_t in2_length,const uint8_t *in3,size_t in3_length)
{
    int ret=hhmacdrbg_kdf_update_step(state,0x00,in1,in1_length,in2,in2_length,in3,in3_length);
    if(ret!=0)
    {
        return -1;
    }
    if((in1_length==0)&&(in2_length==0)&&(in3_length==0))
    {
        return 0;
    }
    return hhmacdrbg_kdf_update_step(state,0x01,in1,in1_length,in2,in2_length,in3,in3_length);
}

static int hhmacdrbg_kdf_next(hhmacdrbg_kdf_state_t *state)
{
    uint8_t block[HHKDF_MAX_HASH_LENGTH];
    hkdf_common_hmac_context_t ctx;
    int ret=hkdf_common_hmac_starts(&ctx,state->hash,state->k,state->length);
    if(ret==0)
    {
        ret=hkdf_common_hmac_update(&ctx,state->hash,state->v,state->length);
    }
    if(ret==0)
    {
        ret=hkdf_common_hmac_finish(&ctx,state->hash,block);
    }
    else
    {
        hsecure_zero(&ctx,sizeof(ctx));
    }
    if(ret==0)
    {
        memcpy(state->v,block,state->length);
    }
    hsecure_zero(block,sizeof(block));
    return ret;
}

int hhmacdrbg_kdf(hhkdf_hash_t hash,const uint8_t *entropy,size_t entropy_length,const uint8_t *nonce,size_t nonce_length,const uint8_t *personalization,size_t personalization_length,uint8_t *output,size_t output_length)
{
    size_t hash_length=hkdf_common_hash_length(hash);
    if(hash_length==0)
    {
        return -1;
    }
    if((entropy==NULL)||(entropy_length==0)||(nonce==NULL)||(nonce_length==0))
    {
        return -1;
    }
    if((personalization==NULL)&&(personalization_length!=0))
    {
        return -1;
    }
    if((output==NULL)||(output_length==0)||(output_length>HHMACDRBG_KDF_MAX_OUTPUT_LENGTH))
    {
        return -1;
    }

    hhmacdrbg_kdf_state_t state;
    memset(&state,0,sizeof(state));
    state.hash=hash;
    state.length=hash_length;
    memset(state.k,0x00,hash_length);
    memset(state.v,0x01,hash_length);

    int ret=hhmacdrbg_kdf_update(&state,entropy,entropy_length,nonce,nonce_length,personalization,personalization_length);
    if(ret==0)
    {
        size_t done=0;
        while(done<output_length)
        {
            ret=hhmacdrbg_kdf_next(&state);
            if(ret!=0)
            {
                break;
            }
            size_t copy_length=(output_length-done<hash_length)?(output_length-done):hash_length;
            memcpy(output+done,state.v,copy_length);
            done+=copy_length;
        }
    }
    if(ret==0)
    {
        ret=hhmacdrbg_kdf_update(&state,NULL,0,NULL,0,NULL,0);
    }
    hsecure_zero(&state,sizeof(state));
    if(ret!=0)
    {
        hsecure_zero(output,output_length);
        return -1;
    }
    return 0;
}
