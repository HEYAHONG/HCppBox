/*
 * hbox 单元测试
 * X25519已知答案测试。
 * 向量来源: OpenSSL test/recipes/30-test_evp_data/evppkey_ecx.txt
 * (RFC 7748 6.1 密钥交换、非规范u与低阶点)，以及 RFC 7748 5.2 标量乘向量。
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "hbox.h"

static bool hx25519_test_hex(const char *hex,uint8_t *value,size_t value_length)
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

int hx25519_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;

    {
        static const char alice_private_hex[]="77076d0a7318a57d3c16c17251b26645df4c2f87ebc0992ab177fba51db92c2a";
        static const char alice_public_hex[]="8520f0098930a754748b7ddcb43ef75a0dbf3a0d26381af4eba4a98eaa9b4e6a";
        static const char bob_private_hex[]="5dab087e624a8a4b79e17f8b83800ee66f3bb1292618b6fd1c2f8b27ff88e0eb";
        static const char bob_public_hex[]="de9edb7d7b7dc1b4d35b61c2ece435373f8343c85b78674dadfc7e146f882b4f";
        static const char shared_secret_hex[]="4a5d9d5ba4ce2de1728e3bf480350f25e07e21c947d19e3376f09b3c1e161742";

        uint8_t alice_private[HX25519_BYTES];
        uint8_t alice_public[HX25519_BYTES];
        uint8_t bob_private[HX25519_BYTES];
        uint8_t bob_public[HX25519_BYTES];
        uint8_t shared_secret[HX25519_BYTES];
        uint8_t output[HX25519_BYTES];
        static const uint8_t base_point[HX25519_BYTES]= {9};

        bool vectors_ok=hx25519_test_hex(alice_private_hex,alice_private,sizeof(alice_private));
        vectors_ok=vectors_ok && hx25519_test_hex(alice_public_hex,alice_public,sizeof(alice_public));
        vectors_ok=vectors_ok && hx25519_test_hex(bob_private_hex,bob_private,sizeof(bob_private));
        vectors_ok=vectors_ok && hx25519_test_hex(bob_public_hex,bob_public,sizeof(bob_public));
        vectors_ok=vectors_ok && hx25519_test_hex(shared_secret_hex,shared_secret,sizeof(shared_secret));

        bool key_exchange_ok=vectors_ok;
        if(vectors_ok)
        {
            hx25519_scalarmult(output,alice_private,base_point);
            key_exchange_ok=key_exchange_ok && (memcmp(output,alice_public,sizeof(output))==0);
            hx25519_scalarmult(output,bob_private,base_point);
            key_exchange_ok=key_exchange_ok && (memcmp(output,bob_public,sizeof(output))==0);
            hx25519_scalarmult(output,alice_private,bob_public);
            key_exchange_ok=key_exchange_ok && (memcmp(output,shared_secret,sizeof(output))==0);
            hx25519_scalarmult(output,bob_private,alice_public);
            key_exchange_ok=key_exchange_ok && (memcmp(output,shared_secret,sizeof(output))==0);
        }
        printf("hcrypto x25519: RFC7748 key exchange %s\r\n",key_exchange_ok?"ok":"failed");
        ok=ok && key_exchange_ok;
    }

    {
        static const char scalar_hex[]="a546e36bf0527c9d3b16154b82465edd62144c0ac1fc5a18506a2244ba449ac4";
        static const char u_hex[]="e6db6867583030db3594c1a424b15f7c726624ec26b3353b10a903a6d0ab1c4c";
        static const char result_hex[]="c3da55379de9c6908e94ea4df28d084f32eccf03491c71f754b4075577a28552";

        uint8_t scalar[HX25519_BYTES];
        uint8_t u[HX25519_BYTES];
        uint8_t expected[HX25519_BYTES];
        uint8_t output[HX25519_BYTES];

        bool vectors_ok=hx25519_test_hex(scalar_hex,scalar,sizeof(scalar));
        vectors_ok=vectors_ok && hx25519_test_hex(u_hex,u,sizeof(u));
        vectors_ok=vectors_ok && hx25519_test_hex(result_hex,expected,sizeof(expected));

        bool scalar_mult_ok=vectors_ok;
        if(vectors_ok)
        {
            hx25519_scalarmult(output,scalar,u);
            scalar_mult_ok=(memcmp(output,expected,sizeof(output))==0);
        }
        printf("hcrypto x25519: RFC7748 scalar multiplication %s\r\n",scalar_mult_ok?"ok":"failed");
        ok=ok && scalar_mult_ok;
    }

    {
        static const char alice_private_hex[]="77076d0a7318a57d3c16c17251b26645df4c2f87ebc0992ab177fba51db92c2a";
        static const char *const low_order_points[]=
        {
            "0000000000000000000000000000000000000000000000000000000000000000",
            "0100000000000000000000000000000000000000000000000000000000000000",
            "e0eb7a7c3b41b8ae1656e3faf19fc46ada098deb9c32b1fd866205165f49b800",
            "5f9c95bca3508c24b1d0b1559c83ef5b04445cc4581c8e86d8224eddd09f1157",
            "ecffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff7f",
            "edffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff7f",
            "eeffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff7f"
        };

        uint8_t alice_private[HX25519_BYTES];
        uint8_t output[HX25519_BYTES];
        static const uint8_t zero[HX25519_BYTES]= {0};

        bool low_order_ok=hx25519_test_hex(alice_private_hex,alice_private,sizeof(alice_private));
        for(size_t i=0; low_order_ok && i<(sizeof(low_order_points)/sizeof(low_order_points[0])); i++)
        {
            uint8_t point[HX25519_BYTES];
            low_order_ok=hx25519_test_hex(low_order_points[i],point,sizeof(point));
            if(low_order_ok)
            {
                hx25519_scalarmult(output,alice_private,point);
                low_order_ok=(memcmp(output,zero,sizeof(output))==0);
            }
        }
        printf("hcrypto x25519: low-order peer keys %s\r\n",low_order_ok?"ok":"failed");
        ok=ok && low_order_ok;
    }

    {
        static const char alice_private_hex[]="77076d0a7318a57d3c16c17251b26645df4c2f87ebc0992ab177fba51db92c2a";
        static const char alice_public_hex[]="8520f0098930a754748b7ddcb43ef75a0dbf3a0d26381af4eba4a98eaa9b4e6a";

        uint8_t alice_private[HX25519_BYTES];
        uint8_t alice_public[HX25519_BYTES];
        uint8_t point[HX25519_BYTES];
        uint8_t output[HX25519_BYTES];

        bool high_bit_ok=hx25519_test_hex(alice_private_hex,alice_private,sizeof(alice_private));
        high_bit_ok=high_bit_ok && hx25519_test_hex(alice_public_hex,alice_public,sizeof(alice_public));
        if(high_bit_ok)
        {
            memset(point,0,sizeof(point));
            point[0]=9;
            point[HX25519_BYTES-1]=0x80;
            hx25519_scalarmult(output,alice_private,point);
            high_bit_ok=(memcmp(output,alice_public,sizeof(output))==0);
        }
        printf("hcrypto x25519: non-canonical u high bit %s\r\n",high_bit_ok?"ok":"failed");
        ok=ok && high_bit_ok;
    }

    {
        uint8_t public_key[HX25519_BYTES];
        uint8_t private_key[HX25519_BYTES];
        bool keygen_args_ok=!hx25519_keygen(NULL,private_key) && !hx25519_keygen(public_key,NULL);
        printf("hcrypto x25519: keygen argument checks %s\r\n",keygen_args_ok?"ok":"failed");
        ok=ok && keygen_args_ok;
    }

    /*
     * KEM: 固定私钥/密文/共享密钥已知答案。
     */
    {
        static const char private_hex[]="01080f161d242b323940474e555c636a71787f868d949ba2a9b0b7bec5ccd3da";
        static const char ciphertext_hex[]="7f701b57745fa4fc912df7d7919dbaa2cef82f22f438aaba68180a3dab0a8168";
        static const char secret_hex[]="0bc241ab9eed00aab6544f1e7639f035ba741044b1fd09ccb1fdcc1a1509942d";
        uint8_t private_key[HX25519_BYTES];
        uint8_t ciphertext[HX25519_BYTES];
        uint8_t expected[HX25519_BYTES];
        uint8_t secret[HX25519_BYTES];
        bool kat_ok=hx25519_test_hex(private_hex,private_key,sizeof(private_key))
                    && hx25519_test_hex(ciphertext_hex,ciphertext,sizeof(ciphertext))
                    && hx25519_test_hex(secret_hex,expected,sizeof(expected))
                    && hx25519_kem_decapsulate(private_key,ciphertext,secret)
                    && (memcmp(secret,expected,sizeof(secret))==0);
        printf("hcrypto x25519: kem kat %s\r\n",kat_ok?"ok":"failed");
        ok=ok && kat_ok;
    }

    /*
     * KEM自洽往返与篡改密文。
     */
    {
        uint8_t recipient_public_key[HX25519_BYTES];
        uint8_t recipient_private_key[HX25519_BYTES];
        uint8_t ciphertext[HX25519_BYTES];
        uint8_t tampered[HX25519_BYTES];
        uint8_t sender_secret[HX25519_BYTES];
        uint8_t recipient_secret[HX25519_BYTES];
        bool kem_ok=hx25519_kem_keygen(recipient_public_key,recipient_private_key)
                    && hx25519_kem_encapsulate(recipient_public_key,ciphertext,sender_secret)
                    && (memcmp(ciphertext,recipient_public_key,sizeof(ciphertext))!=0)
                    && hx25519_kem_decapsulate(recipient_private_key,ciphertext,recipient_secret)
                    && (memcmp(sender_secret,recipient_secret,sizeof(sender_secret))==0);
        if(kem_ok)
        {
            memcpy(tampered,ciphertext,sizeof(tampered));
            tampered[0]^=0x01;
            kem_ok=hx25519_kem_decapsulate(recipient_private_key,tampered,recipient_secret)
                   && (memcmp(sender_secret,recipient_secret,sizeof(sender_secret))!=0);
        }
        if(kem_ok)
        {
            memset(tampered,0,sizeof(tampered));
            kem_ok=!hx25519_kem_decapsulate(recipient_private_key,tampered,recipient_secret);
        }
        if(kem_ok)
        {
            kem_ok=!hx25519_kem_keygen(NULL,recipient_private_key)
                   && !hx25519_kem_keygen(recipient_public_key,NULL)
                   && !hx25519_kem_encapsulate(NULL,ciphertext,sender_secret)
                   && !hx25519_kem_encapsulate(recipient_public_key,NULL,sender_secret)
                   && !hx25519_kem_encapsulate(recipient_public_key,ciphertext,NULL)
                   && !hx25519_kem_decapsulate(NULL,ciphertext,recipient_secret)
                   && !hx25519_kem_decapsulate(recipient_private_key,NULL,recipient_secret)
                   && !hx25519_kem_decapsulate(recipient_private_key,ciphertext,NULL);
        }
        printf("hcrypto x25519: kem roundtrip/tamper %s\r\n",kem_ok?"ok":"failed");
        ok=ok && kem_ok;
    }

    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hx25519_test(argc,argv);
}
