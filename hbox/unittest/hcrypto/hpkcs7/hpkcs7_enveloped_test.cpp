/*
 * hbox 单元测试
 * PKCS#7/CMS EnvelopedData/AuthEnvelopedData/EncryptedData解析、编码、
 * 加解密、接收者算法、PEM、策略限制与HSM密钥绑定测试。
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vector>
#include "hbox.h"
#include "hcrypto/hx25519.h"
#include "hcrypto/hx448.h"
#include "hcrypto/hx509/hx509_hsm.h"
#include "hpkcs7_enveloped_test_vectors.h"
#include "hpkcs7_signed_test_vectors.h"
#include "hpkcs7_openssl42_test_vectors.h"

static bool ev_decode_hex(const char *hex,std::vector<uint8_t> &output)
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

static std::vector<uint8_t> ev_bytes(const char *hex)
{
    std::vector<uint8_t> output;
    if(!ev_decode_hex(hex,output))
    {
        output.clear();
    }
    return output;
}

static bool ev_expect(bool condition,const char *name)
{
    if(!condition)
    {
        printf("hpkcs7_enveloped_test: FAIL %s\r\n",name);
    }
    return condition;
}

static bool ev_expect_status(hpkcs7_status_t actual,hpkcs7_status_t expected,const char *name)
{
    if(actual!=expected)
    {
        printf("hpkcs7_enveloped_test: FAIL %s (got %d:%s expected %d:%s)\r\n",
               name,(int)actual,hpkcs7_status_string(actual),(int)expected,hpkcs7_status_string(expected));
        return false;
    }
    return true;
}

static bool ev_is_zero_enveloped(const hpkcs7_enveloped_data_t *data)
{
    return (data->version==0U) && !data->has_originator_info
           && (data->recipient_infos.items==NULL) && (data->recipient_infos.count==0U)
           && (data->encrypted_content_info.content_type.data==NULL)
           && (data->encrypted_content_info.content_encryption_algorithm.algorithm.data==NULL)
           && !data->encrypted_content_info.has_encrypted_content
           && (data->encrypted_content_info.encrypted_content==NULL)
           && (data->encrypted_content_info.encrypted_content_length==0U)
           && !data->has_unprotected_attributes;
}

static bool ev_is_zero_auth(const hpkcs7_auth_enveloped_data_t *data)
{
    return (data->version==0U) && !data->has_originator_info
           && (data->recipient_infos.items==NULL) && (data->recipient_infos.count==0U)
           && (data->encrypted_content_info.content_type.data==NULL)
           && !data->encrypted_content_info.has_encrypted_content
           && !data->has_auth_attributes && (data->mac==NULL) && (data->mac_length==0U)
           && !data->has_unprotected_attributes;
}

static bool ev_is_zero_encrypted(const hpkcs7_encrypted_data_t *data)
{
    return (data->version==0U)
           && (data->encrypted_content_info.content_type.data==NULL)
           && (data->encrypted_content_info.content_encryption_algorithm.algorithm.data==NULL)
           && !data->encrypted_content_info.has_encrypted_content
           && (data->encrypted_content_info.encrypted_content==NULL)
           && !data->has_unprotected_attributes;
}

static bool ev_buffer_untouched(const std::vector<uint8_t> &buffer,uint8_t value)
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

static std::vector<uint8_t> ev_der_tlv(uint8_t tag,const std::vector<uint8_t> &content)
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

static std::vector<uint8_t> ev_der_cat(const std::vector<uint8_t> &a,const std::vector<uint8_t> &b)
{
    std::vector<uint8_t> output=a;
    output.insert(output.end(),b.begin(),b.end());
    return output;
}

struct ev_rsa_material
{
    std::vector<uint8_t> n,e,d,p,q,dp,dq,qinv;
    hx509_private_key_t key;
    bool init()
    {
        if(!ev_decode_hex(hpkcs7_env_vec_rsa_n,n) || !ev_decode_hex(hpkcs7_env_vec_rsa_e,e)
                || !ev_decode_hex(hpkcs7_env_vec_rsa_d,d) || !ev_decode_hex(hpkcs7_env_vec_rsa_p,p)
                || !ev_decode_hex(hpkcs7_env_vec_rsa_q,q) || !ev_decode_hex(hpkcs7_env_vec_rsa_dp,dp)
                || !ev_decode_hex(hpkcs7_env_vec_rsa_dq,dq) || !ev_decode_hex(hpkcs7_env_vec_rsa_qinv,qinv))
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

struct ev_ec_material
{
    std::vector<uint8_t> priv;
    hx509_private_key_t key;
    bool init()
    {
        if(!ev_decode_hex(hpkcs7_env_vec_ec_priv,priv))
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

static hpkcs7_status_t ev_encrypt_to_vector(const hpkcs7_enveloped_encrypt_params_t *params,
        std::vector<uint8_t> &der,const hpkcs7_limits_t *limits)
{
    size_t length=0U;
    hpkcs7_status_t status=hpkcs7_enveloped_data_encrypt(params,NULL,0U,&length,limits);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    if(length==0U)
    {
        return HPKCS7_ERROR_MALFORMED;
    }
    der.assign(length,0U);
    size_t actual=length;
    status=hpkcs7_enveloped_data_encrypt(params,der.data(),der.size(),&actual,limits);
    if((status==HPKCS7_OK) && ((actual==0U) || (actual>der.size())))
    {
        der.clear();
        return HPKCS7_ERROR_MALFORMED;
    }
    if(status!=HPKCS7_OK)
    {
        der.clear();
    }
    else
    {
        der.resize(actual);
    }
    return status;
}

static hpkcs7_status_t ev_decrypt_to_vector(const std::vector<uint8_t> &der,
        const hpkcs7_recipient_decrypt_options_t *options,std::vector<uint8_t> &plaintext,
        const hpkcs7_limits_t *limits)
{
    plaintext.clear();
    size_t length=0U;
    hpkcs7_status_t status=hpkcs7_enveloped_data_decrypt(der.data(),der.size(),options,
                            NULL,0U,&length,limits);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    std::vector<uint8_t> output(length>0U?length:1U,0U);
    size_t actual=length;
    status=hpkcs7_enveloped_data_decrypt(der.data(),der.size(),options,
                                         output.data(),length,&actual,limits);
    if((status==HPKCS7_OK) && (actual!=length))
    {
        return HPKCS7_ERROR_MALFORMED;
    }
    if(status==HPKCS7_OK)
    {
        output.resize(length);
        plaintext.swap(output);
    }
    return status;
}

static bool ev_check_enveloped_parse_reencode(const std::vector<uint8_t> &der,const char *name)
{
    bool ok=true;
    hpkcs7_enveloped_data_t data;
    hpkcs7_status_t status=hpkcs7_enveloped_data_parse(der.data(),der.size(),NULL,&data);
    ok=ev_expect_status(status,HPKCS7_OK,name) && ok;
    if(status!=HPKCS7_OK)
    {
        hpkcs7_enveloped_data_free(&data);
        return false;
    }
    size_t length=0U;
    status=hpkcs7_enveloped_data_encode(&data,NULL,0U,&length,NULL);
    ok=ev_expect_status(status,HPKCS7_OK,name) && ok;
    if(status==HPKCS7_OK)
    {
        std::vector<uint8_t> encoded(length,0U);
        size_t actual=length;
        status=hpkcs7_enveloped_data_encode(&data,encoded.data(),encoded.size(),&actual,NULL);
        ok=ev_expect_status(status,HPKCS7_OK,name) && ok;
        ok=ev_expect((actual==der.size()) && (memcmp(encoded.data(),der.data(),der.size())==0),name) && ok;
    }
    size_t pem_length=0U;
    status=hpkcs7_enveloped_data_encode_pem(&data,"CMS",NULL,0U,&pem_length,NULL);
    ok=ev_expect_status(status,HPKCS7_OK,name) && ok;
    if(status==HPKCS7_OK)
    {
        std::vector<uint8_t> pem(pem_length,0U);
        status=hpkcs7_enveloped_data_encode_pem(&data,"CMS",pem.data(),pem.size(),&pem_length,NULL);
        ok=ev_expect_status(status,HPKCS7_OK,name) && ok;
        hpkcs7_enveloped_data_t parsed;
        status=hpkcs7_enveloped_data_parse_pem(pem.data(),pem_length,"CMS",NULL,&parsed);
        ok=ev_expect_status(status,HPKCS7_OK,name) && ok;
        if(status==HPKCS7_OK)
        {
            ok=ev_expect(parsed.recipient_infos.count==data.recipient_infos.count,name) && ok;
        }
        hpkcs7_enveloped_data_free(&parsed);
        status=hpkcs7_enveloped_data_parse_pem(pem.data(),pem_length,"PKCS7",NULL,&parsed);
        ok=ev_expect(status!=HPKCS7_OK,name) && ok;
        hpkcs7_enveloped_data_free(&parsed);
    }
    hpkcs7_enveloped_data_free(&data);
    return ok;
}

static bool ev_check_auth_parse_reencode(const std::vector<uint8_t> &der,const char *name)
{
    bool ok=true;
    hpkcs7_auth_enveloped_data_t data;
    hpkcs7_status_t status=hpkcs7_auth_enveloped_data_parse(der.data(),der.size(),NULL,&data);
    ok=ev_expect_status(status,HPKCS7_OK,name) && ok;
    if(status!=HPKCS7_OK)
    {
        hpkcs7_auth_enveloped_data_free(&data);
        return false;
    }
    size_t length=0U;
    status=hpkcs7_auth_enveloped_data_encode(&data,NULL,0U,&length,NULL);
    ok=ev_expect_status(status,HPKCS7_OK,name) && ok;
    if(status==HPKCS7_OK)
    {
        std::vector<uint8_t> encoded(length,0U);
        size_t actual=length;
        status=hpkcs7_auth_enveloped_data_encode(&data,encoded.data(),encoded.size(),&actual,NULL);
        ok=ev_expect_status(status,HPKCS7_OK,name) && ok;
        ok=ev_expect((actual==der.size()) && (memcmp(encoded.data(),der.data(),der.size())==0),name) && ok;
    }
    size_t pem_length=0U;
    status=hpkcs7_auth_enveloped_data_encode_pem(&data,"CMS",NULL,0U,&pem_length,NULL);
    ok=ev_expect_status(status,HPKCS7_OK,name) && ok;
    if(status==HPKCS7_OK)
    {
        std::vector<uint8_t> pem(pem_length,0U);
        status=hpkcs7_auth_enveloped_data_encode_pem(&data,"CMS",pem.data(),pem.size(),&pem_length,NULL);
        ok=ev_expect_status(status,HPKCS7_OK,name) && ok;
        hpkcs7_auth_enveloped_data_t parsed;
        status=hpkcs7_auth_enveloped_data_parse_pem(pem.data(),pem_length,"CMS",NULL,&parsed);
        ok=ev_expect_status(status,HPKCS7_OK,name) && ok;
        hpkcs7_auth_enveloped_data_free(&parsed);
        status=hpkcs7_auth_enveloped_data_parse_pem(pem.data(),pem_length,"PKCS7",NULL,&parsed);
        ok=ev_expect(status!=HPKCS7_OK,name) && ok;
        hpkcs7_auth_enveloped_data_free(&parsed);
    }
    hpkcs7_auth_enveloped_data_free(&data);
    return ok;
}

static bool ev_check_encrypted_parse_reencode(const std::vector<uint8_t> &der,const char *name)
{
    bool ok=true;
    hpkcs7_encrypted_data_t data;
    hpkcs7_status_t status=hpkcs7_encrypted_data_parse(der.data(),der.size(),NULL,&data);
    ok=ev_expect_status(status,HPKCS7_OK,name) && ok;
    if(status!=HPKCS7_OK)
    {
        hpkcs7_encrypted_data_free(&data);
        return false;
    }
    size_t length=0U;
    status=hpkcs7_encrypted_data_encode(&data,NULL,0U,&length,NULL);
    ok=ev_expect_status(status,HPKCS7_OK,name) && ok;
    if(status==HPKCS7_OK)
    {
        std::vector<uint8_t> encoded(length,0U);
        size_t actual=length;
        status=hpkcs7_encrypted_data_encode(&data,encoded.data(),encoded.size(),&actual,NULL);
        ok=ev_expect_status(status,HPKCS7_OK,name) && ok;
        ok=ev_expect((actual==der.size()) && (memcmp(encoded.data(),der.data(),der.size())==0),name) && ok;
    }
    size_t pem_length=0U;
    status=hpkcs7_encrypted_data_encode_pem(&data,"CMS",NULL,0U,&pem_length,NULL);
    ok=ev_expect_status(status,HPKCS7_OK,name) && ok;
    if(status==HPKCS7_OK)
    {
        std::vector<uint8_t> pem(pem_length,0U);
        status=hpkcs7_encrypted_data_encode_pem(&data,"CMS",pem.data(),pem.size(),&pem_length,NULL);
        ok=ev_expect_status(status,HPKCS7_OK,name) && ok;
        hpkcs7_encrypted_data_t parsed;
        status=hpkcs7_encrypted_data_parse_pem(pem.data(),pem_length,"CMS",NULL,&parsed);
        ok=ev_expect_status(status,HPKCS7_OK,name) && ok;
        hpkcs7_encrypted_data_free(&parsed);
        status=hpkcs7_encrypted_data_parse_pem(pem.data(),pem_length,"PKCS7",NULL,&parsed);
        ok=ev_expect(status!=HPKCS7_OK,name) && ok;
        hpkcs7_encrypted_data_free(&parsed);
    }
    hpkcs7_encrypted_data_free(&data);
    return ok;
}

static bool ev_expect_plaintext(const std::vector<uint8_t> &der,
        const hpkcs7_recipient_decrypt_options_t *options,const uint8_t *expected,
        size_t expected_length,bool expect_ok,const char *name)
{
    bool ok=true;
    std::vector<uint8_t> plaintext;
    hpkcs7_status_t status=ev_decrypt_to_vector(der,options,plaintext,NULL);
    if(expect_ok)
    {
        ok=ev_expect_status(status,HPKCS7_OK,name) && ok;
        if(status==HPKCS7_OK)
        {
            ok=ev_expect((plaintext.size()==expected_length)
                         && ((expected_length==0U) || (memcmp(plaintext.data(),expected,expected_length)==0)),name) && ok;
        }
    }
    else
    {
        ok=ev_expect(status!=HPKCS7_OK,name) && ok;
    }
    return ok;
}

static bool ev_check_failed_decrypt_untouched(const std::vector<uint8_t> &der,
        const hpkcs7_recipient_decrypt_options_t *options,hpkcs7_status_t expected,
        const char *name)
{
    std::vector<uint8_t> plaintext(64U,0xA5U);
    size_t plaintext_length=0U;
    hpkcs7_status_t status=hpkcs7_enveloped_data_decrypt(der.data(),der.size(),options,
                            plaintext.data(),plaintext.size(),&plaintext_length,NULL);
    bool ok=ev_expect_status(status,expected,name);
    ok=ev_expect(ev_buffer_untouched(plaintext,0xA5U),name) && ok;
    ok=ev_expect(plaintext_length==0U,name) && ok;
    return ok;
}

static bool ev_test_openssl_vectors(void)
{
    bool ok=true;
    ev_rsa_material rsa;
    ev_ec_material ec;
    ok=ev_expect(rsa.init() && ec.init(),"openssl key material") && ok;
    if(!ok)
    {
        return false;
    }
    std::vector<uint8_t> rsa_cert=ev_bytes(hpkcs7_env_vec_rsa_cert);
    std::vector<uint8_t> ec_cert=ev_bytes(hpkcs7_env_vec_ec_cert);
    static const uint8_t message[]="hello cms world";
    size_t message_length=sizeof(message)-1U;
    struct env_vector
    {
        const char *hex;
        const char *name;
        int kind;
    };
    const env_vector vectors[]=
    {
        {hpkcs7_env_vec_rsa_cbc,"openssl rsa cbc",0},
        {hpkcs7_env_vec_rsa_cbc_skid,"openssl rsa ski",1},
        {hpkcs7_env_vec_rsa_gcm,"openssl rsa gcm",2},
        {hpkcs7_env_vec_rsa_oaep,"openssl rsa oaep",3},
        {hpkcs7_env_vec_rsa_kek,"openssl kek",4},
        {hpkcs7_env_vec_password,"openssl password",5}
    };
    for(size_t i=0; i<(sizeof(vectors)/sizeof(vectors[0])); i++)
    {
        std::vector<uint8_t> der=ev_bytes(vectors[i].hex);
        ok=ev_expect(!der.empty(),vectors[i].name) && ok;
        if((vectors[i].kind==2) || (vectors[i].kind==3))
        {
            ok=ev_check_auth_parse_reencode(der,vectors[i].name) && ok;
        }
        else
        {
            ok=ev_check_enveloped_parse_reencode(der,vectors[i].name) && ok;
        }
        hpkcs7_recipient_decrypt_options_t options;
        memset(&options,0,sizeof(options));
        static const uint8_t kek[16]={
            0x00,0x11,0x22,0x33,0x44,0x55,0x66,0x77,0x88,0x99,0xAA,0xBB,0xCC,0xDD,0xEE,0xFF
        };
        static const uint8_t key_id[4]={0xDE,0xAD,0xBE,0xEF};
        static const uint8_t password[]="secret";
        if((vectors[i].kind==0) || (vectors[i].kind==2) || (vectors[i].kind==3))
        {
            options.private_key=&rsa.key;
        }
        else if(vectors[i].kind==1)
        {
            options.private_key=&rsa.key;
            options.certificate=rsa_cert.data();
            options.certificate_length=rsa_cert.size();
        }
        else if(vectors[i].kind==4)
        {
            options.kek=kek;
            options.kek_length=sizeof(kek);
            options.key_identifier=key_id;
            options.key_identifier_length=sizeof(key_id);
        }
        else
        {
            options.password=password;
            options.password_length=sizeof(password)-1U;
            options.allow_weak_algorithms=true;
        }
        ok=ev_expect_plaintext(der,&options,message,message_length,true,vectors[i].name) && ok;
        if(vectors[i].kind==5)
        {
            static const uint8_t bad_password[]="wrong";
            hpkcs7_recipient_decrypt_options_t bad=options;
            bad.password=bad_password;
            bad.password_length=sizeof(bad_password)-1U;
            ok=ev_expect_plaintext(der,&bad,message,message_length,false,"openssl password wrong") && ok;
            hpkcs7_recipient_decrypt_options_t strict=options;
            strict.allow_weak_algorithms=false;
            ok=ev_expect_plaintext(der,&strict,message,message_length,false,"openssl password weak reject") && ok;
        }
        if(vectors[i].kind==4)
        {
            static const uint8_t bad_kek[16]={0};
            hpkcs7_recipient_decrypt_options_t bad=options;
            bad.kek=bad_kek;
            ok=ev_expect_plaintext(der,&bad,message,message_length,false,"openssl kek wrong key") && ok;
            static const uint8_t bad_id[4]={1,2,3,4};
            bad=options;
            bad.key_identifier=bad_id;
            ok=ev_expect_plaintext(der,&bad,message,message_length,false,"openssl kek wrong id") && ok;
        }
    }
    {
        std::vector<uint8_t> der=ev_bytes(hpkcs7_env_vec_rsa_oaep);
        hpkcs7_recipient_decrypt_options_t options;
        memset(&options,0,sizeof(options));
        options.private_key=&rsa.key;
        hpkcs7_auth_enveloped_data_t data;
        ok=ev_expect_status(hpkcs7_auth_enveloped_data_parse(der.data(),der.size(),NULL,&data),HPKCS7_OK,"oaep parse") && ok;
        if(der.size()>16U)
        {
            der[der.size()-4U]^=0x01U;
        }
        ok=ev_expect_plaintext(der,&options,message,message_length,false,"oaep tamper ciphertext") && ok;
        hpkcs7_auth_enveloped_data_free(&data);
    }
    {
        std::vector<uint8_t> der=ev_bytes(hpkcs7_env_vec_rsa_gcm);
        hpkcs7_auth_enveloped_data_t data;
        ok=ev_expect_status(hpkcs7_auth_enveloped_data_parse(der.data(),der.size(),NULL,&data),HPKCS7_OK,"gcm tamper parse") && ok;
        if(ok && (data.mac_length>0U))
        {
            data.mac[0]^=0x01U;
            size_t length=0U;
            hpkcs7_status_t status=hpkcs7_auth_enveloped_data_encode(&data,NULL,0U,&length,NULL);
            ok=ev_expect_status(status,HPKCS7_OK,"gcm tamper encode length") && ok;
            std::vector<uint8_t> tampered(length,0U);
            size_t actual=length;
            status=hpkcs7_auth_enveloped_data_encode(&data,tampered.data(),tampered.size(),&actual,NULL);
            ok=ev_expect_status(status,HPKCS7_OK,"gcm tamper encode") && ok;
            hpkcs7_recipient_decrypt_options_t options;
            memset(&options,0,sizeof(options));
            options.private_key=&rsa.key;
            ok=ev_expect_plaintext(tampered,&options,message,message_length,false,"gcm tamper tag reject") && ok;
            ok=ev_check_failed_decrypt_untouched(tampered,&options,HPKCS7_ERROR_DECRYPTION_FAILED,
                                                 "gcm tamper no plaintext") && ok;
        }
        hpkcs7_auth_enveloped_data_free(&data);
    }
    {
        std::vector<uint8_t> der=ev_bytes(hpkcs7_env_vec_ec_cbc);
        ok=ev_expect(!der.empty(),"ec cbc vector") && ok;
        ok=ev_check_enveloped_parse_reencode(der,"openssl ec cbc") && ok;
        hpkcs7_recipient_decrypt_options_t options;
        memset(&options,0,sizeof(options));
        options.private_key=&ec.key;
        options.certificate=ec_cert.data();
        options.certificate_length=ec_cert.size();
        ok=ev_expect_plaintext(der,&options,message,message_length,false,"ec cbc weak reject") && ok;
        options.allow_weak_algorithms=true;
        options.agreement_algorithm=HPKCS7_KEY_AGREEMENT_ECDH;
        ok=ev_expect_plaintext(der,&options,message,message_length,true,"ec cbc decrypt") && ok;
    }
    {
        std::vector<uint8_t> der=ev_bytes(hpkcs7_env_vec_multi);
        ok=ev_expect(!der.empty(),"multi openssl vector") && ok;
        ok=ev_check_enveloped_parse_reencode(der,"openssl multi") && ok;
        hpkcs7_enveloped_data_t data;
        ok=ev_expect_status(hpkcs7_enveloped_data_parse(der.data(),der.size(),NULL,&data),HPKCS7_OK,"openssl multi parse") && ok;
        if(ok)
        {
            ok=ev_expect(data.recipient_infos.count==2U,"openssl multi count") && ok;
            ok=ev_expect(data.version==2U,"openssl multi version") && ok;
        }
        hpkcs7_enveloped_data_free(&data);
        hpkcs7_recipient_decrypt_options_t options;
        memset(&options,0,sizeof(options));
        options.private_key=&rsa.key;
        ok=ev_expect_plaintext(der,&options,message,message_length,true,"openssl multi rsa") && ok;
        memset(&options,0,sizeof(options));
        options.private_key=&ec.key;
        options.certificate=ec_cert.data();
        options.certificate_length=ec_cert.size();
        options.allow_weak_algorithms=true;
        ok=ev_expect_plaintext(der,&options,message,message_length,true,"openssl multi ec") && ok;
    }
    {
        std::vector<uint8_t> der=ev_bytes(hpkcs7_env_vec_encrypted_data);
        static const uint8_t key[32]={
            0x00,0x11,0x22,0x33,0x44,0x55,0x66,0x77,0x88,0x99,0xAA,0xBB,0xCC,0xDD,0xEE,0xFF,
            0x00,0x11,0x22,0x33,0x44,0x55,0x66,0x77,0x88,0x99,0xAA,0xBB,0xCC,0xDD,0xEE,0xFF
        };
        ok=ev_expect(!der.empty(),"encrypted data vector") && ok;
        ok=ev_check_encrypted_parse_reencode(der,"openssl encrypted data") && ok;
        std::vector<uint8_t> plaintext;
        size_t length=0U;
        hpkcs7_status_t status=hpkcs7_encrypted_data_decrypt(der.data(),der.size(),key,sizeof(key),
                                NULL,0U,&length,NULL);
        ok=ev_expect_status(status,HPKCS7_OK,"openssl encrypted data length") && ok;
        if(status==HPKCS7_OK)
        {
            ok=ev_expect(length==message_length,"openssl encrypted data length eq") && ok;
            plaintext.assign(length,0U);
            size_t actual=length;
            status=hpkcs7_encrypted_data_decrypt(der.data(),der.size(),key,sizeof(key),
                                                 plaintext.data(),plaintext.size(),&actual,NULL);
            ok=ev_expect_status(status,HPKCS7_OK,"openssl encrypted data decrypt") && ok;
            ok=ev_expect((actual==message_length) && (memcmp(plaintext.data(),message,message_length)==0),
                         "openssl encrypted data match") && ok;
        }
        std::vector<uint8_t> bad_plaintext(32U,0xA5U);
        size_t bad_length=0U;
        status=hpkcs7_encrypted_data_decrypt(der.data(),der.size(),key,sizeof(key)-1U,
                                             bad_plaintext.data(),bad_plaintext.size(),&bad_length,NULL);
        ok=ev_expect(status!=HPKCS7_OK,"openssl encrypted data bad key size") && ok;
        ok=ev_expect(ev_buffer_untouched(bad_plaintext,0xA5U),"openssl encrypted data bad untouched") && ok;
        std::vector<uint8_t> der42=ev_bytes(hpkcs7_openssl42_vec_encd);
        ok=ev_expect(!der42.empty(),"openssl42 encrypted data vector") && ok;
        ok=ev_check_encrypted_parse_reencode(der42,"openssl42 encrypted data") && ok;
        std::vector<uint8_t> plaintext42(message_length,0U);
        size_t length42=message_length;
        status=hpkcs7_encrypted_data_decrypt(der42.data(),der42.size(),key,sizeof(key),
                                             plaintext42.data(),plaintext42.size(),&length42,NULL);
        ok=ev_expect_status(status,HPKCS7_OK,"openssl42 encrypted data decrypt") && ok;
        ok=ev_expect((length42==message_length)
                     && (memcmp(plaintext42.data(),message,message_length)==0),
                     "openssl42 encrypted data match") && ok;
    }
    {
        std::vector<uint8_t> der=ev_bytes(hpkcs7_openssl42_vec_env_cbc);
        ok=ev_expect(!der.empty(),"openssl42 env cbc vector") && ok;
        ok=ev_check_enveloped_parse_reencode(der,"openssl42 env cbc") && ok;
        hpkcs7_recipient_decrypt_options_t options;
        memset(&options,0,sizeof(options));
        options.private_key=&rsa.key;
        ok=ev_expect_plaintext(der,&options,message,message_length,true,"openssl42 env cbc decrypt") && ok;
        der=ev_bytes(hpkcs7_openssl42_vec_auth_gcm);
        ok=ev_expect(!der.empty(),"openssl42 auth gcm vector") && ok;
        ok=ev_check_auth_parse_reencode(der,"openssl42 auth gcm") && ok;
        memset(&options,0,sizeof(options));
        options.private_key=&rsa.key;
        ok=ev_expect_plaintext(der,&options,message,message_length,true,"openssl42 auth gcm decrypt") && ok;
    }
    return ok;
}

static bool ev_test_ciphers_and_attributes(void)
{
    bool ok=true;
    ev_rsa_material rsa;
    ok=ev_expect(rsa.init(),"cipher key material") && ok;
    if(!ok)
    {
        return false;
    }
    std::vector<uint8_t> rsa_cert=ev_bytes(hpkcs7_env_vec_rsa_cert);
    static const uint8_t message[]="hello cms world";
    size_t message_length=sizeof(message)-1U;
    for(int cipher_index=(int)HPKCS7_CONTENT_CIPHER_AES128_CBC;
            cipher_index<=(int)HPKCS7_CONTENT_CIPHER_CHACHA20_POLY1305; cipher_index++)
    {
        hpkcs7_recipient_encrypt_params_t recipient;
        memset(&recipient,0,sizeof(recipient));
        recipient.type=HPKCS7_RECIPIENT_INFO_KEY_TRANS;
        recipient.certificate=rsa_cert.data();
        recipient.certificate_length=rsa_cert.size();
        hpkcs7_enveloped_encrypt_params_t params;
        memset(&params,0,sizeof(params));
        params.cipher=(hpkcs7_content_cipher_t)cipher_index;
        params.content=message;
        params.content_length=message_length;
        params.recipients=&recipient;
        params.recipient_count=1U;
        std::vector<uint8_t> der;
        char name[64]={0};
        snprintf(name,sizeof(name),"cipher %d encrypt",cipher_index);
        hpkcs7_status_t status=ev_encrypt_to_vector(&params,der,NULL);
        ok=ev_expect_status(status,HPKCS7_OK,name) && ok;
        if(status==HPKCS7_OK)
        {
            snprintf(name,sizeof(name),"cipher %d parse",cipher_index);
            if(params.cipher>=HPKCS7_CONTENT_CIPHER_AES128_GCM)
            {
                ok=ev_check_auth_parse_reencode(der,name) && ok;
            }
            else
            {
                ok=ev_check_enveloped_parse_reencode(der,name) && ok;
            }
            hpkcs7_recipient_decrypt_options_t options;
            memset(&options,0,sizeof(options));
            options.private_key=&rsa.key;
            snprintf(name,sizeof(name),"cipher %d decrypt",cipher_index);
            ok=ev_expect_plaintext(der,&options,message,message_length,true,name) && ok;
            std::vector<uint8_t> plaintext;
            status=ev_decrypt_to_vector(der,&options,plaintext,NULL);
            ok=ev_expect(status==HPKCS7_OK,"cipher decrypt vector") && ok;
            if(status==HPKCS7_OK)
            {
                ok=ev_expect((plaintext.size()==message_length)
                             && (memcmp(plaintext.data(),message,message_length)==0),
                             "cipher decrypt vector match") && ok;
            }
        }
    }
    {
        static const uint8_t fixed_iv[16]={
            0x10,0x11,0x12,0x13,0x14,0x15,0x16,0x17,0x18,0x19,0x1A,0x1B,0x1C,0x1D,0x1E,0x1F
        };
        hpkcs7_recipient_encrypt_params_t recipient;
        memset(&recipient,0,sizeof(recipient));
        recipient.type=HPKCS7_RECIPIENT_INFO_KEY_TRANS;
        recipient.certificate=rsa_cert.data();
        recipient.certificate_length=rsa_cert.size();
        hpkcs7_enveloped_encrypt_params_t params;
        memset(&params,0,sizeof(params));
        params.cipher=HPKCS7_CONTENT_CIPHER_AES192_CBC;
        params.iv=fixed_iv;
        params.iv_length=sizeof(fixed_iv);
        params.content=message;
        params.content_length=message_length;
        params.recipients=&recipient;
        params.recipient_count=1U;
        std::vector<uint8_t> der;
        hpkcs7_status_t status=ev_encrypt_to_vector(&params,der,NULL);
        ok=ev_expect_status(status,HPKCS7_OK,"cbc fixed iv encrypt") && ok;
        if(status==HPKCS7_OK)
        {
            hpkcs7_recipient_decrypt_options_t options;
            memset(&options,0,sizeof(options));
            options.private_key=&rsa.key;
            ok=ev_expect_plaintext(der,&options,message,message_length,true,"cbc fixed iv decrypt") && ok;
        }
    }
    {
        static const uint8_t nonce[12]={
            0x20,0x21,0x22,0x23,0x24,0x25,0x26,0x27,0x28,0x29,0x2A,0x2B
        };
        hpkcs7_recipient_encrypt_params_t recipient;
        memset(&recipient,0,sizeof(recipient));
        recipient.type=HPKCS7_RECIPIENT_INFO_KEY_TRANS;
        recipient.certificate=rsa_cert.data();
        recipient.certificate_length=rsa_cert.size();
        hpkcs7_enveloped_encrypt_params_t params;
        memset(&params,0,sizeof(params));
        params.cipher=HPKCS7_CONTENT_CIPHER_AES256_GCM;
        params.iv=nonce;
        params.iv_length=sizeof(nonce);
        params.tag_length=12U;
        params.content=message;
        params.content_length=message_length;
        params.recipients=&recipient;
        params.recipient_count=1U;
        std::vector<uint8_t> der;
        hpkcs7_status_t status=ev_encrypt_to_vector(&params,der,NULL);
        ok=ev_expect_status(status,HPKCS7_OK,"gcm fixed nonce encrypt") && ok;
        if(status==HPKCS7_OK)
        {
            hpkcs7_recipient_decrypt_options_t options;
            memset(&options,0,sizeof(options));
            options.private_key=&rsa.key;
            ok=ev_expect_plaintext(der,&options,message,message_length,true,"gcm fixed nonce decrypt") && ok;
        }
        params.cipher=HPKCS7_CONTENT_CIPHER_AES128_CCM;
        params.tag_length=8U;
        status=ev_encrypt_to_vector(&params,der,NULL);
        ok=ev_expect_status(status,HPKCS7_OK,"ccm fixed nonce encrypt") && ok;
        if(status==HPKCS7_OK)
        {
            hpkcs7_recipient_decrypt_options_t options;
            memset(&options,0,sizeof(options));
            options.private_key=&rsa.key;
            ok=ev_expect_plaintext(der,&options,message,message_length,true,"ccm fixed nonce decrypt") && ok;
        }
        params.cipher=HPKCS7_CONTENT_CIPHER_CHACHA20_POLY1305;
        params.tag_length=16U;
        status=ev_encrypt_to_vector(&params,der,NULL);
        ok=ev_expect_status(status,HPKCS7_OK,"chacha fixed nonce encrypt") && ok;
        if(status==HPKCS7_OK)
        {
            hpkcs7_recipient_decrypt_options_t options;
            memset(&options,0,sizeof(options));
            options.private_key=&rsa.key;
            ok=ev_expect_plaintext(der,&options,message,message_length,true,"chacha fixed nonce decrypt") && ok;
        }
    }
    {
        hpkcs7_recipient_encrypt_params_t recipient;
        memset(&recipient,0,sizeof(recipient));
        recipient.type=HPKCS7_RECIPIENT_INFO_KEY_TRANS;
        recipient.certificate=rsa_cert.data();
        recipient.certificate_length=rsa_cert.size();
        hpkcs7_enveloped_encrypt_params_t params;
        memset(&params,0,sizeof(params));
        params.cipher=HPKCS7_CONTENT_CIPHER_AES128_CBC;
        params.content=NULL;
        params.content_length=0U;
        params.recipients=&recipient;
        params.recipient_count=1U;
        std::vector<uint8_t> der;
        hpkcs7_status_t status=ev_encrypt_to_vector(&params,der,NULL);
        ok=ev_expect_status(status,HPKCS7_OK,"empty cbc encrypt") && ok;
        if(status==HPKCS7_OK)
        {
            hpkcs7_recipient_decrypt_options_t options;
            memset(&options,0,sizeof(options));
            options.private_key=&rsa.key;
            ok=ev_expect_plaintext(der,&options,NULL,0U,true,"empty cbc decrypt") && ok;
        }
        params.cipher=HPKCS7_CONTENT_CIPHER_AES256_GCM;
        status=ev_encrypt_to_vector(&params,der,NULL);
        ok=ev_expect_status(status,HPKCS7_OK,"empty gcm encrypt") && ok;
        if(status==HPKCS7_OK)
        {
            hpkcs7_recipient_decrypt_options_t options;
            memset(&options,0,sizeof(options));
            options.private_key=&rsa.key;
            ok=ev_expect_plaintext(der,&options,NULL,0U,true,"empty gcm decrypt") && ok;
        }
    }
    {
        hpkcs7_recipient_encrypt_params_t recipient;
        memset(&recipient,0,sizeof(recipient));
        recipient.type=HPKCS7_RECIPIENT_INFO_KEY_TRANS;
        recipient.certificate=rsa_cert.data();
        recipient.certificate_length=rsa_cert.size();
        hpkcs7_enveloped_encrypt_params_t params;
        memset(&params,0,sizeof(params));
        params.cipher=HPKCS7_CONTENT_CIPHER_AES128_CBC;
        params.content=message;
        params.content_length=message_length;
        params.recipients=&recipient;
        params.recipient_count=1U;
        size_t length=0U;
        hpkcs7_status_t status=hpkcs7_enveloped_data_encrypt(&params,NULL,0U,&length,NULL);
        ok=ev_expect_status(status,HPKCS7_OK,"encrypt preflight") && ok;
        std::vector<uint8_t> small_buffer(length>1U?length-1U:0U,0xA5U);
        size_t actual=0U;
        status=hpkcs7_enveloped_data_encrypt(&params,small_buffer.data(),small_buffer.size(),&actual,NULL);
        ok=ev_expect_status(status,HPKCS7_ERROR_BUFFER_TOO_SMALL,"encrypt small buffer") && ok;
        ok=ev_expect(ev_buffer_untouched(small_buffer,0xA5U),"encrypt small untouched") && ok;
        params.cipher=HPKCS7_CONTENT_CIPHER_AES128_GCM;
        params.tag_length=8U;
        std::vector<uint8_t> der;
        status=ev_encrypt_to_vector(&params,der,NULL);
        ok=ev_expect_status(status,HPKCS7_ERROR_INVALID_PARAMETERS,"gcm invalid tag") && ok;
        params.cipher=HPKCS7_CONTENT_CIPHER_AES128_CCM;
        params.tag_length=5U;
        status=ev_encrypt_to_vector(&params,der,NULL);
        ok=ev_expect_status(status,HPKCS7_ERROR_INVALID_PARAMETERS,"ccm invalid tag") && ok;
        params.cipher=HPKCS7_CONTENT_CIPHER_CHACHA20_POLY1305;
        params.tag_length=12U;
        status=ev_encrypt_to_vector(&params,der,NULL);
        ok=ev_expect_status(status,HPKCS7_ERROR_INVALID_PARAMETERS,"chacha invalid tag") && ok;
        params.cipher=HPKCS7_CONTENT_CIPHER_AES128_CBC;
        params.tag_length=16U;
        status=ev_encrypt_to_vector(&params,der,NULL);
        ok=ev_expect_status(status,HPKCS7_ERROR_INVALID_PARAMETERS,"cbc nonzero tag") && ok;
        params.tag_length=0U;
        static const uint8_t short_iv[12]={0};
        params.iv=short_iv;
        params.iv_length=sizeof(short_iv);
        status=ev_encrypt_to_vector(&params,der,NULL);
        ok=ev_expect_status(status,HPKCS7_ERROR_INVALID_PARAMETERS,"cbc invalid iv length") && ok;
        params.cipher=HPKCS7_CONTENT_CIPHER_AES256_GCM;
        static const uint8_t long_iv[16]={0};
        params.iv=long_iv;
        params.iv_length=sizeof(long_iv);
        status=ev_encrypt_to_vector(&params,der,NULL);
        ok=ev_expect_status(status,HPKCS7_ERROR_INVALID_PARAMETERS,"gcm invalid iv length") && ok;
        params.iv=NULL;
        params.iv_length=0U;
        params.content=NULL;
        params.content_length=5U;
        status=ev_encrypt_to_vector(&params,der,NULL);
        ok=ev_expect_status(status,HPKCS7_ERROR_INVALID_ARGUMENT,"encrypt null content") && ok;
    }
    {
        std::vector<uint8_t> attributes_der=ev_bytes("310c300a06032a03043103020101");
        hpkcs7_attributes_t attributes;
        ok=ev_expect_status(hpkcs7_attributes_parse(attributes_der.data(),attributes_der.size(),NULL,&attributes),
                            HPKCS7_OK,"auth attrs parse") && ok;
        hpkcs7_recipient_encrypt_params_t recipient;
        memset(&recipient,0,sizeof(recipient));
        recipient.type=HPKCS7_RECIPIENT_INFO_KEY_TRANS;
        recipient.certificate=rsa_cert.data();
        recipient.certificate_length=rsa_cert.size();
        hpkcs7_enveloped_encrypt_params_t params;
        memset(&params,0,sizeof(params));
        params.cipher=HPKCS7_CONTENT_CIPHER_AES256_GCM;
        params.content=message;
        params.content_length=message_length;
        params.recipients=&recipient;
        params.recipient_count=1U;
        params.auth_attributes=&attributes;
        std::vector<uint8_t> der;
        hpkcs7_status_t status=ev_encrypt_to_vector(&params,der,NULL);
        ok=ev_expect_status(status,HPKCS7_OK,"auth attrs encrypt") && ok;
        if(status==HPKCS7_OK)
        {
            hpkcs7_auth_enveloped_data_t data;
            status=hpkcs7_auth_enveloped_data_parse(der.data(),der.size(),NULL,&data);
            ok=ev_expect_status(status,HPKCS7_OK,"auth attrs parsed") && ok;
            if(status==HPKCS7_OK)
            {
                ok=ev_expect(data.has_auth_attributes && (data.auth_attributes.count==1U),
                             "auth attrs flag") && ok;
                hpkcs7_recipient_decrypt_options_t options;
                memset(&options,0,sizeof(options));
                options.private_key=&rsa.key;
                ok=ev_expect_plaintext(der,&options,message,message_length,true,"auth attrs decrypt") && ok;
                if((data.auth_attributes.count==1U) && (data.auth_attributes.items[0].value_count==1U)
                        && (data.auth_attributes.items[0].value_lengths[0]>0U))
                {
                    data.auth_attributes.items[0].values[0][data.auth_attributes.items[0].value_lengths[0]-1U]^=0x01U;
                    size_t tampered_length=0U;
                    status=hpkcs7_auth_enveloped_data_encode(&data,NULL,0U,&tampered_length,NULL);
                    ok=ev_expect_status(status,HPKCS7_OK,"auth attrs tamper length") && ok;
                    if(status==HPKCS7_OK)
                    {
                        std::vector<uint8_t> tampered(tampered_length,0U);
                        size_t encoded=tampered_length;
                        status=hpkcs7_auth_enveloped_data_encode(&data,tampered.data(),tampered.size(),
                                                                 &encoded,NULL);
                        ok=ev_expect_status(status,HPKCS7_OK,"auth attrs tamper encode") && ok;
                        ok=ev_expect_plaintext(tampered,&options,message,message_length,false,
                                               "auth attrs tamper reject") && ok;
                        ok=ev_check_failed_decrypt_untouched(tampered,&options,
                                                             HPKCS7_ERROR_DECRYPTION_FAILED,
                                                             "auth attrs tamper untouched") && ok;
                    }
                }
            }
            hpkcs7_auth_enveloped_data_free(&data);
        }
        params.cipher=HPKCS7_CONTENT_CIPHER_AES256_CBC;
        status=ev_encrypt_to_vector(&params,der,NULL);
        ok=ev_expect_status(status,HPKCS7_ERROR_INVALID_PARAMETERS,"cbc auth attrs reject") && ok;
        hpkcs7_attributes_free(&attributes);
    }
    return ok;
}

static bool ev_test_key_trans_kek_password(void)
{
    bool ok=true;
    ev_rsa_material rsa;
    ok=ev_expect(rsa.init(),"key trans key material") && ok;
    if(!ok)
    {
        return false;
    }
    std::vector<uint8_t> rsa_cert=ev_bytes(hpkcs7_env_vec_rsa_cert);
    static const uint8_t message[]="hello cms world";
    size_t message_length=sizeof(message)-1U;
    static const uint8_t oaep_label[]="oaep-label";
    struct rsa_case
    {
        hpkcs7_key_encapsulation_t encapsulation;
        hx509_digest_algorithm_t hash;
        hx509_digest_algorithm_t mgf;
        const uint8_t *label;
        size_t label_length;
        const char *name;
    };
    const rsa_case rsa_cases[]=
    {
        {HPKCS7_KEY_ENCAPSULATION_RSA_PKCS1_V1_5,HX509_DIGEST_ALGORITHM_NONE,HX509_DIGEST_ALGORITHM_NONE,NULL,0U,"rsa pkcs1"},
        {HPKCS7_KEY_ENCAPSULATION_RSA_OAEP,HX509_DIGEST_ALGORITHM_SHA256,HX509_DIGEST_ALGORITHM_SHA256,NULL,0U,"rsa oaep sha256"},
        {HPKCS7_KEY_ENCAPSULATION_RSA_OAEP,HX509_DIGEST_ALGORITHM_SHA256,HX509_DIGEST_ALGORITHM_SHA256,oaep_label,sizeof(oaep_label)-1U,"rsa oaep label"},
        {HPKCS7_KEY_ENCAPSULATION_RSA_RSASVE,HX509_DIGEST_ALGORITHM_SHA256,HX509_DIGEST_ALGORITHM_NONE,NULL,0U,"rsa rsasve"}
    };
    for(size_t i=0; i<(sizeof(rsa_cases)/sizeof(rsa_cases[0])); i++)
    {
        hpkcs7_recipient_encrypt_params_t recipient;
        memset(&recipient,0,sizeof(recipient));
        recipient.type=HPKCS7_RECIPIENT_INFO_KEY_TRANS;
        recipient.certificate=rsa_cert.data();
        recipient.certificate_length=rsa_cert.size();
        recipient.key_encapsulation=rsa_cases[i].encapsulation;
        recipient.hash_algorithm=rsa_cases[i].hash;
        recipient.mgf_hash_algorithm=rsa_cases[i].mgf;
        recipient.label=rsa_cases[i].label;
        recipient.label_length=rsa_cases[i].label_length;
        hpkcs7_enveloped_encrypt_params_t params;
        memset(&params,0,sizeof(params));
        params.cipher=HPKCS7_CONTENT_CIPHER_AES256_CBC;
        params.content=message;
        params.content_length=message_length;
        params.recipients=&recipient;
        params.recipient_count=1U;
        std::vector<uint8_t> der;
        hpkcs7_status_t status=ev_encrypt_to_vector(&params,der,NULL);
        ok=ev_expect_status(status,HPKCS7_OK,rsa_cases[i].name) && ok;
        if(status==HPKCS7_OK)
        {
            hpkcs7_enveloped_data_t data;
            status=hpkcs7_enveloped_data_parse(der.data(),der.size(),NULL,&data);
            ok=ev_expect_status(status,HPKCS7_OK,rsa_cases[i].name) && ok;
            if(status==HPKCS7_OK)
            {
                ok=ev_expect((data.recipient_infos.count==1U)
                             && (data.recipient_infos.items[0].type==HPKCS7_RECIPIENT_INFO_KEY_TRANS),
                             rsa_cases[i].name) && ok;
                hpkcs7_enveloped_data_free(&data);
            }
            hpkcs7_recipient_decrypt_options_t options;
            memset(&options,0,sizeof(options));
            options.private_key=&rsa.key;
            ok=ev_expect_plaintext(der,&options,message,message_length,true,rsa_cases[i].name) && ok;
        }
    }
    {
        hpkcs7_recipient_encrypt_params_t recipient;
        memset(&recipient,0,sizeof(recipient));
        recipient.type=HPKCS7_RECIPIENT_INFO_KEY_TRANS;
        recipient.certificate=rsa_cert.data();
        recipient.certificate_length=rsa_cert.size();
        recipient.key_encapsulation=HPKCS7_KEY_ENCAPSULATION_RSA_OAEP;
        recipient.hash_algorithm=HX509_DIGEST_ALGORITHM_SHA1;
        recipient.mgf_hash_algorithm=HX509_DIGEST_ALGORITHM_SHA1;
        hpkcs7_enveloped_encrypt_params_t params;
        memset(&params,0,sizeof(params));
        params.cipher=HPKCS7_CONTENT_CIPHER_AES256_CBC;
        params.content=message;
        params.content_length=message_length;
        params.recipients=&recipient;
        params.recipient_count=1U;
        std::vector<uint8_t> der;
        hpkcs7_status_t status=ev_encrypt_to_vector(&params,der,NULL);
        ok=ev_expect_status(status,HPKCS7_ERROR_WEAK_ALGORITHM,"oaep sha1 weak reject") && ok;
        params.allow_weak_algorithms=true;
        status=ev_encrypt_to_vector(&params,der,NULL);
        ok=ev_expect_status(status,HPKCS7_OK,"oaep sha1 weak allow encrypt") && ok;
        if(status==HPKCS7_OK)
        {
            hpkcs7_recipient_decrypt_options_t options;
            memset(&options,0,sizeof(options));
            options.private_key=&rsa.key;
            ok=ev_expect_plaintext(der,&options,message,message_length,false,
                                   "oaep sha1 weak reject decrypt") && ok;
            options.allow_weak_algorithms=true;
            ok=ev_expect_plaintext(der,&options,message,message_length,true,
                                   "oaep sha1 allow decrypt") && ok;
        }
    }
    {
        hpkcs7_recipient_encrypt_params_t recipient;
        memset(&recipient,0,sizeof(recipient));
        recipient.type=HPKCS7_RECIPIENT_INFO_KEY_TRANS;
        recipient.certificate=rsa_cert.data();
        recipient.certificate_length=rsa_cert.size();
        recipient.use_subject_key_identifier=true;
        hpkcs7_enveloped_encrypt_params_t params;
        memset(&params,0,sizeof(params));
        params.cipher=HPKCS7_CONTENT_CIPHER_AES128_CBC;
        params.content=message;
        params.content_length=message_length;
        params.recipients=&recipient;
        params.recipient_count=1U;
        std::vector<uint8_t> der;
        hpkcs7_status_t status=ev_encrypt_to_vector(&params,der,NULL);
        ok=ev_expect_status(status,HPKCS7_OK,"ski recipient encrypt") && ok;
        if(status==HPKCS7_OK)
        {
            hpkcs7_enveloped_data_t data;
            status=hpkcs7_enveloped_data_parse(der.data(),der.size(),NULL,&data);
            ok=ev_expect_status(status,HPKCS7_OK,"ski recipient parse") && ok;
            if(status==HPKCS7_OK)
            {
                ok=ev_expect((data.recipient_infos.count==1U)
                             && (data.recipient_infos.items[0].content.key_trans.rid.type
                                 ==HPKCS7_RECIPIENT_IDENTIFIER_SUBJECT_KEY_IDENTIFIER),
                             "ski recipient type") && ok;
                hpkcs7_enveloped_data_free(&data);
            }
            hpkcs7_recipient_decrypt_options_t options;
            memset(&options,0,sizeof(options));
            options.private_key=&rsa.key;
            options.certificate=rsa_cert.data();
            options.certificate_length=rsa_cert.size();
            ok=ev_expect_plaintext(der,&options,message,message_length,true,"ski recipient decrypt") && ok;
        }
    }
    {
        static const uint8_t kek[32]={
            0x01,0x02,0x03,0x04,0x05,0x06,0x07,0x08,0x09,0x0A,0x0B,0x0C,0x0D,0x0E,0x0F,0x10,
            0x11,0x12,0x13,0x14,0x15,0x16,0x17,0x18,0x19,0x1A,0x1B,0x1C,0x1D,0x1E,0x1F,0x20
        };
        static const uint8_t key_id[4]={0x11,0x22,0x33,0x44};
        hpkcs7_recipient_encrypt_params_t recipient;
        memset(&recipient,0,sizeof(recipient));
        recipient.type=HPKCS7_RECIPIENT_INFO_KEK;
        recipient.kek=kek;
        recipient.kek_length=sizeof(kek);
        recipient.key_identifier=key_id;
        recipient.key_identifier_length=sizeof(key_id);
        recipient.key_wrap_algorithm=HPKCS7_KEY_WRAP_AES256;
        hpkcs7_enveloped_encrypt_params_t params;
        memset(&params,0,sizeof(params));
        params.cipher=HPKCS7_CONTENT_CIPHER_AES256_CBC;
        params.content=message;
        params.content_length=message_length;
        params.recipients=&recipient;
        params.recipient_count=1U;
        std::vector<uint8_t> der;
        hpkcs7_status_t status=ev_encrypt_to_vector(&params,der,NULL);
        ok=ev_expect_status(status,HPKCS7_OK,"kek encrypt") && ok;
        if(status==HPKCS7_OK)
        {
            hpkcs7_enveloped_data_t data;
            status=hpkcs7_enveloped_data_parse(der.data(),der.size(),NULL,&data);
            ok=ev_expect_status(status,HPKCS7_OK,"kek parse") && ok;
            if(status==HPKCS7_OK)
            {
                ok=ev_expect((data.recipient_infos.count==1U)
                             && (data.recipient_infos.items[0].type==HPKCS7_RECIPIENT_INFO_KEK)
                             && (data.recipient_infos.items[0].content.kek.version==4U),
                             "kek recipient fields") && ok;
                hpkcs7_enveloped_data_free(&data);
            }
            hpkcs7_recipient_decrypt_options_t options;
            memset(&options,0,sizeof(options));
            options.kek=kek;
            options.kek_length=sizeof(kek);
            options.key_identifier=key_id;
            options.key_identifier_length=sizeof(key_id);
            ok=ev_expect_plaintext(der,&options,message,message_length,true,"kek decrypt") && ok;
            static const uint8_t bad_kek[32]={0};
            options.kek=bad_kek;
            ok=ev_expect_plaintext(der,&options,message,message_length,false,"kek wrong key") && ok;
        }
    }
    {
        static const uint8_t password[]="secret-password";
        static const uint8_t salt[8]={0x01,0x02,0x03,0x04,0x05,0x06,0x07,0x08};
        hpkcs7_recipient_encrypt_params_t recipient;
        memset(&recipient,0,sizeof(recipient));
        recipient.type=HPKCS7_RECIPIENT_INFO_PASSWORD;
        recipient.password=password;
        recipient.password_length=sizeof(password)-1U;
        recipient.hash_algorithm=HX509_DIGEST_ALGORITHM_SHA256;
        recipient.kdf_iterations=1000U;
        recipient.salt=salt;
        recipient.salt_length=sizeof(salt);
        recipient.key_encryption_cipher=HPKCS7_CONTENT_CIPHER_AES256_CBC;
        hpkcs7_enveloped_encrypt_params_t params;
        memset(&params,0,sizeof(params));
        params.cipher=HPKCS7_CONTENT_CIPHER_AES256_CBC;
        params.content=message;
        params.content_length=message_length;
        params.recipients=&recipient;
        params.recipient_count=1U;
        std::vector<uint8_t> der;
        hpkcs7_status_t status=ev_encrypt_to_vector(&params,der,NULL);
        ok=ev_expect_status(status,HPKCS7_OK,"password encrypt") && ok;
        if(status==HPKCS7_OK)
        {
            hpkcs7_enveloped_data_t data;
            status=hpkcs7_enveloped_data_parse(der.data(),der.size(),NULL,&data);
            ok=ev_expect_status(status,HPKCS7_OK,"password parse") && ok;
            if(status==HPKCS7_OK)
            {
                ok=ev_expect((data.recipient_infos.count==1U)
                             && (data.recipient_infos.items[0].type==HPKCS7_RECIPIENT_INFO_PASSWORD)
                             && (data.recipient_infos.items[0].content.password.version==0U)
                             && data.recipient_infos.items[0].content.password.has_key_derivation_algorithm,
                             "password recipient fields") && ok;
                hpkcs7_enveloped_data_free(&data);
            }
            hpkcs7_recipient_decrypt_options_t options;
            memset(&options,0,sizeof(options));
            options.password=password;
            options.password_length=sizeof(password)-1U;
            ok=ev_expect_plaintext(der,&options,message,message_length,true,"password decrypt") && ok;
            static const uint8_t bad_password[]="wrong-password";
            options.password=bad_password;
            options.password_length=sizeof(bad_password)-1U;
            ok=ev_expect_plaintext(der,&options,message,message_length,false,"password wrong") && ok;
            hpkcs7_recipient_decrypt_options_t empty_options;
            memset(&empty_options,0,sizeof(empty_options));
            ok=ev_expect_plaintext(der,&empty_options,message,message_length,false,"password missing") && ok;
        }
    }
    {
        static const uint8_t password[]="secret-password";
        hpkcs7_recipient_encrypt_params_t recipient;
        memset(&recipient,0,sizeof(recipient));
        recipient.type=HPKCS7_RECIPIENT_INFO_PASSWORD;
        recipient.password=password;
        recipient.password_length=sizeof(password)-1U;
        recipient.hash_algorithm=HX509_DIGEST_ALGORITHM_SHA1;
        recipient.kdf_iterations=1000U;
        hpkcs7_enveloped_encrypt_params_t params;
        memset(&params,0,sizeof(params));
        params.cipher=HPKCS7_CONTENT_CIPHER_AES128_CBC;
        params.content=message;
        params.content_length=message_length;
        params.recipients=&recipient;
        params.recipient_count=1U;
        std::vector<uint8_t> der;
        hpkcs7_status_t status=ev_encrypt_to_vector(&params,der,NULL);
        ok=ev_expect_status(status,HPKCS7_ERROR_WEAK_ALGORITHM,"password sha1 weak reject") && ok;
        params.allow_weak_algorithms=true;
        status=ev_encrypt_to_vector(&params,der,NULL);
        ok=ev_expect_status(status,HPKCS7_OK,"password sha1 allow encrypt") && ok;
        if(status==HPKCS7_OK)
        {
            hpkcs7_recipient_decrypt_options_t options;
            memset(&options,0,sizeof(options));
            options.password=password;
            options.password_length=sizeof(password)-1U;
            ok=ev_expect_plaintext(der,&options,message,message_length,false,
                                   "password sha1 weak reject decrypt") && ok;
            options.allow_weak_algorithms=true;
            ok=ev_expect_plaintext(der,&options,message,message_length,true,
                                   "password sha1 allow decrypt") && ok;
        }
    }
    return ok;
}

static bool ev_test_key_agreement_algorithms(void)
{
    bool ok=true;
    ev_ec_material ec;
    ok=ev_expect(ec.init(),"agreement key material") && ok;
    if(!ok)
    {
        return false;
    }
    std::vector<uint8_t> ec_cert=ev_bytes(hpkcs7_env_vec_ec_cert);
    static const uint8_t message[]="hello cms world";
    size_t message_length=sizeof(message)-1U;
    {
        hpkcs7_recipient_encrypt_params_t recipient;
        memset(&recipient,0,sizeof(recipient));
        recipient.type=HPKCS7_RECIPIENT_INFO_KEY_AGREE;
        recipient.certificate=ec_cert.data();
        recipient.certificate_length=ec_cert.size();
        recipient.hash_algorithm=HX509_DIGEST_ALGORITHM_SHA256;
        hpkcs7_enveloped_encrypt_params_t params;
        memset(&params,0,sizeof(params));
        params.cipher=HPKCS7_CONTENT_CIPHER_AES256_CBC;
        params.content=message;
        params.content_length=message_length;
        params.recipients=&recipient;
        params.recipient_count=1U;
        std::vector<uint8_t> der;
        hpkcs7_status_t status=ev_encrypt_to_vector(&params,der,NULL);
        ok=ev_expect_status(status,HPKCS7_OK,"ecdh encrypt") && ok;
        if(status==HPKCS7_OK)
        {
            ok=ev_check_enveloped_parse_reencode(der,"ecdh parse") && ok;
            hpkcs7_recipient_decrypt_options_t options;
            memset(&options,0,sizeof(options));
            options.private_key=&ec.key;
            options.certificate=ec_cert.data();
            options.certificate_length=ec_cert.size();
            options.agreement_algorithm=HPKCS7_KEY_AGREEMENT_ECDH;
            ok=ev_expect_plaintext(der,&options,message,message_length,true,"ecdh decrypt") && ok;
            options.agreement_algorithm=HPKCS7_KEY_AGREEMENT_X25519;
            ok=ev_expect_plaintext(der,&options,message,message_length,false,"ecdh wrong hint") && ok;
        }
        recipient.use_hkdf=true;
        params.cipher=HPKCS7_CONTENT_CIPHER_AES256_GCM;
        status=ev_encrypt_to_vector(&params,der,NULL);
        ok=ev_expect_status(status,HPKCS7_OK,"ecdh hkdf encrypt") && ok;
        if(status==HPKCS7_OK)
        {
            hpkcs7_recipient_decrypt_options_t options;
            memset(&options,0,sizeof(options));
            options.private_key=&ec.key;
            options.certificate=ec_cert.data();
            options.certificate_length=ec_cert.size();
            ok=ev_expect_plaintext(der,&options,message,message_length,true,"ecdh hkdf decrypt") && ok;
        }
        recipient.use_hkdf=false;
        recipient.hash_algorithm=HX509_DIGEST_ALGORITHM_SHA1;
        params.cipher=HPKCS7_CONTENT_CIPHER_AES128_CBC;
        params.allow_weak_algorithms=false;
        status=ev_encrypt_to_vector(&params,der,NULL);
        ok=ev_expect_status(status,HPKCS7_ERROR_WEAK_ALGORITHM,"ecdh sha1 weak reject") && ok;
        params.allow_weak_algorithms=true;
        status=ev_encrypt_to_vector(&params,der,NULL);
        ok=ev_expect_status(status,HPKCS7_OK,"ecdh sha1 allow encrypt") && ok;
        if(status==HPKCS7_OK)
        {
            hpkcs7_recipient_decrypt_options_t options;
            memset(&options,0,sizeof(options));
            options.private_key=&ec.key;
            options.certificate=ec_cert.data();
            options.certificate_length=ec_cert.size();
            ok=ev_expect_plaintext(der,&options,message,message_length,false,
                                   "ecdh sha1 weak reject decrypt") && ok;
            options.allow_weak_algorithms=true;
            ok=ev_expect_plaintext(der,&options,message,message_length,true,
                                   "ecdh sha1 allow decrypt") && ok;
        }
    }
    {
        hpkcs7_recipient_encrypt_params_t recipient;
        memset(&recipient,0,sizeof(recipient));
        recipient.type=HPKCS7_RECIPIENT_INFO_KEY_AGREE;
        recipient.certificate=ec_cert.data();
        recipient.certificate_length=ec_cert.size();
        recipient.agreement_algorithm=HPKCS7_KEY_AGREEMENT_HPKE;
        recipient.hash_algorithm=HX509_DIGEST_ALGORITHM_SHA256;
        hpkcs7_enveloped_encrypt_params_t params;
        memset(&params,0,sizeof(params));
        params.cipher=HPKCS7_CONTENT_CIPHER_AES256_GCM;
        params.content=message;
        params.content_length=message_length;
        params.recipients=&recipient;
        params.recipient_count=1U;
        std::vector<uint8_t> der;
        hpkcs7_status_t status=ev_encrypt_to_vector(&params,der,NULL);
        ok=ev_expect_status(status,HPKCS7_OK,"hpke p256 encrypt") && ok;
        if(status==HPKCS7_OK)
        {
            hpkcs7_recipient_decrypt_options_t options;
            memset(&options,0,sizeof(options));
            options.private_key=&ec.key;
            options.certificate=ec_cert.data();
            options.certificate_length=ec_cert.size();
            options.agreement_algorithm=HPKCS7_KEY_AGREEMENT_HPKE;
            ok=ev_expect_plaintext(der,&options,message,message_length,true,"hpke p256 decrypt") && ok;
        }
        recipient.agreement_algorithm=HPKCS7_KEY_AGREEMENT_KEM;
        params.cipher=HPKCS7_CONTENT_CIPHER_AES256_CBC;
        status=ev_encrypt_to_vector(&params,der,NULL);
        ok=ev_expect_status(status,HPKCS7_OK,"kem p256 encrypt") && ok;
        if(status==HPKCS7_OK)
        {
            hpkcs7_recipient_decrypt_options_t options;
            memset(&options,0,sizeof(options));
            options.private_key=&ec.key;
            options.certificate=ec_cert.data();
            options.certificate_length=ec_cert.size();
            options.agreement_algorithm=HPKCS7_KEY_AGREEMENT_KEM;
            ok=ev_expect_plaintext(der,&options,message,message_length,true,"kem p256 decrypt") && ok;
        }
    }
    {
        std::vector<uint8_t> issuer_name=ev_der_tlv(0x30,
                ev_der_tlv(0x31,ev_der_tlv(0x30,ev_der_cat(ev_bytes("0603550403"),
                           ev_der_tlv(0x0C,std::vector<uint8_t>{(uint8_t)'x'})))));
        static const uint8_t serial_number[]={0x02,0x01,0x01};
        hpkcs7_recipient_identifier_t identifier;
        hpkcs7_recipient_identifier_init(&identifier);
        identifier.type=HPKCS7_RECIPIENT_IDENTIFIER_ISSUER_AND_SERIAL;
        identifier.issuer=issuer_name.data();
        identifier.issuer_length=issuer_name.size();
        identifier.serial_number=(uint8_t *)serial_number;
        identifier.serial_number_length=sizeof(serial_number);
        auto run_raw=[&](bool use_x448,hpkcs7_key_agreement_algorithm_t algorithm,
                         hpkcs7_content_cipher_t cipher,const char *name)->bool
        {
            bool local_ok=true;
            uint8_t public_key[56]={0};
            uint8_t private_key[56]={0};
            size_t key_length=use_x448?HX448_BYTES:HX25519_BYTES;
            bool keygen_ok=use_x448?hx448_kem_keygen(public_key,private_key)
                                    :hx25519_kem_keygen(public_key,private_key);
            local_ok=ev_expect(keygen_ok,name) && local_ok;
            if(!keygen_ok)
            {
                return false;
            }
            std::vector<uint8_t> oid_tlv=use_x448?ev_bytes("06032b656f"):ev_bytes("06032b656e");
            std::vector<uint8_t> algorithm_tlv=ev_der_tlv(0x30,oid_tlv);
            std::vector<uint8_t> bit_string(public_key,public_key+key_length);
            bit_string.insert(bit_string.begin(),0U);
            std::vector<uint8_t> spki=ev_der_tlv(0x30,
                    ev_der_cat(algorithm_tlv,ev_der_tlv(0x03,bit_string)));
            hpkcs7_recipient_encrypt_params_t recipient;
            memset(&recipient,0,sizeof(recipient));
            recipient.type=HPKCS7_RECIPIENT_INFO_KEY_AGREE;
            recipient.subject_public_key_info=spki.data();
            recipient.subject_public_key_info_length=spki.size();
            recipient.recipient_identifier=&identifier;
            recipient.agreement_algorithm=algorithm;
            recipient.hash_algorithm=HX509_DIGEST_ALGORITHM_SHA256;
            hpkcs7_enveloped_encrypt_params_t params;
            memset(&params,0,sizeof(params));
            params.cipher=cipher;
            params.content=message;
            params.content_length=message_length;
            params.recipients=&recipient;
            params.recipient_count=1U;
            std::vector<uint8_t> der;
            hpkcs7_status_t status=ev_encrypt_to_vector(&params,der,NULL);
            local_ok=ev_expect_status(status,HPKCS7_OK,name) && local_ok;
            if(status==HPKCS7_OK)
            {
                hpkcs7_recipient_decrypt_options_t options;
                memset(&options,0,sizeof(options));
                options.raw_private_key=private_key;
                options.raw_private_key_length=key_length;
                options.agreement_algorithm=algorithm;
                local_ok=ev_expect_plaintext(der,&options,message,message_length,true,name) && local_ok;
            }
            return local_ok;
        };
        ok=run_raw(false,HPKCS7_KEY_AGREEMENT_X25519,HPKCS7_CONTENT_CIPHER_AES256_GCM,
                   "x25519 encrypt decrypt") && ok;
        ok=run_raw(true,HPKCS7_KEY_AGREEMENT_X448,HPKCS7_CONTENT_CIPHER_AES256_CBC,
                   "x448 encrypt decrypt") && ok;
        ok=run_raw(false,HPKCS7_KEY_AGREEMENT_HPKE,HPKCS7_CONTENT_CIPHER_AES256_GCM,
                   "hpke x25519 encrypt decrypt") && ok;
        ok=run_raw(false,HPKCS7_KEY_AGREEMENT_KEM,HPKCS7_CONTENT_CIPHER_AES256_CBC,
                   "kem x25519 encrypt decrypt") && ok;
        {
            uint8_t public_key[HX25519_BYTES]={0};
            uint8_t private_key[HX25519_BYTES]={0};
            ok=ev_expect(hx25519_kem_keygen(public_key,private_key),"x25519 wrong hint keygen") && ok;
            std::vector<uint8_t> spki=ev_der_tlv(0x30,
                    ev_der_cat(ev_bytes("300506032b656e"),
                               ev_der_tlv(0x03,ev_der_cat(std::vector<uint8_t>{0},
                                          std::vector<uint8_t>(public_key,public_key+HX25519_BYTES)))));
            hpkcs7_recipient_encrypt_params_t recipient;
            memset(&recipient,0,sizeof(recipient));
            recipient.type=HPKCS7_RECIPIENT_INFO_KEY_AGREE;
            recipient.subject_public_key_info=spki.data();
            recipient.subject_public_key_info_length=spki.size();
            recipient.recipient_identifier=&identifier;
            recipient.agreement_algorithm=HPKCS7_KEY_AGREEMENT_ECDH;
            recipient.hash_algorithm=HX509_DIGEST_ALGORITHM_SHA256;
            hpkcs7_enveloped_encrypt_params_t params;
            memset(&params,0,sizeof(params));
            params.cipher=HPKCS7_CONTENT_CIPHER_AES128_CBC;
            params.content=message;
            params.content_length=message_length;
            params.recipients=&recipient;
            params.recipient_count=1U;
            std::vector<uint8_t> der;
            hpkcs7_status_t status=ev_encrypt_to_vector(&params,der,NULL);
            ok=ev_expect_status(status,HPKCS7_ERROR_INVALID_PARAMETERS,"x25519 wrong hint reject") && ok;
        }
        hpkcs7_recipient_identifier_init(&identifier);
    }
    {
        hdh_params_t dh_params;
        hdh_key_t dh_key;
        memset(&dh_params,0,sizeof(dh_params));
        memset(&dh_key,0,sizeof(dh_key));
        bool dh_ok=hdh_get_group_params(HDH_GROUP_FFDHE2048,&dh_params) && hdh_keygen(&dh_params,&dh_key);
        ok=ev_expect(dh_ok,"dh keygen") && ok;
        if(dh_ok)
        {
            std::vector<uint8_t> y_bytes(dh_key.y,dh_key.y+dh_key.y_length);
            size_t offset=0U;
            while((offset+1U<y_bytes.size()) && (y_bytes[offset]==0U))
            {
                offset++;
            }
            std::vector<uint8_t> y_content(y_bytes.begin()+(std::ptrdiff_t)offset,y_bytes.end());
            if((y_content.empty()) || ((y_content[0]&0x80U)!=0U))
            {
                y_content.insert(y_content.begin(),0U);
            }
            std::vector<uint8_t> y_integer=ev_der_tlv(0x02,y_content);
            std::vector<uint8_t> bit_string=y_integer;
            bit_string.insert(bit_string.begin(),0U);
            std::vector<uint8_t> spki=ev_der_tlv(0x30,
                    ev_der_cat(ev_der_tlv(0x30,ev_bytes("06072a8648ce3e0201")),
                               ev_der_tlv(0x03,bit_string)));
            std::vector<uint8_t> issuer_name=ev_der_tlv(0x30,
                    ev_der_tlv(0x31,ev_der_tlv(0x30,ev_der_cat(ev_bytes("0603550403"),
                               ev_der_tlv(0x0C,std::vector<uint8_t>{(uint8_t)'x'})))));
            static const uint8_t serial_number[]={0x02,0x01,0x01};
            hpkcs7_recipient_identifier_t identifier;
            hpkcs7_recipient_identifier_init(&identifier);
            identifier.type=HPKCS7_RECIPIENT_IDENTIFIER_ISSUER_AND_SERIAL;
            identifier.issuer=issuer_name.data();
            identifier.issuer_length=issuer_name.size();
            identifier.serial_number=(uint8_t *)serial_number;
            identifier.serial_number_length=sizeof(serial_number);
            hpkcs7_recipient_encrypt_params_t recipient;
            memset(&recipient,0,sizeof(recipient));
            recipient.type=HPKCS7_RECIPIENT_INFO_KEY_AGREE;
            recipient.subject_public_key_info=spki.data();
            recipient.subject_public_key_info_length=spki.size();
            recipient.recipient_identifier=&identifier;
            recipient.dh_group=HDH_GROUP_FFDHE2048;
            recipient.hash_algorithm=HX509_DIGEST_ALGORITHM_SHA256;
            hpkcs7_enveloped_encrypt_params_t params;
            memset(&params,0,sizeof(params));
            params.cipher=HPKCS7_CONTENT_CIPHER_AES256_CBC;
            params.content=message;
            params.content_length=message_length;
            params.recipients=&recipient;
            params.recipient_count=1U;
            std::vector<uint8_t> der;
            hpkcs7_status_t status=ev_encrypt_to_vector(&params,der,NULL);
            ok=ev_expect_status(status,HPKCS7_ERROR_WEAK_ALGORITHM,"dh weak reject") && ok;
            params.allow_weak_algorithms=true;
            status=ev_encrypt_to_vector(&params,der,NULL);
            ok=ev_expect_status(status,HPKCS7_OK,"dh encrypt") && ok;
            if(status==HPKCS7_OK)
            {
                hpkcs7_recipient_decrypt_options_t options;
                memset(&options,0,sizeof(options));
                options.raw_private_key=dh_key.x;
                options.raw_private_key_length=dh_key.x_length;
                options.dh_group=HDH_GROUP_FFDHE2048;
                options.allow_weak_algorithms=true;
                ok=ev_expect_plaintext(der,&options,message,message_length,true,"dh decrypt") && ok;
            }
        hpkcs7_recipient_identifier_init(&identifier);
        }
    }
    {
        std::vector<uint8_t> sm2_cert=ev_bytes(hpkcs7_vec_sm2_cert);
        std::vector<uint8_t> sm2_private=ev_bytes(hpkcs7_vec_sm2_priv);
        hx509_private_key_t sm2_key;
        memset(&sm2_key,0,sizeof(sm2_key));
        sm2_key.sm2_private_key=sm2_private.data();
        sm2_key.sm2_private_key_length=sm2_private.size();
        hpkcs7_recipient_encrypt_params_t recipient;
        memset(&recipient,0,sizeof(recipient));
        recipient.type=HPKCS7_RECIPIENT_INFO_KEY_AGREE;
        recipient.certificate=sm2_cert.data();
        recipient.certificate_length=sm2_cert.size();
        recipient.hash_algorithm=HX509_DIGEST_ALGORITHM_SHA256;
        hpkcs7_enveloped_encrypt_params_t params;
        memset(&params,0,sizeof(params));
        params.cipher=HPKCS7_CONTENT_CIPHER_AES256_GCM;
        params.content=message;
        params.content_length=message_length;
        params.recipients=&recipient;
        params.recipient_count=1U;
        std::vector<uint8_t> der;
        hpkcs7_status_t status=ev_encrypt_to_vector(&params,der,NULL);
        ok=ev_expect_status(status,HPKCS7_OK,"sm2 encrypt") && ok;
        if(status==HPKCS7_OK)
        {
            hpkcs7_recipient_decrypt_options_t options;
            memset(&options,0,sizeof(options));
            options.private_key=&sm2_key;
            ok=ev_expect_plaintext(der,&options,message,message_length,true,"sm2 decrypt") && ok;
        }
    }
    {
        std::vector<uint8_t> gost_cert=ev_bytes(hpkcs7_vec_gost256_cert);
        std::vector<uint8_t> gost_private=ev_bytes(hpkcs7_vec_gost256_priv);
        hx509_private_key_t gost_key;
        memset(&gost_key,0,sizeof(gost_key));
        gost_key.gost_curve=HGOST_CURVE_GC256B;
        gost_key.gost_private_key=gost_private.data();
        gost_key.gost_private_key_length=gost_private.size();
        hpkcs7_recipient_encrypt_params_t recipient;
        memset(&recipient,0,sizeof(recipient));
        recipient.type=HPKCS7_RECIPIENT_INFO_KEY_AGREE;
        recipient.certificate=gost_cert.data();
        recipient.certificate_length=gost_cert.size();
        recipient.hash_algorithm=HX509_DIGEST_ALGORITHM_SHA256;
        hpkcs7_enveloped_encrypt_params_t params;
        memset(&params,0,sizeof(params));
        params.cipher=HPKCS7_CONTENT_CIPHER_AES256_CBC;
        params.content=message;
        params.content_length=message_length;
        params.recipients=&recipient;
        params.recipient_count=1U;
        std::vector<uint8_t> der;
        hpkcs7_status_t status=ev_encrypt_to_vector(&params,der,NULL);
        ok=ev_expect_status(status,HPKCS7_OK,"gost encrypt") && ok;
        if(status==HPKCS7_OK)
        {
            hpkcs7_recipient_decrypt_options_t options;
            memset(&options,0,sizeof(options));
            options.private_key=&gost_key;
            ok=ev_expect_plaintext(der,&options,message,message_length,true,"gost decrypt") && ok;
        }
    }
    return ok;
}

static bool ev_check_failed_decrypt_any_untouched(const std::vector<uint8_t> &der,
        const hpkcs7_recipient_decrypt_options_t *options,const char *name)
{
    std::vector<uint8_t> plaintext(64U,0xA5U);
    size_t plaintext_length=0U;
    hpkcs7_status_t status=hpkcs7_enveloped_data_decrypt(der.data(),der.size(),options,
                            plaintext.data(),plaintext.size(),&plaintext_length,NULL);
    bool ok=ev_expect(status!=HPKCS7_OK,name);
    ok=ev_expect(ev_buffer_untouched(plaintext,0xA5U),name) && ok;
    ok=ev_expect(plaintext_length==0U,name) && ok;
    return ok;
}

static bool ev_test_multi_recipient_and_limits(void)
{
    bool ok=true;
    ev_rsa_material rsa;
    ev_ec_material ec;
    ok=ev_expect(rsa.init() && ec.init(),"multi key material") && ok;
    if(!ok)
    {
        return false;
    }
    std::vector<uint8_t> rsa_cert=ev_bytes(hpkcs7_env_vec_rsa_cert);
    std::vector<uint8_t> ec_cert=ev_bytes(hpkcs7_env_vec_ec_cert);
    static const uint8_t message[]="hello cms world";
    size_t message_length=sizeof(message)-1U;
    static uint8_t kek[16]={1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16};
    static uint8_t key_id[4]={1,2,3,4};
    static const uint8_t password[]="secret";
    hpkcs7_recipient_encrypt_params_t recipients[4];
    memset(recipients,0,sizeof(recipients));
    recipients[0].type=HPKCS7_RECIPIENT_INFO_KEY_TRANS;
    recipients[0].certificate=rsa_cert.data();
    recipients[0].certificate_length=rsa_cert.size();
    recipients[1].type=HPKCS7_RECIPIENT_INFO_KEY_AGREE;
    recipients[1].certificate=ec_cert.data();
    recipients[1].certificate_length=ec_cert.size();
    recipients[1].hash_algorithm=HX509_DIGEST_ALGORITHM_SHA256;
    recipients[2].type=HPKCS7_RECIPIENT_INFO_KEK;
    recipients[2].kek=kek;
    recipients[2].kek_length=sizeof(kek);
    recipients[2].key_identifier=key_id;
    recipients[2].key_identifier_length=sizeof(key_id);
    recipients[3].type=HPKCS7_RECIPIENT_INFO_PASSWORD;
    recipients[3].password=password;
    recipients[3].password_length=sizeof(password)-1U;
    recipients[3].hash_algorithm=HX509_DIGEST_ALGORITHM_SHA256;
    recipients[3].kdf_iterations=1000U;
    hpkcs7_enveloped_encrypt_params_t params;
    memset(&params,0,sizeof(params));
    params.cipher=HPKCS7_CONTENT_CIPHER_AES256_CBC;
    params.content=message;
    params.content_length=message_length;
    params.recipients=recipients;
    params.recipient_count=4U;
    std::vector<uint8_t> der;
    hpkcs7_status_t status=ev_encrypt_to_vector(&params,der,NULL);
    ok=ev_expect_status(status,HPKCS7_OK,"multi encrypt") && ok;
    if(status==HPKCS7_OK)
    {
        hpkcs7_enveloped_data_t data;
        status=hpkcs7_enveloped_data_parse(der.data(),der.size(),NULL,&data);
        ok=ev_expect_status(status,HPKCS7_OK,"multi parse") && ok;
        if(status==HPKCS7_OK)
        {
            ok=ev_expect(data.version==3U,"multi version") && ok;
            ok=ev_expect(data.recipient_infos.count==4U,"multi count") && ok;
            if(data.recipient_infos.count==4U)
            {
                ok=ev_expect(data.recipient_infos.items[0].type==HPKCS7_RECIPIENT_INFO_KEY_TRANS,
                             "multi first type") && ok;
                ok=ev_expect(data.recipient_infos.items[1].type==HPKCS7_RECIPIENT_INFO_KEY_AGREE,
                             "multi second type") && ok;
                ok=ev_expect(data.recipient_infos.items[2].type==HPKCS7_RECIPIENT_INFO_KEK,
                             "multi third type") && ok;
                ok=ev_expect(data.recipient_infos.items[3].type==HPKCS7_RECIPIENT_INFO_PASSWORD,
                             "multi fourth type") && ok;
            }
            hpkcs7_enveloped_data_free(&data);
        }
        hpkcs7_recipient_decrypt_options_t options[4];
        memset(options,0,sizeof(options));
        options[0].private_key=&rsa.key;
        options[1].private_key=&ec.key;
        options[2].kek=kek;
        options[2].kek_length=sizeof(kek);
        options[3].password=password;
        options[3].password_length=sizeof(password)-1U;
        const char *names[4]={"multi rsa","multi ec","multi kek","multi password"};
        for(size_t i=0; i<4U; i++)
        {
            ok=ev_expect_plaintext(der,&options[i],message,message_length,true,names[i]) && ok;
        }
        options[0].use_recipient_index=true;
        options[0].recipient_index=0U;
        ok=ev_expect_plaintext(der,&options[0],message,message_length,true,"multi index rsa") && ok;
        options[0].recipient_index=1U;
        ok=ev_expect_plaintext(der,&options[0],message,message_length,false,"multi index mismatch") && ok;
    }
    {
        hpkcs7_limits_t limits;
        hpkcs7_limits_init(&limits);
        limits.max_recipients=3U;
        std::vector<uint8_t> limited;
        status=ev_encrypt_to_vector(&params,limited,&limits);
        ok=ev_expect_status(status,HPKCS7_ERROR_TOO_MANY_ELEMENTS,"limit encrypt recipients") && ok;
        if(!der.empty())
        {
            hpkcs7_enveloped_data_t data;
            status=hpkcs7_enveloped_data_parse(der.data(),der.size(),&limits,&data);
            ok=ev_expect_status(status,HPKCS7_ERROR_TOO_MANY_ELEMENTS,"limit parse recipients") && ok;
            hpkcs7_enveloped_data_free(&data);
        }
    }
    {
        std::vector<uint8_t> rsa_cbc=ev_bytes(hpkcs7_env_vec_rsa_cbc);
        hpkcs7_limits_t limits;
        hpkcs7_enveloped_data_t data;
        hpkcs7_limits_init(&limits);
        limits.max_input_length=rsa_cbc.size()-1U;
        ok=ev_expect_status(hpkcs7_enveloped_data_parse(rsa_cbc.data(),rsa_cbc.size(),&limits,&data),
                            HPKCS7_ERROR_TOO_LARGE,"limit input") && ok;
        hpkcs7_enveloped_data_free(&data);
        hpkcs7_limits_init(&limits);
        limits.max_recipients=0U;
        ok=ev_expect_status(hpkcs7_enveloped_data_parse(rsa_cbc.data(),rsa_cbc.size(),&limits,&data),
                            HPKCS7_ERROR_TOO_MANY_ELEMENTS,"limit parse recipients zero") && ok;
        hpkcs7_enveloped_data_free(&data);
        hpkcs7_limits_init(&limits);
        limits.max_encrypted_key_length=16U;
        ok=ev_expect_status(hpkcs7_enveloped_data_parse(rsa_cbc.data(),rsa_cbc.size(),&limits,&data),
                            HPKCS7_ERROR_TOO_LARGE,"limit encrypted key") && ok;
        hpkcs7_enveloped_data_free(&data);
        hpkcs7_limits_init(&limits);
        limits.max_depth=1U;
        ok=ev_expect_status(hpkcs7_enveloped_data_parse(rsa_cbc.data(),rsa_cbc.size(),&limits,&data),
                            HPKCS7_ERROR_DEPTH_EXCEEDED,"limit depth") && ok;
        hpkcs7_enveloped_data_free(&data);
        hpkcs7_limits_init(&limits);
        limits.max_elements=4U;
        ok=ev_expect_status(hpkcs7_enveloped_data_parse(rsa_cbc.data(),rsa_cbc.size(),&limits,&data),
                            HPKCS7_ERROR_TOO_MANY_ELEMENTS,"limit elements") && ok;
        hpkcs7_enveloped_data_free(&data);
        hpkcs7_limits_init(&limits);
        limits.max_iv_length=8U;
        ok=ev_expect_status(hpkcs7_enveloped_data_parse(rsa_cbc.data(),rsa_cbc.size(),&limits,&data),
                            HPKCS7_ERROR_TOO_LARGE,"limit iv") && ok;
        hpkcs7_enveloped_data_free(&data);
        hpkcs7_limits_init(&limits);
        limits.max_content_length=8U;
        ok=ev_expect_status(hpkcs7_enveloped_data_parse(rsa_cbc.data(),rsa_cbc.size(),&limits,&data),
                            HPKCS7_ERROR_TOO_LARGE,"limit content") && ok;
        hpkcs7_enveloped_data_free(&data);
        hpkcs7_limits_init(&limits);
        limits.max_content_length=8U;
        hpkcs7_recipient_decrypt_options_t options;
        memset(&options,0,sizeof(options));
        options.private_key=&rsa.key;
        ok=ev_expect_status(hpkcs7_enveloped_data_decrypt(rsa_cbc.data(),rsa_cbc.size(),&options,
                            NULL,0U,NULL,&limits),HPKCS7_ERROR_INVALID_ARGUMENT,"decrypt null length") && ok;
        size_t plaintext_length=0U;
        ok=ev_expect_status(hpkcs7_enveloped_data_decrypt(rsa_cbc.data(),rsa_cbc.size(),&options,
                            NULL,0U,&plaintext_length,&limits),HPKCS7_ERROR_TOO_LARGE,
                            "limit decrypt content") && ok;
    }
    {
        std::vector<uint8_t> pwd_der=ev_bytes(hpkcs7_env_vec_password);
        hpkcs7_limits_t limits;
        hpkcs7_enveloped_data_t data;
        hpkcs7_limits_init(&limits);
        limits.max_kdf_iterations=100U;
        ok=ev_expect_status(hpkcs7_enveloped_data_parse(pwd_der.data(),pwd_der.size(),&limits,&data),
                            HPKCS7_ERROR_TOO_LARGE,"limit kdf iterations") && ok;
        hpkcs7_enveloped_data_free(&data);
        hpkcs7_limits_init(&limits);
        limits.max_salt_length=8U;
        ok=ev_expect_status(hpkcs7_enveloped_data_parse(pwd_der.data(),pwd_der.size(),&limits,&data),
                            HPKCS7_ERROR_TOO_LARGE,"limit salt") && ok;
        hpkcs7_enveloped_data_free(&data);
        hpkcs7_limits_init(&limits);
        limits.max_password_length=4U;
        static const uint8_t password[]="secret";
        hpkcs7_recipient_decrypt_options_t options;
        memset(&options,0,sizeof(options));
        options.password=password;
        options.password_length=sizeof(password)-1U;
        options.allow_weak_algorithms=true;
        size_t plaintext_length=0U;
        ok=ev_expect_status(hpkcs7_enveloped_data_decrypt(pwd_der.data(),pwd_der.size(),&options,
                            NULL,0U,&plaintext_length,&limits),HPKCS7_ERROR_TOO_LARGE,
                            "limit password") && ok;
    }
    {
        static uint8_t password[]="secret";
        hpkcs7_recipient_encrypt_params_t recipient;
        memset(&recipient,0,sizeof(recipient));
        recipient.type=HPKCS7_RECIPIENT_INFO_PASSWORD;
        recipient.password=password;
        recipient.password_length=sizeof(password)-1U;
        recipient.hash_algorithm=HX509_DIGEST_ALGORITHM_SHA256;
        recipient.kdf_iterations=5000U;
        hpkcs7_enveloped_encrypt_params_t encrypt_params;
        memset(&encrypt_params,0,sizeof(encrypt_params));
        encrypt_params.cipher=HPKCS7_CONTENT_CIPHER_AES128_CBC;
        encrypt_params.content=message;
        encrypt_params.content_length=message_length;
        encrypt_params.recipients=&recipient;
        encrypt_params.recipient_count=1U;
        hpkcs7_limits_t limits;
        std::vector<uint8_t> der;
        hpkcs7_limits_init(&limits);
        limits.max_kdf_iterations=1000U;
        status=ev_encrypt_to_vector(&encrypt_params,der,&limits);
        ok=ev_expect_status(status,HPKCS7_ERROR_TOO_LARGE,"limit encrypt kdf") && ok;
        hpkcs7_limits_init(&limits);
        static const uint8_t salt[16]={0};
        recipient.salt=salt;
        recipient.salt_length=sizeof(salt);
        limits.max_salt_length=8U;
        status=ev_encrypt_to_vector(&encrypt_params,der,&limits);
        ok=ev_expect_status(status,HPKCS7_ERROR_TOO_LARGE,"limit encrypt salt") && ok;
        hpkcs7_limits_init(&limits);
        limits.max_iv_length=8U;
        static const uint8_t iv[16]={0};
        encrypt_params.recipients=recipients;
        encrypt_params.iv=iv;
        encrypt_params.iv_length=sizeof(iv);
        status=ev_encrypt_to_vector(&encrypt_params,der,&limits);
        ok=ev_expect_status(status,HPKCS7_ERROR_TOO_LARGE,"limit encrypt iv") && ok;
        hpkcs7_limits_init(&limits);
        limits.max_content_length=10U;
        encrypt_params.iv=NULL;
        encrypt_params.iv_length=0U;
        status=ev_encrypt_to_vector(&encrypt_params,der,&limits);
        ok=ev_expect_status(status,HPKCS7_ERROR_TOO_LARGE,"limit encrypt content") && ok;
    }
    {
        static const uint8_t password[]="secret";
        hpkcs7_recipient_decrypt_options_t options;
        memset(&options,0,sizeof(options));
        options.password=password;
        options.password_length=sizeof(password)-1U;
        options.allow_weak_algorithms=true;
        std::vector<uint8_t> der=ev_bytes(hpkcs7_env_vec_rsa_cbc);
        size_t pem_length=0U;
        hpkcs7_status_t pem_status=hpkcs7_pem_encode(der.data(),der.size(),"CMS",NULL,0U,&pem_length);
        ok=ev_expect_status(pem_status,HPKCS7_OK,"enveloped pem encode length") && ok;
        if(pem_status==HPKCS7_OK)
        {
            std::vector<uint8_t> pem(pem_length,0U);
            pem_status=hpkcs7_pem_encode(der.data(),der.size(),"CMS",pem.data(),pem.size(),&pem_length);
            ok=ev_expect_status(pem_status,HPKCS7_OK,"enveloped pem encode") && ok;
            hpkcs7_recipient_decrypt_options_t rsa_options;
            memset(&rsa_options,0,sizeof(rsa_options));
            rsa_options.private_key=&rsa.key;
            std::vector<uint8_t> plaintext(message_length,0U);
            size_t actual=0U;
            pem_status=hpkcs7_enveloped_data_decrypt_pem(pem.data(),pem_length,"CMS",&rsa_options,
                            plaintext.data(),plaintext.size(),&actual,NULL);
            ok=ev_expect_status(pem_status,HPKCS7_OK,"enveloped pem decrypt") && ok;
            ok=ev_expect((actual==message_length) && (memcmp(plaintext.data(),message,message_length)==0),
                         "enveloped pem plaintext") && ok;
            memset(plaintext.data(),0xA5U,plaintext.size());
            actual=0U;
            pem_status=hpkcs7_enveloped_data_decrypt_pem(pem.data(),pem_length,"PKCS7",&rsa_options,
                            plaintext.data(),plaintext.size(),&actual,NULL);
            ok=ev_expect(pem_status!=HPKCS7_OK,"enveloped pem wrong label") && ok;
            ok=ev_expect(ev_buffer_untouched(plaintext,0xA5U),"enveloped pem wrong untouched") && ok;
        }
        std::vector<uint8_t> gcm_der=ev_bytes(hpkcs7_env_vec_rsa_gcm);
        hpkcs7_recipient_decrypt_options_t rsa_options;
        memset(&rsa_options,0,sizeof(rsa_options));
        rsa_options.private_key=&rsa.key;
        size_t gcm_pem_length=0U;
        pem_status=hpkcs7_pem_encode(gcm_der.data(),gcm_der.size(),"CMS",NULL,0U,&gcm_pem_length);
        ok=ev_expect_status(pem_status,HPKCS7_OK,"auth pem encode length") && ok;
        if(pem_status==HPKCS7_OK)
        {
            std::vector<uint8_t> pem(gcm_pem_length,0U);
            pem_status=hpkcs7_pem_encode(gcm_der.data(),gcm_der.size(),"CMS",pem.data(),pem.size(),
                                          &gcm_pem_length);
            ok=ev_expect_status(pem_status,HPKCS7_OK,"auth pem encode") && ok;
            std::vector<uint8_t> plaintext(message_length,0U);
            size_t actual=0U;
            pem_status=hpkcs7_enveloped_data_decrypt_pem(pem.data(),gcm_pem_length,"CMS",&rsa_options,
                            plaintext.data(),plaintext.size(),&actual,NULL);
            ok=ev_expect_status(pem_status,HPKCS7_OK,"auth pem decrypt") && ok;
            ok=ev_expect((actual==message_length) && (memcmp(plaintext.data(),message,message_length)==0),
                         "auth pem plaintext") && ok;
        }
        (void)options;
    }
    return ok;
}

static bool ev_test_encrypted_data(void)
{
    bool ok=true;
    static const uint8_t message[]="hello encrypted data";
    size_t message_length=sizeof(message)-1U;
    static const uint8_t custom_oid[]={0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x07,0x02};
    std::vector<uint8_t> attributes_der=ev_bytes("310c300a06032a03043103020101");
    hpkcs7_attributes_t attributes;
    ok=ev_expect_status(hpkcs7_attributes_parse(attributes_der.data(),attributes_der.size(),NULL,&attributes),
                        HPKCS7_OK,"encrypted attrs parse") && ok;
    for(int cipher_index=(int)HPKCS7_CONTENT_CIPHER_AES128_CBC;
            cipher_index<=(int)HPKCS7_CONTENT_CIPHER_AES256_CBC; cipher_index++)
    {
        size_t key_length=(size_t)(16+((cipher_index-1)*8));
        std::vector<uint8_t> key(key_length,0U);
        for(size_t i=0; i<key.size(); i++)
        {
            key[i]=(uint8_t)(0x30U+i);
        }
        static const uint8_t fixed_iv[16]={
            0x40,0x41,0x42,0x43,0x44,0x45,0x46,0x47,0x48,0x49,0x4A,0x4B,0x4C,0x4D,0x4E,0x4F
        };
        hpkcs7_encrypted_data_encrypt_params_t params;
        memset(&params,0,sizeof(params));
        params.cipher=(hpkcs7_content_cipher_t)cipher_index;
        params.key=key.data();
        params.key_length=key.size();
        params.iv=fixed_iv;
        params.iv_length=sizeof(fixed_iv);
        params.content=message;
        params.content_length=message_length;
        params.content_type=custom_oid;
        params.content_type_length=sizeof(custom_oid);
        params.unprotected_attributes=&attributes;
        std::vector<uint8_t> der;
        size_t length=0U;
        hpkcs7_status_t status=hpkcs7_encrypted_data_encrypt(&params,NULL,0U,&length,NULL);
        ok=ev_expect_status(status,HPKCS7_OK,"encrypted data encrypt length") && ok;
        if(status!=HPKCS7_OK)
        {
            continue;
        }
        der.assign(length,0U);
        size_t actual=length;
        status=hpkcs7_encrypted_data_encrypt(&params,der.data(),der.size(),&actual,NULL);
        ok=ev_expect_status(status,HPKCS7_OK,"encrypted data encrypt") && ok;
        if(status!=HPKCS7_OK)
        {
            continue;
        }
        ok=ev_check_encrypted_parse_reencode(der,"encrypted data parse") && ok;
        hpkcs7_encrypted_data_t data;
        status=hpkcs7_encrypted_data_parse(der.data(),der.size(),NULL,&data);
        ok=ev_expect_status(status,HPKCS7_OK,"encrypted data fields parse") && ok;
        if(status==HPKCS7_OK)
        {
            ok=ev_expect(data.version==2U,"encrypted data version") && ok;
            ok=ev_expect(data.has_unprotected_attributes && (data.unprotected_attributes.count==1U),
                         "encrypted data attrs") && ok;
            ok=ev_expect(hpkcs7_oid_equal(&data.encrypted_content_info.content_type,
                                          custom_oid,sizeof(custom_oid)),
                         "encrypted data content type") && ok;
            hpkcs7_encrypted_data_free(&data);
        }
        std::vector<uint8_t> plaintext(message_length,0U);
        actual=0U;
        status=hpkcs7_encrypted_data_decrypt(der.data(),der.size(),key.data(),key.size(),
                                             plaintext.data(),plaintext.size(),&actual,NULL);
        ok=ev_expect_status(status,HPKCS7_OK,"encrypted data decrypt") && ok;
        ok=ev_expect((actual==message_length) && (memcmp(plaintext.data(),message,message_length)==0),
                     "encrypted data match") && ok;
        std::vector<uint8_t> pem(4096U,0U);
        size_t pem_length=0U;
        status=hpkcs7_pem_encode(der.data(),der.size(),"CMS",pem.data(),pem.size(),&pem_length);
        ok=ev_expect_status(status,HPKCS7_OK,"encrypted data pem encode") && ok;
        if(status==HPKCS7_OK)
        {
            std::vector<uint8_t> pem_plaintext(message_length,0U);
            actual=0U;
            status=hpkcs7_encrypted_data_decrypt_pem(pem.data(),pem_length,"CMS",key.data(),key.size(),
                            pem_plaintext.data(),pem_plaintext.size(),&actual,NULL);
            ok=ev_expect_status(status,HPKCS7_OK,"encrypted data pem decrypt") && ok;
            ok=ev_expect((actual==message_length)
                         && (memcmp(pem_plaintext.data(),message,message_length)==0),
                         "encrypted data pem match") && ok;
            actual=0U;
            status=hpkcs7_encrypted_data_decrypt_pem(pem.data(),pem_length,"PKCS7",key.data(),key.size(),
                            pem_plaintext.data(),pem_plaintext.size(),&actual,NULL);
            ok=ev_expect(status!=HPKCS7_OK,"encrypted data pem wrong label") && ok;
        }
        std::vector<uint8_t> bad_key(key.size(),0xEEU);
        std::vector<uint8_t> untouched(32U,0xA5U);
        actual=0U;
        status=hpkcs7_encrypted_data_decrypt(der.data(),der.size(),bad_key.data(),bad_key.size(),
                                             untouched.data(),untouched.size(),&actual,NULL);
        ok=ev_expect_status(status,HPKCS7_ERROR_DECRYPTION_FAILED,"encrypted data wrong key") && ok;
        ok=ev_expect(ev_buffer_untouched(untouched,0xA5U),"encrypted data wrong key untouched") && ok;
        std::vector<uint8_t> small_buffer(message_length>0U?message_length-1U:0U,0xA5U);
        actual=0U;
        status=hpkcs7_encrypted_data_decrypt(der.data(),der.size(),key.data(),key.size(),
                                             small_buffer.data(),small_buffer.size(),&actual,NULL);
        ok=ev_expect_status(status,HPKCS7_ERROR_BUFFER_TOO_SMALL,"encrypted data small buffer") && ok;
        ok=ev_expect(ev_buffer_untouched(small_buffer,0xA5U),"encrypted data small untouched") && ok;
        actual=0U;
        size_t expected_length=0U;
        status=hpkcs7_encrypted_data_decrypt(der.data(),der.size(),key.data(),key.size(),
                                             NULL,0U,&expected_length,NULL);
        ok=ev_expect_status(status,HPKCS7_OK,"encrypted data preflight") && ok;
        ok=ev_expect(expected_length==message_length,"encrypted data preflight length") && ok;
    }
    {
        std::vector<uint8_t> key(16U,0x42U);
        static const uint8_t iv[16]={0};
        hpkcs7_encrypted_data_encrypt_params_t params;
        memset(&params,0,sizeof(params));
        params.cipher=HPKCS7_CONTENT_CIPHER_AES128_CBC;
        params.key=key.data();
        params.key_length=key.size();
        params.iv=iv;
        params.iv_length=sizeof(iv);
        params.content=NULL;
        params.content_length=0U;
        std::vector<uint8_t> der;
        size_t length=0U;
        hpkcs7_status_t status=hpkcs7_encrypted_data_encrypt(&params,NULL,0U,&length,NULL);
        ok=ev_expect_status(status,HPKCS7_OK,"encrypted empty length") && ok;
        if(status==HPKCS7_OK)
        {
            der.assign(length,0U);
            size_t actual=length;
            status=hpkcs7_encrypted_data_encrypt(&params,der.data(),der.size(),&actual,NULL);
            ok=ev_expect_status(status,HPKCS7_OK,"encrypted empty encrypt") && ok;
            size_t plaintext_length=0U;
            status=hpkcs7_encrypted_data_decrypt(der.data(),der.size(),key.data(),key.size(),
                                                 NULL,0U,&plaintext_length,NULL);
            ok=ev_expect_status(status,HPKCS7_OK,"encrypted empty decrypt") && ok;
            ok=ev_expect(plaintext_length==0U,"encrypted empty length zero") && ok;
            params.cipher=HPKCS7_CONTENT_CIPHER_AES128_GCM;
            std::vector<uint8_t> unsupported;
            status=ev_encrypt_to_vector(NULL,unsupported,NULL);
            ok=ev_expect_status(status,HPKCS7_ERROR_INVALID_ARGUMENT,"null encrypt params") && ok;
            size_t unsupported_length=0U;
            status=hpkcs7_encrypted_data_encrypt(&params,NULL,0U,&unsupported_length,NULL);
            ok=ev_expect_status(status,HPKCS7_ERROR_UNSUPPORTED_ALGORITHM,"encrypted aead reject") && ok;
            params.cipher=HPKCS7_CONTENT_CIPHER_AES128_CBC;
            params.key_length=15U;
            status=hpkcs7_encrypted_data_encrypt(&params,NULL,0U,&unsupported_length,NULL);
            ok=ev_expect_status(status,HPKCS7_ERROR_INVALID_PARAMETERS,"encrypted key size reject") && ok;
            params.key_length=key.size();
            params.content=NULL;
            params.content_length=4U;
            status=hpkcs7_encrypted_data_encrypt(&params,NULL,0U,&unsupported_length,NULL);
            ok=ev_expect_status(status,HPKCS7_ERROR_INVALID_ARGUMENT,"encrypted content reject") && ok;
        }
    }
    hpkcs7_attributes_free(&attributes);
    return ok;
}

static bool ev_test_tamper_and_negative(void)
{
    bool ok=true;
    ev_rsa_material rsa;
    ok=ev_expect(rsa.init(),"negative key material") && ok;
    if(!ok)
    {
        return false;
    }
    std::vector<uint8_t> rsa_cbc=ev_bytes(hpkcs7_env_vec_rsa_cbc);
    std::vector<uint8_t> rsa_gcm=ev_bytes(hpkcs7_env_vec_rsa_gcm);
    std::vector<uint8_t> encrypted_der=ev_bytes(hpkcs7_env_vec_encrypted_data);
    for(size_t cut=0U; cut<rsa_cbc.size(); cut+=((cut<64U)?1U:17U))
    {
        std::vector<uint8_t> truncated(rsa_cbc.begin(),rsa_cbc.begin()+(std::ptrdiff_t)cut);
        hpkcs7_enveloped_data_t data;
        memset(&data,0xAA,sizeof(data));
        hpkcs7_status_t status=hpkcs7_enveloped_data_parse(truncated.data(),truncated.size(),NULL,&data);
        ok=ev_expect(status!=HPKCS7_OK,"enveloped truncated reject") && ok;
        ok=ev_expect(ev_is_zero_enveloped(&data),"enveloped truncated zero") && ok;
        hpkcs7_enveloped_data_free(&data);
    }
    {
        std::vector<uint8_t> trailing=rsa_cbc;
        trailing.push_back(0x00U);
        hpkcs7_enveloped_data_t data;
        ok=ev_expect_status(hpkcs7_enveloped_data_parse(trailing.data(),trailing.size(),NULL,&data),
                            HPKCS7_ERROR_TRAILING_DATA,"enveloped trailing reject") && ok;
        hpkcs7_enveloped_data_free(&data);
        hpkcs7_auth_enveloped_data_t auth;
        ok=ev_expect(hpkcs7_auth_enveloped_data_parse(rsa_cbc.data(),rsa_cbc.size(),NULL,&auth)!=HPKCS7_OK,
                     "auth wrong content type") && ok;
        hpkcs7_auth_enveloped_data_free(&auth);
        ok=ev_expect(hpkcs7_enveloped_data_parse(rsa_gcm.data(),rsa_gcm.size(),NULL,&data)!=HPKCS7_OK,
                     "enveloped wrong content type") && ok;
        hpkcs7_enveloped_data_free(&data);
    }
    for(size_t cut=0U; cut<rsa_gcm.size(); cut+=((cut<64U)?1U:17U))
    {
        std::vector<uint8_t> truncated(rsa_gcm.begin(),rsa_gcm.begin()+(std::ptrdiff_t)cut);
        hpkcs7_auth_enveloped_data_t data;
        memset(&data,0xAA,sizeof(data));
        hpkcs7_status_t status=hpkcs7_auth_enveloped_data_parse(truncated.data(),truncated.size(),NULL,&data);
        ok=ev_expect(status!=HPKCS7_OK,"auth truncated reject") && ok;
        ok=ev_expect(ev_is_zero_auth(&data),"auth truncated zero") && ok;
        hpkcs7_auth_enveloped_data_free(&data);
    }
    {
        std::vector<uint8_t> trailing=rsa_gcm;
        trailing.push_back(0x00U);
        hpkcs7_auth_enveloped_data_t data;
        ok=ev_expect_status(hpkcs7_auth_enveloped_data_parse(trailing.data(),trailing.size(),NULL,&data),
                            HPKCS7_ERROR_TRAILING_DATA,"auth trailing reject") && ok;
        hpkcs7_auth_enveloped_data_free(&data);
    }
    for(size_t cut=0U; cut<encrypted_der.size(); cut+=((cut<64U)?1U:17U))
    {
        std::vector<uint8_t> truncated(encrypted_der.begin(),encrypted_der.begin()+(std::ptrdiff_t)cut);
        hpkcs7_encrypted_data_t data;
        memset(&data,0xAA,sizeof(data));
        hpkcs7_status_t status=hpkcs7_encrypted_data_parse(truncated.data(),truncated.size(),NULL,&data);
        ok=ev_expect(status!=HPKCS7_OK,"encrypted truncated reject") && ok;
        ok=ev_expect(ev_is_zero_encrypted(&data),"encrypted truncated zero") && ok;
        hpkcs7_encrypted_data_free(&data);
    }
    {
        std::vector<uint8_t> trailing=encrypted_der;
        trailing.push_back(0x00U);
        hpkcs7_encrypted_data_t data;
        ok=ev_expect_status(hpkcs7_encrypted_data_parse(trailing.data(),trailing.size(),NULL,&data),
                            HPKCS7_ERROR_TRAILING_DATA,"encrypted trailing reject") && ok;
        hpkcs7_encrypted_data_free(&data);
    }
    {
        std::vector<uint8_t> unknown=rsa_cbc;
        static const uint8_t cipher_oid[]={0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x01,0x2A};
        size_t found=SIZE_MAX;
        for(size_t i=0U; (i+sizeof(cipher_oid))<=unknown.size(); i++)
        {
            if(memcmp(&unknown[i],cipher_oid,sizeof(cipher_oid))==0)
            {
                found=i;
            }
        }
        ok=ev_expect(found!=SIZE_MAX,"unknown cipher locate") && ok;
        if(found!=SIZE_MAX)
        {
            unknown[found+sizeof(cipher_oid)-1U]=0x7EU;
            hpkcs7_enveloped_data_t data;
            ok=ev_expect_status(hpkcs7_enveloped_data_parse(unknown.data(),unknown.size(),NULL,&data),
                                HPKCS7_ERROR_UNSUPPORTED_ALGORITHM,"unknown cipher reject") && ok;
            hpkcs7_enveloped_data_free(&data);
        }
    }
    {
        static const uint8_t issuer_serial[]={
            0x30,0x11,0x30,0x0C,0x31,0x0A,0x30,0x08,0x06,0x03,0x55,0x04,0x03,0x0C,0x01,0x41,
            0x02,0x01,0x02
        };
        hpkcs7_recipient_identifier_t identifier;
        hpkcs7_recipient_identifier_init(&identifier);
        hpkcs7_status_t status=hpkcs7_recipient_identifier_parse(issuer_serial,sizeof(issuer_serial),
                                NULL,&identifier);
        ok=ev_expect_status(status,HPKCS7_OK,"recipient identifier parse") && ok;
        ok=ev_expect(identifier.type==HPKCS7_RECIPIENT_IDENTIFIER_ISSUER_AND_SERIAL,
                     "recipient identifier type") && ok;
        size_t length=0U;
        status=hpkcs7_recipient_identifier_encode(&identifier,NULL,0U,&length,NULL);
        ok=ev_expect_status(status,HPKCS7_OK,"recipient identifier encode length") && ok;
        if(status==HPKCS7_OK)
        {
            std::vector<uint8_t> encoded(length,0U);
            size_t actual=length;
            status=hpkcs7_recipient_identifier_encode(&identifier,encoded.data(),encoded.size(),
                                                       &actual,NULL);
            ok=ev_expect_status(status,HPKCS7_OK,"recipient identifier encode") && ok;
            ok=ev_expect((actual==sizeof(issuer_serial))
                         && (memcmp(encoded.data(),issuer_serial,sizeof(issuer_serial))==0),
                         "recipient identifier roundtrip") && ok;
        }
        hpkcs7_recipient_identifier_free(&identifier);
        static const uint8_t invalid_ski[]={0x04,0x04,0x11,0x22,0x33,0x44};
        status=hpkcs7_recipient_identifier_parse(invalid_ski,sizeof(invalid_ski),NULL,&identifier);
        ok=ev_expect(status!=HPKCS7_OK,"recipient identifier invalid ski") && ok;
        hpkcs7_recipient_identifier_free(&identifier);
    }
    {
        static const uint8_t issuer_serial[]={
            0x30,0x11,0x30,0x0C,0x31,0x0A,0x30,0x08,0x06,0x03,0x55,0x04,0x03,0x0C,0x01,0x41,
            0x02,0x01,0x02
        };
        hpkcs7_originator_identifier_t identifier;
        hpkcs7_originator_identifier_init(&identifier);
        hpkcs7_status_t status=hpkcs7_originator_identifier_parse(issuer_serial,
                                sizeof(issuer_serial),NULL,&identifier);
        ok=ev_expect_status(status,HPKCS7_OK,"originator identifier parse") && ok;
        size_t length=0U;
        if(status==HPKCS7_OK)
        {
            status=hpkcs7_originator_identifier_encode(&identifier,NULL,0U,&length,NULL);
            ok=ev_expect_status(status,HPKCS7_OK,"originator identifier encode length") && ok;
            if(status==HPKCS7_OK)
            {
                std::vector<uint8_t> encoded(length,0U);
                size_t actual=length;
                status=hpkcs7_originator_identifier_encode(&identifier,encoded.data(),encoded.size(),
                                                           &actual,NULL);
                ok=ev_expect_status(status,HPKCS7_OK,"originator identifier encode") && ok;
                ok=ev_expect((actual==sizeof(issuer_serial))
                             && (memcmp(encoded.data(),issuer_serial,sizeof(issuer_serial))==0),
                             "originator identifier roundtrip") && ok;
            }
        }
        hpkcs7_originator_identifier_free(&identifier);
        static const uint8_t invalid_identifier[]={0x04,0x02,0x01,0x02};
        status=hpkcs7_originator_identifier_parse(invalid_identifier,
                sizeof(invalid_identifier),NULL,&identifier);
        ok=ev_expect(status!=HPKCS7_OK,"originator identifier invalid") && ok;
        hpkcs7_originator_identifier_free(&identifier);
    }
    {
        static const uint8_t kek_identifier[]={0x30,0x03,0x04,0x01,0x61};
        hpkcs7_kek_identifier_t identifier;
        hpkcs7_kek_identifier_init(&identifier);
        hpkcs7_status_t status=hpkcs7_recipient_info_parse(kek_identifier,sizeof(kek_identifier),
                                NULL,NULL);
        ok=ev_expect_status(status,HPKCS7_ERROR_INVALID_ARGUMENT,"recipient info null output") && ok;
        hpkcs7_enveloped_data_t data;
        status=hpkcs7_enveloped_data_parse(rsa_cbc.data(),rsa_cbc.size(),NULL,&data);
        ok=ev_expect_status(status,HPKCS7_OK,"recipient set parse source") && ok;
        if(status==HPKCS7_OK)
        {
            size_t set_length=0U;
            status=hpkcs7_recipient_info_set_encode(&data.recipient_infos,NULL,0U,&set_length,NULL);
            ok=ev_expect_status(status,HPKCS7_OK,"recipient set encode length") && ok;
            if(status==HPKCS7_OK)
            {
                std::vector<uint8_t> encoded(set_length,0U);
                size_t actual=set_length;
                status=hpkcs7_recipient_info_set_encode(&data.recipient_infos,encoded.data(),
                                                        encoded.size(),&actual,NULL);
                ok=ev_expect_status(status,HPKCS7_OK,"recipient set encode") && ok;
                hpkcs7_recipient_info_set_t parsed;
                hpkcs7_recipient_info_set_init(&parsed);
                status=hpkcs7_recipient_info_set_parse(encoded.data(),encoded.size(),NULL,&parsed);
                ok=ev_expect_status(status,HPKCS7_OK,"recipient set reparse") && ok;
                ok=ev_expect(parsed.count==data.recipient_infos.count,"recipient set count") && ok;
                hpkcs7_recipient_info_set_free(&parsed);
                status=hpkcs7_recipient_info_set_parse(encoded.data(),encoded.size()-1U,NULL,&parsed);
                ok=ev_expect(status!=HPKCS7_OK,"recipient set truncated") && ok;
                hpkcs7_recipient_info_set_free(&parsed);
            }
            hpkcs7_enveloped_data_free(&data);
        }
        (void)kek_identifier;
        hpkcs7_kek_identifier_free(&identifier);
    }
    {
        std::vector<uint8_t> der=ev_bytes(hpkcs7_env_vec_password);
        static const uint8_t bad_password[]="wrong";
        hpkcs7_recipient_decrypt_options_t options;
        memset(&options,0,sizeof(options));
        options.password=bad_password;
        options.password_length=sizeof(bad_password)-1U;
        options.allow_weak_algorithms=true;
        ok=ev_check_failed_decrypt_any_untouched(der,&options,"password failure untouched") && ok;
    }
    {
        hpkcs7_recipient_decrypt_options_t options;
        memset(&options,0,sizeof(options));
        ok=ev_check_failed_decrypt_untouched(rsa_cbc,&options,HPKCS7_ERROR_RECIPIENT_NOT_FOUND,
                                             "rsa missing key untouched") && ok;
        hpkcs7_recipient_decrypt_options_t bad_options;
        memset(&bad_options,0,sizeof(bad_options));
        bad_options.private_key=&rsa.key;
        std::vector<uint8_t> gcm_copy=rsa_gcm;
        gcm_copy[gcm_copy.size()-1U]^=0x01U;
        ok=ev_check_failed_decrypt_any_untouched(gcm_copy,&bad_options,
                                                 "gcm corrupted untouched") && ok;
    }
    {
        hpkcs7_recipient_decrypt_options_t options;
        memset(&options,0,sizeof(options));
        options.private_key=&rsa.key;
        std::vector<uint8_t> der=rsa_cbc;
        size_t length=0U;
        hpkcs7_status_t status=hpkcs7_enveloped_data_decrypt(der.data(),der.size(),&options,
                                NULL,0U,&length,NULL);
        ok=ev_expect_status(status,HPKCS7_OK,"capacity preflight") && ok;
        std::vector<uint8_t> small_buffer(length>0U?length-1U:0U,0xA5U);
        size_t actual=0U;
        status=hpkcs7_enveloped_data_decrypt(der.data(),der.size(),&options,
                                             small_buffer.data(),small_buffer.size(),&actual,NULL);
        ok=ev_expect_status(status,HPKCS7_ERROR_BUFFER_TOO_SMALL,"capacity small") && ok;
        ok=ev_expect(ev_buffer_untouched(small_buffer,0xA5U),"capacity small untouched") && ok;
    }
    return ok;
}

struct ev_hsm_env
{
    hhsm_context_t *context;
    hhsm_provider_t *provider;
    hhsm_session_t *session;
};

static bool ev_hsm_env_init(ev_hsm_env *env)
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
    if(hhsm_token_init(env->provider,0U,so_pin,sizeof(so_pin),"Pkcs7EnvTok")!=HHSM_OK)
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

static bool ev_hsm_env_destroy(ev_hsm_env *env)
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

static bool ev_test_hsm(void)
{
    bool ok=true;
    ev_rsa_material rsa;
    ev_ec_material ec;
    ok=ev_expect(rsa.init() && ec.init(),"hsm key material") && ok;
    if(!ok)
    {
        return false;
    }
    std::vector<uint8_t> rsa_cert=ev_bytes(hpkcs7_env_vec_rsa_cert);
    std::vector<uint8_t> ec_cert=ev_bytes(hpkcs7_env_vec_ec_cert);
    static const uint8_t message[]="hello cms world";
    size_t message_length=sizeof(message)-1U;
    ev_hsm_env env;
    ok=ev_expect(ev_hsm_env_init(&env),"hsm env init") && ok;
    if(!ok)
    {
        return false;
    }
    hhsm_object_template_t rsa_template;
    hhsm_object_template_init(&rsa_template);
    rsa_template.algorithm=HHSM_MECH_RSA_PKCS1_V15;
    rsa_template.usage=HHSM_OBJECT_USAGE_DECRYPT|HHSM_OBJECT_USAGE_UNWRAP|HHSM_OBJECT_USAGE_SIGN;
    snprintf(rsa_template.label,sizeof(rsa_template.label),"Pkcs7EncRsa");
    hhsm_object_t *rsa_object=NULL;
    hhsm_error_t hsm_status=hx509_hsm_import_private_key_struct(env.session,&rsa.key,
            HX509_SIGNATURE_ALGORITHM_UNKNOWN,&rsa_template,&rsa_object);
    ok=ev_expect(hsm_status==HHSM_OK,"hsm rsa import") && ok;
    if(hsm_status==HHSM_OK)
    {
        hx509_hsm_key_binding_t binding;
        hx509_hsm_key_binding_init(&binding,env.session,rsa_object);
        hx509_private_key_t hsm_key;
        memset(&hsm_key,0,sizeof(hsm_key));
        hsm_key=rsa.key;
        hx509_private_key_bind_hsm(&hsm_key,&binding);
        for(int mode=0; mode<3; mode++)
        {
            hpkcs7_recipient_encrypt_params_t recipient;
            memset(&recipient,0,sizeof(recipient));
            recipient.type=HPKCS7_RECIPIENT_INFO_KEY_TRANS;
            recipient.certificate=rsa_cert.data();
            recipient.certificate_length=rsa_cert.size();
            recipient.key_encapsulation=(hpkcs7_key_encapsulation_t)mode;
            recipient.hash_algorithm=HX509_DIGEST_ALGORITHM_SHA256;
            recipient.mgf_hash_algorithm=(mode==1)?HX509_DIGEST_ALGORITHM_SHA384:HX509_DIGEST_ALGORITHM_NONE;
            hpkcs7_enveloped_encrypt_params_t params;
            memset(&params,0,sizeof(params));
            params.cipher=HPKCS7_CONTENT_CIPHER_AES256_GCM;
            params.content=message;
            params.content_length=message_length;
            params.recipients=&recipient;
            params.recipient_count=1U;
            std::vector<uint8_t> der;
            hpkcs7_status_t status=ev_encrypt_to_vector(&params,der,NULL);
            ok=ev_expect_status(status,HPKCS7_OK,"hsm rsa encrypt") && ok;
            if(status==HPKCS7_OK)
            {
                hpkcs7_recipient_decrypt_options_t options;
                memset(&options,0,sizeof(options));
                options.private_key=&hsm_key;
                options.certificate=rsa_cert.data();
                options.certificate_length=rsa_cert.size();
                ok=ev_expect_plaintext(der,&options,message,message_length,true,"hsm rsa decrypt") && ok;
            }
        }
        hhsm_object_template_t deny_template;
        hhsm_object_template_init(&deny_template);
        deny_template.algorithm=HHSM_MECH_RSA_PKCS1_V15;
        deny_template.usage=HHSM_OBJECT_USAGE_SIGN;
        snprintf(deny_template.label,sizeof(deny_template.label),"Pkcs7EncRsaDeny");
        hhsm_object_t *deny_object=NULL;
        hsm_status=hx509_hsm_import_private_key_struct(env.session,&rsa.key,
                HX509_SIGNATURE_ALGORITHM_UNKNOWN,&deny_template,&deny_object);
        ok=ev_expect(hsm_status==HHSM_OK,"hsm rsa deny import") && ok;
        if(hsm_status==HHSM_OK)
        {
            hx509_hsm_key_binding_t deny_binding;
            hx509_hsm_key_binding_init(&deny_binding,env.session,deny_object);
            hx509_private_key_t deny_key;
            memset(&deny_key,0,sizeof(deny_key));
            deny_key=rsa.key;
            hx509_private_key_bind_hsm(&deny_key,&deny_binding);
            hpkcs7_recipient_encrypt_params_t recipient;
            memset(&recipient,0,sizeof(recipient));
            recipient.type=HPKCS7_RECIPIENT_INFO_KEY_TRANS;
            recipient.certificate=rsa_cert.data();
            recipient.certificate_length=rsa_cert.size();
            hpkcs7_enveloped_encrypt_params_t params;
            memset(&params,0,sizeof(params));
            params.cipher=HPKCS7_CONTENT_CIPHER_AES256_CBC;
            params.content=message;
            params.content_length=message_length;
            params.recipients=&recipient;
            params.recipient_count=1U;
            std::vector<uint8_t> der;
            hpkcs7_status_t status=ev_encrypt_to_vector(&params,der,NULL);
            ok=ev_expect_status(status,HPKCS7_OK,"hsm rsa deny encrypt") && ok;
            if(status==HPKCS7_OK)
            {
                hpkcs7_recipient_decrypt_options_t options;
                memset(&options,0,sizeof(options));
                options.private_key=&deny_key;
                options.certificate=rsa_cert.data();
                options.certificate_length=rsa_cert.size();
                ok=ev_check_failed_decrypt_untouched(der,&options,HPKCS7_ERROR_POLICY_DENIED,
                                                     "hsm rsa deny no fallback") && ok;
                options.private_key=&rsa.key;
                ok=ev_expect_plaintext(der,&options,message,message_length,true,
                                       "hsm rsa software still works") && ok;
                hx509_hsm_key_binding_t invalid_binding;
                hx509_hsm_key_binding_init(&invalid_binding,NULL,deny_object);
                hx509_private_key_t invalid_key;
                memset(&invalid_key,0,sizeof(invalid_key));
                invalid_key=rsa.key;
                hx509_private_key_bind_hsm(&invalid_key,&invalid_binding);
                options.private_key=&invalid_key;
                ok=ev_check_failed_decrypt_untouched(der,&options,HPKCS7_ERROR_POLICY_DENIED,
                                                     "hsm rsa invalid binding") && ok;
            }
            hhsm_object_destroy(deny_object);
            hhsm_object_close(deny_object);
        }
        hhsm_object_destroy(rsa_object);
        hhsm_object_close(rsa_object);
    }
    hhsm_object_template_t ec_template;
    hhsm_object_template_init(&ec_template);
    ec_template.algorithm=HHSM_MECH_ECDH;
    ec_template.usage=HHSM_OBJECT_USAGE_DERIVE;
    snprintf(ec_template.label,sizeof(ec_template.label),"Pkcs7EncEc");
    hhsm_object_t *ec_object=NULL;
    hsm_status=hx509_hsm_import_private_key_struct(env.session,&ec.key,
            HX509_SIGNATURE_ALGORITHM_UNKNOWN,&ec_template,&ec_object);
    ok=ev_expect(hsm_status==HHSM_OK,"hsm ec import") && ok;
    if(hsm_status==HHSM_OK)
    {
        hx509_hsm_key_binding_t binding;
        hx509_hsm_key_binding_init(&binding,env.session,ec_object);
        hx509_private_key_t hsm_key;
        memset(&hsm_key,0,sizeof(hsm_key));
        hsm_key=ec.key;
        hx509_private_key_bind_hsm(&hsm_key,&binding);
        hpkcs7_recipient_encrypt_params_t recipient;
        memset(&recipient,0,sizeof(recipient));
        recipient.type=HPKCS7_RECIPIENT_INFO_KEY_AGREE;
        recipient.certificate=ec_cert.data();
        recipient.certificate_length=ec_cert.size();
        recipient.hash_algorithm=HX509_DIGEST_ALGORITHM_SHA256;
        hpkcs7_enveloped_encrypt_params_t params;
        memset(&params,0,sizeof(params));
        params.cipher=HPKCS7_CONTENT_CIPHER_AES256_CBC;
        params.content=message;
        params.content_length=message_length;
        params.recipients=&recipient;
        params.recipient_count=1U;
        std::vector<uint8_t> der;
        hpkcs7_status_t status=ev_encrypt_to_vector(&params,der,NULL);
        ok=ev_expect_status(status,HPKCS7_OK,"hsm ec encrypt") && ok;
        if(status==HPKCS7_OK)
        {
            hpkcs7_recipient_decrypt_options_t options;
            memset(&options,0,sizeof(options));
            options.private_key=&hsm_key;
            options.certificate=ec_cert.data();
            options.certificate_length=ec_cert.size();
            options.agreement_algorithm=HPKCS7_KEY_AGREEMENT_ECDH;
            ok=ev_expect_plaintext(der,&options,message,message_length,true,"hsm ec decrypt") && ok;
            hhsm_object_template_t deny_template;
            hhsm_object_template_init(&deny_template);
            deny_template.algorithm=HHSM_MECH_ECDH;
            deny_template.usage=HHSM_OBJECT_USAGE_SIGN;
            snprintf(deny_template.label,sizeof(deny_template.label),"Pkcs7EncEcDeny");
            hhsm_object_t *deny_object=NULL;
            hsm_status=hx509_hsm_import_private_key_struct(env.session,&ec.key,
                    HX509_SIGNATURE_ALGORITHM_UNKNOWN,&deny_template,&deny_object);
            ok=ev_expect(hsm_status==HHSM_OK,"hsm ec deny import") && ok;
            if(hsm_status==HHSM_OK)
            {
                hx509_hsm_key_binding_t deny_binding;
                hx509_hsm_key_binding_init(&deny_binding,env.session,deny_object);
                hx509_private_key_t deny_key;
                memset(&deny_key,0,sizeof(deny_key));
                deny_key=ec.key;
                hx509_private_key_bind_hsm(&deny_key,&deny_binding);
                options.private_key=&deny_key;
                ok=ev_check_failed_decrypt_untouched(der,&options,HPKCS7_ERROR_POLICY_DENIED,
                                                     "hsm ec deny no fallback") && ok;
                hx509_hsm_key_binding_t invalid_binding;
                hx509_hsm_key_binding_init(&invalid_binding,NULL,deny_object);
                hx509_private_key_t invalid_key;
                memset(&invalid_key,0,sizeof(invalid_key));
                invalid_key=ec.key;
                hx509_private_key_bind_hsm(&invalid_key,&invalid_binding);
                options.private_key=&invalid_key;
                ok=ev_check_failed_decrypt_untouched(der,&options,HPKCS7_ERROR_POLICY_DENIED,
                                                     "hsm ec invalid binding") && ok;
                hhsm_object_destroy(deny_object);
                hhsm_object_close(deny_object);
            }
        }
        hhsm_object_destroy(ec_object);
        hhsm_object_close(ec_object);
    }
    ok=ev_expect(ev_hsm_env_destroy(&env),"hsm env destroy") && ok;
    return ok;
}

int hpkcs7_enveloped_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;
    {
        hpkcs7_limits_t limits;
        hpkcs7_limits_init(&limits);
        ok=ev_expect(limits.max_recipients==HPKCS7_MAX_RECIPIENTS,"limits recipients default") && ok;
        ok=ev_expect(limits.max_encrypted_key_length==HPKCS7_MAX_ENCRYPTED_KEY_LENGTH,"limits key default") && ok;
        ok=ev_expect(limits.max_kdf_iterations==HPKCS7_MAX_KDF_ITERATIONS,"limits kdf default") && ok;
        ok=ev_expect(limits.max_salt_length==HPKCS7_MAX_SALT_LENGTH,"limits salt default") && ok;
        ok=ev_expect(limits.max_iv_length==HPKCS7_MAX_IV_LENGTH,"limits iv default") && ok;
        ok=ev_expect(limits.max_password_length==HPKCS7_MAX_PASSWORD_LENGTH,"limits password default") && ok;
        ok=ev_expect(hpkcs7_status_string(HPKCS7_ERROR_DECRYPTION_FAILED)!=NULL,"status decryption") && ok;
        ok=ev_expect(hpkcs7_status_string(HPKCS7_ERROR_RECIPIENT_NOT_FOUND)!=NULL,"status recipient") && ok;
        ok=ev_expect(hpkcs7_status_string(HPKCS7_ERROR_KEY_OPERATION_FAILED)!=NULL,"status key operation") && ok;
        ok=ev_expect(hpkcs7_status_string(HPKCS7_ERROR_POLICY_DENIED)!=NULL,"status policy") && ok;
        ok=ev_expect(hpkcs7_status_string(HPKCS7_ERROR_KEY_AGREEMENT_FAILED)!=NULL,"status agreement") && ok;
        hpkcs7_enveloped_data_t data;
        hpkcs7_enveloped_data_init(&data);
        hpkcs7_enveloped_data_free(&data);
        hpkcs7_enveloped_data_free(&data);
        ok=ev_expect(ev_is_zero_enveloped(&data),"enveloped init free") && ok;
        hpkcs7_auth_enveloped_data_t auth;
        hpkcs7_auth_enveloped_data_init(&auth);
        hpkcs7_auth_enveloped_data_free(&auth);
        hpkcs7_auth_enveloped_data_free(&auth);
        ok=ev_expect(ev_is_zero_auth(&auth),"auth init free") && ok;
        hpkcs7_encrypted_data_t encrypted;
        hpkcs7_encrypted_data_init(&encrypted);
        hpkcs7_encrypted_data_free(&encrypted);
        hpkcs7_encrypted_data_free(&encrypted);
        ok=ev_expect(ev_is_zero_encrypted(&encrypted),"encrypted init free") && ok;
    }
    ok=ev_test_openssl_vectors() && ok;
    ok=ev_test_ciphers_and_attributes() && ok;
    ok=ev_test_key_trans_kek_password() && ok;
    ok=ev_test_key_agreement_algorithms() && ok;
    ok=ev_test_multi_recipient_and_limits() && ok;
    ok=ev_test_encrypted_data() && ok;
    ok=ev_test_tamper_and_negative() && ok;
    ok=ev_test_hsm() && ok;
    printf("hpkcs7_enveloped_test: %s\r\n",ok?"ok":"failed");
    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hpkcs7_enveloped_test(argc,argv);
}
