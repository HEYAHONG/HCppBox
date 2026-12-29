/***************************************************************
 * Name:      virtio_entropy.h
 * Purpose:   声明virtio-entropy设备接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-25
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_VIRTIO_DEVICE_ENTROPY_H__
#define __HS_COMMON_VIRTIO_DEVICE_ENTROPY_H__
#include "../../virtio.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#ifndef HS_COMMON_VIRTIO_ENTROPY_REQUESTQ_SIZE_MAX
#define HS_COMMON_VIRTIO_ENTROPY_REQUESTQ_SIZE_MAX 8u
#endif
#ifndef HS_COMMON_VIRTIO_ENTROPY_CHUNK_SIZE
#define HS_COMMON_VIRTIO_ENTROPY_CHUNK_SIZE 256u
#endif
#ifndef HS_COMMON_VIRTIO_ENTROPY_BACKEND_SLOTS
#define HS_COMMON_VIRTIO_ENTROPY_BACKEND_SLOTS 64u
#endif

typedef enum
{
    HS_COMMON_VIRTIO_ENTROPY_BACKEND_OK = 0,
    HS_COMMON_VIRTIO_ENTROPY_BACKEND_PENDING = 1,
    HS_COMMON_VIRTIO_ENTROPY_BACKEND_ERROR = 2
} hs_common_virtio_entropy_backend_result_t;

typedef struct hs_common_virtio_entropy_t hs_common_virtio_entropy_t;

typedef struct hs_common_virtio_entropy_backend
{
    void *usr;
    hs_common_virtio_entropy_backend_result_t (*fill)(
            hs_common_virtio_entropy_t *dev, uint64_t token, void *ctx, uint8_t *buf,
            size_t max_len, size_t *produced);
    void (*cancel)(hs_common_virtio_entropy_t *dev, uint64_t token, void *ctx);
    hs_common_virtio_suspend_result_t (*suspend)(hs_common_virtio_entropy_t *dev,
            bool suspend);
    void (*deinit)(hs_common_virtio_entropy_t *dev);
} hs_common_virtio_entropy_backend_t;

typedef struct hs_common_virtio_entropy_req_ctx
{
    hs_common_virtio_chain_t chain;
    uint32_t slot_index;
    uint64_t token;
    uint32_t generation;
    uint64_t in_total;
    uint64_t written;
    uint32_t async_len;
    uint32_t state;
    uint32_t used_len;
    uint32_t has_write : 1;
    uint32_t async_pending : 1;
    uint32_t async_ready : 1;
    uint32_t done : 1;
    uint32_t zero_len : 1;
    uint32_t reserved : 27;
    uint8_t chunk[HS_COMMON_VIRTIO_ENTROPY_CHUNK_SIZE];
} hs_common_virtio_entropy_req_ctx_t;

struct hs_common_virtio_entropy_t
{
    hs_common_virtio_device_t base;
    hs_common_virtio_mmio_t mmio;
    hs_common_virtio_device_ops_t ops;
    const hs_common_virtio_entropy_backend_t *backend;
    hs_common_virtio_entropy_backend_t backend_copy;
    hs_common_virtio_backend_t helper;
    hs_common_virtio_backend_slot_t slots[HS_COMMON_VIRTIO_ENTROPY_BACKEND_SLOTS];
    hs_common_virtio_entropy_req_ctx_t ctx[HS_COMMON_VIRTIO_ENTROPY_BACKEND_SLOTS];
    uint32_t priv_generation;
    uint32_t queue_notify_pending : 1;
    uint32_t reserved_flags : 31;
};

typedef struct hs_common_virtio_entropy_runtime
{
    hs_common_virtio_guest_mem_t mem;
    hs_common_virtio_lock_t lock;
    hs_common_virtio_irq_callback_t irq;
    void *irq_usr;
    uint32_t transport_version;
} hs_common_virtio_entropy_runtime_t;

/**
 * \brief 获取熵源设备结构体所需字节数。
 *
 *
 * \return 设备结构体所需字节数。
 */
size_t hs_common_virtio_entropy_get_size(void);
/**
 * \brief 初始化熵源设备实例并绑定后端与运行时配置。
 *
 * \param dev 设备实例指针；NULL 时按函数语义安全返回错误或直接返回。
 * \param backend 后端配置结构体指针；不可为 NULL，设备初始化时复制其内容。
 * \param runtime 运行时配置结构体指针；不可为 NULL，NULL 时返回 HS_COMMON_VIRTIO_ERR_INVALID_ARG。
 *
 * \return HS_COMMON_VIRTIO_OK 表示成功，否则返回对应错误码（参数/配置非法或初始化失败）。
 */
hs_common_virtio_error_t hs_common_virtio_entropy_init(
        hs_common_virtio_entropy_t *dev,
        const hs_common_virtio_entropy_backend_t *backend,
        const hs_common_virtio_entropy_runtime_t *runtime);
/**
 * \brief 反初始化熵源设备实例并释放相关资源。
 *
 * \param dev 设备实例指针；NULL 时按函数语义安全返回错误或直接返回。
 */
void hs_common_virtio_entropy_deinit(hs_common_virtio_entropy_t *dev);
/**
 * \brief 驱动熵源设备处理队列请求、异步完成与状态机。
 *
 * \param dev 设备实例指针；NULL 时按函数语义安全返回错误或直接返回。
 *
 * \return HS_COMMON_VIRTIO_OK 表示成功；队列或状态异常时返回对应错误码并由核心标记需要复位。
 */
hs_common_virtio_error_t hs_common_virtio_entropy_loop(hs_common_virtio_entropy_t *dev);
/**
 * \brief 在持锁上下文中提交异步熵源数据并完成队列请求（不重复加锁、不刷新 IRQ）。
 *
 * \param dev 设备实例指针，不可为 NULL；调用方必须已持有设备锁，函数内部不重复加锁且不刷新 IRQ。
 * \param ctx 异步请求上下文指针（由后端回调原样回传，用于校验 token/generation 并拒绝过期复用）；NULL 时忽略。
 * \param token 异步请求令牌，用于匹配待完成请求并拒绝过期调用；0 表示无效令牌。
 * \param data 异步熵数据缓冲区指针，不可为 NULL；写入长度由 len 指定。
 * \param len 数据字节长度，必须在 1..HS_COMMON_VIRTIO_ENTROPY_CHUNK_SIZE 范围内，否则忽略。
 */
void hs_common_virtio_entropy_complete_locked(hs_common_virtio_entropy_t *dev, void *ctx,
        uint64_t token, const uint8_t *data, size_t len);
/**
 * \brief 提交异步熵源数据并完成队列请求，解锁后刷新 IRQ。
 *
 * \param dev 设备实例指针；NULL 时按函数语义安全返回错误或直接返回。
 * \param ctx 异步请求上下文指针（由后端回调原样回传，用于校验 token/generation 并拒绝过期复用）；NULL 时忽略。
 * \param token 异步请求令牌，用于匹配待完成请求并拒绝过期调用；0 表示无效令牌。
 * \param data 异步熵数据缓冲区指针，不可为 NULL；写入长度由 len 指定。
 * \param len 数据字节长度，必须在 1..HS_COMMON_VIRTIO_ENTROPY_CHUNK_SIZE 范围内，否则忽略。
 */
void hs_common_virtio_entropy_complete(hs_common_virtio_entropy_t *dev, void *ctx,
        uint64_t token, const uint8_t *data, size_t len);

/**
 * \brief 初始化熵源设备运行时配置（清零并将传输版本设为默认 V3）。
 *
 * \param runtime 运行时配置结构体指针；NULL 时直接返回。
 */
void hs_common_virtio_entropy_runtime_init(hs_common_virtio_entropy_runtime_t *runtime);
/**
 * \brief 设置熵源设备运行时 I/O 配置（guest 内存、锁与中断回调）。
 *
 * \param runtime 运行时配置结构体指针；NULL 时直接返回。
 * \param mem guest 内存访问回调配置指针；为 NULL 时清空该字段。
 * \param lock 锁回调配置指针；为 NULL 时清空该字段。
 * \param irq 中断回调函数指针；NULL 表示不使用中断。
 * \param irq_usr 中断回调用户数据指针，可为 NULL。
 */
void hs_common_virtio_entropy_runtime_set_io(hs_common_virtio_entropy_runtime_t *runtime,
        const hs_common_virtio_guest_mem_t *mem,
        const hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t irq, void *irq_usr);
/**
 * \brief 读取熵源设备运行时 I/O 配置（guest 内存、锁与中断回调）。
 *
 * \param runtime 运行时配置结构体指针，可为 NULL（为 NULL 时输出安全默认值或返回 0）。
 * \param mem 输出 guest 内存访问回调配置结构体的存储位置，可为 NULL。
 * \param lock 输出锁回调配置结构体的存储位置，可为 NULL。
 * \param irq 输出中断回调函数指针的存储位置，可为 NULL。
 * \param irq_usr 输出中断回调用户数据指针的存储位置，可为 NULL。
 */
void hs_common_virtio_entropy_runtime_get_io(const hs_common_virtio_entropy_runtime_t *runtime,
        hs_common_virtio_guest_mem_t *mem, hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t *irq, void **irq_usr);
/**
 * \brief 设置熵源设备运行时传输版本号。
 *
 * \param runtime 运行时配置结构体指针；NULL 时直接返回。
 * \param transport_version 传输版本号（如 HS_COMMON_VIRTIO_MMIO_VERSION_3），用于选择 legacy/modern 格式。
 */
void hs_common_virtio_entropy_runtime_set_transport_version(hs_common_virtio_entropy_runtime_t *runtime,
        uint32_t transport_version);
/**
 * \brief 读取熵源设备运行时传输版本号。
 *
 * \param runtime 运行时配置结构体指针，可为 NULL（为 NULL 时输出安全默认值或返回 0）。
 *
 * \return 传输版本号；runtime 为 NULL 时返回 0。
 */
uint32_t hs_common_virtio_entropy_runtime_get_transport_version(const hs_common_virtio_entropy_runtime_t *runtime);

/**
 * \brief 将熵源设备后端配置初始化为安全默认值（全部清零）。
 *
 * \param backend 后端配置结构体指针；NULL 时直接返回。
 */
void hs_common_virtio_entropy_backend_init(hs_common_virtio_entropy_backend_t *backend);
/**
 * \brief 设置熵源设备后端用户数据指针。
 *
 * \param backend 后端配置结构体指针，可为 NULL（NULL 时安全返回）。
 * \param usr 后端用户数据指针，可为 NULL；设备回调时通过 backend.usr 取回。
 */
void hs_common_virtio_entropy_backend_set_usr(hs_common_virtio_entropy_backend_t *backend,
        void *usr);
/**
 * \brief 读取熵源设备后端用户数据指针。
 *
 * \param backend 后端配置结构体指针，可为 NULL（为 NULL 时输出安全默认值）。
 *
 * \return 后端用户数据指针；backend 为 NULL 时返回 NULL。
 */
void *hs_common_virtio_entropy_backend_get_usr(
        const hs_common_virtio_entropy_backend_t *backend);
/**
 * \brief 设置熵源后端异步填充与取消回调。
 *
 * \param backend 后端配置结构体指针，可为 NULL（NULL 时安全返回）。
 * \param fill 异步熵源填充回调函数指针，可为 NULL；具体必需性由设备初始化校验。
 * \param cancel 异步请求取消回调函数指针，可为 NULL；具体必需性由设备初始化校验。
 */
void hs_common_virtio_entropy_backend_set_callbacks(
        hs_common_virtio_entropy_backend_t *backend,
        hs_common_virtio_entropy_backend_result_t (*fill)(hs_common_virtio_entropy_t *dev,
                uint64_t token, void *ctx, uint8_t *buf, size_t max_len,
                size_t *produced),
        void (*cancel)(hs_common_virtio_entropy_t *dev, uint64_t token, void *ctx));
/**
 * \brief 读取熵源后端异步填充与取消回调。
 *
 * \param backend 后端配置结构体指针，可为 NULL（为 NULL 时输出安全默认值）。
 * \param fill 输出异步熵源填充回调函数指针的存储位置，可为 NULL。
 * \param cancel 输出异步请求取消回调函数指针的存储位置，可为 NULL。
 */
void hs_common_virtio_entropy_backend_get_callbacks(
        const hs_common_virtio_entropy_backend_t *backend,
        hs_common_virtio_entropy_backend_result_t (**fill)(hs_common_virtio_entropy_t *dev,
                uint64_t token, void *ctx, uint8_t *buf, size_t max_len,
                size_t *produced),
        void (**cancel)(hs_common_virtio_entropy_t *dev, uint64_t token, void *ctx));
/**
 * \brief 设置熵源设备后端生命周期控制回调组（挂起、复位或反初始化等）。
 *
 * \param backend 后端配置结构体指针，可为 NULL（NULL 时安全返回）。
 * \param suspend 挂起/恢复协商回调函数指针，可为 NULL；具体必需性由设备初始化校验。
 * \param deinit 后端反初始化回调函数指针，可为 NULL；具体必需性由设备初始化校验。
 */
void hs_common_virtio_entropy_backend_set_lifecycle(
        hs_common_virtio_entropy_backend_t *backend,
        hs_common_virtio_suspend_result_t (*suspend)(hs_common_virtio_entropy_t *dev,
                bool suspend),
        void (*deinit)(hs_common_virtio_entropy_t *dev));
/**
 * \brief 读取熵源设备后端生命周期控制回调组（挂起、复位或反初始化等）。
 *
 * \param backend 后端配置结构体指针，可为 NULL（为 NULL 时输出安全默认值）。
 * \param suspend 输出挂起/恢复协商回调函数指针的存储位置，可为 NULL。
 * \param deinit 输出后端反初始化回调函数指针的存储位置，可为 NULL。
 */
void hs_common_virtio_entropy_backend_get_lifecycle(
        const hs_common_virtio_entropy_backend_t *backend,
        hs_common_virtio_suspend_result_t (**suspend)(hs_common_virtio_entropy_t *dev,
                bool suspend),
        void (**deinit)(hs_common_virtio_entropy_t *dev));

#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_VIRTIO_DEVICE_ENTROPY_H__
