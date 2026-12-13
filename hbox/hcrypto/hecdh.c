/***************************************************************
 * Name:      hecdh.c
 * Purpose:   实现ECDH KEM接口(NIST素域曲线)
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-13
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hecdh.h"
#include "hecdsa.h"
#include "hsecurezero.h"
#include "string.h"

/*
 * ECDH KEM
 *
 * 公钥与密文均为SEC1未压缩编码0x04||X||Y,共享密钥为ECDH结果的X坐标。
 * 封装方生成临时密钥对,密文为临时公钥;解封装方校验密文点后计算共享密钥。
 */

size_t hecdh_kem_private_key_size(hecdh_kem_curve_t curve)
{
    switch(curve)
    {
    case HECDH_KEM_SECP256R1:
        return HECDSA256_PRIVATE_KEY_SIZE;
    case HECDH_KEM_SECP384R1:
        return HECDSA384_PRIVATE_KEY_SIZE;
    case HECDH_KEM_SECP521R1:
        return HECDSA521_PRIVATE_KEY_SIZE;
    default:
        break;
    }
    return 0;
}

size_t hecdh_kem_public_key_size(hecdh_kem_curve_t curve)
{
    switch(curve)
    {
    case HECDH_KEM_SECP256R1:
        return HECDSA256_PUBLIC_DECOMPRESS_KEY_SIZE+1;
    case HECDH_KEM_SECP384R1:
        return HECDSA384_PUBLIC_DECOMPRESS_KEY_SIZE+1;
    case HECDH_KEM_SECP521R1:
        return HECDSA521_PUBLIC_DECOMPRESS_KEY_SIZE+1;
    default:
        break;
    }
    return 0;
}

size_t hecdh_kem_shared_secret_size(hecdh_kem_curve_t curve)
{
    return hecdh_kem_private_key_size(curve);
}

/*
 * 将SEC1未压缩公钥压缩为0x02/0x03||X,并校验该点位于曲线上。
 * 通过解压后比较X/Y坐标,可同时验证X、Y取值范围与曲线方程。
 */
#define HECDH_KEM_VALIDATE(bits) \
static bool hecdh_kem_validate_##bits(const uint8_t *public_key,size_t public_key_length,uint8_t *compressed) \
{ \
    if((public_key==NULL) || (compressed==NULL) || (public_key_length!=(HECDSA##bits##_PUBLIC_DECOMPRESS_KEY_SIZE+1)) || (public_key[0]!=0x04)) \
    { \
        return false; \
    } \
    hecdsa##bits##_public_decompress_key_t decompressed; \
    compressed[0]=(uint8_t)(0x02u|(public_key[HECDSA##bits##_PUBLIC_DECOMPRESS_KEY_SIZE]&0x01u)); \
    memcpy(compressed+1,public_key+1,HECDSA##bits##_BYTES); \
    if(!hecdsa##bits##_public_key_decompress(&hecdsa##bits##_curve_secp##bits##r1,compressed,decompressed)) \
    { \
        hsecure_zero(decompressed,sizeof(decompressed)); \
        return false; \
    } \
    bool ok=(memcmp(decompressed,public_key+1,HECDSA##bits##_PUBLIC_DECOMPRESS_KEY_SIZE)==0); \
    hsecure_zero(decompressed,sizeof(decompressed)); \
    return ok; \
} \
static bool hecdh_kem_keygen_##bits(uint8_t *public_key,size_t *public_key_length,uint8_t *private_key,size_t *private_key_length) \
{ \
    if((public_key==NULL) || (public_key_length==NULL) || (private_key==NULL) || (private_key_length==NULL)) \
    { \
        return false; \
    } \
    size_t public_key_size=HECDSA##bits##_PUBLIC_DECOMPRESS_KEY_SIZE+1; \
    size_t private_key_size=HECDSA##bits##_PRIVATE_KEY_SIZE; \
    if((*public_key_length<public_key_size) || (*private_key_length<private_key_size)) \
    { \
        return false; \
    } \
    hecdsa##bits##_public_key_t compressed_public_key; \
    hecdsa##bits##_private_key_t private; \
    hecdsa##bits##_public_decompress_key_t decompressed; \
    bool ok=false; \
    if(hecdsa##bits##_keygen(&hecdsa##bits##_curve_secp##bits##r1,compressed_public_key,private) \
            && hecdsa##bits##_public_key_decompress(&hecdsa##bits##_curve_secp##bits##r1,compressed_public_key,decompressed)) \
    { \
        public_key[0]=0x04; \
        memcpy(public_key+1,decompressed,HECDSA##bits##_PUBLIC_DECOMPRESS_KEY_SIZE); \
        memcpy(private_key,private,HECDSA##bits##_PRIVATE_KEY_SIZE); \
        *public_key_length=public_key_size; \
        *private_key_length=private_key_size; \
        ok=true; \
    } \
    else \
    { \
        hsecure_zero(public_key,*public_key_length); \
        hsecure_zero(private_key,*private_key_length); \
        *public_key_length=0; \
        *private_key_length=0; \
    } \
    hsecure_zero(compressed_public_key,sizeof(compressed_public_key)); \
    hsecure_zero(private,sizeof(private)); \
    hsecure_zero(decompressed,sizeof(decompressed)); \
    return ok; \
} \
static bool hecdh_kem_encapsulate_##bits(const uint8_t *recipient_public_key,size_t recipient_public_key_length,uint8_t *ciphertext,size_t *ciphertext_length,uint8_t *shared_secret,size_t *shared_secret_length) \
{ \
    if((recipient_public_key==NULL) || (ciphertext==NULL) || (ciphertext_length==NULL) || (shared_secret==NULL) || (shared_secret_length==NULL)) \
    { \
        return false; \
    } \
    size_t ciphertext_size=HECDSA##bits##_PUBLIC_DECOMPRESS_KEY_SIZE+1; \
    size_t shared_secret_size=HECDSA##bits##_SHARED_KEY_SIZE; \
    if((*ciphertext_length<ciphertext_size) || (*shared_secret_length<shared_secret_size)) \
    { \
        return false; \
    } \
    size_t ciphertext_capacity=*ciphertext_length; \
    size_t shared_secret_capacity=*shared_secret_length; \
    uint8_t recipient_compressed[HECDSA##bits##_BYTES+1]; \
    hecdsa##bits##_public_key_t ephemeral_public_key; \
    hecdsa##bits##_private_key_t ephemeral_private_key; \
    hecdsa##bits##_public_decompress_key_t ephemeral_decompressed; \
    hecdsa##bits##_shared_key_t secret; \
    bool ok=false; \
    if(hecdh_kem_validate_##bits(recipient_public_key,recipient_public_key_length,recipient_compressed) \
            && hecdsa##bits##_keygen(&hecdsa##bits##_curve_secp##bits##r1,ephemeral_public_key,ephemeral_private_key) \
            && hecdsa##bits##_public_key_decompress(&hecdsa##bits##_curve_secp##bits##r1,ephemeral_public_key,ephemeral_decompressed) \
            && hecdsa##bits##_ecdh256_keygen(&hecdsa##bits##_curve_secp##bits##r1,recipient_compressed,ephemeral_private_key,secret)) \
    { \
        ciphertext[0]=0x04; \
        memcpy(ciphertext+1,ephemeral_decompressed,HECDSA##bits##_PUBLIC_DECOMPRESS_KEY_SIZE); \
        memcpy(shared_secret,secret,HECDSA##bits##_SHARED_KEY_SIZE); \
        *ciphertext_length=ciphertext_size; \
        *shared_secret_length=shared_secret_size; \
        ok=true; \
    } \
    else \
    { \
        hsecure_zero(ciphertext,ciphertext_capacity); \
        hsecure_zero(shared_secret,shared_secret_capacity); \
        *ciphertext_length=0; \
        *shared_secret_length=0; \
    } \
    hsecure_zero(recipient_compressed,sizeof(recipient_compressed)); \
    hsecure_zero(ephemeral_public_key,sizeof(ephemeral_public_key)); \
    hsecure_zero(ephemeral_private_key,sizeof(ephemeral_private_key)); \
    hsecure_zero(ephemeral_decompressed,sizeof(ephemeral_decompressed)); \
    hsecure_zero(secret,sizeof(secret)); \
    return ok; \
} \
static bool hecdh_kem_decapsulate_##bits(const uint8_t *private_key,size_t private_key_length,const uint8_t *ciphertext,size_t ciphertext_length,uint8_t *shared_secret,size_t *shared_secret_length) \
{ \
    if((private_key==NULL) || (ciphertext==NULL) || (shared_secret==NULL) || (shared_secret_length==NULL) \
            || (private_key_length!=HECDSA##bits##_PRIVATE_KEY_SIZE)) \
    { \
        return false; \
    } \
    size_t shared_secret_size=HECDSA##bits##_SHARED_KEY_SIZE; \
    if(*shared_secret_length<shared_secret_size) \
    { \
        return false; \
    } \
    size_t shared_secret_capacity=*shared_secret_length; \
    uint8_t ciphertext_compressed[HECDSA##bits##_BYTES+1]; \
    hecdsa##bits##_shared_key_t secret; \
    bool ok=false; \
    if(hecdh_kem_validate_##bits(ciphertext,ciphertext_length,ciphertext_compressed) \
            && hecdsa##bits##_ecdh256_keygen(&hecdsa##bits##_curve_secp##bits##r1,ciphertext_compressed,private_key,secret)) \
    { \
        memcpy(shared_secret,secret,HECDSA##bits##_SHARED_KEY_SIZE); \
        *shared_secret_length=shared_secret_size; \
        ok=true; \
    } \
    else \
    { \
        hsecure_zero(shared_secret,shared_secret_capacity); \
        *shared_secret_length=0; \
    } \
    hsecure_zero(ciphertext_compressed,sizeof(ciphertext_compressed)); \
    hsecure_zero(secret,sizeof(secret)); \
    return ok; \
}

HECDH_KEM_VALIDATE(256)
HECDH_KEM_VALIDATE(384)
HECDH_KEM_VALIDATE(521)

bool hecdh_kem_keygen(hecdh_kem_curve_t curve,uint8_t *public_key,size_t *public_key_length,uint8_t *private_key,size_t *private_key_length)
{
    switch(curve)
    {
    case HECDH_KEM_SECP256R1:
        return hecdh_kem_keygen_256(public_key,public_key_length,private_key,private_key_length);
    case HECDH_KEM_SECP384R1:
        return hecdh_kem_keygen_384(public_key,public_key_length,private_key,private_key_length);
    case HECDH_KEM_SECP521R1:
        return hecdh_kem_keygen_521(public_key,public_key_length,private_key,private_key_length);
    default:
        break;
    }
    return false;
}

bool hecdh_kem_encapsulate(hecdh_kem_curve_t curve,const uint8_t *recipient_public_key,size_t recipient_public_key_length,uint8_t *ciphertext,size_t *ciphertext_length,uint8_t *shared_secret,size_t *shared_secret_length)
{
    switch(curve)
    {
    case HECDH_KEM_SECP256R1:
        return hecdh_kem_encapsulate_256(recipient_public_key,recipient_public_key_length,ciphertext,ciphertext_length,shared_secret,shared_secret_length);
    case HECDH_KEM_SECP384R1:
        return hecdh_kem_encapsulate_384(recipient_public_key,recipient_public_key_length,ciphertext,ciphertext_length,shared_secret,shared_secret_length);
    case HECDH_KEM_SECP521R1:
        return hecdh_kem_encapsulate_521(recipient_public_key,recipient_public_key_length,ciphertext,ciphertext_length,shared_secret,shared_secret_length);
    default:
        break;
    }
    return false;
}

bool hecdh_kem_decapsulate(hecdh_kem_curve_t curve,const uint8_t *private_key,size_t private_key_length,const uint8_t *ciphertext,size_t ciphertext_length,uint8_t *shared_secret,size_t *shared_secret_length)
{
    switch(curve)
    {
    case HECDH_KEM_SECP256R1:
        return hecdh_kem_decapsulate_256(private_key,private_key_length,ciphertext,ciphertext_length,shared_secret,shared_secret_length);
    case HECDH_KEM_SECP384R1:
        return hecdh_kem_decapsulate_384(private_key,private_key_length,ciphertext,ciphertext_length,shared_secret,shared_secret_length);
    case HECDH_KEM_SECP521R1:
        return hecdh_kem_decapsulate_521(private_key,private_key_length,ciphertext,ciphertext_length,shared_secret,shared_secret_length);
    default:
        break;
    }
    return false;
}
