/*
 * hbox 单元测试：AES-CBC-CTS（NIST SP 800-38A Addendum）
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

struct haes_cts_vector
{
    int bits;
    const char *key;
    const char *iv;
    haes_cts_mode_t mode;
    const char *plaintext;
    const char *ciphertext;
};

static bool haes_cts_kat(void)
{
    static const struct haes_cts_vector vectors[]=
    {
        /* OpenSSL evpciph_aes_cts.txt */
        {128,"636869636b656e207465726979616b69","00000000000000000000000000000000",HAES_CTS_CS1,"4920776f756c64206c696b652074686520","97c6353568f2bf8cb4d8a580362da7ff7f"},
        {128,"636869636b656e207465726979616b69","00000000000000000000000000000000",HAES_CTS_CS2,"4920776f756c64206c696b652074686520","c6353568f2bf8cb4d8a580362da7ff7f97"},
        {128,"636869636b656e207465726979616b69","00000000000000000000000000000000",HAES_CTS_CS3,"4920776f756c64206c696b652074686520","c6353568f2bf8cb4d8a580362da7ff7f97"},
        {128,"636869636b656e207465726979616b69","00000000000000000000000000000000",HAES_CTS_CS1,"4920776f756c64206c696b65207468652047656e6572616c20476175277320","97687268d6ecccc0c07b25e25ecfe5fc00783e0efdb2c1d445d4c8eff7ed22"},
        {128,"636869636b656e207465726979616b69","00000000000000000000000000000000",HAES_CTS_CS2,"4920776f756c64206c696b65207468652047656e6572616c20476175277320","fc00783e0efdb2c1d445d4c8eff7ed2297687268d6ecccc0c07b25e25ecfe5"},
        {128,"636869636b656e207465726979616b69","00000000000000000000000000000000",HAES_CTS_CS3,"4920776f756c64206c696b65207468652047656e6572616c20476175277320","fc00783e0efdb2c1d445d4c8eff7ed2297687268d6ecccc0c07b25e25ecfe5"},
        {128,"636869636b656e207465726979616b69","00000000000000000000000000000000",HAES_CTS_CS1,"4920776f756c64206c696b65207468652047656e6572616c2047617527732043","97687268d6ecccc0c07b25e25ecfe58439312523a78662d5be7fcbcc98ebf5a8"},
        {128,"636869636b656e207465726979616b69","00000000000000000000000000000000",HAES_CTS_CS2,"4920776f756c64206c696b65207468652047656e6572616c2047617527732043","97687268d6ecccc0c07b25e25ecfe58439312523a78662d5be7fcbcc98ebf5a8"},
        {128,"636869636b656e207465726979616b69","00000000000000000000000000000000",HAES_CTS_CS3,"4920776f756c64206c696b65207468652047656e6572616c2047617527732043","39312523a78662d5be7fcbcc98ebf5a897687268d6ecccc0c07b25e25ecfe584"},
        {192,"636869636b656e207465726979616b69636869636b656e20","000102030405060708090A0B0C0D0E0F",HAES_CTS_CS1,"4920776f756c64206c696b652074686520","e9de1b402de8f79f947cc6b5880588d9b6"},
        {192,"636869636b656e207465726979616b69636869636b656e20","000102030405060708090A0B0C0D0E0F",HAES_CTS_CS2,"4920776f756c64206c696b652074686520","de1b402de8f79f947cc6b5880588d9b6e9"},
        {192,"636869636b656e207465726979616b69636869636b656e20","000102030405060708090A0B0C0D0E0F",HAES_CTS_CS3,"4920776f756c64206c696b652074686520","de1b402de8f79f947cc6b5880588d9b6e9"},
        {192,"636869636b656e207465726979616b69636869636b656e20","000102030405060708090A0B0C0D0E0F",HAES_CTS_CS1,"4920776f756c64206c696b65207468652047656e6572616c20476175277320","e9de17d6248fb492bdea1fb2e09c8edea2b610546f3b1e1d231821e283e153"},
        {192,"636869636b656e207465726979616b69636869636b656e20","000102030405060708090A0B0C0D0E0F",HAES_CTS_CS2,"4920776f756c64206c696b65207468652047656e6572616c20476175277320","dea2b610546f3b1e1d231821e283e153e9de17d6248fb492bdea1fb2e09c8e"}
    };
    bool ok=true;
    for(size_t i=0; i<sizeof(vectors)/sizeof(vectors[0]); i++)
    {
        uint8_t key[24],iv[16],plaintext[64],ciphertext[64],output[64];
        size_t key_length=(size_t)vectors[i].bits/8;
        size_t plaintext_length=strlen(vectors[i].plaintext)/2;
        size_t ciphertext_length=strlen(vectors[i].ciphertext)/2;
        if(!hcrypto_hex2bin(vectors[i].key,key,sizeof(key))
                || !hcrypto_hex2bin(vectors[i].iv,iv,sizeof(iv))
                || !hcrypto_hex2bin(vectors[i].plaintext,plaintext,sizeof(plaintext))
                || !hcrypto_hex2bin(vectors[i].ciphertext,ciphertext,sizeof(ciphertext)))
        {
            ok=false;
            continue;
        }
        haes_key_t encrypt_key;
        haes_key_t decrypt_key;
        ok=ok && (haes_set_encrypt_key(key,(int)key_length*8,&encrypt_key)==0);
        ok=ok && (haes_set_decrypt_key(key,(int)key_length*8,&decrypt_key)==0);
        memset(output,0,sizeof(output));
        ok=ok && (haes_cbc_cts_encrypt(plaintext,output,plaintext_length,&encrypt_key,iv,vectors[i].mode)==0);
        ok=ok && (memcmp(output,ciphertext,ciphertext_length)==0);
        memset(output,0,sizeof(output));
        ok=ok && (haes_cbc_cts_decrypt(ciphertext,output,plaintext_length,&decrypt_key,iv,vectors[i].mode)==0);
        ok=ok && (memcmp(output,plaintext,plaintext_length)==0);
    }
    return ok;
}

static bool haes_cts_boundaries(void)
{
    uint8_t key[24],iv[16];
    bool ok=true;
    ok=ok && hcrypto_hex2bin("000102030405060708090A0B0C0D0E0F1011121314151617",key,sizeof(key));
    ok=ok && hcrypto_hex2bin("000102030405060708090A0B0C0D0E0F",iv,sizeof(iv));
    haes_key_t encrypt_key;
    haes_key_t decrypt_key;
    ok=ok && (haes_set_encrypt_key(key,192,&encrypt_key)==0);
    ok=ok && (haes_set_decrypt_key(key,192,&decrypt_key)==0);
    ok=ok && (haes_cbc_cts_encrypt(key,key,15,&encrypt_key,iv,HAES_CTS_CS1)!=0);
    ok=ok && (haes_cbc_cts_encrypt(key,key,16,&encrypt_key,iv,(haes_cts_mode_t)0)!=0);

    for(size_t length=16; length<=80; length++)
    {
        for(int mode=HAES_CTS_CS1; mode<=HAES_CTS_CS3; mode++)
        {
            uint8_t plaintext[80],ciphertext[80],output[80];
            for(size_t i=0; i<length; i++)
            {
                plaintext[i]=(uint8_t)(i*3+1);
            }
            ok=ok && (haes_cbc_cts_encrypt(plaintext,ciphertext,length,&encrypt_key,iv,(haes_cts_mode_t)mode)==0);
            ok=ok && (haes_cbc_cts_decrypt(ciphertext,output,length,&decrypt_key,iv,(haes_cts_mode_t)mode)==0);
            ok=ok && (memcmp(output,plaintext,length)==0);
        }
    }
    return ok;
}

int main(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool kat=haes_cts_kat();
    printf("hcrypto aes-cts kat %s\r\n",kat?"ok":"failed");
    bool boundary=haes_cts_boundaries();
    printf("hcrypto aes-cts boundary %s\r\n",boundary?"ok":"failed");
    return (kat && boundary)?0:1;
}
