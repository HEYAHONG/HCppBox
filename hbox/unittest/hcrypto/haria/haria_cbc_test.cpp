/*
 * hbox 单元测试：ARIA-CBC
 * 向量来源: OpenSSL 3.5.5 `enc -aria-128/192/256-cbc`（-nopad）。
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "hbox.h"

static bool haria_cbc_hex2bin(const char *hex,uint8_t *out,size_t out_size)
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

static bool haria_cbc_kat(void)
{
    static const struct
    {
        size_t key_length;
        const char *key;
        const char *iv;
        const char *plaintext;
        const char *ciphertext;
    } vectors[]=
    {
        {
            16,"000102030405060708090a0b0c0d0e0f","000102030405060708090a0b0c0d0e0f",
            "00112233445566778899aabbccddeeff","d87ae512c018266fcd74ddf801efabf9"
        },
        {
            16,"000102030405060708090a0b0c0d0e0f","000102030405060708090a0b0c0d0e0f",
            "6bc1bee22e409f96e93d7e117393172aae2d8a571e03ac9c9eb76fac45af8e51",
            "67a1c9d125df31989fdb98ce0d2b25aa7a4ccd9999e828e958b575680ef1968a"
        },
        {
            24,"000102030405060708090a0b0c0d0e0f1011121314151617","000102030405060708090a0b0c0d0e0f",
            "00112233445566778899aabbccddeeff","b22cdd3ca4ee4d8da19777c93d930eb9"
        },
        {
            24,"000102030405060708090a0b0c0d0e0f1011121314151617","000102030405060708090a0b0c0d0e0f",
            "6bc1bee22e409f96e93d7e117393172aae2d8a571e03ac9c9eb76fac45af8e51",
            "f7986c9f8cbf34a7dcb4b304e79176d50c2c40abe6c5c129806160d870e9da0a"
        },
        {
            32,"000102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f","000102030405060708090a0b0c0d0e0f",
            "00112233445566778899aabbccddeeff","06ad7356394a53e875c70ba8ab0d49d5"
        },
        {
            32,"000102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f","000102030405060708090a0b0c0d0e0f",
            "6bc1bee22e409f96e93d7e117393172aae2d8a571e03ac9c9eb76fac45af8e51",
            "2ed37f9ae588f06c5b2af0929648549e1c8f8816a289e5df05ccdbd0c8ec967c"
        }
    };
    bool ok=true;
    for(size_t i=0; i<(sizeof(vectors)/sizeof(vectors[0])); i++)
    {
        uint8_t key[32],iv[16],iv_copy[16],plaintext[64],expected[64],output[64],decrypted[64];
        size_t key_length=vectors[i].key_length;
        size_t length=strlen(vectors[i].plaintext)/2;
        bool vector_ok=haria_cbc_hex2bin(vectors[i].key,key,key_length);
        vector_ok=vector_ok && haria_cbc_hex2bin(vectors[i].iv,iv,sizeof(iv));
        vector_ok=vector_ok && haria_cbc_hex2bin(vectors[i].plaintext,plaintext,length);
        vector_ok=vector_ok && haria_cbc_hex2bin(vectors[i].ciphertext,expected,length);
        haria_context_t ctx;
        if(vector_ok)
        {
            vector_ok=haria_set_key(&ctx,key,key_length);
        }
        if(vector_ok)
        {
            memcpy(iv_copy,iv,sizeof(iv_copy));
            memset(output,0,sizeof(output));
            vector_ok=(haria_cbc_encrypt_ex(&ctx,iv,plaintext,output,length,true)==0);
            vector_ok=vector_ok && (memcmp(output,expected,length)==0);
            vector_ok=vector_ok && (memcmp(iv,iv_copy,sizeof(iv))==0);
        }
        if(vector_ok)
        {
            memcpy(iv_copy,iv,sizeof(iv_copy));
            memset(decrypted,0,sizeof(decrypted));
            vector_ok=(haria_cbc_encrypt_ex(&ctx,iv,expected,decrypted,length,false)==0);
            vector_ok=vector_ok && (memcmp(decrypted,plaintext,length)==0);
            vector_ok=vector_ok && (memcmp(iv,iv_copy,sizeof(iv))==0);
        }
        printf("hcrypto aria-%u CBC: %s\r\n",(unsigned)(key_length*8),vector_ok?"ok":"failed");
        ok=ok && vector_ok;
    }
    return ok;
}

static bool haria_cbc_inplace(void)
{
    static const uint8_t key[16]=
    {
        0x00,0x01,0x02,0x03,0x04,0x05,0x06,0x07,
        0x08,0x09,0x0a,0x0b,0x0c,0x0d,0x0e,0x0f
    };
    uint8_t iv[16];
    uint8_t plain[64];
    uint8_t cipher[64]= {0};
    uint8_t cipher_ip[64]= {0};
    uint8_t roundtrip[64]= {0};
    uint8_t roundtrip_ip[64]= {0};
    uint8_t iv_ref[16];
    uint8_t iv_ip[16];
    haria_context_t ctx;
    bool ok=haria_set_key(&ctx,key,sizeof(key));
    for(size_t i=0; i<sizeof(iv); i++)
    {
        iv[i]=(uint8_t)(0x30+i);
    }
    for(size_t i=0; i<sizeof(plain); i++)
    {
        plain[i]=(uint8_t)(i*0x1d+0x51);
    }
    memcpy(iv_ref,iv,sizeof(iv));
    memcpy(iv_ip,iv,sizeof(iv));
    /* 4块非原地加密作为参考。 */
    ok=ok && (haria_cbc_encrypt_ex(&ctx,iv_ref,plain,cipher,sizeof(plain),true)==0);
    /* 原地加密：out==in，结果必须与非原地逐字节一致。 */
    memcpy(cipher_ip,plain,sizeof(plain));
    ok=ok && (haria_cbc_encrypt_ex(&ctx,iv_ip,cipher_ip,cipher_ip,sizeof(plain),true)==0);
    ok=ok && (memcmp(cipher,cipher_ip,sizeof(cipher))==0);
    ok=ok && (memcmp(iv_ref,iv,sizeof(iv))==0) && (memcmp(iv_ip,iv,sizeof(iv))==0);
    memcpy(iv_ref,iv,sizeof(iv));
    memcpy(iv_ip,iv,sizeof(iv));
    ok=ok && (haria_cbc_encrypt_ex(&ctx,iv_ref,cipher,roundtrip,sizeof(cipher),false)==0);
    /* 原地解密：out==in，第2块起仍须使用正确的密文链接值。 */
    memcpy(roundtrip_ip,cipher,sizeof(cipher));
    ok=ok && (haria_cbc_encrypt_ex(&ctx,iv_ip,roundtrip_ip,roundtrip_ip,sizeof(cipher),false)==0);
    ok=ok && (memcmp(roundtrip_ip,roundtrip,sizeof(roundtrip))==0);
    ok=ok && (memcmp(roundtrip,plain,sizeof(plain))==0);
    ok=ok && (memcmp(roundtrip_ip,plain,sizeof(plain))==0);
    ok=ok && (memcmp(iv_ip,iv,sizeof(iv))==0);
    /* 原地传入非法长度时不得改动缓冲区。 */
    uint8_t guard[16];
    memset(guard,0xa5,sizeof(guard));
    ok=ok && (haria_cbc_encrypt_ex(&ctx,iv,guard,guard,15,false)==-1);
    ok=ok && (haria_cbc_encrypt_ex(&ctx,iv,guard,guard,17,true)==-1);
    for(size_t i=0; i<sizeof(guard); i++)
    {
        if(guard[i]!=0xa5)
        {
            ok=false;
            break;
        }
    }
    printf("hcrypto aria CBC in-place: %s\r\n",ok?"ok":"failed");
    return ok;
}

static bool haria_cbc_invalid(void)
{
    uint8_t key[16]= {0};
    uint8_t iv[16]= {0};
    uint8_t input[16]= {0};
    uint8_t output[16];
    haria_context_t ctx;
    bool ok=haria_set_key(&ctx,key,sizeof(key));
    memset(output,0xa5,sizeof(output));
    ok=ok && (haria_cbc_encrypt_ex(&ctx,iv,input,output,15,true)==-1);
    ok=ok && (haria_cbc_encrypt_ex(&ctx,iv,input,output,17,false)==-1);
    ok=ok && (haria_cbc_encrypt_ex(NULL,iv,input,output,16,true)==-1);
    ok=ok && (haria_cbc_encrypt_ex(&ctx,NULL,input,output,16,true)==-1);
    ok=ok && (haria_cbc_encrypt_ex(&ctx,iv,NULL,output,16,true)==-1);
    ok=ok && (haria_cbc_encrypt_ex(&ctx,iv,input,NULL,16,true)==-1);
    ok=ok && (haria_cbc_encrypt_ex(&ctx,iv,NULL,NULL,0,true)==0);
    for(size_t i=0; i<sizeof(output); i++)
    {
        if(output[i]!=0xa5)
        {
            ok=false;
            break;
        }
    }
    printf("hcrypto aria CBC: invalid argument %s\r\n",ok?"ok":"failed");
    return ok;
}

int haria_cbc_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=haria_cbc_kat();
    ok=ok && haria_cbc_inplace();
    ok=ok && haria_cbc_invalid();
    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return haria_cbc_test(argc,argv);
}
