/***************************************************************
 * Name:      hgost.c
 * Purpose:   实现GOST算法接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-16
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hgost.h"
#include "hsecurezero.h"
#include "hhmac.h"
#include "string.h"
#include "hdefaults.h"

#define HGOST_READ_BE32(p) (((uint32_t)(p)[0]<<24)|((uint32_t)(p)[1]<<16)|((uint32_t)(p)[2]<<8)|(uint32_t)(p)[3])
#define HGOST_WRITE_BE32(p,v) do{(p)[0]=(uint8_t)((v)>>24);(p)[1]=(uint8_t)((v)>>16);(p)[2]=(uint8_t)((v)>>8);(p)[3]=(uint8_t)(v);}while(0)
#define HGOST_READ_LE32(p) ((uint32_t)(p)[0]|((uint32_t)(p)[1]<<8)|((uint32_t)(p)[2]<<16)|((uint32_t)(p)[3]<<24))
#define HGOST_WRITE_LE32(p,v) do{(p)[0]=(uint8_t)(v);(p)[1]=(uint8_t)((v)>>8);(p)[2]=(uint8_t)((v)>>16);(p)[3]=(uint8_t)((v)>>24);}while(0)
#define HGOST_ROTL32(v,n) (((v)<<(n))|((v)>>(32-(n))))

/* ГОСТ R 34.12-2015 与 ГОСТ R 34.11-2012 共用的非线性双射 */
static const uint8_t s_gost_pi[256]=
{
    0xFC,0xEE,0xDD,0x11,0xCF,0x6E,0x31,0x16,0xFB,0xC4,0xFA,0xDA,0x23,0xC5,0x04,0x4D,
    0xE9,0x77,0xF0,0xDB,0x93,0x2E,0x99,0xBA,0x17,0x36,0xF1,0xBB,0x14,0xCD,0x5F,0xC1,
    0xF9,0x18,0x65,0x5A,0xE2,0x5C,0xEF,0x21,0x81,0x1C,0x3C,0x42,0x8B,0x01,0x8E,0x4F,
    0x05,0x84,0x02,0xAE,0xE3,0x6A,0x8F,0xA0,0x06,0x0B,0xED,0x98,0x7F,0xD4,0xD3,0x1F,
    0xEB,0x34,0x2C,0x51,0xEA,0xC8,0x48,0xAB,0xF2,0x2A,0x68,0xA2,0xFD,0x3A,0xCE,0xCC,
    0xB5,0x70,0x0E,0x56,0x08,0x0C,0x76,0x12,0xBF,0x72,0x13,0x47,0x9C,0xB7,0x5D,0x87,
    0x15,0xA1,0x96,0x29,0x10,0x7B,0x9A,0xC7,0xF3,0x91,0x78,0x6F,0x9D,0x9E,0xB2,0xB1,
    0x32,0x75,0x19,0x3D,0xFF,0x35,0x8A,0x7E,0x6D,0x54,0xC6,0x80,0xC3,0xBD,0x0D,0x57,
    0xDF,0xF5,0x24,0xA9,0x3E,0xA8,0x43,0xC9,0xD7,0x79,0xD6,0xF6,0x7C,0x22,0xB9,0x03,
    0xE0,0x0F,0xEC,0xDE,0x7A,0x94,0xB0,0xBC,0xDC,0xE8,0x28,0x50,0x4E,0x33,0x0A,0x4A,
    0xA7,0x97,0x60,0x73,0x1E,0x00,0x62,0x44,0x1A,0xB8,0x38,0x82,0x64,0x9F,0x26,0x41,
    0xAD,0x45,0x46,0x92,0x27,0x5E,0x55,0x2F,0x8C,0xA3,0xA5,0x7D,0x69,0xD5,0x95,0x3B,
    0x07,0x58,0xB3,0x40,0x86,0xAC,0x1D,0xF7,0x30,0x37,0x6B,0xE4,0x88,0xD9,0xE7,0x89,
    0xE1,0x1B,0x83,0x49,0x4C,0x3F,0xF8,0xFE,0x8D,0x53,0xAA,0x90,0xCA,0xD8,0x85,0x61,
    0x20,0x71,0x67,0xA4,0x2D,0x2B,0x09,0x5B,0xCB,0x9B,0x25,0xD0,0xBE,0xE5,0x6C,0x52,
    0x59,0xA6,0x74,0xD2,0xE6,0xF4,0xB4,0xC0,0xD1,0x66,0xAF,0xC2,0x39,0x4B,0x63,0xB6
};

/* Magma轮函数S盒（Pi'_0..Pi'_7，低半字节使用Pi'_0） */
static const uint8_t s_magma_sbox[8][16]=
{
    {12,4,6,2,10,5,11,9,14,8,13,7,0,3,15,1},
    {6,8,2,3,9,10,5,12,1,14,4,7,11,13,0,15},
    {11,3,5,8,2,15,10,13,14,1,7,4,12,9,6,0},
    {12,8,2,1,13,4,15,6,7,0,10,5,3,14,9,11},
    {7,15,5,10,8,1,6,13,0,9,3,14,11,4,2,12},
    {5,13,15,6,9,2,12,10,11,7,8,1,4,3,14,0},
    {8,14,2,5,6,9,1,12,15,4,11,0,13,10,3,7},
    {1,7,14,13,0,5,8,3,4,15,10,6,9,12,11,2}
};

/* ГОСТ 28147-89 param-Z S盒（与Magma的字节序/半字节顺序约定不同） */
static const uint8_t s_gost28147_sbox[8][16]=
{
    {12,4,6,2,10,5,11,9,14,8,13,7,0,3,15,1},
    {6,8,2,3,9,10,5,12,1,14,4,7,11,13,0,15},
    {11,3,5,8,2,15,10,13,14,1,7,4,12,9,6,0},
    {12,8,2,1,13,4,15,6,7,0,10,5,3,14,9,11},
    {7,15,5,10,8,1,6,13,0,9,3,14,11,4,2,12},
    {5,13,15,6,9,2,12,10,11,7,8,1,4,3,14,0},
    {8,14,2,5,6,9,1,12,15,4,11,0,13,10,3,7},
    {1,7,14,13,0,5,8,3,4,15,10,6,9,12,11,2}
};

/* ---------- Magma ---------- */

static uint32_t hmagma_g(const hmagma_context_t *ctx,uint32_t a,uint32_t k)
{
    (void)ctx;
    uint32_t x=a+k;
    uint32_t y=0;
    for(size_t i=0;i<8;i++)
    {
        y|=(uint32_t)s_magma_sbox[i][(x>>(4*i))&0x0F]<<(4*i);
    }
    return HGOST_ROTL32(y,11);
}

bool hmagma_set_key(hmagma_context_t *ctx,const uint8_t key[HGOST_KEY_SIZE])
{
    if((ctx==NULL)||(key==NULL))
    {
        return false;
    }
    for(size_t i=0;i<8;i++)
    {
        ctx->key[i]=HGOST_READ_BE32(&key[4*i]);
    }
    return true;
}

bool hmagma_encrypt_block(const hmagma_context_t *ctx,const uint8_t in[8],uint8_t out[8])
{
    if((ctx==NULL)||(in==NULL)||(out==NULL))
    {
        return false;
    }
    uint32_t a1=HGOST_READ_BE32(in);
    uint32_t a0=HGOST_READ_BE32(in+4);
    const uint32_t rk[32]=
    {
        ctx->key[0],ctx->key[1],ctx->key[2],ctx->key[3],ctx->key[4],ctx->key[5],ctx->key[6],ctx->key[7],
        ctx->key[0],ctx->key[1],ctx->key[2],ctx->key[3],ctx->key[4],ctx->key[5],ctx->key[6],ctx->key[7],
        ctx->key[0],ctx->key[1],ctx->key[2],ctx->key[3],ctx->key[4],ctx->key[5],ctx->key[6],ctx->key[7],
        ctx->key[7],ctx->key[6],ctx->key[5],ctx->key[4],ctx->key[3],ctx->key[2],ctx->key[1],ctx->key[0]
    };
    for(size_t i=0;i<31;i++)
    {
        uint32_t next1=a0;
        uint32_t next0=hmagma_g(ctx,a0,rk[i])^a1;
        a1=next1;
        a0=next0;
    }
    uint32_t high=hmagma_g(ctx,a0,rk[31])^a1;
    HGOST_WRITE_BE32(out,high);
    HGOST_WRITE_BE32(out+4,a0);
    return true;
}

bool hmagma_decrypt_block(const hmagma_context_t *ctx,const uint8_t in[8],uint8_t out[8])
{
    if((ctx==NULL)||(in==NULL)||(out==NULL))
    {
        return false;
    }
    uint32_t a1=HGOST_READ_BE32(in);
    uint32_t a0=HGOST_READ_BE32(in+4);
    uint32_t rk[32];
    for(size_t i=0;i<8;i++)
    {
        rk[i]=ctx->key[i];
        rk[i+8]=ctx->key[i];
        rk[i+16]=ctx->key[i];
        rk[i+24]=ctx->key[7-i];
    }
    for(size_t i=31;i>0;i--)
    {
        uint32_t next1=a0;
        uint32_t next0=hmagma_g(ctx,a0,rk[i])^a1;
        a1=next1;
        a0=next0;
    }
    uint32_t high=hmagma_g(ctx,a0,rk[0])^a1;
    HGOST_WRITE_BE32(out,high);
    HGOST_WRITE_BE32(out+4,a0);
    return true;
}

bool hmagma_ecb_crypt(const hmagma_context_t *ctx,const uint8_t *in,uint8_t *out,size_t length,bool enc)
{
    if((ctx==NULL)||((length>0)&&((in==NULL)||(out==NULL)))||((length%8)!=0))
    {
        return false;
    }
    for(size_t i=0;i<length;i+=8)
    {
        if(!(enc?hmagma_encrypt_block(ctx,in+i,out+i):hmagma_decrypt_block(ctx,in+i,out+i)))
        {
            return false;
        }
    }
    return true;
}

/* ---------- Kuznyechik ---------- */

static uint8_t s_kuz_gf_mul(uint8_t a,uint8_t b)
{
    uint8_t r=0;
    for(size_t i=0;i<8;i++)
    {
        if(b&1)
        {
            r^=a;
        }
        uint8_t hi=(uint8_t)(a&0x80);
        a=(uint8_t)(a<<1);
        if(hi)
        {
            a^=0xC3;
        }
        b>>=1;
    }
    return r;
}

static void s_kuz_l(uint8_t a[16])
{
    static const uint8_t lvec[16]=
    {
        0x94,0x20,0x85,0x10,0xC2,0xC0,0x01,0xFB,
        0x01,0xC0,0xC2,0x10,0x85,0x20,0x94,0x01
    };
    uint8_t out[16];
    memcpy(out,a,sizeof(out));
    for(size_t round=0;round<16;round++)
    {
        uint8_t t=0;
        for(size_t i=0;i<16;i++)
        {
            t^=s_kuz_gf_mul(out[i],lvec[i]);
        }
        memmove(out+1,out,15);
        out[0]=t;
    }
    memcpy(a,out,sizeof(out));
}

static void s_kuz_l_inv(uint8_t a[16])
{
    uint8_t out[16];
    memcpy(out,a,sizeof(out));
    for(size_t round=0;round<16;round++)
    {
        uint8_t t=out[0];
        memmove(out,out+1,15);
        out[15]=t;
        static const uint8_t lvec[16]=
        {
            0x94,0x20,0x85,0x10,0xC2,0xC0,0x01,0xFB,
            0x01,0xC0,0xC2,0x10,0x85,0x20,0x94,0x01
        };
        uint8_t t2=0;
        for(size_t i=0;i<16;i++)
        {
            /* out当前为a14..a0||a15，对应l输入的x15..x0 */
            t2^=s_kuz_gf_mul(out[i],lvec[i]);
        }
        out[15]=t2;
    }
    memcpy(a,out,sizeof(out));
}

static uint8_t s_kuz_pi_inv(uint8_t value)
{
    for(size_t i=0;i<256;i++)
    {
        if(s_gost_pi[i]==value)
        {
            return (uint8_t)i;
        }
    }
    return 0;
}

bool hkuznyechik_set_key(hkuznyechik_context_t *ctx,const uint8_t key[HGOST_KEY_SIZE])
{
    if((ctx==NULL)||(key==NULL))
    {
        return false;
    }
    uint8_t k1[16],k2[16],t[16],c[16];
    memcpy(k1,key,16);
    memcpy(k2,key+16,16);
    memcpy(ctx->round_keys[0],k1,16);
    memcpy(ctx->round_keys[1],k2,16);
    for(size_t i=1;i<=32;i++)
    {
        memset(c,0,sizeof(c));
        c[15]=(uint8_t)i;
        s_kuz_l(c);
        for(size_t j=0;j<16;j++)
        {
            t[j]=s_gost_pi[(uint8_t)(k1[j]^c[j])];
        }
        s_kuz_l(t);
        for(size_t j=0;j<16;j++)
        {
            t[j]^=k2[j];
        }
        memcpy(k2,k1,16);
        memcpy(k1,t,16);
        if((i%8)==0)
        {
            memcpy(ctx->round_keys[i/4],k1,16);
            memcpy(ctx->round_keys[i/4+1],k2,16);
        }
    }
    hsecure_zero(k1,sizeof(k1));
    hsecure_zero(k2,sizeof(k2));
    hsecure_zero(t,sizeof(t));
    return true;
}

bool hkuznyechik_encrypt_block(const hkuznyechik_context_t *ctx,const uint8_t in[16],uint8_t out[16])
{
    if((ctx==NULL)||(in==NULL)||(out==NULL))
    {
        return false;
    }
    uint8_t state[16];
    for(size_t i=0;i<16;i++)
    {
        state[i]=(uint8_t)(in[i]^ctx->round_keys[0][i]);
    }
    for(size_t r=1;r<10;r++)
    {
        for(size_t i=0;i<16;i++)
        {
            state[i]=s_gost_pi[state[i]];
        }
        s_kuz_l(state);
        for(size_t i=0;i<16;i++)
        {
            state[i]^=ctx->round_keys[r][i];
        }
    }
    memcpy(out,state,16);
    return true;
}

bool hkuznyechik_decrypt_block(const hkuznyechik_context_t *ctx,const uint8_t in[16],uint8_t out[16])
{
    if((ctx==NULL)||(in==NULL)||(out==NULL))
    {
        return false;
    }
    uint8_t state[16];
    memcpy(state,in,16);
    for(size_t r=9;r>0;r--)
    {
        for(size_t i=0;i<16;i++)
        {
            state[i]^=ctx->round_keys[r][i];
        }
        s_kuz_l_inv(state);
        for(size_t i=0;i<16;i++)
        {
            state[i]=s_kuz_pi_inv(state[i]);
        }
    }
    for(size_t i=0;i<16;i++)
    {
        out[i]=(uint8_t)(state[i]^ctx->round_keys[0][i]);
    }
    return true;
}

bool hkuznyechik_ecb_crypt(const hkuznyechik_context_t *ctx,const uint8_t *in,uint8_t *out,size_t length,bool enc)
{
    if((ctx==NULL)||((length>0)&&((in==NULL)||(out==NULL)))||((length%16)!=0))
    {
        return false;
    }
    for(size_t i=0;i<length;i+=16)
    {
        if(!(enc?hkuznyechik_encrypt_block(ctx,in+i,out+i):hkuznyechik_decrypt_block(ctx,in+i,out+i)))
        {
            return false;
        }
    }
    return true;
}

/* ---------- GOST 28147-89 ---------- */

static uint32_t hgost28147_f(uint32_t x)
{
    uint32_t y=0;
    for(size_t i=0;i<8;i++)
    {
        y|=(uint32_t)s_gost28147_sbox[i][(x>>(4*i))&0x0F]<<(4*i);
    }
    return HGOST_ROTL32(y,11);
}

static void s_gost28147_crypt(const hgost28147_context_t *ctx,const uint8_t in[8],uint8_t out[8],bool decrypt)
{
    static const uint8_t enc_sched[32]=
    {
        0,1,2,3,4,5,6,7,0,1,2,3,4,5,6,7,
        0,1,2,3,4,5,6,7,7,6,5,4,3,2,1,0
    };
    static const uint8_t dec_sched[32]=
    {
        0,1,2,3,4,5,6,7,7,6,5,4,3,2,1,0,
        7,6,5,4,3,2,1,0,7,6,5,4,3,2,1,0
    };
    const uint8_t *sched=decrypt?dec_sched:enc_sched;
    uint32_t n1=HGOST_READ_LE32(in);
    uint32_t n2=HGOST_READ_LE32(in+4);
    for(size_t r=0;r<32;r++)
    {
        uint32_t k=ctx->key[sched[r]];
        if((r&1u)==0)
        {
            n2^=hgost28147_f(n1+k);
        }
        else
        {
            n1^=hgost28147_f(n2+k);
        }
    }
    HGOST_WRITE_LE32(out,n2);
    HGOST_WRITE_LE32(out+4,n1);
}

bool hgost28147_set_key(hgost28147_context_t *ctx,const uint8_t key[HGOST_KEY_SIZE])
{
    if((ctx==NULL)||(key==NULL))
    {
        return false;
    }
    for(size_t i=0;i<8;i++)
    {
        ctx->key[i]=HGOST_READ_LE32(&key[4*i]);
    }
    return true;
}

bool hgost28147_encrypt_block(const hgost28147_context_t *ctx,const uint8_t in[8],uint8_t out[8])
{
    if((ctx==NULL)||(in==NULL)||(out==NULL))
    {
        return false;
    }
    s_gost28147_crypt(ctx,in,out,false);
    return true;
}

bool hgost28147_decrypt_block(const hgost28147_context_t *ctx,const uint8_t in[8],uint8_t out[8])
{
    if((ctx==NULL)||(in==NULL)||(out==NULL))
    {
        return false;
    }
    s_gost28147_crypt(ctx,in,out,true);
    return true;
}

bool hgost28147_ecb_crypt(const hgost28147_context_t *ctx,const uint8_t *in,uint8_t *out,size_t length,bool enc)
{
    if((ctx==NULL)||((length>0)&&((in==NULL)||(out==NULL)))||((length%8)!=0))
    {
        return false;
    }
    for(size_t i=0;i<length;i+=8)
    {
        s_gost28147_crypt(ctx,in+i,out+i,!enc);
    }
    return true;
}

bool hgost28147_key_meshing(hgost28147_context_t *ctx,uint8_t *iv)
{
    static const uint8_t s_keymeshing[32]=
    {
        0x69,0x00,0x72,0x22,0x64,0xC9,0x04,0x23,
        0x8D,0x3A,0xDB,0x96,0x46,0xE9,0x2A,0xC4,
        0x18,0xFE,0xAC,0x94,0x00,0xED,0x07,0x12,
        0xC0,0x86,0xDC,0xC2,0xEF,0x4C,0xA9,0x2B
    };
    if(ctx==NULL)
    {
        return false;
    }
    uint8_t newkey[32];
    if(!hgost28147_ecb_crypt(ctx,s_keymeshing,newkey,sizeof(newkey),false))
    {
        return false;
    }
    bool ok=hgost28147_set_key(ctx,newkey);
    hsecure_zero(newkey,sizeof(newkey));
    if(ok && (iv!=NULL))
    {
        uint8_t newiv[8];
        s_gost28147_crypt(ctx,iv,newiv,false);
        memcpy(iv,newiv,8);
        hsecure_zero(newiv,sizeof(newiv));
    }
    return ok;
}

bool hgost28147_cp_diversify(const uint8_t key[HGOST_KEY_SIZE],const uint8_t ukm[8],uint8_t output[HGOST_KEY_SIZE])
{
    if((key==NULL)||(ukm==NULL)||(output==NULL))
    {
        return false;
    }
    hgost28147_context_t ctx;
    uint8_t current[32];
    memcpy(current,key,32);
    for(size_t i=0;i<8;i++)
    {
        uint32_t s1=0,s2=0;
        for(size_t j=0;j<8;j++)
        {
            uint32_t k=HGOST_READ_LE32(&current[4*j]);
            if((ukm[i]&(1u<<j))!=0)
            {
                s1+=k;
            }
            else
            {
                s2+=k;
            }
        }
        uint8_t iv[8];
        HGOST_WRITE_LE32(iv,s1);
        HGOST_WRITE_LE32(iv+4,s2);
        if(!hgost28147_set_key(&ctx,current))
        {
            hsecure_zero(current,sizeof(current));
            return false;
        }
        uint8_t gamma[8];
        for(size_t block=0;block<4;block++)
        {
            s_gost28147_crypt(&ctx,iv,gamma,false);
            for(size_t j=0;j<8;j++)
            {
                uint8_t value=(uint8_t)(current[8*block+j]^gamma[j]);
                current[8*block+j]=value;
                iv[j]=value;
            }
        }
        hsecure_zero(gamma,sizeof(gamma));
    }
    memcpy(output,current,32);
    hsecure_zero(current,sizeof(current));
    hsecure_zero(&ctx,sizeof(ctx));
    return true;
}

bool hgost28147_cnt_init(hgost28147_cnt_context_t *ctx,const uint8_t key[HGOST_KEY_SIZE],const uint8_t iv[8])
{
    if((ctx==NULL)||(key==NULL)||(iv==NULL))
    {
        return false;
    }
    memset(ctx,0,sizeof(*ctx));
    if(!hgost28147_set_key(&ctx->cipher,key))
    {
        return false;
    }
    memcpy(ctx->iv,iv,8);
    ctx->buffer_pos=8;
    return true;
}

static void s_gost28147_cnt_inc(uint8_t iv[8])
{
    uint32_t n3=HGOST_READ_LE32(iv);
    uint32_t n4=HGOST_READ_LE32(iv+4);
    n3+=0x01010101u;
    uint32_t old=n4;
    n4+=0x01010104u;
    if(n4<old)
    {
        n4++;
    }
    HGOST_WRITE_LE32(iv,n3);
    HGOST_WRITE_LE32(iv+4,n4);
}

bool hgost28147_cnt_crypt(hgost28147_cnt_context_t *ctx,const uint8_t *in,uint8_t *out,size_t length)
{
    if((ctx==NULL)||((length>0)&&((in==NULL)||(out==NULL))))
    {
        return false;
    }
    size_t offset=0;
    while(offset<length)
    {
        if(ctx->buffer_pos>=8)
        {
            if(ctx->count==1024)
            {
                if(!hgost28147_key_meshing(&ctx->cipher,ctx->iv))
                {
                    return false;
                }
                ctx->count=0;
            }
            uint8_t counter[8];
            uint8_t gamma[8];
            if(!ctx->started)
            {
                s_gost28147_crypt(&ctx->cipher,ctx->iv,counter,false);
                ctx->started=true;
            }
            else
            {
                memcpy(counter,ctx->iv,8);
            }
            s_gost28147_cnt_inc(counter);
            memcpy(ctx->iv,counter,8);
            s_gost28147_crypt(&ctx->cipher,counter,gamma,false);
            memcpy(ctx->buffer,gamma,8);
            hsecure_zero(gamma,sizeof(gamma));
            ctx->buffer_pos=0;
            ctx->count+=8;
        }
        size_t copy_length=8-ctx->buffer_pos;
        if(copy_length>length-offset)
        {
            copy_length=length-offset;
        }
        for(size_t i=0;i<copy_length;i++)
        {
            out[offset+i]=(uint8_t)(in[offset+i]^ctx->buffer[ctx->buffer_pos+i]);
        }
        ctx->buffer_pos+=copy_length;
        offset+=copy_length;
    }
    return true;
}

static void s_gost28147_mac_block(const hgost28147_context_t *ctx,uint8_t state[8],const uint8_t block[8])
{
    for(size_t i=0;i<8;i++)
    {
        state[i]^=block[i];
    }
    uint32_t n1=HGOST_READ_LE32(state);
    uint32_t n2=HGOST_READ_LE32(state+4);
    for(size_t i=0;i<16;i++)
    {
        if((i&1u)==0)
        {
            n2^=hgost28147_f(n1+ctx->key[i%8]);
        }
        else
        {
            n1^=hgost28147_f(n2+ctx->key[i%8]);
        }
    }
    HGOST_WRITE_LE32(state,n1);
    HGOST_WRITE_LE32(state+4,n2);
}

bool hgost28147_imit_init(hgost28147_imit_context_t *ctx,const uint8_t key[HGOST_KEY_SIZE],const uint8_t iv[8])
{
    if((ctx==NULL)||(key==NULL)||(iv==NULL))
    {
        return false;
    }
    memset(ctx,0,sizeof(*ctx));
    if(!hgost28147_set_key(&ctx->cipher,key))
    {
        return false;
    }
    memcpy(ctx->state,iv,8);
    return true;
}

static bool s_gost28147_imit_block(hgost28147_imit_context_t *ctx,const uint8_t block[8])
{
    if(ctx->count==1024)
    {
        if(!hgost28147_key_meshing(&ctx->cipher,NULL))
        {
            return false;
        }
        ctx->count=0;
    }
    s_gost28147_mac_block(&ctx->cipher,ctx->state,block);
    ctx->count+=8;
    return true;
}

bool hgost28147_imit_update(hgost28147_imit_context_t *ctx,const uint8_t *data,size_t length)
{
    if((ctx==NULL)||((length>0)&&(data==NULL)))
    {
        return false;
    }
    size_t offset=0;
    ctx->total_length+=length;
    while(offset<length)
    {
        size_t copy_length=8-ctx->partial_length;
        if(copy_length>length-offset)
        {
            copy_length=length-offset;
        }
        memcpy(ctx->partial+ctx->partial_length,data+offset,copy_length);
        ctx->partial_length+=copy_length;
        offset+=copy_length;
        if(ctx->partial_length==8)
        {
            if(!s_gost28147_imit_block(ctx,ctx->partial))
            {
                return false;
            }
            ctx->partial_length=0;
        }
    }
    return true;
}

bool hgost28147_imit_final(const hgost28147_imit_context_t *ctx,uint8_t mac[4])
{
    if((ctx==NULL)||(mac==NULL))
    {
        return false;
    }
    hgost28147_imit_context_t copy=*ctx;
    bool ok=true;
    if(copy.partial_length>0)
    {
        for(size_t i=copy.partial_length;i<8;i++)
        {
            copy.partial[i]=0;
        }
        ok=s_gost28147_imit_block(&copy,copy.partial);
        copy.partial_length=0;
    }
    if(ok && (copy.total_length>0) && (copy.total_length<=8))
    {
        uint8_t zeros[8]= {0};
        ok=s_gost28147_imit_block(&copy,zeros);
    }
    if(ok)
    {
        memcpy(mac,copy.state,4);
    }
    hsecure_zero(&copy,sizeof(copy));
    return ok;
}

/* ---------- 通用分组密码/OMAC/CTR/MGM ---------- */

size_t hgost_block_size(hgost_cipher_t cipher)
{
    switch(cipher)
    {
    case HGOST_CIPHER_MAGMA:
    case HGOST_CIPHER_GOST28147:
        return 8;
    case HGOST_CIPHER_KUZNYECHIK:
        return 16;
    default:
        break;
    }
    return 0;
}

static bool s_hgost_block_size_valid(size_t block_size)
{
    return (block_size==8U)||(block_size==16U);
}

bool hgost_block_set_key(hgost_block_context_t *ctx,hgost_cipher_t cipher,const uint8_t key[HGOST_KEY_SIZE])
{
    if(ctx==NULL)
    {
        return false;
    }
    if(key==NULL)
    {
        hsecure_zero(ctx,sizeof(*ctx));
        return false;
    }
    memset(ctx,0,sizeof(*ctx));
    ctx->cipher=cipher;
    ctx->block_size=hgost_block_size(cipher);
    bool ok=false;
    switch(cipher)
    {
    case HGOST_CIPHER_MAGMA:
        ok=hmagma_set_key(&ctx->ctx.magma,key);
        break;
    case HGOST_CIPHER_KUZNYECHIK:
        ok=hkuznyechik_set_key(&ctx->ctx.kuznyechik,key);
        break;
    case HGOST_CIPHER_GOST28147:
        ok=hgost28147_set_key(&ctx->ctx.gost28147,key);
        break;
    default:
        break;
    }
    if(!ok)
    {
        ctx->block_size=0;
        hsecure_zero(ctx,sizeof(*ctx));
    }
    return ok;
}

bool hgost_block_encrypt(const hgost_block_context_t *ctx,const uint8_t *in,uint8_t *out)
{
    if((ctx==NULL)||(in==NULL)||(out==NULL))
    {
        return false;
    }
    switch(ctx->cipher)
    {
    case HGOST_CIPHER_MAGMA:
        return hmagma_encrypt_block(&ctx->ctx.magma,in,out);
    case HGOST_CIPHER_KUZNYECHIK:
        return hkuznyechik_encrypt_block(&ctx->ctx.kuznyechik,in,out);
    case HGOST_CIPHER_GOST28147:
        return hgost28147_encrypt_block(&ctx->ctx.gost28147,in,out);
    default:
        break;
    }
    return false;
}

static void s_omac_subkey(uint8_t *out,const uint8_t *in,size_t block_size)
{
    if((out==NULL)||(in==NULL)||!s_hgost_block_size_valid(block_size))
    {
        return;
    }
    uint8_t carry=(uint8_t)(in[0]>>7);
    for(size_t i=0;i+1<block_size;i++)
    {
        out[i]=(uint8_t)((in[i]<<1)|(in[i+1]>>7));
    }
    out[block_size-1]=(uint8_t)(in[block_size-1]<<1);
    out[block_size-1]^=(uint8_t)(carry?(block_size==16?0x87:0x1B):0);
}

bool hgost_omac_init(hgost_omac_context_t *ctx,hgost_cipher_t cipher,const uint8_t key[HGOST_KEY_SIZE])
{
    if(ctx==NULL)
    {
        return false;
    }
    memset(ctx,0,sizeof(*ctx));
    if(!hgost_block_set_key(&ctx->cipher,cipher,key))
    {
        return false;
    }
    if(!s_hgost_block_size_valid(ctx->cipher.block_size))
    {
        hsecure_zero(ctx,sizeof(*ctx));
        return false;
    }
    uint8_t l[HGOST_MAX_BLOCK_SIZE]= {0};
    if(!hgost_block_encrypt(&ctx->cipher,l,l))
    {
        return false;
    }
    s_omac_subkey(ctx->k1,l,ctx->cipher.block_size);
    s_omac_subkey(ctx->k2,ctx->k1,ctx->cipher.block_size);
    hsecure_zero(l,sizeof(l));
    return true;
}

void hgost_omac_update(hgost_omac_context_t *ctx,const uint8_t *data,size_t length)
{
    if((ctx==NULL)||!s_hgost_block_size_valid(ctx->cipher.block_size)||(length==0)||(data==NULL))
    {
        return;
    }
    size_t block_size=ctx->cipher.block_size;
    if(ctx->last_length>block_size)
    {
        return;
    }
    size_t offset=0;
    if((ctx->last_length==block_size)&&(length>0))
    {
        for(size_t i=0;i<block_size;i++)
        {
            ctx->state[i]^=ctx->last[i];
        }
        if(!hgost_block_encrypt(&ctx->cipher,ctx->state,ctx->state))
        {
            ctx->last_length=0;
            return;
        }
        ctx->last_length=0;
    }
    while(offset<length)
    {
        if(ctx->last_length==block_size)
        {
            for(size_t i=0;i<block_size;i++)
            {
                ctx->state[i]^=ctx->last[i];
            }
            if(!hgost_block_encrypt(&ctx->cipher,ctx->state,ctx->state))
            {
                ctx->last_length=0;
                return;
            }
            ctx->last_length=0;
        }
        size_t copy_length=block_size-ctx->last_length;
        if(copy_length>length-offset)
        {
            copy_length=length-offset;
        }
        memcpy(ctx->last+ctx->last_length,data+offset,copy_length);
        ctx->last_length+=copy_length;
        offset+=copy_length;
    }
}

void hgost_omac_final(const hgost_omac_context_t *ctx,uint8_t *mac)
{
    if((ctx==NULL)||(mac==NULL)||!s_hgost_block_size_valid(ctx->cipher.block_size))
    {
        return;
    }
    size_t block_size=ctx->cipher.block_size;
    if(ctx->last_length>block_size)
    {
        return;
    }
    uint8_t x[HGOST_MAX_BLOCK_SIZE];
    if(ctx->last_length==block_size)
    {
        for(size_t i=0;i<block_size;i++)
        {
            x[i]=(uint8_t)(ctx->state[i]^ctx->last[i]^ctx->k1[i]);
        }
    }
    else
    {
        for(size_t i=0;i<block_size;i++)
        {
            uint8_t pad=0;
            if(i==ctx->last_length)
            {
                pad=0x80;
            }
            uint8_t data=0;
            if(i<ctx->last_length)
            {
                data=ctx->last[i];
            }
            x[i]=(uint8_t)(ctx->state[i]^ctx->k2[i]^data^pad);
        }
    }
    hgost_block_encrypt(&ctx->cipher,x,mac);
    hsecure_zero(x,sizeof(x));
}

bool hgost_omac(hgost_cipher_t cipher,const uint8_t key[HGOST_KEY_SIZE],const uint8_t *data,size_t length,uint8_t *mac)
{
    if((mac==NULL)||((length>0)&&(data==NULL)))
    {
        return false;
    }
    hgost_omac_context_t ctx;
    if(!hgost_omac_init(&ctx,cipher,key))
    {
        return false;
    }
    hgost_omac_update(&ctx,data,length);
    hgost_omac_final(&ctx,mac);
    hsecure_zero(&ctx,sizeof(ctx));
    return true;
}

static void s_ctr_inc(uint8_t *counter,size_t block_size)
{
    for(size_t i=block_size;i>0;i--)
    {
        counter[i-1]++;
        if(counter[i-1]!=0)
        {
            break;
        }
    }
}

bool hgost_ctr_crypt(const hgost_block_context_t *ctx,const uint8_t *iv,size_t iv_length,const uint8_t *in,uint8_t *out,size_t length)
{
    if((ctx==NULL)||!s_hgost_block_size_valid(ctx->block_size)||((length>0)&&((in==NULL)||(out==NULL)))||(iv_length>ctx->block_size)||((iv_length>0)&&(iv==NULL)))
    {
        return false;
    }
    uint8_t counter[16];
    memset(counter,0,sizeof(counter));
    if(iv_length>0)
    {
        memcpy(counter,iv,iv_length);
    }
    size_t offset=0;
    while(offset<length)
    {
        uint8_t gamma[16];
        if(!hgost_block_encrypt(ctx,counter,gamma))
        {
            return false;
        }
        size_t copy_length=length-offset;
        if(copy_length>ctx->block_size)
        {
            copy_length=ctx->block_size;
        }
        for(size_t i=0;i<copy_length;i++)
        {
            out[offset+i]=(uint8_t)(in[offset+i]^gamma[i]);
        }
        offset+=copy_length;
        s_ctr_inc(counter,ctx->block_size);
    }
    return true;
}

static bool s_acpkm_next(hgost_block_context_t *ctx,uint8_t *key)
{
    static const uint8_t d[32]=
    {
        0x80,0x81,0x82,0x83,0x84,0x85,0x86,0x87,
        0x88,0x89,0x8A,0x8B,0x8C,0x8D,0x8E,0x8F,
        0x90,0x91,0x92,0x93,0x94,0x95,0x96,0x97,
        0x98,0x99,0x9A,0x9B,0x9C,0x9D,0x9E,0x9F
    };
    uint8_t next[HGOST_KEY_SIZE];
    for(size_t offset=0;offset<HGOST_KEY_SIZE;offset+=ctx->block_size)
    {
        if(!hgost_block_encrypt(ctx,d+offset,next+offset))
        {
            return false;
        }
    }
    memcpy(key,next,HGOST_KEY_SIZE);
    return hgost_block_set_key(ctx,ctx->cipher,key);
}

bool hgost_ctr_acpkm_crypt(const uint8_t key[HGOST_KEY_SIZE],hgost_cipher_t cipher,size_t section_size,const uint8_t *icn,size_t icn_length,const uint8_t *in,uint8_t *out,size_t length)
{
    if((key==NULL)||((length>0)&&((in==NULL)||(out==NULL)))||((icn_length>0)&&(icn==NULL)))
    {
        return false;
    }
    if((cipher!=HGOST_CIPHER_MAGMA)&&(cipher!=HGOST_CIPHER_KUZNYECHIK))
    {
        return false;
    }
    hgost_block_context_t ctx;
    if(!hgost_block_set_key(&ctx,cipher,key))
    {
        return false;
    }
    size_t block_size=ctx.block_size;
    if(!s_hgost_block_size_valid(block_size)||(icn_length>block_size))
    {
        return false;
    }
    if((section_size==0)||((section_size%block_size)!=0))
    {
        return false;
    }
    if(length<=section_size)
    {
        return hgost_ctr_crypt(&ctx,icn,icn_length,in,out,length);
    }
    uint8_t current_key[HGOST_KEY_SIZE];
    memcpy(current_key,key,HGOST_KEY_SIZE);
    uint8_t counter[16];
    memset(counter,0,sizeof(counter));
    if(icn_length>0)
    {
        memcpy(counter,icn,icn_length);
    }
    size_t offset=0;
    size_t since_section=0;
    while(offset<length)
    {
        if(since_section>=section_size)
        {
            if(!s_acpkm_next(&ctx,current_key))
            {
                hsecure_zero(current_key,sizeof(current_key));
                return false;
            }
            since_section=0;
        }
        uint8_t gamma[16];
        if(!hgost_block_encrypt(&ctx,counter,gamma))
        {
            hsecure_zero(current_key,sizeof(current_key));
            return false;
        }
        size_t copy_length=length-offset;
        if(copy_length>ctx.block_size)
        {
            copy_length=ctx.block_size;
        }
        for(size_t i=0;i<copy_length;i++)
        {
            out[offset+i]=(uint8_t)(in[offset+i]^gamma[i]);
        }
        offset+=copy_length;
        s_ctr_inc(counter,ctx.block_size);
        since_section+=ctx.block_size;
    }
    hsecure_zero(current_key,sizeof(current_key));
    return true;
}

/* ---------- MGM GF乘法 ---------- */

static void s_mgm_xtime(uint8_t *x,size_t n)
{
    if((x==NULL)||!s_hgost_block_size_valid(n))
    {
        return;
    }
    uint8_t carry=(uint8_t)(x[0]>>7);
    for(size_t i=0;i+1<n;i++)
    {
        x[i]=(uint8_t)((x[i]<<1)|(x[i+1]>>7));
    }
    x[n-1]=(uint8_t)(x[n-1]<<1);
    if(carry)
    {
        x[n-1]^=(uint8_t)(n==16?0x87:0x1B);
    }
}

static void s_mgm_mul(uint8_t *out,const uint8_t *a,const uint8_t *b,size_t n)
{
    if((out==NULL)||(a==NULL)||(b==NULL)||!s_hgost_block_size_valid(n))
    {
        return;
    }
    uint8_t result[HGOST_MAX_BLOCK_SIZE];
    memset(result,0,n);
    for(size_t i=0;i<n;i++)
    {
        for(int bit=7;bit>=0;bit--)
        {
            s_mgm_xtime(result,n);
            if((b[i]&(1u<<bit))!=0)
            {
                for(size_t j=0;j<n;j++)
                {
                    result[j]^=a[j];
                }
            }
        }
    }
    memcpy(out,result,n);
}

static void s_mgm_xor(uint8_t *dst,const uint8_t *src,size_t n)
{
    for(size_t i=0;i<n;i++)
    {
        dst[i]^=src[i];
    }
}

static void s_mgm_incr(uint8_t *block,size_t offset,size_t length)
{
    for(size_t i=offset+length;i>offset;i--)
    {
        block[i-1]++;
        if(block[i-1]!=0)
        {
            break;
        }
    }
}

static void s_mgm_length_block(uint8_t *block,size_t n,size_t aad_length,size_t message_length)
{
    memset(block,0,n);
    if(n==16)
    {
        uint64_t alen=(uint64_t)aad_length*8;
        uint64_t clen=(uint64_t)message_length*8;
        for(size_t i=0;i<8;i++)
        {
            block[7-i]=(uint8_t)(alen>>(8*i));
            block[15-i]=(uint8_t)(clen>>(8*i));
        }
    }
    else
    {
        uint32_t alen=(uint32_t)(aad_length*8);
        uint32_t clen=(uint32_t)(message_length*8);
        for(size_t i=0;i<4;i++)
        {
            block[3-i]=(uint8_t)(alen>>(8*i));
            block[7-i]=(uint8_t)(clen>>(8*i));
        }
    }
}

static bool s_mgm_authenticate(const hgost_block_context_t *ctx,const uint8_t *icn,const uint8_t *aad,size_t aad_length,const uint8_t *ciphertext,size_t length,uint8_t *sum)
{
    if((ctx==NULL)||!s_hgost_block_size_valid(ctx->block_size)||(icn==NULL)||(sum==NULL)||((aad_length>0)&&(aad==NULL))||((length>0)&&(ciphertext==NULL)))
    {
        return false;
    }
    size_t n=ctx->block_size;
    uint8_t z[16];
    uint8_t initial[16];
    memcpy(initial,icn,n);
    initial[0]|=0x80;
    if(!hgost_block_encrypt(ctx,initial,z))
    {
        return false;
    }
    memset(sum,0,n);
    uint8_t block[16];
    uint8_t h[16];
    uint8_t product[16];
    for(size_t offset=0;offset<aad_length;offset+=n)
    {
        size_t copy_length=aad_length-offset;
        memset(block,0,n);
        if(copy_length>n)
        {
            copy_length=n;
        }
        memcpy(block,aad+offset,copy_length);
        if(!hgost_block_encrypt(ctx,z,h))
        {
            return false;
        }
        s_mgm_mul(product,h,block,n);
        s_mgm_xor(sum,product,n);
        s_mgm_incr(z,0,n/2);
    }
    for(size_t offset=0;offset<length;offset+=n)
    {
        size_t copy_length=length-offset;
        memset(block,0,n);
        if(copy_length>n)
        {
            copy_length=n;
        }
        memcpy(block,ciphertext+offset,copy_length);
        if(!hgost_block_encrypt(ctx,z,h))
        {
            return false;
        }
        s_mgm_mul(product,h,block,n);
        s_mgm_xor(sum,product,n);
        s_mgm_incr(z,0,n/2);
    }
    uint8_t len_block[16];
    s_mgm_length_block(len_block,n,aad_length,length);
    if(!hgost_block_encrypt(ctx,z,h))
    {
        return false;
    }
    s_mgm_mul(product,h,len_block,n);
    s_mgm_xor(sum,product,n);
    return true;
}

bool hgost_mgm_encrypt(const hgost_block_context_t *ctx,const uint8_t *nonce,size_t nonce_length,const uint8_t *aad,size_t aad_length,const uint8_t *in,size_t length,uint8_t *out,uint8_t *tag)
{
    if((ctx==NULL)||!s_hgost_block_size_valid(ctx->block_size)||(nonce==NULL)||(nonce_length!=ctx->block_size)||(tag==NULL)||((length>0)&&((in==NULL)||(out==NULL)))||((aad_length>0)&&(aad==NULL)))
    {
        return false;
    }
    size_t n=ctx->block_size;
    uint8_t icn[16];
    memcpy(icn,nonce,n);
    icn[0]&=0x7F;
    uint8_t y[16];
    if(!hgost_block_encrypt(ctx,icn,y))
    {
        return false;
    }
    for(size_t offset=0;offset<length;offset+=n)
    {
        uint8_t gamma[16];
        if(!hgost_block_encrypt(ctx,y,gamma))
        {
            return false;
        }
        size_t copy_length=length-offset;
        if(copy_length>n)
        {
            copy_length=n;
        }
        for(size_t i=0;i<copy_length;i++)
        {
            out[offset+i]=(uint8_t)(in[offset+i]^gamma[i]);
        }
        s_mgm_incr(y,n/2,n/2);
    }
    uint8_t sum[16];
    if(!s_mgm_authenticate(ctx,icn,aad,aad_length,out,length,sum))
    {
        return false;
    }
    if(!hgost_block_encrypt(ctx,sum,tag))
    {
        return false;
    }
    return true;
}

bool hgost_mgm_decrypt(const hgost_block_context_t *ctx,const uint8_t *nonce,size_t nonce_length,const uint8_t *aad,size_t aad_length,const uint8_t *in,size_t length,const uint8_t *tag,uint8_t *out)
{
    if((ctx==NULL)||!s_hgost_block_size_valid(ctx->block_size)||(nonce==NULL)||(nonce_length!=ctx->block_size)||(tag==NULL)||((length>0)&&((in==NULL)||(out==NULL)))||((aad_length>0)&&(aad==NULL)))
    {
        return false;
    }
    size_t n=ctx->block_size;
    uint8_t icn[16];
    memcpy(icn,nonce,n);
    icn[0]&=0x7F;
    uint8_t sum[16];
    if(!s_mgm_authenticate(ctx,icn,aad,aad_length,in,length,sum))
    {
        return false;
    }
    uint8_t expected[16];
    if(!hgost_block_encrypt(ctx,sum,expected))
    {
        return false;
    }
    uint8_t diff=0;
    for(size_t i=0;i<n;i++)
    {
        diff|=(uint8_t)(expected[i]^tag[i]);
    }
    if(diff!=0)
    {
        return false;
    }
    uint8_t y[16];
    if(!hgost_block_encrypt(ctx,icn,y))
    {
        return false;
    }
    for(size_t offset=0;offset<length;offset+=n)
    {
        uint8_t gamma[16];
        if(!hgost_block_encrypt(ctx,y,gamma))
        {
            return false;
        }
        size_t copy_length=length-offset;
        if(copy_length>n)
        {
            copy_length=n;
        }
        for(size_t i=0;i<copy_length;i++)
        {
            out[offset+i]=(uint8_t)(in[offset+i]^gamma[i]);
        }
        s_mgm_incr(y,n/2,n/2);
    }
    return true;
}

/* ---------- Streebog ---------- */

static const uint64_t s_streebog_a[64]={
    UINT64_C(0x8E20FAA72BA0B470), UINT64_C(0x47107DDD9B505A38), UINT64_C(0xAD08B0E0C3282D1C), UINT64_C(0xD8045870EF14980E),
    UINT64_C(0x6C022C38F90A4C07), UINT64_C(0x3601161CF205268D), UINT64_C(0x1B8E0B0E798C13C8), UINT64_C(0x83478B07B2468764),
    UINT64_C(0xA011D380818E8F40), UINT64_C(0x5086E740CE47C920), UINT64_C(0x2843FD2067ADEA10), UINT64_C(0x14AFF010BDD87508),
    UINT64_C(0x0AD97808D06CB404), UINT64_C(0x05E23C0468365A02), UINT64_C(0x8C711E02341B2D01), UINT64_C(0x46B60F011A83988E),
    UINT64_C(0x90DAB52A387AE76F), UINT64_C(0x486DD4151C3DFDB9), UINT64_C(0x24B86A840E90F0D2), UINT64_C(0x125C354207487869),
    UINT64_C(0x092E94218D243CBA), UINT64_C(0x8A174A9EC8121E5D), UINT64_C(0x4585254F64090FA0), UINT64_C(0xACCC9CA9328A8950),
    UINT64_C(0x9D4DF05D5F661451), UINT64_C(0xC0A878A0A1330AA6), UINT64_C(0x60543C50DE970553), UINT64_C(0x302A1E286FC58CA7),
    UINT64_C(0x18150F14B9EC46DD), UINT64_C(0x0C84890AD27623E0), UINT64_C(0x0642CA05693B9F70), UINT64_C(0x0321658CBA93C138),
    UINT64_C(0x86275DF09CE8AAA8), UINT64_C(0x439DA0784E745554), UINT64_C(0xAFC0503C273AA42A), UINT64_C(0xD960281E9D1D5215),
    UINT64_C(0xE230140FC0802984), UINT64_C(0x71180A8960409A42), UINT64_C(0xB60C05CA30204D21), UINT64_C(0x5B068C651810A89E),
    UINT64_C(0x456C34887A3805B9), UINT64_C(0xAC361A443D1C8CD2), UINT64_C(0x561B0D22900E4669), UINT64_C(0x2B838811480723BA),
    UINT64_C(0x9BCF4486248D9F5D), UINT64_C(0xC3E9224312C8C1A0), UINT64_C(0xEFFA11AF0964EE50), UINT64_C(0xF97D86D98A327728),
    UINT64_C(0xE4FA2054A80B329C), UINT64_C(0x727D102A548B194E), UINT64_C(0x39B008152ACB8227), UINT64_C(0x9258048415EB419D),
    UINT64_C(0x492C024284FBAEC0), UINT64_C(0xAA16012142F35760), UINT64_C(0x550B8E9E21F7A530), UINT64_C(0xA48B474F9EF5DC18),
    UINT64_C(0x70A6A56E2440598E), UINT64_C(0x3853DC371220A247), UINT64_C(0x1CA76E95091051AD), UINT64_C(0x0EDD37C48A08A6D8),
    UINT64_C(0x07E095624504536C), UINT64_C(0x8D70C431AC02A736), UINT64_C(0xC83862965601DD1B), UINT64_C(0x641C314B2B8EE083),
};
static const uint64_t s_streebog_c[12][8]={
    {UINT64_C(0xDD806559F2A64507),UINT64_C(0x05767436CC744D23),UINT64_C(0xA2422A08A460D315),UINT64_C(0x4B7CE09192676901),UINT64_C(0x714EB88D7585C4FC),UINT64_C(0x2F6A76432E45D016),UINT64_C(0xEBCB2F81C0657C1F),UINT64_C(0xB1085BDA1ECADAE9)},
    {UINT64_C(0xE679047021B19BB7),UINT64_C(0x55DDA21BD7CBCD56),UINT64_C(0x5CB561C2DB0AA7CA),UINT64_C(0x9AB5176B12D69958),UINT64_C(0x61D55E0F16B50131),UINT64_C(0xF3FEEA720A232B98),UINT64_C(0x4FE39D460F70B5D7),UINT64_C(0x6FA3B58AA99D2F1A)},
    {UINT64_C(0x991E96F50ABA0AB2),UINT64_C(0xC2B6F443867ADB31),UINT64_C(0xC1C93A376062DB09),UINT64_C(0xD3E20FE490359EB1),UINT64_C(0xF2EA7514B1297B7B),UINT64_C(0x06F15E5F529C1F8B),UINT64_C(0x0A39FC286A3D8435),UINT64_C(0xF574DCAC2BCE2FC7)},
    {UINT64_C(0x220CBEBC84E3D12E),UINT64_C(0x3453EAA193E837F1),UINT64_C(0xD8B71333935203BE),UINT64_C(0xA9D72C82ED03D675),UINT64_C(0x9D721CAD685E353F),UINT64_C(0x488E857E335C3C7D),UINT64_C(0xF948E1A05D71E4DD),UINT64_C(0xEF1FDFB3E81566D2)},
    {UINT64_C(0x601758FD7C6CFE57),UINT64_C(0x7A56A27EA9EA63F5),UINT64_C(0xDFFF00B723271A16),UINT64_C(0xBFCD1747253AF5A3),UINT64_C(0x359E35D7800FFFBD),UINT64_C(0x7F151C1F1686104A),UINT64_C(0x9A3F410C6CA92363),UINT64_C(0x4BEA6BACAD474799)},
    {UINT64_C(0xFA68407A46647D6E),UINT64_C(0xBF71C57236904F35),UINT64_C(0x0AF21F66C2BEC6B6),UINT64_C(0xCFFAA6B71C9AB7B4),UINT64_C(0x187F9AB49AF08EC6),UINT64_C(0x2D66C4F95142A46C),UINT64_C(0x6FA4C33B7A3039C0),UINT64_C(0xAE4FAEAE1D3AD3D9)},
    {UINT64_C(0x8886564D3A14D493),UINT64_C(0x3517454CA23C4AF3),UINT64_C(0x06476983284A0504),UINT64_C(0x0992ABC52D822C37),UINT64_C(0xD3473E33197A93C9),UINT64_C(0x399EC6C7E6BF87C9),UINT64_C(0x51AC86FEBF240954),UINT64_C(0xF4C70E16EEAAC5EC)},
    {UINT64_C(0xA47F0DD4BF02E71E),UINT64_C(0x36ACC2355951A8D9),UINT64_C(0x69D18D2BD1A5C42F),UINT64_C(0xF4892BCB929B0690),UINT64_C(0x89B4443B4DDBC49A),UINT64_C(0x4EB7F8719C36DE1E),UINT64_C(0x03E7AA020C6E4141),UINT64_C(0x9B1F5B424D93C9A7)},
    {UINT64_C(0x7261445183235ADB),UINT64_C(0x0E38DC92CB1F2A60),UINT64_C(0x7B2B8A9AA6079C54),UINT64_C(0x800A440BDBB2CEB1),UINT64_C(0x3CD955B7E00D0984),UINT64_C(0x3A7D3A1B25894224),UINT64_C(0x944C9AD8EC165FDE),UINT64_C(0x378F5A541631229B)},
    {UINT64_C(0x74B4C7FB98459CED),UINT64_C(0x3698FAD1153BB6C3),UINT64_C(0x7A1E6C303B7652F4),UINT64_C(0x9FE76702AF69334B),UINT64_C(0x1FFFE18A1B336103),UINT64_C(0x8941E71CFF8A78DB),UINT64_C(0x382AE548B2E4F3F3),UINT64_C(0xABBEDEA680056F52)},
    {UINT64_C(0x6BCAA4CD81F32D1B),UINT64_C(0xDEA2594AC06FD85D),UINT64_C(0xEFBACD1D7D476E98),UINT64_C(0x8A1D71EFEA48B9CA),UINT64_C(0x2001802114846679),UINT64_C(0xD8FA6BBBEBAB0761),UINT64_C(0x3002C6CD635AFE94),UINT64_C(0x7BCD9ED0EFC889FB)},
    {UINT64_C(0x48BC924AF11BD720),UINT64_C(0xFAF417D5D9B21B99),UINT64_C(0xE71DA4AA88E12852),UINT64_C(0x5D80EF9D1891CC86),UINT64_C(0xF82012D430219F9B),UINT64_C(0xCDA43C32BCDF1D77),UINT64_C(0xD21380B00449B17A),UINT64_C(0x378EE767F11631BA)},
};


static uint64_t s_streebog_load_le64(const uint8_t *p)
{
    return ((uint64_t)p[0])|((uint64_t)p[1]<<8)|((uint64_t)p[2]<<16)|((uint64_t)p[3]<<24)
           |((uint64_t)p[4]<<32)|((uint64_t)p[5]<<40)|((uint64_t)p[6]<<48)|((uint64_t)p[7]<<56);
}

static void s_streebog_store_le64(uint8_t *p,uint64_t value)
{
    for(size_t i=0;i<8;i++)
    {
        p[i]=(uint8_t)(value>>(8*i));
    }
}

static uint64_t s_streebog_linear(uint64_t value)
{
    uint64_t result=0;
    for(size_t i=0;i<64;i++)
    {
        if(((value>>(63-i))&1u)!=0)
        {
            result^=s_streebog_a[i];
        }
    }
    return result;
}

static void s_streebog_lps(uint8_t state[64])
{
    uint8_t temp[64];
    for(size_t i=0;i<64;i++)
    {
        temp[i]=s_gost_pi[state[i]];
    }
    for(size_t j=0;j<64;j++)
    {
        state[j]=temp[(j%8)*8+(j/8)];
    }
    for(size_t g=0;g<8;g++)
    {
        uint64_t x=s_streebog_load_le64(state+8*g);
        uint64_t y=s_streebog_linear(x);
        s_streebog_store_le64(state+8*g,y);
    }
}

static void s_streebog_xor(uint8_t *dst,const uint8_t *src)
{
    for(size_t i=0;i<64;i++)
    {
        dst[i]^=src[i];
    }
}

static void s_streebog_add(uint8_t *dst,const uint8_t *src)
{
    uint32_t carry=0;
    for(size_t i=0;i<64;i++)
    {
        uint32_t sum=(uint32_t)dst[i]+(uint32_t)src[i]+carry;
        dst[i]=(uint8_t)sum;
        carry=sum>>8;
    }
}

static void s_streebog_c_add(uint8_t state[64],size_t index)
{
    uint8_t c[64];
    for(size_t i=0;i<8;i++)
    {
        s_streebog_store_le64(c+8*i,s_streebog_c[index][i]);
    }
    s_streebog_xor(state,c);
}

static void s_streebog_g(uint8_t h[64],const uint8_t N[64],const uint8_t m[64])
{
    uint8_t K[64];
    memcpy(K,h,64);
    s_streebog_xor(K,N);
    s_streebog_lps(K);
    uint8_t state[64];
    memcpy(state,m,64);
    for(size_t i=0;i<12;i++)
    {
        s_streebog_xor(state,K);
        s_streebog_lps(state);
        s_streebog_c_add(K,i);
        s_streebog_lps(K);
    }
    s_streebog_xor(state,K);
    s_streebog_xor(state,h);
    s_streebog_xor(state,m);
    memcpy(h,state,64);
}

static int s_streebog_starts(hstreebog_context_t *ctx,bool is512)
{
    if(ctx==NULL)
    {
        return -1;
    }
    memset(ctx,0,sizeof(*ctx));
    ctx->is512=is512;
    if(!is512)
    {
        memset(ctx->h,1,sizeof(ctx->h));
    }
    return 0;
}

static int s_streebog_update(hstreebog_context_t *ctx,const uint8_t *input,size_t ilen)
{
    if((ctx==NULL)||((input==NULL)&&(ilen>0)))
    {
        return -1;
    }
    size_t offset=0;
    while(offset<ilen)
    {
        size_t copy_length=64-ctx->buffer_length;
        if(copy_length>ilen-offset)
        {
            copy_length=ilen-offset;
        }
        memcpy(ctx->buffer+ctx->buffer_length,input+offset,copy_length);
        ctx->buffer_length+=copy_length;
        offset+=copy_length;
        if(ctx->buffer_length==64)
        {
            s_streebog_g((uint8_t *)ctx->h,(const uint8_t *)ctx->N,ctx->buffer);
            uint8_t n512[64]= {0};
            n512[1]=0x02;
            s_streebog_add((uint8_t *)ctx->N,n512);
            s_streebog_add((uint8_t *)ctx->Sigma,ctx->buffer);
            ctx->buffer_length=0;
        }
    }
    return 0;
}

static int s_streebog_finish(hstreebog_context_t *ctx,uint8_t *output,size_t output_length)
{
    if((ctx==NULL)||(output==NULL)||(output_length!=(ctx->is512?64u:32u)))
    {
        return -1;
    }
    uint8_t m[64];
    memcpy(m,ctx->buffer,ctx->buffer_length);
    memset(m+ctx->buffer_length,0,64-ctx->buffer_length);
    m[ctx->buffer_length]=0x01;
    s_streebog_g((uint8_t *)ctx->h,(const uint8_t *)ctx->N,m);
    uint8_t len_block[64]= {0};
    uint64_t bits=(uint64_t)ctx->buffer_length*8;
    s_streebog_store_le64(len_block,bits);
    s_streebog_add((uint8_t *)ctx->N,len_block);
    s_streebog_add((uint8_t *)ctx->Sigma,m);
    uint8_t zero[64]= {0};
    s_streebog_g((uint8_t *)ctx->h,zero,(const uint8_t *)ctx->N);
    s_streebog_g((uint8_t *)ctx->h,zero,(const uint8_t *)ctx->Sigma);
    if(ctx->is512)
    {
        memcpy(output,(const uint8_t *)ctx->h,64);
    }
    else
    {
        memcpy(output,((const uint8_t *)ctx->h)+32,32);
    }
    hsecure_zero(ctx,sizeof(*ctx));
    return 0;
}

int hstreebog256_starts(hstreebog256_context_t *ctx)
{
    return s_streebog_starts(ctx,false);
}

int hstreebog256_update(hstreebog256_context_t *ctx,const uint8_t *input,size_t ilen)
{
    return s_streebog_update(ctx,input,ilen);
}

int hstreebog256_finish(hstreebog256_context_t *ctx,hstreebog256_hash_t output)
{
    return s_streebog_finish(ctx,output,32);
}

int hstreebog256(const uint8_t *input,size_t ilen,hstreebog256_hash_t output)
{
    hstreebog256_context_t ctx;
    if(hstreebog256_starts(&ctx)!=0)
    {
        return -1;
    }
    if(hstreebog256_update(&ctx,input,ilen)!=0)
    {
        return -1;
    }
    return hstreebog256_finish(&ctx,output);
}

int hstreebog512_starts(hstreebog512_context_t *ctx)
{
    return s_streebog_starts(ctx,true);
}

int hstreebog512_update(hstreebog512_context_t *ctx,const uint8_t *input,size_t ilen)
{
    return s_streebog_update(ctx,input,ilen);
}

int hstreebog512_finish(hstreebog512_context_t *ctx,hstreebog512_hash_t output)
{
    return s_streebog_finish(ctx,output,64);
}

int hstreebog512(const uint8_t *input,size_t ilen,hstreebog512_hash_t output)
{
    hstreebog512_context_t ctx;
    if(hstreebog512_starts(&ctx)!=0)
    {
        return -1;
    }
    if(hstreebog512_update(&ctx,input,ilen)!=0)
    {
        return -1;
    }
    return hstreebog512_finish(&ctx,output);
}

/* ---------- KDF/PRF/TLSTREE ---------- */

static bool s_hmac_gost256(const uint8_t *key,size_t key_length,const uint8_t *data1,size_t len1,const uint8_t *data2,size_t len2,uint8_t output[32])
{
    hhmac_gost3411_2012_256_context_t ctx;
    if(hhmac_gost3411_2012_256_starts(&ctx,key,key_length)!=0)
    {
        return false;
    }
    if((len1>0)&&(hhmac_gost3411_2012_256_update(&ctx,data1,len1)!=0))
    {
        return false;
    }
    if((len2>0)&&(hhmac_gost3411_2012_256_update(&ctx,data2,len2)!=0))
    {
        return false;
    }
    if(hhmac_gost3411_2012_256_finish(&ctx)!=0)
    {
        return false;
    }
    memcpy(output,ctx.hash_result,32);
    hsecure_zero(&ctx,sizeof(ctx));
    return true;
}

static bool s_hmac_gost512(const uint8_t *key,size_t key_length,const uint8_t *data1,size_t len1,uint8_t output[64])
{
    hhmac_gost3411_2012_512_context_t ctx;
    if(hhmac_gost3411_2012_512_starts(&ctx,key,key_length)!=0)
    {
        return false;
    }
    if((len1>0)&&(hhmac_gost3411_2012_512_update(&ctx,data1,len1)!=0))
    {
        return false;
    }
    if(hhmac_gost3411_2012_512_finish(&ctx)!=0)
    {
        return false;
    }
    memcpy(output,ctx.hash_result,64);
    hsecure_zero(&ctx,sizeof(ctx));
    return true;
}

bool hgost_kdf_gost3411_2012_256(const uint8_t key[HGOST_KEY_SIZE],const uint8_t *label,size_t label_length,const uint8_t *seed,size_t seed_length,uint8_t output[32])
{
    if((key==NULL)||(output==NULL)||((label==NULL)&&(label_length>0))||((seed==NULL)&&(seed_length>0)))
    {
        return false;
    }
    hhmac_gost3411_2012_256_context_t ctx;
    if(hhmac_gost3411_2012_256_starts(&ctx,key,HGOST_KEY_SIZE)!=0)
    {
        return false;
    }
    uint8_t head=0x01;
    hhmac_gost3411_2012_256_update(&ctx,&head,1);
    if(label_length>0)
    {
        hhmac_gost3411_2012_256_update(&ctx,label,label_length);
    }
    uint8_t zero=0;
    hhmac_gost3411_2012_256_update(&ctx,&zero,1);
    if(seed_length>0)
    {
        hhmac_gost3411_2012_256_update(&ctx,seed,seed_length);
    }
    uint8_t tail[2]= {0x01,0x00};
    hhmac_gost3411_2012_256_update(&ctx,tail,2);
    hhmac_gost3411_2012_256_finish(&ctx);
    memcpy(output,ctx.hash_result,32);
    hsecure_zero(&ctx,sizeof(ctx));
    return true;
}

bool hgost_kdf_tree_gost3411_2012_256(const uint8_t key[HGOST_KEY_SIZE],const uint8_t *label,size_t label_length,const uint8_t *seed,size_t seed_length,size_t representation,uint8_t *output,size_t output_length)
{
    if((key==NULL)||(output==NULL)||(output_length==0)||((output_length%32)!=0)||(representation<1)||(representation>4)||((label==NULL)&&(label_length>0))||((seed==NULL)&&(seed_length>0)))
    {
        return false;
    }
    size_t iterations=output_length/32;
    uint64_t max_iterations=(((uint64_t)1u)<<(8u*(unsigned int)representation))-1u;
    if((uint64_t)iterations>max_iterations)
    {
        return false;
    }
    /* 迭代次数上限保证output_length*8不会在uint64_t中溢出。 */
    /* L的简短大端编码 */
    uint64_t bits=(uint64_t)output_length*8;
    uint8_t len_repr[8];
    size_t len_length=0;
    {
        uint8_t temp[8];
        size_t count=0;
        uint64_t value=bits;
        do
        {
            temp[count++]=(uint8_t)value;
            value>>=8;
        }
        while(value!=0);
        len_length=count;
        for(size_t i=0;i<count;i++)
        {
            len_repr[i]=temp[count-1-i];
        }
    }
    for(size_t index=0;index<iterations;index++)
    {
        uint64_t iter=(uint64_t)index+1u;
        uint8_t counter[4];
        for(size_t i=0;i<representation;i++)
        {
            counter[representation-1-i]=(uint8_t)((iter>>(8*i))&0xFF);
        }
        hhmac_gost3411_2012_256_context_t ctx;
        if(hhmac_gost3411_2012_256_starts(&ctx,key,HGOST_KEY_SIZE)!=0)
        {
            return false;
        }
        hhmac_gost3411_2012_256_update(&ctx,counter,representation);
        if(label_length>0)
        {
            hhmac_gost3411_2012_256_update(&ctx,label,label_length);
        }
        uint8_t zero=0;
        hhmac_gost3411_2012_256_update(&ctx,&zero,1);
        if(seed_length>0)
        {
            hhmac_gost3411_2012_256_update(&ctx,seed,seed_length);
        }
        hhmac_gost3411_2012_256_update(&ctx,len_repr,len_length);
        hhmac_gost3411_2012_256_finish(&ctx);
        memcpy(output+32*index,ctx.hash_result,32);
        hsecure_zero(&ctx,sizeof(ctx));
    }
    return true;
}

static bool s_prf_p_hash(bool is512,const uint8_t *secret,size_t secret_length,const uint8_t *label,size_t label_length,const uint8_t *seed,size_t seed_length,uint8_t *output,size_t output_length)
{
    size_t hash_length=is512?64:32;
    uint8_t a[64];
    uint8_t block[64];
    /* A(1) = HMAC(secret, label || seed) */
    {
        hhmac_gost3411_2012_256_context_t h256;
        hhmac_gost3411_2012_512_context_t h512;
        if(is512)
        {
            if(hhmac_gost3411_2012_512_starts(&h512,secret,secret_length)!=0)
            {
                return false;
            }
            if(label_length>0) hhmac_gost3411_2012_512_update(&h512,label,label_length);
            if(seed_length>0) hhmac_gost3411_2012_512_update(&h512,seed,seed_length);
            hhmac_gost3411_2012_512_finish(&h512);
            memcpy(a,h512.hash_result,64);
        }
        else
        {
            if(hhmac_gost3411_2012_256_starts(&h256,secret,secret_length)!=0)
            {
                return false;
            }
            if(label_length>0) hhmac_gost3411_2012_256_update(&h256,label,label_length);
            if(seed_length>0) hhmac_gost3411_2012_256_update(&h256,seed,seed_length);
            hhmac_gost3411_2012_256_finish(&h256);
            memcpy(a,h256.hash_result,32);
        }
    }
    size_t offset=0;
    while(offset<output_length)
    {
        /* HMAC(secret, A || label || seed) */
        hhmac_gost3411_2012_256_context_t h256;
        hhmac_gost3411_2012_512_context_t h512;
        if(is512)
        {
            if(hhmac_gost3411_2012_512_starts(&h512,secret,secret_length)!=0) return false;
            hhmac_gost3411_2012_512_update(&h512,a,hash_length);
            if(label_length>0) hhmac_gost3411_2012_512_update(&h512,label,label_length);
            if(seed_length>0) hhmac_gost3411_2012_512_update(&h512,seed,seed_length);
            hhmac_gost3411_2012_512_finish(&h512);
            memcpy(block,h512.hash_result,64);
        }
        else
        {
            if(hhmac_gost3411_2012_256_starts(&h256,secret,secret_length)!=0) return false;
            hhmac_gost3411_2012_256_update(&h256,a,hash_length);
            if(label_length>0) hhmac_gost3411_2012_256_update(&h256,label,label_length);
            if(seed_length>0) hhmac_gost3411_2012_256_update(&h256,seed,seed_length);
            hhmac_gost3411_2012_256_finish(&h256);
            memcpy(block,h256.hash_result,32);
        }
        size_t copy_length=output_length-offset;
        if(copy_length>hash_length)
        {
            copy_length=hash_length;
        }
        memcpy(output+offset,block,copy_length);
        offset+=copy_length;
        if(offset<output_length)
        {
            if(is512)
            {
                if(!s_hmac_gost512(secret,secret_length,a,hash_length,block)) return false;
                memcpy(a,block,64);
            }
            else
            {
                if(!s_hmac_gost256(secret,secret_length,a,hash_length,NULL,0,block)) return false;
                memcpy(a,block,32);
            }
        }
    }
    hsecure_zero(a,sizeof(a));
    hsecure_zero(block,sizeof(block));
    return true;
}

bool hgost_prf_tls_gost3411_2012_256(const uint8_t *secret,size_t secret_length,const uint8_t *label,size_t label_length,const uint8_t *seed,size_t seed_length,uint8_t *output,size_t output_length)
{
    if(((secret==NULL)&&(secret_length>0))||((label==NULL)&&(label_length>0))||((seed==NULL)&&(seed_length>0))||((output==NULL)&&(output_length>0)))
    {
        return false;
    }
    return s_prf_p_hash(false,secret,secret_length,label,label_length,seed,seed_length,output,output_length);
}

bool hgost_prf_tls_gost3411_2012_512(const uint8_t *secret,size_t secret_length,const uint8_t *label,size_t label_length,const uint8_t *seed,size_t seed_length,uint8_t *output,size_t output_length)
{
    if(((secret==NULL)&&(secret_length>0))||((label==NULL)&&(label_length>0))||((seed==NULL)&&(seed_length>0))||((output==NULL)&&(output_length>0)))
    {
        return false;
    }
    return s_prf_p_hash(true,secret,secret_length,label,label_length,seed,seed_length,output,output_length);
}

bool hgost_tlstree(const uint8_t key[HGOST_KEY_SIZE],uint64_t sequence,hgost_cipher_t cipher,int mode,uint8_t output[HGOST_KEY_SIZE])
{
    if((key==NULL)||(output==NULL))
    {
        return false;
    }
    uint64_t c1=0,c2=0,c3=0;
    if((cipher==HGOST_CIPHER_KUZNYECHIK)&&(mode==0))
    {
        c1=UINT64_C(0xFFFFFFFF00000000);
        c2=UINT64_C(0xFFFFFFFFFFF80000);
        c3=UINT64_C(0xFFFFFFFFFFFFFFC0);
    }
    else if((cipher==HGOST_CIPHER_MAGMA)&&(mode==0))
    {
        c1=UINT64_C(0xFFFFFFC000000000);
        c2=UINT64_C(0xFFFFFFFFFE000000);
        c3=UINT64_C(0xFFFFFFFFFFFFF000);
    }
    else if((cipher==HGOST_CIPHER_KUZNYECHIK)&&(mode==1))
    {
        c1=UINT64_C(0xffffffffe0000000);
        c2=UINT64_C(0xffffffffffff0000);
        c3=UINT64_C(0xfffffffffffffff8);
    }
    else if((cipher==HGOST_CIPHER_MAGMA)&&(mode==1))
    {
        c1=UINT64_C(0xfffffffffc000000);
        c2=UINT64_C(0xffffffffffffe000);
        c3=UINT64_C(0xffffffffffffffff);
    }
    else if((cipher==HGOST_CIPHER_KUZNYECHIK)&&(mode==2))
    {
        c1=UINT64_C(0xf800000000000000);
        c2=UINT64_C(0xfffffff000000000);
        c3=UINT64_C(0xffffffffffffe000);
    }
    else if((cipher==HGOST_CIPHER_MAGMA)&&(mode==2))
    {
        c1=UINT64_C(0xffe0000000000000);
        c2=UINT64_C(0xffffffffc0000000);
        c3=UINT64_C(0xffffffffffffff80);
    }
    else
    {
        return false;
    }
    uint8_t seed[8];
    uint64_t constants[3]= {c1,c2,c3};
    uint8_t current[32];
    uint8_t next[32];
    memcpy(current,key,32);
    for(size_t level=0;level<3;level++)
    {
        uint64_t v=sequence&constants[level];
        for(size_t i=0;i<8;i++)
        {
            seed[7-i]=(uint8_t)(v>>(8*i));
        }
        char const *label;
        if(level==0) label="level1";
        else if(level==1) label="level2";
        else label="level3";
        if(!hgost_kdf_gost3411_2012_256(current,(const uint8_t *)label,6,seed,8,next))
        {
            hsecure_zero(current,sizeof(current));
            return false;
        }
        memcpy(current,next,32);
    }
    memcpy(output,current,32);
    hsecure_zero(current,sizeof(current));
    hsecure_zero(next,sizeof(next));
    return true;
}

#include "hgost_ecc.c"
