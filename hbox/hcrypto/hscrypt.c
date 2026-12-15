/***************************************************************
 * Name:      hscrypt.c
 * Purpose:   实现scrypt接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hscrypt.h"
#include "hhmac.h"
#include "hsecurezero.h"
#include "../hdefaults.h"
#include "string.h"

/* p*r上限,避免超出PBKDF2的块计数范围 */
#define HSPSCRYPT_PR_MAX ((1u<<30)-1)

static uint32_t hscrypt_load32le(const uint8_t *input)
{
    return ((uint32_t)input[0])
           |((uint32_t)input[1]<<8)
           |((uint32_t)input[2]<<16)
           |((uint32_t)input[3]<<24);
}

static void hscrypt_store32le(uint8_t *output,uint32_t value)
{
    output[0]=(uint8_t)value;
    output[1]=(uint8_t)(value>>8);
    output[2]=(uint8_t)(value>>16);
    output[3]=(uint8_t)(value>>24);
}

static uint32_t hscrypt_rotl32(uint32_t value,uint32_t shift)
{
    return (value<<shift)|(value>>(32-shift));
}

static void hscrypt_salsa20_8(uint32_t state[16])
{
    uint32_t x[16];
    memcpy(x,state,sizeof(x));
    for(size_t i=8; i>0; i-=2)
    {
        x[4]^=hscrypt_rotl32(x[0]+x[12],7);
        x[8]^=hscrypt_rotl32(x[4]+x[0],9);
        x[12]^=hscrypt_rotl32(x[8]+x[4],13);
        x[0]^=hscrypt_rotl32(x[12]+x[8],18);
        x[9]^=hscrypt_rotl32(x[5]+x[1],7);
        x[13]^=hscrypt_rotl32(x[9]+x[5],9);
        x[1]^=hscrypt_rotl32(x[13]+x[9],13);
        x[5]^=hscrypt_rotl32(x[1]+x[13],18);
        x[14]^=hscrypt_rotl32(x[10]+x[6],7);
        x[2]^=hscrypt_rotl32(x[14]+x[10],9);
        x[6]^=hscrypt_rotl32(x[2]+x[14],13);
        x[10]^=hscrypt_rotl32(x[6]+x[2],18);
        x[3]^=hscrypt_rotl32(x[15]+x[11],7);
        x[7]^=hscrypt_rotl32(x[3]+x[15],9);
        x[11]^=hscrypt_rotl32(x[7]+x[3],13);
        x[15]^=hscrypt_rotl32(x[11]+x[7],18);
        x[1]^=hscrypt_rotl32(x[0]+x[3],7);
        x[2]^=hscrypt_rotl32(x[1]+x[0],9);
        x[3]^=hscrypt_rotl32(x[2]+x[1],13);
        x[0]^=hscrypt_rotl32(x[3]+x[2],18);
        x[6]^=hscrypt_rotl32(x[5]+x[4],7);
        x[7]^=hscrypt_rotl32(x[6]+x[5],9);
        x[4]^=hscrypt_rotl32(x[7]+x[6],13);
        x[5]^=hscrypt_rotl32(x[4]+x[7],18);
        x[11]^=hscrypt_rotl32(x[10]+x[9],7);
        x[8]^=hscrypt_rotl32(x[11]+x[10],9);
        x[9]^=hscrypt_rotl32(x[8]+x[11],13);
        x[10]^=hscrypt_rotl32(x[9]+x[8],18);
        x[12]^=hscrypt_rotl32(x[15]+x[14],7);
        x[13]^=hscrypt_rotl32(x[12]+x[15],9);
        x[14]^=hscrypt_rotl32(x[13]+x[12],13);
        x[15]^=hscrypt_rotl32(x[14]+x[13],18);
    }
    for(size_t i=0; i<16; i++)
    {
        state[i]+=x[i];
    }
    hsecure_zero(x,sizeof(x));
}

static void hscrypt_blockmix(uint32_t *output,const uint32_t *input,uint32_t r)
{
    uint32_t x[16];
    memcpy(x,input+(2u*r-1)*16,sizeof(x));
    for(uint32_t i=0; i<2u*r; i++)
    {
        for(size_t j=0; j<16; j++)
        {
            x[j]^=input[i*16+j];
        }
        hscrypt_salsa20_8(x);
        memcpy(output+((size_t)(i/2)+(i&1)*(size_t)r)*16,x,sizeof(x));
    }
    hsecure_zero(x,sizeof(x));
}

static void hscrypt_romix(uint8_t *block,uint32_t r,uint64_t N,uint32_t *x,uint32_t *t,uint32_t *v)
{
    size_t words=(size_t)32*r;
    for(size_t i=0; i<words; i++)
    {
        v[i]=hscrypt_load32le(block+4*i);
    }
    for(uint64_t i=1; i<N; i++)
    {
        hscrypt_blockmix(v+(size_t)i*words,v+(size_t)(i-1)*words,r);
    }
    hscrypt_blockmix(x,v+(size_t)(N-1)*words,r);
    for(uint64_t i=0; i<N; i++)
    {
        uint64_t j=(uint64_t)x[16*(2u*r-1)]%N;
        for(size_t k=0; k<words; k++)
        {
            t[k]=x[k]^v[(size_t)j*words+k];
        }
        hscrypt_blockmix(x,t,r);
    }
    for(size_t i=0; i<words; i++)
    {
        hscrypt_store32le(block+4*i,x[i]);
    }
}

static int hscrypt_pbkdf2_sha256(const uint8_t *password,size_t password_length,const uint8_t *salt,size_t salt_length,uint32_t iterations,uint8_t *output,size_t output_length)
{
    uint8_t u[32];
    uint8_t t[32];
    size_t offset=0;
    uint32_t block=1;
    int ret=0;
    while(offset<output_length)
    {
        uint8_t counter[4]=
        {
            (uint8_t)(block>>24),
            (uint8_t)(block>>16),
            (uint8_t)(block>>8),
            (uint8_t)block
        };
        hhmac_sha2_sha256_context_t ctx;
        ret=hhmac_sha2_sha256_starts(&ctx,password,password_length);
        if(ret==0)
        {
            ret=hhmac_sha2_sha256_update(&ctx,salt,salt_length);
        }
        if(ret==0)
        {
            ret=hhmac_sha2_sha256_update(&ctx,counter,sizeof(counter));
        }
        if(ret==0)
        {
            ret=hhmac_sha2_sha256_finish(&ctx);
        }
        if(ret!=0)
        {
            hsecure_zero(&ctx,sizeof(ctx));
            break;
        }
        memcpy(u,ctx.hash_result,sizeof(u));
        hsecure_zero(&ctx,sizeof(ctx));
        memcpy(t,u,sizeof(t));

        for(uint32_t i=1; i<iterations; i++)
        {
            ret=hhmac_sha2_sha256_starts(&ctx,password,password_length);
            if(ret==0)
            {
                ret=hhmac_sha2_sha256_update(&ctx,u,sizeof(u));
            }
            if(ret==0)
            {
                ret=hhmac_sha2_sha256_finish(&ctx);
            }
            if(ret!=0)
            {
                hsecure_zero(&ctx,sizeof(ctx));
                break;
            }
            memcpy(u,ctx.hash_result,sizeof(u));
            hsecure_zero(&ctx,sizeof(ctx));
            for(size_t j=0; j<sizeof(t); j++)
            {
                t[j]^=u[j];
            }
        }
        if(ret!=0)
        {
            break;
        }

        size_t copy_length=output_length-offset;
        if(copy_length>sizeof(t))
        {
            copy_length=sizeof(t);
        }
        memcpy(output+offset,t,copy_length);
        offset+=copy_length;
        block++;
    }
    hsecure_zero(u,sizeof(u));
    hsecure_zero(t,sizeof(t));
    return ret;
}

int hscrypt(const uint8_t *password,size_t password_length,const uint8_t *salt,size_t salt_length,uint64_t N,uint32_t r,uint32_t p,uint8_t *output,size_t output_length)
{
    if((password==NULL)&&(password_length!=0))
    {
        return -1;
    }
    if((salt==NULL)&&(salt_length!=0))
    {
        return -1;
    }
    if((output==NULL)||(output_length==0)||(output_length>HSPSCRYPT_MAX_OUTPUT_LENGTH))
    {
        return -1;
    }
    if((N<2)||((N&(N-1))!=0)||(N>HSPSCRYPT_MAX_N))
    {
        return -1;
    }
    if((r==0)||(p==0))
    {
        return -1;
    }
    if((uint64_t)p>((uint64_t)HSPSCRYPT_PR_MAX/(uint64_t)r))
    {
        return -1;
    }
    /*N必须小于2^(16*r),避免哈希块地址溢出*/
    if((16u*r<=63)&&(N>=(((uint64_t)1)<<(16u*r))))
    {
        return -1;
    }

    uint64_t b_length=(uint64_t)128*r*p;
    uint64_t total_length=(uint64_t)128*r*(N+p+2);
    if(total_length>HSPSCRYPT_MAX_MEMORY)
    {
        return -1;
    }
#if SIZE_MAX < UINT64_MAX
    if(total_length>(uint64_t)SIZE_MAX)
    {
        return -1;
    }
#endif

    uint8_t *buffer=(uint8_t *)hmalloc((size_t)total_length);
    if(buffer==NULL)
    {
        return -1;
    }
    memset(buffer,0,(size_t)total_length);
    uint8_t *b=buffer;
    uint32_t *v=(uint32_t *)(buffer+b_length);
    uint32_t *x=v+(size_t)32*r*N;
    uint32_t *t=x+(size_t)32*r;

    int ret=hscrypt_pbkdf2_sha256(password,password_length,salt,salt_length,1,b,(size_t)b_length);
    for(uint32_t i=0; (ret==0)&&(i<p); i++)
    {
        hscrypt_romix(b+128u*(size_t)r*i,r,N,x,t,v);
    }
    if(ret==0)
    {
        ret=hscrypt_pbkdf2_sha256(password,password_length,b,(size_t)b_length,1,output,output_length);
    }

    hsecure_zero(buffer,(size_t)total_length);
    hfree(buffer);
    if(ret!=0)
    {
        hsecure_zero(output,output_length);
        return -1;
    }
    return 0;
}
