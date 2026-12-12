/*
 * hbox 单元测试
 * 测试内容按组件/子组件拆分。
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "hbox.h"
#include "hcrypto/hsecurezero.h"
#include "hslhdsa_test_vectors.h"

/*
 * SLH-DSA(FIPS 205)已知答案与自洽测试。
 * 密钥生成、确定性签名与验签向量来自OpenSSL evppkey_slh_dsa_*测试数据
 * (ACVP SLH-DSA FIPS 205)。
 */

static_assert(HSLHDSA_SHA2_128S_PUBLIC_KEY_BYTES==32,"SLH-DSA-SHA2-128s public key size");
static_assert(HSLHDSA_SHA2_128S_SECRET_KEY_BYTES==64,"SLH-DSA-SHA2-128s secret key size");
static_assert(HSLHDSA_SHA2_128S_SIGNATURE_BYTES==7856,"SLH-DSA-SHA2-128s signature size");
static_assert(HSLHDSA_SHA2_128F_SIGNATURE_BYTES==17088,"SLH-DSA-SHA2-128f signature size");
static_assert(HSLHDSA_SHA2_192S_PUBLIC_KEY_BYTES==48,"SLH-DSA-SHA2-192s public key size");
static_assert(HSLHDSA_SHA2_192S_SECRET_KEY_BYTES==96,"SLH-DSA-SHA2-192s secret key size");
static_assert(HSLHDSA_SHA2_192F_SIGNATURE_BYTES==35664,"SLH-DSA-SHA2-192f signature size");
static_assert(HSLHDSA_SHA2_256S_PUBLIC_KEY_BYTES==64,"SLH-DSA-SHA2-256s public key size");
static_assert(HSLHDSA_SHA2_256S_SECRET_KEY_BYTES==128,"SLH-DSA-SHA2-256s secret key size");
static_assert(HSLHDSA_SHA2_256F_SIGNATURE_BYTES==49856,"SLH-DSA-SHA2-256f signature size");
static_assert(HSLHDSA_SHAKE_128S_SIGNATURE_BYTES==7856,"SLH-DSA-SHAKE-128s signature size");
static_assert(HSLHDSA_SHAKE_128F_SIGNATURE_BYTES==17088,"SLH-DSA-SHAKE-128f signature size");
static_assert(HSLHDSA_SHAKE_192S_SIGNATURE_BYTES==16224,"SLH-DSA-SHAKE-192s signature size");
static_assert(HSLHDSA_SHAKE_192F_SIGNATURE_BYTES==35664,"SLH-DSA-SHAKE-192f signature size");
static_assert(HSLHDSA_SHAKE_256S_SIGNATURE_BYTES==29792,"SLH-DSA-SHAKE-256s signature size");
static_assert(HSLHDSA_SHAKE_256F_SIGNATURE_BYTES==49856,"SLH-DSA-SHAKE-256f signature size");

#define HSLHDSA_TEST_CHECK(condition) \
    do \
    { \
        if(!(condition)) \
        { \
            printf("FAIL %s:%d: %s\n",__FILE__,__LINE__,#condition); \
            return false; \
        } \
    }while(0)

typedef struct
{
    uint8_t *data;
    size_t length;
} hslhdsa_test_buffer_t;

static bool hslhdsa_test_buffer_decode(hslhdsa_test_buffer_t *buffer,const char *hex)
{
    buffer->length=strlen(hex)/2;
    buffer->data=(uint8_t *)hmalloc(buffer->length==0?1:buffer->length);
    if(buffer->data==NULL)
    {
        return false;
    }
    if(buffer->length==0)
    {
        return true;
    }
    return hbase16_decode(buffer->data,buffer->length,hex,strlen(hex))==buffer->length;
}

static void hslhdsa_test_buffer_free(hslhdsa_test_buffer_t *buffer)
{
    if(buffer->data!=NULL)
    {
        hsecure_zero(buffer->data,buffer->length);
        hfree(buffer->data);
        buffer->data=NULL;
        buffer->length=0;
    }
}

typedef struct
{
    const char *name;
    size_t public_key_bytes;
    size_t secret_key_bytes;
    size_t seed_bytes;
    size_t signature_bytes;
    size_t randomizer_bytes;
    bool run_sign_kat;
    bool run_random_tests;
    bool (*keypair)(uint8_t *,uint8_t *);
    bool (*keypair_derand)(uint8_t *,uint8_t *,const uint8_t *);
    bool (*sign)(uint8_t *,const uint8_t *,size_t,const uint8_t *);
    bool (*sign_derand)(uint8_t *,const uint8_t *,size_t,const uint8_t *,const uint8_t *);
    bool (*verify)(const uint8_t *,const uint8_t *,size_t,const uint8_t *);
    const char *keygen_seed;
    const char *keygen_public_key;
    const char *keygen_secret_key;
    const char *sign_secret_key;
    const char *sign_message;
    const char *sign_signature;
} hslhdsa_test_vector_t;

static bool hslhdsa_test_keygen(const hslhdsa_test_vector_t *vector)
{
    hslhdsa_test_buffer_t seed= {0};
    hslhdsa_test_buffer_t expected_public_key= {0};
    hslhdsa_test_buffer_t expected_secret_key= {0};
    uint8_t *public_key=(uint8_t *)hmalloc(vector->public_key_bytes);
    uint8_t *secret_key=(uint8_t *)hmalloc(vector->secret_key_bytes);
    uint8_t *public_key2=(uint8_t *)hmalloc(vector->public_key_bytes);
    uint8_t *secret_key2=(uint8_t *)hmalloc(vector->secret_key_bytes);
    bool result=false;

    if((public_key==NULL) || (secret_key==NULL) || (public_key2==NULL) || (secret_key2==NULL))
    {
        goto cleanup;
    }

    HSLHDSA_TEST_CHECK(hslhdsa_test_buffer_decode(&seed,vector->keygen_seed));
    HSLHDSA_TEST_CHECK(hslhdsa_test_buffer_decode(&expected_public_key,vector->keygen_public_key));
    HSLHDSA_TEST_CHECK(hslhdsa_test_buffer_decode(&expected_secret_key,vector->keygen_secret_key));
    HSLHDSA_TEST_CHECK(seed.length==vector->seed_bytes);
    HSLHDSA_TEST_CHECK(expected_public_key.length==vector->public_key_bytes);
    HSLHDSA_TEST_CHECK(expected_secret_key.length==vector->secret_key_bytes);

    HSLHDSA_TEST_CHECK(vector->keypair_derand(public_key,secret_key,seed.data));
    HSLHDSA_TEST_CHECK(memcmp(public_key,expected_public_key.data,vector->public_key_bytes)==0);
    HSLHDSA_TEST_CHECK(memcmp(secret_key,expected_secret_key.data,vector->secret_key_bytes)==0);

    if(vector->run_random_tests)
    {
        /* 相同种子必须产生相同密钥对 */
        HSLHDSA_TEST_CHECK(vector->keypair_derand(public_key2,secret_key2,seed.data));
        HSLHDSA_TEST_CHECK(memcmp(public_key,public_key2,vector->public_key_bytes)==0);
        HSLHDSA_TEST_CHECK(memcmp(secret_key,secret_key2,vector->secret_key_bytes)==0);
    }

    result=true;

cleanup:
    hslhdsa_test_buffer_free(&seed);
    hslhdsa_test_buffer_free(&expected_public_key);
    hslhdsa_test_buffer_free(&expected_secret_key);
    if(public_key!=NULL)
    {
        hsecure_zero(public_key,vector->public_key_bytes);
        hfree(public_key);
    }
    if(secret_key!=NULL)
    {
        hsecure_zero(secret_key,vector->secret_key_bytes);
        hfree(secret_key);
    }
    if(public_key2!=NULL)
    {
        hsecure_zero(public_key2,vector->public_key_bytes);
        hfree(public_key2);
    }
    if(secret_key2!=NULL)
    {
        hsecure_zero(secret_key2,vector->secret_key_bytes);
        hfree(secret_key2);
    }
    return result;
}

static bool hslhdsa_test_sign(const hslhdsa_test_vector_t *vector)
{
    hslhdsa_test_buffer_t secret_key= {0};
    hslhdsa_test_buffer_t message= {0};
    hslhdsa_test_buffer_t expected_signature= {0};
    uint8_t *signature=(uint8_t *)hmalloc(vector->signature_bytes);
    bool result=false;

    if(signature==NULL)
    {
        goto cleanup;
    }

    HSLHDSA_TEST_CHECK(hslhdsa_test_buffer_decode(&secret_key,vector->sign_secret_key));
    HSLHDSA_TEST_CHECK(hslhdsa_test_buffer_decode(&message,vector->sign_message));
    HSLHDSA_TEST_CHECK(hslhdsa_test_buffer_decode(&expected_signature,vector->sign_signature));
    HSLHDSA_TEST_CHECK(secret_key.length==vector->secret_key_bytes);
    HSLHDSA_TEST_CHECK(expected_signature.length==vector->signature_bytes);

    /*
     * FIPS 205确定性签名使用opt_rand=PK.seed,PK.seed位于私钥的2*n偏移处。
     */
    HSLHDSA_TEST_CHECK(vector->sign_derand(signature,message.data,message.length,secret_key.data,secret_key.data+vector->public_key_bytes));
    HSLHDSA_TEST_CHECK(memcmp(signature,expected_signature.data,vector->signature_bytes)==0);

    /*
     * 负样本:篡改签名、消息或公钥均必须验签失败。
     */
    HSLHDSA_TEST_CHECK(vector->verify(signature,message.data,message.length,secret_key.data+vector->public_key_bytes));
    signature[0]^=0x01;
    HSLHDSA_TEST_CHECK(!vector->verify(signature,message.data,message.length,secret_key.data+vector->public_key_bytes));
    signature[0]^=0x01;
    signature[vector->signature_bytes-1]^=0x01;
    HSLHDSA_TEST_CHECK(!vector->verify(signature,message.data,message.length,secret_key.data+vector->public_key_bytes));
    signature[vector->signature_bytes-1]^=0x01;
    if(message.length>0)
    {
        message.data[0]^=0x01;
        HSLHDSA_TEST_CHECK(!vector->verify(signature,message.data,message.length,secret_key.data+vector->public_key_bytes));
        message.data[0]^=0x01;
    }
    {
        uint8_t public_key[64];
        memcpy(public_key,secret_key.data+vector->public_key_bytes,vector->public_key_bytes);
        public_key[0]^=0x01;
        HSLHDSA_TEST_CHECK(!vector->verify(signature,message.data,message.length,public_key));
    }

    result=true;

cleanup:
    hslhdsa_test_buffer_free(&secret_key);
    hslhdsa_test_buffer_free(&message);
    hslhdsa_test_buffer_free(&expected_signature);
    if(signature!=NULL)
    {
        hsecure_zero(signature,vector->signature_bytes);
        hfree(signature);
    }
    return result;
}

static bool hslhdsa_test_verify(const hslhdsa_test_vector_t *vector)
{
    hslhdsa_test_buffer_t secret_key= {0};
    hslhdsa_test_buffer_t message= {0};
    hslhdsa_test_buffer_t expected_signature= {0};
    bool result=false;

    HSLHDSA_TEST_CHECK(hslhdsa_test_buffer_decode(&secret_key,vector->sign_secret_key));
    HSLHDSA_TEST_CHECK(hslhdsa_test_buffer_decode(&message,vector->sign_message));
    HSLHDSA_TEST_CHECK(hslhdsa_test_buffer_decode(&expected_signature,vector->sign_signature));
    HSLHDSA_TEST_CHECK(secret_key.length==vector->secret_key_bytes);
    HSLHDSA_TEST_CHECK(expected_signature.length==vector->signature_bytes);
    HSLHDSA_TEST_CHECK(vector->verify(expected_signature.data,message.data,message.length,secret_key.data+vector->public_key_bytes));

    if(message.length>0)
    {
        message.data[0]^=0x01;
        HSLHDSA_TEST_CHECK(!vector->verify(expected_signature.data,message.data,message.length,secret_key.data+vector->public_key_bytes));
        message.data[0]^=0x01;
    }

    result=true;

cleanup:
    hslhdsa_test_buffer_free(&secret_key);
    hslhdsa_test_buffer_free(&message);
    hslhdsa_test_buffer_free(&expected_signature);
    return result;
}

static bool hslhdsa_test_random(const hslhdsa_test_vector_t *vector)
{
    hslhdsa_test_buffer_t secret_key= {0};
    hslhdsa_test_buffer_t message= {0};
    uint8_t *signature=(uint8_t *)hmalloc(vector->signature_bytes);
    uint8_t *public_key=(uint8_t *)hmalloc(vector->public_key_bytes);
    uint8_t *secret_key_random=(uint8_t *)hmalloc(vector->secret_key_bytes);
    bool result=false;

    if((signature==NULL) || (public_key==NULL) || (secret_key_random==NULL))
    {
        goto cleanup;
    }

    HSLHDSA_TEST_CHECK(hslhdsa_test_buffer_decode(&secret_key,vector->sign_secret_key));
    HSLHDSA_TEST_CHECK(hslhdsa_test_buffer_decode(&message,vector->sign_message));

    /* 随机化签名 */
    HSLHDSA_TEST_CHECK(vector->sign(signature,message.data,message.length,secret_key.data));
    HSLHDSA_TEST_CHECK(vector->verify(signature,message.data,message.length,secret_key.data+vector->public_key_bytes));

    /* 空消息(NULL,0)与随机密钥生成 */
    HSLHDSA_TEST_CHECK(vector->keypair(public_key,secret_key_random));
    HSLHDSA_TEST_CHECK(vector->sign(signature,NULL,0,secret_key_random));
    HSLHDSA_TEST_CHECK(vector->verify(signature,NULL,0,public_key));

    result=true;

cleanup:
    hslhdsa_test_buffer_free(&secret_key);
    hslhdsa_test_buffer_free(&message);
    if(signature!=NULL)
    {
        hsecure_zero(signature,vector->signature_bytes);
        hfree(signature);
    }
    if(public_key!=NULL)
    {
        hsecure_zero(public_key,vector->public_key_bytes);
        hfree(public_key);
    }
    if(secret_key_random!=NULL)
    {
        hsecure_zero(secret_key_random,vector->secret_key_bytes);
        hfree(secret_key_random);
    }
    return result;
}

static bool hslhdsa_test_arguments(const hslhdsa_test_vector_t *vector)
{
    uint8_t signature[HSLHDSA_SHA2_128F_SIGNATURE_BYTES];
    uint8_t public_key[HSLHDSA_SHA2_128F_PUBLIC_KEY_BYTES];
    uint8_t secret_key[HSLHDSA_SHA2_128F_SECRET_KEY_BYTES];
    uint8_t message[1]= {0};

    memset(signature,0,sizeof(signature));
    memset(public_key,0,sizeof(public_key));
    memset(secret_key,0,sizeof(secret_key));

    HSLHDSA_TEST_CHECK(!vector->keypair(NULL,secret_key));
    HSLHDSA_TEST_CHECK(!vector->keypair(public_key,NULL));
    HSLHDSA_TEST_CHECK(!vector->keypair_derand(public_key,secret_key,NULL));
    HSLHDSA_TEST_CHECK(!vector->sign(NULL,message,sizeof(message),secret_key));
    HSLHDSA_TEST_CHECK(!vector->sign(signature,NULL,1,secret_key));
    HSLHDSA_TEST_CHECK(!vector->sign(signature,message,sizeof(message),NULL));
    HSLHDSA_TEST_CHECK(!vector->sign_derand(signature,message,sizeof(message),secret_key,NULL));
    HSLHDSA_TEST_CHECK(!vector->verify(NULL,message,sizeof(message),public_key));
    HSLHDSA_TEST_CHECK(!vector->verify(signature,NULL,1,public_key));
    HSLHDSA_TEST_CHECK(!vector->verify(signature,message,sizeof(message),NULL));
    return true;
}

static bool hslhdsa_test_wrong_parameter_set(const hslhdsa_test_vector_t *vector,const hslhdsa_test_vector_t *other)
{
    /*
     * 两个参数集具有相同的n但签名长度不同:将较短签名放入最大缓冲区,
     * 以另一个参数集验签时必须失败而不是越界读取。
     */
    hslhdsa_test_buffer_t secret_key= {0};
    hslhdsa_test_buffer_t message= {0};
    hslhdsa_test_buffer_t signature= {0};
    uint8_t *padded_signature=(uint8_t *)hmalloc(HSLHDSA_SHAKE_256F_SIGNATURE_BYTES);
    uint8_t public_key[64];
    bool result=false;

    if(padded_signature==NULL)
    {
        goto cleanup;
    }
    memset(padded_signature,0,HSLHDSA_SHAKE_256F_SIGNATURE_BYTES);

    HSLHDSA_TEST_CHECK(hslhdsa_test_buffer_decode(&secret_key,vector->sign_secret_key));
    HSLHDSA_TEST_CHECK(hslhdsa_test_buffer_decode(&message,vector->sign_message));
    HSLHDSA_TEST_CHECK(hslhdsa_test_buffer_decode(&signature,vector->sign_signature));
    memcpy(public_key,secret_key.data+vector->public_key_bytes,vector->public_key_bytes);

    memcpy(padded_signature,signature.data,signature.length);
    HSLHDSA_TEST_CHECK(!other->verify(padded_signature,message.data,message.length,public_key));

    result=true;

cleanup:
    hslhdsa_test_buffer_free(&secret_key);
    hslhdsa_test_buffer_free(&message);
    hslhdsa_test_buffer_free(&signature);
    if(padded_signature!=NULL)
    {
        hsecure_zero(padded_signature,HSLHDSA_SHAKE_256F_SIGNATURE_BYTES);
        hfree(padded_signature);
    }
    return result;
}

static bool hslhdsa_test_vector(const hslhdsa_test_vector_t *vector)
{
    printf("SLH-DSA test: %s\n",vector->name);
    HSLHDSA_TEST_CHECK(hslhdsa_test_keygen(vector));
    HSLHDSA_TEST_CHECK(hslhdsa_test_verify(vector));
    if(vector->run_sign_kat)
    {
        HSLHDSA_TEST_CHECK(hslhdsa_test_sign(vector));
    }
    if(vector->run_random_tests)
    {
        HSLHDSA_TEST_CHECK(hslhdsa_test_random(vector));
        HSLHDSA_TEST_CHECK(hslhdsa_test_arguments(vector));
    }
    return true;
}

static const hslhdsa_test_vector_t hslhdsa_test_vector_sha2_128s=
{
    "SLH-DSA-SHA2-128s",HSLHDSA_SHA2_128S_PUBLIC_KEY_BYTES,HSLHDSA_SHA2_128S_SECRET_KEY_BYTES,
    HSLHDSA_SHA2_128S_SEED_BYTES,HSLHDSA_SHA2_128S_SIGNATURE_BYTES,HSLHDSA_SHA2_128S_RANDOMIZER_BYTES,
    true,false,
    hslhdsa_sha2_128s_keypair,hslhdsa_sha2_128s_keypair_derand,hslhdsa_sha2_128s_sign,
    hslhdsa_sha2_128s_sign_derand,hslhdsa_sha2_128s_verify,
    hslhdsa_test_sha2_128s_keygen_seed,hslhdsa_test_sha2_128s_keygen_public_key,hslhdsa_test_sha2_128s_keygen_secret_key,
    hslhdsa_test_sha2_128s_sign_secret_key,hslhdsa_test_sha2_128s_sign_message,hslhdsa_test_sha2_128s_sign_signature
};

static const hslhdsa_test_vector_t hslhdsa_test_vector_sha2_128f=
{
    "SLH-DSA-SHA2-128f",HSLHDSA_SHA2_128F_PUBLIC_KEY_BYTES,HSLHDSA_SHA2_128F_SECRET_KEY_BYTES,
    HSLHDSA_SHA2_128F_SEED_BYTES,HSLHDSA_SHA2_128F_SIGNATURE_BYTES,HSLHDSA_SHA2_128F_RANDOMIZER_BYTES,
    true,true,
    hslhdsa_sha2_128f_keypair,hslhdsa_sha2_128f_keypair_derand,hslhdsa_sha2_128f_sign,
    hslhdsa_sha2_128f_sign_derand,hslhdsa_sha2_128f_verify,
    hslhdsa_test_sha2_128f_keygen_seed,hslhdsa_test_sha2_128f_keygen_public_key,hslhdsa_test_sha2_128f_keygen_secret_key,
    hslhdsa_test_sha2_128f_sign_secret_key,hslhdsa_test_sha2_128f_sign_message,hslhdsa_test_sha2_128f_sign_signature
};

static const hslhdsa_test_vector_t hslhdsa_test_vector_sha2_192s=
{
    "SLH-DSA-SHA2-192s",HSLHDSA_SHA2_192S_PUBLIC_KEY_BYTES,HSLHDSA_SHA2_192S_SECRET_KEY_BYTES,
    HSLHDSA_SHA2_192S_SEED_BYTES,HSLHDSA_SHA2_192S_SIGNATURE_BYTES,HSLHDSA_SHA2_192S_RANDOMIZER_BYTES,
    true,false,
    hslhdsa_sha2_192s_keypair,hslhdsa_sha2_192s_keypair_derand,hslhdsa_sha2_192s_sign,
    hslhdsa_sha2_192s_sign_derand,hslhdsa_sha2_192s_verify,
    hslhdsa_test_sha2_192s_keygen_seed,hslhdsa_test_sha2_192s_keygen_public_key,hslhdsa_test_sha2_192s_keygen_secret_key,
    hslhdsa_test_sha2_192s_sign_secret_key,hslhdsa_test_sha2_192s_sign_message,hslhdsa_test_sha2_192s_sign_signature
};

static const hslhdsa_test_vector_t hslhdsa_test_vector_sha2_192f=
{
    "SLH-DSA-SHA2-192f",HSLHDSA_SHA2_192F_PUBLIC_KEY_BYTES,HSLHDSA_SHA2_192F_SECRET_KEY_BYTES,
    HSLHDSA_SHA2_192F_SEED_BYTES,HSLHDSA_SHA2_192F_SIGNATURE_BYTES,HSLHDSA_SHA2_192F_RANDOMIZER_BYTES,
    true,false,
    hslhdsa_sha2_192f_keypair,hslhdsa_sha2_192f_keypair_derand,hslhdsa_sha2_192f_sign,
    hslhdsa_sha2_192f_sign_derand,hslhdsa_sha2_192f_verify,
    hslhdsa_test_sha2_192f_keygen_seed,hslhdsa_test_sha2_192f_keygen_public_key,hslhdsa_test_sha2_192f_keygen_secret_key,
    hslhdsa_test_sha2_192f_sign_secret_key,hslhdsa_test_sha2_192f_sign_message,hslhdsa_test_sha2_192f_sign_signature
};

static const hslhdsa_test_vector_t hslhdsa_test_vector_sha2_256s=
{
    "SLH-DSA-SHA2-256s",HSLHDSA_SHA2_256S_PUBLIC_KEY_BYTES,HSLHDSA_SHA2_256S_SECRET_KEY_BYTES,
    HSLHDSA_SHA2_256S_SEED_BYTES,HSLHDSA_SHA2_256S_SIGNATURE_BYTES,HSLHDSA_SHA2_256S_RANDOMIZER_BYTES,
    true,false,
    hslhdsa_sha2_256s_keypair,hslhdsa_sha2_256s_keypair_derand,hslhdsa_sha2_256s_sign,
    hslhdsa_sha2_256s_sign_derand,hslhdsa_sha2_256s_verify,
    hslhdsa_test_sha2_256s_keygen_seed,hslhdsa_test_sha2_256s_keygen_public_key,hslhdsa_test_sha2_256s_keygen_secret_key,
    hslhdsa_test_sha2_256s_sign_secret_key,hslhdsa_test_sha2_256s_sign_message,hslhdsa_test_sha2_256s_sign_signature
};

static const hslhdsa_test_vector_t hslhdsa_test_vector_sha2_256f=
{
    "SLH-DSA-SHA2-256f",HSLHDSA_SHA2_256F_PUBLIC_KEY_BYTES,HSLHDSA_SHA2_256F_SECRET_KEY_BYTES,
    HSLHDSA_SHA2_256F_SEED_BYTES,HSLHDSA_SHA2_256F_SIGNATURE_BYTES,HSLHDSA_SHA2_256F_RANDOMIZER_BYTES,
    true,false,
    hslhdsa_sha2_256f_keypair,hslhdsa_sha2_256f_keypair_derand,hslhdsa_sha2_256f_sign,
    hslhdsa_sha2_256f_sign_derand,hslhdsa_sha2_256f_verify,
    hslhdsa_test_sha2_256f_keygen_seed,hslhdsa_test_sha2_256f_keygen_public_key,hslhdsa_test_sha2_256f_keygen_secret_key,
    hslhdsa_test_sha2_256f_sign_secret_key,hslhdsa_test_sha2_256f_sign_message,hslhdsa_test_sha2_256f_sign_signature
};

static const hslhdsa_test_vector_t hslhdsa_test_vector_shake_128s=
{
    "SLH-DSA-SHAKE-128s",HSLHDSA_SHAKE_128S_PUBLIC_KEY_BYTES,HSLHDSA_SHAKE_128S_SECRET_KEY_BYTES,
    HSLHDSA_SHAKE_128S_SEED_BYTES,HSLHDSA_SHAKE_128S_SIGNATURE_BYTES,HSLHDSA_SHAKE_128S_RANDOMIZER_BYTES,
    true,false,
    hslhdsa_shake_128s_keypair,hslhdsa_shake_128s_keypair_derand,hslhdsa_shake_128s_sign,
    hslhdsa_shake_128s_sign_derand,hslhdsa_shake_128s_verify,
    hslhdsa_test_shake_128s_keygen_seed,hslhdsa_test_shake_128s_keygen_public_key,hslhdsa_test_shake_128s_keygen_secret_key,
    hslhdsa_test_shake_128s_sign_secret_key,hslhdsa_test_shake_128s_sign_message,hslhdsa_test_shake_128s_sign_signature
};

static const hslhdsa_test_vector_t hslhdsa_test_vector_shake_128f=
{
    "SLH-DSA-SHAKE-128f",HSLHDSA_SHAKE_128F_PUBLIC_KEY_BYTES,HSLHDSA_SHAKE_128F_SECRET_KEY_BYTES,
    HSLHDSA_SHAKE_128F_SEED_BYTES,HSLHDSA_SHAKE_128F_SIGNATURE_BYTES,HSLHDSA_SHAKE_128F_RANDOMIZER_BYTES,
    true,true,
    hslhdsa_shake_128f_keypair,hslhdsa_shake_128f_keypair_derand,hslhdsa_shake_128f_sign,
    hslhdsa_shake_128f_sign_derand,hslhdsa_shake_128f_verify,
    hslhdsa_test_shake_128f_keygen_seed,hslhdsa_test_shake_128f_keygen_public_key,hslhdsa_test_shake_128f_keygen_secret_key,
    hslhdsa_test_shake_128f_sign_secret_key,hslhdsa_test_shake_128f_sign_message,hslhdsa_test_shake_128f_sign_signature
};

static const hslhdsa_test_vector_t hslhdsa_test_vector_shake_192s=
{
    "SLH-DSA-SHAKE-192s",HSLHDSA_SHAKE_192S_PUBLIC_KEY_BYTES,HSLHDSA_SHAKE_192S_SECRET_KEY_BYTES,
    HSLHDSA_SHAKE_192S_SEED_BYTES,HSLHDSA_SHAKE_192S_SIGNATURE_BYTES,HSLHDSA_SHAKE_192S_RANDOMIZER_BYTES,
    false,false,
    hslhdsa_shake_192s_keypair,hslhdsa_shake_192s_keypair_derand,hslhdsa_shake_192s_sign,
    hslhdsa_shake_192s_sign_derand,hslhdsa_shake_192s_verify,
    hslhdsa_test_shake_192s_keygen_seed,hslhdsa_test_shake_192s_keygen_public_key,hslhdsa_test_shake_192s_keygen_secret_key,
    hslhdsa_test_shake_192s_sign_secret_key,hslhdsa_test_shake_192s_sign_message,hslhdsa_test_shake_192s_sign_signature
};

static const hslhdsa_test_vector_t hslhdsa_test_vector_shake_192f=
{
    "SLH-DSA-SHAKE-192f",HSLHDSA_SHAKE_192F_PUBLIC_KEY_BYTES,HSLHDSA_SHAKE_192F_SECRET_KEY_BYTES,
    HSLHDSA_SHAKE_192F_SEED_BYTES,HSLHDSA_SHAKE_192F_SIGNATURE_BYTES,HSLHDSA_SHAKE_192F_RANDOMIZER_BYTES,
    false,false,
    hslhdsa_shake_192f_keypair,hslhdsa_shake_192f_keypair_derand,hslhdsa_shake_192f_sign,
    hslhdsa_shake_192f_sign_derand,hslhdsa_shake_192f_verify,
    hslhdsa_test_shake_192f_keygen_seed,hslhdsa_test_shake_192f_keygen_public_key,hslhdsa_test_shake_192f_keygen_secret_key,
    hslhdsa_test_shake_192f_sign_secret_key,hslhdsa_test_shake_192f_sign_message,hslhdsa_test_shake_192f_sign_signature
};

static const hslhdsa_test_vector_t hslhdsa_test_vector_shake_256s=
{
    "SLH-DSA-SHAKE-256s",HSLHDSA_SHAKE_256S_PUBLIC_KEY_BYTES,HSLHDSA_SHAKE_256S_SECRET_KEY_BYTES,
    HSLHDSA_SHAKE_256S_SEED_BYTES,HSLHDSA_SHAKE_256S_SIGNATURE_BYTES,HSLHDSA_SHAKE_256S_RANDOMIZER_BYTES,
    false,false,
    hslhdsa_shake_256s_keypair,hslhdsa_shake_256s_keypair_derand,hslhdsa_shake_256s_sign,
    hslhdsa_shake_256s_sign_derand,hslhdsa_shake_256s_verify,
    hslhdsa_test_shake_256s_keygen_seed,hslhdsa_test_shake_256s_keygen_public_key,hslhdsa_test_shake_256s_keygen_secret_key,
    hslhdsa_test_shake_256s_sign_secret_key,hslhdsa_test_shake_256s_sign_message,hslhdsa_test_shake_256s_sign_signature
};

static const hslhdsa_test_vector_t hslhdsa_test_vector_shake_256f=
{
    "SLH-DSA-SHAKE-256f",HSLHDSA_SHAKE_256F_PUBLIC_KEY_BYTES,HSLHDSA_SHAKE_256F_SECRET_KEY_BYTES,
    HSLHDSA_SHAKE_256F_SEED_BYTES,HSLHDSA_SHAKE_256F_SIGNATURE_BYTES,HSLHDSA_SHAKE_256F_RANDOMIZER_BYTES,
    false,false,
    hslhdsa_shake_256f_keypair,hslhdsa_shake_256f_keypair_derand,hslhdsa_shake_256f_sign,
    hslhdsa_shake_256f_sign_derand,hslhdsa_shake_256f_verify,
    hslhdsa_test_shake_256f_keygen_seed,hslhdsa_test_shake_256f_keygen_public_key,hslhdsa_test_shake_256f_keygen_secret_key,
    hslhdsa_test_shake_256f_sign_secret_key,hslhdsa_test_shake_256f_sign_message,hslhdsa_test_shake_256f_sign_signature
};

static const hslhdsa_test_vector_t *hslhdsa_test_vectors[]=
{
    &hslhdsa_test_vector_sha2_128s,
    &hslhdsa_test_vector_sha2_128f,
    &hslhdsa_test_vector_sha2_192s,
    &hslhdsa_test_vector_sha2_192f,
    &hslhdsa_test_vector_sha2_256s,
    &hslhdsa_test_vector_sha2_256f,
    &hslhdsa_test_vector_shake_128s,
    &hslhdsa_test_vector_shake_128f,
    &hslhdsa_test_vector_shake_192s,
    &hslhdsa_test_vector_shake_192f,
    &hslhdsa_test_vector_shake_256s,
    &hslhdsa_test_vector_shake_256f,
};

int main(void)
{
    bool result=true;

    for(size_t i=0; i<sizeof(hslhdsa_test_vectors)/sizeof(hslhdsa_test_vectors[0]); i++)
    {
        result=hslhdsa_test_vector(hslhdsa_test_vectors[i]) && result;
    }

    /* 不同参数集之间不能互相验签 */
    result=hslhdsa_test_wrong_parameter_set(&hslhdsa_test_vector_sha2_128s,&hslhdsa_test_vector_sha2_128f) && result;
    result=hslhdsa_test_wrong_parameter_set(&hslhdsa_test_vector_sha2_128f,&hslhdsa_test_vector_sha2_128s) && result;

    if(result)
    {
        printf("SLH-DSA tests passed.\n");
        return 0;
    }
    printf("SLH-DSA tests failed.\n");
    return 1;
}
