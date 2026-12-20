/***************************************************************
 * Name:      hfalcon.c
 * Purpose:   实现Falcon接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-16
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hfalcon.h"
#include "../hdefaults.h"
#include "hkeccak.h"
#include "hsecurezero.h"
#include "hfalcon/inner.h"
#include "hfalcon/codec.c"
#include "hfalcon/common.c"
#include "hfalcon/fft.c"
#include "hfalcon/hfalcon_fpr.c"
#include "hfalcon/keygen.c"
#include "hfalcon/rng.c"
#include "hfalcon/sign.c"
#include "hfalcon/vrfy.c"

#ifdef HFALCON_MKN
#undef HFALCON_MKN
#endif
#ifdef HFALCON_MODP_NTT2
#undef HFALCON_MODP_NTT2
#endif
#ifdef HFALCON_MODP_INTT2
#undef HFALCON_MODP_INTT2
#endif
#ifdef HFALCON_RNG_CONTEXT
#undef HFALCON_RNG_CONTEXT
#endif
#ifdef HFALCON_DEPTH_INT_FG
#undef HFALCON_DEPTH_INT_FG
#endif
#ifdef HFALCON_FPC_ADD
#undef HFALCON_FPC_ADD
#endif
#ifdef HFALCON_FPC_SUB
#undef HFALCON_FPC_SUB
#endif
#ifdef HFALCON_FPC_MUL
#undef HFALCON_FPC_MUL
#endif
#ifdef HFALCON_FPC_SQR
#undef HFALCON_FPC_SQR
#endif
#ifdef HFALCON_FPC_INV
#undef HFALCON_FPC_INV
#endif
#ifdef HFALCON_FPC_DIV
#undef HFALCON_FPC_DIV
#endif
#ifdef HFALCON_QROUND
#undef HFALCON_QROUND
#endif
#ifdef HFALCON_FPR_NORM64
#undef HFALCON_FPR_NORM64
#endif
#ifdef HFALCON_Q
#undef HFALCON_Q
#endif
#ifdef HFALCON_Q0I
#undef HFALCON_Q0I
#endif
#ifdef HFALCON_R
#undef HFALCON_R
#endif
#ifdef HFALCON_R2
#undef HFALCON_R2
#endif

#define HFALCON_MAX_N 1024
#define HFALCON_NONCE_BYTES 40
#define HFALCON_KEYPAIR_SEED_BYTES 48
#define HFALCON_SIGN_SEED_BYTES 48
#define HFALCON_KEYGEN_TMP_BYTES (28*HFALCON_MAX_N)
#define HFALCON_SIGN_TMP_BYTES (72*HFALCON_MAX_N)

typedef struct hfalcon_params
{
    unsigned int logn;
    size_t public_key_bytes;
    size_t secret_key_bytes;
    size_t signature_bytes;
    size_t keypair_coins_bytes;
    size_t sign_coins_bytes;
} hfalcon_params_t;

static const hfalcon_params_t hfalcon_params_table[]=
{
    {
        9,HFALCON_512_PUBLIC_KEY_BYTES,HFALCON_512_SECRET_KEY_BYTES,
        HFALCON_512_SIGNATURE_BYTES,HFALCON_512_KEYPAIR_COINS_BYTES,
        HFALCON_512_SIGN_COINS_BYTES
    },
    {
        10,HFALCON_1024_PUBLIC_KEY_BYTES,HFALCON_1024_SECRET_KEY_BYTES,
        HFALCON_1024_SIGNATURE_BYTES,HFALCON_1024_KEYPAIR_COINS_BYTES,
        HFALCON_1024_SIGN_COINS_BYTES
    },
};

static const hfalcon_params_t *hfalcon_params_get(hfalcon_algorithm_t algorithm)
{
    if((size_t)algorithm>=(sizeof(hfalcon_params_table)/sizeof(hfalcon_params_table[0])))
    {
        return NULL;
    }
    return &hfalcon_params_table[algorithm];
}

static bool hfalcon_random_bytes(uint8_t *buffer,size_t length)
{
    return hgetrandom(buffer,length,0)==(hgetrandom_ssize_t)length;
}

size_t hfalcon_public_key_size(hfalcon_algorithm_t algorithm)
{
    const hfalcon_params_t *params=hfalcon_params_get(algorithm);
    return (params==NULL)?0:params->public_key_bytes;
}

size_t hfalcon_secret_key_size(hfalcon_algorithm_t algorithm)
{
    const hfalcon_params_t *params=hfalcon_params_get(algorithm);
    return (params==NULL)?0:params->secret_key_bytes;
}

size_t hfalcon_signature_size(hfalcon_algorithm_t algorithm)
{
    const hfalcon_params_t *params=hfalcon_params_get(algorithm);
    return (params==NULL)?0:params->signature_bytes;
}

size_t hfalcon_keypair_coins_size(hfalcon_algorithm_t algorithm)
{
    const hfalcon_params_t *params=hfalcon_params_get(algorithm);
    return (params==NULL)?0:params->keypair_coins_bytes;
}

size_t hfalcon_sign_coins_size(hfalcon_algorithm_t algorithm)
{
    const hfalcon_params_t *params=hfalcon_params_get(algorithm);
    return (params==NULL)?0:params->sign_coins_bytes;
}

static bool hfalcon_keypair_internal(const hfalcon_params_t *params,uint8_t *public_key,uint8_t *secret_key,const uint8_t *coins,bool derand)
{
    bool ok=false;
    const unsigned int logn=params->logn;
    const size_t public_key_bytes=params->public_key_bytes;
    const size_t secret_key_bytes=params->secret_key_bytes;
    int8_t f[HFALCON_MAX_N];
    int8_t g[HFALCON_MAX_N];
    int8_t F[HFALCON_MAX_N];
    uint16_t h[HFALCON_MAX_N];
    uint8_t seed[HFALCON_KEYPAIR_SEED_BYTES];
    uint64_t tmp[HFALCON_KEYGEN_TMP_BYTES/sizeof(uint64_t)];
    hfalcon_shake256_context_t rng;
    size_t u,v;

    hsecure_zero(seed,sizeof(seed));
    hsecure_zero(&rng,sizeof(rng));

    if((public_key==NULL) || (secret_key==NULL) || (derand && (coins==NULL)))
    {
        goto end;
    }
    if(derand)
    {
        memcpy(seed,coins,sizeof(seed));
    }
    else
    {
        if(!hfalcon_random_bytes(seed,sizeof(seed)))
        {
            goto end;
        }
    }

    hfalcon_shake256_init(&rng);
    hfalcon_shake256_inject(&rng,seed,sizeof(seed));
    hfalcon_shake256_flip(&rng);
    hfalcon_keygen(&rng,f,g,F,NULL,h,logn,(uint8_t *)tmp);
    hfalcon_shake256_release(&rng);

    secret_key[0]=(uint8_t)(0x50+logn);
    u=1;
    v=hfalcon_trim_i8_encode(secret_key+u,secret_key_bytes-u,f,logn,hfalcon_max_fg_bits[logn]);
    if(v==0)
    {
        goto end;
    }
    u+=v;
    v=hfalcon_trim_i8_encode(secret_key+u,secret_key_bytes-u,g,logn,hfalcon_max_fg_bits[logn]);
    if(v==0)
    {
        goto end;
    }
    u+=v;
    v=hfalcon_trim_i8_encode(secret_key+u,secret_key_bytes-u,F,logn,hfalcon_max_FG_bits[logn]);
    if(v==0)
    {
        goto end;
    }
    u+=v;
    if(u!=secret_key_bytes)
    {
        goto end;
    }

    public_key[0]=(uint8_t)(0x00+logn);
    v=hfalcon_modq_encode(public_key+1,public_key_bytes-1,h,logn);
    if(v!=public_key_bytes-1)
    {
        goto end;
    }
    ok=true;

end:
    hfalcon_shake256_release(&rng);
    hsecure_zero(seed,sizeof(seed));
    hsecure_zero(tmp,sizeof(tmp));
    hsecure_zero(f,sizeof(f));
    hsecure_zero(g,sizeof(g));
    hsecure_zero(F,sizeof(F));
    hsecure_zero(h,sizeof(h));
    if(!ok)
    {
        if(public_key!=NULL)
        {
            hsecure_zero(public_key,public_key_bytes);
        }
        if(secret_key!=NULL)
        {
            hsecure_zero(secret_key,secret_key_bytes);
        }
    }
    return ok;
}

bool hfalcon_keypair(hfalcon_algorithm_t algorithm,uint8_t *public_key,uint8_t *secret_key)
{
    const hfalcon_params_t *params=hfalcon_params_get(algorithm);
    if(params==NULL)
    {
        return false;
    }
    return hfalcon_keypair_internal(params,public_key,secret_key,NULL,false);
}

bool hfalcon_keypair_derand(hfalcon_algorithm_t algorithm,uint8_t *public_key,uint8_t *secret_key,const uint8_t *coins)
{
    const hfalcon_params_t *params=hfalcon_params_get(algorithm);
    if(params==NULL)
    {
        return false;
    }
    return hfalcon_keypair_internal(params,public_key,secret_key,coins,true);
}

bool hfalcon_public_key_from_secret(hfalcon_algorithm_t algorithm,uint8_t *public_key,const uint8_t *secret_key)
{
    const hfalcon_params_t *params=hfalcon_params_get(algorithm);
    bool ok=false;
    const unsigned int logn=(params==NULL)?0:params->logn;
    const size_t public_key_bytes=(params==NULL)?0:params->public_key_bytes;
    const size_t secret_key_bytes=(params==NULL)?0:params->secret_key_bytes;
    int8_t f[HFALCON_MAX_N];
    int8_t g[HFALCON_MAX_N];
    int8_t F[HFALCON_MAX_N];
    uint16_t h[HFALCON_MAX_N];
    uint64_t tmp[HFALCON_KEYGEN_TMP_BYTES/sizeof(uint64_t)];
    size_t u,v;

    hsecure_zero(f,sizeof(f));
    hsecure_zero(g,sizeof(g));
    hsecure_zero(F,sizeof(F));
    hsecure_zero(h,sizeof(h));
    hsecure_zero(tmp,sizeof(tmp));
    if((params==NULL) || (public_key==NULL) || (secret_key==NULL))
    {
        goto end;
    }
    if(secret_key[0]!=(uint8_t)(0x50+logn))
    {
        goto end;
    }
    u=1;
    v=hfalcon_trim_i8_decode(f,logn,hfalcon_max_fg_bits[logn],secret_key+u,secret_key_bytes-u);
    if(v==0)
    {
        goto end;
    }
    u+=v;
    v=hfalcon_trim_i8_decode(g,logn,hfalcon_max_fg_bits[logn],secret_key+u,secret_key_bytes-u);
    if(v==0)
    {
        goto end;
    }
    u+=v;
    v=hfalcon_trim_i8_decode(F,logn,hfalcon_max_FG_bits[logn],secret_key+u,secret_key_bytes-u);
    if(v==0)
    {
        goto end;
    }
    u+=v;
    if(u!=secret_key_bytes)
    {
        goto end;
    }
    if(!hfalcon_compute_public(h,f,g,logn,(uint8_t *)tmp))
    {
        goto end;
    }
    public_key[0]=(uint8_t)(0x00+logn);
    v=hfalcon_modq_encode(public_key+1,public_key_bytes-1,h,logn);
    if(v!=public_key_bytes-1)
    {
        goto end;
    }
    ok=true;

end:
    hsecure_zero(f,sizeof(f));
    hsecure_zero(g,sizeof(g));
    hsecure_zero(F,sizeof(F));
    hsecure_zero(h,sizeof(h));
    hsecure_zero(tmp,sizeof(tmp));
    if(!ok && (public_key!=NULL) && (public_key_bytes>0))
    {
        hsecure_zero(public_key,public_key_bytes);
    }
    return ok;
}

static bool hfalcon_sign_internal(const hfalcon_params_t *params,uint8_t *signature,size_t *signature_length,const uint8_t *message,size_t message_length,const uint8_t *secret_key,const uint8_t *coins,bool derand)
{
    bool ok=false;
    const unsigned int logn=params->logn;
    const size_t secret_key_bytes=params->secret_key_bytes;
    const size_t signature_bytes=params->signature_bytes;
    int8_t f[HFALCON_MAX_N];
    int8_t g[HFALCON_MAX_N];
    int8_t F[HFALCON_MAX_N];
    int8_t G[HFALCON_MAX_N];
    uint16_t hm[HFALCON_MAX_N];
    int16_t sig_coeff[HFALCON_MAX_N];
    uint8_t nonce[HFALCON_NONCE_BYTES];
    uint8_t seed[HFALCON_SIGN_SEED_BYTES];
    uint64_t tmp[HFALCON_SIGN_TMP_BYTES/sizeof(uint64_t)];
    hfalcon_shake256_context_t hash_ctx;
    hfalcon_shake256_context_t rng;
    size_t u,v;

    hsecure_zero(nonce,sizeof(nonce));
    hsecure_zero(seed,sizeof(seed));
    hsecure_zero(&hash_ctx,sizeof(hash_ctx));
    hsecure_zero(&rng,sizeof(rng));

    if((signature==NULL) || (signature_length==NULL) || (message==NULL) || (secret_key==NULL) || (derand && (coins==NULL)))
    {
        goto end;
    }
    if(secret_key[0]!=(uint8_t)(0x50+logn))
    {
        goto end;
    }

    u=1;
    v=hfalcon_trim_i8_decode(f,logn,hfalcon_max_fg_bits[logn],secret_key+u,secret_key_bytes-u);
    if(v==0)
    {
        goto end;
    }
    u+=v;
    v=hfalcon_trim_i8_decode(g,logn,hfalcon_max_fg_bits[logn],secret_key+u,secret_key_bytes-u);
    if(v==0)
    {
        goto end;
    }
    u+=v;
    v=hfalcon_trim_i8_decode(F,logn,hfalcon_max_FG_bits[logn],secret_key+u,secret_key_bytes-u);
    if(v==0)
    {
        goto end;
    }
    u+=v;
    if(u!=secret_key_bytes)
    {
        goto end;
    }
    if(!hfalcon_complete_private(G,f,g,F,logn,(uint8_t *)tmp))
    {
        goto end;
    }

    if(derand)
    {
        memcpy(nonce,coins,sizeof(nonce));
        memcpy(seed,coins+sizeof(nonce),sizeof(seed));
    }
    else
    {
        if(!hfalcon_random_bytes(nonce,sizeof(nonce)))
        {
            goto end;
        }
        if(!hfalcon_random_bytes(seed,sizeof(seed)))
        {
            goto end;
        }
    }

    hfalcon_shake256_init(&hash_ctx);
    hfalcon_shake256_inject(&hash_ctx,nonce,sizeof(nonce));
    hfalcon_shake256_inject(&hash_ctx,message,message_length);
    hfalcon_shake256_flip(&hash_ctx);
    hfalcon_hash_to_point_vartime(&hash_ctx,hm,logn);
    hfalcon_shake256_release(&hash_ctx);

    hfalcon_shake256_init(&rng);
    hfalcon_shake256_inject(&rng,seed,sizeof(seed));
    hfalcon_shake256_flip(&rng);
    hfalcon_sign_dyn(sig_coeff,&rng,f,g,F,G,hm,logn,(uint8_t *)tmp);
    hfalcon_shake256_release(&rng);

    signature[0]=(uint8_t)(0x30+logn);
    memcpy(signature+1,nonce,sizeof(nonce));
    v=hfalcon_comp_encode(signature+1+sizeof(nonce),signature_bytes-1-sizeof(nonce),sig_coeff,logn);
    if(v==0)
    {
        goto end;
    }
    *signature_length=1+sizeof(nonce)+v;
    ok=true;

end:
    hfalcon_shake256_release(&hash_ctx);
    hfalcon_shake256_release(&rng);
    hsecure_zero(nonce,sizeof(nonce));
    hsecure_zero(seed,sizeof(seed));
    hsecure_zero(tmp,sizeof(tmp));
    hsecure_zero(f,sizeof(f));
    hsecure_zero(g,sizeof(g));
    hsecure_zero(F,sizeof(F));
    hsecure_zero(G,sizeof(G));
    hsecure_zero(hm,sizeof(hm));
    hsecure_zero(sig_coeff,sizeof(sig_coeff));
    if(!ok)
    {
        if(signature!=NULL)
        {
            hsecure_zero(signature,signature_bytes);
        }
        if(signature_length!=NULL)
        {
            *signature_length=0;
        }
    }
    return ok;
}

bool hfalcon_sign(hfalcon_algorithm_t algorithm,uint8_t *signature,size_t *signature_length,const uint8_t *message,size_t message_length,const uint8_t *secret_key)
{
    const hfalcon_params_t *params=hfalcon_params_get(algorithm);
    if(signature_length!=NULL)
    {
        *signature_length=0;
    }
    if(params==NULL)
    {
        return false;
    }
    return hfalcon_sign_internal(params,signature,signature_length,message,message_length,secret_key,NULL,false);
}

bool hfalcon_sign_derand(hfalcon_algorithm_t algorithm,uint8_t *signature,size_t *signature_length,const uint8_t *message,size_t message_length,const uint8_t *secret_key,const uint8_t *coins)
{
    const hfalcon_params_t *params=hfalcon_params_get(algorithm);
    if(signature_length!=NULL)
    {
        *signature_length=0;
    }
    if(params==NULL)
    {
        return false;
    }
    return hfalcon_sign_internal(params,signature,signature_length,message,message_length,secret_key,coins,true);
}

bool hfalcon_verify(hfalcon_algorithm_t algorithm,const uint8_t *signature,size_t signature_length,const uint8_t *message,size_t message_length,const uint8_t *public_key)
{
    bool ok=false;
    const hfalcon_params_t *params=hfalcon_params_get(algorithm);
    uint16_t h[HFALCON_MAX_N];
    uint16_t hm[HFALCON_MAX_N];
    uint16_t tmp[2*HFALCON_MAX_N];
    int16_t sig_coeff[HFALCON_MAX_N];
    hfalcon_shake256_context_t hash_ctx;
    const unsigned int logn=(params==NULL)?0:params->logn;
    size_t v;

    hsecure_zero(&hash_ctx,sizeof(hash_ctx));

    if((params==NULL) || (signature==NULL) || (message==NULL) || (public_key==NULL))
    {
        goto end;
    }
    if((signature_length<1+HFALCON_NONCE_BYTES) || (signature_length>params->signature_bytes))
    {
        goto end;
    }
    if(signature[0]!=(uint8_t)(0x30+logn))
    {
        goto end;
    }
    if(public_key[0]!=(uint8_t)(0x00+logn))
    {
        goto end;
    }
    if(hfalcon_modq_decode(h,logn,public_key+1,params->public_key_bytes-1)!=params->public_key_bytes-1)
    {
        goto end;
    }
    if(hfalcon_comp_decode(sig_coeff,logn,signature+1+HFALCON_NONCE_BYTES,signature_length-1-HFALCON_NONCE_BYTES)!=signature_length-1-HFALCON_NONCE_BYTES)
    {
        goto end;
    }

    hfalcon_shake256_init(&hash_ctx);
    hfalcon_shake256_inject(&hash_ctx,signature+1,HFALCON_NONCE_BYTES);
    hfalcon_shake256_inject(&hash_ctx,message,message_length);
    hfalcon_shake256_flip(&hash_ctx);
    hfalcon_hash_to_point_vartime(&hash_ctx,hm,logn);
    hfalcon_shake256_release(&hash_ctx);

    hfalcon_to_ntt_monty(h,logn);
    v=hfalcon_verify_raw(hm,sig_coeff,h,logn,(uint8_t *)tmp);
    ok=(v!=0);

end:
    hfalcon_shake256_release(&hash_ctx);
    hsecure_zero(h,sizeof(h));
    hsecure_zero(hm,sizeof(hm));
    hsecure_zero(tmp,sizeof(tmp));
    hsecure_zero(sig_coeff,sizeof(sig_coeff));
    return ok;
}
