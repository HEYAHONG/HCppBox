/***************************************************************
 * Name:      hkrb5kdf.c
 * Purpose:   实现Kerberos 5 KDF接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hkrb5kdf.h"
#include "haes.h"
#include "hdes.h"
#include "hsecurezero.h"
#include "string.h"

/* N-fold:将constant扩展到blocksize字节(RFC 3961第5.1节) */
static int hkrb5kdf_n_fold(uint8_t *block,size_t block_size,const uint8_t *constant,size_t constant_length)
{
    if((block==NULL)||(block_size==0)||(constant==NULL)||(constant_length==0))
    {
        return -1;
    }
    if(constant_length==block_size)
    {
        memcpy(block,constant,constant_length);
        return 0;
    }

    size_t gcd=block_size;
    size_t remainder=constant_length;
    while(remainder!=0)
    {
        size_t tmp=gcd%remainder;
        gcd=remainder;
        remainder=tmp;
    }
    size_t lcm=block_size*constant_length/gcd;

    memset(block,0,block_size);
    unsigned int carry=0;
    for(size_t l=lcm; l>0; l--)
    {
        size_t index=l-1;
        size_t block_index=index%block_size;
        size_t rot_bits=13*(index/constant_length);
        size_t rbyte=index-(rot_bits/8);
        size_t rshift=rot_bits&0x07;
        size_t current=rbyte%constant_length;
        unsigned int value=0;
        if(rshift==0)
        {
            value=constant[current];
        }
        else
        {
            size_t previous=(current+constant_length-1)%constant_length;
            value=((unsigned int)constant[previous]<<(8-rshift))|((unsigned int)constant[current]>>rshift);
        }
        value=(value&0xff)+carry+block[block_index];
        block[block_index]=(uint8_t)(value&0xff);
        carry=value>>8;
    }
    for(size_t i=block_size; (i>0)&&(carry!=0); i--)
    {
        unsigned int value=carry+block[i-1];
        block[i-1]=(uint8_t)(value&0xff);
        carry=value>>8;
    }
    return 0;
}

static int hkrb5kdf_encrypt_block(hkrb5kdf_cipher_t cipher,const uint8_t *key,size_t key_length,const uint8_t in[16],uint8_t out[16],size_t block_size)
{
    switch(cipher)
    {
    case HKRB5KDF_CIPHER_DES3_CBC:
    {
        hdes3_key_t des3_key;
        if(hdes3_set_key_ede(key,&des3_key)!=0)
        {
            hsecure_zero(&des3_key,sizeof(des3_key));
            return -1;
        }
        hdes3_encrypt_block(&des3_key,in,out);
        hsecure_zero(&des3_key,sizeof(des3_key));
        return 0;
    }
    case HKRB5KDF_CIPHER_AES128_CBC:
    case HKRB5KDF_CIPHER_AES192_CBC:
    case HKRB5KDF_CIPHER_AES256_CBC:
    {
        haes_key_t aes_key;
        int bits=(int)(key_length*8);
        if(haes_set_encrypt_key(key,bits,&aes_key)!=0)
        {
            hsecure_zero(&aes_key,sizeof(aes_key));
            return -1;
        }
        for(size_t offset=0; offset<block_size; offset+=HAES_BLOCK_SIZE)
        {
            haes_encrypt(in+offset,out+offset,&aes_key);
        }
        hsecure_zero(&aes_key,sizeof(aes_key));
        return 0;
    }
    default:
        return -1;
    }
}

static void hkrb5kdf_fixup_des3_key(uint8_t key[24])
{
    for(int i=2; i>=0; i--)
    {
        uint8_t *cblock=key+i*8;
        memmove(cblock,key+i*7,7);
        cblock[7]=0;
        for(int j=0; j<7; j++)
        {
            cblock[7]|=(uint8_t)((cblock[j]&1)<<(j+1));
        }
        for(int j=0; j<8; j++)
        {
            unsigned int ones=0;
            uint8_t value=cblock[j];
            for(int bit=0; bit<8; bit++)
            {
                ones+=(value>>bit)&1u;
            }
            if((ones&1u)==0)
            {
                cblock[j]^=1;
            }
        }
    }
}

int hkrb5kdf(hkrb5kdf_cipher_t cipher,const uint8_t *key,size_t key_length,const uint8_t *constant,size_t constant_length,uint8_t *output,size_t output_length)
{
    if((key==NULL)||(constant==NULL))
    {
        return -1;
    }
    size_t block_size=0;
    switch(cipher)
    {
    case HKRB5KDF_CIPHER_DES3_CBC:
        block_size=HDES_BLOCK_SIZE;
        if(key_length!=HDES3_KEY_SIZE)
        {
            return -1;
        }
        if((output_length!=HDES3_KEY_SIZE)&&(output_length!=21))
        {
            return -1;
        }
        break;
    case HKRB5KDF_CIPHER_AES128_CBC:
        block_size=HAES_BLOCK_SIZE;
        if(key_length!=16)
        {
            return -1;
        }
        if(output_length!=key_length)
        {
            return -1;
        }
        break;
    case HKRB5KDF_CIPHER_AES192_CBC:
        block_size=HAES_BLOCK_SIZE;
        if(key_length!=24)
        {
            return -1;
        }
        if(output_length!=key_length)
        {
            return -1;
        }
        break;
    case HKRB5KDF_CIPHER_AES256_CBC:
        block_size=HAES_BLOCK_SIZE;
        if(key_length!=32)
        {
            return -1;
        }
        if(output_length!=key_length)
        {
            return -1;
        }
        break;
    default:
        return -1;
    }
    if((constant_length==0)||(constant_length>block_size))
    {
        return -1;
    }
    if((output==NULL)||(output_length==0))
    {
        return -1;
    }

    uint8_t plain[16];
    uint8_t encrypted[16];
    int ret=hkrb5kdf_n_fold(plain,block_size,constant,constant_length);
    if(ret!=0)
    {
        hsecure_zero(plain,sizeof(plain));
        return -1;
    }

    size_t done=0;
    while(done<output_length)
    {
        ret=hkrb5kdf_encrypt_block(cipher,key,key_length,plain,encrypted,block_size);
        if(ret!=0)
        {
            break;
        }
        size_t copy_length=(output_length-done<block_size)?(output_length-done):block_size;
        memcpy(output+done,encrypted,copy_length);
        memcpy(plain,encrypted,block_size);
        done+=copy_length;
    }

    hsecure_zero(plain,sizeof(plain));
    hsecure_zero(encrypted,sizeof(encrypted));
    if(ret!=0)
    {
        hsecure_zero(output,output_length);
        return -1;
    }

    if((cipher==HKRB5KDF_CIPHER_DES3_CBC)&&(output_length==HDES3_KEY_SIZE))
    {
        hkrb5kdf_fixup_des3_key(output);
        if((memcmp(output,output+8,8)==0)||(memcmp(output+8,output+16,8)==0))
        {
            hsecure_zero(output,output_length);
            return -1;
        }
    }
    return 0;
}
