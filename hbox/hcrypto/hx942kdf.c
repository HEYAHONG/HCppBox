/***************************************************************
 * Name:      hx942kdf.c
 * Purpose:   实现X942KDF接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hx942kdf.h"
#include "hkdf_common.h"

typedef struct
{
    const uint8_t *oid;
    size_t oid_length;
    size_t key_length;
    bool valid;
} hx942_algorithm_t;

typedef struct
{
    uint8_t tag;
    const uint8_t *data;
    size_t length;
    bool present;
} hx942_field_t;

static const uint8_t hx942_oid_aes128_wrap[]=
{
    0x06,0x09,0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x01,0x05
};
static const uint8_t hx942_oid_aes192_wrap[]=
{
    0x06,0x09,0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x01,0x19
};
static const uint8_t hx942_oid_aes256_wrap[]=
{
    0x06,0x09,0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x01,0x2d
};
static const uint8_t hx942_oid_des3_wrap[]=
{
    0x06,0x0b,0x2a,0x86,0x48,0x86,0xf7,0x0d,0x01,0x09,0x10,0x03,0x06
};

static hx942_algorithm_t hx942_algorithm_get(hx942kdf_key_algorithm_t key_algorithm)
{
    hx942_algorithm_t algorithm;
    memset(&algorithm,0,sizeof(algorithm));
    switch(key_algorithm)
    {
    case HX942KDF_KEY_ALGORITHM_AES128_WRAP:
        algorithm.oid=hx942_oid_aes128_wrap;
        algorithm.oid_length=sizeof(hx942_oid_aes128_wrap);
        algorithm.key_length=16;
        algorithm.valid=true;
        break;
    case HX942KDF_KEY_ALGORITHM_AES192_WRAP:
        algorithm.oid=hx942_oid_aes192_wrap;
        algorithm.oid_length=sizeof(hx942_oid_aes192_wrap);
        algorithm.key_length=24;
        algorithm.valid=true;
        break;
    case HX942KDF_KEY_ALGORITHM_AES256_WRAP:
        algorithm.oid=hx942_oid_aes256_wrap;
        algorithm.oid_length=sizeof(hx942_oid_aes256_wrap);
        algorithm.key_length=32;
        algorithm.valid=true;
        break;
    case HX942KDF_KEY_ALGORITHM_DES3_WRAP:
        algorithm.oid=hx942_oid_des3_wrap;
        algorithm.oid_length=sizeof(hx942_oid_des3_wrap);
        algorithm.key_length=24;
        algorithm.valid=true;
        break;
    default:
        break;
    }
    return algorithm;
}

static size_t hx942_der_length_size(size_t length)
{
    if(length<128)
    {
        return 1;
    }
    if(length<=0xFF)
    {
        return 2;
    }
    if(length<=0xFFFF)
    {
        return 3;
    }
    if(length<=0xFFFFFF)
    {
        return 4;
    }
    return 5;
}

static size_t hx942_der_put_length(uint8_t *output,size_t length)
{
    size_t length_size=hx942_der_length_size(length);
    if(length_size==1)
    {
        output[0]=(uint8_t)length;
        return 1;
    }
    size_t value_size=length_size-1;
    output[0]=(uint8_t)(0x80|value_size);
    for(size_t i=0; i<value_size; i++)
    {
        output[1+i]=(uint8_t)(length>>(8*(value_size-1-i)));
    }
    return length_size;
}

static size_t hx942_der_header(uint8_t *output,uint8_t tag,size_t content_length)
{
    output[0]=tag;
    return 1+hx942_der_put_length(output+1,content_length);
}

static size_t hx942_field_content_size(size_t data_length)
{
    return 1+hx942_der_length_size(data_length)+data_length;
}

static size_t hx942_field_size(size_t data_length)
{
    size_t content_size=hx942_field_content_size(data_length);
    return 1+hx942_der_length_size(content_size)+content_size;
}

static int hx942_update_field(hkdf_common_hash_context_t *ctx,hhkdf_hash_t hash,uint8_t tag,const uint8_t *data,size_t data_length)
{
    uint8_t header[6];
    size_t header_length=hx942_der_header(header,tag,hx942_field_content_size(data_length));
    int ret=hkdf_common_hash_update(ctx,hash,header,header_length);
    if(ret==0)
    {
        header[0]=0x04;
        header_length=1+hx942_der_put_length(header+1,data_length);
        ret=hkdf_common_hash_update(ctx,hash,header,header_length);
    }
    if(ret==0)
    {
        ret=hkdf_common_hash_update(ctx,hash,data,data_length);
    }
    return ret;
}

static int hx942kdf_core(hhkdf_hash_t hash,hx942kdf_key_algorithm_t key_algorithm,const uint8_t *secret,size_t secret_length,const hx942_field_t *fields,size_t field_count,const uint8_t *raw_other_info,size_t raw_other_info_length,uint8_t *output,size_t output_length)
{
    size_t hash_length=hkdf_common_hash_length(hash);
    if((hash_length==0)||(secret==NULL)||(secret_length==0))
    {
        return -1;
    }
    if((output==NULL)||(output_length==0)||(output_length>HX942KDF_MAX_OUTPUT_LENGTH))
    {
        return -1;
    }
    hx942_algorithm_t algorithm=hx942_algorithm_get(key_algorithm);
    if(!algorithm.valid)
    {
        return -1;
    }

    size_t other_info_length=raw_other_info_length;
    for(size_t i=0; (raw_other_info==NULL)&&(i<field_count); i++)
    {
        if(!fields[i].present)
        {
            continue;
        }
        if((fields[i].data==NULL)&&(fields[i].length!=0))
        {
            return -1;
        }
        if(fields[i].length>HX942KDF_MAX_OTHER_INFO_LENGTH-other_info_length)
        {
            return -1;
        }
        other_info_length+=hx942_field_size(fields[i].length);
    }
    if(other_info_length>HX942KDF_MAX_OTHER_INFO_LENGTH)
    {
        return -1;
    }

    size_t key_info_content_length=algorithm.oid_length+6;
    size_t key_info_length=1+hx942_der_length_size(key_info_content_length)+key_info_content_length;
    size_t outer_content_length=key_info_length+other_info_length;
    uint8_t outer_header[6];
    size_t outer_header_length=hx942_der_header(outer_header,0x30,outer_content_length);
    uint8_t key_info_header[6];
    size_t key_info_header_length=hx942_der_header(key_info_header,0x30,key_info_content_length);

    uint8_t counter_bytes[4];
    size_t done=0;
    uint32_t counter=1;
    while(done<output_length)
    {
        hkdf_common_store32(counter_bytes,counter);
        hkdf_common_hash_context_t ctx;
        int ret=hkdf_common_hash_starts(&ctx,hash);
        if(ret==0)
        {
            ret=hkdf_common_hash_update(&ctx,hash,secret,secret_length);
        }
        if(ret==0)
        {
            ret=hkdf_common_hash_update(&ctx,hash,outer_header,outer_header_length);
        }
        if(ret==0)
        {
            ret=hkdf_common_hash_update(&ctx,hash,key_info_header,key_info_header_length);
        }
        if(ret==0)
        {
            ret=hkdf_common_hash_update(&ctx,hash,algorithm.oid,algorithm.oid_length);
        }
        if(ret==0)
        {
            static const uint8_t counter_header[2]= {0x04,0x04};
            ret=hkdf_common_hash_update(&ctx,hash,counter_header,sizeof(counter_header));
        }
        if(ret==0)
        {
            ret=hkdf_common_hash_update(&ctx,hash,counter_bytes,sizeof(counter_bytes));
        }
        if((ret==0)&&(raw_other_info!=NULL))
        {
            ret=hkdf_common_hash_update(&ctx,hash,raw_other_info,raw_other_info_length);
        }
        for(size_t i=0; (ret==0)&&(raw_other_info==NULL)&&(i<field_count); i++)
        {
            if(fields[i].present)
            {
                ret=hx942_update_field(&ctx,hash,fields[i].tag,fields[i].data,fields[i].length);
            }
        }
        uint8_t block[HHKDF_MAX_HASH_LENGTH];
        if(ret==0)
        {
            ret=hkdf_common_hash_finish(&ctx,hash,block);
        }
        else
        {
            hsecure_zero(&ctx,sizeof(ctx));
        }
        if(ret!=0)
        {
            hsecure_zero(block,sizeof(block));
            hsecure_zero(counter_bytes,sizeof(counter_bytes));
            hsecure_zero(output,output_length);
            return -1;
        }
        size_t copy_length=(output_length-done<hash_length)?(output_length-done):hash_length;
        memcpy(output+done,block,copy_length);
        hsecure_zero(block,sizeof(block));
        done+=copy_length;
        counter++;
    }
    hsecure_zero(counter_bytes,sizeof(counter_bytes));
    return 0;
}

int hx942kdf(hhkdf_hash_t hash,hx942kdf_key_algorithm_t key_algorithm,const uint8_t *secret,size_t secret_length,const uint8_t *partyu_info,size_t partyu_info_length,const uint8_t *partyv_info,size_t partyv_info_length,const uint8_t *supp_pub_info,size_t supp_pub_info_length,const uint8_t *supp_priv_info,size_t supp_priv_info_length,bool include_key_length,uint8_t *output,size_t output_length)
{
    if(include_key_length&&(supp_pub_info!=NULL)&&(supp_pub_info_length!=0))
    {
        return -1;
    }
    if((partyu_info==NULL)&&(partyu_info_length!=0))
    {
        return -1;
    }
    if((partyv_info==NULL)&&(partyv_info_length!=0))
    {
        return -1;
    }
    if((supp_pub_info==NULL)&&(supp_pub_info_length!=0))
    {
        return -1;
    }
    if((supp_priv_info==NULL)&&(supp_priv_info_length!=0))
    {
        return -1;
    }

    hx942_algorithm_t algorithm=hx942_algorithm_get(key_algorithm);
    if(!algorithm.valid)
    {
        return -1;
    }

    uint8_t key_length_bits[4];
    hkdf_common_store32(key_length_bits,(uint32_t)(algorithm.key_length*8));

    hx942_field_t fields[4];
    memset(fields,0,sizeof(fields));
    fields[0].tag=0xa0;
    fields[0].data=partyu_info;
    fields[0].length=partyu_info_length;
    fields[0].present=(partyu_info!=NULL)&&(partyu_info_length!=0);
    fields[1].tag=0xa1;
    fields[1].data=partyv_info;
    fields[1].length=partyv_info_length;
    fields[1].present=(partyv_info!=NULL)&&(partyv_info_length!=0);
    fields[2].tag=0xa2;
    if(include_key_length)
    {
        fields[2].data=key_length_bits;
        fields[2].length=sizeof(key_length_bits);
        fields[2].present=true;
    }
    else
    {
        fields[2].data=supp_pub_info;
        fields[2].length=supp_pub_info_length;
        fields[2].present=(supp_pub_info!=NULL)&&(supp_pub_info_length!=0);
    }
    fields[3].tag=0xa3;
    fields[3].data=supp_priv_info;
    fields[3].length=supp_priv_info_length;
    fields[3].present=(supp_priv_info!=NULL)&&(supp_priv_info_length!=0);

    int ret=hx942kdf_core(hash,key_algorithm,secret,secret_length,fields,sizeof(fields)/sizeof(fields[0]),NULL,0,output,output_length);
    hsecure_zero(key_length_bits,sizeof(key_length_bits));
    hsecure_zero(fields,sizeof(fields));
    return ret;
}

int hx942kdf_otherinfo(hhkdf_hash_t hash,hx942kdf_key_algorithm_t key_algorithm,const uint8_t *secret,size_t secret_length,const uint8_t *other_info,size_t other_info_length,uint8_t *output,size_t output_length)
{
    if((other_info==NULL)&&(other_info_length!=0))
    {
        return -1;
    }
    if(other_info_length>HX942KDF_MAX_OTHER_INFO_LENGTH)
    {
        return -1;
    }
    return hx942kdf_core(hash,key_algorithm,secret,secret_length,NULL,0,other_info,other_info_length,output,output_length);
}
