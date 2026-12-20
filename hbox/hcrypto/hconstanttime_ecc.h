/***************************************************************
 * Name:      hconstanttime_ecc.h
 * Purpose:   声明纯可移植C的常量时间素域椭圆曲线与模运算内部实现
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-20
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HCONSTANTTIME_ECC_H__
#define __HCONSTANTTIME_ECC_H__
#include "hconstanttime.h"
#include "hsecurezero.h"
#include "string.h"

/*
 * 本文件仅提供内部静态实现,不新增公共符号。
 * 采用固定窗口最大宽度、64位字运算与32位半字乘法,避免__int128依赖。
 * 素域运算使用Montgomery乘法,点乘使用固定次数的double-and-add-always
 * 与分支无关掩码选择;所有中间坐标与标量相关临时数据在返回前清零。
 */

#define HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS (10)

typedef struct hct_u128 hct_u128_t;
struct hct_u128
{
    uint64_t low;
    uint64_t high;
};

typedef struct hct_mont_ctx hct_mont_ctx_t;
struct hct_mont_ctx
{
    uint64_t mod[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    uint64_t one[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    uint64_t one_mont[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    uint64_t r2[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    uint64_t n0inv;
    size_t digits;
};

typedef struct hct_point hct_point_t;
struct hct_point
{
    uint64_t x[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    uint64_t y[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    uint64_t z[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
};

typedef struct hct_curve_ctx hct_curve_ctx_t;
struct hct_curve_ctx
{
    hct_mont_ctx_t p;
    uint64_t a_mont[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
};

#if HCRYPTO_ENABLE_INTERNAL_TEST_API
extern void hcrypto_constant_time_test_count_inc(unsigned int id);
#define HCRYPTO_CT_TEST_INC(id) hcrypto_constant_time_test_count_inc(id)
#else
#define HCRYPTO_CT_TEST_INC(id) ((void)0)
#endif

static inline hct_u128_t hct_mul64(uint64_t left,uint64_t right)
{
    hct_u128_t result;
    uint64_t left_low=left&0xffffffffu;
    uint64_t left_high=left>>32;
    uint64_t right_low=right&0xffffffffu;
    uint64_t right_high=right>>32;
    uint64_t product_low=left_low*right_low;
    uint64_t product_mid1=left_low*right_high;
    uint64_t product_mid2=left_high*right_low;
    uint64_t product_high=left_high*right_high;
    uint64_t middle=(product_low>>32)+(product_mid1&0xffffffffu)+(product_mid2&0xffffffffu);

    result.low=(product_low&0xffffffffu)|(middle<<32);
    result.high=product_high+(product_mid1>>32)+(product_mid2>>32)+(middle>>32);
    return result;
}

static inline uint64_t hct_add_word(uint64_t left,uint64_t right,uint64_t carry_in,uint64_t *result)
{
    uint64_t sum=left+right;
    uint64_t carry=(sum<left);
    uint64_t total=sum+carry_in;
    carry|=(total<sum);
    *result=total;
    return carry;
}

static inline uint64_t hct_sub_word(uint64_t left,uint64_t right,uint64_t borrow_in,uint64_t *result)
{
    uint64_t difference=left-right;
    uint64_t borrow=(left<right);
    uint64_t total=difference-borrow_in;
    borrow|=(difference<borrow_in);
    *result=total;
    return borrow;
}

static inline uint64_t hct_mp_add(uint64_t *result,const uint64_t *left,const uint64_t *right,size_t digits)
{
    uint64_t carry=0;
    for(size_t i=0;i<digits;i++)
    {
        carry=hct_add_word(left[i],right[i],carry,&result[i]);
    }
    return carry;
}

static inline uint64_t hct_mp_sub(uint64_t *result,const uint64_t *left,const uint64_t *right,size_t digits)
{
    uint64_t borrow=0;
    for(size_t i=0;i<digits;i++)
    {
        borrow=hct_sub_word(left[i],right[i],borrow,&result[i]);
    }
    return borrow;
}

static inline void hct_mp_copy(uint64_t *result,const uint64_t *source,size_t digits)
{
    for(size_t i=0;i<digits;i++)
    {
        result[i]=source[i];
    }
}

static inline void hct_mp_zero(uint64_t *result,size_t digits)
{
    for(size_t i=0;i<digits;i++)
    {
        result[i]=0;
    }
}

static inline uint64_t hct_mp_is_zero(const uint64_t *value,size_t digits)
{
    uint64_t aggregate=0;
    for(size_t i=0;i<digits;i++)
    {
        aggregate|=value[i];
    }
    return hconstant_time_is_zero_u64(aggregate);
}

static inline uint64_t hct_mp_equal(const uint64_t *left,const uint64_t *right,size_t digits)
{
    uint64_t aggregate=0;
    for(size_t i=0;i<digits;i++)
    {
        aggregate|=(left[i]^right[i]);
    }
    return hconstant_time_is_zero_u64(aggregate);
}

static inline void hct_mp_select(uint64_t *result,uint64_t mask,const uint64_t *if_true,const uint64_t *if_false,size_t digits)
{
    for(size_t i=0;i<digits;i++)
    {
        result[i]=hconstant_time_select_u64(mask,if_true[i],if_false[i]);
    }
}

static inline void hct_mod_add(uint64_t *result,const uint64_t *left,const uint64_t *right,const uint64_t *mod,size_t digits)
{
    uint64_t sum[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    uint64_t difference[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    uint64_t carry=hct_mp_add(sum,left,right,digits);
    uint64_t borrow=hct_mp_sub(difference,sum,mod,digits);
    uint64_t subtract=(uint64_t)((carry!=0)||(borrow==0));
    uint64_t mask=hconstant_time_mask_u64(subtract);
    hct_mp_select(result,mask,difference,sum,digits);
    hsecure_zero(sum,sizeof(sum));
    hsecure_zero(difference,sizeof(difference));
}

static inline void hct_mod_sub(uint64_t *result,const uint64_t *left,const uint64_t *right,const uint64_t *mod,size_t digits)
{
    uint64_t difference[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    uint64_t added[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    uint64_t borrow=hct_mp_sub(difference,left,right,digits);
    hct_mp_add(added,difference,mod,digits);
    uint64_t mask=hconstant_time_mask_u64(borrow);
    hct_mp_select(result,mask,added,difference,digits);
    hsecure_zero(difference,sizeof(difference));
    hsecure_zero(added,sizeof(added));
}

static inline void hct_mont_mul(uint64_t *result,const uint64_t *left,const uint64_t *right,const hct_mont_ctx_t *ctx)
{
    size_t digits=ctx->digits;
    uint64_t product[2*HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS+1];
    uint64_t difference[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    memset(product,0,sizeof(product));

    for(size_t i=0;i<digits;i++)
    {
        uint64_t carry=0;
        for(size_t j=0;j<digits;j++)
        {
            hct_u128_t multiplication=hct_mul64(left[i],right[j]);
            uint64_t low=multiplication.low+product[i+j];
            uint64_t carry_low=(low<multiplication.low);
            uint64_t total=low+carry;
            uint64_t carry_total=(total<low);
            product[i+j]=total;
            carry=multiplication.high+carry_low+carry_total;
        }
        product[i+digits]=carry;
    }

    for(size_t i=0;i<digits;i++)
    {
        uint64_t factor=product[i]*ctx->n0inv;
        uint64_t carry=0;
        for(size_t j=0;j<digits;j++)
        {
            hct_u128_t multiplication=hct_mul64(factor,ctx->mod[j]);
            uint64_t low=multiplication.low+product[i+j];
            uint64_t carry_low=(low<multiplication.low);
            uint64_t total=low+carry;
            uint64_t carry_total=(total<low);
            product[i+j]=total;
            carry=multiplication.high+carry_low+carry_total;
        }
        uint64_t propagate=carry;
        for(size_t k=i+digits;k<=2*digits;k++)
        {
            uint64_t total=product[k]+propagate;
            propagate=(total<product[k]);
            product[k]=total;
        }
    }

    uint64_t extra=product[2*digits];
    uint64_t borrow=hct_mp_sub(difference,product+digits,ctx->mod,digits);
    uint64_t subtract=(uint64_t)((extra!=0)||(borrow==0));
    uint64_t mask=hconstant_time_mask_u64(subtract);
    hct_mp_select(result,mask,difference,product+digits,digits);
    hsecure_zero(product,sizeof(product));
    hsecure_zero(difference,sizeof(difference));
}

static inline void hct_mont_ctx_init(hct_mont_ctx_t *ctx,const uint64_t *mod,size_t digits)
{
    memset(ctx,0,sizeof(*ctx));
    ctx->digits=digits;
    hct_mp_copy(ctx->mod,mod,digits);
    ctx->one[0]=1;

    uint64_t inverse=1;
    for(unsigned int i=0;i<6;i++)
    {
        inverse*=(uint64_t)2-(mod[0]*inverse);
    }
    ctx->n0inv=(uint64_t)0-inverse;

    size_t width=digits*64;
    uint64_t value[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    hct_mp_zero(value,digits);
    value[0]=1;
    for(size_t i=0;i<width;i++)
    {
        hct_mod_add(value,value,value,mod,digits);
    }
    hct_mp_copy(ctx->one_mont,value,digits);
    for(size_t i=0;i<width;i++)
    {
        hct_mod_add(value,value,value,mod,digits);
    }
    hct_mp_copy(ctx->r2,value,digits);
    hsecure_zero(value,sizeof(value));
}

static inline void hct_to_mont(uint64_t *result,const uint64_t *value,const hct_mont_ctx_t *ctx)
{
    hct_mont_mul(result,value,ctx->r2,ctx);
}

static inline void hct_from_mont(uint64_t *result,const uint64_t *value,const hct_mont_ctx_t *ctx)
{
    hct_mont_mul(result,value,ctx->one,ctx);
}

static inline void hct_fe_add(uint64_t *result,const uint64_t *left,const uint64_t *right,const hct_curve_ctx_t *ctx)
{
    hct_mod_add(result,left,right,ctx->p.mod,ctx->p.digits);
}

static inline void hct_fe_sub(uint64_t *result,const uint64_t *left,const uint64_t *right,const hct_curve_ctx_t *ctx)
{
    hct_mod_sub(result,left,right,ctx->p.mod,ctx->p.digits);
}

static inline void hct_fe_mul(uint64_t *result,const uint64_t *left,const uint64_t *right,const hct_curve_ctx_t *ctx)
{
    hct_mont_mul(result,left,right,&ctx->p);
}

static inline void hct_fe_sqr(uint64_t *result,const uint64_t *value,const hct_curve_ctx_t *ctx)
{
    hct_mont_mul(result,value,value,&ctx->p);
}

static inline void hct_point_zero(hct_point_t *point,size_t digits)
{
    hct_mp_zero(point->x,digits);
    hct_mp_zero(point->y,digits);
    hct_mp_zero(point->z,digits);
}

static inline void hct_point_select(hct_point_t *result,uint64_t mask,const hct_point_t *if_true,const hct_point_t *if_false,size_t digits)
{
    hct_mp_select(result->x,mask,if_true->x,if_false->x,digits);
    hct_mp_select(result->y,mask,if_true->y,if_false->y,digits);
    hct_mp_select(result->z,mask,if_true->z,if_false->z,digits);
}

static inline uint64_t hct_fe_is_zero(const uint64_t *value,const hct_curve_ctx_t *ctx)
{
    return hct_mp_is_zero(value,ctx->p.digits);
}

static inline void hct_point_double(hct_point_t *result,const hct_point_t *point,const hct_curve_ctx_t *ctx)
{
    size_t digits=ctx->p.digits;
    uint64_t xx[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    uint64_t yy[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    uint64_t yyyy[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    uint64_t zz[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    uint64_t zz2[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    uint64_t az4[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    uint64_t xyy[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    uint64_t s[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    uint64_t m[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    uint64_t t[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    uint64_t x3[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    uint64_t y3[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    uint64_t z3[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    uint64_t yy8[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];

    hct_fe_sqr(xx,point->x,ctx);
    hct_fe_sqr(yy,point->y,ctx);
    hct_fe_sqr(yyyy,yy,ctx);
    hct_fe_sqr(zz,point->z,ctx);
    hct_fe_sqr(zz2,zz,ctx);
    hct_fe_mul(az4,ctx->a_mont,zz2,ctx);

    hct_fe_mul(xyy,point->x,yy,ctx);
    hct_fe_add(s,xyy,xyy,ctx);
    hct_fe_add(s,s,s,ctx);

    hct_fe_add(m,xx,xx,ctx);
    hct_fe_add(m,m,xx,ctx);
    hct_fe_add(m,m,az4,ctx);

    hct_fe_sqr(x3,m,ctx);
    hct_fe_add(t,s,s,ctx);
    hct_fe_sub(x3,x3,t,ctx);

    hct_fe_sub(t,s,x3,ctx);
    hct_fe_mul(t,m,t,ctx);
    hct_fe_add(yy8,yyyy,yyyy,ctx);
    hct_fe_add(yy8,yy8,yy8,ctx);
    hct_fe_add(yy8,yy8,yy8,ctx);
    hct_fe_sub(y3,t,yy8,ctx);

    hct_fe_mul(z3,point->y,point->z,ctx);
    hct_fe_add(z3,z3,z3,ctx);

    uint64_t infinity=hct_fe_is_zero(z3,ctx);
    uint64_t mask=hconstant_time_mask_u64(infinity);
    /*
     * 无穷远点统一编码为(0,0,0),避免携带非规范坐标。
     */
    {
        uint64_t zero[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
        hct_mp_zero(zero,digits);
        hct_mp_select(result->x,mask,zero,x3,digits);
        hct_mp_select(result->y,mask,zero,y3,digits);
        hct_mp_select(result->z,mask,zero,z3,digits);
        hsecure_zero(zero,sizeof(zero));
    }
    hsecure_zero(xx,sizeof(xx));
    hsecure_zero(yy,sizeof(yy));
    hsecure_zero(yyyy,sizeof(yyyy));
    hsecure_zero(zz,sizeof(zz));
    hsecure_zero(zz2,sizeof(zz2));
    hsecure_zero(az4,sizeof(az4));
    hsecure_zero(xyy,sizeof(xyy));
    hsecure_zero(s,sizeof(s));
    hsecure_zero(m,sizeof(m));
    hsecure_zero(t,sizeof(t));
    hsecure_zero(x3,sizeof(x3));
    hsecure_zero(y3,sizeof(y3));
    hsecure_zero(z3,sizeof(z3));
    hsecure_zero(yy8,sizeof(yy8));
}

static inline void hct_point_add(hct_point_t *result,const hct_point_t *p1,const hct_point_t *p2,const hct_curve_ctx_t *ctx)
{
    size_t digits=ctx->p.digits;
    uint64_t z1z1[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    uint64_t z2z2[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    uint64_t u1[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    uint64_t u2[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    uint64_t s1[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    uint64_t s2[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    uint64_t h[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    uint64_t i2[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    uint64_t j[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    uint64_t rdiff[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    uint64_t r2[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    uint64_t v[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    uint64_t x3[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    uint64_t y3[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    uint64_t z3[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    uint64_t t1[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    uint64_t t2[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    hct_point_t generic;
    hct_point_t doubled;
    hct_point_t infinity;
    hct_point_t temporary;

    hct_fe_sqr(z1z1,p1->z,ctx);
    hct_fe_sqr(z2z2,p2->z,ctx);
    hct_fe_mul(u1,p1->x,z2z2,ctx);
    hct_fe_mul(u2,p2->x,z1z1,ctx);
    hct_fe_mul(t1,p2->z,z2z2,ctx);
    hct_fe_mul(s1,p1->y,t1,ctx);
    hct_fe_mul(t1,p1->z,z1z1,ctx);
    hct_fe_mul(s2,p2->y,t1,ctx);
    hct_fe_sub(h,u2,u1,ctx);
    hct_fe_sub(rdiff,s2,s1,ctx);

    hct_fe_sqr(i2,h,ctx);
    hct_fe_add(i2,i2,i2,ctx);
    hct_fe_add(i2,i2,i2,ctx);
    hct_fe_mul(j,h,i2,ctx);
    hct_fe_add(r2,rdiff,rdiff,ctx);
    hct_fe_mul(v,u1,i2,ctx);

    hct_fe_sqr(x3,r2,ctx);
    hct_fe_sub(x3,x3,j,ctx);
    hct_fe_add(t1,v,v,ctx);
    hct_fe_sub(x3,x3,t1,ctx);

    hct_fe_sub(t1,v,x3,ctx);
    hct_fe_mul(t1,r2,t1,ctx);
    hct_fe_mul(t2,s1,j,ctx);
    hct_fe_add(t2,t2,t2,ctx);
    hct_fe_sub(y3,t1,t2,ctx);

    hct_fe_add(t1,p1->z,p2->z,ctx);
    hct_fe_sqr(t1,t1,ctx);
    hct_fe_sub(t1,t1,z1z1,ctx);
    hct_fe_sub(t1,t1,z2z2,ctx);
    hct_fe_mul(z3,t1,h,ctx);

    hct_mp_copy(generic.x,x3,digits);
    hct_mp_copy(generic.y,y3,digits);
    hct_mp_copy(generic.z,z3,digits);

    hct_point_double(&doubled,p1,ctx);
    hct_point_zero(&infinity,digits);

    uint64_t h_zero=hct_fe_is_zero(h,ctx);
    uint64_t r_zero=hct_fe_is_zero(rdiff,ctx);
    uint64_t same=h_zero&r_zero;
    uint64_t opposite=h_zero&(r_zero^1u);
    hct_point_select(&temporary,hconstant_time_mask_u64(same),&doubled,&generic,digits);
    hct_point_select(&temporary,hconstant_time_mask_u64(opposite),&infinity,&temporary,digits);
    uint64_t p1_inf=hct_fe_is_zero(p1->z,ctx);
    uint64_t p2_inf=hct_fe_is_zero(p2->z,ctx);
    hct_point_select(&temporary,hconstant_time_mask_u64(p1_inf),p2,&temporary,digits);
    hct_point_select(&temporary,hconstant_time_mask_u64(p2_inf),p1,&temporary,digits);
    *result=temporary;

    hsecure_zero(z1z1,sizeof(z1z1));
    hsecure_zero(z2z2,sizeof(z2z2));
    hsecure_zero(u1,sizeof(u1));
    hsecure_zero(u2,sizeof(u2));
    hsecure_zero(s1,sizeof(s1));
    hsecure_zero(s2,sizeof(s2));
    hsecure_zero(h,sizeof(h));
    hsecure_zero(i2,sizeof(i2));
    hsecure_zero(j,sizeof(j));
    hsecure_zero(rdiff,sizeof(rdiff));
    hsecure_zero(r2,sizeof(r2));
    hsecure_zero(v,sizeof(v));
    hsecure_zero(x3,sizeof(x3));
    hsecure_zero(y3,sizeof(y3));
    hsecure_zero(z3,sizeof(z3));
    hsecure_zero(t1,sizeof(t1));
    hsecure_zero(t2,sizeof(t2));
    hsecure_zero(&generic,sizeof(generic));
    hsecure_zero(&doubled,sizeof(doubled));
    hsecure_zero(&infinity,sizeof(infinity));
    hsecure_zero(&temporary,sizeof(temporary));
}

static inline void hct_ecc_curve_init(hct_curve_ctx_t *ctx,const uint64_t *p,const uint64_t *a_inv,size_t digits)
{
    memset(ctx,0,sizeof(*ctx));
    hct_mont_ctx_init(&ctx->p,p,digits);
    uint64_t a[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    uint64_t zero[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    hct_mp_zero(zero,digits);
    hct_mod_sub(a,zero,a_inv,p,digits);
    hct_to_mont(ctx->a_mont,a,&ctx->p);
    hsecure_zero(a,sizeof(a));
    hsecure_zero(zero,sizeof(zero));
}

static inline void hct_mp_sub_small(uint64_t *result,const uint64_t *value,uint64_t small_value,size_t digits)
{
    uint64_t borrow=small_value;
    for(size_t i=0;i<digits;i++)
    {
        uint64_t difference=value[i]-borrow;
        borrow=(value[i]<borrow);
        result[i]=difference;
    }
}

static inline void hct_mont_inv(uint64_t *result,const uint64_t *value,const hct_mont_ctx_t *ctx)
{
    size_t digits=ctx->digits;
    uint64_t exponent[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    uint64_t base[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    uint64_t accumulator[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    uint64_t squared[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    uint64_t multiplied[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];

    hct_mp_sub_small(exponent,ctx->mod,2,digits);
    hct_mp_copy(base,value,digits);
    hct_mp_copy(accumulator,ctx->one_mont,digits);
    for(size_t bit=digits*64;bit>0;bit--)
    {
        size_t index=bit-1;
        uint64_t condition=(exponent[index/64]>>(index%64))&1u;
        hct_mont_mul(squared,accumulator,accumulator,ctx);
        hct_mont_mul(multiplied,squared,base,ctx);
        hct_mp_select(accumulator,hconstant_time_mask_u64(condition),multiplied,squared,digits);
    }
    hct_mp_copy(result,accumulator,digits);
    hsecure_zero(exponent,sizeof(exponent));
    hsecure_zero(base,sizeof(base));
    hsecure_zero(accumulator,sizeof(accumulator));
    hsecure_zero(squared,sizeof(squared));
    hsecure_zero(multiplied,sizeof(multiplied));
}

/*
 * 常量时间素域标量乘:result = scalar * (px,py)。
 * 标量按小端64位字数组传入,固定处理bits位(double-and-add-always),
 * 使用分支无关掩码选择;initialz非空时作为初始雅可比Z随机化因子。
 * 返回1表示结果为非无穷远点,0表示无穷远点(输出清零)。
 */
static inline int hct_ecc_scalar_mul(const uint64_t *p,const uint64_t *a_inv,size_t digits,size_t bits,
                                     const uint64_t *px,const uint64_t *py,const uint64_t *scalar,
                                     const uint64_t *initialz,uint64_t *rx,uint64_t *ry)
{
    if((p==NULL)||(a_inv==NULL)||(px==NULL)||(py==NULL)||(scalar==NULL)||(rx==NULL)||(ry==NULL)
            ||(digits==0)||(digits>HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS)||(bits>digits*64))
    {
        if(rx!=NULL)
        {
            memset(rx,0,digits*sizeof(uint64_t));
        }
        if(ry!=NULL)
        {
            memset(ry,0,digits*sizeof(uint64_t));
        }
        return 0;
    }
    HCRYPTO_CT_TEST_INC(1);
    hct_curve_ctx_t ctx;
    hct_point_t base;
    hct_point_t accumulator;
    hct_point_t doubled;
    hct_point_t added;
    hct_point_t temporary;
    uint64_t x_m[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    uint64_t y_m[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    uint64_t z_m[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    uint64_t z2[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    uint64_t z3[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    uint64_t z_inv[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    uint64_t z_inv2[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    uint64_t z_inv3[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    uint64_t affine_x[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    uint64_t affine_y[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];

    hct_ecc_curve_init(&ctx,p,a_inv,digits);
    hct_point_zero(&accumulator,digits);
    hct_to_mont(x_m,px,&ctx.p);
    hct_to_mont(y_m,py,&ctx.p);
    if(initialz!=NULL)
    {
        uint64_t is_zero=hct_mp_is_zero(initialz,digits);
        uint64_t one_mask=hconstant_time_mask_u64(is_zero);
        hct_mp_select(z_m,one_mask,ctx.p.one,initialz,digits);
        hct_to_mont(z_m,z_m,&ctx.p);
    }
    else
    {
        hct_mp_copy(z_m,ctx.p.one_mont,digits);
    }
    hct_fe_sqr(z2,z_m,&ctx);
    hct_fe_mul(z3,z2,z_m,&ctx);
    hct_fe_mul(base.x,x_m,z2,&ctx);
    hct_fe_mul(base.y,y_m,z3,&ctx);
    hct_mp_copy(base.z,z_m,digits);

    for(size_t bit=bits;bit>0;bit--)
    {
        size_t index=bit-1;
        uint64_t bit_value=(scalar[index/64]>>(index%64))&1u;
        hct_point_double(&doubled,&accumulator,&ctx);
        hct_point_add(&added,&doubled,&base,&ctx);
        hct_point_select(&accumulator,hconstant_time_mask_u64(bit_value),&added,&doubled,digits);
    }

    uint64_t infinity=hct_fe_is_zero(accumulator.z,&ctx);
    hct_mont_inv(z_inv,accumulator.z,&ctx.p);
    hct_fe_sqr(z_inv2,z_inv,&ctx);
    hct_fe_mul(z_inv3,z_inv2,z_inv,&ctx);
    hct_fe_mul(affine_x,accumulator.x,z_inv2,&ctx);
    hct_fe_mul(affine_y,accumulator.y,z_inv3,&ctx);
    hct_from_mont(rx,affine_x,&ctx.p);
    hct_from_mont(ry,affine_y,&ctx.p);
    uint64_t zero[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    hct_mp_zero(zero,digits);
    uint64_t infinity_mask=hconstant_time_mask_u64(infinity);
    hct_mp_select(rx,infinity_mask,zero,rx,digits);
    hct_mp_select(ry,infinity_mask,zero,ry,digits);

    hsecure_zero(&ctx,sizeof(ctx));
    hsecure_zero(&base,sizeof(base));
    hsecure_zero(&accumulator,sizeof(accumulator));
    hsecure_zero(&doubled,sizeof(doubled));
    hsecure_zero(&added,sizeof(added));
    hsecure_zero(&temporary,sizeof(temporary));
    hsecure_zero(x_m,sizeof(x_m));
    hsecure_zero(y_m,sizeof(y_m));
    hsecure_zero(z_m,sizeof(z_m));
    hsecure_zero(z2,sizeof(z2));
    hsecure_zero(z3,sizeof(z3));
    hsecure_zero(z_inv,sizeof(z_inv));
    hsecure_zero(z_inv2,sizeof(z_inv2));
    hsecure_zero(z_inv3,sizeof(z_inv3));
    hsecure_zero(affine_x,sizeof(affine_x));
    hsecure_zero(affine_y,sizeof(affine_y));
    hsecure_zero(zero,sizeof(zero));
    return (int)(infinity^1u);
}

/*
 * 常量时间模乘/模逆,用于签名等秘密标量运算。
 */
static inline void hct_ecc_modmul(uint64_t *result,const uint64_t *left,const uint64_t *right,const uint64_t *mod,size_t digits)
{
    if((result==NULL)||(left==NULL)||(right==NULL)||(mod==NULL)||(digits==0)||(digits>HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS))
    {
        if((result!=NULL)&&(digits<=HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS))
        {
            memset(result,0,digits*sizeof(uint64_t));
        }
        return;
    }
    HCRYPTO_CT_TEST_INC(2);
    hct_mont_ctx_t ctx;
    uint64_t left_m[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    uint64_t right_m[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    uint64_t product_m[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    hct_mont_ctx_init(&ctx,mod,digits);
    hct_to_mont(left_m,left,&ctx);
    hct_to_mont(right_m,right,&ctx);
    hct_mont_mul(product_m,left_m,right_m,&ctx);
    hct_from_mont(result,product_m,&ctx);
    hsecure_zero(&ctx,sizeof(ctx));
    hsecure_zero(left_m,sizeof(left_m));
    hsecure_zero(right_m,sizeof(right_m));
    hsecure_zero(product_m,sizeof(product_m));
}

static inline void hct_ecc_modinv(uint64_t *result,const uint64_t *input,const uint64_t *mod,size_t digits)
{
    if((result==NULL)||(input==NULL)||(mod==NULL)||(digits==0)||(digits>HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS))
    {
        if((result!=NULL)&&(digits<=HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS))
        {
            memset(result,0,digits*sizeof(uint64_t));
        }
        return;
    }
    HCRYPTO_CT_TEST_INC(3);
    hct_mont_ctx_t ctx;
    uint64_t input_m[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    uint64_t inverse_m[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    hct_mont_ctx_init(&ctx,mod,digits);
    hct_to_mont(input_m,input,&ctx);
    hct_mont_inv(inverse_m,input_m,&ctx);
    hct_from_mont(result,inverse_m,&ctx);
    hsecure_zero(&ctx,sizeof(ctx));
    hsecure_zero(input_m,sizeof(input_m));
    hsecure_zero(inverse_m,sizeof(inverse_m));
}

/*
 * 常量时间大字节约减:将大端字节串按bit逐位折入mod。
 * 用于将哈希值/大整数常量时间约减到标量模数。
 */
static inline void hct_mod_reduce_be(uint64_t *result,const uint8_t *bytes,size_t bytes_length,const uint64_t *mod,size_t digits)
{
    uint64_t remainder[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    uint64_t difference[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    hct_mp_zero(remainder,digits);
    for(size_t i=0;i<bytes_length;i++)
    {
        for(unsigned int bit=0;bit<8;bit++)
        {
            uint64_t carry=(uint64_t)((bytes[i]>>(7-bit))&1u);
            for(size_t j=0;j<digits;j++)
            {
                uint64_t next=remainder[j]>>63;
                remainder[j]=(remainder[j]<<1)|carry;
                carry=next;
            }
            uint64_t borrow=hct_mp_sub(difference,remainder,mod,digits);
            uint64_t subtract=(uint64_t)((carry!=0)||(borrow==0));
            uint64_t mask=hconstant_time_mask_u64(subtract);
            hct_mp_select(remainder,mask,difference,remainder,digits);
        }
    }
    hct_mp_copy(result,remainder,digits);
    hsecure_zero(remainder,sizeof(remainder));
    hsecure_zero(difference,sizeof(difference));
}

static inline void hct_mod_reduce_le(uint64_t *result,const uint8_t *bytes,size_t bytes_length,const uint64_t *mod,size_t digits)
{
    uint64_t remainder[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    uint64_t difference[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    hct_mp_zero(remainder,digits);
    for(size_t i=0;i<bytes_length;i++)
    {
        uint8_t value=bytes[bytes_length-1-i];
        for(unsigned int bit=0;bit<8;bit++)
        {
            uint64_t carry=(uint64_t)((value>>(7-bit))&1u);
            for(size_t j=0;j<digits;j++)
            {
                uint64_t next=remainder[j]>>63;
                remainder[j]=(remainder[j]<<1)|carry;
                carry=next;
            }
            uint64_t borrow=hct_mp_sub(difference,remainder,mod,digits);
            uint64_t subtract=(uint64_t)((carry!=0)||(borrow==0));
            uint64_t mask=hconstant_time_mask_u64(subtract);
            hct_mp_select(remainder,mask,difference,remainder,digits);
        }
    }
    hct_mp_copy(result,remainder,digits);
    hsecure_zero(remainder,sizeof(remainder));
    hsecure_zero(difference,sizeof(difference));
}

typedef struct hct_ed_point hct_ed_point_t;
struct hct_ed_point
{
    uint64_t x[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    uint64_t y[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    uint64_t z[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    uint64_t t[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
};

static inline void hct_ed_point_select(hct_ed_point_t *result,uint64_t mask,const hct_ed_point_t *if_true,const hct_ed_point_t *if_false,size_t digits)
{
    hct_mp_select(result->x,mask,if_true->x,if_false->x,digits);
    hct_mp_select(result->y,mask,if_true->y,if_false->y,digits);
    hct_mp_select(result->z,mask,if_true->z,if_false->z,digits);
    hct_mp_select(result->t,mask,if_true->t,if_false->t,digits);
}

/*
 * 扩展Edwards坐标统一加法公式(与hed448_point_add一致),全部分支无关掩码。
 */
static inline void hct_ed_point_add(hct_ed_point_t *result,const hct_ed_point_t *left,const hct_ed_point_t *right,
                                    const uint64_t *d_mont,const hct_curve_ctx_t *ctx)
{
    uint64_t a[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    uint64_t b[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    uint64_t c[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    uint64_t d[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    uint64_t ax[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    uint64_t bx[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    uint64_t e[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    uint64_t f[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    uint64_t g[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    uint64_t h[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    hct_ed_point_t temporary;

    hct_fe_mul(a,left->x,right->x,ctx);
    hct_fe_mul(b,left->y,right->y,ctx);
    hct_fe_mul(c,left->t,right->t,ctx);
    hct_fe_mul(c,c,d_mont,ctx);
    hct_fe_mul(d,left->z,right->z,ctx);
    hct_fe_add(ax,left->x,left->y,ctx);
    hct_fe_add(bx,right->x,right->y,ctx);
    hct_fe_mul(e,ax,bx,ctx);
    hct_fe_sub(e,e,a,ctx);
    hct_fe_sub(e,e,b,ctx);
    hct_fe_sub(f,d,c,ctx);
    hct_fe_add(g,d,c,ctx);
    hct_fe_sub(h,b,a,ctx);
    hct_fe_mul(temporary.x,e,f,ctx);
    hct_fe_mul(temporary.y,g,h,ctx);
    hct_fe_mul(temporary.t,e,h,ctx);
    hct_fe_mul(temporary.z,f,g,ctx);
    *result=temporary;
    hsecure_zero(a,sizeof(a));
    hsecure_zero(b,sizeof(b));
    hsecure_zero(c,sizeof(c));
    hsecure_zero(d,sizeof(d));
    hsecure_zero(ax,sizeof(ax));
    hsecure_zero(bx,sizeof(bx));
    hsecure_zero(e,sizeof(e));
    hsecure_zero(f,sizeof(f));
    hsecure_zero(g,sizeof(g));
    hsecure_zero(h,sizeof(h));
    hsecure_zero(&temporary,sizeof(temporary));
}

/*
 * Ed448常量时间点乘(固定448位,扩展坐标,LSB-first double-and-add-always)。
 * 输入输出均为小端64位字数组,输入点可为任意射影坐标。
 */
static inline void hct_ed448_scalar_mul(const uint64_t *p,const uint64_t *scalar,
                                        const uint64_t *px,const uint64_t *py,const uint64_t *pz,const uint64_t *pt,
                                        uint64_t *rx,uint64_t *ry,uint64_t *rz,uint64_t *rt)
{
    size_t digits=7;
    HCRYPTO_CT_TEST_INC(1);
    hct_curve_ctx_t ctx;
    uint64_t d_normal[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    uint64_t d_mont[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    uint64_t small_value[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    uint64_t zero[HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];
    hct_ed_point_t base;
    hct_ed_point_t accumulator;
    hct_ed_point_t added;
    uint64_t output_fields[4][HCRYPTO_CONSTANT_TIME_ECC_MAX_DIGITS];

    memset(&ctx,0,sizeof(ctx));
    hct_mont_ctx_init(&ctx.p,p,digits);
    hct_mp_zero(zero,digits);
    hct_mp_zero(small_value,digits);
    small_value[0]=39081;
    /* d = -39081 mod p */
    hct_mod_sub(d_normal,zero,small_value,p,digits);
    hct_to_mont(d_mont,d_normal,&ctx.p);

    hct_to_mont(base.x,px,&ctx.p);
    hct_to_mont(base.y,py,&ctx.p);
    hct_to_mont(base.z,pz,&ctx.p);
    hct_to_mont(base.t,pt,&ctx.p);
    hct_mp_zero(accumulator.x,digits);
    hct_mp_copy(accumulator.y,ctx.p.one_mont,digits);
    hct_mp_copy(accumulator.z,ctx.p.one_mont,digits);
    hct_mp_zero(accumulator.t,digits);

    for(size_t i=0;i<448;i++)
    {
        uint64_t bit_value=(scalar[i/64]>>(i%64))&1u;
        hct_ed_point_add(&added,&accumulator,&base,d_mont,&ctx);
        hct_ed_point_select(&accumulator,hconstant_time_mask_u64(bit_value),&added,&accumulator,digits);
        hct_ed_point_add(&base,&base,&base,d_mont,&ctx);
    }
    hct_from_mont(output_fields[0],accumulator.x,&ctx.p);
    hct_from_mont(output_fields[1],accumulator.y,&ctx.p);
    hct_from_mont(output_fields[2],accumulator.z,&ctx.p);
    hct_from_mont(output_fields[3],accumulator.t,&ctx.p);
    for(size_t i=0;i<digits;i++)
    {
        rx[i]=output_fields[0][i];
        ry[i]=output_fields[1][i];
        rz[i]=output_fields[2][i];
        rt[i]=output_fields[3][i];
    }
    hsecure_zero(&ctx,sizeof(ctx));
    hsecure_zero(d_normal,sizeof(d_normal));
    hsecure_zero(d_mont,sizeof(d_mont));
    hsecure_zero(small_value,sizeof(small_value));
    hsecure_zero(zero,sizeof(zero));
    hsecure_zero(&base,sizeof(base));
    hsecure_zero(&accumulator,sizeof(accumulator));
    hsecure_zero(&added,sizeof(added));
    hsecure_zero(output_fields,sizeof(output_fields));
}

#endif // __HCONSTANTTIME_ECC_H__
