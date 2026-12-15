/*
 * hbox 单元测试
 * Twofish 分组密码 KAT 与负样本。
 * ECB向量来源: LibTomCrypt twofish_test (Twofish官方提交向量)。
 * 模式向量来源: libgcrypt 1.10.3 (TWOFISH-128, CBC/CFB/OFB);
 * CTR由libgcrypt ECB与标准大端128位计数器生成。
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "hbox.h"

static bool htwofish_test_hex(const char *hex,uint8_t *value,size_t value_length)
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

static bool htwofish_test_ecb(void)
{
    static const struct
    {
        size_t key_length;
        const char *key;
        const char *plaintext;
        const char *ciphertext;
    } vectors[]=
    {
        {
            16,"9f589f5cf6122c32b6bfec2f2ae8c35a",
            "d491db16e7b1c39e86cb086b789f5419",
            "019f9809de1711858faac3a3ba20fbc3"
        },
        {
            24,"88b2b2706b105e36b446bb6d731a1e88efa71f788965bd44",
            "39da69d6ba4997d585b6dc073ca341b2",
            "182b02d81497ea45f9daacdc29193a65"
        },
        {
            32,"d43bb7556ea32e46f2a282b7d45b4e0d57ff739d4dc92c1bd7fc01700cc8216f",
            "90afe91bb288544f2c32dc239b2635e6",
            "6cb4561c40bf0a9705931cb6d408e7fa"
        },
        {
            16,"000102030405060708090a0b0c0d0e0f",
            "00112233445566778899aabbccddeeff",
            "df8451d26e0504bc19b0a93b049e3203"
        }
    };
    bool ok=true;
    for(size_t i=0; i<(sizeof(vectors)/sizeof(vectors[0])); i++)
    {
        uint8_t key[32],plaintext[16],expected[16],ciphertext[16],decrypted[16];
        bool vector_ok=htwofish_test_hex(vectors[i].key,key,vectors[i].key_length);
        vector_ok=vector_ok && htwofish_test_hex(vectors[i].plaintext,plaintext,sizeof(plaintext));
        vector_ok=vector_ok && htwofish_test_hex(vectors[i].ciphertext,expected,sizeof(expected));
        htwofish_context_t ctx;
        if(vector_ok)
        {
            vector_ok=htwofish_set_key(&ctx,key,vectors[i].key_length);
        }
        if(vector_ok)
        {
            vector_ok=htwofish_encrypt_block(&ctx,plaintext,ciphertext);
        }
        vector_ok=vector_ok && (memcmp(ciphertext,expected,sizeof(ciphertext))==0);
        vector_ok=vector_ok && htwofish_decrypt_block(&ctx,expected,decrypted);
        vector_ok=vector_ok && (memcmp(decrypted,plaintext,sizeof(decrypted))==0);
        printf("hcrypto twofish ECB vector %u: %s\r\n",(unsigned)i,vector_ok?"ok":"failed");
        ok=ok && vector_ok;
    }
    return ok;
}

static bool htwofish_test_modes(void)
{
    enum
    {
        HTWOFISH_MODE_CBC,
        HTWOFISH_MODE_CTR,
        HTWOFISH_MODE_CFB128,
        HTWOFISH_MODE_OFB
    };
    static const struct
    {
        int mode;
        const char *plaintext;
        const char *ciphertext;
    } vectors[]=
    {
        {
            HTWOFISH_MODE_CBC,
            "6bc1bee22e409f96e93d7e117393172aae2d8a571e03ac9c9eb76fac45af8e51",
            "5b7b3760f13bc88e7552d46a3f418a9571f7ebc3ad64f30d0c3efac19e8886bf"
        },
        {
            HTWOFISH_MODE_CTR,
            "6bc1bee22e409f96e93d7e117393172aae2d8a571e03ac9c9eb76fac45af8e51",
            "f4778dd53b5b7651fa3baf4899e9ed8e7df5e19e75216603f88f230317d7c01c"
        },
        {
            HTWOFISH_MODE_CFB128,
            "6bc1bee22e409f96e93d7e117393172aae2d8a571e03ac9c9eb76fac45af8e51",
            "f4778dd53b5b7651fa3baf4899e9ed8e1fc3f75325636904401fd4d1e8871ea9"
        },
        {
            HTWOFISH_MODE_OFB,
            "6bc1bee22e409f96e93d7e117393172aae2d8a571e03ac9c9eb76fac45af8e51",
            "f4778dd53b5b7651fa3baf4899e9ed8ea026ec1323a7d2a93a77402bab68a280"
        }
    };
    static const char *mode_names[]= {"CBC","CTR","CFB128","OFB"};
    uint8_t key[16],iv[16],plaintext[64],expected[64],output[64],decrypted[64],work_iv[16];
    for(size_t i=0; i<sizeof(key); i++)
    {
        key[i]=(uint8_t)i;
    }
    bool ok=htwofish_test_hex("000102030405060708090a0b0c0d0e0f",iv,sizeof(iv));
    htwofish_context_t ctx;
    ok=ok && htwofish_set_key(&ctx,key,sizeof(key));
    for(size_t i=0; i<(sizeof(vectors)/sizeof(vectors[0])); i++)
    {
        const size_t length=strlen(vectors[i].plaintext)/2;
        bool vector_ok=htwofish_test_hex(vectors[i].plaintext,plaintext,length);
        vector_ok=vector_ok && htwofish_test_hex(vectors[i].ciphertext,expected,length);
        if(vector_ok && vectors[i].mode==HTWOFISH_MODE_CBC)
        {
            vector_ok=htwofish_cbc_encrypt_ex(&ctx,iv,plaintext,output,length,true)==0;
            vector_ok=vector_ok && (memcmp(output,expected,length)==0);
            vector_ok=vector_ok && htwofish_cbc_encrypt_ex(&ctx,iv,expected,decrypted,length,false)==0;
            vector_ok=vector_ok && (memcmp(decrypted,plaintext,length)==0);
            memcpy(output,plaintext,length);
            vector_ok=vector_ok && htwofish_cbc_encrypt_ex(&ctx,iv,output,output,length,true)==0;
            vector_ok=vector_ok && (memcmp(output,expected,length)==0);
        }
        else if(vector_ok && vectors[i].mode==HTWOFISH_MODE_CTR)
        {
            memcpy(work_iv,iv,16);
            vector_ok=htwofish_ctr_crypt_ex(plaintext,output,length,&ctx,work_iv)==0;
            vector_ok=vector_ok && (memcmp(output,expected,length)==0);
            memcpy(work_iv,iv,16);
            vector_ok=vector_ok && htwofish_ctr_crypt_ex(expected,decrypted,length,&ctx,work_iv)==0;
            vector_ok=vector_ok && (memcmp(decrypted,plaintext,length)==0);
            memcpy(work_iv,iv,16);
            memset(decrypted,0,sizeof(decrypted));
            vector_ok=vector_ok && htwofish_ctr_crypt_ex(plaintext,decrypted,16,&ctx,work_iv)==0;
            vector_ok=vector_ok && htwofish_ctr_crypt_ex(plaintext+16,decrypted+16,length-16,&ctx,work_iv)==0;
            vector_ok=vector_ok && (memcmp(decrypted,expected,length)==0);
        }
        else if(vector_ok)
        {
            size_t num=0;
            memcpy(work_iv,iv,16);
            if(vectors[i].mode==HTWOFISH_MODE_CFB128)
            {
                vector_ok=htwofish_cfb128_encrypt_ex(plaintext,output,length,&ctx,work_iv,&num,true)==0;
            }
            else
            {
                vector_ok=htwofish_ofb_encrypt_ex(plaintext,output,length,&ctx,work_iv,&num)==0;
            }
            vector_ok=vector_ok && (memcmp(output,expected,length)==0);
            num=0;
            memcpy(work_iv,iv,16);
            if(vectors[i].mode==HTWOFISH_MODE_CFB128)
            {
                vector_ok=vector_ok && htwofish_cfb128_encrypt_ex(expected,decrypted,length,&ctx,work_iv,&num,false)==0;
            }
            else
            {
                vector_ok=vector_ok && htwofish_ofb_encrypt_ex(expected,decrypted,length,&ctx,work_iv,&num)==0;
            }
            vector_ok=vector_ok && (memcmp(decrypted,plaintext,length)==0);
            num=0;
            memcpy(work_iv,iv,16);
            memset(output,0,sizeof(output));
            if(vectors[i].mode==HTWOFISH_MODE_CFB128)
            {
                vector_ok=vector_ok && htwofish_cfb128_encrypt_ex(plaintext,output,5,&ctx,work_iv,&num,true)==0;
                vector_ok=vector_ok && htwofish_cfb128_encrypt_ex(plaintext+5,output+5,length-5,&ctx,work_iv,&num,true)==0;
            }
            else
            {
                vector_ok=vector_ok && htwofish_ofb_encrypt_ex(plaintext,output,5,&ctx,work_iv,&num)==0;
                vector_ok=vector_ok && htwofish_ofb_encrypt_ex(plaintext+5,output+5,length-5,&ctx,work_iv,&num)==0;
            }
            vector_ok=vector_ok && (memcmp(output,expected,length)==0);
        }
        printf("hcrypto twofish %s: %s\r\n",mode_names[vectors[i].mode],vector_ok?"ok":"failed");
        ok=ok && vector_ok;
    }
    return ok;
}

static bool htwofish_test_invalid(void)
{
    static const size_t invalid_lengths[]= {0,8,15,17,23,25,31,33};
    uint8_t key[33]= {0};
    uint8_t block[16]= {0};
    uint8_t out[16]= {0};
    uint8_t iv[16]= {0};
    size_t num=0;
    htwofish_context_t ctx;
    bool ok=true;
    for(size_t i=0; i<(sizeof(invalid_lengths)/sizeof(invalid_lengths[0])); i++)
    {
        ok=ok && !htwofish_set_key(&ctx,key,invalid_lengths[i]);
    }
    ok=ok && !htwofish_set_key(NULL,key,16);
    ok=ok && !htwofish_set_key(&ctx,NULL,16);
    ok=ok && htwofish_set_key(&ctx,key,16);
    ok=ok && !htwofish_encrypt_block(NULL,block,out);
    ok=ok && !htwofish_encrypt_block(&ctx,NULL,out);
    ok=ok && !htwofish_encrypt_block(&ctx,block,NULL);
    ok=ok && !htwofish_decrypt_block(NULL,block,out);
    ok=ok && !htwofish_decrypt_block(&ctx,NULL,out);
    ok=ok && !htwofish_decrypt_block(&ctx,block,NULL);
    ok=ok && (htwofish_cbc_encrypt_ex(&ctx,iv,block,out,15,true)==-1);
    ok=ok && (htwofish_cbc_encrypt_ex(NULL,iv,block,out,16,true)==-1);
    ok=ok && (htwofish_cbc_encrypt_ex(&ctx,NULL,block,out,16,true)==-1);
    ok=ok && (htwofish_cbc_encrypt_ex(&ctx,iv,NULL,out,16,true)==-1);
    ok=ok && (htwofish_cbc_encrypt_ex(&ctx,iv,block,NULL,16,true)==-1);
    ok=ok && (htwofish_cbc_encrypt_ex(&ctx,iv,NULL,NULL,0,true)==0);
    ok=ok && (htwofish_ctr_crypt_ex(NULL,out,16,&ctx,iv)==-1);
    ok=ok && (htwofish_ctr_crypt_ex(block,NULL,16,&ctx,iv)==-1);
    ok=ok && (htwofish_ctr_crypt_ex(block,out,16,NULL,iv)==-1);
    ok=ok && (htwofish_ctr_crypt_ex(block,out,16,&ctx,NULL)==-1);
    ok=ok && (htwofish_ctr_crypt_ex(block,out,0,&ctx,iv)==0);
    num=0;
    ok=ok && (htwofish_cfb128_encrypt_ex(block,out,16,&ctx,iv,NULL,true)==-1);
    num=16;
    ok=ok && (htwofish_cfb128_encrypt_ex(block,out,16,&ctx,iv,&num,true)==-1);
    num=0;
    ok=ok && (htwofish_ofb_encrypt_ex(block,out,16,&ctx,iv,NULL)==-1);
    num=16;
    ok=ok && (htwofish_ofb_encrypt_ex(block,out,16,&ctx,iv,&num)==-1);
    printf("hcrypto twofish invalid/boundary: %s\r\n",ok?"ok":"failed");
    return ok;
}

int htwofish_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=htwofish_test_ecb();
    ok=htwofish_test_modes() && ok;
    ok=htwofish_test_invalid() && ok;
    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return htwofish_test(argc,argv);
}
