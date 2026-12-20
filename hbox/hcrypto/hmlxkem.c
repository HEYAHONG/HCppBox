/***************************************************************
 * Name:      hmlxkem.c
 * Purpose:   实现混合KEM(EC/X448 + ML-KEM)接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hmlxkem.h"
#include "hmlkem.h"
#include "hecdsa.h"
#include "hsm2/hsm2.h"
#include "hx448.h"
#include "hx25519.h"
#include "hsecurezero.h"
#include "string.h"

#define HMLXKEM_MAX_EC_PUBLIC_KEY_BYTES   (97)
#define HMLXKEM_MAX_EC_PRIVATE_KEY_BYTES  (56)
#define HMLXKEM_MAX_MLKEM_PUBLIC_KEY_BYTES (1568)
#define HMLXKEM_MAX_MLKEM_SECRET_KEY_BYTES (3168)

typedef enum hmlxkem_ec_kind
{
    HMLXKEM_EC_SECP256R1 = 0,
    HMLXKEM_EC_SECP384R1,
    HMLXKEM_EC_X448,
    HMLXKEM_EC_X25519,
    HMLXKEM_EC_SM2,
} hmlxkem_ec_kind_t;

typedef struct hmlxkem_info
{
    size_t ec_public_key_bytes;
    size_t ec_private_key_bytes;
    size_t ec_shared_secret_bytes;
    size_t mlkem_public_key_bytes;
    size_t mlkem_secret_key_bytes;
    size_t mlkem_ciphertext_bytes;
    size_t mlkem_shared_secret_bytes;
    int ml_kem_variant;
    int ml_kem_slot;
    hmlxkem_ec_kind_t ec_kind;
} hmlxkem_info_t;

static const hmlxkem_info_t hmlxkem_info_table[]=
{
    /* HMLXKEM_SECP256R1_MLKEM512 */
    { 65, 32, 32, 800, 1632, 768, 32, 512, 1, HMLXKEM_EC_SECP256R1 },
    /* HMLXKEM_SECP256R1_MLKEM768 */
    { 65, 32, 32, 1184, 2400, 1088, 32, 768, 1, HMLXKEM_EC_SECP256R1 },
    /* HMLXKEM_SECP384R1_MLKEM1024 */
    { 97, 48, 48, 1568, 3168, 1568, 32, 1024, 1, HMLXKEM_EC_SECP384R1 },
    /* HMLXKEM_X448_MLKEM1024 */
    { 56, 56, 56, 1568, 3168, 1568, 32, 1024, 0, HMLXKEM_EC_X448 },
    /* HMLXKEM_CURVESM2_MLKEM768 */
    { 65, 32, 32, 1184, 2400, 1088, 32, 768, 1, HMLXKEM_EC_SM2 },
    /* HMLXKEM_X25519_MLKEM768 */
    { 32, 32, 32, 1184, 2400, 1088, 32, 768, 0, HMLXKEM_EC_X25519 },
    /* HMLXKEM_MLKEM512_X25519 */
    { 32, 32, 32, 800, 1632, 768, 32, 512, 0, HMLXKEM_EC_X25519 },
};

static const char *const hmlxkem_name_table[]=
{
    "SecP256r1MLKEM512",
    "SecP256r1MLKEM768",
    "SecP384r1MLKEM1024",
    "MLKEM1024X448",
    "curveSM2MLKEM768",
    "X25519MLKEM768",
    "MLKEM512X25519",
};

static const char hmlxkem_alias_x448_mlkem1024[]="X448MLKEM1024";

static const hmlxkem_info_t *hmlxkem_get_info(hmlxkem_algorithm_t algorithm)
{
    if((size_t)algorithm >= (sizeof(hmlxkem_info_table)/sizeof(hmlxkem_info_table[0])))
    {
        return NULL;
    }
    return &hmlxkem_info_table[algorithm];
}

const char *hmlxkem_algorithm_name(hmlxkem_algorithm_t algorithm)
{
    if(hmlxkem_get_info(algorithm)==NULL)
    {
        return NULL;
    }
    return hmlxkem_name_table[algorithm];
}

bool hmlxkem_algorithm_from_name(const char *name,hmlxkem_algorithm_t *algorithm)
{
    if((name==NULL) || (algorithm==NULL))
    {
        return false;
    }
    for(size_t i=0; i<(sizeof(hmlxkem_name_table)/sizeof(hmlxkem_name_table[0])); i++)
    {
        if(strcmp(name,hmlxkem_name_table[i])==0)
        {
            *algorithm=(hmlxkem_algorithm_t)i;
            return true;
        }
    }
    if(strcmp(name,hmlxkem_alias_x448_mlkem1024)==0)
    {
        *algorithm=HMLXKEM_X448_MLKEM1024;
        return true;
    }
    return false;
}

static size_t hmlxkem_public_key_size_of(const hmlxkem_info_t *info)
{
    return info->ec_public_key_bytes+info->mlkem_public_key_bytes;
}

static size_t hmlxkem_secret_key_size_of(const hmlxkem_info_t *info)
{
    return info->ec_private_key_bytes+info->mlkem_secret_key_bytes;
}

static size_t hmlxkem_ciphertext_size_of(const hmlxkem_info_t *info)
{
    return info->ec_public_key_bytes+info->mlkem_ciphertext_bytes;
}

static size_t hmlxkem_shared_secret_size_of(const hmlxkem_info_t *info)
{
    return info->ec_shared_secret_bytes+info->mlkem_shared_secret_bytes;
}

static bool hmlxkem_mlkem_keypair(const hmlxkem_info_t *info,uint8_t *public_key,uint8_t *secret_key)
{
    switch(info->ml_kem_variant)
    {
    case 512:
        return hmlkem512_keypair(public_key,secret_key);
    case 768:
        return hmlkem768_keypair(public_key,secret_key);
    case 1024:
        return hmlkem1024_keypair(public_key,secret_key);
    default:
        return false;
    }
}

static bool hmlxkem_mlkem_keypair_derand(const hmlxkem_info_t *info,uint8_t *public_key,uint8_t *secret_key,const uint8_t *coins)
{
    switch(info->ml_kem_variant)
    {
    case 512:
        return hmlkem512_keypair_derand(public_key,secret_key,coins);
    case 768:
        return hmlkem768_keypair_derand(public_key,secret_key,coins);
    case 1024:
        return hmlkem1024_keypair_derand(public_key,secret_key,coins);
    default:
        return false;
    }
}

static bool hmlxkem_mlkem_check_public_key(const hmlxkem_info_t *info,const uint8_t *public_key)
{
    switch(info->ml_kem_variant)
    {
    case 512:
        return hmlkem512_check_encapsulation_key(public_key);
    case 768:
        return hmlkem768_check_encapsulation_key(public_key);
    case 1024:
        return hmlkem1024_check_encapsulation_key(public_key);
    default:
        return false;
    }
}

static bool hmlxkem_mlkem_encaps(const hmlxkem_info_t *info,uint8_t *ciphertext,uint8_t *shared_secret,const uint8_t *public_key)
{
    switch(info->ml_kem_variant)
    {
    case 512:
        return hmlkem512_encaps(ciphertext,shared_secret,public_key);
    case 768:
        return hmlkem768_encaps(ciphertext,shared_secret,public_key);
    case 1024:
        return hmlkem1024_encaps(ciphertext,shared_secret,public_key);
    default:
        return false;
    }
}

static bool hmlxkem_mlkem_encaps_derand(const hmlxkem_info_t *info,uint8_t *ciphertext,uint8_t *shared_secret,const uint8_t *public_key,const uint8_t *coins)
{
    switch(info->ml_kem_variant)
    {
    case 512:
        return hmlkem512_encaps_derand(ciphertext,shared_secret,public_key,coins);
    case 768:
        return hmlkem768_encaps_derand(ciphertext,shared_secret,public_key,coins);
    case 1024:
        return hmlkem1024_encaps_derand(ciphertext,shared_secret,public_key,coins);
    default:
        return false;
    }
}

static bool hmlxkem_mlkem_decaps(const hmlxkem_info_t *info,uint8_t *shared_secret,const uint8_t *ciphertext,const uint8_t *secret_key)
{
    switch(info->ml_kem_variant)
    {
    case 512:
        return hmlkem512_decaps(shared_secret,ciphertext,secret_key);
    case 768:
        return hmlkem768_decaps(shared_secret,ciphertext,secret_key);
    case 1024:
        return hmlkem1024_decaps(shared_secret,ciphertext,secret_key);
    default:
        return false;
    }
}

static bool hmlxkem_p256_public_key_from_private(uint8_t *public_key,const uint8_t *private_key)
{
    hecdsa256_public_key_t compressed;
    hecdsa256_public_decompress_key_t point;
    bool ret=false;

    if(!hecdsa256_public_key_from_private(NULL,compressed,private_key))
    {
        goto end;
    }
    if(!hecdsa256_public_key_decompress(NULL,compressed,point))
    {
        goto end;
    }
    public_key[0]=0x04;
    memcpy(public_key+1,point,sizeof(point));
    ret=true;
end:
    hsecure_zero(compressed,sizeof(compressed));
    hsecure_zero(point,sizeof(point));
    return ret;
}

static bool hmlxkem_p256_shared_secret(uint8_t *shared_secret,const uint8_t *peer_public_key,const uint8_t *private_key)
{
    hecdsa256_public_key_t compressed;
    hecdsa256_public_decompress_key_t point;
    bool ret=false;

    if(peer_public_key[0]!=0x04)
    {
        return false;
    }
    compressed[0]=0x02|(peer_public_key[1+HECDSA256_BYTES*2-1]&0x01);
    memcpy(compressed+1,peer_public_key+1,HECDSA256_BYTES);
    if(!hecdsa256_public_key_decompress(NULL,compressed,point))
    {
        goto end;
    }
    /*
     * 校验未压缩公钥的y坐标与x坐标对应,避免仅依赖奇偶位。
     */
    if(memcmp(point,peer_public_key+1,sizeof(point))!=0)
    {
        goto end;
    }
    ret=(hecdsa256_ecdh256_keygen(NULL,compressed,private_key,shared_secret)!=0);
end:
    hsecure_zero(compressed,sizeof(compressed));
    hsecure_zero(point,sizeof(point));
    if(!ret)
    {
        hsecure_zero(shared_secret,HECDSA256_SHARED_KEY_SIZE);
    }
    return ret;
}

static bool hmlxkem_p384_public_key_from_private(uint8_t *public_key,const uint8_t *private_key)
{
    hecdsa384_public_key_t compressed;
    hecdsa384_public_decompress_key_t point;
    bool ret=false;

    if(!hecdsa384_public_key_from_private(NULL,compressed,private_key))
    {
        goto end;
    }
    if(!hecdsa384_public_key_decompress(NULL,compressed,point))
    {
        goto end;
    }
    public_key[0]=0x04;
    memcpy(public_key+1,point,sizeof(point));
    ret=true;
end:
    hsecure_zero(compressed,sizeof(compressed));
    hsecure_zero(point,sizeof(point));
    return ret;
}

static bool hmlxkem_p384_shared_secret(uint8_t *shared_secret,const uint8_t *peer_public_key,const uint8_t *private_key)
{
    hecdsa384_public_key_t compressed;
    hecdsa384_public_decompress_key_t point;
    bool ret=false;

    if(peer_public_key[0]!=0x04)
    {
        return false;
    }
    compressed[0]=0x02|(peer_public_key[1+HECDSA384_BYTES*2-1]&0x01);
    memcpy(compressed+1,peer_public_key+1,HECDSA384_BYTES);
    if(!hecdsa384_public_key_decompress(NULL,compressed,point))
    {
        goto end;
    }
    if(memcmp(point,peer_public_key+1,sizeof(point))!=0)
    {
        goto end;
    }
    ret=(hecdsa384_ecdh256_keygen(NULL,compressed,private_key,shared_secret)!=0);
end:
    hsecure_zero(compressed,sizeof(compressed));
    hsecure_zero(point,sizeof(point));
    if(!ret)
    {
        hsecure_zero(shared_secret,HECDSA384_SHARED_KEY_SIZE);
    }
    return ret;
}

static bool hmlxkem_sm2_public_key_from_private(uint8_t *public_key,const uint8_t *private_key)
{
    return (hsm2_public_key_from_private(NULL,public_key,private_key)!=0);
}

static bool hmlxkem_sm2_shared_secret(uint8_t *shared_secret,const uint8_t *peer_public_key,const uint8_t *private_key)
{
    if(peer_public_key[0]!=0x04)
    {
        return false;
    }
    return (hsm2_ecdh_keygen(NULL,peer_public_key,private_key,shared_secret)!=0);
}

static bool hmlxkem_x448_public_key_from_private(uint8_t *public_key,const uint8_t *private_key)
{
    static const uint8_t base_point[HX448_BYTES]={5};
    hx448_scalarmult(public_key,private_key,base_point);
    return true;
}

static bool hmlxkem_x25519_public_key_from_private(uint8_t *public_key,const uint8_t *private_key)
{
    static const uint8_t base_point[HX25519_BYTES]= {9};
    hx25519_scalarmult(public_key,private_key,base_point);
    return true;
}

static bool hmlxkem_x25519_shared_secret(uint8_t *shared_secret,const uint8_t *peer_public_key,const uint8_t *private_key)
{
    uint8_t zero_point[HX25519_BYTES];
    bool ret=true;

    memset(zero_point,0,sizeof(zero_point));
    hx25519_scalarmult(shared_secret,private_key,peer_public_key);
    /*
     * RFC 7748要求拒绝全零共享密钥。
     */
    if(memcmp(shared_secret,zero_point,sizeof(zero_point))==0)
    {
        hsecure_zero(shared_secret,HX25519_BYTES);
        ret=false;
    }
    return ret;
}

static bool hmlxkem_x448_shared_secret(uint8_t *shared_secret,const uint8_t *peer_public_key,const uint8_t *private_key)
{
    uint8_t zero_point[HX448_BYTES];
    bool ret=true;

    memset(zero_point,0,sizeof(zero_point));
    hx448_scalarmult(shared_secret,private_key,peer_public_key);
    /*
     * RFC 7748要求拒绝全零共享密钥。
     */
    if(memcmp(shared_secret,zero_point,sizeof(zero_point))==0)
    {
        hsecure_zero(shared_secret,HX448_BYTES);
        ret=false;
    }
    return ret;
}

static bool hmlxkem_ec_public_key_from_private(const hmlxkem_info_t *info,uint8_t *public_key,const uint8_t *private_key)
{
    switch(info->ec_kind)
    {
    case HMLXKEM_EC_SECP256R1:
        return hmlxkem_p256_public_key_from_private(public_key,private_key);
    case HMLXKEM_EC_SECP384R1:
        return hmlxkem_p384_public_key_from_private(public_key,private_key);
    case HMLXKEM_EC_X448:
        return hmlxkem_x448_public_key_from_private(public_key,private_key);
    case HMLXKEM_EC_X25519:
        return hmlxkem_x25519_public_key_from_private(public_key,private_key);
    case HMLXKEM_EC_SM2:
        return hmlxkem_sm2_public_key_from_private(public_key,private_key);
    default:
        return false;
    }
}

static bool hmlxkem_ec_shared_secret(const hmlxkem_info_t *info,uint8_t *shared_secret,const uint8_t *peer_public_key,const uint8_t *private_key)
{
    switch(info->ec_kind)
    {
    case HMLXKEM_EC_SECP256R1:
        return hmlxkem_p256_shared_secret(shared_secret,peer_public_key,private_key);
    case HMLXKEM_EC_SECP384R1:
        return hmlxkem_p384_shared_secret(shared_secret,peer_public_key,private_key);
    case HMLXKEM_EC_X448:
        return hmlxkem_x448_shared_secret(shared_secret,peer_public_key,private_key);
    case HMLXKEM_EC_X25519:
        return hmlxkem_x25519_shared_secret(shared_secret,peer_public_key,private_key);
    case HMLXKEM_EC_SM2:
        return hmlxkem_sm2_shared_secret(shared_secret,peer_public_key,private_key);
    default:
        return false;
    }
}

static bool hmlxkem_ec_keypair(const hmlxkem_info_t *info,uint8_t *public_key,uint8_t *private_key)
{
    switch(info->ec_kind)
    {
    case HMLXKEM_EC_SECP256R1:
    {
        hecdsa256_public_key_t compressed;
        bool ret=hecdsa256_keygen(NULL,compressed,private_key)!=0;
        if(ret)
        {
            ret=hmlxkem_p256_public_key_from_private(public_key,private_key);
        }
        hsecure_zero(compressed,sizeof(compressed));
        return ret;
    }
    case HMLXKEM_EC_SECP384R1:
    {
        hecdsa384_public_key_t compressed;
        bool ret=hecdsa384_keygen(NULL,compressed,private_key)!=0;
        if(ret)
        {
            ret=hmlxkem_p384_public_key_from_private(public_key,private_key);
        }
        hsecure_zero(compressed,sizeof(compressed));
        return ret;
    }
    case HMLXKEM_EC_X448:
        return hx448_keygen(public_key,private_key);
    case HMLXKEM_EC_X25519:
        return hx25519_keygen(public_key,private_key);
    case HMLXKEM_EC_SM2:
        return hsm2_keygen(NULL,public_key,private_key)!=0;
    default:
        return false;
    }
}

/*
 * 公钥/私钥/密文/共享密钥的分量顺序由OpenSSL的ml_kem_slot决定：
 * ml_kem_slot为1时EC分量在前,为0时ML-KEM分量在前。
 */
static void hmlxkem_store_keypair(const hmlxkem_info_t *info,uint8_t *public_key,uint8_t *secret_key,const uint8_t *ec_public_key,const uint8_t *ec_private_key,const uint8_t *mlkem_public_key,const uint8_t *mlkem_secret_key)
{
    if(info->ml_kem_slot==1)
    {
        memcpy(public_key,ec_public_key,info->ec_public_key_bytes);
        memcpy(public_key+info->ec_public_key_bytes,mlkem_public_key,info->mlkem_public_key_bytes);
        memcpy(secret_key,ec_private_key,info->ec_private_key_bytes);
        memcpy(secret_key+info->ec_private_key_bytes,mlkem_secret_key,info->mlkem_secret_key_bytes);
    }
    else
    {
        memcpy(public_key,mlkem_public_key,info->mlkem_public_key_bytes);
        memcpy(public_key+info->mlkem_public_key_bytes,ec_public_key,info->ec_public_key_bytes);
        memcpy(secret_key,mlkem_secret_key,info->mlkem_secret_key_bytes);
        memcpy(secret_key+info->mlkem_secret_key_bytes,ec_private_key,info->ec_private_key_bytes);
    }
}

static void hmlxkem_load_public_key(const hmlxkem_info_t *info,const uint8_t *public_key,const uint8_t **ec_public_key,const uint8_t **mlkem_public_key)
{
    if(info->ml_kem_slot==1)
    {
        *ec_public_key=public_key;
        *mlkem_public_key=public_key+info->ec_public_key_bytes;
    }
    else
    {
        *mlkem_public_key=public_key;
        *ec_public_key=public_key+info->mlkem_public_key_bytes;
    }
}

static void hmlxkem_load_secret_key(const hmlxkem_info_t *info,const uint8_t *secret_key,const uint8_t **ec_private_key,const uint8_t **mlkem_secret_key)
{
    if(info->ml_kem_slot==1)
    {
        *ec_private_key=secret_key;
        *mlkem_secret_key=secret_key+info->ec_private_key_bytes;
    }
    else
    {
        *mlkem_secret_key=secret_key;
        *ec_private_key=secret_key+info->mlkem_secret_key_bytes;
    }
}

static void hmlxkem_store_encapsulation(const hmlxkem_info_t *info,uint8_t *ciphertext,uint8_t *shared_secret,const uint8_t *ec_public_key,const uint8_t *ec_shared_secret,const uint8_t *mlkem_ciphertext,const uint8_t *mlkem_shared_secret)
{
    if(info->ml_kem_slot==1)
    {
        memcpy(ciphertext,ec_public_key,info->ec_public_key_bytes);
        memcpy(ciphertext+info->ec_public_key_bytes,mlkem_ciphertext,info->mlkem_ciphertext_bytes);
        memcpy(shared_secret,ec_shared_secret,info->ec_shared_secret_bytes);
        memcpy(shared_secret+info->ec_shared_secret_bytes,mlkem_shared_secret,info->mlkem_shared_secret_bytes);
    }
    else
    {
        memcpy(ciphertext,mlkem_ciphertext,info->mlkem_ciphertext_bytes);
        memcpy(ciphertext+info->mlkem_ciphertext_bytes,ec_public_key,info->ec_public_key_bytes);
        memcpy(shared_secret,mlkem_shared_secret,info->mlkem_shared_secret_bytes);
        memcpy(shared_secret+info->mlkem_shared_secret_bytes,ec_shared_secret,info->ec_shared_secret_bytes);
    }
}

size_t hmlxkem_public_key_size(hmlxkem_algorithm_t algorithm)
{
    const hmlxkem_info_t *info=hmlxkem_get_info(algorithm);
    if(info==NULL)
    {
        return 0;
    }
    return hmlxkem_public_key_size_of(info);
}

size_t hmlxkem_secret_key_size(hmlxkem_algorithm_t algorithm)
{
    const hmlxkem_info_t *info=hmlxkem_get_info(algorithm);
    if(info==NULL)
    {
        return 0;
    }
    return hmlxkem_secret_key_size_of(info);
}

size_t hmlxkem_ciphertext_size(hmlxkem_algorithm_t algorithm)
{
    const hmlxkem_info_t *info=hmlxkem_get_info(algorithm);
    if(info==NULL)
    {
        return 0;
    }
    return hmlxkem_ciphertext_size_of(info);
}

size_t hmlxkem_shared_secret_size(hmlxkem_algorithm_t algorithm)
{
    const hmlxkem_info_t *info=hmlxkem_get_info(algorithm);
    if(info==NULL)
    {
        return 0;
    }
    return hmlxkem_shared_secret_size_of(info);
}

size_t hmlxkem_mlkem_keypair_coins_size(hmlxkem_algorithm_t algorithm)
{
    const hmlxkem_info_t *info=hmlxkem_get_info(algorithm);
    if(info==NULL)
    {
        return 0;
    }
    return (info->ml_kem_variant==512?HMLKEM512_KEYPAIR_COINS_BYTES:(info->ml_kem_variant==768?HMLKEM768_KEYPAIR_COINS_BYTES:HMLKEM1024_KEYPAIR_COINS_BYTES));
}

size_t hmlxkem_ec_private_key_size(hmlxkem_algorithm_t algorithm)
{
    const hmlxkem_info_t *info=hmlxkem_get_info(algorithm);
    if(info==NULL)
    {
        return 0;
    }
    return info->ec_private_key_bytes;
}

bool hmlxkem_keypair_derand(hmlxkem_algorithm_t algorithm,uint8_t *public_key,uint8_t *secret_key,const uint8_t *mlkem_coins,const uint8_t *ec_private_key)
{
    const hmlxkem_info_t *info=hmlxkem_get_info(algorithm);
    uint8_t ec_public_key[HMLXKEM_MAX_EC_PUBLIC_KEY_BYTES];
    uint8_t ec_private_key_buffer[HMLXKEM_MAX_EC_PRIVATE_KEY_BYTES];
    uint8_t mlkem_public_key[HMLXKEM_MAX_MLKEM_PUBLIC_KEY_BYTES];
    uint8_t mlkem_secret_key[HMLXKEM_MAX_MLKEM_SECRET_KEY_BYTES];
    bool ret=false;

    if((info==NULL) || (public_key==NULL) || (secret_key==NULL) || (mlkem_coins==NULL) || (ec_private_key==NULL))
    {
        return false;
    }
    memcpy(ec_private_key_buffer,ec_private_key,info->ec_private_key_bytes);
    if(!hmlxkem_ec_public_key_from_private(info,ec_public_key,ec_private_key_buffer))
    {
        goto end;
    }
    if(!hmlxkem_mlkem_keypair_derand(info,mlkem_public_key,mlkem_secret_key,mlkem_coins))
    {
        goto end;
    }
    hmlxkem_store_keypair(info,public_key,secret_key,ec_public_key,ec_private_key_buffer,mlkem_public_key,mlkem_secret_key);
    ret=true;
end:
    hsecure_zero(ec_private_key_buffer,sizeof(ec_private_key_buffer));
    hsecure_zero(mlkem_secret_key,sizeof(mlkem_secret_key));
    if(!ret)
    {
        hsecure_zero(public_key,hmlxkem_public_key_size(algorithm));
        hsecure_zero(secret_key,hmlxkem_secret_key_size(algorithm));
    }
    return ret;
}

bool hmlxkem_keypair(hmlxkem_algorithm_t algorithm,uint8_t *public_key,uint8_t *secret_key)
{
    const hmlxkem_info_t *info=hmlxkem_get_info(algorithm);
    uint8_t ec_public_key[HMLXKEM_MAX_EC_PUBLIC_KEY_BYTES];
    uint8_t ec_private_key[HMLXKEM_MAX_EC_PRIVATE_KEY_BYTES];
    uint8_t mlkem_public_key[HMLXKEM_MAX_MLKEM_PUBLIC_KEY_BYTES];
    uint8_t mlkem_secret_key[HMLXKEM_MAX_MLKEM_SECRET_KEY_BYTES];
    bool ret=false;

    if((info==NULL) || (public_key==NULL) || (secret_key==NULL))
    {
        return false;
    }
    if(!hmlxkem_ec_keypair(info,ec_public_key,ec_private_key))
    {
        goto end;
    }
    if(!hmlxkem_mlkem_keypair(info,mlkem_public_key,mlkem_secret_key))
    {
        goto end;
    }
    hmlxkem_store_keypair(info,public_key,secret_key,ec_public_key,ec_private_key,mlkem_public_key,mlkem_secret_key);
    ret=true;
end:
    hsecure_zero(ec_private_key,sizeof(ec_private_key));
    hsecure_zero(mlkem_secret_key,sizeof(mlkem_secret_key));
    if(!ret)
    {
        hsecure_zero(public_key,hmlxkem_public_key_size(algorithm));
        hsecure_zero(secret_key,hmlxkem_secret_key_size(algorithm));
    }
    return ret;
}

static bool hmlxkem_encaps_internal(const hmlxkem_info_t *info,uint8_t *ciphertext,uint8_t *shared_secret,const uint8_t *public_key,const uint8_t *mlkem_coins,const uint8_t *ec_private_key)
{
    const uint8_t *ec_public_key=NULL;
    const uint8_t *mlkem_public_key=NULL;
    uint8_t ec_ephemeral_public_key[HMLXKEM_MAX_EC_PUBLIC_KEY_BYTES];
    uint8_t ec_ephemeral_private_key[HMLXKEM_MAX_EC_PRIVATE_KEY_BYTES];
    uint8_t ec_shared_secret[HMLXKEM_MAX_EC_PRIVATE_KEY_BYTES];
    uint8_t mlkem_ciphertext[HMLXKEM_MAX_MLKEM_PUBLIC_KEY_BYTES];
    uint8_t mlkem_shared_secret[HMLKEM1024_SHARED_SECRET_BYTES];
    bool ret=false;

    hmlxkem_load_public_key(info,public_key,&ec_public_key,&mlkem_public_key);
    if(!hmlxkem_mlkem_check_public_key(info,mlkem_public_key))
    {
        goto end;
    }
    if(ec_private_key==NULL)
    {
        if(!hmlxkem_ec_keypair(info,ec_ephemeral_public_key,ec_ephemeral_private_key))
        {
            goto end;
        }
    }
    else
    {
        memcpy(ec_ephemeral_private_key,ec_private_key,info->ec_private_key_bytes);
        if(!hmlxkem_ec_public_key_from_private(info,ec_ephemeral_public_key,ec_ephemeral_private_key))
        {
            goto end;
        }
    }
    if(mlkem_coins==NULL)
    {
        ret=hmlxkem_mlkem_encaps(info,mlkem_ciphertext,mlkem_shared_secret,mlkem_public_key);
    }
    else
    {
        ret=hmlxkem_mlkem_encaps_derand(info,mlkem_ciphertext,mlkem_shared_secret,mlkem_public_key,mlkem_coins);
    }
    if(!ret)
    {
        goto end;
    }
    if(!hmlxkem_ec_shared_secret(info,ec_shared_secret,ec_public_key,ec_ephemeral_private_key))
    {
        ret=false;
        goto end;
    }
    hmlxkem_store_encapsulation(info,ciphertext,shared_secret,ec_ephemeral_public_key,ec_shared_secret,mlkem_ciphertext,mlkem_shared_secret);
    ret=true;
end:
    hsecure_zero(ec_ephemeral_private_key,sizeof(ec_ephemeral_private_key));
    hsecure_zero(ec_shared_secret,sizeof(ec_shared_secret));
    hsecure_zero(mlkem_shared_secret,sizeof(mlkem_shared_secret));
    if(!ret)
    {
        hsecure_zero(ciphertext,hmlxkem_ciphertext_size_of(info));
        hsecure_zero(shared_secret,hmlxkem_shared_secret_size_of(info));
    }
    return ret;
}

bool hmlxkem_encaps(hmlxkem_algorithm_t algorithm,uint8_t *ciphertext,uint8_t *shared_secret,const uint8_t *public_key)
{
    const hmlxkem_info_t *info=hmlxkem_get_info(algorithm);
    if((info==NULL) || (ciphertext==NULL) || (shared_secret==NULL) || (public_key==NULL))
    {
        return false;
    }
    return hmlxkem_encaps_internal(info,ciphertext,shared_secret,public_key,NULL,NULL);
}

bool hmlxkem_encaps_derand(hmlxkem_algorithm_t algorithm,uint8_t *ciphertext,uint8_t *shared_secret,const uint8_t *public_key,const uint8_t *mlkem_coins,const uint8_t *ec_private_key)
{
    const hmlxkem_info_t *info=hmlxkem_get_info(algorithm);
    if((info==NULL) || (ciphertext==NULL) || (shared_secret==NULL) || (public_key==NULL) || (mlkem_coins==NULL) || (ec_private_key==NULL))
    {
        return false;
    }
    return hmlxkem_encaps_internal(info,ciphertext,shared_secret,public_key,mlkem_coins,ec_private_key);
}

bool hmlxkem_decaps(hmlxkem_algorithm_t algorithm,uint8_t *shared_secret,const uint8_t *ciphertext,const uint8_t *secret_key)
{
    const hmlxkem_info_t *info=hmlxkem_get_info(algorithm);
    const uint8_t *ec_public_key=NULL;
    const uint8_t *ec_private_key=NULL;
    const uint8_t *mlkem_ciphertext=NULL;
    const uint8_t *mlkem_secret_key=NULL;
    uint8_t ec_shared_secret[HMLXKEM_MAX_EC_PRIVATE_KEY_BYTES];
    uint8_t mlkem_shared_secret[HMLKEM1024_SHARED_SECRET_BYTES];
    bool ret=false;

    if((info==NULL) || (shared_secret==NULL) || (ciphertext==NULL) || (secret_key==NULL))
    {
        return false;
    }
    hmlxkem_load_secret_key(info,secret_key,&ec_private_key,&mlkem_secret_key);
    if(info->ml_kem_slot==1)
    {
        ec_public_key=ciphertext;
        mlkem_ciphertext=ciphertext+info->ec_public_key_bytes;
    }
    else
    {
        mlkem_ciphertext=ciphertext;
        ec_public_key=ciphertext+info->mlkem_ciphertext_bytes;
    }
    if(!hmlxkem_mlkem_decaps(info,mlkem_shared_secret,mlkem_ciphertext,mlkem_secret_key))
    {
        goto end;
    }
    if(!hmlxkem_ec_shared_secret(info,ec_shared_secret,ec_public_key,ec_private_key))
    {
        goto end;
    }
    if(info->ml_kem_slot==1)
    {
        memcpy(shared_secret,ec_shared_secret,info->ec_shared_secret_bytes);
        memcpy(shared_secret+info->ec_shared_secret_bytes,mlkem_shared_secret,info->mlkem_shared_secret_bytes);
    }
    else
    {
        memcpy(shared_secret,mlkem_shared_secret,info->mlkem_shared_secret_bytes);
        memcpy(shared_secret+info->mlkem_shared_secret_bytes,ec_shared_secret,info->ec_shared_secret_bytes);
    }
    ret=true;
end:
    hsecure_zero(ec_shared_secret,sizeof(ec_shared_secret));
    hsecure_zero(mlkem_shared_secret,sizeof(mlkem_shared_secret));
    if(!ret)
    {
        hsecure_zero(shared_secret,hmlxkem_shared_secret_size_of(info));
    }
    return ret;
}
