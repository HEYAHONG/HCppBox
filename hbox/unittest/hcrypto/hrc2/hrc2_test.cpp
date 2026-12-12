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

int hrc2_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;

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
