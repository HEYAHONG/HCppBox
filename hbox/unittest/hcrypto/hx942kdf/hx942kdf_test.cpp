/*
 * hbox 单元测试
 * X942KDF(ANSI X9.42)测试，向量来自OpenSSL evpkdf_x942.txt。
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>
#include "hbox.h"

static bool x942_test_from_hex(const char *hex,std::vector<uint8_t> &output)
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

static bool x942_test_equal(const std::vector<uint8_t> &expected,const uint8_t *actual,size_t actual_length)
{
    return (expected.size()==actual_length)&&((actual_length==0)||(memcmp(expected.data(),actual,actual_length)==0));
}

int hx942kdf_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;

    {
        std::vector<uint8_t> secret,expected,actual;
        bool match=x942_test_from_hex("000102030405060708090a0b0c0d0e0f10111213",secret)
                   &&x942_test_from_hex("7966a03822281ea3eb08d9bc695bd8ff",expected);
        actual.resize(expected.size());
        match=match
              &&(hx942kdf(HHKDF_HASH_SHA256,HX942KDF_KEY_ALGORITHM_AES128_WRAP,secret.data(),secret.size(),NULL,0,NULL,0,NULL,0,NULL,0,true,actual.data(),actual.size())==0)
              &&x942_test_equal(expected,actual.data(),actual.size());
        printf("x942kdf keybits vector: %s\r\n",match?"ok":"failed");
        ok=ok&&match;
    }

    struct vector_t
    {
        hhkdf_hash_t hash;
        hx942kdf_key_algorithm_t algorithm;
        const char *secret;
        const char *partyu;
        const char *partyv;
        const char *supp_pub;
        const char *supp_priv;
        const char *output;
    };
    static const vector_t vectors[]=
    {
        {
            HHKDF_HASH_SHA256,HX942KDF_KEY_ALGORITHM_AES256_WRAP,
            "000102030405060708090a0b0c0d0e0f10111213",
            "0123456789abcdef","fedcba9876543210","12345678","87654321",
            "c3f3262ad5f8a2472facd6e4f5d78aff3d0ab1f2f7454da3ff1b7891a4847ddc"
        },
        {
            HHKDF_HASH_SHA384,HX942KDF_KEY_ALGORITHM_AES256_WRAP,
            "000102030405060708090a0b0c0d0e0f10111213",
            "0123456789abcdef","fedcba9876543210","12345678","87654321",
            "95b66ee65140e85d5cd538a69f40b25424914492d115079beb4493b1bc61b138"
        },
        {
            HHKDF_HASH_SHA512,HX942KDF_KEY_ALGORITHM_AES256_WRAP,
            "000102030405060708090a0b0c0d0e0f10111213",
            "0123456789abcdef","fedcba9876543210","12345678","87654321",
            "ce817b7bf7c8088a01179d4ae1e5ed6551497f5cf823e168f37fd96da015328c"
        }
    };

    for(size_t i=0; i<sizeof(vectors)/sizeof(vectors[0]); i++)
    {
        std::vector<uint8_t> secret,partyu,partyv,supp_pub,supp_priv,expected,actual;
        bool match=x942_test_from_hex(vectors[i].secret,secret)
                   &&x942_test_from_hex(vectors[i].partyu,partyu)
                   &&x942_test_from_hex(vectors[i].partyv,partyv)
                   &&x942_test_from_hex(vectors[i].supp_pub,supp_pub)
                   &&x942_test_from_hex(vectors[i].supp_priv,supp_priv)
                   &&x942_test_from_hex(vectors[i].output,expected);
        actual.resize(expected.size());
        match=match
              &&(hx942kdf(vectors[i].hash,vectors[i].algorithm,secret.data(),secret.size(),partyu.data(),partyu.size(),partyv.data(),partyv.size(),supp_pub.data(),supp_pub.size(),supp_priv.data(),supp_priv.size(),false,actual.data(),actual.size())==0)
              &&x942_test_equal(expected,actual.data(),actual.size());
        printf("x942kdf party info vector %zu: %s\r\n",i,match?"ok":"failed");
        ok=ok&&match;
    }

    {
        static const char acvp_info[]="a020299D468D60BC6A257E0B6523D691A3FC1602453B35F308C762FBBAC6069A88BCa12080D49BFE5BE01C7D56489AB017663C22B8CBB34C3174D1D71F00CB7505AC759Aa2203C21A5EA5988562C007986E0503D039E7231D9F152FE72A231A1FD98C59BCA6Aa320FD47477542989B51E4A0845DFABD6EEAA465F69B3D75349B2520051782C7F3FC";
        std::vector<uint8_t> secret,other_info,expected,actual;
        bool match=x942_test_from_hex("6b",secret)
                   &&x942_test_from_hex(acvp_info,other_info)
                   &&x942_test_from_hex("c2e6a0978c24af3932f478583adbfb5f57d491822592ead3c538875f46eb057a",expected);
        actual.resize(expected.size());
        match=match
              &&(hx942kdf_otherinfo(HHKDF_HASH_SHA256,HX942KDF_KEY_ALGORITHM_AES128_WRAP,secret.data(),secret.size(),other_info.data(),other_info.size(),actual.data(),actual.size())==0)
              &&x942_test_equal(expected,actual.data(),actual.size());
        printf("x942kdf otherinfo vector: %s\r\n",match?"ok":"failed");
        ok=ok&&match;
    }

    {
        uint8_t secret[20]= {0};
        uint8_t partyu[16]= {0};
        uint8_t output[32];
        bool match=true;
        match=match&&(hx942kdf((hhkdf_hash_t)0,HX942KDF_KEY_ALGORITHM_AES128_WRAP,secret,sizeof(secret),NULL,0,NULL,0,NULL,0,NULL,0,true,output,sizeof(output))!=0);
        match=match&&(hx942kdf(HHKDF_HASH_SHA256,(hx942kdf_key_algorithm_t)0,secret,sizeof(secret),NULL,0,NULL,0,NULL,0,NULL,0,true,output,sizeof(output))!=0);
        match=match&&(hx942kdf(HHKDF_HASH_SHA256,HX942KDF_KEY_ALGORITHM_AES128_WRAP,NULL,0,NULL,0,NULL,0,NULL,0,NULL,0,true,output,sizeof(output))!=0);
        match=match&&(hx942kdf(HHKDF_HASH_SHA256,HX942KDF_KEY_ALGORITHM_AES128_WRAP,secret,sizeof(secret),NULL,1,NULL,0,NULL,0,NULL,0,true,output,sizeof(output))!=0);
        match=match&&(hx942kdf(HHKDF_HASH_SHA256,HX942KDF_KEY_ALGORITHM_AES128_WRAP,secret,sizeof(secret),NULL,0,NULL,0,NULL,0,NULL,0,true,output,0)!=0);
        match=match&&(hx942kdf(HHKDF_HASH_SHA256,HX942KDF_KEY_ALGORITHM_AES128_WRAP,secret,sizeof(secret),NULL,0,NULL,0,NULL,0,NULL,0,true,NULL,sizeof(output))!=0);
        match=match&&(hx942kdf(HHKDF_HASH_SHA256,HX942KDF_KEY_ALGORITHM_AES128_WRAP,secret,sizeof(secret),partyu,sizeof(partyu),NULL,0,partyu,sizeof(partyu),NULL,0,true,output,sizeof(output))!=0);
        std::vector<uint8_t> too_large(1024*1024+1);
        match=match&&(hx942kdf(HHKDF_HASH_SHA256,HX942KDF_KEY_ALGORITHM_AES128_WRAP,secret,sizeof(secret),NULL,0,NULL,0,NULL,0,NULL,0,true,too_large.data(),too_large.size())!=0);
        match=match&&(hx942kdf_otherinfo(HHKDF_HASH_SHA256,HX942KDF_KEY_ALGORITHM_AES128_WRAP,secret,sizeof(secret),NULL,1,output,sizeof(output))!=0);
        printf("x942kdf error parameters: %s\r\n",match?"ok":"failed");
        ok=ok&&match;
    }

    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hx942kdf_test(argc,argv);
}
