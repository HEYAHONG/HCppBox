/*
 * ML-DSA有限域与舍入辅助函数。
 */
#ifndef HMLDSA_REDUCE_H
#define HMLDSA_REDUCE_H
#include <stdint.h>
#include "params.h"

/** \brief Montgomery约减:返回a*2^-32 mod q的等价整数 */
static int32_t hmldsa_montgomery_reduce(int64_t value)
{
    const uint64_t qinv=58728449ULL;
    int32_t factor=(int32_t)((uint64_t)value*qinv);
    return (int32_t)((value-(int64_t)factor*HMLDSA_Q) >> 32);
}

/** \brief 将|a|<2^31-2^22的整数约减到[-6283009,6283009] */
static int32_t hmldsa_reduce32(int32_t value)
{
    int32_t quotient=(value+(1 << 22)) >> 23;
    return value-quotient*HMLDSA_Q;
}

/** \brief 将(-q,q)内整数映射到[0,q) */
static int32_t hmldsa_caddq(int32_t value)
{
    return value+((value >> 31)&HMLDSA_Q);
}

/** \brief Power2Round,返回a1,通过a0输出低13位 */
static int32_t hmldsa_power2round(int32_t *a0,int32_t value)
{
    int32_t a1=(value+(1 << (HMLDSA_D-1))-1) >> HMLDSA_D;
    *a0=value-(a1 << HMLDSA_D);
    return a1;
}

/** \brief Decompose,返回高位a1,通过a0输出低位 */
static int32_t hmldsa_decompose(int32_t *a0,int32_t value,int32_t gamma2)
{
    int32_t a1=(value+127) >> 7;

    if(gamma2==((HMLDSA_Q-1)/32))
    {
        a1=(a1*1025+(1 << 21)) >> 22;
        a1&=15;
    }
    else
    {
        a1=(a1*11275+(1 << 23)) >> 24;
        a1^=((43-a1) >> 31)&a1;
    }

    *a0=value-a1*2*gamma2;
    *a0-=(((HMLDSA_Q-1)/2-*a0) >> 31)&HMLDSA_Q;
    return a1;
}

/** \brief MakeHint */
static int32_t hmldsa_make_hint(int32_t a0,int32_t a1,int32_t gamma2)
{
    if((a0 > gamma2) || (a0 < -gamma2) || ((a0==-gamma2) && (a1!=0)))
    {
        return 1;
    }
    return 0;
}

/** \brief UseHint */
static int32_t hmldsa_use_hint(int32_t value,int32_t hint,int32_t gamma2)
{
    int32_t a0;
    int32_t a1=hmldsa_decompose(&a0,value,gamma2);

    if(hint==0)
    {
        return a1;
    }

    if(gamma2==((HMLDSA_Q-1)/32))
    {
        if(a0 > 0)
        {
            return (a1+1)&15;
        }
        return (a1-1)&15;
    }

    if(a0 > 0)
    {
        return (a1==43)?0:a1+1;
    }
    return (a1==0)?43:a1-1;
}

#endif /* HMLDSA_REDUCE_H */
