/*
 * hbox 单元测试
 * X.509 NameConstraints emailAddress匹配测试。
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "hbox.h"

static size_t x509_email_test_tlv(uint8_t *out,size_t out_size,uint8_t tag,const uint8_t *value,size_t value_length)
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

static size_t x509_email_test_constraints(uint8_t *out,size_t out_size,const char *base,bool permitted)
{
    uint8_t general_name[128];
    uint8_t subtree[160];
    uint8_t tagged[224];
    size_t general_name_length=x509_email_test_tlv(general_name,sizeof(general_name),0x81,(const uint8_t *)base,strlen(base));
    size_t subtree_length=x509_email_test_tlv(subtree,sizeof(subtree),0x30,general_name,general_name_length);
    size_t tagged_length=x509_email_test_tlv(tagged,sizeof(tagged),permitted?0xA0:0xA1,subtree,subtree_length);
    return x509_email_test_tlv(out,out_size,0x30,tagged,tagged_length);
}

static size_t x509_email_test_san(uint8_t *out,size_t out_size,const char *email)
{
    uint8_t general_name[256];
    size_t general_name_length=x509_email_test_tlv(general_name,sizeof(general_name),0x81,(const uint8_t *)email,strlen(email));
    return x509_email_test_tlv(out,out_size,0x30,general_name,general_name_length);
}

static bool x509_email_test_check(const char *base,const char *email,bool permitted,bool expected)
{
    uint8_t constraints[256];
    uint8_t san[512];
    size_t constraints_length=x509_email_test_constraints(constraints,sizeof(constraints),base,permitted);
    size_t san_length=x509_email_test_san(san,sizeof(san),email);
    bool result=(constraints_length!=0) && (san_length!=0)
                && hasn1_x509_name_constraints_check(constraints,constraints_length,san,san_length);
    printf("hcrypto x509 email constraints: %s %s %s -> %d\r\n",permitted?"permitted":"excluded",base,email,(int)result);
    return result==expected;
}

int x509_name_constraints_email_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;

    ok=(x509_email_test_check("User@example.com","User@example.com",true,true) && ok);
    ok=(x509_email_test_check("User@example.com","user@example.com",true,false) && ok);
    ok=(x509_email_test_check("User@example.com","User@EXAMPLE.COM",true,true) && ok);
    ok=(x509_email_test_check("User@example.com","user@EXAMPLE.COM",true,false) && ok);
    ok=(x509_email_test_check("User@example.com","User@sub.example.com",true,false) && ok);
    ok=(x509_email_test_check("User@example.com","User@example.com",false,false) && ok);
    ok=(x509_email_test_check("User@example.com","user@example.com",false,true) && ok);
    ok=(x509_email_test_check("User@example.com","user@EXAMPLE.COM",false,true) && ok);
    ok=(x509_email_test_check("example.com","user@example.com",true,true) && ok);
    ok=(x509_email_test_check("example.com","user@sub.example.com",true,false) && ok);
    ok=(x509_email_test_check(".example.com","user@Sub.Example.Com",true,true) && ok);
    ok=(x509_email_test_check(".example.com","user@example.com",true,false) && ok);
    ok=(x509_email_test_check(".example.com","user@evil.example.com",false,false) && ok);

    printf("hcrypto x509 email name constraints: %s\r\n",ok?"ok":"failed");
    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return x509_name_constraints_email_test(argc,argv);
}
