/*
 * hbox 单元测试
 * SSH KDF(RFC 4253)测试，向量来自OpenSSL evpkdf_ssh.txt。
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>
#include "hbox.h"

static bool sshkdf_test_from_hex(const char *hex,std::vector<uint8_t> &output)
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

static bool sshkdf_test_equal(const std::vector<uint8_t> &expected,const uint8_t *actual,size_t actual_length)
{
    return (expected.size()==actual_length)&&((actual_length==0)||(memcmp(expected.data(),actual,actual_length)==0));
}

int hsshkdf_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;

    static const char *sha1_key="0000008055bae931c07fd824bf10add1902b6fbc7c665347383498a686929ff5a25f8e40cb6645ea814fb1a5e0a11f852f86255641e5ed986e83a78bc8269480eac0b0dfd770cab92e7a28dd87ff452466d6ae867cead63b366b1c286e6c4811a9f14c27aea14c5171d49b78c06e3735d36e6a3be321dd5fc82308f34ee1cb17fba94a59";
    static const char *sha1_hash="a4ebd45934f56792b5112dcd75a1075fdc889245";
    struct sha1_vector_t
    {
        hsshkdf_type_t type;
        const char *output;
    };
    static const sha1_vector_t sha1_vectors[]=
    {
        {HSSHKDF_TYPE_A,"e2f627c0b43f1ac1"},
        {HSSHKDF_TYPE_B,"58471445f342b181"},
        {HSSHKDF_TYPE_C,"1ca9d310f86d51f6cb8e7007cb2b220d55c5281ce680b533"},
        {HSSHKDF_TYPE_D,"2c60df8603d34cc1dbb03c11f725a44b44008851c73d6844"},
        {HSSHKDF_TYPE_E,"472eb8a26166ae6aa8e06868e45c3b26e6eeed06"},
        {HSSHKDF_TYPE_F,"e3e2fdb9d7bc21165a3dbe47e1eceb7764390bab"}
    };

    std::vector<uint8_t> key,xcghash,session_id;
    bool vectors_ok=sshkdf_test_from_hex(sha1_key,key)
                    &&sshkdf_test_from_hex(sha1_hash,xcghash)
                    &&sshkdf_test_from_hex(sha1_hash,session_id);
    for(size_t i=0; i<sizeof(sha1_vectors)/sizeof(sha1_vectors[0]); i++)
    {
        std::vector<uint8_t> expected,actual;
        bool match=vectors_ok&&sshkdf_test_from_hex(sha1_vectors[i].output,expected);
        actual.resize(expected.size());
        match=match
              &&(hsshkdf(HHKDF_HASH_SHA1,sha1_vectors[i].type,key.data(),key.size(),xcghash.data(),xcghash.size(),session_id.data(),session_id.size(),actual.data(),actual.size())==0)
              &&sshkdf_test_equal(expected,actual.data(),actual.size());
        printf("sshkdf sha1 vector %zu: %s\r\n",i,match?"ok":"failed");
        ok=ok&&match;
    }

    {
        std::vector<uint8_t> key256,h256,expected,actual;
        bool match=sshkdf_test_from_hex("0000008100875c551cef526a4a8be1a7df27e9ed354bac9afb71f53dbae905679d14f9faf2469c53457cf80a366be278965ba6255276ca2d9f4a97d271f71e50d8a9ec46253a6a906ac2c5e4f48b27a63ce08d80390a492aa43bad9d882ccac23dac88bcada4b4d426a362083dab6569c54c224dd2d87643aa227693e141ad1630ce13144e",key256)
                   &&sshkdf_test_from_hex("0e683fc8a9ed7c2ff02def23b2745ebc99b267daa86a4aa7697239088253f642",h256)
                   &&sshkdf_test_from_hex("41ff2ead1683f1e6",expected);
        actual.resize(expected.size());
        match=match
              &&(hsshkdf(HHKDF_HASH_SHA256,HSSHKDF_TYPE_A,key256.data(),key256.size(),h256.data(),h256.size(),h256.data(),h256.size(),actual.data(),actual.size())==0)
              &&sshkdf_test_equal(expected,actual.data(),actual.size());
        printf("sshkdf sha256 vector: %s\r\n",match?"ok":"failed");
        ok=ok&&match;
    }

    {
        uint8_t key[16]= {0};
        uint8_t hash[20]= {0};
        uint8_t output[32];
        bool match=true;
        match=match&&(hsshkdf(HHKDF_HASH_SHA1,(hsshkdf_type_t)'G',key,sizeof(key),hash,sizeof(hash),hash,sizeof(hash),output,sizeof(output))!=0);
        match=match&&(hsshkdf((hhkdf_hash_t)0,HSSHKDF_TYPE_A,key,sizeof(key),hash,sizeof(hash),hash,sizeof(hash),output,sizeof(output))!=0);
        match=match&&(hsshkdf(HHKDF_HASH_SHA1,HSSHKDF_TYPE_A,NULL,0,hash,sizeof(hash),hash,sizeof(hash),output,sizeof(output))!=0);
        match=match&&(hsshkdf(HHKDF_HASH_SHA1,HSSHKDF_TYPE_A,key,sizeof(key),NULL,0,hash,sizeof(hash),output,sizeof(output))!=0);
        match=match&&(hsshkdf(HHKDF_HASH_SHA1,HSSHKDF_TYPE_A,key,sizeof(key),hash,sizeof(hash),NULL,0,output,sizeof(output))!=0);
        match=match&&(hsshkdf(HHKDF_HASH_SHA1,HSSHKDF_TYPE_A,key,sizeof(key),hash,sizeof(hash),hash,sizeof(hash),NULL,sizeof(output))!=0);
        match=match&&(hsshkdf(HHKDF_HASH_SHA1,HSSHKDF_TYPE_A,key,sizeof(key),hash,sizeof(hash),hash,sizeof(hash),output,0)!=0);
        printf("sshkdf error parameters: %s\r\n",match?"ok":"failed");
        ok=ok&&match;
    }

    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hsshkdf_test(argc,argv);
}
