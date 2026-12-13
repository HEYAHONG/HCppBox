/*
 * hbox 单元测试
 * 测试内容按组件/子组件拆分。
 */
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "hbox.h"

static bool hed448_test_hex(const char *hex,uint8_t *value,size_t value_length)
{
    if(strlen(hex) != value_length*2)
    {
        return false;
    }
    for(size_t i=0; i<value_length; i++)
    {
        unsigned int byte=0;
        if(sscanf(&hex[i*2],"%02x",&byte)!=1)
        {
            return false;
        }
        value[i]=(uint8_t)byte;
    }
    return true;
}

static bool hed448_test_ph_kat(const char *public_hex,const char *signature_hex,const char *context_hex)
{
    static hed448_context_t ctx;
    hed448_secret_key_t secret= {0};
    hed448_public_key_t pub= {0};
    hed448_public_key_t expect_pub= {0};
    hed448_signature_t signature= {0};
    hed448_signature_t expect_signature= {0};
    uint8_t message[3]= {0x61,0x62,0x63};
    uint8_t context[HED448_CONTEXT_MAX_SIZE]= {0};
    uint8_t wrong_context[HED448_CONTEXT_MAX_SIZE]= {0};
    size_t context_len=strlen(context_hex)/2;
    size_t wrong_context_len=0;
    bool match=(context_len<=sizeof(context))
               && hed448_test_hex("833fe62409237b9d62ec77587520911e9a759cec1d19755b7da901b96dca3d42ef7822e0d5104127dc05d6dbefde69e3ab2cec7c867c6e2c49",secret,sizeof(secret))
               && hed448_test_hex(public_hex,expect_pub,sizeof(expect_pub))
               && hed448_test_hex(signature_hex,expect_signature,sizeof(expect_signature))
               && hed448_test_hex(context_hex,context,context_len);
    if(match)
    {
        memcpy(wrong_context,context,context_len);
        wrong_context_len=context_len;
        if(context_len>0)
        {
            wrong_context[0]^=0x01;
        }
        else
        {
            wrong_context[0]=0x01;
            wrong_context_len=1;
        }
        hed448_sec_to_pub(&ctx,pub,secret);
        match=(memcmp(pub,expect_pub,sizeof(pub))==0);
        match=match && hed448_sign_ph(&ctx,signature,pub,secret,message,sizeof(message),context,context_len);
        match=match && (memcmp(signature,expect_signature,sizeof(signature))==0);
        match=match && hed448_verify_ph(&ctx,expect_signature,expect_pub,message,sizeof(message),context,context_len);
        match=match && !hed448_verify_ph(&ctx,expect_signature,expect_pub,message,sizeof(message),wrong_context,wrong_context_len);
        match=match && !hed448_verify_with_context(&ctx,expect_signature,expect_pub,message,sizeof(message),context,context_len);
        match=match && !hed448_verify(&ctx,expect_signature,expect_pub,message,sizeof(message));
    }
    printf("hcrypto ed448ph kat (%d): %s\r\n",(int)context_len,match?"ok":"failed");
    return match;
}

static bool hed448_test_context_kat(void)
{
    static hed448_context_t ctx;
    hed448_secret_key_t secret= {0};
    hed448_public_key_t pub= {0};
    hed448_public_key_t expect_pub= {0};
    hed448_signature_t signature= {0};
    hed448_signature_t expect_signature= {0};
    uint8_t message[1]= {0x03};
    static const uint8_t context[]= {0x66,0x6f,0x6f};
    bool match=hed448_test_hex("c4eab05d357007c632f3dbb48489924d552b08fe0c353a0d4a1f00acda2c463afbea67c5e8d2877c5e3bc397a659949ef8021e954e0a12274e",secret,sizeof(secret))
               && hed448_test_hex("43ba28f430cdff456ae531545f7ecd0ac834a55d9358c0372bfa0c6c6798c0866aea01eb00742802b8438ea4cb82169c235160627b4c3a9480",expect_pub,sizeof(expect_pub))
               && hed448_test_hex("d4f8f6131770dd46f40867d6fd5d5055de43541f8c5e35abbcd001b32a89f7d2151f7647f11d8ca2ae279fb842d607217fce6e042f6815ea000c85741de5c8da1144a6a1aba7f96de42505d7a7298524fda538fccbbb754f578c1cad10d54d0d5428407e85dcbc98a49155c13764e66c3c00",expect_signature,sizeof(expect_signature));
    if(match)
    {
        hed448_sec_to_pub(&ctx,pub,secret);
        match=(memcmp(pub,expect_pub,sizeof(pub))==0);
        hed448_sign_with_context(&ctx,signature,pub,secret,message,sizeof(message),context,sizeof(context));
        match=match && (memcmp(signature,expect_signature,sizeof(signature))==0);
        match=match && hed448_verify_with_context(&ctx,expect_signature,expect_pub,message,sizeof(message),context,sizeof(context));
        match=match && !hed448_verify_ph(&ctx,expect_signature,expect_pub,message,sizeof(message),context,sizeof(context));
    }
    printf("hcrypto ed448 context kat: %s\r\n",match?"ok":"failed");
    return match;
}

static bool hed448_test_ph_parameters(void)
{
    static hed448_context_t ctx;
    hed448_secret_key_t secret= {0};
    hed448_public_key_t pub= {0};
    hed448_signature_t signature= {0};
    uint8_t message[1]= {0};
    uint8_t context[HED448_CONTEXT_MAX_SIZE+1]= {0};
    bool reject=!hed448_sign_ph(&ctx,signature,pub,secret,message,sizeof(message),context,sizeof(context))
                && !hed448_sign_ph(&ctx,signature,pub,secret,NULL,1,NULL,0)
                && !hed448_sign_ph(NULL,signature,pub,secret,message,sizeof(message),NULL,0)
                && !hed448_sign_ph(&ctx,NULL,pub,secret,message,sizeof(message),NULL,0)
                && !hed448_sign_ph(&ctx,signature,NULL,secret,message,sizeof(message),NULL,0)
                && !hed448_verify_ph(&ctx,signature,pub,message,sizeof(message),context,sizeof(context))
                && !hed448_verify_ph(&ctx,signature,pub,NULL,1,NULL,0)
                && !hed448_verify_ph(NULL,signature,pub,message,sizeof(message),NULL,0)
                && !hed448_verify_ph(&ctx,NULL,pub,message,sizeof(message),NULL,0)
                && !hed448_verify_ph(&ctx,signature,NULL,message,sizeof(message),NULL,0);
    printf("hcrypto ed448ph parameters: %s\r\n",reject?"ok":"failed");
    return reject;
}

int hed448_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;
    static hed448_context_t ctx;
    {
        printf("hcrypto ed448: RFC8032 test vector 1 start!\r\n");
        hed448_secret_key_t secret= {0};
        hed448_public_key_t pub= {0};
        hed448_signature_t signature= {0};
        hed448_signature_t expect_signature= {0};
        hed448_public_key_t expect_pub= {0};
        if(!hed448_test_hex("6c82a562cb808d10d632be89c8513ebf6c929f34ddfa8c9f63c9960ef6e348a3528c8a3fcc2f044e39a3fc5b94492f8f032e7549a20098f95b",secret,sizeof(secret))
                || !hed448_test_hex("5fd7449b59b461fd2ce787ec616ad46a1da1342485a70e1f8a0ea75d80e96778edf124769b46c7061bd6783df1e50f6cd1fa1abeafe8256180",expect_pub,sizeof(expect_pub))
                || !hed448_test_hex("533a37f6bbe457251f023c0d88f976ae2dfb504a843e34d2074fd823d41a591f2b233f034f628281f2fd7a22ddd47d7828c59bd0a21bfd3980ff0d2028d4b18a9df63e006c5d1c2d345b925d8dc00b4104852db99ac5c7cdda8530a113a0f4dbb61149f05a7363268c71d95808ff2e652600",expect_signature,sizeof(expect_signature)))
        {
            printf("hcrypto ed448: test vector 1 hex load failed!\r\n");
            ok=false;
        }
        else
        {
            hed448_sec_to_pub(&ctx,pub,secret);
            if(memcmp(pub,expect_pub,sizeof(pub))!=0)
            {
                printf("hcrypto ed448: public key mismatch!\r\n");
                ok=false;
            }
            hed448_sign(&ctx,signature,pub,secret,NULL,0);
            if(memcmp(signature,expect_signature,sizeof(signature))!=0)
            {
                printf("hcrypto ed448: signature mismatch!\r\n");
                ok=false;
            }
            if(!hed448_verify(&ctx,expect_signature,expect_pub,NULL,0))
            {
                printf("hcrypto ed448: verify failed!\r\n");
                ok=false;
            }
            if(hed448_verify(&ctx,expect_signature,expect_pub,"bad",3))
            {
                printf("hcrypto ed448: verify changed message should fail!\r\n");
                ok=false;
            }
            printf("hcrypto ed448: RFC8032 test vector 1 end!\r\n");
        }
    }
    {
        printf("hcrypto ed448: RFC8032 test vector 2 start!\r\n");
        hed448_secret_key_t secret= {0};
        hed448_public_key_t pub= {0};
        hed448_signature_t signature= {0};
        hed448_signature_t expect_signature= {0};
        hed448_public_key_t expect_pub= {0};
        uint8_t message[1]= {0x03};
        if(!hed448_test_hex("c4eab05d357007c632f3dbb48489924d552b08fe0c353a0d4a1f00acda2c463afbea67c5e8d2877c5e3bc397a659949ef8021e954e0a12274e",secret,sizeof(secret))
                || !hed448_test_hex("43ba28f430cdff456ae531545f7ecd0ac834a55d9358c0372bfa0c6c6798c0866aea01eb00742802b8438ea4cb82169c235160627b4c3a9480",expect_pub,sizeof(expect_pub))
                || !hed448_test_hex("26b8f91727bd62897af15e41eb43c377efb9c610d48f2335cb0bd0087810f4352541b143c4b981b7e18f62de8ccdf633fc1bf037ab7cd779805e0dbcc0aae1cbcee1afb2e027df36bc04dcecbf154336c19f0af7e0a6472905e799f1953d2a0ff3348ab21aa4adafd1d234441cf807c03a00",expect_signature,sizeof(expect_signature)))
        {
            printf("hcrypto ed448: test vector 2 hex load failed!\r\n");
            ok=false;
        }
        else
        {
            hed448_sec_to_pub(&ctx,pub,secret);
            if(memcmp(pub,expect_pub,sizeof(pub))!=0)
            {
                printf("hcrypto ed448: public key mismatch!\r\n");
                ok=false;
            }
            hed448_sign(&ctx,signature,pub,secret,message,sizeof(message));
            if(memcmp(signature,expect_signature,sizeof(signature))!=0)
            {
                printf("hcrypto ed448: signature mismatch!\r\n");
                ok=false;
            }
            if(!hed448_verify(&ctx,expect_signature,expect_pub,message,sizeof(message)))
            {
                printf("hcrypto ed448: verify failed!\r\n");
                ok=false;
            }
            printf("hcrypto ed448: RFC8032 test vector 2 end!\r\n");
        }
    }
    {
        printf("hcrypto ed448: random key sign/verify start!\r\n");
        hed448_secret_key_t secret= {0};
        hed448_public_key_t pub= {0};
        hed448_signature_t signature= {0};
        uint8_t message[64];
        static const uint8_t context[]= {0x01,0x02,0x03,0x04};
        hgetrandom(message,sizeof(message),0);
        if(!hed448_sec_generate_ex(secret))
        {
            printf("hcrypto ed448: random key generate failed!\r\n");
            ok=false;
        }
        hed448_sec_to_pub(&ctx,pub,secret);
        hed448_sign_with_context(&ctx,signature,pub,secret,message,sizeof(message),context,sizeof(context));
        if(!hed448_verify_with_context(&ctx,signature,pub,message,sizeof(message),context,sizeof(context)))
        {
            printf("hcrypto ed448: verify with context failed!\r\n");
            ok=false;
        }
        if(hed448_verify(&ctx,signature,pub,message,sizeof(message)))
        {
            printf("hcrypto ed448: verify without context should fail!\r\n");
            ok=false;
        }
        if(hed448_verify_with_context(&ctx,signature,pub,message,sizeof(message),context,sizeof(context)-1))
        {
            printf("hcrypto ed448: verify changed context should fail!\r\n");
            ok=false;
        }
        hed448_sign_ph(&ctx,signature,pub,secret,NULL,0,NULL,0);
        if(!hed448_verify_ph(&ctx,signature,pub,NULL,0,NULL,0))
        {
            printf("hcrypto ed448: empty message ph verify failed!\r\n");
            ok=false;
        }
        printf("hcrypto ed448: random key sign/verify end!\r\n");
    }
    ok=(ok && hed448_test_ph_kat("259b71c19f83ef77a7abd26524cbdb3161b590a48f7d17de3ee0ba9c52beb743c09428a131d6b1b57303d90d8132c276d5ed3d5d01c0f53880","822f6901f7480f3d5f562c592994d9693602875614483256505600bbc281ae381f54d6bce2ea911574932f52a4e6cadd78769375ec3ffd1b801a0d9b3f4030cd433964b6457ea39476511214f97469b57dd32dbc560a9a94d00bff07620464a3ad203df7dc7ce360c3cd3696d9d9fab90f00",""));
    ok=(ok && hed448_test_ph_kat("259b71c19f83ef77a7abd26524cbdb3161b590a48f7d17de3ee0ba9c52beb743c09428a131d6b1b57303d90d8132c276d5ed3d5d01c0f53880","c32299d46ec8ff02b54540982814dce9a05812f81962b649d528095916a2aa481065b1580423ef927ecf0af5888f90da0f6a9a85ad5dc3f280d91224ba9911a3653d00e484e2ce232521481c8658df304bb7745a73514cdb9bf3e15784ab71284f8d0704a608c54a6b62d97beb511d132100","666f6f"));
    ok=(ok && hed448_test_context_kat());
    ok=(ok && hed448_test_ph_parameters());
    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hed448_test(argc,argv);
}
