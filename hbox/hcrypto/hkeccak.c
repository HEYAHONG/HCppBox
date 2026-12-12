/***************************************************************
 * Name:      hkeccak.c
 * Purpose:   实现内部共享的Keccak-p[1600]置换与sponge接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hkeccak.h"
#include "string.h"

#ifdef H
#undef H
#endif // H
#define H(b63, b31, b15) (b63 << 6 | b31 << 5 | b15 << 4)
static const uint8_t hkeccak_iota_r_packed[24] =
{
    H(0, 0, 0) | 0x01, H(0, 0, 1) | 0x82, H(1, 0, 1) | 0x8a, H(1, 1, 1) | 0x00,
    H(0, 0, 1) | 0x8b, H(0, 1, 0) | 0x01, H(1, 1, 1) | 0x81, H(1, 0, 1) | 0x09,
    H(0, 0, 0) | 0x8a, H(0, 0, 0) | 0x88, H(0, 1, 1) | 0x09, H(0, 1, 0) | 0x0a,
    H(0, 1, 1) | 0x8b, H(1, 0, 0) | 0x8b, H(1, 0, 1) | 0x89, H(1, 0, 1) | 0x03,
    H(1, 0, 1) | 0x02, H(1, 0, 0) | 0x80, H(0, 0, 1) | 0x0a, H(1, 1, 0) | 0x0a,
    H(1, 1, 1) | 0x81, H(1, 0, 1) | 0x80, H(0, 1, 0) | 0x01, H(1, 1, 1) | 0x08,
};
#undef H

static const uint32_t hkeccak_rho[6] =
{
    0x3f022425, 0x1c143a09, 0x2c3d3615, 0x27191713, 0x312b382e, 0x3e030832
};

static const uint32_t hkeccak_pi[6] =
{
    0x110b070a, 0x10050312, 0x04181508, 0x0d13170f, 0x0e14020c, 0x01060916
};

#ifdef ROTR64
#undef ROTR64
#endif // ROTR64
#define ROTR64(x, y) (((x) << (64U - (y))) | ((x) >> (y))) // 64-bit rotate right
#ifdef SWAP
#undef SWAP
#endif // SWAP
#define SWAP(x, y) do { uint64_t tmp = (x); (x) = (y); (y) = tmp; } while (0)

void hkeccak_p1600(uint64_t state[HKECCAK_STATE_LANES],unsigned int rounds)
{
    uint64_t lane[5];
    uint64_t *s = state;
    int i;
    if(rounds==0 || rounds>24)
    {
        return;
    }
    /*
     * Keccak-p[1600,n_r]使用Keccak-f[1600]的最后n_r轮，
     * 因此从24-rounds轮开始。
     */
    const unsigned int first_round=24-rounds;
    for (unsigned int round = first_round; round < 24; round++)
    {
        uint64_t t;
        for (i = 0; i < 5; i++)
        {
            lane[i] = s[i] ^ s[i + 5] ^ s[i + 10] ^ s[i + 15] ^ s[i + 20];
        }
        for (i = 0; i < 5; i++)
        {
            t = lane[(i + 4) % 5] ^ ROTR64(lane[(i + 1) % 5], 63);
            s[i] ^= t;
            s[i + 5] ^= t;
            s[i + 10] ^= t;
            s[i + 15] ^= t;
            s[i + 20] ^= t;
        }

        /* Rho */
        for (i = 1; i < 25; i += 4)
        {
            uint32_t r = hkeccak_rho[(i - 1) >> 2];
            for (int j = i; j < i + 4; j++)
            {
                uint8_t r8 = (uint8_t) (r >> 24);
                r <<= 8;
                s[j] = ROTR64(s[j], r8);
            }
        }

        /* Pi */
        t = s[1];
        for (i = 0; i < 24; i += 4)
        {
            uint32_t p = hkeccak_pi[i >> 2];
            for (unsigned j = 0; j < 4; j++)
            {
                SWAP(s[p & 0xff], t);
                p >>= 8;
            }
        }

        /* Chi */
        for (i = 0; i <= 20; i += 5)
        {
            lane[0] = s[i];
            lane[1] = s[i + 1];
            lane[2] = s[i + 2];
            lane[3] = s[i + 3];
            lane[4] = s[i + 4];
            s[i + 0] ^= (~lane[1]) & lane[2];
            s[i + 1] ^= (~lane[2]) & lane[3];
            s[i + 2] ^= (~lane[3]) & lane[4];
            s[i + 3] ^= (~lane[4]) & lane[0];
            s[i + 4] ^= (~lane[0]) & lane[1];
        }

        /* Iota */
        s[0] ^= ((hkeccak_iota_r_packed[round] & 0x40ull) << 57 |
                 (hkeccak_iota_r_packed[round] & 0x20ull) << 26 |
                 (hkeccak_iota_r_packed[round] & 0x10ull) << 11 |
                 (hkeccak_iota_r_packed[round] & 0x8f));
    }
}

#undef ROTR64
#undef SWAP

int hkeccak_sponge_init(hkeccak_sponge_t *ctx,size_t rate,uint8_t pad,unsigned int rounds)
{
    if(ctx==NULL)
    {
        return -1;
    }
    if(rate<8 || rate>200 || (rate%8)!=0 || rounds==0 || rounds>24)
    {
        return -1;
    }
    memset(ctx,0,sizeof(hkeccak_sponge_t));
    ctx->rate=rate;
    ctx->pad=pad;
    ctx->rounds=(uint8_t)rounds;
    return 0;
}

int hkeccak_sponge_absorb(hkeccak_sponge_t *ctx,const uint8_t *input,size_t ilen)
{
    if(ctx==NULL || ctx->finalized)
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
    while(ilen-- > 0)
    {
        ctx->state[ctx->index >> 3] ^= ((uint64_t)(*input++)) << (((ctx->index) & 0x7) << 3);
        ctx->index++;
        if(ctx->index==ctx->rate)
        {
            hkeccak_p1600(ctx->state,ctx->rounds);
            ctx->index=0;
        }
    }
    return 0;
}

int hkeccak_sponge_finish(hkeccak_sponge_t *ctx)
{
    if(ctx==NULL)
    {
        return -1;
    }
    if(ctx->finalized)
    {
        return 0;
    }
    ctx->state[ctx->index >> 3] ^= ((uint64_t)ctx->pad) << (((ctx->index) & 0x7) << 3);
    ctx->state[(ctx->rate - 1) >> 3] ^= ((uint64_t)0x80) << ((((ctx->rate - 1)) & 0x7) << 3);
    hkeccak_p1600(ctx->state,ctx->rounds);
    ctx->index=0;
    ctx->finalized=true;
    return 0;
}

int hkeccak_sponge_squeeze(hkeccak_sponge_t *ctx,uint8_t *output,size_t olen)
{
    if(ctx==NULL)
    {
        return -1;
    }
    if(olen==0)
    {
        return 0;
    }
    if(output==NULL)
    {
        return -1;
    }
    if(!ctx->finalized)
    {
        int ret=hkeccak_sponge_finish(ctx);
        if(ret!=0)
        {
            return ret;
        }
    }
    while(olen-- > 0)
    {
        *output++=(uint8_t)(ctx->state[ctx->index >> 3] >> (((ctx->index) & 0x7) << 3));
        ctx->index++;
        if(ctx->index==ctx->rate)
        {
            hkeccak_p1600(ctx->state,ctx->rounds);
            ctx->index=0;
        }
    }
    return 0;
}
