/***************************************************************
 * Name:      hx25519.c
 * Purpose:   实现hx25519接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-04
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hx25519.h"
#include "heddsa/hed25519/hed25519_f25519.h"
#include "../hdefaults.h"
#include "hsecurezero.h"

static void hx25519_cswap(hed25519_f25519_t a,hed25519_f25519_t b,uint8_t swap)
{
    uint8_t mask=(uint8_t)(-(swap&1));
    for(size_t i=0; i<HED25519_F25519_SIZE; i++)
    {
        uint8_t value=(uint8_t)(mask&(uint8_t)(a[i]^b[i]));
        a[i]^=value;
        b[i]^=value;
    }
}

void hx25519_scalarmult(uint8_t output[HX25519_BYTES],const uint8_t scalar[HX25519_BYTES],const uint8_t point[HX25519_BYTES])
{
    uint8_t k[HX25519_BYTES];
    uint8_t u[HX25519_BYTES];
    memcpy(k,scalar,HX25519_BYTES);
    memcpy(u,point,HX25519_BYTES);
    k[0]&=248;
    k[31]&=127;
    k[31]|=64;
    u[31]&=127;

    hed25519_f25519_t x1;
    hed25519_f25519_t x2;
    hed25519_f25519_t z2;
    hed25519_f25519_t x3;
    hed25519_f25519_t z3;
    hed25519_f25519_t a;
    hed25519_f25519_t aa;
    hed25519_f25519_t b;
    hed25519_f25519_t bb;
    hed25519_f25519_t e;
    hed25519_f25519_t c;
    hed25519_f25519_t d;
    hed25519_f25519_t da;
    hed25519_f25519_t cb;
    hed25519_f25519_t t0;
    hed25519_f25519_t t1;

    memcpy(x1,u,HX25519_BYTES);
    hed25519_f25519_normalize(x1);
    hed25519_f25519_load(x2,1);
    hed25519_f25519_load(z2,0);
    hed25519_f25519_copy(x3,x1);
    hed25519_f25519_load(z3,1);

    uint8_t swap=0;
    for(int position=254; position>=0; position--)
    {
        uint8_t bit=(uint8_t)((k[position>>3]>>(position&7))&1);
        swap^=bit;
        hx25519_cswap(x2,x3,swap);
        hx25519_cswap(z2,z3,swap);
        swap=bit;

        hed25519_f25519_add(a,x2,z2);
        hed25519_f25519_mul__distinct(aa,a,a);
        hed25519_f25519_sub(b,x2,z2);
        hed25519_f25519_mul__distinct(bb,b,b);
        hed25519_f25519_sub(e,aa,bb);
        hed25519_f25519_add(c,x3,z3);
        hed25519_f25519_sub(d,x3,z3);
        hed25519_f25519_mul__distinct(da,d,a);
        hed25519_f25519_mul__distinct(cb,c,b);
        hed25519_f25519_add(t0,da,cb);
        hed25519_f25519_mul__distinct(x3,t0,t0);
        hed25519_f25519_sub(t0,da,cb);
        hed25519_f25519_mul__distinct(t1,t0,t0);
        hed25519_f25519_copy(t0,t1);
        hed25519_f25519_mul__distinct(z3,x1,t0);
        hed25519_f25519_mul__distinct(x2,aa,bb);
        hed25519_f25519_load(t1,121665);
        hed25519_f25519_mul__distinct(t0,t1,e);
        hed25519_f25519_add(t0,aa,t0);
        hed25519_f25519_mul__distinct(z2,e,t0);
    }
    hx25519_cswap(x2,x3,swap);
    hx25519_cswap(z2,z3,swap);

    hed25519_f25519_inv__distinct(t1,z2);
    hed25519_f25519_mul__distinct(t0,x2,t1);
    hed25519_f25519_normalize(t0);
    memcpy(output,t0,HX25519_BYTES);

    hsecure_zero(k,sizeof(k));
    hsecure_zero(u,sizeof(u));
    hsecure_zero(x1,sizeof(x1));
    hsecure_zero(x2,sizeof(x2));
    hsecure_zero(z2,sizeof(z2));
    hsecure_zero(x3,sizeof(x3));
    hsecure_zero(z3,sizeof(z3));
    hsecure_zero(a,sizeof(a));
    hsecure_zero(aa,sizeof(aa));
    hsecure_zero(b,sizeof(b));
    hsecure_zero(bb,sizeof(bb));
    hsecure_zero(e,sizeof(e));
    hsecure_zero(c,sizeof(c));
    hsecure_zero(d,sizeof(d));
    hsecure_zero(da,sizeof(da));
    hsecure_zero(cb,sizeof(cb));
    hsecure_zero(t0,sizeof(t0));
    hsecure_zero(t1,sizeof(t1));
}

bool hx25519_keygen(uint8_t public_key[HX25519_BYTES],uint8_t private_key[HX25519_BYTES])
{
    if((public_key==NULL) || (private_key==NULL))
    {
        return false;
    }
    if(hgetrandom(private_key,HX25519_BYTES,0)!=(hgetrandom_ssize_t)HX25519_BYTES)
    {
        hsecure_zero(private_key,HX25519_BYTES);
        hsecure_zero(public_key,HX25519_BYTES);
        return false;
    }
    uint8_t base_point[HX25519_BYTES]= {9};
    hx25519_scalarmult(public_key,private_key,base_point);
    return true;
}

static bool hx25519_kem_is_zero(const uint8_t *value)
{
    uint8_t acc=0;
    for(size_t i=0; i<HX25519_BYTES; i++)
    {
        acc|=value[i];
    }
    return acc==0;
}

bool hx25519_kem_keygen(uint8_t public_key[HX25519_BYTES],uint8_t private_key[HX25519_BYTES])
{
    return hx25519_keygen(public_key,private_key);
}

bool hx25519_kem_encapsulate(const uint8_t recipient_public_key[HX25519_BYTES],uint8_t ciphertext[HX25519_BYTES],uint8_t shared_secret[HX25519_BYTES])
{
    if((recipient_public_key==NULL) || (ciphertext==NULL) || (shared_secret==NULL))
    {
        return false;
    }
    uint8_t ephemeral_private_key[HX25519_BYTES];
    if(!hx25519_keygen(ciphertext,ephemeral_private_key))
    {
        hsecure_zero(shared_secret,HX25519_BYTES);
        return false;
    }
    hx25519_scalarmult(shared_secret,ephemeral_private_key,recipient_public_key);
    hsecure_zero(ephemeral_private_key,sizeof(ephemeral_private_key));
    if(hx25519_kem_is_zero(shared_secret))
    {
        hsecure_zero(ciphertext,HX25519_BYTES);
        hsecure_zero(shared_secret,HX25519_BYTES);
        return false;
    }
    return true;
}

bool hx25519_kem_decapsulate(const uint8_t private_key[HX25519_BYTES],const uint8_t ciphertext[HX25519_BYTES],uint8_t shared_secret[HX25519_BYTES])
{
    if((private_key==NULL) || (ciphertext==NULL) || (shared_secret==NULL))
    {
        return false;
    }
    hx25519_scalarmult(shared_secret,private_key,ciphertext);
    if(hx25519_kem_is_zero(shared_secret))
    {
        hsecure_zero(shared_secret,HX25519_BYTES);
        return false;
    }
    return true;
}
