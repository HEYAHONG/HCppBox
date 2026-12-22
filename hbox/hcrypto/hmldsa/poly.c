/*
 * ML-DSA多项式运算、采样与编码。
 */
#ifndef HMLDSA_POLY_C
#define HMLDSA_POLY_C
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include "params.h"
#include "reduce.h"
#include "ntt.c"
#include "shake.c"

static void hmldsa_polyz_unpack(hmldsa_poly_t *poly,const uint8_t *input,int32_t gamma1);

static void hmldsa_poly_add(hmldsa_poly_t *result,const hmldsa_poly_t *left,const hmldsa_poly_t *right)
{
    for(size_t i=0; i<HMLDSA_N; i++)
    {
        result->coeffs[i]=left->coeffs[i]+right->coeffs[i];
    }
}

static void hmldsa_poly_sub(hmldsa_poly_t *result,const hmldsa_poly_t *left,const hmldsa_poly_t *right)
{
    for(size_t i=0; i<HMLDSA_N; i++)
    {
        result->coeffs[i]=left->coeffs[i]-right->coeffs[i];
    }
}

static void hmldsa_poly_reduce(hmldsa_poly_t *poly)
{
    for(size_t i=0; i<HMLDSA_N; i++)
    {
        poly->coeffs[i]=hmldsa_reduce32(poly->coeffs[i]);
    }
}

static void hmldsa_poly_caddq(hmldsa_poly_t *poly)
{
    for(size_t i=0; i<HMLDSA_N; i++)
    {
        poly->coeffs[i]=hmldsa_caddq(poly->coeffs[i]);
    }
}

static bool hmldsa_poly_chknorm(const hmldsa_poly_t *poly,int32_t bound)
{
    if((bound<=0) || (bound>((HMLDSA_Q-1)/8)))
    {
        return true;
    }
    for(size_t i=0; i<HMLDSA_N; i++)
    {
        int32_t coefficient=poly->coeffs[i];
        if((coefficient>=bound) || (coefficient<=-bound))
        {
            return true;
        }
    }
    return false;
}

static void hmldsa_poly_pointwise_montgomery(hmldsa_poly_t *result,const hmldsa_poly_t *left,const hmldsa_poly_t *right)
{
    for(size_t i=0; i<HMLDSA_N; i++)
    {
        result->coeffs[i]=hmldsa_montgomery_reduce((int64_t)left->coeffs[i]*right->coeffs[i]);
    }
}

static void hmldsa_poly_power2round(hmldsa_poly_t *high,hmldsa_poly_t *low,const hmldsa_poly_t *value)
{
    for(size_t i=0; i<HMLDSA_N; i++)
    {
        high->coeffs[i]=hmldsa_power2round(&low->coeffs[i],value->coeffs[i]);
    }
}

static void hmldsa_poly_decompose(hmldsa_poly_t *high,hmldsa_poly_t *low,const hmldsa_poly_t *value,int32_t gamma2)
{
    for(size_t i=0; i<HMLDSA_N; i++)
    {
        high->coeffs[i]=hmldsa_decompose(&low->coeffs[i],value->coeffs[i],gamma2);
    }
}

static unsigned int hmldsa_poly_make_hint(hmldsa_poly_t *hint,const hmldsa_poly_t *low,const hmldsa_poly_t *high,int32_t gamma2)
{
    unsigned int ones=0;
    for(size_t i=0; i<HMLDSA_N; i++)
    {
        hint->coeffs[i]=hmldsa_make_hint(low->coeffs[i],high->coeffs[i],gamma2);
        ones+=(unsigned int)hint->coeffs[i];
    }
    return ones;
}

static void hmldsa_poly_use_hint(hmldsa_poly_t *result,const hmldsa_poly_t *value,const hmldsa_poly_t *hint,int32_t gamma2)
{
    for(size_t i=0; i<HMLDSA_N; i++)
    {
        result->coeffs[i]=hmldsa_use_hint(value->coeffs[i],hint->coeffs[i],gamma2);
    }
}

static unsigned int hmldsa_rej_uniform(int32_t *output,unsigned int target,unsigned int offset,const uint8_t *buffer,unsigned int buffer_length)
{
    unsigned int count=offset;
    for(unsigned int position=0; (position+3<=buffer_length) && (count<target); position+=3)
    {
        uint32_t value=((uint32_t)buffer[position]
                       |((uint32_t)buffer[position+1] << 8)
                       |((uint32_t)buffer[position+2] << 16)) & 0x7FFFFF;
        if(value < HMLDSA_Q)
        {
            output[count++]=(int32_t)value;
        }
    }
    return count;
}

static void hmldsa_poly_uniform(hmldsa_poly_t *poly,const uint8_t rho[32],uint16_t nonce)
{
    uint8_t seed[34];
    uint8_t buffer[5*HMLDSA_SHAKE128_RATE];
    hmldsa_shake_ctx_t ctx;

    memcpy(seed,rho,32);
    seed[32]=(uint8_t)(nonce & 0xFF);
    seed[33]=(uint8_t)(nonce >> 8);

    hmldsa_shake_init(&ctx,HMLDSA_SHAKE128_RATE);
    hmldsa_shake_absorb(&ctx,seed,sizeof(seed));
    hmldsa_shake_finalize(&ctx);
    hmldsa_shake_squeeze(&ctx,buffer,sizeof(buffer));

    unsigned int count=hmldsa_rej_uniform(poly->coeffs,HMLDSA_N,0,buffer,sizeof(buffer));
    while(count<HMLDSA_N)
    {
        hmldsa_shake_squeeze(&ctx,buffer,HMLDSA_SHAKE128_RATE);
        count=hmldsa_rej_uniform(poly->coeffs,HMLDSA_N,count,buffer,HMLDSA_SHAKE128_RATE);
    }

    hsecure_zero(buffer,sizeof(buffer));
    hsecure_zero(seed,sizeof(seed));
    hsecure_zero(&ctx,sizeof(ctx));
}

static unsigned int hmldsa_rej_eta(int32_t *output,unsigned int target,unsigned int offset,const uint8_t *buffer,unsigned int buffer_length,int eta)
{
    unsigned int count=offset;
    for(unsigned int position=0; (position<buffer_length) && (count<target); position++)
    {
        uint32_t value0=buffer[position]&0x0F;
        uint32_t value1=buffer[position]>>4;

        if(eta==2)
        {
            if(value0 < 15)
            {
                value0-=((205*value0) >> 10)*5;
                output[count++]=2-(int32_t)value0;
            }
            if((count<target) && (value1 < 15))
            {
                value1-=((205*value1) >> 10)*5;
                output[count++]=2-(int32_t)value1;
            }
        }
        else
        {
            if(value0 < 9)
            {
                output[count++]=4-(int32_t)value0;
            }
            if((count<target) && (value1 < 9))
            {
                output[count++]=4-(int32_t)value1;
            }
        }
    }
    return count;
}

static void hmldsa_poly_uniform_eta(hmldsa_poly_t *poly,const uint8_t seed[64],uint16_t nonce,int eta)
{
    uint8_t extseed[66];
    uint8_t buffer[2*HMLDSA_SHAKE256_RATE];
    hmldsa_shake_ctx_t ctx;
    size_t initial_bytes=(eta==2)?HMLDSA_SHAKE256_RATE:(2*HMLDSA_SHAKE256_RATE);

    memcpy(extseed,seed,64);
    extseed[64]=(uint8_t)(nonce & 0xFF);
    extseed[65]=(uint8_t)(nonce >> 8);

    hmldsa_shake_init(&ctx,HMLDSA_SHAKE256_RATE);
    hmldsa_shake_absorb(&ctx,extseed,sizeof(extseed));
    hmldsa_shake_finalize(&ctx);
    hmldsa_shake_squeeze(&ctx,buffer,initial_bytes);

    unsigned int count=hmldsa_rej_eta(poly->coeffs,HMLDSA_N,0,buffer,(unsigned int)initial_bytes,eta);
    while(count<HMLDSA_N)
    {
        hmldsa_shake_squeeze(&ctx,buffer,HMLDSA_SHAKE256_RATE);
        count=hmldsa_rej_eta(poly->coeffs,HMLDSA_N,count,buffer,HMLDSA_SHAKE256_RATE,eta);
    }

    hsecure_zero(buffer,sizeof(buffer));
    hsecure_zero(extseed,sizeof(extseed));
    hsecure_zero(&ctx,sizeof(ctx));
}

static void hmldsa_poly_uniform_gamma1(hmldsa_poly_t *poly,const uint8_t seed[64],uint16_t nonce,int32_t gamma1)
{
    uint8_t extseed[66];
    uint8_t buffer[HMLDSA_MAX_POLYZ_BYTES];
    size_t packed_bytes=(gamma1==(1 << 17))?576:640;

    memcpy(extseed,seed,64);
    extseed[64]=(uint8_t)(nonce & 0xFF);
    extseed[65]=(uint8_t)(nonce >> 8);

    hmldsa_shake256(buffer,packed_bytes,extseed,sizeof(extseed));
    hmldsa_polyz_unpack(poly,buffer,gamma1);

    hsecure_zero(buffer,sizeof(buffer));
    hsecure_zero(extseed,sizeof(extseed));
}

static void hmldsa_poly_challenge(hmldsa_poly_t *poly,const uint8_t *seed,size_t seed_length,int tau)
{
    uint8_t buffer[HMLDSA_SHAKE256_RATE];
    hmldsa_shake_ctx_t ctx;
    uint64_t signs=0;
    size_t position=8;

    hmldsa_shake_init(&ctx,HMLDSA_SHAKE256_RATE);
    hmldsa_shake_absorb(&ctx,seed,seed_length);
    hmldsa_shake_finalize(&ctx);
    hmldsa_shake_squeeze(&ctx,buffer,sizeof(buffer));

    for(size_t i=0; i<8; i++)
    {
        signs|=(uint64_t)buffer[i] << (8*i);
    }
    memset(poly->coeffs,0,sizeof(poly->coeffs));

    for(size_t i=HMLDSA_N-(size_t)tau; i<HMLDSA_N; i++)
    {
        size_t index;
        do
        {
            if(position>=sizeof(buffer))
            {
                hmldsa_shake_squeeze(&ctx,buffer,sizeof(buffer));
                position=0;
            }
            index=buffer[position++];
        }
        while(index>i);
        poly->coeffs[i]=poly->coeffs[index];
        poly->coeffs[index]=1-2*(int32_t)(signs&1);
        signs>>=1;
    }

    hsecure_zero(buffer,sizeof(buffer));
    hsecure_zero(&ctx,sizeof(ctx));
}

static void hmldsa_polyeta_pack(uint8_t *output,const hmldsa_poly_t *poly,int eta)
{
    if(eta==2)
    {
        for(size_t i=0; i<HMLDSA_N/8; i++)
        {
            uint8_t t[8];
            for(size_t j=0; j<8; j++)
            {
                t[j]=(uint8_t)(2-poly->coeffs[8*i+j]);
            }
            output[3*i+0]=(uint8_t)(t[0]|(t[1] << 3)|(t[2] << 6));
            output[3*i+1]=(uint8_t)((t[2] >> 2)|(t[3] << 1)|(t[4] << 4)|(t[5] << 7));
            output[3*i+2]=(uint8_t)((t[5] >> 1)|(t[6] << 2)|(t[7] << 5));
        }
    }
    else
    {
        for(size_t i=0; i<HMLDSA_N/2; i++)
        {
            uint8_t t0=(uint8_t)(4-poly->coeffs[2*i+0]);
            uint8_t t1=(uint8_t)(4-poly->coeffs[2*i+1]);
            output[i]=(uint8_t)(t0|(t1 << 4));
        }
    }
}

static void hmldsa_polyeta_unpack(hmldsa_poly_t *poly,const uint8_t *input,int eta)
{
    if(eta==2)
    {
        for(size_t i=0; i<HMLDSA_N/8; i++)
        {
            poly->coeffs[8*i+0]=(input[3*i+0] >> 0)&7;
            poly->coeffs[8*i+1]=(input[3*i+0] >> 3)&7;
            poly->coeffs[8*i+2]=((input[3*i+0] >> 6)|(input[3*i+1] << 2))&7;
            poly->coeffs[8*i+3]=(input[3*i+1] >> 1)&7;
            poly->coeffs[8*i+4]=(input[3*i+1] >> 4)&7;
            poly->coeffs[8*i+5]=((input[3*i+1] >> 7)|(input[3*i+2] << 1))&7;
            poly->coeffs[8*i+6]=(input[3*i+2] >> 2)&7;
            poly->coeffs[8*i+7]=(input[3*i+2] >> 5)&7;
            for(size_t j=0; j<8; j++)
            {
                poly->coeffs[8*i+j]=2-poly->coeffs[8*i+j];
            }
        }
    }
    else
    {
        for(size_t i=0; i<HMLDSA_N/2; i++)
        {
            poly->coeffs[2*i+0]=4-(input[i]&0x0F);
            poly->coeffs[2*i+1]=4-(input[i] >> 4);
        }
    }
}

static void hmldsa_polyt1_pack(uint8_t *output,const hmldsa_poly_t *poly)
{
    for(size_t i=0; i<HMLDSA_N/4; i++)
    {
        uint32_t c0=(uint32_t)poly->coeffs[4*i+0];
        uint32_t c1=(uint32_t)poly->coeffs[4*i+1];
        uint32_t c2=(uint32_t)poly->coeffs[4*i+2];
        uint32_t c3=(uint32_t)poly->coeffs[4*i+3];
        output[5*i+0]=(uint8_t)(c0 >> 0);
        output[5*i+1]=(uint8_t)((c0 >> 8)|(c1 << 2));
        output[5*i+2]=(uint8_t)((c1 >> 6)|(c2 << 4));
        output[5*i+3]=(uint8_t)((c2 >> 4)|(c3 << 6));
        output[5*i+4]=(uint8_t)(c3 >> 2);
    }
}

static void hmldsa_polyt1_unpack(hmldsa_poly_t *poly,const uint8_t *input)
{
    for(size_t i=0; i<HMLDSA_N/4; i++)
    {
        poly->coeffs[4*i+0]=((input[5*i+0] >> 0)|((int32_t)input[5*i+1] << 8))&0x3FF;
        poly->coeffs[4*i+1]=((input[5*i+1] >> 2)|((int32_t)input[5*i+2] << 6))&0x3FF;
        poly->coeffs[4*i+2]=((input[5*i+2] >> 4)|((int32_t)input[5*i+3] << 4))&0x3FF;
        poly->coeffs[4*i+3]=((input[5*i+3] >> 6)|((int32_t)input[5*i+4] << 2))&0x3FF;
    }
}

static void hmldsa_polyt0_pack(uint8_t *output,const hmldsa_poly_t *poly)
{
    for(size_t i=0; i<HMLDSA_N/8; i++)
    {
        uint32_t t[8];
        for(size_t j=0; j<8; j++)
        {
            t[j]=(uint32_t)((1 << (HMLDSA_D-1))-poly->coeffs[8*i+j]);
        }
        output[13*i+0]=(uint8_t)(t[0]);
        output[13*i+1]=(uint8_t)((t[0] >> 8)|(t[1] << 5));
        output[13*i+2]=(uint8_t)(t[1] >> 3);
        output[13*i+3]=(uint8_t)((t[1] >> 11)|(t[2] << 2));
        output[13*i+4]=(uint8_t)((t[2] >> 6)|(t[3] << 7));
        output[13*i+5]=(uint8_t)(t[3] >> 1);
        output[13*i+6]=(uint8_t)((t[3] >> 9)|(t[4] << 4));
        output[13*i+7]=(uint8_t)(t[4] >> 4);
        output[13*i+8]=(uint8_t)((t[4] >> 12)|(t[5] << 1));
        output[13*i+9]=(uint8_t)((t[5] >> 7)|(t[6] << 6));
        output[13*i+10]=(uint8_t)(t[6] >> 2);
        output[13*i+11]=(uint8_t)((t[6] >> 10)|(t[7] << 3));
        output[13*i+12]=(uint8_t)(t[7] >> 5);
    }
}

static void hmldsa_polyt0_unpack(hmldsa_poly_t *poly,const uint8_t *input)
{
    for(size_t i=0; i<HMLDSA_N/8; i++)
    {
        poly->coeffs[8*i+0]=(input[13*i+0]|((int32_t)input[13*i+1] << 8))&0x1FFF;
        poly->coeffs[8*i+1]=((input[13*i+1] >> 5)|((int32_t)input[13*i+2] << 3)|((int32_t)input[13*i+3] << 11))&0x1FFF;
        poly->coeffs[8*i+2]=((input[13*i+3] >> 2)|((int32_t)input[13*i+4] << 6))&0x1FFF;
        poly->coeffs[8*i+3]=((input[13*i+4] >> 7)|((int32_t)input[13*i+5] << 1)|((int32_t)input[13*i+6] << 9))&0x1FFF;
        poly->coeffs[8*i+4]=((input[13*i+6] >> 4)|((int32_t)input[13*i+7] << 4)|((int32_t)input[13*i+8] << 12))&0x1FFF;
        poly->coeffs[8*i+5]=((input[13*i+8] >> 1)|((int32_t)input[13*i+9] << 7))&0x1FFF;
        poly->coeffs[8*i+6]=((input[13*i+9] >> 6)|((int32_t)input[13*i+10] << 2)|((int32_t)input[13*i+11] << 10))&0x1FFF;
        poly->coeffs[8*i+7]=((input[13*i+11] >> 3)|((int32_t)input[13*i+12] << 5))&0x1FFF;
        for(size_t j=0; j<8; j++)
        {
            poly->coeffs[8*i+j]=(1 << (HMLDSA_D-1))-poly->coeffs[8*i+j];
        }
    }
}

static void hmldsa_polyz_pack(uint8_t *output,const hmldsa_poly_t *poly,int32_t gamma1)
{
    if(gamma1==(1 << 17))
    {
        for(size_t i=0; i<HMLDSA_N/4; i++)
        {
            uint32_t t[4];
            for(size_t j=0; j<4; j++)
            {
                t[j]=(uint32_t)((1 << 17)-poly->coeffs[4*i+j]);
            }
            output[9*i+0]=(uint8_t)(t[0]);
            output[9*i+1]=(uint8_t)(t[0] >> 8);
            output[9*i+2]=(uint8_t)((t[0] >> 16)|(t[1] << 2));
            output[9*i+3]=(uint8_t)(t[1] >> 6);
            output[9*i+4]=(uint8_t)((t[1] >> 14)|(t[2] << 4));
            output[9*i+5]=(uint8_t)(t[2] >> 4);
            output[9*i+6]=(uint8_t)((t[2] >> 12)|(t[3] << 6));
            output[9*i+7]=(uint8_t)(t[3] >> 2);
            output[9*i+8]=(uint8_t)(t[3] >> 10);
        }
    }
    else
    {
        for(size_t i=0; i<HMLDSA_N/2; i++)
        {
            uint32_t t0=(uint32_t)((1 << 19)-poly->coeffs[2*i+0]);
            uint32_t t1=(uint32_t)((1 << 19)-poly->coeffs[2*i+1]);
            output[5*i+0]=(uint8_t)(t0);
            output[5*i+1]=(uint8_t)(t0 >> 8);
            output[5*i+2]=(uint8_t)((t0 >> 16)|(t1 << 4));
            output[5*i+3]=(uint8_t)(t1 >> 4);
            output[5*i+4]=(uint8_t)(t1 >> 12);
        }
    }
}

static void hmldsa_polyz_unpack(hmldsa_poly_t *poly,const uint8_t *input,int32_t gamma1)
{
    if(gamma1==(1 << 17))
    {
        for(size_t i=0; i<HMLDSA_N/4; i++)
        {
            uint32_t t0=((uint32_t)input[9*i+0]|((uint32_t)input[9*i+1] << 8)|((uint32_t)input[9*i+2] << 16))&0x3FFFF;
            uint32_t t1=(((uint32_t)input[9*i+2] >> 2)|((uint32_t)input[9*i+3] << 6)|((uint32_t)input[9*i+4] << 14))&0x3FFFF;
            uint32_t t2=(((uint32_t)input[9*i+4] >> 4)|((uint32_t)input[9*i+5] << 4)|((uint32_t)input[9*i+6] << 12))&0x3FFFF;
            uint32_t t3=(((uint32_t)input[9*i+6] >> 6)|((uint32_t)input[9*i+7] << 2)|((uint32_t)input[9*i+8] << 10))&0x3FFFF;
            poly->coeffs[4*i+0]=(int32_t)((1U << 17)-t0);
            poly->coeffs[4*i+1]=(int32_t)((1U << 17)-t1);
            poly->coeffs[4*i+2]=(int32_t)((1U << 17)-t2);
            poly->coeffs[4*i+3]=(int32_t)((1U << 17)-t3);
        }
    }
    else
    {
        for(size_t i=0; i<HMLDSA_N/2; i++)
        {
            uint32_t t0=((uint32_t)input[5*i+0]|((uint32_t)input[5*i+1] << 8)|((uint32_t)input[5*i+2] << 16))&0xFFFFF;
            uint32_t t1=(((uint32_t)input[5*i+2] >> 4)|((uint32_t)input[5*i+3] << 4)|((uint32_t)input[5*i+4] << 12))&0xFFFFF;
            poly->coeffs[2*i+0]=(int32_t)((1U << 19)-t0);
            poly->coeffs[2*i+1]=(int32_t)((1U << 19)-t1);
        }
    }
}

static void hmldsa_polyw1_pack(uint8_t *output,const hmldsa_poly_t *poly,int32_t gamma2)
{
    if(gamma2==((HMLDSA_Q-1)/88))
    {
        for(size_t i=0; i<HMLDSA_N/4; i++)
        {
            uint8_t c0=(uint8_t)poly->coeffs[4*i+0];
            uint8_t c1=(uint8_t)poly->coeffs[4*i+1];
            uint8_t c2=(uint8_t)poly->coeffs[4*i+2];
            uint8_t c3=(uint8_t)poly->coeffs[4*i+3];
            output[3*i+0]=(uint8_t)(c0|(c1 << 6));
            output[3*i+1]=(uint8_t)((c1 >> 2)|(c2 << 4));
            output[3*i+2]=(uint8_t)((c2 >> 4)|(c3 << 2));
        }
    }
    else
    {
        for(size_t i=0; i<HMLDSA_N/2; i++)
        {
            output[i]=(uint8_t)((uint8_t)poly->coeffs[2*i+0]|((uint8_t)poly->coeffs[2*i+1] << 4));
        }
    }
}

#endif /* HMLDSA_POLY_C */
