/*
 * hbox 单元测试
 * SEED已知答案、CBC多块与参数校验测试。
 * 向量来源: OpenSSL test/recipes/30-test_evp_data/evpciph_seed.txt。
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "hbox.h"

static bool hseed_test_hex(const char *hex,uint8_t *value,size_t value_length)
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

static bool hseed_test_ecb_kat(void)
{
    static const struct
    {
        const char *key;
        const char *plain;
        const char *cipher;
    } vectors[]=
    {
        {"00000000000000000000000000000000","000102030405060708090A0B0C0D0E0F","5EBAC6E0054E166819AFF1CC6D346CDB"},
        {"000102030405060708090A0B0C0D0E0F","00000000000000000000000000000000","C11F22F20140505084483597E4370F43"},
        {"00000000000000000000000000000000","000102030405060708090A0B0C0D0E0F00000000000000000000000000000000","5EBAC6E0054E166819AFF1CC6D346CDB90699DE47893701E7511196BE312AF92"}
    };
    bool ok=true;
    for(size_t i=0; i<(sizeof(vectors)/sizeof(vectors[0])); i++)
    {
        uint8_t key[16];
        uint8_t plain[32];
        uint8_t expected[32];
        uint8_t cipher[32]= {0};
        uint8_t roundtrip[32]= {0};
        size_t plain_length=strlen(vectors[i].plain)/2;
        size_t cipher_length=strlen(vectors[i].cipher)/2;
        hseed_key_t ctx;
        bool match=(plain_length<=sizeof(plain))
                   && (cipher_length==plain_length)
                   && hseed_test_hex(vectors[i].key,key,sizeof(key))
                   && hseed_test_hex(vectors[i].plain,plain,plain_length)
                   && hseed_test_hex(vectors[i].cipher,expected,cipher_length)
                   && (hseed_set_key(key,&ctx)==0);
        if(match)
        {
            for(size_t off=0; off<plain_length; off+=HSEED_BLOCK_SIZE)
            {
                hseed_encrypt_block(&ctx,plain+off,cipher+off);
            }
            for(size_t off=0; off<cipher_length; off+=HSEED_BLOCK_SIZE)
            {
                hseed_decrypt_block(&ctx,cipher+off,roundtrip+off);
            }
            match=(memcmp(cipher,expected,cipher_length)==0)
                  && (memcmp(roundtrip,plain,plain_length)==0);
        }
        printf("hcrypto seed ecb kat %d: %s\r\n",(int)i,match?"ok":"failed");
        ok=(ok && match);
    }
    return ok;
}

static bool hseed_test_cbc_kat(void)
{
    static const char key_hex[]="ed2401ad22fa255991bafdb01fefd697";
    static const char iv_hex[]="93eb149f92c9905bae5cd34da06c3c8e";
    static const char plain_hex[]="b40d7003d9b6904b35622750c91a24575bb9a632364aa26e3ac0cf3a9c9d0dcb";
    static const char cipher_hex[]="f072c5b1a0588c105af8301adcd91dd067f6822155304bf3aad75ceb44341c25";
    uint8_t key[16];
    uint8_t iv[16];
    uint8_t plain[32];
    uint8_t expected[32];
    uint8_t cipher[32]= {0};
    uint8_t roundtrip[32]= {0};
    hseed_key_t ctx;
    bool match=hseed_test_hex(key_hex,key,sizeof(key))
               && hseed_test_hex(iv_hex,iv,sizeof(iv))
               && hseed_test_hex(plain_hex,plain,sizeof(plain))
               && hseed_test_hex(cipher_hex,expected,sizeof(expected))
               && (hseed_set_key(key,&ctx)==0);
    if(match)
    {
        uint8_t iv_copy[16];
        memcpy(iv_copy,iv,sizeof(iv));
        match=(hseed_cbc_encrypt_ex(&ctx,iv,plain,cipher,sizeof(plain),true)==0)
              && (memcmp(cipher,expected,sizeof(expected))==0)
              && (memcmp(iv,iv_copy,sizeof(iv))==0)
              && (hseed_cbc_encrypt_ex(&ctx,iv,cipher,roundtrip,sizeof(cipher),false)==0)
              && (memcmp(roundtrip,plain,sizeof(plain))==0);
    }
    printf("hcrypto seed cbc kat: %s\r\n",match?"ok":"failed");
    return match;
}

static bool hseed_test_parameters(void)
{
    bool ok=true;
    {
        uint8_t key[16]= {0};
        uint8_t iv[16]= {0};
        uint8_t input[32]= {0};
        uint8_t output[32]= {0};
        hseed_key_t ctx;
        bool reject=(hseed_set_key(NULL,&ctx)!=0)
                    && (hseed_set_key(key,NULL)!=0);
        bool accept=(hseed_set_key(key,&ctx)==0);
        for(size_t length=1; length<48; length++)
        {
            if((length%HSEED_BLOCK_SIZE)==0)
            {
                continue;
            }
            bool rejected=(hseed_cbc_encrypt_ex(&ctx,iv,input,output,length,true)!=0)
                          && (hseed_cbc_encrypt_ex(&ctx,iv,input,output,length,false)!=0);
            memset(output,0xA5,sizeof(output));
            hseed_cbc_encrypt(&ctx,iv,input,output,length,true);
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
                printf("hcrypto seed invalid length %d: failed\r\n",(int)length);
                ok=false;
            }
        }
        printf("hcrypto seed invalid argument: %s\r\n",(reject&&accept)?"ok":"failed");
        ok=(ok && reject && accept);
    }
    return ok;
}

int hseed_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;
    ok=(ok && hseed_test_ecb_kat());
    ok=(ok && hseed_test_cbc_kat());
    ok=(ok && hseed_test_parameters());
    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hseed_test(argc,argv);
}
