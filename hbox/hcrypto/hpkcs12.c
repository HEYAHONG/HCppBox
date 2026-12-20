/***************************************************************
 * Name:      hpkcs12.c
 * Purpose:   实现hpkcs12接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-05
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hpkcs12.h"
#include "hasn1/hasn1_ber.h"
#include "hhmac.h"
#include "hpbkdf2.h"
#include "haes.h"
#include "hdes.h"
#include "hrc2.h"
#include "hconstanttime.h"
#include "../hdefaults.h"

typedef struct
{
    const uint8_t *data;
    size_t length;
    size_t offset;
}   hp_reader_t;

static bool hp_next(hp_reader_t *r,hasn1_ber_type_t *type,const uint8_t **value,size_t *value_length,const uint8_t **raw,size_t *raw_length)
{
    if((r==NULL) || (r->offset>=r->length))
    {
        return false;
    }
    const uint8_t *tlv=r->data+r->offset;
    size_t type_length=hasn1_ber_type_get(type,tlv,r->length-r->offset);
    if(type_length==0)
    {
        return false;
    }
    size_t remaining=r->length-r->offset;
    if(type_length>=remaining)
    {
        return false;
    }
    if((tlv[type_length]&0x80)!=0)
    {
        size_t count=(size_t)(tlv[type_length]&0x7f);
        if((count==0) || (count>sizeof(size_t)) || ((type_length+1+count)>remaining))
        {
            return false;
        }
        if((tlv[type_length+1]==0) || ((count==1) && (tlv[type_length+1]<0x80)))
        {
            return false;
        }
    }
    hasn1_ber_length_t length;
    size_t length_length=hasn1_ber_length_get(&length,tlv,r->length-r->offset);
    if(length_length==0)
    {
        return false;
    }
    size_t header=type_length+length_length;
    if((header>remaining) || (length.length>(uint64_t)(remaining-header)))
    {
        return false;
    }
    if(value!=NULL) *value=r->data+r->offset+header;
    if(value_length!=NULL) *value_length=(size_t)length.length;
    if(raw!=NULL) *raw=r->data+r->offset;
    if(raw_length!=NULL) *raw_length=header+(size_t)length.length;
    r->offset+=header+(size_t)length.length;
    return true;
}

static bool hp_is_universal(const hasn1_ber_type_t *type,uint8_t tag,bool constructed)
{
    return (hasn1_ber_type_class_get(type)==HASN1_BER_TYPE_CLASS_UNIVERSAL)
           && (hasn1_ber_type_tag_get(type)==tag)
           && ((hasn1_ber_type_p_c_get(type)==HASN1_BER_TYPE_CONSTRUCTED)==constructed);
}

static bool hp_is_context(const hasn1_ber_type_t *type,uint64_t tag,bool constructed)
{
    return (hasn1_ber_type_class_get(type)==HASN1_BER_TYPE_CLASS_CONTEXT_SPECIFIC)
           && (hasn1_ber_type_tag_get(type)==tag)
           && ((hasn1_ber_type_p_c_get(type)==HASN1_BER_TYPE_CONSTRUCTED)==constructed);
}

static bool hp_read_sequence(hp_reader_t *r,hp_reader_t *child)
{
    hasn1_ber_type_t type;
    const uint8_t *value=NULL;
    size_t value_length=0;
    if(!hp_next(r,&type,&value,&value_length,NULL,NULL) || !hp_is_universal(&type,HASN1_BER_TYPE_TAG_SEQUENCE,true))
    {
        return false;
    }
    child->data=value;
    child->length=value_length;
    child->offset=0;
    return true;
}

static bool hp_read_explicit(hp_reader_t *r,uint64_t tag,hp_reader_t *child)
{
    hasn1_ber_type_t type;
    const uint8_t *value=NULL;
    size_t value_length=0;
    if(!hp_next(r,&type,&value,&value_length,NULL,NULL) || !hp_is_context(&type,tag,true))
    {
        return false;
    }
    child->data=value;
    child->length=value_length;
    child->offset=0;
    return true;
}

static bool hp_read_octets(hp_reader_t *r,const uint8_t **value,size_t *value_length)
{
    hasn1_ber_type_t type;
    if(!hp_next(r,&type,value,value_length,NULL,NULL) || !hp_is_universal(&type,HASN1_BER_TYPE_TAG_OCTETSTRING,false))
    {
        return false;
    }
    return true;
}

static bool hp_read_integer(hp_reader_t *r,uint32_t *value)
{
    hasn1_ber_type_t type;
    const uint8_t *data=NULL;
    size_t length=0;
    if((r==NULL) || (value==NULL) || !hp_next(r,&type,&data,&length,NULL,NULL) || !hp_is_universal(&type,HASN1_BER_TYPE_TAG_INTEGER,false))
    {
        return false;
    }
    if((length==0) || ((data[0]&0x80)!=0))
    {
        return false;
    }
    if((length>1) && (data[0]==0) && ((data[1]&0x80)==0))
    {
        return false;
    }
    size_t offset=((length>1) && (data[0]==0))?1:0;
    size_t effective=length-offset;
    if((effective==0) || (effective>4))
    {
        return false;
    }
    uint32_t result=0;
    for(size_t i=offset; i<length; i++)
    {
        result=(result<<8)|data[i];
    }
    *value=result;
    return true;
}

static bool hp_read_oid(hp_reader_t *r,const uint8_t **value,size_t *value_length)
{
    hasn1_ber_type_t type;
    if(!hp_next(r,&type,value,value_length,NULL,NULL) || !hp_is_universal(&type,HASN1_BER_TYPE_TAG_IDENTIFIER,false))
    {
        return false;
    }
    return true;
}

static bool hp_oid_eq(const uint8_t *value,size_t length,const uint8_t *expected,size_t expected_length)
{
    return (length==expected_length) && (memcmp(value,expected,length)==0);
}

static bool hp_read_algid(hp_reader_t *alg,const uint8_t **oid,size_t *oid_length,hp_reader_t *params,bool *has_params,bool *params_sequence,bool *params_null)
{
    if((alg==NULL) || (oid==NULL) || (oid_length==NULL) || (params==NULL) || (has_params==NULL) || !hp_read_oid(alg,oid,oid_length))
    {
        return false;
    }
    *has_params=false;
    if(params_sequence!=NULL) *params_sequence=false;
    if(params_null!=NULL) *params_null=false;
    if(alg->offset<alg->length)
    {
        hasn1_ber_type_t type;
        const uint8_t *value=NULL;
        size_t value_length=0;
        if(!hp_next(alg,&type,&value,&value_length,NULL,NULL))
        {
            return false;
        }
        params->data=value;
        params->length=value_length;
        params->offset=0;
        *has_params=true;
        if(params_sequence!=NULL) *params_sequence=hp_is_universal(&type,HASN1_BER_TYPE_TAG_SEQUENCE,true);
        if(params_null!=NULL) *params_null=hp_is_universal(&type,HASN1_BER_TYPE_TAG_NULL,false) && (value_length==0);
    }
    return true;
}

static bool hp_hmac(uint8_t hash,const uint8_t *key,size_t key_length,const uint8_t *data,size_t data_length,uint8_t *output)
{
    switch(hash)
    {
    case 0:
    {
        hhmac_sha1_context_t ctx;
        if(hhmac_sha1_starts(&ctx,key,key_length)!=0 || hhmac_sha1_update(&ctx,data,data_length)!=0 || hhmac_sha1_finish(&ctx)!=0)
        {
            return false;
        }
        memcpy(output,ctx.hash_result,sizeof(ctx.hash_result));
        return true;
    }
    case 1:
    {
        hhmac_sha2_sha256_context_t ctx;
        if(hhmac_sha2_sha256_starts(&ctx,key,key_length)!=0 || hhmac_sha2_sha256_update(&ctx,data,data_length)!=0 || hhmac_sha2_sha256_finish(&ctx)!=0)
        {
            return false;
        }
        memcpy(output,ctx.hash_result,sizeof(ctx.hash_result));
        return true;
    }
    case 2:
    {
        hhmac_sha2_sha384_context_t ctx;
        if(hhmac_sha2_sha384_starts(&ctx,key,key_length)!=0 || hhmac_sha2_sha384_update(&ctx,data,data_length)!=0 || hhmac_sha2_sha384_finish(&ctx)!=0)
        {
            return false;
        }
        memcpy(output,ctx.hash_result,sizeof(ctx.hash_result));
        return true;
    }
    case 3:
    {
        hhmac_sha2_sha512_context_t ctx;
        if(hhmac_sha2_sha512_starts(&ctx,key,key_length)!=0 || hhmac_sha2_sha512_update(&ctx,data,data_length)!=0 || hhmac_sha2_sha512_finish(&ctx)!=0)
        {
            return false;
        }
        memcpy(output,ctx.hash_result,sizeof(ctx.hash_result));
        return true;
    }
    case 4:
    {
        hhmac_sha2_sha224_context_t ctx;
        if(hhmac_sha2_sha224_starts(&ctx,key,key_length)!=0 || hhmac_sha2_sha224_update(&ctx,data,data_length)!=0 || hhmac_sha2_sha224_finish(&ctx)!=0)
        {
            return false;
        }
        memcpy(output,ctx.hash_result,sizeof(ctx.hash_result));
        return true;
    }
    case 5:
    {
        hhmac_sha3_224_context_t ctx;
        if(hhmac_sha3_224_starts(&ctx,key,key_length)!=0 || hhmac_sha3_224_update(&ctx,data,data_length)!=0 || hhmac_sha3_224_finish(&ctx)!=0)
        {
            return false;
        }
        memcpy(output,ctx.hash_result,sizeof(ctx.hash_result));
        return true;
    }
    case 6:
    {
        hhmac_sha3_256_context_t ctx;
        if(hhmac_sha3_256_starts(&ctx,key,key_length)!=0 || hhmac_sha3_256_update(&ctx,data,data_length)!=0 || hhmac_sha3_256_finish(&ctx)!=0)
        {
            return false;
        }
        memcpy(output,ctx.hash_result,sizeof(ctx.hash_result));
        return true;
    }
    case 7:
    {
        hhmac_sha3_384_context_t ctx;
        if(hhmac_sha3_384_starts(&ctx,key,key_length)!=0 || hhmac_sha3_384_update(&ctx,data,data_length)!=0 || hhmac_sha3_384_finish(&ctx)!=0)
        {
            return false;
        }
        memcpy(output,ctx.hash_result,sizeof(ctx.hash_result));
        return true;
    }
    case 8:
    {
        hhmac_sha3_512_context_t ctx;
        if(hhmac_sha3_512_starts(&ctx,key,key_length)!=0 || hhmac_sha3_512_update(&ctx,data,data_length)!=0 || hhmac_sha3_512_finish(&ctx)!=0)
        {
            return false;
        }
        memcpy(output,ctx.hash_result,sizeof(ctx.hash_result));
        return true;
    }
    default:
        break;
    }
    return false;
}

static bool hp_digest(uint8_t hash,const uint8_t *data,size_t length,uint8_t *output)
{
    if(hash==1)
    {
        hsha2_sha256_t digest;
        if(hsha2_sha256(data,length,digest)!=0)
        {
            return false;
        }
        memcpy(output,digest,sizeof(digest));
        return true;
    }
    if(hash==2)
    {
        hsha2_sha384_t digest;
        if(hsha2_sha384(data,length,digest)!=0)
        {
            return false;
        }
        memcpy(output,digest,sizeof(digest));
        return true;
    }
    if(hash==3)
    {
        hsha2_sha512_t digest;
        if(hsha2_sha512(data,length,digest)!=0)
        {
            return false;
        }
        memcpy(output,digest,sizeof(digest));
        return true;
    }
    if(hash==4)
    {
        hsha2_sha224_t digest;
        if(hsha2_sha224(data,length,digest)!=0)
        {
            return false;
        }
        memcpy(output,digest,sizeof(digest));
        return true;
    }
    if(hash==0)
    {
        hsha1_sha_t digest;
        if(hsha1_sha(data,length,digest)!=0)
        {
            return false;
        }
        memcpy(output,digest,sizeof(digest));
        return true;
    }
    return false;
}

static size_t hp_hash_length(uint8_t hash)
{
    switch(hash)
    {
    case 0:
        return 20;
    case 1:
        return 32;
    case 2:
        return 48;
    case 3:
        return 64;
    case 4:
        return 28;
    case 5:
        return 28;
    case 6:
        return 32;
    case 7:
        return 48;
    case 8:
        return 64;
    default:
        break;
    }
    return 0;
}

static bool hp_hmac_hash_from_oid(const uint8_t *oid,size_t oid_length,uint8_t *hash)
{
    static const uint8_t oid_hmac_sha1[]={0x2A,0x86,0x48,0x86,0xF7,0x0D,0x02,0x07};
    static const uint8_t oid_hmac_sha224[]={0x2A,0x86,0x48,0x86,0xF7,0x0D,0x02,0x08};
    static const uint8_t oid_hmac_sha256[]={0x2A,0x86,0x48,0x86,0xF7,0x0D,0x02,0x09};
    static const uint8_t oid_hmac_sha384[]={0x2A,0x86,0x48,0x86,0xF7,0x0D,0x02,0x0A};
    static const uint8_t oid_hmac_sha512[]={0x2A,0x86,0x48,0x86,0xF7,0x0D,0x02,0x0B};
    static const uint8_t oid_hmac_sha3_224[]={0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x02,0x0D};
    static const uint8_t oid_hmac_sha3_256[]={0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x02,0x0E};
    static const uint8_t oid_hmac_sha3_384[]={0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x02,0x0F};
    static const uint8_t oid_hmac_sha3_512[]={0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x02,0x10};
    if(hp_oid_eq(oid,oid_length,oid_hmac_sha1,sizeof(oid_hmac_sha1)))
    {
        *hash=0;
        return true;
    }
    if(hp_oid_eq(oid,oid_length,oid_hmac_sha224,sizeof(oid_hmac_sha224)))
    {
        *hash=4;
        return true;
    }
    if(hp_oid_eq(oid,oid_length,oid_hmac_sha256,sizeof(oid_hmac_sha256)))
    {
        *hash=1;
        return true;
    }
    if(hp_oid_eq(oid,oid_length,oid_hmac_sha384,sizeof(oid_hmac_sha384)))
    {
        *hash=2;
        return true;
    }
    if(hp_oid_eq(oid,oid_length,oid_hmac_sha512,sizeof(oid_hmac_sha512)))
    {
        *hash=3;
        return true;
    }
    if(hp_oid_eq(oid,oid_length,oid_hmac_sha3_224,sizeof(oid_hmac_sha3_224)))
    {
        *hash=5;
        return true;
    }
    if(hp_oid_eq(oid,oid_length,oid_hmac_sha3_256,sizeof(oid_hmac_sha3_256)))
    {
        *hash=6;
        return true;
    }
    if(hp_oid_eq(oid,oid_length,oid_hmac_sha3_384,sizeof(oid_hmac_sha3_384)))
    {
        *hash=7;
        return true;
    }
    if(hp_oid_eq(oid,oid_length,oid_hmac_sha3_512,sizeof(oid_hmac_sha3_512)))
    {
        *hash=8;
        return true;
    }
    return false;
}

static bool hp_pbkdf2(uint8_t hash,const uint8_t *password,size_t password_length,const uint8_t *salt,size_t salt_length,uint32_t iterations,uint8_t *output,size_t output_length)
{
    if((iterations==0) || (iterations>HPKCS12_MAX_KDF_ITERATIONS) || ((salt_length+4)>256))
    {
        return false;
    }
    hpbkdf2_hash_t pbkdf2_hash=HPBKDF2_HASH_SHA1;
    switch(hash)
    {
    case 0:
        pbkdf2_hash=HPBKDF2_HASH_SHA1;
        break;
    case 1:
        pbkdf2_hash=HPBKDF2_HASH_SHA256;
        break;
    case 2:
        pbkdf2_hash=HPBKDF2_HASH_SHA384;
        break;
    case 3:
        pbkdf2_hash=HPBKDF2_HASH_SHA512;
        break;
    case 4:
        pbkdf2_hash=HPBKDF2_HASH_SHA224;
        break;
    case 5:
        pbkdf2_hash=HPBKDF2_HASH_SHA3_224;
        break;
    case 6:
        pbkdf2_hash=HPBKDF2_HASH_SHA3_256;
        break;
    case 7:
        pbkdf2_hash=HPBKDF2_HASH_SHA3_384;
        break;
    case 8:
        pbkdf2_hash=HPBKDF2_HASH_SHA3_512;
        break;
    default:
        return false;
    }
    return hpbkdf2(pbkdf2_hash,password,password_length,salt,salt_length,iterations,output,output_length)==0;
}

static bool hp_pkcs7_unpad(uint8_t *plain,size_t *plain_length,size_t block_size)
{
    size_t length=*plain_length;
    if((length==0) || ((length%block_size)!=0))
    {
        return false;
    }
    uint8_t padding=plain[length-1];
    if((padding==0) || (padding>block_size) || (padding>length))
    {
        return false;
    }
    for(size_t i=0; i<padding; i++)
    {
        if(plain[length-1-i]!=padding)
        {
            return false;
        }
    }
    *plain_length=length-padding;
    return true;
}

static bool hp_aes_cbc_decrypt(const uint8_t *key,size_t key_length,const uint8_t *iv,const uint8_t *input,size_t input_length,uint8_t **output,size_t *output_length)
{
    if((input_length==0) || ((input_length%16)!=0) || (iv==NULL) || ((key_length!=16) && (key_length!=24) && (key_length!=32)))
    {
        return false;
    }
    uint8_t *plain=(uint8_t *)hmalloc(input_length);
    if(plain==NULL)
    {
        return false;
    }
    haes_key_t aes;
    if(haes_set_decrypt_key(key,(int)(key_length*8),&aes)!=0)
    {
        hfree(plain);
        return false;
    }
    uint8_t local_iv[16];
    memcpy(local_iv,iv,sizeof(local_iv));
    memcpy(plain,input,input_length);
    haes_cbc_encrypt(plain,plain,input_length,&aes,local_iv,false);
    size_t plain_length=input_length;
    if(!hp_pkcs7_unpad(plain,&plain_length,16))
    {
        memset(plain,0,input_length);
        hfree(plain);
        return false;
    }
    *output=plain;
    *output_length=plain_length;
    return true;
}

static bool hp_des3_cbc_decrypt(const uint8_t *key,size_t key_length,const uint8_t *iv,const uint8_t *input,size_t input_length,uint8_t **output,size_t *output_length)
{
    if((input_length==0) || ((input_length%8)!=0) || (iv==NULL) || (key_length!=24))
    {
        return false;
    }
    uint8_t *plain=(uint8_t *)hmalloc(input_length);
    if(plain==NULL)
    {
        return false;
    }
    hdes3_key_t des3;
    if(hdes3_set_key_ede(key,&des3)!=0)
    {
        hfree(plain);
        return false;
    }
    uint8_t local_iv[8];
    memcpy(local_iv,iv,sizeof(local_iv));
    hdes3_cbc_encrypt(&des3,local_iv,input,plain,input_length,false);
    size_t plain_length=input_length;
    if(!hp_pkcs7_unpad(plain,&plain_length,8))
    {
        memset(plain,0,input_length);
        hfree(plain);
        return false;
    }
    *output=plain;
    *output_length=plain_length;
    return true;
}

static bool hp_rc2_cbc_decrypt(const uint8_t *key,size_t key_length,size_t effective_bits,const uint8_t *iv,const uint8_t *input,size_t input_length,uint8_t **output,size_t *output_length)
{
    if((input_length==0) || ((input_length%8)!=0) || (iv==NULL) || (key_length==0) || (key_length>128) || (effective_bits==0) || (effective_bits>1024))
    {
        return false;
    }
    hrc2_context_t rc2;
    if(!hrc2_set_key(&rc2,key,key_length,effective_bits))
    {
        return false;
    }
    uint8_t *plain=(uint8_t *)hmalloc(input_length);
    if(plain==NULL)
    {
        memset(&rc2,0,sizeof(rc2));
        return false;
    }
    uint8_t local_iv[8];
    uint8_t block[8];
    memcpy(local_iv,iv,sizeof(local_iv));
    for(size_t offset=0; offset<input_length; offset+=8)
    {
        if(!hrc2_decrypt_block(&rc2,&input[offset],block))
        {
            memset(&rc2,0,sizeof(rc2));
            memset(local_iv,0,sizeof(local_iv));
            memset(block,0,sizeof(block));
            memset(plain,0,input_length);
            hfree(plain);
            return false;
        }
        for(size_t i=0; i<8; i++)
        {
            plain[offset+i]=block[i]^local_iv[i];
        }
        memcpy(local_iv,&input[offset],sizeof(local_iv));
    }
    memset(&rc2,0,sizeof(rc2));
    memset(local_iv,0,sizeof(local_iv));
    memset(block,0,sizeof(block));
    size_t plain_length=input_length;
    if(!hp_pkcs7_unpad(plain,&plain_length,8))
    {
        memset(plain,0,input_length);
        hfree(plain);
        return false;
    }
    *output=plain;
    *output_length=plain_length;
    return true;
}

typedef enum
{
    HP_PBES2_CIPHER_AES128_CBC=0,
    HP_PBES2_CIPHER_AES192_CBC,
    HP_PBES2_CIPHER_AES256_CBC,
    HP_PBES2_CIPHER_DES_EDE3_CBC,
    HP_PBES2_CIPHER_RC2_CBC
} hp_pbes2_cipher_t;

static bool hp_decrypt_pbes2(hp_reader_t *params,const uint8_t *password,size_t password_length,const uint8_t *ciphertext,size_t ciphertext_length,uint8_t **output,size_t *output_length)
{
    static const uint8_t oid_pbkdf2[]={0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x05,0x0C};
    static const uint8_t oid_hmac_sha1[]={0x2A,0x86,0x48,0x86,0xF7,0x0D,0x02,0x07};
    static const uint8_t oid_hmac_sha224[]={0x2A,0x86,0x48,0x86,0xF7,0x0D,0x02,0x08};
    static const uint8_t oid_hmac_sha256[]={0x2A,0x86,0x48,0x86,0xF7,0x0D,0x02,0x09};
    static const uint8_t oid_hmac_sha384[]={0x2A,0x86,0x48,0x86,0xF7,0x0D,0x02,0x0A};
    static const uint8_t oid_hmac_sha512[]={0x2A,0x86,0x48,0x86,0xF7,0x0D,0x02,0x0B};
    static const uint8_t oid_aes128[]={0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x01,0x02};
    static const uint8_t oid_aes192[]={0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x01,0x16};
    static const uint8_t oid_aes256[]={0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x01,0x2A};
    static const uint8_t oid_des_ede3[]={0x2A,0x86,0x48,0x86,0xF7,0x0D,0x03,0x07};
    static const uint8_t oid_rc2[]={0x2A,0x86,0x48,0x86,0xF7,0x0D,0x03,0x02};
    hp_reader_t kdf_alg;
    hp_reader_t enc_alg;
    if(!hp_read_sequence(params,&kdf_alg)) {  return false; }
    if(!hp_read_sequence(params,&enc_alg) || (params->offset!=params->length)) {  return false; }
    const uint8_t *kdf_oid=NULL,*enc_oid=NULL;
    size_t kdf_oid_length=0,enc_oid_length=0;
    hp_reader_t kdf_params,enc_params;
    bool has_kdf_params=false,has_enc_params=false;
    bool kdf_params_sequence=false,enc_params_sequence=false;
    bool dbg_alg_ok=hp_read_algid(&kdf_alg,&kdf_oid,&kdf_oid_length,&kdf_params,&has_kdf_params,&kdf_params_sequence,NULL)
            && hp_read_algid(&enc_alg,&enc_oid,&enc_oid_length,&enc_params,&has_enc_params,&enc_params_sequence,NULL);
    if(!dbg_alg_ok || !has_kdf_params || !has_enc_params || !kdf_params_sequence
            || (kdf_alg.offset!=kdf_alg.length) || (enc_alg.offset!=enc_alg.length)
            || !hp_oid_eq(kdf_oid,kdf_oid_length,oid_pbkdf2,sizeof(oid_pbkdf2)))
    {
        return false;
    }
    const uint8_t *salt=NULL;
    size_t salt_length=0;
    uint32_t iterations=0;
    uint32_t key_length=0;
    uint8_t hash=0;
    if(!hp_read_octets(&kdf_params,&salt,&salt_length) || !hp_read_integer(&kdf_params,&iterations))
    {
        return false;
    }
    if(kdf_params.offset<kdf_params.length)
    {
        hasn1_ber_type_t type;
        const uint8_t *value=NULL;
        size_t value_length=0;
        size_t saved=kdf_params.offset;
        if(hp_next(&kdf_params,&type,&value,&value_length,NULL,NULL) && hp_is_universal(&type,HASN1_BER_TYPE_TAG_INTEGER,false))
        {
            kdf_params.offset=saved;
            if(!hp_read_integer(&kdf_params,&key_length))
            {
                return false;
            }
        }
        else
        {
            kdf_params.offset=saved;
        }
    }
    if(kdf_params.offset<kdf_params.length)
    {
        hp_reader_t prf_alg;
        const uint8_t *prf_oid=NULL;
        size_t prf_oid_length=0;
        hp_reader_t prf_params;
        bool has_prf_params=false;
        bool prf_params_sequence=false;
        bool prf_params_null=false;
        if(!hp_read_sequence(&kdf_params,&prf_alg)
                || !hp_read_algid(&prf_alg,&prf_oid,&prf_oid_length,&prf_params,&has_prf_params,&prf_params_sequence,&prf_params_null)
                || (prf_alg.offset!=prf_alg.length)
                || (has_prf_params && !prf_params_null))
        {
            return false;
        }
        if(hp_oid_eq(prf_oid,prf_oid_length,oid_hmac_sha224,sizeof(oid_hmac_sha224)))
        {
            hash=4;
        }
        else if(hp_oid_eq(prf_oid,prf_oid_length,oid_hmac_sha256,sizeof(oid_hmac_sha256)))
        {
            hash=1;
        }
        else if(hp_oid_eq(prf_oid,prf_oid_length,oid_hmac_sha384,sizeof(oid_hmac_sha384)))
        {
            hash=2;
        }
        else if(hp_oid_eq(prf_oid,prf_oid_length,oid_hmac_sha512,sizeof(oid_hmac_sha512)))
        {
            hash=3;
        }
        else if(hp_oid_eq(prf_oid,prf_oid_length,oid_hmac_sha1,sizeof(oid_hmac_sha1)))
        {
            hash=0;
        }
        else
        {
            return false;
        }
    }
    if(kdf_params.offset!=kdf_params.length)
    {
        return false;
    }
    hp_pbes2_cipher_t cipher=HP_PBES2_CIPHER_AES128_CBC;
    size_t cipher_key_length=0;
    size_t expected_iv_length=0;
    size_t rc2_effective_bits=0;
    const uint8_t *iv=NULL;
    if(hp_oid_eq(enc_oid,enc_oid_length,oid_aes128,sizeof(oid_aes128)))
    {
        cipher=HP_PBES2_CIPHER_AES128_CBC;
        cipher_key_length=16;
        expected_iv_length=16;
    }
    else if(hp_oid_eq(enc_oid,enc_oid_length,oid_aes192,sizeof(oid_aes192)))
    {
        cipher=HP_PBES2_CIPHER_AES192_CBC;
        cipher_key_length=24;
        expected_iv_length=16;
    }
    else if(hp_oid_eq(enc_oid,enc_oid_length,oid_aes256,sizeof(oid_aes256)))
    {
        cipher=HP_PBES2_CIPHER_AES256_CBC;
        cipher_key_length=32;
        expected_iv_length=16;
    }
    else if(hp_oid_eq(enc_oid,enc_oid_length,oid_des_ede3,sizeof(oid_des_ede3)))
    {
        cipher=HP_PBES2_CIPHER_DES_EDE3_CBC;
        cipher_key_length=24;
        expected_iv_length=8;
    }
    else if(hp_oid_eq(enc_oid,enc_oid_length,oid_rc2,sizeof(oid_rc2)))
    {
        cipher=HP_PBES2_CIPHER_RC2_CBC;
        cipher_key_length=16;
        expected_iv_length=8;
        if(!enc_params_sequence)
        {
            return false;
        }
        hp_reader_t rc2_params=enc_params;
        uint32_t version=0;
        bool has_version=false;
        if(rc2_params.offset<rc2_params.length)
        {
            hasn1_ber_type_t type;
            const uint8_t *value=NULL;
            size_t value_length=0;
            size_t saved=rc2_params.offset;
            if(!hp_next(&rc2_params,&type,&value,&value_length,NULL,NULL))
            {
                return false;
            }
            if(hp_is_universal(&type,HASN1_BER_TYPE_TAG_INTEGER,false))
            {
                rc2_params.offset=saved;
                if(!hp_read_integer(&rc2_params,&version))
                {
                    return false;
                }
                has_version=true;
            }
            else
            {
                rc2_params.offset=saved;
            }
        }
        const uint8_t *rc2_iv=NULL;
        size_t rc2_iv_length=0;
        if(!hp_read_octets(&rc2_params,&rc2_iv,&rc2_iv_length) || (rc2_params.offset!=rc2_params.length) || (rc2_iv_length!=expected_iv_length))
        {
            return false;
        }
        if(has_version)
        {
            /* PKCS#5 RC2参数版本到有效密钥位数 */
            if(version==0xA0)
            {
                rc2_effective_bits=40;
            }
            else if(version==0x78)
            {
                rc2_effective_bits=64;
            }
            else if(version==0x3A)
            {
                rc2_effective_bits=128;
            }
            else
            {
                return false;
            }
        }
        else
        {
            rc2_effective_bits=32;
        }
        iv=rc2_iv;
    }
    else
    {
        return false;
    }
    if(cipher!=HP_PBES2_CIPHER_RC2_CBC)
    {
        if(enc_params_sequence || (enc_params.length!=expected_iv_length))
        {
            return false;
        }
        iv=enc_params.data;
    }
    if((iv==NULL) || (expected_iv_length==0))
    {
        return false;
    }
    if((key_length!=0) && (key_length!=cipher_key_length))
    {
        //PBKDF2 keyLength必须与加密算法OID一致
        return false;
    }
    if(key_length==0)
    {
        key_length=(uint32_t)cipher_key_length;
    }
    if(key_length>32)
    {
        return false;
    }
    uint8_t key[32];
    if(!hp_pbkdf2(hash,password,password_length,salt,salt_length,iterations,key,key_length))
    {
        memset(key,0,sizeof(key));
        return false;
    }
    bool ok=false;
    if(cipher==HP_PBES2_CIPHER_RC2_CBC)
    {
        ok=hp_rc2_cbc_decrypt(key,key_length,rc2_effective_bits,iv,ciphertext,ciphertext_length,output,output_length);
    }
    else if(cipher==HP_PBES2_CIPHER_DES_EDE3_CBC)
    {
        ok=hp_des3_cbc_decrypt(key,key_length,iv,ciphertext,ciphertext_length,output,output_length);
    }
    else
    {
        ok=hp_aes_cbc_decrypt(key,key_length,iv,ciphertext,ciphertext_length,output,output_length);
    }
    memset(key,0,sizeof(key));
    return ok;
}

static size_t hp_hash_length(uint8_t hash);
static bool hp_hmac(uint8_t hash,const uint8_t *key,size_t key_length,const uint8_t *data,size_t data_length,uint8_t *output);
static bool hp_digest(uint8_t hash,const uint8_t *data,size_t length,uint8_t *output);
static bool hp_pkcs12_kdf(uint8_t hash,const uint8_t *password,size_t password_length,const uint8_t *salt,size_t salt_length,uint32_t iterations,uint8_t id,uint8_t *output,size_t output_length)
{
    size_t u=hp_hash_length(hash);
    size_t v=((hash==2) || (hash==3))?128:64;
    if((u==0) || (iterations==0) || (iterations>HPKCS12_MAX_KDF_ITERATIONS))
    {
        return false;
    }
    size_t s_length=((salt_length+v-1)/v)*v;
    size_t p_length=((password_length+v-1)/v)*v;
    if((s_length+p_length)>512)
    {
        return false;
    }
    uint8_t i_buffer[512];
    uint8_t hash_input[128+512];
    uint8_t d[128];
    uint8_t a[64];
    for(size_t i=0; i<s_length; i++)
    {
        i_buffer[i]=(salt_length>0)?salt[i%salt_length]:0;
    }
    for(size_t i=0; i<p_length; i++)
    {
        i_buffer[s_length+i]=(password_length>0)?password[i%password_length]:0;
    }
    memset(d,(int)id,sizeof(d));
    size_t i_length=s_length+p_length;
    size_t offset=0;
    while(offset<output_length)
    {
        memcpy(hash_input,d,v);
        memcpy(hash_input+v,i_buffer,i_length);
        if(!hp_digest(hash,hash_input,v+i_length,a))
        {
            return false;
        }
        for(uint32_t iter=1; iter<iterations; iter++)
        {
            uint8_t next_a[64];
            if(!hp_digest(hash,a,u,next_a))
            {
                return false;
            }
            memcpy(a,next_a,u);
        }
        size_t copy_length=output_length-offset;
        if(copy_length>u)
        {
            copy_length=u;
        }
        memcpy(output+offset,a,copy_length);
        offset+=copy_length;
        uint8_t b[128];
        for(size_t j=0; j<v; j++)
        {
            b[j]=a[j%u];
        }
        for(size_t j=0; j<i_length; j+=v)
        {
            uint32_t carry=1;
            for(size_t k=v; k>0; k--)
            {
                uint32_t value=(uint32_t)i_buffer[j+k-1]+b[k-1]+carry;
                i_buffer[j+k-1]=(uint8_t)value;
                carry=value>>8;
            }
        }
    }
    memset(i_buffer,0,sizeof(i_buffer));
    memset(hash_input,0,sizeof(hash_input));
    memset(d,0,sizeof(d));
    memset(a,0,sizeof(a));
    return true;
}

int hpkcs12_kdf(const uint8_t *password,size_t password_length,const uint8_t *salt,size_t salt_length,uint8_t id,uint32_t iterations,hpkcs12_kdf_hash_t hash,uint8_t *output,size_t output_length)
{
    if((id<1) || (id>3))
    {
        return -1;
    }
    if((iterations==0) || (iterations>HPKCS12_MAX_KDF_ITERATIONS))
    {
        return -1;
    }
    if((output==NULL) || (output_length==0) || (output_length>HPKCS12_KDF_MAX_OUTPUT_LENGTH))
    {
        return -1;
    }
    if((password==NULL) && (password_length>0))
    {
        return -1;
    }
    if((salt==NULL) && (salt_length>0))
    {
        return -1;
    }
    if((password_length>HPKCS12_KDF_MAX_PASSWORD_LENGTH) || (salt_length>HPKCS12_KDF_MAX_SALT_LENGTH))
    {
        return -1;
    }
    uint8_t hash_code=0;
    switch(hash)
    {
    case HPKCS12_KDF_HASH_SHA1:
        hash_code=0;
        break;
    case HPKCS12_KDF_HASH_SHA256:
        hash_code=1;
        break;
    case HPKCS12_KDF_HASH_SHA224:
        hash_code=4;
        break;
    case HPKCS12_KDF_HASH_SHA384:
        hash_code=2;
        break;
    case HPKCS12_KDF_HASH_SHA512:
        hash_code=3;
        break;
    default:
        return -1;
    }
    return hp_pkcs12_kdf(hash_code,password,password_length,salt,salt_length,iterations,id,output,output_length)?0:-1;
}

static bool hp_password_to_bmp(const uint8_t *password,size_t password_length,uint8_t *bmp,size_t *bmp_length);
static bool hp_decrypt_pbes1(const uint8_t *oid,size_t oid_length,hp_reader_t *params,const uint8_t *password,size_t password_length,const uint8_t *ciphertext,size_t ciphertext_length,uint8_t **output,size_t *output_length)
{
    static const uint8_t oid_3des3[]={0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x0C,0x01,0x03};
    static const uint8_t oid_3des2[]={0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x0C,0x01,0x04};
    static const uint8_t oid_rc2_40[]={0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x0C,0x01,0x06};
    static const uint8_t oid_rc2_128[]={0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x0C,0x01,0x05};
    if((params==NULL) || (output==NULL) || (output_length==NULL))
    {
        return false;
    }
    bool two_key=hp_oid_eq(oid,oid_length,oid_3des2,sizeof(oid_3des2));
    bool rc2_40=hp_oid_eq(oid,oid_length,oid_rc2_40,sizeof(oid_rc2_40));
    bool rc2_128=hp_oid_eq(oid,oid_length,oid_rc2_128,sizeof(oid_rc2_128));
    if(!two_key && !rc2_40 && !rc2_128 && !hp_oid_eq(oid,oid_length,oid_3des3,sizeof(oid_3des3)))
    {
        return false;
    }
    const uint8_t *salt=NULL;
    size_t salt_length=0;
    uint32_t iterations=0;
    if(!hp_read_octets(params,&salt,&salt_length) || !hp_read_integer(params,&iterations) || (iterations==0)
            || (params->offset!=params->length))
    {
        return false;
    }
    uint8_t password_bmp[256];
    size_t password_bmp_length=0;
    if(!hp_password_to_bmp(password,password_length,password_bmp,&password_bmp_length))
    {
        return false;
    }
    uint8_t key[24];
    uint8_t iv[8];
    size_t key_length=two_key?16:24;
    size_t rc2_effective_bits=0;
    if(rc2_40)
    {
        key_length=5;
        rc2_effective_bits=40;
    }
    else if(rc2_128)
    {
        key_length=16;
        rc2_effective_bits=128;
    }
    if(!hp_pkcs12_kdf(0,password_bmp,password_bmp_length,salt,salt_length,iterations,1,key,key_length)
            || !hp_pkcs12_kdf(0,password_bmp,password_bmp_length,salt,salt_length,iterations,2,iv,sizeof(iv)))
    {
        memset(password_bmp,0,sizeof(password_bmp));
        memset(key,0,sizeof(key));
        return false;
    }
    memset(password_bmp,0,sizeof(password_bmp));
    if((ciphertext==NULL) || (ciphertext_length==0) || ((ciphertext_length%8)!=0))
    {
        memset(key,0,sizeof(key));
        return false;
    }
    bool ok=false;
    if(rc2_40 || rc2_128)
    {
        ok=hp_rc2_cbc_decrypt(key,key_length,rc2_effective_bits,iv,ciphertext,ciphertext_length,output,output_length);
    }
    else
    {
        uint8_t key24[24];
        memcpy(key24,key,key_length);
        if(two_key)
        {
            memcpy(key24+key_length,key,8);
        }
        hdes3_key_t des3;
        if(hdes3_set_key_ede(key24,&des3)==0)
        {
            uint8_t *plain=(uint8_t *)hmalloc(ciphertext_length);
            if(plain!=NULL)
            {
                hdes3_cbc_encrypt(&des3,iv,ciphertext,plain,ciphertext_length,false);
                size_t plain_length=ciphertext_length;
                if(hp_pkcs7_unpad(plain,&plain_length,8))
                {
                    *output=plain;
                    *output_length=plain_length;
                    ok=true;
                }
                else
                {
                    memset(plain,0,ciphertext_length);
                    hfree(plain);
                }
            }
        }
        memset(&des3,0,sizeof(des3));
        memset(key24,0,sizeof(key24));
    }
    memset(key,0,sizeof(key));
    memset(iv,0,sizeof(iv));
    return ok;
}

static bool hp_decrypt_algid(hp_reader_t *alg,const uint8_t *password,size_t password_length,const uint8_t *ciphertext,size_t ciphertext_length,uint8_t **output,size_t *output_length)
{
    static const uint8_t oid_pbes2[]={0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x05,0x0D};
    static const uint8_t oid_3des3[]={0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x0C,0x01,0x03};
    static const uint8_t oid_3des2[]={0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x0C,0x01,0x04};
    static const uint8_t oid_rc2_40[]={0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x0C,0x01,0x06};
    static const uint8_t oid_rc2_128[]={0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x0C,0x01,0x05};
    const uint8_t *oid=NULL;
    size_t oid_length=0;
    hp_reader_t params;
    bool has_params=false;
    bool params_sequence=false;
    if(!hp_read_algid(alg,&oid,&oid_length,&params,&has_params,&params_sequence,NULL) || !has_params || !params_sequence || (alg->offset!=alg->length))
    {
        return false;
    }
    if(hp_oid_eq(oid,oid_length,oid_pbes2,sizeof(oid_pbes2)))
    {
        return hp_decrypt_pbes2(&params,password,password_length,ciphertext,ciphertext_length,output,output_length);
    }
    if(hp_oid_eq(oid,oid_length,oid_3des3,sizeof(oid_3des3))
            || hp_oid_eq(oid,oid_length,oid_3des2,sizeof(oid_3des2))
            || hp_oid_eq(oid,oid_length,oid_rc2_40,sizeof(oid_rc2_40))
            || hp_oid_eq(oid,oid_length,oid_rc2_128,sizeof(oid_rc2_128)))
    {
        return hp_decrypt_pbes1(oid,oid_length,&params,password,password_length,ciphertext,ciphertext_length,output,output_length);
    }
    return false;
}

static bool hp_password_to_bmp(const uint8_t *password,size_t password_length,uint8_t *bmp,size_t *bmp_length)
{
    if((bmp==NULL) || (bmp_length==NULL) || ((password==NULL) && (password_length>0)))
    {
        return false;
    }
    size_t offset=0;
    size_t i=0;
    while(i<password_length)
    {
        uint8_t first=password[i++];
        uint32_t codepoint=0;
        size_t continuation=0;
        if(first<0x80)
        {
            codepoint=first;
        }
        else if((first&0xE0)==0xC0)
        {
            codepoint=first&0x1F;
            continuation=1;
        }
        else if((first&0xF0)==0xE0)
        {
            codepoint=first&0x0F;
            continuation=2;
        }
        else
        {
            /* 4字节UTF-8(非BMP/emoji)或非法起始字节。 */
            return false;
        }
        if((i+continuation)>password_length)
        {
            return false;
        }
        for(size_t j=0;j<continuation;j++)
        {
            uint8_t next=password[i++];
            if((next&0xC0)!=0x80)
            {
                return false;
            }
            codepoint=(codepoint<<6)|(next&0x3F);
        }
        if((continuation==1) && (codepoint<0x80))
        {
            return false;
        }
        if((continuation==2) && (codepoint<0x800))
        {
            return false;
        }
        if((codepoint>0xFFFF) || ((codepoint>=0xD800) && (codepoint<=0xDFFF)) || (codepoint==0))
        {
            /* BMPString不支持代理对/非BMP字符；拒绝嵌入NUL避免截断歧义。 */
            return false;
        }
        if((offset+2)>256)
        {
            return false;
        }
        bmp[offset++]=(uint8_t)(codepoint>>8);
        bmp[offset++]=(uint8_t)codepoint;
    }
    if((offset+2)>256)
    {
        return false;
    }
    bmp[offset++]=0;
    bmp[offset++]=0;
    *bmp_length=offset;
    return true;
}

typedef enum
{
    HP_MAC_RESULT_OK=0,
    HP_MAC_RESULT_ERROR=1,
    HP_MAC_RESULT_UNSUPPORTED_PBMAC1=2
} hp_mac_result_t;

static hp_mac_result_t hp_verify_pbmac1(const uint8_t *params,size_t params_length,const uint8_t *password,size_t password_length,const uint8_t *auth_safe,size_t auth_safe_length,const uint8_t *digest,size_t digest_length)
{
    static const uint8_t oid_pbkdf2[]={0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x05,0x0C};
    hp_reader_t pbmac1;
    pbmac1.data=params;
    pbmac1.length=params_length;
    pbmac1.offset=0;
    hp_reader_t kdf_alg;
    hp_reader_t mac_alg;
    if(!hp_read_sequence(&pbmac1,&kdf_alg) || !hp_read_sequence(&pbmac1,&mac_alg) || (pbmac1.offset!=pbmac1.length))
    {
        return HP_MAC_RESULT_ERROR;
    }
    const uint8_t *kdf_oid=NULL;
    size_t kdf_oid_length=0;
    hp_reader_t kdf_params;
    bool has_kdf_params=false;
    bool kdf_params_sequence=false;
    if(!hp_read_algid(&kdf_alg,&kdf_oid,&kdf_oid_length,&kdf_params,&has_kdf_params,&kdf_params_sequence,NULL))
    {
        return HP_MAC_RESULT_ERROR;
    }
    if(!hp_oid_eq(kdf_oid,kdf_oid_length,oid_pbkdf2,sizeof(oid_pbkdf2)))
    {
        return HP_MAC_RESULT_UNSUPPORTED_PBMAC1;
    }
    if(!has_kdf_params || !kdf_params_sequence || (kdf_alg.offset!=kdf_alg.length))
    {
        return HP_MAC_RESULT_ERROR;
    }
    const uint8_t *salt=NULL;
    size_t salt_length=0;
    uint32_t iterations=0;
    uint32_t key_length=0;
    bool has_key_length=false;
    if(!hp_read_octets(&kdf_params,&salt,&salt_length) || !hp_read_integer(&kdf_params,&iterations))
    {
        return HP_MAC_RESULT_ERROR;
    }
    if(kdf_params.offset<kdf_params.length)
    {
        hasn1_ber_type_t type;
        const uint8_t *value=NULL;
        size_t value_length=0;
        size_t saved=kdf_params.offset;
        if(hp_next(&kdf_params,&type,&value,&value_length,NULL,NULL) && hp_is_universal(&type,HASN1_BER_TYPE_TAG_INTEGER,false))
        {
            kdf_params.offset=saved;
            if(!hp_read_integer(&kdf_params,&key_length))
            {
                return HP_MAC_RESULT_ERROR;
            }
            has_key_length=true;
        }
        else
        {
            kdf_params.offset=saved;
        }
    }
    uint8_t kdf_hash=0;
    if(kdf_params.offset<kdf_params.length)
    {
        hp_reader_t prf_alg;
        const uint8_t *prf_oid=NULL;
        size_t prf_oid_length=0;
        hp_reader_t prf_params;
        bool has_prf_params=false;
        bool prf_params_sequence=false;
        bool prf_params_null=false;
        if(!hp_read_sequence(&kdf_params,&prf_alg)
                || !hp_read_algid(&prf_alg,&prf_oid,&prf_oid_length,&prf_params,&has_prf_params,&prf_params_sequence,&prf_params_null)
                || (prf_alg.offset!=prf_alg.length)
                || (has_prf_params && !prf_params_null))
        {
            return HP_MAC_RESULT_ERROR;
        }
        if(!hp_hmac_hash_from_oid(prf_oid,prf_oid_length,&kdf_hash))
        {
            return HP_MAC_RESULT_UNSUPPORTED_PBMAC1;
        }
    }
    if(kdf_params.offset!=kdf_params.length)
    {
        return HP_MAC_RESULT_ERROR;
    }
    //RFC 9579要求keyLength存在且在20..64范围内
    if(!has_key_length || (key_length<20) || (key_length>64))
    {
        return HP_MAC_RESULT_ERROR;
    }
    const uint8_t *mac_oid=NULL;
    size_t mac_oid_length=0;
    hp_reader_t mac_params;
    bool has_mac_params=false;
    bool mac_params_sequence=false;
    bool mac_params_null=false;
    uint8_t mac_hash=0;
    if(!hp_read_algid(&mac_alg,&mac_oid,&mac_oid_length,&mac_params,&has_mac_params,&mac_params_sequence,&mac_params_null)
            || (mac_alg.offset!=mac_alg.length)
            || (has_mac_params && !mac_params_null))
    {
        return HP_MAC_RESULT_ERROR;
    }
    if(!hp_hmac_hash_from_oid(mac_oid,mac_oid_length,&mac_hash))
    {
        return HP_MAC_RESULT_UNSUPPORTED_PBMAC1;
    }
    uint8_t key[64];
    if(!hp_pbkdf2(kdf_hash,password,password_length,salt,salt_length,iterations,key,key_length))
    {
        memset(key,0,sizeof(key));
        return HP_MAC_RESULT_ERROR;
    }
    uint8_t mac[64];
    bool ok=hp_hmac(mac_hash,key,key_length,auth_safe,auth_safe_length,mac)
            && (digest_length==hp_hash_length(mac_hash))
            && (hconstant_time_memcmp(mac,digest,digest_length)==0);
    memset(key,0,sizeof(key));
    memset(mac,0,sizeof(mac));
    return ok?HP_MAC_RESULT_OK:HP_MAC_RESULT_ERROR;
}

static hp_mac_result_t hp_verify_mac(hp_reader_t *mac_data,const uint8_t *password,size_t password_length,const uint8_t *auth_safe,size_t auth_safe_length)
{
    static const uint8_t oid_sha1[]={0x2B,0x0E,0x03,0x02,0x1A};
    static const uint8_t oid_sha224[]={0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x02,0x04};
    static const uint8_t oid_sha256[]={0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x02,0x01};
    static const uint8_t oid_sha384[]={0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x02,0x02};
    static const uint8_t oid_sha512[]={0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x02,0x03};
    static const uint8_t oid_pbmac1[]={0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x05,0x0E};
    hp_reader_t digest_info;
    hp_reader_t alg;
    const uint8_t *digest_oid=NULL;
    size_t digest_oid_length=0;
    hp_reader_t params;
    bool has_params=false;
    bool params_sequence=false;
    bool params_null=false;
    const uint8_t *digest=NULL;
    size_t digest_length=0;
    if(!hp_read_sequence(mac_data,&digest_info) || !hp_read_sequence(&digest_info,&alg)
            || !hp_read_algid(&alg,&digest_oid,&digest_oid_length,&params,&has_params,&params_sequence,&params_null)
            || (alg.offset!=alg.length)
            || !hp_read_octets(&digest_info,&digest,&digest_length)
            || (digest_info.offset!=digest_info.length))
    {
        return HP_MAC_RESULT_ERROR;
    }
    const uint8_t *salt=NULL;
    size_t salt_length=0;
    if(!hp_read_octets(mac_data,&salt,&salt_length))
    {
        return HP_MAC_RESULT_ERROR;
    }
    uint32_t iterations=1;
    if(mac_data->offset<mac_data->length)
    {
        if(!hp_read_integer(mac_data,&iterations))
        {
            return HP_MAC_RESULT_ERROR;
        }
    }
    if(mac_data->offset!=mac_data->length)
    {
        return HP_MAC_RESULT_ERROR;
    }
    if(hp_oid_eq(digest_oid,digest_oid_length,oid_pbmac1,sizeof(oid_pbmac1)))
    {
        if(!has_params || !params_sequence)
        {
            return HP_MAC_RESULT_ERROR;
        }
        return hp_verify_pbmac1(params.data,params.length,password,password_length,auth_safe,auth_safe_length,digest,digest_length);
    }
    if(has_params && !params_null)
    {
        return HP_MAC_RESULT_ERROR;
    }
    uint8_t hash=0;
    if(hp_oid_eq(digest_oid,digest_oid_length,oid_sha224,sizeof(oid_sha224)))
    {
        hash=4;
    }
    else if(hp_oid_eq(digest_oid,digest_oid_length,oid_sha256,sizeof(oid_sha256)))
    {
        hash=1;
    }
    else if(hp_oid_eq(digest_oid,digest_oid_length,oid_sha384,sizeof(oid_sha384)))
    {
        hash=2;
    }
    else if(hp_oid_eq(digest_oid,digest_oid_length,oid_sha512,sizeof(oid_sha512)))
    {
        hash=3;
    }
    else if(hp_oid_eq(digest_oid,digest_oid_length,oid_sha1,sizeof(oid_sha1)))
    {
        hash=0;
    }
    else
    {
        return HP_MAC_RESULT_ERROR;
    }
    uint8_t password_bmp[256];
    size_t password_bmp_length=0;
    if(!hp_password_to_bmp(password,password_length,password_bmp,&password_bmp_length))
    {
        return HP_MAC_RESULT_ERROR;
    }
    uint8_t mac_key[64];
    if(!hp_pkcs12_kdf(hash,password_bmp,password_bmp_length,salt,salt_length,iterations,3,mac_key,hp_hash_length(hash)))
    {
        memset(password_bmp,0,sizeof(password_bmp));
        return HP_MAC_RESULT_ERROR;
    }
    uint8_t mac[64];
    bool ok=hp_hmac(hash,mac_key,hp_hash_length(hash),auth_safe,auth_safe_length,mac)
            && (digest_length==hp_hash_length(hash))
            && (hconstant_time_memcmp(mac,digest,digest_length)==0);
    memset(password_bmp,0,sizeof(password_bmp));
    memset(mac_key,0,sizeof(mac_key));
    memset(mac,0,sizeof(mac));
    return ok?HP_MAC_RESULT_OK:HP_MAC_RESULT_ERROR;
}

bool hpkcs8_decrypt(const uint8_t *encrypted_der,size_t encrypted_length,const uint8_t *password,size_t password_length,uint8_t **plain_der,size_t *plain_length)
{
    if((encrypted_der==NULL) || (encrypted_length==0) || (plain_der==NULL) || (plain_length==NULL))
    {
        return false;
    }
    hp_reader_t reader;
    reader.data=encrypted_der;
    reader.length=encrypted_length;
    reader.offset=0;
    hp_reader_t sequence;
    hp_reader_t alg;
    const uint8_t *ciphertext=NULL;
    size_t ciphertext_length=0;
    if(!hp_read_sequence(&reader,&sequence) || (reader.offset!=reader.length)) {  return false; }
    if(!hp_read_sequence(&sequence,&alg)) {  return false; }
    if(!hp_read_octets(&sequence,&ciphertext,&ciphertext_length) || (sequence.offset!=sequence.length)) {  return false; }
    bool dbg_ok=hp_decrypt_algid(&alg,password,password_length,ciphertext,ciphertext_length,plain_der,plain_length);
    if(dbg_ok && ((*plain_length<2) || ((*plain_der)[0]!=0x30)))
    {
        memset(*plain_der,0,*plain_length);
        hfree(*plain_der);
        *plain_der=NULL;
        *plain_length=0;
        return false;
    }
    return dbg_ok;
}

static bool hp_parse_safe_contents(hp_reader_t *safe,const uint8_t *password,size_t password_length,hpkcs12_result_t *result,bool *certificate_overflow);
static bool hp_parse_content_info(hp_reader_t *ci,const uint8_t *password,size_t password_length,uint8_t **content,size_t *content_length);

static bool hp_add_certificate(hpkcs12_result_t *result,const uint8_t *der,size_t length,bool *certificate_overflow)
{
    if((result==NULL) || (der==NULL) || (length==0))
    {
        return false;
    }
    if(result->certificate_count>=HPKCS12_MAX_CERTIFICATES)
    {
        if(certificate_overflow!=NULL)
        {
            *certificate_overflow=true;
        }
        return true;
    }
    uint8_t *copy=(uint8_t *)hmalloc(length);
    if(copy==NULL)
    {
        return false;
    }
    memcpy(copy,der,length);
    result->certificate_ders[result->certificate_count]=copy;
    result->certificate_lengths[result->certificate_count]=length;
    result->certificate_count++;
    return true;
}

static bool hp_parse_safe_bag(hp_reader_t *bag,const uint8_t *password,size_t password_length,hpkcs12_result_t *result,bool *certificate_overflow)
{
    static const uint8_t oid_key_bag[]={0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x0C,0x0A,0x01,0x01};
    static const uint8_t oid_shrouded_key_bag[]={0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x0C,0x0A,0x01,0x02};
    static const uint8_t oid_cert_bag[]={0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x0C,0x0A,0x01,0x03};
    static const uint8_t oid_x509_certificate[]={0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x09,0x16,0x01};
    hp_reader_t bag_reader;
    if(!hp_read_sequence(bag,&bag_reader))
    {
        return false;
    }
    const uint8_t *bag_id=NULL;
    size_t bag_id_length=0;
    if(!hp_read_oid(&bag_reader,&bag_id,&bag_id_length))
    {
        return false;
    }
    hp_reader_t bag_value;
    if(!hp_read_explicit(&bag_reader,0,&bag_value))
    {
        return false;
    }
    if(bag_reader.offset<bag_reader.length)
    {
        hasn1_ber_type_t attributes_type;
        const uint8_t *attributes=NULL;
        size_t attributes_length=0;
        if(!hp_next(&bag_reader,&attributes_type,&attributes,&attributes_length,NULL,NULL)
                || !hp_is_universal(&attributes_type,HASN1_BER_TYPE_TAG_SET,true))
        {
            return false;
        }
        hp_reader_t attribute_set={attributes,attributes_length,0};
        while(attribute_set.offset<attribute_set.length)
        {
            hp_reader_t attribute;
            if(!hp_read_sequence(&attribute_set,&attribute) || (attribute.offset>=attribute.length))
            {
                return false;
            }
            const uint8_t *attribute_oid=NULL;
            size_t attribute_oid_length=0;
            if(!hp_read_oid(&attribute,&attribute_oid,&attribute_oid_length))
            {
                return false;
            }
            hasn1_ber_type_t values_type;
            const uint8_t *values=NULL;
            size_t values_length=0;
            if(!hp_next(&attribute,&values_type,&values,&values_length,NULL,NULL)
                    || !hp_is_universal(&values_type,HASN1_BER_TYPE_TAG_SET,true)
                    || (attribute.offset!=attribute.length))
            {
                return false;
            }
        }
        if(attribute_set.offset!=attribute_set.length)
        {
            return false;
        }
    }
    if(bag_reader.offset!=bag_reader.length)
    {
        return false;
    }
    hasn1_ber_type_t inner_type;
    const uint8_t *inner_value=NULL;
    size_t inner_length=0;
    const uint8_t *inner_raw=NULL;
    size_t inner_raw_length=0;
    if(!hp_next(&bag_value,&inner_type,&inner_value,&inner_length,&inner_raw,&inner_raw_length)
            || (bag_value.offset!=bag_value.length))
    {
        return false;
    }
    if(hp_oid_eq(bag_id,bag_id_length,oid_key_bag,sizeof(oid_key_bag)))
    {
        uint8_t *copy=(uint8_t *)hmalloc(inner_raw_length);
        if(copy==NULL)
        {
            return false;
        }
        memcpy(copy,inner_raw,inner_raw_length);
        if(result->key_der!=NULL)
        {
            memset(result->key_der,0,result->key_length);
            hfree(result->key_der);
            result->key_der=NULL;
            result->key_length=0;
        }
        result->key_der=copy;
        result->key_length=inner_raw_length;
        return true;
    }
    if(hp_oid_eq(bag_id,bag_id_length,oid_shrouded_key_bag,sizeof(oid_shrouded_key_bag)))
    {
        uint8_t *plain=NULL;
        size_t plain_length=0;
        if(!hpkcs8_decrypt(inner_raw,inner_raw_length,password,password_length,&plain,&plain_length))
        {
            return false;
        }
        if(result->key_der!=NULL)
        {
            memset(result->key_der,0,result->key_length);
            hfree(result->key_der);
            result->key_der=NULL;
            result->key_length=0;
        }
        result->key_der=plain;
        result->key_length=plain_length;
        return true;
    }
    if(hp_oid_eq(bag_id,bag_id_length,oid_cert_bag,sizeof(oid_cert_bag)))
    {
        hp_reader_t cert_reader;
        cert_reader.data=inner_value;
        cert_reader.length=inner_length;
        cert_reader.offset=0;
        const uint8_t *cert_id=NULL;
        size_t cert_id_length=0;
        if(!hp_read_oid(&cert_reader,&cert_id,&cert_id_length))
        {
            return false;
        }
        if(!hp_oid_eq(cert_id,cert_id_length,oid_x509_certificate,sizeof(oid_x509_certificate)))
        {
            return true;
        }
        hp_reader_t cert_value;
        const uint8_t *cert_der=NULL;
        size_t cert_length=0;
        if(!hp_read_explicit(&cert_reader,0,&cert_value) || (cert_reader.offset!=cert_reader.length)
                || !hp_read_octets(&cert_value,&cert_der,&cert_length)
                || (cert_value.offset!=cert_value.length))
        {
            return false;
        }
        return hp_add_certificate(result,cert_der,cert_length,certificate_overflow);
    }
    return true;
}

static bool hp_parse_safe_contents(hp_reader_t *safe,const uint8_t *password,size_t password_length,hpkcs12_result_t *result,bool *certificate_overflow)
{
    hp_reader_t bags;
    if(!hp_read_sequence(safe,&bags) || (safe->offset!=safe->length))
    {
        return false;
    }
    while(bags.offset<bags.length)
    {
        if(!hp_parse_safe_bag(&bags,password,password_length,result,certificate_overflow))
        {
            return false;
        }
    }
    return bags.offset==bags.length;
}

static bool hp_parse_encrypted_data(hp_reader_t *encrypted_data,const uint8_t *password,size_t password_length,uint8_t **content,size_t *content_length)
{
    hp_reader_t reader;
    uint32_t version=0;
    hp_reader_t encrypted_content_info;
    if(!hp_read_sequence(encrypted_data,&reader) || (encrypted_data->offset!=encrypted_data->length)
            || !hp_read_integer(&reader,&version)
            || !hp_read_sequence(&reader,&encrypted_content_info) || (reader.offset!=reader.length))
    {
        return false;
    }
    (void)version;
    const uint8_t *content_type=NULL;
    size_t content_type_length=0;
    hp_reader_t alg;
    if(!hp_read_oid(&encrypted_content_info,&content_type,&content_type_length)
            || !hp_read_sequence(&encrypted_content_info,&alg))
    {
        return false;
    }
    hasn1_ber_type_t type;
    const uint8_t *ciphertext=NULL;
    size_t ciphertext_length=0;
    if(!hp_next(&encrypted_content_info,&type,&ciphertext,&ciphertext_length,NULL,NULL)
            || !hp_is_context(&type,0,false) || (encrypted_content_info.offset!=encrypted_content_info.length))
    {
        return false;
    }
    return hp_decrypt_algid(&alg,password,password_length,ciphertext,ciphertext_length,content,content_length);
}

static bool hp_parse_content_info(hp_reader_t *ci,const uint8_t *password,size_t password_length,uint8_t **content,size_t *content_length)
{
    static const uint8_t oid_data[]={0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x07,0x01};
    static const uint8_t oid_encrypted_data[]={0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x07,0x06};
    hp_reader_t reader;
    if(!hp_read_sequence(ci,&reader))
    {
        return false;
    }
    const uint8_t *oid=NULL;
    size_t oid_length=0;
    if(!hp_read_oid(&reader,&oid,&oid_length))
    {
        return false;
    }
    hp_reader_t inner;
    if(!hp_read_explicit(&reader,0,&inner) || (reader.offset!=reader.length))
    {
        return false;
    }
    if(hp_oid_eq(oid,oid_length,oid_data,sizeof(oid_data)))
    {
        const uint8_t *value=NULL;
        size_t value_length=0;
        if(!hp_read_octets(&inner,&value,&value_length) || (inner.offset!=inner.length))
        {
            return false;
        }
        uint8_t *copy=(uint8_t *)hmalloc(value_length);
        if(copy==NULL)
        {
            return false;
        }
        memcpy(copy,value,value_length);
        *content=copy;
        *content_length=value_length;
        return true;
    }
    if(hp_oid_eq(oid,oid_length,oid_encrypted_data,sizeof(oid_encrypted_data)))
    {
        return hp_parse_encrypted_data(&inner,password,password_length,content,content_length);
    }
    return false;
}

bool hpkcs12_parse_ex(const uint8_t *pfx,size_t pfx_length,const uint8_t *password,size_t password_length,hpkcs12_result_t *result,hpkcs12_parse_status_t *status)
{
    if(status!=NULL)
    {
        *status=HPKCS12_PARSE_STATUS_ERROR;
    }
    if((pfx==NULL) || (pfx_length==0) || (result==NULL))
    {
        return false;
    }
    memset(result,0,sizeof(*result));
    hp_reader_t reader;
    reader.data=pfx;
    reader.length=pfx_length;
    reader.offset=0;
    hp_reader_t sequence;
    uint32_t version=0;
    if(!hp_read_sequence(&reader,&sequence) || (reader.offset!=reader.length)
            || !hp_read_integer(&sequence,&version))
    {
        return false;
    }
    if(version!=3)
    {
        if(status!=NULL)
        {
            *status=HPKCS12_PARSE_STATUS_UNSUPPORTED_VERSION;
        }
        return false;
    }
    uint8_t *auth_safe_der=NULL;
    size_t auth_safe_length=0;
    if(!hp_parse_content_info(&sequence,password,password_length,&auth_safe_der,&auth_safe_length))
    {
        return false;
    }
    if(sequence.offset<sequence.length)
    {
        hp_reader_t mac_data;
        if(!hp_read_sequence(&sequence,&mac_data))
        {
            memset(auth_safe_der,0,auth_safe_length);
            hfree(auth_safe_der);
            return false;
        }
        hp_mac_result_t mac_result=hp_verify_mac(&mac_data,password,password_length,auth_safe_der,auth_safe_length);
        if(mac_result==HP_MAC_RESULT_UNSUPPORTED_PBMAC1)
        {
            if(status!=NULL)
            {
                *status=HPKCS12_PARSE_STATUS_UNSUPPORTED_PBMAC1;
            }
            memset(auth_safe_der,0,auth_safe_length);
            hfree(auth_safe_der);
            return false;
        }
        if(mac_result!=HP_MAC_RESULT_OK)
        {
            memset(auth_safe_der,0,auth_safe_length);
            hfree(auth_safe_der);
            return false;
        }
    }
    if(sequence.offset!=sequence.length)
    {
        memset(auth_safe_der,0,auth_safe_length);
        hfree(auth_safe_der);
        return false;
    }
    hp_reader_t authenticated_safe;
    authenticated_safe.data=auth_safe_der;
    authenticated_safe.length=auth_safe_length;
    authenticated_safe.offset=0;
    hp_reader_t safe_list;
    bool certificate_overflow=false;
    bool ok=hp_read_sequence(&authenticated_safe,&safe_list) && (authenticated_safe.offset==authenticated_safe.length);
    while(ok && (safe_list.offset<safe_list.length))
    {
        uint8_t *safe_der=NULL;
        size_t safe_length=0;
        if(!hp_parse_content_info(&safe_list,password,password_length,&safe_der,&safe_length))
        {
            ok=false;
            break;
        }
        hp_reader_t safe_reader;
        safe_reader.data=safe_der;
        safe_reader.length=safe_length;
        safe_reader.offset=0;
        ok=hp_parse_safe_contents(&safe_reader,password,password_length,result,&certificate_overflow);
        memset(safe_der,0,safe_length);
        hfree(safe_der);
    }
    if(auth_safe_der!=NULL)
    {
        memset(auth_safe_der,0,auth_safe_length);
        hfree(auth_safe_der);
    }
    if(ok && (safe_list.offset!=safe_list.length))
    {
        ok=false;
    }
    if(ok && certificate_overflow)
    {
        if(status!=NULL)
        {
            *status=HPKCS12_PARSE_STATUS_TOO_MANY_CERTS;
            return false;
        }
        hpkcs12_result_free(result);
        return false;
    }
    if(!ok)
    {
        hpkcs12_result_free(result);
    }
    else if(status!=NULL)
    {
        *status=HPKCS12_PARSE_STATUS_OK;
    }
    return ok;
}

bool hpkcs12_parse(const uint8_t *pfx,size_t pfx_length,const uint8_t *password,size_t password_length,hpkcs12_result_t *result)
{
    return hpkcs12_parse_ex(pfx,pfx_length,password,password_length,result,NULL);
}

void hpkcs12_result_free(hpkcs12_result_t *result)
{
    if(result==NULL)
    {
        return;
    }
    if(result->key_der!=NULL)
    {
        memset(result->key_der,0,result->key_length);
        hfree(result->key_der);
    }
    for(size_t i=0; i<result->certificate_count; i++)
    {
        if(result->certificate_ders[i]!=NULL)
        {
            hfree(result->certificate_ders[i]);
        }
    }
    memset(result,0,sizeof(*result));
}
