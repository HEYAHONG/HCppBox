/***************************************************************
 * Name:      hikev2kdf.c
 * Purpose:   实现IKEv2 KDF接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hikev2kdf.h"
#include "hkdf_common.h"
#include "stdbool.h"

#ifndef HIKEV2KDF_MIN_SECRET_LENGTH
#define HIKEV2KDF_MIN_SECRET_LENGTH 28u
#endif

#ifndef HIKEV2KDF_MAX_SECRET_LENGTH
#define HIKEV2KDF_MAX_SECRET_LENGTH 1024u
#endif

/*
 * 按RFC 7296第2.14节,共享秘密按DH群模长左侧补零。
 */
static int hikev2kdf_pad_secret(const uint8_t *secret,size_t secret_length,uint8_t *buffer,size_t buffer_size,size_t *output_length)
{
    static const size_t group_lengths[]=
    {
        32,48,66,128,256,384,512,768,1024
    };
    if((secret==NULL)||(secret_length==0))
    {
        return -1;
    }
    if((secret_length<HIKEV2KDF_MIN_SECRET_LENGTH)||(secret_length>HIKEV2KDF_MAX_SECRET_LENGTH))
    {
        return -1;
    }
    size_t target_length=0;
    for(size_t i=0; i<sizeof(group_lengths)/sizeof(group_lengths[0]); i++)
    {
        if(secret_length<=group_lengths[i])
        {
            target_length=group_lengths[i];
            break;
        }
    }
    if((target_length==0)||(target_length>buffer_size))
    {
        return -1;
    }
    memset(buffer,0,target_length);
    memcpy(buffer+target_length-secret_length,secret,secret_length);
    *output_length=target_length;
    return 0;
}

int hikev2kdf(hhkdf_hash_t hash,hikev2kdf_mode_t mode,const uint8_t *ni,size_t ni_length,const uint8_t *nr,size_t nr_length,const uint8_t *secret,size_t secret_length,const uint8_t *key,size_t key_length,const uint8_t *spii,size_t spii_length,const uint8_t *spir,size_t spir_length,uint8_t *output,size_t output_length)
{
    size_t hash_length=hkdf_common_hash_length(hash);
    if(hash_length==0)
    {
        return -1;
    }
    if((ni==NULL)||(ni_length==0)||(nr==NULL)||(nr_length==0))
    {
        return -1;
    }
    if((ni_length>HIKEV2KDF_MAX_NONCE_LENGTH)||(nr_length>HIKEV2KDF_MAX_NONCE_LENGTH)||((ni_length+nr_length)>HIKEV2KDF_MAX_NONCE_LENGTH))
    {
        return -1;
    }
    if((mode!=HIKEV2KDF_MODE_GEN)&&(mode!=HIKEV2KDF_MODE_DKM)&&(mode!=HIKEV2KDF_MODE_REKEY))
    {
        return -1;
    }
    if((secret==NULL)&&(secret_length!=0))
    {
        return -1;
    }
    if((key==NULL)&&(key_length!=0))
    {
        return -1;
    }
    if((spii==NULL)&&(spii_length!=0))
    {
        return -1;
    }
    if((spir==NULL)&&(spir_length!=0))
    {
        return -1;
    }
    if((output==NULL)||(output_length==0))
    {
        return -1;
    }

    uint8_t secret_buffer[HIKEV2KDF_MAX_SECRET_LENGTH];
    size_t padded_secret_length=0;
    int result=-1;

    if(mode==HIKEV2KDF_MODE_GEN)
    {
        if(output_length!=hash_length)
        {
            return -1;
        }
        if(hikev2kdf_pad_secret(secret,secret_length,secret_buffer,sizeof(secret_buffer),&padded_secret_length)!=0)
        {
            return -1;
        }

        uint8_t nonce[HIKEV2KDF_MAX_NONCE_LENGTH];
        memcpy(nonce,ni,ni_length);
        memcpy(nonce+ni_length,nr,nr_length);
        hkdf_common_hmac_context_t ctx;
        int ret=hkdf_common_hmac_starts(&ctx,hash,nonce,ni_length+nr_length);
        if(ret==0)
        {
            ret=hkdf_common_hmac_update(&ctx,hash,secret_buffer,padded_secret_length);
        }
        if(ret==0)
        {
            ret=hkdf_common_hmac_finish(&ctx,hash,output);
        }
        else
        {
            hsecure_zero(&ctx,sizeof(ctx));
        }
        hsecure_zero(nonce,sizeof(nonce));
        if(ret!=0)
        {
            hsecure_zero(output,output_length);
            result=-1;
        }
        else
        {
            result=0;
        }
        hsecure_zero(secret_buffer,sizeof(secret_buffer));
        return result;
    }

    if(mode==HIKEV2KDF_MODE_REKEY)
    {
        if(output_length!=hash_length)
        {
            return -1;
        }
        if((secret==NULL)||(secret_length==0)||(key==NULL)||(key_length!=hash_length))
        {
            return -1;
        }
        if(hikev2kdf_pad_secret(secret,secret_length,secret_buffer,sizeof(secret_buffer),&padded_secret_length)!=0)
        {
            return -1;
        }
        hkdf_common_hmac_context_t ctx;
        int ret=hkdf_common_hmac_starts(&ctx,hash,key,key_length);
        if(ret==0)
        {
            ret=hkdf_common_hmac_update(&ctx,hash,secret_buffer,padded_secret_length);
        }
        if(ret==0)
        {
            ret=hkdf_common_hmac_update(&ctx,hash,ni,ni_length);
        }
        if(ret==0)
        {
            ret=hkdf_common_hmac_update(&ctx,hash,nr,nr_length);
        }
        if(ret==0)
        {
            ret=hkdf_common_hmac_finish(&ctx,hash,output);
        }
        else
        {
            hsecure_zero(&ctx,sizeof(ctx));
        }
        hsecure_zero(secret_buffer,sizeof(secret_buffer));
        if(ret!=0)
        {
            hsecure_zero(output,output_length);
            return -1;
        }
        return 0;
    }

    /*
     * DKM模式
     */
    if((output_length<hash_length)||(output_length>HIKEV2KDF_MAX_DKM_LENGTH))
    {
        return -1;
    }
    uint64_t blocks=((uint64_t)output_length+(uint64_t)hash_length-1)/(uint64_t)hash_length;
    if(blocks>255)
    {
        return -1;
    }
    if((key==NULL)||(key_length==0))
    {
        return -1;
    }

    bool has_spii=(spii!=NULL)&&(spii_length!=0);
    bool has_spir=(spir!=NULL)&&(spir_length!=0);
    const uint8_t *shared_secret=NULL;
    size_t shared_secret_length=0;

    if(has_spii||has_spir)
    {
        if(!has_spii||!has_spir)
        {
            return -1;
        }
        if((secret!=NULL)||(secret_length!=0))
        {
            return -1;
        }
        if(key_length!=hash_length)
        {
            return -1;
        }
    }
    else
    {
        if(secret!=NULL)
        {
            if(hikev2kdf_pad_secret(secret,secret_length,secret_buffer,sizeof(secret_buffer),&padded_secret_length)!=0)
            {
                return -1;
            }
            shared_secret=secret_buffer;
            shared_secret_length=padded_secret_length;
        }
    }

    {
        uint8_t block[HHKDF_MAX_HASH_LENGTH];
        uint8_t previous[HHKDF_MAX_HASH_LENGTH];
        size_t previous_length=0;
        size_t done=0;
        uint8_t counter=1;
        memset(previous,0,sizeof(previous));
        while(done<output_length)
        {
            hkdf_common_hmac_context_t ctx;
            int ret=hkdf_common_hmac_starts(&ctx,hash,key,key_length);
            if((ret==0)&&(previous_length!=0))
            {
                ret=hkdf_common_hmac_update(&ctx,hash,previous,previous_length);
            }
            if((ret==0)&&(shared_secret!=NULL))
            {
                ret=hkdf_common_hmac_update(&ctx,hash,shared_secret,shared_secret_length);
            }
            if(ret==0)
            {
                ret=hkdf_common_hmac_update(&ctx,hash,ni,ni_length);
            }
            if(ret==0)
            {
                ret=hkdf_common_hmac_update(&ctx,hash,nr,nr_length);
            }
            if((ret==0)&&has_spii)
            {
                ret=hkdf_common_hmac_update(&ctx,hash,spii,spii_length);
                if(ret==0)
                {
                    ret=hkdf_common_hmac_update(&ctx,hash,spir,spir_length);
                }
            }
            if(ret==0)
            {
                ret=hkdf_common_hmac_update(&ctx,hash,&counter,1);
            }
            if(ret==0)
            {
                ret=hkdf_common_hmac_finish(&ctx,hash,block);
            }
            else
            {
                hsecure_zero(&ctx,sizeof(ctx));
            }
            if(ret!=0)
            {
                hsecure_zero(block,sizeof(block));
                hsecure_zero(previous,sizeof(previous));
                hsecure_zero(secret_buffer,sizeof(secret_buffer));
                hsecure_zero(output,output_length);
                return -1;
            }
            size_t copy_length=(output_length-done<hash_length)?(output_length-done):hash_length;
            memcpy(output+done,block,copy_length);
            memcpy(previous,block,hash_length);
            previous_length=hash_length;
            done+=copy_length;
            counter++;
        }
        hsecure_zero(block,sizeof(block));
        hsecure_zero(previous,sizeof(previous));
    }
    hsecure_zero(secret_buffer,sizeof(secret_buffer));
    return 0;
}
