/***************************************************************
 * Name:      hhsm_mech_pq.c
 * Purpose:   实现后量子KEM与签名机制引擎
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-21
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hhsm_mechanism_internal.h"

#define HHSM_PQ_TAG_PRIVATE     (1U)
#define HHSM_PQ_TAG_PUBLIC      (2U)
#define HHSM_PQ_TAG_PARAMS      (3U)

#define HHSM_HYBRID_EC_P256      (1U)
#define HHSM_HYBRID_EC_P384      (2U)
#define HHSM_HYBRID_EC_X448      (3U)
#define HHSM_HYBRID_EC_X25519    (4U)
#define HHSM_HYBRID_EC_SM2       (5U)

typedef struct hhsm_pq_kem_params
{
    size_t public_key_bytes;
    size_t secret_key_bytes;
    size_t ciphertext_bytes;
    size_t shared_secret_bytes;
    size_t keypair_coins_bytes;
    size_t encaps_coins_bytes;
} hhsm_pq_kem_params_t;

typedef struct hhsm_pq_sig_params
{
    size_t public_key_bytes;
    size_t secret_key_bytes;
    size_t signature_bytes;
    size_t seed_bytes;
    size_t randomizer_bytes;
} hhsm_pq_sig_params_t;

typedef struct hhsm_pq_hybrid_params
{
    hmlxkem_algorithm_t algorithm;
    size_t ec_public_key_bytes;
    size_t ec_private_key_bytes;
    size_t mlkem_public_key_bytes;
    size_t mlkem_secret_key_bytes;
    unsigned int ec_kind;
    uint32_t mlkem_variant;
    bool ec_first;
} hhsm_pq_hybrid_params_t;

static const hhsm_pq_hybrid_params_t hhsm_pq_hybrid_table[]=
{
    {HMLXKEM_SECP256R1_MLKEM512,65,32,HMLKEM512_PUBLIC_KEY_BYTES,HMLKEM512_SECRET_KEY_BYTES,
     HHSM_HYBRID_EC_P256,HHSM_MLKEM_512,true},
    {HMLXKEM_SECP256R1_MLKEM768,65,32,HMLKEM768_PUBLIC_KEY_BYTES,HMLKEM768_SECRET_KEY_BYTES,
     HHSM_HYBRID_EC_P256,HHSM_MLKEM_768,true},
    {HMLXKEM_SECP384R1_MLKEM1024,97,48,HMLKEM1024_PUBLIC_KEY_BYTES,HMLKEM1024_SECRET_KEY_BYTES,
     HHSM_HYBRID_EC_P384,HHSM_MLKEM_1024,true},
    {HMLXKEM_X448_MLKEM1024,56,56,HMLKEM1024_PUBLIC_KEY_BYTES,HMLKEM1024_SECRET_KEY_BYTES,
     HHSM_HYBRID_EC_X448,HHSM_MLKEM_1024,false},
    {HMLXKEM_CURVESM2_MLKEM768,65,32,HMLKEM768_PUBLIC_KEY_BYTES,HMLKEM768_SECRET_KEY_BYTES,
     HHSM_HYBRID_EC_SM2,HHSM_MLKEM_768,true},
    {HMLXKEM_X25519_MLKEM768,32,32,HMLKEM768_PUBLIC_KEY_BYTES,HMLKEM768_SECRET_KEY_BYTES,
     HHSM_HYBRID_EC_X25519,HHSM_MLKEM_768,false},
    {HMLXKEM_MLKEM512_X25519,32,32,HMLKEM512_PUBLIC_KEY_BYTES,HMLKEM512_SECRET_KEY_BYTES,
     HHSM_HYBRID_EC_X25519,HHSM_MLKEM_512,false}
};

static bool hhsm_pq_mlkem_variant_normalize(uint32_t variant,uint32_t *out)
{
    if(variant==0U) variant=HHSM_MLKEM_768;
    if((variant<HHSM_MLKEM_512)||(variant>HHSM_MLKEM_1024)) return false;
    *out=variant;
    return true;
}

static bool hhsm_pq_frodokem_variant_normalize(uint32_t variant,uint32_t *out)
{
    if(variant==0U) variant=HHSM_FRODOKEM_640_AES;
    if((variant<HHSM_FRODOKEM_640_AES)||(variant>HHSM_FRODOKEM_1344_SHAKE)) return false;
    *out=variant;
    return true;
}

static bool hhsm_pq_sntrup_variant_normalize(uint32_t variant,uint32_t *out)
{
    if(variant==0U) variant=HHSM_SNTRUP_761;
    if((variant<HHSM_SNTRUP_761)||(variant>HHSM_SNTRUP_857)) return false;
    *out=variant;
    return true;
}

static bool hhsm_pq_hybrid_variant_normalize(uint32_t variant,uint32_t *out)
{
    if(variant==0U) variant=HHSM_HYBRID_X25519_MLKEM768;
    if((variant<HHSM_HYBRID_SECP256R1_MLKEM512)||(variant>HHSM_HYBRID_MLKEM512_X25519)) return false;
    *out=variant;
    return true;
}

static bool hhsm_pq_mldsa_variant_normalize(uint32_t variant,uint32_t *out)
{
    if(variant==0U) variant=HHSM_MLDSA_65;
    if((variant<HHSM_MLDSA_44)||(variant>HHSM_MLDSA_87)) return false;
    *out=variant;
    return true;
}

static bool hhsm_pq_slhdsa_variant_normalize(uint32_t variant,uint32_t *out)
{
    if(variant==0U) variant=HHSM_SLHDSA_SHA2_128S;
    if((variant<HHSM_SLHDSA_SHA2_128S)||(variant>HHSM_SLHDSA_SHAKE_256F)) return false;
    *out=variant;
    return true;
}

static bool hhsm_pq_falcon_variant_normalize(uint32_t variant,uint32_t *out)
{
    if(variant==0U) variant=HHSM_FALCON_512;
    if((variant<HHSM_FALCON_512)||(variant>HHSM_FALCON_1024)) return false;
    *out=variant;
    return true;
}

static bool hhsm_pq_mlkem_params(uint32_t variant,hhsm_pq_kem_params_t *out)
{
    if(!hhsm_pq_mlkem_variant_normalize(variant,&variant)) return false;
    memset(out,0,sizeof(*out));
    switch(variant)
    {
    case HHSM_MLKEM_512:
        out->public_key_bytes=HMLKEM512_PUBLIC_KEY_BYTES;
        out->secret_key_bytes=HMLKEM512_SECRET_KEY_BYTES;
        out->ciphertext_bytes=HMLKEM512_CIPHERTEXT_BYTES;
        out->shared_secret_bytes=HMLKEM512_SHARED_SECRET_BYTES;
        out->keypair_coins_bytes=HMLKEM512_KEYPAIR_COINS_BYTES;
        out->encaps_coins_bytes=HMLKEM512_ENCAPS_COINS_BYTES;
        return true;
    case HHSM_MLKEM_768:
        out->public_key_bytes=HMLKEM768_PUBLIC_KEY_BYTES;
        out->secret_key_bytes=HMLKEM768_SECRET_KEY_BYTES;
        out->ciphertext_bytes=HMLKEM768_CIPHERTEXT_BYTES;
        out->shared_secret_bytes=HMLKEM768_SHARED_SECRET_BYTES;
        out->keypair_coins_bytes=HMLKEM768_KEYPAIR_COINS_BYTES;
        out->encaps_coins_bytes=HMLKEM768_ENCAPS_COINS_BYTES;
        return true;
    case HHSM_MLKEM_1024:
        out->public_key_bytes=HMLKEM1024_PUBLIC_KEY_BYTES;
        out->secret_key_bytes=HMLKEM1024_SECRET_KEY_BYTES;
        out->ciphertext_bytes=HMLKEM1024_CIPHERTEXT_BYTES;
        out->shared_secret_bytes=HMLKEM1024_SHARED_SECRET_BYTES;
        out->keypair_coins_bytes=HMLKEM1024_KEYPAIR_COINS_BYTES;
        out->encaps_coins_bytes=HMLKEM1024_ENCAPS_COINS_BYTES;
        return true;
    default:
        return false;
    }
}

static bool hhsm_pq_frodokem_params(uint32_t variant,hhsm_pq_kem_params_t *out)
{
    if(!hhsm_pq_frodokem_variant_normalize(variant,&variant)) return false;
    memset(out,0,sizeof(*out));
    switch(variant)
    {
    case HHSM_FRODOKEM_640_AES:
    case HHSM_FRODOKEM_640_SHAKE:
        out->public_key_bytes=HFRODOKEM_640_PUBLIC_KEY_BYTES;
        out->secret_key_bytes=HFRODOKEM_640_SECRET_KEY_BYTES;
        out->ciphertext_bytes=HFRODOKEM_640_CIPHERTEXT_BYTES;
        out->shared_secret_bytes=HFRODOKEM_640_SHARED_SECRET_BYTES;
        out->keypair_coins_bytes=HFRODOKEM_640_KEYPAIR_COINS_BYTES;
        out->encaps_coins_bytes=HFRODOKEM_640_ENCAPS_COINS_BYTES;
        return true;
    case HHSM_FRODOKEM_976_AES:
    case HHSM_FRODOKEM_976_SHAKE:
        out->public_key_bytes=HFRODOKEM_976_PUBLIC_KEY_BYTES;
        out->secret_key_bytes=HFRODOKEM_976_SECRET_KEY_BYTES;
        out->ciphertext_bytes=HFRODOKEM_976_CIPHERTEXT_BYTES;
        out->shared_secret_bytes=HFRODOKEM_976_SHARED_SECRET_BYTES;
        out->keypair_coins_bytes=HFRODOKEM_976_KEYPAIR_COINS_BYTES;
        out->encaps_coins_bytes=HFRODOKEM_976_ENCAPS_COINS_BYTES;
        return true;
    case HHSM_FRODOKEM_1344_AES:
    case HHSM_FRODOKEM_1344_SHAKE:
        out->public_key_bytes=HFRODOKEM_1344_PUBLIC_KEY_BYTES;
        out->secret_key_bytes=HFRODOKEM_1344_SECRET_KEY_BYTES;
        out->ciphertext_bytes=HFRODOKEM_1344_CIPHERTEXT_BYTES;
        out->shared_secret_bytes=HFRODOKEM_1344_SHARED_SECRET_BYTES;
        out->keypair_coins_bytes=HFRODOKEM_1344_KEYPAIR_COINS_BYTES;
        out->encaps_coins_bytes=HFRODOKEM_1344_ENCAPS_COINS_BYTES;
        return true;
    default:
        return false;
    }
}

static bool hhsm_pq_sntrup_params(uint32_t variant,hhsm_pq_kem_params_t *out)
{
    if(!hhsm_pq_sntrup_variant_normalize(variant,&variant)) return false;
    memset(out,0,sizeof(*out));
    switch(variant)
    {
    case HHSM_SNTRUP_761:
        out->public_key_bytes=HSNTRUP_761_PUBLIC_KEY_BYTES;
        out->secret_key_bytes=HSNTRUP_761_SECRET_KEY_BYTES;
        out->ciphertext_bytes=HSNTRUP_761_CIPHERTEXT_BYTES;
        out->shared_secret_bytes=HSNTRUP_761_SHARED_SECRET_BYTES;
        out->keypair_coins_bytes=HSNTRUP_761_KEYPAIR_COINS_BYTES;
        out->encaps_coins_bytes=HSNTRUP_761_ENCAPS_COINS_BYTES;
        return true;
    case HHSM_SNTRUP_857:
        out->public_key_bytes=HSNTRUP_857_PUBLIC_KEY_BYTES;
        out->secret_key_bytes=HSNTRUP_857_SECRET_KEY_BYTES;
        out->ciphertext_bytes=HSNTRUP_857_CIPHERTEXT_BYTES;
        out->shared_secret_bytes=HSNTRUP_857_SHARED_SECRET_BYTES;
        out->keypair_coins_bytes=HSNTRUP_857_KEYPAIR_COINS_BYTES;
        out->encaps_coins_bytes=HSNTRUP_857_ENCAPS_COINS_BYTES;
        return true;
    default:
        return false;
    }
}

static const hhsm_pq_hybrid_params_t *hhsm_pq_hybrid_params(uint32_t variant,uint32_t *normalized)
{
    if(!hhsm_pq_hybrid_variant_normalize(variant,&variant)) return NULL;
    if(normalized!=NULL) *normalized=variant;
    return &hhsm_pq_hybrid_table[variant-1U];
}

static bool hhsm_pq_hybrid_kem_params(const hhsm_pq_hybrid_params_t *h,hhsm_pq_kem_params_t *out)
{
    if((h==NULL)||(out==NULL)) return false;
    memset(out,0,sizeof(*out));
    out->public_key_bytes=hmlxkem_public_key_size(h->algorithm);
    out->secret_key_bytes=hmlxkem_secret_key_size(h->algorithm);
    out->ciphertext_bytes=hmlxkem_ciphertext_size(h->algorithm);
    out->shared_secret_bytes=hmlxkem_shared_secret_size(h->algorithm);
    out->keypair_coins_bytes=hmlxkem_mlkem_keypair_coins_size(h->algorithm)+h->ec_private_key_bytes;
    out->encaps_coins_bytes=HMLKEM512_ENCAPS_COINS_BYTES+h->ec_private_key_bytes;
    return (out->public_key_bytes!=0U)&&(out->secret_key_bytes!=0U)&&
           (out->ciphertext_bytes!=0U)&&(out->shared_secret_bytes!=0U);
}

static bool hhsm_pq_mldsa_params(uint32_t variant,hhsm_pq_sig_params_t *out)
{
    if(!hhsm_pq_mldsa_variant_normalize(variant,&variant)) return false;
    memset(out,0,sizeof(*out));
    out->seed_bytes=HMLDSA_SEED_BYTES;
    out->randomizer_bytes=HMLDSA_RANDOMIZER_BYTES;
    switch(variant)
    {
    case HHSM_MLDSA_44:
        out->public_key_bytes=HMLDSA44_PUBLIC_KEY_BYTES;
        out->secret_key_bytes=HMLDSA44_SECRET_KEY_BYTES;
        out->signature_bytes=HMLDSA44_SIGNATURE_BYTES;
        return true;
    case HHSM_MLDSA_65:
        out->public_key_bytes=HMLDSA65_PUBLIC_KEY_BYTES;
        out->secret_key_bytes=HMLDSA65_SECRET_KEY_BYTES;
        out->signature_bytes=HMLDSA65_SIGNATURE_BYTES;
        return true;
    case HHSM_MLDSA_87:
        out->public_key_bytes=HMLDSA87_PUBLIC_KEY_BYTES;
        out->secret_key_bytes=HMLDSA87_SECRET_KEY_BYTES;
        out->signature_bytes=HMLDSA87_SIGNATURE_BYTES;
        return true;
    default:
        return false;
    }
}

static bool hhsm_pq_slhdsa_params(uint32_t variant,hhsm_pq_sig_params_t *out)
{
    if(!hhsm_pq_slhdsa_variant_normalize(variant,&variant)) return false;
    memset(out,0,sizeof(*out));
    switch(variant)
    {
    case HHSM_SLHDSA_SHA2_128S:
        out->public_key_bytes=HSLHDSA_SHA2_128S_PUBLIC_KEY_BYTES;
        out->secret_key_bytes=HSLHDSA_SHA2_128S_SECRET_KEY_BYTES;
        out->signature_bytes=HSLHDSA_SHA2_128S_SIGNATURE_BYTES;
        out->seed_bytes=HSLHDSA_SHA2_128S_SEED_BYTES;
        out->randomizer_bytes=HSLHDSA_SHA2_128S_RANDOMIZER_BYTES;
        return true;
    case HHSM_SLHDSA_SHA2_128F:
        out->public_key_bytes=HSLHDSA_SHA2_128F_PUBLIC_KEY_BYTES;
        out->secret_key_bytes=HSLHDSA_SHA2_128F_SECRET_KEY_BYTES;
        out->signature_bytes=HSLHDSA_SHA2_128F_SIGNATURE_BYTES;
        out->seed_bytes=HSLHDSA_SHA2_128F_SEED_BYTES;
        out->randomizer_bytes=HSLHDSA_SHA2_128F_RANDOMIZER_BYTES;
        return true;
    case HHSM_SLHDSA_SHA2_192S:
        out->public_key_bytes=HSLHDSA_SHA2_192S_PUBLIC_KEY_BYTES;
        out->secret_key_bytes=HSLHDSA_SHA2_192S_SECRET_KEY_BYTES;
        out->signature_bytes=HSLHDSA_SHA2_192S_SIGNATURE_BYTES;
        out->seed_bytes=HSLHDSA_SHA2_192S_SEED_BYTES;
        out->randomizer_bytes=HSLHDSA_SHA2_192S_RANDOMIZER_BYTES;
        return true;
    case HHSM_SLHDSA_SHA2_192F:
        out->public_key_bytes=HSLHDSA_SHA2_192F_PUBLIC_KEY_BYTES;
        out->secret_key_bytes=HSLHDSA_SHA2_192F_SECRET_KEY_BYTES;
        out->signature_bytes=HSLHDSA_SHA2_192F_SIGNATURE_BYTES;
        out->seed_bytes=HSLHDSA_SHA2_192F_SEED_BYTES;
        out->randomizer_bytes=HSLHDSA_SHA2_192F_RANDOMIZER_BYTES;
        return true;
    case HHSM_SLHDSA_SHA2_256S:
        out->public_key_bytes=HSLHDSA_SHA2_256S_PUBLIC_KEY_BYTES;
        out->secret_key_bytes=HSLHDSA_SHA2_256S_SECRET_KEY_BYTES;
        out->signature_bytes=HSLHDSA_SHA2_256S_SIGNATURE_BYTES;
        out->seed_bytes=HSLHDSA_SHA2_256S_SEED_BYTES;
        out->randomizer_bytes=HSLHDSA_SHA2_256S_RANDOMIZER_BYTES;
        return true;
    case HHSM_SLHDSA_SHA2_256F:
        out->public_key_bytes=HSLHDSA_SHA2_256F_PUBLIC_KEY_BYTES;
        out->secret_key_bytes=HSLHDSA_SHA2_256F_SECRET_KEY_BYTES;
        out->signature_bytes=HSLHDSA_SHA2_256F_SIGNATURE_BYTES;
        out->seed_bytes=HSLHDSA_SHA2_256F_SEED_BYTES;
        out->randomizer_bytes=HSLHDSA_SHA2_256F_RANDOMIZER_BYTES;
        return true;
    case HHSM_SLHDSA_SHAKE_128S:
        out->public_key_bytes=HSLHDSA_SHAKE_128S_PUBLIC_KEY_BYTES;
        out->secret_key_bytes=HSLHDSA_SHAKE_128S_SECRET_KEY_BYTES;
        out->signature_bytes=HSLHDSA_SHAKE_128S_SIGNATURE_BYTES;
        out->seed_bytes=HSLHDSA_SHAKE_128S_SEED_BYTES;
        out->randomizer_bytes=HSLHDSA_SHAKE_128S_RANDOMIZER_BYTES;
        return true;
    case HHSM_SLHDSA_SHAKE_128F:
        out->public_key_bytes=HSLHDSA_SHAKE_128F_PUBLIC_KEY_BYTES;
        out->secret_key_bytes=HSLHDSA_SHAKE_128F_SECRET_KEY_BYTES;
        out->signature_bytes=HSLHDSA_SHAKE_128F_SIGNATURE_BYTES;
        out->seed_bytes=HSLHDSA_SHAKE_128F_SEED_BYTES;
        out->randomizer_bytes=HSLHDSA_SHAKE_128F_RANDOMIZER_BYTES;
        return true;
    case HHSM_SLHDSA_SHAKE_192S:
        out->public_key_bytes=HSLHDSA_SHAKE_192S_PUBLIC_KEY_BYTES;
        out->secret_key_bytes=HSLHDSA_SHAKE_192S_SECRET_KEY_BYTES;
        out->signature_bytes=HSLHDSA_SHAKE_192S_SIGNATURE_BYTES;
        out->seed_bytes=HSLHDSA_SHAKE_192S_SEED_BYTES;
        out->randomizer_bytes=HSLHDSA_SHAKE_192S_RANDOMIZER_BYTES;
        return true;
    case HHSM_SLHDSA_SHAKE_192F:
        out->public_key_bytes=HSLHDSA_SHAKE_192F_PUBLIC_KEY_BYTES;
        out->secret_key_bytes=HSLHDSA_SHAKE_192F_SECRET_KEY_BYTES;
        out->signature_bytes=HSLHDSA_SHAKE_192F_SIGNATURE_BYTES;
        out->seed_bytes=HSLHDSA_SHAKE_192F_SEED_BYTES;
        out->randomizer_bytes=HSLHDSA_SHAKE_192F_RANDOMIZER_BYTES;
        return true;
    case HHSM_SLHDSA_SHAKE_256S:
        out->public_key_bytes=HSLHDSA_SHAKE_256S_PUBLIC_KEY_BYTES;
        out->secret_key_bytes=HSLHDSA_SHAKE_256S_SECRET_KEY_BYTES;
        out->signature_bytes=HSLHDSA_SHAKE_256S_SIGNATURE_BYTES;
        out->seed_bytes=HSLHDSA_SHAKE_256S_SEED_BYTES;
        out->randomizer_bytes=HSLHDSA_SHAKE_256S_RANDOMIZER_BYTES;
        return true;
    case HHSM_SLHDSA_SHAKE_256F:
        out->public_key_bytes=HSLHDSA_SHAKE_256F_PUBLIC_KEY_BYTES;
        out->secret_key_bytes=HSLHDSA_SHAKE_256F_SECRET_KEY_BYTES;
        out->signature_bytes=HSLHDSA_SHAKE_256F_SIGNATURE_BYTES;
        out->seed_bytes=HSLHDSA_SHAKE_256F_SEED_BYTES;
        out->randomizer_bytes=HSLHDSA_SHAKE_256F_RANDOMIZER_BYTES;
        return true;
    default:
        return false;
    }
}

static bool hhsm_pq_falcon_params(uint32_t variant,hhsm_pq_sig_params_t *out)
{
    if(!hhsm_pq_falcon_variant_normalize(variant,&variant)) return false;
    memset(out,0,sizeof(*out));
    switch(variant)
    {
    case HHSM_FALCON_512:
        out->public_key_bytes=HFALCON_512_PUBLIC_KEY_BYTES;
        out->secret_key_bytes=HFALCON_512_SECRET_KEY_BYTES;
        out->signature_bytes=HFALCON_512_SIGNATURE_BYTES;
        out->seed_bytes=HFALCON_512_KEYPAIR_COINS_BYTES;
        out->randomizer_bytes=HFALCON_512_SIGN_COINS_BYTES;
        return true;
    case HHSM_FALCON_1024:
        out->public_key_bytes=HFALCON_1024_PUBLIC_KEY_BYTES;
        out->secret_key_bytes=HFALCON_1024_SECRET_KEY_BYTES;
        out->signature_bytes=HFALCON_1024_SIGNATURE_BYTES;
        out->seed_bytes=HFALCON_1024_KEYPAIR_COINS_BYTES;
        out->randomizer_bytes=HFALCON_1024_SIGN_COINS_BYTES;
        return true;
    default:
        return false;
    }
}

static bool hhsm_pq_mlkem_public_check(uint32_t variant,const uint8_t *pub)
{
    switch(variant)
    {
    case HHSM_MLKEM_512: return hmlkem512_check_encapsulation_key(pub);
    case HHSM_MLKEM_768: return hmlkem768_check_encapsulation_key(pub);
    case HHSM_MLKEM_1024: return hmlkem1024_check_encapsulation_key(pub);
    default: return false;
    }
}

static bool hhsm_pq_is_zero_bytes(const uint8_t *data,size_t length)
{
    uint8_t acc=0U;
    for(size_t i=0;i<length;i++) acc=(uint8_t)(acc|data[i]);
    return acc==0U;
}

static bool hhsm_pq_validate_ec_point(uint32_t ec_kind,const uint8_t *pub,size_t pub_len)
{
    switch(ec_kind)
    {
    case HHSM_HYBRID_EC_X25519:
        if(pub_len!=HX25519_BYTES) return false;
        return !hhsm_pq_is_zero_bytes(pub,pub_len);
    case HHSM_HYBRID_EC_X448:
        if(pub_len!=HX448_BYTES) return false;
        return !hhsm_pq_is_zero_bytes(pub,pub_len);
    case HHSM_HYBRID_EC_P256:
    case HHSM_HYBRID_EC_P384:
    {
        hhsm_curve_t curve=(ec_kind==HHSM_HYBRID_EC_P256)?HHSM_CURVE_P256:HHSM_CURVE_SECP384R1;
        size_t field_bytes=(ec_kind==HHSM_HYBRID_EC_P256)?32U:48U;
        if((pub_len!=1U+2U*field_bytes)||(pub[0]!=0x04U)) return false;
        uint8_t compressed[1+64];
        memset(compressed,0,sizeof(compressed));
        compressed[0]=(uint8_t)(0x02U|(pub[pub_len-1U]&0x01U));
        memcpy(compressed+1U,pub+1U,field_bytes);
        uint8_t uncompressed[1+128];
        size_t uncompressed_length=0U;
        bool ok=hhsm_ec_uncompress_public(curve,compressed,1U+field_bytes,
                uncompressed,sizeof(uncompressed),&uncompressed_length);
        if(ok)
        {
            ok=(uncompressed_length==pub_len)&&(memcmp(uncompressed,pub,pub_len)==0);
        }
        hsecure_zero(compressed,sizeof(compressed));
        hsecure_zero(uncompressed,sizeof(uncompressed));
        return ok;
    }
    case HHSM_HYBRID_EC_SM2:
        if(pub_len!=HSM2_PUBLIC_KEY_SIZE) return false;
        if(pub[0]!=0x04U) return false;
        return !hhsm_pq_is_zero_bytes(pub+1U,pub_len-1U);
    default:
        return false;
    }
}

static bool hhsm_pq_hybrid_public_check(const hhsm_pq_hybrid_params_t *h,const uint8_t *pub)
{
    if((h==NULL)||(pub==NULL)) return false;
    const uint8_t *ec_pub=NULL;
    const uint8_t *mlkem_pub=NULL;
    if(h->ec_first)
    {
        ec_pub=pub;
        mlkem_pub=pub+h->ec_public_key_bytes;
    }
    else
    {
        mlkem_pub=pub;
        ec_pub=pub+h->mlkem_public_key_bytes;
    }
    if(!hhsm_pq_validate_ec_point(h->ec_kind,ec_pub,h->ec_public_key_bytes)) return false;
    return hhsm_pq_mlkem_public_check(h->mlkem_variant,mlkem_pub);
}

static bool hhsm_pq_derive_ec_public(const hhsm_pq_hybrid_params_t *h,const uint8_t *priv,uint8_t *pub)
{
    if((h==NULL)||(priv==NULL)||(pub==NULL)) return false;
    switch(h->ec_kind)
    {
    case HHSM_HYBRID_EC_P256:
    {
        hecdsa256_public_key_t compressed;
        memset(&compressed,0,sizeof(compressed));
        if(!hecdsa256_public_key_from_private(NULL,compressed,priv))
        {
            hsecure_zero(&compressed,sizeof(compressed));
            return false;
        }
        uint8_t point[64];
        memset(point,0,sizeof(point));
        bool ok=hecdsa256_public_key_decompress(NULL,compressed,point);
        hsecure_zero(&compressed,sizeof(compressed));
        if(ok)
        {
            pub[0]=0x04U;
            memcpy(pub+1U,point,sizeof(point));
        }
        hsecure_zero(point,sizeof(point));
        return ok;
    }
    case HHSM_HYBRID_EC_P384:
    {
        hecdsa384_public_key_t compressed;
        memset(&compressed,0,sizeof(compressed));
        if(!hecdsa384_public_key_from_private(NULL,compressed,priv))
        {
            hsecure_zero(&compressed,sizeof(compressed));
            return false;
        }
        uint8_t point[96];
        memset(point,0,sizeof(point));
        bool ok=hecdsa384_public_key_decompress(NULL,compressed,point);
        hsecure_zero(&compressed,sizeof(compressed));
        if(ok)
        {
            pub[0]=0x04U;
            memcpy(pub+1U,point,sizeof(point));
        }
        hsecure_zero(point,sizeof(point));
        return ok;
    }
    case HHSM_HYBRID_EC_X25519:
    {
        uint8_t base[HX25519_BYTES];
        memset(base,0,sizeof(base));
        base[0]=9U;
        hx25519_scalarmult(pub,priv,base);
        hsecure_zero(base,sizeof(base));
        return !hhsm_pq_is_zero_bytes(pub,HX25519_BYTES);
    }
    case HHSM_HYBRID_EC_X448:
    {
        uint8_t base[HX448_BYTES];
        memset(base,0,sizeof(base));
        base[0]=5U;
        hx448_scalarmult(pub,priv,base);
        hsecure_zero(base,sizeof(base));
        return !hhsm_pq_is_zero_bytes(pub,HX448_BYTES);
    }
    case HHSM_HYBRID_EC_SM2:
        return hsm2_public_key_from_private(NULL,pub,priv)!=0;
    default:
        return false;
    }
}

static bool hhsm_pq_derive_public(hhsm_mechanism_t mechanism,uint32_t variant,
        const uint8_t *priv,size_t priv_len,uint8_t *pub,size_t pub_cap,size_t *pub_len)
{
    if((priv==NULL)||(pub==NULL)||(pub_len==NULL)) return false;
    *pub_len=0U;
    if(mechanism==HHSM_MECH_ML_KEM)
    {
        hhsm_pq_kem_params_t p;
        if(!hhsm_pq_mlkem_params(variant,&p)) return false;
        if((priv_len!=p.secret_key_bytes)||(pub_cap<p.public_key_bytes)) return false;
        if(p.secret_key_bytes<p.public_key_bytes+2U*32U) return false;
        size_t offset=p.secret_key_bytes-p.public_key_bytes-2U*32U;
        if(!hhsm_pq_mlkem_public_check(variant,priv+offset)) return false;
        memcpy(pub,priv+offset,p.public_key_bytes);
        *pub_len=p.public_key_bytes;
        return true;
    }
    if(mechanism==HHSM_MECH_FRODO_KEM)
    {
        hhsm_pq_kem_params_t p;
        if(!hhsm_pq_frodokem_params(variant,&p)) return false;
        if((priv_len!=p.secret_key_bytes)||(pub_cap<p.public_key_bytes)) return false;
        size_t offset=p.shared_secret_bytes;
        if(offset+p.public_key_bytes>priv_len) return false;
        memcpy(pub,priv+offset,p.public_key_bytes);
        *pub_len=p.public_key_bytes;
        return true;
    }
    if(mechanism==HHSM_MECH_SNTRUP_KEM)
    {
        hhsm_pq_kem_params_t p;
        if(!hhsm_pq_sntrup_params(variant,&p)) return false;
        if((priv_len!=p.secret_key_bytes)||(pub_cap<p.public_key_bytes)) return false;
        size_t small_bytes=(variant==HHSM_SNTRUP_761)?191U:215U;
        size_t offset=2U*small_bytes;
        if(offset+p.public_key_bytes>priv_len) return false;
        memcpy(pub,priv+offset,p.public_key_bytes);
        *pub_len=p.public_key_bytes;
        return true;
    }
    if(mechanism==HHSM_MECH_HYBRID_KEM)
    {
        uint32_t normalized=0U;
        const hhsm_pq_hybrid_params_t *h=hhsm_pq_hybrid_params(variant,&normalized);
        hhsm_pq_kem_params_t p;
        if((h==NULL)||(!hhsm_pq_hybrid_kem_params(h,&p))) return false;
        if((priv_len!=p.secret_key_bytes)||(pub_cap<p.public_key_bytes)) return false;
        const uint8_t *ec_priv=NULL;
        const uint8_t *mlkem_priv=NULL;
        if(h->ec_first)
        {
            ec_priv=priv;
            mlkem_priv=priv+h->ec_private_key_bytes;
        }
        else
        {
            mlkem_priv=priv;
            ec_priv=priv+h->mlkem_secret_key_bytes;
        }
        uint8_t ec_pub[97];
        uint8_t mlkem_pub[HMLKEM1024_PUBLIC_KEY_BYTES];
        memset(ec_pub,0,sizeof(ec_pub));
        memset(mlkem_pub,0,sizeof(mlkem_pub));
        bool ok=hhsm_pq_derive_ec_public(h,ec_priv,ec_pub);
        if(ok)
        {
            ok=hhsm_pq_derive_public(HHSM_MECH_ML_KEM,h->mlkem_variant,
                    mlkem_priv,h->mlkem_secret_key_bytes,
                    mlkem_pub,sizeof(mlkem_pub),pub_len);
        }
        if(ok)
        {
            if(h->ec_first)
            {
                memcpy(pub,ec_pub,h->ec_public_key_bytes);
                memcpy(pub+h->ec_public_key_bytes,mlkem_pub,h->mlkem_public_key_bytes);
            }
            else
            {
                memcpy(pub,mlkem_pub,h->mlkem_public_key_bytes);
                memcpy(pub+h->mlkem_public_key_bytes,ec_pub,h->ec_public_key_bytes);
            }
            *pub_len=p.public_key_bytes;
        }
        hsecure_zero(ec_pub,sizeof(ec_pub));
        hsecure_zero(mlkem_pub,sizeof(mlkem_pub));
        return ok;
    }
    if(mechanism==HHSM_MECH_ML_DSA)
    {
        hhsm_pq_sig_params_t p;
        if(!hhsm_pq_mldsa_params(variant,&p)) return false;
        if((priv_len!=p.secret_key_bytes)||(pub_cap<p.public_key_bytes)) return false;
        bool ok=false;
        switch(variant)
        {
        case HHSM_MLDSA_44: ok=hmldsa44_public_key_from_secret(pub,priv); break;
        case HHSM_MLDSA_65: ok=hmldsa65_public_key_from_secret(pub,priv); break;
        case HHSM_MLDSA_87: ok=hmldsa87_public_key_from_secret(pub,priv); break;
        default: break;
        }
        if(ok) *pub_len=p.public_key_bytes;
        return ok;
    }
    if(mechanism==HHSM_MECH_SLH_DSA)
    {
        hhsm_pq_sig_params_t p;
        if(!hhsm_pq_slhdsa_params(variant,&p)) return false;
        if((priv_len!=p.secret_key_bytes)||(pub_cap<p.public_key_bytes)) return false;
        size_t n=p.public_key_bytes/2U;
        if(priv_len!=4U*n) return false;
        memcpy(pub,priv+2U*n,2U*n);
        *pub_len=p.public_key_bytes;
        return true;
    }
    if(mechanism==HHSM_MECH_FALCON)
    {
        hhsm_pq_sig_params_t p;
        if(!hhsm_pq_falcon_params(variant,&p)) return false;
        if((priv_len!=p.secret_key_bytes)||(pub_cap<p.public_key_bytes)) return false;
        hfalcon_algorithm_t alg=(variant==HHSM_FALCON_1024)?HFALCON_1024:HFALCON_512;
        bool ok=hfalcon_public_key_from_secret(alg,pub,priv);
        if(ok) *pub_len=p.public_key_bytes;
        return ok;
    }
    return false;
}

static bool hhsm_pq_kem_from_params(hhsm_mechanism_t mechanism,const hhsm_mechanism_params_t *params,
        uint32_t *variant_out,hhsm_pq_kem_params_t *params_out)
{
    uint32_t variant=(params!=NULL)?params->variant:0U;
    uint32_t normalized=0U;
    bool ok=false;
    if(mechanism==HHSM_MECH_ML_KEM)
    {
        ok=hhsm_pq_mlkem_variant_normalize(variant,&normalized)&&
           hhsm_pq_mlkem_params(normalized,params_out);
    }
    else if(mechanism==HHSM_MECH_FRODO_KEM)
    {
        ok=hhsm_pq_frodokem_variant_normalize(variant,&normalized)&&
           hhsm_pq_frodokem_params(normalized,params_out);
    }
    else if(mechanism==HHSM_MECH_SNTRUP_KEM)
    {
        ok=hhsm_pq_sntrup_variant_normalize(variant,&normalized)&&
           hhsm_pq_sntrup_params(normalized,params_out);
    }
    else if(mechanism==HHSM_MECH_HYBRID_KEM)
    {
        const hhsm_pq_hybrid_params_t *h=hhsm_pq_hybrid_params(variant,&normalized);
        ok=(h!=NULL)&&hhsm_pq_hybrid_kem_params(h,params_out);
    }
    if(!ok) return false;
    if(variant_out!=NULL) *variant_out=normalized;
    return true;
}

static bool hhsm_pq_sig_from_params(hhsm_mechanism_t mechanism,const hhsm_mechanism_params_t *params,
        uint32_t *variant_out,hhsm_pq_sig_params_t *params_out)
{
    uint32_t variant=(params!=NULL)?params->variant:0U;
    uint32_t normalized=0U;
    bool ok=false;
    if(mechanism==HHSM_MECH_ML_DSA)
    {
        ok=hhsm_pq_mldsa_variant_normalize(variant,&normalized)&&
           hhsm_pq_mldsa_params(normalized,params_out);
    }
    else if(mechanism==HHSM_MECH_SLH_DSA)
    {
        ok=hhsm_pq_slhdsa_variant_normalize(variant,&normalized)&&
           hhsm_pq_slhdsa_params(normalized,params_out);
    }
    else if(mechanism==HHSM_MECH_FALCON)
    {
        ok=hhsm_pq_falcon_variant_normalize(variant,&normalized)&&
           hhsm_pq_falcon_params(normalized,params_out);
    }
    if(!ok) return false;
    if(variant_out!=NULL) *variant_out=normalized;
    return true;
}

static bool hhsm_pq_kem_params_from_variant(hhsm_mechanism_t mechanism,uint32_t variant,
        hhsm_pq_kem_params_t *out)
{
    switch(mechanism)
    {
    case HHSM_MECH_ML_KEM: return hhsm_pq_mlkem_params(variant,out);
    case HHSM_MECH_FRODO_KEM: return hhsm_pq_frodokem_params(variant,out);
    case HHSM_MECH_SNTRUP_KEM: return hhsm_pq_sntrup_params(variant,out);
    case HHSM_MECH_HYBRID_KEM:
    {
        const hhsm_pq_hybrid_params_t *h=hhsm_pq_hybrid_params(variant,NULL);
        return (h!=NULL)&&hhsm_pq_hybrid_kem_params(h,out);
    }
    default: return false;
    }
}

static bool hhsm_pq_sig_params_from_variant(hhsm_mechanism_t mechanism,uint32_t variant,
        hhsm_pq_sig_params_t *out)
{
    switch(mechanism)
    {
    case HHSM_MECH_ML_DSA: return hhsm_pq_mldsa_params(variant,out);
    case HHSM_MECH_SLH_DSA: return hhsm_pq_slhdsa_params(variant,out);
    case HHSM_MECH_FALCON: return hhsm_pq_falcon_params(variant,out);
    default: return false;
    }
}

static bool hhsm_pq_is_kem(hhsm_mechanism_t mechanism)
{
    switch(mechanism)
    {
    case HHSM_MECH_ML_KEM:
    case HHSM_MECH_FRODO_KEM:
    case HHSM_MECH_SNTRUP_KEM:
    case HHSM_MECH_HYBRID_KEM:
        return true;
    default:
        return false;
    }
}

static bool hhsm_pq_is_signature(hhsm_mechanism_t mechanism)
{
    switch(mechanism)
    {
    case HHSM_MECH_ML_DSA:
    case HHSM_MECH_SLH_DSA:
    case HHSM_MECH_FALCON:
        return true;
    default:
        return false;
    }
}

bool hhsm_mech_pq_handles(hhsm_mechanism_t mechanism)
{
    return hhsm_pq_is_kem(mechanism)||hhsm_pq_is_signature(mechanism);
}

static bool hhsm_pq_parse_blob(const uint8_t *data,size_t length,bool require_private,
        hhsm_mechanism_t mechanism,hhsm_asym_blob_t *blob,uint32_t *variant,
        const uint8_t **priv,size_t *priv_len,const uint8_t **pub,size_t *pub_len)
{
    if((data==NULL)||(blob==NULL)) return false;
    if((length<8U)||(data[0]!='H')||(data[1]!='H')||(data[2]!='S')||(data[3]!='K')||(data[4]!=1U))
    {
        return false;
    }
    if(!hhsm_asym_blob_parse(data,length,blob)) return false;
    if(blob->algorithm!=(uint16_t)mechanism) return false;
    if(require_private)
    {
        if(blob->kind!=HHSM_ASYM_KIND_PRIVATE) return false;
    }
    else
    {
        if((blob->kind!=HHSM_ASYM_KIND_PUBLIC)&&(blob->kind!=HHSM_ASYM_KIND_PRIVATE)) return false;
    }
    const hhsm_asym_field_t *param_field=hhsm_asym_field_find(blob,HHSM_PQ_TAG_PARAMS);
    if((param_field==NULL)||(param_field->length!=4U)) return false;
    uint32_t v=hhsm_asym_get_u32_le(param_field->data);
    uint32_t normalized=0U;
    hhsm_pq_kem_params_t kp;
    hhsm_pq_sig_params_t sp;
    if(hhsm_pq_is_kem(mechanism))
    {
        if(!hhsm_pq_kem_params_from_variant(mechanism,v,&kp)) return false;
        normalized=v;
        if(mechanism==HHSM_MECH_ML_KEM) { if(!hhsm_pq_mlkem_variant_normalize(v,&normalized)) return false; }
        else if(mechanism==HHSM_MECH_FRODO_KEM) { if(!hhsm_pq_frodokem_variant_normalize(v,&normalized)) return false; }
        else if(mechanism==HHSM_MECH_SNTRUP_KEM) { if(!hhsm_pq_sntrup_variant_normalize(v,&normalized)) return false; }
        else if(mechanism==HHSM_MECH_HYBRID_KEM) { if(!hhsm_pq_hybrid_variant_normalize(v,&normalized)) return false; }
    }
    else
    {
        if(!hhsm_pq_sig_params_from_variant(mechanism,v,&sp)) return false;
        normalized=v;
        if(mechanism==HHSM_MECH_ML_DSA) { if(!hhsm_pq_mldsa_variant_normalize(v,&normalized)) return false; }
        else if(mechanism==HHSM_MECH_SLH_DSA) { if(!hhsm_pq_slhdsa_variant_normalize(v,&normalized)) return false; }
        else if(mechanism==HHSM_MECH_FALCON) { if(!hhsm_pq_falcon_variant_normalize(v,&normalized)) return false; }
    }
    const hhsm_asym_field_t *priv_field=hhsm_asym_field_find(blob,HHSM_PQ_TAG_PRIVATE);
    const hhsm_asym_field_t *pub_field=hhsm_asym_field_find(blob,HHSM_PQ_TAG_PUBLIC);
    if(require_private&&(priv_field==NULL)) return false;
    if(!require_private&&(pub_field==NULL))
    {
        return false;
    }
    if(hhsm_pq_is_kem(mechanism))
    {
        if((priv_field!=NULL)&&(priv_field->length!=kp.secret_key_bytes)) return false;
        if((pub_field!=NULL)&&(pub_field->length!=kp.public_key_bytes)) return false;
        if((blob->kind==HHSM_ASYM_KIND_PUBLIC)&&(pub_field==NULL)) return false;
        if((blob->kind==HHSM_ASYM_KIND_PRIVATE)&&(priv_field==NULL)) return false;
    }
    else
    {
        if((priv_field!=NULL)&&(priv_field->length!=sp.secret_key_bytes)) return false;
        if((pub_field!=NULL)&&(pub_field->length!=sp.public_key_bytes)) return false;
        if((blob->kind==HHSM_ASYM_KIND_PUBLIC)&&(pub_field==NULL)) return false;
        if((blob->kind==HHSM_ASYM_KIND_PRIVATE)&&(priv_field==NULL)) return false;
    }
    if(variant!=NULL) *variant=normalized;
    if(priv!=NULL) *priv=(priv_field!=NULL)?priv_field->data:NULL;
    if(priv_len!=NULL) *priv_len=(priv_field!=NULL)?priv_field->length:0U;
    if(pub!=NULL) *pub=(pub_field!=NULL)?pub_field->data:NULL;
    if(pub_len!=NULL) *pub_len=(pub_field!=NULL)?pub_field->length:0U;
    return true;
}

static bool hhsm_pq_falcon_public_check(uint32_t variant,const uint8_t *pub)
{
    if(pub==NULL) return false;
    unsigned int logn=0U;
    if(variant==HHSM_FALCON_512) logn=9U;
    else if(variant==HHSM_FALCON_1024) logn=10U;
    else return false;
    if(pub[0]!=(uint8_t)logn) return false;
    size_t n=(size_t)1U<<logn;
    size_t in_len=((n*14U)+7U)>>3;
    const uint8_t *buf=pub+1;
    size_t read=0U;
    uint32_t acc=0U;
    int acc_len=0;
    size_t u=0U;
    while(u<n)
    {
        if(read>=in_len) return false;
        acc=(acc<<8)|(*buf++);
        read++;
        acc_len+=8;
        if(acc_len>=14)
        {
            acc_len-=14;
            unsigned int w=(acc>>acc_len)&0x3FFFU;
            if(w>=12289U) return false;
            u++;
        }
    }
    if(acc_len>0)
    {
        uint32_t mask=(((uint32_t)1U<<acc_len)-1U);
        if((acc&mask)!=0U) return false;
    }
    return read==in_len;
}

static bool hhsm_pq_public_valid(hhsm_mechanism_t mechanism,uint32_t variant,const uint8_t *pub)
{
    if(pub==NULL) return false;
    if(mechanism==HHSM_MECH_ML_KEM)
    {
        return hhsm_pq_mlkem_public_check(variant,pub);
    }
    if(mechanism==HHSM_MECH_HYBRID_KEM)
    {
        const hhsm_pq_hybrid_params_t *h=hhsm_pq_hybrid_params(variant,NULL);
        return hhsm_pq_hybrid_public_check(h,pub);
    }
    if(mechanism==HHSM_MECH_FALCON)
    {
        return hhsm_pq_falcon_public_check(variant,pub);
    }
    return true;
}

static hhsm_error_t hhsm_pq_build_key_blob(hhsm_object_record_t *record,uint8_t kind,
        hhsm_mechanism_t mechanism,uint32_t variant,const uint8_t *params_data,size_t params_len,
        const uint8_t *priv,size_t priv_len,const uint8_t *pub,size_t pub_len)
{
    hhsm_asym_field_t fields[4];
    size_t count=0U;
    memset(fields,0,sizeof(fields));
    if((priv!=NULL)&&(priv_len>0U))
    {
        fields[count].tag=HHSM_PQ_TAG_PRIVATE;
        fields[count].data=priv;
        fields[count].length=priv_len;
        count++;
    }
    if((pub!=NULL)&&(pub_len>0U))
    {
        fields[count].tag=HHSM_PQ_TAG_PUBLIC;
        fields[count].data=pub;
        fields[count].length=pub_len;
        count++;
    }
    uint8_t variant_bytes[4];
    const uint8_t *param_bytes=params_data;
    size_t param_length=params_len;
    if(param_bytes==NULL)
    {
        hhsm_asym_put_u32_le(variant_bytes,variant);
        param_bytes=variant_bytes;
        param_length=sizeof(variant_bytes);
    }
    fields[count].tag=HHSM_PQ_TAG_PARAMS;
    fields[count].data=param_bytes;
    fields[count].length=param_length;
    count++;
    size_t built=0U;
    if(!hhsm_asym_blob_build(kind,(uint16_t)mechanism,fields,count,
            record->material,sizeof(record->material),&built))
    {
        return HHSM_ERR_BUFFER_TOO_SMALL;
    }
    record->material_length=built;
    return HHSM_OK;
}

hhsm_error_t hhsm_mech_pq_prepare_import(hhsm_object_class_t object_class,hhsm_mechanism_t algorithm,
        const uint8_t *material,size_t material_length,const hhsm_mechanism_params_t *params,
        uint8_t *output,size_t output_capacity,size_t *output_length)
{
    if((material==NULL)||(output==NULL)||(output_length==NULL)) return HHSM_ERR_INVALID_ARGUMENT;
    *output_length=0U;
    if((object_class!=HHSM_OBJECT_CLASS_PRIVATE_KEY)&&(object_class!=HHSM_OBJECT_CLASS_PUBLIC_KEY))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    bool is_private=(object_class==HHSM_OBJECT_CLASS_PRIVATE_KEY);
    if(hhsm_pq_is_kem(algorithm))
    {
        uint32_t variant=0U;
        hhsm_pq_kem_params_t kp;
        if(!hhsm_pq_kem_from_params(algorithm,params,&variant,&kp)) return HHSM_ERR_INVALID_ARGUMENT;
        const uint8_t *priv=NULL;
        const uint8_t *pub=NULL;
        size_t priv_len=0U;
        size_t pub_len=0U;
        if(is_private)
        {
            if(material_length!=kp.secret_key_bytes) return HHSM_ERR_INVALID_ARGUMENT;
            priv=material;
            priv_len=material_length;
            uint8_t *derived=(uint8_t *)hhsm_mech_alloc(NULL,kp.public_key_bytes);
            if(derived==NULL) return HHSM_ERR_NO_MEMORY;
            if(!hhsm_pq_derive_public(algorithm,variant,priv,priv_len,derived,kp.public_key_bytes,&pub_len))
            {
                hhsm_mech_free(NULL,derived,kp.public_key_bytes);
                return HHSM_ERR_INVALID_ARGUMENT;
            }
            hhsm_asym_field_t fields[3];
            uint8_t variant_bytes[4];
            hhsm_asym_put_u32_le(variant_bytes,variant);
            memset(fields,0,sizeof(fields));
            fields[0].tag=HHSM_PQ_TAG_PRIVATE; fields[0].data=priv; fields[0].length=priv_len;
            fields[1].tag=HHSM_PQ_TAG_PUBLIC; fields[1].data=derived; fields[1].length=pub_len;
            fields[2].tag=HHSM_PQ_TAG_PARAMS; fields[2].data=variant_bytes; fields[2].length=sizeof(variant_bytes);
            size_t needed=hhsm_asym_blob_size(fields,3U);
            hhsm_error_t err=HHSM_OK;
            if(output_capacity<needed) err=HHSM_ERR_BUFFER_TOO_SMALL;
            else if(!hhsm_asym_blob_build(HHSM_ASYM_KIND_PRIVATE,(uint16_t)algorithm,fields,3U,
                    output,output_capacity,output_length)) err=HHSM_ERR_BUFFER_TOO_SMALL;
            hsecure_zero(derived,kp.public_key_bytes);
            hhsm_mech_free(NULL,derived,kp.public_key_bytes);
            return err;
        }
        if(material_length!=kp.public_key_bytes) return HHSM_ERR_INVALID_ARGUMENT;
        if(!hhsm_pq_public_valid(algorithm,variant,material)) return HHSM_ERR_INVALID_ARGUMENT;
        pub=material;
        pub_len=material_length;
        hhsm_asym_field_t fields[2];
        uint8_t variant_bytes[4];
        hhsm_asym_put_u32_le(variant_bytes,variant);
        memset(fields,0,sizeof(fields));
        fields[0].tag=HHSM_PQ_TAG_PUBLIC; fields[0].data=pub; fields[0].length=pub_len;
        fields[1].tag=HHSM_PQ_TAG_PARAMS; fields[1].data=variant_bytes; fields[1].length=sizeof(variant_bytes);
        if(!hhsm_asym_blob_build(HHSM_ASYM_KIND_PUBLIC,(uint16_t)algorithm,fields,2U,
                output,output_capacity,output_length))
        {
            return HHSM_ERR_BUFFER_TOO_SMALL;
        }
        return HHSM_OK;
    }
    if(hhsm_pq_is_signature(algorithm))
    {
        uint32_t variant=0U;
        hhsm_pq_sig_params_t sp;
        if(!hhsm_pq_sig_from_params(algorithm,params,&variant,&sp)) return HHSM_ERR_INVALID_ARGUMENT;
        if(is_private)
        {
            if(material_length!=sp.secret_key_bytes) return HHSM_ERR_INVALID_ARGUMENT;
            uint8_t *derived=(uint8_t *)hhsm_mech_alloc(NULL,sp.public_key_bytes);
            if(derived==NULL) return HHSM_ERR_NO_MEMORY;
            size_t pub_len=0U;
            if(!hhsm_pq_derive_public(algorithm,variant,material,material_length,
                    derived,sp.public_key_bytes,&pub_len))
            {
                hhsm_mech_free(NULL,derived,sp.public_key_bytes);
                return HHSM_ERR_INVALID_ARGUMENT;
            }
            hhsm_asym_field_t fields[3];
            uint8_t variant_bytes[4];
            hhsm_asym_put_u32_le(variant_bytes,variant);
            memset(fields,0,sizeof(fields));
            fields[0].tag=HHSM_PQ_TAG_PRIVATE; fields[0].data=material; fields[0].length=material_length;
            fields[1].tag=HHSM_PQ_TAG_PUBLIC; fields[1].data=derived; fields[1].length=pub_len;
            fields[2].tag=HHSM_PQ_TAG_PARAMS; fields[2].data=variant_bytes; fields[2].length=sizeof(variant_bytes);
            size_t needed=hhsm_asym_blob_size(fields,3U);
            hhsm_error_t err=HHSM_OK;
            if(output_capacity<needed) err=HHSM_ERR_BUFFER_TOO_SMALL;
            else if(!hhsm_asym_blob_build(HHSM_ASYM_KIND_PRIVATE,(uint16_t)algorithm,fields,3U,
                    output,output_capacity,output_length)) err=HHSM_ERR_BUFFER_TOO_SMALL;
            hsecure_zero(derived,sp.public_key_bytes);
            hhsm_mech_free(NULL,derived,sp.public_key_bytes);
            return err;
        }
        if(material_length!=sp.public_key_bytes) return HHSM_ERR_INVALID_ARGUMENT;
        if(!hhsm_pq_public_valid(algorithm,variant,material)) return HHSM_ERR_INVALID_ARGUMENT;
        hhsm_asym_field_t fields[2];
        uint8_t variant_bytes[4];
        hhsm_asym_put_u32_le(variant_bytes,variant);
        memset(fields,0,sizeof(fields));
        fields[0].tag=HHSM_PQ_TAG_PUBLIC; fields[0].data=material; fields[0].length=material_length;
        fields[1].tag=HHSM_PQ_TAG_PARAMS; fields[1].data=variant_bytes; fields[1].length=sizeof(variant_bytes);
        if(!hhsm_asym_blob_build(HHSM_ASYM_KIND_PUBLIC,(uint16_t)algorithm,fields,2U,
                output,output_capacity,output_length))
        {
            return HHSM_ERR_BUFFER_TOO_SMALL;
        }
        return HHSM_OK;
    }
    return HHSM_ERR_NOT_SUPPORTED;
}

static hhsm_error_t hhsm_pq_kem_keypair(hhsm_mechanism_t mechanism,uint32_t variant,const hhsm_pq_kem_params_t *kp,
        const hhsm_mechanism_params_t *params,uint8_t *pub,uint8_t *priv)
{
    bool deterministic=(params!=NULL)&&
        (((params->flags&HHSM_PARAM_FLAG_DETERMINISTIC)!=0U)||(params->seed!=NULL)||(params->seed_length>0U));
    const uint8_t *seed=(params!=NULL)?params->seed:NULL;
    size_t seed_len=(params!=NULL)?params->seed_length:0U;
    if(deterministic)
    {
        if((seed==NULL)||(seed_len!=kp->keypair_coins_bytes)) return HHSM_ERR_INVALID_ARGUMENT;
    }
    bool ok=false;
    switch(mechanism)
    {
    case HHSM_MECH_ML_KEM:
    {
        if(deterministic)
        {
            switch(variant)
            {
            case HHSM_MLKEM_512: ok=hmlkem512_keypair_derand(pub,priv,seed); break;
            case HHSM_MLKEM_768: ok=hmlkem768_keypair_derand(pub,priv,seed); break;
            case HHSM_MLKEM_1024: ok=hmlkem1024_keypair_derand(pub,priv,seed); break;
            default: break;
            }
        }
        else
        {
            switch(variant)
            {
            case HHSM_MLKEM_512: ok=hmlkem512_keypair(pub,priv); break;
            case HHSM_MLKEM_768: ok=hmlkem768_keypair(pub,priv); break;
            case HHSM_MLKEM_1024: ok=hmlkem1024_keypair(pub,priv); break;
            default: break;
            }
        }
        break;
    }
    case HHSM_MECH_FRODO_KEM:
    {
        hfrodokem_algorithm_t alg=HFRODOKEM_640_AES;
        switch(variant)
        {
        case HHSM_FRODOKEM_640_AES: alg=HFRODOKEM_640_AES; break;
        case HHSM_FRODOKEM_640_SHAKE: alg=HFRODOKEM_640_SHAKE; break;
        case HHSM_FRODOKEM_976_AES: alg=HFRODOKEM_976_AES; break;
        case HHSM_FRODOKEM_976_SHAKE: alg=HFRODOKEM_976_SHAKE; break;
        case HHSM_FRODOKEM_1344_AES: alg=HFRODOKEM_1344_AES; break;
        case HHSM_FRODOKEM_1344_SHAKE: alg=HFRODOKEM_1344_SHAKE; break;
        default: break;
        }
        ok=deterministic?hfrodokem_keypair_derand(alg,pub,priv,seed):hfrodokem_keypair(alg,pub,priv);
        break;
    }
    case HHSM_MECH_SNTRUP_KEM:
    {
        hsntrup_algorithm_t alg=(variant==HHSM_SNTRUP_857)?HSNTRUP_857:HSNTRUP_761;
        ok=deterministic?hsntrup_keypair_derand(alg,pub,priv,seed):hsntrup_keypair(alg,pub,priv);
        break;
    }
    case HHSM_MECH_HYBRID_KEM:
    {
        const hhsm_pq_hybrid_params_t *h=hhsm_pq_hybrid_params(variant,NULL);
        if(h==NULL) return HHSM_ERR_INVALID_ARGUMENT;
        if(deterministic)
        {
            const uint8_t *mlkem_coins=seed;
            const uint8_t *ec_priv=seed+hmlxkem_mlkem_keypair_coins_size(h->algorithm);
            ok=hmlxkem_keypair_derand(h->algorithm,pub,priv,mlkem_coins,ec_priv);
        }
        else
        {
            ok=hmlxkem_keypair(h->algorithm,pub,priv);
        }
        break;
    }
    default:
        return HHSM_ERR_NOT_SUPPORTED;
    }
    return ok?HHSM_OK:HHSM_ERR_INTERNAL;
}

hhsm_error_t hhsm_mech_pq_generate_key(hhsm_object_record_t *record,
        const hhsm_mechanism_params_t *params,const hhsm_services_t *services)
{
    (void)services;
    if((record==NULL)||(record->object_class!=HHSM_OBJECT_CLASS_PRIVATE_KEY))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_mechanism_t mechanism=record->algorithm;
    if(hhsm_pq_is_kem(mechanism))
    {
        uint32_t variant=0U;
        hhsm_pq_kem_params_t kp;
        if(!hhsm_pq_kem_from_params(mechanism,params,&variant,&kp)) return HHSM_ERR_INVALID_ARGUMENT;
        if((kp.public_key_bytes>HHSM_SOFT_MAX_OBJECT_BYTES)||(kp.secret_key_bytes>HHSM_SOFT_MAX_OBJECT_BYTES))
        {
            return HHSM_ERR_BUFFER_TOO_SMALL;
        }
        uint8_t *pub=(uint8_t *)hhsm_mech_alloc(services,kp.public_key_bytes);
        uint8_t *priv=(uint8_t *)hhsm_mech_alloc(services,kp.secret_key_bytes);
        if((pub==NULL)||(priv==NULL))
        {
            hhsm_mech_free(services,pub,kp.public_key_bytes);
            hhsm_mech_free(services,priv,kp.secret_key_bytes);
            return HHSM_ERR_NO_MEMORY;
        }
        memset(pub,0,kp.public_key_bytes);
        memset(priv,0,kp.secret_key_bytes);
        hhsm_error_t err=hhsm_pq_kem_keypair(mechanism,variant,&kp,params,pub,priv);
        if(err==HHSM_OK)
        {
            err=hhsm_pq_build_key_blob(record,HHSM_ASYM_KIND_PRIVATE,mechanism,variant,
                    NULL,0U,priv,kp.secret_key_bytes,pub,kp.public_key_bytes);
        }
        hsecure_zero(pub,kp.public_key_bytes);
        hsecure_zero(priv,kp.secret_key_bytes);
        hhsm_mech_free(services,pub,kp.public_key_bytes);
        hhsm_mech_free(services,priv,kp.secret_key_bytes);
        if(err!=HHSM_OK)
        {
            hsecure_zero(record->material,sizeof(record->material));
            record->material_length=0U;
        }
        return err;
    }
    if(hhsm_pq_is_signature(mechanism))
    {
        uint32_t variant=0U;
        hhsm_pq_sig_params_t sp;
        if(!hhsm_pq_sig_from_params(mechanism,params,&variant,&sp)) return HHSM_ERR_INVALID_ARGUMENT;
        if((sp.public_key_bytes>HHSM_SOFT_MAX_OBJECT_BYTES)||(sp.secret_key_bytes>HHSM_SOFT_MAX_OBJECT_BYTES))
        {
            return HHSM_ERR_BUFFER_TOO_SMALL;
        }
        bool deterministic=(params!=NULL)&&
            (((params->flags&HHSM_PARAM_FLAG_DETERMINISTIC)!=0U)||(params->seed!=NULL)||(params->seed_length>0U));
        const uint8_t *seed=(params!=NULL)?params->seed:NULL;
        size_t seed_len=(params!=NULL)?params->seed_length:0U;
        if(deterministic && ((seed==NULL)||(seed_len!=sp.seed_bytes))) return HHSM_ERR_INVALID_ARGUMENT;
        uint8_t *pub=(uint8_t *)hhsm_mech_alloc(services,sp.public_key_bytes);
        uint8_t *priv=(uint8_t *)hhsm_mech_alloc(services,sp.secret_key_bytes);
        if((pub==NULL)||(priv==NULL))
        {
            hhsm_mech_free(services,pub,sp.public_key_bytes);
            hhsm_mech_free(services,priv,sp.secret_key_bytes);
            return HHSM_ERR_NO_MEMORY;
        }
        memset(pub,0,sp.public_key_bytes);
        memset(priv,0,sp.secret_key_bytes);
        bool ok=false;
        if(mechanism==HHSM_MECH_ML_DSA)
        {
            if(deterministic)
            {
                switch(variant)
                {
                case HHSM_MLDSA_44: ok=hmldsa44_keypair_derand(pub,priv,seed); break;
                case HHSM_MLDSA_65: ok=hmldsa65_keypair_derand(pub,priv,seed); break;
                case HHSM_MLDSA_87: ok=hmldsa87_keypair_derand(pub,priv,seed); break;
                default: break;
                }
            }
            else
            {
                switch(variant)
                {
                case HHSM_MLDSA_44: ok=hmldsa44_keypair(pub,priv); break;
                case HHSM_MLDSA_65: ok=hmldsa65_keypair(pub,priv); break;
                case HHSM_MLDSA_87: ok=hmldsa87_keypair(pub,priv); break;
                default: break;
                }
            }
        }
        else if(mechanism==HHSM_MECH_SLH_DSA)
        {
            switch(variant)
            {
            case HHSM_SLHDSA_SHA2_128S:
                ok=deterministic?hslhdsa_sha2_128s_keypair_derand(pub,priv,seed):hslhdsa_sha2_128s_keypair(pub,priv); break;
            case HHSM_SLHDSA_SHA2_128F:
                ok=deterministic?hslhdsa_sha2_128f_keypair_derand(pub,priv,seed):hslhdsa_sha2_128f_keypair(pub,priv); break;
            case HHSM_SLHDSA_SHA2_192S:
                ok=deterministic?hslhdsa_sha2_192s_keypair_derand(pub,priv,seed):hslhdsa_sha2_192s_keypair(pub,priv); break;
            case HHSM_SLHDSA_SHA2_192F:
                ok=deterministic?hslhdsa_sha2_192f_keypair_derand(pub,priv,seed):hslhdsa_sha2_192f_keypair(pub,priv); break;
            case HHSM_SLHDSA_SHA2_256S:
                ok=deterministic?hslhdsa_sha2_256s_keypair_derand(pub,priv,seed):hslhdsa_sha2_256s_keypair(pub,priv); break;
            case HHSM_SLHDSA_SHA2_256F:
                ok=deterministic?hslhdsa_sha2_256f_keypair_derand(pub,priv,seed):hslhdsa_sha2_256f_keypair(pub,priv); break;
            case HHSM_SLHDSA_SHAKE_128S:
                ok=deterministic?hslhdsa_shake_128s_keypair_derand(pub,priv,seed):hslhdsa_shake_128s_keypair(pub,priv); break;
            case HHSM_SLHDSA_SHAKE_128F:
                ok=deterministic?hslhdsa_shake_128f_keypair_derand(pub,priv,seed):hslhdsa_shake_128f_keypair(pub,priv); break;
            case HHSM_SLHDSA_SHAKE_192S:
                ok=deterministic?hslhdsa_shake_192s_keypair_derand(pub,priv,seed):hslhdsa_shake_192s_keypair(pub,priv); break;
            case HHSM_SLHDSA_SHAKE_192F:
                ok=deterministic?hslhdsa_shake_192f_keypair_derand(pub,priv,seed):hslhdsa_shake_192f_keypair(pub,priv); break;
            case HHSM_SLHDSA_SHAKE_256S:
                ok=deterministic?hslhdsa_shake_256s_keypair_derand(pub,priv,seed):hslhdsa_shake_256s_keypair(pub,priv); break;
            case HHSM_SLHDSA_SHAKE_256F:
                ok=deterministic?hslhdsa_shake_256f_keypair_derand(pub,priv,seed):hslhdsa_shake_256f_keypair(pub,priv); break;
            default: break;
            }
        }
        else if(mechanism==HHSM_MECH_FALCON)
        {
            hfalcon_algorithm_t alg=(variant==HHSM_FALCON_1024)?HFALCON_1024:HFALCON_512;
            ok=deterministic?hfalcon_keypair_derand(alg,pub,priv,seed):hfalcon_keypair(alg,pub,priv);
        }
        hhsm_error_t err=ok?HHSM_OK:HHSM_ERR_INTERNAL;
        if(err==HHSM_OK)
        {
            err=hhsm_pq_build_key_blob(record,HHSM_ASYM_KIND_PRIVATE,mechanism,variant,
                    NULL,0U,priv,sp.secret_key_bytes,pub,sp.public_key_bytes);
        }
        hsecure_zero(pub,sp.public_key_bytes);
        hsecure_zero(priv,sp.secret_key_bytes);
        hhsm_mech_free(services,pub,sp.public_key_bytes);
        hhsm_mech_free(services,priv,sp.secret_key_bytes);
        if(err!=HHSM_OK)
        {
            hsecure_zero(record->material,sizeof(record->material));
            record->material_length=0U;
        }
        return err;
    }
    return HHSM_ERR_NOT_SUPPORTED;
}

hhsm_error_t hhsm_mech_pq_validate_key(const hhsm_object_record_t *record)
{
    if(record==NULL) return HHSM_ERR_INVALID_ARGUMENT;
    bool is_private=(record->object_class==HHSM_OBJECT_CLASS_PRIVATE_KEY);
    bool is_public=(record->object_class==HHSM_OBJECT_CLASS_PUBLIC_KEY);
    if((!is_private)&&(!is_public)) return HHSM_ERR_INVALID_ARGUMENT;
    hhsm_asym_blob_t blob;
    uint32_t variant=0U;
    const uint8_t *priv=NULL;
    const uint8_t *pub=NULL;
    size_t priv_len=0U,pub_len=0U;
    if(!hhsm_pq_parse_blob(record->material,record->material_length,is_private,record->algorithm,
            &blob,&variant,&priv,&priv_len,&pub,&pub_len))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if(is_private)
    {
        if((blob.kind!=HHSM_ASYM_KIND_PRIVATE)||(priv==NULL)) return HHSM_ERR_INVALID_ARGUMENT;
        hhsm_pq_sig_params_t sp;
        hhsm_pq_kem_params_t kp;
        size_t expected=0U;
        if(hhsm_pq_is_kem(record->algorithm))
        {
            if(!hhsm_pq_kem_params_from_variant(record->algorithm,variant,&kp))
                return HHSM_ERR_INVALID_ARGUMENT;
            expected=kp.public_key_bytes;
        }
        else
        {
            if(!hhsm_pq_sig_params_from_variant(record->algorithm,variant,&sp))
                return HHSM_ERR_INVALID_ARGUMENT;
            expected=sp.public_key_bytes;
        }
        uint8_t *derived=(uint8_t *)hhsm_mech_alloc(NULL,expected);
        if(derived==NULL) return HHSM_ERR_NO_MEMORY;
        size_t derived_len=0U;
        bool ok=hhsm_pq_derive_public(record->algorithm,variant,priv,priv_len,derived,expected,&derived_len);
        if(ok) ok=hhsm_pq_public_valid(record->algorithm,variant,derived);
        if(ok&&(pub!=NULL))
        {
            ok=(pub_len==derived_len)&&(memcmp(pub,derived,derived_len)==0);
        }
        hsecure_zero(derived,expected);
        hhsm_mech_free(NULL,derived,expected);
        if(!ok) return HHSM_ERR_INVALID_ARGUMENT;
        if(record->algorithm==HHSM_MECH_FALCON)
        {
            hhsm_pq_sig_params_t sp;
            if(!hhsm_pq_falcon_params(variant,&sp)) return HHSM_ERR_INVALID_ARGUMENT;
            if(priv[0]!=(uint8_t)(0x50U+((variant==HHSM_FALCON_1024)?10U:9U)))
            {
                return HHSM_ERR_INVALID_ARGUMENT;
            }
        }
        return HHSM_OK;
    }
    if((blob.kind!=HHSM_ASYM_KIND_PUBLIC)||(pub==NULL)) return HHSM_ERR_INVALID_ARGUMENT;
    if(!hhsm_pq_public_valid(record->algorithm,variant,pub)) return HHSM_ERR_INVALID_ARGUMENT;
    return HHSM_OK;
}

hhsm_error_t hhsm_mech_pq_export_public_key(const hhsm_object_record_t *record,
        uint8_t *output,size_t output_capacity,size_t *output_length,const hhsm_services_t *services)
{
    (void)services;
    if((record==NULL)||(output_length==NULL)) return HHSM_ERR_INVALID_ARGUMENT;
    *output_length=0U;
    if(record->object_class!=HHSM_OBJECT_CLASS_PRIVATE_KEY) return HHSM_ERR_POLICY;
    hhsm_asym_blob_t blob;
    uint32_t variant=0U;
    const uint8_t *priv=NULL;
    const uint8_t *pub=NULL;
    size_t priv_len=0U,pub_len=0U;
    if(!hhsm_pq_parse_blob(record->material,record->material_length,true,record->algorithm,
            &blob,&variant,&priv,&priv_len,&pub,&pub_len))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    const hhsm_asym_field_t *param_field=hhsm_asym_field_find(&blob,HHSM_PQ_TAG_PARAMS);
    if((param_field==NULL)||(param_field->length!=4U)) return HHSM_ERR_INVALID_ARGUMENT;
    size_t expected=0U;
    if(hhsm_pq_is_kem(record->algorithm))
    {
        hhsm_pq_kem_params_t kp;
        if(!hhsm_pq_kem_params_from_variant(record->algorithm,variant,&kp)) return HHSM_ERR_INVALID_ARGUMENT;
        expected=kp.public_key_bytes;
    }
    else if(hhsm_pq_is_signature(record->algorithm))
    {
        hhsm_pq_sig_params_t sp;
        if(!hhsm_pq_sig_params_from_variant(record->algorithm,variant,&sp)) return HHSM_ERR_INVALID_ARGUMENT;
        expected=sp.public_key_bytes;
    }
    else
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if(expected==0U) return HHSM_ERR_INVALID_ARGUMENT;
    uint8_t *derived=NULL;
    const uint8_t *pub_data=pub;
    if(pub_data==NULL)
    {
        derived=(uint8_t *)hhsm_mech_alloc(services,expected);
        if(derived==NULL) return HHSM_ERR_NO_MEMORY;
        if(!hhsm_pq_derive_public(record->algorithm,variant,priv,priv_len,
                derived,expected,&pub_len))
        {
            hsecure_zero(derived,expected);
            hhsm_mech_free(services,derived,expected);
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        pub_data=derived;
    }
    hhsm_asym_field_t fields[2];
    memset(fields,0,sizeof(fields));
    fields[0].tag=HHSM_PQ_TAG_PUBLIC; fields[0].data=pub_data; fields[0].length=pub_len;
    fields[1].tag=HHSM_PQ_TAG_PARAMS; fields[1].data=param_field->data; fields[1].length=param_field->length;
    size_t needed=hhsm_asym_blob_size(fields,2U);
    hhsm_error_t err=HHSM_OK;
    if((output==NULL)||(output_capacity<needed))
    {
        *output_length=needed;
        err=HHSM_ERR_BUFFER_TOO_SMALL;
    }
    else
    {
        size_t built=0U;
        if(!hhsm_asym_blob_build(HHSM_ASYM_KIND_PUBLIC,(uint16_t)record->algorithm,fields,2U,
                output,output_capacity,&built))
        {
            err=HHSM_ERR_BUFFER_TOO_SMALL;
        }
        else
        {
            *output_length=built;
        }
    }
    if(derived!=NULL)
    {
        hsecure_zero(derived,expected);
        hhsm_mech_free(services,derived,expected);
    }
    return err;
}

static hhsm_error_t hhsm_pq_kem_operation(hhsm_mech_context_t *ctx,uint8_t *output,size_t capacity,size_t *outlen)
{
    if(outlen==NULL) return HHSM_ERR_INVALID_ARGUMENT;
    *outlen=0U;
    const hhsm_mechanism_params_t *params=&ctx->params;
    if((params->shared_secret==NULL)||(params->shared_secret_length==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    *params->shared_secret_length=0U;
    bool encapsulate=(ctx->kind==HHSM_OPERATION_KIND_ENCRYPT);
    hhsm_asym_blob_t blob;
    uint32_t variant=0U;
    const uint8_t *priv=NULL;
    const uint8_t *pub=NULL;
    size_t priv_len=0U,pub_len=0U;
    if(!hhsm_pq_parse_blob(ctx->key,ctx->key_length,false,ctx->mechanism,
            &blob,&variant,&priv,&priv_len,&pub,&pub_len))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if((params->variant!=0U)&&(params->variant!=variant))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_pq_kem_params_t kp;
    if(!hhsm_pq_kem_params_from_variant(ctx->mechanism,variant,&kp))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if(params->shared_secret_capacity<kp.shared_secret_bytes)
    {
        return HHSM_ERR_BUFFER_TOO_SMALL;
    }
    bool deterministic=((params->flags&HHSM_PARAM_FLAG_DETERMINISTIC)!=0U)||
                       (params->randomizer!=NULL)||(params->randomizer_length>0U);
    if(deterministic && ((params->randomizer==NULL)||(params->randomizer_length!=kp.encaps_coins_bytes)))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    bool ok=false;
    if(encapsulate)
    {
        if(blob.kind!=HHSM_ASYM_KIND_PUBLIC)
        {
            return HHSM_ERR_POLICY;
        }
        if(pub==NULL) return HHSM_ERR_INVALID_ARGUMENT;
        if(!hhsm_pq_public_valid(ctx->mechanism,variant,pub))
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        if((output==NULL)||(capacity<kp.ciphertext_bytes))
        {
            return HHSM_ERR_BUFFER_TOO_SMALL;
        }
        memset(output,0,capacity);
        const uint8_t *coins=deterministic?params->randomizer:NULL;
        switch(ctx->mechanism)
        {
        case HHSM_MECH_ML_KEM:
            if(deterministic)
            {
                switch(variant)
                {
                case HHSM_MLKEM_512: ok=hmlkem512_encaps_derand(output,params->shared_secret,pub,coins); break;
                case HHSM_MLKEM_768: ok=hmlkem768_encaps_derand(output,params->shared_secret,pub,coins); break;
                case HHSM_MLKEM_1024: ok=hmlkem1024_encaps_derand(output,params->shared_secret,pub,coins); break;
                default: break;
                }
            }
            else
            {
                switch(variant)
                {
                case HHSM_MLKEM_512: ok=hmlkem512_encaps(output,params->shared_secret,pub); break;
                case HHSM_MLKEM_768: ok=hmlkem768_encaps(output,params->shared_secret,pub); break;
                case HHSM_MLKEM_1024: ok=hmlkem1024_encaps(output,params->shared_secret,pub); break;
                default: break;
                }
            }
            break;
        case HHSM_MECH_FRODO_KEM:
        {
            hfrodokem_algorithm_t alg=HFRODOKEM_640_AES;
            switch(variant)
            {
            case HHSM_FRODOKEM_640_AES: alg=HFRODOKEM_640_AES; break;
            case HHSM_FRODOKEM_640_SHAKE: alg=HFRODOKEM_640_SHAKE; break;
            case HHSM_FRODOKEM_976_AES: alg=HFRODOKEM_976_AES; break;
            case HHSM_FRODOKEM_976_SHAKE: alg=HFRODOKEM_976_SHAKE; break;
            case HHSM_FRODOKEM_1344_AES: alg=HFRODOKEM_1344_AES; break;
            case HHSM_FRODOKEM_1344_SHAKE: alg=HFRODOKEM_1344_SHAKE; break;
            default: break;
            }
            ok=deterministic?hfrodokem_encaps_derand(alg,output,params->shared_secret,pub,coins):
                             hfrodokem_encaps(alg,output,params->shared_secret,pub);
            break;
        }
        case HHSM_MECH_SNTRUP_KEM:
        {
            hsntrup_algorithm_t alg=(variant==HHSM_SNTRUP_857)?HSNTRUP_857:HSNTRUP_761;
            ok=deterministic?hsntrup_encaps_derand(alg,output,params->shared_secret,pub,coins):
                             hsntrup_encaps(alg,output,params->shared_secret,pub);
            break;
        }
        case HHSM_MECH_HYBRID_KEM:
        {
            const hhsm_pq_hybrid_params_t *h=hhsm_pq_hybrid_params(variant,NULL);
            if(h==NULL) return HHSM_ERR_INVALID_ARGUMENT;
            if(deterministic)
            {
                const uint8_t *mlkem_coins=coins;
                const uint8_t *ec_priv=coins+HMLKEM512_ENCAPS_COINS_BYTES;
                ok=hmlxkem_encaps_derand(h->algorithm,output,params->shared_secret,pub,mlkem_coins,ec_priv);
            }
            else
            {
                ok=hmlxkem_encaps(h->algorithm,output,params->shared_secret,pub);
            }
            break;
        }
        default:
            return HHSM_ERR_NOT_SUPPORTED;
        }
        if(!ok)
        {
            if(output!=NULL) hsecure_zero(output,capacity);
            hsecure_zero(params->shared_secret,params->shared_secret_capacity);
            *params->shared_secret_length=0U;
            return HHSM_ERR_INTERNAL;
        }
        *outlen=kp.ciphertext_bytes;
        *params->shared_secret_length=kp.shared_secret_bytes;
        return HHSM_OK;
    }
    if(blob.kind!=HHSM_ASYM_KIND_PRIVATE)
    {
        return HHSM_ERR_POLICY;
    }
    if(priv==NULL) return HHSM_ERR_INVALID_ARGUMENT;
    if((ctx->input==NULL)||(ctx->input_length!=kp.ciphertext_bytes))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    switch(ctx->mechanism)
    {
    case HHSM_MECH_ML_KEM:
        switch(variant)
        {
        case HHSM_MLKEM_512: ok=hmlkem512_decaps(params->shared_secret,ctx->input,priv); break;
        case HHSM_MLKEM_768: ok=hmlkem768_decaps(params->shared_secret,ctx->input,priv); break;
        case HHSM_MLKEM_1024: ok=hmlkem1024_decaps(params->shared_secret,ctx->input,priv); break;
        default: break;
        }
        break;
    case HHSM_MECH_FRODO_KEM:
    {
        hfrodokem_algorithm_t alg=HFRODOKEM_640_AES;
        switch(variant)
        {
        case HHSM_FRODOKEM_640_AES: alg=HFRODOKEM_640_AES; break;
        case HHSM_FRODOKEM_640_SHAKE: alg=HFRODOKEM_640_SHAKE; break;
        case HHSM_FRODOKEM_976_AES: alg=HFRODOKEM_976_AES; break;
        case HHSM_FRODOKEM_976_SHAKE: alg=HFRODOKEM_976_SHAKE; break;
        case HHSM_FRODOKEM_1344_AES: alg=HFRODOKEM_1344_AES; break;
        case HHSM_FRODOKEM_1344_SHAKE: alg=HFRODOKEM_1344_SHAKE; break;
        default: break;
        }
        ok=hfrodokem_decaps(alg,params->shared_secret,ctx->input,priv);
        break;
    }
    case HHSM_MECH_SNTRUP_KEM:
    {
        hsntrup_algorithm_t alg=(variant==HHSM_SNTRUP_857)?HSNTRUP_857:HSNTRUP_761;
        ok=hsntrup_decaps(alg,params->shared_secret,ctx->input,priv);
        break;
    }
    case HHSM_MECH_HYBRID_KEM:
    {
        const hhsm_pq_hybrid_params_t *h=hhsm_pq_hybrid_params(variant,NULL);
        if(h==NULL) return HHSM_ERR_INVALID_ARGUMENT;
        ok=hmlxkem_decaps(h->algorithm,params->shared_secret,ctx->input,priv);
        break;
    }
    default:
        return HHSM_ERR_NOT_SUPPORTED;
    }
    if(!ok)
    {
        hsecure_zero(params->shared_secret,params->shared_secret_capacity);
        *params->shared_secret_length=0U;
        return HHSM_ERR_AUTHENTICATION;
    }
    *outlen=0U;
    *params->shared_secret_length=kp.shared_secret_bytes;
    return HHSM_OK;
}

static bool hhsm_pq_mldsa_hash_map(hhsm_hash_algorithm_t hash,hmldsa_hash_algorithm_t *out)
{
    if(out==NULL) return false;
    switch(hash)
    {
    case HHSM_HASH_SHA256: *out=HMLDSA_HASH_SHA256; return true;
    case HHSM_HASH_SHA384: *out=HMLDSA_HASH_SHA384; return true;
    case HHSM_HASH_SHA512: *out=HMLDSA_HASH_SHA512; return true;
    case HHSM_HASH_SHA224: *out=HMLDSA_HASH_SHA224; return true;
    case HHSM_HASH_SHA512_224: *out=HMLDSA_HASH_SHA512_224; return true;
    case HHSM_HASH_SHA512_256: *out=HMLDSA_HASH_SHA512_256; return true;
    case HHSM_HASH_SHA3_224: *out=HMLDSA_HASH_SHA3_224; return true;
    case HHSM_HASH_SHA3_256: *out=HMLDSA_HASH_SHA3_256; return true;
    case HHSM_HASH_SHA3_384: *out=HMLDSA_HASH_SHA3_384; return true;
    case HHSM_HASH_SHA3_512: *out=HMLDSA_HASH_SHA3_512; return true;
    case HHSM_HASH_SHAKE128: *out=HMLDSA_HASH_SHAKE128; return true;
    case HHSM_HASH_SHAKE256: *out=HMLDSA_HASH_SHAKE256; return true;
    default: return false;
    }
}

static const uint8_t hhsm_pq_empty_message[1]={0};

static hhsm_error_t hhsm_pq_sign_verify_operation(hhsm_mech_context_t *ctx,uint8_t *output,size_t capacity,size_t *outlen)
{
    if(outlen==NULL) return HHSM_ERR_INVALID_ARGUMENT;
    *outlen=0U;
    bool sign=(ctx->kind==HHSM_OPERATION_KIND_SIGN);
    hhsm_asym_blob_t blob;
    uint32_t variant=0U;
    const uint8_t *priv=NULL;
    const uint8_t *pub=NULL;
    size_t priv_len=0U,pub_len=0U;
    if(!hhsm_pq_parse_blob(ctx->key,ctx->key_length,sign,ctx->mechanism,
            &blob,&variant,&priv,&priv_len,&pub,&pub_len))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if((ctx->params.variant!=0U)&&(ctx->params.variant!=variant))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_pq_sig_params_t sp;
    if(!hhsm_pq_sig_params_from_variant(ctx->mechanism,variant,&sp)) return HHSM_ERR_INVALID_ARGUMENT;
    const uint8_t *message=(ctx->input!=NULL)?ctx->input:hhsm_pq_empty_message;
    size_t message_length=ctx->input_length;
    const uint8_t *context=ctx->params.context;
    size_t context_length=ctx->params.context_length;
    if((context==NULL)&&(context_length==0U)) context=hhsm_pq_empty_message;
    bool deterministic=((ctx->params.flags&HHSM_PARAM_FLAG_DETERMINISTIC)!=0U)||
                       (ctx->params.randomizer!=NULL)||(ctx->params.randomizer_length>0U);
    if(deterministic && ((ctx->params.randomizer==NULL)||(ctx->params.randomizer_length!=sp.randomizer_bytes)))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    const uint8_t *randomizer=deterministic?ctx->params.randomizer:NULL;
    if(ctx->mechanism==HHSM_MECH_ML_DSA)
    {
        uint32_t mode=ctx->params.mode;
        if(mode==HHSM_SIGNATURE_MODE_EXTERNAL_MU)
        {
            const uint8_t *mu=ctx->params.mu;
            if((mu==NULL)&&(ctx->params.mu_length==0U)&&(message_length==HMLDSA_MU_BYTES))
            {
                mu=message;
            }
            if((mu==NULL)||(ctx->params.mu_length!=0U && ctx->params.mu_length!=HMLDSA_MU_BYTES))
            {
                return HHSM_ERR_INVALID_ARGUMENT;
            }
            if(sign)
            {
                if((output==NULL)||(capacity<sp.signature_bytes)) return HHSM_ERR_BUFFER_TOO_SMALL;
                bool ok=false;
                if(variant==HHSM_MLDSA_44)
                {
                    ok=deterministic?hmldsa44_sign_mu_derand(output,mu,priv,randomizer):hmldsa44_sign_mu(output,mu,priv);
                }
                else if(variant==HHSM_MLDSA_65)
                {
                    ok=deterministic?hmldsa65_sign_mu_derand(output,mu,priv,randomizer):hmldsa65_sign_mu(output,mu,priv);
                }
                else
                {
                    ok=deterministic?hmldsa87_sign_mu_derand(output,mu,priv,randomizer):hmldsa87_sign_mu(output,mu,priv);
                }
                if(!ok)
                {
                    if(output!=NULL) hsecure_zero(output,capacity);
                    return HHSM_ERR_INTERNAL;
                }
                *outlen=sp.signature_bytes;
                return HHSM_OK;
            }
            if((ctx->params.tag==NULL)||(ctx->params.tag_length!=sp.signature_bytes))
            {
                return HHSM_ERR_INVALID_ARGUMENT;
            }
            if(pub==NULL) return HHSM_ERR_INVALID_ARGUMENT;
            bool ok=false;
            if(variant==HHSM_MLDSA_44) ok=hmldsa44_verify_mu(ctx->params.tag,mu,pub);
            else if(variant==HHSM_MLDSA_65) ok=hmldsa65_verify_mu(ctx->params.tag,mu,pub);
            else ok=hmldsa87_verify_mu(ctx->params.tag,mu,pub);
            return ok?HHSM_OK:HHSM_ERR_AUTHENTICATION;
        }
        if(mode==HHSM_SIGNATURE_MODE_PREHASH)
        {
            hmldsa_hash_algorithm_t hash_alg;
            if(!hhsm_pq_mldsa_hash_map(ctx->params.hash,&hash_alg)) return HHSM_ERR_INVALID_ARGUMENT;
            if(sign)
            {
                if((output==NULL)||(capacity<sp.signature_bytes)) return HHSM_ERR_BUFFER_TOO_SMALL;
                bool ok=false;
                if(variant==HHSM_MLDSA_44)
                {
                    ok=deterministic?hmldsa44_prehash_sign_derand(output,message,message_length,hash_alg,context,context_length,priv,randomizer):
                                     hmldsa44_prehash_sign(output,message,message_length,hash_alg,context,context_length,priv);
                }
                else if(variant==HHSM_MLDSA_65)
                {
                    ok=deterministic?hmldsa65_prehash_sign_derand(output,message,message_length,hash_alg,context,context_length,priv,randomizer):
                                     hmldsa65_prehash_sign(output,message,message_length,hash_alg,context,context_length,priv);
                }
                else
                {
                    ok=deterministic?hmldsa87_prehash_sign_derand(output,message,message_length,hash_alg,context,context_length,priv,randomizer):
                                     hmldsa87_prehash_sign(output,message,message_length,hash_alg,context,context_length,priv);
                }
                if(!ok)
                {
                    if(output!=NULL) hsecure_zero(output,capacity);
                    return HHSM_ERR_INTERNAL;
                }
                *outlen=sp.signature_bytes;
                return HHSM_OK;
            }
            if((ctx->params.tag==NULL)||(ctx->params.tag_length!=sp.signature_bytes))
            {
                return HHSM_ERR_INVALID_ARGUMENT;
            }
            if(pub==NULL) return HHSM_ERR_INVALID_ARGUMENT;
            bool ok=false;
            if(variant==HHSM_MLDSA_44) ok=hmldsa44_prehash_verify(ctx->params.tag,message,message_length,hash_alg,context,context_length,pub);
            else if(variant==HHSM_MLDSA_65) ok=hmldsa65_prehash_verify(ctx->params.tag,message,message_length,hash_alg,context,context_length,pub);
            else ok=hmldsa87_prehash_verify(ctx->params.tag,message,message_length,hash_alg,context,context_length,pub);
            return ok?HHSM_OK:HHSM_ERR_AUTHENTICATION;
        }
        if(mode!=HHSM_SIGNATURE_MODE_PURE) return HHSM_ERR_NOT_SUPPORTED;
        if(sign)
        {
            if((output==NULL)||(capacity<sp.signature_bytes)) return HHSM_ERR_BUFFER_TOO_SMALL;
            bool ok=false;
            if(context_length==0U)
            {
                if(variant==HHSM_MLDSA_44)
                {
                    ok=deterministic?hmldsa44_sign_derand(output,message,message_length,priv,randomizer):
                                     hmldsa44_sign(output,message,message_length,priv);
                }
                else if(variant==HHSM_MLDSA_65)
                {
                    ok=deterministic?hmldsa65_sign_derand(output,message,message_length,priv,randomizer):
                                     hmldsa65_sign(output,message,message_length,priv);
                }
                else
                {
                    ok=deterministic?hmldsa87_sign_derand(output,message,message_length,priv,randomizer):
                                     hmldsa87_sign(output,message,message_length,priv);
                }
            }
            else
            {
                if(variant==HHSM_MLDSA_44)
                {
                    ok=deterministic?hmldsa44_sign_ctx_derand(output,message,message_length,context,context_length,priv,randomizer):
                                     hmldsa44_sign_ctx(output,message,message_length,context,context_length,priv);
                }
                else if(variant==HHSM_MLDSA_65)
                {
                    ok=deterministic?hmldsa65_sign_ctx_derand(output,message,message_length,context,context_length,priv,randomizer):
                                     hmldsa65_sign_ctx(output,message,message_length,context,context_length,priv);
                }
                else
                {
                    ok=deterministic?hmldsa87_sign_ctx_derand(output,message,message_length,context,context_length,priv,randomizer):
                                     hmldsa87_sign_ctx(output,message,message_length,context,context_length,priv);
                }
            }
            if(!ok)
            {
                if(output!=NULL) hsecure_zero(output,capacity);
                return HHSM_ERR_INTERNAL;
            }
            *outlen=sp.signature_bytes;
            return HHSM_OK;
        }
        if((ctx->params.tag==NULL)||(ctx->params.tag_length!=sp.signature_bytes))
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        if(pub==NULL) return HHSM_ERR_INVALID_ARGUMENT;
        bool ok=false;
        if(context_length==0U)
        {
            if(variant==HHSM_MLDSA_44) ok=hmldsa44_verify(ctx->params.tag,message,message_length,pub);
            else if(variant==HHSM_MLDSA_65) ok=hmldsa65_verify(ctx->params.tag,message,message_length,pub);
            else ok=hmldsa87_verify(ctx->params.tag,message,message_length,pub);
        }
        else
        {
            if(variant==HHSM_MLDSA_44) ok=hmldsa44_verify_ctx(ctx->params.tag,message,message_length,context,context_length,pub);
            else if(variant==HHSM_MLDSA_65) ok=hmldsa65_verify_ctx(ctx->params.tag,message,message_length,context,context_length,pub);
            else ok=hmldsa87_verify_ctx(ctx->params.tag,message,message_length,context,context_length,pub);
        }
        return ok?HHSM_OK:HHSM_ERR_AUTHENTICATION;
    }
    if(ctx->mechanism==HHSM_MECH_SLH_DSA)
    {
        if(ctx->params.mode!=HHSM_SIGNATURE_MODE_PURE) return HHSM_ERR_NOT_SUPPORTED;
        if(sign)
        {
            if((output==NULL)||(capacity<sp.signature_bytes)) return HHSM_ERR_BUFFER_TOO_SMALL;
            bool ok=false;
            if(context_length==0U)
            {
                switch(variant)
                {
                case HHSM_SLHDSA_SHA2_128S: ok=deterministic?hslhdsa_sha2_128s_sign_derand(output,message,message_length,priv,randomizer):hslhdsa_sha2_128s_sign(output,message,message_length,priv); break;
                case HHSM_SLHDSA_SHA2_128F: ok=deterministic?hslhdsa_sha2_128f_sign_derand(output,message,message_length,priv,randomizer):hslhdsa_sha2_128f_sign(output,message,message_length,priv); break;
                case HHSM_SLHDSA_SHA2_192S: ok=deterministic?hslhdsa_sha2_192s_sign_derand(output,message,message_length,priv,randomizer):hslhdsa_sha2_192s_sign(output,message,message_length,priv); break;
                case HHSM_SLHDSA_SHA2_192F: ok=deterministic?hslhdsa_sha2_192f_sign_derand(output,message,message_length,priv,randomizer):hslhdsa_sha2_192f_sign(output,message,message_length,priv); break;
                case HHSM_SLHDSA_SHA2_256S: ok=deterministic?hslhdsa_sha2_256s_sign_derand(output,message,message_length,priv,randomizer):hslhdsa_sha2_256s_sign(output,message,message_length,priv); break;
                case HHSM_SLHDSA_SHA2_256F: ok=deterministic?hslhdsa_sha2_256f_sign_derand(output,message,message_length,priv,randomizer):hslhdsa_sha2_256f_sign(output,message,message_length,priv); break;
                case HHSM_SLHDSA_SHAKE_128S: ok=deterministic?hslhdsa_shake_128s_sign_derand(output,message,message_length,priv,randomizer):hslhdsa_shake_128s_sign(output,message,message_length,priv); break;
                case HHSM_SLHDSA_SHAKE_128F: ok=deterministic?hslhdsa_shake_128f_sign_derand(output,message,message_length,priv,randomizer):hslhdsa_shake_128f_sign(output,message,message_length,priv); break;
                case HHSM_SLHDSA_SHAKE_192S: ok=deterministic?hslhdsa_shake_192s_sign_derand(output,message,message_length,priv,randomizer):hslhdsa_shake_192s_sign(output,message,message_length,priv); break;
                case HHSM_SLHDSA_SHAKE_192F: ok=deterministic?hslhdsa_shake_192f_sign_derand(output,message,message_length,priv,randomizer):hslhdsa_shake_192f_sign(output,message,message_length,priv); break;
                case HHSM_SLHDSA_SHAKE_256S: ok=deterministic?hslhdsa_shake_256s_sign_derand(output,message,message_length,priv,randomizer):hslhdsa_shake_256s_sign(output,message,message_length,priv); break;
                case HHSM_SLHDSA_SHAKE_256F: ok=deterministic?hslhdsa_shake_256f_sign_derand(output,message,message_length,priv,randomizer):hslhdsa_shake_256f_sign(output,message,message_length,priv); break;
                default: break;
                }
            }
            else
            {
                switch(variant)
                {
                case HHSM_SLHDSA_SHA2_128S: ok=deterministic?hslhdsa_sha2_128s_sign_ctx_derand(output,message,message_length,context,context_length,priv,randomizer):hslhdsa_sha2_128s_sign_ctx(output,message,message_length,context,context_length,priv); break;
                case HHSM_SLHDSA_SHA2_128F: ok=deterministic?hslhdsa_sha2_128f_sign_ctx_derand(output,message,message_length,context,context_length,priv,randomizer):hslhdsa_sha2_128f_sign_ctx(output,message,message_length,context,context_length,priv); break;
                case HHSM_SLHDSA_SHA2_192S: ok=deterministic?hslhdsa_sha2_192s_sign_ctx_derand(output,message,message_length,context,context_length,priv,randomizer):hslhdsa_sha2_192s_sign_ctx(output,message,message_length,context,context_length,priv); break;
                case HHSM_SLHDSA_SHA2_192F: ok=deterministic?hslhdsa_sha2_192f_sign_ctx_derand(output,message,message_length,context,context_length,priv,randomizer):hslhdsa_sha2_192f_sign_ctx(output,message,message_length,context,context_length,priv); break;
                case HHSM_SLHDSA_SHA2_256S: ok=deterministic?hslhdsa_sha2_256s_sign_ctx_derand(output,message,message_length,context,context_length,priv,randomizer):hslhdsa_sha2_256s_sign_ctx(output,message,message_length,context,context_length,priv); break;
                case HHSM_SLHDSA_SHA2_256F: ok=deterministic?hslhdsa_sha2_256f_sign_ctx_derand(output,message,message_length,context,context_length,priv,randomizer):hslhdsa_sha2_256f_sign_ctx(output,message,message_length,context,context_length,priv); break;
                case HHSM_SLHDSA_SHAKE_128S: ok=deterministic?hslhdsa_shake_128s_sign_ctx_derand(output,message,message_length,context,context_length,priv,randomizer):hslhdsa_shake_128s_sign_ctx(output,message,message_length,context,context_length,priv); break;
                case HHSM_SLHDSA_SHAKE_128F: ok=deterministic?hslhdsa_shake_128f_sign_ctx_derand(output,message,message_length,context,context_length,priv,randomizer):hslhdsa_shake_128f_sign_ctx(output,message,message_length,context,context_length,priv); break;
                case HHSM_SLHDSA_SHAKE_192S: ok=deterministic?hslhdsa_shake_192s_sign_ctx_derand(output,message,message_length,context,context_length,priv,randomizer):hslhdsa_shake_192s_sign_ctx(output,message,message_length,context,context_length,priv); break;
                case HHSM_SLHDSA_SHAKE_192F: ok=deterministic?hslhdsa_shake_192f_sign_ctx_derand(output,message,message_length,context,context_length,priv,randomizer):hslhdsa_shake_192f_sign_ctx(output,message,message_length,context,context_length,priv); break;
                case HHSM_SLHDSA_SHAKE_256S: ok=deterministic?hslhdsa_shake_256s_sign_ctx_derand(output,message,message_length,context,context_length,priv,randomizer):hslhdsa_shake_256s_sign_ctx(output,message,message_length,context,context_length,priv); break;
                case HHSM_SLHDSA_SHAKE_256F: ok=deterministic?hslhdsa_shake_256f_sign_ctx_derand(output,message,message_length,context,context_length,priv,randomizer):hslhdsa_shake_256f_sign_ctx(output,message,message_length,context,context_length,priv); break;
                default: break;
                }
            }
            if(!ok)
            {
                if(output!=NULL) hsecure_zero(output,capacity);
                return HHSM_ERR_INTERNAL;
            }
            *outlen=sp.signature_bytes;
            return HHSM_OK;
        }
        if((ctx->params.tag==NULL)||(ctx->params.tag_length!=sp.signature_bytes))
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        if(pub==NULL) return HHSM_ERR_INVALID_ARGUMENT;
        bool ok=false;
        if(context_length==0U)
        {
            switch(variant)
            {
            case HHSM_SLHDSA_SHA2_128S: ok=hslhdsa_sha2_128s_verify(ctx->params.tag,message,message_length,pub); break;
            case HHSM_SLHDSA_SHA2_128F: ok=hslhdsa_sha2_128f_verify(ctx->params.tag,message,message_length,pub); break;
            case HHSM_SLHDSA_SHA2_192S: ok=hslhdsa_sha2_192s_verify(ctx->params.tag,message,message_length,pub); break;
            case HHSM_SLHDSA_SHA2_192F: ok=hslhdsa_sha2_192f_verify(ctx->params.tag,message,message_length,pub); break;
            case HHSM_SLHDSA_SHA2_256S: ok=hslhdsa_sha2_256s_verify(ctx->params.tag,message,message_length,pub); break;
            case HHSM_SLHDSA_SHA2_256F: ok=hslhdsa_sha2_256f_verify(ctx->params.tag,message,message_length,pub); break;
            case HHSM_SLHDSA_SHAKE_128S: ok=hslhdsa_shake_128s_verify(ctx->params.tag,message,message_length,pub); break;
            case HHSM_SLHDSA_SHAKE_128F: ok=hslhdsa_shake_128f_verify(ctx->params.tag,message,message_length,pub); break;
            case HHSM_SLHDSA_SHAKE_192S: ok=hslhdsa_shake_192s_verify(ctx->params.tag,message,message_length,pub); break;
            case HHSM_SLHDSA_SHAKE_192F: ok=hslhdsa_shake_192f_verify(ctx->params.tag,message,message_length,pub); break;
            case HHSM_SLHDSA_SHAKE_256S: ok=hslhdsa_shake_256s_verify(ctx->params.tag,message,message_length,pub); break;
            case HHSM_SLHDSA_SHAKE_256F: ok=hslhdsa_shake_256f_verify(ctx->params.tag,message,message_length,pub); break;
            default: break;
            }
        }
        else
        {
            switch(variant)
            {
            case HHSM_SLHDSA_SHA2_128S: ok=hslhdsa_sha2_128s_verify_ctx(ctx->params.tag,message,message_length,context,context_length,pub); break;
            case HHSM_SLHDSA_SHA2_128F: ok=hslhdsa_sha2_128f_verify_ctx(ctx->params.tag,message,message_length,context,context_length,pub); break;
            case HHSM_SLHDSA_SHA2_192S: ok=hslhdsa_sha2_192s_verify_ctx(ctx->params.tag,message,message_length,context,context_length,pub); break;
            case HHSM_SLHDSA_SHA2_192F: ok=hslhdsa_sha2_192f_verify_ctx(ctx->params.tag,message,message_length,context,context_length,pub); break;
            case HHSM_SLHDSA_SHA2_256S: ok=hslhdsa_sha2_256s_verify_ctx(ctx->params.tag,message,message_length,context,context_length,pub); break;
            case HHSM_SLHDSA_SHA2_256F: ok=hslhdsa_sha2_256f_verify_ctx(ctx->params.tag,message,message_length,context,context_length,pub); break;
            case HHSM_SLHDSA_SHAKE_128S: ok=hslhdsa_shake_128s_verify_ctx(ctx->params.tag,message,message_length,context,context_length,pub); break;
            case HHSM_SLHDSA_SHAKE_128F: ok=hslhdsa_shake_128f_verify_ctx(ctx->params.tag,message,message_length,context,context_length,pub); break;
            case HHSM_SLHDSA_SHAKE_192S: ok=hslhdsa_shake_192s_verify_ctx(ctx->params.tag,message,message_length,context,context_length,pub); break;
            case HHSM_SLHDSA_SHAKE_192F: ok=hslhdsa_shake_192f_verify_ctx(ctx->params.tag,message,message_length,context,context_length,pub); break;
            case HHSM_SLHDSA_SHAKE_256S: ok=hslhdsa_shake_256s_verify_ctx(ctx->params.tag,message,message_length,context,context_length,pub); break;
            case HHSM_SLHDSA_SHAKE_256F: ok=hslhdsa_shake_256f_verify_ctx(ctx->params.tag,message,message_length,context,context_length,pub); break;
            default: break;
            }
        }
        return ok?HHSM_OK:HHSM_ERR_AUTHENTICATION;
    }
    if(ctx->mechanism==HHSM_MECH_FALCON)
    {
        if(ctx->params.mode!=HHSM_SIGNATURE_MODE_PURE) return HHSM_ERR_NOT_SUPPORTED;
        if((context_length!=0U)||(ctx->params.context!=NULL)) return HHSM_ERR_INVALID_ARGUMENT;
        hfalcon_algorithm_t alg=(variant==HHSM_FALCON_1024)?HFALCON_1024:HFALCON_512;
        if(sign)
        {
            if((output==NULL)||(capacity<sp.signature_bytes)) return HHSM_ERR_BUFFER_TOO_SMALL;
            size_t sig_len=0U;
            bool ok=false;
            if(message_length==0U && ctx->input==NULL)
            {
                /* hfalcon要求非NULL消息指针 */
            }
            if(deterministic)
            {
                ok=hfalcon_sign_derand(alg,output,&sig_len,message,message_length,priv,randomizer);
            }
            else
            {
                ok=hfalcon_sign(alg,output,&sig_len,message,message_length,priv);
            }
            if(!ok || (sig_len==0U) || (sig_len>sp.signature_bytes))
            {
                if(output!=NULL) hsecure_zero(output,capacity);
                return HHSM_ERR_INTERNAL;
            }
            *outlen=sig_len;
            return HHSM_OK;
        }
        if((ctx->params.tag==NULL)||(ctx->params.tag_length==0U)||(ctx->params.tag_length>sp.signature_bytes))
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        if(pub==NULL) return HHSM_ERR_INVALID_ARGUMENT;
        bool ok=hfalcon_verify(alg,ctx->params.tag,ctx->params.tag_length,message,message_length,pub);
        return ok?HHSM_OK:HHSM_ERR_AUTHENTICATION;
    }
    return HHSM_ERR_NOT_SUPPORTED;
}

hhsm_error_t hhsm_mech_pq_init(hhsm_mech_context_t *ctx)
{
    if((ctx==NULL)||(ctx->mechanism==HHSM_MECH_NONE)) return HHSM_ERR_INVALID_ARGUMENT;
    if(hhsm_pq_is_kem(ctx->mechanism))
    {
        if((ctx->kind!=HHSM_OPERATION_KIND_ENCRYPT)&&(ctx->kind!=HHSM_OPERATION_KIND_DECRYPT))
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        if((ctx->params.shared_secret==NULL)||(ctx->params.shared_secret_length==NULL))
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        hhsm_pq_kem_params_t kp;
        uint32_t variant=0U;
        if(!hhsm_pq_kem_from_params(ctx->mechanism,&ctx->params,&variant,&kp)) return HHSM_ERR_INVALID_ARGUMENT;
        hhsm_asym_blob_t blob;
        uint32_t key_variant=0U;
        if(!hhsm_pq_parse_blob(ctx->key,ctx->key_length,false,ctx->mechanism,
                &blob,&key_variant,NULL,NULL,NULL,NULL))
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        if(key_variant!=variant) return HHSM_ERR_INVALID_ARGUMENT;
        if(ctx->kind==HHSM_OPERATION_KIND_ENCRYPT)
        {
            if(blob.kind!=HHSM_ASYM_KIND_PUBLIC) return HHSM_ERR_POLICY;
        }
        else if(blob.kind!=HHSM_ASYM_KIND_PRIVATE)
        {
            return HHSM_ERR_POLICY;
        }
        return HHSM_OK;
    }
    if(hhsm_pq_is_signature(ctx->mechanism))
    {
        if((ctx->kind!=HHSM_OPERATION_KIND_SIGN)&&(ctx->kind!=HHSM_OPERATION_KIND_VERIFY))
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        hhsm_pq_sig_params_t sp;
        uint32_t variant=0U;
        if(!hhsm_pq_sig_from_params(ctx->mechanism,&ctx->params,&variant,&sp)) return HHSM_ERR_INVALID_ARGUMENT;
        if(ctx->mechanism==HHSM_MECH_ML_DSA)
        {
            if(ctx->params.mode>HHSM_SIGNATURE_MODE_EXTERNAL_MU) return HHSM_ERR_INVALID_ARGUMENT;
        }
        else if(ctx->params.mode!=HHSM_SIGNATURE_MODE_PURE)
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        hhsm_asym_blob_t blob;
        uint32_t key_variant=0U;
        bool sign=(ctx->kind==HHSM_OPERATION_KIND_SIGN);
        if(!hhsm_pq_parse_blob(ctx->key,ctx->key_length,sign,ctx->mechanism,
                &blob,&key_variant,NULL,NULL,NULL,NULL))
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        if(key_variant!=variant) return HHSM_ERR_INVALID_ARGUMENT;
        if(sign && ((ctx->params.flags&HHSM_PARAM_FLAG_DETERMINISTIC)!=0U))
        {
            if((ctx->params.randomizer==NULL)||(ctx->params.randomizer_length!=sp.randomizer_bytes))
            {
                return HHSM_ERR_INVALID_ARGUMENT;
            }
        }
        return HHSM_OK;
    }
    return HHSM_ERR_NOT_SUPPORTED;
}

hhsm_error_t hhsm_mech_pq_update(hhsm_mech_context_t *ctx,const uint8_t *input,size_t input_length,
        uint8_t *output,size_t output_capacity,size_t *output_length)
{
    (void)output;
    (void)output_capacity;
    if(output_length!=NULL) *output_length=0U;
    if(ctx==NULL) return HHSM_ERR_INVALID_ARGUMENT;
    if(!hhsm_mech_buffer_append(ctx,input,input_length,HHSM_MECHANISM_MAX_INPUT_LENGTH))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    return HHSM_OK;
}

hhsm_error_t hhsm_mech_pq_final(hhsm_mech_context_t *ctx,uint8_t *output,size_t output_capacity,size_t *outlen)
{
    if((ctx==NULL)||(outlen==NULL)) return HHSM_ERR_INVALID_ARGUMENT;
    *outlen=0U;
    hhsm_error_t err=HHSM_ERR_NOT_SUPPORTED;
    if(hhsm_pq_is_kem(ctx->mechanism))
    {
        err=hhsm_pq_kem_operation(ctx,output,output_capacity,outlen);
    }
    else if(hhsm_pq_is_signature(ctx->mechanism))
    {
        err=hhsm_pq_sign_verify_operation(ctx,output,output_capacity,outlen);
    }
    if(err!=HHSM_OK)
    {
        if((output!=NULL)&&(output_capacity>0U)) hsecure_zero(output,output_capacity);
        if(hhsm_pq_is_kem(ctx->mechanism))
        {
            if((ctx->params.shared_secret!=NULL)&&(ctx->params.shared_secret_capacity>0U))
            {
                hsecure_zero(ctx->params.shared_secret,ctx->params.shared_secret_capacity);
            }
            if(ctx->params.shared_secret_length!=NULL)
            {
                *ctx->params.shared_secret_length=0U;
            }
        }
        *outlen=0U;
    }
    return err;
}
