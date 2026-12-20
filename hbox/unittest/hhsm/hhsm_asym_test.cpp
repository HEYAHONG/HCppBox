/*
 * hbox 单元测试
 * HSM传统非对称签名/验签/加解密机制与密钥策略测试。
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
            fprintf(stderr,"hhsm_asym_test: %s:%d: %s\r\n",__FILE__,__LINE__,#cond); \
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

struct Env
{
    hhsm_context_t *context;
    hhsm_provider_t *provider;
    hhsm_session_t *session;
};

static bool env_init(Env *env)
{
    memset(env,0,sizeof(*env));
    hhsm_runtime_config_t runtime;
    hhsm_runtime_config_init(&runtime);
    if(hhsm_context_create(&runtime,&env->context)!=HHSM_OK) return false;
    hhsm_soft_config_t cfg;
    hhsm_soft_config_init(&cfg);
    if(hhsm_soft_provider_create(env->context,&cfg,&env->provider)!=HHSM_OK) return false;
    const uint8_t so_pin[]={'S','O','P','I','N','1'};
    const uint8_t user_pin[]={'U','S','E','R','1'};
    if(hhsm_token_init(env->provider,0U,so_pin,sizeof(so_pin),"AsymTok")!=HHSM_OK) return false;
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
        uint32_t usage,const hhsm_mechanism_t *allowed,uint32_t allowed_count,const char *label,
        const uint8_t *material,size_t material_length,hhsm_object_t **out)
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
    tmpl.material=material;
    tmpl.material_length=material_length;
    return hhsm_object_import(env->session,&tmpl,out)==HHSM_OK;
}

static bool import_public_export(Env *env,hhsm_object_t *private_object,hhsm_object_class_t object_class,
        hhsm_mechanism_t algorithm,uint32_t usage,const hhsm_mechanism_t *allowed,uint32_t allowed_count,
        const char *label,hhsm_object_t **out_public)
{
    uint8_t public_data[4096];
    size_t public_length=0U;
    if(hhsm_object_export_public_key(private_object,public_data,sizeof(public_data),&public_length)!=HHSM_OK)
    {
        return false;
    }
    return import_key(env,object_class,algorithm,usage,allowed,allowed_count,label,public_data,public_length,out_public);
}

static hhsm_error_t sign_message(Env *env,hhsm_object_t *key,const hhsm_mechanism_params_t *base_params,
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

static hhsm_error_t verify_message(Env *env,hhsm_object_t *key,const hhsm_mechanism_params_t *base_params,
        const uint8_t *message,size_t message_length,const uint8_t *signature,size_t signature_length,
        uint8_t *output,size_t output_capacity,size_t *output_length)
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
    req.output=output;
    req.output_capacity=output_capacity;
    req.output_length=output_length;
    return hhsm_object_use(key,&req);
}

static hhsm_error_t public_encrypt(Env *env,hhsm_object_t *key,const hhsm_mechanism_params_t *base_params,
        const uint8_t *plaintext,size_t plaintext_length,uint8_t *ciphertext,size_t capacity,size_t *ciphertext_length)
{
    hhsm_mechanism_params_t params=*base_params;
    params.kind=HHSM_OPERATION_KIND_ENCRYPT;
    hhsm_object_operation_request_t req;
    hhsm_object_operation_request_init(&req);
    req.kind=HHSM_OPERATION_KIND_ENCRYPT;
    req.mechanism=params.mechanism;
    req.parameters=&params;
    req.input=plaintext;
    req.input_length=plaintext_length;
    req.output=ciphertext;
    req.output_capacity=capacity;
    req.output_length=ciphertext_length;
    return hhsm_object_use(key,&req);
}

static hhsm_error_t private_decrypt(Env *env,hhsm_object_t *key,const hhsm_mechanism_params_t *base_params,
        const uint8_t *ciphertext,size_t ciphertext_length,uint8_t *plaintext,size_t capacity,size_t *plaintext_length)
{
    hhsm_mechanism_params_t params=*base_params;
    params.kind=HHSM_OPERATION_KIND_DECRYPT;
    hhsm_object_operation_request_t req;
    hhsm_object_operation_request_init(&req);
    req.kind=HHSM_OPERATION_KIND_DECRYPT;
    req.mechanism=params.mechanism;
    req.parameters=&params;
    req.input=ciphertext;
    req.input_length=ciphertext_length;
    req.output=plaintext;
    req.output_capacity=capacity;
    req.output_length=plaintext_length;
    return hhsm_object_use(key,&req);
}


static bool build_noncrt_rsa_private_blob(size_t bits,hhsm_mechanism_t algorithm,uint8_t *out,size_t capacity,size_t *out_length)
{
    size_t keygen_size=hrsa_keygen_context_size(bits);
    size_t public_size=hrsa_public_key_size(bits);
    size_t private_size=hrsa_private_key_size(bits);
    if(keygen_size==0U||public_size==0U||private_size==0U) return false;
    void *kg_buf=malloc(keygen_size);
    void *pub_buf=malloc(public_size);
    void *priv_buf=malloc(private_size);
    bool ok=false;
    if(kg_buf!=NULL&&pub_buf!=NULL&&priv_buf!=NULL)
    {
        hrsa_keygen_context_t *kg=hrsa_keygen_context_init(kg_buf,keygen_size,bits);
        hrsa_public_key_t *pub=hrsa_public_key_init(pub_buf,public_size,bits);
        hrsa_private_key_t *priv=hrsa_private_key_init(priv_buf,private_size,bits);
        if(kg!=NULL&&pub!=NULL&&priv!=NULL)
        {
            if(hrsa_keygen(kg,pub,priv,NULL))
            {
                size_t key_bytes=hrsa_key_bytes(bits);
                uint8_t n[512],e[512],d[512];
                if(key_bytes<=sizeof(n))
                {
                    memset(n,0,sizeof(n)); memset(e,0,sizeof(e)); memset(d,0,sizeof(d));
                    hrsa_public_key_store_n(n,key_bytes,pub);
                    hrsa_public_key_store_e(e,key_bytes,pub);
                    hrsa_private_key_store_d(d,key_bytes,priv);
                    size_t nl=key_bytes,el=key_bytes,dl=key_bytes;
                    while(nl>0&&n[key_bytes-nl]==0) nl--;
                    const uint8_t *np=&n[key_bytes-nl];
                    size_t eo=0; while(eo<key_bytes&&e[eo]==0) eo++;
                    const uint8_t *ep=&e[eo]; size_t elen=key_bytes-eo;
                    size_t doff=0; while(doff<key_bytes&&d[doff]==0) doff++;
                    const uint8_t *dp=&d[doff]; size_t dlen=key_bytes-doff;
                    if(nl>0&&elen>0&&dlen>0)
                    {
                        uint8_t header[8]={'H','H','S','K',1U,2U,(uint8_t)((uint16_t)algorithm&0xFFU),(uint8_t)(((uint16_t)algorithm>>8)&0xFFU)};
                        size_t offset=0U;
                        if(capacity<8U) { ok=false; }
                        else
                        {
                            memcpy(out,header,8U); offset=8U;
                            struct { uint8_t tag; const uint8_t *data; size_t len; } fields[3]={{1,np,nl},{2,ep,elen},{3,dp,dlen}};
                            ok=true;
                            for(size_t i=0;i<3U&&ok;i++)
                            {
                                if(offset+5U+fields[i].len>capacity) { ok=false; break; }
                                out[offset++]=fields[i].tag;
                                uint32_t fl=(uint32_t)fields[i].len;
                                out[offset++]=(uint8_t)fl; out[offset++]=(uint8_t)(fl>>8);
                                out[offset++]=(uint8_t)(fl>>16); out[offset++]=(uint8_t)(fl>>24);
                                memcpy(out+offset,fields[i].data,fields[i].len);
                                offset+=fields[i].len;
                            }
                            if(ok) *out_length=offset;
                        }
                    }
                }
            }
        }
    }
    if(kg_buf!=NULL) { memset(kg_buf,0,keygen_size); free(kg_buf); }
    if(pub_buf!=NULL) { memset(pub_buf,0,public_size); free(pub_buf); }
    if(priv_buf!=NULL) { memset(priv_buf,0,private_size); free(priv_buf); }
    return ok;
}

static bool test_rsa(Env *env)
{
    const hhsm_mechanism_t rsa_allowed[4]={HHSM_MECH_RSA_PKCS1_V15,HHSM_MECH_RSA_PSS,HHSM_MECH_RSA_OAEP,HHSM_MECH_RSA_RSASVE};
    hhsm_mechanism_params_t gen_params;
    hhsm_mechanism_params_init(&gen_params);
    gen_params.mechanism=HHSM_MECH_RSA_PKCS1_V15;
    gen_params.key_bits=1024U;
    gen_params.public_exponent=65537U;
    hhsm_object_t *priv=NULL;
    CHECK(generate_key(env,HHSM_OBJECT_CLASS_PRIVATE_KEY,HHSM_MECH_RSA_PKCS1_V15,
            HHSM_OBJECT_USAGE_SIGN|HHSM_OBJECT_USAGE_DECRYPT,rsa_allowed,4U,"RsaPriv",&gen_params,&priv));
    hhsm_object_attributes_t attrs;
    CHECK(hhsm_object_get_attributes(priv,&attrs)==HHSM_OK);
    CHECK(attrs.object_class==HHSM_OBJECT_CLASS_PRIVATE_KEY);
    CHECK((attrs.flags&HHSM_OBJECT_FLAG_SENSITIVE)!=0U);
    CHECK((attrs.flags&HHSM_OBJECT_FLAG_NEVER_EXTRACTABLE)!=0U);
    size_t export_len=0U;
    CHECK(hhsm_object_export(priv,NULL,0U,&export_len)==HHSM_ERR_POLICY);
    size_t public_required=0U;
    CHECK(hhsm_object_export_public_key(priv,NULL,0U,&public_required)==HHSM_ERR_BUFFER_TOO_SMALL);
    CHECK(public_required>0U);
    uint8_t public_query[4096];
    size_t public_query_len=0U;
    CHECK(hhsm_object_export_public_key(priv,public_query,public_required-1U,&public_query_len)==HHSM_ERR_BUFFER_TOO_SMALL);
    CHECK(public_query_len==public_required);
    CHECK(hhsm_object_export_public_key(priv,public_query,public_required,&public_query_len)==HHSM_OK);
    CHECK(public_query_len==public_required);
    hhsm_object_t *pub=NULL;
    CHECK(import_public_export(env,priv,HHSM_OBJECT_CLASS_PUBLIC_KEY,HHSM_MECH_RSA_PKCS1_V15,
            HHSM_OBJECT_USAGE_VERIFY|HHSM_OBJECT_USAGE_ENCRYPT,rsa_allowed,4U,"RsaPub",&pub));
    uint8_t pub_export[4096];
    size_t pub_export_len=0U;
    CHECK(hhsm_object_export_public_key(priv,pub_export,sizeof(pub_export),&pub_export_len)==HHSM_OK);
    CHECK(pub_export_len>0U && pub_export_len<=4096U);
    CHECK(hhsm_object_export_public_key(pub,pub_export,sizeof(pub_export),&pub_export_len)==HHSM_OK);

    const uint8_t message[]="RSA HSM mechanism message";
    const size_t message_len=sizeof(message)-1U;
    uint8_t signature[512];
    size_t signature_len=0U;

    /* PKCS#1 v1.5 SHA-256签名/验签 */
    hhsm_mechanism_params_t params;
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_RSA_PKCS1_V15;
    params.hash=HHSM_HASH_SHA256;
    CHECK(sign_message(env,priv,&params,message,message_len,signature,sizeof(signature),&signature_len)==HHSM_OK);
    CHECK(signature_len==128U);
    size_t verify_len=0U;
    CHECK(verify_message(env,pub,&params,message,message_len,signature,signature_len,NULL,0U,&verify_len)==HHSM_OK);
    CHECK(verify_len==0U);
    signature[10]^=1U;
    uint8_t zero_check[512];
    memset(zero_check,0xAA,sizeof(zero_check));
    CHECK(verify_message(env,pub,&params,message,message_len,signature,signature_len,zero_check,sizeof(zero_check),&verify_len)==HHSM_ERR_AUTHENTICATION);
    CHECK(verify_len==0U);
    signature[10]^=1U;
    const uint8_t bad_message[]="RSA HSM mechanism messagf";
    CHECK(verify_message(env,pub,&params,bad_message,message_len,signature,signature_len,NULL,0U,&verify_len)==HHSM_ERR_AUTHENTICATION);
    /* 用错公钥验签 */
    hhsm_object_t *priv2=NULL;
    CHECK(generate_key(env,HHSM_OBJECT_CLASS_PRIVATE_KEY,HHSM_MECH_RSA_PKCS1_V15,
            HHSM_OBJECT_USAGE_SIGN|HHSM_OBJECT_USAGE_DECRYPT,rsa_allowed,4U,"RsaPriv2",&gen_params,&priv2));
    hhsm_object_t *pub2=NULL;
    CHECK(import_public_export(env,priv2,HHSM_OBJECT_CLASS_PUBLIC_KEY,HHSM_MECH_RSA_PKCS1_V15,
            HHSM_OBJECT_USAGE_VERIFY|HHSM_OBJECT_USAGE_ENCRYPT,rsa_allowed,4U,"RsaPub2",&pub2));
    CHECK(verify_message(env,pub2,&params,message,message_len,signature,signature_len,NULL,0U,&verify_len)==HHSM_ERR_AUTHENTICATION);

    /* 输出缓冲不足失败关闭 */
    uint8_t small_out[8];
    memset(small_out,0xAA,sizeof(small_out));
    size_t small_len=0U;
    CHECK(sign_message(env,priv,&params,message,message_len,small_out,sizeof(small_out),&small_len)==HHSM_ERR_BUFFER_TOO_SMALL);
    CHECK(small_len==0U);
    for(size_t i=0;i<sizeof(small_out);i++) CHECK(small_out[i]==0U);

    /* PSS显式盐长度、确定性盐、MGF参数 */
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_RSA_PSS;
    params.hash=HHSM_HASH_SHA256;
    params.mgf_hash=HHSM_HASH_SHA256;
    params.flags=HHSM_PARAM_FLAG_PSS_EXPLICIT_SALT;
    params.pss_salt_length=16U;
    CHECK(sign_message(env,priv,&params,message,message_len,signature,sizeof(signature),&signature_len)==HHSM_OK);
    CHECK(verify_message(env,pub,&params,message,message_len,signature,signature_len,NULL,0U,&verify_len)==HHSM_OK);
    params.pss_salt_length=8U;
    CHECK(verify_message(env,pub,&params,message,message_len,signature,signature_len,NULL,0U,&verify_len)==HHSM_ERR_AUTHENTICATION);
    params.pss_salt_length=0U;
    CHECK(sign_message(env,priv,&params,message,message_len,signature,sizeof(signature),&signature_len)==HHSM_OK);
    CHECK(verify_message(env,pub,&params,message,message_len,signature,signature_len,NULL,0U,&verify_len)==HHSM_OK);
    uint8_t det_salt[32];
    for(size_t i=0;i<sizeof(det_salt);i++) det_salt[i]=(uint8_t)(i+1U);
    params.pss_salt_length=32U;
    params.pss_salt=det_salt;
    uint8_t sig_a[512],sig_b[512];
    size_t sig_a_len=0U,sig_b_len=0U;
    CHECK(sign_message(env,priv,&params,message,message_len,sig_a,sizeof(sig_a),&sig_a_len)==HHSM_OK);
    CHECK(sign_message(env,priv,&params,message,message_len,sig_b,sizeof(sig_b),&sig_b_len)==HHSM_OK);
    CHECK(sig_a_len==sig_b_len && memcmp(sig_a,sig_b,sig_a_len)==0);
    CHECK(verify_message(env,pub,&params,message,message_len,sig_a,sig_a_len,NULL,0U,&verify_len)==HHSM_OK);
    /* 默认盐长度（未显式标志） */
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_RSA_PSS;
    params.hash=HHSM_HASH_SHA256;
    CHECK(sign_message(env,priv,&params,message,message_len,sig_a,sizeof(sig_a),&sig_a_len)==HHSM_OK);
    CHECK(verify_message(env,pub,&params,message,message_len,sig_a,sig_a_len,NULL,0U,&verify_len)==HHSM_OK);
    /* 弱摘要默认策略拒绝；允许但PSS不支持的摘要返回参数错误 */
    params.hash=HHSM_HASH_MD5;
    CHECK(sign_message(env,priv,&params,message,message_len,sig_a,sizeof(sig_a),&sig_a_len)==HHSM_ERR_POLICY);
    params.hash=HHSM_HASH_SHA3_256;
    CHECK(sign_message(env,priv,&params,message,message_len,sig_a,sizeof(sig_a),&sig_a_len)==HHSM_ERR_INVALID_ARGUMENT);

    /* OAEP加解密 */
    const uint8_t secret[]="rsa oaep secret";
    const size_t secret_len=sizeof(secret)-1U;
    uint8_t cipher[512],plain[512];
    size_t cipher_len=0U,plain_len=0U;
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_RSA_OAEP;
    params.hash=HHSM_HASH_SHA256;
    params.label=(const uint8_t *)"rsa-label";
    params.label_length=9U;
    CHECK(public_encrypt(env,pub,&params,secret,secret_len,cipher,sizeof(cipher),&cipher_len)==HHSM_OK);
    CHECK(cipher_len==128U);
    CHECK(private_decrypt(env,priv,&params,cipher,cipher_len,plain,sizeof(plain),&plain_len)==HHSM_OK);
    CHECK(plain_len==secret_len && memcmp(plain,secret,secret_len)==0);
    params.label=(const uint8_t *)"bad-label";
    params.label_length=9U;
    CHECK(private_decrypt(env,priv,&params,cipher,cipher_len,plain,sizeof(plain),&plain_len)==HHSM_ERR_AUTHENTICATION);
    CHECK(plain_len==0U);
    params.label=(const uint8_t *)"rsa-label";
    params.label_length=9U;
    cipher[5]^=1U;
    CHECK(private_decrypt(env,priv,&params,cipher,cipher_len,plain,sizeof(plain),&plain_len)==HHSM_ERR_AUTHENTICATION);
    cipher[5]^=1U;

    /* PKCS#1 v1.5加解密 */
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_RSA_PKCS1_V15;
    CHECK(public_encrypt(env,pub,&params,secret,secret_len,cipher,sizeof(cipher),&cipher_len)==HHSM_OK);
    CHECK(cipher_len==128U);
    CHECK(private_decrypt(env,priv,&params,cipher,cipher_len,plain,sizeof(plain),&plain_len)==HHSM_OK);
    CHECK(plain_len==secret_len && memcmp(plain,secret,secret_len)==0);
    cipher[7]^=0x55U;
    CHECK(private_decrypt(env,priv,&params,cipher,cipher_len,plain,sizeof(plain),&plain_len)==HHSM_ERR_AUTHENTICATION);
    cipher[7]^=0x55U;

    /* RSASVE封装/解封装 */
    uint8_t rsasve_ct[512],shared1[512],shared2[512];
    size_t rsasve_ct_len=0U,shared1_len=0U,shared2_len=0U;
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_RSA_RSASVE;
    params.shared_secret=shared1;
    params.shared_secret_capacity=sizeof(shared1);
    params.shared_secret_length=&shared1_len;
    hhsm_object_operation_request_t req;
    hhsm_object_operation_request_init(&req);
    req.kind=HHSM_OPERATION_KIND_ENCRYPT;
    req.mechanism=HHSM_MECH_RSA_RSASVE;
    req.parameters=&params;
    req.output=rsasve_ct; req.output_capacity=sizeof(rsasve_ct); req.output_length=&rsasve_ct_len;
    CHECK(hhsm_object_use(pub,&req)==HHSM_OK);
    CHECK(rsasve_ct_len==128U && shared1_len==128U);
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_RSA_RSASVE;
    params.shared_secret=shared2;
    params.shared_secret_capacity=sizeof(shared2);
    params.shared_secret_length=&shared2_len;
    req.kind=HHSM_OPERATION_KIND_DECRYPT;
    req.parameters=&params;
    req.input=rsasve_ct; req.input_length=rsasve_ct_len;
    req.output=NULL; req.output_capacity=0U;
    size_t rsasve_dec_len=0U;
    req.output_length=&rsasve_dec_len;
    CHECK(hhsm_object_use(priv,&req)==HHSM_OK);
    CHECK(shared2_len==128U && memcmp(shared1,shared2,128U)==0);

    /* 动态位宽（1536位）与2048位RSA生成/签名验签 */
    const size_t rsa_widths[2]={1536U,2048U};
    for(size_t wi=0;wi<2U;wi++)
    {
        hhsm_mechanism_params_t wp;
        hhsm_mechanism_params_init(&wp);
        wp.mechanism=HHSM_MECH_RSA_PKCS1_V15;
        wp.key_bits=rsa_widths[wi];
        hhsm_object_t *wpriv=NULL;
        CHECK(generate_key(env,HHSM_OBJECT_CLASS_PRIVATE_KEY,HHSM_MECH_RSA_PKCS1_V15,
                HHSM_OBJECT_USAGE_SIGN|HHSM_OBJECT_USAGE_DECRYPT,rsa_allowed,4U,"RsaWidth",&wp,&wpriv));
        hhsm_object_t *wpub=NULL;
        CHECK(import_public_export(env,wpriv,HHSM_OBJECT_CLASS_PUBLIC_KEY,HHSM_MECH_RSA_PKCS1_V15,
                HHSM_OBJECT_USAGE_VERIFY|HHSM_OBJECT_USAGE_ENCRYPT,rsa_allowed,4U,"RsaWidthPub",&wpub));
        hhsm_mechanism_params_t sp;
        hhsm_mechanism_params_init(&sp);
        sp.mechanism=HHSM_MECH_RSA_PKCS1_V15;
        sp.hash=HHSM_HASH_SHA256;
        uint8_t wsig[512];
        size_t wsig_len=0U,vlen=0U;
        CHECK(sign_message(env,wpriv,&sp,message,message_len,wsig,sizeof(wsig),&wsig_len)==HHSM_OK);
        CHECK(wsig_len==rsa_widths[wi]/8U);
        CHECK(verify_message(env,wpub,&sp,message,message_len,wsig,wsig_len,NULL,0U,&vlen)==HHSM_OK);
        CHECK(hhsm_object_destroy(wpub)==HHSM_OK);
        CHECK(hhsm_object_destroy(wpriv)==HHSM_OK);
        CHECK(hhsm_object_close(wpub)==HHSM_OK);
        CHECK(hhsm_object_close(wpriv)==HHSM_OK);
    }
    /* 非CRT私钥导入路径（只有n/e/d） */
    {
        uint8_t noncrt_blob[4096];
        size_t noncrt_len=0U;
        CHECK(build_noncrt_rsa_private_blob(1024U,HHSM_MECH_RSA_PKCS1_V15,noncrt_blob,sizeof(noncrt_blob),&noncrt_len));
        hhsm_object_t *npriv=NULL;
        CHECK(import_key(env,HHSM_OBJECT_CLASS_PRIVATE_KEY,HHSM_MECH_RSA_PKCS1_V15,
                HHSM_OBJECT_USAGE_SIGN|HHSM_OBJECT_USAGE_DECRYPT,rsa_allowed,4U,"RsaNonCrt",noncrt_blob,noncrt_len,&npriv));
        hhsm_object_t *npub=NULL;
        CHECK(import_public_export(env,npriv,HHSM_OBJECT_CLASS_PUBLIC_KEY,HHSM_MECH_RSA_PKCS1_V15,
                HHSM_OBJECT_USAGE_VERIFY|HHSM_OBJECT_USAGE_ENCRYPT,rsa_allowed,4U,"RsaNonCrtPub",&npub));
        hhsm_mechanism_params_t np;
        hhsm_mechanism_params_init(&np);
        np.mechanism=HHSM_MECH_RSA_PKCS1_V15;
        np.hash=HHSM_HASH_SHA256;
        uint8_t nsig[512];
        size_t nsig_len=0U,nvlen=0U;
        CHECK(sign_message(env,npriv,&np,message,message_len,nsig,sizeof(nsig),&nsig_len)==HHSM_OK);
        CHECK(verify_message(env,npub,&np,message,message_len,nsig,nsig_len,NULL,0U,&nvlen)==HHSM_OK);
        uint8_t nct[512],npt[512];
        size_t nct_len=0U,npt_len=0U;
        hhsm_mechanism_params_t epp;
        hhsm_mechanism_params_init(&epp);
        epp.mechanism=HHSM_MECH_RSA_PKCS1_V15;
        CHECK(public_encrypt(env,npub,&epp,secret,secret_len,nct,sizeof(nct),&nct_len)==HHSM_OK);
        CHECK(private_decrypt(env,npriv,&epp,nct,nct_len,npt,sizeof(npt),&npt_len)==HHSM_OK);
        CHECK(npt_len==secret_len && memcmp(npt,secret,secret_len)==0);
        CHECK(hhsm_object_destroy(npub)==HHSM_OK);
        CHECK(hhsm_object_destroy(npriv)==HHSM_OK);
        CHECK(hhsm_object_close(npub)==HHSM_OK);
        CHECK(hhsm_object_close(npriv)==HHSM_OK);
    }

    /* 策略：公钥不能签名，私钥不能明文导出/验证用途拒绝 */
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_RSA_PKCS1_V15;
    params.hash=HHSM_HASH_SHA256;
    CHECK(sign_message(env,pub,&params,message,message_len,signature,sizeof(signature),&signature_len)==HHSM_ERR_POLICY);
    CHECK(hhsm_object_close(pub2)==HHSM_OK);
    CHECK(hhsm_object_close(priv2)==HHSM_OK);
    CHECK(hhsm_object_close(pub)==HHSM_OK);
    CHECK(hhsm_object_close(priv)==HHSM_OK);
    return true;
}

static bool test_ecdsa(Env *env)
{
    const hhsm_mechanism_t allowed[1]={HHSM_MECH_ECDSA};
    const hhsm_curve_t curves[]={HHSM_CURVE_P256,HHSM_CURVE_SECP384R1,HHSM_CURVE_SECP256K1,HHSM_CURVE_SECT163R1};
    for(size_t ci=0;ci<sizeof(curves)/sizeof(curves[0]);ci++)
    {
        hhsm_mechanism_params_t gen_params;
        hhsm_mechanism_params_init(&gen_params);
        gen_params.mechanism=HHSM_MECH_ECDSA;
        gen_params.curve=curves[ci];
        hhsm_object_t *priv=NULL;
        CHECK(generate_key(env,HHSM_OBJECT_CLASS_PRIVATE_KEY,HHSM_MECH_ECDSA,HHSM_OBJECT_USAGE_SIGN,
                allowed,1U,"EcPriv",&gen_params,&priv));
        hhsm_object_t *pub=NULL;
        CHECK(import_public_export(env,priv,HHSM_OBJECT_CLASS_PUBLIC_KEY,HHSM_MECH_ECDSA,HHSM_OBJECT_USAGE_VERIFY,
                allowed,1U,"EcPub",&pub));
        const uint8_t message[]="ECDSA message";
        const size_t message_len=sizeof(message)-1U;
        uint8_t sig[256];
        size_t sig_len=0U;
        hhsm_mechanism_params_t params;
        hhsm_mechanism_params_init(&params);
        params.mechanism=HHSM_MECH_ECDSA;
        params.curve=curves[ci];
        params.hash=HHSM_HASH_SHA256;
        CHECK(sign_message(env,priv,&params,message,message_len,sig,sizeof(sig),&sig_len)==HHSM_OK);
        CHECK(sig_len>0U);
        size_t verify_len=0U;
        CHECK(verify_message(env,pub,&params,message,message_len,sig,sig_len,NULL,0U,&verify_len)==HHSM_OK);
        sig[sig_len/2U]^=1U;
        CHECK(verify_message(env,pub,&params,message,message_len,sig,sig_len,NULL,0U,&verify_len)==HHSM_ERR_AUTHENTICATION);
        sig[sig_len/2U]^=1U;
        /* 原始r||s格式 */
        params.flags=HHSM_PARAM_FLAG_RAW_SIGNATURE;
        CHECK(sign_message(env,priv,&params,message,message_len,sig,sizeof(sig),&sig_len)==HHSM_OK);
        CHECK(sign_message(env,priv,&params,message,message_len,sig,sizeof(sig),&sig_len)==HHSM_OK);
        CHECK(verify_message(env,pub,&params,message,message_len,sig,sig_len,NULL,0U,&verify_len)==HHSM_OK);
        CHECK(hhsm_object_close(pub)==HHSM_OK);
        CHECK(hhsm_object_close(priv)==HHSM_OK);
    }
    /* 非法曲线/参数拒绝 */
    hhsm_mechanism_params_t gen_params;
    hhsm_mechanism_params_init(&gen_params);
    gen_params.mechanism=HHSM_MECH_ECDSA;
    gen_params.curve=HHSM_CURVE_GC256B;
    hhsm_object_t *bad=NULL;
    CHECK(!generate_key(env,HHSM_OBJECT_CLASS_PRIVATE_KEY,HHSM_MECH_ECDSA,HHSM_OBJECT_USAGE_SIGN,
            allowed,1U,"BadEc",&gen_params,&bad));
    CHECK(bad==NULL);
    return true;
}

static bool test_eddsa(Env *env)
{
    const hhsm_mechanism_t allowed[1]={HHSM_MECH_EDDSA};
    /* RFC8032 Ed25519测试向量1 */
    uint8_t secret[32],expect_pub[32],expect_sig[64];
    size_t tmp=0U;
    CHECK(hex_to_bytes("9d61b19deffd5a60ba844af492ec2cc44449c5697b326919703bac031cae7f60",secret,sizeof(secret),&tmp));
    CHECK(hex_to_bytes("d75a980182b10ab7d54bfed3c964073a0ee172f3daa62325af021a68f707511a",expect_pub,sizeof(expect_pub),&tmp));
    CHECK(hex_to_bytes("e5564300c360ac729086e2cc806e828a84877f1eb8e5d974d873e065224901555fb8821590a33bacc61e39701cf9b46bd25bf5f0595bbe24655141438e7a100b",expect_sig,sizeof(expect_sig),&tmp));
    hhsm_object_t *priv=NULL;
    CHECK(import_key(env,HHSM_OBJECT_CLASS_PRIVATE_KEY,HHSM_MECH_EDDSA,HHSM_OBJECT_USAGE_SIGN,
            allowed,1U,"Ed25519Priv",secret,sizeof(secret),&priv));
    uint8_t pub_bytes[128];
    size_t pub_len=0U;
    CHECK(hhsm_object_export_public_key(priv,pub_bytes,sizeof(pub_bytes),&pub_len)==HHSM_OK);
    CHECK(pub_len==32U && memcmp(pub_bytes,expect_pub,32U)==0);
    hhsm_mechanism_params_t params;
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_EDDSA;
    params.algorithm=HHSM_EDDSA_ED25519;
    params.variant=HHSM_EDDSA_VARIANT_PURE;
    uint8_t sig[256];
    size_t sig_len=0U;
    CHECK(sign_message(env,priv,&params,NULL,0U,sig,sizeof(sig),&sig_len)==HHSM_OK);
    CHECK(sig_len==64U && memcmp(sig,expect_sig,64U)==0);

    hhsm_object_t *pub=NULL;
    CHECK(import_key(env,HHSM_OBJECT_CLASS_PUBLIC_KEY,HHSM_MECH_EDDSA,HHSM_OBJECT_USAGE_VERIFY,
            allowed,1U,"Ed25519Pub",pub_bytes,pub_len,&pub));
    size_t verify_len=0U;
    CHECK(verify_message(env,pub,&params,NULL,0U,sig,sig_len,NULL,0U,&verify_len)==HHSM_OK);
    sig[5]^=1U;
    CHECK(verify_message(env,pub,&params,NULL,0U,sig,sig_len,NULL,0U,&verify_len)==HHSM_ERR_AUTHENTICATION);
    sig[5]^=1U;

    /* Ed25519ctx / Ed25519ph */
    const uint8_t msg[]="eddsa variant message";
    const uint8_t ctx_bytes[]={'c','t','x'};
    params.variant=HHSM_EDDSA_VARIANT_CTX;
    params.context=ctx_bytes; params.context_length=sizeof(ctx_bytes);
    CHECK(sign_message(env,priv,&params,msg,sizeof(msg)-1U,sig,sizeof(sig),&sig_len)==HHSM_OK);
    CHECK(verify_message(env,pub,&params,msg,sizeof(msg)-1U,sig,sig_len,NULL,0U,&verify_len)==HHSM_OK);
    hhsm_mechanism_params_t pure_params=params;
    pure_params.variant=HHSM_EDDSA_VARIANT_PURE;
    pure_params.context=NULL; pure_params.context_length=0U;
    CHECK(verify_message(env,pub,&pure_params,msg,sizeof(msg)-1U,sig,sig_len,NULL,0U,&verify_len)==HHSM_ERR_AUTHENTICATION);
    params.variant=HHSM_EDDSA_VARIANT_PH;
    CHECK(sign_message(env,priv,&params,msg,sizeof(msg)-1U,sig,sizeof(sig),&sig_len)==HHSM_OK);
    CHECK(verify_message(env,pub,&params,msg,sizeof(msg)-1U,sig,sig_len,NULL,0U,&verify_len)==HHSM_OK);
    CHECK(verify_message(env,pub,&pure_params,msg,sizeof(msg)-1U,sig,sig_len,NULL,0U,&verify_len)==HHSM_ERR_AUTHENTICATION);

    /* Ed448生成/导出/签名/验签与ph */
    hhsm_mechanism_params_t gen_params;
    hhsm_mechanism_params_init(&gen_params);
    gen_params.mechanism=HHSM_MECH_EDDSA;
    gen_params.algorithm=HHSM_EDDSA_ED448;
    hhsm_object_t *priv448=NULL;
    CHECK(generate_key(env,HHSM_OBJECT_CLASS_PRIVATE_KEY,HHSM_MECH_EDDSA,HHSM_OBJECT_USAGE_SIGN,
            allowed,1U,"Ed448Priv",&gen_params,&priv448));
    CHECK(hhsm_object_get_attributes(priv448,NULL)==HHSM_ERR_INVALID_ARGUMENT);
    hhsm_object_attributes_t attrs;
    CHECK(hhsm_object_get_attributes(priv448,&attrs)==HHSM_OK);
    CHECK(attrs.material_length==57U);
    hhsm_object_t *pub448=NULL;
    CHECK(import_public_export(env,priv448,HHSM_OBJECT_CLASS_PUBLIC_KEY,HHSM_MECH_EDDSA,HHSM_OBJECT_USAGE_VERIFY,
            allowed,1U,"Ed448Pub",&pub448));
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_EDDSA;
    params.algorithm=HHSM_EDDSA_ED448;
    params.variant=HHSM_EDDSA_VARIANT_PURE;
    CHECK(sign_message(env,priv448,&params,msg,sizeof(msg)-1U,sig,sizeof(sig),&sig_len)==HHSM_OK);
    CHECK(sig_len==114U);
    CHECK(verify_message(env,pub448,&params,msg,sizeof(msg)-1U,sig,sig_len,NULL,0U,&verify_len)==HHSM_OK);
    params.variant=HHSM_EDDSA_VARIANT_PH;
    params.context=ctx_bytes; params.context_length=sizeof(ctx_bytes);
    CHECK(sign_message(env,priv448,&params,msg,sizeof(msg)-1U,sig,sizeof(sig),&sig_len)==HHSM_OK);
    CHECK(verify_message(env,pub448,&params,msg,sizeof(msg)-1U,sig,sig_len,NULL,0U,&verify_len)==HHSM_OK);
    CHECK(hhsm_object_close(pub448)==HHSM_OK);
    CHECK(hhsm_object_close(priv448)==HHSM_OK);
    CHECK(hhsm_object_close(pub)==HHSM_OK);
    CHECK(hhsm_object_close(priv)==HHSM_OK);
    return true;
}

static bool test_sm2(Env *env)
{
    const hhsm_mechanism_t allowed[1]={HHSM_MECH_SM2};
    hhsm_mechanism_params_t gen_params;
    hhsm_mechanism_params_init(&gen_params);
    gen_params.mechanism=HHSM_MECH_SM2;
    hhsm_object_t *priv=NULL;
    CHECK(generate_key(env,HHSM_OBJECT_CLASS_PRIVATE_KEY,HHSM_MECH_SM2,
            HHSM_OBJECT_USAGE_SIGN|HHSM_OBJECT_USAGE_DECRYPT,allowed,1U,"Sm2Priv",&gen_params,&priv));
    hhsm_object_t *pub=NULL;
    CHECK(import_public_export(env,priv,HHSM_OBJECT_CLASS_PUBLIC_KEY,HHSM_MECH_SM2,
            HHSM_OBJECT_USAGE_VERIFY|HHSM_OBJECT_USAGE_ENCRYPT,allowed,1U,"Sm2Pub",&pub));
    const uint8_t message[]="SM2 mechanism message";
    const size_t message_len=sizeof(message)-1U;
    uint8_t sig[128];
    size_t sig_len=0U;
    hhsm_mechanism_params_t params;
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_SM2;
    params.id=(const uint8_t *)"1234567812345678";
    params.id_length=16U;
    CHECK(sign_message(env,priv,&params,message,message_len,sig,sizeof(sig),&sig_len)==HHSM_OK);
    size_t verify_len=0U;
    CHECK(verify_message(env,pub,&params,message,message_len,sig,sig_len,NULL,0U,&verify_len)==HHSM_OK);
    sig[3]^=1U;
    CHECK(verify_message(env,pub,&params,message,message_len,sig,sig_len,NULL,0U,&verify_len)==HHSM_ERR_AUTHENTICATION);
    sig[3]^=1U;
    params.flags=HHSM_PARAM_FLAG_RAW_SIGNATURE;
    CHECK(sign_message(env,priv,&params,message,message_len,sig,sizeof(sig),&sig_len)==HHSM_OK);
    CHECK(sig_len==64U);
    CHECK(verify_message(env,pub,&params,message,message_len,sig,sig_len,NULL,0U,&verify_len)==HHSM_OK);

    uint8_t cipher[512],plain[512];
    size_t cipher_len=0U,plain_len=0U;
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_SM2;
    CHECK(public_encrypt(env,pub,&params,message,message_len,cipher,sizeof(cipher),&cipher_len)==HHSM_OK);
    CHECK(cipher_len>message_len);
    CHECK(private_decrypt(env,priv,&params,cipher,cipher_len,plain,sizeof(plain),&plain_len)==HHSM_OK);
    CHECK(plain_len==message_len && memcmp(plain,message,message_len)==0);
    cipher[cipher_len-1U]^=0x40U;
    CHECK(private_decrypt(env,priv,&params,cipher,cipher_len,plain,sizeof(plain),&plain_len)==HHSM_ERR_AUTHENTICATION);
    CHECK(plain_len==0U);
    cipher[cipher_len-1U]^=0x40U;
    CHECK(hhsm_object_close(pub)==HHSM_OK);
    CHECK(hhsm_object_close(priv)==HHSM_OK);
    return true;
}

static bool test_dsa(Env *env)
{
    const hhsm_mechanism_t allowed[1]={HHSM_MECH_DSA};
    hhsm_mechanism_params_t gen_params;
    hhsm_mechanism_params_init(&gen_params);
    gen_params.mechanism=HHSM_MECH_DSA;
    gen_params.key_bits=1024U;
    gen_params.q_bits=160U;
    hhsm_object_t *priv=NULL;
    CHECK(generate_key(env,HHSM_OBJECT_CLASS_PRIVATE_KEY,HHSM_MECH_DSA,HHSM_OBJECT_USAGE_SIGN,
            allowed,1U,"DsaPriv",&gen_params,&priv));
    hhsm_object_t *pub=NULL;
    CHECK(import_public_export(env,priv,HHSM_OBJECT_CLASS_PUBLIC_KEY,HHSM_MECH_DSA,HHSM_OBJECT_USAGE_VERIFY,
            allowed,1U,"DsaPub",&pub));
    const uint8_t message[]="DSA message";
    uint8_t sig[128];
    size_t sig_len=0U;
    hhsm_mechanism_params_t params;
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_DSA;
    params.hash=HHSM_HASH_SHA256;
    CHECK(sign_message(env,priv,&params,message,sizeof(message)-1U,sig,sizeof(sig),&sig_len)==HHSM_OK);
    size_t verify_len=0U;
    CHECK(verify_message(env,pub,&params,message,sizeof(message)-1U,sig,sig_len,NULL,0U,&verify_len)==HHSM_OK);
    sig[sig_len/2U]^=1U;
    CHECK(verify_message(env,pub,&params,message,sizeof(message)-1U,sig,sig_len,NULL,0U,&verify_len)==HHSM_ERR_AUTHENTICATION);
    sig[sig_len/2U]^=1U;
    params.flags=HHSM_PARAM_FLAG_RAW_SIGNATURE;
    CHECK(sign_message(env,priv,&params,message,sizeof(message)-1U,sig,sizeof(sig),&sig_len)==HHSM_OK);
    CHECK(sig_len==40U);
    CHECK(verify_message(env,pub,&params,message,sizeof(message)-1U,sig,sig_len,NULL,0U,&verify_len)==HHSM_OK);
    CHECK(hhsm_object_close(pub)==HHSM_OK);
    CHECK(hhsm_object_close(priv)==HHSM_OK);
    return true;
}

static bool test_gost(Env *env)
{
    const hhsm_mechanism_t allowed[1]={HHSM_MECH_GOST_R3410_2012};
    const hhsm_curve_t curves[]={HHSM_CURVE_GC256B,HHSM_CURVE_GC512A};
    for(size_t ci=0;ci<sizeof(curves)/sizeof(curves[0]);ci++)
    {
        hhsm_mechanism_params_t gen_params;
        hhsm_mechanism_params_init(&gen_params);
        gen_params.mechanism=HHSM_MECH_GOST_R3410_2012;
        gen_params.curve=curves[ci];
        hhsm_object_t *priv=NULL;
        CHECK(generate_key(env,HHSM_OBJECT_CLASS_PRIVATE_KEY,HHSM_MECH_GOST_R3410_2012,HHSM_OBJECT_USAGE_SIGN,
                allowed,1U,"GostPriv",&gen_params,&priv));
        hhsm_object_t *pub=NULL;
        CHECK(import_public_export(env,priv,HHSM_OBJECT_CLASS_PUBLIC_KEY,HHSM_MECH_GOST_R3410_2012,HHSM_OBJECT_USAGE_VERIFY,
                allowed,1U,"GostPub",&pub));
        const uint8_t message[]="GOST R 34.10-2012 message";
        uint8_t sig[256];
        size_t sig_len=0U;
        hhsm_mechanism_params_t params;
        hhsm_mechanism_params_init(&params);
        params.mechanism=HHSM_MECH_GOST_R3410_2012;
        params.curve=curves[ci];
        CHECK(sign_message(env,priv,&params,message,sizeof(message)-1U,sig,sizeof(sig),&sig_len)==HHSM_OK);
        CHECK(sig_len==((curves[ci]==HHSM_CURVE_GC256B)?64U:128U));
        size_t verify_len=0U;
        CHECK(verify_message(env,pub,&params,message,sizeof(message)-1U,sig,sig_len,NULL,0U,&verify_len)==HHSM_OK);
        sig[sig_len/2U]^=1U;
        CHECK(verify_message(env,pub,&params,message,sizeof(message)-1U,sig,sig_len,NULL,0U,&verify_len)==HHSM_ERR_AUTHENTICATION);
        sig[sig_len/2U]^=1U;
        params.flags=HHSM_PARAM_FLAG_RAW_SIGNATURE;
        CHECK(sign_message(env,priv,&params,message,sizeof(message)-1U,sig,sizeof(sig),&sig_len)==HHSM_OK);
        CHECK(verify_message(env,pub,&params,message,sizeof(message)-1U,sig,sig_len,NULL,0U,&verify_len)==HHSM_OK);
        CHECK(hhsm_object_close(pub)==HHSM_OK);
        CHECK(hhsm_object_close(priv)==HHSM_OK);
    }
    return true;
}

static bool test_policy_and_mapping(Env *env)
{
    /* 未知机制返回NOT_SUPPORTED */
    const hhsm_mechanism_t allowed[1]={HHSM_MECH_ML_KEM};
    hhsm_object_template_t tmpl;
    hhsm_object_template_init(&tmpl);
    tmpl.object_class=HHSM_OBJECT_CLASS_PRIVATE_KEY;
    tmpl.algorithm=(hhsm_mechanism_t)0x7FFF;
    tmpl.usage=HHSM_OBJECT_USAGE_DERIVE;
    tmpl.allowed_mechanisms[0]=(hhsm_mechanism_t)0x7FFF;
    tmpl.allowed_mechanism_count=1U;
    snprintf(tmpl.label,sizeof(tmpl.label),"Unsupported");
    hhsm_object_t *out=NULL;
    CHECK(hhsm_object_generate(env->session,&tmpl,&out)==HHSM_ERR_NOT_SUPPORTED);
    CHECK(out==NULL);
    /* 非对称密钥导入非法材料失败关闭 */
    const uint8_t junk[8]={1,2,3,4,5,6,7,8};
    CHECK(!import_key(env,HHSM_OBJECT_CLASS_PRIVATE_KEY,HHSM_MECH_RSA_PKCS1_V15,HHSM_OBJECT_USAGE_SIGN,
            allowed,1U,"BadRsa",junk,sizeof(junk),&out));
    CHECK(out==NULL);
    CHECK(!import_key(env,HHSM_OBJECT_CLASS_PUBLIC_KEY,HHSM_MECH_ECDSA,HHSM_OBJECT_USAGE_VERIFY,
            allowed,1U,"BadEc",junk,sizeof(junk),&out));
    CHECK(out==NULL);
    return true;
}

int main(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;
    Env env;
    ok=env_init(&env)&&ok;
    if(ok)
    {
        ok=(test_rsa(&env)&&ok);
        ok=(test_ecdsa(&env)&&ok);
        ok=(test_eddsa(&env)&&ok);
        ok=(test_sm2(&env)&&ok);
        ok=(test_gost(&env)&&ok);
        ok=(test_policy_and_mapping(&env)&&ok);
        ok=(test_dsa(&env)&&ok);
        ok=(env_destroy(&env)&&ok);
    }
    printf("hhsm_asym_test: %s\r\n",ok?"ok":"failed");
    return ok?0:1;
}
