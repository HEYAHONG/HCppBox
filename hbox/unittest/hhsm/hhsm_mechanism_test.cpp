/*
 * hbox 单元测试
 * HSM对称/AEAD/摘要/MAC/KDF/RNG机制、多段操作与策略测试。
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "hbox.h"

#define CHECK(cond) \
    do \
    { \
        if(!(cond)) \
        { \
            fprintf(stderr,"hhsm_mechanism_test: %s:%d: %s\r\n",__FILE__,__LINE__,#cond); \
            return false; \
        } \
    } while(0)

static bool hex_to_bytes(const char *hex,uint8_t *out,size_t out_capacity,size_t *out_length)
{
    size_t len=strlen(hex);
    if((len%2U)!=0U) return false;
    if((len/2U)>out_capacity) return false;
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
        if(hi<0||lo<0) return false;
        out[i]=(uint8_t)((hi<<4)|lo);
    }
    *out_length=len/2U;
    return true;
}

static bool bytes_equal_hex(const uint8_t *data,size_t length,const char *hex)
{
    uint8_t expected[256];
    size_t expected_length=0U;
    if(!hex_to_bytes(hex,expected,sizeof(expected),&expected_length)) return false;
    if(expected_length!=length) return false;
    return memcmp(data,expected,length)==0;
}

struct Env
{
    hhsm_context_t *context;
    hhsm_provider_t *provider;
    hhsm_session_t *session;
    bool mock;
};

static bool env_init(Env *env,bool mock,uint32_t mechanism_flags)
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
        cfg.mechanism_flags=mechanism_flags;
        if(hhsm_mock_provider_create(env->context,&cfg,&env->provider)!=HHSM_OK) return false;
    }
    else
    {
        hhsm_soft_config_t cfg;
        hhsm_soft_config_init(&cfg);
        cfg.mechanism_flags=mechanism_flags;
        if(hhsm_soft_provider_create(env->context,&cfg,&env->provider)!=HHSM_OK) return false;
    }
    if(!mock)
    {
        const uint8_t so_pin[]={'S','O','P','I','N','1'};
        const uint8_t user_pin[]={'U','S','E','R','1'};
        if(hhsm_token_init(env->provider,0U,so_pin,sizeof(so_pin),"MechTok")!=HHSM_OK) return false;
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
        env->session=NULL;
        if(hhsm_session_open(env->provider,&op,&env->session)!=HHSM_OK) return false;
        if(hhsm_session_login(env->session,HHSM_ROLE_USER,user_pin,sizeof(user_pin))!=HHSM_OK) return false;
    }
    else
    {
        hhsm_session_open_params_t op;
        hhsm_session_open_params_init(&op);
        op.slot_id=0U;
        op.flags=HHSM_SESSION_FLAG_READ_WRITE;
        if(hhsm_session_open(env->provider,&op,&env->session)!=HHSM_OK) return false;
        const uint8_t pin[]={'1','2','3','4'};
        if(hhsm_session_login(env->session,HHSM_ROLE_USER,pin,sizeof(pin))!=HHSM_OK) return false;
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

static bool import_secret_key(Env *env,hhsm_mechanism_t algorithm,hhsm_mechanism_t mechanism,
        uint32_t usage,const uint8_t *material,size_t material_length,const char *label,hhsm_object_t **out)
{
    hhsm_object_template_t tmpl;
    hhsm_object_template_init(&tmpl);
    tmpl.object_class=HHSM_OBJECT_CLASS_SECRET_KEY;
    tmpl.algorithm=algorithm;
    tmpl.usage=usage;
    tmpl.allowed_mechanisms[0]=mechanism;
    tmpl.allowed_mechanism_count=1U;
    snprintf(tmpl.label,sizeof(tmpl.label),"%s",label);
    tmpl.material=material;
    tmpl.material_length=material_length;
    return hhsm_object_import(env->session,&tmpl,out)==HHSM_OK;
}

static bool stream_digest(Env *env,hhsm_mechanism_t mechanism,const uint8_t *parts[],const size_t part_lengths[],
        size_t part_count,const hhsm_mechanism_params_t *base_params,uint8_t *output,size_t capacity,size_t *output_length)
{
    hhsm_mechanism_params_t params=*base_params;
    params.mechanism=mechanism;
    params.kind=HHSM_OPERATION_KIND_DIGEST;
    hhsm_mechanism_operation_t *op=NULL;
    if(hhsm_mechanism_operation_open(env->session,NULL,&params,&op)!=HHSM_OK) return false;
    for(size_t i=0;i<part_count;i++)
    {
        if(hhsm_mechanism_operation_update(op,parts[i],part_lengths[i],NULL,0U,NULL)!=HHSM_OK)
        {
            (void)hhsm_mechanism_operation_abort(op);
            return false;
        }
    }
    hhsm_error_t err=hhsm_mechanism_operation_final(op,output,capacity,output_length);
    (void)hhsm_mechanism_operation_abort(op);
    return err==HHSM_OK;
}

static bool test_capabilities_and_policy()
{
    Env env;
    CHECK(env_init(&env,false,0U));
    bool supported=false;
    CHECK(hhsm_provider_has_mechanism(env.provider,HHSM_MECH_AES_GCM,&supported)==HHSM_OK && supported);
    CHECK(hhsm_provider_has_mechanism(env.provider,HHSM_MECH_SHA256,&supported)==HHSM_OK && supported);
    CHECK(hhsm_provider_has_mechanism(env.provider,HHSM_MECH_HMAC_SHA256,&supported)==HHSM_OK && supported);
    CHECK(hhsm_provider_has_mechanism(env.provider,HHSM_MECH_HKDF,&supported)==HHSM_OK && supported);
    CHECK(hhsm_provider_has_mechanism(env.provider,HHSM_MECH_RSA_PSS,&supported)==HHSM_OK && supported);
    CHECK(hhsm_provider_has_mechanism(env.provider,HHSM_MECH_ECDSA,&supported)==HHSM_OK && supported);
    CHECK(hhsm_provider_has_mechanism(env.provider,HHSM_MECH_EDDSA,&supported)==HHSM_OK && supported);
    CHECK(hhsm_provider_has_mechanism(env.provider,HHSM_MECH_SM2,&supported)==HHSM_OK && supported);
    CHECK(hhsm_provider_has_mechanism(env.provider,HHSM_MECH_DSA,&supported)==HHSM_OK && supported);
    CHECK(hhsm_provider_has_mechanism(env.provider,HHSM_MECH_GOST_R3410_2012,&supported)==HHSM_OK && supported);
    CHECK(hhsm_provider_has_mechanism(env.provider,HHSM_MECH_DRBG_CTR,&supported)==HHSM_OK && supported);
    CHECK(hhsm_provider_has_mechanism(env.provider,HHSM_MECH_MD5,&supported)==HHSM_OK && !supported);
    CHECK(hhsm_provider_has_mechanism(env.provider,HHSM_MECH_DES_CBC,&supported)==HHSM_OK && !supported);
    CHECK(hhsm_provider_has_mechanism(env.provider,HHSM_MECH_RC4,&supported)==HHSM_OK && !supported);
    CHECK(hhsm_provider_has_mechanism(env.provider,HHSM_MECH_BLOWFISH_CBC,&supported)==HHSM_OK && !supported);
    CHECK(hhsm_provider_has_mechanism(env.provider,HHSM_MECH_ECDH,&supported)==HHSM_OK && supported);
    CHECK(hhsm_provider_has_mechanism(env.provider,HHSM_MECH_DH,&supported)==HHSM_OK && supported);
    CHECK(hhsm_provider_has_mechanism(env.provider,HHSM_MECH_X25519,&supported)==HHSM_OK && supported);
    CHECK(hhsm_provider_has_mechanism(env.provider,HHSM_MECH_KEM,&supported)==HHSM_OK && supported);
    CHECK(hhsm_provider_has_mechanism(env.provider,HHSM_MECH_HPKE,&supported)==HHSM_OK && supported);
    CHECK(hhsm_provider_has_mechanism(env.provider,HHSM_MECH_ML_KEM,&supported)==HHSM_OK && supported);
    CHECK(hhsm_provider_has_mechanism(env.provider,HHSM_MECH_FRODO_KEM,&supported)==HHSM_OK && supported);
    CHECK(hhsm_provider_has_mechanism(env.provider,HHSM_MECH_SNTRUP_KEM,&supported)==HHSM_OK && supported);
    CHECK(hhsm_provider_has_mechanism(env.provider,HHSM_MECH_HYBRID_KEM,&supported)==HHSM_OK && supported);
    CHECK(hhsm_provider_has_mechanism(env.provider,HHSM_MECH_ML_DSA,&supported)==HHSM_OK && supported);
    CHECK(hhsm_provider_has_mechanism(env.provider,HHSM_MECH_SLH_DSA,&supported)==HHSM_OK && supported);
    CHECK(hhsm_provider_has_mechanism(env.provider,HHSM_MECH_FALCON,&supported)==HHSM_OK && supported);
    CHECK(hhsm_provider_has_mechanism(env.provider,HHSM_MECH_LMS,&supported)==HHSM_OK && supported);
    CHECK(hhsm_provider_has_mechanism(env.provider,HHSM_MECH_HSS,&supported)==HHSM_OK && supported);
    CHECK(hhsm_provider_has_mechanism(env.provider,HHSM_MECH_XMSS,&supported)==HHSM_OK && supported);

    hhsm_mechanism_info_t info;
    CHECK(hhsm_provider_get_mechanism_info(env.provider,HHSM_MECH_AES_GCM,&info)==HHSM_OK);
    CHECK(info.struct_size==(uint32_t)sizeof(info));
    CHECK(info.mechanism==HHSM_MECH_AES_GCM);
    CHECK((info.flags&HHSM_MECH_FLAG_AEAD)!=0U);
    CHECK((info.flags&HHSM_MECH_FLAG_CIPHER)!=0U);
    CHECK(info.block_size==16U && info.tag_length==16U);
    CHECK((info.supported_kinds&HHSM_MECH_KIND_BIT(HHSM_OPERATION_KIND_ENCRYPT))!=0U);
    CHECK((info.supported_kinds&HHSM_MECH_KIND_BIT(HHSM_OPERATION_KIND_DECRYPT))!=0U);
    CHECK(hhsm_provider_get_mechanism_info(env.provider,HHSM_MECH_LMS,&info)==HHSM_OK);
    CHECK((info.flags&HHSM_MECH_FLAG_STATEFUL)!=0U);
    CHECK(hhsm_provider_get_mechanism_info(env.provider,(hhsm_mechanism_t)0x7FFE,&info)==HHSM_ERR_NOT_SUPPORTED);
    CHECK(hhsm_provider_get_mechanism_info(env.provider,HHSM_MECH_MD5,&info)==HHSM_OK);
    CHECK((info.flags&HHSM_MECH_FLAG_WEAK)!=0U);

    /* 默认策略下弱算法操作被拒绝。 */
    const uint8_t md5_key[16]={0};
    uint8_t digest[32];
    size_t digest_len=0U;
    hhsm_mechanism_params_t params;
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_MD5;
    params.kind=HHSM_OPERATION_KIND_DIGEST;
    hhsm_mechanism_operation_t *op=NULL;
    CHECK(hhsm_mechanism_operation_open(env.session,NULL,&params,&op)==HHSM_ERR_POLICY);
    CHECK(op==NULL);
    (void)md5_key;

    hhsm_mechanism_t mapped_mech=HHSM_MECH_NONE;
    hhsm_hash_algorithm_t mapped_hash=HHSM_HASH_NONE;
    CHECK(hhsm_signature_algorithm_to_mechanism(HX509_SIGNATURE_ALGORITHM_ECDSA_SHA256,&mapped_mech,&mapped_hash)==HHSM_OK);
    CHECK(mapped_mech==HHSM_MECH_ECDSA && mapped_hash==HHSM_HASH_SHA256);
    CHECK(hhsm_signature_algorithm_to_mechanism(HX509_SIGNATURE_ALGORITHM_ML_DSA_44,&mapped_mech,&mapped_hash)==HHSM_OK);
    CHECK(mapped_mech==HHSM_MECH_ML_DSA);
    CHECK(hhsm_signature_algorithm_to_mechanism((hx509_signature_algorithm_t)0x7FFF,&mapped_mech,&mapped_hash)==HHSM_ERR_NOT_SUPPORTED);
    hhsm_mechanism_params_init(&params);
    CHECK(hhsm_mechanism_params_from_signature_algorithm(HX509_SIGNATURE_ALGORITHM_RSA_PSS,&params)==HHSM_OK);
    CHECK(params.mechanism==HHSM_MECH_RSA_PSS && params.hash==HHSM_HASH_SHA256);
    hx509_signature_algorithm_t mapped_alg=HX509_SIGNATURE_ALGORITHM_UNKNOWN;
    CHECK(hhsm_mechanism_to_signature_algorithm(&params,&mapped_alg)==HHSM_OK && mapped_alg==HX509_SIGNATURE_ALGORITHM_RSA_PSS);
    CHECK(hhsm_mechanism_params_from_signature_algorithm(HX509_SIGNATURE_ALGORITHM_ED25519,&params)==HHSM_OK);
    CHECK(params.mechanism==HHSM_MECH_EDDSA && params.algorithm==HHSM_EDDSA_ED25519);
    CHECK(hhsm_mechanism_to_signature_algorithm(&params,&mapped_alg)==HHSM_OK && mapped_alg==HX509_SIGNATURE_ALGORITHM_ED25519);

    uint8_t hash_input[]={'a','b','c'};
    const uint8_t *parts[2]={hash_input,&hash_input[2]};
    const size_t part_lens[2]={2U,1U};
    hhsm_mechanism_params_init(&params);
    CHECK(!stream_digest(&env,HHSM_MECH_MD5,parts,part_lens,2,&params,digest,sizeof(digest),&digest_len));

    /* 非法参数与上限校验 */
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_AES_GCM;
    params.kind=HHSM_OPERATION_KIND_ENCRYPT;
    params.struct_size=4U;
    CHECK(hhsm_mechanism_operation_open(env.session,NULL,&params,&op)==HHSM_ERR_INVALID_ARGUMENT);
    CHECK(op==NULL);
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_AES_GCM;
    params.kind=HHSM_OPERATION_KIND_ENCRYPT;
    params.flags=0x80000000U;
    CHECK(hhsm_mechanism_operation_open(env.session,NULL,&params,&op)==HHSM_ERR_INVALID_ARGUMENT);
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_SHA256;
    params.kind=HHSM_OPERATION_KIND_DIGEST;
    params.output_length=HHSM_MECHANISM_MAX_OUTPUT_LENGTH+1U;
    CHECK(hhsm_mechanism_operation_open(env.session,NULL,&params,&op)==HHSM_ERR_INVALID_ARGUMENT);
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_ECDH;
    params.kind=HHSM_OPERATION_KIND_DERIVE;
    CHECK(hhsm_mechanism_operation_open(env.session,NULL,&params,&op)==HHSM_ERR_INVALID_ARGUMENT);
    hhsm_object_template_t weak_tmpl;
    hhsm_object_template_init(&weak_tmpl);
    weak_tmpl.object_class=HHSM_OBJECT_CLASS_SECRET_KEY;
    weak_tmpl.algorithm=HHSM_MECH_DES_CBC;
    weak_tmpl.usage=HHSM_OBJECT_USAGE_ENCRYPT|HHSM_OBJECT_USAGE_DECRYPT;
    weak_tmpl.allowed_mechanisms[0]=HHSM_MECH_DES_CBC;
    weak_tmpl.allowed_mechanism_count=1U;
    snprintf(weak_tmpl.label,sizeof(weak_tmpl.label),"WeakGen");
    hhsm_object_t *weak_obj=NULL;
    CHECK(hhsm_object_generate(env.session,&weak_tmpl,&weak_obj)==HHSM_ERR_POLICY);
    CHECK(weak_obj==NULL);

    /* 显式启用弱/旧算法后可用，且通道隔离。 */
    hhsm_object_attributes_t attrs;
    Env legacy;
    CHECK(env_init(&legacy,false,HHSM_MECHANISM_POLICY_ALLOW_WEAK|HHSM_MECHANISM_POLICY_ALLOW_LEGACY));
    CHECK(hhsm_provider_has_mechanism(legacy.provider,HHSM_MECH_MD5,&supported)==HHSM_OK && supported);
    CHECK(hhsm_provider_has_mechanism(legacy.provider,HHSM_MECH_DES_CBC,&supported)==HHSM_OK && supported);
    CHECK(hhsm_provider_has_mechanism(legacy.provider,HHSM_MECH_BLOWFISH_CBC,&supported)==HHSM_OK && supported);
    const uint8_t *md5_parts[2]={hash_input,&hash_input[2]};
    const size_t md5_lens[2]={2U,1U};
    hhsm_mechanism_params_init(&params);
    CHECK(stream_digest(&legacy,HHSM_MECH_MD5,md5_parts,md5_lens,2,&params,digest,sizeof(digest),&digest_len));
    CHECK(bytes_equal_hex(digest,digest_len,"900150983cd24fb0d6963f7d28e17f72"));
    CHECK(stream_digest(&legacy,HHSM_MECH_SHA1,md5_parts,md5_lens,2,&params,digest,sizeof(digest),&digest_len));
    CHECK(bytes_equal_hex(digest,digest_len,"a9993e364706816aba3e25717850c26c9cd0d89d"));
    CHECK(hhsm_object_generate(legacy.session,&weak_tmpl,&weak_obj)==HHSM_OK);
    CHECK(weak_obj!=NULL);
    CHECK(hhsm_object_get_attributes(weak_obj,&attrs)==HHSM_OK);
    CHECK(attrs.material_length==8U);
    CHECK(hhsm_object_destroy(weak_obj)==HHSM_OK);
    CHECK(hhsm_object_close(weak_obj)==HHSM_OK);
    CHECK(env_destroy(&legacy));

    /* mock provider机制声明与策略。 */
    Env mock;
    CHECK(env_init(&mock,true,HHSM_MECHANISM_POLICY_ALLOW_WEAK|HHSM_MECHANISM_POLICY_ALLOW_LEGACY));
    CHECK(hhsm_provider_has_mechanism(mock.provider,HHSM_MECH_AES_GCM,&supported)==HHSM_OK && supported);
    CHECK(hhsm_provider_has_mechanism(mock.provider,HHSM_MECH_MD5,&supported)==HHSM_OK && supported);
    CHECK(hhsm_provider_has_mechanism(mock.provider,HHSM_MECH_DES_CBC,&supported)==HHSM_OK && supported);
    CHECK(env_destroy(&mock));

    CHECK(env_destroy(&env));
    return true;
}

static bool test_digests_and_mac()
{
    Env env;
    CHECK(env_init(&env,false,0U));
    uint8_t out[256];
    size_t out_len=0U;
    const uint8_t abc[]={'a','b','c'};
    const uint8_t *parts[3]={abc,&abc[1],&abc[2]};
    const size_t part_lens[3]={1U,1U,1U};
    hhsm_mechanism_params_t params;
    hhsm_mechanism_params_init(&params);
    CHECK(stream_digest(&env,HHSM_MECH_SHA256,parts,part_lens,3,&params,out,sizeof(out),&out_len));
    CHECK(bytes_equal_hex(out,out_len,"ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"));
    CHECK(stream_digest(&env,HHSM_MECH_SHA384,parts,part_lens,3,&params,out,sizeof(out),&out_len));
    CHECK(out_len==48U);
    CHECK(stream_digest(&env,HHSM_MECH_SHA512,parts,part_lens,3,&params,out,sizeof(out),&out_len));
    CHECK(bytes_equal_hex(out,out_len,"ddaf35a193617abacc417349ae20413112e6fa4e89a97ea20a9eeee64b55d39a2192992a274fc1a836ba3c23a3feebbd454d4423643ce80e2a9ac94fa54ca49f"));
    CHECK(stream_digest(&env,HHSM_MECH_SHA3_256,parts,part_lens,3,&params,out,sizeof(out),&out_len));
    CHECK(bytes_equal_hex(out,out_len,"3a985da74fe225b2045c172d6bd390bd855f086e3e9d525b46bfe24511431532"));
    CHECK(stream_digest(&env,HHSM_MECH_SHA3_512,parts,part_lens,3,&params,out,sizeof(out),&out_len));
    CHECK(out_len==64U);
    CHECK(stream_digest(&env,HHSM_MECH_BLAKE2B,parts,part_lens,3,&params,out,sizeof(out),&out_len));
    CHECK(bytes_equal_hex(out,out_len,"ba80a53f981c4d0d6a2797b69f12f6e94c212f14685ac4b74b12bb6fdbffa2d17d87c5392aab792dc252d5de4533cc9518d38aa8dbf1925ab92386edd4009923"));
    CHECK(stream_digest(&env,HHSM_MECH_SM3,parts,part_lens,3,&params,out,sizeof(out),&out_len));
    CHECK(bytes_equal_hex(out,out_len,"66c7f0f462eeedd9d1f2d46bdc10e4e24167c4875cf2f7a2297da02b8f4ba8e0"));
    CHECK(stream_digest(&env,HHSM_MECH_ASCON_HASH256,parts,part_lens,3,&params,out,sizeof(out),&out_len));
    CHECK(out_len==32U);

    hhsm_mechanism_params_init(&params);
    params.output_length=32U;
    CHECK(stream_digest(&env,HHSM_MECH_SHA3_SHAKE128,parts,part_lens,3,&params,out,sizeof(out),&out_len));
    CHECK(bytes_equal_hex(out,out_len,"5881092dd818bf5cf8a3ddb793fbcba74097d5c526a6d35f97b83351940f2cc8"));
    hhsm_mechanism_params_init(&params);
    params.output_length=32U;
    params.custom=(const uint8_t *)"custom";
    params.custom_length=6U;
    CHECK(!stream_digest(&env,HHSM_MECH_KMAC128,parts,part_lens,3,&params,out,sizeof(out),&out_len));

    /* NULL摘要。 */
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_NULL_DIGEST;
    params.kind=HHSM_OPERATION_KIND_DIGEST;
    hhsm_mechanism_operation_t *op=NULL;
    CHECK(hhsm_mechanism_operation_open(env.session,NULL,&params,&op)==HHSM_OK);
    CHECK(hhsm_mechanism_operation_update(op,abc,3U,NULL,0U,NULL)==HHSM_OK);
    out_len=99U;
    CHECK(hhsm_mechanism_operation_final(op,out,sizeof(out),&out_len)==HHSM_OK);
    CHECK(out_len==0U);
    CHECK(hhsm_mechanism_operation_abort(op)==HHSM_OK);

    /* HMAC-SHA256 RFC4231 Test Case 2。 */
    const uint8_t hmac_key[]={'J','e','f','e'};
    const uint8_t hmac_msg[]="what do ya want for nothing?";
    hhsm_object_t *hmac_obj=NULL;
    CHECK(import_secret_key(&env,HHSM_MECH_HMAC_SHA256,HHSM_MECH_HMAC_SHA256,
            HHSM_OBJECT_USAGE_SIGN|HHSM_OBJECT_USAGE_VERIFY,hmac_key,sizeof(hmac_key),"HMACKey",&hmac_obj));
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_HMAC_SHA256;
    params.kind=HHSM_OPERATION_KIND_SIGN;
    CHECK(hhsm_mechanism_operation_open(env.session,hmac_obj,&params,&op)==HHSM_OK);
    CHECK(hhsm_mechanism_operation_update(op,hmac_msg,5U,NULL,0U,NULL)==HHSM_OK);
    CHECK(hhsm_mechanism_operation_update(op,hmac_msg+5U,sizeof(hmac_msg)-1U-5U,NULL,0U,NULL)==HHSM_OK);
    CHECK(hhsm_mechanism_operation_final(op,out,sizeof(out),&out_len)==HHSM_OK);
    CHECK(hhsm_mechanism_operation_abort(op)==HHSM_OK);
    CHECK(bytes_equal_hex(out,out_len,"5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843"));

    uint8_t expect_tag[32];
    size_t expect_tag_len=0U;
    CHECK(hex_to_bytes("5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843",expect_tag,sizeof(expect_tag),&expect_tag_len));
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_HMAC_SHA256;
    params.kind=HHSM_OPERATION_KIND_VERIFY;
    params.tag=expect_tag;
    params.tag_length=expect_tag_len;
    CHECK(hhsm_mechanism_operation_open(env.session,hmac_obj,&params,&op)==HHSM_OK);
    CHECK(hhsm_mechanism_operation_update(op,hmac_msg,sizeof(hmac_msg)-1U,NULL,0U,NULL)==HHSM_OK);
    CHECK(hhsm_mechanism_operation_final(op,out,sizeof(out),&out_len)==HHSM_OK);
    CHECK(out_len==0U);
    CHECK(hhsm_mechanism_operation_abort(op)==HHSM_OK);
    expect_tag[0]^=1U;
    CHECK(hhsm_mechanism_operation_open(env.session,hmac_obj,&params,&op)==HHSM_OK);
    CHECK(hhsm_mechanism_operation_update(op,hmac_msg,sizeof(hmac_msg)-1U,NULL,0U,NULL)==HHSM_OK);
    CHECK(hhsm_mechanism_operation_final(op,out,sizeof(out),&out_len)==HHSM_ERR_AUTHENTICATION);
    CHECK(out_len==0U);
    CHECK(hhsm_mechanism_operation_abort(op)==HHSM_OK);

    /* CMAC AES-128空消息NIST向量。 */
    uint8_t cmac_key_bytes[16];
    size_t cmac_key_len=0U;
    CHECK(hex_to_bytes("2b7e151628aed2a6abf7158809cf4f3c",cmac_key_bytes,sizeof(cmac_key_bytes),&cmac_key_len));
    hhsm_object_t *cmac_key=NULL;
    CHECK(import_secret_key(&env,HHSM_MECH_CMAC_AES,HHSM_MECH_CMAC_AES,HHSM_OBJECT_USAGE_SIGN,
            cmac_key_bytes,cmac_key_len,"CMACKey",&cmac_key));
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_CMAC_AES;
    params.kind=HHSM_OPERATION_KIND_SIGN;
    CHECK(hhsm_mechanism_operation_open(env.session,cmac_key,&params,&op)==HHSM_OK);
    CHECK(hhsm_mechanism_operation_final(op,out,sizeof(out),&out_len)==HHSM_OK);
    CHECK(hhsm_mechanism_operation_abort(op)==HHSM_OK);
    CHECK(bytes_equal_hex(out,out_len,"bb1d6929e95937287fa37d129b756746"));

    /* GMAC AES-128零密钥/零IV空消息。 */
    uint8_t zero16[16]={0};
    uint8_t zero12[12]={0};
    hhsm_object_t *gmac_key=NULL;
    CHECK(import_secret_key(&env,HHSM_MECH_GMAC_AES,HHSM_MECH_GMAC_AES,HHSM_OBJECT_USAGE_SIGN,
            zero16,sizeof(zero16),"GMACKey",&gmac_key));
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_GMAC_AES;
    params.kind=HHSM_OPERATION_KIND_SIGN;
    params.nonce=zero12;
    params.nonce_length=sizeof(zero12);
    CHECK(hhsm_mechanism_operation_open(env.session,gmac_key,&params,&op)==HHSM_OK);
    CHECK(hhsm_mechanism_operation_final(op,out,sizeof(out),&out_len)==HHSM_OK);
    CHECK(hhsm_mechanism_operation_abort(op)==HHSM_OK);
    CHECK(bytes_equal_hex(out,out_len,"58e2fccefa7e3061367f1d57a4e7455a"));

    /* Poly1305 RFC7539。 */
    uint8_t poly_key_bytes[32];
    size_t poly_key_len=0U;
    CHECK(hex_to_bytes("85d6be7857556d337f4452fe42d506a80103808afb0db2fd4abff6af4149f51b",poly_key_bytes,sizeof(poly_key_bytes),&poly_key_len));
    const uint8_t poly_msg[]="Cryptographic Forum Research Group";
    hhsm_object_t *poly_key=NULL;
    CHECK(import_secret_key(&env,HHSM_MECH_POLY1305,HHSM_MECH_POLY1305,HHSM_OBJECT_USAGE_SIGN,
            poly_key_bytes,poly_key_len,"PolyKey",&poly_key));
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_POLY1305;
    params.kind=HHSM_OPERATION_KIND_SIGN;
    CHECK(hhsm_mechanism_operation_open(env.session,poly_key,&params,&op)==HHSM_OK);
    CHECK(hhsm_mechanism_operation_update(op,poly_msg,sizeof(poly_msg)-1U,NULL,0U,NULL)==HHSM_OK);
    CHECK(hhsm_mechanism_operation_final(op,out,sizeof(out),&out_len)==HHSM_OK);
    CHECK(hhsm_mechanism_operation_abort(op)==HHSM_OK);
    CHECK(bytes_equal_hex(out,out_len,"a8061dc1305136c6c22b8baf0c0127a9"));

    /* KMAC128生成/验签（含定制串与分段输入）。 */
    hhsm_object_t *kmac_key=NULL;
    CHECK(import_secret_key(&env,HHSM_MECH_KMAC128,HHSM_MECH_KMAC128,HHSM_OBJECT_USAGE_SIGN|HHSM_OBJECT_USAGE_VERIFY,
            poly_key_bytes,32U,"KMACKey",&kmac_key));
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_KMAC128;
    params.kind=HHSM_OPERATION_KIND_SIGN;
    params.output_length=32U;
    params.custom=(const uint8_t *)"custom";
    params.custom_length=6U;
    CHECK(hhsm_mechanism_operation_open(env.session,kmac_key,&params,&op)==HHSM_OK);
    CHECK(hhsm_mechanism_operation_update(op,abc,1U,NULL,0U,NULL)==HHSM_OK);
    CHECK(hhsm_mechanism_operation_update(op,abc+1U,2U,NULL,0U,NULL)==HHSM_OK);
    CHECK(hhsm_mechanism_operation_final(op,out,sizeof(out),&out_len)==HHSM_OK);
    CHECK(out_len==32U);
    uint8_t kmac_tag[32];
    memcpy(kmac_tag,out,32U);
    CHECK(hhsm_mechanism_operation_abort(op)==HHSM_OK);
    params.kind=HHSM_OPERATION_KIND_VERIFY;
    params.tag=kmac_tag;
    params.tag_length=32U;
    CHECK(hhsm_mechanism_operation_open(env.session,kmac_key,&params,&op)==HHSM_OK);
    CHECK(hhsm_mechanism_operation_update(op,abc,3U,NULL,0U,NULL)==HHSM_OK);
    CHECK(hhsm_mechanism_operation_final(op,out,sizeof(out),&out_len)==HHSM_OK);
    CHECK(hhsm_mechanism_operation_abort(op)==HHSM_OK);

    /* UMAC一次性计算与校验。 */
    hhsm_object_t *umac_key=NULL;
    CHECK(import_secret_key(&env,HHSM_MECH_UMAC,HHSM_MECH_UMAC,HHSM_OBJECT_USAGE_SIGN|HHSM_OBJECT_USAGE_VERIFY,
            zero16,16U,"UMACKey",&umac_key));
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_UMAC;
    params.kind=HHSM_OPERATION_KIND_SIGN;
    params.nonce=zero12;
    params.nonce_length=12U;
    params.tag_size=8U;
    CHECK(hhsm_mechanism_operation_open(env.session,umac_key,&params,&op)==HHSM_OK);
    CHECK(hhsm_mechanism_operation_update(op,abc,3U,NULL,0U,NULL)==HHSM_OK);
    CHECK(hhsm_mechanism_operation_final(op,out,sizeof(out),&out_len)==HHSM_OK);
    CHECK(out_len==8U);
    uint8_t umac_tag[8];
    memcpy(umac_tag,out,8U);
    CHECK(hhsm_mechanism_operation_abort(op)==HHSM_OK);
    params.kind=HHSM_OPERATION_KIND_VERIFY;
    params.tag=umac_tag;
    params.tag_length=8U;
    CHECK(hhsm_mechanism_operation_open(env.session,umac_key,&params,&op)==HHSM_OK);
    CHECK(hhsm_mechanism_operation_update(op,abc,3U,NULL,0U,NULL)==HHSM_OK);
    CHECK(hhsm_mechanism_operation_final(op,out,sizeof(out),&out_len)==HHSM_OK);
    CHECK(hhsm_mechanism_operation_abort(op)==HHSM_OK);

    CHECK(hhsm_object_close(hmac_obj)==HHSM_OK);
    CHECK(hhsm_object_close(cmac_key)==HHSM_OK);
    CHECK(hhsm_object_close(gmac_key)==HHSM_OK);
    CHECK(hhsm_object_close(poly_key)==HHSM_OK);
    CHECK(hhsm_object_close(kmac_key)==HHSM_OK);
    CHECK(hhsm_object_close(umac_key)==HHSM_OK);
    CHECK(env_destroy(&env));
    return true;
}

static bool run_cipher_stream(Env *env,hhsm_object_t *key,hhsm_mechanism_t mech,hhsm_operation_kind_t kind,
        const hhsm_mechanism_params_t *base_params,const uint8_t *input,size_t input_length,
        uint8_t *output,size_t output_capacity,size_t *output_length,uint8_t *tag_out,size_t *tag_out_length)
{
    hhsm_mechanism_params_t params=*base_params;
    params.mechanism=mech;
    params.kind=kind;
    params.tag_out=tag_out;
    params.tag_out_capacity=(tag_out!=NULL)?16U:0U;
    params.tag_out_length=tag_out_length;
    hhsm_mechanism_operation_t *op=NULL;
    if(hhsm_mechanism_operation_open(env->session,key,&params,&op)!=HHSM_OK) return false;
    size_t total=0U;
    size_t mid=input_length/2U;
    size_t part1=0U,part2=0U;
    if(hhsm_mechanism_operation_update(op,input,mid,output,output_capacity,&part1)!=HHSM_OK)
    {
        (void)hhsm_mechanism_operation_abort(op);
        return false;
    }
    total+=part1;
    if(hhsm_mechanism_operation_update(op,input+mid,input_length-mid,output+total,output_capacity-total,&part2)!=HHSM_OK)
    {
        (void)hhsm_mechanism_operation_abort(op);
        return false;
    }
    total+=part2;
    size_t final_len=0U;
    hhsm_error_t err=hhsm_mechanism_operation_final(op,output+total,output_capacity-total,&final_len);
    (void)hhsm_mechanism_operation_abort(op);
    if(err!=HHSM_OK) return false;
    *output_length=total+final_len;
    return true;
}

static bool test_cipher_and_aead()
{
    Env env;
    CHECK(env_init(&env,false,0U));
    uint8_t key[32],iv[12],pt[64],ct[128],dec[128],out[128],tag[16];
    size_t len=0U;
    hhsm_mechanism_params_t params;
    hhsm_mechanism_params_init(&params);

    /* AES-256-GCM NIST向量。 */
    memset(key,0,sizeof(key)); memset(iv,0,sizeof(iv)); memset(pt,0,sizeof(pt));
    uint8_t expect_ct[16];
    size_t expect_ct_len=0U;
    CHECK(hex_to_bytes("cea7403d4d606b6e074ec5d3baf39d18",expect_ct,sizeof(expect_ct),&expect_ct_len));
    hhsm_object_t *gcm_key=NULL;
    CHECK(import_secret_key(&env,HHSM_MECH_AES_GCM,HHSM_MECH_AES_GCM,
            HHSM_OBJECT_USAGE_ENCRYPT|HHSM_OBJECT_USAGE_DECRYPT,key,32U,"GCMKey",&gcm_key));
    params.nonce=iv; params.nonce_length=sizeof(iv);
    params.aad=(const uint8_t *)"aad"; params.aad_length=3U;
    size_t out_len=0U;
    CHECK(run_cipher_stream(&env,gcm_key,HHSM_MECH_AES_GCM,HHSM_OPERATION_KIND_ENCRYPT,&params,pt,16U,ct,sizeof(ct),&out_len,tag,&len));
    CHECK(out_len==16U && len==16U);
    /* 无AAD KAT */
    params.aad=NULL; params.aad_length=0U;
    CHECK(run_cipher_stream(&env,gcm_key,HHSM_MECH_AES_GCM,HHSM_OPERATION_KIND_ENCRYPT,&params,pt,16U,ct,sizeof(ct),&out_len,tag,&len));
    CHECK(out_len==16U && len==16U);
    CHECK(bytes_equal_hex(ct,16U,"cea7403d4d606b6e074ec5d3baf39d18"));
    CHECK(bytes_equal_hex(tag,16U,"d0d1c8a799996bf0265b98b5d48ab919"));
    params.tag=tag; params.tag_length=len;
    CHECK(run_cipher_stream(&env,gcm_key,HHSM_MECH_AES_GCM,HHSM_OPERATION_KIND_DECRYPT,&params,ct,16U,dec,sizeof(dec),&out_len,NULL,NULL));
    CHECK(out_len==16U && memcmp(dec,pt,16U)==0);
    uint8_t bad_tag[16]; memcpy(bad_tag,tag,16U); bad_tag[0]^=1U;
    params.tag=bad_tag;
    memset(dec,0xAA,sizeof(dec));
    CHECK(!run_cipher_stream(&env,gcm_key,HHSM_MECH_AES_GCM,HHSM_OPERATION_KIND_DECRYPT,&params,ct,16U,dec,sizeof(dec),&out_len,NULL,NULL));
    for(size_t i=0;i<sizeof(dec);i++) CHECK(dec[i]==0U);
    /* 操作状态机：final后不可再update/final */
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_SHA256;
    params.kind=HHSM_OPERATION_KIND_DIGEST;
    hhsm_mechanism_operation_t *state_op=NULL;
    const uint8_t state_msg[]={'a','b','c'};
    CHECK(hhsm_mechanism_operation_open(env.session,NULL,&params,&state_op)==HHSM_OK);
    CHECK(hhsm_mechanism_operation_update(state_op,state_msg,3U,NULL,0U,NULL)==HHSM_OK);
    uint8_t store_hash[32];
    size_t store_hash_len=0U;
    CHECK(hhsm_mechanism_operation_final(state_op,store_hash,sizeof(store_hash),&store_hash_len)==HHSM_OK);
    CHECK(hhsm_mechanism_operation_update(state_op,state_msg,3U,NULL,0U,NULL)==HHSM_ERR_INVALID_STATE);
    CHECK(hhsm_mechanism_operation_final(state_op,store_hash,sizeof(store_hash),&store_hash_len)==HHSM_ERR_INVALID_STATE);
    CHECK(hhsm_mechanism_operation_abort(state_op)==HHSM_OK);

    /* 一次性object_use AES-GCM（tag_out分离）。 */
    const uint8_t msg[]="hello hsm gcm";
    uint8_t one_ct[64],one_tag[16];
    size_t one_tag_len=0U;
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_AES_GCM;
    params.kind=HHSM_OPERATION_KIND_ENCRYPT;
    params.nonce=iv; params.nonce_length=sizeof(iv);
    params.tag_out=one_tag; params.tag_out_capacity=sizeof(one_tag); params.tag_out_length=&one_tag_len;
    hhsm_object_operation_request_t req;
    hhsm_object_operation_request_init(&req);
    req.kind=HHSM_OPERATION_KIND_ENCRYPT;
    req.mechanism=HHSM_MECH_AES_GCM;
    req.parameters=&params;
    req.input=msg; req.input_length=sizeof(msg)-1U;
    req.output=one_ct; req.output_capacity=sizeof(one_ct); req.output_length=&out_len;
    CHECK(hhsm_object_use(gcm_key,&req)==HHSM_OK);
    CHECK(out_len==sizeof(msg)-1U && one_tag_len==16U);
    /* 一次性解密 */
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_AES_GCM;
    params.kind=HHSM_OPERATION_KIND_DECRYPT;
    params.nonce=iv; params.nonce_length=sizeof(iv);
    params.tag=one_tag; params.tag_length=one_tag_len;
    req.kind=HHSM_OPERATION_KIND_DECRYPT;
    req.parameters=&params;
    req.input=one_ct; req.input_length=out_len;
    req.output=dec; req.output_capacity=sizeof(dec);
    CHECK(hhsm_object_use(gcm_key,&req)==HHSM_OK);
    CHECK(out_len==sizeof(msg)-1U && memcmp(dec,msg,sizeof(msg)-1U)==0);

    /* AES-CBC NIST向量与分段。 */
    uint8_t cbc_key[16],cbc_iv[16],cbc_pt[16],cbc_ct[16];
    size_t tmp_len=0U;
    CHECK(hex_to_bytes("2b7e151628aed2a6abf7158809cf4f3c",cbc_key,sizeof(cbc_key),&tmp_len));
    CHECK(hex_to_bytes("000102030405060708090a0b0c0d0e0f",cbc_iv,sizeof(cbc_iv),&tmp_len));
    CHECK(hex_to_bytes("6bc1bee22e409f96e93d7e117393172a",cbc_pt,sizeof(cbc_pt),&tmp_len));
    hhsm_object_t *cbc_key_obj=NULL;
    CHECK(import_secret_key(&env,HHSM_MECH_AES_CBC,HHSM_MECH_AES_CBC,
            HHSM_OBJECT_USAGE_ENCRYPT|HHSM_OBJECT_USAGE_DECRYPT,cbc_key,16U,"CBCKey",&cbc_key_obj));
    hhsm_mechanism_params_init(&params);
    params.iv=cbc_iv; params.iv_length=sizeof(cbc_iv);
    CHECK(run_cipher_stream(&env,cbc_key_obj,HHSM_MECH_AES_CBC,HHSM_OPERATION_KIND_ENCRYPT,&params,
            cbc_pt,16U,cbc_ct,16U,&out_len,NULL,NULL));
    CHECK(out_len==16U && bytes_equal_hex(cbc_ct,16U,"7649abac8119b246cee98e9b12e9197d"));
    CHECK(run_cipher_stream(&env,cbc_key_obj,HHSM_MECH_AES_CBC,HHSM_OPERATION_KIND_DECRYPT,&params,
            cbc_ct,16U,dec,16U,&out_len,NULL,NULL));
    CHECK(out_len==16U && memcmp(dec,cbc_pt,16U)==0);
    /* 非整块失败关闭 */
    CHECK(!run_cipher_stream(&env,cbc_key_obj,HHSM_MECH_AES_CBC,HHSM_OPERATION_KIND_ENCRYPT,&params,
            cbc_pt,15U,ct,sizeof(ct),&out_len,NULL,NULL));

    /* AES-CTR NIST向量 */
    uint8_t ctr_iv[16],ctr_pt[16],ctr_ct[16];
    CHECK(hex_to_bytes("f0f1f2f3f4f5f6f7f8f9fafbfcfdfeff",ctr_iv,sizeof(ctr_iv),&tmp_len));
    CHECK(hex_to_bytes("6bc1bee22e409f96e93d7e117393172a",ctr_pt,sizeof(ctr_pt),&tmp_len));
    hhsm_object_t *ctr_key_obj=NULL;
    CHECK(import_secret_key(&env,HHSM_MECH_AES_CTR,HHSM_MECH_AES_CTR,
            HHSM_OBJECT_USAGE_ENCRYPT|HHSM_OBJECT_USAGE_DECRYPT,cbc_key,16U,"CTRKey",&ctr_key_obj));
    hhsm_mechanism_params_init(&params);
    params.iv=ctr_iv; params.iv_length=sizeof(ctr_iv);
    CHECK(run_cipher_stream(&env,ctr_key_obj,HHSM_MECH_AES_CTR,HHSM_OPERATION_KIND_ENCRYPT,&params,
            ctr_pt,16U,ctr_ct,16U,&out_len,NULL,NULL));
    CHECK(out_len==16U && bytes_equal_hex(ctr_ct,16U,"874d6191b620e3261bef6864990db6ce"));

    /* AES密钥包装RFC3394 */
    uint8_t kek[16],kek_data[16],wrapped[32],unwrapped[32];
    size_t wrap_len=0U,unwrap_len=0U;
    CHECK(hex_to_bytes("000102030405060708090a0b0c0d0e0f",kek,sizeof(kek),&tmp_len));
    CHECK(hex_to_bytes("00112233445566778899aabbccddeeff",kek_data,sizeof(kek_data),&tmp_len));
    hhsm_object_t *wrap_key=NULL;
    CHECK(import_secret_key(&env,HHSM_MECH_AES_KEY_WRAP,HHSM_MECH_AES_KEY_WRAP,
            HHSM_OBJECT_USAGE_WRAP|HHSM_OBJECT_USAGE_UNWRAP,kek,16U,"AESWrap",&wrap_key));
    hhsm_object_operation_request_init(&req);
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_AES_KEY_WRAP;
    params.kind=HHSM_OPERATION_KIND_WRAP;
    req.kind=HHSM_OPERATION_KIND_WRAP;
    req.mechanism=HHSM_MECH_AES_KEY_WRAP;
    req.parameters=&params;
    req.input=kek_data; req.input_length=16U;
    req.output=wrapped; req.output_capacity=sizeof(wrapped); req.output_length=&wrap_len;
    CHECK(hhsm_object_use(wrap_key,&req)==HHSM_OK);
    CHECK(bytes_equal_hex(wrapped,wrap_len,"1fa68b0a8112b447aef34bd8fb5a7b829d3e862371d2cfe5"));
    params.kind=HHSM_OPERATION_KIND_UNWRAP;
    req.kind=HHSM_OPERATION_KIND_UNWRAP;
    req.input=wrapped; req.input_length=wrap_len;
    req.output=unwrapped; req.output_capacity=sizeof(unwrapped); req.output_length=&unwrap_len;
    CHECK(hhsm_object_use(wrap_key,&req)==HHSM_OK);
    CHECK(unwrap_len==16U && memcmp(unwrapped,kek_data,16U)==0);

    /* ChaCha20-Poly1305 RFC8439向量 */
    uint8_t cc_key[32],cc_nonce[12],cc_aad[12];
    uint8_t cc_pt[114],cc_expect_ct[114],cc_tag_expect[16],cc_ct[114],cc_tag[16];
    size_t cc_pt_len=0U,cc_ct_expect_len=0U,cc_tag_expect_len=0U;
    CHECK(hex_to_bytes("808182838485868788898a8b8c8d8e8f909192939495969798999a9b9c9d9e9f",cc_key,sizeof(cc_key),&tmp_len));
    CHECK(hex_to_bytes("070000004041424344454647",cc_nonce,sizeof(cc_nonce),&tmp_len));
    CHECK(hex_to_bytes("50515253c0c1c2c3c4c5c6c7",cc_aad,sizeof(cc_aad),&tmp_len));
    const char *cc_text="Ladies and Gentlemen of the class of '99: If I could offer you only one tip for the future, sunscreen would be it.";
    cc_pt_len=strlen(cc_text);
    memcpy(cc_pt,cc_text,cc_pt_len);
    CHECK(hex_to_bytes("d31a8d34648e60db7b86afbc53ef7ec2a4aded51296e08fea9e2b5a736ee62d63dbea45e8ca9671282fafb69da92728b1a71de0a9e060b2905d6a5b67ecd3b3692ddbd7f2d778b8c9803aee328091b58fab324e4fad675945585808b4831d7bc3ff4def08e4b7a9de576d26586cec64b6116",cc_expect_ct,sizeof(cc_expect_ct),&cc_ct_expect_len));
    CHECK(hex_to_bytes("1ae10b594f09e26a7e902ecbd0600691",cc_tag_expect,sizeof(cc_tag_expect),&cc_tag_expect_len));
    hhsm_object_t *cc_obj=NULL;
    CHECK(import_secret_key(&env,HHSM_MECH_CHACHA20_POLY1305,HHSM_MECH_CHACHA20_POLY1305,
            HHSM_OBJECT_USAGE_ENCRYPT|HHSM_OBJECT_USAGE_DECRYPT,cc_key,32U,"CCKey",&cc_obj));
    hhsm_mechanism_params_init(&params);
    params.nonce=cc_nonce; params.nonce_length=sizeof(cc_nonce);
    params.aad=cc_aad; params.aad_length=sizeof(cc_aad);
    CHECK(run_cipher_stream(&env,cc_obj,HHSM_MECH_CHACHA20_POLY1305,HHSM_OPERATION_KIND_ENCRYPT,&params,
            cc_pt,cc_pt_len,cc_ct,sizeof(cc_ct),&out_len,cc_tag,&len));
    CHECK(out_len==cc_ct_expect_len && len==16U);
    CHECK(memcmp(cc_ct,cc_expect_ct,cc_ct_expect_len)==0);
    CHECK(memcmp(cc_tag,cc_tag_expect,16U)==0);
    params.tag=cc_tag; params.tag_length=16U;
    CHECK(run_cipher_stream(&env,cc_obj,HHSM_MECH_CHACHA20_POLY1305,HHSM_OPERATION_KIND_DECRYPT,&params,
            cc_ct,cc_ct_expect_len,dec,sizeof(dec),&out_len,NULL,NULL));
    CHECK(out_len==cc_pt_len && memcmp(dec,cc_pt,cc_pt_len)==0);

    /* CCM/GCM-SIV/ASCON/ARIA/Camellia/SM4往返 */
    struct AeadRound { hhsm_mechanism_t mech; uint8_t key_len; uint8_t nonce_len; };
    const AeadRound rounds[]={
        {HHSM_MECH_AES_CCM,16,12},
        {HHSM_MECH_AES_GCM_SIV,16,12},
        {HHSM_MECH_ASCON_AEAD128,16,16},
        {HHSM_MECH_ARIA_GCM,16,12},
        {HHSM_MECH_CAMELLIA_GCM,16,12},
        {HHSM_MECH_SM4_GCM,16,12},
        {HHSM_MECH_SM4_CCM,16,12}
    };
    for(size_t i=0;i<sizeof(rounds)/sizeof(rounds[0]);i++)
    {
        uint8_t rkey[32],rnonce[16],rpt[23],rct[64],rtag[16],rdec[64];
        for(size_t j=0;j<sizeof(rkey);j++) rkey[j]=(uint8_t)(j*3U+1U+i);
        for(size_t j=0;j<sizeof(rnonce);j++) rnonce[j]=(uint8_t)(j+7U+i);
        for(size_t j=0;j<sizeof(rpt);j++) rpt[j]=(uint8_t)(j*5U+3U);
        hhsm_object_t *rkey_obj=NULL;
        CHECK(import_secret_key(&env,rounds[i].mech,rounds[i].mech,
                HHSM_OBJECT_USAGE_ENCRYPT|HHSM_OBJECT_USAGE_DECRYPT,rkey,rounds[i].key_len,"RoundKey",&rkey_obj));
        hhsm_mechanism_params_init(&params);
        params.nonce=rnonce; params.nonce_length=rounds[i].nonce_len;
        params.aad=(const uint8_t *)"ad"; params.aad_length=2U;
        size_t tag_len=0U;
        CHECK(run_cipher_stream(&env,rkey_obj,rounds[i].mech,HHSM_OPERATION_KIND_ENCRYPT,&params,
                rpt,sizeof(rpt),rct,sizeof(rct),&out_len,rtag,&tag_len));
        CHECK(out_len==sizeof(rpt) && tag_len==16U);
        params.tag=rtag; params.tag_length=tag_len;
        CHECK(run_cipher_stream(&env,rkey_obj,rounds[i].mech,HHSM_OPERATION_KIND_DECRYPT,&params,
                rct,out_len,rdec,sizeof(rdec),&out_len,NULL,NULL));
        CHECK(out_len==sizeof(rpt) && memcmp(rdec,rpt,sizeof(rpt))==0);
        CHECK(hhsm_object_close(rkey_obj)==HHSM_OK);
    }

    CHECK(hhsm_object_close(gcm_key)==HHSM_OK);
    CHECK(hhsm_object_close(cbc_key_obj)==HHSM_OK);
    CHECK(hhsm_object_close(ctr_key_obj)==HHSM_OK);
    CHECK(hhsm_object_close(wrap_key)==HHSM_OK);
    CHECK(hhsm_object_close(cc_obj)==HHSM_OK);
    CHECK(env_destroy(&env));

    /* 弱/旧算法：默认拒绝，显式启用后DES/RC4/Blowfish可用。 */
    Env legacy;
    CHECK(env_init(&legacy,false,HHSM_MECHANISM_POLICY_ALLOW_WEAK|HHSM_MECHANISM_POLICY_ALLOW_LEGACY));
    uint8_t des_key[8]={1,2,3,4,5,6,7,8};
    uint8_t des_iv[8]={8,7,6,5,4,3,2,1};
    uint8_t des_pt[8]={1,2,3,4,5,6,7,8};
    uint8_t des_ct[8],des_dec[8];
    hhsm_object_t *des_obj=NULL;
    CHECK(import_secret_key(&legacy,HHSM_MECH_DES_CBC,HHSM_MECH_DES_CBC,
            HHSM_OBJECT_USAGE_ENCRYPT|HHSM_OBJECT_USAGE_DECRYPT,des_key,8U,"DESKey",&des_obj));
    hhsm_mechanism_params_init(&params);
    params.iv=des_iv; params.iv_length=8U;
    CHECK(run_cipher_stream(&legacy,des_obj,HHSM_MECH_DES_CBC,HHSM_OPERATION_KIND_ENCRYPT,&params,
            des_pt,8U,des_ct,8U,&out_len,NULL,NULL));
    CHECK(run_cipher_stream(&legacy,des_obj,HHSM_MECH_DES_CBC,HHSM_OPERATION_KIND_DECRYPT,&params,
            des_ct,8U,des_dec,8U,&out_len,NULL,NULL));
    CHECK(out_len==8U && memcmp(des_dec,des_pt,8U)==0);
    uint8_t rc4_key[16]={1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16};
    uint8_t rc4_ct[16],rc4_pt[16];
    hhsm_object_t *rc4_obj=NULL;
    CHECK(import_secret_key(&legacy,HHSM_MECH_RC4,HHSM_MECH_RC4,
            HHSM_OBJECT_USAGE_ENCRYPT|HHSM_OBJECT_USAGE_DECRYPT,rc4_key,16U,"RC4Key",&rc4_obj));
    hhsm_mechanism_params_init(&params);
    CHECK(run_cipher_stream(&legacy,rc4_obj,HHSM_MECH_RC4,HHSM_OPERATION_KIND_ENCRYPT,&params,
            rc4_key,16U,rc4_ct,16U,&out_len,NULL,NULL));
    CHECK(run_cipher_stream(&legacy,rc4_obj,HHSM_MECH_RC4,HHSM_OPERATION_KIND_DECRYPT,&params,
            rc4_ct,16U,rc4_pt,16U,&out_len,NULL,NULL));
    CHECK(out_len==16U && memcmp(rc4_pt,rc4_key,16U)==0);
    CHECK(hhsm_object_close(des_obj)==HHSM_OK);
    CHECK(hhsm_object_close(rc4_obj)==HHSM_OK);
    CHECK(env_destroy(&legacy));
    return true;
}

static bool test_kdf_rng_drbg()
{
    Env env;
    CHECK(env_init(&env,false,0U));
    uint8_t out[256],out2[256];
    size_t out_len=0U;
    hhsm_mechanism_params_t params;
    hhsm_mechanism_operation_t *op=NULL;

    /* HKDF RFC5869 Test Case 1（无密钥对象，输入IKM）。 */
    uint8_t ikm[22],salt[13],info[10];
    memset(ikm,0x0b,sizeof(ikm));
    for(size_t i=0;i<sizeof(salt);i++) salt[i]=(uint8_t)i;
    for(size_t i=0;i<sizeof(info);i++) info[i]=(uint8_t)(0xf0+i);
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_HKDF;
    params.kind=HHSM_OPERATION_KIND_DERIVE;
    params.hash=HHSM_HASH_SHA256;
    params.salt=salt; params.salt_length=sizeof(salt);
    params.info=info; params.info_length=sizeof(info);
    params.output_length=42U;
    CHECK(hhsm_mechanism_operation_open(env.session,NULL,&params,&op)==HHSM_OK);
    CHECK(hhsm_mechanism_operation_update(op,ikm,sizeof(ikm),NULL,0U,NULL)==HHSM_OK);
    CHECK(hhsm_mechanism_operation_final(op,out,sizeof(out),&out_len)==HHSM_OK);
    CHECK(hhsm_mechanism_operation_abort(op)==HHSM_OK);
    CHECK(bytes_equal_hex(out,out_len,"3cb25f25faacd57a90434f64d0362f2a2d2d0a90cf1a5a4c5db02d56ecc4c5bf34007208d5b887185865"));

    /* HKDF带密钥对象 */
    hhsm_object_t *hkdf_key=NULL;
    CHECK(import_secret_key(&env,HHSM_MECH_HKDF,HHSM_MECH_HKDF,HHSM_OBJECT_USAGE_DERIVE,
            ikm,sizeof(ikm),"HKDFKey",&hkdf_key));
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_HKDF;
    params.kind=HHSM_OPERATION_KIND_DERIVE;
    params.hash=HHSM_HASH_SHA256;
    params.salt=salt; params.salt_length=sizeof(salt);
    params.info=info; params.info_length=sizeof(info);
    params.output_length=42U;
    CHECK(hhsm_mechanism_operation_open(env.session,hkdf_key,&params,&op)==HHSM_OK);
    CHECK(hhsm_mechanism_operation_final(op,out2,sizeof(out2),&out_len)==HHSM_OK);
    CHECK(hhsm_mechanism_operation_abort(op)==HHSM_OK);
    CHECK(out_len==42U && memcmp(out,out2,42U)==0);
    /* 策略：错误机制/错误用途 */
    params.mechanism=HHSM_MECH_AES_GCM;
    params.kind=HHSM_OPERATION_KIND_ENCRYPT;
    CHECK(hhsm_mechanism_operation_open(env.session,hkdf_key,&params,&op)==HHSM_ERR_POLICY);
    CHECK(hhsm_object_close(hkdf_key)==HHSM_OK);

    /* PBKDF2 RFC6070（SHA1弱摘要默认拒绝，显式启用后匹配向量）。 */
    const uint8_t password[]="password";
    const uint8_t pb_salt[]="salt";
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_PBKDF2;
    params.kind=HHSM_OPERATION_KIND_DERIVE;
    params.hash=HHSM_HASH_SHA1;
    params.iterations=2U;
    params.salt=pb_salt; params.salt_length=4U;
    params.output_length=20U;
    CHECK(hhsm_mechanism_operation_open(env.session,NULL,&params,&op)==HHSM_ERR_POLICY);
    Env pbkdf_legacy;
    CHECK(env_init(&pbkdf_legacy,false,HHSM_MECHANISM_POLICY_ALLOW_WEAK));
    op=NULL;
    CHECK(hhsm_mechanism_operation_open(pbkdf_legacy.session,NULL,&params,&op)==HHSM_OK);
    CHECK(hhsm_mechanism_operation_update(op,password,8U,NULL,0U,NULL)==HHSM_OK);
    CHECK(hhsm_mechanism_operation_final(op,out,sizeof(out),&out_len)==HHSM_OK);
    CHECK(hhsm_mechanism_operation_abort(op)==HHSM_OK);
    CHECK(bytes_equal_hex(out,out_len,"ea6c014dc72d6f8ccd1ed92ace1d41f0d8de8957"));
    CHECK(env_destroy(&pbkdf_legacy));

    /* PBKDF2 SHA256基本确定性 */
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_PBKDF2;
    params.kind=HHSM_OPERATION_KIND_DERIVE;
    params.hash=HHSM_HASH_SHA256;
    params.iterations=3U;
    params.salt=pb_salt; params.salt_length=4U;
    params.output_length=32U;
    CHECK(hhsm_mechanism_operation_open(env.session,NULL,&params,&op)==HHSM_OK);
    CHECK(hhsm_mechanism_operation_update(op,password,8U,NULL,0U,NULL)==HHSM_OK);
    CHECK(hhsm_mechanism_operation_final(op,out,sizeof(out),&out_len)==HHSM_OK);
    CHECK(hhsm_mechanism_operation_abort(op)==HHSM_OK);
    CHECK(out_len==32U);

    /* scrypt RFC7914 Test Vector 1（N=16,r=1,p=1）。 */
    const uint8_t scrypt_salt[]="NaCl";
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_SCRYPT;
    params.kind=HHSM_OPERATION_KIND_DERIVE;
    params.n=16U; params.r=1U; params.p=1U;
    params.salt=scrypt_salt; params.salt_length=4U;
    params.output_length=64U;
    CHECK(hhsm_mechanism_operation_open(env.session,NULL,&params,&op)==HHSM_OK);
    CHECK(hhsm_mechanism_operation_update(op,password,8U,NULL,0U,NULL)==HHSM_OK);
    CHECK(hhsm_mechanism_operation_final(op,out,sizeof(out),&out_len)==HHSM_OK);
    CHECK(hhsm_mechanism_operation_abort(op)==HHSM_OK);
    CHECK(bytes_equal_hex(out,out_len,"aec6b7483ed26e08802b41f4032086a0e886be7ac48fcfd92ff0cef8109752f4ac74b077263256a65a99701b7a304d46611c8aa391e799ce10a27753e7e9c09a"));

    /* Argon2三种类型确定性且互不相同。 */
    uint8_t a_salt[8]={1,2,3,4,5,6,7,8};
    uint8_t argon_out[3][32];
    const hhsm_mechanism_t argon_types[3]={HHSM_MECH_ARGON2_D,HHSM_MECH_ARGON2_I,HHSM_MECH_ARGON2_ID};
    for(size_t i=0;i<3;i++)
    {
        hhsm_mechanism_params_init(&params);
        params.mechanism=argon_types[i];
        params.kind=HHSM_OPERATION_KIND_DERIVE;
        params.salt=a_salt; params.salt_length=sizeof(a_salt);
        params.memory_cost=32U; params.iterations=2U; params.parallelism=1U;
        params.output_length=32U;
        CHECK(hhsm_mechanism_operation_open(env.session,NULL,&params,&op)==HHSM_OK);
        CHECK(hhsm_mechanism_operation_update(op,password,8U,NULL,0U,NULL)==HHSM_OK);
        CHECK(hhsm_mechanism_operation_final(op,argon_out[i],32U,&out_len)==HHSM_OK);
        CHECK(hhsm_mechanism_operation_abort(op)==HHSM_OK);
        CHECK(out_len==32U);
    }
    CHECK(memcmp(argon_out[0],argon_out[1],32U)!=0U);
    CHECK(memcmp(argon_out[0],argon_out[2],32U)!=0U);
    CHECK(memcmp(argon_out[1],argon_out[2],32U)!=0U);

    /* KDF策略拒绝弱PVK默认配置 */
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_PVKKDF;
    params.kind=HHSM_OPERATION_KIND_DERIVE;
    params.hash=HHSM_HASH_MD5;
    params.salt=pb_salt; params.salt_length=4U;
    params.output_length=16U;
    CHECK(hhsm_mechanism_operation_open(env.session,NULL,&params,&op)==HHSM_ERR_POLICY);

    /* RNG */
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_RANDOM;
    params.kind=HHSM_OPERATION_KIND_RANDOM;
    params.output_length=32U;
    CHECK(hhsm_mechanism_operation_open(env.session,NULL,&params,&op)==HHSM_OK);
    CHECK(hhsm_mechanism_operation_final(op,out,32U,&out_len)==HHSM_OK);
    CHECK(hhsm_mechanism_operation_abort(op)==HHSM_OK);
    CHECK(out_len==32U);
    bool nonzero=false;
    for(size_t i=0;i<32U;i++) if(out[i]!=0U) nonzero=true;
    CHECK(nonzero);

    /* DRBG CTR/HASH/HMAC固定熵/随机数确定性 */
    uint8_t entropy[48],nonce[16];
    for(size_t i=0;i<sizeof(entropy);i++) entropy[i]=(uint8_t)(i+1U);
    for(size_t i=0;i<sizeof(nonce);i++) nonce[i]=(uint8_t)(0x80+i);
    const hhsm_mechanism_t drbg_types[3]={HHSM_MECH_DRBG_CTR,HHSM_MECH_DRBG_HASH,HHSM_MECH_DRBG_HMAC};
    for(size_t i=0;i<3;i++)
    {
        uint8_t drbg_a[32],drbg_b[32];
        for(size_t round=0;round<2U;round++)
        {
            hhsm_mechanism_params_init(&params);
            params.mechanism=drbg_types[i];
            params.kind=HHSM_OPERATION_KIND_RANDOM;
            params.hash=HHSM_HASH_SHA256;
            params.secret=entropy; params.secret_length=sizeof(entropy);
            params.nonce=nonce; params.nonce_length=sizeof(nonce);
            params.output_length=32U;
            CHECK(hhsm_mechanism_operation_open(env.session,NULL,&params,&op)==HHSM_OK);
            CHECK(hhsm_mechanism_operation_final(op,round==0?drbg_a:drbg_b,32U,&out_len)==HHSM_OK);
            CHECK(hhsm_mechanism_operation_abort(op)==HHSM_OK);
            CHECK(out_len==32U);
        }
        CHECK(memcmp(drbg_a,drbg_b,32U)==0);
    }

    CHECK(env_destroy(&env));
    return true;
}


static bool run_kdf_simple(Env *env,const hhsm_mechanism_params_t *base_params,const uint8_t *input,size_t input_length,
        uint8_t *output,size_t capacity,size_t *output_length)
{
    hhsm_mechanism_params_t params=*base_params;
    hhsm_mechanism_operation_t *op=NULL;
    if(hhsm_mechanism_operation_open(env->session,NULL,&params,&op)!=HHSM_OK) return false;
    if(hhsm_mechanism_operation_update(op,input,input_length,NULL,0U,NULL)!=HHSM_OK)
    {
        (void)hhsm_mechanism_operation_abort(op);
        return false;
    }
    hhsm_error_t err=hhsm_mechanism_operation_final(op,output,capacity,output_length);
    (void)hhsm_mechanism_operation_abort(op);
    return err==HHSM_OK;
}

static bool test_all_symmetric_roundtrips()
{
    Env env;
    CHECK(env_init(&env,false,HHSM_MECHANISM_POLICY_ALLOW_WEAK|HHSM_MECHANISM_POLICY_ALLOW_LEGACY));
    struct CipherCase { hhsm_mechanism_t mech; size_t key_len; bool wrap_kind; };
    const CipherCase cases[]={
        {HHSM_MECH_AES_ECB,16,false},{HHSM_MECH_AES_CBC,16,false},{HHSM_MECH_AES_CTR,16,false},
        {HHSM_MECH_AES_CFB,16,false},{HHSM_MECH_AES_OFB,16,false},{HHSM_MECH_AES_GCM,16,false},
        {HHSM_MECH_AES_CCM,16,false},{HHSM_MECH_AES_OCB,16,false},{HHSM_MECH_AES_SIV,32,false},
        {HHSM_MECH_AES_GCM_SIV,16,false},{HHSM_MECH_AES_EAX,16,false},{HHSM_MECH_AES_XTS,32,false},
        {HHSM_MECH_AES_CTS,16,false},{HHSM_MECH_AES_KEY_WRAP,16,true},{HHSM_MECH_AES_KEY_WRAP_PAD,16,true},
        {HHSM_MECH_DES3_KEY_WRAP,24,true},
        {HHSM_MECH_ARIA_ECB,16,false},{HHSM_MECH_ARIA_CBC,16,false},{HHSM_MECH_ARIA_CTR,16,false},
        {HHSM_MECH_ARIA_CFB,16,false},{HHSM_MECH_ARIA_OFB,16,false},{HHSM_MECH_ARIA_GCM,16,false},
        {HHSM_MECH_ARIA_CCM,16,false},
        {HHSM_MECH_CAMELLIA_ECB,16,false},{HHSM_MECH_CAMELLIA_CBC,16,false},{HHSM_MECH_CAMELLIA_CTR,16,false},
        {HHSM_MECH_CAMELLIA_CFB,16,false},{HHSM_MECH_CAMELLIA_OFB,16,false},{HHSM_MECH_CAMELLIA_GCM,16,false},
        {HHSM_MECH_SM4_ECB,16,false},{HHSM_MECH_SM4_CBC,16,false},{HHSM_MECH_SM4_CTR,16,false},
        {HHSM_MECH_SM4_CFB,16,false},{HHSM_MECH_SM4_OFB,16,false},{HHSM_MECH_SM4_GCM,16,false},
        {HHSM_MECH_SM4_CCM,16,false},{HHSM_MECH_SM4_XTS,32,false},
        {HHSM_MECH_DES_ECB,8,false},{HHSM_MECH_DES_CBC,8,false},{HHSM_MECH_DES3_ECB,24,false},
        {HHSM_MECH_DES3_CBC,24,false},{HHSM_MECH_DESX_ECB,24,false},{HHSM_MECH_DESX_CBC,24,false},
        {HHSM_MECH_BLOWFISH_ECB,16,false},{HHSM_MECH_BLOWFISH_CBC,16,false},
        {HHSM_MECH_CAST5_ECB,16,false},{HHSM_MECH_CAST5_CBC,16,false},
        {HHSM_MECH_IDEA_ECB,16,false},{HHSM_MECH_IDEA_CBC,16,false},
        {HHSM_MECH_RC2_ECB,16,false},{HHSM_MECH_RC2_CBC,16,false},{HHSM_MECH_RC2_CTR,16,false},
        {HHSM_MECH_RC2_CFB,16,false},{HHSM_MECH_RC2_OFB,16,false},
        {HHSM_MECH_RC5_ECB,16,false},{HHSM_MECH_RC5_CBC,16,false},
        {HHSM_MECH_SEED_ECB,16,false},{HHSM_MECH_SEED_CBC,16,false},
        {HHSM_MECH_SERPENT_ECB,16,false},{HHSM_MECH_SERPENT_CBC,16,false},{HHSM_MECH_SERPENT_CTR,16,false},
        {HHSM_MECH_SERPENT_CFB,16,false},{HHSM_MECH_SERPENT_OFB,16,false},
        {HHSM_MECH_TWOFISH_ECB,16,false},{HHSM_MECH_TWOFISH_CBC,16,false},{HHSM_MECH_TWOFISH_CTR,16,false},
        {HHSM_MECH_TWOFISH_CFB,16,false},{HHSM_MECH_TWOFISH_OFB,16,false},
        {HHSM_MECH_CHACHA20,32,false},{HHSM_MECH_SALSA20,32,false},{HHSM_MECH_RC4,16,false},
        {HHSM_MECH_RC4_HMAC_MD5,16,false},{HHSM_MECH_NULL_CIPHER,0,false},
        {HHSM_MECH_ASCON_AEAD128,16,false},{HHSM_MECH_CHACHA20_POLY1305,32,false},
        {HHSM_MECH_MAGMA_ECB,32,false},{HHSM_MECH_KUZNYECHIK_ECB,32,false},
        {HHSM_MECH_GOST28147_ECB,32,false},{HHSM_MECH_MAGMA_CTR,32,false},
        {HHSM_MECH_KUZNYECHIK_CTR,32,false},{HHSM_MECH_MAGMA_MGM,32,false},
        {HHSM_MECH_KUZNYECHIK_MGM,32,false},{HHSM_MECH_GOST28147_CNT,32,false}
    };
    for(size_t ci=0;ci<sizeof(cases)/sizeof(cases[0]);ci++)
    {
        const hhsm_mechanism_t mech=cases[ci].mech;
        hhsm_mechanism_info_t info;
        CHECK(hhsm_provider_get_mechanism_info(env.provider,mech,&info)==HHSM_OK);
        bool aead=(info.flags&HHSM_MECH_FLAG_AEAD)!=0U;
        uint8_t key_buf[64],iv[16],secret[20],data[32],out_buf[128],dec_buf[128],tag[16];
        for(size_t i=0;i<sizeof(key_buf);i++) key_buf[i]=(uint8_t)(i+1U);
        for(size_t i=0;i<sizeof(iv);i++) iv[i]=(uint8_t)(i+3U);
        for(size_t i=0;i<sizeof(secret);i++) secret[i]=(uint8_t)(i+7U);
        for(size_t i=0;i<sizeof(data);i++) data[i]=(uint8_t)(i*7U+5U);
        size_t data_len=32U;
        if(mech==HHSM_MECH_AES_XTS||mech==HHSM_MECH_SM4_XTS||mech==HHSM_MECH_RC4_HMAC_MD5) data_len=32U;
        if(mech==HHSM_MECH_AES_CTS) data_len=23U;
        if(mech==HHSM_MECH_CHACHA20||mech==HHSM_MECH_SALSA20||mech==HHSM_MECH_RC4) data_len=23U;
        if(mech==HHSM_MECH_ASCON_AEAD128||mech==HHSM_MECH_CHACHA20_POLY1305) data_len=21U;
        if(cases[ci].wrap_kind) data_len=16U;
        hhsm_object_t *key_obj=NULL;
        if(cases[ci].key_len>0U&&mech!=HHSM_MECH_NULL_CIPHER)
        {
            CHECK(import_secret_key(&env,mech,mech,HHSM_OBJECT_USAGE_ENCRYPT|HHSM_OBJECT_USAGE_DECRYPT|HHSM_OBJECT_USAGE_WRAP|HHSM_OBJECT_USAGE_UNWRAP,
                    key_buf,cases[ci].key_len,"LoopKey",&key_obj));
        }
        hhsm_mechanism_params_t params;
        hhsm_mechanism_params_init(&params);
        params.nonce=iv;
        if(mech==HHSM_MECH_CHACHA20||mech==HHSM_MECH_CHACHA20_POLY1305||mech==HHSM_MECH_AES_GCM_SIV||
                (aead&&mech!=HHSM_MECH_ASCON_AEAD128&&mech!=HHSM_MECH_AES_SIV&&
                 mech!=HHSM_MECH_MAGMA_MGM&&mech!=HHSM_MECH_KUZNYECHIK_MGM)) params.nonce_length=12U;
        else if(mech==HHSM_MECH_AES_SIV) params.nonce_length=0U;
        else if(aead&&(mech==HHSM_MECH_MAGMA_MGM||mech==HHSM_MECH_KUZNYECHIK_MGM)) params.nonce_length=info.block_size;
        else if(mech==HHSM_MECH_SALSA20||mech==HHSM_MECH_GOST28147_CNT) params.nonce_length=8U;
        else if(mech==HHSM_MECH_ASCON_AEAD128) params.nonce_length=16U;
        else if(aead) params.nonce_length=16U;
        else if(mech==HHSM_MECH_AES_ECB||mech==HHSM_MECH_ARIA_ECB||mech==HHSM_MECH_CAMELLIA_ECB||
                mech==HHSM_MECH_SM4_ECB||mech==HHSM_MECH_DES_ECB||mech==HHSM_MECH_DES3_ECB||
                mech==HHSM_MECH_DESX_ECB||mech==HHSM_MECH_BLOWFISH_ECB||mech==HHSM_MECH_CAST5_ECB||
                mech==HHSM_MECH_IDEA_ECB||mech==HHSM_MECH_RC2_ECB||mech==HHSM_MECH_RC5_ECB||
                mech==HHSM_MECH_SEED_ECB||mech==HHSM_MECH_SERPENT_ECB||mech==HHSM_MECH_TWOFISH_ECB||
                mech==HHSM_MECH_MAGMA_ECB||mech==HHSM_MECH_KUZNYECHIK_ECB||mech==HHSM_MECH_GOST28147_ECB||
                mech==HHSM_MECH_NULL_CIPHER) params.nonce_length=0U;
        else if(mech==HHSM_MECH_RC4||mech==HHSM_MECH_RC4_HMAC_MD5||mech==HHSM_MECH_AES_KEY_WRAP||
                mech==HHSM_MECH_AES_KEY_WRAP_PAD||mech==HHSM_MECH_DES3_KEY_WRAP) params.nonce_length=0U;
        else params.nonce_length=info.block_size;
        if(mech==HHSM_MECH_AES_CCM||mech==HHSM_MECH_ARIA_CCM||mech==HHSM_MECH_SM4_CCM) params.tag_size=12U;
        if(mech==HHSM_MECH_RC4_HMAC_MD5) { params.secret=secret; params.secret_length=sizeof(secret); }
        if(aead) { params.aad=(const uint8_t *)"aad"; params.aad_length=3U; }
        hhsm_operation_kind_t enc_kind=cases[ci].wrap_kind?HHSM_OPERATION_KIND_WRAP:HHSM_OPERATION_KIND_ENCRYPT;
        hhsm_operation_kind_t dec_kind=cases[ci].wrap_kind?HHSM_OPERATION_KIND_UNWRAP:HHSM_OPERATION_KIND_DECRYPT;
        size_t out_len=0U,tag_len=0U;
        uint8_t *tag_ptr=aead?tag:NULL;
        CHECK(run_cipher_stream(&env,key_obj,mech,enc_kind,&params,data,data_len,out_buf,sizeof(out_buf),&out_len,tag_ptr,&tag_len));
        CHECK(out_len>0U);
        if(aead) params.tag=tag;
        if(aead) params.tag_length=tag_len;
        CHECK(run_cipher_stream(&env,key_obj,mech,dec_kind,&params,out_buf,out_len,dec_buf,sizeof(dec_buf),&out_len,NULL,NULL));
        CHECK(out_len==data_len);
        CHECK(memcmp(dec_buf,data,data_len)==0);
        if(key_obj!=NULL)
        {
            CHECK(hhsm_object_destroy(key_obj)==HHSM_OK);
            CHECK(hhsm_object_close(key_obj)==HHSM_OK);
        }
    }
    CHECK(env_destroy(&env));
    return true;
}

static bool test_other_kdfs()
{
    Env env;
    CHECK(env_init(&env,false,0U));
    uint8_t out[256],ref[256];
    size_t out_len=0U,ref_len=0U;
    hhsm_mechanism_params_t params;
    uint8_t secret[48],salt[16],info[12],info2[10];
    for(size_t i=0;i<sizeof(secret);i++) secret[i]=(uint8_t)(i+11U);
    for(size_t i=0;i<sizeof(salt);i++) salt[i]=(uint8_t)(i+23U);
    for(size_t i=0;i<sizeof(info);i++) info[i]=(uint8_t)(i+31U);
    for(size_t i=0;i<sizeof(info2);i++) info2[i]=(uint8_t)(i+41U);

    /* SSHKDF */
    const uint8_t xcg[20]={1,2,3,4,5};
    const uint8_t sid[8]={9,8,7,6,5,4,3,2};
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_SSHKDF;
    params.kind=HHSM_OPERATION_KIND_DERIVE;
    params.hash=HHSM_HASH_SHA256;
    params.variant=(uint32_t)HSSHKDF_TYPE_C;
    params.info=xcg; params.info_length=sizeof(xcg);
    params.context=sid; params.context_length=sizeof(sid);
    params.output_length=32U;
    CHECK(run_kdf_simple(&env,&params,secret,32U,out,sizeof(out),&out_len));
    CHECK(hsshkdf(HHKDF_HASH_SHA256,HSSHKDF_TYPE_C,secret,32U,xcg,sizeof(xcg),sid,sizeof(sid),ref,32U)==0);
    CHECK(out_len==32U && memcmp(out,ref,32U)==0);

    /* IKEv2 GEN */
    uint8_t ni[8]={1,2,3,4,5,6,7,8},nr[8]={8,7,6,5,4,3,2,1},ike_secret[32];
    for(size_t i=0;i<sizeof(ike_secret);i++) ike_secret[i]=(uint8_t)(i+3U);
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_IKEV2KDF;
    params.kind=HHSM_OPERATION_KIND_DERIVE;
    params.hash=HHSM_HASH_SHA256;
    params.mode=HIKEV2KDF_MODE_GEN;
    params.nonce=ni; params.nonce_length=sizeof(ni);
    params.nonce2=nr; params.nonce2_length=sizeof(nr);
    params.secret=ike_secret; params.secret_length=sizeof(ike_secret);
    params.output_length=32U;
    CHECK(run_kdf_simple(&env,&params,NULL,0U,out,sizeof(out),&out_len));
    CHECK(hikev2kdf(HHKDF_HASH_SHA256,HIKEV2KDF_MODE_GEN,ni,sizeof(ni),nr,sizeof(nr),ike_secret,sizeof(ike_secret),
            NULL,0,NULL,0,NULL,0,ref,32U)==0);
    CHECK(out_len==32U && memcmp(out,ref,32U)==0);

    /* KRB5KDF */
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_KRB5KDF;
    params.kind=HHSM_OPERATION_KIND_DERIVE;
    params.mode=HKRB5KDF_CIPHER_AES128_CBC;
    params.label=info; params.label_length=5U;
    params.output_length=16U;
    CHECK(run_kdf_simple(&env,&params,secret,16U,out,sizeof(out),&out_len));
    CHECK(hkrb5kdf(HKRB5KDF_CIPHER_AES128_CBC,secret,16U,info,5U,ref,16U)==0);
    CHECK(out_len==16U && memcmp(out,ref,16U)==0);

    /* SNMPKDF */
    const uint8_t engine_id[8]={1,3,6,1,4,1,9,9};
    const uint8_t snmp_password[10]={'p','a','s','s','w','o','r','d','1','2'};
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_SNMPKDF;
    params.kind=HHSM_OPERATION_KIND_DERIVE;
    params.hash=HHSM_HASH_SHA256;
    params.id=engine_id; params.id_length=sizeof(engine_id);
    params.output_length=32U;
    CHECK(run_kdf_simple(&env,&params,snmp_password,sizeof(snmp_password),out,sizeof(out),&out_len));
    CHECK(hsnmpkdf(HHKDF_HASH_SHA256,engine_id,sizeof(engine_id),snmp_password,sizeof(snmp_password),ref,32U)==0);
    CHECK(out_len==32U && memcmp(out,ref,32U)==0);

    /* SRTPKDF */
    uint8_t srtp_key[16];
    for(size_t i=0;i<sizeof(srtp_key);i++) srtp_key[i]=(uint8_t)(i+2U);
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_SRTPKDF;
    params.kind=HHSM_OPERATION_KIND_DERIVE;
    params.mode=HSRTPKDF_CIPHER_AES128_CTR;
    params.label_value=0U; params.kdr=0U;
    params.salt=salt; params.salt_length=14U;
    params.output_length=16U;
    CHECK(run_kdf_simple(&env,&params,srtp_key,sizeof(srtp_key),out,sizeof(out),&out_len));
    CHECK(hsrtpkdf(HSRTPKDF_CIPHER_AES128_CTR,0U,0U,srtp_key,sizeof(srtp_key),salt,14U,NULL,0U,ref,16U)==0);
    CHECK(out_len==16U && memcmp(out,ref,16U)==0);

    /* HMACDRBG-KDF */
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_HMACDRBG_KDF;
    params.kind=HHSM_OPERATION_KIND_DERIVE;
    params.hash=HHSM_HASH_SHA256;
    params.nonce=salt; params.nonce_length=12U;
    params.info=info; params.info_length=8U;
    params.output_length=32U;
    CHECK(run_kdf_simple(&env,&params,secret,32U,out,sizeof(out),&out_len));
    CHECK(hhmacdrbg_kdf(HHKDF_HASH_SHA256,secret,32U,salt,12U,info,8U,ref,32U)==0);
    CHECK(out_len==32U && memcmp(out,ref,32U)==0);

    /* KBKDF */
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_KBKDF;
    params.kind=HHSM_OPERATION_KIND_DERIVE;
    params.hash=HHSM_HASH_SHA256;
    params.mode=HKBKDF_MODE_COUNTER;
    params.label=info; params.label_length=6U;
    params.info=info2; params.info_length=5U;
    params.raw_value=32U;
    params.include_length=3U;
    params.output_length=32U;
    CHECK(run_kdf_simple(&env,&params,secret,32U,out,sizeof(out),&out_len));
    CHECK(hkbkdf(HHKDF_HASH_SHA256,HKBKDF_MODE_COUNTER,secret,32U,info,6U,info2,5U,NULL,0U,32U,true,true,ref,32U)==0);
    CHECK(out_len==32U && memcmp(out,ref,32U)==0);

    /* SSKDF */
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_SSKDF;
    params.kind=HHSM_OPERATION_KIND_DERIVE;
    params.hash=HHSM_HASH_SHA256;
    params.mode=HSSKDF_MODE_HASH;
    params.info=info; params.info_length=7U;
    params.output_length=32U;
    CHECK(run_kdf_simple(&env,&params,secret,32U,out,sizeof(out),&out_len));
    CHECK(hsskdf(HHKDF_HASH_SHA256,HSSKDF_MODE_HASH,NULL,0U,secret,32U,info,7U,ref,32U)==0);
    CHECK(out_len==32U && memcmp(out,ref,32U)==0);

    /* X963KDF */
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_X963KDF;
    params.kind=HHSM_OPERATION_KIND_DERIVE;
    params.hash=HHSM_HASH_SHA256;
    params.info=info; params.info_length=9U;
    params.output_length=32U;
    CHECK(run_kdf_simple(&env,&params,secret,32U,out,sizeof(out),&out_len));
    CHECK(hx963kdf(HHKDF_HASH_SHA256,secret,32U,info,9U,ref,32U)==0);
    CHECK(out_len==32U && memcmp(out,ref,32U)==0);

    /* X942KDF */
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_X942KDF;
    params.kind=HHSM_OPERATION_KIND_DERIVE;
    params.hash=HHSM_HASH_SHA256;
    params.mode=HX942KDF_KEY_ALGORITHM_AES128_WRAP;
    params.info=info; params.info_length=7U;
    params.info2=info2; params.info2_length=4U;
    params.info3=info; params.info3_length=3U;
    params.secret=salt; params.secret_length=5U;
    params.include_length=0U;
    params.output_length=32U;
    CHECK(run_kdf_simple(&env,&params,secret,32U,out,sizeof(out),&out_len));
    CHECK(hx942kdf(HHKDF_HASH_SHA256,HX942KDF_KEY_ALGORITHM_AES128_WRAP,secret,32U,info,7U,info2,4U,info,3U,salt,5U,false,ref,32U)==0);
    CHECK(out_len==32U && memcmp(out,ref,32U)==0);

    /* TLS PRF */
    const uint8_t label[]="label";
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_TLS_PRF;
    params.kind=HHSM_OPERATION_KIND_DERIVE;
    params.mode=1U;
    params.hash=HHSM_HASH_SHA256;
    params.label=label; params.label_length=5U;
    params.info=info; params.info_length=8U;
    params.info2=info2; params.info2_length=6U;
    params.output_length=48U;
    CHECK(run_kdf_simple(&env,&params,secret,32U,out,sizeof(out),&out_len));
    CHECK(hprf_tls12_prf(HPRF_HASH_SHA256,secret,32U,"label",info,8U,info2,6U,ref,48U)==0);
    CHECK(out_len==48U && memcmp(out,ref,48U)==0);
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_TLS_PRF;
    params.kind=HHSM_OPERATION_KIND_DERIVE;
    params.mode=3U;
    params.hash=HHSM_HASH_SHA384;
    params.label=label; params.label_length=5U;
    params.info=info; params.info_length=4U;
    params.output_length=32U;
    CHECK(run_kdf_simple(&env,&params,secret,48U,out,sizeof(out),&out_len));
    CHECK(hprf_tls13_expand_label_ex(HPRF_HASH_SHA384,secret,48U,label,5U,info,4U,ref,32U)==0);
    CHECK(out_len==32U && memcmp(out,ref,32U)==0);

    /* 弱/旧KDF显式启用（PBKDF1/PVK） */
    Env legacy;
    CHECK(env_init(&legacy,false,HHSM_MECHANISM_POLICY_ALLOW_WEAK|HHSM_MECHANISM_POLICY_ALLOW_LEGACY));
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_PBKDF1;
    params.kind=HHSM_OPERATION_KIND_DERIVE;
    params.hash=HHSM_HASH_MD5;
    params.iterations=5U;
    params.salt=salt; params.salt_length=8U;
    params.output_length=16U;
    CHECK(run_kdf_simple(&legacy,&params,secret,8U,out,sizeof(out),&out_len));
    CHECK(hpbkdf1(HPBKDF1_HASH_MD5,secret,8U,salt,8U,5U,ref,16U)==0);
    CHECK(out_len==16U && memcmp(out,ref,16U)==0);
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_PVKKDF;
    params.kind=HHSM_OPERATION_KIND_DERIVE;
    params.hash=HHSM_HASH_MD5;
    params.salt=salt; params.salt_length=8U;
    params.output_length=16U;
    CHECK(run_kdf_simple(&legacy,&params,secret,8U,out,sizeof(out),&out_len));
    CHECK(hpvkkdf(HPVKKDF_HASH_MD5,secret,8U,salt,8U,ref,16U)==0);
    CHECK(out_len==16U && memcmp(out,ref,16U)==0);
    CHECK(env_destroy(&legacy));
    CHECK(env_destroy(&env));
    return true;
}

static bool test_mock_mechanisms_and_faults()
{
    Env mock;
    CHECK(env_init(&mock,true,0U));
    /* mock生成AES-GCM密钥并进行一次性加解密 */
    hhsm_object_template_t tmpl;
    hhsm_object_template_init(&tmpl);
    tmpl.object_class=HHSM_OBJECT_CLASS_SECRET_KEY;
    tmpl.algorithm=HHSM_MECH_AES_GCM;
    tmpl.usage=HHSM_OBJECT_USAGE_ENCRYPT|HHSM_OBJECT_USAGE_DECRYPT;
    tmpl.allowed_mechanisms[0]=HHSM_MECH_AES_GCM;
    tmpl.allowed_mechanism_count=1U;
    snprintf(tmpl.label,sizeof(tmpl.label),"MockGen");
    hhsm_object_t *key=NULL;
    CHECK(hhsm_object_generate(mock.session,&tmpl,&key)==HHSM_OK);
    CHECK(key!=NULL);
    uint8_t iv[12]={1,2,3,4,5,6,7,8,9,10,11,12};
    const uint8_t msg[]="mock aead message";
    uint8_t ct[64],pt[64],tag[16];
    size_t ct_len=0U,tag_len=0U,pt_len=0U;
    hhsm_mechanism_params_t params;
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_AES_GCM;
    params.kind=HHSM_OPERATION_KIND_ENCRYPT;
    params.nonce=iv; params.nonce_length=sizeof(iv);
    params.tag_out=tag; params.tag_out_capacity=sizeof(tag); params.tag_out_length=&tag_len;
    hhsm_object_operation_request_t req;
    hhsm_object_operation_request_init(&req);
    req.kind=HHSM_OPERATION_KIND_ENCRYPT;
    req.mechanism=HHSM_MECH_AES_GCM;
    req.parameters=&params;
    req.input=msg; req.input_length=sizeof(msg)-1U;
    req.output=ct; req.output_capacity=sizeof(ct); req.output_length=&ct_len;
    CHECK(hhsm_object_use(key,&req)==HHSM_OK);
    CHECK(ct_len==sizeof(msg)-1U && tag_len==16U);
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_AES_GCM;
    params.kind=HHSM_OPERATION_KIND_DECRYPT;
    params.nonce=iv; params.nonce_length=sizeof(iv);
    params.tag=tag; params.tag_length=tag_len;
    req.kind=HHSM_OPERATION_KIND_DECRYPT;
    req.parameters=&params;
    req.input=ct; req.input_length=ct_len;
    req.output=pt; req.output_capacity=sizeof(pt); req.output_length=&pt_len;
    CHECK(hhsm_object_use(key,&req)==HHSM_OK);
    CHECK(pt_len==sizeof(msg)-1U && memcmp(pt,msg,sizeof(msg)-1U)==0);
    /* mock流式操作 */
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_SHA256;
    params.kind=HHSM_OPERATION_KIND_DIGEST;
    hhsm_mechanism_operation_t *op=NULL;
    CHECK(hhsm_mechanism_operation_open(mock.session,NULL,&params,&op)==HHSM_OK);
    const uint8_t abc[]={'a','b','c'};
    CHECK(hhsm_mechanism_operation_update(op,abc,3U,NULL,0U,NULL)==HHSM_OK);
    uint8_t digest[32];
    size_t digest_len=0U;
    CHECK(hhsm_mechanism_operation_final(op,digest,sizeof(digest),&digest_len)==HHSM_OK);
    CHECK(bytes_equal_hex(digest,digest_len,"ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"));
    CHECK(hhsm_mechanism_operation_abort(op)==HHSM_OK);
    CHECK(hhsm_object_close(key)==HHSM_OK);
    CHECK(env_destroy(&mock));

    /* 故障注入 */
    hhsm_runtime_config_t runtime;
    hhsm_runtime_config_init(&runtime);
    hhsm_context_t *context=NULL;
    hhsm_provider_t *provider=NULL;
    CHECK(hhsm_context_create(&runtime,&context)==HHSM_OK);
    hhsm_mock_config_t cfg;
    hhsm_mock_config_init(&cfg);
    cfg.fail_mask=HHSM_MOCK_FAIL_KEY_GENERATE;
    CHECK(hhsm_mock_provider_create(context,&cfg,&provider)==HHSM_OK);
    hhsm_session_open_params_t sop;
    hhsm_session_open_params_init(&sop);
    sop.slot_id=0U;
    sop.flags=HHSM_SESSION_FLAG_READ_WRITE;
    hhsm_session_t *session=NULL;
    CHECK(hhsm_session_open(provider,&sop,&session)==HHSM_OK);
    const uint8_t pin[]={'1','2','3','4'};
    CHECK(hhsm_session_login(session,HHSM_ROLE_USER,pin,sizeof(pin))==HHSM_OK);
    hhsm_object_t *fault_key=NULL;
    CHECK(hhsm_object_generate(session,&tmpl,&fault_key)==HHSM_ERR_PROVIDER_FAILURE);
    CHECK(fault_key==NULL);
    CHECK(hhsm_session_close(session)==HHSM_OK);
    CHECK(hhsm_context_unregister_provider(context,provider)==HHSM_OK);
    hhsm_context_destroy(context);
    context=NULL;

    hhsm_runtime_config_init(&runtime);
    context=NULL;
    provider=NULL;
    CHECK(hhsm_context_create(&runtime,&context)==HHSM_OK);
    hhsm_mock_config_init(&cfg);
    cfg.fail_mask=HHSM_MOCK_FAIL_MECHANISM;
    CHECK(hhsm_mock_provider_create(context,&cfg,&provider)==HHSM_OK);
    session=NULL;
    CHECK(hhsm_session_open(provider,&sop,&session)==HHSM_OK);
    CHECK(hhsm_session_login(session,HHSM_ROLE_USER,pin,sizeof(pin))==HHSM_OK);
    const uint8_t key_material[16]={1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16};
    tmpl.material=key_material;
    tmpl.material_length=sizeof(key_material);
    CHECK(hhsm_object_import(session,&tmpl,&fault_key)==HHSM_OK);
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_AES_GCM;
    params.kind=HHSM_OPERATION_KIND_ENCRYPT;
    params.nonce=iv; params.nonce_length=sizeof(iv);
    params.tag_out=tag; params.tag_out_capacity=sizeof(tag); params.tag_out_length=&tag_len;
    req.kind=HHSM_OPERATION_KIND_ENCRYPT;
    req.mechanism=HHSM_MECH_AES_GCM;
    req.parameters=&params;
    req.input=msg; req.input_length=sizeof(msg)-1U;
    uint8_t fault_out[64];
    memset(fault_out,0xAA,sizeof(fault_out));
    req.output=fault_out; req.output_capacity=sizeof(fault_out); req.output_length=&ct_len;
    CHECK(hhsm_object_use(fault_key,&req)==HHSM_ERR_PROVIDER_FAILURE);
    CHECK(ct_len==0U);
    for(size_t i=0;i<sizeof(fault_out);i++) CHECK(fault_out[i]==0U);
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_SHA256;
    params.kind=HHSM_OPERATION_KIND_DIGEST;
    op=NULL;
    CHECK(hhsm_mechanism_operation_open(session,NULL,&params,&op)==HHSM_ERR_PROVIDER_FAILURE);
    CHECK(op==NULL);
    CHECK(hhsm_object_close(fault_key)==HHSM_OK);
    CHECK(hhsm_session_close(session)==HHSM_OK);
    CHECK(hhsm_context_unregister_provider(context,provider)==HHSM_OK);
    hhsm_context_destroy(context);
    return true;
}

static bool test_legacy_struct_sizes()
{
    Env env;
    CHECK(env_init(&env,false,0U));
    /* 旧版对象模板（不含parameters字段）按小struct_size传入。 */
    hhsm_object_template_t tmpl_src;
    hhsm_object_template_init(&tmpl_src);
    tmpl_src.object_class=HHSM_OBJECT_CLASS_SECRET_KEY;
    tmpl_src.algorithm=HHSM_MECH_AES_ECB;
    tmpl_src.usage=HHSM_OBJECT_USAGE_ENCRYPT|HHSM_OBJECT_USAGE_DECRYPT;
    tmpl_src.allowed_mechanisms[0]=HHSM_MECH_AES_ECB;
    tmpl_src.allowed_mechanism_count=1U;
    snprintf(tmpl_src.label,sizeof(tmpl_src.label),"LegacyTmpl");
    const size_t tmpl_old_size=offsetof(hhsm_object_template_t,parameters);
    tmpl_src.struct_size=(uint32_t)tmpl_old_size;
    void *tmpl_buf=malloc(tmpl_old_size);
    CHECK(tmpl_buf!=NULL);
    memcpy(tmpl_buf,&tmpl_src,tmpl_old_size);
    hhsm_object_t *key=NULL;
    CHECK(hhsm_object_generate(env.session,(const hhsm_object_template_t *)tmpl_buf,&key)==HHSM_OK);
    free(tmpl_buf);
    CHECK(key!=NULL);
    /* 旧版操作请求（不含parameters字段）。 */
    const uint8_t plain[16]={0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15};
    uint8_t cipher[16],recovered[16];
    size_t cipher_len=0U,recovered_len=0U;
    const size_t req_old_size=offsetof(hhsm_object_operation_request_t,parameters);
    hhsm_object_operation_request_t req_src;
    hhsm_object_operation_request_init(&req_src);
    req_src.kind=HHSM_OPERATION_KIND_ENCRYPT;
    req_src.mechanism=HHSM_MECH_AES_ECB;
    req_src.input=plain; req_src.input_length=sizeof(plain);
    req_src.output=cipher; req_src.output_capacity=sizeof(cipher); req_src.output_length=&cipher_len;
    req_src.struct_size=(uint32_t)req_old_size;
    void *req_buf=malloc(req_old_size);
    CHECK(req_buf!=NULL);
    memcpy(req_buf,&req_src,req_old_size);
    CHECK(hhsm_object_use(key,(const hhsm_object_operation_request_t *)req_buf)==HHSM_OK);
    CHECK(cipher_len==sizeof(cipher));
    req_src.kind=HHSM_OPERATION_KIND_DECRYPT;
    req_src.struct_size=(uint32_t)req_old_size;
    req_src.input=cipher; req_src.input_length=cipher_len;
    req_src.output=recovered; req_src.output_capacity=sizeof(recovered); req_src.output_length=&recovered_len;
    memcpy(req_buf,&req_src,req_old_size);
    CHECK(hhsm_object_use(key,(const hhsm_object_operation_request_t *)req_buf)==HHSM_OK);
    free(req_buf);
    CHECK(recovered_len==sizeof(plain) && memcmp(recovered,plain,sizeof(plain))==0);
    CHECK(hhsm_object_destroy(key)==HHSM_OK);
    CHECK(hhsm_object_close(key)==HHSM_OK);
    CHECK(env_destroy(&env));

    /* 旧版mock配置（尾部新增字段落在旧结构padding内）默认不启用弱算法。 */
    hhsm_context_t *context=NULL;
    hhsm_provider_t *provider=NULL;
    hhsm_runtime_config_t runtime;
    hhsm_runtime_config_init(&runtime);
    CHECK(hhsm_context_create(&runtime,&context)==HHSM_OK);
    hhsm_mock_config_t old_cfg;
    hhsm_mock_config_init(&old_cfg);
    old_cfg.struct_size=(uint32_t)offsetof(hhsm_mock_config_t,reserved_mechanism);
    old_cfg.mechanism_flags=HHSM_MECHANISM_POLICY_ALLOW_WEAK;
    CHECK(hhsm_mock_provider_create(context,&old_cfg,&provider)==HHSM_OK);
    hhsm_session_open_params_t open_params;
    hhsm_session_open_params_init(&open_params);
    open_params.slot_id=0U;
    open_params.flags=HHSM_SESSION_FLAG_READ_WRITE;
    hhsm_session_t *session=NULL;
    CHECK(hhsm_session_open(provider,&open_params,&session)==HHSM_OK);
    const uint8_t pin[4]={'1','2','3','4'};
    CHECK(hhsm_session_login(session,HHSM_ROLE_USER,pin,sizeof(pin))==HHSM_OK);
    hhsm_mechanism_params_t params;
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_MD5;
    params.kind=HHSM_OPERATION_KIND_DIGEST;
    hhsm_mechanism_operation_t *op=NULL;
    CHECK(hhsm_mechanism_operation_open(session,NULL,&params,&op)==HHSM_ERR_POLICY);
    CHECK(hhsm_session_close(session)==HHSM_OK);
    CHECK(hhsm_context_unregister_provider(context,provider)==HHSM_OK);
    hhsm_context_destroy(context);
    return true;
}

int main(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;
    ok=(test_capabilities_and_policy()&&ok);
    ok=(test_digests_and_mac()&&ok);
    ok=(test_cipher_and_aead()&&ok);
    ok=(test_all_symmetric_roundtrips()&&ok);
    ok=(test_kdf_rng_drbg()&&ok);
    ok=(test_other_kdfs()&&ok);
    ok=(test_mock_mechanisms_and_faults()&&ok);
    ok=(test_legacy_struct_sizes()&&ok);
    printf("hhsm_mechanism_test: %s\r\n",ok?"ok":"failed");
    return ok?0:1;
}
