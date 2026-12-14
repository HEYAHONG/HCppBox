/*
 * hbox 单元测试
 * 本文件参考 test/HBoxTest 中的测试内容，按组件/子组件拆分。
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

static bool hhmac_test_hex(const char *hex,uint8_t *value,size_t value_length)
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

/*
 * NULL输入校验：message_len==0时允许message为NULL并返回0；
 * message_len>0且message为NULL时返回-1。
 */
static bool hhmac_test_null_input(void)
{
    uint8_t key[16]= {0};
    bool ok=true;
#define HHMAC_TEST_NULL_INPUT(CTX_TYPE,STARTS,UPDATE,FINISH) \
    { \
        CTX_TYPE ctx; \
        ok=(ok && (STARTS(&ctx,key,sizeof(key))==0)); \
        ok=(ok && (UPDATE(&ctx,NULL,1)!=0)); \
        ok=(ok && (UPDATE(&ctx,NULL,0)==0)); \
        ok=(ok && (FINISH(&ctx)==0)); \
    }
    HHMAC_TEST_NULL_INPUT(hhmac_md4_context_t,hhmac_md4_starts,hhmac_md4_update,hhmac_md4_finish);
    HHMAC_TEST_NULL_INPUT(hhmac_md5_context_t,hhmac_md5_starts,hhmac_md5_update,hhmac_md5_finish);
    HHMAC_TEST_NULL_INPUT(hhmac_sha1_context_t,hhmac_sha1_starts,hhmac_sha1_update,hhmac_sha1_finish);
    HHMAC_TEST_NULL_INPUT(hhmac_sha2_sha224_context_t,hhmac_sha2_sha224_starts,hhmac_sha2_sha224_update,hhmac_sha2_sha224_finish);
    HHMAC_TEST_NULL_INPUT(hhmac_sha2_sha256_context_t,hhmac_sha2_sha256_starts,hhmac_sha2_sha256_update,hhmac_sha2_sha256_finish);
    HHMAC_TEST_NULL_INPUT(hhmac_sha2_sha384_context_t,hhmac_sha2_sha384_starts,hhmac_sha2_sha384_update,hhmac_sha2_sha384_finish);
    HHMAC_TEST_NULL_INPUT(hhmac_sha2_sha512_context_t,hhmac_sha2_sha512_starts,hhmac_sha2_sha512_update,hhmac_sha2_sha512_finish);
    HHMAC_TEST_NULL_INPUT(hhmac_sha2_sha512_224_context_t,hhmac_sha2_sha512_224_starts,hhmac_sha2_sha512_224_update,hhmac_sha2_sha512_224_finish);
    HHMAC_TEST_NULL_INPUT(hhmac_sha2_sha512_256_context_t,hhmac_sha2_sha512_256_starts,hhmac_sha2_sha512_256_update,hhmac_sha2_sha512_256_finish);
    HHMAC_TEST_NULL_INPUT(hhmac_sm3_context_t,hhmac_sm3_starts,hhmac_sm3_update,hhmac_sm3_finish);
    HHMAC_TEST_NULL_INPUT(hhmac_ripemd160_context_t,hhmac_ripemd160_starts,hhmac_ripemd160_update,hhmac_ripemd160_finish);
    HHMAC_TEST_NULL_INPUT(hhmac_sha3_224_context_t,hhmac_sha3_224_starts,hhmac_sha3_224_update,hhmac_sha3_224_finish);
    HHMAC_TEST_NULL_INPUT(hhmac_sha3_256_context_t,hhmac_sha3_256_starts,hhmac_sha3_256_update,hhmac_sha3_256_finish);
    HHMAC_TEST_NULL_INPUT(hhmac_sha3_384_context_t,hhmac_sha3_384_starts,hhmac_sha3_384_update,hhmac_sha3_384_finish);
    HHMAC_TEST_NULL_INPUT(hhmac_sha3_512_context_t,hhmac_sha3_512_starts,hhmac_sha3_512_update,hhmac_sha3_512_finish);
#undef HHMAC_TEST_NULL_INPUT
    printf("hcrypto hmac null input: %s\r\n",ok?"ok":"failed");
    return ok;
}

int hhmac_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;
    {
        static const struct
        {
            const char *algorithm;
            const char *key;
            const char *message;
            const char *output;
        } vectors[]=
        {
            {
                "SHA1",
                "000102030405060708090A0B0C0D0E0F10111213",
                "Sample message for keylen<blocklen",
                "4C99FF0CB1B31BD33F8431DBAF4D17FCD356A807"
            },
            {
                "SHA1",
                "000102030405060708090A0B0C0D0E0F101112131415161718191A1B1C1D1E1F202122232425262728292A2B2C2D2E2F303132333435363738393A3B3C3D3E3F",
                "Sample message for keylen=blocklen",
                "5FD596EE78D5553C8FF4E72D266DFD192366DA29"
            },
            {
                "SHA256",
                "000102030405060708090A0B0C0D0E0F101112131415161718191A1B1C1D1E1F",
                "Sample message for keylen<blocklen",
                "A28CF43130EE696A98F14A37678B56BCFCBDD9E5CF69717FECF5480F0EBDF790"
            },
            {
                "SHA256",
                "000102030405060708090A0B0C0D0E0F101112131415161718191A1B1C1D1E1F202122232425262728292A2B2C2D2E2F303132333435363738393A3B3C3D3E3F",
                "Sample message for keylen=blocklen",
                "8BB9A1DB9806F20DF7F77B82138C7914D174D59E13DC4D0169C9057B133E1D62"
            },
            {
                "SHA3-224",
                "0B0B0B0B0B0B0B0B0B0B0B0B0B0B0B0B0B0B0B0B",
                "Hi There",
                "3B16546BBC7BE2706A031DCAFD56373D9884367641D8C59AF3C860F7"
            },
            {
                "SHA3-256",
                "0B0B0B0B0B0B0B0B0B0B0B0B0B0B0B0B0B0B0B0B",
                "Hi There",
                "BA85192310DFFA96E2A3A40E69774351140BB7185E1202CDCC917589F95E16BB"
            },
            {
                "SHA3-384",
                "0B0B0B0B0B0B0B0B0B0B0B0B0B0B0B0B0B0B0B0B",
                "Hi There",
                "68D2DCF7FD4DDD0A2240C8A437305F61FB7334CFB5D0226E1BC27DC10A2E723A20D370B47743130E26AC7E3D532886BD"
            },
            {
                "SHA3-512",
                "0B0B0B0B0B0B0B0B0B0B0B0B0B0B0B0B0B0B0B0B",
                "Hi There",
                "EB3FBD4B2EAAB8F5C504BD3A41465AACEC15770A7CABAC531E482F860B5EC7BA47CCB2C6F2AFCE8F88D22B6DC61380F23A668FD3888BB80537C0A0B86407689E"
            },
            {
                "SHA3-224",
                "AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA",
                "Test Using Larger Than Block-Size Key - Hash Key First",
                "5E73D57BD011F0F92FEF3C3B92EA4BCB4821C6D83C37DB34F29E0760"
            },
            {
                "SHA3-256",
                "AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA",
                "Test Using Larger Than Block-Size Key - Hash Key First",
                "49AD92B02124FDAC9627AE45E008A696182AB6BFB8470457777C744AEB9DF06F"
            },
            {
                "SHA3-384",
                "AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA",
                "Test Using Larger Than Block-Size Key - Hash Key First",
                "3E7B62D091D75F484892BC2ED26D7B0ED37C9529F0227197CC8522971EB6F7215DD4E0CC6EA306987E0CBFE914F3A916"
            },
            {
                "SHA3-512",
                "AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA",
                "Test Using Larger Than Block-Size Key - Hash Key First",
                "FAFC7B7FE3332CE153966B27F6586FA5B49EC5D8DFF3D7FD26A011451CA4C9DE437913879159D9C5181A9A6F377EF18B48399756DECEA695B04FE90A9D3B93D1"
            }
        };
        for(size_t i=0; i<(sizeof(vectors)/sizeof(vectors[0])); i++)
        {
            uint8_t key[256];
            uint8_t expected[64];
            size_t key_length=strlen(vectors[i].key)/2;
            size_t output_length=strlen(vectors[i].output)/2;
            bool match=hhmac_test_hex(vectors[i].key,key,key_length)
                       && hhmac_test_hex(vectors[i].output,expected,output_length);
            if(match && (strcmp(vectors[i].algorithm,"SHA1")==0))
            {
                hhmac_sha1_context_t ctx;
                hhmac_sha1_starts(&ctx,key,key_length);
                hhmac_sha1_update(&ctx,(const uint8_t *)vectors[i].message,strlen(vectors[i].message));
                hhmac_sha1_finish(&ctx);
                match=(sizeof(ctx.hash_result)==output_length)
                      && (memcmp(ctx.hash_result,expected,output_length)==0);
            }
            else if(match && (strcmp(vectors[i].algorithm,"SHA256")==0))
            {
                hhmac_sha2_sha256_context_t ctx;
                hhmac_sha2_sha256_starts(&ctx,key,key_length);
                hhmac_sha2_sha256_update(&ctx,(const uint8_t *)vectors[i].message,strlen(vectors[i].message));
                hhmac_sha2_sha256_finish(&ctx);
                match=(sizeof(ctx.hash_result)==output_length)
                      && (memcmp(ctx.hash_result,expected,output_length)==0);
            }
            else if(match && (strcmp(vectors[i].algorithm,"SHA3-224")==0))
            {
                hhmac_sha3_224_context_t ctx;
                hhmac_sha3_224_starts(&ctx,key,key_length);
                hhmac_sha3_224_update(&ctx,(const uint8_t *)vectors[i].message,strlen(vectors[i].message));
                hhmac_sha3_224_finish(&ctx);
                match=(sizeof(ctx.hash_result)==output_length)
                      && (memcmp(ctx.hash_result,expected,output_length)==0);
            }
            else if(match && (strcmp(vectors[i].algorithm,"SHA3-256")==0))
            {
                hhmac_sha3_256_context_t ctx;
                hhmac_sha3_256_starts(&ctx,key,key_length);
                hhmac_sha3_256_update(&ctx,(const uint8_t *)vectors[i].message,strlen(vectors[i].message));
                hhmac_sha3_256_finish(&ctx);
                match=(sizeof(ctx.hash_result)==output_length)
                      && (memcmp(ctx.hash_result,expected,output_length)==0);
            }
            else if(match && (strcmp(vectors[i].algorithm,"SHA3-384")==0))
            {
                hhmac_sha3_384_context_t ctx;
                hhmac_sha3_384_starts(&ctx,key,key_length);
                hhmac_sha3_384_update(&ctx,(const uint8_t *)vectors[i].message,strlen(vectors[i].message));
                hhmac_sha3_384_finish(&ctx);
                match=(sizeof(ctx.hash_result)==output_length)
                      && (memcmp(ctx.hash_result,expected,output_length)==0);
            }
            else if(match && (strcmp(vectors[i].algorithm,"SHA3-512")==0))
            {
                hhmac_sha3_512_context_t ctx;
                hhmac_sha3_512_starts(&ctx,key,key_length);
                hhmac_sha3_512_update(&ctx,(const uint8_t *)vectors[i].message,strlen(vectors[i].message));
                hhmac_sha3_512_finish(&ctx);
                match=(sizeof(ctx.hash_result)==output_length)
                      && (memcmp(ctx.hash_result,expected,output_length)==0);
            }
            else
            {
                match=false;
            }
            printf("hcrypto hmac-%s kat %d: %s\r\n",vectors[i].algorithm,(int)i,match?"ok":"failed");
            if(!match)
            {
                ok=false;
            }
        }
    }
    {
        const char *key="1234567890";
        const char *message="123455666";
        {
            hhmac_md4_context_t ctx;
            hhmac_md4_starts(&ctx,(const uint8_t *)key,strlen(key));
            hhmac_md4_update(&ctx,(const uint8_t *)message,strlen(message));
            hhmac_md4_finish(&ctx);
            printf("hcrypto hmac-md4:key=%s,message=%s,result=",key,message);
            for(size_t i=0; i<sizeof(ctx.hash_result); i++)
            {
                printf("%02X",ctx.hash_result[i]);
            }
            printf("\r\n");
        }
        {
            hhmac_md5_context_t ctx;
            hhmac_md5_starts(&ctx,(const uint8_t *)key,strlen(key));
            hhmac_md5_update(&ctx,(const uint8_t *)message,strlen(message));
            hhmac_md5_finish(&ctx);
            printf("hcrypto hmac-md5:key=%s,message=%s,result=",key,message);
            for(size_t i=0; i<sizeof(ctx.hash_result); i++)
            {
                printf("%02X",ctx.hash_result[i]);
            }
            printf("\r\n");
        }
        {
            hhmac_sha1_context_t ctx;
            hhmac_sha1_starts(&ctx,(const uint8_t *)key,strlen(key));
            hhmac_sha1_update(&ctx,(const uint8_t *)message,strlen(message));
            hhmac_sha1_finish(&ctx);
            printf("hcrypto hmac-sha1:key=%s,message=%s,result=",key,message);
            for(size_t i=0; i<sizeof(ctx.hash_result); i++)
            {
                printf("%02X",ctx.hash_result[i]);
            }
            printf("\r\n");
        }
        {
            hhmac_sha2_sha224_context_t ctx;
            hhmac_sha2_sha224_starts(&ctx,(const uint8_t *)key,strlen(key));
            hhmac_sha2_sha224_update(&ctx,(const uint8_t *)message,strlen(message));
            hhmac_sha2_sha224_finish(&ctx);
            printf("hcrypto hmac-sha2_sha224:key=%s,message=%s,result=",key,message);
            for(size_t i=0; i<sizeof(ctx.hash_result); i++)
            {
                printf("%02X",ctx.hash_result[i]);
            }
            printf("\r\n");
        }
        {
            hhmac_sha2_sha256_context_t ctx;
            hhmac_sha2_sha256_starts(&ctx,(const uint8_t *)key,strlen(key));
            hhmac_sha2_sha256_update(&ctx,(const uint8_t *)message,strlen(message));
            hhmac_sha2_sha256_finish(&ctx);
            printf("hcrypto hmac-sha2_sha256:key=%s,message=%s,result=",key,message);
            for(size_t i=0; i<sizeof(ctx.hash_result); i++)
            {
                printf("%02X",ctx.hash_result[i]);
            }
            printf("\r\n");
        }
        {
            hhmac_sha2_sha384_context_t ctx;
            hhmac_sha2_sha384_starts(&ctx,(const uint8_t *)key,strlen(key));
            hhmac_sha2_sha384_update(&ctx,(const uint8_t *)message,strlen(message));
            hhmac_sha2_sha384_finish(&ctx);
            printf("hcrypto hmac-sha2_sha384:key=%s,message=%s,result=",key,message);
            for(size_t i=0; i<sizeof(ctx.hash_result); i++)
            {
                printf("%02X",ctx.hash_result[i]);
            }
            printf("\r\n");
        }
        {
            hhmac_sha2_sha512_context_t ctx;
            hhmac_sha2_sha512_starts(&ctx,(const uint8_t *)key,strlen(key));
            hhmac_sha2_sha512_update(&ctx,(const uint8_t *)message,strlen(message));
            hhmac_sha2_sha512_finish(&ctx);
            printf("hcrypto hmac-sha2_sha512:key=%s,message=%s,result=",key,message);
            for(size_t i=0; i<sizeof(ctx.hash_result); i++)
            {
                printf("%02X",ctx.hash_result[i]);
            }
            printf("\r\n");
        }

        {
            hhmac_sm3_context_t ctx;
            hhmac_sm3_starts(&ctx,(const uint8_t *)key,strlen(key));
            hhmac_sm3_update(&ctx,(const uint8_t *)message,strlen(message));
            hhmac_sm3_finish(&ctx);
            printf("hcrypto hmac-sm3:key=%s,message=%s,result=",key,message);
            for(size_t i=0; i<sizeof(ctx.hash_result); i++)
            {
                printf("%02X",ctx.hash_result[i]);
            }
            printf("\r\n");
        }

        {
            hhmac_ripemd160_context_t ctx;
            hhmac_ripemd160_starts(&ctx,(const uint8_t *)key,strlen(key));
            hhmac_ripemd160_update(&ctx,(const uint8_t *)message,strlen(message));
            hhmac_ripemd160_finish(&ctx);
            printf("hcrypto hmac-ripemd160:key=%s,message=%s,result=",key,message);
            for(size_t i=0; i<sizeof(ctx.hash_result); i++)
            {
                printf("%02X",ctx.hash_result[i]);
            }
            printf("\r\n");
        }
    }

    {
        static const struct
        {
            const char *algorithm;
            const char *message;
            const char *output;
        } empty_key_vectors[]=
        {
            {"SHA1","","fbdb1d1b18aa6c08324b7d64b71fb76370690e1d"},
            {"SHA1","abc","9b4a918f398d74d3e367970aba3cbe54e4d2b5d9"},
            {"SHA256","","b613679a0814d9ec772f95d778c35fc5ff1697c493715653c6c712144292c5ad"},
            {"SHA256","abc","fd7adb152c05ef80dccf50a1fa4c05d5a3ec6da95575fc312ae7c5d091836351"}
        };
        for(size_t i=0; i<(sizeof(empty_key_vectors)/sizeof(empty_key_vectors[0])); i++)
        {
            uint8_t expected[64];
            size_t output_length=strlen(empty_key_vectors[i].output)/2;
            bool match=hhmac_test_hex(empty_key_vectors[i].output,expected,output_length);
            if(match && (strcmp(empty_key_vectors[i].algorithm,"SHA1")==0))
            {
                hhmac_sha1_context_t ctx;
                match=(hhmac_sha1_starts(&ctx,NULL,0)==0)
                      && (hhmac_sha1_update(&ctx,(const uint8_t *)empty_key_vectors[i].message,strlen(empty_key_vectors[i].message))==0)
                      && (hhmac_sha1_finish(&ctx)==0)
                      && (memcmp(ctx.hash_result,expected,output_length)==0);
            }
            else if(match && (strcmp(empty_key_vectors[i].algorithm,"SHA256")==0))
            {
                hhmac_sha2_sha256_context_t ctx;
                match=(hhmac_sha2_sha256_starts(&ctx,NULL,0)==0)
                      && (hhmac_sha2_sha256_update(&ctx,(const uint8_t *)empty_key_vectors[i].message,strlen(empty_key_vectors[i].message))==0)
                      && (hhmac_sha2_sha256_finish(&ctx)==0)
                      && (memcmp(ctx.hash_result,expected,output_length)==0);
            }
            else
            {
                match=false;
            }
            printf("hcrypto hmac-%s empty key %d: %s\r\n",empty_key_vectors[i].algorithm,(int)i,match?"ok":"failed");
            if(!match)
            {
                ok=false;
            }
        }
    }

    {
        /*
         * HMAC-SHA512/224与HMAC-SHA512/256固定向量。
         * 向量由OpenSSL 3.5.5 EVP_MAC HMAC生成，并与Python hmac交叉验证。
         * 覆盖空密钥/空消息、短密钥、块长密钥、超块长密钥与多块消息。
         */
        static const char *key_empty="";
        static const char *key_short="0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b";
        static const char *key_block="aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa";
        static const char *key_long="aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa";
        static const char *key_mid="0c0c0c0c0c0c0c0c0c0c0c0c0c0c0c0c0c0c0c0c0c0c0c0c0c0c0c0c0c0c0c0c";
        static const char *message_short="4869205468657265";
        static const char *message_block="dddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddd";
        static const char *message_multi="000102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f202122232425262728292a2b2c2d2e2f303132333435363738393a3b3c3d3e3f404142434445464748494a4b4c4d4e4f505152535455565758595a5b5c5d5e5f606162636465666768696a6b6c6d6e6f707172737475767778797a7b7c7d7e7f808182838485868788898a8b8c8d8e8f909192939495969798999a9b9c9d9e9fa0a1a2a3a4a5a6a7a8a9aaabacadaeafb0b1b2b3b4b5b6b7b8b9babbbcbdbebfc0c1c2c3c4c5c6c7";
        static const char *message_text1="54657374205573696e67204c6172676572205468616e20426c6f636b2d53697a65204b6579202d2048617368204b6579204669727374";
        static const char *message_text2="54657374205573696e67204c6172676572205468616e20426c6f636b2d53697a65204b657920616e64204c6172676572205468616e204f6e6520426c6f636b2d53697a652044617461";
        static const struct
        {
            const char *key;
            const char *message;
            const char *output_224;
            const char *output_256;
        } vectors[]=
        {
            {key_empty, "", "de43f6b96f2d08cebe1ee9c02c53d96b68c1e55b6c15d6843b410d4c", "b79c9951df595274582dc094a1ba46c33e4a36878b2d83cb8553f0fe467dcdcf"},
            {key_short, message_short, "b244ba01307c0e7a8ccaad13b1067a4cf6b961fe0c6a20bda3d92039", "9f9126c3d9c3c330d760425ca8a217e31feae31bfe70196ff81642b868402eab"},
            {key_block, message_block, "277390b95b0df1ef9dfd8b3d3fb743f926c1a218b7395f069a849a55", "43f646ed8c6943876be9d998cb56cf2936ce6bba342b4230e9a0c5ebbb35b239"},
            {key_long, message_text1, "29bef8ce88b54d4226c3c7718ea9e32ace2429026f089e38cea9aeda", "87123c45f7c537a404f8f47cdbedda1fc9bec60eeb971982ce7ef10e774e6539"},
            {key_mid, message_multi, "98a7742de7cd36d5fda507a26d9d4591de1b47fd836a325c3184bee7", "d131b4e28e6b216e66cb63113bdc0cc6f1b18a2d596f831488d9b34a8369bebe"},
            {key_short, message_text2, "ee0d7027f4c50336c38c4ee0149d79607f56b21adc686aef7ff940fd", "62fb7c33cc291729bb39c8daaa75c5520ed0827ba8bc3a7ecf3ab820f360b362"}
        };
        for(size_t i=0; i<(sizeof(vectors)/sizeof(vectors[0])); i++)
        {
            for(size_t k=0; k<2; k++)
            {
                const char *output_hex=(k==0)?vectors[i].output_224:vectors[i].output_256;
                uint8_t key[256];
                uint8_t message[256];
                uint8_t expected[32];
                size_t key_length=strlen(vectors[i].key)/2;
                size_t message_length=strlen(vectors[i].message)/2;
                size_t output_length=strlen(output_hex)/2;
                bool match=hhmac_test_hex(vectors[i].key,key,key_length)
                           && ((message_length==0) || hhmac_test_hex(vectors[i].message,message,message_length))
                           && hhmac_test_hex(output_hex,expected,output_length)
                           && (output_length==(k==0?28:32));
                if(match)
                {
                    if(k==0)
                    {
                        hhmac_sha2_sha512_224_context_t ctx;
                        match=(hhmac_sha2_sha512_224_starts(&ctx,key,key_length)==0);
                        size_t offset=0;
                        size_t chunk=1;
                        while(match && (offset<message_length))
                        {
                            size_t current=chunk;
                            if(current>message_length-offset)
                            {
                                current=message_length-offset;
                            }
                            match=(hhmac_sha2_sha512_224_update(&ctx,&message[offset],current)==0);
                            offset+=current;
                            chunk=(chunk%7)+1;
                        }
                        match=match && (hhmac_sha2_sha512_224_finish(&ctx)==0)
                              && (memcmp(ctx.hash_result,expected,output_length)==0);
                    }
                    else
                    {
                        hhmac_sha2_sha512_256_context_t ctx;
                        match=(hhmac_sha2_sha512_256_starts(&ctx,key,key_length)==0);
                        size_t offset=0;
                        size_t chunk=1;
                        while(match && (offset<message_length))
                        {
                            size_t current=chunk;
                            if(current>message_length-offset)
                            {
                                current=message_length-offset;
                            }
                            match=(hhmac_sha2_sha512_256_update(&ctx,&message[offset],current)==0);
                            offset+=current;
                            chunk=(chunk%7)+1;
                        }
                        match=match && (hhmac_sha2_sha512_256_finish(&ctx)==0)
                              && (memcmp(ctx.hash_result,expected,output_length)==0);
                    }
                }
                printf("hcrypto hmac-%s kat %d: %s\r\n",(k==0)?"SHA512/224":"SHA512/256",(int)i,match?"ok":"failed");
                if(!match)
                {
                    ok=false;
                }
            }
        }
    }

    {
        uint8_t key[20]= {0};
        uint8_t message[1]= {0};
        hhmac_sha2_sha512_224_context_t ctx224;
        hhmac_sha2_sha512_256_context_t ctx256;
        bool same=(hhmac_sha2_sha512_224_starts(NULL,key,sizeof(key))!=0)
                  && (hhmac_sha2_sha512_224_starts(&ctx224,NULL,1)!=0)
                  && (hhmac_sha2_sha512_224_starts(&ctx224,NULL,0)==0)
                  && (hhmac_sha2_sha512_224_update(NULL,message,sizeof(message))!=0)
                  && (hhmac_sha2_sha512_224_update(&ctx224,NULL,0)==0)
                  && (hhmac_sha2_sha512_224_finish(NULL)!=0)
                  && (hhmac_sha2_sha512_224_finish(&ctx224)==0)
                  && (hhmac_sha2_sha512_256_starts(NULL,key,sizeof(key))!=0)
                  && (hhmac_sha2_sha512_256_starts(&ctx256,NULL,1)!=0)
                  && (hhmac_sha2_sha512_256_starts(&ctx256,NULL,0)==0)
                  && (hhmac_sha2_sha512_256_update(NULL,message,sizeof(message))!=0)
                  && (hhmac_sha2_sha512_256_update(&ctx256,NULL,0)==0)
                  && (hhmac_sha2_sha512_256_finish(NULL)!=0)
                  && (hhmac_sha2_sha512_256_finish(&ctx256)==0);
        printf("hcrypto hmac SHA512/224 SHA512/256 invalid parameters: %s\r\n",same?"ok":"failed");
        ok=same && ok;
    }

    ok=(ok && hhmac_test_null_input());

    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hhmac_test(argc,argv);
}
