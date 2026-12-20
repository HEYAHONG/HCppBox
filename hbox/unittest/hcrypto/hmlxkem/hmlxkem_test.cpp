/*
 * hbox 单元测试
 * 测试混合KEM(EC/X448 + ML-KEM)的密钥生成、封装与解封装。
 *
 * 测试向量由OpenSSL 4.2.0-dev生成，分量顺序与
 * providers/implementations/kem/mlx_kem.c一致。
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "hbox.h"
#include "hmlxkem_vectors.h"

#define HMLXKEM_TEST_MAX_PUBLIC_KEY_BYTES   (2048)
#define HMLXKEM_TEST_MAX_SECRET_KEY_BYTES   (4096)
#define HMLXKEM_TEST_MAX_CIPHERTEXT_BYTES   (2048)
#define HMLXKEM_TEST_MAX_SHARED_SECRET_BYTES (128)
#define HMLXKEM_TEST_MAX_COINS_BYTES        (64)
#define HMLXKEM_TEST_MAX_EC_PRIVATE_KEY_BYTES (56)

typedef struct
{
    const char *name;
    hmlxkem_algorithm_t algorithm;
    size_t ec_public_key_bytes;
    size_t public_key_bytes;
    size_t secret_key_bytes;
    size_t ciphertext_bytes;
    size_t shared_secret_bytes;
    size_t ec_private_key_bytes;
    const char *keygen_seed;
    const char *keygen_ec_private_key;
    const char *keygen_public_key;
    const char *keygen_secret_key;
    const char *encaps_public_key;
    const char *encaps_coins;
    const char *encaps_ec_private_key;
    const char *encaps_ciphertext;
    const char *encaps_shared_secret;
    const char *decaps_ciphertext;
    const char *decaps_shared_secret;
} hmlxkem_test_vector_t;

static const hmlxkem_test_vector_t hmlxkem_test_vectors[]=
{
    {
        "SecP256r1MLKEM512",
        HMLXKEM_SECP256R1_MLKEM512,
        65,
        HMLXKEM_SECP256R1_MLKEM512_PUBLIC_KEY_BYTES,
        HMLXKEM_SECP256R1_MLKEM512_SECRET_KEY_BYTES,
        HMLXKEM_SECP256R1_MLKEM512_CIPHERTEXT_BYTES,
        HMLXKEM_SECP256R1_MLKEM512_SHARED_SECRET_BYTES,
        HMLXKEM_SECP256R1_MLKEM512_EC_PRIVATE_KEY_BYTES,
        p256_mlkem512::keygen_seed,
        p256_mlkem512::keygen_ec_priv,
        p256_mlkem512::keygen_pk,
        p256_mlkem512::keygen_sk,
        p256_mlkem512::encaps_pk,
        p256_mlkem512::encaps_coins,
        p256_mlkem512::encaps_ec_priv,
        p256_mlkem512::encaps_ct,
        p256_mlkem512::encaps_ss,
        p256_mlkem512::decaps_ct,
        p256_mlkem512::decaps_ss,
    },
    {
        "SecP256r1MLKEM768",
        HMLXKEM_SECP256R1_MLKEM768,
        65,
        HMLXKEM_SECP256R1_MLKEM768_PUBLIC_KEY_BYTES,
        HMLXKEM_SECP256R1_MLKEM768_SECRET_KEY_BYTES,
        HMLXKEM_SECP256R1_MLKEM768_CIPHERTEXT_BYTES,
        HMLXKEM_SECP256R1_MLKEM768_SHARED_SECRET_BYTES,
        HMLXKEM_SECP256R1_MLKEM768_EC_PRIVATE_KEY_BYTES,
        p256_mlkem768::keygen_seed,
        p256_mlkem768::keygen_ec_priv,
        p256_mlkem768::keygen_pk,
        p256_mlkem768::keygen_sk,
        p256_mlkem768::encaps_pk,
        p256_mlkem768::encaps_coins,
        p256_mlkem768::encaps_ec_priv,
        p256_mlkem768::encaps_ct,
        p256_mlkem768::encaps_ss,
        p256_mlkem768::decaps_ct,
        p256_mlkem768::decaps_ss,
    },
    {
        "SecP384r1MLKEM1024",
        HMLXKEM_SECP384R1_MLKEM1024,
        97,
        HMLXKEM_SECP384R1_MLKEM1024_PUBLIC_KEY_BYTES,
        HMLXKEM_SECP384R1_MLKEM1024_SECRET_KEY_BYTES,
        HMLXKEM_SECP384R1_MLKEM1024_CIPHERTEXT_BYTES,
        HMLXKEM_SECP384R1_MLKEM1024_SHARED_SECRET_BYTES,
        HMLXKEM_SECP384R1_MLKEM1024_EC_PRIVATE_KEY_BYTES,
        p384_mlkem1024::keygen_seed,
        p384_mlkem1024::keygen_ec_priv,
        p384_mlkem1024::keygen_pk,
        p384_mlkem1024::keygen_sk,
        p384_mlkem1024::encaps_pk,
        p384_mlkem1024::encaps_coins,
        p384_mlkem1024::encaps_ec_priv,
        p384_mlkem1024::encaps_ct,
        p384_mlkem1024::encaps_ss,
        p384_mlkem1024::decaps_ct,
        p384_mlkem1024::decaps_ss,
    },
    {
        "MLKEM1024X448",
        HMLXKEM_X448_MLKEM1024,
        56,
        HMLXKEM_X448_MLKEM1024_PUBLIC_KEY_BYTES,
        HMLXKEM_X448_MLKEM1024_SECRET_KEY_BYTES,
        HMLXKEM_X448_MLKEM1024_CIPHERTEXT_BYTES,
        HMLXKEM_X448_MLKEM1024_SHARED_SECRET_BYTES,
        HMLXKEM_X448_MLKEM1024_EC_PRIVATE_KEY_BYTES,
        x448_mlkem1024::keygen_seed,
        x448_mlkem1024::keygen_ec_priv,
        x448_mlkem1024::keygen_pk,
        x448_mlkem1024::keygen_sk,
        x448_mlkem1024::encaps_pk,
        x448_mlkem1024::encaps_coins,
        x448_mlkem1024::encaps_ec_priv,
        x448_mlkem1024::encaps_ct,
        x448_mlkem1024::encaps_ss,
        x448_mlkem1024::decaps_ct,
        x448_mlkem1024::decaps_ss,
    },
    {
        "curveSM2MLKEM768",
        HMLXKEM_CURVESM2_MLKEM768,
        65,
        HMLXKEM_CURVESM2_MLKEM768_PUBLIC_KEY_BYTES,
        HMLXKEM_CURVESM2_MLKEM768_SECRET_KEY_BYTES,
        HMLXKEM_CURVESM2_MLKEM768_CIPHERTEXT_BYTES,
        HMLXKEM_CURVESM2_MLKEM768_SHARED_SECRET_BYTES,
        HMLXKEM_CURVESM2_MLKEM768_EC_PRIVATE_KEY_BYTES,
        sm2_mlkem768::keygen_seed,
        sm2_mlkem768::keygen_ec_priv,
        sm2_mlkem768::keygen_pk,
        sm2_mlkem768::keygen_sk,
        sm2_mlkem768::encaps_pk,
        sm2_mlkem768::encaps_coins,
        sm2_mlkem768::encaps_ec_priv,
        sm2_mlkem768::encaps_ct,
        sm2_mlkem768::encaps_ss,
        sm2_mlkem768::decaps_ct,
        sm2_mlkem768::decaps_ss,
    },
    {
        "X25519MLKEM768",
        HMLXKEM_X25519_MLKEM768,
        32,
        HMLXKEM_X25519_MLKEM768_PUBLIC_KEY_BYTES,
        HMLXKEM_X25519_MLKEM768_SECRET_KEY_BYTES,
        HMLXKEM_X25519_MLKEM768_CIPHERTEXT_BYTES,
        HMLXKEM_X25519_MLKEM768_SHARED_SECRET_BYTES,
        HMLXKEM_X25519_MLKEM768_EC_PRIVATE_KEY_BYTES,
        x25519_mlkem768::keygen_seed,
        x25519_mlkem768::keygen_ec_priv,
        x25519_mlkem768::keygen_pk,
        x25519_mlkem768::keygen_sk,
        x25519_mlkem768::encaps_pk,
        x25519_mlkem768::encaps_coins,
        x25519_mlkem768::encaps_ec_priv,
        x25519_mlkem768::encaps_ct,
        x25519_mlkem768::encaps_ss,
        x25519_mlkem768::decaps_ct,
        x25519_mlkem768::decaps_ss,
    },
    {
        "MLKEM512X25519",
        HMLXKEM_MLKEM512_X25519,
        32,
        HMLXKEM_MLKEM512_X25519_PUBLIC_KEY_BYTES,
        HMLXKEM_MLKEM512_X25519_SECRET_KEY_BYTES,
        HMLXKEM_MLKEM512_X25519_CIPHERTEXT_BYTES,
        HMLXKEM_MLKEM512_X25519_SHARED_SECRET_BYTES,
        HMLXKEM_MLKEM512_X25519_EC_PRIVATE_KEY_BYTES,
        mlkem512_x25519::keygen_seed,
        mlkem512_x25519::keygen_ec_priv,
        mlkem512_x25519::keygen_pk,
        mlkem512_x25519::keygen_sk,
        mlkem512_x25519::encaps_pk,
        mlkem512_x25519::encaps_coins,
        mlkem512_x25519::encaps_ec_priv,
        mlkem512_x25519::encaps_ct,
        mlkem512_x25519::encaps_ss,
        mlkem512_x25519::decaps_ct,
        mlkem512_x25519::decaps_ss,
    },
};

static int hmlxkem_test_hex_value(char c)
{
    if((c>='0') && (c<='9'))
    {
        return c-'0';
    }
    if((c>='a') && (c<='f'))
    {
        return c-'a'+10;
    }
    if((c>='A') && (c<='F'))
    {
        return c-'A'+10;
    }
    return -1;
}

static bool hmlxkem_test_hex_to_bytes(const char *hex,uint8_t *bytes,size_t length)
{
    if((hex==NULL) || (bytes==NULL) || (strlen(hex)!=(length*2)))
    {
        return false;
    }
    for(size_t i=0; i<length; i++)
    {
        int high=hmlxkem_test_hex_value(hex[i*2]);
        int low=hmlxkem_test_hex_value(hex[i*2+1]);
        if((high<0) || (low<0))
        {
            return false;
        }
        bytes[i]=(uint8_t)((high<<4)|low);
    }
    return true;
}

static bool hmlxkem_test_buffer_is_zero(const uint8_t *buffer,size_t length)
{
    for(size_t i=0; i<length; i++)
    {
        if(buffer[i]!=0)
        {
            return false;
        }
    }
    return true;
}

static bool hmlxkem_test_vector(const hmlxkem_test_vector_t *vector)
{
    uint8_t seed[HMLXKEM_TEST_MAX_COINS_BYTES];
    uint8_t ec_private_key[HMLXKEM_TEST_MAX_EC_PRIVATE_KEY_BYTES];
    uint8_t expected_public_key[HMLXKEM_TEST_MAX_PUBLIC_KEY_BYTES];
    uint8_t expected_secret_key[HMLXKEM_TEST_MAX_SECRET_KEY_BYTES];
    uint8_t expected_ciphertext[HMLXKEM_TEST_MAX_CIPHERTEXT_BYTES];
    uint8_t expected_shared_secret[HMLXKEM_TEST_MAX_SHARED_SECRET_BYTES];
    uint8_t public_key[HMLXKEM_TEST_MAX_PUBLIC_KEY_BYTES];
    uint8_t secret_key[HMLXKEM_TEST_MAX_SECRET_KEY_BYTES];
    uint8_t ciphertext[HMLXKEM_TEST_MAX_CIPHERTEXT_BYTES];
    uint8_t tampered_ciphertext[HMLXKEM_TEST_MAX_CIPHERTEXT_BYTES];
    uint8_t shared_secret[HMLXKEM_TEST_MAX_SHARED_SECRET_BYTES];
    uint8_t random_public_key[HMLXKEM_TEST_MAX_PUBLIC_KEY_BYTES];
    uint8_t random_secret_key[HMLXKEM_TEST_MAX_SECRET_KEY_BYTES];
    uint8_t random_ciphertext[HMLXKEM_TEST_MAX_CIPHERTEXT_BYTES];
    uint8_t random_shared_secret[HMLXKEM_TEST_MAX_SHARED_SECRET_BYTES];
    uint8_t random_decaps_shared_secret[HMLXKEM_TEST_MAX_SHARED_SECRET_BYTES];
    bool ok=true;
    size_t ec_private_key_bytes=vector->ec_private_key_bytes;

    if(hmlxkem_public_key_size(vector->algorithm)!=vector->public_key_bytes)
    {
        printf("%s: public key size mismatch\r\n",vector->name);
        ok=false;
    }
    if(hmlxkem_secret_key_size(vector->algorithm)!=vector->secret_key_bytes)
    {
        printf("%s: secret key size mismatch\r\n",vector->name);
        ok=false;
    }
    if(hmlxkem_ciphertext_size(vector->algorithm)!=vector->ciphertext_bytes)
    {
        printf("%s: ciphertext size mismatch\r\n",vector->name);
        ok=false;
    }
    if(hmlxkem_shared_secret_size(vector->algorithm)!=vector->shared_secret_bytes)
    {
        printf("%s: shared secret size mismatch\r\n",vector->name);
        ok=false;
    }
    if(hmlxkem_ec_private_key_size(vector->algorithm)!=ec_private_key_bytes)
    {
        printf("%s: EC private key size mismatch\r\n",vector->name);
        ok=false;
    }

    /* 确定性密钥生成 */
    memset(public_key,0xA5,sizeof(public_key));
    memset(secret_key,0xA5,sizeof(secret_key));
    if(!hmlxkem_test_hex_to_bytes(vector->keygen_seed,seed,hmlxkem_mlkem_keypair_coins_size(vector->algorithm))
        || !hmlxkem_test_hex_to_bytes(vector->keygen_ec_private_key,ec_private_key,ec_private_key_bytes)
        || !hmlxkem_test_hex_to_bytes(vector->keygen_public_key,expected_public_key,vector->public_key_bytes)
        || !hmlxkem_test_hex_to_bytes(vector->keygen_secret_key,expected_secret_key,vector->secret_key_bytes))
    {
        printf("%s: invalid keygen vector encoding\r\n",vector->name);
        return false;
    }
    if(!hmlxkem_keypair_derand(vector->algorithm,public_key,secret_key,seed,ec_private_key))
    {
        printf("%s: keypair_derand failed\r\n",vector->name);
        return false;
    }
    if(memcmp(public_key,expected_public_key,vector->public_key_bytes)!=0)
    {
        size_t diff=0;
        while((diff<vector->public_key_bytes) && (public_key[diff]==expected_public_key[diff])) diff++;
        printf("%s: keypair_derand public key mismatch at %zu (%02x != %02x)\r\n",vector->name,diff,public_key[diff],expected_public_key[diff]);
        ok=false;
    }
    if(memcmp(secret_key,expected_secret_key,vector->secret_key_bytes)!=0)
    {
        printf("%s: keypair_derand secret key mismatch\r\n",vector->name);
        ok=false;
    }

    /* 确定性封装 */
    if(!hmlxkem_test_hex_to_bytes(vector->encaps_public_key,expected_public_key,vector->public_key_bytes)
        || !hmlxkem_test_hex_to_bytes(vector->encaps_coins,seed,32)
        || !hmlxkem_test_hex_to_bytes(vector->encaps_ec_private_key,ec_private_key,ec_private_key_bytes)
        || !hmlxkem_test_hex_to_bytes(vector->encaps_ciphertext,expected_ciphertext,vector->ciphertext_bytes)
        || !hmlxkem_test_hex_to_bytes(vector->encaps_shared_secret,expected_shared_secret,vector->shared_secret_bytes))
    {
        printf("%s: invalid encaps vector encoding\r\n",vector->name);
        return false;
    }
    memset(ciphertext,0xA5,sizeof(ciphertext));
    memset(shared_secret,0xA5,sizeof(shared_secret));
    if(!hmlxkem_encaps_derand(vector->algorithm,ciphertext,shared_secret,expected_public_key,seed,ec_private_key))
    {
        printf("%s: encaps_derand failed\r\n",vector->name);
        return false;
    }
    if(memcmp(ciphertext,expected_ciphertext,vector->ciphertext_bytes)!=0)
    {
        printf("%s: encaps_derand ciphertext mismatch\r\n",vector->name);
        ok=false;
    }
    if(memcmp(shared_secret,expected_shared_secret,vector->shared_secret_bytes)!=0)
    {
        printf("%s: encaps_derand shared secret mismatch\r\n",vector->name);
        ok=false;
    }

    /* 确定性解封装 */
    if(!hmlxkem_test_hex_to_bytes(vector->decaps_ciphertext,ciphertext,vector->ciphertext_bytes)
        || !hmlxkem_test_hex_to_bytes(vector->decaps_shared_secret,expected_shared_secret,vector->shared_secret_bytes))
    {
        printf("%s: invalid decaps vector encoding\r\n",vector->name);
        return false;
    }
    memset(shared_secret,0xA5,sizeof(shared_secret));
    if(!hmlxkem_decaps(vector->algorithm,shared_secret,ciphertext,expected_secret_key))
    {
        printf("%s: decaps failed\r\n",vector->name);
        return false;
    }
    if(memcmp(shared_secret,expected_shared_secret,vector->shared_secret_bytes)!=0)
    {
        printf("%s: decaps shared secret mismatch\r\n",vector->name);
        ok=false;
    }

    /*
     * 篡改ML-KEM密文：FIPS 203隐式拒绝，解封装成功但共享密钥不同。
     */
    {
        bool ml_kem_first=(vector->algorithm==HMLXKEM_X448_MLKEM1024)
                          ||(vector->algorithm==HMLXKEM_X25519_MLKEM768)
                          ||(vector->algorithm==HMLXKEM_MLKEM512_X25519);
        size_t ml_kem_ciphertext_offset=ml_kem_first?0:vector->ec_public_key_bytes;
        memcpy(tampered_ciphertext,ciphertext,vector->ciphertext_bytes);
        tampered_ciphertext[ml_kem_ciphertext_offset+17]^=0x20;
        memset(shared_secret,0xA5,sizeof(shared_secret));
        if(!hmlxkem_decaps(vector->algorithm,shared_secret,tampered_ciphertext,expected_secret_key))
        {
            printf("%s: tampered ML-KEM ciphertext should be implicitly rejected\r\n",vector->name);
            ok=false;
        }
        else if(memcmp(shared_secret,expected_shared_secret,vector->shared_secret_bytes)==0)
        {
            printf("%s: tampered ML-KEM ciphertext kept the shared secret\r\n",vector->name);
            ok=false;
        }
    }

    /*
     * 篡改EC分量：EC/SM2公钥校验失败时解封装失败；X448没有点校验，
     * 只要求共享密钥发生变化。
     */
    {
        bool ml_kem_first=(vector->algorithm==HMLXKEM_X448_MLKEM1024)
                          ||(vector->algorithm==HMLXKEM_X25519_MLKEM768)
                          ||(vector->algorithm==HMLXKEM_MLKEM512_X25519);
        size_t ec_ciphertext_offset=ml_kem_first?(vector->ciphertext_bytes-vector->ec_public_key_bytes):0;
        memcpy(tampered_ciphertext,ciphertext,vector->ciphertext_bytes);
        tampered_ciphertext[ec_ciphertext_offset]^=0x40;
        memset(shared_secret,0,sizeof(shared_secret));
        bool decaps_ok=hmlxkem_decaps(vector->algorithm,shared_secret,tampered_ciphertext,expected_secret_key);
        if(decaps_ok)
        {
            if(memcmp(shared_secret,expected_shared_secret,vector->shared_secret_bytes)==0)
            {
                printf("%s: tampered EC ciphertext kept the shared secret\r\n",vector->name);
                ok=false;
            }
        }
        else if(!hmlxkem_test_buffer_is_zero(shared_secret,vector->shared_secret_bytes))
        {
            printf("%s: failed decaps left a non-zero shared secret\r\n",vector->name);
            ok=false;
        }
    }

    /*
     * 篡改封装公钥的EC分量：EC/SM2应当失败，X448只需得到不同的共享密钥。
     */
    {
        bool ml_kem_first=(vector->algorithm==HMLXKEM_X448_MLKEM1024)
                          ||(vector->algorithm==HMLXKEM_X25519_MLKEM768)
                          ||(vector->algorithm==HMLXKEM_MLKEM512_X25519);
        size_t ec_public_key_offset=ml_kem_first?(vector->public_key_bytes-vector->ec_public_key_bytes):0;
        memcpy(public_key,expected_public_key,vector->public_key_bytes);
        public_key[ec_public_key_offset]^=0x40;
        memset(shared_secret,0xA5,sizeof(shared_secret));
        bool encaps_ok=hmlxkem_encaps_derand(vector->algorithm,ciphertext,shared_secret,public_key,seed,ec_private_key);
        if(encaps_ok)
        {
            if(memcmp(shared_secret,expected_shared_secret,vector->shared_secret_bytes)==0)
            {
                printf("%s: tampered EC public key kept the shared secret\r\n",vector->name);
                ok=false;
            }
        }
    }

    /* 随机密钥生成/封装/解封装自洽 */
    memset(random_public_key,0xA5,sizeof(random_public_key));
    memset(random_secret_key,0xA5,sizeof(random_secret_key));
    if(!hmlxkem_keypair(vector->algorithm,random_public_key,random_secret_key))
    {
        printf("%s: keypair failed\r\n",vector->name);
        return false;
    }
    if(!hmlxkem_encaps(vector->algorithm,random_ciphertext,random_shared_secret,random_public_key))
    {
        printf("%s: encaps failed\r\n",vector->name);
        return false;
    }
    if(!hmlxkem_decaps(vector->algorithm,random_decaps_shared_secret,random_ciphertext,random_secret_key))
    {
        printf("%s: random decaps failed\r\n",vector->name);
        return false;
    }
    if(memcmp(random_shared_secret,random_decaps_shared_secret,vector->shared_secret_bytes)!=0)
    {
        printf("%s: random shared secret mismatch\r\n",vector->name);
        ok=false;
    }

    return ok;
}

static bool hmlxkem_test_invalid_inputs(void)
{
    uint8_t public_key[HMLXKEM_TEST_MAX_PUBLIC_KEY_BYTES];
    uint8_t secret_key[HMLXKEM_TEST_MAX_SECRET_KEY_BYTES];
    uint8_t ciphertext[HMLXKEM_TEST_MAX_CIPHERTEXT_BYTES];
    uint8_t shared_secret[HMLXKEM_TEST_MAX_SHARED_SECRET_BYTES];
    uint8_t seed[HMLXKEM_TEST_MAX_COINS_BYTES];
    uint8_t ec_private_key[HMLXKEM_TEST_MAX_EC_PRIVATE_KEY_BYTES];
    bool ok=true;

    memset(public_key,0,sizeof(public_key));
    memset(secret_key,0,sizeof(secret_key));
    memset(ciphertext,0,sizeof(ciphertext));
    memset(shared_secret,0,sizeof(shared_secret));
    memset(seed,0,sizeof(seed));
    memset(ec_private_key,0,sizeof(ec_private_key));

    if(hmlxkem_public_key_size((hmlxkem_algorithm_t)100)!=0
        || hmlxkem_secret_key_size((hmlxkem_algorithm_t)100)!=0
        || hmlxkem_ciphertext_size((hmlxkem_algorithm_t)100)!=0
        || hmlxkem_shared_secret_size((hmlxkem_algorithm_t)100)!=0
        || hmlxkem_mlkem_keypair_coins_size((hmlxkem_algorithm_t)100)!=0
        || hmlxkem_ec_private_key_size((hmlxkem_algorithm_t)100)!=0
        || hmlxkem_keypair((hmlxkem_algorithm_t)100,public_key,secret_key)
        || hmlxkem_keypair_derand((hmlxkem_algorithm_t)100,public_key,secret_key,seed,ec_private_key)
        || hmlxkem_encaps((hmlxkem_algorithm_t)100,ciphertext,shared_secret,public_key)
        || hmlxkem_encaps_derand((hmlxkem_algorithm_t)100,ciphertext,shared_secret,public_key,seed,ec_private_key)
        || hmlxkem_decaps((hmlxkem_algorithm_t)100,shared_secret,ciphertext,secret_key))
    {
        printf("invalid algorithm accepted\r\n");
        ok=false;
    }

    {
        uint8_t public_key[HMLXKEM_X25519_MLKEM768_PUBLIC_KEY_BYTES];
        uint8_t secret_key[HMLXKEM_X25519_MLKEM768_SECRET_KEY_BYTES];
        uint8_t ciphertext[HMLXKEM_X25519_MLKEM768_CIPHERTEXT_BYTES];
        uint8_t shared_secret[HMLXKEM_X25519_MLKEM768_SHARED_SECRET_BYTES];
        uint8_t seed[64];
        uint8_t ec_private_key[32];
        uint8_t bad_public_key[HMLXKEM_X25519_MLKEM768_PUBLIC_KEY_BYTES];
        uint8_t bad_ciphertext[HMLXKEM_X25519_MLKEM768_CIPHERTEXT_BYTES];
        memset(seed,0,sizeof(seed));
        memset(ec_private_key,0,sizeof(ec_private_key));
        if(!hmlxkem_keypair_derand(HMLXKEM_X25519_MLKEM768,public_key,secret_key,seed,ec_private_key))
        {
            printf("x25519 hybrid keypair_derand failed\r\n");
            ok=false;
        }
        memcpy(bad_public_key,public_key,sizeof(bad_public_key));
        memset(bad_public_key,0xFF,HMLXKEM_X25519_MLKEM768_MLKEM_PUBLIC_KEY_BYTES);
        memset(shared_secret,0xA5,sizeof(shared_secret));
        if(hmlxkem_encaps_derand(HMLXKEM_X25519_MLKEM768,ciphertext,shared_secret,bad_public_key,seed,ec_private_key))
        {
            printf("x25519 hybrid accepted invalid ML-KEM public key\r\n");
            ok=false;
        }
        if(!hmlxkem_test_buffer_is_zero(shared_secret,sizeof(shared_secret)))
        {
            printf("x25519 hybrid failed encaps left non-zero shared secret\r\n");
            ok=false;
        }
        memset(bad_public_key,0,sizeof(bad_public_key));
        memcpy(bad_public_key,public_key,HMLXKEM_X25519_MLKEM768_MLKEM_PUBLIC_KEY_BYTES);
        memset(bad_public_key+HMLXKEM_X25519_MLKEM768_MLKEM_PUBLIC_KEY_BYTES,0,32);
        memset(shared_secret,0xA5,sizeof(shared_secret));
        if(hmlxkem_encaps(HMLXKEM_X25519_MLKEM768,ciphertext,shared_secret,bad_public_key))
        {
            printf("x25519 hybrid accepted all-zero X25519 public key\r\n");
            ok=false;
        }
        if(!hmlxkem_test_buffer_is_zero(shared_secret,sizeof(shared_secret)))
        {
            printf("x25519 hybrid zero public key left non-zero shared secret\r\n");
            ok=false;
        }
        if(!hmlxkem_encaps(HMLXKEM_X25519_MLKEM768,ciphertext,shared_secret,public_key))
        {
            printf("x25519 hybrid encaps failed\r\n");
            ok=false;
        }
        memcpy(bad_ciphertext,ciphertext,sizeof(bad_ciphertext));
        memset(bad_ciphertext+HMLXKEM_X25519_MLKEM768_MLKEM_CIPHERTEXT_BYTES,0,32);
        memset(shared_secret,0xA5,sizeof(shared_secret));
        if(hmlxkem_decaps(HMLXKEM_X25519_MLKEM768,shared_secret,bad_ciphertext,secret_key))
        {
            printf("x25519 hybrid accepted all-zero X25519 ciphertext\r\n");
            ok=false;
        }
        if(!hmlxkem_test_buffer_is_zero(shared_secret,sizeof(shared_secret)))
        {
            printf("x25519 hybrid zero ciphertext left non-zero shared secret\r\n");
            ok=false;
        }
        if(hmlxkem_keypair(HMLXKEM_X25519_MLKEM768,NULL,secret_key)
            || hmlxkem_keypair(HMLXKEM_X25519_MLKEM768,public_key,NULL)
            || hmlxkem_keypair_derand(HMLXKEM_X25519_MLKEM768,public_key,secret_key,NULL,ec_private_key)
            || hmlxkem_keypair_derand(HMLXKEM_X25519_MLKEM768,public_key,secret_key,seed,NULL)
            || hmlxkem_encaps(HMLXKEM_X25519_MLKEM768,NULL,shared_secret,public_key)
            || hmlxkem_encaps(HMLXKEM_X25519_MLKEM768,ciphertext,NULL,public_key)
            || hmlxkem_encaps(HMLXKEM_X25519_MLKEM768,ciphertext,shared_secret,NULL)
            || hmlxkem_encaps_derand(HMLXKEM_X25519_MLKEM768,ciphertext,shared_secret,public_key,NULL,ec_private_key)
            || hmlxkem_encaps_derand(HMLXKEM_X25519_MLKEM768,ciphertext,shared_secret,public_key,seed,NULL)
            || hmlxkem_decaps(HMLXKEM_X25519_MLKEM768,NULL,ciphertext,secret_key)
            || hmlxkem_decaps(HMLXKEM_X25519_MLKEM768,shared_secret,NULL,secret_key)
            || hmlxkem_decaps(HMLXKEM_X25519_MLKEM768,shared_secret,ciphertext,NULL))
        {
            printf("x25519 hybrid accepted NULL input\r\n");
            ok=false;
        }
    }
    if(hmlxkem_keypair(HMLXKEM_SECP256R1_MLKEM512,NULL,secret_key)
        || hmlxkem_keypair(HMLXKEM_SECP256R1_MLKEM512,public_key,NULL)
        || hmlxkem_keypair_derand(HMLXKEM_SECP256R1_MLKEM512,public_key,secret_key,NULL,ec_private_key)
        || hmlxkem_keypair_derand(HMLXKEM_SECP256R1_MLKEM512,public_key,secret_key,seed,NULL)
        || hmlxkem_encaps(HMLXKEM_SECP256R1_MLKEM512,NULL,shared_secret,public_key)
        || hmlxkem_encaps(HMLXKEM_SECP256R1_MLKEM512,ciphertext,NULL,public_key)
        || hmlxkem_encaps(HMLXKEM_SECP256R1_MLKEM512,ciphertext,shared_secret,NULL)
        || hmlxkem_encaps_derand(HMLXKEM_SECP256R1_MLKEM512,ciphertext,shared_secret,public_key,NULL,ec_private_key)
        || hmlxkem_encaps_derand(HMLXKEM_SECP256R1_MLKEM512,ciphertext,shared_secret,public_key,seed,NULL)
        || hmlxkem_decaps(HMLXKEM_SECP256R1_MLKEM512,NULL,ciphertext,secret_key)
        || hmlxkem_decaps(HMLXKEM_SECP256R1_MLKEM512,shared_secret,NULL,secret_key)
        || hmlxkem_decaps(HMLXKEM_SECP256R1_MLKEM512,shared_secret,ciphertext,NULL))
    {
        printf("NULL input accepted\r\n");
        ok=false;
    }

    return ok;
}

static bool hmlxkem_test_names(void)
{
    static const struct
    {
        const char *name;
        hmlxkem_algorithm_t algorithm;
    } entries[]=
    {
        {"SecP256r1MLKEM512",HMLXKEM_SECP256R1_MLKEM512},
        {"SecP256r1MLKEM768",HMLXKEM_SECP256R1_MLKEM768},
        {"SecP384r1MLKEM1024",HMLXKEM_SECP384R1_MLKEM1024},
        {"MLKEM1024X448",HMLXKEM_X448_MLKEM1024},
        {"X448MLKEM1024",HMLXKEM_X448_MLKEM1024},
        {"curveSM2MLKEM768",HMLXKEM_CURVESM2_MLKEM768},
        {"X25519MLKEM768",HMLXKEM_X25519_MLKEM768},
        {"MLKEM512X25519",HMLXKEM_MLKEM512_X25519},
    };
    bool ok=true;
    for(size_t i=0; i<(sizeof(entries)/sizeof(entries[0])); i++)
    {
        hmlxkem_algorithm_t parsed=(hmlxkem_algorithm_t)100;
        if(!hmlxkem_algorithm_from_name(entries[i].name,&parsed) || (parsed!=entries[i].algorithm))
        {
            printf("name parse failed: %s\r\n",entries[i].name);
            ok=false;
        }
    }
    const char *primary=hmlxkem_algorithm_name(HMLXKEM_X448_MLKEM1024);
    if((primary==NULL) || (strcmp(primary,"MLKEM1024X448")!=0))
    {
        printf("primary name mismatch\r\n");
        ok=false;
    }
    if((HMLXKEM_MLKEM1024_X448!=HMLXKEM_X448_MLKEM1024)
        || (HMLXKEM_MLKEM1024_X448_PUBLIC_KEY_BYTES!=HMLXKEM_X448_MLKEM1024_PUBLIC_KEY_BYTES)
        || (HMLXKEM_MLKEM1024_X448_CIPHERTEXT_BYTES!=HMLXKEM_X448_MLKEM1024_CIPHERTEXT_BYTES))
    {
        printf("primary alias constants mismatch\r\n");
        ok=false;
    }
    for(size_t i=0; i<(sizeof(hmlxkem_test_vectors)/sizeof(hmlxkem_test_vectors[0])); i++)
    {
        const char *name=hmlxkem_algorithm_name(hmlxkem_test_vectors[i].algorithm);
        if((name==NULL) || (strcmp(name,hmlxkem_test_vectors[i].name)!=0))
        {
            printf("algorithm name mismatch: %s\r\n",hmlxkem_test_vectors[i].name);
            ok=false;
        }
    }
    hmlxkem_algorithm_t parsed=HMLXKEM_X25519_MLKEM768;
    if(hmlxkem_algorithm_from_name("mlkem1024x448",&parsed)
        || hmlxkem_algorithm_from_name("x448mlkem1024",&parsed)
        || hmlxkem_algorithm_from_name("MLKEM1024X448 ",&parsed)
        || hmlxkem_algorithm_from_name("",&parsed)
        || hmlxkem_algorithm_from_name(NULL,&parsed)
        || hmlxkem_algorithm_from_name("MLKEM1024X448",NULL)
        || (parsed!=HMLXKEM_X25519_MLKEM768))
    {
        printf("invalid name accepted\r\n");
        ok=false;
    }
    if(hmlxkem_algorithm_name((hmlxkem_algorithm_t)100)!=NULL)
    {
        printf("invalid algorithm returned name\r\n");
        ok=false;
    }
    printf("hcrypto hmlxkem names: %s\r\n",ok?"ok":"failed");
    return ok;
}

int hmlxkem_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;

    for(size_t i=0; i<(sizeof(hmlxkem_test_vectors)/sizeof(hmlxkem_test_vectors[0])); i++)
    {
        ok=hmlxkem_test_vector(&hmlxkem_test_vectors[i]) && ok;
    }
    ok=hmlxkem_test_invalid_inputs() && ok;
    ok=hmlxkem_test_names() && ok;
    printf("hcrypto hmlxkem: %s\r\n",ok?"ok":"failed");
    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hmlxkem_test(argc,argv);
}
