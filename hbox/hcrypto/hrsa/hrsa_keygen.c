/***************************************************************
 * Name:      hrsa_keygen.c
 * Purpose:   实现RSA密钥生成与CRT运算
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-03
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "../hrsa.h"
#include "../hsecurezero.h"
#include "hdefaults.h"
#include "stddef.h"

#ifndef HRSA_KEYGEN_MAX_ATTEMPTS
#define HRSA_KEYGEN_MAX_ATTEMPTS 100000
#endif // HRSA_KEYGEN_MAX_ATTEMPTS

#ifndef HRSA_KEYGEN_MR_ROUNDS
#define HRSA_KEYGEN_MR_ROUNDS 8
#endif // HRSA_KEYGEN_MR_ROUNDS

#define HRSA_KEYGEN_MAX_BYTES (4128/8)
#define HRSA_KEYGEN_MAX_PRIME_BYTES (HRSA_KEYGEN_MAX_BYTES/2)


static bool hrsa_keygen_bytes_mod_small(const uint8_t *bytes,size_t bytes_length,uint32_t mod,uint32_t *remainder)
{
    if((bytes == NULL) || (mod == 0) || (remainder == NULL))
    {
        return false;
    }
    uint32_t current = 0;
    for(size_t i = 0; i < bytes_length; i++)
    {
        current = (current * 256 + bytes[i]) % mod;
    }
    *remainder = current;
    return true;
}

#define HRSA_CRT_CONTEXT_MAGIC ((size_t)0x48524352U)
#define HRSA_CRT_CONTEXT_DEFAULT_BITS ((size_t)4096)
#define HRSA_CRT_CONTEXT_SCRATCH_COUNT ((size_t)16)
#define HRSA_CRT_CONTEXT_STATE_COUNT ((size_t)4)
#define HRSA_CRT_CONTEXT_BLOCK_COUNT (HRSA_CRT_CONTEXT_SCRATCH_COUNT+HRSA_CRT_CONTEXT_STATE_COUNT)

struct hrsa_crt_context
{
    size_t magic;
    size_t modulus_bits;
    size_t key_bytes;
    size_t block_size;
    size_t size;
};

struct hrsa_crt_context_align_probe
{
    char c;
    struct hrsa_crt_context ctx;
};

struct hrsa_crt_dynamic_align_probe
{
    char c;
    huintdynamic_t num;
};

static size_t hrsa_crt_context_alignment_internal(void)
{
    size_t ctx_align=offsetof(struct hrsa_crt_context_align_probe,ctx);
    size_t block_align=offsetof(struct hrsa_crt_dynamic_align_probe,num);
    if(ctx_align==0)
    {
        ctx_align=1;
    }
    if(block_align==0)
    {
        block_align=1;
    }
    return (ctx_align>block_align)?ctx_align:block_align;
}

static bool hrsa_crt_context_align_up(size_t value,size_t align,size_t *result)
{
    if((result==NULL) || (align==0) || (value>(SIZE_MAX-(align-1))))
    {
        return false;
    }
    size_t aligned=value+align-1;
    aligned-=aligned%align;
    *result=aligned;
    return true;
}

static size_t hrsa_crt_context_blocks_offset(void)
{
    size_t offset=0;
    size_t align=hrsa_crt_context_alignment_internal();
    if(!hrsa_crt_context_align_up(sizeof(struct hrsa_crt_context),align,&offset))
    {
        return 0;
    }
    return offset;
}

static bool hrsa_crt_context_is_valid(const hrsa_crt_context_t *ctx)
{
    if(ctx==NULL)
    {
        return false;
    }
    size_t align=hrsa_crt_context_alignment_internal();
    if((align==0) || (((uintptr_t)ctx)%align)!=0)
    {
        return false;
    }
    if(ctx->magic!=HRSA_CRT_CONTEXT_MAGIC)
    {
        return false;
    }
    if((ctx->modulus_bits==0) || (ctx->modulus_bits>(SIZE_MAX-7)))
    {
        return false;
    }
    size_t block_size=huintdynamic_size(ctx->modulus_bits);
    if((block_size==0) || (ctx->block_size!=block_size))
    {
        return false;
    }
    if(ctx->key_bytes!=((ctx->modulus_bits+7)/8))
    {
        return false;
    }
    size_t total_size=hrsa_crt_context_size_for_bits(ctx->modulus_bits);
    if((total_size==0) || (ctx->size!=total_size))
    {
        return false;
    }
    return true;
}

static huintdynamic_t *hrsa_crt_context_block(hrsa_crt_context_t *ctx,size_t index)
{
    if((ctx==NULL) || (index>=HRSA_CRT_CONTEXT_BLOCK_COUNT))
    {
        return NULL;
    }
    size_t offset=hrsa_crt_context_blocks_offset();
    if(offset==0)
    {
        return NULL;
    }
    uint8_t *base=(uint8_t *)(void *)ctx;
    return (huintdynamic_t *)(void *)(base+offset+index*ctx->block_size);
}

static const huintdynamic_t *hrsa_crt_context_block_const(const hrsa_crt_context_t *ctx,size_t index)
{
    if((ctx==NULL) || (index>=HRSA_CRT_CONTEXT_BLOCK_COUNT))
    {
        return NULL;
    }
    size_t offset=hrsa_crt_context_blocks_offset();
    if(offset==0)
    {
        return NULL;
    }
    const uint8_t *base=(const uint8_t *)(const void *)ctx;
    return (const huintdynamic_t *)(const void *)(base+offset+index*ctx->block_size);
}

size_t hrsa_crt_context_alignment(void)
{
    return hrsa_crt_context_alignment_internal();
}

size_t hrsa_crt_context_bits(const hrsa_crt_context_t *ctx)
{
    if(!hrsa_crt_context_is_valid(ctx))
    {
        return 0;
    }
    return ctx->modulus_bits;
}

size_t hrsa_crt_context_size_for_bits(size_t bits)
{
    if((bits==0) || (bits>(SIZE_MAX-7)))
    {
        return 0;
    }
    size_t block_size=huintdynamic_size(bits);
    if(block_size==0)
    {
        return 0;
    }
    size_t align=hrsa_crt_context_alignment_internal();
    size_t offset=0;
    if(!hrsa_crt_context_align_up(sizeof(struct hrsa_crt_context),align,&offset))
    {
        return 0;
    }
    if(block_size>((SIZE_MAX-offset)/HRSA_CRT_CONTEXT_BLOCK_COUNT))
    {
        return 0;
    }
    return offset+block_size*HRSA_CRT_CONTEXT_BLOCK_COUNT;
}

hrsa_crt_context_t *hrsa_crt_context_init_for_bits(void *buffer,size_t buffer_size,size_t bits)
{
    if(buffer==NULL)
    {
        return NULL;
    }
    size_t needed=hrsa_crt_context_size_for_bits(bits);
    if((needed==0) || (buffer_size<needed))
    {
        return NULL;
    }
    size_t align=hrsa_crt_context_alignment_internal();
    if((align==0) || (((uintptr_t)buffer)%align)!=0)
    {
        return NULL;
    }
    size_t block_size=huintdynamic_size(bits);
    size_t offset=hrsa_crt_context_blocks_offset();
    if((block_size==0) || (offset==0))
    {
        return NULL;
    }
    hrsa_crt_context_t *ctx=(hrsa_crt_context_t *)buffer;
    memset(ctx,0,needed);
    uint8_t *base=(uint8_t *)buffer;
    for(size_t i=0; i<HRSA_CRT_CONTEXT_BLOCK_COUNT; i++)
    {
        huintdynamic_t *block=huintdynamic_init(base+offset+i*block_size,block_size,bits);
        if(block==NULL)
        {
            hsecure_zero(buffer,needed);
            return NULL;
        }
    }
    ctx->modulus_bits=bits;
    ctx->key_bytes=(bits+7)/8;
    ctx->block_size=block_size;
    ctx->size=needed;
    ctx->magic=HRSA_CRT_CONTEXT_MAGIC;
    return ctx;
}

size_t hrsa_crt_context_size(void)
{
    return hrsa_crt_context_size_for_bits(HRSA_CRT_CONTEXT_DEFAULT_BITS);
}

hrsa_crt_context_t *hrsa_crt_context_init(void *buffer,size_t buffer_size)
{
    return hrsa_crt_context_init_for_bits(buffer,buffer_size,HRSA_CRT_CONTEXT_DEFAULT_BITS);
}

void hrsa_crt_context_deinit(hrsa_crt_context_t *ctx)
{
    if(ctx==NULL)
    {
        return;
    }
    if(hrsa_crt_context_is_valid(ctx))
    {
        size_t total_size=ctx->size;
        hsecure_zero(ctx,total_size);
    }
    else
    {
        hsecure_zero(ctx,sizeof(*ctx));
    }
}

hrsa_crt_context_t *hrsa_crt_context_create_for_bits(size_t bits)
{
    size_t size=hrsa_crt_context_size_for_bits(bits);
    if(size==0)
    {
        return NULL;
    }
    void *buffer=hmalloc(size);
    if(buffer==NULL)
    {
        return NULL;
    }
    hrsa_crt_context_t *ctx=hrsa_crt_context_init_for_bits(buffer,size,bits);
    if(ctx==NULL)
    {
        hfree(buffer);
    }
    return ctx;
}

hrsa_crt_context_t *hrsa_crt_context_create(void)
{
    return hrsa_crt_context_create_for_bits(HRSA_CRT_CONTEXT_DEFAULT_BITS);
}

void hrsa_crt_context_destroy(hrsa_crt_context_t *ctx)
{
    if(ctx!=NULL)
    {
        hrsa_crt_context_deinit(ctx);
        hfree(ctx);
    }
}

#if HRSA_BLINDING
#define HRSA_CRT_BLIND_RANDOM_ATTEMPTS ((size_t)16)

static void hrsa_crt_context_clear_blocks(hrsa_crt_context_t *ctx)
{
    if(ctx==NULL)
    {
        return;
    }
    for(size_t i=0; i<HRSA_CRT_CONTEXT_BLOCK_COUNT; i++)
    {
        huintdynamic_t *block=hrsa_crt_context_block(ctx,i);
        if(block!=NULL)
        {
            huintdynamic_load_uint32(block,0);
        }
    }
}

static bool hrsa_crt_blind_exponent_compute(huintdynamic_t *prime,const huintdynamic_t *exponent,huintdynamic_t *blinded,
    huintdynamic_t *tmp_prime_minus_one,huintdynamic_t *tmp_scalar,huintdynamic_t *tmp_mul_state)
{
    if((prime==NULL) || (exponent==NULL) || (blinded==NULL) || (tmp_prime_minus_one==NULL)
            || (tmp_scalar==NULL) || (tmp_mul_state==NULL))
    {
        return false;
    }
    if(huintdynamic_t_is_zero(prime) || huintdynamic_t_is_one(prime))
    {
        huintdynamic_load_uint32(blinded,0);
        huintdynamic_load_uint32(tmp_prime_minus_one,0);
        huintdynamic_load_uint32(tmp_scalar,0);
        huintdynamic_load_uint32(tmp_mul_state,0);
        return false;
    }
    huintdynamic_load_uint32(tmp_scalar,1);
    huintdynamic_sub(tmp_prime_minus_one,prime,tmp_scalar);
    uint32_t scalar=0;
    bool got_scalar=false;
    for(size_t attempt=0; attempt<HRSA_CRT_BLIND_RANDOM_ATTEMPTS; attempt++)
    {
        if(hgetrandom(&scalar,sizeof(scalar),0)!=(hgetrandom_ssize_t)sizeof(scalar))
        {
            scalar=0;
            break;
        }
        if(scalar!=0)
        {
            got_scalar=true;
            break;
        }
    }
    if(!got_scalar)
    {
        huintdynamic_load_uint32(blinded,0);
        huintdynamic_load_uint32(tmp_prime_minus_one,0);
        huintdynamic_load_uint32(tmp_scalar,0);
        huintdynamic_load_uint32(tmp_mul_state,0);
        return false;
    }
    huintdynamic_load_uint32(tmp_scalar,scalar);
    scalar=0;
    huintdynamic_mul(tmp_mul_state,blinded,tmp_prime_minus_one,tmp_scalar);
    huintdynamic_add(blinded,blinded,exponent);
    huintdynamic_load_uint32(tmp_prime_minus_one,0);
    huintdynamic_load_uint32(tmp_scalar,0);
    huintdynamic_load_uint32(tmp_mul_state,0);
    return true;
}
#endif

static bool hrsa_crt_encipher_compute(hrsa_crt_context_t *ctx,uint8_t *output,size_t output_length)
{
    huintdynamic_t *crt_p=hrsa_crt_context_block(ctx,0);
    huintdynamic_t *crt_q=hrsa_crt_context_block(ctx,1);
    huintdynamic_t *crt_dp=hrsa_crt_context_block(ctx,2);
    huintdynamic_t *crt_dq=hrsa_crt_context_block(ctx,3);
    huintdynamic_t *crt_qinv=hrsa_crt_context_block(ctx,4);
    huintdynamic_t *crt_message=hrsa_crt_context_block(ctx,5);
    huintdynamic_t *crt_message_p=hrsa_crt_context_block(ctx,6);
    huintdynamic_t *crt_message_q=hrsa_crt_context_block(ctx,7);
    huintdynamic_t *crt_m1=hrsa_crt_context_block(ctx,8);
    huintdynamic_t *crt_m2=hrsa_crt_context_block(ctx,9);
    huintdynamic_t *crt_diff=hrsa_crt_context_block(ctx,10);
    huintdynamic_t *crt_temp=hrsa_crt_context_block(ctx,11);
    huintdynamic_t *crt_remainder=hrsa_crt_context_block(ctx,12);
    huintdynamic_t *crt_quotient=hrsa_crt_context_block(ctx,13);
    huintdynamic_t *crt_div_state1=hrsa_crt_context_block(ctx,14);
    huintdynamic_t *crt_div_state2=hrsa_crt_context_block(ctx,15);
    huintdynamic_t *crt_state0=hrsa_crt_context_block(ctx,16);
    huintdynamic_t *crt_state1=hrsa_crt_context_block(ctx,17);
    huintdynamic_t *crt_state2=hrsa_crt_context_block(ctx,18);
    huintdynamic_t *crt_state3=hrsa_crt_context_block(ctx,19);
    if((crt_p==NULL) || (crt_q==NULL) || (crt_dp==NULL) || (crt_dq==NULL) || (crt_qinv==NULL)
            || (crt_message==NULL) || (crt_message_p==NULL) || (crt_message_q==NULL)
            || (crt_m1==NULL) || (crt_m2==NULL) || (crt_diff==NULL) || (crt_temp==NULL)
            || (crt_remainder==NULL) || (crt_quotient==NULL)
            || (crt_div_state1==NULL) || (crt_div_state2==NULL)
            || (crt_state0==NULL) || (crt_state1==NULL) || (crt_state2==NULL) || (crt_state3==NULL))
    {
        return false;
    }

#if HRSA_BLINDING
    if(!hrsa_crt_blind_exponent_compute(crt_p,crt_dp,crt_diff,crt_remainder,crt_quotient,crt_div_state1)
            || !hrsa_crt_blind_exponent_compute(crt_q,crt_dq,crt_temp,crt_remainder,crt_quotient,crt_div_state1))
    {
        hrsa_crt_context_clear_blocks(ctx);
        return false;
    }
#endif
    huintdynamic_div(crt_message_p,crt_div_state1,crt_div_state2,crt_quotient,crt_message,crt_p);
    huintdynamic_div(crt_message_q,crt_div_state1,crt_div_state2,crt_quotient,crt_message,crt_q);
#if HRSA_BLINDING
    huintdynamic_power_mod(crt_state0,crt_state1,crt_state2,crt_state3,crt_m1,crt_message_p,crt_diff,crt_p);
    huintdynamic_power_mod(crt_state0,crt_state1,crt_state2,crt_state3,crt_m2,crt_message_q,crt_temp,crt_q);
#else
    huintdynamic_power_mod(crt_state0,crt_state1,crt_state2,crt_state3,crt_m1,crt_message_p,crt_dp,crt_p);
    huintdynamic_power_mod(crt_state0,crt_state1,crt_state2,crt_state3,crt_m2,crt_message_q,crt_dq,crt_q);
#endif

    /* 复用crt_message_p作为m2 mod p */
    huintdynamic_div(crt_message_p,crt_div_state1,crt_div_state2,crt_quotient,crt_m2,crt_p);
    if(huintdynamic_compare(crt_m1,crt_message_p)>=0)
    {
        huintdynamic_sub(crt_diff,crt_m1,crt_message_p);
    }
    else
    {
        huintdynamic_sub(crt_temp,crt_p,crt_message_p);
        huintdynamic_add(crt_diff,crt_m1,crt_temp);
    }
    /* 复用crt_temp作为乘积、crt_diff作为h*q */
    huintdynamic_mul(crt_div_state1,crt_temp,crt_diff,crt_qinv);
    huintdynamic_div(crt_remainder,crt_div_state1,crt_div_state2,crt_quotient,crt_temp,crt_p);
    huintdynamic_mul(crt_div_state1,crt_diff,crt_remainder,crt_q);
    huintdynamic_add(crt_m1,crt_m2,crt_diff);
    huintdynamic_store_be(crt_m1,output,output_length);
#if HRSA_BLINDING
    hrsa_crt_context_clear_blocks(ctx);
#endif
    return true;
}

static bool hrsa_crt_dynamic_bit_length(const huintdynamic_t *value,size_t *bits_out)
{
    if((value==NULL) || (bits_out==NULL))
    {
        return false;
    }
    size_t words=huintdynamic_words_count(value);
    if((words==0) || (words>(SIZE_MAX/32)))
    {
        return false;
    }
    size_t leading_zero=huintdynamic_clz(value);
    if(leading_zero>(words*32))
    {
        return false;
    }
    *bits_out=words*32-leading_zero;
    return true;
}

static bool hrsa_crt_dynamic_operand_is_valid(const hrsa_crt_context_t *ctx,const huintdynamic_t *operand)
{
    if((ctx==NULL) || (operand==NULL))
    {
        return false;
    }
    const huintdynamic_t *ctx_block=hrsa_crt_context_block_const(ctx,0);
    if(ctx_block==NULL)
    {
        return false;
    }
    size_t ctx_words=huintdynamic_words_count(ctx_block);
    size_t operand_words=huintdynamic_words_count(operand);
    if((ctx_words==0) || (operand_words==0) || (operand_words>ctx_words))
    {
        return false;
    }
    if(ctx->key_bytes>(SIZE_MAX/8))
    {
        return false;
    }
    size_t operand_bits=0;
    if(!hrsa_crt_dynamic_bit_length(operand,&operand_bits))
    {
        return false;
    }
    if(operand_bits>(ctx->key_bytes*8))
    {
        return false;
    }
    return true;
}

bool hrsa_crt_encipher(hrsa_crt_context_t *ctx,
    const uint8_t *p,size_t p_length,
    const uint8_t *q,size_t q_length,
    const uint8_t *dp,size_t dp_length,
    const uint8_t *dq,size_t dq_length,
    const uint8_t *qinv,size_t qinv_length,
    const uint8_t *input,size_t input_length,
    uint8_t *output,size_t output_length)
{
    if(!hrsa_crt_context_is_valid(ctx))
    {
        return false;
    }
    if((p==NULL) || (q==NULL) || (dp==NULL) || (dq==NULL) || (qinv==NULL) || (input==NULL) || (output==NULL))
    {
        return false;
    }
    if((p_length==0) || (q_length==0) || (dp_length==0) || (dq_length==0) || (qinv_length==0)
            || (input_length==0) || (output_length==0))
    {
        return false;
    }
    size_t key_bytes=ctx->key_bytes;
    if((p_length>key_bytes) || (q_length>key_bytes) || (dp_length>key_bytes) || (dq_length>key_bytes)
            || (qinv_length>key_bytes) || (input_length>key_bytes) || (output_length>key_bytes))
    {
        return false;
    }

    huintdynamic_t *crt_p=hrsa_crt_context_block(ctx,0);
    huintdynamic_t *crt_q=hrsa_crt_context_block(ctx,1);
    huintdynamic_t *crt_dp=hrsa_crt_context_block(ctx,2);
    huintdynamic_t *crt_dq=hrsa_crt_context_block(ctx,3);
    huintdynamic_t *crt_qinv=hrsa_crt_context_block(ctx,4);
    huintdynamic_t *crt_message=hrsa_crt_context_block(ctx,5);
    if((crt_p==NULL) || (crt_q==NULL) || (crt_dp==NULL) || (crt_dq==NULL) || (crt_qinv==NULL) || (crt_message==NULL))
    {
        return false;
    }

    huintdynamic_load_be(crt_p,p,p_length);
    huintdynamic_load_be(crt_q,q,q_length);
    huintdynamic_load_be(crt_dp,dp,dp_length);
    huintdynamic_load_be(crt_dq,dq,dq_length);
    huintdynamic_load_be(crt_qinv,qinv,qinv_length);
    huintdynamic_load_be(crt_message,input,input_length);

    return hrsa_crt_encipher_compute(ctx,output,output_length);
}

bool hrsa_crt_encipher_huintdynamic(hrsa_crt_context_t *ctx,
    const huintdynamic_t *p,const huintdynamic_t *q,
    const huintdynamic_t *dp,const huintdynamic_t *dq,const huintdynamic_t *qinv,
    const uint8_t *input,size_t input_length,
    uint8_t *output,size_t output_length)
{
    if(!hrsa_crt_context_is_valid(ctx))
    {
        return false;
    }
    if((p==NULL) || (q==NULL) || (dp==NULL) || (dq==NULL) || (qinv==NULL) || (input==NULL) || (output==NULL))
    {
        return false;
    }
    if((input_length==0) || (output_length==0))
    {
        return false;
    }
    size_t key_bytes=ctx->key_bytes;
    if((input_length>key_bytes) || (output_length>key_bytes))
    {
        return false;
    }
    const huintdynamic_t *operands[5]= {p,q,dp,dq,qinv};
    for(size_t i=0; i<sizeof(operands)/sizeof(operands[0]); i++)
    {
        if(!hrsa_crt_dynamic_operand_is_valid(ctx,operands[i]) || huintdynamic_t_is_zero(operands[i]))
        {
            return false;
        }
    }

    huintdynamic_t *crt_p=hrsa_crt_context_block(ctx,0);
    huintdynamic_t *crt_q=hrsa_crt_context_block(ctx,1);
    huintdynamic_t *crt_dp=hrsa_crt_context_block(ctx,2);
    huintdynamic_t *crt_dq=hrsa_crt_context_block(ctx,3);
    huintdynamic_t *crt_qinv=hrsa_crt_context_block(ctx,4);
    huintdynamic_t *crt_message=hrsa_crt_context_block(ctx,5);
    if((crt_p==NULL) || (crt_q==NULL) || (crt_dp==NULL) || (crt_dq==NULL) || (crt_qinv==NULL) || (crt_message==NULL))
    {
        return false;
    }
    huintdynamic_copy(crt_p,p);
    huintdynamic_copy(crt_q,q);
    huintdynamic_copy(crt_dp,dp);
    huintdynamic_copy(crt_dq,dq);
    huintdynamic_copy(crt_qinv,qinv);
    huintdynamic_load_be(crt_message,input,input_length);

    return hrsa_crt_encipher_compute(ctx,output,output_length);
}

static uint32_t hrsa_keygen_small_inverse(uint32_t value,uint32_t modulus)
{
    int64_t t = 0;
    int64_t new_t = 1;
    int64_t r = modulus;
    int64_t new_r = value;
    while(new_r != 0)
    {
        int64_t q = r / new_r;
        int64_t tmp = t - q * new_t;
        t = new_t;
        new_t = tmp;
        tmp = r - q * new_r;
        r = new_r;
        new_r = tmp;
    }
    if(r != 1)
    {
        return 0;
    }
    if(t < 0)
    {
        t += modulus;
    }
    return (uint32_t)t;
}

#define HRSA_KEYGEN_IMPLEMENT(bits,wbits) \
static bool hrsa##bits##_is_prime(hrsa##bits##_keygen_context_t *ctx,const huint##wbits##_t *number) \
{ \
    huint##wbits##_t *tmp = ctx->tmp; \
    huint##wbits##_load_uint32(&tmp[4],1); \
    huint##wbits##_sub(&tmp[0],number,&tmp[4]); \
    size_t s = huint##wbits##_ctz(&tmp[0]); \
    huint##wbits##_copy(&tmp[1],&tmp[0]); \
    huint##wbits##_right_shift(&tmp[1],&tmp[1],s); \
    for(unsigned int round = 0; round < HRSA_KEYGEN_MR_ROUNDS; round++) \
    { \
        uint32_t base = 0; \
        if(hgetrandom(&base,sizeof(base),0) != (hgetrandom_ssize_t)sizeof(base)) \
        { \
            return false; \
        } \
        base = 2 + (base % 0xFFFFFFFD); \
        huint##wbits##_load_uint32(&tmp[3],base); \
        huint##wbits##_power_mod(&tmp[8],&tmp[9],&tmp[10],&tmp[11],&tmp[2],&tmp[3],&tmp[1],number); \
        if((huint##wbits##_compare(&tmp[2],&tmp[4]) == 0) || (huint##wbits##_compare(&tmp[2],&tmp[0]) == 0)) \
        { \
            continue; \
        } \
        bool passed = false; \
        for(size_t i = 1; i < s; i++) \
        { \
            huint##wbits##_mul(&tmp[12],&tmp[5],&tmp[2],&tmp[2]); \
            huint##wbits##_div(&tmp[6],&tmp[13],&tmp[14],&tmp[7],&tmp[5],number); \
            huint##wbits##_copy(&tmp[2],&tmp[6]); \
            if(huint##wbits##_compare(&tmp[2],&tmp[0]) == 0) \
            { \
                passed = true; \
                break; \
            } \
            if(huint##wbits##_compare(&tmp[2],&tmp[4]) == 0) \
            { \
                return false; \
            } \
        } \
        if(!passed) \
        { \
            return false; \
        } \
    } \
    return true; \
} \
static bool hrsa##bits##_generate_prime(hrsa##bits##_keygen_context_t *ctx,size_t prime_bits,huint##wbits##_t *prime) \
{ \
    static const uint32_t small_primes[] = \
    { \
        3,5,7,11,13,17,19,23,29,31,37,41,43,47,53,59,61,67,71,73, \
        79,83,89,97,101,103,107,109,113,127,131,137,139,149,151,157, \
        163,167,173,179,181,191,193,197,199,211,223,227,229,233,239, \
        241,251,257,263,269,271,277,281,283,293,307,311,313,317,331, \
        337,347,349,353,359,367,373,379,383,389,397,401,409,419,421, \
        431,433,439,443,449,457,461,463,467,479,487,491,499,503,509, \
        521,523,541,547,557,563,569,571,577,587,593,599,601,607,613, \
        617,619,631,641,643,647,653,659,661,673,677,683,691,701,709, \
        719,727,733,739,743,751,757,761,769,773,787,797,809,811,821, \
        823,827,829,839,853,857,859,863,877,881,883,887,907,911,919, \
        929,937,941,947,953,967,971,977,983,991,997 \
    }; \
    size_t bytes_length = prime_bits/8; \
    if((bytes_length == 0) || (bytes_length > HRSA_KEYGEN_MAX_PRIME_BYTES)) \
    { \
        return false; \
    } \
    uint8_t bytes[HRSA_KEYGEN_MAX_PRIME_BYTES]; \
    bool generated = false; \
    for(size_t attempt = 0; attempt < HRSA_KEYGEN_MAX_ATTEMPTS; attempt++) \
    { \
        if(hgetrandom(bytes,bytes_length,0) != (hgetrandom_ssize_t)bytes_length) \
        { \
            break; \
        } \
        bytes[0] |= 0xC0; \
        bytes[bytes_length-1] |= 0x01; \
        bool divisible = false; \
        for(size_t i = 0; i < sizeof(small_primes)/sizeof(small_primes[0]); i++) \
        { \
            uint32_t remainder = 0; \
            if(hrsa_keygen_bytes_mod_small(bytes,bytes_length,small_primes[i],&remainder) && (remainder == 0)) \
            { \
                divisible = true; \
                break; \
            } \
        } \
        if(divisible) \
        { \
            continue; \
        } \
        huint##wbits##_load_be(prime,bytes,bytes_length); \
        if(hrsa##bits##_is_prime(ctx,prime)) \
        { \
            generated = true; \
            break; \
        } \
    } \
    hsecure_zero(bytes,sizeof(bytes)); \
    return generated; \
} \
static bool hrsa##bits##_inverse_exponent(hrsa##bits##_keygen_context_t *ctx,const huint##wbits##_t *exponent,const huint##wbits##_t *modulus,huint##wbits##_t *result) \
{ \
    huint##wbits##_t *tmp = ctx->tmp; \
    uint8_t buffer[HRSA_KEYGEN_MAX_BYTES]; \
    huint##wbits##_store_be((huint##wbits##_t *)modulus,buffer,sizeof(buffer)); \
    uint32_t modulus_mod_exponent = 0; \
    uint32_t exponent_value = (uint32_t)exponent->val[0]; \
    if((exponent_value == 0) || !hrsa_keygen_bytes_mod_small(buffer,sizeof(buffer),exponent_value,&modulus_mod_exponent)) \
    { \
        return false; \
    } \
    uint32_t inverse = hrsa_keygen_small_inverse(modulus_mod_exponent,exponent_value); \
    if(inverse == 0) \
    { \
        return false; \
    } \
    uint32_t k = (exponent_value - inverse) % exponent_value; \
    huint##wbits##_load_uint32(&tmp[4],k); \
    huint##wbits##_mul(&tmp[8],&tmp[5],modulus,&tmp[4]); \
    huint##wbits##_add(&tmp[5],&tmp[5],&tmp[0]); \
    huint##wbits##_div(&tmp[9],&tmp[6],&tmp[7],result,&tmp[5],exponent); \
    return huint##wbits##_t_is_zero(&tmp[9]); \
} \
bool hrsa##bits##_private_key_crt_is_ok(const hrsa##bits##_private_key_crt_t *key) \
{ \
    if(key == NULL) \
    { \
        return false; \
    } \
    if(huint##bits##_t_is_zero(&key->n) || huint##bits##_t_is_zero(&key->e) || huint##bits##_t_is_zero(&key->d) \
            || huint##bits##_t_is_zero(&key->p) || huint##bits##_t_is_zero(&key->q) \
            || huint##bits##_t_is_zero(&key->dp) || huint##bits##_t_is_zero(&key->dq) || huint##bits##_t_is_zero(&key->qinv)) \
    { \
        return false; \
    } \
    huint##bits##_t product; \
    huint##bits##_mul_with_stack(&product,&key->p,&key->q); \
    return huint##bits##_compare(&product,&key->n) == 0; \
} \
bool hrsa##bits##_keygen_with_exponent(hrsa##bits##_keygen_context_t *ctx,hrsa##bits##_public_key_t *public_key,hrsa##bits##_private_key_t *private_key,hrsa##bits##_private_key_crt_t *private_key_crt,uint32_t exponent) \
{ \
    if((ctx == NULL) || ((public_key == NULL) && (private_key == NULL) && (private_key_crt == NULL))) \
    { \
        return false; \
    } \
    if((exponent < 3U) || ((exponent & 1U) == 0)) \
    { \
        return false; \
    } \
    huint##wbits##_t *p = &ctx->p; \
    huint##wbits##_t *q = &ctx->q; \
    huint##wbits##_t *n = &ctx->n; \
    huint##wbits##_t *e = &ctx->e; \
    huint##wbits##_t *d = &ctx->d; \
    huint##wbits##_t *dp = &ctx->dp; \
    huint##wbits##_t *dq = &ctx->dq; \
    huint##wbits##_t *qinv = &ctx->qinv; \
    huint##wbits##_t *tmp = ctx->tmp; \
    uint8_t buffer[HRSA_KEYGEN_MAX_BYTES]; \
    size_t n_length = sizeof(huint##bits##_t); \
    size_t prime_length = n_length/2; \
    bool ret = false; \
    huint##wbits##_load_uint32(&tmp[0],1); \
    huint##wbits##_load_uint32(e,exponent); \
    for(size_t attempt = 0; attempt < 16; attempt++) \
    { \
        if(!hrsa##bits##_generate_prime(ctx,bits/2,p)) goto exit; \
        do \
        { \
            if(!hrsa##bits##_generate_prime(ctx,bits/2,q)) goto exit; \
        } \
        while(huint##wbits##_compare(p,q) == 0); \
        huint##wbits##_load_uint32(&tmp[0],1); \
        huint##wbits##_mul(&tmp[12],n,p,q); \
        huint##wbits##_sub(&tmp[1],p,&tmp[0]); \
        huint##wbits##_sub(&tmp[2],q,&tmp[0]); \
        huint##wbits##_mul(&tmp[12],&tmp[3],&tmp[1],&tmp[2]); \
        if(!hrsa##bits##_inverse_exponent(ctx,e,&tmp[3],d)) continue; \
        huint##wbits##_div(dp,&tmp[5],&tmp[6],&tmp[7],d,&tmp[1]); \
        huint##wbits##_div(dq,&tmp[5],&tmp[6],&tmp[7],d,&tmp[2]); \
        huint##wbits##_div(&tmp[8],&tmp[5],&tmp[6],&tmp[7],q,p); \
        huint##wbits##_sub(&tmp[9],&tmp[1],&tmp[0]); \
        huint##wbits##_copy(&tmp[13],&tmp[8]); \
        huint##wbits##_power_mod(&tmp[8],&tmp[10],&tmp[11],&tmp[12],qinv,&tmp[13],&tmp[9],p); \
        if(public_key != NULL) \
        { \
            huint##wbits##_store_be(n,buffer,n_length); \
            huint##bits##_load_be(&public_key->n,buffer,n_length); \
            huint##wbits##_store_be(e,buffer,sizeof(uint32_t)); \
            huint##bits##_load_be(&public_key->e,buffer,sizeof(uint32_t)); \
        } \
        if(private_key != NULL) \
        { \
            huint##wbits##_store_be(n,buffer,n_length); \
            huint##bits##_load_be(&private_key->n,buffer,n_length); \
            huint##wbits##_store_be(d,buffer,n_length); \
            huint##bits##_load_be(&private_key->d,buffer,n_length); \
        } \
        if(private_key_crt != NULL) \
        { \
            memset(private_key_crt,0,sizeof(*private_key_crt)); \
            huint##wbits##_store_be(n,buffer,n_length); \
            huint##bits##_load_be(&private_key_crt->n,buffer,n_length); \
            huint##wbits##_store_be(e,buffer,sizeof(uint32_t)); \
            huint##bits##_load_be(&private_key_crt->e,buffer,sizeof(uint32_t)); \
            huint##wbits##_store_be(d,buffer,n_length); \
            huint##bits##_load_be(&private_key_crt->d,buffer,n_length); \
            huint##wbits##_store_be(p,buffer,prime_length); \
            huint##bits##_load_be(&private_key_crt->p,buffer,prime_length); \
            huint##wbits##_store_be(q,buffer,prime_length); \
            huint##bits##_load_be(&private_key_crt->q,buffer,prime_length); \
            huint##wbits##_store_be(dp,buffer,prime_length); \
            huint##bits##_load_be(&private_key_crt->dp,buffer,prime_length); \
            huint##wbits##_store_be(dq,buffer,prime_length); \
            huint##bits##_load_be(&private_key_crt->dq,buffer,prime_length); \
            huint##wbits##_store_be(qinv,buffer,prime_length); \
            huint##bits##_load_be(&private_key_crt->qinv,buffer,prime_length); \
        } \
        ret = true; \
        break; \
    } \
exit: \
    hsecure_zero(buffer,sizeof(buffer)); \
    hsecure_zero(ctx,sizeof(*ctx)); \
    return ret; \
} \
bool hrsa##bits##_keygen(hrsa##bits##_keygen_context_t *ctx,hrsa##bits##_public_key_t *public_key,hrsa##bits##_private_key_t *private_key,hrsa##bits##_private_key_crt_t *private_key_crt) \
{ \
    return hrsa##bits##_keygen_with_exponent(ctx,public_key,private_key,private_key_crt,65537); \
} \
bool hrsa##bits##_encipher_crt(hrsa_crt_context_t *ctx,hrsa##bits##_cipher_message_t cipher_message,const hrsa##bits##_data_block_t data_block,const hrsa##bits##_private_key_crt_t *key) \
{ \
    if((ctx == NULL) || (cipher_message == NULL) || (data_block == NULL) || (key == NULL)) \
    { \
        return false; \
    } \
    if(!hrsa_crt_context_is_valid(ctx) || (ctx->modulus_bits < bits)) \
    { \
        return false; \
    } \
    uint8_t p_bytes[sizeof(key->p)]; \
    uint8_t q_bytes[sizeof(key->q)]; \
    uint8_t dp_bytes[sizeof(key->dp)]; \
    uint8_t dq_bytes[sizeof(key->dq)]; \
    uint8_t qinv_bytes[sizeof(key->qinv)]; \
    huint##bits##_store_be((huint##bits##_t *)&key->p,p_bytes,sizeof(key->p)); \
    huint##bits##_store_be((huint##bits##_t *)&key->q,q_bytes,sizeof(key->q)); \
    huint##bits##_store_be((huint##bits##_t *)&key->dp,dp_bytes,sizeof(key->dp)); \
    huint##bits##_store_be((huint##bits##_t *)&key->dq,dq_bytes,sizeof(key->dq)); \
    huint##bits##_store_be((huint##bits##_t *)&key->qinv,qinv_bytes,sizeof(key->qinv)); \
    bool ret=hrsa_crt_encipher(ctx, \
        p_bytes,sizeof(p_bytes), \
        q_bytes,sizeof(q_bytes), \
        dp_bytes,sizeof(dp_bytes), \
        dq_bytes,sizeof(dq_bytes), \
        qinv_bytes,sizeof(qinv_bytes), \
        data_block,sizeof(hrsa##bits##_data_block_t), \
        cipher_message,sizeof(hrsa##bits##_cipher_message_t)); \
    hsecure_zero(p_bytes,sizeof(p_bytes)); \
    hsecure_zero(q_bytes,sizeof(q_bytes)); \
    hsecure_zero(dp_bytes,sizeof(dp_bytes)); \
    hsecure_zero(dq_bytes,sizeof(dq_bytes)); \
    hsecure_zero(qinv_bytes,sizeof(qinv_bytes)); \
    return ret; \
} \
/* 兼容层:旧接口忽略ctx并按位数在堆上创建CRT上下文;无堆调用请使用legacy_with_scratch。 */ \
bool hrsa##bits##_encipher_crt_legacy(hrsa##bits##_context_t *ctx,hrsa##bits##_cipher_message_t cipher_message,const hrsa##bits##_data_block_t data_block,const hrsa##bits##_private_key_crt_t *key) \
{ \
    (void)ctx; \
    if((cipher_message == NULL) || (data_block == NULL) || (key == NULL)) \
    { \
        return false; \
    } \
    hrsa_crt_context_t *crt=hrsa_crt_context_create_for_bits(bits); \
    if(crt==NULL) \
    { \
        return false; \
    } \
    bool ret=hrsa##bits##_encipher_crt(crt,cipher_message,data_block,key); \
    hrsa_crt_context_destroy(crt); \
    return ret; \
} \
bool hrsa##bits##_encipher_crt_legacy_with_scratch(void *scratch,size_t scratch_size,hrsa##bits##_cipher_message_t cipher_message,const hrsa##bits##_data_block_t data_block,const hrsa##bits##_private_key_crt_t *key) \
{ \
    if((scratch == NULL) || (cipher_message == NULL) || (data_block == NULL) || (key == NULL)) \
    { \
        return false; \
    } \
    hrsa_crt_context_t *crt=hrsa_crt_context_init_for_bits(scratch,scratch_size,bits); \
    if(crt == NULL) \
    { \
        return false; \
    } \
    bool ret=hrsa##bits##_encipher_crt(crt,cipher_message,data_block,key); \
    hrsa_crt_context_deinit(crt); \
    return ret; \
}

HRSA_KEYGEN_IMPLEMENT(1024,1056)
HRSA_KEYGEN_IMPLEMENT(2048,2080)
HRSA_KEYGEN_IMPLEMENT(3072,3104)
HRSA_KEYGEN_IMPLEMENT(4096,4128)

#undef HRSA_KEYGEN_IMPLEMENT
