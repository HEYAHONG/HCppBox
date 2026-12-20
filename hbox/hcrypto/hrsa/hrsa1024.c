/***************************************************************
 * Name:      hrsa1024.c
 * Purpose:   实现hrsa1024接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2025-08-21
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hrsa1024.h"
#include "../hasn1.h"
#if HRSA_BLINDING
#include "../hsecurezero.h"
#include "hdefaults.h"
#endif

void hrsa1024_public_key_load_n(hrsa1024_public_key_t *key,const uint8_t *bytes,size_t bytes_len)
{
    if(key==NULL || bytes==NULL)
    {
        return;
    }
    huint1024_load_be((huint1024_t *)&key->n,bytes,bytes_len);
}
void hrsa1024_public_key_store_n(uint8_t *bytes,size_t bytes_len,const hrsa1024_public_key_t *key)
{
    if(key==NULL || bytes==NULL)
    {
        return;
    }
    huint1024_store_be((huint1024_t *)&key->n,bytes,bytes_len);
}
void hrsa1024_public_key_load_e(hrsa1024_public_key_t *key,const uint8_t *bytes,size_t bytes_len)
{
    if(key==NULL || bytes==NULL)
    {
        return;
    }
    huint1024_load_be((huint1024_t *)&key->e,bytes,bytes_len);
}
void hrsa1024_public_key_store_e(uint8_t *bytes,size_t bytes_len,const hrsa1024_public_key_t *key)
{
    if(key==NULL || bytes==NULL)
    {
        return;
    }
    huint1024_store_be((huint1024_t *)&key->e,bytes,bytes_len);
}

bool hrsa1024_public_key_is_ok(const hrsa1024_public_key_t *key)
{
    bool ret=false;
    if(key!=NULL)
    {
        ret=(!huint1024_t_is_zero(&key->e) && !huint1024_t_is_zero(&key->n));
    }
    return ret;
}

/*
 * RSAPublicKey ::= SEQUENCE {
 * modulus INTEGER, -- n
 * publicExponent INTEGER -- e }
 */
static void hrsa1024_public_key_load_from_asn1_public_key_hasn1_ber_parse_callback(void *usr,size_t depth,size_t index,const hasn1_ber_type_t *type,const hasn1_ber_value_t *value)
{
    (void)depth;
    hrsa1024_public_key_t *key=(hrsa1024_public_key_t *)usr;
    if(hasn1_ber_type_p_c_get(type)==HASN1_BER_TYPE_PRIMITIVE && hasn1_ber_type_tag_get(type)==HASN1_BER_TYPE_TAG_INTEGER)
    {
        switch(index)
        {
        case 0:
        {
            hrsa1024_public_key_load_n(key,value->value,value->length);
        }
        break;
        case 1:
        {
            hrsa1024_public_key_load_e(key,value->value,value->length);
        }
        break;
        default:
        {

        }
        break;
        }
    }
}
bool hrsa1024_public_key_load_from_asn1_public_key(hrsa1024_public_key_t *key,const uint8_t *asn1_bytes,size_t bytes_len)
{
    if(key==NULL)
    {
        return false;
    }

    return hasn1_ber_parse(hrsa1024_public_key_load_from_asn1_public_key_hasn1_ber_parse_callback,key,0,asn1_bytes,bytes_len);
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
static void hrsa1024_public_key_load_from_asn1_private_key_hasn1_ber_parse_callback(void *usr,size_t depth,size_t index,const hasn1_ber_type_t *type,const hasn1_ber_value_t *value)
{
    (void)depth;
    hrsa1024_public_key_t *key=(hrsa1024_public_key_t *)usr;
    if(hasn1_ber_type_p_c_get(type)==HASN1_BER_TYPE_PRIMITIVE && hasn1_ber_type_tag_get(type)==HASN1_BER_TYPE_TAG_INTEGER)
    {
        switch(index)
        {
        case 1:
        {
            hrsa1024_public_key_load_n(key,value->value,value->length);
        }
        break;
        case 2:
        {
            hrsa1024_public_key_load_e(key,value->value,value->length);
        }
        break;
        default:
        {

        }
        break;
        }
    }
}
bool hrsa1024_public_key_load_from_asn1_private_key(hrsa1024_public_key_t *key,const uint8_t *asn1_bytes,size_t bytes_len)
{
    if(key==NULL)
    {
        return false;
    }

    return hasn1_ber_parse(hrsa1024_public_key_load_from_asn1_private_key_hasn1_ber_parse_callback,key,0,asn1_bytes,bytes_len);
}

void hrsa1024_private_key_load_n(hrsa1024_private_key_t *key,const uint8_t *bytes,size_t bytes_len)
{
    if(key==NULL || bytes==NULL)
    {
        return;
    }
    huint1024_load_be((huint1024_t *)&key->n,bytes,bytes_len);
}
void hrsa1024_private_key_store_n(uint8_t *bytes,size_t bytes_len,const hrsa1024_private_key_t *key)
{
    if(key==NULL || bytes==NULL)
    {
        return;
    }
    huint1024_store_be((huint1024_t *)&key->n,bytes,bytes_len);
}
void hrsa1024_private_key_load_d(hrsa1024_private_key_t *key,const uint8_t *bytes,size_t bytes_len)
{
    if(key==NULL || bytes==NULL)
    {
        return;
    }
    huint1024_load_be((huint1024_t *)&key->d,bytes,bytes_len);
}
void hrsa1024_private_key_store_d(uint8_t *bytes,size_t bytes_len,const hrsa1024_private_key_t *key)
{
    if(key==NULL || bytes==NULL)
    {
        return;
    }
    huint1024_store_be((huint1024_t *)&key->d,bytes,bytes_len);
}
bool hrsa1024_private_key_is_ok(const hrsa1024_private_key_t *key)
{
    bool ret=false;
    if(key!=NULL)
    {
        ret=(!huint1024_t_is_zero(&key->d) && !huint1024_t_is_zero(&key->n));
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
static void hrsa1024_private_key_load_from_asn1_private_key_hasn1_ber_parse_callback(void *usr,size_t depth,size_t index,const hasn1_ber_type_t *type,const hasn1_ber_value_t *value)
{
    (void)depth;
    hrsa1024_private_key_t *key=(hrsa1024_private_key_t *)usr;
    if(hasn1_ber_type_p_c_get(type)==HASN1_BER_TYPE_PRIMITIVE && hasn1_ber_type_tag_get(type)==HASN1_BER_TYPE_TAG_INTEGER)
    {
        switch(index)
        {
        case 1:
        {
            hrsa1024_private_key_load_n(key,value->value,value->length);
        }
        break;
        case 3:
        {
            hrsa1024_private_key_load_d(key,value->value,value->length);
        }
        break;
        default:
        {

        }
        break;
        }
    }
}

bool hrsa1024_private_key_load_from_asn1_private_key(hrsa1024_private_key_t *key,const uint8_t *asn1_bytes,size_t bytes_len)
{
    if(key==NULL)
    {
        return false;
    }

    return hasn1_ber_parse(hrsa1024_private_key_load_from_asn1_private_key_hasn1_ber_parse_callback,key,0,asn1_bytes,bytes_len);
}

#if HRSA_BLINDING
#define HRSA1024_BLIND_RANDOM_ATTEMPTS ((size_t)128)

static bool hrsa1024_mod_inverse_odd(const huint2048_t *modulus,const huint2048_t *value,huint2048_t *result,
    huint2048_t *u,huint2048_t *v,huint2048_t *x1,huint2048_t *x2,huint2048_t *tmp)
{
    if((modulus==NULL) || (value==NULL) || (result==NULL) || (u==NULL) || (v==NULL)
            || (x1==NULL) || (x2==NULL) || (tmp==NULL))
    {
        return false;
    }
    if(huint2048_t_is_zero(value))
    {
        return false;
    }
    huint2048_copy(u,value);
    huint2048_copy(v,modulus);
    huint2048_load_uint32(x1,1);
    huint2048_load_uint32(x2,0);
    const size_t limit=(size_t)HUINT2048_BITS_COUNT*8+128;
    size_t steps=0;
    while(!huint2048_t_is_one(u) && !huint2048_t_is_one(v))
    {
        while(!huint2048_bit(u,0))
        {
            if(huint2048_t_is_zero(u))
            {
                return false;
            }
            huint2048_right_shift(u,u,1);
            if(!huint2048_bit(x1,0))
            {
                huint2048_right_shift(x1,x1,1);
            }
            else
            {
                huint2048_right_shift(tmp,modulus,1);
                huint2048_right_shift(x1,x1,1);
                huint2048_add(x1,x1,tmp);
                huint2048_load_uint32(tmp,1);
                huint2048_add(x1,x1,tmp);
            }
            if(++steps>limit)
            {
                return false;
            }
        }
        while(!huint2048_bit(v,0))
        {
            if(huint2048_t_is_zero(v))
            {
                return false;
            }
            huint2048_right_shift(v,v,1);
            if(!huint2048_bit(x2,0))
            {
                huint2048_right_shift(x2,x2,1);
            }
            else
            {
                huint2048_right_shift(tmp,modulus,1);
                huint2048_right_shift(x2,x2,1);
                huint2048_add(x2,x2,tmp);
                huint2048_load_uint32(tmp,1);
                huint2048_add(x2,x2,tmp);
            }
            if(++steps>limit)
            {
                return false;
            }
        }
        if(huint2048_compare(u,v)>=0)
        {
            huint2048_sub(tmp,u,v);
            huint2048_copy(u,tmp);
            if(huint2048_compare(x1,x2)>=0)
            {
                huint2048_sub(tmp,x1,x2);
                huint2048_copy(x1,tmp);
            }
            else
            {
                huint2048_sub(tmp,x2,x1);
                huint2048_sub(x1,modulus,tmp);
            }
        }
        else
        {
            huint2048_sub(tmp,v,u);
            huint2048_copy(v,tmp);
            if(huint2048_compare(x2,x1)>=0)
            {
                huint2048_sub(tmp,x2,x1);
                huint2048_copy(x2,tmp);
            }
            else
            {
                huint2048_sub(tmp,x1,x2);
                huint2048_sub(x2,modulus,tmp);
            }
        }
        if(huint2048_t_is_zero(u) || huint2048_t_is_zero(v))
        {
            return false;
        }
        if(++steps>limit)
        {
            return false;
        }
    }
    if(huint2048_t_is_one(u))
    {
        huint2048_copy(result,x1);
    }
    else if(huint2048_t_is_one(v))
    {
        huint2048_copy(result,x2);
    }
    else
    {
        return false;
    }
    return true;
}

static bool hrsa1024_mod_inverse_general(const huint2048_t *modulus,const huint2048_t *value,huint2048_t *result,
    huint2048_t *block_a,huint2048_t *block_b,huint2048_t *block_c,huint2048_t *block_d,
    huint2048_t *block_e,huint2048_t *block_f,huint2048_t *block_g)
{
    if((modulus==NULL) || (value==NULL) || (result==NULL) || (block_a==NULL) || (block_b==NULL)
            || (block_c==NULL) || (block_d==NULL) || (block_e==NULL) || (block_f==NULL) || (block_g==NULL))
    {
        return false;
    }
    if(huint2048_t_is_zero(value) || huint2048_t_is_zero(modulus) || huint2048_t_is_one(modulus))
    {
        return false;
    }
    huint2048_t div_state[3];
    memset(div_state,0,sizeof(div_state));
    huint2048_t *old_r=block_a;
    huint2048_t *r=block_b;
    huint2048_t *old_s=block_c;
    huint2048_t *s=block_d;
    huint2048_copy(old_r,modulus);
    huint2048_copy(r,value);
    huint2048_load_uint32(old_s,0);
    huint2048_load_uint32(s,1);
    const size_t limit=(size_t)HUINT2048_BITS_COUNT*8+128;
    size_t steps=0;
    bool ret=false;
    while(!huint2048_t_is_zero(r))
    {
        if(huint2048_t_is_one(old_r))
        {
            huint2048_copy(result,old_s);
            ret=true;
            goto done;
        }
        huint2048_div(&div_state[0],&div_state[1],&div_state[2],block_e,old_r,r);
        huint2048_copy(old_r,r);
        huint2048_copy(r,&div_state[0]);
        huint2048_mul(block_f,block_g,block_e,s);
        huint2048_div(&div_state[0],&div_state[1],&div_state[2],block_f,block_g,modulus);
        if(huint2048_compare(old_s,&div_state[0])>=0)
        {
            huint2048_sub(block_g,old_s,&div_state[0]);
        }
        else
        {
            huint2048_sub(block_f,&div_state[0],old_s);
            huint2048_sub(block_g,modulus,block_f);
        }
        huint2048_copy(old_s,s);
        huint2048_copy(s,block_g);
        if(++steps>limit)
        {
            goto done;
        }
    }
    if(huint2048_t_is_one(old_r))
    {
        huint2048_copy(result,old_s);
        ret=true;
    }
done:
    hsecure_zero(div_state,sizeof(div_state));
    return ret;
}

static bool hrsa1024_encipher_blinded(hrsa1024_context_t *ctx,hrsa1024_cipher_message_t cipher_message,
    const hrsa1024_data_block_t data_block,const hrsa1024_private_key_t *key)
{
    bool ret=false;
    huint2048_t n_wide;
    huint2048_t d_wide;
    uint8_t r_bytes[sizeof(key->n)];
    memset(r_bytes,0,sizeof(r_bytes));
    huint2048_load_uint32(&n_wide,0);
    huint2048_load_uint32(&d_wide,0);
    memcpy(&n_wide,&key->n,sizeof(key->n));
    memcpy(&d_wide,&key->d,sizeof(key->d));
    size_t n_bits=HUINT2048_BITS_COUNT-huint2048_clz(&n_wide);
    if((n_bits==0) || (n_bits>(sizeof(key->n)*8)))
    {
        goto cleanup;
    }
    size_t n_bytes=(n_bits+7)/8;
    bool inv_ok=false;
    for(size_t attempt=0; attempt<HRSA1024_BLIND_RANDOM_ATTEMPTS; attempt++)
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
        huint2048_load_uint32(&ctx->state.state[7],0);
        huint2048_load_be(&ctx->state.state[7],r_bytes,n_bytes);
        if(huint2048_t_is_zero(&ctx->state.state[7]) || huint2048_t_is_one(&ctx->state.state[7])
                || (huint2048_compare(&ctx->state.state[7],&n_wide)>=0))
        {
            continue;
        }
        huint2048_power_mod_with_external_state(&ctx->state,&ctx->state.state[4],&ctx->state.state[7],&d_wide,&n_wide);
        if(huint2048_bit(&n_wide,0))
        {
            inv_ok=hrsa1024_mod_inverse_odd(&n_wide,&ctx->state.state[7],&ctx->state.state[6],
                &ctx->state.state[0],&ctx->state.state[1],&ctx->state.state[2],&ctx->state.state[3],&ctx->state.state[5]);
        }
        else
        {
            inv_ok=hrsa1024_mod_inverse_general(&n_wide,&ctx->state.state[7],&ctx->state.state[6],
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
    huint2048_load_uint32(&ctx->state.state[7],0);
    huint2048_load_be(&ctx->state.state[7],data_block,sizeof(hrsa1024_data_block_t));
    huint2048_mul(&ctx->state.state[0],&ctx->state.state[1],&ctx->state.state[7],&ctx->state.state[6]);
    huint2048_div(&ctx->state.state[2],&ctx->state.state[3],&ctx->state.state[5],&ctx->state.state[7],&ctx->state.state[1],&n_wide);
    huint2048_copy(&ctx->state.state[7],&ctx->state.state[2]);
    huint2048_power_mod_with_external_state(&ctx->state,&ctx->state.state[5],&ctx->state.state[7],&d_wide,&n_wide);
    huint2048_mul(&ctx->state.state[0],&ctx->state.state[1],&ctx->state.state[5],&ctx->state.state[4]);
    huint2048_div(&ctx->state.state[2],&ctx->state.state[3],&ctx->state.state[6],&ctx->state.state[7],&ctx->state.state[1],&n_wide);
    huint2048_store_be(&ctx->state.state[2],cipher_message,sizeof(hrsa1024_cipher_message_t));
    ret=true;
cleanup:
    hsecure_zero(&n_wide,sizeof(n_wide));
    hsecure_zero(&d_wide,sizeof(d_wide));
    hsecure_zero(r_bytes,sizeof(r_bytes));
    hsecure_zero(&ctx->state,sizeof(ctx->state));
    return ret;
}
#endif

bool hrsa1024_encipher(hrsa1024_context_t *ctx,hrsa1024_cipher_message_t cipher_message,const hrsa1024_data_block_t data_block,const hrsa1024_private_key_t *key)
{
    if(ctx==NULL || cipher_message==NULL || data_block==NULL || key == NULL || !hrsa1024_private_key_is_ok(key))
    {
        return false;
    }

#if HRSA_BLINDING
    return hrsa1024_encipher_blinded(ctx,cipher_message,data_block,key);
#else
    huint2048_load_be(&ctx->state.state[5],data_block,sizeof(hrsa1024_data_block_t));
    huint2048_load_uint32(&ctx->state.state[6],0);
    memcpy(&ctx->state.state[6],&key->d,sizeof(key->d));
    huint2048_load_uint32(&ctx->state.state[7],0);
    memcpy(&ctx->state.state[7],&key->n,sizeof(key->n));
    huint2048_power_mod_with_external_state(&ctx->state,&ctx->state.state[4],&ctx->state.state[5],&ctx->state.state[6],&ctx->state.state[7]);
    huint2048_store_be(&ctx->state.state[4],cipher_message,sizeof(hrsa1024_cipher_message_t));

    return true;
#endif
}

bool hrsa1024_decipher(hrsa1024_context_t *ctx,hrsa1024_data_block_t data_block,const hrsa1024_cipher_message_t cipher_message,const hrsa1024_public_key_t *key)
{
    if(ctx==NULL || cipher_message==NULL || data_block==NULL || key == NULL || !hrsa1024_public_key_is_ok(key))
    {
        return false;
    }

    huint2048_load_be(&ctx->state.state[5],cipher_message,sizeof(hrsa1024_cipher_message_t));
    huint2048_load_uint32(&ctx->state.state[6],0);
    memcpy(&ctx->state.state[6],&key->e,sizeof(key->e));
    huint2048_load_uint32(&ctx->state.state[7],0);
    memcpy(&ctx->state.state[7],&key->n,sizeof(key->n));
    if(huint2048_compare(&ctx->state.state[5],&ctx->state.state[7])>=0)
    {
        return false;
    }
    huint2048_power_mod_with_external_state(&ctx->state,&ctx->state.state[4],&ctx->state.state[5],&ctx->state.state[6],&ctx->state.state[7]);
    huint2048_store_be(&ctx->state.state[4],data_block,sizeof(hrsa1024_data_block_t));

    return true;
}
