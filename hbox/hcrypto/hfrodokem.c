/***************************************************************
 * Name:      hfrodokem.c
 * Purpose:   实现FrodoKEM接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-16
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hfrodokem.h"
#include "../hdefaults.h"
#include "haes.h"
#include "hkeccak.h"
#include "hsecurezero.h"
#include <string.h>

#define HFRODOKEM_MAX_N 1344
#define HFRODOKEM_MAX_MATRIX_ELEMENTS (HFRODOKEM_MAX_N*8)
#define HFRODOKEM_MAX_SMALL_MATRIX_ELEMENTS (8*8)
#define HFRODOKEM_MAX_SHARED_SECRET_BYTES 32
#define HFRODOKEM_MAX_SEED_SE_BYTES (2*HFRODOKEM_MAX_SHARED_SECRET_BYTES)
#define HFRODOKEM_MAX_SALT_BYTES (2*HFRODOKEM_MAX_SHARED_SECRET_BYTES)
#define HFRODOKEM_MAX_MU_BYTES HFRODOKEM_MAX_SHARED_SECRET_BYTES
#define HFRODOKEM_MAX_PKH_BYTES HFRODOKEM_MAX_SHARED_SECRET_BYTES
#define HFRODOKEM_MAX_KEYPAIR_COINS_BYTES (3*HFRODOKEM_MAX_SHARED_SECRET_BYTES+16)
#define HFRODOKEM_MAX_ENCAPS_COINS_BYTES (3*HFRODOKEM_MAX_SHARED_SECRET_BYTES)
#define HFRODOKEM_MAX_G2_BYTES (3*HFRODOKEM_MAX_SHARED_SECRET_BYTES)
#define HFRODOKEM_SEED_A_BYTES 16
#define HFRODOKEM_NBAR 8

typedef struct hfrodokem_params
{
    size_t n;
    unsigned int logq;
    unsigned int extracted_bits;
    bool use_aes;
    bool shake256;
    size_t shared_secret_bytes;
    size_t public_key_bytes;
    size_t secret_key_bytes;
    size_t ciphertext_bytes;
    size_t c1_bytes;
    size_t c2_bytes;
    size_t seed_se_bytes;
    size_t salt_bytes;
    size_t mu_bytes;
    size_t pkh_bytes;
    size_t keypair_coins_bytes;
    size_t encaps_coins_bytes;
    const uint16_t *cdf;
    size_t cdf_len;
} hfrodokem_params_t;

static const uint16_t hfrodokem_cdf_640[]=
{
    4643,13363,20579,25843,29227,31145,32103,32525,32689,32745,32762,32766,32767
};
static const uint16_t hfrodokem_cdf_976[]=
{
    5638,15915,23689,28571,31116,32217,32613,32731,32760,32766,32767
};
static const uint16_t hfrodokem_cdf_1344[]=
{
    9142,23462,30338,32361,32725,32765,32767
};

static const hfrodokem_params_t hfrodokem_params_table[]=
{
    {
        640,15,2,true,false,16,
        9616,19888,9752,9600,120,32,32,16,16,64,48,
        hfrodokem_cdf_640,sizeof(hfrodokem_cdf_640)/sizeof(hfrodokem_cdf_640[0])
    },
    {
        640,15,2,false,false,16,
        9616,19888,9752,9600,120,32,32,16,16,64,48,
        hfrodokem_cdf_640,sizeof(hfrodokem_cdf_640)/sizeof(hfrodokem_cdf_640[0])
    },
    {
        976,16,3,true,true,24,
        15632,31296,15792,15616,128,48,48,24,24,88,72,
        hfrodokem_cdf_976,sizeof(hfrodokem_cdf_976)/sizeof(hfrodokem_cdf_976[0])
    },
    {
        976,16,3,false,true,24,
        15632,31296,15792,15616,128,48,48,24,24,88,72,
        hfrodokem_cdf_976,sizeof(hfrodokem_cdf_976)/sizeof(hfrodokem_cdf_976[0])
    },
    {
        1344,16,4,true,true,32,
        21520,43088,21696,21504,128,64,64,32,32,112,96,
        hfrodokem_cdf_1344,sizeof(hfrodokem_cdf_1344)/sizeof(hfrodokem_cdf_1344[0])
    },
    {
        1344,16,4,false,true,32,
        21520,43088,21696,21504,128,64,64,32,32,112,96,
        hfrodokem_cdf_1344,sizeof(hfrodokem_cdf_1344)/sizeof(hfrodokem_cdf_1344[0])
    },
};

static const hfrodokem_params_t *hfrodokem_params_get(hfrodokem_algorithm_t algorithm)
{
    if((size_t)algorithm>=(sizeof(hfrodokem_params_table)/sizeof(hfrodokem_params_table[0])))
    {
        return NULL;
    }
    return &hfrodokem_params_table[algorithm];
}

static uint16_t hfrodokem_load_le16(const uint8_t *input)
{
    return (uint16_t)((uint16_t)input[0]|((uint16_t)input[1]<<8));
}

static void hfrodokem_store_le16(uint8_t *output,uint16_t value)
{
    output[0]=(uint8_t)value;
    output[1]=(uint8_t)(value>>8);
}

static uint16_t hfrodokem_q_mask(const hfrodokem_params_t *params)
{
    return (uint16_t)((1u<<params->logq)-1u);
}

static bool hfrodokem_random_bytes(uint8_t *buffer,size_t length)
{
    return hgetrandom(buffer,length,0)==(hgetrandom_ssize_t)length;
}

static int hfrodokem_sponge_start(hkeccak_sponge_t *ctx,const hfrodokem_params_t *params,bool matrix_a)
{
    size_t rate=168;
    if(!matrix_a && params->shake256)
    {
        rate=136;
    }
    return hkeccak_sponge_init(ctx,rate,0x1f,24);
}

static bool hfrodokem_hash_xof(const hfrodokem_params_t *params,bool matrix_a,
                               const uint8_t *in0,size_t len0,
                               const uint8_t *in1,size_t len1,
                               const uint8_t *in2,size_t len2,
                               const uint8_t *in3,size_t len3,
                               uint8_t *output,size_t output_length)
{
    hkeccak_sponge_t ctx;
    bool ok=false;

    if(hfrodokem_sponge_start(&ctx,params,matrix_a)!=0)
    {
        goto end;
    }
    if((len0>0) && (hkeccak_sponge_absorb(&ctx,in0,len0)!=0))
    {
        goto end;
    }
    if((len1>0) && (hkeccak_sponge_absorb(&ctx,in1,len1)!=0))
    {
        goto end;
    }
    if((len2>0) && (hkeccak_sponge_absorb(&ctx,in2,len2)!=0))
    {
        goto end;
    }
    if((len3>0) && (hkeccak_sponge_absorb(&ctx,in3,len3)!=0))
    {
        goto end;
    }
    if(hkeccak_sponge_finish(&ctx)!=0)
    {
        goto end;
    }
    if(hkeccak_sponge_squeeze(&ctx,output,output_length)!=0)
    {
        goto end;
    }
    ok=true;
end:
    hsecure_zero(&ctx,sizeof(ctx));
    return ok;
}

static bool hfrodokem_noise_start(hkeccak_sponge_t *ctx,const hfrodokem_params_t *params,uint8_t prefix,const uint8_t *seed)
{
    if(hfrodokem_sponge_start(ctx,params,false)!=0)
    {
        return false;
    }
    if(hkeccak_sponge_absorb(ctx,&prefix,1)!=0)
    {
        return false;
    }
    if(hkeccak_sponge_absorb(ctx,seed,params->seed_se_bytes)!=0)
    {
        return false;
    }
    return hkeccak_sponge_finish(ctx)==0;
}

static uint16_t hfrodokem_sample(const hfrodokem_params_t *params,uint16_t r)
{
    uint16_t prnd=(uint16_t)(r>>1);
    uint16_t sign=(uint16_t)(r&1u);
    uint16_t sample=0;

    for(size_t i=0; i<params->cdf_len-1; i++)
    {
        uint16_t difference=(uint16_t)(params->cdf[i]-prnd);
        sample=(uint16_t)(sample+(uint16_t)(difference>>15));
    }
    return (uint16_t)((((uint16_t)(0u-sign))^sample)+sign);
}

static bool hfrodokem_sample_stream(const hfrodokem_params_t *params,hkeccak_sponge_t *ctx,uint16_t *output,size_t count)
{
    uint8_t bytes[128];
    bool ok=true;
    while(count>0)
    {
        size_t chunk=(count<(sizeof(bytes)/2))?count:(sizeof(bytes)/2);
        if(hkeccak_sponge_squeeze(ctx,bytes,2*chunk)!=0)
        {
            ok=false;
            break;
        }
        for(size_t i=0; i<chunk; i++)
        {
            output[i]=hfrodokem_sample(params,hfrodokem_load_le16(bytes+2*i));
        }
        output+=chunk;
        count-=chunk;
    }
    hsecure_zero(bytes,sizeof(bytes));
    return ok;
}

static void hfrodokem_pack(uint8_t *output,size_t output_length,const uint16_t *input,size_t input_length,unsigned int lsb)
{
    memset(output,0,output_length);

    size_t i=0;
    size_t j=0;
    uint16_t w=0;
    unsigned int bits=0;

    while((i<output_length) && ((j<input_length) || ((j==input_length) && (bits>0))))
    {
        unsigned int b=0;
        while(b<8)
        {
            unsigned int remaining=8-b;
            unsigned int nbits=(remaining<bits)?remaining:bits;
            uint16_t mask=(uint16_t)((1u<<nbits)-1u);
            uint8_t t=(uint8_t)((w>>(bits-nbits))&mask);
            output[i]=(uint8_t)(output[i]+(uint8_t)(t<<(8-b-nbits)));
            b+=nbits;
            bits-=nbits;
            w=(uint16_t)(w&~(uint16_t)(mask<<bits));

            if(bits==0)
            {
                if(j<input_length)
                {
                    w=input[j];
                    bits=lsb;
                    j++;
                }
                else
                {
                    break;
                }
            }
        }
        if(b==8)
        {
            i++;
        }
    }
}

static void hfrodokem_unpack(uint16_t *output,size_t output_length,const uint8_t *input,size_t input_length,unsigned int lsb)
{
    memset(output,0,output_length*sizeof(uint16_t));

    size_t i=0;
    size_t j=0;
    uint8_t w=0;
    unsigned int bits=0;

    while((i<output_length) && ((j<input_length) || ((j==input_length) && (bits>0))))
    {
        unsigned int b=0;
        while(b<lsb)
        {
            unsigned int remaining=lsb-b;
            unsigned int nbits=(remaining<bits)?remaining:bits;
            uint16_t mask=(uint16_t)((1u<<nbits)-1u);
            uint8_t t=(uint8_t)((w>>(bits-nbits))&mask);
            output[i]=(uint16_t)(output[i]+(uint16_t)((uint16_t)t<<(lsb-b-nbits)));
            b+=nbits;
            bits-=nbits;
            w=(uint8_t)(w&~(uint8_t)(mask<<bits));

            if(bits==0)
            {
                if(j<input_length)
                {
                    w=input[j];
                    bits=8;
                    j++;
                }
                else
                {
                    break;
                }
            }
        }
        if(b==lsb)
        {
            i++;
        }
    }
}

static uint16_t hfrodokem_ct_verify(const uint16_t *left,const uint16_t *right,size_t length)
{
    uint16_t difference=0;
    for(size_t i=0; i<length; i++)
    {
        difference=(uint16_t)(difference|(uint16_t)(left[i]^right[i]));
    }
    return (uint16_t)((uint16_t)(difference|(uint16_t)(0u-difference))>>15);
}

static bool hfrodokem_matrix_a_row(const hfrodokem_params_t *params,const uint8_t *seed_a,size_t row,uint8_t *row_bytes,const haes_key_t *aes_key)
{
    if(params->use_aes)
    {
        for(size_t j=0; j<params->n; j+=8)
        {
            uint8_t block[HAES_BLOCK_SIZE]={0};
            block[0]=(uint8_t)row;
            block[1]=(uint8_t)(row>>8);
            block[2]=(uint8_t)j;
            block[3]=(uint8_t)(j>>8);
            haes_encrypt(block,row_bytes+2*j,aes_key);
        }
        return true;
    }
    else
    {
        uint8_t prefix[2];
        prefix[0]=(uint8_t)row;
        prefix[1]=(uint8_t)(row>>8);
        return hfrodokem_hash_xof(params,true,prefix,sizeof(prefix),seed_a,HFRODOKEM_SEED_A_BYTES,NULL,0,NULL,0,row_bytes,2*params->n);
    }
}

static bool hfrodokem_mul_add_as_plus_e(const hfrodokem_params_t *params,uint16_t *b,const uint16_t *s,const uint8_t *seed_a)
{
    uint8_t row_bytes[2*HFRODOKEM_MAX_N];
    uint16_t accumulator[HFRODOKEM_NBAR];
    haes_key_t aes_key;
    bool ok=false;

    memset(&aes_key,0,sizeof(aes_key));
    memset(accumulator,0,sizeof(accumulator));
    if(params->use_aes && (haes_set_encrypt_key(seed_a,128,&aes_key)!=0))
    {
        goto end;
    }
    for(size_t i=0; i<params->n; i++)
    {
        if(!hfrodokem_matrix_a_row(params,seed_a,i,row_bytes,params->use_aes?&aes_key:NULL))
        {
            goto end;
        }
        for(size_t k=0; k<HFRODOKEM_NBAR; k++)
        {
            accumulator[k]=b[i*HFRODOKEM_NBAR+k];
        }
        for(size_t j=0; j<params->n; j++)
        {
            uint16_t a_value=hfrodokem_load_le16(row_bytes+2*j);
            for(size_t k=0; k<HFRODOKEM_NBAR; k++)
            {
                uint16_t s_value=s[k*params->n+j];
                accumulator[k]=(uint16_t)(accumulator[k]+(uint16_t)((uint32_t)a_value*(uint32_t)s_value));
            }
        }
        for(size_t k=0; k<HFRODOKEM_NBAR; k++)
        {
            b[i*HFRODOKEM_NBAR+k]=accumulator[k];
        }
    }
    ok=true;
end:
    hsecure_zero(row_bytes,sizeof(row_bytes));
    hsecure_zero(accumulator,sizeof(accumulator));
    hsecure_zero(&aes_key,sizeof(aes_key));
    return ok;
}

static bool hfrodokem_mul_add_sa_plus_e(const hfrodokem_params_t *params,uint16_t *output,const uint16_t *s,const uint8_t *seed_a)
{
    uint8_t row_bytes[2*HFRODOKEM_MAX_N];
    haes_key_t aes_key;
    bool ok=false;

    memset(&aes_key,0,sizeof(aes_key));
    if(params->use_aes && (haes_set_encrypt_key(seed_a,128,&aes_key)!=0))
    {
        goto end;
    }
    for(size_t j=0; j<params->n; j++)
    {
        if(!hfrodokem_matrix_a_row(params,seed_a,j,row_bytes,params->use_aes?&aes_key:NULL))
        {
            goto end;
        }
        for(size_t i=0; i<params->n; i++)
        {
            uint16_t a_value=hfrodokem_load_le16(row_bytes+2*i);
            for(size_t k=0; k<HFRODOKEM_NBAR; k++)
            {
                uint16_t s_value=s[k*params->n+j];
                output[k*params->n+i]=(uint16_t)(output[k*params->n+i]+(uint16_t)((uint32_t)s_value*(uint32_t)a_value));
            }
        }
    }
    ok=true;
end:
    hsecure_zero(row_bytes,sizeof(row_bytes));
    hsecure_zero(&aes_key,sizeof(aes_key));
    return ok;
}

static void hfrodokem_mul_add_sb_plus_e(const hfrodokem_params_t *params,uint16_t *output,const uint16_t *b,const uint16_t *s,const uint16_t *e)
{
    uint16_t q_mask=hfrodokem_q_mask(params);
    for(size_t k=0; k<HFRODOKEM_NBAR; k++)
    {
        for(size_t i=0; i<HFRODOKEM_NBAR; i++)
        {
            uint16_t accumulator=e[k*HFRODOKEM_NBAR+i];
            for(size_t j=0; j<params->n; j++)
            {
                uint16_t s_value=s[k*params->n+j];
                uint16_t b_value=b[j*HFRODOKEM_NBAR+i];
                accumulator=(uint16_t)(accumulator+(uint16_t)((uint32_t)s_value*(uint32_t)b_value));
            }
            output[k*HFRODOKEM_NBAR+i]=(uint16_t)(accumulator&q_mask);
        }
    }
}

static bool hfrodokem_mul_add_sb_plus_e_packed(const hfrodokem_params_t *params,uint16_t *output,const uint8_t *b_packed,const uint16_t *s,const uint16_t *e)
{
    uint16_t accumulator[HFRODOKEM_MAX_SMALL_MATRIX_ELEMENTS];
    uint16_t q_mask=hfrodokem_q_mask(params);

    memcpy(accumulator,e,sizeof(accumulator));
    for(size_t j=0; j<params->n; j++)
    {
        uint16_t row[HFRODOKEM_NBAR];
        hfrodokem_unpack(row,HFRODOKEM_NBAR,b_packed+j*params->logq,params->logq,params->logq);
        for(size_t k=0; k<HFRODOKEM_NBAR; k++)
        {
            uint16_t s_value=s[k*params->n+j];
            for(size_t i=0; i<HFRODOKEM_NBAR; i++)
            {
                accumulator[k*HFRODOKEM_NBAR+i]=(uint16_t)(accumulator[k*HFRODOKEM_NBAR+i]+(uint16_t)((uint32_t)s_value*(uint32_t)row[i]));
            }
        }
    }
    for(size_t i=0; i<HFRODOKEM_MAX_SMALL_MATRIX_ELEMENTS; i++)
    {
        output[i]=(uint16_t)(accumulator[i]&q_mask);
    }
    hsecure_zero(accumulator,sizeof(accumulator));
    return true;
}

static void hfrodokem_mul_bs_from_sk(const hfrodokem_params_t *params,uint16_t *output,const uint16_t *b,const uint8_t *sk_s)
{
    uint16_t q_mask=hfrodokem_q_mask(params);
    for(size_t i=0; i<HFRODOKEM_NBAR; i++)
    {
        for(size_t j=0; j<HFRODOKEM_NBAR; j++)
        {
            uint16_t accumulator=0;
            for(size_t k=0; k<params->n; k++)
            {
                uint16_t b_value=b[i*params->n+k];
                uint16_t s_value=hfrodokem_load_le16(sk_s+2*(j*params->n+k));
                accumulator=(uint16_t)(accumulator+(uint16_t)((uint32_t)b_value*(uint32_t)s_value));
            }
            output[i*HFRODOKEM_NBAR+j]=(uint16_t)(accumulator&q_mask);
        }
    }
}

static void hfrodokem_add_mod(const hfrodokem_params_t *params,uint16_t *output,const uint16_t *a,const uint16_t *b,size_t length)
{
    uint16_t q_mask=hfrodokem_q_mask(params);
    for(size_t i=0; i<length; i++)
    {
        output[i]=(uint16_t)((uint16_t)(a[i]+b[i])&q_mask);
    }
}

static void hfrodokem_sub_mod(const hfrodokem_params_t *params,uint16_t *output,const uint16_t *a,const uint16_t *b,size_t length)
{
    uint16_t q_mask=hfrodokem_q_mask(params);
    for(size_t i=0; i<length; i++)
    {
        output[i]=(uint16_t)((uint16_t)(a[i]-b[i])&q_mask);
    }
}

static void hfrodokem_key_encode(const hfrodokem_params_t *params,uint16_t *output,const uint8_t *input)
{
    const size_t npieces_word=8;
    const size_t nwords=(HFRODOKEM_NBAR*HFRODOKEM_NBAR)/8;
    const uint64_t mask=((uint64_t)1u<<params->extracted_bits)-1u;
    uint16_t *position=output;
    uint64_t value=0;

    for(size_t i=0; i<nwords; i++)
    {
        value=0;
        for(size_t j=0; j<params->extracted_bits; j++)
        {
            value|=((uint64_t)input[i*params->extracted_bits+j])<<(8*j);
        }
        for(size_t j=0; j<npieces_word; j++)
        {
            *position++=(uint16_t)((value&mask)<<(params->logq-params->extracted_bits));
            value>>=params->extracted_bits;
        }
    }
    hsecure_zero(&value,sizeof(value));
}

static void hfrodokem_key_decode(const hfrodokem_params_t *params,uint8_t *output,const uint16_t *input)
{
    const size_t npieces_word=8;
    const size_t nwords=(HFRODOKEM_NBAR*HFRODOKEM_NBAR)/8;
    const uint16_t mask_extracted=(uint16_t)((1u<<params->extracted_bits)-1u);
    const uint16_t mask_q=(uint16_t)((1u<<params->logq)-1u);
    size_t index=0;
    uint64_t value=0;

    for(size_t i=0; i<nwords; i++)
    {
        value=0;
        for(size_t j=0; j<npieces_word; j++)
        {
            uint16_t temp=(uint16_t)(((input[index]&mask_q)+(1u<<(params->logq-params->extracted_bits-1)))>>(params->logq-params->extracted_bits));
            value|=((uint64_t)(temp&mask_extracted))<<(params->extracted_bits*j);
            index++;
        }
        for(size_t j=0; j<params->extracted_bits; j++)
        {
            output[i*params->extracted_bits+j]=(uint8_t)((value>>(8*j))&0xffu);
        }
    }
    hsecure_zero(&value,sizeof(value));
}

static bool hfrodokem_keypair_internal(const hfrodokem_params_t *params,uint8_t *public_key,uint8_t *secret_key,const uint8_t *coins)
{
    uint16_t s[HFRODOKEM_MAX_MATRIX_ELEMENTS];
    uint16_t b[HFRODOKEM_MAX_MATRIX_ELEMENTS];
    hkeccak_sponge_t xof;
    bool ok=false;
    const size_t c=params->shared_secret_bytes;
    const uint8_t *seed_se=coins+c;
    const uint8_t *z=coins+3*c;
    uint8_t *pk_seed_a=public_key;
    uint8_t *pk_b=public_key+HFRODOKEM_SEED_A_BYTES;
    uint8_t *sk_s=secret_key;
    uint8_t *sk_pk=secret_key+c;
    uint8_t *sk_s_matrix=sk_pk+params->public_key_bytes;
    uint8_t *sk_pkh=sk_s_matrix+2*params->n*HFRODOKEM_NBAR;

    memset(&xof,0,sizeof(xof));
    if(!hfrodokem_hash_xof(params,false,z,HFRODOKEM_SEED_A_BYTES,NULL,0,NULL,0,NULL,0,pk_seed_a,HFRODOKEM_SEED_A_BYTES))
    {
        goto end;
    }
    if(!hfrodokem_noise_start(&xof,params,0x5f,seed_se))
    {
        goto end;
    }
    if(!hfrodokem_sample_stream(params,&xof,s,params->n*HFRODOKEM_NBAR))
    {
        goto end;
    }
    if(!hfrodokem_sample_stream(params,&xof,b,params->n*HFRODOKEM_NBAR))
    {
        goto end;
    }
    hsecure_zero(&xof,sizeof(xof));
    if(!hfrodokem_mul_add_as_plus_e(params,b,s,pk_seed_a))
    {
        goto end;
    }
    hfrodokem_pack(pk_b,params->public_key_bytes-HFRODOKEM_SEED_A_BYTES,b,params->n*HFRODOKEM_NBAR,params->logq);
    memcpy(sk_s,coins,c);
    memcpy(sk_pk,public_key,params->public_key_bytes);
    for(size_t i=0; i<params->n*HFRODOKEM_NBAR; i++)
    {
        hfrodokem_store_le16(sk_s_matrix+2*i,s[i]);
    }
    if(!hfrodokem_hash_xof(params,false,public_key,params->public_key_bytes,NULL,0,NULL,0,NULL,0,sk_pkh,c))
    {
        goto end;
    }
    ok=true;
end:
    hsecure_zero(s,sizeof(s));
    hsecure_zero(b,sizeof(b));
    hsecure_zero(&xof,sizeof(xof));
    return ok;
}

static bool hfrodokem_encaps_internal(const hfrodokem_params_t *params,uint8_t *ciphertext,uint8_t *shared_secret,const uint8_t *public_key,const uint8_t *coins)
{
    uint16_t s_prime[HFRODOKEM_MAX_MATRIX_ELEMENTS];
    uint16_t b_prime[HFRODOKEM_MAX_MATRIX_ELEMENTS];
    uint16_t epp[HFRODOKEM_MAX_SMALL_MATRIX_ELEMENTS];
    uint16_t v[HFRODOKEM_MAX_SMALL_MATRIX_ELEMENTS];
    uint16_t c_matrix[HFRODOKEM_MAX_SMALL_MATRIX_ELEMENTS];
    uint8_t pkh[HFRODOKEM_MAX_PKH_BYTES];
    uint8_t g2_output[HFRODOKEM_MAX_G2_BYTES];
    hkeccak_sponge_t xof;
    bool ok=false;
    const size_t c=params->shared_secret_bytes;
    const uint8_t *mu=coins;
    const uint8_t *salt=coins+c;
    uint8_t *seed_se=g2_output;
    uint8_t *k=g2_output+params->seed_se_bytes;
    uint8_t *ct_c1=ciphertext;
    uint8_t *ct_c2=ciphertext+params->c1_bytes;
    uint8_t *ct_salt=ciphertext+params->ciphertext_bytes-params->salt_bytes;

    memset(&xof,0,sizeof(xof));
    if(!hfrodokem_hash_xof(params,false,public_key,params->public_key_bytes,NULL,0,NULL,0,NULL,0,pkh,c))
    {
        goto end;
    }
    if(!hfrodokem_hash_xof(params,false,pkh,c,mu,c,salt,params->salt_bytes,NULL,0,g2_output,params->seed_se_bytes+c))
    {
        goto end;
    }
    if(!hfrodokem_noise_start(&xof,params,0x96,seed_se))
    {
        goto end;
    }
    if(!hfrodokem_sample_stream(params,&xof,s_prime,params->n*HFRODOKEM_NBAR))
    {
        goto end;
    }
    if(!hfrodokem_sample_stream(params,&xof,b_prime,params->n*HFRODOKEM_NBAR))
    {
        goto end;
    }
    if(!hfrodokem_sample_stream(params,&xof,epp,HFRODOKEM_NBAR*HFRODOKEM_NBAR))
    {
        goto end;
    }
    hsecure_zero(&xof,sizeof(xof));
    if(!hfrodokem_mul_add_sa_plus_e(params,b_prime,s_prime,public_key))
    {
        goto end;
    }
    hfrodokem_pack(ct_c1,params->c1_bytes,b_prime,params->n*HFRODOKEM_NBAR,params->logq);
    hfrodokem_unpack(b_prime,params->n*HFRODOKEM_NBAR,public_key+HFRODOKEM_SEED_A_BYTES,params->public_key_bytes-HFRODOKEM_SEED_A_BYTES,params->logq);
    hfrodokem_mul_add_sb_plus_e(params,v,b_prime,s_prime,epp);
    hfrodokem_key_encode(params,c_matrix,mu);
    hfrodokem_add_mod(params,c_matrix,c_matrix,v,HFRODOKEM_NBAR*HFRODOKEM_NBAR);
    hfrodokem_pack(ct_c2,params->c2_bytes,c_matrix,HFRODOKEM_NBAR*HFRODOKEM_NBAR,params->logq);
    memcpy(ct_salt,salt,params->salt_bytes);
    if(!hfrodokem_hash_xof(params,false,ciphertext,params->ciphertext_bytes,k,c,NULL,0,NULL,0,shared_secret,c))
    {
        goto end;
    }
    ok=true;
end:
    hsecure_zero(s_prime,sizeof(s_prime));
    hsecure_zero(b_prime,sizeof(b_prime));
    hsecure_zero(epp,sizeof(epp));
    hsecure_zero(v,sizeof(v));
    hsecure_zero(c_matrix,sizeof(c_matrix));
    hsecure_zero(pkh,sizeof(pkh));
    hsecure_zero(g2_output,sizeof(g2_output));
    hsecure_zero(&xof,sizeof(xof));
    return ok;
}

static bool hfrodokem_decaps_internal(const hfrodokem_params_t *params,uint8_t *shared_secret,const uint8_t *ciphertext,const uint8_t *secret_key)
{
    uint16_t work[HFRODOKEM_MAX_MATRIX_ELEMENTS];
    uint16_t s_prime[HFRODOKEM_MAX_MATRIX_ELEMENTS];
    uint16_t c_matrix[HFRODOKEM_MAX_SMALL_MATRIX_ELEMENTS];
    uint16_t c_prime[HFRODOKEM_MAX_SMALL_MATRIX_ELEMENTS];
    uint16_t w[HFRODOKEM_MAX_SMALL_MATRIX_ELEMENTS];
    uint16_t epp[HFRODOKEM_MAX_SMALL_MATRIX_ELEMENTS];
    uint8_t mu_prime[HFRODOKEM_MAX_MU_BYTES];
    uint8_t g2_output[HFRODOKEM_MAX_G2_BYTES];
    uint8_t k_bar[HFRODOKEM_MAX_PKH_BYTES];
    hkeccak_sponge_t xof;
    bool ok=false;
    const size_t c=params->shared_secret_bytes;
    const uint8_t *ct_c1=ciphertext;
    const uint8_t *ct_c2=ciphertext+params->c1_bytes;
    const uint8_t *ct_salt=ciphertext+params->ciphertext_bytes-params->salt_bytes;
    const uint8_t *sk_s=secret_key;
    const uint8_t *sk_pk=secret_key+c;
    const uint8_t *sk_s_matrix=sk_pk+params->public_key_bytes;
    const uint8_t *sk_pkh=sk_s_matrix+2*params->n*HFRODOKEM_NBAR;
    const uint8_t *pk_seed_a=sk_pk;
    const uint8_t *pk_b=sk_pk+HFRODOKEM_SEED_A_BYTES;
    uint8_t *seed_se_prime=g2_output;
    uint8_t *k_prime=g2_output+params->seed_se_bytes;
    uint16_t q_mask=hfrodokem_q_mask(params);

    memset(&xof,0,sizeof(xof));
    hfrodokem_unpack(work,params->n*HFRODOKEM_NBAR,ct_c1,params->c1_bytes,params->logq);
    hfrodokem_unpack(c_matrix,HFRODOKEM_NBAR*HFRODOKEM_NBAR,ct_c2,params->c2_bytes,params->logq);
    hfrodokem_mul_bs_from_sk(params,w,work,sk_s_matrix);
    hfrodokem_sub_mod(params,w,c_matrix,w,HFRODOKEM_NBAR*HFRODOKEM_NBAR);
    hfrodokem_key_decode(params,mu_prime,w);
    if(!hfrodokem_hash_xof(params,false,sk_pkh,c,mu_prime,c,ct_salt,params->salt_bytes,NULL,0,g2_output,params->seed_se_bytes+c))
    {
        goto end;
    }
    if(!hfrodokem_noise_start(&xof,params,0x96,seed_se_prime))
    {
        goto end;
    }
    if(!hfrodokem_sample_stream(params,&xof,s_prime,params->n*HFRODOKEM_NBAR))
    {
        goto end;
    }
    if(!hfrodokem_sample_stream(params,&xof,work,params->n*HFRODOKEM_NBAR))
    {
        goto end;
    }
    if(!hfrodokem_sample_stream(params,&xof,epp,HFRODOKEM_NBAR*HFRODOKEM_NBAR))
    {
        goto end;
    }
    hsecure_zero(&xof,sizeof(xof));
    if(!hfrodokem_mul_add_sa_plus_e(params,work,s_prime,pk_seed_a))
    {
        goto end;
    }
    for(size_t i=0; i<params->n*HFRODOKEM_NBAR; i++)
    {
        work[i]=(uint16_t)(work[i]&q_mask);
    }
    if(!hfrodokem_mul_add_sb_plus_e_packed(params,w,pk_b,s_prime,epp))
    {
        goto end;
    }
    hfrodokem_key_encode(params,c_prime,mu_prime);
    hfrodokem_add_mod(params,c_prime,c_prime,w,HFRODOKEM_NBAR*HFRODOKEM_NBAR);
    hfrodokem_unpack(s_prime,params->n*HFRODOKEM_NBAR,ct_c1,params->c1_bytes,params->logq);
    {
        uint16_t difference=(uint16_t)(hfrodokem_ct_verify(s_prime,work,params->n*HFRODOKEM_NBAR)|hfrodokem_ct_verify(c_matrix,c_prime,HFRODOKEM_NBAR*HFRODOKEM_NBAR));
        uint8_t mask=(uint8_t)(0u-(uint8_t)difference);
        for(size_t i=0; i<c; i++)
        {
            k_bar[i]=(uint8_t)((k_prime[i]&(uint8_t)(~mask))|(sk_s[i]&mask));
        }
    }
    if(!hfrodokem_hash_xof(params,false,ciphertext,params->ciphertext_bytes,k_bar,c,NULL,0,NULL,0,shared_secret,c))
    {
        goto end;
    }
    ok=true;
end:
    hsecure_zero(work,sizeof(work));
    hsecure_zero(s_prime,sizeof(s_prime));
    hsecure_zero(c_matrix,sizeof(c_matrix));
    hsecure_zero(c_prime,sizeof(c_prime));
    hsecure_zero(w,sizeof(w));
    hsecure_zero(epp,sizeof(epp));
    hsecure_zero(mu_prime,sizeof(mu_prime));
    hsecure_zero(g2_output,sizeof(g2_output));
    hsecure_zero(k_bar,sizeof(k_bar));
    hsecure_zero(&xof,sizeof(xof));
    return ok;
}

size_t hfrodokem_public_key_size(hfrodokem_algorithm_t algorithm)
{
    const hfrodokem_params_t *params=hfrodokem_params_get(algorithm);
    return (params==NULL)?0:params->public_key_bytes;
}

size_t hfrodokem_secret_key_size(hfrodokem_algorithm_t algorithm)
{
    const hfrodokem_params_t *params=hfrodokem_params_get(algorithm);
    return (params==NULL)?0:params->secret_key_bytes;
}

size_t hfrodokem_ciphertext_size(hfrodokem_algorithm_t algorithm)
{
    const hfrodokem_params_t *params=hfrodokem_params_get(algorithm);
    return (params==NULL)?0:params->ciphertext_bytes;
}

size_t hfrodokem_shared_secret_size(hfrodokem_algorithm_t algorithm)
{
    const hfrodokem_params_t *params=hfrodokem_params_get(algorithm);
    return (params==NULL)?0:params->shared_secret_bytes;
}

size_t hfrodokem_keypair_coins_size(hfrodokem_algorithm_t algorithm)
{
    const hfrodokem_params_t *params=hfrodokem_params_get(algorithm);
    return (params==NULL)?0:params->keypair_coins_bytes;
}

size_t hfrodokem_encaps_coins_size(hfrodokem_algorithm_t algorithm)
{
    const hfrodokem_params_t *params=hfrodokem_params_get(algorithm);
    return (params==NULL)?0:params->encaps_coins_bytes;
}

bool hfrodokem_keypair(hfrodokem_algorithm_t algorithm,uint8_t *public_key,uint8_t *secret_key)
{
    const hfrodokem_params_t *params=hfrodokem_params_get(algorithm);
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
    uint8_t coins[HFRODOKEM_MAX_KEYPAIR_COINS_BYTES];
    if(!hfrodokem_random_bytes(coins,params->keypair_coins_bytes))
    {
        hsecure_zero(public_key,params->public_key_bytes);
        hsecure_zero(secret_key,params->secret_key_bytes);
        hsecure_zero(coins,sizeof(coins));
        return false;
    }
    bool ok=hfrodokem_keypair_internal(params,public_key,secret_key,coins);
    hsecure_zero(coins,sizeof(coins));
    if(!ok)
    {
        hsecure_zero(public_key,params->public_key_bytes);
        hsecure_zero(secret_key,params->secret_key_bytes);
    }
    return ok;
}

bool hfrodokem_keypair_derand(hfrodokem_algorithm_t algorithm,uint8_t *public_key,uint8_t *secret_key,const uint8_t *coins)
{
    const hfrodokem_params_t *params=hfrodokem_params_get(algorithm);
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
    bool ok=hfrodokem_keypair_internal(params,public_key,secret_key,coins);
    if(!ok)
    {
        hsecure_zero(public_key,params->public_key_bytes);
        hsecure_zero(secret_key,params->secret_key_bytes);
    }
    return ok;
}

bool hfrodokem_encaps(hfrodokem_algorithm_t algorithm,uint8_t *ciphertext,uint8_t *shared_secret,const uint8_t *public_key)
{
    const hfrodokem_params_t *params=hfrodokem_params_get(algorithm);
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
    uint8_t coins[HFRODOKEM_MAX_ENCAPS_COINS_BYTES];
    if(!hfrodokem_random_bytes(coins,params->encaps_coins_bytes))
    {
        hsecure_zero(ciphertext,params->ciphertext_bytes);
        hsecure_zero(shared_secret,params->shared_secret_bytes);
        hsecure_zero(coins,sizeof(coins));
        return false;
    }
    bool ok=hfrodokem_encaps_internal(params,ciphertext,shared_secret,public_key,coins);
    hsecure_zero(coins,sizeof(coins));
    if(!ok)
    {
        hsecure_zero(ciphertext,params->ciphertext_bytes);
        hsecure_zero(shared_secret,params->shared_secret_bytes);
    }
    return ok;
}

bool hfrodokem_encaps_derand(hfrodokem_algorithm_t algorithm,uint8_t *ciphertext,uint8_t *shared_secret,const uint8_t *public_key,const uint8_t *coins)
{
    const hfrodokem_params_t *params=hfrodokem_params_get(algorithm);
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
    bool ok=hfrodokem_encaps_internal(params,ciphertext,shared_secret,public_key,coins);
    if(!ok)
    {
        hsecure_zero(ciphertext,params->ciphertext_bytes);
        hsecure_zero(shared_secret,params->shared_secret_bytes);
    }
    return ok;
}

bool hfrodokem_decaps(hfrodokem_algorithm_t algorithm,uint8_t *shared_secret,const uint8_t *ciphertext,const uint8_t *secret_key)
{
    const hfrodokem_params_t *params=hfrodokem_params_get(algorithm);
    if((params==NULL) || (shared_secret==NULL))
    {
        return false;
    }
    if((ciphertext==NULL) || (secret_key==NULL))
    {
        hsecure_zero(shared_secret,params->shared_secret_bytes);
        return false;
    }
    bool ok=hfrodokem_decaps_internal(params,shared_secret,ciphertext,secret_key);
    if(!ok)
    {
        hsecure_zero(shared_secret,params->shared_secret_bytes);
    }
    return ok;
}
