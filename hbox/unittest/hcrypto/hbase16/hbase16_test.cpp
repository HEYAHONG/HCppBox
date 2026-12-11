/*
 * hbox 单元测试
 * 本文件参考 test/HBoxTest 中的测试内容，按组件/子组件拆分。
 */
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <thread>
#include <chrono>
#include <functional>
#include <string>
#include <random>
#include <vector>
#include "hbox.h"

int hbase16_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;
    {
        const char *testdata="01234567890ABCabc~12345@#$%测试123";
        char encoding[1024]= {0};
        hbase16_encode_with_null_terminator(encoding,sizeof(encoding),(uint8_t *)testdata,strlen(testdata));
        printf("hcrypto base16:data=%s,encoding=%s\r\n",testdata,encoding);
        uint8_t decode[1024]= {0};
        hbase16_decode(decode,sizeof(decode),encoding,strlen(encoding));
        printf("hcrypto base16:decode=%s,encoding=%s\r\n",decode,encoding);
        bool same=(strcmp((char *)testdata,(char *)decode)==0);
        printf("hcrypto base16: %s\r\n",same?"ok":"failed");
        if(!same)
        {
            ok=false;
        }
    }
    {
        const char *encoded="41 42";
        uint8_t decoded[2]= {0};
        size_t len=hbase16_decode(decoded,sizeof(decoded),encoded,strlen(encoded));
        bool same=(len==2) && (decoded[0]==0x41) && (decoded[1]==0x42);
        printf("hcrypto base16 whitespace test: len=%d %s\r\n",(int)len,same?"ok":"failed");
        if(!same)
        {
            ok=false;
        }
    }
    {
        const char *encoded="414";
        uint8_t decoded[2]= {0xAA,0xAA};
        size_t len=hbase16_decode(decoded,sizeof(decoded),encoded,strlen(encoded));
        bool same=(len==0) && (decoded[0]==0xAA) && (decoded[1]==0xAA);
        printf("hcrypto base16 odd length test: len=%d %s\r\n",(int)len,same?"ok":"failed");
        if(!same)
        {
            ok=false;
        }
    }
    {
        const char *encoded="0x41";
        uint8_t decoded[1]= {0};
        size_t len=hbase16_decode(decoded,sizeof(decoded),encoded,strlen(encoded));
        bool same=(len==1) && (decoded[0]==0x41);
        printf("hcrypto base16 prefix test: len=%d %s\r\n",(int)len,same?"ok":"failed");
        if(!same)
        {
            ok=false;
        }
    }
    {
        const char *encoded="GG";
        uint8_t decoded[1]= {0xAA};
        size_t len=hbase16_decode(decoded,sizeof(decoded),encoded,strlen(encoded));
        bool same=(len==0) && (decoded[0]==0xAA);
        printf("hcrypto base16 invalid test: len=%d %s\r\n",(int)len,same?"ok":"failed");
        if(!same)
        {
            ok=false;
        }
    }
    {
        uint8_t decoded[1]= {0xAA};
        size_t len=hbase16_decode(decoded,sizeof(decoded),"",0);
        bool same=(len==0) && (decoded[0]==0xAA);
        printf("hcrypto base16 empty test: len=%d %s\r\n",(int)len,same?"ok":"failed");
        if(!same)
        {
            ok=false;
        }
    }
    {
        const uint8_t value[1]= {0x41};
        char encoding[2]= {'X','Y'};
        size_t len=hbase16_encode(encoding,sizeof(encoding),value,sizeof(value));
        bool same=(len==2) && (encoding[0]=='4') && (encoding[1]=='1');
        printf("hcrypto base16 exact capacity test: len=%d %s\r\n",(int)len,same?"ok":"failed");
        if(!same)
        {
            ok=false;
        }
    }
    {
        const uint8_t value[1]= {0x41};
        char encoding[3]= {'X','Y','Z'};
        size_t len=hbase16_encode_with_null_terminator(encoding,sizeof(encoding),value,sizeof(value));
        bool same=(len==3) && (strcmp(encoding,"41")==0);
        printf("hcrypto base16 terminator test: len=%d %s\r\n",(int)len,same?"ok":"failed");
        if(!same)
        {
            ok=false;
        }
    }
    {
        char encoding[1]= {'X'};
        size_t len=hbase16_encode_with_null_terminator(encoding,sizeof(encoding),(const uint8_t *)"A",1);
        bool same=(len==0) && (encoding[0]=='X');
        printf("hcrypto base16 zero capacity test: len=%d %s\r\n",(int)len,same?"ok":"failed");
        if(!same)
        {
            ok=false;
        }
    }

    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hbase16_test(argc,argv);
}
