/***************************************************************
 * Name:      hsrtpkdf.c
 * Purpose:   实现SRTP KDF接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hsrtpkdf.h"
#include "haes.h"
#include "hsecurezero.h"
#include "string.h"

#define HSRTPKDF_SALT_LENGTH 14u
#define HSRTPKDF_IV_LENGTH 16u
#define HSRTPKDF_SRTP_INDEX_LENGTH 6u
#define HSRTPKDF_SRTCP_INDEX_LENGTH 4u
#define HSRTPKDF_MAX_KDR 0x01000000u

static int hsrtpkdf_is_srtp(uint32_t label)
{
    switch(label)
    {
    case 0:
    case 1:
    case 2:
    case 6:
    case 7:
        return 1;
    default:
        return 0;
    }
}

static int hsrtpkdf_label_length(hsrtpkdf_cipher_t cipher,uint32_t label,size_t key_length,size_t *output_length)
{
    switch(label)
    {
    case 0:
    case 3:
    case 6:
        *output_length=key_length;
        return 0;
    case 1:
    case 4:
        *output_length=20;
        return 0;
    case 2:
    case 5:
    case 7:
        *output_length=HSRTPKDF_SALT_LENGTH;
        return 0;
    default:
        (void)cipher;
        return -1;
    }
}

int hsrtpkdf(hsrtpkdf_cipher_t cipher,uint32_t label,uint32_t kdr,const uint8_t *key,size_t key_length,const uint8_t *salt,size_t salt_length,const uint8_t *index,size_t index_length,uint8_t *output,size_t output_length)
{
    size_t expected_key_length=0;
    switch(cipher)
    {
    case HSRTPKDF_CIPHER_AES128_CTR:
        expected_key_length=16;
        break;
    case HSRTPKDF_CIPHER_AES192_CTR:
        expected_key_length=24;
        break;
    case HSRTPKDF_CIPHER_AES256_CTR:
        expected_key_length=32;
        break;
    default:
        return -1;
    }
    if((key==NULL)||(key_length!=expected_key_length))
    {
        return -1;
    }
    if((salt==NULL)||(salt_length<HSRTPKDF_MIN_SALT_LENGTH))
    {
        return -1;
    }
    if((index==NULL)&&(index_length!=0))
    {
        return -1;
    }
    if((output==NULL)||(output_length==0))
    {
        return -1;
    }
    size_t label_length=0;
    if(hsrtpkdf_label_length(cipher,label,key_length,&label_length)!=0)
    {
        return -1;
    }
    if(output_length!=label_length)
    {
        return -1;
    }

    uint32_t kdr_n=0;
    if(kdr!=0)
    {
        if((kdr>HSRTPKDF_MAX_KDR)||((kdr&(kdr-1))!=0))
        {
            return -1;
        }
        uint32_t value=kdr;
        while((value&1u)==0)
        {
            kdr_n++;
            value>>=1;
        }
    }

    size_t index_size=hsrtpkdf_is_srtp(label)?HSRTPKDF_SRTP_INDEX_LENGTH:HSRTPKDF_SRTCP_INDEX_LENGTH;
    if((kdr!=0)&&(index!=NULL)&&(index_length!=0)&&(index_length<index_size))
    {
        return -1;
    }

    uint8_t master_salt[HSRTPKDF_IV_LENGTH];
    uint8_t local_salt[HSRTPKDF_IV_LENGTH];
    memset(master_salt,0,sizeof(master_salt));
    memcpy(master_salt,salt,HSRTPKDF_SALT_LENGTH);

    if((kdr!=0)&&(index!=NULL)&&(index_length!=0))
    {
        uint64_t value=0;
        for(size_t i=0; i<index_size; i++)
        {
            value=(value<<8)|index[i];
        }
        value>>=kdr_n;
        for(size_t i=0; i<index_size; i++)
        {
            master_salt[HSRTPKDF_SALT_LENGTH-1-i]^=(uint8_t)(value>>(8*i));
        }
    }

    memset(local_salt,0,sizeof(local_salt));
    memcpy(local_salt,master_salt,HSRTPKDF_SALT_LENGTH);
    local_salt[(HSRTPKDF_SALT_LENGTH-1)-index_size]^=(uint8_t)label;

    uint8_t zeros[32];
    memset(zeros,0,sizeof(zeros));
    haes_key_t aes_key;
    int ret=haes_set_encrypt_key(key,(int)(key_length*8),&aes_key);
    if(ret==0)
    {
        ret=haes_ctr_crypt_ex(zeros,output,output_length,&aes_key,local_salt);
    }
    hsecure_zero(&aes_key,sizeof(aes_key));
    hsecure_zero(zeros,sizeof(zeros));
    hsecure_zero(master_salt,sizeof(master_salt));
    hsecure_zero(local_salt,sizeof(local_salt));
    if(ret!=0)
    {
        hsecure_zero(output,output_length);
        return -1;
    }
    return 0;
}
