/*
 * hbox 单元测试
 * 测试内容按组件/子组件拆分。
 */
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "hbox.h"

static bool hoaep_test_hex(const char *hex,uint8_t *value,size_t value_length)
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

static bool hoaep_test_bytes(const uint8_t *value,size_t value_length,const char *hex)
{
    uint8_t expected[512];
    if(value_length>sizeof(expected) || !hoaep_test_hex(hex,expected,value_length))
    {
        return false;
    }
    return memcmp(value,expected,value_length)==0;
}

/* RSA-OAEP-1,1024位 */
static const char hoaep_test_1024_n[]="a8b3b284af8eb50b387034a860f146c4919f318763cd6c5598c8ae4811a1e0abc4c7e0b082d693a5e7fced675cf4668512772c0cbc64a742c6c630f533c8cc72f62ae833c40bf25842e984bb78bdbf97c0107d55bdb662f5c4e0fab9845cb5148ef7392dd3aaff93ae1e6b667bb3d4247616d4f5ba10d4cfd226de88d39f16fb";
static const char hoaep_test_1024_d[]="53339cfdb79fc8466a655c7316aca85c55fd8f6dd898fdaf119517ef4f52e8fd8e258df93fee180fa0e4ab29693cd83b152a553d4ac4d1812b8b9fa5af0e7f55fe7304df41570926f3311f15c4d65a732c483116ee3d3d2d0af3549ad9bf7cbfb78ad884f84d5beb04724dc7369b31def37d0cf539e9cfcdd3de653729ead5d1";

/* RSA-2048 */
static const char hoaep_test_2048_n[]="cd0081ea7b2ae1ea06d59f7c73d9ffb94a09615c2e4ba7c636cef08dd3533ec3185525b015c769b99a77d6725bf9c3532a9b6e5f6627d5fb85160768d3dda9cbd35974511717dc3d309d2fc47ee41f97e32adb7f9dd864a1c4767a666ecd71bc1aacf5e7517f4b38594fea9b05e42d5ada9912008013e45316a4d9bb8ed086b88d28758bacaf922d46a868b485d239c9baeb0e2b64592710f42b2d1ea0a4b4802c0becab328f8a68b0073bdb546feea9809d2849912b390c1532bc7e29c7658f8175fae46f34332ff87bcab3e40649b98577869da0ea718353f0722754886913648760d122be676e0fc483dd20ffc31bda96a31966c9aa2e75ad03de47e1c44f";
static const char hoaep_test_2048_d[]="60297ac7991b167a06d6b24758b8cbe208beb9b2d9ec9738bd80f90a2e35005dd7ce292d9e29ba885bd316fef1f20913bc0ac90d6b0808b2414d82104441d8624a33ce0233c8f780a48b375aff02d76712228a702484db3f9ebecccfbbee1709dba182800d949e9e4216e0bff3558388f8bd90da373a1d82743ec3fbdd1427fd16825a657a316912e8695365117ca2f845c909405fcac55f895fc15d20386c26ee78c9e99075029a178a6c1e4cf0c200e8a9cfb27e9d156f86e6c2adc22b1a84a1cd5ca5b2790875d79407c84b352395cb81cc3fed5bb043b69ede0c07204550025cee8c5f440170b6120bb48e0f747bcd8f522110850df043c428dfd1870531";

static bool hoaep_test_load_key(hrsa_key_t *key,const char *n,const char *d)
{
    memset(key,0,sizeof(*key));
    size_t n_length=strlen(n)/2;
    size_t d_length=strlen(d)/2;
    if(n_length>sizeof(key->n) || d_length>sizeof(key->d))
    {
        return false;
    }
    if(!hoaep_test_hex(n,key->n,n_length) || !hoaep_test_hex(d,key->d,d_length))
    {
        return false;
    }
    key->n_length=n_length;
    key->d_length=d_length;
    key->e[0]=0x01;
    key->e[1]=0x00;
    key->e[2]=0x01;
    key->e_length=3;
    return true;
}

int hoaep_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;
    static hrsa_oaep_context_t ctx;
    hrsa_key_t key1024;
    hrsa_key_t key2048;
    if(!hoaep_test_load_key(&key1024,hoaep_test_1024_n,hoaep_test_1024_d)
            || !hoaep_test_load_key(&key2048,hoaep_test_2048_n,hoaep_test_2048_d))
    {
        printf("hcrypto oaep: key load failed!\r\n");
        return 1;
    }
    if(hrsa_key_bits(&key1024)!=1024 || hrsa_key_bits(&key2048)!=2048
            || !hrsa_key_public_is_ok(&key1024) || !hrsa_key_private_is_ok(&key1024))
    {
        printf("hcrypto oaep: key check failed!\r\n");
        return 1;
    }

    /*
     * OpenSSL evppkey_rsa_common.txt 中RSA-OAEP-1的SHA-1解密向量。
     */
    static const struct
    {
        const char *cipher;
        const char *plain;
    } sha1_vectors[]=
    {
        {
            "354fe67b4a126d5d35fe36c777791a3f7ba13def484e2d3908aff722fad468fb21696de95d0be911c2d3174f8afcc201035f7b6d8e69402de5451618c21a535fa9d7bfc5b8dd9fc243f8cf927db31322d6e881eaa91a996170e657a05a266426d98c88003f8477c1227094a0d9fa1e8c4024309ce1ecccb5210035d47ac72e8a",
            "6628194e12073db03ba94cda9ef9532397d50dba79b987004afefe34"
        },
        {
            "640db1acc58e0568fe5407e5f9b701dff8c3c91e716c536fc7fcec6cb5b71c1165988d4a279e1577d730fc7a29932e3f00c81515236d8d8e31017a7a09df4352d904cdeb79aa583adcc31ea698a4c05283daba9089be5491f67c1a4ee48dc74bbbe6643aef846679b4cb395a352d5ed115912df696ffe0702932946d71492b44",
            "750c4047f547e8e41411856523298ac9bae245efaf1397fbe56f9dd5"
        },
        {
            "423736ed035f6026af276c35c0b3741b365e5f76ca091b4e8c29e2f0befee603595aa8322d602d2e625e95eb81b2f1c9724e822eca76db8618cf09c5343503a4360835b5903bc637e3879fb05e0ef32685d5aec5067cd7cc96fe4b2670b6eac3066b1fcf5686b68589aafb7d629b02d8f8625ca3833624d4800fb081b1cf94eb",
            "d94ae0832e6445ce42331cb06d531a82b1db4baad30f746dc916df24d4e3c2451fff59a6423eb0e1d02d4fe646cf699dfd818c6e97b051"
        },
        {
            "45ead4ca551e662c9800f1aca8283b0525e6abae30be4b4aba762fa40fd3d38e22abefc69794f6ebbbc05ddbb11216247d2f412fd0fba87c6e3acd888813646fd0e48e785204f9c3f73d6d8239562722dddd8771fec48b83a31ee6f592c4cfd4bc88174f3b13a112aae3b9f7b80e0fc6f7255ba880dc7d8021e22ad6a85f0755",
            "52e650d98e7f2a048b4f86852153b97e01dd316f346a19f67a85"
        },
        {
            "36f6e34d94a8d34daacba33a2139d00ad85a9345a86051e73071620056b920e219005855a213a0f23897cdcd731b45257c777fe908202befdd0b58386b1244ea0cf539a05d5d10329da44e13030fd760dcd644cfef2094d1910d3f433e1c7c6dd18bc1f2df7f643d662fb9dd37ead9059190f4fa66ca39e869c4eb449cbdc439",
            "8da89fd9e5f974a29feffb462b49180f6cf9e802"
        },
        {
            "42cee2617b1ecea4db3f4829386fbd61dafbf038e180d837c96366df24c097b4ab0fac6bdf590d821c9f10642e681ad05b8d78b378c0f46ce2fad63f74e0ad3df06b075d7eb5f5636f8d403b9059ca761b5c62bb52aa45002ea70baace08ded243b9d8cbd62a68ade265832b56564e43a6fa42ed199a099769742df1539e8255",
            "26521050844271"
        }
    };

    printf("hcrypto oaep: openssl sha1 decrypt start!\r\n");
    for(size_t i=0; i<sizeof(sha1_vectors)/sizeof(sha1_vectors[0]); i++)
    {
        uint8_t cipher[128];
        uint8_t message[128];
        size_t message_length=sizeof(message);
        size_t cipher_length=strlen(sha1_vectors[i].cipher)/2;
        size_t plain_length=strlen(sha1_vectors[i].plain)/2;
        if(!hoaep_test_hex(sha1_vectors[i].cipher,cipher,cipher_length))
        {
            printf("hcrypto oaep: sha1 vector %zu load failed!\r\n",i);
            ok=false;
            continue;
        }
        if(!hrsa_oaep_decrypt(&ctx,HRSA_OAEP_HASH_SHA1,NULL,0,cipher,cipher_length,&key1024,message,&message_length))
        {
            printf("hcrypto oaep: sha1 vector %zu decrypt failed!\r\n",i);
            ok=false;
        }
        else if(message_length!=plain_length || !hoaep_test_bytes(message,message_length,sha1_vectors[i].plain))
        {
            printf("hcrypto oaep: sha1 vector %zu mismatch!\r\n",i);
            ok=false;
        }
    }
    if(ok)
    {
        printf("hcrypto oaep: openssl sha1 decrypt ok!\r\n");
    }

    /*
     * OpenSSL生成的SHA-256、带label解密向量。
     */
    {
        static const char cipher_hex[]="206f36cd4127d126d0311cbbaaff1d53960042a6c386c21ea07fe8dbc7e3e9490b2c0a50b15ad6025abaff2f62e5a95d94fda524414bcab05f79700ee5eb8dc77bb4cca110cad2330d318cf98fcb72a6d91c10aeed6fd33b29758e55396223bfe30f03e16bf0535aff9bb985a6c0b0017e9e0a7f8515a894b31408217fd2cff4";
        static const uint8_t label[]="hcrypto-oaep";
        static const uint8_t plain[]="OpenSSL OAEP SHA-256 KAT";
        uint8_t cipher[128];
        uint8_t message[128];
        size_t message_length=sizeof(message);
        printf("hcrypto oaep: openssl sha256 decrypt start!\r\n");
        if(!hoaep_test_hex(cipher_hex,cipher,sizeof(cipher))
                || !hrsa_oaep_decrypt(&ctx,HRSA_OAEP_HASH_SHA256,label,sizeof(label)-1,cipher,sizeof(cipher),&key1024,message,&message_length))
        {
            printf("hcrypto oaep: openssl sha256 decrypt failed!\r\n");
            ok=false;
        }
        else if(message_length!=sizeof(plain)-1 || memcmp(message,plain,sizeof(plain)-1)!=0)
        {
            printf("hcrypto oaep: openssl sha256 decrypt mismatch!\r\n");
            ok=false;
        }
        else
        {
            printf("hcrypto oaep: openssl sha256 decrypt ok!\r\n");
        }
    }

    /*
     * 固定种子的加密向量。
     */
    {
        static const uint8_t label[]="hcrypto-oaep";
        static const uint8_t plain[]="OpenSSL OAEP SHA-256 KAT";
        static const char expected_hex[]="6b367ff292c7d492d9889019c7db19f557e84fe71d210eb99ec3c7acc594662884cb7a8ecf0a9159d70af862021f0bb8170ca65f24d5fdca582567394986f7f235b9bb8c8a586d819412bbc50b8a7ec23154425948bad7e2e0e1c12a2ab844f5824873d58dbfd795d50d5bdf1fe84c25e8b058e9be2dd16437b23432b7ee5328";
        uint8_t seed[32];
        uint8_t cipher[128];
        size_t cipher_length=sizeof(cipher);
        for(size_t i=0; i<sizeof(seed); i++)
        {
            seed[i]=(uint8_t)i;
        }
        printf("hcrypto oaep: fixed seed sha256 encrypt start!\r\n");
        if(!hrsa_oaep_encrypt_with_seed(&ctx,HRSA_OAEP_HASH_SHA256,label,sizeof(label)-1,plain,sizeof(plain)-1,&key1024,seed,sizeof(seed),cipher,&cipher_length))
        {
            printf("hcrypto oaep: fixed seed sha256 encrypt failed!\r\n");
            ok=false;
        }
        else if(cipher_length!=sizeof(cipher) || !hoaep_test_bytes(cipher,cipher_length,expected_hex))
        {
            printf("hcrypto oaep: fixed seed sha256 encrypt mismatch!\r\n");
            ok=false;
        }
        else
        {
            printf("hcrypto oaep: fixed seed sha256 encrypt ok!\r\n");
        }
    }
    {
        static const uint8_t plain[]="Deterministic OAEP SHA-1";
        static const char expected_hex[]="01e55af87ad84b9f3163e20c838d5340f302a9337b4f9bdaba8623a7424099108debc2ff494922cc00e6045639b2bd772be2210cfa8b2e540c8f179fce1a7240bf984883fa3b14e467108ec21e57f8e8ac8da0b6373c5d8f7b46ef2221c44d6079f125069554c936de2e4db66c127c773a4b06802b911d6a2b3923fc5e286863";
        uint8_t seed[20];
        uint8_t cipher[128];
        size_t cipher_length=sizeof(cipher);
        for(size_t i=0; i<sizeof(seed); i++)
        {
            seed[i]=(uint8_t)i;
        }
        printf("hcrypto oaep: fixed seed sha1 encrypt start!\r\n");
        if(!hrsa_oaep_encrypt_with_seed(&ctx,HRSA_OAEP_HASH_SHA1,NULL,0,plain,sizeof(plain)-1,&key1024,seed,sizeof(seed),cipher,&cipher_length))
        {
            printf("hcrypto oaep: fixed seed sha1 encrypt failed!\r\n");
            ok=false;
        }
        else if(cipher_length!=sizeof(cipher) || !hoaep_test_bytes(cipher,cipher_length,expected_hex))
        {
            printf("hcrypto oaep: fixed seed sha1 encrypt mismatch!\r\n");
            ok=false;
        }
        else
        {
            printf("hcrypto oaep: fixed seed sha1 encrypt ok!\r\n");
        }
    }

    /*
     * 加解密往返。
     */
    {
        static const uint8_t label[]="label for roundtrip";
        uint8_t cipher[256];
        uint8_t message[256];
        size_t cipher_length=sizeof(cipher);
        size_t message_length=sizeof(message);
        printf("hcrypto oaep: roundtrip start!\r\n");
        if(!hrsa_oaep_encrypt(&ctx,HRSA_OAEP_HASH_SHA256,label,sizeof(label)-1,(const uint8_t *)"roundtrip sha256",16,&key1024,cipher,&cipher_length)
                || !hrsa_oaep_decrypt(&ctx,HRSA_OAEP_HASH_SHA256,label,sizeof(label)-1,cipher,cipher_length,&key1024,message,&message_length)
                || message_length!=16 || memcmp(message,"roundtrip sha256",16)!=0)
        {
            printf("hcrypto oaep: roundtrip sha256 failed!\r\n");
            ok=false;
        }
        else
        {
            cipher_length=sizeof(cipher);
            message_length=sizeof(message);
            if(!hrsa_oaep_encrypt(&ctx,HRSA_OAEP_HASH_SHA1,NULL,0,(const uint8_t *)"",0,&key1024,cipher,&cipher_length)
                    || !hrsa_oaep_decrypt(&ctx,HRSA_OAEP_HASH_SHA1,NULL,0,cipher,cipher_length,&key1024,message,&message_length)
                    || message_length!=0)
            {
                printf("hcrypto oaep: roundtrip empty message failed!\r\n");
                ok=false;
            }
            else
            {
                cipher_length=sizeof(cipher);
                message_length=sizeof(message);
                if(!hrsa_oaep_encrypt(&ctx,HRSA_OAEP_HASH_SHA256,NULL,0,(const uint8_t *)"rsa2048 oaep",12,&key2048,cipher,&cipher_length)
                        || !hrsa_oaep_decrypt(&ctx,HRSA_OAEP_HASH_SHA256,NULL,0,cipher,cipher_length,&key2048,message,&message_length)
                        || message_length!=12 || memcmp(message,"rsa2048 oaep",12)!=0)
                {
                    printf("hcrypto oaep: roundtrip rsa2048 failed!\r\n");
                    ok=false;
                }
                else
                {
                    printf("hcrypto oaep: roundtrip ok!\r\n");
                }
            }
        }
    }

    /*
     * OpenSSL RSA-2048的SHA-1解密向量。
     */
    {
        static const char cipher_hex[]="458708dfbd42a1297ce7a9c86c7087ab80b1754810929b89c5107ca55368587686986fce94d86cc1595b3fb736223a656ec0f34d18ba1cc5665593610f56c58e26b272d584f3d983a5c91085700755aebd921fb280bba3eda7046ec07b43e7298e52d59edc92be4639a8ce08b2f85976ecf6d98cc469eeb9d5d8e2a32ea8a6626edafe1038b3df455668a9f3c77cad8b92fb872e00058c3d2a7ede1a1f03fc5622084ae04d9d24f6bf0995c58d35b93b699b9763595e123f2ab0863cc9229eb290e2ede7715c7a8f39e0b9a3e2e1b56ebb62f1cbfbb5986fb212ebd785b83d01d968b11d1756c7337f70c1f1a63bff03608e24f3a2fd44e67f832a8701c5d5af";
        static const char plain[]="Hello World";
        uint8_t cipher[256];
        uint8_t message[256];
        size_t message_length=sizeof(message);
        printf("hcrypto oaep: openssl rsa2048 decrypt start!\r\n");
        if(!hoaep_test_hex(cipher_hex,cipher,sizeof(cipher))
                || !hrsa_oaep_decrypt(&ctx,HRSA_OAEP_HASH_SHA1,NULL,0,cipher,sizeof(cipher),&key2048,message,&message_length))
        {
            printf("hcrypto oaep: openssl rsa2048 decrypt failed!\r\n");
            ok=false;
        }
        else if(message_length!=sizeof(plain)-1 || memcmp(message,plain,sizeof(plain)-1)!=0)
        {
            printf("hcrypto oaep: openssl rsa2048 decrypt mismatch!\r\n");
            ok=false;
        }
        else
        {
            printf("hcrypto oaep: openssl rsa2048 decrypt ok!\r\n");
        }
    }

    /*
     * 错误输入/篡改/错误标签/错误密钥/长度错误。
     */
    {
        static const char cipher_hex[]="354fe67b4a126d5d35fe36c777791a3f7ba13def484e2d3908aff722fad468fb21696de95d0be911c2d3174f8afcc201035f7b6d8e69402de5451618c21a535fa9d7bfc5b8dd9fc243f8cf927db31322d6e881eaa91a996170e657a05a266426d98c88003f8477c1227094a0d9fa1e8c4024309ce1ecccb5210035d47ac72e8a";
        uint8_t cipher[128];
        uint8_t message[128];
        size_t message_length=sizeof(message);
        printf("hcrypto oaep: negative tests start!\r\n");
        if(!hoaep_test_hex(cipher_hex,cipher,sizeof(cipher)))
        {
            printf("hcrypto oaep: negative vector load failed!\r\n");
            ok=false;
        }
        else
        {
            cipher[sizeof(cipher)-1]^=0x01;
            message_length=sizeof(message);
            if(hrsa_oaep_decrypt(&ctx,HRSA_OAEP_HASH_SHA1,NULL,0,cipher,sizeof(cipher),&key1024,message,&message_length)
                    || message_length!=0)
            {
                printf("hcrypto oaep: tampered ciphertext should fail!\r\n");
                ok=false;
            }
            cipher[sizeof(cipher)-1]^=0x01;

            message_length=sizeof(message);
            if(hrsa_oaep_decrypt(&ctx,HRSA_OAEP_HASH_SHA1,(const uint8_t *)"bad label",9,cipher,sizeof(cipher),&key1024,message,&message_length)
                    || message_length!=0)
            {
                printf("hcrypto oaep: wrong label should fail!\r\n");
                ok=false;
            }

            message_length=sizeof(message);
            if(hrsa_oaep_decrypt(&ctx,HRSA_OAEP_HASH_SHA1,NULL,0,cipher,sizeof(cipher),&key2048,message,&message_length))
            {
                printf("hcrypto oaep: wrong key should fail!\r\n");
                ok=false;
            }

            message_length=sizeof(message);
            if(hrsa_oaep_decrypt(&ctx,HRSA_OAEP_HASH_SHA1,NULL,0,cipher,sizeof(cipher)-1,&key1024,message,&message_length))
            {
                printf("hcrypto oaep: short ciphertext should fail!\r\n");
                ok=false;
            }

            message_length=0;
            if(hrsa_oaep_decrypt(&ctx,HRSA_OAEP_HASH_SHA1,NULL,0,cipher,sizeof(cipher),&key1024,message,&message_length))
            {
                printf("hcrypto oaep: small message buffer should fail!\r\n");
                ok=false;
            }

            if(hrsa_oaep_decrypt(NULL,HRSA_OAEP_HASH_SHA1,NULL,0,cipher,sizeof(cipher),&key1024,message,&message_length)
                    || hrsa_oaep_decrypt(&ctx,HRSA_OAEP_HASH_SHA1,NULL,0,NULL,0,&key1024,message,&message_length)
                    || hrsa_oaep_decrypt(&ctx,HRSA_OAEP_HASH_SHA1,NULL,0,cipher,sizeof(cipher),NULL,message,&message_length)
                    || hrsa_oaep_decrypt(&ctx,HRSA_OAEP_HASH_SHA1,NULL,0,cipher,sizeof(cipher),&key1024,message,NULL))
            {
                printf("hcrypto oaep: NULL argument should fail!\r\n");
                ok=false;
            }
        }
    }

    /*
     * SHA-512与1024位密钥组合空间不足。
     */
    {
        uint8_t cipher[128];
        uint8_t message[128];
        size_t cipher_length=sizeof(cipher);
        size_t message_length=sizeof(message);
        printf("hcrypto oaep: parameter limit start!\r\n");
        if(hrsa_oaep_encrypt(&ctx,HRSA_OAEP_HASH_SHA512,NULL,0,(const uint8_t *)"x",1,&key1024,cipher,&cipher_length))
        {
            printf("hcrypto oaep: sha512 with 1024 key should fail!\r\n");
            ok=false;
        }
        else if(hrsa_oaep_decrypt(&ctx,HRSA_OAEP_HASH_SHA512,NULL,0,cipher,128,&key1024,message,&message_length))
        {
            printf("hcrypto oaep: sha512 decrypt with 1024 key should fail!\r\n");
            ok=false;
        }
        else
        {
            uint8_t seed[20];
            uint8_t large[200];
            memset(large,0x5a,sizeof(large));
            cipher_length=sizeof(cipher);
            for(size_t i=0; i<sizeof(seed); i++)
            {
                seed[i]=(uint8_t)i;
            }
            if(hrsa_oaep_encrypt_with_seed(&ctx,HRSA_OAEP_HASH_SHA1,NULL,0,large,110,&key1024,seed,sizeof(seed),cipher,&cipher_length))
            {
                printf("hcrypto oaep: too long message should fail!\r\n");
                ok=false;
            }
            else
            {
                printf("hcrypto oaep: parameter limit ok!\r\n");
            }
        }
    }

    if(!ok)
    {
        printf("hcrypto oaep: failed!\r\n");
        return 1;
    }
    printf("hcrypto oaep: all ok!\r\n");
    return 0;
}

int main(int argc,const char *argv[])
{
    return hoaep_test(argc,argv);
}
