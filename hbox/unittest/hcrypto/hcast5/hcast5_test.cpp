/*
 * hbox 单元测试
 * CAST5已知答案、CBC多块与短密钥路径测试。
 * 向量来源: OpenSSL test/recipes/30-test_evp_data/evpciph_cast5.txt，
 * ECB向量由OpenSSL legacy provider生成。
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "hbox.h"

static bool hcast5_test_hex(const char *hex,uint8_t *value,size_t value_length)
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

static bool hcast5_test_ecb_kat(void)
{
    static const struct
    {
        const char *key;
        const char *plain;
        const char *cipher;
    } vectors[]=
    {
        {"1f8e4973953f3fb0bd6b16662e9a3c17","45cf12964fc824ab76616ae2f4bf0822","ee8b5e898533daad0dc2ebdbb4fdc063"},
        {"b7f3c9576e12dd0db63e8f8fac2b9a39","9ac19954ce1319b3","03ef1293d3af57b8"}
    };
    bool ok=true;
    for(size_t i=0; i<(sizeof(vectors)/sizeof(vectors[0])); i++)
    {
        uint8_t key[16];
        uint8_t plain[16];
        uint8_t expected[16];
        uint8_t cipher[16]= {0};
        uint8_t roundtrip[16]= {0};
        size_t plain_length=strlen(vectors[i].plain)/2;
        size_t cipher_length=strlen(vectors[i].cipher)/2;
        hcast5_key_t ctx;
        bool match=(plain_length<=sizeof(plain))
                   && (cipher_length==plain_length)
                   && hcast5_test_hex(vectors[i].key,key,sizeof(key))
                   && hcast5_test_hex(vectors[i].plain,plain,plain_length)
                   && hcast5_test_hex(vectors[i].cipher,expected,cipher_length)
                   && (hcast5_set_key(key,sizeof(key),&ctx)==0);
        if(match)
        {
            for(size_t off=0; off<plain_length; off+=HCAST5_BLOCK_SIZE)
            {
                hcast5_encrypt_block(&ctx,plain+off,cipher+off);
            }
            for(size_t off=0; off<cipher_length; off+=HCAST5_BLOCK_SIZE)
            {
                hcast5_decrypt_block(&ctx,cipher+off,roundtrip+off);
            }
            match=(memcmp(cipher,expected,cipher_length)==0)
                  && (memcmp(roundtrip,plain,plain_length)==0);
        }
        printf("hcrypto cast5 ecb kat %d: %s\r\n",(int)i,match?"ok":"failed");
        ok=(ok && match);
    }
    return ok;
}

static bool hcast5_test_cbc_kat(void)
{
    static const char key_hex[]="0700d603a1c514e46b6191ba430a3a0c";
    static const char iv_hex[]="aad1583cd91365e3";
    static const char plain_hex[]="068b25c7bfb1f8bdd4cfc908f69dffc5ddc726a197f0e5f720f730393279be91";
    static const char cipher_hex[]="f5ce00a3ba73e5a289789783c34787e11d27859beac26bb53dc732f03c80c548";
    uint8_t key[16];
    uint8_t iv[8];
    uint8_t plain[32];
    uint8_t expected[32];
    uint8_t cipher[32]= {0};
    uint8_t roundtrip[32]= {0};
    hcast5_key_t ctx;
    bool match=hcast5_test_hex(key_hex,key,sizeof(key))
               && hcast5_test_hex(iv_hex,iv,sizeof(iv))
               && hcast5_test_hex(plain_hex,plain,sizeof(plain))
               && hcast5_test_hex(cipher_hex,expected,sizeof(expected))
               && (hcast5_set_key(key,sizeof(key),&ctx)==0);
    if(match)
    {
        uint8_t iv_copy[8];
        memcpy(iv_copy,iv,sizeof(iv));
        match=(hcast5_cbc_encrypt_ex(&ctx,iv,plain,cipher,sizeof(plain),true)==0)
              && (memcmp(cipher,expected,sizeof(expected))==0)
              && (memcmp(iv,iv_copy,sizeof(iv))==0)
              && (hcast5_cbc_encrypt_ex(&ctx,iv,cipher,roundtrip,sizeof(cipher),false)==0)
              && (memcmp(roundtrip,plain,sizeof(plain))==0);
    }
    printf("hcrypto cast5 cbc kat: %s\r\n",match?"ok":"failed");
    return match;
}

static bool hcast5_test_short_key(void)
{
    static const size_t lengths[]= {5,10,11,16};
    uint8_t key[16];
    uint8_t plain[16];
    uint8_t cipher[16];
    uint8_t roundtrip[16];
    memset(key,0x5A,sizeof(key));
    memset(plain,0x3C,sizeof(plain));
    bool ok=true;
    for(size_t i=0; i<(sizeof(lengths)/sizeof(lengths[0])); i++)
    {
        hcast5_key_t ctx;
        bool match=(hcast5_set_key(key,lengths[i],&ctx)==0);
        if(match)
        {
            hcast5_cbc_encrypt_ex(&ctx,(const uint8_t *)"12345678",plain,cipher,sizeof(plain),true);
            hcast5_cbc_encrypt_ex(&ctx,(const uint8_t *)"12345678",cipher,roundtrip,sizeof(cipher),false);
            match=(memcmp(roundtrip,plain,sizeof(plain))==0);
        }
        printf("hcrypto cast5 key length %d: %s\r\n",(int)lengths[i],match?"ok":"failed");
        ok=(ok && match);
    }
    return ok;
}

static bool hcast5_test_cbc_inplace(void)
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
    hcast5_key_t ctx;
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
    ok=ok && (hcast5_set_key(key,sizeof(key),&ctx)==0);
    memcpy(iv_ref,iv,sizeof(iv));
    memcpy(iv_ip,iv,sizeof(iv));
    ok=ok && (hcast5_cbc_encrypt_ex(&ctx,iv_ref,plain,cipher,sizeof(plain),true)==0);
    memcpy(cipher_ip,plain,sizeof(plain));
    ok=ok && (hcast5_cbc_encrypt_ex(&ctx,iv_ip,cipher_ip,cipher_ip,sizeof(plain),true)==0);
    ok=ok && (memcmp(cipher,cipher_ip,sizeof(cipher))==0);
    memcpy(iv_ref,iv,sizeof(iv));
    memcpy(iv_ip,iv,sizeof(iv));
    ok=ok && (hcast5_cbc_encrypt_ex(&ctx,iv_ref,cipher,roundtrip,sizeof(cipher),false)==0);
    memcpy(roundtrip_ip,cipher,sizeof(cipher));
    ok=ok && (hcast5_cbc_encrypt_ex(&ctx,iv_ip,roundtrip_ip,roundtrip_ip,sizeof(cipher),false)==0);
    ok=ok && (memcmp(roundtrip_ip,roundtrip,sizeof(roundtrip))==0)
       && (memcmp(roundtrip,plain,sizeof(plain))==0)
       && (memcmp(roundtrip_ip,plain,sizeof(plain))==0)
       && (memcmp(iv_ip,iv,sizeof(iv))==0);
    uint8_t guard[16];
    memset(guard,0xa5,sizeof(guard));
    ok=ok && (hcast5_cbc_encrypt_ex(&ctx,iv,guard,guard,15,false)==-1);
    ok=ok && (hcast5_cbc_encrypt_ex(&ctx,iv,guard,guard,17,true)==-1);
    ok=ok && (hcast5_cbc_encrypt_ex(NULL,iv,guard,guard,8,false)==-1);
    ok=ok && (hcast5_cbc_encrypt_ex(&ctx,NULL,guard,guard,8,false)==-1);
    ok=ok && (hcast5_cbc_encrypt_ex(&ctx,iv,NULL,guard,8,false)==-1);
    ok=ok && (hcast5_cbc_encrypt_ex(&ctx,iv,guard,NULL,8,false)==-1);
    for(size_t i=0; i<sizeof(guard); i++)
    {
        if(guard[i]!=0xa5)
        {
            ok=false;
            break;
        }
    }
    printf("hcrypto cast5 cbc in-place: %s\r\n",ok?"ok":"failed");
    return ok;
}

static bool hcast5_test_parameters(void)
{
    bool ok=true;
    {
        uint8_t key[32];
        uint8_t iv[8]= {0};
        uint8_t input[16]= {0};
        uint8_t output[16]= {0};
        hcast5_key_t ctx;
        memset(key,0x11,sizeof(key));
        bool reject=(hcast5_set_key(key,HCAST5_MIN_KEY_SIZE-1,&ctx)!=0)
                    && (hcast5_set_key(key,HCAST5_MAX_KEY_SIZE+1,&ctx)!=0)
                    && (hcast5_set_key(NULL,sizeof(key),&ctx)!=0)
                    && (hcast5_set_key(key,sizeof(key),NULL)!=0);
        bool accept=(hcast5_set_key(key,HCAST5_MIN_KEY_SIZE,&ctx)==0)
                    && (hcast5_set_key(key,HCAST5_MAX_KEY_SIZE,&ctx)==0);
        for(size_t length=1; length<32; length++)
        {
            if((length%HCAST5_BLOCK_SIZE)==0)
            {
                continue;
            }
            bool rejected=(hcast5_cbc_encrypt_ex(&ctx,iv,input,output,length,true)!=0)
                          && (hcast5_cbc_encrypt_ex(&ctx,iv,input,output,length,false)!=0);
            memset(output,0xA5,sizeof(output));
            hcast5_cbc_encrypt(&ctx,iv,input,output,length,true);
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
                printf("hcrypto cast5 invalid length %d: failed\r\n",(int)length);
                ok=false;
            }
        }
        printf("hcrypto cast5 invalid key length: %s\r\n",(reject&&accept)?"ok":"failed");
        ok=(ok && reject && accept);
    }
    return ok;
}

int hcast5_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;
    ok=(ok && hcast5_test_ecb_kat());
    ok=(ok && hcast5_test_cbc_kat());
    ok=(ok && hcast5_test_cbc_inplace());
    ok=(ok && hcast5_test_short_key());
    ok=(ok && hcast5_test_parameters());
    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hcast5_test(argc,argv);
}
