/*
 * hsm2 加密/解密单元测试
 */
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "hbox.h"

static bool sm2_crypt_hex(const char *hex,uint8_t *value,size_t value_length)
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

static bool sm2_crypt_hex_vector(const char *hex,uint8_t *value,size_t capacity,size_t *value_length)
{
    size_t length=strlen(hex)/2;
    if((length>capacity) || (!sm2_crypt_hex(hex,value,length)))
    {
        return false;
    }
    *value_length=length;
    return true;
}

static bool sm2_crypt_equals(const uint8_t *value,size_t value_length,const char *expected)
{
    size_t expected_length=strlen(expected);
    return (value_length==expected_length) && (memcmp(value,expected,expected_length)==0);
}

int hsm2_crypt_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;

    static const char private_key_hex[]="D09156733017BDAD809FD9BBD8C693F60230593169B6F94AAF1C8EE138CC99B5";
    static const char public_key_hex[]="04393A2AD9E27E43ACAAAB85A19D3B85591E14406157175ADDD37BF77FF0CAF9ED37FCF3A8B4F55C038523261FCA6636AFE6A7AFA2A1482A606F5CB3A18B2E2A1E";
    hsm2_private_key_t private_key;
    hsm2_public_key_t public_key;
    ok=(ok && sm2_crypt_hex(private_key_hex,private_key,sizeof(private_key)));
    ok=(ok && sm2_crypt_hex(public_key_hex,public_key,sizeof(public_key)));

    /*
     * OpenSSL evppkey_sm2.txt中的解密向量。
     */
    static const struct
    {
        const char *cipher;
        const char *plain;
    } openssl_vectors[]=
    {
        {
            "30818A0220466BE2EF5C11782EC77864A0055417F407A5AFC11D653C6BCE69E417BB1D05B6022062B572E21FF0DDF5C726BD3F9FF2EAE56E6294713A607E9B9525628965F62CC804203C1B5713B5DB2728EB7BF775E44F4689FC32668BDC564F52EA45B09E8DF2A5F40422084A9D0CC2997092B7D3C404FCE95956EB604D732B2307A8E5B8900ED6608CA5B197",
            "The floofy bunnies hop at midnight"
        },
        {
            "3072022070DAD60CDA7C30D64CF4F278A849003581223F5324BFEC9BB329229BFFAD21A6021F18AFAB2B35459D2643243B242BE4EA80C6FA5071D2D847340CC57EB9309E5D04200B772E4DB664B2601E3B85E39C4AA8C2C1910308BE13B331E009C5A9258C29FD040B6D588BE9260A94DA18E0E6",
            "Hello World"
        },
        {
            "3081DD022100CD49634BBCB21CAFFFA6D33669A5A867231CB2A942A14352EF4CAF6DC3344D54022100C35B41D4DEBB3A2735EFEE821B9EBA566BD86900176A0C06672E30EE5CC04E930420C4190A3D80D86C4BD20E99F7E4B59BF6427C6808793533EEA9591D1188EC56B50473747295470E81D951BED279AC1B86A1AFE388CD2833FA9632799EC199C7D364E5663D5A94888BB2358CFCBF6283184DE0CBC41CCEA91D24746E99D231A1DA77AFD83CDF908190ED628B7369724494568A27C782A1D1D7294BCAD80C34569ED22859896301128A8118F48924D8CCD43E998D9533",
            "Some longer plaintext for testing SM2 decryption. Blah blah blah blah blah blah blah blah blah blah blah blah blah."
        }
    };
    for(size_t i=0; i<(sizeof(openssl_vectors)/sizeof(openssl_vectors[0])); i++)
    {
        uint8_t ciphertext[512];
        size_t ciphertext_length=0;
        uint8_t plaintext[512];
        size_t plaintext_length=sizeof(plaintext);
        bool vector_ok=sm2_crypt_hex_vector(openssl_vectors[i].cipher,ciphertext,sizeof(ciphertext),&ciphertext_length);
        bool decrypt_ok=vector_ok && hsm2_decrypt(&hsm2_curve_sm2,private_key,ciphertext,ciphertext_length,plaintext,&plaintext_length);
        bool same=decrypt_ok && sm2_crypt_equals(plaintext,plaintext_length,openssl_vectors[i].plain);
        printf("hcrypto sm2 decrypt openssl vector %zu: %s\r\n",i,same?"ok":"failed");
        ok=(ok && same);
    }

    /*
     * 确定性加密向量。k与明文固定,
     * 预期密文使用独立的SM2实现生成,并经OpenSSL解密验证。
     */
    static const struct
    {
        const char *random;
        const char *message;
        const char *cipher;
    } encrypt_vectors[]=
    {
        {
            "1234567890ABCDEF1234567890ABCDEF1234567890ABCDEF1234567890ABCDEF",
            "SM2 encrypt test",
            "307902203cbb3d1177ffa1a21bb054ae613455eb409a77593d17221808977ecbfb0586470221009cf75393c8d257997f3fc1df9e952449746fd75ed1307e4dd493ae3dd0a800bd0420109bc855e0b00edc9552210da3cb2d1357b9cae5399a4faa9937bff1341b70a9041049b4d8b81307842bfe8ec77ef8e9413b"
        },
        {
            "0000000000000000000000000000000000000000000000000000000000000007",
            "",
            "306a022100ddf092555409c19dfdbe86a75c139906a80198337744ee78cd27e384d9fcaf15022100847d18ffb38e87065cd6b6e9c12d2922037937707d6a49a2223b949657e52bc10420938b44bf949fc7998c2bc81721f70d5162acdd7de8f9cabf2e36215995c7f54a0400"
        },
        {
            "FFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFF",
            "x",
            "306b022100b3217d884bc175e6ba6b360eb0e6d4396eaea725c3d66e87bfa5beb6c0d3456b022100a5199445c54b56602aa60025e1907bfd26b30e867db6c58a034263ae4a2e27c204201b409ad7760008f4028e3bd3b7db96c3091647883d9559a03f79b571bb3d1f99040185"
        }
    };
    for(size_t i=0; i<(sizeof(encrypt_vectors)/sizeof(encrypt_vectors[0])); i++)
    {
        hsm2_private_key_t random;
        uint8_t ciphertext[512];
        size_t ciphertext_length=sizeof(ciphertext);
        uint8_t expected[512];
        size_t expected_length=0;
        const uint8_t *message=(const uint8_t *)encrypt_vectors[i].message;
        size_t message_length=strlen(encrypt_vectors[i].message);
        bool vector_ok=sm2_crypt_hex(encrypt_vectors[i].random,random,sizeof(random));
        vector_ok=(vector_ok && sm2_crypt_hex_vector(encrypt_vectors[i].cipher,expected,sizeof(expected),&expected_length));
        bool encrypt_ok=vector_ok && hsm2_encrypt_with_random(&hsm2_curve_sm2,public_key,message,message_length,random,ciphertext,&ciphertext_length);
        bool same=encrypt_ok && (ciphertext_length==expected_length) && (memcmp(ciphertext,expected,expected_length)==0);
        uint8_t plaintext[512];
        size_t plaintext_length=sizeof(plaintext);
        bool roundtrip=encrypt_ok && hsm2_decrypt(&hsm2_curve_sm2,private_key,ciphertext,ciphertext_length,plaintext,&plaintext_length);
        bool roundtrip_same=roundtrip && (plaintext_length==message_length) && ((message_length==0) || (memcmp(plaintext,message,message_length)==0));
        printf("hcrypto sm2 encrypt kat %zu: %s,roundtrip: %s\r\n",i,same?"ok":"failed",roundtrip_same?"ok":"failed");
        ok=(ok && same && roundtrip_same);
    }

    /*
     * 随机加密自洽测试: 空消息、1字节与大消息。
     */
    {
        hsm2_public_key_t generated_public_key;
        hsm2_private_key_t generated_private_key;
        bool keygen_ok=hsm2_keygen(&hsm2_curve_sm2,generated_public_key,generated_private_key);
        static uint8_t large_message[3000];
        for(size_t i=0; i<sizeof(large_message); i++)
        {
            large_message[i]=(uint8_t)(i*131u+7u);
        }
        struct
        {
            const uint8_t *message;
            size_t message_length;
        } cases[]=
        {
            {NULL,0},
            {(const uint8_t *)"A",1},
            {large_message,sizeof(large_message)}
        };
        for(size_t i=0; i<(sizeof(cases)/sizeof(cases[0])); i++)
        {
            uint8_t ciphertext[4096];
            size_t ciphertext_length=sizeof(ciphertext);
            bool encrypt_ok=keygen_ok && hsm2_encrypt(&hsm2_curve_sm2,generated_public_key,cases[i].message,cases[i].message_length,ciphertext,&ciphertext_length);
            uint8_t plaintext[4096];
            size_t plaintext_length=sizeof(plaintext);
            bool decrypt_ok=encrypt_ok && hsm2_decrypt(&hsm2_curve_sm2,generated_private_key,ciphertext,ciphertext_length,plaintext,&plaintext_length);
            bool same=decrypt_ok && (plaintext_length==cases[i].message_length)
                      && ((cases[i].message_length==0) || (memcmp(plaintext,cases[i].message,cases[i].message_length)==0));
            printf("hcrypto sm2 roundtrip length %zu: %s\r\n",cases[i].message_length,same?"ok":"failed");
            ok=(ok && same);
        }
    }

    /*
     * 篡改与错误输入。
     */
    {
        hsm2_private_key_t random;
        uint8_t ciphertext[512];
        size_t ciphertext_length=sizeof(ciphertext);
        bool random_ok=sm2_crypt_hex("1111111111111111111111111111111111111111111111111111111111111111",random,sizeof(random));
        const uint8_t message[]="tamper test";
        bool encrypt_ok=random_ok && hsm2_encrypt_with_random(&hsm2_curve_sm2,public_key,message,sizeof(message)-1,random,ciphertext,&ciphertext_length);
        ok=(ok && encrypt_ok);

        for(size_t i=0; i<3; i++)
        {
            uint8_t tampered[512];
            memcpy(tampered,ciphertext,ciphertext_length);
            if(i==0)
            {
                tampered[ciphertext_length-1]^=0x01;
            }
            else if(i==1)
            {
                tampered[45]^=0x01;
            }
            else
            {
                tampered[10]^=0x01;
            }
            uint8_t plaintext[512];
            size_t plaintext_length=sizeof(plaintext);
            bool decrypt_ok=hsm2_decrypt(&hsm2_curve_sm2,private_key,tampered,ciphertext_length,plaintext,&plaintext_length);
            printf("hcrypto sm2 tampered ciphertext %zu: %s\r\n",i,(!decrypt_ok && plaintext_length==0)?"ok":"failed");
            ok=(ok && !decrypt_ok && plaintext_length==0);
        }

        {
            hsm2_private_key_t wrong_private_key;
            hsm2_public_key_t wrong_public_key;
            bool wrong_key_ok=hsm2_keygen(&hsm2_curve_sm2,wrong_public_key,wrong_private_key);
            uint8_t plaintext[512];
            size_t plaintext_length=sizeof(plaintext);
            bool decrypt_ok=wrong_key_ok && hsm2_decrypt(&hsm2_curve_sm2,wrong_private_key,ciphertext,ciphertext_length,plaintext,&plaintext_length);
            printf("hcrypto sm2 wrong private key: %s\r\n",(!decrypt_ok && plaintext_length==0)?"ok":"failed");
            ok=(ok && !decrypt_ok && plaintext_length==0);
        }

        {
            uint8_t plaintext[512];
            size_t plaintext_length=8;
            bool decrypt_ok=hsm2_decrypt(&hsm2_curve_sm2,private_key,ciphertext,ciphertext_length,plaintext,&plaintext_length);
            printf("hcrypto sm2 small output buffer: %s\r\n",(!decrypt_ok && plaintext_length==0)?"ok":"failed");
            ok=(ok && !decrypt_ok && plaintext_length==0);
        }

        {
            uint8_t small[16];
            size_t small_length=sizeof(small);
            bool encrypt_small=hsm2_encrypt_with_random(&hsm2_curve_sm2,public_key,message,sizeof(message)-1,random,small,&small_length);
            printf("hcrypto sm2 small ciphertext buffer: %s\r\n",(!encrypt_small && small_length==0)?"ok":"failed");
            ok=(ok && !encrypt_small && small_length==0);
        }

        {
            uint8_t malformed[512];
            memcpy(malformed,ciphertext,ciphertext_length);
            malformed[ciphertext_length]=0x00;
            uint8_t plaintext[512];
            size_t plaintext_length=sizeof(plaintext);
            bool decrypt_trailing=hsm2_decrypt(&hsm2_curve_sm2,private_key,malformed,ciphertext_length+1,plaintext,&plaintext_length);
            bool decrypt_truncated=hsm2_decrypt(&hsm2_curve_sm2,private_key,ciphertext,ciphertext_length-1,plaintext,&plaintext_length);
            malformed[0]=0x31;
            bool decrypt_tag=hsm2_decrypt(&hsm2_curve_sm2,private_key,malformed,ciphertext_length,plaintext,&plaintext_length);
            printf("hcrypto sm2 malformed der (trailing/truncated/tag): %s\r\n",(!decrypt_trailing && !decrypt_truncated && !decrypt_tag)?"ok":"failed");
            ok=(ok && !decrypt_trailing && !decrypt_truncated && !decrypt_tag);
        }

        {
            /*
             * C1=(1,1)不在SM2曲线上,C3/C2结构合法但必须被拒绝。
             */
            static const char off_curve_hex[]="302a020101020101042000000000000000000000000000000000000000000000000000000000000000000400";
            uint8_t off_curve[128];
            size_t off_curve_length=0;
            bool vector_ok=sm2_crypt_hex_vector(off_curve_hex,off_curve,sizeof(off_curve),&off_curve_length);
            uint8_t plaintext[64];
            size_t plaintext_length=sizeof(plaintext);
            bool decrypt_ok=vector_ok && hsm2_decrypt(&hsm2_curve_sm2,private_key,off_curve,off_curve_length,plaintext,&plaintext_length);
            printf("hcrypto sm2 off-curve C1: %s\r\n",(!decrypt_ok && plaintext_length==0)?"ok":"failed");
            ok=(ok && !decrypt_ok && plaintext_length==0);
        }

        {
            uint8_t ciphertext_copy[512];
            memcpy(ciphertext_copy,ciphertext,ciphertext_length);
            size_t length=sizeof(ciphertext);
            bool encrypt_null=hsm2_encrypt(&hsm2_curve_sm2,NULL,message,sizeof(message)-1,ciphertext_copy,&length);
            uint8_t plaintext[512];
            size_t plaintext_length=sizeof(plaintext);
            bool decrypt_null=hsm2_decrypt(&hsm2_curve_sm2,NULL,ciphertext,ciphertext_length,plaintext,&plaintext_length);
            bool encrypt_null_length=hsm2_encrypt(&hsm2_curve_sm2,public_key,message,sizeof(message)-1,ciphertext_copy,NULL);
            bool decrypt_null_length=hsm2_decrypt(&hsm2_curve_sm2,private_key,ciphertext,ciphertext_length,plaintext,NULL);
            printf("hcrypto sm2 null arguments: %s\r\n",(!encrypt_null && !decrypt_null && !encrypt_null_length && !decrypt_null_length)?"ok":"failed");
            ok=(ok && !encrypt_null && !decrypt_null && !encrypt_null_length && !decrypt_null_length);
        }
    }

    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hsm2_crypt_test(argc,argv);
}
