/*
 * hbox 单元测试
 * 随机数失败注入测试：验证密钥生成/签名路径在 hgetrandom 失败时返回失败并清零输出。
 */
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vector>
#include "hbox.h"

#if defined(HDEFAULTS_OS_LINUX_SYSCALL32_getrandom) || defined(HDEFAULTS_OS_LINUX_SYSCALL64_getrandom) || defined(HDEFAULTS_OS_FREEBSD_SYSCALL_getrandom)
#define HBOX_TEST_RNG_INJECTION_SUPPORTED 1
#if defined(HDEFAULTS_OS_LINUX_SYSCALL32_getrandom)
#define HBOX_TEST_GETRANDOM_NUMBER HDEFAULTS_OS_LINUX_SYSCALL32_getrandom
#elif defined(HDEFAULTS_OS_LINUX_SYSCALL64_getrandom)
#define HBOX_TEST_GETRANDOM_NUMBER HDEFAULTS_OS_LINUX_SYSCALL64_getrandom
#else
#define HBOX_TEST_GETRANDOM_NUMBER HDEFAULTS_OS_FREEBSD_SYSCALL_getrandom
#endif
#else
#define HBOX_TEST_RNG_INJECTION_SUPPORTED 0
#endif

#if HBOX_TEST_RNG_INJECTION_SUPPORTED

static const hdefaults_api_table_t *g_saved_api_table=NULL;

static intptr_t hbox_test_rng_failure_usercall(uintptr_t number,...)
{
    va_list va;
    va_start(va,number);
    intptr_t ret_value=0;
    if(number==HBOX_TEST_GETRANDOM_NUMBER)
    {
        intptr_t *ret=(intptr_t *)va_arg(va,intptr_t *);
        if(ret!=NULL)
        {
            *ret=-1;
        }
    }
    else if(number==HDEFAULTS_USERCALL_NUMBER_TICK)
    {
        hdefaults_tick_t *ret=(hdefaults_tick_t *)va_arg(va,hdefaults_tick_t *);
        if(ret!=NULL)
        {
            *ret=g_saved_api_table->tick_get();
        }
    }
    else if(number==HDEFAULTS_USERCALL_NUMBER_MALLOC)
    {
        void **ret=(void **)va_arg(va,void **);
        size_t nBytes=va_arg(va,size_t);
        void *usr=va_arg(va,void *);
        if(ret!=NULL)
        {
            *ret=g_saved_api_table->mem_alloc(nBytes,usr);
        }
    }
    else if(number==HDEFAULTS_USERCALL_NUMBER_FREE)
    {
        int *ret=(int *)va_arg(va,int *);
        void *ptr=va_arg(va,void *);
        void *usr=va_arg(va,void *);
        g_saved_api_table->mem_free(ptr,usr);
        if(ret!=NULL)
        {
            *ret=0;
        }
    }
    else if(number==HDEFAULTS_USERCALL_NUMBER_GLOCK)
    {
        int *ret=(int *)va_arg(va,int *);
        void *usr=va_arg(va,void *);
        g_saved_api_table->mutex_lock(usr);
        if(ret!=NULL)
        {
            *ret=0;
        }
    }
    else if(number==HDEFAULTS_USERCALL_NUMBER_GUNLOCK)
    {
        int *ret=(int *)va_arg(va,int *);
        void *usr=va_arg(va,void *);
        g_saved_api_table->mutex_unlock(usr);
        if(ret!=NULL)
        {
            *ret=0;
        }
    }
    else if(number==HDEFAULTS_USERCALL_NUMBER_SYMBOL_FIND)
    {
        void **ret=(void **)va_arg(va,void **);
        const char *symbol_name=va_arg(va,const char *);
        if(ret!=NULL)
        {
            *ret=g_saved_api_table->symbol_find(symbol_name);
        }
    }
    va_end(va);
    return ret_value;
}

static void hbox_test_rng_failure_install(void)
{
    static hdefaults_api_table_t table;
    g_saved_api_table=hdefaults_get_api_table();
    table=*g_saved_api_table;
    table.usercall=hbox_test_rng_failure_usercall;
    hdefaults_set_api_table(&table);
}

static void hbox_test_rng_failure_restore(void)
{
    if(g_saved_api_table!=NULL)
    {
        hdefaults_set_api_table(g_saved_api_table);
        g_saved_api_table=NULL;
    }
}

static bool hbox_test_is_zero(const void *buffer,size_t length)
{
    const uint8_t *bytes=(const uint8_t *)buffer;
    for(size_t i=0; i<length; i++)
    {
        if(bytes[i]!=0)
        {
            return false;
        }
    }
    return true;
}

static bool hbox_test_hex(const char *hex,uint8_t *value,size_t value_length)
{
    if(strlen(hex) != value_length*2)
    {
        return false;
    }
    for(size_t i=0; i<value_length; i++)
    {
        unsigned int byte=0;
        if(sscanf(&hex[i*2],"%02x",&byte)!=1)
        {
            return false;
        }
        value[i]=(uint8_t)byte;
    }
    return true;
}

static const char hbox_test_dsa_p[]="f67b6b95561a7c540142d5cb087d7fba3c0db33904e475129631a558d9e2347303cb11df8d8515ebcdb09f355f45591ea65be3ec568a38847496738b50a3369bbcc1eae7604b018538bef6febc3363137c429b4aa31c437cdcee99685a204e32ed026d119723079d7dcc77181ce13e5b555716fc220282a1272f929ea578bbd64ffa7a8378ac2988f7bb007f8a67bac94392c6e440ee7c35eec2b835933412c482e6e930e11d0a7381feb0cc93970d13c7b2b330de6d7290ca99963b4cbe5db6121556e8a95d09ec91658f4f318ea28dc5551b0baf8f4abc9de004ee870ccede3b5a3098cfef16a8d7ba6f1fcfed977306c6f0c0947a5358b27418c7868eb85b";
static const char hbox_test_dsa_q[]="c505414cda99bb4c897f5d1ce23ee295a32f0dd0cedd5e98e1bd8777";
static const char hbox_test_dsa_g[]="4fdba16907fa6ed9f8f86a9702795af99d61ff9e424c2b02bf2f005450b8d33d535d5670016884145c2c7bc5344f5ffa2de55d90f030bc4621424b80ecfa72fe673c37817dd08dfd016797dda117f9b0422bb2784888ea84870ced25e0e00c7a7a912413e3269832533969a6b0139c92c5439fd14d8ead71a1039025be89af2fa63278ab3d32497c7a709f8509b77e1a49e879ed9a84d35a2fb4826205ef2515a34d956e83679f1f9ad86fd36f33d08a8dd19c8bb8e064abedc8aa75fd0c23edf59dcb2188e8635de7f0b1254a62e2e34cb48163b42b94f0201e048de43c1364864d66bd61d8359483032a0f9b3c551295c980735396de2c054c489341444333";
static const char hbox_test_dsa_y[]="54fe0e53890c4ebc23a63afaf7e16060224a48ed1603981cd13a1486b194c8258f5be7c8ab5006e9e1360a73656f5c55f347a3f9ee42f6fc502071f0b1edfc544da9cb95faa8d24d9153443a48737f6ab314ce5fecad3893dfe9269a49cfd71cee2cb9ffdfe6f90fa7c79373c923d67784ab4b37146d5d203715f45ff33a3e5ca2b45ebab49c606a4110f77e224e190f21645d0ae7672420ea8e5c9c21cf9afff0a65d5c65ac6189822f3bd9c44ecb3d1ce84ee0b47acb0ed6c60404d258e560abf6fc7b8c519bbdd3e18c5868a98ba604e7c1bb4e38504fad3422c5531c278cbc591eedc5681312eb4f9e79ae8681d71521c45d9cacb43d500ed517e7aa1f65";
static const char hbox_test_dsa_x[]="b607b46a908be7b63367c455f5ac49ff17bbe05d27e862006d394b0a";

static const char hbox_test_pss_n[]="d123b5b0199acd6ad2d4de71f9094be03f8f91aa35f461f0e876cc2ed2609226d211e70fa14626ec17dc3f95a906e5131b99c54dd290e961f0c965376943b9b78cc6dd17a6036851c5b75c3f71af1759ad02a8538a6dcd357265bc60d43d1ca07a158649c9289efcaf7a62a4e40786e4659c532104234cca7a5e79903e4319745ea7f48a5a9bd022f3be2d2c57509c27587b3c9d77e6825ce8a177165ea8398a395b839a648338e31430da7d28890e152da523837d38682c93f85d8aa54d73ec7f90bd396c66984d3c36dee77695c817d0df9969a2fd7b6a6f2ee79119e66804fba2b6c476e291a3f43f897285ecb7fc422ba681bdac54c8e6c9e03814dfd19b";
static const char hbox_test_pss_d[]="084ee65b5a110bc308201bbc245c09af1d674b2e9b591b80f20332265406311828b53c5c231881d85434543452542b4a8088b1cd5f259197e9f45e387ece8974b0bb7fb1fe4ed9589245affcf73bb0ee4790b8f624a42b084a049fa0ab1dc862d9a6bc407724cd78155283d3b0195a72fd5461fb084a8cb4e87a9352b71e7c46d04c1c6e4e336287f3f3ed19d8c29cb4626ab228bbe6b1f3930eb37fb15fbdfc002d5868880429a35c45fd9ba28ea01d88daa9fb9e7a7f39b99cb42d6487d82b28170f5954f480b6fc0145be56ac5f84f52fde973e021cb2ff57e2e0b945290a8df971920edde61891da22cc55d364c37999ad440e75c1ccf98953951516c78d";

static bool hbox_test_ecdsa_rng_failure(void)
{
    bool ok=true;
    hecdsa256_hash_t hash= {0};
    hecdsa256_public_key_t pub= {0};
    hecdsa256_private_key_t pri= {0};
    hecdsa256_signature_t signature= {0};
    hgetrandom(hash,sizeof(hash),0);
    if(!hecdsa256_keygen(NULL,pub,pri)
            || !hecdsa256_sign(NULL,pri,hash,signature)
            || !hecdsa256_verify(NULL,pub,hash,signature))
    {
        printf("hcrypto rng failure: ecdsa normal flow failed!\r\n");
        return false;
    }

    memset(pub,0xAA,sizeof(pub));
    memset(pri,0xAA,sizeof(pri));
    hbox_test_rng_failure_install();
    bool keygen_ok=hecdsa256_keygen(NULL,pub,pri);
    hbox_test_rng_failure_restore();
    if(keygen_ok || !hbox_test_is_zero(pub,sizeof(pub)) || !hbox_test_is_zero(pri,sizeof(pri)))
    {
        printf("hcrypto rng failure: ecdsa keygen failure not handled!\r\n");
        ok=false;
    }

    memset(signature,0xAA,sizeof(signature));
    hbox_test_rng_failure_install();
    bool sign_ok=hecdsa256_sign(NULL,pri,hash,signature);
    hbox_test_rng_failure_restore();
    if(sign_ok || !hbox_test_is_zero(signature,sizeof(signature)))
    {
        printf("hcrypto rng failure: ecdsa sign failure not handled!\r\n");
        ok=false;
    }

    if(!hecdsa256_keygen(NULL,pub,pri)
            || !hecdsa256_sign(NULL,pri,hash,signature)
            || !hecdsa256_verify(NULL,pub,hash,signature))
    {
        printf("hcrypto rng failure: ecdsa recovery flow failed!\r\n");
        ok=false;
    }
    return ok;
}

#define HBOX_TEST_ECDSA_RNG_FAILURE(NAME,PREFIX) \
static bool hbox_test_##NAME##_rng_failure(void) \
{ \
    bool ok=true; \
    PREFIX##_hash_t hash={0}; \
    PREFIX##_public_key_t pub={0}; \
    PREFIX##_private_key_t pri={0}; \
    PREFIX##_public_key_t peer_public={0}; \
    PREFIX##_private_key_t peer_private={0}; \
    PREFIX##_signature_t signature={0}; \
    PREFIX##_shared_key_t shared={0}; \
    PREFIX##_shared_key_t shared_peer={0}; \
    hgetrandom(hash,sizeof(hash),0); \
    if(!PREFIX##_keygen(NULL,pub,pri) \
            || !PREFIX##_keygen(NULL,peer_public,peer_private) \
            || !PREFIX##_sign(NULL,pri,hash,signature) \
            || !PREFIX##_verify(NULL,pub,hash,signature) \
            || !PREFIX##_ecdh256_keygen(NULL,peer_public,pri,shared) \
            || !PREFIX##_ecdh256_keygen(NULL,pub,peer_private,shared_peer) \
            || (memcmp(shared,shared_peer,sizeof(shared))!=0)) \
    { \
        printf("hcrypto rng failure: "#NAME" normal flow failed!\r\n"); \
        return false; \
    } \
    memset(pub,0xAA,sizeof(pub)); \
    memset(pri,0xAA,sizeof(pri)); \
    hbox_test_rng_failure_install(); \
    bool keygen_ok=PREFIX##_keygen(NULL,pub,pri); \
    hbox_test_rng_failure_restore(); \
    if(keygen_ok || !hbox_test_is_zero(pub,sizeof(pub)) || !hbox_test_is_zero(pri,sizeof(pri))) \
    { \
        printf("hcrypto rng failure: "#NAME" keygen failure not handled!\r\n"); \
        ok=false; \
    } \
    if(!PREFIX##_keygen(NULL,pub,pri)) \
    { \
        printf("hcrypto rng failure: "#NAME" keygen recovery failed!\r\n"); \
        return false; \
    } \
    memset(signature,0xAA,sizeof(signature)); \
    hbox_test_rng_failure_install(); \
    bool sign_ok=PREFIX##_sign(NULL,pri,hash,signature); \
    hbox_test_rng_failure_restore(); \
    if(sign_ok || !hbox_test_is_zero(signature,sizeof(signature))) \
    { \
        printf("hcrypto rng failure: "#NAME" sign failure not handled!\r\n"); \
        ok=false; \
    } \
    if(!PREFIX##_sign(NULL,pri,hash,signature) || !PREFIX##_verify(NULL,pub,hash,signature)) \
    { \
        printf("hcrypto rng failure: "#NAME" sign recovery failed!\r\n"); \
        ok=false; \
    } \
    memset(shared,0xAA,sizeof(shared)); \
    hbox_test_rng_failure_install(); \
    bool ecdh_ok=PREFIX##_ecdh256_keygen(NULL,peer_public,pri,shared); \
    hbox_test_rng_failure_restore(); \
    if(ecdh_ok || !hbox_test_is_zero(shared,sizeof(shared))) \
    { \
        printf("hcrypto rng failure: "#NAME" ecdh failure not handled!\r\n"); \
        ok=false; \
    } \
    if(!PREFIX##_ecdh256_keygen(NULL,peer_public,pri,shared) \
            || !PREFIX##_ecdh256_keygen(NULL,pub,peer_private,shared_peer) \
            || (memcmp(shared,shared_peer,sizeof(shared))!=0)) \
    { \
        printf("hcrypto rng failure: "#NAME" ecdh recovery failed!\r\n"); \
        ok=false; \
    } \
    return ok; \
}

HBOX_TEST_ECDSA_RNG_FAILURE(ecdsa224,hecdsa224)
HBOX_TEST_ECDSA_RNG_FAILURE(ecdsa384,hecdsa384)
HBOX_TEST_ECDSA_RNG_FAILURE(ecdsa512,hecdsa512)
HBOX_TEST_ECDSA_RNG_FAILURE(ecdsa521,hecdsa521)

static bool hbox_test_x25519_rng_failure(void)
{
    bool ok=true;
    uint8_t public_key[HX25519_BYTES]={0};
    uint8_t private_key[HX25519_BYTES]={0};
    if(!hx25519_keygen(public_key,private_key))
    {
        printf("hcrypto rng failure: x25519 normal keygen failed!\r\n");
        return false;
    }
    memset(public_key,0xAA,sizeof(public_key));
    memset(private_key,0xAA,sizeof(private_key));
    hbox_test_rng_failure_install();
    bool keygen_ok=hx25519_keygen(public_key,private_key);
    hbox_test_rng_failure_restore();
    if(keygen_ok || !hbox_test_is_zero(public_key,sizeof(public_key)) || !hbox_test_is_zero(private_key,sizeof(private_key)))
    {
        printf("hcrypto rng failure: x25519 keygen failure not handled!\r\n");
        ok=false;
    }
    if(!hx25519_keygen(public_key,private_key))
    {
        printf("hcrypto rng failure: x25519 keygen recovery failed!\r\n");
        ok=false;
    }
    return ok;
}

static bool hbox_test_x448_rng_failure(void)
{
    bool ok=true;
    uint8_t public_key[HX448_BYTES]={0};
    uint8_t private_key[HX448_BYTES]={0};
    if(!hx448_keygen(public_key,private_key))
    {
        printf("hcrypto rng failure: x448 normal keygen failed!\r\n");
        return false;
    }
    memset(public_key,0xAA,sizeof(public_key));
    memset(private_key,0xAA,sizeof(private_key));
    hbox_test_rng_failure_install();
    bool keygen_ok=hx448_keygen(public_key,private_key);
    hbox_test_rng_failure_restore();
    if(keygen_ok || !hbox_test_is_zero(public_key,sizeof(public_key)) || !hbox_test_is_zero(private_key,sizeof(private_key)))
    {
        printf("hcrypto rng failure: x448 keygen failure not handled!\r\n");
        ok=false;
    }
    if(!hx448_keygen(public_key,private_key))
    {
        printf("hcrypto rng failure: x448 keygen recovery failed!\r\n");
        ok=false;
    }
    return ok;
}

static bool hbox_test_dsa_rng_failure(void)
{
    bool ok=true;
    static hdsa_context_t ctx;
    hdsa_key_t key;
    memset(&key,0,sizeof(key));
    size_t p_length=strlen(hbox_test_dsa_p)/2;
    size_t q_length=strlen(hbox_test_dsa_q)/2;
    size_t g_length=strlen(hbox_test_dsa_g)/2;
    size_t y_length=strlen(hbox_test_dsa_y)/2;
    size_t x_length=strlen(hbox_test_dsa_x)/2;
    if(!hbox_test_hex(hbox_test_dsa_p,key.p,p_length)
            || !hbox_test_hex(hbox_test_dsa_q,key.q,q_length)
            || !hbox_test_hex(hbox_test_dsa_g,key.g,g_length)
            || !hbox_test_hex(hbox_test_dsa_y,key.y,y_length)
            || !hbox_test_hex(hbox_test_dsa_x,key.x,x_length))
    {
        printf("hcrypto rng failure: dsa key load failed!\r\n");
        return false;
    }
    key.p_length=p_length;
    key.q_length=q_length;
    key.g_length=g_length;
    key.y_length=y_length;
    key.x_length=x_length;
    static const uint8_t message[]= {'a','b','c'};
    uint8_t signature[HDSA_SIGNATURE_SIZE];
    size_t signature_length=0;
    if(!hdsa_sign_message(&ctx,HDSA_HASH_SHA256,&key,message,sizeof(message),signature,&signature_length)
            || !hdsa_verify_message(&ctx,HDSA_HASH_SHA256,&key,message,sizeof(message),signature,signature_length))
    {
        printf("hcrypto rng failure: dsa normal flow failed!\r\n");
        return false;
    }

    memset(signature,0xAA,sizeof(signature));
    signature_length=0;
    hbox_test_rng_failure_install();
    bool sign_ok=hdsa_sign_message(&ctx,HDSA_HASH_SHA256,&key,message,sizeof(message),signature,&signature_length);
    hbox_test_rng_failure_restore();
    if(sign_ok || signature_length!=0 || !hbox_test_is_zero(signature,q_length*2))
    {
        printf("hcrypto rng failure: dsa sign failure not handled!\r\n");
        ok=false;
    }

    if(!hdsa_sign_message(&ctx,HDSA_HASH_SHA256,&key,message,sizeof(message),signature,&signature_length)
            || !hdsa_verify_message(&ctx,HDSA_HASH_SHA256,&key,message,sizeof(message),signature,signature_length))
    {
        printf("hcrypto rng failure: dsa recovery flow failed!\r\n");
        ok=false;
    }
    return ok;
}

static bool hbox_test_sm2_rng_failure(void)
{
    bool ok=true;
    hsm2_public_key_t pub= {0};
    hsm2_private_key_t pri= {0};
    hsm2_signature_t signature= {0};
    static const uint8_t message[]="SM2 rng failure test";
    if(!hsm2_keygen(&hsm2_curve_sm2,pub,pri)
            || !hsm2_sign(&hsm2_curve_sm2,pri,NULL,0,message,sizeof(message)-1,signature)
            || !hsm2_verify(&hsm2_curve_sm2,pub,NULL,0,message,sizeof(message)-1,signature))
    {
        printf("hcrypto rng failure: sm2 normal flow failed!\r\n");
        return false;
    }

    memset(pub,0xAA,sizeof(pub));
    memset(pri,0xAA,sizeof(pri));
    hbox_test_rng_failure_install();
    bool keygen_ok=hsm2_keygen(&hsm2_curve_sm2,pub,pri);
    hbox_test_rng_failure_restore();
    if(keygen_ok || !hbox_test_is_zero(pub,sizeof(pub)) || !hbox_test_is_zero(pri,sizeof(pri)))
    {
        printf("hcrypto rng failure: sm2 keygen failure not handled!\r\n");
        ok=false;
    }

    if(!hsm2_keygen(&hsm2_curve_sm2,pub,pri))
    {
        printf("hcrypto rng failure: sm2 keygen recovery failed!\r\n");
        return false;
    }
    memset(signature,0xAA,sizeof(signature));
    hbox_test_rng_failure_install();
    bool sign_ok=hsm2_sign(&hsm2_curve_sm2,pri,NULL,0,message,sizeof(message)-1,signature);
    hbox_test_rng_failure_restore();
    if(sign_ok || !hbox_test_is_zero(signature,sizeof(signature)))
    {
        printf("hcrypto rng failure: sm2 sign failure not handled!\r\n");
        ok=false;
    }

    if(!hsm2_sign(&hsm2_curve_sm2,pri,NULL,0,message,sizeof(message)-1,signature)
            || !hsm2_verify(&hsm2_curve_sm2,pub,NULL,0,message,sizeof(message)-1,signature))
    {
        printf("hcrypto rng failure: sm2 recovery flow failed!\r\n");
        ok=false;
    }
    return ok;
}

static bool hbox_test_pss_rng_failure(void)
{
    bool ok=true;
    static const uint8_t message[]= {'a','b','c'};
    static hpss_context_t ctx;
    hpss_key_t key;
    memset(&key,0,sizeof(key));
    size_t n_length=strlen(hbox_test_pss_n)/2;
    size_t d_length=strlen(hbox_test_pss_d)/2;
    if(!hbox_test_hex(hbox_test_pss_n,key.n,n_length)
            || !hbox_test_hex("010001",key.e,3)
            || !hbox_test_hex(hbox_test_pss_d,key.d,d_length))
    {
        printf("hcrypto rng failure: pss key load failed!\r\n");
        return false;
    }
    key.n_length=n_length;
    key.e_length=3;
    key.d_length=d_length;
    uint8_t signature[256];
    size_t signature_length=sizeof(signature);
    if(!hpss_sign(&ctx,HPSS_HASH_SHA256,message,sizeof(message),&key,signature,&signature_length)
            || !hpss_verify(&ctx,HPSS_HASH_SHA256,message,sizeof(message),&key,signature,signature_length))
    {
        printf("hcrypto rng failure: pss normal flow failed!\r\n");
        return false;
    }

    memset(signature,0xAA,sizeof(signature));
    signature_length=sizeof(signature);
    hbox_test_rng_failure_install();
    bool sign_ok=hpss_sign(&ctx,HPSS_HASH_SHA256,message,sizeof(message),&key,signature,&signature_length);
    hbox_test_rng_failure_restore();
    if(sign_ok || signature_length!=0 || !hbox_test_is_zero(signature,sizeof(signature)))
    {
        printf("hcrypto rng failure: pss sign failure not handled!\r\n");
        ok=false;
    }

    signature_length=sizeof(signature);
    if(!hpss_sign(&ctx,HPSS_HASH_SHA256,message,sizeof(message),&key,signature,&signature_length)
            || !hpss_verify(&ctx,HPSS_HASH_SHA256,message,sizeof(message),&key,signature,signature_length))
    {
        printf("hcrypto rng failure: pss recovery flow failed!\r\n");
        ok=false;
    }
    return ok;
}

static bool hbox_test_ed448_rng_failure(void)
{
    bool ok=true;
    static hed448_context_t ctx;
    hed448_secret_key_t secret= {0};
    hed448_public_key_t pub= {0};
    hed448_signature_t signature= {0};
    static const uint8_t message[]="Ed448 rng failure test";
    if(!hed448_sec_generate_ex(secret))
    {
        printf("hcrypto rng failure: ed448 normal keygen failed!\r\n");
        return false;
    }
    hed448_sec_to_pub(&ctx,pub,secret);
    hed448_sign(&ctx,signature,pub,secret,message,sizeof(message)-1);
    if(!hed448_verify(&ctx,signature,pub,message,sizeof(message)-1))
    {
        printf("hcrypto rng failure: ed448 normal flow failed!\r\n");
        return false;
    }

    memset(secret,0xAA,sizeof(secret));
    hbox_test_rng_failure_install();
    bool keygen_ok=hed448_sec_generate_ex(secret);
    hbox_test_rng_failure_restore();
    if(keygen_ok || !hbox_test_is_zero(secret,sizeof(secret)))
    {
        printf("hcrypto rng failure: ed448 keygen failure not handled!\r\n");
        ok=false;
    }

    if(!hed448_sec_generate_ex(secret))
    {
        printf("hcrypto rng failure: ed448 keygen recovery failed!\r\n");
        return false;
    }
    hed448_sec_to_pub(&ctx,pub,secret);
    hed448_sign(&ctx,signature,pub,secret,message,sizeof(message)-1);
    if(!hed448_verify(&ctx,signature,pub,message,sizeof(message)-1))
    {
        printf("hcrypto rng failure: ed448 recovery flow failed!\r\n");
        ok=false;
    }
    return ok;
}

static bool hbox_test_ed25519_rng_failure(void)
{
    bool ok=true;
    hed25519_edsign_secret_key_t secret= {0};
    hed25519_edsign_public_key_t pub= {0};
    hed25519_edsign_signature_t signature= {0};
    static const uint8_t message[]="Ed25519 rng failure test";
    if(!hed25519_edsign_sec_generate_ex(secret)
            || hed25519_rand()<0)
    {
        printf("hcrypto rng failure: ed25519 normal keygen failed!\r\n");
        return false;
    }
    hed25519_edsign_sec_to_pub(NULL,pub,secret);
    hed25519_edsign_sign(signature,NULL,pub,secret,message,sizeof(message)-1);
    {
        hed25519_edsign_verify_state_t verify= {0};
        hed25519_edsign_verify_init(&verify,NULL,signature,pub);
        hed25519_edsign_verify_add(&verify,message,sizeof(message)-1);
        if(!hed25519_edsign_verify(&verify,signature,pub))
        {
            printf("hcrypto rng failure: ed25519 normal flow failed!\r\n");
            return false;
        }
    }

    memset(secret,0xAA,sizeof(secret));
    hbox_test_rng_failure_install();
    bool keygen_ok=hed25519_edsign_sec_generate_ex(secret);
    int rand_value=hed25519_rand();
    hbox_test_rng_failure_restore();
    if(keygen_ok || rand_value>=0 || !hbox_test_is_zero(secret,sizeof(secret)))
    {
        printf("hcrypto rng failure: ed25519 keygen failure not handled!\r\n");
        ok=false;
    }

    if(!hed25519_edsign_sec_generate_ex(secret))
    {
        printf("hcrypto rng failure: ed25519 keygen recovery failed!\r\n");
        return false;
    }
    hed25519_edsign_sec_to_pub(NULL,pub,secret);
    hed25519_edsign_sign(signature,NULL,pub,secret,message,sizeof(message)-1);
    {
        hed25519_edsign_verify_state_t verify= {0};
        hed25519_edsign_verify_init(&verify,NULL,signature,pub);
        hed25519_edsign_verify_add(&verify,message,sizeof(message)-1);
        if(!hed25519_edsign_verify(&verify,signature,pub))
        {
            printf("hcrypto rng failure: ed25519 recovery flow failed!\r\n");
            ok=false;
        }
    }
    return ok;
}

static bool hbox_test_rsa_keygen_rng_failure(void)
{
    bool ok=true;
    hrsa1024_keygen_context_t keygen_context;
    hrsa1024_public_key_t public_key;
    hrsa1024_private_key_t private_key;
    hrsa1024_private_key_crt_t private_key_crt;
    memset(&keygen_context,0xAA,sizeof(keygen_context));
    memset(&public_key,0xAA,sizeof(public_key));
    memset(&private_key,0xAA,sizeof(private_key));
    memset(&private_key_crt,0xAA,sizeof(private_key_crt));
    hbox_test_rng_failure_install();
    bool keygen_ok=hrsa1024_keygen(&keygen_context,&public_key,&private_key,&private_key_crt);
    hbox_test_rng_failure_restore();
    if(keygen_ok || !hbox_test_is_zero(&keygen_context,sizeof(keygen_context)))
    {
        printf("hcrypto rng failure: rsa keygen failure not handled!\r\n");
        ok=false;
    }
    return ok;
}

static bool hbox_test_pkcs1_rng_failure(void)
{
    bool ok=true;
    uint8_t block[64];
    static const uint8_t data[]="pkcs1 rng failure test";
    memset(block,0xAA,sizeof(block));
    hbox_test_rng_failure_install();
    bool padding_ok=hpkcs1_padding(block,sizeof(block),data,sizeof(data)-1,HPKCS1_BT_TYPE_2);
    hbox_test_rng_failure_restore();
    if(padding_ok || !hbox_test_is_zero(block,sizeof(block)))
    {
        printf("hcrypto rng failure: pkcs1 padding failure not handled!\r\n");
        ok=false;
    }

    memset(block,0,sizeof(block));
    if(!hpkcs1_padding(block,sizeof(block),data,sizeof(data)-1,HPKCS1_BT_TYPE_2))
    {
        printf("hcrypto rng failure: pkcs1 padding recovery failed!\r\n");
        return false;
    }
    const uint8_t *out_data=NULL;
    size_t out_length=0;
    if(!hpkcs1_check_padding_ex(block,sizeof(block),&out_data,&out_length,HPKCS1_BT_TYPE_2,true)
            || out_length!=(sizeof(data)-1) || memcmp(out_data,data,out_length)!=0)
    {
        printf("hcrypto rng failure: pkcs1 typed padding check failed!\r\n");
        ok=false;
    }
    return ok;
}

static bool hbox_test_hrsa_kem_rng_failure(void)
{
    bool ok=true;
    static hrsa_kem_context_t ctx;
    static const char n1024[]="a8b3b284af8eb50b387034a860f146c4919f318763cd6c5598c8ae4811a1e0abc4c7e0b082d693a5e7fced675cf4668512772c0cbc64a742c6c630f533c8cc72f62ae833c40bf25842e984bb78bdbf97c0107d55bdb662f5c4e0fab9845cb5148ef7392dd3aaff93ae1e6b667bb3d4247616d4f5ba10d4cfd226de88d39f16fb";
    static const char d1024[]="53339cfdb79fc8466a655c7316aca85c55fd8f6dd898fdaf119517ef4f52e8fd8e258df93fee180fa0e4ab29693cd83b152a553d4ac4d1812b8b9fa5af0e7f55fe7304df41570926f3311f15c4d65a732c483116ee3d3d2d0af3549ad9bf7cbfb78ad884f84d5beb04724dc7369b31def37d0cf539e9cfcdd3de653729ead5d1";
    hrsa_key_t key;
    memset(&key,0,sizeof(key));
    size_t n_length=strlen(n1024)/2;
    size_t d_length=strlen(d1024)/2;
    if(n_length>sizeof(key.n) || d_length>sizeof(key.d)
            || !hbox_test_hex(n1024,key.n,n_length)
            || !hbox_test_hex(d1024,key.d,d_length))
    {
        printf("hcrypto rng failure: rsasve key load failed!\r\n");
        return false;
    }
    key.n_length=n_length;
    key.d_length=d_length;
    key.e[0]=0x01;
    key.e[1]=0x00;
    key.e[2]=0x01;
    key.e_length=3;

    uint8_t ciphertext[512];
    uint8_t shared_secret[512];
    size_t ciphertext_length=sizeof(ciphertext);
    size_t shared_secret_length=sizeof(shared_secret);
    if(!hrsa_kem_encapsulate(&ctx,&key,ciphertext,&ciphertext_length,shared_secret,&shared_secret_length)
            || (ciphertext_length!=n_length) || (shared_secret_length!=n_length))
    {
        printf("hcrypto rng failure: rsasve normal flow failed!\r\n");
        return false;
    }

    memset(ciphertext,0xAA,sizeof(ciphertext));
    memset(shared_secret,0xAA,sizeof(shared_secret));
    ciphertext_length=sizeof(ciphertext);
    shared_secret_length=sizeof(shared_secret);
    hbox_test_rng_failure_install();
    bool encapsulate_ok=hrsa_kem_encapsulate(&ctx,&key,ciphertext,&ciphertext_length,shared_secret,&shared_secret_length);
    hbox_test_rng_failure_restore();
    if(encapsulate_ok
            || (ciphertext_length!=0) || (shared_secret_length!=0)
            || !hbox_test_is_zero(ciphertext,sizeof(ciphertext))
            || !hbox_test_is_zero(shared_secret,sizeof(shared_secret)))
    {
        printf("hcrypto rng failure: rsasve encapsulate failure not handled!\r\n");
        ok=false;
    }

    ciphertext_length=sizeof(ciphertext);
    shared_secret_length=sizeof(shared_secret);
    if(!hrsa_kem_encapsulate(&ctx,&key,ciphertext,&ciphertext_length,shared_secret,&shared_secret_length)
            || (ciphertext_length!=n_length) || (shared_secret_length!=n_length))
    {
        printf("hcrypto rng failure: rsasve recovery flow failed!\r\n");
        ok=false;
    }
    return ok;
}

static bool hbox_test_hfrodokem_rng_failure(void)
{
    bool ok=true;
    uint8_t public_key[HFRODOKEM_640_PUBLIC_KEY_BYTES];
    uint8_t secret_key[HFRODOKEM_640_SECRET_KEY_BYTES];
    uint8_t ciphertext[HFRODOKEM_640_CIPHERTEXT_BYTES];
    uint8_t shared_secret[HFRODOKEM_640_SHARED_SECRET_BYTES];
    uint8_t decaps_secret[HFRODOKEM_640_SHARED_SECRET_BYTES];
    if(!hfrodokem_keypair(HFRODOKEM_640_AES,public_key,secret_key)
            || !hfrodokem_encaps(HFRODOKEM_640_AES,ciphertext,shared_secret,public_key)
            || !hfrodokem_decaps(HFRODOKEM_640_AES,decaps_secret,ciphertext,secret_key)
            || (memcmp(shared_secret,decaps_secret,sizeof(shared_secret))!=0))
    {
        printf("hcrypto rng failure: frodokem normal flow failed!\r\n");
        return false;
    }

    memset(public_key,0xAA,sizeof(public_key));
    memset(secret_key,0xAA,sizeof(secret_key));
    hbox_test_rng_failure_install();
    bool keypair_ok=hfrodokem_keypair(HFRODOKEM_640_AES,public_key,secret_key);
    hbox_test_rng_failure_restore();
    if(keypair_ok || !hbox_test_is_zero(public_key,sizeof(public_key)) || !hbox_test_is_zero(secret_key,sizeof(secret_key)))
    {
        printf("hcrypto rng failure: frodokem keypair failure not handled!\r\n");
        ok=false;
    }
    if(!hfrodokem_keypair(HFRODOKEM_640_AES,public_key,secret_key))
    {
        printf("hcrypto rng failure: frodokem keypair recovery failed!\r\n");
        return false;
    }

    memset(ciphertext,0xAA,sizeof(ciphertext));
    memset(shared_secret,0xAA,sizeof(shared_secret));
    hbox_test_rng_failure_install();
    bool encaps_ok=hfrodokem_encaps(HFRODOKEM_640_AES,ciphertext,shared_secret,public_key);
    hbox_test_rng_failure_restore();
    if(encaps_ok || !hbox_test_is_zero(ciphertext,sizeof(ciphertext)) || !hbox_test_is_zero(shared_secret,sizeof(shared_secret)))
    {
        printf("hcrypto rng failure: frodokem encaps failure not handled!\r\n");
        ok=false;
    }
    if(!hfrodokem_encaps(HFRODOKEM_640_AES,ciphertext,shared_secret,public_key)
            || !hfrodokem_decaps(HFRODOKEM_640_AES,decaps_secret,ciphertext,secret_key)
            || (memcmp(shared_secret,decaps_secret,sizeof(shared_secret))!=0))
    {
        printf("hcrypto rng failure: frodokem recovery flow failed!\r\n");
        ok=false;
    }
    return ok;
}

static bool hbox_test_hsntrup_rng_failure(void)
{
    bool ok=true;
    const hsntrup_algorithm_t algorithms[]= {HSNTRUP_761,HSNTRUP_857};
    for(size_t i=0; i<(sizeof(algorithms)/sizeof(algorithms[0])); i++)
    {
        hsntrup_algorithm_t algorithm=algorithms[i];
        uint8_t public_key[HSNTRUP_857_PUBLIC_KEY_BYTES];
        uint8_t secret_key[HSNTRUP_857_SECRET_KEY_BYTES];
        uint8_t ciphertext[HSNTRUP_857_CIPHERTEXT_BYTES];
        uint8_t shared_secret[HSNTRUP_857_SHARED_SECRET_BYTES];
        uint8_t decaps_secret[HSNTRUP_857_SHARED_SECRET_BYTES];
        size_t public_key_length=hsntrup_public_key_size(algorithm);
        size_t secret_key_length=hsntrup_secret_key_size(algorithm);
        size_t ciphertext_length=hsntrup_ciphertext_size(algorithm);
        size_t shared_secret_length=hsntrup_shared_secret_size(algorithm);
        if(!hsntrup_keypair(algorithm,public_key,secret_key)
                || !hsntrup_encaps(algorithm,ciphertext,shared_secret,public_key)
                || !hsntrup_decaps(algorithm,decaps_secret,ciphertext,secret_key)
                || (memcmp(shared_secret,decaps_secret,shared_secret_length)!=0))
        {
            printf("hcrypto rng failure: sntrup normal flow failed!\r\n");
            return false;
        }

        memset(public_key,0xAA,sizeof(public_key));
        memset(secret_key,0xAA,sizeof(secret_key));
        hbox_test_rng_failure_install();
        bool keypair_ok=hsntrup_keypair(algorithm,public_key,secret_key);
        hbox_test_rng_failure_restore();
        if(keypair_ok
                || !hbox_test_is_zero(public_key,public_key_length)
                || !hbox_test_is_zero(secret_key,secret_key_length))
        {
            printf("hcrypto rng failure: sntrup keypair failure not handled!\r\n");
            ok=false;
        }
        if(!hsntrup_keypair(algorithm,public_key,secret_key))
        {
            printf("hcrypto rng failure: sntrup keypair recovery failed!\r\n");
            return false;
        }

        memset(ciphertext,0xAA,sizeof(ciphertext));
        memset(shared_secret,0xAA,sizeof(shared_secret));
        hbox_test_rng_failure_install();
        bool encaps_ok=hsntrup_encaps(algorithm,ciphertext,shared_secret,public_key);
        hbox_test_rng_failure_restore();
        if(encaps_ok
                || !hbox_test_is_zero(ciphertext,ciphertext_length)
                || !hbox_test_is_zero(shared_secret,shared_secret_length))
        {
            printf("hcrypto rng failure: sntrup encaps failure not handled!\r\n");
            ok=false;
        }
        if(!hsntrup_encaps(algorithm,ciphertext,shared_secret,public_key)
                || !hsntrup_decaps(algorithm,decaps_secret,ciphertext,secret_key)
                || (memcmp(shared_secret,decaps_secret,shared_secret_length)!=0))
        {
            printf("hcrypto rng failure: sntrup recovery flow failed!\r\n");
            ok=false;
        }
    }
    return ok;
}

static bool hbox_test_hfalcon_rng_failure(void)
{
    bool ok=true;
    const hfalcon_algorithm_t algorithms[]= {HFALCON_512,HFALCON_1024};
    for(size_t i=0; i<(sizeof(algorithms)/sizeof(algorithms[0])); i++)
    {
        hfalcon_algorithm_t algorithm=algorithms[i];
        uint8_t public_key[HFALCON_1024_PUBLIC_KEY_BYTES];
        uint8_t secret_key[HFALCON_1024_SECRET_KEY_BYTES];
        uint8_t signature[HFALCON_1024_SIGNATURE_BYTES];
        uint8_t message[33];
        size_t signature_length=0;
        size_t public_key_length=hfalcon_public_key_size(algorithm);
        size_t secret_key_length=hfalcon_secret_key_size(algorithm);
        size_t signature_bytes=hfalcon_signature_size(algorithm);
        memset(message,0x5A,sizeof(message));

        if(!hfalcon_keypair(algorithm,public_key,secret_key)
                || !hfalcon_sign(algorithm,signature,&signature_length,message,sizeof(message),secret_key)
                || !hfalcon_verify(algorithm,signature,signature_length,message,sizeof(message),public_key))
        {
            printf("hcrypto rng failure: falcon normal flow failed!\r\n");
            return false;
        }

        memset(public_key,0xAA,public_key_length);
        memset(secret_key,0xAA,secret_key_length);
        hbox_test_rng_failure_install();
        bool keypair_ok=hfalcon_keypair(algorithm,public_key,secret_key);
        hbox_test_rng_failure_restore();
        if(keypair_ok
                || !hbox_test_is_zero(public_key,public_key_length)
                || !hbox_test_is_zero(secret_key,secret_key_length))
        {
            printf("hcrypto rng failure: falcon keypair failure not handled!\r\n");
            ok=false;
        }
        if(!hfalcon_keypair(algorithm,public_key,secret_key))
        {
            printf("hcrypto rng failure: falcon keypair recovery failed!\r\n");
            return false;
        }

        memset(signature,0xAA,signature_bytes);
        signature_length=123;
        hbox_test_rng_failure_install();
        bool sign_ok=hfalcon_sign(algorithm,signature,&signature_length,message,sizeof(message),secret_key);
        hbox_test_rng_failure_restore();
        if(sign_ok
                || signature_length!=0
                || !hbox_test_is_zero(signature,signature_bytes))
        {
            printf("hcrypto rng failure: falcon sign failure not handled!\r\n");
            ok=false;
        }
        if(!hfalcon_sign(algorithm,signature,&signature_length,message,sizeof(message),secret_key)
                || !hfalcon_verify(algorithm,signature,signature_length,message,sizeof(message),public_key))
        {
            printf("hcrypto rng failure: falcon sign recovery flow failed!\r\n");
            ok=false;
        }
    }
    return ok;
}

#define HBOX_TEST_HMLKEM_RNG_FAILURE(NAME,PREFIX,PK_BYTES,SK_BYTES,CT_BYTES,SS_BYTES) \
static bool hbox_test_##NAME##_rng_failure(void) \
{ \
    bool ok=true; \
    uint8_t public_key[PK_BYTES]; \
    uint8_t secret_key[SK_BYTES]; \
    uint8_t ciphertext[CT_BYTES]; \
    uint8_t shared_secret[SS_BYTES]; \
    if(!PREFIX##_keypair(public_key,secret_key)) \
    { \
        printf("hcrypto rng failure: " #NAME " normal keypair failed!\r\n"); \
        return false; \
    } \
    memset(public_key,0xAA,sizeof(public_key)); \
    memset(secret_key,0xAA,sizeof(secret_key)); \
    hbox_test_rng_failure_install(); \
    bool keypair_ok=PREFIX##_keypair(public_key,secret_key); \
    hbox_test_rng_failure_restore(); \
    if(keypair_ok || !hbox_test_is_zero(public_key,sizeof(public_key)) \
            || !hbox_test_is_zero(secret_key,sizeof(secret_key))) \
    { \
        printf("hcrypto rng failure: " #NAME " keypair failure not handled!\r\n"); \
        ok=false; \
    } \
    if(!PREFIX##_keypair(public_key,secret_key)) \
    { \
        printf("hcrypto rng failure: " #NAME " keypair recovery failed!\r\n"); \
        return false; \
    } \
    memset(ciphertext,0xAA,sizeof(ciphertext)); \
    memset(shared_secret,0xAA,sizeof(shared_secret)); \
    hbox_test_rng_failure_install(); \
    bool encaps_ok=PREFIX##_encaps(ciphertext,shared_secret,public_key); \
    hbox_test_rng_failure_restore(); \
    if(encaps_ok || !hbox_test_is_zero(ciphertext,sizeof(ciphertext)) \
            || !hbox_test_is_zero(shared_secret,sizeof(shared_secret))) \
    { \
        printf("hcrypto rng failure: " #NAME " encaps failure not handled!\r\n"); \
        ok=false; \
    } \
    if(!PREFIX##_encaps(ciphertext,shared_secret,public_key)) \
    { \
        printf("hcrypto rng failure: " #NAME " encaps recovery failed!\r\n"); \
        return false; \
    } \
    return ok; \
}

HBOX_TEST_HMLKEM_RNG_FAILURE(hmlkem512,hmlkem512,HMLKEM512_PUBLIC_KEY_BYTES,HMLKEM512_SECRET_KEY_BYTES,HMLKEM512_CIPHERTEXT_BYTES,HMLKEM512_SHARED_SECRET_BYTES)
HBOX_TEST_HMLKEM_RNG_FAILURE(hmlkem768,hmlkem768,HMLKEM768_PUBLIC_KEY_BYTES,HMLKEM768_SECRET_KEY_BYTES,HMLKEM768_CIPHERTEXT_BYTES,HMLKEM768_SHARED_SECRET_BYTES)
HBOX_TEST_HMLKEM_RNG_FAILURE(hmlkem1024,hmlkem1024,HMLKEM1024_PUBLIC_KEY_BYTES,HMLKEM1024_SECRET_KEY_BYTES,HMLKEM1024_CIPHERTEXT_BYTES,HMLKEM1024_SHARED_SECRET_BYTES)

#define HBOX_TEST_HMLDSA_RNG_FAILURE(NAME,PREFIX,PK_BYTES,SK_BYTES,SIG_BYTES) \
static bool hbox_test_##NAME##_rng_failure(void) \
{ \
    bool ok=true; \
    uint8_t public_key[PK_BYTES]; \
    uint8_t secret_key[SK_BYTES]; \
    uint8_t signature[SIG_BYTES]; \
    uint8_t seed[HMLDSA_SEED_BYTES]={0}; \
    static const uint8_t message[]="ML-DSA rng failure"; \
    if(!PREFIX##_keypair_derand(public_key,secret_key,seed)) \
    { \
        printf("hcrypto rng failure: " #NAME " deterministic keypair failed!\r\n"); \
        return false; \
    } \
    memset(public_key,0xAA,sizeof(public_key)); \
    memset(secret_key,0xAA,sizeof(secret_key)); \
    hbox_test_rng_failure_install(); \
    bool keypair_ok=PREFIX##_keypair(public_key,secret_key); \
    hbox_test_rng_failure_restore(); \
    if(keypair_ok || !hbox_test_is_zero(public_key,sizeof(public_key)) \
            || !hbox_test_is_zero(secret_key,sizeof(secret_key))) \
    { \
        printf("hcrypto rng failure: " #NAME " keypair failure not handled!\r\n"); \
        ok=false; \
    } \
    memset(public_key,0xAA,sizeof(public_key)); \
    memset(secret_key,0xAA,sizeof(secret_key)); \
    if(PREFIX##_keypair_derand(public_key,secret_key,NULL) \
            || !hbox_test_is_zero(public_key,sizeof(public_key)) \
            || !hbox_test_is_zero(secret_key,sizeof(secret_key))) \
    { \
        printf("hcrypto rng failure: " #NAME " keypair derand failure not handled!\r\n"); \
        ok=false; \
    } \
    if(!PREFIX##_keypair(public_key,secret_key)) \
    { \
        printf("hcrypto rng failure: " #NAME " keypair recovery failed!\r\n"); \
        return false; \
    } \
    memset(signature,0xAA,sizeof(signature)); \
    hbox_test_rng_failure_install(); \
    bool sign_ok=PREFIX##_sign(signature,message,sizeof(message)-1,secret_key); \
    hbox_test_rng_failure_restore(); \
    if(sign_ok || !hbox_test_is_zero(signature,sizeof(signature))) \
    { \
        printf("hcrypto rng failure: " #NAME " sign failure not handled!\r\n"); \
        ok=false; \
    } \
    memset(signature,0xAA,sizeof(signature)); \
    if(PREFIX##_sign_derand(signature,message,sizeof(message)-1,secret_key,NULL) \
            || !hbox_test_is_zero(signature,sizeof(signature))) \
    { \
        printf("hcrypto rng failure: " #NAME " sign derand failure not handled!\r\n"); \
        ok=false; \
    } \
    if(!PREFIX##_sign(signature,message,sizeof(message)-1,secret_key) \
            || !PREFIX##_verify(signature,message,sizeof(message)-1,public_key)) \
    { \
        printf("hcrypto rng failure: " #NAME " recovery flow failed!\r\n"); \
        ok=false; \
    } \
    return ok; \
}

HBOX_TEST_HMLDSA_RNG_FAILURE(hmldsa44,hmldsa44,HMLDSA44_PUBLIC_KEY_BYTES,HMLDSA44_SECRET_KEY_BYTES,HMLDSA44_SIGNATURE_BYTES)
HBOX_TEST_HMLDSA_RNG_FAILURE(hmldsa65,hmldsa65,HMLDSA65_PUBLIC_KEY_BYTES,HMLDSA65_SECRET_KEY_BYTES,HMLDSA65_SIGNATURE_BYTES)
HBOX_TEST_HMLDSA_RNG_FAILURE(hmldsa87,hmldsa87,HMLDSA87_PUBLIC_KEY_BYTES,HMLDSA87_SECRET_KEY_BYTES,HMLDSA87_SIGNATURE_BYTES)

static bool hbox_test_hslhdsa_rng_failure(void)
{
    bool ok=true;
    uint8_t public_key[HSLHDSA_SHA2_128S_PUBLIC_KEY_BYTES];
    uint8_t secret_key[HSLHDSA_SHA2_128S_SECRET_KEY_BYTES];
    uint8_t signature[HSLHDSA_SHA2_128S_SIGNATURE_BYTES];
    uint8_t seed[HSLHDSA_SHA2_128S_SEED_BYTES]={0};
    static const uint8_t message[]="SLH-DSA rng failure";
    if(!hslhdsa_sha2_128s_keypair_derand(public_key,secret_key,seed))
    {
        printf("hcrypto rng failure: slhdsa deterministic keypair failed!\r\n");
        return false;
    }
    memset(public_key,0xAA,sizeof(public_key));
    memset(secret_key,0xAA,sizeof(secret_key));
    hbox_test_rng_failure_install();
    bool keypair_ok=hslhdsa_sha2_128s_keypair(public_key,secret_key);
    hbox_test_rng_failure_restore();
    if(keypair_ok || !hbox_test_is_zero(public_key,sizeof(public_key))
            || !hbox_test_is_zero(secret_key,sizeof(secret_key)))
    {
        printf("hcrypto rng failure: slhdsa keypair failure not handled!\r\n");
        ok=false;
    }
    memset(public_key,0xAA,sizeof(public_key));
    memset(secret_key,0xAA,sizeof(secret_key));
    if(hslhdsa_sha2_128s_keypair_derand(public_key,secret_key,NULL)
            || !hbox_test_is_zero(public_key,sizeof(public_key))
            || !hbox_test_is_zero(secret_key,sizeof(secret_key)))
    {
        printf("hcrypto rng failure: slhdsa keypair derand failure not handled!\r\n");
        ok=false;
    }
    if(!hslhdsa_sha2_128s_keypair(public_key,secret_key))
    {
        printf("hcrypto rng failure: slhdsa keypair recovery failed!\r\n");
        return false;
    }
    memset(signature,0xAA,sizeof(signature));
    hbox_test_rng_failure_install();
    bool sign_ok=hslhdsa_sha2_128s_sign(signature,message,sizeof(message)-1,secret_key);
    hbox_test_rng_failure_restore();
    if(sign_ok || !hbox_test_is_zero(signature,sizeof(signature)))
    {
        printf("hcrypto rng failure: slhdsa sign failure not handled!\r\n");
        ok=false;
    }
    memset(signature,0xAA,sizeof(signature));
    if(hslhdsa_sha2_128s_sign_derand(signature,message,sizeof(message)-1,secret_key,NULL)
            || !hbox_test_is_zero(signature,sizeof(signature)))
    {
        printf("hcrypto rng failure: slhdsa sign derand failure not handled!\r\n");
        ok=false;
    }
    if(!hslhdsa_sha2_128s_sign(signature,message,sizeof(message)-1,secret_key)
            || !hslhdsa_sha2_128s_verify(signature,message,sizeof(message)-1,public_key))
    {
        printf("hcrypto rng failure: slhdsa recovery flow failed!\r\n");
        ok=false;
    }
    return ok;
}

static bool hbox_test_hlms_rng_failure(void)
{
    bool ok=true;
    hlms_params_t params={0};
    static const uint8_t message[]="LMS rng failure";
    if(!hlms_params_init(&params,HLMS_LMS_TYPE_SHA256_M32_H5,HLMS_LMOTS_TYPE_SHA256_N32_W8))
    {
        printf("hcrypto rng failure: lms params failed!\r\n");
        return false;
    }
    size_t public_key_length=hlms_public_key_size(&params);
    size_t private_key_length=hlms_private_key_size(&params);
    size_t signature_length=hlms_signature_size(&params);
    std::vector<uint8_t> public_key(public_key_length);
    std::vector<uint8_t> private_key(private_key_length);
    std::vector<uint8_t> signature(signature_length);
    uint8_t seed[HLMS_MAX_HASH_BYTES]={0};
    uint8_t identifier[16]={0};
    if(!hlms_keypair_derand(&params,public_key.data(),public_key_length,private_key.data(),private_key_length,seed,identifier))
    {
        printf("hcrypto rng failure: lms deterministic keypair failed!\r\n");
        return false;
    }
    memset(public_key.data(),0xAA,public_key_length);
    memset(private_key.data(),0xAA,private_key_length);
    hbox_test_rng_failure_install();
    bool keypair_ok=hlms_keypair(&params,public_key.data(),public_key_length,private_key.data(),private_key_length);
    hbox_test_rng_failure_restore();
    if(keypair_ok || !hbox_test_is_zero(public_key.data(),public_key_length)
            || !hbox_test_is_zero(private_key.data(),private_key_length))
    {
        printf("hcrypto rng failure: lms keypair failure not handled!\r\n");
        ok=false;
    }
    if(!hlms_keypair(&params,public_key.data(),public_key_length,private_key.data(),private_key_length))
    {
        printf("hcrypto rng failure: lms keypair recovery failed!\r\n");
        return false;
    }
    memset(signature.data(),0xAA,signature_length);
    hbox_test_rng_failure_install();
    bool sign_ok=hlms_sign(&params,signature.data(),signature_length,message,sizeof(message)-1,private_key.data(),private_key_length);
    hbox_test_rng_failure_restore();
    if(sign_ok || !hbox_test_is_zero(signature.data(),signature_length))
    {
        printf("hcrypto rng failure: lms sign failure not handled!\r\n");
        ok=false;
    }
    if(!hlms_sign(&params,signature.data(),signature_length,message,sizeof(message)-1,private_key.data(),private_key_length)
            || !hlms_verify(signature.data(),signature_length,message,sizeof(message)-1,public_key.data(),public_key_length))
    {
        printf("hcrypto rng failure: lms recovery flow failed!\r\n");
        ok=false;
    }
    return ok;
}

static bool hbox_test_hhss_rng_failure(void)
{
    bool ok=true;
    hhss_params_t params={0};
    hlms_params_t levels[2];
    memset(levels,0,sizeof(levels));
    static const uint8_t message[]="HSS rng failure";
    if(!hlms_params_init(&levels[0],HLMS_LMS_TYPE_SHA256_M32_H5,HLMS_LMOTS_TYPE_SHA256_N32_W8)
            || !hlms_params_init(&levels[1],HLMS_LMS_TYPE_SHAKE_M32_H5,HLMS_LMOTS_TYPE_SHAKE_N32_W8)
            || !hhss_params_init(&params,2,levels))
    {
        printf("hcrypto rng failure: hss params failed!\r\n");
        return false;
    }
    size_t public_key_length=hhss_public_key_size(&params);
    size_t private_key_length=hhss_private_key_size(&params);
    size_t signature_length=hhss_signature_size(&params);
    std::vector<uint8_t> public_key(public_key_length);
    std::vector<uint8_t> private_key(private_key_length);
    std::vector<uint8_t> signature(signature_length);
    if(!hhss_keypair(&params,public_key.data(),public_key_length,private_key.data(),private_key_length))
    {
        printf("hcrypto rng failure: hss normal keypair failed!\r\n");
        return false;
    }
    memset(public_key.data(),0xAA,public_key_length);
    memset(private_key.data(),0xAA,private_key_length);
    hbox_test_rng_failure_install();
    bool keypair_ok=hhss_keypair(&params,public_key.data(),public_key_length,private_key.data(),private_key_length);
    hbox_test_rng_failure_restore();
    if(keypair_ok || !hbox_test_is_zero(public_key.data(),public_key_length)
            || !hbox_test_is_zero(private_key.data(),private_key_length))
    {
        printf("hcrypto rng failure: hss keypair failure not handled!\r\n");
        ok=false;
    }
    if(!hhss_keypair(&params,public_key.data(),public_key_length,private_key.data(),private_key_length))
    {
        printf("hcrypto rng failure: hss keypair recovery failed!\r\n");
        return false;
    }
    memset(signature.data(),0xAA,signature_length);
    hbox_test_rng_failure_install();
    bool sign_ok=hhss_sign(signature.data(),signature_length,message,sizeof(message)-1,private_key.data(),private_key_length);
    hbox_test_rng_failure_restore();
    if(sign_ok || !hbox_test_is_zero(signature.data(),signature_length))
    {
        printf("hcrypto rng failure: hss sign failure not handled!\r\n");
        ok=false;
    }
    if(!hhss_sign(signature.data(),signature_length,message,sizeof(message)-1,private_key.data(),private_key_length)
            || !hhss_verify(signature.data(),signature_length,message,sizeof(message)-1,public_key.data(),public_key_length))
    {
        printf("hcrypto rng failure: hss recovery flow failed!\r\n");
        ok=false;
    }
    return ok;
}

static bool hbox_test_hxmss_rng_failure(void)
{
    bool ok=true;
    uint32_t oid=HXMSS_OID_SHA2_10_256;
    size_t public_key_length=hxmss_public_key_size(oid);
    size_t private_key_length=hxmss_private_key_size(oid);
    size_t signature_length=hxmss_signature_size(oid);
    std::vector<uint8_t> public_key(public_key_length);
    std::vector<uint8_t> private_key(private_key_length);
    std::vector<uint8_t> signature(signature_length);
    uint8_t seed[3*HXMSS_MAX_N]={0};
    static const uint8_t message[]="XMSS rng failure";
    if(!hxmss_keypair_derand(oid,public_key.data(),public_key_length,private_key.data(),private_key_length,seed))
    {
        printf("hcrypto rng failure: xmss deterministic keypair failed!\r\n");
        return false;
    }
    memset(public_key.data(),0xAA,public_key_length);
    memset(private_key.data(),0xAA,private_key_length);
    hbox_test_rng_failure_install();
    bool keypair_ok=hxmss_keypair(oid,public_key.data(),public_key_length,private_key.data(),private_key_length);
    hbox_test_rng_failure_restore();
    if(keypair_ok || !hbox_test_is_zero(public_key.data(),public_key_length)
            || !hbox_test_is_zero(private_key.data(),private_key_length))
    {
        printf("hcrypto rng failure: xmss keypair failure not handled!\r\n");
        ok=false;
    }
    memset(public_key.data(),0xAA,public_key_length);
    memset(private_key.data(),0xAA,private_key_length);
    if(hxmss_keypair_derand(oid,public_key.data(),public_key_length,private_key.data(),private_key_length,NULL)
            || !hbox_test_is_zero(public_key.data(),public_key_length)
            || !hbox_test_is_zero(private_key.data(),private_key_length))
    {
        printf("hcrypto rng failure: xmss keypair derand failure not handled!\r\n");
        ok=false;
    }
    if(!hxmss_keypair(oid,public_key.data(),public_key_length,private_key.data(),private_key_length))
    {
        printf("hcrypto rng failure: xmss keypair recovery failed!\r\n");
        return false;
    }
    if(!hxmss_sign(signature.data(),signature_length,message,sizeof(message)-1,private_key.data(),private_key_length)
            || !hxmss_verify(signature.data(),signature_length,message,sizeof(message)-1,public_key.data(),public_key_length))
    {
        printf("hcrypto rng failure: xmss normal sign failed!\r\n");
        return false;
    }
    std::vector<uint8_t> bad_private_key=private_key;
    if(!hxmss_keypair_derand(oid,public_key.data(),public_key_length,bad_private_key.data(),private_key_length,seed))
    {
        return false;
    }
    bad_private_key[8+2*32]^=0x01;
    memset(signature.data(),0xAA,signature_length);
    if(hxmss_sign(signature.data(),signature_length,message,sizeof(message)-1,bad_private_key.data(),private_key_length)
            || !hbox_test_is_zero(signature.data(),signature_length))
    {
        printf("hcrypto rng failure: xmss sign failure not handled!\r\n");
        ok=false;
    }
    return ok;
}

static bool hbox_test_hgost_rng_failure(void)
{
    bool ok=true;
    const hgost_curve_t *curve=hgost_curve_get(HGOST_CURVE_GC256A);
    uint8_t public_key[64];
    uint8_t private_key[32];
    uint8_t signature[64];
    static const uint8_t message[]="GOST rng failure";
    if((curve==NULL) || !hgost_keygen(curve,public_key,private_key)
            || !hgost_sign(curve,private_key,message,sizeof(message)-1,NULL,signature)
            || !hgost_verify(curve,public_key,message,sizeof(message)-1,signature))
    {
        printf("hcrypto rng failure: gost normal flow failed!\r\n");
        return false;
    }
    memset(public_key,0xAA,sizeof(public_key));
    memset(private_key,0xAA,sizeof(private_key));
    hbox_test_rng_failure_install();
    bool keygen_ok=hgost_keygen(curve,public_key,private_key);
    hbox_test_rng_failure_restore();
    if(keygen_ok || !hbox_test_is_zero(public_key,sizeof(public_key))
            || !hbox_test_is_zero(private_key,sizeof(private_key)))
    {
        printf("hcrypto rng failure: gost keygen failure not handled!\r\n");
        ok=false;
    }
    if(!hgost_keygen(curve,public_key,private_key))
    {
        printf("hcrypto rng failure: gost keygen recovery failed!\r\n");
        return false;
    }
    memset(signature,0xAA,sizeof(signature));
    hbox_test_rng_failure_install();
    bool sign_ok=hgost_sign(curve,private_key,message,sizeof(message)-1,NULL,signature);
    hbox_test_rng_failure_restore();
    if(sign_ok || !hbox_test_is_zero(signature,sizeof(signature)))
    {
        printf("hcrypto rng failure: gost sign failure not handled!\r\n");
        ok=false;
    }
    if(!hgost_sign(curve,private_key,message,sizeof(message)-1,NULL,signature)
            || !hgost_verify(curve,public_key,message,sizeof(message)-1,signature))
    {
        printf("hcrypto rng failure: gost recovery flow failed!\r\n");
        ok=false;
    }
    return ok;
}

#endif // HBOX_TEST_RNG_INJECTION_SUPPORTED

int hbox_test_rng_failure(void)
{
#if !HBOX_TEST_RNG_INJECTION_SUPPORTED
    printf("hcrypto rng failure: 当前平台不支持 getrandom 失败注入，跳过\r\n");
    return 0;
#else
    bool ok=true;
    const hruntime_symbol_t *symbol=hruntime_symbol_find("hpkcs1_check_padding_ex");
    if((symbol==NULL) || (symbol->symbol_addr!=(uintptr_t)&hpkcs1_check_padding_ex))
    {
        printf("hcrypto rng failure: hpkcs1_check_padding_ex symbol missing!\r\n");
        ok=false;
    }
    ok=(hbox_test_ecdsa_rng_failure() && ok);
    ok=(hbox_test_ecdsa224_rng_failure() && ok);
    ok=(hbox_test_ecdsa384_rng_failure() && ok);
    ok=(hbox_test_ecdsa512_rng_failure() && ok);
    ok=(hbox_test_ecdsa521_rng_failure() && ok);
    ok=(hbox_test_x25519_rng_failure() && ok);
    ok=(hbox_test_x448_rng_failure() && ok);
    ok=(hbox_test_dsa_rng_failure() && ok);
    ok=(hbox_test_sm2_rng_failure() && ok);
    ok=(hbox_test_pss_rng_failure() && ok);
    ok=(hbox_test_ed448_rng_failure() && ok);
    ok=(hbox_test_ed25519_rng_failure() && ok);
    ok=(hbox_test_rsa_keygen_rng_failure() && ok);
    ok=(hbox_test_pkcs1_rng_failure() && ok);
    ok=(hbox_test_hrsa_kem_rng_failure() && ok);
    ok=(hbox_test_hfrodokem_rng_failure() && ok);
    ok=(hbox_test_hsntrup_rng_failure() && ok);
    ok=(hbox_test_hfalcon_rng_failure() && ok);
    ok=(hbox_test_hmlkem512_rng_failure() && ok);
    ok=(hbox_test_hmlkem768_rng_failure() && ok);
    ok=(hbox_test_hmlkem1024_rng_failure() && ok);
    ok=(hbox_test_hmldsa44_rng_failure() && ok);
    ok=(hbox_test_hmldsa65_rng_failure() && ok);
    ok=(hbox_test_hmldsa87_rng_failure() && ok);
    ok=(hbox_test_hslhdsa_rng_failure() && ok);
    ok=(hbox_test_hlms_rng_failure() && ok);
    ok=(hbox_test_hhss_rng_failure() && ok);
    ok=(hbox_test_hxmss_rng_failure() && ok);
    ok=(hbox_test_hgost_rng_failure() && ok);
    printf("hcrypto rng failure: %s\r\n",ok?"ok":"failed");
    return ok?0:1;
#endif
}

int main(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    return hbox_test_rng_failure();
}
