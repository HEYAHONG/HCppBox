/*
 * hbox 单元测试
 * 校验PKCS#8、X.509证书可选字段与OCSP SingleResponse严格解析。
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <vector>
#include "hbox.h"

static std::vector<uint8_t> sp_tlv(uint8_t tag,const std::vector<uint8_t> &content)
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

static void sp_append(std::vector<uint8_t> &left,const std::vector<uint8_t> &right)
{
    left.insert(left.end(),right.begin(),right.end());
}

static std::vector<uint8_t> sp_cat(const std::vector<uint8_t> &left,const std::vector<uint8_t> &right)
{
    std::vector<uint8_t> out=left;
    sp_append(out,right);
    return out;
}

static std::vector<uint8_t> sp_integer(size_t value)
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
    return sp_tlv(0x02,content);
}

static std::vector<uint8_t> sp_time(const char *text,bool generalized)
{
    std::vector<uint8_t> value((const uint8_t *)text,(const uint8_t *)text+strlen(text));
    return sp_tlv(generalized?0x18U:0x17U,value);
}

static const uint8_t sp_oid_rsa[]={0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x01,0x01};
static const uint8_t sp_oid_ec[]={0x2A,0x86,0x48,0xCE,0x3D,0x02,0x01};
static const uint8_t sp_oid_sha1[]={0x2B,0x0E,0x03,0x02,0x1A};
static const uint8_t sp_oid_ocsp_basic[]={0x2B,0x06,0x01,0x05,0x05,0x07,0x30,0x01,0x01};
static const uint8_t sp_oid_ext_test[]={0x2A,0x03,0x04};

static std::vector<uint8_t> sp_algorithm(const uint8_t *oid,size_t oid_length,bool with_null)
{
    std::vector<uint8_t> content=sp_tlv(0x06,std::vector<uint8_t>(oid,oid+oid_length));
    if(with_null)
    {
        sp_append(content,sp_tlv(0x05,std::vector<uint8_t>()));
    }
    return sp_tlv(0x30,content);
}

static std::vector<uint8_t> sp_rsa_private_key_der(void)
{
    std::vector<uint8_t> content;
    for(size_t i=0;i<9U;i++)
    {
        sp_append(content,sp_integer(i+1U));
    }
    return sp_tlv(0x30,content);
}

static std::vector<uint8_t> sp_pkcs8_der(size_t version,const uint8_t *oid,size_t oid_length,
        bool with_null,const std::vector<uint8_t> &private_key,const std::vector<uint8_t> &optional)
{
    std::vector<uint8_t> content=sp_integer(version);
    sp_append(content,sp_algorithm(oid,oid_length,with_null));
    sp_append(content,sp_tlv(0x04,private_key));
    sp_append(content,optional);
    return sp_tlv(0x30,content);
}

static std::vector<uint8_t> sp_attribute_der(bool malformed)
{
    std::vector<uint8_t> attr;
    sp_append(attr,sp_tlv(0x06,std::vector<uint8_t>(sp_oid_ext_test,sp_oid_ext_test+sizeof(sp_oid_ext_test))));
    if(malformed)
    {
        sp_append(attr,sp_tlv(0x04,std::vector<uint8_t>{1}));
    }
    else
    {
        sp_append(attr,sp_tlv(0x31,sp_integer(1)));
    }
    return sp_tlv(0x30,attr);
}

static std::vector<uint8_t> sp_extensions_der(bool malformed,bool duplicate)
{
    std::vector<uint8_t> ext;
    sp_append(ext,sp_tlv(0x06,std::vector<uint8_t>(sp_oid_ext_test,sp_oid_ext_test+sizeof(sp_oid_ext_test))));
    if(malformed)
    {
        sp_append(ext,sp_tlv(0x02,std::vector<uint8_t>{1}));
    }
    else
    {
        sp_append(ext,sp_tlv(0x04,std::vector<uint8_t>{0x05,0x00}));
    }
    std::vector<uint8_t> seq_content=sp_tlv(0x30,ext);
    if(duplicate)
    {
        sp_append(seq_content,sp_tlv(0x30,ext));
    }
    return sp_tlv(0x30,seq_content);
}

static std::vector<uint8_t> sp_certificate_der(size_t version,bool has_version,
        const std::vector<uint8_t> &optional)
{
    std::vector<uint8_t> tbs;
    if(has_version)
    {
        sp_append(tbs,sp_tlv(0xA0,sp_integer(version)));
    }
    sp_append(tbs,sp_integer(1));
    sp_append(tbs,sp_algorithm(sp_oid_rsa,sizeof(sp_oid_rsa),true));
    sp_append(tbs,sp_tlv(0x30,std::vector<uint8_t>()));
    std::vector<uint8_t> validity;
    sp_append(validity,sp_time("261201000000Z",false));
    sp_append(validity,sp_time("271201000000Z",false));
    sp_append(tbs,sp_tlv(0x30,validity));
    sp_append(tbs,sp_tlv(0x30,std::vector<uint8_t>()));
    sp_append(tbs,sp_tlv(0x30,sp_algorithm(sp_oid_rsa,sizeof(sp_oid_rsa),true)));
    sp_append(tbs,optional);
    std::vector<uint8_t> tbs_seq=sp_tlv(0x30,tbs);
    std::vector<uint8_t> cert=tbs_seq;
    sp_append(cert,sp_algorithm(sp_oid_rsa,sizeof(sp_oid_rsa),true));
    sp_append(cert,sp_tlv(0x03,std::vector<uint8_t>{0x00,0x01}));
    return sp_tlv(0x30,cert);
}

static std::vector<uint8_t> sp_ocsp_single(const std::vector<uint8_t> &tail,bool malformed_status=false,size_t serial_value=0x1234)
{
    std::vector<uint8_t> cert_id;
    sp_append(cert_id,sp_algorithm(sp_oid_sha1,sizeof(sp_oid_sha1),true));
    sp_append(cert_id,sp_tlv(0x04,std::vector<uint8_t>(20,0x11)));
    sp_append(cert_id,sp_tlv(0x04,std::vector<uint8_t>(20,0x22)));
    sp_append(cert_id,sp_integer(serial_value));
    std::vector<uint8_t> single=sp_tlv(0x30,cert_id);
    if(malformed_status)
    {
        sp_append(single,sp_tlv(0x80,std::vector<uint8_t>{0x00}));
    }
    else
    {
        sp_append(single,sp_tlv(0x80,std::vector<uint8_t>()));
    }
    sp_append(single,sp_time("20261203140000Z",true));
    sp_append(single,tail);
    return sp_tlv(0x30,single);
}

static std::vector<uint8_t> sp_ocsp_response(const std::vector<uint8_t> &singles_content)
{
    std::vector<uint8_t> tbs;
    sp_append(tbs,sp_tlv(0xA1,std::vector<uint8_t>()));
    sp_append(tbs,sp_time("20261203140000Z",true));
    sp_append(tbs,sp_tlv(0x30,singles_content));
    std::vector<uint8_t> tbs_seq=sp_tlv(0x30,tbs);
    std::vector<uint8_t> basic=tbs_seq;
    sp_append(basic,sp_algorithm(sp_oid_rsa,sizeof(sp_oid_rsa),true));
    sp_append(basic,sp_tlv(0x03,std::vector<uint8_t>{0x00,0x01}));
    std::vector<uint8_t> response_bytes_content=sp_tlv(0x06,
            std::vector<uint8_t>(sp_oid_ocsp_basic,sp_oid_ocsp_basic+sizeof(sp_oid_ocsp_basic)));
    sp_append(response_bytes_content,sp_tlv(0x04,sp_tlv(0x30,basic)));
    std::vector<uint8_t> response_content=sp_tlv(0x0A,std::vector<uint8_t>{0});
    sp_append(response_content,sp_tlv(0xA0,sp_tlv(0x30,response_bytes_content)));
    return sp_tlv(0x30,response_content);
}

static bool sp_pkcs8_parse(const std::vector<uint8_t> &der,hasn1_file_pem_object_t *object=NULL)
{
    hasn1_file_pem_object_t local;
    hasn1_file_pem_object_t *target=(object!=NULL)?object:&local;
    return hasn1_file_pem_parse_object(der.data(),der.size(),"PRIVATE KEY",target,NULL,NULL);
}

static bool sp_cert_parse(const std::vector<uint8_t> &der)
{
    hasn1_file_pem_object_t object;
    return hasn1_file_pem_parse_object(der.data(),der.size(),"CERTIFICATE",&object,NULL,NULL);
}

static bool sp_test_pkcs8(void)
{
    bool ok=true;
    std::vector<uint8_t> rsa_priv=sp_rsa_private_key_der();
    std::vector<uint8_t> attr=sp_tlv(0xA0,sp_attribute_der(false));
    std::vector<uint8_t> pub_key=sp_tlv(0x81,std::vector<uint8_t>{0x00,0xAA});
    std::vector<uint8_t> attr_dup=sp_cat(attr,sp_tlv(0xA0,sp_attribute_der(false)));
    std::vector<uint8_t> pub_bad_padding=sp_tlv(0x81,std::vector<uint8_t>{0x03,0x07});
    std::vector<uint8_t> pub_bad_unused=sp_tlv(0x81,std::vector<uint8_t>{0x08,0x00});
    std::vector<uint8_t> pub_constructed=sp_tlv(0xA1,std::vector<uint8_t>{0x03,0x02,0x00,0xAA});
    std::vector<uint8_t> attr_malformed=sp_tlv(0xA0,sp_attribute_der(true));

    ok=ok && sp_pkcs8_parse(sp_pkcs8_der(0,sp_oid_rsa,sizeof(sp_oid_rsa),true,rsa_priv,{}));
    ok=ok && sp_pkcs8_parse(sp_pkcs8_der(0,sp_oid_rsa,sizeof(sp_oid_rsa),true,rsa_priv,attr));
    ok=ok && sp_pkcs8_parse(sp_pkcs8_der(1,sp_oid_rsa,sizeof(sp_oid_rsa),true,rsa_priv,sp_cat(attr,pub_key)));
    ok=ok && !sp_pkcs8_parse(sp_pkcs8_der(0,sp_oid_ec,sizeof(sp_oid_ec),false,
            std::vector<uint8_t>{0x04,0x01,0x02,0x03},sp_cat(attr,pub_key)));
    ok=ok && sp_pkcs8_parse(sp_pkcs8_der(1,sp_oid_ec,sizeof(sp_oid_ec),false,
            std::vector<uint8_t>{0x04,0x01,0x02,0x03},sp_cat(attr,pub_key)));
    /* 非法版本/空私钥/尾随/非RSA路径 */
    ok=ok && !sp_pkcs8_parse(sp_pkcs8_der(2,sp_oid_rsa,sizeof(sp_oid_rsa),true,rsa_priv,{}));
    ok=ok && !sp_pkcs8_parse(sp_pkcs8_der(0,sp_oid_rsa,sizeof(sp_oid_rsa),true,{},{}));
    ok=ok && !sp_pkcs8_parse(sp_pkcs8_der(0,sp_oid_ec,sizeof(sp_oid_ec),false,{},attr));
    ok=ok && !sp_pkcs8_parse(sp_pkcs8_der(0,sp_oid_ec,sizeof(sp_oid_ec),false,
            std::vector<uint8_t>{0x01},sp_cat(attr,sp_tlv(0xA2,std::vector<uint8_t>()))));
    /* RSA私钥内部otherPrimeInfos后尾随字段拒绝 */
    {
        std::vector<uint8_t> extra_content;
        for(size_t i=0;i<9U;i++) sp_append(extra_content,sp_integer(i+1U));
        sp_append(extra_content,sp_tlv(0x30,std::vector<uint8_t>()));
        sp_append(extra_content,sp_integer(9));
        std::vector<uint8_t> extra_key=sp_tlv(0x30,extra_content);
        ok=ok && !sp_pkcs8_parse(sp_pkcs8_der(0,sp_oid_rsa,sizeof(sp_oid_rsa),true,extra_key,{}));
    }
    /* version与publicKey必须一致 */
    ok=ok && !sp_pkcs8_parse(sp_pkcs8_der(1,sp_oid_rsa,sizeof(sp_oid_rsa),true,rsa_priv,{}));
    ok=ok && !sp_pkcs8_parse(sp_pkcs8_der(0,sp_oid_rsa,sizeof(sp_oid_rsa),true,rsa_priv,pub_key));
    /* 可选字段顺序/重复/结构 */
    ok=ok && !sp_pkcs8_parse(sp_pkcs8_der(1,sp_oid_rsa,sizeof(sp_oid_rsa),true,rsa_priv,sp_cat(pub_key,attr)));
    ok=ok && !sp_pkcs8_parse(sp_pkcs8_der(1,sp_oid_rsa,sizeof(sp_oid_rsa),true,rsa_priv,sp_cat(attr_dup,pub_key)));
    ok=ok && !sp_pkcs8_parse(sp_pkcs8_der(1,sp_oid_rsa,sizeof(sp_oid_rsa),true,rsa_priv,sp_cat(attr,sp_cat(pub_key,pub_key))));
    ok=ok && !sp_pkcs8_parse(sp_pkcs8_der(1,sp_oid_rsa,sizeof(sp_oid_rsa),true,rsa_priv,attr_malformed));
    ok=ok && !sp_pkcs8_parse(sp_pkcs8_der(1,sp_oid_rsa,sizeof(sp_oid_rsa),true,rsa_priv,sp_cat(attr,pub_bad_padding)));
    ok=ok && !sp_pkcs8_parse(sp_pkcs8_der(1,sp_oid_rsa,sizeof(sp_oid_rsa),true,rsa_priv,sp_cat(attr,pub_bad_unused)));
    ok=ok && !sp_pkcs8_parse(sp_pkcs8_der(1,sp_oid_rsa,sizeof(sp_oid_rsa),true,rsa_priv,sp_cat(attr,pub_constructed)));
    ok=ok && !sp_pkcs8_parse(sp_pkcs8_der(1,sp_oid_rsa,sizeof(sp_oid_rsa),true,rsa_priv,sp_cat(attr,sp_tlv(0x81,{}))));
    return ok;
}

static bool sp_test_certificate(void)
{
    bool ok=true;
    std::vector<uint8_t> uid=sp_tlv(0x81,std::vector<uint8_t>{0x00,0xFF});
    std::vector<uint8_t> suid=sp_tlv(0x82,std::vector<uint8_t>{0x00,0xAA});
    std::vector<uint8_t> ext=sp_tlv(0xA3,sp_extensions_der(false,false));
    std::vector<uint8_t> uid_bad_padding=sp_tlv(0x81,std::vector<uint8_t>{0x03,0x07});
    std::vector<uint8_t> uid_bad_unused=sp_tlv(0x81,std::vector<uint8_t>{0x08,0x00});
    std::vector<uint8_t> uid_constructed=sp_tlv(0xA1,std::vector<uint8_t>{0x03,0x02,0x00,0xAA});

    ok=ok && sp_cert_parse(sp_certificate_der(0,false,{}));
    ok=ok && sp_cert_parse(sp_certificate_der(1,true,uid));
    ok=ok && sp_cert_parse(sp_certificate_der(2,true,sp_cat(uid,sp_cat(suid,ext))));
    ok=ok && sp_cert_parse(sp_certificate_der(2,true,ext));
    ok=ok && !sp_cert_parse(sp_certificate_der(3,true,{}));
    ok=ok && !sp_cert_parse(sp_certificate_der(1,true,uid_bad_padding));
    ok=ok && !sp_cert_parse(sp_certificate_der(1,true,uid_bad_unused));
    ok=ok && !sp_cert_parse(sp_certificate_der(1,true,uid_constructed));
    ok=ok && !sp_cert_parse(sp_certificate_der(1,false,uid));
    ok=ok && !sp_cert_parse(sp_certificate_der(1,true,sp_tlv(0xA1,std::vector<uint8_t>{0x00,0x01})));
    ok=ok && !sp_cert_parse(sp_certificate_der(1,true,ext));
    ok=ok && !sp_cert_parse(sp_certificate_der(2,true,sp_tlv(0x83,std::vector<uint8_t>{0x30,0x00}))); /* [3]需constructed */
    ok=ok && !sp_cert_parse(sp_certificate_der(2,true,sp_cat(suid,uid)));
    ok=ok && !sp_cert_parse(sp_certificate_der(2,true,sp_cat(ext,uid)));
    ok=ok && !sp_cert_parse(sp_certificate_der(2,true,sp_cat(uid,uid)));
    ok=ok && !sp_cert_parse(sp_certificate_der(2,true,sp_cat(uid,sp_cat(suid,sp_cat(ext,ext)))));
    ok=ok && !sp_cert_parse(sp_certificate_der(2,true,sp_tlv(0xA4,std::vector<uint8_t>())));
    return ok;
}

static bool sp_test_ocsp(void)
{
    bool ok=true;
    std::vector<uint8_t> no_tail;
    std::vector<uint8_t> next_ok=sp_tlv(0xA0,sp_time("20261203150000Z",true));
    std::vector<uint8_t> next_bad_time=sp_tlv(0xA0,sp_time("20261303150000Z",true));
    std::vector<uint8_t> next_multi=sp_tlv(0xA0,sp_cat(sp_time("20261203150000Z",true),sp_time("20261203160000Z",true)));
    std::vector<uint8_t> next_empty=sp_tlv(0xA0,std::vector<uint8_t>());
    std::vector<uint8_t> next_primitive=sp_tlv(0x80,sp_time("20261203150000Z",true));
    std::vector<uint8_t> ext_ok=sp_tlv(0xA1,sp_tlv(0x30,sp_tlv(0x30,
            sp_cat(sp_tlv(0x06,std::vector<uint8_t>(sp_oid_ext_test,sp_oid_ext_test+sizeof(sp_oid_ext_test))),
                   sp_tlv(0x04,std::vector<uint8_t>{0x05,0x00})))));
    std::vector<uint8_t> ext_dup=sp_tlv(0xA1,sp_tlv(0x30,sp_cat(sp_tlv(0x30,
            sp_cat(sp_tlv(0x06,std::vector<uint8_t>(sp_oid_ext_test,sp_oid_ext_test+sizeof(sp_oid_ext_test))),
                   sp_tlv(0x04,std::vector<uint8_t>{0x05,0x00}))),
            sp_tlv(0x30,sp_cat(sp_tlv(0x06,std::vector<uint8_t>(sp_oid_ext_test,sp_oid_ext_test+sizeof(sp_oid_ext_test))),
                   sp_tlv(0x04,std::vector<uint8_t>{0x05,0x00}))))));
    std::vector<uint8_t> ext_bad=sp_tlv(0xA1,sp_tlv(0x30,sp_tlv(0x30,
            sp_cat(sp_tlv(0x06,std::vector<uint8_t>(sp_oid_ext_test,sp_oid_ext_test+sizeof(sp_oid_ext_test))),
                   sp_tlv(0x02,std::vector<uint8_t>{1})))));
    const uint8_t serial[]={0x12,0x34};
    const uint8_t other_serial[]={0x12,0x35};

    auto check_valid=[&](const std::vector<uint8_t> &tail,bool has_next)->bool
    {
        std::vector<uint8_t> response=sp_ocsp_response(sp_ocsp_single(tail));
        hasn1_x509_ocsp_single_response_t single;
        memset(&single,0,sizeof(single));
        hasn1_x509_ocsp_cert_status_t status=HASN1_X509_OCSP_STATUS_UNKNOWN;
        bool found=hasn1_x509_ocsp_response_find(response.data(),response.size(),serial,sizeof(serial),&single);
        bool status_ok=hasn1_x509_ocsp_cert_status(response.data(),response.size(),serial,sizeof(serial),&status);
        return found && status_ok && (single.status==HASN1_X509_OCSP_STATUS_GOOD)
               && (status==HASN1_X509_OCSP_STATUS_GOOD)
               && (single.has_next_update==has_next)
               && (single.this_update.year==2026) && (single.this_update.month==12);
    };
    auto check_invalid=[&](const std::vector<uint8_t> &tail)->bool
    {
        std::vector<uint8_t> response=sp_ocsp_response(sp_ocsp_single(tail));
        hasn1_x509_ocsp_single_response_t single;
        hasn1_x509_ocsp_cert_status_t status=HASN1_X509_OCSP_STATUS_UNKNOWN;
        return !hasn1_x509_ocsp_response_find(response.data(),response.size(),serial,sizeof(serial),&single)
               && !hasn1_x509_ocsp_cert_status(response.data(),response.size(),serial,sizeof(serial),&status);
    };
    ok=ok && check_valid(no_tail,false);
    ok=ok && check_valid(next_ok,true);
    ok=ok && check_valid(sp_cat(next_ok,ext_ok),true);
    ok=ok && check_valid(ext_ok,false);
    ok=ok && !check_valid(no_tail,true);
    /* 未匹配项仍须结构合法，匹配项被严格解析 */
    {
        std::vector<uint8_t> response=sp_ocsp_response(sp_cat(sp_ocsp_single(next_ok,false,0x1235),sp_ocsp_single(no_tail)));
        hasn1_x509_ocsp_single_response_t single;
        memset(&single,0,sizeof(single));
        bool found=hasn1_x509_ocsp_response_find(response.data(),response.size(),serial,sizeof(serial),&single);
        hasn1_x509_ocsp_cert_status_t status=HASN1_X509_OCSP_STATUS_UNKNOWN;
        bool status_ok=hasn1_x509_ocsp_cert_status(response.data(),response.size(),serial,sizeof(serial),&status);
        ok=ok && found && status_ok && (single.has_next_update==false);
    }
    {
        std::vector<uint8_t> response=sp_ocsp_response(sp_ocsp_single(next_ok));
        hasn1_x509_ocsp_single_response_t single;
        ok=ok && !hasn1_x509_ocsp_response_find(response.data(),response.size(),other_serial,sizeof(other_serial),&single);
        hasn1_x509_ocsp_cert_status_t status=HASN1_X509_OCSP_STATUS_UNKNOWN;
        ok=ok && !hasn1_x509_ocsp_cert_status(response.data(),response.size(),other_serial,sizeof(other_serial),&status);
    }
    ok=ok && check_invalid(next_bad_time);
    ok=ok && check_invalid(next_multi);
    ok=ok && check_invalid(next_empty);
    ok=ok && check_invalid(next_primitive);
    ok=ok && check_invalid(sp_cat(next_ok,next_ok));
    ok=ok && check_invalid(sp_cat(ext_ok,next_ok));
    ok=ok && check_invalid(sp_cat(ext_ok,ext_ok));
    ok=ok && check_invalid(ext_dup);
    ok=ok && check_invalid(ext_bad);
    ok=ok && check_invalid(sp_tlv(0xA1,std::vector<uint8_t>{0x30,0x00}));
    ok=ok && check_invalid(sp_tlv(0xA1,std::vector<uint8_t>()));
    ok=ok && check_invalid(sp_tlv(0xA2,std::vector<uint8_t>()));
    ok=ok && check_invalid(sp_tlv(0x05,std::vector<uint8_t>()));
    {
        std::vector<uint8_t> response=sp_ocsp_response(sp_ocsp_single(no_tail,true));
        hasn1_x509_ocsp_single_response_t single;
        hasn1_x509_ocsp_cert_status_t status=HASN1_X509_OCSP_STATUS_UNKNOWN;
        ok=ok && !hasn1_x509_ocsp_response_find(response.data(),response.size(),serial,sizeof(serial),&single);
        ok=ok && !hasn1_x509_ocsp_cert_status(response.data(),response.size(),serial,sizeof(serial),&status);
    }
    return ok;
}

int main(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool pkcs8=sp_test_pkcs8();
    bool cert=sp_test_certificate();
    bool ocsp=sp_test_ocsp();
    printf("hcrypto asn1 strict parse: pkcs8=%d cert=%d ocsp=%d\r\n",
           (int)pkcs8,(int)cert,(int)ocsp);
    return (pkcs8 && cert && ocsp)?0:1;
}
