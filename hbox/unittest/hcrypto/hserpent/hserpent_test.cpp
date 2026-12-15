/*
 * hbox 单元测试
 * Serpent 分组密码 ECB/模式 KAT 与负样本。
 * ECB基础向量来源: LibTomCrypt serpent_test (Serpent官方提交向量)。
 * 模式向量来源: libgcrypt 1.10.3 (SERPENT128/192/256, CBC/CFB/OFB);
 * CTR由libgcrypt ECB与标准大端128位计数器生成。
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "hbox.h"

static bool hserpent_test_hex(const char *hex,uint8_t *value,size_t value_length)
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

static bool hserpent_test_ecb(void)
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
            32,"8000000000000000000000000000000000000000000000000000000000000000",
            "00000000000000000000000000000000",
            "a223aa1288463c0e2be38ebd825616c0"
        },
        {
            32,"4000000000000000000000000000000000000000000000000000000000000000",
            "00000000000000000000000000000000",
            "eae1d405570174df7df2f9966d509159"
        },
        {
            32,"2000000000000000000000000000000000000000000000000000000000000000",
            "00000000000000000000000000000000",
            "65f37684471e921dc8a30f45b43c4499"
        },
        {
            24,"800000000000000000000000000000000000000000000000",
            "00000000000000000000000000000000",
            "9e274ead9b737bb21efcfca548602689"
        },
        {
            24,"400000000000000000000000000000000000000000000000",
            "00000000000000000000000000000000",
            "92fc8e510399e46a041bf365e7b3ae82"
        },
        {
            24,"200000000000000000000000000000000000000000000000",
            "00000000000000000000000000000000",
            "5e0da386c46ad493dea203fdc6f57d70"
        },
        {
            16,"80000000000000000000000000000000",
            "00000000000000000000000000000000",
            "264e5481eff42a4606abda06c0bfda3d"
        },
        {
            16,"40000000000000000000000000000000",
            "00000000000000000000000000000000",
            "4a231b3bc727993407ac6ec8350e8524"
        },
        {
            16,"20000000000000000000000000000000",
            "00000000000000000000000000000000",
            "e03269f9e9fd853c7d8156df14b98d56"
        },
        {
            16,"000102030405060708090a0b0c0d0e0f",
            "00112233445566778899aabbccddeeff",
            "563e2cf8740a27c164804560391e9b27"
        }
    };
    bool ok=true;
    for(size_t i=0; i<(sizeof(vectors)/sizeof(vectors[0])); i++)
    {
        uint8_t key[32],plaintext[16],expected[16],ciphertext[16],decrypted[16];
        bool vector_ok=hserpent_test_hex(vectors[i].key,key,vectors[i].key_length);
        vector_ok=vector_ok && hserpent_test_hex(vectors[i].plaintext,plaintext,sizeof(plaintext));
        vector_ok=vector_ok && hserpent_test_hex(vectors[i].ciphertext,expected,sizeof(expected));
        hserpent_context_t ctx;
        if(vector_ok)
        {
            vector_ok=hserpent_set_key(&ctx,key,vectors[i].key_length);
        }
        if(vector_ok)
        {
            vector_ok=hserpent_encrypt_block(&ctx,plaintext,ciphertext);
        }
        vector_ok=vector_ok && (memcmp(ciphertext,expected,sizeof(ciphertext))==0);
        vector_ok=vector_ok && hserpent_decrypt_block(&ctx,expected,decrypted);
        vector_ok=vector_ok && (memcmp(decrypted,plaintext,sizeof(decrypted))==0);
        printf("hcrypto serpent ECB vector %u: %s\r\n",(unsigned)i,vector_ok?"ok":"failed");
        ok=ok && vector_ok;
    }
    return ok;
}

static bool hserpent_test_modes(void)
{
    enum
    {
        HSERPENT_MODE_CBC,
        HSERPENT_MODE_CTR,
        HSERPENT_MODE_CFB128,
        HSERPENT_MODE_OFB
    };
    static const struct
    {
        int mode;
        size_t key_length;
        const char *plaintext;
        const char *ciphertext;
    } vectors[]=
    {
        {
            HSERPENT_MODE_CBC,16,
            "6bc1bee22e409f96e93d7e117393172aae2d8a571e03ac9c9eb76fac45af8e51",
            "ad76e539087af6e6b9bcb97f94ecd55289c48f391da6de03951b9c1972f3f074"
        },
        {
            HSERPENT_MODE_CTR,16,
            "6bc1bee22e409f96e93d7e117393172aae2d8a571e03ac9c9eb76fac45af8e51",
            "27bc34d0ae323dba6b03340e495eb6475c33825b9c762da46db23698cc0fad4f"
        },
        {
            HSERPENT_MODE_CFB128,16,
            "6bc1bee22e409f96e93d7e117393172aae2d8a571e03ac9c9eb76fac45af8e51",
            "27bc34d0ae323dba6b03340e495eb647bc333fc352302f9f3277eccb4a862d87"
        },
        {
            HSERPENT_MODE_OFB,16,
            "6bc1bee22e409f96e93d7e117393172aae2d8a571e03ac9c9eb76fac45af8e51",
            "27bc34d0ae323dba6b03340e495eb647a9816ba349014a85f95e7edfb6a39074"
        },
        {
            HSERPENT_MODE_CBC,24,
            "6bc1bee22e409f96e93d7e117393172aae2d8a571e03ac9c9eb76fac45af8e51",
            "950d838eb1b1e76306e115ee8cd0cb82a63ef82847da64025d0b9cfa874be183"
        },
        {
            HSERPENT_MODE_CTR,24,
            "6bc1bee22e409f96e93d7e117393172aae2d8a571e03ac9c9eb76fac45af8e51",
            "1efce5a0f626ed6dc03a725e9779b8663d6a426ff4a34a22d066243f96057319"
        },
        {
            HSERPENT_MODE_CFB128,24,
            "6bc1bee22e409f96e93d7e117393172aae2d8a571e03ac9c9eb76fac45af8e51",
            "1efce5a0f626ed6dc03a725e9779b866a8079f5191ce2cd0696c185e87c1007c"
        },
        {
            HSERPENT_MODE_OFB,24,
            "6bc1bee22e409f96e93d7e117393172aae2d8a571e03ac9c9eb76fac45af8e51",
            "1efce5a0f626ed6dc03a725e9779b8669318a3b1956a08141bf1731b2281410f"
        },
        {
            HSERPENT_MODE_CBC,32,
            "6bc1bee22e409f96e93d7e117393172aae2d8a571e03ac9c9eb76fac45af8e51",
            "a36634058d96b46d69efb2fc0658cdf2e634c18d5c6fd4e831038c8ced9d304e"
        },
        {
            HSERPENT_MODE_CTR,32,
            "6bc1bee22e409f96e93d7e117393172aae2d8a571e03ac9c9eb76fac45af8e51",
            "b5e7211a1da4ad2eb213f6c3038ff0767498cee5fb78d6fa309131d7f1ada952"
        },
        {
            HSERPENT_MODE_CFB128,32,
            "6bc1bee22e409f96e93d7e117393172aae2d8a571e03ac9c9eb76fac45af8e51",
            "b5e7211a1da4ad2eb213f6c3038ff0764e72009d0cbd20c26d5298446deb26cb"
        },
        {
            HSERPENT_MODE_OFB,32,
            "6bc1bee22e409f96e93d7e117393172aae2d8a571e03ac9c9eb76fac45af8e51",
            "b5e7211a1da4ad2eb213f6c3038ff0768568204aa544c2ece36b09a08c5c76fa"
        }
    };
    static const char *mode_names[]= {"CBC","CTR","CFB128","OFB"};
    uint8_t iv[16];
    bool ok=hserpent_test_hex("000102030405060708090a0b0c0d0e0f",iv,sizeof(iv));
    for(size_t i=0; i<(sizeof(vectors)/sizeof(vectors[0])); i++)
    {
        uint8_t key[32],plaintext[64],expected[64],output[64],decrypted[64],work_iv[16];
        const size_t length=strlen(vectors[i].plaintext)/2;
        for(size_t j=0; j<vectors[i].key_length; j++)
        {
            key[j]=(uint8_t)j;
        }
        bool vector_ok=hserpent_test_hex(vectors[i].plaintext,plaintext,length);
        vector_ok=vector_ok && hserpent_test_hex(vectors[i].ciphertext,expected,length);
        hserpent_context_t ctx;
        if(vector_ok)
        {
            vector_ok=hserpent_set_key(&ctx,key,vectors[i].key_length);
        }
        if(vector_ok && vectors[i].mode==HSERPENT_MODE_CBC)
        {
            vector_ok=hserpent_cbc_encrypt_ex(&ctx,iv,plaintext,output,length,true)==0;
            vector_ok=vector_ok && (memcmp(output,expected,length)==0);
            vector_ok=vector_ok && hserpent_cbc_encrypt_ex(&ctx,iv,expected,decrypted,length,false)==0;
            vector_ok=vector_ok && (memcmp(decrypted,plaintext,length)==0);
            memcpy(output,plaintext,length);
            vector_ok=vector_ok && hserpent_cbc_encrypt_ex(&ctx,iv,output,output,length,true)==0;
            vector_ok=vector_ok && (memcmp(output,expected,length)==0);
        }
        else if(vector_ok && vectors[i].mode==HSERPENT_MODE_CTR)
        {
            memcpy(work_iv,iv,16);
            vector_ok=hserpent_ctr_crypt_ex(plaintext,output,length,&ctx,work_iv)==0;
            vector_ok=vector_ok && (memcmp(output,expected,length)==0);
            memcpy(work_iv,iv,16);
            vector_ok=vector_ok && hserpent_ctr_crypt_ex(expected,decrypted,length,&ctx,work_iv)==0;
            vector_ok=vector_ok && (memcmp(decrypted,plaintext,length)==0);
            /* 两次调用与单次调用等价 */
            size_t split=16;
            memcpy(work_iv,iv,16);
            memset(decrypted,0,sizeof(decrypted));
            vector_ok=vector_ok && hserpent_ctr_crypt_ex(plaintext,decrypted,split,&ctx,work_iv)==0;
            vector_ok=vector_ok && hserpent_ctr_crypt_ex(plaintext+split,decrypted+split,length-split,&ctx,work_iv)==0;
            vector_ok=vector_ok && (memcmp(decrypted,expected,length)==0);
        }
        else if(vector_ok)
        {
            size_t num=0;
            memcpy(work_iv,iv,16);
            if(vectors[i].mode==HSERPENT_MODE_CFB128)
            {
                vector_ok=hserpent_cfb128_encrypt_ex(plaintext,output,length,&ctx,work_iv,&num,true)==0;
            }
            else
            {
                vector_ok=hserpent_ofb_encrypt_ex(plaintext,output,length,&ctx,work_iv,&num)==0;
            }
            vector_ok=vector_ok && (memcmp(output,expected,length)==0);
            num=0;
            memcpy(work_iv,iv,16);
            if(vectors[i].mode==HSERPENT_MODE_CFB128)
            {
                vector_ok=vector_ok && hserpent_cfb128_encrypt_ex(expected,decrypted,length,&ctx,work_iv,&num,false)==0;
            }
            else
            {
                vector_ok=vector_ok && hserpent_ofb_encrypt_ex(expected,decrypted,length,&ctx,work_iv,&num)==0;
            }
            vector_ok=vector_ok && (memcmp(decrypted,plaintext,length)==0);
            num=0;
            memcpy(work_iv,iv,16);
            memset(output,0,sizeof(output));
            if(vectors[i].mode==HSERPENT_MODE_CFB128)
            {
                vector_ok=vector_ok && hserpent_cfb128_encrypt_ex(plaintext,output,5,&ctx,work_iv,&num,true)==0;
                vector_ok=vector_ok && hserpent_cfb128_encrypt_ex(plaintext+5,output+5,length-5,&ctx,work_iv,&num,true)==0;
            }
            else
            {
                vector_ok=vector_ok && hserpent_ofb_encrypt_ex(plaintext,output,5,&ctx,work_iv,&num)==0;
                vector_ok=vector_ok && hserpent_ofb_encrypt_ex(plaintext+5,output+5,length-5,&ctx,work_iv,&num)==0;
            }
            vector_ok=vector_ok && (memcmp(output,expected,length)==0);
        }
        printf("hcrypto serpent-%u %s: %s\r\n",(unsigned)(vectors[i].key_length*8),mode_names[vectors[i].mode],vector_ok?"ok":"failed");
        ok=ok && vector_ok;
    }
    return ok;
}

static bool hserpent_test_invalid(void)
{
    static const size_t invalid_lengths[]= {0,8,15,17,23,25,31,33};
    uint8_t key[33]= {0};
    uint8_t block[16]= {0};
    uint8_t out[16]= {0};
    uint8_t iv[16]= {0};
    size_t num=0;
    hserpent_context_t ctx;
    bool ok=true;
    for(size_t i=0; i<(sizeof(invalid_lengths)/sizeof(invalid_lengths[0])); i++)
    {
        ok=ok && !hserpent_set_key(&ctx,key,invalid_lengths[i]);
    }
    ok=ok && !hserpent_set_key(NULL,key,16);
    ok=ok && !hserpent_set_key(&ctx,NULL,16);
    ok=ok && hserpent_set_key(&ctx,key,16);
    ok=ok && !hserpent_encrypt_block(NULL,block,out);
    ok=ok && !hserpent_encrypt_block(&ctx,NULL,out);
    ok=ok && !hserpent_encrypt_block(&ctx,block,NULL);
    ok=ok && !hserpent_decrypt_block(NULL,block,out);
    ok=ok && !hserpent_decrypt_block(&ctx,NULL,out);
    ok=ok && !hserpent_decrypt_block(&ctx,block,NULL);
    ok=ok && (hserpent_cbc_encrypt_ex(&ctx,iv,block,out,15,true)==-1);
    ok=ok && (hserpent_cbc_encrypt_ex(NULL,iv,block,out,16,true)==-1);
    ok=ok && (hserpent_cbc_encrypt_ex(&ctx,NULL,block,out,16,true)==-1);
    ok=ok && (hserpent_cbc_encrypt_ex(&ctx,iv,NULL,out,16,true)==-1);
    ok=ok && (hserpent_cbc_encrypt_ex(&ctx,iv,block,NULL,16,true)==-1);
    ok=ok && (hserpent_cbc_encrypt_ex(&ctx,iv,NULL,NULL,0,true)==0);
    ok=ok && (hserpent_ctr_crypt_ex(NULL,out,16,&ctx,iv)==-1);
    ok=ok && (hserpent_ctr_crypt_ex(block,NULL,16,&ctx,iv)==-1);
    ok=ok && (hserpent_ctr_crypt_ex(block,out,16,NULL,iv)==-1);
    ok=ok && (hserpent_ctr_crypt_ex(block,out,16,&ctx,NULL)==-1);
    ok=ok && (hserpent_ctr_crypt_ex(block,out,0,&ctx,iv)==0);
    num=0;
    ok=ok && (hserpent_cfb128_encrypt_ex(block,out,16,&ctx,iv,NULL,true)==-1);
    num=16;
    ok=ok && (hserpent_cfb128_encrypt_ex(block,out,16,&ctx,iv,&num,true)==-1);
    num=0;
    ok=ok && (hserpent_ofb_encrypt_ex(block,out,16,&ctx,iv,NULL)==-1);
    num=16;
    ok=ok && (hserpent_ofb_encrypt_ex(block,out,16,&ctx,iv,&num)==-1);
    printf("hcrypto serpent invalid/boundary: %s\r\n",ok?"ok":"failed");
    return ok;
}

int hserpent_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=hserpent_test_ecb();
    ok=hserpent_test_modes() && ok;
    ok=hserpent_test_invalid() && ok;
    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hserpent_test(argc,argv);
}
