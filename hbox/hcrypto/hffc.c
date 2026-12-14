/***************************************************************
 * Name:      hffc.c
 * Purpose:   实现FFC(DSA/DH)参数生成与校验
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-13
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
/*
 * 本文件为hcrypto内部实现,由hcrypto.c统一包含。
 * 参考OpenSSL crypto/ffc/ffc_params_generate.c中的Miller-Rabin素数判定与
 * p=k*q+1形式的素数生成方式,使用hbignum(huint*)完成大数表示与加减乘除,
 * 素数判定中的模幂使用内部Montgomery乘法加速(纯软件、无外部依赖)。
 */
#include "hdsa.h"
#include "hdh.h"
#include "hbignum.h"
#include "hsecurezero.h"
#include "string.h"
#include "../hdefaults.h"

#define HFFC_MAX_BYTES              (1024)      /**< 最大素数字节数(8192位) */
#define HFFC_MONT_MAX_LIMBS         (HFFC_MAX_BYTES/4)
#define HFFC_Q_ROUNDS               (64)        /**< q的Miller-Rabin轮数 */
#define HFFC_P_ATTEMPTS             (8192)      /**< p候选尝试上限 */
#define HFFC_Q_ATTEMPTS             (8192)      /**< q候选尝试上限 */
#define HFFC_G_ATTEMPTS             (128)       /**< 生成元h尝试上限 */
#define HFFC_MR_FIXED_BASES         (12)        /**< 先使用的固定底数个数 */
#define HFFC_CHECK_ROUNDS           (64)        /**< 参数素数校验的Miller-Rabin轮数 */
#define HFFC_DSA_MIN_Q_BITS         (160)       /**< DSA/DH子群阶q的最小位数 */

/*
 * 小素数表,用于生成参数前的试除加速。
 */
static const uint16_t hffc_small_primes[]=
{
    3,5,7,11,13,17,19,23,29,31,37,41,43,47,53,59,61,67,71,73,
    79,83,89,97,101,103,107,109,113,127,131,137,139,149,151,157,
    163,167,173,179,181,191,193,197,199,211,223,227,229,233,239,
    241,251,257,263,269,271,277,281,283,293,307,311,313,317,331,
    337,347,349,353,359,367,373,379,383,389,397,401,409,419,421,
    431,433,439,443,449,457,461,463,467,479,487,491,499,503,509,
    521,523,541,547,557,563,569,571,577,587,593,599,601,607,613,
    617,619,631,641,643,647,653,659,661,673,677,683,691,701,709,
    719,727,733,739,743,751,757,761,769,773,787,797,809,811,821,
    823,827,829,839,853,857,859,863,877,881,883,887,907,911,919,
    929,937,941,947,953,967,971,977,983,991,997
};

/*
 * 固定底数,前若干个素数。固定底数可保证小参数(如测试用参数)判定结果
 * 与随机数无关,其余轮次使用随机底数。
 */
static const uint32_t hffc_mr_fixed_bases[HFFC_MR_FIXED_BASES]=
{
    2,3,5,7,11,13,17,19,23,29,31,37
};

/*
 * 素数判定结果。内部错误(如随机数源失败)必须与"合数"区分,
 * 避免把无法判定误判为合数。
 */
typedef enum
{
    HFFC_PRIMALITY_ERROR        = -1,       /**< 内部错误,无法判定 */
    HFFC_PRIMALITY_COMPOSITE    = 0,        /**< 合数 */
    HFFC_PRIMALITY_PRIME        = 1         /**< 素数 */
}   hffc_primality_t;

/*
 * 计算大端字节串的实际位长(忽略前导零)。
 */
static size_t hffc_bytes_bit_length(const uint8_t *bytes,size_t bytes_length)
{
    size_t offset=0;
    while((offset<bytes_length) && (bytes[offset]==0))
    {
        offset++;
    }
    if(offset==bytes_length)
    {
        return 0;
    }
    size_t bits=(bytes_length-offset)*8;
    uint8_t top=bytes[offset];
    while((top&0x80u)==0)
    {
        bits--;
        top<<=1;
    }
    return bits;
}

static bool hffc_bytes_mod_small(const uint8_t *bytes,size_t bytes_length,uint32_t mod,uint32_t *remainder)
{
    if((bytes==NULL) || (mod==0) || (remainder==NULL))
    {
        return false;
    }
    uint32_t current=0;
    for(size_t i=0; i<bytes_length; i++)
    {
        current=(current*256+bytes[i])%mod;
    }
    *remainder=current;
    return true;
}

static bool hffc_bytes_trial_division(const uint8_t *bytes,size_t bytes_length)
{
    for(size_t i=0; i<(sizeof(hffc_small_primes)/sizeof(hffc_small_primes[0])); i++)
    {
        uint32_t remainder=0;
        if(hffc_bytes_mod_small(bytes,bytes_length,hffc_small_primes[i],&remainder) && (remainder==0))
        {
            return false;
        }
    }
    return true;
}

/*
 * 通用大数辅助函数,limbs为小端32位数组。
 */
static void hffc_limbs_from_be(uint32_t *out,size_t limbs,const uint8_t *bytes,size_t bytes_length)
{
    memset(out,0,limbs*sizeof(uint32_t));
    size_t take=bytes_length;
    if(take>limbs*sizeof(uint32_t))
    {
        take=limbs*sizeof(uint32_t);
    }
    for(size_t i=0; i<take; i++)
    {
        size_t pos=i;
        out[pos/sizeof(uint32_t)]|=(uint32_t)bytes[bytes_length-1-i]<<((pos%sizeof(uint32_t))*8);
    }
}

static void hffc_limbs_to_be(const uint32_t *in,size_t limbs,uint8_t *bytes,size_t bytes_length)
{
    for(size_t i=0; i<bytes_length; i++)
    {
        size_t pos=bytes_length-1-i;
        size_t limb=pos/sizeof(uint32_t);
        bytes[i]=(uint8_t)((limb<limbs)?(in[limb]>>((pos%sizeof(uint32_t))*8)):0);
    }
}

static int hffc_limbs_compare(const uint32_t *a,const uint32_t *b,size_t limbs)
{
    for(size_t i=limbs; i>0; i--)
    {
        if(a[i-1]!=b[i-1])
        {
            return (a[i-1]>b[i-1])?1:-1;
        }
    }
    return 0;
}

static size_t hffc_limbs_bit_length(const uint32_t *value,size_t limbs)
{
    for(size_t i=limbs; i>0; i--)
    {
        if(value[i-1]!=0)
        {
            size_t bits=(i-1)*32;
            uint32_t v=value[i-1];
            while(v!=0)
            {
                bits++;
                v>>=1;
            }
            return bits;
        }
    }
    return 0;
}

static size_t hffc_limbs_ctz(const uint32_t *value,size_t limbs)
{
    for(size_t i=0; i<limbs; i++)
    {
        if(value[i]!=0)
        {
            uint32_t v=value[i];
            size_t bits=0;
            while((v&1u)==0)
            {
                bits++;
                v>>=1;
            }
            return i*32+bits;
        }
    }
    return limbs*32;
}

static bool hffc_limbs_bit(const uint32_t *value,size_t bit)
{
    return ((value[bit/32]>>(bit%32))&1u)!=0;
}

/*
 * value = (value*2 + bit) mod modulus,value < modulus。
 */
static void hffc_limbs_double_add_mod(uint32_t *value,size_t limbs,unsigned int bit,const uint32_t *modulus)
{
    uint32_t carry=bit;
    for(size_t i=0; i<limbs; i++)
    {
        uint64_t current=((uint64_t)value[i]<<1)|carry;
        value[i]=(uint32_t)current;
        carry=(uint32_t)(current>>32);
    }
    if((carry!=0) || (hffc_limbs_compare(value,modulus,limbs)>=0))
    {
        uint64_t borrow=0;
        for(size_t i=0; i<limbs; i++)
        {
            uint64_t current=(uint64_t)value[i]-(uint64_t)modulus[i]-borrow;
            value[i]=(uint32_t)current;
            borrow=(current>>63)&1;
        }
    }
}

/*
 * out = bytes mod modulus,用于将随机底数规约到[0,modulus)。
 */
static void hffc_limbs_mod_reduce(uint32_t *out,size_t limbs,const uint8_t *bytes,size_t bytes_length,const uint32_t *modulus)
{
    memset(out,0,limbs*sizeof(uint32_t));
    size_t bits=bytes_length*8;
    for(size_t index=0; index<bits; index++)
    {
        size_t bit_index=bits-1-index;
        unsigned int bit=(bytes[bytes_length-1-bit_index/8]>>(bit_index%8))&1u;
        hffc_limbs_double_add_mod(out,limbs,bit,modulus);
    }
}

static uint32_t hffc_inv32(uint32_t value)
{
    uint32_t x=value;
    for(unsigned int i=0; i<5; i++)
    {
        x*=2-value*x;
    }
    return x;
}

typedef struct
{
    size_t limbs;
    uint32_t modulus[HFFC_MONT_MAX_LIMBS];
    uint32_t n0inv;
    uint32_t rr[HFFC_MONT_MAX_LIMBS];       /**< R^2 mod N */
}   hffc_mont_t;

/*
 * Montgomery乘法,CIOS实现,out=a*b*R^-1 mod N。
 */
static void hffc_mont_mul(const hffc_mont_t *ctx,uint32_t *out,const uint32_t *a,const uint32_t *b)
{
    uint32_t t[HFFC_MONT_MAX_LIMBS+2];
    size_t limbs=ctx->limbs;
    memset(t,0,(limbs+2)*sizeof(uint32_t));
    for(size_t i=0; i<limbs; i++)
    {
        uint64_t carry=0;
        for(size_t j=0; j<limbs; j++)
        {
            uint64_t value=(uint64_t)t[j]+(uint64_t)a[j]*b[i]+carry;
            t[j]=(uint32_t)value;
            carry=value>>32;
        }
        uint64_t value=(uint64_t)t[limbs]+carry;
        t[limbs]=(uint32_t)value;
        t[limbs+1]=(uint32_t)(value>>32);

        uint32_t m=(uint32_t)((uint64_t)t[0]*ctx->n0inv);
        carry=0;
        for(size_t j=0; j<limbs; j++)
        {
            uint64_t value2=(uint64_t)t[j]+(uint64_t)m*ctx->modulus[j]+carry;
            if(j!=0)
            {
                t[j-1]=(uint32_t)value2;
            }
            carry=value2>>32;
        }
        value=(uint64_t)t[limbs]+carry;
        t[limbs-1]=(uint32_t)value;
        carry=value>>32;
        t[limbs]=(uint32_t)((uint64_t)t[limbs+1]+carry);
    }

    bool subtract=(t[limbs]!=0) || (hffc_limbs_compare(t,ctx->modulus,limbs)>=0);
    if(subtract)
    {
        uint64_t borrow=0;
        for(size_t i=0; i<limbs; i++)
        {
            uint64_t value=(uint64_t)t[i]-(uint64_t)ctx->modulus[i]-borrow;
            t[i]=(uint32_t)value;
            borrow=(value>>63)&1;
        }
    }
    memcpy(out,t,limbs*sizeof(uint32_t));
}

/*
 * 初始化Montgomery上下文,要求modulus为奇数。
 */
static bool hffc_mont_init(hffc_mont_t *ctx,const uint8_t *modulus_bytes,size_t modulus_length)
{
    if((ctx==NULL) || (modulus_bytes==NULL) || (modulus_length==0) || (modulus_length>HFFC_MAX_BYTES))
    {
        return false;
    }
    size_t limbs=(modulus_length+sizeof(uint32_t)-1)/sizeof(uint32_t);
    memset(ctx,0,sizeof(*ctx));
    ctx->limbs=limbs;
    hffc_limbs_from_be(ctx->modulus,limbs,modulus_bytes,modulus_length);
    if((ctx->modulus[0]&1u)==0)
    {
        return false;
    }
    ctx->n0inv=(uint32_t)(0u-hffc_inv32(ctx->modulus[0]));

    /*
     * rr = R^2 mod N,R=2^(32*limbs),通过从1开始连续倍加64*limbs次得到。
     */
    uint32_t r[HFFC_MONT_MAX_LIMBS];
    memset(r,0,sizeof(r));
    r[0]=1;
    for(size_t i=0; i<64*limbs; i++)
    {
        uint32_t carry=0;
        for(size_t j=0; j<limbs; j++)
        {
            uint32_t value=r[j];
            r[j]=(value<<1)|carry;
            carry=value>>31;
        }
        if((carry!=0) || (hffc_limbs_compare(r,ctx->modulus,limbs)>=0))
        {
            uint64_t borrow=0;
            for(size_t j=0; j<limbs; j++)
            {
                uint64_t value=(uint64_t)r[j]-(uint64_t)ctx->modulus[j]-borrow;
                r[j]=(uint32_t)value;
                borrow=(value>>63)&1;
            }
        }
    }
    memcpy(ctx->rr,r,limbs*sizeof(uint32_t));
    hsecure_zero(r,sizeof(r));
    return true;
}

/*
 * Montgomery域内求幂,base为普通大数(<R),指数为长度exp_length的大端字节。
 * out为转换回普通形式的结果。
 */
static bool hffc_mont_pow_limbs(const hffc_mont_t *ctx,uint32_t *out,const uint32_t *base,const uint8_t *exp,size_t exp_length)
{
    if((ctx==NULL) || (out==NULL) || (base==NULL) || (exp==NULL) || (exp_length==0))
    {
        return false;
    }
    size_t limbs=ctx->limbs;
    uint32_t base_mont[HFFC_MONT_MAX_LIMBS];
    uint32_t result[HFFC_MONT_MAX_LIMBS];
    uint32_t one[HFFC_MONT_MAX_LIMBS];
    uint32_t product[HFFC_MONT_MAX_LIMBS];
    uint32_t value[HFFC_MONT_MAX_LIMBS];

    hffc_mont_mul(ctx,base_mont,base,ctx->rr);
    memset(one,0,sizeof(one));
    one[0]=1;
    hffc_mont_mul(ctx,result,one,ctx->rr);

    size_t bits=exp_length*8;
    for(size_t index=0; index<bits; index++)
    {
        size_t bit_index=bits-1-index;
        unsigned int bit=(exp[exp_length-1-bit_index/8]>>(bit_index%8))&1u;
        hffc_mont_mul(ctx,product,result,result);
        memcpy(result,product,limbs*sizeof(uint32_t));
        if(bit!=0)
        {
            hffc_mont_mul(ctx,product,result,base_mont);
            memcpy(result,product,limbs*sizeof(uint32_t));
        }
    }
    /*
     * 转换回普通形式。
     */
    memset(value,0,sizeof(value));
    value[0]=1;
    hffc_mont_mul(ctx,out,result,value);

    hsecure_zero(base_mont,sizeof(base_mont));
    hsecure_zero(result,sizeof(result));
    hsecure_zero(one,sizeof(one));
    hsecure_zero(product,sizeof(product));
    hsecure_zero(value,sizeof(value));
    return true;
}

/*
 * 计算out = base^exp mod modulus,输出长度与modulus_length一致。
 */
static bool hffc_mod_pow(uint8_t *out,const uint8_t *base,size_t base_length,const uint8_t *exp,size_t exp_length,const uint8_t *modulus,size_t modulus_length)
{
    if((out==NULL) || (base==NULL) || (exp==NULL) || (modulus==NULL) || (base_length==0) || (exp_length==0) || (modulus_length==0))
    {
        return false;
    }
    hffc_mont_t ctx;
    uint32_t base_limbs[HFFC_MONT_MAX_LIMBS];
    uint32_t result[HFFC_MONT_MAX_LIMBS];
    if(!hffc_mont_init(&ctx,modulus,modulus_length))
    {
        hsecure_zero(&ctx,sizeof(ctx));
        return false;
    }
    hffc_limbs_from_be(base_limbs,ctx.limbs,base,base_length);
    bool ret=hffc_mont_pow_limbs(&ctx,result,base_limbs,exp,exp_length);
    if(ret)
    {
        hffc_limbs_to_be(result,ctx.limbs,out,modulus_length);
    }
    hsecure_zero(&ctx,sizeof(ctx));
    hsecure_zero(base_limbs,sizeof(base_limbs));
    hsecure_zero(result,sizeof(result));
    return ret;
}

/*
 * Miller-Rabin概率素数判定。随机底数获取失败时返回HFFC_PRIMALITY_ERROR,
 * 与合数区分,避免把无法判定当成合数。
 */
static hffc_primality_t hffc_is_prime(const uint8_t *bytes,size_t bytes_length,unsigned int rounds)
{
    if((bytes==NULL) || (bytes_length==0) || (bytes_length>HFFC_MAX_BYTES) || (rounds==0))
    {
        return HFFC_PRIMALITY_COMPOSITE;
    }
    if(bytes_length==1)
    {
        if(bytes[0]<2)
        {
            return HFFC_PRIMALITY_COMPOSITE;
        }
        if((bytes[0]==2) || (bytes[0]==3))
        {
            return HFFC_PRIMALITY_PRIME;
        }
    }
    hffc_mont_t ctx;
    if(!hffc_mont_init(&ctx,bytes,bytes_length))
    {
        hsecure_zero(&ctx,sizeof(ctx));
        return HFFC_PRIMALITY_COMPOSITE;
    }
    size_t limbs=ctx.limbs;
    uint32_t nm1[HFFC_MONT_MAX_LIMBS];
    uint32_t one[HFFC_MONT_MAX_LIMBS];
    uint32_t zero[HFFC_MONT_MAX_LIMBS];
    memset(zero,0,sizeof(zero));
    memset(one,0,sizeof(one));
    one[0]=1;
    if(hffc_limbs_compare(ctx.modulus,one,limbs)<=0)
    {
        hsecure_zero(&ctx,sizeof(ctx));
        hsecure_zero(nm1,sizeof(nm1));
        hsecure_zero(one,sizeof(one));
        hsecure_zero(zero,sizeof(zero));
        return HFFC_PRIMALITY_COMPOSITE;
    }
    if(hffc_limbs_compare(ctx.modulus,zero,limbs)==0)
    {
        hsecure_zero(&ctx,sizeof(ctx));
        hsecure_zero(nm1,sizeof(nm1));
        hsecure_zero(one,sizeof(one));
        hsecure_zero(zero,sizeof(zero));
        return HFFC_PRIMALITY_COMPOSITE;
    }
    /*
     * 奇数已由mont_init保证。这里构造n-1,n-1的2因子分解。
     */
    memcpy(nm1,ctx.modulus,limbs*sizeof(uint32_t));
    {
        uint64_t borrow=1;
        for(size_t i=0; i<limbs; i++)
        {
            uint64_t value=(uint64_t)nm1[i]-borrow;
            nm1[i]=(uint32_t)value;
            borrow=(value>>63)&1;
            if(borrow==0)
            {
                break;
            }
        }
    }
    uint32_t mont_one[HFFC_MONT_MAX_LIMBS];
    uint32_t mont_nm1[HFFC_MONT_MAX_LIMBS];
    uint32_t base[HFFC_MONT_MAX_LIMBS];
    uint32_t base_mont[HFFC_MONT_MAX_LIMBS];
    uint32_t result[HFFC_MONT_MAX_LIMBS];
    uint32_t product[HFFC_MONT_MAX_LIMBS];
    hffc_mont_mul(&ctx,mont_one,one,ctx.rr);
    hffc_mont_mul(&ctx,mont_nm1,nm1,ctx.rr);

    size_t s=hffc_limbs_ctz(nm1,limbs);
    size_t highest=hffc_limbs_bit_length(nm1,limbs);
    hffc_primality_t result_value=HFFC_PRIMALITY_PRIME;

    if(highest<=s)
    {
        result_value=HFFC_PRIMALITY_COMPOSITE;
        goto cleanup;
    }
    for(unsigned int round=0; round<rounds; round++)
    {
        bool witness=true;
        if(round<HFFC_MR_FIXED_BASES)
        {
            memset(base,0,sizeof(base));
            base[0]=hffc_mr_fixed_bases[round];
            if((hffc_limbs_compare(base,one,limbs)<=0) || (hffc_limbs_compare(base,nm1,limbs)>=0))
            {
                continue;
            }
        }
        else
        {
            uint8_t random_bytes[HFFC_MAX_BYTES];
            uint32_t nm3[HFFC_MONT_MAX_LIMBS];
            uint32_t reduced[HFFC_MONT_MAX_LIMBS];
            if(hgetrandom(random_bytes,bytes_length,0)!=(hgetrandom_ssize_t)bytes_length)
            {
                hsecure_zero(random_bytes,sizeof(random_bytes));
                result_value=HFFC_PRIMALITY_ERROR;
                break;
            }
            /*
             * base = (random mod (n-3)) + 2,保证2 <= base <= n-2。
             */
            memcpy(nm3,ctx.modulus,limbs*sizeof(uint32_t));
            {
                uint64_t borrow=3;
                for(size_t i=0; i<limbs; i++)
                {
                    uint64_t current=(uint64_t)nm3[i]-borrow;
                    nm3[i]=(uint32_t)current;
                    borrow=(current>>63)&1;
                    if(borrow==0)
                    {
                        break;
                    }
                }
            }
            hffc_limbs_mod_reduce(reduced,limbs,random_bytes,bytes_length,nm3);
            memcpy(base,reduced,limbs*sizeof(uint32_t));
            {
                uint64_t add=2;
                for(size_t i=0; (i<limbs) && (add!=0); i++)
                {
                    uint64_t current=(uint64_t)base[i]+add;
                    base[i]=(uint32_t)current;
                    add=current>>32;
                }
            }
            hsecure_zero(random_bytes,sizeof(random_bytes));
            hsecure_zero(nm3,sizeof(nm3));
            hsecure_zero(reduced,sizeof(reduced));
        }
        hffc_mont_mul(&ctx,base_mont,base,ctx.rr);
        if((hffc_limbs_compare(base_mont,mont_one,limbs)==0) || (hffc_limbs_compare(base_mont,mont_nm1,limbs)==0))
        {
            continue;
        }

        memcpy(result,mont_one,limbs*sizeof(uint32_t));
        for(size_t bit_index=highest; bit_index>s; bit_index--)
        {
            hffc_mont_mul(&ctx,product,result,result);
            memcpy(result,product,limbs*sizeof(uint32_t));
            if(hffc_limbs_bit(nm1,bit_index-1))
            {
                hffc_mont_mul(&ctx,product,result,base_mont);
                memcpy(result,product,limbs*sizeof(uint32_t));
            }
        }
        if((hffc_limbs_compare(result,mont_one,limbs)==0) || (hffc_limbs_compare(result,mont_nm1,limbs)==0))
        {
            continue;
        }
        for(size_t i=1; i<s; i++)
        {
            hffc_mont_mul(&ctx,product,result,result);
            memcpy(result,product,limbs*sizeof(uint32_t));
            if(hffc_limbs_compare(result,mont_nm1,limbs)==0)
            {
                witness=false;
                break;
            }
            if(hffc_limbs_compare(result,mont_one,limbs)==0)
            {
                break;
            }
        }
        if(witness)
        {
            result_value=HFFC_PRIMALITY_COMPOSITE;
            break;
        }
    }

cleanup:
    hsecure_zero(&ctx,sizeof(ctx));
    hsecure_zero(nm1,sizeof(nm1));
    hsecure_zero(one,sizeof(one));
    hsecure_zero(zero,sizeof(zero));
    hsecure_zero(mont_one,sizeof(mont_one));
    hsecure_zero(mont_nm1,sizeof(mont_nm1));
    hsecure_zero(base,sizeof(base));
    hsecure_zero(base_mont,sizeof(base_mont));
    hsecure_zero(result,sizeof(result));
    hsecure_zero(product,sizeof(product));
    return result_value;
}

/*
 * 由q生成p=k*q+1(k为偶数,最高位保证p为指定长度),并返回k用于生成元计算。
 */
#define HFFC_PGEN_IMPL(tag,bits) \
static bool hffc_generate_prime_mod_q_##tag(uint8_t *p,size_t p_length,const uint8_t *q_bytes,size_t q_length,unsigned int rounds,uint8_t *k,size_t k_length) \
{ \
    bool result=false; \
    huint##bits##_t qv; \
    huint##bits##_t kv; \
    huint##bits##_t pv; \
    huint##bits##_t one; \
    if((p==NULL) || (q_bytes==NULL) || (k==NULL) || (p_length==0) || (p_length>HFFC_MAX_BYTES) \
            || (q_length==0) || (q_length>p_length) || (k_length!=(p_length-q_length))) \
    { \
        return false; \
    } \
    huint##bits##_load_be(&qv,q_bytes,q_length); \
    huint##bits##_load_uint32(&one,1); \
    for(size_t attempt=0; attempt<HFFC_P_ATTEMPTS; attempt++) \
    { \
        if(hgetrandom(k,k_length,0)!=(hgetrandom_ssize_t)k_length) \
        { \
            break; \
        } \
        k[0]|=0xC0; \
        k[k_length-1]&=0xFE; \
        huint##bits##_load_be(&kv,k,k_length); \
        huint##bits##_mul_with_stack(&pv,&kv,&qv); \
        huint##bits##_add(&pv,&pv,&one); \
        huint##bits##_store_be(&pv,p,p_length); \
        if((p[0]&0x80)==0) \
        { \
            continue; \
        } \
        if(!hffc_bytes_trial_division(p,p_length)) \
        { \
            continue; \
        } \
        hffc_primality_t primality=hffc_is_prime(p,p_length,rounds); \
        if(primality==HFFC_PRIMALITY_ERROR) \
        { \
            break; \
        } \
        if(primality==HFFC_PRIMALITY_PRIME) \
        { \
            result=true; \
            break; \
        } \
    } \
    hsecure_zero(&qv,sizeof(qv)); \
    hsecure_zero(&kv,sizeof(kv)); \
    hsecure_zero(&pv,sizeof(pv)); \
    hsecure_zero(&one,sizeof(one)); \
    return result; \
}

HFFC_PGEN_IMPL(2080,2080)
HFFC_PGEN_IMPL(4128,4128)
HFFC_PGEN_IMPL(6176,6176)
HFFC_PGEN_IMPL(8224,8224)
HFFC_PGEN_IMPL(12288,12288)
HFFC_PGEN_IMPL(16384,16384)

#undef HFFC_PGEN_IMPL

/*
 * DSA参数结构校验:1<g<p,q<p,q|p-1,g^q mod p=1。
 */
#define HFFC_DSA_CHECK_IMPL(tag,bits) \
static bool hffc_dsa_check_##tag(const uint8_t *p,size_t p_length,const uint8_t *q,size_t q_length,const uint8_t *g,size_t g_length) \
{ \
    bool result=false; \
    huint##bits##_t pv; \
    huint##bits##_t qv; \
    huint##bits##_t gv; \
    huint##bits##_t one; \
    huint##bits##_t nm1; \
    huint##bits##_t rem; \
    huint##bits##_t quot; \
    uint8_t value[HFFC_MAX_BYTES]; \
    if((p==NULL) || (q==NULL) || (g==NULL) || (p_length==0) || (p_length>HFFC_MAX_BYTES) \
            || (q_length==0) || (q_length>HFFC_MAX_BYTES) || (g_length==0) || (g_length>HFFC_MAX_BYTES)) \
    { \
        return false; \
    } \
    huint##bits##_load_be(&pv,p,p_length); \
    huint##bits##_load_be(&qv,q,q_length); \
    huint##bits##_load_be(&gv,g,g_length); \
    huint##bits##_load_uint32(&one,1); \
    if((huint##bits##_compare(&gv,&one)<=0) || (huint##bits##_compare(&gv,&pv)>=0)) \
    { \
        goto cleanup; \
    } \
    if(huint##bits##_compare(&qv,&pv)>=0) \
    { \
        goto cleanup; \
    } \
    huint##bits##_sub(&nm1,&pv,&one); \
    huint##bits##_div_with_stack(&rem,&quot,&nm1,&qv); \
    if(!huint##bits##_t_is_zero(&rem)) \
    { \
        goto cleanup; \
    } \
    if(!hffc_mod_pow(value,g,g_length,q,q_length,p,p_length)) \
    { \
        goto cleanup; \
    } \
    result=true; \
    for(size_t i=0; i<p_length; i++) \
    { \
        uint8_t expected=(i==(p_length-1))?0x01:0x00; \
        if(value[i]!=expected) \
        { \
            result=false; \
            break; \
        } \
    } \
cleanup: \
    hsecure_zero(&pv,sizeof(pv)); \
    hsecure_zero(&qv,sizeof(qv)); \
    hsecure_zero(&gv,sizeof(gv)); \
    hsecure_zero(&one,sizeof(one)); \
    hsecure_zero(&nm1,sizeof(nm1)); \
    hsecure_zero(&rem,sizeof(rem)); \
    hsecure_zero(&quot,sizeof(quot)); \
    hsecure_zero(value,sizeof(value)); \
    return result; \
}

HFFC_DSA_CHECK_IMPL(544,544)
HFFC_DSA_CHECK_IMPL(2080,2080)
HFFC_DSA_CHECK_IMPL(4128,4128)
HFFC_DSA_CHECK_IMPL(6176,6176)
HFFC_DSA_CHECK_IMPL(8224,8224)
HFFC_DSA_CHECK_IMPL(12288,12288)
HFFC_DSA_CHECK_IMPL(16384,16384)

#undef HFFC_DSA_CHECK_IMPL

/*
 * DH参数结构校验:1<g<p,g^(p-1) mod p=1,g^((p-1)/2) mod p=1。
 * 最后一个条件保证g位于二次剩余子群(安全素数/偶数余因子群均满足)。
 */
#define HFFC_DH_CHECK_IMPL(tag,bits) \
static bool hffc_dh_check_##tag(const uint8_t *p,size_t p_length,const uint8_t *g,size_t g_length) \
{ \
    bool result=false; \
    huint##bits##_t pv; \
    huint##bits##_t gv; \
    huint##bits##_t one; \
    huint##bits##_t nm1; \
    huint##bits##_t half; \
    uint8_t nm1_bytes[HFFC_MAX_BYTES]; \
    uint8_t half_bytes[HFFC_MAX_BYTES]; \
    uint8_t value[HFFC_MAX_BYTES]; \
    if((p==NULL) || (g==NULL) || (p_length==0) || (p_length>HFFC_MAX_BYTES) \
            || (g_length==0) || (g_length>HFFC_MAX_BYTES)) \
    { \
        return false; \
    } \
    huint##bits##_load_be(&pv,p,p_length); \
    huint##bits##_load_be(&gv,g,g_length); \
    huint##bits##_load_uint32(&one,1); \
    if((huint##bits##_compare(&gv,&one)<=0) || (huint##bits##_compare(&gv,&pv)>=0)) \
    { \
        goto cleanup; \
    } \
    huint##bits##_sub(&nm1,&pv,&one); \
    huint##bits##_store_be(&nm1,nm1_bytes,p_length); \
    if(!hffc_mod_pow(value,g,g_length,nm1_bytes,p_length,p,p_length)) \
    { \
        goto cleanup; \
    } \
    result=true; \
    for(size_t i=0; i<p_length; i++) \
    { \
        uint8_t expected=(i==(p_length-1))?0x01:0x00; \
        if(value[i]!=expected) \
        { \
            result=false; \
            break; \
        } \
    } \
    if(!result) \
    { \
        goto cleanup; \
    } \
    huint##bits##_right_shift(&half,&nm1,1); \
    huint##bits##_store_be(&half,half_bytes,p_length); \
    if(!hffc_mod_pow(value,g,g_length,half_bytes,p_length,p,p_length)) \
    { \
        result=false; \
        goto cleanup; \
    } \
    for(size_t i=0; i<p_length; i++) \
    { \
        uint8_t expected=(i==(p_length-1))?0x01:0x00; \
        if(value[i]!=expected) \
        { \
            result=false; \
            break; \
        } \
    } \
cleanup: \
    hsecure_zero(&pv,sizeof(pv)); \
    hsecure_zero(&gv,sizeof(gv)); \
    hsecure_zero(&one,sizeof(one)); \
    hsecure_zero(&nm1,sizeof(nm1)); \
    hsecure_zero(&half,sizeof(half)); \
    hsecure_zero(nm1_bytes,sizeof(nm1_bytes)); \
    hsecure_zero(half_bytes,sizeof(half_bytes)); \
    hsecure_zero(value,sizeof(value)); \
    return result; \
}

HFFC_DH_CHECK_IMPL(544,544)
HFFC_DH_CHECK_IMPL(2080,2080)
HFFC_DH_CHECK_IMPL(4128,4128)
HFFC_DH_CHECK_IMPL(6176,6176)
HFFC_DH_CHECK_IMPL(8224,8224)
HFFC_DH_CHECK_IMPL(12288,12288)
HFFC_DH_CHECK_IMPL(16384,16384)

#undef HFFC_DH_CHECK_IMPL

static bool hffc_generate_q(uint8_t *q,size_t q_length,unsigned int rounds)
{
    bool result=false;
    if((q==NULL) || (q_length==0) || (q_length>32))
    {
        return false;
    }
    for(size_t attempt=0; attempt<HFFC_Q_ATTEMPTS; attempt++)
    {
        if(hgetrandom(q,q_length,0)!=(hgetrandom_ssize_t)q_length)
        {
            break;
        }
        q[0]|=0xC0;
        q[q_length-1]|=0x01;
        if(!hffc_bytes_trial_division(q,q_length))
        {
            continue;
        }
        hffc_primality_t primality=hffc_is_prime(q,q_length,rounds);
        if(primality==HFFC_PRIMALITY_ERROR)
        {
            break;
        }
        if(primality==HFFC_PRIMALITY_PRIME)
        {
            result=true;
            break;
        }
    }
    if(!result)
    {
        hsecure_zero(q,q_length);
    }
    return result;
}

static bool hffc_is_one_bytes(const uint8_t *value,size_t value_length)
{
    for(size_t i=0; i<value_length; i++)
    {
        uint8_t expected=(i==(value_length-1))?0x01:0x00;
        if(value[i]!=expected)
        {
            return false;
        }
    }
    return true;
}

static bool hffc_generate_g(uint8_t *g,size_t p_length,const uint8_t *p_bytes,const uint8_t *k_bytes,size_t k_length)
{
    bool result=false;
    uint8_t value[HFFC_MAX_BYTES];
    if((g==NULL) || (p_bytes==NULL) || (k_bytes==NULL) || (p_length==0) || (p_length>HFFC_MAX_BYTES) || (k_length==0))
    {
        return false;
    }
    for(uint32_t h=2; h<HFFC_G_ATTEMPTS; h++)
    {
        uint8_t base[sizeof(uint32_t)];
        base[0]=(uint8_t)(h>>24);
        base[1]=(uint8_t)(h>>16);
        base[2]=(uint8_t)(h>>8);
        base[3]=(uint8_t)h;
        if(!hffc_mod_pow(value,base,sizeof(base),k_bytes,k_length,p_bytes,p_length))
        {
            break;
        }
        bool nonzero=false;
        for(size_t i=0; i<p_length; i++)
        {
            if(value[i]!=0)
            {
                nonzero=true;
                break;
            }
        }
        if(nonzero && !hffc_is_one_bytes(value,p_length))
        {
            memcpy(g,value,p_length);
            result=true;
            break;
        }
    }
    hsecure_zero(value,sizeof(value));
    return result;
}

static bool hffc_dsa_check(const uint8_t *p,size_t p_length,const uint8_t *q,size_t q_length,const uint8_t *g,size_t g_length)
{
    if((p==NULL) || (q==NULL) || (g==NULL) || (p_length==0) || (p_length>HFFC_MAX_BYTES))
    {
        return false;
    }
    if(p_length<=32)
    {
        return hffc_dsa_check_544(p,p_length,q,q_length,g,g_length);
    }
    if(p_length<=128)
    {
        return hffc_dsa_check_2080(p,p_length,q,q_length,g,g_length);
    }
    if(p_length<=256)
    {
        return hffc_dsa_check_4128(p,p_length,q,q_length,g,g_length);
    }
    if(p_length<=384)
    {
        return hffc_dsa_check_6176(p,p_length,q,q_length,g,g_length);
    }
    if(p_length<=512)
    {
        return hffc_dsa_check_8224(p,p_length,q,q_length,g,g_length);
    }
    if(p_length<=768)
    {
        return hffc_dsa_check_12288(p,p_length,q,q_length,g,g_length);
    }
    return hffc_dsa_check_16384(p,p_length,q,q_length,g,g_length);
}

static bool hffc_dh_check(const uint8_t *p,size_t p_length,const uint8_t *g,size_t g_length)
{
    if((p==NULL) || (g==NULL) || (p_length==0) || (p_length>HFFC_MAX_BYTES))
    {
        return false;
    }
    if(p_length<=32)
    {
        return hffc_dh_check_544(p,p_length,g,g_length);
    }
    if(p_length<=128)
    {
        return hffc_dh_check_2080(p,p_length,g,g_length);
    }
    if(p_length<=256)
    {
        return hffc_dh_check_4128(p,p_length,g,g_length);
    }
    if(p_length<=384)
    {
        return hffc_dh_check_6176(p,p_length,g,g_length);
    }
    if(p_length<=512)
    {
        return hffc_dh_check_8224(p,p_length,g,g_length);
    }
    if(p_length<=768)
    {
        return hffc_dh_check_12288(p,p_length,g,g_length);
    }
    return hffc_dh_check_16384(p,p_length,g,g_length);
}

static bool hffc_generate_p(uint8_t *p,size_t p_length,const uint8_t *q_bytes,size_t q_length,size_t p_bits,unsigned int rounds,uint8_t *k,size_t k_length)
{
    if(p_bits==1024)
    {
        return hffc_generate_prime_mod_q_2080(p,p_length,q_bytes,q_length,rounds,k,k_length);
    }
    if(p_bits==2048)
    {
        return hffc_generate_prime_mod_q_4128(p,p_length,q_bytes,q_length,rounds,k,k_length);
    }
    if(p_bits==3072)
    {
        return hffc_generate_prime_mod_q_6176(p,p_length,q_bytes,q_length,rounds,k,k_length);
    }
    if(p_bits==4096)
    {
        return hffc_generate_prime_mod_q_8224(p,p_length,q_bytes,q_length,rounds,k,k_length);
    }
    if(p_bits==6144)
    {
        return hffc_generate_prime_mod_q_12288(p,p_length,q_bytes,q_length,rounds,k,k_length);
    }
    if(p_bits==8192)
    {
        return hffc_generate_prime_mod_q_16384(p,p_length,q_bytes,q_length,rounds,k,k_length);
    }
    return false;
}

bool hdsa_params_generate(hdsa_key_t *key,uint16_t p_bits,uint16_t q_bits)
{
    unsigned int p_rounds=0;
    if((key==NULL) || ((p_bits%8)!=0) || ((q_bits%8)!=0))
    {
        return false;
    }
    if((p_bits==1024) && (q_bits==160))
    {
        p_rounds=40;
    }
    else if((p_bits==2048) && ((q_bits==224) || (q_bits==256)))
    {
        p_rounds=56;
    }
    else if((p_bits==3072) && (q_bits==256))
    {
        p_rounds=64;
    }
    else
    {
        return false;
    }

    size_t p_length=p_bits/8;
    size_t q_length=q_bits/8;
    size_t k_length=p_length-q_length;
    uint8_t p[HFFC_MAX_BYTES];
    uint8_t q[HFFC_MAX_BYTES];
    uint8_t g[HFFC_MAX_BYTES];
    uint8_t k[HFFC_MAX_BYTES];
    bool result=false;

    if(!hffc_generate_q(q,q_length,HFFC_Q_ROUNDS))
    {
        goto cleanup;
    }
    if(!hffc_generate_p(p,p_length,q,q_length,p_bits,p_rounds,k,k_length))
    {
        goto cleanup;
    }
    if(!hffc_generate_g(g,p_length,p,k,k_length))
    {
        goto cleanup;
    }

    memset(key->p,0,sizeof(key->p));
    memset(key->q,0,sizeof(key->q));
    memset(key->g,0,sizeof(key->g));
    memcpy(key->p,p,p_length);
    memcpy(key->q,q,q_length);
    memcpy(key->g,g,p_length);
    key->p_length=p_length;
    key->q_length=q_length;
    key->g_length=p_length;
    result=true;

cleanup:
    hsecure_zero(p,sizeof(p));
    hsecure_zero(q,sizeof(q));
    hsecure_zero(g,sizeof(g));
    hsecure_zero(k,sizeof(k));
    return result;
}

/*
 * DSA参数(p,q)位长组合检查,FIPS 186允许的组合。
 */
static bool hffc_dsa_l_n_ok(size_t p_bits,size_t q_bits)
{
    if((p_bits==1024) && (q_bits==160))
    {
        return true;
    }
    if((p_bits==2048) && ((q_bits==224) || (q_bits==256)))
    {
        return true;
    }
    if((p_bits==3072) && (q_bits==256))
    {
        return true;
    }
    return false;
}

bool hdsa_params_is_ok(const hdsa_key_t *key)
{
    if((key==NULL) || (key->p_length==0) || (key->p_length>HDSA_MAX_P_BYTES)
            || (key->q_length==0) || (key->q_length>HDSA_MAX_Q_BYTES)
            || (key->g_length==0) || (key->g_length>HDSA_MAX_P_BYTES))
    {
        return false;
    }
    size_t p_bits=hffc_bytes_bit_length(key->p,key->p_length);
    size_t q_bits=hffc_bytes_bit_length(key->q,key->q_length);
    /*
     * 先检查q最小位长与L/N组合,避免对明显非法的参数执行素数判定。
     */
    if((q_bits<HFFC_DSA_MIN_Q_BITS) || !hffc_dsa_l_n_ok(p_bits,q_bits))
    {
        return false;
    }
    if(hffc_is_prime(key->p,key->p_length,HFFC_CHECK_ROUNDS)!=HFFC_PRIMALITY_PRIME)
    {
        return false;
    }
    if(hffc_is_prime(key->q,key->q_length,HFFC_Q_ROUNDS)!=HFFC_PRIMALITY_PRIME)
    {
        return false;
    }
    return hffc_dsa_check(key->p,key->p_length,key->q,key->q_length,key->g,key->g_length);
}

bool hdh_params_generate(hdh_params_t *params,uint16_t bits)
{
    unsigned int p_rounds=0;
    uint16_t q_bits=0;
    if((params==NULL) || ((bits%8)!=0))
    {
        return false;
    }
    switch(bits)
    {
    case 1024:
        q_bits=160;
        p_rounds=40;
        break;
    case 2048:
        q_bits=224;
        p_rounds=56;
        break;
    case 3072:
        q_bits=256;
        p_rounds=64;
        break;
    case 4096:
        q_bits=256;
        p_rounds=64;
        break;
    case 6144:
        q_bits=256;
        p_rounds=64;
        break;
    case 8192:
        q_bits=256;
        p_rounds=64;
        break;
    default:
        return false;
    }

    size_t p_length=bits/8;
    size_t q_length=q_bits/8;
    size_t k_length=p_length-q_length;
    uint8_t p[HFFC_MAX_BYTES];
    uint8_t q[HFFC_MAX_BYTES];
    uint8_t g[HFFC_MAX_BYTES];
    uint8_t k[HFFC_MAX_BYTES];
    bool result=false;

    if(!hffc_generate_q(q,q_length,HFFC_Q_ROUNDS))
    {
        goto cleanup;
    }
    if(!hffc_generate_p(p,p_length,q,q_length,bits,p_rounds,k,k_length))
    {
        goto cleanup;
    }
    if(!hffc_generate_g(g,p_length,p,k,k_length))
    {
        goto cleanup;
    }

    memset(params,0,sizeof(*params));
    memcpy(params->p,p,p_length);
    memcpy(params->q,q,q_length);
    memcpy(params->g,g,p_length);
    params->p_length=p_length;
    params->q_length=q_length;
    params->g_length=p_length;
    result=true;

cleanup:
    hsecure_zero(p,sizeof(p));
    hsecure_zero(q,sizeof(q));
    hsecure_zero(g,sizeof(g));
    hsecure_zero(k,sizeof(k));
    return result;
}

bool hdh_params_is_ok_ex(const hdh_params_t *params,bool check_primality)
{
    if(!hdh_params_usable(params))
    {
        return false;
    }
    if(hdh_params_is_ffdhe(params))
    {
        return true;
    }
    size_t bits=hdh_params_bits(params);
    if(bits==0)
    {
        return false;
    }
    if(params->q_length>0)
    {
        size_t q_bits=hffc_bytes_bit_length(params->q,params->q_length);
        /*
         * 子群阶q必须足够长且小于p,避免q过小(甚至q=2)的参数通过校验。
         */
        if((params->q_length>HDH_MAX_KEY_BYTES)
                || (q_bits<HFFC_DSA_MIN_Q_BITS) || (q_bits>=bits))
        {
            return false;
        }
        if(check_primality
                && ((hffc_is_prime(params->p,params->p_length,HFFC_CHECK_ROUNDS)!=HFFC_PRIMALITY_PRIME)
                    || (hffc_is_prime(params->q,params->q_length,HFFC_Q_ROUNDS)!=HFFC_PRIMALITY_PRIME)))
        {
            return false;
        }
        return hffc_dsa_check(params->p,params->p_length,params->q,params->q_length,params->g,params->g_length);
    }
    if(check_primality && (hffc_is_prime(params->p,params->p_length,HFFC_CHECK_ROUNDS)!=HFFC_PRIMALITY_PRIME))
    {
        return false;
    }
    return hffc_dh_check(params->p,params->p_length,params->g,params->g_length);
}

bool hdh_params_is_ok(const hdh_params_t *params)
{
    return hdh_params_is_ok_ex(params,true);
}
