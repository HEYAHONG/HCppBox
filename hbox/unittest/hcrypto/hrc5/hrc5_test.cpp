/*
 * hbox 单元测试
 * RC5-32/12已知答案、CBC多块、可变密钥长度与参数校验测试。
 * 向量来源: OpenSSL test/recipes/30-test_evp_data/evpciph_rc5.txt。
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "hbox.h"

static bool hrc5_test_hex(const char *hex,uint8_t *value,size_t value_length)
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

static bool hrc5_test_ecb_kat(void)
{
    static const struct
    {
        const char *key;
        const char *plain;
        const char *cipher;
    } vectors[]=
    {
        {"00000000000000000000000000000000","0000000000000000","21a5dbee154b8f6d"},
        {"00000000000000000000000000000000","000102030405060708090A0B0C0D0E0F","d9d37019aec1161b27d7ad56b21f0f42"},
        {"0000000000000000000000000000000000000000","000102030405060708090A0B0C0D0E0F","610084f3e141cbc5455b82e2d56da565"}
    };
    bool ok=true;
    for(size_t i=0; i<(sizeof(vectors)/sizeof(vectors[0])); i++)
    {
        uint8_t key[32];
        uint8_t plain[16];
        uint8_t expected[16];
        uint8_t cipher[16]= {0};
        uint8_t roundtrip[16]= {0};
        size_t key_length=strlen(vectors[i].key)/2;
        size_t plain_length=strlen(vectors[i].plain)/2;
        size_t cipher_length=strlen(vectors[i].cipher)/2;
        hrc5_key_t ctx;
        bool match=(key_length<=sizeof(key))
                   && (plain_length<=sizeof(plain))
                   && (cipher_length==plain_length)
                   && hrc5_test_hex(vectors[i].key,key,key_length)
                   && hrc5_test_hex(vectors[i].plain,plain,plain_length)
                   && hrc5_test_hex(vectors[i].cipher,expected,cipher_length)
                   && (hrc5_set_key(key,key_length,&ctx)==0);
        if(match)
        {
            for(size_t off=0; off<plain_length; off+=HRC5_BLOCK_SIZE)
            {
                hrc5_encrypt_block(&ctx,plain+off,cipher+off);
            }
            for(size_t off=0; off<cipher_length; off+=HRC5_BLOCK_SIZE)
            {
                hrc5_decrypt_block(&ctx,cipher+off,roundtrip+off);
            }
            match=(memcmp(cipher,expected,cipher_length)==0)
                  && (memcmp(roundtrip,plain,plain_length)==0);
        }
        printf("hcrypto rc5 ecb kat %d: %s\r\n",(int)i,match?"ok":"failed");
        ok=(ok && match);
    }
    return ok;
}

static bool hrc5_test_cbc_kat(void)
{
    static const struct
    {
        const char *key;
        const char *iv;
        const char *plain;
        const char *cipher;
    } vectors[]=
    {
        {"0102030405060708090A0B0C0D0E0F10","0102030405060708","000102030405060708090A0B0C0D0E0F","eeebae12d768ac9e5b3d6072a9c76c65"},
        {"0102030405060708090A0B0C0D0E0F1000000000","0102030405060708","000102030405060708090A0B0C0D0E0F","af64972111a80ec28871c51dd4bfe8de"}
    };
    bool ok=true;
    for(size_t i=0; i<(sizeof(vectors)/sizeof(vectors[0])); i++)
    {
        uint8_t key[32];
        uint8_t iv[8];
        uint8_t plain[16];
        uint8_t expected[16];
        uint8_t cipher[16]= {0};
        uint8_t roundtrip[16]= {0};
        size_t key_length=strlen(vectors[i].key)/2;
        hrc5_key_t ctx;
        bool match=(key_length<=sizeof(key))
                   && hrc5_test_hex(vectors[i].key,key,key_length)
                   && hrc5_test_hex(vectors[i].iv,iv,sizeof(iv))
                   && hrc5_test_hex(vectors[i].plain,plain,sizeof(plain))
                   && hrc5_test_hex(vectors[i].cipher,expected,sizeof(expected))
                   && (hrc5_set_key(key,key_length,&ctx)==0);
        if(match)
        {
            uint8_t iv_copy[8];
            memcpy(iv_copy,iv,sizeof(iv));
            match=(hrc5_cbc_encrypt_ex(&ctx,iv,plain,cipher,sizeof(plain),true)==0)
                  && (memcmp(cipher,expected,sizeof(expected))==0)
                  && (memcmp(iv,iv_copy,sizeof(iv))==0)
                  && (hrc5_cbc_encrypt_ex(&ctx,iv,cipher,roundtrip,sizeof(cipher),false)==0)
                  && (memcmp(roundtrip,plain,sizeof(plain))==0);
        }
        printf("hcrypto rc5 cbc kat %d: %s\r\n",(int)i,match?"ok":"failed");
        ok=(ok && match);
    }
    return ok;
}

static bool hrc5_test_cbc_inplace(void)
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
    hrc5_key_t ctx;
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
    ok=ok && (hrc5_set_key(key,sizeof(key),&ctx)==0);
    memcpy(iv_ref,iv,sizeof(iv));
    memcpy(iv_ip,iv,sizeof(iv));
    ok=ok && (hrc5_cbc_encrypt_ex(&ctx,iv_ref,plain,cipher,sizeof(plain),true)==0);
    memcpy(cipher_ip,plain,sizeof(plain));
    ok=ok && (hrc5_cbc_encrypt_ex(&ctx,iv_ip,cipher_ip,cipher_ip,sizeof(plain),true)==0);
    ok=ok && (memcmp(cipher,cipher_ip,sizeof(cipher))==0);
    memcpy(iv_ref,iv,sizeof(iv));
    memcpy(iv_ip,iv,sizeof(iv));
    ok=ok && (hrc5_cbc_encrypt_ex(&ctx,iv_ref,cipher,roundtrip,sizeof(cipher),false)==0);
    memcpy(roundtrip_ip,cipher,sizeof(cipher));
    ok=ok && (hrc5_cbc_encrypt_ex(&ctx,iv_ip,roundtrip_ip,roundtrip_ip,sizeof(cipher),false)==0);
    ok=ok && (memcmp(roundtrip_ip,roundtrip,sizeof(roundtrip))==0)
       && (memcmp(roundtrip,plain,sizeof(plain))==0)
       && (memcmp(roundtrip_ip,plain,sizeof(plain))==0)
       && (memcmp(iv_ip,iv,sizeof(iv))==0);
    uint8_t guard[16];
    memset(guard,0xa5,sizeof(guard));
    ok=ok && (hrc5_cbc_encrypt_ex(&ctx,iv,guard,guard,15,false)==-1);
    ok=ok && (hrc5_cbc_encrypt_ex(&ctx,iv,guard,guard,17,true)==-1);
    ok=ok && (hrc5_cbc_encrypt_ex(NULL,iv,guard,guard,8,false)==-1);
    ok=ok && (hrc5_cbc_encrypt_ex(&ctx,NULL,guard,guard,8,false)==-1);
    ok=ok && (hrc5_cbc_encrypt_ex(&ctx,iv,NULL,guard,8,false)==-1);
    ok=ok && (hrc5_cbc_encrypt_ex(&ctx,iv,guard,NULL,8,false)==-1);
    for(size_t i=0; i<sizeof(guard); i++)
    {
        if(guard[i]!=0xa5)
        {
            ok=false;
            break;
        }
    }
    printf("hcrypto rc5 cbc in-place: %s\r\n",ok?"ok":"failed");
    return ok;
}

static bool hrc5_test_parameters(void)
{
    bool ok=true;
    {
        uint8_t key[256];
        uint8_t iv[8]= {0};
        uint8_t input[16]= {0};
        uint8_t output[16]= {0};
        hrc5_key_t ctx;
        memset(key,0x11,sizeof(key));
        bool reject=(hrc5_set_key(key,HRC5_MIN_KEY_SIZE-1,&ctx)!=0)
                    && (hrc5_set_key(key,HRC5_MAX_KEY_SIZE+1,&ctx)!=0)
                    && (hrc5_set_key(NULL,sizeof(key),&ctx)!=0)
                    && (hrc5_set_key(key,sizeof(key),NULL)!=0);
        bool accept=(hrc5_set_key(key,HRC5_MIN_KEY_SIZE,&ctx)==0)
                    && (hrc5_set_key(key,HRC5_MAX_KEY_SIZE,&ctx)==0);
        for(size_t length=1; length<32; length++)
        {
            if((length%HRC5_BLOCK_SIZE)==0)
            {
                continue;
            }
            bool rejected=(hrc5_cbc_encrypt_ex(&ctx,iv,input,output,length,true)!=0)
                          && (hrc5_cbc_encrypt_ex(&ctx,iv,input,output,length,false)!=0);
            memset(output,0xA5,sizeof(output));
            hrc5_cbc_encrypt(&ctx,iv,input,output,length,true);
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
                printf("hcrypto rc5 invalid length %d: failed\r\n",(int)length);
                ok=false;
            }
        }
        printf("hcrypto rc5 invalid key length: %s\r\n",(reject&&accept)?"ok":"failed");
        ok=(ok && reject && accept);
    }
    return ok;
}

int hrc5_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;
    ok=(ok && hrc5_test_ecb_kat());
    ok=(ok && hrc5_test_cbc_kat());
    ok=(ok && hrc5_test_cbc_inplace());
    ok=(ok && hrc5_test_parameters());
    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hrc5_test(argc,argv);
}
