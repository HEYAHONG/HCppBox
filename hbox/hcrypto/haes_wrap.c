/***************************************************************
 * Name:      haes_wrap.c
 * Purpose:   实现AES密钥包装接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "haes.h"
#include "hconstanttime.h"
#include "hsecurezero.h"

/*
 * AES密钥包装（RFC 3394 / RFC 5649）
 */

static void haes_wrap_put64(uint8_t *out,uint64_t value)
{
    for(size_t i=0; i<8; i++)
    {
        out[7-i]=(uint8_t)(value>>(i*8));
    }
}

static uint64_t haes_wrap_get64(const uint8_t *in)
{
    uint64_t value=0;
    for(size_t i=0; i<8; i++)
    {
        value=(value<<8)|in[i];
    }
    return value;
}

static int haes_wrap_set_key(const uint8_t *kek,const int bits,haes_key_t *enc,haes_key_t *dec)
{
    if((kek==NULL) || (enc==NULL) || (dec==NULL) || ((bits!=128) && (bits!=192) && (bits!=256)))
    {
        return -1;
    }
    if((haes_set_encrypt_key(kek,bits,enc)!=0) || (haes_set_decrypt_key(kek,bits,dec)!=0))
    {
        hsecure_zero(enc,sizeof(*enc));
        hsecure_zero(dec,sizeof(*dec));
        return -1;
    }
    return 0;
}

static int haes_wrap_core(const uint8_t *kek,const int bits,const uint8_t *in,const size_t in_length,uint8_t *out,const uint8_t iv[8],bool pad)
{
    if((in==NULL) || (out==NULL))
    {
        return -1;
    }
    const size_t n=pad?((in_length+7)/8):(in_length/8);
    if((!pad && ((in_length<16) || ((in_length%8)!=0))) || (pad && (in_length==0)) || (n<1))
    {
        return -1;
    }
#if SIZE_MAX > 0xFFFFFFFFu
    if(pad && (in_length>0xFFFFFFFFu))
    {
        return -1;
    }
#endif
    haes_key_t enc;
    haes_key_t dec;
    if(haes_wrap_set_key(kek,bits,&enc,&dec)!=0)
    {
        return -1;
    }

    uint8_t a[8];
    memcpy(a,iv,8);
    uint8_t *r=out+8;
    if(pad)
    {
        uint8_t block[8]= {0};
        for(size_t i=0; i<n; i++)
        {
            memset(block,0,8);
            size_t count=in_length-i*8;
            if(count>8)
            {
                count=8;
            }
            memcpy(block,in+i*8,count);
            memcpy(r+i*8,block,8);
        }
    }
    else
    {
        memcpy(r,in,in_length);
    }

    if(pad && (n==1))
    {
        uint8_t block[HAES_BLOCK_SIZE];
        memcpy(block,a,8);
        memcpy(block+8,r,8);
        haes_encrypt(block,block,&enc);
        memcpy(out,block,HAES_BLOCK_SIZE);
        hsecure_zero(block,sizeof(block));
        hsecure_zero(a,sizeof(a));
        hsecure_zero(&enc,sizeof(enc));
        hsecure_zero(&dec,sizeof(dec));
        return 0;
    }
    else
    {
        for(size_t j=0; j<6; j++)
        {
            for(size_t i=0; i<n; i++)
            {
                uint8_t block[HAES_BLOCK_SIZE];
                memcpy(block,a,8);
                memcpy(block+8,r+i*8,8);
                haes_encrypt(block,block,&enc);
                uint64_t t=(uint64_t)n*j+(i+1);
                memcpy(a,block,8);
                uint64_t a_value=haes_wrap_get64(a)^t;
                haes_wrap_put64(a,a_value);
                memcpy(r+i*8,block+8,8);
                hsecure_zero(block,sizeof(block));
            }
        }
    }
    memcpy(out,a,8);
    hsecure_zero(a,sizeof(a));
    hsecure_zero(&enc,sizeof(enc));
    hsecure_zero(&dec,sizeof(dec));
    return 0;
}

int haes_wrap_key(const uint8_t *kek,const int bits,const uint8_t *in,const size_t in_length,uint8_t *out,size_t *out_length)
{
    static const uint8_t iv[8]= {0xA6,0xA6,0xA6,0xA6,0xA6,0xA6,0xA6,0xA6};
    int result=haes_wrap_core(kek,bits,in,in_length,out,iv,false);
    if((result==0) && (out_length!=NULL))
    {
        *out_length=in_length+8;
    }
    return result;
}

int haes_wrap_pad_key(const uint8_t *kek,const int bits,const uint8_t *in,const size_t in_length,uint8_t *out,size_t *out_length)
{
    if((in==NULL) || (in_length>(SIZE_MAX-8)))
    {
        return -1;
    }
    uint8_t iv[8];
    haes_wrap_put64(iv,0xA65959A600000000ULL|(uint64_t)(uint32_t)in_length);
    int result=haes_wrap_core(kek,bits,in,in_length,out,iv,true);
    if((result==0) && (out_length!=NULL))
    {
        *out_length=8+((in_length+7)/8)*8;
    }
    hsecure_zero(iv,sizeof(iv));
    return result;
}

static int haes_unwrap_core(const uint8_t *kek,const int bits,const uint8_t *in,const size_t in_length,uint8_t *out,bool pad,size_t *out_length)
{
    if((in==NULL) || (out==NULL) || (out_length==NULL))
    {
        return -1;
    }
    if((in_length<16) || ((in_length%8)!=0))
    {
        return -1;
    }
    const size_t n=(in_length/8)-1;
    if((n<1) || ((!pad) && (n<2)))
    {
        return -1;
    }
    haes_key_t enc;
    haes_key_t dec;
    if(haes_wrap_set_key(kek,bits,&enc,&dec)!=0)
    {
        return -1;
    }

    uint8_t a[8];
    memcpy(a,in,8);
    const uint8_t *r=in+8;
    if(pad && (n==1))
    {
        uint8_t block[HAES_BLOCK_SIZE];
        memcpy(block,in,HAES_BLOCK_SIZE);
        haes_decrypt(block,block,&dec);
        memcpy(a,block,8);
        memcpy(out,block+8,8);
        hsecure_zero(block,sizeof(block));
    }
    else
    {
        memcpy(out,r,n*8);
        for(size_t j=6; j>0; j--)
        {
            for(size_t i=n; i>0; i--)
            {
                uint64_t t=(uint64_t)n*(j-1)+i;
                uint8_t block[HAES_BLOCK_SIZE];
                haes_wrap_put64(block,haes_wrap_get64(a)^t);
                memcpy(block+8,out+(i-1)*8,8);
                haes_decrypt(block,block,&dec);
                memcpy(a,block,8);
                memcpy(out+(i-1)*8,block+8,8);
                hsecure_zero(block,sizeof(block));
            }
        }
    }

    int result=0;
    if(!pad)
    {
        static const uint8_t expected[8]= {0xA6,0xA6,0xA6,0xA6,0xA6,0xA6,0xA6,0xA6};
        if(hconstant_time_memcmp(a,expected,8)!=0)
        {
            result=-1;
        }
        if(result==0)
        {
            *out_length=n*8;
        }
    }
    else
    {
        uint32_t aiv_high=((uint32_t)a[0]<<24)|((uint32_t)a[1]<<16)|((uint32_t)a[2]<<8)|a[3];
        uint32_t mli=((uint32_t)a[4]<<24)|((uint32_t)a[5]<<16)|((uint32_t)a[6]<<8)|a[7];
        if((aiv_high!=0xA65959A6u) || (mli==0) || (mli>(uint32_t)(n*8)) || (mli<=((uint32_t)(n-1)*8)))
        {
            result=-1;
        }
        else
        {
            for(size_t i=mli; i<n*8; i++)
            {
                if(out[i]!=0)
                {
                    result=-1;
                }
            }
            if(result==0)
            {
                *out_length=mli;
            }
        }
    }
    if(result!=0)
    {
        hsecure_zero(out,n*8);
    }
    hsecure_zero(a,sizeof(a));
    hsecure_zero(&enc,sizeof(enc));
    hsecure_zero(&dec,sizeof(dec));
    return result;
}

int haes_unwrap_key(const uint8_t *kek,const int bits,const uint8_t *in,const size_t in_length,uint8_t *out,size_t *out_length)
{
    return haes_unwrap_core(kek,bits,in,in_length,out,false,out_length);
}

int haes_unwrap_pad_key(const uint8_t *kek,const int bits,const uint8_t *in,const size_t in_length,uint8_t *out,size_t *out_length)
{
    return haes_unwrap_core(kek,bits,in,in_length,out,true,out_length);
}
