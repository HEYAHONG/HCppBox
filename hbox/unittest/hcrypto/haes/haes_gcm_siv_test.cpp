/*
 * hbox 单元测试：AES-GCM-SIV（RFC 8452）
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

struct haes_gcm_siv_vector
{
    int bits;
    const char *key;
    const char *nonce;
    const char *aad;
    const char *plaintext;
    const char *ciphertext;
    const char *tag;
};

static bool haes_gcm_siv_kat(void)
{
    static const struct haes_gcm_siv_vector vectors[]=
    {
        /* OpenSSL evpciph_aes_gcm_siv.txt（RFC 8452） */
        {
            128,
            "01000000000000000000000000000000",
            "030000000000000000000000",
            "",
            "",
            "",
            "dc20e2d83f25705bb49e439eca56de25"
        },
        {
            128,
            "01000000000000000000000000000000",
            "030000000000000000000000",
            "",
            "0100000000000000",
            "b5d839330ac7b786",
            "578782fff6013b815b287c22493a364c"
        },
        {
            128,
            "01000000000000000000000000000000",
            "030000000000000000000000",
            "",
            "010000000000000000000000",
            "7323ea61d05932260047d942",
            "a4978db357391a0bc4fdec8b0d106639"
        },
        {
            256,
            "0100000000000000000000000000000000000000000000000000000000000000",
            "030000000000000000000000",
            "",
            "0100000000000000",
            "c2ef328e5c71c83b",
            "843122130f7364b761e0b97427e3df28"
        },
        /* 由OpenSSL 3.5生成的固定向量 */
        {
            192,
            "000102030405060708090A0B0C0D0E0F1011121314151617",
            "000102030405060708090A0B",
            "000102030405060708090A0B",
            "000102030405060708090A0B0C0D0E0F10",
            "A8DFDF44D30B41AF5A0ABF6E5BC8CA7206",
            "3F8E313BBC8BCD3FF45108D9B7CFDE68"
        }
    };
    bool ok=true;
    for(size_t i=0; i<sizeof(vectors)/sizeof(vectors[0]); i++)
    {
        uint8_t key[32],nonce[12],aad[32],plaintext[64],ciphertext[64],tag[16];
        uint8_t output[64],computed_tag[16];
        size_t key_length=(size_t)vectors[i].bits/8;
        size_t aad_length=strlen(vectors[i].aad)/2;
        size_t plaintext_length=strlen(vectors[i].plaintext)/2;
        size_t ciphertext_length=strlen(vectors[i].ciphertext)/2;
        if(!hcrypto_hex2bin(vectors[i].key,key,sizeof(key))
                || !hcrypto_hex2bin(vectors[i].nonce,nonce,sizeof(nonce))
                || !hcrypto_hex2bin(vectors[i].aad,aad,sizeof(aad))
                || !hcrypto_hex2bin(vectors[i].plaintext,plaintext,sizeof(plaintext))
                || !hcrypto_hex2bin(vectors[i].ciphertext,ciphertext,sizeof(ciphertext))
                || !hcrypto_hex2bin(vectors[i].tag,tag,sizeof(tag)))
        {
            ok=false;
            continue;
        }
        haes_gcm_siv_context_t context;
        if(haes_gcm_siv_set_key(&context,key,(int)key_length*8)!=0)
        {
            ok=false;
            continue;
        }
        memset(output,0,sizeof(output));
        ok=ok && haes_gcm_siv_encrypt(&context,nonce,aad_length?aad:NULL,aad_length,
                                      plaintext_length?plaintext:NULL,plaintext_length,output,computed_tag);
        ok=ok && (memcmp(output,ciphertext,ciphertext_length)==0);
        ok=ok && (memcmp(computed_tag,tag,sizeof(tag))==0);
        memset(output,0,sizeof(output));
        ok=ok && haes_gcm_siv_decrypt(&context,nonce,aad_length?aad:NULL,aad_length,
                                      ciphertext,plaintext_length,tag,output);
        ok=ok && (memcmp(output,plaintext,plaintext_length)==0);
    }
    return ok;
}

static bool haes_gcm_siv_negative(void)
{
    uint8_t key[16],nonce[12],aad[16],plaintext[32],ciphertext[32],tag[16],output[32];
    bool ok=true;
    ok=ok && hcrypto_hex2bin("01000000000000000000000000000000",key,sizeof(key));
    ok=ok && hcrypto_hex2bin("030000000000000000000000",nonce,sizeof(nonce));
    ok=ok && hcrypto_hex2bin("01000000000000000000000000000000",aad,sizeof(aad));
    ok=ok && hcrypto_hex2bin("000102030405060708090A0B0C0D0E0F101112131415161718191A1B1C1D1E1F",plaintext,sizeof(plaintext));
    haes_gcm_siv_context_t context;
    ok=ok && (haes_gcm_siv_set_key(&context,key,128)==0);
    ok=ok && haes_gcm_siv_encrypt(&context,nonce,aad,sizeof(aad),plaintext,sizeof(plaintext),ciphertext,tag);

    uint8_t bad[32];
    memcpy(bad,tag,sizeof(tag));
    bad[15]^=0x01;
    ok=ok && !haes_gcm_siv_decrypt(&context,nonce,aad,sizeof(aad),ciphertext,sizeof(ciphertext),bad,output);
    memcpy(bad,tag,sizeof(tag));
    bad[0]^=0x80;
    ok=ok && !haes_gcm_siv_decrypt(&context,nonce,aad,sizeof(aad),ciphertext,sizeof(ciphertext),bad,output);
    uint8_t bad_nonce[12];
    memcpy(bad_nonce,nonce,sizeof(bad_nonce));
    bad_nonce[0]^=0x01;
    ok=ok && !haes_gcm_siv_decrypt(&context,bad_nonce,aad,sizeof(aad),ciphertext,sizeof(ciphertext),tag,output);
    uint8_t bad_aad[16];
    memcpy(bad_aad,aad,sizeof(bad_aad));
    bad_aad[0]^=0x01;
    ok=ok && !haes_gcm_siv_decrypt(&context,nonce,bad_aad,sizeof(bad_aad),ciphertext,sizeof(ciphertext),tag,output);

    ok=ok && !haes_gcm_siv_encrypt(&context,NULL,aad,sizeof(aad),plaintext,sizeof(plaintext),ciphertext,tag);
    ok=ok && !haes_gcm_siv_encrypt(&context,nonce,aad,sizeof(aad),plaintext,sizeof(plaintext),ciphertext,NULL);
    ok=ok && !haes_gcm_siv_encrypt(NULL,nonce,aad,sizeof(aad),plaintext,sizeof(plaintext),ciphertext,tag);
    ok=ok && (haes_gcm_siv_set_key(&context,key,100)!=0);
    ok=ok && (haes_gcm_siv_set_key(&context,key,128)==0);

    /* 任意长度回原文 */
    for(size_t length=0; length<=48; length++)
    {
        uint8_t local_plaintext[48],local_ciphertext[48],local_tag[16];
        for(size_t i=0; i<length; i++)
        {
            local_plaintext[i]=(uint8_t)(i*11+3);
        }
        ok=ok && haes_gcm_siv_encrypt(&context,nonce,aad,sizeof(aad),length?local_plaintext:NULL,length,length?local_ciphertext:NULL,local_tag);
        ok=ok && haes_gcm_siv_decrypt(&context,nonce,aad,sizeof(aad),local_ciphertext,length,local_tag,local_plaintext);
        for(size_t i=0; i<length; i++)
        {
            ok=ok && (local_plaintext[i]==(uint8_t)(i*11+3));
        }
    }
    return ok;
}

static bool haes_gcm_siv_test_zero(const void *buffer,size_t length)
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

static bool haes_gcm_siv_key_state(void)
{
    uint8_t key[16],nonce[12]= {0},aad[8]= {0},plaintext[16],ciphertext[16],tag[16],output[16];
    for(size_t i=0; i<sizeof(key); i++) key[i]=(uint8_t)(i*7+1);
    for(size_t i=0; i<sizeof(plaintext); i++) plaintext[i]=(uint8_t)(i*3+5);
    bool ok=true;

    haes_gcm_siv_context_t zero_ctx;
    memset(&zero_ctx,0,sizeof(zero_ctx));
    memset(ciphertext,0xAA,sizeof(ciphertext));
    memset(tag,0xAA,sizeof(tag));
    ok=ok && !haes_gcm_siv_encrypt(&zero_ctx,nonce,aad,sizeof(aad),plaintext,sizeof(plaintext),ciphertext,tag)
         && haes_gcm_siv_test_zero(ciphertext,sizeof(ciphertext))
         && haes_gcm_siv_test_zero(tag,sizeof(tag));
    memset(output,0xAA,sizeof(output));
    ok=ok && !haes_gcm_siv_decrypt(&zero_ctx,nonce,aad,sizeof(aad),ciphertext,sizeof(ciphertext),tag,output)
         && haes_gcm_siv_test_zero(output,sizeof(output));

    haes_gcm_siv_context_t bad;
    memset(&bad,0xAA,sizeof(bad));
    ok=ok && (haes_gcm_siv_set_key(&bad,key,100)!=0)
         && haes_gcm_siv_test_zero(&bad,sizeof(bad));
    memset(ciphertext,0xAA,sizeof(ciphertext));
    memset(tag,0xAA,sizeof(tag));
    ok=ok && !haes_gcm_siv_encrypt(&bad,nonce,aad,sizeof(aad),plaintext,sizeof(plaintext),ciphertext,tag)
         && haes_gcm_siv_test_zero(ciphertext,sizeof(ciphertext))
         && haes_gcm_siv_test_zero(tag,sizeof(tag));
    memset(output,0xAA,sizeof(output));
    ok=ok && !haes_gcm_siv_decrypt(&bad,nonce,aad,sizeof(aad),ciphertext,sizeof(ciphertext),tag,output)
         && haes_gcm_siv_test_zero(output,sizeof(output));
    memset(&bad,0xAA,sizeof(bad));
    ok=ok && (haes_gcm_siv_set_key(&bad,NULL,128)!=0)
         && haes_gcm_siv_test_zero(&bad,sizeof(bad));
    memset(&bad,0xAA,sizeof(bad));
    ok=ok && (haes_gcm_siv_set_key(&bad,key,0)!=0)
         && haes_gcm_siv_test_zero(&bad,sizeof(bad));

    ok=ok && (haes_gcm_siv_set_key(&bad,key,128)==0)
         && haes_gcm_siv_encrypt(&bad,nonce,aad,sizeof(aad),plaintext,sizeof(plaintext),ciphertext,tag)
         && haes_gcm_siv_decrypt(&bad,nonce,aad,sizeof(aad),ciphertext,sizeof(ciphertext),tag,output)
         && (memcmp(output,plaintext,sizeof(plaintext))==0);
    printf("hcrypto aes-gcm-siv key state: %s\r\n",ok?"ok":"failed");
    return ok;
}

int main(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool kat=haes_gcm_siv_kat();
    printf("hcrypto aes-gcm-siv kat %s\r\n",kat?"ok":"failed");
    bool negative=haes_gcm_siv_negative();
    printf("hcrypto aes-gcm-siv negative %s\r\n",negative?"ok":"failed");
    bool key_state=haes_gcm_siv_key_state();
    return (kat && negative && key_state)?0:1;
}
