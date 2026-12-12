/*
 * SHAKE128/SHAKE256增量实现,供ML-DSA使用。
 *
 * Keccak-f[1600]采用常见的紧凑实现(参考公有领域的tiny_sha3/TweetFIPS202),
 * 支持吸收后连续多次squeeze,以满足拒绝采样的需要。
 */
#ifndef HMLDSA_SHAKE_C
#define HMLDSA_SHAKE_C
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define HMLDSA_SHAKE128_RATE 168
#define HMLDSA_SHAKE256_RATE 136

typedef struct
{
    uint64_t state[25];
    size_t position;
    size_t rate;
} hmldsa_shake_ctx_t;

static uint64_t hmldsa_rol64(uint64_t value,unsigned int shift)
{
    return (value << shift) | (value >> (64 - shift));
}

static void hmldsa_keccakf1600(uint64_t state[25])
{
    static const uint64_t round_constants[24]=
    {
        0x0000000000000001ULL,0x0000000000008082ULL,
        0x800000000000808AULL,0x8000000080008000ULL,
        0x000000000000808BULL,0x0000000080000001ULL,
        0x8000000080008081ULL,0x8000000000008009ULL,
        0x000000000000008AULL,0x0000000000000088ULL,
        0x0000000080008009ULL,0x000000008000000AULL,
        0x000000008000808BULL,0x800000000000008BULL,
        0x8000000000008089ULL,0x8000000000008003ULL,
        0x8000000000008002ULL,0x8000000000000080ULL,
        0x000000000000800AULL,0x800000008000000AULL,
        0x8000000080008081ULL,0x8000000000008080ULL,
        0x0000000080000001ULL,0x8000000080008008ULL
    };
    static const unsigned int rotation[24]=
    {
        1,3,6,10,15,21,28,36,45,55,2,14,27,41,56,8,25,43,62,18,39,61,20,44
    };
    static const unsigned int permutation[24]=
    {
        10,7,11,17,18,3,5,16,8,21,24,4,15,23,19,13,12,2,20,14,22,9,6,1
    };
    uint64_t column[5];
    uint64_t current;
    size_t round,index,row;

    for(round=0; round<24; round++)
    {
        for(index=0; index<5; index++)
        {
            column[index]=state[index]^state[index+5]^state[index+10]^state[index+15]^state[index+20];
        }
        for(index=0; index<5; index++)
        {
            uint64_t value=column[(index+4)%5]^hmldsa_rol64(column[(index+1)%5],1);
            for(row=0; row<25; row+=5)
            {
                state[row+index]^=value;
            }
        }

        current=state[1];
        for(index=0; index<24; index++)
        {
            size_t target=permutation[index];
            column[0]=state[target];
            state[target]=hmldsa_rol64(current,rotation[index]);
            current=column[0];
        }

        for(row=0; row<25; row+=5)
        {
            for(index=0; index<5; index++)
            {
                column[index]=state[row+index];
            }
            for(index=0; index<5; index++)
            {
                state[row+index]^=(~column[(index+1)%5])&column[(index+2)%5];
            }
        }

        state[0]^=round_constants[round];
    }
}

static void hmldsa_shake_init(hmldsa_shake_ctx_t *ctx,size_t rate)
{
    memset(ctx,0,sizeof(*ctx));
    ctx->rate=rate;
}

static void hmldsa_shake_absorb(hmldsa_shake_ctx_t *ctx,const uint8_t *input,size_t input_length)
{
    for(size_t i=0; i<input_length; i++)
    {
        ctx->state[ctx->position/8]^=(uint64_t)input[i] << (8*(ctx->position%8));
        ctx->position++;
        if(ctx->position==ctx->rate)
        {
            hmldsa_keccakf1600(ctx->state);
            ctx->position=0;
        }
    }
}

static void hmldsa_shake_finalize(hmldsa_shake_ctx_t *ctx)
{
    ctx->state[ctx->position/8]^=(uint64_t)0x1F << (8*(ctx->position%8));
    ctx->state[(ctx->rate-1)/8]^=(uint64_t)0x80 << (8*((ctx->rate-1)%8));
    hmldsa_keccakf1600(ctx->state);
    ctx->position=0;
}

static void hmldsa_shake_squeeze(hmldsa_shake_ctx_t *ctx,uint8_t *output,size_t output_length)
{
    for(size_t i=0; i<output_length; i++)
    {
        if(ctx->position==ctx->rate)
        {
            hmldsa_keccakf1600(ctx->state);
            ctx->position=0;
        }
        output[i]=(uint8_t)(ctx->state[ctx->position/8] >> (8*(ctx->position%8)));
        ctx->position++;
    }
}

static void hmldsa_shake256(uint8_t *output,size_t output_length,const uint8_t *input,size_t input_length)
{
    hmldsa_shake_ctx_t ctx;
    hmldsa_shake_init(&ctx,HMLDSA_SHAKE256_RATE);
    hmldsa_shake_absorb(&ctx,input,input_length);
    hmldsa_shake_finalize(&ctx);
    hmldsa_shake_squeeze(&ctx,output,output_length);
    hsecure_zero(&ctx,sizeof(ctx));
}

#endif /* HMLDSA_SHAKE_C */
