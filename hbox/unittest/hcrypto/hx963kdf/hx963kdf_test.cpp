/*
 * hbox 单元测试
 * X963KDF(ANSI X9.63)测试，向量来自OpenSSL evpkdf_x963.txt。
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>
#include "hbox.h"

static bool x963_test_from_hex(const char *hex,std::vector<uint8_t> &output)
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

static bool x963_test_equal(const std::vector<uint8_t> &expected,const uint8_t *actual,size_t actual_length)
{
    return (expected.size()==actual_length)&&((actual_length==0)||(memcmp(expected.data(),actual,actual_length)==0));
}

int hx963kdf_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;

    struct vector_t
    {
        hhkdf_hash_t hash;
        const char *secret;
        const char *info;
        const char *output;
    };
    static const vector_t vectors[]=
    {
        {
            HHKDF_HASH_SHA256,
            "22518b10e70f2a3f243810ae3254139efbee04aa57c7af7d",
            "75eef81aa3041e33b80971203d2c0c52",
            "c498af77161cc59f2962b9a713e2b215152d139766ce34a776df11866a69bf2e52a13d9c7c6fc878c50c5ea0bc7b00e0da2447cfd874f6cf92f30d0097111485500c90c3af8b487872d04685d14c8d1dc8d7fa08beb0ce0ababc11f0bd496269142d43525a78e5bc79a17f59676a5706dc54d54d4d1f0bd7e386128ec26afc21"
        },
        {
            HHKDF_HASH_SHA384,
            "d8554db1b392cd55c3fe957bed76af09c13ac2a9392f88f6",
            "",
            "671a46aada145162f8ddf1ca586a1cda"
        },
        {
            HHKDF_HASH_SHA384,
            "c051fd22539c9de791d6c43a854b8f80a6bf70190050854a",
            "1317504aa34759bb4c931e3b78201945",
            "cf6a84434734ac6949e1d7976743277be789906908ad3ca3a8923da7f476abbeb574306d7243031a85566914bfd247d2519c479953d9d55b6b831e56260806c39af21b74e3ecf470e3bd8332791c8a23c13352514fdef00c2d1a408ba31b2d3f9fdcb373895484649a645d1845eec91b5bfdc5ad28c7824984482002dd4a8677"
        },
        {
            HHKDF_HASH_SHA512,
            "87fc0d8c4477485bb574f5fcea264b30885dc8d90ad82782",
            "",
            "947665fbb9152153ef460238506a0245"
        },
        {
            HHKDF_HASH_SHA512,
            "00aa5bb79b33e389fa58ceadc047197f14e73712f452caa9fc4c9adb369348b81507392f1a86ddfdb7c4ff8231c4bd0f44e44a1b55b1404747a9e2e753f55ef05a2d",
            "e3b5b4c1b0d5cf1d2b3a2f9937895d31",
            "4463f869f3cc18769b52264b0112b5858f7ad32a5a2d96d8cffabf7fa733633d6e4dd2a599acceb3ea54a6217ce0b50eef4f6b40a5c30250a5a8eeee208002267089dbf351f3f5022aa9638bf1ee419dea9c4ff745a25ac27bda33ca08bd56dd1a59b4106cf2dbbc0ab2aa8e2efa7b17902d34276951ceccab87f9661c3e8816"
        }
    };

    for(size_t i=0; i<sizeof(vectors)/sizeof(vectors[0]); i++)
    {
        std::vector<uint8_t> secret,info,expected,actual;
        bool match=x963_test_from_hex(vectors[i].secret,secret)
                   &&x963_test_from_hex(vectors[i].info,info)
                   &&x963_test_from_hex(vectors[i].output,expected);
        actual.resize(expected.size());
        match=match
              &&(hx963kdf(vectors[i].hash,secret.data(),secret.size(),(info.empty()?NULL:info.data()),info.size(),actual.data(),actual.size())==0)
              &&x963_test_equal(expected,actual.data(),actual.size());
        printf("x963kdf vector %zu: %s\r\n",i,match?"ok":"failed");
        ok=ok&&match;
    }

    {
        std::vector<uint8_t> secret,info,output;
        bool match=x963_test_from_hex("22518b10e70f2a3f243810ae3254139efbee04aa57c7af7d",secret)
                   &&x963_test_from_hex("75eef81aa3041e33b80971203d2c0c52",info);
        output.resize(32);
        match=match&&(hx963kdf(HHKDF_HASH_SHA256,NULL,0,info.data(),info.size(),output.data(),output.size())!=0);
        match=match&&(hx963kdf(HHKDF_HASH_SHA256,secret.data(),0,info.data(),info.size(),output.data(),output.size())!=0);
        match=match&&(hx963kdf((hhkdf_hash_t)0,secret.data(),secret.size(),info.data(),info.size(),output.data(),output.size())!=0);
        match=match&&(hx963kdf(HHKDF_HASH_SHA256,secret.data(),secret.size(),NULL,1,output.data(),output.size())!=0);
        match=match&&(hx963kdf(HHKDF_HASH_SHA256,secret.data(),secret.size(),info.data(),info.size(),output.data(),0)!=0);
        match=match&&(hx963kdf(HHKDF_HASH_SHA256,secret.data(),secret.size(),info.data(),info.size(),NULL,output.size())!=0);
        std::vector<uint8_t> too_large(1024*1024+1);
        match=match&&(hx963kdf(HHKDF_HASH_SHA256,secret.data(),secret.size(),info.data(),info.size(),too_large.data(),too_large.size())!=0);
        printf("x963kdf error parameters: %s\r\n",match?"ok":"failed");
        ok=ok&&match;
    }

    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hx963kdf_test(argc,argv);
}
