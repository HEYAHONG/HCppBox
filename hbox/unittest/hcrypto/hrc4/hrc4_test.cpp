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

int hrc4_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;
    {
        //RC4测试
        const char * key="1234567891234567";
        uint8_t data[12]="ABCDEFGHJ";
        uint8_t data_encrypt[sizeof(data)]= {0};
        uint8_t data_decrypt[sizeof(data)]= {0};
        printf("hcrypto rc4:key=%s,data=%s\r\n",(const char *)key,(const char *)data);
        {
            //加密
            hrc4_context_t rc4= {0};
            hrc4_set_key(&rc4,(const uint8_t *)key,strlen(key));
            hrc4_rc4(&rc4,sizeof(data),data,data_encrypt);
        }
        {
            //打印加密后的数据
            printf("hcrypto rc4:");
            for(size_t i=0; i<strlen((const char *)data); i++)
            {
                printf("%02X",(int)data_encrypt[i]);
            }
            printf("\r\n");

        }
        {
            //解密
            hrc4_context_t rc4= {0};
            hrc4_set_key(&rc4,(const uint8_t *)key,strlen(key));
            hrc4_rc4(&rc4,sizeof(data),data_encrypt,data_decrypt);
        }
        bool same=(memcmp(data,data_decrypt,sizeof(data))==0);
        printf("hcrypto rc4 %s\r\n",same?"ok":"failed");
        if(!same)
        {
            ok=false;
        }
    }

    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hrc4_test(argc,argv);
}
