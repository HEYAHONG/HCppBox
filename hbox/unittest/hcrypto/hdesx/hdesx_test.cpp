/*
 * hbox 单元测试
 * DESX-ECB/CBC已知答案、多块CBC与参数校验测试。
 * CBC向量来源: OpenSSL test/recipes/30-test_evp_data/evpciph_des.txt，
 * ECB单块向量由OpenSSL DESX-CBC(零IV单块)生成。
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "hbox.h"

static bool hdesx_test_hex(const char *hex,uint8_t *value,size_t value_length)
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

static bool hdesx_test_ecb_kat(void)
{
    static const char key_hex[]="0123456789abcdeff1e0d3c2b5a49786fedcba9876543210";
    static const char plain_hex[]="3736353433323120";
    static const char cipher_hex[]="9b7dfa394381a6df";
    uint8_t key[24];
    uint8_t plain[8];
    uint8_t expected[8];
    uint8_t cipher[8]= {0};
    uint8_t roundtrip[8]= {0};
    hdesx_key_t ctx;
    bool match=hdesx_test_hex(key_hex,key,sizeof(key))
               && hdesx_test_hex(plain_hex,plain,sizeof(plain))
               && hdesx_test_hex(cipher_hex,expected,sizeof(expected))
               && (hdesx_set_key(key,&ctx)==0);
    if(match)
    {
        hdesx_encrypt_block(&ctx,plain,cipher);
        hdesx_decrypt_block(&ctx,cipher,roundtrip);
        match=(memcmp(cipher,expected,sizeof(expected))==0)
              && (memcmp(roundtrip,plain,sizeof(plain))==0);
    }
    printf("hcrypto desx ecb kat: %s\r\n",match?"ok":"failed");
    return match;
}

static bool hdesx_test_cbc_kat(void)
{
    static const char key_hex[]="0123456789abcdeff1e0d3c2b5a49786fedcba9876543210";
    static const char iv_hex[]="fedcba9876543210";
    static const char plain_hex[]="37363534333231204E6F77206973207468652074696D6520666F722000000000";
    static const char cipher_hex[]="846B2914851E9A2954732F8AA0A611C115CDC2D7951B1053A63C5E03B21AA3C4";
    uint8_t key[24];
    uint8_t iv[8];
    uint8_t plain[32];
    uint8_t expected[32];
    uint8_t cipher[32]= {0};
    uint8_t roundtrip[32]= {0};
    hdesx_key_t ctx;
    bool match=hdesx_test_hex(key_hex,key,sizeof(key))
               && hdesx_test_hex(iv_hex,iv,sizeof(iv))
               && hdesx_test_hex(plain_hex,plain,sizeof(plain))
               && hdesx_test_hex(cipher_hex,expected,sizeof(expected))
               && (hdesx_set_key(key,&ctx)==0);
    if(match)
    {
        uint8_t iv_copy[8];
        memcpy(iv_copy,iv,sizeof(iv));
        match=(hdesx_cbc_encrypt_ex(&ctx,iv,plain,cipher,sizeof(plain),true)==0)
              && (memcmp(cipher,expected,sizeof(expected))==0)
              && (memcmp(iv,iv_copy,sizeof(iv))==0)
              && (hdesx_cbc_encrypt_ex(&ctx,iv,cipher,roundtrip,sizeof(cipher),false)==0)
              && (memcmp(roundtrip,plain,sizeof(plain))==0);
    }
    printf("hcrypto desx cbc kat: %s\r\n",match?"ok":"failed");
    return match;
}

static bool hdesx_test_cbc_inplace(void)
{
    uint8_t key[24];
    uint8_t iv[8];
    uint8_t plain[32];
    uint8_t cipher[32]= {0};
    uint8_t cipher_ip[32]= {0};
    uint8_t roundtrip[32]= {0};
    uint8_t roundtrip_ip[32]= {0};
    uint8_t iv_ref[8];
    uint8_t iv_ip[8];
    hdesx_key_t ctx;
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
    ok=ok && (hdesx_set_key(key,&ctx)==0);
    memcpy(iv_ref,iv,sizeof(iv));
    memcpy(iv_ip,iv,sizeof(iv));
    ok=ok && (hdesx_cbc_encrypt_ex(&ctx,iv_ref,plain,cipher,sizeof(plain),true)==0);
    memcpy(cipher_ip,plain,sizeof(plain));
    ok=ok && (hdesx_cbc_encrypt_ex(&ctx,iv_ip,cipher_ip,cipher_ip,sizeof(plain),true)==0);
    ok=ok && (memcmp(cipher,cipher_ip,sizeof(cipher))==0);
    memcpy(iv_ref,iv,sizeof(iv));
    memcpy(iv_ip,iv,sizeof(iv));
    ok=ok && (hdesx_cbc_encrypt_ex(&ctx,iv_ref,cipher,roundtrip,sizeof(cipher),false)==0);
    memcpy(roundtrip_ip,cipher,sizeof(cipher));
    ok=ok && (hdesx_cbc_encrypt_ex(&ctx,iv_ip,roundtrip_ip,roundtrip_ip,sizeof(cipher),false)==0);
    ok=ok && (memcmp(roundtrip_ip,roundtrip,sizeof(roundtrip))==0)
       && (memcmp(roundtrip,plain,sizeof(plain))==0)
       && (memcmp(roundtrip_ip,plain,sizeof(plain))==0)
       && (memcmp(iv_ip,iv,sizeof(iv))==0);
    uint8_t guard[16];
    memset(guard,0xa5,sizeof(guard));
    ok=ok && (hdesx_cbc_encrypt_ex(&ctx,iv,guard,guard,15,false)==-1);
    ok=ok && (hdesx_cbc_encrypt_ex(&ctx,iv,guard,guard,17,true)==-1);
    ok=ok && (hdesx_cbc_encrypt_ex(NULL,iv,guard,guard,8,false)==-1);
    ok=ok && (hdesx_cbc_encrypt_ex(&ctx,NULL,guard,guard,8,false)==-1);
    ok=ok && (hdesx_cbc_encrypt_ex(&ctx,iv,NULL,guard,8,false)==-1);
    ok=ok && (hdesx_cbc_encrypt_ex(&ctx,iv,guard,NULL,8,false)==-1);
    for(size_t i=0; i<sizeof(guard); i++)
    {
        if(guard[i]!=0xa5)
        {
            ok=false;
            break;
        }
    }
    printf("hcrypto desx cbc in-place: %s\r\n",ok?"ok":"failed");
    return ok;
}

static bool hdesx_test_parameters(void)
{
    bool ok=true;
    {
        uint8_t key[24]= {0};
        uint8_t iv[8]= {0};
        uint8_t input[16]= {0};
        uint8_t output[16]= {0};
        hdesx_key_t ctx;
        bool reject=(hdesx_set_key(NULL,&ctx)!=0)
                    && (hdesx_set_key(key,NULL)!=0);
        bool accept=(hdesx_set_key(key,&ctx)==0);
        for(size_t length=1; length<32; length++)
        {
            if((length%HDESX_BLOCK_SIZE)==0)
            {
                continue;
            }
            bool rejected=(hdesx_cbc_encrypt_ex(&ctx,iv,input,output,length,true)!=0)
                          && (hdesx_cbc_encrypt_ex(&ctx,iv,input,output,length,false)!=0);
            memset(output,0xA5,sizeof(output));
            hdesx_cbc_encrypt(&ctx,iv,input,output,length,true);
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
                printf("hcrypto desx invalid length %d: failed\r\n",(int)length);
                ok=false;
            }
        }
        printf("hcrypto desx invalid argument: %s\r\n",(reject&&accept)?"ok":"failed");
        ok=(ok && reject && accept);
    }
    return ok;
}

int hdesx_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;
    ok=(ok && hdesx_test_ecb_kat());
    ok=(ok && hdesx_test_cbc_kat());
    ok=(ok && hdesx_test_cbc_inplace());
    ok=(ok && hdesx_test_parameters());
    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hdesx_test(argc,argv);
}
