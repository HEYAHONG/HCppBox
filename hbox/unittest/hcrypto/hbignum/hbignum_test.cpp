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

static bool hbignum_test_hex(const char *hex,uint8_t *value,size_t value_length)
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

static bool hbignum_test_root128(const char *label,const char *src_hex,size_t index,const char *expected_hex)
{
    uint8_t src_bytes[16]={0};
    uint8_t expected_bytes[16]={0};
    uint8_t result_bytes[16]={0};
    if(!hbignum_test_hex(src_hex,src_bytes,sizeof(src_bytes))
            || !hbignum_test_hex(expected_hex,expected_bytes,sizeof(expected_bytes)))
    {
        printf("hcrypto uint128 root %s: bad vector\r\n",label);
        return false;
    }
    huint128_t src;
    huint128_t result;
    huint128_load_be(&src,src_bytes,sizeof(src_bytes));
    huint128_root_with_stack(&result,&src,index);
    huint128_store_be(&result,result_bytes,sizeof(result_bytes));
    bool ok=(memcmp(result_bytes,expected_bytes,sizeof(expected_bytes))==0);
    printf("hcrypto uint128 root %s: %s\r\n",label,ok?"ok":"failed");
    return ok;
}

static bool hbignum_test_root256(const char *label,const char *src_hex,size_t index,const char *expected_hex)
{
    uint8_t src_bytes[32]={0};
    uint8_t expected_bytes[32]={0};
    uint8_t result_bytes[32]={0};
    if(!hbignum_test_hex(src_hex,src_bytes,sizeof(src_bytes))
            || !hbignum_test_hex(expected_hex,expected_bytes,sizeof(expected_bytes)))
    {
        printf("hcrypto uint256 root %s: bad vector\r\n",label);
        return false;
    }
    huint256_t src;
    huint256_t result;
    huint256_load_be(&src,src_bytes,sizeof(src_bytes));
    huint256_root_with_stack(&result,&src,index);
    huint256_store_be(&result,result_bytes,sizeof(result_bytes));
    bool ok=(memcmp(result_bytes,expected_bytes,sizeof(expected_bytes))==0);
    printf("hcrypto uint256 root %s: %s\r\n",label,ok?"ok":"failed");
    return ok;
}

int hbignum_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;
    {
        uint8_t zero_length_data[1]={0};
        bool zero_length_ok=true;
        huint128_t zeroed;
        memset(&zeroed,0xAA,sizeof(zeroed));
        huint128_load(&zeroed,zero_length_data,0);
        for(size_t i=0; i<(sizeof(zeroed.val)/sizeof(zeroed.val[0])); i++)
        {
            zero_length_ok=zero_length_ok && (zeroed.val[i]==0);
        }
        memset(&zeroed,0xAA,sizeof(zeroed));
        huint128_load_be(&zeroed,zero_length_data,0);
        for(size_t i=0; i<(sizeof(zeroed.val)/sizeof(zeroed.val[0])); i++)
        {
            zero_length_ok=zero_length_ok && (zeroed.val[i]==0);
        }
        huint1024_t big;
        memset(&big,0xAA,sizeof(big));
        huint1024_load(&big,zero_length_data,0);
        for(size_t i=0; i<(sizeof(big.val)/sizeof(big.val[0])); i++)
        {
            zero_length_ok=zero_length_ok && (big.val[i]==0);
        }
        memset(&big,0xAA,sizeof(big));
        huint1024_load_be(&big,zero_length_data,0);
        for(size_t i=0; i<(sizeof(big.val)/sizeof(big.val[0])); i++)
        {
            zero_length_ok=zero_length_ok && (big.val[i]==0);
        }
        printf("hcrypto bignum: zero-length load clear %s\r\n",zero_length_ok?"ok":"failed");
        ok=zero_length_ok && ok;
    }
    {
        //大数测试
        huint128_t value[8];
        {
            huint128_load_uint32(&value[0],0x11);
            huint128_load_uint32(&value[1],0x0e);
            huint128_power(&value[2],&value[3],&value[4],&value[5],&value[0],&value[1]);
            uint32_t a=0;
            huint128_store_uint32(&value[0],&a);
            uint32_t b=0;
            huint128_store_uint32(&value[1],&b);
            printf("hcrypto uint128:%08X pow %08X=%08X%08X\r\n",(int)a,(int)b,(int)value[5].val[1],(int)value[5].val[0]);
            {
                uint64_t result=0;
                huint128_store_uint64(&value[5],&result);
                printf("hcrypto uint128:%d pow %d=%" PRIu64 "\r\n",(int)a,(int)b,result);
                {
                    /*
                     * 测试打印
                     */
                    printf("hcrypto uint128:");
                    {
                        huint128_state_t state;
                        size_t dec_count=huint128_dec_number_count(&state,&value[0]);
                        for(size_t i=0; i<dec_count; i++)
                        {
                            putchar('0'+(char)huint128_dec_number(&state,&value[0],dec_count-i-1));
                        }
                    }
                    printf(" pow ");
                    {
                        huint128_state_t state;
                        size_t dec_count=huint128_dec_number_count(&state,&value[1]);
                        for(size_t i=0; i<dec_count; i++)
                        {
                            putchar('0'+(char)huint128_dec_number(&state,&value[1],dec_count-i-1));
                        }
                    }
                    printf("=");
                    {
                        huint128_state_t state;
                        size_t dec_count=huint128_dec_number_count(&state,&value[5]);
                        for(size_t i=0; i<dec_count; i++)
                        {
                            putchar('0'+(char)huint128_dec_number(&state,&value[5],dec_count-i-1));
                        }
                    }
                    printf("\r\n");
                }
            }
            huint128_copy(&value[0],&value[5]);
            huint128_load_uint32(&value[1],0xFEC00000U);
            uint32_t c=0;
            huint128_store_uint32(&value[1],&c);
            huint128_div(&value[2],&value[3],&value[4],&value[5],&value[0],&value[1]);
            printf("hcrypto uint128:%08X pow %08X mod %08X=%08X%08X\r\n",a,b,c,(int)value[2].val[1],(int)value[2].val[0]);
        }
        {
            //专用的幂取模
            huint128_load_uint32(&value[0],0x11);
            huint128_load_uint32(&value[1],0x0e);
            huint128_load_uint32(&value[2],0xFEC00000U);
            huint128_power_mod(&value[3],&value[4],&value[5],&value[6],&value[7],&value[0],&value[1],&value[2]);
            uint32_t a=0;
            huint128_store_uint32(&value[0],&a);
            uint32_t b=0;
            huint128_store_uint32(&value[1],&b);
            uint32_t c=0;
            huint128_store_uint32(&value[2],&c);
            printf("hcrypto uint128:%08X pow %08X mod %08X=%08X%08X\r\n",a,b,c,(int)value[7].val[1],(int)value[7].val[0]);
        }
        {
            {
                huint128_load_uint32(&value[0],0xFFFF234D);
                huint128_load_uint32(&value[1],0xD0D);
                huint128_div(&value[2],&value[3],&value[4],&value[5],&value[0],&value[1]);
                uint32_t a=0;
                huint128_store_uint32(&value[0],&a);
                uint32_t b=0;
                huint128_store_uint32(&value[1],&b);
                printf("hcrypto uint128:%08X/%08X=%08X%08X,%08X%%%08X=%08X%08X\r\n",(int)a,(int)b,(int)value[5].val[1],(int)value[5].val[0],(int)a,(int)b,(int)value[2].val[1],(int)value[2].val[0]);
            }
            {
                huint128_load_uint64(&value[0],0xFFFFFFFFFFFF234DULL);
                huint128_load_uint64(&value[1],0xD0D000000);
                huint128_div(&value[2],&value[3],&value[4],&value[5],&value[0],&value[1]);
                uint64_t a=0;
                huint128_store_uint64(&value[0],&a);
                uint64_t b=0;
                huint128_store_uint64(&value[1],&b);
                printf("hcrypto uint128:%016" PRIX64 "/%016" PRIX64 "=%08X%08X,%016" PRIX64 "%%%016" PRIX64 "=%08X%08X\r\n",a,b,(int)value[5].val[1],(int)value[5].val[0],a,b,(int)value[2].val[1],(int)value[2].val[0]);
            }
        }

        {
            huint8224_t num[8];
            {
                const uint8_t data[]=
                {
                    0xa3, 0xfb, 0xf0, 0x7d, 0xf3, 0xfa, 0x2f, 0xde,
                    0x4f, 0x37, 0x6c, 0xa2, 0x3e, 0x82, 0x73, 0x70,
                    0x41, 0x60, 0x5d, 0x9f, 0x4f, 0x4f, 0x57, 0xbd,
                    0x8c, 0xff, 0x2c, 0x1d, 0x4b, 0x79, 0x55, 0xec,
                    0x2a, 0x97, 0x94, 0x8b, 0xd3, 0x72, 0x29, 0x15,
                    0xc8, 0xf3, 0xd3, 0x37, 0xf7, 0xd3, 0x70, 0x05,
                    0x0e, 0x9e, 0x96, 0xd6, 0x47, 0xb7, 0xc3, 0x9f,
                    0x56, 0xe0, 0x31, 0xca, 0x5e, 0xb6, 0x25, 0x0d,
                    0x40, 0x42, 0xe0, 0x27, 0x85, 0xec, 0xec, 0xfa,
                    0x4b, 0x4b, 0xb5, 0xe8, 0xea, 0xd0, 0x44, 0x0e,
                    0x20, 0xb6, 0xe8, 0xdb, 0x09, 0xd8, 0x81, 0xa7,
                    0xc6, 0x13, 0x2f, 0x42, 0x0e, 0x52, 0x79, 0x50,
                    0x42, 0xbd, 0xfa, 0x77, 0x73, 0xd8, 0xa9, 0x05,
                    0x14, 0x47, 0xb3, 0x29, 0x1c, 0xe1, 0x41, 0x1c,
                    0x68, 0x04, 0x65, 0x55, 0x2a, 0xa6, 0xc4, 0x05,
                    0xb7, 0x76, 0x4d, 0x5e, 0x87, 0xbe, 0xa8, 0x5a,
                    0xd0, 0x0f, 0x84, 0x49, 0xed, 0x8f, 0x72, 0xd0,
                    0xd6, 0x62, 0xab, 0x05, 0x26, 0x91, 0xca, 0x66,
                    0x42, 0x4b, 0xc8, 0x6d, 0x2d, 0xf8, 0x0e, 0xa4,
                    0x1f, 0x43, 0xab, 0xf9, 0x37, 0xd3, 0x25, 0x9d,
                    0xc4, 0xb2, 0xd0, 0xdf, 0xb4, 0x8a, 0x6c, 0x91,
                    0x39, 0xdd, 0xd7, 0xf7, 0x69, 0x66, 0xe9, 0x28,
                    0xe6, 0x35, 0x55, 0x3b, 0xa7, 0x6c, 0x5c, 0x87,
                    0x9d, 0x7b, 0x35, 0xd4, 0x9e, 0xb2, 0xe6, 0x2b,
                    0x08, 0x71, 0xcd, 0xac, 0x63, 0x89, 0x39, 0xe2,
                    0x5e, 0x8a, 0x1e, 0x0e, 0xf9, 0xd5, 0x28, 0x0f,
                    0xa8, 0xca, 0x32, 0x8b, 0x35, 0x1c, 0x3c, 0x76,
                    0x59, 0x89, 0xcb, 0xcf, 0x3d, 0xaa, 0x8b, 0x6c,
                    0xcc, 0x3a, 0xaf, 0x9f, 0x39, 0x79, 0xc9, 0x2b,
                    0x37, 0x20, 0xfc, 0x88, 0xdc, 0x95, 0xed, 0x84,
                    0xa1, 0xbe, 0x05, 0x9c, 0x64, 0x99, 0xb9, 0xfd,
                    0xa2, 0x36, 0xe7, 0xe8, 0x18, 0xb0, 0x4b, 0x0b,
                    0xc3, 0x9c, 0x1e, 0x87, 0x6b, 0x19, 0x3b, 0xfe,
                    0x55, 0x69, 0x75, 0x3f, 0x88, 0x12, 0x8c, 0xc0,
                    0x8a, 0xaa, 0x9b, 0x63, 0xd1, 0xa1, 0x6f, 0x80,
                    0xef, 0x25, 0x54, 0xd7, 0x18, 0x9c, 0x41, 0x1f,
                    0x58, 0x69, 0xca, 0x52, 0xc5, 0xb8, 0x3f, 0xa3,
                    0x6f, 0xf2, 0x16, 0xb9, 0xc1, 0xd3, 0x00, 0x62,
                    0xbe, 0xbc, 0xfd, 0x2d, 0xc5, 0xbc, 0xe0, 0x91,
                    0x19, 0x34, 0xfd, 0xa7, 0x9a, 0x86, 0xf6, 0xe6,
                    0x98, 0xce, 0xd7, 0x59, 0xc3, 0xff, 0x9b, 0x64,
                    0x77, 0x33, 0x8f, 0x3d, 0xa4, 0xf9, 0xcd, 0x85,
                    0x14, 0xea, 0x99, 0x82, 0xcc, 0xaf, 0xb3, 0x41,
                    0xb2, 0x38, 0x4d, 0xd9, 0x02, 0xf3, 0xd1, 0xab,
                    0x7a, 0xc6, 0x1d, 0xd2, 0x9c, 0x6f, 0x21, 0xba,
                    0x5b, 0x86, 0x2f, 0x37, 0x30, 0xe3, 0x7c, 0xfd,
                    0xc4, 0xfd, 0x80, 0x6c, 0x22, 0xf2, 0x21
                };
                {
                    huint8224_load(&num[0],data,sizeof(data));
                    uint8_t data_store[sizeof(data)]= {0};
                    huint8224_store(&num[0],data_store,sizeof(data_store));
                    bool same=(memcmp(data,data_store,sizeof(data))==0);
                    printf("hcrypto uint load and store %s\r\n",same?"ok":"failed");
                    if(!same)
                    {
                        ok=false;
                    }
                }
                {
                    huint8224_load_be(&num[0],data,sizeof(data));
                    uint8_t data_store[sizeof(data)]= {0};
                    huint8224_store_be(&num[0],data_store,sizeof(data_store));
                    bool same=(memcmp(data,data_store,sizeof(data))==0);
                    printf("hcrypto uint load_be and store_be %s\r\n",same?"ok":"failed");
                    if(!same)
                    {
                        ok=false;
                    }
                }

            }
        }

        {
            /*
             * 辗转相除法测试
             */
            huint8224_state_t state;
            huint8224_t num[7];
            huint8224_load_uint32(&num[0],128);
            huint8224_load_uint32(&num[1],56);
            huint8224_load_uint32(&num[2],8);
            huint8224_gcd(&state,&num[3],&num[0],&num[1]);
            if(huint8224_compare(&num[2],&num[3])==0)
            {
                printf("hcrypto gcd(128,56)==8 ok!\r\n");
            }
            else
            {
                printf("hcrypto gcd(128,56)==8 failed!\r\n");
                ok=false;
            }
            huint8224_load_uint32(&num[0],256);
            huint8224_load_uint32(&num[1],17);
            huint8224_load_uint32(&num[2],1);
            huint8224_power_with_external_state(&state,&num[5],&num[0],&num[1]);
            huint8224_power_with_external_state(&state,&num[6],&num[1],&num[0]);
            huint8224_gcd(&state,&num[3],&num[5],&num[6]);
            if(huint8224_compare(&num[2],&num[3])==0)
            {
                printf("hcrypto gcd(256^17,17^256)==1 ok!\r\n");
            }
            else
            {
                printf("hcrypto gcd(256^17,17^256)==1 failed!\r\n");
                ok=false;
            }
        }
        {
            /*
             * 测试求根
             */
            huint8224_state_t state;
            huint8224_t num[8];
            huint8224_load_uint32(&num[0],239);
            huint8224_load_uint32(&num[1],23);
            huint8224_power_with_external_state(&state,&num[2],&num[0],&num[1]);
            uint32_t index=0;
            huint8224_store_uint32(&num[1],&index);
            huint8224_root_with_external_state(&state,&num[3],&num[2],index);
            if(huint8224_compare(&num[0],&num[3])==0)
            {
                printf("hcrypto uint root ok!\r\n");
            }
            else
            {
                printf("hcrypto uint root failed!\r\n");
                ok=false;
            }
        }
        {
            /*
             * 接近位宽上限的求根边界测试
             */
            ok=(hbignum_test_root128("max-sqrt","ffffffffffffffffffffffffffffffff",2,
                                     "0000000000000000ffffffffffffffff") && ok);
            ok=(hbignum_test_root128("max-cbrt","ffffffffffffffffffffffffffffffff",3,
                                     "0000000000000000000006597fa94f5b") && ok);
            ok=(hbignum_test_root128("perfect-square","fffffffffffffffe0000000000000001",2,
                                     "0000000000000000ffffffffffffffff") && ok);
            ok=(hbignum_test_root128("square-minus-one","fffffffffffffffe0000000000000000",2,
                                     "0000000000000000fffffffffffffffe") && ok);
            ok=(hbignum_test_root128("perfect-cube","40000000000000000000000000000000",3,
                                     "00000000000000000000040000000000") && ok);
            ok=(hbignum_test_root128("max-fifth","ffffffffffffffffffffffffffffffff",5,
                                     "00000000000000000000000003080c00") && ok);
            ok=(hbignum_test_root128("max-127th","ffffffffffffffffffffffffffffffff",127,
                                     "00000000000000000000000000000002") && ok);

            ok=(hbignum_test_root256("max-sqrt",
                                     "ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff",2,
                                     "00000000000000000000000000000000ffffffffffffffffffffffffffffffff") && ok);
            ok=(hbignum_test_root256("max-cbrt",
                                     "ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff",3,
                                     "000000000000000000000000000000000000000000285145f31ae515c447bb56") && ok);
            ok=(hbignum_test_root256("perfect-square",
                                     "fffffffffffffffffffffffffffffffe00000000000000000000000000000001",2,
                                     "00000000000000000000000000000000ffffffffffffffffffffffffffffffff") && ok);
            ok=(hbignum_test_root256("square-minus-one",
                                     "fffffffffffffffffffffffffffffffe00000000000000000000000000000000",2,
                                     "00000000000000000000000000000000fffffffffffffffffffffffffffffffe") && ok);
            ok=(hbignum_test_root256("perfect-cube",
                                     "8000000000000000000000000000000000000000000000000000000000000000",3,
                                     "0000000000000000000000000000000000000000002000000000000000000000") && ok);
            ok=(hbignum_test_root256("perfect-cube-max-root",
                                     "7ffffffffffffffffffff4000000000000000000005fffffffffffffffffffff",3,
                                     "0000000000000000000000000000000000000000001fffffffffffffffffffff") && ok);
            ok=(hbignum_test_root256("max-fifth",
                                     "ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff",5,
                                     "00000000000000000000000000000000000000000000000000093088c35d733a") && ok);
            ok=(hbignum_test_root256("max-127th",
                                     "ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff",127,
                                     "0000000000000000000000000000000000000000000000000000000000000004") && ok);
        }
    }

    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hbignum_test(argc,argv);
}
