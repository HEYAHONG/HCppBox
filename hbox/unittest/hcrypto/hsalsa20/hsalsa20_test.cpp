/*
 * hbox 单元测试
 * Salsa20 流密码 KAT 与负样本。
 * 向量来源: Salsa20规范/ECRYPT测试向量(key=80 00...00, nonce=0, counter=0)
 * 与 libgcrypt 1.10.3 Salsa20输出向量(key=0..31, nonce=0001020304050607)。
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "hbox.h"

static bool hsalsa20_test_hex(const char *hex,uint8_t *value,size_t value_length)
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

int hsalsa20_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;
    {
        /* 规范向量: key=80||0^31, nonce=0^8, counter=0, 64字节密钥流 */
        uint8_t key[32]= {0},nonce[8]= {0},input[64]= {0},output[64],expected[64];
        key[0]=0x80;
        bool vector_ok=hsalsa20_test_hex(
            "e3be8fdd8beca2e3ea8ef9475b29a6e7003951e1097a5c38d23b7a5fad9f6844"
            "b22c97559e2723c7cbbd3fe4fc8d9a0744652a83e72a9c461876af4d7ef1a117",
            expected,sizeof(expected));
        vector_ok=vector_ok && (hsalsa20_crypt(key,nonce,0,sizeof(input),input,output)==0);
        vector_ok=vector_ok && (memcmp(output,expected,sizeof(expected))==0);
        uint8_t decrypted[64];
        vector_ok=vector_ok && (hsalsa20_crypt(key,nonce,0,sizeof(expected),expected,decrypted)==0);
        vector_ok=vector_ok && (memcmp(decrypted,input,sizeof(input))==0);
        printf("hcrypto salsa20 spec vector: %s\r\n",vector_ok?"ok":"failed");
        ok=ok && vector_ok;
    }
    {
        /* libgcrypt向量: key=0..31, nonce=0001020304050607, plaintext=0..63 */
        uint8_t key[32],nonce[8]= {0,1,2,3,4,5,6,7},input[64],output[64],expected[64];
        for(size_t i=0; i<32; i++)
        {
            key[i]=(uint8_t)i;
        }
        for(size_t i=0; i<64; i++)
        {
            input[i]=(uint8_t)i;
        }
        bool vector_ok=hsalsa20_test_hex(
            "2eac0d5c1c522fc9de7bb9a224e95af83fca56bb6f89cec501fdf60fb2e4d8a3"
            "579e275c727cf1521061d2f8d25bb28acde9374e72075fa7ddc80cd9c08a8543",
            expected,sizeof(expected));
        vector_ok=vector_ok && (hsalsa20_crypt(key,nonce,0,sizeof(input),input,output)==0);
        vector_ok=vector_ok && (memcmp(output,expected,sizeof(expected))==0);
        printf("hcrypto salsa20 libgcrypt vector: %s\r\n",vector_ok?"ok":"failed");
        ok=ok && vector_ok;
    }
    {
        /* 流式更新与计数器连续性 */
        uint8_t key[32],nonce[8]= {0,1,2,3,4,5,6,7};
        for(size_t i=0; i<32; i++)
        {
            key[i]=(uint8_t)(i*3+1);
        }
        uint8_t zeros[128]= {0};
        uint8_t whole[128],chunked[128],block1[64];
        hsalsa20_context_t ctx;
        bool stream_ok=(hsalsa20_crypt(key,nonce,0,sizeof(whole),zeros,whole)==0);
        stream_ok=stream_ok && (hsalsa20_crypt(key,nonce,1,sizeof(block1),zeros,block1)==0);
        stream_ok=stream_ok && (memcmp(whole+64,block1,64)==0);
        stream_ok=stream_ok && (hsalsa20_setkey(&ctx,key)==0);
        stream_ok=stream_ok && (hsalsa20_starts(&ctx,nonce,0)==0);
        stream_ok=stream_ok && (hsalsa20_update(&ctx,1,zeros,chunked)==0);
        stream_ok=stream_ok && (hsalsa20_update(&ctx,17,zeros+1,chunked+1)==0);
        stream_ok=stream_ok && (hsalsa20_update(&ctx,46,zeros+18,chunked+18)==0);
        stream_ok=stream_ok && (hsalsa20_update(&ctx,64,zeros+64,chunked+64)==0);
        stream_ok=stream_ok && (memcmp(whole,chunked,sizeof(whole))==0);
        uint8_t nonce2[8]= {0,1,2,3,4,5,6,8};
        uint8_t other[64];
        stream_ok=stream_ok && (hsalsa20_crypt(key,nonce2,0,sizeof(other),zeros,other)==0);
        stream_ok=stream_ok && (memcmp(other,block1,64)!=0);
        printf("hcrypto salsa20 streaming/counter: %s\r\n",stream_ok?"ok":"failed");
        ok=ok && stream_ok;
    }
    {
        uint8_t key[32]= {0},nonce[8]= {0},data[8]= {0},out[8]= {0};
        hsalsa20_context_t ctx;
        bool argument_ok=true;
        argument_ok=argument_ok && (hsalsa20_setkey(NULL,key)==-1);
        argument_ok=argument_ok && (hsalsa20_setkey(&ctx,NULL)==-1);
        argument_ok=argument_ok && (hsalsa20_setkey(&ctx,key)==0);
        argument_ok=argument_ok && (hsalsa20_starts(NULL,nonce,0)==-1);
        argument_ok=argument_ok && (hsalsa20_starts(&ctx,NULL,0)==-1);
        argument_ok=argument_ok && (hsalsa20_starts(&ctx,nonce,0)==0);
        argument_ok=argument_ok && (hsalsa20_update(NULL,8,data,out)==-1);
        argument_ok=argument_ok && (hsalsa20_update(&ctx,8,NULL,out)==-1);
        argument_ok=argument_ok && (hsalsa20_update(&ctx,8,data,NULL)==-1);
        argument_ok=argument_ok && (hsalsa20_update(&ctx,0,NULL,NULL)==0);
        argument_ok=argument_ok && (hsalsa20_update(&ctx,8,data,out)==0);
        argument_ok=argument_ok && (hsalsa20_crypt(NULL,nonce,0,8,data,out)==-1);
        argument_ok=argument_ok && (hsalsa20_crypt(key,NULL,0,8,data,out)==-1);
        argument_ok=argument_ok && (hsalsa20_crypt(key,nonce,0,8,NULL,out)==-1);
        argument_ok=argument_ok && (hsalsa20_crypt(key,nonce,0,8,data,NULL)==-1);
        argument_ok=argument_ok && (hsalsa20_crypt(key,nonce,0,0,NULL,NULL)==0);
        printf("hcrypto salsa20 invalid/boundary: %s\r\n",argument_ok?"ok":"failed");
        ok=ok && argument_ok;
    }
    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hsalsa20_test(argc,argv);
}
