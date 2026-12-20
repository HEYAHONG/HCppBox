/*
 * hbox 单元测试
 * HSM密钥协商/KEM/HPKE/派生/密钥包装机制与策略测试。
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
            fprintf(stderr,"hhsm_agree_test: %s:%d: %s\r\n",__FILE__,__LINE__,#cond); \
            return false; \
        } \
    } while(0)

static bool hex_to_bytes(const char *hex,uint8_t *out,size_t out_capacity,size_t *out_length)
{
    size_t len=strlen(hex);
    if((len%2U)!=0U||(len/2U)>out_capacity) return false;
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
    }
    else
    {
        hhsm_soft_config_t cfg;
        hhsm_soft_config_init(&cfg);
        if(hhsm_soft_provider_create(env->context,&cfg,&env->provider)!=HHSM_OK) return false;
    }
    if(!mock)
    {
        const uint8_t so_pin[]={'S','O','P','I','N','1'};
        const uint8_t user_pin[]={'U','S','E','R','1'};
        if(hhsm_token_init(env->provider,0U,so_pin,sizeof(so_pin),"AgreeTok")!=HHSM_OK) return false;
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

static bool generate_key(Env *env,hhsm_object_class_t object_class,hhsm_mechanism_t algorithm,
        uint32_t usage,const hhsm_mechanism_t *allowed,uint32_t allowed_count,const char *label,
        const hhsm_mechanism_params_t *params,hhsm_object_t **out)
{
    hhsm_object_template_t tmpl;
    hhsm_object_template_init(&tmpl);
    tmpl.object_class=object_class;
    tmpl.algorithm=algorithm;
    tmpl.usage=usage;
    for(uint32_t i=0;i<allowed_count&&i<HHSM_OBJECT_MAX_MECHANISMS;i++)
    {
        tmpl.allowed_mechanisms[i]=allowed[i];
    }
    tmpl.allowed_mechanism_count=allowed_count;
    snprintf(tmpl.label,sizeof(tmpl.label),"%s",label);
    tmpl.parameters=params;
    return hhsm_object_generate(env->session,&tmpl,out)==HHSM_OK;
}

static bool import_key(Env *env,hhsm_object_class_t object_class,hhsm_mechanism_t algorithm,
        uint32_t usage,uint32_t flags,const hhsm_mechanism_t *allowed,uint32_t allowed_count,
        const char *label,const uint8_t *material,size_t material_length,hhsm_object_t **out)
{
    hhsm_object_template_t tmpl;
    hhsm_object_template_init(&tmpl);
    tmpl.object_class=object_class;
    tmpl.algorithm=algorithm;
    tmpl.usage=usage;
    tmpl.flags=flags;
    for(uint32_t i=0;i<allowed_count&&i<HHSM_OBJECT_MAX_MECHANISMS;i++)
    {
        tmpl.allowed_mechanisms[i]=allowed[i];
    }
    tmpl.allowed_mechanism_count=allowed_count;
    snprintf(tmpl.label,sizeof(tmpl.label),"%s",label);
    tmpl.material=material;
    tmpl.material_length=material_length;
    return hhsm_object_import(env->session,&tmpl,out)==HHSM_OK;
}

static bool export_public_import(Env *env,hhsm_object_t *private_object,hhsm_object_class_t object_class,
        hhsm_mechanism_t algorithm,uint32_t usage,const hhsm_mechanism_t *allowed,uint32_t allowed_count,
        const char *label,hhsm_object_t **out_public)
{
    uint8_t public_data[8192];
    size_t public_length=0U;
    if(hhsm_object_export_public_key(private_object,public_data,sizeof(public_data),&public_length)!=HHSM_OK)
    {
        return false;
    }
    return import_key(env,object_class,algorithm,usage,0U,allowed,allowed_count,label,
            public_data,public_length,out_public);
}

static hhsm_error_t agree_secret(hhsm_object_t *key,hhsm_mechanism_t mechanism,hhsm_curve_t curve,
        const uint8_t *ukm,size_t ukm_length,const uint8_t *peer,size_t peer_length,
        uint8_t *secret,size_t capacity,size_t *secret_length)
{
    hhsm_mechanism_params_t params;
    hhsm_mechanism_params_init(&params);
    params.mechanism=mechanism;
    params.kind=HHSM_OPERATION_KIND_DERIVE;
    params.curve=curve;
    params.ukm=ukm;
    params.ukm_length=ukm_length;
    hhsm_object_operation_request_t req;
    hhsm_object_operation_request_init(&req);
    req.kind=HHSM_OPERATION_KIND_DERIVE;
    req.mechanism=mechanism;
    req.parameters=&params;
    req.input=peer;
    req.input_length=peer_length;
    req.output=secret;
    req.output_capacity=capacity;
    req.output_length=secret_length;
    return hhsm_object_use(key,&req);
}

static hhsm_error_t kdf_derive(hhsm_object_t *key,const hhsm_mechanism_params_t *base_params,
        const uint8_t *input,size_t input_length,uint8_t *output,size_t capacity,size_t *output_length)
{
    hhsm_mechanism_params_t params=*base_params;
    params.kind=HHSM_OPERATION_KIND_DERIVE;
    hhsm_object_operation_request_t req;
    hhsm_object_operation_request_init(&req);
    req.kind=HHSM_OPERATION_KIND_DERIVE;
    req.mechanism=params.mechanism;
    req.parameters=&params;
    req.input=input;
    req.input_length=input_length;
    req.output=output;
    req.output_capacity=capacity;
    req.output_length=output_length;
    return hhsm_object_use(key,&req);
}

static bool close_object(hhsm_object_t *object)
{
    if(object==NULL) return true;
    hhsm_error_t destroy_err=hhsm_object_destroy(object);
    if((destroy_err!=HHSM_OK)&&(destroy_err!=HHSM_ERR_INVALID_HANDLE)) return false;
    return hhsm_object_close(object)==HHSM_OK;
}

static bool test_capabilities(Env *env)
{
    bool supported=false;
    const hhsm_mechanism_t mechanisms[]={
        HHSM_MECH_ECDH,HHSM_MECH_DH,HHSM_MECH_X25519,HHSM_MECH_X448,
        HHSM_MECH_SM2_ECDH,HHSM_MECH_GOST_VKO,HHSM_MECH_KEM,HHSM_MECH_HPKE
    };
    for(size_t i=0;i<sizeof(mechanisms)/sizeof(mechanisms[0]);i++)
    {
        CHECK(hhsm_provider_has_mechanism(env->provider,mechanisms[i],&supported)==HHSM_OK && supported);
        hhsm_mechanism_info_t info;
        CHECK(hhsm_provider_get_mechanism_info(env->provider,mechanisms[i],&info)==HHSM_OK);
        CHECK((info.flags&HHSM_MECH_FLAG_ASYMMETRIC)!=0U);
    }
    CHECK(hhsm_provider_has_mechanism(env->provider,HHSM_MECH_ML_KEM,&supported)==HHSM_OK && supported);
    CHECK(hhsm_provider_has_mechanism(env->provider,HHSM_MECH_FRODO_KEM,&supported)==HHSM_OK && supported);
    CHECK(hhsm_provider_has_mechanism(env->provider,HHSM_MECH_SNTRUP_KEM,&supported)==HHSM_OK && supported);
    CHECK(hhsm_provider_has_mechanism(env->provider,HHSM_MECH_HYBRID_KEM,&supported)==HHSM_OK && supported);
    hhsm_provider_info_t pinfo;
    CHECK(hhsm_provider_get_info(env->provider,&pinfo)==HHSM_OK);
    CHECK((pinfo.capabilities&HHSM_CAP_KEY_AGREEMENT)!=0U);
    CHECK((pinfo.capabilities&HHSM_CAP_KEM)!=0U);
    CHECK((pinfo.capabilities&HHSM_CAP_HPKE)!=0U);
    CHECK((pinfo.capabilities&HHSM_CAP_POST_QUANTUM)!=0U);
    CHECK((pinfo.capabilities&HHSM_CAP_STATEFUL_SIGNATURE)!=0U);
    return true;
}

static bool test_ecdh(Env *env)
{
    const hhsm_mechanism_t allowed[1]={HHSM_MECH_ECDH};
    const hhsm_curve_t curves[]={HHSM_CURVE_P256,HHSM_CURVE_SECP384R1,HHSM_CURVE_P521,
        HHSM_CURVE_SECP256K1,HHSM_CURVE_SECT163R1};
    for(size_t ci=0;ci<sizeof(curves)/sizeof(curves[0]);ci++)
    {
        hhsm_mechanism_params_t gp;
        hhsm_mechanism_params_init(&gp);
        gp.mechanism=HHSM_MECH_ECDH;
        gp.curve=curves[ci];
        hhsm_object_t *a=NULL,*b=NULL,*apub=NULL,*bpub=NULL;
        CHECK(generate_key(env,HHSM_OBJECT_CLASS_PRIVATE_KEY,HHSM_MECH_ECDH,HHSM_OBJECT_USAGE_DERIVE,
                allowed,1U,"EcdhA",&gp,&a));
        CHECK(generate_key(env,HHSM_OBJECT_CLASS_PRIVATE_KEY,HHSM_MECH_ECDH,HHSM_OBJECT_USAGE_DERIVE,
                allowed,1U,"EcdhB",&gp,&b));
        CHECK(export_public_import(env,a,HHSM_OBJECT_CLASS_PUBLIC_KEY,HHSM_MECH_ECDH,
                HHSM_OBJECT_USAGE_ENCRYPT,allowed,1U,"EcdhAPub",&apub));
        CHECK(export_public_import(env,b,HHSM_OBJECT_CLASS_PUBLIC_KEY,HHSM_MECH_ECDH,
                HHSM_OBJECT_USAGE_ENCRYPT,allowed,1U,"EcdhBPub",&bpub));
        uint8_t apub_bytes[256],bpub_bytes[256];
        size_t apub_len=0U,bpub_len=0U;
        CHECK(hhsm_object_export_public_key(a,apub_bytes,sizeof(apub_bytes),&apub_len)==HHSM_OK);
        CHECK(hhsm_object_export_public_key(b,bpub_bytes,sizeof(bpub_bytes),&bpub_len)==HHSM_OK);
        uint8_t sa[256],sb[256];
        size_t sal=0U,sbl=0U;
        CHECK(agree_secret(a,HHSM_MECH_ECDH,curves[ci],NULL,0U,bpub_bytes,bpub_len,sa,sizeof(sa),&sal)==HHSM_OK);
        CHECK(agree_secret(b,HHSM_MECH_ECDH,curves[ci],NULL,0U,apub_bytes,apub_len,sb,sizeof(sb),&sbl)==HHSM_OK);
        CHECK(sal>0U && sal==sbl && memcmp(sa,sb,sal)==0);
        /* 公钥对象导出的blob也可作为对端公钥输入 */
        uint8_t via_pub[256];
        size_t via_pub_len=0U;
        CHECK(hhsm_object_export_public_key(bpub,via_pub,sizeof(via_pub),&via_pub_len)==HHSM_OK);
        uint8_t sc[256];
        size_t scl=0U;
        CHECK(agree_secret(a,HHSM_MECH_ECDH,curves[ci],NULL,0U,via_pub,via_pub_len,sc,sizeof(sc),&scl)==HHSM_OK);
        CHECK(scl==sal && memcmp(sa,sc,sal)==0);
        /* 错误曲线参数拒绝 */
        hhsm_error_t wrong_curve=agree_secret(a,HHSM_MECH_ECDH,
                (curves[ci]==HHSM_CURVE_P256)?HHSM_CURVE_SECP384R1:HHSM_CURVE_P256,
                NULL,0U,bpub_bytes,bpub_len,sc,sizeof(sc),&scl);
        CHECK(wrong_curve==HHSM_ERR_INVALID_ARGUMENT);
        /* 非法公钥点拒绝并清零 */
        uint8_t bad_point[256];
        memset(bad_point,0xAA,sizeof(bad_point));
        bad_point[0]=0x02U;
        memset(sc,0xAA,sizeof(sc));
        CHECK(agree_secret(a,HHSM_MECH_ECDH,curves[ci],NULL,0U,bad_point,bpub_len,sc,sizeof(sc),&scl)==HHSM_ERR_AUTHENTICATION);
        CHECK(scl==0U && is_all_zero(sc,sizeof(sc)));
        CHECK(close_object(apub));
        CHECK(close_object(bpub));
        CHECK(close_object(a));
        CHECK(close_object(b));
    }
    /* 策略：用途不符/机制未允许/公钥句柄协商拒绝 */
    hhsm_mechanism_params_t gp;
    hhsm_mechanism_params_init(&gp);
    gp.mechanism=HHSM_MECH_ECDH;
    gp.curve=HHSM_CURVE_P256;
    hhsm_object_t *no_derive=NULL;
    CHECK(generate_key(env,HHSM_OBJECT_CLASS_PRIVATE_KEY,HHSM_MECH_ECDH,HHSM_OBJECT_USAGE_SIGN,
            allowed,1U,"EcdhNoDerive",&gp,&no_derive));
    uint8_t dummy[33];
    memset(dummy,0,sizeof(dummy));
    dummy[0]=0x02U;
    uint8_t out[64];
    size_t out_len=0U;
    CHECK(agree_secret(no_derive,HHSM_MECH_ECDH,HHSM_CURVE_P256,NULL,0U,dummy,sizeof(dummy),out,sizeof(out),&out_len)==HHSM_ERR_POLICY);
    CHECK(out_len==0U && is_all_zero(out,sizeof(out)));
    CHECK(close_object(no_derive));
    return true;
}

static bool test_x25519_x448(Env *env)
{
    const hhsm_mechanism_t x25519_allowed[1]={HHSM_MECH_X25519};
    /* RFC 7748 X25519向量 */
    uint8_t apriv[32],apub[32],bpriv[32],bpub[32],expect[32];
    size_t tmp=0U;
    CHECK(hex_to_bytes("77076d0a7318a57d3c16c17251b26645df4c2f87ebc0992ab177fba51db92c2a",apriv,sizeof(apriv),&tmp));
    CHECK(hex_to_bytes("8520f0098930a754748b7ddcb43ef75a0dbf3a0d26381af4eba4a98eaa9b4e6a",apub,sizeof(apub),&tmp));
    CHECK(hex_to_bytes("5dab087e624a8a4b79e17f8b83800ee66f3bb1292618b6fd1c2f8b27ff88e0eb",bpriv,sizeof(bpriv),&tmp));
    CHECK(hex_to_bytes("de9edb7d7b7dc1b4d35b61c2ece435373f8343c85b78674dadfc7e146f882b4f",bpub,sizeof(bpub),&tmp));
    CHECK(hex_to_bytes("4a5d9d5ba4ce2de1728e3bf480350f25e07e21c947d19e3376f09b3c1e161742",expect,sizeof(expect),&tmp));
    hhsm_object_t *a=NULL,*b=NULL;
    CHECK(import_key(env,HHSM_OBJECT_CLASS_PRIVATE_KEY,HHSM_MECH_X25519,HHSM_OBJECT_USAGE_DERIVE,0U,
            x25519_allowed,1U,"X25519A",apriv,sizeof(apriv),&a));
    CHECK(import_key(env,HHSM_OBJECT_CLASS_PRIVATE_KEY,HHSM_MECH_X25519,HHSM_OBJECT_USAGE_DERIVE,0U,
            x25519_allowed,1U,"X25519B",bpriv,sizeof(bpriv),&b));
    uint8_t pub_export[64];
    size_t pub_len=0U;
    CHECK(hhsm_object_export_public_key(a,pub_export,sizeof(pub_export),&pub_len)==HHSM_OK);
    CHECK(pub_len==32U && memcmp(pub_export,apub,32U)==0);
    uint8_t shared[64];
    size_t shared_len=0U;
    CHECK(agree_secret(a,HHSM_MECH_X25519,HHSM_CURVE_NONE,NULL,0U,bpub,sizeof(bpub),shared,sizeof(shared),&shared_len)==HHSM_OK);
    CHECK(shared_len==32U && memcmp(shared,expect,32U)==0);
    uint8_t shared2[64];
    size_t shared2_len=0U;
    CHECK(agree_secret(b,HHSM_MECH_X25519,HHSM_CURVE_NONE,NULL,0U,apub,sizeof(apub),shared2,sizeof(shared2),&shared2_len)==HHSM_OK);
    CHECK(shared2_len==32U && memcmp(shared2,expect,32U)==0);
    /* 低阶点/全零输出拒绝并清零 */
    uint8_t zero_point[32];
    memset(zero_point,0,sizeof(zero_point));
    memset(shared,0xAA,sizeof(shared));
    CHECK(agree_secret(a,HHSM_MECH_X25519,HHSM_CURVE_NONE,NULL,0U,zero_point,sizeof(zero_point),shared,sizeof(shared),&shared_len)==HHSM_ERR_AUTHENTICATION);
    CHECK(shared_len==0U && is_all_zero(shared,sizeof(shared)));
    /* 错误长度 */
    CHECK(agree_secret(a,HHSM_MECH_X25519,HHSM_CURVE_NONE,NULL,0U,bpub,31U,shared,sizeof(shared),&shared_len)==HHSM_ERR_INVALID_ARGUMENT);
    /* X448互操作 */
    const hhsm_mechanism_t x448_allowed[1]={HHSM_MECH_X448};
    hhsm_object_t *a448=NULL,*b448=NULL;
    CHECK(generate_key(env,HHSM_OBJECT_CLASS_PRIVATE_KEY,HHSM_MECH_X448,HHSM_OBJECT_USAGE_DERIVE,
            x448_allowed,1U,"X448A",NULL,&a448));
    CHECK(generate_key(env,HHSM_OBJECT_CLASS_PRIVATE_KEY,HHSM_MECH_X448,HHSM_OBJECT_USAGE_DERIVE,
            x448_allowed,1U,"X448B",NULL,&b448));
    uint8_t a448pub[64],b448pub[64];
    size_t a448len=0U,b448len=0U;
    CHECK(hhsm_object_export_public_key(a448,a448pub,sizeof(a448pub),&a448len)==HHSM_OK);
    CHECK(hhsm_object_export_public_key(b448,b448pub,sizeof(b448pub),&b448len)==HHSM_OK);
    CHECK(a448len==56U && b448len==56U);
    uint8_t s448a[64],s448b[64];
    size_t s448alen=0U,s448blen=0U;
    CHECK(agree_secret(a448,HHSM_MECH_X448,HHSM_CURVE_NONE,NULL,0U,b448pub,b448len,s448a,sizeof(s448a),&s448alen)==HHSM_OK);
    CHECK(agree_secret(b448,HHSM_MECH_X448,HHSM_CURVE_NONE,NULL,0U,a448pub,a448len,s448b,sizeof(s448b),&s448blen)==HHSM_OK);
    CHECK(s448alen==56U && s448alen==s448blen && memcmp(s448a,s448b,56U)==0);
    memset(s448a,0xAA,sizeof(s448a));
    uint8_t zero448[56];
    memset(zero448,0,sizeof(zero448));
    CHECK(agree_secret(a448,HHSM_MECH_X448,HHSM_CURVE_NONE,NULL,0U,zero448,sizeof(zero448),s448a,sizeof(s448a),&s448alen)==HHSM_ERR_AUTHENTICATION);
    CHECK(s448alen==0U && is_all_zero(s448a,sizeof(s448a)));
    CHECK(close_object(a448));
    CHECK(close_object(b448));
    CHECK(close_object(a));
    CHECK(close_object(b));
    return true;
}

static bool test_sm2_and_gost(Env *env)
{
    const hhsm_mechanism_t sm2_allowed[1]={HHSM_MECH_SM2_ECDH};
    hhsm_object_t *a=NULL,*b=NULL;
    CHECK(generate_key(env,HHSM_OBJECT_CLASS_PRIVATE_KEY,HHSM_MECH_SM2_ECDH,HHSM_OBJECT_USAGE_DERIVE,
            sm2_allowed,1U,"Sm2EcdhA",NULL,&a));
    CHECK(generate_key(env,HHSM_OBJECT_CLASS_PRIVATE_KEY,HHSM_MECH_SM2_ECDH,HHSM_OBJECT_USAGE_DERIVE,
            sm2_allowed,1U,"Sm2EcdhB",NULL,&b));
    uint8_t apub[128],bpub[128];
    size_t apublen=0U,bpublen=0U;
    CHECK(hhsm_object_export_public_key(a,apub,sizeof(apub),&apublen)==HHSM_OK);
    CHECK(hhsm_object_export_public_key(b,bpub,sizeof(bpub),&bpublen)==HHSM_OK);
    CHECK(apublen==HSM2_PUBLIC_KEY_SIZE && bpublen==HSM2_PUBLIC_KEY_SIZE);
    uint8_t sa[64],sb[64];
    size_t sal=0U,sbl=0U;
    CHECK(agree_secret(a,HHSM_MECH_SM2_ECDH,HHSM_CURVE_NONE,NULL,0U,bpub,bpublen,sa,sizeof(sa),&sal)==HHSM_OK);
    CHECK(agree_secret(b,HHSM_MECH_SM2_ECDH,HHSM_CURVE_NONE,NULL,0U,apub,apublen,sb,sizeof(sb),&sbl)==HHSM_OK);
    CHECK(sal==32U && sal==sbl && memcmp(sa,sb,sal)==0);
    uint8_t bad[65];
    memset(bad,0,sizeof(bad));
    bad[0]=0x04U;
    memset(sa,0xAA,sizeof(sa));
    CHECK(agree_secret(a,HHSM_MECH_SM2_ECDH,HHSM_CURVE_NONE,NULL,0U,bad,sizeof(bad),sa,sizeof(sa),&sal)==HHSM_ERR_AUTHENTICATION);
    CHECK(sal==0U && is_all_zero(sa,sizeof(sa)));
    CHECK(close_object(a));
    CHECK(close_object(b));

    /* GOST VKO R 34.10-2012 256位 */
    const hhsm_mechanism_t gost_allowed[1]={HHSM_MECH_GOST_VKO};
    hhsm_mechanism_params_t gp;
    hhsm_mechanism_params_init(&gp);
    gp.mechanism=HHSM_MECH_GOST_VKO;
    gp.curve=HHSM_CURVE_GC256B;
    hhsm_object_t *ga=NULL,*gb=NULL;
    CHECK(generate_key(env,HHSM_OBJECT_CLASS_PRIVATE_KEY,HHSM_MECH_GOST_VKO,HHSM_OBJECT_USAGE_DERIVE,
            gost_allowed,1U,"GostVkoA",&gp,&ga));
    CHECK(generate_key(env,HHSM_OBJECT_CLASS_PRIVATE_KEY,HHSM_MECH_GOST_VKO,HHSM_OBJECT_USAGE_DERIVE,
            gost_allowed,1U,"GostVkoB",&gp,&gb));
    uint8_t gapub[128],gbpub[128];
    size_t gapublen=0U,gbpublen=0U;
    CHECK(hhsm_object_export_public_key(ga,gapub,sizeof(gapub),&gapublen)==HHSM_OK);
    CHECK(hhsm_object_export_public_key(gb,gbpub,sizeof(gbpub),&gbpublen)==HHSM_OK);
    const uint8_t ukm[8]={1,2,3,4,5,6,7,8};
    uint8_t gsa[64],gsb[64];
    size_t gsal=0U,gsbl=0U;
    CHECK(agree_secret(ga,HHSM_MECH_GOST_VKO,HHSM_CURVE_GC256B,ukm,sizeof(ukm),gbpub,gbpublen,gsa,sizeof(gsa),&gsal)==HHSM_OK);
    CHECK(agree_secret(gb,HHSM_MECH_GOST_VKO,HHSM_CURVE_GC256B,ukm,sizeof(ukm),gapub,gapublen,gsb,sizeof(gsb),&gsbl)==HHSM_OK);
    CHECK(gsal==32U && gsal==gsbl && memcmp(gsa,gsb,gsal)==0);
    memset(gsa,0xAA,sizeof(gsa));
    CHECK(agree_secret(ga,HHSM_MECH_GOST_VKO,HHSM_CURVE_GC256B,NULL,0U,gbpub,gbpublen,gsa,sizeof(gsa),&gsal)==HHSM_ERR_INVALID_ARGUMENT);
    CHECK(gsal==0U && is_all_zero(gsa,sizeof(gsa)));
    CHECK(close_object(ga));
    CHECK(close_object(gb));
    return true;
}

static bool test_dh(Env *env)
{
    const hhsm_mechanism_t allowed[1]={HHSM_MECH_DH};
    hhsm_mechanism_params_t gp;
    hhsm_mechanism_params_init(&gp);
    gp.mechanism=HHSM_MECH_DH;
    gp.curve=HHSM_CURVE_FFDHE2048;
    hhsm_object_t *a=NULL,*b=NULL;
    CHECK(generate_key(env,HHSM_OBJECT_CLASS_PRIVATE_KEY,HHSM_MECH_DH,HHSM_OBJECT_USAGE_DERIVE,
            allowed,1U,"DhA",&gp,&a));
    CHECK(generate_key(env,HHSM_OBJECT_CLASS_PRIVATE_KEY,HHSM_MECH_DH,HHSM_OBJECT_USAGE_DERIVE,
            allowed,1U,"DhB",&gp,&b));
    uint8_t apub[1024],bpub[1024];
    size_t apublen=0U,bpublen=0U;
    CHECK(hhsm_object_export_public_key(a,apub,sizeof(apub),&apublen)==HHSM_OK);
    CHECK(hhsm_object_export_public_key(b,bpub,sizeof(bpub),&bpublen)==HHSM_OK);
    CHECK(apublen>0U && bpublen>0U);
    uint8_t sa[512],sb[512];
    size_t sal=0U,sbl=0U;
    CHECK(agree_secret(a,HHSM_MECH_DH,HHSM_CURVE_FFDHE2048,NULL,0U,bpub,bpublen,sa,sizeof(sa),&sal)==HHSM_OK);
    CHECK(agree_secret(b,HHSM_MECH_DH,HHSM_CURVE_FFDHE2048,NULL,0U,apub,apublen,sb,sizeof(sb),&sbl)==HHSM_OK);
    CHECK(sal==256U && sal==sbl && memcmp(sa,sb,sal)==0);
    /* 非法对端公钥(全零/1)拒绝并清零 */
    uint8_t bad[256];
    memset(bad,0,sizeof(bad));
    memset(sa,0xAA,sizeof(sa));
    CHECK(agree_secret(a,HHSM_MECH_DH,HHSM_CURVE_FFDHE2048,NULL,0U,bad,sizeof(bad),sa,sizeof(sa),&sal)==HHSM_ERR_AUTHENTICATION);
    CHECK(sal==0U && is_all_zero(sa,sizeof(sa)));
    bad[255]=1U;
    memset(sa,0xAA,sizeof(sa));
    CHECK(agree_secret(a,HHSM_MECH_DH,HHSM_CURVE_FFDHE2048,NULL,0U,bad,sizeof(bad),sa,sizeof(sa),&sal)==HHSM_ERR_AUTHENTICATION);
    CHECK(sal==0U && is_all_zero(sa,sizeof(sa)));
    /* 显式静态DH参数(p/g)生成 */
    hdh_params_t ffdhe;
    CHECK(hdh_get_group_params(HDH_GROUP_FFDHE2048,&ffdhe));
    hhsm_mechanism_params_t explicit_gp;
    hhsm_mechanism_params_init(&explicit_gp);
    explicit_gp.mechanism=HHSM_MECH_DH;
    explicit_gp.dh_p=ffdhe.p; explicit_gp.dh_p_length=ffdhe.p_length;
    explicit_gp.dh_g=ffdhe.g; explicit_gp.dh_g_length=ffdhe.g_length;
    hhsm_object_t *c=NULL;
    CHECK(generate_key(env,HHSM_OBJECT_CLASS_PRIVATE_KEY,HHSM_MECH_DH,HHSM_OBJECT_USAGE_DERIVE,
            allowed,1U,"DhExplicit",&explicit_gp,&c));
    uint8_t cpub[1024];
    size_t cpublen=0U;
    CHECK(hhsm_object_export_public_key(c,cpub,sizeof(cpub),&cpublen)==HHSM_OK);
    uint8_t sc[512];
    size_t scl=0U;
    CHECK(agree_secret(c,HHSM_MECH_DH,HHSM_CURVE_NONE,NULL,0U,apub,apublen,sc,sizeof(sc),&scl)==HHSM_OK);
    uint8_t sc2[512];
    size_t scl2=0U;
    CHECK(agree_secret(a,HHSM_MECH_DH,HHSM_CURVE_FFDHE2048,NULL,0U,cpub,cpublen,sc2,sizeof(sc2),&scl2)==HHSM_OK);
    CHECK(scl==scl2 && memcmp(sc,sc2,scl)==0);
    CHECK(close_object(c));
    CHECK(close_object(a));
    CHECK(close_object(b));
    return true;
}

static bool test_kem(Env *env)
{
    const hhsm_mechanism_t allowed[1]={HHSM_MECH_KEM};
    const hhsm_curve_t curves[]={HHSM_CURVE_P256,HHSM_CURVE_SECP384R1,HHSM_CURVE_P521,
        HHSM_CURVE_X25519,HHSM_CURVE_X448};
    for(size_t ci=0;ci<sizeof(curves)/sizeof(curves[0]);ci++)
    {
        hhsm_mechanism_params_t gp;
        hhsm_mechanism_params_init(&gp);
        gp.mechanism=HHSM_MECH_KEM;
        gp.curve=curves[ci];
        hhsm_object_t *priv=NULL,*pub=NULL;
        CHECK(generate_key(env,HHSM_OBJECT_CLASS_PRIVATE_KEY,HHSM_MECH_KEM,HHSM_OBJECT_USAGE_DECRYPT,
                allowed,1U,"KemPriv",&gp,&priv));
        CHECK(export_public_import(env,priv,HHSM_OBJECT_CLASS_PUBLIC_KEY,HHSM_MECH_KEM,
                HHSM_OBJECT_USAGE_ENCRYPT,allowed,1U,"KemPub",&pub));
        uint8_t ct[256],shared_enc[128],shared_dec[128];
        size_t ct_len=0U,se_len=0U,sd_len=0U;
        hhsm_mechanism_params_t p;
        hhsm_mechanism_params_init(&p);
        p.mechanism=HHSM_MECH_KEM;
        p.kind=HHSM_OPERATION_KIND_ENCRYPT;
        p.curve=curves[ci];
        p.shared_secret=shared_enc;
        p.shared_secret_capacity=sizeof(shared_enc);
        p.shared_secret_length=&se_len;
        hhsm_object_operation_request_t req;
        hhsm_object_operation_request_init(&req);
        req.kind=HHSM_OPERATION_KIND_ENCRYPT;
        req.mechanism=HHSM_MECH_KEM;
        req.parameters=&p;
        req.output=ct; req.output_capacity=sizeof(ct); req.output_length=&ct_len;
        CHECK(hhsm_object_use(pub,&req)==HHSM_OK);
        CHECK(ct_len>0U && se_len>0U);
        hhsm_mechanism_params_init(&p);
        p.mechanism=HHSM_MECH_KEM;
        p.kind=HHSM_OPERATION_KIND_DECRYPT;
        p.curve=curves[ci];
        p.shared_secret=shared_dec;
        p.shared_secret_capacity=sizeof(shared_dec);
        p.shared_secret_length=&sd_len;
        req.kind=HHSM_OPERATION_KIND_DECRYPT;
        req.parameters=&p;
        req.input=ct; req.input_length=ct_len;
        req.output=NULL; req.output_capacity=0U; req.output_length=NULL;
        size_t out_len=0U;
        req.output_length=&out_len;
        CHECK(hhsm_object_use(priv,&req)==HHSM_OK);
        CHECK(sd_len==se_len && memcmp(shared_enc,shared_dec,se_len)==0);
        /* 非法/低阶密文拒绝并清零 */
        uint8_t tampered[256];
        memset(tampered,0,ct_len);
        memset(shared_dec,0xAA,sizeof(shared_dec));
        sd_len=0U;
        req.input=tampered; req.input_length=ct_len;
        CHECK(hhsm_object_use(priv,&req)==HHSM_ERR_AUTHENTICATION);
        CHECK(sd_len==0U && is_all_zero(shared_dec,sizeof(shared_dec)));
        /* 输出缓冲不足 */
        uint8_t small_ct[8];
        memset(small_ct,0xAA,sizeof(small_ct));
        hhsm_mechanism_params_init(&p);
        p.mechanism=HHSM_MECH_KEM;
        p.kind=HHSM_OPERATION_KIND_ENCRYPT;
        p.curve=curves[ci];
        p.shared_secret=shared_enc;
        p.shared_secret_capacity=sizeof(shared_enc);
        p.shared_secret_length=&se_len;
        req.kind=HHSM_OPERATION_KIND_ENCRYPT;
        req.parameters=&p;
        req.input=NULL; req.input_length=0U;
        req.output=small_ct; req.output_capacity=sizeof(small_ct); req.output_length=&ct_len;
        CHECK(hhsm_object_use(pub,&req)==HHSM_ERR_BUFFER_TOO_SMALL);
        CHECK(ct_len==0U && is_all_zero(small_ct,sizeof(small_ct)));
        CHECK(close_object(pub));
        CHECK(close_object(priv));
    }
    return true;
}

static bool test_derive_key(Env *env)
{
    /* HKDF派生出新的AES密钥对象，默认敏感永不可导出 */
    const uint8_t ikm[32]={
        0x0b,0x0b,0x0b,0x0b,0x0b,0x0b,0x0b,0x0b,0x0b,0x0b,0x0b,0x0b,0x0b,0x0b,0x0b,0x0b,
        0x0b,0x0b,0x0b,0x0b,0x0b,0x0b,0x0b,0x0b,0x0b,0x0b,0x0b,0x0b,0x0b,0x0b,0x0b,0x0b
    };
    const hhsm_mechanism_t kdf_allowed[1]={HHSM_MECH_HKDF};
    hhsm_object_t *base=NULL;
    CHECK(import_key(env,HHSM_OBJECT_CLASS_SECRET_KEY,HHSM_MECH_HKDF,HHSM_OBJECT_USAGE_DERIVE,
            0U,kdf_allowed,1U,"HkdfBase",ikm,sizeof(ikm),&base));
    hhsm_mechanism_params_t kp;
    hhsm_mechanism_params_init(&kp);
    kp.mechanism=HHSM_MECH_HKDF;
    kp.kind=HHSM_OPERATION_KIND_DERIVE;
    kp.hash=HHSM_HASH_SHA256;
    const uint8_t salt[]={1,2,3,4};
    const uint8_t info[]={'h','s','m'};
    kp.salt=salt; kp.salt_length=sizeof(salt);
    kp.info=info; kp.info_length=sizeof(info);
    kp.output_length=32U;
    uint8_t direct[32];
    size_t direct_len=0U;
    CHECK(kdf_derive(base,&kp,NULL,0U,direct,sizeof(direct),&direct_len)==HHSM_OK);
    CHECK(direct_len==32U);
    hhsm_object_template_t derived_tmpl;
    hhsm_object_template_init(&derived_tmpl);
    derived_tmpl.object_class=HHSM_OBJECT_CLASS_SECRET_KEY;
    derived_tmpl.algorithm=HHSM_MECH_AES_GCM;
    derived_tmpl.usage=HHSM_OBJECT_USAGE_ENCRYPT|HHSM_OBJECT_USAGE_DECRYPT;
    derived_tmpl.allowed_mechanisms[0]=HHSM_MECH_AES_GCM;
    derived_tmpl.allowed_mechanism_count=1U;
    snprintf(derived_tmpl.label,sizeof(derived_tmpl.label),"DerivedAes");
    hhsm_object_operation_request_t req;
    hhsm_object_operation_request_init(&req);
    req.kind=HHSM_OPERATION_KIND_DERIVE;
    req.mechanism=HHSM_MECH_HKDF;
    req.parameters=&kp;
    hhsm_object_t *derived=NULL;
    CHECK(hhsm_object_derive_key(base,&req,&derived_tmpl,&derived)==HHSM_OK);
    CHECK(derived!=NULL);
    hhsm_object_attributes_t attrs;
    CHECK(hhsm_object_get_attributes(derived,&attrs)==HHSM_OK);
    CHECK(attrs.object_class==HHSM_OBJECT_CLASS_SECRET_KEY);
    CHECK(attrs.algorithm==HHSM_MECH_AES_GCM);
    CHECK(attrs.material_length==32U);
    CHECK((attrs.flags&HHSM_OBJECT_FLAG_SENSITIVE)!=0U);
    CHECK((attrs.flags&HHSM_OBJECT_FLAG_NEVER_EXTRACTABLE)!=0U);
    CHECK((attrs.flags&HHSM_OBJECT_FLAG_EXTRACTABLE)==0U);
    size_t export_len=0U;
    CHECK(hhsm_object_export(derived,NULL,0U,&export_len)==HHSM_ERR_POLICY);
    /* 派生密钥可用于AES-GCM加密，证明材料与直接派生一致 */
    const uint8_t nonce[12]={0};
    const uint8_t plaintext[]="derived key works";
    uint8_t ct[64],pt[64],tag[16];
    size_t ct_len=0U,pt_len=0U,tag_len=0U;
    hhsm_mechanism_params_t gcm;
    hhsm_mechanism_params_init(&gcm);
    gcm.mechanism=HHSM_MECH_AES_GCM;
    gcm.kind=HHSM_OPERATION_KIND_ENCRYPT;
    gcm.nonce=nonce; gcm.nonce_length=sizeof(nonce);
    gcm.tag_out=tag; gcm.tag_out_capacity=sizeof(tag); gcm.tag_out_length=&tag_len;
    req.kind=HHSM_OPERATION_KIND_ENCRYPT;
    req.mechanism=HHSM_MECH_AES_GCM;
    req.parameters=&gcm;
    req.input=plaintext; req.input_length=sizeof(plaintext)-1U;
    req.output=ct; req.output_capacity=sizeof(ct); req.output_length=&ct_len;
    CHECK(hhsm_object_use(derived,&req)==HHSM_OK);
    CHECK(tag_len==16U);
    gcm.kind=HHSM_OPERATION_KIND_DECRYPT;
    gcm.tag=tag; gcm.tag_length=tag_len;
    gcm.tag_out=NULL; gcm.tag_out_capacity=0U; gcm.tag_out_length=NULL;
    req.kind=HHSM_OPERATION_KIND_DECRYPT;
    req.input=ct; req.input_length=ct_len;
    req.output=pt; req.output_capacity=sizeof(pt); req.output_length=&pt_len;
    CHECK(hhsm_object_use(derived,&req)==HHSM_OK);
    CHECK(pt_len==sizeof(plaintext)-1U && memcmp(pt,plaintext,pt_len)==0);
    /* KDF未指定输出长度时拒绝派生对象 */
    hhsm_mechanism_params_t bad_kp=kp;
    bad_kp.output_length=0U;
    req.kind=HHSM_OPERATION_KIND_DERIVE;
    req.mechanism=HHSM_MECH_HKDF;
    req.parameters=&bad_kp;
    hhsm_object_t *bad_derived=NULL;
    CHECK(hhsm_object_derive_key(base,&req,&derived_tmpl,&bad_derived)==HHSM_ERR_INVALID_ARGUMENT);
    CHECK(bad_derived==NULL);
    /* 非DERIVE操作拒绝 */
    req.kind=HHSM_OPERATION_KIND_ENCRYPT;
    req.parameters=&kp;
    CHECK(hhsm_object_derive_key(base,&req,&derived_tmpl,&bad_derived)==HHSM_ERR_INVALID_ARGUMENT);
    /* 协商共享秘密派生为密钥对象 */
    const hhsm_mechanism_t x_allowed[1]={HHSM_MECH_X25519};
    hhsm_object_t *xa=NULL,*xb=NULL;
    CHECK(generate_key(env,HHSM_OBJECT_CLASS_PRIVATE_KEY,HHSM_MECH_X25519,HHSM_OBJECT_USAGE_DERIVE,
            x_allowed,1U,"DeriveXa",NULL,&xa));
    CHECK(generate_key(env,HHSM_OBJECT_CLASS_PRIVATE_KEY,HHSM_MECH_X25519,HHSM_OBJECT_USAGE_DERIVE,
            x_allowed,1U,"DeriveXb",NULL,&xb));
    uint8_t bpub[64];
    size_t bpub_len=0U;
    CHECK(hhsm_object_export_public_key(xb,bpub,sizeof(bpub),&bpub_len)==HHSM_OK);
    hhsm_mechanism_params_t ap;
    hhsm_mechanism_params_init(&ap);
    ap.mechanism=HHSM_MECH_X25519;
    ap.kind=HHSM_OPERATION_KIND_DERIVE;
    req.kind=HHSM_OPERATION_KIND_DERIVE;
    req.mechanism=HHSM_MECH_X25519;
    req.parameters=&ap;
    req.input=bpub; req.input_length=bpub_len;
    hhsm_object_template_t shared_tmpl;
    hhsm_object_template_init(&shared_tmpl);
    shared_tmpl.object_class=HHSM_OBJECT_CLASS_SECRET_KEY;
    shared_tmpl.algorithm=HHSM_MECH_HKDF;
    shared_tmpl.usage=HHSM_OBJECT_USAGE_DERIVE;
    shared_tmpl.allowed_mechanisms[0]=HHSM_MECH_HKDF;
    shared_tmpl.allowed_mechanism_count=1U;
    snprintf(shared_tmpl.label,sizeof(shared_tmpl.label),"SharedSecretKey");
    hhsm_object_t *shared_key=NULL;
    CHECK(hhsm_object_derive_key(xa,&req,&shared_tmpl,&shared_key)==HHSM_OK);
    CHECK(hhsm_object_get_attributes(shared_key,&attrs)==HHSM_OK);
    CHECK(attrs.material_length==32U);
    CHECK((attrs.flags&HHSM_OBJECT_FLAG_NEVER_EXTRACTABLE)!=0U);
    CHECK(close_object(shared_key));
    CHECK(close_object(xa));
    CHECK(close_object(xb));
    CHECK(close_object(derived));
    CHECK(close_object(base));
    return true;
}

static bool generate_hpke_pair(Env *env,hhsm_curve_t curve,const char *prefix,
        hhsm_object_t **out_priv,hhsm_object_t **out_pub)
{
    const hhsm_mechanism_t allowed[1]={HHSM_MECH_HPKE};
    hhsm_mechanism_params_t gp;
    hhsm_mechanism_params_init(&gp);
    gp.mechanism=HHSM_MECH_HPKE;
    gp.curve=curve;
    char label[64];
    snprintf(label,sizeof(label),"%sPriv",prefix);
    if(!generate_key(env,HHSM_OBJECT_CLASS_PRIVATE_KEY,HHSM_MECH_HPKE,
            HHSM_OBJECT_USAGE_DECRYPT|HHSM_OBJECT_USAGE_DERIVE,allowed,1U,label,&gp,out_priv))
    {
        return false;
    }
    snprintf(label,sizeof(label),"%sPub",prefix);
    return export_public_import(env,*out_priv,HHSM_OBJECT_CLASS_PUBLIC_KEY,HHSM_MECH_HPKE,
            HHSM_OBJECT_USAGE_ENCRYPT|HHSM_OBJECT_USAGE_VERIFY,allowed,1U,label,out_pub);
}

static bool test_hpke_mode(Env *env,hhsm_curve_t curve,uint32_t mode,uint32_t kdf,uint32_t aead)
{
    hhsm_object_t *rpriv=NULL,*rpub=NULL,*spriv=NULL,*spub=NULL;
    CHECK(generate_hpke_pair(env,curve,"HpkeR",&rpriv,&rpub));
    CHECK(generate_hpke_pair(env,curve,"HpkeS",&spriv,&spub));
    hhsm_hpke_params_t params;
    hhsm_hpke_params_init(&params);
    params.mode=mode;
    params.kem_id=(curve==HHSM_CURVE_X25519)?HHSM_HPKE_KEM_X25519:
            (curve==HHSM_CURVE_X448)?HHSM_HPKE_KEM_X448:
            (curve==HHSM_CURVE_P256)?HHSM_HPKE_KEM_P256:
            (curve==HHSM_CURVE_SECP384R1)?HHSM_HPKE_KEM_P384:HHSM_HPKE_KEM_P521;
    params.kdf_id=kdf;
    params.aead_id=aead;
    const uint8_t info[]={'h','p','k','e'};
    params.info=info; params.info_length=sizeof(info);
    const uint8_t psk[]={9,8,7,6,5,4,3,2,1,0};
    const uint8_t psk_id[]={'p','s','k'};
    bool need_psk=(mode==HHSM_HPKE_MODE_PSK)||(mode==HHSM_HPKE_MODE_AUTH_PSK);
    bool need_auth=(mode==HHSM_HPKE_MODE_AUTH)||(mode==HHSM_HPKE_MODE_AUTH_PSK);
    if(need_psk)
    {
        params.psk=psk; params.psk_length=sizeof(psk);
        params.psk_id=psk_id; params.psk_id_length=sizeof(psk_id);
    }
    uint8_t enc[HHPKE_MAX_KEM_ENC_LENGTH];
    size_t enc_len=0U;
    hhsm_hpke_context_t *sender=NULL;
    CHECK(hhsm_hpke_sender_setup(env->session,rpub,need_auth?spriv:NULL,&params,
            enc,sizeof(enc),&enc_len,&sender)==HHSM_OK);
    CHECK(sender!=NULL && enc_len>0U);
    hhsm_hpke_context_t *receiver=NULL;
    CHECK(hhsm_hpke_receiver_setup(env->session,rpriv,need_auth?spub:NULL,&params,
            enc,enc_len,&receiver)==HHSM_OK);
    CHECK(receiver!=NULL);
    /* auth模式使用错误发送方公钥失败 */
    hhsm_hpke_context_t *bad_receiver=NULL;
    if(need_auth)
    {
        CHECK(hhsm_hpke_receiver_setup(env->session,rpriv,rpub,&params,
                enc,enc_len,&bad_receiver)==HHSM_OK);
    }
    const uint8_t aad[]={'a','a','d'};
    const uint8_t msg1[]="HPKE message one";
    const uint8_t msg2[]="HPKE message two with sequence";
    uint8_t ct1[128],ct2[128],pt1[128],pt2[128];
    size_t ct1_len=0U,ct2_len=0U,pt1_len=0U,pt2_len=0U;
    if(aead==HHSM_HPKE_AEAD_EXPORT_ONLY)
    {
        uint8_t dummy_ct[32];
        size_t dummy_len=0U;
        CHECK(hhsm_hpke_seal(sender,aad,sizeof(aad),msg1,sizeof(msg1)-1U,dummy_ct,sizeof(dummy_ct),&dummy_len)==HHSM_ERR_INVALID_ARGUMENT);
        CHECK(dummy_len==0U && is_all_zero(dummy_ct,sizeof(dummy_ct)));
    }
    else
    {
        CHECK(hhsm_hpke_seal(sender,aad,sizeof(aad),msg1,sizeof(msg1)-1U,ct1,sizeof(ct1),&ct1_len)==HHSM_OK);
        CHECK(ct1_len==sizeof(msg1)-1U+16U);
        CHECK(hhsm_hpke_open(receiver,aad,sizeof(aad),ct1,ct1_len,pt1,sizeof(pt1),&pt1_len)==HHSM_OK);
        CHECK(pt1_len==sizeof(msg1)-1U && memcmp(pt1,msg1,pt1_len)==0);
        if(need_auth)
        {
            uint8_t wrong_pt[128];
            size_t wrong_pt_len=0U;
            memset(wrong_pt,0xAA,sizeof(wrong_pt));
            CHECK(hhsm_hpke_open(bad_receiver,aad,sizeof(aad),ct1,ct1_len,wrong_pt,sizeof(wrong_pt),&wrong_pt_len)==HHSM_ERR_AUTHENTICATION);
            CHECK(wrong_pt_len==0U && is_all_zero(wrong_pt,sizeof(wrong_pt)));
        }
        CHECK(hhsm_hpke_seal(sender,aad,sizeof(aad),msg2,sizeof(msg2)-1U,ct2,sizeof(ct2),&ct2_len)==HHSM_OK);
        CHECK(hhsm_hpke_open(receiver,aad,sizeof(aad),ct2,ct2_len,pt2,sizeof(pt2),&pt2_len)==HHSM_OK);
        CHECK(pt2_len==sizeof(msg2)-1U && memcmp(pt2,msg2,pt2_len)==0);
        /* 篡改密文认证失败并清零 */
        uint8_t tampered[128];
        memcpy(tampered,ct1,ct1_len);
        tampered[0]^=1U;
        memset(pt1,0xAA,sizeof(pt1));
        pt1_len=0U;
        CHECK(hhsm_hpke_open(receiver,aad,sizeof(aad),tampered,ct1_len,pt1,sizeof(pt1),&pt1_len)==HHSM_ERR_AUTHENTICATION);
        CHECK(pt1_len==0U && is_all_zero(pt1,sizeof(pt1)));
        /* 输出缓冲不足 */
        uint8_t small[8];
        memset(small,0xAA,sizeof(small));
        size_t small_len=0U;
        CHECK(hhsm_hpke_seal(sender,aad,sizeof(aad),msg1,sizeof(msg1)-1U,small,sizeof(small),&small_len)==HHSM_ERR_BUFFER_TOO_SMALL);
        CHECK(small_len==0U);
    }
    /* exporter一致性 */
    const uint8_t exp_ctx[]={'e','x','p'};
    uint8_t expander_s[64],expander_r[64];
    memset(expander_s,0,sizeof(expander_s));
    memset(expander_r,0,sizeof(expander_r));
    size_t exp_s_len=32U,exp_r_len=32U;
    CHECK(hhsm_hpke_export(sender,exp_ctx,sizeof(exp_ctx),expander_s,sizeof(expander_s),&exp_s_len)==HHSM_OK);
    CHECK(hhsm_hpke_export(receiver,exp_ctx,sizeof(exp_ctx),expander_r,sizeof(expander_r),&exp_r_len)==HHSM_OK);
    CHECK(exp_s_len==32U && exp_r_len==32U && memcmp(expander_s,expander_r,32U)==0);
    CHECK(!is_all_zero(expander_s,32U));
    if(bad_receiver!=NULL) CHECK(hhsm_hpke_close(bad_receiver)==HHSM_OK);
    CHECK(hhsm_hpke_close(sender)==HHSM_OK);
    CHECK(hhsm_hpke_close(receiver)==HHSM_OK);
    CHECK(hhsm_hpke_close(sender)==HHSM_ERR_INVALID_HANDLE);
    CHECK(close_object(rpriv));
    CHECK(close_object(rpub));
    CHECK(close_object(spriv));
    CHECK(close_object(spub));
    return true;
}

static bool test_hpke(Env *env)
{
    CHECK(test_hpke_mode(env,HHSM_CURVE_X25519,HHSM_HPKE_MODE_BASE,HHSM_HPKE_KDF_SHA256,HHSM_HPKE_AEAD_AES128_GCM));
    CHECK(test_hpke_mode(env,HHSM_CURVE_P256,HHSM_HPKE_MODE_PSK,HHSM_HPKE_KDF_SHA384,HHSM_HPKE_AEAD_AES256_GCM));
    CHECK(test_hpke_mode(env,HHSM_CURVE_SECP384R1,HHSM_HPKE_MODE_AUTH,HHSM_HPKE_KDF_SHA384,HHSM_HPKE_AEAD_AES256_GCM));
    CHECK(test_hpke_mode(env,HHSM_CURVE_X448,HHSM_HPKE_MODE_AUTH_PSK,HHSM_HPKE_KDF_SHA512,HHSM_HPKE_AEAD_CHACHA20_POLY1305));
    CHECK(test_hpke_mode(env,HHSM_CURVE_P521,HHSM_HPKE_MODE_BASE,HHSM_HPKE_KDF_SHA512,HHSM_HPKE_AEAD_EXPORT_ONLY));

    /* 复用X25519密钥对象执行HPKE */
    const hhsm_mechanism_t x_allowed[1]={HHSM_MECH_HPKE};
    hhsm_object_t *xpriv=NULL,*xpub=NULL;
    CHECK(generate_key(env,HHSM_OBJECT_CLASS_PRIVATE_KEY,HHSM_MECH_X25519,
            HHSM_OBJECT_USAGE_DECRYPT|HHSM_OBJECT_USAGE_DERIVE,x_allowed,1U,"HpkeX25519Priv",NULL,&xpriv));
    CHECK(export_public_import(env,xpriv,HHSM_OBJECT_CLASS_PUBLIC_KEY,HHSM_MECH_X25519,
            HHSM_OBJECT_USAGE_ENCRYPT,x_allowed,1U,"HpkeX25519Pub",&xpub));
    hhsm_hpke_params_t hp;
    hhsm_hpke_params_init(&hp);
    hp.mode=HHSM_HPKE_MODE_BASE;
    hp.kem_id=HHSM_HPKE_KEM_X25519;
    hp.kdf_id=HHSM_HPKE_KDF_SHA256;
    hp.aead_id=HHSM_HPKE_AEAD_AES256_GCM;
    uint8_t enc[64];
    size_t enc_len=0U;
    hhsm_hpke_context_t *sender=NULL,*receiver=NULL;
    CHECK(hhsm_hpke_sender_setup(env->session,xpub,NULL,&hp,enc,sizeof(enc),&enc_len,&sender)==HHSM_OK);
    CHECK(hhsm_hpke_receiver_setup(env->session,xpriv,NULL,&hp,enc,enc_len,&receiver)==HHSM_OK);
    const uint8_t m[]="reuse x25519 key";
    uint8_t ct[64],pt[64];
    size_t ct_len=0U,pt_len=0U;
    CHECK(hhsm_hpke_seal(sender,NULL,0U,m,sizeof(m)-1U,ct,sizeof(ct),&ct_len)==HHSM_OK);
    CHECK(hhsm_hpke_open(receiver,NULL,0U,ct,ct_len,pt,sizeof(pt),&pt_len)==HHSM_OK);
    CHECK(pt_len==sizeof(m)-1U && memcmp(pt,m,pt_len)==0);
    /* 机制框架一次性HPKE（base模式） */
    hhsm_object_t *orpriv=NULL,*orpub=NULL;
    CHECK(generate_hpke_pair(env,HHSM_CURVE_X25519,"HpkeOneShot",&orpriv,&orpub));
    hhsm_mechanism_params_t op;
    hhsm_mechanism_params_init(&op);
    op.mechanism=HHSM_MECH_HPKE;
    op.hpke_kem=HHSM_HPKE_KEM_X25519;
    op.hpke_kdf=HHSM_HPKE_KDF_SHA256;
    op.hpke_aead=HHSM_HPKE_AEAD_AES128_GCM;
    op.hpke_mode=HHSM_HPKE_MODE_BASE;
    const uint8_t one_pt[]="mechanism hpke";
    uint8_t one_ct[128],one_out[128];
    size_t one_ct_len=0U,one_out_len=0U;
    hhsm_object_operation_request_t one_req;
    hhsm_object_operation_request_init(&one_req);
    one_req.kind=HHSM_OPERATION_KIND_ENCRYPT;
    one_req.mechanism=HHSM_MECH_HPKE;
    one_req.parameters=&op;
    one_req.input=one_pt; one_req.input_length=sizeof(one_pt)-1U;
    one_req.output=one_ct; one_req.output_capacity=sizeof(one_ct); one_req.output_length=&one_ct_len;
    CHECK(hhsm_object_use(orpub,&one_req)==HHSM_OK);
    CHECK(one_ct_len>32U);
    one_req.kind=HHSM_OPERATION_KIND_DECRYPT;
    one_req.input=one_ct; one_req.input_length=one_ct_len;
    one_req.output=one_out; one_req.output_capacity=sizeof(one_out); one_req.output_length=&one_out_len;
    CHECK(hhsm_object_use(orpriv,&one_req)==HHSM_OK);
    CHECK(one_out_len==sizeof(one_pt)-1U && memcmp(one_out,one_pt,one_out_len)==0);
    CHECK(close_object(orpriv));
    CHECK(close_object(orpub));
    /* 非法套件/模式拒绝 */
    hhsm_hpke_params_t bad;
    hhsm_hpke_params_init(&bad);
    bad.mode=HHSM_HPKE_MODE_PSK;
    bad.kem_id=HHSM_HPKE_KEM_X25519;
    bad.kdf_id=HHSM_HPKE_KDF_SHA256;
    bad.aead_id=HHSM_HPKE_AEAD_AES128_GCM;
    uint8_t bad_enc[64];
    size_t bad_enc_len=0U;
    hhsm_hpke_context_t *bad_ctx=NULL;
    CHECK(hhsm_hpke_sender_setup(env->session,xpub,NULL,&bad,bad_enc,sizeof(bad_enc),&bad_enc_len,&bad_ctx)==HHSM_ERR_INVALID_ARGUMENT);
    CHECK(bad_ctx==NULL && bad_enc_len==0U);
    CHECK(hhsm_hpke_close(sender)==HHSM_OK);
    CHECK(hhsm_hpke_close(receiver)==HHSM_OK);
    CHECK(close_object(xpriv));
    CHECK(close_object(xpub));
    return true;
}

static bool test_wrap_ex(Env *env)
{
    /* 对称AES Key Wrap/PAD */
    const uint8_t kek[32]={
        0x10,0x11,0x12,0x13,0x14,0x15,0x16,0x17,0x18,0x19,0x1A,0x1B,0x1C,0x1D,0x1E,0x1F,
        0x20,0x21,0x22,0x23,0x24,0x25,0x26,0x27,0x28,0x29,0x2A,0x2B,0x2C,0x2D,0x2E,0x2F
    };
    const hhsm_mechanism_t kw_allowed[2]={HHSM_MECH_AES_KEY_WRAP,HHSM_MECH_AES_KEY_WRAP_PAD};
    hhsm_object_t *wrap_key=NULL;
    CHECK(import_key(env,HHSM_OBJECT_CLASS_SECRET_KEY,HHSM_MECH_AES_GCM,
            HHSM_OBJECT_USAGE_WRAP|HHSM_OBJECT_USAGE_UNWRAP,0U,kw_allowed,2U,"WrapExKey",kek,sizeof(kek),&wrap_key));
    const uint8_t target_material[32]={
        0x31,0x32,0x33,0x34,0x35,0x36,0x37,0x38,0x39,0x3A,0x3B,0x3C,0x3D,0x3E,0x3F,0x40,
        0x41,0x42,0x43,0x44,0x45,0x46,0x47,0x48,0x49,0x4A,0x4B,0x4C,0x4D,0x4E,0x4F,0x50
    };
    const hhsm_mechanism_t hkdf_allowed[1]={HHSM_MECH_HKDF};
    hhsm_object_t *target=NULL;
    CHECK(import_key(env,HHSM_OBJECT_CLASS_SECRET_KEY,HHSM_MECH_HKDF,HHSM_OBJECT_USAGE_DERIVE,
            HHSM_OBJECT_FLAG_EXTRACTABLE,hkdf_allowed,1U,"WrapExTarget",target_material,sizeof(target_material),&target));
    (void)hkdf_allowed;
    const hhsm_mechanism_t sym_mechs[2]={HHSM_MECH_AES_KEY_WRAP,HHSM_MECH_AES_KEY_WRAP_PAD};
    hhsm_object_attributes_t attrs;
    for(size_t mi=0;mi<2U;mi++)
    {
        hhsm_mechanism_params_t wp;
        hhsm_mechanism_params_init(&wp);
        wp.mechanism=sym_mechs[mi];
        size_t wrapped_len=0U;
        CHECK(hhsm_object_wrap_key_ex(wrap_key,target,&wp,NULL,0U,&wrapped_len)==HHSM_ERR_BUFFER_TOO_SMALL);
        CHECK(wrapped_len>64U);
        uint8_t wrapped[2048];
        CHECK(wrapped_len<=sizeof(wrapped));
        CHECK(hhsm_object_wrap_key_ex(wrap_key,target,&wp,wrapped,sizeof(wrapped),&wrapped_len)==HHSM_OK);
        /* 密文不含目标材料 */
        for(size_t i=0;i+sizeof(target_material)<=wrapped_len;i++)
        {
            CHECK(memcmp(wrapped+i,target_material,sizeof(target_material))!=0);
        }
        hhsm_object_template_t ut;
        hhsm_object_template_init(&ut);
        ut.object_class=HHSM_OBJECT_CLASS_SECRET_KEY;
        snprintf(ut.label,sizeof(ut.label),"WrapExUnwrapped");
        hhsm_object_t *unwrapped=NULL;
        CHECK(hhsm_object_unwrap_key_ex(wrap_key,&wp,&ut,wrapped,wrapped_len,&unwrapped)==HHSM_OK);
        CHECK(hhsm_object_get_attributes(unwrapped,&attrs)==HHSM_OK);
        CHECK(attrs.object_class==HHSM_OBJECT_CLASS_SECRET_KEY);
        CHECK(attrs.material_length==sizeof(target_material));
        CHECK(strcmp(attrs.label,"WrapExUnwrapped")==0);
        /* 验证派生材料一致 */
        hhsm_mechanism_params_t kp;
        hhsm_mechanism_params_init(&kp);
        kp.mechanism=HHSM_MECH_HKDF;
        kp.output_length=32U;
        uint8_t d1[32],d2[32];
        size_t d1l=0U,d2l=0U;
        CHECK(kdf_derive(target,&kp,NULL,0U,d1,sizeof(d1),&d1l)==HHSM_OK);
        CHECK(kdf_derive(unwrapped,&kp,NULL,0U,d2,sizeof(d2),&d2l)==HHSM_OK);
        CHECK(d1l==d2l && memcmp(d1,d2,d1l)==0);
        /* 篡改认证失败并清除 */
        uint8_t tampered[2048];
        memcpy(tampered,wrapped,wrapped_len);
        tampered[wrapped_len-1U]^=1U;
        hhsm_object_t *bad_unwrapped=NULL;
        CHECK(hhsm_object_unwrap_key_ex(wrap_key,&wp,&ut,tampered,wrapped_len,&bad_unwrapped)==HHSM_ERR_AUTHENTICATION);
        CHECK(bad_unwrapped==NULL);
        /* 截断 */
        CHECK(hhsm_object_unwrap_key_ex(wrap_key,&wp,&ut,wrapped,wrapped_len-1U,&bad_unwrapped)==HHSM_ERR_INTEGRITY);
        CHECK(close_object(unwrapped));
    }
    /* 非可导出目标/未允许机制拒绝 */
    hhsm_object_t *never_target=NULL;
    CHECK(import_key(env,HHSM_OBJECT_CLASS_SECRET_KEY,HHSM_MECH_HKDF,HHSM_OBJECT_USAGE_DERIVE,
            0U,hkdf_allowed,1U,"WrapExNever",target_material,sizeof(target_material),&never_target));
    hhsm_mechanism_params_t wp;
    hhsm_mechanism_params_init(&wp);
    wp.mechanism=HHSM_MECH_AES_KEY_WRAP;
    uint8_t wrapped_buf[1024];
    size_t wrapped_len=0U;
    CHECK(hhsm_object_wrap_key_ex(wrap_key,never_target,&wp,wrapped_buf,sizeof(wrapped_buf),&wrapped_len)==HHSM_ERR_POLICY);
    CHECK(wrapped_len==0U && is_all_zero(wrapped_buf,sizeof(wrapped_buf)));
    wp.mechanism=HHSM_MECH_AES_GCM;
    CHECK(hhsm_object_wrap_key_ex(wrap_key,target,&wp,wrapped_buf,sizeof(wrapped_buf),&wrapped_len)==HHSM_ERR_NOT_SUPPORTED);
    CHECK(close_object(never_target));

    /* RSA-OAEP混合包装/解包 */
    const hhsm_mechanism_t rsa_allowed[2]={HHSM_MECH_RSA_OAEP,HHSM_MECH_RSA_RSASVE};
    hhsm_mechanism_params_t rsa_gp;
    hhsm_mechanism_params_init(&rsa_gp);
    rsa_gp.mechanism=HHSM_MECH_RSA_OAEP;
    rsa_gp.key_bits=1024U;
    hhsm_object_t *rsa_priv=NULL,*rsa_pub=NULL;
    CHECK(generate_key(env,HHSM_OBJECT_CLASS_PRIVATE_KEY,HHSM_MECH_RSA_OAEP,
            HHSM_OBJECT_USAGE_UNWRAP|HHSM_OBJECT_USAGE_DECRYPT,rsa_allowed,2U,"RsaWrapPriv",&rsa_gp,&rsa_priv));
    CHECK(export_public_import(env,rsa_priv,HHSM_OBJECT_CLASS_PUBLIC_KEY,HHSM_MECH_RSA_OAEP,
            HHSM_OBJECT_USAGE_WRAP|HHSM_OBJECT_USAGE_ENCRYPT,rsa_allowed,2U,"RsaWrapPub",&rsa_pub));
    hhsm_mechanism_params_t hybrid;
    hhsm_mechanism_params_init(&hybrid);
    hybrid.mechanism=HHSM_MECH_RSA_OAEP;
    hybrid.hash=HHSM_HASH_SHA256;
    CHECK(hhsm_object_wrap_key_ex(rsa_pub,target,&hybrid,NULL,0U,&wrapped_len)==HHSM_ERR_BUFFER_TOO_SMALL);
    uint8_t hybrid_wrapped[4096];
    CHECK(wrapped_len<=sizeof(hybrid_wrapped));
    CHECK(hhsm_object_wrap_key_ex(rsa_pub,target,&hybrid,hybrid_wrapped,sizeof(hybrid_wrapped),&wrapped_len)==HHSM_OK);
    hhsm_object_template_t hut;
    hhsm_object_template_init(&hut);
    hut.object_class=HHSM_OBJECT_CLASS_SECRET_KEY;
    snprintf(hut.label,sizeof(hut.label),"RsaHybridUnwrapped");
    hhsm_object_t *hunwrapped=NULL;
    CHECK(hhsm_object_unwrap_key_ex(rsa_priv,&hybrid,&hut,hybrid_wrapped,wrapped_len,&hunwrapped)==HHSM_OK);
    CHECK(hhsm_object_get_attributes(hunwrapped,&attrs)==HHSM_OK);
    CHECK(attrs.material_length==sizeof(target_material));
    CHECK(close_object(hunwrapped));
    /* 篡改混合包装 */
    hybrid_wrapped[wrapped_len-1U]^=1U;
    hhsm_object_t *hbad=NULL;
    CHECK(hhsm_object_unwrap_key_ex(rsa_priv,&hybrid,&hut,hybrid_wrapped,wrapped_len,&hbad)==HHSM_ERR_AUTHENTICATION);
    CHECK(hbad==NULL);
    /* RSA-RSASVE混合包装 */
    hhsm_mechanism_params_init(&hybrid);
    hybrid.mechanism=HHSM_MECH_RSA_RSASVE;
    CHECK(hhsm_object_wrap_key_ex(rsa_pub,target,&hybrid,hybrid_wrapped,sizeof(hybrid_wrapped),&wrapped_len)==HHSM_OK);
    CHECK(hhsm_object_unwrap_key_ex(rsa_priv,&hybrid,&hut,hybrid_wrapped,wrapped_len,&hunwrapped)==HHSM_OK);
    CHECK(close_object(hunwrapped));
    CHECK(close_object(rsa_pub));
    CHECK(close_object(rsa_priv));

    /* KEM混合包装 */
    const hhsm_mechanism_t kem_allowed[1]={HHSM_MECH_KEM};
    hhsm_mechanism_params_t kem_gp;
    hhsm_mechanism_params_init(&kem_gp);
    kem_gp.mechanism=HHSM_MECH_KEM;
    kem_gp.curve=HHSM_CURVE_P256;
    hhsm_object_t *kem_priv=NULL,*kem_pub=NULL;
    CHECK(generate_key(env,HHSM_OBJECT_CLASS_PRIVATE_KEY,HHSM_MECH_KEM,
            HHSM_OBJECT_USAGE_UNWRAP|HHSM_OBJECT_USAGE_DECRYPT,kem_allowed,1U,"KemWrapPriv",&kem_gp,&kem_priv));
    CHECK(export_public_import(env,kem_priv,HHSM_OBJECT_CLASS_PUBLIC_KEY,HHSM_MECH_KEM,
            HHSM_OBJECT_USAGE_WRAP|HHSM_OBJECT_USAGE_ENCRYPT,kem_allowed,1U,"KemWrapPub",&kem_pub));
    hhsm_mechanism_params_init(&hybrid);
    hybrid.mechanism=HHSM_MECH_KEM;
    hybrid.curve=HHSM_CURVE_P256;
    CHECK(hhsm_object_wrap_key_ex(kem_pub,target,&hybrid,hybrid_wrapped,sizeof(hybrid_wrapped),&wrapped_len)==HHSM_OK);
    CHECK(hhsm_object_unwrap_key_ex(kem_priv,&hybrid,&hut,hybrid_wrapped,wrapped_len,&hunwrapped)==HHSM_OK);
    CHECK(close_object(hunwrapped));
    hybrid_wrapped[wrapped_len-1U]^=1U;
    CHECK(hhsm_object_unwrap_key_ex(kem_priv,&hybrid,&hut,hybrid_wrapped,wrapped_len,&hbad)==HHSM_ERR_AUTHENTICATION);
    CHECK(hbad==NULL);
    CHECK(close_object(kem_pub));
    CHECK(close_object(kem_priv));
    CHECK(close_object(target));
    CHECK(close_object(wrap_key));
    return true;
}

static bool test_mock(Env *env)
{
    /* mock后端同样支持协商、派生、HPKE与扩展包装 */
    const hhsm_mechanism_t x_allowed[1]={HHSM_MECH_X25519};
    hhsm_object_t *a=NULL,*b=NULL;
    CHECK(generate_key(env,HHSM_OBJECT_CLASS_PRIVATE_KEY,HHSM_MECH_X25519,HHSM_OBJECT_USAGE_DERIVE,
            x_allowed,1U,"MockXa",NULL,&a));
    CHECK(generate_key(env,HHSM_OBJECT_CLASS_PRIVATE_KEY,HHSM_MECH_X25519,HHSM_OBJECT_USAGE_DERIVE,
            x_allowed,1U,"MockXb",NULL,&b));
    uint8_t apub[64],bpub[64];
    size_t apublen=0U,bpublen=0U;
    CHECK(hhsm_object_export_public_key(a,apub,sizeof(apub),&apublen)==HHSM_OK);
    CHECK(hhsm_object_export_public_key(b,bpub,sizeof(bpub),&bpublen)==HHSM_OK);
    uint8_t sa[64],sb[64];
    size_t sal=0U,sbl=0U;
    CHECK(agree_secret(a,HHSM_MECH_X25519,HHSM_CURVE_NONE,NULL,0U,bpub,bpublen,sa,sizeof(sa),&sal)==HHSM_OK);
    CHECK(agree_secret(b,HHSM_MECH_X25519,HHSM_CURVE_NONE,NULL,0U,apub,apublen,sb,sizeof(sb),&sbl)==HHSM_OK);
    CHECK(sal==sbl && memcmp(sa,sb,sal)==0);
    /* mock HPKE */
    hhsm_object_t *rpriv=NULL,*rpub=NULL;
    CHECK(generate_hpke_pair(env,HHSM_CURVE_X25519,"MockHpkeR",&rpriv,&rpub));
    hhsm_hpke_params_t hp;
    hhsm_hpke_params_init(&hp);
    hp.mode=HHSM_HPKE_MODE_BASE;
    hp.kem_id=HHSM_HPKE_KEM_X25519;
    hp.kdf_id=HHSM_HPKE_KDF_SHA256;
    hp.aead_id=HHSM_HPKE_AEAD_AES128_GCM;
    uint8_t enc[64];
    size_t enc_len=0U;
    hhsm_hpke_context_t *sender=NULL,*receiver=NULL;
    CHECK(hhsm_hpke_sender_setup(env->session,rpub,NULL,&hp,enc,sizeof(enc),&enc_len,&sender)==HHSM_OK);
    CHECK(hhsm_hpke_receiver_setup(env->session,rpriv,NULL,&hp,enc,enc_len,&receiver)==HHSM_OK);
    const uint8_t m[]="mock hpke";
    uint8_t ct[64],pt[64];
    size_t ct_len=0U,pt_len=0U;
    CHECK(hhsm_hpke_seal(sender,NULL,0U,m,sizeof(m)-1U,ct,sizeof(ct),&ct_len)==HHSM_OK);
    CHECK(hhsm_hpke_open(receiver,NULL,0U,ct,ct_len,pt,sizeof(pt),&pt_len)==HHSM_OK);
    CHECK(pt_len==sizeof(m)-1U && memcmp(pt,m,pt_len)==0);
    CHECK(hhsm_hpke_close(sender)==HHSM_OK);
    CHECK(hhsm_hpke_close(receiver)==HHSM_OK);
    CHECK(close_object(rpriv));
    CHECK(close_object(rpub));
    /* mock派生密钥对象 */
    hhsm_mechanism_params_t ap;
    hhsm_mechanism_params_init(&ap);
    ap.mechanism=HHSM_MECH_X25519;
    ap.kind=HHSM_OPERATION_KIND_DERIVE;
    hhsm_object_operation_request_t dreq;
    hhsm_object_operation_request_init(&dreq);
    dreq.kind=HHSM_OPERATION_KIND_DERIVE;
    dreq.mechanism=HHSM_MECH_X25519;
    dreq.parameters=&ap;
    dreq.input=bpub; dreq.input_length=bpublen;
    hhsm_object_template_t dt;
    hhsm_object_template_init(&dt);
    dt.object_class=HHSM_OBJECT_CLASS_SECRET_KEY;
    dt.algorithm=HHSM_MECH_AES_GCM;
    dt.usage=HHSM_OBJECT_USAGE_ENCRYPT|HHSM_OBJECT_USAGE_DECRYPT;
    dt.allowed_mechanisms[0]=HHSM_MECH_AES_GCM;
    dt.allowed_mechanism_count=1U;
    snprintf(dt.label,sizeof(dt.label),"MockDerived");
    hhsm_object_t *derived=NULL;
    CHECK(hhsm_object_derive_key(a,&dreq,&dt,&derived)==HHSM_OK);
    hhsm_object_attributes_t dattrs;
    CHECK(hhsm_object_get_attributes(derived,&dattrs)==HHSM_OK);
    CHECK(dattrs.material_length==32U && (dattrs.flags&HHSM_OBJECT_FLAG_NEVER_EXTRACTABLE)!=0U);
    CHECK(close_object(derived));
    /* mock扩展包装 */
    const uint8_t kek[16]={1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16};
    const hhsm_mechanism_t kw[1]={HHSM_MECH_AES_KEY_WRAP};
    hhsm_object_t *mwrap=NULL,*mtarget=NULL,*munwrap=NULL;
    CHECK(import_key(env,HHSM_OBJECT_CLASS_SECRET_KEY,HHSM_MECH_AES_GCM,
            HHSM_OBJECT_USAGE_WRAP|HHSM_OBJECT_USAGE_UNWRAP,0U,kw,1U,"MockWrapEx",kek,sizeof(kek),&mwrap));
    const hhsm_mechanism_t hk[1]={HHSM_MECH_HKDF};
    CHECK(import_key(env,HHSM_OBJECT_CLASS_SECRET_KEY,HHSM_MECH_HKDF,HHSM_OBJECT_USAGE_DERIVE,
            HHSM_OBJECT_FLAG_EXTRACTABLE,hk,1U,"MockWrapTarget",kek,sizeof(kek),&mtarget));
    hhsm_mechanism_params_t wp;
    hhsm_mechanism_params_init(&wp);
    wp.mechanism=HHSM_MECH_AES_KEY_WRAP;
    uint8_t mwrapped[512];
    size_t mwrapped_len=0U;
    CHECK(hhsm_object_wrap_key_ex(mwrap,mtarget,&wp,mwrapped,sizeof(mwrapped),&mwrapped_len)==HHSM_OK);
    hhsm_object_template_t mut;
    hhsm_object_template_init(&mut);
    mut.object_class=HHSM_OBJECT_CLASS_SECRET_KEY;
    snprintf(mut.label,sizeof(mut.label),"MockUnwrappedEx");
    CHECK(hhsm_object_unwrap_key_ex(mwrap,&wp,&mut,mwrapped,mwrapped_len,&munwrap)==HHSM_OK);
    CHECK(close_object(munwrap));
    mwrapped[mwrapped_len-1U]^=1U;
    hhsm_object_t *mbad=NULL;
    CHECK(hhsm_object_unwrap_key_ex(mwrap,&wp,&mut,mwrapped,mwrapped_len,&mbad)==HHSM_ERR_AUTHENTICATION);
    CHECK(mbad==NULL);
    CHECK(close_object(mtarget));
    CHECK(close_object(mwrap));
    CHECK(close_object(a));
    CHECK(close_object(b));
    return true;
}

static bool test_mock_fault(void)
{
    hhsm_runtime_config_t runtime;
    hhsm_runtime_config_init(&runtime);
    hhsm_context_t *context=NULL;
    CHECK(hhsm_context_create(&runtime,&context)==HHSM_OK);
    hhsm_mock_config_t cfg;
    hhsm_mock_config_init(&cfg);
    cfg.fail_mask=HHSM_MOCK_FAIL_MECHANISM;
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
    const hhsm_mechanism_t allowed[1]={HHSM_MECH_X25519};
    hhsm_object_template_t tmpl;
    hhsm_object_template_init(&tmpl);
    tmpl.object_class=HHSM_OBJECT_CLASS_PRIVATE_KEY;
    tmpl.algorithm=HHSM_MECH_X25519;
    tmpl.usage=HHSM_OBJECT_USAGE_DERIVE;
    tmpl.allowed_mechanisms[0]=HHSM_MECH_X25519;
    tmpl.allowed_mechanism_count=1U;
    snprintf(tmpl.label,sizeof(tmpl.label),"FaultX");
    hhsm_object_t *key=NULL;
    CHECK(hhsm_object_generate(session,&tmpl,&key)==HHSM_OK);
    uint8_t peer[32];
    memset(peer,0,sizeof(peer));
    peer[0]=9U;
    uint8_t out[64];
    size_t out_len=0U;
    CHECK(agree_secret(key,HHSM_MECH_X25519,HHSM_CURVE_NONE,NULL,0U,peer,sizeof(peer),out,sizeof(out),&out_len)==HHSM_ERR_PROVIDER_FAILURE);
    CHECK(out_len==0U && is_all_zero(out,sizeof(out)));
    CHECK(close_object(key));
    CHECK(hhsm_session_close(session)==HHSM_OK);
    hhsm_context_destroy(context);
    return true;
}

int main(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;
    Env soft;
    ok=env_init(&soft,false)&&ok;
    if(ok)
    {
        ok=(test_capabilities(&soft)&&ok);
        ok=(test_ecdh(&soft)&&ok);
        ok=(test_x25519_x448(&soft)&&ok);
        ok=(test_sm2_and_gost(&soft)&&ok);
        ok=(test_dh(&soft)&&ok);
        ok=(test_kem(&soft)&&ok);
        ok=(test_derive_key(&soft)&&ok);
        ok=(test_hpke(&soft)&&ok);
        ok=(test_wrap_ex(&soft)&&ok);
        ok=(env_destroy(&soft)&&ok);
    }
    Env mock;
    ok=env_init(&mock,true)&&ok;
    if(ok)
    {
        ok=(test_capabilities(&mock)&&ok);
        ok=(test_mock(&mock)&&ok);
        ok=(env_destroy(&mock)&&ok);
    }
    ok=(test_mock_fault()&&ok);
    printf("hhsm_agree_test: %s\r\n",ok?"ok":"failed");
    return ok?0:1;
}
