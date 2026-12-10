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

static bool heddsa_test_hex(const char *hex,uint8_t *value,size_t value_length)
{
    if(strlen(hex)!=value_length*2)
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

static bool heddsa_test_rfc8032(void)
{
    uint8_t secret[32];
    uint8_t public_key[32];
    uint8_t expected_public_key[32];
    uint8_t signature[64];
    uint8_t expected_signature[64];
    uint8_t message[1]={0};
    bool data_ok=heddsa_test_hex("9d61b19deffd5a60ba844af492ec2cc44449c5697b326919703bac031cae7f60",secret,sizeof(secret))
                 && heddsa_test_hex("d75a980182b10ab7d54bfed3c964073a0ee172f3daa62325af021a68f707511a",expected_public_key,sizeof(expected_public_key))
                 && heddsa_test_hex("e5564300c360ac729086e2cc806e828a84877f1eb8e5d974d873e065224901555fb8821590a33bacc61e39701cf9b46bd25bf5f0595bbe24655141438e7a100b",expected_signature,sizeof(expected_signature));
    bool ok=data_ok;
    if(data_ok)
    {
        hed25519_edsign_sec_to_pub(NULL,public_key,secret);
        ok=ok && (memcmp(public_key,expected_public_key,sizeof(public_key))==0);
        hed25519_edsign_sign(signature,NULL,public_key,secret,message,0);
        ok=ok && (memcmp(signature,expected_signature,sizeof(signature))==0);
        hed25519_edsign_verify_state_t verify= {0};
        hed25519_edsign_verify_init(&verify,NULL,signature,public_key);
        hed25519_edsign_verify_add(&verify,message,0);
        ok=ok && hed25519_edsign_verify(&verify,signature,public_key);
    }
    printf("hcrypto ed25519 rfc8032 test1: %s\r\n",ok?"ok":"failed");
    return ok;
}

static bool heddsa_test_noncanonical(void)
{
    /*
     * RFC 8032 Test 1 公钥、签名；L = 2^252 + 27742317777372353535851937790883648493。
     */
    static const uint8_t order[32]=
    {
        0xed,0xd3,0xf5,0x5c,0x1a,0x63,0x12,0x58,
        0xd6,0x9c,0xf7,0xa2,0xde,0xf9,0xde,0x14,
        0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
        0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x10
    };
    static const uint8_t field_p[32]=
    {
        0xed,0xff,0xff,0xff,0xff,0xff,0xff,0xff,
        0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,
        0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,
        0xff,0xff,0xff,0xff,0xff,0xff,0xff,0x7f
    };
    uint8_t public_key[32];
    uint8_t signature[64];
    uint8_t message[1]={0};
    bool data_ok=heddsa_test_hex("d75a980182b10ab7d54bfed3c964073a0ee172f3daa62325af021a68f707511a",public_key,sizeof(public_key))
                 && heddsa_test_hex("e5564300c360ac729086e2cc806e828a84877f1eb8e5d974d873e065224901555fb8821590a33bacc61e39701cf9b46bd25bf5f0595bbe24655141438e7a100b",signature,sizeof(signature));
    bool ok=data_ok;
    if(data_ok)
    {
        uint8_t modified_s[64];
        memcpy(modified_s,signature,sizeof(signature));
        uint32_t carry=0;
        for(size_t i=0; i<32; i++)
        {
            uint32_t value=(uint32_t)modified_s[32+i]+order[i]+carry;
            modified_s[32+i]=(uint8_t)value;
            carry=value>>8;
        }
        hed25519_edsign_verify_state_t verify= {0};
        hed25519_edsign_verify_init(&verify,NULL,modified_s,public_key);
        hed25519_edsign_verify_add(&verify,message,0);
        bool s_plus_l=hed25519_edsign_verify(&verify,modified_s,public_key);
        ok=ok && !s_plus_l;

        uint8_t invalid_public_key[32];
        memcpy(invalid_public_key,field_p,sizeof(invalid_public_key));
        hed25519_edsign_verify_state_t verify_p= {0};
        hed25519_edsign_verify_init(&verify_p,NULL,signature,invalid_public_key);
        hed25519_edsign_verify_add(&verify_p,message,0);
        bool y_equal_p=hed25519_edsign_verify(&verify_p,signature,invalid_public_key);
        ok=ok && !y_equal_p;

        invalid_public_key[0]=0xee;
        hed25519_edsign_verify_state_t verify_p1= {0};
        hed25519_edsign_verify_init(&verify_p1,NULL,signature,invalid_public_key);
        hed25519_edsign_verify_add(&verify_p1,message,0);
        bool y_above_p=hed25519_edsign_verify(&verify_p1,signature,invalid_public_key);
        ok=ok && !y_above_p;
        printf("hcrypto ed25519 noncanonical: S+L=%s y=p=%s y>p=%s\r\n",
               (!s_plus_l)?"ok":"failed",(!y_equal_p)?"ok":"failed",(!y_above_p)?"ok":"failed");
    }
    else
    {
        printf("hcrypto ed25519 noncanonical: data parse failed\r\n");
    }
    return ok;
}

int heddsa_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;
    ok=(ok && heddsa_test_rfc8032());
    ok=(ok && heddsa_test_noncanonical());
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
