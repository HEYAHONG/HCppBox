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

int hlrc_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;
    {
        //LRC校验测试
        uint8_t data[]="1234567890ABC";
        bool same=hlrc_check(data,sizeof(data),0x2D);
        printf("hcrypto lrc:data=%s,lrc=%02X,check %s\r\n",(char *)data,hlrc_calculate(data,sizeof(data)),same?"ok":"failed");
        if(!same)
        {
            ok=false;
        }
    }

    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hlrc_test(argc,argv);
}
