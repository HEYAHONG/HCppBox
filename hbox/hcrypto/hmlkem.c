/***************************************************************
 * Name:      hmlkem.c
 * Purpose:   实现ML-KEM(FIPS 203)接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-07
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hmlkem.h"

#include "hmlkem/fips202.c"
#include "hmlkem/reduce.c"
#include "hmlkem/ntt.c"
#include "hmlkem/cbd.c"
#include "hmlkem/poly.c"
#include "hmlkem/polyvec.c"
#include "hmlkem/verify.c"
#include "hmlkem/indcpa.c"
#include "hmlkem/symmetric-shake.c"
#include "hmlkem/kem.c"

bool hmlkem768_keypair(uint8_t *public_key,uint8_t *secret_key)
{
    if((public_key==NULL) || (secret_key==NULL))
    {
        return false;
    }
    return hmlkem768_crypto_kem_keypair(public_key,secret_key)==0;
}

bool hmlkem768_keypair_derand(uint8_t *public_key,uint8_t *secret_key,const uint8_t *coins)
{
    if((public_key==NULL) || (secret_key==NULL) || (coins==NULL))
    {
        return false;
    }
    return hmlkem768_crypto_kem_keypair_derand(public_key,secret_key,coins)==0;
}

bool hmlkem768_check_encapsulation_key(const uint8_t *public_key)
{
    if(public_key==NULL)
    {
        return false;
    }
    polyvec t;
    hmlkem768_polyvec_frombytes(&t,public_key);
    for(size_t i=0;i<KYBER_K;i++)
    {
        for(size_t j=0;j<KYBER_N;j++)
        {
            if((t.vec[i].coeffs[j]<0) || (t.vec[i].coeffs[j]>=KYBER_Q))
            {
                return false;
            }
        }
    }
    return true;
}

bool hmlkem768_encaps(uint8_t *ciphertext,uint8_t *shared_secret,const uint8_t *public_key)
{
    if((ciphertext==NULL) || (shared_secret==NULL) || (public_key==NULL))
    {
        return false;
    }
    return hmlkem768_crypto_kem_enc(ciphertext,shared_secret,public_key)==0;
}

bool hmlkem768_encaps_derand(uint8_t *ciphertext,uint8_t *shared_secret,const uint8_t *public_key,const uint8_t *coins)
{
    if((ciphertext==NULL) || (shared_secret==NULL) || (public_key==NULL) || (coins==NULL))
    {
        return false;
    }
    return hmlkem768_crypto_kem_enc_derand(ciphertext,shared_secret,public_key,coins)==0;
}

bool hmlkem768_decaps(uint8_t *shared_secret,const uint8_t *ciphertext,const uint8_t *secret_key)
{
    if((shared_secret==NULL) || (ciphertext==NULL) || (secret_key==NULL))
    {
        return false;
    }
    return hmlkem768_crypto_kem_dec(shared_secret,ciphertext,secret_key)==0;
}
