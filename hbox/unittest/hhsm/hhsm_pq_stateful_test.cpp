/*
 * hbox 单元测试
 * HSM后量子KEM/签名与LMS/HSS/XMSS有状态签名机制测试。
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <stdarg.h>
#include <vector>
#include <thread>
#include <atomic>
#include <mutex>
#include "hbox.h"

#define CHECK(cond) \
    do \
    { \
        if(!(cond)) \
        { \
            fprintf(stderr,"hhsm_pq_stateful_test: %s:%d: %s\r\n",__FILE__,__LINE__,#cond); \
            return false; \
        } \
    } while(0)

static bool hex_to_bytes(const char *hex,uint8_t *out,size_t capacity,size_t *out_length)
{
    size_t len=strlen(hex);
    if(((len%2U)!=0U)||((len/2U)>capacity)) return false;
    for(size_t i=0;i<len/2U;i++)
    {
        auto nibble=[](char c)->int
        {
            if(c>='0'&&c<='9') return c-'0';
            if(c>='a'&&c<='f') return c-'a'+10;
            if(c>='A'&&c<='F') return c-'A'+10;
            return -1;
        };
        int hi=nibble(hex[i*2U]);
        int lo=nibble(hex[i*2U+1U]);
        if((hi<0)||(lo<0)) return false;
        out[i]=(uint8_t)((hi<<4)|lo);
    }
    *out_length=len/2U;
    return true;
}

static bool is_all_zero(const uint8_t *data,size_t length)
{
    uint8_t acc=0U;
    for(size_t i=0;i<length;i++) acc=(uint8_t)(acc|data[i]);
    return acc==0U;
}

struct Env
{
    hhsm_context_t *context;
    hhsm_provider_t *provider;
    hhsm_session_t *session;
    bool mock;
};

static bool env_init(Env *env,bool mock)
{
    memset(env,0,sizeof(*env));
    env->mock=mock;
    hhsm_runtime_config_t runtime;
    hhsm_runtime_config_init(&runtime);
    if(hhsm_context_create(&runtime,&env->context)!=HHSM_OK) return false;
    if(mock)
    {
        hhsm_mock_config_t cfg;
        hhsm_mock_config_init(&cfg);
        if(hhsm_mock_provider_create(env->context,&cfg,&env->provider)!=HHSM_OK) return false;
        hhsm_session_open_params_t op;
        hhsm_session_open_params_init(&op);
        op.slot_id=0U;
        op.flags=HHSM_SESSION_FLAG_READ_WRITE;
        if(hhsm_session_open(env->provider,&op,&env->session)!=HHSM_OK) return false;
        const uint8_t pin[]={'1','2','3','4'};
        if(hhsm_session_login(env->session,HHSM_ROLE_USER,pin,sizeof(pin))!=HHSM_OK) return false;
    }
    else
    {
        hhsm_soft_config_t cfg;
        hhsm_soft_config_init(&cfg);
        if(hhsm_soft_provider_create(env->context,&cfg,&env->provider)!=HHSM_OK) return false;
        const uint8_t so_pin[]={'S','O','P','I','N','1'};
        const uint8_t user_pin[]={'U','S','E','R','1'};
        if(hhsm_token_init(env->provider,0U,so_pin,sizeof(so_pin),"PqTok")!=HHSM_OK) return false;
        hhsm_session_open_params_t op;
        hhsm_session_open_params_init(&op);
        op.slot_id=0U;
        op.flags=HHSM_SESSION_FLAG_READ_WRITE;
        hhsm_session_t *so_session=NULL;
        if(hhsm_session_open(env->provider,&op,&so_session)!=HHSM_OK) return false;
        if(hhsm_session_login(so_session,HHSM_ROLE_SO,so_pin,sizeof(so_pin))!=HHSM_OK) return false;
        if(hhsm_user_pin_set(so_session,user_pin,sizeof(user_pin))!=HHSM_OK) return false;
        if(hhsm_session_logout(so_session)!=HHSM_OK) return false;
        if(hhsm_session_close(so_session)!=HHSM_OK) return false;
        if(hhsm_session_open(env->provider,&op,&env->session)!=HHSM_OK) return false;
        if(hhsm_session_login(env->session,HHSM_ROLE_USER,user_pin,sizeof(user_pin))!=HHSM_OK) return false;
    }
    return true;
}

static bool env_destroy(Env *env)
{
    bool ok=true;
    if(env->session!=NULL) ok=ok&&(hhsm_session_close(env->session)==HHSM_OK);
    if((env->provider!=NULL)&&(env->context!=NULL)) ok=ok&&(hhsm_context_unregister_provider(env->context,env->provider)==HHSM_OK);
    if(env->context!=NULL) hhsm_context_destroy(env->context);
    return ok;
}

static bool close_object(hhsm_object_t *object)
{
    if(object==NULL) return true;
    hhsm_error_t err=hhsm_object_destroy(object);
    if((err!=HHSM_OK)&&(err!=HHSM_ERR_INVALID_HANDLE)) return false;
    return hhsm_object_close(object)==HHSM_OK;
}

static bool generate_key(Env *env,hhsm_object_class_t object_class,hhsm_mechanism_t algorithm,
        uint32_t usage,const hhsm_mechanism_t *allowed,uint32_t allowed_count,const char *label,
        const hhsm_mechanism_params_t *params,hhsm_object_t **out)
{
    hhsm_object_template_t tmpl;
    hhsm_object_template_init(&tmpl);
    tmpl.object_class=object_class;
    tmpl.algorithm=algorithm;
    tmpl.usage=usage;
    for(uint32_t i=0;i<allowed_count&&i<HHSM_OBJECT_MAX_MECHANISMS;i++) tmpl.allowed_mechanisms[i]=allowed[i];
    tmpl.allowed_mechanism_count=allowed_count;
    snprintf(tmpl.label,sizeof(tmpl.label),"%s",label);
    tmpl.parameters=params;
    return hhsm_object_generate(env->session,&tmpl,out)==HHSM_OK;
}

static bool import_key(Env *env,hhsm_object_class_t object_class,hhsm_mechanism_t algorithm,
        uint32_t usage,const hhsm_mechanism_t *allowed,uint32_t allowed_count,const char *label,
        const uint8_t *material,size_t material_length,const hhsm_mechanism_params_t *params,
        hhsm_object_t **out)
{
    hhsm_object_template_t tmpl;
    hhsm_object_template_init(&tmpl);
    tmpl.object_class=object_class;
    tmpl.algorithm=algorithm;
    tmpl.usage=usage;
    for(uint32_t i=0;i<allowed_count&&i<HHSM_OBJECT_MAX_MECHANISMS;i++) tmpl.allowed_mechanisms[i]=allowed[i];
    tmpl.allowed_mechanism_count=allowed_count;
    snprintf(tmpl.label,sizeof(tmpl.label),"%s",label);
    tmpl.material=material;
    tmpl.material_length=material_length;
    tmpl.parameters=params;
    return hhsm_object_import(env->session,&tmpl,out)==HHSM_OK;
}

static bool export_public_import(Env *env,hhsm_object_t *private_object,hhsm_mechanism_t algorithm,
        uint32_t usage,const hhsm_mechanism_t *allowed,uint32_t allowed_count,
        const char *label,const hhsm_mechanism_params_t *params,hhsm_object_t **out_public)
{
    std::vector<uint8_t> public_blob(HHSM_SOFT_MAX_OBJECT_BYTES);
    size_t public_length=0U;
    if(hhsm_object_export_public_key(private_object,public_blob.data(),public_blob.size(),&public_length)!=HHSM_OK)
    {
        return false;
    }
    return import_key(env,HHSM_OBJECT_CLASS_PUBLIC_KEY,algorithm,usage,allowed,allowed_count,label,
            public_blob.data(),public_length,params,out_public);
}

static hhsm_error_t sign_data(hhsm_object_t *key,const hhsm_mechanism_params_t *base_params,
        const uint8_t *message,size_t message_length,uint8_t *signature,size_t capacity,size_t *signature_length)
{
    hhsm_mechanism_params_t params=*base_params;
    params.kind=HHSM_OPERATION_KIND_SIGN;
    hhsm_object_operation_request_t req;
    hhsm_object_operation_request_init(&req);
    req.kind=HHSM_OPERATION_KIND_SIGN;
    req.mechanism=params.mechanism;
    req.parameters=&params;
    req.input=message;
    req.input_length=message_length;
    req.output=signature;
    req.output_capacity=capacity;
    req.output_length=signature_length;
    return hhsm_object_use(key,&req);
}

static hhsm_error_t verify_data(hhsm_object_t *key,const hhsm_mechanism_params_t *base_params,
        const uint8_t *message,size_t message_length,
        const uint8_t *signature,size_t signature_length)
{
    hhsm_mechanism_params_t params=*base_params;
    params.kind=HHSM_OPERATION_KIND_VERIFY;
    params.tag=signature;
    params.tag_length=signature_length;
    hhsm_object_operation_request_t req;
    hhsm_object_operation_request_init(&req);
    req.kind=HHSM_OPERATION_KIND_VERIFY;
    req.mechanism=params.mechanism;
    req.parameters=&params;
    req.input=message;
    req.input_length=message_length;
    size_t out_len=0U;
    req.output_length=&out_len;
    return hhsm_object_use(key,&req);
}

static hhsm_error_t stateful_sign(hhsm_object_t *key,const hhsm_mechanism_params_t *base_params,
        const uint8_t *message,size_t message_length,uint8_t *signature,size_t capacity,size_t *signature_length,
        bool explicit_api)
{
    hhsm_mechanism_params_t params=*base_params;
    params.kind=HHSM_OPERATION_KIND_SIGN;
    hhsm_object_operation_request_t req;
    hhsm_object_operation_request_init(&req);
    req.kind=HHSM_OPERATION_KIND_SIGN;
    req.mechanism=params.mechanism;
    req.parameters=&params;
    req.input=message;
    req.input_length=message_length;
    req.output=signature;
    req.output_capacity=capacity;
    req.output_length=signature_length;
    return explicit_api?hhsm_object_stateful_sign(key,&req):hhsm_object_use(key,&req);
}

static hhsm_error_t kem_encaps(hhsm_object_t *public_key,hhsm_mechanism_t mechanism,uint32_t variant,
        const uint8_t *randomizer,size_t randomizer_length,
        uint8_t *ciphertext,size_t ciphertext_capacity,size_t *ciphertext_length,
        uint8_t *shared_secret,size_t shared_capacity,size_t *shared_length)
{
    hhsm_mechanism_params_t params;
    hhsm_mechanism_params_init(&params);
    params.mechanism=mechanism;
    params.kind=HHSM_OPERATION_KIND_ENCRYPT;
    params.variant=variant;
    params.shared_secret=shared_secret;
    params.shared_secret_capacity=shared_capacity;
    params.shared_secret_length=shared_length;
    if(randomizer!=NULL)
    {
        params.flags=HHSM_PARAM_FLAG_DETERMINISTIC;
        params.randomizer=randomizer;
        params.randomizer_length=randomizer_length;
    }
    hhsm_object_operation_request_t req;
    hhsm_object_operation_request_init(&req);
    req.kind=HHSM_OPERATION_KIND_ENCRYPT;
    req.mechanism=mechanism;
    req.parameters=&params;
    req.output=ciphertext;
    req.output_capacity=ciphertext_capacity;
    req.output_length=ciphertext_length;
    return hhsm_object_use(public_key,&req);
}

static hhsm_error_t kem_decaps(hhsm_object_t *private_key,hhsm_mechanism_t mechanism,uint32_t variant,
        const uint8_t *ciphertext,size_t ciphertext_length,
        uint8_t *shared_secret,size_t shared_capacity,size_t *shared_length)
{
    hhsm_mechanism_params_t params;
    hhsm_mechanism_params_init(&params);
    params.mechanism=mechanism;
    params.kind=HHSM_OPERATION_KIND_DECRYPT;
    params.variant=variant;
    params.shared_secret=shared_secret;
    params.shared_secret_capacity=shared_capacity;
    params.shared_secret_length=shared_length;
    hhsm_object_operation_request_t req;
    hhsm_object_operation_request_init(&req);
    req.kind=HHSM_OPERATION_KIND_DECRYPT;
    req.mechanism=mechanism;
    req.parameters=&params;
    req.input=ciphertext;
    req.input_length=ciphertext_length;
    size_t out_len=0U;
    req.output_length=&out_len;
    return hhsm_object_use(private_key,&req);
}

struct KemCase
{
    hhsm_mechanism_t mechanism;
    uint32_t variant;
    size_t public_key_bytes;
    size_t secret_key_bytes;
    size_t ciphertext_bytes;
    size_t shared_secret_bytes;
};

static bool test_pq_capabilities_and_mapping()
{
    bool ok=true;
    const hhsm_mechanism_t pq_kems[]={HHSM_MECH_ML_KEM,HHSM_MECH_FRODO_KEM,HHSM_MECH_SNTRUP_KEM,HHSM_MECH_HYBRID_KEM};
    const hhsm_mechanism_t pq_sigs[]={HHSM_MECH_ML_DSA,HHSM_MECH_SLH_DSA,HHSM_MECH_FALCON};
    const hhsm_mechanism_t stateful[]={HHSM_MECH_LMS,HHSM_MECH_HSS,HHSM_MECH_XMSS};
    for(size_t i=0;i<sizeof(pq_kems)/sizeof(pq_kems[0]);i++)
    {
        CHECK(hhsm_mechanism_is_post_quantum(pq_kems[i]));
        CHECK(!hhsm_mechanism_is_stateful(pq_kems[i]));
    }
    for(size_t i=0;i<sizeof(pq_sigs)/sizeof(pq_sigs[0]);i++)
    {
        CHECK(hhsm_mechanism_is_post_quantum(pq_sigs[i]));
        CHECK(!hhsm_mechanism_is_stateful(pq_sigs[i]));
    }
    for(size_t i=0;i<sizeof(stateful)/sizeof(stateful[0]);i++)
    {
        CHECK(hhsm_mechanism_is_post_quantum(stateful[i]));
        CHECK(hhsm_mechanism_is_stateful(stateful[i]));
    }
    CHECK(!hhsm_mechanism_is_post_quantum(HHSM_MECH_AES_GCM));
    CHECK(!hhsm_mechanism_is_stateful(HHSM_MECH_RSA_PSS));

    hhsm_mechanism_t mech=HHSM_MECH_NONE;
    hhsm_hash_algorithm_t hash=HHSM_HASH_NONE;
    CHECK(hhsm_signature_algorithm_to_mechanism(HX509_SIGNATURE_ALGORITHM_ML_DSA_44,&mech,&hash)==HHSM_OK);
    CHECK(mech==HHSM_MECH_ML_DSA);
    hhsm_mechanism_params_t p;
    hhsm_mechanism_params_init(&p);
    CHECK(hhsm_mechanism_params_from_signature_algorithm(HX509_SIGNATURE_ALGORITHM_ML_DSA_65,&p)==HHSM_OK);
    CHECK(p.mechanism==HHSM_MECH_ML_DSA && p.variant==HHSM_MLDSA_65);
    hx509_signature_algorithm_t alg=HX509_SIGNATURE_ALGORITHM_UNKNOWN;
    CHECK(hhsm_mechanism_to_signature_algorithm(&p,&alg)==HHSM_OK && alg==HX509_SIGNATURE_ALGORITHM_ML_DSA_65);
    CHECK(hhsm_mechanism_params_from_signature_algorithm(HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_256F,&p)==HHSM_OK);
    CHECK(p.mechanism==HHSM_MECH_SLH_DSA && p.variant==HHSM_SLHDSA_SHAKE_256F);
    CHECK(hhsm_mechanism_to_signature_algorithm(&p,&alg)==HHSM_OK && alg==HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_256F);
    CHECK(hhsm_mechanism_params_from_signature_algorithm(HX509_SIGNATURE_ALGORITHM_HSS_LMS,&p)==HHSM_OK);
    CHECK(p.mechanism==HHSM_MECH_HSS);
    CHECK(hhsm_mechanism_to_signature_algorithm(&p,&alg)==HHSM_OK && alg==HX509_SIGNATURE_ALGORITHM_HSS_LMS);
    return ok;
}

static bool test_pq_capabilities(Env *env)
{
    hhsm_provider_info_t info;
    CHECK(hhsm_provider_get_info(env->provider,&info)==HHSM_OK);
    CHECK((info.capabilities&HHSM_CAP_POST_QUANTUM)!=0U);
    CHECK((info.capabilities&HHSM_CAP_STATEFUL_SIGNATURE)!=0U);
    const hhsm_mechanism_t mechanisms[]={
        HHSM_MECH_ML_KEM,HHSM_MECH_FRODO_KEM,HHSM_MECH_SNTRUP_KEM,HHSM_MECH_HYBRID_KEM,
        HHSM_MECH_ML_DSA,HHSM_MECH_SLH_DSA,HHSM_MECH_FALCON,
        HHSM_MECH_LMS,HHSM_MECH_HSS,HHSM_MECH_XMSS
    };
    for(size_t i=0;i<sizeof(mechanisms)/sizeof(mechanisms[0]);i++)
    {
        bool supported=false;
        CHECK(hhsm_provider_has_mechanism(env->provider,mechanisms[i],&supported)==HHSM_OK && supported);
        hhsm_mechanism_info_t minfo;
        CHECK(hhsm_provider_get_mechanism_info(env->provider,mechanisms[i],&minfo)==HHSM_OK);
        CHECK((minfo.flags&HHSM_MECH_FLAG_POST_QUANTUM)!=0U);
        if(hhsm_mechanism_is_stateful(mechanisms[i]))
        {
            CHECK((minfo.flags&HHSM_MECH_FLAG_STATEFUL)!=0U);
            CHECK((minfo.flags&HHSM_MECH_FLAG_SIGNATURE)!=0U);
        }
    }
    return true;
}

static bool test_mlkem_kat(Env *env)
{
    static const char seed_hex[]=
        "7c9935a0b07694aa0c6d10e4db6b1add2fd81a25ccb148032dcd739936737f2d"
        "8626ed79d451140800e03b59b956f8210e556067407d13dc90fa9e8b872bfb8f";
    static const char coins_hex[]=
        "147c03f7a5bebba406c8fae1874d7f13c80efe79a3a9a874cc09fe76f6997615";
    static const char *const expected_ss_hex[]={
        "319839e82ab6b222de7b619e80da8391522bbb37677018494a4742c53f9abfdf",
        "e7184a0975ee3470878d2d159ec83129c8aec253d4ee17b4810311d198cd0368",
        "489dd1e9c2be4af3482bdb35bb26ce760e6e414da6ecbe489985748a825f1cd6"
    };
    const uint32_t variants[]={HHSM_MLKEM_512,HHSM_MLKEM_768,HHSM_MLKEM_1024};
    uint8_t seed[64];
    uint8_t coins[32];
    size_t seed_len=0U,coins_len=0U;
    CHECK(hex_to_bytes(seed_hex,seed,sizeof(seed),&seed_len) && seed_len==64U);
    CHECK(hex_to_bytes(coins_hex,coins,sizeof(coins),&coins_len) && coins_len==32U);
    const hhsm_mechanism_t allowed[1]={HHSM_MECH_ML_KEM};
    for(size_t i=0;i<3U;i++)
    {
        uint8_t expected_ss[32];
        size_t expected_len=0U;
        CHECK(hex_to_bytes(expected_ss_hex[i],expected_ss,sizeof(expected_ss),&expected_len) && expected_len==32U);
        hhsm_mechanism_params_t gp;
        hhsm_mechanism_params_init(&gp);
        gp.mechanism=HHSM_MECH_ML_KEM;
        gp.variant=variants[i];
        gp.flags=HHSM_PARAM_FLAG_DETERMINISTIC;
        gp.seed=seed;
        gp.seed_length=sizeof(seed);
        hhsm_object_t *priv=NULL,*pub=NULL;
        CHECK(generate_key(env,HHSM_OBJECT_CLASS_PRIVATE_KEY,HHSM_MECH_ML_KEM,HHSM_OBJECT_USAGE_DECRYPT,
                allowed,1U,"MlKemPriv",&gp,&priv));
        CHECK(export_public_import(env,priv,HHSM_MECH_ML_KEM,HHSM_OBJECT_USAGE_ENCRYPT,
                allowed,1U,"MlKemPub",&gp,&pub));
        std::vector<uint8_t> ct(4096);
        size_t ct_len=0U;
        uint8_t enc_ss[64],dec_ss[64];
        size_t enc_len=0U,dec_len=0U;
        CHECK(kem_encaps(pub,HHSM_MECH_ML_KEM,variants[i],coins,sizeof(coins),
                ct.data(),ct.size(),&ct_len,enc_ss,sizeof(enc_ss),&enc_len)==HHSM_OK);
        CHECK(ct_len>0U && enc_len==32U && memcmp(enc_ss,expected_ss,32U)==0);
        CHECK(kem_decaps(priv,HHSM_MECH_ML_KEM,variants[i],ct.data(),ct_len,
                dec_ss,sizeof(dec_ss),&dec_len)==HHSM_OK);
        CHECK(dec_len==32U && memcmp(dec_ss,expected_ss,32U)==0);
        /* 篡改密文为隐式拒绝，保持与hcrypto一致：长度正确但共享密钥不同 */
        std::vector<uint8_t> tampered=ct;
        tampered[ct_len/2U]^=0x01U;
        uint8_t tamper_ss[64];
        size_t tamper_len=0U;
        CHECK(kem_decaps(priv,HHSM_MECH_ML_KEM,variants[i],tampered.data(),ct_len,
                tamper_ss,sizeof(tamper_ss),&tamper_len)==HHSM_OK);
        CHECK(tamper_len==32U && memcmp(tamper_ss,expected_ss,32U)!=0);
        /* 错误密文长度拒绝并清零 */
        memset(dec_ss,0xAA,sizeof(dec_ss));
        CHECK(kem_decaps(priv,HHSM_MECH_ML_KEM,variants[i],ct.data(),ct_len-1U,
                dec_ss,sizeof(dec_ss),&dec_len)==HHSM_ERR_INVALID_ARGUMENT);
        CHECK(dec_len==0U && is_all_zero(dec_ss,sizeof(dec_ss)));
        /* 确定性种子长度错误拒绝 */
        hhsm_mechanism_params_t bad=gp;
        bad.seed_length=32U;
        hhsm_object_t *bad_key=NULL;
        CHECK(!generate_key(env,HHSM_OBJECT_CLASS_PRIVATE_KEY,HHSM_MECH_ML_KEM,HHSM_OBJECT_USAGE_DECRYPT,
                allowed,1U,"MlKemBad",&bad,&bad_key));
        CHECK(bad_key==NULL);
        /* 不支持的variant拒绝 */
        hhsm_mechanism_params_t bad_variant=gp;
        bad_variant.seed=NULL;
        bad_variant.seed_length=0U;
        bad_variant.flags=0U;
        bad_variant.variant=99U;
        CHECK(!generate_key(env,HHSM_OBJECT_CLASS_PRIVATE_KEY,HHSM_MECH_ML_KEM,HHSM_OBJECT_USAGE_DECRYPT,
                allowed,1U,"MlKemBadV",&bad_variant,&bad_key));
        CHECK(close_object(pub));
        CHECK(close_object(priv));
    }
    return true;
}

static bool test_pq_deterministic_kem(Env *env)
{
    /* FrodoKEM-640-AES 确定性密钥生成/封装一致性 */
    {
        const hhsm_mechanism_t allowed[1]={HHSM_MECH_FRODO_KEM};
        uint8_t seed[HFRODOKEM_640_KEYPAIR_COINS_BYTES];
        uint8_t coins[HFRODOKEM_640_ENCAPS_COINS_BYTES];
        for(size_t i=0;i<sizeof(seed);i++) seed[i]=(uint8_t)(i*3U+1U);
        for(size_t i=0;i<sizeof(coins);i++) coins[i]=(uint8_t)(i*5U+9U);
        std::vector<uint8_t> dpk(HFRODOKEM_640_PUBLIC_KEY_BYTES),dsk(HFRODOKEM_640_SECRET_KEY_BYTES);
        CHECK(hfrodokem_keypair_derand(HFRODOKEM_640_AES,dpk.data(),dsk.data(),seed));
        std::vector<uint8_t> dct(HFRODOKEM_640_CIPHERTEXT_BYTES);
        uint8_t dss[16];
        CHECK(hfrodokem_encaps_derand(HFRODOKEM_640_AES,dct.data(),dss,dpk.data(),coins));
        hhsm_mechanism_params_t gp;
        hhsm_mechanism_params_init(&gp);
        gp.mechanism=HHSM_MECH_FRODO_KEM;
        gp.variant=HHSM_FRODOKEM_640_AES;
        gp.flags=HHSM_PARAM_FLAG_DETERMINISTIC;
        gp.seed=seed;
        gp.seed_length=sizeof(seed);
        hhsm_object_t *priv=NULL,*pub=NULL;
        CHECK(generate_key(env,HHSM_OBJECT_CLASS_PRIVATE_KEY,HHSM_MECH_FRODO_KEM,HHSM_OBJECT_USAGE_DECRYPT,
                allowed,1U,"FrodoDet",&gp,&priv));
        CHECK(export_public_import(env,priv,HHSM_MECH_FRODO_KEM,HHSM_OBJECT_USAGE_ENCRYPT,
                allowed,1U,"FrodoDetPub",&gp,&pub));
        std::vector<uint8_t> ct(HFRODOKEM_640_CIPHERTEXT_BYTES);
        size_t ct_len=0U,ss_len=0U;
        uint8_t ss[16];
        CHECK(kem_encaps(pub,HHSM_MECH_FRODO_KEM,HHSM_FRODOKEM_640_AES,coins,sizeof(coins),
                ct.data(),ct.size(),&ct_len,ss,sizeof(ss),&ss_len)==HHSM_OK);
        CHECK(ct_len==dct.size() && memcmp(ct.data(),dct.data(),ct_len)==0);
        CHECK(ss_len==16U && memcmp(ss,dss,16U)==0);
        uint8_t dec[16];
        size_t dec_len=0U;
        CHECK(kem_decaps(priv,HHSM_MECH_FRODO_KEM,HHSM_FRODOKEM_640_AES,ct.data(),ct_len,
                dec,sizeof(dec),&dec_len)==HHSM_OK);
        CHECK(dec_len==16U && memcmp(dec,dss,16U)==0);
        CHECK(close_object(pub));
        CHECK(close_object(priv));
    }
    /* sntrup761 确定性密钥生成/封装一致性 */
    {
        const hhsm_mechanism_t allowed[1]={HHSM_MECH_SNTRUP_KEM};
        uint8_t seed[HSNTRUP_761_KEYPAIR_COINS_BYTES];
        uint8_t coins[HSNTRUP_761_ENCAPS_COINS_BYTES];
        for(size_t i=0;i<sizeof(seed);i++) seed[i]=(uint8_t)(i*7U+2U);
        for(size_t i=0;i<sizeof(coins);i++) coins[i]=(uint8_t)(i*9U+4U);
        std::vector<uint8_t> dpk(HSNTRUP_761_PUBLIC_KEY_BYTES),dsk(HSNTRUP_761_SECRET_KEY_BYTES);
        CHECK(hsntrup_keypair_derand(HSNTRUP_761,dpk.data(),dsk.data(),seed));
        std::vector<uint8_t> dct(HSNTRUP_761_CIPHERTEXT_BYTES);
        uint8_t dss[32];
        CHECK(hsntrup_encaps_derand(HSNTRUP_761,dct.data(),dss,dpk.data(),coins));
        hhsm_mechanism_params_t gp;
        hhsm_mechanism_params_init(&gp);
        gp.mechanism=HHSM_MECH_SNTRUP_KEM;
        gp.variant=HHSM_SNTRUP_761;
        gp.flags=HHSM_PARAM_FLAG_DETERMINISTIC;
        gp.seed=seed;
        gp.seed_length=sizeof(seed);
        hhsm_object_t *priv=NULL,*pub=NULL;
        CHECK(generate_key(env,HHSM_OBJECT_CLASS_PRIVATE_KEY,HHSM_MECH_SNTRUP_KEM,HHSM_OBJECT_USAGE_DECRYPT,
                allowed,1U,"SntrupDet",&gp,&priv));
        CHECK(export_public_import(env,priv,HHSM_MECH_SNTRUP_KEM,HHSM_OBJECT_USAGE_ENCRYPT,
                allowed,1U,"SntrupDetPub",&gp,&pub));
        std::vector<uint8_t> ct(HSNTRUP_761_CIPHERTEXT_BYTES);
        size_t ct_len=0U,ss_len=0U;
        uint8_t ss[32],dec[32];
        size_t dec_len=0U;
        CHECK(kem_encaps(pub,HHSM_MECH_SNTRUP_KEM,HHSM_SNTRUP_761,coins,sizeof(coins),
                ct.data(),ct.size(),&ct_len,ss,sizeof(ss),&ss_len)==HHSM_OK);
        CHECK(ct_len==dct.size() && memcmp(ct.data(),dct.data(),ct_len)==0);
        CHECK(ss_len==32U && memcmp(ss,dss,32U)==0);
        CHECK(kem_decaps(priv,HHSM_MECH_SNTRUP_KEM,HHSM_SNTRUP_761,ct.data(),ct_len,
                dec,sizeof(dec),&dec_len)==HHSM_OK);
        CHECK(dec_len==32U && memcmp(dec,dss,32U)==0);
        CHECK(close_object(pub));
        CHECK(close_object(priv));
    }
    /* X25519MLKEM768 确定性密钥生成/封装一致性 */
    {
        const hhsm_mechanism_t allowed[1]={HHSM_MECH_HYBRID_KEM};
        const size_t kp_coins_len=HMLXKEM_X25519_MLKEM768_MLKEM_KEYPAIR_COINS_BYTES+HMLXKEM_X25519_MLKEM768_EC_PRIVATE_KEY_BYTES;
        const size_t enc_coins_len=HMLXKEM_X25519_MLKEM768_MLKEM_ENCAPS_COINS_BYTES+HMLXKEM_X25519_MLKEM768_EC_PRIVATE_KEY_BYTES;
        std::vector<uint8_t> seed(kp_coins_len),coins(enc_coins_len);
        for(size_t i=0;i<seed.size();i++) seed[i]=(uint8_t)(i*11U+3U);
        for(size_t i=0;i<coins.size();i++) coins[i]=(uint8_t)(i*13U+7U);
        std::vector<uint8_t> dpk(HMLXKEM_X25519_MLKEM768_PUBLIC_KEY_BYTES);
        std::vector<uint8_t> dsk(HMLXKEM_X25519_MLKEM768_SECRET_KEY_BYTES);
        CHECK(hmlxkem_keypair_derand(HMLXKEM_X25519_MLKEM768,dpk.data(),dsk.data(),
                seed.data(),seed.data()+HMLXKEM_X25519_MLKEM768_MLKEM_KEYPAIR_COINS_BYTES));
        std::vector<uint8_t> dct(HMLXKEM_X25519_MLKEM768_CIPHERTEXT_BYTES);
        uint8_t dss[64];
        CHECK(hmlxkem_encaps_derand(HMLXKEM_X25519_MLKEM768,dct.data(),dss,dpk.data(),
                coins.data(),coins.data()+HMLXKEM_X25519_MLKEM768_MLKEM_ENCAPS_COINS_BYTES));
        hhsm_mechanism_params_t gp;
        hhsm_mechanism_params_init(&gp);
        gp.mechanism=HHSM_MECH_HYBRID_KEM;
        gp.variant=HHSM_HYBRID_X25519_MLKEM768;
        gp.flags=HHSM_PARAM_FLAG_DETERMINISTIC;
        gp.seed=seed.data();
        gp.seed_length=(uint32_t)seed.size();
        hhsm_object_t *priv=NULL,*pub=NULL;
        CHECK(generate_key(env,HHSM_OBJECT_CLASS_PRIVATE_KEY,HHSM_MECH_HYBRID_KEM,HHSM_OBJECT_USAGE_DECRYPT,
                allowed,1U,"HybridDet",&gp,&priv));
        CHECK(export_public_import(env,priv,HHSM_MECH_HYBRID_KEM,HHSM_OBJECT_USAGE_ENCRYPT,
                allowed,1U,"HybridDetPub",&gp,&pub));
        std::vector<uint8_t> ct(HMLXKEM_X25519_MLKEM768_CIPHERTEXT_BYTES);
        size_t ct_len=0U,ss_len=0U;
        uint8_t ss[64],dec[64];
        size_t dec_len=0U;
        CHECK(kem_encaps(pub,HHSM_MECH_HYBRID_KEM,HHSM_HYBRID_X25519_MLKEM768,coins.data(),coins.size(),
                ct.data(),ct.size(),&ct_len,ss,sizeof(ss),&ss_len)==HHSM_OK);
        CHECK(ct_len==dct.size() && memcmp(ct.data(),dct.data(),ct_len)==0);
        CHECK(ss_len==64U && memcmp(ss,dss,64U)==0);
        CHECK(kem_decaps(priv,HHSM_MECH_HYBRID_KEM,HHSM_HYBRID_X25519_MLKEM768,ct.data(),ct_len,
                dec,sizeof(dec),&dec_len)==HHSM_OK);
        CHECK(dec_len==64U && memcmp(dec,dss,64U)==0);
        CHECK(close_object(pub));
        CHECK(close_object(priv));
    }
    return true;
}

static bool test_pq_kems(Env *env)
{
    static const KemCase cases[]={
        {HHSM_MECH_ML_KEM,HHSM_MLKEM_512,800,1632,768,32},
        {HHSM_MECH_ML_KEM,HHSM_MLKEM_768,1184,2400,1088,32},
        {HHSM_MECH_ML_KEM,HHSM_MLKEM_1024,1568,3168,1568,32},
        {HHSM_MECH_FRODO_KEM,HHSM_FRODOKEM_640_AES,9616,19888,9752,16},
        {HHSM_MECH_FRODO_KEM,HHSM_FRODOKEM_640_SHAKE,9616,19888,9752,16},
        {HHSM_MECH_FRODO_KEM,HHSM_FRODOKEM_976_AES,15632,31296,15792,24},
        {HHSM_MECH_FRODO_KEM,HHSM_FRODOKEM_976_SHAKE,15632,31296,15792,24},
        {HHSM_MECH_FRODO_KEM,HHSM_FRODOKEM_1344_AES,21520,43088,21696,32},
        {HHSM_MECH_FRODO_KEM,HHSM_FRODOKEM_1344_SHAKE,21520,43088,21696,32},
        {HHSM_MECH_SNTRUP_KEM,HHSM_SNTRUP_761,1158,1763,1039,32},
        {HHSM_MECH_SNTRUP_KEM,HHSM_SNTRUP_857,1322,1999,1184,32},
        {HHSM_MECH_HYBRID_KEM,HHSM_HYBRID_SECP256R1_MLKEM512,65+800,32+1632,65+768,64},
        {HHSM_MECH_HYBRID_KEM,HHSM_HYBRID_SECP256R1_MLKEM768,65+1184,32+2400,65+1088,64},
        {HHSM_MECH_HYBRID_KEM,HHSM_HYBRID_SECP384R1_MLKEM1024,97+1568,48+3168,97+1568,80},
        {HHSM_MECH_HYBRID_KEM,HHSM_HYBRID_MLKEM1024_X448,1568+56,3168+56,1568+56,88},
        {HHSM_MECH_HYBRID_KEM,HHSM_HYBRID_CURVESM2_MLKEM768,65+1184,32+2400,65+1088,64},
        {HHSM_MECH_HYBRID_KEM,HHSM_HYBRID_X25519_MLKEM768,1184+32,2400+32,1088+32,64},
        {HHSM_MECH_HYBRID_KEM,HHSM_HYBRID_MLKEM512_X25519,800+32,1632+32,768+32,64}
    };
    for(size_t i=0;i<sizeof(cases)/sizeof(cases[0]);i++)
    {
        const KemCase *c=&cases[i];
        const hhsm_mechanism_t allowed[1]={c->mechanism};
        hhsm_mechanism_params_t gp;
        hhsm_mechanism_params_init(&gp);
        gp.mechanism=c->mechanism;
        gp.variant=c->variant;
        hhsm_object_t *priv=NULL,*pub=NULL;
        CHECK(generate_key(env,HHSM_OBJECT_CLASS_PRIVATE_KEY,c->mechanism,HHSM_OBJECT_USAGE_DECRYPT,
                allowed,1U,"KemPriv",&gp,&priv));
        hhsm_object_attributes_t attrs;
        CHECK(hhsm_object_get_attributes(priv,&attrs)==HHSM_OK);
        CHECK(attrs.material_length>0U);
        CHECK((attrs.flags&HHSM_OBJECT_FLAG_SENSITIVE)!=0U);
        CHECK((attrs.flags&HHSM_OBJECT_FLAG_NEVER_EXTRACTABLE)!=0U);
        CHECK(export_public_import(env,priv,c->mechanism,HHSM_OBJECT_USAGE_ENCRYPT,
                allowed,1U,"KemPub",&gp,&pub));
        std::vector<uint8_t> ct(c->ciphertext_bytes+16U);
        size_t ct_len=0U;
        std::vector<uint8_t> enc_ss(c->shared_secret_bytes+16U);
        std::vector<uint8_t> dec_ss(c->shared_secret_bytes+16U);
        size_t enc_len=0U,dec_len=0U;
        CHECK(kem_encaps(pub,c->mechanism,c->variant,NULL,0U,ct.data(),ct.size(),&ct_len,
                enc_ss.data(),enc_ss.size(),&enc_len)==HHSM_OK);
        CHECK(ct_len==c->ciphertext_bytes && enc_len==c->shared_secret_bytes);
        CHECK(kem_decaps(priv,c->mechanism,c->variant,ct.data(),ct_len,
                dec_ss.data(),dec_ss.size(),&dec_len)==HHSM_OK);
        CHECK(dec_len==enc_len && memcmp(enc_ss.data(),dec_ss.data(),enc_len)==0);
        /* 错误variant参数拒绝 */
        memset(dec_ss.data(),0xAA,dec_ss.size());
        uint32_t wrong_variant=(c->variant==1U)?2U:1U;
        CHECK(kem_decaps(priv,c->mechanism,wrong_variant,ct.data(),ct_len,
                dec_ss.data(),dec_ss.size(),&dec_len)==HHSM_ERR_INVALID_ARGUMENT);
        CHECK(dec_len==0U && is_all_zero(dec_ss.data(),dec_ss.size()));
        /* 输出缓冲不足失败清零 */
        std::vector<uint8_t> short_buffer(c->ciphertext_bytes>0U?c->ciphertext_bytes-1U:0U,0xAA);
        CHECK(kem_encaps(pub,c->mechanism,c->variant,NULL,0U,short_buffer.data(),short_buffer.size(),&ct_len,
                enc_ss.data(),enc_ss.size(),&enc_len)==HHSM_ERR_BUFFER_TOO_SMALL);
        CHECK(ct_len==0U && is_all_zero(short_buffer.data(),short_buffer.size()));
        /* 公钥加密操作策略：私钥不可直接封装 */
        CHECK(kem_encaps(priv,c->mechanism,c->variant,NULL,0U,ct.data(),ct.size(),&ct_len,
                enc_ss.data(),enc_ss.size(),&enc_len)!=HHSM_OK);
        CHECK(close_object(pub));
        CHECK(close_object(priv));
    }
    return true;
}

static bool test_qt_sign_generic(Env *env,hhsm_mechanism_t mechanism,uint32_t variant,bool with_context)
{
    const hhsm_mechanism_t allowed[1]={mechanism};
    hhsm_mechanism_params_t gp;
    hhsm_mechanism_params_init(&gp);
    gp.mechanism=mechanism;
    gp.variant=variant;
    hhsm_object_t *priv=NULL,*pub=NULL;
    CHECK(generate_key(env,HHSM_OBJECT_CLASS_PRIVATE_KEY,mechanism,HHSM_OBJECT_USAGE_SIGN,
            allowed,1U,"PqSigPriv",&gp,&priv));
    CHECK(export_public_import(env,priv,mechanism,HHSM_OBJECT_USAGE_VERIFY,
            allowed,1U,"PqSigPub",&gp,&pub));
    const uint8_t message[]="HSM post-quantum signature test message";
    const uint8_t context[]={'c','t','x'};
    hhsm_mechanism_params_t sp;
    hhsm_mechanism_params_init(&sp);
    sp.mechanism=mechanism;
    sp.variant=variant;
    if(with_context)
    {
        sp.context=context;
        sp.context_length=sizeof(context);
    }
    std::vector<uint8_t> sig(60000);
    size_t sig_len=0U;
    CHECK(sign_data(priv,&sp,message,sizeof(message)-1U,sig.data(),sig.size(),&sig_len)==HHSM_OK);
    CHECK(sig_len>0U);
    CHECK(verify_data(pub,&sp,message,sizeof(message)-1U,sig.data(),sig_len)==HHSM_OK);
    /* 篡改签名/消息/上下文拒绝 */
    sig[sig_len/2U]^=0x01U;
    CHECK(verify_data(pub,&sp,message,sizeof(message)-1U,sig.data(),sig_len)==HHSM_ERR_AUTHENTICATION);
    sig[sig_len/2U]^=0x01U;
    uint8_t wrong_message[sizeof(message)];
    memcpy(wrong_message,message,sizeof(message));
    wrong_message[0]^=0x01U;
    CHECK(verify_data(pub,&sp,wrong_message,sizeof(message)-1U,sig.data(),sig_len)==HHSM_ERR_AUTHENTICATION);
    if(with_context)
    {
        hhsm_mechanism_params_t other=sp;
        const uint8_t other_ctx[]={'x'};
        other.context=other_ctx;
        other.context_length=sizeof(other_ctx);
        CHECK(verify_data(pub,&other,message,sizeof(message)-1U,sig.data(),sig_len)==HHSM_ERR_AUTHENTICATION);
    }
    /* 输出缓冲不足或策略拒绝 */
    uint8_t short_buffer[8];
    size_t small_len=0U;
    memset(short_buffer,0xAA,sizeof(short_buffer));
    CHECK(sign_data(priv,&sp,message,sizeof(message)-1U,short_buffer,sizeof(short_buffer),&small_len)==HHSM_ERR_BUFFER_TOO_SMALL);
    CHECK(small_len==0U && is_all_zero(short_buffer,sizeof(short_buffer)));
    CHECK(sign_data(pub,&sp,message,sizeof(message)-1U,sig.data(),sig.size(),&sig_len)==HHSM_ERR_POLICY);
    sp.variant=(variant==1U)?2U:1U;
    CHECK(sign_data(priv,&sp,message,sizeof(message)-1U,sig.data(),sig.size(),&sig_len)==HHSM_ERR_INVALID_ARGUMENT);
    CHECK(close_object(pub));
    CHECK(close_object(priv));
    return true;
}

static bool test_pq_signatures(Env *env)
{
    const uint32_t mldsa_variants[]={HHSM_MLDSA_44,HHSM_MLDSA_65,HHSM_MLDSA_87};
    for(size_t i=0;i<3U;i++)
    {
        CHECK(test_qt_sign_generic(env,HHSM_MECH_ML_DSA,mldsa_variants[i],i==1U));
    }
    for(uint32_t v=HHSM_SLHDSA_SHA2_128S;v<=HHSM_SLHDSA_SHAKE_256F;v++)
    {
        CHECK(test_qt_sign_generic(env,HHSM_MECH_SLH_DSA,v,(v==HHSM_SLHDSA_SHAKE_128F)));
    }
    CHECK(test_qt_sign_generic(env,HHSM_MECH_FALCON,HHSM_FALCON_512,false));
    CHECK(test_qt_sign_generic(env,HHSM_MECH_FALCON,HHSM_FALCON_1024,false));
    return true;
}

static bool test_mldsa_modes_and_deterministic(Env *env)
{
    const hhsm_mechanism_t allowed[1]={HHSM_MECH_ML_DSA};
    uint8_t seed[32];
    for(size_t i=0;i<sizeof(seed);i++) seed[i]=(uint8_t)i;
    uint8_t raw_pk[HMLDSA44_PUBLIC_KEY_BYTES];
    uint8_t raw_sk[HMLDSA44_SECRET_KEY_BYTES];
    CHECK(hmldsa44_keypair_derand(raw_pk,raw_sk,seed));
    /* 原始私钥导入时由HSM构造blob并导出公钥 */
    hhsm_mechanism_params_t gp;
    hhsm_mechanism_params_init(&gp);
    gp.mechanism=HHSM_MECH_ML_DSA;
    gp.variant=HHSM_MLDSA_44;
    hhsm_object_t *priv=NULL,*pub=NULL;
    CHECK(import_key(env,HHSM_OBJECT_CLASS_PRIVATE_KEY,HHSM_MECH_ML_DSA,HHSM_OBJECT_USAGE_SIGN,
            allowed,1U,"MlDsaRawPriv",raw_sk,sizeof(raw_sk),&gp,&priv));
    CHECK(export_public_import(env,priv,HHSM_MECH_ML_DSA,HHSM_OBJECT_USAGE_VERIFY,
            allowed,1U,"MlDsaRawPub",&gp,&pub));
    const uint8_t message[]="ML-DSA deterministic/context/prehash/mu test";
    const uint8_t context[]={1,2,3,4};
    uint8_t randomizer[32];
    for(size_t i=0;i<sizeof(randomizer);i++) randomizer[i]=(uint8_t)(0xA0+i);

    /* 确定性签名与hcrypto一致 */
    hhsm_mechanism_params_t sp;
    hhsm_mechanism_params_init(&sp);
    sp.mechanism=HHSM_MECH_ML_DSA;
    sp.variant=HHSM_MLDSA_44;
    sp.context=context;
    sp.context_length=sizeof(context);
    sp.flags=HHSM_PARAM_FLAG_DETERMINISTIC;
    sp.randomizer=randomizer;
    sp.randomizer_length=sizeof(randomizer);
    uint8_t hsm_sig[HMLDSA44_SIGNATURE_BYTES];
    size_t hsm_sig_len=0U;
    CHECK(sign_data(priv,&sp,message,sizeof(message)-1U,hsm_sig,sizeof(hsm_sig),&hsm_sig_len)==HHSM_OK);
    uint8_t direct_sig[HMLDSA44_SIGNATURE_BYTES];
    CHECK(hmldsa44_sign_ctx_derand(direct_sig,message,sizeof(message)-1U,context,sizeof(context),raw_sk,randomizer));
    CHECK(hsm_sig_len==sizeof(hsm_sig) && memcmp(hsm_sig,direct_sig,sizeof(hsm_sig))==0);
    CHECK(verify_data(pub,&sp,message,sizeof(message)-1U,hsm_sig,hsm_sig_len)==HHSM_OK);
    /* 确定性标志需要randomizer */
    sp.randomizer=NULL;
    sp.randomizer_length=0U;
    CHECK(sign_data(priv,&sp,message,sizeof(message)-1U,hsm_sig,sizeof(hsm_sig),&hsm_sig_len)==HHSM_ERR_INVALID_ARGUMENT);
    CHECK(is_all_zero(hsm_sig,sizeof(hsm_sig)));

    /* prehash SHA256 */
    hhsm_mechanism_params_init(&sp);
    sp.mechanism=HHSM_MECH_ML_DSA;
    sp.variant=HHSM_MLDSA_44;
    sp.mode=HHSM_SIGNATURE_MODE_PREHASH;
    sp.hash=HHSM_HASH_SHA256;
    sp.flags=HHSM_PARAM_FLAG_DETERMINISTIC;
    sp.randomizer=randomizer;
    sp.randomizer_length=sizeof(randomizer);
    CHECK(sign_data(priv,&sp,message,sizeof(message)-1U,hsm_sig,sizeof(hsm_sig),&hsm_sig_len)==HHSM_OK);
    CHECK(hmldsa44_prehash_sign_derand(direct_sig,message,sizeof(message)-1U,HMLDSA_HASH_SHA256,NULL,0,raw_sk,randomizer));
    CHECK(hsm_sig_len==sizeof(hsm_sig) && memcmp(hsm_sig,direct_sig,sizeof(hsm_sig))==0);
    CHECK(verify_data(pub,&sp,message,sizeof(message)-1U,hsm_sig,hsm_sig_len)==HHSM_OK);
    /* 非法prehash摘要拒绝 */
    sp.hash=HHSM_HASH_MD5;
    CHECK(sign_data(priv,&sp,message,sizeof(message)-1U,hsm_sig,sizeof(hsm_sig),&hsm_sig_len)==HHSM_ERR_POLICY);
    sp.hash=HHSM_HASH_NONE;
    CHECK(sign_data(priv,&sp,message,sizeof(message)-1U,hsm_sig,sizeof(hsm_sig),&hsm_sig_len)==HHSM_ERR_INVALID_ARGUMENT);

    /* external-mu */
    uint8_t mu[HMLDSA_MU_BYTES];
    CHECK(hmldsa44_mu(raw_pk,message,sizeof(message)-1U,context,sizeof(context),mu));
    hhsm_mechanism_params_init(&sp);
    sp.mechanism=HHSM_MECH_ML_DSA;
    sp.variant=HHSM_MLDSA_44;
    sp.mode=HHSM_SIGNATURE_MODE_EXTERNAL_MU;
    sp.mu=mu;
    sp.mu_length=sizeof(mu);
    sp.flags=HHSM_PARAM_FLAG_DETERMINISTIC;
    sp.randomizer=randomizer;
    sp.randomizer_length=sizeof(randomizer);
    CHECK(sign_data(priv,&sp,NULL,0U,hsm_sig,sizeof(hsm_sig),&hsm_sig_len)==HHSM_OK);
    CHECK(hmldsa44_sign_mu_derand(direct_sig,mu,raw_sk,randomizer));
    CHECK(hsm_sig_len==sizeof(hsm_sig) && memcmp(hsm_sig,direct_sig,sizeof(hsm_sig))==0);
    CHECK(verify_data(pub,&sp,NULL,0U,hsm_sig,hsm_sig_len)==HHSM_OK);
    /* 缺少mu使用长度为64的输入作为mu（兼容一次性接口） */
    hhsm_mechanism_params_t mu_input=sp;
    mu_input.mu=NULL;
    mu_input.mu_length=0U;
    CHECK(verify_data(pub,&mu_input,mu,sizeof(mu),hsm_sig,hsm_sig_len)==HHSM_OK);
    /* 错误mu长度拒绝 */
    sp.mu_length=32U;
    CHECK(sign_data(priv,&sp,NULL,0U,hsm_sig,sizeof(hsm_sig),&hsm_sig_len)==HHSM_ERR_INVALID_ARGUMENT);

    CHECK(close_object(pub));
    CHECK(close_object(priv));
    /* 原始公钥导入与验签 */
    hhsm_object_t *raw_pub_obj=NULL;
    hhsm_mechanism_params_init(&gp);
    gp.mechanism=HHSM_MECH_ML_DSA;
    gp.variant=HHSM_MLDSA_44;
    CHECK(import_key(env,HHSM_OBJECT_CLASS_PUBLIC_KEY,HHSM_MECH_ML_DSA,HHSM_OBJECT_USAGE_VERIFY,
            allowed,1U,"MlDsaRawPubDirect",raw_pk,sizeof(raw_pk),&gp,&raw_pub_obj));
    hhsm_mechanism_params_init(&sp);
    sp.mechanism=HHSM_MECH_ML_DSA;
    sp.variant=HHSM_MLDSA_44;
    sp.mode=HHSM_SIGNATURE_MODE_EXTERNAL_MU;
    sp.mu=mu;
    sp.mu_length=sizeof(mu);
    CHECK(verify_data(raw_pub_obj,&sp,NULL,0U,direct_sig,sizeof(direct_sig))==HHSM_OK);
    CHECK(close_object(raw_pub_obj));
    return true;
}

static bool test_falcon_deterministic_and_raw_import(Env *env)
{
    const hhsm_mechanism_t allowed[1]={HHSM_MECH_FALCON};
    const hfalcon_algorithm_t algs[]={HFALCON_512,HFALCON_1024};
    const uint32_t variants[]={HHSM_FALCON_512,HHSM_FALCON_1024};
    const size_t pk_sizes[]={HFALCON_512_PUBLIC_KEY_BYTES,HFALCON_1024_PUBLIC_KEY_BYTES};
    const size_t sk_sizes[]={HFALCON_512_SECRET_KEY_BYTES,HFALCON_1024_SECRET_KEY_BYTES};
    uint8_t kp_coins[48],sign_coins[88];
    for(size_t i=0;i<sizeof(kp_coins);i++) kp_coins[i]=(uint8_t)(i+1U);
    for(size_t i=0;i<sizeof(sign_coins);i++) sign_coins[i]=(uint8_t)(i*3U+7U);
    const uint8_t message[]="Falcon deterministic and raw import test";
    for(size_t i=0;i<2U;i++)
    {
        std::vector<uint8_t> raw_pk(pk_sizes[i]),raw_sk(sk_sizes[i]);
        CHECK(hfalcon_keypair_derand(algs[i],raw_pk.data(),raw_sk.data(),kp_coins));
        hhsm_mechanism_params_t gp;
        hhsm_mechanism_params_init(&gp);
        gp.mechanism=HHSM_MECH_FALCON;
        gp.variant=variants[i];
        gp.flags=HHSM_PARAM_FLAG_DETERMINISTIC;
        gp.seed=kp_coins;
        gp.seed_length=sizeof(kp_coins);
        hhsm_object_t *priv=NULL;
        CHECK(generate_key(env,HHSM_OBJECT_CLASS_PRIVATE_KEY,HHSM_MECH_FALCON,HHSM_OBJECT_USAGE_SIGN,
                allowed,1U,"FalconPriv",&gp,&priv));
        hhsm_object_t *pub=NULL;
        CHECK(export_public_import(env,priv,HHSM_MECH_FALCON,HHSM_OBJECT_USAGE_VERIFY,
                allowed,1U,"FalconPub",&gp,&pub));
        hhsm_mechanism_params_t sp;
        hhsm_mechanism_params_init(&sp);
        sp.mechanism=HHSM_MECH_FALCON;
        sp.variant=variants[i];
        sp.flags=HHSM_PARAM_FLAG_DETERMINISTIC;
        sp.randomizer=sign_coins;
        sp.randomizer_length=sizeof(sign_coins);
        std::vector<uint8_t> sig(2048),direct_sig(2048);
        size_t sig_len=0U,direct_len=0U;
        CHECK(sign_data(priv,&sp,message,sizeof(message)-1U,sig.data(),sig.size(),&sig_len)==HHSM_OK);
        CHECK(hfalcon_sign_derand(algs[i],direct_sig.data(),&direct_len,message,sizeof(message)-1U,raw_sk.data(),sign_coins));
        CHECK(sig_len==direct_len && sig_len>0U && memcmp(sig.data(),direct_sig.data(),sig_len)==0);
        CHECK(verify_data(pub,&sp,message,sizeof(message)-1U,sig.data(),sig_len)==HHSM_OK);
        /* 随机签名可验证且内容不同 */
        sp.flags=0; sp.randomizer=NULL; sp.randomizer_length=0U;
        memset(sig.data(),0,sig.size());
        CHECK(sign_data(priv,&sp,message,sizeof(message)-1U,sig.data(),sig.size(),&sig_len)==HHSM_OK);
        CHECK(verify_data(pub,&sp,message,sizeof(message)-1U,sig.data(),sig_len)==HHSM_OK);
        /* 原始私钥导入并直接验证其签名 */
        hhsm_object_t *raw_priv=NULL;
        CHECK(import_key(env,HHSM_OBJECT_CLASS_PRIVATE_KEY,HHSM_MECH_FALCON,HHSM_OBJECT_USAGE_SIGN,
                allowed,1U,"FalconRawPriv",raw_sk.data(),raw_sk.size(),&gp,&raw_priv));
        size_t raw_len=0U;
        CHECK(sign_data(raw_priv,&sp,message,sizeof(message)-1U,sig.data(),sig.size(),&raw_len)==HHSM_OK);
        CHECK(hfalcon_verify(algs[i],sig.data(),raw_len,message,sizeof(message)-1U,raw_pk.data()));
        /* Falcon不支持context/mode */
        hhsm_mechanism_params_t bad=sp;
        const uint8_t ctx[1]={1};
        bad.context=ctx; bad.context_length=1U;
        CHECK(sign_data(priv,&bad,message,sizeof(message)-1U,sig.data(),sig.size(),&sig_len)==HHSM_ERR_INVALID_ARGUMENT);
        /* 公钥导入校验所有系数小于q并拒绝非法编码。 */
        hhsm_object_t *bad_pub=NULL;
        std::vector<uint8_t> bad_pk=raw_pk;
        bad_pk[0]=(uint8_t)((variants[i]==HHSM_FALCON_1024)?0x0AU:0x09U);
        bad_pk[1]=0xC0U; bad_pk[2]=0x04U; /* 系数12289 */
        CHECK(!import_key(env,HHSM_OBJECT_CLASS_PUBLIC_KEY,HHSM_MECH_FALCON,HHSM_OBJECT_USAGE_VERIFY,
                allowed,1U,"FalconBadCoeff1",bad_pk.data(),bad_pk.size(),&gp,&bad_pub));
        CHECK(bad_pub==NULL);
        bad_pk=raw_pk;
        bad_pk[0]=(uint8_t)((variants[i]==HHSM_FALCON_1024)?0x0AU:0x09U);
        bad_pk[1]=0xFFU; bad_pk[2]=0xFCU; /* 系数16383 */
        CHECK(!import_key(env,HHSM_OBJECT_CLASS_PUBLIC_KEY,HHSM_MECH_FALCON,HHSM_OBJECT_USAGE_VERIFY,
                allowed,1U,"FalconBadCoeff2",bad_pk.data(),bad_pk.size(),&gp,&bad_pub));
        CHECK(bad_pub==NULL);
        bad_pk=raw_pk;
        bad_pk[0]=(uint8_t)((variants[i]==HHSM_FALCON_1024)?0x0BU:0x0AU);
        CHECK(!import_key(env,HHSM_OBJECT_CLASS_PUBLIC_KEY,HHSM_MECH_FALCON,HHSM_OBJECT_USAGE_VERIFY,
                allowed,1U,"FalconBadHeader",bad_pk.data(),bad_pk.size(),&gp,&bad_pub));
        CHECK(bad_pub==NULL);
        CHECK(close_object(raw_priv));
        CHECK(close_object(pub));
        CHECK(close_object(priv));
    }
    return true;
}

static bool test_slh_and_pq_raw_import(Env *env)
{
    /* SLH-DSA SHA2-128s 原始私钥导入与直接验签 */
    const hhsm_mechanism_t slh_allowed[1]={HHSM_MECH_SLH_DSA};
    uint8_t seed[HSLHDSA_SHA2_128S_SEED_BYTES];
    for(size_t i=0;i<sizeof(seed);i++) seed[i]=(uint8_t)(i*5U+1U);
    uint8_t raw_pk[HSLHDSA_SHA2_128S_PUBLIC_KEY_BYTES];
    uint8_t raw_sk[HSLHDSA_SHA2_128S_SECRET_KEY_BYTES];
    CHECK(hslhdsa_sha2_128s_keypair_derand(raw_pk,raw_sk,seed));
    hhsm_mechanism_params_t gp;
    hhsm_mechanism_params_init(&gp);
    gp.mechanism=HHSM_MECH_SLH_DSA;
    gp.variant=HHSM_SLHDSA_SHA2_128S;
    hhsm_object_t *priv=NULL,*pub=NULL;
    CHECK(import_key(env,HHSM_OBJECT_CLASS_PRIVATE_KEY,HHSM_MECH_SLH_DSA,HHSM_OBJECT_USAGE_SIGN,
            slh_allowed,1U,"SlhRawPriv",raw_sk,sizeof(raw_sk),&gp,&priv));
    CHECK(export_public_import(env,priv,HHSM_MECH_SLH_DSA,HHSM_OBJECT_USAGE_VERIFY,
            slh_allowed,1U,"SlhRawPub",&gp,&pub));
    const uint8_t message[]="SLH-DSA raw import test";
    const uint8_t context[]={9,8,7};
    hhsm_mechanism_params_t sp;
    hhsm_mechanism_params_init(&sp);
    sp.mechanism=HHSM_MECH_SLH_DSA;
    sp.variant=HHSM_SLHDSA_SHA2_128S;
    sp.context=context;
    sp.context_length=sizeof(context);
    std::vector<uint8_t> sig(HSLHDSA_SHA2_128S_SIGNATURE_BYTES);
    size_t sig_len=0U;
    CHECK(sign_data(priv,&sp,message,sizeof(message)-1U,sig.data(),sig.size(),&sig_len)==HHSM_OK);
    CHECK(sig_len==sig.size());
    CHECK(hslhdsa_sha2_128s_verify_ctx(sig.data(),message,sizeof(message)-1U,context,sizeof(context),raw_pk));
    CHECK(verify_data(pub,&sp,message,sizeof(message)-1U,sig.data(),sig_len)==HHSM_OK);
    /* prehash模式对SLH-DSA拒绝 */
    hhsm_mechanism_params_t bad=sp;
    bad.mode=HHSM_SIGNATURE_MODE_PREHASH;
    bad.hash=HHSM_HASH_SHA256;
    CHECK(sign_data(priv,&bad,message,sizeof(message)-1U,sig.data(),sig.size(),&sig_len)==HHSM_ERR_INVALID_ARGUMENT);
    CHECK(close_object(pub));
    CHECK(close_object(priv));

    /* 混合KEM原始私钥导入与公钥导出 */
    const hhsm_mechanism_t hybrid_allowed[1]={HHSM_MECH_HYBRID_KEM};
    std::vector<uint8_t> raw_hpk(HMLXKEM_X25519_MLKEM768_PUBLIC_KEY_BYTES);
    std::vector<uint8_t> raw_hsk(HMLXKEM_X25519_MLKEM768_SECRET_KEY_BYTES);
    CHECK(hmlxkem_keypair(HMLXKEM_X25519_MLKEM768,raw_hpk.data(),raw_hsk.data()));
    hhsm_mechanism_params_init(&gp);
    gp.mechanism=HHSM_MECH_HYBRID_KEM;
    gp.variant=HHSM_HYBRID_X25519_MLKEM768;
    hhsm_object_t *hpriv=NULL,*hpub=NULL;
    CHECK(import_key(env,HHSM_OBJECT_CLASS_PRIVATE_KEY,HHSM_MECH_HYBRID_KEM,HHSM_OBJECT_USAGE_DECRYPT,
            hybrid_allowed,1U,"HybridRawPriv",raw_hsk.data(),raw_hsk.size(),&gp,&hpriv));
    CHECK(export_public_import(env,hpriv,HHSM_MECH_HYBRID_KEM,HHSM_OBJECT_USAGE_ENCRYPT,
            hybrid_allowed,1U,"HybridRawPub",&gp,&hpub));
    std::vector<uint8_t> ct(HMLXKEM_X25519_MLKEM768_CIPHERTEXT_BYTES);
    size_t ct_len=0U;
    uint8_t enc_ss[64],dec_ss[64];
    size_t enc_len=0U,dec_len=0U;
    CHECK(kem_encaps(hpub,HHSM_MECH_HYBRID_KEM,HHSM_HYBRID_X25519_MLKEM768,NULL,0U,
            ct.data(),ct.size(),&ct_len,enc_ss,sizeof(enc_ss),&enc_len)==HHSM_OK);
    CHECK(kem_decaps(hpriv,HHSM_MECH_HYBRID_KEM,HHSM_HYBRID_X25519_MLKEM768,
            ct.data(),ct_len,dec_ss,sizeof(dec_ss),&dec_len)==HHSM_OK);
    CHECK(dec_len==enc_len && memcmp(enc_ss,dec_ss,dec_len)==0);
    CHECK(close_object(hpub));
    CHECK(close_object(hpriv));
    return true;
}


static uint32_t load_be32(const uint8_t *in)
{
    return ((uint32_t)in[0]<<24)|((uint32_t)in[1]<<16)|((uint32_t)in[2]<<8)|in[3];
}

static void store_be32(uint8_t *out,uint32_t value)
{
    out[0]=(uint8_t)(value>>24);
    out[1]=(uint8_t)(value>>16);
    out[2]=(uint8_t)(value>>8);
    out[3]=(uint8_t)value;
}

static bool make_lms_params(hhsm_mechanism_params_t *p,uint32_t lms_type,uint32_t ots_type)
{
    hhsm_mechanism_params_init(p);
    p->mechanism=HHSM_MECH_LMS;
    p->lms_type=lms_type;
    p->ots_type=ots_type;
    return true;
}

static bool test_stateful_lms(Env *env)
{
    const hhsm_mechanism_t allowed[1]={HHSM_MECH_LMS};
    const uint32_t lms_type=HLMS_LMS_TYPE_SHA256_M32_H5;
    const uint32_t ots_type=HLMS_LMOTS_TYPE_SHA256_N32_W4;
    uint8_t seed[32],identifier[16],randomizer[32];
    for(size_t i=0;i<sizeof(seed);i++) seed[i]=(uint8_t)(i*7U+3U);
    for(size_t i=0;i<sizeof(identifier);i++) identifier[i]=(uint8_t)(0x80U+i);
    for(size_t i=0;i<sizeof(randomizer);i++) randomizer[i]=(uint8_t)(i*11U+5U);
    hlms_params_t lms_p;
    CHECK(hlms_params_init(&lms_p,lms_type,ots_type));
    size_t pk_len=hlms_public_key_size(&lms_p);
    size_t sk_len=hlms_private_key_size(&lms_p);
    size_t sig_len=hlms_signature_size(&lms_p);
    std::vector<uint8_t> raw_pk(pk_len),raw_sk(sk_len);
    CHECK(hlms_keypair_derand(&lms_p,raw_pk.data(),pk_len,raw_sk.data(),sk_len,seed,identifier));

    hhsm_mechanism_params_t gp;
    make_lms_params(&gp,lms_type,ots_type);
    gp.flags=HHSM_PARAM_FLAG_DETERMINISTIC;
    uint8_t key_seed[48];
    memcpy(key_seed,seed,sizeof(seed));
    memcpy(key_seed+sizeof(seed),identifier,sizeof(identifier));
    gp.seed=key_seed;
    gp.seed_length=sizeof(key_seed);
    hhsm_object_t *priv=NULL,*pub=NULL;
    CHECK(generate_key(env,HHSM_OBJECT_CLASS_PRIVATE_KEY,HHSM_MECH_LMS,HHSM_OBJECT_USAGE_SIGN,
            allowed,1U,"LmsPriv",&gp,&priv));
    CHECK(export_public_import(env,priv,HHSM_MECH_LMS,HHSM_OBJECT_USAGE_VERIFY,
            allowed,1U,"LmsPub",&gp,&pub));
    hhsm_stateful_signature_info_t info;
    CHECK(hhsm_object_stateful_signature_info(priv,&info)==HHSM_OK);
    CHECK(info.mechanism==HHSM_MECH_LMS && info.leaf_index==0U && info.max_leaves==32U);
    CHECK(info.state_generation==0U && !info.exhausted && !info.failed);

    const uint8_t msg1[]="LMS stateful signature message 1";
    const uint8_t msg2[]="LMS stateful signature message 2";
    hhsm_mechanism_params_t sp=gp;
    sp.flags=HHSM_PARAM_FLAG_DETERMINISTIC;
    sp.randomizer=randomizer;
    sp.randomizer_length=sizeof(randomizer);
    std::vector<uint8_t> sig(sig_len),sig2(sig_len),direct(sig_len);
    size_t out_len=0U,out_len2=0U;
    CHECK(stateful_sign(priv,&sp,msg1,sizeof(msg1)-1U,sig.data(),sig.size(),&out_len,true)==HHSM_OK);
    CHECK(out_len==sig_len);
    /* 与hcrypto确定性LMS签名逐字节一致（KAT/一致性） */
    std::vector<uint8_t> direct_sk=raw_sk;
    CHECK(hlms_sign_derand(&lms_p,direct.data(),sig_len,msg1,sizeof(msg1)-1U,
            direct_sk.data(),sk_len,randomizer));
    CHECK(memcmp(sig.data(),direct.data(),sig_len)==0);
    CHECK(verify_data(pub,&sp,msg1,sizeof(msg1)-1U,sig.data(),out_len)==HHSM_OK);
    /* 篡改拒绝 */
    sig[10]^=1U;
    CHECK(verify_data(pub,&sp,msg1,sizeof(msg1)-1U,sig.data(),out_len)==HHSM_ERR_AUTHENTICATION);
    sig[10]^=1U;
    CHECK(hhsm_object_stateful_signature_info(priv,&info)==HHSM_OK);
    CHECK(info.leaf_index==1U && info.state_generation==1U && !info.exhausted);
    /* 第二个签名通过普通use接口同样推进状态 */
    hhsm_mechanism_params_init(&sp);
    make_lms_params(&sp,lms_type,ots_type);
    CHECK(stateful_sign(priv,&sp,msg2,sizeof(msg2)-1U,sig2.data(),sig2.size(),&out_len2,false)==HHSM_OK);
    CHECK(out_len2==sig_len && memcmp(sig.data(),sig2.data(),sig_len)!=0U);
    CHECK(verify_data(pub,&sp,msg2,sizeof(msg2)-1U,sig2.data(),out_len2)==HHSM_OK);
    CHECK(hhsm_object_stateful_signature_info(priv,&info)==HHSM_OK);
    CHECK(info.leaf_index==2U && info.state_generation==2U);
    /* 输出缓冲不足不得推进状态 */
    uint8_t short_buffer[8];
    size_t small_len=0U;
    memset(short_buffer,0xAA,sizeof(short_buffer));
    CHECK(stateful_sign(priv,&sp,msg1,sizeof(msg1)-1U,short_buffer,sizeof(short_buffer),&small_len,true)==HHSM_ERR_BUFFER_TOO_SMALL);
    CHECK(small_len==0U && is_all_zero(short_buffer,sizeof(short_buffer)));
    CHECK(hhsm_object_stateful_signature_info(priv,&info)==HHSM_OK);
    CHECK(info.leaf_index==2U && info.state_generation==2U);
    /* 参数不一致拒绝 */
    hhsm_mechanism_params_t wrong=sp;
    wrong.ots_type=HLMS_LMOTS_TYPE_SHA256_N32_W8;
    CHECK(stateful_sign(priv,&wrong,msg1,sizeof(msg1)-1U,sig.data(),sig.size(),&out_len,true)==HHSM_ERR_INVALID_ARGUMENT);
    CHECK(out_len==0U);
    CHECK(hhsm_object_stateful_signature_info(priv,&info)==HHSM_OK && info.leaf_index==2U);
    /* 策略：公钥/非状态接口/复制轮换包装/直接CAS */
    CHECK(stateful_sign(pub,&sp,msg1,sizeof(msg1)-1U,sig.data(),sig.size(),&out_len,true)!=HHSM_OK);
    CHECK(hhsm_object_stateful_signature_info(pub,&info)!=HHSM_OK);
    hhsm_object_t *copy=NULL;
    CHECK(hhsm_object_copy(priv,NULL,&copy)==HHSM_ERR_POLICY && copy==NULL);
    hhsm_object_rotate_params_t rot;
    hhsm_object_rotate_params_init(&rot);
    rot.expected_generation=1U;
    rot.new_material=raw_sk.data();
    rot.new_material_length=raw_sk.size();
    hhsm_object_attributes_t attrs;
    CHECK(hhsm_object_rotate(priv,&rot,&attrs)==HHSM_ERR_POLICY);
    hhsm_atomic_state_t *astate=NULL;
    CHECK(hhsm_atomic_state_open(priv,&astate)==HHSM_ERR_POLICY);
    CHECK(astate==NULL);
    uint8_t state_buf[HHSM_SOFT_MAX_STATE_BYTES];
    memset(state_buf,0xAA,sizeof(state_buf));
    size_t state_read_len=sizeof(state_buf);
    uint64_t state_gen=0U;
    CHECK(hhsm_atomic_state_read(NULL,state_buf,&state_read_len,&state_gen)==HHSM_ERR_INVALID_ARGUMENT);
    CHECK(state_read_len==0U && state_gen==0U && is_all_zero(state_buf,sizeof(state_buf)));
    CHECK(hhsm_object_stateful_signature_info(priv,&info)==HHSM_OK);
    CHECK(info.leaf_index==2U && info.state_generation==2U);
    /* 未提供randomizer的LMS随机签名可验证 */
    CHECK(stateful_sign(priv,&sp,msg1,sizeof(msg1)-1U,sig.data(),sig.size(),&out_len,true)==HHSM_OK);
    CHECK(verify_data(pub,&sp,msg1,sizeof(msg1)-1U,sig.data(),out_len)==HHSM_OK);
    CHECK(hhsm_object_stateful_signature_info(priv,&info)==HHSM_OK && info.leaf_index==3U && info.state_generation==3U);
    /* 多段机制操作不得伪造无状态签名，但支持无状态验签 */
    hhsm_mechanism_params_t op_params=sp;
    op_params.kind=HHSM_OPERATION_KIND_SIGN;
    hhsm_mechanism_operation_t *op=NULL;
    CHECK(hhsm_mechanism_operation_open(env->session,priv,&op_params,&op)!=HHSM_OK && op==NULL);
    hhsm_mechanism_params_t vp=sp;
    vp.kind=HHSM_OPERATION_KIND_VERIFY;
    vp.tag=sig2.data();
    vp.tag_length=out_len2;
    CHECK(hhsm_mechanism_operation_open(env->session,pub,&vp,&op)==HHSM_OK && op!=NULL);
    size_t upd_len=0U,final_len=0U;
    CHECK(hhsm_mechanism_operation_update(op,msg2,sizeof(msg2)-1U,NULL,0U,&upd_len)==HHSM_OK);
    CHECK(hhsm_mechanism_operation_final(op,NULL,0U,&final_len)==HHSM_OK);
    CHECK(hhsm_mechanism_operation_abort(op)==HHSM_OK);
    CHECK(close_object(pub));
    CHECK(close_object(priv));

    /* 叶节点耗尽（原始私钥q=31导入） */
    std::vector<uint8_t> raw_sk_exhaust=raw_sk;
    store_be32(raw_sk_exhaust.data()+32U+16U,31U);
    hhsm_mechanism_params_t ip;
    make_lms_params(&ip,lms_type,ots_type);
    hhsm_object_t *ex_priv=NULL,*ex_pub=NULL;
    CHECK(import_key(env,HHSM_OBJECT_CLASS_PRIVATE_KEY,HHSM_MECH_LMS,HHSM_OBJECT_USAGE_SIGN,
            allowed,1U,"LmsExPriv",raw_sk_exhaust.data(),raw_sk_exhaust.size(),&ip,&ex_priv));
    CHECK(export_public_import(env,ex_priv,HHSM_MECH_LMS,HHSM_OBJECT_USAGE_VERIFY,
            allowed,1U,"LmsExPub",&ip,&ex_pub));
    CHECK(hhsm_object_stateful_signature_info(ex_priv,&info)==HHSM_OK);
    CHECK(info.leaf_index==31U && info.state_generation==0U && !info.exhausted);
    CHECK(stateful_sign(ex_priv,&ip,msg1,sizeof(msg1)-1U,sig.data(),sig.size(),&out_len,true)==HHSM_OK);
    CHECK(verify_data(ex_pub,&ip,msg1,sizeof(msg1)-1U,sig.data(),out_len)==HHSM_OK);
    CHECK(hhsm_object_stateful_signature_info(ex_priv,&info)==HHSM_OK);
    CHECK(info.leaf_index==32U && info.state_generation==1U && info.exhausted);
    memset(sig.data(),0xAA,sig.size());
    CHECK(stateful_sign(ex_priv,&ip,msg2,sizeof(msg2)-1U,sig.data(),sig.size(),&out_len,true)==HHSM_ERR_INVALID_STATE);
    CHECK(out_len==0U && is_all_zero(sig.data(),sig.size()));
    CHECK(hhsm_object_stateful_signature_info(ex_priv,&info)==HHSM_OK && info.state_generation==1U && info.exhausted);
    CHECK(close_object(ex_pub));
    CHECK(close_object(ex_priv));
    return true;
}

static bool test_stateful_hss(Env *env)
{
    const hhsm_mechanism_t allowed[1]={HHSM_MECH_HSS};
    const uint32_t lms_type=HLMS_LMS_TYPE_SHA256_M32_H5;
    const uint32_t ots_type=HLMS_LMOTS_TYPE_SHA256_N32_W8;
    hlms_params_t levels[2];
    CHECK(hlms_params_init(&levels[0],lms_type,ots_type));
    CHECK(hlms_params_init(&levels[1],lms_type,ots_type));
    hhss_params_t hss_p;
    CHECK(hhss_params_init(&hss_p,2U,levels));
    hhsm_mechanism_params_t gp;
    hhsm_mechanism_params_init(&gp);
    gp.mechanism=HHSM_MECH_HSS;
    gp.hss_levels=2U;
    for(size_t i=0;i<2U;i++)
    {
        gp.hss_lms_types[i]=lms_type;
        gp.hss_ots_types[i]=ots_type;
    }
    hhsm_object_t *priv=NULL,*pub=NULL;
    CHECK(generate_key(env,HHSM_OBJECT_CLASS_PRIVATE_KEY,HHSM_MECH_HSS,HHSM_OBJECT_USAGE_SIGN,
            allowed,1U,"HssPriv",&gp,&priv));
    CHECK(export_public_import(env,priv,HHSM_MECH_HSS,HHSM_OBJECT_USAGE_VERIFY,
            allowed,1U,"HssPub",&gp,&pub));
    hhsm_stateful_signature_info_t info;
    CHECK(hhsm_object_stateful_signature_info(priv,&info)==HHSM_OK);
    CHECK(info.mechanism==HHSM_MECH_HSS && info.leaf_index==0U && info.max_leaves==32U && info.state_generation==0U);
    hhsm_atomic_state_t *hss_astate=NULL;
    CHECK(hhsm_atomic_state_open(priv,&hss_astate)==HHSM_ERR_POLICY);
    CHECK(hss_astate==NULL);
    /* HSS不支持确定性种子密钥生成 */
    hhsm_mechanism_params_t det=gp;
    uint8_t dummy_seed[16]={0};
    det.flags=HHSM_PARAM_FLAG_DETERMINISTIC;
    det.seed=dummy_seed;
    det.seed_length=sizeof(dummy_seed);
    hhsm_object_t *bad_key=NULL;
    CHECK(!generate_key(env,HHSM_OBJECT_CLASS_PRIVATE_KEY,HHSM_MECH_HSS,HHSM_OBJECT_USAGE_SIGN,
            allowed,1U,"HssDet",&det,&bad_key));
    CHECK(bad_key==NULL);
    size_t sig_len=hhss_signature_size(&hss_p);
    std::vector<uint8_t> sig(sig_len),sig2(sig_len);
    size_t out_len=0U,out_len2=0U;
    const uint8_t msg1[]="HSS stateful message 1";
    const uint8_t msg2[]="HSS stateful message 2";
    hhsm_mechanism_params_t sp;
    hhsm_mechanism_params_init(&sp);
    sp.mechanism=HHSM_MECH_HSS;
    sp.hss_levels=2U;
    for(size_t i=0;i<2U;i++){sp.hss_lms_types[i]=lms_type;sp.hss_ots_types[i]=ots_type;}
    CHECK(stateful_sign(priv,&sp,msg1,sizeof(msg1)-1U,sig.data(),sig.size(),&out_len,true)==HHSM_OK);
    CHECK(out_len==sig_len && verify_data(pub,&sp,msg1,sizeof(msg1)-1U,sig.data(),out_len)==HHSM_OK);
    CHECK(stateful_sign(priv,&sp,msg2,sizeof(msg2)-1U,sig2.data(),sig2.size(),&out_len2,true)==HHSM_OK);
    CHECK(out_len2==sig_len && memcmp(sig.data(),sig2.data(),sig_len)!=0U);
    CHECK(verify_data(pub,&sp,msg2,sizeof(msg2)-1U,sig2.data(),out_len2)==HHSM_OK);
    CHECK(hhsm_object_stateful_signature_info(priv,&info)==HHSM_OK && info.leaf_index==2U && info.state_generation==2U);
    CHECK(close_object(pub));
    CHECK(close_object(priv));

    /* 原始HSS私钥导入与底层叶耗尽 */
    size_t pub_len=hhss_public_key_size(&hss_p);
    size_t priv_len=hhss_private_key_size(&hss_p);
    std::vector<uint8_t> raw_pub(pub_len),raw_priv(priv_len);
    CHECK(hhss_keypair(&hss_p,raw_pub.data(),pub_len,raw_priv.data(),priv_len));
    /* 找到底层叶序号偏移并设置为31 */
    {
        size_t offset=4U;
        for(size_t level=0;level<2U;level++)
        {
            uint32_t lt=load_be32(raw_priv.data()+offset);
            size_t n=(lt==HLMS_LMS_TYPE_SHA256_M24_H5||lt==HLMS_LMS_TYPE_SHA256_M24_H10||lt==HLMS_LMS_TYPE_SHA256_M24_H15||lt==HLMS_LMS_TYPE_SHA256_M24_H20||lt==HLMS_LMS_TYPE_SHA256_M24_H25||lt==HLMS_LMS_TYPE_SHAKE_M24_H5||lt==HLMS_LMS_TYPE_SHAKE_M24_H10||lt==HLMS_LMS_TYPE_SHAKE_M24_H15||lt==HLMS_LMS_TYPE_SHAKE_M24_H20||lt==HLMS_LMS_TYPE_SHAKE_M24_H25)?24U:32U;
            if(level==1U)
            {
                store_be32(raw_priv.data()+offset+8U+n+16U,31U);
                break;
            }
            offset+=8U+n+16U+4U;
        }
    }
    hhsm_mechanism_params_t ip=sp;
    hhsm_object_t *ex_priv=NULL,*ex_pub=NULL;
    CHECK(import_key(env,HHSM_OBJECT_CLASS_PRIVATE_KEY,HHSM_MECH_HSS,HHSM_OBJECT_USAGE_SIGN,
            allowed,1U,"HssExPriv",raw_priv.data(),raw_priv.size(),&ip,&ex_priv));
    CHECK(export_public_import(env,ex_priv,HHSM_MECH_HSS,HHSM_OBJECT_USAGE_VERIFY,
            allowed,1U,"HssExPub",&ip,&ex_pub));
    CHECK(hhsm_object_stateful_signature_info(ex_priv,&info)==HHSM_OK);
    CHECK(info.leaf_index==31U);
    CHECK(stateful_sign(ex_priv,&ip,msg1,sizeof(msg1)-1U,sig.data(),sig.size(),&out_len,true)==HHSM_OK);
    CHECK(verify_data(ex_pub,&ip,msg1,sizeof(msg1)-1U,sig.data(),out_len)==HHSM_OK);
    CHECK(hhsm_object_stateful_signature_info(ex_priv,&info)==HHSM_OK);
    CHECK(info.leaf_index==32U && info.exhausted);
    CHECK(stateful_sign(ex_priv,&ip,msg2,sizeof(msg2)-1U,sig.data(),sig.size(),&out_len,true)==HHSM_ERR_INVALID_STATE);
    CHECK(out_len==0U && is_all_zero(sig.data(),sig.size()));
    CHECK(close_object(ex_pub));
    CHECK(close_object(ex_priv));
    return true;
}

static bool test_stateful_xmss(Env *env)
{
    const hhsm_mechanism_t allowed[1]={HHSM_MECH_XMSS};
    const uint32_t oid=HXMSS_OID_SHA2_10_256;
    size_t pk_len=hxmss_public_key_size(oid);
    size_t sk_len=hxmss_private_key_size(oid);
    size_t sig_len=hxmss_signature_size(oid);
    size_t n=(pk_len-4U)/2U;
    std::vector<uint8_t> seed(3U*n);
    for(size_t i=0;i<seed.size();i++) seed[i]=(uint8_t)(i*13U+2U);
    std::vector<uint8_t> raw_pk(pk_len),raw_sk(sk_len);
    CHECK(hxmss_keypair_derand(oid,raw_pk.data(),pk_len,raw_sk.data(),sk_len,seed.data()));
    hhsm_mechanism_params_t gp;
    hhsm_mechanism_params_init(&gp);
    gp.mechanism=HHSM_MECH_XMSS;
    gp.variant=oid;
    gp.flags=HHSM_PARAM_FLAG_DETERMINISTIC;
    gp.seed=seed.data();
    gp.seed_length=(uint32_t)seed.size();
    hhsm_object_t *priv=NULL,*pub=NULL;
    CHECK(generate_key(env,HHSM_OBJECT_CLASS_PRIVATE_KEY,HHSM_MECH_XMSS,HHSM_OBJECT_USAGE_SIGN,
            allowed,1U,"XmssPriv",&gp,&priv));
    CHECK(export_public_import(env,priv,HHSM_MECH_XMSS,HHSM_OBJECT_USAGE_VERIFY,
            allowed,1U,"XmssPub",&gp,&pub));
    hhsm_stateful_signature_info_t info;
    CHECK(hhsm_object_stateful_signature_info(priv,&info)==HHSM_OK);
    CHECK(info.mechanism==HHSM_MECH_XMSS && info.leaf_index==0U && info.max_leaves==1024U);
    hhsm_atomic_state_t *xmss_astate=NULL;
    CHECK(hhsm_atomic_state_open(priv,&xmss_astate)==HHSM_ERR_POLICY);
    CHECK(xmss_astate==NULL);
    const uint8_t msg1[]="XMSS stateful message 1";
    const uint8_t msg2[]="XMSS stateful message 2";
    hhsm_mechanism_params_t sp;
    hhsm_mechanism_params_init(&sp);
    sp.mechanism=HHSM_MECH_XMSS;
    sp.variant=oid;
    std::vector<uint8_t> sig(sig_len),sig2(sig_len),direct(sig_len);
    size_t out_len=0U,out_len2=0U;
    CHECK(stateful_sign(priv,&sp,msg1,sizeof(msg1)-1U,sig.data(),sig.size(),&out_len,true)==HHSM_OK);
    CHECK(out_len==sig_len && verify_data(pub,&sp,msg1,sizeof(msg1)-1U,sig.data(),out_len)==HHSM_OK);
    /* 与hcrypto确定性XMSS签名一致 */
    std::vector<uint8_t> direct_sk=raw_sk;
    CHECK(hxmss_sign(direct.data(),sig_len,msg1,sizeof(msg1)-1U,direct_sk.data(),sk_len));
    CHECK(memcmp(sig.data(),direct.data(),sig_len)==0);
    CHECK(stateful_sign(priv,&sp,msg2,sizeof(msg2)-1U,sig2.data(),sig2.size(),&out_len2,true)==HHSM_OK);
    CHECK(out_len2==sig_len && verify_data(pub,&sp,msg2,sizeof(msg2)-1U,sig2.data(),out_len2)==HHSM_OK);
    CHECK(hhsm_object_stateful_signature_info(priv,&info)==HHSM_OK && info.leaf_index==2U && info.state_generation==2U);
    CHECK(close_object(pub));
    CHECK(close_object(priv));

    /* 原始私钥导入并置于叶1023验证耗尽 */
    std::vector<uint8_t> raw_sk_ex=raw_sk;
    store_be32(raw_sk_ex.data()+4U,1023U);
    hhsm_mechanism_params_t ip;
    hhsm_mechanism_params_init(&ip);
    ip.mechanism=HHSM_MECH_XMSS;
    ip.variant=oid;
    hhsm_object_t *ex_priv=NULL,*ex_pub=NULL;
    CHECK(import_key(env,HHSM_OBJECT_CLASS_PRIVATE_KEY,HHSM_MECH_XMSS,HHSM_OBJECT_USAGE_SIGN,
            allowed,1U,"XmssExPriv",raw_sk_ex.data(),raw_sk_ex.size(),&ip,&ex_priv));
    CHECK(export_public_import(env,ex_priv,HHSM_MECH_XMSS,HHSM_OBJECT_USAGE_VERIFY,
            allowed,1U,"XmssExPub",&ip,&ex_pub));
    CHECK(hhsm_object_stateful_signature_info(ex_priv,&info)==HHSM_OK && info.leaf_index==1023U);
    CHECK(stateful_sign(ex_priv,&ip,msg1,sizeof(msg1)-1U,sig.data(),sig.size(),&out_len,true)==HHSM_OK);
    CHECK(verify_data(ex_pub,&ip,msg1,sizeof(msg1)-1U,sig.data(),out_len)==HHSM_OK);
    CHECK(hhsm_object_stateful_signature_info(ex_priv,&info)==HHSM_OK);
    CHECK(info.leaf_index==1024U && info.exhausted);
    CHECK(stateful_sign(ex_priv,&ip,msg2,sizeof(msg2)-1U,sig.data(),sig.size(),&out_len,true)==HHSM_ERR_INVALID_STATE);
    CHECK(out_len==0U && is_all_zero(sig.data(),sig.size()));
    CHECK(close_object(ex_pub));
    CHECK(close_object(ex_priv));
    /* 其他XMSS参数集原始私钥格式与公钥导出（不执行昂贵树生成，直接构造格式一致的密钥） */
    const uint32_t oids[]={HXMSS_OID_SHA2_10_512,HXMSS_OID_SHAKE_10_256,HXMSS_OID_SHAKE_10_512,
        HXMSS_OID_SHA2_16_256,HXMSS_OID_SHA2_20_512};
    for(size_t i=0;i<sizeof(oids)/sizeof(oids[0]);i++)
    {
        size_t pkl=hxmss_public_key_size(oids[i]);
        size_t skl=hxmss_private_key_size(oids[i]);
        size_t nn=(pkl-4U)/2U;
        std::vector<uint8_t> rsk(skl,0),rpk(pkl,0);
        store_be32(rsk.data(),oids[i]);
        store_be32(rsk.data()+4U,0U);
        for(size_t j=8U;j<skl;j++) rsk[j]=(uint8_t)(j+i);
        hhsm_mechanism_params_t op;
        hhsm_mechanism_params_init(&op);
        op.mechanism=HHSM_MECH_XMSS;
        op.variant=oids[i];
        hhsm_object_t *kp=NULL,*ku=NULL;
        CHECK(import_key(env,HHSM_OBJECT_CLASS_PRIVATE_KEY,HHSM_MECH_XMSS,HHSM_OBJECT_USAGE_SIGN,
                allowed,1U,"XmssFmt",&rsk[0],rsk.size(),&op,&kp));
        CHECK(export_public_import(env,kp,HHSM_MECH_XMSS,HHSM_OBJECT_USAGE_VERIFY,
                allowed,1U,"XmssFmtPub",&op,&ku));
        uint8_t raw_pub_check[512];
        size_t raw_pub_len=0U;
        CHECK(hhsm_object_export(ku,raw_pub_check,sizeof(raw_pub_check),&raw_pub_len)==HHSM_OK);
        CHECK(raw_pub_len>0U);
        CHECK(close_object(ku));
        CHECK(close_object(kp));
        (void)nn;
    }
    return true;
}

static bool test_stateful_mock_and_mock_fault()
{
    hhsm_runtime_config_t runtime;
    hhsm_runtime_config_init(&runtime);
    hhsm_context_t *context=NULL;
    CHECK(hhsm_context_create(&runtime,&context)==HHSM_OK);
    hhsm_mock_config_t cfg;
    hhsm_mock_config_init(&cfg);
    hhsm_provider_t *provider=NULL;
    CHECK(hhsm_mock_provider_create(context,&cfg,&provider)==HHSM_OK);
    hhsm_session_open_params_t op;
    hhsm_session_open_params_init(&op);
    op.slot_id=0U;
    op.flags=HHSM_SESSION_FLAG_READ_WRITE;
    hhsm_session_t *session=NULL;
    CHECK(hhsm_session_open(provider,&op,&session)==HHSM_OK);
    const uint8_t pin[]={'1','2','3','4'};
    CHECK(hhsm_session_login(session,HHSM_ROLE_USER,pin,sizeof(pin))==HHSM_OK);
    hhsm_mechanism_params_t gp;
    make_lms_params(&gp,HLMS_LMS_TYPE_SHA256_M32_H5,HLMS_LMOTS_TYPE_SHA256_N32_W8);
    hhsm_object_template_t tmpl;
    hhsm_object_template_init(&tmpl);
    tmpl.object_class=HHSM_OBJECT_CLASS_PRIVATE_KEY;
    tmpl.algorithm=HHSM_MECH_LMS;
    tmpl.usage=HHSM_OBJECT_USAGE_SIGN;
    tmpl.allowed_mechanisms[0]=HHSM_MECH_LMS;
    tmpl.allowed_mechanism_count=1U;
    snprintf(tmpl.label,sizeof(tmpl.label),"MockLms");
    tmpl.parameters=&gp;
    hhsm_object_t *priv=NULL,*pub=NULL;
    CHECK(hhsm_object_generate(session,&tmpl,&priv)==HHSM_OK);
    hhsm_object_attributes_t attrs;
    CHECK(hhsm_object_get_attributes(priv,&attrs)==HHSM_OK);
    std::vector<uint8_t> pub_blob(HHSM_SOFT_MAX_OBJECT_BYTES);
    size_t pub_blob_len=0U;
    CHECK(hhsm_object_export_public_key(priv,pub_blob.data(),pub_blob.size(),&pub_blob_len)==HHSM_OK);
    tmpl.object_class=HHSM_OBJECT_CLASS_PUBLIC_KEY;
    tmpl.usage=HHSM_OBJECT_USAGE_VERIFY;
    tmpl.material=pub_blob.data();
    tmpl.material_length=pub_blob_len;
    snprintf(tmpl.label,sizeof(tmpl.label),"MockLmsPub");
    CHECK(hhsm_object_import(session,&tmpl,&pub)==HHSM_OK);
    size_t msg_len=20U;
    const uint8_t msg[]="mock stateful sign!!";
    std::vector<uint8_t> sig(4096);
    size_t sig_len=0U;
    hhsm_mechanism_params_t sp=gp;
    CHECK(stateful_sign(priv,&sp,msg,msg_len,sig.data(),sig.size(),&sig_len,true)==HHSM_OK);
    CHECK(verify_data(pub,&sp,msg,msg_len,sig.data(),sig_len)==HHSM_OK);
    hhsm_stateful_signature_info_t info;
    CHECK(hhsm_object_stateful_signature_info(priv,&info)==HHSM_OK);
    CHECK(info.leaf_index==1U && info.state_generation==1U);
    hhsm_atomic_state_t *mock_astate=NULL;
    CHECK(hhsm_atomic_state_open(priv,&mock_astate)==HHSM_ERR_POLICY);
    CHECK(mock_astate==NULL);
    CHECK(hhsm_object_stateful_signature_info(priv,&info)==HHSM_OK);
    CHECK(close_object(pub));
    CHECK(close_object(priv));
    CHECK(hhsm_session_close(session)==HHSM_OK);
    hhsm_context_destroy(context);

    /* 故障注入：CAS冲突/写失败/读失败/签名失败 */
    struct FaultCase { uint32_t mask; hhsm_error_t expected; bool poison; };
    const FaultCase faults[]={
        {HHSM_MOCK_FAIL_STATE_CONFLICT,HHSM_ERR_CONFLICT,false},
        {HHSM_MOCK_FAIL_STATE_WRITE,HHSM_ERR_PROVIDER_FAILURE,true},
        {HHSM_MOCK_FAIL_STATE_READ,HHSM_ERR_PROVIDER_FAILURE,false},
        {HHSM_MOCK_FAIL_STATEFUL_SIGN,HHSM_ERR_PROVIDER_FAILURE,false},
        {HHSM_MOCK_FAIL_MECHANISM,HHSM_ERR_PROVIDER_FAILURE,false}
    };
    for(size_t fi=0;fi<sizeof(faults)/sizeof(faults[0]);fi++)
    {
        hhsm_context_t *fcontext=NULL;
        CHECK(hhsm_context_create(&runtime,&fcontext)==HHSM_OK);
        hhsm_mock_config_t fcfg;
        hhsm_mock_config_init(&fcfg);
        fcfg.fail_mask=faults[fi].mask;
        hhsm_provider_t *fprovider=NULL;
        CHECK(hhsm_mock_provider_create(fcontext,&fcfg,&fprovider)==HHSM_OK);
        hhsm_session_t *fsession=NULL;
        CHECK(hhsm_session_open(fprovider,&op,&fsession)==HHSM_OK);
        CHECK(hhsm_session_login(fsession,HHSM_ROLE_USER,pin,sizeof(pin))==HHSM_OK);
        hhsm_object_template_t ftmpl;
        hhsm_object_template_init(&ftmpl);
        ftmpl.object_class=HHSM_OBJECT_CLASS_PRIVATE_KEY;
        ftmpl.algorithm=HHSM_MECH_LMS;
        ftmpl.usage=HHSM_OBJECT_USAGE_SIGN;
        ftmpl.allowed_mechanisms[0]=HHSM_MECH_LMS;
        ftmpl.allowed_mechanism_count=1U;
        snprintf(ftmpl.label,sizeof(ftmpl.label),"MockFaultLms");
        ftmpl.parameters=&gp;
        hhsm_object_t *fpriv=NULL;
        hhsm_error_t gen_err=hhsm_object_generate(fsession,&ftmpl,&fpriv);
        CHECK(gen_err==HHSM_OK);
        memset(sig.data(),0xAA,sig.size());
        size_t flen=0U;
        hhsm_error_t serr=stateful_sign(fpriv,&sp,msg,msg_len,sig.data(),sig.size(),&flen,true);
        CHECK(serr==faults[fi].expected);
        CHECK(flen==0U && is_all_zero(sig.data(),sig.size()));
        hhsm_stateful_signature_info_t finfo;
        hhsm_error_t ierr=hhsm_object_stateful_signature_info(fpriv,&finfo);
        if(faults[fi].mask==HHSM_MOCK_FAIL_STATE_READ)
        {
            CHECK(ierr==HHSM_ERR_PROVIDER_FAILURE);
        }
        else
        {
            CHECK(ierr==HHSM_OK);
            CHECK(finfo.leaf_index==0U && finfo.state_generation==0U);
            CHECK(finfo.failed==faults[fi].poison);
        }
        if(faults[fi].poison)
        {
            /* 失败关闭：写入失败后不得复用旧状态签名 */
            CHECK(stateful_sign(fpriv,&sp,msg,msg_len,sig.data(),sig.size(),&flen,true)==HHSM_ERR_INVALID_STATE);
            CHECK(flen==0U && is_all_zero(sig.data(),sig.size()));
        }
        CHECK(close_object(fpriv));
        CHECK(hhsm_session_close(fsession)==HHSM_OK);
        hhsm_context_destroy(fcontext);
    }
    return true;
}

static bool test_stateful_concurrency()
{
    hhsm_runtime_config_t runtime;
    hhsm_runtime_config_init(&runtime);
    hhsm_context_t *context=NULL;
    CHECK(hhsm_context_create(&runtime,&context)==HHSM_OK);
    hhsm_soft_config_t cfg;
    hhsm_soft_config_init(&cfg);
    hhsm_provider_t *provider=NULL;
    CHECK(hhsm_soft_provider_create(context,&cfg,&provider)==HHSM_OK);
    const uint8_t so_pin[]={'S','O','P','I','N','1'};
    const uint8_t user_pin[]={'U','S','E','R','1'};
    CHECK(hhsm_token_init(provider,0U,so_pin,sizeof(so_pin),"ConcTok")==HHSM_OK);
    hhsm_session_open_params_t op;
    hhsm_session_open_params_init(&op);
    op.slot_id=0U;
    op.flags=HHSM_SESSION_FLAG_READ_WRITE;
    hhsm_session_t *so_session=NULL;
    CHECK(hhsm_session_open(provider,&op,&so_session)==HHSM_OK);
    CHECK(hhsm_session_login(so_session,HHSM_ROLE_SO,so_pin,sizeof(so_pin))==HHSM_OK);
    CHECK(hhsm_user_pin_set(so_session,user_pin,sizeof(user_pin))==HHSM_OK);
    CHECK(hhsm_session_logout(so_session)==HHSM_OK);
    CHECK(hhsm_session_close(so_session)==HHSM_OK);
    hhsm_session_t *main_session=NULL;
    CHECK(hhsm_session_open(provider,&op,&main_session)==HHSM_OK);
    CHECK(hhsm_session_login(main_session,HHSM_ROLE_USER,user_pin,sizeof(user_pin))==HHSM_OK);
    hhsm_mechanism_params_t gp;
    make_lms_params(&gp,HLMS_LMS_TYPE_SHA256_M32_H5,HLMS_LMOTS_TYPE_SHA256_N32_W8);
    hhsm_object_template_t tmpl;
    hhsm_object_template_init(&tmpl);
    tmpl.object_class=HHSM_OBJECT_CLASS_PRIVATE_KEY;
    tmpl.algorithm=HHSM_MECH_LMS;
    tmpl.usage=HHSM_OBJECT_USAGE_SIGN;
    tmpl.allowed_mechanisms[0]=HHSM_MECH_LMS;
    tmpl.allowed_mechanism_count=1U;
    snprintf(tmpl.label,sizeof(tmpl.label),"ConcLms");
    tmpl.parameters=&gp;
    hhsm_object_t *priv=NULL,*pub=NULL;
    CHECK(hhsm_object_generate(main_session,&tmpl,&priv)==HHSM_OK);
    hhsm_object_attributes_t attrs;
    CHECK(hhsm_object_get_attributes(priv,&attrs)==HHSM_OK);
    std::vector<uint8_t> pub_blob(HHSM_SOFT_MAX_OBJECT_BYTES);
    size_t pub_blob_len=0U;
    CHECK(hhsm_object_export_public_key(priv,pub_blob.data(),pub_blob.size(),&pub_blob_len)==HHSM_OK);
    tmpl.object_class=HHSM_OBJECT_CLASS_PUBLIC_KEY;
    tmpl.usage=HHSM_OBJECT_USAGE_VERIFY;
    tmpl.material=pub_blob.data();
    tmpl.material_length=pub_blob_len;
    snprintf(tmpl.label,sizeof(tmpl.label),"ConcLmsPub");
    CHECK(hhsm_object_import(main_session,&tmpl,&pub)==HHSM_OK);

    const int thread_count=8;
    const int rounds=2;
    std::atomic<int> ready(0);
    std::atomic<bool> go(false);
    std::mutex result_mutex;
    std::vector<uint32_t> success_leaves;
    std::atomic<int> success_count(0);
    std::atomic<int> total_attempts(0);
    std::atomic<int> conflict_count(0);
    std::atomic<int> other_error_count(0);
    std::vector<std::thread> threads;
    hhsm_mechanism_params_t sp=gp;
    hlms_params_t conc_params;
    hlms_params_init(&conc_params,HLMS_LMS_TYPE_SHA256_M32_H5,HLMS_LMOTS_TYPE_SHA256_N32_W8);
    size_t sig_len=hlms_signature_size(&conc_params);
    for(int t=0;t<thread_count;t++)
    {
        threads.emplace_back([&,t]()
        {
            hhsm_session_t *tsession=NULL;
            hhsm_error_t se=hhsm_session_open(provider,&op,&tsession);
            if(se!=HHSM_OK) { other_error_count.fetch_add(1); ready.fetch_add(2); return; }
            se=hhsm_session_login(tsession,HHSM_ROLE_USER,user_pin,sizeof(user_pin));
            if(se!=HHSM_OK) { other_error_count.fetch_add(1); ready.fetch_add(2); return; }
            hhsm_object_t *tpriv=NULL;
            se=hhsm_object_open(tsession,attrs.object_id,&tpriv);
            if(se!=HHSM_OK) { other_error_count.fetch_add(1); ready.fetch_add(2); return; }
            ready.fetch_add(1);
            while(!go.load()) { std::this_thread::yield(); }
            for(int r=0;r<rounds;r++)
            {
                uint8_t message[32];
                memset(message,0,sizeof(message));
                snprintf((char *)message,sizeof(message),"msg-%d-%d",t,r);
                std::vector<uint8_t> sig(sig_len+64,0xAA);
                size_t len=0U;
                hhsm_error_t err=stateful_sign(tpriv,&sp,message,strlen((char *)message),
                        sig.data(),sig.size(),&len,true);
                total_attempts.fetch_add(1);
                if(err==HHSM_OK)
                {
                    if(len==sig_len)
                    {
                        std::lock_guard<std::mutex> guard(result_mutex);
                        success_leaves.push_back(load_be32(sig.data()));
                    }
                    success_count.fetch_add(1);
                }
                else if(err==HHSM_ERR_CONFLICT)
                {
                    conflict_count.fetch_add(1);
                    if(!is_all_zero(sig.data(),sig.size()) || len!=0U)
                    {
                        other_error_count.fetch_add(1);
                    }
                }
                else
                {
                    other_error_count.fetch_add(1);
                }
            }
            hhsm_object_close(tpriv);
            hhsm_session_close(tsession);
        });
    }
    while(ready.load()<thread_count) std::this_thread::yield();
    go.store(true);
    for(size_t i=0;i<threads.size();i++) threads[i].join();
    CHECK(total_attempts.load()==thread_count*rounds);
    CHECK(other_error_count.load()==0);
    CHECK(success_count.load()>0);
    CHECK(success_count.load()+conflict_count.load()==total_attempts.load());
    CHECK((int)success_leaves.size()==success_count.load());
    for(size_t i=0;i<success_leaves.size();i++)
    {
        for(size_t j=i+1U;j<success_leaves.size();j++)
        {
            CHECK(success_leaves[i]!=success_leaves[j]);
        }
    }
    hhsm_stateful_signature_info_t info;
    CHECK(hhsm_object_stateful_signature_info(priv,&info)==HHSM_OK);
    CHECK(info.leaf_index==(uint32_t)success_count.load());
    CHECK(info.state_generation==(uint64_t)success_count.load());
    CHECK(info.leaf_index<=info.max_leaves);
    CHECK(close_object(pub));
    CHECK(close_object(priv));
    CHECK(hhsm_session_close(main_session)==HHSM_OK);
    CHECK(hhsm_context_unregister_provider(context,provider)==HHSM_OK);
    hhsm_context_destroy(context);
    return true;
}

struct SimpleFaultStore
{
    hhsm_memory_store_config_t memory_config;
    hhsm_store_ops_t base_ops;
    void *base_usr;
    std::atomic<int> fail_store{0};
    std::atomic<int> fail_load{0};
    std::atomic<int> store_calls{0};
};

static hhsm_error_t simple_store_load(void *usr,const char *key,uint8_t *data,size_t *length,uint64_t *generation)
{
    SimpleFaultStore *s=(SimpleFaultStore *)usr;
    if(s->fail_load.load()!=0) return HHSM_ERR_STORAGE;
    return s->base_ops.load(s->base_usr,key,data,length,generation);
}

static hhsm_error_t simple_store_store(void *usr,const char *key,const uint8_t *data,size_t length,
        uint64_t expected_generation,uint64_t new_generation)
{
    SimpleFaultStore *s=(SimpleFaultStore *)usr;
    s->store_calls.fetch_add(1);
    if(s->fail_store.load()!=0) return HHSM_ERR_STORAGE;
    return s->base_ops.store(s->base_usr,key,data,length,expected_generation,new_generation);
}

static hhsm_error_t simple_store_remove(void *usr,const char *key,uint64_t expected_generation)
{
    SimpleFaultStore *s=(SimpleFaultStore *)usr;
    return s->base_ops.remove(s->base_usr,key,expected_generation);
}

static bool simple_store_create(SimpleFaultStore *s)
{
    s->base_usr=NULL;
    s->fail_store.store(0);
    s->fail_load.store(0);
    s->store_calls.store(0);
    hhsm_memory_store_config_init(&s->memory_config);
    s->memory_config.max_entries=8U;
    s->memory_config.max_value_bytes=HHSM_MEMORY_STORE_MAX_VALUE_BYTES;
    return hhsm_memory_store_create(&s->memory_config,&s->base_ops,&s->base_usr)==HHSM_OK;
}

static void simple_store_destroy(SimpleFaultStore *s)
{
    if(s->base_usr!=NULL)
    {
        hhsm_memory_store_destroy(s->base_usr);
        s->base_usr=NULL;
    }
}

static void simple_fill_soft_persist_config(hhsm_soft_config_t *cfg,SimpleFaultStore *store,uint64_t min_gen)
{
    hhsm_soft_config_init(cfg);
    cfg->slot_count=1U;
    cfg->max_sessions=8U;
    cfg->persistence_kdf_iterations=1000U;
    const char *pass="hsm-stateful-passphrase";
    memcpy(cfg->persistence_passphrase,pass,strlen(pass));
    cfg->persistence_passphrase_length=(uint32_t)strlen(pass);
    hhsm_store_ops_t ops;
    hhsm_store_ops_init(&ops);
    ops.load=simple_store_load;
    ops.store=simple_store_store;
    ops.remove=simple_store_remove;
    cfg->store_ops=ops;
    cfg->store_usr=store;
    memcpy(cfg->persistence_key,"stateful-key",12U);
    cfg->persistence_min_generation=min_gen;
}

static bool get_simple_store_blob(SimpleFaultStore *s,const char *key,std::vector<uint8_t> *out,uint64_t *gen)
{
    size_t len=0U;
    uint64_t g=0U;
    if(s->base_ops.load(s->base_usr,key,NULL,&len,&g)!=HHSM_OK) return false;
    out->resize(len);
    size_t got=len;
    if(s->base_ops.load(s->base_usr,key,out->data(),&got,&g)!=HHSM_OK || got!=len) return false;
    if(gen!=NULL) *gen=g;
    return true;
}

static bool persist_soft_setup(hhsm_context_t **out_context,hhsm_provider_t **out_provider,
        hhsm_session_t **out_session,const hhsm_soft_config_t *cfg)
{
    (void)out_session;
    hhsm_runtime_config_t runtime;
    hhsm_runtime_config_init(&runtime);
    if(hhsm_context_create(&runtime,out_context)!=HHSM_OK) return false;
    if(hhsm_soft_provider_create(*out_context,cfg,out_provider)!=HHSM_OK)
    {
        hhsm_context_destroy(*out_context);
        *out_context=NULL;
        return false;
    }
    return true;
}

static bool persist_soft_login(hhsm_provider_t *provider,hhsm_session_t **out_session)
{
    hhsm_session_open_params_t op;
    hhsm_session_open_params_init(&op);
    op.slot_id=0U;
    op.flags=HHSM_SESSION_FLAG_READ_WRITE;
    if(hhsm_session_open(provider,&op,out_session)!=HHSM_OK) return false;
    const uint8_t pin[]={'U','S','E','R','1'};
    return hhsm_session_login(*out_session,HHSM_ROLE_USER,pin,sizeof(pin))==HHSM_OK;
}

static void test_put_le32(uint8_t *out,uint32_t value)
{
    out[0]=(uint8_t)(value&0xFFU);
    out[1]=(uint8_t)((value>>8U)&0xFFU);
    out[2]=(uint8_t)((value>>16U)&0xFFU);
    out[3]=(uint8_t)((value>>24U)&0xFFU);
}

static void test_append_field(std::vector<uint8_t> &blob,uint8_t tag,const uint8_t *data,size_t length)
{
    blob.push_back(tag);
    uint8_t len_le[4];
    test_put_le32(len_le,(uint32_t)length);
    blob.insert(blob.end(),len_le,len_le+4U);
    if(length>0U) blob.insert(blob.end(),data,data+length);
}

static bool test_build_stateful_private_blob(hhsm_mechanism_t mechanism,
        const uint8_t *priv,size_t priv_len,const uint8_t *pub,size_t pub_len,
        const uint8_t *params,size_t params_len,std::vector<uint8_t> &out)
{
    out.clear();
    out.push_back('H'); out.push_back('H'); out.push_back('S'); out.push_back('K');
    out.push_back(1U); out.push_back(2U);
    uint16_t alg=(uint16_t)mechanism;
    out.push_back((uint8_t)(alg&0xFFU));
    out.push_back((uint8_t)((alg>>8U)&0xFFU));
    test_append_field(out,1U,priv,priv_len);
    if(pub!=NULL) test_append_field(out,2U,pub,pub_len);
    test_append_field(out,3U,params,params_len);
    return true;
}

static bool test_stateful_embedded_public_binding(Env *env)
{
    const hhsm_mechanism_t lms_allowed[1]={HHSM_MECH_LMS};
    const hhsm_mechanism_t hss_allowed[1]={HHSM_MECH_HSS};
    const hhsm_mechanism_t xmss_allowed[1]={HHSM_MECH_XMSS};

    /* LMS：正确私钥blob可导入，嵌入公钥篡改必须拒绝。 */
    {
        const uint32_t lms_type=HLMS_LMS_TYPE_SHA256_M32_H5;
        const uint32_t ots_type=HLMS_LMOTS_TYPE_SHA256_N32_W4;
        hlms_params_t p;
        CHECK(hlms_params_init(&p,lms_type,ots_type));
        size_t pk_len=hlms_public_key_size(&p),sk_len=hlms_private_key_size(&p);
        uint8_t seed[32],identifier[16];
        for(size_t i=0;i<sizeof(seed);i++) seed[i]=(uint8_t)(i*3U+1U);
        for(size_t i=0;i<sizeof(identifier);i++) identifier[i]=(uint8_t)(0x40U+i);
        std::vector<uint8_t> raw_pk(pk_len),raw_sk(sk_len);
        CHECK(hlms_keypair_derand(&p,raw_pk.data(),pk_len,raw_sk.data(),sk_len,seed,identifier));
        uint8_t params_blob[8];
        test_put_le32(params_blob,lms_type);
        test_put_le32(params_blob+4U,ots_type);
        hhsm_mechanism_params_t ip;
        make_lms_params(&ip,lms_type,ots_type);
        std::vector<uint8_t> blob;
        CHECK(test_build_stateful_private_blob(HHSM_MECH_LMS,raw_sk.data(),raw_sk.size(),
                raw_pk.data(),raw_pk.size(),params_blob,sizeof(params_blob),blob));
        hhsm_object_t *priv=NULL,*pub=NULL;
        CHECK(import_key(env,HHSM_OBJECT_CLASS_PRIVATE_KEY,HHSM_MECH_LMS,HHSM_OBJECT_USAGE_SIGN,
                lms_allowed,1U,"LmsBlobPriv",blob.data(),blob.size(),&ip,&priv));
        CHECK(export_public_import(env,priv,HHSM_MECH_LMS,HHSM_OBJECT_USAGE_VERIFY,
                lms_allowed,1U,"LmsBlobPub",&ip,&pub));
        std::vector<uint8_t> msg(32);
        for(size_t i=0;i<msg.size();i++) msg[i]=(uint8_t)(i*7U+5U);
        std::vector<uint8_t> sig(hlms_signature_size(&p));
        size_t sig_len=0U;
        CHECK(stateful_sign(priv,&ip,msg.data(),msg.size(),sig.data(),sig.size(),&sig_len,true)==HHSM_OK);
        CHECK(verify_data(pub,&ip,msg.data(),msg.size(),sig.data(),sig_len)==HHSM_OK);
        CHECK(close_object(pub));
        CHECK(close_object(priv));
        std::vector<uint8_t> tampered_pub=raw_pk;
        tampered_pub.back()^=0x01U;
        CHECK(test_build_stateful_private_blob(HHSM_MECH_LMS,raw_sk.data(),raw_sk.size(),
                tampered_pub.data(),tampered_pub.size(),params_blob,sizeof(params_blob),blob));
        hhsm_object_t *bad=NULL;
        CHECK(import_key(env,HHSM_OBJECT_CLASS_PRIVATE_KEY,HHSM_MECH_LMS,HHSM_OBJECT_USAGE_SIGN,
                lms_allowed,1U,"LmsBadPub",blob.data(),blob.size(),&ip,&bad)==false);
        CHECK(bad==NULL);
    }

    /* HSS：正确blob导入与公钥篡改拒绝。 */
    {
        const uint32_t lms_type=HLMS_LMS_TYPE_SHA256_M32_H5;
        const uint32_t ots_type=HLMS_LMOTS_TYPE_SHA256_N32_W8;
        hlms_params_t levels[2];
        CHECK(hlms_params_init(&levels[0],lms_type,ots_type));
        CHECK(hlms_params_init(&levels[1],lms_type,ots_type));
        hhss_params_t hp;
        CHECK(hhss_params_init(&hp,2U,levels));
        size_t pk_len=hhss_public_key_size(&hp),sk_len=hhss_private_key_size(&hp);
        std::vector<uint8_t> raw_pk(pk_len),raw_sk(sk_len);
        CHECK(hhss_keypair(&hp,raw_pk.data(),pk_len,raw_sk.data(),sk_len));
        uint8_t params_blob[4U+16U];
        test_put_le32(params_blob,2U);
        for(size_t i=0;i<2U;i++)
        {
            test_put_le32(params_blob+4U+i*8U,lms_type);
            test_put_le32(params_blob+8U+i*8U,ots_type);
        }
        hhsm_mechanism_params_t ip;
        hhsm_mechanism_params_init(&ip);
        ip.mechanism=HHSM_MECH_HSS;
        ip.hss_levels=2U;
        for(size_t i=0;i<2U;i++){ip.hss_lms_types[i]=lms_type;ip.hss_ots_types[i]=ots_type;}
        std::vector<uint8_t> blob;
        CHECK(test_build_stateful_private_blob(HHSM_MECH_HSS,raw_sk.data(),raw_sk.size(),
                raw_pk.data(),raw_pk.size(),params_blob,sizeof(params_blob),blob));
        hhsm_object_t *priv=NULL,*pub=NULL;
        CHECK(import_key(env,HHSM_OBJECT_CLASS_PRIVATE_KEY,HHSM_MECH_HSS,HHSM_OBJECT_USAGE_SIGN,
                hss_allowed,1U,"HssBlobPriv",blob.data(),blob.size(),&ip,&priv));
        CHECK(export_public_import(env,priv,HHSM_MECH_HSS,HHSM_OBJECT_USAGE_VERIFY,
                hss_allowed,1U,"HssBlobPub",&ip,&pub));
        CHECK(close_object(pub));
        CHECK(close_object(priv));
        std::vector<uint8_t> tampered_pub=raw_pk;
        tampered_pub[10]^=0x80U;
        CHECK(test_build_stateful_private_blob(HHSM_MECH_HSS,raw_sk.data(),raw_sk.size(),
                tampered_pub.data(),tampered_pub.size(),params_blob,sizeof(params_blob),blob));
        hhsm_object_t *bad=NULL;
        CHECK(import_key(env,HHSM_OBJECT_CLASS_PRIVATE_KEY,HHSM_MECH_HSS,HHSM_OBJECT_USAGE_SIGN,
                hss_allowed,1U,"HssBadPub",blob.data(),blob.size(),&ip,&bad)==false);
        CHECK(bad==NULL);
    }

    /* XMSS：正确blob导入与公钥篡改拒绝。 */
    {
        const uint32_t oid=HXMSS_OID_SHA2_10_256;
        size_t pk_len=hxmss_public_key_size(oid),sk_len=hxmss_private_key_size(oid);
        size_t n=(pk_len-4U)/2U;
        std::vector<uint8_t> seed(3U*n);
        for(size_t i=0;i<seed.size();i++) seed[i]=(uint8_t)(i*5U+7U);
        std::vector<uint8_t> raw_pk(pk_len),raw_sk(sk_len);
        CHECK(hxmss_keypair_derand(oid,raw_pk.data(),pk_len,raw_sk.data(),sk_len,seed.data()));
        uint8_t params_blob[4];
        test_put_le32(params_blob,oid);
        hhsm_mechanism_params_t ip;
        hhsm_mechanism_params_init(&ip);
        ip.mechanism=HHSM_MECH_XMSS;
        ip.variant=oid;
        std::vector<uint8_t> blob;
        CHECK(test_build_stateful_private_blob(HHSM_MECH_XMSS,raw_sk.data(),raw_sk.size(),
                raw_pk.data(),raw_pk.size(),params_blob,sizeof(params_blob),blob));
        hhsm_object_t *priv=NULL,*pub=NULL;
        CHECK(import_key(env,HHSM_OBJECT_CLASS_PRIVATE_KEY,HHSM_MECH_XMSS,HHSM_OBJECT_USAGE_SIGN,
                xmss_allowed,1U,"XmssBlobPriv",blob.data(),blob.size(),&ip,&priv));
        CHECK(export_public_import(env,priv,HHSM_MECH_XMSS,HHSM_OBJECT_USAGE_VERIFY,
                xmss_allowed,1U,"XmssBlobPub",&ip,&pub));
        CHECK(close_object(pub));
        CHECK(close_object(priv));
        std::vector<uint8_t> tampered_pub=raw_pk;
        tampered_pub[pk_len-1U]^=0x01U;
        CHECK(test_build_stateful_private_blob(HHSM_MECH_XMSS,raw_sk.data(),raw_sk.size(),
                tampered_pub.data(),tampered_pub.size(),params_blob,sizeof(params_blob),blob));
        hhsm_object_t *bad=NULL;
        CHECK(import_key(env,HHSM_OBJECT_CLASS_PRIVATE_KEY,HHSM_MECH_XMSS,HHSM_OBJECT_USAGE_SIGN,
                xmss_allowed,1U,"XmssBadPub",blob.data(),blob.size(),&ip,&bad)==false);
        CHECK(bad==NULL);
    }
    return true;
}

static bool test_stateful_persistence_failure_and_rollback()
{
    SimpleFaultStore store;
    CHECK(simple_store_create(&store));
    hhsm_soft_config_t cfg;
    simple_fill_soft_persist_config(&cfg,&store,0U);
    hhsm_context_t *context=NULL;
    hhsm_provider_t *provider=NULL;
    hhsm_session_t *session=NULL;
    CHECK(persist_soft_setup(&context,&provider,&session,&cfg));
    const uint8_t so_pin[]={'S','O','P','I','N','1'};
    const uint8_t user_pin[]={'U','S','E','R','1'};
    CHECK(hhsm_token_init(provider,0U,so_pin,sizeof(so_pin),"StatePersistTok")==HHSM_OK);
    hhsm_session_open_params_t op;
    hhsm_session_open_params_init(&op);
    op.slot_id=0U;
    op.flags=HHSM_SESSION_FLAG_READ_WRITE;
    hhsm_session_t *so_session=NULL;
    CHECK(hhsm_session_open(provider,&op,&so_session)==HHSM_OK);
    CHECK(hhsm_session_login(so_session,HHSM_ROLE_SO,so_pin,sizeof(so_pin))==HHSM_OK);
    CHECK(hhsm_user_pin_set(so_session,user_pin,sizeof(user_pin))==HHSM_OK);
    CHECK(hhsm_session_logout(so_session)==HHSM_OK);
    CHECK(hhsm_session_close(so_session)==HHSM_OK);
    CHECK(persist_soft_login(provider,&session));
    hhsm_mechanism_params_t gp;
    make_lms_params(&gp,HLMS_LMS_TYPE_SHA256_M32_H5,HLMS_LMOTS_TYPE_SHA256_N32_W4);
    hhsm_object_template_t tmpl;
    hhsm_object_template_init(&tmpl);
    tmpl.object_class=HHSM_OBJECT_CLASS_PRIVATE_KEY;
    tmpl.algorithm=HHSM_MECH_LMS;
    tmpl.usage=HHSM_OBJECT_USAGE_SIGN;
    tmpl.allowed_mechanisms[0]=HHSM_MECH_LMS;
    tmpl.allowed_mechanism_count=1U;
    snprintf(tmpl.label,sizeof(tmpl.label),"PersistLms");
    tmpl.parameters=&gp;
    hhsm_object_t *priv=NULL,*pub=NULL;
    CHECK(hhsm_object_generate(session,&tmpl,&priv)==HHSM_OK);
    hhsm_object_attributes_t attrs;
    CHECK(hhsm_object_get_attributes(priv,&attrs)==HHSM_OK);
    std::vector<uint8_t> pub_blob(HHSM_SOFT_MAX_OBJECT_BYTES);
    size_t pub_blob_len=0U;
    CHECK(hhsm_object_export_public_key(priv,pub_blob.data(),pub_blob.size(),&pub_blob_len)==HHSM_OK);
    tmpl.object_class=HHSM_OBJECT_CLASS_PUBLIC_KEY;
    tmpl.usage=HHSM_OBJECT_USAGE_VERIFY;
    tmpl.material=pub_blob.data();
    tmpl.material_length=pub_blob_len;
    snprintf(tmpl.label,sizeof(tmpl.label),"PersistLmsPub");
    CHECK(hhsm_object_import(session,&tmpl,&pub)==HHSM_OK);
    hlms_params_t persist_params;
    hlms_params_init(&persist_params,HLMS_LMS_TYPE_SHA256_M32_H5,HLMS_LMOTS_TYPE_SHA256_N32_W4);
    size_t sig_len=hlms_signature_size(&persist_params);
    std::vector<uint8_t> sig(sig_len+16);
    size_t out_len=0U;
    const uint8_t msg1[]="persist stateful message 1";
    const uint8_t msg2[]="persist stateful message 2";
    hhsm_mechanism_params_t sp=gp;
    /* 第一次签名并记录旧持久化状态 */
    CHECK(stateful_sign(priv,&sp,msg1,sizeof(msg1)-1U,sig.data(),sig.size(),&out_len,true)==HHSM_OK);
    std::vector<uint8_t> old_blob;
    uint64_t old_gen=0U;
    CHECK(get_simple_store_blob(&store,"stateful-key.slot0",&old_blob,&old_gen));
    CHECK(old_gen>0U);
    CHECK(stateful_sign(priv,&sp,msg2,sizeof(msg2)-1U,sig.data(),sig.size(),&out_len,true)==HHSM_OK);
    hhsm_stateful_signature_info_t info;
    CHECK(hhsm_object_stateful_signature_info(priv,&info)==HHSM_OK);
    CHECK(info.leaf_index==2U && info.state_generation==2U);
    CHECK(hhsm_object_close(pub)==HHSM_OK);
    CHECK(hhsm_object_close(priv)==HHSM_OK);
    CHECK(hhsm_session_close(session)==HHSM_OK);
    CHECK(hhsm_context_unregister_provider(context,provider)==HHSM_OK);
    hhsm_context_destroy(context);

    /* 旧状态持久化回滚应被拒绝（配置最低generation） */
    {
        struct ReplayStore
        {
            std::vector<uint8_t> blob;
            uint64_t gen;
        } replay;
        replay.blob=old_blob;
        replay.gen=old_gen;
        hhsm_store_ops_t replay_ops;
        hhsm_store_ops_init(&replay_ops);
        replay_ops.load=[](void *usr,const char *key,uint8_t *data,size_t *length,uint64_t *generation)->hhsm_error_t
        {
            (void)key;
            ReplayStore *r=(ReplayStore *)usr;
            if(data==NULL)
            {
                *length=r->blob.size();
                if(generation!=NULL) *generation=r->gen;
                return HHSM_OK;
            }
            if(*length<r->blob.size())
            {
                *length=r->blob.size();
                return HHSM_ERR_BUFFER_TOO_SMALL;
            }
            memcpy(data,r->blob.data(),r->blob.size());
            *length=r->blob.size();
            if(generation!=NULL) *generation=r->gen;
            return HHSM_OK;
        };
        replay_ops.store=[](void *usr,const char *key,const uint8_t *data,size_t length,
                uint64_t expected_generation,uint64_t new_generation)->hhsm_error_t
        {
            (void)usr;(void)key;(void)data;(void)length;(void)expected_generation;(void)new_generation;
            return HHSM_ERR_STORAGE;
        };
        replay_ops.remove=[](void *usr,const char *key,uint64_t expected_generation)->hhsm_error_t
        {
            (void)usr;(void)key;(void)expected_generation;
            return HHSM_ERR_STORAGE;
        };
        hhsm_soft_config_t rollback_cfg=cfg;
        rollback_cfg.store_ops=replay_ops;
        rollback_cfg.store_usr=&replay;
        rollback_cfg.persistence_min_generation=old_gen+1U;
        hhsm_context_t *rctx=NULL;
        hhsm_provider_t *rprov=NULL;
        hhsm_runtime_config_t runtime;
        hhsm_runtime_config_init(&runtime);
        CHECK(hhsm_context_create(&runtime,&rctx)==HHSM_OK);
        CHECK(hhsm_soft_provider_create(rctx,&rollback_cfg,&rprov)==HHSM_ERR_ROLLBACK);
        CHECK(rprov==NULL);
        hhsm_context_destroy(rctx);
    }

    /* 重新加载最新状态，持久化写失败不得返回签名/推进状态，且随后失败关闭 */
    hhsm_context_t *context2=NULL;
    hhsm_provider_t *provider2=NULL;
    hhsm_session_t *session2=NULL;
    CHECK(persist_soft_setup(&context2,&provider2,&session2,&cfg));
    CHECK(persist_soft_login(provider2,&session2));
    hhsm_object_t *reloaded_priv=NULL,*reloaded_pub=NULL;
    CHECK(hhsm_object_open(session2,attrs.object_id,&reloaded_priv)==HHSM_OK);
    CHECK(hhsm_object_stateful_signature_info(reloaded_priv,&info)==HHSM_OK);
    CHECK(info.leaf_index==2U && info.state_generation==2U);
    /* 验证reloaded私钥仍可签名并推进到3 */
    CHECK(stateful_sign(reloaded_priv,&sp,msg1,sizeof(msg1)-1U,sig.data(),sig.size(),&out_len,true)==HHSM_OK);
    CHECK(hhsm_object_stateful_signature_info(reloaded_priv,&info)==HHSM_OK);
    CHECK(info.leaf_index==3U && info.state_generation==3U);
    /* 注入持久化写失败 */
    store.fail_store.store(1);
    memset(sig.data(),0xAA,sig.size());
    out_len=0U;
    CHECK(stateful_sign(reloaded_priv,&sp,msg2,sizeof(msg2)-1U,sig.data(),sig.size(),&out_len,true)==HHSM_ERR_STORAGE);
    CHECK(out_len==0U && is_all_zero(sig.data(),sig.size()));
    hhsm_stateful_signature_info_t fail_info;
    CHECK(hhsm_object_stateful_signature_info(reloaded_priv,&fail_info)==HHSM_OK);
    CHECK(fail_info.leaf_index==3U && fail_info.state_generation==3U && fail_info.failed);
    /* 清除故障后仍失败关闭，不复用旧状态 */
    store.fail_store.store(0);
    CHECK(stateful_sign(reloaded_priv,&sp,msg2,sizeof(msg2)-1U,sig.data(),sig.size(),&out_len,true)==HHSM_ERR_INVALID_STATE);
    CHECK(out_len==0U && is_all_zero(sig.data(),sig.size()));
    CHECK(hhsm_object_stateful_signature_info(reloaded_priv,&fail_info)==HHSM_OK);
    CHECK(fail_info.leaf_index==3U && fail_info.state_generation==3U && fail_info.failed);
    /* 失败标志持久化：备份导出包含失败状态。 */
    const uint8_t backup_pass[]={'s','t','a','t','e','f','u','l','-','b','a','c','k','u','p'};
    std::vector<uint8_t> failed_backup;
    {
        hhsm_session_open_params_t sop;
        hhsm_session_open_params_init(&sop);
        sop.slot_id=0U;
        sop.flags=HHSM_SESSION_FLAG_READ_WRITE;
        hhsm_session_t *so_session=NULL;
        CHECK(hhsm_session_open(provider2,&sop,&so_session)==HHSM_OK);
        CHECK(hhsm_session_login(so_session,HHSM_ROLE_SO,so_pin,sizeof(so_pin))==HHSM_OK);
        hhsm_backup_params_t bp;
        hhsm_backup_params_init(&bp);
        bp.passphrase=backup_pass;
        bp.passphrase_length=sizeof(backup_pass);
        bp.kdf_iterations=100U;
        size_t required=0U;
        CHECK(hhsm_session_backup_export(so_session,0U,&bp,NULL,0U,&required)==HHSM_ERR_BUFFER_TOO_SMALL);
        failed_backup.resize(required);
        size_t produced=required;
        CHECK(hhsm_session_backup_export(so_session,0U,&bp,failed_backup.data(),failed_backup.size(),&produced)==HHSM_OK);
        failed_backup.resize(produced);
        CHECK(hhsm_session_logout(so_session)==HHSM_OK);
        CHECK(hhsm_session_close(so_session)==HHSM_OK);
    }
    CHECK(close_object(reloaded_pub));
    CHECK(hhsm_object_close(reloaded_priv)==HHSM_OK);
    CHECK(hhsm_session_close(session2)==HHSM_OK);
    CHECK(hhsm_context_unregister_provider(context2,provider2)==HHSM_OK);
    hhsm_context_destroy(context2);

    /* 重启后失败关闭状态仍有效，禁止继续签名。 */
    hhsm_context_t *context3=NULL;
    hhsm_provider_t *provider3=NULL;
    hhsm_session_t *session3=NULL;
    CHECK(persist_soft_setup(&context3,&provider3,&session3,&cfg));
    CHECK(persist_soft_login(provider3,&session3));
    hhsm_object_t *restarted_priv=NULL;
    CHECK(hhsm_object_open(session3,attrs.object_id,&restarted_priv)==HHSM_OK);
    hhsm_stateful_signature_info_t restart_info;
    CHECK(hhsm_object_stateful_signature_info(restarted_priv,&restart_info)==HHSM_OK);
    CHECK(restart_info.failed && restart_info.leaf_index==3U && restart_info.state_generation==3U);
    memset(sig.data(),0xAA,sig.size());
    out_len=0U;
    CHECK(stateful_sign(restarted_priv,&sp,msg2,sizeof(msg2)-1U,sig.data(),sig.size(),&out_len,true)==HHSM_ERR_INVALID_STATE);
    CHECK(out_len==0U && is_all_zero(sig.data(),sig.size()));
    CHECK(hhsm_object_close(restarted_priv)==HHSM_OK);

    /* 备份恢复不得清除失败标志。 */
    {
        hhsm_session_open_params_t sop;
        hhsm_session_open_params_init(&sop);
        sop.slot_id=0U;
        sop.flags=HHSM_SESSION_FLAG_READ_WRITE;
        hhsm_session_t *so_session=NULL;
        CHECK(hhsm_session_open(provider3,&sop,&so_session)==HHSM_OK);
        CHECK(hhsm_session_login(so_session,HHSM_ROLE_SO,so_pin,sizeof(so_pin))==HHSM_OK);
        hhsm_backup_params_t bp;
        hhsm_backup_params_init(&bp);
        bp.flags=HHSM_BACKUP_FLAG_OVERWRITE;
        bp.passphrase=backup_pass;
        bp.passphrase_length=sizeof(backup_pass);
        bp.kdf_iterations=100U;
        CHECK(hhsm_session_backup_restore(so_session,0U,&bp,failed_backup.data(),failed_backup.size())==HHSM_OK);
        CHECK(hhsm_session_close(so_session)==HHSM_OK);
    }
    CHECK(hhsm_session_close(session3)==HHSM_OK);
    CHECK(persist_soft_login(provider3,&session3));
    hhsm_object_t *restored_priv=NULL;
    CHECK(hhsm_object_open(session3,attrs.object_id,&restored_priv)==HHSM_OK);
    CHECK(hhsm_object_stateful_signature_info(restored_priv,&restart_info)==HHSM_OK);
    CHECK(restart_info.failed && restart_info.leaf_index==3U && restart_info.state_generation==3U);
    memset(sig.data(),0xAA,sig.size());
    out_len=0U;
    CHECK(stateful_sign(restored_priv,&sp,msg2,sizeof(msg2)-1U,sig.data(),sig.size(),&out_len,true)==HHSM_ERR_INVALID_STATE);
    CHECK(out_len==0U && is_all_zero(sig.data(),sig.size()));
    CHECK(close_object(restored_priv));
    CHECK(hhsm_session_close(session3)==HHSM_OK);
    CHECK(hhsm_context_unregister_provider(context3,provider3)==HHSM_OK);
    hhsm_context_destroy(context3);
    simple_store_destroy(&store);
    return true;
}

/* 随机数失败注入：密钥生成/签名/封装返回失败且输出清零，状态不推进 */
#if defined(HDEFAULTS_OS_LINUX_SYSCALL32_getrandom) || defined(HDEFAULTS_OS_LINUX_SYSCALL64_getrandom) || defined(HDEFAULTS_OS_FREEBSD_SYSCALL_getrandom)
#define HSM_TEST_RNG_SUPPORTED 1
#if defined(HDEFAULTS_OS_LINUX_SYSCALL32_getrandom)
#define HSM_TEST_GETRANDOM_NUMBER HDEFAULTS_OS_LINUX_SYSCALL32_getrandom
#elif defined(HDEFAULTS_OS_LINUX_SYSCALL64_getrandom)
#define HSM_TEST_GETRANDOM_NUMBER HDEFAULTS_OS_LINUX_SYSCALL64_getrandom
#else
#define HSM_TEST_GETRANDOM_NUMBER HDEFAULTS_OS_FREEBSD_SYSCALL_getrandom
#endif
#else
#define HSM_TEST_RNG_SUPPORTED 0
#endif

#if HSM_TEST_RNG_SUPPORTED
static const hdefaults_api_table_t *g_hsm_saved_api=NULL;

static intptr_t hsm_test_rng_usercall(uintptr_t number,...)
{
    va_list va;
    va_start(va,number);
    intptr_t ret_value=0;
    if(number==HSM_TEST_GETRANDOM_NUMBER)
    {
        intptr_t *ret=(intptr_t *)va_arg(va,intptr_t *);
        if(ret!=NULL) *ret=-1;
    }
    else if(number==HDEFAULTS_USERCALL_NUMBER_TICK)
    {
        hdefaults_tick_t *ret=(hdefaults_tick_t *)va_arg(va,hdefaults_tick_t *);
        if(ret!=NULL) *ret=g_hsm_saved_api->tick_get();
    }
    else if(number==HDEFAULTS_USERCALL_NUMBER_MALLOC)
    {
        void **ret=(void **)va_arg(va,void **);
        size_t nBytes=va_arg(va,size_t);
        void *usr=va_arg(va,void *);
        if(ret!=NULL) *ret=g_hsm_saved_api->mem_alloc(nBytes,usr);
    }
    else if(number==HDEFAULTS_USERCALL_NUMBER_FREE)
    {
        int *ret=(int *)va_arg(va,int *);
        void *ptr=va_arg(va,void *);
        void *usr=va_arg(va,void *);
        g_hsm_saved_api->mem_free(ptr,usr);
        if(ret!=NULL) *ret=0;
    }
    else if(number==HDEFAULTS_USERCALL_NUMBER_GLOCK)
    {
        int *ret=(int *)va_arg(va,int *);
        void *usr=va_arg(va,void *);
        g_hsm_saved_api->mutex_lock(usr);
        if(ret!=NULL) *ret=0;
    }
    else if(number==HDEFAULTS_USERCALL_NUMBER_GUNLOCK)
    {
        int *ret=(int *)va_arg(va,int *);
        void *usr=va_arg(va,void *);
        g_hsm_saved_api->mutex_unlock(usr);
        if(ret!=NULL) *ret=0;
    }
    else if(number==HDEFAULTS_USERCALL_NUMBER_SYMBOL_FIND)
    {
        void **ret=(void **)va_arg(va,void **);
        const char *symbol_name=va_arg(va,const char *);
        if(ret!=NULL) *ret=g_hsm_saved_api->symbol_find(symbol_name);
    }
    va_end(va);
    return ret_value;
}

static void hsm_test_rng_fail_begin(void)
{
    static hdefaults_api_table_t table;
    g_hsm_saved_api=hdefaults_get_api_table();
    table=*g_hsm_saved_api;
    table.usercall=hsm_test_rng_usercall;
    hdefaults_set_api_table(&table);
}

static void hsm_test_rng_fail_end(void)
{
    if(g_hsm_saved_api!=NULL)
    {
        hdefaults_set_api_table(g_hsm_saved_api);
        g_hsm_saved_api=NULL;
    }
}
#endif

static bool test_rng_failure_handling()
{
#if HSM_TEST_RNG_SUPPORTED
    Env env;
    CHECK(env_init(&env,false));
    const hhsm_mechanism_t mldsa_allowed[1]={HHSM_MECH_ML_DSA};
    const hhsm_mechanism_t falcon_allowed[1]={HHSM_MECH_FALCON};
    const hhsm_mechanism_t lms_allowed[1]={HHSM_MECH_LMS};
    const hhsm_mechanism_t mlkem_allowed[1]={HHSM_MECH_ML_KEM};
    hhsm_mechanism_params_t gp;
    hhsm_mechanism_params_init(&gp);
    gp.mechanism=HHSM_MECH_ML_DSA;
    gp.variant=HHSM_MLDSA_44;
    hhsm_object_t *mldsa_priv=NULL,*mldsa_pub=NULL;
    CHECK(generate_key(&env,HHSM_OBJECT_CLASS_PRIVATE_KEY,HHSM_MECH_ML_DSA,HHSM_OBJECT_USAGE_SIGN,
            mldsa_allowed,1U,"RngMlDsa",&gp,&mldsa_priv));
    CHECK(export_public_import(&env,mldsa_priv,HHSM_MECH_ML_DSA,HHSM_OBJECT_USAGE_VERIFY,
            mldsa_allowed,1U,"RngMlDsaPub",&gp,&mldsa_pub));
    const uint8_t msg[]="rng failure test message";
    uint8_t sig[HMLDSA44_SIGNATURE_BYTES];
    size_t sig_len=0U;
    hhsm_mechanism_params_t sp;
    hhsm_mechanism_params_init(&sp);
    sp.mechanism=HHSM_MECH_ML_DSA;
    sp.variant=HHSM_MLDSA_44;
    /* 随机密钥生成失败清零且不创建对象 */
    hhsm_object_t *fail_key=NULL;
    hsm_test_rng_fail_begin();
    bool kerr=generate_key(&env,HHSM_OBJECT_CLASS_PRIVATE_KEY,HHSM_MECH_ML_DSA,HHSM_OBJECT_USAGE_SIGN,
            mldsa_allowed,1U,"RngFailMlDsa",&gp,&fail_key);
    hsm_test_rng_fail_end();
    CHECK(!kerr && fail_key==NULL);
    /* ML-DSA随机签名失败清零 */
    memset(sig,0xAA,sizeof(sig));
    hsm_test_rng_fail_begin();
    hhsm_error_t serr=sign_data(mldsa_priv,&sp,msg,sizeof(msg)-1U,sig,sizeof(sig),&sig_len);
    hsm_test_rng_fail_end();
    CHECK(serr==HHSM_ERR_INTERNAL && sig_len==0U && is_all_zero(sig,sizeof(sig)));
    /* Falcon随机签名失败清零 */
    hhsm_mechanism_params_init(&gp);
    gp.mechanism=HHSM_MECH_FALCON;
    gp.variant=HHSM_FALCON_512;
    hhsm_object_t *falcon_priv=NULL;
    CHECK(generate_key(&env,HHSM_OBJECT_CLASS_PRIVATE_KEY,HHSM_MECH_FALCON,HHSM_OBJECT_USAGE_SIGN,
            falcon_allowed,1U,"RngFalcon",&gp,&falcon_priv));
    hhsm_mechanism_params_init(&sp);
    sp.mechanism=HHSM_MECH_FALCON;
    sp.variant=HHSM_FALCON_512;
    uint8_t falcon_sig[HFALCON_512_SIGNATURE_BYTES];
    memset(falcon_sig,0xAA,sizeof(falcon_sig));
    hsm_test_rng_fail_begin();
    serr=sign_data(falcon_priv,&sp,msg,sizeof(msg)-1U,falcon_sig,sizeof(falcon_sig),&sig_len);
    hsm_test_rng_fail_end();
    CHECK(serr==HHSM_ERR_INTERNAL && sig_len==0U && is_all_zero(falcon_sig,sizeof(falcon_sig)));
    /* ML-KEM随机封装失败清零 */
    hhsm_mechanism_params_init(&gp);
    gp.mechanism=HHSM_MECH_ML_KEM;
    gp.variant=HHSM_MLKEM_512;
    hhsm_object_t *kem_priv=NULL,*kem_pub=NULL;
    CHECK(generate_key(&env,HHSM_OBJECT_CLASS_PRIVATE_KEY,HHSM_MECH_ML_KEM,HHSM_OBJECT_USAGE_DECRYPT,
            mlkem_allowed,1U,"RngKem",&gp,&kem_priv));
    CHECK(export_public_import(&env,kem_priv,HHSM_MECH_ML_KEM,HHSM_OBJECT_USAGE_ENCRYPT,
            mlkem_allowed,1U,"RngKemPub",&gp,&kem_pub));
    uint8_t ct[HMLKEM512_CIPHERTEXT_BYTES],ss[32];
    size_t ct_len=0U,ss_len=0U;
    memset(ct,0xAA,sizeof(ct));
    memset(ss,0xAA,sizeof(ss));
    hsm_test_rng_fail_begin();
    serr=kem_encaps(kem_pub,HHSM_MECH_ML_KEM,HHSM_MLKEM_512,NULL,0U,ct,sizeof(ct),&ct_len,ss,sizeof(ss),&ss_len);
    hsm_test_rng_fail_end();
    CHECK(serr==HHSM_ERR_INTERNAL && ct_len==0U && ss_len==0U);
    CHECK(is_all_zero(ct,sizeof(ct)) && is_all_zero(ss,sizeof(ss)));
    /* LMS随机签名失败不推进状态 */
    hhsm_mechanism_params_t lmsgp;
    make_lms_params(&lmsgp,HLMS_LMS_TYPE_SHA256_M32_H5,HLMS_LMOTS_TYPE_SHA256_N32_W4);
    hhsm_object_t *lms_priv=NULL;
    CHECK(generate_key(&env,HHSM_OBJECT_CLASS_PRIVATE_KEY,HHSM_MECH_LMS,HHSM_OBJECT_USAGE_SIGN,
            lms_allowed,1U,"RngLms",&lmsgp,&lms_priv));
    std::vector<uint8_t> lms_sig(4096);
    size_t lms_len=0U;
    memset(lms_sig.data(),0xAA,lms_sig.size());
    hsm_test_rng_fail_begin();
    serr=stateful_sign(lms_priv,&lmsgp,msg,sizeof(msg)-1U,lms_sig.data(),lms_sig.size(),&lms_len,true);
    hsm_test_rng_fail_end();
    CHECK(serr==HHSM_ERR_INTERNAL && lms_len==0U && is_all_zero(lms_sig.data(),lms_sig.size()));
    hhsm_stateful_signature_info_t info;
    CHECK(hhsm_object_stateful_signature_info(lms_priv,&info)==HHSM_OK);
    CHECK(info.leaf_index==0U && info.state_generation==0U && !info.failed);
    /* 恢复随机数后仍从叶0签名成功 */
    CHECK(stateful_sign(lms_priv,&lmsgp,msg,sizeof(msg)-1U,lms_sig.data(),lms_sig.size(),&lms_len,true)==HHSM_OK);
    CHECK(hhsm_object_stateful_signature_info(lms_priv,&info)==HHSM_OK);
    CHECK(info.leaf_index==1U && info.state_generation==1U);
    CHECK(close_object(lms_priv));
    CHECK(close_object(kem_pub));
    CHECK(close_object(kem_priv));
    CHECK(close_object(falcon_priv));
    CHECK(close_object(mldsa_pub));
    CHECK(close_object(mldsa_priv));
    CHECK(env_destroy(&env));
#else
    (void)0;
#endif
    return true;
}

static bool test_rng_salt_failure_closed()
{
#if HSM_TEST_RNG_SUPPORTED
    hhsm_runtime_config_t runtime;
    hhsm_runtime_config_init(&runtime);
    hhsm_context_t *context=NULL;
    CHECK(hhsm_context_create(&runtime,&context)==HHSM_OK);
    hhsm_soft_config_t cfg;
    hhsm_soft_config_init(&cfg);
    cfg.pin_hash_iterations=100U;
    hhsm_provider_t *provider=NULL;
    CHECK(hhsm_soft_provider_create(context,&cfg,&provider)==HHSM_OK);
    const uint8_t so_pin[]={'S','O','P','I','N','1'};
    const uint8_t so_pin_new[]={'S','O','P','I','N','2'};
    const uint8_t user_pin[]={'U','S','E','R','1'};
    const uint8_t user_pin_new[]={'U','S','E','R','2'};
    const uint8_t wrong_pin[]={'W','R','O','N','G','1'};
    hsm_test_rng_fail_begin();
    hhsm_error_t err=hhsm_token_init(provider,0U,so_pin,sizeof(so_pin),"SaltTok");
    hsm_test_rng_fail_end();
    CHECK(err==HHSM_ERR_INTERNAL);
    hhsm_token_info_t info;
    CHECK(hhsm_token_get_info(provider,0U,&info)==HHSM_ERR_TOKEN_NOT_INITIALIZED);
    CHECK(hhsm_token_init(provider,0U,so_pin,sizeof(so_pin),"SaltTok")==HHSM_OK);
    hhsm_session_open_params_t op;
    hhsm_session_open_params_init(&op);
    op.slot_id=0U;
    op.flags=HHSM_SESSION_FLAG_READ_WRITE;
    hhsm_session_t *session=NULL;
    CHECK(hhsm_session_open(provider,&op,&session)==HHSM_OK);
    CHECK(hhsm_session_login(session,HHSM_ROLE_SO,so_pin,sizeof(so_pin))==HHSM_OK);
    hsm_test_rng_fail_begin();
    err=hhsm_user_pin_set(session,user_pin,sizeof(user_pin));
    hsm_test_rng_fail_end();
    CHECK(err==HHSM_ERR_INTERNAL);
    CHECK(hhsm_token_get_info(provider,0U,&info)==HHSM_OK);
    CHECK((info.flags&HHSM_TOKEN_FLAG_USER_PIN_INITIALIZED)==0U);
    CHECK(hhsm_user_pin_set(session,user_pin,sizeof(user_pin))==HHSM_OK);
    /* SO改PIN RNG失败：不校验/不修改计数。 */
    hsm_test_rng_fail_begin();
    err=hhsm_so_pin_change(session,wrong_pin,sizeof(wrong_pin),so_pin_new,sizeof(so_pin_new));
    hsm_test_rng_fail_end();
    CHECK(err==HHSM_ERR_INTERNAL);
    CHECK(hhsm_token_get_info(provider,0U,&info)==HHSM_OK);
    CHECK(info.so_pin_retries_left==5U);
    hsm_test_rng_fail_begin();
    err=hhsm_so_pin_change(session,so_pin,sizeof(so_pin),so_pin_new,sizeof(so_pin_new));
    hsm_test_rng_fail_end();
    CHECK(err==HHSM_ERR_INTERNAL);
    CHECK(hhsm_session_logout(session)==HHSM_OK);
    CHECK(hhsm_session_login(session,HHSM_ROLE_SO,so_pin,sizeof(so_pin))==HHSM_OK);
    CHECK(hhsm_session_logout(session)==HHSM_OK);
    /* User改PIN RNG失败：不校验/不修改计数。 */
    CHECK(hhsm_session_login(session,HHSM_ROLE_USER,user_pin,sizeof(user_pin))==HHSM_OK);
    hsm_test_rng_fail_begin();
    err=hhsm_user_pin_change(session,wrong_pin,sizeof(wrong_pin),user_pin_new,sizeof(user_pin_new));
    hsm_test_rng_fail_end();
    CHECK(err==HHSM_ERR_INTERNAL);
    CHECK(hhsm_token_get_info(provider,0U,&info)==HHSM_OK);
    CHECK(info.user_pin_retries_left==5U);
    hsm_test_rng_fail_begin();
    err=hhsm_user_pin_change(session,user_pin,sizeof(user_pin),user_pin_new,sizeof(user_pin_new));
    hsm_test_rng_fail_end();
    CHECK(err==HHSM_ERR_INTERNAL);
    CHECK(hhsm_session_logout(session)==HHSM_OK);
    CHECK(hhsm_session_login(session,HHSM_ROLE_USER,user_pin,sizeof(user_pin))==HHSM_OK);
    CHECK(hhsm_session_close(session)==HHSM_OK);
    CHECK(hhsm_context_unregister_provider(context,provider)==HHSM_OK);
    hhsm_context_destroy(context);
#else
    (void)0;
#endif
    return true;
}

static const char kat_ml_dsa44_pk[]=
    "93CA0270D1CE6A764D068C1C93364CD8F5B6800652A0D5F8979C2726FE7FE46E2C1F6A56568C38C32151DF9E63CB2E4264E45424148CDC"
    "35CBB25CC6093DF6B3C7EBF8ED26BB142A6A87E1299BF9D4BD19360E7754E073407A6240A7475D5BAA2AFC8C8E5C54DBB62951ACF01A35"
    "186CEF484389878369C36FB6D6A86B310E1B12FC02642BC1920D37FCB8A6C8C86A5118E320528C372DC91DA31DBB445E73B2A5EE4C372C"
    "614F5A8EFA8C8B21BAA51F439D0F278A8980C251151888FB64444086285876855695D676A1D1DCEE9CDBA2E8FD8CEEFC633CCCDB9937F5"
    "32C07F70D9734906FB123E9505FE85B10739F2F2888F28B5AF502D96D662C0AA5E05B0F0C7FD66E790A1564C9EB581D2884C5F944F1E15"
    "966045E29E062C2665B3A9C0C09DDE035D2194A4017F3A2670D45F852F58E23881258C2826095DEC23B6AA107D8AE62173E94303BB8027"
    "C3CE45BED2640D89383B0668CFD5D66C809592D2A5D563941C029AB12B51D6B1F5E0318BE8988A6689444621D4CD5CEA9BFE245A67821C"
    "4B44F82CF750F77AF4EF295458F2998E09A809FB4A2C9E83D351E04A9C3A1816C26CDEE7F798F8B489B45F74FA0C1F6242B8B6E60F8D0B"
    "1D1385BFA397B0D07A9636474E666712141FD6FD2EE63BD45FDE2C6C54FB595967204C34C5CB7A443EB156DB540E1EFAADE53234E462FC"
    "F8B4A1C0C07331D4B77C07C75775B8D504E87EB98D29E667B7609E97D64083695373BCA61764A97026D980C95D462F4379285771C6FB08"
    "7D487C44D365D6DC420FE0003244AEAB1A7D4AB729A2CB82A2D6DE2E0DAE68DCDE31E0F453619CA068BE0BC78D2347A2762331ABDA60AE"
    "FBB403EF00F1B799A458645647C1A0A867B051EA882BC01276A561102849753B645B1F37D234BA49F8BCC39AE90E0E6B54698333C72106"
    "C08B6E1EB202652530062AE088ABC6B9A5839D0F8F81829E5D326AAEE83BE86EC999E1A77AEE31056AA34DAFBE93617D2F436C1239E34B"
    "BCB0E61FE74EC745CA72B0563045DD9367BA9CDEB1E1784451FE221021EC5A2EDC48711891686E8CD6B26CC1A496EF0996B0CAC2F7D185"
    "49BE8977FB1D6A76427AD279E0208730A7E02110C944E954E303D4E4C1F0DD08A534416AE28AABC1A6CB290FD07C92F5A74E4B3C3AE4EE"
    "50AB964EC8894CFFFC876D99A0F6F651F130AD8A4180C85071452091E5E45E005E9074D865DD7258C6067DD7C681EE931CEBEE435550D5"
    "E26FC81F0088142E836A5B3B340D7D15070D3FBA1B3611796DB58607AE7B54FA062C6D544699452AD13BADC5FD8B5388BF3E4C308B28A4"
    "49911D7CF6B423A522B0333E3B96F639D3680289D31F0B0E7AF0F2B07EB5005D4117A14C3C88A0099B7983023027F326B2A1C9AF0C50DE"
    "612B7FB9E6EC43976378B741C9075B4D86171B79B3913C751A1557B5AB8E730946EC894092AADF6197F3BAFBF1F75A17E3A38060470DDE"
    "59510751C456513683B3CDF572C35E2E7ADAF68DE5064BFEA93042E420F66FF3CF2BA9C30B8DC3D13DBBEF44F7FC4E4B51C898B461304C"
    "0E9D2966F7D56972494680788634233B46181EB010340D25B346E20142CB5A6C804FB457AA6584FADD8D2928EB288B280D86A6ABBA6AC1"
    "3041B3677AFB44A6B293170A9DFF330E31C1835CFA9776F8CA7CC4CECA9D7A28D37ECB2102109D6DBA0564670424B1218719BBCEA0259E"
    "70A250F736D5E8EF54778B1EA4FEA6918EEF6EAE9A63455A692105B00505852ACC0E4D6B0C1CAD54B97652AF3D135C0ECE253FFC20E667"
    "A60803E8C26AFC584470FC7B73F2E6FEFEDD28B8349726D07238470017968552B6EA4708578FC073A63F09EE7AB8F9";
static const char kat_ml_dsa44_msg[]=
    "47330406AE79F3AF950B00514E0A1E1AD424C32AF59ECAB5AD151844F8B13CF3A328A3923775423F672F3737C0177FD104E4E35BF6340A"
    "EAC53B7BF1B85BDECC43C068CDDB22FEB87FB95F008990F12906D19FD67D7FB40BF57FB4362DC2F9C730C0C7B14085A2A3BB61DBAA4000"
    "6A7A71A8B3B2220E8D0B72A8537EC6B9195A649F01F30A63D2BA83C1E50B8A26B449FE7BEF461D5E6731B4D21512402665A06C65D1F44A"
    "69F561EFD110894041DD88BB93A52C5A86C036944B5C00C5C28B944B254C68AF6FDDA3A74ACDDE94FC7D11D3DBD4CBBAB1C6B9CE806427"
    "0C9DACBDAFA585BD52B163905F5FDD21408FB7F972699E717F3B39D1E39F1A12FF3C03856B0D6D4BF5F07A714D5406F482AA59E8926463"
    "0F2218CB1DF17BADCD22B0E4655460CB9978495ED678C08A4A582A4C916C3CC2E4A257E537A7E69553C6F332D79E5E1FCF3BC625554805"
    "67084F730386CF74C0558783C4743006609D9FA6DCE0C9D9BE5BB11C052D914A6767CB153E088335FAA2D3FBB15DBAD1EC41F3B79FB06D"
    "331E8D7B87BCC917935038E07F451C4853553F564913E76739E26DE61CC0E28247E61132865BD87451ECE6E318969D3FD25DB49922F754"
    "445014D75F301B037A3351761D84EEA507EE624E9D57387B10429E01203B16D4BE0495202C63C7D7A08A3D1B94A7E0DDD37DEFB0F7B658"
    "D971403A2707BB8DB84FE51DFD62C123F69E5904F531A9BB4B6AA6BCADF365B9DC01F7E24F5A6630A57F6FC54FF24B84902BE215B0925A"
    "D1538F948E38600D2714351048E6514ED9B40A974F02FD4BDFF8DE1DBA1A7AEFEC4ADE349E331B3A3CCF71C29BD14363ADE6FC8F9F7EA4"
    "AF872EC8A9729DDD98D7D0E18C49FF35D544A916F4B28579A7A251BA98B351BFCED72733D3095FE453C423471479E5B4687EAFE15F4D7C"
    "D7BB01D10856F0A1BC1FE45B72FD67B3852508637089407B78AAA8AB396F71A42949259A878E85EDB735AD888FF2905C14B81F520377C5"
    "FC56895F8E43A7D769A7744E035A7B6BA5780CDA36869604D838EC5311D91918774D8016F334FEF9926C331E94CBC94967C9F96B1BEE12"
    "7D6C7C948C3D39439DC60819CDA4E3349FE428C9490302806DC5298D5477DF21911A24F928D3E2215BB5362115388E72F51D704B3C802D"
    "A166A4676E5E95F9D3E81D525C16D8520F2F644A76A46925D43388234D4AC73EE4763BD27AE31286A62CDA8A3A0DC2FB186BBB127B64A3"
    "DC381F4A81E53C26AE73575F1E12F0BECB42E0AF1A81A1441EB56D5F73F93A9643954DC238AE556655465C2C7E2C786977DFB54D11A838"
    "2AFB57F8D64B916C0A9FD68B967C689D808FF25752AC9D9B178BB9F0E004DA6CCF2CC92BD62EE458AC9908C91A43032368C0B9277E7864"
    "F4262D27BBA43E061369F1CF9A9FD15D39B771CFB7A0C3C93F475E2FE717445D9FC669FC33689CC97C51A98DE4834A8297A7D16BDC172B"
    "5E23619057";
static const char kat_ml_dsa44_sig[]=
    "77B338CA663AE35D76DF3900F7E3E0F6302AB06C5B72AFB8566163BF4612C3106AB7D46BC11A13F921E548C5A601324B9BA653864406D0"
    "F2CEAF6202F95095B8A48D55EF7C11976A9EFD01B0E74E5CB6B075E1B99039A3AC3ED0D28E494B7BC45612A063003E484DA6B1E456C6CE"
    "C9067296FE340D17A4B84C677CB35544D7529083F2E6D8B3449750B09D639646B450BC362ABA7B47DCFF49312BD6357A1C892D354548FB"
    "150B64FE688DB9CE2A151A7F6FFB52C931DC1F7D9A0C5A917DC01D63890AC6C10E1E12CB132873D8840191FED88881F3E9A6BDCF321AA2"
    "279F511B5AF0D3804CF8CB2383E0CC9B16DEC714668C04F23F391611B19CE2C8592E8FABE99CC7E2F63DC06BA3CDDE4BADF9636A528AD5"
    "06ED8A1404BB171A9F8EB9ED775A4151C174EED851AE42EA9B4A084B37AF7A7EFFF45367F2567ECDF78CAF8591CB5E7B677769969BFB6E"
    "99C9BCDE3C07D5933B228CFA91447E2A311D7325A739739F03724F619DC6703D4986572B71F986F6D6F9FD83B141FAB7BA42753A884EF9"
    "94B873E2ED27A7B0598FA9025655C1EF3E3B657231A9A0C67BDA4B5184630EF0D1FBBF3C9B437B8803F5ACDA5982556BB2AF932BA24E1E"
    "4D2BF463FE1CAB2B3A0B9E85E05D5A2CD105B97C914226E6ED05C6F5C0BC8FDD1B4AA4DFA4F1C6D616C69665BE3F5E1F3D07AF0EB0F809"
    "C1BD24E9E5840F59891D023A53279D62BD1C6516FAC1F1F74454D990B735F5739CAEC184973DA840811F96BDE581A70D10D6F765C4774C"
    "92CBAA32E62F33FABD61C0655EF0DE937B31631C1C724032822DB82BEC58C98CBDB7E0785854B4F47744558787EA5117B38165A6EA6E13"
    "6D838F20BF410F92B3621CAFD15E6C796AB69C9CF25F0B6870E58EE95B48873A5BEEBFCACDB75CEC12BC0DCF05D1E1CB5C5D1E9A97C864"
    "5638F46C4D34959301181179C66DE3D6FD6ABFBC1DAE3C6FA56D936BB8FDD668309BE84D32CCED9DA179E2279914DB5677895B0FD06EFE"
    "858BDFD1A6BB6EDC3E5C84B37F3D2DF0FCA764071EB90F46B3E0DF14049594652807EB8C6444CAB07693F2063BF80515D517EF92D79F47"
    "93CB83C26B774095E8CDE0079ACB3C6148FC5492EADD604DBEA553982A2EB3150907578ADB87DAE18C8D722D14A4D9DF637CA4D1A5BFDE"
    "EA8C8B72B13A0757659CB05C1F403548239DBC664E40E03B79EC3FE6DB84FB65EC7CF309140A671C0B48EA55FDDD3B4C6C2A4D5076957C"
    "B6395EBC98EE71FDE16C8A02922A45E9E2D200F7250F1AA6169C8CB487A6A7AF0ED7AAAC1834C1DC91F9F31C1A81914C1C746151C051C0"
    "A95D3670B9A309CDAE064EB39CC59EA3FF6C1B0B914D08D0F42F8A20CBE792F188373E97E6EDF0F277722B57C24FC19A47AFFF1DC6A106"
    "B98EA20CCB6D1AF098FCC8F9F2A149E7099DB866A6A7DDF4E1FBF89718D40A10EDECFA8A366BD499CFDAE492140231EA2931BFD83B9554"
    "5CB04C32E7A99C67E8AEC5F6AD4889F439671BCB504C46F43766497AB0BC17F69176CC5926766492180A0A9BA3A2F94F76477442CA5D09"
    "6F5289458E3A1253B5B057AC73D95E66EEB18B5821A5B9DF760218057F9155EB255067C1113F177B5FA0A11218E76BBE9A4D0A4032DC52"
    "906FF93E993ECDC0FC39791B439CA9E620F5F3783EC07602443558CA95EFA85A228A4675FABF2931B62C8CA2F4A93B98082C99620DFFFD"
    "AA4C64D6DA98CDFBA34398904CA85E5136E33BC51148B0C9785EB3371D258AEA13FDF30CE39EFE4317091D1C421320A8FB9799D6B9F5C7"
    "0C6A2A9D2A1C37A013771CC26AD6991ED2AED3FEF91B8BCE3C9F2D0ACBF72BB448404E13BF568E44D04F92B52A9A845AA409C663624AB7"
    "81D5BF30829B9E6D4299A1C9D666F32D775876FA7E5E7D7198536E974A29C52B2DDB53C9E9347D91CB702300166DE676B4BF5F233660FC"
    "A8D968AE39059D977A329DAC98A56C53BD0BCD422607D8EB3B002C26A4FC8B1B286512127F83514A4740A7EB982559D5234D58FA1E6D99"
    "23CE83CF5C4E339C0251ECFBFC83520A1089D398607B4C79A17126E8430419304AD134D5CCDBACB39CAF426AAB981B0A50A679176E4ED6"
    "6163429D72E99366C0C36BA7EB35B12E07B1F87CEB7DDCE91E0FBBBE317DCBB8C5B4E2064943C7457814FB657CD429598B5F153FD75CD7"
    "6004CDFC8EDC9D43C793B51CF66780D6F96579AED5213A7DDBA49747E9C9777AABF3DD9E78C6C5EC03192C04E2687C2E7D322CE30282FB"
    "9B21F2BD18DF05E37770451A73D1A3A172FC0CB7815F492BD5CD9816BDD108CF780AD41E2BC60FCB37F2D6A931AC7EF230C5EF6209AFCA"
    "70EA73AE732264C2A09F662DBE5232D2FE5CE3D549D1DD7DE33973E16685A01A65A96CE046BC2CF5EDBEA7676B0222309F7EA1DE0B80A7"
    "9631B94BF26BB67FBEABB7816888F54EB01394F1A701F55200F9D505E66C7644EF449005516064970CE6CF041057E6FDA14B9B7B66B971"
    "1D6DAF47616FC72B209CB1C8DA57742E7C3071768ACAB4F60B4F46E91B8957E8369D9C2D23D3F71EE39B8824249B51EDFD0C6412D32B6B"
    "8A7FA592C6A4635DACB09E79CB3267B2681F4C94C552817281BC9EE10F640D752BF87DD0884BF60DC8FFF640270B2A6DAFFEC51BC2B3A1"
    "541F3F5FB4AEB83B6BE23AE28CCF279A644E95845419AB3399F66A0A05A7E800CD168374015F181F66497A36A7F7DD05365853E49ED44D"
    "450C7B02A698310789EF4089084A0FD1A83F3301F555AC834FE2C9FB35902B5184257C7533BC661C6555E9ABB04547A2E5EA67E40D15E2"
    "EC85C7BCE8520876F02D9748BC4104B05AAD9CCD939AF3923699DA6DBAFF4E12513446FB9A59577FAAB57D644E40A97887094C50329749"
    "267367A32EB229676090D43E5F14577DA153EF215B1CA487E1904BAE01B2FFC96073F030AFBF0CBACE9C731FE8879A6352E77B463254EC"
    "F036B28A6B45B952C731BBCBCFB33FE9BFDE742E05452C5A4C764F85C3C278C19D797AD828A036A7BC1ADE6D2EB5DEB7AD3A024BA45EDE"
    "2585A433FB04C76932018A9A989F2FCDAED73584C8F7AA0B6D0CD6C9A405347DC1F9DA38800273634CCF548455E6F6C7D6957948BB97E8"
    "5FE15EA6BA4A4B83E6E065C60AED49CE0734EB57E5BBE1D24108AA4E2220CBB3A3EDB73FAB3CE6295D7A347E00A1AEBBF03D4134C11843"
    "4F71A5847AA8E103ECA804DD7D2FD7A999F513B027246E567D27284CFF0025C9111146E09604A041970A0D7E914FF73D62BCA2AF61380C"
    "D4C6D54F65AC1522BFF06427FBC6F3F79EB21F22519EF9C3E7FA013B59638DA0A2AEAFEFF302050D15171F204E5E85AABEC7DEE0E3E406"
    "0A1D2B333D7F878BA3AFB3BFD5E0E9EEF501303E5152699FA7B4B9C1DEE5E9EC000000000000000000000000000000000000000B1C2E3D";
static const char kat_slhdsa_128s_pk[]=
    "166E1F49DEE0AFF91142040D8E780ACE0F2BBE20510AABAA6813D3D99C9F28F7";
static const char kat_slhdsa_128s_msg[]=
    "CC61B4ED8B3A8E80D5FA3929414F9A569F6B40470264D79D0F0C5FE690D575DB47E590FC20A28F572663A42D51AD676F58811491159A49"
    "5C5ED4901A92B5E479288AD6A9BFF3D7B4FD55E14CC136729F27F19B754F9E651E8E4FF0F8568DAD08AF6564C34C8F61F4F663307AB8D8"
    "AC4FCDE7A740BD94DE8C4E233820E8CE172DD09A246D863F86CF3259092D2AB441C770D9C66EBB7EA2D4D3EA03D35F934E00915A2FFA9F"
    "1D28935563BE6068B17652F797B436CFA8880094C48BAED3DC32F0B972DFA106395F240F9617437E37995E98D7AF9184087371FC3533FF"
    "4138296CA63D9702100F29A729383E42198435C8C3CDE6FD48D92E5174F0B030E0895C4ED930C8B4005C2B7FD5F86BB259E861AC661488"
    "9E86039D6FF1985E3C8EFF9F95EA982B7B319CDC4C6C6D00E54820E9D32C3F2F7F1E47E704ACFA50DDA997ECD6DEB4D243BC8EEB9593A7"
    "E66D074969427508D47BD57D49BDDCE70A1D3270F452DB082FB1625FDC01BA04FC6804C3EBB617824D9EEAC7DE0D6634A3988FA69A9010"
    "EB31F30080C5C3A7BE43B38BAFF27F8099C3CD01043D0DFB2F32272283BFFDB88817F7436C50DB4F4EA327D4DA3D985CC51C4FA4531828"
    "E2755F505B14114AE5188DC8484E459CE86820192D1F825B7F8E3C34CEA51646506045890938437068D0475735BD2799F9EBF4BA996888"
    "28FF68889F857A1B2D6FC2856FE73F87DD22BA82B54781C3082DC1AFE9D28609D5D02DC89015652AEB868ED9F9C5555AA8D4C640A33E58"
    "55C7F99E04B066A1BB49BC4AC542E85CA3625DC10E9D49BDA63272158B8ECFC5209570B0EDB9C888AD942C23B66C88CCBE5F5510685FED"
    "C678E758CD391335E76D72B74D0FA6BCF972C620FC63C2A4FF00AB29C0763C37D7E27F56AAB23A4FCD908FE55A6B8878E720CB4CA036D0"
    "46CF910A0888E1C67752CD22D6878DDDC4BF6757CCA991350A08330B87ED8F05FAB807E48776FAB6255D3876907591ABF2A7B8DCA53189"
    "4DB41881023E0723B0C95D98673380847C9B0C8856F7454D8B0B7212AB9D586292203A650CF396C3AEB330BCDE019C1D0452563508C3A9"
    "881924759901B5D7E0863B99035085D7D3D0154CFF7F5F7201A474C8827EDE9E2C238BEBE3C667D8FBB3AF1C50034091CDD5D413A7F0CD"
    "1405083C00DAB08B90A28C9C44E252ADA7E4BC3CCD94647A3EA44E790E0E812AC8676E3D906E4C9538804481CA41E5E046E4E395D2B835"
    "834298AB4C70E90CD42356DD29C398918B798EF50217A713E9F0BF621BE3A481A69131D622F9C6242D835C28DD2BD69FA8FFC739535FC6"
    "B419BBA51295168F314C3409FF63409052B3E255C8CCC0CE8E035479AA14F0B5AF919417B24B7907834B28E9ABBAD9F421A9DB2A080F57"
    "49306DF18C9C9ADB5935E0C3D95762392DDDEB642016F13B808FF113856E2695726AEC79EC7957F2E86B3FDAE73A68E6342F4A509E82C1"
    "36A95A6AE38F82469910C8FD413E9669782E8AE6E14C9B95EA728095CC07365D6FAB2A0F55F2857CCF4D8B767D25DB66CAFC5287FCF26D"
    "61B9AF5D690B5194258645221DA46165CAB586D84FAE544548DB8CE7612CBDA392C9CF71BBBC3A03A79C3ACAC36DB7F2B15D7F44A08436"
    "302A6B19A30FF9305F51098FD49713C349F9275D85DE7FB1617F9BE0928B0EAD219D67847F06342B0521184A75CE368E92EF0B534DA5D4"
    "98AFEB20D83AFE52789B7E5E0B25A5B3544D750259772E9D8157D5DFE403AA2B7FA98D29325B81A0077B907912508E6371D40EFE79257D"
    "25D81E7B59DA06CE081591AE9A891687634BEE27D79D07BBFDB1B0E5B30CBFBD2E431740BABECC8F2F522D81CD4E3F1456871BBD3653C1"
    "3C19D83A2669362135965EFDDA9D6D0F7F09257B98D9219437D71A1BD442561C2B1DB4AECA3DD5B4ABEB07A26185172E725C5D14527FDF"
    "F1C7A378FB1EE10C3D38C082F1CCE06CDC1D78FA77CBE837AFD238FCE17F8FDCAE0F818E371AF22DA563D28B9935EA676F3EDCA32F2DEE"
    "7256DA92EE4B866F0FC45AB7DB334FAAB9C1A828663E3F1241C18483518F533766EBB4DDE1D3B3D5CEC911CAAC77ABEBF28F6BF76694D9"
    "2734BC66A2215439218E062E871E413A25B80EBC406573CFA864A6D88BB0E23D9572D31F1CF96CE48A0A773D7B1F1091CA1A1CD9A4294C"
    "FA54D95F0E05DF4398CC824E97B00C554192B3E58D60C7A80773ABB7CE48AFC0E30A842C713AFE987097D7052427833D82E96489650C57"
    "7E804B990D9D4FDA70D2A7751AEE8F3EA61B19F2E4DF48F4A1804907A9B98167582572BCB0E019B1637BB74D18C803868A931E0ACD657C"
    "F13CFC7A274EB356281FBF3D1E741AD2C426E65860D084F01BA798BA00E1A1279644E7D682A53F97BBDC88D208E4AB1F4593FFABF4FCC0"
    "D8127F1F67E66E32B0F1C822CA935F65C4D1DA5521A8976F3B0F7E29329193EFB90E7B36E869117110FD316A7820BB9D6FC6913EE4B6CF"
    "5349678978587E30E15C40428531CE2B5610BF0BF0FCE0D6C588D6A86373EF30FC94AC0413C022311BEE2D4B4EE643741729052D15B264"
    "004D7A499B899A1F0FA78F29C9A5E6545B3ED4BD55FC2E510F235F43838296BF255E52EB681B6105D9432A799FF567D35AAC87C4D4D7C2"
    "5238E365FC8E736339202E1E30794001E202A895174E67347420EEB6E6BCB7EE448ECB2B6AFE63AE6E5B79E1D46A87C21193437BC21B50"
    "1D644D63603CE2BFB2020289B73B5195267E6BB1686CCC81D7802B99A56EB9F1CD45077DFF24E2191FC4E5AD564207EDAA39B234B4E996"
    "25E24D884256018398AF59CBBE29FCCED9B31F9AFF92AECF60C3819A2907694A99043079CEFE9539BAC3785C25A2CA6F4562B99EFE839B"
    "555B1B86D890BB46100B7E6E8998413192511E1D9AE70AEAE69B11566F1775C8078EC8BBFF91E658D85E60660F8965809BD2D113C68A29"
    "1E171B17BEE894A470728EF7EF19DD036465E5A8C4062105FE59FAEA1488E756FF7DE19802F54B3D802266871587BF7B86E659FB1D89A6"
    "FFB01D0D0A2514C7D6FAA37EAE9464EABD6002326B06D1230B641FFFDB5FE1FA7D2B75FDEDB3AC3FB38D6C593992249B86C2B8DD1707D2"
    "75AD0BC0B765C8544353DC11D22FEAAD763D1A3A3D7B7F2ECB1C84C730A235D68EFEA5E79A29EA59EDCBE8D8675E401F4EF25A12EE96D1"
    "1B95A5EAA1BFB51F2B2C446F134F38A0D15008D00F9614D4B5BD437D4FCD621BFE12F4203AFA3A62BEDA7EEC3C14FD63CB4228740A95E3"
    "0FB5DFE4DB2173FAAA19808411B304E2F9C51366F2A6CAB49A9965F04A777B9C8223A8241DF4FF7524CD25B6F0AF97C9BC8CA0F0A61806"
    "B7DAFDD9DB9798C7CFD07133A87DC06F9AB5B97EF95EA4B17475FD8911474B0EB6CB25E58D8EB52FA2C7835BA2230CC7459EE73BB4CED2"
    "DDBF8A6790C73A8E532B1356B444050E81F16E4CCC3B643BDC05C4C3A09A77210C8069EA9B10A69EEE93BFC0DEFF128C093F82B3D6DA52"
    "46AA25783766292212EBF155C6D00E4D04A445261F820F61543D2BEDC3AD631362473AF9E9144BE415B341CF3F534FB7F6022F16EA3C99"
    "80A40F8D824A3FD553BB31A91687054F33BA3063B902B370E1C0752C98001E450B5DC2FE38480614796C4483B0350F2C239B30342F48F7"
    "43A347D6885FB942973EE2DF26B428EA64EF5FACB04556B8B849D4E5DB985C27EB83762723ACF574261D89DA69EE58010976C89157347A"
    "B9CA6B837ED3DF5F21184CCD7FB531602C81B7E02BFF21243BC8A8C53AB97573B9022C5984D9772B074889FB8D2920A9CEB08107CBED7D"
    "E624EF5CF6FFE6A8AB14D9F6A05F0011AE8882CEA9E5451497BEA7ABE364894DAFA28C59968700AED5F26F41A1C0DF517A94E690189D20"
    "727E86E3F6ADBB9A1A557BB77FB07AA594199B6BCA58C49A7AB555677D7FDFC967223CD43C1C194941BCC7053C3B94A6E1116570E20443"
    "AF52C2FF10F7FD56E25BB8F214575CB7FA8A7D6F0D07165C7AC54C64D4613B8159369431F316A4C6B0C9CF1C99B55AF346E5C7AB635D7A"
    "4483B615B4BEAD20B27851A86E4BA39DC136E0CD874B9A12907A0A12F413B3D201A5DFD490D8DAA77E501BB7AB46D4FE59DADB5F355F1F"
    "235847EE8E652C71CD2FFCEE4349FC779D95162DA66FF3597E09703E65E1E3CFF0E829D008756FBEABF78BAA05C4DE6E973FBD43055008"
    "4D284F63FE24D86859DA02B321B893B75AD91C7DAEBC1BA9E2079416CE3BBED2A30AE164BFD049DA29A648C6AFA6E603AE0DF802D7F312"
    "2E8C0E3347FE010EA1A1B25A07BB42C553DBF371C1EBA8B7164F9318DDDD5F84FD129DA6842324CE9A67336F67BD3597C6EBD6615CF124"
    "CB3393576CCC9B76D51019173D5309B0293C4F62E6B7DC4B6EBB60B453B26F9D154FF0B0344D611DFD4DEA4BB22BF1F77A3E88D1FA0674"
    "BCE4C7A5CDEA99C4C05CCB422E4A84EFB20E49695A73C01213894B4D1872CB69577E3A3423006F6767A85E0CC53E7B42C857FB9D635EF2"
    "F718EBA53D52006C1E689081AA8D4C46AEABADC84D6AD9FDB9C79D4E849134FAD928C88169AE1B152FF5C9E5C2F842E016DB8DD15E381B"
    "BF9A545459673061E74E5379ED6D63213B7D0B00682A73520D20057FE679824E531535E58BEA9820305DF359150563E696C10653AC8B31"
    "F57FE03FF18861BFDBA7697F5053FAE342D1B78C991FF3334C128EE0A5542AB7D26689DF6F2D69D8BDF7134C4952767476675B7E635E98"
    "7F5E506C5B611FB6EEF4B3D2C7C8704B9E4F1BEB319E5283B96EEFFF5B431E6AA42E5250BACBB8F3A829B19ECD0BE46476C29E9CCE03C6"
    "D1AF0A381455C7DF9F9280DEAC2CE70E3DEBE9EEF870018EF18344C73BE3B0EA82DA7E37C808A4DD9721219F5BFD68A83EFE814CB986A0"
    "50E6D340B8325E00C132DBDB14D5250CBE38A37498C0E862323B77263BA4E3C65EEE545DD5C7DC810BB9E287BE2FA3206439263080E48F"
    "A444A80894B46ABAA4BA9A0BB8F58A45E568235928652C0B3AD02B91F6489D606AA649E81AAC44A465E247B4C96A744BF6306FCDE14E36"
    "EE2CC3B5D958D09CEB6E63762C418176543604A85E5358CEEFA9846192340CC4E0D38A6990017AA80D409B0D985A1ECF58C3A4DAA52F09"
    "799654B65301DEDD877CFBD14B11D939F910A9D768CCEE23A6FD853F6FBB88C0B11E9B42CAFA8B52E5A867FCBB011B559733606365E028"
    "14D81EB1DE53C385EE78B7D26766716C59740FB890E1C74258DCD903F5AA0177848502B33654FF629E3949C3FD59F82E9B280A64DD65AE"
    "178C5405DEB662BE373CB52C5F940C9464D9ED1E3EF854965EBA8F66B3E23D2DB0E597C0CAB8D84FBC77411894B8B3BD01DCEDA20B1593"
    "AE4D1FBEB7061F3679544AE412520E71517BF833D2A7A1B61C729586EA5C927895F7EACF3B095448F04AE8B94BD4255388C6493483AA8B"
    "981C5BC70B4E1080620E95B937A696379AB07CDE5E3FBD11E37DE4966BBEA00D4E2F906573A405C5CFA828775DB8A3371E3108D591F9BB"
    "2881CE6C1113DF298B86F371DADEB469A3860DD719683FE04F8FF875954A2701BF0A6E1ADD488BD2A7C290B73D08323094C652FD92B9C5"
    "979CABB49CE686EC1B3D30790D0E4830F6839F91DF00DB8C042CDEFC8165653139177D630D3E0F7238A29193C90C5E0F9048B862C3F2DD"
    "15FFB9F2AC58BE8EADD1F9856B1DD978AEE66383BD15DB45F6D837BA0F13362BBF839B3C86EDF5D6BB5FA66E0E0236474B58CB99EEB160"
    "B03B40DFA12F7AED543F0888A16524D17A7F52341DC61785D6796635FD6776334724006057677428F07D6D8594D8B0AE8056320F22F885"
    "B19C984715576A6AC1C59C615113A427AD8E752DA377B31D1D8FBEA068283BD0A87613057F14039D1E20E539B1F63F6C20BF5B4BF3A1FC"
    "C5A1175B19F5898BA6FE4E57917FC4E608D968CF9F3C553579A8B429F4CF3A1F000893C9661CDC05EEBF228FE76FE82049B32A8512A205"
    "586B7D78F5FB774AC88D35C779A00E9A325F7A72A495C1B2F19EAFA13F97C855C88234D8004F3C806164B750996186CFEBF2C14E676B87"
    "8D447EC7317BD8AF80DECF290070F98CF4ADE2DD2C220531B9D02A7AEE17A625F183A5D28D43E9633E90DA55CB1A57FA65E0D9F58C5C0A"
    "32160B0A1BDE173F5A349B43586B5F6DCDA26F3A37541C3DC4EB09912E72DAC035DB1031FB118CD279C72F7208DF4304F70F4CD04D92E6"
    "4248061BA7B0900789A6A3239B6F567D1972BCCC1D976444DF93BA2235FC816458768087782AFF8E45E5C6D64CBED6BE19454851B1EA5C"
    "C2D07E46A63FD6EC507CF0E2712E70C262C46DB77A5A34C2263AF9F9224CFE553AE8AEF73A8DC3FCFD5F210B0FE511B81267944F062545"
    "71C8B9D36A3BD34B718800C782E6822AF61374DCBFCBFC7CFAA435CC6EBE8655026B957A6483D770D91EEC088BE0B5EEDFD652D65B27B0"
    "06421D5741ACAD6A5E908CA738D5620049EAD00470D23F9952E5E279D91C17E1AAA46ADC64CDC140DD8FBE4725329BD058AF6FED3DD154"
    "701F822502EC8BFA1DD8B2D9D4A5BAAFB9D70DD5C5435F1C77E8CF04D339EF93837810971486984EB35401A642A9849F5D82A9DCD155CD"
    "81B796AC9B3B3E4E1F7FF4835845183262B4DF2B92C416B323830A4321596E8807D155B046E94D2EDFE7C6BDF5CD07A9A1A4024B595D9E"
    "D767DD95E8691E35E53CE95060EFB9D665FF3988319B7D90B96C7361573EAB71573145691C4E4D676818613A8686741D02FB41F6CBB5CF"
    "1CD0F9E435D0864E47776FD7D40CBCD1A6F6043D00B84E8A9EA144E8A58622E12F055225EEF5436CA5191A8910241662EBA0C718ACE4D5"
    "6EF6E7D9793D2C67610080FCEA6EA7726D0FB121D6264572771B82140CE723612BF0C0CD6062531EC7EF40CE829C31E4FFADAE3C0D0FC6"
    "2FC4483CCC5BF456A2CF02981C52A7201C4BBF319C5609BAB4E8DD086389F364C30C1374807F9FDDF98C96D83D5019C10811382F72D3D2"
    "4339C9BB6C39EDE339A840E93514AF31557B31046F9942846F5416F547C29BA5AD422824B1D41A0EFDFB301BC1C06ED8FE58FBCB178014"
    "6C5D7B908648EBDF69C302A9A3EDAE89514648858405A0FFFFDA5FE0262C5FA757E616D33B256157827F35BBC1C04938DF7E272ABED7FB"
    "8230B6B5E79F6D5F9F7FC36AEC258D077870075C7F88D1B5B5C2FE4E85CBDE6BC1D33C60429ED15EDFFEBE8D76750B362E03F3082A99CE"
    "BE91F854B9FE4D5D5D0C3AE0F85CBB0B6C7932F64D4663AD097CFD9CE328EAA6A1CB981C4D0A4A91D64C04F0247F8734CAE61BF2D03A99"
    "57AE465E048F23AA62FC5E5F809086F1886B0330E79E11F468808DC08D8AE604004C29A33F92B6940633A30118E708C18B74A6D9D53BE6"
    "805185F1BA232ADD05FE7646885112662F45D86CCD1F637A593BB1EB6B90E47B47D57BB5A5C1FB6C7301C2659240437276DF37BE5083BB"
    "FC072BB3B6909EDFC8630987CCC48945660329EF891B6BA50CF141894A584884CEA23F3FEB28FF96638ADDD0384D35B400298F06D5515D"
    "3B4616DBB5260169A53441D40278896FF60AFF41E656B1BCE8A7688BB4FE7CC6A3A4B7C85A1E0995A4713482F535DD1C8BDE8E839CF502"
    "F30F71F9BFBCA6DBDAB6370AE094154D848D9C36E949C12EE16624318FD833FEAD844CDEA8A29731DB5A7E4423174441BD6D66B69AA387"
    "3FEE1A9C56ED813659FA5A2124D6D2BBEB4436DA7089AF487DBD12B3C5312D59CFA922B1638DDB68B5CB08F36C940154703298E4F37230"
    "629F7D293156370161EEC7B6262A43ED84282A4CA1EC4EC6A7EE69EAC7931C2085CF4DF451110493026DF442333CF0BD5BFA2B0014F800"
    "B093CF3B36E93A6E5530FAF216E89EE7AF293F45A19CE295E224522536E84C1B78E6369339C12ED2470F9024C81F15108030144D2F70E6"
    "E62608FD64BC827EE555C3112BF81F18C4776FB58883099DE0880FA7B4CEA2DE8A122EB25185A542FD97132E66FF9E1F28E4E2F00EFAF8"
    "15D9598309FE7F15F9832A11CA1847FCA7677EAF8198E2F763920D27CAC826089BDC46FA4E2D0DC0AD19AB105E62302D4FAEAA161795D5"
    "5CD3A8B016BE2C2FA5948873FA4597AB527E954556F4B59F13A9CC54F96DBA910FD78B91F97F8B56F370A0C6FD75DAF9A4A818D1A8A5AC"
    "E865A12FA2151F9F465A86E9D53E3B536A4F3EEB03DC1A41424BE17498B31517F8ACCACD4DE9DB95DE737DE13FB725DA1840CCE6C09D58"
    "B232EF187DAAFE12C33CC5A1FA1954943736FF895C8F4D305BC88B72AB7751DD9AA7E321E120119467CF0C2E7013EE668AEB43389D3700"
    "9654D1398E3E65E1CF6B36B4E980DE807A6F9DC15C25A2029457CAD88C46BC134E906400629B8031282B31D172A7463062788AF5B18691"
    "FA5533D40F708E0D013CA85C2FB041F904644E47ED20F73569673A669A47F8BBAAC014425B9FE580701951C8A711AD6BC912D1EE6D3152"
    "0F978E74F4F0FE265304506DDD1C0B0CD652BB783F2F8EC4DE5C2A64C09AFD0C189E304D6776383BE85881566CEF0A962ED36CEB7949F0"
    "40E4F6EB2D2BE77ED45BBC5DE7B239DF433E34C2306F73BAC989564C3F6F58C97586E38647BA7670AB88F0CA26B993EC7A13DC4342BF77"
    "236B3DA5A39C9207C525E3177B9FB4F21F817781A792DEF76F2CF2DE47347DAC8D01823A39DAF8E72C3083A91E29C0DF595A11C1EE4C78"
    "A5A6767F9B83BF3748CE01403B7E0D4C314366CE2038856EEFC8769D7E7D4CAECD3D0148860B3B4DFB50BB2E8D188855F6D98E0D9D1AB5"
    "A6EEFD8AD7D1BA8704FD8F59C3D40426BF5103E8D6DE736C7A9F47580681493D2600D54CACCB8C50E42699A2F992279D4FDF1057DA41B6"
    "7C3AAA5563229EAE9E9F88EBEB725305D0A8DD2A8C5BAE16D00369F6B41FE9C512EC489FB29B352E0EB3F45110622B0645943041A054A3"
    "C4DA5DF19950AD6193F1984E1678999A00EA7E7E301F8974C19CBAA316B2DA5E6103C1384D9B1FAD8DE314DA8424C8C1E9AAE21CFFB5A6"
    "8513AA8DB9FE3A44A7CB1D73DE3A8245E3067D34D7A59C1E4E56B8DE5B5AA67CD4E2FBBB927F262AC2BABA77A3721E79C7053DC37B8A89"
    "81CE3D0CDF28FCFF6142C0E5FDB44A4B20C9F8BF60266A5C5A36E1DA5ABCE93CBAE0AF05DE9FF023811BE0E2FFCD555BA260F9ADB84569"
    "30D41CACD04C7E1B4225C0B3520FEDAB1A76B004CA573F7806062D5875FE0EFD6E32BEF28ABA66D486E5372178D45B88FBD6F8BCB5B39C"
    "EFC7A666372004007A463987AE98E882123266B86646061E6D3D4E5D76785536F5E156DB0CCC993A3E4B7E27974199D7584D7011EBA97D"
    "46A2B333D05A424CF86ED0C8476F41CF83445261E38DA9D2A00EA9A0C371C307BE28C61DDC50DE8CA02F0BD169E1A780F910E2D5F367A5"
    "0CBF8F83AEE7E37B043F3AAAEFEF3AE0651945C98999696224BD90833E7503416817B557BCB5F7D169B8A53ACB0665107C4F58D834D0BD"
    "C2174C39A6B94C33A97905B05400B72FBDF27999475B80AE5D6349CF721F7D47196CB50EEC73E94B03FF01BA7A63C85A4CC177557BE92A"
    "782639AD90044F33AA3480141D5A03F13548F58371D3A6E80BF44E1FA6CAB2C72D891012DDA931408670D561626FBDA86B6742084317B3"
    "88381756C245D6A38096E283DA036E597750389B255CDFFF61B693F54A4A48AAB1631380372182792295314062D1733C60B18C51EDC917"
    "9BB84E7744BEF839B1D745554D40CF0B04A125653CF8984DD9FA52EE83FC20EF06B153504225239F87D229D9AFAB6D8F4E358971DCD0C9"
    "EF08919D675D800BDBB0F400BBCF1E418D12023506E7A1DF7762B06E8FD7D1E4066D236E83B336A2BDD8117A8E22D040BDC56042C1D736"
    "137714519D003DE4EC2A83228B10DB06EE55C40C3CFB18F3C800B0AB74C3FC6829F9334A8AA18C66CA150C9282EBD0F06839233F290030"
    "47C19EF32A6607F9F9BD060D5C01443F1294ED0D6D42DA92BC2A17B26EBCB96E3755348EC9B32054D7824E6C15A7FA081BA7E0F8983785"
    "7B5068A64BBADE7C472A1CB556095FE7F28D8645F2BE2AFB6375D191EA04E48BECAC3DEDB0A6AEDA1D750D97110A6FD9AD92E5DC232431"
    "B93D194DF994FBF154C12EC0C6E20C79D86AA96A24786815B06E668DDC59A5B9AC7220FA2A7E1884879985FF26BBDE3F3A6E3E82DDD1A4"
    "DA3843CC1218838BD9C0547BA52247E816ED873BC852A0587C817F106833660E271743411295060BC262D79F7F375FBE4BD672E9ECF9BB"
    "1E7A5561182445EDB160D4B204E192BE89D6743584701AAEDE99A35655E5C7E3DA1C25D4D01EDC7FF7E648BA2D15F962A12C57B0CFD4D8"
    "434E267FF4A43DD4FA1B02C8FE4434EBE08643095CB468D45E8E47942ADFE2E5A31A6908BCFF63C30143FD23027387AA35573693B477F2"
    "AD56E37E58683E18F73E043C85EE6942171AF8814F62BFB7DCE6B0D243D621E9E0A05871FF167DBC82935FE2BA506E5A089A0DB49E5792"
    "06C8E295D524C0AB5620BE8DF34972DD25CE97D8E268879A72BBD493EE2D41A86D93A2E4DC3B4B535B75C76954C3292E9C893BF646C526"
    "A8ACBFD021771B211D8A13501D780E6660C4DE9E0910335943DC4BAF104BCCBBBDB11AF3439B1031F97ED79DAE06067A4C9986C20283D8"
    "C2A0026C31A815A0F527C15624F25B00E687E021E1D3D45CAF0EF4C4B140F47D14D60D4E438297121A60AB710AB6146E114AC7B68098AE"
    "D0EE46EEC8BA2F01A199CB0D39616C4BAD3E60B990A3C3A29ED6AEF4B2E28D48210F6FBB8E2FD572D4F04F34AC54EB1D06FDA944C9BABE"
    "3FAAD51E9D2D03F1F0CE7861247F724856822A734EE36D77BC74DCF8A4D25CC18334EF2DD786589D473F33A223115FFAFEA17BA18A3DF2"
    "2ED8ACA4F6CA4B3023709C73847971E9D224B4B140124523616AA744D4F5CC5DF7B8689FC0597C51F97F45E84773CAA14275716EE735AA"
    "97776DFD721C44B06958E4E74E1BB45F44929CE7EAAABD905FDDC389855F2541DE068353209D0EEDE06AF0A5D8D3A764CBFBD0932914B1"
    "1BCB8D9A8109251A59FEBCBAF57F805A1426C5FB9CC5881EFA5ECDAE9FB824FE99FC03D37AB234B2DC06B62EF6CE05317A9B89B727AEAD"
    "1E9E074DB5BC01210F2CB389FBB1FAF59EDDECAA4AE42725471389AFC1C850B223F8B4CE7050129F86509A551C1619BB295C5208D9D1A5"
    "D36C779DC85C8771AA81D09F146C2452F1E6C67BF0B7949DE5DBE6363273D282C20C21F2C242F865014052E9B9FCF5A1608FC5DA5C94B2"
    "F45F3AE0C1C289B2FD6B8A9B0A0E84E1B7C12210A2ACF3D7C69DA8BFE5703D0C5E172F77A3F9BA8811E3FFDC91C292492074361869F2C9"
    "24D6DDDA7B4A9B95FC481B5D9C58A555EDD98B036CD1C9B5A018F25B7A6D8528BCB3881CF9E794141550D1A64662AA3C7BEFA39E91AF7D"
    "ADF2D6C10F5EB0E5CEEE62BF4795214591781DB2EA7EBC8C6127510B603B748B7BFA1D3D3E780C31C73A5062D2C3D28E8650DE121D2A78"
    "CA30153A1B9077201E5035831A23A895708A3ADC6249ECA19C43E1828159C4C0FF1441E6D3E9966BA49D994F7360167009D137D7";
static const char kat_slhdsa_128s_sig[]=
    "E12DF98CF959391C9AC48CE533E891A587ACC944E550F11C63EFCD73F8FC7311C4EA7AE7C0F834ADAA72C4604011B7F53641AB9AAD898B"
    "B0F8431819C9B3481F0B0C2AF957F7BA9D2685A388D43B0B79FCCEF3DAB1ECE2393CBBC0BA68E3CEBD0C3428283B990D9D06BB65B4596E"
    "1233881CF63079E05F1050CD52B7917119A044629E8BDA55016AF51F7C538E5FAB13D98D3BA853B71D241883080FCBDCF7527B08E26C77"
    "BAEE8C4B53B69F9ED43A152603F22FB08D0455E6FD80B65419F60E38348015CC295039C9AAC508DB0828CDECB5EE4DC9B54DB50203EFCC"
    "7C298E3B6DACF3671B85FE55A63870444C3BCBB1EDDAF57D9D0FE4A2AA293B9ACFC05B5F8D7848AE2565A7427CB138E454BDC42B9671FE"
    "94D8A7293BD14D96E2682332A856CD307468DC2698F3A6E0AA41EEDFE85D9A81727171213C7C1B267EBA43C1D0E2D1C56145B11A4DA88C"
    "BE264FA2523A5D110AF3AD496C13F8DEEA9C253C5EFF966F0177ED2512BAE957F836E6470D082583D33B3E90721311430C34454F81C30D"
    "D52C0C459D4BB2518387D668E4326C2C2C755AA69173CA226DCEE453E99A09BB2F9C652AF8CCE667CD8676D354C3F83C1B21E3CF09B979"
    "800F64AE2650CA5E71FA7540938B94D20478CC75B57B6437E2D7FBA81B2B50332197AEF123F141B7312B8EFC1FE04728AEDE271D8C19FD"
    "5C4FBC91B126E4E17706D0345D39EB8901AF2DDBC50450DC015CDA8F75D0E2502FA30FA5F8D35858AF8A261A39C755363CADCE570272AA"
    "F98D1CF21693D04A848C58E34C79FC392F101CDE0ED4FC735511325339B4A4F78014968E0EC0935816F5E6E61E3561ECA703C2529785DB"
    "C35237AC0C5C84861A746BB7405DCAA053A93393EA04ED7C40B3CAC572ACFA74E45B482BE80CA31D94D66941A7DB9CDA9AD05D1250F609"
    "8B1CCDEC0233967F60ED1D0DA82F03C2712035E4109C1C927C0854B173E73125AEFE90347A2B7C7173A5A63C49E2C9DB0B3E5627A494A0"
    "89420AC10CB09A88B208305FF3FB87D755BCF79247202D4F7518AF3D10063DFA19E070C8E421DE3C0B0FA82C2C5844A085593629BF0411"
    "7E9D799DC07CFF6542A3552DDF91EBE7228601F10D5BFF3C5D21DA1F7D2D5B68393C1151B5EE5FB159CAA643DA0699BDFE5684394DBC82"
    "3BD32086B51DA682C6E4D6BE089C254135997B28C3888601CC31ED93E49056AC4D46EF9E3A32CC0384D97C1547D38537319F31F5B9B308"
    "7FCA522303ED4A867DB16E3A1CB07A4E82ED604591AFBA4C62106B8298FFA9B8009D0233A166A1DFF833DFEDFB361B6ACCB375D77AFD04"
    "298EF763CEEEE1DA625C63B7E965E1A3726FBF790D316A8DC1EEF45C84B9A188D0CAF26723016FD897CE261EDC6E5A7945592198D36541"
    "DF01B08EE4A021311B5580CDA123CA55446B268EBC817C77F7B3D8FEC87A7FDA7F2DDDFD3543C512451AB3835B9FE4FA422BA9450C329C"
    "8F5C322A2CA4889E94208C684254A4D6C0473478C7B421D3713D2FFC354ECF09429508A738200D0A601346EA7B161AFD023B997C04E404"
    "9355EF1B53834E9FFC00299F867688CB6CB32E59372975E2A08C820FB64C4B272A8A2C0EC3861A98A9E3552EB76794344C62984EDE4716"
    "872F22F51C6905BD67167FBC35661988A58ABF94EBC6DBBB9C3DBDF33DA8137484B2144628D9E20830963EB8494576E39D91AD6EC85348"
    "265AAEFF593B88741508E17CEA2D185ED3887067D89FE51A3407E1476C2EFF4A9FD930F990B92F30244E56C7DB52DD2780E2DF07F09296"
    "71B9DCB225729C6090516045D7D5451D009BDD86F5A047BD53307D819B41026BFF68E255025290670A6E8E7641D732B61209178BDF27E4"
    "231A7E61139EE32624923444A022170E6D5ADE50FAAB2347FEE6EFF826D1DE6161FA45368BAFEF9B0D0431424D00C610DDA345B45C9955"
    "D55A2512FBCC70DD04EC68ABB6DE70DD55B2B5DBC4CC2617EDA9C2874ED49713393EE00E7A1C9509E36A2806CD9B52ABEC2EAF5DDCAB1F"
    "8BF86E61836C302712F5A5F7583F3DE2291FA5677409613735E659F9DE44318CC0BD355EFF49121BDE32895A55376EE0FD37B95B71BFE5"
    "DE144F18B802F87D09AEFF8DC5EDB0CA30A5E36503F2B8E3A6CDC65ACAEB4E20B35D09E0A6A7806DE05564CCF9FD414F5C539F5FCD154D"
    "50377B290395F476D7CF46CBA331C9140233FCB4CA6B6F530660E06803A24159787246DBE109A5E280F47CDF71500607C304D022258647"
    "48DFB6F9D1B1923EAE666B32587D0AECB4BD78D6A4E5A953129BDCCF2E646B4231375D46D3888B02A4D058D24548980E1F176ACC5B7BA6"
    "EC424B82EC159D64890E72B5D81E721124604A98F0ECAC7C8166D69EE6B0032CBCAFC8795215624A317FAF4C2E511B54BF91541B01189A"
    "6B8854FAEBE9474F1A30DAF35A366BF0F600B48A3F467065C501F81BDE6D7ECC91E3CD72B902AC9BF110E5955DAAD6393C85DDE13F53AA"
    "0DDEF71CC43814711C42DC0C7290C025B9E6E8BAEC3A1ABE5C482F6422C7547F79701268F26BC4DD4E4FEEC21C705B12B89217FCB4C8B2"
    "784B9B62AFC83B1F6D0FB62CB7FFE51E5ED5DCF3986B7DE8DCD30487F334CA65AC9C67174076121E9264473ABA9C53EE015F347A0D0AB1"
    "E40D1959DEAAB5E6A490AA1984C1E2E5AA3DFA45C23DD538272E3A312D68DEC886973716D2E2E123D55CFE1182EDEEA009639170878F30"
    "68F8CACA896FC5A43FA46E409282056E9DD39758C1D0EA36CBFA059E544952D2410A47E82F9FE631DF37F2D5F07182FC96C31FE5A5C553"
    "2C3EA32F7378AD9AACDD32598E3861931DF983F7EF20EE289918E8903A0DDB53716969BFCB5D5E137FEE6BA6B0CC2E8648AC9A430173E9"
    "749A494F9AF61309230010C9CC3C8C5815C38DC6135CF3FFDB62689E74DF1E37BD149E5CB2BE21DF8680E6A3496780905D630F13CA7109"
    "777F9833EADD20635AC8D81F2753C9179780D72DE42E9376C52532C771ACB146F648CD9891A82702C7B0EC8C32F1F408F8028F0C39B41C"
    "2D8F813C61A4259F71D61E254325218D1B5EB16FB262A965F4AD3DF9FE784029C0ECA9225F2BAA8B04A7A296ACECF3D8035EF104E5028C"
    "53A97E2E1E8477F24AA4F5A018F0B259AE0441DA93D5FF88078F5AC23AC8A3A6851A4B10A5217422EFBADC24162DE9A51E5E5C4BA346D3"
    "7ED4414AA8D8DCED41C805F619D18A5773A554FEFAEB5095915C8CEB31E8CC15622DBC65824F2BE380C08C76E13EE4BB9CB8B4BBCDA9BC"
    "41BF96997B780862BF6ABB60BF6E858DC2B80AC4EBA3CE527C442BCA7282A3A19E397F333C7290D6719E5702162A03D75DB0059C4724FE"
    "62D93A7D4AAC87755E51BC82F3424E1946FEA3212A96878DDF3B23B649A5A23BD6747CD4A4146DBBA6145654308919D35E9B7F89429FE1"
    "B7CD35B09C41321A6FD8D7C6B7DDE7B7D2D559F5612216340350106941E19EC159E021E733E0BCF586E09786274B9192FADB4FA7C66DCD"
    "61CBB5F10532B00B2AAFF64DD43BB43FAC2BC9D497C06973D4AE69ABF9AB10819125B05142F0B656FA3FEC03F95B82D87CF97E9B527FA1"
    "28AB25E68B5B1BA3000C8DB4A51F00DEF16D2A79E2D73DED44F08A42EA19D4AFFB06E05E827FCEE7124001E66477CF18F6DC8B359C1BC5"
    "4FF33ACC9DA1F99D463B2ACA55F6D6B4663B2E9B85E33051FA2407D1F116BB0EE20F8EAFADC11E5908EA45AED849A79D83B0D30604CBD9"
    "FEA4EE0EC1229076B84D09DEA2EFA9F6AEDF2F22B24E619A28E7CBD36A731049FB05A573E1DADA9A6A91C8173A8F2A2A56C0E9DF7A65A1"
    "56686350106A5C18F4C97494846C74492A3836756EE49DE5FE5D1D7C230A91498383A59EA638DF1FA713264B10735A4C4DAD61B6F2A53F"
    "6E30C7B43A43D7A6B202362F31C5848936EECEA460D44E6B140B4D285DF0160CBDBF41CBDD6605E14251F6DBC7EA79569DF8D1C028B5FC"
    "E68335A980294C32C1A3E483EFA420527EC6F3074F4C29163B211654315AFE29E73E353CAB7323EAA2718AC2F28B6B00E604B0F94760BF"
    "BDBA84313AFA079A3B7641EE05C6A9A068076A3E375DE9A8091D9F9C0CEC6693E748A1E42447F89643C52219AF4D74AD6A75E932692DF2"
    "1D1039FFD79ADCA3D7DC064C41F7DE46E391E408A9A856332FCEF92EB61828BD7F398CB7DEF601E09E9ACCE1941E26E67117D0F2A8BB8E"
    "9C02D8EF967379571B647E2024A0297F7B4905037ABE4FEB349FA3C8FC8604BCA7DAA61E0DD19E06D0A7EC35443536879973AF2C610E42"
    "BE0A6D285BC6B9D0148E3F04667E57E67052E5A3E0C2F283D046587E9BAF3CC7E798795760C0814441CC63F963008EAB056CE231E70B46"
    "18883DA337C70343638707ACB8D7BC00EECAB46EE7D8BC95721E54CF4A0F8A3DC1B387B2AA2B96C88D8726BF2013F358ACA11019C782CA"
    "E727FA9A5CC8103A844B8C4DF6D4C3E68D1A2242CBEDE182BE49DC4A8707B31B4B8AF6B72B4A76F980FB6172F75367AF13F28C2C0147B5"
    "479AC256E7FBAA2B99083C2B4FC31D5FDC07B92A275537B26CAE8D45676410C003D6188E89610645181B7AD8E5D6B37414FAA1F19E384F"
    "09DDAFE561518C35C3C39D51953B0E2306313F7E7317FAAE4A8CCD23BD56D39AE944BD106D2616AA11E73FBA703A81C30CABD9FDDA6A67"
    "A343704788FDEB824E8DE7E017E5129FD1CEAB272006DB9D8814DB08983FAC5AEB6C1385289AA79CAC693FF3A5E9A8524DC48F80810DE9"
    "C87A8A79594F66B42FFDA6D1BE5742D48533822241E9B5A1957FCCE7E29ACCAD57FA7DE59E913B1C22AF9734EC8C7EA5ECE497981A33F9"
    "5BE9E421AFBEEBAF9FA47E71D25C53414B911762CC52AEE19DA98AA36D3326499BC4A9239D93C35DB53441BF8722C20B8E37B2DD084FDF"
    "7FDC323655B2137D5083DC6A11B8B1867794F5ABF62D964B8631C5D735D212805AE157A96B8332218279310C26E40BA3EC57A4C0248B15"
    "35C3B9FF4367D5FE5DBF96FC0F334F552AAB06E705AA43D9CC9BDA8844025CAC1C200417972FF7A6CC31929C3A3F00F3E3858F9EE3CC66"
    "1881D805AB502CD6A274A50D0B0B4A1EB0B14CBE86426FA300C0CED4278E1ECFC593023437C412A2B674FC73F2325094C93F7862DFFD35"
    "0DA4341CCB66497F682D658C3D9DA7383D09242C3EAA895AD57CB351ACD0E5E5DF1077B5673D6A7225F4BF3C9DFA64698744B250FDFB04"
    "518B47C0CADC211B8861398ED6B25FE50101AA94A3ED23A40021E91E52A9A4E273FC9B754DFA65C12666380658C8F2F61AA75812318A04"
    "26D6A4823DE30B8975D765406371D1923A18B466E8C135D813708AEB5BCB781C3EFB1AD977851CCCE39D6AD37A9C197539A341E5CAB32D"
    "B7D265562FDCAE180CB6591587A4E42D92C8A8C2378466EF9A47470C6795D981DF5E0ACD1054498DBA0B1B78D9061750C43A52AA929746"
    "0B0BEC1BB7252DB3EDBD4B70ED27593C18D5A0DE037F2F2586EE57AB8C2A8071148A51AC38092D6F4D64454A3E2C16048962498BB52EEB"
    "9002BC2A0D99FCE16EB335D17E3C0573A3AAB6E35E4459423F49FA9BA91AB0DC4F4CDFE5F62C445C647BB082CFE4CB57284FB636302C49"
    "137EE5715A527A3575496C89F531DEFC8B9D85949FFCB31F1497EB4B54CC3A4B51873FB7A3CC23DD2E3DC453AD3173698928BBB447A569"
    "F5076E1B3ABAB99919C76099438EA8225566AC26AD59E7BF5BB676E8BE56B23318A0056F128893A4D83BFE94A876D37F16254299D41928"
    "50E934399EFA23BF11385A6F8D87220752E2D86405D75C6369001A5FE3A61D5823B543C412431556A4941077E70DDC4D3B130F2A937EBF"
    "3AF4D373A1701D87FAD56ACD8026AA407CBBBFE019FE13B8F68B8F165DEDB31264938E3996BF51BCC0491D40D6E1CF07554C62BA74568D"
    "010C620D000074C31FB2E7F7D71F035BB57D1BCBB62C32CB43AD02C53B1C327C3706FE553C1622FB7D275DC2BA307DA176A721E10D976A"
    "221F2A387DBE317D33F1D35EC88F8B4054EA15E9D965D8A51E7E97D64AA2EF7937F3B790DBC7B26C2D9DEA2A8F32A080118DDF16FBE49F"
    "A0BE77876E038D629014EC541A44CC062DA59656A948FBF0581738F2407ABB63A431ECE1AFD15FD9731FE7D140719E9D18C323522818E7"
    "4C2B2DBAC0EDF914E3D311449ED1490EB40DDBEE4AE06BE3EEC5F14F42A53F0C20E4191E1E0F2315EAFE0FC7CCC07CA91608CFD0A0D051"
    "EB75FE212FA719CFF3902664ECEDC099D37D4C8E42DEB39BE58059F25FE62871DE2E3B6D1B0BB627782A19EA6F99B145ACB3D0C77EE907"
    "C29C62BC9C2B227B9A4C3D766675C280DF62FC4F0676DF392D59F41943DE60D50C664D575EB6DDC2006051A50C94CD62C57987B5C69815"
    "4FDC22AA028DBA9133FCBC52A84F5E683BD2235DD361E59D239E1A4F12C8B5070A98106EA83CE85FF76F9ECD1EC0DCC22590A7D36088BF"
    "ACDC59D75BD2D3CDAC2C1637B3A2779296B1F1BB9AEAD8F96F4DA4D633BB07709537934FEEB2F7569FFBDA8D3F2799442B0947A4E23144"
    "9A621DD65B0191B991EE397F70E8450D6441A87E217D1E6327FB3299C42C1A80F8B32713A1DBA14AD4E366B8A314D4B4C8A85728700C8B"
    "A274A9347D940B502D5766F93999527491F5BE813A431A521A7B7208C764BA8BD34B68B90192C9E424F537356F1A65EB1D947EF55A6DCA"
    "103E04234A285046850CD5BAD08E644B792EED80DB40610F4C40FA906729AAD75D65A4CA43AA01AB5286AE14A0FA8307DF5BA6F74D8443"
    "4AEF0E2B266E46E1C66FFBD2AB6F6985329789BFEAD16809DBC9D2EA18E458852313BE6475A05EB5BAC0544A12DA304B3F62EEDAB22C65"
    "8ABC24A66C152BFAA155E63C7593E4CD587304B4729A13772012B269696EAFAAA260255836F1EAF82990FAC3888D4B8B126573B914C085"
    "72D5E2CAD51EA49B1DCA16C49BCF3EAF5DD3D14A1B3392062A1CCD4F2F53A0A5FC6574D8506462F4F1F9D8BA364002E1F95B84C7C3F5EB"
    "2AD83C4F302F97BAAD89B601162C28FA346978198522D26AB65913D7B0B80F663E19031C4F070730B35D04A1E9E7D1EE1BDC469C0B6C7B"
    "7E9DE4F0D412BDE5669D9DD1BE185502233BE5B4E7F0E120B3AF5EBE0F33B1E3A76FDF764FC9A3D68B506DEB40C19DECEFD869EF4E903E"
    "0C0C6DD98894B5C1CD544364DF477608077DEDBA1EAD2865D59F07528E1DE557FA16586B182E4EEF718A56BEAACC5CCD909CCF33EE5536"
    "DA9444DFABA3E7D0D48678DB93F4769F49DB4F4F972C7F793E336F5BDA18C852DC2F0B9CEBC8703D1BDBBE7DFFB6E16C418CECF5F3DFE9"
    "FCB442822CAFF128C6B4020AB2D0BE9EC012C73AF861F2E0907EFEC9674A8D0CCFBD2159A1BF976A2EE79E30A1DFA4548798E4E301F9A0"
    "50D2F4383E247E509DD4B84D0E96E7BC7CF87B356226FF0B8321E3B7E3A84F6ABAEDCEEE0C429251E83370AA422F08DD51C0A9DC8B2F99"
    "F4A46C685C1E0FC1C5537828646496853FBB9508AD7FA1586DCFF8B13CF090B1EE03FD362E87ED90E66E7CC82F6D2F37301E433C12EB63"
    "9DAAC6191A3596E73B8E7FDD238782863C6F20BE83BADEA6B8D89D7931A43DF44AE104E240CDC5F968ADA392030B5C611C5869530F6921"
    "73FACFE7F8BBD92001F33787BE6A7E883003A636DCC0AE1F789A63CD315625A7925970EAA3A13B891C5374F96E88D765C61C701A524A98"
    "194D76897F5CE97CAB0B18BE907FA38413046456CA8D9BD6DB83A5C991F17DF516B96BAD32AE3B440A84DB97EF8564BCD572F6C3C5A7B3"
    "07ABD89EEB9D01F901E2A912CFD5103BA7671AF68CC658CA41C98F2A5396622EB11FFA4F53800D14C700F48AE9A503E1D366CD49C8C5F1"
    "230DE1CB97500C5F01C7301C9AC472F5116E560BB57D898529F3AEF7E8E8C8138D29FEE6A50653A86561B6D26B3B8A4287CEA57D244332"
    "BCBD5FB200F583651390A553B8737E1101569387122CFF4B81FC36773A90CCFC1BADB4C5F4A6CA39B759D429FEDDB16327C24672B8A6E4"
    "B91D6F8A6AEA50BBED4E4994CBAD3BD97418CA63A590953C2AFB39DC937D7CC394E66DD99422D841CDB3D05148FC4789A5D5D7D6989EE5"
    "AE146D81221C370E626958DB87DCDFC6C662134496B7DF2F49D5734B6E945D5296ADEB1867E6EF0F573CAB3494FC65075EF90EF173B85A"
    "D7B508B5ECE63B209AC038ED1E1152ABDDDA023E9906261FFECBECD333F87B310F6AF561E9004D2A37422B373E0AD9EE9F39987ACF2DC8"
    "6D2561BA8B0C175A10848BB2BCDF5822E521FEBF9106B2709DDA9891AB2FD619D4C50DBFA483987931A7FFF5BB5DD5D2D21BC9399E8796"
    "D86E708D4240F91385214DB86984CC40B2B4313D0059FAC4560B1EC8B30A9FED43C779B0399A324C4932C26128D535B7FDDE166DE64E52"
    "FEB4CF87BE4018970B2AEDB74919D23A01EB2556167C31485F178EF7B08270D49D934BAE77E7AF12A957A2239657AAC0AD08AD12248CD6"
    "BCBA35DEC6C218C5F53CEA93F8E66B3E700F0EAE7EBFE8960850004AFE3D99ACA4B20B1B6DB9D899A3AA50A6E94D50AF9CCFCDC217417E"
    "605E6E3F81D62581822599777F4BAECE5C6DAD300A27ED6D4CC581B120DAFEDABC23969EF32CD4B3002C480D0C74D1F6C7B2BD49F24FE7"
    "CD690FA0301ED5C172BB4AB6F421C15A85B7D11AB3A6C038DC45C5FC88C9C50A36298A2D4C706FBFF94519340494B8AC2155AD718040B3"
    "05929639EF3F1ED4D8E2C798656150C651ED539B18D97959D01ED321E6069336671E0004D795CCEB0AD68E8BF4404A8F1C91A637E2C5E7"
    "219E91012877229F260425C6583A7891E0B76100405810B301462496588A71062183D423B31464A12940697DB56D52D0349851432A5CB3"
    "B92895D2B24070834EFC6BE5815AE42E9409B533F53FDC081525EA92B0B8960AD879DBCDB776A1E2E620256500D88E45333BC537E1865A"
    "6E4AEAB534625727BF38011D6D38589BDC5C7CF8D8A100D57A24ABA70F7AC745F8A56BF2CB4CF000FD9CF52F707104F10AB7D84661619F"
    "4808E0403A461583C92F1046F6EA6542D6ADE8DFE2D131670D7F0A665C263C943B19A249681FDE1B31A567BEFE297241D63B016A96857F"
    "A0BFEC702A39880DEEC29990DF5E2CC21D073B8CC6B2835110CFA413F5E2F85037A6D5E7649958A54D39125C46F011853798DE6945F3F5"
    "210D71EE9C3B77350824B61005658EC199DD327C1D17160F470DBE4E62882312ABBB483BF283370501AFA9CF2B81E19F8F728D596C042B"
    "55066D41882092639C89F39BB0286A80D5191903CDA2AF5ADCA89D06A16E3F53E3D2C4B2B55832A068E8C0141C2A7A158644532FCF9A9B"
    "62E1CFA4A3721BA4BA78D522E9F177FB6C4193CF433B1441B25A1487879460027B6F694C8425111B3F7718FB9CB46445752B91CFCD8E1D"
    "0EC0E098AE0552C99005F1B5B1D7381DC0084E836A001677FEDE0D6441AC60B496D390C90B6A49DE9A0ED494675EF7F279EDDC2B4360D8"
    "7AC59A172ED1969FC79CF5E1E94042EEC5D165152A24708BB19D99687314FBA46736FB972202BF5181F012CC1A4A1D89F87A7D39E00A48"
    "26C71A79667C4EAD0FA675DA5069CF1E9FC51FAA4B65E0DD81D2AD640ABA0D1BA016DB8B1EE9D98425F82D42EBD275A45F76ECF1DFF45C"
    "212D8391313ED4DA277C3A60C10B8051B15AF1B13BAAED048E16464EF1F0A73E151D70E86B2BF04696E369B6AD8FF0C9B56097DE41EE39"
    "E8D8D0922B4672CC9E380A755DF39F3C9F8CDCAED40D1424DC1E7A1CABE8ADBA6737DB74236D66F7B86CFF158D556E60EBE121F7E18FA1"
    "800C66E7ED03D0C7843EF5AB5E2E35D2C244721918E1CAC53EB3B015D49CD1C3F10E7CDC7E10F75434E9953703BFFAFD1A6306B2540E6F"
    "4A4B311D032F4DF5686B6262B073806F339E94DBAF7206C67DFDE3F7039CCB2B57152B901D143D02C20CA334E971DBC2E7CD7CF8D8FF0B"
    "06DBEF36E131335B4448B54B061B9A6BFA97595DA7DB1F83324CDA79370C4BC5999E4343688321061935C5BE56AC1B528065065B6B04D3"
    "98DB2B0702933BC8712868B5EFA98C2151F5A45885F14AA613C16490F571CE6723EA006AD4F3F5549CD657329F14350D0B0DD97D417986"
    "1E06CA4CD94F4475F8944C0A0A7804D71B6DA0E7A02F7D277C56B674DA465E02213BA91A5121BB2C5D842C9884FC2BDB2497E4E559B238"
    "C4ACF7157A30736E2832939DBAA5517B08A492C7220E34DFDB67AC10F17BD66C6A45AA455623F133C22CD96F30BB0BA69E49EE67FFBF86"
    "789A937D5F407F6D70AEA36E2619515AC7628B17CC375CCA70361BF1078717000DC8B9691CDBB60BE756EAD92E95721A45772C1BA430C9"
    "0D18DADCFDEA566BD9B2988CD0B6DE69508A735209DCCA4958E5E5F74A4638035C4802DA318E53B248E03B7F60F376C25E9DB0BA60F9D6"
    "0F3D00053BEB269D149E8F929BEC8FFAFE177D748599518AFF61E5F1AC997F50E5FEF67F7737A64BD2B18829120FDFA43D7B9ECB762ADE"
    "1A78BF0D544976CC4CDFCF2EF9F40A0863A80CD3BD42806EEFA105BE6825C8BB2E8750BDB7A1F0CEBE04C680310E2B9E9BA9CC423AB3D8"
    "98F23E6D3D041E4F2DE0DBE7DCE12A8211B8724E7630C42F2FFBDFF4C61B31F6F0A8C01B8A2CF992AE47DBC157CE74F2838A9EF0530950"
    "966817FF4960DEE264A3BEF116E0B8656B24492F00CB76CD2F1332C352869273E3A84B58B93241BA4A557CEE6D415CFA3B1CD4DB885145"
    "49854759A3BB951C3A424F318462103321FF0B7623AC807BD15861150F5447F0ACCED3EB3D19775839B56E102A3ECB1A1078655FEF1235"
    "5E9B7070BD095CDF46CC4A2D4E12C9AF34190241030DF884180E02984D836B4ADC5494E1213F08FCECCB3A3F0400015BD50C266CD04FDC"
    "2433BE6FC230B92127F0F37F0C590BD10CFEDD1AEF52B66577208FCB0AC593CDA3535E50175DC2F49ADB89018BE5822C2AD6D09864944B"
    "1BF38F3B30FCE078B30C9DF5C3D95901E25A70C1773A72A8632F642B16DA90A199DFBFB3CF1ACD15F0A40D579D2E101324D5D013546659"
    "3ED26E54DAA38D6516D098FA0C707420A0D2804EE55E993710C5101EAEE8E1DE5AC449C958B346DA6B22727034EB";
static const char kat_lms_pk[]=
    "000000050000000423200C3449D6A258C1EFAEF4BF1AB4126ECEA938FF64E0D7717605EDE9CFEDB6E441F26066C10CC84D53E5FA6CEF7D"
    "85";
static const char kat_lms_msg[]=
    "29A7ACEC4EC2C9A60ED511D14F48D0C2F23ADCF6AC28CDBA1FE981D8F4908EC5E1678C26926CF397D440EE6AE6A14F4040656132399266"
    "B5CE3F5941599DE7FD40F7729F881128546C168812DE9BF9792ADB75DC8ECFBD54061538BAC15FAD5D52CC06E01A7A1CB641EF01F7E66C"
    "CA06FA1AA107FB3ACA46D88D1AA5C869446E";
static const char kat_lms_sig[]=
    "0000001E00000004A61D459C5E18950836C71ACE64E6F817339CD6E83560FE649C6C5EDDD65E9B9B7BE55BDB5D9447C09950771DFE5562"
    "0A711BC69AA952EDAADBC1A29D3112458ADCCE0DF6DF4181C43A931B7AC56911BD5DEE955BBF9802CA12DF2A76B754305CCAD4B8F878F3"
    "ECA50E55521988312467C86B13CE735E944D316C5E5C350552043A43ED24F69070B10C768A10C7FD9E97F827DD99F6758A49B583E67260"
    "363B2FFBAC11D6F60F15DA02E9BBF9B39820B43B7D7AC76A74C3AE1A8D94F03497C5CD50D5080211A1D869BF205787ECB24BC9FAB6E1A3"
    "965E8F20708023279D5BE649F34E8069B59F3CF4CDFA43FB33FDAA62EBCE9BEF233907CC746A2C8565854772DB0E763697ABC5B6F24E03"
    "CB58A410B9857D4891498D68153C2D262977598502EB1D46B6512E3C47297340C8FE0EACB019830A0D782D6E5F930C91F00CF5A8E88077"
    "AF3F152B61A99376BA2086FED8FE46FD16C2AFCC4F28F09132EA5C7FA0EFBEFBF0110F144E0B85C769A357A2FBBD615428D34D0F7F983E"
    "D5EBB8C5A9012FBDD00F2E7A5430205382D852CF3DF48BB6960903E44BAC21D446C346D8944387C2C309EE623E1C3DEA17C636124107CC"
    "4C682D82EBC70B26FCB17FD4F2BBBA6E92FE7F299FFF90333679C23124389C9B0E3363A029866B524DCF9F6B76C217CD8029A6689BC39E"
    "365175B4078B9A5B933EAB035C36FF7EA33955311B5FA36554865F0C7839F599560775B9F476E9463589A842B485ED791873ED3063069D"
    "30EB0324BCE20EA5CFB589AC599CDBB92748BF22F7BC7CF79225930C136C89CDF2CB11A83FC157E16514924D3E8A6499BA38EB7B77DBF5"
    "D7660E6B011615C9CD97646C5FE8BA404F6DB4F0D867B593AAE5FB814ACF1CBB2C71EAC723797132A639F66C1CD14C2DC5F20C7B8B0327"
    "232884E53A00758E7022876D8520BA5AE0B8BFF3D1F4DF06238F048698660736917D787F4876CC42677960EF48388CFF49BC37C6AB423A"
    "EA473AC07C9636541151665EED2E6072ECD758E23C139CEB45FA98E457255E7ECDCA1EFDF59C5055FA09173D21EDBA70A8BC0D34E025A8"
    "21AFE2FD69E9C418D87262AD42431B66CD0FFCADDD43626561F552B511FC062868E1AF0EADC7FF149982F05653E565BDF145D0241A6552"
    "A44DFB7992C9772060F9E0AE90B53D57584B851DB7C26B4AD2C3E4403CAE84E0185BBEEA0E8043E2310FAA319973ACBD2951AF99DC9456"
    "65F1162016E69F3C1B6E73833F10D397DDC5BD00F15A8BB335605CAA1BC85FF99D02B279C8E11E1239EEC1A5CA51906A203438486C6BDE"
    "EBE6A9990C67ACEE556722ACA5624024BA01B6ADF8CB0018FEEDEA03C3C599D30441471E8E560E32B052F09BF48A5603B546999329007E"
    "27308A126B0E530050CFB95DA96F3E3EB7D8E1511EDB2ECC67A79654E97E85363DDC5E18DEB6B2F82A4B692E0F9F21EA23554D6FC6F1EE"
    "423A70C425C007904862E5AB85734E33639A7EEE8351BBBA3CF1CE7BADA4C3EF0B4A1504F2E9B27E462029348F58CD3C7B175560218CC4"
    "BA11A89C56F4279AA4C95DB34D60F042A0AA01737A7F40F79812841D00000005E13F7FCE86CD341DFCD6601C22DFE9C22C4AC53C551168"
    "46376D1EB32695E9993FF527D4561B11F6EDBCE1CED0E160DB4D41CA6267C138E71B4CD0D8C7E1C142150EE38450F99C6D13F5772E6355"
    "B7F0F1DB45E9266D91DEF43ADE290CCD52BA3E8AF0A8EF51438008F5D308A259AC328D0AEDDA7486BF3E1794BE9D0F6767412ED87C3721"
    "0685D9D0A534967FDAD538930049ABD61AC1563349235ED14647EA";
static const char kat_xmss_pk_body[]=
    "8012297b4ba4716a3797657818056ccf69e42527b640857896c2fee8d023de07404142434445464748494a4b4c4d4e4f50515253545556"
    "5758595a5b5c5d5e5f";
static const char kat_xmss_sig[]=
    "000002007e5d4396a47d4219ca45397bf581cdea75b343238965b43c964315b3da326ecb11580c9aba753bc3a70a0e894821f2a5be5950"
    "41a2d08fb6ed6192f107bda36335c64bc559f6fbcc28b6c6a787898d1c8ad5b1c7ff6b57a196fb3f53b92f2b0edaa3dca03415f74a1ba5"
    "81c7dd0729f08ded3267e2e06286ed08c31fef48ca5d643cf200b49b53f5e1ad950656039dffdb996511a1d6518b0b0a9c209fedfb7c61"
    "9341d55d7fe9070f3450b29fc259fa43fad7c5d3c2c065864e0e3776eaaee7fc2962f5f48ddbe5ea83e54ade7ecebee0c5321a6cd28c13"
    "888556d7393df1b14f9c58b19253bd83561666522522fd1e06ff397df679bb65165e8c9a180fa4153c659a14a2bec1116c060fcfd0a68b"
    "9b1768920a9f3012e3dec6aa4a96cc08c8515e7cfdf7e1201b4a5080f1c7345f6256f5c0d75642bf15818b6cc2de4a65d9c21d92d8b534"
    "c5687a31350e3553ac373cde800c9738e79446263e805d194437ae01653f55dc3bb3d4caafe300a11da1341ad95b359bf56bdab5e01c1e"
    "a2dac49d560ffcc8e027f442b267edcee48293162028bcdbfa46ca678f3f2547ff39400902b73c0d664e1b768351d37cc808ace7144706"
    "082cc694e96b0fc4d3c7e0d87ee5757c6194b344eb21a22ca696523105c39518e361dcb96c56852dda0e7099436dfe9aa514799b577391"
    "a995f3b2171dbf322244c0d8dc8ea7fa2ab61d2ecb09dc8b861a8c5f69e1feaa70a7b01f27e193cb137855b9980c890cdb7fb9d6d14199"
    "10d61b4628e1859574f93f43b18944d9fd795ef158b85c0ee845fe28d88228a9ca3bc1cca3b64c461813fe4683a9b52cd31cf2fe9e1175"
    "ceb2819fca84ca44256280d0ff3caec4d434cd31fe8f77cb9620eb400670efde24fddc89d445fd676fa0e7fb7b5177a32a8b56b510ead3"
    "8b4321faa17e38376535dc6a82d669908c04d71f1cba238b00de82198213d407ffe395ec91e180c483e0a97f3227595fa6529e8d116597"
    "932d058af2e335abf3cc1d18b8464815287972e85cbcfafc0e565513e2c356291240d4918af284d744996897680a69cddf6844b2a52361"
    "5c434992eccd0ba82044471d338d6af82164e7b1be9d2d3a404bd69d3b82505418f0681945d8ca0b5d0e0d3dff4981bfa35fdb1d861444"
    "18f0e6b8bc5c6da2080b1198d11c5beb49cd65106a6e251c519059fb9519ca374ab8253cede9533ef6bce1c0d09b0f868fd93f2712684d"
    "e6bfee936d7434b338bad30f689f598ad9c9df9d6291cb562f184ff0132e967b4c23972dd73f0d121325747eb035cad3668b617b686e73"
    "de3d162b1d87e579fa2c78db10d46cb104ca820db4069bdb4c91312e81638b037b937b4d701bdb99c091dd4e98c388d3a93a36aabff02d"
    "5925f16602feb831325b4fcb15fdc50696c00b58088cec819a4fe740a2822a77e0011ba1ce51cf5f296b0205baec3824bc0d8f712873c7"
    "d2f75ba172cd28b9bf303a847af63b01e2a324ed5cb5323dd60ec7b3bcd1aad4274ef0f0e084dd8c6cacffa4a0b696a56170cb05a845f4"
    "c6abfc211bad6e60e3d224c59c1c8a3e9b02215aefde6865a3421c2d4ad16adcd3d890e6d899c904e2578681c6d24132704950e0c338d2"
    "632a1c9fd44a8b4e7b2f5c7909649dda6a6fa9a4c302d84b51cf20cf237bd40e96df6ce847fecd309c8e4b3f35702ed643104ef5b1ed61"
    "88bdea2c5b5bf77eee7f8ab95500f4940c4c419a74f8c67cc5e0327d79a11dc5f1ebaff31c9348bed7ab63c16fe4e8f74f0362c0ab3510"
    "b72348bf3ae0a0478a3799f35e8e44ebde791fe7e9ee22b6f364f319a9592cdc50646ed547191140025848e4df9c2d21119aeb48a38c08"
    "f347a48057ec38c32c0356a822314e801c45485f81d053063226ac2f536362b564deeafc6571aeb276d7daba55545c07d8fb52b5d20c72"
    "0550973dc1dcfa349ec930497f9f9e113f1bdfce9e6299623440ee063e3bba64bb228e2081ae3e54db3fb971a8742aa04e6c53f0a0a008"
    "9a3308d5eaff1904a7207ae929e3a6600339f03faaedd03e43c29c8f0c91489d471cdad955bc94b40e5f711329dd21d7c35a8efddaae39"
    "f7197da6b4201fea28d91ca8977322b136e39bfa6f08eecd33be4cc39ecca091f4594a7968344f110dc853b43dab7c30b21a95a0ff6762"
    "3c5097f17771f2fad155521ce07c76e26e27819de4d811b437de7286bff1fb4ecf577237a906f10abaa56e778cf5b148d048e74cff1ed8"
    "6c48d10d22e268e692a355eaa94b6cf056d5a1887b6fd1228864713934d769d399bd6c2a3ec76aefce885b6709509260c844c41d2951f8"
    "5fb1e8505594ebff8b483b77c05234e6f611221acf862c9b00a0fa9ae0cf5b8f677e26d6bbe42daa1f7850522feb3dd48b0b85c50e08e7"
    "3a37e61bfd6a95d50b4fc5be54d7786689ec8a9c4b652c0fea77becdd286a52709f072d3699bb2b16e4280efa2788497c67e8e538cb53e"
    "960e59e50bf2bf0861350f10480d61b3933b2cc628d5c10c8a5113a632bb1b6a090f1dbaef3ed0ead065e641709f90c994f1d0c178d922"
    "88bcb267fd12c45022a835fc4e41695fb3f3453b6d4825d307cbc7dd56db70715842cbc5e8de7af42b783ada14e2e5a1e6ef3c370fa1d4"
    "e5b9caf7d709be8e37d0d28f65ce65c3b67fc55e1744a244b6f7b52393f4338dd0456a308fb2b88bbfd74fd2632fb7c83a762befe57245"
    "51dea3fb57877a24232b0fabdedd4f6c57dc405152e7291b2cf3c6cdfa9a8e938ac7965c1eec5eff51799716f3e5445fae95381114e1a1"
    "2c011add174768792368596495de331173d3e9de32affe03fd4d9af4168e8a278adceaccc9ba0326cb77ab7877118bcee726e2fec901d9"
    "a9fc2708a208bf2f1086c226a543699269eaff060677ae0875b2d7bc1ab184b4630740de3a2d2e99c60da764b5c7a46e88582f4872a5b9"
    "0a101b608ad5907bed9cb62a3553e44d62fed3fbd75cd03804c5838366ce9d3c134d096dbed44958dfd64e13a5d06bcdde6ec0309b351e"
    "ce5302f36286060a1c3ca8424278e17b07382597c5d2566478ce4b66f3c4bf05d840542ea57b0a0cf7a1a32176476d26e60618ed3aa660"
    "edc66ff4a491059fcecdf9a7e1d578070fe6586d3151af2a0b297a0f2968c753a5e4d933a1dbbab59b8802d4d2af6f4a498ed82f3cf4b4"
    "0cea1eca47a7fa138e5e441dcf53f1aeeab7f61b695ea91f71cd55874d128aae72f0ce04a7658cff4150855c850e825299d1456fde6d29"
    "f2143ae4c8a926351a18b3fdee7bf27fefcb0bc2b6f07abdc9fa564c7c3cdb60175d1831f3dc4e7102a6c0be37ed7432be42bba47df2a7"
    "2b8a2ab3e2b3b630af3b2a6b6a41e7922db5faa3982caba991f620b4d3264b1bcc2dcbbe2032d5b28beaa659b7dd28afd32963d3718b22"
    "1c6de727edbaa471b75deb742669326e3f600ca6770f9db1775b193cf712ba4ed1699064188631fd0ef47cdf9988b51d4f0858b251f32b"
    "05e72598431647615e43198ee37ead4012290d1a88c4905063";

static bool decode_hex_vector(const char *hex,std::vector<uint8_t> *out)
{
    size_t len=strlen(hex);
    if((len%2U)!=0U) return false;
    out->resize(len/2U);
    size_t written=0U;
    return hex_to_bytes(hex,out->data(),out->size(),&written) && written==out->size();
}

static bool test_kat_vectors(Env *env)
{
    /* ML-DSA-44 现有KAT验签向量 */
    {
        std::vector<uint8_t> pk,msg,sig;
        CHECK(decode_hex_vector(kat_ml_dsa44_pk,&pk));
        CHECK(decode_hex_vector(kat_ml_dsa44_msg,&msg));
        CHECK(decode_hex_vector(kat_ml_dsa44_sig,&sig));
        const hhsm_mechanism_t allowed[1]={HHSM_MECH_ML_DSA};
        hhsm_mechanism_params_t p;
        hhsm_mechanism_params_init(&p);
        p.mechanism=HHSM_MECH_ML_DSA;
        p.variant=HHSM_MLDSA_44;
        hhsm_object_t *pub=NULL;
        CHECK(import_key(env,HHSM_OBJECT_CLASS_PUBLIC_KEY,HHSM_MECH_ML_DSA,HHSM_OBJECT_USAGE_VERIFY,
                allowed,1U,"KatMlDsaPub",pk.data(),pk.size(),&p,&pub));
        CHECK(verify_data(pub,&p,msg.data(),msg.size(),sig.data(),sig.size())==HHSM_OK);
        sig[sig.size()-1U]^=1U;
        CHECK(verify_data(pub,&p,msg.data(),msg.size(),sig.data(),sig.size())==HHSM_ERR_AUTHENTICATION);
        CHECK(close_object(pub));
    }
    /* SLH-DSA SHA2-128s 现有KAT验签向量 */
    {
        std::vector<uint8_t> pk,msg,sig;
        CHECK(decode_hex_vector(kat_slhdsa_128s_pk,&pk));
        CHECK(decode_hex_vector(kat_slhdsa_128s_msg,&msg));
        CHECK(decode_hex_vector(kat_slhdsa_128s_sig,&sig));
        const hhsm_mechanism_t allowed[1]={HHSM_MECH_SLH_DSA};
        hhsm_mechanism_params_t p;
        hhsm_mechanism_params_init(&p);
        p.mechanism=HHSM_MECH_SLH_DSA;
        p.variant=HHSM_SLHDSA_SHA2_128S;
        hhsm_object_t *pub=NULL;
        CHECK(import_key(env,HHSM_OBJECT_CLASS_PUBLIC_KEY,HHSM_MECH_SLH_DSA,HHSM_OBJECT_USAGE_VERIFY,
                allowed,1U,"KatSlhPub",pk.data(),pk.size(),&p,&pub));
        CHECK(verify_data(pub,&p,msg.data(),msg.size(),sig.data(),sig.size())==HHSM_OK);
        sig[0]^=1U;
        CHECK(verify_data(pub,&p,msg.data(),msg.size(),sig.data(),sig.size())==HHSM_ERR_AUTHENTICATION);
        CHECK(close_object(pub));
    }
    /* LMS RFC 8554 现有验签向量 */
    {
        std::vector<uint8_t> pk,msg,sig;
        CHECK(decode_hex_vector(kat_lms_pk,&pk));
        CHECK(decode_hex_vector(kat_lms_msg,&msg));
        CHECK(decode_hex_vector(kat_lms_sig,&sig));
        const hhsm_mechanism_t allowed[1]={HHSM_MECH_LMS};
        hhsm_mechanism_params_t p;
        hhsm_mechanism_params_init(&p);
        p.mechanism=HHSM_MECH_LMS;
        hhsm_object_t *pub=NULL;
        CHECK(import_key(env,HHSM_OBJECT_CLASS_PUBLIC_KEY,HHSM_MECH_LMS,HHSM_OBJECT_USAGE_VERIFY,
                allowed,1U,"KatLmsPub",pk.data(),pk.size(),&p,&pub));
        CHECK(verify_data(pub,&p,msg.data(),msg.size(),sig.data(),sig.size())==HHSM_OK);
        sig[sig.size()/2U]^=1U;
        CHECK(verify_data(pub,&p,msg.data(),msg.size(),sig.data(),sig.size())==HHSM_ERR_AUTHENTICATION);
        CHECK(close_object(pub));
    }
    /* XMSS RFC 8391 现有验签向量 */
    {
        std::vector<uint8_t> pk_body,sig;
        CHECK(decode_hex_vector(kat_xmss_pk_body,&pk_body));
        CHECK(decode_hex_vector(kat_xmss_sig,&sig));
        std::vector<uint8_t> pk(4U+pk_body.size());
        store_be32(pk.data(),HXMSS_OID_SHAKE_10_256);
        memcpy(pk.data()+4U,pk_body.data(),pk_body.size());
        const uint8_t msg[1]={37};
        const hhsm_mechanism_t allowed[1]={HHSM_MECH_XMSS};
        hhsm_mechanism_params_t p;
        hhsm_mechanism_params_init(&p);
        p.mechanism=HHSM_MECH_XMSS;
        p.variant=HXMSS_OID_SHAKE_10_256;
        hhsm_object_t *pub=NULL;
        CHECK(import_key(env,HHSM_OBJECT_CLASS_PUBLIC_KEY,HHSM_MECH_XMSS,HHSM_OBJECT_USAGE_VERIFY,
                allowed,1U,"KatXmssPub",pk.data(),pk.size(),&p,&pub));
        CHECK(verify_data(pub,&p,msg,sizeof(msg),sig.data(),sig.size())==HHSM_OK);
        sig[sig.size()-1U]^=1U;
        CHECK(verify_data(pub,&p,msg,sizeof(msg),sig.data(),sig.size())==HHSM_ERR_AUTHENTICATION);
        CHECK(close_object(pub));
    }
    return true;
}

int main(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;
    ok=(test_pq_capabilities_and_mapping()&&ok);
    Env soft;
    ok=env_init(&soft,false)&&ok;
    if(ok)
    {
        ok=(test_pq_capabilities(&soft)&&ok);
        ok=(test_kat_vectors(&soft)&&ok);
        ok=(test_mlkem_kat(&soft)&&ok);
        ok=(test_pq_deterministic_kem(&soft)&&ok);
        ok=(test_pq_kems(&soft)&&ok);
        ok=(test_pq_signatures(&soft)&&ok);
        ok=(test_mldsa_modes_and_deterministic(&soft)&&ok);
        ok=(test_falcon_deterministic_and_raw_import(&soft)&&ok);
        ok=(test_slh_and_pq_raw_import(&soft)&&ok);
        ok=(test_stateful_lms(&soft)&&ok);
        ok=(test_stateful_hss(&soft)&&ok);
        ok=(test_stateful_xmss(&soft)&&ok);
        ok=(test_stateful_embedded_public_binding(&soft)&&ok);
        ok=(test_stateful_persistence_failure_and_rollback()&&ok);
        ok=(test_stateful_concurrency()&&ok);
        ok=(env_destroy(&soft)&&ok);
    }
    ok=(test_stateful_mock_and_mock_fault()&&ok);
    if(ok)
    {
        /* mock环境后续测试 */
    }
    Env mock;
    ok=env_init(&mock,true)&&ok;
    if(ok)
    {
        ok=(test_pq_capabilities(&mock)&&ok);
        ok=(test_mldsa_modes_and_deterministic(&mock)&&ok);
        ok=(env_destroy(&mock)&&ok);
    }
    ok=(test_rng_failure_handling()&&ok);
    ok=(test_rng_salt_failure_closed()&&ok);
    printf("hhsm_pq_stateful_test: %s\r\n",ok?"ok":"failed");
    return ok?0:1;
}
