/***************************************************************
 * Name:      hrsa3072.c
 * Purpose:   实现hrsa3072接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2025-08-21
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hrsa3072.h"
#include "../hasn1.h"
#if HRSA_BLINDING
#include "../hsecurezero.h"
#include "hdefaults.h"
#endif

void hrsa3072_public_key_load_n(hrsa3072_public_key_t *key,const uint8_t *bytes,size_t bytes_len)
{
    if(key==NULL || bytes==NULL)
    {
        return;
    }
    huint3072_load_be((huint3072_t *)&key->n,bytes,bytes_len);
}
void hrsa3072_public_key_store_n(uint8_t *bytes,size_t bytes_len,const hrsa3072_public_key_t *key)
{
    if(key==NULL || bytes==NULL)
    {
        return;
    }
    huint3072_store_be((huint3072_t *)&key->n,bytes,bytes_len);
}
void hrsa3072_public_key_load_e(hrsa3072_public_key_t *key,const uint8_t *bytes,size_t bytes_len)
{
    if(key==NULL || bytes==NULL)
    {
        return;
    }
    huint3072_load_be((huint3072_t *)&key->e,bytes,bytes_len);
}
void hrsa3072_public_key_store_e(uint8_t *bytes,size_t bytes_len,const hrsa3072_public_key_t *key)
{
    if(key==NULL || bytes==NULL)
    {
        return;
    }
    huint3072_store_be((huint3072_t *)&key->e,bytes,bytes_len);
}

bool hrsa3072_public_key_is_ok(const hrsa3072_public_key_t *key)
{
    bool ret=false;
    if(key!=NULL)
    {
        ret=(!huint3072_t_is_zero(&key->e) && !huint3072_t_is_zero(&key->n));
    }
    return ret;
}

/*
 * RSAPublicKey ::= SEQUENCE {
 * modulus INTEGER, -- n
 * publicExponent INTEGER -- e }
 */
static void hrsa3072_public_key_load_from_asn1_public_key_hasn1_ber_parse_callback(void *usr,size_t depth,size_t index,const hasn1_ber_type_t *type,const hasn1_ber_value_t *value)
{
    (void)depth;
    hrsa3072_public_key_t *key=(hrsa3072_public_key_t *)usr;
    if(hasn1_ber_type_p_c_get(type)==HASN1_BER_TYPE_PRIMITIVE && hasn1_ber_type_tag_get(type)==HASN1_BER_TYPE_TAG_INTEGER)
    {
        switch(index)
        {
        case 0:
        {
            hrsa3072_public_key_load_n(key,value->value,value->length);
        }
        break;
        case 1:
        {
            hrsa3072_public_key_load_e(key,value->value,value->length);
        }
        break;
        default:
        {

        }
        break;
        }
    }
}
bool hrsa3072_public_key_load_from_asn1_public_key(hrsa3072_public_key_t *key,const uint8_t *asn1_bytes,size_t bytes_len)
{
    if(key==NULL)
    {
        return false;
    }

    return hasn1_ber_parse(hrsa3072_public_key_load_from_asn1_public_key_hasn1_ber_parse_callback,key,0,asn1_bytes,bytes_len);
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
static void hrsa3072_public_key_load_from_asn1_private_key_hasn1_ber_parse_callback(void *usr,size_t depth,size_t index,const hasn1_ber_type_t *type,const hasn1_ber_value_t *value)
{
    (void)depth;
    hrsa3072_public_key_t *key=(hrsa3072_public_key_t *)usr;
    if(hasn1_ber_type_p_c_get(type)==HASN1_BER_TYPE_PRIMITIVE && hasn1_ber_type_tag_get(type)==HASN1_BER_TYPE_TAG_INTEGER)
    {
        switch(index)
        {
        case 1:
        {
            hrsa3072_public_key_load_n(key,value->value,value->length);
        }
        break;
        case 2:
        {
            hrsa3072_public_key_load_e(key,value->value,value->length);
        }
        break;
        default:
        {

        }
        break;
        }
    }
}
bool hrsa3072_public_key_load_from_asn1_private_key(hrsa3072_public_key_t *key,const uint8_t *asn1_bytes,size_t bytes_len)
{
    if(key==NULL)
    {
        return false;
    }

    return hasn1_ber_parse(hrsa3072_public_key_load_from_asn1_private_key_hasn1_ber_parse_callback,key,0,asn1_bytes,bytes_len);
}

void hrsa3072_private_key_load_n(hrsa3072_private_key_t *key,const uint8_t *bytes,size_t bytes_len)
{
    if(key==NULL || bytes==NULL)
    {
        return;
    }
    huint3072_load_be((huint3072_t *)&key->n,bytes,bytes_len);
}
void hrsa3072_private_key_store_n(uint8_t *bytes,size_t bytes_len,const hrsa3072_private_key_t *key)
{
    if(key==NULL || bytes==NULL)
    {
        return;
    }
    huint3072_store_be((huint3072_t *)&key->n,bytes,bytes_len);
}
void hrsa3072_private_key_load_d(hrsa3072_private_key_t *key,const uint8_t *bytes,size_t bytes_len)
{
    if(key==NULL || bytes==NULL)
    {
        return;
    }
    huint3072_load_be((huint3072_t *)&key->d,bytes,bytes_len);
}
void hrsa3072_private_key_store_d(uint8_t *bytes,size_t bytes_len,const hrsa3072_private_key_t *key)
{
    if(key==NULL || bytes==NULL)
    {
        return;
    }
    huint3072_store_be((huint3072_t *)&key->d,bytes,bytes_len);
}
bool hrsa3072_private_key_is_ok(const hrsa3072_private_key_t *key)
{
    bool ret=false;
    if(key!=NULL)
    {
        ret=(!huint3072_t_is_zero(&key->d) && !huint3072_t_is_zero(&key->n));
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
static void hrsa3072_private_key_load_from_asn1_private_key_hasn1_ber_parse_callback(void *usr,size_t depth,size_t index,const hasn1_ber_type_t *type,const hasn1_ber_value_t *value)
{
    (void)depth;
    hrsa3072_private_key_t *key=(hrsa3072_private_key_t *)usr;
    if(hasn1_ber_type_p_c_get(type)==HASN1_BER_TYPE_PRIMITIVE && hasn1_ber_type_tag_get(type)==HASN1_BER_TYPE_TAG_INTEGER)
    {
        switch(index)
        {
        case 1:
        {
            hrsa3072_private_key_load_n(key,value->value,value->length);
        }
        break;
        case 3:
        {
            hrsa3072_private_key_load_d(key,value->value,value->length);
        }
        break;
        default:
        {

        }
        break;
        }
    }
}

bool hrsa3072_private_key_load_from_asn1_private_key(hrsa3072_private_key_t *key,const uint8_t *asn1_bytes,size_t bytes_len)
{
    if(key==NULL)
    {
        return false;
    }

    return hasn1_ber_parse(hrsa3072_private_key_load_from_asn1_private_key_hasn1_ber_parse_callback,key,0,asn1_bytes,bytes_len);
}

#if HRSA_BLINDING
#define HRSA3072_BLIND_RANDOM_ATTEMPTS ((size_t)128)

static bool hrsa3072_mod_inverse_odd(const huint6144_t *modulus,const huint6144_t *value,huint6144_t *result,
    huint6144_t *u,huint6144_t *v,huint6144_t *x1,huint6144_t *x2,huint6144_t *tmp)
{
    if((modulus==NULL) || (value==NULL) || (result==NULL) || (u==NULL) || (v==NULL)
            || (x1==NULL) || (x2==NULL) || (tmp==NULL))
    {
        return false;
    }
    if(huint6144_t_is_zero(value))
    {
        return false;
    }
    huint6144_copy(u,value);
    huint6144_copy(v,modulus);
    huint6144_load_uint32(x1,1);
    huint6144_load_uint32(x2,0);
    const size_t limit=(size_t)HUINT6144_BITS_COUNT*8+128;
    size_t steps=0;
    while(!huint6144_t_is_one(u) && !huint6144_t_is_one(v))
    {
        while(!huint6144_bit(u,0))
        {
            if(huint6144_t_is_zero(u))
            {
                return false;
            }
            huint6144_right_shift(u,u,1);
            if(!huint6144_bit(x1,0))
            {
                huint6144_right_shift(x1,x1,1);
            }
            else
            {
                huint6144_right_shift(tmp,modulus,1);
                huint6144_right_shift(x1,x1,1);
                huint6144_add(x1,x1,tmp);
                huint6144_load_uint32(tmp,1);
                huint6144_add(x1,x1,tmp);
            }
            if(++steps>limit)
            {
                return false;
            }
        }
        while(!huint6144_bit(v,0))
        {
            if(huint6144_t_is_zero(v))
            {
                return false;
            }
            huint6144_right_shift(v,v,1);
            if(!huint6144_bit(x2,0))
            {
                huint6144_right_shift(x2,x2,1);
            }
            else
            {
                huint6144_right_shift(tmp,modulus,1);
                huint6144_right_shift(x2,x2,1);
                huint6144_add(x2,x2,tmp);
                huint6144_load_uint32(tmp,1);
                huint6144_add(x2,x2,tmp);
            }
            if(++steps>limit)
            {
                return false;
            }
        }
        if(huint6144_compare(u,v)>=0)
        {
            huint6144_sub(tmp,u,v);
            huint6144_copy(u,tmp);
            if(huint6144_compare(x1,x2)>=0)
            {
                huint6144_sub(tmp,x1,x2);
                huint6144_copy(x1,tmp);
            }
            else
            {
                huint6144_sub(tmp,x2,x1);
                huint6144_sub(x1,modulus,tmp);
            }
        }
        else
        {
            huint6144_sub(tmp,v,u);
            huint6144_copy(v,tmp);
            if(huint6144_compare(x2,x1)>=0)
            {
                huint6144_sub(tmp,x2,x1);
                huint6144_copy(x2,tmp);
            }
            else
            {
                huint6144_sub(tmp,x1,x2);
                huint6144_sub(x2,modulus,tmp);
            }
        }
        if(huint6144_t_is_zero(u) || huint6144_t_is_zero(v))
        {
            return false;
        }
        if(++steps>limit)
        {
            return false;
        }
    }
    if(huint6144_t_is_one(u))
    {
        huint6144_copy(result,x1);
    }
    else if(huint6144_t_is_one(v))
    {
        huint6144_copy(result,x2);
    }
    else
    {
        return false;
    }
    return true;
}

static bool hrsa3072_mod_inverse_general(const huint6144_t *modulus,const huint6144_t *value,huint6144_t *result,
    huint6144_t *block_a,huint6144_t *block_b,huint6144_t *block_c,huint6144_t *block_d,
    huint6144_t *block_e,huint6144_t *block_f,huint6144_t *block_g)
{
    if((modulus==NULL) || (value==NULL) || (result==NULL) || (block_a==NULL) || (block_b==NULL)
            || (block_c==NULL) || (block_d==NULL) || (block_e==NULL) || (block_f==NULL) || (block_g==NULL))
    {
        return false;
    }
    if(huint6144_t_is_zero(value) || huint6144_t_is_zero(modulus) || huint6144_t_is_one(modulus))
    {
        return false;
    }
    huint6144_t div_state[3];
    memset(div_state,0,sizeof(div_state));
    huint6144_t *old_r=block_a;
    huint6144_t *r=block_b;
    huint6144_t *old_s=block_c;
    huint6144_t *s=block_d;
    huint6144_copy(old_r,modulus);
    huint6144_copy(r,value);
    huint6144_load_uint32(old_s,0);
    huint6144_load_uint32(s,1);
    const size_t limit=(size_t)HUINT6144_BITS_COUNT*8+128;
    size_t steps=0;
    bool ret=false;
    while(!huint6144_t_is_zero(r))
    {
        if(huint6144_t_is_one(old_r))
        {
            huint6144_copy(result,old_s);
            ret=true;
            goto done;
        }
        huint6144_div(&div_state[0],&div_state[1],&div_state[2],block_e,old_r,r);
        huint6144_copy(old_r,r);
        huint6144_copy(r,&div_state[0]);
        huint6144_mul(block_f,block_g,block_e,s);
        huint6144_div(&div_state[0],&div_state[1],&div_state[2],block_f,block_g,modulus);
        if(huint6144_compare(old_s,&div_state[0])>=0)
        {
            huint6144_sub(block_g,old_s,&div_state[0]);
        }
        else
        {
            huint6144_sub(block_f,&div_state[0],old_s);
            huint6144_sub(block_g,modulus,block_f);
        }
        huint6144_copy(old_s,s);
        huint6144_copy(s,block_g);
        if(++steps>limit)
        {
            goto done;
        }
    }
    if(huint6144_t_is_one(old_r))
    {
        huint6144_copy(result,old_s);
        ret=true;
    }
done:
    hsecure_zero(div_state,sizeof(div_state));
    return ret;
}

static bool hrsa3072_encipher_blinded(hrsa3072_context_t *ctx,hrsa3072_cipher_message_t cipher_message,
    const hrsa3072_data_block_t data_block,const hrsa3072_private_key_t *key)
{
    bool ret=false;
    huint6144_t n_wide;
    huint6144_t d_wide;
    uint8_t r_bytes[sizeof(key->n)];
    memset(r_bytes,0,sizeof(r_bytes));
    huint6144_load_uint32(&n_wide,0);
    huint6144_load_uint32(&d_wide,0);
    memcpy(&n_wide,&key->n,sizeof(key->n));
    memcpy(&d_wide,&key->d,sizeof(key->d));
    size_t n_bits=HUINT6144_BITS_COUNT-huint6144_clz(&n_wide);
    if((n_bits==0) || (n_bits>(sizeof(key->n)*8)))
    {
        goto cleanup;
    }
    size_t n_bytes=(n_bits+7)/8;
    bool inv_ok=false;
    for(size_t attempt=0; attempt<HRSA3072_BLIND_RANDOM_ATTEMPTS; attempt++)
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
        huint6144_load_uint32(&ctx->state.state[7],0);
        huint6144_load_be(&ctx->state.state[7],r_bytes,n_bytes);
        if(huint6144_t_is_zero(&ctx->state.state[7]) || huint6144_t_is_one(&ctx->state.state[7])
                || (huint6144_compare(&ctx->state.state[7],&n_wide)>=0))
        {
            continue;
        }
        huint6144_power_mod_with_external_state(&ctx->state,&ctx->state.state[4],&ctx->state.state[7],&d_wide,&n_wide);
        if(huint6144_bit(&n_wide,0))
        {
            inv_ok=hrsa3072_mod_inverse_odd(&n_wide,&ctx->state.state[7],&ctx->state.state[6],
                &ctx->state.state[0],&ctx->state.state[1],&ctx->state.state[2],&ctx->state.state[3],&ctx->state.state[5]);
        }
        else
        {
            inv_ok=hrsa3072_mod_inverse_general(&n_wide,&ctx->state.state[7],&ctx->state.state[6],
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
    huint6144_load_uint32(&ctx->state.state[7],0);
    huint6144_load_be(&ctx->state.state[7],data_block,sizeof(hrsa3072_data_block_t));
    huint6144_mul(&ctx->state.state[0],&ctx->state.state[1],&ctx->state.state[7],&ctx->state.state[6]);
    huint6144_div(&ctx->state.state[2],&ctx->state.state[3],&ctx->state.state[5],&ctx->state.state[7],&ctx->state.state[1],&n_wide);
    huint6144_copy(&ctx->state.state[7],&ctx->state.state[2]);
    huint6144_power_mod_with_external_state(&ctx->state,&ctx->state.state[5],&ctx->state.state[7],&d_wide,&n_wide);
    huint6144_mul(&ctx->state.state[0],&ctx->state.state[1],&ctx->state.state[5],&ctx->state.state[4]);
    huint6144_div(&ctx->state.state[2],&ctx->state.state[3],&ctx->state.state[6],&ctx->state.state[7],&ctx->state.state[1],&n_wide);
    huint6144_store_be(&ctx->state.state[2],cipher_message,sizeof(hrsa3072_cipher_message_t));
    ret=true;
cleanup:
    hsecure_zero(&n_wide,sizeof(n_wide));
    hsecure_zero(&d_wide,sizeof(d_wide));
    hsecure_zero(r_bytes,sizeof(r_bytes));
    hsecure_zero(&ctx->state,sizeof(ctx->state));
    return ret;
}
#endif

bool hrsa3072_encipher(hrsa3072_context_t *ctx,hrsa3072_cipher_message_t cipher_message,const hrsa3072_data_block_t data_block,const hrsa3072_private_key_t *key)
{
    if(ctx==NULL || cipher_message==NULL || data_block==NULL || key == NULL || !hrsa3072_private_key_is_ok(key))
    {
        return false;
    }

#if HRSA_BLINDING
    return hrsa3072_encipher_blinded(ctx,cipher_message,data_block,key);
#else
    huint6144_load_be(&ctx->state.state[5],data_block,sizeof(hrsa3072_data_block_t));
    huint6144_load_uint32(&ctx->state.state[6],0);
    memcpy(&ctx->state.state[6],&key->d,sizeof(key->d));
    huint6144_load_uint32(&ctx->state.state[7],0);
    memcpy(&ctx->state.state[7],&key->n,sizeof(key->n));
    huint6144_power_mod_with_external_state(&ctx->state,&ctx->state.state[4],&ctx->state.state[5],&ctx->state.state[6],&ctx->state.state[7]);
    huint6144_store_be(&ctx->state.state[4],cipher_message,sizeof(hrsa3072_cipher_message_t));

    return true;
#endif
}

bool hrsa3072_decipher(hrsa3072_context_t *ctx,hrsa3072_data_block_t data_block,const hrsa3072_cipher_message_t cipher_message,const hrsa3072_public_key_t *key)
{
    if(ctx==NULL || cipher_message==NULL || data_block==NULL || key == NULL || !hrsa3072_public_key_is_ok(key))
    {
        return false;
    }

    huint6144_load_be(&ctx->state.state[5],cipher_message,sizeof(hrsa3072_cipher_message_t));
    huint6144_load_uint32(&ctx->state.state[6],0);
    memcpy(&ctx->state.state[6],&key->e,sizeof(key->e));
    huint6144_load_uint32(&ctx->state.state[7],0);
    memcpy(&ctx->state.state[7],&key->n,sizeof(key->n));
    if(huint6144_compare(&ctx->state.state[5],&ctx->state.state[7])>=0)
    {
        return false;
    }
    huint6144_power_mod_with_external_state(&ctx->state,&ctx->state.state[4],&ctx->state.state[5],&ctx->state.state[6],&ctx->state.state[7]);
    huint6144_store_be(&ctx->state.state[4],data_block,sizeof(hrsa3072_data_block_t));

    return true;
}
