/*
 * hbox 单元测试
 * scrypt(RFC 7914)测试，向量来自OpenSSL evpkdf_scrypt.txt，
 * 长输出向量由OpenSSL hashlib.scrypt生成。
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>
#include "hbox.h"

static bool scrypt_test_from_hex(const char *hex,std::vector<uint8_t> &output)
{
    size_t length=strlen(hex);
    if((length%2)!=0)
    {
        return false;
    }
    output.resize(length/2);
    for(size_t i=0; i<output.size(); i++)
    {
        unsigned int value=0;
        if(sscanf(&hex[i*2],"%02x",&value)!=1)
        {
            return false;
        }
        output[i]=(uint8_t)value;
    }
    return true;
}

static bool scrypt_test_equal(const std::vector<uint8_t> &expected,const uint8_t *actual,size_t actual_length)
{
    return (expected.size()==actual_length)&&((actual_length==0)||(memcmp(expected.data(),actual,actual_length)==0));
}

int hscrypt_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;

    struct vector_t
    {
        const char *password;
        const char *salt;
        uint64_t N;
        uint32_t r;
        uint32_t p;
        const char *output;
    };
    static const vector_t vectors[]=
    {
        {"","",16,1,1,"77d6576238657b203b19ca42c18a0497f16b4844e3074ae8dfdffa3fede21442fcd0069ded0948f8326a753a0fc81f17e8d3e0fb2e0d3628cf35e20c38d18906"},
        {"","",16,1,1,"77d6576238657b203b19ca42c18a0497f16b4844e3074ae8dfdffa3fede21442fcd0069ded0948f8326a753a0fc81f17e8d3e0fb2e0d3628cf35e20c38d18906ce73206656cf8c1ead7f4f6630d0adae1fd8878b77c3b469db919f01597f613ac2f78aec5a5c67c255833119eb3e66b6977e6e7e32e0857b796dfbbc27e3e076"},
        {"password","NaCl",1024,8,16,"fdbabe1c9d3472007856e7190d01e9fe7c6ad7cbc8237830e77376634b3731622eaf30d92e22a3886ff109279d9830dac727afb94a83ee6d8360cbdfa2cc0640"},
        {"pleaseletmein","SodiumChloride",16384,8,1,"7023bdcb3afd7348461c06cd81fd38ebfda8fbba904f8e3ea9b543f6545da1f2d5432955613f0fcf62d49705242a9af9e61e85dc0d651e40dfcf017b45575887"}
    };

    for(size_t i=0; i<sizeof(vectors)/sizeof(vectors[0]); i++)
    {
        std::vector<uint8_t> expected,actual;
        bool match=scrypt_test_from_hex(vectors[i].output,expected);
        actual.resize(expected.size());
        match=match
              &&(hscrypt((const uint8_t *)vectors[i].password,strlen(vectors[i].password),(const uint8_t *)vectors[i].salt,strlen(vectors[i].salt),vectors[i].N,vectors[i].r,vectors[i].p,actual.data(),actual.size())==0)
              &&scrypt_test_equal(expected,actual.data(),actual.size());
        printf("scrypt vector %zu: %s\r\n",i,match?"ok":"failed");
        ok=ok&&match;
    }

    {
        /* 短输出,仅验证前缀与KAT一致 */
        static const uint8_t expected[]=
        {
            0x77,0xd6,0x57,0x62,0x38,0x65,0x7b,0x20,
            0x3b,0x19,0xca,0x42,0xc1,0x8a,0x04,0x97
        };
        uint8_t output[sizeof(expected)];
        bool match=(hscrypt((const uint8_t *)"",0,(const uint8_t *)"",0,16,1,1,output,sizeof(output))==0)
                   &&(memcmp(output,expected,sizeof(expected))==0);
        printf("scrypt short output: %s\r\n",match?"ok":"failed");
        ok=ok&&match;
    }

    {
        uint8_t password[8]= {0};
        uint8_t salt[8]= {0};
        uint8_t output[64];
        bool match=true;
        match=match&&(hscrypt(NULL,1,salt,sizeof(salt),16,1,1,output,sizeof(output))!=0);
        match=match&&(hscrypt(password,sizeof(password),NULL,1,16,1,1,output,sizeof(output))!=0);
        match=match&&(hscrypt(password,sizeof(password),salt,sizeof(salt),1,1,1,output,sizeof(output))!=0);
        match=match&&(hscrypt(password,sizeof(password),salt,sizeof(salt),3,1,1,output,sizeof(output))!=0);
        match=match&&(hscrypt(password,sizeof(password),salt,sizeof(salt),16,0,1,output,sizeof(output))!=0);
        match=match&&(hscrypt(password,sizeof(password),salt,sizeof(salt),16,1,0,output,sizeof(output))!=0);
        match=match&&(hscrypt(password,sizeof(password),salt,sizeof(salt),HSPSCRYPT_MAX_N+1,1,1,output,sizeof(output))!=0);
        match=match&&(hscrypt(password,sizeof(password),salt,sizeof(salt),HSPSCRYPT_MAX_N,8,1,output,sizeof(output))!=0);
        match=match&&(hscrypt(password,sizeof(password),salt,sizeof(salt),16,2,0x40000000u,output,sizeof(output))!=0);
        match=match&&(hscrypt(password,sizeof(password),salt,sizeof(salt),16,1,1,NULL,sizeof(output))!=0);
        match=match&&(hscrypt(password,sizeof(password),salt,sizeof(salt),16,1,1,output,0)!=0);
        match=match&&(hscrypt(password,sizeof(password),salt,sizeof(salt),16,1,1,output,HSPSCRYPT_MAX_OUTPUT_LENGTH+1)!=0);
        printf("scrypt error parameters: %s\r\n",match?"ok":"failed");
        ok=ok&&match;
    }

    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hscrypt_test(argc,argv);
}
