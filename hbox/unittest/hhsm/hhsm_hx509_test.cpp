/*
 * hbox 单元测试
 * hx509 HSM密钥句柄绑定、签名、导入导出、策略与状态化签名集成测试。
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vector>
#include <string>
#include "hbox.h"
#include "../hcrypto/hx509/x509_strict_pki_vectors.h"

#define CHECK(cond) \
    do \
    { \
        if(!(cond)) \
        { \
            fprintf(stderr,"hhsm_hx509_test: %s:%d: %s\r\n",__FILE__,__LINE__,#cond); \
            return false; \
        } \
    } while(0)

static bool hex_to_bytes(const char *hex,std::vector<uint8_t> &out)
{
    if(hex==NULL) return false;
    size_t length=strlen(hex);
    if((length%2U)!=0U) return false;
    out.assign(length/2U,0U);
    for(size_t i=0U;i<out.size();i++)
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
    return true;
}

static bool all_zero(const uint8_t *data,size_t length)
{
    for(size_t i=0U;i<length;i++)
    {
        if(data[i]!=0U) return false;
    }
    return true;
}

static std::vector<uint8_t> der_tlv(uint8_t tag,const std::vector<uint8_t> &content)
{
    std::vector<uint8_t> out;
    out.push_back(tag);
    size_t length=content.size();
    if(length<128U)
    {
        out.push_back((uint8_t)length);
    }
    else
    {
        uint8_t bytes[sizeof(size_t)];
        size_t count=0U;
        size_t value=length;
        while(value>0U)
        {
            bytes[sizeof(bytes)-1U-count]=(uint8_t)(value&0xFFU);
            count++;
            value>>=8U;
        }
        out.push_back((uint8_t)(0x80U|count));
        out.insert(out.end(),bytes+sizeof(bytes)-count,bytes+sizeof(bytes));
    }
    out.insert(out.end(),content.begin(),content.end());
    return out;
}


struct Env
{
    hhsm_context_t *context;
    hhsm_provider_t *provider;
    hhsm_session_t *session;
    bool mock;
};

static bool env_init(Env *env,bool mock=false,uint32_t fail_mask=0U)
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
        cfg.fail_mask=fail_mask;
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
        if(hhsm_token_init(env->provider,0U,so_pin,sizeof(so_pin),"Hx509Tok")!=HHSM_OK) return false;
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

static bool generate_private(Env *env,hhsm_mechanism_t algorithm,uint32_t usage,
        const hhsm_mechanism_t *allowed,uint32_t allowed_count,const char *label,
        const hhsm_mechanism_params_t *params,hhsm_object_t **out)
{
    hhsm_object_template_t tmpl;
    hhsm_object_template_init(&tmpl);
    tmpl.object_class=HHSM_OBJECT_CLASS_PRIVATE_KEY;
    tmpl.algorithm=algorithm;
    tmpl.usage=usage;
    for(uint32_t i=0U;i<allowed_count&&i<HHSM_OBJECT_MAX_MECHANISMS;i++)
    {
        tmpl.allowed_mechanisms[i]=allowed[i];
    }
    tmpl.allowed_mechanism_count=allowed_count;
    snprintf(tmpl.label,sizeof(tmpl.label),"%s",label);
    tmpl.parameters=params;
    return hhsm_object_generate(env->session,&tmpl,out)==HHSM_OK;
}

static bool export_public_import(Env *env,hhsm_object_t *private_object,hhsm_mechanism_t algorithm,
        uint32_t usage,const hhsm_mechanism_t *allowed,uint32_t allowed_count,const char *label,
        const hhsm_mechanism_params_t *params,hhsm_object_t **out_public)
{
    std::vector<uint8_t> blob(HHSM_SOFT_MAX_OBJECT_BYTES);
    size_t blob_length=0U;
    if(hhsm_object_export_public_key(private_object,blob.data(),blob.size(),&blob_length)!=HHSM_OK) return false;
    hhsm_object_template_t tmpl;
    hhsm_object_template_init(&tmpl);
    tmpl.object_class=HHSM_OBJECT_CLASS_PUBLIC_KEY;
    tmpl.algorithm=algorithm;
    tmpl.usage=usage;
    for(uint32_t i=0U;i<allowed_count&&i<HHSM_OBJECT_MAX_MECHANISMS;i++)
    {
        tmpl.allowed_mechanisms[i]=allowed[i];
    }
    tmpl.allowed_mechanism_count=allowed_count;
    snprintf(tmpl.label,sizeof(tmpl.label),"%s",label);
    tmpl.material=blob.data();
    tmpl.material_length=blob_length;
    tmpl.parameters=params;
    return hhsm_object_import(env->session,&tmpl,out_public)==HHSM_OK;
}

static bool export_spki_and_import_public(Env *env,hhsm_object_t *private_object,
        const hhsm_mechanism_t *allowed,uint32_t allowed_count,const char *label,
        std::vector<uint8_t> &spki,hhsm_object_t **out_public)
{
    spki.assign(HHSM_SOFT_MAX_OBJECT_BYTES,0U);
    size_t spki_length=0U;
    if(hx509_hsm_export_public_key_spki(private_object,spki.data(),spki.size(),&spki_length)!=HHSM_OK) return false;
    spki.resize(spki_length);
    hhsm_object_template_t tmpl;
    hhsm_object_template_init(&tmpl);
    tmpl.object_class=HHSM_OBJECT_CLASS_PUBLIC_KEY;
    tmpl.usage=HHSM_OBJECT_USAGE_VERIFY|HHSM_OBJECT_USAGE_ENCRYPT;
    for(uint32_t i=0U;i<allowed_count&&i<HHSM_OBJECT_MAX_MECHANISMS;i++)
    {
        tmpl.allowed_mechanisms[i]=allowed[i];
    }
    tmpl.allowed_mechanism_count=allowed_count;
    snprintf(tmpl.label,sizeof(tmpl.label),"%s",label);
    return hx509_hsm_import_public_key_spki(env->session,spki.data(),spki.size(),&tmpl,out_public)==HHSM_OK;
}

static bool hsm_sign_verify_with_spki(Env *env,hhsm_object_t *private_object,hhsm_object_t *public_object,
        hx509_signature_algorithm_t algorithm,const hhsm_mechanism_t *allowed,uint32_t allowed_count,
        const uint8_t *alg_der,size_t alg_der_length,const uint8_t *message,size_t message_length,
        std::vector<uint8_t> &signature)
{
    hx509_hsm_key_binding_t priv_binding;
    hx509_hsm_key_binding_init(&priv_binding,env->session,private_object);
    hx509_private_key_t key;
    memset(&key,0,sizeof(key));
    hx509_private_key_bind_hsm(&key,&priv_binding);
    signature.assign(size_t(65536U),0U);
    size_t signature_length=signature.size();
    if(!hx509_tbs_sign(algorithm,message,message_length,&key,signature.data(),&signature_length)) return false;
    signature.resize(signature_length);
    std::vector<uint8_t> spki(HHSM_SOFT_MAX_OBJECT_BYTES,0U);
    size_t spki_length=0U;
    if(hx509_hsm_export_public_key_spki(private_object,spki.data(),spki.size(),&spki_length)!=HHSM_OK) return false;
    spki.resize(spki_length);
    if(alg_der!=NULL)
    {
        if(!hx509_public_key_verify(spki.data(),spki.size(),alg_der,alg_der_length,
                signature.data(),signature.size(),message,message_length))
        {
            return false;
        }
    }
    if(public_object!=NULL)
    {
        hx509_hsm_key_binding_t pub_binding;
        hx509_hsm_key_binding_init(&pub_binding,env->session,public_object);
        bool valid=false;
        if(hx509_hsm_key_verify(&pub_binding,algorithm,signature.data(),signature.size(),
                message,message_length,&valid)!=HHSM_OK||!valid)
        {
            return false;
        }
        std::vector<uint8_t> tampered=signature;
        if(!tampered.empty()) tampered[tampered.size()/2U]^=0x01U;
        valid=true;
        if(hx509_hsm_key_verify(&pub_binding,algorithm,tampered.data(),tampered.size(),
                message,message_length,&valid)!=HHSM_OK||valid)
        {
            return false;
        }
    }
    (void)allowed;
    (void)allowed_count;
    return true;
}

/* ------------------------------------------------------------------------- */
/* 固定RSA签名向量与软件路径一致性                                              */
/* ------------------------------------------------------------------------- */

static const char fixed_rsa_n[]="d9bc1a9e64b825f8d3f55f03328bcc94225971bc3512af38c68f53d3a3c881514083237ad6cbeabbb051e38d9447e9d4fef984a5196388b2d87a0c7788c4bf2954007ef69fed2470851f74fc3cb32028efaac39ee6f6cf3a810e6bdf64cd0722611c5a31b1b109672b4b4579d88c3e9ba8aa7d39317809750d7f8f1354e66655";
static const char fixed_rsa_d[]="27ea11bf239b966a6d00b8302fddecdce3071e906ff242e8d78d82c2736dd836faea8f607f6bd6561dd6852e79164dc95c0c85c2764b06ce325cfd58145c6ce6620e33b4e67126bad82343f31bab36b92ddf504701afbb9927953f0412261e2a7e3196e102074a571bfeb160d1381b92d471f18a3c7082e0ccf8c143bcc2fde9";
static const char fixed_rsa_tbs[]="30820177a00302010202142bde8f33abb71433cb58be94588a3654f18c153a300d06092a864886f70d01010b050030193117301506035504030c0e4843657274205369676e20525341301e170d3236313230333133343731385a170d3336313133303133343731385a30193117301506035504030c0e4843657274205369676e2052534130819f300d06092a864886f70d010101050003818d0030818902818100d9bc1a9e64b825f8d3f55f03328bcc94225971bc3512af38c68f53d3a3c881514083237ad6cbeabbb051e38d9447e9d4fef984a5196388b2d87a0c7788c4bf2954007ef69fed2470851f74fc3cb32028efaac39ee6f6cf3a810e6bdf64cd0722611c5a31b1b109672b4b4579d88c3e9ba8aa7d39317809750d7f8f1354e666550203010001a3533051301d0603551d0e041604148a4e6c6c850203cd98b1b3cc97d346db3062c91a301f0603551d230418301680148a4e6c6c850203cd98b1b3cc97d346db3062c91a300f0603551d130101ff040530030101ff";
static const char fixed_rsa_sig[]="40ccea05d10f20a6765730eceef53d6f8a6c411ed452a66bb362d798ff75df13188d453a1905ec9414bd2d8618eb48f37c5cd3349eb507be77186e04dd4b569c97598aca199259759dcf131215b6dc09589634ffc231d4726de556a3fbde24fa98490df92335784a13e524a92a661932953d7c8c4f651cb2806124bc4ad6a829";
static const uint8_t rsa_sha256_alg[]={0x30,0x0d,0x06,0x09,0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x01,0x0B,0x05,0x00};

static bool test_fixed_rsa_vector(void)
{
    Env env;
    CHECK(env_init(&env));
    std::vector<uint8_t> n,d,tbs,expected;
    CHECK(hex_to_bytes(fixed_rsa_n,n)&&hex_to_bytes(fixed_rsa_d,d)&&
            hex_to_bytes(fixed_rsa_tbs,tbs)&&hex_to_bytes(fixed_rsa_sig,expected));
    hx509_private_key_t software_key;
    memset(&software_key,0,sizeof(software_key));
    software_key.rsa_n=n.data();
    software_key.rsa_n_length=n.size();
    software_key.rsa_d=d.data();
    software_key.rsa_d_length=d.size();
    std::vector<uint8_t> sw_sig(512,0U);
    size_t sw_sig_length=sw_sig.size();
    CHECK(hx509_tbs_sign(HX509_SIGNATURE_ALGORITHM_RSA_SHA256,tbs.data(),tbs.size(),
            &software_key,sw_sig.data(),&sw_sig_length));
    sw_sig.resize(sw_sig_length);
    CHECK(sw_sig==expected);

    hhsm_object_template_t tmpl;
    hhsm_object_template_init(&tmpl);
    snprintf(tmpl.label,sizeof(tmpl.label),"FixedRsa");
    hhsm_object_t *private_object=NULL;
    CHECK(hx509_hsm_import_private_key_struct(env.session,&software_key,
            HX509_SIGNATURE_ALGORITHM_RSA_SHA256,&tmpl,&private_object)==HHSM_OK);
    hx509_hsm_key_binding_t binding;
    hx509_hsm_key_binding_init(&binding,env.session,private_object);
    CHECK(hx509_hsm_key_binding_valid(&binding));
    hx509_private_key_t hsm_key=software_key;
    hx509_private_key_bind_hsm(&hsm_key,&binding);
    CHECK(hx509_private_key_is_hsm(&hsm_key));

    std::vector<uint8_t> hsm_sig(512,0U);
    size_t hsm_sig_length=hsm_sig.size();
    hhsm_error_t first_err=hx509_hsm_tbs_sign(HX509_SIGNATURE_ALGORITHM_RSA_SHA256,tbs.data(),tbs.size(),
            &hsm_key,hsm_sig.data(),&hsm_sig_length);
    CHECK(first_err==HHSM_OK);
    hsm_sig.resize(hsm_sig_length);
    CHECK(hsm_sig==expected);
    std::vector<uint8_t> legacy_sig(512,0U);
    size_t legacy_length=legacy_sig.size();
    CHECK(hx509_tbs_sign(HX509_SIGNATURE_ALGORITHM_RSA_SHA256,tbs.data(),tbs.size(),
            &hsm_key,legacy_sig.data(),&legacy_length));
    legacy_sig.resize(legacy_length);
    CHECK(legacy_sig==expected);

    /* 导出SPKI并验证固定签名 */
    std::vector<uint8_t> spki(HHSM_SOFT_MAX_OBJECT_BYTES,0U);
    size_t spki_length=0U;
    CHECK(hx509_hsm_export_public_key_spki(private_object,spki.data(),spki.size(),&spki_length)==HHSM_OK);
    spki.resize(spki_length);
    CHECK(hx509_public_key_verify(spki.data(),spki.size(),rsa_sha256_alg,sizeof(rsa_sha256_alg),
            expected.data(),expected.size(),tbs.data(),tbs.size()));
    hhsm_object_t *public_object=NULL;
    hhsm_object_template_t pub_tmpl;
    hhsm_object_template_init(&pub_tmpl);
    pub_tmpl.object_class=HHSM_OBJECT_CLASS_PUBLIC_KEY;
    pub_tmpl.usage=HHSM_OBJECT_USAGE_VERIFY;
    pub_tmpl.allowed_mechanisms[0]=HHSM_MECH_RSA_PKCS1_V15;
    pub_tmpl.allowed_mechanisms[1]=HHSM_MECH_RSA_PSS;
    pub_tmpl.allowed_mechanism_count=2U;
    snprintf(pub_tmpl.label,sizeof(pub_tmpl.label),"FixedRsaPub");
    CHECK(hx509_hsm_import_public_key_spki(env.session,spki.data(),spki.size(),&pub_tmpl,&public_object)==HHSM_OK);
    hx509_hsm_key_binding_t pub_binding;
    hx509_hsm_key_binding_init(&pub_binding,env.session,public_object);
    bool valid=false;
    CHECK(hx509_hsm_key_verify(&pub_binding,HX509_SIGNATURE_ALGORITHM_RSA_SHA256,
            expected.data(),expected.size(),tbs.data(),tbs.size(),&valid)==HHSM_OK&&valid);
    expected[0]^=0x01U;
    CHECK(hx509_hsm_key_verify(&pub_binding,HX509_SIGNATURE_ALGORITHM_RSA_SHA256,
            expected.data(),expected.size(),tbs.data(),tbs.size(),&valid)==HHSM_OK&&!valid);
    expected[0]^=0x01U;

    /* PSS确定性盐与显式PSS接口 */
    uint8_t salt[32];
    for(size_t i=0U;i<sizeof(salt);i++) salt[i]=(uint8_t)(i+1U);
    std::vector<uint8_t> sw_pss(512,0U),hsm_pss(512,0U);
    size_t sw_pss_length=sw_pss.size(),hsm_pss_length=hsm_pss.size();
    CHECK(hx509_tbs_sign_pss_ex(HX509_SIGNATURE_ALGORITHM_RSA_PSS,tbs.data(),tbs.size(),
            &software_key,salt,sizeof(salt),sw_pss.data(),&sw_pss_length));
    CHECK(hx509_tbs_sign_pss_ex(HX509_SIGNATURE_ALGORITHM_RSA_PSS,tbs.data(),tbs.size(),
            &hsm_key,salt,sizeof(salt),hsm_pss.data(),&hsm_pss_length));
    sw_pss.resize(sw_pss_length);
    hsm_pss.resize(hsm_pss_length);
    CHECK(sw_pss==hsm_pss);
    CHECK(hx509_hsm_tbs_sign_pss_ex(HX509_SIGNATURE_ALGORITHM_RSA_PSS,tbs.data(),tbs.size(),
            &hsm_key,NULL,0U,hsm_pss.data(),&hsm_pss_length)==HHSM_OK);
    bool pss_valid=false;
    CHECK(hx509_hsm_key_verify(&pub_binding,HX509_SIGNATURE_ALGORITHM_RSA_PSS,
            hsm_pss.data(),hsm_pss_length,tbs.data(),tbs.size(),&pss_valid)==HHSM_OK&&pss_valid);

    /* 策略拒绝/失败关闭且绝不回落到软件私钥 */
    hhsm_object_template_t deny_template;
    hhsm_object_template_init(&deny_template);
    deny_template.usage=HHSM_OBJECT_USAGE_DECRYPT;
    snprintf(deny_template.label,sizeof(deny_template.label),"FixedRsaNoSign");
    hhsm_object_t *deny_object=NULL;
    CHECK(hx509_hsm_import_private_key_struct(env.session,&software_key,
            HX509_SIGNATURE_ALGORITHM_RSA_SHA256,&deny_template,&deny_object)==HHSM_OK);
    hx509_hsm_key_binding_t deny_binding;
    hx509_hsm_key_binding_init(&deny_binding,env.session,deny_object);
    hx509_private_key_t deny_key=software_key;
    hx509_private_key_bind_hsm(&deny_key,&deny_binding);
    std::vector<uint8_t> reject(512,0xAA);
    size_t reject_length=reject.size();
    CHECK(hx509_hsm_tbs_sign(HX509_SIGNATURE_ALGORITHM_RSA_SHA256,tbs.data(),tbs.size(),
            &deny_key,reject.data(),&reject_length)==HHSM_ERR_POLICY);
    CHECK(reject_length==0U&&all_zero(reject.data(),reject.size()));
    reject.assign(512,0xAA);
    reject_length=reject.size();
    CHECK(!hx509_tbs_sign(HX509_SIGNATURE_ALGORITHM_RSA_SHA256,tbs.data(),tbs.size(),
            &deny_key,reject.data(),&reject_length));
    CHECK(reject_length==0U&&all_zero(reject.data(),reject.size()));
    /* 原软件私钥仍然可用，但HSM绑定失败不会回落到它 */
    sw_sig_length=sw_sig.size();
    CHECK(hx509_tbs_sign(HX509_SIGNATURE_ALGORITHM_RSA_SHA256,tbs.data(),tbs.size(),
            &software_key,sw_sig.data(),&sw_sig_length));

    hx509_private_key_t invalid_key=software_key;
    hx509_hsm_key_binding_t invalid_binding;
    hx509_hsm_key_binding_init(&invalid_binding,NULL,private_object);
    hx509_private_key_bind_hsm(&invalid_key,&invalid_binding);
    reject.assign(512,0xAA);
    reject_length=reject.size();
    CHECK(!hx509_tbs_sign(HX509_SIGNATURE_ALGORITHM_RSA_SHA256,tbs.data(),tbs.size(),
            &invalid_key,reject.data(),&reject_length));
    CHECK(reject_length==0U&&all_zero(reject.data(),reject.size()));

    /* 非法/缺失绑定返回明确错误 */
    hx509_private_key_t plain_key=software_key;
    CHECK(hx509_hsm_tbs_sign(HX509_SIGNATURE_ALGORITHM_RSA_SHA256,tbs.data(),tbs.size(),
            &plain_key,reject.data(),&reject_length)==HHSM_ERR_INVALID_ARGUMENT);

    CHECK(close_object(public_object));
    CHECK(close_object(deny_object));
    CHECK(close_object(private_object));
    CHECK(env_destroy(&env));
    return true;
}

/* ------------------------------------------------------------------------- */
/* RSA加解密与密钥协商                                                         */
/* ------------------------------------------------------------------------- */

static bool test_rsa_crypto_and_agreement(void)
{
    Env env;
    CHECK(env_init(&env));
    hhsm_mechanism_params_t gp;
    hhsm_mechanism_params_init(&gp);
    gp.mechanism=HHSM_MECH_RSA_PKCS1_V15;
    gp.key_bits=2048U;
    const hhsm_mechanism_t rsa_allowed[]={HHSM_MECH_RSA_PKCS1_V15,HHSM_MECH_RSA_PSS,HHSM_MECH_RSA_OAEP,HHSM_MECH_RSA_RSASVE};
    hhsm_object_t *private_object=NULL;
    CHECK(generate_private(&env,HHSM_MECH_RSA_PKCS1_V15,HHSM_OBJECT_USAGE_SIGN|HHSM_OBJECT_USAGE_DECRYPT,
            rsa_allowed,4U,"RsaCryptPriv",&gp,&private_object));
    hhsm_object_t *public_object=NULL;
    CHECK(export_public_import(&env,private_object,HHSM_MECH_RSA_PKCS1_V15,
            HHSM_OBJECT_USAGE_VERIFY|HHSM_OBJECT_USAGE_ENCRYPT,rsa_allowed,4U,"RsaCryptPub",&gp,&public_object));
    hx509_hsm_key_binding_t priv_binding,pub_binding;
    hx509_hsm_key_binding_init(&priv_binding,env.session,private_object);
    hx509_hsm_key_binding_init(&pub_binding,env.session,public_object);
    const uint8_t message[]="HSM RSA 签名与加解密消息";
    std::vector<uint8_t> signature;
    CHECK(hsm_sign_verify_with_spki(&env,private_object,public_object,
            HX509_SIGNATURE_ALGORITHM_RSA_SHA256,rsa_allowed,4U,
            rsa_sha256_alg,sizeof(rsa_sha256_alg),message,sizeof(message)-1U,signature));

    const uint8_t secret[]="rsa oaep label secret";
    uint8_t label[]={'l','a','b','e','l'};
    hhsm_mechanism_params_t params;
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_RSA_OAEP;
    params.hash=HHSM_HASH_SHA256;
    params.label=label;
    params.label_length=sizeof(label);
    std::vector<uint8_t> cipher(512,0U),plain(512,0U);
    size_t cipher_length=0U,plain_length=0U;
    CHECK(hx509_hsm_key_encrypt(&pub_binding,&params,secret,sizeof(secret)-1U,
            cipher.data(),cipher.size(),&cipher_length)==HHSM_OK);
    CHECK(cipher_length==256U);
    CHECK(hx509_hsm_key_decrypt(&priv_binding,&params,cipher.data(),cipher_length,
            plain.data(),plain.size(),&plain_length)==HHSM_OK);
    CHECK(plain_length==sizeof(secret)-1U&&memcmp(plain.data(),secret,plain_length)==0);
    uint8_t wrong_label[]={'w','r','o','n','g'};
    params.label=wrong_label;
    params.label_length=sizeof(wrong_label);
    plain.assign(512,0xAA);
    plain_length=plain.size();
    CHECK(hx509_hsm_key_decrypt(&priv_binding,&params,cipher.data(),cipher_length,
            plain.data(),plain.size(),&plain_length)==HHSM_ERR_AUTHENTICATION);
    CHECK(plain_length==0U&&all_zero(plain.data(),plain.size()));

    /* PKCS#1 v1.5加解密 */
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_RSA_PKCS1_V15;
    cipher.assign(512,0U);
    cipher_length=0U;
    CHECK(hx509_hsm_key_encrypt(&pub_binding,&params,secret,sizeof(secret)-1U,
            cipher.data(),cipher.size(),&cipher_length)==HHSM_OK);
    plain.assign(512,0U);
    plain_length=0U;
    CHECK(hx509_hsm_key_decrypt(&priv_binding,&params,cipher.data(),cipher_length,
            plain.data(),plain.size(),&plain_length)==HHSM_OK);
    CHECK(plain_length==sizeof(secret)-1U&&memcmp(plain.data(),secret,plain_length)==0);

    /* ECDH/X25519协商经HSM对象执行 */
    const hhsm_mechanism_t ecdh_allowed[]={HHSM_MECH_ECDH};
    hhsm_mechanism_params_t ecdh_gp;
    hhsm_mechanism_params_init(&ecdh_gp);
    ecdh_gp.mechanism=HHSM_MECH_ECDH;
    ecdh_gp.curve=HHSM_CURVE_P256;
    hhsm_object_t *ecdh_a=NULL,*ecdh_b=NULL;
    CHECK(generate_private(&env,HHSM_MECH_ECDH,HHSM_OBJECT_USAGE_DERIVE,
            ecdh_allowed,1U,"EcdhA",&ecdh_gp,&ecdh_a));
    CHECK(generate_private(&env,HHSM_MECH_ECDH,HHSM_OBJECT_USAGE_DERIVE,
            ecdh_allowed,1U,"EcdhB",&ecdh_gp,&ecdh_b));
    std::vector<uint8_t> pub_a(HHSM_SOFT_MAX_OBJECT_BYTES),pub_b(HHSM_SOFT_MAX_OBJECT_BYTES);
    size_t pub_a_length=0U,pub_b_length=0U;
    CHECK(hhsm_object_export_public_key(ecdh_a,pub_a.data(),pub_a.size(),&pub_a_length)==HHSM_OK);
    CHECK(hhsm_object_export_public_key(ecdh_b,pub_b.data(),pub_b.size(),&pub_b_length)==HHSM_OK);
    hx509_hsm_key_binding_t a_binding,b_binding;
    hx509_hsm_key_binding_init(&a_binding,env.session,ecdh_a);
    hx509_hsm_key_binding_init(&b_binding,env.session,ecdh_b);
    uint8_t shared_a[64],shared_b[64];
    size_t shared_a_length=0U,shared_b_length=0U;
    hhsm_mechanism_params_t agree_params;
    hhsm_mechanism_params_init(&agree_params);
    agree_params.mechanism=HHSM_MECH_ECDH;
    agree_params.curve=HHSM_CURVE_P256;
    CHECK(hx509_hsm_key_agree(&a_binding,&agree_params,pub_b.data(),pub_b_length,
            shared_a,sizeof(shared_a),&shared_a_length)==HHSM_OK);
    CHECK(hx509_hsm_key_agree(&b_binding,&agree_params,pub_a.data(),pub_a_length,
            shared_b,sizeof(shared_b),&shared_b_length)==HHSM_OK);
    CHECK(shared_a_length==32U&&shared_a_length==shared_b_length&&memcmp(shared_a,shared_b,shared_a_length)==0);

    CHECK(close_object(ecdh_a));
    CHECK(close_object(ecdh_b));
    CHECK(close_object(public_object));
    CHECK(close_object(private_object));
    CHECK(env_destroy(&env));
    return true;
}

/* ------------------------------------------------------------------------- */
/* 签名算法覆盖                                                               */
/* ------------------------------------------------------------------------- */

static bool test_sign_algorithms(void)
{
    Env env;
    CHECK(env_init(&env));
    const uint8_t message[]="hx509 HSM algorithm coverage message";
    size_t message_length=sizeof(message)-1U;

    /* ECDSA P-256 */
    {
        const hhsm_mechanism_t allowed[]={HHSM_MECH_ECDSA};
        hhsm_mechanism_params_t gp;
        hhsm_mechanism_params_init(&gp);
        gp.mechanism=HHSM_MECH_ECDSA;
        gp.curve=HHSM_CURVE_P256;
        static const uint8_t alg[]={0x30,0x0A,0x06,0x08,0x2A,0x86,0x48,0xCE,0x3D,0x04,0x03,0x02};
        hhsm_object_t *priv=NULL,*pub=NULL;
        std::vector<uint8_t> spki,sig;
        CHECK(generate_private(&env,HHSM_MECH_ECDSA,HHSM_OBJECT_USAGE_SIGN,allowed,1U,"EcPriv",&gp,&priv));
        CHECK(export_spki_and_import_public(&env,priv,allowed,1U,"EcPub",spki,&pub));
        CHECK(hsm_sign_verify_with_spki(&env,priv,pub,HX509_SIGNATURE_ALGORITHM_ECDSA_SHA256,
                allowed,1U,alg,sizeof(alg),message,message_length,sig));
        CHECK(close_object(pub));
        CHECK(close_object(priv));
    }
    /* Ed25519 / Ed448 */
    for(int which=0;which<2;which++)
    {
        const hhsm_mechanism_t allowed[]={HHSM_MECH_EDDSA};
        hhsm_mechanism_params_t gp;
        hhsm_mechanism_params_init(&gp);
        gp.mechanism=HHSM_MECH_EDDSA;
        gp.algorithm=which?HHSM_EDDSA_ED448:HHSM_EDDSA_ED25519;
        gp.variant=HHSM_EDDSA_VARIANT_PURE;
        static const uint8_t alg25519[]={0x30,0x05,0x06,0x03,0x2B,0x65,0x70};
        static const uint8_t alg448[]={0x30,0x05,0x06,0x03,0x2B,0x65,0x71};
        hhsm_object_t *priv=NULL,*pub=NULL;
        std::vector<uint8_t> spki,sig;
        CHECK(generate_private(&env,HHSM_MECH_EDDSA,HHSM_OBJECT_USAGE_SIGN,allowed,1U,
                which?"Ed448Priv":"Ed25519Priv",&gp,&priv));
        CHECK(export_spki_and_import_public(&env,priv,allowed,1U,
                which?"Ed448Pub":"Ed25519Pub",spki,&pub));
        CHECK(hsm_sign_verify_with_spki(&env,priv,pub,
                which?HX509_SIGNATURE_ALGORITHM_ED448:HX509_SIGNATURE_ALGORITHM_ED25519,
                allowed,1U,which?alg448:alg25519,which?sizeof(alg448):sizeof(alg25519),
                message,message_length,sig));
        CHECK(close_object(pub));
        CHECK(close_object(priv));
    }
    /* SM2 */
    {
        const hhsm_mechanism_t allowed[]={HHSM_MECH_SM2,HHSM_MECH_SM2_ECDH};
        static const uint8_t alg[]={0x30,0x0A,0x06,0x08,0x2A,0x81,0x1C,0xCF,0x55,0x01,0x83,0x75};
        hhsm_mechanism_params_t gp;
        hhsm_mechanism_params_init(&gp);
        gp.mechanism=HHSM_MECH_SM2;
        hhsm_object_t *priv=NULL,*pub=NULL;
        std::vector<uint8_t> spki,sig;
        CHECK(generate_private(&env,HHSM_MECH_SM2,HHSM_OBJECT_USAGE_SIGN|HHSM_OBJECT_USAGE_DECRYPT,
                allowed,2U,"Sm2Priv",&gp,&priv));
        CHECK(export_spki_and_import_public(&env,priv,allowed,2U,"Sm2Pub",spki,&pub));
        CHECK(hsm_sign_verify_with_spki(&env,priv,pub,HX509_SIGNATURE_ALGORITHM_SM2_SM3,
                allowed,2U,alg,sizeof(alg),message,message_length,sig));
        CHECK(close_object(pub));
        CHECK(close_object(priv));
    }
    /* GOST R 34.10-2012 256/512 */
    for(int which=0;which<2;which++)
    {
        const hhsm_mechanism_t allowed[]={HHSM_MECH_GOST_R3410_2012};
        hhsm_mechanism_params_t gp;
        hhsm_mechanism_params_init(&gp);
        gp.mechanism=HHSM_MECH_GOST_R3410_2012;
        gp.curve=which?HHSM_CURVE_GC512B:HHSM_CURVE_GC256B;
        static const uint8_t alg256[]={0x30,0x0A,0x06,0x08,0x2A,0x85,0x03,0x07,0x01,0x01,0x03,0x02};
        static const uint8_t alg512[]={0x30,0x0A,0x06,0x08,0x2A,0x85,0x03,0x07,0x01,0x01,0x03,0x03};
        hhsm_object_t *priv=NULL,*pub=NULL;
        std::vector<uint8_t> spki,sig;
        CHECK(generate_private(&env,HHSM_MECH_GOST_R3410_2012,HHSM_OBJECT_USAGE_SIGN,allowed,1U,
                which?"Gost512Priv":"Gost256Priv",&gp,&priv));
        CHECK(export_spki_and_import_public(&env,priv,allowed,1U,
                which?"Gost512Pub":"Gost256Pub",spki,&pub));
        CHECK(hsm_sign_verify_with_spki(&env,priv,pub,
                which?HX509_SIGNATURE_ALGORITHM_GOST_R3410_2012_512:HX509_SIGNATURE_ALGORITHM_GOST_R3410_2012_256,
                allowed,1U,which?alg512:alg256,which?sizeof(alg512):sizeof(alg256),
                message,message_length,sig));
        CHECK(close_object(pub));
        CHECK(close_object(priv));
    }
    /* ML-DSA 44 */
    {
        const hhsm_mechanism_t allowed[]={HHSM_MECH_ML_DSA};
        hhsm_mechanism_params_t gp;
        hhsm_mechanism_params_init(&gp);
        gp.mechanism=HHSM_MECH_ML_DSA;
        gp.variant=HHSM_MLDSA_44;
        static const uint8_t alg[]={0x30,0x0B,0x06,0x09,0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x03,0x11};
        hhsm_object_t *priv=NULL,*pub=NULL;
        std::vector<uint8_t> spki,sig;
        CHECK(generate_private(&env,HHSM_MECH_ML_DSA,HHSM_OBJECT_USAGE_SIGN,allowed,1U,"MlDsaPriv",&gp,&priv));
        CHECK(export_spki_and_import_public(&env,priv,allowed,1U,"MlDsaPub",spki,&pub));
        CHECK(hsm_sign_verify_with_spki(&env,priv,pub,HX509_SIGNATURE_ALGORITHM_ML_DSA_44,
                allowed,1U,alg,sizeof(alg),message,message_length,sig));
        CHECK(close_object(pub));
        CHECK(close_object(priv));
    }
    /* SLH-DSA SHA2-128S */
    {
        const hhsm_mechanism_t allowed[]={HHSM_MECH_SLH_DSA};
        hhsm_mechanism_params_t gp;
        hhsm_mechanism_params_init(&gp);
        gp.mechanism=HHSM_MECH_SLH_DSA;
        gp.variant=HHSM_SLHDSA_SHA2_128S;
        static const uint8_t alg[]={0x30,0x0B,0x06,0x09,0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x03,0x14};
        hhsm_object_t *priv=NULL,*pub=NULL;
        std::vector<uint8_t> spki,sig;
        CHECK(generate_private(&env,HHSM_MECH_SLH_DSA,HHSM_OBJECT_USAGE_SIGN,allowed,1U,"SlhPriv",&gp,&priv));
        CHECK(export_spki_and_import_public(&env,priv,allowed,1U,"SlhPub",spki,&pub));
        CHECK(hsm_sign_verify_with_spki(&env,priv,pub,HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_128S,
                allowed,1U,alg,sizeof(alg),message,message_length,sig));
        CHECK(close_object(pub));
        CHECK(close_object(priv));
    }
    /* Falcon 512：通过通用HSM对象操作路径验证 */
    {
        const hhsm_mechanism_t allowed[]={HHSM_MECH_FALCON};
        hhsm_mechanism_params_t gp;
        hhsm_mechanism_params_init(&gp);
        gp.mechanism=HHSM_MECH_FALCON;
        gp.variant=HHSM_FALCON_512;
        hhsm_object_t *priv=NULL,*pub=NULL;
        CHECK(generate_private(&env,HHSM_MECH_FALCON,HHSM_OBJECT_USAGE_SIGN,allowed,1U,"FalconPriv",&gp,&priv));
        CHECK(export_public_import(&env,priv,HHSM_MECH_FALCON,HHSM_OBJECT_USAGE_VERIFY,
                allowed,1U,"FalconPub",&gp,&pub));
        hx509_hsm_key_binding_t priv_binding,pub_binding;
        hx509_hsm_key_binding_init(&priv_binding,env.session,priv);
        hx509_hsm_key_binding_init(&pub_binding,env.session,pub);
        hhsm_mechanism_params_t sp;
        hhsm_mechanism_params_init(&sp);
        sp.mechanism=HHSM_MECH_FALCON;
        sp.variant=HHSM_FALCON_512;
        std::vector<uint8_t> sig(2048,0U);
        size_t sig_length=0U;
        CHECK(hx509_hsm_key_use(&priv_binding,HHSM_OPERATION_KIND_SIGN,&sp,message,message_length,
                NULL,0U,sig.data(),sig.size(),&sig_length)==HHSM_OK);
        CHECK(sig_length>0U&&sig_length<=HFALCON_512_SIGNATURE_BYTES);
        CHECK(hx509_hsm_key_use(&pub_binding,HHSM_OPERATION_KIND_VERIFY,&sp,message,message_length,
                sig.data(),sig_length,NULL,0U,NULL)==HHSM_OK);
        sig[sig_length/2U]^=0x01U;
        CHECK(hx509_hsm_key_use(&pub_binding,HHSM_OPERATION_KIND_VERIFY,&sp,message,message_length,
                sig.data(),sig_length,NULL,0U,NULL)==HHSM_ERR_AUTHENTICATION);
        CHECK(close_object(pub));
        CHECK(close_object(priv));
    }
    CHECK(env_destroy(&env));
    return true;
}

/* ------------------------------------------------------------------------- */
/* 有状态签名与持久化失败/回滚                                                 */
/* ------------------------------------------------------------------------- */

static bool stateful_sign_object(Env *env,hhsm_object_t *object,uint8_t *signature,size_t *signature_length,
        const uint8_t *message,size_t message_length)
{
    hx509_hsm_key_binding_t binding;
    hx509_hsm_key_binding_init(&binding,env->session,object);
    hx509_private_key_t key;
    memset(&key,0,sizeof(key));
    hx509_private_key_bind_hsm(&key,&binding);
    return hx509_tbs_sign_stateful(HX509_SIGNATURE_ALGORITHM_HSS_LMS,message,message_length,
            &key,signature,signature_length);
}

static bool hsm_verify_stateful(Env *env,hhsm_object_t *public_object,hhsm_mechanism_t mechanism,
        const uint8_t *message,size_t message_length,const uint8_t *signature,size_t signature_length)
{
    hx509_hsm_key_binding_t binding;
    hx509_hsm_key_binding_init(&binding,env->session,public_object);
    hhsm_mechanism_params_t params;
    hhsm_mechanism_params_init(&params);
    params.mechanism=mechanism;
    return hx509_hsm_key_use(&binding,HHSM_OPERATION_KIND_VERIFY,&params,message,message_length,
            signature,signature_length,NULL,0U,NULL)==HHSM_OK;
}

static bool test_stateful_signatures(void)
{
    Env env;
    CHECK(env_init(&env));
    const uint8_t message[]="hx509 stateful LMS/HSS/XMSS message";
    size_t message_length=sizeof(message)-1U;
    const hhsm_mechanism_t lms_allowed[]={HHSM_MECH_LMS};
    const hhsm_mechanism_t hss_allowed[]={HHSM_MECH_HSS};
    const hhsm_mechanism_t xmss_allowed[]={HHSM_MECH_XMSS};

    /* LMS */
    {
        hhsm_mechanism_params_t gp;
        hhsm_mechanism_params_init(&gp);
        gp.mechanism=HHSM_MECH_LMS;
        gp.lms_type=HLMS_LMS_TYPE_SHA256_M32_H5;
        gp.ots_type=HLMS_LMOTS_TYPE_SHA256_N32_W8;
        hhsm_object_t *priv=NULL,*pub=NULL;
        CHECK(generate_private(&env,HHSM_MECH_LMS,HHSM_OBJECT_USAGE_SIGN,lms_allowed,1U,"LmsPriv",&gp,&priv));
        CHECK(export_public_import(&env,priv,HHSM_MECH_LMS,HHSM_OBJECT_USAGE_VERIFY,
                lms_allowed,1U,"LmsPub",&gp,&pub));
        std::vector<uint8_t> sig(8192,0U);
        size_t sig_length=sig.size();
        hx509_hsm_key_binding_t binding;
        hx509_hsm_key_binding_init(&binding,env.session,priv);
        hx509_private_key_t key;
        memset(&key,0,sizeof(key));
        hx509_private_key_bind_hsm(&key,&binding);
        /* 非状态化接口拒绝HSS/LMS且不推进状态 */
        size_t reject_length=sig.size();
        CHECK(!hx509_tbs_sign(HX509_SIGNATURE_ALGORITHM_HSS_LMS,message,message_length,
                &key,sig.data(),&reject_length));
        hhsm_stateful_signature_info_t info;
        CHECK(hhsm_object_stateful_signature_info(priv,&info)==HHSM_OK&&info.leaf_index==0U);
        CHECK(stateful_sign_object(&env,priv,sig.data(),&sig_length,message,message_length));
        CHECK(hhsm_object_stateful_signature_info(priv,&info)==HHSM_OK&&info.leaf_index==1U);
        CHECK(hsm_verify_stateful(&env,pub,HHSM_MECH_LMS,message,message_length,sig.data(),sig_length));
        /* 直接HSM状态化签名入口也推进状态 */
        sig.assign(8192,0U);
        sig_length=sig.size();
        hhsm_mechanism_params_t sp;
        hhsm_mechanism_params_init(&sp);
        sp.mechanism=HHSM_MECH_LMS;
        CHECK(hx509_hsm_stateful_sign(&binding,HHSM_MECH_LMS,message,message_length,&sp,
                sig.data(),&sig_length)==HHSM_OK);
        CHECK(hhsm_object_stateful_signature_info(priv,&info)==HHSM_OK&&info.leaf_index==2U);
        CHECK(close_object(pub));
        CHECK(close_object(priv));
    }
    /* HSS */
    {
        hhsm_mechanism_params_t gp;
        hhsm_mechanism_params_init(&gp);
        gp.mechanism=HHSM_MECH_HSS;
        gp.hss_levels=1U;
        gp.hss_lms_types[0]=HLMS_LMS_TYPE_SHA256_M32_H5;
        gp.hss_ots_types[0]=HLMS_LMOTS_TYPE_SHA256_N32_W8;
        hhsm_object_t *priv=NULL,*pub=NULL;
        CHECK(generate_private(&env,HHSM_MECH_HSS,HHSM_OBJECT_USAGE_SIGN,hss_allowed,1U,"HssPriv",&gp,&priv));
        CHECK(export_public_import(&env,priv,HHSM_MECH_HSS,HHSM_OBJECT_USAGE_VERIFY,
                hss_allowed,1U,"HssPub",&gp,&pub));
        std::vector<uint8_t> sig(8192,0U);
        size_t sig_length=sig.size();
        CHECK(stateful_sign_object(&env,priv,sig.data(),&sig_length,message,message_length));
        hhsm_stateful_signature_info_t info;
        CHECK(hhsm_object_stateful_signature_info(priv,&info)==HHSM_OK&&info.leaf_index==1U);
        CHECK(hsm_verify_stateful(&env,pub,HHSM_MECH_HSS,message,message_length,sig.data(),sig_length));
        CHECK(close_object(pub));
        CHECK(close_object(priv));
    }
    /* XMSS */
    {
        hhsm_mechanism_params_t gp;
        hhsm_mechanism_params_init(&gp);
        gp.mechanism=HHSM_MECH_XMSS;
        gp.variant=HXMSS_OID_SHA2_10_256;
        hhsm_object_t *priv=NULL,*pub=NULL;
        CHECK(generate_private(&env,HHSM_MECH_XMSS,HHSM_OBJECT_USAGE_SIGN,xmss_allowed,1U,"XmssPriv",&gp,&priv));
        CHECK(export_public_import(&env,priv,HHSM_MECH_XMSS,HHSM_OBJECT_USAGE_VERIFY,
                xmss_allowed,1U,"XmssPub",&gp,&pub));
        std::vector<uint8_t> sig(65536,0U);
        size_t sig_length=sig.size();
        CHECK(stateful_sign_object(&env,priv,sig.data(),&sig_length,message,message_length));
        hhsm_stateful_signature_info_t info;
        CHECK(hhsm_object_stateful_signature_info(priv,&info)==HHSM_OK&&info.leaf_index==1U);
        CHECK(hsm_verify_stateful(&env,pub,HHSM_MECH_XMSS,message,message_length,sig.data(),sig_length));
        CHECK(close_object(pub));
        CHECK(close_object(priv));
    }
    CHECK(env_destroy(&env));

    /* mock provider：写失败/冲突均不得返回签名或推进状态 */
    const uint32_t faults[]={HHSM_MOCK_FAIL_STATE_WRITE,HHSM_MOCK_FAIL_STATE_CONFLICT};
    for(size_t fi=0U;fi<sizeof(faults)/sizeof(faults[0]);fi++)
    {
        Env mock;
        CHECK(env_init(&mock,true,faults[fi]));
        hhsm_mechanism_params_t gp;
        hhsm_mechanism_params_init(&gp);
        gp.mechanism=HHSM_MECH_LMS;
        gp.lms_type=HLMS_LMS_TYPE_SHA256_M32_H5;
        gp.ots_type=HLMS_LMOTS_TYPE_SHA256_N32_W8;
        hhsm_object_t *priv=NULL;
        CHECK(generate_private(&mock,HHSM_MECH_LMS,HHSM_OBJECT_USAGE_SIGN,lms_allowed,1U,"MockFaultLms",&gp,&priv));
        std::vector<uint8_t> sig(8192,0xAA);
        size_t sig_length=sig.size();
        hx509_hsm_key_binding_t binding;
        hx509_hsm_key_binding_init(&binding,mock.session,priv);
        hx509_private_key_t key;
        memset(&key,0,sizeof(key));
        hx509_private_key_bind_hsm(&key,&binding);
        hhsm_error_t err=hx509_hsm_tbs_sign_stateful(HX509_SIGNATURE_ALGORITHM_HSS_LMS,
                message,message_length,&key,sig.data(),&sig_length);
        CHECK(err==((faults[fi]==HHSM_MOCK_FAIL_STATE_WRITE)?HHSM_ERR_PROVIDER_FAILURE:HHSM_ERR_CONFLICT));
        CHECK(sig_length==0U&&all_zero(sig.data(),sig.size()));
        hhsm_stateful_signature_info_t info;
        CHECK(hhsm_object_stateful_signature_info(priv,&info)==HHSM_OK);
        CHECK(info.leaf_index==0U&&info.state_generation==0U);
        CHECK(close_object(priv));
        CHECK(env_destroy(&mock));
    }
    return true;
}

/* ------------------------------------------------------------------------- */
/* PEM/PKCS#12导入、公钥导出与受策略保护包装                                    */
/* ------------------------------------------------------------------------- */

static const char pem_rsa1024[]=
"-----BEGIN PRIVATE KEY-----\n"
"MIICdgIBADANBgkqhkiG9w0BAQEFAASCAmAwggJcAgEAAoGBAMo7DFNMqywUA1O/\n"
"qvWqCOm6rGrUAcR+dKsSXw6y2qiKO7APDDyotc0b4Mxwqjga98npex2RBIwUoCGJ\n"
"iEmMXo/a8RbXVUZ+ZwcAX7PC+XeXVC5qoajaBBkd2MvYmib/2PqnNrgvhHsUL5dO\n"
"xhC7cRqxLM/g45k3Yyw+nGa+WkTdAgMBAAECgYBMBT5w4dVG0I8foGFnz+9hzWab\n"
"Ee9IKjE5TcKmB93ilXQyjrWO5+zPmbc7ou6aAKk9IaPCTY1kCyzW7pho7Xdt+RFq\n"
"TgVXGZZfqtixO7f2/5oqZAkd00eOn9ZrhBpVMu4yXbbDvhDyFe4/oy0HGDjRUhxa\n"
"Lf6ZlBuTherxm4eFkQJBAPBQwRs9UtqaMAQlagA9pV5UsQjV1WT4IxDURMPfXgCd\n"
"ETNkB6pP0SmxQm5xhv9N2HY1UtoWpug9s0OU5IJB15sCQQDXbfbjiujNbuOxCFNw\n"
"68JZaCFVdNovyOWORkpenQLNEjVkmTCS9OayK09ADEYtsdpUGKeF+2EYBNkFr5px\n"
"CajnAkBMYI4PNz1HBuwt1SpMa0tMoMQnV7bbwVV7usskKbC5pzHZUHhzM6z5gEHp\n"
"0iEisT4Ty7zKXZqsgzefSgoaMAzzAkEAoCIaUhtwXzwdPfvNYnOs3J6doJMimECB\n"
"+lbfcyLM8TimvadtRt+KGEg/OYGmLNM2UiqdY+duzdbUpvhYGcwvYwJAQvaoi9z2\n"
"CkiwSs/PFrLaNlfLJmXRsUBzmiWYoh6+IQJJorEXz7ewI72ee9RBO4s746cgUFwH\n"
"Ri+qO+HhZFUBqQ==\n"
"-----END PRIVATE KEY-----\n";

static const char pem_ec[]=
"-----BEGIN EC PRIVATE KEY-----\n"
"MHcCAQEEIDYEX2yQlhJXDIwBEwcfyAn2eICEKJxqsAPGChey1a2toAoGCCqGSM49\n"
"AwEHoUQDQgAEJXwAdITiPFcSUsaRI2nlzTNRn++q6F38XrH8m8sf28DQ+2Oob5SU\n"
"zvgjVS0e70pIqH6bSXDgPc8mKtSs9Zi26Q==\n"
"-----END EC PRIVATE KEY-----\n";

static const char pem_ed25519[]=
"-----BEGIN PRIVATE KEY-----\n"
"MC4CAQAwBQYDK2VwBCIEINTuctv5E1hK1bbY8fdp+K06/nwoy/HU++CXqI9EdVhC\n"
"-----END PRIVATE KEY-----\n";

static const char pem_sm2[]=
"-----BEGIN PRIVATE KEY-----\n"
"MIGHAgEAMBMGByqGSM49AgEGCCqBHM9VAYItBG0wawIBAQQgSKhk+4xGyDI+IS2H\n"
"WVfFPDxh1qv5+wtrddaIsGNXGZihRANCAAQwqeNkWp7fiu1KZnuDkAucpM8piEzE\n"
"TL1ymrcrOBvv8mhNNkeb20asbWgFQI2zOrSM99/sXGn9rM2/usM/Mlca\n"
"-----END PRIVATE KEY-----\n";

static const char pem_dsa[]=
"-----BEGIN DSA PRIVATE KEY-----\n"
"MIIBvQIBAAKBgQD9Ko2Ezy2mKeOV4oJsjy8Ves9Av6bPvr5y6iFTVpGQewjzsAHS\n"
"l3eAxwyrvE0cx8cQ4ODieVRnWibZIEoF2NRUBw3l/6o8wo1BZTnF7wtZpNr6QcCQ\n"
"QNC3CaQZ0lw2rOewGxqZpeXmYurfceRnsZBSpQiw8kW+JTgCbRJtVAYF1wIVAN+X\n"
"sK/vqcIQlD6ZV055LoV4qv0jAoGBAL52x3C4paZkU61ZTiIgUKPXBpanQ4a7nsjd\n"
"iSjzgnto+rveVuFkZQKaD7Wts8SLpojBat7supr+qF1pWVpRwxOXofdO72XdKm5u\n"
"3co7sLnqf/WVCmzX9/unlAsGfDG1R6RqA71MnQJ5q56LwAzqK23ZfGt5v1Wpho36\n"
"FY/JnLZ2AoGBAMyZoH2YF7/wO7CbGD6bGet3q+zxksOp+6gz2+ae23Gajpd3u4Jz\n"
"bOxqjk4vrQaTrMPRRWXWJxC5WwLMalzwke75wi8gGT6+EUxFoLXlSmRQN+h4f+Ab\n"
"OHFQiiW9v3xrgUKPiYWPEz/bhYw5DC73vPfkHXxmV495KiSIx4fvfH1BAhUAv3HU\n"
"l7iXVdDF5BKF2B+Vd8w9+MI=\n"
"-----END DSA PRIVATE KEY-----\n";

static const char encrypted_pkcs8_ed25519_hex[]="3081a3305f06092a864886f70d01050d3052303106092a864886f70d01050c302404103811cea6ec4cbde6e9606bcd94622d2002020800300c06082a864886f70d020b0500301d060960864801650304012a0410f0cecfeccfc70d792c75d57fb9eb9e8b044071e122272e002ff3d2974e69e8f03c9f4bff8781b375c41876c978d5cb162bdc31514856f42565e848efef295b173cb218a0e5632405031f864e70c022c3f9ef";

static const char pem_pkcs12_hex[]=
    "308204850201033082042b06092a864886f70d010701a082041c04820418308204143082029a06092a864886f70d010706a082028b3082"
    "02870201003082028006092a864886f70d010701305f06092a864886f70d01050d3052303106092a864886f70d01050c302404108eedb9"
    "558bd564ee8ce862749e1d338c02020800300c06082a864886f70d02090500301d060960864801650304012a041060f419b0a5fcb2a3e0"
    "9673572c47ba5f808202102910002d5527456552696f34c0582c4fd9cd113939294ad634c1da89ace3c17e8b0be5064472dd4a4fb00442"
    "4c40f9106bc04d00fd4d5949b92e001b3779b6c7ce521be53ad6597ac69093dd0c451a81890a58f41773afdc64d5ffaed9724e3811ab47"
    "58e68d5f20cb5ee912eb1f4c4066f084a564ae675e829731db5f90d465fd2840404f8091f64d7e27d2111d5453a6e765f2ccccdc10a383"
    "d8ef631daea1d646290d460beb2b4bf393b38e5f7df723134fbaa2c2a3eb984482c1f8ff5835c4ca80cc95713b6e8ab3846491abb7f13a"
    "50cef9daa67318ae97ba1475fdba1cd120ce4d360cb92278f3e76075ef5d5cd2cb43165cbfe21f10cbed8c48b3e217a637bb373b5fb8b3"
    "24392e8b0079d153f93558b357e86d432c48853adee161eb0031233634d2373ecdd77bd4a587378c9cb7687c6d6b239958590f07a95081"
    "c0604c8a83f4ea23c53c3b4f59c7aa9e7a4d921e734fc681d1b077230e45bbde73d07a68530a59ff8bcb110ed39ed9a4d9106de2bf9fc3"
    "81df42a8345620c90f1beda3cd89f2b36f4f060f08ec13064f3c0dbf1cce1cf41f67bb5cb872857ca055058a0169affc983bb51ef30132"
    "bbc677991560843553dd553626f5be3bd524d5b2f2265cee90258449cb0f7adfe64a3724bbbc21cb8d18cf6ff5afc1b39db28f3e82c98f"
    "e62f1686b92f71af4ceae80aad0e1ddcda3f6e88650b525ee1cf92b7e79bd146114fa765a822928df0b912e63082017206092a864886f7"
    "0d010701a08201630482015f3082015b30820157060b2a864886f70d010c0a0102a081f73081f4305f06092a864886f70d01050d305230"
    "3106092a864886f70d01050c30240410c684ea7d8e896ab2fcfcb538c3dd3bbf02020800300c06082a864886f70d02090500301d060960"
    "864801650304012a0410241698e629ea0c39c7d617777984d3c7048190cb708039d5ceca597f933ac8cd42029f9a39c8ea716a2f442484"
    "920a5880e068158fcfaa04e40991fbdc2c662db80ce72605bce1143d55567f6e497d1f16f9b6dfb39fec14eaf0d66e8517ecdc5148c08e"
    "63756ad2d9001ca5a226b789cd4a12d2bedd335a9a7e2998c93ddb645c1f85d3a088e33a64fec689371d484487abd16402461f527e66e2"
    "a82c2a2fd885de6b314e302306092a864886f70d010915311604146c39e77980d1be3c8ac4f66652610f9912342430302706092a864886"
    "f70d010914311a1e180070003100320020006d006100630020007400650073007430513041300d0609608648016503040202050004302d"
    "7ada921ede41c179810ab3649dbcaabfbd9294af2c345dc06375f8fa815bf98b76bda46f82aa06a62f83a9bbbc95ee04088252cf3c2e89"
    "5f3d02020800"
;

static bool test_pem_import_and_spki(void)
{
    Env env;
    CHECK(env_init(&env));
    const uint8_t message[]="pem import and sign message";
    size_t message_length=sizeof(message)-1U;
    struct PemCase
    {
        const char *pem;
        hx509_signature_algorithm_t algorithm;
        const uint8_t *alg_der;
        size_t alg_der_length;
        hhsm_mechanism_t mechanism;
    };
    static const uint8_t rsa_alg[]={0x30,0x0D,0x06,0x09,0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x01,0x0B,0x05,0x00};
    static const uint8_t ec_alg[]={0x30,0x0A,0x06,0x08,0x2A,0x86,0x48,0xCE,0x3D,0x04,0x03,0x02};
    static const uint8_t ed_alg[]={0x30,0x05,0x06,0x03,0x2B,0x65,0x70};
    static const uint8_t sm2_alg[]={0x30,0x0A,0x06,0x08,0x2A,0x81,0x1C,0xCF,0x55,0x01,0x83,0x75};
    static const uint8_t dsa_alg[]={0x30,0x0B,0x06,0x09,0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x03,0x02};
    const PemCase cases[]={
        {pem_rsa1024,HX509_SIGNATURE_ALGORITHM_RSA_SHA256,rsa_alg,sizeof(rsa_alg),HHSM_MECH_RSA_PKCS1_V15},
        {pem_ec,HX509_SIGNATURE_ALGORITHM_ECDSA_SHA256,ec_alg,sizeof(ec_alg),HHSM_MECH_ECDSA},
        {pem_ed25519,HX509_SIGNATURE_ALGORITHM_ED25519,ed_alg,sizeof(ed_alg),HHSM_MECH_EDDSA},
        {pem_sm2,HX509_SIGNATURE_ALGORITHM_SM2_SM3,sm2_alg,sizeof(sm2_alg),HHSM_MECH_SM2},
        {pem_dsa,HX509_SIGNATURE_ALGORITHM_DSA_SHA256,dsa_alg,sizeof(dsa_alg),HHSM_MECH_DSA}
    };
    for(size_t i=0U;i<sizeof(cases)/sizeof(cases[0]);i++)
    {
        hhsm_object_t *priv=NULL;
        CHECK(hx509_hsm_import_private_key_pem(env.session,(const uint8_t *)cases[i].pem,
                strlen(cases[i].pem),NULL,0U,NULL,&priv)==HHSM_OK);
        /* 导出PEM公钥并解析回SPKI */
        std::vector<char> pem(8192,0);
        size_t pem_length=0U;
        CHECK(hx509_hsm_export_public_key_pem(priv,pem.data(),pem.size(),&pem_length)==HHSM_OK);
        CHECK(pem_length>32U&&strstr(pem.data(),"-----BEGIN PUBLIC KEY-----")!=NULL);
        std::vector<uint8_t> spki;
        {
            std::string text(pem.data(),pem_length);
            size_t begin=text.find("-----BEGIN PUBLIC KEY-----");
            size_t end=text.find("-----END PUBLIC KEY-----");
            CHECK(begin!=std::string::npos&&end!=std::string::npos&&end>begin);
            text=text.substr(begin,end-begin+strlen("-----END PUBLIC KEY-----"));
            hhsm_object_t *pub=NULL;
            CHECK(hx509_hsm_import_public_key_spki(env.session,(const uint8_t *)text.data(),text.size(),
                    NULL,&pub)==HHSM_OK);
            CHECK(close_object(pub));
        }
        CHECK(hx509_hsm_export_public_key_spki(priv,NULL,0U,&pem_length)!=HHSM_OK);
        spki.assign(HHSM_SOFT_MAX_OBJECT_BYTES,0U);
        size_t spki_length=spki.size();
        CHECK(hx509_hsm_export_public_key_spki(priv,spki.data(),spki.size(),&spki_length)==HHSM_OK);
        spki.resize(spki_length);
        hx509_hsm_key_binding_t binding;
        hx509_hsm_key_binding_init(&binding,env.session,priv);
        hx509_private_key_t key;
        memset(&key,0,sizeof(key));
        hx509_private_key_bind_hsm(&key,&binding);
        std::vector<uint8_t> sig(65536,0U);
        size_t sig_length=sig.size();
        CHECK(hx509_tbs_sign(cases[i].algorithm,message,message_length,&key,sig.data(),&sig_length));
        sig.resize(sig_length);
        CHECK(hx509_public_key_verify(spki.data(),spki.size(),cases[i].alg_der,cases[i].alg_der_length,
                sig.data(),sig.size(),message,message_length));
        CHECK(close_object(priv));
    }
    /* 错误输入/错误口令失败关闭 */
    hhsm_object_t *bad=NULL;
    CHECK(hx509_hsm_import_private_key_pem(env.session,(const uint8_t *)"not a key",9U,NULL,0U,NULL,&bad)!=HHSM_OK);
    CHECK(bad==NULL);
    CHECK(hx509_hsm_import_private_key_pem(env.session,(const uint8_t *)pem_rsa1024,strlen(pem_rsa1024),
            (const uint8_t *)"wrong",5U,NULL,&bad)==HHSM_OK); /* 未加密PEM忽略口令成功解析 */
    CHECK(close_object(bad));
    bad=NULL;
    CHECK(env_destroy(&env));
    return true;
}

static bool test_pkcs12_import(void)
{
    Env env;
    CHECK(env_init(&env));
    std::vector<uint8_t> pfx;
    CHECK(hex_to_bytes(pem_pkcs12_hex,pfx));
    const uint8_t password[]="testpass";
    const uint8_t wrong_password[]="wrongpass";
    hhsm_object_t *private_object=NULL;
    CHECK(hx509_hsm_import_private_key_pkcs12(env.session,pfx.data(),pfx.size(),
            wrong_password,sizeof(wrong_password)-1U,NULL,&private_object)!=HHSM_OK);
    CHECK(private_object==NULL);
    /* 加密PKCS#8 DER导入（口令正确/错误） */
    {
        std::vector<uint8_t> enc_der;
        CHECK(hex_to_bytes(encrypted_pkcs8_ed25519_hex,enc_der));
        hhsm_object_t *enc_object=NULL;
        CHECK(hx509_hsm_import_private_key_der(env.session,enc_der.data(),enc_der.size(),
                wrong_password,sizeof(wrong_password)-1U,NULL,&enc_object)!=HHSM_OK);
        CHECK(enc_object==NULL);
        CHECK(hx509_hsm_import_private_key_der(env.session,enc_der.data(),enc_der.size(),
                password,sizeof(password)-1U,NULL,&enc_object)==HHSM_OK);
        CHECK(close_object(enc_object));
    }
    CHECK(hx509_hsm_import_private_key_pkcs12(env.session,pfx.data(),pfx.size(),
            password,sizeof(password)-1U,NULL,&private_object)==HHSM_OK);
    hhsm_object_attributes_t attrs;
    CHECK(hhsm_object_get_attributes(private_object,&attrs)==HHSM_OK);
    hx509_signature_algorithm_t algorithm=HX509_SIGNATURE_ALGORITHM_UNKNOWN;
    const uint8_t *alg_der=NULL;
    size_t alg_der_length=0U;
    static const uint8_t ed_alg[]={0x30,0x05,0x06,0x03,0x2B,0x65,0x70};
    static const uint8_t ed448_alg[]={0x30,0x05,0x06,0x03,0x2B,0x65,0x71};
    static const uint8_t rsa_alg[]={0x30,0x0D,0x06,0x09,0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x01,0x0B,0x05,0x00};
    static const uint8_t ec_alg[]={0x30,0x0A,0x06,0x08,0x2A,0x86,0x48,0xCE,0x3D,0x04,0x03,0x02};
    if(attrs.algorithm==HHSM_MECH_EDDSA)
    {
        if(attrs.material_length==HED25519_EDSIGN_SECRET_KEY_SIZE)
        {
            algorithm=HX509_SIGNATURE_ALGORITHM_ED25519;
            alg_der=ed_alg;
            alg_der_length=sizeof(ed_alg);
        }
        else if(attrs.material_length==HED448_SECRET_KEY_SIZE)
        {
            algorithm=HX509_SIGNATURE_ALGORITHM_ED448;
            alg_der=ed448_alg;
            alg_der_length=sizeof(ed448_alg);
        }
    }
    else if(attrs.algorithm==HHSM_MECH_RSA_PKCS1_V15)
    {
        algorithm=HX509_SIGNATURE_ALGORITHM_RSA_SHA256;
        alg_der=rsa_alg;
        alg_der_length=sizeof(rsa_alg);
    }
    else if(attrs.algorithm==HHSM_MECH_ECDSA)
    {
        algorithm=HX509_SIGNATURE_ALGORITHM_ECDSA_SHA256;
        alg_der=ec_alg;
        alg_der_length=sizeof(ec_alg);
    }
    CHECK(algorithm!=HX509_SIGNATURE_ALGORITHM_UNKNOWN);
    std::vector<uint8_t> spki(HHSM_SOFT_MAX_OBJECT_BYTES,0U);
    size_t spki_length=spki.size();
    CHECK(hx509_hsm_export_public_key_spki(private_object,spki.data(),spki.size(),&spki_length)==HHSM_OK);
    spki.resize(spki_length);
    std::vector<char> pem(HHSM_SOFT_MAX_OBJECT_BYTES,0);
    size_t pem_length=0U;
    CHECK(hx509_hsm_export_public_key_pem(private_object,pem.data(),pem.size(),&pem_length)==HHSM_OK);
    hhsm_object_t *public_object=NULL;
    CHECK(hx509_hsm_import_public_key_spki(env.session,(const uint8_t *)pem.data(),pem_length,NULL,&public_object)==HHSM_OK);
    hx509_hsm_key_binding_t binding;
    hx509_hsm_key_binding_init(&binding,env.session,private_object);
    hx509_private_key_t key;
    memset(&key,0,sizeof(key));
    hx509_private_key_bind_hsm(&key,&binding);
    const uint8_t msg[]="pkcs12 imported key signature";
    std::vector<uint8_t> sig(65536,0U);
    size_t sig_length=sig.size();
    CHECK(hx509_tbs_sign(algorithm,msg,sizeof(msg)-1U,&key,sig.data(),&sig_length));
    sig.resize(sig_length);
    CHECK(hx509_public_key_verify(spki.data(),spki.size(),alg_der,alg_der_length,
            sig.data(),sig.size(),msg,sizeof(msg)-1U));
    CHECK(close_object(public_object));
    CHECK(close_object(private_object));
    CHECK(env_destroy(&env));
    return true;
}

static bool test_wrap_and_policy(void)
{
    Env env;
    CHECK(env_init(&env));
    std::vector<uint8_t> n,d,tbs;
    CHECK(hex_to_bytes(fixed_rsa_n,n)&&hex_to_bytes(fixed_rsa_d,d)&&hex_to_bytes(fixed_rsa_tbs,tbs));
    hx509_private_key_t software_key;
    memset(&software_key,0,sizeof(software_key));
    software_key.rsa_n=n.data();
    software_key.rsa_n_length=n.size();
    software_key.rsa_d=d.data();
    software_key.rsa_d_length=d.size();

    hhsm_object_template_t non_exportable;
    hhsm_object_template_init(&non_exportable);
    snprintf(non_exportable.label,sizeof(non_exportable.label),"NonExportable");
    hhsm_object_t *locked=NULL;
    CHECK(hx509_hsm_import_private_key_struct(env.session,&software_key,
            HX509_SIGNATURE_ALGORITHM_RSA_SHA256,&non_exportable,&locked)==HHSM_OK);
    hx509_hsm_key_binding_t locked_binding;
    hx509_hsm_key_binding_init(&locked_binding,env.session,locked);
    hhsm_object_attributes_t attrs;
    CHECK(hhsm_object_get_attributes(locked,&attrs)==HHSM_OK);
    CHECK((attrs.flags&HHSM_OBJECT_FLAG_SENSITIVE)!=0U);
    CHECK((attrs.flags&HHSM_OBJECT_FLAG_NEVER_EXTRACTABLE)!=0U);
    CHECK((attrs.flags&HHSM_OBJECT_FLAG_EXTRACTABLE)==0U);
    std::vector<uint8_t> plain_reject(256,0xAA);
    size_t plain_length=plain_reject.size();
    CHECK(hx509_hsm_export_private_key_plaintext(&locked_binding,plain_reject.data(),
            plain_reject.size(),&plain_length)==HHSM_ERR_POLICY);
    CHECK(plain_length==0U&&all_zero(plain_reject.data(),plain_reject.size()));
    uint8_t exported[1024];
    size_t exported_length=sizeof(exported);
    CHECK(hhsm_object_export(locked,exported,sizeof(exported),&exported_length)!=HHSM_OK);

    /* 可包装密钥：导入时显式允许EXTRACTABLE */
    hhsm_object_template_t exportable;
    hhsm_object_template_init(&exportable);
    exportable.flags=HHSM_OBJECT_FLAG_EXTRACTABLE;
    snprintf(exportable.label,sizeof(exportable.label),"Exportable");
    hhsm_object_t *private_object=NULL;
    CHECK(hx509_hsm_import_private_key_struct(env.session,&software_key,
            HX509_SIGNATURE_ALGORITHM_RSA_SHA256,&exportable,&private_object)==HHSM_OK);
    hx509_hsm_key_binding_t binding;
    hx509_hsm_key_binding_init(&binding,env.session,private_object);
    /* AES Key Wrap包装密钥对象 */
    const hhsm_mechanism_t wrap_allowed[]={HHSM_MECH_AES_KEY_WRAP};
    std::vector<uint8_t> wrap_material(32U);
    for(size_t i=0U;i<wrap_material.size();i++) wrap_material[i]=(uint8_t)(i+0x20U);
    hhsm_object_template_t wrap_tmpl;
    hhsm_object_template_init(&wrap_tmpl);
    wrap_tmpl.object_class=HHSM_OBJECT_CLASS_SECRET_KEY;
    wrap_tmpl.algorithm=HHSM_MECH_AES_KEY_WRAP;
    wrap_tmpl.usage=HHSM_OBJECT_USAGE_WRAP|HHSM_OBJECT_USAGE_UNWRAP;
    wrap_tmpl.allowed_mechanisms[0]=HHSM_MECH_AES_KEY_WRAP;
    wrap_tmpl.allowed_mechanism_count=1U;
    wrap_tmpl.material=wrap_material.data();
    wrap_tmpl.material_length=wrap_material.size();
    snprintf(wrap_tmpl.label,sizeof(wrap_tmpl.label),"AesWrapKey");
    hhsm_object_t *wrap_key=NULL;
    CHECK(hhsm_object_import(env.session,&wrap_tmpl,&wrap_key)==HHSM_OK);
    (void)wrap_allowed;
    std::vector<uint8_t> wrapped(8192,0U);
    size_t wrapped_length=0U;
    CHECK(hx509_hsm_export_private_key_wrapped(&binding,wrap_key,NULL,
            wrapped.data(),wrapped.size(),&wrapped_length)==HHSM_OK);
    CHECK(wrapped_length>0U);
    /* 不可导出私钥包装必须失败 */
    wrapped.assign(8192,0xAA);
    size_t reject_length=wrapped.size();
    CHECK(hx509_hsm_export_private_key_wrapped(&locked_binding,wrap_key,NULL,
            wrapped.data(),wrapped.size(),&reject_length)!=HHSM_OK);
    CHECK(reject_length==0U&&all_zero(wrapped.data(),wrapped.size()));

    /* 解包并恢复签名能力 */
    hhsm_mechanism_params_t wrap_params;
    hhsm_mechanism_params_init(&wrap_params);
    wrap_params.mechanism=HHSM_MECH_AES_KEY_WRAP;
    hhsm_object_template_t unwrap_template;
    hhsm_object_template_init(&unwrap_template);
    unwrap_template.object_class=HHSM_OBJECT_CLASS_PRIVATE_KEY;
    unwrap_template.usage=HHSM_OBJECT_USAGE_SIGN;
    unwrap_template.allowed_mechanisms[0]=HHSM_MECH_RSA_PKCS1_V15;
    unwrap_template.allowed_mechanism_count=1U;
    snprintf(unwrap_template.label,sizeof(unwrap_template.label),"UnwrappedRsa");
    hhsm_object_t *unwrapped=NULL;
    /* 使用保留格式包装（无参数）解包 */
    wrapped.assign(8192,0U);
    wrapped_length=0U;
    CHECK(hx509_hsm_export_private_key_wrapped(&binding,wrap_key,NULL,
            wrapped.data(),wrapped.size(),&wrapped_length)==HHSM_OK);
    CHECK(hx509_hsm_unwrap_private_key(wrap_key,NULL,&unwrap_template,
            wrapped.data(),wrapped_length,&unwrapped)==HHSM_OK);
    hx509_hsm_key_binding_t unwrapped_binding;
    hx509_hsm_key_binding_init(&unwrapped_binding,env.session,unwrapped);
    hx509_private_key_t unwrapped_x509;
    memset(&unwrapped_x509,0,sizeof(unwrapped_x509));
    hx509_private_key_bind_hsm(&unwrapped_x509,&unwrapped_binding);
    std::vector<uint8_t> sig(512,0U);
    size_t sig_length=sig.size();
    CHECK(hx509_tbs_sign(HX509_SIGNATURE_ALGORITHM_RSA_SHA256,tbs.data(),tbs.size(),
            &unwrapped_x509,sig.data(),&sig_length));
    CHECK(close_object(unwrapped));
    CHECK(close_object(wrap_key));
    CHECK(close_object(private_object));
    CHECK(close_object(locked));
    CHECK(env_destroy(&env));
    return true;
}

/* ------------------------------------------------------------------------- */
/* 原始材料导入、证书/CSR与mock provider验证                                   */
/* ------------------------------------------------------------------------- */

static bool test_raw_import_and_cert_csr(void)
{
    Env env;
    CHECK(env_init(&env));
    /* 原始ML-DSA私钥材料导入 */
    const hhsm_mechanism_t mldsa_allowed[]={HHSM_MECH_ML_DSA};
    hhsm_mechanism_params_t gen_params;
    hhsm_mechanism_params_init(&gen_params);
    gen_params.mechanism=HHSM_MECH_ML_DSA;
    gen_params.variant=HHSM_MLDSA_44;
    hhsm_mechanism_params_t import_params=gen_params;
    hhsm_object_template_t tmpl;
    hhsm_object_template_init(&tmpl);
    tmpl.object_class=HHSM_OBJECT_CLASS_PRIVATE_KEY;
    tmpl.algorithm=HHSM_MECH_ML_DSA;
    tmpl.usage=HHSM_OBJECT_USAGE_SIGN;
    tmpl.allowed_mechanisms[0]=HHSM_MECH_ML_DSA;
    tmpl.allowed_mechanism_count=1U;
    snprintf(tmpl.label,sizeof(tmpl.label),"RawMlDsaPriv");
    tmpl.parameters=&import_params;
    uint8_t seed[HMLDSA_SEED_BYTES];
    for(size_t i=0U;i<sizeof(seed);i++) seed[i]=(uint8_t)(i+1U);
    std::vector<uint8_t> raw_pub(HMLDSA44_PUBLIC_KEY_BYTES),raw_secret(HMLDSA44_SECRET_KEY_BYTES);
    CHECK(hmldsa44_keypair_derand(raw_pub.data(),raw_secret.data(),seed));
    hhsm_object_t *raw_priv=NULL;
    CHECK(hx509_hsm_import_private_key_material(env.session,HHSM_MECH_ML_DSA,&import_params,
            raw_secret.data(),raw_secret.size(),&tmpl,&raw_priv)==HHSM_OK);
    hx509_hsm_key_binding_t raw_binding;
    hx509_hsm_key_binding_init(&raw_binding,env.session,raw_priv);
    hx509_private_key_t raw_key;
    memset(&raw_key,0,sizeof(raw_key));
    hx509_private_key_bind_hsm(&raw_key,&raw_binding);
    const uint8_t msg[]="raw ML-DSA import";
    std::vector<uint8_t> sig(8192,0U);
    size_t sig_length=sig.size();
    CHECK(hx509_tbs_sign(HX509_SIGNATURE_ALGORITHM_ML_DSA_44,msg,sizeof(msg)-1U,
            &raw_key,sig.data(),&sig_length));
    std::vector<uint8_t> spki(HHSM_SOFT_MAX_OBJECT_BYTES,0U);
    size_t spki_length=spki.size();
    CHECK(hx509_hsm_export_public_key_spki(raw_priv,spki.data(),spki.size(),&spki_length)==HHSM_OK);
    spki.resize(spki_length);
    static const uint8_t alg[]={0x30,0x0B,0x06,0x09,0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x03,0x11};
    CHECK(hx509_public_key_verify(spki.data(),spki.size(),alg,sizeof(alg),
            sig.data(),sig_length,msg,sizeof(msg)-1U));

    /* CSR TBS签名与验签：CertificationRequestInfo -> HSM签名 -> CSR完整编码验证 */
    {
        std::vector<uint8_t> version={0x02,0x01,0x00};
        std::vector<uint8_t> subject=der_tlv(0x30,std::vector<uint8_t>());
        std::vector<uint8_t> attributes=der_tlv(0xA0,std::vector<uint8_t>());
        std::vector<uint8_t> info_content=version;
        info_content.insert(info_content.end(),subject.begin(),subject.end());
        info_content.insert(info_content.end(),spki.begin(),spki.end());
        info_content.insert(info_content.end(),attributes.begin(),attributes.end());
        std::vector<uint8_t> info=der_tlv(0x30,info_content);
        std::vector<uint8_t> csr_sig(8192U,0U);
        size_t csr_sig_length=csr_sig.size();
        CHECK(hx509_tbs_sign(HX509_SIGNATURE_ALGORITHM_ML_DSA_44,info.data(),info.size(),
                &raw_key,csr_sig.data(),&csr_sig_length));
        csr_sig.resize(csr_sig_length);
        std::vector<uint8_t> bit_content(1U,0U);
        bit_content.insert(bit_content.end(),csr_sig.begin(),csr_sig.end());
        std::vector<uint8_t> bit_string=der_tlv(0x03,bit_content);
        std::vector<uint8_t> csr_content=info;
        csr_content.insert(csr_content.end(),alg,alg+sizeof(alg));
        csr_content.insert(csr_content.end(),bit_string.begin(),bit_string.end());
        std::vector<uint8_t> csr=der_tlv(0x30,csr_content);
        CHECK(hx509_public_key_verify(spki.data(),spki.size(),alg,sizeof(alg),
                csr_sig.data(),csr_sig.size(),info.data(),info.size()));
        CHECK(hx509_certificate_request_verify(csr.data(),csr.size(),spki.data(),spki.size()));
        std::vector<uint8_t> tampered_csr=csr;
        tampered_csr[tampered_csr.size()-1U]^=0x01U;
        CHECK(!hx509_certificate_request_verify(tampered_csr.data(),tampered_csr.size(),
                spki.data(),spki.size()));
    }
    (void)mldsa_allowed;
    CHECK(close_object(raw_priv));

    /* 证书PEM编码与导入 */
    const char *cert_pem=
        "-----BEGIN CERTIFICATE-----\n"
        "MIIBXDCCAQKgAwIBAgIUQ2VydGlmaWNhdGVTYW1wbGUwCgYIKoZIzj0EAwIw\n"
        "-----END CERTIFICATE-----\n";
    /* 无效证书必须拒绝 */
    hhsm_object_t *bad_cert=NULL;
    CHECK(hx509_hsm_import_certificate(env.session,(const uint8_t *)cert_pem,strlen(cert_pem),NULL,&bad_cert)!=HHSM_OK);
    CHECK(bad_cert==NULL);
    /* 使用真实自签名证书DER（来自现有hx509固定向量的一小段证书） */
    static const char cert_hex[]="3082017b30820121a00302010202140cd29e7cbc7eaa4b8a32b608685aea919da7ef53300a06082a8648ce3d04030230133111300f06035504030c084843657274204543301e170d3236313230333133323832395a170d3236313230343133323832395a30133111300f06035504030c0848436572742045433059301306072a8648ce3d020106082a8648ce3d03010703420004c76b593fd8bd4fbd2c549e5d396e3dfafc80b10c54af86790ca3edf4c811af01a246bb263f6280c89573b68ad66aa63ba5ed03389d1b7273b4ed2f3287b9269ca3533051301d0603551d0e0416041447202d8a1063361df19b21fc8c603e5a96a0c0da301f0603551d2304183016801447202d8a1063361df19b21fc8c603e5a96a0c0da300f0603551d130101ff040530030101ff300a06082a8648ce3d0403020348003045022100b6b34b2e9da36d3592970fdc447fd5c05f67f5fe5d95b16937ea6b6872a8447a02200d0bb7b4eadb1ca863e6437f816646f1a0b0f677ba5853b894c06e9768aeb60d";
    std::vector<uint8_t> cert_der;
    CHECK(hex_to_bytes(cert_hex,cert_der));
    hhsm_object_t *cert_object=NULL;
    CHECK(hx509_hsm_import_certificate(env.session,cert_der.data(),cert_der.size(),"TestCert",&cert_object)==HHSM_OK);
    std::vector<char> cert_pem_out(4096,0);
    size_t cert_pem_length=0U;
    CHECK(hx509_hsm_export_certificate_pem(cert_der.data(),cert_der.size(),
            cert_pem_out.data(),cert_pem_out.size(),&cert_pem_length)==HHSM_OK);
    CHECK(strstr(cert_pem_out.data(),"-----BEGIN CERTIFICATE-----")!=NULL);
    CHECK(close_object(cert_object));

    /* CSR签名验证辅助：用固定ECDSA/TBS无法直接构造完整CSR，此处验证负样本拒绝 */
    CHECK(!hx509_certificate_request_verify(cert_der.data(),cert_der.size(),
            cert_der.data(),cert_der.size()));
    CHECK(env_destroy(&env));

    /* mock provider下绑定签名/验签 */
    Env mock;
    CHECK(env_init(&mock,true));
    const hhsm_mechanism_t rsa_allowed[]={HHSM_MECH_RSA_PKCS1_V15};
    hhsm_mechanism_params_t rsa_gp;
    hhsm_mechanism_params_init(&rsa_gp);
    rsa_gp.mechanism=HHSM_MECH_RSA_PKCS1_V15;
    rsa_gp.key_bits=1024U;
    hhsm_object_t *mock_priv=NULL,*mock_pub=NULL;
    CHECK(generate_private(&mock,HHSM_MECH_RSA_PKCS1_V15,HHSM_OBJECT_USAGE_SIGN,
            rsa_allowed,1U,"MockRsaPriv",&rsa_gp,&mock_priv));
    CHECK(export_public_import(&mock,mock_priv,HHSM_MECH_RSA_PKCS1_V15,HHSM_OBJECT_USAGE_VERIFY,
            rsa_allowed,1U,"MockRsaPub",&rsa_gp,&mock_pub));
    std::vector<uint8_t> mock_sig;
    CHECK(hsm_sign_verify_with_spki(&mock,mock_priv,mock_pub,HX509_SIGNATURE_ALGORITHM_RSA_SHA256,
            rsa_allowed,1U,rsa_sha256_alg,sizeof(rsa_sha256_alg),msg,sizeof(msg)-1U,mock_sig));
    CHECK(close_object(mock_pub));
    CHECK(close_object(mock_priv));
    CHECK(env_destroy(&mock));
    return true;
}

static bool test_pss_pkcs8_import(void)
{
    Env env;
    CHECK(env_init(&env));
    std::vector<uint8_t> pkcs8,spki;
    CHECK(hex_to_bytes(x509_vec_pss_restricted_pkcs8,pkcs8));
    CHECK(hex_to_bytes(x509_vec_pss_restricted_spki,spki));
    hhsm_object_t *private_object=NULL;
    hhsm_object_template_t tmpl;
    hhsm_object_template_init(&tmpl);
    tmpl.algorithm=HHSM_MECH_RSA_PKCS1_V15;
    CHECK(hx509_hsm_import_private_key_der(env.session,pkcs8.data(),pkcs8.size(),
            NULL,0U,&tmpl,&private_object)==HHSM_ERR_INVALID_ARGUMENT);
    CHECK(private_object==NULL);
    hhsm_object_template_init(&tmpl);
    tmpl.allowed_mechanisms[0]=HHSM_MECH_RSA_PKCS1_V15;
    tmpl.allowed_mechanism_count=1U;
    CHECK(hx509_hsm_import_private_key_der(env.session,pkcs8.data(),pkcs8.size(),
            NULL,0U,&tmpl,&private_object)==HHSM_ERR_INVALID_ARGUMENT);
    CHECK(private_object==NULL);
    /* 缺省模板必须推导为PSS机制，不得降级为PKCS#1 v1.5 */
    CHECK(hx509_hsm_import_private_key_der(env.session,pkcs8.data(),pkcs8.size(),
            NULL,0U,NULL,&private_object)==HHSM_OK);
    hhsm_object_attributes_t attrs;
    CHECK(hhsm_object_get_attributes(private_object,&attrs)==HHSM_OK);
    CHECK(attrs.algorithm==HHSM_MECH_RSA_PSS);
    CHECK(attrs.allowed_mechanism_count==1U&&attrs.allowed_mechanisms[0]==HHSM_MECH_RSA_PSS);
    CHECK(close_object(private_object));
    private_object=NULL;
    hhsm_object_template_init(&tmpl);
    tmpl.algorithm=HHSM_MECH_RSA_PSS;
    CHECK(hx509_hsm_import_private_key_der(env.session,pkcs8.data(),pkcs8.size(),
            NULL,0U,&tmpl,&private_object)==HHSM_OK);
    CHECK(hhsm_object_get_attributes(private_object,&attrs)==HHSM_OK);
    CHECK(attrs.algorithm==HHSM_MECH_RSA_PSS);
    CHECK(attrs.allowed_mechanism_count==1U&&attrs.allowed_mechanisms[0]==HHSM_MECH_RSA_PSS);

    hx509_hsm_key_binding_t binding;
    hx509_hsm_key_binding_init(&binding,env.session,private_object);
    hx509_private_key_t key;
    memset(&key,0,sizeof(key));
    hx509_private_key_bind_hsm(&key,&binding);
    static const uint8_t message[]="hsm pss pkcs8 message";
    size_t message_length=sizeof(message)-1U;
    std::vector<uint8_t> signature(512,0xAAU);
    size_t signature_length=signature.size();
    CHECK(hx509_hsm_tbs_sign(HX509_SIGNATURE_ALGORITHM_RSA_SHA256,message,message_length,
            &key,signature.data(),&signature_length)==HHSM_ERR_POLICY);
    CHECK(signature_length==0U&&all_zero(signature.data(),signature.size()));

    key.pss_hash=HPSS_HASH_SHA256;
    key.pss_mgf1_hash=HPSS_HASH_SHA256;
    key.pss_salt_length=32U;
    signature.assign(512,0xAAU);
    signature_length=signature.size();
    CHECK(hx509_hsm_tbs_sign(HX509_SIGNATURE_ALGORITHM_RSA_PSS,message,message_length,
            &key,signature.data(),&signature_length)==HHSM_OK);
    signature.resize(signature_length);
    static const uint8_t pss_alg[]=
    {
        0x30,0x41,0x06,0x09,0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x01,0x0A,0x30,0x34,
        0xA0,0x0F,0x30,0x0D,0x06,0x09,0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x02,0x01,0x05,0x00,
        0xA1,0x1C,0x30,0x1A,0x06,0x09,0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x01,0x08,0x30,0x0D,
        0x06,0x09,0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x02,0x01,0x05,0x00,
        0xA2,0x03,0x02,0x01,0x20
    };
    CHECK(hx509_public_key_verify(spki.data(),spki.size(),pss_alg,sizeof(pss_alg),
            signature.data(),signature.size(),message,message_length));

    std::vector<uint8_t> exported(1024,0U);
    size_t exported_length=0U;
    CHECK(hx509_hsm_export_public_key_spki(private_object,exported.data(),exported.size(),
            &exported_length)==HHSM_OK);
    exported.resize(exported_length);
    CHECK(hx509_public_key_verify(exported.data(),exported.size(),pss_alg,sizeof(pss_alg),
            signature.data(),signature.size(),message,message_length));

    hhsm_object_t *public_object=NULL;
    hhsm_object_template_t pub_tmpl;
    hhsm_object_template_init(&pub_tmpl);
    pub_tmpl.algorithm=HHSM_MECH_RSA_PKCS1_V15;
    CHECK(hx509_hsm_import_public_key_spki(env.session,spki.data(),spki.size(),
            &pub_tmpl,&public_object)==HHSM_ERR_INVALID_ARGUMENT);
    CHECK(public_object==NULL);
    hhsm_object_template_init(&pub_tmpl);
    CHECK(hx509_hsm_import_public_key_spki(env.session,spki.data(),spki.size(),
            &pub_tmpl,&public_object)==HHSM_OK);
    CHECK(hhsm_object_get_attributes(public_object,&attrs)==HHSM_OK);
    CHECK(attrs.algorithm==HHSM_MECH_RSA_PSS);
    CHECK(attrs.allowed_mechanism_count==1U&&attrs.allowed_mechanisms[0]==HHSM_MECH_RSA_PSS);
    hx509_hsm_key_binding_t pub_binding;
    hx509_hsm_key_binding_init(&pub_binding,env.session,public_object);
    bool valid=false;
    CHECK(hx509_hsm_key_verify(&pub_binding,HX509_SIGNATURE_ALGORITHM_RSA_PSS,
            signature.data(),signature.size(),message,message_length,&valid)==HHSM_OK&&valid);
    valid=true;
    CHECK(hx509_hsm_key_verify(&pub_binding,HX509_SIGNATURE_ALGORITHM_RSA_SHA256,
            signature.data(),signature.size(),message,message_length,&valid)==HHSM_ERR_POLICY&&!valid);

    CHECK(close_object(public_object));
    CHECK(close_object(private_object));
    CHECK(env_destroy(&env));
    return true;
}

int main(void)
{
    bool ok=true;
    ok=test_fixed_rsa_vector()&&ok;
    ok=test_rsa_crypto_and_agreement()&&ok;
    ok=test_sign_algorithms()&&ok;
    ok=test_stateful_signatures()&&ok;
    ok=test_pem_import_and_spki()&&ok;
    ok=test_pkcs12_import()&&ok;
    ok=test_wrap_and_policy()&&ok;
    ok=test_raw_import_and_cert_csr()&&ok;
    ok=test_pss_pkcs8_import()&&ok;
    printf("hhsm_hx509_test: %s\r\n",ok?"ok":"failed");
    return ok?0:1;
}
