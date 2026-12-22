/*
 * hbox 单元测试
 * ARIA已知答案测试。
 * 向量来源: OpenSSL test/recipes/30-test_evp_data/evpciph_aria.txt
 * (RFC 5794 128/192/256位ECB单块向量)。
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "hbox.h"

static bool haria_test_hex(const char *hex,uint8_t *value,size_t value_length)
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

static bool haria_test_modes(void)
{
    enum
    {
        HARIA_MODE_CTR,
        HARIA_MODE_CFB128,
        HARIA_MODE_OFB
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
            HARIA_MODE_CTR,
            "00000000000000000000000000000000",
            "11111111aaaaaaaa11111111bbbbbbbb11111111cccccccc11111111dddddddd22222222aaaaaaaa",
            "ac5d7de805a0bf1c57c854501af60fa11497e2a34519dea1569e91e5b5ccae2ff3bfa1bf975f4571",
            "00000000000000000000000000000003"
        },
        {
            HARIA_MODE_CTR,
            "00000000000000000000000000000000",
            "11111111aaaaaaaa11111111bbbbbbbb11111111cccccc",
            "ac5d7de805a0bf1c57c854501af60fa11497e2a34519de",
            "00000000000000000000000000000002"
        },
        {
            HARIA_MODE_CFB128,
            "0f1e2d3c4b5a69788796a5b4c3d2e1f0",
            "11111111aaaaaaaa11111111bbbbbbbb11111111cccccccc11111111dddddddd22222222aaaaaaaa",
            "3720e53ba7d615383406b09f0a05a200c07c21e6370f413a5d132500a68285017c61b434c7b7ca96",
            NULL
        },
        {
            HARIA_MODE_CFB128,
            "0f1e2d3c4b5a69788796a5b4c3d2e1f0",
            "11111111aaaaaaaa11111111bbbbbbbb11111111cccccc",
            "3720e53ba7d615383406b09f0a05a200c07c21e6370f41",
            NULL
        },
        {
            HARIA_MODE_OFB,
            "0f1e2d3c4b5a69788796a5b4c3d2e1f0",
            "11111111aaaaaaaa11111111bbbbbbbb11111111cccccccc11111111dddddddd22222222aaaaaaaa",
            "3720e53ba7d615383406b09f0a05a2000063063f0560083483faeb041c8adecef30cf80cefb002a0",
            NULL
        },
        {
            HARIA_MODE_OFB,
            "0f1e2d3c4b5a69788796a5b4c3d2e1f0",
            "11111111aaaaaaaa11111111bbbbbbbb11111111cccccc",
            "3720e53ba7d615383406b09f0a05a2000063063f056008",
            NULL
        }
    };
    static const char *mode_names[]= {"CTR","CFB128","OFB"};
    static const uint8_t key[16]=
    {
        0x00,0x11,0x22,0x33,0x44,0x55,0x66,0x77,
        0x88,0x99,0xAA,0xBB,0xCC,0xDD,0xEE,0xFF
    };
    bool ok=true;

    haria_context_t key_ctx;
    ok=haria_set_key(&key_ctx,key,sizeof(key));

    for(size_t i=0; ok && i<(sizeof(vectors)/sizeof(vectors[0])); i++)
    {
        const size_t length=strlen(vectors[i].plaintext)/2;
        uint8_t iv[16];
        uint8_t plaintext[64];
        uint8_t ciphertext[64];
        uint8_t output[64];
        uint8_t decrypted[64];
        uint8_t work_iv[16];
        uint8_t next_iv[16];

        bool vector_ok=haria_test_hex(vectors[i].iv,iv,sizeof(iv));
        vector_ok=vector_ok && haria_test_hex(vectors[i].plaintext,plaintext,length);
        vector_ok=vector_ok && haria_test_hex(vectors[i].ciphertext,ciphertext,length);

        if(vector_ok && vectors[i].mode==HARIA_MODE_CTR)
        {
            memcpy(work_iv,iv,sizeof(work_iv));
            memset(output,0,sizeof(output));
            vector_ok=(haria_ctr_crypt_ex(plaintext,output,length,&key_ctx,work_iv)==0);
            vector_ok=vector_ok && (memcmp(output,ciphertext,length)==0);

            memcpy(work_iv,iv,sizeof(work_iv));
            memset(decrypted,0,sizeof(decrypted));
            vector_ok=vector_ok && (haria_ctr_crypt_ex(ciphertext,decrypted,length,&key_ctx,work_iv)==0);
            vector_ok=vector_ok && (memcmp(decrypted,plaintext,length)==0);

            vector_ok=vector_ok && haria_test_hex(vectors[i].next_iv,next_iv,sizeof(next_iv));
            vector_ok=vector_ok && (memcmp(work_iv,next_iv,sizeof(next_iv))==0);
        }
        else if(vector_ok)
        {
            size_t num=0;
            memcpy(work_iv,iv,sizeof(work_iv));
            memset(output,0,sizeof(output));
            if(vectors[i].mode==HARIA_MODE_CFB128)
            {
                vector_ok=(haria_cfb128_encrypt_ex(plaintext,output,length,&key_ctx,work_iv,&num,true)==0);
            }
            else
            {
                vector_ok=(haria_ofb_encrypt_ex(plaintext,output,length,&key_ctx,work_iv,&num)==0);
            }
            vector_ok=vector_ok && (memcmp(output,ciphertext,length)==0);
            vector_ok=vector_ok && (num==(length%16));

            num=0;
            memcpy(work_iv,iv,sizeof(work_iv));
            memset(decrypted,0,sizeof(decrypted));
            if(vectors[i].mode==HARIA_MODE_CFB128)
            {
                vector_ok=vector_ok && (haria_cfb128_encrypt_ex(ciphertext,decrypted,length,&key_ctx,work_iv,&num,false)==0);
            }
            else
            {
                vector_ok=vector_ok && (haria_ofb_encrypt_ex(ciphertext,decrypted,length,&key_ctx,work_iv,&num)==0);
            }
            vector_ok=vector_ok && (memcmp(decrypted,plaintext,length)==0);

            const size_t split=(length>5)?5:length/2;
            if(length>split)
            {
                num=0;
                memcpy(work_iv,iv,sizeof(work_iv));
                memset(output,0,sizeof(output));
                if(vectors[i].mode==HARIA_MODE_CFB128)
                {
                    vector_ok=vector_ok && (haria_cfb128_encrypt_ex(plaintext,output,split,&key_ctx,work_iv,&num,true)==0);
                    vector_ok=vector_ok && (haria_cfb128_encrypt_ex(plaintext+split,output+split,length-split,&key_ctx,work_iv,&num,true)==0);
                }
                else
                {
                    vector_ok=vector_ok && (haria_ofb_encrypt_ex(plaintext,output,split,&key_ctx,work_iv,&num)==0);
                    vector_ok=vector_ok && (haria_ofb_encrypt_ex(plaintext+split,output+split,length-split,&key_ctx,work_iv,&num)==0);
                }
                vector_ok=vector_ok && (memcmp(output,ciphertext,length)==0);
                vector_ok=vector_ok && (num==(length%16));
            }
        }

        printf("hcrypto aria %s: %s\r\n",mode_names[vectors[i].mode],vector_ok?"ok":"failed");
        ok=ok && vector_ok;
    }

    {
        uint8_t iv[16]= {0};
        uint8_t data[16]= {0};
        uint8_t output[16]= {0};
        size_t num=0;
        bool argument_ok=(haria_ctr_crypt_ex(NULL,output,16,&key_ctx,iv)==-1);
        argument_ok=argument_ok && (haria_ctr_crypt_ex(data,NULL,16,&key_ctx,iv)==-1);
        argument_ok=argument_ok && (haria_ctr_crypt_ex(data,output,16,NULL,iv)==-1);
        argument_ok=argument_ok && (haria_ctr_crypt_ex(data,output,16,&key_ctx,NULL)==-1);
        argument_ok=argument_ok && (haria_cfb128_encrypt_ex(data,output,16,&key_ctx,iv,NULL,true)==-1);
        num=16;
        argument_ok=argument_ok && (haria_cfb128_encrypt_ex(data,output,16,&key_ctx,iv,&num,true)==-1);
        num=0;
        argument_ok=argument_ok && (haria_ofb_encrypt_ex(data,output,16,&key_ctx,iv,NULL)==-1);
        num=16;
        argument_ok=argument_ok && (haria_ofb_encrypt_ex(data,output,16,&key_ctx,iv,&num)==-1);
        printf("hcrypto aria modes: invalid argument %s\r\n",argument_ok?"ok":"failed");
        ok=ok && argument_ok;
    }

    return ok;
}

int haria_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=haria_test_modes();

    {
        static const struct haria_test_vector
        {
            const char *key;
            size_t key_length;
            const char *plaintext;
            const char *ciphertext;
        } vectors[]=
        {
            {
                "000102030405060708090a0b0c0d0e0f",16,
                "00112233445566778899aabbccddeeff",
                "d718fbd6ab644c739da95f3be6451778"
            },
            {
                "000102030405060708090a0b0c0d0e0f1011121314151617",24,
                "00112233445566778899aabbccddeeff",
                "26449c1805dbe7aa25a468ce263a9e79"
            },
            {
                "000102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f",32,
                "00112233445566778899aabbccddeeff",
                "f92bd7c79fb72e2f2b8f80c1972d24fc"
            }
        };

        for(size_t i=0; i<(sizeof(vectors)/sizeof(vectors[0])); i++)
        {
            const struct haria_test_vector *vector=&vectors[i];
            uint8_t key[32];
            uint8_t plaintext[16];
            uint8_t expected[16];
            uint8_t ciphertext[16];
            uint8_t decrypted[16];

            bool vector_ok=haria_test_hex(vector->key,key,vector->key_length);
            vector_ok=vector_ok && haria_test_hex(vector->plaintext,plaintext,sizeof(plaintext));
            vector_ok=vector_ok && haria_test_hex(vector->ciphertext,expected,sizeof(expected));

            haria_context_t ctx;
            if(vector_ok)
            {
                vector_ok=haria_set_key(&ctx,key,vector->key_length);
            }
            if(vector_ok)
            {
                vector_ok=haria_encrypt_block(&ctx,plaintext,ciphertext);
            }
            if(vector_ok)
            {
                vector_ok=(memcmp(ciphertext,expected,sizeof(ciphertext))==0);
            }
            if(vector_ok)
            {
                vector_ok=haria_decrypt_block(&ctx,expected,decrypted);
            }
            if(vector_ok)
            {
                vector_ok=(memcmp(decrypted,plaintext,sizeof(decrypted))==0);
            }

            printf("hcrypto aria-%u ECB: %s\r\n",(unsigned)(vector->key_length*8),vector_ok?"ok":"failed");
            ok=ok && vector_ok;
        }
    }

    {
        static const size_t invalid_lengths[]= {0,8,15,17,23,25,31,33};
        uint8_t key[33]= {0};
        haria_context_t ctx;
        bool key_length_ok=true;
        for(size_t i=0; i<(sizeof(invalid_lengths)/sizeof(invalid_lengths[0])); i++)
        {
            if(haria_set_key(&ctx,key,invalid_lengths[i]))
            {
                key_length_ok=false;
            }
        }
        bool argument_ok=!haria_set_key(NULL,key,16) && !haria_set_key(&ctx,NULL,16);
        printf("hcrypto aria: invalid key length %s\r\n",key_length_ok?"ok":"failed");
        printf("hcrypto aria: invalid argument %s\r\n",argument_ok?"ok":"failed");
        ok=ok && key_length_ok && argument_ok;

        haria_context_t zero_ctx;
        uint8_t input[16]={0},output[16]={0},iv[16]={0};
        memset(&zero_ctx,0,sizeof(zero_ctx));
        memset(output,0xAA,sizeof(output));
        bool zero_ok=!haria_encrypt_block(&zero_ctx,input,output)
                     && !haria_decrypt_block(&zero_ctx,input,output)
                     && (haria_cbc_encrypt_ex(&zero_ctx,iv,input,output,16,true)==-1);
        zero_ctx.R=1;
        zero_ok=zero_ok && !haria_encrypt_block(&zero_ctx,input,output)
                         && !haria_decrypt_block(&zero_ctx,input,output);
        memset(&ctx,0xAA,sizeof(ctx));
        zero_ok=zero_ok && !haria_set_key(&ctx,key,15);
        for(size_t i=0; i<sizeof(ctx); i++)
        {
            zero_ok=zero_ok && (((const uint8_t *)&ctx)[i]==0);
        }
        printf("hcrypto aria: zero rounds reject %s\r\n",zero_ok?"ok":"failed");
        ok=ok && zero_ok;
    }

    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return haria_test(argc,argv);
}
