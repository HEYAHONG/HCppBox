/*
 * hbox 单元测试
 * PKCS#7/CMS SignedData严格解析、编码、签名与验签测试。
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vector>
#include "hbox.h"
#include "hpkcs7_signed_test_vectors.h"
#include "hpkcs7_openssl42_test_vectors.h"

static bool hs_decode_hex(const char *hex,std::vector<uint8_t> &output)
{
    if(hex==NULL)
    {
        return false;
    }
    size_t length=strlen(hex);
    if((length%2U)!=0U)
    {
        return false;
    }
    output.assign(length/2U,0U);
    for(size_t i=0; i<output.size(); i++)
    {
        unsigned int value=0;
        if(sscanf(&hex[i*2U],"%2x",&value)!=1)
        {
            output.clear();
            return false;
        }
        output[i]=(uint8_t)value;
    }
    return true;
}

static std::vector<uint8_t> hs_bytes(const char *hex)
{
    std::vector<uint8_t> output;
    if(!hs_decode_hex(hex,output))
    {
        output.clear();
    }
    return output;
}

static bool hs_expect(bool condition,const char *name)
{
    if(!condition)
    {
        printf("hpkcs7_signed_test: FAIL %s\r\n",name);
    }
    return condition;
}

static bool hs_expect_status(hpkcs7_status_t actual,hpkcs7_status_t expected,const char *name)
{
    if(actual!=expected)
    {
        printf("hpkcs7_signed_test: FAIL %s (got %d:%s expected %d:%s)\r\n",
               name,(int)actual,hpkcs7_status_string(actual),(int)expected,hpkcs7_status_string(expected));
        return false;
    }
    return true;
}

static bool hs_is_zero_signed_data(const hpkcs7_signed_data_t *data)
{
    return (data->version==0) && (data->digest_algorithms.items==NULL) && (data->digest_algorithms.count==0)
           && (data->encapsulated_content_info.content_type.data==NULL)
           && (data->encapsulated_content_info.content_type.length==0)
           && !data->encapsulated_content_info.has_content
           && (data->encapsulated_content_info.content==NULL)
           && (data->encapsulated_content_info.content_length==0)
           && !data->has_certificates && (data->certificates.items==NULL) && (data->certificates.count==0)
           && !data->has_crls && (data->crls.items==NULL) && (data->crls.count==0)
           && (data->signer_infos==NULL) && (data->signer_info_count==0);
}

struct hs_rsa_material
{
    std::vector<uint8_t> n,e,d,p,q,dp,dq,qinv;
    hx509_private_key_t key;
    bool init()
    {
        if(!hs_decode_hex(hpkcs7_vec_rsa_n,n) || !hs_decode_hex(hpkcs7_vec_rsa_e,e)
                || !hs_decode_hex(hpkcs7_vec_rsa_d,d) || !hs_decode_hex(hpkcs7_vec_rsa_p,p)
                || !hs_decode_hex(hpkcs7_vec_rsa_q,q) || !hs_decode_hex(hpkcs7_vec_rsa_dp,dp)
                || !hs_decode_hex(hpkcs7_vec_rsa_dq,dq) || !hs_decode_hex(hpkcs7_vec_rsa_qinv,qinv))
        {
            return false;
        }
        memset(&key,0,sizeof(key));
        key.rsa_n=n.data(); key.rsa_n_length=n.size();
        key.rsa_e=e.data(); key.rsa_e_length=e.size();
        key.rsa_d=d.data(); key.rsa_d_length=d.size();
        key.rsa_p=p.data(); key.rsa_p_length=p.size();
        key.rsa_q=q.data(); key.rsa_q_length=q.size();
        key.rsa_dp=dp.data(); key.rsa_dp_length=dp.size();
        key.rsa_dq=dq.data(); key.rsa_dq_length=dq.size();
        key.rsa_qinv=qinv.data(); key.rsa_qinv_length=qinv.size();
        return true;
    }
};

struct hs_ec_material
{
    std::vector<uint8_t> priv;
    hx509_private_key_t key;
    bool init()
    {
        if(!hs_decode_hex(hpkcs7_vec_ec_priv,priv))
        {
            return false;
        }
        memset(&key,0,sizeof(key));
        key.ec_curve=HX509_EC_CURVE_P256;
        key.ec_private_key=priv.data();
        key.ec_private_key_length=priv.size();
        return true;
    }
};

struct hs_ed_material
{
    std::vector<uint8_t> secret;
    hx509_private_key_t key;
    bool init(const char *hex)
    {
        if(!hs_decode_hex(hex,secret))
        {
            return false;
        }
        memset(&key,0,sizeof(key));
        key.eddsa_secret=secret.data();
        key.eddsa_secret_length=secret.size();
        return true;
    }
};

struct hs_sm2_material
{
    std::vector<uint8_t> priv;
    hx509_private_key_t key;
    bool init()
    {
        if(!hs_decode_hex(hpkcs7_vec_sm2_priv,priv))
        {
            return false;
        }
        memset(&key,0,sizeof(key));
        key.sm2_private_key=priv.data();
        key.sm2_private_key_length=priv.size();
        return true;
    }
};

struct hs_hsm_env
{
    hhsm_context_t *context;
    hhsm_provider_t *provider;
    hhsm_session_t *session;
};

static bool hs_hsm_env_init(hs_hsm_env *env)
{
    memset(env,0,sizeof(*env));
    hhsm_runtime_config_t runtime;
    hhsm_runtime_config_init(&runtime);
    if(hhsm_context_create(&runtime,&env->context)!=HHSM_OK)
    {
        return false;
    }
    hhsm_soft_config_t config;
    hhsm_soft_config_init(&config);
    if(hhsm_soft_provider_create(env->context,&config,&env->provider)!=HHSM_OK)
    {
        return false;
    }
    static const uint8_t so_pin[]={'S','O','P','I','N','1'};
    static const uint8_t user_pin[]={'U','S','E','R','1'};
    if(hhsm_token_init(env->provider,0U,so_pin,sizeof(so_pin),"Pkcs7Tok")!=HHSM_OK)
    {
        return false;
    }
    hhsm_session_open_params_t open_params;
    hhsm_session_open_params_init(&open_params);
    open_params.slot_id=0U;
    open_params.flags=HHSM_SESSION_FLAG_READ_WRITE;
    hhsm_session_t *so_session=NULL;
    if(hhsm_session_open(env->provider,&open_params,&so_session)!=HHSM_OK)
    {
        return false;
    }
    if(hhsm_session_login(so_session,HHSM_ROLE_SO,so_pin,sizeof(so_pin))!=HHSM_OK)
    {
        return false;
    }
    if(hhsm_user_pin_set(so_session,user_pin,sizeof(user_pin))!=HHSM_OK)
    {
        return false;
    }
    if(hhsm_session_logout(so_session)!=HHSM_OK)
    {
        return false;
    }
    if(hhsm_session_close(so_session)!=HHSM_OK)
    {
        return false;
    }
    if(hhsm_session_open(env->provider,&open_params,&env->session)!=HHSM_OK)
    {
        return false;
    }
    if(hhsm_session_login(env->session,HHSM_ROLE_USER,user_pin,sizeof(user_pin))!=HHSM_OK)
    {
        return false;
    }
    return true;
}

static bool hs_hsm_env_destroy(hs_hsm_env *env)
{
    bool ok=true;
    if(env->session!=NULL)
    {
        ok=ok && (hhsm_session_close(env->session)==HHSM_OK);
    }
    if((env->provider!=NULL) && (env->context!=NULL))
    {
        ok=ok && (hhsm_context_unregister_provider(env->context,env->provider)==HHSM_OK);
    }
    if(env->context!=NULL)
    {
        hhsm_context_destroy(env->context);
    }
    memset(env,0,sizeof(*env));
    return ok;
}

static bool hs_verify_der(const char *hex,const uint8_t *content,size_t content_length,
                          bool expect_ok,const char *name)
{
    std::vector<uint8_t> der=hs_bytes(hex);
    hpkcs7_signed_data_t data;
    hpkcs7_status_t status=hpkcs7_signed_data_parse(der.data(),der.size(),NULL,&data);
    bool ok=hs_expect_status(status,HPKCS7_OK,name);
    if(!ok)
    {
        return false;
    }
    hpkcs7_signed_data_verify_options_t options;
    memset(&options,0,sizeof(options));
    options.detached_content=content;
    options.detached_content_length=content_length;
    status=hpkcs7_signed_data_verify(&data,&options,NULL);
    ok=hs_expect(expect_ok?(status==HPKCS7_OK):(status!=HPKCS7_OK),name) && ok;
    if(expect_ok)
    {
        size_t encoded_length=0;
        status=hpkcs7_signed_data_encode(&data,NULL,0,&encoded_length,NULL);
        ok=hs_expect_status(status,HPKCS7_OK,name) && ok;
        if(status==HPKCS7_OK)
        {
            std::vector<uint8_t> encoded(encoded_length);
            status=hpkcs7_signed_data_encode(&data,encoded.data(),encoded.size(),&encoded_length,NULL);
            ok=hs_expect_status(status,HPKCS7_OK,name) && ok;
            ok=hs_expect((encoded_length==der.size()) && (memcmp(encoded.data(),der.data(),der.size())==0),name) && ok;
        }
    }
    hpkcs7_signed_data_free(&data);
    return ok;
}

static bool hs_test_openssl_vectors(void)
{
    bool ok=true;
    static const char message[]="hello cms\n";
    const uint8_t *content=(const uint8_t *)message;
    size_t content_length=sizeof(message)-1;
    ok=hs_verify_der(hpkcs7_vec_rsa_att,content,content_length,true,"openssl rsa attached") && ok;
    ok=hs_verify_der(hpkcs7_vec_rsa_det,content,content_length,true,"openssl rsa detached") && ok;
    ok=hs_verify_der(hpkcs7_vec_rsa_pss_att,content,content_length,true,"openssl rsa pss") && ok;
    ok=hs_verify_der(hpkcs7_vec_rsa_noattr_att,content,content_length,true,"openssl rsa noattr") && ok;
    ok=hs_verify_der(hpkcs7_vec_ec_att,content,content_length,true,"openssl ecdsa") && ok;
    ok=hs_verify_der(hpkcs7_vec_ed25519_att,content,content_length,true,"openssl ed25519") && ok;
    ok=hs_verify_der(hpkcs7_vec_ed448_att,content,content_length,true,"openssl ed448") && ok;
    ok=hs_verify_der(hpkcs7_vec_dsa_att,content,content_length,true,"openssl dsa") && ok;
    ok=hs_verify_der(hpkcs7_vec_sm2_att,content,content_length,true,"openssl sm2") && ok;
    ok=hs_verify_der(hpkcs7_vec_mldsa_att,content,content_length,true,"openssl ml-dsa") && ok;
    ok=hs_verify_der(hpkcs7_vec_multi_att,content,content_length,true,"openssl multi signer") && ok;
    ok=hs_verify_der(hpkcs7_openssl42_vec_signed_att,content,content_length,true,"openssl42 rsa attached") && ok;
    {
        std::vector<uint8_t> der=hs_bytes(hpkcs7_vec_rsa_nocerts_att);
        hpkcs7_signed_data_t data;
        hpkcs7_status_t status=hpkcs7_signed_data_parse(der.data(),der.size(),NULL,&data);
        ok=hs_expect_status(status,HPKCS7_OK,"openssl nocerts parse") && ok;
        hpkcs7_signed_data_verify_options_t options;
        memset(&options,0,sizeof(options));
        ok=hs_expect_status(hpkcs7_signed_data_verify(&data,&options,NULL),HPKCS7_ERROR_CERTIFICATE_NOT_FOUND,"nocerts missing external") && ok;
        std::vector<uint8_t> cert=hs_bytes(hpkcs7_vec_rsa_cert);
        hpkcs7_slice_t slices[1];
        slices[0].data=cert.data();
        slices[0].length=cert.size();
        options.extra_certificates=slices;
        options.extra_certificate_count=1;
        ok=hs_expect_status(hpkcs7_signed_data_verify(&data,&options,NULL),HPKCS7_OK,"nocerts external cert") && ok;
        hpkcs7_signed_data_free(&data);
    }
    {
        std::vector<uint8_t> der=hs_bytes(hpkcs7_vec_rsa_det);
        hpkcs7_signed_data_t data;
        ok=hs_expect_status(hpkcs7_signed_data_parse(der.data(),der.size(),NULL,&data),HPKCS7_OK,"detached parse") && ok;
        ok=hs_expect_status(hpkcs7_signed_data_verify(&data,NULL,NULL),HPKCS7_ERROR_MISSING,"detached missing content") && ok;
        hpkcs7_signed_data_verify_options_t options;
        memset(&options,0,sizeof(options));
        static const uint8_t wrong[]="hello cms!";
        options.detached_content=wrong;
        options.detached_content_length=sizeof(wrong)-1;
        ok=hs_expect_status(hpkcs7_signed_data_verify(&data,&options,NULL),HPKCS7_ERROR_INVALID_SIGNATURE,"detached wrong content") && ok;
        options.detached_content=content;
        options.detached_content_length=content_length;
        ok=hs_expect_status(hpkcs7_signed_data_verify(&data,&options,NULL),HPKCS7_OK,"detached right content") && ok;
        hpkcs7_signed_data_free(&data);
    }
    return ok;
}

static bool hs_test_tamper_and_negative(void)
{
    bool ok=true;
    std::vector<uint8_t> base=hs_bytes(hpkcs7_vec_rsa_att);
    {
        hpkcs7_signed_data_t data;
        hpkcs7_status_t status=hpkcs7_signed_data_parse(base.data(),base.size(),NULL,&data);
        ok=hs_expect_status(status,HPKCS7_OK,"tamper base parse") && ok;
        hpkcs7_signed_data_verify_options_t options;
        memset(&options,0,sizeof(options));
        ok=hs_expect_status(hpkcs7_signed_data_verify(&data,&options,NULL),HPKCS7_OK,"tamper base verify") && ok;
        data.encapsulated_content_info.content[0]^=0x01U;
        ok=hs_expect_status(hpkcs7_signed_data_verify(&data,&options,NULL),HPKCS7_ERROR_INVALID_SIGNATURE,"tamper content") && ok;
        hpkcs7_signed_data_free(&data);
    }
    {
        hpkcs7_signed_data_t data;
        hpkcs7_status_t status=hpkcs7_signed_data_parse(base.data(),base.size(),NULL,&data);
        ok=hs_expect_status(status,HPKCS7_OK,"tamper sig parse") && ok;
        data.signer_infos[0].signature[data.signer_infos[0].signature_length-1]^=0x01U;
        hpkcs7_signed_data_verify_options_t options;
        memset(&options,0,sizeof(options));
        ok=hs_expect_status(hpkcs7_signed_data_verify(&data,&options,NULL),HPKCS7_ERROR_INVALID_SIGNATURE,"tamper signature") && ok;
        hpkcs7_signed_data_free(&data);
    }
    {
        hpkcs7_signed_data_t data;
        hpkcs7_status_t status=hpkcs7_signed_data_parse(base.data(),base.size(),NULL,&data);
        ok=hs_expect_status(status,HPKCS7_OK,"tamper attr parse") && ok;
        hpkcs7_attribute_t *attribute=&data.signer_infos[0].signed_attributes.items[0];
        if(attribute->value_count==1)
        {
            attribute->values[0][attribute->value_lengths[0]-1]^=0x01U;
        }
        hpkcs7_signed_data_verify_options_t options;
        memset(&options,0,sizeof(options));
        status=hpkcs7_signed_data_verify(&data,&options,NULL);
        ok=hs_expect((status==HPKCS7_ERROR_INVALID_SIGNATURE) || (status==HPKCS7_ERROR_INVALID_ATTRIBUTE),"tamper attr") && ok;
        hpkcs7_signed_data_free(&data);
    }
    {
        hpkcs7_signed_data_t data;
        hpkcs7_status_t status=hpkcs7_signed_data_parse(base.data(),base.size(),NULL,&data);
        ok=hs_expect_status(status,HPKCS7_OK,"tamper ct parse") && ok;
        for(size_t i=0; i<data.signer_infos[0].signed_attributes.count; i++)
        {
            unsigned char oid[]={0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x09,0x03};
            hpkcs7_attribute_t *attribute=&data.signer_infos[0].signed_attributes.items[i];
            if((attribute->type.length==sizeof(oid)) && (memcmp(attribute->type.data,oid,sizeof(oid))==0))
            {
                attribute->values[0][attribute->value_lengths[0]-1]^=0x01U;
                break;
            }
        }
        hpkcs7_signed_data_verify_options_t options;
        memset(&options,0,sizeof(options));
        status=hpkcs7_signed_data_verify(&data,&options,NULL);
        ok=hs_expect(status!=HPKCS7_OK,"tamper content-type") && ok;
        hpkcs7_signed_data_free(&data);
    }
    for(size_t cut=0; cut<base.size(); cut+=((cut<64)?1:17))
    {
        std::vector<uint8_t> truncated(base.begin(),base.begin()+cut);
        hpkcs7_signed_data_t data;
        memset(&data,0xAA,sizeof(data));
        hpkcs7_status_t status=hpkcs7_signed_data_parse(truncated.data(),truncated.size(),NULL,&data);
        ok=hs_expect(status!=HPKCS7_OK,"truncated reject") && ok;
        ok=hs_expect(hs_is_zero_signed_data(&data),"truncated zero") && ok;
        hpkcs7_signed_data_free(&data);
    }
    {
        std::vector<uint8_t> trailing=base;
        trailing.push_back(0x00);
        hpkcs7_signed_data_t data;
        ok=hs_expect_status(hpkcs7_signed_data_parse(trailing.data(),trailing.size(),NULL,&data),
                            HPKCS7_ERROR_TRAILING_DATA,"trailing reject") && ok;
        hpkcs7_signed_data_free(&data);
    }
    {
        std::vector<uint8_t> unknown=base;
        static const uint8_t digest_oid[]={0x06,0x09,0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x02,0x01};
        for(size_t i=0; (i+sizeof(digest_oid))<=unknown.size(); i++)
        {
            if(memcmp(&unknown[i],digest_oid,sizeof(digest_oid))==0)
            {
                unknown[i+sizeof(digest_oid)-1]=0x7F;
            }
        }
        hpkcs7_signed_data_t data;
        ok=hs_expect_status(hpkcs7_signed_data_parse(unknown.data(),unknown.size(),NULL,&data),
                            HPKCS7_ERROR_UNSUPPORTED_ALGORITHM,"unknown digest reject") && ok;
        hpkcs7_signed_data_free(&data);
    }
    {
        hpkcs7_limits_t limits;
        hpkcs7_limits_init(&limits);
        hpkcs7_signed_data_t data;
        limits.max_input_length=base.size()-1;
        ok=hs_expect_status(hpkcs7_signed_data_parse(base.data(),base.size(),&limits,&data),
                            HPKCS7_ERROR_TOO_LARGE,"limit input") && ok;
        hpkcs7_signed_data_free(&data);
        hpkcs7_limits_init(&limits);
        limits.max_signers=0;
        ok=hs_expect_status(hpkcs7_signed_data_parse(base.data(),base.size(),&limits,&data),
                            HPKCS7_ERROR_TOO_MANY_ELEMENTS,"limit signers") && ok;
        hpkcs7_signed_data_free(&data);
        hpkcs7_limits_init(&limits);
        limits.max_certificates=0;
        ok=hs_expect_status(hpkcs7_signed_data_parse(base.data(),base.size(),&limits,&data),
                            HPKCS7_ERROR_TOO_MANY_ELEMENTS,"limit certs") && ok;
        hpkcs7_signed_data_free(&data);
        hpkcs7_limits_init(&limits);
        limits.max_signature_length=8;
        ok=hs_expect_status(hpkcs7_signed_data_parse(base.data(),base.size(),&limits,&data),
                            HPKCS7_ERROR_TOO_LARGE,"limit signature") && ok;
        hpkcs7_signed_data_free(&data);
        hpkcs7_limits_init(&limits);
        limits.max_depth=1;
        ok=hs_expect_status(hpkcs7_signed_data_parse(base.data(),base.size(),&limits,&data),
                            HPKCS7_ERROR_DEPTH_EXCEEDED,"limit depth") && ok;
        hpkcs7_signed_data_free(&data);
        hpkcs7_limits_init(&limits);
        limits.max_elements=4;
        ok=hs_expect_status(hpkcs7_signed_data_parse(base.data(),base.size(),&limits,&data),
                            HPKCS7_ERROR_TOO_MANY_ELEMENTS,"limit elements") && ok;
        hpkcs7_signed_data_free(&data);
        hpkcs7_limits_init(&limits);
        limits.max_attributes=1;
        ok=hs_expect_status(hpkcs7_signed_data_parse(base.data(),base.size(),&limits,&data),
                            HPKCS7_ERROR_TOO_MANY_ELEMENTS,"limit attributes") && ok;
        hpkcs7_signed_data_free(&data);
        hpkcs7_limits_init(&limits);
        limits.max_content_length=8;
        ok=hs_expect_status(hpkcs7_signed_data_parse(base.data(),base.size(),&limits,&data),
                            HPKCS7_ERROR_TOO_LARGE,"limit content") && ok;
        hpkcs7_signed_data_free(&data);
    }
    {
        hpkcs7_signed_data_t data;
        ok=hs_expect_status(hpkcs7_signed_data_parse(base.data(),base.size(),NULL,&data),HPKCS7_OK,"attr encode parse") && ok;
        for(size_t i=0; i<data.signer_infos[0].signed_attributes.count; i++)
        {
            unsigned char oid[]={0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x09,0x04};
            hpkcs7_attribute_t *attribute=&data.signer_infos[0].signed_attributes.items[i];
            if((attribute->type.length==sizeof(oid)) && (memcmp(attribute->type.data,oid,sizeof(oid))==0))
            {
                static const uint8_t content_type_oid[]={0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x09,0x03};
                hpkcs7_oid_free(&attribute->type);
                hpkcs7_status_t copy_status=hpkcs7_oid_copy(&attribute->type,content_type_oid,sizeof(content_type_oid),NULL);
                ok=hs_expect_status(copy_status,HPKCS7_OK,"attr corrupt oid") && ok;
                break;
            }
        }
        size_t out_len=0;
        hpkcs7_status_t status=hpkcs7_signed_data_encode(&data,NULL,0,&out_len,NULL);
        ok=hs_expect(status!=HPKCS7_OK,"missing attr encode reject") && ok;
        hpkcs7_signed_data_free(&data);
    }
    {
        std::vector<uint8_t> unknown=base;
        static const uint8_t signature_oid[]={0x06,0x09,0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x01,0x01};
        size_t found=SIZE_MAX;
        for(size_t i=0; (i+sizeof(signature_oid))<=unknown.size(); i++)
        {
            if(memcmp(&unknown[i],signature_oid,sizeof(signature_oid))==0)
            {
                found=i;
            }
        }
        ok=hs_expect(found!=SIZE_MAX,"signature oid locate") && ok;
        if(found!=SIZE_MAX)
        {
            unknown[found+sizeof(signature_oid)-1]=0x7F;
            hpkcs7_signed_data_t data;
            ok=hs_expect_status(hpkcs7_signed_data_parse(unknown.data(),unknown.size(),NULL,&data),
                                HPKCS7_ERROR_UNSUPPORTED_ALGORITHM,"unknown signature reject") && ok;
            hpkcs7_signed_data_free(&data);
        }
    }
    {
        std::vector<uint8_t> bad_time=base;
        size_t found=SIZE_MAX;
        for(size_t i=0; (i+15)<=bad_time.size(); i++)
        {
            if((bad_time[i]==0x17) && (bad_time[i+1]==0x0D) && (bad_time[i+14]=='Z'))
            {
                found=i;
            }
        }
        ok=hs_expect(found!=SIZE_MAX,"signing time locate") && ok;
        if(found!=SIZE_MAX)
        {
            bad_time[found+2]=(uint8_t)'X';
            hpkcs7_signed_data_t data;
            ok=hs_expect_status(hpkcs7_signed_data_parse(bad_time.data(),bad_time.size(),NULL,&data),
                                HPKCS7_ERROR_INVALID_ATTRIBUTE,"invalid signing time reject") && ok;
            hpkcs7_signed_data_free(&data);
        }
    }
    return ok;
}

static bool hs_test_identifier_and_pem(void)
{
    bool ok=true;
    /* 从证书中提取的标识可通过SignedData签名覆盖，这里检查独立编解码与非法标签。 */
    static const uint8_t issuer_serial[]={
        0x30,0x11,0x30,0x0C,0x31,0x0A,0x30,0x08,0x06,0x03,0x55,0x04,0x03,0x0C,0x01,0x41,
        0x02,0x01,0x02
    };
    hpkcs7_signer_identifier_t identifier;
    hpkcs7_signer_identifier_init(&identifier);
    hpkcs7_status_t status=hpkcs7_signer_identifier_parse(issuer_serial,sizeof(issuer_serial),NULL,&identifier);
    ok=hs_expect_status(status,HPKCS7_OK,"sid parse issuer") && ok;
    ok=hs_expect(identifier.type==HPKCS7_SIGNER_IDENTIFIER_ISSUER_AND_SERIAL,"sid type issuer") && ok;
    size_t encoded_length=0;
    status=hpkcs7_signer_identifier_encode(&identifier,NULL,0,&encoded_length,NULL);
    ok=hs_expect_status(status,HPKCS7_OK,"sid encode length") && ok;
    std::vector<uint8_t> encoded(encoded_length);
    status=hpkcs7_signer_identifier_encode(&identifier,encoded.data(),encoded.size(),&encoded_length,NULL);
    ok=hs_expect_status(status,HPKCS7_OK,"sid encode") && ok;
    ok=hs_expect((encoded.size()==sizeof(issuer_serial)) && (memcmp(encoded.data(),issuer_serial,sizeof(issuer_serial))==0),"sid issuer roundtrip") && ok;
    hpkcs7_signer_identifier_free(&identifier);
    {
        static const uint8_t ski_der[]={0x80,0x04,0x11,0x22,0x33,0x44};
        status=hpkcs7_signer_identifier_parse(ski_der,sizeof(ski_der),NULL,&identifier);
        ok=hs_expect_status(status,HPKCS7_OK,"sid parse ski") && ok;
        ok=hs_expect(identifier.type==HPKCS7_SIGNER_IDENTIFIER_SUBJECT_KEY_IDENTIFIER,"sid type ski") && ok;
        encoded_length=0;
        status=hpkcs7_signer_identifier_encode(&identifier,NULL,0,&encoded_length,NULL);
        ok=hs_expect_status(status,HPKCS7_OK,"sid ski encode length") && ok;
        std::vector<uint8_t> ski_encoded(encoded_length);
        status=hpkcs7_signer_identifier_encode(&identifier,ski_encoded.data(),ski_encoded.size(),&encoded_length,NULL);
        ok=hs_expect_status(status,HPKCS7_OK,"sid ski encode") && ok;
        ok=hs_expect((ski_encoded.size()==sizeof(ski_der)) && (memcmp(ski_encoded.data(),ski_der,sizeof(ski_der))==0),"sid ski roundtrip") && ok;
        hpkcs7_signer_identifier_free(&identifier);
        static const uint8_t invalid_ski[]={0x04,0x04,0x11,0x22,0x33,0x44};
        ok=hs_expect_status(hpkcs7_signer_identifier_parse(invalid_ski,sizeof(invalid_ski),NULL,&identifier),
                            HPKCS7_ERROR_UNEXPECTED_TAG,"sid universal octet reject") && ok;
        hpkcs7_signer_identifier_free(&identifier);
    }
    {
        std::vector<uint8_t> der=hs_bytes(hpkcs7_vec_rsa_att);
        hpkcs7_signed_data_t data;
        status=hpkcs7_signed_data_parse(der.data(),der.size(),NULL,&data);
        ok=hs_expect_status(status,HPKCS7_OK,"pem parse base") && ok;
        size_t pem_length=0;
        status=hpkcs7_pem_encode(der.data(),der.size(),"CMS",NULL,0,&pem_length);
        ok=hs_expect_status(status,HPKCS7_OK,"pem encode length") && ok;
        std::vector<uint8_t> pem(pem_length);
        status=hpkcs7_pem_encode(der.data(),der.size(),"CMS",pem.data(),pem.size(),&pem_length);
        ok=hs_expect_status(status,HPKCS7_OK,"pem encode") && ok;
        hpkcs7_signed_data_t parsed;
        status=hpkcs7_signed_data_parse_pem(pem.data(),pem.size(),"CMS",NULL,&parsed);
        ok=hs_expect_status(status,HPKCS7_OK,"pem parse signed") && ok;
        hpkcs7_signed_data_verify_options_t options;
        memset(&options,0,sizeof(options));
        ok=hs_expect_status(hpkcs7_signed_data_verify(&parsed,&options,NULL),HPKCS7_OK,"pem verify") && ok;
        hpkcs7_signed_data_free(&parsed);
        status=hpkcs7_signed_data_parse_pem(pem.data(),pem.size(),"PKCS7",NULL,&parsed);
        ok=hs_expect(status!=HPKCS7_OK,"pem wrong label reject") && ok;
        hpkcs7_signed_data_free(&parsed);
        hpkcs7_signed_data_free(&data);
    }
    return ok;
}

static bool hs_test_sign_algorithms(void)
{
    bool ok=true;
    hs_rsa_material rsa;
    hs_ec_material ec;
    hs_ed_material ed25519;
    hs_ed_material ed448;
    hs_sm2_material sm2;
    ok=hs_expect(rsa.init() && ec.init() && ed25519.init(hpkcs7_vec_ed25519_priv)
                 && ed448.init(hpkcs7_vec_ed448_priv) && sm2.init(),"key material init") && ok;
    if(!ok)
    {
        return false;
    }
    std::vector<uint8_t> rsa_cert=hs_bytes(hpkcs7_vec_rsa_cert);
    std::vector<uint8_t> ec_cert=hs_bytes(hpkcs7_vec_ec_cert);
    std::vector<uint8_t> ed25519_cert=hs_bytes(hpkcs7_vec_ed25519_cert);
    std::vector<uint8_t> ed448_cert=hs_bytes(hpkcs7_vec_ed448_cert);
    std::vector<uint8_t> sm2_cert=hs_bytes(hpkcs7_vec_sm2_cert);
    std::vector<uint8_t> extra_cert=hs_bytes(hpkcs7_vec_dsa_cert);
    std::vector<uint8_t> crl=hs_bytes(hpkcs7_vec_crl);
    static const char message[]="hello cms\n";
    const uint8_t *content=(const uint8_t *)message;
    size_t content_length=sizeof(message)-1;

    hpkcs7_attributes_t extra_attributes;
    hpkcs7_attributes_init(&extra_attributes);
    {
        static const char attr_hex[]="310c300a06032a03043103020101";
        std::vector<uint8_t> attr_der=hs_bytes(attr_hex);
        ok=hs_expect_status(hpkcs7_attributes_parse(attr_der.data(),attr_der.size(),NULL,&extra_attributes),
                            HPKCS7_OK,"extra attributes parse") && ok;
    }

    /* RSA attached with signedTime/additional/unsigned attributes */
    {
        hpkcs7_signer_params_t signer_params;
        memset(&signer_params,0,sizeof(signer_params));
        signer_params.certificate=rsa_cert.data();
        signer_params.certificate_length=rsa_cert.size();
        signer_params.private_key=&rsa.key;
        signer_params.signature_algorithm=HX509_SIGNATURE_ALGORITHM_RSA_SHA256;
        signer_params.digest_algorithm=HX509_DIGEST_ALGORITHM_SHA256;
        signer_params.identifier_type=HPKCS7_SIGNER_IDENTIFIER_ISSUER_AND_SERIAL;
        signer_params.include_signing_time=true;
        signer_params.signing_time=1796342400;
        signer_params.additional_signed_attributes=&extra_attributes;
        signer_params.unsigned_attributes=&extra_attributes;
        hpkcs7_signed_data_sign_params_t params;
        memset(&params,0,sizeof(params));
        params.content=content;
        params.content_length=content_length;
        params.signers=&signer_params;
        params.signer_count=1;
        hpkcs7_signed_data_t signed_data;
        hpkcs7_status_t status=hpkcs7_signed_data_sign(&params,&signed_data,NULL);
        ok=hs_expect_status(status,HPKCS7_OK,"rsa sign") && ok;
        if(status==HPKCS7_OK)
        {
            ok=hs_expect(signed_data.version==1,"rsa sign version") && ok;
            ok=hs_expect(signed_data.signer_info_count==1,"rsa sign count") && ok;
            ok=hs_expect(signed_data.signer_infos[0].has_signed_attributes,"rsa sign attrs") && ok;
            ok=hs_expect(signed_data.signer_infos[0].has_unsigned_attributes,"rsa sign unsigned attrs") && ok;
            ok=hs_expect(signed_data.signer_infos[0].signed_attributes.count==4,"rsa sign attr count") && ok;
            ok=hs_expect(signed_data.has_certificates && (signed_data.certificates.count==1),"rsa cert embedded") && ok;
            size_t encoded_length=0;
            status=hpkcs7_signed_data_encode(&signed_data,NULL,0,&encoded_length,NULL);
            ok=hs_expect_status(status,HPKCS7_OK,"rsa encoded length") && ok;
            std::vector<uint8_t> encoded(encoded_length);
            status=hpkcs7_signed_data_encode(&signed_data,encoded.data(),encoded.size(),&encoded_length,NULL);
            ok=hs_expect_status(status,HPKCS7_OK,"rsa encode") && ok;
            hpkcs7_signed_data_t parsed;
            status=hpkcs7_signed_data_parse(encoded.data(),encoded_length,NULL,&parsed);
            ok=hs_expect_status(status,HPKCS7_OK,"rsa parse self") && ok;
            hpkcs7_signed_data_verify_options_t options;
            memset(&options,0,sizeof(options));
            ok=hs_expect_status(hpkcs7_signed_data_verify(&parsed,&options,NULL),HPKCS7_OK,"rsa verify self") && ok;
            size_t roundtrip_length=0;
            status=hpkcs7_signed_data_encode(&parsed,NULL,0,&roundtrip_length,NULL);
            ok=hs_expect_status(status,HPKCS7_OK,"rsa roundtrip length") && ok;
            ok=hs_expect(roundtrip_length==encoded_length,"rsa roundtrip length eq") && ok;
            if(roundtrip_length==encoded_length)
            {
                std::vector<uint8_t> roundtrip(roundtrip_length);
                status=hpkcs7_signed_data_encode(&parsed,roundtrip.data(),roundtrip.size(),&roundtrip_length,NULL);
                ok=hs_expect_status(status,HPKCS7_OK,"rsa roundtrip encode") && ok;
                ok=hs_expect(memcmp(roundtrip.data(),encoded.data(),encoded_length)==0,"rsa roundtrip eq") && ok;
            }
            hpkcs7_signed_data_free(&parsed);
        }
        hpkcs7_signed_data_free(&signed_data);
    }

    /* RSA PSS detached with SKI */
    {
        rsa.key.pss_hash=HPSS_HASH_SHA256;
        rsa.key.pss_mgf1_hash=HPSS_HASH_SHA256;
        rsa.key.pss_salt_length=32;
        hpkcs7_signer_params_t signer_params;
        memset(&signer_params,0,sizeof(signer_params));
        signer_params.certificate=rsa_cert.data();
        signer_params.certificate_length=rsa_cert.size();
        signer_params.private_key=&rsa.key;
        signer_params.signature_algorithm=HX509_SIGNATURE_ALGORITHM_RSA_PSS;
        signer_params.digest_algorithm=HX509_DIGEST_ALGORITHM_SHA256;
        signer_params.identifier_type=HPKCS7_SIGNER_IDENTIFIER_SUBJECT_KEY_IDENTIFIER;
        hpkcs7_signed_data_sign_params_t params;
        memset(&params,0,sizeof(params));
        params.content=content;
        params.content_length=content_length;
        params.detached=true;
        params.signers=&signer_params;
        params.signer_count=1;
        hpkcs7_signed_data_t signed_data;
        hpkcs7_status_t status=hpkcs7_signed_data_sign(&params,&signed_data,NULL);
        ok=hs_expect_status(status,HPKCS7_OK,"pss detach sign") && ok;
        if(status==HPKCS7_OK)
        {
            ok=hs_expect(signed_data.version==3,"pss detach version") && ok;
            ok=hs_expect(signed_data.signer_infos[0].version==3,"pss signer version") && ok;
            ok=hs_expect(!signed_data.encapsulated_content_info.has_content,"pss detach no content") && ok;
            size_t encoded_length=0;
            status=hpkcs7_signed_data_encode(&signed_data,NULL,0,&encoded_length,NULL);
            ok=hs_expect_status(status,HPKCS7_OK,"pss detach encode length") && ok;
            std::vector<uint8_t> encoded(encoded_length);
            status=hpkcs7_signed_data_encode(&signed_data,encoded.data(),encoded.size(),&encoded_length,NULL);
            ok=hs_expect_status(status,HPKCS7_OK,"pss detach encode") && ok;
            hpkcs7_signed_data_t parsed;
            status=hpkcs7_signed_data_parse(encoded.data(),encoded_length,NULL,&parsed);
            ok=hs_expect_status(status,HPKCS7_OK,"pss detach parse") && ok;
            hpkcs7_signed_data_verify_options_t options;
            memset(&options,0,sizeof(options));
            options.detached_content=content;
            options.detached_content_length=content_length;
            ok=hs_expect_status(hpkcs7_signed_data_verify(&parsed,&options,NULL),HPKCS7_OK,"pss detach verify") && ok;
            options.detached_content=(const uint8_t *)"other";
            options.detached_content_length=5;
            ok=hs_expect_status(hpkcs7_signed_data_verify(&parsed,&options,NULL),HPKCS7_ERROR_INVALID_SIGNATURE,"pss detach wrong") && ok;
            options.detached_content=content;
            options.detached_content_length=content_length+1;
            ok=hs_expect_status(hpkcs7_signed_data_verify(&parsed,&options,NULL),HPKCS7_ERROR_INVALID_SIGNATURE,"pss detach length") && ok;
            hpkcs7_signed_data_free(&parsed);
        }
        hpkcs7_signed_data_free(&signed_data);
        rsa.key.pss_hash=static_cast<hpss_hash_algorithm_t>(0); rsa.key.pss_mgf1_hash=static_cast<hpss_hash_algorithm_t>(0); rsa.key.pss_salt_length=0;
    }

    /* No signed attributes */
    {
        hpkcs7_signer_params_t signer_params;
        memset(&signer_params,0,sizeof(signer_params));
        signer_params.certificate=rsa_cert.data();
        signer_params.certificate_length=rsa_cert.size();
        signer_params.private_key=&rsa.key;
        signer_params.signature_algorithm=HX509_SIGNATURE_ALGORITHM_RSA_SHA256;
        signer_params.digest_algorithm=HX509_DIGEST_ALGORITHM_SHA256;
        signer_params.omit_signed_attributes=true;
        hpkcs7_signed_data_sign_params_t params;
        memset(&params,0,sizeof(params));
        params.content=content;
        params.content_length=content_length;
        params.signers=&signer_params;
        params.signer_count=1;
        hpkcs7_signed_data_t signed_data;
        hpkcs7_status_t status=hpkcs7_signed_data_sign(&params,&signed_data,NULL);
        ok=hs_expect_status(status,HPKCS7_OK,"noattr sign") && ok;
        if(status==HPKCS7_OK)
        {
            ok=hs_expect(!signed_data.signer_infos[0].has_signed_attributes,"noattr flag") && ok;
            size_t encoded_length=0;
            hpkcs7_signed_data_encode(&signed_data,NULL,0,&encoded_length,NULL);
            std::vector<uint8_t> encoded(encoded_length);
            status=hpkcs7_signed_data_encode(&signed_data,encoded.data(),encoded.size(),&encoded_length,NULL);
            ok=hs_expect_status(status,HPKCS7_OK,"noattr encode") && ok;
            hpkcs7_signed_data_t parsed;
            status=hpkcs7_signed_data_parse(encoded.data(),encoded_length,NULL,&parsed);
            ok=hs_expect_status(status,HPKCS7_OK,"noattr parse") && ok;
            hpkcs7_signed_data_verify_options_t options;
            memset(&options,0,sizeof(options));
            ok=hs_expect_status(hpkcs7_signed_data_verify(&parsed,&options,NULL),HPKCS7_OK,"noattr verify") && ok;
            hpkcs7_signed_data_free(&parsed);
        }
        hpkcs7_signed_data_free(&signed_data);
    }

    /* Multi signer with extra certificate and CRL */
    {
        hpkcs7_signer_params_t signer_params[3];
        memset(signer_params,0,sizeof(signer_params));
        signer_params[0].certificate=rsa_cert.data();
        signer_params[0].certificate_length=rsa_cert.size();
        signer_params[0].private_key=&rsa.key;
        signer_params[0].signature_algorithm=HX509_SIGNATURE_ALGORITHM_RSA_SHA256;
        signer_params[0].digest_algorithm=HX509_DIGEST_ALGORITHM_SHA256;
        signer_params[0].include_signing_time=true;
        signer_params[0].signing_time=1796342400;
        signer_params[1].certificate=ec_cert.data();
        signer_params[1].certificate_length=ec_cert.size();
        signer_params[1].private_key=&ec.key;
        signer_params[1].signature_algorithm=HX509_SIGNATURE_ALGORITHM_ECDSA_SHA256;
        signer_params[1].digest_algorithm=HX509_DIGEST_ALGORITHM_SHA256;
        signer_params[2].certificate=ed25519_cert.data();
        signer_params[2].certificate_length=ed25519_cert.size();
        signer_params[2].private_key=&ed25519.key;
        signer_params[2].signature_algorithm=HX509_SIGNATURE_ALGORITHM_ED25519;
        signer_params[2].digest_algorithm=HX509_DIGEST_ALGORITHM_SHA512;
        signer_params[2].identifier_type=HPKCS7_SIGNER_IDENTIFIER_SUBJECT_KEY_IDENTIFIER;
        hpkcs7_certificate_choice_t extra_choice;
        memset(&extra_choice,0,sizeof(extra_choice));
        extra_choice.type=HPKCS7_CERTIFICATE_CHOICE_CERTIFICATE;
        extra_choice.der=extra_cert.data();
        extra_choice.der_length=extra_cert.size();
        hpkcs7_revocation_choice_t crl_choice;
        memset(&crl_choice,0,sizeof(crl_choice));
        crl_choice.type=HPKCS7_REVOCATION_CHOICE_CRL;
        crl_choice.der=crl.data();
        crl_choice.der_length=crl.size();
        hpkcs7_signed_data_sign_params_t params;
        memset(&params,0,sizeof(params));
        params.content=content;
        params.content_length=content_length;
        params.detached=true;
        params.signers=signer_params;
        params.signer_count=3;
        params.certificates=&extra_choice;
        params.certificate_count=1;
        params.crls=&crl_choice;
        params.crl_count=1;
        hpkcs7_signed_data_t signed_data;
        hpkcs7_status_t status=hpkcs7_signed_data_sign(&params,&signed_data,NULL);
        ok=hs_expect_status(status,HPKCS7_OK,"multi sign") && ok;
        if(status==HPKCS7_OK)
        {
            ok=hs_expect(signed_data.version==3,"multi version") && ok;
            ok=hs_expect(signed_data.signer_info_count==3,"multi count") && ok;
            ok=hs_expect(signed_data.digest_algorithms.count==2,"multi digest count") && ok;
            ok=hs_expect(signed_data.has_certificates && (signed_data.certificates.count==4),"multi cert count") && ok;
            ok=hs_expect(signed_data.has_crls && (signed_data.crls.count==1),"multi crl count") && ok;
            size_t encoded_length=0;
            status=hpkcs7_signed_data_encode(&signed_data,NULL,0,&encoded_length,NULL);
            ok=hs_expect_status(status,HPKCS7_OK,"multi encode length") && ok;
            std::vector<uint8_t> encoded(encoded_length);
            status=hpkcs7_signed_data_encode(&signed_data,encoded.data(),encoded.size(),&encoded_length,NULL);
            ok=hs_expect_status(status,HPKCS7_OK,"multi encode") && ok;
            hpkcs7_signed_data_t parsed;
            status=hpkcs7_signed_data_parse(encoded.data(),encoded_length,NULL,&parsed);
            ok=hs_expect_status(status,HPKCS7_OK,"multi parse") && ok;
            hpkcs7_signed_data_verify_options_t options;
            memset(&options,0,sizeof(options));
            options.detached_content=content;
            options.detached_content_length=content_length;
            ok=hs_expect_status(hpkcs7_signed_data_verify(&parsed,&options,NULL),HPKCS7_OK,"multi verify") && ok;
            hpkcs7_signed_data_free(&parsed);
            hpkcs7_signed_data_free(&signed_data);
        }
        else
        {
            hpkcs7_signed_data_free(&signed_data);
        }
    }

    /* Ed448, SM2 signing */
    {
        hx509_private_key_t *keys[2]={&ed448.key,&sm2.key};
        std::vector<uint8_t> *certs[2]={&ed448_cert,&sm2_cert};
        hx509_signature_algorithm_t algorithms[2]={HX509_SIGNATURE_ALGORITHM_ED448,HX509_SIGNATURE_ALGORITHM_SM2_SM3};
        hx509_digest_algorithm_t digests[2]={HX509_DIGEST_ALGORITHM_SHA512,HX509_DIGEST_ALGORITHM_SM3};
        for(size_t i=0; i<2; i++)
        {
            hpkcs7_signer_params_t signer_params;
            memset(&signer_params,0,sizeof(signer_params));
            signer_params.certificate=certs[i]->data();
            signer_params.certificate_length=certs[i]->size();
            signer_params.private_key=keys[i];
            signer_params.signature_algorithm=algorithms[i];
            signer_params.digest_algorithm=digests[i];
            hpkcs7_signed_data_sign_params_t params;
            memset(&params,0,sizeof(params));
            params.content=content;
            params.content_length=content_length;
            params.signers=&signer_params;
            params.signer_count=1;
            hpkcs7_signed_data_t signed_data;
            hpkcs7_status_t status=hpkcs7_signed_data_sign(&params,&signed_data,NULL);
            ok=hs_expect_status(status,HPKCS7_OK,(i==0)?"ed448 sign":"sm2 sign") && ok;
            if(status==HPKCS7_OK)
            {
                size_t encoded_length=0;
                hpkcs7_signed_data_encode(&signed_data,NULL,0,&encoded_length,NULL);
                std::vector<uint8_t> encoded(encoded_length);
                status=hpkcs7_signed_data_encode(&signed_data,encoded.data(),encoded.size(),&encoded_length,NULL);
                ok=hs_expect_status(status,HPKCS7_OK,(i==0)?"ed448 encode":"sm2 encode") && ok;
                hpkcs7_signed_data_t parsed;
                status=hpkcs7_signed_data_parse(encoded.data(),encoded_length,NULL,&parsed);
                ok=hs_expect_status(status,HPKCS7_OK,(i==0)?"ed448 parse":"sm2 parse") && ok;
                hpkcs7_signed_data_verify_options_t options;
                memset(&options,0,sizeof(options));
                ok=hs_expect_status(hpkcs7_signed_data_verify(&parsed,&options,NULL),HPKCS7_OK,(i==0)?"ed448 verify":"sm2 verify") && ok;
                hpkcs7_signed_data_free(&parsed);
            }
            hpkcs7_signed_data_free(&signed_data);
        }
    }

    /* Weak digests and mismatches */
    {
        hpkcs7_signer_params_t signer_params;
        memset(&signer_params,0,sizeof(signer_params));
        signer_params.certificate=rsa_cert.data();
        signer_params.certificate_length=rsa_cert.size();
        signer_params.private_key=&rsa.key;
        signer_params.signature_algorithm=HX509_SIGNATURE_ALGORITHM_RSA_SHA1;
        signer_params.digest_algorithm=HX509_DIGEST_ALGORITHM_SHA1;
        hpkcs7_signed_data_sign_params_t params;
        memset(&params,0,sizeof(params));
        params.content=content;
        params.content_length=content_length;
        params.signers=&signer_params;
        params.signer_count=1;
        hpkcs7_signed_data_t signed_data;
        ok=hs_expect_status(hpkcs7_signed_data_sign(&params,&signed_data,NULL),
                            HPKCS7_ERROR_WEAK_ALGORITHM,"weak sha1 sign reject") && ok;
        ok=hs_expect(hs_is_zero_signed_data(&signed_data),"weak sha1 sign zero") && ok;
        hpkcs7_signed_data_free(&signed_data);
        params.allow_weak_algorithms=true;
        hpkcs7_status_t status=hpkcs7_signed_data_sign(&params,&signed_data,NULL);
        ok=hs_expect_status(status,HPKCS7_OK,"weak sha1 sign allow") && ok;
        if(status==HPKCS7_OK)
        {
            size_t encoded_length=0;
            hpkcs7_signed_data_encode(&signed_data,NULL,0,&encoded_length,NULL);
            std::vector<uint8_t> encoded(encoded_length);
            status=hpkcs7_signed_data_encode(&signed_data,encoded.data(),encoded.size(),&encoded_length,NULL);
            ok=hs_expect_status(status,HPKCS7_OK,"weak sha1 encode") && ok;
            hpkcs7_signed_data_t parsed;
            status=hpkcs7_signed_data_parse(encoded.data(),encoded_length,NULL,&parsed);
            ok=hs_expect_status(status,HPKCS7_OK,"weak sha1 parse") && ok;
            hpkcs7_signed_data_verify_options_t options;
            memset(&options,0,sizeof(options));
            ok=hs_expect_status(hpkcs7_signed_data_verify(&parsed,&options,NULL),
                                HPKCS7_ERROR_WEAK_ALGORITHM,"weak sha1 verify reject") && ok;
            options.allow_weak_algorithms=true;
            ok=hs_expect_status(hpkcs7_signed_data_verify(&parsed,&options,NULL),
                                HPKCS7_OK,"weak sha1 verify allow") && ok;
            hpkcs7_signed_data_free(&parsed);
        }
        hpkcs7_signed_data_free(&signed_data);

        memset(&signer_params,0,sizeof(signer_params));
        signer_params.certificate=rsa_cert.data();
        signer_params.certificate_length=rsa_cert.size();
        signer_params.private_key=&rsa.key;
        signer_params.signature_algorithm=HX509_SIGNATURE_ALGORITHM_RSA_SHA256;
        signer_params.digest_algorithm=HX509_DIGEST_ALGORITHM_SHA384;
        memset(&params,0,sizeof(params));
        params.content=content;
        params.content_length=content_length;
        params.signers=&signer_params;
        params.signer_count=1;
        ok=hs_expect_status(hpkcs7_signed_data_sign(&params,&signed_data,NULL),
                            HPKCS7_ERROR_INVALID_PARAMETERS,"mismatch digest reject") && ok;
        hpkcs7_signed_data_free(&signed_data);
        params.allow_weak_algorithms=false;
        signer_params.signature_algorithm=HX509_SIGNATURE_ALGORITHM_RSA_SHA1;
        signer_params.digest_algorithm=HX509_DIGEST_ALGORITHM_SHA256;
        ok=hs_expect_status(hpkcs7_signed_data_sign(&params,&signed_data,NULL),
                            HPKCS7_ERROR_INVALID_PARAMETERS,"mismatch sha1 reject") && ok;
        hpkcs7_signed_data_free(&signed_data);
    }

    /* Empty attached content and non-data content type */
    {
        hpkcs7_signer_params_t signer_params;
        memset(&signer_params,0,sizeof(signer_params));
        signer_params.certificate=rsa_cert.data();
        signer_params.certificate_length=rsa_cert.size();
        signer_params.private_key=&rsa.key;
        signer_params.signature_algorithm=HX509_SIGNATURE_ALGORITHM_RSA_SHA256;
        signer_params.digest_algorithm=HX509_DIGEST_ALGORITHM_SHA256;
        hpkcs7_signed_data_sign_params_t params;
        memset(&params,0,sizeof(params));
        params.signers=&signer_params;
        params.signer_count=1;
        hpkcs7_signed_data_t signed_data;
        hpkcs7_status_t status=hpkcs7_signed_data_sign(&params,&signed_data,NULL);
        ok=hs_expect_status(status,HPKCS7_OK,"empty content sign") && ok;
        if(status==HPKCS7_OK)
        {
            ok=hs_expect(signed_data.encapsulated_content_info.has_content
                         && (signed_data.encapsulated_content_info.content_length==0),"empty content attached") && ok;
            size_t encoded_length=0;
            hpkcs7_signed_data_encode(&signed_data,NULL,0,&encoded_length,NULL);
            std::vector<uint8_t> encoded(encoded_length);
            status=hpkcs7_signed_data_encode(&signed_data,encoded.data(),encoded.size(),&encoded_length,NULL);
            ok=hs_expect_status(status,HPKCS7_OK,"empty content encode") && ok;
            hpkcs7_signed_data_t parsed;
            status=hpkcs7_signed_data_parse(encoded.data(),encoded_length,NULL,&parsed);
            ok=hs_expect_status(status,HPKCS7_OK,"empty content parse") && ok;
            hpkcs7_signed_data_verify_options_t options;
            memset(&options,0,sizeof(options));
            ok=hs_expect_status(hpkcs7_signed_data_verify(&parsed,&options,NULL),HPKCS7_OK,"empty content verify") && ok;
            hpkcs7_signed_data_free(&parsed);
        }
        hpkcs7_signed_data_free(&signed_data);
        size_t other_oid_length=0;
        const uint8_t *other_oid=hpkcs7_content_type_oid(HPKCS7_CONTENT_TYPE_DIGESTED_DATA,&other_oid_length);
        params.content_type=other_oid;
        params.content_type_length=other_oid_length;
        params.content=content;
        params.content_length=content_length;
        status=hpkcs7_signed_data_sign(&params,&signed_data,NULL);
        ok=hs_expect_status(status,HPKCS7_OK,"non-data content sign") && ok;
        if(status==HPKCS7_OK)
        {
            ok=hs_expect(signed_data.version==3,"non-data content version") && ok;
            size_t encoded_length=0;
            hpkcs7_signed_data_encode(&signed_data,NULL,0,&encoded_length,NULL);
            std::vector<uint8_t> encoded(encoded_length);
            status=hpkcs7_signed_data_encode(&signed_data,encoded.data(),encoded.size(),&encoded_length,NULL);
            ok=hs_expect_status(status,HPKCS7_OK,"non-data content encode") && ok;
            hpkcs7_signed_data_t parsed;
            status=hpkcs7_signed_data_parse(encoded.data(),encoded_length,NULL,&parsed);
            ok=hs_expect_status(status,HPKCS7_OK,"non-data content parse") && ok;
            hpkcs7_signed_data_verify_options_t options;
            memset(&options,0,sizeof(options));
            ok=hs_expect_status(hpkcs7_signed_data_verify(&parsed,&options,NULL),HPKCS7_OK,"non-data content verify") && ok;
            hpkcs7_signed_data_free(&parsed);
        }
        hpkcs7_signed_data_free(&signed_data);
    }

    /* Chain validation */
    {
        std::vector<uint8_t> der=hs_bytes(hpkcs7_vec_rsa_att);
        hpkcs7_signed_data_t data;
        hpkcs7_status_t status=hpkcs7_signed_data_parse(der.data(),der.size(),NULL,&data);
        ok=hs_expect_status(status,HPKCS7_OK,"chain parse") && ok;
        hpkcs7_signed_data_verify_options_t options;
        memset(&options,0,sizeof(options));
        options.validate_certificate_chain=true;
        ok=hs_expect_status(hpkcs7_signed_data_verify(&data,&options,NULL),
                            HPKCS7_ERROR_INVALID_CERTIFICATE,"chain missing trust") && ok;
        hpkcs7_slice_t trusted[1];
        trusted[0].data=rsa_cert.data();
        trusted[0].length=rsa_cert.size();
        options.trusted_certificates=trusted;
        options.trusted_certificate_count=1;
        ok=hs_expect_status(hpkcs7_signed_data_verify(&data,&options,NULL),
                            HPKCS7_OK,"chain trusted self") && ok;
        trusted[0].data=ec_cert.data();
        trusted[0].length=ec_cert.size();
        ok=hs_expect_status(hpkcs7_signed_data_verify(&data,&options,NULL),
                            HPKCS7_ERROR_INVALID_CERTIFICATE,"chain wrong trust") && ok;
        hpkcs7_signed_data_free(&data);
    }

    hpkcs7_attributes_free(&extra_attributes);
    return ok;
}

static bool hs_test_hsm_signing(void)
{
    bool ok=true;
    hs_rsa_material rsa;
    ok=hs_expect(rsa.init(),"hsm key material") && ok;
    if(!ok)
    {
        return false;
    }
    std::vector<uint8_t> cert=hs_bytes(hpkcs7_vec_rsa_cert);
    static const char message[]="hello cms\n";
    const uint8_t *content=(const uint8_t *)message;
    size_t content_length=sizeof(message)-1;
    hs_hsm_env env;
    ok=hs_expect(hs_hsm_env_init(&env),"hsm env") && ok;
    if(!ok)
    {
        return false;
    }
    hhsm_object_template_t template_params;
    hhsm_object_template_init(&template_params);
    snprintf(template_params.label,sizeof(template_params.label),"Pkcs7Sign");
    hhsm_object_t *key_object=NULL;
    hpkcs7_status_t status=HPKCS7_OK;
    hhsm_error_t hsm_status=hx509_hsm_import_private_key_struct(env.session,&rsa.key,
            HX509_SIGNATURE_ALGORITHM_RSA_SHA256,&template_params,&key_object);
    ok=hs_expect(hsm_status==HHSM_OK,"hsm import key") && ok;
    if(hsm_status==HHSM_OK)
    {
        hx509_hsm_key_binding_t binding;
        hx509_hsm_key_binding_init(&binding,env.session,key_object);
        hx509_private_key_t hsm_key;
        memset(&hsm_key,0,sizeof(hsm_key));
        hsm_key=rsa.key;
        hx509_private_key_bind_hsm(&hsm_key,&binding);
        hpkcs7_signer_params_t signer_params;
        memset(&signer_params,0,sizeof(signer_params));
        signer_params.certificate=cert.data();
        signer_params.certificate_length=cert.size();
        signer_params.private_key=&hsm_key;
        signer_params.signature_algorithm=HX509_SIGNATURE_ALGORITHM_RSA_SHA256;
        signer_params.digest_algorithm=HX509_DIGEST_ALGORITHM_SHA256;
        hpkcs7_signed_data_sign_params_t params;
        memset(&params,0,sizeof(params));
        params.content=content;
        params.content_length=content_length;
        params.signers=&signer_params;
        params.signer_count=1;
        hpkcs7_signed_data_t signed_data;
        status=hpkcs7_signed_data_sign(&params,&signed_data,NULL);
        ok=hs_expect_status(status,HPKCS7_OK,"hsm sign") && ok;
        if(status==HPKCS7_OK)
        {
            size_t encoded_length=0;
            hpkcs7_signed_data_encode(&signed_data,NULL,0,&encoded_length,NULL);
            std::vector<uint8_t> encoded(encoded_length);
            status=hpkcs7_signed_data_encode(&signed_data,encoded.data(),encoded.size(),&encoded_length,NULL);
            ok=hs_expect_status(status,HPKCS7_OK,"hsm encode") && ok;
            hpkcs7_signed_data_t parsed;
            status=hpkcs7_signed_data_parse(encoded.data(),encoded_length,NULL,&parsed);
            ok=hs_expect_status(status,HPKCS7_OK,"hsm parse") && ok;
            hpkcs7_signed_data_verify_options_t options;
            memset(&options,0,sizeof(options));
            ok=hs_expect_status(hpkcs7_signed_data_verify(&parsed,&options,NULL),HPKCS7_OK,"hsm verify") && ok;
            hpkcs7_signed_data_free(&parsed);
        }
        hpkcs7_signed_data_free(&signed_data);

        hhsm_object_template_t deny_template;
        hhsm_object_template_init(&deny_template);
        deny_template.usage=HHSM_OBJECT_USAGE_DECRYPT;
        snprintf(deny_template.label,sizeof(deny_template.label),"Pkcs7NoSign");
        hhsm_object_t *deny_object=NULL;
        hsm_status=hx509_hsm_import_private_key_struct(env.session,&rsa.key,
                HX509_SIGNATURE_ALGORITHM_RSA_SHA256,&deny_template,&deny_object);
        ok=hs_expect(hsm_status==HHSM_OK,"hsm import deny key") && ok;
        if(hsm_status==HHSM_OK)
        {
            hx509_hsm_key_binding_t deny_binding;
            hx509_hsm_key_binding_init(&deny_binding,env.session,deny_object);
            hx509_private_key_t deny_key;
            memset(&deny_key,0,sizeof(deny_key));
            deny_key=rsa.key;
            hx509_private_key_bind_hsm(&deny_key,&deny_binding);
            signer_params.private_key=&deny_key;
            memset(&signed_data,0xAA,sizeof(signed_data));
            status=hpkcs7_signed_data_sign(&params,&signed_data,NULL);
            ok=hs_expect_status(status,HPKCS7_ERROR_SIGNING_FAILED,"hsm deny no fallback") && ok;
            ok=hs_expect(hs_is_zero_signed_data(&signed_data),"hsm deny output zero") && ok;
            hpkcs7_signed_data_free(&signed_data);
            /* 原软件私钥仍可正常签名 */
            signer_params.private_key=&rsa.key;
            status=hpkcs7_signed_data_sign(&params,&signed_data,NULL);
            ok=hs_expect_status(status,HPKCS7_OK,"hsm deny software still works") && ok;
            hpkcs7_signed_data_free(&signed_data);
            hhsm_object_t *unused_object=deny_object;
            hhsm_object_destroy(unused_object);
            hhsm_object_close(unused_object);
        }
        hx509_hsm_key_binding_t invalid_binding;
        hx509_hsm_key_binding_init(&invalid_binding,NULL,key_object);
        hx509_private_key_t invalid_key;
        memset(&invalid_key,0,sizeof(invalid_key));
        invalid_key=rsa.key;
        hx509_private_key_bind_hsm(&invalid_key,&invalid_binding);
        signer_params.private_key=&invalid_key;
        memset(&signed_data,0xAA,sizeof(signed_data));
        status=hpkcs7_signed_data_sign(&params,&signed_data,NULL);
        ok=hs_expect_status(status,HPKCS7_ERROR_SIGNING_FAILED,"hsm invalid binding fail") && ok;
        ok=hs_expect(hs_is_zero_signed_data(&signed_data),"hsm invalid output zero") && ok;
        hpkcs7_signed_data_free(&signed_data);
        hhsm_object_destroy(key_object);
        hhsm_object_close(key_object);
    }
    ok=hs_expect(hs_hsm_env_destroy(&env),"hsm env destroy") && ok;
    return ok;
}



static std::vector<uint8_t> hs_der_tlv(uint8_t tag,const std::vector<uint8_t> &content)
{
    std::vector<uint8_t> output;
    output.push_back(tag);
    size_t length=content.size();
    if(length<128U)
    {
        output.push_back((uint8_t)length);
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
        output.push_back((uint8_t)(0x80U|count));
        output.insert(output.end(),bytes+sizeof(bytes)-count,bytes+sizeof(bytes));
    }
    output.insert(output.end(),content.begin(),content.end());
    return output;
}

static std::vector<uint8_t> hs_der_concat(const std::vector<uint8_t> &a,const std::vector<uint8_t> &b)
{
    std::vector<uint8_t> output=a;
    output.insert(output.end(),b.begin(),b.end());
    return output;
}

static std::vector<uint8_t> hs_build_test_certificate(const std::vector<uint8_t> &alg_oid,const std::vector<uint8_t> &public_key)
{
    static const uint8_t sha256_rsa_alg[]={
        0x30,0x0D,0x06,0x09,0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x01,0x0B,0x05,0x00
    };
    static const uint8_t name_der[]={
        0x30,0x0C,0x31,0x0A,0x30,0x08,0x06,0x03,0x55,0x04,0x03,0x0C,0x01,0x41
    };
    static const uint8_t utc_start[]="260101000000Z";
    static const uint8_t utc_end[]="360101000000Z";
    std::vector<uint8_t> algorithm(std::begin(sha256_rsa_alg),std::end(sha256_rsa_alg));
    std::vector<uint8_t> version={0xA0,0x03,0x02,0x01,0x02};
    std::vector<uint8_t> serial={0x02,0x01,0x01};
    std::vector<uint8_t> issuer(name_der,name_der+sizeof(name_der));
    std::vector<uint8_t> validity;
    {
        std::vector<uint8_t> start(utc_start,utc_start+sizeof(utc_start)-1U);
        std::vector<uint8_t> end(utc_end,utc_end+sizeof(utc_end)-1U);
        validity=hs_der_tlv(0x30,hs_der_concat(hs_der_tlv(0x17,start),hs_der_tlv(0x17,end)));
    }
    std::vector<uint8_t> spki;
    {
        std::vector<uint8_t> oid_tlv=hs_der_tlv(0x06,alg_oid);
        std::vector<uint8_t> alg_id=hs_der_tlv(0x30,oid_tlv);
        std::vector<uint8_t> bits;
        bits.push_back(0x00);
        bits.insert(bits.end(),public_key.begin(),public_key.end());
        spki=hs_der_tlv(0x30,hs_der_concat(alg_id,hs_der_tlv(0x03,bits)));
    }
    std::vector<uint8_t> tbs_content;
    tbs_content=hs_der_concat(tbs_content,version);
    tbs_content=hs_der_concat(tbs_content,serial);
    tbs_content=hs_der_concat(tbs_content,algorithm);
    tbs_content=hs_der_concat(tbs_content,issuer);
    tbs_content=hs_der_concat(tbs_content,validity);
    tbs_content=hs_der_concat(tbs_content,issuer);
    tbs_content=hs_der_concat(tbs_content,spki);
    std::vector<uint8_t> tbs=hs_der_tlv(0x30,tbs_content);
    std::vector<uint8_t> signature_bits={0x00,0x00};
    std::vector<uint8_t> cert_content=tbs;
    cert_content=hs_der_concat(cert_content,algorithm);
    cert_content=hs_der_concat(cert_content,hs_der_tlv(0x03,signature_bits));
    return hs_der_tlv(0x30,cert_content);
}

static bool hs_sign_and_verify_one(const uint8_t *cert,size_t cert_length,const hx509_private_key_t *key,
                                   hx509_signature_algorithm_t signature_algorithm,hx509_digest_algorithm_t digest_algorithm,
                                   bool detached,const char *name)
{
    static const char message[]="hello cms\n";
    const uint8_t *content=(const uint8_t *)message;
    size_t content_length=sizeof(message)-1;
    hpkcs7_signer_params_t signer_params;
    memset(&signer_params,0,sizeof(signer_params));
    signer_params.certificate=cert;
    signer_params.certificate_length=cert_length;
    signer_params.private_key=key;
    signer_params.signature_algorithm=signature_algorithm;
    signer_params.digest_algorithm=digest_algorithm;
    hpkcs7_signed_data_sign_params_t params;
    memset(&params,0,sizeof(params));
    params.content=content;
    params.content_length=content_length;
    params.detached=detached;
    params.signers=&signer_params;
    params.signer_count=1;
    hpkcs7_signed_data_t signed_data;
    hpkcs7_status_t status=hpkcs7_signed_data_sign(&params,&signed_data,NULL);
    bool ok=hs_expect_status(status,HPKCS7_OK,name);
    if(status!=HPKCS7_OK)
    {
        hpkcs7_signed_data_free(&signed_data);
        return false;
    }
    size_t encoded_length=0;
    status=hpkcs7_signed_data_encode(&signed_data,NULL,0,&encoded_length,NULL);
    ok=hs_expect_status(status,HPKCS7_OK,name) && ok;
    std::vector<uint8_t> encoded(encoded_length);
    if(status==HPKCS7_OK)
    {
        status=hpkcs7_signed_data_encode(&signed_data,encoded.data(),encoded.size(),&encoded_length,NULL);
        ok=hs_expect_status(status,HPKCS7_OK,name) && ok;
        hpkcs7_signed_data_t parsed;
        status=hpkcs7_signed_data_parse(encoded.data(),encoded_length,NULL,&parsed);
        ok=hs_expect_status(status,HPKCS7_OK,name) && ok;
        if(status==HPKCS7_OK)
        {
            hpkcs7_signed_data_verify_options_t options;
            memset(&options,0,sizeof(options));
            options.detached_content=content;
            options.detached_content_length=content_length;
            ok=hs_expect_status(hpkcs7_signed_data_verify(&parsed,&options,NULL),HPKCS7_OK,name) && ok;
            if(detached)
            {
                options.detached_content=(const uint8_t *)"broken";
                options.detached_content_length=6;
                ok=hs_expect_status(hpkcs7_signed_data_verify(&parsed,&options,NULL),
                                    HPKCS7_ERROR_INVALID_SIGNATURE,name) && ok;
            }
            hpkcs7_signed_data_free(&parsed);
        }
    }
    hpkcs7_signed_data_free(&signed_data);
    return ok;
}

static bool hs_test_sign_more_algorithms(void)
{
    bool ok=true;
    {
        std::vector<uint8_t> cert=hs_bytes(hpkcs7_vec_gost256_cert);
        std::vector<uint8_t> priv=hs_bytes(hpkcs7_vec_gost256_priv);
        hx509_private_key_t key;
        memset(&key,0,sizeof(key));
        key.gost_curve=HGOST_CURVE_GC256A;
        key.gost_private_key=priv.data();
        key.gost_private_key_length=priv.size();
        ok=hs_sign_and_verify_one(cert.data(),cert.size(),&key,
                                  HX509_SIGNATURE_ALGORITHM_GOST_R3410_2012_256,
                                  HX509_DIGEST_ALGORITHM_STREEBOG_256,false,"gost sign verify") && ok;
    }
    {
        std::vector<uint8_t> cert=hs_bytes(hpkcs7_vec_dsa_cert);
        std::vector<uint8_t> p=hs_bytes(hpkcs7_vec_dsa_p);
        std::vector<uint8_t> q=hs_bytes(hpkcs7_vec_dsa_q);
        std::vector<uint8_t> g=hs_bytes(hpkcs7_vec_dsa_g);
        std::vector<uint8_t> x=hs_bytes(hpkcs7_vec_dsa_x);
        std::vector<uint8_t> y=hs_bytes(hpkcs7_vec_dsa_y);
        hdsa_key_t dsa;
        memset(&dsa,0,sizeof(dsa));
        if((p.size()<=sizeof(dsa.p)) && (q.size()<=sizeof(dsa.q)) && (g.size()<=sizeof(dsa.g))
                && (x.size()<=sizeof(dsa.x)) && (y.size()<=sizeof(dsa.y)))
        {
            memcpy(dsa.p,p.data(),p.size()); dsa.p_length=p.size();
            memcpy(dsa.q,q.data(),q.size()); dsa.q_length=q.size();
            memcpy(dsa.g,g.data(),g.size()); dsa.g_length=g.size();
            memcpy(dsa.x,x.data(),x.size()); dsa.x_length=x.size();
            memcpy(dsa.y,y.data(),y.size()); dsa.y_length=y.size();
            hx509_private_key_t key;
            memset(&key,0,sizeof(key));
            key.dsa_key=&dsa;
            ok=hs_sign_and_verify_one(cert.data(),cert.size(),&key,
                                      HX509_SIGNATURE_ALGORITHM_DSA_SHA256,
                                      HX509_DIGEST_ALGORITHM_SHA256,true,"dsa sign verify") && ok;
        }
        else
        {
            ok=hs_expect(false,"dsa key material size") && ok;
        }
    }
    {
        std::vector<uint8_t> seed=hs_bytes(hpkcs7_vec_mldsa44_seed);
        std::vector<uint8_t> public_key(HMLDSA44_PUBLIC_KEY_BYTES);
        std::vector<uint8_t> secret_key(HMLDSA44_SECRET_KEY_BYTES);
        bool pair_ok=(seed.size()==32U) && hmldsa44_keypair_derand(public_key.data(),secret_key.data(),seed.data());
        ok=hs_expect(pair_ok,"ml-dsa keypair") && ok;
        if(pair_ok)
        {
            static const uint8_t ml_dsa_44_oid[]={0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x03,0x11};
            std::vector<uint8_t> oid(ml_dsa_44_oid,ml_dsa_44_oid+sizeof(ml_dsa_44_oid));
            std::vector<uint8_t> cert=hs_build_test_certificate(oid,public_key);
            hx509_private_key_t key;
            memset(&key,0,sizeof(key));
            key.ml_dsa_secret=secret_key.data();
            key.ml_dsa_secret_length=secret_key.size();
            ok=hs_sign_and_verify_one(cert.data(),cert.size(),&key,
                                      HX509_SIGNATURE_ALGORITHM_ML_DSA_44,
                                      HX509_DIGEST_ALGORITHM_SHA512,false,"ml-dsa sign verify") && ok;
        }
    }
    {
        std::vector<uint8_t> seed=hs_bytes(hpkcs7_vec_slhdsa128s_seed);
        std::vector<uint8_t> public_key(HSLHDSA_SHA2_128S_PUBLIC_KEY_BYTES);
        std::vector<uint8_t> secret_key(HSLHDSA_SHA2_128S_SECRET_KEY_BYTES);
        bool pair_ok=(seed.size()==48U) && hslhdsa_sha2_128s_keypair_derand(public_key.data(),secret_key.data(),seed.data());
        ok=hs_expect(pair_ok,"slh-dsa keypair") && ok;
        if(pair_ok)
        {
            static const uint8_t slh_dsa_128s_oid[]={0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x03,0x14};
            std::vector<uint8_t> oid(slh_dsa_128s_oid,slh_dsa_128s_oid+sizeof(slh_dsa_128s_oid));
            std::vector<uint8_t> cert=hs_build_test_certificate(oid,public_key);
            hx509_private_key_t key;
            memset(&key,0,sizeof(key));
            key.slh_dsa_secret=secret_key.data();
            key.slh_dsa_secret_length=secret_key.size();
            ok=hs_sign_and_verify_one(cert.data(),cert.size(),&key,
                                      HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_128S,
                                      HX509_DIGEST_ALGORITHM_SHA512,false,"slh-dsa sign verify") && ok;
        }
    }
    return ok;
}

int hpkcs7_signed_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;
    {
        hpkcs7_limits_t limits;
        hpkcs7_limits_init(&limits);
        ok=hs_expect(limits.max_signers==HPKCS7_MAX_SIGNERS,"limits signers default") && ok;
        ok=hs_expect(limits.max_signature_length==HPKCS7_MAX_SIGNATURE_LENGTH,"limits signature default") && ok;
        ok=hs_expect(hpkcs7_status_string(HPKCS7_ERROR_INVALID_SIGNATURE)!=NULL,"status invalid signature") && ok;
        ok=hs_expect(hpkcs7_status_string(HPKCS7_ERROR_WEAK_ALGORITHM)!=NULL,"status weak") && ok;
        hpkcs7_signed_data_t data;
        hpkcs7_signed_data_init(&data);
        hpkcs7_signed_data_free(&data);
        hpkcs7_signed_data_free(&data);
        ok=hs_expect(hs_is_zero_signed_data(&data),"init free zero") && ok;
    }
    ok=hs_test_identifier_and_pem() && ok;
    ok=hs_test_openssl_vectors() && ok;
    ok=hs_test_tamper_and_negative() && ok;
    ok=hs_test_sign_algorithms() && ok;
    ok=hs_test_sign_more_algorithms() && ok;
    ok=hs_test_hsm_signing() && ok;
    printf("hpkcs7_signed_test: %s\r\n",ok?"ok":"failed");
    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hpkcs7_signed_test(argc,argv);
}
