/***************************************************************
 * Name:      hed448.c
 * Purpose:   实现hed448接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-03
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hed448.h"
#include "../hsecurezero.h"
#include "../../hdefaults.h"
#include "../hbignum.h"
#include "../hsha.h"
#include "../hconstanttime.h"
#include "../hconstanttime_ecc.h"

#define HED448_SCALAR_BITS      (448)


static const uint8_t hed448_p_be[56] =
{
    0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,
    0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFE,0xFF,0xFF,0xFF,0xFF,
    0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,
    0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF
};

static const uint8_t hed448_l_be[56] =
{
    0x3F,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,
    0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0x7C,0xCA,0x23,0xE9,
    0xC4,0x4E,0xDB,0x49,0xAE,0xD6,0x36,0x90,0x21,0x6C,0xC2,0x72,0x8D,0xC5,0x8F,0x55,
    0x23,0x78,0xC2,0x92,0xAB,0x58,0x44,0xF3
};

static const uint8_t hed448_d_be[56] =
{
    0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,
    0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFE,0xFF,0xFF,0xFF,0xFF,
    0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,
    0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0x67,0x56
};

static const uint8_t hed448_inv_exp_be[56] =
{
    0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,
    0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFE,0xFF,0xFF,0xFF,0xFF,
    0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,
    0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFD
};

static const uint8_t hed448_sqrt_exp_be[56] =
{
    0x3F,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,
    0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xC0,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00
};

static const uint8_t hed448_base_x_be[56] =
{
    0x4F,0x19,0x70,0xC6,0x6B,0xED,0x0D,0xED,0x22,0x1D,0x15,0xA6,0x22,0xBF,0x36,0xDA,
    0x9E,0x14,0x65,0x70,0x47,0x0F,0x17,0x67,0xEA,0x6D,0xE3,0x24,0xA3,0xD3,0xA4,0x64,
    0x12,0xAE,0x1A,0xF7,0x2A,0xB6,0x65,0x11,0x43,0x3B,0x80,0xE1,0x8B,0x00,0x93,0x8E,
    0x26,0x26,0xA8,0x2B,0xC7,0x0C,0xC0,0x5E
};

static const uint8_t hed448_base_y_be[56] =
{
    0x69,0x3F,0x46,0x71,0x6E,0xB6,0xBC,0x24,0x88,0x76,0x20,0x37,0x56,0xC9,0xC7,0x62,
    0x4B,0xEA,0x73,0x73,0x6C,0xA3,0x98,0x40,0x87,0x78,0x9C,0x1E,0x05,0xA0,0xC2,0xD7,
    0x3A,0xD3,0xFF,0x1C,0xE6,0x7C,0x39,0xC4,0xFD,0xBD,0x13,0x2C,0x4E,0xD7,0xC8,0xAD,
    0x98,0x08,0x79,0x5B,0xF2,0x30,0xFA,0x14
};

static void hed448_fe_load_modulus(hed448_fe_t *p)
{
    huint896_load_be(p,hed448_p_be,sizeof(hed448_p_be));
}

static void hed448_fe_load_d(hed448_fe_t *d)
{
    huint896_load_be(d,hed448_d_be,sizeof(hed448_d_be));
}

#if !HEDDSA_CONSTANT_TIME
static void hed448_fe_zero(hed448_fe_t *r)
{
    huint896_load_uint32(r,0);
}
#endif


static void hed448_fe_one(hed448_fe_t *r)
{
    huint896_load_uint32(r,1);
}

#define HED448_CT_DIGITS (7)

#if HEDDSA_CONSTANT_TIME
static void hed448_small_to_words(uint64_t *words,const uint32_t *value,size_t words_count)
{
    for(size_t i=0;i<words_count;i++)
    {
        uint64_t low=value[i*2];
        uint64_t high=value[i*2+1];
        words[i]=low|(high<<32);
    }
}
#endif


#if HEDDSA_CONSTANT_TIME
static void hed448_words_to_small(uint32_t *value,const uint64_t *words,size_t words_count,size_t value_count)
{
    for(size_t i=0;i<value_count;i++)
    {
        value[i]=0;
    }
    for(size_t i=0;i<words_count;i++)
    {
        value[i*2]=(uint32_t)(words[i]&0xffffffffu);
        value[i*2+1]=(uint32_t)(words[i]>>32);
    }
}
#endif


#if HEDDSA_CONSTANT_TIME
static void hed448_scalar_modulus_words(uint64_t *modulus)
{
    memset(modulus,0,sizeof(uint64_t)*HED448_CT_DIGITS);
    for(size_t i=0;i<sizeof(hed448_l_be);i++)
    {
        uint8_t byte=hed448_l_be[sizeof(hed448_l_be)-1-i];
        modulus[i/8]|=(uint64_t)byte<<((i%8)*8);
    }
}
#endif


#if HEDDSA_CONSTANT_TIME
static void hed448_field_modulus_words(uint64_t *modulus)
{
    memset(modulus,0,sizeof(uint64_t)*HED448_CT_DIGITS);
    for(size_t i=0;i<sizeof(hed448_p_be);i++)
    {
        uint8_t byte=hed448_p_be[sizeof(hed448_p_be)-1-i];
        modulus[i/8]|=(uint64_t)byte<<((i%8)*8);
    }
}
#endif


static void hed448_fe_select(hed448_fe_t *r,const hed448_fe_t *if_true,const hed448_fe_t *if_false,uint32_t condition)
{
    uint64_t mask=hconstant_time_mask_u64(condition);
    for(size_t i=0;i<(sizeof(r->val)/sizeof(r->val[0]));i++)
    {
        r->val[i]=(uint32_t)((((uint64_t)if_true->val[i])&mask)|(((uint64_t)if_false->val[i])&(~mask)));
    }
}

static uint32_t hed448_fe_raw_sub_borrow(hed448_fe_t *r,const hed448_fe_t *a,const hed448_fe_t *b)
{
    uint32_t borrow=0;
    for(size_t i=0;i<(sizeof(r->val)/sizeof(r->val[0]));i++)
    {
        uint64_t left_value=(uint64_t)a->val[i];
        uint64_t right_value=(uint64_t)b->val[i]+borrow;
        r->val[i]=(uint32_t)(left_value-right_value);
        borrow=(uint32_t)(left_value<right_value);
    }
    return borrow;
}

static void hed448_fe_copy(hed448_fe_t *r,const hed448_fe_t *a)
{
    huint896_copy(r,a);
}

static bool hed448_fe_is_zero(const hed448_fe_t *a)
{
    return huint896_t_is_zero(a);
}

static int hed448_fe_compare(const hed448_fe_t *a,const hed448_fe_t *b)
{
    return huint896_compare(a,b);
}

static void hed448_fe_reduce(hed448_fe_t *r)
{
    hed448_fe_t p,mod,quot;
    hed448_fe_load_modulus(&p);
    huint896_div_with_stack(&mod,&quot,r,&p);
    huint896_copy(r,&mod);
}

static void hed448_fe_raw_sub(hed448_fe_t *r,const hed448_fe_t *a,const hed448_fe_t *b)
{
    uint32_t borrow=0;
    for(size_t i=0; i<(sizeof(r->val)/sizeof(r->val[0])); i++)
    {
        uint64_t temp=((uint64_t)a->val[i])-b->val[i]-borrow;
        r->val[i]=(uint32_t)temp;
        borrow=(uint32_t)((temp>>32)&1);
    }
}

static void hed448_fe_add(hed448_fe_t *r,const hed448_fe_t *a,const hed448_fe_t *b)
{
    hed448_fe_t p,t,difference;
    huint896_add(&t,a,b);
    hed448_fe_load_modulus(&p);
    uint32_t borrow=hed448_fe_raw_sub_borrow(&difference,&t,&p);
    hed448_fe_select(&t,&difference,&t,borrow^1u);
    huint896_copy(r,&t);
}

static void hed448_fe_sub(hed448_fe_t *r,const hed448_fe_t *a,const hed448_fe_t *b)
{
    hed448_fe_t p,difference,added;
    uint32_t borrow=hed448_fe_raw_sub_borrow(&difference,a,b);
    hed448_fe_load_modulus(&p);
    huint896_add(&added,&difference,&p);
    hed448_fe_select(r,&added,&difference,borrow);
}

static void hed448_fe_sub_uint32(hed448_fe_t *r,const hed448_fe_t *a,uint32_t b)
{
    hed448_fe_t t;
    huint896_load_uint32(&t,b);
    hed448_fe_sub(r,a,&t);
}

static void hed448_fe_mul(hed448_fe_t *r,const hed448_fe_t *a,const hed448_fe_t *b)
{
    hed448_fe_t t;
    huint896_mul_with_stack(&t,a,b);
    hed448_fe_reduce(&t);
    huint896_copy(r,&t);
}

static void hed448_fe_sqr(hed448_fe_t *r,const hed448_fe_t *a)
{
    hed448_fe_mul(r,a,a);
}

static void hed448_fe_inv(hed448_fe_t *r,const hed448_fe_t *a)
{
    hed448_fe_t exp,p;
    huint896_load_be(&exp,hed448_inv_exp_be,sizeof(hed448_inv_exp_be));
    hed448_fe_load_modulus(&p);
    huint896_power_mod_with_stack(r,a,&exp,&p);
}

static void hed448_fe_sqrt(hed448_fe_t *r,const hed448_fe_t *a)
{
    hed448_fe_t exp,p;
    huint896_load_be(&exp,hed448_sqrt_exp_be,sizeof(hed448_sqrt_exp_be));
    hed448_fe_load_modulus(&p);
    huint896_power_mod_with_stack(r,a,&exp,&p);
}

#if !HEDDSA_CONSTANT_TIME
static void hed448_point_identity(hed448_point_t *p)
{
    hed448_fe_zero(&p->x);
    hed448_fe_one(&p->y);
    hed448_fe_one(&p->z);
    hed448_fe_zero(&p->t);
}
#endif


static void hed448_point_from_affine(hed448_point_t *p,const hed448_fe_t *x,const hed448_fe_t *y)
{
    hed448_fe_copy(&p->x,x);
    hed448_fe_copy(&p->y,y);
    hed448_fe_one(&p->z);
    hed448_fe_mul(&p->t,x,y);
}

static void hed448_point_add(hed448_point_t *r,const hed448_point_t *p,const hed448_point_t *q)
{
    hed448_fe_t a,b,c,d,e,f,g,h,t1,t2,dd,ax,bx;
    hed448_fe_load_d(&dd);

    hed448_fe_mul(&a,&p->x,&q->x);
    hed448_fe_mul(&b,&p->y,&q->y);
    hed448_fe_mul(&c,&p->t,&q->t);
    hed448_fe_mul(&c,&c,&dd);
    hed448_fe_mul(&d,&p->z,&q->z);

    hed448_fe_add(&ax,&p->x,&p->y);
    hed448_fe_add(&bx,&q->x,&q->y);
    hed448_fe_mul(&e,&ax,&bx);
    hed448_fe_sub(&e,&e,&a);
    hed448_fe_sub(&e,&e,&b);

    hed448_fe_sub(&f,&d,&c);
    hed448_fe_add(&g,&d,&c);
    hed448_fe_sub(&h,&b,&a);

    hed448_fe_mul(&t1,&e,&f);
    hed448_fe_mul(&t2,&g,&h);
    hed448_fe_mul(&r->t,&e,&h);
    hed448_fe_mul(&r->z,&f,&g);
    hed448_fe_copy(&r->x,&t1);
    hed448_fe_copy(&r->y,&t2);
}

static void hed448_point_mul(hed448_point_t *r,const hed448_point_t *p,const huint1024_t *scalar)
{
#if HEDDSA_CONSTANT_TIME
    uint64_t modulus_words[HED448_CT_DIGITS];
    uint64_t scalar_words[HED448_CT_DIGITS];
    uint64_t px[HED448_CT_DIGITS],py[HED448_CT_DIGITS],pz[HED448_CT_DIGITS],pt[HED448_CT_DIGITS];
    uint64_t rx[HED448_CT_DIGITS],ry[HED448_CT_DIGITS],rz[HED448_CT_DIGITS],rt[HED448_CT_DIGITS];
    hed448_field_modulus_words(modulus_words);
    hed448_small_to_words(scalar_words,scalar->val,HED448_CT_DIGITS);
    hed448_small_to_words(px,p->x.val,HED448_CT_DIGITS);
    hed448_small_to_words(py,p->y.val,HED448_CT_DIGITS);
    hed448_small_to_words(pz,p->z.val,HED448_CT_DIGITS);
    hed448_small_to_words(pt,p->t.val,HED448_CT_DIGITS);
    hct_ed448_scalar_mul(modulus_words,scalar_words,px,py,pz,pt,rx,ry,rz,rt);
    hed448_words_to_small(r->x.val,rx,HED448_CT_DIGITS,sizeof(r->x.val)/sizeof(r->x.val[0]));
    hed448_words_to_small(r->y.val,ry,HED448_CT_DIGITS,sizeof(r->y.val)/sizeof(r->y.val[0]));
    hed448_words_to_small(r->z.val,rz,HED448_CT_DIGITS,sizeof(r->z.val)/sizeof(r->z.val[0]));
    hed448_words_to_small(r->t.val,rt,HED448_CT_DIGITS,sizeof(r->t.val)/sizeof(r->t.val[0]));
    hsecure_zero(modulus_words,sizeof(modulus_words));
    hsecure_zero(scalar_words,sizeof(scalar_words));
    hsecure_zero(px,sizeof(px));
    hsecure_zero(py,sizeof(py));
    hsecure_zero(pz,sizeof(pz));
    hsecure_zero(pt,sizeof(pt));
    hsecure_zero(rx,sizeof(rx));
    hsecure_zero(ry,sizeof(ry));
    hsecure_zero(rz,sizeof(rz));
    hsecure_zero(rt,sizeof(rt));
#else

    hed448_point_t base,acc;
    base=*p;
    hed448_point_identity(&acc);
    for(size_t i=0; i<HED448_SCALAR_BITS; i++)
    {
        if(huint1024_bit(scalar,i))
        {
            hed448_point_add(&acc,&acc,&base);
        }
        hed448_point_add(&base,&base,&base);
    }
    *r=acc;
#endif
}


static bool hed448_point_encode(uint8_t encoded[HED448_PUBLIC_KEY_SIZE],const hed448_point_t *p)
{
    hed448_fe_t zi,x,y;
    if(hed448_fe_is_zero(&p->z))
    {
        return false;
    }
    hed448_fe_inv(&zi,&p->z);
    hed448_fe_mul(&x,&p->x,&zi);
    hed448_fe_mul(&y,&p->y,&zi);
    memset(encoded,0,HED448_PUBLIC_KEY_SIZE);
    huint896_store(&y,encoded,56);
    encoded[56]=0;
    if(huint896_bit(&x,0))
    {
        encoded[56]|=0x80;
    }
    return true;
}

static bool hed448_point_decode(hed448_point_t *p,const uint8_t encoded[HED448_PUBLIC_KEY_SIZE])
{
    hed448_fe_t y,y2,u0,u,v,vinv,x,x2,t,pmod,dd;
    uint8_t sign=(encoded[56]&0x80)?1:0;

    if((encoded[56]&0x7F)!=0)
    {
        return false;
    }

    huint896_load(&y,encoded,56);
    hed448_fe_load_modulus(&pmod);
    if(hed448_fe_compare(&y,&pmod)>=0)
    {
        return false;
    }

    hed448_fe_sqr(&y2,&y);
    hed448_fe_sub_uint32(&u0,&y2,1);
    hed448_fe_load_d(&dd);
    hed448_fe_mul(&v,&dd,&y2);
    hed448_fe_sub_uint32(&v,&v,1);

    hed448_fe_inv(&vinv,&v);
    hed448_fe_mul(&u,&u0,&vinv);
    hed448_fe_sqrt(&x,&u);

    hed448_fe_sqr(&x2,&x);
    hed448_fe_mul(&x2,&x2,&v);
    hed448_fe_sub(&t,&x2,&u0);
    if(!hed448_fe_is_zero(&t))
    {
        return false;
    }

    if(hed448_fe_is_zero(&x) && sign)
    {
        return false;
    }

    if((huint896_bit(&x,0)?1:0)!=sign)
    {
        hed448_fe_raw_sub(&x,&pmod,&x);
    }

    hed448_point_from_affine(p,&x,&y);
    return true;
}

#if !HEDDSA_CONSTANT_TIME
static void hed448_scalar_mod(huint1024_t *r,const huint1024_t *a)
{
    huint1024_t l,mod,quot;
    huint1024_load_be(&l,hed448_l_be,sizeof(hed448_l_be));
    huint1024_div_with_stack(&mod,&quot,a,&l);
    huint1024_copy(r,&mod);
}
#endif


static void hed448_scalar_add(huint1024_t *r,const huint1024_t *a,const huint1024_t *b)
{
#if HEDDSA_CONSTANT_TIME
    uint64_t modulus[HED448_CT_DIGITS],left_words[HED448_CT_DIGITS],right_words[HED448_CT_DIGITS],result_words[HED448_CT_DIGITS];
    hed448_scalar_modulus_words(modulus);
    hed448_small_to_words(left_words,a->val,HED448_CT_DIGITS);
    hed448_small_to_words(right_words,b->val,HED448_CT_DIGITS);
    hct_mod_add(result_words,left_words,right_words,modulus,HED448_CT_DIGITS);
    hed448_words_to_small(r->val,result_words,HED448_CT_DIGITS,sizeof(r->val)/sizeof(r->val[0]));
    hsecure_zero(modulus,sizeof(modulus));
    hsecure_zero(left_words,sizeof(left_words));
    hsecure_zero(right_words,sizeof(right_words));
    hsecure_zero(result_words,sizeof(result_words));
#else
    huint1024_t t;
    huint1024_add(&t,a,b);
    hed448_scalar_mod(r,&t);
    hsecure_zero(&t,sizeof(t));
#endif
}

static void hed448_scalar_mul(huint1024_t *r,const huint1024_t *a,const huint1024_t *b)
{
#if HEDDSA_CONSTANT_TIME
    uint64_t modulus[HED448_CT_DIGITS],left_words[HED448_CT_DIGITS],right_words[HED448_CT_DIGITS],result_words[HED448_CT_DIGITS];
    hed448_scalar_modulus_words(modulus);
    hed448_small_to_words(left_words,a->val,HED448_CT_DIGITS);
    hed448_small_to_words(right_words,b->val,HED448_CT_DIGITS);
    hct_ecc_modmul(result_words,left_words,right_words,modulus,HED448_CT_DIGITS);
    hed448_words_to_small(r->val,result_words,HED448_CT_DIGITS,sizeof(r->val)/sizeof(r->val[0]));
    hsecure_zero(modulus,sizeof(modulus));
    hsecure_zero(left_words,sizeof(left_words));
    hsecure_zero(right_words,sizeof(right_words));
    hsecure_zero(result_words,sizeof(result_words));
#else
    huint1024_t t;
    huint1024_mul_with_stack(&t,a,b);
    hed448_scalar_mod(r,&t);
    hsecure_zero(&t,sizeof(t));
#endif
}

static void hed448_hash_to_scalar(huint1024_t *r,const uint8_t hash[114])
{
#if HEDDSA_CONSTANT_TIME
    uint64_t modulus[HED448_CT_DIGITS],result_words[HED448_CT_DIGITS];
    hed448_scalar_modulus_words(modulus);
    hct_mod_reduce_le(result_words,hash,114,modulus,HED448_CT_DIGITS);
    hed448_words_to_small(r->val,result_words,HED448_CT_DIGITS,sizeof(r->val)/sizeof(r->val[0]));
    hsecure_zero(modulus,sizeof(modulus));
    hsecure_zero(result_words,sizeof(result_words));
#else
    huint1024_t t;
    huint1024_load(&t,hash,114);
    hed448_scalar_mod(r,&t);
    hsecure_zero(&t,sizeof(t));
#endif
}

static void hed448_shake_init(hsha3_shake256_context_t *ctx,uint8_t phflag,const uint8_t *context,size_t context_len)
{
    static const uint8_t dom[8]= {'S','i','g','E','d','4','4','8'};
    uint8_t prefix[2]= {phflag,(uint8_t)context_len};
    hsha3_shake256_starts(ctx);
    hsha3_shake256_update(ctx,dom,sizeof(dom));
    hsha3_shake256_update(ctx,prefix,sizeof(prefix));
    if((context!=NULL) && (context_len>0))
    {
        hsha3_shake256_update(ctx,context,context_len);
    }
}

static bool hed448_base_point(hed448_point_t *p)
{
    hed448_fe_t x,y;
    huint896_load_be(&x,hed448_base_x_be,sizeof(hed448_base_x_be));
    huint896_load_be(&y,hed448_base_y_be,sizeof(hed448_base_y_be));
    hed448_point_from_affine(p,&x,&y);
    return true;
}

static void hed448_expand_secret(const hed448_secret_key_t secret,uint8_t expanded[114])
{
    memset(expanded,0,114);
    if(hsha3_shake256(secret,HED448_SECRET_KEY_SIZE,expanded,114)!=0)
    {
        return;
    }
    expanded[0]&=0xFC;
    expanded[56]=0;
    expanded[55]|=0x80;
}

bool hed448_sec_generate_ex(hed448_secret_key_t secret)
{
    if(secret==NULL)
    {
        return false;
    }
    if(hgetrandom(secret,HED448_SECRET_KEY_SIZE,0) != (hgetrandom_ssize_t)HED448_SECRET_KEY_SIZE)
    {
        hsecure_zero(secret,HED448_SECRET_KEY_SIZE);
        return false;
    }
    return true;
}

void hed448_sec_generate(hed448_secret_key_t secret)
{
    (void)hed448_sec_generate_ex(secret);
}

void hed448_sec_to_pub(hed448_context_t *ctx,hed448_public_key_t pub,const hed448_secret_key_t secret)
{
    uint8_t expanded[114];
    huint1024_t *s=NULL;
    hed448_point_t *base=NULL;
    hed448_point_t *point=NULL;

    if((ctx==NULL) || (pub==NULL) || (secret==NULL))
    {
        return;
    }
    s=&ctx->scalars[0];
    base=&ctx->points[0];
    point=&ctx->points[1];

    hed448_expand_secret(secret,expanded);
    huint1024_load(s,expanded,57);
    hed448_base_point(base);
    hed448_point_mul(point,base,s);
    hed448_point_encode(pub,point);
    hsecure_zero(expanded,sizeof(expanded));
}

/*
 * Ed448/Ed448ph签名核心。phflag为1时对消息做SHAKE256(m,64)预哈希。
 */
static bool hed448_sign_ex(hed448_context_t *ctx,hed448_signature_t signature,const hed448_public_key_t pub,const hed448_secret_key_t secret,const void *message,size_t len,const uint8_t *context,size_t context_len,uint8_t phflag)
{
    uint8_t expanded[114];
    uint8_t *hash=NULL;
    uint8_t prehash[64];
    const uint8_t *m=(const uint8_t *)message;
    size_t mlen=len;
    huint1024_t *s=NULL;
    huint1024_t *r=NULL;
    huint1024_t *k=NULL;
    huint1024_t *sum=NULL;
    hed448_point_t *base=NULL;
    hed448_point_t *point=NULL;
    hsha3_shake256_context_t shake;

    if((ctx==NULL) || (signature==NULL) || (pub==NULL) || (secret==NULL))
    {
        return false;
    }
    if((len>0) && (message==NULL))
    {
        return false;
    }
    if((context_len>0) && (context==NULL))
    {
        return false;
    }
    if(context_len>HED448_CONTEXT_MAX_SIZE)
    {
        return false;
    }
    if(phflag!=0)
    {
        hsha3_shake256_context_t ph;
        hsha3_shake256_starts(&ph);
        hsha3_shake256_update(&ph,message,len);
        hsha3_shake256_finish(&ph,prehash,sizeof(prehash));
        m=prehash;
        mlen=sizeof(prehash);
    }
    hash=(uint8_t *)ctx->encoded;
    s=&ctx->scalars[0];
    r=&ctx->scalars[1];
    k=&ctx->scalars[2];
    sum=&ctx->scalars[3];
    base=&ctx->points[0];
    point=&ctx->points[1];

    hed448_expand_secret(secret,expanded);
    huint1024_load(s,expanded,57);

    hed448_shake_init(&shake,phflag,context,context_len);
    hsha3_shake256_update(&shake,&expanded[57],57);
    if(mlen>0)
    {
        hsha3_shake256_update(&shake,m,mlen);
    }
    hsha3_shake256_finish(&shake,hash,114);
    hed448_hash_to_scalar(r,hash);

    hed448_base_point(base);
    hed448_point_mul(point,base,r);
    hed448_point_encode(signature,point);

    hed448_shake_init(&shake,phflag,context,context_len);
    hsha3_shake256_update(&shake,signature,HED448_PUBLIC_KEY_SIZE);
    hsha3_shake256_update(&shake,pub,HED448_PUBLIC_KEY_SIZE);
    if(mlen>0)
    {
        hsha3_shake256_update(&shake,m,mlen);
    }
    hsha3_shake256_finish(&shake,hash,114);
    hed448_hash_to_scalar(k,hash);

    hed448_scalar_mul(sum,k,s);
    hed448_scalar_add(sum,sum,r);
    huint1024_store(sum,&signature[HED448_PUBLIC_KEY_SIZE],57);
    hsecure_zero(expanded,sizeof(expanded));
    hsecure_zero(prehash,sizeof(prehash));
    return true;
}

void hed448_sign_with_context(hed448_context_t *ctx,hed448_signature_t signature,const hed448_public_key_t pub,const hed448_secret_key_t secret,const void *message,size_t len,const uint8_t *context,size_t context_len)
{
    (void)hed448_sign_ex(ctx,signature,pub,secret,message,len,context,context_len,0);
}

bool hed448_sign_ph(hed448_context_t *ctx,hed448_signature_t signature,const hed448_public_key_t pub,const hed448_secret_key_t secret,const void *message,size_t len,const uint8_t *context,size_t context_len)
{
    return hed448_sign_ex(ctx,signature,pub,secret,message,len,context,context_len,1);
}

void hed448_sign(hed448_context_t *ctx,hed448_signature_t signature,const hed448_public_key_t pub,const hed448_secret_key_t secret,const void *message,size_t len)
{
    hed448_sign_with_context(ctx,signature,pub,secret,message,len,NULL,0);
}

/*
 * Ed448/Ed448ph验签核心。phflag为1时对消息做SHAKE256(m,64)预哈希。
 */
static bool hed448_verify_ex(hed448_context_t *ctx,const hed448_signature_t signature,const hed448_public_key_t pub,const void *message,size_t len,const uint8_t *context,size_t context_len,uint8_t phflag)
{
    uint8_t *hash=NULL;
    uint8_t *encoded_lhs=NULL;
    uint8_t *encoded_rhs=NULL;
    uint8_t prehash[64];
    const uint8_t *m=(const uint8_t *)message;
    size_t mlen=len;
    hed448_point_t *a=NULL;
    hed448_point_t *b=NULL;
    hed448_point_t *r_point=NULL;
    hed448_point_t *lhs=NULL;
    huint1024_t *s=NULL;
    huint1024_t *k=NULL;
    huint1024_t *l=NULL;
    hsha3_shake256_context_t shake;

    if((ctx==NULL) || (signature==NULL) || (pub==NULL))
    {
        return false;
    }
    if((len>0) && (message==NULL))
    {
        return false;
    }
    if((context_len>0) && (context==NULL))
    {
        return false;
    }
    if(context_len>HED448_CONTEXT_MAX_SIZE)
    {
        return false;
    }
    if(phflag!=0)
    {
        hsha3_shake256_context_t ph;
        hsha3_shake256_starts(&ph);
        hsha3_shake256_update(&ph,message,len);
        hsha3_shake256_finish(&ph,prehash,sizeof(prehash));
        m=prehash;
        mlen=sizeof(prehash);
    }
    hash=(uint8_t *)ctx->encoded;
    encoded_lhs=ctx->encoded[0];
    encoded_rhs=ctx->encoded[1];
    a=&ctx->points[0];
    r_point=&ctx->points[1];
    b=&ctx->points[2];
    lhs=&ctx->points[3];
    s=&ctx->scalars[0];
    k=&ctx->scalars[1];
    l=&ctx->scalars[2];

    if(!hed448_point_decode(a,pub))
    {
        return false;
    }

    if(!hed448_point_decode(r_point,signature))
    {
        return false;
    }

    huint1024_load(s,&signature[HED448_PUBLIC_KEY_SIZE],57);
    huint1024_load_be(l,hed448_l_be,sizeof(hed448_l_be));
    if(huint1024_compare(s,l)>=0)
    {
        return false;
    }

    hed448_shake_init(&shake,phflag,context,context_len);
    hsha3_shake256_update(&shake,signature,HED448_PUBLIC_KEY_SIZE);
    hsha3_shake256_update(&shake,pub,HED448_PUBLIC_KEY_SIZE);
    if(mlen>0)
    {
        hsha3_shake256_update(&shake,m,mlen);
    }
    hsha3_shake256_finish(&shake,hash,114);
    hed448_hash_to_scalar(k,hash);

    hed448_base_point(b);
    hed448_point_mul(lhs,b,s);
    if(!hed448_point_encode(encoded_lhs,lhs))
    {
        hsecure_zero(prehash,sizeof(prehash));
        return false;
    }
    hed448_point_mul(b,a,k);
    hed448_point_add(a,r_point,b);
    if(!hed448_point_encode(encoded_rhs,a))
    {
        hsecure_zero(prehash,sizeof(prehash));
        return false;
    }

    hsecure_zero(prehash,sizeof(prehash));
    return hconstant_time_memcmp(encoded_lhs,encoded_rhs,HED448_PUBLIC_KEY_SIZE)==0;
}

bool hed448_verify_with_context(hed448_context_t *ctx,const hed448_signature_t signature,const hed448_public_key_t pub,const void *message,size_t len,const uint8_t *context,size_t context_len)
{
    return hed448_verify_ex(ctx,signature,pub,message,len,context,context_len,0);
}

bool hed448_verify_ph(hed448_context_t *ctx,const hed448_signature_t signature,const hed448_public_key_t pub,const void *message,size_t len,const uint8_t *context,size_t context_len)
{
    return hed448_verify_ex(ctx,signature,pub,message,len,context,context_len,1);
}

bool hed448_verify(hed448_context_t *ctx,const hed448_signature_t signature,const hed448_public_key_t pub,const void *message,size_t len)
{
    return hed448_verify_with_context(ctx,signature,pub,message,len,NULL,0);
}
