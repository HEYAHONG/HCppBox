/*
 * hbox 单元测试：AES密钥包装（RFC 3394 / RFC 5649）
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

struct haes_wrap_vector
{
    int bits;
    const char *key;
    const char *plaintext;
    const char *ciphertext;
    bool padded;
};

static bool haes_wrap_kat(void)
{
    static const struct haes_wrap_vector vectors[]=
    {
        /* OpenSSL evpciph_aes_wrap.txt（RFC 3394） */
        {128,"000102030405060708090A0B0C0D0E0F","00112233445566778899AABBCCDDEEFF","1FA68B0A8112B447AEF34BD8FB5A7B829D3E862371D2CFE5",false},
        {192,"000102030405060708090A0B0C0D0E0F1011121314151617","00112233445566778899AABBCCDDEEFF","96778B25AE6CA435F92B5B97C050AED2468AB8A17AD84E5D",false},
        {256,"000102030405060708090A0B0C0D0E0F101112131415161718191A1B1C1D1E1F","00112233445566778899AABBCCDDEEFF","64E8C3F9CE0F5BA263E9777905818A2A93C8191E7D6E8AE7",false},
        {192,"000102030405060708090A0B0C0D0E0F1011121314151617","00112233445566778899AABBCCDDEEFF0001020304050607","031D33264E15D33268F24EC260743EDCE1C6C7DDEE725A936BA814915C6762D2",false},
        {256,"000102030405060708090A0B0C0D0E0F101112131415161718191A1B1C1D1E1F","00112233445566778899AABBCCDDEEFF0001020304050607","A8F9BC1612C68B3FF6E6F4FBE30E71E4769C8B80A32CB8958CD5D17D6B254DA1",false},
        {256,"000102030405060708090A0B0C0D0E0F101112131415161718191A1B1C1D1E1F","00112233445566778899AABBCCDDEEFF000102030405060708090A0B0C0D0E0F","28C9F404C4B810F4CBCCB35CFB87F8263F5786E2D80ED326CBC7F0E71A99F43BFB988B9B7A02DD21",false},
        /* OpenSSL evpciph_aes_wrap.txt（RFC 5649） */
        {192,"5840df6e29b02af1ab493b705bf16ea1ae8338f4dcc176a8","c37b7e6492584340bed12207808941155068f738","138bdeaa9b8fa7fc61f97742e72248ee5ae6ae5360d1ae6a5f54f373fa543b6a",true},
        {192,"5840df6e29b02af1ab493b705bf16ea1ae8338f4dcc176a8","466f7250617369","afbeb0f07dfbf5419200f2ccb50bb24f",true},
        {128,"5840df6e29b02af1ab493b705bf16ea1","c37b7e6492584340bed12207808941155068f738","ed9f0ecfbb761b7365838733e3f42f81a049f077e901f63bfe0519e8a12e9bcf",true},
        {256,"5840df6e29b02af1ab493b705bf16ea1ae8338f4dcc176a80001020304050607","c37b7e6492584340bed12207808941155068f738","a3696fe696c7baa90972a62d5a334c353ca01cd2d02cb407d72a231e01ead9dd",true}
    };
    bool ok=true;
    for(size_t i=0; i<sizeof(vectors)/sizeof(vectors[0]); i++)
    {
        uint8_t key[32],plaintext[64],ciphertext[64],output[64];
        size_t key_length=(size_t)vectors[i].bits/8;
        size_t plaintext_length=strlen(vectors[i].plaintext)/2;
        size_t ciphertext_length=strlen(vectors[i].ciphertext)/2;
        size_t output_length=0;
        if(!hcrypto_hex2bin(vectors[i].key,key,sizeof(key))
                || !hcrypto_hex2bin(vectors[i].plaintext,plaintext,sizeof(plaintext))
                || !hcrypto_hex2bin(vectors[i].ciphertext,ciphertext,sizeof(ciphertext)))
        {
            ok=false;
            continue;
        }
        int result;
        if(vectors[i].padded)
        {
            result=haes_wrap_pad_key(key,(int)key_length*8,plaintext,plaintext_length,output,&output_length);
        }
        else
        {
            result=haes_wrap_key(key,(int)key_length*8,plaintext,plaintext_length,output,&output_length);
        }
        ok=ok && (result==0);
        ok=ok && (output_length==ciphertext_length);
        ok=ok && (memcmp(output,ciphertext,ciphertext_length)==0);

        memset(output,0,sizeof(output));
        output_length=0;
        if(vectors[i].padded)
        {
            result=haes_unwrap_pad_key(key,(int)key_length*8,ciphertext,ciphertext_length,output,&output_length);
        }
        else
        {
            result=haes_unwrap_key(key,(int)key_length*8,ciphertext,ciphertext_length,output,&output_length);
        }
        ok=ok && (result==0);
        ok=ok && (output_length==plaintext_length);
        ok=ok && (memcmp(output,plaintext,plaintext_length)==0);
    }
    return ok;
}

static bool haes_wrap_negative(void)
{
    uint8_t key[32],plaintext[32],ciphertext[40],output[40];
    bool ok=true;
    size_t output_length=0;
    ok=ok && hcrypto_hex2bin("000102030405060708090A0B0C0D0E0F101112131415161718191A1B1C1D1E1F",key,sizeof(key));
    ok=ok && hcrypto_hex2bin("00112233445566778899AABBCCDDEEFF0001020304050607",plaintext,sizeof(plaintext));
    /* 非法长度 */
    ok=ok && (haes_wrap_key(key,128,plaintext,8,ciphertext,&output_length)!=0);
    ok=ok && (haes_wrap_key(key,128,plaintext,18,ciphertext,&output_length)!=0);
    ok=ok && (haes_wrap_pad_key(key,128,plaintext,0,ciphertext,&output_length)!=0);
    ok=ok && (haes_wrap_key(key,100,plaintext,16,ciphertext,&output_length)!=0);

    /* 错误KEK必须解包失败且输出被清零 */
    size_t ciphertext_length=0;
    ok=ok && (haes_wrap_key(key,256,plaintext,24,ciphertext,&ciphertext_length)==0);
    uint8_t bad_key[32];
    memcpy(bad_key,key,sizeof(bad_key));
    bad_key[0]^=0x01;
    memset(output,0xAA,sizeof(output));
    output_length=0;
    ok=ok && (haes_unwrap_key(bad_key,256,ciphertext,ciphertext_length,output,&output_length)!=0);
    for(size_t i=0; i<24; i++)
    {
        ok=ok && (output[i]==0);
    }

    /* 篡改包装结果必须失败 */
    uint8_t bad_ciphertext[40];
    memcpy(bad_ciphertext,ciphertext,sizeof(bad_ciphertext));
    bad_ciphertext[0]^=0x01;
    ok=ok && (haes_unwrap_key(key,256,bad_ciphertext,ciphertext_length,output,&output_length)!=0);

    /* RFC 5649填充被破坏必须失败 */
    size_t padded_length=0;
    bool pad_wrap_ok=(haes_wrap_pad_key(key,256,plaintext,17,ciphertext,&padded_length)==0);
    ok=ok && pad_wrap_ok;
    if(pad_wrap_ok && (padded_length>0U) && (padded_length<=sizeof(bad_ciphertext)))
    {
        memcpy(bad_ciphertext,ciphertext,padded_length);
        bad_ciphertext[padded_length-1U]^=0x01;
        ok=ok && (haes_unwrap_pad_key(key,256,bad_ciphertext,padded_length,output,&output_length)!=0);
    }
    else
    {
        ok=false;
    }

    /* 输入长度不足仍返回错误 */
    ok=ok && (haes_unwrap_key(key,256,ciphertext,8,output,&output_length)!=0);

    /* RFC 3394要求n>=2，16字节输入(n=1)即使A等于默认IV也必须拒绝 */
    {
        /* 该输入经旧实现(n=1)解包后A恰好等于默认IV，修复前会被错误接受 */
        uint8_t short_wrapped[16];
        ok=ok && hcrypto_hex2bin("c8c2cf7135ac3024994ba1ac4015b75b",short_wrapped,sizeof(short_wrapped));
        output_length=sizeof(output);
        ok=ok && (haes_unwrap_key(key,256,short_wrapped,sizeof(short_wrapped),output,&output_length)!=0);
    }

    /* 任意长度（含整块与非整块）回原文 */
    for(size_t length=1; length<=40; length++)
    {
        uint8_t local_plaintext[40],local_ciphertext[64],local_output[40];
        for(size_t i=0; i<length; i++)
        {
            local_plaintext[i]=(uint8_t)(i*5+1);
        }
        size_t local_length=0;
        ok=ok && (haes_wrap_pad_key(key,256,local_plaintext,length,local_ciphertext,&local_length)==0);
        ok=ok && (haes_unwrap_pad_key(key,256,local_ciphertext,local_length,local_output,&local_length)==0);
        ok=ok && (local_length==length);
        ok=ok && (memcmp(local_output,local_plaintext,length)==0);
    }
    for(size_t length=16; length<=40; length+=8)
    {
        uint8_t local_plaintext[40],local_ciphertext[64],local_output[40];
        for(size_t i=0; i<length; i++)
        {
            local_plaintext[i]=(uint8_t)(i*7+3);
        }
        size_t local_length=0;
        ok=ok && (haes_wrap_key(key,256,local_plaintext,length,local_ciphertext,&local_length)==0);
        ok=ok && (haes_unwrap_key(key,256,local_ciphertext,local_length,local_output,&local_length)==0);
        ok=ok && (local_length==length);
        ok=ok && (memcmp(local_output,local_plaintext,length)==0);
    }
    return ok;
}

int main(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool kat=haes_wrap_kat();
    printf("hcrypto aes-wrap kat %s\r\n",kat?"ok":"failed");
    bool negative=haes_wrap_negative();
    printf("hcrypto aes-wrap negative %s\r\n",negative?"ok":"failed");
    return (kat && negative)?0:1;
}
