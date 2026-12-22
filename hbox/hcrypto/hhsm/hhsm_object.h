/***************************************************************
 * Name:      hhsm_object.h
 * Purpose:   声明HBox HSM对象模型、属性策略与句柄接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-20
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HHSM_OBJECT_H__
#define __HHSM_OBJECT_H__
#include "hhsm_types.h"

#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

/*
 * 对象属性标志。
 *  - SENSITIVE: 对象秘密不得明文导出；私钥与秘密密钥始终置位。
 *  - EXTRACTABLE: 允许通过受策略保护的包装通道导出。
 *  - NEVER_EXTRACTABLE: 永不可导出，优先于EXTRACTABLE，且置位后不可清除。
 *  - TRUSTED/MODIFIABLE/COPYABLE/DESTROYABLE: 对象策略属性。
 */
#define HHSM_OBJECT_FLAG_NONE                   (0U)
#define HHSM_OBJECT_FLAG_SENSITIVE              (1U << 0)
#define HHSM_OBJECT_FLAG_EXTRACTABLE            (1U << 1)
#define HHSM_OBJECT_FLAG_NEVER_EXTRACTABLE      (1U << 2)
#define HHSM_OBJECT_FLAG_TRUSTED                (1U << 3)
#define HHSM_OBJECT_FLAG_MODIFIABLE             (1U << 4)
#define HHSM_OBJECT_FLAG_COPYABLE               (1U << 5)
#define HHSM_OBJECT_FLAG_DESTROYABLE            (1U << 6)
#define HHSM_OBJECT_FLAG_MASK                   (HHSM_OBJECT_FLAG_SENSITIVE | \
                                                 HHSM_OBJECT_FLAG_EXTRACTABLE | \
                                                 HHSM_OBJECT_FLAG_NEVER_EXTRACTABLE | \
                                                 HHSM_OBJECT_FLAG_TRUSTED | \
                                                 HHSM_OBJECT_FLAG_MODIFIABLE | \
                                                 HHSM_OBJECT_FLAG_COPYABLE | \
                                                 HHSM_OBJECT_FLAG_DESTROYABLE)

/* 对象用途位，与操作入口一一对应。 */
#define HHSM_OBJECT_USAGE_NONE                  (0U)
#define HHSM_OBJECT_USAGE_SIGN                  (1U << 0)
#define HHSM_OBJECT_USAGE_VERIFY                (1U << 1)
#define HHSM_OBJECT_USAGE_ENCRYPT               (1U << 2)
#define HHSM_OBJECT_USAGE_DECRYPT               (1U << 3)
#define HHSM_OBJECT_USAGE_WRAP                  (1U << 4)
#define HHSM_OBJECT_USAGE_UNWRAP                (1U << 5)
#define HHSM_OBJECT_USAGE_DERIVE                (1U << 6)
#define HHSM_OBJECT_USAGE_MASK                  (HHSM_OBJECT_USAGE_SIGN | \
                                                 HHSM_OBJECT_USAGE_VERIFY | \
                                                 HHSM_OBJECT_USAGE_ENCRYPT | \
                                                 HHSM_OBJECT_USAGE_DECRYPT | \
                                                 HHSM_OBJECT_USAGE_WRAP | \
                                                 HHSM_OBJECT_USAGE_UNWRAP | \
                                                 HHSM_OBJECT_USAGE_DERIVE)

#define HHSM_OBJECT_CREATE_FLAG_IMPORT          (1U << 0)
#define HHSM_OBJECT_CREATE_FLAG_GENERATE        (1U << 1)

#define HHSM_OBJECT_COPY_FLAG_SET_LABEL         (1U << 0)
#define HHSM_OBJECT_COPY_FLAG_SET_ID            (1U << 1)
#define HHSM_OBJECT_COPY_FLAG_MASK              (HHSM_OBJECT_COPY_FLAG_SET_LABEL | \
                                                 HHSM_OBJECT_COPY_FLAG_SET_ID)

#define HHSM_OBJECT_UPDATE_LABEL                (1U << 0)
#define HHSM_OBJECT_UPDATE_ID                   (1U << 1)
#define HHSM_OBJECT_UPDATE_USAGE                (1U << 2)
#define HHSM_OBJECT_UPDATE_FLAGS                (1U << 3)
#define HHSM_OBJECT_UPDATE_MECHANISMS           (1U << 4)
#define HHSM_OBJECT_UPDATE_MASK                 (HHSM_OBJECT_UPDATE_LABEL | \
                                                 HHSM_OBJECT_UPDATE_ID | \
                                                 HHSM_OBJECT_UPDATE_USAGE | \
                                                 HHSM_OBJECT_UPDATE_FLAGS | \
                                                 HHSM_OBJECT_UPDATE_MECHANISMS)

#define HHSM_OBJECT_FIND_MATCH_CLASS            (1U << 0)
#define HHSM_OBJECT_FIND_MATCH_LABEL            (1U << 1)
#define HHSM_OBJECT_FIND_MATCH_ID               (1U << 2)
#define HHSM_OBJECT_FIND_MATCH_MASK             (HHSM_OBJECT_FIND_MATCH_CLASS | \
                                                 HHSM_OBJECT_FIND_MATCH_LABEL | \
                                                 HHSM_OBJECT_FIND_MATCH_ID)

/* 对象创建/导入模板。material仅用于输入，不在对象元数据中保留指针。
 * 解包时material_length表示期望的密钥材料长度，须与包装信封一致。 */
typedef struct hhsm_object_template
{
    uint32_t struct_size;
    hhsm_object_class_t object_class;
    uint32_t flags;
    uint32_t usage;
    hhsm_mechanism_t algorithm;
    hhsm_mechanism_t allowed_mechanisms[HHSM_OBJECT_MAX_MECHANISMS];
    uint32_t allowed_mechanism_count;
    uint8_t id[HHSM_OBJECT_ID_MAX];
    uint32_t id_length;
    char label[HHSM_OBJECT_LABEL_MAX];
    const uint8_t *material;
    size_t material_length;
    uint32_t create_flags;
    uint32_t reserved;
    const hhsm_mechanism_params_t *parameters;  /**< 生成/导入可选机制参数（如密钥位宽/曲线） */
} hhsm_object_template_t;

typedef struct hhsm_object_attributes
{
    uint32_t struct_size;
    hhsm_object_id_t object_id;
    hhsm_object_class_t object_class;
    uint32_t flags;
    uint32_t usage;
    hhsm_mechanism_t algorithm;
    uint32_t generation;
    uint32_t allowed_mechanism_count;
    uint32_t id_length;
    uint32_t material_length;
    uint64_t created_ms;
    uint64_t modified_ms;
    hhsm_mechanism_t allowed_mechanisms[HHSM_OBJECT_MAX_MECHANISMS];
    uint8_t id[HHSM_OBJECT_ID_MAX];
    char label[HHSM_OBJECT_LABEL_MAX];
} hhsm_object_attributes_t;

typedef struct hhsm_object_update_params
{
    uint32_t struct_size;
    uint32_t update_mask;
    uint32_t flags;
    uint32_t usage;
    hhsm_mechanism_t allowed_mechanisms[HHSM_OBJECT_MAX_MECHANISMS];
    uint32_t allowed_mechanism_count;
    uint8_t id[HHSM_OBJECT_ID_MAX];
    uint32_t id_length;
    char label[HHSM_OBJECT_LABEL_MAX];
} hhsm_object_update_params_t;

typedef struct hhsm_object_copy_params
{
    uint32_t struct_size;
    uint32_t flags;
    char label[HHSM_OBJECT_LABEL_MAX];
    uint8_t id[HHSM_OBJECT_ID_MAX];
    uint32_t id_length;
    uint32_t reserved;
} hhsm_object_copy_params_t;

typedef struct hhsm_object_rotate_params
{
    uint32_t struct_size;
    uint32_t flags;
    uint64_t expected_generation;
    const uint8_t *new_material;
    size_t new_material_length;
} hhsm_object_rotate_params_t;

typedef struct hhsm_object_find_params
{
    uint32_t struct_size;
    uint32_t match_flags;
    hhsm_object_class_t object_class;
    uint8_t id[HHSM_OBJECT_ID_MAX];
    uint32_t id_length;
    char label[HHSM_OBJECT_LABEL_MAX];
} hhsm_object_find_params_t;

typedef struct hhsm_object_operation_request
{
    uint32_t struct_size;
    hhsm_operation_kind_t kind;
    hhsm_mechanism_t mechanism;
    uint32_t flags;
    const uint8_t *input;
    size_t input_length;
    uint8_t *output;
    size_t output_capacity;
    size_t *output_length;
    const hhsm_mechanism_params_t *parameters;  /**< 机制参数，可为NULL使用默认参数 */
} hhsm_object_operation_request_t;

typedef struct hhsm_atomic_state_info
{
    uint32_t struct_size;
    hhsm_object_id_t object_id;
    uint64_t generation;
    uint32_t length;
    uint32_t reserved;
} hhsm_atomic_state_info_t;

void hhsm_object_template_init(hhsm_object_template_t *params);
void hhsm_object_update_params_init(hhsm_object_update_params_t *params);
void hhsm_object_copy_params_init(hhsm_object_copy_params_t *params);
void hhsm_object_rotate_params_init(hhsm_object_rotate_params_t *params);
void hhsm_object_find_params_init(hhsm_object_find_params_t *params);
void hhsm_object_operation_request_init(hhsm_object_operation_request_t *request);

/* 对象生命周期与查询。 */
hhsm_error_t hhsm_object_create(hhsm_session_t *session,const hhsm_object_template_t *params,hhsm_object_t **out_object);
hhsm_error_t hhsm_object_import(hhsm_session_t *session,const hhsm_object_template_t *params,hhsm_object_t **out_object);
hhsm_error_t hhsm_object_generate(hhsm_session_t *session,const hhsm_object_template_t *params,hhsm_object_t **out_object);
hhsm_error_t hhsm_object_open(hhsm_session_t *session,hhsm_object_id_t object_id,hhsm_object_t **out_object);
hhsm_error_t hhsm_object_close(hhsm_object_t *object);
hhsm_error_t hhsm_object_get_attributes(hhsm_object_t *object,hhsm_object_attributes_t *attributes);
hhsm_error_t hhsm_object_update_attributes(hhsm_object_t *object,const hhsm_object_update_params_t *params,hhsm_object_attributes_t *attributes);
hhsm_error_t hhsm_object_find(hhsm_session_t *session,const hhsm_object_find_params_t *filter,hhsm_object_id_t *object_ids,size_t *count);
hhsm_error_t hhsm_object_enumerate(hhsm_session_t *session,hhsm_object_class_t object_class,hhsm_object_id_t *object_ids,size_t *count);
hhsm_error_t hhsm_object_destroy(hhsm_object_t *object);
hhsm_error_t hhsm_object_copy(hhsm_object_t *object,const hhsm_object_copy_params_t *params,hhsm_object_t **out_object);
hhsm_error_t hhsm_object_rotate(hhsm_object_t *object,const hhsm_object_rotate_params_t *params,hhsm_object_attributes_t *attributes);

/* 明文导出仅允许非敏感的公钥/证书/数据对象；密钥必须使用包装通道。 */
hhsm_error_t hhsm_object_export(hhsm_object_t *object,uint8_t *output,size_t output_capacity,size_t *output_length);
hhsm_error_t hhsm_object_wrap_key(hhsm_object_t *wrapping_key,hhsm_object_t *target,uint8_t *output,size_t output_capacity,size_t *output_length);
hhsm_error_t hhsm_object_unwrap_key(hhsm_object_t *wrapping_key,const hhsm_object_template_t *params,const uint8_t *wrapped,size_t wrapped_length,hhsm_object_t **out_object);
/* 扩展包装入口：显式机制参数(AES Key Wrap/PAD、RSA OAEP/RSASVE、KEM混合包装)；旧入口保持既有包装格式兼容。 */
hhsm_error_t hhsm_object_wrap_key_ex(hhsm_object_t *wrapping_key,hhsm_object_t *target,
        const hhsm_mechanism_params_t *mechanism_params,
        uint8_t *output,size_t output_capacity,size_t *output_length);
hhsm_error_t hhsm_object_unwrap_key_ex(hhsm_object_t *wrapping_key,
        const hhsm_mechanism_params_t *mechanism_params,
        const hhsm_object_template_t *params,const uint8_t *wrapped,size_t wrapped_length,
        hhsm_object_t **out_object);
/* 派生新密钥对象：默认敏感且不可导出，结果材料写入策略保护的新对象。 */
hhsm_error_t hhsm_object_derive_key(hhsm_object_t *key,
        const hhsm_object_operation_request_t *request,
        const hhsm_object_template_t *derived_template,
        hhsm_object_t **out_object);

/* 机制调用扩展入口：策略校验先行，未实现机制返回HHSM_ERR_NOT_SUPPORTED。 */
hhsm_error_t hhsm_object_check_operation(hhsm_object_t *object,hhsm_operation_kind_t kind,hhsm_mechanism_t mechanism);
hhsm_error_t hhsm_object_use(hhsm_object_t *object,const hhsm_object_operation_request_t *request);

/* 通用原子状态句柄，供后续有状态签名机制使用。 */
hhsm_error_t hhsm_atomic_state_open(hhsm_object_t *object,hhsm_atomic_state_t **out_state);
hhsm_error_t hhsm_atomic_state_get_info(hhsm_atomic_state_t *state,hhsm_atomic_state_info_t *info);
hhsm_error_t hhsm_atomic_state_read(hhsm_atomic_state_t *state,uint8_t *data,size_t *length,uint64_t *generation);
hhsm_error_t hhsm_atomic_state_compare_and_swap(hhsm_atomic_state_t *state,uint64_t expected_generation,const uint8_t *data,size_t length,uint64_t *new_generation);
hhsm_error_t hhsm_atomic_state_close(hhsm_atomic_state_t *state);

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __HHSM_OBJECT_H__
