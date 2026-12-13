/*
 * hbox 单元测试
 * 测试内容按组件/子组件拆分。
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "hbox.h"
#include "hcrypto/hsecurezero.h"
#include "hmldsa_mu_test_vectors.h"

/*
 * ML-DSA(FIPS 204)external-mu已知答案与自洽测试。
 * 固定KAT来自OpenSSL evpmd_ml_dsa_mu.txt。
 */

#define HMLDSA_MU_TEST_CHECK(condition) \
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
} hmldsa_mu_test_buffer_t;

static bool hmldsa_mu_test_buffer_decode(hmldsa_mu_test_buffer_t *buffer,const char *hex)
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

static void hmldsa_mu_test_buffer_free(hmldsa_mu_test_buffer_t *buffer)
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
    bool (*mu)(const uint8_t *,const uint8_t *,size_t,const uint8_t *,size_t,uint8_t *);
    bool (*sign_mu)(uint8_t *,const uint8_t *,const uint8_t *);
    bool (*sign_mu_derand)(uint8_t *,const uint8_t *,const uint8_t *,const uint8_t *);
    bool (*verify_mu)(const uint8_t *,const uint8_t *,const uint8_t *);
    bool (*sign_ctx_derand)(uint8_t *,const uint8_t *,size_t,const uint8_t *,size_t,const uint8_t *,const uint8_t *);
} hmldsa_mu_test_vector_t;

static bool hmldsa_mu_test_kat(void)
{
    static const struct
    {
        const char *message;
        const char *context;
        const char *mu;
    } cases[]=
    {
        {hmldsa_mu_test_case1_message,hmldsa_mu_test_case1_context,hmldsa_mu_test_case1_mu},
        {hmldsa_mu_test_case2_message,hmldsa_mu_test_case2_context,hmldsa_mu_test_case2_mu},
        {hmldsa_mu_test_case3_message,hmldsa_mu_test_case3_context,hmldsa_mu_test_case3_mu},
    };
    hmldsa_mu_test_buffer_t public_key={0};
    uint8_t mu[HMLDSA_MU_BYTES];
    bool result=false;

    HMLDSA_MU_TEST_CHECK(hmldsa_mu_test_buffer_decode(&public_key,hmldsa_mu_test_public_key));
    HMLDSA_MU_TEST_CHECK(public_key.length==HMLDSA44_PUBLIC_KEY_BYTES);

    for(size_t i=0; i<sizeof(cases)/sizeof(cases[0]); i++)
    {
        hmldsa_mu_test_buffer_t message={0};
        hmldsa_mu_test_buffer_t context={0};
        hmldsa_mu_test_buffer_t expected={0};

        HMLDSA_MU_TEST_CHECK(hmldsa_mu_test_buffer_decode(&message,cases[i].message));
        HMLDSA_MU_TEST_CHECK(hmldsa_mu_test_buffer_decode(&context,cases[i].context));
        HMLDSA_MU_TEST_CHECK(hmldsa_mu_test_buffer_decode(&expected,cases[i].mu));
        HMLDSA_MU_TEST_CHECK(expected.length==HMLDSA_MU_BYTES);

        memset(mu,0,sizeof(mu));
        HMLDSA_MU_TEST_CHECK(hmldsa44_mu(public_key.data,message.data,message.length,context.data,context.length,mu));
        HMLDSA_MU_TEST_CHECK(memcmp(mu,expected.data,HMLDSA_MU_BYTES)==0);

        /* 不同上下文产生不同mu */
        HMLDSA_MU_TEST_CHECK(hmldsa44_mu(public_key.data,message.data,message.length,NULL,0,mu));
        if(context.length!=0)
        {
            HMLDSA_MU_TEST_CHECK(memcmp(mu,expected.data,HMLDSA_MU_BYTES)!=0);
        }

        hmldsa_mu_test_buffer_free(&message);
        hmldsa_mu_test_buffer_free(&context);
        hmldsa_mu_test_buffer_free(&expected);
    }

    /* 非法参数 */
    {
        uint8_t message[1]= {0};
        uint8_t context[HMLDSA_MAX_CONTEXT_BYTES+1]= {0};
        HMLDSA_MU_TEST_CHECK(!hmldsa44_mu(NULL,message,sizeof(message),NULL,0,mu));
        HMLDSA_MU_TEST_CHECK(!hmldsa44_mu(public_key.data,message,sizeof(message),NULL,0,NULL));
        HMLDSA_MU_TEST_CHECK(!hmldsa44_mu(public_key.data,NULL,1,NULL,0,mu));
        HMLDSA_MU_TEST_CHECK(!hmldsa44_mu(public_key.data,message,sizeof(message),NULL,1,mu));
        HMLDSA_MU_TEST_CHECK(!hmldsa44_mu(public_key.data,message,sizeof(message),context,HMLDSA_MAX_CONTEXT_BYTES+1,mu));
    }

    result=true;

    hmldsa_mu_test_buffer_free(&public_key);
    return result;
}

static bool hmldsa_mu_test_roundtrip(const hmldsa_mu_test_vector_t *vector)
{
    uint8_t seed[HMLDSA_SEED_BYTES];
    uint8_t randomizer[HMLDSA_RANDOMIZER_BYTES];
    uint8_t context[HMLDSA_MAX_CONTEXT_BYTES];
    static const uint8_t message[]="ML-DSA external-mu roundtrip message";
    static const uint8_t other_context[]="other-context";
    uint8_t mu[HMLDSA_MU_BYTES];
    uint8_t other_mu[HMLDSA_MU_BYTES];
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
        seed[i]=(uint8_t)(i+1);
    }
    for(size_t i=0;i<sizeof(randomizer);i++)
    {
        randomizer[i]=0;
    }
    for(size_t i=0;i<sizeof(context);i++)
    {
        context[i]=(uint8_t)i;
    }

    HMLDSA_MU_TEST_CHECK(vector->keypair_derand(public_key,secret_key,seed));

    /* 外部mu签名的结果必须与消息接口一致 */
    HMLDSA_MU_TEST_CHECK(vector->mu(public_key,message,sizeof(message)-1,context,sizeof(context),mu));
    HMLDSA_MU_TEST_CHECK(vector->sign_mu_derand(signature,mu,secret_key,randomizer));
    HMLDSA_MU_TEST_CHECK(vector->sign_ctx_derand(signature2,message,sizeof(message)-1,context,sizeof(context),secret_key,randomizer));
    HMLDSA_MU_TEST_CHECK(memcmp(signature,signature2,vector->signature_bytes)==0);
    HMLDSA_MU_TEST_CHECK(vector->verify_mu(signature,mu,public_key));

    /* 空上下文 */
    HMLDSA_MU_TEST_CHECK(vector->mu(public_key,message,sizeof(message)-1,NULL,0,mu));
    HMLDSA_MU_TEST_CHECK(vector->sign_mu_derand(signature,mu,secret_key,randomizer));
    HMLDSA_MU_TEST_CHECK(vector->sign_ctx_derand(signature2,message,sizeof(message)-1,NULL,0,secret_key,randomizer));
    HMLDSA_MU_TEST_CHECK(memcmp(signature,signature2,vector->signature_bytes)==0);
    HMLDSA_MU_TEST_CHECK(vector->verify_mu(signature,mu,public_key));

    /* 单字节上下文 */
    HMLDSA_MU_TEST_CHECK(vector->mu(public_key,message,sizeof(message)-1,context,1,mu));
    HMLDSA_MU_TEST_CHECK(vector->sign_mu(signature,mu,secret_key));
    HMLDSA_MU_TEST_CHECK(vector->verify_mu(signature,mu,public_key));

    /* 空消息(NULL,0) */
    HMLDSA_MU_TEST_CHECK(vector->mu(public_key,NULL,0,context,sizeof(context),mu));
    HMLDSA_MU_TEST_CHECK(vector->sign_mu(signature,mu,secret_key));
    HMLDSA_MU_TEST_CHECK(vector->verify_mu(signature,mu,public_key));

    /* mu被篡改 */
    HMLDSA_MU_TEST_CHECK(vector->mu(public_key,message,sizeof(message)-1,context,sizeof(context),mu));
    HMLDSA_MU_TEST_CHECK(vector->sign_mu_derand(signature,mu,secret_key,randomizer));
    memcpy(other_mu,mu,sizeof(other_mu));
    other_mu[0]^=0x01;
    HMLDSA_MU_TEST_CHECK(!vector->verify_mu(signature,other_mu,public_key));
    memcpy(other_mu,mu,sizeof(other_mu));
    other_mu[HMLDSA_MU_BYTES-1]^=0x01;
    HMLDSA_MU_TEST_CHECK(!vector->verify_mu(signature,other_mu,public_key));

    /* 不同上下文产生的mu不能验证原签名 */
    HMLDSA_MU_TEST_CHECK(vector->mu(public_key,message,sizeof(message)-1,other_context,sizeof(other_context)-1,other_mu));
    HMLDSA_MU_TEST_CHECK(memcmp(mu,other_mu,HMLDSA_MU_BYTES)!=0);
    HMLDSA_MU_TEST_CHECK(!vector->verify_mu(signature,other_mu,public_key));

    /* 签名被篡改 */
    signature[0]^=0x01;
    HMLDSA_MU_TEST_CHECK(!vector->verify_mu(signature,mu,public_key));
    signature[0]^=0x01;
    HMLDSA_MU_TEST_CHECK(vector->verify_mu(signature,mu,public_key));

    /* 公钥被篡改 */
    memcpy(tampered_public_key,public_key,vector->public_key_bytes);
    tampered_public_key[vector->public_key_bytes/2]^=0x01;
    HMLDSA_MU_TEST_CHECK(!vector->verify_mu(signature,mu,tampered_public_key));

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

static bool hmldsa_mu_test_errors(const hmldsa_mu_test_vector_t *vector)
{
    uint8_t seed[HMLDSA_SEED_BYTES]={0};
    uint8_t randomizer[HMLDSA_RANDOMIZER_BYTES]={0};
    uint8_t magic_message[1]={0};
    uint8_t mu[HMLDSA_MU_BYTES]={0};
    uint8_t context[HMLDSA_MAX_CONTEXT_BYTES+1]={0};
    uint8_t *public_key=(uint8_t *)hmalloc(vector->public_key_bytes);
    uint8_t *secret_key=(uint8_t *)hmalloc(vector->secret_key_bytes);
    uint8_t *signature=(uint8_t *)hmalloc(vector->signature_bytes);
    bool result=false;

    if((public_key==NULL) || (secret_key==NULL) || (signature==NULL))
    {
        goto cleanup;
    }

    HMLDSA_MU_TEST_CHECK(vector->keypair_derand(public_key,secret_key,seed));

    HMLDSA_MU_TEST_CHECK(!vector->mu(NULL,magic_message,sizeof(magic_message),NULL,0,mu));
    HMLDSA_MU_TEST_CHECK(!vector->mu(public_key,magic_message,sizeof(magic_message),NULL,0,NULL));
    HMLDSA_MU_TEST_CHECK(!vector->mu(public_key,NULL,1,NULL,0,mu));
    HMLDSA_MU_TEST_CHECK(!vector->mu(public_key,magic_message,sizeof(magic_message),NULL,1,mu));
    HMLDSA_MU_TEST_CHECK(!vector->mu(public_key,magic_message,sizeof(magic_message),context,HMLDSA_MAX_CONTEXT_BYTES+1,mu));

    HMLDSA_MU_TEST_CHECK(!vector->sign_mu(NULL,mu,secret_key));
    HMLDSA_MU_TEST_CHECK(!vector->sign_mu(signature,NULL,secret_key));
    HMLDSA_MU_TEST_CHECK(!vector->sign_mu(signature,mu,NULL));
    HMLDSA_MU_TEST_CHECK(!vector->sign_mu_derand(signature,mu,secret_key,NULL));

    HMLDSA_MU_TEST_CHECK(!vector->verify_mu(NULL,mu,public_key));
    HMLDSA_MU_TEST_CHECK(!vector->verify_mu(signature,NULL,public_key));
    HMLDSA_MU_TEST_CHECK(!vector->verify_mu(signature,mu,NULL));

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

static const hmldsa_mu_test_vector_t hmldsa_mu_test_vector_44=
{
    "ML-DSA-44",HMLDSA44_PUBLIC_KEY_BYTES,HMLDSA44_SECRET_KEY_BYTES,HMLDSA44_SIGNATURE_BYTES,
    hmldsa44_keypair_derand,hmldsa44_mu,hmldsa44_sign_mu,hmldsa44_sign_mu_derand,hmldsa44_verify_mu,hmldsa44_sign_ctx_derand
};

static const hmldsa_mu_test_vector_t hmldsa_mu_test_vector_65=
{
    "ML-DSA-65",HMLDSA65_PUBLIC_KEY_BYTES,HMLDSA65_SECRET_KEY_BYTES,HMLDSA65_SIGNATURE_BYTES,
    hmldsa65_keypair_derand,hmldsa65_mu,hmldsa65_sign_mu,hmldsa65_sign_mu_derand,hmldsa65_verify_mu,hmldsa65_sign_ctx_derand
};

static const hmldsa_mu_test_vector_t hmldsa_mu_test_vector_87=
{
    "ML-DSA-87",HMLDSA87_PUBLIC_KEY_BYTES,HMLDSA87_SECRET_KEY_BYTES,HMLDSA87_SIGNATURE_BYTES,
    hmldsa87_keypair_derand,hmldsa87_mu,hmldsa87_sign_mu,hmldsa87_sign_mu_derand,hmldsa87_verify_mu,hmldsa87_sign_ctx_derand
};

static bool hmldsa_mu_test_vector(const hmldsa_mu_test_vector_t *vector)
{
    printf("ML-DSA external-mu test: %s\n",vector->name);
    HMLDSA_MU_TEST_CHECK(hmldsa_mu_test_roundtrip(vector));
    HMLDSA_MU_TEST_CHECK(hmldsa_mu_test_errors(vector));
    return true;
}

int main(void)
{
    bool result=true;

    result=hmldsa_mu_test_kat() && result;
    result=hmldsa_mu_test_vector(&hmldsa_mu_test_vector_44) && result;
    result=hmldsa_mu_test_vector(&hmldsa_mu_test_vector_65) && result;
    result=hmldsa_mu_test_vector(&hmldsa_mu_test_vector_87) && result;

    if(result)
    {
        printf("ML-DSA external-mu tests passed.\n");
        return 0;
    }
    printf("ML-DSA external-mu tests failed.\n");
    return 1;
}
