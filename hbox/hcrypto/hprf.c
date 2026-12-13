/***************************************************************
 * Name:      hprf.c
 * Purpose:   实现TLS PRF接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-13
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hprf.h"
#include "hhmac.h"
#include "hkdf.h"
#include "hsecurezero.h"
#include <string.h>

typedef enum
{
    HPRF_HMAC_MD5       =   1,
    HPRF_HMAC_SHA1      =   2,
    HPRF_HMAC_SHA256    =   3,
    HPRF_HMAC_SHA384    =   4
} hprf_hmac_hash_t;

typedef struct
{
    const uint8_t *data;
    size_t length;
} hprf_segment_t;

typedef union
{
    hhmac_md5_context_t             md5;
    hhmac_sha1_context_t            sha1;
    hhmac_sha2_sha256_context_t     sha256;
    hhmac_sha2_sha384_context_t     sha384;
} hprf_hmac_context_t;

static size_t hprf_hmac_length(hprf_hmac_hash_t hash)
{
    switch(hash)
    {
    case HPRF_HMAC_MD5:
        return 16;
    case HPRF_HMAC_SHA1:
        return 20;
    case HPRF_HMAC_SHA256:
        return 32;
    case HPRF_HMAC_SHA384:
        return 48;
    default:
        break;
    }
    return 0;
}

static int hprf_hmac(hprf_hmac_hash_t hash,const uint8_t *key,size_t key_length,const hprf_segment_t *segments,size_t segment_count,uint8_t *output)
{
    hprf_hmac_context_t ctx;
    size_t output_length=hprf_hmac_length(hash);
    int ret=-1;
    if((output==NULL) || (output_length==0))
    {
        return -1;
    }
    switch(hash)
    {
    case HPRF_HMAC_MD5:
        ret=hhmac_md5_starts(&ctx.md5,key,key_length);
        break;
    case HPRF_HMAC_SHA1:
        ret=hhmac_sha1_starts(&ctx.sha1,key,key_length);
        break;
    case HPRF_HMAC_SHA256:
        ret=hhmac_sha2_sha256_starts(&ctx.sha256,key,key_length);
        break;
    case HPRF_HMAC_SHA384:
        ret=hhmac_sha2_sha384_starts(&ctx.sha384,key,key_length);
        break;
    default:
        return -1;
    }
    if(ret!=0)
    {
        hsecure_zero(&ctx,sizeof(ctx));
        return -1;
    }
    for(size_t i=0; i<segment_count; i++)
    {
        if(segments[i].length==0)
        {
            continue;
        }
        switch(hash)
        {
        case HPRF_HMAC_MD5:
            ret=hhmac_md5_update(&ctx.md5,segments[i].data,segments[i].length);
            break;
        case HPRF_HMAC_SHA1:
            ret=hhmac_sha1_update(&ctx.sha1,segments[i].data,segments[i].length);
            break;
        case HPRF_HMAC_SHA256:
            ret=hhmac_sha2_sha256_update(&ctx.sha256,segments[i].data,segments[i].length);
            break;
        case HPRF_HMAC_SHA384:
            ret=hhmac_sha2_sha384_update(&ctx.sha384,segments[i].data,segments[i].length);
            break;
        default:
            ret=-1;
            break;
        }
        if(ret!=0)
        {
            hsecure_zero(&ctx,sizeof(ctx));
            return -1;
        }
    }
    switch(hash)
    {
    case HPRF_HMAC_MD5:
        ret=hhmac_md5_finish(&ctx.md5);
        if(ret==0)
        {
            memcpy(output,ctx.md5.hash_result,output_length);
        }
        break;
    case HPRF_HMAC_SHA1:
        ret=hhmac_sha1_finish(&ctx.sha1);
        if(ret==0)
        {
            memcpy(output,ctx.sha1.hash_result,output_length);
        }
        break;
    case HPRF_HMAC_SHA256:
        ret=hhmac_sha2_sha256_finish(&ctx.sha256);
        if(ret==0)
        {
            memcpy(output,ctx.sha256.hash_result,output_length);
        }
        break;
    case HPRF_HMAC_SHA384:
        ret=hhmac_sha2_sha384_finish(&ctx.sha384);
        if(ret==0)
        {
            memcpy(output,ctx.sha384.hash_result,output_length);
        }
        break;
    default:
        ret=-1;
        break;
    }
    hsecure_zero(&ctx,sizeof(ctx));
    return ret;
}

static int hprf_check_parameters(const uint8_t *secret,size_t secret_length,const char *label,const uint8_t *seed1,size_t seed1_length,const uint8_t *seed2,size_t seed2_length,const uint8_t *output,size_t output_length)
{
    if((secret==NULL) || (secret_length==0) || (label==NULL))
    {
        return -1;
    }
    if((seed1==NULL) && (seed1_length>0))
    {
        return -1;
    }
    if((seed2==NULL) && (seed2_length>0))
    {
        return -1;
    }
    if((output==NULL) && (output_length>0))
    {
        return -1;
    }
    if(output_length>HPRF_MAX_OUTPUT_LENGTH)
    {
        return -1;
    }
    return 0;
}

/*
 * TLS1.2 P_hash: A(1)=HMAC(secret,seed),输出HMAC(secret,A(i)||seed)。
 */
static int hprf_p_hash(hprf_hmac_hash_t hash,const uint8_t *secret,size_t secret_length,const hprf_segment_t *seed,size_t seed_count,uint8_t *output,size_t output_length,bool xor_mode)
{
    uint8_t a[48];
    uint8_t block[48];
    uint8_t next[48];
    size_t hash_length=hprf_hmac_length(hash);
    int ret=-1;

    if((hash_length==0) || (seed_count+1>4))
    {
        return -1;
    }
    if(hprf_hmac(hash,secret,secret_length,seed,seed_count,a)!=0)
    {
        goto done;
    }
    size_t offset=0;
    while(offset<output_length)
    {
        hprf_segment_t input[4];
        input[0].data=a;
        input[0].length=hash_length;
        for(size_t i=0; i<seed_count; i++)
        {
            input[i+1]=seed[i];
        }
        if(hprf_hmac(hash,secret,secret_length,input,seed_count+1,block)!=0)
        {
            goto done;
        }
        size_t copy_length=output_length-offset;
        if(copy_length>hash_length)
        {
            copy_length=hash_length;
        }
        if(xor_mode)
        {
            for(size_t i=0; i<copy_length; i++)
            {
                output[offset+i]^=block[i];
            }
        }
        else
        {
            memcpy(&output[offset],block,copy_length);
        }
        offset+=copy_length;
        if(offset<output_length)
        {
            hprf_segment_t a_input;
            a_input.data=a;
            a_input.length=hash_length;
            if(hprf_hmac(hash,secret,secret_length,&a_input,1,next)!=0)
            {
                goto done;
            }
            memcpy(a,next,hash_length);
        }
    }
    ret=0;
done:
    hsecure_zero(a,sizeof(a));
    hsecure_zero(block,sizeof(block));
    hsecure_zero(next,sizeof(next));
    return ret;
}

int hprf_tls1_prf(const uint8_t *secret,size_t secret_length,const char *label,const uint8_t *seed1,size_t seed1_length,const uint8_t *seed2,size_t seed2_length,uint8_t *output,size_t output_length)
{
    if(hprf_check_parameters(secret,secret_length,label,seed1,seed1_length,seed2,seed2_length,output,output_length)!=0)
    {
        return -1;
    }
    size_t half=(secret_length+1)/2;
    const uint8_t *s1=secret;
    const uint8_t *s2=&secret[secret_length-half];
    hprf_segment_t seed[3];
    seed[0].data=(const uint8_t *)label;
    seed[0].length=strlen(label);
    seed[1].data=seed1;
    seed[1].length=seed1_length;
    seed[2].data=seed2;
    seed[2].length=seed2_length;

    if(hprf_p_hash(HPRF_HMAC_MD5,s1,half,seed,3,output,output_length,false)!=0)
    {
        return -1;
    }
    if(hprf_p_hash(HPRF_HMAC_SHA1,s2,half,seed,3,output,output_length,true)!=0)
    {
        if(output_length>0)
        {
            hsecure_zero(output,output_length);
        }
        return -1;
    }
    return 0;
}

int hprf_tls12_prf(hprf_hash_t hash,const uint8_t *secret,size_t secret_length,const char *label,const uint8_t *seed1,size_t seed1_length,const uint8_t *seed2,size_t seed2_length,uint8_t *output,size_t output_length)
{
    if(hprf_check_parameters(secret,secret_length,label,seed1,seed1_length,seed2,seed2_length,output,output_length)!=0)
    {
        return -1;
    }
    hprf_hmac_hash_t hmac_hash=HPRF_HMAC_SHA256;
    switch(hash)
    {
    case HPRF_HASH_SHA256:
        hmac_hash=HPRF_HMAC_SHA256;
        break;
    case HPRF_HASH_SHA384:
        hmac_hash=HPRF_HMAC_SHA384;
        break;
    default:
        return -1;
    }
    hprf_segment_t seed[3];
    seed[0].data=(const uint8_t *)label;
    seed[0].length=strlen(label);
    seed[1].data=seed1;
    seed[1].length=seed1_length;
    seed[2].data=seed2;
    seed[2].length=seed2_length;
    return hprf_p_hash(hmac_hash,secret,secret_length,seed,3,output,output_length,false);
}

size_t hprf_tls13_hash_length(hprf_hash_t hash)
{
    switch(hash)
    {
    case HPRF_HASH_SHA256:
        return 32;
    case HPRF_HASH_SHA384:
        return 48;
    default:
        break;
    }
    return 0;
}

static int hprf_tls13_hkdf_hash(hprf_hash_t hash,hhkdf_hash_t *hkdf_hash)
{
    switch(hash)
    {
    case HPRF_HASH_SHA256:
        *hkdf_hash=HHKDF_HASH_SHA256;
        return 0;
    case HPRF_HASH_SHA384:
        *hkdf_hash=HHKDF_HASH_SHA384;
        return 0;
    default:
        break;
    }
    return -1;
}

int hprf_tls13_extract(hprf_hash_t hash,const uint8_t *salt,size_t salt_length,const uint8_t *ikm,size_t ikm_length,uint8_t *prk,size_t prk_length)
{
    hhkdf_hash_t hkdf_hash=HHKDF_HASH_SHA256;
    size_t hash_length=hprf_tls13_hash_length(hash);
    if((hash_length==0) || (hprf_tls13_hkdf_hash(hash,&hkdf_hash)!=0))
    {
        return -1;
    }
    if((prk==NULL) || (prk_length!=hash_length))
    {
        return -1;
    }
    return hhkdf_extract(hkdf_hash,salt,salt_length,ikm,ikm_length,prk,prk_length);
}

int hprf_tls13_expand_label_ex(hprf_hash_t hash,const uint8_t *secret,size_t secret_length,const uint8_t *label,size_t label_length,const uint8_t *context,size_t context_length,uint8_t *output,size_t output_length)
{
    static const char prefix[]="tls13 ";
    const size_t prefix_length=sizeof(prefix)-1;
    hhkdf_hash_t hkdf_hash=HHKDF_HASH_SHA256;
    size_t hash_length=hprf_tls13_hash_length(hash);
    if((hash_length==0) || (hprf_tls13_hkdf_hash(hash,&hkdf_hash)!=0))
    {
        return -1;
    }
    if((secret==NULL) || (secret_length!=hash_length))
    {
        return -1;
    }
    if((label==NULL) || (label_length==0) || (label_length>HPRF_TLS13_MAX_LABEL_LENGTH))
    {
        return -1;
    }
    if((context==NULL) && (context_length>0))
    {
        return -1;
    }
    if(context_length>HPRF_TLS13_MAX_CONTEXT_LENGTH)
    {
        return -1;
    }
    if((output==NULL) && (output_length>0))
    {
        return -1;
    }
    if((output_length>HPRF_MAX_OUTPUT_LENGTH) || (output_length>(255u*hash_length)))
    {
        return -1;
    }

    /*
     * HkdfLabel:
     * uint16 length;
     * opaque label<7..255> = "tls13 " + Label;
     * opaque context<0..255>;
     */
    uint8_t info[2+1+sizeof(prefix)-1+HPRF_TLS13_MAX_LABEL_LENGTH+1+HPRF_TLS13_MAX_CONTEXT_LENGTH];
    size_t offset=0;
    info[offset++]=(uint8_t)(output_length>>8);
    info[offset++]=(uint8_t)output_length;
    info[offset++]=(uint8_t)(prefix_length+label_length);
    memcpy(&info[offset],prefix,prefix_length);
    offset+=prefix_length;
    memcpy(&info[offset],label,label_length);
    offset+=label_length;
    info[offset++]=(uint8_t)context_length;
    if(context_length>0)
    {
        memcpy(&info[offset],context,context_length);
        offset+=context_length;
    }

    int ret=hhkdf_expand(hkdf_hash,secret,secret_length,info,offset,output,output_length);
    hsecure_zero(info,sizeof(info));
    return ret;
}

int hprf_tls13_expand_label(hprf_hash_t hash,const uint8_t *secret,size_t secret_length,const char *label,const uint8_t *context,size_t context_length,uint8_t *output,size_t output_length)
{
    if(label==NULL)
    {
        return -1;
    }
    size_t label_length=strlen(label);
    if(label_length==0)
    {
        return -1;
    }
    return hprf_tls13_expand_label_ex(hash,secret,secret_length,(const uint8_t *)label,label_length,context,context_length,output,output_length);
}
