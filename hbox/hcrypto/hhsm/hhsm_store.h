/***************************************************************
 * Name:      hhsm_store.h
 * Purpose:   声明HBox HSM持久化存储回调、加密备份恢复接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-20
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HHSM_STORE_H__
#define __HHSM_STORE_H__
#include "hhsm_types.h"

#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#define HHSM_STORE_ABI_VERSION                  (1U)

/*
 * 持久化存储回调。所有回调不得在HSM内部锁持有期间调用。
 *  - load: 查询时data可为NULL，返回所需长度与当前generation；不存在返回HHSM_ERR_NOT_FOUND；
 *    缓冲区不足返回HHSM_ERR_BUFFER_TOO_SMALL并写回所需长度。
 *  - store: 原子比较交换，仅当当前generation==expected_generation时写入并设置new_generation；
 *    冲突返回HHSM_ERR_CONFLICT，expected_generation为0表示要求记录不存在。
 *  - remove: 仅当当前generation==expected_generation时删除，否则返回HHSM_ERR_CONFLICT。
 *  - 存储实现无需解析数据内容，必须完整保存二进制blob与generation。
 */
typedef struct hhsm_store_ops
{
    uint32_t abi_version;
    uint32_t struct_size;
    hhsm_error_t (*load)(void *usr,const char *key,uint8_t *data,size_t *length,uint64_t *generation);
    hhsm_error_t (*store)(void *usr,const char *key,const uint8_t *data,size_t length,uint64_t expected_generation,uint64_t new_generation);
    hhsm_error_t (*remove)(void *usr,const char *key,uint64_t expected_generation);
} hhsm_store_ops_t;

void hhsm_store_ops_init(hhsm_store_ops_t *ops);

/* 内存存储实现，供测试与无文件系统环境使用。 */
typedef struct hhsm_memory_store_config
{
    uint32_t struct_size;
    uint32_t max_entries;
    uint32_t max_value_bytes;
    uint32_t max_key_length;
} hhsm_memory_store_config_t;

void hhsm_memory_store_config_init(hhsm_memory_store_config_t *config);
hhsm_error_t hhsm_memory_store_create(const hhsm_memory_store_config_t *config,hhsm_store_ops_t *out_ops,void **out_usr);
void hhsm_memory_store_destroy(void *usr);
hhsm_error_t hhsm_memory_store_load(void *usr,const char *key,uint8_t *data,size_t *length,uint64_t *generation);
hhsm_error_t hhsm_memory_store_store(void *usr,const char *key,const uint8_t *data,size_t length,uint64_t expected_generation,uint64_t new_generation);
hhsm_error_t hhsm_memory_store_remove(void *usr,const char *key,uint64_t expected_generation);

/*
 * 加密备份/恢复参数。passphrase仅在该次调用内使用，不保留。
 * 备份导出与恢复仅允许通过会话级接口执行：会话须为已登录的SO读写会话并具备
 * HHSM_PERM_BACKUP权限。导出仅允许导出会话所在槽位；恢复已初始化槽位必须指定
 * HHSM_BACKUP_FLAG_OVERWRITE且会话须位于同一槽位；恢复未初始化槽位可由同一
 * provider内已认证的SO读写会话授权。restore通过generation与格式版本防止回滚。
 */
#define HHSM_BACKUP_FLAG_ALLOW_MIGRATION        (1U << 0)
#define HHSM_BACKUP_FLAG_OVERWRITE              (1U << 1)
#define HHSM_BACKUP_FLAG_MASK                   (HHSM_BACKUP_FLAG_ALLOW_MIGRATION | \
                                                 HHSM_BACKUP_FLAG_OVERWRITE)

typedef struct hhsm_backup_params
{
    uint32_t struct_size;
    uint32_t flags;
    uint32_t kdf_iterations;
    uint32_t reserved;
    const uint8_t *passphrase;
    size_t passphrase_length;
} hhsm_backup_params_t;

void hhsm_backup_params_init(hhsm_backup_params_t *params);
hhsm_error_t hhsm_session_backup_export(hhsm_session_t *session,hhsm_slot_id_t slot_id,
                                        const hhsm_backup_params_t *params,
                                        uint8_t *output,size_t output_capacity,size_t *output_length);
hhsm_error_t hhsm_session_backup_restore(hhsm_session_t *session,hhsm_slot_id_t slot_id,
                                         const hhsm_backup_params_t *params,
                                         const uint8_t *input,size_t input_length);
/* 旧provider级接口保留符号与参数布局，默认拒绝并返回HHSM_ERR_ACCESS_DENIED。 */
hhsm_error_t hhsm_backup_export(hhsm_provider_t *provider,hhsm_slot_id_t slot_id,
                                const hhsm_backup_params_t *params,
                                uint8_t *output,size_t output_capacity,size_t *output_length);
hhsm_error_t hhsm_backup_restore(hhsm_provider_t *provider,hhsm_slot_id_t slot_id,
                                 const hhsm_backup_params_t *params,
                                 const uint8_t *input,size_t input_length);

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __HHSM_STORE_H__
