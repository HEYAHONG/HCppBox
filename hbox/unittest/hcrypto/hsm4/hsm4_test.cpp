/*
 * hbox 单元测试
 * 测试内容按组件/子组件拆分。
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

int hsm4_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;
    {
        uint8_t key[16];
        {
            printf("hcrypto sm4 key(sm4):");
            for(size_t i=0; i<sizeof(key); i++)
            {
                key[i]=rand()%0x100;
                printf("%02X",(int)key[i]);
            }
            printf("\r\n");
        }
        uint8_t data[40];
        {
            printf("hcrypto sm4 data(sm4):");
            for(size_t i=0; i<sizeof(data); i++)
            {
                data[i]=rand()%0x100;
                printf("%02X",(int)data[i]);
            }
            printf("\r\n");
        }
        uint8_t data_encrypt[sizeof(data)+HAES_BLOCK_SIZE]= {0};
        {
            hsm4_key_t sm4_key;
            hsm4_set_encrypt_key(key,&sm4_key);
            bool user_key_same=(memcmp(key,sm4_key.user_key,sizeof(key))==0);
            printf("hcrypto sm4 user key %s\r\n",user_key_same?"ok":"failed");
            if(!user_key_same)
            {
                ok=false;
            }
            uint8_t inv[HSM4_BLOCK_SIZE]= {0};
            hsm4_cbc_encrypt(data,data_encrypt,sizeof(data),&sm4_key,inv,true);
        }
        {
            printf("hcrypto sm4 data(encrypt):");
            for(size_t i=0; i<sizeof(data_encrypt); i++)
            {
                printf("%02X",(int)data_encrypt[i]);
            }
            printf("\r\n");
        }
        uint8_t data_decrypt[sizeof(data)+HAES_BLOCK_SIZE]= {0};
        {
            hsm4_key_t sm4_key;
            hsm4_set_decrypt_key(key,&sm4_key);
            uint8_t inv[HSM4_BLOCK_SIZE]= {0};
            hsm4_cbc_encrypt(data_encrypt,data_decrypt,sizeof(data),&sm4_key,inv,false);
        }
        {
            printf("hcrypto sm4 data(decrypt):");
            for(size_t i=0; i<sizeof(data_decrypt); i++)
            {
                printf("%02X",(int)data_decrypt[i]);
            }
            printf("\r\n");
        }
        bool same=(memcmp(data,data_decrypt,sizeof(data))==0);
        printf("hcrypto sm4 %s\r\n",same?"ok":"failed");
        if(!same)
        {
            ok=false;
        }
    }

    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hsm4_test(argc,argv);
}
