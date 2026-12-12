/***************************************************************
 * Name:      haes_cts.c
 * Purpose:   实现AES-CBC-CTS接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "haes.h"
#include "hsecurezero.h"

/*
 * AES-CBC-CTS（NIST SP 800-38A Addendum CS1/CS2/CS3）
 */

static void haes_cts_xor(uint8_t *out,const uint8_t *a,const uint8_t *b)
{
    for(size_t i=0; i<HAES_BLOCK_SIZE; i++)
    {
        out[i]=(uint8_t)(a[i]^b[i]);
    }
}

static void haes_cts_cbc_decrypt_prefix(const uint8_t *in,uint8_t *out,size_t blocks,const haes_key_t *key,const uint8_t iv[HAES_BLOCK_SIZE],uint8_t prev[HAES_BLOCK_SIZE])
{
    memcpy(prev,iv,HAES_BLOCK_SIZE);
    for(size_t i=0; i<blocks; i++)
    {
        uint8_t ciphertext[HAES_BLOCK_SIZE];
        memcpy(ciphertext,in+i*HAES_BLOCK_SIZE,HAES_BLOCK_SIZE);
        uint8_t block[HAES_BLOCK_SIZE];
        haes_decrypt(ciphertext,block,key);
        haes_cts_xor(out+i*HAES_BLOCK_SIZE,block,prev);
        memcpy(prev,ciphertext,HAES_BLOCK_SIZE);
        hsecure_zero(ciphertext,sizeof(ciphertext));
        hsecure_zero(block,sizeof(block));
    }
}

int haes_cbc_cts_encrypt(const uint8_t *in,uint8_t *out,const size_t length,const haes_key_t *key,const uint8_t iv[HAES_BLOCK_SIZE],haes_cts_mode_t mode)
{
    if((in==NULL) || (out==NULL) || (key==NULL) || (iv==NULL) || (length<HAES_BLOCK_SIZE))
    {
        return -1;
    }
    if((mode!=HAES_CTS_CS1) && (mode!=HAES_CTS_CS2) && (mode!=HAES_CTS_CS3))
    {
        return -1;
    }

    const size_t blocks=length/HAES_BLOCK_SIZE;
    const size_t remainder=length%HAES_BLOCK_SIZE;

    if(remainder==0)
    {
        uint8_t chain[HAES_BLOCK_SIZE];
        memcpy(chain,iv,HAES_BLOCK_SIZE);
        haes_cbc_encrypt(in,out,length,key,chain,true);
        if((mode==HAES_CTS_CS3) && (blocks>=2))
        {
            uint8_t tmp[HAES_BLOCK_SIZE];
            memcpy(tmp,out+(blocks-2)*HAES_BLOCK_SIZE,HAES_BLOCK_SIZE);
            memcpy(out+(blocks-2)*HAES_BLOCK_SIZE,out+(blocks-1)*HAES_BLOCK_SIZE,HAES_BLOCK_SIZE);
            memcpy(out+(blocks-1)*HAES_BLOCK_SIZE,tmp,HAES_BLOCK_SIZE);
            hsecure_zero(tmp,sizeof(tmp));
        }
        hsecure_zero(chain,sizeof(chain));
        return 0;
    }

    const size_t prefix_blocks=blocks-1;
    uint8_t chain[HAES_BLOCK_SIZE];
    memcpy(chain,iv,HAES_BLOCK_SIZE);
    if(prefix_blocks>0)
    {
        haes_cbc_encrypt(in,out,prefix_blocks*HAES_BLOCK_SIZE,key,chain,true);
    }

    uint8_t block[HAES_BLOCK_SIZE];
    haes_cts_xor(block,in+prefix_blocks*HAES_BLOCK_SIZE,chain);
    uint8_t x[HAES_BLOCK_SIZE];
    haes_encrypt(block,x,key);

    uint8_t padded[HAES_BLOCK_SIZE]= {0};
    memcpy(padded,in+length-remainder,remainder);
    haes_cts_xor(padded,padded,x);
    uint8_t y[HAES_BLOCK_SIZE];
    haes_encrypt(padded,y,key);

    uint8_t *last=out+prefix_blocks*HAES_BLOCK_SIZE;
    if(mode==HAES_CTS_CS1)
    {
        memcpy(last,x,remainder);
        memcpy(last+remainder,y,HAES_BLOCK_SIZE);
    }
    else
    {
        memcpy(last,y,HAES_BLOCK_SIZE);
        memcpy(last+HAES_BLOCK_SIZE,x,remainder);
    }

    hsecure_zero(chain,sizeof(chain));
    hsecure_zero(block,sizeof(block));
    hsecure_zero(x,sizeof(x));
    hsecure_zero(padded,sizeof(padded));
    hsecure_zero(y,sizeof(y));
    return 0;
}

int haes_cbc_cts_decrypt(const uint8_t *in,uint8_t *out,const size_t length,const haes_key_t *key,const uint8_t iv[HAES_BLOCK_SIZE],haes_cts_mode_t mode)
{
    if((in==NULL) || (out==NULL) || (key==NULL) || (iv==NULL) || (length<HAES_BLOCK_SIZE))
    {
        return -1;
    }
    if((mode!=HAES_CTS_CS1) && (mode!=HAES_CTS_CS2) && (mode!=HAES_CTS_CS3))
    {
        return -1;
    }

    const size_t blocks=length/HAES_BLOCK_SIZE;
    const size_t remainder=length%HAES_BLOCK_SIZE;

    if(remainder==0)
    {
        if((mode==HAES_CTS_CS3) && (blocks>=2))
        {
            const size_t prefix_blocks=blocks-2;
            uint8_t chain[HAES_BLOCK_SIZE];
            haes_cts_cbc_decrypt_prefix(in,out,prefix_blocks,key,iv,chain);
            uint8_t ciphertext_a[HAES_BLOCK_SIZE];
            uint8_t ciphertext_b[HAES_BLOCK_SIZE];
            memcpy(ciphertext_a,in+prefix_blocks*HAES_BLOCK_SIZE,HAES_BLOCK_SIZE);
            memcpy(ciphertext_b,in+(prefix_blocks+1)*HAES_BLOCK_SIZE,HAES_BLOCK_SIZE);
            uint8_t block[HAES_BLOCK_SIZE];
            haes_decrypt(ciphertext_b,block,key);
            haes_cts_xor(out+prefix_blocks*HAES_BLOCK_SIZE,block,chain);
            haes_decrypt(ciphertext_a,block,key);
            haes_cts_xor(out+(prefix_blocks+1)*HAES_BLOCK_SIZE,block,ciphertext_b);
            hsecure_zero(ciphertext_a,sizeof(ciphertext_a));
            hsecure_zero(ciphertext_b,sizeof(ciphertext_b));
            hsecure_zero(chain,sizeof(chain));
            hsecure_zero(block,sizeof(block));
        }
        else
        {
            uint8_t chain[HAES_BLOCK_SIZE];
            haes_cts_cbc_decrypt_prefix(in,out,blocks,key,iv,chain);
            hsecure_zero(chain,sizeof(chain));
        }
        return 0;
    }

    const size_t prefix_blocks=blocks-1;
    uint8_t chain[HAES_BLOCK_SIZE];
    haes_cts_cbc_decrypt_prefix(in,out,prefix_blocks,key,iv,chain);

    const uint8_t *last=in+prefix_blocks*HAES_BLOCK_SIZE;
    const uint8_t *t=NULL;
    const uint8_t *y=NULL;
    if(mode==HAES_CTS_CS1)
    {
        t=last;
        y=last+remainder;
    }
    else
    {
        y=last;
        t=last+HAES_BLOCK_SIZE;
    }

    uint8_t y_prime[HAES_BLOCK_SIZE];
    haes_decrypt(y,y_prime,key);

    uint8_t x[HAES_BLOCK_SIZE];
    memcpy(x,t,remainder);
    memcpy(x+remainder,y_prime+remainder,HAES_BLOCK_SIZE-remainder);

    uint8_t plaintext_last[HAES_BLOCK_SIZE];
    for(size_t i=0; i<remainder; i++)
    {
        plaintext_last[i]=(uint8_t)(y_prime[i]^t[i]);
    }

    uint8_t block[HAES_BLOCK_SIZE];
    haes_decrypt(x,block,key);
    haes_cts_xor(out+prefix_blocks*HAES_BLOCK_SIZE,block,chain);
    memcpy(out+length-remainder,plaintext_last,remainder);

    hsecure_zero(chain,sizeof(chain));
    hsecure_zero(y_prime,sizeof(y_prime));
    hsecure_zero(x,sizeof(x));
    hsecure_zero(plaintext_last,sizeof(plaintext_last));
    hsecure_zero(block,sizeof(block));
    return 0;
}
