/*
 * FIPS 205 Section 4.3/11.2 地址(ADRS)编解码。
 */
#ifndef HSLHDSA_ADRS_C
#define HSLHDSA_ADRS_C
#include "internal.h"

static void hslhdsa_store_u32_be(uint8_t *output,uint32_t value)
{
    output[0]=(uint8_t)(value >> 24);
    output[1]=(uint8_t)(value >> 16);
    output[2]=(uint8_t)(value >> 8);
    output[3]=(uint8_t)value;
}

static void hslhdsa_store_u64_be(uint8_t *output,uint64_t value)
{
    hslhdsa_store_u32_be(output,(uint32_t)(value >> 32));
    hslhdsa_store_u32_be(output+4,(uint32_t)value);
}

static void hslhdsa_adrs_init(hslhdsa_adrs_t *adrs,bool compressed)
{
    memset(adrs,0,sizeof(*adrs));
    adrs->compressed=compressed;
}

static size_t hslhdsa_adrs_length(const hslhdsa_adrs_t *adrs)
{
    return adrs->compressed?HSLHDSA_COMPRESSED_ADRS_BYTES:HSLHDSA_ADRS_BYTES;
}

static void hslhdsa_adrs_set_layer(hslhdsa_adrs_t *adrs,uint32_t layer)
{
    if(adrs->compressed)
    {
        adrs->bytes[0]=(uint8_t)layer;
    }
    else
    {
        hslhdsa_store_u32_be(adrs->bytes,layer);
    }
}

static void hslhdsa_adrs_set_tree(hslhdsa_adrs_t *adrs,uint64_t tree)
{
    if(adrs->compressed)
    {
        hslhdsa_store_u64_be(adrs->bytes+1,tree);
    }
    else
    {
        /*
         * 未压缩地址的树地址字段为12字节,64位树标识放在其后8字节。
         */
        hslhdsa_store_u64_be(adrs->bytes+8,tree);
    }
}

static void hslhdsa_adrs_set_type(hslhdsa_adrs_t *adrs,uint32_t type)
{
    if(adrs->compressed)
    {
        adrs->bytes[9]=(uint8_t)type;
        memset(adrs->bytes+10,0,HSLHDSA_COMPRESSED_ADRS_BYTES-10);
    }
    else
    {
        hslhdsa_store_u32_be(adrs->bytes+16,type);
        memset(adrs->bytes+20,0,HSLHDSA_ADRS_BYTES-20);
    }
}

static void hslhdsa_adrs_set_keypair(hslhdsa_adrs_t *adrs,uint32_t keypair)
{
    hslhdsa_store_u32_be(adrs->bytes+(adrs->compressed?10:20),keypair);
}

static void hslhdsa_adrs_copy_keypair(hslhdsa_adrs_t *destination,const hslhdsa_adrs_t *source)
{
    size_t offset=destination->compressed?10:20;
    memcpy(destination->bytes+offset,source->bytes+(source->compressed?10:20),4);
}

static void hslhdsa_adrs_set_chain(hslhdsa_adrs_t *adrs,uint32_t chain)
{
    hslhdsa_store_u32_be(adrs->bytes+(adrs->compressed?14:24),chain);
}

static void hslhdsa_adrs_set_tree_height(hslhdsa_adrs_t *adrs,uint32_t height)
{
    hslhdsa_adrs_set_chain(adrs,height);
}

static void hslhdsa_adrs_set_hash(hslhdsa_adrs_t *adrs,uint32_t hash)
{
    hslhdsa_store_u32_be(adrs->bytes+(adrs->compressed?18:28),hash);
}

static void hslhdsa_adrs_set_tree_index(hslhdsa_adrs_t *adrs,uint32_t index)
{
    hslhdsa_adrs_set_hash(adrs,index);
}

#endif /* HSLHDSA_ADRS_C */
