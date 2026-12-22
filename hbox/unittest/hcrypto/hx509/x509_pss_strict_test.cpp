/*
 * hbox 单元测试
 * RSA-PSS SPKI/PKCS#8约束、CMS证书验签测试。
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vector>
#include "hbox.h"
#include "x509_strict_pki_vectors.h"

static bool pss_test_decode(const char *hex,size_t binary_length,std::vector<uint8_t> &out)
{
    if(hex==NULL)
    {
        return false;
    }
    size_t hex_length=strlen(hex);
    if(hex_length!=(binary_length*2U))
    {
        return false;
    }
    out.assign(binary_length,0U);
    for(size_t i=0; i<out.size(); i++)
    {
        unsigned int value=0;
        if(sscanf(&hex[i*2U],"%2x",&value)!=1)
        {
            return false;
        }
        out[i]=(uint8_t)value;
    }
    return true;
}

static std::vector<uint8_t> pss_test_tlv(uint8_t tag,const std::vector<uint8_t> &content)
{
    std::vector<uint8_t> out;
    out.push_back(tag);
    size_t length=content.size();
    if(length<128U)
    {
        out.push_back((uint8_t)length);
    }
    else if(length<256U)
    {
        out.push_back(0x81U);
        out.push_back((uint8_t)length);
    }
    else
    {
        out.push_back(0x82U);
        out.push_back((uint8_t)(length>>8));
        out.push_back((uint8_t)length);
    }
    out.insert(out.end(),content.begin(),content.end());
    return out;
}

static void pss_test_append(std::vector<uint8_t> &left,const std::vector<uint8_t> &right)
{
    left.insert(left.end(),right.begin(),right.end());
}

static std::vector<uint8_t> pss_test_hash_alg(const std::vector<uint8_t> &oid)
{
    std::vector<uint8_t> content=pss_test_tlv(0x06,oid);
    pss_test_append(content,pss_test_tlv(0x05,std::vector<uint8_t>()));
    return pss_test_tlv(0x30,content);
}

static std::vector<uint8_t> pss_test_algorithm(const std::vector<uint8_t> &hash_oid,
        const std::vector<uint8_t> &mgf_oid,size_t salt_length)
{
    static const uint8_t oid_rsa_pss[]={0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x01,0x0A};
    static const uint8_t oid_mgf1[]={0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x01,0x08};
    std::vector<uint8_t> params_content;
    pss_test_append(params_content,pss_test_tlv(0xA0,pss_test_hash_alg(hash_oid)));
    std::vector<uint8_t> mgf_alg=pss_test_tlv(0x06,std::vector<uint8_t>(oid_mgf1,oid_mgf1+sizeof(oid_mgf1)));
    pss_test_append(mgf_alg,pss_test_hash_alg(mgf_oid));
    pss_test_append(params_content,pss_test_tlv(0xA1,pss_test_tlv(0x30,mgf_alg)));
    if(salt_length!=20U)
    {
        std::vector<uint8_t> integer_content;
        if(salt_length<128U)
        {
            integer_content.push_back((uint8_t)salt_length);
        }
        else
        {
            integer_content.push_back(0);
            integer_content.push_back((uint8_t)(salt_length>>8));
            integer_content.push_back((uint8_t)salt_length);
        }
        pss_test_append(params_content,pss_test_tlv(0xA2,pss_test_tlv(0x02,integer_content)));
    }
    std::vector<uint8_t> algorithm_content=pss_test_tlv(0x06,std::vector<uint8_t>(oid_rsa_pss,oid_rsa_pss+sizeof(oid_rsa_pss)));
    pss_test_append(algorithm_content,pss_test_tlv(0x30,params_content));
    return pss_test_tlv(0x30,algorithm_content);
}

static const std::vector<uint8_t> pss_test_sha256_oid={0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x02,0x01};
static const std::vector<uint8_t> pss_test_sha512_oid={0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x02,0x03};
static const uint8_t pss_test_rsa_sha256_alg[]={0x30,0x0D,0x06,0x09,0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x01,0x0B,0x05,0x00};

static bool pss_test_int_value(const hasn1_file_pem_slice_t *slice,std::vector<uint8_t> &out)
{
    hasn1_file_pem_slice_t raw;
    if(!hasn1_file_pem_slice_value(slice,&raw) || (raw.length==0U))
    {
        return false;
    }
    size_t offset=0;
    while((offset+1U<raw.length) && (raw.data[offset]==0))
    {
        offset++;
    }
    out.assign(raw.data+offset,raw.data+raw.length);
    return !out.empty();
}

struct pss_test_key_t
{
    std::vector<uint8_t> pkcs8;
    std::vector<uint8_t> n;
    std::vector<uint8_t> e;
    std::vector<uint8_t> d;
    hx509_private_key_t key;

    bool load(const char *hex,size_t hex_length)
    {
        if(!pss_test_decode(hex,hex_length,pkcs8))
        {
            return false;
        }
        hasn1_file_pem_object_t object;
        if(!hasn1_file_pem_parse_object(pkcs8.data(),pkcs8.size(),"PRIVATE KEY",&object,NULL,NULL)
                || (object.type!=HASN1_FILE_PEM_OBJECT_TYPE_PRIVATE_KEY))
        {
            return false;
        }
        if(!pss_test_int_value(&object.data.rsa_private_key.modulus,n)
                || !pss_test_int_value(&object.data.rsa_private_key.public_exponent,e)
                || !pss_test_int_value(&object.data.rsa_private_key.private_exponent,d))
        {
            return false;
        }
        memset(&key,0,sizeof(key));
        key.rsa_n=n.data();
        key.rsa_n_length=n.size();
        key.rsa_e=e.data();
        key.rsa_e_length=e.size();
        key.rsa_d=d.data();
        key.rsa_d_length=d.size();
        return true;
    }

    bool sign_pkcs1(const uint8_t *message,size_t message_length,std::vector<uint8_t> &signature)
    {
        uint8_t buffer[256];
        size_t length=sizeof(buffer);
        memset(&key.pss_hash,0,sizeof(key.pss_hash));
        key.pss_mgf1_hash=(hpss_hash_algorithm_t)0;
        key.pss_salt_length=0;
        if(!hx509_tbs_sign(HX509_SIGNATURE_ALGORITHM_RSA_SHA256,message,message_length,&key,buffer,&length))
        {
            return false;
        }
        signature.assign(buffer,buffer+length);
        return true;
    }

    bool sign_pss(const uint8_t *message,size_t message_length,hpss_hash_algorithm_t hash,
            hpss_hash_algorithm_t mgf_hash,size_t salt_length,std::vector<uint8_t> &signature)
    {
        uint8_t buffer[256];
        uint8_t salt[64];
        size_t length=sizeof(buffer);
        key.pss_hash=hash;
        key.pss_mgf1_hash=mgf_hash;
        key.pss_salt_length=salt_length;
        if(salt_length>sizeof(salt))
        {
            return false;
        }
        for(size_t i=0; i<salt_length; i++)
        {
            salt[i]=(uint8_t)(i+1U);
        }
        if(!hx509_tbs_sign_pss_ex(HX509_SIGNATURE_ALGORITHM_RSA_PSS,message,message_length,
                &key,salt,salt_length,buffer,&length))
        {
            return false;
        }
        signature.assign(buffer,buffer+length);
        return true;
    }
};

static bool pss_test_verify(const std::vector<uint8_t> &spki,const std::vector<uint8_t> &algorithm,
        const std::vector<uint8_t> &signature,const uint8_t *message,size_t message_length)
{
    return hx509_public_key_verify(spki.data(),spki.size(),algorithm.data(),algorithm.size(),
            signature.data(),signature.size(),message,message_length);
}

static hpkcs7_status_t pss_test_cms_verify(const std::vector<uint8_t> &der,
        const uint8_t *detached_content=NULL,size_t detached_content_length=0)
{
    hpkcs7_signed_data_t data;
    hpkcs7_status_t status=hpkcs7_signed_data_parse(der.data(),der.size(),NULL,&data);
    if(status!=HPKCS7_OK)
    {
        return status;
    }
    hpkcs7_signed_data_verify_options_t options;
    memset(&options,0,sizeof(options));
    options.detached_content=detached_content;
    options.detached_content_length=detached_content_length;
    status=hpkcs7_signed_data_verify(&data,detached_content!=NULL?&options:NULL,NULL);
    hpkcs7_signed_data_free(&data);
    return status;
}

static bool pss_test_cms_sign_and_verify(const std::vector<uint8_t> &cert,pss_test_key_t &key,
        hx509_signature_algorithm_t algorithm,hx509_digest_algorithm_t digest,
        const uint8_t *content,size_t content_length,hpkcs7_status_t expected)
{
    hpkcs7_signer_params_t signer;
    memset(&signer,0,sizeof(signer));
    signer.certificate=cert.data();
    signer.certificate_length=cert.size();
    signer.private_key=&key.key;
    signer.signature_algorithm=algorithm;
    signer.digest_algorithm=digest;
    signer.identifier_type=HPKCS7_SIGNER_IDENTIFIER_ISSUER_AND_SERIAL;
    hpkcs7_signed_data_sign_params_t params;
    memset(&params,0,sizeof(params));
    params.content=content;
    params.content_length=content_length;
    params.signers=&signer;
    params.signer_count=1;
    hpkcs7_signed_data_t signed_data;
    hpkcs7_status_t status=hpkcs7_signed_data_sign(&params,&signed_data,NULL);
    if(status!=HPKCS7_OK)
    {
        return false;
    }
    size_t length=0;
    status=hpkcs7_signed_data_encode(&signed_data,NULL,0,&length,NULL);
    bool ok=(status==HPKCS7_OK);
    std::vector<uint8_t> encoded;
    if(ok)
    {
        encoded.resize(length);
        status=hpkcs7_signed_data_encode(&signed_data,encoded.data(),encoded.size(),&length,NULL);
        ok=(status==HPKCS7_OK);
    }
    hpkcs7_signed_data_free(&signed_data);
    if(!ok)
    {
        return false;
    }
    status=pss_test_cms_verify(encoded);
    return (status==expected);
}

int x509_pss_strict_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;
    static const uint8_t message[]="RSA-PSS SPKI and CMS verification";
    size_t message_length=sizeof(message)-1U;

    pss_test_key_t restricted;
    pss_test_key_t unrestricted;
    std::vector<uint8_t> restricted_spki;
    std::vector<uint8_t> restricted_cert;
    std::vector<uint8_t> cms_pss;
    std::vector<uint8_t> unrestricted_spki;
    ok=ok && restricted.load(x509_vec_pss_restricted_pkcs8,x509_vec_pss_restricted_pkcs8_length);
    ok=ok && unrestricted.load(x509_vec_pss_unrestricted_pkcs8,x509_vec_pss_unrestricted_pkcs8_length);
    ok=ok && pss_test_decode(x509_vec_pss_restricted_spki,x509_vec_pss_restricted_spki_length,restricted_spki);
    ok=ok && pss_test_decode(x509_vec_pss_restricted_cert,x509_vec_pss_restricted_cert_length,restricted_cert);
    ok=ok && pss_test_decode(x509_vec_cms_pss,x509_vec_cms_pss_length,cms_pss);
    ok=ok && pss_test_decode(x509_vec_pss_unrestricted_spki,x509_vec_pss_unrestricted_spki_length,unrestricted_spki);
    if(!ok)
    {
        printf("hcrypto x509 pss strict: vector decode failed\r\n");
        return 1;
    }

    /* PSS SPKI拒绝PKCS#1 v1.5签名 */
    {
        std::vector<uint8_t> signature;
        bool signed_ok=restricted.sign_pkcs1(message,message_length,signature);
        std::vector<uint8_t> pkcs1_alg(pss_test_rsa_sha256_alg,pss_test_rsa_sha256_alg+sizeof(pss_test_rsa_sha256_alg));
        bool rejected=!pss_test_verify(restricted_spki,pkcs1_alg,signature,message,message_length);
        printf("hcrypto x509 pss strict: spki pkcs1 reject=%d\r\n",(int)(signed_ok&&rejected));
        ok=signed_ok&&rejected&&ok;
    }

    /* PSS SPKI匹配参数成功、盐长度规则与参数不匹配拒绝 */
    {
        std::vector<uint8_t> signature;
        std::vector<uint8_t> alg=pss_test_algorithm(pss_test_sha256_oid,pss_test_sha256_oid,32);
        bool signed_ok=restricted.sign_pss(message,message_length,HPSS_HASH_SHA256,HPSS_HASH_SHA256,32,signature);
        bool match=signed_ok&&pss_test_verify(restricted_spki,alg,signature,message,message_length);

        std::vector<uint8_t> alg16=pss_test_algorithm(pss_test_sha256_oid,pss_test_sha256_oid,16);
        std::vector<uint8_t> sig16;
        bool signed16=restricted.sign_pss(message,message_length,HPSS_HASH_SHA256,HPSS_HASH_SHA256,16,sig16);
        bool short_reject=signed16&&!pss_test_verify(restricted_spki,alg16,sig16,message,message_length);

        std::vector<uint8_t> alg48=pss_test_algorithm(pss_test_sha256_oid,pss_test_sha256_oid,48);
        std::vector<uint8_t> sig48;
        bool signed48=restricted.sign_pss(message,message_length,HPSS_HASH_SHA256,HPSS_HASH_SHA256,48,sig48);
        bool long_accept=signed48&&pss_test_verify(restricted_spki,alg48,sig48,message,message_length);

        std::vector<uint8_t> alg512=pss_test_algorithm(pss_test_sha512_oid,pss_test_sha512_oid,32);
        std::vector<uint8_t> sig512;
        bool signed512=restricted.sign_pss(message,message_length,HPSS_HASH_SHA512,HPSS_HASH_SHA512,32,sig512);
        bool hash_reject=signed512&&!pss_test_verify(restricted_spki,alg512,sig512,message,message_length);

        std::vector<uint8_t> alg_mgf512=pss_test_algorithm(pss_test_sha256_oid,pss_test_sha512_oid,32);
        std::vector<uint8_t> sig_mgf512;
        bool signed_mgf512=restricted.sign_pss(message,message_length,HPSS_HASH_SHA256,HPSS_HASH_SHA512,32,sig_mgf512);
        bool mgf_reject=signed_mgf512&&!pss_test_verify(restricted_spki,alg_mgf512,sig_mgf512,message,message_length);

        bool result=match&&short_reject&&long_accept&&hash_reject&&mgf_reject;
        printf("hcrypto x509 pss strict: spki params match=%d short=%d long=%d hash=%d mgf=%d\r\n",
               (int)match,(int)short_reject,(int)long_accept,(int)hash_reject,(int)mgf_reject);
        ok=result&&ok;
    }

    /* 无参数PSS SPKI仍限制为PSS，但不限制参数 */
    {
        std::vector<uint8_t> signature;
        bool pkcs1_ok=unrestricted.sign_pkcs1(message,message_length,signature);
        std::vector<uint8_t> pkcs1_alg(pss_test_rsa_sha256_alg,pss_test_rsa_sha256_alg+sizeof(pss_test_rsa_sha256_alg));
        bool pkcs1_reject=pkcs1_ok&&!pss_test_verify(unrestricted_spki,pkcs1_alg,signature,message,message_length);

        std::vector<uint8_t> pss_alg=pss_test_algorithm(pss_test_sha512_oid,pss_test_sha512_oid,32);
        bool pss_ok=unrestricted.sign_pss(message,message_length,HPSS_HASH_SHA512,HPSS_HASH_SHA512,32,signature);
        bool pss_accept=pss_ok&&pss_test_verify(unrestricted_spki,pss_alg,signature,message,message_length);
        printf("hcrypto x509 pss strict: spki absent params pkcs1-reject=%d pss-accept=%d\r\n",
               (int)pkcs1_reject,(int)pss_accept);
        ok=pkcs1_reject&&pss_accept&&ok;
    }

    /* PSS证书自验签与CMS PSS证书验签 */
    {
        bool cert_ok=hx509_certificate_verify_self(restricted_cert.data(),restricted_cert.size());
        static const uint8_t cms_content[]="cms pss content\n";
        hpkcs7_status_t cms_status=pss_test_cms_verify(cms_pss,cms_content,sizeof(cms_content)-1U);
        printf("hcrypto x509 pss strict: cert self=%d cms pss=%d\r\n",(int)cert_ok,(int)cms_status);
        ok=cert_ok&&(cms_status==HPKCS7_OK)&&ok;
    }

    /* CMS签名算法与PSS SPKI约束冲突时拒绝 */
    {
        static const uint8_t content[]="cms pss constraint content";
        restricted.key.pss_hash=(hpss_hash_algorithm_t)0;
        restricted.key.pss_mgf1_hash=(hpss_hash_algorithm_t)0;
        restricted.key.pss_salt_length=0;
        bool pkcs1_reject=pss_test_cms_sign_and_verify(restricted_cert,restricted,
                HX509_SIGNATURE_ALGORITHM_RSA_SHA256,HX509_DIGEST_ALGORITHM_SHA256,
                content,sizeof(content)-1U,HPKCS7_ERROR_INVALID_SIGNATURE);

        restricted.key.pss_hash=HPSS_HASH_SHA256;
        restricted.key.pss_mgf1_hash=HPSS_HASH_SHA256;
        restricted.key.pss_salt_length=32;
        bool pss_accept=pss_test_cms_sign_and_verify(restricted_cert,restricted,
                HX509_SIGNATURE_ALGORITHM_RSA_PSS,HX509_DIGEST_ALGORITHM_SHA256,
                content,sizeof(content)-1U,HPKCS7_OK);

        restricted.key.pss_hash=HPSS_HASH_SHA512;
        restricted.key.pss_mgf1_hash=HPSS_HASH_SHA512;
        restricted.key.pss_salt_length=32;
        bool hash_reject=pss_test_cms_sign_and_verify(restricted_cert,restricted,
                HX509_SIGNATURE_ALGORITHM_RSA_PSS,HX509_DIGEST_ALGORITHM_SHA512,
                content,sizeof(content)-1U,HPKCS7_ERROR_INVALID_SIGNATURE);

        restricted.key.pss_hash=HPSS_HASH_SHA256;
        restricted.key.pss_mgf1_hash=HPSS_HASH_SHA256;
        restricted.key.pss_salt_length=16;
        bool salt_reject=pss_test_cms_sign_and_verify(restricted_cert,restricted,
                HX509_SIGNATURE_ALGORITHM_RSA_PSS,HX509_DIGEST_ALGORITHM_SHA256,
                content,sizeof(content)-1U,HPKCS7_ERROR_INVALID_SIGNATURE);

        bool result=pkcs1_reject&&pss_accept&&hash_reject&&salt_reject;
        printf("hcrypto x509 pss strict: cms constraint pkcs1=%d pss=%d hash=%d salt=%d\r\n",
               (int)pkcs1_reject,(int)pss_accept,(int)hash_reject,(int)salt_reject);
        ok=result&&ok;
    }

    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return x509_pss_strict_test(argc,argv);
}
