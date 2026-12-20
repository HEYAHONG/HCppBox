/*
 * hbox 单元测试：AES-OCB（RFC 7253）
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "hbox.h"

static bool hcrypto_hex2bin(const char *hex,uint8_t *out,size_t out_size)
{
    size_t length=strlen(hex);
    if((length%2)!=0 || (length/2)>out_size)
    {
        return false;
    }
    for(size_t i=0; i<length/2; i++)
    {
        unsigned int value=0;
        if(sscanf(hex+2*i,"%02x",&value)!=1)
        {
            return false;
        }
        out[i]=(uint8_t)value;
    }
    return true;
}

static bool haes_ocb_zero(const void *buffer,size_t length)
{
    const uint8_t *data=(const uint8_t *)buffer;
    for(size_t i=0; i<length; i++)
    {
        if(data[i]!=0)
        {
            return false;
        }
    }
    return true;
}

struct haes_ocb_vector
{
    int bits;
    const char *nonce;
    const char *aad;
    const char *plaintext;
    const char *ciphertext;
    const char *tag;
    size_t tag_length;
};

static bool haes_ocb_kat(void)
{
    static const struct haes_ocb_vector vectors[]=
    {
        /* OpenSSL evpciph_aes_ocb.txt */
        {
            128,"000102030405060708090A0B","000102030405060708090A0B0C0D0E0F",
            "000102030405060708090A0B0C0D0E0F",
            "BEA5E8798DBE7110031C144DA0B26122",
            "776C9924D6723A1FC4524532AC3E5BEB",16
        },
        {
            128,"000102030405060708090A0B","",
            "000102030405060708090A0B0C0D0E0F",
            "BEA5E8798DBE7110031C144DA0B26122",
            "13CC8B747807121A4CBB3E4BD6B456AF",16
        },
        {
            128,"000102030405060708090A0B","000102030405060708090A0B0C0D0E0F1011121314151617",
            "000102030405060708090A0B0C0D0E0F1011121314151617",
            "BEA5E8798DBE7110031C144DA0B26122FCFCEE7A2A8D4D48",
            "5FA94FC3F38820F1DC3F3D1FD4E55E1C",16
        },
        {
            128,"000102030405060708090A0B","000102030405060708090A0B0C0D0E0F101112131415161718191A1B1C1D1E1F2021222324252627",
            "000102030405060708090A0B0C0D0E0F101112131415161718191A1B1C1D1E1F2021222324252627",
            "09A4FD29DE949D9A9AA9924248422097AD4883B4713E6C214FF6567ADA08A96766FC4E2EE3E3A5A1",
            "1B6C44F34E3ABB3CBF8976E7",12
        },
        {
            128,"000102030405060708090A0B0C0D0E","000102030405060708090A0B0C0D0E0F101112131415161718191A1B1C1D1E1F2021222324252627",
            "000102030405060708090A0B0C0D0E0F101112131415161718191A1B1C1D1E1F2021222324252627",
            "5E2FA7367FFBDB3938845CFD415FCC71EC79634EB31451609D27505F5E2978F43C44213D8FA441EE",
            "1AD62009901F40CBA7CD7156F94A7324",16
        },
        /* 由OpenSSL 3.5生成的固定向量 */
        {
            192,"000102030405060708090A0B","000102030405060708090A0B0C0D0E0F",
            "000102030405060708090A0B0C0D0E0F10",
            "9C7DC28BD94F35DA38E2491826A3033C67",
            "CFA2EF6FE678378C78ED3B7DD1C8C5FE",16
        },
        {
            256,"000102030405060708090A0B","000102030405060708090A0B0C0D0E0F",
            "000102030405060708090A0B0C0D0E0F10",
            "B271BB69C3E1B79629CB362807319A0327",
            "6A47291976439513ED4C9C6FEDCBBDF7",16
        },
        {
            192,"000102030405060708090A0B0C0D0E","000102030405060708090A0B0C0D0E0F101112131415161718191A1B1C1D1E",
            "000102030405060708090A0B0C0D0E0F101112131415161718191A1B1C1D1E1F20",
            "B26F2D59E8CA633FAB45A494F11D811949FEFF8B0C7321FA1971DB906191A474E2",
            "BB7851D68C7AD94A178F2BCDF8C581B1",16
        }
    };
    bool ok=true;
    for(size_t i=0; i<sizeof(vectors)/sizeof(vectors[0]); i++)
    {
        uint8_t key[32],nonce[16],aad[64],plaintext[64],ciphertext[64];
        uint8_t tag[16],output[64],computed_tag[16];
        const size_t key_length=(size_t)vectors[i].bits/8;
        size_t nonce_length=strlen(vectors[i].nonce)/2;
        size_t aad_length=strlen(vectors[i].aad)/2;
        size_t plaintext_length=strlen(vectors[i].plaintext)/2;
        size_t ciphertext_length=strlen(vectors[i].ciphertext)/2;
        if(!hcrypto_hex2bin("000102030405060708090A0B0C0D0E0F101112131415161718191A1B1C1D1E1F",key,sizeof(key))
                || !hcrypto_hex2bin(vectors[i].nonce,nonce,sizeof(nonce))
                || !hcrypto_hex2bin(vectors[i].aad,aad,sizeof(aad))
                || !hcrypto_hex2bin(vectors[i].plaintext,plaintext,sizeof(plaintext))
                || !hcrypto_hex2bin(vectors[i].ciphertext,ciphertext,sizeof(ciphertext))
                || !hcrypto_hex2bin(vectors[i].tag,tag,sizeof(tag)))
        {
            ok=false;
            continue;
        }
        haes_ocb_context_t context;
        if(haes_ocb_set_key(&context,key,(int)key_length*8)!=0)
        {
            ok=false;
            continue;
        }
        memset(output,0,sizeof(output));
        if(!haes_ocb_encrypt(&context,nonce,nonce_length,aad_length?aad:NULL,aad_length,
                             plaintext_length?plaintext:NULL,plaintext_length,output,computed_tag,vectors[i].tag_length))
        {
            ok=false;
            continue;
        }
        ok=ok && (memcmp(output,ciphertext,ciphertext_length)==0);
        ok=ok && (memcmp(computed_tag,tag,vectors[i].tag_length)==0);

        memset(output,0,sizeof(output));
        ok=ok && haes_ocb_decrypt(&context,nonce,nonce_length,aad_length?aad:NULL,aad_length,
                                  ciphertext,plaintext_length,tag,vectors[i].tag_length,output);
        ok=ok && (memcmp(output,plaintext,plaintext_length)==0);
    }
    return ok;
}

static bool haes_ocb_negative(void)
{
    uint8_t key[16],nonce[12],aad[16],plaintext[32],ciphertext[32],tag[16],output[32];
    bool ok=true;
    ok=ok && hcrypto_hex2bin("000102030405060708090A0B0C0D0E0F",key,sizeof(key));
    ok=ok && hcrypto_hex2bin("000102030405060708090A0B",nonce,sizeof(nonce));
    ok=ok && hcrypto_hex2bin("000102030405060708090A0B0C0D0E0F",aad,sizeof(aad));
    ok=ok && hcrypto_hex2bin("000102030405060708090A0B0C0D0E0F101112131415161718191A1B1C1D1E1F",plaintext,sizeof(plaintext));
    {
        haes_ocb_context_t zero_context;
        memset(&zero_context,0,sizeof(zero_context));
        memset(output,0xAA,sizeof(output));
        memset(tag,0xAA,sizeof(tag));
        ok=ok && !haes_ocb_encrypt(&zero_context,nonce,sizeof(nonce),aad,sizeof(aad),plaintext,sizeof(plaintext),output,tag,sizeof(tag))
             && haes_ocb_zero(output,sizeof(output))
             && haes_ocb_zero(tag,sizeof(tag));
        memset(output,0xAA,sizeof(output));
        ok=ok && !haes_ocb_decrypt(&zero_context,nonce,sizeof(nonce),aad,sizeof(aad),ciphertext,sizeof(ciphertext),tag,sizeof(tag),output)
             && haes_ocb_zero(output,sizeof(output));
    }
    haes_ocb_context_t context;
    ok=ok && (haes_ocb_set_key(&context,key,128)==0);
    ok=ok && haes_ocb_encrypt(&context,nonce,sizeof(nonce),aad,sizeof(aad),plaintext,sizeof(plaintext),ciphertext,tag,sizeof(tag));

    /* 篡改标签、随机数和AAD必须失败 */
    uint8_t bad_tag[16];
    memcpy(bad_tag,tag,sizeof(bad_tag));
    bad_tag[0]^=0x01;
    memset(output,0,sizeof(output));
    ok=ok && !haes_ocb_decrypt(&context,nonce,sizeof(nonce),aad,sizeof(aad),ciphertext,sizeof(ciphertext),bad_tag,sizeof(bad_tag),output);
    ok=ok && !haes_ocb_decrypt(&context,nonce,sizeof(nonce),aad,sizeof(aad),ciphertext,sizeof(ciphertext),tag,sizeof(tag)-1,output);
    uint8_t bad_nonce[12];
    memcpy(bad_nonce,nonce,sizeof(bad_nonce));
    bad_nonce[0]^=0x80;
    ok=ok && !haes_ocb_decrypt(&context,bad_nonce,sizeof(bad_nonce),aad,sizeof(aad),ciphertext,sizeof(ciphertext),tag,sizeof(tag),output);
    uint8_t bad_aad[16];
    memcpy(bad_aad,aad,sizeof(bad_aad));
    bad_aad[0]^=0x01;
    ok=ok && !haes_ocb_decrypt(&context,nonce,sizeof(nonce),bad_aad,sizeof(bad_aad),ciphertext,sizeof(ciphertext),tag,sizeof(tag),output);

    /* 非法参数 */
    ok=ok && !haes_ocb_encrypt(&context,nonce,0,aad,sizeof(aad),plaintext,sizeof(plaintext),ciphertext,tag,sizeof(tag));
    ok=ok && !haes_ocb_encrypt(&context,nonce,16,aad,sizeof(aad),plaintext,sizeof(plaintext),ciphertext,tag,sizeof(tag));
    ok=ok && !haes_ocb_encrypt(&context,nonce,sizeof(nonce),aad,sizeof(aad),plaintext,sizeof(plaintext),ciphertext,tag,0);
    ok=ok && !haes_ocb_encrypt(&context,nonce,sizeof(nonce),aad,sizeof(aad),plaintext,sizeof(plaintext),ciphertext,tag,17);
    ok=ok && !haes_ocb_encrypt(NULL,nonce,sizeof(nonce),aad,sizeof(aad),plaintext,sizeof(plaintext),ciphertext,tag,sizeof(tag));
    ok=ok && (haes_ocb_set_key(&context,key,100)!=0)
         && haes_ocb_zero(&context,sizeof(context));
    memset(output,0xAA,sizeof(output));
    memset(tag,0xAA,sizeof(tag));
    ok=ok && !haes_ocb_encrypt(&context,nonce,sizeof(nonce),aad,sizeof(aad),plaintext,sizeof(plaintext),output,tag,sizeof(tag))
         && haes_ocb_zero(output,sizeof(output))
         && haes_ocb_zero(tag,sizeof(tag));
    memset(output,0xAA,sizeof(output));
    ok=ok && !haes_ocb_decrypt(&context,nonce,sizeof(nonce),aad,sizeof(aad),ciphertext,sizeof(ciphertext),tag,sizeof(tag),output)
         && haes_ocb_zero(output,sizeof(output));
    memset(&context,0xAA,sizeof(context));
    ok=ok && (haes_ocb_set_key(&context,NULL,128)!=0)
         && haes_ocb_zero(&context,sizeof(context));
    memset(&context,0xAA,sizeof(context));
    ok=ok && (haes_ocb_set_key(&context,key,0)!=0)
         && haes_ocb_zero(&context,sizeof(context));
    ok=ok && (haes_ocb_set_key(&context,key,128)==0);

    /* 任意长度回原文 */
    for(size_t length=0; length<=48; length++)
    {
        uint8_t local_plaintext[48],local_ciphertext[48],local_tag[16];
        for(size_t i=0; i<length; i++)
        {
            local_plaintext[i]=(uint8_t)(i*7+1);
        }
        ok=ok && haes_ocb_encrypt(&context,nonce,sizeof(nonce),aad,sizeof(aad),length?local_plaintext:NULL,length,length?local_ciphertext:NULL,local_tag,sizeof(local_tag));
        ok=ok && haes_ocb_decrypt(&context,nonce,sizeof(nonce),aad,sizeof(aad),local_ciphertext,length,local_tag,sizeof(local_tag),local_plaintext);
        for(size_t i=0; i<length; i++)
        {
            ok=ok && (local_plaintext[i]==(uint8_t)(i*7+1));
        }
    }
    return ok;
}

static bool haes_ocb_test(void)
{
    bool ok=true;
    ok=ok && haes_ocb_kat();
    printf("hcrypto aes-ocb kat %s\r\n",ok?"ok":"failed");
    bool negative=haes_ocb_negative();
    printf("hcrypto aes-ocb negative %s\r\n",negative?"ok":"failed");
    return ok && negative;
}

int main(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    return haes_ocb_test()?0:1;
}
