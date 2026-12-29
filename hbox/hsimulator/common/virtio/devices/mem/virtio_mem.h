/***************************************************************
 * Name:      virtio_mem.h
 * Purpose:   声明virtio-mem设备接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_VIRTIO_DEVICE_MEM_H__
#define __HS_COMMON_VIRTIO_DEVICE_MEM_H__
#include "../../virtio.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#ifndef HS_COMMON_VIRTIO_MEM_QUEUE_SIZE_MAX
#define HS_COMMON_VIRTIO_MEM_QUEUE_SIZE_MAX 64u
#endif
#ifndef HS_COMMON_VIRTIO_MEM_MAX_BLOCKS
#define HS_COMMON_VIRTIO_MEM_MAX_BLOCKS 4096u
#endif
#define HS_COMMON_VIRTIO_MEM_ROLE_REQUEST 1u

#define HS_COMMON_VIRTIO_MEM_F_ACPI_PXM 0u
#define HS_COMMON_VIRTIO_MEM_F_UNPLUGGED_INACCESSIBLE 1u
#define HS_COMMON_VIRTIO_MEM_F_PERSISTENT_SUSPEND 2u

#define HS_COMMON_VIRTIO_MEM_REQ_PLUG 0u
#define HS_COMMON_VIRTIO_MEM_REQ_UNPLUG 1u
#define HS_COMMON_VIRTIO_MEM_REQ_UNPLUG_ALL 2u
#define HS_COMMON_VIRTIO_MEM_REQ_STATE 3u

#define HS_COMMON_VIRTIO_MEM_RESP_ACK 0u
#define HS_COMMON_VIRTIO_MEM_RESP_NACK 1u
#define HS_COMMON_VIRTIO_MEM_RESP_BUSY 2u
#define HS_COMMON_VIRTIO_MEM_RESP_ERROR 3u

#define HS_COMMON_VIRTIO_MEM_STATE_PLUGGED 0u
#define HS_COMMON_VIRTIO_MEM_STATE_UNPLUGGED 1u
#define HS_COMMON_VIRTIO_MEM_STATE_MIXED 2u

typedef struct hs_common_virtio_mem_backend_config
{
    uint64_t block_size;
    uint16_t node_id;
    uint8_t node_id_valid;
    uint64_t addr;
    uint64_t region_size;
    uint64_t usable_region_size;
    uint64_t requested_size;
    uint8_t unplugged_inaccessible;
    uint8_t require_unplugged_inaccessible;
    uint8_t supports_persistent_suspend;
} hs_common_virtio_mem_backend_config_t;

/** \brief 初始化 mem 后端配置结构体并设置默认值
 *
 * \param config 后端配置结构体指针；为空时无操作
 */
void hs_common_virtio_mem_backend_config_init(hs_common_virtio_mem_backend_config_t *config);
/** \brief 设置 mem 后端配置的内存块与 NUMA 节点
 *
 * \param config 后端配置结构体指针；为空时无操作
 * \param block_size 内存块大小（字节；set 为输入，get 为输出指针，可为空）
 * \param node_id NUMA 节点编号（set 为输入，get 为输出指针，可为空）
 * \param node_id_valid NUMA 节点编号有效标志（0/1；set 为输入，get 为输出指针，可为空）
 */
void hs_common_virtio_mem_backend_config_set_block(
        hs_common_virtio_mem_backend_config_t *config,
        uint64_t block_size, uint16_t node_id, uint8_t node_id_valid);
/** \brief 获取 mem 后端配置的内存块与 NUMA 节点
 *
 * \param config 后端配置结构体指针（可为空；为空时输出零值）
 * \param block_size 内存块大小（字节；set 为输入，get 为输出指针，可为空）
 * \param node_id NUMA 节点编号（set 为输入，get 为输出指针，可为空）
 * \param node_id_valid NUMA 节点编号有效标志（0/1；set 为输入，get 为输出指针，可为空）
 */
void hs_common_virtio_mem_backend_config_get_block(
        const hs_common_virtio_mem_backend_config_t *config,
        uint64_t *block_size, uint16_t *node_id, uint8_t *node_id_valid);
/** \brief 设置 mem 后端配置的内存区域范围
 *
 * \param config 后端配置结构体指针；为空时无操作
 * \param addr 内存地址（字节；配置中为区域起始地址，请求中为操作目标地址；set 为输入，get 为输出指针，可为空）
 * \param region_size 内存区域总大小（字节；set 为输入，get 为输出指针，可为空）
 * \param usable_region_size 可用内存区域大小（字节；set 为输入，get 为输出指针，可为空）
 * \param requested_size 请求内存大小（字节；set 为输入，get 为输出指针，可为空）
 */
void hs_common_virtio_mem_backend_config_set_region(
        hs_common_virtio_mem_backend_config_t *config,
        uint64_t addr, uint64_t region_size,
        uint64_t usable_region_size, uint64_t requested_size);
/** \brief 获取 mem 后端配置的内存区域范围
 *
 * \param config 后端配置结构体指针（可为空；为空时输出零值）
 * \param addr 内存地址（字节；配置中为区域起始地址，请求中为操作目标地址；set 为输入，get 为输出指针，可为空）
 * \param region_size 内存区域总大小（字节；set 为输入，get 为输出指针，可为空）
 * \param usable_region_size 可用内存区域大小（字节；set 为输入，get 为输出指针，可为空）
 * \param requested_size 请求内存大小（字节；set 为输入，get 为输出指针，可为空）
 */
void hs_common_virtio_mem_backend_config_get_region(
        const hs_common_virtio_mem_backend_config_t *config,
        uint64_t *addr, uint64_t *region_size,
        uint64_t *usable_region_size, uint64_t *requested_size);
/** \brief 设置 mem 后端配置的内存特性能力
 *
 * \param config 后端配置结构体指针；为空时无操作
 * \param unplugged_inaccessible 拔出块是否不可访问（0/1；set 为输入，get 为输出指针，可为空）
 * \param require_unplugged_inaccessible 是否要求拔出块不可访问（0/1；set 为输入，get 为输出指针，可为空）
 * \param supports_persistent_suspend 是否支持持久挂起（0/1；set 为输入，get 为输出指针，可为空）
 */
void hs_common_virtio_mem_backend_config_set_features(
        hs_common_virtio_mem_backend_config_t *config,
        uint8_t unplugged_inaccessible, uint8_t require_unplugged_inaccessible,
        uint8_t supports_persistent_suspend);
/** \brief 获取 mem 后端配置的内存特性能力
 *
 * \param config 后端配置结构体指针（可为空；为空时输出零值）
 * \param unplugged_inaccessible 拔出块是否不可访问（0/1；set 为输入，get 为输出指针，可为空）
 * \param require_unplugged_inaccessible 是否要求拔出块不可访问（0/1；set 为输入，get 为输出指针，可为空）
 * \param supports_persistent_suspend 是否支持持久挂起（0/1；set 为输入，get 为输出指针，可为空）
 */
void hs_common_virtio_mem_backend_config_get_features(
        const hs_common_virtio_mem_backend_config_t *config,
        uint8_t *unplugged_inaccessible, uint8_t *require_unplugged_inaccessible,
        uint8_t *supports_persistent_suspend);

typedef enum
{
    HS_COMMON_VIRTIO_MEM_BACKEND_ACK = 0,
    HS_COMMON_VIRTIO_MEM_BACKEND_BUSY = 1,
    HS_COMMON_VIRTIO_MEM_BACKEND_ERROR = 2,
    HS_COMMON_VIRTIO_MEM_BACKEND_PENDING = 3
} hs_common_virtio_mem_backend_result_t;

typedef struct hs_common_virtio_mem_t hs_common_virtio_mem_t;

typedef hs_common_virtio_mem_backend_result_t (*hs_common_virtio_mem_set_blocks_callback_t)(
        hs_common_virtio_mem_t *dev, uint64_t token, void *ctx,
        uint64_t addr, uint16_t nb_blocks, bool plug);
typedef hs_common_virtio_mem_backend_result_t (*hs_common_virtio_mem_unplug_all_callback_t)(
        hs_common_virtio_mem_t *dev, uint64_t token, void *ctx);
typedef void (*hs_common_virtio_mem_cancel_callback_t)(
        hs_common_virtio_mem_t *dev, uint64_t token, void *ctx);
typedef void (*hs_common_virtio_mem_poll_callback_t)(hs_common_virtio_mem_t *dev);
typedef void (*hs_common_virtio_mem_reset_callback_t)(hs_common_virtio_mem_t *dev);
typedef void (*hs_common_virtio_mem_suspend_callback_t)(hs_common_virtio_mem_t *dev);
typedef void (*hs_common_virtio_mem_resume_callback_t)(hs_common_virtio_mem_t *dev);
typedef void (*hs_common_virtio_mem_deinit_callback_t)(hs_common_virtio_mem_t *dev);

typedef struct hs_common_virtio_mem_backend
{
    void *usr;
    const hs_common_virtio_mem_backend_config_t *config;
    hs_common_virtio_mem_set_blocks_callback_t set_blocks;
    hs_common_virtio_mem_unplug_all_callback_t unplug_all;
    hs_common_virtio_mem_cancel_callback_t cancel;
    hs_common_virtio_mem_poll_callback_t poll;
    hs_common_virtio_mem_reset_callback_t reset;
    hs_common_virtio_mem_suspend_callback_t suspend;
    hs_common_virtio_mem_resume_callback_t resume;
    hs_common_virtio_mem_deinit_callback_t deinit;
} hs_common_virtio_mem_backend_t;

/** \brief 初始化 mem 后端结构体
 *
 * \param backend 后端结构体指针；为空时安全返回
 */
void hs_common_virtio_mem_backend_init(hs_common_virtio_mem_backend_t *backend);
/** \brief 设置 mem 后端用户参数
 *
 * \param backend 后端结构体指针；为空时安全返回
 * \param usr 后端用户参数指针（可为空）
 */
void hs_common_virtio_mem_backend_set_usr(hs_common_virtio_mem_backend_t *backend, void *usr);
/** \brief 获取 mem 后端用户参数
 *
 * \param backend 后端结构体指针；为空时安全返回
 * \return 返回后端用户参数；backend 为空时返回 NULL
 */
void *hs_common_virtio_mem_backend_get_usr(const hs_common_virtio_mem_backend_t *backend);
/** \brief 设置 mem 后端配置指针
 *
 * \param backend 后端结构体指针；为空时安全返回
 * \param config 后端配置结构体指针（可为空，表示不关联配置）
 */
void hs_common_virtio_mem_backend_set_config(hs_common_virtio_mem_backend_t *backend,
        const hs_common_virtio_mem_backend_config_t *config);
/** \brief 获取 mem 后端配置指针
 *
 * \param backend 后端结构体指针；为空时安全返回
 * \return 返回后端配置指针；backend 为空时返回 NULL
 */
const hs_common_virtio_mem_backend_config_t *hs_common_virtio_mem_backend_get_config(
        const hs_common_virtio_mem_backend_t *backend);
/** \brief 设置 mem 后端的内存块插拔回调
 *
 * \param backend 后端结构体指针；为空时安全返回
 * \param set_blocks 内存块插拔回调函数，可为空表示不提供
 * \param unplug_all 全部拔出回调函数，可为空表示不提供
 */
void hs_common_virtio_mem_backend_set_memory_callbacks(
        hs_common_virtio_mem_backend_t *backend,
        hs_common_virtio_mem_set_blocks_callback_t set_blocks,
        hs_common_virtio_mem_unplug_all_callback_t unplug_all);
/** \brief 获取 mem 后端的内存块插拔回调
 *
 * \param backend 后端结构体指针；为空时安全返回
 * \param set_blocks 内存块插拔回调函数输出指针，可为空
 * \param unplug_all 全部拔出回调函数输出指针，可为空
 */
void hs_common_virtio_mem_backend_get_memory_callbacks(
        const hs_common_virtio_mem_backend_t *backend,
        hs_common_virtio_mem_set_blocks_callback_t *set_blocks,
        hs_common_virtio_mem_unplug_all_callback_t *unplug_all);
/** \brief 设置 mem 后端的异步取消与轮询回调
 *
 * \param backend 后端结构体指针；为空时安全返回
 * \param cancel 异步请求取消回调函数，可为空表示不提供
 * \param poll 异步完成轮询回调函数，可为空表示不提供
 */
void hs_common_virtio_mem_backend_set_async_callbacks(
        hs_common_virtio_mem_backend_t *backend,
        hs_common_virtio_mem_cancel_callback_t cancel,
        hs_common_virtio_mem_poll_callback_t poll);
/** \brief 获取 mem 后端的异步取消与轮询回调
 *
 * \param backend 后端结构体指针；为空时安全返回
 * \param cancel 异步请求取消回调函数输出指针，可为空
 * \param poll 异步完成轮询回调函数输出指针，可为空
 */
void hs_common_virtio_mem_backend_get_async_callbacks(
        const hs_common_virtio_mem_backend_t *backend,
        hs_common_virtio_mem_cancel_callback_t *cancel,
        hs_common_virtio_mem_poll_callback_t *poll);
/** \brief 设置 mem 后端的挂起与恢复回调
 *
 * \param backend 后端结构体指针；为空时安全返回
 * \param suspend 挂起(suspend)回调函数，可为空表示不提供
 * \param resume 恢复(resume)回调函数，可为空表示不提供
 */
void hs_common_virtio_mem_backend_set_power_callbacks(
        hs_common_virtio_mem_backend_t *backend,
        hs_common_virtio_mem_suspend_callback_t suspend,
        hs_common_virtio_mem_resume_callback_t resume);
/** \brief 获取 mem 后端的挂起与恢复回调
 *
 * \param backend 后端结构体指针；为空时安全返回
 * \param suspend 挂起(suspend)回调函数输出指针，可为空
 * \param resume 恢复(resume)回调函数输出指针，可为空
 */
void hs_common_virtio_mem_backend_get_power_callbacks(
        const hs_common_virtio_mem_backend_t *backend,
        hs_common_virtio_mem_suspend_callback_t *suspend,
        hs_common_virtio_mem_resume_callback_t *resume);
/** \brief 设置 mem 后端的复位与反初始化回调
 *
 * \param backend 后端结构体指针；为空时安全返回
 * \param reset 设备复位回调函数，可为空表示不提供
 * \param deinit 设备反初始化回调函数，可为空表示不提供
 */
void hs_common_virtio_mem_backend_set_lifecycle_callbacks(
        hs_common_virtio_mem_backend_t *backend,
        hs_common_virtio_mem_reset_callback_t reset,
        hs_common_virtio_mem_deinit_callback_t deinit);
/** \brief 获取 mem 后端的复位与反初始化回调
 *
 * \param backend 后端结构体指针；为空时安全返回
 * \param reset 设备复位回调函数输出指针，可为空
 * \param deinit 设备反初始化回调函数输出指针，可为空
 */
void hs_common_virtio_mem_backend_get_lifecycle_callbacks(
        const hs_common_virtio_mem_backend_t *backend,
        hs_common_virtio_mem_reset_callback_t *reset,
        hs_common_virtio_mem_deinit_callback_t *deinit);


typedef struct hs_common_virtio_mem_req
{
    uint16_t type;
    uint16_t padding[3];
    union
    {
        struct
        {
            uint64_t addr;
            uint16_t nb_blocks;
            uint16_t padding[3];
        } plug;
        struct
        {
            uint64_t addr;
            uint16_t nb_blocks;
            uint16_t padding[3];
        } unplug;
        struct
        {
            uint64_t addr;
            uint16_t nb_blocks;
            uint16_t padding[3];
        } state;
    } u;
} hs_common_virtio_mem_req_t;

/** \brief 初始化 mem 请求结构体
 *
 * \param req mem 请求结构体指针；为空时无操作或输出零值
 */
void hs_common_virtio_mem_req_init(hs_common_virtio_mem_req_t *req);
/** \brief 设置 mem 请求字段
 *
 * \param req mem 请求结构体指针；为空时无操作或输出零值
 * \param type 请求类型（HS_COMMON_VIRTIO_MEM_REQ_*）（set 为输入，get 为输出指针，可为空）
 * \param addr 内存地址（字节；配置中为区域起始地址，请求中为操作目标地址；set 为输入，get 为输出指针，可为空）
 * \param nb_blocks 内存块数量（set 为输入，get 为输出指针，可为空）
 */
void hs_common_virtio_mem_req_set(hs_common_virtio_mem_req_t *req,
        uint16_t type, uint64_t addr, uint16_t nb_blocks);
/** \brief 获取 mem 请求字段
 *
 * \param req mem 请求结构体指针；为空时无操作或输出零值
 * \param type 请求类型（HS_COMMON_VIRTIO_MEM_REQ_*）（set 为输入，get 为输出指针，可为空）
 * \param addr 内存地址（字节；配置中为区域起始地址，请求中为操作目标地址；set 为输入，get 为输出指针，可为空）
 * \param nb_blocks 内存块数量（set 为输入，get 为输出指针，可为空）
 */
void hs_common_virtio_mem_req_get(const hs_common_virtio_mem_req_t *req,
        uint16_t *type, uint64_t *addr, uint16_t *nb_blocks);

typedef struct hs_common_virtio_mem_resp
{
    uint16_t type;
    uint16_t padding[3];
    union
    {
        struct
        {
            uint16_t state;
        } state;
    } u;
} hs_common_virtio_mem_resp_t;

/** \brief 初始化 mem 响应结构体
 *
 * \param resp mem 响应结构体指针；为空时无操作或输出零值
 */
void hs_common_virtio_mem_resp_init(hs_common_virtio_mem_resp_t *resp);
/** \brief 设置 mem 响应字段
 *
 * \param resp mem 响应结构体指针；为空时无操作或输出零值
 * \param type 响应类型（HS_COMMON_VIRTIO_MEM_RESP_*）（set 为输入，get 为输出指针，可为空）
 * \param state 响应状态值（HS_COMMON_VIRTIO_MEM_STATE_*）（set 为输入，get 为输出指针，可为空）
 */
void hs_common_virtio_mem_resp_set(hs_common_virtio_mem_resp_t *resp,
        uint16_t type, uint16_t state);
/** \brief 获取 mem 响应字段
 *
 * \param resp mem 响应结构体指针；为空时无操作或输出零值
 * \param type 响应类型（HS_COMMON_VIRTIO_MEM_RESP_*）（set 为输入，get 为输出指针，可为空）
 * \param state 响应状态值（HS_COMMON_VIRTIO_MEM_STATE_*）（set 为输入，get 为输出指针，可为空）
 */
void hs_common_virtio_mem_resp_get(const hs_common_virtio_mem_resp_t *resp,
        uint16_t *type, uint16_t *state);

typedef struct hs_common_virtio_mem_req_ctx
{
    hs_common_virtio_chain_t chain;
    uint32_t state;
    uint32_t req_type;
    uint64_t addr;
    uint16_t nb_blocks;
    uint64_t token;
    uint32_t generation;
    uint32_t result;
    uint32_t resp_type;
    uint16_t resp_state;
    uint32_t has_write : 1;
    uint32_t done : 1;
    uint32_t reserved_flags : 30;
    uint32_t used_len;
} hs_common_virtio_mem_req_ctx_t;

/** \brief 初始化 mem 请求上下文结构体
 *
 * \param ctx 请求上下文结构体指针；为空时无操作或输出零值
 */
void hs_common_virtio_mem_req_ctx_init(hs_common_virtio_mem_req_ctx_t *ctx);
/** \brief 设置 mem 请求上下文的描述符链字段
 *
 * \param ctx 请求上下文结构体指针；为空时无操作或输出零值
 * \param chain virtio 描述符链结构体指针（set 时可为空表示默认初始化；get 时输出指针可为空）
 */
void hs_common_virtio_mem_req_ctx_set_chain(hs_common_virtio_mem_req_ctx_t *ctx,
        const hs_common_virtio_chain_t *chain);
/** \brief 获取 mem 请求上下文的描述符链字段
 *
 * \param ctx 请求上下文结构体指针；为空时无操作或输出零值
 * \param chain virtio 描述符链结构体指针（set 时可为空表示默认初始化；get 时输出指针可为空）
 */
void hs_common_virtio_mem_req_ctx_get_chain(const hs_common_virtio_mem_req_ctx_t *ctx,
        hs_common_virtio_chain_t *chain);
/** \brief 设置 mem 请求上下文的请求字段
 *
 * \param ctx 请求上下文结构体指针；为空时无操作或输出零值
 * \param req_type 请求类型（HS_COMMON_VIRTIO_MEM_REQ_*；set 为输入，get 为输出指针，可为空）
 * \param addr 内存地址（字节；配置中为区域起始地址，请求中为操作目标地址；set 为输入，get 为输出指针，可为空）
 * \param nb_blocks 内存块数量（set 为输入，get 为输出指针，可为空）
 * \param token 请求 token（由设备分配，用于匹配异步请求）
 * \param generation 配置/请求代次号（set 为输入，get 为输出指针，可为空）
 */
void hs_common_virtio_mem_req_ctx_set_request(hs_common_virtio_mem_req_ctx_t *ctx,
        uint32_t req_type, uint64_t addr, uint16_t nb_blocks,
        uint64_t token, uint32_t generation);
/** \brief 获取 mem 请求上下文的请求字段
 *
 * \param ctx 请求上下文结构体指针；为空时无操作或输出零值
 * \param req_type 请求类型（HS_COMMON_VIRTIO_MEM_REQ_*；set 为输入，get 为输出指针，可为空）
 * \param addr 内存地址（字节；配置中为区域起始地址，请求中为操作目标地址；set 为输入，get 为输出指针，可为空）
 * \param nb_blocks 内存块数量（set 为输入，get 为输出指针，可为空）
 * \param token 请求 token（由设备分配，用于匹配异步请求）
 * \param generation 配置/请求代次号（set 为输入，get 为输出指针，可为空）
 */
void hs_common_virtio_mem_req_ctx_get_request(const hs_common_virtio_mem_req_ctx_t *ctx,
        uint32_t *req_type, uint64_t *addr, uint16_t *nb_blocks,
        uint64_t *token, uint32_t *generation);
/** \brief 设置 mem 请求上下文的结果字段
 *
 * \param ctx 请求上下文结构体指针；为空时无操作或输出零值
 * \param state 请求上下文状态值（set 为输入，get 为输出指针，可为空）
 * \param result 结果码（set 为输入，get 为输出指针，可为空）
 * \param resp_type 响应类型（HS_COMMON_VIRTIO_MEM_RESP_*；set 为输入，get 为输出指针，可为空）
 * \param resp_state 响应状态值（set 为输入，get 为输出指针，可为空）
 * \param has_write 是否存在可写描述符（set 为输入，get 为输出指针，可为空）
 * \param done 请求完成标志（set 为输入，get 为输出指针，可为空）
 * \param used_len 已使用数据长度（字节；set 为输入，get 为输出指针，可为空）
 */
void hs_common_virtio_mem_req_ctx_set_result(hs_common_virtio_mem_req_ctx_t *ctx,
        uint32_t state, uint32_t result, uint32_t resp_type,
        uint16_t resp_state, bool has_write, bool done, uint32_t used_len);
/** \brief 获取 mem 请求上下文的结果字段
 *
 * \param ctx 请求上下文结构体指针；为空时无操作或输出零值
 * \param state 请求上下文状态值（set 为输入，get 为输出指针，可为空）
 * \param result 结果码（set 为输入，get 为输出指针，可为空）
 * \param resp_type 响应类型（HS_COMMON_VIRTIO_MEM_RESP_*；set 为输入，get 为输出指针，可为空）
 * \param resp_state 响应状态值（set 为输入，get 为输出指针，可为空）
 * \param has_write 是否存在可写描述符（set 为输入，get 为输出指针，可为空）
 * \param done 请求完成标志（set 为输入，get 为输出指针，可为空）
 * \param used_len 已使用数据长度（字节；set 为输入，get 为输出指针，可为空）
 */
void hs_common_virtio_mem_req_ctx_get_result(const hs_common_virtio_mem_req_ctx_t *ctx,
        uint32_t *state, uint32_t *result, uint32_t *resp_type,
        uint16_t *resp_state, bool *has_write, bool *done, uint32_t *used_len);

struct hs_common_virtio_mem_t
{
    hs_common_virtio_device_t base;
    hs_common_virtio_mmio_t mmio;
    hs_common_virtio_device_ops_t ops;
    const hs_common_virtio_mem_backend_t *backend;
    hs_common_virtio_mem_backend_t backend_copy;
    hs_common_virtio_mem_backend_config_t config;
    hs_common_virtio_mem_req_ctx_t active_ctx;
    uint64_t next_token;
    uint64_t block_size;
    uint16_t node_id;
    uint64_t addr;
    uint64_t region_size;
    uint64_t usable_region_size;
    uint64_t requested_size;
    uint64_t plugged_size;
    uint32_t plugged_count;
    uint32_t block_count;
    uint64_t pending_requested;
    uint8_t plugged_bitmap[(HS_COMMON_VIRTIO_MEM_MAX_BLOCKS + 7u) / 8u];
    struct
    {
        uint32_t queue_pending : 1;
        uint32_t req_done : 1;
        uint32_t backend_operational : 1;
        uint32_t pending_requested_valid : 1;
        uint32_t suspending : 1;
        uint32_t reserved_flags : 27;
    } flags;
};

typedef struct hs_common_virtio_mem_runtime
{
    hs_common_virtio_guest_mem_t mem;
    hs_common_virtio_lock_t lock;
    hs_common_virtio_irq_callback_t irq;
    void *irq_usr;
    uint32_t transport_version;
} hs_common_virtio_mem_runtime_t;

/** \brief 初始化 mem 运行时参数结构体并设置默认传输版本
 *
 * \param runtime 运行时结构体指针；为空时安全返回
 */
void hs_common_virtio_mem_runtime_init(hs_common_virtio_mem_runtime_t *runtime);
/** \brief 设置 mem 运行时 I/O 回调、锁与中断
 *
 * \param runtime 运行时结构体指针；为空时安全返回
 * \param mem guest 内存回调结构体指针（set 时为空表示恢复默认；get 时输出指针可为空）
 * \param lock 锁回调结构体指针（set 时为空表示恢复默认；get 时输出指针可为空）
 * \param irq 中断回调函数指针（set 时可为空；get 时输出指针可为空）
 * \param irq_usr 中断回调用户参数（set 时原样保存；get 时输出指针可为空）
 */
void hs_common_virtio_mem_runtime_set_io(hs_common_virtio_mem_runtime_t *runtime,
        const hs_common_virtio_guest_mem_t *mem,
        const hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t irq, void *irq_usr);
/** \brief 获取 mem 运行时 I/O 回调、锁与中断
 *
 * \param runtime 运行时结构体指针；为空时安全返回
 * \param mem guest 内存回调结构体指针（set 时为空表示恢复默认；get 时输出指针可为空）
 * \param lock 锁回调结构体指针（set 时为空表示恢复默认；get 时输出指针可为空）
 * \param irq 中断回调函数指针（set 时可为空；get 时输出指针可为空）
 * \param irq_usr 中断回调用户参数（set 时原样保存；get 时输出指针可为空）
 */
void hs_common_virtio_mem_runtime_get_io(const hs_common_virtio_mem_runtime_t *runtime,
        hs_common_virtio_guest_mem_t *mem,
        hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t *irq, void **irq_usr);
/** \brief 设置 mem 运行时 MMIO 传输版本
 *
 * \param runtime 运行时结构体指针；为空时安全返回
 * \param transport_version MMIO 传输版本（如 HS_COMMON_VIRTIO_MMIO_VERSION_3）
 */
void hs_common_virtio_mem_runtime_set_transport_version(
        hs_common_virtio_mem_runtime_t *runtime, uint32_t transport_version);
/** \brief 获取 mem 运行时 MMIO 传输版本
 *
 * \param runtime 运行时结构体指针；为空时安全返回
 * \return 返回当前 MMIO 传输版本；runtime 为空时返回 0
 */
uint32_t hs_common_virtio_mem_runtime_get_transport_version(
        const hs_common_virtio_mem_runtime_t *runtime);

/** \brief 获取 mem 设备结构体所需字节数
 *
 * \return 返回 mem 设备结构体所需的字节数
 */
size_t hs_common_virtio_mem_get_size(void);
/** \brief 初始化 mem 设备
 *
 * \param dev 设备结构体指针；不可为空（空指针时按接口约定返回错误、false 或无操作）
 * \param backend 后端结构体指针，不可为空（提供配置与回调）
 * \param runtime 运行时结构体指针，不可为空（提供 I/O、锁与中断配置）
 * \return 成功返回 HS_COMMON_VIRTIO_OK；参数非法或初始化失败返回相应错误码
 */
hs_common_virtio_error_t hs_common_virtio_mem_init(hs_common_virtio_mem_t *dev,
        const hs_common_virtio_mem_backend_t *backend,
        const hs_common_virtio_mem_runtime_t *runtime);
/** \brief 反初始化 mem 设备并释放资源
 *
 * \param dev 设备结构体指针；不可为空（空指针时按接口约定返回错误、false 或无操作）
 */
void hs_common_virtio_mem_deinit(hs_common_virtio_mem_t *dev);
/** \brief 执行一次 mem 设备轮询循环
 *
 * \param dev 设备结构体指针；不可为空（空指针时按接口约定返回错误、false 或无操作）
 * \return 成功返回 HS_COMMON_VIRTIO_OK；dev 为空返回 HS_COMMON_VIRTIO_ERR_INVALID_ARG
 */
hs_common_virtio_error_t hs_common_virtio_mem_loop(hs_common_virtio_mem_t *dev);
/** \brief 设置 mem 设备请求内存大小
 *
 * \param dev 设备结构体指针；不可为空（空指针时按接口约定返回错误、false 或无操作）
 * \param requested_size 目标请求内存大小（字节；须按 block_size 对齐且不超过 region_size）
 * \return 成功返回 HS_COMMON_VIRTIO_OK；dev 为空返回 HS_COMMON_VIRTIO_ERR_INVALID_ARG；大小未对齐或超出区域返回 HS_COMMON_VIRTIO_ERR_RANGE
 */
hs_common_virtio_error_t hs_common_virtio_mem_set_requested_size(
        hs_common_virtio_mem_t *dev, uint64_t requested_size);
/** \brief 执行 mem 设备系统复位
 *
 * \param dev 设备结构体指针；不可为空（空指针时按接口约定返回错误、false 或无操作）
 * \return 成功返回 HS_COMMON_VIRTIO_OK；dev 为空返回 HS_COMMON_VIRTIO_ERR_INVALID_ARG；状态不允许返回 HS_COMMON_VIRTIO_ERR_STATE；后端非 ACK 返回 HS_COMMON_VIRTIO_ERR_IO
 */
hs_common_virtio_error_t hs_common_virtio_mem_system_reset(hs_common_virtio_mem_t *dev);
/** \brief 挂起 mem 设备
 *
 * \param dev 设备结构体指针；不可为空（空指针时按接口约定返回错误、false 或无操作）
 */
void hs_common_virtio_mem_suspend(hs_common_virtio_mem_t *dev);
/** \brief 恢复 mem 设备
 *
 * \param dev 设备结构体指针；不可为空（空指针时按接口约定返回错误、false 或无操作）
 */
void hs_common_virtio_mem_resume(hs_common_virtio_mem_t *dev);
/** \brief 在持锁状态下完成后端 mem 请求
 *
 * \param dev 设备结构体指针；不可为空（空指针时按接口约定返回错误、false 或无操作）
 * \param token 请求 token（由设备分配，用于匹配异步请求）
 * \param ctx 后端请求上下文指针（可为空；非空时需与设备内部上下文一致）
 * \param result 后端完成结果（hs_common_virtio_mem_backend_result_t）
 */
void hs_common_virtio_mem_req_complete_locked(hs_common_virtio_mem_t *dev, uint64_t token,
        void *ctx, hs_common_virtio_mem_backend_result_t result);
/** \brief 完成后端 mem 请求（内部加锁）
 *
 * \param dev 设备结构体指针；不可为空（空指针时按接口约定返回错误、false 或无操作）
 * \param token 请求 token（由设备分配，用于匹配异步请求）
 * \param ctx 后端请求上下文指针（可为空；非空时需与设备内部上下文一致）
 * \param result 后端完成结果（hs_common_virtio_mem_backend_result_t）
 */
void hs_common_virtio_mem_req_complete(hs_common_virtio_mem_t *dev, uint64_t token,
        void *ctx, hs_common_virtio_mem_backend_result_t result);

#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_VIRTIO_DEVICE_MEM_H__
