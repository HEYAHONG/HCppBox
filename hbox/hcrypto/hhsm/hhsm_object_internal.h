/***************************************************************
 * Name:      hhsm_object_internal.h
 * Purpose:   声明hhsm对象存储内部结构与通用策略辅助
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-20
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HHSM_OBJECT_INTERNAL_H__
#define __HHSM_OBJECT_INTERNAL_H__
#include "hhsm_internal.h"

#define HHSM_OBJECT_HANDLE_SLOT_SHIFT       (48U)
#define HHSM_OBJECT_HANDLE_INDEX_SHIFT      (32U)
#define HHSM_OBJECT_HANDLE_SLOT_MASK        (UINT64_C(0xFFFF))
#define HHSM_OBJECT_HANDLE_INDEX_MASK       (UINT64_C(0xFFFF))
#define HHSM_OBJECT_HANDLE_GENERATION_MASK  (UINT64_C(0xFFFFFFFF))

/* 包装blob明文编码上限（头部字段+属性+机制+标签+ID+材料）。 */
#define HHSM_OBJECT_WRAP_PLAINTEXT_MAX (64U + HHSM_OBJECT_MAX_MECHANISMS * 4U + \
                                        HHSM_OBJECT_ID_MAX + HHSM_OBJECT_LABEL_MAX + \
                                        HHSM_SOFT_MAX_OBJECT_BYTES)
#define HHSM_OBJECT_WRAP_BLOB_MAX (8U + 4U + HHSM_SOFT_PERSIST_NONCE_LENGTH + 4U + \
                                   HHSM_OBJECT_WRAP_PLAINTEXT_MAX + HHSM_SOFT_PERSIST_TAG_LENGTH)

typedef struct hhsm_object_record
{
    bool in_use;
    hhsm_object_id_t object_id;
    uint64_t handle_refs;
    uint64_t state_refs;
    uint32_t handle_generation;
    bool stateful_failed;
    bool stateful_failed_dirty;
    hhsm_object_class_t object_class;
    uint32_t flags;
    uint32_t usage;
    hhsm_mechanism_t algorithm;
    uint32_t allowed_mechanism_count;
    hhsm_mechanism_t allowed_mechanisms[HHSM_OBJECT_MAX_MECHANISMS];
    uint32_t id_length;
    uint8_t id[HHSM_OBJECT_ID_MAX];
    char label[HHSM_OBJECT_LABEL_MAX];
    uint32_t generation;
    uint64_t created_ms;
    uint64_t modified_ms;
    size_t material_length;
    uint8_t material[HHSM_SOFT_MAX_OBJECT_BYTES];
} hhsm_object_record_t;

typedef struct hhsm_state_record
{
    bool in_use;
    hhsm_object_id_t object_id;
    uint64_t generation;
    size_t length;
    uint8_t data[HHSM_SOFT_MAX_STATE_BYTES];
} hhsm_state_record_t;

static inline void hhsm_put_u32_le(uint8_t *out,uint32_t value)
{
    out[0]=(uint8_t)(value & 0xFFU);
    out[1]=(uint8_t)((value >> 8U) & 0xFFU);
    out[2]=(uint8_t)((value >> 16U) & 0xFFU);
    out[3]=(uint8_t)((value >> 24U) & 0xFFU);
}

static inline uint32_t hhsm_get_u32_le(const uint8_t *in)
{
    return ((uint32_t)in[0]) | ((uint32_t)in[1] << 8U) |
           ((uint32_t)in[2] << 16U) | ((uint32_t)in[3] << 24U);
}

static inline void hhsm_put_u64_le(uint8_t *out,uint64_t value)
{
    for(size_t i=0;i<8U;i++)
    {
        out[i]=(uint8_t)((value >> (8U*i)) & 0xFFU);
    }
}

static inline uint64_t hhsm_get_u64_le(const uint8_t *in)
{
    uint64_t value=0U;
    for(size_t i=0;i<8U;i++)
    {
        value|=((uint64_t)in[i]) << (8U*i);
    }
    return value;
}

bool hhsm_object_class_is_key(hhsm_object_class_t object_class);
bool hhsm_mechanism_is_valid(hhsm_mechanism_t mechanism);
bool hhsm_object_kind_usage(hhsm_operation_kind_t kind,uint32_t *usage);
hhsm_error_t hhsm_object_normalize_mechanisms(const hhsm_mechanism_t *input,uint32_t count,
        hhsm_mechanism_t *output,uint32_t *output_count);
hhsm_error_t hhsm_object_normalize_record(hhsm_object_record_t *record,const uint8_t *material,
        size_t material_length,bool import_requires_material,uint64_t now_ms);
hhsm_error_t hhsm_object_apply_update(hhsm_object_record_t *record,const hhsm_object_update_params_t *params,
        uint64_t now_ms);
hhsm_error_t hhsm_object_check_usage(const hhsm_object_record_t *record,hhsm_operation_kind_t kind,
        hhsm_mechanism_t mechanism);
hhsm_error_t hhsm_object_check_plain_export(const hhsm_object_record_t *record);
hhsm_error_t hhsm_object_check_wrap_export(const hhsm_object_record_t *record);
void hhsm_object_attributes_from_record(const hhsm_object_record_t *record,hhsm_object_attributes_t *attributes);
bool hhsm_object_find_match(const hhsm_object_record_t *record,const hhsm_object_find_params_t *filter);
uint64_t hhsm_object_handle_encode(hhsm_slot_id_t slot_id,size_t index,uint32_t handle_generation);
hhsm_error_t hhsm_object_handle_decode(uint64_t handle,hhsm_slot_id_t *slot_id,size_t *index,uint32_t *handle_generation);
hhsm_object_record_t *hhsm_object_record_lookup(hhsm_object_record_t *records,size_t capacity,
        hhsm_slot_id_t slot_id,uint64_t handle);
hhsm_object_record_t *hhsm_object_record_find_id(hhsm_object_record_t *records,size_t capacity,
        hhsm_object_id_t object_id);
hhsm_object_record_t *hhsm_object_record_alloc(hhsm_object_record_t *records,size_t capacity,
        hhsm_slot_id_t slot_id,uint64_t *next_object_id,uint64_t *out_handle,hhsm_error_t *out_error);
hhsm_state_record_t *hhsm_state_record_lookup(hhsm_state_record_t *states,size_t capacity,
        hhsm_object_id_t object_id);
hhsm_state_record_t *hhsm_state_record_alloc(hhsm_state_record_t *states,size_t capacity,
        hhsm_object_id_t object_id);
hhsm_error_t hhsm_object_wrap_record(const hhsm_object_record_t *wrapping_key,
        const hhsm_object_record_t *target,uint8_t *output,size_t output_capacity,size_t *output_length);
hhsm_error_t hhsm_object_unwrap_record(const hhsm_object_record_t *wrapping_key,
        const uint8_t *wrapped,size_t wrapped_length,hhsm_object_record_t *out_record);

#endif // __HHSM_OBJECT_INTERNAL_H__
