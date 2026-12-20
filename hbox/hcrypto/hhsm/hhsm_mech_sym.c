/***************************************************************
 * Name:      hhsm_mech_sym.c
 * Purpose:   实现对称/AEAD/摘要/MAC/KDF/RNG机制引擎
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-20
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hhsm_mechanism_internal.h"

/* ------------------------------------------------------------------------- */
/* 摘要与XOF                                                                 */
/* ------------------------------------------------------------------------- */

static size_t hhsm_hash_fixed_length(hhsm_hash_algorithm_t hash)
{
    switch(hash)
    {
    case HHSM_HASH_MD2: return 16U;
    case HHSM_HASH_MD4: return 16U;
    case HHSM_HASH_MD5: return 16U;
    case HHSM_HASH_SHA1: return 20U;
    case HHSM_HASH_SHA224: return 28U;
    case HHSM_HASH_SHA256: return 32U;
    case HHSM_HASH_SHA384: return 48U;
    case HHSM_HASH_SHA512: return 64U;
    case HHSM_HASH_SHA512_224: return 28U;
    case HHSM_HASH_SHA512_256: return 32U;
    case HHSM_HASH_SHA3_224: return 28U;
    case HHSM_HASH_SHA3_256: return 32U;
    case HHSM_HASH_SHA3_384: return 48U;
    case HHSM_HASH_SHA3_512: return 64U;
    case HHSM_HASH_SM3: return 32U;
    case HHSM_HASH_RIPEMD160: return 20U;
    case HHSM_HASH_MDC2: return 16U;
    case HHSM_HASH_WHIRLPOOL: return 64U;
    case HHSM_HASH_STREEBOG256: return 32U;
    case HHSM_HASH_STREEBOG512: return 64U;
    case HHSM_HASH_ASCON256: return 32U;
    case HHSM_HASH_NULL: return 0U;
    default: return 0U;
    }
}

static bool hhsm_hash_is_xof(hhsm_hash_algorithm_t hash)
{
    switch(hash)
    {
    case HHSM_HASH_SHAKE128:
    case HHSM_HASH_SHAKE256:
    case HHSM_HASH_CSHAKE128:
    case HHSM_HASH_CSHAKE256:
    case HHSM_HASH_TURBOSHAKE128:
    case HHSM_HASH_TURBOSHAKE256:
    case HHSM_HASH_KT128:
    case HHSM_HASH_KT256:
    case HHSM_HASH_BLAKE2B:
    case HHSM_HASH_BLAKE2S:
        return true;
    default:
        return false;
    }
}

static hhsm_hash_algorithm_t hhsm_hash_from_digest_mechanism(hhsm_mechanism_t mechanism)
{
    switch(mechanism)
    {
    case HHSM_MECH_MD2: return HHSM_HASH_MD2;
    case HHSM_MECH_MD4: return HHSM_HASH_MD4;
    case HHSM_MECH_MD5: return HHSM_HASH_MD5;
    case HHSM_MECH_SHA1: return HHSM_HASH_SHA1;
    case HHSM_MECH_SHA224: return HHSM_HASH_SHA224;
    case HHSM_MECH_SHA256: return HHSM_HASH_SHA256;
    case HHSM_MECH_SHA384: return HHSM_HASH_SHA384;
    case HHSM_MECH_SHA512: return HHSM_HASH_SHA512;
    case HHSM_MECH_SHA512_224: return HHSM_HASH_SHA512_224;
    case HHSM_MECH_SHA512_256: return HHSM_HASH_SHA512_256;
    case HHSM_MECH_SHA3_224: return HHSM_HASH_SHA3_224;
    case HHSM_MECH_SHA3_256: return HHSM_HASH_SHA3_256;
    case HHSM_MECH_SHA3_384: return HHSM_HASH_SHA3_384;
    case HHSM_MECH_SHA3_512: return HHSM_HASH_SHA3_512;
    case HHSM_MECH_SHA3_SHAKE128: return HHSM_HASH_SHAKE128;
    case HHSM_MECH_SHA3_SHAKE256: return HHSM_HASH_SHAKE256;
    case HHSM_MECH_MDC2: return HHSM_HASH_MDC2;
    case HHSM_MECH_WHIRLPOOL: return HHSM_HASH_WHIRLPOOL;
    case HHSM_MECH_BLAKE2B: return HHSM_HASH_BLAKE2B;
    case HHSM_MECH_BLAKE2S: return HHSM_HASH_BLAKE2S;
    case HHSM_MECH_CSHAKE128: return HHSM_HASH_CSHAKE128;
    case HHSM_MECH_CSHAKE256: return HHSM_HASH_CSHAKE256;
    case HHSM_MECH_TURBOSHAKE128: return HHSM_HASH_TURBOSHAKE128;
    case HHSM_MECH_TURBOSHAKE256: return HHSM_HASH_TURBOSHAKE256;
    case HHSM_MECH_KT128: return HHSM_HASH_KT128;
    case HHSM_MECH_KT256: return HHSM_HASH_KT256;
    case HHSM_MECH_RIPEMD160: return HHSM_HASH_RIPEMD160;
    case HHSM_MECH_SM3: return HHSM_HASH_SM3;
    case HHSM_MECH_NULL_DIGEST: return HHSM_HASH_NULL;
    case HHSM_MECH_ASCON_HASH256: return HHSM_HASH_ASCON256;
    case HHSM_MECH_STREEBOG256: return HHSM_HASH_STREEBOG256;
    case HHSM_MECH_STREEBOG512: return HHSM_HASH_STREEBOG512;
    default: return HHSM_HASH_NONE;
    }
}

static hhsm_hash_algorithm_t hhsm_hash_from_hmac_mechanism(hhsm_mechanism_t mechanism)
{
    switch(mechanism)
    {
    case HHSM_MECH_HMAC_MD4: return HHSM_HASH_MD4;
    case HHSM_MECH_HMAC_MD5: return HHSM_HASH_MD5;
    case HHSM_MECH_HMAC_SHA1: return HHSM_HASH_SHA1;
    case HHSM_MECH_HMAC_SHA224: return HHSM_HASH_SHA224;
    case HHSM_MECH_HMAC_SHA256: return HHSM_HASH_SHA256;
    case HHSM_MECH_HMAC_SHA384: return HHSM_HASH_SHA384;
    case HHSM_MECH_HMAC_SHA512: return HHSM_HASH_SHA512;
    case HHSM_MECH_HMAC_SHA3_224: return HHSM_HASH_SHA3_224;
    case HHSM_MECH_HMAC_SHA3_256: return HHSM_HASH_SHA3_256;
    case HHSM_MECH_HMAC_SHA3_384: return HHSM_HASH_SHA3_384;
    case HHSM_MECH_HMAC_SHA3_512: return HHSM_HASH_SHA3_512;
    case HHSM_MECH_HMAC_SM3: return HHSM_HASH_SM3;
    case HHSM_MECH_HMAC_RIPEMD160: return HHSM_HASH_RIPEMD160;
    case HHSM_MECH_HMAC_STREEBOG256: return HHSM_HASH_STREEBOG256;
    case HHSM_MECH_HMAC_STREEBOG512: return HHSM_HASH_STREEBOG512;
    default: return HHSM_HASH_NONE;
    }
}

static int hhsm_hash_starts(hhsm_mech_hash_state_t *st,hhsm_hash_algorithm_t alg,size_t requested_output,
        const uint8_t *custom,size_t custom_length,unsigned int domain)
{
    memset(st,0,sizeof(*st));
    st->hash=alg;
    size_t fixed=hhsm_hash_fixed_length(alg);
    bool xof=hhsm_hash_is_xof(alg);
    if(alg==HHSM_HASH_BLAKE2B)
    {
        if(requested_output==0U) requested_output=64U;
        if((requested_output<1U)||(requested_output>64U)) return -1;
        st->output_length=requested_output;
        st->digest_length=requested_output;
        if(hblake2b_starts(&st->ctx.blake2b,requested_output)!=0) return -1;
        st->xof=st->output_length>64U;
    }
    else if(alg==HHSM_HASH_BLAKE2S)
    {
        if(requested_output==0U) requested_output=32U;
        if((requested_output<1U)||(requested_output>32U)) return -1;
        st->output_length=requested_output;
        st->digest_length=requested_output;
        if(hblake2s_starts(&st->ctx.blake2s,requested_output)!=0) return -1;
    }
    else if(xof)
    {
        if((requested_output==0U)||(requested_output>HHSM_MECHANISM_MAX_OUTPUT_LENGTH)) return -1;
        st->output_length=requested_output;
        st->digest_length=0U;
        st->xof=true;
        switch(alg)
        {
        case HHSM_HASH_SHAKE128:
            if(hsha3_shake128_starts(&st->ctx.sha3)!=0) return -1;
            break;
        case HHSM_HASH_SHAKE256:
            if(hsha3_shake256_starts(&st->ctx.sha3)!=0) return -1;
            break;
        case HHSM_HASH_CSHAKE128:
            if(hcshake128_starts(&st->ctx.cshake,NULL,0,custom,custom_length)!=0) return -1;
            break;
        case HHSM_HASH_CSHAKE256:
            if(hcshake256_starts(&st->ctx.cshake,NULL,0,custom,custom_length)!=0) return -1;
            break;
        case HHSM_HASH_TURBOSHAKE128:
            if(hturboshake128_starts(&st->ctx.turboshake,domain?(domain):HTURBOSHAKE_DEFAULT_DOMAIN)!=0) return -1;
            break;
        case HHSM_HASH_TURBOSHAKE256:
            if(hturboshake256_starts(&st->ctx.turboshake,domain?(domain):HTURBOSHAKE_DEFAULT_DOMAIN)!=0) return -1;
            break;
        case HHSM_HASH_KT128:
            if(hkt128_starts(&st->ctx.kt,custom,custom_length)!=0) return -1;
            break;
        case HHSM_HASH_KT256:
            if(hkt256_starts(&st->ctx.kt,custom,custom_length)!=0) return -1;
            break;
        default:
            return -1;
        }
    }
    else
    {
        if((requested_output==0U)&&(fixed==0U))
        {
            /* NULL摘要输出长度为0 */
            if(alg!=HHSM_HASH_NULL) return -1;
        }
        else if(requested_output!=0U)
        {
            if((!xof)&&(requested_output!=fixed)) return -1;
        }
        st->output_length=(requested_output!=0U)?requested_output:fixed;
        st->digest_length=fixed;
        switch(alg)
        {
        case HHSM_HASH_MD2:
            if(hmd2_starts(&st->ctx.md2)!=0) return -1;
            break;
        case HHSM_HASH_MD4:
            if(hmd4_starts(&st->ctx.md4)!=0) return -1;
            break;
        case HHSM_HASH_MD5:
            if(hmd5_starts(&st->ctx.md5)!=0) return -1;
            break;
        case HHSM_HASH_MDC2:
            if(hmdc2_starts(&st->ctx.mdc2)!=0) return -1;
            break;
        case HHSM_HASH_SHA1:
            if(hsha1_starts(&st->ctx.sha1)!=0) return -1;
            break;
        case HHSM_HASH_SHA224:
            if(hsha2_sha224_starts(&st->ctx.sha224)!=0) return -1;
            break;
        case HHSM_HASH_SHA256:
            if(hsha2_sha256_starts(&st->ctx.sha256)!=0) return -1;
            break;
        case HHSM_HASH_SHA384:
            if(hsha2_sha384_starts(&st->ctx.sha384)!=0) return -1;
            break;
        case HHSM_HASH_SHA512:
            if(hsha2_sha512_starts(&st->ctx.sha512)!=0) return -1;
            break;
        case HHSM_HASH_SHA512_224:
            if(hsha2_sha512_224_starts(&st->ctx.sha512)!=0) return -1;
            break;
        case HHSM_HASH_SHA512_256:
            if(hsha2_sha512_256_starts(&st->ctx.sha512)!=0) return -1;
            break;
        case HHSM_HASH_SHA3_224:
            if(hsha3_sha224_starts(&st->ctx.sha3)!=0) return -1;
            break;
        case HHSM_HASH_SHA3_256:
            if(hsha3_sha256_starts(&st->ctx.sha3)!=0) return -1;
            break;
        case HHSM_HASH_SHA3_384:
            if(hsha3_sha384_starts(&st->ctx.sha3)!=0) return -1;
            break;
        case HHSM_HASH_SHA3_512:
            if(hsha3_sha512_starts(&st->ctx.sha3)!=0) return -1;
            break;
        case HHSM_HASH_SM3:
            if(hsm3_starts(&st->ctx.sm3)!=0) return -1;
            break;
        case HHSM_HASH_RIPEMD160:
            if(hripemd160_starts(&st->ctx.ripemd160)!=0) return -1;
            break;
        case HHSM_HASH_WHIRLPOOL:
            if(hwhirlpool_starts(&st->ctx.whirlpool)!=0) return -1;
            break;
        case HHSM_HASH_NULL:
            if(hnull_digest_starts(&st->ctx.null_digest)!=0) return -1;
            break;
        case HHSM_HASH_ASCON256:
            if(hascon_hash256_starts(&st->ctx.ascon_hash256)!=0) return -1;
            break;
        case HHSM_HASH_STREEBOG256:
            if(hstreebog256_starts(&st->ctx.streebog)!=0) return -1;
            break;
        case HHSM_HASH_STREEBOG512:
            if(hstreebog512_starts(&st->ctx.streebog)!=0) return -1;
            break;
        default:
            return -1;
        }
    }
    st->started=true;
    return 0;
}

static int hhsm_hash_update(hhsm_mech_hash_state_t *st,const uint8_t *input,size_t length)
{
    if((st==NULL)||(!st->started)) return -1;
    if((input==NULL)&&(length>0U)) return -1;
    if(length==0U) return 0;
    switch(st->hash)
    {
    case HHSM_HASH_MD2: return hmd2_update(&st->ctx.md2,input,length);
    case HHSM_HASH_MD4: return hmd4_update(&st->ctx.md4,input,length);
    case HHSM_HASH_MD5: return hmd5_update(&st->ctx.md5,input,length);
    case HHSM_HASH_MDC2: return hmdc2_update(&st->ctx.mdc2,input,length);
    case HHSM_HASH_SHA1: return hsha1_update(&st->ctx.sha1,input,length);
    case HHSM_HASH_SHA224: return hsha2_sha224_update(&st->ctx.sha224,input,length);
    case HHSM_HASH_SHA256: return hsha2_sha256_update(&st->ctx.sha256,input,length);
    case HHSM_HASH_SHA384: return hsha2_sha384_update(&st->ctx.sha384,input,length);
    case HHSM_HASH_SHA512: return hsha2_sha512_update(&st->ctx.sha512,input,length);
    case HHSM_HASH_SHA512_224: return hsha2_sha512_224_update(&st->ctx.sha512,input,length);
    case HHSM_HASH_SHA512_256: return hsha2_sha512_256_update(&st->ctx.sha512,input,length);
    case HHSM_HASH_SHA3_224: return hsha3_sha224_update(&st->ctx.sha3,input,length);
    case HHSM_HASH_SHA3_256: return hsha3_sha256_update(&st->ctx.sha3,input,length);
    case HHSM_HASH_SHA3_384: return hsha3_sha384_update(&st->ctx.sha3,input,length);
    case HHSM_HASH_SHA3_512: return hsha3_sha512_update(&st->ctx.sha3,input,length);
    case HHSM_HASH_SHAKE128: return hsha3_shake128_update(&st->ctx.sha3,input,length);
    case HHSM_HASH_SHAKE256: return hsha3_shake256_update(&st->ctx.sha3,input,length);
    case HHSM_HASH_SM3: return hsm3_update(&st->ctx.sm3,input,length);
    case HHSM_HASH_RIPEMD160: return hripemd160_update(&st->ctx.ripemd160,input,length);
    case HHSM_HASH_WHIRLPOOL: return hwhirlpool_update(&st->ctx.whirlpool,input,length);
    case HHSM_HASH_BLAKE2B: return hblake2b_update(&st->ctx.blake2b,input,length);
    case HHSM_HASH_BLAKE2S: return hblake2s_update(&st->ctx.blake2s,input,length);
    case HHSM_HASH_CSHAKE128: return hcshake128_update(&st->ctx.cshake,input,length);
    case HHSM_HASH_CSHAKE256: return hcshake256_update(&st->ctx.cshake,input,length);
    case HHSM_HASH_TURBOSHAKE128: return hturboshake128_update(&st->ctx.turboshake,input,length);
    case HHSM_HASH_TURBOSHAKE256: return hturboshake256_update(&st->ctx.turboshake,input,length);
    case HHSM_HASH_KT128: return hkt128_update(&st->ctx.kt,input,length);
    case HHSM_HASH_KT256: return hkt256_update(&st->ctx.kt,input,length);
    case HHSM_HASH_NULL: return hnull_digest_update(&st->ctx.null_digest,input,length);
    case HHSM_HASH_ASCON256: return hascon_hash256_update(&st->ctx.ascon_hash256,input,length);
    case HHSM_HASH_STREEBOG256: return hstreebog256_update(&st->ctx.streebog,input,length);
    case HHSM_HASH_STREEBOG512: return hstreebog512_update(&st->ctx.streebog,input,length);
    default: return -1;
    }
}

static int hhsm_hash_finish(hhsm_mech_hash_state_t *st,uint8_t *output,size_t output_capacity,size_t *output_length)
{
    if((st==NULL)||(!st->started)||(output_length==NULL)) return -1;
    *output_length=0U;
    size_t length=st->output_length;
    if(length==0U)
    {
        if(st->hash!=HHSM_HASH_NULL) return -1;
        if(st->hash==HHSM_HASH_NULL)
        {
            int ret=hnull_digest_finish(&st->ctx.null_digest);
            st->started=false;
            return ret;
        }
    }
    if((output==NULL)||(output_capacity<length)) return -1;
    int ret=-1;
    switch(st->hash)
    {
    case HHSM_HASH_MD2: ret=hmd2_finish(&st->ctx.md2,output); break;
    case HHSM_HASH_MD4: ret=hmd4_finish(&st->ctx.md4,output); break;
    case HHSM_HASH_MD5: ret=hmd5_finish(&st->ctx.md5,output); break;
    case HHSM_HASH_MDC2: ret=hmdc2_finish(&st->ctx.mdc2,output); break;
    case HHSM_HASH_SHA1: ret=hsha1_finish(&st->ctx.sha1,output); break;
    case HHSM_HASH_SHA224: ret=hsha2_sha224_finish(&st->ctx.sha224,output); break;
    case HHSM_HASH_SHA256: ret=hsha2_sha256_finish(&st->ctx.sha256,output); break;
    case HHSM_HASH_SHA384: ret=hsha2_sha384_finish(&st->ctx.sha384,output); break;
    case HHSM_HASH_SHA512: ret=hsha2_sha512_finish(&st->ctx.sha512,output); break;
    case HHSM_HASH_SHA512_224: ret=hsha2_sha512_224_finish(&st->ctx.sha512,output); break;
    case HHSM_HASH_SHA512_256: ret=hsha2_sha512_256_finish(&st->ctx.sha512,output); break;
    case HHSM_HASH_SHA3_224: ret=hsha3_sha224_finish(&st->ctx.sha3,output); break;
    case HHSM_HASH_SHA3_256: ret=hsha3_sha256_finish(&st->ctx.sha3,output); break;
    case HHSM_HASH_SHA3_384: ret=hsha3_sha384_finish(&st->ctx.sha3,output); break;
    case HHSM_HASH_SHA3_512: ret=hsha3_sha512_finish(&st->ctx.sha3,output); break;
    case HHSM_HASH_SHAKE128: ret=hsha3_shake128_finish(&st->ctx.sha3,output,length); break;
    case HHSM_HASH_SHAKE256: ret=hsha3_shake256_finish(&st->ctx.sha3,output,length); break;
    case HHSM_HASH_SM3: ret=hsm3_finish(&st->ctx.sm3,output); break;
    case HHSM_HASH_RIPEMD160: ret=hripemd160_finish(&st->ctx.ripemd160,output); break;
    case HHSM_HASH_WHIRLPOOL: ret=hwhirlpool_finish(&st->ctx.whirlpool,output); break;
    case HHSM_HASH_BLAKE2B: ret=hblake2b_finish(&st->ctx.blake2b,output,length); break;
    case HHSM_HASH_BLAKE2S: ret=hblake2s_finish(&st->ctx.blake2s,output,length); break;
    case HHSM_HASH_CSHAKE128: ret=hcshake128_finish(&st->ctx.cshake,output,length); break;
    case HHSM_HASH_CSHAKE256: ret=hcshake256_finish(&st->ctx.cshake,output,length); break;
    case HHSM_HASH_TURBOSHAKE128: ret=hturboshake128_finish(&st->ctx.turboshake,output,length); break;
    case HHSM_HASH_TURBOSHAKE256: ret=hturboshake256_finish(&st->ctx.turboshake,output,length); break;
    case HHSM_HASH_KT128: ret=hkt128_finish(&st->ctx.kt,output,length); break;
    case HHSM_HASH_KT256: ret=hkt256_finish(&st->ctx.kt,output,length); break;
    case HHSM_HASH_NULL: ret=hnull_digest_finish(&st->ctx.null_digest); break;
    case HHSM_HASH_ASCON256: ret=hascon_hash256_finish(&st->ctx.ascon_hash256,output); break;
    case HHSM_HASH_STREEBOG256: ret=hstreebog256_finish(&st->ctx.streebog,output); break;
    case HHSM_HASH_STREEBOG512: ret=hstreebog512_finish(&st->ctx.streebog,output); break;
    default: break;
    }
    st->started=false;
    hsecure_zero(&st->ctx,sizeof(st->ctx));
    if(ret==0)
    {
        *output_length=length;
        return 0;
    }
    if((output!=NULL)&&(output_capacity>0U)) hsecure_zero(output,output_capacity);
    return -1;
}

/* 独立一次性摘要辅助，用于非对称消息摘要。 */
int hhsm_mech_hash_oneshot(hhsm_hash_algorithm_t alg,const uint8_t *input,size_t length,uint8_t *output,size_t capacity,size_t *outlen)
{
    hhsm_mech_hash_state_t st;
    size_t fixed=hhsm_hash_fixed_length(alg);
    if(hhsm_hash_starts(&st,alg,fixed,NULL,0,0)!=0) return -1;
    int ret=hhsm_hash_update(&st,input,length);
    if(ret==0) ret=hhsm_hash_finish(&st,output,capacity,outlen);
    hsecure_zero(&st,sizeof(st));
    return ret;
}

hhsm_error_t hhsm_mech_map_hash(hhsm_hash_algorithm_t hash,hhkdf_hash_t *out)
{
    if(out==NULL) return HHSM_ERR_INVALID_ARGUMENT;
    switch(hash)
    {
    case HHSM_HASH_SHA1: *out=HHKDF_HASH_SHA1; return HHSM_OK;
    case HHSM_HASH_SHA224: *out=HHKDF_HASH_SHA224; return HHSM_OK;
    case HHSM_HASH_SHA256: *out=HHKDF_HASH_SHA256; return HHSM_OK;
    case HHSM_HASH_SHA384: *out=HHKDF_HASH_SHA384; return HHSM_OK;
    case HHSM_HASH_SHA512: *out=HHKDF_HASH_SHA512; return HHSM_OK;
    default: return HHSM_ERR_NOT_SUPPORTED;
    }
}

/* ------------------------------------------------------------------------- */
/* HMAC与MAC                                                                 */
/* ------------------------------------------------------------------------- */

static int hhsm_hmac_starts(hhsm_mech_mac_state_t *st,hhsm_hash_algorithm_t hash,const uint8_t *key,size_t key_length)
{
    switch(hash)
    {
    case HHSM_HASH_MD4: return hhmac_md4_starts(&st->hmac.md4,key,key_length);
    case HHSM_HASH_MD5: return hhmac_md5_starts(&st->hmac.md5,key,key_length);
    case HHSM_HASH_SHA1: return hhmac_sha1_starts(&st->hmac.sha1,key,key_length);
    case HHSM_HASH_SHA224: return hhmac_sha2_sha224_starts(&st->hmac.sha224,key,key_length);
    case HHSM_HASH_SHA256: return hhmac_sha2_sha256_starts(&st->hmac.sha256,key,key_length);
    case HHSM_HASH_SHA384: return hhmac_sha2_sha384_starts(&st->hmac.sha384,key,key_length);
    case HHSM_HASH_SHA512: return hhmac_sha2_sha512_starts(&st->hmac.sha512,key,key_length);
    case HHSM_HASH_SHA3_224: return hhmac_sha3_224_starts(&st->hmac.sha3_224,key,key_length);
    case HHSM_HASH_SHA3_256: return hhmac_sha3_256_starts(&st->hmac.sha3_256,key,key_length);
    case HHSM_HASH_SHA3_384: return hhmac_sha3_384_starts(&st->hmac.sha3_384,key,key_length);
    case HHSM_HASH_SHA3_512: return hhmac_sha3_512_starts(&st->hmac.sha3_512,key,key_length);
    case HHSM_HASH_SM3: return hhmac_sm3_starts(&st->hmac.sm3,key,key_length);
    case HHSM_HASH_RIPEMD160: return hhmac_ripemd160_starts(&st->hmac.ripemd160,key,key_length);
    case HHSM_HASH_STREEBOG256: return hhmac_gost3411_2012_256_starts(&st->hmac.streebog256,key,key_length);
    case HHSM_HASH_STREEBOG512: return hhmac_gost3411_2012_512_starts(&st->hmac.streebog512,key,key_length);
    default: return -1;
    }
}

static int hhsm_hmac_update(hhsm_mech_mac_state_t *st,hhsm_hash_algorithm_t hash,const uint8_t *input,size_t length)
{
    if(length==0U) return 0;
    switch(hash)
    {
    case HHSM_HASH_MD4: return hhmac_md4_update(&st->hmac.md4,input,length);
    case HHSM_HASH_MD5: return hhmac_md5_update(&st->hmac.md5,input,length);
    case HHSM_HASH_SHA1: return hhmac_sha1_update(&st->hmac.sha1,input,length);
    case HHSM_HASH_SHA224: return hhmac_sha2_sha224_update(&st->hmac.sha224,input,length);
    case HHSM_HASH_SHA256: return hhmac_sha2_sha256_update(&st->hmac.sha256,input,length);
    case HHSM_HASH_SHA384: return hhmac_sha2_sha384_update(&st->hmac.sha384,input,length);
    case HHSM_HASH_SHA512: return hhmac_sha2_sha512_update(&st->hmac.sha512,input,length);
    case HHSM_HASH_SHA3_224: return hhmac_sha3_224_update(&st->hmac.sha3_224,input,length);
    case HHSM_HASH_SHA3_256: return hhmac_sha3_256_update(&st->hmac.sha3_256,input,length);
    case HHSM_HASH_SHA3_384: return hhmac_sha3_384_update(&st->hmac.sha3_384,input,length);
    case HHSM_HASH_SHA3_512: return hhmac_sha3_512_update(&st->hmac.sha3_512,input,length);
    case HHSM_HASH_SM3: return hhmac_sm3_update(&st->hmac.sm3,input,length);
    case HHSM_HASH_RIPEMD160: return hhmac_ripemd160_update(&st->hmac.ripemd160,input,length);
    case HHSM_HASH_STREEBOG256: return hhmac_gost3411_2012_256_update(&st->hmac.streebog256,input,length);
    case HHSM_HASH_STREEBOG512: return hhmac_gost3411_2012_512_update(&st->hmac.streebog512,input,length);
    default: return -1;
    }
}

static int hhsm_hmac_finish(hhsm_mech_mac_state_t *st,hhsm_hash_algorithm_t hash,uint8_t *output,size_t capacity,size_t *outlen)
{
    int ret=-1;
    const uint8_t *result=NULL;
    size_t length=st->output_length;
    if((output==NULL)||(capacity<length)) return -1;
    switch(hash)
    {
    case HHSM_HASH_MD4:
        ret=hhmac_md4_finish(&st->hmac.md4); result=st->hmac.md4.hash_result; break;
    case HHSM_HASH_MD5:
        ret=hhmac_md5_finish(&st->hmac.md5); result=st->hmac.md5.hash_result; break;
    case HHSM_HASH_SHA1:
        ret=hhmac_sha1_finish(&st->hmac.sha1); result=st->hmac.sha1.hash_result; break;
    case HHSM_HASH_SHA224:
        ret=hhmac_sha2_sha224_finish(&st->hmac.sha224); result=st->hmac.sha224.hash_result; break;
    case HHSM_HASH_SHA256:
        ret=hhmac_sha2_sha256_finish(&st->hmac.sha256); result=st->hmac.sha256.hash_result; break;
    case HHSM_HASH_SHA384:
        ret=hhmac_sha2_sha384_finish(&st->hmac.sha384); result=st->hmac.sha384.hash_result; break;
    case HHSM_HASH_SHA512:
        ret=hhmac_sha2_sha512_finish(&st->hmac.sha512); result=st->hmac.sha512.hash_result; break;
    case HHSM_HASH_SHA3_224:
        ret=hhmac_sha3_224_finish(&st->hmac.sha3_224); result=st->hmac.sha3_224.hash_result; break;
    case HHSM_HASH_SHA3_256:
        ret=hhmac_sha3_256_finish(&st->hmac.sha3_256); result=st->hmac.sha3_256.hash_result; break;
    case HHSM_HASH_SHA3_384:
        ret=hhmac_sha3_384_finish(&st->hmac.sha3_384); result=st->hmac.sha3_384.hash_result; break;
    case HHSM_HASH_SHA3_512:
        ret=hhmac_sha3_512_finish(&st->hmac.sha3_512); result=st->hmac.sha3_512.hash_result; break;
    case HHSM_HASH_SM3:
        ret=hhmac_sm3_finish(&st->hmac.sm3); result=st->hmac.sm3.hash_result; break;
    case HHSM_HASH_RIPEMD160:
        ret=hhmac_ripemd160_finish(&st->hmac.ripemd160); result=st->hmac.ripemd160.hash_result; break;
    case HHSM_HASH_STREEBOG256:
        ret=hhmac_gost3411_2012_256_finish(&st->hmac.streebog256); result=st->hmac.streebog256.hash_result; break;
    case HHSM_HASH_STREEBOG512:
        ret=hhmac_gost3411_2012_512_finish(&st->hmac.streebog512); result=st->hmac.streebog512.hash_result; break;
    default: break;
    }
    if((ret==0)&&(result!=NULL))
    {
        memcpy(output,result,length);
        *outlen=length;
        hsecure_zero(&st->hmac,sizeof(st->hmac));
        return 0;
    }
    hsecure_zero(&st->hmac,sizeof(st->hmac));
    return -1;
}

static bool hhsm_mech_is_hmac(hhsm_mechanism_t mechanism)
{
    return hhsm_hash_from_hmac_mechanism(mechanism)!=HHSM_HASH_NONE;
}

static bool hhsm_mech_is_digest(hhsm_mechanism_t mechanism)
{
    return hhsm_hash_from_digest_mechanism(mechanism)!=HHSM_HASH_NONE;
}

static bool hhsm_mech_is_oneshot_mac(hhsm_mechanism_t mechanism)
{
    return (mechanism==HHSM_MECH_UMAC)||(mechanism==HHSM_MECH_OMAC_GOST)||(mechanism==HHSM_MECH_IMIT_GOST28147);
}

static bool hhsm_mech_is_mac(hhsm_mechanism_t mechanism)
{
    if(hhsm_mech_is_hmac(mechanism)) return true;
    if(hhsm_mech_is_oneshot_mac(mechanism)) return true;
    switch(mechanism)
    {
    case HHSM_MECH_CMAC_AES:
    case HHSM_MECH_CMAC_DES3:
    case HHSM_MECH_GMAC_AES:
    case HHSM_MECH_KMAC128:
    case HHSM_MECH_KMAC256:
    case HHSM_MECH_POLY1305:
    case HHSM_MECH_SIPHASH:
    case HHSM_MECH_SIPHASH13:
        return true;
    default:
        return false;
    }
}

static hhsm_error_t hhsm_mac_init(hhsm_mech_context_t *ctx)
{
    hhsm_mech_mac_state_t *st=&ctx->state.mac;
    memset(st,0,sizeof(*st));
    st->mechanism=ctx->mechanism;
    hhsm_hash_algorithm_t hmac_hash=hhsm_hash_from_hmac_mechanism(ctx->mechanism);
    if(hmac_hash!=HHSM_HASH_NONE)
    {
        st->use_hmac=true;
        st->digest_length=hhsm_hash_fixed_length(hmac_hash);
        st->output_length=st->digest_length;
        if(ctx->key_length==0U) return HHSM_ERR_INVALID_ARGUMENT;
        if(hhsm_hmac_starts(st,hmac_hash,ctx->key,ctx->key_length)!=0) return HHSM_ERR_INVALID_ARGUMENT;
        return HHSM_OK;
    }
    switch(ctx->mechanism)
    {
    case HHSM_MECH_CMAC_AES:
        st->use_cmac=true;
        st->digest_length=16U;
        st->output_length=16U;
        if(hcmac_starts(&st->cmac,ctx->key,ctx->key_length)!=0) return HHSM_ERR_INVALID_ARGUMENT;
        return HHSM_OK;
    case HHSM_MECH_CMAC_DES3:
        st->use_cmac_des3=true;
        st->digest_length=8U;
        st->output_length=8U;
        if(hcmac_des3_starts(&st->cmac_des3,ctx->key,ctx->key_length)!=0) return HHSM_ERR_INVALID_ARGUMENT;
        return HHSM_OK;
    case HHSM_MECH_GMAC_AES:
    {
        const uint8_t *nonce=NULL;
        size_t nonce_length=0U;
        if(!hhsm_mech_get_nonce(&ctx->params,&nonce,&nonce_length))
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        st->use_gmac=true;
        st->digest_length=16U;
        st->output_length=16U;
        if(hgmac_starts(&st->gmac,ctx->key,ctx->key_length,nonce,nonce_length)!=0) return HHSM_ERR_INVALID_ARGUMENT;
        return HHSM_OK;
    }
    case HHSM_MECH_KMAC128:
    case HHSM_MECH_KMAC256:
    {
        if((ctx->params.output_length==0U)||(ctx->params.output_length>HHSM_MECHANISM_MAX_OUTPUT_LENGTH))
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        st->output_length=ctx->params.output_length;
        if(ctx->mechanism==HHSM_MECH_KMAC128)
        {
            st->use_kmac128=true;
            if(hkmac128_starts(&st->kmac,ctx->key,ctx->key_length,ctx->params.custom,ctx->params.custom_length)!=0)
            {
                return HHSM_ERR_INVALID_ARGUMENT;
            }
        }
        else
        {
            st->use_kmac256=true;
            if(hkmac256_starts(&st->kmac,ctx->key,ctx->key_length,ctx->params.custom,ctx->params.custom_length)!=0)
            {
                return HHSM_ERR_INVALID_ARGUMENT;
            }
        }
        return HHSM_OK;
    }
    case HHSM_MECH_POLY1305:
    {
        if(ctx->key_length!=32U) return HHSM_ERR_INVALID_ARGUMENT;
        hpoly1305_key_t key;
        memcpy(key,ctx->key,32U);
        st->use_poly1305=true;
        st->digest_length=16U;
        st->output_length=16U;
        int ret=hpoly1305_starts(&st->poly1305,key);
        hsecure_zero(key,sizeof(key));
        return (ret==0)?HHSM_OK:HHSM_ERR_INTERNAL;
    }
    case HHSM_MECH_SIPHASH:
    case HHSM_MECH_SIPHASH13:
    {
        if(ctx->key_length!=16U) return HHSM_ERR_INVALID_ARGUMENT;
        st->digest_length=8U;
        st->output_length=8U;
        int ret;
        if(ctx->mechanism==HHSM_MECH_SIPHASH)
        {
            st->use_siphash=true;
            ret=hsiphash_starts(&st->siphash,ctx->key);
        }
        else
        {
            st->use_siphash13=true;
            ret=hsiphash13_starts(&st->siphash,ctx->key);
        }
        return (ret==0)?HHSM_OK:HHSM_ERR_INTERNAL;
    }
    case HHSM_MECH_UMAC:
    {
        const uint8_t *nonce=NULL;
        size_t nonce_length=0U;
        if(!hhsm_mech_get_nonce(&ctx->params,&nonce,&nonce_length)) return HHSM_ERR_INVALID_ARGUMENT;
        if(ctx->key_length!=16U) return HHSM_ERR_INVALID_ARGUMENT;
        size_t tag_size=(ctx->params.tag_size!=0U)?ctx->params.tag_size:16U;
        if((tag_size!=4U)&&(tag_size!=8U)&&(tag_size!=12U)&&(tag_size!=16U)) return HHSM_ERR_INVALID_ARGUMENT;
        st->digest_length=tag_size;
        st->output_length=tag_size;
        return HHSM_OK;
    }
    case HHSM_MECH_OMAC_GOST:
        if(ctx->key_length!=32U) return HHSM_ERR_INVALID_ARGUMENT;
        st->digest_length=8U;
        st->output_length=8U;
        return HHSM_OK;
    case HHSM_MECH_IMIT_GOST28147:
    {
        const uint8_t *iv=NULL;
        size_t iv_length=0U;
        if(!hhsm_mech_get_nonce(&ctx->params,&iv,&iv_length)||(iv_length!=8U)) return HHSM_ERR_INVALID_ARGUMENT;
        if(ctx->key_length!=32U) return HHSM_ERR_INVALID_ARGUMENT;
        st->digest_length=4U;
        st->output_length=4U;
        return HHSM_OK;
    }
    default:
        return HHSM_ERR_NOT_SUPPORTED;
    }
}

/* ------------------------------------------------------------------------- */
/* 分组密码与流密码                                                          */
/* ------------------------------------------------------------------------- */

typedef enum
{
    HHSM_CIPHER_ECB=1,
    HHSM_CIPHER_CBC,
    HHSM_CIPHER_CTR,
    HHSM_CIPHER_CFB,
    HHSM_CIPHER_OFB,
    HHSM_CIPHER_STREAM,
    HHSM_CIPHER_ONESHOT
} hhsm_cipher_mode_t;

static hhsm_cipher_mode_t hhsm_cipher_mode_from_mechanism(hhsm_mechanism_t mechanism)
{
    switch(mechanism)
    {
    case HHSM_MECH_AES_ECB: case HHSM_MECH_ARIA_ECB: case HHSM_MECH_CAMELLIA_ECB:
    case HHSM_MECH_SM4_ECB: case HHSM_MECH_DES_ECB: case HHSM_MECH_DES3_ECB:
    case HHSM_MECH_DESX_ECB: case HHSM_MECH_BLOWFISH_ECB: case HHSM_MECH_CAST5_ECB:
    case HHSM_MECH_IDEA_ECB: case HHSM_MECH_RC2_ECB: case HHSM_MECH_RC5_ECB:
    case HHSM_MECH_SEED_ECB: case HHSM_MECH_SERPENT_ECB: case HHSM_MECH_TWOFISH_ECB:
    case HHSM_MECH_MAGMA_ECB: case HHSM_MECH_KUZNYECHIK_ECB: case HHSM_MECH_GOST28147_ECB:
        return HHSM_CIPHER_ECB;
    case HHSM_MECH_AES_CBC: case HHSM_MECH_ARIA_CBC: case HHSM_MECH_CAMELLIA_CBC:
    case HHSM_MECH_SM4_CBC: case HHSM_MECH_DES_CBC: case HHSM_MECH_DES3_CBC:
    case HHSM_MECH_DESX_CBC: case HHSM_MECH_BLOWFISH_CBC: case HHSM_MECH_CAST5_CBC:
    case HHSM_MECH_IDEA_CBC: case HHSM_MECH_RC2_CBC: case HHSM_MECH_RC5_CBC:
    case HHSM_MECH_SEED_CBC: case HHSM_MECH_SERPENT_CBC: case HHSM_MECH_TWOFISH_CBC:
        return HHSM_CIPHER_CBC;
    case HHSM_MECH_AES_CTR: case HHSM_MECH_ARIA_CTR: case HHSM_MECH_CAMELLIA_CTR:
    case HHSM_MECH_SM4_CTR: case HHSM_MECH_RC2_CTR: case HHSM_MECH_SERPENT_CTR:
    case HHSM_MECH_TWOFISH_CTR: case HHSM_MECH_MAGMA_CTR: case HHSM_MECH_KUZNYECHIK_CTR:
        return HHSM_CIPHER_CTR;
    case HHSM_MECH_AES_CFB: case HHSM_MECH_ARIA_CFB: case HHSM_MECH_CAMELLIA_CFB:
    case HHSM_MECH_SM4_CFB: case HHSM_MECH_RC2_CFB: case HHSM_MECH_SERPENT_CFB:
    case HHSM_MECH_TWOFISH_CFB:
        return HHSM_CIPHER_CFB;
    case HHSM_MECH_AES_OFB: case HHSM_MECH_ARIA_OFB: case HHSM_MECH_CAMELLIA_OFB:
    case HHSM_MECH_SM4_OFB: case HHSM_MECH_RC2_OFB: case HHSM_MECH_SERPENT_OFB:
    case HHSM_MECH_TWOFISH_OFB:
        return HHSM_CIPHER_OFB;
    case HHSM_MECH_CHACHA20: case HHSM_MECH_SALSA20: case HHSM_MECH_RC4:
    case HHSM_MECH_NULL_CIPHER: case HHSM_MECH_GOST28147_CNT:
        return HHSM_CIPHER_STREAM;
    default:
        return HHSM_CIPHER_ONESHOT;
    }
}

static bool hhsm_mech_is_cipher(hhsm_mechanism_t mechanism)
{
    switch(mechanism)
    {
    case HHSM_MECH_AES_ECB: case HHSM_MECH_AES_CBC: case HHSM_MECH_AES_CTR:
    case HHSM_MECH_AES_CFB: case HHSM_MECH_AES_OFB: case HHSM_MECH_AES_GCM:
    case HHSM_MECH_AES_CCM: case HHSM_MECH_AES_OCB: case HHSM_MECH_AES_SIV:
    case HHSM_MECH_AES_GCM_SIV: case HHSM_MECH_AES_EAX: case HHSM_MECH_AES_XTS:
    case HHSM_MECH_AES_CTS: case HHSM_MECH_AES_KEY_WRAP: case HHSM_MECH_AES_KEY_WRAP_PAD:
    case HHSM_MECH_DES3_KEY_WRAP:
    case HHSM_MECH_ARIA_ECB: case HHSM_MECH_ARIA_CBC: case HHSM_MECH_ARIA_CTR:
    case HHSM_MECH_ARIA_CFB: case HHSM_MECH_ARIA_OFB: case HHSM_MECH_ARIA_GCM:
    case HHSM_MECH_ARIA_CCM:
    case HHSM_MECH_CAMELLIA_ECB: case HHSM_MECH_CAMELLIA_CBC: case HHSM_MECH_CAMELLIA_CTR:
    case HHSM_MECH_CAMELLIA_CFB: case HHSM_MECH_CAMELLIA_OFB: case HHSM_MECH_CAMELLIA_GCM:
    case HHSM_MECH_SM4_ECB: case HHSM_MECH_SM4_CBC: case HHSM_MECH_SM4_CTR:
    case HHSM_MECH_SM4_CFB: case HHSM_MECH_SM4_OFB: case HHSM_MECH_SM4_GCM:
    case HHSM_MECH_SM4_CCM: case HHSM_MECH_SM4_XTS:
    case HHSM_MECH_DES_ECB: case HHSM_MECH_DES_CBC: case HHSM_MECH_DES3_ECB:
    case HHSM_MECH_DES3_CBC: case HHSM_MECH_DESX_ECB: case HHSM_MECH_DESX_CBC:
    case HHSM_MECH_BLOWFISH_ECB: case HHSM_MECH_BLOWFISH_CBC: case HHSM_MECH_CAST5_ECB:
    case HHSM_MECH_CAST5_CBC: case HHSM_MECH_IDEA_ECB: case HHSM_MECH_IDEA_CBC:
    case HHSM_MECH_RC2_ECB: case HHSM_MECH_RC2_CBC: case HHSM_MECH_RC2_CTR:
    case HHSM_MECH_RC2_CFB: case HHSM_MECH_RC2_OFB: case HHSM_MECH_RC5_ECB:
    case HHSM_MECH_RC5_CBC: case HHSM_MECH_SEED_ECB: case HHSM_MECH_SEED_CBC:
    case HHSM_MECH_SERPENT_ECB: case HHSM_MECH_SERPENT_CBC: case HHSM_MECH_SERPENT_CTR:
    case HHSM_MECH_SERPENT_CFB: case HHSM_MECH_SERPENT_OFB: case HHSM_MECH_TWOFISH_ECB:
    case HHSM_MECH_TWOFISH_CBC: case HHSM_MECH_TWOFISH_CTR: case HHSM_MECH_TWOFISH_CFB:
    case HHSM_MECH_TWOFISH_OFB: case HHSM_MECH_CHACHA20: case HHSM_MECH_SALSA20:
    case HHSM_MECH_RC4: case HHSM_MECH_RC4_HMAC_MD5: case HHSM_MECH_NULL_CIPHER:
    case HHSM_MECH_ASCON_AEAD128: case HHSM_MECH_CHACHA20_POLY1305:
    case HHSM_MECH_MAGMA_ECB: case HHSM_MECH_KUZNYECHIK_ECB: case HHSM_MECH_GOST28147_ECB:
    case HHSM_MECH_MAGMA_CTR: case HHSM_MECH_KUZNYECHIK_CTR: case HHSM_MECH_MAGMA_MGM:
    case HHSM_MECH_KUZNYECHIK_MGM: case HHSM_MECH_GOST28147_CNT:
        return true;
    default:
        return false;
    }
}

static size_t hhsm_cipher_block_size(hhsm_mechanism_t mechanism)
{
    switch(mechanism)
    {
    case HHSM_MECH_DES_ECB: case HHSM_MECH_DES_CBC: case HHSM_MECH_DES3_ECB:
    case HHSM_MECH_DES3_CBC: case HHSM_MECH_DESX_ECB: case HHSM_MECH_DESX_CBC:
    case HHSM_MECH_BLOWFISH_ECB: case HHSM_MECH_BLOWFISH_CBC: case HHSM_MECH_CAST5_ECB:
    case HHSM_MECH_CAST5_CBC: case HHSM_MECH_IDEA_ECB: case HHSM_MECH_IDEA_CBC:
    case HHSM_MECH_RC2_ECB: case HHSM_MECH_RC2_CBC: case HHSM_MECH_RC2_CTR:
    case HHSM_MECH_RC2_CFB: case HHSM_MECH_RC2_OFB: case HHSM_MECH_RC5_ECB:
    case HHSM_MECH_RC5_CBC: case HHSM_MECH_MAGMA_ECB: case HHSM_MECH_MAGMA_CTR:
    case HHSM_MECH_GOST28147_ECB:
        return 8U;
    default:
        return 16U;
    }
}

static bool hhsm_mech_cipher_block_encrypt_cb(const void *usr,const uint8_t *in,uint8_t *out);
static bool hhsm_mech_cipher_block_crypt(hhsm_mech_cipher_state_t *st,const uint8_t *in,uint8_t *out,bool enc);

static bool hhsm_mech_cipher_set_block_key(hhsm_mech_cipher_state_t *st,const uint8_t *key,size_t key_length,
        uint32_t effective_bits)
{
    switch(st->mechanism)
    {
    case HHSM_MECH_AES_ECB: case HHSM_MECH_AES_CBC: case HHSM_MECH_AES_CTR:
    case HHSM_MECH_AES_CFB: case HHSM_MECH_AES_OFB:
        if((key_length!=16U)&&(key_length!=24U)&&(key_length!=32U)) return false;
        if(haes_set_encrypt_key(key,(int)(key_length*8U),&st->ctx.aes.enc)!=0) return false;
        if(haes_set_decrypt_key(key,(int)(key_length*8U),&st->ctx.aes.dec)!=0) return false;
        return true;
    case HHSM_MECH_ARIA_ECB: case HHSM_MECH_ARIA_CBC: case HHSM_MECH_ARIA_CTR:
    case HHSM_MECH_ARIA_CFB: case HHSM_MECH_ARIA_OFB:
        if((key_length!=16U)&&(key_length!=24U)&&(key_length!=32U)) return false;
        return haria_set_key(&st->ctx.aria,key,key_length);
    case HHSM_MECH_CAMELLIA_ECB: case HHSM_MECH_CAMELLIA_CBC: case HHSM_MECH_CAMELLIA_CTR:
    case HHSM_MECH_CAMELLIA_CFB: case HHSM_MECH_CAMELLIA_OFB:
        if((key_length!=16U)&&(key_length!=24U)&&(key_length!=32U)) return false;
        return hcamellia_set_key(&st->ctx.camellia,key,key_length);
    case HHSM_MECH_SM4_ECB: case HHSM_MECH_SM4_CBC: case HHSM_MECH_SM4_CTR:
    case HHSM_MECH_SM4_CFB: case HHSM_MECH_SM4_OFB:
        if(key_length!=16U) return false;
        return (hsm4_set_encrypt_key(key,&st->ctx.sm4.enc)==0)&&(hsm4_set_decrypt_key(key,&st->ctx.sm4.dec)==0);
    case HHSM_MECH_DES_ECB: case HHSM_MECH_DES_CBC:
        if(key_length!=8U) return false;
        return hdes_set_key(key,&st->ctx.des)==0;
    case HHSM_MECH_DES3_ECB: case HHSM_MECH_DES3_CBC:
        if(key_length!=24U) return false;
        return hdes3_set_key_ede(key,&st->ctx.des3)==0;
    case HHSM_MECH_DESX_ECB: case HHSM_MECH_DESX_CBC:
        if(key_length!=24U) return false;
        return hdesx_set_key(key,&st->ctx.desx)==0;
    case HHSM_MECH_BLOWFISH_ECB: case HHSM_MECH_BLOWFISH_CBC:
        return hblowfish_set_key(key,key_length,&st->ctx.blowfish)==0;
    case HHSM_MECH_CAST5_ECB: case HHSM_MECH_CAST5_CBC:
        return hcast5_set_key(key,key_length,&st->ctx.cast5)==0;
    case HHSM_MECH_IDEA_ECB: case HHSM_MECH_IDEA_CBC:
        if(key_length!=16U) return false;
        return hidea_set_key(key,&st->ctx.idea)==0;
    case HHSM_MECH_RC2_ECB: case HHSM_MECH_RC2_CBC: case HHSM_MECH_RC2_CTR:
    case HHSM_MECH_RC2_CFB: case HHSM_MECH_RC2_OFB:
    {
        size_t eff=(effective_bits!=0U)?(size_t)effective_bits:(key_length*8U);
        if((eff==0U)||(eff>key_length*8U)) return false;
        return hrc2_set_key(&st->ctx.rc2,key,key_length,eff);
    }
    case HHSM_MECH_RC5_ECB: case HHSM_MECH_RC5_CBC:
        return hrc5_set_key(key,key_length,&st->ctx.rc5)==0;
    case HHSM_MECH_SEED_ECB: case HHSM_MECH_SEED_CBC:
        if(key_length!=16U) return false;
        return hseed_set_key(key,&st->ctx.seed)==0;
    case HHSM_MECH_SERPENT_ECB: case HHSM_MECH_SERPENT_CBC: case HHSM_MECH_SERPENT_CTR:
    case HHSM_MECH_SERPENT_CFB: case HHSM_MECH_SERPENT_OFB:
        return hserpent_set_key(&st->ctx.serpent,key,key_length);
    case HHSM_MECH_TWOFISH_ECB: case HHSM_MECH_TWOFISH_CBC: case HHSM_MECH_TWOFISH_CTR:
    case HHSM_MECH_TWOFISH_CFB: case HHSM_MECH_TWOFISH_OFB:
        return htwofish_set_key(&st->ctx.twofish,key,key_length);
    case HHSM_MECH_MAGMA_ECB: case HHSM_MECH_MAGMA_CTR:
        if(key_length!=32U) return false;
        return hgost_block_set_key(&st->ctx.gost,HGOST_CIPHER_MAGMA,key);
    case HHSM_MECH_KUZNYECHIK_ECB: case HHSM_MECH_KUZNYECHIK_CTR:
        if(key_length!=32U) return false;
        return hgost_block_set_key(&st->ctx.gost,HGOST_CIPHER_KUZNYECHIK,key);
    case HHSM_MECH_GOST28147_ECB:
        if(key_length!=32U) return false;
        return hgost_block_set_key(&st->ctx.gost,HGOST_CIPHER_GOST28147,key);
    default:
        return false;
    }
}

static bool hhsm_mech_cipher_block_encrypt_cb(const void *usr,const uint8_t *in,uint8_t *out)
{
    hhsm_mech_cipher_state_t *st=(hhsm_mech_cipher_state_t *)usr;
    return hhsm_mech_cipher_block_crypt(st,in,out,true);
}

static bool hhsm_mech_cipher_block_crypt(hhsm_mech_cipher_state_t *st,const uint8_t *in,uint8_t *out,bool enc)
{
    if((st==NULL)||(in==NULL)||(out==NULL)) return false;
    switch(st->mechanism)
    {
    case HHSM_MECH_AES_ECB: case HHSM_MECH_AES_CBC: case HHSM_MECH_AES_CTR:
    case HHSM_MECH_AES_CFB: case HHSM_MECH_AES_OFB:
        if(enc) haes_encrypt(in,out,&st->ctx.aes.enc); else haes_decrypt(in,out,&st->ctx.aes.dec);
        return true;
    case HHSM_MECH_ARIA_ECB: case HHSM_MECH_ARIA_CBC: case HHSM_MECH_ARIA_CTR:
    case HHSM_MECH_ARIA_CFB: case HHSM_MECH_ARIA_OFB:
        return enc?haria_encrypt_block(&st->ctx.aria,in,out):haria_decrypt_block(&st->ctx.aria,in,out);
    case HHSM_MECH_CAMELLIA_ECB: case HHSM_MECH_CAMELLIA_CBC: case HHSM_MECH_CAMELLIA_CTR:
    case HHSM_MECH_CAMELLIA_CFB: case HHSM_MECH_CAMELLIA_OFB:
        return enc?hcamellia_encrypt_block(&st->ctx.camellia,in,out):hcamellia_decrypt_block(&st->ctx.camellia,in,out);
    case HHSM_MECH_SM4_ECB: case HHSM_MECH_SM4_CBC: case HHSM_MECH_SM4_CTR:
    case HHSM_MECH_SM4_CFB: case HHSM_MECH_SM4_OFB:
        if(enc) hsm4_encrypt(in,out,&st->ctx.sm4.enc); else hsm4_decrypt(in,out,&st->ctx.sm4.dec);
        return true;
    case HHSM_MECH_DES_ECB: case HHSM_MECH_DES_CBC:
        if(enc) hdes_encrypt_block(&st->ctx.des,in,out); else hdes_decrypt_block(&st->ctx.des,in,out);
        return true;
    case HHSM_MECH_DES3_ECB: case HHSM_MECH_DES3_CBC:
        if(enc) hdes3_encrypt_block(&st->ctx.des3,in,out); else hdes3_decrypt_block(&st->ctx.des3,in,out);
        return true;
    case HHSM_MECH_DESX_ECB: case HHSM_MECH_DESX_CBC:
        if(enc) hdesx_encrypt_block(&st->ctx.desx,in,out); else hdesx_decrypt_block(&st->ctx.desx,in,out);
        return true;
    case HHSM_MECH_BLOWFISH_ECB: case HHSM_MECH_BLOWFISH_CBC:
        if(enc) hblowfish_encrypt_block(&st->ctx.blowfish,in,out); else hblowfish_decrypt_block(&st->ctx.blowfish,in,out);
        return true;
    case HHSM_MECH_CAST5_ECB: case HHSM_MECH_CAST5_CBC:
        if(enc) hcast5_encrypt_block(&st->ctx.cast5,in,out); else hcast5_decrypt_block(&st->ctx.cast5,in,out);
        return true;
    case HHSM_MECH_IDEA_ECB: case HHSM_MECH_IDEA_CBC:
        if(enc) hidea_encrypt_block(&st->ctx.idea,in,out); else hidea_decrypt_block(&st->ctx.idea,in,out);
        return true;
    case HHSM_MECH_RC2_ECB: case HHSM_MECH_RC2_CBC: case HHSM_MECH_RC2_CTR:
    case HHSM_MECH_RC2_CFB: case HHSM_MECH_RC2_OFB:
        return enc?hrc2_encrypt_block(&st->ctx.rc2,in,out):hrc2_decrypt_block(&st->ctx.rc2,in,out);
    case HHSM_MECH_RC5_ECB: case HHSM_MECH_RC5_CBC:
        if(enc) hrc5_encrypt_block(&st->ctx.rc5,in,out); else hrc5_decrypt_block(&st->ctx.rc5,in,out);
        return true;
    case HHSM_MECH_SEED_ECB: case HHSM_MECH_SEED_CBC:
        if(enc) hseed_encrypt_block(&st->ctx.seed,in,out); else hseed_decrypt_block(&st->ctx.seed,in,out);
        return true;
    case HHSM_MECH_SERPENT_ECB: case HHSM_MECH_SERPENT_CBC: case HHSM_MECH_SERPENT_CTR:
    case HHSM_MECH_SERPENT_CFB: case HHSM_MECH_SERPENT_OFB:
        return enc?hserpent_encrypt_block(&st->ctx.serpent,in,out):hserpent_decrypt_block(&st->ctx.serpent,in,out);
    case HHSM_MECH_TWOFISH_ECB: case HHSM_MECH_TWOFISH_CBC: case HHSM_MECH_TWOFISH_CTR:
    case HHSM_MECH_TWOFISH_CFB: case HHSM_MECH_TWOFISH_OFB:
        return enc?htwofish_encrypt_block(&st->ctx.twofish,in,out):htwofish_decrypt_block(&st->ctx.twofish,in,out);
    case HHSM_MECH_MAGMA_ECB: case HHSM_MECH_MAGMA_CTR:
        return enc?hmagma_encrypt_block(&st->ctx.gost.ctx.magma,in,out):hmagma_decrypt_block(&st->ctx.gost.ctx.magma,in,out);
    case HHSM_MECH_KUZNYECHIK_ECB: case HHSM_MECH_KUZNYECHIK_CTR:
        return enc?hkuznyechik_encrypt_block(&st->ctx.gost.ctx.kuznyechik,in,out):hkuznyechik_decrypt_block(&st->ctx.gost.ctx.kuznyechik,in,out);
    case HHSM_MECH_GOST28147_ECB:
        return enc?hgost28147_encrypt_block(&st->ctx.gost.ctx.gost28147,in,out):hgost28147_decrypt_block(&st->ctx.gost.ctx.gost28147,in,out);
    default:
        return false;
    }
}

static bool hhsm_mech_is_ascon_or_chacha_aead(hhsm_mechanism_t m)
{
    return (m==HHSM_MECH_ASCON_AEAD128)||(m==HHSM_MECH_CHACHA20_POLY1305);
}

static bool hhsm_mech_cipher_is_aead(hhsm_mechanism_t m)
{
    switch(m)
    {
    case HHSM_MECH_AES_GCM: case HHSM_MECH_AES_CCM: case HHSM_MECH_AES_OCB:
    case HHSM_MECH_AES_SIV: case HHSM_MECH_AES_GCM_SIV: case HHSM_MECH_AES_EAX:
    case HHSM_MECH_ARIA_GCM: case HHSM_MECH_ARIA_CCM: case HHSM_MECH_CAMELLIA_GCM:
    case HHSM_MECH_SM4_GCM: case HHSM_MECH_SM4_CCM: case HHSM_MECH_ASCON_AEAD128:
    case HHSM_MECH_CHACHA20_POLY1305: case HHSM_MECH_MAGMA_MGM:
    case HHSM_MECH_KUZNYECHIK_MGM:
        return true;
    default:
        return false;
    }
}

static bool hhsm_mech_cipher_is_oneshot_only(hhsm_mechanism_t m)
{
    if(hhsm_mech_cipher_is_aead(m)) return true;
    switch(m)
    {
    case HHSM_MECH_AES_XTS: case HHSM_MECH_SM4_XTS: case HHSM_MECH_AES_CTS:
    case HHSM_MECH_AES_KEY_WRAP: case HHSM_MECH_AES_KEY_WRAP_PAD:
    case HHSM_MECH_DES3_KEY_WRAP: case HHSM_MECH_RC4_HMAC_MD5:
        return true;
    default:
        return false;
    }
}

static hhsm_error_t hhsm_cipher_init(hhsm_mech_context_t *ctx)
{
    hhsm_mech_cipher_state_t *st=&ctx->state.cipher;
    memset(st,0,sizeof(*st));
    st->mechanism=ctx->mechanism;
    st->block_size=hhsm_cipher_block_size(ctx->mechanism);
    st->tag_size=(ctx->params.tag_size!=0U)?ctx->params.tag_size:16U;
    st->key_length=ctx->key_length;
    bool wrap=(ctx->kind==HHSM_OPERATION_KIND_WRAP);
    bool encrypt=(ctx->kind==HHSM_OPERATION_KIND_ENCRYPT)||wrap;
    st->encrypt=encrypt;
    if(ctx->mechanism==HHSM_MECH_NULL_CIPHER)
    {
        return HHSM_OK;
    }
    if(ctx->key_length==0U)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    switch(ctx->mechanism)
    {
    case HHSM_MECH_CHACHA20:
    {
        const uint8_t *nonce=NULL; size_t nonce_length=0U;
        if((ctx->key_length!=32U)||(!hhsm_mech_get_nonce(&ctx->params,&nonce,&nonce_length))||(nonce_length!=12U))
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        if(hchacha20_setkey(&st->ctx.chacha20,ctx->key)!=0) return HHSM_ERR_INTERNAL;
        if(hchacha20_starts(&st->ctx.chacha20,nonce,ctx->params.counter)!=0) return HHSM_ERR_INTERNAL;
        return HHSM_OK;
    }
    case HHSM_MECH_SALSA20:
    {
        const uint8_t *nonce=NULL; size_t nonce_length=0U;
        if((ctx->key_length!=32U)||(!hhsm_mech_get_nonce(&ctx->params,&nonce,&nonce_length))||(nonce_length!=8U))
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        if(hsalsa20_setkey(&st->ctx.salsa20,ctx->key)!=0) return HHSM_ERR_INTERNAL;
        if(hsalsa20_starts(&st->ctx.salsa20,nonce,(uint64_t)ctx->params.counter)!=0) return HHSM_ERR_INTERNAL;
        return HHSM_OK;
    }
    case HHSM_MECH_RC4:
        hrc4_set_key(&st->ctx.rc4,ctx->key,ctx->key_length);
        return HHSM_OK;
    case HHSM_MECH_GOST28147_CNT:
    {
        const uint8_t *iv=NULL; size_t iv_length=0U;
        if((ctx->key_length!=32U)||(!hhsm_mech_get_nonce(&ctx->params,&iv,&iv_length))||(iv_length!=8U))
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        if(!hgost28147_cnt_init(&st->ctx.gost28147_cnt,ctx->key,iv)) return HHSM_ERR_INTERNAL;
        return HHSM_OK;
    }
    default:
        break;
    }
    if(hhsm_mech_cipher_is_oneshot_only(ctx->mechanism))
    {
        if(hhsm_mech_cipher_is_aead(ctx->mechanism))
        {
            if((ctx->kind!=HHSM_OPERATION_KIND_ENCRYPT)&&(ctx->kind!=HHSM_OPERATION_KIND_DECRYPT))
            {
                return HHSM_ERR_INVALID_ARGUMENT;
            }
            if(ctx->params.tag_size!=0U)
            {
                if((ctx->mechanism==HHSM_MECH_AES_CCM)||(ctx->mechanism==HHSM_MECH_ARIA_CCM)||
                        (ctx->mechanism==HHSM_MECH_SM4_CCM))
                {
                    if((ctx->params.tag_size<4U)||(ctx->params.tag_size>16U)||((ctx->params.tag_size%2U)!=0U))
                    {
                        return HHSM_ERR_INVALID_ARGUMENT;
                    }
                }
                else if(ctx->mechanism==HHSM_MECH_AES_OCB)
                {
                    if((ctx->params.tag_size<1U)||(ctx->params.tag_size>16U)) return HHSM_ERR_INVALID_ARGUMENT;
                }
                else if(ctx->params.tag_size!=16U)
                {
                    return HHSM_ERR_INVALID_ARGUMENT;
                }
            }
            if(ctx->kind==HHSM_OPERATION_KIND_DECRYPT)
            {
                if((ctx->params.tag==NULL)||(ctx->params.tag_length!=st->tag_size))
                {
                    return HHSM_ERR_INVALID_ARGUMENT;
                }
            }
        }
        return HHSM_OK;
    }
    /* 流式分组模式 */
    hhsm_cipher_mode_t mode=hhsm_cipher_mode_from_mechanism(ctx->mechanism);
    if(!hhsm_mech_cipher_set_block_key(st,ctx->key,ctx->key_length,ctx->params.effective_bits))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if((mode==HHSM_CIPHER_CBC)||(mode==HHSM_CIPHER_CTR)||(mode==HHSM_CIPHER_CFB)||(mode==HHSM_CIPHER_OFB))
    {
        const uint8_t *iv=NULL; size_t iv_length=0U;
        if(!hhsm_mech_get_nonce(&ctx->params,&iv,&iv_length)||(iv_length!=st->block_size)||(st->block_size>sizeof(st->iv)))
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        memcpy(st->iv,iv,st->block_size);
        st->num=0U;
    }
    return HHSM_OK;
}

static hhsm_error_t hhsm_cipher_update(hhsm_mech_context_t *ctx,const uint8_t *input,size_t input_length,
        uint8_t *output,size_t capacity,size_t *outlen)
{
    hhsm_mech_cipher_state_t *st=&ctx->state.cipher;
    *outlen=0U;
    if(hhsm_mech_cipher_is_oneshot_only(ctx->mechanism))
    {
        if((ctx->input_length>HHSM_MECHANISM_MAX_INPUT_LENGTH) ||
                (input_length>(HHSM_MECHANISM_MAX_INPUT_LENGTH-ctx->input_length)))
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        if(!hhsm_mech_buffer_append(ctx,input,input_length,HHSM_MECHANISM_MAX_INPUT_LENGTH)) return HHSM_ERR_NO_MEMORY;
        return HHSM_OK;
    }
    if(hhsm_mech_is_ascon_or_chacha_aead(ctx->mechanism)) return HHSM_ERR_NOT_SUPPORTED;
    if(input_length==0U) return HHSM_OK;
    if(input_length>HHSM_MECHANISM_MAX_INPUT_LENGTH-ctx->input_length) return HHSM_ERR_INVALID_ARGUMENT;
    ctx->input_length+=input_length;
    hhsm_cipher_mode_t mode=hhsm_cipher_mode_from_mechanism(ctx->mechanism);
    if(mode==HHSM_CIPHER_STREAM)
    {
        if((input==NULL)||(output==NULL)||(capacity<input_length))
        {
            return HHSM_ERR_BUFFER_TOO_SMALL;
        }
        switch(ctx->mechanism)
        {
        case HHSM_MECH_NULL_CIPHER:
            if(hnull_encrypt(input,output,input_length)!=0) return HHSM_ERR_INTERNAL;
            break;
        case HHSM_MECH_RC4:
            hrc4_rc4(&st->ctx.rc4,input_length,input,output);
            break;
        case HHSM_MECH_CHACHA20:
            if(hchacha20_update(&st->ctx.chacha20,input_length,input,output)!=0) return HHSM_ERR_INTERNAL;
            break;
        case HHSM_MECH_SALSA20:
            if(hsalsa20_update(&st->ctx.salsa20,input_length,input,output)!=0) return HHSM_ERR_INTERNAL;
            break;
        case HHSM_MECH_GOST28147_CNT:
            if(!hgost28147_cnt_crypt(&st->ctx.gost28147_cnt,input,output,input_length)) return HHSM_ERR_INTERNAL;
            break;
        default:
            return HHSM_ERR_NOT_SUPPORTED;
        }
        *outlen=input_length;
        return HHSM_OK;
    }
    if(mode==HHSM_CIPHER_CTR||mode==HHSM_CIPHER_CFB||mode==HHSM_CIPHER_OFB)
    {
        if((input==NULL)||(output==NULL)||(capacity<input_length)) return HHSM_ERR_BUFFER_TOO_SMALL;
        bool ok=true;
        if(mode==HHSM_CIPHER_CTR)
        {
            size_t offset=0U;
            while((offset<input_length)&&ok)
            {
                if(st->num==0U)
                {
                    if(!hhsm_mech_cipher_block_crypt(st,st->iv,st->block,true))
                    {
                        ok=false;
                        break;
                    }
                    for(size_t i=st->block_size;i>0U;i--)
                    {
                        st->iv[i-1U]++;
                        if(st->iv[i-1U]!=0U) break;
                    }
                }
                size_t copy=st->block_size-st->num;
                if(copy>(input_length-offset)) copy=input_length-offset;
                for(size_t i=0U;i<copy;i++)
                {
                    output[offset+i]=(uint8_t)(input[offset+i]^st->block[st->num+i]);
                }
                st->num+=copy;
                if(st->num==st->block_size) st->num=0U;
                offset+=copy;
            }
        }
        else if(mode==HHSM_CIPHER_CFB)
        {
            ok=hblockmode_cfb128(st,hhsm_mech_cipher_block_encrypt_cb,st->block_size,st->iv,&st->num,input,output,input_length,st->encrypt);
        }
        else
        {
            ok=hblockmode_ofb(st,hhsm_mech_cipher_block_encrypt_cb,st->block_size,st->iv,&st->num,input,output,input_length);
        }
        if(!ok) return HHSM_ERR_INTERNAL;
        *outlen=input_length;
        return HHSM_OK;
    }
    /* ECB/CBC 缓冲整块 */
    size_t total=st->block_used+input_length;
    size_t full_blocks=total/st->block_size;
    size_t produced=full_blocks*st->block_size;
    if((produced>0U)&&((output==NULL)||(capacity<produced)))
    {
        return HHSM_ERR_BUFFER_TOO_SMALL;
    }
    size_t offset=0U;
    size_t out_offset=0U;
    if(st->block_used>0U)
    {
        size_t need=st->block_size-st->block_used;
        size_t copy=(input_length<need)?input_length:need;
        memcpy(st->block+st->block_used,input,copy);
        st->block_used+=copy;
        input+=copy;
        input_length-=copy;
        offset+=copy;
        if(st->block_used==st->block_size)
        {
            uint8_t tmp[16];
            memset(tmp,0,sizeof(tmp));
            if(st->encrypt)
            {
                for(size_t i=0;i<st->block_size;i++) tmp[i]=(uint8_t)(st->block[i]^st->iv[i]);
                if(!hhsm_mech_cipher_block_crypt(st,tmp,output+out_offset,true))
                {
                    hsecure_zero(tmp,sizeof(tmp));
                    return HHSM_ERR_INTERNAL;
                }
                memcpy(st->iv,output+out_offset,st->block_size);
            }
            else
            {
                if(!hhsm_mech_cipher_block_crypt(st,st->block,tmp,false))
                {
                    hsecure_zero(tmp,sizeof(tmp));
                    return HHSM_ERR_INTERNAL;
                }
                for(size_t i=0;i<st->block_size;i++) output[out_offset+i]=(uint8_t)(tmp[i]^st->iv[i]);
                memcpy(st->iv,st->block,st->block_size);
            }
            hsecure_zero(tmp,sizeof(tmp));
            out_offset+=st->block_size;
            st->block_used=0U;
        }
    }
    while(input_length>=st->block_size)
    {
        uint8_t tmp[16];
        memset(tmp,0,sizeof(tmp));
        if(mode==HHSM_CIPHER_CBC)
        {
            if(st->encrypt)
            {
                for(size_t i=0;i<st->block_size;i++) tmp[i]=(uint8_t)(input[i]^st->iv[i]);
                if(!hhsm_mech_cipher_block_crypt(st,tmp,output+out_offset,true))
                {
                    hsecure_zero(tmp,sizeof(tmp));
                    return HHSM_ERR_INTERNAL;
                }
                memcpy(st->iv,output+out_offset,st->block_size);
            }
            else
            {
                if(!hhsm_mech_cipher_block_crypt(st,input,tmp,false))
                {
                    hsecure_zero(tmp,sizeof(tmp));
                    return HHSM_ERR_INTERNAL;
                }
                for(size_t i=0;i<st->block_size;i++) output[out_offset+i]=(uint8_t)(tmp[i]^st->iv[i]);
                memcpy(st->iv,input,st->block_size);
            }
        }
        else
        {
            if(!hhsm_mech_cipher_block_crypt(st,input,output+out_offset,st->encrypt))
            {
                hsecure_zero(tmp,sizeof(tmp));
                return HHSM_ERR_INTERNAL;
            }
        }
        hsecure_zero(tmp,sizeof(tmp));
        input+=st->block_size;
        input_length-=st->block_size;
        out_offset+=st->block_size;
    }
    if(input_length>0U)
    {
        memcpy(st->block,input,input_length);
        st->block_used=input_length;
    }
    (void)offset;
    *outlen=out_offset;
    return HHSM_OK;
}

static hhsm_error_t hhsm_aead_finalize_output(hhsm_mech_context_t *ctx,uint8_t *output,size_t capacity,
        size_t *outlen,const uint8_t *data,size_t data_length,const uint8_t tag[16],size_t tag_size,bool decrypt)
{
    if(decrypt)
    {
        if((data_length>0U)&&((output==NULL)||(capacity<data_length))) return HHSM_ERR_BUFFER_TOO_SMALL;
        if((data_length>0U)&&(data!=output))
        {
            /* 数据已直接写入output;此处无需复制 */
        }
        *outlen=data_length;
        return HHSM_OK;
    }
    uint8_t *tag_out=ctx->params.tag_out;
    size_t tag_out_capacity=ctx->params.tag_out_capacity;
    if(tag_out!=NULL)
    {
        if(tag_out_capacity<tag_size) return HHSM_ERR_BUFFER_TOO_SMALL;
        if((data_length>0U)&&((output==NULL)||(capacity<data_length))) return HHSM_ERR_BUFFER_TOO_SMALL;
        memcpy(tag_out,tag,tag_size);
        if(ctx->params.tag_out_length!=NULL) *ctx->params.tag_out_length=tag_size;
        *outlen=data_length;
        return HHSM_OK;
    }
    if((output==NULL)||(capacity<data_length+tag_size)) return HHSM_ERR_BUFFER_TOO_SMALL;
    if((data_length>0U)&&(data!=output)) memcpy(output,data,data_length);
    memcpy(output+data_length,tag,tag_size);
    *outlen=data_length+tag_size;
    if(ctx->params.tag_out_length!=NULL) *ctx->params.tag_out_length=tag_size;
    return HHSM_OK;
}

#define HHSM_AEAD_RETURN(expr) do { hhsm_error_t hhs_aead_result=(expr); hsecure_zero(tag,sizeof(tag)); return hhs_aead_result; } while(0)
static hhsm_error_t hhsm_cipher_final_aead(hhsm_mech_context_t *ctx,uint8_t *output,size_t capacity,size_t *outlen)
{
    const uint8_t *input=ctx->input;
    size_t input_length=ctx->input_length;
    const uint8_t *aad=ctx->params.aad;
    size_t aad_length=ctx->params.aad_length;
    bool encrypt=(ctx->kind==HHSM_OPERATION_KIND_ENCRYPT);
    hhsm_mech_cipher_state_t *st=&ctx->state.cipher;
    uint8_t tag[16];
    memset(tag,0,sizeof(tag));
    bool ok=false;
    const uint8_t *nonce=NULL;
    size_t nonce_length=0U;
    if((ctx->mechanism!=HHSM_MECH_AES_SIV)&&(!hhsm_mech_get_nonce(&ctx->params,&nonce,&nonce_length)))
    {
        HHSM_AEAD_RETURN(HHSM_ERR_INVALID_ARGUMENT);
    }
    if((input_length>0U)&&(input==NULL)) HHSM_AEAD_RETURN(HHSM_ERR_INVALID_ARGUMENT);
    if((encrypt)&&(input_length>0U)&&((output==NULL)||(capacity<input_length))) HHSM_AEAD_RETURN(HHSM_ERR_BUFFER_TOO_SMALL);
    switch(ctx->mechanism)
    {
    case HHSM_MECH_AES_GCM:
    {
        if((input_length>0U)&&(output==NULL)) HHSM_AEAD_RETURN(HHSM_ERR_INVALID_ARGUMENT);
        uint8_t *tmp_out=NULL;
        uint8_t *out_buf=NULL;
        if(encrypt||!encrypt)
        {
            if(input_length>0U)
            {
                if(output==NULL) HHSM_AEAD_RETURN(HHSM_ERR_INVALID_ARGUMENT);
                out_buf=output;
            }
        }
        (void)tmp_out;
        haes_gcm_context_t gcm;
        memset(&gcm,0,sizeof(gcm));
        if(haes_gcm_set_key(&gcm,ctx->key,(int)(ctx->key_length*8U))!=0) { hsecure_zero(&gcm,sizeof(gcm)); HHSM_AEAD_RETURN(HHSM_ERR_INVALID_ARGUMENT); }
        if(encrypt)
        {
            ok=haes_gcm_encrypt(&gcm,nonce,nonce_length,aad,aad_length,input,input_length,out_buf,tag);
            hsecure_zero(&gcm,sizeof(gcm));
            if(!ok) HHSM_AEAD_RETURN(HHSM_ERR_INTERNAL);
            HHSM_AEAD_RETURN(hhsm_aead_finalize_output(ctx,output,capacity,outlen,output,input_length,tag,16U,false));
        }
        else
        {
            ok=haes_gcm_decrypt(&gcm,nonce,nonce_length,aad,aad_length,input,input_length,ctx->params.tag,out_buf);
            hsecure_zero(&gcm,sizeof(gcm));
            if(!ok) HHSM_AEAD_RETURN(HHSM_ERR_AUTHENTICATION);
            *outlen=input_length;
            HHSM_AEAD_RETURN(HHSM_OK);
        }
    }
    case HHSM_MECH_ARIA_GCM:
    {
        haria_gcm_context_t g;
        memset(&g,0,sizeof(g));
        if(haria_gcm_set_key(&g,ctx->key,ctx->key_length)!=0) { hsecure_zero(&g,sizeof(g)); HHSM_AEAD_RETURN(HHSM_ERR_INVALID_ARGUMENT); }
        if(encrypt)
        {
            ok=haria_gcm_encrypt(&g,nonce,nonce_length,aad,aad_length,input,input_length,output,tag);
            hsecure_zero(&g,sizeof(g));
            if(!ok) HHSM_AEAD_RETURN(HHSM_ERR_INTERNAL);
            HHSM_AEAD_RETURN(hhsm_aead_finalize_output(ctx,output,capacity,outlen,output,input_length,tag,16U,false));
        }
        ok=haria_gcm_decrypt(&g,nonce,nonce_length,aad,aad_length,input,input_length,ctx->params.tag,output);
        hsecure_zero(&g,sizeof(g));
        if(!ok) HHSM_AEAD_RETURN(HHSM_ERR_AUTHENTICATION);
        *outlen=input_length;
        HHSM_AEAD_RETURN(HHSM_OK);
    }
    case HHSM_MECH_CAMELLIA_GCM:
    {
        hcamellia_gcm_context_t g;
        memset(&g,0,sizeof(g));
        if(hcamellia_gcm_set_key(&g,ctx->key,ctx->key_length)!=0) { hsecure_zero(&g,sizeof(g)); HHSM_AEAD_RETURN(HHSM_ERR_INVALID_ARGUMENT); }
        if(encrypt)
        {
            ok=hcamellia_gcm_encrypt(&g,nonce,nonce_length,aad,aad_length,input,input_length,output,tag);
            hsecure_zero(&g,sizeof(g));
            if(!ok) HHSM_AEAD_RETURN(HHSM_ERR_INTERNAL);
            HHSM_AEAD_RETURN(hhsm_aead_finalize_output(ctx,output,capacity,outlen,output,input_length,tag,16U,false));
        }
        ok=hcamellia_gcm_decrypt(&g,nonce,nonce_length,aad,aad_length,input,input_length,ctx->params.tag,output);
        hsecure_zero(&g,sizeof(g));
        if(!ok) HHSM_AEAD_RETURN(HHSM_ERR_AUTHENTICATION);
        *outlen=input_length;
        HHSM_AEAD_RETURN(HHSM_OK);
    }
    case HHSM_MECH_SM4_GCM:
    {
        hsm4_gcm_context_t g;
        memset(&g,0,sizeof(g));
        if(hsm4_gcm_set_key(&g,ctx->key)!=0) { hsecure_zero(&g,sizeof(g)); HHSM_AEAD_RETURN(HHSM_ERR_INVALID_ARGUMENT); }
        if(encrypt)
        {
            ok=hsm4_gcm_encrypt(&g,nonce,nonce_length,aad,aad_length,input,input_length,output,tag);
            hsecure_zero(&g,sizeof(g));
            if(!ok) HHSM_AEAD_RETURN(HHSM_ERR_INTERNAL);
            HHSM_AEAD_RETURN(hhsm_aead_finalize_output(ctx,output,capacity,outlen,output,input_length,tag,16U,false));
        }
        ok=hsm4_gcm_decrypt(&g,nonce,nonce_length,aad,aad_length,input,input_length,ctx->params.tag,output);
        hsecure_zero(&g,sizeof(g));
        if(!ok) HHSM_AEAD_RETURN(HHSM_ERR_AUTHENTICATION);
        *outlen=input_length;
        HHSM_AEAD_RETURN(HHSM_OK);
    }
    case HHSM_MECH_AES_CCM:
    {
        hccm_context_t ccm;
        memset(&ccm,0,sizeof(ccm));
        if(hccm_set_key(&ccm,ctx->key,(int)(ctx->key_length*8U),st->tag_size)!=0) { hsecure_zero(&ccm,sizeof(ccm)); HHSM_AEAD_RETURN(HHSM_ERR_INVALID_ARGUMENT); }
        if(nonce_length<7U||nonce_length>13U) { hsecure_zero(&ccm,sizeof(ccm)); HHSM_AEAD_RETURN(HHSM_ERR_INVALID_ARGUMENT); }
        if(encrypt)
        {
            ok=hccm_encrypt(&ccm,nonce,nonce_length,aad,aad_length,input,input_length,output,tag);
            hsecure_zero(&ccm,sizeof(ccm));
            if(!ok) HHSM_AEAD_RETURN(HHSM_ERR_INTERNAL);
            HHSM_AEAD_RETURN(hhsm_aead_finalize_output(ctx,output,capacity,outlen,output,input_length,tag,st->tag_size,false));
        }
        ok=hccm_decrypt(&ccm,nonce,nonce_length,aad,aad_length,input,input_length,ctx->params.tag,output);
        hsecure_zero(&ccm,sizeof(ccm));
        if(!ok) HHSM_AEAD_RETURN(HHSM_ERR_AUTHENTICATION);
        *outlen=input_length;
        HHSM_AEAD_RETURN(HHSM_OK);
    }
    case HHSM_MECH_ARIA_CCM:
    {
        haria_ccm_context_t ccm;
        memset(&ccm,0,sizeof(ccm));
        if(haria_ccm_set_key(&ccm,ctx->key,ctx->key_length,st->tag_size)!=0) { hsecure_zero(&ccm,sizeof(ccm)); HHSM_AEAD_RETURN(HHSM_ERR_INVALID_ARGUMENT); }
        if(encrypt)
        {
            ok=haria_ccm_encrypt(&ccm,nonce,nonce_length,aad,aad_length,input,input_length,output,tag);
            hsecure_zero(&ccm,sizeof(ccm));
            if(!ok) HHSM_AEAD_RETURN(HHSM_ERR_INTERNAL);
            HHSM_AEAD_RETURN(hhsm_aead_finalize_output(ctx,output,capacity,outlen,output,input_length,tag,st->tag_size,false));
        }
        ok=haria_ccm_decrypt(&ccm,nonce,nonce_length,aad,aad_length,input,input_length,ctx->params.tag,output);
        hsecure_zero(&ccm,sizeof(ccm));
        if(!ok) HHSM_AEAD_RETURN(HHSM_ERR_AUTHENTICATION);
        *outlen=input_length;
        HHSM_AEAD_RETURN(HHSM_OK);
    }
    case HHSM_MECH_SM4_CCM:
    {
        hsm4_ccm_context_t ccm;
        memset(&ccm,0,sizeof(ccm));
        if(hsm4_ccm_set_key(&ccm,ctx->key,st->tag_size)!=0) { hsecure_zero(&ccm,sizeof(ccm)); HHSM_AEAD_RETURN(HHSM_ERR_INVALID_ARGUMENT); }
        if(encrypt)
        {
            ok=hsm4_ccm_encrypt(&ccm,nonce,nonce_length,aad,aad_length,input,input_length,output,tag);
            hsecure_zero(&ccm,sizeof(ccm));
            if(!ok) HHSM_AEAD_RETURN(HHSM_ERR_INTERNAL);
            HHSM_AEAD_RETURN(hhsm_aead_finalize_output(ctx,output,capacity,outlen,output,input_length,tag,st->tag_size,false));
        }
        ok=hsm4_ccm_decrypt(&ccm,nonce,nonce_length,aad,aad_length,input,input_length,ctx->params.tag,output);
        hsecure_zero(&ccm,sizeof(ccm));
        if(!ok) HHSM_AEAD_RETURN(HHSM_ERR_AUTHENTICATION);
        *outlen=input_length;
        HHSM_AEAD_RETURN(HHSM_OK);
    }
    case HHSM_MECH_AES_OCB:
    {
        haes_ocb_context_t ocb;
        memset(&ocb,0,sizeof(ocb));
        if(haes_ocb_set_key(&ocb,ctx->key,(int)(ctx->key_length*8U))!=0) { hsecure_zero(&ocb,sizeof(ocb)); HHSM_AEAD_RETURN(HHSM_ERR_INVALID_ARGUMENT); }
        if(encrypt)
        {
            ok=haes_ocb_encrypt(&ocb,nonce,nonce_length,aad,aad_length,input,input_length,output,tag,st->tag_size);
            hsecure_zero(&ocb,sizeof(ocb));
            if(!ok) HHSM_AEAD_RETURN(HHSM_ERR_INTERNAL);
            HHSM_AEAD_RETURN(hhsm_aead_finalize_output(ctx,output,capacity,outlen,output,input_length,tag,st->tag_size,false));
        }
        ok=haes_ocb_decrypt(&ocb,nonce,nonce_length,aad,aad_length,input,input_length,ctx->params.tag,st->tag_size,output);
        hsecure_zero(&ocb,sizeof(ocb));
        if(!ok) HHSM_AEAD_RETURN(HHSM_ERR_AUTHENTICATION);
        *outlen=input_length;
        HHSM_AEAD_RETURN(HHSM_OK);
    }
    case HHSM_MECH_AES_SIV:
    {
        if((ctx->key_length!=32U)&&(ctx->key_length!=48U)&&(ctx->key_length!=64U)) HHSM_AEAD_RETURN(HHSM_ERR_INVALID_ARGUMENT);
        haes_siv_context_t siv;
        memset(&siv,0,sizeof(siv));
        if(haes_siv_set_key(&siv,ctx->key,(int)(ctx->key_length*4U))!=0) { hsecure_zero(&siv,sizeof(siv)); HHSM_AEAD_RETURN(HHSM_ERR_INVALID_ARGUMENT); }
        haes_siv_aad_t aad_list[1];
        memset(aad_list,0,sizeof(aad_list));
        size_t aad_count=0U;
        if(aad!=NULL)
        {
            aad_list[0].data=aad;
            aad_list[0].length=aad_length;
            aad_count=1U;
        }
        if(encrypt)
        {
            ok=haes_siv_encrypt(&siv,aad_list,aad_count,input,input_length,output,tag);
            hsecure_zero(&siv,sizeof(siv));
            if(!ok) HHSM_AEAD_RETURN(HHSM_ERR_INTERNAL);
            HHSM_AEAD_RETURN(hhsm_aead_finalize_output(ctx,output,capacity,outlen,output,input_length,tag,16U,false));
        }
        ok=haes_siv_decrypt(&siv,aad_list,aad_count,input,input_length,ctx->params.tag,output);
        hsecure_zero(&siv,sizeof(siv));
        if(!ok) HHSM_AEAD_RETURN(HHSM_ERR_AUTHENTICATION);
        *outlen=input_length;
        HHSM_AEAD_RETURN(HHSM_OK);
    }
    case HHSM_MECH_AES_GCM_SIV:
    {
        if(nonce_length!=12U) HHSM_AEAD_RETURN(HHSM_ERR_INVALID_ARGUMENT);
        haes_gcm_siv_context_t g;
        memset(&g,0,sizeof(g));
        if(haes_gcm_siv_set_key(&g,ctx->key,(int)(ctx->key_length*8U))!=0) { hsecure_zero(&g,sizeof(g)); HHSM_AEAD_RETURN(HHSM_ERR_INVALID_ARGUMENT); }
        if(encrypt)
        {
            ok=haes_gcm_siv_encrypt(&g,nonce,aad,aad_length,input,input_length,output,tag);
            hsecure_zero(&g,sizeof(g));
            if(!ok) HHSM_AEAD_RETURN(HHSM_ERR_INTERNAL);
            HHSM_AEAD_RETURN(hhsm_aead_finalize_output(ctx,output,capacity,outlen,output,input_length,tag,16U,false));
        }
        ok=haes_gcm_siv_decrypt(&g,nonce,aad,aad_length,input,input_length,ctx->params.tag,output);
        hsecure_zero(&g,sizeof(g));
        if(!ok) HHSM_AEAD_RETURN(HHSM_ERR_AUTHENTICATION);
        *outlen=input_length;
        HHSM_AEAD_RETURN(HHSM_OK);
    }
    case HHSM_MECH_AES_EAX:
    {
        haes_eax_context_t eax;
        memset(&eax,0,sizeof(eax));
        if(haes_eax_set_key(&eax,ctx->key,(int)(ctx->key_length*8U))!=0) { hsecure_zero(&eax,sizeof(eax)); HHSM_AEAD_RETURN(HHSM_ERR_INVALID_ARGUMENT); }
        if(encrypt)
        {
            ok=haes_eax_encrypt(&eax,nonce,nonce_length,aad,aad_length,input,input_length,output,tag);
            hsecure_zero(&eax,sizeof(eax));
            if(!ok) HHSM_AEAD_RETURN(HHSM_ERR_INTERNAL);
            HHSM_AEAD_RETURN(hhsm_aead_finalize_output(ctx,output,capacity,outlen,output,input_length,tag,16U,false));
        }
        ok=haes_eax_decrypt(&eax,nonce,nonce_length,aad,aad_length,input,input_length,ctx->params.tag,output);
        hsecure_zero(&eax,sizeof(eax));
        if(!ok) HHSM_AEAD_RETURN(HHSM_ERR_AUTHENTICATION);
        *outlen=input_length;
        HHSM_AEAD_RETURN(HHSM_OK);
    }
    case HHSM_MECH_ASCON_AEAD128:
    {
        if(ctx->key_length!=HASCON_AEAD128_KEY_SIZE) HHSM_AEAD_RETURN(HHSM_ERR_INVALID_ARGUMENT);
        if(nonce_length!=HASCON_AEAD128_NONCE_SIZE) HHSM_AEAD_RETURN(HHSM_ERR_INVALID_ARGUMENT);
        hascon_aead128_context_t ascon;
        memset(&ascon,0,sizeof(ascon));
        if(hascon_aead128_set_key(&ascon,ctx->key)!=0) { hsecure_zero(&ascon,sizeof(ascon)); HHSM_AEAD_RETURN(HHSM_ERR_INVALID_ARGUMENT); }
        if(encrypt)
        {
            ok=hascon_aead128_encrypt(&ascon,nonce,aad,aad_length,input,input_length,output,tag);
            hsecure_zero(&ascon,sizeof(ascon));
            if(!ok) HHSM_AEAD_RETURN(HHSM_ERR_INTERNAL);
            HHSM_AEAD_RETURN(hhsm_aead_finalize_output(ctx,output,capacity,outlen,output,input_length,tag,HASCON_AEAD128_TAG_SIZE,false));
        }
        ok=hascon_aead128_decrypt(&ascon,nonce,aad,aad_length,input,input_length,ctx->params.tag,output);
        hsecure_zero(&ascon,sizeof(ascon));
        if(!ok) HHSM_AEAD_RETURN(HHSM_ERR_AUTHENTICATION);
        *outlen=input_length;
        HHSM_AEAD_RETURN(HHSM_OK);
    }
    case HHSM_MECH_CHACHA20_POLY1305:
    {
        if(ctx->key_length!=32U) HHSM_AEAD_RETURN(HHSM_ERR_INVALID_ARGUMENT);
        if(nonce_length!=12U) HHSM_AEAD_RETURN(HHSM_ERR_INVALID_ARGUMENT);
        if(encrypt)
        {
            ok=hchacha20_poly1305_encrypt(ctx->key,nonce,aad,aad_length,input,input_length,output,tag);
            if(!ok) HHSM_AEAD_RETURN(HHSM_ERR_INTERNAL);
            HHSM_AEAD_RETURN(hhsm_aead_finalize_output(ctx,output,capacity,outlen,output,input_length,tag,16U,false));
        }
        ok=hchacha20_poly1305_decrypt(ctx->key,nonce,aad,aad_length,input,input_length,ctx->params.tag,output);
        if(!ok) HHSM_AEAD_RETURN(HHSM_ERR_AUTHENTICATION);
        *outlen=input_length;
        HHSM_AEAD_RETURN(HHSM_OK);
    }
    case HHSM_MECH_MAGMA_MGM:
    case HHSM_MECH_KUZNYECHIK_MGM:
    {
        hgost_block_context_t gost;
        hgost_cipher_t cipher=(ctx->mechanism==HHSM_MECH_MAGMA_MGM)?HGOST_CIPHER_MAGMA:HGOST_CIPHER_KUZNYECHIK;
        if(ctx->key_length!=32U) HHSM_AEAD_RETURN(HHSM_ERR_INVALID_ARGUMENT);
        memset(&gost,0,sizeof(gost));
        if(!hgost_block_set_key(&gost,cipher,ctx->key)) { hsecure_zero(&gost,sizeof(gost)); HHSM_AEAD_RETURN(HHSM_ERR_INVALID_ARGUMENT); }
        if(encrypt)
        {
            ok=hgost_mgm_encrypt(&gost,nonce,nonce_length,aad,aad_length,input,input_length,output,tag);
            hsecure_zero(&gost,sizeof(gost));
            if(!ok) HHSM_AEAD_RETURN(HHSM_ERR_INTERNAL);
            HHSM_AEAD_RETURN(hhsm_aead_finalize_output(ctx,output,capacity,outlen,output,input_length,tag,16U,false));
        }
        ok=hgost_mgm_decrypt(&gost,nonce,nonce_length,aad,aad_length,input,input_length,ctx->params.tag,output);
        hsecure_zero(&gost,sizeof(gost));
        if(!ok) HHSM_AEAD_RETURN(HHSM_ERR_AUTHENTICATION);
        *outlen=input_length;
        HHSM_AEAD_RETURN(HHSM_OK);
    }
    default:
        break;
    }
    HHSM_AEAD_RETURN(HHSM_ERR_NOT_SUPPORTED);
}

#undef HHSM_AEAD_RETURN

static hhsm_error_t hhsm_cipher_final(hhsm_mech_context_t *ctx,uint8_t *output,size_t capacity,size_t *outlen)
{
    hhsm_mech_cipher_state_t *st=&ctx->state.cipher;
    *outlen=0U;
    if(hhsm_mech_cipher_is_aead(ctx->mechanism))
    {
        return hhsm_cipher_final_aead(ctx,output,capacity,outlen);
    }
    if(!hhsm_mech_cipher_is_oneshot_only(ctx->mechanism))
    {
        hhsm_cipher_mode_t mode=hhsm_cipher_mode_from_mechanism(ctx->mechanism);
        if((mode==HHSM_CIPHER_ECB)||(mode==HHSM_CIPHER_CBC))
        {
            if(st->block_used!=0U) return HHSM_ERR_INVALID_ARGUMENT;
        }
        return HHSM_OK;
    }
    if(ctx->mechanism==HHSM_MECH_AES_XTS||ctx->mechanism==HHSM_MECH_SM4_XTS)
    {
        const uint8_t *tweak=NULL; size_t tweak_len=0U;
        if(!hhsm_mech_get_nonce(&ctx->params,&tweak,&tweak_len)||(tweak_len!=16U)) return HHSM_ERR_INVALID_ARGUMENT;
        if((ctx->input_length==0U)||((ctx->input_length%16U)!=0U)) return HHSM_ERR_INVALID_ARGUMENT;
        if((output==NULL)||(capacity<ctx->input_length)) return HHSM_ERR_BUFFER_TOO_SMALL;
        if(ctx->mechanism==HHSM_MECH_AES_XTS)
        {
            haes_xts_context_t xts;
            if((ctx->key_length!=32U)&&(ctx->key_length!=64U)) return HHSM_ERR_INVALID_ARGUMENT;
            if(haes_xts_set_key(&xts,ctx->key,(int)(ctx->key_length*4U))!=0) return HHSM_ERR_INVALID_ARGUMENT;
            int r=st->encrypt?haes_xts_encrypt_ex(ctx->input,output,ctx->input_length,&xts,tweak)
                            :haes_xts_decrypt_ex(ctx->input,output,ctx->input_length,&xts,tweak);
            hsecure_zero(&xts,sizeof(xts));
            if(r!=0) return HHSM_ERR_INTERNAL;
        }
        else
        {
            hsm4_xts_context_t xts;
            if(ctx->key_length!=32U) return HHSM_ERR_INVALID_ARGUMENT;
            if(hsm4_xts_set_key(&xts,ctx->key)!=0) return HHSM_ERR_INVALID_ARGUMENT;
            int r=st->encrypt?hsm4_xts_encrypt(ctx->input,output,ctx->input_length,&xts,tweak)
                            :hsm4_xts_decrypt(ctx->input,output,ctx->input_length,&xts,tweak);
            hsecure_zero(&xts,sizeof(xts));
            if(r!=0) return HHSM_ERR_INTERNAL;
        }
        *outlen=ctx->input_length;
        return HHSM_OK;
    }
    if(ctx->mechanism==HHSM_MECH_AES_CTS)
    {
        const uint8_t *iv=NULL; size_t iv_len=0U;
        if(!hhsm_mech_get_nonce(&ctx->params,&iv,&iv_len)||(iv_len!=16U)) return HHSM_ERR_INVALID_ARGUMENT;
        if(ctx->input_length<16U) return HHSM_ERR_INVALID_ARGUMENT;
        if((output==NULL)||(capacity<ctx->input_length)) return HHSM_ERR_BUFFER_TOO_SMALL;
        haes_key_t key;
        memset(&key,0,sizeof(key));
        int key_result=st->encrypt?haes_set_encrypt_key(ctx->key,(int)(ctx->key_length*8U),&key)
                                   :haes_set_decrypt_key(ctx->key,(int)(ctx->key_length*8U),&key);
        if(key_result!=0)
        {
            hsecure_zero(&key,sizeof(key));
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        haes_cts_mode_t mode=(ctx->params.mode>=HAES_CTS_CS1&&ctx->params.mode<=HAES_CTS_CS3)?(haes_cts_mode_t)ctx->params.mode:HAES_CTS_CS1;
        int r=st->encrypt?haes_cbc_cts_encrypt(ctx->input,output,ctx->input_length,&key,iv,mode)
                        :haes_cbc_cts_decrypt(ctx->input,output,ctx->input_length,&key,iv,mode);
        hsecure_zero(&key,sizeof(key));
        if(r!=0) return HHSM_ERR_INTERNAL;
        *outlen=ctx->input_length;
        return HHSM_OK;
    }
    if(ctx->mechanism==HHSM_MECH_AES_KEY_WRAP||ctx->mechanism==HHSM_MECH_AES_KEY_WRAP_PAD)
    {
        if((ctx->key_length!=16U)&&(ctx->key_length!=24U)&&(ctx->key_length!=32U)) return HHSM_ERR_INVALID_ARGUMENT;
        if(st->encrypt)
        {
            size_t olen=0U;
            size_t needed=(ctx->mechanism==HHSM_MECH_AES_KEY_WRAP_PAD)
                ?(8U+((ctx->input_length+7U)/8U)*8U):(ctx->input_length+8U);
            if(capacity<needed)
            {
                return HHSM_ERR_BUFFER_TOO_SMALL;
            }
            int r=(ctx->mechanism==HHSM_MECH_AES_KEY_WRAP_PAD)
                ?haes_wrap_pad_key(ctx->key,(int)(ctx->key_length*8U),ctx->input,ctx->input_length,output,&olen)
                :haes_wrap_key(ctx->key,(int)(ctx->key_length*8U),ctx->input,ctx->input_length,output,&olen);
            if(r!=0) return HHSM_ERR_INVALID_ARGUMENT;
            *outlen=olen;
            return HHSM_OK;
        }
        if(ctx->input_length>HHSM_SOFT_MAX_OBJECT_BYTES) return HHSM_ERR_INVALID_ARGUMENT;
        uint8_t *temp=(uint8_t *)hhsm_mech_alloc(&ctx->services,HHSM_SOFT_MAX_OBJECT_BYTES);
        if(temp==NULL) return HHSM_ERR_NO_MEMORY;
        memset(temp,0,HHSM_SOFT_MAX_OBJECT_BYTES);
        size_t olen=HHSM_SOFT_MAX_OBJECT_BYTES;
        int r=(ctx->mechanism==HHSM_MECH_AES_KEY_WRAP_PAD)
            ?haes_unwrap_pad_key(ctx->key,(int)(ctx->key_length*8U),ctx->input,ctx->input_length,temp,&olen)
            :haes_unwrap_key(ctx->key,(int)(ctx->key_length*8U),ctx->input,ctx->input_length,temp,&olen);
        if(r!=0)
        {
            hhsm_mech_free(&ctx->services,temp,HHSM_SOFT_MAX_OBJECT_BYTES);
            return HHSM_ERR_AUTHENTICATION;
        }
        if((output==NULL)||(capacity<olen))
        {
            hhsm_mech_free(&ctx->services,temp,HHSM_SOFT_MAX_OBJECT_BYTES);
            return HHSM_ERR_BUFFER_TOO_SMALL;
        }
        memcpy(output,temp,olen);
        hhsm_mech_free(&ctx->services,temp,HHSM_SOFT_MAX_OBJECT_BYTES);
        *outlen=olen;
        return HHSM_OK;
    }
    if(ctx->mechanism==HHSM_MECH_DES3_KEY_WRAP)
    {
        hdes3_wrap_context_t wrap;
        if(ctx->key_length!=24U) return HHSM_ERR_INVALID_ARGUMENT;
        if(hdes3_wrap_set_key(&wrap,ctx->key)!=0) return HHSM_ERR_INVALID_ARGUMENT;
        size_t olen=0U;
        int r;
        if(st->encrypt)
        {
            const uint8_t *iv=NULL; size_t iv_len=0U;
            if(hhsm_mech_get_nonce(&ctx->params,&iv,&iv_len)&&(iv_len==8U))
            {
                r=hdes3_wrap_encrypt(&wrap,iv,ctx->input,ctx->input_length,output,capacity,&olen);
            }
            else
            {
                r=hdes3_wrap_encrypt_rand(&wrap,ctx->input,ctx->input_length,output,capacity,&olen);
            }
        }
        else
        {
            r=hdes3_wrap_decrypt(&wrap,ctx->input,ctx->input_length,output,capacity,&olen);
        }
        hsecure_zero(&wrap,sizeof(wrap));
        if(r!=0) return st->encrypt?HHSM_ERR_INVALID_ARGUMENT:HHSM_ERR_AUTHENTICATION;
        *outlen=olen;
        return HHSM_OK;
    }
    if(ctx->mechanism==HHSM_MECH_RC4_HMAC_MD5)
    {
        if(ctx->key_length==0U||ctx->key_length>256U) return HHSM_ERR_INVALID_ARGUMENT;
        if(ctx->params.secret==NULL||ctx->params.secret_length==0U) return HHSM_ERR_INVALID_ARGUMENT;
        hrc4_hmac_md5_context_t hm;
        if(hrc4_hmac_md5_set_key(&hm,ctx->key,ctx->key_length,ctx->params.secret,ctx->params.secret_length)!=0)
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        size_t olen=0U;
        int r=st->encrypt
              ?hrc4_hmac_md5_encrypt(&hm,ctx->input,ctx->input_length,output,capacity,&olen)
              :hrc4_hmac_md5_decrypt(&hm,ctx->input,ctx->input_length,output,capacity,&olen);
        hsecure_zero(&hm,sizeof(hm));
        if(r!=0) return HHSM_ERR_INVALID_ARGUMENT;
        *outlen=olen;
        return HHSM_OK;
    }
    return HHSM_ERR_NOT_SUPPORTED;
}

/* ------------------------------------------------------------------------- */
/* KDF                                                                        */
/* ------------------------------------------------------------------------- */

static const uint8_t *hhsm_kdf_password(const hhsm_mech_context_t *ctx,size_t *length)
{
    if(ctx->key_length>0U)
    {
        *length=ctx->key_length;
        return ctx->key;
    }
    *length=ctx->input_length;
    return ctx->input;
}

static hhsm_error_t hhsm_kdf_run(hhsm_mech_context_t *ctx,uint8_t *output,size_t capacity,size_t *outlen)
{
    size_t length=ctx->output_length;
    if((length==0U)||(length>HHSM_MECHANISM_MAX_OUTPUT_LENGTH)) return HHSM_ERR_INVALID_ARGUMENT;
    if((output==NULL)||(capacity<length)) return HHSM_ERR_BUFFER_TOO_SMALL;
    hhsm_hash_algorithm_t hash=(ctx->params.hash!=HHSM_HASH_NONE)?ctx->params.hash:HHSM_HASH_SHA256;
    hhkdf_hash_t kdf_hash=HHKDF_HASH_SHA256;
    hhsm_error_t herr=hhsm_mech_map_hash(hash,&kdf_hash);
    size_t secret_length=0U;
    const uint8_t *secret=hhsm_kdf_password(ctx,&secret_length);
    int ret=-1;
    switch(ctx->mechanism)
    {
    case HHSM_MECH_HKDF:
        if(herr!=HHSM_OK) return herr;
        if((ctx->params.salt_length>0U)&&(ctx->params.salt==NULL)) return HHSM_ERR_INVALID_ARGUMENT;
        ret=hhkdf(kdf_hash,ctx->params.salt,ctx->params.salt_length,secret,secret_length,
                  ctx->params.info,ctx->params.info_length,output,length);
        break;
    case HHSM_MECH_PBKDF2:
    {
        hpbkdf2_hash_t pbhash=HPBKDF2_HASH_SHA256;
        switch(hash)
        {
        case HHSM_HASH_SHA1: pbhash=HPBKDF2_HASH_SHA1; break;
        case HHSM_HASH_SHA224: pbhash=HPBKDF2_HASH_SHA224; break;
        case HHSM_HASH_SHA256: pbhash=HPBKDF2_HASH_SHA256; break;
        case HHSM_HASH_SHA384: pbhash=HPBKDF2_HASH_SHA384; break;
        case HHSM_HASH_SHA512: pbhash=HPBKDF2_HASH_SHA512; break;
        case HHSM_HASH_SHA3_224: pbhash=HPBKDF2_HASH_SHA3_224; break;
        case HHSM_HASH_SHA3_256: pbhash=HPBKDF2_HASH_SHA3_256; break;
        case HHSM_HASH_SHA3_384: pbhash=HPBKDF2_HASH_SHA3_384; break;
        case HHSM_HASH_SHA3_512: pbhash=HPBKDF2_HASH_SHA3_512; break;
        default: return HHSM_ERR_INVALID_ARGUMENT;
        }
        if(ctx->params.iterations==0U) return HHSM_ERR_INVALID_ARGUMENT;
        ret=hpbkdf2(pbhash,secret,secret_length,ctx->params.salt,ctx->params.salt_length,
                    ctx->params.iterations,output,length);
        break;
    }
    case HHSM_MECH_PBKDF1:
    {
        hpbkdf1_hash_t p1=HPBKDF1_HASH_SHA1;
        if(hash==HHSM_HASH_MD5) p1=HPBKDF1_HASH_MD5;
        else if(hash==HHSM_HASH_SHA1) p1=HPBKDF1_HASH_SHA1;
        else return HHSM_ERR_INVALID_ARGUMENT;
        if(ctx->params.iterations==0U) return HHSM_ERR_INVALID_ARGUMENT;
        ret=hpbkdf1(p1,secret,secret_length,ctx->params.salt,ctx->params.salt_length,
                    ctx->params.iterations,output,length);
        break;
    }
    case HHSM_MECH_SCRYPT:
        if((ctx->params.n==0U)||(ctx->params.r==0U)||(ctx->params.p==0U)) return HHSM_ERR_INVALID_ARGUMENT;
        ret=hscrypt(secret,secret_length,ctx->params.salt,ctx->params.salt_length,
                    ctx->params.n,ctx->params.r,ctx->params.p,output,length);
        break;
    case HHSM_MECH_ARGON2_D:
    case HHSM_MECH_ARGON2_I:
    case HHSM_MECH_ARGON2_ID:
    {
        hargon2_type_t type=HARGON2_TYPE_ID;
        if(ctx->mechanism==HHSM_MECH_ARGON2_D) type=HARGON2_TYPE_D;
        else if(ctx->mechanism==HHSM_MECH_ARGON2_I) type=HARGON2_TYPE_I;
        uint32_t memory=(ctx->params.memory_cost!=0U)?ctx->params.memory_cost:4096U;
        uint32_t iterations=(ctx->params.iterations!=0U)?ctx->params.iterations:2U;
        uint32_t parallelism=(ctx->params.parallelism!=0U)?ctx->params.parallelism:1U;
        ret=hargon2(type,secret,secret_length,ctx->params.salt,ctx->params.salt_length,
                    ctx->params.secret,ctx->params.secret_length,ctx->params.ad,ctx->params.ad_length,
                    memory,iterations,parallelism,output,length);
        break;
    }
    case HHSM_MECH_SSHKDF:
        if(herr!=HHSM_OK) return herr;
        ret=hsshkdf(kdf_hash,(hsshkdf_type_t)ctx->params.variant,secret,secret_length,
                    ctx->params.info,ctx->params.info_length,ctx->params.context,ctx->params.context_length,
                    output,length);
        break;
    case HHSM_MECH_IKEV2KDF:
        if(herr!=HHSM_OK) return herr;
        ret=hikev2kdf(kdf_hash,(hikev2kdf_mode_t)ctx->params.mode,ctx->params.nonce,ctx->params.nonce_length,
                      ctx->params.nonce2,ctx->params.nonce2_length,ctx->params.secret,ctx->params.secret_length,
                      secret,secret_length,ctx->params.spii,ctx->params.spii_length,
                      ctx->params.spir,ctx->params.spir_length,output,length);
        break;
    case HHSM_MECH_KRB5KDF:
        ret=hkrb5kdf((hkrb5kdf_cipher_t)ctx->params.mode,secret,secret_length,
                     ctx->params.label,ctx->params.label_length,output,length);
        break;
    case HHSM_MECH_SNMPKDF:
        if(herr!=HHSM_OK) return herr;
        ret=hsnmpkdf(kdf_hash,ctx->params.id,ctx->params.id_length,secret,secret_length,output,length);
        break;
    case HHSM_MECH_SRTPKDF:
        ret=hsrtpkdf((hsrtpkdf_cipher_t)ctx->params.mode,ctx->params.label_value,ctx->params.kdr,
                     secret,secret_length,ctx->params.salt,ctx->params.salt_length,
                     ctx->params.info,ctx->params.info_length,output,length);
        break;
    case HHSM_MECH_PVKKDF:
    {
        hpvkkdf_hash_t pvk=HPVKKDF_HASH_SHA1;
        if(hash==HHSM_HASH_MD4) pvk=HPVKKDF_HASH_MD4;
        else if(hash==HHSM_HASH_MD5) pvk=HPVKKDF_HASH_MD5;
        else if(hash==HHSM_HASH_SHA1) pvk=HPVKKDF_HASH_SHA1;
        else return HHSM_ERR_INVALID_ARGUMENT;
        ret=hpvkkdf(pvk,secret,secret_length,ctx->params.salt,ctx->params.salt_length,output,length);
        break;
    }
    case HHSM_MECH_HMACDRBG_KDF:
        if(herr!=HHSM_OK) return herr;
        ret=hhmacdrbg_kdf(kdf_hash,secret,secret_length,ctx->params.nonce,ctx->params.nonce_length,
                          ctx->params.info,ctx->params.info_length,output,length);
        break;
    case HHSM_MECH_KBKDF:
        if(herr!=HHSM_OK) return herr;
        ret=hkbkdf(kdf_hash,(hkbkdf_mode_t)ctx->params.mode,secret,secret_length,
                   ctx->params.label,ctx->params.label_length,ctx->params.info,ctx->params.info_length,
                   ctx->params.iv,ctx->params.iv_length,ctx->params.raw_value,
                   (ctx->params.include_length&1U)!=0U,(ctx->params.include_length&2U)!=0U,output,length);
        break;
    case HHSM_MECH_SSKDF:
        if(herr!=HHSM_OK) return herr;
        ret=hsskdf(kdf_hash,(hsskdf_mode_t)ctx->params.mode,ctx->params.salt,ctx->params.salt_length,
                   secret,secret_length,ctx->params.info,ctx->params.info_length,output,length);
        break;
    case HHSM_MECH_X963KDF:
        if(herr!=HHSM_OK) return herr;
        ret=hx963kdf(kdf_hash,secret,secret_length,ctx->params.info,ctx->params.info_length,output,length);
        break;
    case HHSM_MECH_X942KDF:
        if(herr!=HHSM_OK) return herr;
        ret=hx942kdf(kdf_hash,(hx942kdf_key_algorithm_t)ctx->params.mode,secret,secret_length,
                     ctx->params.info,ctx->params.info_length,ctx->params.info2,ctx->params.info2_length,
                     ctx->params.info3,ctx->params.info3_length,ctx->params.secret,ctx->params.secret_length,
                     ctx->params.include_length!=0U,output,length);
        break;
    case HHSM_MECH_TLS_PRF:
    {
        if(ctx->params.mode==0U)
        {
            char label_buffer[256];
            size_t label_length=ctx->params.label_length;
            if(label_length>=sizeof(label_buffer)) return HHSM_ERR_INVALID_ARGUMENT;
            if(label_length>0U)
            {
                if(ctx->params.label==NULL) return HHSM_ERR_INVALID_ARGUMENT;
                memcpy(label_buffer,ctx->params.label,label_length);
            }
            label_buffer[label_length]='\0';
            ret=hprf_tls1_prf(secret,secret_length,label_buffer,ctx->params.info,ctx->params.info_length,
                              ctx->params.info2,ctx->params.info2_length,output,length);
            hsecure_zero(label_buffer,sizeof(label_buffer));
        }
        else if(ctx->params.mode==1U)
        {
            hprf_hash_t ph=(hash==HHSM_HASH_SHA384)?HPRF_HASH_SHA384:HPRF_HASH_SHA256;
            char label_buffer[256];
            size_t label_length=ctx->params.label_length;
            if(label_length>=sizeof(label_buffer)) return HHSM_ERR_INVALID_ARGUMENT;
            if(label_length>0U)
            {
                if(ctx->params.label==NULL) return HHSM_ERR_INVALID_ARGUMENT;
                memcpy(label_buffer,ctx->params.label,label_length);
            }
            label_buffer[label_length]='\0';
            ret=hprf_tls12_prf(ph,secret,secret_length,label_buffer,ctx->params.info,ctx->params.info_length,
                               ctx->params.info2,ctx->params.info2_length,output,length);
            hsecure_zero(label_buffer,sizeof(label_buffer));
        }
        else if(ctx->params.mode==2U)
        {
            hprf_hash_t ph=(hash==HHSM_HASH_SHA384)?HPRF_HASH_SHA384:HPRF_HASH_SHA256;
            ret=hprf_tls13_extract(ph,ctx->params.salt,ctx->params.salt_length,secret,secret_length,output,length);
        }
        else if(ctx->params.mode==3U)
        {
            hprf_hash_t ph=(hash==HHSM_HASH_SHA384)?HPRF_HASH_SHA384:HPRF_HASH_SHA256;
            ret=hprf_tls13_expand_label_ex(ph,secret,secret_length,ctx->params.label,ctx->params.label_length,
                                           ctx->params.info,ctx->params.info_length,output,length);
        }
        else
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        break;
    }
    default:
        return HHSM_ERR_NOT_SUPPORTED;
    }
    if(ret!=0)
    {
        if((output!=NULL)&&(capacity>0U)) hsecure_zero(output,capacity);
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    *outlen=length;
    return HHSM_OK;
}

/* ------------------------------------------------------------------------- */
/* RNG与DRBG                                                                  */
/* ------------------------------------------------------------------------- */

static hhsm_error_t hhsm_rng_final(hhsm_mech_context_t *ctx,uint8_t *output,size_t capacity,size_t *outlen)
{
    size_t length=ctx->output_length;
    if((length==0U)||(length>HHSM_MECHANISM_MAX_OUTPUT_LENGTH)) return HHSM_ERR_INVALID_ARGUMENT;
    if((output==NULL)||(capacity<length)) return HHSM_ERR_BUFFER_TOO_SMALL;
    if(ctx->mechanism==HHSM_MECH_RANDOM)
    {
        if(hgetrandom(output,length,0)!=(hgetrandom_ssize_t)length)
        {
            hsecure_zero(output,capacity);
            return HHSM_ERR_INTERNAL;
        }
        *outlen=length;
        return HHSM_OK;
    }
    hhsm_hash_algorithm_t hash=(ctx->params.hash!=HHSM_HASH_NONE)?ctx->params.hash:HHSM_HASH_SHA256;
    hhkdf_hash_t kdf_hash=HHKDF_HASH_SHA256;
    hhsm_error_t herr=hhsm_mech_map_hash(hash,&kdf_hash);
    if(herr!=HHSM_OK) return herr;
    uint8_t entropy_buffer[64];
    const uint8_t *entropy=ctx->params.secret;
    size_t entropy_length=ctx->params.secret_length;
    if((entropy==NULL)||(entropy_length==0U))
    {
        if(hgetrandom(entropy_buffer,sizeof(entropy_buffer),0)!=(hgetrandom_ssize_t)sizeof(entropy_buffer))
        {
            hsecure_zero(entropy_buffer,sizeof(entropy_buffer));
            return HHSM_ERR_INTERNAL;
        }
        entropy=entropy_buffer;
        entropy_length=sizeof(entropy_buffer);
    }
    hhsm_mech_drbg_ctx_t drbg;
    memset(&drbg,0,sizeof(drbg));
    int ret=-1;
    if(ctx->mechanism==HHSM_MECH_DRBG_CTR)
    {
        int key_bits=(ctx->params.key_bits!=0U)?(int)ctx->params.key_bits:256;
        if((key_bits!=128)&&(key_bits!=192)&&(key_bits!=256)) key_bits=256;
        ret=hctr_drbg_instantiate(&drbg.ctr,key_bits,true,entropy,entropy_length,
                                  ctx->params.nonce,ctx->params.nonce_length,ctx->params.info,ctx->params.info_length);
        if(ret==0) ret=hctr_drbg_generate(&drbg.ctr,output,length,NULL,0);
        hctr_drbg_cleanup(&drbg.ctr);
    }
    else if(ctx->mechanism==HHSM_MECH_DRBG_HASH)
    {
        ret=hhash_drbg_instantiate(&drbg.hash,kdf_hash,entropy,entropy_length,
                                   ctx->params.nonce,ctx->params.nonce_length,ctx->params.info,ctx->params.info_length);
        if(ret==0) ret=hhash_drbg_generate(&drbg.hash,output,length,NULL,0);
        hhash_drbg_cleanup(&drbg.hash);
    }
    else
    {
        ret=hhmac_drbg_instantiate(&drbg.hmac,kdf_hash,entropy,entropy_length,
                                   ctx->params.nonce,ctx->params.nonce_length,ctx->params.info,ctx->params.info_length);
        if(ret==0) ret=hhmac_drbg_generate(&drbg.hmac,output,length,NULL,0);
        hhmac_drbg_cleanup(&drbg.hmac);
    }
    hsecure_zero(entropy_buffer,sizeof(entropy_buffer));
    hsecure_zero(&drbg,sizeof(drbg));
    if(ret!=0)
    {
        if(output!=NULL) hsecure_zero(output,capacity);
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    *outlen=length;
    return HHSM_OK;
}

/* ------------------------------------------------------------------------- */
/* 引擎入口                                                                   */
/* ------------------------------------------------------------------------- */

bool hhsm_mech_sym_handles(hhsm_mechanism_t mechanism)
{
    if(hhsm_mech_is_digest(mechanism)) return true;
    if(hhsm_mech_is_mac(mechanism)) return true;
    if(hhsm_mech_is_cipher(mechanism)) return true;
    if(mechanism==HHSM_MECH_RANDOM||mechanism==HHSM_MECH_DRBG_CTR||
            mechanism==HHSM_MECH_DRBG_HASH||mechanism==HHSM_MECH_DRBG_HMAC) return true;
    switch(mechanism)
    {
    case HHSM_MECH_HKDF: case HHSM_MECH_PBKDF2: case HHSM_MECH_PBKDF1:
    case HHSM_MECH_SCRYPT: case HHSM_MECH_ARGON2_D: case HHSM_MECH_ARGON2_I:
    case HHSM_MECH_ARGON2_ID: case HHSM_MECH_SSHKDF: case HHSM_MECH_IKEV2KDF:
    case HHSM_MECH_KRB5KDF: case HHSM_MECH_SNMPKDF: case HHSM_MECH_SRTPKDF:
    case HHSM_MECH_PVKKDF: case HHSM_MECH_HMACDRBG_KDF: case HHSM_MECH_KBKDF:
    case HHSM_MECH_SSKDF: case HHSM_MECH_X963KDF: case HHSM_MECH_X942KDF:
    case HHSM_MECH_TLS_PRF:
        return true;
    default:
        return false;
    }
}

hhsm_error_t hhsm_mech_sym_init(hhsm_mech_context_t *ctx)
{
    if(hhsm_mech_is_digest(ctx->mechanism))
    {
        hhsm_hash_algorithm_t alg=hhsm_hash_from_digest_mechanism(ctx->mechanism);
        size_t requested=ctx->params.output_length;
        if((ctx->params.mechanism==HHSM_MECH_CSHAKE128)||(ctx->params.mechanism==HHSM_MECH_CSHAKE256)||
                (ctx->params.mechanism==HHSM_MECH_KT128)||(ctx->params.mechanism==HHSM_MECH_KT256))
        {
            /* custom长度已在参数校验检查 */
        }
        if(hhsm_hash_starts(&ctx->state.hash,alg,requested,ctx->params.custom,ctx->params.custom_length,ctx->params.domain)!=0)
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        ctx->output_length=ctx->state.hash.output_length;
        return HHSM_OK;
    }
    if(hhsm_mech_is_mac(ctx->mechanism))
    {
        return hhsm_mac_init(ctx);
    }
    if(hhsm_mech_is_cipher(ctx->mechanism))
    {
        return hhsm_cipher_init(ctx);
    }
    if(ctx->mechanism==HHSM_MECH_RANDOM||ctx->mechanism==HHSM_MECH_DRBG_CTR||
            ctx->mechanism==HHSM_MECH_DRBG_HASH||ctx->mechanism==HHSM_MECH_DRBG_HMAC)
    {
        if((ctx->params.output_length==0U)||(ctx->params.output_length>HHSM_MECHANISM_MAX_OUTPUT_LENGTH))
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        ctx->output_length=ctx->params.output_length;
        return HHSM_OK;
    }
    /* KDF */
    if(hhsm_mech_sym_handles(ctx->mechanism)) return HHSM_OK;
    return HHSM_ERR_NOT_SUPPORTED;
}

hhsm_error_t hhsm_mech_sym_update(hhsm_mech_context_t *ctx,const uint8_t *input,size_t input_length,
        uint8_t *output,size_t output_capacity,size_t *outlen)
{
    *outlen=0U;
    if(hhsm_mech_is_digest(ctx->mechanism))
    {
        if(input_length>HHSM_MECHANISM_MAX_INPUT_LENGTH-ctx->input_length) return HHSM_ERR_INVALID_ARGUMENT;
        if(hhsm_hash_update(&ctx->state.hash,input,input_length)!=0) return HHSM_ERR_INVALID_ARGUMENT;
        ctx->input_length+=input_length;
        return HHSM_OK;
    }
    if(hhsm_mech_is_mac(ctx->mechanism))
    {
        hhsm_mech_mac_state_t *st=&ctx->state.mac;
        if(hhsm_mech_is_oneshot_mac(ctx->mechanism))
        {
            if((ctx->input_length>HHSM_MECHANISM_MAX_INPUT_LENGTH) ||
                    (input_length>(HHSM_MECHANISM_MAX_INPUT_LENGTH-ctx->input_length)))
            {
                return HHSM_ERR_INVALID_ARGUMENT;
            }
            if(!hhsm_mech_buffer_append(ctx,input,input_length,HHSM_MECHANISM_MAX_INPUT_LENGTH))
            {
                return HHSM_ERR_NO_MEMORY;
            }
            return HHSM_OK;
        }
        if(input_length>HHSM_MECHANISM_MAX_INPUT_LENGTH-ctx->input_length) return HHSM_ERR_INVALID_ARGUMENT;
        int r=0;
        if(st->use_hmac)
        {
            r=hhsm_hmac_update(st,hhsm_hash_from_hmac_mechanism(ctx->mechanism),input,input_length);
        }
        else if(st->use_cmac)
        {
            r=hcmac_update(&st->cmac,input,input_length);
        }
        else if(st->use_cmac_des3)
        {
            r=hcmac_des3_update(&st->cmac_des3,input,input_length);
        }
        else if(st->use_gmac)
        {
            r=hgmac_update(&st->gmac,input,input_length);
        }
        else if(st->use_kmac128)
        {
            r=hkmac128_update(&st->kmac,input,input_length);
        }
        else if(st->use_kmac256)
        {
            r=hkmac256_update(&st->kmac,input,input_length);
        }
        else if(st->use_poly1305)
        {
            r=hpoly1305_update(&st->poly1305,input,input_length);
        }
        else if(st->use_siphash)
        {
            r=hsiphash_update(&st->siphash,input,input_length);
        }
        else if(st->use_siphash13)
        {
            r=hsiphash13_update(&st->siphash,input,input_length);
        }
        else
        {
            return HHSM_ERR_NOT_SUPPORTED;
        }
        if(r!=0) return HHSM_ERR_INVALID_ARGUMENT;
        ctx->input_length+=input_length;
        return HHSM_OK;
    }
    if(hhsm_mech_is_cipher(ctx->mechanism))
    {
        return hhsm_cipher_update(ctx,input,input_length,output,output_capacity,outlen);
    }
    if(ctx->mechanism==HHSM_MECH_RANDOM||ctx->mechanism==HHSM_MECH_DRBG_CTR||
            ctx->mechanism==HHSM_MECH_DRBG_HASH||ctx->mechanism==HHSM_MECH_DRBG_HMAC)
    {
        if(input_length>0U) return HHSM_ERR_INVALID_ARGUMENT;
        return HHSM_OK;
    }
    if(hhsm_mech_sym_handles(ctx->mechanism))
    {
        if(!hhsm_mech_buffer_append(ctx,input,input_length,HHSM_MECHANISM_MAX_INPUT_LENGTH))
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        return HHSM_OK;
    }
    return HHSM_ERR_NOT_SUPPORTED;
}

static hhsm_error_t hhsm_mac_finalize(hhsm_mech_context_t *ctx,uint8_t *output,size_t capacity,size_t *outlen)
{
    hhsm_mech_mac_state_t *st=&ctx->state.mac;
    uint8_t mac[64];
    memset(mac,0,sizeof(mac));
    size_t mac_length=st->output_length;
    int r=0;
    if(st->use_hmac)
    {
        r=hhsm_hmac_finish(st,hhsm_hash_from_hmac_mechanism(ctx->mechanism),mac,sizeof(mac),&mac_length);
    }
    else if(st->use_cmac)
    {
        r=hcmac_finish(&st->cmac,mac);
        mac_length=16U;
    }
    else if(st->use_cmac_des3)
    {
        r=hcmac_des3_finish(&st->cmac_des3,mac);
        mac_length=8U;
    }
    else if(st->use_gmac)
    {
        hgmac_tag_t gtag;
        r=hgmac_finish(&st->gmac,gtag);
        if(r==0) memcpy(mac,gtag,sizeof(gtag));
        mac_length=16U;
        hsecure_zero(gtag,sizeof(gtag));
    }
    else if(st->use_kmac128)
    {
        r=hkmac128_finish(&st->kmac,mac,mac_length);
    }
    else if(st->use_kmac256)
    {
        r=hkmac256_finish(&st->kmac,mac,mac_length);
    }
    else if(st->use_poly1305)
    {
        hpoly1305_mac_t ptag;
        r=hpoly1305_finish(&st->poly1305,ptag);
        if(r==0) memcpy(mac,ptag,sizeof(ptag));
        mac_length=16U;
        hsecure_zero(ptag,sizeof(ptag));
    }
    else if(st->use_siphash)
    {
        r=hsiphash_finish(&st->siphash,mac);
        mac_length=8U;
    }
    else if(st->use_siphash13)
    {
        r=hsiphash13_finish(&st->siphash,mac);
        mac_length=8U;
    }
    else if(ctx->mechanism==HHSM_MECH_UMAC)
    {
        const uint8_t *nonce=NULL; size_t nonce_length=0U;
        if(!hhsm_mech_get_nonce(&ctx->params,&nonce,&nonce_length))
        {
            hsecure_zero(mac,sizeof(mac));
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        humac_context_t uctx;
        if(humac_set_key(&uctx,ctx->key,ctx->key_length)!=0)
        {
            hsecure_zero(mac,sizeof(mac));
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        r=humac_generate(&uctx,nonce,nonce_length,ctx->input,ctx->input_length,mac,mac_length);
        hsecure_zero(&uctx,sizeof(uctx));
    }
    else if(ctx->mechanism==HHSM_MECH_OMAC_GOST)
    {
        r=hgost_omac(HGOST_CIPHER_KUZNYECHIK,ctx->key,ctx->input,ctx->input_length,mac)?0:-1;
        mac_length=8U;
    }
    else if(ctx->mechanism==HHSM_MECH_IMIT_GOST28147)
    {
        const uint8_t *iv=NULL; size_t iv_length=0U;
        if(!hhsm_mech_get_nonce(&ctx->params,&iv,&iv_length)||iv_length!=8U)
        {
            hsecure_zero(mac,sizeof(mac));
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        hgost28147_imit_context_t imit;
        r=0;
        if(!hgost28147_imit_init(&imit,ctx->key,iv)) r=-1;
        if(r==0 && ctx->input_length>0U && !hgost28147_imit_update(&imit,ctx->input,ctx->input_length)) r=-1;
        if(r==0 && !hgost28147_imit_final(&imit,mac)) r=-1;
        mac_length=4U;
        hsecure_zero(&imit,sizeof(imit));
    }
    else
    {
        hsecure_zero(mac,sizeof(mac));
        return HHSM_ERR_NOT_SUPPORTED;
    }
    if(r!=0)
    {
        hsecure_zero(mac,sizeof(mac));
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if(ctx->kind==HHSM_OPERATION_KIND_VERIFY)
    {
        if((ctx->params.tag==NULL)||(ctx->params.tag_length!=mac_length))
        {
            hsecure_zero(mac,sizeof(mac));
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        bool match=hhsm_constant_time_equal(mac,ctx->params.tag,mac_length);
        hsecure_zero(mac,sizeof(mac));
        if(!match) return HHSM_ERR_AUTHENTICATION;
        *outlen=0U;
        return HHSM_OK;
    }
    if((output==NULL)||(capacity<mac_length))
    {
        hsecure_zero(mac,sizeof(mac));
        return HHSM_ERR_BUFFER_TOO_SMALL;
    }
    memcpy(output,mac,mac_length);
    hsecure_zero(mac,sizeof(mac));
    *outlen=mac_length;
    return HHSM_OK;
}

hhsm_error_t hhsm_mech_sym_final(hhsm_mech_context_t *ctx,uint8_t *output,size_t output_capacity,size_t *outlen)
{
    *outlen=0U;
    if(hhsm_mech_is_digest(ctx->mechanism))
    {
        if(hhsm_hash_finish(&ctx->state.hash,output,output_capacity,outlen)!=0)
        {
            return (output_capacity<ctx->output_length)?HHSM_ERR_BUFFER_TOO_SMALL:HHSM_ERR_INVALID_ARGUMENT;
        }
        return HHSM_OK;
    }
    if(hhsm_mech_is_mac(ctx->mechanism))
    {
        return hhsm_mac_finalize(ctx,output,output_capacity,outlen);
    }
    if(hhsm_mech_is_cipher(ctx->mechanism))
    {
        return hhsm_cipher_final(ctx,output,output_capacity,outlen);
    }
    if(ctx->mechanism==HHSM_MECH_RANDOM||ctx->mechanism==HHSM_MECH_DRBG_CTR||
            ctx->mechanism==HHSM_MECH_DRBG_HASH||ctx->mechanism==HHSM_MECH_DRBG_HMAC)
    {
        return hhsm_rng_final(ctx,output,output_capacity,outlen);
    }
    if(hhsm_mech_sym_handles(ctx->mechanism))
    {
        return hhsm_kdf_run(ctx,output,output_capacity,outlen);
    }
    return HHSM_ERR_NOT_SUPPORTED;
}

/* ------------------------------------------------------------------------- */
/* 对称密钥生成/校验                                                         */
/* ------------------------------------------------------------------------- */

static hhsm_error_t hhsm_sym_default_key_length(hhsm_mechanism_t mechanism,const hhsm_mechanism_params_t *params,size_t *length)
{
    hhsm_mechanism_info_t info;
    if(!hhsm_mech_lookup_info(mechanism,&info))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if((params!=NULL)&&(params->key_bits!=0U))
    {
        if((params->key_bits%8U)!=0U) return HHSM_ERR_INVALID_ARGUMENT;
        size_t bytes=params->key_bits/8U;
        if((bytes<info.min_key_length)||(bytes>info.max_key_length)) return HHSM_ERR_INVALID_ARGUMENT;
        *length=bytes;
        return HHSM_OK;
    }
    size_t default_length=0U;
    switch(mechanism)
    {
    case HHSM_MECH_AES_ECB: case HHSM_MECH_AES_CBC: case HHSM_MECH_AES_CTR:
    case HHSM_MECH_AES_CFB: case HHSM_MECH_AES_OFB: case HHSM_MECH_AES_GCM:
    case HHSM_MECH_AES_CCM: case HHSM_MECH_AES_OCB: case HHSM_MECH_AES_GCM_SIV:
    case HHSM_MECH_AES_EAX: case HHSM_MECH_AES_CTS: case HHSM_MECH_AES_KEY_WRAP:
    case HHSM_MECH_AES_KEY_WRAP_PAD: case HHSM_MECH_CMAC_AES: case HHSM_MECH_GMAC_AES:
        default_length=32U; break;
    case HHSM_MECH_AES_XTS: default_length=32U; break;
    case HHSM_MECH_AES_SIV: default_length=32U; break;
    case HHSM_MECH_ARIA_ECB: case HHSM_MECH_ARIA_CBC: case HHSM_MECH_ARIA_CTR:
    case HHSM_MECH_ARIA_CFB: case HHSM_MECH_ARIA_OFB: case HHSM_MECH_ARIA_GCM:
    case HHSM_MECH_ARIA_CCM: case HHSM_MECH_CAMELLIA_ECB: case HHSM_MECH_CAMELLIA_CBC:
    case HHSM_MECH_CAMELLIA_CTR: case HHSM_MECH_CAMELLIA_CFB: case HHSM_MECH_CAMELLIA_OFB:
    case HHSM_MECH_CAMELLIA_GCM: default_length=32U; break;
    case HHSM_MECH_SM4_ECB: case HHSM_MECH_SM4_CBC: case HHSM_MECH_SM4_CTR:
    case HHSM_MECH_SM4_CFB: case HHSM_MECH_SM4_OFB: case HHSM_MECH_SM4_GCM:
    case HHSM_MECH_SM4_CCM: default_length=16U; break;
    case HHSM_MECH_SM4_XTS: default_length=32U; break;
    case HHSM_MECH_DES_ECB: case HHSM_MECH_DES_CBC: default_length=8U; break;
    case HHSM_MECH_DES3_ECB: case HHSM_MECH_DES3_CBC: case HHSM_MECH_DES3_KEY_WRAP:
    case HHSM_MECH_DESX_ECB: case HHSM_MECH_DESX_CBC: case HHSM_MECH_CMAC_DES3:
        default_length=24U; break;
    case HHSM_MECH_BLOWFISH_ECB: case HHSM_MECH_BLOWFISH_CBC: default_length=16U; break;
    case HHSM_MECH_CAST5_ECB: case HHSM_MECH_CAST5_CBC: case HHSM_MECH_IDEA_ECB:
    case HHSM_MECH_IDEA_CBC: case HHSM_MECH_RC2_ECB: case HHSM_MECH_RC2_CBC:
    case HHSM_MECH_RC2_CTR: case HHSM_MECH_RC2_CFB: case HHSM_MECH_RC2_OFB:
    case HHSM_MECH_RC5_ECB: case HHSM_MECH_RC5_CBC: case HHSM_MECH_SEED_ECB:
    case HHSM_MECH_SEED_CBC: case HHSM_MECH_RC4: default_length=16U; break;
    case HHSM_MECH_SERPENT_ECB: case HHSM_MECH_SERPENT_CBC: case HHSM_MECH_SERPENT_CTR:
    case HHSM_MECH_SERPENT_CFB: case HHSM_MECH_SERPENT_OFB: case HHSM_MECH_TWOFISH_ECB:
    case HHSM_MECH_TWOFISH_CBC: case HHSM_MECH_TWOFISH_CTR: case HHSM_MECH_TWOFISH_CFB:
    case HHSM_MECH_TWOFISH_OFB: default_length=32U; break;
    case HHSM_MECH_CHACHA20: case HHSM_MECH_SALSA20: case HHSM_MECH_CHACHA20_POLY1305:
    case HHSM_MECH_POLY1305: case HHSM_MECH_MAGMA_ECB: case HHSM_MECH_KUZNYECHIK_ECB:
    case HHSM_MECH_GOST28147_ECB: case HHSM_MECH_MAGMA_CTR: case HHSM_MECH_KUZNYECHIK_CTR:
    case HHSM_MECH_MAGMA_MGM: case HHSM_MECH_KUZNYECHIK_MGM: case HHSM_MECH_GOST28147_CNT:
    case HHSM_MECH_OMAC_GOST: case HHSM_MECH_IMIT_GOST28147: default_length=32U; break;
    case HHSM_MECH_ASCON_AEAD128: case HHSM_MECH_UMAC: case HHSM_MECH_SIPHASH:
    case HHSM_MECH_SIPHASH13: default_length=16U; break;
    case HHSM_MECH_NULL_CIPHER: default_length=0U; break;
    case HHSM_MECH_HKDF: case HHSM_MECH_PBKDF2: case HHSM_MECH_PBKDF1:
    case HHSM_MECH_SCRYPT: case HHSM_MECH_ARGON2_D: case HHSM_MECH_ARGON2_I:
    case HHSM_MECH_ARGON2_ID: case HHSM_MECH_SSHKDF: case HHSM_MECH_IKEV2KDF:
    case HHSM_MECH_KRB5KDF: case HHSM_MECH_SNMPKDF: case HHSM_MECH_SRTPKDF:
    case HHSM_MECH_PVKKDF: case HHSM_MECH_HMACDRBG_KDF: case HHSM_MECH_KBKDF:
    case HHSM_MECH_SSKDF: case HHSM_MECH_X963KDF: case HHSM_MECH_X942KDF:
    case HHSM_MECH_TLS_PRF: default_length=32U; break;
    default:
        if((info.flags&HHSM_MECH_FLAG_MAC)!=0U)
        {
            default_length=(info.output_length>0U)?info.output_length:32U;
            if(default_length<info.min_key_length) default_length=info.min_key_length;
            if(default_length>info.max_key_length) default_length=info.max_key_length;
        }
        else if(mechanism==HHSM_MECH_KMAC128||mechanism==HHSM_MECH_KMAC256)
        {
            default_length=32U;
        }
        else if(mechanism==HHSM_MECH_RC4_HMAC_MD5)
        {
            default_length=16U;
        }
        else
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        break;
    }
    if((default_length<info.min_key_length)||(default_length>info.max_key_length))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    *length=default_length;
    return HHSM_OK;
}

hhsm_error_t hhsm_mech_sym_validate_key(const hhsm_object_record_t *record)
{
    if((record==NULL)||(record->object_class!=HHSM_OBJECT_CLASS_SECRET_KEY))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_mechanism_t mechanism=record->algorithm;
    if(!hhsm_mech_sym_handles(mechanism))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_mechanism_info_t mechanism_info;
    if(!hhsm_mech_lookup_info(mechanism,&mechanism_info)||
            ((mechanism_info.flags&(HHSM_MECH_FLAG_MAC|HHSM_MECH_FLAG_CIPHER|HHSM_MECH_FLAG_KDF))==0U))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    size_t length=record->material_length;
    switch(mechanism)
    {
    case HHSM_MECH_AES_ECB: case HHSM_MECH_AES_CBC: case HHSM_MECH_AES_CTR:
    case HHSM_MECH_AES_CFB: case HHSM_MECH_AES_OFB: case HHSM_MECH_AES_GCM:
    case HHSM_MECH_AES_CCM: case HHSM_MECH_AES_OCB: case HHSM_MECH_AES_GCM_SIV:
    case HHSM_MECH_AES_EAX: case HHSM_MECH_AES_CTS: case HHSM_MECH_AES_KEY_WRAP:
    case HHSM_MECH_AES_KEY_WRAP_PAD: case HHSM_MECH_CMAC_AES: case HHSM_MECH_GMAC_AES:
        if((length!=16U)&&(length!=24U)&&(length!=32U)) return HHSM_ERR_INVALID_ARGUMENT;
        return HHSM_OK;
    case HHSM_MECH_AES_XTS:
        if((length!=32U)&&(length!=64U)) return HHSM_ERR_INVALID_ARGUMENT;
        return HHSM_OK;
    case HHSM_MECH_AES_SIV:
        if((length!=32U)&&(length!=48U)&&(length!=64U)) return HHSM_ERR_INVALID_ARGUMENT;
        return HHSM_OK;
    case HHSM_MECH_SM4_ECB: case HHSM_MECH_SM4_CBC: case HHSM_MECH_SM4_CTR:
    case HHSM_MECH_SM4_CFB: case HHSM_MECH_SM4_OFB: case HHSM_MECH_SM4_GCM:
    case HHSM_MECH_SM4_CCM:
        return (length==16U)?HHSM_OK:HHSM_ERR_INVALID_ARGUMENT;
    case HHSM_MECH_SM4_XTS:
        return (length==32U)?HHSM_OK:HHSM_ERR_INVALID_ARGUMENT;
    case HHSM_MECH_NULL_CIPHER:
        return (length==0U)?HHSM_OK:HHSM_ERR_INVALID_ARGUMENT;
    default:
        break;
    }
    if(hhsm_mech_is_cipher(mechanism)||hhsm_mech_is_mac(mechanism))
    {
        hhsm_mechanism_info_t info;
        if(!hhsm_mech_lookup_info(mechanism,&info)) return HHSM_ERR_INVALID_ARGUMENT;
        if((length<info.min_key_length)||(length>info.max_key_length)) return HHSM_ERR_INVALID_ARGUMENT;
        if((mechanism==HHSM_MECH_ARIA_ECB||mechanism==HHSM_MECH_ARIA_CBC||mechanism==HHSM_MECH_ARIA_CTR||
                mechanism==HHSM_MECH_ARIA_CFB||mechanism==HHSM_MECH_ARIA_OFB||mechanism==HHSM_MECH_ARIA_GCM||
                mechanism==HHSM_MECH_ARIA_CCM||mechanism==HHSM_MECH_CAMELLIA_ECB||
                mechanism==HHSM_MECH_CAMELLIA_CBC||mechanism==HHSM_MECH_CAMELLIA_CTR||
                mechanism==HHSM_MECH_CAMELLIA_CFB||mechanism==HHSM_MECH_CAMELLIA_OFB||
                mechanism==HHSM_MECH_CAMELLIA_GCM||mechanism==HHSM_MECH_SERPENT_ECB||
                mechanism==HHSM_MECH_SERPENT_CBC||mechanism==HHSM_MECH_SERPENT_CTR||
                mechanism==HHSM_MECH_SERPENT_CFB||mechanism==HHSM_MECH_SERPENT_OFB||
                mechanism==HHSM_MECH_TWOFISH_ECB||mechanism==HHSM_MECH_TWOFISH_CBC||
                mechanism==HHSM_MECH_TWOFISH_CTR||mechanism==HHSM_MECH_TWOFISH_CFB||
                mechanism==HHSM_MECH_TWOFISH_OFB) &&
                (length!=16U)&&(length!=24U)&&(length!=32U))
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        return HHSM_OK;
    }
    if((mechanism_info.flags&HHSM_MECH_FLAG_KDF)!=0U)
    {
        return (length>0U&&length<=HHSM_SOFT_MAX_OBJECT_BYTES)?HHSM_OK:HHSM_ERR_INVALID_ARGUMENT;
    }
    return HHSM_ERR_INVALID_ARGUMENT;
}

hhsm_error_t hhsm_mech_sym_generate_key(hhsm_object_record_t *record,
        const hhsm_mechanism_params_t *params,const hhsm_services_t *services)
{
    (void)services;
    if((record==NULL)||(record->object_class!=HHSM_OBJECT_CLASS_SECRET_KEY))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if((record->algorithm==HHSM_MECH_NONE)||(!hhsm_mech_sym_handles(record->algorithm)))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_mechanism_info_t mechanism_info;
    if(!hhsm_mech_lookup_info(record->algorithm,&mechanism_info)||
            ((mechanism_info.flags&(HHSM_MECH_FLAG_MAC|HHSM_MECH_FLAG_CIPHER|HHSM_MECH_FLAG_KDF))==0U))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    size_t length=0U;
    hhsm_error_t err=hhsm_sym_default_key_length(record->algorithm,params,&length);
    if(err!=HHSM_OK) return err;
    if(length>HHSM_SOFT_MAX_OBJECT_BYTES) return HHSM_ERR_INVALID_ARGUMENT;
    if(length>0U)
    {
        if(hgetrandom(record->material,length,0)!=(hgetrandom_ssize_t)length)
        {
            hsecure_zero(record->material,sizeof(record->material));
            return HHSM_ERR_INTERNAL;
        }
    }
    record->material_length=length;
    hhsm_object_record_t temp=*record;
    err=hhsm_mech_sym_validate_key(&temp);
    hsecure_zero(&temp,sizeof(temp));
    if(err!=HHSM_OK)
    {
        hsecure_zero(record->material,sizeof(record->material));
        record->material_length=0U;
        return err;
    }
    return HHSM_OK;
}
