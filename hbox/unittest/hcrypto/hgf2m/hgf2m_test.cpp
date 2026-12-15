/*
 * hbox 单元测试
 * 测试GF(2^m)有限域运算。
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "hbox.h"

static bool hgf2m_test_bytes_xor(const uint8_t *left,const uint8_t *right,size_t length,const uint8_t *expected)
{
    for(size_t i = 0; i < length; i++)
    {
        if((uint8_t)(left[i] ^ right[i]) != expected[i])
        {
            return false;
        }
    }
    return true;
}

static bool hgf2m_test_field(const hecdsa_bin_curve_t *curve,const char *name)
{
    hgf2m_field_t field;
    hgf2m_t a;
    hgf2m_t b;
    hgf2m_t c;
    hgf2m_t d;
    hgf2m_t e;
    uint8_t bytes_a[HGF2M_MAX_BYTES];
    uint8_t bytes_b[HGF2M_MAX_BYTES];
    uint8_t bytes_c[HGF2M_MAX_BYTES];
    bool ok = true;

    size_t p_length = curve->bytes + (((curve->m & 7u) == 0) ? 1 : 0);
    ok = ok && hgf2m_field_init(&field,curve->p,p_length);
    ok = ok && (field.m == curve->m) && (field.bytes == curve->bytes);
    ok = ok && hgf2m_from_bytes(&a,&field,curve->a);
    ok = ok && hgf2m_from_bytes(&b,&field,curve->b);
    ok = ok && hgf2m_from_bytes(&c,&field,curve->gx);
    hgf2m_to_bytes(bytes_a,&field,&a);
    ok = ok && (memcmp(bytes_a,curve->a,curve->bytes) == 0);
    hgf2m_to_bytes(bytes_b,&field,&b);
    ok = ok && (memcmp(bytes_b,curve->b,curve->bytes) == 0);

    hgf2m_add(&d,&a,&b);
    hgf2m_to_bytes(bytes_c,&field,&d);
    ok = ok && hgf2m_test_bytes_xor(curve->a,curve->b,curve->bytes,bytes_c);

    hgf2m_mul(&d,&field,&a,&b);
    hgf2m_sqr(&e,&field,&c);
    hgf2m_t f;
    hgf2m_mul(&f,&field,&c,&c);
    ok = ok && hgf2m_equal(&e,&f);

    ok = ok && hgf2m_inv(&d,&field,&b);
    hgf2m_mul(&e,&field,&d,&b);
    ok = ok && hgf2m_is_one(&e);
    hgf2m_set_zero(&f);
    ok = ok && !hgf2m_inv(&d,&field,&f) && hgf2m_is_zero(&f);

    hgf2m_sqr(&e,&field,&b);
    ok = ok && hgf2m_sqrt(&d,&field,&e) && hgf2m_equal(&d,&b);

    hgf2m_sqr(&d,&field,&c);
    hgf2m_add(&d,&d,&c);
    ok = ok && hgf2m_quadratic_solve(&e,&field,&d);
    hgf2m_sqr(&f,&field,&e);
    hgf2m_add(&f,&f,&e);
    ok = ok && hgf2m_equal(&f,&d);

    printf("hcrypto gf2m %s: %s\r\n",name,ok ? "ok" : "failed");
    return ok;
}

static bool hgf2m_test_edge_cases(void)
{
    hgf2m_field_t field;
    hgf2m_t value;
    uint8_t bytes[HGF2M_MAX_BYTES];
    bool ok = true;

    {
        static const uint8_t even_polynomial[] = {0x04,0x01};
        ok = ok && hgf2m_field_init(&field,even_polynomial,sizeof(even_polynomial))
             && (field.m == 10) && (field.bytes == 2);
    }
    {
        ok = ok && hgf2m_field_init(&field,hecdsa_bin_curve_c2pnb176v1.p,hecdsa_bin_curve_c2pnb176v1.bytes + 1)
             && (field.m == 176) && (field.bytes == 22);
    }
    {
        static const uint8_t no_constant[] = {0x08,0x02};
        ok = ok && !hgf2m_field_init(&field,no_constant,sizeof(no_constant));
    }
    {
        static const uint8_t many_terms[] = {0x02,0xAB};
        ok = ok && !hgf2m_field_init(&field,many_terms,sizeof(many_terms));
    }
    {
        static const uint8_t zero[] = {0x00,0x00};
        ok = ok && !hgf2m_field_init(&field,zero,sizeof(zero));
    }
    ok = ok && hgf2m_field_init(&field,hecdsa_bin_curve_sect163k1.p,hecdsa_bin_curve_sect163k1.bytes);
    memset(bytes,0,sizeof(bytes));
    bytes[0] = 0x80;
    ok = ok && !hgf2m_from_bytes(&value,&field,bytes);
    bytes[0] = 0x00;
    ok = ok && hgf2m_from_bytes(&value,&field,bytes);
    hgf2m_set_zero(&value);
    ok = ok && hgf2m_is_zero(&value) && !hgf2m_is_one(&value);
    hgf2m_set_one(&value);
    ok = ok && hgf2m_is_one(&value) && !hgf2m_is_zero(&value) && hgf2m_is_odd(&value);
    printf("hcrypto gf2m edge cases: %s\r\n",ok ? "ok" : "failed");
    return ok;
}

int main(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    static const hecdsa_bin_curve_t *curves[] =
    {
        &hecdsa_bin_curve_sect113r1,
        &hecdsa_bin_curve_sect113r2,
        &hecdsa_bin_curve_sect131r1,
        &hecdsa_bin_curve_sect131r2,
        &hecdsa_bin_curve_sect163k1,
        &hecdsa_bin_curve_sect163r1,
        &hecdsa_bin_curve_sect233k1,
        &hecdsa_bin_curve_sect233r1,
        &hecdsa_bin_curve_sect283k1,
        &hecdsa_bin_curve_sect283r1,
        &hecdsa_bin_curve_sect409k1,
        &hecdsa_bin_curve_sect409r1,
        &hecdsa_bin_curve_sect571k1,
        &hecdsa_bin_curve_sect571r1,
        &hecdsa_bin_curve_c2pnb163v1,
        &hecdsa_bin_curve_c2pnb163v2,
        &hecdsa_bin_curve_c2pnb163v3,
        &hecdsa_bin_curve_c2pnb176v1,
        &hecdsa_bin_curve_c2tnb191v1,
        &hecdsa_bin_curve_c2tnb191v2,
        &hecdsa_bin_curve_c2tnb191v3,
        &hecdsa_bin_curve_c2pnb208w1,
        &hecdsa_bin_curve_c2tnb239v1,
        &hecdsa_bin_curve_c2tnb239v2,
        &hecdsa_bin_curve_c2tnb239v3,
        &hecdsa_bin_curve_c2pnb272w1,
        &hecdsa_bin_curve_c2pnb304w1,
        &hecdsa_bin_curve_c2tnb359v1,
        &hecdsa_bin_curve_c2pnb368w1,
        &hecdsa_bin_curve_c2tnb431r1,
    };
    static const char *names[] =
    {
        "sect113r1","sect113r2","sect131r1","sect131r2","sect163k1","sect163r1",
        "sect233k1","sect233r1","sect283k1","sect283r1","sect409k1","sect409r1",
        "sect571k1","sect571r1",
        "c2pnb163v1","c2pnb163v2","c2pnb163v3","c2pnb176v1",
        "c2tnb191v1","c2tnb191v2","c2tnb191v3","c2pnb208w1",
        "c2tnb239v1","c2tnb239v2","c2tnb239v3","c2pnb272w1",
        "c2pnb304w1","c2tnb359v1","c2pnb368w1","c2tnb431r1",
    };
    bool ok = hgf2m_test_edge_cases();
    for(size_t i = 0; i < sizeof(curves) / sizeof(curves[0]); i++)
    {
        ok = hgf2m_test_field(curves[i],names[i]) && ok;
    }
    return ok ? 0 : 1;
}
