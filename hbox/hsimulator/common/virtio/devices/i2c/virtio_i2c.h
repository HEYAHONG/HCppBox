/***************************************************************
 * Name:      virtio_i2c.h
 * Purpose:   声明virtio-i2c设备接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-25
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_VIRTIO_DEVICE_I2C_H__
#define __HS_COMMON_VIRTIO_DEVICE_I2C_H__
#include "../../virtio.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#ifndef HS_COMMON_VIRTIO_I2C_REQUESTQ_SIZE_MAX
#define HS_COMMON_VIRTIO_I2C_REQUESTQ_SIZE_MAX 64u
#endif

#define HS_COMMON_VIRTIO_I2C_F_ZERO_LENGTH_REQUEST 0u
#define HS_COMMON_VIRTIO_I2C_FLAGS_FAIL_NEXT (1u << 0)
#define HS_COMMON_VIRTIO_I2C_FLAGS_M_RD (1u << 1)
#define HS_COMMON_VIRTIO_I2C_MSG_OK 0u
#define HS_COMMON_VIRTIO_I2C_MSG_ERR 1u

typedef enum
{
    HS_COMMON_VIRTIO_I2C_BACKEND_OK = 0,
    HS_COMMON_VIRTIO_I2C_BACKEND_ERR = 1,
    HS_COMMON_VIRTIO_I2C_BACKEND_PENDING = 2
} hs_common_virtio_i2c_backend_result_t;

typedef struct hs_common_virtio_i2c_t hs_common_virtio_i2c_t;
typedef struct hs_common_virtio_i2c_req_ctx hs_common_virtio_i2c_req_ctx_t;

typedef struct hs_common_virtio_i2c_buf
{
    hs_common_virtio_i2c_req_ctx_t *ctx;
    size_t len;
    bool (*read)(hs_common_virtio_i2c_req_ctx_t *ctx, uint64_t token,
                 uint32_t generation, size_t off, uint8_t *data, size_t len);
    bool (*write)(hs_common_virtio_i2c_req_ctx_t *ctx, uint64_t token,
                  uint32_t generation, size_t off, const uint8_t *data, size_t len);
} hs_common_virtio_i2c_buf_t;

typedef struct hs_common_virtio_i2c_backend
{
    void *usr;
    hs_common_virtio_i2c_backend_result_t (*xfer)(
            hs_common_virtio_i2c_t *dev, uint64_t token, void *ctx, uint16_t addr,
            uint32_t flags, bool is_read, const hs_common_virtio_i2c_buf_t *buf);
    void (*cancel)(hs_common_virtio_i2c_t *dev, uint64_t token, void *ctx);
    hs_common_virtio_suspend_result_t (*suspend)(hs_common_virtio_i2c_t *dev, bool suspend);
    void (*deinit)(hs_common_virtio_i2c_t *dev);
} hs_common_virtio_i2c_backend_t;

struct hs_common_virtio_i2c_req_ctx
{
    hs_common_virtio_chain_t chain;
    uint64_t token;
    uint32_t generation;
    uint16_t addr;
    uint16_t flags;
    uint32_t buf_len;
    uint32_t in_len;
    uint32_t buf_out_offset;
    uint32_t status_off;
    uint32_t state;
    uint8_t status;
    uint32_t is_read : 1;
    uint32_t fail_next : 1;
    uint32_t skip_backend : 1;
    uint32_t has_write : 1;
    uint32_t used_is_in_len : 1;
    uint32_t done : 1;
    uint32_t async_pending : 1;
    uint32_t reserved_bits : 25;
    uint32_t used_len;
    uint32_t rx_written;
    hs_common_virtio_i2c_t *owner;
};

struct hs_common_virtio_i2c_t
{
    hs_common_virtio_device_t base;
    hs_common_virtio_mmio_t mmio;
    hs_common_virtio_device_ops_t ops;
    const hs_common_virtio_i2c_backend_t *backend;
    hs_common_virtio_i2c_backend_t backend_copy;
    hs_common_virtio_i2c_req_ctx_t active_ctx;
    hs_common_virtio_i2c_buf_t active_buf;
    uint64_t next_token;
    uint32_t priv_generation;
    uint32_t request_work_pending : 1;
    uint32_t group_failed : 1;
    uint32_t reserved_flags : 30;
};

typedef struct hs_common_virtio_i2c_runtime
{
    hs_common_virtio_guest_mem_t mem;
    hs_common_virtio_lock_t lock;
    hs_common_virtio_irq_callback_t irq;
    void *irq_usr;
    uint32_t transport_version;
} hs_common_virtio_i2c_runtime_t;

/**
 * \brief 获取I2C 控制器结构体所需字节数。
 *
 *
 * \return 设备结构体所需字节数。
 */
size_t hs_common_virtio_i2c_get_size(void);
/**
 * \brief 初始化I2C 控制器实例并绑定后端与运行时配置。
 *
 * \param dev 设备实例指针；NULL 时按函数语义安全返回错误或直接返回。
 * \param backend 后端配置结构体指针；不可为 NULL，设备初始化时复制其内容。
 * \param runtime 运行时配置结构体指针；不可为 NULL，NULL 时返回 HS_COMMON_VIRTIO_ERR_INVALID_ARG。
 *
 * \return HS_COMMON_VIRTIO_OK 表示成功，否则返回对应错误码（参数/配置非法或初始化失败）。
 */
hs_common_virtio_error_t hs_common_virtio_i2c_init(hs_common_virtio_i2c_t *dev,
        const hs_common_virtio_i2c_backend_t *backend,
        const hs_common_virtio_i2c_runtime_t *runtime);
/**
 * \brief 反初始化I2C 控制器实例并释放相关资源。
 *
 * \param dev 设备实例指针；NULL 时按函数语义安全返回错误或直接返回。
 */
void hs_common_virtio_i2c_deinit(hs_common_virtio_i2c_t *dev);
/**
 * \brief 驱动I2C 控制器处理队列请求、异步完成与状态机。
 *
 * \param dev 设备实例指针；NULL 时按函数语义安全返回错误或直接返回。
 *
 * \return HS_COMMON_VIRTIO_OK 表示成功；队列或状态异常时返回对应错误码并由核心标记需要复位。
 */
hs_common_virtio_error_t hs_common_virtio_i2c_loop(hs_common_virtio_i2c_t *dev);
/**
 * \brief 在持锁上下文中提交 I2C 异步完成状态（不重复加锁、不刷新 IRQ）。
 *
 * \param dev 设备实例指针，不可为 NULL；调用方必须已持有设备锁，函数内部不重复加锁且不刷新 IRQ。
 * \param ctx 异步请求上下文指针（由后端回调原样回传，用于校验 token/generation 并拒绝过期复用）；NULL 时忽略。
 * \param token 异步请求令牌，用于匹配待完成请求并拒绝过期调用；0 表示无效令牌。
 * \param status I2C 完成状态（HS_COMMON_VIRTIO_I2C_MSG_OK 或 HS_COMMON_VIRTIO_I2C_MSG_ERR）。
 */
void hs_common_virtio_i2c_complete_locked(hs_common_virtio_i2c_t *dev, void *ctx,
        uint64_t token, uint8_t status);
/**
 * \brief 提交 I2C 异步完成状态并及时刷新 IRQ。
 *
 * \param dev 设备实例指针；NULL 时按函数语义安全返回错误或直接返回。
 * \param ctx 异步请求上下文指针（由后端回调原样回传，用于校验 token/generation 并拒绝过期复用）；NULL 时忽略。
 * \param token 异步请求令牌，用于匹配待完成请求并拒绝过期调用；0 表示无效令牌。
 * \param status I2C 完成状态（HS_COMMON_VIRTIO_I2C_MSG_OK 或 HS_COMMON_VIRTIO_I2C_MSG_ERR）。
 */
void hs_common_virtio_i2c_complete(hs_common_virtio_i2c_t *dev, void *ctx,
        uint64_t token, uint8_t status);

/**
 * \brief 初始化I2C 控制器运行时配置（清零并将传输版本设为默认 V3）。
 *
 * \param runtime 运行时配置结构体指针；NULL 时直接返回。
 */
void hs_common_virtio_i2c_runtime_init(hs_common_virtio_i2c_runtime_t *runtime);
/**
 * \brief 设置I2C 控制器运行时 I/O 配置（guest 内存、锁与中断回调）。
 *
 * \param runtime 运行时配置结构体指针；NULL 时直接返回。
 * \param mem guest 内存访问回调配置指针；为 NULL 时清空该字段。
 * \param lock 锁回调配置指针；为 NULL 时清空该字段。
 * \param irq 中断回调函数指针；NULL 表示不使用中断。
 * \param irq_usr 中断回调用户数据指针，可为 NULL。
 */
void hs_common_virtio_i2c_runtime_set_io(hs_common_virtio_i2c_runtime_t *runtime,
        const hs_common_virtio_guest_mem_t *mem,
        const hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t irq, void *irq_usr);
/**
 * \brief 读取I2C 控制器运行时 I/O 配置（guest 内存、锁与中断回调）。
 *
 * \param runtime 运行时配置结构体指针，可为 NULL（为 NULL 时输出安全默认值或返回 0）。
 * \param mem 输出 guest 内存访问回调配置结构体的存储位置，可为 NULL。
 * \param lock 输出锁回调配置结构体的存储位置，可为 NULL。
 * \param irq 输出中断回调函数指针的存储位置，可为 NULL。
 * \param irq_usr 输出中断回调用户数据指针的存储位置，可为 NULL。
 */
void hs_common_virtio_i2c_runtime_get_io(const hs_common_virtio_i2c_runtime_t *runtime,
        hs_common_virtio_guest_mem_t *mem, hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t *irq, void **irq_usr);
/**
 * \brief 设置I2C 控制器运行时传输版本号。
 *
 * \param runtime 运行时配置结构体指针；NULL 时直接返回。
 * \param transport_version 传输版本号（如 HS_COMMON_VIRTIO_MMIO_VERSION_3），用于选择 legacy/modern 格式。
 */
void hs_common_virtio_i2c_runtime_set_transport_version(hs_common_virtio_i2c_runtime_t *runtime,
        uint32_t transport_version);
/**
 * \brief 读取I2C 控制器运行时传输版本号。
 *
 * \param runtime 运行时配置结构体指针，可为 NULL（为 NULL 时输出安全默认值或返回 0）。
 *
 * \return 传输版本号；runtime 为 NULL 时返回 0。
 */
uint32_t hs_common_virtio_i2c_runtime_get_transport_version(const hs_common_virtio_i2c_runtime_t *runtime);

/**
 * \brief 初始化 I2C 缓冲区访问器结构体为零值。
 *
 * \param buf 缓冲区描述结构体指针；NULL 时直接返回。
 */
void hs_common_virtio_i2c_buf_init(hs_common_virtio_i2c_buf_t *buf);
/**
 * \brief 设置 I2C 缓冲区访问器（上下文、长度与读写回调）。
 *
 * \param buf 缓冲区描述结构体指针；NULL 时直接返回。
 * \param ctx 请求/页访问上下文指针，绑定到访问器供后续回调校验；可为 NULL（由设备管理生命周期）。
 * \param len 缓冲区可访问长度（单位：字节）。
 * \param read 缓冲区读访问回调函数指针，可为 NULL；具体必需性由设备初始化校验。
 * \param write 缓冲区写访问回调函数指针，可为 NULL；具体必需性由设备初始化校验。
 */
void hs_common_virtio_i2c_buf_set_accessor(hs_common_virtio_i2c_buf_t *buf,
        hs_common_virtio_i2c_req_ctx_t *ctx, size_t len,
        bool (*read)(hs_common_virtio_i2c_req_ctx_t *ctx, uint64_t token,
                uint32_t generation, size_t off, uint8_t *data, size_t len),
        bool (*write)(hs_common_virtio_i2c_req_ctx_t *ctx, uint64_t token,
                uint32_t generation, size_t off, const uint8_t *data, size_t len));
/**
 * \brief 读取 I2C 缓冲区访问器（上下文、长度与读写回调）。
 *
 * \param buf 缓冲区描述结构体指针，可为 NULL（为 NULL 时输出安全默认值）。
 * \param ctx 输出访问上下文指针的存储位置，可为 NULL。
 * \param len 输出缓冲区可访问长度的存储位置，可为 NULL。
 * \param read 输出缓冲区读访问回调函数指针的存储位置，可为 NULL。
 * \param write 输出缓冲区写访问回调函数指针的存储位置，可为 NULL。
 */
void hs_common_virtio_i2c_buf_get_accessor(const hs_common_virtio_i2c_buf_t *buf,
        hs_common_virtio_i2c_req_ctx_t **ctx, size_t *len,
        bool (**read)(hs_common_virtio_i2c_req_ctx_t *ctx, uint64_t token,
                uint32_t generation, size_t off, uint8_t *data, size_t len),
        bool (**write)(hs_common_virtio_i2c_req_ctx_t *ctx, uint64_t token,
                uint32_t generation, size_t off, const uint8_t *data, size_t len));
/**
 * \brief 将I2C 控制器后端配置初始化为安全默认值（全部清零）。
 *
 * \param backend 后端配置结构体指针；NULL 时直接返回。
 */
void hs_common_virtio_i2c_backend_init(hs_common_virtio_i2c_backend_t *backend);
/**
 * \brief 设置I2C 控制器后端用户数据指针。
 *
 * \param backend 后端配置结构体指针，可为 NULL（NULL 时安全返回）。
 * \param usr 后端用户数据指针，可为 NULL；设备回调时通过 backend.usr 取回。
 */
void hs_common_virtio_i2c_backend_set_usr(hs_common_virtio_i2c_backend_t *backend,
        void *usr);
/**
 * \brief 读取I2C 控制器后端用户数据指针。
 *
 * \param backend 后端配置结构体指针，可为 NULL（为 NULL 时输出安全默认值）。
 *
 * \return 后端用户数据指针；backend 为 NULL 时返回 NULL。
 */
void *hs_common_virtio_i2c_backend_get_usr(const hs_common_virtio_i2c_backend_t *backend);
/**
 * \brief 设置 I2C 后端传输回调。
 *
 * \param backend 后端配置结构体指针，可为 NULL（NULL 时安全返回）。
 * \param xfer I2C 传输请求回调函数指针，可为 NULL；具体必需性由设备初始化校验。
 */
void hs_common_virtio_i2c_backend_set_callbacks(
        hs_common_virtio_i2c_backend_t *backend,
        hs_common_virtio_i2c_backend_result_t (*xfer)(hs_common_virtio_i2c_t *dev,
                uint64_t token, void *ctx, uint16_t addr, uint32_t flags,
                bool is_read, const hs_common_virtio_i2c_buf_t *buf));
/**
 * \brief 读取 I2C 后端传输回调。
 *
 * \param backend 后端配置结构体指针，可为 NULL（为 NULL 时输出安全默认值）。
 * \param xfer 输出I2C 传输请求回调函数指针的存储位置，可为 NULL。
 */
void hs_common_virtio_i2c_backend_get_callbacks(
        const hs_common_virtio_i2c_backend_t *backend,
        hs_common_virtio_i2c_backend_result_t (**xfer)(hs_common_virtio_i2c_t *dev,
                uint64_t token, void *ctx, uint16_t addr, uint32_t flags,
                bool is_read, const hs_common_virtio_i2c_buf_t *buf));
/**
 * \brief 设置I2C 控制器后端生命周期控制回调组（挂起、复位或反初始化等）。
 *
 * \param backend 后端配置结构体指针，可为 NULL（NULL 时安全返回）。
 * \param cancel 异步请求取消回调函数指针，可为 NULL；具体必需性由设备初始化校验。
 * \param suspend 挂起/恢复协商回调函数指针，可为 NULL；具体必需性由设备初始化校验。
 * \param deinit 后端反初始化回调函数指针，可为 NULL；具体必需性由设备初始化校验。
 */
void hs_common_virtio_i2c_backend_set_lifecycle(
        hs_common_virtio_i2c_backend_t *backend,
        void (*cancel)(hs_common_virtio_i2c_t *dev, uint64_t token, void *ctx),
        hs_common_virtio_suspend_result_t (*suspend)(hs_common_virtio_i2c_t *dev,
                bool suspend),
        void (*deinit)(hs_common_virtio_i2c_t *dev));
/**
 * \brief 读取I2C 控制器后端生命周期控制回调组（挂起、复位或反初始化等）。
 *
 * \param backend 后端配置结构体指针，可为 NULL（为 NULL 时输出安全默认值）。
 * \param cancel 输出异步请求取消回调函数指针的存储位置，可为 NULL。
 * \param suspend 输出挂起/恢复协商回调函数指针的存储位置，可为 NULL。
 * \param deinit 输出后端反初始化回调函数指针的存储位置，可为 NULL。
 */
void hs_common_virtio_i2c_backend_get_lifecycle(
        const hs_common_virtio_i2c_backend_t *backend,
        void (**cancel)(hs_common_virtio_i2c_t *dev, uint64_t token, void *ctx),
        hs_common_virtio_suspend_result_t (**suspend)(hs_common_virtio_i2c_t *dev,
                bool suspend),
        void (**deinit)(hs_common_virtio_i2c_t *dev));

#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_VIRTIO_DEVICE_I2C_H__
