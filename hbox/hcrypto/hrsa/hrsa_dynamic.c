/***************************************************************
 * Name:      hrsa_dynamic.c
 * Purpose:   实现hrsa动态大数接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-14
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hrsa_dynamic.h"
#include "../hasn1.h"
#include "../hsecurezero.h"
#include "string.h"

#define HRSA_DYNAMIC_MAGIC_PUBLIC       ((size_t)0x4852504BU)
#define HRSA_DYNAMIC_MAGIC_PRIVATE      ((size_t)0x48525056U)
#define HRSA_DYNAMIC_MAGIC_PRIVATE_CRT  ((size_t)0x48524354U)
#define HRSA_DYNAMIC_MAGIC_CONTEXT      ((size_t)0x48524358U)

#define HRSA_DYNAMIC_PUBLIC_BLOCKS      ((size_t)2)
#define HRSA_DYNAMIC_PRIVATE_BLOCKS     ((size_t)2)
#define HRSA_DYNAMIC_PRIVATE_CRT_FIELDS ((size_t)8)
#define HRSA_DYNAMIC_PRIVATE_CRT_SCRATCH ((size_t)2)
#define HRSA_DYNAMIC_PRIVATE_CRT_BLOCKS (HRSA_DYNAMIC_PRIVATE_CRT_FIELDS+HRSA_DYNAMIC_PRIVATE_CRT_SCRATCH)
#define HRSA_DYNAMIC_CONTEXT_BLOCKS     ((size_t)8)

#define HRSA_DYNAMIC_CRT_INDEX_N        ((size_t)0)
#define HRSA_DYNAMIC_CRT_INDEX_E        ((size_t)1)
#define HRSA_DYNAMIC_CRT_INDEX_D        ((size_t)2)
#define HRSA_DYNAMIC_CRT_INDEX_P        ((size_t)3)
#define HRSA_DYNAMIC_CRT_INDEX_Q        ((size_t)4)
#define HRSA_DYNAMIC_CRT_INDEX_DP       ((size_t)5)
#define HRSA_DYNAMIC_CRT_INDEX_DQ       ((size_t)6)
#define HRSA_DYNAMIC_CRT_INDEX_QINV     ((size_t)7)
#define HRSA_DYNAMIC_CRT_INDEX_SCRATCH0 ((size_t)8)
#define HRSA_DYNAMIC_CRT_INDEX_SCRATCH1 ((size_t)9)

struct hrsa_dynamic_header
{
    size_t magic;
    size_t bits;
    size_t key_bytes;
    size_t block_size;
    size_t block_count;
    size_t size;
};

struct hrsa_public_key
{
    struct hrsa_dynamic_header header;
};

struct hrsa_private_key
{
    struct hrsa_dynamic_header header;
};

struct hrsa_private_key_crt
{
    struct hrsa_dynamic_header header;
};

struct hrsa_context
{
    struct hrsa_dynamic_header header;
};

struct hrsa_dynamic_header_align_probe
{
    char c;
    struct hrsa_dynamic_header header;
};

struct hrsa_dynamic_huint_align_probe
{
    char c;
    huintdynamic_t num;
};

static size_t hrsa_dynamic_alignment_internal(void)
{
    size_t header_align=offsetof(struct hrsa_dynamic_header_align_probe,header);
    size_t block_align=offsetof(struct hrsa_dynamic_huint_align_probe,num);
    if(header_align==0)
    {
        header_align=1;
    }
    if(block_align==0)
    {
        block_align=1;
    }
    return (header_align>block_align)?header_align:block_align;
}

static bool hrsa_dynamic_align_up(size_t value,size_t align,size_t *result)
{
    if((result==NULL) || (align==0) || (value>(SIZE_MAX-(align-1))))
    {
        return false;
    }
    size_t aligned=value+align-1;
    aligned-=aligned%align;
    *result=aligned;
    return true;
}

static size_t hrsa_dynamic_header_offset(void)
{
    size_t offset=0;
    size_t align=hrsa_dynamic_alignment_internal();
    if(!hrsa_dynamic_align_up(sizeof(struct hrsa_dynamic_header),align,&offset))
    {
        return 0;
    }
    return offset;
}

static bool hrsa_dynamic_expected_words(size_t bits,size_t *words_out)
{
    if((words_out==NULL) || (bits==0) || (hrsa_key_bytes(bits)==0))
    {
        return false;
    }
    size_t words=HUINTDYNAMIC_FIXED_WORDS;
    if(bits>(HUINTDYNAMIC_FIXED_WORDS*32))
    {
        if(bits>(SIZE_MAX-32))
        {
            return false;
        }
        size_t capacity_bits=bits+32;
        words=capacity_bits/32;
        if((capacity_bits%32)!=0)
        {
            words++;
        }
        if(words<HUINTDYNAMIC_FIXED_WORDS)
        {
            words=HUINTDYNAMIC_FIXED_WORDS;
        }
    }
    *words_out=words;
    return true;
}

static size_t hrsa_dynamic_object_size_internal(size_t bits,size_t block_count)
{
    if((bits==0) || (block_count==0) || (hrsa_key_bytes(bits)==0))
    {
        return 0;
    }
    size_t block_size=huintdynamic_size(bits);
    if(block_size==0)
    {
        return 0;
    }
    size_t align=hrsa_dynamic_alignment_internal();
    size_t offset=hrsa_dynamic_header_offset();
    if((align==0) || (offset==0))
    {
        return 0;
    }
    if(block_size>((SIZE_MAX-offset)/block_count))
    {
        return 0;
    }
    size_t total=offset+block_size*block_count;
    size_t aligned_total=0;
    if(!hrsa_dynamic_align_up(total,align,&aligned_total))
    {
        return 0;
    }
    return aligned_total;
}

static bool hrsa_dynamic_object_is_valid(const void *obj,size_t magic,size_t block_count)
{
    if(obj==NULL)
    {
        return false;
    }
    size_t align=hrsa_dynamic_alignment_internal();
    if((align==0) || (((uintptr_t)obj)%align)!=0)
    {
        return false;
    }
    const struct hrsa_dynamic_header *header=(const struct hrsa_dynamic_header *)obj;
    if((header->magic!=magic) || (header->bits==0) || (header->block_count!=block_count))
    {
        return false;
    }
    size_t key_bytes=hrsa_key_bytes(header->bits);
    if((key_bytes==0) || (header->key_bytes!=key_bytes))
    {
        return false;
    }
    size_t block_size=huintdynamic_size(header->bits);
    if((block_size==0) || (header->block_size!=block_size))
    {
        return false;
    }
    size_t size=hrsa_dynamic_object_size_internal(header->bits,block_count);
    if((size==0) || (header->size!=size))
    {
        return false;
    }
    size_t offset=hrsa_dynamic_header_offset();
    if(offset==0)
    {
        return false;
    }
    size_t expected_words=0;
    if(!hrsa_dynamic_expected_words(header->bits,&expected_words))
    {
        return false;
    }
    const uint8_t *base=(const uint8_t *)obj;
    for(size_t i=0; i<block_count; i++)
    {
        const huintdynamic_t *block=(const huintdynamic_t *)(const void *)(base+offset+i*block_size);
        if(huintdynamic_words_count(block)!=expected_words)
        {
            return false;
        }
    }
    return true;
}

static huintdynamic_t *hrsa_dynamic_block_mut(void *obj,size_t index)
{
    const struct hrsa_dynamic_header *header=(const struct hrsa_dynamic_header *)obj;
    size_t offset=hrsa_dynamic_header_offset();
    uint8_t *base=(uint8_t *)obj;
    return (huintdynamic_t *)(void *)(base+offset+index*header->block_size);
}

static const huintdynamic_t *hrsa_dynamic_block_const(const void *obj,size_t index)
{
    const struct hrsa_dynamic_header *header=(const struct hrsa_dynamic_header *)obj;
    size_t offset=hrsa_dynamic_header_offset();
    const uint8_t *base=(const uint8_t *)obj;
    return (const huintdynamic_t *)(const void *)(base+offset+index*header->block_size);
}

static void *hrsa_dynamic_init_common(void *buffer,size_t buffer_size,size_t bits,size_t magic,size_t block_count)
{
    if(buffer==NULL)
    {
        return NULL;
    }
    size_t needed=hrsa_dynamic_object_size_internal(bits,block_count);
    if((needed==0) || (buffer_size<needed))
    {
        return NULL;
    }
    size_t align=hrsa_dynamic_alignment_internal();
    if((align==0) || (((uintptr_t)buffer)%align)!=0)
    {
        return NULL;
    }
    size_t block_size=huintdynamic_size(bits);
    size_t offset=hrsa_dynamic_header_offset();
    if((block_size==0) || (offset==0))
    {
        return NULL;
    }
    memset(buffer,0,needed);
    uint8_t *base=(uint8_t *)buffer;
    for(size_t i=0; i<block_count; i++)
    {
        huintdynamic_t *block=huintdynamic_init(base+offset+i*block_size,block_size,bits);
        if(block==NULL)
        {
            hsecure_zero(buffer,needed);
            return NULL;
        }
    }
    struct hrsa_dynamic_header *header=(struct hrsa_dynamic_header *)buffer;
    header->bits=bits;
    header->key_bytes=(bits+7)/8;
    header->block_size=block_size;
    header->block_count=block_count;
    header->size=needed;
    header->magic=magic;
    return buffer;
}

size_t hrsa_key_bytes(size_t bits)
{
    if((bits==0) || (bits>(SIZE_MAX-7)))
    {
        return 0;
    }
    return (bits+7)/8;
}

size_t hrsa_public_key_size(size_t bits)
{
    return hrsa_dynamic_object_size_internal(bits,HRSA_DYNAMIC_PUBLIC_BLOCKS);
}

hrsa_public_key_t *hrsa_public_key_init(void *buffer,size_t buffer_size,size_t bits)
{
    return (hrsa_public_key_t *)hrsa_dynamic_init_common(buffer,buffer_size,bits,HRSA_DYNAMIC_MAGIC_PUBLIC,HRSA_DYNAMIC_PUBLIC_BLOCKS);
}

size_t hrsa_private_key_size(size_t bits)
{
    return hrsa_dynamic_object_size_internal(bits,HRSA_DYNAMIC_PRIVATE_BLOCKS);
}

hrsa_private_key_t *hrsa_private_key_init(void *buffer,size_t buffer_size,size_t bits)
{
    return (hrsa_private_key_t *)hrsa_dynamic_init_common(buffer,buffer_size,bits,HRSA_DYNAMIC_MAGIC_PRIVATE,HRSA_DYNAMIC_PRIVATE_BLOCKS);
}

size_t hrsa_private_key_crt_size(size_t bits)
{
    return hrsa_dynamic_object_size_internal(bits,HRSA_DYNAMIC_PRIVATE_CRT_BLOCKS);
}

hrsa_private_key_crt_t *hrsa_private_key_crt_init(void *buffer,size_t buffer_size,size_t bits)
{
    return (hrsa_private_key_crt_t *)hrsa_dynamic_init_common(buffer,buffer_size,bits,HRSA_DYNAMIC_MAGIC_PRIVATE_CRT,HRSA_DYNAMIC_PRIVATE_CRT_BLOCKS);
}

size_t hrsa_context_size(size_t bits)
{
    size_t block_size=huintdynamic_size(bits);
    if((bits==0) || (hrsa_key_bytes(bits)==0) || (block_size==0))
    {
        return 0;
    }
    size_t state_size=huintdynamic_state_size(bits);
    if(state_size==0)
    {
        return 0;
    }
    size_t align=hrsa_dynamic_alignment_internal();
    size_t offset=hrsa_dynamic_header_offset();
    if((align==0) || (offset==0))
    {
        return 0;
    }
    if(state_size>(SIZE_MAX-offset))
    {
        return 0;
    }
    size_t total=offset+state_size;
    size_t aligned_total=0;
    if(!hrsa_dynamic_align_up(total,align,&aligned_total))
    {
        return 0;
    }
    return aligned_total;
}

hrsa_context_t *hrsa_context_init(void *buffer,size_t buffer_size,size_t bits)
{
    return (hrsa_context_t *)hrsa_dynamic_init_common(buffer,buffer_size,bits,HRSA_DYNAMIC_MAGIC_CONTEXT,HRSA_DYNAMIC_CONTEXT_BLOCKS);
}

static void hrsa_dynamic_load_field(void *key,size_t magic,size_t block_count,size_t field_index,const uint8_t *bytes,size_t bytes_len)
{
    if((bytes==NULL) || !hrsa_dynamic_object_is_valid(key,magic,block_count))
    {
        return;
    }
    huintdynamic_load_be(hrsa_dynamic_block_mut(key,field_index),bytes,bytes_len);
}

static void hrsa_dynamic_store_field(uint8_t *bytes,size_t bytes_len,const void *key,size_t magic,size_t block_count,size_t field_index)
{
    if((bytes==NULL) || !hrsa_dynamic_object_is_valid(key,magic,block_count))
    {
        return;
    }
    huintdynamic_store_be((huintdynamic_t *)(void *)hrsa_dynamic_block_const(key,field_index),bytes,bytes_len);
}

void hrsa_public_key_load_n(hrsa_public_key_t *key,const uint8_t *bytes,size_t bytes_len)
{
    hrsa_dynamic_load_field(key,HRSA_DYNAMIC_MAGIC_PUBLIC,HRSA_DYNAMIC_PUBLIC_BLOCKS,0,bytes,bytes_len);
}
void hrsa_public_key_store_n(uint8_t *bytes,size_t bytes_len,const hrsa_public_key_t *key)
{
    hrsa_dynamic_store_field(bytes,bytes_len,key,HRSA_DYNAMIC_MAGIC_PUBLIC,HRSA_DYNAMIC_PUBLIC_BLOCKS,0);
}
void hrsa_public_key_load_e(hrsa_public_key_t *key,const uint8_t *bytes,size_t bytes_len)
{
    hrsa_dynamic_load_field(key,HRSA_DYNAMIC_MAGIC_PUBLIC,HRSA_DYNAMIC_PUBLIC_BLOCKS,1,bytes,bytes_len);
}
void hrsa_public_key_store_e(uint8_t *bytes,size_t bytes_len,const hrsa_public_key_t *key)
{
    hrsa_dynamic_store_field(bytes,bytes_len,key,HRSA_DYNAMIC_MAGIC_PUBLIC,HRSA_DYNAMIC_PUBLIC_BLOCKS,1);
}

bool hrsa_public_key_is_ok(const hrsa_public_key_t *key)
{
    if(!hrsa_dynamic_object_is_valid(key,HRSA_DYNAMIC_MAGIC_PUBLIC,HRSA_DYNAMIC_PUBLIC_BLOCKS))
    {
        return false;
    }
    return (!huintdynamic_t_is_zero(hrsa_dynamic_block_const(key,0))
            && !huintdynamic_t_is_zero(hrsa_dynamic_block_const(key,1)));
}

/*
 * RSAPublicKey ::= SEQUENCE {
 * modulus INTEGER, -- n
 * publicExponent INTEGER -- e }
 */
static void hrsa_public_key_load_from_asn1_public_key_hasn1_ber_parse_callback(void *usr,size_t depth,size_t index,const hasn1_ber_type_t *type,const hasn1_ber_value_t *value)
{
    (void)depth;
    hrsa_public_key_t *key=(hrsa_public_key_t *)usr;
    if(hasn1_ber_type_p_c_get(type)==HASN1_BER_TYPE_PRIMITIVE && hasn1_ber_type_tag_get(type)==HASN1_BER_TYPE_TAG_INTEGER)
    {
        switch(index)
        {
        case 0:
        {
            hrsa_public_key_load_n(key,value->value,value->length);
        }
        break;
        case 1:
        {
            hrsa_public_key_load_e(key,value->value,value->length);
        }
        break;
        default:
        {
        }
        break;
        }
    }
}

bool hrsa_public_key_load_from_asn1_public_key(hrsa_public_key_t *key,const uint8_t *asn1_bytes,size_t bytes_len)
{
    if((asn1_bytes==NULL) || (bytes_len==0)
            || !hrsa_dynamic_object_is_valid(key,HRSA_DYNAMIC_MAGIC_PUBLIC,HRSA_DYNAMIC_PUBLIC_BLOCKS))
    {
        return false;
    }
    return hasn1_ber_parse(hrsa_public_key_load_from_asn1_public_key_hasn1_ber_parse_callback,key,0,asn1_bytes,bytes_len);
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
static void hrsa_public_key_load_from_asn1_private_key_hasn1_ber_parse_callback(void *usr,size_t depth,size_t index,const hasn1_ber_type_t *type,const hasn1_ber_value_t *value)
{
    (void)depth;
    hrsa_public_key_t *key=(hrsa_public_key_t *)usr;
    if(hasn1_ber_type_p_c_get(type)==HASN1_BER_TYPE_PRIMITIVE && hasn1_ber_type_tag_get(type)==HASN1_BER_TYPE_TAG_INTEGER)
    {
        switch(index)
        {
        case 1:
        {
            hrsa_public_key_load_n(key,value->value,value->length);
        }
        break;
        case 2:
        {
            hrsa_public_key_load_e(key,value->value,value->length);
        }
        break;
        default:
        {
        }
        break;
        }
    }
}

bool hrsa_public_key_load_from_asn1_private_key(hrsa_public_key_t *key,const uint8_t *asn1_bytes,size_t bytes_len)
{
    if((asn1_bytes==NULL) || (bytes_len==0)
            || !hrsa_dynamic_object_is_valid(key,HRSA_DYNAMIC_MAGIC_PUBLIC,HRSA_DYNAMIC_PUBLIC_BLOCKS))
    {
        return false;
    }
    return hasn1_ber_parse(hrsa_public_key_load_from_asn1_private_key_hasn1_ber_parse_callback,key,0,asn1_bytes,bytes_len);
}

void hrsa_private_key_load_n(hrsa_private_key_t *key,const uint8_t *bytes,size_t bytes_len)
{
    hrsa_dynamic_load_field(key,HRSA_DYNAMIC_MAGIC_PRIVATE,HRSA_DYNAMIC_PRIVATE_BLOCKS,0,bytes,bytes_len);
}
void hrsa_private_key_store_n(uint8_t *bytes,size_t bytes_len,const hrsa_private_key_t *key)
{
    hrsa_dynamic_store_field(bytes,bytes_len,key,HRSA_DYNAMIC_MAGIC_PRIVATE,HRSA_DYNAMIC_PRIVATE_BLOCKS,0);
}
void hrsa_private_key_load_d(hrsa_private_key_t *key,const uint8_t *bytes,size_t bytes_len)
{
    hrsa_dynamic_load_field(key,HRSA_DYNAMIC_MAGIC_PRIVATE,HRSA_DYNAMIC_PRIVATE_BLOCKS,1,bytes,bytes_len);
}
void hrsa_private_key_store_d(uint8_t *bytes,size_t bytes_len,const hrsa_private_key_t *key)
{
    hrsa_dynamic_store_field(bytes,bytes_len,key,HRSA_DYNAMIC_MAGIC_PRIVATE,HRSA_DYNAMIC_PRIVATE_BLOCKS,1);
}

bool hrsa_private_key_is_ok(const hrsa_private_key_t *key)
{
    if(!hrsa_dynamic_object_is_valid(key,HRSA_DYNAMIC_MAGIC_PRIVATE,HRSA_DYNAMIC_PRIVATE_BLOCKS))
    {
        return false;
    }
    return (!huintdynamic_t_is_zero(hrsa_dynamic_block_const(key,0))
            && !huintdynamic_t_is_zero(hrsa_dynamic_block_const(key,1)));
}

static void hrsa_private_key_load_from_asn1_private_key_hasn1_ber_parse_callback(void *usr,size_t depth,size_t index,const hasn1_ber_type_t *type,const hasn1_ber_value_t *value)
{
    (void)depth;
    hrsa_private_key_t *key=(hrsa_private_key_t *)usr;
    if(hasn1_ber_type_p_c_get(type)==HASN1_BER_TYPE_PRIMITIVE && hasn1_ber_type_tag_get(type)==HASN1_BER_TYPE_TAG_INTEGER)
    {
        switch(index)
        {
        case 1:
        {
            hrsa_private_key_load_n(key,value->value,value->length);
        }
        break;
        case 3:
        {
            hrsa_private_key_load_d(key,value->value,value->length);
        }
        break;
        default:
        {
        }
        break;
        }
    }
}

bool hrsa_private_key_load_from_asn1_private_key(hrsa_private_key_t *key,const uint8_t *asn1_bytes,size_t bytes_len)
{
    if((asn1_bytes==NULL) || (bytes_len==0)
            || !hrsa_dynamic_object_is_valid(key,HRSA_DYNAMIC_MAGIC_PRIVATE,HRSA_DYNAMIC_PRIVATE_BLOCKS))
    {
        return false;
    }
    return hasn1_ber_parse(hrsa_private_key_load_from_asn1_private_key_hasn1_ber_parse_callback,key,0,asn1_bytes,bytes_len);
}

static void hrsa_private_key_crt_load_field(hrsa_private_key_crt_t *key,size_t field_index,const uint8_t *bytes,size_t bytes_len)
{
    hrsa_dynamic_load_field(key,HRSA_DYNAMIC_MAGIC_PRIVATE_CRT,HRSA_DYNAMIC_PRIVATE_CRT_BLOCKS,field_index,bytes,bytes_len);
}

static void hrsa_private_key_crt_store_field(uint8_t *bytes,size_t bytes_len,const hrsa_private_key_crt_t *key,size_t field_index)
{
    hrsa_dynamic_store_field(bytes,bytes_len,key,HRSA_DYNAMIC_MAGIC_PRIVATE_CRT,HRSA_DYNAMIC_PRIVATE_CRT_BLOCKS,field_index);
}

void hrsa_private_key_crt_load_n(hrsa_private_key_crt_t *key,const uint8_t *bytes,size_t bytes_len)
{
    hrsa_private_key_crt_load_field(key,HRSA_DYNAMIC_CRT_INDEX_N,bytes,bytes_len);
}
void hrsa_private_key_crt_store_n(uint8_t *bytes,size_t bytes_len,const hrsa_private_key_crt_t *key)
{
    hrsa_private_key_crt_store_field(bytes,bytes_len,key,HRSA_DYNAMIC_CRT_INDEX_N);
}
void hrsa_private_key_crt_load_e(hrsa_private_key_crt_t *key,const uint8_t *bytes,size_t bytes_len)
{
    hrsa_private_key_crt_load_field(key,HRSA_DYNAMIC_CRT_INDEX_E,bytes,bytes_len);
}
void hrsa_private_key_crt_store_e(uint8_t *bytes,size_t bytes_len,const hrsa_private_key_crt_t *key)
{
    hrsa_private_key_crt_store_field(bytes,bytes_len,key,HRSA_DYNAMIC_CRT_INDEX_E);
}
void hrsa_private_key_crt_load_d(hrsa_private_key_crt_t *key,const uint8_t *bytes,size_t bytes_len)
{
    hrsa_private_key_crt_load_field(key,HRSA_DYNAMIC_CRT_INDEX_D,bytes,bytes_len);
}
void hrsa_private_key_crt_store_d(uint8_t *bytes,size_t bytes_len,const hrsa_private_key_crt_t *key)
{
    hrsa_private_key_crt_store_field(bytes,bytes_len,key,HRSA_DYNAMIC_CRT_INDEX_D);
}
void hrsa_private_key_crt_load_p(hrsa_private_key_crt_t *key,const uint8_t *bytes,size_t bytes_len)
{
    hrsa_private_key_crt_load_field(key,HRSA_DYNAMIC_CRT_INDEX_P,bytes,bytes_len);
}
void hrsa_private_key_crt_store_p(uint8_t *bytes,size_t bytes_len,const hrsa_private_key_crt_t *key)
{
    hrsa_private_key_crt_store_field(bytes,bytes_len,key,HRSA_DYNAMIC_CRT_INDEX_P);
}
void hrsa_private_key_crt_load_q(hrsa_private_key_crt_t *key,const uint8_t *bytes,size_t bytes_len)
{
    hrsa_private_key_crt_load_field(key,HRSA_DYNAMIC_CRT_INDEX_Q,bytes,bytes_len);
}
void hrsa_private_key_crt_store_q(uint8_t *bytes,size_t bytes_len,const hrsa_private_key_crt_t *key)
{
    hrsa_private_key_crt_store_field(bytes,bytes_len,key,HRSA_DYNAMIC_CRT_INDEX_Q);
}
void hrsa_private_key_crt_load_dp(hrsa_private_key_crt_t *key,const uint8_t *bytes,size_t bytes_len)
{
    hrsa_private_key_crt_load_field(key,HRSA_DYNAMIC_CRT_INDEX_DP,bytes,bytes_len);
}
void hrsa_private_key_crt_store_dp(uint8_t *bytes,size_t bytes_len,const hrsa_private_key_crt_t *key)
{
    hrsa_private_key_crt_store_field(bytes,bytes_len,key,HRSA_DYNAMIC_CRT_INDEX_DP);
}
void hrsa_private_key_crt_load_dq(hrsa_private_key_crt_t *key,const uint8_t *bytes,size_t bytes_len)
{
    hrsa_private_key_crt_load_field(key,HRSA_DYNAMIC_CRT_INDEX_DQ,bytes,bytes_len);
}
void hrsa_private_key_crt_store_dq(uint8_t *bytes,size_t bytes_len,const hrsa_private_key_crt_t *key)
{
    hrsa_private_key_crt_store_field(bytes,bytes_len,key,HRSA_DYNAMIC_CRT_INDEX_DQ);
}
void hrsa_private_key_crt_load_qinv(hrsa_private_key_crt_t *key,const uint8_t *bytes,size_t bytes_len)
{
    hrsa_private_key_crt_load_field(key,HRSA_DYNAMIC_CRT_INDEX_QINV,bytes,bytes_len);
}
void hrsa_private_key_crt_store_qinv(uint8_t *bytes,size_t bytes_len,const hrsa_private_key_crt_t *key)
{
    hrsa_private_key_crt_store_field(bytes,bytes_len,key,HRSA_DYNAMIC_CRT_INDEX_QINV);
}

bool hrsa_private_key_crt_is_ok(const hrsa_private_key_crt_t *key)
{
    if(!hrsa_dynamic_object_is_valid(key,HRSA_DYNAMIC_MAGIC_PRIVATE_CRT,HRSA_DYNAMIC_PRIVATE_CRT_BLOCKS))
    {
        return false;
    }
    for(size_t i=0; i<HRSA_DYNAMIC_PRIVATE_CRT_FIELDS; i++)
    {
        if(huintdynamic_t_is_zero(hrsa_dynamic_block_const(key,i)))
        {
            return false;
        }
    }
    huintdynamic_t *scratch0=hrsa_dynamic_block_mut((void *)(uintptr_t)key,HRSA_DYNAMIC_CRT_INDEX_SCRATCH0);
    huintdynamic_t *scratch1=hrsa_dynamic_block_mut((void *)(uintptr_t)key,HRSA_DYNAMIC_CRT_INDEX_SCRATCH1);
    huintdynamic_mul(scratch0,scratch1,
        hrsa_dynamic_block_const(key,HRSA_DYNAMIC_CRT_INDEX_P),
        hrsa_dynamic_block_const(key,HRSA_DYNAMIC_CRT_INDEX_Q));
    return huintdynamic_compare(scratch1,hrsa_dynamic_block_const(key,HRSA_DYNAMIC_CRT_INDEX_N))==0;
}

bool hrsa_encipher(hrsa_context_t *ctx,uint8_t *cipher_message,const uint8_t *data_block,const hrsa_private_key_t *key)
{
    if((ctx==NULL) || (cipher_message==NULL) || (data_block==NULL) || (key==NULL))
    {
        return false;
    }
    if(!hrsa_dynamic_object_is_valid(ctx,HRSA_DYNAMIC_MAGIC_CONTEXT,HRSA_DYNAMIC_CONTEXT_BLOCKS)
            || !hrsa_dynamic_object_is_valid(key,HRSA_DYNAMIC_MAGIC_PRIVATE,HRSA_DYNAMIC_PRIVATE_BLOCKS))
    {
        return false;
    }
    const struct hrsa_dynamic_header *ctx_header=(const struct hrsa_dynamic_header *)(const void *)ctx;
    const struct hrsa_dynamic_header *key_header=(const struct hrsa_dynamic_header *)(const void *)key;
    if(ctx_header->bits!=key_header->bits)
    {
        return false;
    }
    if(!hrsa_private_key_is_ok(key))
    {
        return false;
    }
    size_t key_bytes=key_header->key_bytes;
    huintdynamic_t *state0=hrsa_dynamic_block_mut(ctx,0);
    huintdynamic_t *state1=hrsa_dynamic_block_mut(ctx,1);
    huintdynamic_t *state2=hrsa_dynamic_block_mut(ctx,2);
    huintdynamic_t *state3=hrsa_dynamic_block_mut(ctx,3);
    huintdynamic_t *dst=hrsa_dynamic_block_mut(ctx,4);
    huintdynamic_t *src=hrsa_dynamic_block_mut(ctx,5);
    huintdynamic_t *exponent=hrsa_dynamic_block_mut(ctx,6);
    huintdynamic_t *modulus=hrsa_dynamic_block_mut(ctx,7);
    huintdynamic_load_be(src,data_block,key_bytes);
    huintdynamic_copy(exponent,hrsa_dynamic_block_const(key,1));
    huintdynamic_copy(modulus,hrsa_dynamic_block_const(key,0));
    huintdynamic_power_mod(state0,state1,state2,state3,dst,src,exponent,modulus);
    huintdynamic_store_be(dst,cipher_message,key_bytes);
    return true;
}

bool hrsa_decipher(hrsa_context_t *ctx,uint8_t *data_block,const uint8_t *cipher_message,const hrsa_public_key_t *key)
{
    if((ctx==NULL) || (data_block==NULL) || (cipher_message==NULL) || (key==NULL))
    {
        return false;
    }
    if(!hrsa_dynamic_object_is_valid(ctx,HRSA_DYNAMIC_MAGIC_CONTEXT,HRSA_DYNAMIC_CONTEXT_BLOCKS)
            || !hrsa_dynamic_object_is_valid(key,HRSA_DYNAMIC_MAGIC_PUBLIC,HRSA_DYNAMIC_PUBLIC_BLOCKS))
    {
        return false;
    }
    const struct hrsa_dynamic_header *ctx_header=(const struct hrsa_dynamic_header *)(const void *)ctx;
    const struct hrsa_dynamic_header *key_header=(const struct hrsa_dynamic_header *)(const void *)key;
    if(ctx_header->bits!=key_header->bits)
    {
        return false;
    }
    if(!hrsa_public_key_is_ok(key))
    {
        return false;
    }
    size_t key_bytes=key_header->key_bytes;
    huintdynamic_t *state0=hrsa_dynamic_block_mut(ctx,0);
    huintdynamic_t *state1=hrsa_dynamic_block_mut(ctx,1);
    huintdynamic_t *state2=hrsa_dynamic_block_mut(ctx,2);
    huintdynamic_t *state3=hrsa_dynamic_block_mut(ctx,3);
    huintdynamic_t *dst=hrsa_dynamic_block_mut(ctx,4);
    huintdynamic_t *src=hrsa_dynamic_block_mut(ctx,5);
    huintdynamic_t *exponent=hrsa_dynamic_block_mut(ctx,6);
    huintdynamic_t *modulus=hrsa_dynamic_block_mut(ctx,7);
    huintdynamic_load_be(src,cipher_message,key_bytes);
    huintdynamic_copy(exponent,hrsa_dynamic_block_const(key,1));
    huintdynamic_copy(modulus,hrsa_dynamic_block_const(key,0));
    if(huintdynamic_compare(src,modulus)>=0)
    {
        return false;
    }
    huintdynamic_power_mod(state0,state1,state2,state3,dst,src,exponent,modulus);
    huintdynamic_store_be(dst,data_block,key_bytes);
    return true;
}

bool hrsa_encipher_crt(hrsa_crt_context_t *ctx,uint8_t *cipher_message,const uint8_t *data_block,const hrsa_private_key_crt_t *key)
{
    if((ctx==NULL) || (cipher_message==NULL) || (data_block==NULL) || (key==NULL))
    {
        return false;
    }
    if(!hrsa_dynamic_object_is_valid(key,HRSA_DYNAMIC_MAGIC_PRIVATE_CRT,HRSA_DYNAMIC_PRIVATE_CRT_BLOCKS))
    {
        return false;
    }
    if(!hrsa_private_key_crt_is_ok(key))
    {
        return false;
    }
    const struct hrsa_dynamic_header *key_header=(const struct hrsa_dynamic_header *)(const void *)key;
    size_t key_bytes=key_header->key_bytes;
    if(key_bytes>(SIZE_MAX/5))
    {
        return false;
    }
    uint8_t field_bytes[5*key_bytes];
    uint8_t *p_bytes=field_bytes;
    uint8_t *q_bytes=p_bytes+key_bytes;
    uint8_t *dp_bytes=q_bytes+key_bytes;
    uint8_t *dq_bytes=dp_bytes+key_bytes;
    uint8_t *qinv_bytes=dq_bytes+key_bytes;
    huintdynamic_store_be((huintdynamic_t *)(void *)hrsa_dynamic_block_const(key,HRSA_DYNAMIC_CRT_INDEX_P),p_bytes,key_bytes);
    huintdynamic_store_be((huintdynamic_t *)(void *)hrsa_dynamic_block_const(key,HRSA_DYNAMIC_CRT_INDEX_Q),q_bytes,key_bytes);
    huintdynamic_store_be((huintdynamic_t *)(void *)hrsa_dynamic_block_const(key,HRSA_DYNAMIC_CRT_INDEX_DP),dp_bytes,key_bytes);
    huintdynamic_store_be((huintdynamic_t *)(void *)hrsa_dynamic_block_const(key,HRSA_DYNAMIC_CRT_INDEX_DQ),dq_bytes,key_bytes);
    huintdynamic_store_be((huintdynamic_t *)(void *)hrsa_dynamic_block_const(key,HRSA_DYNAMIC_CRT_INDEX_QINV),qinv_bytes,key_bytes);
    bool ret=hrsa_crt_encipher(ctx,
        p_bytes,key_bytes,
        q_bytes,key_bytes,
        dp_bytes,key_bytes,
        dq_bytes,key_bytes,
        qinv_bytes,key_bytes,
        data_block,key_bytes,
        cipher_message,key_bytes);
    hsecure_zero(field_bytes,sizeof(field_bytes));
    return ret;
}
