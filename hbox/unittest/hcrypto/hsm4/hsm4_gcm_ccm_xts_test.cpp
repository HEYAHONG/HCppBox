/*
 * hbox 单元测试：SM4-GCM / SM4-CCM / SM4-XTS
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

static bool hsm4_gcm_kat(void)
{
    /* RFC 8998 SM4-GCM */
    static const struct
    {
        const char *key;
        const char *iv;
        const char *aad;
        const char *plaintext;
        const char *ciphertext;
        const char *tag;
    } vectors[]=
    {
        {
            "0123456789abcdeffedcba9876543210","00001234567800000000abcd",
            "feedfacedeadbeeffeedfacedeadbeefabaddad2",
            "aaaaaaaaaaaaaaaabbbbbbbbbbbbbbbbccccccccccccccccddddddddddddddddeeeeeeeeeeeeeeeeffffffffffffffffeeeeeeeeeeeeeeeeaaaaaaaaaaaaaaaa",
            "17f399f08c67d5ee19d0dc9969c4bb7d5fd46fd3756489069157b282bb200735d82710ca5c22f0ccfa7cbf93d496ac15a56834cbcf98c397b4024a2691233b8d",
            "83de3541e4c2b58177e065a9bf7b62ec"
        },
        /* 由OpenSSL 3.5生成的固定向量 */
        {
            "000102030405060708090A0B0C0D0E0F","000102030405060708090A0B","000102030405060708090A0B",
            "000102030405060708090A0B0C0D0E0F10","9747DCF8CD6F8307F7957E46DDB6F76931",
            "18096633FBA2DF057067007CE3768C85"
        }
    };
    bool ok=true;
    for(size_t i=0; i<sizeof(vectors)/sizeof(vectors[0]); i++)
    {
        uint8_t key[16],iv[12],aad[32],plaintext[96],ciphertext[96],tag[16];
        uint8_t output[96],computed_tag[16];
        size_t aad_length=strlen(vectors[i].aad)/2;
        size_t plaintext_length=strlen(vectors[i].plaintext)/2;
        size_t ciphertext_length=strlen(vectors[i].ciphertext)/2;
        if(!hcrypto_hex2bin(vectors[i].key,key,sizeof(key))
                || !hcrypto_hex2bin(vectors[i].iv,iv,sizeof(iv))
                || !hcrypto_hex2bin(vectors[i].aad,aad,sizeof(aad))
                || !hcrypto_hex2bin(vectors[i].plaintext,plaintext,sizeof(plaintext))
                || !hcrypto_hex2bin(vectors[i].ciphertext,ciphertext,sizeof(ciphertext))
                || !hcrypto_hex2bin(vectors[i].tag,tag,sizeof(tag)))
        {
            ok=false;
            continue;
        }
        hsm4_gcm_context_t context;
        ok=ok && (hsm4_gcm_set_key(&context,key)==0);
        memset(output,0,sizeof(output));
        ok=ok && hsm4_gcm_encrypt(&context,iv,12,aad,aad_length,plaintext,plaintext_length,output,computed_tag);
        ok=ok && (memcmp(output,ciphertext,ciphertext_length)==0);
        ok=ok && (memcmp(computed_tag,tag,sizeof(tag))==0);
        memset(output,0,sizeof(output));
        ok=ok && hsm4_gcm_decrypt(&context,iv,12,aad,aad_length,ciphertext,ciphertext_length,tag,output);
        ok=ok && (memcmp(output,plaintext,plaintext_length)==0);
    }
    return ok;
}

static bool hsm4_ccm_kat(void)
{
    /* RFC 8998 SM4-CCM */
    static const struct
    {
        const char *key;
        const char *iv;
        const char *aad;
        size_t tag_length;
        const char *plaintext;
        const char *ciphertext;
        const char *tag;
    } vectors[]=
    {
        {
            "0123456789abcdeffedcba9876543210","00001234567800000000abcd",
            "feedfacedeadbeeffeedfacedeadbeefabaddad2",16,
            "aaaaaaaaaaaaaaaabbbbbbbbbbbbbbbbccccccccccccccccddddddddddddddddeeeeeeeeeeeeeeeeffffffffffffffffeeeeeeeeeeeeeeeeaaaaaaaaaaaaaaaa",
            "48af93501fa62adbcd414cce6034d895dda1bf8f132f042098661572e7483094fd12e518ce062c98acee28d95df4416bed31a2f04476c18bb40c84a74b97dc5b",
            "16842d4fa186f56ab33256971fa110f4"
        },
        {
            "000102030405060708090A0B0C0D0E0F","000102030405060708090A0B","000102030405060708090A0B",8,
            "000102030405060708090A0B0C0D0E0F10","0420D7D983D75D84A62AC931BFB22C6917",
            "05EF8A1574D027D2"
        }
    };
    bool ok=true;
    for(size_t i=0; i<sizeof(vectors)/sizeof(vectors[0]); i++)
    {
        uint8_t key[16],iv[12],aad[32],plaintext[96],ciphertext[96],tag[16];
        uint8_t output[96],computed_tag[16];
        size_t aad_length=strlen(vectors[i].aad)/2;
        size_t plaintext_length=strlen(vectors[i].plaintext)/2;
        size_t ciphertext_length=strlen(vectors[i].ciphertext)/2;
        if(!hcrypto_hex2bin(vectors[i].key,key,sizeof(key))
                || !hcrypto_hex2bin(vectors[i].iv,iv,sizeof(iv))
                || !hcrypto_hex2bin(vectors[i].aad,aad,sizeof(aad))
                || !hcrypto_hex2bin(vectors[i].plaintext,plaintext,sizeof(plaintext))
                || !hcrypto_hex2bin(vectors[i].ciphertext,ciphertext,sizeof(ciphertext))
                || !hcrypto_hex2bin(vectors[i].tag,tag,sizeof(tag)))
        {
            ok=false;
            continue;
        }
        hsm4_ccm_context_t context;
        ok=ok && (hsm4_ccm_set_key(&context,key,vectors[i].tag_length)==0);
        memset(output,0,sizeof(output));
        ok=ok && hsm4_ccm_encrypt(&context,iv,12,aad,aad_length,plaintext,plaintext_length,output,computed_tag);
        ok=ok && (memcmp(output,ciphertext,ciphertext_length)==0);
        ok=ok && (memcmp(computed_tag,tag,vectors[i].tag_length)==0);
        memset(output,0,sizeof(output));
        ok=ok && hsm4_ccm_decrypt(&context,iv,12,aad,aad_length,ciphertext,ciphertext_length,tag,output);
        ok=ok && (memcmp(output,plaintext,plaintext_length)==0);
    }
    return ok;
}

static bool hsm4_xts_kat(void)
{
    static const struct
    {
        const char *key;
        const char *tweak;
        const char *plaintext;
        const char *ciphertext;
    } vectors[]=
    {
        {
            "2B7E151628AED2A6ABF7158809CF4F3C000102030405060708090A0B0C0D0E0F",
            "F0F1F2F3F4F5F6F7F8F9FAFBFCFDFEFF",
            "6BC1BEE22E409F96E93D7E117393172AAE2D8A571E03AC9C9EB76FAC45AF8E5130C81C46A35CE411E5FBC1191A0A52EFF69F2445DF4F9B17",
            "E9538251C71D7B80BBE4483FEF497BD1B3DB1A3E60408C575D63FF7DB39F83260869F9E2585FEC9F0B863BF8FD784B8627D16C0DB6D2CFC7"
        },
        {
            "FFFEFDFCFBFAF9F8F7F6F5F4F3F2F1F0BFBEBDBCBBBAB9B8B7B6B5B4B3B2B1B0",
            "9A785634120000000000000000000000",
            "000102030405060708090A0B0C0D0E0F10","98940CEB051BD5BDF267902F6B1B741C69"
        }
    };
    bool ok=true;
    for(size_t i=0; i<sizeof(vectors)/sizeof(vectors[0]); i++)
    {
        uint8_t key[32],tweak[16],plaintext[64],ciphertext[64],output[64];
        size_t plaintext_length=strlen(vectors[i].plaintext)/2;
        size_t ciphertext_length=strlen(vectors[i].ciphertext)/2;
        if(!hcrypto_hex2bin(vectors[i].key,key,sizeof(key))
                || !hcrypto_hex2bin(vectors[i].tweak,tweak,sizeof(tweak))
                || !hcrypto_hex2bin(vectors[i].plaintext,plaintext,sizeof(plaintext))
                || !hcrypto_hex2bin(vectors[i].ciphertext,ciphertext,sizeof(ciphertext)))
        {
            ok=false;
            continue;
        }
        hsm4_xts_context_t context;
        ok=ok && (hsm4_xts_set_key(&context,key)==0);
        memset(output,0,sizeof(output));
        ok=ok && (hsm4_xts_encrypt(plaintext,output,plaintext_length,&context,tweak)==0);
        ok=ok && (memcmp(output,ciphertext,ciphertext_length)==0);
        memset(output,0,sizeof(output));
        ok=ok && (hsm4_xts_decrypt(ciphertext,output,plaintext_length,&context,tweak)==0);
        ok=ok && (memcmp(output,plaintext,plaintext_length)==0);
    }
    return ok;
}

static bool hsm4_negative(void)
{
    uint8_t key[16],iv[12],aad[12],plaintext[32],ciphertext[32],tag[16],output[32];
    bool ok=true;
    ok=ok && hcrypto_hex2bin("000102030405060708090A0B0C0D0E0F",key,sizeof(key));
    ok=ok && hcrypto_hex2bin("000102030405060708090A0B",iv,sizeof(iv));
    ok=ok && hcrypto_hex2bin("000102030405060708090A0B",aad,sizeof(aad));
    ok=ok && hcrypto_hex2bin("000102030405060708090A0B0C0D0E0F101112131415161718191A1B1C1D1E1F",plaintext,sizeof(plaintext));
    hsm4_gcm_context_t gcm;
    ok=ok && (hsm4_gcm_set_key(&gcm,key)==0);
    ok=ok && hsm4_gcm_encrypt(&gcm,iv,12,aad,sizeof(aad),plaintext,sizeof(plaintext),ciphertext,tag);
    uint8_t bad[32];
    memcpy(bad,tag,sizeof(tag));
    bad[0]^=0x01;
    ok=ok && !hsm4_gcm_decrypt(&gcm,iv,12,aad,sizeof(aad),ciphertext,sizeof(ciphertext),bad,output);
    uint8_t bad_nonce[12];
    memcpy(bad_nonce,iv,sizeof(bad_nonce));
    bad_nonce[0]^=0x01;
    ok=ok && !hsm4_gcm_decrypt(&gcm,bad_nonce,12,aad,sizeof(aad),ciphertext,sizeof(ciphertext),tag,output);
    ok=ok && !hsm4_gcm_encrypt(&gcm,iv,0,aad,sizeof(aad),plaintext,sizeof(plaintext),ciphertext,tag);
    ok=ok && (hsm4_gcm_set_key(NULL,key)!=0);

    hsm4_ccm_context_t ccm;
    ok=ok && (hsm4_ccm_set_key(&ccm,key,16)==0);
    ok=ok && hsm4_ccm_encrypt(&ccm,iv,12,aad,sizeof(aad),plaintext,sizeof(plaintext),ciphertext,tag);
    memcpy(bad,tag,sizeof(tag));
    bad[0]^=0x01;
    ok=ok && !hsm4_ccm_decrypt(&ccm,iv,12,aad,sizeof(aad),ciphertext,sizeof(ciphertext),bad,output);
    ok=ok && (hsm4_ccm_set_key(&ccm,key,3)!=0);

    uint8_t xts_key[32],xts_tweak[16];
    memset(xts_key,0x5A,sizeof(xts_key));
    memset(xts_tweak,0xA5,sizeof(xts_tweak));
    hsm4_xts_context_t xts;
    ok=ok && (hsm4_xts_set_key(&xts,xts_key)==0);
    ok=ok && (hsm4_xts_encrypt(plaintext,output,15,&xts,xts_tweak)!=0);
    ok=ok && (hsm4_xts_encrypt(plaintext,output,16,NULL,xts_tweak)!=0);
    ok=ok && (hsm4_xts_set_key(NULL,xts_key)!=0);

    /* 任意长度回原文 */
    for(int mode=0; mode<3; mode++)
    {
        for(size_t length=0; length<=48; length++)
        {
            uint8_t local_plaintext[48],local_ciphertext[48],local_tag[16];
            for(size_t i=0; i<length; i++)
            {
                local_plaintext[i]=(uint8_t)(i*23+11);
            }
            if(mode==0)
            {
                ok=ok && (hsm4_gcm_set_key(&gcm,key)==0);
                ok=ok && hsm4_gcm_encrypt(&gcm,iv,12,aad,sizeof(aad),length?local_plaintext:NULL,length,length?local_ciphertext:NULL,local_tag);
                ok=ok && hsm4_gcm_decrypt(&gcm,iv,12,aad,sizeof(aad),local_ciphertext,length,local_tag,local_plaintext);
            }
            else if(mode==1)
            {
                ok=ok && (hsm4_ccm_set_key(&ccm,key,16)==0);
                ok=ok && hsm4_ccm_encrypt(&ccm,iv,12,aad,sizeof(aad),length?local_plaintext:NULL,length,length?local_ciphertext:NULL,local_tag);
                ok=ok && hsm4_ccm_decrypt(&ccm,iv,12,aad,sizeof(aad),local_ciphertext,length,local_tag,local_plaintext);
            }
            else
            {
                if(length>=16)
                {
                    ok=ok && (hsm4_xts_encrypt(local_plaintext,local_ciphertext,length,&xts,xts_tweak)==0);
                    ok=ok && (hsm4_xts_decrypt(local_ciphertext,local_plaintext,length,&xts,xts_tweak)==0);
                }
            }
            for(size_t i=0; i<length; i++)
            {
                ok=ok && (local_plaintext[i]==(uint8_t)(i*23+11));
            }
        }
    }
    return ok;
}

static bool hsm4_buffer_zero(const void *buffer,size_t length)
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

static bool hsm4_key_state(void)
{
    uint8_t key[16],iv[12],aad[8]= {0},plaintext[16],ciphertext[16],tag[16],output[16];
    for(size_t i=0; i<sizeof(key); i++) key[i]=(uint8_t)(i*7+1);
    for(size_t i=0; i<sizeof(iv); i++) iv[i]=(uint8_t)(i*3+2);
    for(size_t i=0; i<sizeof(plaintext); i++) plaintext[i]=(uint8_t)(i*5+3);
    bool ok=true;
    hsm4_gcm_context_t zero_gcm;
    memset(&zero_gcm,0,sizeof(zero_gcm));
    memset(ciphertext,0xAA,sizeof(ciphertext));
    memset(tag,0xAA,sizeof(tag));
    ok=ok && !hsm4_gcm_encrypt(&zero_gcm,iv,sizeof(iv),aad,sizeof(aad),plaintext,sizeof(plaintext),ciphertext,tag)
         && hsm4_buffer_zero(ciphertext,sizeof(ciphertext)) && hsm4_buffer_zero(tag,sizeof(tag));
    memset(output,0xAA,sizeof(output));
    ok=ok && !hsm4_gcm_decrypt(&zero_gcm,iv,sizeof(iv),aad,sizeof(aad),ciphertext,sizeof(ciphertext),tag,output)
         && hsm4_buffer_zero(output,sizeof(output));
    hsm4_gcm_context_t gcm;
    memset(&gcm,0xAA,sizeof(gcm));
    ok=ok && (hsm4_gcm_set_key(&gcm,NULL)!=0) && hsm4_buffer_zero(&gcm,sizeof(gcm));
    memset(tag,0xAA,sizeof(tag));
    memset(ciphertext,0xAA,sizeof(ciphertext));
    ok=ok && !hsm4_gcm_encrypt(&gcm,iv,sizeof(iv),aad,sizeof(aad),plaintext,sizeof(plaintext),ciphertext,tag)
         && hsm4_buffer_zero(ciphertext,sizeof(ciphertext)) && hsm4_buffer_zero(tag,sizeof(tag));
    ok=ok && (hsm4_gcm_set_key(&gcm,key)==0)
         && hsm4_gcm_encrypt(&gcm,iv,sizeof(iv),aad,sizeof(aad),plaintext,sizeof(plaintext),ciphertext,tag)
         && hsm4_gcm_decrypt(&gcm,iv,sizeof(iv),aad,sizeof(aad),ciphertext,sizeof(ciphertext),tag,output)
         && (memcmp(output,plaintext,sizeof(plaintext))==0);

    hsm4_ccm_context_t zero_ccm;
    memset(&zero_ccm,0,sizeof(zero_ccm));
    memset(ciphertext,0xAA,sizeof(ciphertext));
    memset(output,0xAA,sizeof(output));
    ok=ok && !hsm4_ccm_encrypt(&zero_ccm,iv,12,aad,sizeof(aad),plaintext,sizeof(plaintext),ciphertext,tag)
         && hsm4_buffer_zero(ciphertext,sizeof(ciphertext));
    ok=ok && !hsm4_ccm_decrypt(&zero_ccm,iv,12,aad,sizeof(aad),ciphertext,sizeof(ciphertext),tag,output)
         && hsm4_buffer_zero(output,sizeof(output));
    hsm4_ccm_context_t ccm;
    memset(&ccm,0xAA,sizeof(ccm));
    ok=ok && (hsm4_ccm_set_key(&ccm,key,3)!=0) && hsm4_buffer_zero(&ccm,sizeof(ccm));
    memset(ciphertext,0xAA,sizeof(ciphertext));
    ok=ok && !hsm4_ccm_encrypt(&ccm,iv,12,aad,sizeof(aad),plaintext,sizeof(plaintext),ciphertext,tag)
         && hsm4_buffer_zero(ciphertext,sizeof(ciphertext));
    ok=ok && (hsm4_ccm_set_key(&ccm,key,16)==0)
         && hsm4_ccm_encrypt(&ccm,iv,12,aad,sizeof(aad),plaintext,sizeof(plaintext),ciphertext,tag)
         && hsm4_ccm_decrypt(&ccm,iv,12,aad,sizeof(aad),ciphertext,sizeof(ciphertext),tag,output)
         && (memcmp(output,plaintext,sizeof(plaintext))==0);
    printf("hcrypto sm4 aead key state: %s\r\n",ok?"ok":"failed");
    return ok;
}

static bool hsm4_xts_key_state(void)
{
    uint8_t key[32],tweak[16],data[32],output[32];
    for(size_t i=0; i<sizeof(key); i++) key[i]=(uint8_t)(i*5+1);
    for(size_t i=0; i<sizeof(tweak); i++) tweak[i]=(uint8_t)(i*3+2);
    for(size_t i=0; i<sizeof(data); i++) data[i]=(uint8_t)(i*7+3);
    bool ok=true;
    hsm4_xts_context_t zero_ctx;
    memset(&zero_ctx,0,sizeof(zero_ctx));
    memset(output,0xAA,sizeof(output));
    ok=ok && (hsm4_xts_encrypt(data,output,sizeof(output),&zero_ctx,tweak)!=0)
         && hsm4_buffer_zero(output,sizeof(output));
    memset(output,0xAA,sizeof(output));
    ok=ok && (hsm4_xts_decrypt(data,output,sizeof(output),&zero_ctx,tweak)!=0)
         && hsm4_buffer_zero(output,sizeof(output));
    hsm4_xts_context_t ctx;
    memset(&ctx,0xAA,sizeof(ctx));
    ok=ok && (hsm4_xts_set_key(&ctx,NULL)!=0) && hsm4_buffer_zero(&ctx,sizeof(ctx));
    memset(output,0xAA,sizeof(output));
    ok=ok && (hsm4_xts_encrypt(data,output,sizeof(output),&ctx,tweak)!=0)
         && hsm4_buffer_zero(output,sizeof(output));
    ok=ok && (hsm4_xts_set_key(&ctx,key)==0)
         && (hsm4_xts_encrypt(data,output,sizeof(output),&ctx,tweak)==0)
         && (hsm4_xts_decrypt(output,output,sizeof(output),&ctx,tweak)==0)
         && (memcmp(output,data,sizeof(data))==0);
    memset(&ctx,0xAA,sizeof(ctx));
    ok=ok && (hsm4_xts_set_key(&ctx,NULL)!=0) && hsm4_buffer_zero(&ctx,sizeof(ctx));
    memset(output,0xAA,sizeof(output));
    ok=ok && (hsm4_xts_decrypt(data,output,sizeof(output),&ctx,tweak)!=0)
         && hsm4_buffer_zero(output,sizeof(output));
    printf("hcrypto sm4-xts key state: %s\r\n",ok?"ok":"failed");
    return ok;
}

int main(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool gcm=hsm4_gcm_kat();
    printf("hcrypto sm4-gcm kat %s\r\n",gcm?"ok":"failed");
    bool ccm=hsm4_ccm_kat();
    printf("hcrypto sm4-ccm kat %s\r\n",ccm?"ok":"failed");
    bool xts=hsm4_xts_kat();
    printf("hcrypto sm4-xts kat %s\r\n",xts?"ok":"failed");
    bool negative=hsm4_negative();
    printf("hcrypto sm4 negative %s\r\n",negative?"ok":"failed");
    bool state=hsm4_key_state();
    bool xts_state=hsm4_xts_key_state();
    return (gcm && ccm && xts && negative && state && xts_state)?0:1;
}
