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

int hcamellia_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;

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
