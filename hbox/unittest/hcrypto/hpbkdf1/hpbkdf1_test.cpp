/*
 * hbox 单元测试
 * PBKDF1(PKCS#5)测试，向量来自OpenSSL evpkdf_pbkdf1.txt。
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>
#include "hbox.h"

static bool pbkdf1_test_from_hex(const char *hex,std::vector<uint8_t> &output)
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

static bool pbkdf1_test_equal(const std::vector<uint8_t> &expected,const uint8_t *actual,size_t actual_length)
{
    return (expected.size()==actual_length)&&((actual_length==0)||(memcmp(expected.data(),actual,actual_length)==0));
}

int hpbkdf1_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;

    struct vector_t
    {
        hpbkdf1_hash_t hash;
        const char *password;
        const char *salt;
        uint32_t iterations;
        const char *output;
    };
    static const vector_t vectors[]=
    {
        {HPBKDF1_HASH_MD5,"password","saltsalt",1,"fdbdf3419fff98bdb0241390f62a9db3"},
        {HPBKDF1_HASH_SHA1,"password","saltsalt",1,"cab86dd6261710891e8cb56ee3625691"},
        {HPBKDF1_HASH_MD5,"password","saltsalt",2,"3d4a8d4fb4c6e8686b21d36142902966"},
        {HPBKDF1_HASH_SHA1,"password","saltsalt",2,"e3a8dfcf2eea6dc81d2ad154274faae9"},
        {HPBKDF1_HASH_MD5,"password","saltsalt",4096,"3283ed8f8d037045157da055bff84a02"},
        {HPBKDF1_HASH_SHA1,"password","saltsalt",4096,"3cb0c21e81127f5bff2eea2b5dc3f31d"},
        {HPBKDF1_HASH_MD5,"passwordPASSWORDpassword","saltSALT",65537,"763f3ba457e3f9ed088b04b5361d7cca"},
        {HPBKDF1_HASH_SHA1,"passwordPASSWORDpassword","saltSALT",65537,"b2b4635718aaad9fef23fe328eb83ecf"},
        {HPBKDF1_HASH_MD5,"","saltsalt",1,"f3d07de5efb5e2c3eafc16b0cf7e07fa"},
        {HPBKDF1_HASH_SHA1,"","saltsalt",1,"2c2abace4bd8bb19f67113da146dbb8c"},
        {HPBKDF1_HASH_SHA1,"password","saltsalt",1,"cab86dd6261710891e8cb56ee3625691a75df344"},
        {HPBKDF1_HASH_SHA1,"password","saltsalt",4096,"3cb0c21e81127f5bff2eea2b5dc3f31d14287ec6"}
    };

    for(size_t i=0; i<sizeof(vectors)/sizeof(vectors[0]); i++)
    {
        std::vector<uint8_t> expected,actual;
        bool match=pbkdf1_test_from_hex(vectors[i].output,expected);
        actual.resize(expected.size());
        match=match
              &&(hpbkdf1(vectors[i].hash,(const uint8_t *)vectors[i].password,strlen(vectors[i].password),(const uint8_t *)vectors[i].salt,strlen(vectors[i].salt),vectors[i].iterations,actual.data(),actual.size())==0)
              &&pbkdf1_test_equal(expected,actual.data(),actual.size());
        printf("pbkdf1 vector %zu: %s\r\n",i,match?"ok":"failed");
        ok=ok&&match;
    }

    {
        uint8_t password[8]= {0};
        uint8_t salt[8]= {0};
        uint8_t output[20];
        bool match=true;
        match=match&&(hpbkdf1((hpbkdf1_hash_t)0,password,sizeof(password),salt,sizeof(salt),1,output,sizeof(output))!=0);
        match=match&&(hpbkdf1(HPBKDF1_HASH_MD5,NULL,1,salt,sizeof(salt),1,output,sizeof(output))!=0);
        match=match&&(hpbkdf1(HPBKDF1_HASH_MD5,password,sizeof(password),NULL,1,1,output,sizeof(output))!=0);
        match=match&&(hpbkdf1(HPBKDF1_HASH_MD5,password,sizeof(password),salt,sizeof(salt),0,output,sizeof(output))!=0);
        match=match&&(hpbkdf1(HPBKDF1_HASH_MD5,password,sizeof(password),salt,sizeof(salt),HPBKDF1_MAX_ITERATIONS+1,output,sizeof(output))!=0);
        match=match&&(hpbkdf1(HPBKDF1_HASH_MD5,password,sizeof(password),salt,sizeof(salt),1,output,17)!=0);
        match=match&&(hpbkdf1(HPBKDF1_HASH_SHA1,password,sizeof(password),salt,sizeof(salt),1,output,21)!=0);
        match=match&&(hpbkdf1(HPBKDF1_HASH_MD5,password,sizeof(password),salt,sizeof(salt),1,output,0)!=0);
        match=match&&(hpbkdf1(HPBKDF1_HASH_MD5,password,sizeof(password),salt,sizeof(salt),1,NULL,sizeof(output))!=0);
        printf("pbkdf1 error parameters: %s\r\n",match?"ok":"failed");
        ok=ok&&match;
    }

    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hpbkdf1_test(argc,argv);
}
