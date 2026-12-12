/***************************************************************
 * Name:      hrsa_key.c
 * Purpose:   实现RSA密钥结构接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hrsa_key.h"

size_t hrsa_key_bits(const hrsa_key_t *key)
{
    if((key==NULL) || (key->n_length==0) || (key->n_length>HRSA_KEY_MAX_BYTES))
    {
        return 0;
    }
    size_t offset=0;
    while((offset<key->n_length) && (key->n[offset]==0))
    {
        offset++;
    }
    size_t length=key->n_length-offset;
    if((length==128) || (length==256) || (length==384) || (length==512))
    {
        return length*8;
    }
    return 0;
}

bool hrsa_key_public_is_ok(const hrsa_key_t *key)
{
    if((key==NULL) || (hrsa_key_bits(key)==0))
    {
        return false;
    }
    return (key->e_length>0) && (key->e_length<=HRSA_KEY_MAX_BYTES);
}

bool hrsa_key_private_is_ok(const hrsa_key_t *key)
{
    if((key==NULL) || (hrsa_key_bits(key)==0))
    {
        return false;
    }
    return (key->d_length>0) && (key->d_length<=HRSA_KEY_MAX_BYTES);
}
