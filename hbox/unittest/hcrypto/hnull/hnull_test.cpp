/*
 * hbox 单元测试
 * NULL密码长度、原地与空指针测试。
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "hbox.h"

static bool hnull_test_copy(void)
{
    uint8_t input[257];
    uint8_t output[257];
    for(size_t i=0; i<sizeof(input); i++)
    {
        input[i]=(uint8_t)(i*7+3);
    }
    bool match=true;
    for(size_t length=0; length<=sizeof(input); length++)
    {
        memset(output,0xA5,sizeof(output));
        if(hnull_encrypt(input,output,length)!=0)
        {
            match=false;
            break;
        }
        if(memcmp(input,output,length)!=0)
        {
            match=false;
            break;
        }
        if(length<sizeof(output) && output[length]!=0xA5)
        {
            match=false;
            break;
        }
        if(hnull_decrypt(output,input,length)!=0)
        {
            match=false;
            break;
        }
    }
    printf("hcrypto null copy: %s\r\n",match?"ok":"failed");
    return match;
}

static bool hnull_test_in_place(void)
{
    uint8_t data[64];
    for(size_t i=0; i<sizeof(data); i++)
    {
        data[i]=(uint8_t)(0xF0-i);
    }
    uint8_t expected[64];
    memcpy(expected,data,sizeof(expected));
    bool match=(hnull_encrypt(data,data,sizeof(data))==0)
               && (memcmp(data,expected,sizeof(data))==0)
               && (hnull_decrypt(data,data,sizeof(data))==0)
               && (memcmp(data,expected,sizeof(data))==0);
    printf("hcrypto null in-place: %s\r\n",match?"ok":"failed");
    return match;
}

static bool hnull_test_parameters(void)
{
    uint8_t data[8]= {0};
    bool match=(hnull_encrypt(NULL,NULL,0)==0)
               && (hnull_decrypt(NULL,NULL,0)==0)
               && (hnull_encrypt(NULL,data,sizeof(data))!=0)
               && (hnull_encrypt(data,NULL,sizeof(data))!=0)
               && (hnull_decrypt(NULL,data,sizeof(data))!=0)
               && (hnull_decrypt(data,NULL,sizeof(data))!=0);
    printf("hcrypto null parameters: %s\r\n",match?"ok":"failed");
    return match;
}

int hnull_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;
    ok=(ok && hnull_test_copy());
    ok=(ok && hnull_test_in_place());
    ok=(ok && hnull_test_parameters());
    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hnull_test(argc,argv);
}
