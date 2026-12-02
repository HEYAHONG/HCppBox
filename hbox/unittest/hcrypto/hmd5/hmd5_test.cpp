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

int hmd5_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;
    {
        //MD5测试
        uint8_t md5_test_buf[7][81] =
        {
            { "" },
            { "a" },
            { "abc" },
            { "message digest" },
            { "abcdefghijklmnopqrstuvwxyz" },
            { "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789" },
            { "12345678901234567890123456789012345678901234567890123456789012345678901234567890" }
        };
        const size_t md5_test_buflen[sizeof(md5_test_buf)/sizeof(md5_test_buf[0])] =
        {
            0, 1, 3, 14, 26, 62, 80
        };
        const hmd5_md5_t md5_test_sum[sizeof(md5_test_buf)/sizeof(md5_test_buf[0])] =
        {
            { 0xD4, 0x1D, 0x8C, 0xD9, 0x8F, 0x00, 0xB2, 0x04,0xE9, 0x80, 0x09, 0x98, 0xEC, 0xF8, 0x42, 0x7E },
            { 0x0C, 0xC1, 0x75, 0xB9, 0xC0, 0xF1, 0xB6, 0xA8,0x31, 0xC3, 0x99, 0xE2, 0x69, 0x77, 0x26, 0x61 },
            { 0x90, 0x01, 0x50, 0x98, 0x3C, 0xD2, 0x4F, 0xB0,0xD6, 0x96, 0x3F, 0x7D, 0x28, 0xE1, 0x7F, 0x72 },
            { 0xF9, 0x6B, 0x69, 0x7D, 0x7C, 0xB7, 0x93, 0x8D,0x52, 0x5A, 0x2F, 0x31, 0xAA, 0xF1, 0x61, 0xD0 },
            { 0xC3, 0xFC, 0xD3, 0xD7, 0x61, 0x92, 0xE4, 0x00,0x7D, 0xFB, 0x49, 0x6C, 0xCA, 0x67, 0xE1, 0x3B },
            { 0xD1, 0x74, 0xAB, 0x98, 0xD2, 0x77, 0xD9, 0xF5,0xA5, 0x61, 0x1C, 0x2C, 0x9F, 0x41, 0x9D, 0x9F },
            { 0x57, 0xED, 0xF4, 0xA2, 0x2B, 0xE3, 0xC9, 0x55,0xAC, 0x49, 0xDA, 0x2E, 0x21, 0x07, 0xB6, 0x7A }
        };
        for(size_t i=0; i<(sizeof(md5_test_buf)/sizeof(md5_test_buf[0])); i++)
        {
            hmd5_md5_t md5= {0};
            hmd5_md5(md5_test_buf[i],md5_test_buflen[i],md5);
            printf("hcrypto md5:data=%s\r\n",(char *)md5_test_buf[i]);
            printf("hcrypto md5:");
            for(size_t i=0; i<sizeof(md5); i++)
            {
                printf("%02X",md5[i]);
            }
            bool same=(memcmp(md5,md5_test_sum[i],sizeof(md5))==0);
            printf("\t%s\r\n",same?"ok":"failed");
            if(!same)
            {
                ok=false;
            }
        }
    }

    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hmd5_test(argc,argv);
}
