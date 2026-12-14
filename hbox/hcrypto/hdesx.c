/***************************************************************
 * Name:      hdesx.c
 * Purpose:   实现hdesx接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
/* DESX-CBC/ECB，在DES前后增加输入输出白化，兼容OpenSSL DESX。 */
#include "hdesx.h"
#include "hsecurezero.h"
#include "string.h"

int hdesx_set_key(const uint8_t key[HDESX_KEY_SIZE],hdesx_key_t *ctx)
{
    if((key==NULL) || (ctx==NULL))
    {
        return -1;
    }
    if(hdes_set_key(key,&ctx->des)!=0)
    {
        return -1;
    }
    memcpy(ctx->inw,key+8,sizeof(ctx->inw));
    memcpy(ctx->outw,key+16,sizeof(ctx->outw));
    return 0;
}

void hdesx_encrypt_block(const hdesx_key_t *ctx,const uint8_t in[HDESX_BLOCK_SIZE],uint8_t out[HDESX_BLOCK_SIZE])
{
    if((ctx==NULL) || (in==NULL) || (out==NULL))
    {
        return;
    }
    uint8_t block[HDESX_BLOCK_SIZE];
    for(size_t i=0; i<sizeof(block); i++)
    {
        block[i]=in[i]^ctx->inw[i];
    }
    hdes_encrypt_block(&ctx->des,block,block);
    for(size_t i=0; i<sizeof(block); i++)
    {
        out[i]=block[i]^ctx->outw[i];
    }
    hsecure_zero(block,sizeof(block));
}

void hdesx_decrypt_block(const hdesx_key_t *ctx,const uint8_t in[HDESX_BLOCK_SIZE],uint8_t out[HDESX_BLOCK_SIZE])
{
    if((ctx==NULL) || (in==NULL) || (out==NULL))
    {
        return;
    }
    uint8_t block[HDESX_BLOCK_SIZE];
    for(size_t i=0; i<sizeof(block); i++)
    {
        block[i]=in[i]^ctx->outw[i];
    }
    hdes_decrypt_block(&ctx->des,block,block);
    for(size_t i=0; i<sizeof(block); i++)
    {
        out[i]=block[i]^ctx->inw[i];
    }
    hsecure_zero(block,sizeof(block));
}

void hdesx_cbc_encrypt(const hdesx_key_t *ctx,const uint8_t *iv,const uint8_t *in,uint8_t *out,size_t length,bool enc)
{
    (void)hdesx_cbc_encrypt_ex(ctx,iv,in,out,length,enc);
}

int hdesx_cbc_encrypt_ex(const hdesx_key_t *ctx,const uint8_t *iv,const uint8_t *in,uint8_t *out,size_t length,bool enc)
{
    if((ctx==NULL) || (iv==NULL) || ((length%HDESX_BLOCK_SIZE)!=0) || ((length>0) && ((in==NULL) || (out==NULL))))
    {
        return -1;
    }
    uint8_t chain[HDESX_BLOCK_SIZE];
    memcpy(chain,iv,sizeof(chain));
    for(size_t off=0; off<length; off+=HDESX_BLOCK_SIZE)
    {
        uint8_t block[HDESX_BLOCK_SIZE];
        if(enc)
        {
            for(size_t i=0; i<sizeof(block); i++)
            {
                block[i]=in[off+i]^chain[i]^ctx->inw[i];
            }
            hdes_encrypt_block(&ctx->des,block,block);
            for(size_t i=0; i<sizeof(block); i++)
            {
                block[i]^=ctx->outw[i];
            }
            memcpy(out+off,block,sizeof(block));
            memcpy(chain,block,sizeof(chain));
        }
        else
        {
            for(size_t i=0; i<sizeof(block); i++)
            {
                block[i]=in[off+i]^ctx->outw[i];
            }
            hdes_decrypt_block(&ctx->des,block,block);
            for(size_t i=0; i<sizeof(block); i++)
            {
                block[i]^=chain[i]^ctx->inw[i];
            }
            memcpy(chain,in+off,sizeof(chain));
            memcpy(out+off,block,sizeof(block));
        }
        hsecure_zero(block,sizeof(block));
    }
    hsecure_zero(chain,sizeof(chain));
    return 0;
}
