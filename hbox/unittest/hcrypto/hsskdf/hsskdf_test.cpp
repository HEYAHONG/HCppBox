/*
 * hbox 单元测试
 * SSKDF(SP 800-56C)测试，向量来自OpenSSL evpkdf_ss.txt。
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>
#include "hbox.h"

static bool sskdf_test_from_hex(const char *hex,std::vector<uint8_t> &output)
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

static bool sskdf_test_equal(const std::vector<uint8_t> &expected,const uint8_t *actual,size_t actual_length)
{
    return (expected.size()==actual_length)&&((actual_length==0)||(memcmp(expected.data(),actual,actual_length)==0));
}

int hsskdf_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;

    struct vector_t
    {
        hhkdf_hash_t hash;
        hsskdf_mode_t mode;
        const char *salt;
        const char *secret;
        const char *info;
        const char *output;
    };
    static const vector_t vectors[]=
    {
        {HHKDF_HASH_SHA256,HSSKDF_MODE_HASH,"","afc4e154498d4770aa8365f6903dc83b","662af20379b29d5ef813e655","f0b80d6ae4c1e19e2105a37024e35dc6"},
        {HHKDF_HASH_SHA256,HSSKDF_MODE_HASH,"","00000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000","307e300a06082b06010502030602a01f041d301ba0071b0553552e5345a110300ea003020101a10730051b036c6861a12904273025a0071b0553552e5345a11a3018a003020101a111300f1b066b72627467741b0553552e5345a22404223020a003020112a10c040aaaaaaaaaaaaaaaaaaaaaa20b0409bbbbbbbbbbbbbbbbbb","77ef4e48c420ae3fec75109d7981697eed5d295c90c62564f7bfd101fa9bc1d5"},
        {HHKDF_HASH_SHA384,HSSKDF_MODE_HASH,"","afc4e154498d4770aa8365f6903dc83b","662af20379b29d5ef813e655","482760a4aa5e8144ad481b438145f78bf9f9150d6dc651982724b461c9c69aad4d315ad06e357a54a88beb93a69898d0"},
        {HHKDF_HASH_SHA512,HSSKDF_MODE_HASH,"","108cf63318555c787fa578731dd4f037","53191b1dd3f94d83084d61d6","0ad475c1826da3007637970c8b92b993"},
        {HHKDF_HASH_SHA512,HSSKDF_MODE_HASH,"","108cf63318555c787fa578731dd4f037","53191b1dd3f94d83084d61d6","0ad475c1826da3007637970c8b92b9930f17ffcb3a5052765c37918a62678393b0d2aacd96b3faa466ee285577f21bca27089752374813cae383bd4fc3e86973"},
        {HHKDF_HASH_SHA256,HSSKDF_MODE_HMAC,"0ad52c9357c85e4781296a36ca72039c","02b40d33e3f685aeae677ac344eeaf77","c67c389580128f18f6cf8592","be32e7d306d891028be088f213f9f947c50420d9b5a12ca69818dd9995dedd8e"},
        {HHKDF_HASH_SHA256,HSSKDF_MODE_HMAC,"0ad52c9357c85e4781296a36ca72039c","02b40d33e3f685aeae677ac344eeaf77","c67c389580128f18f6cf8592","be32e7d306d891028be088f213f9f947c50420d9b5a12ca69818dd9995dedd8e6137c7104d67f2ca90915dda0ab68af2f355b904f9eb0388b5b7fe193c9546d4"},
        {HHKDF_HASH_SHA256,HSSKDF_MODE_HMAC,"","e60d902e63b1a2bf5dab733cadb47b10","03697296e42a6fdbdb24b3ec","3fde6c078dd6dc65aacf62beafa39398d2b3d7cfb4b0ee4807bfc98a15330eef"},
        {HHKDF_HASH_SHA384,HSSKDF_MODE_HMAC,"0ad52c9357c85e4781296a36ca72039c","02b40d33e3f685aeae677ac344eeaf77","c67c389580128f18f6cf8592","a6fd77488e8997728da2c574034adf33a2628a0ce2b8bd5cf0b6d427c2af5f9dc808ffbc32ea6b9a4d0f41adf08b78d03dbcef1b73f1ba1c74ae486cf2f66c5a"},
        {HHKDF_HASH_SHA512,HSSKDF_MODE_HMAC,"28df8439747d5a9b502e0838ca6999b2","73b6e2ede34aae5680e2289e611ffc3a","232941631fc04dd82f727a51","b0d36cd7d6b23b48ca6f89901bb784ec"},
        {HHKDF_HASH_SHA512,HSSKDF_MODE_HMAC,"","abb7d7554c0de41cada5826a1f79d76f","a80b9061879365b1669c87a8","71e29fff69198eca92f5180bcb281fbdaf409ec7c99ca704b1f56e782d3c4db10cb4158e6634d793a46c13bffb6bdb71a01101936ea9b20f7dbe302558b1356c"}
    };

    for(size_t i=0; i<sizeof(vectors)/sizeof(vectors[0]); i++)
    {
        std::vector<uint8_t> salt,secret,info,expected,actual;
        bool match=sskdf_test_from_hex(vectors[i].salt,salt)
                   &&sskdf_test_from_hex(vectors[i].secret,secret)
                   &&sskdf_test_from_hex(vectors[i].info,info)
                   &&sskdf_test_from_hex(vectors[i].output,expected);
        actual.resize(expected.size());
        match=match
              &&(hsskdf(vectors[i].hash,vectors[i].mode,
                        (salt.empty()?NULL:salt.data()),salt.size(),
                        secret.data(),secret.size(),
                        (info.empty()?NULL:info.data()),info.size(),
                        actual.data(),actual.size())==0)
              &&sskdf_test_equal(expected,actual.data(),actual.size());
        printf("sskdf vector %zu: %s\r\n",i,match?"ok":"failed");
        ok=ok&&match;
    }

    {
        std::vector<uint8_t> secret,info,output;
        bool match=sskdf_test_from_hex("e60d902e63b1a2bf5dab733cadb47b10",secret)
                   &&sskdf_test_from_hex("03697296e42a6fdbdb24b3ec",info);
        output.resize(32);
        match=match&&(hsskdf(HHKDF_HASH_SHA256,HSSKDF_MODE_HASH,secret.data(),secret.size(),secret.data(),secret.size(),info.data(),info.size(),output.data(),output.size())!=0);
        match=match&&(hsskdf(HHKDF_HASH_SHA256,HSSKDF_MODE_HASH,NULL,0,NULL,0,info.data(),info.size(),output.data(),output.size())!=0);
        match=match&&(hsskdf(HHKDF_HASH_SHA256,(hsskdf_mode_t)0,NULL,0,secret.data(),secret.size(),info.data(),info.size(),output.data(),output.size())!=0);
        match=match&&(hsskdf((hhkdf_hash_t)0,HSSKDF_MODE_HASH,NULL,0,secret.data(),secret.size(),info.data(),info.size(),output.data(),output.size())!=0);
        match=match&&(hsskdf(HHKDF_HASH_SHA256,HSSKDF_MODE_HASH,NULL,0,secret.data(),secret.size(),NULL,1,output.data(),output.size())!=0);
        match=match&&(hsskdf(HHKDF_HASH_SHA256,HSSKDF_MODE_HASH,NULL,0,secret.data(),secret.size(),info.data(),info.size(),output.data(),0)!=0);
        match=match&&(hsskdf(HHKDF_HASH_SHA256,HSSKDF_MODE_HASH,NULL,0,secret.data(),secret.size(),info.data(),info.size(),NULL,output.size())!=0);
        std::vector<uint8_t> too_large(1024*1024+1);
        match=match&&(hsskdf(HHKDF_HASH_SHA256,HSSKDF_MODE_HASH,NULL,0,secret.data(),secret.size(),info.data(),info.size(),too_large.data(),too_large.size())!=0);
        match=match&&(hsskdf(HHKDF_HASH_SHA256,HSSKDF_MODE_HMAC,NULL,1,secret.data(),secret.size(),info.data(),info.size(),output.data(),output.size())!=0);
        printf("sskdf error parameters: %s\r\n",match?"ok":"failed");
        ok=ok&&match;
    }

    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hsskdf_test(argc,argv);
}
