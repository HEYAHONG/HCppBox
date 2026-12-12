/*
 * hbox 单元测试
 * RFC 3217 3DES密钥封装已知答案、随机IV与参数校验测试。
 * 主要向量来源: RFC 3217 3.4节示例。
 * 其余向量由OpenSSL 3DES-CBC原语按RFC 3217步骤生成。
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "hbox.h"

static bool hdes3_wrap_test_hex(const char *hex,uint8_t *value,size_t value_length)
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

static bool hdes3_wrap_test_kat(const char *key_hex,const char *iv_hex,const char *plain_hex,const char *cipher_hex)
{
    uint8_t key[HDES3_KEY_SIZE];
    uint8_t iv[HDES3_WRAP_IV_SIZE];
    uint8_t plain[64];
    uint8_t expected[80];
    uint8_t cipher[80]= {0};
    uint8_t roundtrip[64]= {0};
    size_t plain_length=strlen(plain_hex)/2;
    size_t expected_length=strlen(cipher_hex)/2;
    hdes3_wrap_context_t ctx;
    size_t cipher_length=0;
    size_t roundtrip_length=0;
    bool match=(plain_length<=sizeof(plain))
               && (expected_length<=sizeof(expected))
               && hdes3_wrap_test_hex(key_hex,key,sizeof(key))
               && hdes3_wrap_test_hex(iv_hex,iv,sizeof(iv))
               && hdes3_wrap_test_hex(plain_hex,plain,plain_length)
               && hdes3_wrap_test_hex(cipher_hex,expected,expected_length)
               && (hdes3_wrap_set_key(&ctx,key)==0);
    if(match)
    {
        match=(hdes3_wrap_encrypt(&ctx,iv,plain,plain_length,cipher,sizeof(cipher),&cipher_length)==0)
              && (cipher_length==expected_length)
              && (memcmp(cipher,expected,expected_length)==0)
              && (hdes3_wrap_decrypt(&ctx,cipher,cipher_length,roundtrip,sizeof(roundtrip),&roundtrip_length)==0)
              && (roundtrip_length==plain_length)
              && (memcmp(roundtrip,plain,plain_length)==0);
    }
    printf("hcrypto des3 wrap kat (%d bytes): %s\r\n",(int)plain_length,match?"ok":"failed");
    return match;
}

static bool hdes3_wrap_test_tamper(void)
{
    static const char key_hex[]="0123456789abcdeff1e0d3c2b5a49786fedcba9876543210";
    static const char iv_hex[]="0102030405060708";
    static const char plain_hex[]="00112233445566778899aabbccddeeff102132435465768798a9bacbdcedfe0f";
    static const char cipher_hex[]="118d0c83a1905b7c868737db55195afd913a3591fab5953cafe3551a0558d24b45c19fc88684813a919734ab502f0f0e";
    uint8_t key[HDES3_KEY_SIZE];
    uint8_t iv[HDES3_WRAP_IV_SIZE];
    uint8_t plain[32];
    uint8_t expected[48];
    uint8_t tampered[48];
    uint8_t output[32];
    hdes3_wrap_context_t ctx;
    size_t output_length=0;
    bool match=hdes3_wrap_test_hex(key_hex,key,sizeof(key))
               && hdes3_wrap_test_hex(iv_hex,iv,sizeof(iv))
               && hdes3_wrap_test_hex(plain_hex,plain,sizeof(plain))
               && hdes3_wrap_test_hex(cipher_hex,expected,sizeof(expected))
               && (hdes3_wrap_set_key(&ctx,key)==0);
    if(match)
    {
        memcpy(tampered,expected,sizeof(tampered));
        tampered[0]^=0x01;
        memset(output,0xA5,sizeof(output));
        bool rejected=(hdes3_wrap_decrypt(&ctx,tampered,sizeof(tampered),output,sizeof(output),&output_length)!=0);
        bool untouched=true;
        for(size_t i=0; i<sizeof(output); i++)
        {
            if(output[i]!=0xA5)
            {
                untouched=false;
            }
        }
        match=rejected && untouched;
    }
    if(match)
    {
        key[0]^=0x02;
        hdes3_wrap_context_t wrong_ctx;
        memset(output,0xA5,sizeof(output));
        match=(hdes3_wrap_set_key(&wrong_ctx,key)==0)
              && (hdes3_wrap_decrypt(&wrong_ctx,expected,sizeof(expected),output,sizeof(output),&output_length)!=0);
    }
    printf("hcrypto des3 wrap tamper: %s\r\n",match?"ok":"failed");
    return match;
}

static bool hdes3_wrap_test_random(void)
{
    static const char key_hex[]="0123456789abcdeff1e0d3c2b5a49786fedcba9876543210";
    static const char plain_hex[]="00112233445566778899aabbccddeeff";
    uint8_t key[HDES3_KEY_SIZE];
    uint8_t plain[16];
    uint8_t cipher[32];
    uint8_t roundtrip[16]= {0};
    hdes3_wrap_context_t ctx;
    size_t cipher_length=0;
    size_t roundtrip_length=0;
    bool match=hdes3_wrap_test_hex(key_hex,key,sizeof(key))
               && hdes3_wrap_test_hex(plain_hex,plain,sizeof(plain))
               && (hdes3_wrap_set_key(&ctx,key)==0);
    if(match)
    {
        match=(hdes3_wrap_encrypt_rand(&ctx,plain,sizeof(plain),cipher,sizeof(cipher),&cipher_length)==0)
              && (cipher_length==sizeof(cipher))
              && (hdes3_wrap_decrypt(&ctx,cipher,cipher_length,roundtrip,sizeof(roundtrip),&roundtrip_length)==0)
              && (roundtrip_length==sizeof(plain))
              && (memcmp(roundtrip,plain,sizeof(plain))==0);
    }
    printf("hcrypto des3 wrap random iv: %s\r\n",match?"ok":"failed");
    return match;
}

static bool hdes3_wrap_test_parameters(void)
{
    uint8_t key[HDES3_KEY_SIZE]= {0};
    uint8_t iv[HDES3_WRAP_IV_SIZE]= {0};
    uint8_t input[32]= {0};
    uint8_t output[64]= {0};
    hdes3_wrap_context_t ctx;
    size_t output_length=0;
    bool ok=true;
    bool reject=(hdes3_wrap_set_key(NULL,key)!=0)
                && (hdes3_wrap_set_key(&ctx,NULL)!=0)
                && (hdes3_wrap_encrypt(NULL,iv,input,sizeof(input),output,sizeof(output),&output_length)!=0)
                && (hdes3_wrap_encrypt(&ctx,NULL,input,sizeof(input),output,sizeof(output),&output_length)!=0)
                && (hdes3_wrap_encrypt(&ctx,iv,input,sizeof(input),output,sizeof(output),NULL)!=0)
                && (hdes3_wrap_encrypt(&ctx,iv,input,sizeof(input),NULL,sizeof(output),&output_length)!=0)
                && (hdes3_wrap_decrypt(&ctx,input,sizeof(input),output,sizeof(output),NULL)!=0);
    bool accept=(hdes3_wrap_set_key(&ctx,key)==0);
    if(accept)
    {
        static const size_t invalid_lengths[]= {0,4,12,20};
        for(size_t i=0; i<sizeof(invalid_lengths)/sizeof(invalid_lengths[0]); i++)
        {
            if(hdes3_wrap_encrypt(&ctx,iv,input,invalid_lengths[i],output,sizeof(output),&output_length)==0)
            {
                printf("hcrypto des3 wrap invalid length %d: failed\r\n",(int)invalid_lengths[i]);
                ok=false;
            }
        }
        if(hdes3_wrap_encrypt(&ctx,iv,input,sizeof(input),output,sizeof(input),&output_length)==0)
        {
            printf("hcrypto des3 wrap small output: failed\r\n");
            ok=false;
        }
        if((hdes3_wrap_decrypt(&ctx,input,16,output,sizeof(output),&output_length)==0)
           || (hdes3_wrap_decrypt(&ctx,input,20,output,sizeof(output),&output_length)==0))
        {
            printf("hcrypto des3 wrap invalid cipher length: failed\r\n");
            ok=false;
        }
    }
    printf("hcrypto des3 wrap parameters: %s\r\n",(ok&&reject&&accept)?"ok":"failed");
    return ok && reject && accept;
}

int hdes3_wrap_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;
    ok=(ok && hdes3_wrap_test_kat("255e0d1c07b646dfb3134cc843ba8aa71f025b7c0838251f","5dd4cbfc96f5453b","2923bf85e06dd6ae529149f1f1bae9eab3a7da3d860d3e98","690107618ef092b3b48ca1796b234ae9fa33ebb4159604037db5d6a84eb3aac2768c632775a467d4"));
    ok=(ok && hdes3_wrap_test_kat("0123456789abcdeff1e0d3c2b5a49786fedcba9876543210","0102030405060708","0011223344556677","080ad77a962ccd555cf374d9b658e16789a56bc21c0706b5"));
    ok=(ok && hdes3_wrap_test_kat("0123456789abcdeff1e0d3c2b5a49786fedcba9876543210","0102030405060708","00112233445566778899aabbccddeeff102132435465768798a9bacbdcedfe0f","118d0c83a1905b7c868737db55195afd913a3591fab5953cafe3551a0558d24b45c19fc88684813a919734ab502f0f0e"));
    ok=(ok && hdes3_wrap_test_tamper());
    ok=(ok && hdes3_wrap_test_random());
    ok=(ok && hdes3_wrap_test_parameters());
    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hdes3_wrap_test(argc,argv);
}
