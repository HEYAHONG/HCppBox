/*
 * hbox 单元测试
 * SNMP KDF(RFC 3414)测试，向量来自OpenSSL evpkdf_snmp.txt。
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>
#include "hbox.h"

static bool snmpkdf_test_from_hex(const char *hex,std::vector<uint8_t> &output)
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

static bool snmpkdf_test_equal(const std::vector<uint8_t> &expected,const uint8_t *actual,size_t actual_length)
{
    return (expected.size()==actual_length)&&((actual_length==0)||(memcmp(expected.data(),actual,actual_length)==0));
}

int hsnmpkdf_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;

    struct snmp_vector_t
    {
        const char *eid;
        const char *password;
        const char *output;
    };
    static const snmp_vector_t vectors[]=
    {
        {"800002b805123456789abcdef0123456789abcdef0123456789abcdef0123456","IFUcNbMl","6ab11fc4cada4ce96f4cc5cf8f37acfb18c1d992"},
        {"800002b805123456789abcdef0123456789abcdef0123456789abcdef0123456","bAuDCHTs","907a086a6c038749fef2cbdadc1108bba649c02f"},
        {"800002b805123456789abcdef0123456789abcdef0123456789abcdef0123456","jXCaBOBTSnQkYseOecvUCyAiMOMjNuZx","8db38c0266e1cf1edd724e1c7fe9de73dca8acb6"},
        {"000002B87766554433221100","DnlIshNwRflhNzGYiNUOHSktxjntPiOB","e1c4636f8fe00a90012489312a0f778ab001f3ff"}
    };

    for(size_t i=0; i<sizeof(vectors)/sizeof(vectors[0]); i++)
    {
        std::vector<uint8_t> eid,expected,actual;
        bool match=snmpkdf_test_from_hex(vectors[i].eid,eid)
                   &&snmpkdf_test_from_hex(vectors[i].output,expected);
        actual.resize(expected.size());
        match=match
              &&(hsnmpkdf(HHKDF_HASH_SHA1,eid.data(),eid.size(),(const uint8_t *)vectors[i].password,strlen(vectors[i].password),actual.data(),actual.size())==0)
              &&snmpkdf_test_equal(expected,actual.data(),actual.size());
        printf("snmpkdf vector %zu: %s\r\n",i,match?"ok":"failed");
        ok=ok&&match;
    }

    {
        uint8_t eid[8]= {0};
        uint8_t password[16]= {0};
        uint8_t output[32];
        bool match=true;
        match=match&&(hsnmpkdf(HHKDF_HASH_SHA1,NULL,0,password,8,output,20)!=0);
        match=match&&(hsnmpkdf(HHKDF_HASH_SHA1,eid,0,password,8,output,20)!=0);
        match=match&&(hsnmpkdf(HHKDF_HASH_SHA1,eid,sizeof(eid),NULL,0,output,20)!=0);
        match=match&&(hsnmpkdf(HHKDF_HASH_SHA1,eid,sizeof(eid),password,7,output,20)!=0);
        match=match&&(hsnmpkdf(HHKDF_HASH_SHA1,eid,sizeof(eid),password,8,output,19)!=0);
        match=match&&(hsnmpkdf((hhkdf_hash_t)0,eid,sizeof(eid),password,8,output,20)!=0);
        match=match&&(hsnmpkdf(HHKDF_HASH_SHA256,eid,sizeof(eid),password,8,output,20)!=0);
        match=match&&(hsnmpkdf(HHKDF_HASH_SHA1,eid,sizeof(eid),password,8,NULL,20)!=0);
        printf("snmpkdf error parameters: %s\r\n",match?"ok":"failed");
        ok=ok&&match;
    }

    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hsnmpkdf_test(argc,argv);
}
