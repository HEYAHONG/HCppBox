/*
 * hbox 单元测试
 * Blowfish已知答案、CBC多块与参数校验测试。
 * 向量来源: OpenSSL test/recipes/30-test_evp_data/evpciph_bf.txt，
 * ECB多块向量与CBC多块向量由OpenSSL legacy provider生成。
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "hbox.h"

static bool hblowfish_test_hex(const char *hex,uint8_t *value,size_t value_length)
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

static bool hblowfish_test_ecb_kat(void)
{
    static const struct
    {
        const char *key;
        const char *plain;
        const char *cipher;
    } vectors[]=
    {
        {"000102030405060708090a0b0c0d0e0f","0f0e0c0d0b0a09080706050403020100","079590e0010626685653b9b6c2a406e0"},
        {"000102030405060708090a0b0c0d0e0f00000000","0f0e0c0d0b0a09080706050403020100","7a0fe3734ad4785b49e59296b7861789"},
        {"000102030405060708090a0b0c0d0e0f","0f0e0c0d0b0a090807060504030201001122334455667788","079590e0010626685653b9b6c2a406e0451e357077f8c14a"}
    };
    bool ok=true;
    for(size_t i=0; i<(sizeof(vectors)/sizeof(vectors[0])); i++)
    {
        uint8_t key[32];
        uint8_t plain[32];
        uint8_t expected[32];
        uint8_t cipher[32]= {0};
        uint8_t roundtrip[32]= {0};
        size_t key_length=strlen(vectors[i].key)/2;
        size_t plain_length=strlen(vectors[i].plain)/2;
        size_t cipher_length=strlen(vectors[i].cipher)/2;
        hblowfish_key_t ctx;
        bool match=(key_length<=sizeof(key))
                   && (plain_length<=sizeof(plain))
                   && (cipher_length==plain_length)
                   && hblowfish_test_hex(vectors[i].key,key,key_length)
                   && hblowfish_test_hex(vectors[i].plain,plain,plain_length)
                   && hblowfish_test_hex(vectors[i].cipher,expected,cipher_length)
                   && (hblowfish_set_key(key,key_length,&ctx)==0);
        if(match)
        {
            for(size_t off=0; off<plain_length; off+=HBLOWFISH_BLOCK_SIZE)
            {
                hblowfish_encrypt_block(&ctx,plain+off,cipher+off);
            }
            for(size_t off=0; off<cipher_length; off+=HBLOWFISH_BLOCK_SIZE)
            {
                hblowfish_decrypt_block(&ctx,cipher+off,roundtrip+off);
            }
            match=(memcmp(cipher,expected,cipher_length)==0)
                  && (memcmp(roundtrip,plain,plain_length)==0);
        }
        printf("hcrypto blowfish ecb kat %d: %s\r\n",(int)i,match?"ok":"failed");
        ok=(ok && match);
    }
    return ok;
}

static bool hblowfish_test_cbc_kat(void)
{
    static const char key_hex[]="000102030405060708090a0b0c0d0e0f";
    static const char iv_hex[]="0101010101010101";
    static const char plain_hex[]="0f0e0c0d0b0a09080706050403020100112233445566778899aabbccddeeff00";
    static const char cipher_hex[]="39c65006742b62a49f7a40ff69749c0a2a682b801741de0bcaeb8ab0910ba3a2";
    uint8_t key[16];
    uint8_t iv[8];
    uint8_t plain[32];
    uint8_t expected[32];
    uint8_t cipher[32]= {0};
    uint8_t roundtrip[32]= {0};
    hblowfish_key_t ctx;
    bool match=hblowfish_test_hex(key_hex,key,sizeof(key))
               && hblowfish_test_hex(iv_hex,iv,sizeof(iv))
               && hblowfish_test_hex(plain_hex,plain,sizeof(plain))
               && hblowfish_test_hex(cipher_hex,expected,sizeof(expected))
               && (hblowfish_set_key(key,sizeof(key),&ctx)==0);
    if(match)
    {
        uint8_t iv_copy[8];
        memcpy(iv_copy,iv,sizeof(iv));
        match=(hblowfish_cbc_encrypt_ex(&ctx,iv,plain,cipher,sizeof(plain),true)==0)
              && (memcmp(cipher,expected,sizeof(expected))==0)
              && (memcmp(iv,iv_copy,sizeof(iv))==0)
              && (hblowfish_cbc_encrypt_ex(&ctx,iv,cipher,roundtrip,sizeof(cipher),false)==0)
              && (memcmp(roundtrip,plain,sizeof(plain))==0);
    }
    printf("hcrypto blowfish cbc kat: %s\r\n",match?"ok":"failed");
    return match;
}

static bool hblowfish_test_cbc_inplace(void)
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
    hblowfish_key_t ctx;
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
    ok=ok && (hblowfish_set_key(key,sizeof(key),&ctx)==0);
    memcpy(iv_ref,iv,sizeof(iv));
    memcpy(iv_ip,iv,sizeof(iv));
    ok=ok && (hblowfish_cbc_encrypt_ex(&ctx,iv_ref,plain,cipher,sizeof(plain),true)==0);
    memcpy(cipher_ip,plain,sizeof(plain));
    ok=ok && (hblowfish_cbc_encrypt_ex(&ctx,iv_ip,cipher_ip,cipher_ip,sizeof(plain),true)==0);
    ok=ok && (memcmp(cipher,cipher_ip,sizeof(cipher))==0);
    memcpy(iv_ref,iv,sizeof(iv));
    memcpy(iv_ip,iv,sizeof(iv));
    ok=ok && (hblowfish_cbc_encrypt_ex(&ctx,iv_ref,cipher,roundtrip,sizeof(cipher),false)==0);
    memcpy(roundtrip_ip,cipher,sizeof(cipher));
    ok=ok && (hblowfish_cbc_encrypt_ex(&ctx,iv_ip,roundtrip_ip,roundtrip_ip,sizeof(cipher),false)==0);
    ok=ok && (memcmp(roundtrip_ip,roundtrip,sizeof(roundtrip))==0)
       && (memcmp(roundtrip,plain,sizeof(plain))==0)
       && (memcmp(roundtrip_ip,plain,sizeof(plain))==0)
       && (memcmp(iv_ip,iv,sizeof(iv))==0);
    uint8_t guard[16];
    memset(guard,0xa5,sizeof(guard));
    ok=ok && (hblowfish_cbc_encrypt_ex(&ctx,iv,guard,guard,15,false)==-1);
    ok=ok && (hblowfish_cbc_encrypt_ex(&ctx,iv,guard,guard,17,true)==-1);
    ok=ok && (hblowfish_cbc_encrypt_ex(NULL,iv,guard,guard,8,false)==-1);
    ok=ok && (hblowfish_cbc_encrypt_ex(&ctx,NULL,guard,guard,8,false)==-1);
    ok=ok && (hblowfish_cbc_encrypt_ex(&ctx,iv,NULL,guard,8,false)==-1);
    ok=ok && (hblowfish_cbc_encrypt_ex(&ctx,iv,guard,NULL,8,false)==-1);
    for(size_t i=0; i<sizeof(guard); i++)
    {
        if(guard[i]!=0xa5)
        {
            ok=false;
            break;
        }
    }
    printf("hcrypto blowfish cbc in-place: %s\r\n",ok?"ok":"failed");
    return ok;
}

static bool hblowfish_test_parameters(void)
{
    bool ok=true;
    {
        uint8_t key[64];
        uint8_t iv[8]= {0};
        uint8_t input[16]= {0};
        uint8_t output[16]= {0};
        hblowfish_key_t ctx;
        memset(key,0x11,sizeof(key));
        bool reject=(hblowfish_set_key(key,HBLOWFISH_MIN_KEY_SIZE-1,&ctx)!=0)
                    && (hblowfish_set_key(key,HBLOWFISH_MAX_KEY_SIZE+1,&ctx)!=0)
                    && (hblowfish_set_key(NULL,sizeof(key),&ctx)!=0)
                    && (hblowfish_set_key(key,sizeof(key),NULL)!=0);
        bool accept=(hblowfish_set_key(key,HBLOWFISH_MIN_KEY_SIZE,&ctx)==0)
                    && (hblowfish_set_key(key,HBLOWFISH_MAX_KEY_SIZE,&ctx)==0);
        for(size_t length=1; length<32; length++)
        {
            if((length%HBLOWFISH_BLOCK_SIZE)==0)
            {
                continue;
            }
            bool rejected=(hblowfish_cbc_encrypt_ex(&ctx,iv,input,output,length,true)!=0)
                          && (hblowfish_cbc_encrypt_ex(&ctx,iv,input,output,length,false)!=0);
            memset(output,0xA5,sizeof(output));
            hblowfish_cbc_encrypt(&ctx,iv,input,output,length,true);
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
                printf("hcrypto blowfish invalid length %d: failed\r\n",(int)length);
                ok=false;
            }
        }
        printf("hcrypto blowfish invalid key length: %s\r\n",(reject&&accept)?"ok":"failed");
        ok=(ok && reject && accept);
    }
    return ok;
}

int hblowfish_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;
    ok=(ok && hblowfish_test_ecb_kat());
    ok=(ok && hblowfish_test_cbc_kat());
    ok=(ok && hblowfish_test_cbc_inplace());
    ok=(ok && hblowfish_test_parameters());
    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hblowfish_test(argc,argv);
}
