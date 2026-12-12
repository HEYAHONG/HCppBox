/*
 * ML-DSA公钥、私钥与签名编码(FIPS 204 raw格式)。
 */
#ifndef HMLDSA_PACKING_C
#define HMLDSA_PACKING_C
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include "params.h"
#include "polyvec.c"

static void hmldsa_pack_pk(uint8_t *public_key,const uint8_t rho[32],const hmldsa_polyveck_t *t1,const hmldsa_params_t *params)
{
    memcpy(public_key,rho,HMLDSA_SEED_BYTES);
    for(int i=0; i<params->k; i++)
    {
        hmldsa_polyt1_pack(public_key+HMLDSA_SEED_BYTES+(size_t)i*HMLDSA_POLYT1_BYTES,&t1->vec[i]);
    }
}

static void hmldsa_unpack_pk(uint8_t rho[32],hmldsa_polyveck_t *t1,const uint8_t *public_key,const hmldsa_params_t *params)
{
    memcpy(rho,public_key,HMLDSA_SEED_BYTES);
    for(int i=0; i<params->k; i++)
    {
        hmldsa_polyt1_unpack(&t1->vec[i],public_key+HMLDSA_SEED_BYTES+(size_t)i*HMLDSA_POLYT1_BYTES);
    }
}

static void hmldsa_pack_sk(uint8_t *secret_key,const uint8_t rho[32],const uint8_t key[32],const uint8_t tr[64],const hmldsa_polyveck_t *t0,const hmldsa_polyvecl_t *s1,const hmldsa_polyveck_t *s2,const hmldsa_params_t *params)
{
    uint8_t *cursor=secret_key;

    memcpy(cursor,rho,HMLDSA_SEED_BYTES);
    cursor+=HMLDSA_SEED_BYTES;
    memcpy(cursor,key,HMLDSA_SEED_BYTES);
    cursor+=HMLDSA_SEED_BYTES;
    memcpy(cursor,tr,HMLDSA_TR_BYTES);
    cursor+=HMLDSA_TR_BYTES;

    for(int i=0; i<params->l; i++)
    {
        hmldsa_polyeta_pack(cursor+(size_t)i*params->polyeta_bytes,&s1->vec[i],params->eta);
    }
    cursor+=(size_t)params->l*params->polyeta_bytes;

    for(int i=0; i<params->k; i++)
    {
        hmldsa_polyeta_pack(cursor+(size_t)i*params->polyeta_bytes,&s2->vec[i],params->eta);
    }
    cursor+=(size_t)params->k*params->polyeta_bytes;

    for(int i=0; i<params->k; i++)
    {
        hmldsa_polyt0_pack(cursor+(size_t)i*HMLDSA_POLYT0_BYTES,&t0->vec[i]);
    }
}

static void hmldsa_unpack_sk(uint8_t rho[32],uint8_t key[32],uint8_t tr[64],hmldsa_polyveck_t *t0,hmldsa_polyvecl_t *s1,hmldsa_polyveck_t *s2,const uint8_t *secret_key,const hmldsa_params_t *params)
{
    const uint8_t *cursor=secret_key;

    memcpy(rho,cursor,HMLDSA_SEED_BYTES);
    cursor+=HMLDSA_SEED_BYTES;
    memcpy(key,cursor,HMLDSA_SEED_BYTES);
    cursor+=HMLDSA_SEED_BYTES;
    memcpy(tr,cursor,HMLDSA_TR_BYTES);
    cursor+=HMLDSA_TR_BYTES;

    for(int i=0; i<params->l; i++)
    {
        hmldsa_polyeta_unpack(&s1->vec[i],cursor+(size_t)i*params->polyeta_bytes,params->eta);
    }
    cursor+=(size_t)params->l*params->polyeta_bytes;

    for(int i=0; i<params->k; i++)
    {
        hmldsa_polyeta_unpack(&s2->vec[i],cursor+(size_t)i*params->polyeta_bytes,params->eta);
    }
    cursor+=(size_t)params->k*params->polyeta_bytes;

    for(int i=0; i<params->k; i++)
    {
        hmldsa_polyt0_unpack(&t0->vec[i],cursor+(size_t)i*HMLDSA_POLYT0_BYTES);
    }
}

static void hmldsa_pack_sig(uint8_t *signature,const uint8_t *ctilde,const hmldsa_polyvecl_t *z,const hmldsa_polyveck_t *hint,const hmldsa_params_t *params)
{
    uint8_t *cursor=signature;
    unsigned int written=0;

    memcpy(cursor,ctilde,params->ctilde_bytes);
    cursor+=params->ctilde_bytes;

    for(int i=0; i<params->l; i++)
    {
        hmldsa_polyz_pack(cursor+(size_t)i*params->polyz_bytes,&z->vec[i],params->gamma1);
    }
    cursor+=(size_t)params->l*params->polyz_bytes;

    memset(cursor,0,(size_t)params->omega+(size_t)params->k);
    for(int i=0; i<params->k; i++)
    {
        for(size_t j=0; j<HMLDSA_N; j++)
        {
            if(hint->vec[i].coeffs[j]!=0)
            {
                if(written<(unsigned int)params->omega)
                {
                    cursor[written++]=(uint8_t)j;
                }
            }
        }
        cursor[params->omega+i]=(uint8_t)written;
    }
}

static bool hmldsa_unpack_sig(uint8_t *ctilde,hmldsa_polyvecl_t *z,hmldsa_polyveck_t *hint,const uint8_t *signature,const hmldsa_params_t *params)
{
    const uint8_t *cursor=signature;
    unsigned int previous=0;

    memcpy(ctilde,cursor,params->ctilde_bytes);
    cursor+=params->ctilde_bytes;

    for(int i=0; i<params->l; i++)
    {
        hmldsa_polyz_unpack(&z->vec[i],cursor+(size_t)i*params->polyz_bytes,params->gamma1);
    }
    cursor+=(size_t)params->l*params->polyz_bytes;

    memset(hint,0,sizeof(*hint));
    for(int i=0; i<params->k; i++)
    {
        unsigned int current=cursor[params->omega+i];
        if((current<previous) || (current>(unsigned int)params->omega))
        {
            return false;
        }
        for(unsigned int j=previous; j<current; j++)
        {
            uint8_t index=cursor[j];
            if((j>previous) && (index<=cursor[j-1]))
            {
                return false;
            }
            hint->vec[i].coeffs[index]=1;
        }
        previous=current;
    }
    for(unsigned int j=previous; j<(unsigned int)params->omega; j++)
    {
        if(cursor[j]!=0)
        {
            return false;
        }
    }
    return true;
}

#endif /* HMLDSA_PACKING_C */
