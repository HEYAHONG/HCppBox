/*
 * hbox 单元测试
 * 测试HashML-DSA(FIPS 204)预哈希签名与验签。
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "hbox.h"
#include "hcrypto/hsecurezero.h"
#include "hmldsa_mu_test_vectors.h"

#define HMLDSA_PREHASH_TEST_CHECK(condition) \
    do \
    { \
        if(!(condition)) \
        { \
            printf("FAIL %s:%d: %s\n",__FILE__,__LINE__,#condition); \
            return false; \
        } \
    }while(0)

static bool hmldsa_prehash_test_digest(hmldsa_hash_algorithm_t hash_algorithm,const uint8_t *message,size_t message_length,uint8_t *digest,size_t *digest_length)
{
    static const uint8_t empty[1]={0};
    if(message==NULL)
    {
        if(message_length!=0)
        {
            return false;
        }
        message=empty;
    }
    switch(hash_algorithm)
    {
    case HMLDSA_HASH_SHA256:
        if(hsha2_sha256(message,message_length,digest)!=0) return false;
        *digest_length=32;
        return true;
    case HMLDSA_HASH_SHA384:
        if(hsha2_sha384(message,message_length,digest)!=0) return false;
        *digest_length=48;
        return true;
    case HMLDSA_HASH_SHA512:
        if(hsha2_sha512(message,message_length,digest)!=0) return false;
        *digest_length=64;
        return true;
    case HMLDSA_HASH_SHA224:
        if(hsha2_sha224(message,message_length,digest)!=0) return false;
        *digest_length=28;
        return true;
    case HMLDSA_HASH_SHA512_224:
        if(hsha2_sha512_224(message,message_length,digest)!=0) return false;
        *digest_length=28;
        return true;
    case HMLDSA_HASH_SHA512_256:
        if(hsha2_sha512_256(message,message_length,digest)!=0) return false;
        *digest_length=32;
        return true;
    case HMLDSA_HASH_SHA3_224:
        if(hsha3_sha224(message,message_length,digest)!=0) return false;
        *digest_length=28;
        return true;
    case HMLDSA_HASH_SHA3_256:
        if(hsha3_sha256(message,message_length,digest)!=0) return false;
        *digest_length=32;
        return true;
    case HMLDSA_HASH_SHA3_384:
        if(hsha3_sha384(message,message_length,digest)!=0) return false;
        *digest_length=48;
        return true;
    case HMLDSA_HASH_SHA3_512:
        if(hsha3_sha512(message,message_length,digest)!=0) return false;
        *digest_length=64;
        return true;
    case HMLDSA_HASH_SHAKE128:
        if(hsha3_shake128(message,message_length,digest,32)!=0) return false;
        *digest_length=32;
        return true;
    case HMLDSA_HASH_SHAKE256:
        if(hsha3_shake256(message,message_length,digest,64)!=0) return false;
        *digest_length=64;
        return true;
    default:
        return false;
    }
}

/*
 * 独立构造HashML-DSA的mu:
 * mu = SHAKE256(tr || 0x01 || len(ctx) || ctx || DER(OID) || PH(M),64)。
 */
static bool hmldsa_prehash_test_mu(const uint8_t *public_key,size_t public_key_length,const uint8_t *message,size_t message_length,hmldsa_hash_algorithm_t hash_algorithm,const uint8_t *context,size_t context_length,uint8_t mu[HMLDSA_MU_BYTES])
{
    static const uint8_t oid[11]={0x06,0x09,0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x02,0x00};
    uint8_t input[64+2+HMLDSA_MAX_CONTEXT_BYTES+11+64];
    uint8_t digest[64];
    size_t digest_length=0;
    size_t offset=0;
    if((public_key==NULL)||(mu==NULL)||(context_length>HMLDSA_MAX_CONTEXT_BYTES)||((context==NULL)&&(context_length!=0)))
    {
        return false;
    }
    if(!hmldsa_prehash_test_digest(hash_algorithm,message,message_length,digest,&digest_length))
    {
        return false;
    }
    if(hsha3_shake256(public_key,public_key_length,input,64)!=0)
    {
        return false;
    }
    offset=64;
    input[offset++]=1;
    input[offset++]=(uint8_t)context_length;
    if(context_length!=0)
    {
        memcpy(input+offset,context,context_length);
        offset+=context_length;
    }
    memcpy(input+offset,oid,sizeof(oid));
    input[offset+10]=(uint8_t)hash_algorithm;
    offset+=sizeof(oid);
    memcpy(input+offset,digest,digest_length);
    offset+=digest_length;
    if(hsha3_shake256(input,offset,mu,HMLDSA_MU_BYTES)!=0)
    {
        hsecure_zero(input,sizeof(input));
        hsecure_zero(digest,sizeof(digest));
        return false;
    }
    hsecure_zero(input,sizeof(input));
    hsecure_zero(digest,sizeof(digest));
    return true;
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
    bool (*verify)(const uint8_t *,const uint8_t *,size_t,const uint8_t *);
    bool (*verify_ctx)(const uint8_t *,const uint8_t *,size_t,const uint8_t *,size_t,const uint8_t *);
    bool (*sign_mu_derand)(uint8_t *,const uint8_t *,const uint8_t *,const uint8_t *);
    bool (*verify_mu)(const uint8_t *,const uint8_t *,const uint8_t *);
    bool (*prehash_sign)(uint8_t *,const uint8_t *,size_t,hmldsa_hash_algorithm_t,const uint8_t *,size_t,const uint8_t *);
    bool (*prehash_sign_derand)(uint8_t *,const uint8_t *,size_t,hmldsa_hash_algorithm_t,const uint8_t *,size_t,const uint8_t *,const uint8_t *);
    bool (*prehash_verify)(const uint8_t *,const uint8_t *,size_t,hmldsa_hash_algorithm_t,const uint8_t *,size_t,const uint8_t *);
} hmldsa_prehash_test_vector_t;

static bool hmldsa_prehash_test_case(const hmldsa_prehash_test_vector_t *vector,const uint8_t *public_key,const uint8_t *secret_key,const uint8_t *message,size_t message_length,hmldsa_hash_algorithm_t hash_algorithm,const uint8_t *context,size_t context_length,uint8_t *signature,uint8_t *signature2,uint8_t *other_signature,const uint8_t *randomizer)
{
    uint8_t mu[HMLDSA_MU_BYTES];
    uint8_t other_mu[HMLDSA_MU_BYTES];
    HMLDSA_PREHASH_TEST_CHECK(hmldsa_prehash_test_mu(public_key,vector->public_key_bytes,message,message_length,hash_algorithm,context,context_length,mu));
    HMLDSA_PREHASH_TEST_CHECK(vector->sign_mu_derand(signature2,mu,secret_key,randomizer));
    HMLDSA_PREHASH_TEST_CHECK(vector->prehash_sign_derand(signature,message,message_length,hash_algorithm,context,context_length,secret_key,randomizer));
    HMLDSA_PREHASH_TEST_CHECK(memcmp(signature,signature2,vector->signature_bytes)==0);
    HMLDSA_PREHASH_TEST_CHECK(vector->prehash_verify(signature,message,message_length,hash_algorithm,context,context_length,public_key));
    HMLDSA_PREHASH_TEST_CHECK(vector->verify_mu(signature,mu,public_key));
    /* 不能与pure ML-DSA混淆。 */
    HMLDSA_PREHASH_TEST_CHECK(!vector->verify_ctx(signature,message,message_length,context,context_length,public_key));
    HMLDSA_PREHASH_TEST_CHECK(!vector->verify(signature,message,message_length,public_key));
    HMLDSA_PREHASH_TEST_CHECK(vector->sign_ctx_derand(other_signature,message,message_length,context,context_length,secret_key,randomizer));
    HMLDSA_PREHASH_TEST_CHECK(!vector->prehash_verify(other_signature,message,message_length,hash_algorithm,context,context_length,public_key));
    /* 错误哈希OID/上下文/消息/签名必须拒绝。 */
    if(hash_algorithm!=HMLDSA_HASH_SHA256)
    {
        HMLDSA_PREHASH_TEST_CHECK(!vector->prehash_verify(signature,message,message_length,HMLDSA_HASH_SHA256,context,context_length,public_key));
    }
    if(hash_algorithm!=HMLDSA_HASH_SHA512)
    {
        HMLDSA_PREHASH_TEST_CHECK(!vector->prehash_verify(signature,message,message_length,HMLDSA_HASH_SHA512,context,context_length,public_key));
    }
    if(context_length==0)
    {
        static const uint8_t other_context[]={'x'};
        HMLDSA_PREHASH_TEST_CHECK(!vector->prehash_verify(signature,message,message_length,hash_algorithm,other_context,sizeof(other_context),public_key));
    }
    else
    {
        HMLDSA_PREHASH_TEST_CHECK(!vector->prehash_verify(signature,message,message_length,hash_algorithm,NULL,0,public_key));
    }
    signature[vector->signature_bytes-1]^=0x01;
    HMLDSA_PREHASH_TEST_CHECK(!vector->prehash_verify(signature,message,message_length,hash_algorithm,context,context_length,public_key));
    signature[vector->signature_bytes-1]^=0x01;
    HMLDSA_PREHASH_TEST_CHECK(vector->prehash_verify(signature,message,message_length,hash_algorithm,context,context_length,public_key));
    if(message_length!=0)
    {
        uint8_t *changed_message=(uint8_t *)hmalloc(message_length);
        HMLDSA_PREHASH_TEST_CHECK(changed_message!=NULL);
        memcpy(changed_message,message,message_length);
        changed_message[message_length/2]^=0x01;
        bool rejected=!vector->prehash_verify(signature,changed_message,message_length,hash_algorithm,context,context_length,public_key);
        hfree(changed_message);
        HMLDSA_PREHASH_TEST_CHECK(rejected);
    }
    /* 篡改mu不能通过验签。 */
    memcpy(other_mu,mu,sizeof(other_mu));
    other_mu[0]^=0x01;
    HMLDSA_PREHASH_TEST_CHECK(!vector->verify_mu(signature,other_mu,public_key));
    return true;
}

static bool hmldsa_prehash_test_kat(void)
{
    static const char expected_sha256_abc[]=
        "690bb5384499dacbf7edfed7d562acc20fe054afbe48568d16ec99420c8907f9"
        "d8c6ebd74685f18a7b8af00a3df84ed22e242ce2ed4e08325152dfdf8fa8d940";
    static const char expected_sha512_ctx[]=
        "019af504e83c457ef4dc163208c885d322ee3f7df82c9f35f5f310d52422f360"
        "a80ca06ebd285307f8855ab1469e7c74114f5be5b706341c03656ec6853ecf1e";
    static const char expected_shake256_empty[]=
        "f1f97482fdaa24b39ebc8c6b583bf1b24b4bf6c5779836a49ab692879618c07f"
        "ee94201f8c0189bbde39ee489c25061f3120190813a79dd9432b85904eff3f1e";
    static const char expected_shake128_long[]=
        "0bb7dd7a69611da3a5c1811aeacf87b9e9a6f820610c27fbf538476ea6c39076"
        "050735eefcad4f5fe4eb2e2bda40bb8316fe54c45e714b1f987396e5f996ed27";
    const char *public_key_hex=hmldsa_mu_test_public_key;
    size_t public_key_hex_length=strlen(public_key_hex);
    uint8_t *public_key=(uint8_t *)hmalloc(HMLDSA44_PUBLIC_KEY_BYTES);
    uint8_t *long_message=(uint8_t *)hmalloc(5000);
    uint8_t context[255];
    uint8_t mu[HMLDSA_MU_BYTES];
    uint8_t expected[HMLDSA_MU_BYTES];
    static const uint8_t short_context[]={'c','t','x'};
    static const uint8_t message[]={'a','b','c'};
    bool result=false;

    if((public_key==NULL)||(long_message==NULL))
    {
        goto cleanup;
    }
    HMLDSA_PREHASH_TEST_CHECK(public_key_hex_length==HMLDSA44_PUBLIC_KEY_BYTES*2);
    HMLDSA_PREHASH_TEST_CHECK(hbase16_decode(public_key,HMLDSA44_PUBLIC_KEY_BYTES,public_key_hex,public_key_hex_length)==HMLDSA44_PUBLIC_KEY_BYTES);
    for(size_t i=0;i<sizeof(context);i++)
    {
        context[i]=(uint8_t)i;
    }
    for(size_t i=0;i<5000;i++)
    {
        long_message[i]=(uint8_t)(i*7+3);
    }
    HMLDSA_PREHASH_TEST_CHECK(hmldsa_prehash_test_mu(public_key,HMLDSA44_PUBLIC_KEY_BYTES,message,sizeof(message),HMLDSA_HASH_SHA256,NULL,0,mu));
    HMLDSA_PREHASH_TEST_CHECK(hbase16_decode(expected,HMLDSA_MU_BYTES,expected_sha256_abc,strlen(expected_sha256_abc))==HMLDSA_MU_BYTES);
    HMLDSA_PREHASH_TEST_CHECK(memcmp(mu,expected,HMLDSA_MU_BYTES)==0);
    HMLDSA_PREHASH_TEST_CHECK(hmldsa_prehash_test_mu(public_key,HMLDSA44_PUBLIC_KEY_BYTES,message,sizeof(message),HMLDSA_HASH_SHA512,short_context,sizeof(short_context),mu));
    HMLDSA_PREHASH_TEST_CHECK(hbase16_decode(expected,HMLDSA_MU_BYTES,expected_sha512_ctx,strlen(expected_sha512_ctx))==HMLDSA_MU_BYTES);
    HMLDSA_PREHASH_TEST_CHECK(memcmp(mu,expected,HMLDSA_MU_BYTES)==0);
    HMLDSA_PREHASH_TEST_CHECK(hmldsa_prehash_test_mu(public_key,HMLDSA44_PUBLIC_KEY_BYTES,NULL,0,HMLDSA_HASH_SHAKE256,context,sizeof(context),mu));
    HMLDSA_PREHASH_TEST_CHECK(hbase16_decode(expected,HMLDSA_MU_BYTES,expected_shake256_empty,strlen(expected_shake256_empty))==HMLDSA_MU_BYTES);
    HMLDSA_PREHASH_TEST_CHECK(memcmp(mu,expected,HMLDSA_MU_BYTES)==0);
    HMLDSA_PREHASH_TEST_CHECK(hmldsa_prehash_test_mu(public_key,HMLDSA44_PUBLIC_KEY_BYTES,long_message,5000,HMLDSA_HASH_SHAKE128,NULL,0,mu));
    HMLDSA_PREHASH_TEST_CHECK(hbase16_decode(expected,HMLDSA_MU_BYTES,expected_shake128_long,strlen(expected_shake128_long))==HMLDSA_MU_BYTES);
    HMLDSA_PREHASH_TEST_CHECK(memcmp(mu,expected,HMLDSA_MU_BYTES)==0);
    result=true;

cleanup:
    if(public_key!=NULL) hfree(public_key);
    if(long_message!=NULL) hfree(long_message);
    return result;
}

static bool hmldsa_prehash_test_vector(const hmldsa_prehash_test_vector_t *vector,const hmldsa_hash_algorithm_t *hashes,size_t hash_count)
{
    uint8_t seed[HMLDSA_SEED_BYTES];
    uint8_t randomizer[HMLDSA_RANDOMIZER_BYTES];
    uint8_t context[]={'h','a','s','h','-','m','l','-','d','s','a','-','c','t','x'};
    uint8_t max_context[HMLDSA_MAX_CONTEXT_BYTES];
    const uint8_t message[]="abc";
    uint8_t *long_message=(uint8_t *)hmalloc(5000);
    uint8_t *public_key=(uint8_t *)hmalloc(vector->public_key_bytes);
    uint8_t *secret_key=(uint8_t *)hmalloc(vector->secret_key_bytes);
    uint8_t *signature=(uint8_t *)hmalloc(vector->signature_bytes);
    uint8_t *signature2=(uint8_t *)hmalloc(vector->signature_bytes);
    uint8_t *other_signature=(uint8_t *)hmalloc(vector->signature_bytes);
    bool result=false;

    if((long_message==NULL)||(public_key==NULL)||(secret_key==NULL)||(signature==NULL)||(signature2==NULL)||(other_signature==NULL))
    {
        goto cleanup;
    }
    for(size_t i=0;i<sizeof(seed);i++)
    {
        seed[i]=(uint8_t)(i+1);
    }
    memset(randomizer,0,sizeof(randomizer));
    for(size_t i=0;i<sizeof(max_context);i++)
    {
        max_context[i]=(uint8_t)i;
    }
    for(size_t i=0;i<5000;i++)
    {
        long_message[i]=(uint8_t)(i*7+3);
    }
    HMLDSA_PREHASH_TEST_CHECK(vector->keypair_derand(public_key,secret_key,seed));
    for(size_t i=0;i<hash_count;i++)
    {
        hmldsa_hash_algorithm_t hash_algorithm=hashes[i];
        HMLDSA_PREHASH_TEST_CHECK(hmldsa_prehash_test_case(vector,public_key,secret_key,NULL,0,hash_algorithm,NULL,0,signature,signature2,other_signature,randomizer));
        HMLDSA_PREHASH_TEST_CHECK(hmldsa_prehash_test_case(vector,public_key,secret_key,NULL,0,hash_algorithm,context,sizeof(context),signature,signature2,other_signature,randomizer));
        HMLDSA_PREHASH_TEST_CHECK(hmldsa_prehash_test_case(vector,public_key,secret_key,message,sizeof(message)-1,hash_algorithm,context,sizeof(context),signature,signature2,other_signature,randomizer));
        HMLDSA_PREHASH_TEST_CHECK(hmldsa_prehash_test_case(vector,public_key,secret_key,long_message,5000,hash_algorithm,max_context,sizeof(max_context),signature,signature2,other_signature,randomizer));
        /* 随机化签名接口 */
        HMLDSA_PREHASH_TEST_CHECK(vector->prehash_sign(signature,message,sizeof(message)-1,hash_algorithm,context,sizeof(context),secret_key));
        HMLDSA_PREHASH_TEST_CHECK(vector->prehash_verify(signature,message,sizeof(message)-1,hash_algorithm,context,sizeof(context),public_key));
    }
    /* 非零随机数确定性签名 */
    memset(randomizer,0xa5,sizeof(randomizer));
    HMLDSA_PREHASH_TEST_CHECK(hmldsa_prehash_test_case(vector,public_key,secret_key,message,sizeof(message)-1,hashes[0],context,sizeof(context),signature,signature2,other_signature,randomizer));
    /* 参数错误 */
    HMLDSA_PREHASH_TEST_CHECK(!vector->prehash_sign(NULL,message,sizeof(message)-1,HMLDSA_HASH_SHA256,NULL,0,secret_key));
    HMLDSA_PREHASH_TEST_CHECK(!vector->prehash_sign(signature,message,sizeof(message)-1,HMLDSA_HASH_SHA256,NULL,0,NULL));
    HMLDSA_PREHASH_TEST_CHECK(!vector->prehash_sign_derand(signature,message,sizeof(message)-1,HMLDSA_HASH_SHA256,NULL,0,secret_key,NULL));
    HMLDSA_PREHASH_TEST_CHECK(!vector->prehash_verify(NULL,message,sizeof(message)-1,HMLDSA_HASH_SHA256,NULL,0,public_key));
    HMLDSA_PREHASH_TEST_CHECK(!vector->prehash_verify(signature,message,sizeof(message)-1,HMLDSA_HASH_SHA256,NULL,0,NULL));
    HMLDSA_PREHASH_TEST_CHECK(!vector->prehash_sign(signature,NULL,1,HMLDSA_HASH_SHA256,NULL,0,secret_key));
    HMLDSA_PREHASH_TEST_CHECK(!vector->prehash_sign(signature,message,sizeof(message)-1,HMLDSA_HASH_SHA256,NULL,1,secret_key));
    HMLDSA_PREHASH_TEST_CHECK(!vector->prehash_sign(signature,message,sizeof(message)-1,HMLDSA_HASH_SHA256,max_context,HMLDSA_MAX_CONTEXT_BYTES+1,secret_key));
    HMLDSA_PREHASH_TEST_CHECK(!vector->prehash_sign(signature,message,sizeof(message)-1,(hmldsa_hash_algorithm_t)0,NULL,0,secret_key));
    HMLDSA_PREHASH_TEST_CHECK(!vector->prehash_sign(signature,message,sizeof(message)-1,(hmldsa_hash_algorithm_t)13,NULL,0,secret_key));
    HMLDSA_PREHASH_TEST_CHECK(!vector->prehash_verify(signature,message,sizeof(message)-1,(hmldsa_hash_algorithm_t)13,NULL,0,public_key));
    result=true;

cleanup:
    if(long_message!=NULL) hfree(long_message);
    if(public_key!=NULL) hfree(public_key);
    if(secret_key!=NULL)
    {
        hsecure_zero(secret_key,vector->secret_key_bytes);
        hfree(secret_key);
    }
    if(signature!=NULL) hfree(signature);
    if(signature2!=NULL) hfree(signature2);
    if(other_signature!=NULL) hfree(other_signature);
    return result;
}

static const hmldsa_prehash_test_vector_t hmldsa_prehash_test_vector_44=
{
    "ML-DSA-44",HMLDSA44_PUBLIC_KEY_BYTES,HMLDSA44_SECRET_KEY_BYTES,HMLDSA44_SIGNATURE_BYTES,
    hmldsa44_keypair_derand,hmldsa44_sign_derand,hmldsa44_sign_ctx_derand,hmldsa44_verify,hmldsa44_verify_ctx,
    hmldsa44_sign_mu_derand,hmldsa44_verify_mu,
    hmldsa44_prehash_sign,hmldsa44_prehash_sign_derand,hmldsa44_prehash_verify
};

static const hmldsa_prehash_test_vector_t hmldsa_prehash_test_vector_65=
{
    "ML-DSA-65",HMLDSA65_PUBLIC_KEY_BYTES,HMLDSA65_SECRET_KEY_BYTES,HMLDSA65_SIGNATURE_BYTES,
    hmldsa65_keypair_derand,hmldsa65_sign_derand,hmldsa65_sign_ctx_derand,hmldsa65_verify,hmldsa65_verify_ctx,
    hmldsa65_sign_mu_derand,hmldsa65_verify_mu,
    hmldsa65_prehash_sign,hmldsa65_prehash_sign_derand,hmldsa65_prehash_verify
};

static const hmldsa_prehash_test_vector_t hmldsa_prehash_test_vector_87=
{
    "ML-DSA-87",HMLDSA87_PUBLIC_KEY_BYTES,HMLDSA87_SECRET_KEY_BYTES,HMLDSA87_SIGNATURE_BYTES,
    hmldsa87_keypair_derand,hmldsa87_sign_derand,hmldsa87_sign_ctx_derand,hmldsa87_verify,hmldsa87_verify_ctx,
    hmldsa87_sign_mu_derand,hmldsa87_verify_mu,
    hmldsa87_prehash_sign,hmldsa87_prehash_sign_derand,hmldsa87_prehash_verify
};

int main(void)
{
    static const hmldsa_hash_algorithm_t hashes_44[]=
    {
        HMLDSA_HASH_SHA256,HMLDSA_HASH_SHA384,HMLDSA_HASH_SHA512,HMLDSA_HASH_SHA224,
        HMLDSA_HASH_SHA512_224,HMLDSA_HASH_SHA512_256,HMLDSA_HASH_SHA3_224,HMLDSA_HASH_SHA3_256,
        HMLDSA_HASH_SHA3_384,HMLDSA_HASH_SHA3_512,HMLDSA_HASH_SHAKE128,HMLDSA_HASH_SHAKE256
    };
    static const hmldsa_hash_algorithm_t hashes_65[]=
    {
        HMLDSA_HASH_SHA256,HMLDSA_HASH_SHA384,HMLDSA_HASH_SHA512,HMLDSA_HASH_SHA3_256,HMLDSA_HASH_SHAKE256
    };
    static const hmldsa_hash_algorithm_t hashes_87[]=
    {
        HMLDSA_HASH_SHA224,HMLDSA_HASH_SHA3_384,HMLDSA_HASH_SHAKE256
    };
    bool result=true;
    result=hmldsa_prehash_test_kat() && result;
    result=hmldsa_prehash_test_vector(&hmldsa_prehash_test_vector_44,hashes_44,sizeof(hashes_44)/sizeof(hashes_44[0])) && result;
    result=hmldsa_prehash_test_vector(&hmldsa_prehash_test_vector_65,hashes_65,sizeof(hashes_65)/sizeof(hashes_65[0])) && result;
    result=hmldsa_prehash_test_vector(&hmldsa_prehash_test_vector_87,hashes_87,sizeof(hashes_87)/sizeof(hashes_87[0])) && result;
    if(result)
    {
        printf("HashML-DSA tests passed.\n");
        return 0;
    }
    printf("HashML-DSA tests failed.\n");
    return 1;
}
