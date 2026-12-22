/*
 * hbox 单元测试
 * 校验GF(2^m)在常量时间宏组合下编译与运算路径一致。
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "hgf2m.h"
#include "hconstanttime.h"

#ifndef HGF2M_TEST_EXPECT_BIN
#define HGF2M_TEST_EXPECT_BIN 1
#endif
#ifndef HGF2M_TEST_EXPECT_HCRYPTO
#define HGF2M_TEST_EXPECT_HCRYPTO 1
#endif

#if HCRYPTO_ENABLE_INTERNAL_TEST_API
extern bool hgf2m_internal_test_constant_time_path(void);
#endif

static bool field_op_check(void)
{
    static const uint8_t sect163k1_p[21]=
    {
        0x08,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
        0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0xC9
    };
    hgf2m_field_t field;
    hgf2m_t a,b,c,d,e,f;
    uint8_t bytes_a[21];
    uint8_t bytes_b[21];
    uint8_t bytes_c[21];
    bool ok=true;
    ok=ok && hgf2m_field_init(&field,sect163k1_p,sizeof(sect163k1_p));
    ok=ok && (field.m==163U) && (field.bytes==21U);
    memset(bytes_a,0,sizeof(bytes_a));
    memset(bytes_b,0,sizeof(bytes_b));
    bytes_a[20]=0x35U;
    bytes_b[20]=0x97U;
    bytes_b[10]=0x42U;
    ok=ok && hgf2m_from_bytes(&a,&field,bytes_a);
    ok=ok && hgf2m_from_bytes(&b,&field,bytes_b);
    hgf2m_add(&c,&a,&b);
    hgf2m_to_bytes(bytes_c,&field,&c);
    for(size_t i=0; i<sizeof(bytes_c); i++)
    {
        ok=ok && (bytes_c[i]==(uint8_t)(bytes_a[i]^bytes_b[i]));
    }
    hgf2m_mul(&c,&field,&a,&b);
    hgf2m_mul(&d,&field,&b,&a);
    ok=ok && hgf2m_equal(&c,&d);
    ok=ok && hgf2m_inv(&d,&field,&b);
    hgf2m_mul(&e,&field,&d,&b);
    ok=ok && hgf2m_is_one(&e);
    hgf2m_sqr(&e,&field,&b);
    hgf2m_mul(&f,&field,&b,&b);
    ok=ok && hgf2m_equal(&e,&f);
    ok=ok && hgf2m_sqrt(&d,&field,&e) && hgf2m_equal(&d,&b);
    hgf2m_sqr(&d,&field,&a);
    hgf2m_add(&d,&d,&a);
    ok=ok && hgf2m_quadratic_solve(&e,&field,&d);
    hgf2m_sqr(&f,&field,&e);
    hgf2m_add(&f,&f,&e);
    ok=ok && hgf2m_equal(&f,&d);
    ok=ok && !hgf2m_is_zero(&a) && !hgf2m_is_one(&a);
    ok=ok && hgf2m_equal(&a,&a);
    hgf2m_set_zero(&f);
    ok=ok && hgf2m_is_zero(&f) && !hgf2m_equal(&a,&f);
    ok=ok && !hgf2m_inv(&d,&field,&f) && hgf2m_is_zero(&f);
    return ok;
}

int main(void)
{
    bool ok=field_op_check();
    ok=ok && ((HECDSA_BIN_CONSTANT_TIME!=0)==(HGF2M_TEST_EXPECT_BIN!=0));
    ok=ok && ((HCRYPTO_CONSTANT_TIME!=0)==(HGF2M_TEST_EXPECT_HCRYPTO!=0));
#if HCRYPTO_ENABLE_INTERNAL_TEST_API
    ok=ok && (hgf2m_internal_test_constant_time_path()==(HGF2M_TEST_EXPECT_BIN!=0));
#endif
    printf("hcrypto gf2m macro test: %s\r\n",ok?"ok":"failed");
    return ok?0:1;
}
