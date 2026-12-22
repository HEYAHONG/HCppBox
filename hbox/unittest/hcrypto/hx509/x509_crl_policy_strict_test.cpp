/*
 * hbox 单元测试
 * X.509增量CRL/removeFromCRL与路径显式策略约束测试。
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vector>
#include "hbox.h"
#include "x509_strict_pki_vectors.h"
#include "../pki_vectors.h"

static bool crl_test_decode(const char *hex,size_t binary_length,std::vector<uint8_t> &out)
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

static std::vector<uint8_t> crl_test_tlv(uint8_t tag,const std::vector<uint8_t> &content)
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

static void crl_test_append(std::vector<uint8_t> &left,const std::vector<uint8_t> &right)
{
    left.insert(left.end(),right.begin(),right.end());
}

static std::vector<uint8_t> crl_test_integer(size_t value)
{
    std::vector<uint8_t> content;
    if(value==0U)
    {
        content.push_back(0);
    }
    else
    {
        std::vector<uint8_t> bytes;
        while(value>0U)
        {
            bytes.insert(bytes.begin(),(uint8_t)(value&0xFFU));
            value>>=8U;
        }
        if((bytes[0]&0x80U)!=0U)
        {
            content.push_back(0);
        }
        content.insert(content.end(),bytes.begin(),bytes.end());
    }
    return crl_test_tlv(0x02,content);
}

static std::vector<uint8_t> crl_test_time(const char *text,bool generalized)
{
    std::vector<uint8_t> value((const uint8_t *)text,(const uint8_t *)text+strlen(text));
    return crl_test_tlv(generalized?0x18U:0x17U,value);
}

static std::vector<uint8_t> crl_test_extension(const uint8_t *oid,size_t oid_length,bool critical,
        const std::vector<uint8_t> &value)
{
    std::vector<uint8_t> content=crl_test_tlv(0x06,std::vector<uint8_t>(oid,oid+oid_length));
    if(critical)
    {
        content.push_back(0x01);
        content.push_back(0x01);
        content.push_back(0xFF);
    }
    crl_test_append(content,crl_test_tlv(0x04,value));
    return crl_test_tlv(0x30,content);
}

static const uint8_t crl_test_rsa_sha256_alg[]={0x30,0x0D,0x06,0x09,0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x01,0x0B,0x05,0x00};
static const uint8_t crl_test_oid_crl_number[]={0x55,0x1D,0x14};
static const uint8_t crl_test_oid_delta_indicator[]={0x55,0x1D,0x1B};
static const uint8_t crl_test_oid_reason_code[]={0x55,0x1D,0x15};

struct crl_test_options_t
{
    bool has_crl_number;
    size_t crl_number;
    bool has_delta_indicator;
    size_t base_crl_number;
    bool has_revoked_entry;
    size_t revoked_serial;
    int reason;
    const char *revocation_time;
    const char *this_update;
    const char *next_update;
    bool this_update_generalized;
    bool next_update_generalized;
};

static bool crl_test_decode_any(const char *hex,std::vector<uint8_t> &out)
{
    if(hex==NULL)
    {
        return false;
    }
    size_t hex_length=strlen(hex);
    if((hex_length%2U)!=0U)
    {
        return false;
    }
    return crl_test_decode(hex,hex_length/2U,out);
}

static std::vector<uint8_t> crl_test_build(const std::vector<uint8_t> &ca_issuer,
        const std::vector<uint8_t> &ca_n,const std::vector<uint8_t> &ca_d,
        const crl_test_options_t &options,const std::vector<uint8_t> &extra_extensions=std::vector<uint8_t>())
{
    crl_test_options_t opt=options;
    if(opt.this_update==NULL) opt.this_update="270101000000Z";
    if(opt.next_update==NULL) opt.next_update="280101000000Z";
    std::vector<uint8_t> tbs_content;
    crl_test_append(tbs_content,crl_test_integer(1));
    crl_test_append(tbs_content,std::vector<uint8_t>(crl_test_rsa_sha256_alg,
            crl_test_rsa_sha256_alg+sizeof(crl_test_rsa_sha256_alg)));
    crl_test_append(tbs_content,ca_issuer);
    crl_test_append(tbs_content,crl_test_time(opt.this_update,opt.this_update_generalized));
    crl_test_append(tbs_content,crl_test_time(opt.next_update,opt.next_update_generalized));
    if(opt.has_revoked_entry)
    {
        std::vector<uint8_t> entry_content=crl_test_integer(opt.revoked_serial);
        const char *revocation_time=(opt.revocation_time!=NULL)?opt.revocation_time:opt.this_update;
        crl_test_append(entry_content,crl_test_time(revocation_time,opt.this_update_generalized));
        if(opt.reason>=0)
        {
            std::vector<uint8_t> reason_value=crl_test_tlv(0x0A,std::vector<uint8_t>{(uint8_t)opt.reason});
            std::vector<uint8_t> entry_extensions=crl_test_extension(crl_test_oid_reason_code,
                    sizeof(crl_test_oid_reason_code),false,reason_value);
            crl_test_append(entry_content,crl_test_tlv(0x30,entry_extensions));
        }
        crl_test_append(tbs_content,crl_test_tlv(0x30,crl_test_tlv(0x30,entry_content)));
    }
    std::vector<uint8_t> extensions_content;
    if(opt.has_crl_number)
    {
        std::vector<uint8_t> integer=crl_test_integer(opt.crl_number);
        crl_test_append(extensions_content,crl_test_extension(crl_test_oid_crl_number,
                sizeof(crl_test_oid_crl_number),false,integer));
    }
    if(opt.has_delta_indicator)
    {
        std::vector<uint8_t> integer=crl_test_integer(opt.base_crl_number);
        crl_test_append(extensions_content,crl_test_extension(crl_test_oid_delta_indicator,
                sizeof(crl_test_oid_delta_indicator),true,integer));
    }
    if(!extra_extensions.empty())
    {
        crl_test_append(extensions_content,extra_extensions);
    }
    if(!extensions_content.empty())
    {
        crl_test_append(tbs_content,crl_test_tlv(0xA0,crl_test_tlv(0x30,extensions_content)));
    }
    std::vector<uint8_t> tbs=crl_test_tlv(0x30,tbs_content);
    hx509_private_key_t key;
    memset(&key,0,sizeof(key));
    key.rsa_n=ca_n.data();
    key.rsa_n_length=ca_n.size();
    key.rsa_d=ca_d.data();
    key.rsa_d_length=ca_d.size();
    uint8_t signature[256];
    size_t signature_length=sizeof(signature);
    if(!hx509_tbs_sign(HX509_SIGNATURE_ALGORITHM_RSA_SHA256,tbs.data(),tbs.size(),
            &key,signature,&signature_length))
    {
        return std::vector<uint8_t>();
    }
    std::vector<uint8_t> bit_string_value(1,0);
    bit_string_value.insert(bit_string_value.end(),signature,signature+signature_length);
    std::vector<uint8_t> crl_content=tbs;
    crl_test_append(crl_content,std::vector<uint8_t>(crl_test_rsa_sha256_alg,
            crl_test_rsa_sha256_alg+sizeof(crl_test_rsa_sha256_alg)));
    crl_test_append(crl_content,crl_test_tlv(0x03,bit_string_value));
    return crl_test_tlv(0x30,crl_content);
}

static bool crl_test_slice_int(const hasn1_file_pem_slice_t *slice,std::vector<uint8_t> &out)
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

struct crl_test_env_t
{
    std::vector<uint8_t> ca_der;
    std::vector<uint8_t> ca_key_der;
    std::vector<uint8_t> leaf_der;
    std::vector<uint8_t> ca_issuer;
    std::vector<uint8_t> ca_spki;
    std::vector<uint8_t> ca_n;
    std::vector<uint8_t> ca_d;
    bool load()
    {
        if(!crl_test_decode(x509_vec_ca,x509_vec_ca_length,ca_der)
                || !crl_test_decode(x509_vec_ca_key_pkcs8,x509_vec_ca_key_pkcs8_length,ca_key_der)
                || !crl_test_decode(x509_vec_leaf,x509_vec_leaf_length,leaf_der))
        {
            return false;
        }
        hasn1_file_pem_object_t cert;
        if(!hasn1_file_pem_parse_object(ca_der.data(),ca_der.size(),"CERTIFICATE",&cert,NULL,NULL)
                || (cert.type!=HASN1_FILE_PEM_OBJECT_TYPE_CERTIFICATE))
        {
            return false;
        }
        ca_issuer.assign(cert.data.certificate.issuer.data,
                cert.data.certificate.issuer.data+cert.data.certificate.issuer.length);
        ca_spki.assign(cert.data.certificate.subject_public_key_info.data,
                cert.data.certificate.subject_public_key_info.data+cert.data.certificate.subject_public_key_info.length);
        hasn1_file_pem_object_t key_object;
        if(!hasn1_file_pem_parse_object(ca_key_der.data(),ca_key_der.size(),"PRIVATE KEY",&key_object,NULL,NULL)
                || (key_object.type!=HASN1_FILE_PEM_OBJECT_TYPE_PRIVATE_KEY))
        {
            return false;
        }
        return crl_test_slice_int(&key_object.data.rsa_private_key.modulus,ca_n)
               && crl_test_slice_int(&key_object.data.rsa_private_key.private_exponent,ca_d);
    }
};

static bool crl_test_check_direct(const crl_test_env_t &env,const std::vector<uint8_t> &crl,
        int64_t time,bool expect_result,bool expect_revoked)
{
    bool revoked=false;
    bool result=hx509_certificate_check_crl_at(env.leaf_der.data(),env.leaf_der.size(),
            crl.data(),crl.size(),env.ca_spki.data(),env.ca_spki.size(),time,&revoked);
    return (result==expect_result) && (revoked==expect_revoked);
}

static bool crl_test_check_delta(const crl_test_env_t &env,const std::vector<uint8_t> &base,
        const std::vector<uint8_t> &delta,int64_t time,bool expect_result,bool expect_revoked)
{
    bool revoked=false;
    bool result=hx509_certificate_check_crl_delta_at(env.leaf_der.data(),env.leaf_der.size(),
            base.data(),base.size(),delta.data(),delta.size(),
            env.ca_spki.data(),env.ca_spki.size(),time,&revoked);
    return (result==expect_result) && (revoked==expect_revoked);
}

static bool crl_test_check_status(const crl_test_env_t &env,const std::vector<uint8_t> &crl,
        uint8_t serial_hi,uint8_t serial_lo,hasn1_x509_crl_entry_status_t expected)
{
    uint8_t serial[2]={serial_hi,serial_lo};
    hasn1_x509_crl_entry_status_t status=HASN1_X509_CRL_ENTRY_NOT_LISTED;
    if(!hasn1_x509_crl_entry_status(crl.data(),crl.size(),serial,sizeof(serial),&status))
    {
        return false;
    }
    bool revoked=false;
    if(!hasn1_x509_crl_is_revoked(crl.data(),crl.size(),serial,sizeof(serial),&revoked))
    {
        return false;
    }
    return (status==expected) && (revoked==(expected==HASN1_X509_CRL_ENTRY_REVOKED));
}

static bool crl_test_path(const crl_test_env_t &env,const std::vector<uint8_t> *base,
        const std::vector<uint8_t> *delta,int64_t time,hx509_path_validation_result_t expected)
{
    hx509_certificate_der_t anchor={env.ca_der.data(),env.ca_der.size()};
    hx509_certificate_der_t crls[1]={{NULL,0}};
    hx509_certificate_der_t deltas[1]={{NULL,0}};
    hx509_path_validation_params_t params;
    memset(&params,0,sizeof(params));
    params.trust_anchors=&anchor;
    params.trust_anchor_count=1;
    params.validation_time=time;
    params.revocation_mode=HX509_REVOCATION_MODE_CRL;
    if(base!=NULL)
    {
        crls[0].der=base->data();
        crls[0].length=base->size();
        params.crls=crls;
        params.crl_count=1;
    }
    if(delta!=NULL)
    {
        deltas[0].der=delta->data();
        deltas[0].length=delta->size();
        params.delta_crls=deltas;
        params.delta_crl_count=1;
    }
    hx509_path_validation_result_t result=hx509_path_validate(env.leaf_der.data(),env.leaf_der.size(),
            NULL,0,&params);
    return result==expected;
}

static bool policy_test_path(const char *name,const std::vector<uint8_t> &leaf,
        const std::vector<std::vector<uint8_t>> &intermediates,
        const std::vector<uint8_t> &anchor,
        const std::vector<std::vector<uint8_t>> &initial_policies,
        bool initial_explicit,hx509_path_validation_result_t expected)
{
    std::vector<hx509_certificate_der_t> anchors(1);
    anchors[0].der=anchor.data();
    anchors[0].length=anchor.size();
    std::vector<hx509_certificate_der_t> inters(intermediates.size());
    for(size_t i=0; i<intermediates.size(); i++)
    {
        inters[i].der=intermediates[i].data();
        inters[i].length=intermediates[i].size();
    }
    std::vector<hx509_policy_oid_t> policies(initial_policies.size());
    for(size_t i=0; i<initial_policies.size(); i++)
    {
        policies[i].oid=initial_policies[i].data();
        policies[i].length=initial_policies[i].size();
    }
    hx509_path_validation_params_t params;
    memset(&params,0,sizeof(params));
    params.trust_anchors=anchors.data();
    params.trust_anchor_count=anchors.size();
    params.validation_time=(int64_t)1798761600;
    params.initial_explicit_policy=initial_explicit;
    params.initial_policies=policies.empty()?NULL:policies.data();
    params.initial_policy_count=policies.size();
    hx509_path_validation_result_t result=hx509_path_validate(leaf.data(),leaf.size(),
            inters.empty()?NULL:inters.data(),inters.size(),&params);
    bool ok=(result==expected);
    if(!ok)
    {
        printf("hcrypto x509 policy strict: FAIL %s result=%d expected=%d\r\n",
               name,(int)result,(int)expected);
    }
    return ok;
}

static bool ocsp_test_make_response(const crl_test_env_t &env,const char *this_time,
        const char *next_time,std::vector<uint8_t> &response)
{
    hasn1_file_pem_object_t ca_cert;
    if(!hasn1_file_pem_parse_object(env.ca_der.data(),env.ca_der.size(),"CERTIFICATE",&ca_cert,NULL,NULL)
            || (ca_cert.type!=HASN1_FILE_PEM_OBJECT_TYPE_CERTIFICATE))
    {
        return false;
    }
    hasn1_file_pem_object_t leaf_cert;
    if(!hasn1_file_pem_parse_object(env.leaf_der.data(),env.leaf_der.size(),"CERTIFICATE",&leaf_cert,NULL,NULL)
            || (leaf_cert.type!=HASN1_FILE_PEM_OBJECT_TYPE_CERTIFICATE))
    {
        return false;
    }
    hasn1_file_pem_object_t ca_key_object;
    if(!hasn1_file_pem_parse_object(ca_cert.data.certificate.subject_public_key_info.data,
            ca_cert.data.certificate.subject_public_key_info.length,"PUBLIC KEY",&ca_key_object,NULL,NULL)
            || (ca_key_object.type!=HASN1_FILE_PEM_OBJECT_TYPE_PUBLIC_KEY))
    {
        return false;
    }
    hasn1_file_pem_slice_t public_key_raw;
    if(!hasn1_file_pem_slice_value(&ca_key_object.data.pkey.public_key,&public_key_raw)
            || (public_key_raw.length<2U) || (public_key_raw.data[0]!=0))
    {
        return false;
    }
    const uint8_t *public_key=public_key_raw.data+1;
    size_t public_key_length=public_key_raw.length-1U;
    uint8_t name_hash[20];
    uint8_t key_hash[20];
    if((hsha1_sha(ca_cert.data.certificate.subject.data,ca_cert.data.certificate.subject.length,name_hash)!=0)
            || (hsha1_sha(public_key,public_key_length,key_hash)!=0))
    {
        return false;
    }
    static const uint8_t oid_sha1[]={0x2B,0x0E,0x03,0x02,0x1A};
    static const uint8_t oid_basic[]={0x2B,0x06,0x01,0x05,0x05,0x07,0x30,0x01,0x01};
    std::vector<uint8_t> sha1_alg_content=crl_test_tlv(0x06,std::vector<uint8_t>(oid_sha1,oid_sha1+sizeof(oid_sha1)));
    crl_test_append(sha1_alg_content,crl_test_tlv(0x05,std::vector<uint8_t>()));
    std::vector<uint8_t> cert_id_content=crl_test_tlv(0x30,sha1_alg_content);
    crl_test_append(cert_id_content,crl_test_tlv(0x04,std::vector<uint8_t>(name_hash,name_hash+sizeof(name_hash))));
    crl_test_append(cert_id_content,crl_test_tlv(0x04,std::vector<uint8_t>(key_hash,key_hash+sizeof(key_hash))));
    crl_test_append(cert_id_content,std::vector<uint8_t>(
            leaf_cert.data.certificate.serial_number.data,
            leaf_cert.data.certificate.serial_number.data+leaf_cert.data.certificate.serial_number.length));
    std::vector<uint8_t> single_content=crl_test_tlv(0x30,cert_id_content);
    single_content.push_back(0x80);
    single_content.push_back(0x00);
    crl_test_append(single_content,crl_test_time(this_time,true));
    if(next_time!=NULL)
    {
        crl_test_append(single_content,crl_test_tlv(0xA0,crl_test_time(next_time,true)));
    }
    std::vector<uint8_t> responses=crl_test_tlv(0x30,crl_test_tlv(0x30,single_content));
    std::vector<uint8_t> tbs_content=crl_test_tlv(0xA1,
            std::vector<uint8_t>(ca_cert.data.certificate.subject.data,
                    ca_cert.data.certificate.subject.data+ca_cert.data.certificate.subject.length));
    crl_test_append(tbs_content,crl_test_time(this_time,true));
    crl_test_append(tbs_content,responses);
    std::vector<uint8_t> tbs=crl_test_tlv(0x30,tbs_content);
    hx509_private_key_t key;
    memset(&key,0,sizeof(key));
    key.rsa_n=env.ca_n.data();
    key.rsa_n_length=env.ca_n.size();
    key.rsa_d=env.ca_d.data();
    key.rsa_d_length=env.ca_d.size();
    uint8_t signature[256];
    size_t signature_length=sizeof(signature);
    if(!hx509_tbs_sign(HX509_SIGNATURE_ALGORITHM_RSA_SHA256,tbs.data(),tbs.size(),
            &key,signature,&signature_length))
    {
        return false;
    }
    std::vector<uint8_t> bit_string_value(1,0);
    bit_string_value.insert(bit_string_value.end(),signature,signature+signature_length);
    std::vector<uint8_t> basic_content=tbs;
    crl_test_append(basic_content,std::vector<uint8_t>(crl_test_rsa_sha256_alg,
            crl_test_rsa_sha256_alg+sizeof(crl_test_rsa_sha256_alg)));
    crl_test_append(basic_content,crl_test_tlv(0x03,bit_string_value));
    std::vector<uint8_t> basic=crl_test_tlv(0x30,basic_content);
    std::vector<uint8_t> response_bytes_content=crl_test_tlv(0x06,
            std::vector<uint8_t>(oid_basic,oid_basic+sizeof(oid_basic)));
    crl_test_append(response_bytes_content,crl_test_tlv(0x04,basic));
    std::vector<uint8_t> response_bytes=crl_test_tlv(0x30,response_bytes_content);
    std::vector<uint8_t> response_content=crl_test_tlv(0x0A,std::vector<uint8_t>{0});
    crl_test_append(response_content,crl_test_tlv(0xA0,response_bytes));
    response=crl_test_tlv(0x30,response_content);
    return true;
}

static bool ocsp_test_make_delegated_response(const crl_test_env_t &env,
        const std::vector<uint8_t> &responder_cert,
        const std::vector<uint8_t> &responder_n,const std::vector<uint8_t> &responder_d,
        const char *this_time,const char *next_time,std::vector<uint8_t> &response)
{
    hasn1_file_pem_object_t ca_cert;
    if(!hasn1_file_pem_parse_object(env.ca_der.data(),env.ca_der.size(),"CERTIFICATE",&ca_cert,NULL,NULL)
            || (ca_cert.type!=HASN1_FILE_PEM_OBJECT_TYPE_CERTIFICATE))
    {
        return false;
    }
    hasn1_file_pem_object_t leaf_cert;
    if(!hasn1_file_pem_parse_object(env.leaf_der.data(),env.leaf_der.size(),"CERTIFICATE",&leaf_cert,NULL,NULL)
            || (leaf_cert.type!=HASN1_FILE_PEM_OBJECT_TYPE_CERTIFICATE))
    {
        return false;
    }
    hasn1_file_pem_object_t ca_key_object;
    if(!hasn1_file_pem_parse_object(ca_cert.data.certificate.subject_public_key_info.data,
            ca_cert.data.certificate.subject_public_key_info.length,"PUBLIC KEY",&ca_key_object,NULL,NULL)
            || (ca_key_object.type!=HASN1_FILE_PEM_OBJECT_TYPE_PUBLIC_KEY))
    {
        return false;
    }
    hasn1_file_pem_slice_t public_key_raw;
    if(!hasn1_file_pem_slice_value(&ca_key_object.data.pkey.public_key,&public_key_raw)
            || (public_key_raw.length<2U) || (public_key_raw.data[0]!=0))
    {
        return false;
    }
    const uint8_t *public_key=public_key_raw.data+1;
    size_t public_key_length=public_key_raw.length-1U;
    uint8_t name_hash[20];
    uint8_t key_hash[20];
    if((hsha1_sha(ca_cert.data.certificate.subject.data,ca_cert.data.certificate.subject.length,name_hash)!=0)
            || (hsha1_sha(public_key,public_key_length,key_hash)!=0))
    {
        return false;
    }
    static const uint8_t oid_sha1[]={0x2B,0x0E,0x03,0x02,0x1A};
    static const uint8_t oid_basic[]={0x2B,0x06,0x01,0x05,0x05,0x07,0x30,0x01,0x01};
    std::vector<uint8_t> sha1_alg_content=crl_test_tlv(0x06,std::vector<uint8_t>(oid_sha1,oid_sha1+sizeof(oid_sha1)));
    crl_test_append(sha1_alg_content,crl_test_tlv(0x05,std::vector<uint8_t>()));
    std::vector<uint8_t> cert_id_content=crl_test_tlv(0x30,sha1_alg_content);
    crl_test_append(cert_id_content,crl_test_tlv(0x04,std::vector<uint8_t>(name_hash,name_hash+sizeof(name_hash))));
    crl_test_append(cert_id_content,crl_test_tlv(0x04,std::vector<uint8_t>(key_hash,key_hash+sizeof(key_hash))));
    crl_test_append(cert_id_content,std::vector<uint8_t>(
            leaf_cert.data.certificate.serial_number.data,
            leaf_cert.data.certificate.serial_number.data+leaf_cert.data.certificate.serial_number.length));
    std::vector<uint8_t> single_content=crl_test_tlv(0x30,cert_id_content);
    single_content.push_back(0x80);
    single_content.push_back(0x00);
    crl_test_append(single_content,crl_test_time(this_time,true));
    if(next_time!=NULL)
    {
        crl_test_append(single_content,crl_test_tlv(0xA0,crl_test_time(next_time,true)));
    }
    std::vector<uint8_t> responses=crl_test_tlv(0x30,crl_test_tlv(0x30,single_content));
    std::vector<uint8_t> tbs_content=crl_test_tlv(0xA1,
            std::vector<uint8_t>(ca_cert.data.certificate.subject.data,
                    ca_cert.data.certificate.subject.data+ca_cert.data.certificate.subject.length));
    crl_test_append(tbs_content,crl_test_time(this_time,true));
    crl_test_append(tbs_content,responses);
    std::vector<uint8_t> tbs=crl_test_tlv(0x30,tbs_content);
    hx509_private_key_t key;
    memset(&key,0,sizeof(key));
    key.rsa_n=responder_n.data();
    key.rsa_n_length=responder_n.size();
    key.rsa_d=responder_d.data();
    key.rsa_d_length=responder_d.size();
    uint8_t signature[256];
    size_t signature_length=sizeof(signature);
    if(!hx509_tbs_sign(HX509_SIGNATURE_ALGORITHM_RSA_SHA256,tbs.data(),tbs.size(),
            &key,signature,&signature_length))
    {
        return false;
    }
    std::vector<uint8_t> bit_string_value(1,0);
    bit_string_value.insert(bit_string_value.end(),signature,signature+signature_length);
    std::vector<uint8_t> basic_content=tbs;
    crl_test_append(basic_content,std::vector<uint8_t>(crl_test_rsa_sha256_alg,
            crl_test_rsa_sha256_alg+sizeof(crl_test_rsa_sha256_alg)));
    crl_test_append(basic_content,crl_test_tlv(0x03,bit_string_value));
    crl_test_append(basic_content,crl_test_tlv(0xA0,crl_test_tlv(0x30,responder_cert)));
    std::vector<uint8_t> basic=crl_test_tlv(0x30,basic_content);
    std::vector<uint8_t> response_bytes_content=crl_test_tlv(0x06,
            std::vector<uint8_t>(oid_basic,oid_basic+sizeof(oid_basic)));
    crl_test_append(response_bytes_content,crl_test_tlv(0x04,basic));
    std::vector<uint8_t> response_bytes=crl_test_tlv(0x30,response_bytes_content);
    std::vector<uint8_t> response_content=crl_test_tlv(0x0A,std::vector<uint8_t>{0});
    crl_test_append(response_content,crl_test_tlv(0xA0,response_bytes));
    response=crl_test_tlv(0x30,response_content);
    return true;
}

static bool ocsp_validation_time_run(const crl_test_env_t &env)
{
    std::vector<uint8_t> responder_cert;
    std::vector<uint8_t> responder_long_cert;
    std::vector<uint8_t> responder_n;
    std::vector<uint8_t> responder_d;
    if(!crl_test_decode(p2_vec_ocsp_responder_cert,p2_vec_ocsp_responder_cert_length,responder_cert)
            || !crl_test_decode(p2_vec_ocsp_responder_long_cert,p2_vec_ocsp_responder_long_cert_length,responder_long_cert)
            || !crl_test_decode_any(p2_vec_ocsp_responder_n,responder_n)
            || !crl_test_decode_any(p2_vec_ocsp_responder_d,responder_d))
    {
        printf("hcrypto x509 ocsp responder: vector decode failed\r\n");
        return false;
    }
    std::vector<uint8_t> response_2025;
    std::vector<uint8_t> response_long;
    if(!ocsp_test_make_delegated_response(env,responder_cert,responder_n,responder_d,
            "20200101000000Z","20350101000000Z",response_2025)
            || !ocsp_test_make_delegated_response(env,responder_long_cert,responder_n,responder_d,
            "20200101000000Z","20350101000000Z",response_long))
    {
        printf("hcrypto x509 ocsp responder: build failed\r\n");
        return false;
    }
    const int64_t t_2024=(int64_t)1718409600;
    const int64_t t_2025=(int64_t)1749945600;
    const int64_t t_2026=(int64_t)1781481600;
    hx509_ocsp_cert_status_t status=HX509_OCSP_STATUS_UNKNOWN;
    bool historical=hx509_certificate_check_ocsp_at(env.leaf_der.data(),env.leaf_der.size(),
            env.ca_der.data(),env.ca_der.size(),response_2025.data(),response_2025.size(),
            t_2025,&status) && (status==HX509_OCSP_STATUS_GOOD);
    status=HX509_OCSP_STATUS_UNKNOWN;
    bool not_yet=hx509_certificate_check_ocsp_at(env.leaf_der.data(),env.leaf_der.size(),
            env.ca_der.data(),env.ca_der.size(),response_2025.data(),response_2025.size(),
            t_2024,&status);
    status=HX509_OCSP_STATUS_UNKNOWN;
    bool expired=hx509_certificate_check_ocsp_at(env.leaf_der.data(),env.leaf_der.size(),
            env.ca_der.data(),env.ca_der.size(),response_2025.data(),response_2025.size(),
            t_2026,&status);
    status=HX509_OCSP_STATUS_UNKNOWN;
    bool now_long=hx509_certificate_check_ocsp_at(env.leaf_der.data(),env.leaf_der.size(),
            env.ca_der.data(),env.ca_der.size(),response_long.data(),response_long.size(),
            0,&status) && (status==HX509_OCSP_STATUS_GOOD);
    bool ok=historical && !not_yet && !expired && now_long;
    printf("hcrypto x509 ocsp responder validation_time=%d\r\n",(int)ok);
    return ok;
}

static bool crl_test_extensions_run(const crl_test_env_t &env)
{
    const int64_t time=(int64_t)1798761600;
    static const uint8_t oid_idp[]={0x55,0x1D,0x1C};
    static const uint8_t oid_unknown[]={0x2A,0x03,0x04};
    crl_test_options_t base_ok_opt;
    memset(&base_ok_opt,0,sizeof(base_ok_opt));
    base_ok_opt.has_crl_number=true;
    base_ok_opt.crl_number=10;
    base_ok_opt.has_revoked_entry=false;
    base_ok_opt.reason=-1;
    base_ok_opt.this_update="270101000000Z";
    base_ok_opt.next_update="280101000000Z";
    crl_test_options_t base_revoked_opt=base_ok_opt;
    base_revoked_opt.has_revoked_entry=true;
    base_revoked_opt.revoked_serial=0x1234;
    base_revoked_opt.reason=1;
    auto check_cert=[&](const std::vector<uint8_t> &cert,const std::vector<uint8_t> &crl,
                        bool expect_result,bool expect_revoked)->bool
    {
        bool revoked=false;
        bool result=hx509_certificate_check_crl_at(cert.data(),cert.size(),
                crl.data(),crl.size(),env.ca_spki.data(),env.ca_spki.size(),time,&revoked);
        return (result==expect_result) && (revoked==expect_revoked);
    };
    auto idp_ext=[&](const std::vector<uint8_t> &content)->std::vector<uint8_t>
    {
        return crl_test_extension(oid_idp,sizeof(oid_idp),true,crl_test_tlv(0x30,content));
    };
    auto make_crl=[&](const crl_test_options_t &opt,const std::vector<uint8_t> &extras)->std::vector<uint8_t>
    {
        return crl_test_build(env.ca_issuer,env.ca_n,env.ca_d,opt,extras);
    };
    bool ok=true;
    {
        std::vector<uint8_t> unknown=crl_test_extension(oid_unknown,sizeof(oid_unknown),true,
                crl_test_tlv(0x05,std::vector<uint8_t>()));
        std::vector<uint8_t> crl=make_crl(base_ok_opt,unknown);
        hasn1_x509_crl_t parsed;
        bool parse_ok=!crl.empty() && !hasn1_x509_crl_parse(crl.data(),crl.size(),&parsed);
        bool check_ok=!crl.empty() && check_cert(env.leaf_der,crl,false,false);
        bool path_ok=!crl.empty() && crl_test_path(env,&crl,NULL,time,HX509_PATH_VALIDATION_ERROR_REVOCATION_UNKNOWN);
        ok=parse_ok&&check_ok&&path_ok&&ok;
    }
    {
        std::vector<uint8_t> integer=crl_test_integer(10);
        std::vector<uint8_t> duplicate=crl_test_extension(crl_test_oid_crl_number,
                sizeof(crl_test_oid_crl_number),false,integer);
        std::vector<uint8_t> crl=make_crl(base_ok_opt,duplicate);
        hasn1_x509_crl_t parsed;
        bool parse_ok=!crl.empty() && !hasn1_x509_crl_parse(crl.data(),crl.size(),&parsed);
        ok=parse_ok&&ok;
    }
    {
        std::vector<uint8_t> content=crl_test_tlv(0x06,
                std::vector<uint8_t>(crl_test_oid_crl_number,crl_test_oid_crl_number+sizeof(crl_test_oid_crl_number)));
        crl_test_append(content,crl_test_tlv(0x04,crl_test_integer(10)));
        crl_test_append(content,crl_test_tlv(0x02,std::vector<uint8_t>{0}));
        std::vector<uint8_t> malformed=crl_test_tlv(0x30,content);
        std::vector<uint8_t> crl=make_crl(base_ok_opt,malformed);
        hasn1_x509_crl_t parsed;
        bool parse_ok=!crl.empty() && !hasn1_x509_crl_parse(crl.data(),crl.size(),&parsed);
        ok=parse_ok&&ok;
    }
    {
        std::vector<uint8_t> crl=make_crl(base_ok_opt,std::vector<uint8_t>());
        if(!crl.empty())
        {
            crl.push_back(0x00);
            hasn1_x509_crl_t parsed;
            ok=(!hasn1_x509_crl_parse(crl.data(),crl.size(),&parsed))&&ok;
        }
    }
    {
        std::vector<uint8_t> indirect=idp_ext(crl_test_tlv(0x84,std::vector<uint8_t>{0xFF}));
        std::vector<uint8_t> crl=make_crl(base_ok_opt,indirect);
        hasn1_x509_crl_t parsed;
        bool parse_ok=!crl.empty() && hasn1_x509_crl_parse(crl.data(),crl.size(),&parsed)
                      && parsed.has_issuing_distribution_point
                      && parsed.issuing_distribution_point.indirect_crl;
        bool check_ok=!crl.empty() && check_cert(env.leaf_der,crl,false,false);
        bool path_ok=!crl.empty() && crl_test_path(env,&crl,NULL,time,HX509_PATH_VALIDATION_ERROR_REVOCATION_UNKNOWN);
        ok=parse_ok&&check_ok&&path_ok&&ok;
    }
    {
        std::vector<uint8_t> user_only=idp_ext(crl_test_tlv(0x81,std::vector<uint8_t>{0xFF}));
        std::vector<uint8_t> crl=make_crl(base_ok_opt,user_only);
        bool leaf_ok=!crl.empty() && check_cert(env.leaf_der,crl,true,false);
        bool ca_reject=!crl.empty() && check_cert(env.ca_der,crl,false,false);
        ok=leaf_ok&&ca_reject&&ok;
    }
    {
        std::vector<uint8_t> ca_only=idp_ext(crl_test_tlv(0x82,std::vector<uint8_t>{0xFF}));
        std::vector<uint8_t> crl=make_crl(base_ok_opt,ca_only);
        bool leaf_reject=!crl.empty() && check_cert(env.leaf_der,crl,false,false);
        bool ca_ok=!crl.empty() && check_cert(env.ca_der,crl,true,false);
        ok=leaf_reject&&ca_ok&&ok;
    }
    {
        std::vector<uint8_t> attr_only=idp_ext(crl_test_tlv(0x85,std::vector<uint8_t>{0xFF}));
        std::vector<uint8_t> crl=make_crl(base_ok_opt,attr_only);
        bool leaf_reject=!crl.empty() && check_cert(env.leaf_der,crl,false,false);
        bool ca_reject=!crl.empty() && check_cert(env.ca_der,crl,false,false);
        ok=leaf_reject&&ca_reject&&ok;
    }
    {
        std::vector<uint8_t> leaf_crldp;
        ok=crl_test_decode(p2_vec_leaf_crldp,p2_vec_leaf_crldp_length,leaf_crldp)&&ok;
        const char *uri="http://crl.example/p2.crl";
        const char *other_uri="http://crl.example/other.crl";
        auto dp_field=[&](const char *text)->std::vector<uint8_t>
        {
            std::vector<uint8_t> uri_bytes((const uint8_t *)text,(const uint8_t *)text+strlen(text));
            return crl_test_tlv(0xA0,crl_test_tlv(0xA0,crl_test_tlv(0x86,uri_bytes)));
        };
        std::vector<uint8_t> match_crl=make_crl(base_ok_opt,idp_ext(dp_field(uri)));
        std::vector<uint8_t> mismatch_crl=make_crl(base_ok_opt,idp_ext(dp_field(other_uri)));
        bool match_ok=!leaf_crldp.empty()&&!match_crl.empty()&&check_cert(leaf_crldp,match_crl,true,false);
        bool no_dp_reject=!match_crl.empty()&&check_cert(env.leaf_der,match_crl,false,false);
        bool mismatch_reject=!leaf_crldp.empty()&&!mismatch_crl.empty()&&check_cert(leaf_crldp,mismatch_crl,false,false);
        ok=match_ok&&no_dp_reject&&mismatch_reject&&ok;
    }
    {
        std::vector<uint8_t> reasons=idp_ext(crl_test_tlv(0x83,std::vector<uint8_t>{0x07,0x40,0x00}));
        std::vector<uint8_t> crl_ok=make_crl(base_ok_opt,reasons);
        std::vector<uint8_t> crl_revoked=make_crl(base_revoked_opt,reasons);
        bool not_listed_reject=!crl_ok.empty()&&check_cert(env.leaf_der,crl_ok,false,false);
        bool revoked_ok=!crl_revoked.empty()&&check_cert(env.leaf_der,crl_revoked,true,true);
        ok=not_listed_reject&&revoked_ok&&ok;
    }
    {
        std::vector<uint8_t> content=crl_test_tlv(0x82,std::vector<uint8_t>{0xFF});
        crl_test_append(content,crl_test_tlv(0x81,std::vector<uint8_t>{0xFF}));
        std::vector<uint8_t> order_idp=crl_test_tlv(0x30,content);
        hasn1_x509_issuing_distribution_point_t idp;
        bool order_reject=!hasn1_x509_issuing_distribution_point_parse(order_idp.data(),
                order_idp.size(),&idp);
        content=crl_test_tlv(0x81,std::vector<uint8_t>{0xFF});
        crl_test_append(content,crl_test_tlv(0x81,std::vector<uint8_t>{0xFF}));
        std::vector<uint8_t> duplicate_idp=crl_test_tlv(0x30,content);
        bool duplicate_reject=!hasn1_x509_issuing_distribution_point_parse(duplicate_idp.data(),
                duplicate_idp.size(),&idp);
        ok=order_reject&&duplicate_reject&&ok;
    }
    printf("hcrypto x509 crl extensions: %s\r\n",ok?"ok":"failed");
    return ok;
}

static bool crl_test_run(void)
{
    crl_test_env_t env;
    if(!env.load())
    {
        printf("hcrypto x509 crl strict: setup failed\r\n");
        return false;
    }
    const int64_t time=(int64_t)1798761600;
    crl_test_options_t base_opt;
    memset(&base_opt,0,sizeof(base_opt));
    base_opt.has_crl_number=true;
    base_opt.crl_number=10;
    base_opt.has_revoked_entry=true;
    base_opt.revoked_serial=0x1234;
    base_opt.reason=1;
    base_opt.this_update="270101000000Z";
    base_opt.next_update="280101000000Z";
    std::vector<uint8_t> base_revoked=crl_test_build(env.ca_issuer,env.ca_n,env.ca_d,base_opt);

    crl_test_options_t base_ok_opt=base_opt;
    base_ok_opt.has_revoked_entry=false;
    std::vector<uint8_t> base_ok=crl_test_build(env.ca_issuer,env.ca_n,env.ca_d,base_ok_opt);

    crl_test_options_t base_remove_opt=base_opt;
    base_remove_opt.reason=8;
    std::vector<uint8_t> base_remove=crl_test_build(env.ca_issuer,env.ca_n,env.ca_d,base_remove_opt);

    crl_test_options_t delta_opt;
    memset(&delta_opt,0,sizeof(delta_opt));
    delta_opt.has_crl_number=true;
    delta_opt.crl_number=11;
    delta_opt.has_delta_indicator=true;
    delta_opt.base_crl_number=10;
    delta_opt.has_revoked_entry=true;
    delta_opt.revoked_serial=0x1234;
    delta_opt.reason=1;
    delta_opt.this_update="270101000000Z";
    delta_opt.next_update="280101000000Z";
    std::vector<uint8_t> delta_revoked=crl_test_build(env.ca_issuer,env.ca_n,env.ca_d,delta_opt);

    crl_test_options_t delta_ok_opt=delta_opt;
    delta_ok_opt.has_revoked_entry=false;
    std::vector<uint8_t> delta_ok=crl_test_build(env.ca_issuer,env.ca_n,env.ca_d,delta_ok_opt);

    crl_test_options_t delta_remove_opt=delta_opt;
    delta_remove_opt.reason=8;
    std::vector<uint8_t> delta_remove=crl_test_build(env.ca_issuer,env.ca_n,env.ca_d,delta_remove_opt);

    crl_test_options_t delta_mismatch_opt=delta_opt;
    delta_mismatch_opt.base_crl_number=9;
    std::vector<uint8_t> delta_mismatch=crl_test_build(env.ca_issuer,env.ca_n,env.ca_d,delta_mismatch_opt);

    crl_test_options_t base_no_number_opt=base_opt;
    base_no_number_opt.has_crl_number=false;
    std::vector<uint8_t> base_no_number=crl_test_build(env.ca_issuer,env.ca_n,env.ca_d,base_no_number_opt);

    crl_test_options_t delta_as_base_opt=delta_opt;
    delta_as_base_opt.has_delta_indicator=true;
    delta_as_base_opt.base_crl_number=9;
    std::vector<uint8_t> delta_as_base=crl_test_build(env.ca_issuer,env.ca_n,env.ca_d,delta_as_base_opt);

    bool ok=true;
    /* 完整CRL路径与三态 */
    {
        bool direct=crl_test_check_direct(env,base_revoked,time,true,true)
                    && crl_test_check_direct(env,base_ok,time,true,false)
                    && crl_test_check_direct(env,base_remove,time,true,false)
                    && crl_test_check_direct(env,delta_revoked,time,false,false);
        bool status=crl_test_check_status(env,base_revoked,0x12,0x34,HASN1_X509_CRL_ENTRY_REVOKED)
                    && crl_test_check_status(env,base_ok,0x12,0x34,HASN1_X509_CRL_ENTRY_NOT_LISTED)
                    && crl_test_check_status(env,base_remove,0x12,0x34,HASN1_X509_CRL_ENTRY_REMOVED);
        printf("hcrypto x509 crl strict: complete direct=%d status=%d\r\n",(int)direct,(int)status);
        ok=direct&&status&&ok;
    }
    /* 增量CRL组合矩阵 */
    {
        bool matrix=true;
        matrix=matrix&&crl_test_check_delta(env,base_ok,delta_revoked,time,true,true);
        matrix=matrix&&crl_test_check_delta(env,base_revoked,delta_ok,time,true,true);
        matrix=matrix&&crl_test_check_delta(env,base_revoked,delta_remove,time,true,false);
        matrix=matrix&&crl_test_check_delta(env,base_ok,delta_remove,time,true,false);
        matrix=matrix&&crl_test_check_delta(env,base_revoked,delta_revoked,time,true,true);
        matrix=matrix&&crl_test_check_delta(env,base_remove,delta_ok,time,true,false);
        matrix=matrix&&crl_test_check_delta(env,base_ok,delta_ok,time,true,false);
        printf("hcrypto x509 crl strict: delta matrix=%d\r\n",(int)matrix);
        ok=matrix&&ok;
    }
    /* 编号不匹配/缺失/角色错误拒绝 */
    {
        bool reject=true;
        reject=reject&&crl_test_check_delta(env,base_ok,delta_mismatch,time,false,false);
        reject=reject&&crl_test_check_delta(env,base_no_number,delta_revoked,time,false,false);
        reject=reject&&crl_test_check_delta(env,delta_as_base,delta_revoked,time,false,false);
        reject=reject&&crl_test_check_delta(env,base_ok,base_ok,time,false,false);
        reject=reject&&crl_test_check_delta(env,base_ok,base_revoked,time,false,false);
        printf("hcrypto x509 crl strict: delta reject=%d\r\n",(int)reject);
        ok=reject&&ok;
    }
    /* 时间严格解析调用链：CRL */
    {
        crl_test_options_t bad_date_opt=base_ok_opt;
        bad_date_opt.this_update="270230000000Z";
        std::vector<uint8_t> bad_date=crl_test_build(env.ca_issuer,env.ca_n,env.ca_d,bad_date_opt);
        crl_test_options_t bad_z_opt=base_ok_opt;
        bad_z_opt.this_update="270101000000X";
        std::vector<uint8_t> bad_z=crl_test_build(env.ca_issuer,env.ca_n,env.ca_d,bad_z_opt);
        crl_test_options_t bad_offset_opt=base_ok_opt;
        bad_offset_opt.this_update="270101000000+0500";
        std::vector<uint8_t> bad_offset=crl_test_build(env.ca_issuer,env.ca_n,env.ca_d,bad_offset_opt);
        crl_test_options_t bad_gen_opt=base_ok_opt;
        bad_gen_opt.this_update="20270230000000Z";
        bad_gen_opt.next_update="20280101000000Z";
        bad_gen_opt.this_update_generalized=true;
        bad_gen_opt.next_update_generalized=true;
        std::vector<uint8_t> bad_gen=crl_test_build(env.ca_issuer,env.ca_n,env.ca_d,bad_gen_opt);
        crl_test_options_t good_gen_opt=base_ok_opt;
        good_gen_opt.this_update="20270101000000Z";
        good_gen_opt.next_update="20280101000000Z";
        good_gen_opt.this_update_generalized=true;
        good_gen_opt.next_update_generalized=true;
        std::vector<uint8_t> good_gen=crl_test_build(env.ca_issuer,env.ca_n,env.ca_d,good_gen_opt);
        crl_test_options_t bad_entry_opt=base_opt;
        bad_entry_opt.revocation_time="260230000000Z";
        std::vector<uint8_t> bad_entry=crl_test_build(env.ca_issuer,env.ca_n,env.ca_d,bad_entry_opt);
        bool time_ok=!bad_date.empty()&&crl_test_check_direct(env,bad_date,time,false,false)
                    &&!bad_z.empty()&&crl_test_check_direct(env,bad_z,time,false,false)
                    &&!bad_offset.empty()&&crl_test_check_direct(env,bad_offset,time,false,false)
                    &&!bad_gen.empty()&&crl_test_check_direct(env,bad_gen,time,false,false)
                    &&!good_gen.empty()&&crl_test_check_direct(env,good_gen,time,true,false)
                    &&!bad_entry.empty()&&crl_test_check_direct(env,bad_entry,time,false,false);
        printf("hcrypto x509 crl strict: time chain=%d\r\n",(int)time_ok);
        ok=time_ok&&ok;
    }
    /* 时间严格解析调用链：OCSP */
    {
        std::vector<uint8_t> response;
        hx509_ocsp_cert_status_t status=HX509_OCSP_STATUS_UNKNOWN;
        bool good=ocsp_test_make_response(env,"20270101000000Z","20270102000000Z",response)
                  &&hx509_certificate_check_ocsp_at(env.leaf_der.data(),env.leaf_der.size(),
                          env.ca_der.data(),env.ca_der.size(),response.data(),response.size(),
                          time,&status)&&(status==HX509_OCSP_STATUS_GOOD);
        hasn1_x509_ocsp_single_response_t single;
        uint8_t serial[2]={0x12,0x34};
        bool find_good=!response.empty()&&hasn1_x509_ocsp_response_find(response.data(),response.size(),
                serial,sizeof(serial),&single);

        std::vector<uint8_t> bad_date_response;
        bool bad_date_built=ocsp_test_make_response(env,"20270230000000Z",NULL,bad_date_response);
        bool bad_date_find=bad_date_built&&!hasn1_x509_ocsp_response_find(bad_date_response.data(),
                bad_date_response.size(),serial,sizeof(serial),&single);
        status=HX509_OCSP_STATUS_UNKNOWN;
        bool bad_date_check=bad_date_built&&!hx509_certificate_check_ocsp_at(env.leaf_der.data(),
                env.leaf_der.size(),env.ca_der.data(),env.ca_der.size(),bad_date_response.data(),
                bad_date_response.size(),time,&status);

        std::vector<uint8_t> bad_z_response;
        bool bad_z_built=ocsp_test_make_response(env,"20270101000000X",NULL,bad_z_response);
        bool bad_z_find=bad_z_built&&!hasn1_x509_ocsp_response_find(bad_z_response.data(),
                bad_z_response.size(),serial,sizeof(serial),&single);

        std::vector<uint8_t> bad_offset_response;
        bool bad_offset_built=ocsp_test_make_response(env,"20270101000000+0500",NULL,bad_offset_response);
        bool bad_offset_find=bad_offset_built&&!hasn1_x509_ocsp_response_find(bad_offset_response.data(),
                bad_offset_response.size(),serial,sizeof(serial),&single);

        bool time_ok=good&&find_good&&bad_date_find&&bad_date_check&&bad_z_find&&bad_offset_find;
        printf("hcrypto x509 crl strict: ocsp time chain=%d\r\n",(int)time_ok);
        ok=time_ok&&ok;
    }
    /* 路径验证CRL模式与纯delta拒绝 */
    {
        bool path=crl_test_path(env,&base_ok,NULL,time,HX509_PATH_VALIDATION_OK)
                  && crl_test_path(env,&base_revoked,NULL,time,HX509_PATH_VALIDATION_ERROR_REVOKED)
                  && crl_test_path(env,&base_remove,NULL,time,HX509_PATH_VALIDATION_OK)
                  && crl_test_path(env,&delta_revoked,NULL,time,HX509_PATH_VALIDATION_ERROR_REVOCATION_UNKNOWN)
                  && crl_test_path(env,&base_ok,&delta_revoked,time,HX509_PATH_VALIDATION_ERROR_REVOKED)
                  && crl_test_path(env,&base_revoked,&delta_remove,time,HX509_PATH_VALIDATION_OK)
                  && crl_test_path(env,&base_revoked,&delta_ok,time,HX509_PATH_VALIDATION_ERROR_REVOKED)
                  && crl_test_path(env,&base_ok,&delta_mismatch,time,HX509_PATH_VALIDATION_OK);
        printf("hcrypto x509 crl strict: path=%d\r\n",(int)path);
        ok=path&&ok;
    }
    ok=crl_test_extensions_run(env)&&ok;
    ok=ocsp_validation_time_run(env)&&ok;
    return ok;
}

static bool policy_test_run(void)
{
    std::vector<uint8_t> root,inter0,inter2,interp,interself;
    std::vector<uint8_t> leafp0,leafnp0,leafnp2,leafnpp,leafpp,leafnpself;
    bool decoded=crl_test_decode(x509_vec_root,x509_vec_root_length,root)
                && crl_test_decode(x509_vec_inter0,x509_vec_inter0_length,inter0)
                && crl_test_decode(x509_vec_inter2,x509_vec_inter2_length,inter2)
                && crl_test_decode(x509_vec_interp,x509_vec_interp_length,interp)
                && crl_test_decode(x509_vec_interself,x509_vec_interself_length,interself)
                && crl_test_decode(x509_vec_leafp_inter0,x509_vec_leafp_inter0_length,leafp0)
                && crl_test_decode(x509_vec_leafnp_inter0,x509_vec_leafnp_inter0_length,leafnp0)
                && crl_test_decode(x509_vec_leafnp_inter2,x509_vec_leafnp_inter2_length,leafnp2)
                && crl_test_decode(x509_vec_leafnp_interp,x509_vec_leafnp_interp_length,leafnpp)
                && crl_test_decode(x509_vec_leafp_interp,x509_vec_leafp_interp_length,leafpp)
                && crl_test_decode(x509_vec_leafnp_interself,x509_vec_leafnp_interself_length,leafnpself);
    if(!decoded)
    {
        printf("hcrypto x509 policy strict: vector decode failed\r\n");
        return false;
    }
    std::vector<uint8_t> policy1={0x2A,0x03,0x04};
    std::vector<uint8_t> policy2={0x2A,0x03,0x05};
    std::vector<std::vector<uint8_t>> none;
    std::vector<std::vector<uint8_t>> p1={policy1};
    std::vector<std::vector<uint8_t>> p2={policy2};
    bool ok=true;

    ok=policy_test_path("req0 leaf-p no-initial",leafp0,{inter0},root,none,false,HX509_PATH_VALIDATION_OK)&&ok;
    ok=policy_test_path("req0 leaf-np no-initial",leafnp0,{inter0},root,none,false,HX509_PATH_VALIDATION_ERROR_POLICY)&&ok;
    ok=policy_test_path("req0 leaf-p initial-explicit",leafp0,{inter0},root,none,true,HX509_PATH_VALIDATION_OK)&&ok;
    ok=policy_test_path("req0 leaf-np initial-explicit",leafnp0,{inter0},root,none,true,HX509_PATH_VALIDATION_ERROR_POLICY)&&ok;
    ok=policy_test_path("req0 leaf-p initial-p1",leafp0,{inter0},root,p1,true,HX509_PATH_VALIDATION_OK)&&ok;
    ok=policy_test_path("req0 leaf-p initial-p2",leafp0,{inter0},root,p2,true,HX509_PATH_VALIDATION_ERROR_POLICY)&&ok;
    ok=policy_test_path("req0 leaf-np initial-p1",leafnp0,{inter0},root,p1,false,HX509_PATH_VALIDATION_ERROR_POLICY)&&ok;
    ok=policy_test_path("req0 leaf-p initial-p2 non-explicit",leafp0,{inter0},root,p2,false,HX509_PATH_VALIDATION_ERROR_POLICY)&&ok;
    ok=policy_test_path("req2 leaf-np short",leafnp2,{inter2},root,none,false,HX509_PATH_VALIDATION_OK)&&ok;
    ok=policy_test_path("req2 leaf-np short explicit",leafnp2,{inter2},root,none,true,HX509_PATH_VALIDATION_ERROR_POLICY)&&ok;
    ok=policy_test_path("req2 leaf-np long",leafnpp,{inter2,interp},root,none,false,HX509_PATH_VALIDATION_ERROR_POLICY)&&ok;
    ok=policy_test_path("req2 leaf-p long",leafpp,{inter2,interp},root,none,false,HX509_PATH_VALIDATION_OK)&&ok;
    ok=policy_test_path("req2 leaf-p long initial-p2",leafpp,{inter2,interp},root,p2,true,HX509_PATH_VALIDATION_ERROR_POLICY)&&ok;
    ok=policy_test_path("self-issued req2 leaf-np",leafnpself,{inter2,interself},root,none,false,HX509_PATH_VALIDATION_OK)&&ok;
    printf("hcrypto x509 policy strict: %s\r\n",ok?"ok":"failed");
    return ok;
}

int x509_crl_policy_strict_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;
    ok=crl_test_run()&&ok;
    ok=policy_test_run()&&ok;
    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return x509_crl_policy_strict_test(argc,argv);
}
