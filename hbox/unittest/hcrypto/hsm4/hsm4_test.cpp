/*
 * hbox 单元测试
 * 测试内容按组件/子组件拆分。
 */
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <thread>
#include <chrono>
#include <functional>
#include <string>
#include <random>
#include <vector>
#include "hbox.h"

static bool hsm4_test_modes_hex(const char *hex,uint8_t *value,size_t value_length)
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

static bool hsm4_test_modes(void)
{
    enum
    {
        HSM4_MODE_CTR,
        HSM4_MODE_CFB128,
        HSM4_MODE_OFB
    };
    static const struct
    {
        int mode;
        const char *iv;
        const char *plaintext;
        const char *ciphertext;
        const char *next_iv;
    } vectors[]=
    {
        {
            HSM4_MODE_CTR,
            "0123456789ABCDEFFEDCBA9876543210",
            "AAAAAAAAAAAAAAAABBBBBBBBBBBBBBBBCCCCCCCCCCCCCCCCDDDDDDDDDDDDDDDDEEEEEEEEEEEEEEEEFFFFFFFFFFFFFFFFEEEEEEEEEEEEEEEEAAAAAAAAAAAAAAAA",
            "C2B4759E78AC3CF43D0852F4E8D5F9FD7256E8A5FCB65A350EE00630912E44492A0B17E1B85B060D0FBA612D8A95831638B361FD5FFACD942F081485A83CA35D",
            "0123456789abcdeffedcba9876543214"
        },
        {
            HSM4_MODE_CTR,
            "0123456789ABCDEFFEDCBA9876543210",
            "AAAAAAAAAAAAAAAABBBBBBBBBBBBBBBBCCCCCCCCCCCCCC",
            "C2B4759E78AC3CF43D0852F4E8D5F9FD7256E8A5FCB65A",
            "0123456789abcdeffedcba9876543212"
        },
        {
            HSM4_MODE_CFB128,
            "0123456789ABCDEFFEDCBA9876543210",
            "0123456789ABCDEFFEDCBA98765432100123456789ABCDEFFEDCBA9876543210",
            "693D9A535BAD5BB1786F53D7253A70569ED258A85A0467CC92AAB393DD978995",
            NULL
        },
        {
            HSM4_MODE_CFB128,
            "0123456789ABCDEFFEDCBA9876543210",
            "0123456789ABCDEFFEDCBA98765432100123456789ABCD",
            "693D9A535BAD5BB1786F53D7253A70569ED258A85A0467",
            NULL
        },
        {
            HSM4_MODE_OFB,
            "0123456789ABCDEFFEDCBA9876543210",
            "0123456789ABCDEFFEDCBA98765432100123456789ABCDEFFEDCBA9876543210",
            "693D9A535BAD5BB1786F53D7253A7056F2075D28B5235F58D50027E4177D2BCE",
            NULL
        },
        {
            HSM4_MODE_OFB,
            "0123456789ABCDEFFEDCBA9876543210",
            "0123456789ABCDEFFEDCBA98765432100123456789ABCD",
            "693D9A535BAD5BB1786F53D7253A7056F2075D28B5235F",
            NULL
        }
    };
    static const char *mode_names[]= {"CTR","CFB128","OFB"};
    static const uint8_t key[HSM4_BLOCK_SIZE]=
    {
        0x01,0x23,0x45,0x67,0x89,0xAB,0xCD,0xEF,
        0xFE,0xDC,0xBA,0x98,0x76,0x54,0x32,0x10
    };
    bool ok=true;

    hsm4_key_t key_ctx;
    ok=hsm4_set_encrypt_key(key,&key_ctx)==0;

    for(size_t i=0; ok && i<(sizeof(vectors)/sizeof(vectors[0])); i++)
    {
        const size_t length=strlen(vectors[i].plaintext)/2;
        uint8_t iv[HSM4_BLOCK_SIZE];
        uint8_t plaintext[64];
        uint8_t ciphertext[64];
        uint8_t output[64];
        uint8_t decrypted[64];
        uint8_t work_iv[HSM4_BLOCK_SIZE];
        uint8_t next_iv[HSM4_BLOCK_SIZE];

        bool vector_ok=hsm4_test_modes_hex(vectors[i].iv,iv,sizeof(iv));
        vector_ok=vector_ok && hsm4_test_modes_hex(vectors[i].plaintext,plaintext,length);
        vector_ok=vector_ok && hsm4_test_modes_hex(vectors[i].ciphertext,ciphertext,length);

        if(vector_ok && vectors[i].mode==HSM4_MODE_CTR)
        {
            memcpy(work_iv,iv,sizeof(work_iv));
            memset(output,0,sizeof(output));
            vector_ok=(hsm4_ctr_crypt_ex(plaintext,output,length,&key_ctx,work_iv)==0);
            vector_ok=vector_ok && (memcmp(output,ciphertext,length)==0);

            memcpy(work_iv,iv,sizeof(work_iv));
            memset(decrypted,0,sizeof(decrypted));
            vector_ok=vector_ok && (hsm4_ctr_crypt_ex(ciphertext,decrypted,length,&key_ctx,work_iv)==0);
            vector_ok=vector_ok && (memcmp(decrypted,plaintext,length)==0);

            vector_ok=vector_ok && hsm4_test_modes_hex(vectors[i].next_iv,next_iv,sizeof(next_iv));
            vector_ok=vector_ok && (memcmp(work_iv,next_iv,sizeof(next_iv))==0);
        }
        else if(vector_ok)
        {
            size_t num=0;
            memcpy(work_iv,iv,sizeof(work_iv));
            memset(output,0,sizeof(output));
            if(vectors[i].mode==HSM4_MODE_CFB128)
            {
                vector_ok=(hsm4_cfb128_encrypt_ex(plaintext,output,length,&key_ctx,work_iv,&num,true)==0);
            }
            else
            {
                vector_ok=(hsm4_ofb_encrypt_ex(plaintext,output,length,&key_ctx,work_iv,&num)==0);
            }
            vector_ok=vector_ok && (memcmp(output,ciphertext,length)==0);
            vector_ok=vector_ok && (num==(length%HSM4_BLOCK_SIZE));

            num=0;
            memcpy(work_iv,iv,sizeof(work_iv));
            memset(decrypted,0,sizeof(decrypted));
            if(vectors[i].mode==HSM4_MODE_CFB128)
            {
                vector_ok=vector_ok && (hsm4_cfb128_encrypt_ex(ciphertext,decrypted,length,&key_ctx,work_iv,&num,false)==0);
            }
            else
            {
                vector_ok=vector_ok && (hsm4_ofb_encrypt_ex(ciphertext,decrypted,length,&key_ctx,work_iv,&num)==0);
            }
            vector_ok=vector_ok && (memcmp(decrypted,plaintext,length)==0);

            const size_t split=(length>5)?5:length/2;
            if(length>split)
            {
                num=0;
                memcpy(work_iv,iv,sizeof(work_iv));
                memset(output,0,sizeof(output));
                if(vectors[i].mode==HSM4_MODE_CFB128)
                {
                    vector_ok=vector_ok && (hsm4_cfb128_encrypt_ex(plaintext,output,split,&key_ctx,work_iv,&num,true)==0);
                    vector_ok=vector_ok && (hsm4_cfb128_encrypt_ex(plaintext+split,output+split,length-split,&key_ctx,work_iv,&num,true)==0);
                }
                else
                {
                    vector_ok=vector_ok && (hsm4_ofb_encrypt_ex(plaintext,output,split,&key_ctx,work_iv,&num)==0);
                    vector_ok=vector_ok && (hsm4_ofb_encrypt_ex(plaintext+split,output+split,length-split,&key_ctx,work_iv,&num)==0);
                }
                vector_ok=vector_ok && (memcmp(output,ciphertext,length)==0);
                vector_ok=vector_ok && (num==(length%HSM4_BLOCK_SIZE));
            }
        }

        printf("hcrypto sm4 %s: %s\r\n",mode_names[vectors[i].mode],vector_ok?"ok":"failed");
        ok=ok && vector_ok;
    }

    {
        uint8_t iv[HSM4_BLOCK_SIZE]= {0};
        uint8_t data[HSM4_BLOCK_SIZE]= {0};
        uint8_t output[HSM4_BLOCK_SIZE]= {0};
        size_t num=0;
        bool argument_ok=(hsm4_ctr_crypt_ex(NULL,output,16,&key_ctx,iv)==-1);
        argument_ok=argument_ok && (hsm4_ctr_crypt_ex(data,NULL,16,&key_ctx,iv)==-1);
        argument_ok=argument_ok && (hsm4_ctr_crypt_ex(data,output,16,NULL,iv)==-1);
        argument_ok=argument_ok && (hsm4_ctr_crypt_ex(data,output,16,&key_ctx,NULL)==-1);
        argument_ok=argument_ok && (hsm4_cfb128_encrypt_ex(data,output,16,&key_ctx,iv,NULL,true)==-1);
        num=HSM4_BLOCK_SIZE;
        argument_ok=argument_ok && (hsm4_cfb128_encrypt_ex(data,output,16,&key_ctx,iv,&num,true)==-1);
        num=0;
        argument_ok=argument_ok && (hsm4_ofb_encrypt_ex(data,output,16,&key_ctx,iv,NULL)==-1);
        num=HSM4_BLOCK_SIZE;
        argument_ok=argument_ok && (hsm4_ofb_encrypt_ex(data,output,16,&key_ctx,iv,&num)==-1);
        printf("hcrypto sm4 modes: invalid argument %s\r\n",argument_ok?"ok":"failed");
        ok=ok && argument_ok;
    }

    return ok;
}

static bool hsm4_test_cbc_inplace(void)
{
    static const size_t lengths[]= {64,40};
    uint8_t key[16];
    uint8_t iv[16];
    uint8_t plain[64];
    uint8_t cipher[64];
    uint8_t cipher_ip[64];
    uint8_t decrypted[64];
    uint8_t decrypted_ip[64];
    uint8_t iv_ref[16];
    uint8_t iv_ip[16];
    hsm4_key_t encrypt_key;
    hsm4_key_t decrypt_key;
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
    ok=ok && (hsm4_set_encrypt_key(key,&encrypt_key)==0)
       && (hsm4_set_decrypt_key(key,&decrypt_key)==0);
    for(size_t v=0; v<(sizeof(lengths)/sizeof(lengths[0])); v++)
    {
        size_t length=lengths[v];
        size_t aligned_length=((length+HSM4_BLOCK_SIZE-1)/HSM4_BLOCK_SIZE)*HSM4_BLOCK_SIZE;
        memset(cipher,0,sizeof(cipher));
        memset(cipher_ip,0,sizeof(cipher_ip));
        memset(decrypted,0,sizeof(decrypted));
        memset(decrypted_ip,0,sizeof(decrypted_ip));
        memcpy(iv_ref,iv,sizeof(iv));
        memcpy(iv_ip,iv,sizeof(iv));
        hsm4_cbc_encrypt(plain,cipher,length,&encrypt_key,iv_ref,true);
        memcpy(cipher_ip,plain,aligned_length);
        hsm4_cbc_encrypt(cipher_ip,cipher_ip,length,&encrypt_key,iv_ip,true);
        ok=ok && (memcmp(cipher,cipher_ip,sizeof(cipher))==0)
           && (memcmp(iv_ref,iv_ip,sizeof(iv))==0);
        memcpy(iv_ref,iv,sizeof(iv));
        memcpy(iv_ip,iv,sizeof(iv));
        hsm4_cbc_encrypt(cipher,decrypted,length,&decrypt_key,iv_ref,false);
        memcpy(decrypted_ip,cipher,aligned_length);
        hsm4_cbc_encrypt(decrypted_ip,decrypted_ip,length,&decrypt_key,iv_ip,false);
        ok=ok && (memcmp(decrypted,decrypted_ip,length)==0)
           && (memcmp(decrypted,plain,length)==0)
           && (memcmp(decrypted_ip,plain,length)==0)
           && (memcmp(iv_ref,iv_ip,sizeof(iv))==0);
    }
    printf("hcrypto sm4 cbc in-place: %s\r\n",ok?"ok":"failed");
    return ok;
}

int hsm4_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=hsm4_test_modes();
    ok=(ok && hsm4_test_cbc_inplace());
    {
        uint8_t key[16];
        {
            printf("hcrypto sm4 key(sm4):");
            for(size_t i=0; i<sizeof(key); i++)
            {
                key[i]=rand()%0x100;
                printf("%02X",(int)key[i]);
            }
            printf("\r\n");
        }
        uint8_t data[40];
        {
            printf("hcrypto sm4 data(sm4):");
            for(size_t i=0; i<sizeof(data); i++)
            {
                data[i]=rand()%0x100;
                printf("%02X",(int)data[i]);
            }
            printf("\r\n");
        }
        uint8_t data_encrypt[sizeof(data)+HAES_BLOCK_SIZE]= {0};
        {
            hsm4_key_t sm4_key;
            hsm4_set_encrypt_key(key,&sm4_key);
            bool user_key_same=(memcmp(key,sm4_key.user_key,sizeof(key))==0);
            printf("hcrypto sm4 user key %s\r\n",user_key_same?"ok":"failed");
            if(!user_key_same)
            {
                ok=false;
            }
            uint8_t inv[HSM4_BLOCK_SIZE]= {0};
            hsm4_cbc_encrypt(data,data_encrypt,sizeof(data),&sm4_key,inv,true);
        }
        {
            printf("hcrypto sm4 data(encrypt):");
            for(size_t i=0; i<sizeof(data_encrypt); i++)
            {
                printf("%02X",(int)data_encrypt[i]);
            }
            printf("\r\n");
        }
        uint8_t data_decrypt[sizeof(data)+HAES_BLOCK_SIZE]= {0};
        {
            hsm4_key_t sm4_key;
            hsm4_set_decrypt_key(key,&sm4_key);
            uint8_t inv[HSM4_BLOCK_SIZE]= {0};
            hsm4_cbc_encrypt(data_encrypt,data_decrypt,sizeof(data),&sm4_key,inv,false);
        }
        {
            printf("hcrypto sm4 data(decrypt):");
            for(size_t i=0; i<sizeof(data_decrypt); i++)
            {
                printf("%02X",(int)data_decrypt[i]);
            }
            printf("\r\n");
        }
        bool same=(memcmp(data,data_decrypt,sizeof(data))==0);
        printf("hcrypto sm4 %s\r\n",same?"ok":"failed");
        if(!same)
        {
            ok=false;
        }
    }

    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hsm4_test(argc,argv);
}
