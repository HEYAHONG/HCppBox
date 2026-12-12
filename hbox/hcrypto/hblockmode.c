/* 内部分组密码工作模式实现(CTR/CFB128/OFB)。 */
#include "hblockmode.h"
#include "string.h"

static void hblockmode_inc_be(uint8_t *counter,size_t block_size)
{
    for(size_t i=block_size; i>0; i--)
    {
        counter[i-1]++;
        if(counter[i-1]!=0)
        {
            break;
        }
    }
}

bool hblockmode_ctr(const void *ctx,hblockmode_encrypt_block_t encrypt_block,size_t block_size,uint8_t *counter,const uint8_t *in,uint8_t *out,size_t length)
{
    if(ctx==NULL || encrypt_block==NULL || counter==NULL || in==NULL || out==NULL)
    {
        return false;
    }
    if(block_size==0 || block_size>HBLOCKMODE_MAX_BLOCK_SIZE)
    {
        return false;
    }
    uint8_t keystream[HBLOCKMODE_MAX_BLOCK_SIZE]= {0};
    size_t offset=0;
    bool ok=true;
    while(offset<length)
    {
        if(!encrypt_block(ctx,counter,keystream))
        {
            ok=false;
            break;
        }
        size_t block_length=length-offset;
        if(block_length>block_size)
        {
            block_length=block_size;
        }
        for(size_t i=0; i<block_length; i++)
        {
            out[offset+i]=in[offset+i]^keystream[i];
        }
        hblockmode_inc_be(counter,block_size);
        offset+=block_length;
    }
    memset(keystream,0,sizeof(keystream));
    return ok;
}

bool hblockmode_cfb128(const void *ctx,hblockmode_encrypt_block_t encrypt_block,size_t block_size,uint8_t *ivec,size_t *num,const uint8_t *in,uint8_t *out,size_t length,bool enc)
{
    if(ctx==NULL || encrypt_block==NULL || ivec==NULL || num==NULL || in==NULL || out==NULL)
    {
        return false;
    }
    if(block_size==0 || block_size>HBLOCKMODE_MAX_BLOCK_SIZE || *num>=block_size)
    {
        return false;
    }
    size_t n=*num;
    bool ok=true;
    for(size_t i=0; i<length; i++)
    {
        if(n==0)
        {
            if(!encrypt_block(ctx,ivec,ivec))
            {
                ok=false;
                break;
            }
        }
        if(enc)
        {
            out[i]=in[i]^ivec[n];
            ivec[n]=out[i];
        }
        else
        {
            uint8_t ciphertext=in[i];
            out[i]=ciphertext^ivec[n];
            ivec[n]=ciphertext;
        }
        n++;
        if(n==block_size)
        {
            n=0;
        }
    }
    *num=n;
    return ok;
}

bool hblockmode_ofb(const void *ctx,hblockmode_encrypt_block_t encrypt_block,size_t block_size,uint8_t *ivec,size_t *num,const uint8_t *in,uint8_t *out,size_t length)
{
    if(ctx==NULL || encrypt_block==NULL || ivec==NULL || num==NULL || in==NULL || out==NULL)
    {
        return false;
    }
    if(block_size==0 || block_size>HBLOCKMODE_MAX_BLOCK_SIZE || *num>=block_size)
    {
        return false;
    }
    size_t n=*num;
    bool ok=true;
    for(size_t i=0; i<length; i++)
    {
        if(n==0)
        {
            if(!encrypt_block(ctx,ivec,ivec))
            {
                ok=false;
                break;
            }
        }
        out[i]=in[i]^ivec[n];
        n++;
        if(n==block_size)
        {
            n=0;
        }
    }
    *num=n;
    return ok;
}
