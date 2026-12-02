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

/* 不依赖hrc资源组件:缺少资源时返回NULL */
static const uint8_t *hbox_unittest_resource_get(const char *name)
{
    (void)name;
    return NULL;
}

int hbase64_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;
    {
        {
            printf("hcrypto base64 test1:start!\r\n");
            uint8_t text[]="1";
            char text_encode[32]= {0};
            size_t text_encode_len=hbase64_encode(text_encode,sizeof(text_encode),text,strlen((char *)text));
            uint8_t text_decode[32]= {0};
            size_t text_decode_len=hbase64_decode(text_decode,sizeof(text_decode),text_encode,hbase64_get_encoding_length(text_encode));
            printf("text=%s,encode=%s(%d),decode=%s(%d)\r\n",(char *)text,(char *)text_encode,(int)text_encode_len,(char *)text_decode,(int)text_decode_len);
            bool same=(strcmp((char *)text,(char *)text_decode)==0);
            printf("hcrypto base64 test: %s\r\n",same?"ok":"failed");
            if(!same)
            {
                ok=false;
            }
            printf("hcrypto base64 test1:end!\r\n");
        }
        {
            printf("hcrypto base64 test2:start!\r\n");
            uint8_t text[]="12";
            char text_encode[32]= {0};
            size_t text_encode_len=hbase64_encode(text_encode,sizeof(text_encode),text,strlen((char *)text));
            uint8_t text_decode[32]= {0};
            size_t text_decode_len=hbase64_decode(text_decode,sizeof(text_decode),text_encode,hbase64_get_encoding_length(text_encode));
            printf("text=%s,encode=%s(%d),decode=%s(%d)\r\n",(char *)text,(char *)text_encode,(int)text_encode_len,(char *)text_decode,(int)text_decode_len);
            bool same=(strcmp((char *)text,(char *)text_decode)==0);
            printf("hcrypto base64 test: %s\r\n",same?"ok":"failed");
            if(!same)
            {
                ok=false;
            }
            printf("hcrypto base64 test2:end!\r\n");
        }
        {
            printf("hcrypto base64 test3:start!\r\n");
            uint8_t text[]="123";
            char text_encode[32]= {0};
            size_t text_encode_len=hbase64_encode(text_encode,sizeof(text_encode),text,strlen((char *)text));
            uint8_t text_decode[32]= {0};
            size_t text_decode_len=hbase64_decode(text_decode,sizeof(text_decode),text_encode,hbase64_get_encoding_length(text_encode));
            printf("text=%s,encode=%s(%d),decode=%s(%d)\r\n",(char *)text,(char *)text_encode,(int)text_encode_len,(char *)text_decode,(int)text_decode_len);
            bool same=(strcmp((char *)text,(char *)text_decode)==0);
            printf("hcrypto base64 test: %s\r\n",same?"ok":"failed");
            if(!same)
            {
                ok=false;
            }
            printf("hcrypto base64 test3:end!\r\n");
        }
        {
            printf("hcrypto base64 test4:start!\r\n");
            uint8_t text[]="1234";
            char text_encode[32]= {0};
            size_t text_encode_len=hbase64_encode(text_encode,sizeof(text_encode),text,strlen((char *)text));
            uint8_t text_decode[32]= {0};
            size_t text_decode_len=hbase64_decode(text_decode,sizeof(text_decode),text_encode,hbase64_get_encoding_length(text_encode));
            printf("text=%s,encode=%s(%d),decode=%s(%d)\r\n",(char *)text,(char *)text_encode,(int)text_encode_len,(char *)text_decode,(int)text_decode_len);
            bool same=(strcmp((char *)text,(char *)text_decode)==0);
            printf("hcrypto base64 test: %s\r\n",same?"ok":"failed");
            if(!same)
            {
                ok=false;
            }
            printf("hcrypto base64 test4:end!\r\n");
        }
        {
            printf("hcrypto base64 test5:start!\r\n");
            uint8_t text[]="12345";
            char text_encode[32]= {0};
            size_t text_encode_len=hbase64_encode(text_encode,sizeof(text_encode),text,strlen((char *)text));
            uint8_t text_decode[32]= {0};
            size_t text_decode_len=hbase64_decode(text_decode,sizeof(text_decode),text_encode,hbase64_get_encoding_length(text_encode));
            printf("text=%s,encode=%s(%d),decode=%s(%d)\r\n",(char *)text,(char *)text_encode,(int)text_encode_len,(char *)text_decode,(int)text_decode_len);
            bool same=(strcmp((char *)text,(char *)text_decode)==0);
            printf("hcrypto base64 test: %s\r\n",same?"ok":"failed");
            if(!same)
            {
                ok=false;
            }
            printf("hcrypto base64 test5:end!\r\n");
        }
        {
            printf("hcrypto base64 test6:start!\r\n");
            uint8_t text[]="123456";
            char text_encode[32]= {0};
            size_t text_encode_len=hbase64_encode(text_encode,sizeof(text_encode),text,strlen((char *)text));
            uint8_t text_decode[32]= {0};
            size_t text_decode_len=hbase64_decode(text_decode,sizeof(text_decode),text_encode,hbase64_get_encoding_length(text_encode));
            printf("text=%s,encode=%s(%d),decode=%s(%d)\r\n",(char *)text,(char *)text_encode,(int)text_encode_len,(char *)text_decode,(int)text_decode_len);
            bool same=(strcmp((char *)text,(char *)text_decode)==0);
            printf("hcrypto base64 test: %s\r\n",same?"ok":"failed");
            if(!same)
            {
                ok=false;
            }
            printf("hcrypto base64 test6:end!\r\n");
        }
        {
            printf("hcrypto base64 test7:start!\r\n");
            uint8_t text[]="ABCDEFGHIJKLMNOPQRSTUVWXYZ";
            char text_encode[128]= {0};
            size_t text_encode_len=hbase64_encode(text_encode,sizeof(text_encode),text,strlen((char *)text));
            uint8_t text_decode[128]= {0};
            size_t text_decode_len=hbase64_decode(text_decode,sizeof(text_decode),text_encode,hbase64_get_encoding_length(text_encode));
            printf("text=%s,encode=%s(%d),decode=%s(%d)\r\n",(char *)text,(char *)text_encode,(int)text_encode_len,(char *)text_decode,(int)text_decode_len);
            bool same=(strcmp((char *)text,(char *)text_decode)==0);
            printf("hcrypto base64 test: %s\r\n",same?"ok":"failed");
            if(!same)
            {
                ok=false;
            }
            printf("hcrypto base64 test7:end!\r\n");
        }
    }

    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hbase64_test(argc,argv);
}
