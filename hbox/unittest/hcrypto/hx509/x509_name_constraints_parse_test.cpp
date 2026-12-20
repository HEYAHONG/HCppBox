/*
 * hbox 单元测试
 * X.509 NameConstraints严格解析测试。
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>
#include "hbox.h"

static void x509_nc_parse_push_length(std::vector<uint8_t> &out,size_t length)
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

static std::vector<uint8_t> x509_nc_parse_tlv(uint8_t tag,const std::vector<uint8_t> &content)
{
    std::vector<uint8_t> out;
    out.push_back(tag);
    x509_nc_parse_push_length(out,content.size());
    out.insert(out.end(),content.begin(),content.end());
    return out;
}

static std::vector<uint8_t> x509_nc_parse_concat(const std::vector<uint8_t> &left,const std::vector<uint8_t> &right)
{
    std::vector<uint8_t> out=left;
    out.insert(out.end(),right.begin(),right.end());
    return out;
}

static std::vector<uint8_t> x509_nc_parse_bytes(const std::string &value)
{
    return std::vector<uint8_t>(value.begin(),value.end());
}

static std::vector<uint8_t> x509_nc_parse_dns(const std::string &value)
{
    return x509_nc_parse_tlv(0x82,x509_nc_parse_bytes(value));
}

static std::vector<uint8_t> x509_nc_parse_subtree(const std::vector<uint8_t> &fields)
{
    return x509_nc_parse_tlv(0x30,fields);
}

static std::vector<uint8_t> x509_nc_parse_list(const std::vector<uint8_t> &items,bool permitted)
{
    return x509_nc_parse_tlv(permitted?0xA0:0xA1,items);
}

static std::vector<uint8_t> x509_nc_parse_constraints(const std::vector<uint8_t> &fields)
{
    return x509_nc_parse_tlv(0x30,fields);
}

static std::vector<uint8_t> x509_nc_parse_san_dns(const std::string &value)
{
    return x509_nc_parse_tlv(0x30,x509_nc_parse_dns(value));
}

static bool x509_nc_parse_check(const char *label,const std::vector<uint8_t> &constraints,const std::vector<uint8_t> &san,bool expected)
{
    bool result=hasn1_x509_name_constraints_check_ex(constraints.data(),constraints.size(),san.empty()?NULL:san.data(),san.size(),NULL,0);
    printf("hcrypto x509 nc parse: %s=%d\r\n",label,(int)result);
    return result==expected;
}

int x509_name_constraints_parse_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;
    const std::vector<uint8_t> base_dns=x509_nc_parse_dns("example.com");
    const std::vector<uint8_t> san_ok=x509_nc_parse_san_dns("www.example.com");
    const std::vector<uint8_t> san_allowed=x509_nc_parse_san_dns("www.allowed.com");
    const std::vector<uint8_t> san_excluded=x509_nc_parse_san_dns("bad.example.com");
    const std::vector<uint8_t> subtree_ok=x509_nc_parse_subtree(base_dns);
    const std::vector<uint8_t> list_permit_ok=x509_nc_parse_list(subtree_ok,true);
    const std::vector<uint8_t> list_exclude_ok=x509_nc_parse_list(subtree_ok,false);
    const std::vector<uint8_t> min_zero=x509_nc_parse_tlv(0x80,std::vector<uint8_t>{0x00});
    const std::vector<uint8_t> min_one=x509_nc_parse_tlv(0x80,std::vector<uint8_t>{0x01});
    const std::vector<uint8_t> min_noncanonical=x509_nc_parse_tlv(0x80,std::vector<uint8_t>{0x00,0x00});
    const std::vector<uint8_t> max_zero=x509_nc_parse_tlv(0x81,std::vector<uint8_t>{0x00});

    ok=(x509_nc_parse_check("empty-constraints",x509_nc_parse_constraints({}),san_ok,true) && ok);
    ok=(x509_nc_parse_check("permitted-dns",x509_nc_parse_constraints(list_permit_ok),san_ok,true) && ok);
    ok=(x509_nc_parse_check("excluded-dns-nonmatch",x509_nc_parse_constraints(list_exclude_ok),san_allowed,true) && ok);
    ok=(x509_nc_parse_check("excluded-dns-match",x509_nc_parse_constraints(list_exclude_ok),san_ok,false) && ok);
    ok=(x509_nc_parse_check("excluded-dns-violation",x509_nc_parse_constraints(list_exclude_ok),san_excluded,false) && ok);

    {
        const std::vector<uint8_t> subtree=x509_nc_parse_subtree(x509_nc_parse_concat(base_dns,min_zero));
        const std::vector<uint8_t> constraints=x509_nc_parse_constraints(x509_nc_parse_list(subtree,true));
        ok=(x509_nc_parse_check("minimum-zero-accepted",constraints,san_ok,true) && ok);
    }
    {
        const std::vector<uint8_t> subtree=x509_nc_parse_subtree(x509_nc_parse_concat(base_dns,min_one));
        const std::vector<uint8_t> constraints=x509_nc_parse_constraints(x509_nc_parse_list(subtree,true));
        ok=(x509_nc_parse_check("minimum-one-rejected",constraints,san_ok,false) && ok);
    }
    {
        const std::vector<uint8_t> subtree=x509_nc_parse_subtree(x509_nc_parse_concat(base_dns,min_noncanonical));
        const std::vector<uint8_t> constraints=x509_nc_parse_constraints(x509_nc_parse_list(subtree,true));
        ok=(x509_nc_parse_check("minimum-noncanonical-rejected",constraints,san_ok,false) && ok);
    }
    {
        const std::vector<uint8_t> subtree=x509_nc_parse_subtree(x509_nc_parse_concat(base_dns,max_zero));
        const std::vector<uint8_t> constraints=x509_nc_parse_constraints(x509_nc_parse_list(subtree,true));
        ok=(x509_nc_parse_check("maximum-rejected",constraints,san_ok,false) && ok);
    }
    {
        const std::vector<uint8_t> subtree=x509_nc_parse_subtree(x509_nc_parse_concat(x509_nc_parse_concat(base_dns,min_zero),min_zero));
        const std::vector<uint8_t> constraints=x509_nc_parse_constraints(x509_nc_parse_list(subtree,true));
        ok=(x509_nc_parse_check("duplicate-minimum-rejected",constraints,san_ok,false) && ok);
    }
    {
        const std::vector<uint8_t> extra=x509_nc_parse_tlv(0x82,std::vector<uint8_t>{0x01});
        const std::vector<uint8_t> subtree=x509_nc_parse_subtree(x509_nc_parse_concat(base_dns,extra));
        const std::vector<uint8_t> constraints=x509_nc_parse_constraints(x509_nc_parse_list(subtree,true));
        ok=(x509_nc_parse_check("subtree-trailing-field-rejected",constraints,san_ok,false) && ok);
    }
    {
        const std::vector<uint8_t> subtree=x509_nc_parse_subtree({});
        const std::vector<uint8_t> constraints=x509_nc_parse_constraints(x509_nc_parse_list(subtree,false));
        ok=(x509_nc_parse_check("empty-subtree-rejected",constraints,san_ok,false) && ok);
    }
    {
        const std::vector<uint8_t> subtree=x509_nc_parse_subtree(x509_nc_parse_tlv(0x0C,x509_nc_parse_bytes("example.com")));
        const std::vector<uint8_t> constraints=x509_nc_parse_constraints(x509_nc_parse_list(subtree,false));
        ok=(x509_nc_parse_check("base-wrong-class-rejected",constraints,san_ok,false) && ok);
    }
    {
        const std::vector<uint8_t> subtree=x509_nc_parse_subtree(x509_nc_parse_tlv(0x89,{}));
        const std::vector<uint8_t> constraints=x509_nc_parse_constraints(x509_nc_parse_list(subtree,false));
        ok=(x509_nc_parse_check("base-invalid-tag-rejected",constraints,san_ok,false) && ok);
    }
    {
        const std::vector<uint8_t> subtree=x509_nc_parse_subtree(x509_nc_parse_tlv(0xA1,x509_nc_parse_bytes("example.com")));
        const std::vector<uint8_t> constraints=x509_nc_parse_constraints(x509_nc_parse_list(subtree,false));
        ok=(x509_nc_parse_check("base-wrong-constructed-rejected",constraints,san_ok,false) && ok);
    }
    {
        const std::vector<uint8_t> item=x509_nc_parse_tlv(0x02,std::vector<uint8_t>{0x00});
        const std::vector<uint8_t> constraints=x509_nc_parse_constraints(x509_nc_parse_list(item,false));
        ok=(x509_nc_parse_check("item-not-sequence-rejected",constraints,san_ok,false) && ok);
    }
    {
        std::vector<uint8_t> malformed;
        malformed.push_back(0x30);
        malformed.push_back(0x05);
        malformed.push_back(0x82);
        malformed.push_back(0x03);
        malformed.push_back('a');
        const std::vector<uint8_t> constraints=x509_nc_parse_constraints(x509_nc_parse_list(malformed,false));
        ok=(x509_nc_parse_check("malformed-item-rejected",constraints,san_ok,false) && ok);
    }
    {
        const std::vector<uint8_t> text=x509_nc_parse_tlv(0xA1,x509_nc_parse_bytes("bad.example.com"));
        const std::vector<uint8_t> fields=x509_nc_parse_concat(list_permit_ok,x509_nc_parse_list(text,false));
        const std::vector<uint8_t> constraints=x509_nc_parse_constraints(fields);
        ok=(x509_nc_parse_check("malformed-excluded-rejected",constraints,san_ok,false) && ok);
    }
    {
        const std::vector<uint8_t> field=x509_nc_parse_tlv(0xA2,subtree_ok);
        const std::vector<uint8_t> constraints=x509_nc_parse_constraints(field);
        ok=(x509_nc_parse_check("top-unknown-field-rejected",constraints,san_ok,false) && ok);
    }
    {
        const std::vector<uint8_t> fields=x509_nc_parse_concat(list_permit_ok,list_permit_ok);
        const std::vector<uint8_t> constraints=x509_nc_parse_constraints(fields);
        ok=(x509_nc_parse_check("top-duplicate-permitted-rejected",constraints,san_ok,false) && ok);
    }
    {
        const std::vector<uint8_t> fields=x509_nc_parse_concat(list_exclude_ok,list_exclude_ok);
        const std::vector<uint8_t> constraints=x509_nc_parse_constraints(fields);
        ok=(x509_nc_parse_check("top-duplicate-excluded-rejected",constraints,san_ok,false) && ok);
    }
    {
        const std::vector<uint8_t> field=x509_nc_parse_tlv(0x80,subtree_ok);
        const std::vector<uint8_t> constraints=x509_nc_parse_constraints(field);
        ok=(x509_nc_parse_check("top-primitive-permitted-rejected",constraints,san_ok,false) && ok);
    }
    {
        const std::vector<uint8_t> constraints=x509_nc_parse_concat(x509_nc_parse_constraints(list_permit_ok),{0x00});
        ok=(x509_nc_parse_check("top-trailing-byte-rejected",constraints,san_ok,false) && ok);
    }
    {
        const std::vector<uint8_t> constraints=x509_nc_parse_tlv(0x31,list_permit_ok);
        ok=(x509_nc_parse_check("top-not-sequence-rejected",constraints,san_ok,false) && ok);
    }
    {
        std::string dns_nul="www.evil.com";
        dns_nul.push_back('\0');
        dns_nul+=".example.com";
        const std::vector<uint8_t> san=x509_nc_parse_tlv(0x30,x509_nc_parse_dns(dns_nul));
        const std::vector<uint8_t> constraints=x509_nc_parse_constraints(list_exclude_ok);
        ok=(x509_nc_parse_check("san-dns-nul-excluded",constraints,san,false) && ok);
    }
    {
        std::string email_nul="user@evil.com";
        email_nul.push_back('\0');
        email_nul+=".example.com";
        const std::vector<uint8_t> san=x509_nc_parse_tlv(0x30,x509_nc_parse_tlv(0x81,x509_nc_parse_bytes(email_nul)));
        const std::vector<uint8_t> constraints=x509_nc_parse_constraints(list_exclude_ok);
        ok=(x509_nc_parse_check("san-email-nul-excluded",constraints,san,false) && ok);
    }
    {
        std::string dns_base_nul="example.com";
        dns_base_nul.push_back('\0');
        const std::vector<uint8_t> base=x509_nc_parse_dns(dns_base_nul);
        const std::vector<uint8_t> subtree=x509_nc_parse_subtree(base);
        const std::vector<uint8_t> constraints=x509_nc_parse_constraints(x509_nc_parse_list(subtree,false));
        ok=(x509_nc_parse_check("dns-base-nul-excluded",constraints,san_allowed,false) && ok);
    }
    {
        std::string email_base_nul="example.com";
        email_base_nul.push_back('\0');
        const std::vector<uint8_t> base=x509_nc_parse_tlv(0x81,x509_nc_parse_bytes(email_base_nul));
        const std::vector<uint8_t> subtree=x509_nc_parse_subtree(base);
        const std::vector<uint8_t> constraints=x509_nc_parse_constraints(x509_nc_parse_list(subtree,false));
        ok=(x509_nc_parse_check("email-base-nul-excluded",constraints,san_allowed,false) && ok);
    }
    {
        const std::vector<uint8_t> constraints=x509_nc_parse_constraints(list_permit_ok);
        static const uint8_t dummy=0;
        bool rejected=!hasn1_x509_name_constraints_check_ex(constraints.data(),constraints.size(),&dummy,0,NULL,0);
        printf("hcrypto x509 nc parse: san-empty-octet-rejected=%d\r\n",(int)rejected);
        ok=rejected && ok;
    }
    {
        static const uint8_t empty_nc=0;
        bool rejected=!hasn1_x509_name_constraints_check_ex(&empty_nc,0,san_ok.data(),san_ok.size(),NULL,0);
        /* name_constraints==NULL表示无扩展仍返回true；非NULL零长度为损坏的空OCTET STRING。 */
        bool null_ok=hasn1_x509_name_constraints_check_ex(NULL,0,san_ok.data(),san_ok.size(),NULL,0);
        printf("hcrypto x509 nc parse: empty-nc-rejected=%d null-nc-accepted=%d\r\n",(int)rejected,(int)null_ok);
        ok=rejected && null_ok && ok;
    }
    {
        std::vector<uint8_t> trailing=x509_nc_parse_san_dns("www.example.com");
        trailing.push_back(0x00);
        const std::vector<uint8_t> constraints=x509_nc_parse_constraints(list_permit_ok);
        ok=(x509_nc_parse_check("san-trailing-rejected",constraints,trailing,false) && ok);
    }

    printf("hcrypto x509 name constraints parse: %s\r\n",ok?"ok":"failed");
    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return x509_name_constraints_parse_test(argc,argv);
}
