/*
 * hbox 单元测试
 * X448已知答案测试。
 * 向量来源: OpenSSL test/recipes/30-test_evp_data/evppkey_ecx.txt
 * (RFC 7748 6.2 密钥交换、非规范u与低阶点)，以及 RFC 7748 5.2 标量乘向量。
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "hbox.h"

static bool hx448_test_hex(const char *hex,uint8_t *value,size_t value_length)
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

int hx448_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;

    {
        static const char alice_private_hex[]="9a8f4925d1519f5775cf46b04b5800d4ee9ee8bae8bc5565d498c28dd9c9baf574a9419744897391006382a6f127ab1d9ac2d8c0a598726b";
        static const char alice_public_hex[]="9b08f7cc31b7e3e67d22d5aea121074a273bd2b83de09c63faa73d2c22c5d9bbc836647241d953d40c5b12da88120d53177f80e532c41fa0";
        static const char bob_private_hex[]="1c306a7ac2a0e2e0990b294470cba339e6453772b075811d8fad0d1d6927c120bb5ee8972b0d3e21374c9c921b09d1b0366f10b65173992d";
        static const char bob_public_hex[]="3eb7a829b0cd20f5bcfc0b599b6feccf6da4627107bdb0d4f345b43027d8b972fc3e34fb4232a13ca706dcb57aec3dae07bdc1c67bf33609";
        static const char shared_secret_hex[]="07fff4181ac6cc95ec1c16a94a0f74d12da232ce40a77552281d282bb60c0b56fd2464c335543936521c24403085d59a449a5037514a879d";

        uint8_t alice_private[HX448_BYTES];
        uint8_t alice_public[HX448_BYTES];
        uint8_t bob_private[HX448_BYTES];
        uint8_t bob_public[HX448_BYTES];
        uint8_t shared_secret[HX448_BYTES];
        uint8_t output[HX448_BYTES];
        static const uint8_t base_point[HX448_BYTES]= {5};

        bool vectors_ok=hx448_test_hex(alice_private_hex,alice_private,sizeof(alice_private));
        vectors_ok=vectors_ok && hx448_test_hex(alice_public_hex,alice_public,sizeof(alice_public));
        vectors_ok=vectors_ok && hx448_test_hex(bob_private_hex,bob_private,sizeof(bob_private));
        vectors_ok=vectors_ok && hx448_test_hex(bob_public_hex,bob_public,sizeof(bob_public));
        vectors_ok=vectors_ok && hx448_test_hex(shared_secret_hex,shared_secret,sizeof(shared_secret));

        bool key_exchange_ok=vectors_ok;
        if(vectors_ok)
        {
            hx448_scalarmult(output,alice_private,base_point);
            key_exchange_ok=key_exchange_ok && (memcmp(output,alice_public,sizeof(output))==0);
            hx448_scalarmult(output,bob_private,base_point);
            key_exchange_ok=key_exchange_ok && (memcmp(output,bob_public,sizeof(output))==0);
            hx448_scalarmult(output,alice_private,bob_public);
            key_exchange_ok=key_exchange_ok && (memcmp(output,shared_secret,sizeof(output))==0);
            hx448_scalarmult(output,bob_private,alice_public);
            key_exchange_ok=key_exchange_ok && (memcmp(output,shared_secret,sizeof(output))==0);
        }
        printf("hcrypto x448: RFC7748 key exchange %s\r\n",key_exchange_ok?"ok":"failed");
        ok=ok && key_exchange_ok;
    }

    {
        static const char scalar_hex[]="3d262fddf9ec8e88495266fea19a34d28882acef045104d0d1aae121700a779c984c24f8cdd78fbff44943eba368f54b29259a4f1c600ad3";
        static const char u_hex[]="06fce640fa3487bfda5f6cf2d5263f8aad88334cbd07437f020f08f9814dc031ddbdc38c19c6da2583fa5429db94ada18aa7a7fb4ef8a086";
        static const char result_hex[]="ce3e4ff95a60dc6697da1db1d85e6afbdf79b50a2412d7546d5f239fe14fbaadeb445fc66a01b0779d98223961111e21766282f73dd96b6f";

        uint8_t scalar[HX448_BYTES];
        uint8_t u[HX448_BYTES];
        uint8_t expected[HX448_BYTES];
        uint8_t output[HX448_BYTES];

        bool vectors_ok=hx448_test_hex(scalar_hex,scalar,sizeof(scalar));
        vectors_ok=vectors_ok && hx448_test_hex(u_hex,u,sizeof(u));
        vectors_ok=vectors_ok && hx448_test_hex(result_hex,expected,sizeof(expected));

        bool scalar_mult_ok=vectors_ok;
        if(vectors_ok)
        {
            hx448_scalarmult(output,scalar,u);
            scalar_mult_ok=(memcmp(output,expected,sizeof(output))==0);
        }
        printf("hcrypto x448: RFC7748 scalar multiplication %s\r\n",scalar_mult_ok?"ok":"failed");
        ok=ok && scalar_mult_ok;
    }

    {
        static const char alice_private_hex[]="9a8f4925d1519f5775cf46b04b5800d4ee9ee8bae8bc5565d498c28dd9c9baf574a9419744897391006382a6f127ab1d9ac2d8c0a598726b";
        static const char non_canonical_hex[]="ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff";
        static const char non_canonical_secret_hex[]="66e2e682b1f8e68c809f1bb3e406bd826921d9c1a5bfbfcbab7ae72feecee63660eabd54934f3382061d17607f581a90bdac917a064959fb";

        uint8_t alice_private[HX448_BYTES];
        uint8_t point[HX448_BYTES];
        uint8_t expected[HX448_BYTES];
        uint8_t output[HX448_BYTES];

        bool non_canonical_ok=hx448_test_hex(alice_private_hex,alice_private,sizeof(alice_private));
        non_canonical_ok=non_canonical_ok && hx448_test_hex(non_canonical_hex,point,sizeof(point));
        non_canonical_ok=non_canonical_ok && hx448_test_hex(non_canonical_secret_hex,expected,sizeof(expected));
        if(non_canonical_ok)
        {
            hx448_scalarmult(output,alice_private,point);
            non_canonical_ok=(memcmp(output,expected,sizeof(output))==0);
        }
        printf("hcrypto x448: non-canonical u %s\r\n",non_canonical_ok?"ok":"failed");
        ok=ok && non_canonical_ok;
    }

    {
        static const char alice_private_hex[]="9a8f4925d1519f5775cf46b04b5800d4ee9ee8bae8bc5565d498c28dd9c9baf574a9419744897391006382a6f127ab1d9ac2d8c0a598726b";
        static const char *const low_order_points[]=
        {
            "0000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000",
            "0100000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000",
            "fefffffffffffffffffffffffffffffffffffffffffffffffffffffffeffffffffffffffffffffffffffffffffffffffffffffffffffffff"
        };

        uint8_t alice_private[HX448_BYTES];
        uint8_t output[HX448_BYTES];
        static const uint8_t zero[HX448_BYTES]= {0};

        bool low_order_ok=hx448_test_hex(alice_private_hex,alice_private,sizeof(alice_private));
        for(size_t i=0; low_order_ok && i<(sizeof(low_order_points)/sizeof(low_order_points[0])); i++)
        {
            uint8_t point[HX448_BYTES];
            low_order_ok=hx448_test_hex(low_order_points[i],point,sizeof(point));
            if(low_order_ok)
            {
                hx448_scalarmult(output,alice_private,point);
                low_order_ok=(memcmp(output,zero,sizeof(output))==0);
            }
        }
        printf("hcrypto x448: low-order peer keys %s\r\n",low_order_ok?"ok":"failed");
        ok=ok && low_order_ok;
    }

    {
        uint8_t public_key[HX448_BYTES];
        uint8_t private_key[HX448_BYTES];
        bool keygen_args_ok=!hx448_keygen(NULL,private_key) && !hx448_keygen(public_key,NULL);
        printf("hcrypto x448: keygen argument checks %s\r\n",keygen_args_ok?"ok":"failed");
        ok=ok && keygen_args_ok;
    }

    /*
     * KEM: 固定私钥/密文/共享密钥已知答案。
     */
    {
        static const char private_hex[]="01080f161d242b323940474e555c636a71787f868d949ba2a9b0b7bec5ccd3dae1e8eff6fd040b121920272e353c434a51585f666d747b82";
        static const char ciphertext_hex[]="18353102ddddba61e127ce1b239fb98a82a953c327d2b96a0440c90e4d4a3ee5912b1b0d1e21916765c3090103cd84154685bc533df24ee3";
        static const char secret_hex[]="5ef7b9fa69269ae6cfa764348593aab3695657a4fd2f9a1ddef276c703952df9ef1e9b268e616e30e2e4835aeddc25d1f99571b55e2cdc55";
        uint8_t private_key[HX448_BYTES];
        uint8_t ciphertext[HX448_BYTES];
        uint8_t expected[HX448_BYTES];
        uint8_t secret[HX448_BYTES];
        bool kat_ok=hx448_test_hex(private_hex,private_key,sizeof(private_key))
                    && hx448_test_hex(ciphertext_hex,ciphertext,sizeof(ciphertext))
                    && hx448_test_hex(secret_hex,expected,sizeof(expected))
                    && hx448_kem_decapsulate(private_key,ciphertext,secret)
                    && (memcmp(secret,expected,sizeof(secret))==0);
        printf("hcrypto x448: kem kat %s\r\n",kat_ok?"ok":"failed");
        ok=ok && kat_ok;
    }

    /*
     * KEM自洽往返与篡改密文。
     */
    {
        uint8_t recipient_public_key[HX448_BYTES];
        uint8_t recipient_private_key[HX448_BYTES];
        uint8_t ciphertext[HX448_BYTES];
        uint8_t tampered[HX448_BYTES];
        uint8_t sender_secret[HX448_BYTES];
        uint8_t recipient_secret[HX448_BYTES];
        bool kem_ok=hx448_kem_keygen(recipient_public_key,recipient_private_key)
                    && hx448_kem_encapsulate(recipient_public_key,ciphertext,sender_secret)
                    && (memcmp(ciphertext,recipient_public_key,sizeof(ciphertext))!=0)
                    && hx448_kem_decapsulate(recipient_private_key,ciphertext,recipient_secret)
                    && (memcmp(sender_secret,recipient_secret,sizeof(sender_secret))==0);
        if(kem_ok)
        {
            memcpy(tampered,ciphertext,sizeof(tampered));
            tampered[0]^=0x01;
            kem_ok=hx448_kem_decapsulate(recipient_private_key,tampered,recipient_secret)
                   && (memcmp(sender_secret,recipient_secret,sizeof(sender_secret))!=0);
        }
        if(kem_ok)
        {
            memset(tampered,0,sizeof(tampered));
            kem_ok=!hx448_kem_decapsulate(recipient_private_key,tampered,recipient_secret);
        }
        if(kem_ok)
        {
            kem_ok=!hx448_kem_keygen(NULL,recipient_private_key)
                   && !hx448_kem_keygen(recipient_public_key,NULL)
                   && !hx448_kem_encapsulate(NULL,ciphertext,sender_secret)
                   && !hx448_kem_encapsulate(recipient_public_key,NULL,sender_secret)
                   && !hx448_kem_encapsulate(recipient_public_key,ciphertext,NULL)
                   && !hx448_kem_decapsulate(NULL,ciphertext,recipient_secret)
                   && !hx448_kem_decapsulate(recipient_private_key,NULL,recipient_secret)
                   && !hx448_kem_decapsulate(recipient_private_key,ciphertext,NULL);
        }
        printf("hcrypto x448: kem roundtrip/tamper %s\r\n",kem_ok?"ok":"failed");
        ok=ok && kem_ok;
    }

    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hx448_test(argc,argv);
}
