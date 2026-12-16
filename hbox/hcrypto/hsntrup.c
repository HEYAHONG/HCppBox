/***************************************************************
 * Name:      hsntrup.c
 * Purpose:   实现Streamlined NTRU Prime接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-16
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hsntrup.h"
#include "../hdefaults.h"
#include "hctrdrbg.h"
#include "hsecurezero.h"
#include "hsha.h"
#include <string.h>

#define HSNTRUP_MAX_P 857
#define HSNTRUP_MAX_SMALL_BYTES 215
#define HSNTRUP_MAX_CIPHERTEXT_BYTES 1184
#define HSNTRUP_HASH_BYTES 32
#define HSNTRUP_COINS_BYTES 48
#define HSNTRUP_ENCODING_STEPS 10
#define HSNTRUP_MAX_CONV (2*HSNTRUP_MAX_P-1)

typedef struct hsntrup_encoding_step
{
    uint16_t len;
    uint16_t m0;
    uint16_t m1;
    uint32_t m0_inv;
    uint32_t m1_inv;
    uint8_t m0_count;
    uint8_t m1_count;
} hsntrup_encoding_step_t;

static const hsntrup_encoding_step_t hsntrup_761_rq_steps[HSNTRUP_ENCODING_STEPS]=
{
    {761,4591,4591,935519u,935519u,2,0},
    {381,322,4591,13338408u,935519u,1,0},
    {191,406,4591,10578738u,935519u,1,0},
    {96,644,4591,6669204u,935519u,1,1},
    {48,1621,11550,2649579u,371859u,1,2},
    {24,10265,286,418409u,15017369u,2,1},
    {12,1608,11468,2671000u,374518u,1,2},
    {6,10101,282,425203u,15230381u,2,1},
    {3,1557,11127,2758489u,385996u,1,0},
    {2,9470,11127,453535u,385996u,2,4},
};

static const hsntrup_encoding_step_t hsntrup_761_rounded_steps[HSNTRUP_ENCODING_STEPS]=
{
    {761,1531,1531,2805335u,2805335u,1,0},
    {381,9157,1531,469037u,2805335u,2,0},
    {191,1280,1531,3355444u,2805335u,1,0},
    {96,6400,1531,671089u,2805335u,2,2},
    {48,625,150,6871948u,28633116u,1,1},
    {24,1526,367,2814527u,11702909u,1,1},
    {12,9097,2188,472131u,1962965u,2,2},
    {6,1263,304,3400608u,14128182u,1,1},
    {3,6232,1500,689180u,2863312u,2,0},
    {2,593,1500,7242778u,2863312u,1,3},
};

static const hsntrup_encoding_step_t hsntrup_857_rq_steps[HSNTRUP_ENCODING_STEPS]=
{
    {857,5167,5167,831231u,831231u,2,0},
    {429,408,5167,10526881u,831231u,1,0},
    {215,651,5167,6597493u,831231u,1,0},
    {108,1656,5167,2593580u,831231u,1,2},
    {54,10713,131,400912u,32786010u,2,1},
    {27,1752,5483,2451466u,783325u,1,0},
    {14,11991,5483,358183u,783325u,2,2},
    {7,2194,1004,1957597u,4277856u,2,0},
    {4,74,1004,58040099u,4277856u,0,1},
    {2,5476,291,784326u,14759338u,2,3},
};

static const hsntrup_encoding_step_t hsntrup_857_rounded_steps[HSNTRUP_ENCODING_STEPS]=
{
    {857,1723,1723,2492727u,2492727u,1,0},
    {429,11597,1723,370352u,2492727u,2,0},
    {215,2053,1723,2092045u,2492727u,2,0},
    {108,65,1723,66076420u,2492727u,0,1},
    {54,4225,438,1016561u,9805862u,2,1},
    {27,273,7229,15732481u,594131u,1,0},
    {14,292,7229,14708793u,594131u,1,1},
    {7,334,8246,12859184u,520855u,1,0},
    {4,436,8246,9850843u,520855u,1,1},
    {2,743,14044,5780576u,305823u,1,3},
};

typedef struct hsntrup_params
{
    unsigned int p;
    unsigned int q;
    unsigned int q12;
    unsigned int w;
    int inv3;
    uint32_t q_inv;
    size_t public_key_bytes;
    size_t secret_key_bytes;
    size_t ciphertext_bytes;
    size_t shared_secret_bytes;
    size_t small_bytes;
    size_t rounded_bytes;
    size_t keypair_coins_bytes;
    size_t encaps_coins_bytes;
    const hsntrup_encoding_step_t *rq_steps;
    const hsntrup_encoding_step_t *rounded_steps;
} hsntrup_params_t;

static const hsntrup_params_t hsntrup_params_table[]=
{
    {
        761,4591,2295,286,-1530,935519u,
        HSNTRUP_761_PUBLIC_KEY_BYTES,HSNTRUP_761_SECRET_KEY_BYTES,
        HSNTRUP_761_CIPHERTEXT_BYTES,HSNTRUP_761_SHARED_SECRET_BYTES,
        191,1007,HSNTRUP_761_KEYPAIR_COINS_BYTES,HSNTRUP_761_ENCAPS_COINS_BYTES,
        hsntrup_761_rq_steps,hsntrup_761_rounded_steps
    },
    {
        857,5167,2583,322,-1722,831231u,
        HSNTRUP_857_PUBLIC_KEY_BYTES,HSNTRUP_857_SECRET_KEY_BYTES,
        HSNTRUP_857_CIPHERTEXT_BYTES,HSNTRUP_857_SHARED_SECRET_BYTES,
        215,1152,HSNTRUP_857_KEYPAIR_COINS_BYTES,HSNTRUP_857_ENCAPS_COINS_BYTES,
        hsntrup_857_rq_steps,hsntrup_857_rounded_steps
    },
};

typedef struct hsntrup_rng
{
    bool derand;
    hctr_drbg_context_t drbg;
} hsntrup_rng_t;

static const hsntrup_params_t *hsntrup_params_get(hsntrup_algorithm_t algorithm)
{
    if((size_t)algorithm>=(sizeof(hsntrup_params_table)/sizeof(hsntrup_params_table[0])))
    {
        return NULL;
    }
    return &hsntrup_params_table[algorithm];
}

static uint32_t hsntrup_load_le32(const uint8_t *input)
{
    return (uint32_t)input[0]|((uint32_t)input[1]<<8)|((uint32_t)input[2]<<16)|((uint32_t)input[3]<<24);
}

static bool hsntrup_rng_init_derand(hsntrup_rng_t *rng,const uint8_t *coins)
{
    hsecure_zero(rng,sizeof(*rng));
    if(hctr_drbg_instantiate(&rng->drbg,256,false,coins,HSNTRUP_COINS_BYTES,NULL,0,NULL,0)!=0)
    {
        hsecure_zero(rng,sizeof(*rng));
        return false;
    }
    rng->derand=true;
    return true;
}

static bool hsntrup_rng_bytes(hsntrup_rng_t *rng,uint8_t *output,size_t output_length)
{
    if(rng->derand)
    {
        return hctr_drbg_generate(&rng->drbg,output,output_length,NULL,0)==0;
    }
    return hgetrandom(output,output_length,0)==(hgetrandom_ssize_t)output_length;
}

static bool hsntrup_rng_u32(hsntrup_rng_t *rng,uint32_t *output,size_t count)
{
    if(rng->derand)
    {
        for(size_t i=0; i<count; i++)
        {
            uint8_t block[4];
            if(!hsntrup_rng_bytes(rng,block,sizeof(block)))
            {
                return false;
            }
            output[i]=hsntrup_load_le32(block);
        }
        return true;
    }
    else
    {
        uint8_t buffer[256];
        size_t done=0;
        while(done<count)
        {
            size_t chunk=count-done;
            if(chunk>sizeof(buffer)/4)
            {
                chunk=sizeof(buffer)/4;
            }
            if(!hsntrup_rng_bytes(rng,buffer,chunk*4))
            {
                return false;
            }
            for(size_t i=0; i<chunk; i++)
            {
                output[done+i]=hsntrup_load_le32(buffer+4*i);
            }
            done+=chunk;
        }
        return true;
    }
}

static uint16_t hsntrup_mod_q_u(const hsntrup_params_t *params,uint32_t value)
{
    uint32_t qest=(uint32_t)(((uint64_t)params->q_inv*value)>>32);
    uint32_t r=value-qest*(uint32_t)params->q;
    r+=(r>>16)&(uint32_t)params->q;
    return (uint16_t)r;
}

static int16_t hsntrup_mod_q(const hsntrup_params_t *params,int32_t x)
{
    uint32_t bias=2u*(uint32_t)params->q*(uint32_t)params->q+(uint32_t)params->q12;
    uint32_t r=hsntrup_mod_q_u(params,(uint32_t)x+bias);
    return (int16_t)((int32_t)r-(int32_t)params->q12);
}

static int8_t hsntrup_mod_3(const hsntrup_params_t *params,int32_t x)
{
    uint16_t ux=(uint16_t)((uint32_t)x+1u+(uint32_t)params->q12);
    uint16_t a=(uint16_t)(((uint32_t)21846u*(uint32_t)ux)>>16);
    uint16_t r=(uint16_t)(ux-3u*(uint32_t)a);
    r=(uint16_t)(r+(r>>14));
    return (int8_t)((int16_t)r-1);
}

#define HSNTRUP_UINT32_MINMAX(a,b) \
do { \
    uint64_t d=(uint64_t)(b)-(uint64_t)(a); \
    uint32_t masked_d=(uint32_t)((d>>32)&d); \
    (a)+=masked_d; \
    (b)-=masked_d; \
} while(0)

static void hsntrup_sort_u32(uint32_t *x,size_t n)
{
    size_t top,p,q,r,i,j;

    if(n<2)
    {
        return;
    }
    top=1;
    while(top<n-top)
    {
        top+=top;
    }
    for(p=top; p>=1; p>>=1)
    {
        i=0;
        while(i+2*p<=n)
        {
            for(j=i; j<i+p; j++)
            {
                HSNTRUP_UINT32_MINMAX(x[j],x[j+p]);
            }
            i+=2*p;
        }
        for(j=i; j<n-p; j++)
        {
            HSNTRUP_UINT32_MINMAX(x[j],x[j+p]);
        }
        i=0;
        j=0;
        for(q=top; q>p; q>>=1)
        {
            if(j!=i)
            {
                for(;;)
                {
                    if(j==n-q)
                    {
                        goto done;
                    }
                    uint32_t a=x[j+p];
                    for(r=q; r>p; r>>=1)
                    {
                        HSNTRUP_UINT32_MINMAX(a,x[j+r]);
                    }
                    x[j+p]=a;
                    j++;
                    if(j==i+p)
                    {
                        i+=2*p;
                        break;
                    }
                }
            }
            while(i+p<=n-q)
            {
                for(j=i; j<i+p; j++)
                {
                    uint32_t a=x[j+p];
                    for(r=q; r>p; r>>=1)
                    {
                        HSNTRUP_UINT32_MINMAX(a,x[j+r]);
                    }
                    x[j+p]=a;
                }
                i+=2*p;
            }
            j=i;
            while(j<n-q)
            {
                uint32_t a=x[j+p];
                for(r=q; r>p; r>>=1)
                {
                    HSNTRUP_UINT32_MINMAX(a,x[j+r]);
                }
                x[j+p]=a;
                j++;
            }
done:       ;
        }
    }
}

#undef HSNTRUP_UINT32_MINMAX

static int hsntrup_highbit_mask16(uint16_t x)
{
    return -(int)(x>>15);
}

static int hsntrup_nonzero_mask16(uint16_t x)
{
    return hsntrup_highbit_mask16((uint16_t)(x|(uint16_t)(0u-x)));
}

static uint32_t hsntrup_divmod16(uint16_t *remainder,uint32_t value,uint16_t divisor,uint32_t divisor_inv)
{
    uint32_t q=(uint32_t)(((uint64_t)divisor_inv*value)>>32);
    uint32_t p=q*(uint32_t)divisor;
    uint32_t r=value-p;
    uint32_t mask=-(r>>31);
    *remainder=(uint16_t)(r+(mask&(uint32_t)divisor));
    return q+mask;
}

static uint16_t hsntrup_mod16(uint32_t value,uint16_t divisor,uint32_t divisor_inv)
{
    uint32_t q=(uint32_t)(((uint64_t)divisor_inv*value)>>32);
    uint32_t p=q*(uint32_t)divisor;
    uint32_t r=value-p;
    r+=(r>>16)&(uint32_t)divisor;
    return (uint16_t)r;
}

static void hsntrup_encode_poly(const hsntrup_encoding_step_t *step,uint8_t *output,uint16_t *R)
{
    for(;;step++)
    {
        size_t len=step->len;
        size_t i=0;
        uint32_t r=0;

        for(i=0; i<len-2; i+=2)
        {
            unsigned int j=0;
            r=(uint32_t)R[i]+(uint32_t)R[i+1]*(uint32_t)step->m0;
            for(j=0; j<step->m0_count; j++,r>>=8)
            {
                *output++=(uint8_t)r;
            }
            R[i/2]=(uint16_t)r;
        }

        r=R[i];
        if(i==len-2)
        {
            unsigned int j=0;
            r+=(uint32_t)R[i+1]*(uint32_t)step->m0;
            for(j=0; j<step->m1_count; j++,r>>=8)
            {
                *output++=(uint8_t)r;
            }
            if(i==0)
            {
                break;
            }
        }
        R[i/2]=(uint16_t)r;
    }
}

static void hsntrup_decode_poly(const hsntrup_encoding_step_t *step,uint16_t *R,const uint8_t *S)
{
    unsigned int n=HSNTRUP_ENCODING_STEPS;
    step+=--n;
    {
        uint32_t r=0;
        for(unsigned int j=0; j<step->m1_count; j++)
        {
            r=(r<<8)|*--S;
        }
        r=hsntrup_divmod16(&R[0],r,step->m0,step->m0_inv);
        R[1]=hsntrup_mod16(r,step->m1,step->m1_inv);
    }
    while(n-- >0)
    {
        size_t i=0;
        step--;
        i=step->len;
        if(i&1)
        {
            i--;
            R[i]=R[i/2];
        }
        else
        {
            uint32_t r=0;
            i-=2;
            r=R[i/2];
            for(unsigned int j=0; j<step->m1_count; j++)
            {
                r=(r<<8)|*--S;
            }
            r=hsntrup_divmod16(&R[i],r,step->m0,step->m0_inv);
            R[i+1]=hsntrup_mod16(r,step->m1,step->m1_inv);
        }
        while(i>0)
        {
            uint32_t r=0;
            i-=2;
            r=R[i/2];
            for(unsigned int j=0; j<step->m0_count; j++)
            {
                r=(r<<8)|*--S;
            }
            r=hsntrup_divmod16(&R[i],r,step->m0,step->m0_inv);
            R[i+1]=hsntrup_mod16(r,step->m0,step->m0_inv);
        }
    }
}

static void hsntrup_r3_mult(const hsntrup_params_t *params,int8_t *h,const int8_t *f,const int8_t *g)
{
    int16_t fg[HSNTRUP_MAX_CONV];
    size_t p=params->p;

    for(size_t i=0; i<p; i++)
    {
        int16_t result=0;
        for(size_t j=0; j<=i; j++)
        {
            result=(int16_t)(result+f[j]*(int16_t)g[i-j]);
        }
        fg[i]=result;
    }
    for(size_t i=p; i<p+p-1; i++)
    {
        int16_t result=0;
        for(size_t j=i-p+1; j<p; j++)
        {
            result=(int16_t)(result+f[j]*(int16_t)g[i-j]);
        }
        fg[i]=result;
    }
    for(size_t i=p+p-2; i>=p; i--)
    {
        fg[i-p]=(int16_t)(fg[i-p]+fg[i]);
        fg[i-p+1]=(int16_t)(fg[i-p+1]+fg[i]);
    }
    for(size_t i=0; i<p; i++)
    {
        h[i]=hsntrup_mod_3(params,fg[i]);
    }
    hsecure_zero(fg,sizeof(fg));
}

static void hsntrup_r3_from_rq(const hsntrup_params_t *params,int8_t *output,const int16_t *input)
{
    for(size_t i=0; i<params->p; i++)
    {
        output[i]=hsntrup_mod_3(params,input[i]);
    }
}

static void hsntrup_rq_mult_small(const hsntrup_params_t *params,int16_t *h,const int16_t *f,const int8_t *g)
{
    int32_t fg[HSNTRUP_MAX_CONV];
    size_t p=params->p;

    for(size_t i=0; i<p; i++)
    {
        int32_t result=0;
        for(size_t j=0; j<=i; j++)
        {
            result+=f[j]*(int32_t)g[i-j];
        }
        fg[i]=result;
    }
    for(size_t i=p; i<p+p-1; i++)
    {
        int32_t result=0;
        for(size_t j=i-p+1; j<p; j++)
        {
            result+=f[j]*(int32_t)g[i-j];
        }
        fg[i]=result;
    }
    for(size_t i=p+p-2; i>=p; i--)
    {
        fg[i-p]+=fg[i];
        fg[i-p+1]+=fg[i];
    }
    for(size_t i=0; i<p; i++)
    {
        h[i]=hsntrup_mod_q(params,fg[i]);
    }
    hsecure_zero(fg,sizeof(fg));
}

static bool hsntrup_r3_recip(const hsntrup_params_t *params,int8_t *output,const int8_t *input)
{
    int8_t f[HSNTRUP_MAX_P+1];
    int8_t g[HSNTRUP_MAX_P+1];
    int8_t v[HSNTRUP_MAX_P+1];
    int8_t r[HSNTRUP_MAX_P+1];
    size_t p=params->p;
    int delta=1;

    memset(v,0,sizeof(v));
    memset(r,0,sizeof(r));
    memset(f,0,sizeof(f));
    memset(g,0,sizeof(g));
    r[0]=1;
    f[0]=1;
    f[p-1]=-1;
    f[p]=-1;
    for(size_t i=0; i<p; i++)
    {
        g[p-1-i]=input[i];
    }
    g[p]=0;

    for(size_t loop=0; loop<2*p-1; loop++)
    {
        for(size_t i=p; i>0; --i)
        {
            v[i]=v[i-1];
        }
        v[0]=0;

        g[0]=hsntrup_mod_3(params,g[0]);
        f[0]=hsntrup_mod_3(params,f[0]);
        if(loop && !(loop&7))
        {
            r[0]=hsntrup_mod_3(params,r[0]);
            for(size_t i=1; i<p+1; ++i)
            {
                g[i]=hsntrup_mod_3(params,g[i]);
                f[i]=hsntrup_mod_3(params,f[i]);
                v[i]=hsntrup_mod_3(params,v[i]);
                r[i]=hsntrup_mod_3(params,r[i]);
            }
        }
        int sign=-(int)g[0]*(int)f[0];
        int swap=hsntrup_highbit_mask16((uint16_t)(-delta)) & hsntrup_nonzero_mask16((uint16_t)(int16_t)g[0]);
        delta^=swap&(delta^-delta);
        delta+=1;
        for(size_t i=0; i<p+1; i++)
        {
            int t=swap&(f[i]^g[i]);
            f[i]^=t;
            g[i]^=t;
            t=swap&(v[i]^r[i]);
            v[i]^=t;
            r[i]^=t;
        }
        for(size_t i=0; i<p; i++)
        {
            g[i]=(int8_t)(g[i+1]+sign*f[i+1]);
        }
        g[p]=0;
        for(size_t i=0; i<p+1; i++)
        {
            r[i]=(int8_t)(r[i]+sign*v[i]);
        }
    }

    int sign=hsntrup_mod_3(params,f[0]);
    for(size_t i=0; i<p; i++)
    {
        output[i]=hsntrup_mod_3(params,sign*v[p-1-i]);
    }
    bool ok=(delta==0);
    hsecure_zero(f,sizeof(f));
    hsecure_zero(g,sizeof(g));
    hsecure_zero(v,sizeof(v));
    hsecure_zero(r,sizeof(r));
    return ok;
}

static int16_t hsntrup_fq_recip(const hsntrup_params_t *params,int16_t a)
{
    uint32_t negative_mask=0u-(uint32_t)((uint16_t)a>>15);
    uint32_t base=(uint32_t)((int32_t)a+(int32_t)(negative_mask&(uint32_t)params->q));
    uint32_t result=1;
    uint32_t exponent=params->q-2;

    while(exponent>0)
    {
        if(exponent&1u)
        {
            result=hsntrup_mod_q_u(params,result*base);
        }
        exponent>>=1;
        if(exponent>0)
        {
            base=hsntrup_mod_q_u(params,base*base);
        }
    }
    uint32_t subtract_mask=0u-(((uint32_t)params->q12-result)>>31);
    return (int16_t)((int32_t)(result-(subtract_mask&(uint32_t)params->q)));
}

static bool hsntrup_rq_recip3(const hsntrup_params_t *params,int16_t *output,const int8_t *input)
{
    int16_t f[HSNTRUP_MAX_P+1];
    int16_t g[HSNTRUP_MAX_P+1];
    int16_t v[HSNTRUP_MAX_P+1];
    int16_t r[HSNTRUP_MAX_P+1];
    size_t p=params->p;
    int delta=1;

    memset(v,0,sizeof(v));
    memset(r,0,sizeof(r));
    memset(f,0,sizeof(f));
    memset(g,0,sizeof(g));
    r[0]=(int16_t)params->inv3;
    f[0]=1;
    f[p-1]=-1;
    f[p]=-1;
    for(size_t i=0; i<p; i++)
    {
        g[p-1-i]=input[i];
    }
    g[p]=0;

    for(size_t loop=0; loop<2*p-1; loop++)
    {
        for(size_t i=p; i>0; --i)
        {
            v[i]=v[i-1];
        }
        v[0]=0;

        int swap=hsntrup_highbit_mask16((uint16_t)(-delta)) & hsntrup_nonzero_mask16((uint16_t)(int16_t)g[0]);
        delta^=swap&(delta^-delta);
        delta+=1;
        for(size_t i=0; i<p+1; i++)
        {
            int t=swap&(f[i]^g[i]);
            f[i]=(int16_t)(f[i]^t);
            g[i]=(int16_t)(g[i]^t);
            t=swap&(v[i]^r[i]);
            v[i]=(int16_t)(v[i]^t);
            r[i]=(int16_t)(r[i]^t);
        }

        int32_t f0=f[0];
        int32_t g0=g[0];
        for(size_t i=0; i<p; i++)
        {
            g[i]=hsntrup_mod_q(params,f0*(int32_t)g[i+1]-g0*(int32_t)f[i+1]);
        }
        g[p]=0;
        for(size_t i=0; i<p+1; i++)
        {
            r[i]=hsntrup_mod_q(params,f0*(int32_t)r[i]-g0*(int32_t)v[i]);
        }
    }

    int16_t scale=hsntrup_fq_recip(params,f[0]);
    for(size_t i=0; i<p; i++)
    {
        output[i]=hsntrup_mod_q(params,(int32_t)scale*(int32_t)v[p-1-i]);
    }
    bool ok=(delta==0);
    hsecure_zero(f,sizeof(f));
    hsecure_zero(g,sizeof(g));
    hsecure_zero(v,sizeof(v));
    hsecure_zero(r,sizeof(r));
    return ok;
}

static uint16_t hsntrup_div_3(uint16_t x)
{
    uint16_t q=(uint16_t)(((uint32_t)21846u*(uint32_t)x)>>16);
    uint16_t r=(uint16_t)(x-3u*(uint32_t)q);
    return (uint16_t)(q-(r>>15));
}

static void hsntrup_small_encode(const hsntrup_params_t *params,uint8_t *output,const int8_t *f)
{
    size_t p=params->p;
    size_t i=0;
    for(i=0; i<p/4; i++)
    {
        uint8_t x=(uint8_t)(f[4*i]+1);
        x=(uint8_t)(x+((f[4*i+1]+1)<<2));
        x=(uint8_t)(x+((f[4*i+2]+1)<<4));
        x=(uint8_t)(x+((f[4*i+3]+1)<<6));
        *output++=x;
    }
    *output=(uint8_t)(f[p-1]+1);
}

static void hsntrup_small_decode(const hsntrup_params_t *params,int8_t *f,const uint8_t *input)
{
    size_t p=params->p;
    for(size_t i=0; i<p/4; i++)
    {
        uint8_t x=*input++;
        uint8_t invalid=(uint8_t)(x&(x>>1)&0x55u);
        x=(uint8_t)(x&(uint8_t)~(uint8_t)(invalid*3u));
        f[4*i]=(int8_t)((int8_t)(x&3u)-1);
        x>>=2;
        f[4*i+1]=(int8_t)((int8_t)(x&3u)-1);
        x>>=2;
        f[4*i+2]=(int8_t)((int8_t)(x&3u)-1);
        x>>=2;
        f[4*i+3]=(int8_t)((int8_t)(x&3u)-1);
    }
    {
        uint8_t x=*input;
        uint8_t valid=(uint8_t)(((x&(x>>1)&1u)^1u));
        f[p-1]=(int8_t)((int8_t)(x&(uint8_t)(3u*valid))-1);
    }
}

static void hsntrup_rq_encode(const hsntrup_params_t *params,uint8_t *output,const int16_t *r)
{
    uint16_t R[HSNTRUP_MAX_P];
    size_t p=params->p;
    for(size_t i=0; i<p; i++)
    {
        R[i]=(uint16_t)(r[i]+(int16_t)params->q12);
    }
    hsntrup_encode_poly(params->rq_steps,output,R);
    hsecure_zero(R,sizeof(R));
}

static void hsntrup_rq_decode(const hsntrup_params_t *params,int16_t *r,const uint8_t *input)
{
    uint16_t R[HSNTRUP_MAX_P];
    size_t p=params->p;
    hsntrup_decode_poly(params->rq_steps,R,input+params->public_key_bytes);
    for(size_t i=0; i<p; i++)
    {
        r[i]=(int16_t)((int32_t)R[i]-(int32_t)params->q12);
    }
    hsecure_zero(R,sizeof(R));
}

static void hsntrup_rounded_encode(const hsntrup_params_t *params,uint8_t *output,const int16_t *r)
{
    uint16_t R[HSNTRUP_MAX_P];
    size_t p=params->p;
    for(size_t i=0; i<p; i++)
    {
        uint16_t value=(uint16_t)((int32_t)r[i]+(int32_t)params->q12+1);
        R[i]=hsntrup_div_3(value);
    }
    hsntrup_encode_poly(params->rounded_steps,output,R);
    hsecure_zero(R,sizeof(R));
}

static void hsntrup_rounded_decode(const hsntrup_params_t *params,int16_t *r,const uint8_t *input)
{
    uint16_t R[HSNTRUP_MAX_P];
    size_t p=params->p;
    hsntrup_decode_poly(params->rounded_steps,R,input+params->rounded_bytes);
    for(size_t i=0; i<p; i++)
    {
        r[i]=(int16_t)((int32_t)((int32_t)R[i]*3)-(int32_t)params->q12);
    }
    hsecure_zero(R,sizeof(R));
}

static bool hsntrup_hash_start(hsha2_sha512_context_t *ctx,uint8_t prefix)
{
    if(hsha2_sha512_starts(ctx)!=0)
    {
        return false;
    }
    return hsha2_sha512_update(ctx,&prefix,1)==0;
}

static bool hsntrup_hash_finish(hsha2_sha512_context_t *ctx,uint8_t *output)
{
    hsha2_sha512_t digest;
    if(hsha2_sha512_finish(ctx,digest)!=0)
    {
        hsecure_zero(digest,sizeof(digest));
        return false;
    }
    memcpy(output,digest,HSNTRUP_HASH_BYTES);
    hsecure_zero(digest,sizeof(digest));
    return true;
}

static bool hsntrup_hash_prefix(uint8_t *output,uint8_t prefix,const uint8_t *input,size_t input_length)
{
    hsha2_sha512_context_t ctx;
    bool ok=hsntrup_hash_start(&ctx,prefix);
    if(ok && input_length>0)
    {
        ok=(hsha2_sha512_update(&ctx,input,input_length)==0);
    }
    if(ok)
    {
        ok=hsntrup_hash_finish(&ctx,output);
    }
    hsecure_zero(&ctx,sizeof(ctx));
    return ok;
}

static bool hsntrup_hash_confirm(const hsntrup_params_t *params,uint8_t *output,const uint8_t *r_enc,const uint8_t *cache)
{
    uint8_t x[HSNTRUP_HASH_BYTES];
    hsha2_sha512_context_t ctx;
    bool ok=hsntrup_hash_prefix(x,3,r_enc,params->small_bytes);
    if(ok)
    {
        ok=hsntrup_hash_start(&ctx,2);
    }
    if(ok)
    {
        ok=(hsha2_sha512_update(&ctx,x,sizeof(x))==0);
    }
    if(ok)
    {
        ok=(hsha2_sha512_update(&ctx,cache,HSNTRUP_HASH_BYTES)==0);
    }
    if(ok)
    {
        ok=hsntrup_hash_finish(&ctx,output);
    }
    hsecure_zero(x,sizeof(x));
    hsecure_zero(&ctx,sizeof(ctx));
    return ok;
}

static bool hsntrup_hash_session(const hsntrup_params_t *params,uint8_t *output,uint8_t prefix,const uint8_t *y,const uint8_t *z)
{
    uint8_t x[HSNTRUP_HASH_BYTES];
    hsha2_sha512_context_t ctx;
    bool ok=hsntrup_hash_prefix(x,3,y,params->small_bytes);
    if(ok)
    {
        ok=hsntrup_hash_start(&ctx,prefix);
    }
    if(ok)
    {
        ok=(hsha2_sha512_update(&ctx,x,sizeof(x))==0);
    }
    if(ok)
    {
        ok=(hsha2_sha512_update(&ctx,z,params->ciphertext_bytes)==0);
    }
    if(ok)
    {
        ok=hsntrup_hash_finish(&ctx,output);
    }
    hsecure_zero(x,sizeof(x));
    hsecure_zero(&ctx,sizeof(ctx));
    return ok;
}

static bool hsntrup_short_random(const hsntrup_params_t *params,hsntrup_rng_t *rng,int8_t *output)
{
    uint32_t L[HSNTRUP_MAX_P];
    size_t p=params->p;
    size_t w=params->w;
    if(!hsntrup_rng_u32(rng,L,p))
    {
        hsecure_zero(L,sizeof(L));
        return false;
    }
    for(size_t i=0; i<w; i++)
    {
        L[i]&=~(uint32_t)1;
    }
    for(size_t i=w; i<p; i++)
    {
        L[i]=(L[i]&~(uint32_t)3)|1u;
    }
    hsntrup_sort_u32(L,p);
    for(size_t i=0; i<p; i++)
    {
        output[i]=(int8_t)((int8_t)(L[i]&3u)-1);
    }
    hsecure_zero(L,sizeof(L));
    return true;
}

static bool hsntrup_small_random(const hsntrup_params_t *params,hsntrup_rng_t *rng,int8_t *output)
{
    uint32_t L[HSNTRUP_MAX_P];
    size_t p=params->p;
    if(!hsntrup_rng_u32(rng,L,p))
    {
        hsecure_zero(L,sizeof(L));
        return false;
    }
    for(size_t i=0; i<p; i++)
    {
        output[i]=(int8_t)((((L[i]&0x3fffffffu)*3u)>>30)-1u);
    }
    hsecure_zero(L,sizeof(L));
    return true;
}

static bool hsntrup_keypair_internal(const hsntrup_params_t *params,uint8_t *public_key,uint8_t *secret_key,hsntrup_rng_t *rng)
{
    int16_t h[HSNTRUP_MAX_P];
    int8_t f[HSNTRUP_MAX_P];
    int8_t g[HSNTRUP_MAX_P];
    int8_t ginv[HSNTRUP_MAX_P];
    int16_t finv[HSNTRUP_MAX_P];
    bool ok=false;

    for(;;)
    {
        if(!hsntrup_small_random(params,rng,g))
        {
            goto cleanup;
        }
        if(hsntrup_r3_recip(params,ginv,g))
        {
            break;
        }
    }
    if(!hsntrup_short_random(params,rng,f))
    {
        goto cleanup;
    }
    if(!hsntrup_rq_recip3(params,finv,f))
    {
        goto cleanup;
    }
    hsntrup_rq_mult_small(params,h,finv,g);
    hsntrup_rq_encode(params,public_key,h);
    {
        uint8_t *sk=secret_key;
        hsntrup_small_encode(params,sk,f);
        sk+=params->small_bytes;
        hsntrup_small_encode(params,sk,ginv);
        sk+=params->small_bytes;
        memcpy(sk,public_key,params->public_key_bytes);
        sk+=params->public_key_bytes;
        if(!hsntrup_rng_bytes(rng,sk,params->small_bytes))
        {
            goto cleanup;
        }
        sk+=params->small_bytes;
        if(!hsntrup_hash_prefix(sk,4,public_key,params->public_key_bytes))
        {
            goto cleanup;
        }
    }
    ok=true;
cleanup:
    hsecure_zero(h,sizeof(h));
    hsecure_zero(f,sizeof(f));
    hsecure_zero(g,sizeof(g));
    hsecure_zero(ginv,sizeof(ginv));
    hsecure_zero(finv,sizeof(finv));
    return ok;
}

static bool hsntrup_hide(const hsntrup_params_t *params,const uint8_t *public_key,const uint8_t *cache,uint8_t *ciphertext,uint8_t *r_enc,const int8_t *r)
{
    int16_t h[HSNTRUP_MAX_P];
    int16_t t[HSNTRUP_MAX_P];
    bool ok=false;

    hsntrup_small_encode(params,r_enc,r);
    hsntrup_rq_decode(params,h,public_key);
    hsntrup_rq_mult_small(params,t,h,r);
    hsntrup_rounded_encode(params,ciphertext,t);
    ok=hsntrup_hash_confirm(params,ciphertext+params->rounded_bytes,r_enc,cache);
    hsecure_zero(h,sizeof(h));
    hsecure_zero(t,sizeof(t));
    return ok;
}

static bool hsntrup_zdecrypt(const hsntrup_params_t *params,int8_t *r,const uint8_t *ciphertext,const uint8_t *secret_key)
{
    int8_t f[HSNTRUP_MAX_P];
    int8_t ginv[HSNTRUP_MAX_P];
    int8_t e[HSNTRUP_MAX_P];
    int16_t cq[HSNTRUP_MAX_P];
    size_t p=params->p;
    uint16_t weight_diff=(uint16_t)params->w;

    hsntrup_small_decode(params,f,secret_key);
    hsntrup_small_decode(params,ginv,secret_key+params->small_bytes);
    hsntrup_rounded_decode(params,cq,ciphertext);
    for(size_t i=0; i<p; i++)
    {
        f[i]=(int8_t)(f[i]*3);
    }
    hsntrup_rq_mult_small(params,cq,cq,f);
    hsntrup_r3_from_rq(params,e,cq);
    hsntrup_r3_mult(params,r,e,ginv);

    for(size_t i=0; i<p; i++)
    {
        weight_diff=(uint16_t)(weight_diff-(uint16_t)(r[i]&1));
    }
    {
        uint16_t nonzero=(uint16_t)(weight_diff|(uint16_t)(0u-weight_diff));
        uint16_t valid=(uint16_t)((nonzero>>15)-1u);
        int8_t keep=(int8_t)valid;
        int8_t fill=(int8_t)(~valid);
        for(size_t i=0; i<p; i++)
        {
            int8_t value=(int8_t)(r[i]&keep);
            if(i<params->w)
            {
                value=(int8_t)(value|(1&fill));
            }
            r[i]=value;
        }
    }
    hsecure_zero(f,sizeof(f));
    hsecure_zero(ginv,sizeof(ginv));
    hsecure_zero(e,sizeof(e));
    hsecure_zero(cq,sizeof(cq));
    return true;
}

static bool hsntrup_encaps_internal(const hsntrup_params_t *params,uint8_t *ciphertext,uint8_t *shared_secret,const uint8_t *public_key,hsntrup_rng_t *rng)
{
    int8_t r[HSNTRUP_MAX_P];
    uint8_t r_enc[HSNTRUP_MAX_SMALL_BYTES];
    uint8_t cache[HSNTRUP_HASH_BYTES];
    bool ok=false;

    if(!hsntrup_hash_prefix(cache,4,public_key,params->public_key_bytes))
    {
        goto cleanup;
    }
    if(!hsntrup_short_random(params,rng,r))
    {
        goto cleanup;
    }
    if(!hsntrup_hide(params,public_key,cache,ciphertext,r_enc,r))
    {
        goto cleanup;
    }
    if(!hsntrup_hash_session(params,shared_secret,1,r_enc,ciphertext))
    {
        goto cleanup;
    }
    ok=true;
cleanup:
    hsecure_zero(r,sizeof(r));
    hsecure_zero(r_enc,sizeof(r_enc));
    hsecure_zero(cache,sizeof(cache));
    return ok;
}

static bool hsntrup_decaps_internal(const hsntrup_params_t *params,uint8_t *shared_secret,const uint8_t *ciphertext,const uint8_t *secret_key)
{
    const uint8_t *public_key=secret_key+2*params->small_bytes;
    const uint8_t *rho=public_key+params->public_key_bytes;
    const uint8_t *cache=rho+params->small_bytes;
    int8_t r[HSNTRUP_MAX_P];
    uint8_t r_enc[HSNTRUP_MAX_SMALL_BYTES];
    uint8_t cnew[HSNTRUP_MAX_CIPHERTEXT_BYTES];
    bool ok=false;

    if(!hsntrup_zdecrypt(params,r,ciphertext,secret_key))
    {
        goto cleanup;
    }
    if(!hsntrup_hide(params,public_key,cache,cnew,r_enc,r))
    {
        goto cleanup;
    }
    {
        uint32_t diff=0;
        for(size_t i=0; i<params->ciphertext_bytes; i++)
        {
            diff|=ciphertext[i]^cnew[i];
        }
        uint32_t nonzero=diff|(0u-diff);
        uint8_t mask=(uint8_t)(0u-(nonzero>>31));
        for(size_t i=0; i<params->small_bytes; i++)
        {
            r_enc[i]=(uint8_t)(r_enc[i]^((uint8_t)(mask&(uint8_t)(r_enc[i]^rho[i]))));
        }
        if(!hsntrup_hash_session(params,shared_secret,(uint8_t)(1u-(nonzero>>31)),r_enc,ciphertext))
        {
            goto cleanup;
        }
    }
    ok=true;
cleanup:
    hsecure_zero(r,sizeof(r));
    hsecure_zero(r_enc,sizeof(r_enc));
    hsecure_zero(cnew,sizeof(cnew));
    return ok;
}

size_t hsntrup_public_key_size(hsntrup_algorithm_t algorithm)
{
    const hsntrup_params_t *params=hsntrup_params_get(algorithm);
    return (params==NULL)?0:params->public_key_bytes;
}

size_t hsntrup_secret_key_size(hsntrup_algorithm_t algorithm)
{
    const hsntrup_params_t *params=hsntrup_params_get(algorithm);
    return (params==NULL)?0:params->secret_key_bytes;
}

size_t hsntrup_ciphertext_size(hsntrup_algorithm_t algorithm)
{
    const hsntrup_params_t *params=hsntrup_params_get(algorithm);
    return (params==NULL)?0:params->ciphertext_bytes;
}

size_t hsntrup_shared_secret_size(hsntrup_algorithm_t algorithm)
{
    const hsntrup_params_t *params=hsntrup_params_get(algorithm);
    return (params==NULL)?0:params->shared_secret_bytes;
}

size_t hsntrup_keypair_coins_size(hsntrup_algorithm_t algorithm)
{
    const hsntrup_params_t *params=hsntrup_params_get(algorithm);
    return (params==NULL)?0:params->keypair_coins_bytes;
}

size_t hsntrup_encaps_coins_size(hsntrup_algorithm_t algorithm)
{
    const hsntrup_params_t *params=hsntrup_params_get(algorithm);
    return (params==NULL)?0:params->encaps_coins_bytes;
}

bool hsntrup_keypair(hsntrup_algorithm_t algorithm,uint8_t *public_key,uint8_t *secret_key)
{
    const hsntrup_params_t *params=hsntrup_params_get(algorithm);
    if(params==NULL)
    {
        return false;
    }
    if((public_key==NULL) || (secret_key==NULL))
    {
        if(public_key!=NULL)
        {
            hsecure_zero(public_key,params->public_key_bytes);
        }
        if(secret_key!=NULL)
        {
            hsecure_zero(secret_key,params->secret_key_bytes);
        }
        return false;
    }
    hsntrup_rng_t rng;
    hsecure_zero(&rng,sizeof(rng));
    bool ok=hsntrup_keypair_internal(params,public_key,secret_key,&rng);
    hsecure_zero(&rng,sizeof(rng));
    if(!ok)
    {
        hsecure_zero(public_key,params->public_key_bytes);
        hsecure_zero(secret_key,params->secret_key_bytes);
    }
    return ok;
}

bool hsntrup_keypair_derand(hsntrup_algorithm_t algorithm,uint8_t *public_key,uint8_t *secret_key,const uint8_t *coins)
{
    const hsntrup_params_t *params=hsntrup_params_get(algorithm);
    if(params==NULL)
    {
        return false;
    }
    if((public_key==NULL) || (secret_key==NULL))
    {
        if(public_key!=NULL)
        {
            hsecure_zero(public_key,params->public_key_bytes);
        }
        if(secret_key!=NULL)
        {
            hsecure_zero(secret_key,params->secret_key_bytes);
        }
        return false;
    }
    if(coins==NULL)
    {
        hsecure_zero(public_key,params->public_key_bytes);
        hsecure_zero(secret_key,params->secret_key_bytes);
        return false;
    }
    hsntrup_rng_t rng;
    bool ok=hsntrup_rng_init_derand(&rng,coins);
    if(ok)
    {
        ok=hsntrup_keypair_internal(params,public_key,secret_key,&rng);
    }
    hsecure_zero(&rng,sizeof(rng));
    if(!ok)
    {
        hsecure_zero(public_key,params->public_key_bytes);
        hsecure_zero(secret_key,params->secret_key_bytes);
    }
    return ok;
}

bool hsntrup_encaps(hsntrup_algorithm_t algorithm,uint8_t *ciphertext,uint8_t *shared_secret,const uint8_t *public_key)
{
    const hsntrup_params_t *params=hsntrup_params_get(algorithm);
    if(params==NULL)
    {
        return false;
    }
    if((ciphertext==NULL) || (shared_secret==NULL))
    {
        if(ciphertext!=NULL)
        {
            hsecure_zero(ciphertext,params->ciphertext_bytes);
        }
        if(shared_secret!=NULL)
        {
            hsecure_zero(shared_secret,params->shared_secret_bytes);
        }
        return false;
    }
    if(public_key==NULL)
    {
        hsecure_zero(ciphertext,params->ciphertext_bytes);
        hsecure_zero(shared_secret,params->shared_secret_bytes);
        return false;
    }
    hsntrup_rng_t rng;
    hsecure_zero(&rng,sizeof(rng));
    bool ok=hsntrup_encaps_internal(params,ciphertext,shared_secret,public_key,&rng);
    hsecure_zero(&rng,sizeof(rng));
    if(!ok)
    {
        hsecure_zero(ciphertext,params->ciphertext_bytes);
        hsecure_zero(shared_secret,params->shared_secret_bytes);
    }
    return ok;
}

bool hsntrup_encaps_derand(hsntrup_algorithm_t algorithm,uint8_t *ciphertext,uint8_t *shared_secret,const uint8_t *public_key,const uint8_t *coins)
{
    const hsntrup_params_t *params=hsntrup_params_get(algorithm);
    if(params==NULL)
    {
        return false;
    }
    if((ciphertext==NULL) || (shared_secret==NULL))
    {
        if(ciphertext!=NULL)
        {
            hsecure_zero(ciphertext,params->ciphertext_bytes);
        }
        if(shared_secret!=NULL)
        {
            hsecure_zero(shared_secret,params->shared_secret_bytes);
        }
        return false;
    }
    if((public_key==NULL) || (coins==NULL))
    {
        hsecure_zero(ciphertext,params->ciphertext_bytes);
        hsecure_zero(shared_secret,params->shared_secret_bytes);
        return false;
    }
    hsntrup_rng_t rng;
    bool ok=hsntrup_rng_init_derand(&rng,coins);
    if(ok)
    {
        ok=hsntrup_encaps_internal(params,ciphertext,shared_secret,public_key,&rng);
    }
    hsecure_zero(&rng,sizeof(rng));
    if(!ok)
    {
        hsecure_zero(ciphertext,params->ciphertext_bytes);
        hsecure_zero(shared_secret,params->shared_secret_bytes);
    }
    return ok;
}

bool hsntrup_decaps(hsntrup_algorithm_t algorithm,uint8_t *shared_secret,const uint8_t *ciphertext,const uint8_t *secret_key)
{
    const hsntrup_params_t *params=hsntrup_params_get(algorithm);
    if((params==NULL) || (shared_secret==NULL))
    {
        return false;
    }
    if((ciphertext==NULL) || (secret_key==NULL))
    {
        hsecure_zero(shared_secret,params->shared_secret_bytes);
        return false;
    }
    bool ok=hsntrup_decaps_internal(params,shared_secret,ciphertext,secret_key);
    if(!ok)
    {
        hsecure_zero(shared_secret,params->shared_secret_bytes);
    }
    return ok;
}
