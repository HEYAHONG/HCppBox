/*
 * hbox 单元测试
 * X.509 NameConstraints URI主机匹配测试。
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "hbox.h"

static size_t x509_uri_test_tlv(uint8_t *out,size_t out_size,uint8_t tag,const uint8_t *value,size_t value_length)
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

static size_t x509_uri_test_constraints_len(uint8_t *out,size_t out_size,const uint8_t *base,size_t base_length,bool permitted)
{
    uint8_t general_name[128];
    uint8_t subtree[160];
    uint8_t tagged[224];
    size_t general_name_length=x509_uri_test_tlv(general_name,sizeof(general_name),0x86,base,base_length);
    size_t subtree_length=x509_uri_test_tlv(subtree,sizeof(subtree),0x30,general_name,general_name_length);
    size_t tagged_length=x509_uri_test_tlv(tagged,sizeof(tagged),permitted?0xA0:0xA1,subtree,subtree_length);
    return x509_uri_test_tlv(out,out_size,0x30,tagged,tagged_length);
}

static size_t x509_uri_test_san_len(uint8_t *out,size_t out_size,const uint8_t *uri,size_t uri_length)
{
    uint8_t general_name[256];
    size_t general_name_length=x509_uri_test_tlv(general_name,sizeof(general_name),0x86,uri,uri_length);
    return x509_uri_test_tlv(out,out_size,0x30,general_name,general_name_length);
}

static bool x509_uri_test_check_len(const char *label,const uint8_t *base,size_t base_length,const uint8_t *uri,size_t uri_length,bool permitted,bool expected)
{
    uint8_t constraints[256];
    uint8_t san[512];
    size_t constraints_length=x509_uri_test_constraints_len(constraints,sizeof(constraints),base,base_length,permitted);
    size_t san_length=x509_uri_test_san_len(san,sizeof(san),uri,uri_length);
    bool result=(constraints_length!=0) && (san_length!=0)
                && hasn1_x509_name_constraints_check(constraints,constraints_length,san,san_length);
    printf("hcrypto x509 uri constraints: %s %s -> %d\r\n",label,permitted?"permitted":"excluded",(int)result);
    return result==expected;
}

static bool x509_uri_test_check(const char *base,const char *uri,bool permitted,bool expected)
{
    char label[256];
    snprintf(label,sizeof(label),"%s %s",base,uri);
    return x509_uri_test_check_len(label,(const uint8_t *)base,strlen(base),(const uint8_t *)uri,strlen(uri),permitted,expected);
}

int x509_name_constraints_uri_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;

    ok=(x509_uri_test_check("example.com","https://evil.example.com",true,false) && ok);
    ok=(x509_uri_test_check("example.com","https://example.com",true,true) && ok);
    ok=(x509_uri_test_check("example.com","https://example.com:8443/path",true,true) && ok);
    ok=(x509_uri_test_check("example.com","https://user:pass@example.com/path",true,true) && ok);
    ok=(x509_uri_test_check(".example.com","https://evil.example.com",true,true) && ok);
    ok=(x509_uri_test_check(".example.com","https://example.com",true,false) && ok);
    ok=(x509_uri_test_check("example.com","https://example.com",false,false) && ok);
    ok=(x509_uri_test_check("example.com","https://evil.example.com",false,true) && ok);
    ok=(x509_uri_test_check("2001:db8::1","https://[2001:db8::1]/",true,true) && ok);
    ok=(x509_uri_test_check("2001:db8::1","https://[2001:db8::2]/",true,false) && ok);
    ok=(x509_uri_test_check("2001:db8::1","https://[2001:db8::1]:443/path",true,true) && ok);
    ok=(x509_uri_test_check("example.com","https://[2001:db8::1]:443/path",true,false) && ok);
    ok=(x509_uri_test_check("Example.COM","HTTPS://USER:PASS@EXAMPLE.COM:443/path",true,true) && ok);
    ok=(x509_uri_test_check("example.com","https://user@evil@example.com:443/path",true,true) && ok);
    ok=(x509_uri_test_check("example.com","https://example.com",true,true) && ok);
    ok=(x509_uri_test_check("example.com","example.com",true,false) && ok);
    ok=(x509_uri_test_check("2001","https://2001:db8::1/path",true,false) && ok);
    ok=(x509_uri_test_check("example.com","https://example.com:abc/path",true,false) && ok);
    ok=(x509_uri_test_check("example.com","https://example.com:65536/path",true,false) && ok);
    ok=(x509_uri_test_check(".example.com","https://user@evil.example.com:443/path",true,true) && ok);
    ok=(x509_uri_test_check(".example.com","https://user@example.com:443/path",true,false) && ok);

    /* URI SAN或约束base中嵌入NUL必须拒绝，不得按后缀/主机名匹配。 */
    {
        static const uint8_t base_example[]=".example.com";
        static const uint8_t base_example_no_dot[]="example.com";
        static const uint8_t base_nul[]="example.com\0.evil.com";
        static const uint8_t base_nul_len[]="example.com\0";
        static const uint8_t uri_nul[]="https://evil.com\0.example.com/";
        static const uint8_t uri_valid[]="https://evil.example.com/path";
        static const uint8_t uri_other[]="https://example.com/path";
        ok=(x509_uri_test_check_len("uri-nul-permitted",base_example,sizeof(base_example)-1,uri_nul,sizeof(uri_nul)-1,true,false) && ok);
        ok=(x509_uri_test_check_len("uri-nul-excluded",base_example_no_dot,sizeof(base_example_no_dot)-1,uri_nul,sizeof(uri_nul)-1,false,false) && ok);
        ok=(x509_uri_test_check_len("uri-base-nul-permitted",base_nul,sizeof(base_nul)-1,uri_valid,sizeof(uri_valid)-1,true,false) && ok);
        ok=(x509_uri_test_check_len("uri-base-nul-excluded",base_nul,sizeof(base_nul)-1,uri_valid,sizeof(uri_valid)-1,false,false) && ok);
        ok=(x509_uri_test_check_len("uri-base-trailing-nul",base_nul_len,sizeof(base_nul_len)-1,uri_other,sizeof(uri_other)-1,true,false) && ok);
        ok=(x509_uri_test_check_len("uri-valid-retained",base_example,sizeof(base_example)-1,uri_valid,sizeof(uri_valid)-1,true,true) && ok);
    }

    printf("hcrypto x509 uri name constraints: %s\r\n",ok?"ok":"failed");
    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return x509_name_constraints_uri_test(argc,argv);
}
