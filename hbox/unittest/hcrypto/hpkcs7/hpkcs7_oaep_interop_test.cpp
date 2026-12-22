/*
 * hbox 单元测试
 * PKCS#7/CMS RSA-OAEP独立hash/MGF1摘要与OpenSSL互操作测试。
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vector>
#include "hbox.h"
#include "hpkcs7_enveloped_test_vectors.h"
#include "../pki_vectors.h"
#include <openssl/bio.h>
#include <openssl/cms.h>
#include <openssl/err.h>
#include <openssl/pem.h>
#include <openssl/x509.h>

static bool oaep_decode_hex(const char *hex,std::vector<uint8_t> &output)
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

static std::vector<uint8_t> oaep_bytes(const char *hex)
{
    std::vector<uint8_t> output;
    if(!oaep_decode_hex(hex,output))
    {
        output.clear();
    }
    return output;
}

static bool oaep_expect(bool condition,const char *name)
{
    if(!condition)
    {
        printf("hpkcs7_oaep_interop_test: FAIL %s\r\n",name);
    }
    return condition;
}

static bool oaep_expect_status(hpkcs7_status_t actual,hpkcs7_status_t expected,const char *name)
{
    if(actual!=expected)
    {
        printf("hpkcs7_oaep_interop_test: FAIL %s (got %d:%s expected %d:%s)\r\n",
               name,(int)actual,hpkcs7_status_string(actual),(int)expected,hpkcs7_status_string(expected));
        return false;
    }
    return true;
}

struct oaep_rsa_material
{
    std::vector<uint8_t> n,e,d,p,q,dp,dq,qinv;
    hx509_private_key_t key;
    bool init()
    {
        if(!oaep_decode_hex(hpkcs7_env_vec_rsa_n,n) || !oaep_decode_hex(hpkcs7_env_vec_rsa_e,e)
                || !oaep_decode_hex(hpkcs7_env_vec_rsa_d,d) || !oaep_decode_hex(hpkcs7_env_vec_rsa_p,p)
                || !oaep_decode_hex(hpkcs7_env_vec_rsa_q,q) || !oaep_decode_hex(hpkcs7_env_vec_rsa_dp,dp)
                || !oaep_decode_hex(hpkcs7_env_vec_rsa_dq,dq) || !oaep_decode_hex(hpkcs7_env_vec_rsa_qinv,qinv))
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

static const char oaep_rsa_key_pem[]=
R"PEM(-----BEGIN PRIVATE KEY-----
MIIEvQIBADANBgkqhkiG9w0BAQEFAASCBKcwggSjAgEAAoIBAQDPe+lejpHyv6nc
JFtBvD60uHCQX15WBohUxhreeXmsr9sSqF7VD2xDhna1stalSd1lAGFJ3lxO/y7O
AqMyasvNakeC3hZFfHCVGe1FjN6azpsso3NyfgL3PvFp1vMfeDiLR4IQ2vSDafPI
ehJsHW7U1poA88VfFaobW6Qk0CgDVkqov65JqkM6jjH3p1QxbAeNq1pCCgMyG+a7
RbJEAKK6Zw2+hphJx9Em92DwS6ZMqrYno5LbEIVvacO/Pw/FpDKfx18LFzm0A1I0
5tYlglPBs/lDIvPUG8o/WIMIsQyrH2nrTX3JMu4czus5u1QXGNuc6l0qUmTOjO8m
+MqIlEzNAgMBAAECggEACJCY5ZUFDqboIB+av2/sjBFBCZ9Q3u7jbycZB4NZiSNe
lmU/j5P/aBouNE9ERQvI3oPRgEx0NbPwVANlMTjvXh9mVvn2pA+q+2dX6r28mASy
AHm5fknCsuoflRA7y69uxhvBkWiNx2RMR+5MwbcaqCE5DOkDMMBNhquVxF9DXOp+
m9TqUrSVS0bWszZTJwCyb0XrxNIDiZjSxOL5dAtKkpr7knmvLDCOmtJcbsqZLpTq
0Xkw5fEUJidbklGk7M5ECm+Bb5GfWx0rZmXJI+DPsdHmxXUEN+9sn/aBfgSq+Hod
iepb8s/Vvn4EwY9Rxc/1VXMZFldAPgtFBUK3jZ4fEQKBgQDxEiXYH8TMQ3SXFEAN
nSSmLCdvFKdAWFr3l6O2v9d07j6GVNMNanV9yweVkEJv5z1S6snZytV/0gxOKOQy
Z9zcp322AJr75DRr6mEBGXXL5+NEDOHD0JAsqM42KiF5Dq2FtVnnkatJryMSn2RG
boVAkfQ/gkMlcNXN+cUWvhvRVwKBgQDcVUolLqsMPPxmFMPp2Cw+bzv3SFgAtgNk
MJbpD+MosoZR56B2AMhIcOpwjKp2ACqCznNM5CLaCEc3Wk8Tg5SJAKhtMpILZmf1
ePeuiKWdroOPzMvRCyY/ZYrLHdH5kyG1Zgg6gZzJTWTiGwbfPy/CZqWBUjtJ99DU
qsQ3ezQIewKBgB7QXAgBH42gfbGmA/35fSrEcBHxyOMfqBkHyARfBzJKFbHj+8o2
Nmhq4EBM3UEihKMpob12AM5C0hHXhjuvLPsDab0u3KCf7ddxcQ7L61OyA0m6f80g
xpz+wsUHo5mut51kreY8p3FWspv5xb5++Adl4JuRkfWiM6INcBTVHgcnAoGAXwvP
y1BhawsX2jVU+hhNpbU4SgkEJXJe7iZjwzAeTt0MQmLH/n+B5nYHO/wCQJr7u6ex
Z1b2jdWKWx9zAzj8p0kIXuq0w4Qujl7bgYfi4a15hVvUBF5p5mk4QTyg6qeEoAre
u9ZTuybOwRbllQJd6N98v9eoSdVEWak8sa5NGOcCgYEAxPwSdV0unVQPABxS6COR
mqpj1tMwErsYXfyduA4UcLr5ZG18rlcfQ0oGUITsAj0fPogeqrTcBSj1cjxs073v
bmbhfka7RuUzhO2BMPlmtARIBfvAHuY/CMpfikDzY2q8J8XAfMNaloegFzIcrEu+
L5wVavs5yDLeTM7LLJ1z/eI=
-----END PRIVATE KEY-----
)PEM";

static EVP_PKEY *oaep_load_openssl_key(void)
{
    BIO *bio=BIO_new_mem_buf(oaep_rsa_key_pem,(int)strlen(oaep_rsa_key_pem));
    if(bio==NULL)
    {
        return NULL;
    }
    EVP_PKEY *key=PEM_read_bio_PrivateKey(bio,NULL,NULL,NULL);
    BIO_free(bio);
    return key;
}

static bool oaep_decrypt_with_openssl(const std::vector<uint8_t> &der,const uint8_t *expected,size_t expected_length)
{
    const unsigned char *cursor=der.data();
    CMS_ContentInfo *cms=d2i_CMS_ContentInfo(NULL,&cursor,(long)der.size());
    if(cms==NULL)
    {
        return false;
    }
    EVP_PKEY *key=oaep_load_openssl_key();
    if(key==NULL)
    {
        CMS_ContentInfo_free(cms);
        return false;
    }
    BIO *out=BIO_new(BIO_s_mem());
    bool ok=false;
    if(out!=NULL)
    {
        if(CMS_decrypt(cms,key,NULL,NULL,out,0)==1)
        {
            char *data=NULL;
            long length=BIO_get_mem_data(out,&data);
            ok=(length==(long)expected_length) && (length>=0)
               && ((length==0) || (memcmp(data,expected,(size_t)length)==0));
        }
    }
    if(out!=NULL)
    {
        BIO_free(out);
    }
    EVP_PKEY_free(key);
    CMS_ContentInfo_free(cms);
    return ok;
}

static bool oaep_test_openssl_to_hpkcs7(void)
{
    bool ok=true;
    oaep_rsa_material rsa;
    ok=oaep_expect(rsa.init(),"openssl vector key") && ok;
    if(!ok)
    {
        return false;
    }
    std::vector<uint8_t> der=oaep_bytes(p2_vec_oaep_mixed_cms);
    static const uint8_t message[]="hello cms mixed oaep";
    size_t message_length=sizeof(message)-1U;
    ok=oaep_expect(der.size()==p2_vec_oaep_mixed_cms_length,"openssl mixed vector length") && ok;
    ok=oaep_expect_status(hpkcs7_enveloped_data_parse(der.data(),der.size(),NULL,NULL),
                          HPKCS7_ERROR_INVALID_ARGUMENT,"openssl mixed parse null") && ok;
    hpkcs7_recipient_decrypt_options_t options;
    memset(&options,0,sizeof(options));
    options.private_key=&rsa.key;
    std::vector<uint8_t> plaintext(message_length+8U,0xA5U);
    size_t plaintext_length=0U;
    hpkcs7_status_t status=hpkcs7_enveloped_data_decrypt(der.data(),der.size(),&options,
                            plaintext.data(),plaintext.size(),&plaintext_length,NULL);
    ok=oaep_expect_status(status,HPKCS7_OK,"openssl mixed decrypt") && ok;
    ok=oaep_expect((plaintext_length==message_length)
                   && (memcmp(plaintext.data(),message,message_length)==0),
                   "openssl mixed plaintext") && ok;
    options.allow_weak_algorithms=false;
    plaintext.assign(message_length+8U,0xA5U);
    plaintext_length=0U;
    status=hpkcs7_enveloped_data_decrypt(der.data(),der.size(),&options,
            plaintext.data(),plaintext.size(),&plaintext_length,NULL);
    ok=oaep_expect_status(status,HPKCS7_OK,"openssl mixed non-weak decrypt") && ok;
    ok=oaep_expect((plaintext_length==message_length)
                   && (memcmp(plaintext.data(),message,message_length)==0),
                   "openssl mixed non-weak plaintext") && ok;
    return ok;
}

static bool oaep_test_hpkcs7_to_openssl(void)
{
    bool ok=true;
    std::vector<uint8_t> cert=oaep_bytes(hpkcs7_env_vec_rsa_cert);
    static const uint8_t message[]="hpkcs7 mixed oaep to openssl";
    size_t message_length=sizeof(message)-1U;
    struct case_t
    {
        hx509_digest_algorithm_t hash;
        hx509_digest_algorithm_t mgf;
        bool allow_weak;
        hpkcs7_status_t expected;
        const char *name;
    };
    const case_t cases[]=
    {
        {HX509_DIGEST_ALGORITHM_SHA256,HX509_DIGEST_ALGORITHM_SHA384,false,HPKCS7_OK,"oaep sha256 mgf sha384"},
        {HX509_DIGEST_ALGORITHM_SHA384,HX509_DIGEST_ALGORITHM_SHA256,false,HPKCS7_OK,"oaep sha384 mgf sha256"},
        {HX509_DIGEST_ALGORITHM_SHA256,HX509_DIGEST_ALGORITHM_SHA1,false,HPKCS7_ERROR_WEAK_ALGORITHM,"oaep mgf sha1 weak reject"},
        {HX509_DIGEST_ALGORITHM_SHA256,HX509_DIGEST_ALGORITHM_SHA1,true,HPKCS7_OK,"oaep mgf sha1 weak allow"},
        {HX509_DIGEST_ALGORITHM_SHA1,HX509_DIGEST_ALGORITHM_SHA256,false,HPKCS7_ERROR_WEAK_ALGORITHM,"oaep hash sha1 weak reject"},
        {HX509_DIGEST_ALGORITHM_SHA1,HX509_DIGEST_ALGORITHM_SHA256,true,HPKCS7_OK,"oaep hash sha1 weak allow"}
    };
    for(size_t i=0; i<sizeof(cases)/sizeof(cases[0]); i++)
    {
        hpkcs7_recipient_encrypt_params_t recipient;
        memset(&recipient,0,sizeof(recipient));
        recipient.type=HPKCS7_RECIPIENT_INFO_KEY_TRANS;
        recipient.certificate=cert.data();
        recipient.certificate_length=cert.size();
        recipient.key_encapsulation=HPKCS7_KEY_ENCAPSULATION_RSA_OAEP;
        recipient.hash_algorithm=cases[i].hash;
        recipient.mgf_hash_algorithm=cases[i].mgf;
        std::vector<uint8_t> der;
        hpkcs7_enveloped_encrypt_params_t params;
        memset(&params,0,sizeof(params));
        params.cipher=HPKCS7_CONTENT_CIPHER_AES256_CBC;
        params.content=message;
        params.content_length=message_length;
        params.recipients=&recipient;
        params.recipient_count=1U;
        params.allow_weak_algorithms=cases[i].allow_weak;
        size_t length=0U;
        hpkcs7_status_t status=hpkcs7_enveloped_data_encrypt(&params,NULL,0U,&length,NULL);
        ok=oaep_expect_status(status,cases[i].expected,cases[i].name) && ok;
        if(status!=HPKCS7_OK)
        {
            continue;
        }
        der.assign(length,0U);
        size_t actual=length;
        status=hpkcs7_enveloped_data_encrypt(&params,der.data(),der.size(),&actual,NULL);
        ok=oaep_expect_status(status,HPKCS7_OK,cases[i].name) && ok;
        if(status!=HPKCS7_OK)
        {
            continue;
        }
        der.resize(actual);
        ok=oaep_expect(oaep_decrypt_with_openssl(der,message,message_length),
                       "openssl decrypt hpkcs7 mixed") && ok;
        if(!cases[i].allow_weak)
        {
            oaep_rsa_material rsa;
            ok=oaep_expect(rsa.init(),"hpkcs7 decrypt key") && ok;
            if(rsa.init())
            {
                hpkcs7_recipient_decrypt_options_t options;
                memset(&options,0,sizeof(options));
                options.private_key=&rsa.key;
                options.allow_weak_algorithms=false;
                std::vector<uint8_t> plaintext(message_length,0U);
                size_t plaintext_length=0U;
                status=hpkcs7_enveloped_data_decrypt(der.data(),der.size(),&options,
                        plaintext.data(),plaintext.size(),&plaintext_length,NULL);
                ok=oaep_expect_status(status,HPKCS7_OK,"hpkcs7 mixed self decrypt") && ok;
                ok=oaep_expect((plaintext_length==message_length)
                               && (memcmp(plaintext.data(),message,message_length)==0),
                               "hpkcs7 mixed self plaintext") && ok;
            }
        }
    }
    {
        hpkcs7_recipient_encrypt_params_t recipient;
        memset(&recipient,0,sizeof(recipient));
        recipient.type=HPKCS7_RECIPIENT_INFO_KEY_TRANS;
        recipient.certificate=cert.data();
        recipient.certificate_length=cert.size();
        recipient.key_encapsulation=HPKCS7_KEY_ENCAPSULATION_RSA_OAEP;
        recipient.hash_algorithm=HX509_DIGEST_ALGORITHM_SHA256;
        recipient.mgf_hash_algorithm=HX509_DIGEST_ALGORITHM_SHA1;
        recipient.label=(const uint8_t *)"label";
        recipient.label_length=5U;
        hpkcs7_enveloped_encrypt_params_t params;
        memset(&params,0,sizeof(params));
        params.cipher=HPKCS7_CONTENT_CIPHER_AES256_CBC;
        params.content=message;
        params.content_length=message_length;
        params.recipients=&recipient;
        params.recipient_count=1U;
        params.allow_weak_algorithms=true;
        std::vector<uint8_t> der;
        size_t length=0U;
        hpkcs7_status_t status=hpkcs7_enveloped_data_encrypt(&params,NULL,0U,&length,NULL);
        ok=oaep_expect_status(status,HPKCS7_OK,"oaep label length") && ok;
        if(status==HPKCS7_OK)
        {
            der.assign(length,0U);
            size_t actual=length;
            status=hpkcs7_enveloped_data_encrypt(&params,der.data(),der.size(),&actual,NULL);
            ok=oaep_expect_status(status,HPKCS7_OK,"oaep label encrypt") && ok;
            if(status==HPKCS7_OK)
            {
                der.resize(actual);
                ok=oaep_expect(oaep_decrypt_with_openssl(der,message,message_length),
                               "openssl decrypt oaep label") && ok;
            }
        }
    }
    return ok;
}

int hpkcs7_oaep_interop_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;
    ok=oaep_test_openssl_to_hpkcs7() && ok;
    ok=oaep_test_hpkcs7_to_openssl() && ok;
    printf("hpkcs7_oaep_interop_test: %s\r\n",ok?"ok":"failed");
    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hpkcs7_oaep_interop_test(argc,argv);
}
