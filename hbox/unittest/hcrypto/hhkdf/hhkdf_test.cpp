/*
 * hbox 单元测试
 * HKDF(RFC 5869)测试，向量来自OpenSSL evpkdf_hkdf.txt。
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>
#include "hbox.h"

static bool hkdf_test_from_hex(const char *hex,std::vector<uint8_t> &output)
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

static bool hkdf_test_equal(const std::vector<uint8_t> &expected,const uint8_t *actual,size_t actual_length)
{
    return (expected.size()==actual_length)&&((actual_length==0)||(memcmp(expected.data(),actual,actual_length)==0));
}

int hhkdf_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;

    struct vector_t
    {
        hhkdf_hash_t hash;
        const char *salt;
        const char *ikm;
        const char *info;
        const char *output;
    };
    static const vector_t vectors[]=
    {
        {
            HHKDF_HASH_SHA256,
            "000102030405060708090a0b0c",
            "0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b",
            "f0f1f2f3f4f5f6f7f8f9",
            "3cb25f25faacd57a90434f64d0362f2a2d2d0a90cf1a5a4c5db02d56ecc4c5bf34007208d5b887185865"
        },
        {
            HHKDF_HASH_SHA256,
            "606162636465666768696a6b6c6d6e6f707172737475767778797a7b7c7d7e7f808182838485868788898a8b8c8d8e8f909192939495969798999a9b9c9d9e9fa0a1a2a3a4a5a6a7a8a9aaabacadaeaf",
            "000102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f202122232425262728292a2b2c2d2e2f303132333435363738393a3b3c3d3e3f404142434445464748494a4b4c4d4e4f",
            "b0b1b2b3b4b5b6b7b8b9babbbcbdbebfc0c1c2c3c4c5c6c7c8c9cacbcccdcecfd0d1d2d3d4d5d6d7d8d9dadbdcdddedfe0e1e2e3e4e5e6e7e8e9eaebecedeeeff0f1f2f3f4f5f6f7f8f9fafbfcfdfeff",
            "b11e398dc80327a1c8e7f78c596a49344f012eda2d4efad8a050cc4c19afa97c59045a99cac7827271cb41c65e590e09da3275600c2f09b8367793a9aca3db71cc30c58179ec3e87c14c01d5c1f3434f1d87"
        },
        {
            HHKDF_HASH_SHA256,
            "",
            "0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b",
            "",
            "8da4e775a563c18f715f802a063c5a31b8a11f5c5ee1879ec3454e5f3c738d2d9d201395faa4b61a96c8"
        },
        {
            HHKDF_HASH_SHA384,
            "000102030405060708090a0b0c",
            "0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b",
            "f0f1f2f3f4f5f6f7f8f9",
            "9b5097a86038b805309076a44b3a9f38063e25b516dcbf369f394cfab43685f748b6457763e4f0204fc5"
        },
        {
            HHKDF_HASH_SHA512,
            "000102030405060708090a0b0c",
            "0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b",
            "f0f1f2f3f4f5f6f7f8f9",
            "832390086cda71fb47625bb5ceb168e4c8e26a1a16ed34d9fc7fe92c1481579338da362cb8d9f925d7cb"
        }
    };

    for(size_t i=0; i<sizeof(vectors)/sizeof(vectors[0]); i++)
    {
        std::vector<uint8_t> salt,ikm,info,expected,actual;
        bool match=hkdf_test_from_hex(vectors[i].salt,salt)
                   &&hkdf_test_from_hex(vectors[i].ikm,ikm)
                   &&hkdf_test_from_hex(vectors[i].info,info)
                   &&hkdf_test_from_hex(vectors[i].output,expected);
        actual.resize(expected.size());
        match=match
              &&(hhkdf(vectors[i].hash,
                       (salt.empty()?NULL:salt.data()),salt.size(),
                       (ikm.empty()?NULL:ikm.data()),ikm.size(),
                       (info.empty()?NULL:info.data()),info.size(),
                       actual.data(),actual.size())==0)
              &&hkdf_test_equal(expected,actual.data(),actual.size());
        printf("hkdf full vector %zu: %s\r\n",i,match?"ok":"failed");
        ok=ok&&match;
    }

    {
        std::vector<uint8_t> salt,ikm,expected,actual;
        bool match=hkdf_test_from_hex("000102030405060708090a0b0c",salt)
                   &&hkdf_test_from_hex("0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b",ikm)
                   &&hkdf_test_from_hex("077709362c2e32df0ddc3f0dc47bba6390b6c73bb50f9c3122ec844ad7c2b3e5",expected);
        actual.resize(expected.size());
        match=match
              &&(hhkdf_extract(HHKDF_HASH_SHA256,salt.data(),salt.size(),ikm.data(),ikm.size(),actual.data(),actual.size())==0)
              &&hkdf_test_equal(expected,actual.data(),actual.size());
        printf("hkdf extract: %s\r\n",match?"ok":"failed");
        ok=ok&&match;
    }

    {
        std::vector<uint8_t> ikm,expected,actual;
        bool match=hkdf_test_from_hex("0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b",ikm)
                   &&hkdf_test_from_hex("19ef24a32c717b167f33a91d6f648bdf96596776afdb6377ac434c1c293ccb04",expected);
        actual.resize(expected.size());
        match=match
              &&(hhkdf_extract(HHKDF_HASH_SHA256,NULL,0,ikm.data(),ikm.size(),actual.data(),actual.size())==0)
              &&hkdf_test_equal(expected,actual.data(),actual.size());
        printf("hkdf extract empty salt: %s\r\n",match?"ok":"failed");
        ok=ok&&match;
    }

    {
        std::vector<uint8_t> prk,info,expected,actual;
        bool match=hkdf_test_from_hex("077709362c2e32df0ddc3f0dc47bba6390b6c73bb50f9c3122ec844ad7c2b3e5",prk)
                   &&hkdf_test_from_hex("f0f1f2f3f4f5f6f7f8f9",info)
                   &&hkdf_test_from_hex("3cb25f25faacd57a90434f64d0362f2a2d2d0a90cf1a5a4c5db02d56ecc4c5bf34007208d5b887185865",expected);
        actual.resize(expected.size());
        match=match
              &&(hhkdf_expand(HHKDF_HASH_SHA256,prk.data(),prk.size(),info.data(),info.size(),actual.data(),actual.size())==0)
              &&hkdf_test_equal(expected,actual.data(),actual.size());
        printf("hkdf expand: %s\r\n",match?"ok":"failed");
        ok=ok&&match;
    }

    {
        std::vector<uint8_t> salt,ikm,info,expected,actual;
        bool match=hkdf_test_from_hex("000102030405060708090a0b0c",salt)
                   &&hkdf_test_from_hex("0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b",ikm)
                   &&hkdf_test_from_hex("f0f1f2f3f4f5f6f7f8f9",info)
                   &&hkdf_test_from_hex("3cb25f25faacd57a90434f64d0362f2a2d2d0a90cf1a5a4c5db02d56ecc4c5bf34007208d5b887185865",expected);
        actual.resize(255*32);
        match=match
              &&(hhkdf(HHKDF_HASH_SHA256,salt.data(),salt.size(),ikm.data(),ikm.size(),info.data(),info.size(),actual.data(),actual.size())==0)
              &&hkdf_test_equal(expected,actual.data(),expected.size());
        std::vector<uint8_t> too_long(255*32+1);
        match=match
              &&(hhkdf(HHKDF_HASH_SHA256,salt.data(),salt.size(),ikm.data(),ikm.size(),info.data(),info.size(),too_long.data(),too_long.size())!=0);
        printf("hkdf boundary: %s\r\n",match?"ok":"failed");
        ok=ok&&match;
    }

    {
        std::vector<uint8_t> prk,info,buffer;
        bool match=hkdf_test_from_hex("077709362c2e32df0ddc3f0dc47bba6390b6c73bb50f9c3122ec844ad7c2b3e5",prk)
                   &&hkdf_test_from_hex("f0f1f2f3f4f5f6f7f8f9",info);
        buffer.resize(32);
        match=match&&(hhkdf_extract((hhkdf_hash_t)0,NULL,0,prk.data(),prk.size(),buffer.data(),buffer.size())!=0);
        match=match&&(hhkdf_extract(HHKDF_HASH_SHA256,NULL,1,prk.data(),prk.size(),buffer.data(),buffer.size())!=0);
        match=match&&(hhkdf_extract(HHKDF_HASH_SHA256,NULL,0,prk.data(),prk.size(),buffer.data(),buffer.size()-1)!=0);
        match=match&&(hhkdf_extract(HHKDF_HASH_SHA256,NULL,0,NULL,1,buffer.data(),buffer.size())!=0);
        match=match&&(hhkdf_expand(HHKDF_HASH_SHA256,prk.data(),prk.size()-1,info.data(),info.size(),buffer.data(),buffer.size())!=0);
        match=match&&(hhkdf_expand(HHKDF_HASH_SHA256,prk.data(),prk.size(),NULL,1,buffer.data(),buffer.size())!=0);
        match=match&&(hhkdf_expand(HHKDF_HASH_SHA256,prk.data(),prk.size(),info.data(),info.size(),NULL,buffer.size())!=0);
        printf("hkdf error parameters: %s\r\n",match?"ok":"failed");
        ok=ok&&match;
    }

    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hhkdf_test(argc,argv);
}
