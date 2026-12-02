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

    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hbase16_test(argc,argv);
}
