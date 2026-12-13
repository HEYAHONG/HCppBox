/*
 * hbox 单元测试
 * 测试内容按组件/子组件拆分。
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "hbox.h"
#include "hcrypto/hsecurezero.h"
#include "hslhdsa_ctx_test_vectors.h"

/*
 * SLH-DSA(FIPS 205)非空上下文已知答案与自洽测试。
 * 固定KAT来自OpenSSL evppkey_slh_dsa_siggen.txt中的hexcontext-string向量。
 */

#define HSLHDSA_CTX_TEST_CHECK(condition) \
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
} hslhdsa_ctx_test_buffer_t;

static bool hslhdsa_ctx_test_buffer_decode(hslhdsa_ctx_test_buffer_t *buffer,const char *hex)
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

static void hslhdsa_ctx_test_buffer_free(hslhdsa_ctx_test_buffer_t *buffer)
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
    bool (*sign_ctx)(uint8_t *,const uint8_t *,size_t,const uint8_t *,size_t,const uint8_t *);
    bool (*sign_ctx_derand)(uint8_t *,const uint8_t *,size_t,const uint8_t *,size_t,const uint8_t *,const uint8_t *);
    bool (*verify_ctx)(const uint8_t *,const uint8_t *,size_t,const uint8_t *,size_t,const uint8_t *);
    bool (*sign_derand)(uint8_t *,const uint8_t *,size_t,const uint8_t *,const uint8_t *);
    bool (*verify)(const uint8_t *,const uint8_t *,size_t,const uint8_t *);
    const char *secret_key;
    const char *message;
    const char *context;
    const char *signature;
} hslhdsa_ctx_test_vector_t;

static bool hslhdsa_ctx_test_kat(const hslhdsa_ctx_test_vector_t *vector)
{
    hslhdsa_ctx_test_buffer_t secret_key= {0};
    hslhdsa_ctx_test_buffer_t message= {0};
    hslhdsa_ctx_test_buffer_t context= {0};
    hslhdsa_ctx_test_buffer_t expected_signature= {0};
    uint8_t *signature=(uint8_t *)hmalloc(vector->signature_bytes);
    uint8_t *tampered_public_key=(uint8_t *)hmalloc(vector->public_key_bytes);
    const uint8_t *public_key;
    bool result=false;

    if((signature==NULL) || (tampered_public_key==NULL))
    {
        goto cleanup;
    }

    HSLHDSA_CTX_TEST_CHECK(hslhdsa_ctx_test_buffer_decode(&secret_key,vector->secret_key));
    HSLHDSA_CTX_TEST_CHECK(hslhdsa_ctx_test_buffer_decode(&message,vector->message));
    HSLHDSA_CTX_TEST_CHECK(hslhdsa_ctx_test_buffer_decode(&context,vector->context));
    HSLHDSA_CTX_TEST_CHECK(hslhdsa_ctx_test_buffer_decode(&expected_signature,vector->signature));
    HSLHDSA_CTX_TEST_CHECK(secret_key.length==vector->secret_key_bytes);
    HSLHDSA_CTX_TEST_CHECK(context.length!=0);
    HSLHDSA_CTX_TEST_CHECK(context.length<=HSLHDSA_MAX_CONTEXT_BYTES);
    HSLHDSA_CTX_TEST_CHECK(expected_signature.length==vector->signature_bytes);

    public_key=secret_key.data+vector->public_key_bytes;

    /* 确定性签名的opt_rand等于PK.seed(位于私钥的2*n偏移处) */
    HSLHDSA_CTX_TEST_CHECK(vector->sign_ctx_derand(signature,message.data,message.length,context.data,context.length,secret_key.data,secret_key.data+vector->public_key_bytes));
    HSLHDSA_CTX_TEST_CHECK(memcmp(signature,expected_signature.data,vector->signature_bytes)==0);

    HSLHDSA_CTX_TEST_CHECK(vector->verify_ctx(expected_signature.data,message.data,message.length,context.data,context.length,public_key));
    HSLHDSA_CTX_TEST_CHECK(!vector->verify(expected_signature.data,message.data,message.length,public_key));

    /* 上下文被篡改 */
    context.data[0]^=0x01;
    HSLHDSA_CTX_TEST_CHECK(!vector->verify_ctx(expected_signature.data,message.data,message.length,context.data,context.length,public_key));
    context.data[0]^=0x01;
    HSLHDSA_CTX_TEST_CHECK(vector->verify_ctx(expected_signature.data,message.data,message.length,context.data,context.length,public_key));

    /* 上下文长度不匹配 */
    HSLHDSA_CTX_TEST_CHECK(!vector->verify_ctx(expected_signature.data,message.data,message.length,context.data,context.length-1,public_key));
    if(context.length>1)
    {
        HSLHDSA_CTX_TEST_CHECK(!vector->verify_ctx(expected_signature.data,message.data,message.length,context.data,1,public_key));
    }

    /* 签名/消息/公钥被篡改 */
    signature[0]^=0x01;
    HSLHDSA_CTX_TEST_CHECK(!vector->verify_ctx(signature,message.data,message.length,context.data,context.length,public_key));
    signature[0]^=0x01;
    HSLHDSA_CTX_TEST_CHECK(vector->verify_ctx(signature,message.data,message.length,context.data,context.length,public_key));

    if(message.length>0)
    {
        message.data[0]^=0x01;
        HSLHDSA_CTX_TEST_CHECK(!vector->verify_ctx(signature,message.data,message.length,context.data,context.length,public_key));
        message.data[0]^=0x01;
    }

    memcpy(tampered_public_key,public_key,vector->public_key_bytes);
    tampered_public_key[0]^=0x01;
    HSLHDSA_CTX_TEST_CHECK(!vector->verify_ctx(signature,message.data,message.length,context.data,context.length,tampered_public_key));

    result=true;

cleanup:
    hslhdsa_ctx_test_buffer_free(&secret_key);
    hslhdsa_ctx_test_buffer_free(&message);
    hslhdsa_ctx_test_buffer_free(&context);
    hslhdsa_ctx_test_buffer_free(&expected_signature);
    if(signature!=NULL)
    {
        hsecure_zero(signature,vector->signature_bytes);
        hfree(signature);
    }
    if(tampered_public_key!=NULL)
    {
        hfree(tampered_public_key);
    }
    return result;
}

static bool hslhdsa_ctx_test_consistency(const hslhdsa_ctx_test_vector_t *vector)
{
    uint8_t context[1]= {0x5A};
    uint8_t *signature=(uint8_t *)hmalloc(vector->signature_bytes);
    uint8_t *signature2=(uint8_t *)hmalloc(vector->signature_bytes);
    bool result=false;

    if((signature==NULL) || (signature2==NULL))
    {
        goto cleanup;
    }

    /*
     * 空上下文:新接口必须与原有接口产生相同结果。
     * KAT向量的私钥可用于确定性签名。
     */
    {
        hslhdsa_ctx_test_buffer_t secret_key= {0};
        hslhdsa_ctx_test_buffer_t kat_message= {0};
        const uint8_t *public_key;

        HSLHDSA_CTX_TEST_CHECK(hslhdsa_ctx_test_buffer_decode(&secret_key,vector->secret_key));
        HSLHDSA_CTX_TEST_CHECK(hslhdsa_ctx_test_buffer_decode(&kat_message,vector->message));
        HSLHDSA_CTX_TEST_CHECK(secret_key.length==vector->secret_key_bytes);
        public_key=secret_key.data+vector->public_key_bytes;

        HSLHDSA_CTX_TEST_CHECK(vector->sign_derand(signature,kat_message.data,kat_message.length,secret_key.data,public_key));
        HSLHDSA_CTX_TEST_CHECK(vector->sign_ctx_derand(signature2,kat_message.data,kat_message.length,NULL,0,secret_key.data,public_key));
        HSLHDSA_CTX_TEST_CHECK(memcmp(signature,signature2,vector->signature_bytes)==0);
        HSLHDSA_CTX_TEST_CHECK(vector->verify_ctx(signature,kat_message.data,kat_message.length,NULL,0,public_key));

        /* 单字节上下文自洽 */
        HSLHDSA_CTX_TEST_CHECK(vector->sign_ctx(signature,kat_message.data,kat_message.length,context,sizeof(context),secret_key.data));
        HSLHDSA_CTX_TEST_CHECK(vector->verify_ctx(signature,kat_message.data,kat_message.length,context,sizeof(context),public_key));
        HSLHDSA_CTX_TEST_CHECK(!vector->verify(signature,kat_message.data,kat_message.length,public_key));

        hslhdsa_ctx_test_buffer_free(&secret_key);
        hslhdsa_ctx_test_buffer_free(&kat_message);
    }

    result=true;

cleanup:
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

static bool hslhdsa_ctx_test_errors(void)
{
    uint8_t signature[HSLHDSA_SHA2_128S_SIGNATURE_BYTES]={0};
    uint8_t public_key[HSLHDSA_SHA2_128S_PUBLIC_KEY_BYTES]={0};
    uint8_t secret_key[HSLHDSA_SHA2_128S_SECRET_KEY_BYTES]={0};
    uint8_t message[1]= {0};
    uint8_t context[HSLHDSA_MAX_CONTEXT_BYTES+1]= {0};
    uint8_t randomizer[HSLHDSA_SHA2_128S_RANDOMIZER_BYTES]={0};

    HSLHDSA_CTX_TEST_CHECK(!hslhdsa_sha2_128s_sign_ctx(NULL,message,sizeof(message),context,1,secret_key));
    HSLHDSA_CTX_TEST_CHECK(!hslhdsa_sha2_128s_sign_ctx(signature,message,sizeof(message),context,1,NULL));
    HSLHDSA_CTX_TEST_CHECK(!hslhdsa_sha2_128s_sign_ctx(signature,NULL,1,context,1,secret_key));
    HSLHDSA_CTX_TEST_CHECK(!hslhdsa_sha2_128s_sign_ctx(signature,message,sizeof(message),NULL,1,secret_key));
    HSLHDSA_CTX_TEST_CHECK(!hslhdsa_sha2_128s_sign_ctx(signature,message,sizeof(message),context,HSLHDSA_MAX_CONTEXT_BYTES+1,secret_key));
    HSLHDSA_CTX_TEST_CHECK(!hslhdsa_sha2_128s_sign_ctx_derand(signature,message,sizeof(message),context,1,secret_key,NULL));
    HSLHDSA_CTX_TEST_CHECK(!hslhdsa_sha2_128s_sign_ctx_derand(signature,message,sizeof(message),context,HSLHDSA_MAX_CONTEXT_BYTES+1,secret_key,randomizer));
    HSLHDSA_CTX_TEST_CHECK(!hslhdsa_sha2_128s_verify_ctx(NULL,message,sizeof(message),context,1,public_key));
    HSLHDSA_CTX_TEST_CHECK(!hslhdsa_sha2_128s_verify_ctx(signature,message,sizeof(message),context,HSLHDSA_MAX_CONTEXT_BYTES+1,public_key));
    HSLHDSA_CTX_TEST_CHECK(!hslhdsa_sha2_128s_verify_ctx(signature,message,sizeof(message),NULL,1,public_key));
    HSLHDSA_CTX_TEST_CHECK(!hslhdsa_sha2_128s_verify_ctx(signature,NULL,1,context,1,public_key));
    HSLHDSA_CTX_TEST_CHECK(!hslhdsa_sha2_128s_verify_ctx(signature,message,sizeof(message),context,1,NULL));
    return true;
}

static const hslhdsa_ctx_test_vector_t hslhdsa_ctx_test_vector_sha2_128s=
{
    "SLH-DSA-SHA2-128s",HSLHDSA_SHA2_128S_PUBLIC_KEY_BYTES,HSLHDSA_SHA2_128S_SECRET_KEY_BYTES,HSLHDSA_SHA2_128S_SIGNATURE_BYTES,
    hslhdsa_sha2_128s_sign_ctx,hslhdsa_sha2_128s_sign_ctx_derand,hslhdsa_sha2_128s_verify_ctx,
    hslhdsa_sha2_128s_sign_derand,hslhdsa_sha2_128s_verify,
    hslhdsa_ctx_test_sha2_128s_secret_key,hslhdsa_ctx_test_sha2_128s_message,hslhdsa_ctx_test_sha2_128s_context,hslhdsa_ctx_test_sha2_128s_signature
};

static const hslhdsa_ctx_test_vector_t hslhdsa_ctx_test_vector_sha2_128f=
{
    "SLH-DSA-SHA2-128f",HSLHDSA_SHA2_128F_PUBLIC_KEY_BYTES,HSLHDSA_SHA2_128F_SECRET_KEY_BYTES,HSLHDSA_SHA2_128F_SIGNATURE_BYTES,
    hslhdsa_sha2_128f_sign_ctx,hslhdsa_sha2_128f_sign_ctx_derand,hslhdsa_sha2_128f_verify_ctx,
    hslhdsa_sha2_128f_sign_derand,hslhdsa_sha2_128f_verify,
    hslhdsa_ctx_test_sha2_128f_secret_key,hslhdsa_ctx_test_sha2_128f_message,hslhdsa_ctx_test_sha2_128f_context,hslhdsa_ctx_test_sha2_128f_signature
};

static const hslhdsa_ctx_test_vector_t hslhdsa_ctx_test_vector_shake_128f=
{
    "SLH-DSA-SHAKE-128f",HSLHDSA_SHAKE_128F_PUBLIC_KEY_BYTES,HSLHDSA_SHAKE_128F_SECRET_KEY_BYTES,HSLHDSA_SHAKE_128F_SIGNATURE_BYTES,
    hslhdsa_shake_128f_sign_ctx,hslhdsa_shake_128f_sign_ctx_derand,hslhdsa_shake_128f_verify_ctx,
    hslhdsa_shake_128f_sign_derand,hslhdsa_shake_128f_verify,
    hslhdsa_ctx_test_shake_128f_secret_key,hslhdsa_ctx_test_shake_128f_message,hslhdsa_ctx_test_shake_128f_context,hslhdsa_ctx_test_shake_128f_signature
};

static const hslhdsa_ctx_test_vector_t hslhdsa_ctx_test_vector_sha2_192s=
{
    "SLH-DSA-SHA2-192s",HSLHDSA_SHA2_192S_PUBLIC_KEY_BYTES,HSLHDSA_SHA2_192S_SECRET_KEY_BYTES,HSLHDSA_SHA2_192S_SIGNATURE_BYTES,
    hslhdsa_sha2_192s_sign_ctx,hslhdsa_sha2_192s_sign_ctx_derand,hslhdsa_sha2_192s_verify_ctx,
    hslhdsa_sha2_192s_sign_derand,hslhdsa_sha2_192s_verify,
    hslhdsa_ctx_test_sha2_192s_secret_key,hslhdsa_ctx_test_sha2_192s_message,hslhdsa_ctx_test_sha2_192s_context,hslhdsa_ctx_test_sha2_192s_signature
};

static const hslhdsa_ctx_test_vector_t *hslhdsa_ctx_test_vectors[]=
{
    &hslhdsa_ctx_test_vector_sha2_128s,
    &hslhdsa_ctx_test_vector_sha2_128f,
    &hslhdsa_ctx_test_vector_shake_128f,
    &hslhdsa_ctx_test_vector_sha2_192s,
};

int main(void)
{
    bool result=true;

    for(size_t i=0; i<sizeof(hslhdsa_ctx_test_vectors)/sizeof(hslhdsa_ctx_test_vectors[0]); i++)
    {
        printf("SLH-DSA context test: %s\n",hslhdsa_ctx_test_vectors[i]->name);
        result=hslhdsa_ctx_test_kat(hslhdsa_ctx_test_vectors[i]) && result;
    }

    /* 空上下文等价性与单字节上下文自洽 */
    result=hslhdsa_ctx_test_consistency(&hslhdsa_ctx_test_vector_sha2_128f) && result;

    result=hslhdsa_ctx_test_errors() && result;

    if(result)
    {
        printf("SLH-DSA context tests passed.\n");
        return 0;
    }
    printf("SLH-DSA context tests failed.\n");
    return 1;
}
