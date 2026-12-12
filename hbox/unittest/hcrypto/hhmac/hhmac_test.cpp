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

    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hhmac_test(argc,argv);
}
