/*
 * hbox 单元测试
 * htls HSM密钥句柄绑定、TLS/DTLS/QUIC握手与失败关闭测试。
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <chrono>
#include <thread>
#include <utility>
#include <vector>
#include <string>
#include "hbox.h"
#define HTLS_ENABLE_INTERNAL_TEST_API 1
#include "../../hnet/tls/htls_internal.h"
#include "../hcrypto/hx509/hx509_pq_test_vectors.h"
#if HHSM_PKCS11_ENABLE
#include "../hhsm/hhsm_pkcs11_mock.h"
#endif

#include <openssl/evp.h>
#include <openssl/x509.h>
#include <openssl/x509v3.h>
#include <openssl/rsa.h>
#include <openssl/ec.h>
#include <openssl/dsa.h>
#include <openssl/bn.h>
#include <openssl/pem.h>
#include <openssl/err.h>
#include <openssl/param_build.h>
#include <openssl/core_names.h>

#define CHECK(cond) \
    do \
    { \
        if(!(cond)) \
        { \
            fprintf(stderr,"htls_hsm_test: %s:%d: %s\r\n",__FILE__,__LINE__,#cond); \
            return false; \
        } \
    } while(0)

#if HTLS_ENABLE_OPS_HOOKS
struct HsmOpsCollector
{
    int hsm_error_events=0;
    int handshake_failure_events=0;
    uint32_t last_handshake_failure_error=0;
    uint64_t hsm_errors_metric=0;

    void reset()
    {
        hsm_error_events=0;
        handshake_failure_events=0;
        last_handshake_failure_error=0;
        hsm_errors_metric=0;
    }

    void on_event(const htls_ops_event_t *event)
    {
        if(event==NULL) return;
        if(event->type==HTLS_OPS_EVENT_HSM_ERROR)
        {
            hsm_error_events++;
        }
        else if(event->type==HTLS_OPS_EVENT_HANDSHAKE_FAILURE)
        {
            handshake_failure_events++;
            last_handshake_failure_error=event->error_code;
        }
    }
};

#if HTLS_ENABLE_AUDIT_HOOK
static void hsm_ops_audit_cb(void *user_data,const htls_ops_event_t *event)
{
    HsmOpsCollector *collector=(HsmOpsCollector *)user_data;
    if(collector!=NULL) collector->on_event(event);
}
#endif

#if HTLS_ENABLE_LOG_HOOK
static void hsm_ops_log_cb(void *user_data,htls_ops_log_level_t level,uint32_t event_code,const char *message,const htls_ops_event_t *event)
{
    (void)level;
    (void)event_code;
    (void)message;
    HsmOpsCollector *collector=(HsmOpsCollector *)user_data;
    if(collector!=NULL) collector->on_event(event);
}
#endif

#if HTLS_ENABLE_TELEMETRY_HOOK
static void hsm_ops_telemetry_cb(void *user_data,htls_ops_metric_t metric,uint64_t delta,const htls_ops_event_t *event)
{
    (void)event;
    HsmOpsCollector *collector=(HsmOpsCollector *)user_data;
    if((collector!=NULL)&&(metric==HTLS_OPS_METRIC_HSM_ERRORS))
    {
        collector->hsm_errors_metric+=delta;
    }
}
#endif

static htls_ops_hooks_t hsm_ops_make_hooks(HsmOpsCollector *collector)
{
    htls_ops_hooks_t hooks;
    htls_ops_hooks_init(&hooks);
#if HTLS_ENABLE_AUDIT_HOOK
    hooks.audit_callback=hsm_ops_audit_cb;
    hooks.audit_user_data=collector;
#endif
#if HTLS_ENABLE_LOG_HOOK
    hooks.log_callback=hsm_ops_log_cb;
    hooks.log_user_data=collector;
#endif
#if HTLS_ENABLE_TELEMETRY_HOOK
    hooks.telemetry_callback=hsm_ops_telemetry_cb;
    hooks.telemetry_user_data=collector;
#endif
    return hooks;
}
#endif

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
        if((hi<0)||(lo<0)) return false;
        out[i]=(uint8_t)((hi<<4)|lo);
    }
    return true;
}

static bool pem_from_x509(X509 *cert,std::vector<uint8_t> &out)
{
    if(cert==NULL) return false;
    int length=i2d_X509(cert,NULL);
    if(length<=0) return false;
    out.resize((size_t)length);
    unsigned char *pointer=out.data();
    if(i2d_X509(cert,&pointer)!=length) return false;
    return true;
}

static bool pem_from_pkey(EVP_PKEY *key,std::vector<uint8_t> &out)
{
    if(key==NULL) return false;
    BIO *bio=BIO_new(BIO_s_mem());
    if(bio==NULL) return false;
    bool ok=(PEM_write_bio_PrivateKey(bio,key,NULL,NULL,0,NULL,NULL)==1);
    if(ok)
    {
        char *data=NULL;
        long length=BIO_get_mem_data(bio,&data);
        if((length<=0)||(data==NULL)) ok=false;
        else
        {
            out.assign((const uint8_t *)data,(const uint8_t *)data+length);
        }
    }
    BIO_free(bio);
    return ok;
}

struct TestCert
{
    EVP_PKEY *key=NULL;
    X509 *x509=NULL;
    std::vector<uint8_t> der;
    std::vector<uint8_t> key_pem;
    std::vector<uint8_t> rsa_n;
    std::vector<uint8_t> rsa_e;
    std::vector<uint8_t> rsa_d;
    std::vector<uint8_t> rsa_p;
    std::vector<uint8_t> rsa_q;
    std::vector<uint8_t> rsa_dp;
    std::vector<uint8_t> rsa_dq;
    std::vector<uint8_t> rsa_qinv;
    htls_ec_curve_t ec_curve=HTLS_EC_CURVE_P256;
    std::vector<uint8_t> ec_private_key;
    bool ed25519=false;
    bool ed448=false;
    std::vector<uint8_t> eddsa_private_key;
    std::vector<uint8_t> rsa_certificate_der;
    std::vector<uint8_t> dsa_blob;
};

static std::vector<uint8_t> bn_bytes(const BIGNUM *bn)
{
    std::vector<uint8_t> out;
    if(bn==NULL) return out;
    int length=BN_num_bytes(bn);
    if(length<=0) return out;
    out.resize((size_t)length);
    BN_bn2bin(bn,out.data());
    return out;
}

static void cert_free(TestCert &cert)
{
    if(cert.x509!=NULL)
    {
        X509_free(cert.x509);
        cert.x509=NULL;
    }
    if(cert.key!=NULL)
    {
        EVP_PKEY_free(cert.key);
        cert.key=NULL;
    }
}

static bool cert_sign(TestCert &cert,EVP_PKEY *key,const char *cn,const char *san,const EVP_MD *md,bool ca=false)
{
    cert.x509=X509_new();
    if(cert.x509==NULL) return false;
    X509_NAME *name=(X509_NAME *)X509_get_subject_name(cert.x509);
    bool ok=(X509_set_version(cert.x509,2)==1)
            && (ASN1_INTEGER_set(X509_get_serialNumber(cert.x509),1)==1)
            && (X509_gmtime_adj(X509_getm_notBefore(cert.x509),-3600)!=NULL)
            && (X509_gmtime_adj(X509_getm_notAfter(cert.x509),24*3600)!=NULL)
            && (name!=NULL)
            && (X509_NAME_add_entry_by_txt(name,"CN",MBSTRING_ASC,(const unsigned char *)cn,-1,-1,0)==1)
            && (X509_set_issuer_name(cert.x509,name)==1)
            && (X509_set_pubkey(cert.x509,key)==1);
    if(ok && (san!=NULL))
    {
        X509V3_CTX ctx;
        X509V3_set_ctx_nodb(&ctx);
        X509V3_set_ctx(&ctx,cert.x509,cert.x509,NULL,NULL,0);
        std::string value=std::string("DNS:")+san;
        X509_EXTENSION *ext=X509V3_EXT_conf_nid(NULL,&ctx,NID_subject_alt_name,value.c_str());
        if(ext!=NULL)
        {
            X509_add_ext(cert.x509,ext,-1);
            X509_EXTENSION_free(ext);
        }
    }
    if(ok && ca)
    {
        X509V3_CTX ctx;
        X509V3_set_ctx_nodb(&ctx);
        X509V3_set_ctx(&ctx,cert.x509,cert.x509,NULL,NULL,0);
        X509_EXTENSION *ext=X509V3_EXT_conf_nid(NULL,&ctx,NID_basic_constraints,"critical,CA:TRUE");
        if(ext!=NULL)
        {
            X509_add_ext(cert.x509,ext,-1);
            X509_EXTENSION_free(ext);
        }
        ext=X509V3_EXT_conf_nid(NULL,&ctx,NID_key_usage,"critical,keyCertSign,cRLSign");
        if(ext!=NULL)
        {
            X509_add_ext(cert.x509,ext,-1);
            X509_EXTENSION_free(ext);
        }
    }
    if(ok)
    {
        ok=(X509_sign(cert.x509,key,md)>0);
    }
    return ok && pem_from_x509(cert.x509,cert.der);
}

static bool make_rsa_cert(TestCert &cert,const char *cn="localhost",const char *san="localhost",bool ca=false)
{
    EVP_PKEY_CTX *ctx=EVP_PKEY_CTX_new_id(EVP_PKEY_RSA,NULL);
    if(ctx==NULL) return false;
    EVP_PKEY *key=NULL;
    bool ok=(EVP_PKEY_keygen_init(ctx)>0)
            && (EVP_PKEY_CTX_set_rsa_keygen_bits(ctx,2048)>0)
            && (EVP_PKEY_keygen(ctx,&key)>0);
    EVP_PKEY_CTX_free(ctx);
    if(!ok) return false;
    cert.key=key;
    if(!cert_sign(cert,key,cn,san,EVP_sha256(),ca) || !pem_from_pkey(key,cert.key_pem))
    {
        return false;
    }
#if OPENSSL_VERSION_NUMBER >= 0x30000000L
    auto get_bn=[&](const char *name,std::vector<uint8_t> &out)->bool
    {
        BIGNUM *value=NULL;
        if(EVP_PKEY_get_bn_param(key,name,&value)!=1) return false;
        out=bn_bytes(value);
        BN_free(value);
        return true;
    };
    bool fields_ok=get_bn(OSSL_PKEY_PARAM_RSA_N,cert.rsa_n)
                   &&get_bn(OSSL_PKEY_PARAM_RSA_E,cert.rsa_e)
                   &&get_bn(OSSL_PKEY_PARAM_RSA_D,cert.rsa_d)
                   &&get_bn(OSSL_PKEY_PARAM_RSA_FACTOR1,cert.rsa_p)
                   &&get_bn(OSSL_PKEY_PARAM_RSA_FACTOR2,cert.rsa_q)
                   &&get_bn(OSSL_PKEY_PARAM_RSA_EXPONENT1,cert.rsa_dp)
                   &&get_bn(OSSL_PKEY_PARAM_RSA_EXPONENT2,cert.rsa_dq)
                   &&get_bn(OSSL_PKEY_PARAM_RSA_COEFFICIENT1,cert.rsa_qinv);
    if(!fields_ok) return false;
#else
    const RSA *rsa=EVP_PKEY_get0_RSA(key);
    const BIGNUM *n=NULL,*e=NULL,*d=NULL,*p=NULL,*q=NULL,*dp=NULL,*dq=NULL,*qinv=NULL;
    RSA_get0_key(rsa,&n,&e,&d);
    RSA_get0_factors(rsa,&p,&q);
    RSA_get0_crt_params(rsa,&dp,&dq,&qinv);
    cert.rsa_n=bn_bytes(n);
    cert.rsa_e=bn_bytes(e);
    cert.rsa_d=bn_bytes(d);
    cert.rsa_p=bn_bytes(p);
    cert.rsa_q=bn_bytes(q);
    cert.rsa_dp=bn_bytes(dp);
    cert.rsa_dq=bn_bytes(dq);
    cert.rsa_qinv=bn_bytes(qinv);
#endif
    cert.rsa_certificate_der=cert.der;
    return true;
}

static bool make_ec_cert(TestCert &cert,htls_ec_curve_t curve=HTLS_EC_CURVE_P256,int nid=NID_X9_62_prime256v1,
                         const char *cn="localhost",const char *san="localhost")
{
    EVP_PKEY_CTX *ctx=EVP_PKEY_CTX_new_id(EVP_PKEY_EC,NULL);
    if(ctx==NULL) return false;
    EVP_PKEY *key=NULL;
    bool ok=(EVP_PKEY_keygen_init(ctx)>0)
            && (EVP_PKEY_CTX_set_ec_paramgen_curve_nid(ctx,nid)>0)
            && (EVP_PKEY_keygen(ctx,&key)>0);
    EVP_PKEY_CTX_free(ctx);
    if(!ok) return false;
    cert.key=key;
    cert.ec_curve=curve;
    if(!cert_sign(cert,key,cn,san,EVP_sha256()) || !pem_from_pkey(key,cert.key_pem))
    {
        return false;
    }
#if OPENSSL_VERSION_NUMBER >= 0x30000000L
    BIGNUM *priv_bn=NULL;
    if(EVP_PKEY_get_bn_param(key,OSSL_PKEY_PARAM_PRIV_KEY,&priv_bn)!=1) return false;
    cert.ec_private_key=bn_bytes(priv_bn);
    BN_free(priv_bn);
#else
    const EC_KEY *ec=EVP_PKEY_get0_EC_KEY(key);
    const BIGNUM *priv=EC_KEY_get0_private_key(ec);
    cert.ec_private_key=bn_bytes(priv);
#endif
    size_t field_bytes=(curve==HTLS_EC_CURVE_P384)?48U:32U;
    if(cert.ec_private_key.size()<field_bytes)
    {
        cert.ec_private_key.insert(cert.ec_private_key.begin(),field_bytes-cert.ec_private_key.size(),0);
    }
    return true;
}

static bool make_eddsa_cert(TestCert &cert,bool ed448,const char *cn="localhost",const char *san="localhost")
{
    EVP_PKEY_CTX *ctx=EVP_PKEY_CTX_new_id(ed448?EVP_PKEY_ED448:EVP_PKEY_ED25519,NULL);
    if(ctx==NULL) return false;
    EVP_PKEY *key=NULL;
    bool ok=(EVP_PKEY_keygen_init(ctx)>0) && (EVP_PKEY_keygen(ctx,&key)>0);
    EVP_PKEY_CTX_free(ctx);
    if(!ok) return false;
    cert.key=key;
    cert.ed448=ed448;
    cert.ed25519=!ed448;
    if(!cert_sign(cert,key,cn,san,NULL) || !pem_from_pkey(key,cert.key_pem))
    {
        return false;
    }
    size_t length=0;
    EVP_PKEY_get_raw_private_key(key,NULL,&length);
    cert.eddsa_private_key.resize(length);
    ok=(length>0) && (EVP_PKEY_get_raw_private_key(key,cert.eddsa_private_key.data(),&length)>0);
    return ok;
}

static std::vector<uint8_t> hsm_build_blob(uint8_t kind,uint16_t algorithm,
                                           const std::vector<std::pair<uint8_t,std::vector<uint8_t> > > &fields);

static bool make_dsa_cert(TestCert &cert,const char *cn="localhost",const char *san="localhost")
{
    EVP_PKEY_CTX *params_ctx=EVP_PKEY_CTX_new_id(EVP_PKEY_DSA,NULL);
    if(params_ctx==NULL) return false;
    EVP_PKEY *params=NULL;
    EVP_PKEY *key=NULL;
    bool ok=(EVP_PKEY_paramgen_init(params_ctx)>0)
            &&(EVP_PKEY_CTX_set_dsa_paramgen_bits(params_ctx,2048)>0)
            &&(EVP_PKEY_paramgen(params_ctx,&params)>0);
    EVP_PKEY_CTX_free(params_ctx);
    if(ok)
    {
        EVP_PKEY_CTX *key_ctx=EVP_PKEY_CTX_new(params,NULL);
        ok=(key_ctx!=NULL)&&(EVP_PKEY_keygen_init(key_ctx)>0)&&(EVP_PKEY_keygen(key_ctx,&key)>0);
        EVP_PKEY_CTX_free(key_ctx);
    }
    EVP_PKEY_free(params);
    if(!ok||(key==NULL)) return false;
    cert.key=key;
    if(!cert_sign(cert,key,cn,san,EVP_sha256())) return false;
    std::vector<uint8_t> p,q,g,x;
#if OPENSSL_VERSION_NUMBER >= 0x30000000L
    BIGNUM *p_bn=NULL,*q_bn=NULL,*g_bn=NULL,*x_bn=NULL;
    bool params_ok=(EVP_PKEY_get_bn_param(key,OSSL_PKEY_PARAM_FFC_P,&p_bn)==1)
                   &&(EVP_PKEY_get_bn_param(key,OSSL_PKEY_PARAM_FFC_Q,&q_bn)==1)
                   &&(EVP_PKEY_get_bn_param(key,OSSL_PKEY_PARAM_FFC_G,&g_bn)==1)
                   &&(EVP_PKEY_get_bn_param(key,OSSL_PKEY_PARAM_PRIV_KEY,&x_bn)==1);
    if(params_ok)
    {
        p=bn_bytes(p_bn);
        q=bn_bytes(q_bn);
        g=bn_bytes(g_bn);
        x=bn_bytes(x_bn);
    }
    BN_free(p_bn);
    BN_free(q_bn);
    BN_free(g_bn);
    BN_free(x_bn);
    if(!params_ok) return false;
#else
    DSA *dsa=EVP_PKEY_get1_DSA(key);
    if(dsa==NULL) return false;
    const BIGNUM *p_bn=NULL,*q_bn=NULL,*g_bn=NULL,*x_bn=NULL;
    DSA_get0_pqg(dsa,&p_bn,&q_bn,&g_bn);
    DSA_get0_key(dsa,NULL,&x_bn);
    p=bn_bytes(p_bn);
    q=bn_bytes(q_bn);
    g=bn_bytes(g_bn);
    x=bn_bytes(x_bn);
    DSA_free(dsa);
#endif
    BIGNUM *p_num=BN_bin2bn(p.data(),(int)p.size(),NULL);
    BIGNUM *g_num=BN_bin2bn(g.data(),(int)g.size(),NULL);
    BIGNUM *x_num=BN_bin2bn(x.data(),(int)x.size(),NULL);
    BIGNUM *y_num=BN_new();
    BN_CTX *bn_ctx=BN_CTX_new();
    bool y_ok=(p_num!=NULL)&&(g_num!=NULL)&&(x_num!=NULL)&&(y_num!=NULL)&&(bn_ctx!=NULL)
              &&(BN_mod_exp(y_num,g_num,x_num,p_num,bn_ctx)==1);
    std::vector<uint8_t> y;
    if(y_ok) y=bn_bytes(y_num);
    BN_CTX_free(bn_ctx);
    BN_free(y_num);
    BN_free(x_num);
    BN_free(g_num);
    BN_free(p_num);
    if(!y_ok) return false;
    std::vector<std::pair<uint8_t,std::vector<uint8_t> > > fields;
    fields.push_back(std::make_pair((uint8_t)1U,p));
    fields.push_back(std::make_pair((uint8_t)2U,q));
    fields.push_back(std::make_pair((uint8_t)3U,g));
    fields.push_back(std::make_pair((uint8_t)4U,y));
    fields.push_back(std::make_pair((uint8_t)5U,x));
    cert.dsa_blob=hsm_build_blob(2U,(uint16_t)HHSM_MECH_DSA,fields);
    return !cert.dsa_blob.empty();
}

static bool make_sm2_cert(TestCert &cert,const char *cn="localhost",const char *san="localhost")
{
#if OPENSSL_VERSION_NUMBER >= 0x30000000L
    EVP_PKEY_CTX *ctx=EVP_PKEY_CTX_new_from_name(NULL,"SM2",NULL);
    if(ctx==NULL) return false;
    EVP_PKEY *key=NULL;
    bool ok=(EVP_PKEY_keygen_init(ctx)>0)&&(EVP_PKEY_keygen(ctx,&key)>0);
    EVP_PKEY_CTX_free(ctx);
    if(!ok||(key==NULL)) return false;
    cert.key=key;
    return cert_sign(cert,key,cn,san,EVP_sm3()) && pem_from_pkey(key,cert.key_pem);
#else
    (void)cert; (void)cn; (void)san;
    return true;
#endif
}

struct HsmEnv
{
    hhsm_context_t *context=NULL;
    hhsm_provider_t *provider=NULL;
    hhsm_session_t *session=NULL;
    std::vector<hhsm_object_t *> objects;
    bool mock=false;
};

static bool hsm_env_init(HsmEnv &env,bool mock=false,uint32_t fail_mask=0)
{
    env=HsmEnv();
    env.mock=mock;
    hhsm_runtime_config_t runtime;
    hhsm_runtime_config_init(&runtime);
    if(hhsm_context_create(&runtime,&env.context)!=HHSM_OK) return false;
    if(mock)
    {
        hhsm_mock_config_t cfg;
        hhsm_mock_config_init(&cfg);
        cfg.fail_mask=fail_mask;
        if(hhsm_mock_provider_create(env.context,&cfg,&env.provider)!=HHSM_OK) return false;
        hhsm_session_open_params_t op;
        hhsm_session_open_params_init(&op);
        op.slot_id=0U;
        op.flags=HHSM_SESSION_FLAG_READ_WRITE;
        if(hhsm_session_open(env.provider,&op,&env.session)!=HHSM_OK) return false;
        const uint8_t pin[]={'1','2','3','4'};
        if(hhsm_session_login(env.session,HHSM_ROLE_USER,pin,sizeof(pin))!=HHSM_OK) return false;
    }
    else
    {
        hhsm_soft_config_t cfg;
        hhsm_soft_config_init(&cfg);
        if(hhsm_soft_provider_create(env.context,&cfg,&env.provider)!=HHSM_OK) return false;
        const uint8_t so_pin[]={'S','O','P','I','N','1'};
        const uint8_t user_pin[]={'U','S','E','R','1'};
        if(hhsm_token_init(env.provider,0U,so_pin,sizeof(so_pin),"HtlsTok")!=HHSM_OK) return false;
        hhsm_session_open_params_t op;
        hhsm_session_open_params_init(&op);
        op.slot_id=0U;
        op.flags=HHSM_SESSION_FLAG_READ_WRITE;
        hhsm_session_t *so=NULL;
        if(hhsm_session_open(env.provider,&op,&so)!=HHSM_OK) return false;
        if(hhsm_session_login(so,HHSM_ROLE_SO,so_pin,sizeof(so_pin))!=HHSM_OK) return false;
        if(hhsm_user_pin_set(so,user_pin,sizeof(user_pin))!=HHSM_OK) return false;
        if(hhsm_session_logout(so)!=HHSM_OK) return false;
        if(hhsm_session_close(so)!=HHSM_OK) return false;
        if(hhsm_session_open(env.provider,&op,&env.session)!=HHSM_OK) return false;
        if(hhsm_session_login(env.session,HHSM_ROLE_USER,user_pin,sizeof(user_pin))!=HHSM_OK) return false;
    }
    return true;
}

static bool hsm_env_destroy(HsmEnv &env)
{
    bool ok=true;
    for(size_t i=0;i<env.objects.size();i++)
    {
        hhsm_object_t *obj=env.objects[i];
        if(obj!=NULL)
        {
            hhsm_error_t err=hhsm_object_destroy(obj);
            if((err!=HHSM_OK)&&(err!=HHSM_ERR_INVALID_HANDLE)) ok=false;
            if(hhsm_object_close(obj)!=HHSM_OK) ok=false;
        }
    }
    env.objects.clear();
    if(env.session!=NULL) ok=ok&&(hhsm_session_close(env.session)==HHSM_OK);
    if((env.provider!=NULL)&&(env.context!=NULL)) ok=ok&&(hhsm_context_unregister_provider(env.context,env.provider)==HHSM_OK);
    if(env.context!=NULL) hhsm_context_destroy(env.context);
    env=HsmEnv();
    return ok;
}

static bool hsm_import_pem(HsmEnv &env,const std::vector<uint8_t> &pem,hhsm_mechanism_t mechanism,
                           uint32_t usage,const hhsm_mechanism_t *allowed,size_t allowed_count,
                           const hhsm_mechanism_params_t *params,const char *label,
                           hhsm_object_t **out_object)
{
    if(out_object==NULL) return false;
    *out_object=NULL;
    std::vector<uint8_t> terminated(pem);
    terminated.push_back(0);
    hhsm_object_template_t tmpl;
    hhsm_object_template_init(&tmpl);
    tmpl.algorithm=mechanism;
    tmpl.usage=usage;
    for(size_t i=0;(i<allowed_count)&&(i<HHSM_OBJECT_MAX_MECHANISMS);i++)
    {
        tmpl.allowed_mechanisms[i]=allowed[i];
    }
    tmpl.allowed_mechanism_count=(uint32_t)allowed_count;
    snprintf(tmpl.label,sizeof(tmpl.label),"%s",label);
    tmpl.parameters=params;
    hhsm_error_t err=hx509_hsm_import_private_key_pem(env.session,terminated.data(),terminated.size()-1U,NULL,0U,&tmpl,out_object);
    if(err!=HHSM_OK)
    {
        fprintf(stderr,"hsm_import_pem(%s): err=%d\n",label,(int)err);
    }
    if(err==HHSM_OK) env.objects.push_back(*out_object);
    return err==HHSM_OK;
}

static bool hsm_import_material(HsmEnv &env,hhsm_mechanism_t mechanism,const hhsm_mechanism_params_t *params,
                                const uint8_t *material,size_t material_length,uint32_t usage,
                                const hhsm_mechanism_t *allowed,size_t allowed_count,const char *label,
                                hhsm_object_t **out_object)
{
    if(out_object==NULL) return false;
    *out_object=NULL;
    hhsm_object_template_t tmpl;
    hhsm_object_template_init(&tmpl);
    tmpl.algorithm=mechanism;
    tmpl.usage=usage;
    for(size_t i=0;(i<allowed_count)&&(i<HHSM_OBJECT_MAX_MECHANISMS);i++)
    {
        tmpl.allowed_mechanisms[i]=allowed[i];
    }
    tmpl.allowed_mechanism_count=(uint32_t)allowed_count;
    snprintf(tmpl.label,sizeof(tmpl.label),"%s",label);
    hhsm_error_t err=hx509_hsm_import_private_key_material(env.session,mechanism,params,material,material_length,&tmpl,out_object);
    if(err==HHSM_OK) env.objects.push_back(*out_object);
    return err==HHSM_OK;
}

static bool hsm_import_rsa(HsmEnv &env,const TestCert &cert,hhsm_object_t **out,const char *label="rsa")
{
    const hhsm_mechanism_t allowed[]={HHSM_MECH_RSA_PKCS1_V15,HHSM_MECH_RSA_PSS};
    return hsm_import_pem(env,cert.key_pem,HHSM_MECH_RSA_PKCS1_V15,
                          HHSM_OBJECT_USAGE_SIGN|HHSM_OBJECT_USAGE_DECRYPT,
                          allowed,sizeof(allowed)/sizeof(allowed[0]),NULL,label,out);
}

static bool hsm_import_ec(HsmEnv &env,const TestCert &cert,hhsm_object_t **out,const char *label="ec")
{
    const hhsm_mechanism_t allowed[]={HHSM_MECH_ECDSA,HHSM_MECH_ECDH};
    return hsm_import_pem(env,cert.key_pem,HHSM_MECH_ECDSA,
                          HHSM_OBJECT_USAGE_SIGN|HHSM_OBJECT_USAGE_DERIVE,
                          allowed,sizeof(allowed)/sizeof(allowed[0]),NULL,label,out);
}

static bool hsm_import_eddsa(HsmEnv &env,const TestCert &cert,hhsm_object_t **out,const char *label="eddsa")
{
    const hhsm_mechanism_t allowed[]={HHSM_MECH_EDDSA};
    return hsm_import_pem(env,cert.key_pem,HHSM_MECH_EDDSA,HHSM_OBJECT_USAGE_SIGN,
                          allowed,1,NULL,label,out);
}

static bool hsm_generate_object(HsmEnv &env,hhsm_mechanism_t mechanism,uint32_t usage,
                                const hhsm_mechanism_t *allowed,size_t allowed_count,
                                const hhsm_mechanism_params_t *params,const char *label,
                                hhsm_object_t **out_object)
{
    if((out_object==NULL)||(env.session==NULL)) return false;
    *out_object=NULL;
    hhsm_object_template_t tmpl;
    hhsm_object_template_init(&tmpl);
    tmpl.object_class=HHSM_OBJECT_CLASS_PRIVATE_KEY;
    tmpl.algorithm=mechanism;
    tmpl.usage=usage;
    for(size_t i=0;(i<allowed_count)&&(i<HHSM_OBJECT_MAX_MECHANISMS);i++)
    {
        tmpl.allowed_mechanisms[i]=allowed[i];
    }
    tmpl.allowed_mechanism_count=(uint32_t)allowed_count;
    snprintf(tmpl.label,sizeof(tmpl.label),"%s",label);
    tmpl.parameters=params;
    hhsm_error_t err=hhsm_object_generate(env.session,&tmpl,out_object);
    if(err!=HHSM_OK)
    {
        fprintf(stderr,"hsm_generate_object(%s): err=%d\n",label,(int)err);
        return false;
    }
    env.objects.push_back(*out_object);
    return true;
}

static std::vector<uint8_t> hsm_build_blob(uint8_t kind,uint16_t algorithm,
                                           const std::vector<std::pair<uint8_t,std::vector<uint8_t> > > &fields)
{
    std::vector<uint8_t> out;
    out.push_back('H');
    out.push_back('H');
    out.push_back('S');
    out.push_back('K');
    out.push_back(1U);
    out.push_back(kind);
    out.push_back((uint8_t)(algorithm&0xFFU));
    out.push_back((uint8_t)((algorithm>>8)&0xFFU));
    for(size_t i=0;i<fields.size();i++)
    {
        out.push_back(fields[i].first);
        uint32_t length=(uint32_t)fields[i].second.size();
        out.push_back((uint8_t)length);
        out.push_back((uint8_t)(length>>8));
        out.push_back((uint8_t)(length>>16));
        out.push_back((uint8_t)(length>>24));
        out.insert(out.end(),fields[i].second.begin(),fields[i].second.end());
    }
    return out;
}

static void der_append_length(std::vector<uint8_t> &out,size_t length)
{
    if(length<128U)
    {
        out.push_back((uint8_t)length);
    }
    else if(length<256U)
    {
        out.push_back(0x81U);
        out.push_back((uint8_t)length);
    }
    else if(length<65536U)
    {
        out.push_back(0x82U);
        out.push_back((uint8_t)(length>>8));
        out.push_back((uint8_t)length);
    }
    else
    {
        out.push_back(0x83U);
        out.push_back((uint8_t)(length>>16));
        out.push_back((uint8_t)(length>>8));
        out.push_back((uint8_t)length);
    }
}

static std::vector<uint8_t> der_tlv(uint8_t tag,const std::vector<uint8_t> &content)
{
    std::vector<uint8_t> out;
    out.push_back(tag);
    der_append_length(out,content.size());
    out.insert(out.end(),content.begin(),content.end());
    return out;
}

static std::vector<uint8_t> der_integer_unsigned(const std::vector<uint8_t> &value)
{
    size_t offset=0U;
    while((offset+1U<value.size())&&(value[offset]==0U))
    {
        offset++;
    }
    std::vector<uint8_t> content;
    if(offset>=value.size())
    {
        content.push_back(0U);
    }
    else
    {
        if((value[offset]&0x80U)!=0U)
        {
            content.push_back(0U);
        }
        content.insert(content.end(),value.begin()+(std::ptrdiff_t)offset,value.end());
    }
    return der_tlv(0x02U,content);
}

static bool x509_name_to_der(const X509_NAME *name,std::vector<uint8_t> &out)
{
    if(name==NULL) return false;
    int length=i2d_X509_NAME(name,NULL);
    if(length<=0) return false;
    out.resize((size_t)length);
    unsigned char *pointer=out.data();
    return i2d_X509_NAME(name,&pointer)==length;
}

static bool make_custom_leaf_cert(TestCert &leaf,TestCert &ca,const std::vector<uint8_t> &spki,
                                  long serial,const char *san)
{
    if((ca.x509==NULL)||(ca.key==NULL)||spki.empty()) return false;
    std::vector<uint8_t> issuer_name;
    if(!x509_name_to_der(X509_get_subject_name(ca.x509),issuer_name)) return false;
    X509_NAME *subject=X509_NAME_new();
    if(subject==NULL) return false;
    bool ok=(X509_NAME_add_entry_by_txt(subject,"CN",MBSTRING_ASC,
              (const unsigned char *)"localhost",-1,-1,0)==1);
    std::vector<uint8_t> subject_name;
    ok=ok&&x509_name_to_der(subject,subject_name);
    X509_NAME_free(subject);
    if(!ok) return false;
    static const uint8_t sig_alg[]={
        0x30,0x0d,0x06,0x09,0x2a,0x86,0x48,0x86,0xf7,0x0d,0x01,0x01,0x0b,0x05,0x00
    };
    static const uint8_t version[]={0xa0,0x03,0x02,0x01,0x02};
    static const uint8_t not_before[]={0x17,0x0d,'2','6','0','1','0','1','0','0','0','0','0','0','Z'};
    static const uint8_t not_after[]={0x17,0x0d,'3','6','0','1','0','1','0','0','0','0','0','0','Z'};
    std::vector<uint8_t> validity_content;
    validity_content.insert(validity_content.end(),not_before,not_before+sizeof(not_before));
    validity_content.insert(validity_content.end(),not_after,not_after+sizeof(not_after));
    std::vector<uint8_t> validity=der_tlv(0x30U,validity_content);
    std::vector<uint8_t> extensions;
    if((san!=NULL)&&(san[0]!='\0'))
    {
        size_t san_length=strlen(san);
        std::vector<uint8_t> dns;
        dns.push_back(0x82U);
        dns.push_back((uint8_t)san_length);
        dns.insert(dns.end(),(const uint8_t *)san,(const uint8_t *)san+san_length);
        std::vector<uint8_t> general_names=der_tlv(0x30U,dns);
        std::vector<uint8_t> ext_content={0x06,0x03,0x55,0x1d,0x11};
        std::vector<uint8_t> ext_octet=der_tlv(0x04U,general_names);
        ext_content.insert(ext_content.end(),ext_octet.begin(),ext_octet.end());
        std::vector<uint8_t> extension=der_tlv(0x30U,ext_content);
        std::vector<uint8_t> extensions_seq=der_tlv(0x30U,extension);
        extensions=der_tlv(0xa3U,extensions_seq);
    }
    std::vector<uint8_t> serial_vec;
    uint64_t serial_value=(uint64_t)serial;
    int shift=56;
    while((shift>0)&&((serial_value>>shift)==0U))
    {
        shift-=8;
    }
    for(int s=shift;s>=0;s-=8)
    {
        serial_vec.push_back((uint8_t)(serial_value>>s));
    }
    std::vector<uint8_t> tbs_content;
    tbs_content.insert(tbs_content.end(),version,version+sizeof(version));
    std::vector<uint8_t> serial_int=der_integer_unsigned(serial_vec);
    tbs_content.insert(tbs_content.end(),serial_int.begin(),serial_int.end());
    tbs_content.insert(tbs_content.end(),sig_alg,sig_alg+sizeof(sig_alg));
    tbs_content.insert(tbs_content.end(),issuer_name.begin(),issuer_name.end());
    tbs_content.insert(tbs_content.end(),validity.begin(),validity.end());
    tbs_content.insert(tbs_content.end(),subject_name.begin(),subject_name.end());
    tbs_content.insert(tbs_content.end(),spki.begin(),spki.end());
    tbs_content.insert(tbs_content.end(),extensions.begin(),extensions.end());
    std::vector<uint8_t> tbs=der_tlv(0x30U,tbs_content);
    EVP_MD_CTX *md_ctx=EVP_MD_CTX_new();
    if(md_ctx==NULL) return false;
    size_t sig_length=0U;
    ok=(EVP_DigestSignInit(md_ctx,NULL,EVP_sha256(),NULL,ca.key)==1)
       &&(EVP_DigestSignUpdate(md_ctx,tbs.data(),tbs.size())==1)
       &&(EVP_DigestSignFinal(md_ctx,NULL,&sig_length)==1)
       &&(sig_length>0U);
    std::vector<uint8_t> signature;
    if(ok)
    {
        signature.resize(sig_length);
        ok=(EVP_DigestSignFinal(md_ctx,signature.data(),&sig_length)==1);
        signature.resize(sig_length);
    }
    EVP_MD_CTX_free(md_ctx);
    if(!ok) return false;
    std::vector<uint8_t> bit_content;
    bit_content.push_back(0U);
    bit_content.insert(bit_content.end(),signature.begin(),signature.end());
    std::vector<uint8_t> bit_string=der_tlv(0x03U,bit_content);
    std::vector<uint8_t> cert_content;
    cert_content.insert(cert_content.end(),tbs.begin(),tbs.end());
    cert_content.insert(cert_content.end(),sig_alg,sig_alg+sizeof(sig_alg));
    cert_content.insert(cert_content.end(),bit_string.begin(),bit_string.end());
    leaf.der=der_tlv(0x30U,cert_content);
    return true;
}

static bool make_xmss_signed_leaf_cert(TestCert &leaf,TestCert &ca,const std::vector<uint8_t> &spki,
                                       long serial,const char *san)
{
    if((ca.x509==NULL)||spki.empty()) return false;
    std::vector<uint8_t> issuer_name;
    if(!x509_name_to_der(X509_get_subject_name(ca.x509),issuer_name)) return false;
    X509_NAME *subject=X509_NAME_new();
    if(subject==NULL) return false;
    bool ok=(X509_NAME_add_entry_by_txt(subject,"CN",MBSTRING_ASC,
              (const unsigned char *)"localhost",-1,-1,0)==1);
    std::vector<uint8_t> subject_name;
    ok=ok&&x509_name_to_der(subject,subject_name);
    X509_NAME_free(subject);
    if(!ok) return false;
    static const uint8_t sig_alg[]={
        0x30,0x0d,0x06,0x0b,0x2a,0x86,0x48,0x86,0xf7,0x0d,0x01,0x09,0x10,0x03,0x11
    };
    static const uint8_t version[]={0xa0,0x03,0x02,0x01,0x02};
    static const uint8_t not_before[]={0x17,0x0d,'2','6','0','1','0','1','0','0','0','0','0','0','Z'};
    static const uint8_t not_after[]={0x17,0x0d,'3','6','0','1','0','1','0','0','0','0','0','0','Z'};
    std::vector<uint8_t> validity_content;
    validity_content.insert(validity_content.end(),not_before,not_before+sizeof(not_before));
    validity_content.insert(validity_content.end(),not_after,not_after+sizeof(not_after));
    std::vector<uint8_t> validity=der_tlv(0x30U,validity_content);
    std::vector<uint8_t> extensions;
    if((san!=NULL)&&(san[0]!='\0'))
    {
        size_t san_length=strlen(san);
        std::vector<uint8_t> dns;
        dns.push_back(0x82U);
        dns.push_back((uint8_t)san_length);
        dns.insert(dns.end(),(const uint8_t *)san,(const uint8_t *)san+san_length);
        std::vector<uint8_t> general_names=der_tlv(0x30U,dns);
        std::vector<uint8_t> ext_content={0x06,0x03,0x55,0x1d,0x11};
        std::vector<uint8_t> ext_octet=der_tlv(0x04U,general_names);
        ext_content.insert(ext_content.end(),ext_octet.begin(),ext_octet.end());
        std::vector<uint8_t> extension=der_tlv(0x30U,ext_content);
        std::vector<uint8_t> extensions_seq=der_tlv(0x30U,extension);
        extensions=der_tlv(0xa3U,extensions_seq);
    }
    std::vector<uint8_t> serial_vec;
    uint64_t serial_value=(uint64_t)serial;
    int shift=56;
    while((shift>0)&&((serial_value>>shift)==0U))
    {
        shift-=8;
    }
    for(int s=shift;s>=0;s-=8)
    {
        serial_vec.push_back((uint8_t)(serial_value>>s));
    }
    std::vector<uint8_t> tbs_content;
    tbs_content.insert(tbs_content.end(),version,version+sizeof(version));
    std::vector<uint8_t> serial_int=der_integer_unsigned(serial_vec);
    tbs_content.insert(tbs_content.end(),serial_int.begin(),serial_int.end());
    tbs_content.insert(tbs_content.end(),sig_alg,sig_alg+sizeof(sig_alg));
    tbs_content.insert(tbs_content.end(),issuer_name.begin(),issuer_name.end());
    tbs_content.insert(tbs_content.end(),validity.begin(),validity.end());
    tbs_content.insert(tbs_content.end(),subject_name.begin(),subject_name.end());
    tbs_content.insert(tbs_content.end(),spki.begin(),spki.end());
    tbs_content.insert(tbs_content.end(),extensions.begin(),extensions.end());
    std::vector<uint8_t> tbs=der_tlv(0x30U,tbs_content);
    uint32_t oid=HXMSS_OID_SHA2_10_256;
    size_t public_key_size=hxmss_public_key_size(oid);
    size_t private_key_size=hxmss_private_key_size(oid);
    size_t signature_size=hxmss_signature_size(oid);
    if((public_key_size==0U)||(private_key_size==0U)||(signature_size==0U)) return false;
    std::vector<uint8_t> public_key(public_key_size,0U);
    std::vector<uint8_t> private_key(private_key_size,0U);
    if(!hxmss_keypair(oid,public_key.data(),public_key.size(),private_key.data(),private_key.size()))
    {
        return false;
    }
    std::vector<uint8_t> signature(signature_size,0U);
    ok=hxmss_sign(signature.data(),signature.size(),tbs.data(),tbs.size(),
                  private_key.data(),private_key.size());
    if(!ok) return false;
    std::vector<uint8_t> bit_content(1U,0U);
    bit_content.insert(bit_content.end(),signature.begin(),signature.end());
    std::vector<uint8_t> bit_string=der_tlv(0x03U,bit_content);
    std::vector<uint8_t> cert_content;
    cert_content.insert(cert_content.end(),tbs.begin(),tbs.end());
    cert_content.insert(cert_content.end(),sig_alg,sig_alg+sizeof(sig_alg));
    cert_content.insert(cert_content.end(),bit_string.begin(),bit_string.end());
    leaf.der=der_tlv(0x30U,cert_content);
    return true;
}

static bool make_dh_spki(const std::vector<uint8_t> &p,const std::vector<uint8_t> &g,
                         const std::vector<uint8_t> &y,std::vector<uint8_t> &spki)
{
    static const uint8_t dh_oid[]={0x06,0x07,0x2a,0x86,0x48,0xce,0x3e,0x02,0x01};
    std::vector<uint8_t> params_content;
    std::vector<uint8_t> p_int=der_integer_unsigned(p);
    std::vector<uint8_t> g_int=der_integer_unsigned(g);
    params_content.insert(params_content.end(),p_int.begin(),p_int.end());
    params_content.insert(params_content.end(),g_int.begin(),g_int.end());
    std::vector<uint8_t> params=der_tlv(0x30U,params_content);
    std::vector<uint8_t> alg_content(dh_oid,dh_oid+sizeof(dh_oid));
    alg_content.insert(alg_content.end(),params.begin(),params.end());
    std::vector<uint8_t> algorithm=der_tlv(0x30U,alg_content);
    std::vector<uint8_t> y_int=der_integer_unsigned(y);
    std::vector<uint8_t> bit_content;
    bit_content.push_back(0U);
    bit_content.insert(bit_content.end(),y_int.begin(),y_int.end());
    std::vector<uint8_t> bit_string=der_tlv(0x03U,bit_content);
    std::vector<uint8_t> spki_content;
    spki_content.insert(spki_content.end(),algorithm.begin(),algorithm.end());
    spki_content.insert(spki_content.end(),bit_string.begin(),bit_string.end());
    spki=der_tlv(0x30U,spki_content);
    return true;
}

static bool hsm_blob_field(const std::vector<uint8_t> &blob,uint8_t tag,std::vector<uint8_t> &value)
{
    value.clear();
    if((blob.size()<8U)||(blob[0]!='H')||(blob[1]!='H')||(blob[2]!='S')||(blob[3]!='K')||(blob[4]!=1U))
    {
        return false;
    }
    size_t offset=8U;
    while(offset<blob.size())
    {
        if((blob.size()-offset)<5U) return false;
        uint8_t field_tag=blob[offset];
        uint32_t length=(uint32_t)blob[offset+1U]|((uint32_t)blob[offset+2U]<<8)
                       |((uint32_t)blob[offset+3U]<<16)|((uint32_t)blob[offset+4U]<<24);
        offset+=5U;
        if(((size_t)length>blob.size()-offset)) return false;
        if(field_tag==tag)
        {
            value.assign(blob.begin()+(std::ptrdiff_t)offset,blob.begin()+(std::ptrdiff_t)(offset+length));
            return true;
        }
        offset+=length;
    }
    return false;
}

struct MemoryLink
{
    std::vector<uint8_t> a_to_b;
    std::vector<uint8_t> b_to_a;
    bool block_client_write=false;
    bool block_server_write=false;
    size_t block_server_count=0;
    bool tamper_client_key_exchange=false;
    bool tamper_applied=false;
};

struct MemoryEndpoint
{
    MemoryLink *link=NULL;
    bool client=false;
};

static int memory_read(htls_net_t *net,uint8_t *buffer,size_t length)
{
    MemoryEndpoint *ep=(MemoryEndpoint *)htls_net_get_user(net);
    if((ep==NULL)||(ep->link==NULL)) return -1;
    std::vector<uint8_t> &q=ep->client?ep->link->b_to_a:ep->link->a_to_b;
    if(q.empty()) return 0;
    size_t n=length<q.size()?length:q.size();
    if(n>13) n=13;
    memcpy(buffer,q.data(),n);
    q.erase(q.begin(),q.begin()+(std::ptrdiff_t)n);
    return (int)n;
}

static int memory_write(htls_net_t *net,const uint8_t *buffer,size_t length)
{
    MemoryEndpoint *ep=(MemoryEndpoint *)htls_net_get_user(net);
    if((ep==NULL)||(ep->link==NULL)) return -1;
    MemoryLink *link=ep->link;
    if(ep->client && link->block_client_write) return 0;
    if(!ep->client)
    {
        if(link->block_server_write) return 0;
        if(link->block_server_count>0)
        {
            link->block_server_count--;
            return 0;
        }
    }
    std::vector<uint8_t> &q=ep->client?link->a_to_b:link->b_to_a;
    if(q.size()>200000) return 0;
    size_t n=length<19?length:19;
    if(ep->client && link->tamper_client_key_exchange && !link->tamper_applied
            && (n>=12) && (buffer[0]==22) && (buffer[5]==16))
    {
        std::vector<uint8_t> modified(buffer,buffer+n);
        modified[11]^=0x01;
        q.insert(q.end(),modified.begin(),modified.end());
        link->tamper_applied=true;
        return (int)n;
    }
    q.insert(q.end(),buffer,buffer+n);
    return (int)n;
}

struct ConfigOptions
{
    uint16_t min_version=HTLS_VERSION_TLS12;
    uint16_t max_version=HTLS_VERSION_TLS12;
    uint16_t cipher=HTLS_CIPHER_ECDHE_RSA_AES128_GCM_SHA256;
    bool server_hsm=true;
    bool include_software_with_hsm=false;
    bool client_hsm=false;
    bool require_client_cert=false;
    bool post_handshake_auth=false;
    bool nonblocking=false;
    bool server_set_gost_curve=false;
    bool client_set_gost_curve=false;
    htls_gost_curve_t gost_curve=HTLS_GOST_CURVE_GC256A;
    const TestCert *server_cert=NULL;
    const TestCert *client_cert=NULL;
    const TestCert *trust_anchor=NULL;
    const TestCert *client_trust_anchor=NULL;
    const hx509_hsm_key_binding_t *server_binding=NULL;
    const hx509_hsm_key_binding_t *client_binding=NULL;
    htls_hsm_stateful_algorithm_t server_stateful=HTLS_HSM_STATEFUL_NONE;
    htls_hsm_stateful_algorithm_t client_stateful=HTLS_HSM_STATEFUL_NONE;
    const htls_certificate_store_t *store=NULL;
    const char *server_name="localhost";
    const uint16_t *client_sig_algs=NULL;
    size_t client_sig_alg_count=0;
    const uint16_t *client_cert_sig_algs=NULL;
    size_t client_cert_sig_alg_count=0;
    htls_verify_callback_t verify_callback=NULL;
    void *verify_usr=NULL;
    bool tamper_client_key_exchange=false;
    bool dtls=false;
    htls_verify_mode_t verify_mode=HTLS_VERIFY_PEER;
#if HTLS_ENABLE_OPS_HOOKS
    const htls_ops_hooks_t *ops_hooks=NULL;
#endif
};

static bool config_init_server(htls_tls_config_t &config,const ConfigOptions &opt)
{
    htls_tls_config_init(&config,HTLS_ROLE_SERVER,HTLS_TLS_PROFILE_FULL);
    config.min_version=opt.min_version;
    config.max_version=opt.max_version;
    config.single_cipher_suite=opt.cipher;
    config.certificate=opt.server_cert?opt.server_cert->der.data():NULL;
    config.certificate_length=opt.server_cert?opt.server_cert->der.size():0;
    config.certificate_store=opt.store;
    htls_tls_config_set_encrypt_then_mac(&config,HTLS_ETM_REQUIRE);
    if(opt.server_set_gost_curve)
    {
        config.gost_curve=opt.gost_curve;
    }
    if(opt.post_handshake_auth)
    {
        config.flags.post_handshake_auth=true;
    }
    if(opt.nonblocking)
    {
        config.flags.nonblocking=true;
    }
    if(opt.server_binding!=NULL)
    {
        htls_tls_config_set_hsm_key_binding(&config,opt.server_binding);
        if(opt.server_stateful!=HTLS_HSM_STATEFUL_NONE)
        {
            htls_tls_config_set_hsm_stateful_signature(&config,opt.server_stateful);
        }
    }
#if HTLS_ENABLE_OPS_HOOKS
    if(opt.ops_hooks!=NULL)
    {
        htls_tls_config_set_ops_hooks(&config,opt.ops_hooks);
    }
#endif
    if(((opt.server_binding==NULL)||opt.include_software_with_hsm)
            && opt.server_hsm && opt.server_cert!=NULL)
    {
        if(opt.server_cert->rsa_n.size()>0)
        {
            config.rsa_n=opt.server_cert->rsa_n.data();
            config.rsa_n_length=opt.server_cert->rsa_n.size();
            config.rsa_e=opt.server_cert->rsa_e.data();
            config.rsa_e_length=opt.server_cert->rsa_e.size();
            config.rsa_d=opt.server_cert->rsa_d.data();
            config.rsa_d_length=opt.server_cert->rsa_d.size();
            config.rsa_p=opt.server_cert->rsa_p.data();
            config.rsa_p_length=opt.server_cert->rsa_p.size();
            config.rsa_q=opt.server_cert->rsa_q.data();
            config.rsa_q_length=opt.server_cert->rsa_q.size();
            config.rsa_dp=opt.server_cert->rsa_dp.data();
            config.rsa_dp_length=opt.server_cert->rsa_dp.size();
            config.rsa_dq=opt.server_cert->rsa_dq.data();
            config.rsa_dq_length=opt.server_cert->rsa_dq.size();
            config.rsa_qinv=opt.server_cert->rsa_qinv.data();
            config.rsa_qinv_length=opt.server_cert->rsa_qinv.size();
        }
        else if(opt.server_cert->ec_private_key.size()>0)
        {
            config.ec_curve=opt.server_cert->ec_curve;
            config.ec_private_key=opt.server_cert->ec_private_key.data();
            config.ec_private_key_length=opt.server_cert->ec_private_key.size();
        }
        else if(opt.server_cert->eddsa_private_key.size()>0)
        {
            config.eddsa_algorithm=opt.server_cert->ed448?HTLS_EDDSA_ED448:HTLS_EDDSA_ED25519;
            config.eddsa_private_key=opt.server_cert->eddsa_private_key.data();
            config.eddsa_private_key_length=opt.server_cert->eddsa_private_key.size();
        }
    }
    return true;
}

static bool config_init_client(htls_tls_config_t &config,const ConfigOptions &opt)
{
    htls_tls_config_init(&config,HTLS_ROLE_CLIENT,HTLS_TLS_PROFILE_FULL);
    config.min_version=opt.min_version;
    config.max_version=opt.max_version;
    config.single_cipher_suite=opt.cipher;
    config.server_name=opt.server_name;
    config.verify_mode=HTLS_VERIFY_PEER;
    if(opt.trust_anchor!=NULL)
    {
        config.trust_anchor=opt.trust_anchor->der.data();
        config.trust_anchor_length=opt.trust_anchor->der.size();
    }
    config.verify_mode=opt.verify_mode;
    htls_tls_config_set_encrypt_then_mac(&config,HTLS_ETM_REQUIRE);
    if(opt.client_set_gost_curve)
    {
        config.gost_curve=opt.gost_curve;
    }
    if(opt.post_handshake_auth)
    {
        config.flags.post_handshake_auth=true;
    }
    if(opt.nonblocking)
    {
        config.flags.nonblocking=true;
    }
    if(opt.client_stateful!=HTLS_HSM_STATEFUL_NONE)
    {
        htls_tls_config_set_hsm_stateful_signature(&config,opt.client_stateful);
    }
    if(opt.client_cert && opt.client_binding!=NULL)
    {
        config.certificate=opt.client_cert->der.data();
        config.certificate_length=opt.client_cert->der.size();
        htls_tls_config_set_hsm_key_binding(&config,opt.client_binding);
        if(opt.client_stateful!=HTLS_HSM_STATEFUL_NONE)
        {
            htls_tls_config_set_hsm_stateful_signature(&config,opt.client_stateful);
        }
    }
    else if(opt.client_cert && !opt.client_hsm)
    {
        config.certificate=opt.client_cert->der.data();
        config.certificate_length=opt.client_cert->der.size();
        if(opt.client_cert->rsa_n.size()>0)
        {
            config.rsa_n=opt.client_cert->rsa_n.data();
            config.rsa_n_length=opt.client_cert->rsa_n.size();
            config.rsa_e=opt.client_cert->rsa_e.data();
            config.rsa_e_length=opt.client_cert->rsa_e.size();
            config.rsa_d=opt.client_cert->rsa_d.data();
            config.rsa_d_length=opt.client_cert->rsa_d.size();
            config.rsa_p=opt.client_cert->rsa_p.data();
            config.rsa_p_length=opt.client_cert->rsa_p.size();
            config.rsa_q=opt.client_cert->rsa_q.data();
            config.rsa_q_length=opt.client_cert->rsa_q.size();
            config.rsa_dp=opt.client_cert->rsa_dp.data();
            config.rsa_dp_length=opt.client_cert->rsa_dp.size();
            config.rsa_dq=opt.client_cert->rsa_dq.data();
            config.rsa_dq_length=opt.client_cert->rsa_dq.size();
            config.rsa_qinv=opt.client_cert->rsa_qinv.data();
            config.rsa_qinv_length=opt.client_cert->rsa_qinv.size();
        }
        else if(opt.client_cert->ec_private_key.size()>0)
        {
            config.ec_curve=opt.client_cert->ec_curve;
            config.ec_private_key=opt.client_cert->ec_private_key.data();
            config.ec_private_key_length=opt.client_cert->ec_private_key.size();
        }
    }
    if(opt.client_sig_algs!=NULL)
    {
        config.signature_algorithms=opt.client_sig_algs;
        config.signature_algorithm_count=opt.client_sig_alg_count;
    }
    if(opt.client_cert_sig_algs!=NULL)
    {
        config.certificate_signature_algorithms=opt.client_cert_sig_algs;
        config.certificate_signature_algorithm_count=opt.client_cert_sig_alg_count;
    }
    if(opt.verify_callback!=NULL)
    {
        htls_tls_config_set_verify_callback(&config,opt.verify_callback,opt.verify_usr);
    }
#if HTLS_ENABLE_OPS_HOOKS
    if(opt.ops_hooks!=NULL)
    {
        htls_tls_config_set_ops_hooks(&config,opt.ops_hooks);
    }
#endif
    return true;
}

static bool pair_drive(htls_context_t *client,htls_context_t *server,bool &client_done,bool &server_done)
{
    htls_result_t rc=htls_connect(client);
    if(rc==HTLS_OK) client_done=true;
    else if((rc!=HTLS_WANT_READ)&&(rc!=HTLS_WANT_WRITE)) return false;
    htls_result_t rs=htls_connect(server);
    if(rs==HTLS_OK) server_done=true;
    else if((rs!=HTLS_WANT_READ)&&(rs!=HTLS_WANT_WRITE)) return false;
    return true;
}

static bool run_pair_handshake(const ConfigOptions &opt)
{
    htls_tls_config_t client_config;
    htls_tls_config_t server_config;
    config_init_client(client_config,opt);
    config_init_server(server_config,opt);
    htls_certificate_t client_anchor;
    memset(&client_anchor,0,sizeof(client_anchor));
    if((opt.client_cert!=NULL)&&(opt.client_trust_anchor!=NULL))
    {
        client_anchor.der=opt.client_trust_anchor->der.data();
        client_anchor.length=opt.client_trust_anchor->der.size();
        htls_tls_config_set_client_auth(&server_config,opt.require_client_cert,opt.require_client_cert,&client_anchor,1);
    }
    MemoryLink link;
    link.tamper_client_key_exchange=opt.tamper_client_key_exchange;
    MemoryEndpoint cep{&link,true};
    MemoryEndpoint sep{&link,false};
    htls_tls_config_set_io(&client_config,memory_read,memory_write,&cep);
    htls_tls_config_set_io(&server_config,memory_read,memory_write,&sep);
    if(!htls_tls_config_check(&client_config))
    {
        fprintf(stderr,"client config check failed\n");
        return false;
    }
    if(!htls_tls_config_check(&server_config))
    {
        fprintf(stderr,"server config check failed\n");
        return false;
    }
    htls_context_t *client=htls_context_create(&client_config);
    htls_context_t *server=htls_context_create(&server_config);
    bool ok=(client!=NULL)&&(server!=NULL);
    bool cd=false,sd=false;
    for(int i=0;(i<200000)&&ok&&!(cd&&sd);i++)
    {
        if(!pair_drive(client,server,cd,sd))
        {
            ok=false;
        }
        if(!ok)
        {
            fprintf(stderr,"handshake failed client err=%d(%s) hsm=%d server err=%d(%s) hsm=%d\n",
                    (int)htls_get_error(client),htls_error_string(htls_get_error(client)),(int)htls_get_hsm_error(client),
                    (int)htls_get_error(server),htls_error_string(htls_get_error(server)),(int)htls_get_hsm_error(server));
        }
    }
    if(ok)
    {
        uint8_t buffer[8];
        size_t written=0,read_length=0;
        ok=(htls_write(client,(const uint8_t *)"hsm",3,&written)==HTLS_OK)&&(written==3);
        for(int i=0;(i<1000)&&ok&&(read_length<3);i++)
        {
            htls_result_t r=htls_read(server,buffer+read_length,sizeof(buffer)-read_length,&read_length);
            if((r!=HTLS_OK)&&(r!=HTLS_WANT_READ)&&(r!=HTLS_WANT_WRITE))
            {
                ok=false;
            }
        }
        ok=ok&&(read_length==3)&&(memcmp(buffer,"hsm",3)==0);
        if(!ok)
        {
            fprintf(stderr,"application data check failed read_length=%zu client err=%d hsm=%d server err=%d hsm=%d\n",
                    read_length,(int)htls_get_error(client),(int)htls_get_hsm_error(client),
                    (int)htls_get_error(server),(int)htls_get_hsm_error(server));
        }
    }
    if(opt.post_handshake_auth && ok)
    {
        bool requested=false;
        for(int i=0;(i<20000)&&ok&&!htls_is_post_handshake_auth_complete(server);i++)
        {
            if(!requested)
            {
                if(htls_get_version(server)!=HTLS_VERSION_TLS13)
                {
                    ok=false;
                    break;
                }
                if(!htls_request_post_handshake_auth(server))
                {
                    ok=false;
                    break;
                }
                requested=true;
            }
            uint8_t dummy[1];
            size_t read_length=0;
            htls_result_t rc=htls_read(client,dummy,sizeof(dummy),&read_length);
            if((rc!=HTLS_OK)&&(rc!=HTLS_WANT_READ)&&(rc!=HTLS_WANT_WRITE))
            {
                ok=false;
                break;
            }
            htls_result_t rs=htls_read(server,dummy,sizeof(dummy),&read_length);
            if((rs!=HTLS_OK)&&(rs!=HTLS_WANT_READ)&&(rs!=HTLS_WANT_WRITE))
            {
                ok=false;
                break;
            }
        }
        ok=ok&&requested&&htls_is_post_handshake_auth_complete(server);
        if(!ok)
        {
            fprintf(stderr,"pha failed client err=%d hsm=%d server err=%d hsm=%d\n",
                    (int)htls_get_error(client),(int)htls_get_hsm_error(client),
                    (int)htls_get_error(server),(int)htls_get_hsm_error(server));
        }
    }
    if(client!=NULL) htls_context_free(client);
    if(server!=NULL) htls_context_free(server);
    return ok;
}

static bool run_pair_expect_fail(const ConfigOptions &opt,htls_error_t expected_server_error,
                                 hhsm_error_t expected_hsm_error)
{
    htls_tls_config_t client_config;
    htls_tls_config_t server_config;
    config_init_client(client_config,opt);
    config_init_server(server_config,opt);
    htls_certificate_t client_anchor;
    memset(&client_anchor,0,sizeof(client_anchor));
    if((opt.client_cert!=NULL)&&(opt.client_trust_anchor!=NULL))
    {
        client_anchor.der=opt.client_trust_anchor->der.data();
        client_anchor.length=opt.client_trust_anchor->der.size();
        htls_tls_config_set_client_auth(&server_config,opt.require_client_cert,opt.require_client_cert,&client_anchor,1);
    }
    MemoryLink link;
    MemoryEndpoint cep{&link,true};
    MemoryEndpoint sep{&link,false};
    htls_tls_config_set_io(&client_config,memory_read,memory_write,&cep);
    htls_tls_config_set_io(&server_config,memory_read,memory_write,&sep);
    if(!htls_tls_config_check(&client_config)) return false;
    if(!htls_tls_config_check(&server_config)) return false;
    htls_context_t *client=htls_context_create(&client_config);
    htls_context_t *server=htls_context_create(&server_config);
    bool ok=(client!=NULL)&&(server!=NULL);
    bool failed=false;
    for(int i=0;(i<20000)&&ok;i++)
    {
        htls_result_t rc=htls_connect(client);
        if(rc==HTLS_OK)
        {
            ok=false;
            break;
        }
        if(rc==HTLS_ERROR)
        {
            failed=true;
            break;
        }
        htls_result_t rs=htls_connect(server);
        if(rs==HTLS_OK)
        {
            ok=false;
            break;
        }
        if(rs==HTLS_ERROR)
        {
            failed=true;
            break;
        }
    }
    if(ok&&failed)
    {
        /* 优先检查失败方错误与HSM错误码；可能任一端先检测到失败。 */
        htls_error_t ce=htls_get_error(client);
        htls_error_t se=htls_get_error(server);
        hhsm_error_t ch=htls_get_hsm_error(client);
        hhsm_error_t sh=htls_get_hsm_error(server);
        bool hsm_ok=((ch==expected_hsm_error)||(sh==expected_hsm_error)||(expected_hsm_error==HHSM_OK));
        bool server_ok=(se==expected_server_error);
        bool client_ok=(ce!=HTLS_ERROR_NONE)&&(se==expected_server_error);
        ok=ok && (server_ok||client_ok) && hsm_ok;
        if(!ok)
        {
            fprintf(stderr,"unexpected failure: client err=%d hsm=%d server err=%d hsm=%d\n",
                    (int)ce,(int)ch,(int)se,(int)sh);
        }
    }
    else
    {
        ok=false;
    }
    if(client!=NULL) htls_context_free(client);
    if(server!=NULL) htls_context_free(server);
    return ok;
}

struct TamperResult
{
    bool server_failed=false;
    bool tamper_applied=false;
    htls_error_t server_error=HTLS_ERROR_NONE;
    hhsm_error_t server_hsm_error=HHSM_OK;
    bool has_hsm_error_history=false;
    bool alert_valid=false;
    uint8_t alert_level=0;
    uint8_t alert_description=0;
};

static bool run_pair_tampered_rsa_key_exchange(const ConfigOptions &opt,TamperResult &result)
{
    htls_tls_config_t client_config;
    htls_tls_config_t server_config;
    config_init_client(client_config,opt);
    config_init_server(server_config,opt);
    MemoryLink link;
    link.tamper_client_key_exchange=true;
    MemoryEndpoint cep{&link,true};
    MemoryEndpoint sep{&link,false};
    htls_tls_config_set_io(&client_config,memory_read,memory_write,&cep);
    htls_tls_config_set_io(&server_config,memory_read,memory_write,&sep);
    if(!htls_tls_config_check(&client_config)||!htls_tls_config_check(&server_config))
    {
        return false;
    }
    htls_context_t *client=htls_context_create(&client_config);
    htls_context_t *server=htls_context_create(&server_config);
    bool ok=(client!=NULL)&&(server!=NULL);
    bool client_failed=false;
    for(int i=0;(i<200000)&&ok&&!result.server_failed;i++)
    {
        if(!client_failed)
        {
            htls_result_t rc=htls_connect(client);
            if(rc==HTLS_ERROR) client_failed=true;
            else if(rc==HTLS_OK) client_failed=true;
        }
        htls_result_t rs=htls_connect(server);
        if(rs==HTLS_ERROR) result.server_failed=true;
        else if(rs==HTLS_OK) break;
    }
    if(client!=NULL) htls_context_free(client);
    if(server!=NULL)
    {
        result.tamper_applied=link.tamper_applied;
        result.server_error=htls_get_error(server);
        result.server_hsm_error=htls_get_hsm_error(server);
        result.alert_valid=htls_internal_test_last_alert(server,&result.alert_level,&result.alert_description);
        htls_error_t history[HTLS_ERROR_QUEUE_CAPACITY];
        size_t count=htls_get_error_history(server,history,HTLS_ERROR_QUEUE_CAPACITY);
        for(size_t i=0;i<count;i++)
        {
            if(history[i]==HTLS_ERROR_HSM) result.has_hsm_error_history=true;
        }
        htls_context_free(server);
    }
    return ok;
}

struct DtlsLink
{
    std::vector<std::vector<uint8_t> > a_to_b;
    std::vector<std::vector<uint8_t> > b_to_a;
    bool tamper_client_key_exchange=false;
    bool tamper_applied=false;
};

struct DtlsEndpoint
{
    DtlsLink *link=NULL;
    bool client=false;
};

static int dtls_memory_read(htls_net_t *net,uint8_t *buffer,size_t length)
{
    DtlsEndpoint *ep=(DtlsEndpoint *)htls_net_get_user(net);
    if((ep==NULL)||(ep->link==NULL)) return -1;
    std::vector<std::vector<uint8_t> > &q=ep->client?ep->link->b_to_a:ep->link->a_to_b;
    if(q.empty()) return 0;
    std::vector<uint8_t> &packet=q.front();
    if(packet.size()>length) return -1;
    if(!packet.empty()) memcpy(buffer,packet.data(),packet.size());
    int n=(int)packet.size();
    q.erase(q.begin());
    return n;
}

static int dtls_memory_write(htls_net_t *net,const uint8_t *buffer,size_t length)
{
    DtlsEndpoint *ep=(DtlsEndpoint *)htls_net_get_user(net);
    if((ep==NULL)||(ep->link==NULL)) return -1;
    std::vector<std::vector<uint8_t> > &q=ep->client?ep->link->a_to_b:ep->link->b_to_a;
    if(q.size()>2000U) return 0;
    if(ep->client && ep->link->tamper_client_key_exchange && !ep->link->tamper_applied
            && (length>=28) && (buffer[0]==22) && (buffer[13]==16))
    {
        std::vector<uint8_t> modified(buffer,buffer+length);
        modified[27]^=0x01;
        q.push_back(modified);
        ep->link->tamper_applied=true;
        return (int)length;
    }
    q.push_back(std::vector<uint8_t>(buffer,buffer+length));
    return (int)length;
}

static bool run_dtls_pair(const ConfigOptions &opt,bool dtls13)
{
    htls_dtls_config_t client_config;
    htls_dtls_config_t server_config;
    htls_dtls_config_init(&client_config,HTLS_ROLE_CLIENT,HTLS_TLS_PROFILE_DEFAULT);
    htls_dtls_config_init(&server_config,HTLS_ROLE_SERVER,HTLS_TLS_PROFILE_DEFAULT);
    config_init_client(client_config.tls,opt);
    config_init_server(server_config.tls,opt);
    if(dtls13)
    {
        client_config.tls.min_version=HTLS_VERSION_TLS13;
        client_config.tls.max_version=HTLS_VERSION_TLS13;
        server_config.tls.min_version=HTLS_VERSION_TLS13;
        server_config.tls.max_version=HTLS_VERSION_TLS13;
        htls_dtls_config_set_version(&client_config,HTLS_DTLS_VERSION_1_3);
        htls_dtls_config_set_version(&server_config,HTLS_DTLS_VERSION_1_3);
    }
    else
    {
        client_config.tls.min_version=HTLS_VERSION_TLS12;
        client_config.tls.max_version=HTLS_VERSION_TLS12;
        server_config.tls.min_version=HTLS_VERSION_TLS12;
        server_config.tls.max_version=HTLS_VERSION_TLS12;
        htls_dtls_config_set_version(&client_config,HTLS_DTLS_VERSION_1_2);
        htls_dtls_config_set_version(&server_config,HTLS_DTLS_VERSION_1_2);
    }
    htls_certificate_t client_anchor;
    memset(&client_anchor,0,sizeof(client_anchor));
    if((opt.client_cert!=NULL)&&(opt.client_trust_anchor!=NULL))
    {
        client_anchor.der=opt.client_trust_anchor->der.data();
        client_anchor.length=opt.client_trust_anchor->der.size();
        htls_tls_config_set_client_auth(&server_config.tls,opt.require_client_cert,
                                        opt.require_client_cert,&client_anchor,1);
    }
    if(opt.server_binding!=NULL)
    {
        htls_dtls_config_set_hsm_binding(&server_config,opt.server_binding,opt.server_stateful);
    }
    if(opt.client_binding!=NULL)
    {
        htls_dtls_config_set_hsm_binding(&client_config,opt.client_binding,opt.client_stateful);
    }
    DtlsLink link;
    DtlsEndpoint cep{&link,true};
    DtlsEndpoint sep{&link,false};
    client_config.tls.net.read_callback=dtls_memory_read;
    client_config.tls.net.write_callback=dtls_memory_write;
    client_config.tls.net.user=&cep;
    server_config.tls.net.read_callback=dtls_memory_read;
    server_config.tls.net.write_callback=dtls_memory_write;
    server_config.tls.net.user=&sep;
    htls_dtls_config_set_retransmit(&client_config,20,20);
    htls_dtls_config_set_retransmit(&server_config,20,20);
    if(!htls_dtls_config_check(&client_config)||!htls_dtls_config_check(&server_config))
    {
        fprintf(stderr,"dtls config check failed\n");
        return false;
    }
    htls_dtls_context_t *client=htls_dtls_context_create(&client_config);
    htls_dtls_context_t *server=htls_dtls_context_create(&server_config);
    bool ok=(client!=NULL)&&(server!=NULL);
    bool cd=false,sd=false;
    for(int i=0;(i<200000)&&ok&&!(cd&&sd);i++)
    {
        htls_result_t rc=htls_dtls_connect(client);
        if(rc==HTLS_OK) cd=true;
        else if((rc!=HTLS_WANT_READ)&&(rc!=HTLS_WANT_WRITE)) ok=false;
        htls_result_t rs=htls_dtls_connect(server);
        if(rs==HTLS_OK) sd=true;
        else if((rs!=HTLS_WANT_READ)&&(rs!=HTLS_WANT_WRITE)) ok=false;
        if(!ok)
        {
            fprintf(stderr,"dtls handshake failed client err=%d hsm=%d server err=%d hsm=%d\n",
                    (int)htls_get_error(htls_dtls_get_tls_context(client)),(int)htls_dtls_get_hsm_error(client),
                    (int)htls_get_error(htls_dtls_get_tls_context(server)),(int)htls_dtls_get_hsm_error(server));
        }
        if(ok&&(cd!=sd))
        {
            if(htls_dtls_check_timers(client)==HTLS_ERROR) ok=false;
            if(htls_dtls_check_timers(server)==HTLS_ERROR) ok=false;
        }
        if(ok&&!(cd&&sd)) std::this_thread::sleep_for(std::chrono::microseconds(50));
    }
    if(ok)
    {
        uint8_t buffer[8];
        size_t written=0,read_length=0;
        ok=(htls_dtls_write(client,(const uint8_t *)"dtls",4,&written)==HTLS_OK)&&(written==4);
        for(int i=0;(i<20000)&&ok&&(read_length<4);i++)
        {
            size_t current=0;
            htls_result_t r=htls_dtls_read(server,buffer+read_length,sizeof(buffer)-read_length,&current);
            read_length+=current;
            if((r!=HTLS_OK)&&(r!=HTLS_WANT_READ)&&(r!=HTLS_WANT_WRITE)) ok=false;
            if(read_length<4) std::this_thread::sleep_for(std::chrono::microseconds(50));
        }
        ok=ok&&(read_length==4)&&(memcmp(buffer,"dtls",4)==0);
    }
    if(client!=NULL) htls_dtls_context_free(client);
    if(server!=NULL) htls_dtls_context_free(server);
    return ok&&cd&&sd;
}

static bool run_dtls_tampered_rsa_key_exchange(const ConfigOptions &opt,TamperResult &result)
{
    htls_dtls_config_t client_config;
    htls_dtls_config_t server_config;
    htls_dtls_config_init(&client_config,HTLS_ROLE_CLIENT,HTLS_TLS_PROFILE_DEFAULT);
    htls_dtls_config_init(&server_config,HTLS_ROLE_SERVER,HTLS_TLS_PROFILE_DEFAULT);
    config_init_client(client_config.tls,opt);
    config_init_server(server_config.tls,opt);
    client_config.tls.min_version=HTLS_VERSION_TLS12;
    client_config.tls.max_version=HTLS_VERSION_TLS12;
    server_config.tls.min_version=HTLS_VERSION_TLS12;
    server_config.tls.max_version=HTLS_VERSION_TLS12;
    htls_dtls_config_set_version(&client_config,HTLS_DTLS_VERSION_1_2);
    htls_dtls_config_set_version(&server_config,HTLS_DTLS_VERSION_1_2);
    if(opt.server_binding!=NULL)
    {
        htls_dtls_config_set_hsm_binding(&server_config,opt.server_binding,opt.server_stateful);
    }
    DtlsLink link;
    link.tamper_client_key_exchange=true;
    DtlsEndpoint cep{&link,true};
    DtlsEndpoint sep{&link,false};
    client_config.tls.net.read_callback=dtls_memory_read;
    client_config.tls.net.write_callback=dtls_memory_write;
    client_config.tls.net.user=&cep;
    server_config.tls.net.read_callback=dtls_memory_read;
    server_config.tls.net.write_callback=dtls_memory_write;
    server_config.tls.net.user=&sep;
    htls_dtls_config_set_retransmit(&client_config,10,3);
    htls_dtls_config_set_retransmit(&server_config,10,3);
    if(!htls_dtls_config_check(&client_config)||!htls_dtls_config_check(&server_config))
    {
        return false;
    }
    htls_dtls_context_t *client=htls_dtls_context_create(&client_config);
    htls_dtls_context_t *server=htls_dtls_context_create(&server_config);
    bool ok=(client!=NULL)&&(server!=NULL);
    bool client_failed=false;
    std::chrono::steady_clock::time_point deadline=std::chrono::steady_clock::now()+std::chrono::seconds(2);
    for(int i=0;(i<200000)&&ok&&!result.server_failed
            &&(std::chrono::steady_clock::now()<deadline);i++)
    {
        if(!client_failed)
        {
            htls_result_t rc=htls_dtls_connect(client);
            if((rc==HTLS_ERROR)||(rc==HTLS_OK)) client_failed=true;
        }
        htls_result_t rs=htls_dtls_connect(server);
        if(rs==HTLS_ERROR) result.server_failed=true;
        else if(rs==HTLS_OK) break;
        if(!result.server_failed)
        {
            (void)htls_dtls_check_timers(client);
            (void)htls_dtls_check_timers(server);
        }
        std::this_thread::sleep_for(std::chrono::microseconds(50));
    }
    if(server!=NULL)
    {
        htls_context_t *tls=htls_dtls_get_tls_context(server);
        result.tamper_applied=link.tamper_applied;
        result.server_error=htls_get_error(tls);
        result.server_hsm_error=htls_dtls_get_hsm_error(server);
        result.alert_valid=htls_internal_test_last_alert(tls,&result.alert_level,&result.alert_description);
        htls_error_t history[HTLS_ERROR_QUEUE_CAPACITY];
        size_t count=htls_get_error_history(tls,history,HTLS_ERROR_QUEUE_CAPACITY);
        for(size_t i=0;i<count;i++)
        {
            if(history[i]==HTLS_ERROR_HSM) result.has_hsm_error_history=true;
        }
    }
    if(client!=NULL) htls_dtls_context_free(client);
    if(server!=NULL) htls_dtls_context_free(server);
    return ok;
}

struct QuicLink
{
    std::vector<std::vector<uint8_t> > a_to_b;
    std::vector<std::vector<uint8_t> > b_to_a;
};

struct QuicEndpoint
{
    QuicLink *link=NULL;
    bool client=false;
};

static int quic_memory_read(htls_net_t *net,uint8_t *buffer,size_t length)
{
    QuicEndpoint *ep=(QuicEndpoint *)htls_net_get_user(net);
    if((ep==NULL)||(ep->link==NULL)) return -1;
    std::vector<std::vector<uint8_t> > &q=ep->client?ep->link->b_to_a:ep->link->a_to_b;
    if(q.empty()) return 0;
    std::vector<uint8_t> &packet=q.front();
    if(packet.size()>length) return -1;
    if(!packet.empty()) memcpy(buffer,packet.data(),packet.size());
    int n=(int)packet.size();
    q.erase(q.begin());
    return n;
}

static int quic_memory_write(htls_net_t *net,const uint8_t *buffer,size_t length)
{
    QuicEndpoint *ep=(QuicEndpoint *)htls_net_get_user(net);
    if((ep==NULL)||(ep->link==NULL)) return -1;
    std::vector<std::vector<uint8_t> > &q=ep->client?ep->link->a_to_b:ep->link->b_to_a;
    if(q.size()>4000U) return 0;
    q.push_back(std::vector<uint8_t>(buffer,buffer+length));
    return (int)length;
}

static bool run_quic_pair(const ConfigOptions &opt)
{
    static const char *alpn_protocols[]={"hq-interop"};
    static const uint8_t client_cid[4]={0x11,0x22,0x33,0x44};
    static const uint8_t server_cid[4]={0x55,0x66,0x77,0x88};
    htls_quic_config_t client_config;
    htls_quic_config_t server_config;
    (void)htls_quic_config_init_profile(&client_config,HTLS_ROLE_CLIENT,HTLS_QUIC_PROFILE_DEFAULT);
    (void)htls_quic_config_init_profile(&server_config,HTLS_ROLE_SERVER,HTLS_QUIC_PROFILE_DEFAULT);
    config_init_client(client_config.tls,opt);
    config_init_server(server_config.tls,opt);
    client_config.tls.min_version=HTLS_VERSION_TLS13;
    client_config.tls.max_version=HTLS_VERSION_TLS13;
    server_config.tls.min_version=HTLS_VERSION_TLS13;
    server_config.tls.max_version=HTLS_VERSION_TLS13;
    htls_tls_config_set_alpn(&client_config.tls,alpn_protocols,1);
    htls_tls_config_set_alpn(&server_config.tls,alpn_protocols,1);
    htls_certificate_t client_anchor;
    memset(&client_anchor,0,sizeof(client_anchor));
    if((opt.client_cert!=NULL)&&(opt.client_trust_anchor!=NULL))
    {
        client_anchor.der=opt.client_trust_anchor->der.data();
        client_anchor.length=opt.client_trust_anchor->der.size();
        htls_tls_config_set_client_auth(&server_config.tls,opt.require_client_cert,
                                        opt.require_client_cert,&client_anchor,1);
    }
    if(opt.server_binding!=NULL)
    {
        htls_quic_config_set_hsm_binding(&server_config,opt.server_binding,opt.server_stateful);
    }
    if(opt.client_binding!=NULL)
    {
        htls_quic_config_set_hsm_binding(&client_config,opt.client_binding,opt.client_stateful);
    }
    QuicLink link;
    QuicEndpoint cep{&link,true};
    QuicEndpoint sep{&link,false};
    htls_quic_config_set_io(&client_config,quic_memory_read,quic_memory_write,&cep);
    htls_quic_config_set_io(&server_config,quic_memory_read,quic_memory_write,&sep);
    htls_quic_config_set_initial_connection_id(&client_config,client_cid,sizeof(client_cid),false);
    htls_quic_config_set_initial_connection_id(&client_config,server_cid,sizeof(server_cid),true);
    htls_quic_config_set_initial_connection_id(&server_config,server_cid,sizeof(server_cid),false);
    if(!htls_quic_config_check(&client_config)||!htls_quic_config_check(&server_config))
    {
        fprintf(stderr,"quic config check failed\n");
        return false;
    }
    htls_quic_context_t *client=htls_quic_context_create(&client_config);
    htls_quic_context_t *server=htls_quic_context_create(&server_config);
    bool ok=(client!=NULL)&&(server!=NULL);
    bool cd=false,sd=false;
    for(int i=0;(i<200000)&&ok&&!(cd&&sd);i++)
    {
        htls_result_t rc=htls_quic_connect(client);
        if(rc==HTLS_OK) cd=true;
        else if((rc!=HTLS_WANT_READ)&&(rc!=HTLS_WANT_WRITE)) ok=false;
        htls_result_t rs=htls_quic_connect(server);
        if(rs==HTLS_OK) sd=true;
        else if((rs!=HTLS_WANT_READ)&&(rs!=HTLS_WANT_WRITE)) ok=false;
        if(!ok)
        {
            fprintf(stderr,"quic handshake failed client hsm=%d server hsm=%d\n",
                    (int)htls_quic_get_hsm_error(client),(int)htls_quic_get_hsm_error(server));
            break;
        }
        if(!(cd&&sd)) std::this_thread::sleep_for(std::chrono::microseconds(50));
    }
    if(ok&&cd&&sd)
    {
        uint64_t stream=0;
        size_t written=0;
        ok=(htls_quic_stream_open(client,true,&stream)==HTLS_OK)
           &&(htls_quic_stream_write(client,stream,(const uint8_t *)"quic",4,true,&written)==HTLS_OK)
           &&(written==4);
        uint8_t buffer[8];
        size_t read_length=0;
        bool fin=false;
        for(int i=0;ok&&(i<40000)&&(read_length<4);i++)
        {
            size_t current=0;
            htls_result_t sr=htls_quic_stream_read(server,stream,buffer+read_length,
                                                   sizeof(buffer)-read_length,&current,&fin);
            if((sr!=HTLS_OK)&&(sr!=HTLS_WANT_READ)&&(sr!=HTLS_WANT_WRITE)) ok=false;
            read_length+=current;
            if(ok&&(read_length<4)) std::this_thread::sleep_for(std::chrono::microseconds(50));
        }
        ok=ok&&(read_length==4)&&(memcmp(buffer,"quic",4)==0);
        if(!ok)
        {
            fprintf(stderr,"quic data failed cd=%d sd=%d read=%zu fin=%d hsm c=%d s=%d\n",
                    (int)cd,(int)sd,read_length,(int)fin,
                    (int)htls_quic_get_hsm_error(client),(int)htls_quic_get_hsm_error(server));
        }
    }
    if(!ok||!cd||!sd)
    {
        fprintf(stderr,"quic result ok=%d cd=%d sd=%d hsm c=%d s=%d\n",
                (int)ok,(int)cd,(int)sd,
                (int)htls_quic_get_hsm_error(client),(int)htls_quic_get_hsm_error(server));
    }
    if(client!=NULL) htls_quic_context_free(client);
    if(server!=NULL) htls_quic_context_free(server);
    return ok&&cd&&sd;
}

static bool test_rsa_tls12(void)
{
    TestCert cert;
    HsmEnv env;
    CHECK(make_rsa_cert(cert));
    CHECK(hsm_env_init(env));
    hhsm_object_t *obj=NULL;
    CHECK(hsm_import_rsa(env,cert,&obj));
    hx509_hsm_key_binding_t binding;
    hx509_hsm_key_binding_init(&binding,env.session,obj);
    ConfigOptions opt;
    opt.min_version=HTLS_VERSION_TLS12;
    opt.max_version=HTLS_VERSION_TLS12;
    opt.cipher=HTLS_CIPHER_ECDHE_RSA_AES128_GCM_SHA256;
    opt.server_cert=&cert;
    opt.trust_anchor=&cert;
    opt.server_binding=&binding;
    bool ok=run_pair_handshake(opt);
    opt.cipher=HTLS_CIPHER_RSA_AES128_GCM_SHA256;
    ok=ok&&run_pair_handshake(opt);
    ok=ok&&hsm_env_destroy(env);
    cert_free(cert);
    return ok;
}

static bool test_rsa_tls13(void)
{
    TestCert cert;
    HsmEnv env;
    CHECK(make_rsa_cert(cert));
    CHECK(hsm_env_init(env));
    hhsm_object_t *obj=NULL;
    CHECK(hsm_import_rsa(env,cert,&obj));
    hx509_hsm_key_binding_t binding;
    hx509_hsm_key_binding_init(&binding,env.session,obj);
    ConfigOptions opt;
    opt.min_version=HTLS_VERSION_TLS13;
    opt.max_version=HTLS_VERSION_TLS13;
    opt.cipher=HTLS_CIPHER_AES_128_GCM_SHA256;
    opt.server_cert=&cert;
    opt.trust_anchor=&cert;
    opt.server_binding=&binding;
    bool ok=run_pair_handshake(opt);
    ok=ok&&hsm_env_destroy(env);
    cert_free(cert);
    return ok;
}

static bool test_ecdsa_tls12_tls13(void)
{
    TestCert cert;
    HsmEnv env;
    CHECK(make_ec_cert(cert));
    CHECK(hsm_env_init(env,true));
    hhsm_object_t *obj=NULL;
    CHECK(hsm_import_ec(env,cert,&obj));
    hx509_hsm_key_binding_t binding;
    hx509_hsm_key_binding_init(&binding,env.session,obj);
    ConfigOptions opt;
    opt.min_version=HTLS_VERSION_TLS12;
    opt.max_version=HTLS_VERSION_TLS12;
    opt.cipher=HTLS_CIPHER_ECDHE_ECDSA_AES128_GCM_SHA256;
    opt.server_cert=&cert;
    opt.trust_anchor=&cert;
    opt.server_binding=&binding;
    bool ok=run_pair_handshake(opt);
    opt.min_version=HTLS_VERSION_TLS13;
    opt.max_version=HTLS_VERSION_TLS13;
    opt.cipher=HTLS_CIPHER_AES_256_GCM_SHA384;
    ok=ok&&run_pair_handshake(opt);
    ok=ok&&hsm_env_destroy(env);
    cert_free(cert);
    return ok;
}

static bool test_eddsa_tls13(void)
{
    TestCert cert;
    HsmEnv env;
    CHECK(make_eddsa_cert(cert,false));
    CHECK(hsm_env_init(env));
    hhsm_object_t *obj=NULL;
    CHECK(hsm_import_eddsa(env,cert,&obj));
    hx509_hsm_key_binding_t binding;
    hx509_hsm_key_binding_init(&binding,env.session,obj);
    ConfigOptions opt;
    opt.min_version=HTLS_VERSION_TLS13;
    opt.max_version=HTLS_VERSION_TLS13;
    opt.cipher=HTLS_CIPHER_AES_128_GCM_SHA256;
    opt.server_cert=&cert;
    opt.trust_anchor=&cert;
    opt.server_binding=&binding;
    bool ok=run_pair_handshake(opt);
    ok=ok&&hsm_env_destroy(env);
    cert_free(cert);
    return ok;
}

static bool test_ed448_hsm(void)
{
    TestCert cert;
    HsmEnv env;
    CHECK(make_eddsa_cert(cert,true));
    CHECK(hsm_env_init(env));
    hhsm_object_t *obj=NULL;
    CHECK(hsm_import_eddsa(env,cert,&obj,"ed448"));
    hx509_hsm_key_binding_t binding;
    hx509_hsm_key_binding_init(&binding,env.session,obj);
    ConfigOptions opt;
    opt.min_version=HTLS_VERSION_TLS13;
    opt.max_version=HTLS_VERSION_TLS13;
    opt.cipher=HTLS_CIPHER_AES_128_GCM_SHA256;
    opt.server_cert=&cert;
    opt.trust_anchor=&cert;
    opt.server_binding=&binding;
    bool ok=run_pair_handshake(opt);
    ok=hsm_env_destroy(env)&&ok;
    cert_free(cert);
    return ok;
}

static bool test_dsa_sm2_hsm(void)
{
    TestCert rsa_cert;
    TestCert dsa_cert;
    HsmEnv env;
    CHECK(make_rsa_cert(rsa_cert));
    CHECK(make_dsa_cert(dsa_cert));
    CHECK(hsm_env_init(env));
    hhsm_object_t *rsa_obj=NULL;
    CHECK(hsm_import_rsa(env,rsa_cert,&rsa_obj));
    const hhsm_mechanism_t dsa_allowed[]={HHSM_MECH_DSA};
    hhsm_mechanism_params_t dsa_params;
    hhsm_mechanism_params_init(&dsa_params);
    dsa_params.mechanism=HHSM_MECH_DSA;
    hhsm_object_t *dsa_obj=NULL;
    CHECK(hsm_import_material(env,HHSM_MECH_DSA,&dsa_params,
                              dsa_cert.dsa_blob.data(),dsa_cert.dsa_blob.size(),
                              HHSM_OBJECT_USAGE_SIGN,dsa_allowed,1,"dsa",&dsa_obj));
    hx509_hsm_key_binding_t rsa_binding,dsa_binding;
    hx509_hsm_key_binding_init(&rsa_binding,env.session,rsa_obj);
    hx509_hsm_key_binding_init(&dsa_binding,env.session,dsa_obj);
    ConfigOptions opt;
    opt.min_version=HTLS_VERSION_TLS12;
    opt.max_version=HTLS_VERSION_TLS12;
    opt.server_cert=&rsa_cert;
    opt.trust_anchor=&rsa_cert;
    opt.server_binding=&rsa_binding;
    opt.cipher=HTLS_CIPHER_ECDHE_RSA_AES128_GCM_SHA256;
    /* DSA客户端认证经HSM签名。 */
    opt.client_cert=&dsa_cert;
    opt.client_binding=&dsa_binding;
    opt.client_hsm=true;
    opt.client_trust_anchor=&dsa_cert;
    opt.require_client_cert=true;
    bool ok=run_pair_handshake(opt);
    /* DSA服务端签名（DHE_DSS）经HSM签名。 */
    opt.client_cert=NULL;
    opt.client_binding=NULL;
    opt.client_hsm=false;
    opt.client_trust_anchor=NULL;
    opt.require_client_cert=false;
    opt.server_cert=&dsa_cert;
    opt.trust_anchor=&dsa_cert;
    opt.server_binding=&dsa_binding;
    opt.cipher=HTLS_CIPHER_DHE_DSS_AES128_GCM_SHA256;
    ok=run_pair_handshake(opt)&&ok;
#if OPENSSL_VERSION_NUMBER >= 0x30000000L
    TestCert sm2_cert;
    if(make_sm2_cert(sm2_cert))
    {
        const hhsm_mechanism_t sm2_allowed[]={HHSM_MECH_SM2,HHSM_MECH_SM2_ECDH};
        hhsm_object_t *sm2_obj=NULL;
        CHECK(hsm_import_pem(env,sm2_cert.key_pem,HHSM_MECH_SM2,
                             HHSM_OBJECT_USAGE_SIGN|HHSM_OBJECT_USAGE_DECRYPT,
                             sm2_allowed,2,NULL,"sm2",&sm2_obj));
        hx509_hsm_key_binding_t sm2_binding;
        hx509_hsm_key_binding_init(&sm2_binding,env.session,sm2_obj);
        opt.server_cert=&rsa_cert;
        opt.trust_anchor=&rsa_cert;
        opt.server_binding=&rsa_binding;
        opt.cipher=HTLS_CIPHER_ECDHE_RSA_AES128_GCM_SHA256;
        opt.client_cert=&sm2_cert;
        opt.client_binding=&sm2_binding;
        opt.client_hsm=true;
        opt.client_trust_anchor=&sm2_cert;
        opt.require_client_cert=true;
        ok=run_pair_handshake(opt)&&ok;
    }
    cert_free(sm2_cert);
#endif
    ok=hsm_env_destroy(env)&&ok;
    cert_free(rsa_cert);
    cert_free(dsa_cert);
    return ok;
}

static bool test_mtls_tls12_tls13(void)
{
    TestCert server_cert;
    TestCert client_cert;
    HsmEnv env;
    CHECK(make_rsa_cert(server_cert));
    CHECK(make_ec_cert(client_cert,HTLS_EC_CURVE_P256,NID_X9_62_prime256v1,"client","client"));
    CHECK(hsm_env_init(env));
    hhsm_object_t *server_obj=NULL;
    hhsm_object_t *client_obj=NULL;
    CHECK(hsm_import_rsa(env,server_cert,&server_obj,"server"));
    CHECK(hsm_import_ec(env,client_cert,&client_obj,"client"));
    hx509_hsm_key_binding_t server_binding,client_binding;
    hx509_hsm_key_binding_init(&server_binding,env.session,server_obj);
    hx509_hsm_key_binding_init(&client_binding,env.session,client_obj);
    ConfigOptions opt;
    opt.min_version=HTLS_VERSION_TLS12;
    opt.max_version=HTLS_VERSION_TLS12;
    opt.cipher=HTLS_CIPHER_ECDHE_RSA_AES128_GCM_SHA256;
    opt.server_cert=&server_cert;
    opt.trust_anchor=&server_cert;
    opt.server_binding=&server_binding;
    opt.client_cert=&client_cert;
    opt.client_binding=&client_binding;
    opt.client_hsm=true;
    opt.client_trust_anchor=&client_cert;
    opt.require_client_cert=true;
    bool ok=run_pair_handshake(opt);
    opt.min_version=HTLS_VERSION_TLS13;
    opt.max_version=HTLS_VERSION_TLS13;
    opt.cipher=HTLS_CIPHER_AES_128_GCM_SHA256;
    ok=ok&&run_pair_handshake(opt);
    ok=ok&&hsm_env_destroy(env);
    cert_free(server_cert);
    cert_free(client_cert);
    return ok;
}

static bool test_pha_tls13(void)
{
    TestCert server_cert;
    TestCert client_cert;
    HsmEnv env;
    CHECK(make_rsa_cert(server_cert));
    CHECK(make_ec_cert(client_cert));
    CHECK(hsm_env_init(env));
    hhsm_object_t *server_obj=NULL;
    hhsm_object_t *client_obj=NULL;
    CHECK(hsm_import_rsa(env,server_cert,&server_obj,"server"));
    CHECK(hsm_import_ec(env,client_cert,&client_obj,"client"));
    hx509_hsm_key_binding_t server_binding,client_binding;
    hx509_hsm_key_binding_init(&server_binding,env.session,server_obj);
    hx509_hsm_key_binding_init(&client_binding,env.session,client_obj);
    ConfigOptions opt;
    opt.min_version=HTLS_VERSION_TLS13;
    opt.max_version=HTLS_VERSION_TLS13;
    opt.cipher=HTLS_CIPHER_AES_128_GCM_SHA256;
    opt.server_cert=&server_cert;
    opt.trust_anchor=&server_cert;
    opt.server_binding=&server_binding;
    opt.client_cert=&client_cert;
    opt.client_binding=&client_binding;
    opt.client_hsm=true;
    opt.client_trust_anchor=&client_cert;
    opt.post_handshake_auth=true;
    bool ok=run_pair_handshake(opt);
    ok=ok&&hsm_env_destroy(env);
    cert_free(server_cert);
    cert_free(client_cert);
    return ok;
}

static bool test_sni_store_tls12_tls13(void)
{
    TestCert rsa_cert;
    TestCert ec_cert;
    HsmEnv env;
    CHECK(make_rsa_cert(rsa_cert,"localhost","localhost"));
    CHECK(make_ec_cert(ec_cert,HTLS_EC_CURVE_P256,NID_X9_62_prime256v1,"ec.example","ec.example"));
    CHECK(hsm_env_init(env));
    hhsm_object_t *rsa_obj=NULL;
    hhsm_object_t *ec_obj=NULL;
    CHECK(hsm_import_rsa(env,rsa_cert,&rsa_obj,"rsa"));
    CHECK(hsm_import_ec(env,ec_cert,&ec_obj,"ec"));
    hx509_hsm_key_binding_t rsa_binding,ec_binding;
    hx509_hsm_key_binding_init(&rsa_binding,env.session,rsa_obj);
    hx509_hsm_key_binding_init(&ec_binding,env.session,ec_obj);
    htls_certificate_store_t *store=htls_certificate_store_create(4);
    CHECK(store!=NULL);
    htls_server_certificate_t entry;
    memset(&entry,0,sizeof(entry));
    entry.certificate=rsa_cert.der.data();
    entry.certificate_length=rsa_cert.der.size();
    htls_server_certificate_set_hsm_binding(&entry,&rsa_binding,HTLS_HSM_STATEFUL_NONE);
    CHECK(htls_certificate_store_add_server_certificate(store,&entry));
    memset(&entry,0,sizeof(entry));
    entry.server_name="ec.example";
    entry.certificate=ec_cert.der.data();
    entry.certificate_length=ec_cert.der.size();
    htls_server_certificate_set_hsm_binding(&entry,&ec_binding,HTLS_HSM_STATEFUL_NONE);
    CHECK(htls_certificate_store_add_server_certificate(store,&entry));
    CHECK(htls_certificate_store_build_chains(store));
    htls_certificate_t anchors[2];
    anchors[0].der=rsa_cert.der.data();
    anchors[0].length=rsa_cert.der.size();
    anchors[1].der=ec_cert.der.data();
    anchors[1].length=ec_cert.der.size();
    const uint16_t versions[]={HTLS_VERSION_TLS12,HTLS_VERSION_TLS13};
    const uint16_t ciphers[]={HTLS_CIPHER_ECDHE_ECDSA_AES128_GCM_SHA256,HTLS_CIPHER_AES_128_GCM_SHA256};
    bool ok=true;
    for(size_t vi=0;(vi<2)&&ok;vi++)
    {
        ConfigOptions opt;
        opt.min_version=versions[vi];
        opt.max_version=versions[vi];
        opt.cipher=ciphers[vi];
        opt.server_hsm=false;
        opt.store=store;
        opt.server_name="ec.example";
        htls_tls_config_t client_config;
        htls_tls_config_t server_config;
        config_init_client(client_config,opt);
        client_config.trust_anchors=anchors;
        client_config.trust_anchor_count=2;
        client_config.trust_anchor=NULL;
        client_config.trust_anchor_length=0;
        config_init_server(server_config,opt);
        MemoryLink link;
        MemoryEndpoint cep{&link,true};
        MemoryEndpoint sep{&link,false};
        htls_tls_config_set_io(&client_config,memory_read,memory_write,&cep);
        htls_tls_config_set_io(&server_config,memory_read,memory_write,&sep);
        htls_context_t *client=htls_context_create(&client_config);
        htls_context_t *server=htls_context_create(&server_config);
        ok=(client!=NULL)&&(server!=NULL);
        bool cd=false,sd=false;
        for(int i=0;(i<200000)&&ok&&!(cd&&sd);i++)
        {
            if(!pair_drive(client,server,cd,sd)) ok=false;
        }
        if(ok)
        {
            uint8_t buffer[4];
            size_t written=0,read_length=0;
            ok=(htls_write(client,(const uint8_t *)"sni",3,&written)==HTLS_OK);
            for(int i=0;(i<1000)&&ok&&(read_length<3);i++)
            {
                htls_result_t r=htls_read(server,buffer+read_length,sizeof(buffer)-read_length,&read_length);
                if((r!=HTLS_OK)&&(r!=HTLS_WANT_READ)&&(r!=HTLS_WANT_WRITE)) ok=false;
            }
            ok=ok&&(read_length==3)&&(memcmp(buffer,"sni",3)==0);
        }
        if(client!=NULL) htls_context_free(client);
        if(server!=NULL) htls_context_free(server);
    }

    htls_certificate_store_free(store);
    ok=ok&&hsm_env_destroy(env);
    cert_free(rsa_cert);
    cert_free(ec_cert);
    return ok;
}

static bool test_policy_no_fallback(void)
{
    TestCert cert;
    HsmEnv env;
    CHECK(make_rsa_cert(cert));
    CHECK(hsm_env_init(env));
    hhsm_object_t *obj=NULL;
    const hhsm_mechanism_t allowed[]={HHSM_MECH_RSA_PKCS1_V15};
    /* 仅允许PKCS1签名，不授予PSS，TLS1.3签名调用必须被策略拒绝。 */
    CHECK(hsm_import_pem(env,cert.key_pem,HHSM_MECH_RSA_PKCS1_V15,
                         HHSM_OBJECT_USAGE_SIGN|HHSM_OBJECT_USAGE_DECRYPT,
                         allowed,sizeof(allowed)/sizeof(allowed[0]),NULL,"restricted",&obj));
    hx509_hsm_key_binding_t binding;
    hx509_hsm_key_binding_init(&binding,env.session,obj);
    ConfigOptions opt;
    opt.min_version=HTLS_VERSION_TLS13;
    opt.max_version=HTLS_VERSION_TLS13;
    opt.cipher=HTLS_CIPHER_AES_128_GCM_SHA256;
    opt.server_cert=&cert;
    opt.trust_anchor=&cert;
    opt.server_binding=&binding;
    /* 同时把正确的软件私钥放进配置，验证失败时不回落软件私钥。 */
    htls_tls_config_t client_config,server_config;
    config_init_client(client_config,opt);
    htls_tls_config_init(&server_config,HTLS_ROLE_SERVER,HTLS_TLS_PROFILE_FULL);
    server_config.min_version=HTLS_VERSION_TLS13;
    server_config.max_version=HTLS_VERSION_TLS13;
    server_config.single_cipher_suite=opt.cipher;
    server_config.certificate=opt.server_cert->der.data();
    server_config.certificate_length=opt.server_cert->der.size();
    server_config.rsa_n=cert.rsa_n.data();
    server_config.rsa_n_length=cert.rsa_n.size();
    server_config.rsa_e=cert.rsa_e.data();
    server_config.rsa_e_length=cert.rsa_e.size();
    server_config.rsa_d=cert.rsa_d.data();
    server_config.rsa_d_length=cert.rsa_d.size();
    htls_tls_config_set_hsm_key_binding(&server_config,&binding);
    MemoryLink link;
    MemoryEndpoint cep{&link,true};
    MemoryEndpoint sep{&link,false};
    htls_tls_config_set_io(&client_config,memory_read,memory_write,&cep);
    htls_tls_config_set_io(&server_config,memory_read,memory_write,&sep);
    htls_context_t *client=htls_context_create(&client_config);
    htls_context_t *server=htls_context_create(&server_config);
    bool ok=(client!=NULL)&&(server!=NULL);
    bool server_failed=false;
    for(int i=0;(i<20000)&&ok;i++)
    {
        htls_result_t rc=htls_connect(client);
        if(rc==HTLS_ERROR)
        {
            ok=false;
            break;
        }
        htls_result_t rs=htls_connect(server);
        if(rs==HTLS_ERROR)
        {
            server_failed=true;
            break;
        }
        if((rc==HTLS_OK)&&(rs==HTLS_OK)) break;
    }
    ok=ok&&server_failed;
    if(ok)
    {
        ok=(htls_get_error(server)==HTLS_ERROR_HSM)&&(htls_get_hsm_error(server)==HHSM_ERR_POLICY);
    }
    if(client!=NULL) htls_context_free(client);
    if(server!=NULL) htls_context_free(server);
    ok=ok&&hsm_env_destroy(env);
    cert_free(cert);
    return ok;
}

static bool test_wrong_key_type_fails_closed(void)
{
    TestCert rsa_cert;
    TestCert ec_cert;
    HsmEnv env;
    CHECK(make_rsa_cert(rsa_cert));
    CHECK(make_ec_cert(ec_cert));
    CHECK(hsm_env_init(env));
    hhsm_object_t *ec_obj=NULL;
    CHECK(hsm_import_ec(env,ec_cert,&ec_obj));
    hx509_hsm_key_binding_t binding;
    hx509_hsm_key_binding_init(&binding,env.session,ec_obj);
    ConfigOptions opt;
    opt.min_version=HTLS_VERSION_TLS13;
    opt.max_version=HTLS_VERSION_TLS13;
    opt.cipher=HTLS_CIPHER_AES_128_GCM_SHA256;
    opt.server_cert=&rsa_cert;
    opt.trust_anchor=&rsa_cert;
    opt.server_binding=&binding;
    bool ok=run_pair_expect_fail(opt,HTLS_ERROR_HSM,HHSM_ERR_POLICY);
    ok=ok&&hsm_env_destroy(env);
    cert_free(rsa_cert);
    cert_free(ec_cert);
    return ok;
}


static bool test_hsm_rsa_padding_failure(void)
{
    TestCert rsa_cert;
    HsmEnv env;
    CHECK(make_rsa_cert(rsa_cert));
    CHECK(hsm_env_init(env));
    hhsm_object_t *obj=NULL;
    CHECK(hsm_import_rsa(env,rsa_cert,&obj));
    hx509_hsm_key_binding_t binding;
    hx509_hsm_key_binding_init(&binding,env.session,obj);
    ConfigOptions opt;
    opt.min_version=HTLS_VERSION_TLS12;
    opt.max_version=HTLS_VERSION_TLS12;
    opt.cipher=HTLS_CIPHER_RSA_AES128_GCM_SHA256;
    opt.server_cert=&rsa_cert;
    opt.trust_anchor=&rsa_cert;
#if HTLS_ENABLE_OPS_HOOKS
    HsmOpsCollector collector;
    htls_ops_hooks_t hooks=hsm_ops_make_hooks(&collector);
    opt.ops_hooks=&hooks;
#endif
    TamperResult software_result;
    CHECK(run_pair_tampered_rsa_key_exchange(opt,software_result));
    CHECK(software_result.tamper_applied);
    CHECK(software_result.server_failed);
    CHECK(software_result.server_error==HTLS_ERROR_DECRYPT);
    CHECK(software_result.server_hsm_error==HHSM_OK);
    CHECK(!software_result.has_hsm_error_history);
    CHECK(software_result.alert_valid);
    CHECK(software_result.alert_level==2);
    CHECK(software_result.alert_description==20);
#if HTLS_ENABLE_OPS_HOOKS
    CHECK(collector.hsm_error_events==0);
#if HTLS_ENABLE_TELEMETRY_HOOK
    CHECK(collector.hsm_errors_metric==0);
#endif
    collector.reset();
#endif
    opt.server_binding=&binding;
    TamperResult hsm_result;
    CHECK(run_pair_tampered_rsa_key_exchange(opt,hsm_result));
    CHECK(hsm_result.tamper_applied);
    CHECK(hsm_result.server_failed);
    CHECK(hsm_result.server_error==HTLS_ERROR_DECRYPT);
    CHECK(hsm_result.server_hsm_error==HHSM_OK);
    CHECK(!hsm_result.has_hsm_error_history);
    CHECK(hsm_result.alert_valid);
    CHECK(hsm_result.alert_level==2);
    CHECK(hsm_result.alert_description==20);
#if HTLS_ENABLE_OPS_HOOKS
    CHECK(collector.hsm_error_events==0);
#if HTLS_ENABLE_TELEMETRY_HOOK
    CHECK(collector.hsm_errors_metric==0);
#endif
    collector.reset();
#endif
    opt.server_binding=NULL;
    TamperResult dtls_software_result;
    CHECK(run_dtls_tampered_rsa_key_exchange(opt,dtls_software_result));
    CHECK(dtls_software_result.tamper_applied);
    CHECK(dtls_software_result.server_failed);
    CHECK(dtls_software_result.server_error==HTLS_ERROR_DECRYPT);
    CHECK(dtls_software_result.server_hsm_error==HHSM_OK);
    CHECK(!dtls_software_result.has_hsm_error_history);
    CHECK(dtls_software_result.alert_valid);
    CHECK(dtls_software_result.alert_level==2);
    CHECK(dtls_software_result.alert_description==51);
#if HTLS_ENABLE_OPS_HOOKS
    CHECK(collector.hsm_error_events==0);
#if HTLS_ENABLE_TELEMETRY_HOOK
    CHECK(collector.hsm_errors_metric==0);
#endif
    collector.reset();
#endif
    opt.server_binding=&binding;
    TamperResult dtls_hsm_result;
    CHECK(run_dtls_tampered_rsa_key_exchange(opt,dtls_hsm_result));
    CHECK(dtls_hsm_result.tamper_applied);
    CHECK(dtls_hsm_result.server_failed);
    CHECK(dtls_hsm_result.server_error==HTLS_ERROR_DECRYPT);
    CHECK(dtls_hsm_result.server_hsm_error==HHSM_OK);
    CHECK(!dtls_hsm_result.has_hsm_error_history);
    CHECK(dtls_hsm_result.alert_valid);
    CHECK(dtls_hsm_result.alert_level==2);
    CHECK(dtls_hsm_result.alert_description==51);
#if HTLS_ENABLE_OPS_HOOKS
    CHECK(collector.hsm_error_events==0);
#if HTLS_ENABLE_TELEMETRY_HOOK
    CHECK(collector.hsm_errors_metric==0);
#endif
    collector.reset();
#endif
    /* 策略拒绝（对象未授予DECRYPT用途）仍为HSM失败，不得回落随机premaster。 */
    const hhsm_mechanism_t sign_only[]={HHSM_MECH_RSA_PKCS1_V15};
    hhsm_object_t *restricted=NULL;
    CHECK(hsm_import_pem(env,rsa_cert.key_pem,HHSM_MECH_RSA_PKCS1_V15,
                         HHSM_OBJECT_USAGE_SIGN,sign_only,1U,NULL,"rsa-sign-only",&restricted));
    hx509_hsm_key_binding_t restricted_binding;
    hx509_hsm_key_binding_init(&restricted_binding,env.session,restricted);
    opt.server_binding=&restricted_binding;
    opt.include_software_with_hsm=true;
    bool ok=run_pair_expect_fail(opt,HTLS_ERROR_HSM,HHSM_ERR_POLICY);
#if HTLS_ENABLE_OPS_HOOKS
    CHECK(collector.hsm_error_events>=1);
#if HTLS_ENABLE_TELEMETRY_HOOK
    CHECK(collector.hsm_errors_metric>=1);
#endif
#endif
    ok=hsm_env_destroy(env)&&ok;
    cert_free(rsa_cert);
    return ok;
}

static bool test_nonblocking_and_write_retry(void)
{
    TestCert cert;
    HsmEnv env;
    CHECK(make_rsa_cert(cert));
    CHECK(hsm_env_init(env));
    hhsm_object_t *obj=NULL;
    CHECK(hsm_import_rsa(env,cert,&obj));
    hx509_hsm_key_binding_t binding;
    hx509_hsm_key_binding_init(&binding,env.session,obj);
    ConfigOptions opt;
    opt.min_version=HTLS_VERSION_TLS13;
    opt.max_version=HTLS_VERSION_TLS13;
    opt.cipher=HTLS_CIPHER_AES_128_GCM_SHA256;
    opt.server_cert=&cert;
    opt.trust_anchor=&cert;
    opt.server_binding=&binding;
    opt.nonblocking=true;
    htls_tls_config_t client_config,server_config;
    config_init_client(client_config,opt);
    config_init_server(server_config,opt);
    MemoryLink link;
    link.block_server_count=3;
    MemoryEndpoint cep{&link,true};
    MemoryEndpoint sep{&link,false};
    htls_tls_config_set_io(&client_config,memory_read,memory_write,&cep);
    htls_tls_config_set_io(&server_config,memory_read,memory_write,&sep);
    htls_context_t *client=htls_context_create(&client_config);
    htls_context_t *server=htls_context_create(&server_config);
    bool ok=(client!=NULL)&&(server!=NULL);
    bool cd=false,sd=false;
    size_t want_read=0,want_write=0;
    for(int i=0;(i<500000)&&ok&&!(cd&&sd);i++)
    {
        htls_result_t rc=htls_connect(client);
        if(rc==HTLS_OK) cd=true;
        else if(rc==HTLS_WANT_READ) want_read++;
        else if(rc==HTLS_WANT_WRITE) want_write++;
        else ok=false;
        htls_result_t rs=htls_connect(server);
        if(rs==HTLS_OK) sd=true;
        else if(rs==HTLS_WANT_READ) want_read++;
        else if(rs==HTLS_WANT_WRITE) want_write++;
        else ok=false;
    }
    ok=ok&&cd&&sd&&(want_read>0)&&(want_write>0);
    if(client!=NULL) htls_context_free(client);
    if(server!=NULL) htls_context_free(server);
    ok=ok&&hsm_env_destroy(env);
    cert_free(cert);
    return ok;
}

static bool test_dtls_hsm(void)
{
    TestCert rsa_cert;
    TestCert ec_cert;
    HsmEnv env;
    CHECK(make_rsa_cert(rsa_cert));
    CHECK(make_ec_cert(ec_cert));
    CHECK(hsm_env_init(env));
    hhsm_object_t *rsa_obj=NULL;
    hhsm_object_t *ec_obj=NULL;
    CHECK(hsm_import_rsa(env,rsa_cert,&rsa_obj,"rsa"));
    CHECK(hsm_import_ec(env,ec_cert,&ec_obj,"ec"));
    hx509_hsm_key_binding_t rsa_binding,ec_binding;
    hx509_hsm_key_binding_init(&rsa_binding,env.session,rsa_obj);
    hx509_hsm_key_binding_init(&ec_binding,env.session,ec_obj);

    ConfigOptions opt;
    opt.server_cert=&rsa_cert;
    opt.trust_anchor=&rsa_cert;
    opt.server_binding=&rsa_binding;
    opt.cipher=HTLS_CIPHER_ECDHE_RSA_AES128_GCM_SHA256;
    bool ok=run_dtls_pair(opt,false);
    opt.cipher=HTLS_CIPHER_AES_128_GCM_SHA256;
    ok=run_dtls_pair(opt,true)&&ok;
    opt.server_cert=&ec_cert;
    opt.trust_anchor=&ec_cert;
    opt.server_binding=&ec_binding;
    opt.cipher=HTLS_CIPHER_ECDHE_ECDSA_AES128_GCM_SHA256;
    ok=run_dtls_pair(opt,false)&&ok;
    opt.cipher=HTLS_CIPHER_AES_128_GCM_SHA256;
    ok=run_dtls_pair(opt,true)&&ok;
    /* DTLS mTLS：客户端证书私钥经HSM签名。 */
    opt.server_cert=&rsa_cert;
    opt.trust_anchor=&rsa_cert;
    opt.server_binding=&rsa_binding;
    opt.client_cert=&ec_cert;
    opt.client_binding=&ec_binding;
    opt.client_hsm=true;
    opt.client_trust_anchor=&ec_cert;
    opt.require_client_cert=true;
    opt.cipher=HTLS_CIPHER_ECDHE_RSA_AES128_GCM_SHA256;
    ok=run_dtls_pair(opt,false)&&ok;
    opt.cipher=HTLS_CIPHER_AES_128_GCM_SHA256;
    ok=run_dtls_pair(opt,true)&&ok;
    ok=hsm_env_destroy(env)&&ok;
    cert_free(rsa_cert);
    cert_free(ec_cert);
    return ok;
}

static bool test_quic_hsm(void)
{
    TestCert rsa_cert;
    TestCert ec_cert;
    HsmEnv env;
    CHECK(make_rsa_cert(rsa_cert));
    CHECK(make_ec_cert(ec_cert));
    CHECK(hsm_env_init(env));
    hhsm_object_t *rsa_obj=NULL;
    hhsm_object_t *ec_obj=NULL;
    CHECK(hsm_import_rsa(env,rsa_cert,&rsa_obj,"rsa"));
    CHECK(hsm_import_ec(env,ec_cert,&ec_obj,"ec"));
    hx509_hsm_key_binding_t rsa_binding,ec_binding;
    hx509_hsm_key_binding_init(&rsa_binding,env.session,rsa_obj);
    hx509_hsm_key_binding_init(&ec_binding,env.session,ec_obj);
    ConfigOptions opt;
    opt.min_version=HTLS_VERSION_TLS13;
    opt.max_version=HTLS_VERSION_TLS13;
    opt.cipher=HTLS_CIPHER_AES_128_GCM_SHA256;
    opt.server_cert=&rsa_cert;
    opt.trust_anchor=&rsa_cert;
    opt.server_binding=&rsa_binding;
    bool ok=run_quic_pair(opt);
    opt.server_cert=&ec_cert;
    opt.trust_anchor=&ec_cert;
    opt.server_binding=&ec_binding;
    ok=run_quic_pair(opt)&&ok;
    /* QUIC mTLS：客户端证书私钥经HSM签名。 */
    opt.server_cert=&rsa_cert;
    opt.trust_anchor=&rsa_cert;
    opt.server_binding=&rsa_binding;
    opt.client_cert=&ec_cert;
    opt.client_binding=&ec_binding;
    opt.client_hsm=true;
    opt.client_trust_anchor=&ec_cert;
    opt.require_client_cert=true;
    ok=run_quic_pair(opt)&&ok;
    ok=hsm_env_destroy(env)&&ok;
    cert_free(rsa_cert);
    cert_free(ec_cert);
    return ok;
}

static bool test_static_ecdh_hsm(void)
{
    TestCert ec_cert;
    HsmEnv env;
    CHECK(make_ec_cert(ec_cert));
    CHECK(hsm_env_init(env));
    hhsm_object_t *obj=NULL;
    CHECK(hsm_import_ec(env,ec_cert,&obj));
    hx509_hsm_key_binding_t binding;
    hx509_hsm_key_binding_init(&binding,env.session,obj);
    ConfigOptions opt;
    opt.min_version=HTLS_VERSION_TLS12;
    opt.max_version=HTLS_VERSION_TLS12;
    opt.cipher=HTLS_CIPHER_ECDH_ECDSA_AES128_GCM_SHA256;
    opt.server_cert=&ec_cert;
    opt.trust_anchor=&ec_cert;
    opt.server_binding=&binding;
    bool ok=run_pair_handshake(opt);
    /* 仅允许ECDSA签名而不允许ECDH派生，失败关闭且不得回落软件私钥。 */
    const hhsm_mechanism_t sign_only[]={HHSM_MECH_ECDSA};
    hhsm_object_t *restricted=NULL;
    CHECK(hsm_import_pem(env,ec_cert.key_pem,HHSM_MECH_ECDSA,
                         HHSM_OBJECT_USAGE_SIGN|HHSM_OBJECT_USAGE_DERIVE,
                         sign_only,1,NULL,"ec-restricted",&restricted));
    hx509_hsm_key_binding_t restricted_binding;
    hx509_hsm_key_binding_init(&restricted_binding,env.session,restricted);
    opt.server_binding=&restricted_binding;
    opt.include_software_with_hsm=true;
    ok=run_pair_expect_fail(opt,HTLS_ERROR_HSM,HHSM_ERR_POLICY)&&ok;
    ok=hsm_env_destroy(env)&&ok;
    cert_free(ec_cert);
    return ok;
}

static bool test_static_dh_hsm(void)
{
    TestCert ca_cert;
    TestCert leaf_cert;
    HsmEnv env;
    CHECK(make_rsa_cert(ca_cert,"HSM Test CA","localhost",true));
    CHECK(hsm_env_init(env));
    size_t prime_length=0U;
    const uint8_t *prime=htls_internal_test_ffdhe_prime(HTLS_FFDHE2048,&prime_length);
    CHECK((prime!=NULL)&&(prime_length>0U));
    uint8_t generator=2U;
    hhsm_mechanism_params_t params;
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_DH;
    params.dh_p=prime;
    params.dh_p_length=prime_length;
    params.dh_g=&generator;
    params.dh_g_length=1U;
    const hhsm_mechanism_t allowed[]={HHSM_MECH_DH};
    hhsm_object_t *obj=NULL;
    CHECK(hsm_generate_object(env,HHSM_MECH_DH,HHSM_OBJECT_USAGE_DERIVE,
                              allowed,1,&params,"static-dh",&obj));
    std::vector<uint8_t> public_blob(65536U,0U);
    size_t public_blob_length=0U;
    CHECK(hhsm_object_export_public_key(obj,public_blob.data(),public_blob.size(),
                                        &public_blob_length)==HHSM_OK);
    public_blob.resize(public_blob_length);
    std::vector<uint8_t> p,g,y;
    CHECK(hsm_blob_field(public_blob,4U,p));
    CHECK(hsm_blob_field(public_blob,5U,g));
    CHECK(hsm_blob_field(public_blob,2U,y));
    std::vector<uint8_t> spki;
    CHECK(make_dh_spki(p,g,y,spki));
    CHECK(make_custom_leaf_cert(leaf_cert,ca_cert,spki,41,"localhost"));
    hx509_hsm_key_binding_t binding;
    hx509_hsm_key_binding_init(&binding,env.session,obj);
    ConfigOptions opt;
    opt.min_version=HTLS_VERSION_TLS12;
    opt.max_version=HTLS_VERSION_TLS12;
    opt.cipher=HTLS_CIPHER_DH_RSA_AES128_GCM_SHA256;
    opt.server_cert=&leaf_cert;
    opt.trust_anchor=&ca_cert;
    opt.server_binding=&binding;
    bool ok=run_pair_handshake(opt);
    ok=hsm_env_destroy(env)&&ok;
    cert_free(ca_cert);
    cert_free(leaf_cert);
    return ok;
}

static int hsm_gost_dummy_read(htls_net_t *net,uint8_t *buffer,size_t length)
{
    (void)net;
    (void)buffer;
    (void)length;
    return 0;
}

static int hsm_gost_dummy_write(htls_net_t *net,const uint8_t *buffer,size_t length)
{
    (void)net;
    (void)buffer;
    return (int)length;
}

static void hsm_gost_append_u16(std::vector<uint8_t> &output,uint16_t value)
{
    output.push_back((uint8_t)(value>>8));
    output.push_back((uint8_t)value);
}

static std::vector<uint8_t> hsm_gost_build_tls13_client_hello(uint16_t suite,const std::vector<uint16_t> &groups)
{
    std::vector<uint8_t> key_share_data;
    std::vector<uint8_t> shares;
    for(size_t i=0; i<groups.size(); i++)
    {
        const hgost_curve_t *curve=hgost_curve_get((hgost_curve_id_t)(groups[i]-HTLS_NAMED_CURVE_GC256A));
        if(curve==NULL)
        {
            return std::vector<uint8_t>();
        }
        uint8_t public_key[128];
        uint8_t private_key[64];
        if(!hgost_keygen(curve,public_key,private_key))
        {
            return std::vector<uint8_t>();
        }
        hsm_gost_append_u16(shares,groups[i]);
        hsm_gost_append_u16(shares,(uint16_t)(2*curve->bytes));
        shares.insert(shares.end(),public_key,public_key+2*curve->bytes);
    }
    hsm_gost_append_u16(key_share_data,(uint16_t)shares.size());
    key_share_data.insert(key_share_data.end(),shares.begin(),shares.end());

    std::vector<uint8_t> extensions;
    auto append_extension=[&](uint16_t type,const std::vector<uint8_t> &data)
    {
        hsm_gost_append_u16(extensions,type);
        hsm_gost_append_u16(extensions,(uint16_t)data.size());
        extensions.insert(extensions.end(),data.begin(),data.end());
    };
    static const uint8_t supported_versions[]={2,0x03,0x04};
    append_extension(HTLS_EXTENSION_SUPPORTED_VERSIONS,std::vector<uint8_t>(supported_versions,supported_versions+sizeof(supported_versions)));
    std::vector<uint8_t> supported_groups;
    hsm_gost_append_u16(supported_groups,(uint16_t)(groups.size()*2));
    for(size_t i=0; i<groups.size(); i++)
    {
        hsm_gost_append_u16(supported_groups,groups[i]);
    }
    append_extension(HTLS_EXTENSION_SUPPORTED_GROUPS,supported_groups);
    static const uint8_t signature_algorithms[]={0x00,0x02,0x07,0x09};
    append_extension(HTLS_EXTENSION_SIGNATURE_ALGORITHMS,std::vector<uint8_t>(signature_algorithms,signature_algorithms+sizeof(signature_algorithms)));
    append_extension(HTLS_EXTENSION_KEY_SHARE,key_share_data);

    std::vector<uint8_t> body;
    hsm_gost_append_u16(body,0x0303);
    for(size_t i=0; i<32; i++)
    {
        body.push_back((uint8_t)(0x40+i));
    }
    body.push_back(0);
    hsm_gost_append_u16(body,2);
    hsm_gost_append_u16(body,suite);
    body.push_back(1);
    body.push_back(0);
    hsm_gost_append_u16(body,(uint16_t)extensions.size());
    body.insert(body.end(),extensions.begin(),extensions.end());
    return body;
}

static bool test_gost_hsm_key_share_preference(const TestCert &cert,const hx509_hsm_key_binding_t &binding)
{
    uint16_t suite=HTLS_CIPHER_GOSTR341112_256_WITH_KUZNYECHIK_MGM_L;
    std::vector<uint16_t> groups;
    groups.push_back(HTLS_NAMED_CURVE_GC256B);
    groups.push_back(HTLS_NAMED_CURVE_GC256A);
    std::vector<uint8_t> body=hsm_gost_build_tls13_client_hello(suite,groups);
    if(body.empty())
    {
        return false;
    }
    htls_tls_config_t config;
    htls_tls_config_init(&config,HTLS_ROLE_SERVER,HTLS_TLS_PROFILE_FULL);
    config.net.read_callback=hsm_gost_dummy_read;
    config.net.write_callback=hsm_gost_dummy_write;
    config.cipher_suites=&suite;
    config.cipher_suite_count=1;
    config.min_version=HTLS_VERSION_TLS13;
    config.max_version=HTLS_VERSION_TLS13;
    htls_tls_config_set_certificate(&config,cert.der.data(),cert.der.size(),NULL,0);
    htls_tls_config_set_hsm_key_binding(&config,&binding);
    config.gost_curve=HTLS_GOST_CURVE_GC256A;
    if(!htls_tls_config_check(&config))
    {
        fprintf(stderr,"gost hsm key_share preference config check failed\n");
        return false;
    }
    htls_context_t *server=htls_context_create(&config);
    if(server==NULL)
    {
        return false;
    }
    bool ok=htls_internal_test_parse_tls13_client_hello(server,body.data(),body.size())
            && (server->tls13_peer_group==HTLS_NAMED_CURVE_GC256A)
            && (server->tls13_peer_public_key_length==64);
    if(!ok)
    {
        fprintf(stderr,"gost hsm key_share preference failed group=%u length=%zu\n",
                (unsigned)server->tls13_peer_group,server->tls13_peer_public_key_length);
    }
    htls_context_free(server);
    return ok;
}

static bool test_gost_hsm(void)
{
    static const char gost_cert_hex[]=
        "308201253081d3a00302010202010a300a06082a8503070101030230123110300e060355040313074578616d706c653020170d3031303130313030303030305a180f32303530313233313030303030305a30123110300e060355040313074578616d706c65305e301706082a85030701010101300b06092a85030701020101010343000440742795d4bee884ddf2850fec03ea3faf1844e01d9da60b645093a55e26dfc39978f596cf4d4d0c6cf1d18943d94493d16b9ec0a16d512d2e127cc4691a6318e2a3133011300f0603551d130101ff040530030101ff300a06082a85030701010302034100140b4da9124b09cb0d5ce928ee874273a310129492ec0e29369e3b791248578c1d0e1da5be347c6f1b5256c7aeac200ad64ac77a6f5b3a0e097318e7ae6ee769";
    static const char gost_priv_hex[]="3A929ADE789BB9BE10ED359DD39A72C10B87C83F80BE18B85C041F4325B62EC1";
    TestCert cert;
    CHECK(hex_to_bytes(gost_cert_hex,cert.der));
    std::vector<uint8_t> priv_big;
    CHECK(hex_to_bytes(gost_priv_hex,priv_big));
    CHECK(priv_big.size()==32U);
    std::vector<uint8_t> priv_le(priv_big.rbegin(),priv_big.rend());
    std::vector<uint8_t> curve_field(4U,0U);
    uint32_t curve_value=(uint32_t)HHSM_CURVE_GC256A;
    curve_field[0]=(uint8_t)curve_value;
    curve_field[1]=(uint8_t)(curve_value>>8);
    curve_field[2]=(uint8_t)(curve_value>>16);
    curve_field[3]=(uint8_t)(curve_value>>24);
    std::vector<std::pair<uint8_t,std::vector<uint8_t> > > fields;
    fields.push_back(std::make_pair((uint8_t)1U,priv_le));
    fields.push_back(std::make_pair((uint8_t)3U,curve_field));
    std::vector<uint8_t> blob=hsm_build_blob(2U,(uint16_t)HHSM_MECH_GOST_R3410_2012,fields);
    HsmEnv env;
    CHECK(hsm_env_init(env));
    hhsm_mechanism_params_t params;
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_GOST_R3410_2012;
    params.curve=HHSM_CURVE_GC256A;
    const hhsm_mechanism_t allowed[]={HHSM_MECH_GOST_R3410_2012,HHSM_MECH_GOST_VKO};
    hhsm_object_t *obj=NULL;
    CHECK(hsm_import_material(env,HHSM_MECH_GOST_R3410_2012,&params,blob.data(),blob.size(),
                              HHSM_OBJECT_USAGE_SIGN|HHSM_OBJECT_USAGE_DERIVE,
                              allowed,2U,"gost",&obj));
    hx509_hsm_key_binding_t binding;
    hx509_hsm_key_binding_init(&binding,env.session,obj);
    ConfigOptions opt;
    opt.server_cert=&cert;
    opt.trust_anchor=&cert;
    opt.server_binding=&binding;
    opt.server_set_gost_curve=true;
    opt.gost_curve=HTLS_GOST_CURVE_GC256A;
    opt.min_version=HTLS_VERSION_TLS12;
    opt.max_version=HTLS_VERSION_TLS12;
    opt.cipher=HTLS_CIPHER_GOSTR341112_256_WITH_KUZNYECHIK_CTR_OMAC;
    bool ok=run_pair_handshake(opt);
    opt.min_version=HTLS_VERSION_TLS13;
    opt.max_version=HTLS_VERSION_TLS13;
    opt.cipher=HTLS_CIPHER_GOSTR341112_256_WITH_KUZNYECHIK_MGM_L;
    ok=run_pair_handshake(opt)&&ok;
    /* GOST mTLS：客户端证书私钥同样经HSM签名。 */
    opt.min_version=HTLS_VERSION_TLS12;
    opt.max_version=HTLS_VERSION_TLS12;
    opt.cipher=HTLS_CIPHER_GOSTR341112_256_WITH_KUZNYECHIK_CTR_OMAC;
    opt.client_cert=&cert;
    opt.client_binding=&binding;
    opt.client_hsm=true;
    opt.client_trust_anchor=&cert;
    opt.client_set_gost_curve=true;
    opt.require_client_cert=true;
    ok=run_pair_handshake(opt)&&ok;
    ok=test_gost_hsm_key_share_preference(cert,binding)&&ok;
    ok=hsm_env_destroy(env)&&ok;
    return ok;
}

static bool hsm_import_pq_key(HsmEnv &env,htls_pq_signature_algorithm_t algorithm,
                              const std::vector<uint8_t> &secret_key,hhsm_object_t **out)
{
    hhsm_mechanism_t mechanism=HHSM_MECH_ML_DSA;
    uint32_t variant=HHSM_MLDSA_44;
    switch(algorithm)
    {
    case HTLS_PQ_SIGNATURE_ALGORITHM_ML_DSA_44:
        mechanism=HHSM_MECH_ML_DSA; variant=HHSM_MLDSA_44; break;
    case HTLS_PQ_SIGNATURE_ALGORITHM_ML_DSA_65:
        mechanism=HHSM_MECH_ML_DSA; variant=HHSM_MLDSA_65; break;
    case HTLS_PQ_SIGNATURE_ALGORITHM_ML_DSA_87:
        mechanism=HHSM_MECH_ML_DSA; variant=HHSM_MLDSA_87; break;
    case HTLS_PQ_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_128S:
        mechanism=HHSM_MECH_SLH_DSA; variant=HHSM_SLHDSA_SHA2_128S; break;
    case HTLS_PQ_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_128F:
        mechanism=HHSM_MECH_SLH_DSA; variant=HHSM_SLHDSA_SHA2_128F; break;
    case HTLS_PQ_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_128F:
        mechanism=HHSM_MECH_SLH_DSA; variant=HHSM_SLHDSA_SHAKE_128F; break;
    default:
        return false;
    }
    hhsm_mechanism_params_t params;
    hhsm_mechanism_params_init(&params);
    params.mechanism=mechanism;
    params.variant=variant;
    const hhsm_mechanism_t allowed[]={mechanism};
    return hsm_import_material(env,mechanism,&params,secret_key.data(),secret_key.size(),
                               HHSM_OBJECT_USAGE_SIGN,allowed,1U,"pq",out);
}

static bool make_pq_cert(TestCert &cert,htls_pq_signature_algorithm_t algorithm,
                         const std::vector<uint8_t> &public_key,const std::vector<uint8_t> &secret_key)
{
    static const uint8_t oid_prefix[8]={0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x03};
    uint8_t oid[9];
    memcpy(oid,oid_prefix,sizeof(oid_prefix));
    oid[8]=(uint8_t)(0x10+(unsigned int)algorithm);
    std::vector<uint8_t> oid_tlv(2,sizeof(uint8_t));
    oid_tlv[0]=0x06U;
    oid_tlv[1]=sizeof(oid);
    oid_tlv.insert(oid_tlv.end(),oid,oid+sizeof(oid));
    std::vector<uint8_t> algorithm_der=der_tlv(0x30U,oid_tlv);
    std::vector<uint8_t> bit_content(1U+public_key.size(),0U);
    if(!public_key.empty())
    {
        memcpy(bit_content.data()+1U,public_key.data(),public_key.size());
    }
    std::vector<uint8_t> bit_string=der_tlv(0x03U,bit_content);
    std::vector<uint8_t> spki_content;
    spki_content.insert(spki_content.end(),algorithm_der.begin(),algorithm_der.end());
    spki_content.insert(spki_content.end(),bit_string.begin(),bit_string.end());
    std::vector<uint8_t> spki=der_tlv(0x30U,spki_content);
    static const uint8_t version[]={0xa0,0x03,0x02,0x01,0x02};
    static const uint8_t serial[]={0x02,0x01,0x64};
    static const uint8_t name[]={
        0x30,0x14,0x31,0x12,0x30,0x10,0x06,0x03,0x55,0x04,0x03,0x0c,0x09,
        'l','o','c','a','l','h','o','s','t'
    };
    static const uint8_t not_before[]={0x17,0x0d,'2','6','0','1','0','1','0','0','0','0','0','0','Z'};
    static const uint8_t not_after[]={0x17,0x0d,'3','6','0','1','0','1','0','0','0','0','0','0','Z'};
    std::vector<uint8_t> validity_content;
    validity_content.insert(validity_content.end(),not_before,not_before+sizeof(not_before));
    validity_content.insert(validity_content.end(),not_after,not_after+sizeof(not_after));
    std::vector<uint8_t> validity=der_tlv(0x30U,validity_content);
    static const uint8_t san_content[]={
        0x30,0x0b,0x82,0x09,'l','o','c','a','l','h','o','s','t'
    };
    std::vector<uint8_t> ext_octet=der_tlv(0x04U,std::vector<uint8_t>(san_content,san_content+sizeof(san_content)));
    static const uint8_t san_oid[]={0x06,0x03,0x55,0x1d,0x11};
    std::vector<uint8_t> ext_content(sizeof(san_oid)+ext_octet.size());
    memcpy(ext_content.data(),san_oid,sizeof(san_oid));
    if(!ext_octet.empty())
    {
        memcpy(ext_content.data()+sizeof(san_oid),ext_octet.data(),ext_octet.size());
    }
    std::vector<uint8_t> extension=der_tlv(0x30U,ext_content);
    std::vector<uint8_t> extensions=der_tlv(0xa3U,der_tlv(0x30U,extension));
    std::vector<uint8_t> tbs_content;
    tbs_content.insert(tbs_content.end(),version,version+sizeof(version));
    tbs_content.insert(tbs_content.end(),serial,serial+sizeof(serial));
    tbs_content.insert(tbs_content.end(),algorithm_der.begin(),algorithm_der.end());
    tbs_content.insert(tbs_content.end(),name,name+sizeof(name));
    tbs_content.insert(tbs_content.end(),validity.begin(),validity.end());
    tbs_content.insert(tbs_content.end(),name,name+sizeof(name));
    tbs_content.insert(tbs_content.end(),spki.begin(),spki.end());
    tbs_content.insert(tbs_content.end(),extensions.begin(),extensions.end());
    std::vector<uint8_t> tbs=der_tlv(0x30U,tbs_content);
    hx509_private_key_t key;
    memset(&key,0,sizeof(key));
    hx509_signature_algorithm_t hx_alg=HX509_SIGNATURE_ALGORITHM_UNKNOWN;
    size_t signature_capacity=0U;
    switch(algorithm)
    {
    case HTLS_PQ_SIGNATURE_ALGORITHM_ML_DSA_44:
        key.ml_dsa_secret=secret_key.data();
        key.ml_dsa_secret_length=secret_key.size();
        hx_alg=HX509_SIGNATURE_ALGORITHM_ML_DSA_44;
        signature_capacity=HMLDSA44_SIGNATURE_BYTES;
        break;
    case HTLS_PQ_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_128S:
        key.slh_dsa_secret=secret_key.data();
        key.slh_dsa_secret_length=secret_key.size();
        hx_alg=HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_128S;
        signature_capacity=HSLHDSA_SHA2_128S_SIGNATURE_BYTES;
        break;
    default:
        return false;
    }
    std::vector<uint8_t> signature(signature_capacity,0U);
    size_t signature_length=signature.size();
    if(!hx509_tbs_sign(hx_alg,tbs.data(),tbs.size(),&key,signature.data(),&signature_length))
    {
        return false;
    }
    signature.resize(signature_length);
    std::vector<uint8_t> sig_bit_content(1U,0U);
    sig_bit_content.insert(sig_bit_content.end(),signature.begin(),signature.end());
    std::vector<uint8_t> sig_bit_string=der_tlv(0x03U,sig_bit_content);
    std::vector<uint8_t> cert_content;
    cert_content.insert(cert_content.end(),tbs.begin(),tbs.end());
    cert_content.insert(cert_content.end(),algorithm_der.begin(),algorithm_der.end());
    cert_content.insert(cert_content.end(),sig_bit_string.begin(),sig_bit_string.end());
    cert.der=der_tlv(0x30U,cert_content);
    return true;
}

static bool test_pq_hsm(void)
{
    HsmEnv env;
    CHECK(hsm_env_init(env));
    bool ok=true;
    {
        TestCert cert;
        std::vector<uint8_t> seed;
        CHECK(hex_to_bytes(hx509_pq_test_ml_dsa_44_seed,seed));
        std::vector<uint8_t> public_key(HMLDSA44_PUBLIC_KEY_BYTES);
        std::vector<uint8_t> secret_key(HMLDSA44_SECRET_KEY_BYTES);
        CHECK(hmldsa44_keypair_derand(public_key.data(),secret_key.data(),seed.data()));
        CHECK(make_pq_cert(cert,HTLS_PQ_SIGNATURE_ALGORITHM_ML_DSA_44,public_key,secret_key));
        hhsm_object_t *obj=NULL;
        CHECK(hsm_import_pq_key(env,HTLS_PQ_SIGNATURE_ALGORITHM_ML_DSA_44,secret_key,&obj));
        hx509_hsm_key_binding_t binding;
        hx509_hsm_key_binding_init(&binding,env.session,obj);
        ConfigOptions opt;
        opt.min_version=HTLS_VERSION_TLS13;
        opt.max_version=HTLS_VERSION_TLS13;
        opt.cipher=HTLS_CIPHER_AES_128_GCM_SHA256;
        opt.server_cert=&cert;
        opt.trust_anchor=&cert;
        opt.server_binding=&binding;
        ok=run_pair_handshake(opt)&&ok;
        opt.client_cert=&cert;
        opt.client_binding=&binding;
        opt.client_hsm=true;
        opt.client_trust_anchor=&cert;
        opt.require_client_cert=true;
        ok=run_pair_handshake(opt)&&ok;
    }
    {
        TestCert cert;
        std::vector<uint8_t> seed;
        CHECK(hex_to_bytes(hx509_pq_test_slh_dsa_sha2_128s_seed,seed));
        std::vector<uint8_t> public_key(HSLHDSA_SHA2_128S_PUBLIC_KEY_BYTES);
        std::vector<uint8_t> secret_key(HSLHDSA_SHA2_128S_SECRET_KEY_BYTES);
        CHECK(hslhdsa_sha2_128s_keypair_derand(public_key.data(),secret_key.data(),seed.data()));
        CHECK(make_pq_cert(cert,HTLS_PQ_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_128S,public_key,secret_key));
        hhsm_object_t *obj=NULL;
        CHECK(hsm_import_pq_key(env,HTLS_PQ_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_128S,secret_key,&obj));
        hx509_hsm_key_binding_t binding;
        hx509_hsm_key_binding_init(&binding,env.session,obj);
        ConfigOptions opt;
        opt.min_version=HTLS_VERSION_TLS13;
        opt.max_version=HTLS_VERSION_TLS13;
        opt.cipher=HTLS_CIPHER_AES_128_GCM_SHA256;
        opt.server_cert=&cert;
        opt.trust_anchor=&cert;
        opt.server_binding=&binding;
        ok=run_pair_handshake(opt)&&ok;
    }
    ok=hsm_env_destroy(env)&&ok;
    return ok;
}

static bool hsm_generate_stateful_key(HsmEnv &env,htls_hsm_stateful_algorithm_t algorithm,
                                      hhsm_object_t **out)
{
    hhsm_mechanism_params_t params;
    hhsm_mechanism_params_init(&params);
    hhsm_mechanism_t mechanism=HHSM_MECH_HSS;
    switch(algorithm)
    {
    case HTLS_HSM_STATEFUL_LMS:
        mechanism=HHSM_MECH_LMS;
        params.mechanism=HHSM_MECH_LMS;
        params.lms_type=HLMS_LMS_TYPE_SHA256_M32_H5;
        params.ots_type=HLMS_LMOTS_TYPE_SHA256_N32_W8;
        break;
    case HTLS_HSM_STATEFUL_HSS:
        mechanism=HHSM_MECH_HSS;
        params.mechanism=HHSM_MECH_HSS;
        params.hss_levels=1U;
        params.hss_lms_types[0]=HLMS_LMS_TYPE_SHA256_M32_H5;
        params.hss_ots_types[0]=HLMS_LMOTS_TYPE_SHA256_N32_W8;
        break;
    case HTLS_HSM_STATEFUL_XMSS:
        mechanism=HHSM_MECH_XMSS;
        params.mechanism=HHSM_MECH_XMSS;
        params.variant=HXMSS_OID_SHA2_10_256;
        break;
    default:
        return false;
    }
    const hhsm_mechanism_t allowed[]={mechanism};
    return hsm_generate_object(env,mechanism,HHSM_OBJECT_USAGE_SIGN,allowed,1U,&params,
                               "stateful",out);
}

static bool hsm_stateful_public_key(hhsm_object_t *object,std::vector<uint8_t> &public_key)
{
    std::vector<uint8_t> blob(65536U,0U);
    size_t blob_length=0U;
    if(hhsm_object_export_public_key(object,blob.data(),blob.size(),&blob_length)!=HHSM_OK)
    {
        return false;
    }
    blob.resize(blob_length);
    return hsm_blob_field(blob,2U,public_key)&&!public_key.empty();
}

static bool hsm_stateful_spki_from_public_key(const std::vector<uint8_t> &public_key,std::vector<uint8_t> &spki)
{
    if(public_key.empty()) return false;
    static const uint8_t oid[]={0x06,0x0b,0x2a,0x86,0x48,0x86,0xf7,0x0d,0x01,0x09,0x10,0x03,0x11};
    std::vector<uint8_t> oid_tlv(oid,oid+sizeof(oid));
    std::vector<uint8_t> algorithm=der_tlv(0x30U,oid_tlv);
    std::vector<uint8_t> bit_content(1U+public_key.size(),0U);
    if(!public_key.empty())
    {
        memcpy(bit_content.data()+1U,public_key.data(),public_key.size());
    }
    std::vector<uint8_t> bit_string=der_tlv(0x03U,bit_content);
    std::vector<uint8_t> content;
    content.insert(content.end(),algorithm.begin(),algorithm.end());
    content.insert(content.end(),bit_string.begin(),bit_string.end());
    spki=der_tlv(0x30U,content);
    return true;
}

static bool hsm_stateful_spki(hhsm_object_t *object,std::vector<uint8_t> &spki)
{
    std::vector<uint8_t> public_key;
    return hsm_stateful_public_key(object,public_key)&&hsm_stateful_spki_from_public_key(public_key,spki);
}

static bool test_stateful_hsm(void)
{
    TestCert ca_cert;
    CHECK(make_rsa_cert(ca_cert,"HSM Stateful CA","localhost",true));
    const htls_hsm_stateful_algorithm_t algorithms[]={
        HTLS_HSM_STATEFUL_LMS,HTLS_HSM_STATEFUL_HSS,HTLS_HSM_STATEFUL_XMSS
    };
    for(size_t i=0;i<sizeof(algorithms)/sizeof(algorithms[0]);i++)
    {
        HsmEnv env;
        CHECK(hsm_env_init(env));
        hhsm_object_t *obj=NULL;
        CHECK(hsm_generate_stateful_key(env,algorithms[i],&obj));
        std::vector<uint8_t> spki;
        CHECK(hsm_stateful_spki(obj,spki));
        TestCert leaf_cert;
        CHECK(make_custom_leaf_cert(leaf_cert,ca_cert,spki,(long)(50+i),"localhost"));
        hx509_hsm_key_binding_t binding;
        hx509_hsm_key_binding_init(&binding,env.session,obj);
        ConfigOptions opt;
        opt.min_version=HTLS_VERSION_TLS13;
        opt.max_version=HTLS_VERSION_TLS13;
        opt.cipher=HTLS_CIPHER_AES_128_GCM_SHA256;
        opt.server_cert=&leaf_cert;
        opt.trust_anchor=&ca_cert;
        opt.server_binding=&binding;
        opt.server_stateful=algorithms[i];
        opt.client_stateful=algorithms[i];
        bool ok=run_pair_handshake(opt);
        hhsm_stateful_signature_info_t info;
        ok=(hhsm_object_stateful_signature_info(obj,&info)==HHSM_OK)
           &&(info.leaf_index==1U)&&ok;
        ok=hsm_env_destroy(env)&&ok;
        if(!ok) return false;
    }
    /* 状态写入失败与CAS冲突：失败关闭且不得输出签名或推进状态。 */
    const uint32_t faults[]={HHSM_MOCK_FAIL_STATE_WRITE,HHSM_MOCK_FAIL_STATE_CONFLICT};
    const hhsm_error_t expected[]={HHSM_ERR_PROVIDER_FAILURE,HHSM_ERR_CONFLICT};
    for(size_t fi=0;fi<sizeof(faults)/sizeof(faults[0]);fi++)
    {
        HsmEnv mock;
        CHECK(hsm_env_init(mock,true,faults[fi]));
        hhsm_object_t *obj=NULL;
        CHECK(hsm_generate_stateful_key(mock,HTLS_HSM_STATEFUL_LMS,&obj));
        std::vector<uint8_t> spki;
        CHECK(hsm_stateful_spki(obj,spki));
        TestCert leaf_cert;
        CHECK(make_custom_leaf_cert(leaf_cert,ca_cert,spki,71,"localhost"));
        hx509_hsm_key_binding_t binding;
        hx509_hsm_key_binding_init(&binding,mock.session,obj);
        ConfigOptions opt;
        opt.min_version=HTLS_VERSION_TLS13;
        opt.max_version=HTLS_VERSION_TLS13;
        opt.cipher=HTLS_CIPHER_AES_128_GCM_SHA256;
        opt.server_cert=&leaf_cert;
        opt.trust_anchor=&ca_cert;
        opt.server_binding=&binding;
        opt.server_stateful=HTLS_HSM_STATEFUL_LMS;
        opt.client_stateful=HTLS_HSM_STATEFUL_LMS;
        bool ok=run_pair_expect_fail(opt,HTLS_ERROR_HSM,expected[fi]);
        hhsm_stateful_signature_info_t info;
        ok=(hhsm_object_stateful_signature_info(obj,&info)==HHSM_OK)
           &&(info.leaf_index==0U)&&(info.state_generation==0U)&&ok;
        ok=hsm_env_destroy(mock)&&ok;
        if(!ok) return false;
    }
    cert_free(ca_cert);
    return true;
}

struct VerifyCertExpect
{
    const std::vector<uint8_t> *der=NULL;
    bool called=false;
    bool matched=false;
};

static bool verify_cert_expect_cb(htls_context_t *context,const uint8_t *certificate,size_t certificate_length,void *usr)
{
    (void)context;
    VerifyCertExpect *expect=(VerifyCertExpect *)usr;
    if((expect==NULL)||(expect->der==NULL)||(certificate==NULL)) return false;
    expect->called=true;
    expect->matched=(expect->der->size()==certificate_length)
                    && (memcmp(expect->der->data(),certificate,certificate_length)==0);
    return true;
}

static bool test_stateful_store_sni(void)
{
    TestCert ca_cert;
    TestCert rsa_cert;
    TestCert ec_cert;
    CHECK(make_rsa_cert(ca_cert,"Stateful Store CA","localhost",true));
    CHECK(make_rsa_cert(rsa_cert,"other.example","other.example"));
    CHECK(make_ec_cert(ec_cert,HTLS_EC_CURVE_P256,NID_X9_62_prime256v1,"localhost","localhost"));
    const htls_hsm_stateful_algorithm_t algorithms[]={
        HTLS_HSM_STATEFUL_LMS,HTLS_HSM_STATEFUL_HSS,HTLS_HSM_STATEFUL_XMSS
    };
    for(size_t i=0;i<sizeof(algorithms)/sizeof(algorithms[0]);i++)
    {
        HsmEnv env;
        CHECK(hsm_env_init(env));
        hhsm_object_t *stateful_obj=NULL;
        hhsm_object_t *rsa_obj=NULL;
        CHECK(hsm_generate_stateful_key(env,algorithms[i],&stateful_obj));
        CHECK(hsm_import_rsa(env,rsa_cert,&rsa_obj,"store-rsa"));
        std::vector<uint8_t> spki;
        CHECK(hsm_stateful_spki(stateful_obj,spki));
        TestCert leaf_cert;
        CHECK(make_custom_leaf_cert(leaf_cert,ca_cert,spki,(long)(90+i),"stateful.example"));
        hx509_hsm_key_binding_t stateful_binding;
        hx509_hsm_key_binding_t rsa_binding;
        hx509_hsm_key_binding_init(&stateful_binding,env.session,stateful_obj);
        hx509_hsm_key_binding_init(&rsa_binding,env.session,rsa_obj);
        htls_certificate_store_t *store=htls_certificate_store_create(4);
        CHECK(store!=NULL);
        htls_server_certificate_t entry;
        memset(&entry,0,sizeof(entry));
        entry.certificate=rsa_cert.der.data();
        entry.certificate_length=rsa_cert.der.size();
        htls_server_certificate_set_hsm_binding(&entry,&rsa_binding,HTLS_HSM_STATEFUL_NONE);
        CHECK(htls_certificate_store_add_server_certificate(store,&entry));
        memset(&entry,0,sizeof(entry));
        entry.server_name="stateful.example";
        entry.certificate=leaf_cert.der.data();
        entry.certificate_length=leaf_cert.der.size();
        htls_server_certificate_set_hsm_binding(&entry,&stateful_binding,HTLS_HSM_STATEFUL_NONE);
        CHECK(htls_certificate_store_add_server_certificate(store,&entry));
        CHECK(htls_certificate_store_build_chains(store));
        VerifyCertExpect expect;
        expect.der=&leaf_cert.der;
        ConfigOptions opt;
        opt.min_version=HTLS_VERSION_TLS13;
        opt.max_version=HTLS_VERSION_TLS13;
        opt.cipher=HTLS_CIPHER_AES_128_GCM_SHA256;
        opt.server_hsm=false;
        opt.store=store;
        opt.server_name="stateful.example";
        opt.trust_anchor=&ca_cert;
        opt.verify_callback=verify_cert_expect_cb;
        opt.verify_usr=&expect;
        bool ok=run_pair_handshake(opt);
        hhsm_stateful_signature_info_t info;
        ok=(hhsm_object_stateful_signature_info(stateful_obj,&info)==HHSM_OK)
           &&(info.leaf_index==1U)&&expect.called&&expect.matched&&ok;
        /* 其他SNI应选默认RSA证书且不推进有状态密钥状态。 */
        VerifyCertExpect default_expect;
        default_expect.der=&rsa_cert.der;
        opt.server_name="other.example";
        opt.trust_anchor=&rsa_cert;
        opt.verify_usr=&default_expect;
        ok=run_pair_handshake(opt)&&ok;
        ok=(hhsm_object_stateful_signature_info(stateful_obj,&info)==HHSM_OK)
           &&(info.leaf_index==1U)&&default_expect.called&&default_expect.matched&&ok;
        if(i==0)
        {
            /* 存储中仅有带SNI的有状态证书条目时也可按SNI完成握手。 */
            htls_certificate_store_t *only_store=htls_certificate_store_create(2);
            ok=(only_store!=NULL)&&ok;
            if(only_store!=NULL)
            {
                memset(&entry,0,sizeof(entry));
                entry.server_name="stateful.example";
                entry.certificate=leaf_cert.der.data();
                entry.certificate_length=leaf_cert.der.size();
                htls_server_certificate_set_hsm_binding(&entry,&stateful_binding,HTLS_HSM_STATEFUL_NONE);
                ok=htls_certificate_store_add_server_certificate(only_store,&entry)&&ok;
                ok=htls_certificate_store_build_chains(only_store)&&ok;
                VerifyCertExpect only_expect;
                only_expect.der=&leaf_cert.der;
                opt.store=only_store;
                opt.server_name="stateful.example";
                opt.trust_anchor=&ca_cert;
                opt.verify_callback=verify_cert_expect_cb;
                opt.verify_usr=&only_expect;
                opt.client_sig_algs=NULL;
                opt.client_sig_alg_count=0;
                ok=run_pair_handshake(opt)&&ok;
                ok=(hhsm_object_stateful_signature_info(stateful_obj,&info)==HHSM_OK)
                   &&(info.leaf_index==2U)&&only_expect.called&&only_expect.matched&&ok;
                htls_certificate_store_free(only_store);
                opt.store=store;
            }
        }
        /* 同名条目存在但客户端能力不兼容时不得回退到默认证书。 */
        const uint16_t rsa_only[]={
            HTLS_SIGNATURE_ALGORITHM_RSA_PSS_RSAE_SHA256,
            HTLS_SIGNATURE_ALGORITHM_RSA_SHA256
        };
        opt.server_name="stateful.example";
        opt.trust_anchor=&ca_cert;
        opt.verify_callback=NULL;
        opt.verify_usr=NULL;
        opt.client_sig_algs=rsa_only;
        opt.client_sig_alg_count=sizeof(rsa_only)/sizeof(rsa_only[0]);
        ok=run_pair_expect_fail(opt,HTLS_ERROR_BAD_CERTIFICATE,HHSM_OK)&&ok;
        htls_certificate_store_free(store);
        ok=hsm_env_destroy(env)&&ok;
        cert_free(leaf_cert);
        if(!ok) return false;
    }
    cert_free(ca_cert);
    cert_free(rsa_cert);
    cert_free(ec_cert);
    return true;
}

static bool test_stateful_store_mixed_selection(void)
{
    TestCert ca_cert;
    TestCert rsa_cert;
    TestCert ec_cert;
    CHECK(make_rsa_cert(ca_cert,"Stateful Mixed CA","localhost",true));
    CHECK(make_rsa_cert(rsa_cert,"localhost","localhost"));
    CHECK(make_ec_cert(ec_cert,HTLS_EC_CURVE_P256,NID_X9_62_prime256v1,"localhost","localhost"));
    HsmEnv env;
    CHECK(hsm_env_init(env));
    hhsm_object_t *stateful_obj=NULL;
    hhsm_object_t *rsa_obj=NULL;
    hhsm_object_t *ec_obj=NULL;
    CHECK(hsm_generate_stateful_key(env,HTLS_HSM_STATEFUL_LMS,&stateful_obj));
    CHECK(hsm_import_rsa(env,rsa_cert,&rsa_obj,"mixed-rsa"));
    CHECK(hsm_import_ec(env,ec_cert,&ec_obj,"mixed-ec"));
    std::vector<uint8_t> spki;
    CHECK(hsm_stateful_spki(stateful_obj,spki));
    TestCert stateful_cert;
    CHECK(make_custom_leaf_cert(stateful_cert,ca_cert,spki,120,"localhost"));
    hx509_hsm_key_binding_t stateful_binding,rsa_binding,ec_binding;
    hx509_hsm_key_binding_init(&stateful_binding,env.session,stateful_obj);
    hx509_hsm_key_binding_init(&rsa_binding,env.session,rsa_obj);
    hx509_hsm_key_binding_init(&ec_binding,env.session,ec_obj);
    htls_certificate_store_t *store=htls_certificate_store_create(4);
    CHECK(store!=NULL);
    htls_server_certificate_t entry;
    memset(&entry,0,sizeof(entry));
    entry.server_name="localhost";
    entry.certificate=stateful_cert.der.data();
    entry.certificate_length=stateful_cert.der.size();
    htls_server_certificate_set_hsm_binding(&entry,&stateful_binding,HTLS_HSM_STATEFUL_LMS);
    CHECK(htls_certificate_store_add_server_certificate(store,&entry));
    memset(&entry,0,sizeof(entry));
    entry.server_name="localhost";
    entry.certificate=rsa_cert.der.data();
    entry.certificate_length=rsa_cert.der.size();
    htls_server_certificate_set_hsm_binding(&entry,&rsa_binding,HTLS_HSM_STATEFUL_NONE);
    CHECK(htls_certificate_store_add_server_certificate(store,&entry));
    memset(&entry,0,sizeof(entry));
    entry.server_name="localhost";
    entry.certificate=ec_cert.der.data();
    entry.certificate_length=ec_cert.der.size();
    htls_server_certificate_set_hsm_binding(&entry,&ec_binding,HTLS_HSM_STATEFUL_NONE);
    CHECK(htls_certificate_store_add_server_certificate(store,&entry));
    memset(&entry,0,sizeof(entry));
    entry.certificate=rsa_cert.der.data();
    entry.certificate_length=rsa_cert.der.size();
    htls_server_certificate_set_hsm_binding(&entry,&rsa_binding,HTLS_HSM_STATEFUL_NONE);
    CHECK(htls_certificate_store_add_server_certificate(store,&entry));
    CHECK(htls_certificate_store_build_chains(store));
    static const uint16_t rsa_sigalgs[]={
        HTLS_SIGNATURE_ALGORITHM_RSA_PSS_RSAE_SHA256,
        HTLS_SIGNATURE_ALGORITHM_RSA_SHA256
    };
    static const uint16_t ec_sigalgs[]={
        HTLS_SIGNATURE_ALGORITHM_ECDSA_SHA256
    };
    static const uint16_t lms_sigalgs[]={
        HTLS_SIGNATURE_SCHEME_HSM_LMS
    };
    struct SelectionCase
    {
        const uint16_t *sigalgs;
        size_t count;
        const std::vector<uint8_t> *expected;
        const TestCert *trust_anchor;
    };
    const SelectionCase cases[]={
        {rsa_sigalgs,sizeof(rsa_sigalgs)/sizeof(rsa_sigalgs[0]),&rsa_cert.der,&rsa_cert},
        {ec_sigalgs,sizeof(ec_sigalgs)/sizeof(ec_sigalgs[0]),&ec_cert.der,&ec_cert},
        {lms_sigalgs,sizeof(lms_sigalgs)/sizeof(lms_sigalgs[0]),&stateful_cert.der,&ca_cert}
    };
    bool ok=true;
    for(size_t i=0;i<sizeof(cases)/sizeof(cases[0]);i++)
    {
        VerifyCertExpect expect;
        expect.der=cases[i].expected;
        ConfigOptions opt;
        opt.min_version=HTLS_VERSION_TLS13;
        opt.max_version=HTLS_VERSION_TLS13;
        opt.cipher=HTLS_CIPHER_AES_128_GCM_SHA256;
        opt.server_hsm=false;
        opt.store=store;
        opt.server_name="localhost";
        opt.trust_anchor=cases[i].trust_anchor;
        opt.client_sig_algs=cases[i].sigalgs;
        opt.client_sig_alg_count=cases[i].count;
        opt.verify_callback=verify_cert_expect_cb;
        opt.verify_usr=&expect;
        ok=run_pair_handshake(opt)&&ok;
        ok=expect.called&&expect.matched&&ok;
        if(!ok) break;
    }
    ok=hsm_env_destroy(env)&&ok;
    htls_certificate_store_free(store);
    cert_free(ca_cert);
    cert_free(rsa_cert);
    cert_free(ec_cert);
    cert_free(stateful_cert);
    return ok;
}

static bool test_stateful_mtls(void)
{
    TestCert ca_cert;
    TestCert rsa_cert;
    CHECK(make_rsa_cert(ca_cert,"Stateful MTLS CA","localhost",true));
    CHECK(make_rsa_cert(rsa_cert,"localhost","localhost"));
    const htls_hsm_stateful_algorithm_t algorithms[]={
        HTLS_HSM_STATEFUL_LMS,HTLS_HSM_STATEFUL_HSS,HTLS_HSM_STATEFUL_XMSS
    };
    for(size_t i=0;i<sizeof(algorithms)/sizeof(algorithms[0]);i++)
    {
        HsmEnv env;
        CHECK(hsm_env_init(env));
        hhsm_object_t *server_obj=NULL;
        hhsm_object_t *client_obj=NULL;
        CHECK(hsm_import_rsa(env,rsa_cert,&server_obj,"mtls-server"));
        CHECK(hsm_generate_stateful_key(env,algorithms[i],&client_obj));
        std::vector<uint8_t> spki;
        CHECK(hsm_stateful_spki(client_obj,spki));
        TestCert client_cert;
        CHECK(make_custom_leaf_cert(client_cert,ca_cert,spki,(long)(140+i),"client"));
        hx509_hsm_key_binding_t server_binding,client_binding;
        hx509_hsm_key_binding_init(&server_binding,env.session,server_obj);
        hx509_hsm_key_binding_init(&client_binding,env.session,client_obj);
        ConfigOptions opt;
        opt.min_version=HTLS_VERSION_TLS13;
        opt.max_version=HTLS_VERSION_TLS13;
        opt.cipher=HTLS_CIPHER_AES_128_GCM_SHA256;
        opt.server_cert=&rsa_cert;
        opt.trust_anchor=&rsa_cert;
        opt.server_binding=&server_binding;
        opt.client_cert=&client_cert;
        opt.client_binding=&client_binding;
        opt.client_hsm=true;
        opt.client_stateful=algorithms[i];
        opt.client_trust_anchor=&ca_cert;
        opt.require_client_cert=true;
        bool ok=run_pair_handshake(opt);
        hhsm_stateful_signature_info_t info;
        ok=(hhsm_object_stateful_signature_info(client_obj,&info)==HHSM_OK)
           &&(info.leaf_index==1U)&&ok;
        ok=hsm_env_destroy(env)&&ok;
        cert_free(client_cert);
        if(!ok) return false;
    }
    /* 反向：服务端有状态证书，普通客户端不配置任何有状态私钥。 */
    for(size_t i=0;i<sizeof(algorithms)/sizeof(algorithms[0]);i++)
    {
        HsmEnv env;
        CHECK(hsm_env_init(env));
        hhsm_object_t *server_obj=NULL;
        CHECK(hsm_generate_stateful_key(env,algorithms[i],&server_obj));
        std::vector<uint8_t> spki;
        CHECK(hsm_stateful_spki(server_obj,spki));
        TestCert server_cert;
        CHECK(make_custom_leaf_cert(server_cert,ca_cert,spki,(long)(160+i),"localhost"));
        hx509_hsm_key_binding_t server_binding;
        hx509_hsm_key_binding_init(&server_binding,env.session,server_obj);
        ConfigOptions opt;
        opt.min_version=HTLS_VERSION_TLS13;
        opt.max_version=HTLS_VERSION_TLS13;
        opt.cipher=HTLS_CIPHER_AES_128_GCM_SHA256;
        opt.server_cert=&server_cert;
        opt.trust_anchor=&ca_cert;
        opt.server_binding=&server_binding;
        opt.server_stateful=algorithms[i];
        bool ok=run_pair_handshake(opt);
        hhsm_stateful_signature_info_t info;
        ok=(hhsm_object_stateful_signature_info(server_obj,&info)==HHSM_OK)
           &&(info.leaf_index==1U)&&ok;
        ok=hsm_env_destroy(env)&&ok;
        cert_free(server_cert);
        if(!ok) return false;
    }
    /* XMSS签名的证书链配合signature_algorithms_cert 0xFE03。 */
    {
        HsmEnv env;
        CHECK(hsm_env_init(env));
        hhsm_object_t *server_obj=NULL;
        CHECK(hsm_generate_stateful_key(env,HTLS_HSM_STATEFUL_XMSS,&server_obj));
        std::vector<uint8_t> public_key;
        CHECK(hsm_stateful_public_key(server_obj,public_key));
        std::vector<uint8_t> spki;
        CHECK(hsm_stateful_spki_from_public_key(public_key,spki));
        TestCert server_cert;
        CHECK(make_xmss_signed_leaf_cert(server_cert,ca_cert,spki,180,"localhost"));
        hx509_hsm_key_binding_t server_binding;
        hx509_hsm_key_binding_init(&server_binding,env.session,server_obj);
        static const uint16_t cert_sigalgs[]={HTLS_SIGNATURE_SCHEME_HSM_XMSS};
        ConfigOptions opt;
        opt.min_version=HTLS_VERSION_TLS13;
        opt.max_version=HTLS_VERSION_TLS13;
        opt.cipher=HTLS_CIPHER_AES_128_GCM_SHA256;
        opt.server_cert=&server_cert;
        opt.server_binding=&server_binding;
        opt.server_stateful=HTLS_HSM_STATEFUL_XMSS;
        opt.verify_mode=HTLS_VERIFY_NONE;
        opt.client_cert_sig_algs=cert_sigalgs;
        opt.client_cert_sig_alg_count=sizeof(cert_sigalgs)/sizeof(cert_sigalgs[0]);
        bool ok=run_pair_handshake(opt);
        hhsm_stateful_signature_info_t info;
        ok=(hhsm_object_stateful_signature_info(server_obj,&info)==HHSM_OK)
           &&(info.leaf_index==1U)&&ok;
        ok=hsm_env_destroy(env)&&ok;
        cert_free(server_cert);
        if(!ok) return false;
    }
    cert_free(ca_cert);
    cert_free(rsa_cert);
    return true;
}

static bool test_pkcs11_mock_hsm(void)
{
#if HHSM_PKCS11_ENABLE
    TestCert rsa_cert;
    CHECK(make_rsa_cert(rsa_cert));
    hhsm_pkcs11_mock_reset();
    hhsm_runtime_config_t runtime;
    hhsm_runtime_config_init(&runtime);
    HsmEnv env;
    memset(&env,0,sizeof(env));
    env.mock=true;
    CHECK(hhsm_context_create(&runtime,&env.context)==HHSM_OK);
    hhsm_pkcs11_config_t config;
    hhsm_pkcs11_config_init(&config);
    config.functions=hhsm_pkcs11_mock_function_list();
    CHECK(hhsm_pkcs11_provider_create(env.context,&config,&env.provider)==HHSM_OK);
    hhsm_session_open_params_t open_params;
    hhsm_session_open_params_init(&open_params);
    open_params.slot_id=0U;
    open_params.flags=HHSM_SESSION_FLAG_READ_WRITE;
    CHECK(hhsm_session_open(env.provider,&open_params,&env.session)==HHSM_OK);
    const uint8_t pin[]={'1','2','3','4'};
    CHECK(hhsm_session_login(env.session,HHSM_ROLE_USER,pin,sizeof(pin))==HHSM_OK);
    hhsm_object_t *obj=NULL;
    CHECK(hsm_import_rsa(env,rsa_cert,&obj,"pkcs11-rsa"));
    hx509_hsm_key_binding_t binding;
    hx509_hsm_key_binding_init(&binding,env.session,obj);
    ConfigOptions opt;
    opt.min_version=HTLS_VERSION_TLS12;
    opt.max_version=HTLS_VERSION_TLS12;
    opt.cipher=HTLS_CIPHER_ECDHE_RSA_AES128_GCM_SHA256;
    opt.server_cert=&rsa_cert;
    opt.trust_anchor=&rsa_cert;
    opt.server_binding=&binding;
    htls_tls_config_t check_config;
    config_init_server(check_config,opt);
    htls_tls_config_set_io(&check_config,memory_read,memory_write,NULL);
    bool ok=(check_config.hsm_key==&binding)&&htls_tls_config_check(&check_config);
    /* PKCS#11 provider签名故障必须映射为HSM失败并关闭握手。 */
    hhsm_pkcs11_mock_set_fault(HHSM_PKCS11_MOCK_FAULT_SIGN);
    ok=run_pair_expect_fail(opt,HTLS_ERROR_HSM,HHSM_ERR_PROVIDER_FAILURE)&&ok;
    opt.min_version=HTLS_VERSION_TLS13;
    opt.max_version=HTLS_VERSION_TLS13;
    opt.cipher=HTLS_CIPHER_AES_128_GCM_SHA256;
    ok=run_pair_expect_fail(opt,HTLS_ERROR_HSM,HHSM_ERR_PROVIDER_FAILURE)&&ok;
    hhsm_pkcs11_mock_set_fault(0U);
    ok=hsm_env_destroy(env)&&ok;
    hhsm_pkcs11_mock_reset();
    cert_free(rsa_cert);
    return ok;
#else
    printf("pkcs11 mock: disabled at compile time\r\n");
    return true;
#endif
}

static bool test_credentials_hsm_api(void)
{
    TestCert cert;
    HsmEnv env;
    CHECK(make_rsa_cert(cert));
    CHECK(hsm_env_init(env));
    hhsm_object_t *obj=NULL;
    CHECK(hsm_import_rsa(env,cert,&obj));
    hx509_hsm_key_binding_t binding;
    hx509_hsm_key_binding_init(&binding,env.session,obj);
    htls_credentials_t *credentials=htls_credentials_create();
    CHECK(credentials!=NULL);
    htls_tls_config_t config;
    htls_tls_config_init(&config,HTLS_ROLE_SERVER,HTLS_TLS_PROFILE_FULL);
    config.certificate=cert.der.data();
    config.certificate_length=cert.der.size();
    config.rsa_n=cert.rsa_n.data();
    config.rsa_n_length=cert.rsa_n.size();
    config.rsa_e=cert.rsa_e.data();
    config.rsa_e_length=cert.rsa_e.size();
    config.rsa_d=cert.rsa_d.data();
    config.rsa_d_length=cert.rsa_d.size();
    config.min_version=HTLS_VERSION_TLS13;
    config.max_version=HTLS_VERSION_TLS13;
    config.single_cipher_suite=HTLS_CIPHER_AES_128_GCM_SHA256;
    htls_tls_config_set_io(&config,memory_read,memory_write,NULL);
    htls_credentials_set_hsm_binding(credentials,&binding,HTLS_HSM_STATEFUL_NONE);
    bool ok=htls_tls_config_set_credentials(&config,credentials)
            &&(config.hsm_key==&binding)
            &&(config.hsm_stateful_algorithm==HTLS_HSM_STATEFUL_NONE)
            &&htls_tls_config_check(&config);
    htls_credentials_set_hsm_binding(credentials,NULL,HTLS_HSM_STATEFUL_NONE);
    ok=htls_tls_config_set_credentials(&config,credentials)
       &&(config.hsm_key==NULL)
       &&(config.hsm_stateful_algorithm==HTLS_HSM_STATEFUL_NONE)
       &&htls_tls_config_check(&config)&&ok;
    htls_credentials_free(credentials);
    ok=hsm_env_destroy(env)&&ok;
    cert_free(cert);
    return ok;
}

static bool test_default_path_regression(void)
{
    TestCert rsa_cert;
    TestCert ec_cert;
    CHECK(make_rsa_cert(rsa_cert));
    CHECK(make_ec_cert(ec_cert));
    ConfigOptions opt;
    opt.min_version=HTLS_VERSION_TLS12;
    opt.max_version=HTLS_VERSION_TLS12;
    opt.cipher=HTLS_CIPHER_ECDHE_RSA_AES128_GCM_SHA256;
    opt.server_cert=&rsa_cert;
    opt.trust_anchor=&rsa_cert;
    bool ok=run_pair_handshake(opt);
    opt.min_version=HTLS_VERSION_TLS13;
    opt.max_version=HTLS_VERSION_TLS13;
    opt.cipher=HTLS_CIPHER_AES_128_GCM_SHA256;
    ok=run_pair_handshake(opt)&&ok;
    opt.min_version=HTLS_VERSION_TLS12;
    opt.max_version=HTLS_VERSION_TLS12;
    opt.cipher=HTLS_CIPHER_ECDHE_ECDSA_AES128_GCM_SHA256;
    opt.server_cert=&ec_cert;
    opt.trust_anchor=&ec_cert;
    ok=run_pair_handshake(opt)&&ok;
    opt.min_version=HTLS_VERSION_TLS13;
    opt.max_version=HTLS_VERSION_TLS13;
    opt.cipher=HTLS_CIPHER_AES_128_GCM_SHA256;
    ok=run_pair_handshake(opt)&&ok;
    cert_free(rsa_cert);
    cert_free(ec_cert);
    return ok;
}

int main(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    struct Entry
    {
        const char *name;
        bool (*run)(void);
    };
    const Entry entries[]={
        {"rsa_tls12",test_rsa_tls12},
        {"rsa_tls13",test_rsa_tls13},
        {"ecdsa_tls12_tls13",test_ecdsa_tls12_tls13},
        {"eddsa_tls13",test_eddsa_tls13},
        {"ed448_hsm",test_ed448_hsm},
        {"dsa_sm2_hsm",test_dsa_sm2_hsm},
        {"mtls_tls12_tls13",test_mtls_tls12_tls13},
        {"pha_tls13",test_pha_tls13},
        {"sni_store_tls12_tls13",test_sni_store_tls12_tls13},
        {"policy_no_fallback",test_policy_no_fallback},
        {"wrong_key_type_fails_closed",test_wrong_key_type_fails_closed},
        {"hsm_rsa_padding_failure",test_hsm_rsa_padding_failure},
        {"nonblocking_and_write_retry",test_nonblocking_and_write_retry},
        {"dtls_hsm",test_dtls_hsm},
        {"quic_hsm",test_quic_hsm},
        {"static_ecdh_hsm",test_static_ecdh_hsm},
        {"static_dh_hsm",test_static_dh_hsm},
        {"gost_hsm",test_gost_hsm},
        {"pq_hsm",test_pq_hsm},
        {"stateful_hsm",test_stateful_hsm},
        {"stateful_store_sni",test_stateful_store_sni},
        {"stateful_store_mixed_selection",test_stateful_store_mixed_selection},
        {"stateful_mtls",test_stateful_mtls},
        {"pkcs11_mock_hsm",test_pkcs11_mock_hsm},
        {"credentials_hsm_api",test_credentials_hsm_api},
        {"default_path_regression",test_default_path_regression}
    };
    bool ok=true;
    for(size_t i=0;i<sizeof(entries)/sizeof(entries[0]);i++)
    {
        bool passed=entries[i].run();
        printf("%s: %s\r\n",entries[i].name,passed?"ok":"failed");
        fflush(stdout);
        ok=ok&&passed;
    }
    printf("htls_hsm_test: %s\r\n",ok?"ok":"failed");
    return ok?0:1;
}
