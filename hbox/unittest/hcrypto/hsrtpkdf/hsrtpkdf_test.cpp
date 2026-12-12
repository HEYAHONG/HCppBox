/*
 * hbox 单元测试
 * SRTP KDF(RFC 3711)测试，向量来自OpenSSL evpkdf_srtp.txt。
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>
#include "hbox.h"

static bool srtpkdf_test_from_hex(const char *hex,std::vector<uint8_t> &output)
{
    if(hex==NULL)
    {
        output.clear();
        return true;
    }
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

static bool srtpkdf_test_equal(const std::vector<uint8_t> &expected,const uint8_t *actual,size_t actual_length)
{
    return (expected.size()==actual_length)&&((actual_length==0)||(memcmp(expected.data(),actual,actual_length)==0));
}

int hsrtpkdf_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;

    struct srtp_vector_t
    {
        hsrtpkdf_cipher_t cipher;
        uint32_t kdr;
        uint32_t label;
        const char *key;
        const char *salt;
        const char *index;
        const char *output;
    };
    static const srtp_vector_t vectors[]=
    {
        {HSRTPKDF_CIPHER_AES128_CTR,0,0,"E1F97A0D3E018BE0D64FA32C06DE4139","0EC675AD498AFEEBB6960B3AABE6","000000000000","C61E7A93744F39EE10734AFE3FF7A087"},
        {HSRTPKDF_CIPHER_AES128_CTR,0,2,"E1F97A0D3E018BE0D64FA32C06DE4139","0EC675AD498AFEEBB6960B3AABE6","000000000000","30CBBC08863D8C85D49DB34A9AE1"},
        {HSRTPKDF_CIPHER_AES128_CTR,0,1,"E1F97A0D3E018BE0D64FA32C06DE4139","0EC675AD498AFEEBB6960B3AABE6","000000000000","CEBE321F6FF7716B6FD4AB49AF256A156D38BAA4"},
        {HSRTPKDF_CIPHER_AES128_CTR,1,0,"8C307F105F79D5D2C26B1A933AE22CD5","563B4C15458D977B68080242CEE1","08284B49F520","A920DF50EAA111D03FBE9B203121C07D"},
        {HSRTPKDF_CIPHER_AES128_CTR,1,1,"8C307F105F79D5D2C26B1A933AE22CD5","563B4C15458D977B68080242CEE1","08284B49F520","A337DC070C0DAFA942F1E3A27ACD3C9917CE4B4D"},
        {HSRTPKDF_CIPHER_AES128_CTR,1,2,"8C307F105F79D5D2C26B1A933AE22CD5","563B4C15458D977B68080242CEE1","08284B49F520","9E2BC99C86037F2AD98D72927428"},
        {HSRTPKDF_CIPHER_AES128_CTR,1,3,"8C307F105F79D5D2C26B1A933AE22CD5","563B4C15458D977B68080242CEE1","69B62109","94D76CA7ADB05B8631CF62538D97BE74"},
        {HSRTPKDF_CIPHER_AES128_CTR,1,4,"8C307F105F79D5D2C26B1A933AE22CD5","563B4C15458D977B68080242CEE1","69B62109","FA02251D693645BC1001F83C5A13CB3E3D77F7EA"},
        {HSRTPKDF_CIPHER_AES128_CTR,2,0,"127A535F66D5D43135E5DB87F04AF2DB","82D0D04DC693E29E0FE7FECBF041","3D6FECDCE1BE","A2F4D858CCDF585D9C5CA787C5A3031F"}
    };

    for(size_t i=0; i<sizeof(vectors)/sizeof(vectors[0]); i++)
    {
        std::vector<uint8_t> key,salt,index,expected,actual;
        bool match=srtpkdf_test_from_hex(vectors[i].key,key)
                   &&srtpkdf_test_from_hex(vectors[i].salt,salt)
                   &&srtpkdf_test_from_hex(vectors[i].index,index)
                   &&srtpkdf_test_from_hex(vectors[i].output,expected);
        actual.resize(expected.size());
        match=match
              &&(hsrtpkdf(vectors[i].cipher,vectors[i].label,vectors[i].kdr,key.data(),key.size(),salt.data(),salt.size(),index.data(),index.size(),actual.data(),actual.size())==0)
              &&srtpkdf_test_equal(expected,actual.data(),actual.size());
        printf("srtpkdf vector %zu: %s\r\n",i,match?"ok":"failed");
        ok=ok&&match;
    }

    {
        uint8_t key[16]= {0};
        uint8_t salt[14]= {0};
        uint8_t index[6]= {0};
        uint8_t output[32];
        bool match=true;
        match=match&&(hsrtpkdf((hsrtpkdf_cipher_t)0,0,0,key,sizeof(key),salt,sizeof(salt),index,sizeof(index),output,16)!=0);
        match=match&&(hsrtpkdf(HSRTPKDF_CIPHER_AES128_CTR,8,0,key,sizeof(key),salt,sizeof(salt),index,sizeof(index),output,16)!=0);
        match=match&&(hsrtpkdf(HSRTPKDF_CIPHER_AES128_CTR,0,0,NULL,0,salt,sizeof(salt),index,sizeof(index),output,16)!=0);
        match=match&&(hsrtpkdf(HSRTPKDF_CIPHER_AES128_CTR,0,0,key,sizeof(key),NULL,0,index,sizeof(index),output,16)!=0);
        match=match&&(hsrtpkdf(HSRTPKDF_CIPHER_AES128_CTR,0,0,key,sizeof(key),salt,13,index,sizeof(index),output,16)!=0);
        match=match&&(hsrtpkdf(HSRTPKDF_CIPHER_AES128_CTR,0,0,key,sizeof(key),salt,sizeof(salt),index,sizeof(index),output,15)!=0);
        match=match&&(hsrtpkdf(HSRTPKDF_CIPHER_AES128_CTR,0,5,key,sizeof(key),salt,sizeof(salt),index,sizeof(index),output,16)!=0);
        match=match&&(hsrtpkdf(HSRTPKDF_CIPHER_AES128_CTR,0,0x10000000u,key,sizeof(key),salt,sizeof(salt),index,sizeof(index),output,16)!=0);
        match=match&&(hsrtpkdf(HSRTPKDF_CIPHER_AES128_CTR,0,1,key,sizeof(key),salt,sizeof(salt),index,5,output,16)!=0);
        match=match&&(hsrtpkdf(HSRTPKDF_CIPHER_AES128_CTR,0,0,key,sizeof(key),salt,sizeof(salt),NULL,0,NULL,16)!=0);
        printf("srtpkdf error parameters: %s\r\n",match?"ok":"failed");
        ok=ok&&match;
    }

    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hsrtpkdf_test(argc,argv);
}
