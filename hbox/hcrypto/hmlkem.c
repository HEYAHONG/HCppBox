/***************************************************************
 * Name:      hmlkem.c
 * Purpose:   实现ML-KEM(FIPS 203)接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-07
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hmlkem.h"
#include "hsecurezero.h"

/*
 * SHA3/SHAKE与参数集无关,只包含一次。
 * 之后按 ML-KEM-768/512/1024 顺序各生成一份参数化实现。
 */
#include "hmlkem/fips202.c"

/* ML-KEM-768:使用params.h默认参数(HMLKEM_K=3)。 */
#include "hmlkem/impl.h"

bool hmlkem768_keypair(uint8_t *public_key,uint8_t *secret_key)
{
    if((public_key==NULL) || (secret_key==NULL))
    {
        if(public_key!=NULL)
        {
            hsecure_zero(public_key,HMLKEM768_PUBLIC_KEY_BYTES);
        }
        if(secret_key!=NULL)
        {
            hsecure_zero(secret_key,HMLKEM768_SECRET_KEY_BYTES);
        }
        return false;
    }
    if(hmlkem768_crypto_kem_keypair(public_key,secret_key)!=0)
    {
        hsecure_zero(public_key,HMLKEM768_PUBLIC_KEY_BYTES);
        hsecure_zero(secret_key,HMLKEM768_SECRET_KEY_BYTES);
        return false;
    }
    return true;
}

bool hmlkem768_keypair_derand(uint8_t *public_key,uint8_t *secret_key,const uint8_t *coins)
{
    if((public_key==NULL) || (secret_key==NULL) || (coins==NULL))
    {
        if(public_key!=NULL)
        {
            hsecure_zero(public_key,HMLKEM768_PUBLIC_KEY_BYTES);
        }
        if(secret_key!=NULL)
        {
            hsecure_zero(secret_key,HMLKEM768_SECRET_KEY_BYTES);
        }
        return false;
    }
    if(hmlkem768_crypto_kem_keypair_derand(public_key,secret_key,coins)!=0)
    {
        hsecure_zero(public_key,HMLKEM768_PUBLIC_KEY_BYTES);
        hsecure_zero(secret_key,HMLKEM768_SECRET_KEY_BYTES);
        return false;
    }
    return true;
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
        if(ciphertext!=NULL)
        {
            hsecure_zero(ciphertext,HMLKEM768_CIPHERTEXT_BYTES);
        }
        if(shared_secret!=NULL)
        {
            hsecure_zero(shared_secret,HMLKEM768_SHARED_SECRET_BYTES);
        }
        return false;
    }
    if(!hmlkem768_check_encapsulation_key(public_key))
    {
        hsecure_zero(ciphertext,HMLKEM768_CIPHERTEXT_BYTES);
        hsecure_zero(shared_secret,HMLKEM768_SHARED_SECRET_BYTES);
        return false;
    }
    if(hmlkem768_crypto_kem_enc(ciphertext,shared_secret,public_key)!=0)
    {
        hsecure_zero(ciphertext,HMLKEM768_CIPHERTEXT_BYTES);
        hsecure_zero(shared_secret,HMLKEM768_SHARED_SECRET_BYTES);
        return false;
    }
    return true;
}

bool hmlkem768_encaps_derand(uint8_t *ciphertext,uint8_t *shared_secret,const uint8_t *public_key,const uint8_t *coins)
{
    if((ciphertext==NULL) || (shared_secret==NULL) || (public_key==NULL) || (coins==NULL))
    {
        if(ciphertext!=NULL)
        {
            hsecure_zero(ciphertext,HMLKEM768_CIPHERTEXT_BYTES);
        }
        if(shared_secret!=NULL)
        {
            hsecure_zero(shared_secret,HMLKEM768_SHARED_SECRET_BYTES);
        }
        return false;
    }
    if(!hmlkem768_check_encapsulation_key(public_key))
    {
        hsecure_zero(ciphertext,HMLKEM768_CIPHERTEXT_BYTES);
        hsecure_zero(shared_secret,HMLKEM768_SHARED_SECRET_BYTES);
        return false;
    }
    if(hmlkem768_crypto_kem_enc_derand(ciphertext,shared_secret,public_key,coins)!=0)
    {
        hsecure_zero(ciphertext,HMLKEM768_CIPHERTEXT_BYTES);
        hsecure_zero(shared_secret,HMLKEM768_SHARED_SECRET_BYTES);
        return false;
    }
    return true;
}

bool hmlkem768_decaps(uint8_t *shared_secret,const uint8_t *ciphertext,const uint8_t *secret_key)
{
    if((shared_secret==NULL) || (ciphertext==NULL) || (secret_key==NULL))
    {
        if(shared_secret!=NULL)
        {
            hsecure_zero(shared_secret,HMLKEM768_SHARED_SECRET_BYTES);
        }
        return false;
    }
    if(hmlkem768_crypto_kem_dec(shared_secret,ciphertext,secret_key)!=0)
    {
        hsecure_zero(shared_secret,HMLKEM768_SHARED_SECRET_BYTES);
        return false;
    }
    return true;
}

/* ML-KEM-512:K=2,eta1=3。 */
#include "hmlkem/variant_reset.h"
#define HMLKEM_K 2
#define HMLKEM_ETA1 3
#define HMLKEM_DU 10
#define HMLKEM_DV 4
#include "hmlkem/namespace512.h"
#include "hmlkem/impl.h"

bool hmlkem512_keypair(uint8_t *public_key,uint8_t *secret_key)
{
    if((public_key==NULL) || (secret_key==NULL))
    {
        if(public_key!=NULL)
        {
            hsecure_zero(public_key,HMLKEM512_PUBLIC_KEY_BYTES);
        }
        if(secret_key!=NULL)
        {
            hsecure_zero(secret_key,HMLKEM512_SECRET_KEY_BYTES);
        }
        return false;
    }
    if(hmlkem512_crypto_kem_keypair(public_key,secret_key)!=0)
    {
        hsecure_zero(public_key,HMLKEM512_PUBLIC_KEY_BYTES);
        hsecure_zero(secret_key,HMLKEM512_SECRET_KEY_BYTES);
        return false;
    }
    return true;
}

bool hmlkem512_keypair_derand(uint8_t *public_key,uint8_t *secret_key,const uint8_t *coins)
{
    if((public_key==NULL) || (secret_key==NULL) || (coins==NULL))
    {
        if(public_key!=NULL)
        {
            hsecure_zero(public_key,HMLKEM512_PUBLIC_KEY_BYTES);
        }
        if(secret_key!=NULL)
        {
            hsecure_zero(secret_key,HMLKEM512_SECRET_KEY_BYTES);
        }
        return false;
    }
    if(hmlkem512_crypto_kem_keypair_derand(public_key,secret_key,coins)!=0)
    {
        hsecure_zero(public_key,HMLKEM512_PUBLIC_KEY_BYTES);
        hsecure_zero(secret_key,HMLKEM512_SECRET_KEY_BYTES);
        return false;
    }
    return true;
}

bool hmlkem512_check_encapsulation_key(const uint8_t *public_key)
{
    if(public_key==NULL)
    {
        return false;
    }
    hmlkem512_polyvec t;
    hmlkem512_polyvec_frombytes(&t,public_key);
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

bool hmlkem512_encaps(uint8_t *ciphertext,uint8_t *shared_secret,const uint8_t *public_key)
{
    if((ciphertext==NULL) || (shared_secret==NULL) || (public_key==NULL))
    {
        if(ciphertext!=NULL)
        {
            hsecure_zero(ciphertext,HMLKEM512_CIPHERTEXT_BYTES);
        }
        if(shared_secret!=NULL)
        {
            hsecure_zero(shared_secret,HMLKEM512_SHARED_SECRET_BYTES);
        }
        return false;
    }
    if(!hmlkem512_check_encapsulation_key(public_key))
    {
        hsecure_zero(ciphertext,HMLKEM512_CIPHERTEXT_BYTES);
        hsecure_zero(shared_secret,HMLKEM512_SHARED_SECRET_BYTES);
        return false;
    }
    if(hmlkem512_crypto_kem_enc(ciphertext,shared_secret,public_key)!=0)
    {
        hsecure_zero(ciphertext,HMLKEM512_CIPHERTEXT_BYTES);
        hsecure_zero(shared_secret,HMLKEM512_SHARED_SECRET_BYTES);
        return false;
    }
    return true;
}

bool hmlkem512_encaps_derand(uint8_t *ciphertext,uint8_t *shared_secret,const uint8_t *public_key,const uint8_t *coins)
{
    if((ciphertext==NULL) || (shared_secret==NULL) || (public_key==NULL) || (coins==NULL))
    {
        if(ciphertext!=NULL)
        {
            hsecure_zero(ciphertext,HMLKEM512_CIPHERTEXT_BYTES);
        }
        if(shared_secret!=NULL)
        {
            hsecure_zero(shared_secret,HMLKEM512_SHARED_SECRET_BYTES);
        }
        return false;
    }
    if(!hmlkem512_check_encapsulation_key(public_key))
    {
        hsecure_zero(ciphertext,HMLKEM512_CIPHERTEXT_BYTES);
        hsecure_zero(shared_secret,HMLKEM512_SHARED_SECRET_BYTES);
        return false;
    }
    if(hmlkem512_crypto_kem_enc_derand(ciphertext,shared_secret,public_key,coins)!=0)
    {
        hsecure_zero(ciphertext,HMLKEM512_CIPHERTEXT_BYTES);
        hsecure_zero(shared_secret,HMLKEM512_SHARED_SECRET_BYTES);
        return false;
    }
    return true;
}

bool hmlkem512_decaps(uint8_t *shared_secret,const uint8_t *ciphertext,const uint8_t *secret_key)
{
    if((shared_secret==NULL) || (ciphertext==NULL) || (secret_key==NULL))
    {
        if(shared_secret!=NULL)
        {
            hsecure_zero(shared_secret,HMLKEM512_SHARED_SECRET_BYTES);
        }
        return false;
    }
    if(hmlkem512_crypto_kem_dec(shared_secret,ciphertext,secret_key)!=0)
    {
        hsecure_zero(shared_secret,HMLKEM512_SHARED_SECRET_BYTES);
        return false;
    }
    return true;
}

/* ML-KEM-1024:K=4,du=11,dv=5。 */
#include "hmlkem/variant_reset.h"
#define HMLKEM_K 4
#define HMLKEM_ETA1 2
#define HMLKEM_DU 11
#define HMLKEM_DV 5
#include "hmlkem/namespace1024.h"
#include "hmlkem/impl.h"

bool hmlkem1024_keypair(uint8_t *public_key,uint8_t *secret_key)
{
    if((public_key==NULL) || (secret_key==NULL))
    {
        if(public_key!=NULL)
        {
            hsecure_zero(public_key,HMLKEM1024_PUBLIC_KEY_BYTES);
        }
        if(secret_key!=NULL)
        {
            hsecure_zero(secret_key,HMLKEM1024_SECRET_KEY_BYTES);
        }
        return false;
    }
    if(hmlkem1024_crypto_kem_keypair(public_key,secret_key)!=0)
    {
        hsecure_zero(public_key,HMLKEM1024_PUBLIC_KEY_BYTES);
        hsecure_zero(secret_key,HMLKEM1024_SECRET_KEY_BYTES);
        return false;
    }
    return true;
}

bool hmlkem1024_keypair_derand(uint8_t *public_key,uint8_t *secret_key,const uint8_t *coins)
{
    if((public_key==NULL) || (secret_key==NULL) || (coins==NULL))
    {
        if(public_key!=NULL)
        {
            hsecure_zero(public_key,HMLKEM1024_PUBLIC_KEY_BYTES);
        }
        if(secret_key!=NULL)
        {
            hsecure_zero(secret_key,HMLKEM1024_SECRET_KEY_BYTES);
        }
        return false;
    }
    if(hmlkem1024_crypto_kem_keypair_derand(public_key,secret_key,coins)!=0)
    {
        hsecure_zero(public_key,HMLKEM1024_PUBLIC_KEY_BYTES);
        hsecure_zero(secret_key,HMLKEM1024_SECRET_KEY_BYTES);
        return false;
    }
    return true;
}

bool hmlkem1024_check_encapsulation_key(const uint8_t *public_key)
{
    if(public_key==NULL)
    {
        return false;
    }
    hmlkem1024_polyvec t;
    hmlkem1024_polyvec_frombytes(&t,public_key);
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

bool hmlkem1024_encaps(uint8_t *ciphertext,uint8_t *shared_secret,const uint8_t *public_key)
{
    if((ciphertext==NULL) || (shared_secret==NULL) || (public_key==NULL))
    {
        if(ciphertext!=NULL)
        {
            hsecure_zero(ciphertext,HMLKEM1024_CIPHERTEXT_BYTES);
        }
        if(shared_secret!=NULL)
        {
            hsecure_zero(shared_secret,HMLKEM1024_SHARED_SECRET_BYTES);
        }
        return false;
    }
    if(!hmlkem1024_check_encapsulation_key(public_key))
    {
        hsecure_zero(ciphertext,HMLKEM1024_CIPHERTEXT_BYTES);
        hsecure_zero(shared_secret,HMLKEM1024_SHARED_SECRET_BYTES);
        return false;
    }
    if(hmlkem1024_crypto_kem_enc(ciphertext,shared_secret,public_key)!=0)
    {
        hsecure_zero(ciphertext,HMLKEM1024_CIPHERTEXT_BYTES);
        hsecure_zero(shared_secret,HMLKEM1024_SHARED_SECRET_BYTES);
        return false;
    }
    return true;
}

bool hmlkem1024_encaps_derand(uint8_t *ciphertext,uint8_t *shared_secret,const uint8_t *public_key,const uint8_t *coins)
{
    if((ciphertext==NULL) || (shared_secret==NULL) || (public_key==NULL) || (coins==NULL))
    {
        if(ciphertext!=NULL)
        {
            hsecure_zero(ciphertext,HMLKEM1024_CIPHERTEXT_BYTES);
        }
        if(shared_secret!=NULL)
        {
            hsecure_zero(shared_secret,HMLKEM1024_SHARED_SECRET_BYTES);
        }
        return false;
    }
    if(!hmlkem1024_check_encapsulation_key(public_key))
    {
        hsecure_zero(ciphertext,HMLKEM1024_CIPHERTEXT_BYTES);
        hsecure_zero(shared_secret,HMLKEM1024_SHARED_SECRET_BYTES);
        return false;
    }
    if(hmlkem1024_crypto_kem_enc_derand(ciphertext,shared_secret,public_key,coins)!=0)
    {
        hsecure_zero(ciphertext,HMLKEM1024_CIPHERTEXT_BYTES);
        hsecure_zero(shared_secret,HMLKEM1024_SHARED_SECRET_BYTES);
        return false;
    }
    return true;
}

bool hmlkem1024_decaps(uint8_t *shared_secret,const uint8_t *ciphertext,const uint8_t *secret_key)
{
    if((shared_secret==NULL) || (ciphertext==NULL) || (secret_key==NULL))
    {
        if(shared_secret!=NULL)
        {
            hsecure_zero(shared_secret,HMLKEM1024_SHARED_SECRET_BYTES);
        }
        return false;
    }
    if(hmlkem1024_crypto_kem_dec(shared_secret,ciphertext,secret_key)!=0)
    {
        hsecure_zero(shared_secret,HMLKEM1024_SHARED_SECRET_BYTES);
        return false;
    }
    return true;
}

/* 清除参数集宏,避免污染同一编译单元中后续包含的实现。 */
#include "hmlkem/variant_reset.h"
