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
#include "hdefaults.h"
#include "../hsecurezero.h"
#include "string.h"

#define HRSA_DYNAMIC_MAGIC_PUBLIC       ((size_t)0x4852504BU)
#define HRSA_DYNAMIC_MAGIC_PRIVATE      ((size_t)0x48525056U)
#define HRSA_DYNAMIC_MAGIC_PRIVATE_CRT  ((size_t)0x48524354U)
#define HRSA_DYNAMIC_MAGIC_CONTEXT      ((size_t)0x48524358U)
#define HRSA_DYNAMIC_MAGIC_KEYGEN       ((size_t)0x48524B47U)

#define HRSA_DYNAMIC_PUBLIC_BLOCKS      ((size_t)2)
#define HRSA_DYNAMIC_PRIVATE_BLOCKS     ((size_t)2)
#define HRSA_DYNAMIC_PRIVATE_CRT_FIELDS ((size_t)8)
#define HRSA_DYNAMIC_PRIVATE_CRT_SCRATCH ((size_t)2)
#define HRSA_DYNAMIC_PRIVATE_CRT_BLOCKS (HRSA_DYNAMIC_PRIVATE_CRT_FIELDS+HRSA_DYNAMIC_PRIVATE_CRT_SCRATCH)
#define HRSA_DYNAMIC_CONTEXT_BLOCKS     ((size_t)8)
#define HRSA_DYNAMIC_KEYGEN_BLOCKS      ((size_t)24)
#define HRSA_DYNAMIC_KEYGEN_MIN_BITS    ((size_t)256)
#define HRSA_DYNAMIC_KEYGEN_BITS_MULTIPLE ((size_t)32)
#define HRSA_DYNAMIC_KEYGEN_ATTEMPTS    ((size_t)64)
#define HRSA_DYNAMIC_KEYGEN_Q_ATTEMPTS  ((size_t)32)
#define HRSA_DYNAMIC_CRT_MIN_BITS       ((size_t)256)

#define HRSA_DYNAMIC_KEYGEN_INDEX_P     ((size_t)0)
#define HRSA_DYNAMIC_KEYGEN_INDEX_Q     ((size_t)1)
#define HRSA_DYNAMIC_KEYGEN_INDEX_N     ((size_t)2)
#define HRSA_DYNAMIC_KEYGEN_INDEX_E     ((size_t)3)
#define HRSA_DYNAMIC_KEYGEN_INDEX_D     ((size_t)4)
#define HRSA_DYNAMIC_KEYGEN_INDEX_DP    ((size_t)5)
#define HRSA_DYNAMIC_KEYGEN_INDEX_DQ    ((size_t)6)
#define HRSA_DYNAMIC_KEYGEN_INDEX_QINV  ((size_t)7)
#define HRSA_DYNAMIC_KEYGEN_INDEX_TMP0  ((size_t)8)
#define HRSA_DYNAMIC_KEYGEN_TMP(index)  (HRSA_DYNAMIC_KEYGEN_INDEX_TMP0+(size_t)(index))
#define HRSA_DYNAMIC_KEYGEN_INDEX_SCRATCH HRSA_DYNAMIC_KEYGEN_TMP(15)

#ifndef HRSA_KEYGEN_MAX_ATTEMPTS
#define HRSA_KEYGEN_MAX_ATTEMPTS 100000
#endif // HRSA_KEYGEN_MAX_ATTEMPTS

#ifndef HRSA_KEYGEN_MR_ROUNDS
#define HRSA_KEYGEN_MR_ROUNDS 8
#endif // HRSA_KEYGEN_MR_ROUNDS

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

struct hrsa_keygen_context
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

static bool hrsa_dynamic_field_bytes_normalize(const uint8_t *bytes,size_t bytes_len,size_t key_bytes,const uint8_t **normalized,size_t *normalized_len)
{
    if((bytes==NULL) || (bytes_len==0) || (key_bytes==0) || (normalized==NULL) || (normalized_len==NULL))
    {
        return false;
    }
    if(bytes_len>key_bytes)
    {
        size_t excess=bytes_len-key_bytes;
        for(size_t i=0; i<excess; i++)
        {
            if(bytes[i]!=0)
            {
                return false;
            }
        }
        bytes+=excess;
        bytes_len-=excess;
    }
    *normalized=bytes;
    *normalized_len=bytes_len;
    return true;
}

static bool hrsa_dynamic_load_field_checked(void *key,size_t magic,size_t block_count,size_t field_index,const uint8_t *bytes,size_t bytes_len)
{
    if((bytes==NULL) || (bytes_len==0) || !hrsa_dynamic_object_is_valid(key,magic,block_count))
    {
        return false;
    }
    const struct hrsa_dynamic_header *header=(const struct hrsa_dynamic_header *)(const void *)key;
    const uint8_t *normalized=NULL;
    size_t normalized_len=0;
    if(!hrsa_dynamic_field_bytes_normalize(bytes,bytes_len,header->key_bytes,&normalized,&normalized_len))
    {
        return false;
    }
    huintdynamic_load_be(hrsa_dynamic_block_mut(key,field_index),normalized,normalized_len);
    return true;
}

static void hrsa_dynamic_load_field(void *key,size_t magic,size_t block_count,size_t field_index,const uint8_t *bytes,size_t bytes_len)
{
    (void)hrsa_dynamic_load_field_checked(key,magic,block_count,field_index,bytes,bytes_len);
}

static void hrsa_dynamic_store_field(uint8_t *bytes,size_t bytes_len,const void *key,size_t magic,size_t block_count,size_t field_index)
{
    if((bytes==NULL) || (bytes_len==0) || !hrsa_dynamic_object_is_valid(key,magic,block_count))
    {
        return;
    }
    const struct hrsa_dynamic_header *header=(const struct hrsa_dynamic_header *)(const void *)key;
    if(bytes_len>header->key_bytes)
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
typedef struct
{
    hrsa_public_key_t *key;
    bool private_format;
    bool load;
    bool ok;
} hrsa_dynamic_asn1_public_state_t;

static void hrsa_public_key_load_from_asn1_hasn1_ber_parse_callback(void *usr,size_t depth,size_t index,const hasn1_ber_type_t *type,const hasn1_ber_value_t *value)
{
    (void)depth;
    hrsa_dynamic_asn1_public_state_t *state=(hrsa_dynamic_asn1_public_state_t *)usr;
    if((state==NULL) || !state->ok)
    {
        return;
    }
    if(hasn1_ber_type_p_c_get(type)==HASN1_BER_TYPE_PRIMITIVE && hasn1_ber_type_tag_get(type)==HASN1_BER_TYPE_TAG_INTEGER)
    {
        size_t field_index=(size_t)-1;
        if(!state->private_format)
        {
            if(index==0)
            {
                field_index=0;
            }
            else if(index==1)
            {
                field_index=1;
            }
        }
        else
        {
            if(index==1)
            {
                field_index=0;
            }
            else if(index==2)
            {
                field_index=1;
            }
        }
        if(field_index>=2)
        {
            return;
        }
        const struct hrsa_dynamic_header *header=(const struct hrsa_dynamic_header *)(const void *)state->key;
        const uint8_t *normalized=NULL;
        size_t normalized_len=0;
        if(!hrsa_dynamic_field_bytes_normalize(value->value,value->length,header->key_bytes,&normalized,&normalized_len))
        {
            state->ok=false;
            return;
        }
        if(!state->load)
        {
            return;
        }
        if(field_index==0)
        {
            hrsa_public_key_load_n(state->key,normalized,normalized_len);
        }
        else
        {
            hrsa_public_key_load_e(state->key,normalized,normalized_len);
        }
    }
}

static bool hrsa_public_key_load_from_asn1_common(hrsa_public_key_t *key,const uint8_t *asn1_bytes,size_t bytes_len,bool private_format)
{
    if((asn1_bytes==NULL) || (bytes_len==0)
            || !hrsa_dynamic_object_is_valid(key,HRSA_DYNAMIC_MAGIC_PUBLIC,HRSA_DYNAMIC_PUBLIC_BLOCKS))
    {
        return false;
    }
    hrsa_dynamic_asn1_public_state_t state;
    state.key=key;
    state.private_format=private_format;
    state.load=false;
    state.ok=true;
    if(!hasn1_ber_parse(hrsa_public_key_load_from_asn1_hasn1_ber_parse_callback,&state,0,asn1_bytes,bytes_len) || !state.ok)
    {
        return false;
    }
    state.load=true;
    state.ok=true;
    return hasn1_ber_parse(hrsa_public_key_load_from_asn1_hasn1_ber_parse_callback,&state,0,asn1_bytes,bytes_len) && state.ok;
}

bool hrsa_public_key_load_from_asn1_public_key(hrsa_public_key_t *key,const uint8_t *asn1_bytes,size_t bytes_len)
{
    return hrsa_public_key_load_from_asn1_common(key,asn1_bytes,bytes_len,false);
}

bool hrsa_public_key_load_from_asn1_private_key(hrsa_public_key_t *key,const uint8_t *asn1_bytes,size_t bytes_len)
{
    return hrsa_public_key_load_from_asn1_common(key,asn1_bytes,bytes_len,true);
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

typedef struct
{
    hrsa_private_key_t *key;
    bool load;
    bool ok;
} hrsa_dynamic_asn1_private_state_t;

static void hrsa_private_key_load_from_asn1_private_key_hasn1_ber_parse_callback(void *usr,size_t depth,size_t index,const hasn1_ber_type_t *type,const hasn1_ber_value_t *value)
{
    (void)depth;
    hrsa_dynamic_asn1_private_state_t *state=(hrsa_dynamic_asn1_private_state_t *)usr;
    if((state==NULL) || !state->ok)
    {
        return;
    }
    if(hasn1_ber_type_p_c_get(type)==HASN1_BER_TYPE_PRIMITIVE && hasn1_ber_type_tag_get(type)==HASN1_BER_TYPE_TAG_INTEGER)
    {
        size_t field_index=(size_t)-1;
        if(index==1)
        {
            field_index=0;
        }
        else if(index==3)
        {
            field_index=1;
        }
        if(field_index>=2)
        {
            return;
        }
        const struct hrsa_dynamic_header *header=(const struct hrsa_dynamic_header *)(const void *)state->key;
        const uint8_t *normalized=NULL;
        size_t normalized_len=0;
        if(!hrsa_dynamic_field_bytes_normalize(value->value,value->length,header->key_bytes,&normalized,&normalized_len))
        {
            state->ok=false;
            return;
        }
        if(!state->load)
        {
            return;
        }
        if(field_index==0)
        {
            hrsa_private_key_load_n(state->key,normalized,normalized_len);
        }
        else
        {
            hrsa_private_key_load_d(state->key,normalized,normalized_len);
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
    hrsa_dynamic_asn1_private_state_t state;
    state.key=key;
    state.load=false;
    state.ok=true;
    if(!hasn1_ber_parse(hrsa_private_key_load_from_asn1_private_key_hasn1_ber_parse_callback,&state,0,asn1_bytes,bytes_len) || !state.ok)
    {
        return false;
    }
    state.load=true;
    state.ok=true;
    return hasn1_ber_parse(hrsa_private_key_load_from_asn1_private_key_hasn1_ber_parse_callback,&state,0,asn1_bytes,bytes_len) && state.ok;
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

static bool hrsa_dynamic_number_bit_length(const huintdynamic_t *num,size_t *bits_out)
{
    if((num==NULL) || (bits_out==NULL))
    {
        return false;
    }
    size_t words=huintdynamic_words_count(num);
    if((words==0) || (words>(SIZE_MAX/32)))
    {
        return false;
    }
    size_t leading_zero=huintdynamic_clz(num);
    if(leading_zero>(words*32))
    {
        return false;
    }
    *bits_out=words*32-leading_zero;
    return true;
}

static const uint32_t *hrsa_dynamic_value_words_const(const huintdynamic_t *num)
{
    if(num==NULL)
    {
        return NULL;
    }
    return (const uint32_t *)(const void *)(((const uint8_t *)num)+offsetof(huintdynamic_t,val));
}

#if HRSA_BLINDING
static uint32_t *hrsa_dynamic_value_words_mut(huintdynamic_t *num)
{
    if(num==NULL)
    {
        return NULL;
    }
    return (uint32_t *)(void *)(((uint8_t *)num)+offsetof(huintdynamic_t,val));
}
#endif

static size_t hrsa_dynamic_limbs_count(const uint32_t *words,size_t word_count)
{
    if((words==NULL) || (word_count==0))
    {
        return 0;
    }
    size_t effective_words=word_count;
    while((effective_words>0) && (words[effective_words-1]==0))
    {
        effective_words--;
    }
    if(effective_words==0)
    {
        return 0;
    }
    uint32_t top=words[effective_words-1];
    return (effective_words-1)*2+((top>>16)!=0?2:1);
}

static uint16_t hrsa_dynamic_limb_get(const uint32_t *words,size_t index)
{
    uint32_t word=words[index/2];
    if((index%2)==0)
    {
        return (uint16_t)(word&0xFFFFU);
    }
    return (uint16_t)(word>>16);
}

static bool hrsa_dynamic_crt_product_equals_n(const huintdynamic_t *p,const huintdynamic_t *q,const huintdynamic_t *n)
{
    size_t p_words=huintdynamic_words_count(p);
    size_t q_words=huintdynamic_words_count(q);
    size_t n_words=huintdynamic_words_count(n);
    if((p_words==0) || (q_words==0) || (n_words==0))
    {
        return false;
    }
    const uint32_t *p_values=hrsa_dynamic_value_words_const(p);
    const uint32_t *q_values=hrsa_dynamic_value_words_const(q);
    const uint32_t *n_values=hrsa_dynamic_value_words_const(n);
    if((p_values==NULL) || (q_values==NULL) || (n_values==NULL))
    {
        return false;
    }
    size_t p_limbs=hrsa_dynamic_limbs_count(p_values,p_words);
    size_t q_limbs=hrsa_dynamic_limbs_count(q_values,q_words);
    size_t n_limbs=hrsa_dynamic_limbs_count(n_values,n_words);
    if((p_limbs==0) || (q_limbs==0) || (n_limbs==0))
    {
        return false;
    }
    if(p_limbs>(SIZE_MAX-q_limbs))
    {
        return false;
    }
    size_t columns=p_limbs+q_limbs-1;
    uint64_t carry=0;
    for(size_t k=0; k<columns; k++)
    {
        uint64_t sum=carry;
        size_t i_begin=(k>=(q_limbs-1))?(k-(q_limbs-1)):0;
        size_t i_end=(k<(p_limbs-1))?k:(p_limbs-1);
        for(size_t i=i_begin; i<=i_end; i++)
        {
            size_t j=k-i;
            sum+=(uint64_t)hrsa_dynamic_limb_get(p_values,i)*(uint64_t)hrsa_dynamic_limb_get(q_values,j);
        }
        uint16_t digit=(uint16_t)(sum&0xFFFFU);
        carry=sum>>16;
        uint16_t n_digit=(k<n_limbs)?hrsa_dynamic_limb_get(n_values,k):0;
        if(digit!=n_digit)
        {
            return false;
        }
    }
    size_t check_index=columns;
    while(carry!=0)
    {
        uint16_t digit=(uint16_t)(carry&0xFFFFU);
        uint16_t n_digit=(check_index<n_limbs)?hrsa_dynamic_limb_get(n_values,check_index):0;
        if(digit!=n_digit)
        {
            return false;
        }
        carry>>=16;
        check_index++;
    }
    while(check_index<n_limbs)
    {
        if(hrsa_dynamic_limb_get(n_values,check_index)!=0)
        {
            return false;
        }
        check_index++;
    }
    return true;
}

bool hrsa_private_key_crt_is_ok(const hrsa_private_key_crt_t *key)
{
    if(!hrsa_dynamic_object_is_valid(key,HRSA_DYNAMIC_MAGIC_PRIVATE_CRT,HRSA_DYNAMIC_PRIVATE_CRT_BLOCKS))
    {
        return false;
    }
    const struct hrsa_dynamic_header *header=(const struct hrsa_dynamic_header *)(const void *)key;
    if(header->bits<HRSA_DYNAMIC_CRT_MIN_BITS)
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
    size_t p_bits=0;
    size_t q_bits=0;
    if(!hrsa_dynamic_number_bit_length(hrsa_dynamic_block_const(key,HRSA_DYNAMIC_CRT_INDEX_P),&p_bits)
            || !hrsa_dynamic_number_bit_length(hrsa_dynamic_block_const(key,HRSA_DYNAMIC_CRT_INDEX_Q),&q_bits))
    {
        return false;
    }
    size_t half_bits=(header->bits/2)+(header->bits%2);
    if((p_bits==0) || (q_bits==0) || (p_bits>half_bits) || (q_bits>half_bits))
    {
        return false;
    }
    return hrsa_dynamic_crt_product_equals_n(
        hrsa_dynamic_block_const(key,HRSA_DYNAMIC_CRT_INDEX_P),
        hrsa_dynamic_block_const(key,HRSA_DYNAMIC_CRT_INDEX_Q),
        hrsa_dynamic_block_const(key,HRSA_DYNAMIC_CRT_INDEX_N));
}

#if HRSA_BLINDING
#define HRSA_DYNAMIC_BLIND_RANDOM_ATTEMPTS ((size_t)128)

static void hrsa_dynamic_clear_context_blocks(hrsa_context_t *ctx)
{
    if(ctx==NULL)
    {
        return;
    }
    for(size_t i=0; i<HRSA_DYNAMIC_CONTEXT_BLOCKS; i++)
    {
        huintdynamic_t *block=hrsa_dynamic_block_mut(ctx,i);
        if(block!=NULL)
        {
            huintdynamic_load_uint32(block,0);
        }
    }
}

static bool hrsa_dynamic_random_candidate(huintdynamic_t *value,size_t modulus_bits)
{
    size_t words=huintdynamic_words_count(value);
    if((words==0) || (words>(SIZE_MAX/sizeof(uint32_t))))
    {
        return false;
    }
    if((modulus_bits==0) || (modulus_bits>(words*32)))
    {
        return false;
    }
    uint32_t *values=hrsa_dynamic_value_words_mut(value);
    if(values==NULL)
    {
        return false;
    }
    size_t random_bytes=words*sizeof(uint32_t);
    if(hgetrandom(values,random_bytes,0)!=(hgetrandom_ssize_t)random_bytes)
    {
        return false;
    }
    size_t full_words=modulus_bits/32;
    uint32_t rem_bits=(uint32_t)(modulus_bits%32);
    if(rem_bits!=0)
    {
        if(full_words>=words)
        {
            return false;
        }
        values[full_words]&=(uint32_t)((1U<<rem_bits)-1U);
        for(size_t i=full_words+1; i<words; i++)
        {
            values[i]=0;
        }
    }
    else
    {
        for(size_t i=full_words; i<words; i++)
        {
            values[i]=0;
        }
    }
    return true;
}

static void hrsa_dynamic_mod_add(huintdynamic_t *value,const huintdynamic_t *addend,const huintdynamic_t *modulus,huintdynamic_t *tmp)
{
    huintdynamic_sub(tmp,modulus,addend);
    if(huintdynamic_compare(value,tmp)>=0)
    {
        huintdynamic_sub(value,value,tmp);
    }
    else
    {
        huintdynamic_add(value,value,addend);
    }
}

static bool hrsa_dynamic_mod_mul(huintdynamic_t *dst,const huintdynamic_t *a,const huintdynamic_t *b,const huintdynamic_t *modulus,huintdynamic_t *tmp)
{
    if((dst==NULL) || (a==NULL) || (b==NULL) || (modulus==NULL) || (tmp==NULL))
    {
        return false;
    }
    if((dst==a) || (dst==b) || (dst==modulus) || (dst==tmp) || (tmp==a) || (tmp==b) || (tmp==modulus))
    {
        return false;
    }
    size_t bits=0;
    if(!hrsa_dynamic_number_bit_length(b,&bits))
    {
        return false;
    }
    huintdynamic_load_uint32(dst,0);
    for(size_t i=bits; i>0; i--)
    {
        hrsa_dynamic_mod_add(dst,dst,modulus,tmp);
        if(huintdynamic_bit(b,i-1))
        {
            hrsa_dynamic_mod_add(dst,a,modulus,tmp);
        }
    }
    return true;
}

static bool hrsa_dynamic_mod_inverse_odd(const huintdynamic_t *modulus,const huintdynamic_t *value,huintdynamic_t *result,
    huintdynamic_t *u,huintdynamic_t *v,huintdynamic_t *x1,huintdynamic_t *x2,huintdynamic_t *tmp)
{
    if((modulus==NULL) || (value==NULL) || (result==NULL) || (u==NULL) || (v==NULL)
            || (x1==NULL) || (x2==NULL) || (tmp==NULL))
    {
        return false;
    }
    if(huintdynamic_t_is_zero(value))
    {
        return false;
    }
    huintdynamic_copy(u,value);
    huintdynamic_copy(v,modulus);
    huintdynamic_load_uint32(x1,1);
    huintdynamic_load_uint32(x2,0);
    size_t bits=huintdynamic_bits_count(modulus);
    if((bits==0) || (bits>(SIZE_MAX-128)/8))
    {
        return false;
    }
    const size_t limit=bits*8+128;
    size_t steps=0;
    while(!huintdynamic_t_is_one(u) && !huintdynamic_t_is_one(v))
    {
        while(!huintdynamic_bit(u,0))
        {
            if(huintdynamic_t_is_zero(u))
            {
                return false;
            }
            huintdynamic_right_shift(u,u,1);
            if(!huintdynamic_bit(x1,0))
            {
                huintdynamic_right_shift(x1,x1,1);
            }
            else
            {
                huintdynamic_right_shift(tmp,modulus,1);
                huintdynamic_right_shift(x1,x1,1);
                huintdynamic_add(x1,x1,tmp);
                huintdynamic_load_uint32(tmp,1);
                huintdynamic_add(x1,x1,tmp);
            }
            if(++steps>limit)
            {
                return false;
            }
        }
        while(!huintdynamic_bit(v,0))
        {
            if(huintdynamic_t_is_zero(v))
            {
                return false;
            }
            huintdynamic_right_shift(v,v,1);
            if(!huintdynamic_bit(x2,0))
            {
                huintdynamic_right_shift(x2,x2,1);
            }
            else
            {
                huintdynamic_right_shift(tmp,modulus,1);
                huintdynamic_right_shift(x2,x2,1);
                huintdynamic_add(x2,x2,tmp);
                huintdynamic_load_uint32(tmp,1);
                huintdynamic_add(x2,x2,tmp);
            }
            if(++steps>limit)
            {
                return false;
            }
        }
        if(huintdynamic_compare(u,v)>=0)
        {
            huintdynamic_sub(tmp,u,v);
            huintdynamic_copy(u,tmp);
            if(huintdynamic_compare(x1,x2)>=0)
            {
                huintdynamic_sub(tmp,x1,x2);
                huintdynamic_copy(x1,tmp);
            }
            else
            {
                huintdynamic_sub(tmp,x2,x1);
                huintdynamic_sub(x1,modulus,tmp);
            }
        }
        else
        {
            huintdynamic_sub(tmp,v,u);
            huintdynamic_copy(v,tmp);
            if(huintdynamic_compare(x2,x1)>=0)
            {
                huintdynamic_sub(tmp,x2,x1);
                huintdynamic_copy(x2,tmp);
            }
            else
            {
                huintdynamic_sub(tmp,x1,x2);
                huintdynamic_sub(x2,modulus,tmp);
            }
        }
        if(huintdynamic_t_is_zero(u) || huintdynamic_t_is_zero(v))
        {
            return false;
        }
        if(++steps>limit)
        {
            return false;
        }
    }
    if(huintdynamic_t_is_one(u))
    {
        huintdynamic_copy(result,x1);
    }
    else if(huintdynamic_t_is_one(v))
    {
        huintdynamic_copy(result,x2);
    }
    else
    {
        return false;
    }
    return true;
}

static bool hrsa_dynamic_mod_inverse_general(const huintdynamic_t *modulus,const huintdynamic_t *value,huintdynamic_t *result,
    huintdynamic_t *block_a,huintdynamic_t *block_b,huintdynamic_t *block_c,huintdynamic_t *block_d,
    huintdynamic_t *block_e,huintdynamic_t *block_f,huintdynamic_t *block_g)
{
    if((modulus==NULL) || (value==NULL) || (result==NULL) || (block_a==NULL) || (block_b==NULL)
            || (block_c==NULL) || (block_d==NULL) || (block_e==NULL) || (block_f==NULL) || (block_g==NULL))
    {
        return false;
    }
    if(huintdynamic_t_is_zero(value) || huintdynamic_t_is_zero(modulus) || huintdynamic_t_is_one(modulus))
    {
        return false;
    }
    huintdynamic_copy(block_a,modulus);
    huintdynamic_copy(block_b,value);
    huintdynamic_load_uint32(block_c,0);
    huintdynamic_load_uint32(block_d,1);
    huintdynamic_t *old_r=block_a;
    huintdynamic_t *r=block_b;
    size_t bits=huintdynamic_bits_count(modulus);
    if((bits==0) || (bits>(SIZE_MAX-128)/8))
    {
        return false;
    }
    const size_t limit=bits*8+128;
    size_t steps=0;
    bool ret=false;
    while(!huintdynamic_t_is_zero(r))
    {
        if(huintdynamic_t_is_one(old_r))
        {
            huintdynamic_copy(result,block_c);
            ret=true;
            break;
        }
        huintdynamic_div(old_r,block_f,block_g,block_e,old_r,r);
        huintdynamic_t *swap=old_r;
        old_r=r;
        r=swap;
        if(!hrsa_dynamic_mod_mul(block_g,block_e,block_d,modulus,block_f))
        {
            break;
        }
        if(huintdynamic_compare(block_c,block_g)>=0)
        {
            huintdynamic_sub(block_f,block_c,block_g);
        }
        else
        {
            huintdynamic_sub(block_e,block_g,block_c);
            huintdynamic_sub(block_f,modulus,block_e);
        }
        huintdynamic_copy(block_c,block_d);
        huintdynamic_copy(block_d,block_f);
        if(++steps>limit)
        {
            break;
        }
    }
    if(!ret && huintdynamic_t_is_zero(r) && huintdynamic_t_is_one(old_r))
    {
        huintdynamic_copy(result,block_c);
        ret=true;
    }
    return ret;
}

static bool hrsa_encipher_blinded(hrsa_context_t *ctx,uint8_t *cipher_message,const uint8_t *data_block,
    const hrsa_private_key_t *key,size_t key_bytes)
{
    huintdynamic_t *state0=hrsa_dynamic_block_mut(ctx,0);
    huintdynamic_t *state1=hrsa_dynamic_block_mut(ctx,1);
    huintdynamic_t *state2=hrsa_dynamic_block_mut(ctx,2);
    huintdynamic_t *state3=hrsa_dynamic_block_mut(ctx,3);
    huintdynamic_t *blk4=hrsa_dynamic_block_mut(ctx,4);
    huintdynamic_t *blk5=hrsa_dynamic_block_mut(ctx,5);
    huintdynamic_t *blk6=hrsa_dynamic_block_mut(ctx,6);
    huintdynamic_t *blk7=hrsa_dynamic_block_mut(ctx,7);
    const huintdynamic_t *key_n=hrsa_dynamic_block_const(key,0);
    const huintdynamic_t *key_d=hrsa_dynamic_block_const(key,1);
    if((state0==NULL) || (state1==NULL) || (state2==NULL) || (state3==NULL)
            || (blk4==NULL) || (blk5==NULL) || (blk6==NULL) || (blk7==NULL))
    {
        return false;
    }
    size_t n_bits=0;
    if(!hrsa_dynamic_number_bit_length(key_n,&n_bits) || (n_bits==0))
    {
        hrsa_dynamic_clear_context_blocks(ctx);
        return false;
    }
    bool inv_ok=false;
    for(size_t attempt=0; attempt<HRSA_DYNAMIC_BLIND_RANDOM_ATTEMPTS; attempt++)
    {
        if(!hrsa_dynamic_random_candidate(blk7,n_bits))
        {
            hrsa_dynamic_clear_context_blocks(ctx);
            return false;
        }
        if(huintdynamic_t_is_zero(blk7) || huintdynamic_t_is_one(blk7)
                || (huintdynamic_compare(blk7,key_n)>=0))
        {
            continue;
        }
        huintdynamic_power_mod(state0,state1,state2,state3,blk4,blk7,key_d,key_n);
        if(huintdynamic_bit(key_n,0))
        {
            inv_ok=hrsa_dynamic_mod_inverse_odd(key_n,blk7,blk6,state0,state1,state2,state3,blk5);
        }
        else
        {
            inv_ok=hrsa_dynamic_mod_inverse_general(key_n,blk7,blk6,state0,state1,state2,state3,blk5,blk6,blk7);
        }
        if(inv_ok)
        {
            break;
        }
    }
    if(!inv_ok)
    {
        hrsa_dynamic_clear_context_blocks(ctx);
        return false;
    }
    huintdynamic_load_uint32(blk7,0);
    huintdynamic_load_be(blk7,data_block,key_bytes);
    huintdynamic_div(state0,state1,state2,state3,blk7,key_n);
    huintdynamic_copy(blk7,state0);
    if(!hrsa_dynamic_mod_mul(blk5,blk7,blk6,key_n,state0))
    {
        hrsa_dynamic_clear_context_blocks(ctx);
        return false;
    }
    huintdynamic_power_mod(state0,state1,state2,state3,blk7,blk5,key_d,key_n);
    if(!hrsa_dynamic_mod_mul(blk5,blk7,blk4,key_n,state0))
    {
        hrsa_dynamic_clear_context_blocks(ctx);
        return false;
    }
    huintdynamic_store_be(blk5,cipher_message,key_bytes);
    hrsa_dynamic_clear_context_blocks(ctx);
    return true;
}
#endif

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
#if HRSA_BLINDING
    return hrsa_encipher_blinded(ctx,cipher_message,data_block,key,key_bytes);
#else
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
#endif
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
    const struct hrsa_dynamic_header *key_header=(const struct hrsa_dynamic_header *)(const void *)key;
    if(key_header->bits<HRSA_DYNAMIC_CRT_MIN_BITS)
    {
        return false;
    }
    size_t context_bits=hrsa_crt_context_bits(ctx);
    if((context_bits==0) || (context_bits<key_header->bits))
    {
        return false;
    }
    if(!hrsa_private_key_crt_is_ok(key))
    {
        return false;
    }
    size_t key_bytes=key_header->key_bytes;
    return hrsa_crt_encipher_huintdynamic(ctx,
        hrsa_dynamic_block_const(key,HRSA_DYNAMIC_CRT_INDEX_P),
        hrsa_dynamic_block_const(key,HRSA_DYNAMIC_CRT_INDEX_Q),
        hrsa_dynamic_block_const(key,HRSA_DYNAMIC_CRT_INDEX_DP),
        hrsa_dynamic_block_const(key,HRSA_DYNAMIC_CRT_INDEX_DQ),
        hrsa_dynamic_block_const(key,HRSA_DYNAMIC_CRT_INDEX_QINV),
        data_block,key_bytes,
        cipher_message,key_bytes);
}

static bool hrsa_keygen_dynamic_bytes_mod_small(const uint8_t *bytes,size_t bytes_length,uint32_t mod,uint32_t *remainder)
{
    if((bytes==NULL) || (mod==0) || (remainder==NULL))
    {
        return false;
    }
    uint32_t current=0;
    for(size_t i=0; i<bytes_length; i++)
    {
        current=(current*256U+bytes[i])%mod;
    }
    *remainder=current;
    return true;
}

static uint32_t hrsa_keygen_dynamic_small_inverse(uint32_t value,uint32_t modulus)
{
    int64_t t=0;
    int64_t new_t=1;
    int64_t r=modulus;
    int64_t new_r=value;
    while(new_r!=0)
    {
        int64_t q=r/new_r;
        int64_t tmp=t-q*new_t;
        t=new_t;
        new_t=tmp;
        tmp=r-q*new_r;
        r=new_r;
        new_r=tmp;
    }
    if(r!=1)
    {
        return 0;
    }
    if(t<0)
    {
        t+=modulus;
    }
    return (uint32_t)t;
}

static bool hrsa_keygen_dynamic_context_is_valid(const hrsa_keygen_context_t *ctx)
{
    if(!hrsa_dynamic_object_is_valid(ctx,HRSA_DYNAMIC_MAGIC_KEYGEN,HRSA_DYNAMIC_KEYGEN_BLOCKS))
    {
        return false;
    }
    const struct hrsa_dynamic_header *header=(const struct hrsa_dynamic_header *)(const void *)ctx;
    if((header->bits<HRSA_DYNAMIC_KEYGEN_MIN_BITS) || ((header->bits%HRSA_DYNAMIC_KEYGEN_BITS_MULTIPLE)!=0))
    {
        return false;
    }
    return true;
}

static void hrsa_keygen_dynamic_zero_context(hrsa_keygen_context_t *ctx)
{
    if(ctx==NULL)
    {
        return;
    }
    if(!hrsa_dynamic_object_is_valid(ctx,HRSA_DYNAMIC_MAGIC_KEYGEN,HRSA_DYNAMIC_KEYGEN_BLOCKS))
    {
        return;
    }
    const struct hrsa_dynamic_header *header=(const struct hrsa_dynamic_header *)(const void *)ctx;
    size_t size=header->size;
    hsecure_zero(ctx,size);
}

/* 返回值:1=通过Miller-Rabin,0=合数,-1=随机数失败 */
static int hrsa_keygen_dynamic_is_prime(hrsa_keygen_context_t *ctx,const huintdynamic_t *number)
{
    huintdynamic_t *tmp0=hrsa_dynamic_block_mut(ctx,HRSA_DYNAMIC_KEYGEN_TMP(0));
    huintdynamic_t *tmp1=hrsa_dynamic_block_mut(ctx,HRSA_DYNAMIC_KEYGEN_TMP(1));
    huintdynamic_t *tmp2=hrsa_dynamic_block_mut(ctx,HRSA_DYNAMIC_KEYGEN_TMP(2));
    huintdynamic_t *tmp3=hrsa_dynamic_block_mut(ctx,HRSA_DYNAMIC_KEYGEN_TMP(3));
    huintdynamic_t *tmp4=hrsa_dynamic_block_mut(ctx,HRSA_DYNAMIC_KEYGEN_TMP(4));
    huintdynamic_t *tmp5=hrsa_dynamic_block_mut(ctx,HRSA_DYNAMIC_KEYGEN_TMP(5));
    huintdynamic_t *tmp6=hrsa_dynamic_block_mut(ctx,HRSA_DYNAMIC_KEYGEN_TMP(6));
    huintdynamic_t *tmp7=hrsa_dynamic_block_mut(ctx,HRSA_DYNAMIC_KEYGEN_TMP(7));
    huintdynamic_t *tmp8=hrsa_dynamic_block_mut(ctx,HRSA_DYNAMIC_KEYGEN_TMP(8));
    huintdynamic_t *tmp9=hrsa_dynamic_block_mut(ctx,HRSA_DYNAMIC_KEYGEN_TMP(9));
    huintdynamic_t *tmp10=hrsa_dynamic_block_mut(ctx,HRSA_DYNAMIC_KEYGEN_TMP(10));
    huintdynamic_t *tmp11=hrsa_dynamic_block_mut(ctx,HRSA_DYNAMIC_KEYGEN_TMP(11));
    huintdynamic_t *tmp12=hrsa_dynamic_block_mut(ctx,HRSA_DYNAMIC_KEYGEN_TMP(12));
    huintdynamic_t *tmp13=hrsa_dynamic_block_mut(ctx,HRSA_DYNAMIC_KEYGEN_TMP(13));
    huintdynamic_t *tmp14=hrsa_dynamic_block_mut(ctx,HRSA_DYNAMIC_KEYGEN_TMP(14));
    huintdynamic_load_uint32(tmp4,1);
    huintdynamic_sub(tmp0,number,tmp4);
    size_t s=huintdynamic_ctz(tmp0);
    huintdynamic_copy(tmp1,tmp0);
    huintdynamic_right_shift(tmp1,tmp1,s);
    for(unsigned int round=0; round<HRSA_KEYGEN_MR_ROUNDS; round++)
    {
        uint32_t base=0;
        if(hgetrandom(&base,sizeof(base),0)!=(hgetrandom_ssize_t)sizeof(base))
        {
            return -1;
        }
        base=2U+(base%0xFFFFFFFDU);
        huintdynamic_load_uint32(tmp3,base);
        huintdynamic_power_mod(tmp8,tmp9,tmp10,tmp11,tmp2,tmp3,tmp1,number);
        if((huintdynamic_compare(tmp2,tmp4)==0) || (huintdynamic_compare(tmp2,tmp0)==0))
        {
            continue;
        }
        bool passed=false;
        for(size_t i=1; i<s; i++)
        {
            huintdynamic_mul(tmp12,tmp5,tmp2,tmp2);
            huintdynamic_div(tmp6,tmp13,tmp14,tmp7,tmp5,number);
            huintdynamic_copy(tmp2,tmp6);
            if(huintdynamic_compare(tmp2,tmp0)==0)
            {
                passed=true;
                break;
            }
            if(huintdynamic_compare(tmp2,tmp4)==0)
            {
                return 0;
            }
        }
        if(!passed)
        {
            return 0;
        }
    }
    return 1;
}

static bool hrsa_keygen_dynamic_generate_prime(hrsa_keygen_context_t *ctx,huintdynamic_t *prime)
{
    static const uint32_t small_primes[]=
    {
        3,5,7,11,13,17,19,23,29,31,37,41,43,47,53,59,61,67,71,73,
        79,83,89,97,101,103,107,109,113,127,131,137,139,149,151,157,
        163,167,173,179,181,191,193,197,199,211,223,227,229,233,239,
        241,251,257,263,269,271,277,281,283,293,307,311,313,317,331,
        337,347,349,353,359,367,373,379,383,389,397,401,409,419,421,
        431,433,439,443,449,457,461,463,467,479,487,491,499,503,509,
        521,523,541,547,557,563,569,571,577,587,593,599,601,607,613,
        617,619,631,641,643,647,653,659,661,673,677,683,691,701,709,
        719,727,733,739,743,751,757,761,769,773,787,797,809,811,821,
        823,827,829,839,853,857,859,863,877,881,883,887,907,911,919,
        929,937,941,947,953,967,971,977,983,991,997
    };
    const struct hrsa_dynamic_header *header=(const struct hrsa_dynamic_header *)(const void *)ctx;
    size_t prime_bits=header->bits/2;
    if((prime_bits%8)!=0)
    {
        return false;
    }
    size_t bytes_length=prime_bits/8;
    if(bytes_length==0)
    {
        return false;
    }
    huintdynamic_t *scratch=hrsa_dynamic_block_mut(ctx,HRSA_DYNAMIC_KEYGEN_INDEX_SCRATCH);
    if(scratch==NULL)
    {
        return false;
    }
    size_t scratch_words=huintdynamic_words_count(scratch);
    size_t fixed_val_words=sizeof(scratch->val)/sizeof(scratch->val[0]);
    if(scratch_words<=fixed_val_words)
    {
        return false;
    }
    size_t available_words=scratch_words-fixed_val_words;
    if(available_words>(SIZE_MAX/sizeof(uint32_t)))
    {
        return false;
    }
    size_t available_bytes=available_words*sizeof(uint32_t);
    if(bytes_length>available_bytes)
    {
        return false;
    }
    uint8_t *bytes=(uint8_t *)(void *)scratch+offsetof(huintdynamic_t,val)+sizeof(scratch->val);
    bool generated=false;
    for(size_t attempt=0; attempt<HRSA_KEYGEN_MAX_ATTEMPTS; attempt++)
    {
        if(hgetrandom(bytes,bytes_length,0)!=(hgetrandom_ssize_t)bytes_length)
        {
            break;
        }
        bytes[0]|=0xC0;
        bytes[bytes_length-1]|=0x01;
        bool divisible=false;
        for(size_t i=0; i<sizeof(small_primes)/sizeof(small_primes[0]); i++)
        {
            uint32_t remainder=0;
            if(hrsa_keygen_dynamic_bytes_mod_small(bytes,bytes_length,small_primes[i],&remainder) && (remainder==0))
            {
                divisible=true;
                break;
            }
        }
        if(divisible)
        {
            continue;
        }
        huintdynamic_load_be(prime,bytes,bytes_length);
        int prime_result=hrsa_keygen_dynamic_is_prime(ctx,prime);
        if(prime_result<0)
        {
            break;
        }
        if(prime_result>0)
        {
            generated=true;
            break;
        }
    }
    hsecure_zero(bytes,bytes_length);
    return generated;
}

static bool hrsa_keygen_dynamic_inverse_exponent(hrsa_keygen_context_t *ctx,const huintdynamic_t *exponent,const huintdynamic_t *modulus,huintdynamic_t *result)
{
    huintdynamic_t *tmp0=hrsa_dynamic_block_mut(ctx,HRSA_DYNAMIC_KEYGEN_TMP(0));
    huintdynamic_t *tmp4=hrsa_dynamic_block_mut(ctx,HRSA_DYNAMIC_KEYGEN_TMP(4));
    huintdynamic_t *tmp5=hrsa_dynamic_block_mut(ctx,HRSA_DYNAMIC_KEYGEN_TMP(5));
    huintdynamic_t *tmp6=hrsa_dynamic_block_mut(ctx,HRSA_DYNAMIC_KEYGEN_TMP(6));
    huintdynamic_t *tmp7=hrsa_dynamic_block_mut(ctx,HRSA_DYNAMIC_KEYGEN_TMP(7));
    huintdynamic_t *tmp8=hrsa_dynamic_block_mut(ctx,HRSA_DYNAMIC_KEYGEN_TMP(8));
    huintdynamic_t *tmp9=hrsa_dynamic_block_mut(ctx,HRSA_DYNAMIC_KEYGEN_TMP(9));
    uint32_t exponent_value=0;
    huintdynamic_store_uint32(exponent,&exponent_value);
    if(exponent_value==0)
    {
        return false;
    }
    huintdynamic_div(tmp4,tmp5,tmp6,tmp7,modulus,exponent);
    uint32_t modulus_mod_exponent=0;
    huintdynamic_store_uint32(tmp4,&modulus_mod_exponent);
    uint32_t inverse=hrsa_keygen_dynamic_small_inverse(modulus_mod_exponent,exponent_value);
    if(inverse==0)
    {
        return false;
    }
    uint32_t k=(exponent_value-inverse)%exponent_value;
    huintdynamic_load_uint32(tmp4,k);
    huintdynamic_mul(tmp8,tmp5,modulus,tmp4);
    huintdynamic_add(tmp5,tmp5,tmp0);
    huintdynamic_div(tmp9,tmp6,tmp7,result,tmp5,exponent);
    return huintdynamic_t_is_zero(tmp9);
}

size_t hrsa_keygen_context_size(size_t bits)
{
    if((bits<HRSA_DYNAMIC_KEYGEN_MIN_BITS) || ((bits%HRSA_DYNAMIC_KEYGEN_BITS_MULTIPLE)!=0))
    {
        return 0;
    }
    return hrsa_dynamic_object_size_internal(bits,HRSA_DYNAMIC_KEYGEN_BLOCKS);
}

hrsa_keygen_context_t *hrsa_keygen_context_init(void *buffer,size_t buffer_size,size_t bits)
{
    if(hrsa_keygen_context_size(bits)==0)
    {
        return NULL;
    }
    return (hrsa_keygen_context_t *)hrsa_dynamic_init_common(buffer,buffer_size,bits,HRSA_DYNAMIC_MAGIC_KEYGEN,HRSA_DYNAMIC_KEYGEN_BLOCKS);
}

static bool hrsa_keygen_dynamic_public_is_valid(const hrsa_public_key_t *key,size_t bits)
{
    if(!hrsa_dynamic_object_is_valid(key,HRSA_DYNAMIC_MAGIC_PUBLIC,HRSA_DYNAMIC_PUBLIC_BLOCKS))
    {
        return false;
    }
    const struct hrsa_dynamic_header *header=(const struct hrsa_dynamic_header *)(const void *)key;
    return header->bits==bits;
}

static bool hrsa_keygen_dynamic_private_is_valid(const hrsa_private_key_t *key,size_t bits)
{
    if(!hrsa_dynamic_object_is_valid(key,HRSA_DYNAMIC_MAGIC_PRIVATE,HRSA_DYNAMIC_PRIVATE_BLOCKS))
    {
        return false;
    }
    const struct hrsa_dynamic_header *header=(const struct hrsa_dynamic_header *)(const void *)key;
    return header->bits==bits;
}

static bool hrsa_keygen_dynamic_private_crt_is_valid(const hrsa_private_key_crt_t *key,size_t bits)
{
    if(!hrsa_dynamic_object_is_valid(key,HRSA_DYNAMIC_MAGIC_PRIVATE_CRT,HRSA_DYNAMIC_PRIVATE_CRT_BLOCKS))
    {
        return false;
    }
    const struct hrsa_dynamic_header *header=(const struct hrsa_dynamic_header *)(const void *)key;
    return header->bits==bits;
}

bool hrsa_keygen_with_exponent(hrsa_keygen_context_t *ctx,hrsa_public_key_t *public_key,hrsa_private_key_t *private_key,hrsa_private_key_crt_t *private_key_crt,uint32_t exponent)
{
    if((ctx==NULL) || ((public_key==NULL) && (private_key==NULL) && (private_key_crt==NULL)))
    {
        return false;
    }
    if(!hrsa_keygen_dynamic_context_is_valid(ctx))
    {
        return false;
    }
    const struct hrsa_dynamic_header *header=(const struct hrsa_dynamic_header *)(const void *)ctx;
    size_t bits=header->bits;
    if((public_key!=NULL) && !hrsa_keygen_dynamic_public_is_valid(public_key,bits))
    {
        return false;
    }
    if((private_key!=NULL) && !hrsa_keygen_dynamic_private_is_valid(private_key,bits))
    {
        return false;
    }
    if((private_key_crt!=NULL) && !hrsa_keygen_dynamic_private_crt_is_valid(private_key_crt,bits))
    {
        return false;
    }
    if((exponent<3U) || ((exponent&1U)==0))
    {
        return false;
    }
    huintdynamic_t *p=hrsa_dynamic_block_mut(ctx,HRSA_DYNAMIC_KEYGEN_INDEX_P);
    huintdynamic_t *q=hrsa_dynamic_block_mut(ctx,HRSA_DYNAMIC_KEYGEN_INDEX_Q);
    huintdynamic_t *n=hrsa_dynamic_block_mut(ctx,HRSA_DYNAMIC_KEYGEN_INDEX_N);
    huintdynamic_t *e=hrsa_dynamic_block_mut(ctx,HRSA_DYNAMIC_KEYGEN_INDEX_E);
    huintdynamic_t *d=hrsa_dynamic_block_mut(ctx,HRSA_DYNAMIC_KEYGEN_INDEX_D);
    huintdynamic_t *dp=hrsa_dynamic_block_mut(ctx,HRSA_DYNAMIC_KEYGEN_INDEX_DP);
    huintdynamic_t *dq=hrsa_dynamic_block_mut(ctx,HRSA_DYNAMIC_KEYGEN_INDEX_DQ);
    huintdynamic_t *qinv=hrsa_dynamic_block_mut(ctx,HRSA_DYNAMIC_KEYGEN_INDEX_QINV);
    huintdynamic_t *tmp0=hrsa_dynamic_block_mut(ctx,HRSA_DYNAMIC_KEYGEN_TMP(0));
    huintdynamic_t *tmp1=hrsa_dynamic_block_mut(ctx,HRSA_DYNAMIC_KEYGEN_TMP(1));
    huintdynamic_t *tmp2=hrsa_dynamic_block_mut(ctx,HRSA_DYNAMIC_KEYGEN_TMP(2));
    huintdynamic_t *tmp3=hrsa_dynamic_block_mut(ctx,HRSA_DYNAMIC_KEYGEN_TMP(3));
    huintdynamic_t *tmp5=hrsa_dynamic_block_mut(ctx,HRSA_DYNAMIC_KEYGEN_TMP(5));
    huintdynamic_t *tmp6=hrsa_dynamic_block_mut(ctx,HRSA_DYNAMIC_KEYGEN_TMP(6));
    huintdynamic_t *tmp7=hrsa_dynamic_block_mut(ctx,HRSA_DYNAMIC_KEYGEN_TMP(7));
    huintdynamic_t *tmp8=hrsa_dynamic_block_mut(ctx,HRSA_DYNAMIC_KEYGEN_TMP(8));
    huintdynamic_t *tmp9=hrsa_dynamic_block_mut(ctx,HRSA_DYNAMIC_KEYGEN_TMP(9));
    huintdynamic_t *tmp10=hrsa_dynamic_block_mut(ctx,HRSA_DYNAMIC_KEYGEN_TMP(10));
    huintdynamic_t *tmp11=hrsa_dynamic_block_mut(ctx,HRSA_DYNAMIC_KEYGEN_TMP(11));
    huintdynamic_t *tmp12=hrsa_dynamic_block_mut(ctx,HRSA_DYNAMIC_KEYGEN_TMP(12));
    huintdynamic_t *tmp13=hrsa_dynamic_block_mut(ctx,HRSA_DYNAMIC_KEYGEN_TMP(13));
    bool ret=false;
    huintdynamic_load_uint32(e,exponent);
    for(size_t attempt=0; attempt<HRSA_DYNAMIC_KEYGEN_ATTEMPTS; attempt++)
    {
        if(!hrsa_keygen_dynamic_generate_prime(ctx,p))
        {
            goto exit;
        }
        bool q_generated=false;
        for(size_t q_attempt=0; q_attempt<HRSA_DYNAMIC_KEYGEN_Q_ATTEMPTS; q_attempt++)
        {
            if(!hrsa_keygen_dynamic_generate_prime(ctx,q))
            {
                goto exit;
            }
            if(huintdynamic_compare(p,q)!=0)
            {
                q_generated=true;
                break;
            }
        }
        if(!q_generated)
        {
            goto exit;
        }
        huintdynamic_load_uint32(tmp0,1);
        huintdynamic_mul(tmp12,n,p,q);
        huintdynamic_sub(tmp1,p,tmp0);
        huintdynamic_sub(tmp2,q,tmp0);
        huintdynamic_mul(tmp12,tmp3,tmp1,tmp2);
        if(!hrsa_keygen_dynamic_inverse_exponent(ctx,e,tmp3,d))
        {
            continue;
        }
        huintdynamic_div(dp,tmp5,tmp6,tmp7,d,tmp1);
        huintdynamic_div(dq,tmp5,tmp6,tmp7,d,tmp2);
        huintdynamic_div(tmp8,tmp5,tmp6,tmp7,q,p);
        huintdynamic_sub(tmp9,tmp1,tmp0);
        huintdynamic_copy(tmp13,tmp8);
        huintdynamic_power_mod(tmp8,tmp10,tmp11,tmp12,qinv,tmp13,tmp9,p);
        if(huintdynamic_t_is_zero(qinv))
        {
            continue;
        }
        if(public_key!=NULL)
        {
            huintdynamic_copy(hrsa_dynamic_block_mut(public_key,0),n);
            huintdynamic_copy(hrsa_dynamic_block_mut(public_key,1),e);
        }
        if(private_key!=NULL)
        {
            huintdynamic_copy(hrsa_dynamic_block_mut(private_key,0),n);
            huintdynamic_copy(hrsa_dynamic_block_mut(private_key,1),d);
        }
        if(private_key_crt!=NULL)
        {
            huintdynamic_copy(hrsa_dynamic_block_mut(private_key_crt,HRSA_DYNAMIC_CRT_INDEX_N),n);
            huintdynamic_copy(hrsa_dynamic_block_mut(private_key_crt,HRSA_DYNAMIC_CRT_INDEX_E),e);
            huintdynamic_copy(hrsa_dynamic_block_mut(private_key_crt,HRSA_DYNAMIC_CRT_INDEX_D),d);
            huintdynamic_copy(hrsa_dynamic_block_mut(private_key_crt,HRSA_DYNAMIC_CRT_INDEX_P),p);
            huintdynamic_copy(hrsa_dynamic_block_mut(private_key_crt,HRSA_DYNAMIC_CRT_INDEX_Q),q);
            huintdynamic_copy(hrsa_dynamic_block_mut(private_key_crt,HRSA_DYNAMIC_CRT_INDEX_DP),dp);
            huintdynamic_copy(hrsa_dynamic_block_mut(private_key_crt,HRSA_DYNAMIC_CRT_INDEX_DQ),dq);
            huintdynamic_copy(hrsa_dynamic_block_mut(private_key_crt,HRSA_DYNAMIC_CRT_INDEX_QINV),qinv);
        }
        ret=true;
        break;
    }
exit:
    hrsa_keygen_dynamic_zero_context(ctx);
    return ret;
}

bool hrsa_keygen(hrsa_keygen_context_t *ctx,hrsa_public_key_t *public_key,hrsa_private_key_t *private_key,hrsa_private_key_crt_t *private_key_crt)
{
    return hrsa_keygen_with_exponent(ctx,public_key,private_key,private_key_crt,65537U);
}
