/*
 * hbox 单元测试
 * RC2已知答案测试。
 * 向量来源: OpenSSL test/recipes/30-test_evp_data/evpciph_rc2.txt
 * RC2为8字节分组，ECB向量的前8字节直接作为单块向量；
 * RC2-40-CBC/RC2-64-CBC为单块且IV全零，与ECB单块结果一致。
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "hbox.h"

static bool hrc2_test_hex(const char *hex,uint8_t *value,size_t value_length)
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

static bool hrc2_test_modes(void)
{
    enum
    {
        HRC2_MODE_CTR,
        HRC2_MODE_CFB128,
        HRC2_MODE_OFB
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
            HRC2_MODE_CTR,
            "0000000000000000",
            "000102030405060708090A0B0C0D0E0F",
            "81B5CC4D43119E98CC9288432C55360F",
            "0000000000000002"
        },
        {
            HRC2_MODE_CTR,
            "00000000000000FF",
            "000102030405060708090A0B0C0D0E0F",
            "1E8518343855BFEC8E4BF5774537E170",
            "0000000000000101"
        },
        {
            HRC2_MODE_CFB128,
            "0000000000000000",
            "000102030405060708090A0B0C0D0E0F",
            "81B5CC4D43119E987A2B526EA152F3FE",
            NULL
        },
        {
            HRC2_MODE_CFB128,
            "0000000000000000",
            "000102030405060708090A0B0C",
            "81B5CC4D43119E987A2B526EA1",
            NULL
        },
        {
            HRC2_MODE_OFB,
            "0000000000000000",
            "000102030405060708090A0B0C0D0E0F",
            "81B5CC4D43119E9849BDB7EF7FB35EB7",
            NULL
        },
        {
            HRC2_MODE_OFB,
            "0000000000000000",
            "000102030405060708090A0B0C",
            "81B5CC4D43119E9849BDB7EF7F",
            NULL
        }
    };
    static const char *mode_names[]= {"CTR","CFB128","OFB"};
    static const uint8_t key[8]= {0};
    bool ok=true;

    hrc2_context_t key_ctx;
    ok=hrc2_set_key(&key_ctx,key,sizeof(key),128);

    for(size_t i=0; ok && i<(sizeof(vectors)/sizeof(vectors[0])); i++)
    {
        const size_t length=strlen(vectors[i].plaintext)/2;
        uint8_t iv[8];
        uint8_t plaintext[32];
        uint8_t ciphertext[32];
        uint8_t output[32];
        uint8_t decrypted[32];
        uint8_t work_iv[8];
        uint8_t next_iv[8];

        bool vector_ok=hrc2_test_hex(vectors[i].iv,iv,sizeof(iv));
        vector_ok=vector_ok && hrc2_test_hex(vectors[i].plaintext,plaintext,length);
        vector_ok=vector_ok && hrc2_test_hex(vectors[i].ciphertext,ciphertext,length);

        if(vector_ok && vectors[i].mode==HRC2_MODE_CTR)
        {
            memcpy(work_iv,iv,sizeof(work_iv));
            memset(output,0,sizeof(output));
            vector_ok=(hrc2_ctr_crypt_ex(plaintext,output,length,&key_ctx,work_iv)==0);
            vector_ok=vector_ok && (memcmp(output,ciphertext,length)==0);

            memcpy(work_iv,iv,sizeof(work_iv));
            memset(decrypted,0,sizeof(decrypted));
            vector_ok=vector_ok && (hrc2_ctr_crypt_ex(ciphertext,decrypted,length,&key_ctx,work_iv)==0);
            vector_ok=vector_ok && (memcmp(decrypted,plaintext,length)==0);

            vector_ok=vector_ok && hrc2_test_hex(vectors[i].next_iv,next_iv,sizeof(next_iv));
            vector_ok=vector_ok && (memcmp(work_iv,next_iv,sizeof(next_iv))==0);
        }
        else if(vector_ok)
        {
            size_t num=0;
            memcpy(work_iv,iv,sizeof(work_iv));
            memset(output,0,sizeof(output));
            if(vectors[i].mode==HRC2_MODE_CFB128)
            {
                vector_ok=(hrc2_cfb128_encrypt_ex(plaintext,output,length,&key_ctx,work_iv,&num,true)==0);
            }
            else
            {
                vector_ok=(hrc2_ofb_encrypt_ex(plaintext,output,length,&key_ctx,work_iv,&num)==0);
            }
            vector_ok=vector_ok && (memcmp(output,ciphertext,length)==0);
            vector_ok=vector_ok && (num==(length%8));

            num=0;
            memcpy(work_iv,iv,sizeof(work_iv));
            memset(decrypted,0,sizeof(decrypted));
            if(vectors[i].mode==HRC2_MODE_CFB128)
            {
                vector_ok=vector_ok && (hrc2_cfb128_encrypt_ex(ciphertext,decrypted,length,&key_ctx,work_iv,&num,false)==0);
            }
            else
            {
                vector_ok=vector_ok && (hrc2_ofb_encrypt_ex(ciphertext,decrypted,length,&key_ctx,work_iv,&num)==0);
            }
            vector_ok=vector_ok && (memcmp(decrypted,plaintext,length)==0);

            const size_t split=(length>5)?5:length/2;
            if(length>split)
            {
                num=0;
                memcpy(work_iv,iv,sizeof(work_iv));
                memset(output,0,sizeof(output));
                if(vectors[i].mode==HRC2_MODE_CFB128)
                {
                    vector_ok=vector_ok && (hrc2_cfb128_encrypt_ex(plaintext,output,split,&key_ctx,work_iv,&num,true)==0);
                    vector_ok=vector_ok && (hrc2_cfb128_encrypt_ex(plaintext+split,output+split,length-split,&key_ctx,work_iv,&num,true)==0);
                }
                else
                {
                    vector_ok=vector_ok && (hrc2_ofb_encrypt_ex(plaintext,output,split,&key_ctx,work_iv,&num)==0);
                    vector_ok=vector_ok && (hrc2_ofb_encrypt_ex(plaintext+split,output+split,length-split,&key_ctx,work_iv,&num)==0);
                }
                vector_ok=vector_ok && (memcmp(output,ciphertext,length)==0);
                vector_ok=vector_ok && (num==(length%8));
            }
        }

        printf("hcrypto rc2 %s: %s\r\n",mode_names[vectors[i].mode],vector_ok?"ok":"failed");
        ok=ok && vector_ok;
    }

    {
        uint8_t iv[8]= {0};
        uint8_t data[8]= {0};
        uint8_t output[8]= {0};
        size_t num=0;
        bool argument_ok=(hrc2_ctr_crypt_ex(NULL,output,8,&key_ctx,iv)==-1);
        argument_ok=argument_ok && (hrc2_ctr_crypt_ex(data,NULL,8,&key_ctx,iv)==-1);
        argument_ok=argument_ok && (hrc2_ctr_crypt_ex(data,output,8,NULL,iv)==-1);
        argument_ok=argument_ok && (hrc2_ctr_crypt_ex(data,output,8,&key_ctx,NULL)==-1);
        argument_ok=argument_ok && (hrc2_cfb128_encrypt_ex(data,output,8,&key_ctx,iv,NULL,true)==-1);
        num=8;
        argument_ok=argument_ok && (hrc2_cfb128_encrypt_ex(data,output,8,&key_ctx,iv,&num,true)==-1);
        num=0;
        argument_ok=argument_ok && (hrc2_ofb_encrypt_ex(data,output,8,&key_ctx,iv,NULL)==-1);
        num=8;
        argument_ok=argument_ok && (hrc2_ofb_encrypt_ex(data,output,8,&key_ctx,iv,&num)==-1);
        printf("hcrypto rc2 modes: invalid argument %s\r\n",argument_ok?"ok":"failed");
        ok=ok && argument_ok;
    }

    return ok;
}

int hrc2_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=hrc2_test_modes();

    {
        static const struct hrc2_test_vector
        {
            const char *key;
            size_t key_length;
            size_t effective_bits;
            const char *plaintext;
            const char *ciphertext;
        } vectors[]=
        {
            {
                "0000000000000000",8,128,
                "0001020304050607",
                "a4085a9f3e710563"
            },
            {
                "0000000000000000",8,63,
                "0001020304050607",
                "b406b9037baf2d86"
            },
            {
                "0000000000",5,40,
                "0102030405060708",
                "61ae28bcf59d1f6f"
            },
            {
                "0000000000000000",8,64,
                "0102030405060708",
                "191d1abf767bfbe7"
            }
        };

        for(size_t i=0; i<(sizeof(vectors)/sizeof(vectors[0])); i++)
        {
            const struct hrc2_test_vector *vector=&vectors[i];
            uint8_t key[8];
            uint8_t plaintext[8];
            uint8_t expected[8];
            uint8_t ciphertext[8];
            uint8_t decrypted[8];

            bool vector_ok=hrc2_test_hex(vector->key,key,vector->key_length);
            vector_ok=vector_ok && hrc2_test_hex(vector->plaintext,plaintext,sizeof(plaintext));
            vector_ok=vector_ok && hrc2_test_hex(vector->ciphertext,expected,sizeof(expected));

            hrc2_context_t ctx;
            if(vector_ok)
            {
                vector_ok=hrc2_set_key(&ctx,key,vector->key_length,vector->effective_bits);
            }
            if(vector_ok)
            {
                vector_ok=hrc2_encrypt_block(&ctx,plaintext,ciphertext);
            }
            if(vector_ok)
            {
                vector_ok=(memcmp(ciphertext,expected,sizeof(ciphertext))==0);
            }
            if(vector_ok)
            {
                vector_ok=hrc2_decrypt_block(&ctx,expected,decrypted);
            }
            if(vector_ok)
            {
                vector_ok=(memcmp(decrypted,plaintext,sizeof(decrypted))==0);
            }

            printf("hcrypto rc2-%u ECB: %s\r\n",(unsigned)vector->effective_bits,vector_ok?"ok":"failed");
            ok=ok && vector_ok;
        }
    }

    {
        uint8_t key[129]= {0};
        hrc2_context_t ctx;
        bool parameter_ok=!hrc2_set_key(&ctx,key,0,128);
        parameter_ok=parameter_ok && !hrc2_set_key(&ctx,key,sizeof(key),128);
        parameter_ok=parameter_ok && !hrc2_set_key(&ctx,key,8,1025);
        parameter_ok=parameter_ok && !hrc2_set_key(&ctx,key,(size_t)SIZE_MAX,128);
        parameter_ok=parameter_ok && !hrc2_set_key(&ctx,key,8,(size_t)SIZE_MAX);
        if(sizeof(size_t)>4)
        {
            parameter_ok=parameter_ok && !hrc2_set_key(&ctx,key,(size_t)0x80000000u,128);
            parameter_ok=parameter_ok && !hrc2_set_key(&ctx,key,8,(size_t)0x80000000u);
        }
        bool argument_ok=!hrc2_set_key(NULL,key,8,128) && !hrc2_set_key(&ctx,NULL,8,128);
        printf("hcrypto rc2: invalid key length/effective bits %s\r\n",parameter_ok?"ok":"failed");
        printf("hcrypto rc2: invalid argument %s\r\n",argument_ok?"ok":"failed");
        ok=ok && parameter_ok && argument_ok;
    }

    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hrc2_test(argc,argv);
}
