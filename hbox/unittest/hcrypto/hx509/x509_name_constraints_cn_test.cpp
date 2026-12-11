/*
 * hbox 单元测试
 * X.509 NameConstraints CN回退DNS匹配测试。
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "hbox.h"

static size_t x509_cn_test_tlv(uint8_t *out,size_t out_size,uint8_t tag,const uint8_t *value,size_t value_length)
{
    if((out_size<(value_length+2)) || (value_length>=128))
    {
        return 0;
    }
    out[0]=tag;
    out[1]=(uint8_t)value_length;
    if(value_length>0)
    {
        memcpy(out+2,value,value_length);
    }
    return value_length+2;
}

static size_t x509_cn_test_constraints(uint8_t *out,size_t out_size,const char *base,bool permitted)
{
    uint8_t general_name[128];
    uint8_t subtree[160];
    uint8_t tagged[224];
    size_t general_name_length=x509_cn_test_tlv(general_name,sizeof(general_name),0x82,(const uint8_t *)base,strlen(base));
    size_t subtree_length=x509_cn_test_tlv(subtree,sizeof(subtree),0x30,general_name,general_name_length);
    size_t tagged_length=x509_cn_test_tlv(tagged,sizeof(tagged),permitted?0xA0:0xA1,subtree,subtree_length);
    return x509_cn_test_tlv(out,out_size,0x30,tagged,tagged_length);
}

static size_t x509_cn_test_subject(uint8_t *out,size_t out_size,const char *cn)
{
    static const uint8_t oid_cn[]={0x55,0x04,0x03};
    uint8_t oid[16];
    uint8_t string[128];
    uint8_t attribute_value[160];
    uint8_t attribute[192];
    uint8_t rdn[224];
    size_t oid_length=x509_cn_test_tlv(oid,sizeof(oid),0x06,oid_cn,sizeof(oid_cn));
    size_t string_length=x509_cn_test_tlv(string,sizeof(string),0x0C,(const uint8_t *)cn,strlen(cn));
    if((oid_length==0) || (string_length==0) || ((oid_length+string_length)>sizeof(attribute_value)))
    {
        return 0;
    }
    memcpy(attribute_value,oid,oid_length);
    memcpy(attribute_value+oid_length,string,string_length);
    size_t attribute_length=x509_cn_test_tlv(attribute,sizeof(attribute),0x30,attribute_value,oid_length+string_length);
    if(attribute_length==0)
    {
        return 0;
    }
    size_t rdn_length=x509_cn_test_tlv(rdn,sizeof(rdn),0x31,attribute,attribute_length);
    if(rdn_length==0)
    {
        return 0;
    }
    return x509_cn_test_tlv(out,out_size,0x30,rdn,rdn_length);
}

static bool x509_cn_test_check(const char *base,const char *cn,bool permitted,bool expected)
{
    uint8_t constraints[256];
    uint8_t subject[256];
    size_t constraints_length=x509_cn_test_constraints(constraints,sizeof(constraints),base,permitted);
    size_t subject_length=x509_cn_test_subject(subject,sizeof(subject),cn);
    bool result=(constraints_length!=0) && (subject_length!=0)
                && hasn1_x509_name_constraints_check_ex(constraints,constraints_length,NULL,0,subject,subject_length);
    printf("hcrypto x509 cn constraints: %s %s %s -> %d\r\n",permitted?"permitted":"excluded",base,cn,(int)result);
    return result==expected;
}

int x509_name_constraints_cn_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;

    ok=(x509_cn_test_check("example.com","www.example.com",true,true) && ok);
    ok=(x509_cn_test_check("example.com","example.com.",true,true) && ok);
    ok=(x509_cn_test_check("example.com","evil.com.",true,false) && ok);
    ok=(x509_cn_test_check("example.com","example.com.",false,false) && ok);
    ok=(x509_cn_test_check(".example.com","www.example.com.",true,true) && ok);
    ok=(x509_cn_test_check(".example.com","*.example.com",true,false) && ok);
    ok=(x509_cn_test_check("example.com","*.example.com",false,false) && ok);
    ok=(x509_cn_test_check("example.com","*.evil.com.",false,false) && ok);

    printf("hcrypto x509 cn name constraints: %s\r\n",ok?"ok":"failed");
    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return x509_name_constraints_cn_test(argc,argv);
}
