/*
 * hbox 单元测试
 * DES/3DES 已知向量与CBC长度、IV语义测试。
 */
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "hbox.h"

static bool hdes_test_hex(const char *hex,uint8_t *value,size_t value_length)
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

static bool hdes_test_ecb_kat(void)
{
    static const struct
    {
        const char *key;
        const char *plain;
        const char *cipher;
    } vectors[]=
    {
        {"0000000000000000","0000000000000000","8CA64DE9C1B123A7"},
        {"FFFFFFFFFFFFFFFF","FFFFFFFFFFFFFFFF","7359B2163E4EDC58"},
        {"3000000000000000","1000000000000001","958E6E627A05557B"},
        {"1111111111111111","1111111111111111","F40379AB9E0EC533"},
        {"0123456789ABCDEF","1111111111111111","17668DFC7292532D"}
    };
    bool ok=true;
    for(size_t i=0; i<(sizeof(vectors)/sizeof(vectors[0])); i++)
    {
        uint8_t key[8];
        uint8_t plain[8];
        uint8_t expected[8];
        uint8_t cipher[8]={0};
        uint8_t roundtrip[8]={0};
        hdes_key_t ctx;
        bool match=hdes_test_hex(vectors[i].key,key,sizeof(key))
                   && hdes_test_hex(vectors[i].plain,plain,sizeof(plain))
                   && hdes_test_hex(vectors[i].cipher,expected,sizeof(expected))
                   && (hdes_set_key(key,&ctx)==0);
        if(match)
        {
            hdes_encrypt_block(&ctx,plain,cipher);
            hdes_decrypt_block(&ctx,cipher,roundtrip);
            match=(memcmp(cipher,expected,sizeof(expected))==0) && (memcmp(roundtrip,plain,sizeof(plain))==0);
        }
        printf("hcrypto des ecb kat %d: %s\r\n",(int)i,match?"ok":"failed");
        if(!match)
        {
            ok=false;
        }
    }
    return ok;
}

static bool hdes_test_cbc_kat(void)
{
    bool ok=true;
    {
        uint8_t key[8];
        uint8_t iv[8];
        uint8_t plain[8];
        uint8_t expected[8];
        uint8_t cipher[8]={0};
        uint8_t roundtrip[8]={0};
        hdes_key_t ctx;
        bool match=hdes_test_hex("0123456789abcdef",key,sizeof(key))
                   && hdes_test_hex("1234567890abcdef",iv,sizeof(iv))
                   && hdes_test_hex("4e6f772069732074",plain,sizeof(plain))
                   && hdes_test_hex("e5c7cdde872bf27c",expected,sizeof(expected))
                   && (hdes_set_key(key,&ctx)==0);
        if(match)
        {
            uint8_t iv_copy[8];
            memcpy(iv_copy,iv,sizeof(iv));
            match=(hdes_cbc_encrypt_ex(&ctx,iv,plain,cipher,sizeof(plain),true)==0)
                  && (memcmp(cipher,expected,sizeof(expected))==0)
                  && (memcmp(iv,iv_copy,sizeof(iv))==0)
                  && (hdes_cbc_encrypt_ex(&ctx,iv,cipher,roundtrip,sizeof(cipher),false)==0)
                  && (memcmp(roundtrip,plain,sizeof(plain))==0);
        }
        printf("hcrypto des cbc kat: %s\r\n",match?"ok":"failed");
        ok=(ok && match);
    }
    {
        uint8_t key[24];
        uint8_t plain[32];
        uint8_t expected[32];
        uint8_t cipher[32]={0};
        uint8_t roundtrip[32]={0};
        hdes3_key_t ctx;
        bool match=hdes_test_hex("0123456789abcdeff1e0d3c2b5a49786fedcba9876543210",key,sizeof(key))
                   && hdes_test_hex("37363534333231204E6F77206973207468652074696D6520666F722000000000",plain,sizeof(plain))
                   && hdes_test_hex("62c10cc9efbf15aaa5ae2e487b690e56d8b1dfb8f5c5b293855e77dd9024b1b1",expected,sizeof(expected))
                   && (hdes3_set_key_ede(key,&ctx)==0);
        if(match)
        {
            for(size_t i=0; i<sizeof(plain); i+=8)
            {
                hdes3_encrypt_block(&ctx,plain+i,cipher+i);
                hdes3_decrypt_block(&ctx,cipher+i,roundtrip+i);
            }
            match=(memcmp(cipher,expected,sizeof(expected))==0) && (memcmp(roundtrip,plain,sizeof(plain))==0);
        }
        printf("hcrypto 3des ecb kat: %s\r\n",match?"ok":"failed");
        ok=(ok && match);
    }
    {
        uint8_t key[24];
        uint8_t iv[8];
        uint8_t plain[32];
        uint8_t expected[32];
        uint8_t cipher[32]={0};
        uint8_t roundtrip[32]={0};
        hdes3_key_t ctx;
        bool match=hdes_test_hex("0123456789abcdeff1e0d3c2b5a49786fedcba9876543210",key,sizeof(key))
                   && hdes_test_hex("fedcba9876543210",iv,sizeof(iv))
                   && hdes_test_hex("37363534333231204E6F77206973207468652074696D6520666F722000000000",plain,sizeof(plain))
                   && hdes_test_hex("3FE301C962AC01D02213763C1CBD4CDC799657C064ECF5D41C673812CFDE9675",expected,sizeof(expected))
                   && (hdes3_set_key_ede(key,&ctx)==0);
        if(match)
        {
            match=(hdes3_cbc_encrypt_ex(&ctx,iv,plain,cipher,sizeof(plain),true)==0)
                  && (memcmp(cipher,expected,sizeof(expected))==0)
                  && (hdes3_cbc_encrypt_ex(&ctx,iv,cipher,roundtrip,sizeof(cipher),false)==0)
                  && (memcmp(roundtrip,plain,sizeof(plain))==0);
        }
        printf("hcrypto 3des cbc kat: %s\r\n",match?"ok":"failed");
        ok=(ok && match);
    }
    return ok;
}

static bool hdes_test_cbc_inplace(void)
{
    bool ok=true;
    uint8_t key[8];
    uint8_t key3[24];
    uint8_t iv[8];
    uint8_t plain[32];
    uint8_t cipher[32]= {0};
    uint8_t cipher_ip[32]= {0};
    uint8_t roundtrip[32]= {0};
    uint8_t roundtrip_ip[32]= {0};
    uint8_t iv_ref[8];
    uint8_t iv_ip[8];
    hdes_key_t ctx;
    hdes3_key_t ctx3;
    ok=hdes_test_hex("0123456789abcdef",key,sizeof(key))
       && hdes_test_hex("0123456789abcdeff1e0d3c2b5a49786fedcba9876543210",key3,sizeof(key3))
       && (hdes_set_key(key,&ctx)==0)
       && (hdes3_set_key_ede(key3,&ctx3)==0);
    for(size_t i=0; i<sizeof(iv); i++)
    {
        iv[i]=(uint8_t)(0x40+i);
    }
    for(size_t i=0; i<sizeof(plain); i++)
    {
        plain[i]=(uint8_t)(i*0x1d+0x51);
    }
    /* DES-CBC：4块原地加解密与非原地结果逐字节一致。 */
    memcpy(iv_ref,iv,sizeof(iv));
    memcpy(iv_ip,iv,sizeof(iv));
    ok=ok && (hdes_cbc_encrypt_ex(&ctx,iv_ref,plain,cipher,sizeof(plain),true)==0);
    memcpy(cipher_ip,plain,sizeof(plain));
    ok=ok && (hdes_cbc_encrypt_ex(&ctx,iv_ip,cipher_ip,cipher_ip,sizeof(plain),true)==0);
    ok=ok && (memcmp(cipher,cipher_ip,sizeof(cipher))==0);
    memcpy(iv_ref,iv,sizeof(iv));
    memcpy(iv_ip,iv,sizeof(iv));
    ok=ok && (hdes_cbc_encrypt_ex(&ctx,iv_ref,cipher,roundtrip,sizeof(cipher),false)==0);
    memcpy(roundtrip_ip,cipher,sizeof(cipher));
    ok=ok && (hdes_cbc_encrypt_ex(&ctx,iv_ip,roundtrip_ip,roundtrip_ip,sizeof(cipher),false)==0);
    ok=ok && (memcmp(roundtrip_ip,roundtrip,sizeof(roundtrip))==0)
       && (memcmp(roundtrip,plain,sizeof(plain))==0)
       && (memcmp(roundtrip_ip,plain,sizeof(plain))==0)
       && (memcmp(iv_ip,iv,sizeof(iv))==0);
    /* 3DES-CBC：4块原地加解密与非原地结果逐字节一致。 */
    memset(cipher,0,sizeof(cipher));
    memset(cipher_ip,0,sizeof(cipher_ip));
    memset(roundtrip,0,sizeof(roundtrip));
    memset(roundtrip_ip,0,sizeof(roundtrip_ip));
    memcpy(iv_ref,iv,sizeof(iv));
    memcpy(iv_ip,iv,sizeof(iv));
    ok=ok && (hdes3_cbc_encrypt_ex(&ctx3,iv_ref,plain,cipher,sizeof(plain),true)==0);
    memcpy(cipher_ip,plain,sizeof(plain));
    ok=ok && (hdes3_cbc_encrypt_ex(&ctx3,iv_ip,cipher_ip,cipher_ip,sizeof(plain),true)==0);
    ok=ok && (memcmp(cipher,cipher_ip,sizeof(cipher))==0);
    memcpy(iv_ref,iv,sizeof(iv));
    memcpy(iv_ip,iv,sizeof(iv));
    ok=ok && (hdes3_cbc_encrypt_ex(&ctx3,iv_ref,cipher,roundtrip,sizeof(cipher),false)==0);
    memcpy(roundtrip_ip,cipher,sizeof(cipher));
    ok=ok && (hdes3_cbc_encrypt_ex(&ctx3,iv_ip,roundtrip_ip,roundtrip_ip,sizeof(cipher),false)==0);
    ok=ok && (memcmp(roundtrip_ip,roundtrip,sizeof(roundtrip))==0)
       && (memcmp(roundtrip,plain,sizeof(plain))==0)
       && (memcmp(roundtrip_ip,plain,sizeof(plain))==0)
       && (memcmp(iv_ip,iv,sizeof(iv))==0);
    printf("hcrypto des/3des cbc in-place: %s\r\n",ok?"ok":"failed");
    return ok;
}

static bool hdes_test_invalid_length(void)
{
    bool ok=true;
    uint8_t key[8];
    uint8_t key3[24];
    uint8_t iv[8];
    uint8_t input[16];
    uint8_t output[16];
    hdes_key_t ctx;
    hdes3_key_t ctx3;
    memset(key,0x11,sizeof(key));
    memset(key3,0x22,sizeof(key3));
    memset(iv,0x33,sizeof(iv));
    memset(input,0x44,sizeof(input));
    bool setup=hdes_test_hex("0123456789ABCDEF",key,sizeof(key))
               && hdes_test_hex("0123456789abcdeff1e0d3c2b5a49786fedcba9876543210",key3,sizeof(key3))
               && (hdes_set_key(key,&ctx)==0)
               && (hdes3_set_key_ede(key3,&ctx3)==0);
    ok=(ok && setup);
    for(size_t length=1; length<16; length++)
    {
        if((length%HDES_BLOCK_SIZE)==0)
        {
            continue;
        }
        bool des_reject=(hdes_cbc_encrypt_ex(&ctx,iv,input,output,length,true)!=0)
                        && (hdes_cbc_encrypt_ex(&ctx,iv,input,output,length,false)!=0);
        bool des3_reject=(hdes3_cbc_encrypt_ex(&ctx3,iv,input,output,length,true)!=0)
                         && (hdes3_cbc_encrypt_ex(&ctx3,iv,input,output,length,false)!=0);
        /* 旧API不得越界读写，同时不得改动输出。 */
        memset(output,0xA5,sizeof(output));
        hdes_cbc_encrypt(&ctx,iv,input,output,length,true);
        bool untouched=true;
        for(size_t i=0; i<sizeof(output); i++)
        {
            if(output[i]!=0xA5)
            {
                untouched=false;
            }
        }
        if(!(des_reject && des3_reject && untouched))
        {
            printf("hcrypto des invalid length %d: failed\r\n",(int)length);
            ok=false;
        }
    }
    bool valid_des=(hdes_cbc_encrypt_ex(&ctx,iv,input,output,8,true)==0)
                   && (hdes_cbc_encrypt_ex(&ctx,iv,input,output,16,true)==0);
    bool valid_des3=(hdes3_cbc_encrypt_ex(&ctx3,iv,input,output,8,true)==0)
                    && (hdes3_cbc_encrypt_ex(&ctx3,iv,input,output,16,true)==0);
    ok=(ok && valid_des && valid_des3);
    printf("hcrypto des invalid length 1..15: %s\r\n",ok?"ok":"failed");
    return ok;
}

int hdes_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;
    ok=(ok && hdes_test_ecb_kat());
    ok=(ok && hdes_test_cbc_kat());
    ok=(ok && hdes_test_cbc_inplace());
    ok=(ok && hdes_test_invalid_length());
    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hdes_test(argc,argv);
}
