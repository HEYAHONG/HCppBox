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

static bool haes_test_hex(const char *hex,uint8_t *value,size_t value_length)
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

static bool haes_test_modes(void)
{
    enum
    {
        HAES_MODE_CTR,
        HAES_MODE_CFB128,
        HAES_MODE_OFB
    };
    static const struct
    {
        int mode;
        const char *key;
        int bits;
        const char *iv;
        const char *plaintext;
        const char *ciphertext;
        const char *next_iv;
    } vectors[]=
    {
        {
            HAES_MODE_CTR,
            "7691BE035E5020A8AC6E618529F9A0DC",128,
            "00E0017B27777F3F4A1786F000000001",
            "000102030405060708090A0B0C0D0E0F101112131415161718191A1B1C1D1E1F20212223",
            "C1CF48A89F2FFDD9CF4652E9EFDB72D74540A42BDE6D7836D59A5CEAAEF3105325B2072F",
            "00e0017b27777f3f4a1786f000000004"
        },
        {
            HAES_MODE_CTR,
            "AE6852F8121067CC4BF7A5765577F39E",128,
            "00000030000000000000000000000001",
            "53696E676C6520626C6F636B206D7367",
            "E4095D4FB7A7B3792D6175A3261311B8",
            "00000030000000000000000000000002"
        },
        {
            HAES_MODE_CTR,
            "000102030405060708090A0B0C0D0E0F",128,
            "FFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFF",
            "000102030405060708090A0B0C0D0E0F101112131415161718191A1B1C1D1E1F",
            "3C451D31CA0284246CDEA892025DB51CD6B02924939A4D9577569B79BDD5C666",
            "00000000000000000000000000000001"
        },
        {
            HAES_MODE_CFB128,
            "2B7E151628AED2A6ABF7158809CF4F3C",128,
            "000102030405060708090A0B0C0D0E0F",
            "6BC1BEE22E409F96E93D7E117393172A",
            "3B3FD92EB72DAD20333449F8E83CFB4A",
            NULL
        },
        {
            HAES_MODE_CFB128,
            "2B7E151628AED2A6ABF7158809CF4F3C",128,
            "000102030405060708090A0B0C0D0E0F",
            "6BC1BEE22E409F96E93D7E1173",
            "3B3FD92EB72DAD20333449F8E8",
            NULL
        },
        {
            HAES_MODE_CFB128,
            "603DEB1015CA71BE2B73AEF0857D77811F352C073B6108D72D9810A30914DFF4",256,
            "000102030405060708090A0B0C0D0E0F",
            "6BC1BEE22E409F96E93D7E117393172A",
            "DC7E84BFDA79164B7ECD8486985D3860",
            NULL
        },
        {
            HAES_MODE_OFB,
            "2B7E151628AED2A6ABF7158809CF4F3C",128,
            "000102030405060708090A0B0C0D0E0F",
            "6BC1BEE22E409F96E93D7E117393172A",
            "3B3FD92EB72DAD20333449F8E83CFB4A",
            NULL
        },
        {
            HAES_MODE_OFB,
            "2B7E151628AED2A6ABF7158809CF4F3C",128,
            "000102030405060708090A0B0C0D0E0F",
            "6BC1BEE22E409F96E93D7E1173",
            "3B3FD92EB72DAD20333449F8E8",
            NULL
        },
        {
            HAES_MODE_OFB,
            "603DEB1015CA71BE2B73AEF0857D77811F352C073B6108D72D9810A30914DFF4",256,
            "000102030405060708090A0B0C0D0E0F",
            "6BC1BEE22E409F96E93D7E117393172A",
            "DC7E84BFDA79164B7ECD8486985D3860",
            NULL
        }
    };
    static const char *mode_names[]= {"CTR","CFB128","OFB"};
    bool ok=true;

    for(size_t i=0; i<(sizeof(vectors)/sizeof(vectors[0])); i++)
    {
        const size_t key_length=(size_t)vectors[i].bits/8;
        const size_t length=strlen(vectors[i].plaintext)/2;
        uint8_t key[32];
        uint8_t iv[16];
        uint8_t plaintext[64];
        uint8_t ciphertext[64];
        uint8_t output[64];
        uint8_t decrypted[64];
        uint8_t work_iv[16];
        uint8_t next_iv[16];

        bool vector_ok=haes_test_hex(vectors[i].key,key,key_length);
        vector_ok=vector_ok && haes_test_hex(vectors[i].iv,iv,sizeof(iv));
        vector_ok=vector_ok && haes_test_hex(vectors[i].plaintext,plaintext,length);
        vector_ok=vector_ok && haes_test_hex(vectors[i].ciphertext,ciphertext,length);

        haes_key_t key_ctx;
        if(vector_ok)
        {
            vector_ok=(haes_set_encrypt_key(key,vectors[i].bits,&key_ctx)==0);
        }

        if(vector_ok && vectors[i].mode==HAES_MODE_CTR)
        {
            memcpy(work_iv,iv,sizeof(work_iv));
            memset(output,0,sizeof(output));
            vector_ok=(haes_ctr_crypt_ex(plaintext,output,length,&key_ctx,work_iv)==0);
            vector_ok=vector_ok && (memcmp(output,ciphertext,length)==0);

            memcpy(work_iv,iv,sizeof(work_iv));
            memset(decrypted,0,sizeof(decrypted));
            vector_ok=vector_ok && (haes_ctr_crypt_ex(ciphertext,decrypted,length,&key_ctx,work_iv)==0);
            vector_ok=vector_ok && (memcmp(decrypted,plaintext,length)==0);

            vector_ok=vector_ok && haes_test_hex(vectors[i].next_iv,next_iv,sizeof(next_iv));
            vector_ok=vector_ok && (memcmp(work_iv,next_iv,sizeof(next_iv))==0);

            if(length>16)
            {
                memcpy(work_iv,iv,sizeof(work_iv));
                memset(output,0,sizeof(output));
                vector_ok=vector_ok && (haes_ctr_crypt_ex(plaintext,output,16,&key_ctx,work_iv)==0);
                vector_ok=vector_ok && (haes_ctr_crypt_ex(plaintext+16,output+16,length-16,&key_ctx,work_iv)==0);
                vector_ok=vector_ok && (memcmp(output,ciphertext,length)==0);
            }
        }
        else if(vector_ok)
        {
            size_t num=0;
            memcpy(work_iv,iv,sizeof(work_iv));
            memset(output,0,sizeof(output));
            if(vectors[i].mode==HAES_MODE_CFB128)
            {
                vector_ok=(haes_cfb128_encrypt_ex(plaintext,output,length,&key_ctx,work_iv,&num,true)==0);
            }
            else
            {
                vector_ok=(haes_ofb_encrypt_ex(plaintext,output,length,&key_ctx,work_iv,&num)==0);
            }
            vector_ok=vector_ok && (memcmp(output,ciphertext,length)==0);
            vector_ok=vector_ok && (num==(length%HAES_BLOCK_SIZE));

            num=0;
            memcpy(work_iv,iv,sizeof(work_iv));
            memset(decrypted,0,sizeof(decrypted));
            if(vectors[i].mode==HAES_MODE_CFB128)
            {
                vector_ok=vector_ok && (haes_cfb128_encrypt_ex(ciphertext,decrypted,length,&key_ctx,work_iv,&num,false)==0);
            }
            else
            {
                vector_ok=vector_ok && (haes_ofb_encrypt_ex(ciphertext,decrypted,length,&key_ctx,work_iv,&num)==0);
            }
            vector_ok=vector_ok && (memcmp(decrypted,plaintext,length)==0);

            const size_t split=(length>5)?5:length/2;
            if(length>split)
            {
                num=0;
                memcpy(work_iv,iv,sizeof(work_iv));
                memset(output,0,sizeof(output));
                if(vectors[i].mode==HAES_MODE_CFB128)
                {
                    vector_ok=vector_ok && (haes_cfb128_encrypt_ex(plaintext,output,split,&key_ctx,work_iv,&num,true)==0);
                    vector_ok=vector_ok && (haes_cfb128_encrypt_ex(plaintext+split,output+split,length-split,&key_ctx,work_iv,&num,true)==0);
                }
                else
                {
                    vector_ok=vector_ok && (haes_ofb_encrypt_ex(plaintext,output,split,&key_ctx,work_iv,&num)==0);
                    vector_ok=vector_ok && (haes_ofb_encrypt_ex(plaintext+split,output+split,length-split,&key_ctx,work_iv,&num)==0);
                }
                vector_ok=vector_ok && (memcmp(output,ciphertext,length)==0);
                vector_ok=vector_ok && (num==(length%HAES_BLOCK_SIZE));
            }
        }

        printf("hcrypto aes %s: %s\r\n",mode_names[vectors[i].mode],vector_ok?"ok":"failed");
        ok=ok && vector_ok;
    }

    {
        uint8_t key[16]= {0};
        uint8_t iv[16]= {0};
        uint8_t data[16]= {0};
        uint8_t output[16]= {0};
        size_t num=0;
        haes_key_t key_ctx;
        bool argument_ok=(haes_set_encrypt_key(key,128,&key_ctx)==0);
        argument_ok=argument_ok && (haes_ctr_crypt_ex(NULL,output,16,&key_ctx,iv)==-1);
        argument_ok=argument_ok && (haes_ctr_crypt_ex(data,NULL,16,&key_ctx,iv)==-1);
        argument_ok=argument_ok && (haes_ctr_crypt_ex(data,output,16,NULL,iv)==-1);
        argument_ok=argument_ok && (haes_ctr_crypt_ex(data,output,16,&key_ctx,NULL)==-1);
        argument_ok=argument_ok && (haes_cfb128_encrypt_ex(data,output,16,&key_ctx,iv,NULL,true)==-1);
        num=HAES_BLOCK_SIZE;
        argument_ok=argument_ok && (haes_cfb128_encrypt_ex(data,output,16,&key_ctx,iv,&num,true)==-1);
        num=0;
        argument_ok=argument_ok && (haes_cfb128_encrypt_ex(NULL,output,16,&key_ctx,iv,&num,true)==-1);
        argument_ok=argument_ok && (haes_ofb_encrypt_ex(data,output,16,&key_ctx,iv,NULL)==-1);
        num=HAES_BLOCK_SIZE;
        argument_ok=argument_ok && (haes_ofb_encrypt_ex(data,output,16,&key_ctx,iv,&num)==-1);
        printf("hcrypto aes modes: invalid argument %s\r\n",argument_ok?"ok":"failed");
        ok=ok && argument_ok;
    }

    return ok;
}

static bool haes_test_xts(void)
{
    static const struct
    {
        int bits;
        size_t length;
        const char *key;
        const char *tweak;
        const char *plaintext;
        const char *ciphertext;
    } vectors[]=
    {
        {
            128, 16,
            "1111111111111111111111111111111122222222222222222222222222222222",
            "33333333330000000000000000000000",
            "44444444444444444444444444444444",
            "c454185e6a16936e39334038acef838b"
        },
        {
            128, 32,
            "1111111111111111111111111111111122222222222222222222222222222222",
            "33333333330000000000000000000000",
            "4444444444444444444444444444444444444444444444444444444444444444",
            "c454185e6a16936e39334038acef838bfb186fff7480adc4289382ecd6d394f0",
        },
        {
            128, 512,
            "2718281828459045235360287471352631415926535897932384626433832795",
            "00000000000000000000000000000000",
            NULL,
            "27a7479befa1d476489f308cd4cfa6e2a96e4bbe3208ff25287dd3819616e89cc78cf7f5e543445f8333d8fa7f560000"
            "05279fa5d8b5e4ad40e736ddb4d35412328063fd2aab53e5ea1e0a9f332500a5df9487d07a5c92cc512c8866c7e860ce"
            "93fdf166a24912b422976146ae20ce846bb7dc9ba94a767aaef20c0d61ad02655ea92dc4c4e41a8952c651d33174be51"
            "a10c421110e6d81588ede82103a252d8a750e8768defffed9122810aaeb99f9172af82b604dc4b8e51bcb08235a6f434"
            "1332e4ca60482a4ba1a03b3e65008fc5da76b70bf1690db4eae29c5f1badd03c5ccf2a55d705ddcd86d449511ceb7ec3"
            "0bf12b1fa35b913f9f747a8afd1b130e94bff94effd01a91735ca1726acd0b197c4e5b03393697e126826fb6bbde8ecc"
            "1e08298516e2c9ed03ff3c1b7860f6de76d4cecd94c8119855ef5297ca67e9f3e7ff72b1e99785ca0a7e7720c5b36dc6"
            "d72cac9574c8cbbc2f801e23e56fd344b07f22154beba0f08ce8891e643ed995c94d9a69c9f1b5f499027a78572aeebd"
            "74d20cc39881c213ee770b1010e4bea718846977ae119f7a023ab58cca0ad752afe656bb3c17256a9f6e9bf19fdd5a38"
            "fc82bbe872c5539edb609ef4f79c203ebb140f2e583cb2ad15b4aa5b655016a8449277dbd477ef2c8d6c017db738b18d"
            "eb4a427d1923ce3ff262735779a418f20a282df920147beabe421ee5319d0568",
        },
        {
            256, 512,
            "271828182845904523536028747135266249775724709369995957496696762731415926535897932384626433832795"
            "02884197169399375105820974944592",
            "ff000000000000000000000000000000",
            NULL,
            "1c3b3a102f770386e4836c99e370cf9bea00803f5e482357a4ae12d414a3e63b5d31e276f8fe4a8d66b317f9ac683f44"
            "680a86ac35adfc3345befecb4bb188fd5776926c49a3095eb108fd1098baec70aaa66999a72a82f27d848b21d4a741b0"
            "c5cd4d5fff9dac89aeba122961d03a757123e9870f8acf1000020887891429ca2a3e7a7d7df7b10355165c8b9a6d0a7d"
            "e8b062c4500dc4cd120c0f7418dae3d0b5781c34803fa75421c790dfe1de1834f280d7667b327f6c8cd7557e12ac3a0f"
            "93ec05c52e0493ef31a12d3d9260f79a289d6a379bc70c50841473d1a8cc81ec583e9645e07b8d9670655ba5bbcfecc6"
            "dc3966380ad8fecb17b6ba02469a020a84e18e8f84252070c13e9f1f289be54fbc481457778f616015e1327a02b140f1"
            "505eb309326d68378f8374595c849d84f4c333ec4423885143cb47bd71c5edae9be69a2ffeceb1bec9de244fbe15992b"
            "11b77c040f12bd8f6a975a44a0f90c29a9abc3d4d893927284c58754cce294529f8614dcd2aba991925fedc4ae74ffac"
            "6e333b93eb4aff0479da9a410e4450e0dd7ae4c6e2910900575da401fc07059f645e8b7e9bfdef33943054ff84011493"
            "c27b3429eaedb4ed5376441a77ed43851ad77f16f541dfd269d50d6a5f14fb0aab1cbb4c1550be97f7ab4066193c4caa"
            "773dad38014bd2092fa755c824bb5e54c4f36ffda9fcea70b9c6e693e148c151",
        },
        {
            128, 17,
            "fffefdfcfbfaf9f8f7f6f5f4f3f2f1f0bfbebdbcbbbab9b8b7b6b5b4b3b2b1b0",
            "9a785634120000000000000000000000",
            "000102030405060708090a0b0c0d0e0f10",
            "6c1625db4671522d3d7599601de7ca09ed",
        },
        {
            128, 18,
            "fffefdfcfbfaf9f8f7f6f5f4f3f2f1f0bfbebdbcbbbab9b8b7b6b5b4b3b2b1b0",
            "9a785634120000000000000000000000",
            "000102030405060708090a0b0c0d0e0f1011",
            "d069444b7a7e0cab09e24447d24deb1fedbf",
        },
        {
            128, 19,
            "fffefdfcfbfaf9f8f7f6f5f4f3f2f1f0bfbebdbcbbbab9b8b7b6b5b4b3b2b1b0",
            "9a785634120000000000000000000000",
            "000102030405060708090a0b0c0d0e0f101112",
            "e5df1351c0544ba1350b3363cd8ef4beedbf9d",
        },
        {
            128, 20,
            "fffefdfcfbfaf9f8f7f6f5f4f3f2f1f0bfbebdbcbbbab9b8b7b6b5b4b3b2b1b0",
            "9a785634120000000000000000000000",
            "000102030405060708090a0b0c0d0e0f10111213",
            "9d84c813f719aa2c7be3f66171c7c5c2edbf9dac",
        },
        {
            256, 17,
            "271828182845904523536028747135266249775724709369995957496696762731415926535897932384626433832795"
            "02884197169399375105820974944592",
            "00000000000000000000000000000000",
            "000102030405060708090a0b0c0d0e0f10",
            "b5f737852b18e4cf31d7353ff220ca5e3a",
        },
        {
            256, 98,
            "271828182845904523536028747135266249775724709369995957496696762731415926535897932384626433832795"
            "02884197169399375105820974944592",
            "00000000000000000000000000000000",
            "000102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f202122232425262728292a2b2c2d2e2f"
            "303132333435363738393a3b3c3d3e3f404142434445464748494a4b4c4d4e4f505152535455565758595a5b5c5d5e5f"
            "6061",
            "3a060a8cad115a6f44572e3759e43c8fcad8bfcb233ff6ad71b7c1e7ca651508860aed34ec9506d368aa50274a31c16d"
            "2deae4d64c2a8096091c093f3820fb6d21089bcedaac361e3febe706cafe14b9bc89de34258d32ec3ad59fd2986a401e"
            "6bff",
        },
        {
            128, 65,
            "fffefdfcfbfaf9f8f7f6f5f4f3f2f1f0bfbebdbcbbbab9b8b7b6b5b4b3b2b1b0",
            "9a785634120000000000000000000000",
            "000102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f202122232425262728292a2b2c2d2e2f"
            "303132333435363738393a3b3c3d3e3f40",
            "edbf9dace45d6f6a7306e64be5dd824b2538f5724fcf24249ac111ab45ad39233ad6183c66fa548a3cdf3e36d2b21ccd"
            "e9ffb48286ec211619e02decc7ca0883c6",
        }
    };
    bool ok=true;

    for(size_t i=0; i<(sizeof(vectors)/sizeof(vectors[0])); i++)
    {
        const size_t key_length=(size_t)vectors[i].bits/8*2;
        const size_t length=vectors[i].length;
        uint8_t key[64];
        uint8_t tweak[16];
        uint8_t plaintext[512];
        uint8_t ciphertext[512];
        uint8_t output[512];
        uint8_t decrypted[512];
        uint8_t tweak_copy[16];

        bool vector_ok=haes_test_hex(vectors[i].key,key,key_length);
        vector_ok=vector_ok && haes_test_hex(vectors[i].tweak,tweak,sizeof(tweak));
        vector_ok=vector_ok && haes_test_hex(vectors[i].ciphertext,ciphertext,length);
        if(vectors[i].plaintext!=NULL)
        {
            vector_ok=vector_ok && haes_test_hex(vectors[i].plaintext,plaintext,length);
        }
        else
        {
            for(size_t j=0; j<length; j++)
            {
                plaintext[j]=(uint8_t)(j&0xFF);
            }
        }

        haes_xts_context_t context;
        vector_ok=vector_ok && (haes_xts_set_key(&context,key,vectors[i].bits)==0);

        memcpy(tweak_copy,tweak,sizeof(tweak_copy));
        memset(output,0,sizeof(output));
        vector_ok=vector_ok && (haes_xts_encrypt_ex(plaintext,output,length,&context,tweak)==0);
        vector_ok=vector_ok && (memcmp(output,ciphertext,length)==0);
        vector_ok=vector_ok && (memcmp(tweak,tweak_copy,sizeof(tweak))==0);

        memset(decrypted,0,sizeof(decrypted));
        vector_ok=vector_ok && (haes_xts_decrypt_ex(ciphertext,decrypted,length,&context,tweak)==0);
        vector_ok=vector_ok && (memcmp(decrypted,plaintext,length)==0);

        memcpy(output,plaintext,length);
        haes_xts_encrypt(output,output,length,&context,tweak);
        vector_ok=vector_ok && (memcmp(output,ciphertext,length)==0);
        haes_xts_decrypt(output,output,length,&context,tweak);
        vector_ok=vector_ok && (memcmp(output,plaintext,length)==0);

        printf("hcrypto aes-xts(aes%d, %u bytes): %s\r\n",vectors[i].bits,(unsigned int)length,vector_ok?"ok":"failed");
        ok=ok && vector_ok;
    }

    {
        static const char *key_hex="1111111111111111111111111111111122222222222222222222222222222222";
        uint8_t key[32];
        uint8_t plaintext[32];
        uint8_t output[32];
        uint8_t previous[32];
        bool tweak_ok=haes_test_hex(key_hex,key,sizeof(key));
        for(size_t i=0; i<sizeof(plaintext); i++)
        {
            plaintext[i]=0x44;
        }
        haes_xts_context_t context;
        tweak_ok=tweak_ok && (haes_xts_set_key(&context,key,128)==0);
        memset(previous,0,sizeof(previous));
        for(size_t i=0; i<8; i++)
        {
            uint8_t tweak[16]= {0};
            tweak[0]=(uint8_t)i;
            memset(output,0,sizeof(output));
            tweak_ok=tweak_ok && (haes_xts_encrypt_ex(plaintext,output,sizeof(output),&context,tweak)==0);
            tweak_ok=tweak_ok && (memcmp(output,previous,sizeof(output))!=0);
            memcpy(previous,output,sizeof(previous));
            tweak_ok=tweak_ok && (haes_xts_decrypt_ex(output,output,sizeof(output),&context,tweak)==0);
            tweak_ok=tweak_ok && (memcmp(output,plaintext,sizeof(plaintext))==0);
        }
        printf("hcrypto aes-xts multiple tweaks: %s\r\n",tweak_ok?"ok":"failed");
        ok=ok && tweak_ok;
    }

    {
        uint8_t key[64]= {0};
        uint8_t tweak[16]= {0};
        uint8_t data[32]= {0};
        uint8_t output[32]= {0};
        uint8_t marker[32];
        haes_xts_context_t context;
        bool argument_ok=(haes_xts_set_key(NULL,key,128)==-1);
        argument_ok=argument_ok && (haes_xts_set_key(&context,NULL,128)==-1);
        argument_ok=argument_ok && (haes_xts_set_key(&context,key,64)==-1);
        argument_ok=argument_ok && (haes_xts_set_key(&context,key,192)==-1);
        argument_ok=argument_ok && (haes_xts_set_key(&context,key,512)==-1);
        argument_ok=argument_ok && (haes_xts_set_key(&context,key,128)==0);
        argument_ok=argument_ok && (haes_xts_encrypt_ex(NULL,output,32,&context,tweak)==-1);
        argument_ok=argument_ok && (haes_xts_encrypt_ex(data,NULL,32,&context,tweak)==-1);
        argument_ok=argument_ok && (haes_xts_encrypt_ex(data,output,32,NULL,tweak)==-1);
        argument_ok=argument_ok && (haes_xts_encrypt_ex(data,output,32,&context,NULL)==-1);
        argument_ok=argument_ok && (haes_xts_encrypt_ex(data,output,0,&context,tweak)==-1);
        argument_ok=argument_ok && (haes_xts_encrypt_ex(data,output,15,&context,tweak)==-1);
        argument_ok=argument_ok && (haes_xts_decrypt_ex(NULL,output,32,&context,tweak)==-1);
        argument_ok=argument_ok && (haes_xts_decrypt_ex(data,NULL,32,&context,tweak)==-1);
        argument_ok=argument_ok && (haes_xts_decrypt_ex(data,output,32,NULL,tweak)==-1);
        argument_ok=argument_ok && (haes_xts_decrypt_ex(data,output,32,&context,NULL)==-1);
        argument_ok=argument_ok && (haes_xts_decrypt_ex(data,output,0,&context,tweak)==-1);
        argument_ok=argument_ok && (haes_xts_decrypt_ex(data,output,15,&context,tweak)==-1);

        memset(marker,0xA5,sizeof(marker));
        memcpy(output,marker,sizeof(marker));
        haes_xts_encrypt(NULL,output,32,&context,tweak);
        haes_xts_encrypt(data,output,15,&context,tweak);
        argument_ok=argument_ok && (memcmp(output,marker,sizeof(marker))==0);

        printf("hcrypto aes-xts invalid argument: %s\r\n",argument_ok?"ok":"failed");
        ok=ok && argument_ok;
    }

    return ok;
}

static bool haes_gcm_key_state(void)
{
    uint8_t key[16],iv[12]= {1,2,3,4,5,6,7,8,9,10,11,12},aad[8]= {0},plaintext[16],ciphertext[16],tag[16],output[16];
    for(size_t i=0; i<sizeof(key); i++) key[i]=(uint8_t)(i*3+1);
    for(size_t i=0; i<sizeof(plaintext); i++) plaintext[i]=(uint8_t)(i*9+2);
    bool ok=true;
    haes_gcm_context_t zero_ctx;
    memset(&zero_ctx,0,sizeof(zero_ctx));
    memset(ciphertext,0xAA,sizeof(ciphertext));
    memset(tag,0xAA,sizeof(tag));
    ok=ok && !haes_gcm_encrypt(&zero_ctx,iv,sizeof(iv),aad,sizeof(aad),plaintext,sizeof(plaintext),ciphertext,tag);
    for(size_t i=0; i<sizeof(ciphertext); i++)
    {
        ok=ok && (ciphertext[i]==0) && (tag[i]==0);
    }
    memset(output,0xAA,sizeof(output));
    ok=ok && !haes_gcm_decrypt(&zero_ctx,iv,sizeof(iv),aad,sizeof(aad),ciphertext,sizeof(ciphertext),tag,output);
    for(size_t i=0; i<sizeof(output); i++)
    {
        ok=ok && (output[i]==0);
    }
    haes_gcm_context_t bad;
    memset(&bad,0xAA,sizeof(bad));
    ok=ok && (haes_gcm_set_key(&bad,key,100)!=0);
    for(size_t i=0; i<sizeof(bad); i++)
    {
        ok=ok && (((const uint8_t *)&bad)[i]==0);
    }
    memset(ciphertext,0xAA,sizeof(ciphertext));
    memset(tag,0xAA,sizeof(tag));
    ok=ok && !haes_gcm_encrypt(&bad,iv,sizeof(iv),aad,sizeof(aad),plaintext,sizeof(plaintext),ciphertext,tag);
    for(size_t i=0; i<sizeof(ciphertext); i++)
    {
        ok=ok && (ciphertext[i]==0) && (tag[i]==0);
    }
    memset(output,0xAA,sizeof(output));
    ok=ok && !haes_gcm_decrypt(&bad,iv,sizeof(iv),aad,sizeof(aad),ciphertext,sizeof(ciphertext),tag,output);
    for(size_t i=0; i<sizeof(output); i++)
    {
        ok=ok && (output[i]==0);
    }
    memset(&bad,0xAA,sizeof(bad));
    ok=ok && (haes_gcm_set_key(&bad,NULL,128)!=0);
    for(size_t i=0; i<sizeof(bad); i++)
    {
        ok=ok && (((const uint8_t *)&bad)[i]==0);
    }
    memset(&bad,0xAA,sizeof(bad));
    ok=ok && (haes_gcm_set_key(&bad,key,0)!=0);
    ok=ok && (haes_gcm_set_key(&bad,key,128)==0)
         && haes_gcm_encrypt(&bad,iv,sizeof(iv),aad,sizeof(aad),plaintext,sizeof(plaintext),ciphertext,tag)
         && haes_gcm_decrypt(&bad,iv,sizeof(iv),aad,sizeof(aad),ciphertext,sizeof(ciphertext),tag,output)
         && (memcmp(output,plaintext,sizeof(plaintext))==0);
    printf("hcrypto aes-gcm key state: %s\r\n",ok?"ok":"failed");
    return ok;
}

static bool haes_test_cbc_inplace(void);

static bool haes_xts_key_state(void)
{
    uint8_t key[64],tweak[16],data[32],output[32];
    for(size_t i=0; i<sizeof(key); i++) key[i]=(uint8_t)(i*5+1);
    for(size_t i=0; i<sizeof(tweak); i++) tweak[i]=(uint8_t)(i*3+2);
    for(size_t i=0; i<sizeof(data); i++) data[i]=(uint8_t)(i*7+3);
    bool ok=true;
    haes_xts_context_t zero_ctx;
    memset(&zero_ctx,0,sizeof(zero_ctx));
    memset(output,0xAA,sizeof(output));
    ok=ok && (haes_xts_encrypt_ex(data,output,sizeof(output),&zero_ctx,tweak)==-1);
    for(size_t i=0; i<sizeof(output); i++) ok=ok && (output[i]==0);
    memset(output,0xAA,sizeof(output));
    ok=ok && (haes_xts_decrypt_ex(data,output,sizeof(output),&zero_ctx,tweak)==-1);
    for(size_t i=0; i<sizeof(output); i++) ok=ok && (output[i]==0);

    haes_xts_context_t ctx;
    memset(&ctx,0xAA,sizeof(ctx));
    ok=ok && (haes_xts_set_key(&ctx,key,192)==-1);
    for(size_t i=0; i<sizeof(ctx); i++) ok=ok && (((const uint8_t *)&ctx)[i]==0);
    memset(output,0xAA,sizeof(output));
    ok=ok && (haes_xts_encrypt_ex(data,output,sizeof(output),&ctx,tweak)==-1);
    for(size_t i=0; i<sizeof(output); i++) ok=ok && (output[i]==0);
    memset(&ctx,0xAA,sizeof(ctx));
    ok=ok && (haes_xts_set_key(&ctx,NULL,128)==-1);
    for(size_t i=0; i<sizeof(ctx); i++) ok=ok && (((const uint8_t *)&ctx)[i]==0);
    memset(&ctx,0xAA,sizeof(ctx));
    ok=ok && (haes_xts_set_key(&ctx,key,64)==-1);
    for(size_t i=0; i<sizeof(ctx); i++) ok=ok && (((const uint8_t *)&ctx)[i]==0);

    ok=ok && (haes_xts_set_key(&ctx,key,128)==0);
    memset(output,0xAA,sizeof(output));
    ok=ok && (haes_xts_encrypt_ex(data,output,sizeof(output),&ctx,tweak)==0);
    ok=ok && (haes_xts_set_key(&ctx,key,512)==-1);
    for(size_t i=0; i<sizeof(ctx); i++) ok=ok && (((const uint8_t *)&ctx)[i]==0);
    memset(output,0xAA,sizeof(output));
    ok=ok && (haes_xts_decrypt_ex(data,output,sizeof(output),&ctx,tweak)==-1);
    for(size_t i=0; i<sizeof(output); i++) ok=ok && (output[i]==0);
    ok=ok && (haes_xts_set_key(&ctx,key,128)==0)
         && (haes_xts_encrypt_ex(data,output,sizeof(output),&ctx,tweak)==0)
         && (haes_xts_decrypt_ex(output,output,sizeof(output),&ctx,tweak)==0)
         && (memcmp(output,data,sizeof(data))==0);
    printf("hcrypto aes-xts key state: %s\r\n",ok?"ok":"failed");
    return ok;
}

int haes_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=haes_test_modes();
    ok=haes_test_xts() && ok;
    {
        uint8_t key[16];
        {
            printf("hcrypto aes key(aes%d):",(int)sizeof(key)*8);
            for(size_t i=0; i<sizeof(key); i++)
            {
                key[i]=rand()%0x100;
                printf("%02X",(int)key[i]);
            }
            printf("\r\n");
        }
        uint8_t data[40];
        {
            printf("hcrypto aes data(aes%d):",(int)sizeof(key)*8);
            for(size_t i=0; i<sizeof(data); i++)
            {
                data[i]=rand()%0x100;
                printf("%02X",(int)data[i]);
            }
            printf("\r\n");
        }
        uint8_t data_encrypt[sizeof(data)+HAES_BLOCK_SIZE]= {0};
        {
            haes_key_t aes_key;
            haes_set_encrypt_key(key,sizeof(key)*8,&aes_key);
            uint8_t inv[HAES_BLOCK_SIZE]= {0};
            haes_cbc_encrypt(data,data_encrypt,sizeof(data),&aes_key,inv,true);
        }
        {
            printf("hcrypto aes data(encrypt):");
            for(size_t i=0; i<sizeof(data_encrypt); i++)
            {
                printf("%02X",(int)data_encrypt[i]);
            }
            printf("\r\n");
        }
        uint8_t data_decrypt[sizeof(data)+HAES_BLOCK_SIZE]= {0};
        {
            haes_key_t aes_key;
            haes_set_decrypt_key(key,sizeof(key)*8,&aes_key);
            uint8_t inv[HAES_BLOCK_SIZE]= {0};
            haes_cbc_encrypt(data_encrypt,data_decrypt,sizeof(data),&aes_key,inv,false);
        }
        {
            printf("hcrypto aes data(decrypt):");
            for(size_t i=0; i<sizeof(data_decrypt); i++)
            {
                printf("%02X",(int)data_decrypt[i]);
            }
            printf("\r\n");
        }
        bool same=(memcmp(data,data_decrypt,sizeof(data))==0);
        printf("hcrypto aes%d %s\r\n",(int)sizeof(key)*8,same?"ok":"failed");
        if(!same)
        {
            ok=false;
        }
    }
    {
        uint8_t key[24];
        {
            printf("hcrypto aes key(aes%d):",(int)sizeof(key)*8);
            for(size_t i=0; i<sizeof(key); i++)
            {
                key[i]=rand()%0x100;
                printf("%02X",(int)key[i]);
            }
            printf("\r\n");
        }
        uint8_t data[40];
        {
            printf("hcrypto aes data(aes%d):",(int)sizeof(key)*8);
            for(size_t i=0; i<sizeof(data); i++)
            {
                data[i]=rand()%0x100;
                printf("%02X",(int)data[i]);
            }
            printf("\r\n");
        }
        uint8_t data_encrypt[sizeof(data)+HAES_BLOCK_SIZE]= {0};
        {
            haes_key_t aes_key;
            haes_set_encrypt_key(key,sizeof(key)*8,&aes_key);
            uint8_t inv[HAES_BLOCK_SIZE]= {0};
            haes_cbc_encrypt(data,data_encrypt,sizeof(data),&aes_key,inv,true);
        }
        {
            printf("hcrypto aes data(encrypt):");
            for(size_t i=0; i<sizeof(data_encrypt); i++)
            {
                printf("%02X",(int)data_encrypt[i]);
            }
            printf("\r\n");
        }
        uint8_t data_decrypt[sizeof(data)+HAES_BLOCK_SIZE]= {0};
        {
            haes_key_t aes_key;
            haes_set_decrypt_key(key,sizeof(key)*8,&aes_key);
            uint8_t inv[HAES_BLOCK_SIZE]= {0};
            haes_cbc_encrypt(data_encrypt,data_decrypt,sizeof(data),&aes_key,inv,false);
        }
        {
            printf("hcrypto aes data(decrypt):");
            for(size_t i=0; i<sizeof(data_decrypt); i++)
            {
                printf("%02X",(int)data_decrypt[i]);
            }
            printf("\r\n");
        }
        bool same=(memcmp(data,data_decrypt,sizeof(data))==0);
        printf("hcrypto aes%d %s\r\n",(int)sizeof(key)*8,same?"ok":"failed");
        if(!same)
        {
            ok=false;
        }
    }
    {
        uint8_t key[32];
        {
            printf("hcrypto aes key(aes%d):",(int)sizeof(key)*8);
            for(size_t i=0; i<sizeof(key); i++)
            {
                key[i]=rand()%0x100;
                printf("%02X",(int)key[i]);
            }
            printf("\r\n");
        }
        uint8_t data[40];
        {
            printf("hcrypto aes data(aes%d):",(int)sizeof(key)*8);
            for(size_t i=0; i<sizeof(data); i++)
            {
                data[i]=rand()%0x100;
                printf("%02X",(int)data[i]);
            }
            printf("\r\n");
        }
        uint8_t data_encrypt[sizeof(data)+HAES_BLOCK_SIZE]= {0};
        {
            haes_key_t aes_key;
            haes_set_encrypt_key(key,sizeof(key)*8,&aes_key);
            uint8_t inv[HAES_BLOCK_SIZE]= {0};
            haes_cbc_encrypt(data,data_encrypt,sizeof(data),&aes_key,inv,true);
        }
        {
            printf("hcrypto aes data(encrypt):");
            for(size_t i=0; i<sizeof(data_encrypt); i++)
            {
                printf("%02X",(int)data_encrypt[i]);
            }
            printf("\r\n");
        }
        uint8_t data_decrypt[sizeof(data)+HAES_BLOCK_SIZE]= {0};
        {
            haes_key_t aes_key;
            haes_set_decrypt_key(key,sizeof(key)*8,&aes_key);
            uint8_t inv[HAES_BLOCK_SIZE]= {0};
            haes_cbc_encrypt(data_encrypt,data_decrypt,sizeof(data),&aes_key,inv,false);
        }
        {
            printf("hcrypto aes data(decrypt):");
            for(size_t i=0; i<sizeof(data_decrypt); i++)
            {
                printf("%02X",(int)data_decrypt[i]);
            }
            printf("\r\n");
        }
        bool same=(memcmp(data,data_decrypt,sizeof(data))==0);
        printf("hcrypto aes%d %s\r\n",(int)sizeof(key)*8,same?"ok":"failed");
        if(!same)
        {
            ok=false;
        }
    }

    {
        struct
        {
            const char *key;
            const char *iv;
            const char *aad;
            const char *plaintext;
            const char *ciphertext;
            const char *tag;
            int bits;
        } vectors[]=
        {
            {
                "00000000000000000000000000000000",
                "000000000000000000000000",
                "",
                "",
                "",
                "58e2fccefa7e3061367f1d57a4e7455a",
                128
            },
            {
                "00000000000000000000000000000000",
                "000000000000000000000000",
                "",
                "00000000000000000000000000000000",
                "0388dace60b6a392f328c2b971b2fe78",
                "ab6e47d42cec13bdf53a67b21257bddf",
                128
            },
            {
                "feffe9928665731c6d6a8f9467308308",
                "cafebabefacedbaddecaf888",
                "feedfacedeadbeeffeedfacedeadbeefabaddad2",
                "d9313225f88406e5a55909c5aff5269a86a7a9531534f7da2e4c303d8a318a721c3c0c95956809532fcf0e2449a6b525b16aedf5aa0de657ba637b39",
                "42831ec2217774244b7221b784d0d49ce3aa212f2c02a4e035c17e2329aca12e21d514b25466931c7d8f6a5aac84aa051ba30b396a0aac973d58e091",
                "5bc94fbc3221a5db94fae95ae7121a47",
                128
            },
            {
                "feffe9928665731c6d6a8f9467308308feffe9928665731c6d6a8f9467308308",
                "cafebabefacedbaddecaf888",
                "feedfacedeadbeeffeedfacedeadbeefabaddad2",
                "d9313225f88406e5a55909c5aff5269a86a7a9531534f7da2e4c303d8a318a721c3c0c95956809532fcf0e2449a6b525b16aedf5aa0de657ba637b39",
                "522dc1f099567d07f47f37a32a84427d643a8cdcbfe5c0c97598a2bd2555d1aa8cb08e48590dbb3da7b08b1056828838c5f61e6393ba7a0abcc9f662",
                "76fc6ece0f4e1768cddf8853bb2d551b",
                256
            },
            {
                "feffe9928665731c6d6a8f9467308308",
                "cafebabefacedbad",
                "feedfacedeadbeeffeedfacedeadbeefabaddad2",
                "d9313225f88406e5a55909c5aff5269a86a7a9531534f7da2e4c303d8a318a721c3c0c95956809532fcf0e2449a6b525b16aedf5aa0de657ba637b39",
                "61353b4c2806934a777ff51fa22a4755699b2a714fcdc6f83766e5f97b6c742373806900e49f24b22b097544d4896b424989b5e1ebac0f07c23f4598",
                "3612d2e79e3b0785561be14aaca2fccb",
                128
            },
            {
                "feffe9928665731c6d6a8f9467308308",
                "9313225df88406e555909c5aff5269aa6a7a9538534f7da1e4c303d2a318a728c3c0c95156809539fcf0e2429a6b525416aedbf5a0de6a57a637b39b",
                "feedfacedeadbeeffeedfacedeadbeefabaddad2",
                "d9313225f88406e5a55909c5aff5269a86a7a9531534f7da2e4c303d8a318a721c3c0c95956809532fcf0e2449a6b525b16aedf5aa0de657ba637b39",
                "8ce24998625615b603a033aca13fb894be9112a5c3a211a8ba262a3cca7e2ca701e4a9a4fba43c90ccdcb281d48c7c6fd62875d2aca417034c34aee5",
                "619cc5aefffe0bfa462af43c1699d050",
                128
            },
            {
                "1672c3537afa82004c6b8a46f6f0d026",
                "05",
                "",
                "",
                "",
                "8e2ad721f9455f74d8b53d3141f27e8e",
                128
            },
            {
                "feffe9928665731c6d6a8f9467308308feffe9928665731c",
                "cafebabefacedbad",
                "feedfacedeadbeeffeedfacedeadbeefabaddad2",
                "d9313225f88406e5a55909c5aff5269a86a7a9531534f7da2e4c303d8a318a721c3c0c95956809532fcf0e2449a6b525b16aedf5aa0de657ba637b39",
                "0f10f599ae14a154ed24b36e25324db8c566632ef2bbb34f8347280fc4507057fddc29df9a471f75c66541d4d4dad1c9e93a19a58e8b473fa0f062f7",
                "65dcc57fcf623a24094fcca40d3533f8",
                192
            },
            {
                "feffe9928665731c6d6a8f9467308308feffe9928665731c",
                "9313225df88406e555909c5aff5269aa6a7a9538534f7da1e4c303d2a318a728c3c0c95156809539fcf0e2429a6b525416aedbf5a0de6a57a637b39b",
                "feedfacedeadbeeffeedfacedeadbeefabaddad2",
                "d9313225f88406e5a55909c5aff5269a86a7a9531534f7da2e4c303d8a318a721c3c0c95956809532fcf0e2449a6b525b16aedf5aa0de657ba637b39",
                "d27e88681ce3243c4830165a8fdcf9ff1de9a1d8e6b447ef6ef7b79828666e4581e79012af34ddd9e2f037589b292db3e67c036745fa22e7e9b7373b",
                "dcf566ff291c25bbb8568fc3d376a6d9",
                192
            },
            {
                "d49dfb35287db0b4bce518412c4e84229a9bf8461e11e8a9",
                "0b",
                "",
                "",
                "",
                "b1ecd3e6f27346c47e7fff898a418a0f",
                192
            },
            {
                "feffe9928665731c6d6a8f9467308308feffe9928665731c6d6a8f9467308308",
                "cafebabefacedbad",
                "feedfacedeadbeeffeedfacedeadbeefabaddad2",
                "d9313225f88406e5a55909c5aff5269a86a7a9531534f7da2e4c303d8a318a721c3c0c95956809532fcf0e2449a6b525b16aedf5aa0de657ba637b39",
                "c3762df1ca787d32ae47c13bf19844cbaf1ae14d0b976afac52ff7d79bba9de0feb582d33934a4f0954cc2363bc73f7862ac430e64abe499f47c9b1f",
                "3a337dbf46a792c45e454913fe2ea8f2",
                256
            },
            {
                "feffe9928665731c6d6a8f9467308308feffe9928665731c6d6a8f9467308308",
                "9313225df88406e555909c5aff5269aa6a7a9538534f7da1e4c303d2a318a728c3c0c95156809539fcf0e2429a6b525416aedbf5a0de6a57a637b39b",
                "feedfacedeadbeeffeedfacedeadbeefabaddad2",
                "d9313225f88406e5a55909c5aff5269a86a7a9531534f7da2e4c303d8a318a721c3c0c95956809532fcf0e2449a6b525b16aedf5aa0de657ba637b39",
                "5a8def2f0c9e53f1f75d7853659e2a20eeb2b22aafde6419a058ab4f6f746bf40fc0c3b780f244452da3ebf1c5d82cdea2418997200ef82e44ae7e3f",
                "a44a8266ee1c8eb0c8b5d4cf5ae9f19a",
                256
            },
            {
                "a70f2f3c96b952b2d177fce5d5edac7c939259ebd3ff7354df3d86100f0be5ac",
                "69",
                "",
                "",
                "",
                "2d484f834a313bf3f9a25f0a7604a869",
                256
            }
        };
        bool gcm_ok=true;
        for(size_t i=0; i<(sizeof(vectors)/sizeof(vectors[0])); i++)
        {
            uint8_t key[32];
            uint8_t iv[80];
            uint8_t aad[32];
            uint8_t plaintext[80];
            uint8_t ciphertext[80];
            uint8_t expected_tag[16];
            uint8_t computed_tag[16];
            uint8_t output[80];
            size_t key_length=(size_t)vectors[i].bits/8;
            size_t iv_length=strlen(vectors[i].iv)/2;
            size_t aad_length=strlen(vectors[i].aad)/2;
            size_t plaintext_length=strlen(vectors[i].plaintext)/2;
            size_t ciphertext_length=strlen(vectors[i].ciphertext)/2;
            gcm_ok=gcm_ok && haes_test_hex(vectors[i].key,key,key_length);
            gcm_ok=gcm_ok && haes_test_hex(vectors[i].iv,iv,iv_length);
            gcm_ok=gcm_ok && haes_test_hex(vectors[i].aad,aad,aad_length);
            gcm_ok=gcm_ok && haes_test_hex(vectors[i].plaintext,plaintext,plaintext_length);
            gcm_ok=gcm_ok && haes_test_hex(vectors[i].ciphertext,ciphertext,ciphertext_length);
            gcm_ok=gcm_ok && haes_test_hex(vectors[i].tag,expected_tag,sizeof(expected_tag));
            haes_gcm_context_t context;
            gcm_ok=gcm_ok && (haes_gcm_set_key(&context,key,vectors[i].bits)==0);
            memset(output,0,sizeof(output));
            gcm_ok=gcm_ok && haes_gcm_encrypt(&context,iv,iv_length,aad,aad_length,plaintext,plaintext_length,output,computed_tag);
            gcm_ok=gcm_ok && (memcmp(output,ciphertext,ciphertext_length)==0);
            gcm_ok=gcm_ok && (memcmp(computed_tag,expected_tag,sizeof(expected_tag))==0);
            memset(output,0,sizeof(output));
            gcm_ok=gcm_ok && haes_gcm_decrypt(&context,iv,iv_length,aad,aad_length,ciphertext,ciphertext_length,expected_tag,output);
            gcm_ok=gcm_ok && (memcmp(output,plaintext,plaintext_length)==0);
        }
        printf("hcrypto aes-gcm %s\r\n",gcm_ok?"ok":"failed");
        if(!gcm_ok)
        {
            ok=false;
        }
    }

    ok=(ok && haes_gcm_key_state());
    ok=(ok && haes_xts_key_state());
    ok=(ok && haes_test_cbc_inplace());

    return ok?0:1;

}

static bool haes_test_cbc_inplace(void)
{
    static const size_t lengths[]= {64,40};
    uint8_t key[16];
    uint8_t iv[16];
    uint8_t plain[64];
    uint8_t cipher[64];
    uint8_t cipher_ip[64];
    uint8_t decrypted[64];
    uint8_t decrypted_ip[64];
    uint8_t iv_ref[16];
    uint8_t iv_ip[16];
    haes_key_t encrypt_key;
    haes_key_t decrypt_key;
    bool ok=true;
    for(size_t i=0; i<sizeof(key); i++)
    {
        key[i]=(uint8_t)(0x70+i);
    }
    for(size_t i=0; i<sizeof(iv); i++)
    {
        iv[i]=(uint8_t)(0x30+i);
    }
    for(size_t i=0; i<sizeof(plain); i++)
    {
        plain[i]=(uint8_t)(i*0x1d+0x51);
    }
    ok=ok && (haes_set_encrypt_key(key,128,&encrypt_key)==0)
       && (haes_set_decrypt_key(key,128,&decrypt_key)==0);
    for(size_t v=0; v<(sizeof(lengths)/sizeof(lengths[0])); v++)
    {
        size_t length=lengths[v];
        size_t aligned_length=((length+HAES_BLOCK_SIZE-1)/HAES_BLOCK_SIZE)*HAES_BLOCK_SIZE;
        memset(cipher,0,sizeof(cipher));
        memset(cipher_ip,0,sizeof(cipher_ip));
        memset(decrypted,0,sizeof(decrypted));
        memset(decrypted_ip,0,sizeof(decrypted_ip));
        memcpy(iv_ref,iv,sizeof(iv));
        memcpy(iv_ip,iv,sizeof(iv));
        haes_cbc_encrypt(plain,cipher,length,&encrypt_key,iv_ref,true);
        memcpy(cipher_ip,plain,aligned_length);
        haes_cbc_encrypt(cipher_ip,cipher_ip,length,&encrypt_key,iv_ip,true);
        ok=ok && (memcmp(cipher,cipher_ip,sizeof(cipher))==0)
           && (memcmp(iv_ref,iv_ip,sizeof(iv))==0);
        memcpy(iv_ref,iv,sizeof(iv));
        memcpy(iv_ip,iv,sizeof(iv));
        haes_cbc_encrypt(cipher,decrypted,length,&decrypt_key,iv_ref,false);
        memcpy(decrypted_ip,cipher,aligned_length);
        haes_cbc_encrypt(decrypted_ip,decrypted_ip,length,&decrypt_key,iv_ip,false);
        ok=ok && (memcmp(decrypted,decrypted_ip,length)==0)
           && (memcmp(decrypted,plain,length)==0)
           && (memcmp(decrypted_ip,plain,length)==0)
           && (memcmp(iv_ref,iv_ip,sizeof(iv))==0);
    }
    printf("hcrypto aes cbc in-place: %s\r\n",ok?"ok":"failed");
    return ok;
}

int main(int argc,const char *argv[])
{
    return haes_test(argc,argv);
}
