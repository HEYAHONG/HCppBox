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

int hecdsa_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;
    {
        printf("hcrypto ecdsa256: start!\r\n");
        hecdsa256_hash_t hash= {0};
        //使用随机数填充hash
        hgetrandom(hash,sizeof(hecdsa256_hash_t),0);
        struct
        {
            hecdsa256_public_key_t pub_key;
            hecdsa256_private_key_t pri_key;
            hecdsa256_signature_t signature;
        } ecdsa_test_sign[2]= {0};
        for(size_t i=0; i<sizeof(ecdsa_test_sign)/sizeof(ecdsa_test_sign[0]); i++)
        {
            printf("hcrypto ecdsa256: keygen %i!\r\n",(int)i);
            hecdsa256_keygen(NULL,ecdsa_test_sign[i].pub_key,ecdsa_test_sign[i].pri_key);
            printf("hcrypto ecdsa256: sign %i!\r\n",(int)i);
            hecdsa256_sign(NULL,ecdsa_test_sign[i].pri_key,hash,ecdsa_test_sign[i].signature);
            printf("hcrypto ecdsa256: verify %i!\r\n",(int)i);
            if(hecdsa256_verify(NULL,ecdsa_test_sign[i].pub_key,hash,ecdsa_test_sign[i].signature))
            {
                printf("hcrypto ecdsa256: test %d ok!\r\n",(int)i);
            }
            else
            {
                printf("hcrypto ecdsa256: test %d failed!\r\n",(int)i);
                ok=false;
            }
        }
        bool wrong_verify=hecdsa256_verify(NULL,ecdsa_test_sign[1].pub_key,hash,ecdsa_test_sign[0].signature);
        printf("hcrypto ecdsa256: verify 1 using signature 0 ret=%d\r\n",wrong_verify);
        if(wrong_verify)
        {
            ok=false;
        }
        hecdsa256_shared_key_t shared_key[2]= {0};
        hecdsa256_ecdh256_keygen(NULL,ecdsa_test_sign[0].pub_key,ecdsa_test_sign[1].pri_key,shared_key[0]);
        hecdsa256_ecdh256_keygen(NULL,ecdsa_test_sign[1].pub_key,ecdsa_test_sign[0].pri_key,shared_key[1]);
        bool shared_same=(memcmp(shared_key[0],shared_key[1],sizeof(hecdsa256_shared_key_t))==0);
        printf("hcrypto ecdsa256: shared_key %s\r\n",shared_same?"ok":"failed");
        if(!shared_same)
        {
            ok=false;
        }
        printf("hcrypto ecdsa256: end!\r\n");
    }

    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hecdsa_test(argc,argv);
}
