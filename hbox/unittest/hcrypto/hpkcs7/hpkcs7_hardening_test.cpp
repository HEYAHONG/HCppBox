/*
 * hbox 单元测试
 * PKCS#7/CMS负样本、限制、篡改、输出清零与秘密临时缓冲清零测试。
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <map>
#include <string>
#include <vector>
#include "hbox.h"
#include "hpkcs7_signed_test_vectors.h"
#include "hpkcs7_enveloped_test_vectors.h"

static bool hp_hard_decode_hex(const char *hex,std::vector<uint8_t> &output)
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

static std::vector<uint8_t> hp_hard_bytes(const char *hex)
{
    std::vector<uint8_t> output;
    if(!hp_hard_decode_hex(hex,output))
    {
        output.clear();
    }
    return output;
}

static bool hp_hard_expect(bool condition,const char *name)
{
    if(!condition)
    {
        printf("hpkcs7_hardening_test: FAIL %s\r\n",name);
    }
    return condition;
}

static bool hp_hard_expect_status(hpkcs7_status_t actual,hpkcs7_status_t expected,const char *name)
{
    if(actual!=expected)
    {
        printf("hpkcs7_hardening_test: FAIL %s (got %d:%s expected %d:%s)\r\n",
               name,(int)actual,hpkcs7_status_string(actual),(int)expected,hpkcs7_status_string(expected));
        return false;
    }
    return true;
}

template<typename T>
static bool hp_hard_all_zero(const T &value)
{
    const uint8_t *bytes=reinterpret_cast<const uint8_t *>(&value);
    for(size_t i=0; i<sizeof(T); i++)
    {
        if(bytes[i]!=0U)
        {
            return false;
        }
    }
    return true;
}

static bool hp_hard_buffer_untouched(const std::vector<uint8_t> &buffer,uint8_t value)
{
    for(size_t i=0; i<buffer.size(); i++)
    {
        if(buffer[i]!=value)
        {
            return false;
        }
    }
    return true;
}

struct hp_hard_rsa_material
{
    std::vector<uint8_t> n,e,d,p,q,dp,dq,qinv;
    hx509_private_key_t key;
    bool init()
    {
        if(!hp_hard_decode_hex(hpkcs7_env_vec_rsa_n,n)
                || !hp_hard_decode_hex(hpkcs7_env_vec_rsa_e,e)
                || !hp_hard_decode_hex(hpkcs7_env_vec_rsa_d,d)
                || !hp_hard_decode_hex(hpkcs7_env_vec_rsa_p,p)
                || !hp_hard_decode_hex(hpkcs7_env_vec_rsa_q,q)
                || !hp_hard_decode_hex(hpkcs7_env_vec_rsa_dp,dp)
                || !hp_hard_decode_hex(hpkcs7_env_vec_rsa_dq,dq)
                || !hp_hard_decode_hex(hpkcs7_env_vec_rsa_qinv,qinv))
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

static bool hp_hard_encrypt_enveloped(const hpkcs7_recipient_encrypt_params_t *recipient,
        hpkcs7_content_cipher_t cipher,const uint8_t *iv,size_t iv_length,
        const uint8_t *content,size_t content_length,std::vector<uint8_t> &der)
{
    hpkcs7_enveloped_encrypt_params_t params;
    memset(&params,0,sizeof(params));
    params.cipher=cipher;
    params.iv=iv;
    params.iv_length=iv_length;
    params.content=content;
    params.content_length=content_length;
    params.recipients=recipient;
    params.recipient_count=1U;
    size_t length=0U;
    hpkcs7_status_t status=hpkcs7_enveloped_data_encrypt(&params,NULL,0U,&length,NULL);
    if(status!=HPKCS7_OK)
    {
        return false;
    }
    der.assign(length,0U);
    size_t actual=length;
    status=hpkcs7_enveloped_data_encrypt(&params,der.data(),der.size(),&actual,NULL);
    if(status!=HPKCS7_OK)
    {
        der.clear();
        return false;
    }
    der.resize(actual);
    return true;
}

static bool hp_hard_test_parse_failure_zeroing(void)
{
    bool ok=true;
    const std::vector<uint8_t> data_der=hp_hard_bytes("301406092a864886f70d010701a007040568656c6c6f");
    const std::vector<uint8_t> signed_der=hp_hard_bytes(hpkcs7_vec_rsa_att);
    const std::vector<uint8_t> env_der=hp_hard_bytes(hpkcs7_env_vec_rsa_cbc);
    const std::vector<uint8_t> auth_der=hp_hard_bytes(hpkcs7_env_vec_rsa_gcm);
    const std::vector<uint8_t> encd_der=hp_hard_bytes(hpkcs7_env_vec_encrypted_data);
    ok=hp_hard_expect(!data_der.empty() && !signed_der.empty() && !env_der.empty()
                      && !auth_der.empty() && !encd_der.empty(),"parse zero vectors") && ok;

    {
        hpkcs7_oid_t oid;
        memset(&oid,0xAA,sizeof(oid));
        std::vector<uint8_t> bad=hp_hard_bytes("06022a80");
        ok=hp_hard_expect(hpkcs7_oid_decode(bad.data(),bad.size(),&oid,NULL)!=HPKCS7_OK
                          && hp_hard_all_zero(oid),"oid failure zero") && ok;
        hpkcs7_oid_free(&oid);
    }
    {
        hpkcs7_algorithm_identifier_t alg;
        memset(&alg,0xAA,sizeof(alg));
        std::vector<uint8_t> bad=hp_hard_bytes("300306010203");
        ok=hp_hard_expect(hpkcs7_algorithm_identifier_parse(bad.data(),bad.size(),&alg,NULL)!=HPKCS7_OK
                          && hp_hard_all_zero(alg),"algorithm failure zero") && ok;
        hpkcs7_algorithm_identifier_free(&alg);
    }
    {
        hpkcs7_attribute_t attr;
        memset(&attr,0xAA,sizeof(attr));
        std::vector<uint8_t> bad=hp_hard_bytes("301106092a864886f70d01090431040402");
        ok=hp_hard_expect(hpkcs7_attribute_parse(bad.data(),bad.size(),NULL,&attr)!=HPKCS7_OK
                          && hp_hard_all_zero(attr),"attribute failure zero") && ok;
        hpkcs7_attribute_free(&attr);
    }
    {
        hpkcs7_attributes_t attrs;
        memset(&attrs,0xAA,sizeof(attrs));
        std::vector<uint8_t> bad=hp_hard_bytes("310c300a06092a864886f70d0109");
        ok=hp_hard_expect(hpkcs7_attributes_parse(bad.data(),bad.size(),NULL,&attrs)!=HPKCS7_OK
                          && hp_hard_all_zero(attrs),"attributes failure zero") && ok;
        hpkcs7_attributes_free(&attrs);
    }
    {
        hpkcs7_content_info_t info;
        memset(&info,0xAA,sizeof(info));
        std::vector<uint8_t> bad(data_der.begin(),data_der.begin()+8);
        ok=hp_hard_expect(hpkcs7_content_info_parse(bad.data(),bad.size(),NULL,&info)!=HPKCS7_OK
                          && hp_hard_all_zero(info),"content info failure zero") && ok;
        hpkcs7_content_info_free(&info);
    }
    {
        hpkcs7_certificate_choice_t choice;
        memset(&choice,0xAA,sizeof(choice));
        std::vector<uint8_t> bad=hp_hard_bytes("a403020101");
        ok=hp_hard_expect(hpkcs7_certificate_choice_parse(bad.data(),bad.size(),NULL,&choice)!=HPKCS7_OK
                          && hp_hard_all_zero(choice),"certificate choice failure zero") && ok;
        hpkcs7_certificate_choice_free(&choice);
    }
    {
        hpkcs7_certificate_set_t set;
        memset(&set,0xAA,sizeof(set));
        std::vector<uint8_t> bad=hp_hard_bytes("a003300301");
        ok=hp_hard_expect(hpkcs7_certificate_set_parse(bad.data(),bad.size(),NULL,&set)!=HPKCS7_OK
                          && hp_hard_all_zero(set),"certificate set failure zero") && ok;
        hpkcs7_certificate_set_free(&set);
    }
    {
        hpkcs7_revocation_choice_t choice;
        memset(&choice,0xAA,sizeof(choice));
        std::vector<uint8_t> bad=hp_hard_bytes("a003020101");
        ok=hp_hard_expect(hpkcs7_revocation_choice_parse(bad.data(),bad.size(),NULL,&choice)!=HPKCS7_OK
                          && hp_hard_all_zero(choice),"revocation choice failure zero") && ok;
        hpkcs7_revocation_choice_free(&choice);
    }
    {
        hpkcs7_revocation_set_t set;
        memset(&set,0xAA,sizeof(set));
        std::vector<uint8_t> bad=hp_hard_bytes("a103300301");
        ok=hp_hard_expect(hpkcs7_revocation_set_parse(bad.data(),bad.size(),NULL,&set)!=HPKCS7_OK
                          && hp_hard_all_zero(set),"revocation set failure zero") && ok;
        hpkcs7_revocation_set_free(&set);
    }
    {
        hpkcs7_signer_identifier_t identifier;
        memset(&identifier,0xAA,sizeof(identifier));
        std::vector<uint8_t> bad=hp_hard_bytes("0402aabb");
        ok=hp_hard_expect(hpkcs7_signer_identifier_parse(bad.data(),bad.size(),NULL,&identifier)!=HPKCS7_OK
                          && hp_hard_all_zero(identifier),"signer identifier failure zero") && ok;
        hpkcs7_signer_identifier_free(&identifier);
    }
    {
        hpkcs7_signed_data_t data;
        memset(&data,0xAA,sizeof(data));
        std::vector<uint8_t> bad(signed_der.begin(),signed_der.begin()+(std::ptrdiff_t)(signed_der.size()/2U));
        ok=hp_hard_expect(hpkcs7_signed_data_parse(bad.data(),bad.size(),NULL,&data)!=HPKCS7_OK
                          && hp_hard_all_zero(data),"signed data failure zero") && ok;
        hpkcs7_signed_data_free(&data);
    }
    {
        hpkcs7_recipient_identifier_t identifier;
        memset(&identifier,0xAA,sizeof(identifier));
        std::vector<uint8_t> bad=hp_hard_bytes("0402aabb");
        ok=hp_hard_expect(hpkcs7_recipient_identifier_parse(bad.data(),bad.size(),NULL,&identifier)!=HPKCS7_OK
                          && hp_hard_all_zero(identifier),"recipient identifier failure zero") && ok;
        hpkcs7_recipient_identifier_free(&identifier);
    }
    {
        hpkcs7_originator_identifier_t identifier;
        memset(&identifier,0xAA,sizeof(identifier));
        std::vector<uint8_t> bad=hp_hard_bytes("0402aabb");
        ok=hp_hard_expect(hpkcs7_originator_identifier_parse(bad.data(),bad.size(),NULL,&identifier)!=HPKCS7_OK
                          && hp_hard_all_zero(identifier),"originator identifier failure zero") && ok;
        hpkcs7_originator_identifier_free(&identifier);
    }
    {
        hpkcs7_recipient_info_t info;
        memset(&info,0xAA,sizeof(info));
        std::vector<uint8_t> bad=hp_hard_bytes("30820100");
        ok=hp_hard_expect(hpkcs7_recipient_info_parse(bad.data(),bad.size(),NULL,&info)!=HPKCS7_OK
                          && hp_hard_all_zero(info),"recipient info failure zero") && ok;
        hpkcs7_recipient_info_free(&info);
    }
    {
        hpkcs7_recipient_info_set_t set;
        memset(&set,0xAA,sizeof(set));
        std::vector<uint8_t> bad=hp_hard_bytes("31033001");
        ok=hp_hard_expect(hpkcs7_recipient_info_set_parse(bad.data(),bad.size(),NULL,&set)!=HPKCS7_OK
                          && hp_hard_all_zero(set),"recipient set failure zero") && ok;
        hpkcs7_recipient_info_set_free(&set);
    }
    {
        hpkcs7_encrypted_content_info_t info;
        memset(&info,0xAA,sizeof(info));
        std::vector<uint8_t> bad=hp_hard_bytes("30030601");
        ok=hp_hard_expect(hpkcs7_encrypted_content_info_parse(bad.data(),bad.size(),NULL,&info)!=HPKCS7_OK
                          && hp_hard_all_zero(info),"encrypted content info failure zero") && ok;
        hpkcs7_encrypted_content_info_free(&info);
    }
    {
        hpkcs7_enveloped_data_t data;
        memset(&data,0xAA,sizeof(data));
        std::vector<uint8_t> bad(env_der.begin(),env_der.begin()+(std::ptrdiff_t)(env_der.size()/2U));
        ok=hp_hard_expect(hpkcs7_enveloped_data_parse(bad.data(),bad.size(),NULL,&data)!=HPKCS7_OK
                          && hp_hard_all_zero(data),"enveloped failure zero") && ok;
        hpkcs7_enveloped_data_free(&data);
    }
    {
        hpkcs7_auth_enveloped_data_t data;
        memset(&data,0xAA,sizeof(data));
        std::vector<uint8_t> bad(auth_der.begin(),auth_der.begin()+(std::ptrdiff_t)(auth_der.size()/2U));
        ok=hp_hard_expect(hpkcs7_auth_enveloped_data_parse(bad.data(),bad.size(),NULL,&data)!=HPKCS7_OK
                          && hp_hard_all_zero(data),"auth enveloped failure zero") && ok;
        hpkcs7_auth_enveloped_data_free(&data);
    }
    {
        hpkcs7_encrypted_data_t data;
        memset(&data,0xAA,sizeof(data));
        std::vector<uint8_t> bad=encd_der;
        bad.push_back(0x00U);
        ok=hp_hard_expect_status(hpkcs7_encrypted_data_parse(bad.data(),bad.size(),NULL,&data),
                                 HPKCS7_ERROR_TRAILING_DATA,"encrypted data trailing") && ok;
        ok=hp_hard_expect(hp_hard_all_zero(data),"encrypted data failure zero") && ok;
        hpkcs7_encrypted_data_free(&data);
    }
    return ok;
}

static bool hp_hard_test_limits_and_pem(void)
{
    bool ok=true;
    const std::vector<uint8_t> data_der=hp_hard_bytes("301406092a864886f70d010701a007040568656c6c6f");
    const std::string data_pem="-----BEGIN CMS-----\nMBQGCSqGSIb3DQEHAaAHBAVoZWxsbw==\n-----END CMS-----\n";
    const std::vector<uint8_t> env_der=hp_hard_bytes(hpkcs7_env_vec_rsa_cbc);
    const std::vector<uint8_t> auth_der=hp_hard_bytes(hpkcs7_env_vec_rsa_gcm);
    const std::vector<uint8_t> encd_der=hp_hard_bytes(hpkcs7_env_vec_encrypted_data);
    ok=hp_hard_expect(!data_der.empty() && !env_der.empty() && !auth_der.empty() && !encd_der.empty(),
                      "limits vectors") && ok;

    {
        hpkcs7_limits_t limits;
        hpkcs7_limits_init(&limits);
        limits.max_input_length=4U;
        size_t decoded_length=0U;
        ok=hp_hard_expect_status(hpkcs7_pem_decode((const uint8_t *)data_pem.data(),data_pem.size(),
                                "CMS",NULL,0U,&decoded_length,&limits),
                                HPKCS7_ERROR_TOO_LARGE,"pem input limit") && ok;
        hpkcs7_content_info_t info;
        hpkcs7_content_info_init(&info);
        ok=hp_hard_expect_status(hpkcs7_content_info_parse(data_der.data(),data_der.size(),&limits,&info),
                                HPKCS7_ERROR_TOO_LARGE,"content input limit") && ok;
        hpkcs7_content_info_free(&info);
    }
    {
        hpkcs7_limits_t limits;
        hpkcs7_limits_init(&limits);
        limits.max_content_length=4U;
        hpkcs7_content_info_t info;
        hpkcs7_content_info_init(&info);
        ok=hp_hard_expect_status(hpkcs7_content_info_parse(data_der.data(),data_der.size(),&limits,&info),
                                HPKCS7_ERROR_TOO_LARGE,"content value limit") && ok;
        hpkcs7_content_info_free(&info);
    }
    {
        hpkcs7_limits_t limits;
        hpkcs7_limits_init(&limits);
        limits.max_iv_length=8U;
        hpkcs7_encrypted_data_t data;
        hpkcs7_encrypted_data_init(&data);
        ok=hp_hard_expect_status(hpkcs7_encrypted_data_parse(encd_der.data(),encd_der.size(),&limits,&data),
                                HPKCS7_ERROR_TOO_LARGE,"encrypted data iv limit") && ok;
        hpkcs7_encrypted_data_free(&data);
        hpkcs7_limits_init(&limits);
        limits.max_content_length=8U;
        hpkcs7_enveloped_data_t env;
        hpkcs7_enveloped_data_init(&env);
        ok=hp_hard_expect_status(hpkcs7_enveloped_data_parse(env_der.data(),env_der.size(),&limits,&env),
                                HPKCS7_ERROR_TOO_LARGE,"enveloped content limit") && ok;
        hpkcs7_enveloped_data_free(&env);
        hpkcs7_limits_init(&limits);
        limits.max_depth=1U;
        hpkcs7_auth_enveloped_data_t auth;
        hpkcs7_auth_enveloped_data_init(&auth);
        ok=hp_hard_expect_status(hpkcs7_auth_enveloped_data_parse(auth_der.data(),auth_der.size(),&limits,&auth),
                                HPKCS7_ERROR_DEPTH_EXCEEDED,"auth depth limit") && ok;
        hpkcs7_auth_enveloped_data_free(&auth);
        hpkcs7_limits_init(&limits);
        limits.max_elements=4U;
        ok=hp_hard_expect_status(hpkcs7_auth_enveloped_data_parse(auth_der.data(),auth_der.size(),&limits,&auth),
                                HPKCS7_ERROR_TOO_MANY_ELEMENTS,"auth elements limit") && ok;
        hpkcs7_auth_enveloped_data_free(&auth);
        hpkcs7_limits_init(&limits);
        limits.max_elements=4U;
        hpkcs7_encrypted_data_t enc;
        hpkcs7_encrypted_data_init(&enc);
        ok=hp_hard_expect_status(hpkcs7_encrypted_data_parse(encd_der.data(),encd_der.size(),&limits,&enc),
                                HPKCS7_ERROR_TOO_MANY_ELEMENTS,"encrypted elements limit") && ok;
        hpkcs7_encrypted_data_free(&enc);
    }
    {
        hpkcs7_limits_t limits;
        hpkcs7_limits_init(&limits);
        limits.max_attributes=1U;
        std::vector<uint8_t> signed_der=hp_hard_bytes(hpkcs7_vec_rsa_att);
        hpkcs7_signed_data_t data;
        hpkcs7_signed_data_init(&data);
        ok=hp_hard_expect_status(hpkcs7_signed_data_parse(signed_der.data(),signed_der.size(),&limits,&data),
                                HPKCS7_ERROR_TOO_MANY_ELEMENTS,"signed attribute limit") && ok;
        hpkcs7_signed_data_free(&data);
        hpkcs7_limits_init(&limits);
        limits.max_attribute_values=0U;
        hpkcs7_signed_data_init(&data);
        ok=hp_hard_expect_status(hpkcs7_signed_data_parse(signed_der.data(),signed_der.size(),&limits,&data),
                                HPKCS7_ERROR_TOO_MANY_ELEMENTS,"signed attribute value limit") && ok;
        hpkcs7_signed_data_free(&data);
    }
    {
        std::string long_label(HPKCS7_PEM_MAX_LABEL_LENGTH+1U,'A');
        size_t decoded_length=0U;
        ok=hp_hard_expect_status(hpkcs7_pem_decode((const uint8_t *)data_pem.data(),data_pem.size(),
                                long_label.c_str(),NULL,0U,&decoded_length,NULL),
                                HPKCS7_ERROR_INVALID_ARGUMENT,"pem expected label limit") && ok;
        std::string pem_long_label="-----BEGIN "+long_label+"-----\nAAAA\n-----END "+long_label+"-----\n";
        ok=hp_hard_expect(hpkcs7_pem_decode((const uint8_t *)pem_long_label.data(),pem_long_label.size(),
                                NULL,NULL,0U,&decoded_length,NULL)!=HPKCS7_OK,"pem actual label limit") && ok;
        std::string long_line(HPKCS7_PEM_MAX_LINE_LENGTH+1U,'A');
        std::string pem_long_line="-----BEGIN CMS-----\n"+long_line+"\n-----END CMS-----\n";
        ok=hp_hard_expect_status(hpkcs7_pem_decode((const uint8_t *)pem_long_line.data(),pem_long_line.size(),
                                "CMS",NULL,0U,&decoded_length,NULL),
                                HPKCS7_ERROR_TOO_LARGE,"pem line limit") && ok;
        std::vector<uint8_t> output(data_der.size(),0xA5U);
        ok=hp_hard_expect_status(hpkcs7_pem_decode((const uint8_t *)data_pem.data(),data_pem.size(),
                                "CMS",output.data(),output.size()-1U,&decoded_length,NULL),
                                HPKCS7_ERROR_BUFFER_TOO_SMALL,"pem decode short") && ok;
        ok=hp_hard_expect(hp_hard_buffer_untouched(output,0xA5U),"pem decode short untouched") && ok;
        std::vector<uint8_t> pem_buffer(data_pem.size()+4U,0xA5U);
        size_t pem_length=0U;
        ok=hp_hard_expect_status(hpkcs7_pem_encode(data_der.data(),data_der.size(),"CMS",
                                pem_buffer.data(),data_pem.size()-1U,&pem_length),
                                HPKCS7_ERROR_BUFFER_TOO_SMALL,"pem encode short") && ok;
        ok=hp_hard_expect(hp_hard_buffer_untouched(pem_buffer,0xA5U),"pem encode short untouched") && ok;
        std::string bad_label(HPKCS7_PEM_MAX_LABEL_LENGTH+1U,'B');
        ok=hp_hard_expect_status(hpkcs7_pem_encode(data_der.data(),data_der.size(),bad_label.c_str(),
                                pem_buffer.data(),pem_buffer.size(),&pem_length),
                                HPKCS7_ERROR_INVALID_ARGUMENT,"pem encode long label") && ok;
        ok=hp_hard_expect(hp_hard_buffer_untouched(pem_buffer,0xA5U),"pem encode bad label untouched") && ok;
    }
    return ok;
}

static bool hp_hard_test_aead_tamper_matrix(void)
{
    bool ok=true;
    hp_hard_rsa_material rsa;
    ok=hp_hard_expect(rsa.init(),"aead key material") && ok;
    if(!ok)
    {
        return false;
    }
    std::vector<uint8_t> cert=hp_hard_bytes(hpkcs7_env_vec_rsa_cert);
    std::vector<uint8_t> auth_der=hp_hard_bytes(hpkcs7_env_vec_rsa_gcm);
    std::vector<uint8_t> env_der=hp_hard_bytes(hpkcs7_env_vec_rsa_cbc);
    ok=hp_hard_expect(!cert.empty() && !auth_der.empty() && !env_der.empty(),"aead vectors") && ok;
    static const uint8_t message[]="hello cms world";
    size_t message_length=sizeof(message)-1U;
    static const uint8_t nonce[12]={0x51,0x52,0x53,0x54,0x55,0x56,0x57,0x58,0x59,0x5A,0x5B,0x5C};
    const hpkcs7_content_cipher_t ciphers[]={
        HPKCS7_CONTENT_CIPHER_AES128_GCM,HPKCS7_CONTENT_CIPHER_AES192_GCM,
        HPKCS7_CONTENT_CIPHER_AES256_GCM,HPKCS7_CONTENT_CIPHER_AES128_CCM,
        HPKCS7_CONTENT_CIPHER_AES192_CCM,HPKCS7_CONTENT_CIPHER_AES256_CCM,
        HPKCS7_CONTENT_CIPHER_CHACHA20_POLY1305
    };
    for(size_t c=0; c<sizeof(ciphers)/sizeof(ciphers[0]); c++)
    {
        hpkcs7_recipient_encrypt_params_t recipient;
        memset(&recipient,0,sizeof(recipient));
        recipient.type=HPKCS7_RECIPIENT_INFO_KEY_TRANS;
        recipient.certificate=cert.data();
        recipient.certificate_length=cert.size();
        std::vector<uint8_t> der;
        bool encrypted=hp_hard_encrypt_enveloped(&recipient,ciphers[c],nonce,sizeof(nonce),
                (const uint8_t *)message,message_length,der);
        ok=hp_hard_expect(encrypted,"aead encrypt") && ok;
        if(!encrypted)
        {
            continue;
        }
        hpkcs7_recipient_decrypt_options_t options;
        memset(&options,0,sizeof(options));
        options.private_key=&rsa.key;
        std::vector<uint8_t> plaintext(message_length,0U);
        size_t plaintext_length=0U;
        hpkcs7_status_t status=hpkcs7_enveloped_data_decrypt(der.data(),der.size(),&options,
                                plaintext.data(),plaintext.size(),&plaintext_length,NULL);
        ok=hp_hard_expect(status==HPKCS7_OK && plaintext_length==message_length
                          && memcmp(plaintext.data(),message,message_length)==0,
                          "aead roundtrip") && ok;
        hpkcs7_auth_enveloped_data_t data;
        status=hpkcs7_auth_enveloped_data_parse(der.data(),der.size(),NULL,&data);
        ok=hp_hard_expect_status(status,HPKCS7_OK,"aead parse") && ok;
        if(status!=HPKCS7_OK)
        {
            continue;
        }
        ok=hp_hard_expect(data.mac!=NULL && data.mac_length>0U
                          && data.encrypted_content_info.encrypted_content!=NULL
                          && data.encrypted_content_info.encrypted_content_length>0U,
                          "aead fields") && ok;
        if(data.mac_length>0U)
        {
            data.mac[0]^=0x01U;
            std::vector<uint8_t> tampered(der.size(),0U);
            size_t tampered_length=der.size();
            status=hpkcs7_auth_enveloped_data_encode(&data,tampered.data(),tampered.size(),
                    &tampered_length,NULL);
            if(status==HPKCS7_OK)
            {
                tampered.resize(tampered_length);
                std::vector<uint8_t> untouched(64U,0xA5U);
                size_t out_length=0U;
                status=hpkcs7_enveloped_data_decrypt(tampered.data(),tampered.size(),&options,
                        untouched.data(),untouched.size(),&out_length,NULL);
                ok=hp_hard_expect(status==HPKCS7_ERROR_DECRYPTION_FAILED,"aead tag tamper reject") && ok;
                ok=hp_hard_expect(hp_hard_buffer_untouched(untouched,0xA5U) && out_length==0U,
                                  "aead tag tamper untouched") && ok;
            }
            else
            {
                ok=hp_hard_expect(false,"aead tag tamper encode") && ok;
            }
            data.mac[0]^=0x01U;
        }
        if(data.encrypted_content_info.encrypted_content_length>0U)
        {
            data.encrypted_content_info.encrypted_content[0]^=0x01U;
            std::vector<uint8_t> tampered(der.size(),0U);
            size_t tampered_length=der.size();
            status=hpkcs7_auth_enveloped_data_encode(&data,tampered.data(),tampered.size(),
                    &tampered_length,NULL);
            if(status==HPKCS7_OK)
            {
                tampered.resize(tampered_length);
                std::vector<uint8_t> untouched(64U,0xA5U);
                size_t out_length=0U;
                status=hpkcs7_enveloped_data_decrypt(tampered.data(),tampered.size(),&options,
                        untouched.data(),untouched.size(),&out_length,NULL);
                ok=hp_hard_expect(status==HPKCS7_ERROR_DECRYPTION_FAILED,"aead ciphertext tamper reject") && ok;
                ok=hp_hard_expect(hp_hard_buffer_untouched(untouched,0xA5U) && out_length==0U,
                                  "aead ciphertext tamper untouched") && ok;
            }
            else
            {
                ok=hp_hard_expect(false,"aead ciphertext tamper encode") && ok;
            }
        }
        hpkcs7_auth_enveloped_data_free(&data);
    }
    {
        hpkcs7_recipient_encrypt_params_t recipient;
        memset(&recipient,0,sizeof(recipient));
        recipient.type=HPKCS7_RECIPIENT_INFO_KEY_TRANS;
        recipient.certificate=cert.data();
        recipient.certificate_length=cert.size();
        static const uint8_t fixed_iv[16]={0x40,0x41,0x42,0x43,0x44,0x45,0x46,0x47,
                                           0x48,0x49,0x4A,0x4B,0x4C,0x4D,0x4E,0x4F};
        std::vector<uint8_t> der;
        bool encrypted=hp_hard_encrypt_enveloped(&recipient,HPKCS7_CONTENT_CIPHER_AES256_CBC,
                fixed_iv,sizeof(fixed_iv),(const uint8_t *)message,message_length,der);
        ok=hp_hard_expect(encrypted,"cbc encrypt") && ok;
        if(encrypted)
        {
            hpkcs7_enveloped_data_t data;
            hpkcs7_status_t status=hpkcs7_enveloped_data_parse(der.data(),der.size(),NULL,&data);
            ok=hp_hard_expect_status(status,HPKCS7_OK,"cbc parse") && ok;
            if(status==HPKCS7_OK && data.encrypted_content_info.encrypted_content_length>0U)
            {
                data.encrypted_content_info.encrypted_content[
                    data.encrypted_content_info.encrypted_content_length-1U]^=0x01U;
                std::vector<uint8_t> tampered(der.size(),0U);
                size_t tampered_length=der.size();
                status=hpkcs7_enveloped_data_encode(&data,tampered.data(),tampered.size(),
                        &tampered_length,NULL);
                ok=hp_hard_expect_status(status,HPKCS7_OK,"cbc tamper encode") && ok;
                if(status==HPKCS7_OK)
                {
                    tampered.resize(tampered_length);
                    hpkcs7_recipient_decrypt_options_t options;
                    memset(&options,0,sizeof(options));
                    options.private_key=&rsa.key;
                    std::vector<uint8_t> plaintext(message_length,0xA5U);
                    size_t plaintext_length=0U;
                    status=hpkcs7_enveloped_data_decrypt(tampered.data(),tampered.size(),&options,
                            plaintext.data(),plaintext.size(),&plaintext_length,NULL);
                    if(status==HPKCS7_OK)
                    {
                        ok=hp_hard_expect((plaintext_length!=message_length)
                                          || (memcmp(plaintext.data(),message,message_length)!=0),
                                          "cbc tamper no original plaintext") && ok;
                    }
                    else
                    {
                        ok=hp_hard_expect(hp_hard_buffer_untouched(plaintext,0xA5U)
                                          && plaintext_length==0U,
                                          "cbc tamper untouched") && ok;
                    }
                }
            }
            hpkcs7_enveloped_data_free(&data);
        }
    }
    return ok;
}

static bool hp_hard_test_malformed_and_unknown(void)
{
    bool ok=true;
    const std::vector<uint8_t> data_der=hp_hard_bytes("301406092a864886f70d010701a007040568656c6c6f");
    const std::vector<uint8_t> encd_der=hp_hard_bytes(hpkcs7_env_vec_encrypted_data);
    const std::vector<uint8_t> auth_der=hp_hard_bytes(hpkcs7_env_vec_rsa_gcm);
    ok=hp_hard_expect(!data_der.empty() && !encd_der.empty() && !auth_der.empty(),"malformed vectors") && ok;
    {
        std::vector<uint8_t> content(data_der.begin()+2,data_der.end());
        std::vector<uint8_t> noncanonical;
        noncanonical.push_back(0x30U);
        noncanonical.push_back(0x81U);
        noncanonical.push_back((uint8_t)content.size());
        noncanonical.insert(noncanonical.end(),content.begin(),content.end());
        hpkcs7_content_info_t info;
        hpkcs7_content_info_init(&info);
        ok=hp_hard_expect_status(hpkcs7_content_info_parse(noncanonical.data(),noncanonical.size(),
                                NULL,&info),HPKCS7_ERROR_NONCANONICAL,"content noncanonical reject") && ok;
        hpkcs7_content_info_free(&info);
        std::vector<uint8_t> indefinite;
        indefinite.push_back(0x30U);
        indefinite.push_back(0x80U);
        indefinite.insert(indefinite.end(),content.begin(),content.end());
        indefinite.push_back(0x00U);
        indefinite.push_back(0x00U);
        hpkcs7_content_info_init(&info);
        ok=hp_hard_expect_status(hpkcs7_content_info_parse(indefinite.data(),indefinite.size(),
                                NULL,&info),HPKCS7_ERROR_NONCANONICAL,"content indefinite reject") && ok;
        hpkcs7_content_info_free(&info);
    }
    {
        std::string bad_pem="-----BEGIN CMS-----\n!!!!\n-----END CMS-----\n";
        hpkcs7_enveloped_data_t env;
        hpkcs7_enveloped_data_init(&env);
        ok=hp_hard_expect(hpkcs7_enveloped_data_parse_pem((const uint8_t *)bad_pem.data(),bad_pem.size(),"CMS",NULL,&env)!=HPKCS7_OK
                          && hp_hard_all_zero(env),"enveloped pem malformed") && ok;
        hpkcs7_enveloped_data_free(&env);
        std::string trailing_pem="-----BEGIN CMS-----\nMBQGCSqGSIb3DQEHAaAHBAVoZWxsbw==\n-----END CMS-----\nextra\n";
        hpkcs7_auth_enveloped_data_t auth;
        hpkcs7_auth_enveloped_data_init(&auth);
        ok=hp_hard_expect_status(hpkcs7_auth_enveloped_data_parse_pem((const uint8_t *)trailing_pem.data(),trailing_pem.size(),
                                "CMS",NULL,&auth),HPKCS7_ERROR_TRAILING_DATA,"auth pem trailing") && ok;
        ok=hp_hard_expect(hp_hard_all_zero(auth),"auth pem trailing zero") && ok;
        hpkcs7_auth_enveloped_data_free(&auth);
        hpkcs7_encrypted_data_t enc;
        hpkcs7_encrypted_data_init(&enc);
        ok=hp_hard_expect_status(hpkcs7_encrypted_data_parse_pem((const uint8_t *)trailing_pem.data(),trailing_pem.size(),
                                "CMS",NULL,&enc),HPKCS7_ERROR_TRAILING_DATA,"encrypted pem trailing") && ok;
        ok=hp_hard_expect(hp_hard_all_zero(enc),"encrypted pem trailing zero") && ok;
        hpkcs7_encrypted_data_free(&enc);
    }
    {
        std::vector<uint8_t> unknown=encd_der;
        static const uint8_t aes256_oid[]={0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x01,0x2A};
        size_t found=SIZE_MAX;
        for(size_t i=0; (i+sizeof(aes256_oid))<=unknown.size(); i++)
        {
            if(memcmp(&unknown[i],aes256_oid,sizeof(aes256_oid))==0)
            {
                found=i;
                break;
            }
        }
        ok=hp_hard_expect(found!=SIZE_MAX,"encrypted cipher locate") && ok;
        if(found!=SIZE_MAX)
        {
            unknown[found+sizeof(aes256_oid)-1U]=0x7EU;
            hpkcs7_encrypted_data_t data;
            hpkcs7_encrypted_data_init(&data);
            ok=hp_hard_expect_status(hpkcs7_encrypted_data_parse(unknown.data(),unknown.size(),NULL,&data),
                                    HPKCS7_ERROR_UNSUPPORTED_ALGORITHM,"encrypted unknown cipher") && ok;
            ok=hp_hard_expect(hp_hard_all_zero(data),"encrypted unknown cipher zero") && ok;
            hpkcs7_encrypted_data_free(&data);
        }
    }
    {
        std::vector<uint8_t> unknown=auth_der;
        static const uint8_t aes256_gcm_oid[]={0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x01,0x2E};
        size_t found=SIZE_MAX;
        for(size_t i=0; (i+sizeof(aes256_gcm_oid))<=unknown.size(); i++)
        {
            if(memcmp(&unknown[i],aes256_gcm_oid,sizeof(aes256_gcm_oid))==0)
            {
                found=i;
                break;
            }
        }
        ok=hp_hard_expect(found!=SIZE_MAX,"auth cipher locate") && ok;
        if(found!=SIZE_MAX)
        {
            unknown[found+sizeof(aes256_gcm_oid)-1U]=0x7DU;
            hpkcs7_auth_enveloped_data_t data;
            hpkcs7_auth_enveloped_data_init(&data);
            ok=hp_hard_expect_status(hpkcs7_auth_enveloped_data_parse(unknown.data(),unknown.size(),NULL,&data),
                                    HPKCS7_ERROR_UNSUPPORTED_ALGORITHM,"auth unknown cipher") && ok;
            ok=hp_hard_expect(hp_hard_all_zero(data),"auth unknown cipher zero") && ok;
            hpkcs7_auth_enveloped_data_free(&data);
        }
    }
    return ok;
}

static bool hp_hard_test_encode_short_untouched(void)
{
    bool ok=true;
    std::vector<uint8_t> signed_der=hp_hard_bytes(hpkcs7_vec_rsa_att);
    std::vector<uint8_t> env_der=hp_hard_bytes(hpkcs7_env_vec_rsa_cbc);
    std::vector<uint8_t> auth_der=hp_hard_bytes(hpkcs7_env_vec_rsa_gcm);
    std::vector<uint8_t> encd_der=hp_hard_bytes(hpkcs7_env_vec_encrypted_data);
    ok=hp_hard_expect(!signed_der.empty() && !env_der.empty() && !auth_der.empty() && !encd_der.empty(),
                      "encode short vectors") && ok;
    {
        hpkcs7_signed_data_t data;
        hpkcs7_signed_data_init(&data);
        hpkcs7_status_t status=hpkcs7_signed_data_parse(signed_der.data(),signed_der.size(),NULL,&data);
        ok=hp_hard_expect_status(status,HPKCS7_OK,"signed encode parse") && ok;
        if(status==HPKCS7_OK)
        {
            size_t required=0U;
            status=hpkcs7_signed_data_encode(&data,NULL,0U,&required,NULL);
            ok=hp_hard_expect_status(status,HPKCS7_OK,"signed encode preflight") && ok;
            std::vector<uint8_t> output(required,0xA5U);
            size_t actual=0U;
            status=hpkcs7_signed_data_encode(&data,output.data(),output.size()-1U,&actual,NULL);
            ok=hp_hard_expect_status(status,HPKCS7_ERROR_BUFFER_TOO_SMALL,"signed encode short") && ok;
            ok=hp_hard_expect(hp_hard_buffer_untouched(output,0xA5U),"signed encode short untouched") && ok;
        }
        hpkcs7_signed_data_free(&data);
    }
    {
        hpkcs7_enveloped_data_t data;
        hpkcs7_enveloped_data_init(&data);
        hpkcs7_status_t status=hpkcs7_enveloped_data_parse(env_der.data(),env_der.size(),NULL,&data);
        ok=hp_hard_expect_status(status,HPKCS7_OK,"enveloped encode parse") && ok;
        if(status==HPKCS7_OK)
        {
            size_t required=0U;
            status=hpkcs7_enveloped_data_encode(&data,NULL,0U,&required,NULL);
            ok=hp_hard_expect_status(status,HPKCS7_OK,"enveloped encode preflight") && ok;
            std::vector<uint8_t> output(required,0xA5U);
            size_t actual=0U;
            status=hpkcs7_enveloped_data_encode(&data,output.data(),output.size()-1U,&actual,NULL);
            ok=hp_hard_expect_status(status,HPKCS7_ERROR_BUFFER_TOO_SMALL,"enveloped encode short") && ok;
            ok=hp_hard_expect(hp_hard_buffer_untouched(output,0xA5U),"enveloped encode short untouched") && ok;
        }
        hpkcs7_enveloped_data_free(&data);
    }
    {
        hpkcs7_auth_enveloped_data_t data;
        hpkcs7_auth_enveloped_data_init(&data);
        hpkcs7_status_t status=hpkcs7_auth_enveloped_data_parse(auth_der.data(),auth_der.size(),NULL,&data);
        ok=hp_hard_expect_status(status,HPKCS7_OK,"auth encode parse") && ok;
        if(status==HPKCS7_OK)
        {
            size_t required=0U;
            status=hpkcs7_auth_enveloped_data_encode(&data,NULL,0U,&required,NULL);
            ok=hp_hard_expect_status(status,HPKCS7_OK,"auth encode preflight") && ok;
            std::vector<uint8_t> output(required,0xA5U);
            size_t actual=0U;
            status=hpkcs7_auth_enveloped_data_encode(&data,output.data(),output.size()-1U,&actual,NULL);
            ok=hp_hard_expect_status(status,HPKCS7_ERROR_BUFFER_TOO_SMALL,"auth encode short") && ok;
            ok=hp_hard_expect(hp_hard_buffer_untouched(output,0xA5U),"auth encode short untouched") && ok;
        }
        hpkcs7_auth_enveloped_data_free(&data);
    }
    {
        hpkcs7_encrypted_data_t data;
        hpkcs7_encrypted_data_init(&data);
        hpkcs7_status_t status=hpkcs7_encrypted_data_parse(encd_der.data(),encd_der.size(),NULL,&data);
        ok=hp_hard_expect_status(status,HPKCS7_OK,"encrypted encode parse") && ok;
        if(status==HPKCS7_OK)
        {
            size_t required=0U;
            status=hpkcs7_encrypted_data_encode(&data,NULL,0U,&required,NULL);
            ok=hp_hard_expect_status(status,HPKCS7_OK,"encrypted encode preflight") && ok;
            std::vector<uint8_t> output(required,0xA5U);
            size_t actual=0U;
            status=hpkcs7_encrypted_data_encode(&data,output.data(),output.size()-1U,&actual,NULL);
            ok=hp_hard_expect_status(status,HPKCS7_ERROR_BUFFER_TOO_SMALL,"encrypted encode short") && ok;
            ok=hp_hard_expect(hp_hard_buffer_untouched(output,0xA5U),"encrypted encode short untouched") && ok;
        }
        hpkcs7_encrypted_data_free(&data);
    }
    return ok;
}

static const hdefaults_api_table_t *hp_hard_saved_table=NULL;
static hdefaults_api_table_t hp_hard_table;
struct hp_hard_alloc_record
{
    void *ptr;
    size_t size;
};
static hp_hard_alloc_record hp_hard_alloc_records[4096];
static size_t hp_hard_alloc_count=0U;
static const uint8_t *hp_hard_forbidden_patterns[4]={NULL,NULL,NULL,NULL};
static size_t hp_hard_forbidden_lengths[4]={0U,0U,0U,0U};
static size_t hp_hard_forbidden_pattern_count=0U;
static bool hp_hard_forbidden_hit=false;
static size_t hp_hard_forbidden_hits=0U;

static void *hp_hard_alloc(size_t nBytes,void *usr)
{
    void *ptr=hp_hard_saved_table->mem_alloc(nBytes,usr);
    if((ptr!=NULL) && (hp_hard_alloc_count<sizeof(hp_hard_alloc_records)/sizeof(hp_hard_alloc_records[0])))
    {
        hp_hard_alloc_records[hp_hard_alloc_count].ptr=ptr;
        hp_hard_alloc_records[hp_hard_alloc_count].size=nBytes;
        hp_hard_alloc_count++;
    }
    return ptr;
}

static void hp_hard_free(void *ptr,void *usr)
{
    if(ptr!=NULL)
    {
        for(size_t r=0; r<hp_hard_alloc_count; r++)
        {
            if(hp_hard_alloc_records[r].ptr==ptr)
            {
                size_t size=hp_hard_alloc_records[r].size;
                const uint8_t *bytes=(const uint8_t *)ptr;
                for(size_t p=0; p<hp_hard_forbidden_pattern_count; p++)
                {
                    const uint8_t *pattern=hp_hard_forbidden_patterns[p];
                    size_t pattern_length=hp_hard_forbidden_lengths[p];
                    if((pattern==NULL) || (pattern_length==0U) || (pattern_length>size))
                    {
                        continue;
                    }
                    for(size_t i=0; (i+pattern_length)<=size; i++)
                    {
                        if(memcmp(bytes+i,pattern,pattern_length)==0)
                        {
                            hp_hard_forbidden_hit=true;
                            hp_hard_forbidden_hits++;
                            break;
                        }
                    }
                }
                hp_hard_alloc_count--;
                if(r!=hp_hard_alloc_count)
                {
                    hp_hard_alloc_records[r]=hp_hard_alloc_records[hp_hard_alloc_count];
                }
                break;
            }
        }
    }
    hp_hard_saved_table->mem_free(ptr,usr);
}

static void hp_hard_watch_install(const std::vector<uint8_t> &plaintext,const std::vector<uint8_t> &key,
                                  const std::vector<uint8_t> &password)
{
    hp_hard_forbidden_pattern_count=0U;
    if(!plaintext.empty())
    {
        hp_hard_forbidden_patterns[hp_hard_forbidden_pattern_count]=plaintext.data();
        hp_hard_forbidden_lengths[hp_hard_forbidden_pattern_count]=plaintext.size();
        hp_hard_forbidden_pattern_count++;
    }
    if(!key.empty())
    {
        hp_hard_forbidden_patterns[hp_hard_forbidden_pattern_count]=key.data();
        hp_hard_forbidden_lengths[hp_hard_forbidden_pattern_count]=key.size();
        hp_hard_forbidden_pattern_count++;
    }
    if(!password.empty())
    {
        hp_hard_forbidden_patterns[hp_hard_forbidden_pattern_count]=password.data();
        hp_hard_forbidden_lengths[hp_hard_forbidden_pattern_count]=password.size();
        hp_hard_forbidden_pattern_count++;
    }
    hp_hard_alloc_count=0U;
    hp_hard_forbidden_hit=false;
    hp_hard_forbidden_hits=0U;
    hp_hard_saved_table=hdefaults_get_api_table();
    hp_hard_table=*hp_hard_saved_table;
    hp_hard_table.mem_alloc=hp_hard_alloc;
    hp_hard_table.mem_free=hp_hard_free;
    hdefaults_set_api_table(&hp_hard_table);
}

static bool hp_hard_watch_uninstall(void)
{
    bool empty=(hp_hard_alloc_count==0U);
    if(hp_hard_saved_table!=NULL)
    {
        hdefaults_set_api_table(hp_hard_saved_table);
        hp_hard_saved_table=NULL;
    }
    return empty && !hp_hard_forbidden_hit;
}

static bool hp_hard_test_secret_buffer_zeroization(void)
{
    bool ok=true;
    hp_hard_rsa_material rsa;
    ok=hp_hard_expect(rsa.init(),"secret zero key") && ok;
    if(!ok)
    {
        return false;
    }
    std::vector<uint8_t> cert=hp_hard_bytes(hpkcs7_env_vec_rsa_cert);
    std::vector<uint8_t> rsa_cbc=hp_hard_bytes(hpkcs7_env_vec_rsa_cbc);
    std::vector<uint8_t> rsa_gcm=hp_hard_bytes(hpkcs7_env_vec_rsa_gcm);
    std::vector<uint8_t> encrypted_der=hp_hard_bytes(hpkcs7_env_vec_encrypted_data);
    std::vector<uint8_t> password_der=hp_hard_bytes(hpkcs7_env_vec_password);
    ok=hp_hard_expect(!cert.empty() && !rsa_cbc.empty() && !rsa_gcm.empty()
                      && !encrypted_der.empty() && !password_der.empty(),"secret zero vectors") && ok;
    static const uint8_t message[]="hello cms world";
    size_t message_length=sizeof(message)-1U;
    std::vector<uint8_t> plaintext_pattern((const uint8_t *)message,(const uint8_t *)message+message_length);
    static const uint8_t enc_key[32]={
        0x00,0x11,0x22,0x33,0x44,0x55,0x66,0x77,0x88,0x99,0xAA,0xBB,0xCC,0xDD,0xEE,0xFF,
        0x00,0x11,0x22,0x33,0x44,0x55,0x66,0x77,0x88,0x99,0xAA,0xBB,0xCC,0xDD,0xEE,0xFF
    };
    std::vector<uint8_t> key_pattern(enc_key,enc_key+sizeof(enc_key));
    std::vector<uint8_t> no_password;
    {
        hpkcs7_recipient_decrypt_options_t options;
        memset(&options,0,sizeof(options));
        options.private_key=&rsa.key;
        std::vector<uint8_t> plaintext(message_length,0U);
        size_t plaintext_length=0U;
        hp_hard_watch_install(plaintext_pattern,no_password,no_password);
        hpkcs7_status_t status=hpkcs7_enveloped_data_decrypt(rsa_cbc.data(),rsa_cbc.size(),&options,
                                plaintext.data(),plaintext.size(),&plaintext_length,NULL);
        bool clean=hp_hard_watch_uninstall();
        ok=hp_hard_expect_status(status,HPKCS7_OK,"secret zero cbc decrypt") && ok;
        ok=hp_hard_expect(clean,"secret zero cbc temp buffers") && ok;
        plaintext.assign(message_length,0xA5U);
        plaintext_length=0U;
        hp_hard_watch_install(plaintext_pattern,no_password,no_password);
        status=hpkcs7_enveloped_data_decrypt(rsa_gcm.data(),rsa_gcm.size(),&options,
                                plaintext.data(),plaintext.size(),&plaintext_length,NULL);
        clean=hp_hard_watch_uninstall();
        ok=hp_hard_expect_status(status,HPKCS7_OK,"secret zero gcm decrypt") && ok;
        ok=hp_hard_expect(clean,"secret zero gcm temp buffers") && ok;
        plaintext.assign(message_length,0xA5U);
        plaintext_length=0U;
        hp_hard_watch_install(plaintext_pattern,no_password,no_password);
        status=hpkcs7_enveloped_data_decrypt(rsa_cbc.data(),rsa_cbc.size(),&options,
                                plaintext.data(),plaintext.size(),&plaintext_length,NULL);
        clean=hp_hard_watch_uninstall();
        ok=hp_hard_expect_status(status,HPKCS7_OK,"secret zero cbc retry") && ok;
        ok=hp_hard_expect(clean,"secret zero cbc retry temp buffers") && ok;
    }
    {
        std::vector<uint8_t> plaintext(message_length,0U);
        size_t plaintext_length=0U;
        hp_hard_watch_install(plaintext_pattern,key_pattern,no_password);
        hpkcs7_status_t status=hpkcs7_encrypted_data_decrypt(encrypted_der.data(),encrypted_der.size(),
                                enc_key,sizeof(enc_key),plaintext.data(),plaintext.size(),
                                &plaintext_length,NULL);
        bool clean=hp_hard_watch_uninstall();
        ok=hp_hard_expect_status(status,HPKCS7_OK,"secret zero encrypted data") && ok;
        ok=hp_hard_expect(clean,"secret zero encrypted data temp buffers") && ok;
    }
    {
        static const uint8_t password[]="secret";
        std::vector<uint8_t> password_pattern(password,password+sizeof(password)-1U);
        hpkcs7_recipient_decrypt_options_t options;
        memset(&options,0,sizeof(options));
        options.password=password;
        options.password_length=sizeof(password)-1U;
        options.allow_weak_algorithms=true;
        std::vector<uint8_t> plaintext(message_length,0U);
        size_t plaintext_length=0U;
        hp_hard_watch_install(plaintext_pattern,no_password,password_pattern);
        hpkcs7_status_t status=hpkcs7_enveloped_data_decrypt(password_der.data(),password_der.size(),&options,
                                plaintext.data(),plaintext.size(),&plaintext_length,NULL);
        bool clean=hp_hard_watch_uninstall();
        ok=hp_hard_expect_status(status,HPKCS7_OK,"secret zero password decrypt") && ok;
        ok=hp_hard_expect(clean,"secret zero password temp buffers") && ok;
    }
    {
        std::vector<uint8_t> tampered=rsa_gcm;
        tampered[tampered.size()-1U]^=0x01U;
        hpkcs7_recipient_decrypt_options_t options;
        memset(&options,0,sizeof(options));
        options.private_key=&rsa.key;
        std::vector<uint8_t> plaintext(message_length,0xA5U);
        size_t plaintext_length=0U;
        hp_hard_watch_install(plaintext_pattern,no_password,no_password);
        hpkcs7_status_t status=hpkcs7_enveloped_data_decrypt(tampered.data(),tampered.size(),&options,
                                plaintext.data(),plaintext.size(),&plaintext_length,NULL);
        bool clean=hp_hard_watch_uninstall();
        ok=hp_hard_expect(status!=HPKCS7_OK,"secret zero failed decrypt") && ok;
        ok=hp_hard_expect(clean,"secret zero failed decrypt temp buffers") && ok;
    }
    return ok;
}

static bool hp_hard_test_status_strings(void)
{
    bool ok=true;
    for(int status=(int)HPKCS7_OK; status>=(int)HPKCS7_ERROR_KEY_AGREEMENT_FAILED; status--)
    {
        const char *text=hpkcs7_status_string((hpkcs7_status_t)status);
        ok=hp_hard_expect(text!=NULL && strlen(text)>0U,"status string nonempty") && ok;
        ok=hp_hard_expect(strstr(text,"hello cms")==NULL && strstr(text,"secret")==NULL,
                          "status string no secret") && ok;
    }
    return ok;
}

static int hpkcs7_hardening_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;
    ok=hp_hard_test_parse_failure_zeroing() && ok;
    ok=hp_hard_test_limits_and_pem() && ok;
    ok=hp_hard_test_aead_tamper_matrix() && ok;
    ok=hp_hard_test_malformed_and_unknown() && ok;
    ok=hp_hard_test_encode_short_untouched() && ok;
    ok=hp_hard_test_secret_buffer_zeroization() && ok;
    ok=hp_hard_test_status_strings() && ok;
    printf("hpkcs7_hardening_test: %s\r\n",ok?"ok":"failed");
    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hpkcs7_hardening_test(argc,argv);
}
