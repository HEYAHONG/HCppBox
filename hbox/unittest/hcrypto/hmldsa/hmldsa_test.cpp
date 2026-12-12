/*
 * hbox 单元测试
 * 测试内容按组件/子组件拆分。
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "hbox.h"
#include "hcrypto/hsecurezero.h"
#include "hmldsa_test_vectors.h"

/*
 * ML-DSA(FIPS 204)已知答案与自洽测试。
 * 密钥生成、确定性签名与验签向量来自OpenSSL evppkey_ml_dsa_*测试数据
 * (ACVP ML-DSA FIPS 204)。
 */

static_assert(HMLDSA44_PUBLIC_KEY_BYTES==1312,"ML-DSA-44 public key size");
static_assert(HMLDSA44_SECRET_KEY_BYTES==2560,"ML-DSA-44 secret key size");
static_assert(HMLDSA44_SIGNATURE_BYTES==2420,"ML-DSA-44 signature size");
static_assert(HMLDSA65_PUBLIC_KEY_BYTES==1952,"ML-DSA-65 public key size");
static_assert(HMLDSA65_SECRET_KEY_BYTES==4032,"ML-DSA-65 secret key size");
static_assert(HMLDSA65_SIGNATURE_BYTES==3309,"ML-DSA-65 signature size");
static_assert(HMLDSA87_PUBLIC_KEY_BYTES==2592,"ML-DSA-87 public key size");
static_assert(HMLDSA87_SECRET_KEY_BYTES==4896,"ML-DSA-87 secret key size");
static_assert(HMLDSA87_SIGNATURE_BYTES==4627,"ML-DSA-87 signature size");

#define HMLDSA_TEST_CHECK(condition) \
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
} hmldsa_test_buffer_t;

static bool hmldsa_test_buffer_decode(hmldsa_test_buffer_t *buffer,const char *hex)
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

static void hmldsa_test_buffer_free(hmldsa_test_buffer_t *buffer)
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
    size_t signature_bytes;
    bool (*keypair_derand)(uint8_t *,uint8_t *,const uint8_t *);
    bool (*sign_derand)(uint8_t *,const uint8_t *,size_t,const uint8_t *,const uint8_t *);
    bool (*sign_ctx_derand)(uint8_t *,const uint8_t *,size_t,const uint8_t *,size_t,const uint8_t *,const uint8_t *);
    bool (*sign)(uint8_t *,const uint8_t *,size_t,const uint8_t *);
    bool (*verify)(const uint8_t *,const uint8_t *,size_t,const uint8_t *);
    bool (*verify_ctx)(const uint8_t *,const uint8_t *,size_t,const uint8_t *,size_t,const uint8_t *);
    const char *keygen_seed;
    const char *keygen_public_key;
    const char *keygen_secret_key;
    const char *sign_secret_key;
    const char *sign_message;
    const char *sign_context;
    const char *sign_signature;
    const char *verify_public_key;
    const char *verify_message;
    const char *verify_context;
    const char *verify_signature;
} hmldsa_test_vector_t;

static bool hmldsa_test_keygen(const hmldsa_test_vector_t *vector)
{
    hmldsa_test_buffer_t seed={0};
    hmldsa_test_buffer_t expected_public_key={0};
    hmldsa_test_buffer_t expected_secret_key={0};
    uint8_t *public_key=(uint8_t *)hmalloc(vector->public_key_bytes);
    uint8_t *secret_key=(uint8_t *)hmalloc(vector->secret_key_bytes);
    uint8_t *public_key2=(uint8_t *)hmalloc(vector->public_key_bytes);
    uint8_t *secret_key2=(uint8_t *)hmalloc(vector->secret_key_bytes);
    bool result=false;

    if((public_key==NULL) || (secret_key==NULL) || (public_key2==NULL) || (secret_key2==NULL))
    {
        goto cleanup;
    }

    HMLDSA_TEST_CHECK(hmldsa_test_buffer_decode(&seed,vector->keygen_seed));
    HMLDSA_TEST_CHECK(hmldsa_test_buffer_decode(&expected_public_key,vector->keygen_public_key));
    HMLDSA_TEST_CHECK(hmldsa_test_buffer_decode(&expected_secret_key,vector->keygen_secret_key));
    HMLDSA_TEST_CHECK(seed.length==HMLDSA_SEED_BYTES);
    HMLDSA_TEST_CHECK(expected_public_key.length==vector->public_key_bytes);
    HMLDSA_TEST_CHECK(expected_secret_key.length==vector->secret_key_bytes);

    HMLDSA_TEST_CHECK(vector->keypair_derand(public_key,secret_key,seed.data));
    HMLDSA_TEST_CHECK(memcmp(public_key,expected_public_key.data,vector->public_key_bytes)==0);
    HMLDSA_TEST_CHECK(memcmp(secret_key,expected_secret_key.data,vector->secret_key_bytes)==0);

    HMLDSA_TEST_CHECK(vector->keypair_derand(public_key2,secret_key2,seed.data));
    HMLDSA_TEST_CHECK(memcmp(public_key2,public_key,vector->public_key_bytes)==0);
    HMLDSA_TEST_CHECK(memcmp(secret_key2,secret_key,vector->secret_key_bytes)==0);

    result=true;

cleanup:
    hmldsa_test_buffer_free(&seed);
    hmldsa_test_buffer_free(&expected_public_key);
    hmldsa_test_buffer_free(&expected_secret_key);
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

static bool hmldsa_test_sign(const hmldsa_test_vector_t *vector)
{
    hmldsa_test_buffer_t secret_key={0};
    hmldsa_test_buffer_t message={0};
    hmldsa_test_buffer_t context={0};
    hmldsa_test_buffer_t expected_signature={0};
    uint8_t randomizer[HMLDSA_RANDOMIZER_BYTES]={0};
    uint8_t *signature=(uint8_t *)hmalloc(vector->signature_bytes);
    uint8_t *signature2=(uint8_t *)hmalloc(vector->signature_bytes);
    bool result=false;

    if((signature==NULL) || (signature2==NULL))
    {
        goto cleanup;
    }

    HMLDSA_TEST_CHECK(hmldsa_test_buffer_decode(&secret_key,vector->sign_secret_key));
    HMLDSA_TEST_CHECK(hmldsa_test_buffer_decode(&message,vector->sign_message));
    HMLDSA_TEST_CHECK(hmldsa_test_buffer_decode(&context,vector->sign_context));
    HMLDSA_TEST_CHECK(hmldsa_test_buffer_decode(&expected_signature,vector->sign_signature));
    HMLDSA_TEST_CHECK(secret_key.length==vector->secret_key_bytes);
    HMLDSA_TEST_CHECK(expected_signature.length==vector->signature_bytes);

    HMLDSA_TEST_CHECK(vector->sign_ctx_derand(signature,message.data,message.length,context.data,context.length,secret_key.data,randomizer));
    HMLDSA_TEST_CHECK(memcmp(signature,expected_signature.data,vector->signature_bytes)==0);

    HMLDSA_TEST_CHECK(vector->sign_ctx_derand(signature2,message.data,message.length,context.data,context.length,secret_key.data,randomizer));
    HMLDSA_TEST_CHECK(memcmp(signature2,signature,vector->signature_bytes)==0);

    result=true;

cleanup:
    hmldsa_test_buffer_free(&secret_key);
    hmldsa_test_buffer_free(&message);
    hmldsa_test_buffer_free(&context);
    hmldsa_test_buffer_free(&expected_signature);
    if(signature!=NULL)
    {
        hfree(signature);
    }
    if(signature2!=NULL)
    {
        hfree(signature2);
    }
    return result;
}

static bool hmldsa_test_verify(const hmldsa_test_vector_t *vector)
{
    hmldsa_test_buffer_t public_key={0};
    hmldsa_test_buffer_t message={0};
    hmldsa_test_buffer_t context={0};
    hmldsa_test_buffer_t signature={0};
    uint8_t *tampered=(uint8_t *)hmalloc(vector->signature_bytes);
    uint8_t *tampered_public_key=(uint8_t *)hmalloc(vector->public_key_bytes);
    bool result=false;

    if((tampered==NULL) || (tampered_public_key==NULL))
    {
        goto cleanup;
    }

    HMLDSA_TEST_CHECK(hmldsa_test_buffer_decode(&public_key,vector->verify_public_key));
    HMLDSA_TEST_CHECK(hmldsa_test_buffer_decode(&message,vector->verify_message));
    HMLDSA_TEST_CHECK(hmldsa_test_buffer_decode(&context,vector->verify_context));
    HMLDSA_TEST_CHECK(hmldsa_test_buffer_decode(&signature,vector->verify_signature));
    HMLDSA_TEST_CHECK(public_key.length==vector->public_key_bytes);
    HMLDSA_TEST_CHECK(signature.length==vector->signature_bytes);

    HMLDSA_TEST_CHECK(vector->verify_ctx(signature.data,message.data,message.length,context.data,context.length,public_key.data));
    if(context.length==0)
    {
        HMLDSA_TEST_CHECK(vector->verify(signature.data,message.data,message.length,public_key.data));
    }
    else
    {
        HMLDSA_TEST_CHECK(!vector->verify(signature.data,message.data,message.length,public_key.data));
    }

    memcpy(tampered,signature.data,vector->signature_bytes);
    tampered[vector->signature_bytes-1]^=0x01;
    HMLDSA_TEST_CHECK(!vector->verify_ctx(tampered,message.data,message.length,context.data,context.length,public_key.data));

    memcpy(tampered_public_key,public_key.data,vector->public_key_bytes);
    tampered_public_key[0]^=0x01;
    HMLDSA_TEST_CHECK(!vector->verify_ctx(signature.data,message.data,message.length,context.data,context.length,tampered_public_key));

    if(message.length>0)
    {
        message.data[0]^=0x01;
        HMLDSA_TEST_CHECK(!vector->verify_ctx(signature.data,message.data,message.length,context.data,context.length,public_key.data));
        message.data[0]^=0x01;
    }

    result=true;

cleanup:
    hmldsa_test_buffer_free(&public_key);
    hmldsa_test_buffer_free(&message);
    hmldsa_test_buffer_free(&context);
    hmldsa_test_buffer_free(&signature);
    if(tampered!=NULL)
    {
        hfree(tampered);
    }
    if(tampered_public_key!=NULL)
    {
        hfree(tampered_public_key);
    }
    return result;
}

static bool hmldsa_test_roundtrip(const hmldsa_test_vector_t *vector)
{
    static const uint8_t message[]="ML-DSA roundtrip message";
    static const uint8_t context[]="roundtrip-context";
    uint8_t seed[HMLDSA_SEED_BYTES];
    uint8_t randomizer[HMLDSA_RANDOMIZER_BYTES]={0};
    uint8_t *public_key=(uint8_t *)hmalloc(vector->public_key_bytes);
    uint8_t *secret_key=(uint8_t *)hmalloc(vector->secret_key_bytes);
    uint8_t *signature=(uint8_t *)hmalloc(vector->signature_bytes);
    uint8_t *signature2=(uint8_t *)hmalloc(vector->signature_bytes);
    uint8_t *tampered_public_key=(uint8_t *)hmalloc(vector->public_key_bytes);
    bool result=false;

    if((public_key==NULL) || (secret_key==NULL) || (signature==NULL) || (signature2==NULL) || (tampered_public_key==NULL))
    {
        goto cleanup;
    }

    for(size_t i=0; i<sizeof(seed); i++)
    {
        seed[i]=(uint8_t)i;
    }

    HMLDSA_TEST_CHECK(vector->keypair_derand(public_key,secret_key,seed));

    HMLDSA_TEST_CHECK(vector->sign_derand(signature,message,sizeof(message)-1,secret_key,randomizer));
    HMLDSA_TEST_CHECK(vector->verify(signature,message,sizeof(message)-1,public_key));
    HMLDSA_TEST_CHECK(!vector->verify(signature,message,sizeof(message)-2,public_key));

    HMLDSA_TEST_CHECK(vector->sign_ctx_derand(signature2,message,sizeof(message)-1,context,sizeof(context)-1,secret_key,randomizer));
    HMLDSA_TEST_CHECK(vector->verify_ctx(signature2,message,sizeof(message)-1,context,sizeof(context)-1,public_key));
    HMLDSA_TEST_CHECK(!vector->verify(signature2,message,sizeof(message)-1,public_key));
    HMLDSA_TEST_CHECK(!vector->verify_ctx(signature2,message,sizeof(message)-1,context,sizeof(context)-2,public_key));

    HMLDSA_TEST_CHECK(vector->sign(signature,message,sizeof(message)-1,secret_key));
    HMLDSA_TEST_CHECK(vector->verify(signature,message,sizeof(message)-1,public_key));

    signature[vector->signature_bytes/2]^=0x01;
    HMLDSA_TEST_CHECK(!vector->verify(signature,message,sizeof(message)-1,public_key));
    signature[vector->signature_bytes/2]^=0x01;
    HMLDSA_TEST_CHECK(vector->verify(signature,message,sizeof(message)-1,public_key));

    memcpy(tampered_public_key,public_key,vector->public_key_bytes);
    tampered_public_key[vector->public_key_bytes/2]^=0x01;
    HMLDSA_TEST_CHECK(!vector->verify(signature,message,sizeof(message)-1,tampered_public_key));

    result=true;

cleanup:
    if(public_key!=NULL)
    {
        hfree(public_key);
    }
    if(secret_key!=NULL)
    {
        hsecure_zero(secret_key,vector->secret_key_bytes);
        hfree(secret_key);
    }
    if(signature!=NULL)
    {
        hfree(signature);
    }
    if(signature2!=NULL)
    {
        hfree(signature2);
    }
    if(tampered_public_key!=NULL)
    {
        hfree(tampered_public_key);
    }
    return result;
}

static bool hmldsa_test_errors(const hmldsa_test_vector_t *vector)
{
    uint8_t seed[HMLDSA_SEED_BYTES]={0};
    uint8_t message[1]={0};
    uint8_t context[HMLDSA_MAX_CONTEXT_BYTES+1]={0};
    uint8_t randomizer[HMLDSA_RANDOMIZER_BYTES]={0};
    uint8_t *public_key=(uint8_t *)hmalloc(vector->public_key_bytes);
    uint8_t *secret_key=(uint8_t *)hmalloc(vector->secret_key_bytes);
    uint8_t *signature=(uint8_t *)hmalloc(vector->signature_bytes);
    bool result=false;

    if((public_key==NULL) || (secret_key==NULL) || (signature==NULL))
    {
        goto cleanup;
    }

    HMLDSA_TEST_CHECK(vector->keypair_derand(public_key,secret_key,seed));

    HMLDSA_TEST_CHECK(!vector->keypair_derand(NULL,secret_key,seed));
    HMLDSA_TEST_CHECK(!vector->keypair_derand(public_key,NULL,seed));
    HMLDSA_TEST_CHECK(!vector->keypair_derand(public_key,secret_key,NULL));

    HMLDSA_TEST_CHECK(!vector->sign_derand(NULL,message,sizeof(message),secret_key,randomizer));
    HMLDSA_TEST_CHECK(!vector->sign_derand(signature,message,sizeof(message),NULL,randomizer));
    HMLDSA_TEST_CHECK(!vector->sign_derand(signature,message,sizeof(message),secret_key,NULL));
    HMLDSA_TEST_CHECK(!vector->sign_derand(signature,NULL,1,secret_key,randomizer));

    HMLDSA_TEST_CHECK(!vector->verify(NULL,message,sizeof(message),public_key));
    HMLDSA_TEST_CHECK(!vector->verify(signature,message,sizeof(message),NULL));
    HMLDSA_TEST_CHECK(!vector->verify(signature,NULL,1,public_key));

    HMLDSA_TEST_CHECK(!vector->sign_ctx_derand(signature,message,sizeof(message),context,HMLDSA_MAX_CONTEXT_BYTES+1,secret_key,randomizer));
    HMLDSA_TEST_CHECK(!vector->sign_ctx_derand(signature,message,sizeof(message),NULL,1,secret_key,randomizer));
    HMLDSA_TEST_CHECK(!vector->verify_ctx(signature,message,sizeof(message),context,HMLDSA_MAX_CONTEXT_BYTES+1,public_key));
    HMLDSA_TEST_CHECK(!vector->verify_ctx(signature,message,sizeof(message),NULL,1,public_key));

    result=true;

cleanup:
    if(public_key!=NULL)
    {
        hfree(public_key);
    }
    if(secret_key!=NULL)
    {
        hsecure_zero(secret_key,vector->secret_key_bytes);
        hfree(secret_key);
    }
    if(signature!=NULL)
    {
        hfree(signature);
    }
    return result;
}

static const hmldsa_test_vector_t hmldsa_test_vector_44=
{
    "ML-DSA-44",HMLDSA44_PUBLIC_KEY_BYTES,HMLDSA44_SECRET_KEY_BYTES,HMLDSA44_SIGNATURE_BYTES,
    hmldsa44_keypair_derand,hmldsa44_sign_derand,hmldsa44_sign_ctx_derand,hmldsa44_sign,
    hmldsa44_verify,hmldsa44_verify_ctx,
    hmldsa_test_44_keygen_seed,hmldsa_test_44_keygen_public_key,hmldsa_test_44_keygen_secret_key,
    hmldsa_test_44_sign_secret_key,hmldsa_test_44_sign_message,hmldsa_test_44_sign_context,hmldsa_test_44_sign_signature,
    hmldsa_test_44_verify_public_key,hmldsa_test_44_verify_message,hmldsa_test_44_verify_context,hmldsa_test_44_verify_signature
};

static const hmldsa_test_vector_t hmldsa_test_vector_65=
{
    "ML-DSA-65",HMLDSA65_PUBLIC_KEY_BYTES,HMLDSA65_SECRET_KEY_BYTES,HMLDSA65_SIGNATURE_BYTES,
    hmldsa65_keypair_derand,hmldsa65_sign_derand,hmldsa65_sign_ctx_derand,hmldsa65_sign,
    hmldsa65_verify,hmldsa65_verify_ctx,
    hmldsa_test_65_keygen_seed,hmldsa_test_65_keygen_public_key,hmldsa_test_65_keygen_secret_key,
    hmldsa_test_65_sign_secret_key,hmldsa_test_65_sign_message,hmldsa_test_65_sign_context,hmldsa_test_65_sign_signature,
    hmldsa_test_65_verify_public_key,hmldsa_test_65_verify_message,hmldsa_test_65_verify_context,hmldsa_test_65_verify_signature
};

static const hmldsa_test_vector_t hmldsa_test_vector_87=
{
    "ML-DSA-87",HMLDSA87_PUBLIC_KEY_BYTES,HMLDSA87_SECRET_KEY_BYTES,HMLDSA87_SIGNATURE_BYTES,
    hmldsa87_keypair_derand,hmldsa87_sign_derand,hmldsa87_sign_ctx_derand,hmldsa87_sign,
    hmldsa87_verify,hmldsa87_verify_ctx,
    hmldsa_test_87_keygen_seed,hmldsa_test_87_keygen_public_key,hmldsa_test_87_keygen_secret_key,
    hmldsa_test_87_sign_secret_key,hmldsa_test_87_sign_message,hmldsa_test_87_sign_context,hmldsa_test_87_sign_signature,
    hmldsa_test_87_verify_public_key,hmldsa_test_87_verify_message,hmldsa_test_87_verify_context,hmldsa_test_87_verify_signature
};

static bool hmldsa_test_vector(const hmldsa_test_vector_t *vector)
{
    printf("ML-DSA test: %s\n",vector->name);
    HMLDSA_TEST_CHECK(hmldsa_test_keygen(vector));
    HMLDSA_TEST_CHECK(hmldsa_test_sign(vector));
    HMLDSA_TEST_CHECK(hmldsa_test_verify(vector));
    HMLDSA_TEST_CHECK(hmldsa_test_roundtrip(vector));
    HMLDSA_TEST_CHECK(hmldsa_test_errors(vector));
    return true;
}

int main(void)
{
    bool result=true;

    result=hmldsa_test_vector(&hmldsa_test_vector_44) && result;
    result=hmldsa_test_vector(&hmldsa_test_vector_65) && result;
    result=hmldsa_test_vector(&hmldsa_test_vector_87) && result;

    if(result)
    {
        printf("ML-DSA tests passed.\n");
        return 0;
    }
    printf("ML-DSA tests failed.\n");
    return 1;
}
