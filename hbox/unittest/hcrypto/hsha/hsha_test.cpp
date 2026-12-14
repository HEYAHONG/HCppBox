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

static bool hsha_test_hex(const char *hex,uint8_t *value,size_t value_length)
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
 * NULL输入校验：ilen==0时允许input为NULL并返回0；
 * ilen>0且input为NULL时返回-1，且不改变上下文。
 */
static bool hsha_test_null_input(void)
{
    uint8_t one=1;
    bool ok=true;
    {
        hsha1_context_t ctx= {};
        hsha1_sha_t out= {0};
        ok=(ok && (hsha1_starts(&ctx)==0));
        ok=(ok && (hsha1_update(&ctx,NULL,1)!=0));
        ok=(ok && (hsha1_update(&ctx,NULL,0)==0));
        ok=(ok && (hsha1_update(&ctx,&one,1)==0));
        ok=(ok && (hsha1_finish(&ctx,out)==0));
    }
    {
        hsha2_sha224_context_t ctx= {};
        hsha2_sha224_t out= {0};
        ok=(ok && (hsha2_sha224_starts(&ctx)==0));
        ok=(ok && (hsha2_sha224_update(&ctx,NULL,1)!=0));
        ok=(ok && (hsha2_sha224_update(&ctx,NULL,0)==0));
        ok=(ok && (hsha2_sha224_update(&ctx,&one,1)==0));
        ok=(ok && (hsha2_sha224_finish(&ctx,out)==0));
    }
    {
        hsha2_sha256_context_t ctx= {};
        hsha2_sha256_t out= {0};
        ok=(ok && (hsha2_sha256_starts(&ctx)==0));
        ok=(ok && (hsha2_sha256_update(&ctx,NULL,1)!=0));
        ok=(ok && (hsha2_sha256_update(&ctx,NULL,0)==0));
        ok=(ok && (hsha2_sha256_update(&ctx,&one,1)==0));
        ok=(ok && (hsha2_sha256_finish(&ctx,out)==0));
    }
    {
        hsha2_sha256_192_context_t ctx= {};
        hsha2_sha256_192_t out= {0};
        ok=(ok && (hsha2_sha256_192_starts(&ctx)==0));
        ok=(ok && (hsha2_sha256_192_update(&ctx,NULL,1)!=0));
        ok=(ok && (hsha2_sha256_192_update(&ctx,NULL,0)==0));
        ok=(ok && (hsha2_sha256_192_update(&ctx,&one,1)==0));
        ok=(ok && (hsha2_sha256_192_finish(&ctx,out)==0));
    }
    {
        hsha2_sha384_context_t ctx= {};
        hsha2_sha384_t out= {0};
        ok=(ok && (hsha2_sha384_starts(&ctx)==0));
        ok=(ok && (hsha2_sha384_update(&ctx,NULL,1)!=0));
        ok=(ok && (hsha2_sha384_update(&ctx,NULL,0)==0));
        ok=(ok && (hsha2_sha384_update(&ctx,&one,1)==0));
        ok=(ok && (hsha2_sha384_finish(&ctx,out)==0));
    }
    {
        hsha2_sha512_context_t ctx= {};
        hsha2_sha512_t out= {0};
        ok=(ok && (hsha2_sha512_starts(&ctx)==0));
        ok=(ok && (hsha2_sha512_update(&ctx,NULL,1)!=0));
        ok=(ok && (hsha2_sha512_update(&ctx,NULL,0)==0));
        ok=(ok && (hsha2_sha512_update(&ctx,&one,1)==0));
        ok=(ok && (hsha2_sha512_finish(&ctx,out)==0));
    }
    {
        hsha2_sha512_224_context_t ctx= {};
        hsha2_sha512_224_t out= {0};
        ok=(ok && (hsha2_sha512_224_starts(&ctx)==0));
        ok=(ok && (hsha2_sha512_224_update(&ctx,NULL,1)!=0));
        ok=(ok && (hsha2_sha512_224_update(&ctx,NULL,0)==0));
        ok=(ok && (hsha2_sha512_224_update(&ctx,&one,1)==0));
        ok=(ok && (hsha2_sha512_224_finish(&ctx,out)==0));
    }
    {
        hsha2_sha512_256_context_t ctx= {};
        hsha2_sha512_256_t out= {0};
        ok=(ok && (hsha2_sha512_256_starts(&ctx)==0));
        ok=(ok && (hsha2_sha512_256_update(&ctx,NULL,1)!=0));
        ok=(ok && (hsha2_sha512_256_update(&ctx,NULL,0)==0));
        ok=(ok && (hsha2_sha512_256_update(&ctx,&one,1)==0));
        ok=(ok && (hsha2_sha512_256_finish(&ctx,out)==0));
    }
    {
        hsha3_sha224_context_t ctx= {};
        hsha3_sha224_t out= {0};
        ok=(ok && (hsha3_sha224_starts(&ctx)==0));
        ok=(ok && (hsha3_sha224_update(&ctx,NULL,1)!=0));
        ok=(ok && (hsha3_sha224_update(&ctx,NULL,0)==0));
        ok=(ok && (hsha3_sha224_update(&ctx,&one,1)==0));
        ok=(ok && (hsha3_sha224_finish(&ctx,out)==0));
    }
    {
        hsha3_sha256_context_t ctx= {};
        hsha3_sha256_t out= {0};
        ok=(ok && (hsha3_sha256_starts(&ctx)==0));
        ok=(ok && (hsha3_sha256_update(&ctx,NULL,1)!=0));
        ok=(ok && (hsha3_sha256_update(&ctx,NULL,0)==0));
        ok=(ok && (hsha3_sha256_update(&ctx,&one,1)==0));
        ok=(ok && (hsha3_sha256_finish(&ctx,out)==0));
    }
    {
        hsha3_sha384_context_t ctx= {};
        hsha3_sha384_t out= {0};
        ok=(ok && (hsha3_sha384_starts(&ctx)==0));
        ok=(ok && (hsha3_sha384_update(&ctx,NULL,1)!=0));
        ok=(ok && (hsha3_sha384_update(&ctx,NULL,0)==0));
        ok=(ok && (hsha3_sha384_update(&ctx,&one,1)==0));
        ok=(ok && (hsha3_sha384_finish(&ctx,out)==0));
    }
    {
        hsha3_sha512_context_t ctx= {};
        hsha3_sha512_t out= {0};
        ok=(ok && (hsha3_sha512_starts(&ctx)==0));
        ok=(ok && (hsha3_sha512_update(&ctx,NULL,1)!=0));
        ok=(ok && (hsha3_sha512_update(&ctx,NULL,0)==0));
        ok=(ok && (hsha3_sha512_update(&ctx,&one,1)==0));
        ok=(ok && (hsha3_sha512_finish(&ctx,out)==0));
    }
    {
        hsha3_shake128_context_t ctx= {};
        hsha3_shake128_t out= {0};
        ok=(ok && (hsha3_shake128_starts(&ctx)==0));
        ok=(ok && (hsha3_shake128_update(&ctx,NULL,1)!=0));
        ok=(ok && (hsha3_shake128_update(&ctx,NULL,0)==0));
        ok=(ok && (hsha3_shake128_update(&ctx,&one,1)==0));
        ok=(ok && (hsha3_shake128_finish(&ctx,out,sizeof(out))==0));
    }
    {
        hsha3_shake256_context_t ctx= {};
        hsha3_shake256_t out= {0};
        ok=(ok && (hsha3_shake256_starts(&ctx)==0));
        ok=(ok && (hsha3_shake256_update(&ctx,NULL,1)!=0));
        ok=(ok && (hsha3_shake256_update(&ctx,NULL,0)==0));
        ok=(ok && (hsha3_shake256_update(&ctx,&one,1)==0));
        ok=(ok && (hsha3_shake256_finish(&ctx,out,sizeof(out))==0));
    }
    printf("hcrypto sha null input: %s\r\n",ok?"ok":"failed");
    return ok;
}

/*
 * 长度计数器进位:直接构造上下文将total设为接近回绕值,再用小缓冲update,
 * 验证低位回绕时高位正确进位以及64位长度高位保持不变。
 * 单次传入超过4GiB的长度需要实际读取该长度数据,此处不做伪造。
 */
static bool hsha_test_total_carry(void)
{
    uint8_t data[32];
    memset(data,0xA5,sizeof(data));
    bool ok=true;
    {
        hsha1_context_t ctx= {};
        ok=(ok && (hsha1_starts(&ctx)==0));
        ctx.total[0]=0xFFFFFFF0u;
        ctx.total[1]=1;
        ok=(ok && (hsha1_update(&ctx,data,sizeof(data))==0));
        ok=(ok && (ctx.total[0]==0x10u) && (ctx.total[1]==2u));
    }
    {
        hsha2_sha224_context_t ctx= {};
        ok=(ok && (hsha2_sha224_starts(&ctx)==0));
        ctx.total[0]=0xFFFFFFF0u;
        ctx.total[1]=1;
        ok=(ok && (hsha2_sha224_update(&ctx,data,sizeof(data))==0));
        ok=(ok && (ctx.total[0]==0x10u) && (ctx.total[1]==2u));
    }
    {
        hsha2_sha256_context_t ctx= {};
        ok=(ok && (hsha2_sha256_starts(&ctx)==0));
        ctx.total[0]=0xFFFFFFF0u;
        ctx.total[1]=1;
        ok=(ok && (hsha2_sha256_update(&ctx,data,sizeof(data))==0));
        ok=(ok && (ctx.total[0]==0x10u) && (ctx.total[1]==2u));
    }
    {
        hsha2_sha384_context_t ctx= {};
        ok=(ok && (hsha2_sha384_starts(&ctx)==0));
        ctx.total[0]=UINT64_MAX-0x0Fu;
        ctx.total[1]=7;
        ok=(ok && (hsha2_sha384_update(&ctx,data,sizeof(data))==0));
        ok=(ok && (ctx.total[0]==0x10ull) && (ctx.total[1]==8ull));
        ctx.total[0]=0x123456789ABCDEF0ull;
        ctx.total[1]=0xABCDEFull;
        ok=(ok && (hsha2_sha384_update(&ctx,data,sizeof(data))==0));
        ok=(ok && (ctx.total[0]==0x123456789ABCDF10ull) && (ctx.total[1]==0xABCDEFull));
    }
    {
        hsha2_sha512_context_t ctx= {};
        ok=(ok && (hsha2_sha512_starts(&ctx)==0));
        ctx.total[0]=UINT64_MAX-0x0Fu;
        ctx.total[1]=7;
        ok=(ok && (hsha2_sha512_update(&ctx,data,sizeof(data))==0));
        ok=(ok && (ctx.total[0]==0x10ull) && (ctx.total[1]==8ull));
        ctx.total[0]=0x123456789ABCDEF0ull;
        ctx.total[1]=0xABCDEFull;
        ok=(ok && (hsha2_sha512_update(&ctx,data,sizeof(data))==0));
        ok=(ok && (ctx.total[0]==0x123456789ABCDF10ull) && (ctx.total[1]==0xABCDEFull));
    }
    printf("hcrypto sha total carry: %s\r\n",ok?"ok":"failed");
    return ok;
}

int hsha_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;
    {
        uint8_t sha1_test_buf[3][1024] =
        {
            { "abc" },
            { "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq" },
            { "" } //不在此存储，单独写1000个a
        };
        static size_t sha1_test_buflen[sizeof(sha1_test_buf)/sizeof(sha1_test_buf[0])] =
        {
            3, 56, 1000
        };
        {
            for(size_t i=0; i<sha1_test_buflen[2]; i++)
            {
                sha1_test_buf[2][i]='a';
            }
        }
        const uint8_t sha1_test_sum[sizeof(sha1_test_buf)/sizeof(sha1_test_buf[0])][20] =
        {
            {
                0xA9, 0x99, 0x3E, 0x36, 0x47, 0x06, 0x81, 0x6A, 0xBA, 0x3E,0x25, 0x71, 0x78, 0x50, 0xC2, 0x6C, 0x9C, 0xD0, 0xD8, 0x9D
            },
            {
                0x84, 0x98, 0x3E, 0x44, 0x1C, 0x3B, 0xD2, 0x6E, 0xBA, 0xAE,0x4A, 0xA1, 0xF9, 0x51, 0x29, 0xE5, 0xE5, 0x46, 0x70, 0xF1
            },
            {
                0x34, 0xAA, 0x97, 0x3C, 0xD4, 0xC4, 0xDA, 0xA4, 0xF6, 0x1E,0xEB, 0x2B, 0xDB, 0xAD, 0x27, 0x31, 0x65, 0x34, 0x01, 0x6F
            }
        };

        for(size_t i=0; i<(sizeof(sha1_test_buf)/sizeof(sha1_test_buf[0])); i++)
        {
            if(i<2)
            {
                hsha1_sha_t sha1= {0};
                hsha1_sha(sha1_test_buf[i],sha1_test_buflen[i],sha1);
                printf("hcrypto sha1:data=%s\r\n",(char *)sha1_test_buf[i]);
                printf("hcrypto sha1:");
                for(size_t i=0; i<sizeof(sha1); i++)
                {
                    printf("%02X",sha1[i]);
                }
                bool same=(memcmp(sha1,sha1_test_sum[i],sizeof(sha1))==0);
                printf("\t%s\r\n",same?"ok":"failed");
                if(!same)
                {
                    ok=false;
                }
            }
            else
            {
                hsha1_context_t ctx= {};
                hsha1_sha_t sha1= {0};
                hsha1_starts(&ctx);
                for(size_t i=0; i<1000; i++)
                {
                    hsha1_update(&ctx,sha1_test_buf[2],sha1_test_buflen[2]);
                }
                hsha1_finish(&ctx,sha1);
                printf("hcrypto sha1:data (1000000 * 'a')\r\n");
                printf("hcrypto sha1:");
                for(size_t i=0; i<sizeof(sha1); i++)
                {
                    printf("%02X",sha1[i]);
                }
                bool same=(memcmp(sha1,sha1_test_sum[i],sizeof(sha1))==0);
                printf("\t%s\r\n",same?"ok":"failed");
                if(!same)
                {
                    ok=false;
                }
            }
        }

        const hsha2_sha224_t sha224_test_sum[] =
        {
            {
                0x23, 0x09, 0x7D, 0x22, 0x34, 0x05, 0xD8, 0x22,0x86, 0x42, 0xA4, 0x77, 0xBD, 0xA2, 0x55, 0xB3, 0x2A, 0xAD, 0xBC, 0xE4, 0xBD, 0xA0, 0xB3, 0xF7, 0xE3, 0x6C, 0x9D, 0xA7
            },
            {
                0x75, 0x38, 0x8B, 0x16, 0x51, 0x27, 0x76, 0xCC,0x5D, 0xBA, 0x5D, 0xA1, 0xFD, 0x89, 0x01, 0x50, 0xB0, 0xC6, 0x45, 0x5C, 0xB4, 0xF5, 0x8B, 0x19,0x52, 0x52, 0x25, 0x25
            },
            {
                0x20, 0x79, 0x46, 0x55, 0x98, 0x0C, 0x91, 0xD8,0xBB, 0xB4, 0xC1, 0xEA, 0x97, 0x61, 0x8A, 0x4B, 0xF0, 0x3F, 0x42, 0x58, 0x19, 0x48, 0xB2, 0xEE, 0x4E, 0xE7, 0xAD, 0x67
            }
        };
        for(size_t i=0; i<(sizeof(sha1_test_buf)/sizeof(sha1_test_buf[0])); i++)
        {
            if(i<2)
            {
                hsha2_sha224_t sha2= {0};
                hsha2_sha224(sha1_test_buf[i],sha1_test_buflen[i],sha2);
                printf("hcrypto sha2 sha224:data=%s\r\n",(char *)sha1_test_buf[i]);
                printf("hcrypto sha2 sha224:");
                for(size_t i=0; i<sizeof(sha2); i++)
                {
                    printf("%02X",sha2[i]);
                }
                bool same=(memcmp(sha2,sha224_test_sum[i],sizeof(sha2))==0);
                printf("\t%s\r\n",same?"ok":"failed");
                if(!same)
                {
                    ok=false;
                }
            }
            else
            {
                hsha2_sha224_context_t ctx= {};
                hsha2_sha224_t sha2= {0};
                hsha2_sha224_starts(&ctx);
                for(size_t i=0; i<1000; i++)
                {
                    hsha2_sha224_update(&ctx,sha1_test_buf[2],sha1_test_buflen[2]);
                }
                hsha2_sha224_finish(&ctx,sha2);
                printf("hcrypto sha2 sha224:data (1000000 * 'a')\r\n");
                printf("hcrypto sha2 sha224:");
                for(size_t i=0; i<sizeof(sha2); i++)
                {
                    printf("%02X",sha2[i]);
                }
                bool same=(memcmp(sha2,sha224_test_sum[i],sizeof(sha2))==0);
                printf("\t%s\r\n",same?"ok":"failed");
                if(!same)
                {
                    ok=false;
                }
            }
        }

        const hsha2_sha256_t sha256_test_sum[] =
        {
            {
                0xBA, 0x78, 0x16, 0xBF, 0x8F, 0x01, 0xCF, 0xEA, 0x41, 0x41, 0x40, 0xDE, 0x5D, 0xAE, 0x22, 0x23, 0xB0, 0x03, 0x61, 0xA3, 0x96, 0x17, 0x7A, 0x9C, 0xB4, 0x10, 0xFF, 0x61, 0xF2, 0x00, 0x15, 0xAD
            },
            {
                0x24, 0x8D, 0x6A, 0x61, 0xD2, 0x06, 0x38, 0xB8, 0xE5, 0xC0, 0x26, 0x93, 0x0C, 0x3E, 0x60, 0x39, 0xA3, 0x3C, 0xE4, 0x59, 0x64, 0xFF, 0x21, 0x67, 0xF6, 0xEC, 0xED, 0xD4, 0x19, 0xDB, 0x06, 0xC1
            },
            {
                0xCD, 0xC7, 0x6E, 0x5C, 0x99, 0x14, 0xFB, 0x92, 0x81, 0xA1, 0xC7, 0xE2, 0x84, 0xD7, 0x3E, 0x67, 0xF1, 0x80, 0x9A, 0x48, 0xA4, 0x97, 0x20, 0x0E, 0x04, 0x6D, 0x39, 0xCC, 0xC7, 0x11, 0x2C, 0xD0
            }
        };

        for(size_t i=0; i<(sizeof(sha1_test_buf)/sizeof(sha1_test_buf[0])); i++)
        {
            if(i<2)
            {
                hsha2_sha256_t sha2= {0};
                hsha2_sha256(sha1_test_buf[i],sha1_test_buflen[i],sha2);
                printf("hcrypto sha2 sha256:data=%s\r\n",(char *)sha1_test_buf[i]);
                printf("hcrypto sha2 sha256:");
                for(size_t i=0; i<sizeof(sha2); i++)
                {
                    printf("%02X",sha2[i]);
                }
                bool same=(memcmp(sha2,sha256_test_sum[i],sizeof(sha2))==0);
                printf("\t%s\r\n",same?"ok":"failed");
                if(!same)
                {
                    ok=false;
                }
            }
            else
            {
                hsha2_sha256_context_t ctx= {};
                hsha2_sha256_t sha2= {0};
                hsha2_sha256_starts(&ctx);
                for(size_t i=0; i<1000; i++)
                {
                    hsha2_sha256_update(&ctx,sha1_test_buf[2],sha1_test_buflen[2]);
                }
                hsha2_sha256_finish(&ctx,sha2);
                printf("hcrypto sha2 sha256:data (1000000 * 'a')\r\n");
                printf("hcrypto sha2 sha256:");
                for(size_t i=0; i<sizeof(sha2); i++)
                {
                    printf("%02X",sha2[i]);
                }
                bool same=(memcmp(sha2,sha256_test_sum[i],sizeof(sha2))==0);
                printf("\t%s\r\n",same?"ok":"failed");
                if(!same)
                {
                    ok=false;
                }
            }
        }

        const hsha2_sha384_t sha384_test_sum[] =
        {
            {
                0xCB, 0x00, 0x75, 0x3F, 0x45, 0xA3, 0x5E, 0x8B,
                0xB5, 0xA0, 0x3D, 0x69, 0x9A, 0xC6, 0x50, 0x07,
                0x27, 0x2C, 0x32, 0xAB, 0x0E, 0xDE, 0xD1, 0x63,
                0x1A, 0x8B, 0x60, 0x5A, 0x43, 0xFF, 0x5B, 0xED,
                0x80, 0x86, 0x07, 0x2B, 0xA1, 0xE7, 0xCC, 0x23,
                0x58, 0xBA, 0xEC, 0xA1, 0x34, 0xC8, 0x25, 0xA7
            },
            {
                0x09, 0x33, 0x0C, 0x33, 0xF7, 0x11, 0x47, 0xE8,
                0x3D, 0x19, 0x2F, 0xC7, 0x82, 0xCD, 0x1B, 0x47,
                0x53, 0x11, 0x1B, 0x17, 0x3B, 0x3B, 0x05, 0xD2,
                0x2F, 0xA0, 0x80, 0x86, 0xE3, 0xB0, 0xF7, 0x12,
                0xFC, 0xC7, 0xC7, 0x1A, 0x55, 0x7E, 0x2D, 0xB9,
                0x66, 0xC3, 0xE9, 0xFA, 0x91, 0x74, 0x60, 0x39
            },
            {
                0x9D, 0x0E, 0x18, 0x09, 0x71, 0x64, 0x74, 0xCB,
                0x08, 0x6E, 0x83, 0x4E, 0x31, 0x0A, 0x4A, 0x1C,
                0xED, 0x14, 0x9E, 0x9C, 0x00, 0xF2, 0x48, 0x52,
                0x79, 0x72, 0xCE, 0xC5, 0x70, 0x4C, 0x2A, 0x5B,
                0x07, 0xB8, 0xB3, 0xDC, 0x38, 0xEC, 0xC4, 0xEB,
                0xAE, 0x97, 0xDD, 0xD8, 0x7F, 0x3D, 0x89, 0x85
            }
        };

        //替换test_buf第2条内部的数据
        strcpy((char *)sha1_test_buf[1],"abcdefghbcdefghicdefghijdefghijkefghijklfghijklmghijklmnhijklmnoijklmnopjklmnopqklmnopqrlmnopqrsmnopqrstnopqrstu");
        sha1_test_buflen[1]=112;

        for(size_t i=0; i<(sizeof(sha1_test_buf)/sizeof(sha1_test_buf[0])); i++)
        {
            if(i<2)
            {
                hsha2_sha384_t sha2= {0};
                hsha2_sha384(sha1_test_buf[i],sha1_test_buflen[i],sha2);
                printf("hcrypto sha2 sha384:data=%s\r\n",(char *)sha1_test_buf[i]);
                printf("hcrypto sha2 sha384:");
                for(size_t i=0; i<sizeof(sha2); i++)
                {
                    printf("%02X",sha2[i]);
                }
                bool same=(memcmp(sha2,sha384_test_sum[i],sizeof(sha2))==0);
                printf("\t%s\r\n",same?"ok":"failed");
                if(!same)
                {
                    ok=false;
                }
            }
            else
            {
                hsha2_sha384_context_t ctx= {};
                hsha2_sha384_t sha2= {0};
                hsha2_sha384_starts(&ctx);
                for(size_t i=0; i<1000; i++)
                {
                    hsha2_sha384_update(&ctx,sha1_test_buf[2],sha1_test_buflen[2]);
                }
                hsha2_sha384_finish(&ctx,sha2);
                printf("hcrypto sha2 sha384:data (1000000 * 'a')\r\n");
                printf("hcrypto sha2 sha384:");
                for(size_t i=0; i<sizeof(sha2); i++)
                {
                    printf("%02X",sha2[i]);
                }
                bool same=(memcmp(sha2,sha384_test_sum[i],sizeof(sha2))==0);
                printf("\t%s\r\n",same?"ok":"failed");
                if(!same)
                {
                    ok=false;
                }
            }
        }

        const hsha2_sha512_t sha512_test_sum[] =
        {
            {
                0xDD, 0xAF, 0x35, 0xA1, 0x93, 0x61, 0x7A, 0xBA,
                0xCC, 0x41, 0x73, 0x49, 0xAE, 0x20, 0x41, 0x31,
                0x12, 0xE6, 0xFA, 0x4E, 0x89, 0xA9, 0x7E, 0xA2,
                0x0A, 0x9E, 0xEE, 0xE6, 0x4B, 0x55, 0xD3, 0x9A,
                0x21, 0x92, 0x99, 0x2A, 0x27, 0x4F, 0xC1, 0xA8,
                0x36, 0xBA, 0x3C, 0x23, 0xA3, 0xFE, 0xEB, 0xBD,
                0x45, 0x4D, 0x44, 0x23, 0x64, 0x3C, 0xE8, 0x0E,
                0x2A, 0x9A, 0xC9, 0x4F, 0xA5, 0x4C, 0xA4, 0x9F
            },
            {
                0x8E, 0x95, 0x9B, 0x75, 0xDA, 0xE3, 0x13, 0xDA,
                0x8C, 0xF4, 0xF7, 0x28, 0x14, 0xFC, 0x14, 0x3F,
                0x8F, 0x77, 0x79, 0xC6, 0xEB, 0x9F, 0x7F, 0xA1,
                0x72, 0x99, 0xAE, 0xAD, 0xB6, 0x88, 0x90, 0x18,
                0x50, 0x1D, 0x28, 0x9E, 0x49, 0x00, 0xF7, 0xE4,
                0x33, 0x1B, 0x99, 0xDE, 0xC4, 0xB5, 0x43, 0x3A,
                0xC7, 0xD3, 0x29, 0xEE, 0xB6, 0xDD, 0x26, 0x54,
                0x5E, 0x96, 0xE5, 0x5B, 0x87, 0x4B, 0xE9, 0x09
            },
            {
                0xE7, 0x18, 0x48, 0x3D, 0x0C, 0xE7, 0x69, 0x64,
                0x4E, 0x2E, 0x42, 0xC7, 0xBC, 0x15, 0xB4, 0x63,
                0x8E, 0x1F, 0x98, 0xB1, 0x3B, 0x20, 0x44, 0x28,
                0x56, 0x32, 0xA8, 0x03, 0xAF, 0xA9, 0x73, 0xEB,
                0xDE, 0x0F, 0xF2, 0x44, 0x87, 0x7E, 0xA6, 0x0A,
                0x4C, 0xB0, 0x43, 0x2C, 0xE5, 0x77, 0xC3, 0x1B,
                0xEB, 0x00, 0x9C, 0x5C, 0x2C, 0x49, 0xAA, 0x2E,
                0x4E, 0xAD, 0xB2, 0x17, 0xAD, 0x8C, 0xC0, 0x9B
            }
        };

        for(size_t i=0; i<(sizeof(sha1_test_buf)/sizeof(sha1_test_buf[0])); i++)
        {
            if(i<2)
            {
                hsha2_sha512_t sha2= {0};
                hsha2_sha512(sha1_test_buf[i],sha1_test_buflen[i],sha2);
                printf("hcrypto sha2 sha512:data=%s\r\n",(char *)sha1_test_buf[i]);
                printf("hcrypto sha2 sha512:");
                for(size_t i=0; i<sizeof(sha2); i++)
                {
                    printf("%02X",sha2[i]);
                }
                bool same=(memcmp(sha2,sha512_test_sum[i],sizeof(sha2))==0);
                printf("\t%s\r\n",same?"ok":"failed");
                if(!same)
                {
                    ok=false;
                }
            }
            else
            {
                hsha2_sha512_context_t ctx= {};
                hsha2_sha512_t sha2= {0};
                hsha2_sha512_starts(&ctx);
                for(size_t i=0; i<1000; i++)
                {
                    hsha2_sha512_update(&ctx,sha1_test_buf[2],sha1_test_buflen[2]);
                }
                hsha2_sha512_finish(&ctx,sha2);
                printf("hcrypto sha2 sha512:data (1000000 * 'a')\r\n");
                printf("hcrypto sha2 sha512:");
                for(size_t i=0; i<sizeof(sha2); i++)
                {
                    printf("%02X",sha2[i]);
                }
                bool same=(memcmp(sha2,sha512_test_sum[i],sizeof(sha2))==0);
                printf("\t%s\r\n",same?"ok":"failed");
                if(!same)
                {
                    ok=false;
                }
            }
        }

        const char sha3_test_buf[2][32]=
        {
            "",
            "abc"
        };
        {
            const hsha3_sha224_t sha3_224_test_sum[] =
            {
                { /* "" */
                    0x6B, 0x4E, 0x03, 0x42, 0x36, 0x67, 0xDB, 0xB7,
                    0x3B, 0x6E, 0x15, 0x45, 0x4F, 0x0E, 0xB1, 0xAB,
                    0xD4, 0x59, 0x7F, 0x9A, 0x1B, 0x07, 0x8E, 0x3F,
                    0x5B, 0x5A, 0x6B, 0xC7
                },
                { /* "abc" */
                    0xE6, 0x42, 0x82, 0x4C, 0x3F, 0x8C, 0xF2, 0x4A,
                    0xD0, 0x92, 0x34, 0xEE, 0x7D, 0x3C, 0x76, 0x6F,
                    0xC9, 0xA3, 0xA5, 0x16, 0x8D, 0x0C, 0x94, 0xAD,
                    0x73, 0xB4, 0x6F, 0xDF
                }
            };

            for(size_t i=0; i<(sizeof(sha3_test_buf)/sizeof(sha3_test_buf[0])); i++)
            {
                if(i<2)
                {
                    hsha3_sha224_t sha3= {0};
                    hsha3_sha224((const uint8_t *)sha3_test_buf[i],strlen(sha3_test_buf[i]),sha3);
                    printf("hcrypto sha3 sha224:data=%s\r\n",(char *)sha3_test_buf[i]);
                    printf("hcrypto sha3 sha224:");
                    for(size_t i=0; i<sizeof(sha3); i++)
                    {
                        printf("%02X",sha3[i]);
                    }
                    bool same=(memcmp(sha3,sha3_224_test_sum[i],sizeof(sha3))==0);
                    printf("\t%s\r\n",same?"ok":"failed");
                    if(!same)
                    {
                        ok=false;
                    }
                }
            }
        }

        {
            const hsha3_sha256_t sha3_256_test_sum[] =
            {
                { /* "" */
                    0xA7, 0xFF, 0xC6, 0xF8, 0xBF, 0x1E, 0xD7, 0x66,
                    0x51, 0xC1, 0x47, 0x56, 0xA0, 0x61, 0xD6, 0x62,
                    0xF5, 0x80, 0xFF, 0x4D, 0xE4, 0x3B, 0x49, 0xFA,
                    0x82, 0xD8, 0x0A, 0x4B, 0x80, 0xF8, 0x43, 0x4A
                },
                { /* "abc" */
                    0x3A, 0x98, 0x5D, 0xA7, 0x4F, 0xE2, 0x25, 0xB2,
                    0x04, 0x5C, 0x17, 0x2D, 0x6B, 0xD3, 0x90, 0xBD,
                    0x85, 0x5F, 0x08, 0x6E, 0x3E, 0x9D, 0x52, 0x5B,
                    0x46, 0xBF, 0xE2, 0x45, 0x11, 0x43, 0x15, 0x32
                }
            };

            for(size_t i=0; i<(sizeof(sha3_test_buf)/sizeof(sha3_test_buf[0])); i++)
            {
                if(i<2)
                {
                    hsha3_sha256_t sha3= {0};
                    hsha3_sha256((const uint8_t *)sha3_test_buf[i],strlen(sha3_test_buf[i]),sha3);
                    printf("hcrypto sha3 sha256:data=%s\r\n",(char *)sha3_test_buf[i]);
                    printf("hcrypto sha3 sha256:");
                    for(size_t i=0; i<sizeof(sha3); i++)
                    {
                        printf("%02X",sha3[i]);
                    }
                    bool same=(memcmp(sha3,sha3_256_test_sum[i],sizeof(sha3))==0);
                    printf("\t%s\r\n",same?"ok":"failed");
                    if(!same)
                    {
                        ok=false;
                    }
                }
            }
        }

        {
            const hsha3_sha384_t sha3_384_test_sum[] =
            {
                { /* "" */
                    0x0C, 0x63, 0xA7, 0x5B, 0x84, 0x5E, 0x4F, 0x7D,
                    0x01, 0x10, 0x7D, 0x85, 0x2E, 0x4C, 0x24, 0x85,
                    0xC5, 0x1A, 0x50, 0xAA, 0xAA, 0x94, 0xFC, 0x61,
                    0x99, 0x5E, 0x71, 0xBB, 0xEE, 0x98, 0x3A, 0x2A,
                    0xC3, 0x71, 0x38, 0x31, 0x26, 0x4A, 0xDB, 0x47,
                    0xFB, 0x6B, 0xD1, 0xE0, 0x58, 0xD5, 0xF0, 0x04
                },
                { /* "abc" */
                    0xEC, 0x01, 0x49, 0x82, 0x88, 0x51, 0x6F, 0xC9,
                    0x26, 0x45, 0x9F, 0x58, 0xE2, 0xC6, 0xAD, 0x8D,
                    0xF9, 0xB4, 0x73, 0xCB, 0x0F, 0xC0, 0x8C, 0x25,
                    0x96, 0xDA, 0x7C, 0xF0, 0xE4, 0x9B, 0xE4, 0xB2,
                    0x98, 0xD8, 0x8C, 0xEA, 0x92, 0x7A, 0xC7, 0xF5,
                    0x39, 0xF1, 0xED, 0xF2, 0x28, 0x37, 0x6D, 0x25
                }
            };

            for(size_t i=0; i<(sizeof(sha3_test_buf)/sizeof(sha3_test_buf[0])); i++)
            {
                if(i<2)
                {
                    hsha3_sha384_t sha3= {0};
                    hsha3_sha384((const uint8_t *)sha3_test_buf[i],strlen(sha3_test_buf[i]),sha3);
                    printf("hcrypto sha3 sha384:data=%s\r\n",(char *)sha3_test_buf[i]);
                    printf("hcrypto sha3 sha384:");
                    for(size_t i=0; i<sizeof(sha3); i++)
                    {
                        printf("%02X",sha3[i]);
                    }
                    bool same=(memcmp(sha3,sha3_384_test_sum[i],sizeof(sha3))==0);
                    printf("\t%s\r\n",same?"ok":"failed");
                    if(!same)
                    {
                        ok=false;
                    }
                }
            }
        }

        {
            const hsha3_sha512_t sha3_512_test_sum[] =
            {
                { /* "" */
                    0xA6, 0x9F, 0x73, 0xCC, 0xA2, 0x3A, 0x9A, 0xC5,
                    0xC8, 0xB5, 0x67, 0xDC, 0x18, 0x5A, 0x75, 0x6E,
                    0x97, 0xC9, 0x82, 0x16, 0x4F, 0xE2, 0x58, 0x59,
                    0xE0, 0xD1, 0xDC, 0xC1, 0x47, 0x5C, 0x80, 0xA6,
                    0x15, 0xB2, 0x12, 0x3A, 0xF1, 0xF5, 0xF9, 0x4C,
                    0x11, 0xE3, 0xE9, 0x40, 0x2C, 0x3A, 0xC5, 0x58,
                    0xF5, 0x00, 0x19, 0x9D, 0x95, 0xB6, 0xD3, 0xE3,
                    0x01, 0x75, 0x85, 0x86, 0x28, 0x1D, 0xCD, 0x26
                },
                { /* "abc" */
                    0xB7, 0x51, 0x85, 0x0B, 0x1A, 0x57, 0x16, 0x8A,
                    0x56, 0x93, 0xCD, 0x92, 0x4B, 0x6B, 0x09, 0x6E,
                    0x08, 0xF6, 0x21, 0x82, 0x74, 0x44, 0xF7, 0x0D,
                    0x88, 0x4F, 0x5D, 0x02, 0x40, 0xD2, 0x71, 0x2E,
                    0x10, 0xE1, 0x16, 0xE9, 0x19, 0x2A, 0xF3, 0xC9,
                    0x1A, 0x7E, 0xC5, 0x76, 0x47, 0xE3, 0x93, 0x40,
                    0x57, 0x34, 0x0B, 0x4C, 0xF4, 0x08, 0xD5, 0xA5,
                    0x65, 0x92, 0xF8, 0x27, 0x4E, 0xEC, 0x53, 0xF0
                }
            };

            for(size_t i=0; i<(sizeof(sha3_test_buf)/sizeof(sha3_test_buf[0])); i++)
            {
                if(i<2)
                {
                    hsha3_sha512_t sha3= {0};
                    hsha3_sha512((const uint8_t *)sha3_test_buf[i],strlen(sha3_test_buf[i]),sha3);
                    printf("hcrypto sha3 sha512:data=%s\r\n",(char *)sha3_test_buf[i]);
                    printf("hcrypto sha3 sha512:");
                    for(size_t i=0; i<sizeof(sha3); i++)
                    {
                        printf("%02X",sha3[i]);
                    }
                    bool same=(memcmp(sha3,sha3_512_test_sum[i],sizeof(sha3))==0);
                    printf("\t%s\r\n",same?"ok":"failed");
                    if(!same)
                    {
                        ok=false;
                    }
                }
            }
        }

        {
            const hsha3_shake128_t sha3_test_sum[] =
            {
                { /* "" */
                    0x7f,0x9c,0x2b,0xa4,0xe8,0x8f,0x82,0x7d,0x61,0x60,0x45,0x50,0x76,0x05,0x85,0x3e
                },
                { /* "abc" */
                    0x58,0x81,0x09,0x2d,0xd8,0x18,0xbf,0x5c,0xf8,0xa3,0xdd,0xb7,0x93,0xfb,0xcb,0xa7
                }
            };

            for(size_t i=0; i<(sizeof(sha3_test_buf)/sizeof(sha3_test_buf[0])); i++)
            {
                if(i<2)
                {
                    hsha3_shake128_t sha3= {0};
                    hsha3_shake128((const uint8_t *)sha3_test_buf[i],strlen(sha3_test_buf[i]),sha3,sizeof(sha3));
                    printf("hcrypto sha3 shake128:data=%s\r\n",(char *)sha3_test_buf[i]);
                    printf("hcrypto sha3 shake128:");
                    for(size_t i=0; i<sizeof(sha3); i++)
                    {
                        printf("%02X",sha3[i]);
                    }
                    bool same=(memcmp(sha3,sha3_test_sum[i],sizeof(sha3))==0);
                    printf("\t%s\r\n",same?"ok":"failed");
                    if(!same)
                    {
                        ok=false;
                    }
                    uint8_t shake[2*sizeof(sha3)]= {0};
                    hsha3_shake128((const uint8_t *)sha3_test_buf[i],strlen(sha3_test_buf[i]),shake,sizeof(shake));
                    printf("hcrypto sha3 shake128(more output):");
                    for(size_t i=0; i<sizeof(shake); i++)
                    {
                        printf("%02X",shake[i]);
                    }
                    printf("\r\n");

                }
            }
        }

        {
            const hsha3_shake256_t sha3_test_sum[] =
            {
                { /* "" */
                    0x46,0xb9,0xdd,0x2b,0x0b,0xa8,0x8d,0x13,0x23,0x3b,0x3f,0xeb,0x74,0x3e,0xeb,0x24,0x3f,0xcd,0x52,0xea,0x62,0xb8,0x1b,0x82,0xb5,0x0c,0x27,0x64,0x6e,0xd5,0x76,0x2f
                },
                { /* "abc" */
                    0x48,0x33,0x66,0x60,0x13,0x60,0xa8,0x77,0x1c,0x68,0x63,0x08,0x0c,0xc4,0x11,0x4d,0x8d,0xb4,0x45,0x30,0xf8,0xf1,0xe1,0xee,0x4f,0x94,0xea,0x37,0xe7,0x8b,0x57,0x39
                }
            };

            for(size_t i=0; i<(sizeof(sha3_test_buf)/sizeof(sha3_test_buf[0])); i++)
            {
                if(i<2)
                {
                    hsha3_shake256_t sha3= {0};
                    hsha3_shake256((const uint8_t *)sha3_test_buf[i],strlen(sha3_test_buf[i]),sha3,sizeof(sha3));
                    printf("hcrypto sha3 shake256:data=%s\r\n",(char *)sha3_test_buf[i]);
                    printf("hcrypto sha3 shake256:");
                    for(size_t i=0; i<sizeof(sha3); i++)
                    {
                        printf("%02X",sha3[i]);
                    }
                    bool same=(memcmp(sha3,sha3_test_sum[i],sizeof(sha3))==0);
                    printf("\t%s\r\n",same?"ok":"failed");
                    if(!same)
                    {
                        ok=false;
                    }
                    uint8_t shake[2*sizeof(sha3)]= {0};
                    hsha3_shake256((const uint8_t *)sha3_test_buf[i],strlen(sha3_test_buf[i]),shake,sizeof(shake));
                    printf("hcrypto sha3 shake256(more output):");
                    for(size_t i=0; i<sizeof(shake); i++)
                    {
                        printf("%02X",shake[i]);
                    }
                    printf("\r\n");
                }
            }
        }

        {
            uint8_t shake128[1]= {0};
            uint8_t shake256[1]= {0};
            bool same=(hsha3_shake128((const uint8_t *)"",0,shake128,sizeof(shake128))==0)
                      && (shake128[0]==0x7F)
                      && (hsha3_shake256((const uint8_t *)"",0,shake256,sizeof(shake256))==0)
                      && (shake256[0]==0x46);
            printf("hcrypto sha3 shake 1-byte output test: %s\r\n",same?"ok":"failed");
            if(!same)
            {
                ok=false;
            }
        }
        {
            const char *input_hex="8D8001E2C096F1B88E7C9224A086EFD4797FBF74A8033A2D422A2B6B8F6747E4";
            const char *output_hex=
                "2E975F6A8A14F0704D51B13667D8195C219F71E6345696C49FA4B9D08E9225D3"
                "D39393425152C97E71DD24601C11ABCFA0F12F53C680BD3AE757B8134A9C10D4"
                "29615869217FDD5885C4DB174985703A6D6DE94A667EAC3023443A8337AE1BC6"
                "01B76D7D38EC3C34463105F0D3949D78E562A039E4469548B609395DE5A4FD43"
                "C46CA9FD6EE29ADA5EFC07D84D553249450DAB4A49C483DED250C9338F85CD93"
                "7AE66BB436F3B4026E859FDA1CA571432F3BFC09E7C03CA4D183B741111CA048"
                "3D0EDABC03FEB23B17EE48E844BA2408D9DCFD0139D2E8C7310125AEE801C61A"
                "B7900D1EFC47C078281766F361C5E6111346235E1DC38325666C";
            uint8_t input[32];
            uint8_t expected[250];
            uint8_t output[250]= {0};
            bool same=hsha_test_hex(input_hex,input,sizeof(input))
                      && hsha_test_hex(output_hex,expected,sizeof(expected))
                      && (hsha3_shake256(input,sizeof(input),output,sizeof(output))==0)
                      && (memcmp(output,expected,sizeof(expected))==0);
            printf("hcrypto sha3 shake256 250-byte kat test: %s\r\n",same?"ok":"failed");
            if(!same)
            {
                ok=false;
            }
        }
    }

    {
        struct
        {
            const char *name;
            const char *input;
            size_t output_length;
            const char *expected;
        } vectors[]=
        {
            {"SHA512-224 empty","",28,"6ED0DD02806FA89E25DE060C19D3AC86CABB87D6A0DDD05C333B84F4"},
            {"SHA512-224 abc","abc",28,"4634270F707B6A54DAAE7530460842E20E37ED265CEEE9A43E8924AA"},
            {"SHA512-256 empty","",32,"C672B8D1EF56ED28AB87C3622C5114069BDD3AD7B8F9737498D0C01ECEF0967A"},
            {"SHA512-256 abc","abc",32,"53048E2681941EF99B2E29B76B4C7DABE4C2D0C634FC6D46E0E2F13107E7AF23"},
        };
        for(size_t i=0; i<sizeof(vectors)/sizeof(vectors[0]); i++)
        {
            uint8_t expected[64]= {0};
            uint8_t output[64]= {0};
            bool expected_ok=hsha_test_hex(vectors[i].expected,expected,vectors[i].output_length);
            bool calc_ok=false;
            if(i<2)
            {
                hsha2_sha512_224_t out;
                calc_ok=(hsha2_sha512_224((const uint8_t *)vectors[i].input,strlen(vectors[i].input),out)==0);
                memcpy(output,out,sizeof(out));
            }
            else
            {
                hsha2_sha512_256_t out;
                calc_ok=(hsha2_sha512_256((const uint8_t *)vectors[i].input,strlen(vectors[i].input),out)==0);
                memcpy(output,out,sizeof(out));
            }
            bool same=expected_ok && calc_ok && (memcmp(output,expected,vectors[i].output_length)==0);
            printf("hcrypto %s: %s\r\n",vectors[i].name,same?"ok":"failed");
            ok=(ok && same);
        }
    }

    {
        hsha2_sha256_192_t output;
        uint8_t expected[24];
        bool same=hsha_test_hex("BA7816BF8F01CFEA414140DE5DAE2223B00361A396177A9C",expected,sizeof(expected))
                  && (hsha2_sha256_192((const uint8_t *)"abc",3,output)==0)
                  && (memcmp(output,expected,sizeof(expected))==0);
        printf("hcrypto SHA256-192 abc: %s\r\n",same?"ok":"failed");
        ok=(ok && same);
    }

    ok=(ok && hsha_test_null_input());
    ok=(ok && hsha_test_total_carry());

    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hsha_test(argc,argv);
}
