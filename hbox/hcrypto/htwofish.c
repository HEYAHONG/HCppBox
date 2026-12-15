/* Twofish block cipher. Core adapted from LibTomCrypt (Unlicense). */
#include "htwofish.h"
#include "hblockmode.h"
#include "hsecurezero.h"
#include "string.h"

#define HTWOFISH_ROL32(x,n) (((x) << (n)) | ((x) >> (32-(n))))
#define HTWOFISH_ROR32(x,n) (((x) >> (n)) | ((x) << (32-(n))))
#define HTWOFISH_BYTE(x,n) ((uint8_t)(((x) >> (8*(n))) & 0xFF))
#define HTWOFISH_LOAD32L(dst,src) do { \
    (dst)=((uint32_t)(src)[0])|((uint32_t)(src)[1]<<8)|((uint32_t)(src)[2]<<16)|((uint32_t)(src)[3]<<24); \
} while(0)
#define HTWOFISH_STORE32L(src,dst) do { \
    (dst)[0]=(uint8_t)(src); \
    (dst)[1]=(uint8_t)((src)>>8); \
    (dst)[2]=(uint8_t)((src)>>16); \
    (dst)[3]=(uint8_t)((src)>>24); \
} while(0)

#define HTWOFISH_MDS_POLY 0x169
#define HTWOFISH_RS_POLY 0x14D

static const uint8_t htwofish_rs[4][8]=
{
    { 0x01, 0xA4, 0x55, 0x87, 0x5A, 0x58, 0xDB, 0x9E },
    { 0xA4, 0x56, 0x82, 0xF3, 0x1E, 0xC6, 0x68, 0xE5 },
    { 0x02, 0xA1, 0xFC, 0xC1, 0x47, 0xAE, 0x3D, 0x19 },
    { 0xA4, 0x55, 0x87, 0x5A, 0x58, 0xDB, 0x9E, 0x03 }
};

static const uint8_t htwofish_qord[4][5]=
{
    { 1, 1, 0, 0, 1 },
    { 0, 1, 1, 0, 0 },
    { 0, 0, 0, 1, 1 },
    { 1, 0, 1, 1, 0 }
};

static const uint8_t htwofish_qbox[2][4][16]=
{
    {
        { 0x8, 0x1, 0x7, 0xD, 0x6, 0xF, 0x3, 0x2, 0x0, 0xB, 0x5, 0x9, 0xE, 0xC, 0xA, 0x4 },
        { 0xE, 0xC, 0xB, 0x8, 0x1, 0x2, 0x3, 0x5, 0xF, 0x4, 0xA, 0x6, 0x7, 0x0, 0x9, 0xD },
        { 0xB, 0xA, 0x5, 0xE, 0x6, 0xD, 0x9, 0x0, 0xC, 0x8, 0xF, 0x3, 0x2, 0x4, 0x7, 0x1 },
        { 0xD, 0x7, 0xF, 0x4, 0x1, 0x2, 0x6, 0xE, 0x9, 0xB, 0x3, 0x0, 0x8, 0x5, 0xC, 0xA }
    },
    {
        { 0x2, 0x8, 0xB, 0xD, 0xF, 0x7, 0x6, 0xE, 0x3, 0x1, 0x9, 0x4, 0x0, 0xA, 0xC, 0x5 },
        { 0x1, 0xE, 0x2, 0xB, 0x4, 0xC, 0x3, 0x7, 0x6, 0xD, 0xA, 0x5, 0xF, 0x9, 0x0, 0x8 },
        { 0x4, 0xC, 0x7, 0x5, 0x1, 0x6, 0x9, 0xA, 0x0, 0xE, 0xD, 0x8, 0x2, 0xB, 0x3, 0xF },
        { 0xB, 0x9, 0x5, 0x1, 0xC, 0x3, 0xD, 0xE, 0x6, 0x4, 0x7, 0xF, 0x2, 0x0, 0x8, 0xA }
    }
};

static uint32_t htwofish_sbox(int i,uint32_t x)
{
    uint8_t a0,b0,a1,b1,a2,b2,a3,b3,a4,b4,y;
    a0=(uint8_t)((x>>4)&15);
    b0=(uint8_t)(x&15);
    a1=(uint8_t)(a0^b0);
    b1=(uint8_t)((a0^((b0<<3)|(b0>>1))^(a0<<3))&15);
    a2=htwofish_qbox[i][0][a1];
    b2=htwofish_qbox[i][1][b1];
    a3=(uint8_t)(a2^b2);
    b3=(uint8_t)((a2^((b2<<3)|(b2>>1))^(a2<<3))&15);
    a4=htwofish_qbox[i][2][a3];
    b4=htwofish_qbox[i][3][b3];
    y=(uint8_t)((b4<<4)+a4);
    return (uint32_t)y;
}

static uint32_t htwofish_gf_mult(uint32_t a,uint32_t b,uint32_t p)
{
    uint32_t result;
    uint32_t B[2];
    uint32_t P[2];
    P[1]=p;
    B[1]=b;
    result=P[0]=B[0]=0;
    result^=B[a&1]; a>>=1; B[1]=P[B[1]>>7]^(B[1]<<1);
    result^=B[a&1]; a>>=1; B[1]=P[B[1]>>7]^(B[1]<<1);
    result^=B[a&1]; a>>=1; B[1]=P[B[1]>>7]^(B[1]<<1);
    result^=B[a&1]; a>>=1; B[1]=P[B[1]>>7]^(B[1]<<1);
    result^=B[a&1]; a>>=1; B[1]=P[B[1]>>7]^(B[1]<<1);
    result^=B[a&1]; a>>=1; B[1]=P[B[1]>>7]^(B[1]<<1);
    result^=B[a&1]; a>>=1; B[1]=P[B[1]>>7]^(B[1]<<1);
    result^=B[a&1];
    return result;
}

static uint32_t htwofish_mds_column_mult(uint8_t in,int col)
{
    uint32_t x01,x5B,xEF;
    x01=in;
    x5B=htwofish_gf_mult(in,0x5B,HTWOFISH_MDS_POLY);
    xEF=htwofish_gf_mult(in,0xEF,HTWOFISH_MDS_POLY);
    switch(col)
    {
    case 0:
        return (x01<<0)|(x5B<<8)|(xEF<<16)|(xEF<<24);
    case 1:
        return (xEF<<0)|(xEF<<8)|(x5B<<16)|(x01<<24);
    case 2:
        return (x5B<<0)|(xEF<<8)|(x01<<16)|(xEF<<24);
    case 3:
        return (x5B<<0)|(x01<<8)|(xEF<<16)|(x5B<<24);
    default:
        return 0;
    }
}

static void htwofish_mds_mult(const uint8_t *in,uint8_t *out)
{
    uint32_t tmp=0;
    for(int x=0; x<4; x++)
    {
        tmp^=htwofish_mds_column_mult(in[x],x);
    }
    HTWOFISH_STORE32L(tmp,out);
}

static void htwofish_rs_mult(const uint8_t *in,uint8_t *out)
{
    for(int x=0; x<4; x++)
    {
        out[x]=0;
        for(int y=0; y<8; y++)
        {
            out[x]^=(uint8_t)htwofish_gf_mult(in[y],htwofish_rs[x][y],HTWOFISH_RS_POLY);
        }
    }
}

static void htwofish_h_func(const uint8_t *in,uint8_t *out,const uint8_t *M,int k,int offset)
{
    uint8_t y[4];
    for(int x=0; x<4; x++)
    {
        y[x]=in[x];
    }
    switch(k)
    {
    case 4:
        y[0]=(uint8_t)(htwofish_sbox(1,y[0])^M[4*(6+offset)+0]);
        y[1]=(uint8_t)(htwofish_sbox(0,y[1])^M[4*(6+offset)+1]);
        y[2]=(uint8_t)(htwofish_sbox(0,y[2])^M[4*(6+offset)+2]);
        y[3]=(uint8_t)(htwofish_sbox(1,y[3])^M[4*(6+offset)+3]);
        /* fallthrough */
    case 3:
        y[0]=(uint8_t)(htwofish_sbox(1,y[0])^M[4*(4+offset)+0]);
        y[1]=(uint8_t)(htwofish_sbox(1,y[1])^M[4*(4+offset)+1]);
        y[2]=(uint8_t)(htwofish_sbox(0,y[2])^M[4*(4+offset)+2]);
        y[3]=(uint8_t)(htwofish_sbox(0,y[3])^M[4*(4+offset)+3]);
        /* fallthrough */
    case 2:
        y[0]=(uint8_t)htwofish_sbox(1,htwofish_sbox(0,htwofish_sbox(0,y[0])^M[4*(2+offset)+0])^M[4*(0+offset)+0]);
        y[1]=(uint8_t)htwofish_sbox(0,htwofish_sbox(0,htwofish_sbox(1,y[1])^M[4*(2+offset)+1])^M[4*(0+offset)+1]);
        y[2]=(uint8_t)htwofish_sbox(1,htwofish_sbox(1,htwofish_sbox(0,y[2])^M[4*(2+offset)+2])^M[4*(0+offset)+2]);
        y[3]=(uint8_t)htwofish_sbox(0,htwofish_sbox(1,htwofish_sbox(1,y[3])^M[4*(2+offset)+3])^M[4*(0+offset)+3]);
        break;
    default:
        break;
    }
    htwofish_mds_mult(y,out);
}

static uint32_t htwofish_g_func(uint32_t x,const htwofish_context_t *key)
{
    uint32_t res=0;
    for(uint8_t y=0; y<4; y++)
    {
        uint8_t z=key->start;
        uint8_t g=(uint8_t)htwofish_sbox(htwofish_qord[y][z++],(x>>(8*y))&255);
        uint8_t i=0;
        while(z!=5)
        {
            g=(uint8_t)(g^key->S[4*i+++y]);
            g=(uint8_t)htwofish_sbox(htwofish_qord[y][z++],g);
        }
        res^=htwofish_mds_column_mult(g,y);
    }
    return res;
}

static uint32_t htwofish_g1_func(uint32_t x,const htwofish_context_t *key)
{
    return htwofish_g_func(HTWOFISH_ROL32(x,8),key);
}

static bool htwofish_setup(const uint8_t *key,int keylen,htwofish_context_t *ctx)
{
    uint8_t tmp[4],tmp2[4],M[8*4];
    uint32_t A,B;
    if(keylen!=16 && keylen!=24 && keylen!=32)
    {
        return false;
    }
    memset(ctx,0,sizeof(*ctx));
    int k=keylen/8;
    for(int x=0; x<keylen; x++)
    {
        M[x]=key[x];
    }
    for(int x=0; x<k; x++)
    {
        htwofish_rs_mult(M+(x*8),ctx->S+(x*4));
    }
    for(int x=0; x<20; x++)
    {
        for(int y=0; y<4; y++)
        {
            tmp[y]=(uint8_t)(x+x);
        }
        htwofish_h_func(tmp,tmp2,M,k,0);
        HTWOFISH_LOAD32L(A,tmp2);
        for(int y=0; y<4; y++)
        {
            tmp[y]=(uint8_t)(x+x+1);
        }
        htwofish_h_func(tmp,tmp2,M,k,1);
        HTWOFISH_LOAD32L(B,tmp2);
        B=HTWOFISH_ROL32(B,8);
        ctx->K[x+x]=(A+B)&0xFFFFFFFFUL;
        ctx->K[x+x+1]=HTWOFISH_ROL32(B+B+A,9);
    }
    switch(k)
    {
    case 4:
        ctx->start=0;
        break;
    case 3:
        ctx->start=1;
        break;
    default:
        ctx->start=2;
        break;
    }
    return true;
}

static void htwofish_encrypt_core(const uint8_t *pt,uint8_t *ct,const htwofish_context_t *ctx)
{
    uint32_t a,b,c,d,ta,tb,tc,td,t1,t2;
    HTWOFISH_LOAD32L(a,pt+0);
    HTWOFISH_LOAD32L(b,pt+4);
    HTWOFISH_LOAD32L(c,pt+8);
    HTWOFISH_LOAD32L(d,pt+12);
    a^=ctx->K[0];
    b^=ctx->K[1];
    c^=ctx->K[2];
    d^=ctx->K[3];
    const uint32_t *k=ctx->K+8;
    for(int r=8; r!=0; --r)
    {
        t2=htwofish_g1_func(b,ctx);
        t1=htwofish_g_func(a,ctx)+t2;
        c=HTWOFISH_ROR32(c^(t1+k[0]),1);
        d=HTWOFISH_ROL32(d,1)^(t2+t1+k[1]);
        t2=htwofish_g1_func(d,ctx);
        t1=htwofish_g_func(c,ctx)+t2;
        a=HTWOFISH_ROR32(a^(t1+k[2]),1);
        b=HTWOFISH_ROL32(b,1)^(t2+t1+k[3]);
        k+=4;
    }
    ta=c^ctx->K[4];
    tb=d^ctx->K[5];
    tc=a^ctx->K[6];
    td=b^ctx->K[7];
    HTWOFISH_STORE32L(ta,ct+0);
    HTWOFISH_STORE32L(tb,ct+4);
    HTWOFISH_STORE32L(tc,ct+8);
    HTWOFISH_STORE32L(td,ct+12);
}

static void htwofish_decrypt_core(const uint8_t *ct,uint8_t *pt,const htwofish_context_t *ctx)
{
    uint32_t a,b,c,d,ta,tb,tc,td,t1,t2;
    HTWOFISH_LOAD32L(ta,ct+0);
    HTWOFISH_LOAD32L(tb,ct+4);
    HTWOFISH_LOAD32L(tc,ct+8);
    HTWOFISH_LOAD32L(td,ct+12);
    a=tc^ctx->K[6];
    b=td^ctx->K[7];
    c=ta^ctx->K[4];
    d=tb^ctx->K[5];
    const uint32_t *k=ctx->K+36;
    for(int r=8; r!=0; --r)
    {
        t2=htwofish_g1_func(d,ctx);
        t1=htwofish_g_func(c,ctx)+t2;
        a=HTWOFISH_ROL32(a,1)^(t1+k[2]);
        b=HTWOFISH_ROR32(b^(t2+t1+k[3]),1);
        t2=htwofish_g1_func(b,ctx);
        t1=htwofish_g_func(a,ctx)+t2;
        c=HTWOFISH_ROL32(c,1)^(t1+k[0]);
        d=HTWOFISH_ROR32(d^(t2+t1+k[1]),1);
        k-=4;
    }
    a^=ctx->K[0];
    b^=ctx->K[1];
    c^=ctx->K[2];
    d^=ctx->K[3];
    HTWOFISH_STORE32L(a,pt+0);
    HTWOFISH_STORE32L(b,pt+4);
    HTWOFISH_STORE32L(c,pt+8);
    HTWOFISH_STORE32L(d,pt+12);
}

bool htwofish_set_key(htwofish_context_t *ctx,const uint8_t *key,size_t key_length)
{
    if(ctx==NULL || key==NULL || key_length<HTWOFISH_MIN_KEY_SIZE || key_length>HTWOFISH_MAX_KEY_SIZE)
    {
        return false;
    }
    if(!htwofish_setup(key,(int)key_length,ctx))
    {
        hsecure_zero(ctx,sizeof(*ctx));
        return false;
    }
    return true;
}

bool htwofish_encrypt_block(const htwofish_context_t *ctx,const uint8_t in[HTWOFISH_BLOCK_SIZE],uint8_t out[HTWOFISH_BLOCK_SIZE])
{
    if(ctx==NULL || in==NULL || out==NULL)
    {
        return false;
    }
    htwofish_encrypt_core(in,out,ctx);
    return true;
}

bool htwofish_decrypt_block(const htwofish_context_t *ctx,const uint8_t in[HTWOFISH_BLOCK_SIZE],uint8_t out[HTWOFISH_BLOCK_SIZE])
{
    if(ctx==NULL || in==NULL || out==NULL)
    {
        return false;
    }
    htwofish_decrypt_core(in,out,ctx);
    return true;
}

static bool htwofish_blockmode_encrypt_block(const void *ctx,const uint8_t *in,uint8_t *out)
{
    return htwofish_encrypt_block((const htwofish_context_t *)ctx,in,out);
}

void htwofish_cbc_encrypt(const htwofish_context_t *ctx,const uint8_t *iv,const uint8_t *in,uint8_t *out,size_t length,bool enc)
{
    (void)htwofish_cbc_encrypt_ex(ctx,iv,in,out,length,enc);
}

int htwofish_cbc_encrypt_ex(const htwofish_context_t *ctx,const uint8_t *iv,const uint8_t *in,uint8_t *out,size_t length,bool enc)
{
    if((ctx==NULL) || (iv==NULL) || ((length%HTWOFISH_BLOCK_SIZE)!=0) || ((length>0) && ((in==NULL) || (out==NULL))))
    {
        return -1;
    }
    uint8_t chain[HTWOFISH_BLOCK_SIZE];
    memcpy(chain,iv,sizeof(chain));
    for(size_t off=0; off<length; off+=HTWOFISH_BLOCK_SIZE)
    {
        uint8_t block[HTWOFISH_BLOCK_SIZE];
        if(enc)
        {
            memcpy(block,in+off,sizeof(block));
            for(size_t i=0; i<sizeof(block); i++)
            {
                block[i]^=chain[i];
            }
            if(!htwofish_encrypt_block(ctx,block,out+off))
            {
                hsecure_zero(chain,sizeof(chain));
                hsecure_zero(block,sizeof(block));
                return -1;
            }
            memcpy(chain,out+off,sizeof(chain));
        }
        else
        {
            if(!htwofish_decrypt_block(ctx,in+off,block))
            {
                hsecure_zero(chain,sizeof(chain));
                hsecure_zero(block,sizeof(block));
                return -1;
            }
            for(size_t i=0; i<sizeof(block); i++)
            {
                block[i]^=chain[i];
            }
            memcpy(chain,in+off,sizeof(chain));
            memcpy(out+off,block,sizeof(block));
        }
        hsecure_zero(block,sizeof(block));
    }
    hsecure_zero(chain,sizeof(chain));
    return 0;
}

void htwofish_ctr_crypt(const uint8_t *in,uint8_t *out,size_t length,const htwofish_context_t *ctx,uint8_t *ivec)
{
    (void)htwofish_ctr_crypt_ex(in,out,length,ctx,ivec);
}

int htwofish_ctr_crypt_ex(const uint8_t *in,uint8_t *out,size_t length,const htwofish_context_t *ctx,uint8_t *ivec)
{
    if(in==NULL || out==NULL || ctx==NULL || ivec==NULL)
    {
        return -1;
    }
    return hblockmode_ctr(ctx,htwofish_blockmode_encrypt_block,HTWOFISH_BLOCK_SIZE,ivec,in,out,length)?0:-1;
}

void htwofish_cfb128_encrypt(const uint8_t *in,uint8_t *out,size_t length,const htwofish_context_t *ctx,uint8_t *ivec,size_t *num,bool enc)
{
    (void)htwofish_cfb128_encrypt_ex(in,out,length,ctx,ivec,num,enc);
}

int htwofish_cfb128_encrypt_ex(const uint8_t *in,uint8_t *out,size_t length,const htwofish_context_t *ctx,uint8_t *ivec,size_t *num,bool enc)
{
    if(in==NULL || out==NULL || ctx==NULL || ivec==NULL || num==NULL)
    {
        return -1;
    }
    return hblockmode_cfb128(ctx,htwofish_blockmode_encrypt_block,HTWOFISH_BLOCK_SIZE,ivec,num,in,out,length,enc)?0:-1;
}

void htwofish_ofb_encrypt(const uint8_t *in,uint8_t *out,size_t length,const htwofish_context_t *ctx,uint8_t *ivec,size_t *num)
{
    (void)htwofish_ofb_encrypt_ex(in,out,length,ctx,ivec,num);
}

int htwofish_ofb_encrypt_ex(const uint8_t *in,uint8_t *out,size_t length,const htwofish_context_t *ctx,uint8_t *ivec,size_t *num)
{
    if(in==NULL || out==NULL || ctx==NULL || ivec==NULL || num==NULL)
    {
        return -1;
    }
    return hblockmode_ofb(ctx,htwofish_blockmode_encrypt_block,HTWOFISH_BLOCK_SIZE,ivec,num,in,out,length)?0:-1;
}

#undef HTWOFISH_ROL32
#undef HTWOFISH_ROR32
#undef HTWOFISH_BYTE
#undef HTWOFISH_LOAD32L
#undef HTWOFISH_STORE32L
#undef HTWOFISH_MDS_POLY
#undef HTWOFISH_RS_POLY
