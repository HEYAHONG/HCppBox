/*
 * hbox 单元测试
 * IDEA已知答案、CBC多块与参数校验测试。
 * 向量来源: OpenSSL test/recipes/30-test_evp_data/evpciph_idea.txt。
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "hbox.h"

static bool hidea_test_hex(const char *hex,uint8_t *value,size_t value_length)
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

static bool hidea_test_ecb_kat(void)
{
    static const struct
    {
        const char *key;
        const char *plain;
        const char *cipher;
    } vectors[]=
    {
        {"80000000000000000000000000000000","0000000000000000","B1F5F7F87901370F"},
        {"DEDEDEDEDEDEDEDEDEDEDEDEDEDEDEDE","D2058501E91225A5","DEDEDEDEDEDEDEDE"}
    };
    bool ok=true;
    for(size_t i=0; i<(sizeof(vectors)/sizeof(vectors[0])); i++)
    {
        uint8_t key[16];
        uint8_t plain[8];
        uint8_t expected[8];
        uint8_t cipher[8]= {0};
        uint8_t roundtrip[8]= {0};
        hidea_key_t ctx;
        bool match=hidea_test_hex(vectors[i].key,key,sizeof(key))
                   && hidea_test_hex(vectors[i].plain,plain,sizeof(plain))
                   && hidea_test_hex(vectors[i].cipher,expected,sizeof(expected))
                   && (hidea_set_key(key,&ctx)==0);
        if(match)
        {
            hidea_encrypt_block(&ctx,plain,cipher);
            hidea_decrypt_block(&ctx,cipher,roundtrip);
            match=(memcmp(cipher,expected,sizeof(expected))==0)
                  && (memcmp(roundtrip,plain,sizeof(plain))==0);
        }
        printf("hcrypto idea ecb kat %d: %s\r\n",(int)i,match?"ok":"failed");
        ok=(ok && match);
    }
    return ok;
}

static bool hidea_test_cbc_kat(void)
{
    static const char key_hex[]="0700d603a1c514e46b6191ba430a3a0c";
    static const char iv_hex[]="aad1583cd91365e3";
    static const char plain_hex[]="068b25c7bfb1f8bdd4cfc908f69dffc5ddc726a197f0e5f720f730393279be91";
    static const char cipher_hex[]="4af8370c69ae4e45cc5a395e790272d5a5a0895dee1f336f0067963bd9ed55c7";
    uint8_t key[16];
    uint8_t iv[8];
    uint8_t plain[32];
    uint8_t expected[32];
    uint8_t cipher[32]= {0};
    uint8_t roundtrip[32]= {0};
    hidea_key_t ctx;
    bool match=hidea_test_hex(key_hex,key,sizeof(key))
               && hidea_test_hex(iv_hex,iv,sizeof(iv))
               && hidea_test_hex(plain_hex,plain,sizeof(plain))
               && hidea_test_hex(cipher_hex,expected,sizeof(expected))
               && (hidea_set_key(key,&ctx)==0);
    if(match)
    {
        uint8_t iv_copy[8];
        memcpy(iv_copy,iv,sizeof(iv));
        match=(hidea_cbc_encrypt_ex(&ctx,iv,plain,cipher,sizeof(plain),true)==0)
              && (memcmp(cipher,expected,sizeof(expected))==0)
              && (memcmp(iv,iv_copy,sizeof(iv))==0)
              && (hidea_cbc_encrypt_ex(&ctx,iv,cipher,roundtrip,sizeof(cipher),false)==0)
              && (memcmp(roundtrip,plain,sizeof(plain))==0);
    }
    printf("hcrypto idea cbc kat: %s\r\n",match?"ok":"failed");
    return match;
}

static bool hidea_test_cbc_inplace(void)
{
    uint8_t key[16];
    uint8_t iv[8];
    uint8_t plain[32];
    uint8_t cipher[32]= {0};
    uint8_t cipher_ip[32]= {0};
    uint8_t roundtrip[32]= {0};
    uint8_t roundtrip_ip[32]= {0};
    uint8_t iv_ref[8];
    uint8_t iv_ip[8];
    hidea_key_t ctx;
    bool ok=true;
    for(size_t i=0; i<sizeof(key); i++)
    {
        key[i]=(uint8_t)(0x70+i);
    }
    for(size_t i=0; i<sizeof(iv); i++)
    {
        iv[i]=(uint8_t)(0x30+i);
    }
    for(size_t i=0; i<sizeof(plain); i++)
    {
        plain[i]=(uint8_t)(i*0x1d+0x51);
    }
    ok=ok && (hidea_set_key(key,&ctx)==0);
    memcpy(iv_ref,iv,sizeof(iv));
    memcpy(iv_ip,iv,sizeof(iv));
    ok=ok && (hidea_cbc_encrypt_ex(&ctx,iv_ref,plain,cipher,sizeof(plain),true)==0);
    memcpy(cipher_ip,plain,sizeof(plain));
    ok=ok && (hidea_cbc_encrypt_ex(&ctx,iv_ip,cipher_ip,cipher_ip,sizeof(plain),true)==0);
    ok=ok && (memcmp(cipher,cipher_ip,sizeof(cipher))==0);
    memcpy(iv_ref,iv,sizeof(iv));
    memcpy(iv_ip,iv,sizeof(iv));
    ok=ok && (hidea_cbc_encrypt_ex(&ctx,iv_ref,cipher,roundtrip,sizeof(cipher),false)==0);
    memcpy(roundtrip_ip,cipher,sizeof(cipher));
    ok=ok && (hidea_cbc_encrypt_ex(&ctx,iv_ip,roundtrip_ip,roundtrip_ip,sizeof(cipher),false)==0);
    ok=ok && (memcmp(roundtrip_ip,roundtrip,sizeof(roundtrip))==0)
       && (memcmp(roundtrip,plain,sizeof(plain))==0)
       && (memcmp(roundtrip_ip,plain,sizeof(plain))==0)
       && (memcmp(iv_ip,iv,sizeof(iv))==0);
    uint8_t guard[16];
    memset(guard,0xa5,sizeof(guard));
    ok=ok && (hidea_cbc_encrypt_ex(&ctx,iv,guard,guard,15,false)==-1);
    ok=ok && (hidea_cbc_encrypt_ex(&ctx,iv,guard,guard,17,true)==-1);
    ok=ok && (hidea_cbc_encrypt_ex(NULL,iv,guard,guard,8,false)==-1);
    ok=ok && (hidea_cbc_encrypt_ex(&ctx,NULL,guard,guard,8,false)==-1);
    ok=ok && (hidea_cbc_encrypt_ex(&ctx,iv,NULL,guard,8,false)==-1);
    ok=ok && (hidea_cbc_encrypt_ex(&ctx,iv,guard,NULL,8,false)==-1);
    for(size_t i=0; i<sizeof(guard); i++)
    {
        if(guard[i]!=0xa5)
        {
            ok=false;
            break;
        }
    }
    printf("hcrypto idea cbc in-place: %s\r\n",ok?"ok":"failed");
    return ok;
}

static bool hidea_test_parameters(void)
{
    bool ok=true;
    {
        uint8_t key[16]= {0};
        uint8_t iv[8]= {0};
        uint8_t input[16]= {0};
        uint8_t output[16]= {0};
        hidea_key_t ctx;
        bool reject=(hidea_set_key(NULL,&ctx)!=0)
                    && (hidea_set_key(key,NULL)!=0);
        bool accept=(hidea_set_key(key,&ctx)==0);
        for(size_t length=1; length<32; length++)
        {
            if((length%HIDEA_BLOCK_SIZE)==0)
            {
                continue;
            }
            bool rejected=(hidea_cbc_encrypt_ex(&ctx,iv,input,output,length,true)!=0)
                          && (hidea_cbc_encrypt_ex(&ctx,iv,input,output,length,false)!=0);
            memset(output,0xA5,sizeof(output));
            hidea_cbc_encrypt(&ctx,iv,input,output,length,true);
            bool untouched=true;
            for(size_t i=0; i<sizeof(output); i++)
            {
                if(output[i]!=0xA5)
                {
                    untouched=false;
                }
            }
            if(!(rejected && untouched))
            {
                printf("hcrypto idea invalid length %d: failed\r\n",(int)length);
                ok=false;
            }
        }
        printf("hcrypto idea invalid argument: %s\r\n",(reject&&accept)?"ok":"failed");
        ok=(ok && reject && accept);
    }
    return ok;
}

int hidea_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;
    ok=(ok && hidea_test_ecb_kat());
    ok=(ok && hidea_test_cbc_kat());
    ok=(ok && hidea_test_cbc_inplace());
    ok=(ok && hidea_test_parameters());
    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hidea_test(argc,argv);
}
