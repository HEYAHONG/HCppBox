/*
 * hbox 单元测试
 * PBKDF2(RFC 8018)测试，SHA1/SHA256/SHA512向量来自OpenSSL evpkdf_pbkdf2.txt，
 * SHA224/SHA384向量由OpenSSL hashlib.pbkdf2_hmac生成。
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>
#include "hbox.h"

static bool pbkdf2_test_from_hex(const char *hex,std::vector<uint8_t> &output)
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

static bool pbkdf2_test_equal(const std::vector<uint8_t> &expected,const uint8_t *actual,size_t actual_length)
{
    return (expected.size()==actual_length)&&((actual_length==0)||(memcmp(expected.data(),actual,actual_length)==0));
}

int hpbkdf2_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;

    struct vector_t
    {
        hpbkdf2_hash_t hash;
        const char *password;
        const char *salt;
        uint32_t iterations;
        const char *output;
    };
    static const vector_t vectors[]=
    {
        {HPBKDF2_HASH_SHA1,"password","salt",1,"0c60c80f961f0e71f3a9b524af6012062fe037a6"},
        {HPBKDF2_HASH_SHA256,"password","salt",1,"120fb6cffcf8b32c43e7225256c4f837a86548c92ccc35480805987cb70be17b"},
        {HPBKDF2_HASH_SHA512,"password","salt",1,"867f70cf1ade02cff3752599a3a53dc4af34c7a669815ae5d513554e1c8cf252c02d470a285a0501bad999bfe943c08f050235d7d68b1da55e63f73b60a57fce"},
        {HPBKDF2_HASH_SHA1,"password","salt",2,"ea6c014dc72d6f8ccd1ed92ace1d41f0d8de8957"},
        {HPBKDF2_HASH_SHA256,"password","salt",4096,"c5e478d59288c841aa530db6845c4c8d962893a001ce4e11a4963873aa98134a"},
        {HPBKDF2_HASH_SHA512,"password","salt",4096,"d197b1b33db0143e018b12f3d1d1479e6cdebdcc97c5c0f87f6902e072f457b5143f30602641b3d55cd335988cb36b84376060ecd532e039b742a239434af2d5"},
        {HPBKDF2_HASH_SHA224,"password","salt",1,"3c198cbdb9464b7857966bd05b7bc92bc1cc4e6e63155d4e490557fd"},
        {HPBKDF2_HASH_SHA384,"password","salt",1,"c0e14f06e49e32d73f9f52ddf1d0c5c7191609233631dadd76a567db42b78676b38fc800cc53ddb642f5c74442e62be4"},
        {HPBKDF2_HASH_SHA384,"password","salt",4096,"559726be38db125bc85ed7895f6e3cf574c7a01c080c3447db1e8a76764deb3c307b94853fbe424f6488c5f4f1289626"},
        {HPBKDF2_HASH_SHA1,"passwordPASSWORDpassword","saltSALTsaltSALTsaltSALTsaltSALTsalt",4096,"3d2eec4fe41c849b80c8d83662c0e44a8b291a964cf2f07038b6b89a48612c5a25284e6605e12329"},
        {HPBKDF2_HASH_SHA256,"passwordPASSWORDpassword","saltSALTsaltSALTsaltSALTsaltSALTsalt",4096,"348c89dbcbd32b2f32d814b8116e84cf2b17347ebc1800181c4e2a1fb8dd53e1c635518c7dac47e9"},
        {HPBKDF2_HASH_SHA512,"passwordPASSWORDpassword","saltSALTsaltSALTsaltSALTsaltSALTsalt",4096,"8c0511f4c6e597c6ac6315d8f0362e225f3c501495ba23b868c005174dc4ee71115b59f9e60cd9532fa33e0f75aefe30225c583a186cd82bd4daea9724a3d3b8"},
        {HPBKDF2_HASH_SHA3_224,"password","salt",2,"7979d7e05025f5b056e995939694ad55c644f43f1f748895c4ca8811"},
        {HPBKDF2_HASH_SHA3_256,"password","salt",1,"94613f3ee2ea730e0b06754f3fc816d4f87c9be9cbd8556b5d59b52330e333a8"},
        {HPBKDF2_HASH_SHA3_384,"password","salt",2,"0a163df94a9e97f05fb5bf609c4b02854299dc46099e115fad31c00656b317b88e1029d68aef38d974c521f933553781"},
        {HPBKDF2_HASH_SHA3_512,"passwordPASSWORDpassword","saltSALTsaltSALTsaltSALTsaltSALTsalt",4096,"d60791a4ed27195d813f35510351b9d1ff9ad426215394460950a4fe03dd9f54"}
    };

    for(size_t i=0; i<sizeof(vectors)/sizeof(vectors[0]); i++)
    {
        std::vector<uint8_t> expected,actual;
        bool match=pbkdf2_test_from_hex(vectors[i].output,expected);
        actual.resize(expected.size());
        match=match
              &&(hpbkdf2(vectors[i].hash,(const uint8_t *)vectors[i].password,strlen(vectors[i].password),(const uint8_t *)vectors[i].salt,strlen(vectors[i].salt),vectors[i].iterations,actual.data(),actual.size())==0)
              &&pbkdf2_test_equal(expected,actual.data(),actual.size());
        printf("pbkdf2 vector %zu: %s\r\n",i,match?"ok":"failed");
        ok=ok&&match;
    }

    {
        uint8_t password[8]= {0};
        uint8_t salt[8]= {0};
        uint8_t output[64];
        bool match=true;
        match=match&&(hpbkdf2_hash_length(HPBKDF2_HASH_SHA1)==20);
        match=match&&(hpbkdf2_hash_length(HPBKDF2_HASH_SHA224)==28);
        match=match&&(hpbkdf2_hash_length(HPBKDF2_HASH_SHA256)==32);
        match=match&&(hpbkdf2_hash_length(HPBKDF2_HASH_SHA384)==48);
        match=match&&(hpbkdf2_hash_length(HPBKDF2_HASH_SHA512)==64);
        match=match&&(hpbkdf2_hash_length(HPBKDF2_HASH_SHA3_224)==28);
        match=match&&(hpbkdf2_hash_length(HPBKDF2_HASH_SHA3_256)==32);
        match=match&&(hpbkdf2_hash_length(HPBKDF2_HASH_SHA3_384)==48);
        match=match&&(hpbkdf2_hash_length(HPBKDF2_HASH_SHA3_512)==64);
        match=match&&(hpbkdf2_hash_length((hpbkdf2_hash_t)0)==0);
        match=match&&(hpbkdf2((hpbkdf2_hash_t)0,password,sizeof(password),salt,sizeof(salt),1,output,sizeof(output))!=0);
        match=match&&(hpbkdf2(HPBKDF2_HASH_SHA256,NULL,1,salt,sizeof(salt),1,output,sizeof(output))!=0);
        match=match&&(hpbkdf2(HPBKDF2_HASH_SHA256,password,sizeof(password),NULL,1,1,output,sizeof(output))!=0);
        match=match&&(hpbkdf2(HPBKDF2_HASH_SHA256,password,sizeof(password),salt,sizeof(salt),0,output,sizeof(output))!=0);
        match=match&&(hpbkdf2(HPBKDF2_HASH_SHA256,password,sizeof(password),salt,sizeof(salt),HPBKDF2_MAX_ITERATIONS+1,output,sizeof(output))!=0);
        match=match&&(hpbkdf2(HPBKDF2_HASH_SHA256,password,sizeof(password),salt,sizeof(salt),1,NULL,sizeof(output))!=0);
        match=match&&(hpbkdf2(HPBKDF2_HASH_SHA256,password,sizeof(password),salt,sizeof(salt),1,output,0)!=0);
        match=match&&(hpbkdf2(HPBKDF2_HASH_SHA256,password,sizeof(password),salt,sizeof(salt),1,output,HPBKDF2_MAX_OUTPUT_LENGTH+1)!=0);
        {
            std::vector<uint8_t> long_salt(HPBKDF2_MAX_SALT_LENGTH+1,0);
            match=match&&(hpbkdf2(HPBKDF2_HASH_SHA256,password,sizeof(password),long_salt.data(),long_salt.size(),1,output,sizeof(output))!=0);
        }
        printf("pbkdf2 error parameters: %s\r\n",match?"ok":"failed");
        ok=ok&&match;
    }

    {
        /* 空口令与空盐 */
        static const uint8_t expected[]=
        {
            0xf7,0xce,0x0b,0x65,0x3d,0x2d,0x72,0xa4,
            0x10,0x8c,0xf5,0xab,0xe9,0x12,0xff,0xdd
        };
        uint8_t output[sizeof(expected)];
        bool match=(hpbkdf2(HPBKDF2_HASH_SHA256,NULL,0,NULL,0,1,output,sizeof(output))==0)
                   &&(memcmp(output,expected,sizeof(expected))==0);
        printf("pbkdf2 empty password/salt: %s\r\n",match?"ok":"failed");
        ok=ok&&match;
    }

    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hpbkdf2_test(argc,argv);
}
