/***************************************************************
 * Name:      hx448.c
 * Purpose:   实现hx448接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-05
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hx448.h"
#include "hbignum/huint1024.h"
#include "../hdefaults.h"
#include "hsecurezero.h"
#include "hconstanttime.h"
#include "hconstanttime_ecc.h"

static void hx448_load_p(huint1024_t *p)
{
    uint8_t bytes[HX448_BYTES];
    memset(bytes,0xff,sizeof(bytes));
    bytes[28]=0xfe;
    memset(p,0,sizeof(*p));
    huint1024_load(p,bytes,sizeof(bytes));
}

#if !HCRYPTO_CONSTANT_TIME
static void hx448_mod(huint1024_t *value,const huint1024_t *p)
{
    if(huint1024_compare(value,p)>=0)
    {
        huint1024_t tmp;
        huint1024_sub(&tmp,value,p);
        huint1024_copy(value,&tmp);
    }
}
#endif


#if !HCRYPTO_CONSTANT_TIME
static void hx448_add(huint1024_t *dst,const huint1024_t *a,const huint1024_t *b,const huint1024_t *p)
{
    huint1024_add(dst,a,b);
    hx448_mod(dst,p);
}
#endif


#if !HCRYPTO_CONSTANT_TIME
static void hx448_sub(huint1024_t *dst,const huint1024_t *a,const huint1024_t *b,const huint1024_t *p)
{
    huint1024_t value;
    huint1024_t diff;
    huint1024_add(&value,a,p);
    huint1024_sub(&diff,&value,b);
    hx448_mod(&diff,p);
    huint1024_copy(dst,&diff);
}
#endif


#if !HCRYPTO_CONSTANT_TIME
static void hx448_mul(huint1024_t *dst,const huint1024_t *a,const huint1024_t *b,const huint1024_t *p)
{
    huint1024_t product;
    huint1024_t quotient;
    huint1024_t remainder;
    huint1024_mul_with_stack(&product,a,b);
    huint1024_div_with_stack(&remainder,&quotient,&product,p);
    huint1024_copy(dst,&remainder);
}
#endif


#if !HCRYPTO_CONSTANT_TIME
static void hx448_cswap(huint1024_t *a,huint1024_t *b,uint32_t swap)
{
    uint32_t mask=(uint32_t)(-(swap&1));
    for(size_t i=0; i<sizeof(a->val)/sizeof(a->val[0]); i++)
    {
        uint32_t value=(a->val[i]^b->val[i])&mask;
        a->val[i]^=value;
        b->val[i]^=value;
    }
}
#endif


#define HX448_CT_DIGITS (7)

#if HCRYPTO_CONSTANT_TIME
static void hx448_huint_to_words(uint64_t *words,const huint1024_t *value)
{
    for(size_t i=0;i<HX448_CT_DIGITS;i++)
    {
        words[i]=((uint64_t)value->val[i*2])|(((uint64_t)value->val[i*2+1])<<32);
    }
}
#endif


void hx448_scalarmult(uint8_t output[HX448_BYTES],const uint8_t scalar[HX448_BYTES],const uint8_t point[HX448_BYTES])
{
#if HCRYPTO_CONSTANT_TIME
    HCRYPTO_CT_TEST_INC(1);
    uint8_t k[HX448_BYTES];
    uint8_t u[HX448_BYTES];
    memcpy(k,scalar,sizeof(k));
    memcpy(u,point,sizeof(u));
    k[0]&=252;
    k[55]|=128;

    uint64_t p_words[HX448_CT_DIGITS];
    uint64_t scalar_words[HX448_CT_DIGITS];
    uint64_t x1[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    uint64_t x2[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    uint64_t z2[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    uint64_t x3[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    uint64_t z3[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    uint64_t a[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    uint64_t aa[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    uint64_t b[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    uint64_t bb[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    uint64_t e[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    uint64_t c[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    uint64_t d[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    uint64_t da[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    uint64_t cb[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    uint64_t t0[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    uint64_t t1[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    uint64_t a24[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    uint64_t inv[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    uint64_t result_words[HX448_CT_DIGITS];
    huint1024_t p;
    hct_curve_ctx_t ctx;

    hx448_load_p(&p);
    hx448_huint_to_words(p_words,&p);
    for(size_t i=0;i<HX448_CT_DIGITS;i++)
    {
        uint64_t value=0;
        for(size_t j=0;j<8;j++)
        {
            value|=((uint64_t)k[i*8+j])<<(j*8);
        }
        scalar_words[i]=value;
    }
    hct_mp_zero(x1,HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS);
    hct_mod_reduce_le(x1,u,sizeof(u),p_words,HX448_CT_DIGITS);
    memset(&ctx,0,sizeof(ctx));
    hct_mont_ctx_init(&ctx.p,p_words,HX448_CT_DIGITS);
    hct_to_mont(x1,x1,&ctx.p);
    hct_mp_zero(a24,HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS);
    a24[0]=39081;
    hct_to_mont(a24,a24,&ctx.p);
    hct_mp_copy(x2,ctx.p.one_mont,HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS);
    hct_mp_zero(z2,HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS);
    hct_mp_copy(x3,x1,HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS);
    hct_mp_copy(z3,ctx.p.one_mont,HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS);

    uint32_t swap=0;
    for(int position=HX448_BYTES*8-1;position>=0;position--)
    {
        uint32_t bit=(uint32_t)((scalar_words[position>>6]>>(position&63))&1u);
        swap^=bit;
        uint64_t swap_mask=hconstant_time_mask_u64(swap);
        for(size_t j=0;j<HX448_CT_DIGITS;j++)
        {
            uint64_t diff=(x2[j]^x3[j])&swap_mask;
            x2[j]^=diff; x3[j]^=diff;
            diff=(z2[j]^z3[j])&swap_mask;
            z2[j]^=diff; z3[j]^=diff;
        }
        swap=bit;

        hct_fe_add(a,x2,z2,&ctx);
        hct_fe_sqr(aa,a,&ctx);
        hct_fe_sub(b,x2,z2,&ctx);
        hct_fe_sqr(bb,b,&ctx);
        hct_fe_sub(e,aa,bb,&ctx);
        hct_fe_add(c,x3,z3,&ctx);
        hct_fe_sub(d,x3,z3,&ctx);
        hct_fe_mul(da,d,a,&ctx);
        hct_fe_mul(cb,c,b,&ctx);
        hct_fe_add(t0,da,cb,&ctx);
        hct_fe_sqr(x3,t0,&ctx);
        hct_fe_sub(t0,da,cb,&ctx);
        hct_fe_sqr(t1,t0,&ctx);
        hct_fe_mul(z3,x1,t1,&ctx);
        hct_fe_mul(x2,aa,bb,&ctx);
        hct_fe_mul(t0,a24,e,&ctx);
        hct_fe_add(t0,aa,t0,&ctx);
        hct_fe_mul(z2,e,t0,&ctx);
    }
    uint64_t final_mask=hconstant_time_mask_u64(swap);
    for(size_t j=0;j<HX448_CT_DIGITS;j++)
    {
        uint64_t diff=(x2[j]^x3[j])&final_mask;
        x2[j]^=diff; x3[j]^=diff;
        diff=(z2[j]^z3[j])&final_mask;
        z2[j]^=diff; z3[j]^=diff;
    }
    hct_mont_inv(inv,z2,&ctx.p);
    hct_fe_mul(result_words,x2,inv,&ctx);
    hct_from_mont(result_words,result_words,&ctx.p);
    for(size_t i=0;i<HX448_BYTES;i++)
    {
        output[i]=(uint8_t)(result_words[i/8]>>((i%8)*8));
    }
    hsecure_zero(k,sizeof(k));
    hsecure_zero(u,sizeof(u));
    hsecure_zero(p_words,sizeof(p_words));
    hsecure_zero(scalar_words,sizeof(scalar_words));
    hsecure_zero(x1,sizeof(x1));
    hsecure_zero(x2,sizeof(x2));
    hsecure_zero(z2,sizeof(z2));
    hsecure_zero(x3,sizeof(x3));
    hsecure_zero(z3,sizeof(z3));
    hsecure_zero(a,sizeof(a));
    hsecure_zero(aa,sizeof(aa));
    hsecure_zero(b,sizeof(b));
    hsecure_zero(bb,sizeof(bb));
    hsecure_zero(e,sizeof(e));
    hsecure_zero(c,sizeof(c));
    hsecure_zero(d,sizeof(d));
    hsecure_zero(da,sizeof(da));
    hsecure_zero(cb,sizeof(cb));
    hsecure_zero(t0,sizeof(t0));
    hsecure_zero(t1,sizeof(t1));
    hsecure_zero(a24,sizeof(a24));
    hsecure_zero(inv,sizeof(inv));
    hsecure_zero(result_words,sizeof(result_words));
    hsecure_zero(&p,sizeof(p));
    hsecure_zero(&ctx,sizeof(ctx));
#else

    uint8_t k[HX448_BYTES];
    uint8_t u[HX448_BYTES];
    memcpy(k,scalar,sizeof(k));
    memcpy(u,point,sizeof(u));
    k[0]&=252;
    k[55]|=128;

    huint1024_t p;
    huint1024_t x1;
    huint1024_t x2;
    huint1024_t z2;
    huint1024_t x3;
    huint1024_t z3;
    huint1024_t a;
    huint1024_t aa;
    huint1024_t b;
    huint1024_t bb;
    huint1024_t e;
    huint1024_t c;
    huint1024_t d;
    huint1024_t da;
    huint1024_t cb;
    huint1024_t t0;
    huint1024_t t1;
    huint1024_t a24;
    hx448_load_p(&p);
    memset(&x1,0,sizeof(x1));
    huint1024_load(&x1,u,sizeof(u));
    huint1024_t quotient;
    huint1024_t remainder;
    if(huint1024_compare(&x1,&p)>=0)
    {
        huint1024_div_with_stack(&remainder,&quotient,&x1,&p);
        huint1024_copy(&x1,&remainder);
    }
    huint1024_load_uint32(&x2,1);
    huint1024_load_uint32(&z2,0);
    huint1024_copy(&x3,&x1);
    huint1024_load_uint32(&z3,1);
    huint1024_load_uint32(&a24,39081);

    uint32_t swap=0;
    for(int position=HX448_BYTES*8-1; position>=0; position--)
    {
        uint32_t bit=(k[position>>3]>>(position&7))&1;
        swap^=bit;
        hx448_cswap(&x2,&x3,swap);
        hx448_cswap(&z2,&z3,swap);
        swap=bit;

        hx448_add(&a,&x2,&z2,&p);
        hx448_mul(&aa,&a,&a,&p);
        hx448_sub(&b,&x2,&z2,&p);
        hx448_mul(&bb,&b,&b,&p);
        hx448_sub(&e,&aa,&bb,&p);
        hx448_add(&c,&x3,&z3,&p);
        hx448_sub(&d,&x3,&z3,&p);
        hx448_mul(&da,&d,&a,&p);
        hx448_mul(&cb,&c,&b,&p);
        hx448_add(&t0,&da,&cb,&p);
        hx448_mul(&x3,&t0,&t0,&p);
        hx448_sub(&t0,&da,&cb,&p);
        hx448_mul(&t1,&t0,&t0,&p);
        hx448_mul(&z3,&x1,&t1,&p);
        hx448_mul(&x2,&aa,&bb,&p);
        hx448_mul(&t0,&a24,&e,&p);
        hx448_add(&t0,&aa,&t0,&p);
        hx448_mul(&z2,&e,&t0,&p);
    }
    hx448_cswap(&x2,&x3,swap);
    hx448_cswap(&z2,&z3,swap);

    uint8_t exponent_bytes[HX448_BYTES];
    memset(exponent_bytes,0xff,sizeof(exponent_bytes));
    exponent_bytes[0]=0xfd;
    exponent_bytes[28]=0xfe;
    huint1024_t exponent;
    memset(&exponent,0,sizeof(exponent));
    huint1024_load(&exponent,exponent_bytes,sizeof(exponent_bytes));
    huint1024_t inv;
    huint1024_power_mod_with_stack(&inv,&z2,&exponent,&p);
    huint1024_mul_with_stack(&t0,&x2,&inv);
    huint1024_div_with_stack(&t1,&quotient,&t0,&p);
    huint1024_store(&t1,output,HX448_BYTES);

    hsecure_zero(k,sizeof(k));
    hsecure_zero(u,sizeof(u));
    hsecure_zero(&p,sizeof(p));
    hsecure_zero(&x1,sizeof(x1));
    hsecure_zero(&x2,sizeof(x2));
    hsecure_zero(&z2,sizeof(z2));
    hsecure_zero(&x3,sizeof(x3));
    hsecure_zero(&z3,sizeof(z3));
    hsecure_zero(&a,sizeof(a));
    hsecure_zero(&aa,sizeof(aa));
    hsecure_zero(&b,sizeof(b));
    hsecure_zero(&bb,sizeof(bb));
    hsecure_zero(&e,sizeof(e));
    hsecure_zero(&c,sizeof(c));
    hsecure_zero(&d,sizeof(d));
    hsecure_zero(&da,sizeof(da));
    hsecure_zero(&cb,sizeof(cb));
    hsecure_zero(&t0,sizeof(t0));
    hsecure_zero(&t1,sizeof(t1));
    hsecure_zero(&a24,sizeof(a24));
    hsecure_zero(&inv,sizeof(inv));
    hsecure_zero(&exponent,sizeof(exponent));
    hsecure_zero(&quotient,sizeof(quotient));
    hsecure_zero(&remainder,sizeof(remainder));
#endif
}


bool hx448_keygen(uint8_t public_key[HX448_BYTES],uint8_t private_key[HX448_BYTES])
{
    if((public_key==NULL) || (private_key==NULL))
    {
        return false;
    }
    if(hgetrandom(private_key,HX448_BYTES,0)!=(hgetrandom_ssize_t)HX448_BYTES)
    {
        hsecure_zero(private_key,HX448_BYTES);
        hsecure_zero(public_key,HX448_BYTES);
        return false;
    }
    uint8_t base_point[HX448_BYTES]= {5};
    hx448_scalarmult(public_key,private_key,base_point);
    return true;
}

static bool hx448_kem_is_zero(const uint8_t *value)
{
    uint8_t acc=0;
    for(size_t i=0; i<HX448_BYTES; i++)
    {
        acc|=value[i];
    }
    return acc==0;
}

bool hx448_kem_keygen(uint8_t public_key[HX448_BYTES],uint8_t private_key[HX448_BYTES])
{
    return hx448_keygen(public_key,private_key);
}

bool hx448_kem_encapsulate(const uint8_t recipient_public_key[HX448_BYTES],uint8_t ciphertext[HX448_BYTES],uint8_t shared_secret[HX448_BYTES])
{
    if((recipient_public_key==NULL) || (ciphertext==NULL) || (shared_secret==NULL))
    {
        return false;
    }
    uint8_t ephemeral_private_key[HX448_BYTES];
    if(!hx448_keygen(ciphertext,ephemeral_private_key))
    {
        hsecure_zero(shared_secret,HX448_BYTES);
        return false;
    }
    hx448_scalarmult(shared_secret,ephemeral_private_key,recipient_public_key);
    hsecure_zero(ephemeral_private_key,sizeof(ephemeral_private_key));
    if(hx448_kem_is_zero(shared_secret))
    {
        hsecure_zero(ciphertext,HX448_BYTES);
        hsecure_zero(shared_secret,HX448_BYTES);
        return false;
    }
    return true;
}

bool hx448_kem_decapsulate(const uint8_t private_key[HX448_BYTES],const uint8_t ciphertext[HX448_BYTES],uint8_t shared_secret[HX448_BYTES])
{
    if((private_key==NULL) || (ciphertext==NULL) || (shared_secret==NULL))
    {
        return false;
    }
    hx448_scalarmult(shared_secret,private_key,ciphertext);
    if(hx448_kem_is_zero(shared_secret))
    {
        hsecure_zero(shared_secret,HX448_BYTES);
        return false;
    }
    return true;
}
