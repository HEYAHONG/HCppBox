/*
 * FIPS 205 Section 5 WOTS+。
 */
#ifndef HSLHDSA_WOTS_C
#define HSLHDSA_WOTS_C
#include "../hsecurezero.h"
#include "internal.h"

static void hslhdsa_wots_bytes_to_nibbles(const uint8_t *input,size_t input_length,uint8_t *output)
{
    for(size_t i=0; i<input_length; i++)
    {
        *output++=(uint8_t)(input[i] >> 4);
        *output++=(uint8_t)(input[i] & 0x0F);
    }
}

static void hslhdsa_wots_checksum(const uint8_t *nibbles,size_t nibbles_length,uint8_t *output)
{
    uint16_t checksum=0;
    for(size_t i=0; i<nibbles_length; i++)
    {
        checksum=(uint16_t)(checksum+nibbles[i]);
    }
    checksum=(uint16_t)(0x0F*nibbles_length)-checksum;
    output[0]=(uint8_t)((checksum >> 8) & 0x0F);
    output[1]=(uint8_t)((checksum >> 4) & 0x0F);
    output[2]=(uint8_t)(checksum & 0x0F);
}

static void hslhdsa_wots_chain(hslhdsa_hash_ctx_t *hash,hslhdsa_adrs_t *adrs,const uint8_t *input,uint8_t start,uint8_t steps,uint8_t *output)
{
    const hslhdsa_params_t *params=hash->params;
    uint8_t value[HSLHDSA_MAX_N];
    memcpy(value,input,params->n);
    for(uint32_t j=start; j<(uint32_t)start+steps; j++)
    {
        hslhdsa_adrs_set_hash(adrs,j);
        hslhdsa_hash_f(hash,adrs,value,params->n,value);
    }
    memcpy(output,value,params->n);
    hsecure_zero(value,sizeof(value));
}

static void hslhdsa_wots_message_nibbles(const hslhdsa_params_t *params,const uint8_t *message,uint8_t *nibbles)
{
    size_t message_nibbles=2*params->n;
    hslhdsa_wots_bytes_to_nibbles(message,params->n,nibbles);
    hslhdsa_wots_checksum(nibbles,message_nibbles,nibbles+message_nibbles);
}

static void hslhdsa_wots_pk_gen(hslhdsa_hash_ctx_t *hash,hslhdsa_adrs_t *adrs,const uint8_t *sk_seed,uint8_t *public_key)
{
    const hslhdsa_params_t *params=hash->params;
    uint8_t chains[HSLHDSA_MAX_WOTS_PK_BYTES];
    uint8_t sk[HSLHDSA_MAX_N];
    hslhdsa_adrs_t sk_adrs=*adrs;
    hslhdsa_adrs_t pk_adrs;

    hslhdsa_adrs_set_type(&sk_adrs,HSLHDSA_ADRS_TYPE_WOTS_PRF);
    hslhdsa_adrs_copy_keypair(&sk_adrs,adrs);

    for(uint32_t i=0; i<params->wots_len; i++)
    {
        hslhdsa_adrs_set_chain(&sk_adrs,i);
        hslhdsa_hash_prf(hash,&sk_adrs,sk_seed,sk);
        hslhdsa_adrs_set_chain(adrs,i);
        hslhdsa_wots_chain(hash,adrs,sk,0,(uint8_t)(HSLHDSA_WOTS_W-1),chains+i*params->n);
    }

    pk_adrs=*adrs;
    hslhdsa_adrs_set_type(&pk_adrs,HSLHDSA_ADRS_TYPE_WOTS_PK);
    hslhdsa_adrs_copy_keypair(&pk_adrs,adrs);
    hslhdsa_hash_t(hash,&pk_adrs,chains,params->wots_len*params->n,public_key);

    hsecure_zero(chains,sizeof(chains));
    hsecure_zero(sk,sizeof(sk));
}

static void hslhdsa_wots_sign(hslhdsa_hash_ctx_t *hash,hslhdsa_adrs_t *adrs,const uint8_t *message,const uint8_t *sk_seed,uint8_t *signature)
{
    const hslhdsa_params_t *params=hash->params;
    uint8_t nibbles[HSLHDSA_MAX_WOTS_LEN];
    uint8_t sk[HSLHDSA_MAX_N];
    hslhdsa_adrs_t sk_adrs=*adrs;

    hslhdsa_wots_message_nibbles(params,message,nibbles);
    hslhdsa_adrs_set_type(&sk_adrs,HSLHDSA_ADRS_TYPE_WOTS_PRF);
    hslhdsa_adrs_copy_keypair(&sk_adrs,adrs);

    for(uint32_t i=0; i<params->wots_len; i++)
    {
        hslhdsa_adrs_set_chain(&sk_adrs,i);
        hslhdsa_hash_prf(hash,&sk_adrs,sk_seed,sk);
        hslhdsa_adrs_set_chain(adrs,i);
        hslhdsa_wots_chain(hash,adrs,sk,0,nibbles[i],signature+i*params->n);
    }

    hsecure_zero(nibbles,sizeof(nibbles));
    hsecure_zero(sk,sizeof(sk));
}

static void hslhdsa_wots_pk_from_sig(hslhdsa_hash_ctx_t *hash,hslhdsa_adrs_t *adrs,const uint8_t *signature,const uint8_t *message,uint8_t *public_key)
{
    const hslhdsa_params_t *params=hash->params;
    uint8_t nibbles[HSLHDSA_MAX_WOTS_LEN];
    uint8_t chains[HSLHDSA_MAX_WOTS_PK_BYTES];
    hslhdsa_adrs_t pk_adrs;

    hslhdsa_wots_message_nibbles(params,message,nibbles);

    for(uint32_t i=0; i<params->wots_len; i++)
    {
        hslhdsa_adrs_set_chain(adrs,i);
        hslhdsa_wots_chain(hash,adrs,signature+i*params->n,nibbles[i],(uint8_t)((HSLHDSA_WOTS_W-1)-nibbles[i]),chains+i*params->n);
    }

    pk_adrs=*adrs;
    hslhdsa_adrs_set_type(&pk_adrs,HSLHDSA_ADRS_TYPE_WOTS_PK);
    hslhdsa_adrs_copy_keypair(&pk_adrs,adrs);
    hslhdsa_hash_t(hash,&pk_adrs,chains,params->wots_len*params->n,public_key);

    hsecure_zero(nibbles,sizeof(nibbles));
    hsecure_zero(chains,sizeof(chains));
}

#endif /* HSLHDSA_WOTS_C */
