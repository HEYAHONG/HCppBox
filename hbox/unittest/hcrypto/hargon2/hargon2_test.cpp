/*
 * hbox 单元测试
 * Argon2(RFC 9106)测试，向量来自OpenSSL evpkdf_argon2.txt与RFC 9106，
 * 长输出向量由openssl kdf(OpenSSL)生成。
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>
#include "hbox.h"

static bool argon2_test_from_hex(const char *hex,std::vector<uint8_t> &output)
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

static bool argon2_test_equal(const std::vector<uint8_t> &expected,const uint8_t *actual,size_t actual_length)
{
    return (expected.size()==actual_length)&&((actual_length==0)||(memcmp(expected.data(),actual,actual_length)==0));
}

int hargon2_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;

    struct vector_t
    {
        hargon2_type_t type;
        const char *password;
        const char *salt;
        const char *secret;
        const char *ad;
        uint32_t memory;
        uint32_t iterations;
        uint32_t parallelism;
        const char *output;
    };
    static const vector_t vectors[]=
    {
        {
            HARGON2_TYPE_D,
            "0101010101010101010101010101010101010101010101010101010101010101",
            "02020202020202020202020202020202",
            "0303030303030303",
            "040404040404040404040404",
            32,3,4,
            "512B391B6F1162975371D30919734294F868E3BE3984F3C1A13A4DB9FABE4ACB"
        },
        {
            HARGON2_TYPE_I,
            "0101010101010101010101010101010101010101010101010101010101010101",
            "02020202020202020202020202020202",
            "0303030303030303",
            "040404040404040404040404",
            32,3,4,
            "C814D9D1DC7F37AA13F0D77F2494BDA1C8DE6B016DD388D29952A4C4672B6CE8"
        },
        {
            HARGON2_TYPE_ID,
            "0101010101010101010101010101010101010101010101010101010101010101",
            "02020202020202020202020202020202",
            "0303030303030303",
            "040404040404040404040404",
            32,3,4,
            "0D640DF58D78766C08C037A34A8B53C9D01EF0452D75B65EB52520E96B01E659"
        },
        {
            HARGON2_TYPE_ID,
            "0101010101010101010101010101010101010101010101010101010101010101",
            "02020202020202020202020202020202",
            "0303030303030303",
            "040404040404040404040404",
            32,3,4,
            "1C4E3C0DF09053DF27981E91E8F2AB6741F5125AC74265A708121F4FD90783B76078E6E40E7807F92CD32BF3E88A3CC70517D0177AD594978AA9A4F6BE1685A96549A85DA104F641C256F235777E31C71882024E9D829C9A0EDBC62DC81341E4E84AB6B0B20433D92DA90EB0FF1A19EDE99C1F9EC8F32719F5A857749DDE465A"
        },
        {
            HARGON2_TYPE_ID,
            "0101010101010101010101010101010101010101010101010101010101010101",
            "02020202020202020202020202020202",
            "",
            "",
            32,3,4,
            "03AAB965C12001C9D7D0D2DE33192C0494B684BB148196D73C1DF1ACAF6D0C2E"
        },
        {
            HARGON2_TYPE_I,
            "0101010101010101010101010101010101010101010101010101010101010101",
            "02020202020202020202020202020202",
            "",
            "",
            32,3,4,
            "A9A7510E6DB4D588BA3414CD0E094D480D683F97B9CCB612A544FE8EF65BA8E0"
        },
        {
            HARGON2_TYPE_D,
            "31323334353637383930",
            "73616C7473616C74",
            "",
            "",
            8,3,1,
            "D16AD773B1C6400D3193BC3E66271603E9DE72BACE20AF3F89C236F5434CDEC99072DDFC6B9C77EA9F386C0E8D7CB0C37CEC6EC3277A22C92D5BE58EF67C7EAA"
        }
    };

    for(size_t i=0; i<sizeof(vectors)/sizeof(vectors[0]); i++)
    {
        std::vector<uint8_t> password,salt,secret,ad,expected,actual;
        bool match=argon2_test_from_hex(vectors[i].password,password)
                   &&argon2_test_from_hex(vectors[i].salt,salt)
                   &&argon2_test_from_hex(vectors[i].secret,secret)
                   &&argon2_test_from_hex(vectors[i].ad,ad)
                   &&argon2_test_from_hex(vectors[i].output,expected);
        actual.resize(expected.size());
        match=match
              &&(hargon2(vectors[i].type,password.data(),password.size(),salt.data(),salt.size(),secret.data(),secret.size(),ad.data(),ad.size(),vectors[i].memory,vectors[i].iterations,vectors[i].parallelism,actual.data(),actual.size())==0)
              &&argon2_test_equal(expected,actual.data(),actual.size());
        printf("argon2 vector %zu: %s\r\n",i,match?"ok":"failed");
        ok=ok&&match;
    }

    {
        std::vector<uint8_t> password(32,0x01);
        std::vector<uint8_t> salt(16,0x02);
        uint8_t output[32];
        bool match=true;
        match=match&&(hargon2((hargon2_type_t)3,password.data(),password.size(),salt.data(),salt.size(),NULL,0,NULL,0,32,3,4,output,sizeof(output))!=0);
        match=match&&(hargon2(HARGON2_TYPE_ID,NULL,1,salt.data(),salt.size(),NULL,0,NULL,0,32,3,4,output,sizeof(output))!=0);
        match=match&&(hargon2(HARGON2_TYPE_ID,password.data(),password.size(),NULL,0,NULL,0,NULL,0,32,3,4,output,sizeof(output))!=0);
        match=match&&(hargon2(HARGON2_TYPE_ID,password.data(),password.size(),salt.data(),2,NULL,0,NULL,0,32,3,4,output,sizeof(output))!=0);
        match=match&&(hargon2(HARGON2_TYPE_ID,password.data(),password.size(),salt.data(),salt.size(),NULL,1,NULL,0,32,3,4,output,sizeof(output))!=0);
        match=match&&(hargon2(HARGON2_TYPE_ID,password.data(),password.size(),salt.data(),salt.size(),NULL,0,NULL,1,32,3,4,output,sizeof(output))!=0);
        match=match&&(hargon2(HARGON2_TYPE_ID,password.data(),password.size(),salt.data(),salt.size(),NULL,0,NULL,0,7,3,1,output,sizeof(output))!=0);
        match=match&&(hargon2(HARGON2_TYPE_ID,password.data(),password.size(),salt.data(),salt.size(),NULL,0,NULL,0,31,3,4,output,sizeof(output))!=0);
        match=match&&(hargon2(HARGON2_TYPE_ID,password.data(),password.size(),salt.data(),salt.size(),NULL,0,NULL,0,HARGON2_MAX_MEMORY+1,3,1,output,sizeof(output))!=0);
        match=match&&(hargon2(HARGON2_TYPE_ID,password.data(),password.size(),salt.data(),salt.size(),NULL,0,NULL,0,32,0,4,output,sizeof(output))!=0);
        match=match&&(hargon2(HARGON2_TYPE_ID,password.data(),password.size(),salt.data(),salt.size(),NULL,0,NULL,0,32,HARGON2_MAX_ITERATIONS+1,4,output,sizeof(output))!=0);
        match=match&&(hargon2(HARGON2_TYPE_ID,password.data(),password.size(),salt.data(),salt.size(),NULL,0,NULL,0,32,3,0,output,sizeof(output))!=0);
        match=match&&(hargon2(HARGON2_TYPE_ID,password.data(),password.size(),salt.data(),salt.size(),NULL,0,NULL,0,32,3,HARGON2_MAX_PARALLELISM+1,output,sizeof(output))!=0);
        match=match&&(hargon2(HARGON2_TYPE_ID,password.data(),password.size(),salt.data(),salt.size(),NULL,0,NULL,0,32,3,4,NULL,sizeof(output))!=0);
        match=match&&(hargon2(HARGON2_TYPE_ID,password.data(),password.size(),salt.data(),salt.size(),NULL,0,NULL,0,32,3,4,output,3)!=0);
        match=match&&(hargon2(HARGON2_TYPE_ID,password.data(),password.size(),salt.data(),salt.size(),NULL,0,NULL,0,32,3,4,output,HARGON2_MAX_OUTPUT_LENGTH+1)!=0);
        printf("argon2 error parameters: %s\r\n",match?"ok":"failed");
        ok=ok&&match;
    }

    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hargon2_test(argc,argv);
}
