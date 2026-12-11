/*
 * hbox 单元测试
 * X.509 NameConstraints directoryName规范化比较测试。
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>
#include "hbox.h"

static std::vector<uint8_t> x509_dn_test_concat(const std::vector<uint8_t> &left,const std::vector<uint8_t> &right)
{
    std::vector<uint8_t> out=left;
    out.insert(out.end(),right.begin(),right.end());
    return out;
}

static void x509_dn_test_push_length(std::vector<uint8_t> &out,size_t length)
{
    if(length<128)
    {
        out.push_back((uint8_t)length);
        return;
    }
    size_t bytes=0;
    size_t value=length;
    while(value>0)
    {
        value>>=8;
        bytes++;
    }
    out.push_back((uint8_t)(0x80|bytes));
    for(size_t i=0; i<bytes; i++)
    {
        out.push_back((uint8_t)(length>>(8*(bytes-1-i))));
    }
}

static std::vector<uint8_t> x509_dn_test_tlv(uint8_t tag,const std::vector<uint8_t> &content)
{
    std::vector<uint8_t> out;
    out.push_back(tag);
    x509_dn_test_push_length(out,content.size());
    out.insert(out.end(),content.begin(),content.end());
    return out;
}

static std::vector<uint8_t> x509_dn_test_oid(std::initializer_list<uint8_t> content)
{
    return x509_dn_test_tlv(0x06,std::vector<uint8_t>(content));
}

static std::vector<uint8_t> x509_dn_test_string(uint8_t tag,const std::string &value)
{
    return x509_dn_test_tlv(tag,std::vector<uint8_t>(value.begin(),value.end()));
}

static std::vector<uint8_t> x509_dn_test_bmp(const std::string &value)
{
    std::vector<uint8_t> content;
    for(size_t i=0; i<value.size(); i++)
    {
        content.push_back(0);
        content.push_back((uint8_t)value[i]);
    }
    return x509_dn_test_tlv(0x1E,content);
}

static std::vector<uint8_t> x509_dn_test_universal(const std::string &value)
{
    std::vector<uint8_t> content;
    for(size_t i=0; i<value.size(); i++)
    {
        content.push_back(0);
        content.push_back(0);
        content.push_back(0);
        content.push_back((uint8_t)value[i]);
    }
    return x509_dn_test_tlv(0x1C,content);
}

static std::vector<uint8_t> x509_dn_test_attribute(const std::vector<uint8_t> &oid,const std::vector<uint8_t> &value)
{
    return x509_dn_test_tlv(0x30,x509_dn_test_concat(oid,value));
}

static std::vector<uint8_t> x509_dn_test_rdn(const std::vector<std::vector<uint8_t> > &attributes)
{
    std::vector<uint8_t> content;
    for(size_t i=0; i<attributes.size(); i++)
    {
        content=x509_dn_test_concat(content,attributes[i]);
    }
    return x509_dn_test_tlv(0x31,content);
}

static std::vector<uint8_t> x509_dn_test_name(const std::vector<std::vector<uint8_t> > &rdns)
{
    std::vector<uint8_t> content;
    for(size_t i=0; i<rdns.size(); i++)
    {
        content=x509_dn_test_concat(content,rdns[i]);
    }
    return x509_dn_test_tlv(0x30,content);
}

static std::vector<uint8_t> x509_dn_test_constraints(const std::vector<uint8_t> &base,bool permitted)
{
    std::vector<uint8_t> general_name=x509_dn_test_tlv(0xA4,base);
    std::vector<uint8_t> subtree=x509_dn_test_tlv(0x30,general_name);
    std::vector<uint8_t> tagged=x509_dn_test_tlv(permitted?0xA0:0xA1,subtree);
    return x509_dn_test_tlv(0x30,tagged);
}

static bool x509_dn_test_check(const char *label,const std::vector<uint8_t> &base,const std::vector<uint8_t> &subject,bool permitted,bool expected)
{
    std::vector<uint8_t> constraints=x509_dn_test_constraints(base,permitted);
    bool result=hasn1_x509_name_constraints_check_ex(constraints.data(),constraints.size(),NULL,0,subject.data(),subject.size());
    printf("hcrypto x509 dn constraints: %s=%d\r\n",label,(int)result);
    return result==expected;
}

int x509_name_constraints_dn_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;
    const std::vector<uint8_t> oid_cn=x509_dn_test_oid({0x55,0x04,0x03});
    const std::vector<uint8_t> oid_o=x509_dn_test_oid({0x55,0x04,0x0A});
    const std::vector<uint8_t> oid_c=x509_dn_test_oid({0x55,0x04,0x06});

    std::vector<uint8_t> cn_allowed=x509_dn_test_string(0x0C,"Allowed Name");
    std::vector<uint8_t> cn_allowed_padded=x509_dn_test_string(0x0C,"  allowed   name ");
    std::vector<uint8_t> cn_allowed_printable=x509_dn_test_string(0x13,"Allowed Name");
    std::vector<uint8_t> cn_allowed_bmp=x509_dn_test_bmp("Allowed Name");
    std::vector<uint8_t> cn_allowed_universal=x509_dn_test_universal("Allowed Name");
    std::vector<uint8_t> cn_allowed_teletex=x509_dn_test_string(0x14,"Allowed Name");
    std::vector<uint8_t> cn_allowed_ia5=x509_dn_test_string(0x16,"Allowed Name");
    std::vector<uint8_t> cn_allowed_visible=x509_dn_test_string(0x1A,"Allowed Name");
    std::vector<uint8_t> cn_other=x509_dn_test_string(0x0C,"Other");
    std::vector<uint8_t> org_example=x509_dn_test_string(0x0C,"Example Org");
    std::vector<uint8_t> org_other=x509_dn_test_string(0x0C,"Other Org");
    std::vector<uint8_t> country_us=x509_dn_test_string(0x13,"US");

    std::vector<uint8_t> base_cn=x509_dn_test_name({x509_dn_test_rdn({x509_dn_test_attribute(oid_cn,cn_allowed)})});
    std::vector<uint8_t> subject_cn_padded=x509_dn_test_name({x509_dn_test_rdn({x509_dn_test_attribute(oid_cn,cn_allowed_padded)})});
    std::vector<uint8_t> subject_cn_printable=x509_dn_test_name({x509_dn_test_rdn({x509_dn_test_attribute(oid_cn,cn_allowed_printable)})});
    std::vector<uint8_t> subject_cn_bmp=x509_dn_test_name({x509_dn_test_rdn({x509_dn_test_attribute(oid_cn,cn_allowed_bmp)})});
    std::vector<uint8_t> subject_cn_universal=x509_dn_test_name({x509_dn_test_rdn({x509_dn_test_attribute(oid_cn,cn_allowed_universal)})});
    std::vector<uint8_t> subject_cn_teletex=x509_dn_test_name({x509_dn_test_rdn({x509_dn_test_attribute(oid_cn,cn_allowed_teletex)})});
    std::vector<uint8_t> subject_cn_ia5=x509_dn_test_name({x509_dn_test_rdn({x509_dn_test_attribute(oid_cn,cn_allowed_ia5)})});
    std::vector<uint8_t> subject_cn_visible=x509_dn_test_name({x509_dn_test_rdn({x509_dn_test_attribute(oid_cn,cn_allowed_visible)})});
    std::vector<uint8_t> subject_cn_other=x509_dn_test_name({x509_dn_test_rdn({x509_dn_test_attribute(oid_cn,cn_other)})});
    std::vector<uint8_t> subject_o_same_value=x509_dn_test_name({x509_dn_test_rdn({x509_dn_test_attribute(oid_o,cn_allowed)})});

    ok=(x509_dn_test_check("case-space-permitted",base_cn,subject_cn_padded,true,true) && ok);
    ok=(x509_dn_test_check("case-space-excluded",base_cn,subject_cn_padded,false,false) && ok);
    ok=(x509_dn_test_check("other-value-permitted",base_cn,subject_cn_other,true,false) && ok);
    ok=(x509_dn_test_check("other-value-excluded",base_cn,subject_cn_other,false,true) && ok);
    ok=(x509_dn_test_check("oid-difference",base_cn,subject_o_same_value,true,false) && ok);
    ok=(x509_dn_test_check("printable-vs-utf8",base_cn,subject_cn_printable,true,true) && ok);
    ok=(x509_dn_test_check("bmp-vs-utf8",base_cn,subject_cn_bmp,true,true) && ok);
    ok=(x509_dn_test_check("universal-vs-utf8",base_cn,subject_cn_universal,true,true) && ok);
    ok=(x509_dn_test_check("teletex-vs-utf8",base_cn,subject_cn_teletex,true,true) && ok);
    ok=(x509_dn_test_check("ia5-vs-utf8",base_cn,subject_cn_ia5,true,true) && ok);
    ok=(x509_dn_test_check("visible-vs-utf8",base_cn,subject_cn_visible,true,true) && ok);

    {
        std::vector<uint8_t> base=x509_dn_test_name({x509_dn_test_rdn({
                x509_dn_test_attribute(oid_cn,cn_allowed),
                x509_dn_test_attribute(oid_o,org_example)})});
        std::vector<uint8_t> subject=x509_dn_test_name({x509_dn_test_rdn({
                x509_dn_test_attribute(oid_o,x509_dn_test_string(0x0C,"example   org")),
                x509_dn_test_attribute(oid_cn,cn_allowed_padded)})});
        std::vector<uint8_t> subject_other=x509_dn_test_name({x509_dn_test_rdn({
                x509_dn_test_attribute(oid_o,org_other),
                x509_dn_test_attribute(oid_cn,cn_allowed)})});
        ok=(x509_dn_test_check("multivalue-order",base,subject,true,true) && ok);
        ok=(x509_dn_test_check("multivalue-order-excluded",base,subject,false,false) && ok);
        ok=(x509_dn_test_check("multivalue-other",base,subject_other,true,false) && ok);
    }

    {
        std::vector<uint8_t> base=x509_dn_test_name({
                x509_dn_test_rdn({x509_dn_test_attribute(oid_c,country_us)}),
                x509_dn_test_rdn({x509_dn_test_attribute(oid_o,org_example)})});
        std::vector<uint8_t> subject=x509_dn_test_name({
                x509_dn_test_rdn({x509_dn_test_attribute(oid_c,x509_dn_test_string(0x13,"us"))}),
                x509_dn_test_rdn({x509_dn_test_attribute(oid_o,x509_dn_test_string(0x14,"example org"))}),
                x509_dn_test_rdn({x509_dn_test_attribute(oid_cn,x509_dn_test_string(0x0C,"Leaf"))})});
        std::vector<uint8_t> subject_wrong_order=x509_dn_test_name({
                x509_dn_test_rdn({x509_dn_test_attribute(oid_c,country_us)}),
                x509_dn_test_rdn({x509_dn_test_attribute(oid_cn,x509_dn_test_string(0x0C,"Leaf"))}),
                x509_dn_test_rdn({x509_dn_test_attribute(oid_o,org_example)})});
        ok=(x509_dn_test_check("subtree-prefix",base,subject,true,true) && ok);
        ok=(x509_dn_test_check("subtree-prefix-excluded",base,subject,false,false) && ok);
        ok=(x509_dn_test_check("subtree-wrong-order",base,subject_wrong_order,true,false) && ok);
    }

    {
        std::vector<uint8_t> empty=x509_dn_test_name({});
        std::vector<uint8_t> subject=x509_dn_test_name({x509_dn_test_rdn({x509_dn_test_attribute(oid_cn,cn_other)})});
        ok=(x509_dn_test_check("empty-base",empty,subject,true,true) && ok);
    }

    printf("hcrypto x509 dn name constraints: %s\r\n",ok?"ok":"failed");
    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return x509_name_constraints_dn_test(argc,argv);
}
