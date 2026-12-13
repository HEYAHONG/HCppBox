/***************************************************************
 * Name:      hblake2.c
 * Purpose:   实现BLAKE2接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-03
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hblake2.h"
#include "string.h"
#include "hsecurezero.h"

static const uint8_t hblake2_sigma[12][16]=
{
    { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9,10,11,12,13,14,15},
    {14,10, 4, 8, 9,15,13, 6, 1,12, 0, 2,11, 7, 5, 3},
    {11, 8,12, 0, 5, 2,15,13,10,14, 3, 6, 7, 1, 9, 4},
    { 7, 9, 3, 1,13,12,11,14, 2, 6, 5,10, 4, 0,15, 8},
    { 9, 0, 5, 7, 2, 4,10,15,14, 1,11,12, 6, 8, 3,13},
    { 2,12, 6,10, 0,11, 8, 3, 4,13, 7, 5,15,14, 1, 9},
    {12, 5, 1,15,14,13, 4,10, 0, 7, 6, 3, 9, 2, 8,11},
    {13,11, 7,14,12, 1, 3, 9, 5, 0,15, 4, 8, 6, 2,10},
    { 6,15,14, 9,11, 3, 0, 8,12, 2,13, 7, 1, 4,10, 5},
    {10, 2, 8, 4, 7, 6, 1, 5,15,11, 9,14, 3,12,13, 0},
    { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9,10,11,12,13,14,15},
    {14,10, 4, 8, 9,15,13, 6, 1,12, 0, 2,11, 7, 5, 3}
};

static const uint64_t hblake2b_iv[8]=
{
    0x6A09E667F3BCC908ull,0xBB67AE8584CAA73Bull,
    0x3C6EF372FE94F82Bull,0xA54FF53A5F1D36F1ull,
    0x510E527FADE682D1ull,0x9B05688C2B3E6C1Full,
    0x1F83D9ABFB41BD6Bull,0x5BE0CD19137E2179ull
};

static const uint32_t hblake2s_iv[8]=
{
    0x6A09E667ul,0xBB67AE85ul,0x3C6EF372ul,0xA54FF53Aul,
    0x510E527Ful,0x9B05688Cul,0x1F83D9ABul,0x5BE0CD19ul
};

static uint64_t hblake2b_load64(const uint8_t *p)
{
    return ((uint64_t)p[0])|((uint64_t)p[1]<<8)|((uint64_t)p[2]<<16)|((uint64_t)p[3]<<24)
           |((uint64_t)p[4]<<32)|((uint64_t)p[5]<<40)|((uint64_t)p[6]<<48)|((uint64_t)p[7]<<56);
}

static void hblake2b_store64(uint8_t *p,uint64_t v)
{
    for(size_t i=0;i<8;i++)
    {
        p[i]=(uint8_t)(v>>(8*i));
    }
}

static void hblake2b_compress(hblake2b_context_t *ctx,const uint8_t block[HBLAKE2B_BLOCK_SIZE],bool last)
{
    uint64_t m[16];
    uint64_t v[16];
    for(size_t i=0;i<16;i++)
    {
        m[i]=hblake2b_load64(&block[8*i]);
    }
    for(size_t i=0;i<8;i++)
    {
        v[i]=ctx->h[i];
        v[i+8]=hblake2b_iv[i];
    }
    v[12]^=ctx->t[0];
    v[13]^=ctx->t[1];
    if(last)
    {
        v[14]=~v[14];
    }
#define HBLAKE2B_G(a,b,c,d,x,y) \
    do { \
        v[a]=v[a]+v[b]+x; v[d]=(v[d]^v[a]); v[d]=((v[d]<<32)|(v[d]>>32)); \
        v[c]=v[c]+v[d]; v[b]=(v[b]^v[c]); v[b]=((v[b]<<40)|(v[b]>>24)); \
        v[a]=v[a]+v[b]+y; v[d]=(v[d]^v[a]); v[d]=((v[d]<<48)|(v[d]>>16)); \
        v[c]=v[c]+v[d]; v[b]=(v[b]^v[c]); v[b]=((v[b]<<1)|(v[b]>>63)); \
    } while(0)
    for(size_t r=0;r<12;r++)
    {
        const uint8_t *s=hblake2_sigma[r];
        HBLAKE2B_G(0,4,8,12,m[s[0]],m[s[1]]);
        HBLAKE2B_G(1,5,9,13,m[s[2]],m[s[3]]);
        HBLAKE2B_G(2,6,10,14,m[s[4]],m[s[5]]);
        HBLAKE2B_G(3,7,11,15,m[s[6]],m[s[7]]);
        HBLAKE2B_G(0,5,10,15,m[s[8]],m[s[9]]);
        HBLAKE2B_G(1,6,11,12,m[s[10]],m[s[11]]);
        HBLAKE2B_G(2,7,8,13,m[s[12]],m[s[13]]);
        HBLAKE2B_G(3,4,9,14,m[s[14]],m[s[15]]);
    }
#undef HBLAKE2B_G
    for(size_t i=0;i<8;i++)
    {
        ctx->h[i]^=v[i]^v[i+8];
    }
}

static int hblake2b_init(hblake2b_context_t *ctx,size_t output_length,const uint8_t *key,size_t key_length)
{
    if((ctx==NULL)||(output_length==0)||(output_length>HBLAKE2B_MAX_OUTPUT_SIZE)||(key_length>HBLAKE2B_MAX_OUTPUT_SIZE))
    {
        return -1;
    }
    if((key==NULL)&&(key_length>0))
    {
        return -1;
    }
    memset(ctx,0,sizeof(*ctx));
    for(size_t i=0;i<8;i++)
    {
        ctx->h[i]=hblake2b_iv[i];
    }
    ctx->h[0]^=0x01010000ull^((uint64_t)key_length<<8)^(uint64_t)output_length;
    ctx->output_length=output_length;
    if(key_length>0)
    {
        memcpy(ctx->buffer,key,key_length);
        ctx->buffer_length=HBLAKE2B_BLOCK_SIZE;
    }
    return 0;
}

int hblake2b_starts(hblake2b_context_t *ctx,size_t output_length)
{
    return hblake2b_init(ctx,output_length,NULL,0);
}

int hblake2b_starts_key(hblake2b_context_t *ctx,size_t output_length,const uint8_t *key,size_t key_length)
{
    return hblake2b_init(ctx,output_length,key,key_length);
}

static void hblake2b_add_counter(hblake2b_context_t *ctx,uint64_t value)
{
    ctx->t[0]+=value;
    if(ctx->t[0]<value)
    {
        ctx->t[1]++;
    }
}

int hblake2b_update(hblake2b_context_t *ctx,const uint8_t *input,size_t ilen)
{
    if(ctx==NULL)
    {
        return -1;
    }
    if(ilen==0)
    {
        return 0;
    }
    if(input==NULL)
    {
        return -1;
    }
    if(ctx->buffer_length>0)
    {
        size_t fill=HBLAKE2B_BLOCK_SIZE-ctx->buffer_length;
        if(ilen>fill)
        {
            memcpy(&ctx->buffer[ctx->buffer_length],input,fill);
            hblake2b_add_counter(ctx,HBLAKE2B_BLOCK_SIZE);
            hblake2b_compress(ctx,ctx->buffer,false);
            input+=fill;
            ilen-=fill;
            ctx->buffer_length=0;
        }
        else
        {
            memcpy(&ctx->buffer[ctx->buffer_length],input,ilen);
            ctx->buffer_length+=ilen;
            return 0;
        }
    }
    while(ilen>HBLAKE2B_BLOCK_SIZE)
    {
        hblake2b_add_counter(ctx,HBLAKE2B_BLOCK_SIZE);
        hblake2b_compress(ctx,input,false);
        input+=HBLAKE2B_BLOCK_SIZE;
        ilen-=HBLAKE2B_BLOCK_SIZE;
    }
    if(ilen>0)
    {
        memcpy(ctx->buffer,input,ilen);
        ctx->buffer_length=ilen;
    }
    return 0;
}

int hblake2b_finish(hblake2b_context_t *ctx,uint8_t *output,size_t output_length)
{
    if((ctx==NULL)||(output==NULL)||(output_length!=ctx->output_length))
    {
        return -1;
    }
    hblake2b_add_counter(ctx,ctx->buffer_length);
    memset(&ctx->buffer[ctx->buffer_length],0,HBLAKE2B_BLOCK_SIZE-ctx->buffer_length);
    hblake2b_compress(ctx,ctx->buffer,true);
    uint8_t full[HBLAKE2B_MAX_OUTPUT_SIZE];
    for(size_t i=0;i<8;i++)
    {
        hblake2b_store64(&full[8*i],ctx->h[i]);
    }
    memcpy(output,full,output_length);
    hsecure_zero(full,sizeof(full));
    hsecure_zero(ctx->buffer,sizeof(ctx->buffer));
    return 0;
}

int hblake2b(const uint8_t *input,size_t ilen,uint8_t *output,size_t output_length)
{
    hblake2b_context_t ctx;
    int ret=hblake2b_starts(&ctx,output_length);
    if(ret==0) ret=hblake2b_update(&ctx,input,ilen);
    if(ret==0) ret=hblake2b_finish(&ctx,output,output_length);
    return ret;
}

int hblake2b_keyed(const uint8_t *input,size_t ilen,const uint8_t *key,size_t key_length,uint8_t *output,size_t output_length)
{
    hblake2b_context_t ctx;
    int ret=hblake2b_starts_key(&ctx,output_length,key,key_length);
    if(ret==0) ret=hblake2b_update(&ctx,input,ilen);
    if(ret==0) ret=hblake2b_finish(&ctx,output,output_length);
    hsecure_zero(&ctx,sizeof(ctx));
    return ret;
}

static uint32_t hblake2s_load32(const uint8_t *p)
{
    return ((uint32_t)p[0])|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);
}

static void hblake2s_store32(uint8_t *p,uint32_t v)
{
    for(size_t i=0;i<4;i++)
    {
        p[i]=(uint8_t)(v>>(8*i));
    }
}

static void hblake2s_compress(hblake2s_context_t *ctx,const uint8_t block[HBLAKE2S_BLOCK_SIZE],bool last)
{
    uint32_t m[16];
    uint32_t v[16];
    for(size_t i=0;i<16;i++)
    {
        m[i]=hblake2s_load32(&block[4*i]);
    }
    for(size_t i=0;i<8;i++)
    {
        v[i]=ctx->h[i];
        v[i+8]=hblake2s_iv[i];
    }
    v[12]^=ctx->t[0];
    v[13]^=ctx->t[1];
    if(last)
    {
        v[14]=~v[14];
    }
#define HBLAKE2S_G(a,b,c,d,x,y) \
    do { \
        v[a]=v[a]+v[b]+x; v[d]=(v[d]^v[a]); v[d]=((v[d]<<16)|(v[d]>>16)); \
        v[c]=v[c]+v[d]; v[b]=(v[b]^v[c]); v[b]=((v[b]<<20)|(v[b]>>12)); \
        v[a]=v[a]+v[b]+y; v[d]=(v[d]^v[a]); v[d]=((v[d]<<24)|(v[d]>>8)); \
        v[c]=v[c]+v[d]; v[b]=(v[b]^v[c]); v[b]=((v[b]<<25)|(v[b]>>7)); \
    } while(0)
    for(size_t r=0;r<10;r++)
    {
        const uint8_t *s=hblake2_sigma[r];
        HBLAKE2S_G(0,4,8,12,m[s[0]],m[s[1]]);
        HBLAKE2S_G(1,5,9,13,m[s[2]],m[s[3]]);
        HBLAKE2S_G(2,6,10,14,m[s[4]],m[s[5]]);
        HBLAKE2S_G(3,7,11,15,m[s[6]],m[s[7]]);
        HBLAKE2S_G(0,5,10,15,m[s[8]],m[s[9]]);
        HBLAKE2S_G(1,6,11,12,m[s[10]],m[s[11]]);
        HBLAKE2S_G(2,7,8,13,m[s[12]],m[s[13]]);
        HBLAKE2S_G(3,4,9,14,m[s[14]],m[s[15]]);
    }
#undef HBLAKE2S_G
    for(size_t i=0;i<8;i++)
    {
        ctx->h[i]^=v[i]^v[i+8];
    }
}

static int hblake2s_init(hblake2s_context_t *ctx,size_t output_length,const uint8_t *key,size_t key_length)
{
    if((ctx==NULL)||(output_length==0)||(output_length>HBLAKE2S_MAX_OUTPUT_SIZE)||(key_length>HBLAKE2S_MAX_OUTPUT_SIZE))
    {
        return -1;
    }
    if((key==NULL)&&(key_length>0))
    {
        return -1;
    }
    memset(ctx,0,sizeof(*ctx));
    for(size_t i=0;i<8;i++)
    {
        ctx->h[i]=hblake2s_iv[i];
    }
    ctx->h[0]^=0x01010000ul^((uint32_t)key_length<<8)^(uint32_t)output_length;
    ctx->output_length=output_length;
    if(key_length>0)
    {
        memcpy(ctx->buffer,key,key_length);
        ctx->buffer_length=HBLAKE2S_BLOCK_SIZE;
    }
    return 0;
}

int hblake2s_starts(hblake2s_context_t *ctx,size_t output_length)
{
    return hblake2s_init(ctx,output_length,NULL,0);
}

int hblake2s_starts_key(hblake2s_context_t *ctx,size_t output_length,const uint8_t *key,size_t key_length)
{
    return hblake2s_init(ctx,output_length,key,key_length);
}

static void hblake2s_add_counter(hblake2s_context_t *ctx,uint32_t value)
{
    ctx->t[0]+=value;
    if(ctx->t[0]<value)
    {
        ctx->t[1]++;
    }
}

int hblake2s_update(hblake2s_context_t *ctx,const uint8_t *input,size_t ilen)
{
    if(ctx==NULL)
    {
        return -1;
    }
    if(ilen==0)
    {
        return 0;
    }
    if(input==NULL)
    {
        return -1;
    }
    if(ctx->buffer_length>0)
    {
        size_t fill=HBLAKE2S_BLOCK_SIZE-ctx->buffer_length;
        if(ilen>fill)
        {
            memcpy(&ctx->buffer[ctx->buffer_length],input,fill);
            hblake2s_add_counter(ctx,HBLAKE2S_BLOCK_SIZE);
            hblake2s_compress(ctx,ctx->buffer,false);
            input+=fill;
            ilen-=fill;
            ctx->buffer_length=0;
        }
        else
        {
            memcpy(&ctx->buffer[ctx->buffer_length],input,ilen);
            ctx->buffer_length+=ilen;
            return 0;
        }
    }
    while(ilen>HBLAKE2S_BLOCK_SIZE)
    {
        hblake2s_add_counter(ctx,HBLAKE2S_BLOCK_SIZE);
        hblake2s_compress(ctx,input,false);
        input+=HBLAKE2S_BLOCK_SIZE;
        ilen-=HBLAKE2S_BLOCK_SIZE;
    }
    if(ilen>0)
    {
        memcpy(ctx->buffer,input,ilen);
        ctx->buffer_length=ilen;
    }
    return 0;
}

int hblake2s_finish(hblake2s_context_t *ctx,uint8_t *output,size_t output_length)
{
    if((ctx==NULL)||(output==NULL)||(output_length!=ctx->output_length))
    {
        return -1;
    }
    hblake2s_add_counter(ctx,(uint32_t)ctx->buffer_length);
    memset(&ctx->buffer[ctx->buffer_length],0,HBLAKE2S_BLOCK_SIZE-ctx->buffer_length);
    hblake2s_compress(ctx,ctx->buffer,true);
    uint8_t full[HBLAKE2S_MAX_OUTPUT_SIZE];
    for(size_t i=0;i<8;i++)
    {
        hblake2s_store32(&full[4*i],ctx->h[i]);
    }
    memcpy(output,full,output_length);
    hsecure_zero(full,sizeof(full));
    hsecure_zero(ctx->buffer,sizeof(ctx->buffer));
    return 0;
}

int hblake2s(const uint8_t *input,size_t ilen,uint8_t *output,size_t output_length)
{
    hblake2s_context_t ctx;
    int ret=hblake2s_starts(&ctx,output_length);
    if(ret==0) ret=hblake2s_update(&ctx,input,ilen);
    if(ret==0) ret=hblake2s_finish(&ctx,output,output_length);
    return ret;
}

int hblake2s_keyed(const uint8_t *input,size_t ilen,const uint8_t *key,size_t key_length,uint8_t *output,size_t output_length)
{
    hblake2s_context_t ctx;
    int ret=hblake2s_starts_key(&ctx,output_length,key,key_length);
    if(ret==0) ret=hblake2s_update(&ctx,input,ilen);
    if(ret==0) ret=hblake2s_finish(&ctx,output,output_length);
    hsecure_zero(&ctx,sizeof(ctx));
    return ret;
}
