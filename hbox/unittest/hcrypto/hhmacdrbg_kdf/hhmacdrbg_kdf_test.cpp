/*
 * hbox 单元测试
 * HMAC-DRBG KDF(SP 800-90A)测试，向量来自OpenSSL evpkdf_hmac_drbg.txt。
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>
#include "hbox.h"

static bool hmacdrbg_test_from_hex(const char *hex,std::vector<uint8_t> &output)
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

static bool hmacdrbg_test_equal(const std::vector<uint8_t> &expected,const uint8_t *actual,size_t actual_length)
{
    return (expected.size()==actual_length)&&((actual_length==0)||(memcmp(expected.data(),actual,actual_length)==0));
}

int hhmacdrbg_kdf_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;

    struct drbg_vector_t
    {
        hhkdf_hash_t hash;
        const char *entropy;
        const char *nonce;
        const char *output;
    };
    static const drbg_vector_t vectors[]=
    {
        {HHKDF_HASH_SHA1,"411602cb19a6ccc34494d79d98ef1e7ed5af25f7","8151325dcdbae9e0ff95f9f9658432dbedfdb209","7bdb6b0ff756e1bb5d53583ef979082f9ad5bd5b"},
        {HHKDF_HASH_SHA1,"69c7548c21d0dfea6b9a51c9ead4e27c33d3b3f180316e5bcab92c933f0e4dbc","0000000000000000000000008151325dcdbae9e0ff95f9f9658432dbedfdb209","888fa6f7738a41bdc9846466abdb8174c0338250ae50ce955ca16230f9cbd53e"},
        {HHKDF_HASH_SHA256,"69c7548c21d0dfea6b9a51c9ead4e27c33d3b3f180316e5bcab92c933f0e4dbc","9f86d081884c7d659a2feaa0c55ad015a3bf4f1b2b0b822cd15d6c15b0f00a08","1d6ce6dda1c5d37307839cd03ab0a5cbb18e60d800937d67dfb4479aac8dead7"}
    };

    for(size_t i=0; i<sizeof(vectors)/sizeof(vectors[0]); i++)
    {
        std::vector<uint8_t> entropy,nonce,expected,actual;
        bool match=hmacdrbg_test_from_hex(vectors[i].entropy,entropy)
                   &&hmacdrbg_test_from_hex(vectors[i].nonce,nonce)
                   &&hmacdrbg_test_from_hex(vectors[i].output,expected);
        actual.resize(expected.size());
        match=match
              &&(hhmacdrbg_kdf(vectors[i].hash,entropy.data(),entropy.size(),nonce.data(),nonce.size(),NULL,0,actual.data(),actual.size())==0)
              &&hmacdrbg_test_equal(expected,actual.data(),actual.size());
        printf("hmacdrbg_kdf vector %zu: %s\r\n",i,match?"ok":"failed");
        ok=ok&&match;
    }

    {
        std::vector<uint8_t> entropy,nonce,personalization;
        std::vector<uint8_t> first(32),second(32);
        bool match=hmacdrbg_test_from_hex("69c7548c21d0dfea6b9a51c9ead4e27c33d3b3f180316e5bcab92c933f0e4dbc",entropy)
                   &&hmacdrbg_test_from_hex("8151325dcdbae9e0ff95f9f9658432dbedfdb209",nonce)
                   &&hmacdrbg_test_from_hex("68656c6c6f",personalization);
        match=match
              &&(hhmacdrbg_kdf(HHKDF_HASH_SHA256,entropy.data(),entropy.size(),nonce.data(),nonce.size(),personalization.data(),personalization.size(),first.data(),first.size())==0)
              &&(hhmacdrbg_kdf(HHKDF_HASH_SHA256,entropy.data(),entropy.size(),nonce.data(),nonce.size(),personalization.data(),personalization.size(),second.data(),second.size())==0)
              &&(memcmp(first.data(),second.data(),first.size())==0);
        printf("hmacdrbg_kdf personalization repeatability: %s\r\n",match?"ok":"failed");
        ok=ok&&match;
    }

    {
        uint8_t entropy[32]= {0};
        uint8_t nonce[16]= {0};
        uint8_t output[32];
        bool match=true;
        match=match&&(hhmacdrbg_kdf(HHKDF_HASH_SHA256,NULL,0,nonce,sizeof(nonce),NULL,0,output,sizeof(output))!=0);
        match=match&&(hhmacdrbg_kdf(HHKDF_HASH_SHA256,entropy,sizeof(entropy),NULL,0,NULL,0,output,sizeof(output))!=0);
        match=match&&(hhmacdrbg_kdf((hhkdf_hash_t)0,entropy,sizeof(entropy),nonce,sizeof(nonce),NULL,0,output,sizeof(output))!=0);
        match=match&&(hhmacdrbg_kdf(HHKDF_HASH_SHA256,entropy,sizeof(entropy),nonce,sizeof(nonce),NULL,1,output,sizeof(output))!=0);
        match=match&&(hhmacdrbg_kdf(HHKDF_HASH_SHA256,entropy,sizeof(entropy),nonce,sizeof(nonce),NULL,0,output,0)!=0);
        match=match&&(hhmacdrbg_kdf(HHKDF_HASH_SHA256,entropy,sizeof(entropy),nonce,sizeof(nonce),NULL,0,NULL,sizeof(output))!=0);
        std::vector<uint8_t> too_long(HHMACDRBG_KDF_MAX_OUTPUT_LENGTH+1);
        match=match&&(hhmacdrbg_kdf(HHKDF_HASH_SHA256,entropy,sizeof(entropy),nonce,sizeof(nonce),NULL,0,too_long.data(),too_long.size())!=0);
        printf("hmacdrbg_kdf error parameters: %s\r\n",match?"ok":"failed");
        ok=ok&&match;
    }

    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hhmacdrbg_kdf_test(argc,argv);
}
