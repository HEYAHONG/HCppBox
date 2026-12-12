/*
 * hbox 单元测试
 * PVK KDF测试，向量来自OpenSSL evpkdf_pvkkdf.txt。
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>
#include "hbox.h"

static bool pvkkdf_test_from_hex(const char *hex,std::vector<uint8_t> &output)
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

static bool pvkkdf_test_equal(const std::vector<uint8_t> &expected,const uint8_t *actual,size_t actual_length)
{
    return (expected.size()==actual_length)&&((actual_length==0)||(memcmp(expected.data(),actual,actual_length)==0));
}

int hpvkkdf_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;

    struct pvk_vector_t
    {
        hpvkkdf_hash_t hash;
        const char *password;
        const char *salt;
        const char *output;
    };
    static const pvk_vector_t vectors[]=
    {
        {HPVKKDF_HASH_MD5,"password","saltsalt","AE7CF6D3A33A2117FA4F008D66F6D26F"},
        {HPVKKDF_HASH_MD5,"password","salt","67A1E09BB1F83F5007DC119C14D663AA"},
        {HPVKKDF_HASH_MD4,"password","saltsalt","E85DE988BB00EF61067A0506DFB044EE"}
    };

    for(size_t i=0; i<sizeof(vectors)/sizeof(vectors[0]); i++)
    {
        std::vector<uint8_t> expected,actual;
        bool match=pvkkdf_test_from_hex(vectors[i].output,expected);
        actual.resize(expected.size());
        match=match
              &&(hpvkkdf(vectors[i].hash,(const uint8_t *)vectors[i].password,strlen(vectors[i].password),(const uint8_t *)vectors[i].salt,strlen(vectors[i].salt),actual.data(),actual.size())==0)
              &&pvkkdf_test_equal(expected,actual.data(),actual.size());
        printf("pvkkdf vector %zu: %s\r\n",i,match?"ok":"failed");
        ok=ok&&match;
    }

    {
        uint8_t password[16]= {0};
        uint8_t salt[8]= {0};
        uint8_t output[32];
        bool match=true;
        match=match&&(hpvkkdf((hpvkkdf_hash_t)0,password,8,salt,sizeof(salt),output,16)!=0);
        match=match&&(hpvkkdf(HPVKKDF_HASH_MD5,NULL,0,salt,sizeof(salt),output,16)!=0);
        match=match&&(hpvkkdf(HPVKKDF_HASH_MD5,password,8,NULL,0,output,16)!=0);
        match=match&&(hpvkkdf(HPVKKDF_HASH_MD5,password,8,salt,sizeof(salt),output,15)!=0);
        match=match&&(hpvkkdf(HPVKKDF_HASH_MD4,password,8,salt,sizeof(salt),output,20)!=0);
        match=match&&(hpvkkdf(HPVKKDF_HASH_SHA1,password,8,salt,sizeof(salt),output,16)!=0);
        match=match&&(hpvkkdf(HPVKKDF_HASH_MD5,password,8,salt,sizeof(salt),NULL,16)!=0);
        printf("pvkkdf error parameters: %s\r\n",match?"ok":"failed");
        ok=ok&&match;
    }

    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hpvkkdf_test(argc,argv);
}
