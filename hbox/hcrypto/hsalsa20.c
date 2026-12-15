/***************************************************************
 * Name:      hsalsa20.c
 * Purpose:   实现hsalsa20接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-16
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hsalsa20.h"
#include "hsecurezero.h"
#include "string.h"

#define HSALSA20_GET_UINT32_LE(data,offset) \
    (((uint32_t)(data)[(offset)])|((uint32_t)(data)[(offset)+1]<<8)|((uint32_t)(data)[(offset)+2]<<16)|((uint32_t)(data)[(offset)+3]<<24))
#define HSALSA20_PUT_UINT32_LE(value,buffer,offset) do { \
    (buffer)[(offset)]=(uint8_t)(value); \
    (buffer)[(offset)+1]=(uint8_t)((value)>>8); \
    (buffer)[(offset)+2]=(uint8_t)((value)>>16); \
    (buffer)[(offset)+3]=(uint8_t)((value)>>24); \
} while(0)
#define HSALSA20_ROTL32(value,amount) (((uint32_t)(value)<<(amount))|((uint32_t)(value)>>(32-(amount))))

static void hsalsa20_quarter_round(uint32_t state[16],size_t a,size_t b,size_t c,size_t d)
{
    state[b]^=HSALSA20_ROTL32(state[a]+state[d],7);
    state[c]^=HSALSA20_ROTL32(state[b]+state[a],9);
    state[d]^=HSALSA20_ROTL32(state[c]+state[b],13);
    state[a]^=HSALSA20_ROTL32(state[d]+state[c],18);
}

static void hsalsa20_block(const uint32_t initial_state[16],uint8_t keystream[HSALSA20_BLOCK_SIZE])
{
    uint32_t working_state[16];
    memcpy(working_state,initial_state,sizeof(working_state));

    for(size_t i=0; i<10; i++)
    {
        /* 列轮 */
        hsalsa20_quarter_round(working_state,0,4,8,12);
        hsalsa20_quarter_round(working_state,5,9,13,1);
        hsalsa20_quarter_round(working_state,10,14,2,6);
        hsalsa20_quarter_round(working_state,15,3,7,11);
        /* 行轮 */
        hsalsa20_quarter_round(working_state,0,1,2,3);
        hsalsa20_quarter_round(working_state,5,6,7,4);
        hsalsa20_quarter_round(working_state,10,11,8,9);
        hsalsa20_quarter_round(working_state,15,12,13,14);
    }

    for(size_t i=0; i<16; i++)
    {
        working_state[i]+=initial_state[i];
        HSALSA20_PUT_UINT32_LE(working_state[i],keystream,i*4);
    }
    hsecure_zero(working_state,sizeof(working_state));
}

int hsalsa20_setkey(hsalsa20_context_t *ctx,const uint8_t key[HSALSA20_KEY_SIZE])
{
    if(ctx==NULL || key==NULL)
    {
        return -1;
    }
    memset(ctx,0,sizeof(*ctx));
    ctx->state[0]=0x61707865;
    ctx->state[5]=0x3320646e;
    ctx->state[10]=0x79622d32;
    ctx->state[15]=0x6b206574;
    for(size_t i=0; i<4; i++)
    {
        ctx->state[1+i]=HSALSA20_GET_UINT32_LE(key,i*4);
        ctx->state[11+i]=HSALSA20_GET_UINT32_LE(key,16+i*4);
    }
    ctx->keystream_bytes_used=HSALSA20_BLOCK_SIZE;
    return 0;
}

int hsalsa20_starts(hsalsa20_context_t *ctx,const uint8_t nonce[HSALSA20_NONCE_SIZE],uint64_t counter)
{
    if(ctx==NULL || nonce==NULL)
    {
        return -1;
    }
    ctx->state[6]=HSALSA20_GET_UINT32_LE(nonce,0);
    ctx->state[7]=HSALSA20_GET_UINT32_LE(nonce,4);
    ctx->state[8]=(uint32_t)counter;
    ctx->state[9]=(uint32_t)(counter>>32);
    hsecure_zero(ctx->keystream8,sizeof(ctx->keystream8));
    ctx->keystream_bytes_used=HSALSA20_BLOCK_SIZE;
    return 0;
}

static void hsalsa20_increment_counter(hsalsa20_context_t *ctx)
{
    ctx->state[8]++;
    if(ctx->state[8]==0)
    {
        ctx->state[9]++;
    }
}

int hsalsa20_update(hsalsa20_context_t *ctx,size_t length,const uint8_t *input,uint8_t *output)
{
    if(ctx==NULL)
    {
        return -1;
    }
    if(length==0)
    {
        return 0;
    }
    if(input==NULL || output==NULL)
    {
        return -1;
    }
    size_t offset=0;
    while(length>0 && ctx->keystream_bytes_used<HSALSA20_BLOCK_SIZE)
    {
        output[offset]=input[offset]^ctx->keystream8[ctx->keystream_bytes_used];
        ctx->keystream_bytes_used++;
        offset++;
        length--;
    }
    while(length>=HSALSA20_BLOCK_SIZE)
    {
        hsalsa20_block(ctx->state,ctx->keystream8);
        hsalsa20_increment_counter(ctx);
        for(size_t i=0; i<HSALSA20_BLOCK_SIZE; i++)
        {
            output[offset+i]=input[offset+i]^ctx->keystream8[i];
        }
        offset+=HSALSA20_BLOCK_SIZE;
        length-=HSALSA20_BLOCK_SIZE;
    }
    if(length>0)
    {
        hsalsa20_block(ctx->state,ctx->keystream8);
        hsalsa20_increment_counter(ctx);
        for(size_t i=0; i<length; i++)
        {
            output[offset+i]=input[offset+i]^ctx->keystream8[i];
        }
        ctx->keystream_bytes_used=length;
    }
    return 0;
}

int hsalsa20_crypt(const uint8_t key[HSALSA20_KEY_SIZE],const uint8_t nonce[HSALSA20_NONCE_SIZE],uint64_t counter,size_t length,const uint8_t *input,uint8_t *output)
{
    hsalsa20_context_t ctx;
    int ret=hsalsa20_setkey(&ctx,key);
    if(ret==0)
    {
        ret=hsalsa20_starts(&ctx,nonce,counter);
    }
    if(ret==0)
    {
        ret=hsalsa20_update(&ctx,length,input,output);
    }
    hsecure_zero(&ctx,sizeof(ctx));
    return ret;
}

#undef HSALSA20_GET_UINT32_LE
#undef HSALSA20_PUT_UINT32_LE
#undef HSALSA20_ROTL32
