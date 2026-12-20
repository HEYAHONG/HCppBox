/***************************************************************
 * Name:      hrsa4096.c
 * Purpose:   实现hrsa4096接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2025-08-21
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hrsa4096.h"
#include "../hasn1.h"
#if HRSA_BLINDING
#include "../hsecurezero.h"
#include "hdefaults.h"
#endif

void hrsa4096_public_key_load_n(hrsa4096_public_key_t *key,const uint8_t *bytes,size_t bytes_len)
{
    if(key==NULL || bytes==NULL)
    {
        return;
    }
    huint4096_load_be((huint4096_t *)&key->n,bytes,bytes_len);
}
void hrsa4096_public_key_store_n(uint8_t *bytes,size_t bytes_len,const hrsa4096_public_key_t *key)
{
    if(key==NULL || bytes==NULL)
    {
        return;
    }
    huint4096_store_be((huint4096_t *)&key->n,bytes,bytes_len);
}
void hrsa4096_public_key_load_e(hrsa4096_public_key_t *key,const uint8_t *bytes,size_t bytes_len)
{
    if(key==NULL || bytes==NULL)
    {
        return;
    }
    huint4096_load_be((huint4096_t *)&key->e,bytes,bytes_len);
}
void hrsa4096_public_key_store_e(uint8_t *bytes,size_t bytes_len,const hrsa4096_public_key_t *key)
{
    if(key==NULL || bytes==NULL)
    {
        return;
    }
    huint4096_store_be((huint4096_t *)&key->e,bytes,bytes_len);
}

bool hrsa4096_public_key_is_ok(const hrsa4096_public_key_t *key)
{
    bool ret=false;
    if(key!=NULL)
    {
        ret=(!huint4096_t_is_zero(&key->e) && !huint4096_t_is_zero(&key->n));
    }
    return ret;
}

/*
 * RSAPublicKey ::= SEQUENCE {
 * modulus INTEGER, -- n
 * publicExponent INTEGER -- e }
 */
static void hrsa4096_public_key_load_from_asn1_public_key_hasn1_ber_parse_callback(void *usr,size_t depth,size_t index,const hasn1_ber_type_t *type,const hasn1_ber_value_t *value)
{
    (void)depth;
    hrsa4096_public_key_t *key=(hrsa4096_public_key_t *)usr;
    if(hasn1_ber_type_p_c_get(type)==HASN1_BER_TYPE_PRIMITIVE && hasn1_ber_type_tag_get(type)==HASN1_BER_TYPE_TAG_INTEGER)
    {
        switch(index)
        {
        case 0:
        {
            hrsa4096_public_key_load_n(key,value->value,value->length);
        }
        break;
        case 1:
        {
            hrsa4096_public_key_load_e(key,value->value,value->length);
        }
        break;
        default:
        {

        }
        break;
        }
    }
}
bool hrsa4096_public_key_load_from_asn1_public_key(hrsa4096_public_key_t *key,const uint8_t *asn1_bytes,size_t bytes_len)
{
    if(key==NULL)
    {
        return false;
    }

    return hasn1_ber_parse(hrsa4096_public_key_load_from_asn1_public_key_hasn1_ber_parse_callback,key,0,asn1_bytes,bytes_len);
}

/*
 * RSAPrivateKey ::= SEQUENCE {
 * version Version,
 * modulus INTEGER, -- n
 * publicExponent INTEGER, -- e
 * privateExponent INTEGER, -- d
 * prime1 INTEGER, -- p
 * prime2 INTEGER, -- q
 * exponent1 INTEGER, -- d mod (p-1)
 * exponent2 INTEGER, -- d mod (q-1)
 * coefficient INTEGER -- (inverse of q) mod p }
 */
static void hrsa4096_public_key_load_from_asn1_private_key_hasn1_ber_parse_callback(void *usr,size_t depth,size_t index,const hasn1_ber_type_t *type,const hasn1_ber_value_t *value)
{
    (void)depth;
    hrsa4096_public_key_t *key=(hrsa4096_public_key_t *)usr;
    if(hasn1_ber_type_p_c_get(type)==HASN1_BER_TYPE_PRIMITIVE && hasn1_ber_type_tag_get(type)==HASN1_BER_TYPE_TAG_INTEGER)
    {
        switch(index)
        {
        case 1:
        {
            hrsa4096_public_key_load_n(key,value->value,value->length);
        }
        break;
        case 2:
        {
            hrsa4096_public_key_load_e(key,value->value,value->length);
        }
        break;
        default:
        {

        }
        break;
        }
    }
}
bool hrsa4096_public_key_load_from_asn1_private_key(hrsa4096_public_key_t *key,const uint8_t *asn1_bytes,size_t bytes_len)
{
    if(key==NULL)
    {
        return false;
    }

    return hasn1_ber_parse(hrsa4096_public_key_load_from_asn1_private_key_hasn1_ber_parse_callback,key,0,asn1_bytes,bytes_len);
}

void hrsa4096_private_key_load_n(hrsa4096_private_key_t *key,const uint8_t *bytes,size_t bytes_len)
{
    if(key==NULL || bytes==NULL)
    {
        return;
    }
    huint4096_load_be((huint4096_t *)&key->n,bytes,bytes_len);
}
void hrsa4096_private_key_store_n(uint8_t *bytes,size_t bytes_len,const hrsa4096_private_key_t *key)
{
    if(key==NULL || bytes==NULL)
    {
        return;
    }
    huint4096_store_be((huint4096_t *)&key->n,bytes,bytes_len);
}
void hrsa4096_private_key_load_d(hrsa4096_private_key_t *key,const uint8_t *bytes,size_t bytes_len)
{
    if(key==NULL || bytes==NULL)
    {
        return;
    }
    huint4096_load_be((huint4096_t *)&key->d,bytes,bytes_len);
}
void hrsa4096_private_key_store_d(uint8_t *bytes,size_t bytes_len,const hrsa4096_private_key_t *key)
{
    if(key==NULL || bytes==NULL)
    {
        return;
    }
    huint4096_store_be((huint4096_t *)&key->d,bytes,bytes_len);
}
bool hrsa4096_private_key_is_ok(const hrsa4096_private_key_t *key)
{
    bool ret=false;
    if(key!=NULL)
    {
        ret=(!huint4096_t_is_zero(&key->d) && !huint4096_t_is_zero(&key->n));
    }
    return ret;
}

/*
 * RSAPrivateKey ::= SEQUENCE {
 * version Version,
 * modulus INTEGER, -- n
 * publicExponent INTEGER, -- e
 * privateExponent INTEGER, -- d
 * prime1 INTEGER, -- p
 * prime2 INTEGER, -- q
 * exponent1 INTEGER, -- d mod (p-1)
 * exponent2 INTEGER, -- d mod (q-1)
 * coefficient INTEGER -- (inverse of q) mod p }
 */
static void hrsa4096_private_key_load_from_asn1_private_key_hasn1_ber_parse_callback(void *usr,size_t depth,size_t index,const hasn1_ber_type_t *type,const hasn1_ber_value_t *value)
{
    (void)depth;
    hrsa4096_private_key_t *key=(hrsa4096_private_key_t *)usr;
    if(hasn1_ber_type_p_c_get(type)==HASN1_BER_TYPE_PRIMITIVE && hasn1_ber_type_tag_get(type)==HASN1_BER_TYPE_TAG_INTEGER)
    {
        switch(index)
        {
        case 1:
        {
            hrsa4096_private_key_load_n(key,value->value,value->length);
        }
        break;
        case 3:
        {
            hrsa4096_private_key_load_d(key,value->value,value->length);
        }
        break;
        default:
        {

        }
        break;
        }
    }
}

bool hrsa4096_private_key_load_from_asn1_private_key(hrsa4096_private_key_t *key,const uint8_t *asn1_bytes,size_t bytes_len)
{
    if(key==NULL)
    {
        return false;
    }

    return hasn1_ber_parse(hrsa4096_private_key_load_from_asn1_private_key_hasn1_ber_parse_callback,key,0,asn1_bytes,bytes_len);
}

#if HRSA_BLINDING
#define HRSA4096_BLIND_RANDOM_ATTEMPTS ((size_t)128)

static bool hrsa4096_mod_inverse_odd(const huint8192_t *modulus,const huint8192_t *value,huint8192_t *result,
    huint8192_t *u,huint8192_t *v,huint8192_t *x1,huint8192_t *x2,huint8192_t *tmp)
{
    if((modulus==NULL) || (value==NULL) || (result==NULL) || (u==NULL) || (v==NULL)
            || (x1==NULL) || (x2==NULL) || (tmp==NULL))
    {
        return false;
    }
    if(huint8192_t_is_zero(value))
    {
        return false;
    }
    huint8192_copy(u,value);
    huint8192_copy(v,modulus);
    huint8192_load_uint32(x1,1);
    huint8192_load_uint32(x2,0);
    const size_t limit=(size_t)HUINT8192_BITS_COUNT*8+128;
    size_t steps=0;
    while(!huint8192_t_is_one(u) && !huint8192_t_is_one(v))
    {
        while(!huint8192_bit(u,0))
        {
            if(huint8192_t_is_zero(u))
            {
                return false;
            }
            huint8192_right_shift(u,u,1);
            if(!huint8192_bit(x1,0))
            {
                huint8192_right_shift(x1,x1,1);
            }
            else
            {
                huint8192_right_shift(tmp,modulus,1);
                huint8192_right_shift(x1,x1,1);
                huint8192_add(x1,x1,tmp);
                huint8192_load_uint32(tmp,1);
                huint8192_add(x1,x1,tmp);
            }
            if(++steps>limit)
            {
                return false;
            }
        }
        while(!huint8192_bit(v,0))
        {
            if(huint8192_t_is_zero(v))
            {
                return false;
            }
            huint8192_right_shift(v,v,1);
            if(!huint8192_bit(x2,0))
            {
                huint8192_right_shift(x2,x2,1);
            }
            else
            {
                huint8192_right_shift(tmp,modulus,1);
                huint8192_right_shift(x2,x2,1);
                huint8192_add(x2,x2,tmp);
                huint8192_load_uint32(tmp,1);
                huint8192_add(x2,x2,tmp);
            }
            if(++steps>limit)
            {
                return false;
            }
        }
        if(huint8192_compare(u,v)>=0)
        {
            huint8192_sub(tmp,u,v);
            huint8192_copy(u,tmp);
            if(huint8192_compare(x1,x2)>=0)
            {
                huint8192_sub(tmp,x1,x2);
                huint8192_copy(x1,tmp);
            }
            else
            {
                huint8192_sub(tmp,x2,x1);
                huint8192_sub(x1,modulus,tmp);
            }
        }
        else
        {
            huint8192_sub(tmp,v,u);
            huint8192_copy(v,tmp);
            if(huint8192_compare(x2,x1)>=0)
            {
                huint8192_sub(tmp,x2,x1);
                huint8192_copy(x2,tmp);
            }
            else
            {
                huint8192_sub(tmp,x1,x2);
                huint8192_sub(x2,modulus,tmp);
            }
        }
        if(huint8192_t_is_zero(u) || huint8192_t_is_zero(v))
        {
            return false;
        }
        if(++steps>limit)
        {
            return false;
        }
    }
    if(huint8192_t_is_one(u))
    {
        huint8192_copy(result,x1);
    }
    else if(huint8192_t_is_one(v))
    {
        huint8192_copy(result,x2);
    }
    else
    {
        return false;
    }
    return true;
}

static bool hrsa4096_mod_inverse_general(const huint8192_t *modulus,const huint8192_t *value,huint8192_t *result,
    huint8192_t *block_a,huint8192_t *block_b,huint8192_t *block_c,huint8192_t *block_d,
    huint8192_t *block_e,huint8192_t *block_f,huint8192_t *block_g)
{
    if((modulus==NULL) || (value==NULL) || (result==NULL) || (block_a==NULL) || (block_b==NULL)
            || (block_c==NULL) || (block_d==NULL) || (block_e==NULL) || (block_f==NULL) || (block_g==NULL))
    {
        return false;
    }
    if(huint8192_t_is_zero(value) || huint8192_t_is_zero(modulus) || huint8192_t_is_one(modulus))
    {
        return false;
    }
    huint8192_t div_state[3];
    memset(div_state,0,sizeof(div_state));
    huint8192_t *old_r=block_a;
    huint8192_t *r=block_b;
    huint8192_t *old_s=block_c;
    huint8192_t *s=block_d;
    huint8192_copy(old_r,modulus);
    huint8192_copy(r,value);
    huint8192_load_uint32(old_s,0);
    huint8192_load_uint32(s,1);
    const size_t limit=(size_t)HUINT8192_BITS_COUNT*8+128;
    size_t steps=0;
    bool ret=false;
    while(!huint8192_t_is_zero(r))
    {
        if(huint8192_t_is_one(old_r))
        {
            huint8192_copy(result,old_s);
            ret=true;
            goto done;
        }
        huint8192_div(&div_state[0],&div_state[1],&div_state[2],block_e,old_r,r);
        huint8192_copy(old_r,r);
        huint8192_copy(r,&div_state[0]);
        huint8192_mul(block_f,block_g,block_e,s);
        huint8192_div(&div_state[0],&div_state[1],&div_state[2],block_f,block_g,modulus);
        if(huint8192_compare(old_s,&div_state[0])>=0)
        {
            huint8192_sub(block_g,old_s,&div_state[0]);
        }
        else
        {
            huint8192_sub(block_f,&div_state[0],old_s);
            huint8192_sub(block_g,modulus,block_f);
        }
        huint8192_copy(old_s,s);
        huint8192_copy(s,block_g);
        if(++steps>limit)
        {
            goto done;
        }
    }
    if(huint8192_t_is_one(old_r))
    {
        huint8192_copy(result,old_s);
        ret=true;
    }
done:
    hsecure_zero(div_state,sizeof(div_state));
    return ret;
}

static bool hrsa4096_encipher_blinded(hrsa4096_context_t *ctx,hrsa4096_cipher_message_t cipher_message,
    const hrsa4096_data_block_t data_block,const hrsa4096_private_key_t *key)
{
    bool ret=false;
    huint8192_t n_wide;
    huint8192_t d_wide;
    uint8_t r_bytes[sizeof(key->n)];
    memset(r_bytes,0,sizeof(r_bytes));
    huint8192_load_uint32(&n_wide,0);
    huint8192_load_uint32(&d_wide,0);
    memcpy(&n_wide,&key->n,sizeof(key->n));
    memcpy(&d_wide,&key->d,sizeof(key->d));
    size_t n_bits=HUINT8192_BITS_COUNT-huint8192_clz(&n_wide);
    if((n_bits==0) || (n_bits>(sizeof(key->n)*8)))
    {
        goto cleanup;
    }
    size_t n_bytes=(n_bits+7)/8;
    bool inv_ok=false;
    for(size_t attempt=0; attempt<HRSA4096_BLIND_RANDOM_ATTEMPTS; attempt++)
    {
        if(hgetrandom(r_bytes,n_bytes,0)!=(hgetrandom_ssize_t)n_bytes)
        {
            goto cleanup;
        }
        uint8_t top_bits=(uint8_t)(n_bits%8);
        if(top_bits!=0)
        {
            r_bytes[0]&=(uint8_t)((1U<<top_bits)-1U);
        }
        huint8192_load_uint32(&ctx->state.state[7],0);
        huint8192_load_be(&ctx->state.state[7],r_bytes,n_bytes);
        if(huint8192_t_is_zero(&ctx->state.state[7]) || huint8192_t_is_one(&ctx->state.state[7])
                || (huint8192_compare(&ctx->state.state[7],&n_wide)>=0))
        {
            continue;
        }
        huint8192_power_mod_with_external_state(&ctx->state,&ctx->state.state[4],&ctx->state.state[7],&d_wide,&n_wide);
        if(huint8192_bit(&n_wide,0))
        {
            inv_ok=hrsa4096_mod_inverse_odd(&n_wide,&ctx->state.state[7],&ctx->state.state[6],
                &ctx->state.state[0],&ctx->state.state[1],&ctx->state.state[2],&ctx->state.state[3],&ctx->state.state[5]);
        }
        else
        {
            inv_ok=hrsa4096_mod_inverse_general(&n_wide,&ctx->state.state[7],&ctx->state.state[6],
                &ctx->state.state[0],&ctx->state.state[1],&ctx->state.state[2],&ctx->state.state[3],
                &ctx->state.state[5],&ctx->state.state[6],&ctx->state.state[7]);
        }
        if(inv_ok)
        {
            break;
        }
    }
    if(!inv_ok)
    {
        goto cleanup;
    }
    huint8192_load_uint32(&ctx->state.state[7],0);
    huint8192_load_be(&ctx->state.state[7],data_block,sizeof(hrsa4096_data_block_t));
    huint8192_mul(&ctx->state.state[0],&ctx->state.state[1],&ctx->state.state[7],&ctx->state.state[6]);
    huint8192_div(&ctx->state.state[2],&ctx->state.state[3],&ctx->state.state[5],&ctx->state.state[7],&ctx->state.state[1],&n_wide);
    huint8192_copy(&ctx->state.state[7],&ctx->state.state[2]);
    huint8192_power_mod_with_external_state(&ctx->state,&ctx->state.state[5],&ctx->state.state[7],&d_wide,&n_wide);
    huint8192_mul(&ctx->state.state[0],&ctx->state.state[1],&ctx->state.state[5],&ctx->state.state[4]);
    huint8192_div(&ctx->state.state[2],&ctx->state.state[3],&ctx->state.state[6],&ctx->state.state[7],&ctx->state.state[1],&n_wide);
    huint8192_store_be(&ctx->state.state[2],cipher_message,sizeof(hrsa4096_cipher_message_t));
    ret=true;
cleanup:
    hsecure_zero(&n_wide,sizeof(n_wide));
    hsecure_zero(&d_wide,sizeof(d_wide));
    hsecure_zero(r_bytes,sizeof(r_bytes));
    hsecure_zero(&ctx->state,sizeof(ctx->state));
    return ret;
}
#endif

bool hrsa4096_encipher(hrsa4096_context_t *ctx,hrsa4096_cipher_message_t cipher_message,const hrsa4096_data_block_t data_block,const hrsa4096_private_key_t *key)
{
    if(ctx==NULL || cipher_message==NULL || data_block==NULL || key == NULL || !hrsa4096_private_key_is_ok(key))
    {
        return false;
    }

#if HRSA_BLINDING
    return hrsa4096_encipher_blinded(ctx,cipher_message,data_block,key);
#else
    huint8192_load_be(&ctx->state.state[5],data_block,sizeof(hrsa4096_data_block_t));
    huint8192_load_uint32(&ctx->state.state[6],0);
    memcpy(&ctx->state.state[6],&key->d,sizeof(key->d));
    huint8192_load_uint32(&ctx->state.state[7],0);
    memcpy(&ctx->state.state[7],&key->n,sizeof(key->n));
    huint8192_power_mod_with_external_state(&ctx->state,&ctx->state.state[4],&ctx->state.state[5],&ctx->state.state[6],&ctx->state.state[7]);
    huint8192_store_be(&ctx->state.state[4],cipher_message,sizeof(hrsa4096_cipher_message_t));

    return true;
#endif
}

bool hrsa4096_decipher(hrsa4096_context_t *ctx,hrsa4096_data_block_t data_block,const hrsa4096_cipher_message_t cipher_message,const hrsa4096_public_key_t *key)
{
    if(ctx==NULL || cipher_message==NULL || data_block==NULL || key == NULL || !hrsa4096_public_key_is_ok(key))
    {
        return false;
    }

    huint8192_load_be(&ctx->state.state[5],cipher_message,sizeof(hrsa4096_cipher_message_t));
    huint8192_load_uint32(&ctx->state.state[6],0);
    memcpy(&ctx->state.state[6],&key->e,sizeof(key->e));
    huint8192_load_uint32(&ctx->state.state[7],0);
    memcpy(&ctx->state.state[7],&key->n,sizeof(key->n));
    if(huint8192_compare(&ctx->state.state[5],&ctx->state.state[7])>=0)
    {
        return false;
    }
    huint8192_power_mod_with_external_state(&ctx->state,&ctx->state.state[4],&ctx->state.state[5],&ctx->state.state[6],&ctx->state.state[7]);
    huint8192_store_be(&ctx->state.state[4],data_block,sizeof(hrsa4096_data_block_t));

    return true;
}
