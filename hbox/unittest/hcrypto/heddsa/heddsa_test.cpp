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

int heddsa_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;
    {
        printf("hcrypto ed25519: start!\r\n");
        uint8_t message[1024];
        hgetrandom(message,sizeof(message),0);
        struct
        {
            hed25519_edsign_secret_key_t sec;
            hed25519_edsign_public_key_t pub;
            hed25519_edsign_signature_t  sig;
        }
        ed25519_test_sign[2]= {0};
        for(size_t i=0; i<sizeof(ed25519_test_sign)/sizeof(ed25519_test_sign[0]); i++)
        {
            if(!hed25519_edsign_sec_generate_ex(ed25519_test_sign[i].sec))
            {
                printf("hcrypto ed25519: generate key %d failed!\r\n",(int)i);
                ok=false;
                continue;
            }
            hed25519_edsign_sec_to_pub(NULL,ed25519_test_sign[i].pub,ed25519_test_sign[i].sec);
            hed25519_edsign_sign(ed25519_test_sign[i].sig,NULL,ed25519_test_sign[i].pub,ed25519_test_sign[i].sec,message,sizeof(message));
            hed25519_edsign_verify_state_t verify= {0};
            hed25519_edsign_verify_init(&verify,NULL,ed25519_test_sign[i].sig,ed25519_test_sign[i].pub);
            hed25519_edsign_verify_add(&verify,message,sizeof(message));
            if(hed25519_edsign_verify(&verify,ed25519_test_sign[i].sig,ed25519_test_sign[i].pub))
            {
                printf("hcrypto ed25519: test %d ok!\r\n",(int)i);
            }
            else
            {
                printf("hcrypto ed25519: test %d failed!\r\n",(int)i);
                ok=false;
            }
        }
        {
            hed25519_edsign_verify_state_t verify= {0};
            hed25519_edsign_verify_init(&verify,NULL,ed25519_test_sign[0].sig,ed25519_test_sign[1].pub);
            hed25519_edsign_verify_add(&verify,message,sizeof(message));
            bool wrong_verify=hed25519_edsign_verify(&verify,ed25519_test_sign[0].sig,ed25519_test_sign[1].pub);
            printf("hcrypto ed25519: verify 0 using signature 1 ret=%d\r\n",(int)wrong_verify);
            if(wrong_verify)
            {
                ok=false;
            }
        }
        {
            hgetrandom(message,sizeof(message),0);
            hed25519_edsign_verify_state_t verify= {0};
            hed25519_edsign_verify_init(&verify,NULL,ed25519_test_sign[0].sig,ed25519_test_sign[0].pub);
            hed25519_edsign_verify_add(&verify,message,sizeof(message));
            bool changed_verify=hed25519_edsign_verify(&verify,ed25519_test_sign[0].sig,ed25519_test_sign[0].pub);
            printf("hcrypto ed25519: verify 0 when message changed ret=%d\r\n",(int)changed_verify);
            if(changed_verify)
            {
                ok=false;
            }
        }
        printf("hcrypto ed25519: end!\r\n");
    }

    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return heddsa_test(argc,argv);
}
