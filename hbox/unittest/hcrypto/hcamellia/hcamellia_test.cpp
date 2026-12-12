/*
 * hbox 单元测试
 * Camellia已知答案测试。
 * 向量来源: OpenSSL test/recipes/30-test_evp_data/evpciph_camellia.txt
 * (RFC 3713 128/192/256位ECB单块向量)。
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "hbox.h"

static bool hcamellia_test_hex(const char *hex,uint8_t *value,size_t value_length)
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

static bool hcamellia_test_modes(void)
{
    enum
    {
        HCAMELLIA_MODE_CTR,
        HCAMELLIA_MODE_CFB128,
        HCAMELLIA_MODE_OFB
    };
    static const struct
    {
        int mode;
        const char *key;
        const char *iv;
        const char *plaintext;
        const char *ciphertext;
        const char *next_iv;
    } vectors[]=
    {
        {
            HCAMELLIA_MODE_CTR,
            "7691BE035E5020A8AC6E618529F9A0DC",
            "00E0017B27777F3F4A1786F000000001",
            "000102030405060708090A0B0C0D0E0F101112131415161718191A1B1C1D1E1F20212223",
            "B19D1FCDCB75EB882F849CE24D85CF739CE64B2B5C9D73F14F2D5D9DCE9889CDDF508696",
            "00e0017b27777f3f4a1786f000000004"
        },
        {
            HCAMELLIA_MODE_CTR,
            "AE6852F8121067CC4BF7A5765577F39E",
            "00000030000000000000000000000001",
            "53696E676C6520626C6F636B206D7367",
            "D09DC29A8214619A20877C76DB1F0B3F",
            "00000030000000000000000000000002"
        },
        {
            HCAMELLIA_MODE_CFB128,
            "2B7E151628AED2A6ABF7158809CF4F3C",
            "000102030405060708090A0B0C0D0E0F",
            "6BC1BEE22E409F96E93D7E117393172A",
            "14F7646187817EB586599146B82BD719",
            NULL
        },
        {
            HCAMELLIA_MODE_CFB128,
            "2B7E151628AED2A6ABF7158809CF4F3C",
            "000102030405060708090A0B0C0D0E0F",
            "6BC1BEE22E409F96E93D7E1173",
            "14F7646187817EB586599146B8",
            NULL
        },
        {
            HCAMELLIA_MODE_OFB,
            "2B7E151628AED2A6ABF7158809CF4F3C",
            "000102030405060708090A0B0C0D0E0F",
            "6BC1BEE22E409F96E93D7E117393172A",
            "14F7646187817EB586599146B82BD719",
            NULL
        },
        {
            HCAMELLIA_MODE_OFB,
            "2B7E151628AED2A6ABF7158809CF4F3C",
            "000102030405060708090A0B0C0D0E0F",
            "6BC1BEE22E409F96E93D7E1173",
            "14F7646187817EB586599146B8",
            NULL
        }
    };
    static const char *mode_names[]= {"CTR","CFB128","OFB"};
    bool ok=true;

    for(size_t i=0; i<(sizeof(vectors)/sizeof(vectors[0])); i++)
    {
        const size_t key_length=strlen(vectors[i].key)/2;
        const size_t length=strlen(vectors[i].plaintext)/2;
        uint8_t key[32];
        uint8_t iv[16];
        uint8_t plaintext[64];
        uint8_t ciphertext[64];
        uint8_t output[64];
        uint8_t decrypted[64];
        uint8_t work_iv[16];
        uint8_t next_iv[16];

        bool vector_ok=hcamellia_test_hex(vectors[i].key,key,key_length);
        vector_ok=vector_ok && hcamellia_test_hex(vectors[i].iv,iv,sizeof(iv));
        vector_ok=vector_ok && hcamellia_test_hex(vectors[i].plaintext,plaintext,length);
        vector_ok=vector_ok && hcamellia_test_hex(vectors[i].ciphertext,ciphertext,length);

        hcamellia_context_t key_ctx;
        if(vector_ok)
        {
            vector_ok=hcamellia_set_key(&key_ctx,key,key_length);
        }

        if(vector_ok && vectors[i].mode==HCAMELLIA_MODE_CTR)
        {
            memcpy(work_iv,iv,sizeof(work_iv));
            memset(output,0,sizeof(output));
            vector_ok=(hcamellia_ctr_crypt_ex(plaintext,output,length,&key_ctx,work_iv)==0);
            vector_ok=vector_ok && (memcmp(output,ciphertext,length)==0);

            memcpy(work_iv,iv,sizeof(work_iv));
            memset(decrypted,0,sizeof(decrypted));
            vector_ok=vector_ok && (hcamellia_ctr_crypt_ex(ciphertext,decrypted,length,&key_ctx,work_iv)==0);
            vector_ok=vector_ok && (memcmp(decrypted,plaintext,length)==0);

            vector_ok=vector_ok && hcamellia_test_hex(vectors[i].next_iv,next_iv,sizeof(next_iv));
            vector_ok=vector_ok && (memcmp(work_iv,next_iv,sizeof(next_iv))==0);
        }
        else if(vector_ok)
        {
            size_t num=0;
            memcpy(work_iv,iv,sizeof(work_iv));
            memset(output,0,sizeof(output));
            if(vectors[i].mode==HCAMELLIA_MODE_CFB128)
            {
                vector_ok=(hcamellia_cfb128_encrypt_ex(plaintext,output,length,&key_ctx,work_iv,&num,true)==0);
            }
            else
            {
                vector_ok=(hcamellia_ofb_encrypt_ex(plaintext,output,length,&key_ctx,work_iv,&num)==0);
            }
            vector_ok=vector_ok && (memcmp(output,ciphertext,length)==0);
            vector_ok=vector_ok && (num==(length%16));

            num=0;
            memcpy(work_iv,iv,sizeof(work_iv));
            memset(decrypted,0,sizeof(decrypted));
            if(vectors[i].mode==HCAMELLIA_MODE_CFB128)
            {
                vector_ok=vector_ok && (hcamellia_cfb128_encrypt_ex(ciphertext,decrypted,length,&key_ctx,work_iv,&num,false)==0);
            }
            else
            {
                vector_ok=vector_ok && (hcamellia_ofb_encrypt_ex(ciphertext,decrypted,length,&key_ctx,work_iv,&num)==0);
            }
            vector_ok=vector_ok && (memcmp(decrypted,plaintext,length)==0);

            const size_t split=(length>5)?5:length/2;
            if(length>split)
            {
                num=0;
                memcpy(work_iv,iv,sizeof(work_iv));
                memset(output,0,sizeof(output));
                if(vectors[i].mode==HCAMELLIA_MODE_CFB128)
                {
                    vector_ok=vector_ok && (hcamellia_cfb128_encrypt_ex(plaintext,output,split,&key_ctx,work_iv,&num,true)==0);
                    vector_ok=vector_ok && (hcamellia_cfb128_encrypt_ex(plaintext+split,output+split,length-split,&key_ctx,work_iv,&num,true)==0);
                }
                else
                {
                    vector_ok=vector_ok && (hcamellia_ofb_encrypt_ex(plaintext,output,split,&key_ctx,work_iv,&num)==0);
                    vector_ok=vector_ok && (hcamellia_ofb_encrypt_ex(plaintext+split,output+split,length-split,&key_ctx,work_iv,&num)==0);
                }
                vector_ok=vector_ok && (memcmp(output,ciphertext,length)==0);
                vector_ok=vector_ok && (num==(length%16));
            }
        }

        printf("hcrypto camellia %s: %s\r\n",mode_names[vectors[i].mode],vector_ok?"ok":"failed");
        ok=ok && vector_ok;
    }

    {
        uint8_t key[16]= {0};
        uint8_t iv[16]= {0};
        uint8_t data[16]= {0};
        uint8_t output[16]= {0};
        size_t num=0;
        hcamellia_context_t key_ctx;
        bool argument_ok=hcamellia_set_key(&key_ctx,key,sizeof(key));
        argument_ok=argument_ok && (hcamellia_ctr_crypt_ex(NULL,output,16,&key_ctx,iv)==-1);
        argument_ok=argument_ok && (hcamellia_ctr_crypt_ex(data,NULL,16,&key_ctx,iv)==-1);
        argument_ok=argument_ok && (hcamellia_ctr_crypt_ex(data,output,16,NULL,iv)==-1);
        argument_ok=argument_ok && (hcamellia_ctr_crypt_ex(data,output,16,&key_ctx,NULL)==-1);
        argument_ok=argument_ok && (hcamellia_cfb128_encrypt_ex(data,output,16,&key_ctx,iv,NULL,true)==-1);
        num=16;
        argument_ok=argument_ok && (hcamellia_cfb128_encrypt_ex(data,output,16,&key_ctx,iv,&num,true)==-1);
        num=0;
        argument_ok=argument_ok && (hcamellia_ofb_encrypt_ex(data,output,16,&key_ctx,iv,NULL)==-1);
        num=16;
        argument_ok=argument_ok && (hcamellia_ofb_encrypt_ex(data,output,16,&key_ctx,iv,&num)==-1);
        printf("hcrypto camellia modes: invalid argument %s\r\n",argument_ok?"ok":"failed");
        ok=ok && argument_ok;
    }

    return ok;
}

int hcamellia_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=hcamellia_test_modes();

    {
        static const struct hcamellia_test_vector
        {
            const char *key;
            size_t key_length;
            const char *plaintext;
            const char *ciphertext;
        } vectors[]=
        {
            {
                "0123456789abcdeffedcba9876543210",16,
                "0123456789abcdeffedcba9876543210",
                "67673138549669730857065648eabe43"
            },
            {
                "0123456789abcdeffedcba98765432100011223344556677",24,
                "0123456789abcdeffedcba9876543210",
                "b4993401b3e996f84ee5cee7d79b09b9"
            },
            {
                "0123456789abcdeffedcba987654321000112233445566778899aabbccddeeff",32,
                "0123456789abcdeffedcba9876543210",
                "9acc237dff16d76c20ef7c919e3a7509"
            }
        };

        for(size_t i=0; i<(sizeof(vectors)/sizeof(vectors[0])); i++)
        {
            const struct hcamellia_test_vector *vector=&vectors[i];
            uint8_t key[32];
            uint8_t plaintext[16];
            uint8_t expected[16];
            uint8_t ciphertext[16];
            uint8_t decrypted[16];

            bool vector_ok=hcamellia_test_hex(vector->key,key,vector->key_length);
            vector_ok=vector_ok && hcamellia_test_hex(vector->plaintext,plaintext,sizeof(plaintext));
            vector_ok=vector_ok && hcamellia_test_hex(vector->ciphertext,expected,sizeof(expected));

            hcamellia_context_t ctx;
            if(vector_ok)
            {
                vector_ok=hcamellia_set_key(&ctx,key,vector->key_length);
            }
            if(vector_ok)
            {
                vector_ok=hcamellia_encrypt_block(&ctx,plaintext,ciphertext);
            }
            if(vector_ok)
            {
                vector_ok=(memcmp(ciphertext,expected,sizeof(ciphertext))==0);
            }
            if(vector_ok)
            {
                vector_ok=hcamellia_decrypt_block(&ctx,expected,decrypted);
            }
            if(vector_ok)
            {
                vector_ok=(memcmp(decrypted,plaintext,sizeof(decrypted))==0);
            }

            printf("hcrypto camellia-%u ECB: %s\r\n",(unsigned)(vector->key_length*8),vector_ok?"ok":"failed");
            ok=ok && vector_ok;
        }
    }

    {
        static const size_t invalid_lengths[]= {0,8,15,17,23,25,31,33};
        uint8_t key[33]= {0};
        hcamellia_context_t ctx;
        bool key_length_ok=true;
        for(size_t i=0; i<(sizeof(invalid_lengths)/sizeof(invalid_lengths[0])); i++)
        {
            if(hcamellia_set_key(&ctx,key,invalid_lengths[i]))
            {
                key_length_ok=false;
            }
        }
        bool argument_ok=!hcamellia_set_key(NULL,key,16) && !hcamellia_set_key(&ctx,NULL,16);
        printf("hcrypto camellia: invalid key length %s\r\n",key_length_ok?"ok":"failed");
        printf("hcrypto camellia: invalid argument %s\r\n",argument_ok?"ok":"failed");
        ok=ok && key_length_ok && argument_ok;
    }

    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hcamellia_test(argc,argv);
}
