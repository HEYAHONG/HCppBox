/***************************************************************
 * Name:      humac.c
 * Purpose:   实现humac接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-16
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "humac.h"
#include "hsecurezero.h"
#include "hconstanttime.h"
#include "string.h"

#define HUMAC_P64 0xFFFFFFFFFFFFFFC5ULL
#define HUMAC_MAXWORD64 0xFFFFFFFF00000000ULL
#define HUMAC_P36 0xFFFFFFFFBULL
#define HUMAC_P128_HI 0xFFFFFFFFFFFFFFFFULL
#define HUMAC_P128_LO 0xFFFFFFFFFFFFFF61ULL
#define HUMAC_MAXWORD128_HI 0xFFFFFFFF00000000ULL

typedef struct
{
    uint64_t hi;
    uint64_t lo;
} humac_u128_t;

static uint32_t humac_load_be32(const uint8_t *input)
{
    return ((uint32_t)input[0]<<24)|((uint32_t)input[1]<<16)|((uint32_t)input[2]<<8)|(uint32_t)input[3];
}

static uint32_t humac_load_le32(const uint8_t *input)
{
    return ((uint32_t)input[3]<<24)|((uint32_t)input[2]<<16)|((uint32_t)input[1]<<8)|(uint32_t)input[0];
}

static uint64_t humac_load_be64(const uint8_t *input)
{
    uint64_t value=0;
    for(size_t i=0; i<8; i++)
    {
        value=(value<<8)|input[i];
    }
    return value;
}

static void humac_store_be32(uint32_t value,uint8_t *output)
{
    output[0]=(uint8_t)(value>>24);
    output[1]=(uint8_t)(value>>16);
    output[2]=(uint8_t)(value>>8);
    output[3]=(uint8_t)value;
}

static void humac_store_be64(uint64_t value,uint8_t *output)
{
    for(size_t i=0; i<8; i++)
    {
        output[7-i]=(uint8_t)(value>>(i*8));
    }
}

static void humac_mul64(uint64_t a,uint64_t b,uint64_t *high,uint64_t *low)
{
    uint64_t a0=a&0xFFFFFFFFULL;
    uint64_t a1=a>>32;
    uint64_t b0=b&0xFFFFFFFFULL;
    uint64_t b1=b>>32;
    uint64_t p00=a0*b0;
    uint64_t p01=a0*b1;
    uint64_t p10=a1*b0;
    uint64_t p11=a1*b1;
    uint64_t middle=(p00>>32)+(p01&0xFFFFFFFFULL)+(p10&0xFFFFFFFFULL);
    *low=(p00&0xFFFFFFFFULL)|(middle<<32);
    *high=p11+(p01>>32)+(p10>>32)+(middle>>32);
}

/* 2^64 mod p64 == 59 */
static uint64_t humac_reduce_mod_p64(uint64_t high,uint64_t low)
{
    while(high!=0)
    {
        uint64_t product_high=0;
        uint64_t product_low=0;
        humac_mul64(high,59,&product_high,&product_low);
        uint64_t next_low=low+product_low;
        uint64_t carry=(next_low<low)?1:0;
        low=next_low;
        high=product_high+carry;
    }
    while(low>=HUMAC_P64)
    {
        low-=HUMAC_P64;
    }
    return low;
}

static uint64_t humac_mulmod_p64(uint64_t a,uint64_t b)
{
    uint64_t high=0;
    uint64_t low=0;
    humac_mul64(a,b,&high,&low);
    return humac_reduce_mod_p64(high,low);
}

static uint64_t humac_addmod_p64(uint64_t a,uint64_t b)
{
    uint64_t low=a+b;
    uint64_t high=(low<a)?1:0;
    return humac_reduce_mod_p64(high,low);
}

static uint64_t humac_poly64_step(uint64_t y,uint64_t k,uint64_t m)
{
    if(m>=HUMAC_MAXWORD64)
    {
        y=humac_addmod_p64(humac_mulmod_p64(k,y),HUMAC_P64-1);
        y=humac_addmod_p64(humac_mulmod_p64(k,y),m-59);
    }
    else
    {
        y=humac_addmod_p64(humac_mulmod_p64(k,y),m);
    }
    return y;
}

static void humac_mul128(uint64_t a_hi,uint64_t a_lo,uint64_t b_hi,uint64_t b_lo,uint64_t out[4])
{
    uint64_t p[2];
    out[0]=out[1]=out[2]=out[3]=0;
    humac_mul64(a_lo,b_lo,&p[1],&p[0]);
    out[0]=p[0];
    out[1]=p[1];
    humac_mul64(a_lo,b_hi,&p[1],&p[0]);
    for(size_t base=1,j=0; j<2; j++)
    {
        uint64_t sum=out[base+j]+p[j];
        uint64_t carry=(sum<out[base+j])?1:0;
        out[base+j]=sum;
        size_t index=base+j+1;
        while(carry!=0 && index<4)
        {
            uint64_t next=out[index]+1;
            carry=(next<out[index])?1:0;
            out[index]=next;
            index++;
        }
    }
    humac_mul64(a_hi,b_lo,&p[1],&p[0]);
    for(size_t base=1,j=0; j<2; j++)
    {
        uint64_t sum=out[base+j]+p[j];
        uint64_t carry=(sum<out[base+j])?1:0;
        out[base+j]=sum;
        size_t index=base+j+1;
        while(carry!=0 && index<4)
        {
            uint64_t next=out[index]+1;
            carry=(next<out[index])?1:0;
            out[index]=next;
            index++;
        }
    }
    humac_mul64(a_hi,b_hi,&p[1],&p[0]);
    for(size_t base=2,j=0; j<2; j++)
    {
        uint64_t sum=out[base+j]+p[j];
        uint64_t carry=(sum<out[base+j])?1:0;
        out[base+j]=sum;
        size_t index=base+j+1;
        while(carry!=0 && index<4)
        {
            uint64_t next=out[index]+1;
            carry=(next<out[index])?1:0;
            out[index]=next;
            index++;
        }
    }
}

/* 2^128 mod p128 == 159 */
static humac_u128_t humac_reduce_mod_p128(const uint64_t limbs[4])
{
    uint64_t work[4]={limbs[0],limbs[1],limbs[2],limbs[3]};
    while(work[2]!=0 || work[3]!=0)
    {
        uint64_t q0=0,q1=0,q2=0;
        uint64_t prod_hi=0,prod_lo=0;
        humac_mul64(work[2],159,&prod_hi,&prod_lo);
        q0=prod_lo;
        q1=prod_hi;
        humac_mul64(work[3],159,&prod_hi,&prod_lo);
        uint64_t sum=q1+prod_lo;
        uint64_t carry=(sum<q1)?1:0;
        q1=sum;
        q2=prod_hi+carry;
        uint64_t sum0=work[0]+q0;
        uint64_t c0=(sum0<work[0])?1:0;
        uint64_t sum1=work[1]+q1;
        uint64_t c1=(sum1<work[1])?1:0;
        uint64_t s1=sum1+c0;
        uint64_t c2=(s1<sum1)?1:0;
        work[0]=sum0;
        work[1]=s1;
        work[2]=q2+c1+c2;
        work[3]=0;
    }
    humac_u128_t result={0,0};
    result.hi=work[1];
    result.lo=work[0];
    if(result.hi==HUMAC_P128_HI && result.lo>=HUMAC_P128_LO)
    {
        result.hi=0;
        result.lo-=HUMAC_P128_LO;
    }
    return result;
}

static humac_u128_t humac_mulmod_p128(humac_u128_t a,humac_u128_t b)
{
    uint64_t product[4];
    humac_mul128(a.hi,a.lo,b.hi,b.lo,product);
    return humac_reduce_mod_p128(product);
}

static humac_u128_t humac_addmod_p128(humac_u128_t a,humac_u128_t b)
{
    uint64_t limbs[4];
    uint64_t low=a.lo+b.lo;
    uint64_t carry=(low<a.lo)?1:0;
    uint64_t high=a.hi+b.hi;
    uint64_t high_carry=(high<a.hi)?1:0;
    uint64_t high_sum=high+carry;
    if(high_sum<high)
    {
        high_carry++;
    }
    limbs[0]=low;
    limbs[1]=high_sum;
    limbs[2]=high_carry;
    limbs[3]=0;
    return humac_reduce_mod_p128(limbs);
}

static humac_u128_t humac_sub_small_p128(humac_u128_t value,uint64_t small)
{
    if(value.lo<small)
    {
        value.lo=value.lo-small;
        value.hi--;
    }
    else
    {
        value.lo-=small;
    }
    return value;
}

static bool humac_u128_ge(humac_u128_t a,humac_u128_t b)
{
    if(a.hi!=b.hi)
    {
        return a.hi>b.hi;
    }
    return a.lo>=b.lo;
}

static humac_u128_t humac_poly128_step(humac_u128_t y,humac_u128_t k,humac_u128_t m)
{
    const humac_u128_t maxword={HUMAC_MAXWORD128_HI,0};
    const humac_u128_t marker={HUMAC_P128_HI,HUMAC_P128_LO-1};
    if(humac_u128_ge(m,maxword))
    {
        y=humac_addmod_p128(humac_mulmod_p128(k,y),marker);
        y=humac_addmod_p128(humac_mulmod_p128(k,y),humac_sub_small_p128(m,159));
    }
    else
    {
        y=humac_addmod_p128(humac_mulmod_p128(k,y),m);
    }
    return y;
}

static humac_u128_t humac_load_be128(const uint8_t *input)
{
    humac_u128_t value;
    value.hi=humac_load_be64(input);
    value.lo=humac_load_be64(input+8);
    return value;
}

static void humac_store_be128(humac_u128_t value,uint8_t *output)
{
    humac_store_be64(value.hi,output);
    humac_store_be64(value.lo,output+8);
}

static void humac_kdf(const haes_key_t *key,uint64_t index,size_t numbytes,uint8_t *output)
{
    uint8_t block[16];
    size_t offset=0;
    uint64_t counter=1;
    while(offset<numbytes)
    {
        memset(block,0,sizeof(block));
        humac_store_be64(index,block);
        humac_store_be64(counter,block+8);
        haes_encrypt(block,block,key);
        size_t copy=numbytes-offset;
        if(copy>sizeof(block))
        {
            copy=sizeof(block);
        }
        memcpy(output+offset,block,copy);
        offset+=copy;
        counter++;
    }
    hsecure_zero(block,sizeof(block));
}

static uint64_t humac_hash_chunk(const uint8_t *chunk,size_t chunk_length,const uint8_t *l1_key,uint64_t bitlength)
{
    uint8_t block[1024];
    size_t padded_length=0;
    if(chunk_length>0)
    {
        padded_length=((chunk_length+31)/32)*32;
        memset(block,0,sizeof(block));
        memcpy(block,chunk,chunk_length);
    }
    else
    {
        padded_length=32;
        memset(block,0,sizeof(block));
    }
    size_t words=padded_length/4;
    uint64_t nh=0;
    for(size_t i=0; i<words; i+=8)
    {
        for(size_t j=0; j<4; j++)
        {
            uint32_t m0=humac_load_le32(block+(i+j)*4);
            uint32_t k0=humac_load_be32(l1_key+(i+j)*4);
            uint32_t m1=humac_load_le32(block+(i+j+4)*4);
            uint32_t k1=humac_load_be32(l1_key+(i+j+4)*4);
            uint32_t left=m0+k0;
            uint32_t right=m1+k1;
            nh+=(uint64_t)left*(uint64_t)right;
        }
    }
    hsecure_zero(block,sizeof(block));
    return nh+bitlength;
}

typedef struct
{
    uint64_t k64;
    humac_u128_t k128;
} humac_l2_key_t;

static humac_l2_key_t humac_l2_key_parse(const uint8_t *key)
{
    humac_l2_key_t parsed;
    parsed.k64=humac_load_be64(key)&0x01FFFFFF01FFFFFFULL;
    uint8_t masked[16];
    memcpy(masked,key+8,16);
    for(size_t i=0; i<16; i+=4)
    {
        masked[i]&=0x01;
    }
    parsed.k128=humac_load_be128(masked);
    hsecure_zero(masked,sizeof(masked));
    return parsed;
}

typedef struct
{
    bool use128;
    bool split_done;
    uint64_t y64;
    humac_u128_t y128;
    uint8_t pending[16];
    size_t pending_length;
    uint64_t words_fed;
} humac_l2_state_t;

static void humac_l2_stream128(humac_l2_state_t *state,const uint8_t *data,size_t length,const humac_l2_key_t *key)
{
    size_t offset=0;
    while(offset<length)
    {
        size_t copy=16-state->pending_length;
        if(copy>length-offset)
        {
            copy=length-offset;
        }
        memcpy(state->pending+state->pending_length,data+offset,copy);
        state->pending_length+=copy;
        offset+=copy;
        if(state->pending_length==16)
        {
            humac_u128_t word=humac_load_be128(state->pending);
            state->y128=humac_poly128_step(state->y128,key->k128,word);
            state->pending_length=0;
        }
    }
}

static void humac_l2_begin(humac_l2_state_t *state,uint64_t total_words)
{
    memset(state,0,sizeof(*state));
    state->y64=1;
    state->y128.hi=0;
    state->y128.lo=1;
    state->use128=(total_words>16384);
}

static void humac_l2_feed_word(humac_l2_state_t *state,uint64_t word,const humac_l2_key_t *key)
{
    if(!state->use128)
    {
        state->y64=humac_poly64_step(state->y64,key->k64,word);
        return;
    }
    if(!state->split_done)
    {
        state->y64=humac_poly64_step(state->y64,key->k64,word);
        state->words_fed++;
        if(state->words_fed==16384)
        {
            state->split_done=true;
            /* POLY128首个16字节字为uint2str(y64,16)，即高64位为0、低64位为y64。 */
            humac_u128_t first_word={0,state->y64};
            state->y128.hi=0;
            state->y128.lo=1;
            state->y128=humac_poly128_step(state->y128,key->k128,first_word);
            state->pending_length=0;
        }
        return;
    }
    uint8_t bytes[8];
    humac_store_be64(word,bytes);
    humac_l2_stream128(state,bytes,8,key);
}

static void humac_l2_finish(humac_l2_state_t *state,uint8_t output[16],const humac_l2_key_t *key)
{
    if(!state->use128)
    {
        memset(output,0,8);
        humac_store_be64(state->y64,output+8);
        return;
    }
    if(!state->split_done)
    {
        humac_u128_t first_word={0,state->y64};
        state->y128.hi=0;
        state->y128.lo=1;
        state->y128=humac_poly128_step(state->y128,key->k128,first_word);
        state->pending_length=0;
    }
    uint8_t marker[1]={0x80};
    humac_l2_stream128(state,marker,1,key);
    if(state->pending_length!=0)
    {
        uint8_t zeroes[16]={0};
        humac_l2_stream128(state,zeroes,16-state->pending_length,key);
    }
    humac_store_be128(state->y128,output);
}

static void humac_l1_to_l2(const uint8_t *message,size_t message_length,const uint8_t *l1_key,const uint8_t *l2_key,uint8_t output[16])
{
    size_t chunks=(message_length==0)?1:((message_length+1023)/1024);
    if(chunks==1)
    {
        uint64_t len=(uint64_t)message_length*8;
        uint64_t word=humac_hash_chunk(message,message_length,l1_key,len);
        memset(output,0,8);
        humac_store_be64(word,output+8);
        return;
    }
    humac_l2_key_t key=humac_l2_key_parse(l2_key);
    humac_l2_state_t state;
    humac_l2_begin(&state,(uint64_t)chunks);
    size_t offset=0;
    for(size_t index=0; index<chunks; index++)
    {
        size_t remaining=message_length-offset;
        size_t chunk_length=(remaining>1024)?1024:remaining;
        uint64_t bitlength=(index+1==chunks)?((uint64_t)chunk_length*8):((uint64_t)1024*8);
        uint64_t word=humac_hash_chunk(message+offset,chunk_length,l1_key,bitlength);
        humac_l2_feed_word(&state,word,&key);
        offset+=chunk_length;
    }
    humac_l2_finish(&state,output,&key);
    hsecure_zero(&state,sizeof(state));
    hsecure_zero(&key,sizeof(key));
}

static void humac_l3_hash(const uint8_t *k1,const uint8_t *k2,const uint8_t input[16],uint8_t output[4])
{
    uint64_t y=0;
    for(size_t i=0; i<8; i++)
    {
        uint32_t m=((uint32_t)input[i*2]<<8)|input[i*2+1];
        uint64_t k=humac_load_be64(k1+i*8)%HUMAC_P36;
        y=(y+(uint64_t)m*k)%HUMAC_P36;
    }
    uint32_t low=(uint32_t)y;
    humac_store_be32(low,output);
    for(size_t i=0; i<4; i++)
    {
        output[i]^=k2[i];
    }
}

int humac_set_key(humac_context_t *ctx,const uint8_t *key,size_t key_length)
{
    if(ctx==NULL || key==NULL || key_length!=HUMAC_KEY_SIZE)
    {
        return -1;
    }
    memset(ctx,0,sizeof(*ctx));
    haes_key_t key_schedule;
    if(haes_set_encrypt_key(key,128,&key_schedule)!=0)
    {
        hsecure_zero(&key_schedule,sizeof(key_schedule));
        return -1;
    }
    uint8_t pdf_key[16];
    humac_kdf(&key_schedule,0,16,pdf_key);
    if(haes_set_encrypt_key(pdf_key,128,&ctx->pdf_key)!=0)
    {
        hsecure_zero(&key_schedule,sizeof(key_schedule));
        hsecure_zero(pdf_key,sizeof(pdf_key));
        hsecure_zero(ctx,sizeof(*ctx));
        return -1;
    }
    humac_kdf(&key_schedule,1,sizeof(ctx->l1_key),ctx->l1_key);
    humac_kdf(&key_schedule,2,sizeof(ctx->l2_key),ctx->l2_key);
    humac_kdf(&key_schedule,3,sizeof(ctx->l3_key1),ctx->l3_key1);
    humac_kdf(&key_schedule,4,sizeof(ctx->l3_key2),ctx->l3_key2);
    hsecure_zero(&key_schedule,sizeof(key_schedule));
    hsecure_zero(pdf_key,sizeof(pdf_key));
    return 0;
}

int humac_generate(const humac_context_t *ctx,const uint8_t *nonce,size_t nonce_length,const uint8_t *message,size_t message_length,uint8_t *tag,size_t tag_length)
{
    if(ctx==NULL || nonce==NULL || nonce_length==0 || nonce_length>HUMAC_NONCE_MAX_SIZE || tag==NULL)
    {
        return -1;
    }
    if(message==NULL && message_length>0)
    {
        return -1;
    }
    if(tag_length!=4 && tag_length!=8 && tag_length!=12 && tag_length!=16)
    {
        return -1;
    }
    size_t iterations=tag_length/4;
    uint8_t uhash[16];
    memset(uhash,0,sizeof(uhash));
    for(size_t i=0; i<iterations; i++)
    {
        uint8_t b[16];
        humac_l1_to_l2(message,message_length,ctx->l1_key+i*16,ctx->l2_key+i*24,b);
        humac_l3_hash(ctx->l3_key1+i*64,ctx->l3_key2+i*4,b,uhash+i*4);
        hsecure_zero(b,sizeof(b));
    }
    /* PDF */
    uint8_t masked_nonce[16];
    memset(masked_nonce,0,sizeof(masked_nonce));
    memcpy(masked_nonce,nonce,nonce_length);
    size_t subkey_index=0;
    if(tag_length==4 || tag_length==8)
    {
        uint64_t nonce_value=0;
        for(size_t i=0; i<nonce_length; i++)
        {
            nonce_value=(nonce_value<<8)|nonce[i];
        }
        subkey_index=(size_t)(nonce_value%(16/tag_length));
        uint64_t index_bytes=subkey_index;
        for(size_t i=0; i<nonce_length; i++)
        {
            size_t shift=(nonce_length-1-i)*8;
            uint8_t byte=(shift<64)?(uint8_t)(index_bytes>>shift):0;
            masked_nonce[i]^=byte;
        }
    }
    uint8_t pad[16];
    haes_encrypt(masked_nonce,pad,&ctx->pdf_key);
    const uint8_t *selected_pad=pad+subkey_index*tag_length;
    for(size_t i=0; i<tag_length; i++)
    {
        tag[i]=uhash[i]^selected_pad[i];
    }
    hsecure_zero(masked_nonce,sizeof(masked_nonce));
    hsecure_zero(pad,sizeof(pad));
    hsecure_zero(uhash,sizeof(uhash));
    return 0;
}

int humac_verify(const humac_context_t *ctx,const uint8_t *nonce,size_t nonce_length,const uint8_t *message,size_t message_length,const uint8_t *tag,size_t tag_length)
{
    if(tag==NULL)
    {
        return -1;
    }
    uint8_t expected[16];
    int ret=humac_generate(ctx,nonce,nonce_length,message,message_length,expected,tag_length);
    if(ret!=0)
    {
        return ret;
    }
    int mismatch=hconstant_time_memcmp(expected,tag,tag_length);
    hsecure_zero(expected,sizeof(expected));
    return mismatch!=0?-1:0;
}

static int humac_compute_size(const uint8_t key[HUMAC_KEY_SIZE],const uint8_t *nonce,size_t nonce_length,const uint8_t *message,size_t message_length,uint8_t *tag,size_t tag_length)
{
    if(key==NULL)
    {
        return -1;
    }
    humac_context_t ctx;
    int ret=humac_set_key(&ctx,key,HUMAC_KEY_SIZE);
    if(ret==0)
    {
        ret=humac_generate(&ctx,nonce,nonce_length,message,message_length,tag,tag_length);
    }
    hsecure_zero(&ctx,sizeof(ctx));
    return ret;
}

int humac_32(const uint8_t key[HUMAC_KEY_SIZE],const uint8_t *nonce,size_t nonce_length,const uint8_t *message,size_t message_length,uint8_t tag[HUMAC_TAG32_SIZE])
{
    return humac_compute_size(key,nonce,nonce_length,message,message_length,tag,4);
}

int humac_64(const uint8_t key[HUMAC_KEY_SIZE],const uint8_t *nonce,size_t nonce_length,const uint8_t *message,size_t message_length,uint8_t tag[HUMAC_TAG64_SIZE])
{
    return humac_compute_size(key,nonce,nonce_length,message,message_length,tag,8);
}

int humac_96(const uint8_t key[HUMAC_KEY_SIZE],const uint8_t *nonce,size_t nonce_length,const uint8_t *message,size_t message_length,uint8_t tag[HUMAC_TAG96_SIZE])
{
    return humac_compute_size(key,nonce,nonce_length,message,message_length,tag,12);
}

int humac_128(const uint8_t key[HUMAC_KEY_SIZE],const uint8_t *nonce,size_t nonce_length,const uint8_t *message,size_t message_length,uint8_t tag[HUMAC_TAG128_SIZE])
{
    return humac_compute_size(key,nonce,nonce_length,message,message_length,tag,16);
}

#undef HUMAC_P64
#undef HUMAC_MAXWORD64
#undef HUMAC_P36
#undef HUMAC_P128_HI
#undef HUMAC_P128_LO
#undef HUMAC_MAXWORD128_HI
