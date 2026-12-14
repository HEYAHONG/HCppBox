/***************************************************************
 * Name:      huintdynamic.c
 * Purpose:   实现huintdynamic接口（动态宽度无符号大数）
 * Author:    HYH (hyhsystem.cn)
 * Created:   2025-04-23
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "huintdynamic.h"
#include <string.h>

struct huintdynamic_align_probe
{
    char c;
    huintdynamic_t num;
};

struct huintdynamic_state_align_probe
{
    char c;
    huintdynamic_state_t state;
};

#define HUINTDYNAMIC_WORD_BITS (sizeof(uint32_t)*8)
#define HUINTDYNAMIC_WORD_BYTES (sizeof(uint32_t))
#define HUINTDYNAMIC_BASE_64 ((uint64_t)0x100000000ULL)

static size_t huintdynamic_struct_align(void)
{
    return offsetof(struct huintdynamic_align_probe,num);
}

static size_t huintdynamic_state_struct_align(void)
{
    return offsetof(struct huintdynamic_state_align_probe,state);
}

static uint32_t *huintdynamic_val_mut(huintdynamic_t *num)
{
    return (uint32_t *)(void *)(((uint8_t *)num)+offsetof(huintdynamic_t,val));
}

static const uint32_t *huintdynamic_val_const(const huintdynamic_t *num)
{
    return (const uint32_t *)(const void *)(((const uint8_t *)num)+offsetof(huintdynamic_t,val));
}

static bool huintdynamic_words_from_bits(size_t bits_count,size_t *words_out)
{
    if(words_out==NULL)
    {
        return false;
    }
    size_t words=0;
    if(bits_count<=HUINTDYNAMIC_FIXED_WORDS*HUINTDYNAMIC_WORD_BITS)
    {
        words=HUINTDYNAMIC_FIXED_WORDS;
    }
    else
    {
        if(bits_count>(SIZE_MAX-HUINTDYNAMIC_WORD_BITS))
        {
            return false;
        }
        size_t capacity_bits=bits_count+HUINTDYNAMIC_WORD_BITS;
        words=capacity_bits/HUINTDYNAMIC_WORD_BITS;
        if((capacity_bits%HUINTDYNAMIC_WORD_BITS)!=0)
        {
            words++;
        }
        if(words<HUINTDYNAMIC_FIXED_WORDS)
        {
            words=HUINTDYNAMIC_FIXED_WORDS;
        }
    }
    size_t fixed_offset=offsetof(huintdynamic_t,val);
    if(words>(SIZE_MAX-fixed_offset)/HUINTDYNAMIC_WORD_BYTES)
    {
        return false;
    }
    *words_out=words;
    return true;
}

static size_t huintdynamic_size_from_words(size_t words)
{
    size_t fixed_offset=offsetof(huintdynamic_t,val);
    if(words>(SIZE_MAX-fixed_offset)/HUINTDYNAMIC_WORD_BYTES)
    {
        return 0;
    }
    size_t raw_size=fixed_offset+words*HUINTDYNAMIC_WORD_BYTES;
    size_t align=huintdynamic_struct_align();
    if(align==0)
    {
        align=1;
    }
    if(raw_size>(SIZE_MAX-(align-1)))
    {
        return 0;
    }
    raw_size+=align-1;
    raw_size-=(raw_size%align);
    return raw_size;
}

size_t huintdynamic_size(size_t bits_count)
{
    size_t words=0;
    if(!huintdynamic_words_from_bits(bits_count,&words))
    {
        return 0;
    }
    return huintdynamic_size_from_words(words);
}

static void huintdynamic_init_block_unchecked(huintdynamic_t *num,size_t words)
{
    num->append_count=words-HUINTDYNAMIC_FIXED_WORDS;
    uint32_t *values=huintdynamic_val_mut(num);
    for(size_t i=0; i<words; i++)
    {
        values[i]=0;
    }
}

huintdynamic_t *huintdynamic_init(void *buffer,size_t buffer_size,size_t bits_count)
{
    if(buffer==NULL)
    {
        return NULL;
    }
    size_t needed=huintdynamic_size(bits_count);
    if(needed==0 || buffer_size<needed)
    {
        return NULL;
    }
    size_t align=huintdynamic_struct_align();
    if(align==0)
    {
        align=1;
    }
    if((((uintptr_t)buffer)%align)!=0)
    {
        return NULL;
    }
    size_t words=0;
    if(!huintdynamic_words_from_bits(bits_count,&words))
    {
        return NULL;
    }
    huintdynamic_t *num=(huintdynamic_t *)buffer;
    huintdynamic_init_block_unchecked(num,words);
    return num;
}

size_t huintdynamic_words_count(const huintdynamic_t *num)
{
    if(num==NULL)
    {
        return 0;
    }
    if(num->append_count>(SIZE_MAX-HUINTDYNAMIC_FIXED_WORDS))
    {
        return 0;
    }
    size_t words=num->append_count+HUINTDYNAMIC_FIXED_WORDS;
    /* 统一合法字数检查：保证words*sizeof(uint32_t)不会溢出。 */
    if(words>(SIZE_MAX/HUINTDYNAMIC_WORD_BYTES))
    {
        return 0;
    }
    return words;
}

size_t huintdynamic_bits_count(const huintdynamic_t *num)
{
    size_t words=huintdynamic_words_count(num);
    if(words==0 || words>(SIZE_MAX/HUINTDYNAMIC_WORD_BITS))
    {
        return 0;
    }
    return words*HUINTDYNAMIC_WORD_BITS;
}

static size_t huintdynamic_state_block_size_from_first(const huintdynamic_state_t *state)
{
    if(state==NULL)
    {
        return 0;
    }
    size_t words=huintdynamic_words_count(&state->state[0]);
    if(words==0)
    {
        return 0;
    }
    return huintdynamic_size_from_words(words);
}

static huintdynamic_t *huintdynamic_state_block_mut(huintdynamic_state_t *state,size_t index,size_t block_size)
{
    return (huintdynamic_t *)(void *)(((uint8_t *)state)+index*block_size);
}

size_t huintdynamic_state_size(size_t bits_count)
{
    size_t block_size=huintdynamic_size(bits_count);
    if(block_size==0)
    {
        return 0;
    }
    if(block_size>(SIZE_MAX/8))
    {
        return 0;
    }
    return block_size*8;
}

huintdynamic_state_t *huintdynamic_state_init(void *buffer,size_t buffer_size,size_t bits_count)
{
    if(buffer==NULL)
    {
        return NULL;
    }
    size_t needed=huintdynamic_state_size(bits_count);
    if(needed==0 || buffer_size<needed)
    {
        return NULL;
    }
    size_t align=huintdynamic_state_struct_align();
    if(align==0)
    {
        align=1;
    }
    if((((uintptr_t)buffer)%align)!=0)
    {
        return NULL;
    }
    size_t block_size=huintdynamic_size(bits_count);
    size_t words=0;
    if(block_size==0 || !huintdynamic_words_from_bits(bits_count,&words))
    {
        return NULL;
    }
    huintdynamic_state_t *state=(huintdynamic_state_t *)buffer;
    for(size_t i=0; i<8; i++)
    {
        huintdynamic_t *block=huintdynamic_state_block_mut(state,i,block_size);
        huintdynamic_init_block_unchecked(block,words);
    }
    return state;
}

static uint32_t huintdynamic_clz32(uint32_t value)
{
    if(value==0)
    {
        return 32;
    }
    uint32_t count=0;
    uint32_t mask=0x80000000U;
    while((value&mask)==0)
    {
        count++;
        mask>>=1;
    }
    return count;
}

static uint32_t huintdynamic_ctz32(uint32_t value)
{
    if(value==0)
    {
        return 32;
    }
    uint32_t count=0;
    while((value&1U)==0)
    {
        count++;
        value>>=1;
    }
    return count;
}

static void huintdynamic_raw_zero(uint32_t *data,size_t words)
{
    if(data==NULL)
    {
        return;
    }
    for(size_t i=0; i<words; i++)
    {
        data[i]=0;
    }
}

static void huintdynamic_raw_copy_ext(uint32_t *dst,size_t dst_words,const uint32_t *src,size_t src_words)
{
    if(dst==NULL)
    {
        return;
    }
    for(size_t i=0; i<dst_words; i++)
    {
        if(i<src_words && src!=NULL)
        {
            dst[i]=src[i];
        }
        else
        {
            dst[i]=0;
        }
    }
}

static int huintdynamic_raw_cmp(const uint32_t *a,size_t a_words,const uint32_t *b,size_t b_words)
{
    size_t words=(a_words>b_words)?a_words:b_words;
    while(words>0)
    {
        words--;
        uint32_t av=(words<a_words)?a[words]:0;
        uint32_t bv=(words<b_words)?b[words]:0;
        if(av>bv)
        {
            return 1;
        }
        if(av<bv)
        {
            return -1;
        }
    }
    return 0;
}

static bool huintdynamic_raw_is_zero(const uint32_t *data,size_t words)
{
    if(data==NULL)
    {
        return true;
    }
    for(size_t i=0; i<words; i++)
    {
        if(data[i]!=0)
        {
            return false;
        }
    }
    return true;
}

static size_t huintdynamic_raw_bit_length(const uint32_t *data,size_t words)
{
    if(data==NULL)
    {
        return 0;
    }
    size_t i=words;
    while(i>0)
    {
        i--;
        if(data[i]!=0)
        {
            return i*HUINTDYNAMIC_WORD_BITS+(HUINTDYNAMIC_WORD_BITS-huintdynamic_clz32(data[i]));
        }
    }
    return 0;
}

static bool huintdynamic_raw_get_bit(const uint32_t *data,size_t words,size_t bit_index)
{
    if(data==NULL)
    {
        return false;
    }
    size_t word_index=bit_index/HUINTDYNAMIC_WORD_BITS;
    if(word_index>=words)
    {
        return false;
    }
    return (data[word_index]&(1U<<(bit_index%HUINTDYNAMIC_WORD_BITS)))!=0;
}

static uint32_t huintdynamic_raw_add(uint32_t *dst,const uint32_t *a,size_t a_words,const uint32_t *b,size_t b_words,size_t words)
{
    uint64_t carry=0;
    for(size_t i=0; i<words; i++)
    {
        uint64_t av=(i<a_words && a!=NULL)?a[i]:0;
        uint64_t bv=(i<b_words && b!=NULL)?b[i]:0;
        uint64_t sum=av+bv+carry;
        dst[i]=(uint32_t)sum;
        carry=sum>>HUINTDYNAMIC_WORD_BITS;
    }
    return (uint32_t)carry;
}

static uint32_t huintdynamic_raw_sub(uint32_t *dst,const uint32_t *a,size_t a_words,const uint32_t *b,size_t b_words,size_t words)
{
    uint64_t borrow=0;
    for(size_t i=0; i<words; i++)
    {
        uint64_t av=(i<a_words && a!=NULL)?a[i]:0;
        uint64_t bv=(i<b_words && b!=NULL)?b[i]:0;
        uint64_t sub=bv+borrow;
        if(av<sub)
        {
            dst[i]=(uint32_t)(av+HUINTDYNAMIC_BASE_64-sub);
            borrow=1;
        }
        else
        {
            dst[i]=(uint32_t)(av-sub);
            borrow=0;
        }
    }
    return (uint32_t)borrow;
}

static void huintdynamic_raw_add_mod(uint32_t *res,const uint32_t *addend,const uint32_t *modulus,size_t words)
{
    uint32_t carry=huintdynamic_raw_add(res,res,words,addend,words,words);
    if(carry!=0 || huintdynamic_raw_cmp(res,words,modulus,words)>=0)
    {
        huintdynamic_raw_sub(res,res,words,modulus,words,words);
    }
}

static bool huintdynamic_raw_mul_trunc_ex(uint32_t *dst,size_t dst_words,const uint32_t *a,size_t a_words,const uint32_t *b,size_t b_words)
{
    bool overflow=false;
    huintdynamic_raw_zero(dst,dst_words);
    size_t a_limit=(a_words<dst_words)?a_words:dst_words;
    size_t b_limit=(b_words<dst_words)?b_words:dst_words;
    for(size_t i=0; i<a_limit; i++)
    {
        uint32_t av=a[i];
        if(av==0)
        {
            continue;
        }
        uint64_t carry=0;
        size_t j_limit=b_limit;
        if(j_limit>(dst_words-i))
        {
            j_limit=dst_words-i;
            for(size_t j=j_limit; j<b_limit; j++)
            {
                if(b[j]!=0)
                {
                    overflow=true;
                    break;
                }
            }
        }
        for(size_t j=0; j<j_limit; j++)
        {
            uint64_t cur=((uint64_t)av)*b[j]+dst[i+j]+carry;
            dst[i+j]=(uint32_t)cur;
            carry=cur>>HUINTDYNAMIC_WORD_BITS;
        }
        size_t pos=i+j_limit;
        while(carry!=0 && pos<dst_words)
        {
            uint64_t cur=((uint64_t)dst[pos])+carry;
            dst[pos]=(uint32_t)cur;
            carry=cur>>HUINTDYNAMIC_WORD_BITS;
            pos++;
        }
        if(carry!=0)
        {
            overflow=true;
        }
    }
    return overflow;
}

static void huintdynamic_raw_mul_trunc(uint32_t *dst,size_t dst_words,const uint32_t *a,size_t a_words,const uint32_t *b,size_t b_words)
{
    (void)huintdynamic_raw_mul_trunc_ex(dst,dst_words,a,a_words,b,b_words);
}

static void huintdynamic_raw_mod_mul(uint32_t *out,const uint32_t *a,const uint32_t *b,const uint32_t *modulus,size_t words)
{
    huintdynamic_raw_zero(out,words);
    size_t bits=huintdynamic_raw_bit_length(b,words);
    for(size_t i=bits; i>0; i--)
    {
        huintdynamic_raw_add_mod(out,out,modulus,words);
        if(huintdynamic_raw_get_bit(b,words,i-1))
        {
            huintdynamic_raw_add_mod(out,a,modulus,words);
        }
    }
}

/* 计算-n0^{-1} mod 2^32，用于Montgomery模乘（要求模数为奇数）。 */
static uint32_t huintdynamic_mont_n0(uint32_t modulus_low)
{
    uint32_t inv=1;
    for(uint32_t i=0; i<5; i++)
    {
        inv*=(uint32_t)(2U-modulus_low*inv);
    }
    return (uint32_t)(0U-inv);
}

/*
 * CIOS Montgomery模乘：out = a * b * R^{-1} mod modulus，R=2^(32*words)。
 * 要求modulus为奇数且a、b均小于modulus；out不得与a、b、modulus重叠。
 * 仅使用out的words字作为临时累加器，高位进位用标量保存，无需额外2*words空间。
 */
static void huintdynamic_raw_mont_mul(uint32_t *out,const uint32_t *a,const uint32_t *b,
                                      const uint32_t *modulus,size_t words,uint32_t n0)
{
    huintdynamic_raw_zero(out,words);
    uint32_t t_high=0;
    for(size_t i=0; i<words; i++)
    {
        uint64_t carry=0;
        uint32_t bi=b[i];
        for(size_t j=0; j<words; j++)
        {
            uint64_t sum=(uint64_t)out[j]+(uint64_t)a[j]*bi+carry;
            out[j]=(uint32_t)sum;
            carry=sum>>HUINTDYNAMIC_WORD_BITS;
        }
        uint64_t high_sum=(uint64_t)t_high+carry;
        t_high=(uint32_t)high_sum;
        uint32_t extra=(uint32_t)(high_sum>>HUINTDYNAMIC_WORD_BITS);

        uint32_t m=(uint32_t)(out[0]*n0);
        uint64_t reduce=(uint64_t)out[0]+(uint64_t)m*modulus[0];
        carry=reduce>>HUINTDYNAMIC_WORD_BITS;
        for(size_t j=1; j<words; j++)
        {
            uint64_t sum=(uint64_t)out[j]+(uint64_t)m*modulus[j]+carry;
            out[j-1]=(uint32_t)sum;
            carry=sum>>HUINTDYNAMIC_WORD_BITS;
        }
        uint64_t top=(uint64_t)t_high+carry;
        out[words-1]=(uint32_t)top;
        t_high=extra+(uint32_t)(top>>HUINTDYNAMIC_WORD_BITS);
    }
    while(t_high!=0 || huintdynamic_raw_cmp(out,words,modulus,words)>=0)
    {
        uint64_t borrow=0;
        for(size_t j=0; j<words; j++)
        {
            uint64_t sub=(uint64_t)modulus[j]+borrow;
            uint32_t cur=out[j];
            if((uint64_t)cur<sub)
            {
                out[j]=(uint32_t)(((uint64_t)cur+HUINTDYNAMIC_BASE_64)-sub);
                borrow=1;
            }
            else
            {
                out[j]=(uint32_t)((uint64_t)cur-sub);
                borrow=0;
            }
        }
        if(t_high>=borrow)
        {
            t_high-=(uint32_t)borrow;
        }
        else
        {
            break;
        }
    }
}

/* 原地计算x = x * 2^(32*words) mod modulus，将普通表示转换为Montgomery表示。 */
static void huintdynamic_raw_mont_enter(uint32_t *x,const uint32_t *modulus,size_t words)
{
    for(size_t i=0; i<words; i++)
    {
        for(size_t bit=0; bit<HUINTDYNAMIC_WORD_BITS; bit++)
        {
            huintdynamic_raw_add_mod(x,x,modulus,words);
        }
    }
}

static uint32_t huintdynamic_raw_div_small(uint32_t *data,size_t words,uint32_t divisor)
{
    uint64_t rem=0;
    for(size_t i=words; i>0; i--)
    {
        size_t index=i-1;
        uint64_t cur=(rem<<HUINTDYNAMIC_WORD_BITS)|data[index];
        data[index]=(uint32_t)(cur/divisor);
        rem=cur%divisor;
    }
    return (uint32_t)rem;
}

static uint32_t huintdynamic_raw_u_get(const uint32_t *data,uint32_t extra,size_t words,size_t index)
{
    if(index<words)
    {
        return data[index];
    }
    if(index==words)
    {
        return extra;
    }
    return 0;
}

static void huintdynamic_raw_u_set(uint32_t *data,uint32_t *extra,size_t words,size_t index,uint32_t value)
{
    if(index<words)
    {
        data[index]=value;
    }
    else if(index==words)
    {
        *extra=value;
    }
}

static void huintdynamic_raw_divmod(uint32_t *quotient,size_t quotient_words,
                          uint32_t *remainder,size_t remainder_words,
                          const uint32_t *dividend,size_t dividend_words,
                          const uint32_t *divisor,size_t divisor_words,
                          size_t work_words,uint32_t *work1,uint32_t *work2)
{
    huintdynamic_raw_copy_ext(work1,work_words,dividend,dividend_words);
    huintdynamic_raw_copy_ext(work2,work_words,divisor,divisor_words);
    huintdynamic_raw_zero(quotient,quotient_words);
    huintdynamic_raw_zero(remainder,remainder_words);

    size_t u_words=work_words;
    while(u_words>0 && work1[u_words-1]==0)
    {
        u_words--;
    }
    size_t v_words=work_words;
    while(v_words>0 && work2[v_words-1]==0)
    {
        v_words--;
    }
    if(v_words==0 || u_words==0)
    {
        return;
    }
    if(u_words<v_words)
    {
        size_t copy_words=(remainder_words<work_words)?remainder_words:work_words;
        for(size_t i=0; i<copy_words; i++)
        {
            remainder[i]=work1[i];
        }
        return;
    }

    uint32_t shift=huintdynamic_clz32(work2[v_words-1]);
    uint32_t extra=0;
    if(shift!=0)
    {
        uint32_t carry=0;
        for(size_t i=0; i<v_words; i++)
        {
            uint64_t value=(((uint64_t)work2[i])<<shift)|carry;
            work2[i]=(uint32_t)value;
            carry=(uint32_t)(value>>HUINTDYNAMIC_WORD_BITS);
        }
        extra=(work1[work_words-1]>>(HUINTDYNAMIC_WORD_BITS-shift));
        for(size_t i=work_words; i>0; i--)
        {
            size_t index=i-1;
            uint32_t lower=work1[index];
            uint32_t next=(index>0)?work1[index-1]:0;
            work1[index]=(uint32_t)((lower<<shift)|(next>>(HUINTDYNAMIC_WORD_BITS-shift)));
        }
    }

    size_t quotient_digit_count=u_words-v_words+1;
    size_t m=quotient_digit_count-1;
    uint32_t v_top=work2[v_words-1];
    for(size_t step=quotient_digit_count; step>0; step--)
    {
        size_t j=step-1;
        (void)m;
        uint64_t numerator=(((uint64_t)huintdynamic_raw_u_get(work1,extra,work_words,j+v_words))<<HUINTDYNAMIC_WORD_BITS)
                           |huintdynamic_raw_u_get(work1,extra,work_words,j+v_words-1);
        uint64_t qhat=numerator/v_top;
        uint64_t rhat=numerator%v_top;
        if(qhat>=HUINTDYNAMIC_BASE_64)
        {
            qhat=HUINTDYNAMIC_BASE_64-1;
        }
        while(v_words>1)
        {
            uint64_t lhs=qhat*work2[v_words-2];
            uint64_t rhs=(rhat<<HUINTDYNAMIC_WORD_BITS)+huintdynamic_raw_u_get(work1,extra,work_words,j+v_words-2);
            if(lhs<=rhs)
            {
                break;
            }
            qhat--;
            rhat+=v_top;
            if(rhat>=HUINTDYNAMIC_BASE_64)
            {
                break;
            }
        }

        uint64_t carry=0;
        uint64_t borrow=0;
        for(size_t i=0; i<v_words; i++)
        {
            uint64_t product=qhat*work2[i]+carry;
            carry=product>>HUINTDYNAMIC_WORD_BITS;
            uint64_t product_low=(uint32_t)product;
            uint32_t ui=huintdynamic_raw_u_get(work1,extra,work_words,j+i);
            uint64_t sub=product_low+borrow;
            if((uint64_t)ui<sub)
            {
                huintdynamic_raw_u_set(work1,&extra,work_words,j+i,(uint32_t)(HUINTDYNAMIC_BASE_64+ui-sub));
                borrow=1;
            }
            else
            {
                huintdynamic_raw_u_set(work1,&extra,work_words,j+i,(uint32_t)(ui-sub));
                borrow=0;
            }
        }
        uint64_t top_sub=carry+borrow;
        uint32_t top_value=huintdynamic_raw_u_get(work1,extra,work_words,j+v_words);
        bool negative=false;
        if((uint64_t)top_value<top_sub)
        {
            huintdynamic_raw_u_set(work1,&extra,work_words,j+v_words,(uint32_t)(HUINTDYNAMIC_BASE_64+top_value-top_sub));
            negative=true;
        }
        else
        {
            huintdynamic_raw_u_set(work1,&extra,work_words,j+v_words,(uint32_t)(top_value-top_sub));
        }
        if(negative)
        {
            qhat--;
            uint64_t add_carry=0;
            for(size_t i=0; i<v_words; i++)
            {
                uint64_t sum=(uint64_t)huintdynamic_raw_u_get(work1,extra,work_words,j+i)+work2[i]+add_carry;
                huintdynamic_raw_u_set(work1,&extra,work_words,j+i,(uint32_t)sum);
                add_carry=sum>>HUINTDYNAMIC_WORD_BITS;
            }
            uint64_t sum=(uint64_t)huintdynamic_raw_u_get(work1,extra,work_words,j+v_words)+add_carry;
            huintdynamic_raw_u_set(work1,&extra,work_words,j+v_words,(uint32_t)sum);
        }
        if(j<quotient_words)
        {
            quotient[j]=(uint32_t)qhat;
        }
    }

    if(shift==0)
    {
        size_t copy_words=(remainder_words<v_words)?remainder_words:v_words;
        for(size_t i=0; i<copy_words; i++)
        {
            remainder[i]=work1[i];
        }
    }
    else
    {
        size_t copy_words=(remainder_words<v_words)?remainder_words:v_words;
        for(size_t i=0; i<copy_words; i++)
        {
            uint32_t low=work1[i]>>shift;
            uint32_t high=0;
            if((i+1)<v_words)
            {
                high=work1[i+1]<<(HUINTDYNAMIC_WORD_BITS-shift);
            }
            remainder[i]=low|high;
        }
    }
}

static void huintdynamic_store_raw_padded(huintdynamic_t *dst,const uint32_t *src,size_t src_words)
{
    if(dst==NULL)
    {
        return;
    }
    size_t dst_words=huintdynamic_words_count(dst);
    if(dst_words==0)
    {
        return;
    }
    uint32_t *values=huintdynamic_val_mut(dst);
    for(size_t i=0; i<dst_words; i++)
    {
        values[i]=(i<src_words && src!=NULL)?src[i]:0;
    }
}

void huintdynamic_load(huintdynamic_t *num,const uint8_t *bytes,size_t bytes_count)
{
    if(num==NULL || bytes==NULL)
    {
        return;
    }
    size_t words=huintdynamic_words_count(num);
    if(words==0 || words>(SIZE_MAX/HUINTDYNAMIC_WORD_BYTES))
    {
        return;
    }
    uint32_t *values=huintdynamic_val_mut(num);
    if(bytes_count==0)
    {
        huintdynamic_raw_zero(values,words);
        return;
    }
    size_t max_index=0;
    for(size_t i=0; i<bytes_count;)
    {
        uint32_t value=0;
        size_t bytes_remain=bytes_count-i;
        if(bytes_remain>=4)
        {
            value<<=8;
            value+=bytes[i+3];
        }
        if(bytes_remain>=3)
        {
            value<<=8;
            value+=bytes[i+2];
        }
        if(bytes_remain>=2)
        {
            value<<=8;
            value+=bytes[i+1];
        }
        if(bytes_remain>=1)
        {
            value<<=8;
            value+=bytes[i+0];
        }
        size_t index=i/HUINTDYNAMIC_WORD_BYTES;
        if(index<words)
        {
            values[index]=value;
        }
        max_index=index;
        if(bytes_remain>=HUINTDYNAMIC_WORD_BYTES)
        {
            i+=HUINTDYNAMIC_WORD_BYTES;
        }
        else
        {
            i+=bytes_remain;
        }
    }
    for(size_t i=(max_index+1); i<words; i++)
    {
        values[i]=0;
    }
}

void huintdynamic_load_be(huintdynamic_t *num,const uint8_t *bytes,size_t bytes_count)
{
    if(num==NULL || bytes==NULL)
    {
        return;
    }
    size_t words=huintdynamic_words_count(num);
    if(words==0 || words>(SIZE_MAX/HUINTDYNAMIC_WORD_BYTES))
    {
        return;
    }
    uint32_t *values=huintdynamic_val_mut(num);
    if(bytes_count==0)
    {
        huintdynamic_raw_zero(values,words);
        return;
    }
    size_t capacity_bytes=words*HUINTDYNAMIC_WORD_BYTES;
    if(bytes_count>capacity_bytes)
    {
        size_t bytes_overflow=bytes_count-capacity_bytes;
        bytes+=bytes_overflow;
        bytes_count-=bytes_overflow;
    }
    size_t max_index=0;
    for(size_t i=0; i<bytes_count;)
    {
        uint32_t value=0;
        size_t bytes_remain=bytes_count-i;
        if(bytes_remain>=4)
        {
            value<<=8;
            value+=bytes[(bytes_count-1-i)-3];
        }
        if(bytes_remain>=3)
        {
            value<<=8;
            value+=bytes[(bytes_count-1-i)-2];
        }
        if(bytes_remain>=2)
        {
            value<<=8;
            value+=bytes[(bytes_count-1-i)-1];
        }
        if(bytes_remain>=1)
        {
            value<<=8;
            value+=bytes[(bytes_count-1-i)-0];
        }
        size_t index=i/HUINTDYNAMIC_WORD_BYTES;
        if(index<words)
        {
            values[index]=value;
        }
        max_index=index;
        if(bytes_remain>=HUINTDYNAMIC_WORD_BYTES)
        {
            i+=HUINTDYNAMIC_WORD_BYTES;
        }
        else
        {
            i+=bytes_remain;
        }
    }
    for(size_t i=(max_index+1); i<words; i++)
    {
        values[i]=0;
    }
}

void huintdynamic_load_uint32(huintdynamic_t *num,uint32_t uint32_num)
{
    if(num==NULL)
    {
        return;
    }
    size_t words=huintdynamic_words_count(num);
    if(words==0)
    {
        return;
    }
    uint32_t *values=huintdynamic_val_mut(num);
    values[0]=uint32_num;
    for(size_t i=1; i<words; i++)
    {
        values[i]=0;
    }
}

void huintdynamic_load_uint64(huintdynamic_t *num,uint64_t uint64_num)
{
    if(num==NULL)
    {
        return;
    }
    size_t words=huintdynamic_words_count(num);
    if(words==0)
    {
        return;
    }
    uint32_t *values=huintdynamic_val_mut(num);
    values[0]=(uint32_t)(uint64_num&0xFFFFFFFFU);
    values[1]=(uint32_t)((uint64_num>>32)&0xFFFFFFFFU);
    for(size_t i=2; i<words; i++)
    {
        values[i]=0;
    }
}

void huintdynamic_store(huintdynamic_t *num,uint8_t *bytes,size_t bytes_count)
{
    if(num==NULL || bytes==NULL)
    {
        return;
    }
    size_t words=huintdynamic_words_count(num);
    if(words==0 || words>(SIZE_MAX/HUINTDYNAMIC_WORD_BYTES))
    {
        return;
    }
    const uint32_t *values=huintdynamic_val_const(num);
    for(size_t i=0; i<words; i++)
    {
        if(HUINTDYNAMIC_WORD_BYTES*i>=bytes_count)
        {
            break;
        }
        size_t bytes_remain=bytes_count-HUINTDYNAMIC_WORD_BYTES*i;
        if(bytes_remain>=1)
        {
            bytes[HUINTDYNAMIC_WORD_BYTES*i+0]=(uint8_t)((values[i]>>0)&0xFF);
        }
        if(bytes_remain>=2)
        {
            bytes[HUINTDYNAMIC_WORD_BYTES*i+1]=(uint8_t)((values[i]>>8)&0xFF);
        }
        if(bytes_remain>=3)
        {
            bytes[HUINTDYNAMIC_WORD_BYTES*i+2]=(uint8_t)((values[i]>>16)&0xFF);
        }
        if(bytes_remain>=4)
        {
            bytes[HUINTDYNAMIC_WORD_BYTES*i+3]=(uint8_t)((values[i]>>24)&0xFF);
        }
    }
}

void huintdynamic_store_be(huintdynamic_t *num,uint8_t *bytes,size_t bytes_count)
{
    if(num==NULL || bytes==NULL)
    {
        return;
    }
    size_t words=huintdynamic_words_count(num);
    if(words==0 || words>(SIZE_MAX/HUINTDYNAMIC_WORD_BYTES))
    {
        return;
    }
    const uint32_t *values=huintdynamic_val_const(num);
    size_t capacity_bytes=words*HUINTDYNAMIC_WORD_BYTES;
    if(bytes_count>capacity_bytes)
    {
        size_t bytes_overflow=bytes_count-capacity_bytes;
        memset(bytes,0,bytes_overflow);
        bytes+=bytes_overflow;
        bytes_count-=bytes_overflow;
    }
    for(size_t i=0; i<words; i++)
    {
        if(HUINTDYNAMIC_WORD_BYTES*i>=bytes_count)
        {
            break;
        }
        size_t bytes_remain=bytes_count-HUINTDYNAMIC_WORD_BYTES*i;
        if(bytes_remain>=1)
        {
            bytes[(bytes_count-1)-HUINTDYNAMIC_WORD_BYTES*i-0]=(uint8_t)((values[i]>>0)&0xFF);
        }
        if(bytes_remain>=2)
        {
            bytes[(bytes_count-1)-HUINTDYNAMIC_WORD_BYTES*i-1]=(uint8_t)((values[i]>>8)&0xFF);
        }
        if(bytes_remain>=3)
        {
            bytes[(bytes_count-1)-HUINTDYNAMIC_WORD_BYTES*i-2]=(uint8_t)((values[i]>>16)&0xFF);
        }
        if(bytes_remain>=4)
        {
            bytes[(bytes_count-1)-HUINTDYNAMIC_WORD_BYTES*i-3]=(uint8_t)((values[i]>>24)&0xFF);
        }
    }
}

void huintdynamic_store_uint32(const huintdynamic_t *num,uint32_t* uint32_num)
{
    if(num==NULL || uint32_num==NULL)
    {
        return;
    }
    const uint32_t *values=huintdynamic_val_const(num);
    (*uint32_num)=values[0];
}

void huintdynamic_store_uint64(const huintdynamic_t *num,uint64_t* uint64_num)
{
    if(num==NULL || uint64_num==NULL)
    {
        return;
    }
    const uint32_t *values=huintdynamic_val_const(num);
    (*uint64_num)=((uint64_t)values[0])+(((uint64_t)values[1])<<32);
}

void huintdynamic_copy(huintdynamic_t *dst,const huintdynamic_t *src)
{
    if(dst==NULL || src==NULL)
    {
        return;
    }
    size_t dst_words=huintdynamic_words_count(dst);
    if(dst_words==0)
    {
        return;
    }
    size_t src_words=huintdynamic_words_count(src);
    uint32_t *dst_values=huintdynamic_val_mut(dst);
    const uint32_t *src_values=(src_words!=0)?huintdynamic_val_const(src):NULL;
    huintdynamic_raw_copy_ext(dst_values,dst_words,src_values,src_words);
}

void huintdynamic_bitwise_not(huintdynamic_t *dst,const huintdynamic_t *src)
{
    if(dst==NULL || src==NULL)
    {
        return;
    }
    size_t dst_words=huintdynamic_words_count(dst);
    if(dst_words==0)
    {
        return;
    }
    size_t src_words=huintdynamic_words_count(src);
    uint32_t *dst_values=huintdynamic_val_mut(dst);
    const uint32_t *src_values=(src_words!=0)?huintdynamic_val_const(src):NULL;
    for(size_t i=0; i<dst_words; i++)
    {
        uint32_t value=(i<src_words && src_values!=NULL)?src_values[i]:0;
        dst_values[i]=~value;
    }
}

static void huintdynamic_bitwise_binary(huintdynamic_t *dst,const huintdynamic_t *src1,const huintdynamic_t *src2,uint32_t mode)
{
    if(dst==NULL || src1==NULL || src2==NULL)
    {
        return;
    }
    size_t dst_words=huintdynamic_words_count(dst);
    if(dst_words==0)
    {
        return;
    }
    size_t src1_words=huintdynamic_words_count(src1);
    size_t src2_words=huintdynamic_words_count(src2);
    uint32_t *dst_values=huintdynamic_val_mut(dst);
    const uint32_t *src1_values=(src1_words!=0)?huintdynamic_val_const(src1):NULL;
    const uint32_t *src2_values=(src2_words!=0)?huintdynamic_val_const(src2):NULL;
    for(size_t i=0; i<dst_words; i++)
    {
        uint32_t a=(i<src1_words && src1_values!=NULL)?src1_values[i]:0;
        uint32_t b=(i<src2_words && src2_values!=NULL)?src2_values[i]:0;
        if(mode==0)
        {
            dst_values[i]=(a&b);
        }
        else if(mode==1)
        {
            dst_values[i]=(a|b);
        }
        else
        {
            dst_values[i]=(a^b);
        }
    }
}

void huintdynamic_bitwise_and(huintdynamic_t *dst,const huintdynamic_t *src1,const huintdynamic_t *src2)
{
    huintdynamic_bitwise_binary(dst,src1,src2,0);
}

void huintdynamic_bitwise_or(huintdynamic_t *dst,const huintdynamic_t *src1,const huintdynamic_t *src2)
{
    huintdynamic_bitwise_binary(dst,src1,src2,1);
}

void huintdynamic_bitwise_xor(huintdynamic_t *dst,const huintdynamic_t *src1,const huintdynamic_t *src2)
{
    huintdynamic_bitwise_binary(dst,src1,src2,2);
}

int huintdynamic_compare(const huintdynamic_t *src1,const huintdynamic_t *src2)
{
    if(src1==NULL || src2==NULL)
    {
        return -2;
    }
    size_t src1_words=huintdynamic_words_count(src1);
    size_t src2_words=huintdynamic_words_count(src2);
    if(src1_words==0 || src2_words==0)
    {
        return -2;
    }
    const uint32_t *a=huintdynamic_val_const(src1);
    const uint32_t *b=huintdynamic_val_const(src2);
    return huintdynamic_raw_cmp(a,src1_words,b,src2_words);
}

void huintdynamic_complement(huintdynamic_t *dst,const huintdynamic_t *src)
{
    if(dst==NULL || src==NULL)
    {
        return;
    }
    huintdynamic_bitwise_not(dst,src);
    size_t dst_words=huintdynamic_words_count(dst);
    if(dst_words==0)
    {
        return;
    }
    uint32_t *dst_values=huintdynamic_val_mut(dst);
    uint64_t temp=0;
    for(size_t i=0; i<dst_words; i++)
    {
        if(i==0)
        {
            temp+=((uint64_t)dst_values[i])+1;
        }
        else
        {
            temp+=((uint64_t)dst_values[i]);
        }
        dst_values[i]=(uint32_t)temp;
        temp>>=HUINTDYNAMIC_WORD_BITS;
    }
}

void huintdynamic_left_shift(huintdynamic_t *dst,const huintdynamic_t *src,size_t bits)
{
    if(dst==NULL || src==NULL)
    {
        return;
    }
    size_t dst_words=huintdynamic_words_count(dst);
    if(dst_words==0 || dst_words>(SIZE_MAX/HUINTDYNAMIC_WORD_BITS))
    {
        return;
    }
    size_t dst_bits=dst_words*HUINTDYNAMIC_WORD_BITS;
    if(bits>=dst_bits)
    {
        huintdynamic_load_uint32(dst,0);
        return;
    }
    huintdynamic_copy(dst,src);
    if(bits==0)
    {
        return;
    }
    uint32_t *dst_values=huintdynamic_val_mut(dst);
    size_t word_shift=bits/HUINTDYNAMIC_WORD_BITS;
    uint32_t bit_shift=(uint32_t)(bits%HUINTDYNAMIC_WORD_BITS);
    for(size_t i=dst_words; i>0; i--)
    {
        size_t index=i-1;
        uint64_t value=0;
        if(index>=word_shift)
        {
            size_t src_index=index-word_shift;
            value=((uint64_t)dst_values[src_index])<<bit_shift;
            if(bit_shift!=0 && src_index>0)
            {
                value|=((uint64_t)dst_values[src_index-1])>>(HUINTDYNAMIC_WORD_BITS-bit_shift);
            }
        }
        dst_values[index]=(uint32_t)value;
    }
}

void huintdynamic_right_shift(huintdynamic_t *dst,const huintdynamic_t *src,size_t bits)
{
    if(dst==NULL || src==NULL)
    {
        return;
    }
    size_t dst_words=huintdynamic_words_count(dst);
    if(dst_words==0 || dst_words>(SIZE_MAX/HUINTDYNAMIC_WORD_BITS))
    {
        return;
    }
    size_t dst_bits=dst_words*HUINTDYNAMIC_WORD_BITS;
    if(bits>=dst_bits)
    {
        huintdynamic_load_uint32(dst,0);
        return;
    }
    huintdynamic_copy(dst,src);
    if(bits==0)
    {
        return;
    }
    uint32_t *dst_values=huintdynamic_val_mut(dst);
    size_t word_shift=bits/HUINTDYNAMIC_WORD_BITS;
    uint32_t bit_shift=(uint32_t)(bits%HUINTDYNAMIC_WORD_BITS);
    for(size_t i=0; i<dst_words; i++)
    {
        uint64_t value=0;
        size_t src_index=i+word_shift;
        if(src_index<dst_words)
        {
            value=((uint64_t)dst_values[src_index])>>bit_shift;
            if(bit_shift!=0 && (src_index+1)<dst_words)
            {
                value|=((uint64_t)dst_values[src_index+1])<<(HUINTDYNAMIC_WORD_BITS-bit_shift);
            }
        }
        dst_values[i]=(uint32_t)value;
    }
}

void huintdynamic_bit_set(huintdynamic_t *dst,size_t bits)
{
    if(dst==NULL)
    {
        return;
    }
    size_t words=huintdynamic_words_count(dst);
    if(words==0 || words>(SIZE_MAX/HUINTDYNAMIC_WORD_BITS))
    {
        return;
    }
    if(bits>=words*HUINTDYNAMIC_WORD_BITS)
    {
        return;
    }
    uint32_t *values=huintdynamic_val_mut(dst);
    values[bits/HUINTDYNAMIC_WORD_BITS]|=(1U<<(bits%HUINTDYNAMIC_WORD_BITS));
}

void huintdynamic_bit_clear(huintdynamic_t *dst,size_t bits)
{
    if(dst==NULL)
    {
        return;
    }
    size_t words=huintdynamic_words_count(dst);
    if(words==0 || words>(SIZE_MAX/HUINTDYNAMIC_WORD_BITS))
    {
        return;
    }
    if(bits>=words*HUINTDYNAMIC_WORD_BITS)
    {
        return;
    }
    uint32_t *values=huintdynamic_val_mut(dst);
    values[bits/HUINTDYNAMIC_WORD_BITS]&=(~(1U<<(bits%HUINTDYNAMIC_WORD_BITS)));
}

bool huintdynamic_bit(const huintdynamic_t *dst,size_t bits)
{
    if(dst==NULL)
    {
        return false;
    }
    size_t words=huintdynamic_words_count(dst);
    if(words==0 || words>(SIZE_MAX/HUINTDYNAMIC_WORD_BITS))
    {
        return false;
    }
    if(bits>=words*HUINTDYNAMIC_WORD_BITS)
    {
        return false;
    }
    const uint32_t *values=huintdynamic_val_const(dst);
    return (values[bits/HUINTDYNAMIC_WORD_BITS]&(1U<<(bits%HUINTDYNAMIC_WORD_BITS)))!=0;
}

size_t huintdynamic_clz(const huintdynamic_t *dst)
{
    if(dst==NULL)
    {
        return 0;
    }
    size_t words=huintdynamic_words_count(dst);
    if(words==0 || words>(SIZE_MAX/HUINTDYNAMIC_WORD_BITS))
    {
        return 0;
    }
    const uint32_t *values=huintdynamic_val_const(dst);
    size_t index=words;
    while(index>0)
    {
        index--;
        if(values[index]!=0)
        {
            return (words-1-index)*HUINTDYNAMIC_WORD_BITS+huintdynamic_clz32(values[index]);
        }
    }
    return words*HUINTDYNAMIC_WORD_BITS;
}

size_t huintdynamic_ctz(const huintdynamic_t *dst)
{
    if(dst==NULL)
    {
        return 0;
    }
    size_t words=huintdynamic_words_count(dst);
    if(words==0 || words>(SIZE_MAX/HUINTDYNAMIC_WORD_BITS))
    {
        return 0;
    }
    const uint32_t *values=huintdynamic_val_const(dst);
    for(size_t i=0; i<words; i++)
    {
        if(values[i]!=0)
        {
            return i*HUINTDYNAMIC_WORD_BITS+huintdynamic_ctz32(values[i]);
        }
    }
    return words*HUINTDYNAMIC_WORD_BITS;
}

bool huintdynamic_t_is_zero(const huintdynamic_t *src)
{
    if(src==NULL)
    {
        return false;
    }
    size_t words=huintdynamic_words_count(src);
    if(words==0)
    {
        return false;
    }
    return huintdynamic_raw_is_zero(huintdynamic_val_const(src),words);
}

bool huintdynamic_t_is_one(const huintdynamic_t *src)
{
    if(src==NULL)
    {
        return false;
    }
    size_t words=huintdynamic_words_count(src);
    if(words==0)
    {
        return false;
    }
    const uint32_t *values=huintdynamic_val_const(src);
    if(values[0]!=1)
    {
        return false;
    }
    for(size_t i=1; i<words; i++)
    {
        if(values[i]!=0)
        {
            return false;
        }
    }
    return true;
}

void huintdynamic_add(huintdynamic_t *dst,const huintdynamic_t *src1,const huintdynamic_t *src2)
{
    if(dst==NULL || src1==NULL || src2==NULL)
    {
        return;
    }
    size_t dst_words=huintdynamic_words_count(dst);
    if(dst_words==0)
    {
        return;
    }
    size_t src1_words=huintdynamic_words_count(src1);
    size_t src2_words=huintdynamic_words_count(src2);
    huintdynamic_raw_add(huintdynamic_val_mut(dst),
               (src1_words!=0)?huintdynamic_val_const(src1):NULL,src1_words,
               (src2_words!=0)?huintdynamic_val_const(src2):NULL,src2_words,
               dst_words);
}

void huintdynamic_sub(huintdynamic_t *dst,const huintdynamic_t *src1,const huintdynamic_t *src2)
{
    if(dst==NULL || src1==NULL || src2==NULL)
    {
        return;
    }
    size_t dst_words=huintdynamic_words_count(dst);
    if(dst_words==0)
    {
        return;
    }
    size_t src1_words=huintdynamic_words_count(src1);
    size_t src2_words=huintdynamic_words_count(src2);
    huintdynamic_raw_sub(huintdynamic_val_mut(dst),
               (src1_words!=0)?huintdynamic_val_const(src1):NULL,src1_words,
               (src2_words!=0)?huintdynamic_val_const(src2):NULL,src2_words,
               dst_words);
}

void huintdynamic_mul(huintdynamic_t *state,huintdynamic_t *dst,const huintdynamic_t *src1,const huintdynamic_t *src2)
{
    if(state==NULL || dst==NULL || src1==NULL || src2==NULL)
    {
        return;
    }
    size_t dst_words=huintdynamic_words_count(dst);
    size_t state_words=huintdynamic_words_count(state);
    size_t src1_words=huintdynamic_words_count(src1);
    size_t src2_words=huintdynamic_words_count(src2);
    if(dst_words==0 || state_words<dst_words || src1_words==0 || src2_words==0)
    {
        return;
    }
    uint32_t *state_values=huintdynamic_val_mut(state);
    huintdynamic_raw_mul_trunc(state_values,dst_words,
                     huintdynamic_val_const(src1),src1_words,
                     huintdynamic_val_const(src2),src2_words);
    uint32_t *dst_values=huintdynamic_val_mut(dst);
    for(size_t i=0; i<dst_words; i++)
    {
        dst_values[i]=state_values[i];
    }
}

void huintdynamic_mul_with_external_state(huintdynamic_state_t *state,huintdynamic_t *dst,const huintdynamic_t *src1,const huintdynamic_t *src2)
{
    if(state==NULL)
    {
        return;
    }
    huintdynamic_mul(&state->state[0],dst,src1,src2);
}

void huintdynamic_div(huintdynamic_t *state,huintdynamic_t *state1,huintdynamic_t *state2,huintdynamic_t *dst,const huintdynamic_t *src1,const huintdynamic_t *src2)
{
    if(state==NULL || state1==NULL || state2==NULL || dst==NULL || src1==NULL || src2==NULL)
    {
        return;
    }
    size_t src1_words=huintdynamic_words_count(src1);
    size_t src2_words=huintdynamic_words_count(src2);
    size_t dst_words=huintdynamic_words_count(dst);
    size_t state_words=huintdynamic_words_count(state);
    size_t state1_words=huintdynamic_words_count(state1);
    size_t state2_words=huintdynamic_words_count(state2);
    if(src1_words==0 || src2_words==0 || dst_words==0 || state_words==0 || state1_words==0 || state2_words==0)
    {
        return;
    }
    size_t work_words=src1_words;
    if(src2_words>work_words)
    {
        work_words=src2_words;
    }
    if(dst_words>work_words)
    {
        work_words=dst_words;
    }
    if(state_words<work_words || state1_words<work_words || state2_words<work_words)
    {
        return;
    }
    huintdynamic_raw_divmod(huintdynamic_val_mut(dst),dst_words,
                  huintdynamic_val_mut(state),state_words,
                  huintdynamic_val_const(src1),src1_words,
                  huintdynamic_val_const(src2),src2_words,
                  work_words,huintdynamic_val_mut(state1),huintdynamic_val_mut(state2));
}

void huintdynamic_div_with_external_state(huintdynamic_state_t *state,huintdynamic_t *mod,huintdynamic_t *dst,const huintdynamic_t *src1,const huintdynamic_t *src2)
{
    if(state==NULL || dst==NULL || src1==NULL || src2==NULL)
    {
        return;
    }
    size_t src1_words=huintdynamic_words_count(src1);
    size_t src2_words=huintdynamic_words_count(src2);
    size_t dst_words=huintdynamic_words_count(dst);
    size_t mod_words=(mod!=NULL)?huintdynamic_words_count(mod):0;
    if(src1_words==0 || src2_words==0 || dst_words==0 || (mod!=NULL && mod_words==0))
    {
        return;
    }
    size_t work_words=src1_words;
    if(src2_words>work_words)
    {
        work_words=src2_words;
    }
    if(dst_words>work_words)
    {
        work_words=dst_words;
    }
    if(mod_words>work_words)
    {
        work_words=mod_words;
    }
    size_t block_size=huintdynamic_state_block_size_from_first(state);
    if(block_size==0)
    {
        return;
    }
    huintdynamic_t *blocks[3];
    for(size_t i=0; i<3; i++)
    {
        blocks[i]=huintdynamic_state_block_mut(state,i,block_size);
        if(huintdynamic_words_count(blocks[i])<work_words)
        {
            return;
        }
    }
    huintdynamic_raw_divmod(huintdynamic_val_mut(dst),dst_words,
                  huintdynamic_val_mut(blocks[0]),huintdynamic_words_count(blocks[0]),
                  huintdynamic_val_const(src1),src1_words,
                  huintdynamic_val_const(src2),src2_words,
                  work_words,huintdynamic_val_mut(blocks[1]),huintdynamic_val_mut(blocks[2]));
    if(mod!=NULL)
    {
        huintdynamic_store_raw_padded(mod,huintdynamic_val_const(blocks[0]),huintdynamic_words_count(blocks[0]));
    }
}

static void huintdynamic_power_raw(uint32_t *result,uint32_t *temp,uint32_t *base,
                         const uint32_t *src1,size_t src1_words,
                         const uint32_t *src2,size_t src2_words,
                         size_t work_words,bool *overflow_out)
{
    if(overflow_out!=NULL)
    {
        *overflow_out=false;
    }
    huintdynamic_raw_copy_ext(base,work_words,src1,src1_words);
    huintdynamic_raw_zero(result,work_words);
    if(huintdynamic_raw_is_zero(base,work_words))
    {
        return;
    }
    if(huintdynamic_raw_is_zero(src2,src2_words))
    {
        result[0]=1;
        return;
    }
    result[0]=1;
    size_t bits=huintdynamic_raw_bit_length(src2,src2_words);
    for(size_t i=0; i<bits; i++)
    {
        if(huintdynamic_raw_get_bit(src2,src2_words,i))
        {
            bool overflow=huintdynamic_raw_mul_trunc_ex(temp,work_words,result,work_words,base,work_words);
            for(size_t k=0; k<work_words; k++)
            {
                result[k]=temp[k];
            }
            if(overflow)
            {
                if(overflow_out!=NULL)
                {
                    *overflow_out=true;
                    return;
                }
            }
        }
        if((i+1)<bits)
        {
            bool overflow=huintdynamic_raw_mul_trunc_ex(temp,work_words,base,work_words,base,work_words);
            for(size_t k=0; k<work_words; k++)
            {
                base[k]=temp[k];
            }
            if(overflow)
            {
                if(overflow_out!=NULL)
                {
                    *overflow_out=true;
                    return;
                }
            }
        }
    }
}

void huintdynamic_power(huintdynamic_t *state,huintdynamic_t *state1,huintdynamic_t *state2,huintdynamic_t *dst,const huintdynamic_t *src1,const huintdynamic_t *src2)
{
    if(state==NULL || state1==NULL || state2==NULL || dst==NULL || src1==NULL || src2==NULL)
    {
        return;
    }
    size_t src1_words=huintdynamic_words_count(src1);
    size_t src2_words=huintdynamic_words_count(src2);
    size_t dst_words=huintdynamic_words_count(dst);
    if(src1_words==0 || src2_words==0 || dst_words==0)
    {
        return;
    }
    size_t work_words=src1_words;
    if(src2_words>work_words)
    {
        work_words=src2_words;
    }
    if(dst_words>work_words)
    {
        work_words=dst_words;
    }
    if(huintdynamic_words_count(state)<work_words ||
       huintdynamic_words_count(state1)<work_words ||
       huintdynamic_words_count(state2)<work_words)
    {
        return;
    }
    huintdynamic_power_raw(huintdynamic_val_mut(state),huintdynamic_val_mut(state1),huintdynamic_val_mut(state2),
                 huintdynamic_val_const(src1),src1_words,
                 huintdynamic_val_const(src2),src2_words,
                 work_words,NULL);
    huintdynamic_store_raw_padded(dst,huintdynamic_val_const(state),work_words);
}

void huintdynamic_power_with_external_state(huintdynamic_state_t *state,huintdynamic_t *dst,const huintdynamic_t *src1,const huintdynamic_t *src2)
{
    if(state==NULL || dst==NULL || src1==NULL || src2==NULL)
    {
        return;
    }
    size_t src1_words=huintdynamic_words_count(src1);
    size_t src2_words=huintdynamic_words_count(src2);
    size_t dst_words=huintdynamic_words_count(dst);
    if(src1_words==0 || src2_words==0 || dst_words==0)
    {
        return;
    }
    size_t work_words=src1_words;
    if(src2_words>work_words)
    {
        work_words=src2_words;
    }
    if(dst_words>work_words)
    {
        work_words=dst_words;
    }
    size_t block_size=huintdynamic_state_block_size_from_first(state);
    if(block_size==0)
    {
        return;
    }
    huintdynamic_t *blocks[3];
    for(size_t i=0; i<3; i++)
    {
        blocks[i]=huintdynamic_state_block_mut(state,i,block_size);
        if(huintdynamic_words_count(blocks[i])<work_words)
        {
            return;
        }
    }
    huintdynamic_power_raw(huintdynamic_val_mut(blocks[0]),huintdynamic_val_mut(blocks[1]),huintdynamic_val_mut(blocks[2]),
                 huintdynamic_val_const(src1),src1_words,
                 huintdynamic_val_const(src2),src2_words,
                 work_words,NULL);
    huintdynamic_store_raw_padded(dst,huintdynamic_val_const(blocks[0]),work_words);
}

static void huintdynamic_root_raw(uint32_t *state,uint32_t *state1,uint32_t *state2,uint32_t *state3,uint32_t *state4,
                        huintdynamic_t *dst,const huintdynamic_t *src,size_t src_words,size_t index,size_t work_words)
{
    uint32_t *power_result=state3;
    uint32_t *power_temp=state;
    uint32_t *power_base=state1;
    uint32_t *candidate=state2;
    uint32_t *exponent=state4;

    huintdynamic_raw_zero(candidate,work_words);
    huintdynamic_raw_zero(exponent,work_words);
    exponent[0]=(uint32_t)(((uint64_t)index)&0xFFFFFFFFU);
    exponent[1]=(uint32_t)((((uint64_t)index)>>32)&0xFFFFFFFFU);

    size_t bit_length=huintdynamic_raw_bit_length(huintdynamic_val_const(src),src_words);
    size_t width_bits=work_words*HUINTDYNAMIC_WORD_BITS;
    size_t dst_max_bit=bit_length/index;
    if((bit_length%index)!=0)
    {
        dst_max_bit++;
    }
    if(dst_max_bit>(width_bits/index))
    {
        if(dst_max_bit>0)
        {
            dst_max_bit--;
        }
    }
    for(size_t i=0; i<=dst_max_bit; i++)
    {
        size_t bit_pos=dst_max_bit-i;
        candidate[bit_pos/HUINTDYNAMIC_WORD_BITS]|=(1U<<(bit_pos%HUINTDYNAMIC_WORD_BITS));
        bool power_overflow=false;
        huintdynamic_power_raw(power_result,power_temp,power_base,
                     candidate,work_words,
                     exponent,work_words,
                     work_words,&power_overflow);
        int compare_ret=power_overflow?1:huintdynamic_raw_cmp(power_result,work_words,huintdynamic_val_const(src),src_words);
        if(compare_ret==0)
        {
            break;
        }
        if(compare_ret>0)
        {
            candidate[bit_pos/HUINTDYNAMIC_WORD_BITS]&=(~(1U<<(bit_pos%HUINTDYNAMIC_WORD_BITS)));
        }
    }
    huintdynamic_store_raw_padded(dst,candidate,work_words);
}

void huintdynamic_root(huintdynamic_t *state,huintdynamic_t *state1,huintdynamic_t *state2,huintdynamic_t *state3,huintdynamic_t *state4,huintdynamic_t *dst,const huintdynamic_t *src,size_t index)
{
    if(state==NULL || state1==NULL || state2==NULL || state3==NULL || state4==NULL || dst==NULL || src==NULL)
    {
        return;
    }
    size_t src_words=huintdynamic_words_count(src);
    size_t dst_words=huintdynamic_words_count(dst);
    if(src_words==0 || dst_words==0)
    {
        return;
    }
    size_t work_words=(src_words>dst_words)?src_words:dst_words;
    huintdynamic_t *states[5]={state,state1,state2,state3,state4};
    for(size_t i=0; i<5; i++)
    {
        if(huintdynamic_words_count(states[i])<work_words)
        {
            return;
        }
    }
    if(index==0)
    {
        return;
    }
    if(index==1)
    {
        huintdynamic_copy(dst,src);
        return;
    }
    huintdynamic_root_raw(huintdynamic_val_mut(state),huintdynamic_val_mut(state1),huintdynamic_val_mut(state2),huintdynamic_val_mut(state3),huintdynamic_val_mut(state4),
                dst,src,src_words,index,work_words);
}

void huintdynamic_root_with_external_state(huintdynamic_state_t *state,huintdynamic_t *dst,const huintdynamic_t *src,size_t index)
{
    if(state==NULL || dst==NULL || src==NULL)
    {
        return;
    }
    size_t src_words=huintdynamic_words_count(src);
    size_t dst_words=huintdynamic_words_count(dst);
    if(src_words==0 || dst_words==0)
    {
        return;
    }
    size_t work_words=(src_words>dst_words)?src_words:dst_words;
    size_t block_size=huintdynamic_state_block_size_from_first(state);
    if(block_size==0)
    {
        return;
    }
    huintdynamic_t *blocks[5];
    for(size_t i=0; i<5; i++)
    {
        blocks[i]=huintdynamic_state_block_mut(state,i,block_size);
        if(huintdynamic_words_count(blocks[i])<work_words)
        {
            return;
        }
    }
    if(index==0)
    {
        return;
    }
    if(index==1)
    {
        huintdynamic_copy(dst,src);
        return;
    }
    huintdynamic_root_raw(huintdynamic_val_mut(blocks[0]),huintdynamic_val_mut(blocks[1]),huintdynamic_val_mut(blocks[2]),huintdynamic_val_mut(blocks[3]),huintdynamic_val_mut(blocks[4]),
                dst,src,src_words,index,work_words);
}

static void huintdynamic_power_mod_raw(uint32_t *state,uint32_t *state1,uint32_t *state2,uint32_t *state3,
                             huintdynamic_t *dst,const huintdynamic_t *src1,const huintdynamic_t *src2,const huintdynamic_t *src3,
                             size_t src1_words,size_t src2_words,size_t src3_words,size_t work_words)
{
    uint32_t *result=state;
    uint32_t *base=state1;
    uint32_t *modulus=state2;
    uint32_t *temp=state3;

    huintdynamic_raw_zero(result,work_words);
    if(huintdynamic_raw_is_zero(huintdynamic_val_const(src1),src1_words))
    {
        huintdynamic_store_raw_padded(dst,result,work_words);
        return;
    }
    if(huintdynamic_raw_is_zero(huintdynamic_val_const(src2),src2_words))
    {
        result[0]=1;
        huintdynamic_store_raw_padded(dst,result,work_words);
        return;
    }
    if(huintdynamic_raw_is_zero(huintdynamic_val_const(src3),src3_words))
    {
        huintdynamic_store_raw_padded(dst,result,work_words);
        return;
    }

    huintdynamic_raw_copy_ext(modulus,work_words,huintdynamic_val_const(src3),src3_words);
    size_t modulus_bits=huintdynamic_raw_bit_length(modulus,work_words);
    if(modulus_bits==1)
    {
        huintdynamic_store_raw_padded(dst,result,work_words);
        return;
    }

    huintdynamic_raw_divmod(result,work_words,
                  base,work_words,
                  huintdynamic_val_const(src1),src1_words,
                  huintdynamic_val_const(src3),src3_words,
                  work_words,temp,modulus);
    huintdynamic_raw_copy_ext(modulus,work_words,huintdynamic_val_const(src3),src3_words);
    huintdynamic_raw_zero(result,work_words);
    result[0]=1;

    size_t modulus_words=modulus_bits/HUINTDYNAMIC_WORD_BITS;
    if((modulus_bits%HUINTDYNAMIC_WORD_BITS)!=0)
    {
        modulus_words++;
    }
    if(modulus_words==0 || modulus_words>work_words)
    {
        huintdynamic_store_raw_padded(dst,result,work_words);
        return;
    }

    size_t bits=huintdynamic_raw_bit_length(huintdynamic_val_const(src2),src2_words);
    if((modulus[0]&1U)!=0 && modulus_words>0)
    {
        /* 奇数模数：使用Montgomery模乘，按模数实际有效字宽计算。 */
        uint32_t n0=huintdynamic_mont_n0(modulus[0]);
        huintdynamic_raw_mont_enter(base,modulus,modulus_words);
        huintdynamic_raw_mont_enter(result,modulus,modulus_words);
        const uint32_t *exponent=huintdynamic_val_const(src2);
        for(size_t bit=bits; bit>0; bit--)
        {
            huintdynamic_raw_mont_mul(temp,result,result,modulus,modulus_words,n0);
            for(size_t k=0; k<modulus_words; k++)
            {
                result[k]=temp[k];
            }
            if(huintdynamic_raw_get_bit(exponent,src2_words,bit-1))
            {
                huintdynamic_raw_mont_mul(temp,result,base,modulus,modulus_words,n0);
                for(size_t k=0; k<modulus_words; k++)
                {
                    result[k]=temp[k];
                }
            }
        }
        /* 退出Montgomery域：result * 1 * R^{-1} mod modulus。 */
        huintdynamic_raw_zero(base,modulus_words);
        base[0]=1;
        huintdynamic_raw_mont_mul(temp,result,base,modulus,modulus_words,n0);
        huintdynamic_store_raw_padded(dst,temp,modulus_words);
        return;
    }

    /* 偶数模数：保留逐位加法模乘回退路径。 */
    for(size_t i=0; i<bits; i++)
    {
        if(huintdynamic_raw_get_bit(huintdynamic_val_const(src2),src2_words,i))
        {
            huintdynamic_raw_mod_mul(temp,result,base,modulus,work_words);
            for(size_t k=0; k<work_words; k++)
            {
                result[k]=temp[k];
            }
        }
        if((i+1)<bits)
        {
            huintdynamic_raw_mod_mul(temp,base,base,modulus,work_words);
            for(size_t k=0; k<work_words; k++)
            {
                base[k]=temp[k];
            }
        }
    }
    huintdynamic_store_raw_padded(dst,result,work_words);
}

void huintdynamic_power_mod(huintdynamic_t *state,huintdynamic_t *state1,huintdynamic_t *state2,huintdynamic_t *state3,huintdynamic_t *dst,const huintdynamic_t *src1,const huintdynamic_t *src2,const huintdynamic_t *src3)
{
    if(state==NULL || state1==NULL || state2==NULL || state3==NULL || dst==NULL || src1==NULL || src2==NULL || src3==NULL)
    {
        return;
    }
    size_t src1_words=huintdynamic_words_count(src1);
    size_t src2_words=huintdynamic_words_count(src2);
    size_t src3_words=huintdynamic_words_count(src3);
    size_t dst_words=huintdynamic_words_count(dst);
    if(src1_words==0 || src2_words==0 || src3_words==0 || dst_words==0)
    {
        return;
    }
    size_t work_words=src1_words;
    if(src2_words>work_words)
    {
        work_words=src2_words;
    }
    if(src3_words>work_words)
    {
        work_words=src3_words;
    }
    if(dst_words>work_words)
    {
        work_words=dst_words;
    }
    huintdynamic_t *states[4]={state,state1,state2,state3};
    for(size_t i=0; i<4; i++)
    {
        if(huintdynamic_words_count(states[i])<work_words)
        {
            return;
        }
    }
    huintdynamic_power_mod_raw(huintdynamic_val_mut(state),huintdynamic_val_mut(state1),huintdynamic_val_mut(state2),huintdynamic_val_mut(state3),
                     dst,src1,src2,src3,src1_words,src2_words,src3_words,work_words);
}

void huintdynamic_power_mod_with_external_state(huintdynamic_state_t *state,huintdynamic_t *dst,const huintdynamic_t *src1,const huintdynamic_t *src2,const huintdynamic_t *src3)
{
    if(state==NULL || dst==NULL || src1==NULL || src2==NULL || src3==NULL)
    {
        return;
    }
    size_t src1_words=huintdynamic_words_count(src1);
    size_t src2_words=huintdynamic_words_count(src2);
    size_t src3_words=huintdynamic_words_count(src3);
    size_t dst_words=huintdynamic_words_count(dst);
    if(src1_words==0 || src2_words==0 || src3_words==0 || dst_words==0)
    {
        return;
    }
    size_t work_words=src1_words;
    if(src2_words>work_words)
    {
        work_words=src2_words;
    }
    if(src3_words>work_words)
    {
        work_words=src3_words;
    }
    if(dst_words>work_words)
    {
        work_words=dst_words;
    }
    size_t block_size=huintdynamic_state_block_size_from_first(state);
    if(block_size==0)
    {
        return;
    }
    huintdynamic_t *blocks[4];
    for(size_t i=0; i<4; i++)
    {
        blocks[i]=huintdynamic_state_block_mut(state,i,block_size);
        if(huintdynamic_words_count(blocks[i])<work_words)
        {
            return;
        }
    }
    huintdynamic_power_mod_raw(huintdynamic_val_mut(blocks[0]),huintdynamic_val_mut(blocks[1]),huintdynamic_val_mut(blocks[2]),huintdynamic_val_mut(blocks[3]),
                     dst,src1,src2,src3,src1_words,src2_words,src3_words,work_words);
}

void huintdynamic_gcd(huintdynamic_state_t *state,huintdynamic_t *dst,const huintdynamic_t *src1,const huintdynamic_t *src2)
{
    if(state==NULL || dst==NULL || src1==NULL || src2==NULL)
    {
        return;
    }
    size_t src1_words=huintdynamic_words_count(src1);
    size_t src2_words=huintdynamic_words_count(src2);
    size_t dst_words=huintdynamic_words_count(dst);
    if(src1_words==0 || src2_words==0 || dst_words==0)
    {
        return;
    }
    size_t work_words=src1_words;
    if(src2_words>work_words)
    {
        work_words=src2_words;
    }
    if(dst_words>work_words)
    {
        work_words=dst_words;
    }
    size_t block_size=huintdynamic_state_block_size_from_first(state);
    if(block_size==0)
    {
        return;
    }
    huintdynamic_t *blocks[8];
    for(size_t i=0; i<8; i++)
    {
        blocks[i]=huintdynamic_state_block_mut(state,i,block_size);
        if(huintdynamic_words_count(blocks[i])<work_words)
        {
            return;
        }
    }
    uint32_t *reg0=huintdynamic_val_mut(blocks[0]);
    uint32_t *reg1=huintdynamic_val_mut(blocks[1]);
    uint32_t *reg3=huintdynamic_val_mut(blocks[3]);
    uint32_t *reg4=huintdynamic_val_mut(blocks[4]);
    uint32_t *reg5=huintdynamic_val_mut(blocks[5]);
    uint32_t *reg6=huintdynamic_val_mut(blocks[6]);
    uint32_t *reg7=huintdynamic_val_mut(blocks[7]);

    if(huintdynamic_raw_cmp(huintdynamic_val_const(src1),src1_words,huintdynamic_val_const(src2),src2_words)>=0)
    {
        huintdynamic_raw_copy_ext(reg7,work_words,huintdynamic_val_const(src1),src1_words);
        huintdynamic_raw_copy_ext(reg6,work_words,huintdynamic_val_const(src2),src2_words);
    }
    else
    {
        huintdynamic_raw_copy_ext(reg6,work_words,huintdynamic_val_const(src1),src1_words);
        huintdynamic_raw_copy_ext(reg7,work_words,huintdynamic_val_const(src2),src2_words);
    }
    huintdynamic_raw_zero(reg5,work_words);
    reg5[0]=1;
    huintdynamic_raw_zero(reg3,work_words);
    if(huintdynamic_raw_is_zero(reg6,work_words))
    {
        huintdynamic_store_raw_padded(dst,reg7,work_words);
        return;
    }
    while(true)
    {
        huintdynamic_raw_divmod(reg4,work_words,
                      reg5,work_words,
                      reg7,work_words,
                      reg6,work_words,
                      work_words,reg0,reg1);
        for(size_t i=0; i<work_words; i++)
        {
            reg7[i]=reg6[i];
        }
        for(size_t i=0; i<work_words; i++)
        {
            reg6[i]=reg5[i];
        }
        if(huintdynamic_raw_is_zero(reg5,work_words))
        {
            break;
        }
    }
    huintdynamic_store_raw_padded(dst,reg7,work_words);
}

size_t huintdynamic_dec_number_count(huintdynamic_state_t *state,const huintdynamic_t *src)
{
    if(state==NULL || src==NULL)
    {
        return 0;
    }
    size_t src_words=huintdynamic_words_count(src);
    if(src_words==0)
    {
        return 0;
    }
    size_t block_size=huintdynamic_state_block_size_from_first(state);
    if(block_size==0)
    {
        return 0;
    }
    huintdynamic_t *block=huintdynamic_state_block_mut(state,0,block_size);
    if(huintdynamic_words_count(block)<src_words)
    {
        return 0;
    }
    uint32_t *temp=huintdynamic_val_mut(block);
    huintdynamic_raw_copy_ext(temp,src_words,huintdynamic_val_const(src),src_words);
    size_t count=0;
    while(!huintdynamic_raw_is_zero(temp,src_words))
    {
        huintdynamic_raw_div_small(temp,src_words,10);
        count++;
    }
    return count;
}

size_t huintdynamic_dec_number(huintdynamic_state_t *state,const huintdynamic_t *src,size_t index)
{
    if(state==NULL || src==NULL)
    {
        return 0;
    }
    size_t src_words=huintdynamic_words_count(src);
    if(src_words==0)
    {
        return 0;
    }
    size_t block_size=huintdynamic_state_block_size_from_first(state);
    if(block_size==0)
    {
        return 0;
    }
    huintdynamic_t *block=huintdynamic_state_block_mut(state,0,block_size);
    if(huintdynamic_words_count(block)<src_words)
    {
        return 0;
    }
    uint32_t *temp=huintdynamic_val_mut(block);
    huintdynamic_raw_copy_ext(temp,src_words,huintdynamic_val_const(src),src_words);
    for(size_t i=0;;i++)
    {
        uint32_t digit=huintdynamic_raw_div_small(temp,src_words,10);
        if(i==index)
        {
            return (size_t)digit;
        }
        if(huintdynamic_raw_is_zero(temp,src_words))
        {
            return 0;
        }
    }
}
