/***************************************************************
 * Name:      virtio_balloon.h
 * Purpose:   声明virtio-balloon设备接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-25
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_VIRTIO_DEVICE_BALLOON_H__
#define __HS_COMMON_VIRTIO_DEVICE_BALLOON_H__
#include "../../virtio.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#ifndef HS_COMMON_VIRTIO_BALLOON_INFLATEQ_SIZE_MAX
#define HS_COMMON_VIRTIO_BALLOON_INFLATEQ_SIZE_MAX 64u
#endif
#ifndef HS_COMMON_VIRTIO_BALLOON_DEFLATEQ_SIZE_MAX
#define HS_COMMON_VIRTIO_BALLOON_DEFLATEQ_SIZE_MAX 64u
#endif
#ifndef HS_COMMON_VIRTIO_BALLOON_STATSQ_SIZE_MAX
#define HS_COMMON_VIRTIO_BALLOON_STATSQ_SIZE_MAX 64u
#endif
#ifndef HS_COMMON_VIRTIO_BALLOON_FREE_PAGE_VQ_SIZE_MAX
#define HS_COMMON_VIRTIO_BALLOON_FREE_PAGE_VQ_SIZE_MAX 64u
#endif
#ifndef HS_COMMON_VIRTIO_BALLOON_REPORTING_VQ_SIZE_MAX
#define HS_COMMON_VIRTIO_BALLOON_REPORTING_VQ_SIZE_MAX 64u
#endif
#ifndef HS_COMMON_VIRTIO_BALLOON_ID_HISTORY
#define HS_COMMON_VIRTIO_BALLOON_ID_HISTORY 8u
#endif

#define HS_COMMON_VIRTIO_BALLOON_F_MUST_TELL_HOST 0u
#define HS_COMMON_VIRTIO_BALLOON_F_STATS_VQ 1u
#define HS_COMMON_VIRTIO_BALLOON_F_DEFLATE_ON_OOM 2u
#define HS_COMMON_VIRTIO_BALLOON_F_FREE_PAGE_HINT 3u
#define HS_COMMON_VIRTIO_BALLOON_F_PAGE_POISON 4u
#define HS_COMMON_VIRTIO_BALLOON_F_PAGE_REPORTING 5u

#define HS_COMMON_VIRTIO_BALLOON_PFN_SHIFT 12u
#define HS_COMMON_VIRTIO_BALLOON_CMD_ID_STOP 0u
#define HS_COMMON_VIRTIO_BALLOON_CMD_ID_DONE 1u

#define HS_COMMON_VIRTIO_BALLOON_HINT_STATE_STOPPED 0u
#define HS_COMMON_VIRTIO_BALLOON_HINT_STATE_REQUESTED 1u
#define HS_COMMON_VIRTIO_BALLOON_HINT_STATE_ACTIVE 2u
#define HS_COMMON_VIRTIO_BALLOON_PENDING_OP_NONE 0u
#define HS_COMMON_VIRTIO_BALLOON_PENDING_OP_BEGIN 1u
#define HS_COMMON_VIRTIO_BALLOON_PENDING_OP_STOP 2u
#define HS_COMMON_VIRTIO_BALLOON_PENDING_OP_DONE 3u

typedef enum
{
    HS_COMMON_VIRTIO_BALLOON_BACKEND_OK = 0,
    HS_COMMON_VIRTIO_BALLOON_BACKEND_ERROR = 1,
    HS_COMMON_VIRTIO_BALLOON_BACKEND_PENDING = 2
} hs_common_virtio_balloon_backend_result_t;

typedef struct hs_common_virtio_balloon_t hs_common_virtio_balloon_t;
typedef struct hs_common_virtio_balloon_page_ctx hs_common_virtio_balloon_page_ctx_t;

typedef struct hs_common_virtio_balloon_pages
{
    hs_common_virtio_balloon_page_ctx_t *ctx;
    uint16_t count;
    bool (*get)(hs_common_virtio_balloon_page_ctx_t *ctx, uint64_t token,
                uint32_t generation, uint16_t index, uint64_t *gpa, size_t *len);
    bool (*write)(hs_common_virtio_balloon_page_ctx_t *ctx, uint64_t token,
                  uint32_t generation, uint16_t index, size_t off,
                  const uint8_t *data, size_t len);
} hs_common_virtio_balloon_pages_t;

typedef struct hs_common_virtio_balloon_backend
{
    void *usr;
    uint32_t feature_capabilities;
    uint32_t require_must_tell_host : 1;
    uint32_t reporting_requires_poison : 1;
    uint32_t reserved_flags : 30;
    bool (*inflate_pfn)(hs_common_virtio_balloon_t *dev, uint32_t pfn);
    bool (*deflate_pfn)(hs_common_virtio_balloon_t *dev, uint32_t pfn);
    void (*stats_begin)(hs_common_virtio_balloon_t *dev);
    void (*stats_tag)(hs_common_virtio_balloon_t *dev, uint16_t tag, uint64_t val);
    void (*stats_commit)(hs_common_virtio_balloon_t *dev);
    bool (*stats_poll)(hs_common_virtio_balloon_t *dev);
    void (*stats_reset)(hs_common_virtio_balloon_t *dev);
    hs_common_virtio_balloon_backend_result_t (*hint_pages)(
            hs_common_virtio_balloon_t *dev, uint64_t token, void *ctx,
            uint32_t cmd_id, const hs_common_virtio_balloon_pages_t *pages);
    hs_common_virtio_balloon_backend_result_t (*report_pages)(
            hs_common_virtio_balloon_t *dev, uint64_t token, void *ctx,
            const hs_common_virtio_balloon_pages_t *pages,
            bool poison_negotiated, uint32_t poison_val);
    void (*cancel)(hs_common_virtio_balloon_t *dev, uint64_t token, void *ctx);
    void (*actual_changed)(hs_common_virtio_balloon_t *dev, uint32_t actual);
    void (*poison_val_changed)(hs_common_virtio_balloon_t *dev, uint32_t poison_val);
    hs_common_virtio_suspend_result_t (*suspend)(hs_common_virtio_balloon_t *dev,
            bool suspend);
    void (*reset)(hs_common_virtio_balloon_t *dev);
    void (*deinit)(hs_common_virtio_balloon_t *dev);
} hs_common_virtio_balloon_backend_t;

/**
 * \brief 设置 Balloon 后端提供的特性能力位掩码。
 *
 * \param backend 后端配置结构体指针，可为 NULL（NULL 时安全返回）。
 * \param capabilities 特性能力位掩码（bit0..bit5）。
 */
void hs_common_virtio_balloon_backend_set_feature_capabilities(
        hs_common_virtio_balloon_backend_t *backend, uint32_t capabilities);
/**
 * \brief 读取 Balloon 后端提供的特性能力位掩码。
 *
 * \param backend 后端配置结构体指针，可为 NULL（为 NULL 时输出安全默认值）。
 *
 * \return 当前字段值；dev 为 NULL 时返回 0。
 */
uint32_t hs_common_virtio_balloon_backend_get_feature_capabilities(
        const hs_common_virtio_balloon_backend_t *backend);

typedef struct hs_common_virtio_balloon_chain_slot
{
    hs_common_virtio_chain_t chain;
    uint64_t token;
    uint32_t generation;
    uint32_t state;
    uint32_t done : 1;
    uint32_t ok : 1;
    uint32_t reserved_bits : 30;
} hs_common_virtio_balloon_chain_slot_t;

struct hs_common_virtio_balloon_page_ctx
{
    hs_common_virtio_balloon_t *owner;
    hs_common_virtio_chain_t chain;
    uint64_t token;
    uint32_t generation;
    uint16_t count;
    uint16_t reserved;
    uint32_t phase;
    uint32_t active : 1;
    uint32_t done : 1;
    uint32_t ok : 1;
    uint32_t poison_negotiated : 1;
    uint32_t reserved_bits : 28;
    uint32_t poison_val;
};

struct hs_common_virtio_balloon_t
{
    hs_common_virtio_device_t base;
    hs_common_virtio_mmio_t mmio;
    hs_common_virtio_device_ops_t ops;
    const hs_common_virtio_balloon_backend_t *backend;
    hs_common_virtio_balloon_backend_t backend_copy;
    hs_common_virtio_balloon_chain_slot_t inflate_fifo[HS_COMMON_VIRTIO_BALLOON_INFLATEQ_SIZE_MAX];
    hs_common_virtio_balloon_chain_slot_t deflate_fifo[HS_COMMON_VIRTIO_BALLOON_DEFLATEQ_SIZE_MAX];
    hs_common_virtio_balloon_chain_slot_t stats_fifo[HS_COMMON_VIRTIO_BALLOON_STATSQ_SIZE_MAX];
    hs_common_virtio_balloon_chain_slot_t free_page_fifo[HS_COMMON_VIRTIO_BALLOON_FREE_PAGE_VQ_SIZE_MAX];
    hs_common_virtio_balloon_chain_slot_t reporting_fifo[HS_COMMON_VIRTIO_BALLOON_REPORTING_VQ_SIZE_MAX];
    uint32_t inflate_head, inflate_tail, inflate_count;
    uint32_t deflate_head, deflate_tail, deflate_count;
    uint32_t stats_head, stats_tail, stats_count;
    uint32_t free_page_head, free_page_tail, free_page_count;
    uint32_t reporting_head, reporting_tail, reporting_count;
    hs_common_virtio_balloon_chain_slot_t stats_retained;
    hs_common_virtio_balloon_page_ctx_t hint_ctx;
    hs_common_virtio_balloon_page_ctx_t report_ctx;
    uint32_t num_pages, actual, poison_val, free_page_hint_cmd_id;
    uint8_t actual_shadow[4], poison_shadow[4];
    uint64_t next_token;
    uint32_t priv_generation;
    uint8_t hint_state;
    uint8_t pending_hint_op;
    uint32_t banned_id[HS_COMMON_VIRTIO_BALLOON_ID_HISTORY];
    uint32_t banned_valid_bits;
    uint32_t stats_first_done : 1;
    uint32_t stats_requested : 1;
    uint32_t stop_seen : 1;
    uint32_t hint_done_active : 1;
    uint32_t pending_num_pages_valid : 1;
    uint32_t pending_hint_op_valid : 1;
    uint32_t stats_retained_valid : 1;
    uint32_t reserved_bits : 25;
    uint32_t pending_num_pages;
    uint32_t pending_hint_cmd;
};

typedef struct hs_common_virtio_balloon_runtime
{
    hs_common_virtio_guest_mem_t mem;
    hs_common_virtio_lock_t lock;
    hs_common_virtio_irq_callback_t irq;
    void *irq_usr;
    uint32_t transport_version;
} hs_common_virtio_balloon_runtime_t;

/**
 * \brief 获取Balloon 设备结构体所需字节数。
 *
 *
 * \return 设备结构体所需字节数。
 */
size_t hs_common_virtio_balloon_get_size(void);
/**
 * \brief 初始化Balloon 设备实例并绑定后端与运行时配置。
 *
 * \param dev 设备实例指针；NULL 时按函数语义安全返回错误或直接返回。
 * \param backend 后端配置结构体指针；不可为 NULL，设备初始化时复制其内容。
 * \param runtime 运行时配置结构体指针；不可为 NULL，NULL 时返回 HS_COMMON_VIRTIO_ERR_INVALID_ARG。
 *
 * \return HS_COMMON_VIRTIO_OK 表示成功，否则返回对应错误码（参数/配置非法或初始化失败）。
 */
hs_common_virtio_error_t hs_common_virtio_balloon_init(
        hs_common_virtio_balloon_t *dev,
        const hs_common_virtio_balloon_backend_t *backend,
        const hs_common_virtio_balloon_runtime_t *runtime);
/**
 * \brief 反初始化Balloon 设备实例并释放相关资源。
 *
 * \param dev 设备实例指针；NULL 时按函数语义安全返回错误或直接返回。
 */
void hs_common_virtio_balloon_deinit(hs_common_virtio_balloon_t *dev);
/**
 * \brief 驱动Balloon 设备处理队列请求、异步完成与状态机。
 *
 * \param dev 设备实例指针；NULL 时按函数语义安全返回错误或直接返回。
 *
 * \return HS_COMMON_VIRTIO_OK 表示成功；队列或状态异常时返回对应错误码并由核心标记需要复位。
 */
hs_common_virtio_error_t hs_common_virtio_balloon_loop(hs_common_virtio_balloon_t *dev);
/**
 * \brief 在持锁上下文中记录异步页报告完成结果（不写 used、不重复加锁、不刷新 IRQ）。
 *
 * \param dev 设备实例指针，不可为 NULL；调用方必须已持有设备锁，函数内部不重复加锁且不刷新 IRQ。
 * \param ctx 异步请求上下文指针（由后端回调原样回传，用于校验 token/generation 并拒绝过期复用）；NULL 时忽略。
 * \param token 异步请求令牌，用于匹配待完成请求并拒绝过期调用；0 表示无效令牌。
 * \param ok 异步请求是否成功；false 表示失败。
 */
void hs_common_virtio_balloon_report_complete_locked(hs_common_virtio_balloon_t *dev,
        void *ctx, uint64_t token, bool ok);
/**
 * \brief 记录异步页报告完成结果并及时刷新 IRQ。
 *
 * \param dev 设备实例指针；NULL 时按函数语义安全返回错误或直接返回。
 * \param ctx 异步请求上下文指针（由后端回调原样回传，用于校验 token/generation 并拒绝过期复用）；NULL 时忽略。
 * \param token 异步请求令牌，用于匹配待完成请求并拒绝过期调用；0 表示无效令牌。
 * \param ok 异步请求是否成功；false 表示失败。
 */
void hs_common_virtio_balloon_report_complete(hs_common_virtio_balloon_t *dev,
        void *ctx, uint64_t token, bool ok);
/**
 * \brief 在持锁上下文中设置 Balloon 页面数量（不可更新时缓存挂起事件）。
 *
 * \param dev 设备实例指针，不可为 NULL；调用方必须已持有设备锁，函数内部不重复加锁且不刷新 IRQ。
 * \param num_pages 气球页面数量（页数）。
 *
 * \return HS_COMMON_VIRTIO_OK 表示成功；命令非法或状态不允许时返回对应错误码（挂起时返回 OK 并缓存请求）。
 */
hs_common_virtio_error_t hs_common_virtio_balloon_set_num_pages_locked(
        hs_common_virtio_balloon_t *dev, uint32_t num_pages);
/**
 * \brief 设置 Balloon 页面数量并及时刷新 IRQ。
 *
 * \param dev 设备实例指针；NULL 时按函数语义安全返回错误或直接返回。
 * \param num_pages 气球页面数量（页数）。
 *
 * \return HS_COMMON_VIRTIO_OK 表示成功；命令非法或状态不允许时返回对应错误码（挂起时返回 OK 并缓存请求）。
 */
hs_common_virtio_error_t hs_common_virtio_balloon_set_num_pages(
        hs_common_virtio_balloon_t *dev, uint32_t num_pages);
/**
 * \brief 在持锁上下文中开始带新命令 ID 的自由页提示会话。
 *
 * \param dev 设备实例指针，不可为 NULL；调用方必须已持有设备锁，函数内部不重复加锁且不刷新 IRQ。
 * \param cmd_id 自由页提示命令 ID，必须大于等于 2 且未被复用。
 *
 * \return HS_COMMON_VIRTIO_OK 表示成功；命令非法或状态不允许时返回对应错误码（挂起时返回 OK 并缓存请求）。
 */
hs_common_virtio_error_t hs_common_virtio_balloon_hint_begin_locked(
        hs_common_virtio_balloon_t *dev, uint32_t cmd_id);
/**
 * \brief 开始带新命令 ID 的自由页提示会话并及时刷新 IRQ。
 *
 * \param dev 设备实例指针；NULL 时按函数语义安全返回错误或直接返回。
 * \param cmd_id 自由页提示命令 ID，必须大于等于 2 且未被复用。
 *
 * \return HS_COMMON_VIRTIO_OK 表示成功；命令非法或状态不允许时返回对应错误码（挂起时返回 OK 并缓存请求）。
 */
hs_common_virtio_error_t hs_common_virtio_balloon_hint_begin(
        hs_common_virtio_balloon_t *dev, uint32_t cmd_id);
/**
 * \brief 在持锁上下文中请求停止自由页提示并更新配置。
 *
 * \param dev 设备实例指针，不可为 NULL；调用方必须已持有设备锁，函数内部不重复加锁且不刷新 IRQ。
 *
 * \return HS_COMMON_VIRTIO_OK 表示成功；命令非法或状态不允许时返回对应错误码（挂起时返回 OK 并缓存请求）。
 */
hs_common_virtio_error_t hs_common_virtio_balloon_hint_stop_locked(
        hs_common_virtio_balloon_t *dev);
/**
 * \brief 请求停止自由页提示并及时刷新 IRQ。
 *
 * \param dev 设备实例指针；NULL 时按函数语义安全返回错误或直接返回。
 *
 * \return HS_COMMON_VIRTIO_OK 表示成功；命令非法或状态不允许时返回对应错误码（挂起时返回 OK 并缓存请求）。
 */
hs_common_virtio_error_t hs_common_virtio_balloon_hint_stop(
        hs_common_virtio_balloon_t *dev);
/**
 * \brief 在持锁上下文中通知自由页提示完成并设置 DONE 配置。
 *
 * \param dev 设备实例指针，不可为 NULL；调用方必须已持有设备锁，函数内部不重复加锁且不刷新 IRQ。
 *
 * \return HS_COMMON_VIRTIO_OK 表示成功；命令非法或状态不允许时返回对应错误码（挂起时返回 OK 并缓存请求）。
 */
hs_common_virtio_error_t hs_common_virtio_balloon_hint_done_locked(
        hs_common_virtio_balloon_t *dev);
/**
 * \brief 通知自由页提示完成并及时刷新 IRQ。
 *
 * \param dev 设备实例指针；NULL 时按函数语义安全返回错误或直接返回。
 *
 * \return HS_COMMON_VIRTIO_OK 表示成功；命令非法或状态不允许时返回对应错误码（挂起时返回 OK 并缓存请求）。
 */
hs_common_virtio_error_t hs_common_virtio_balloon_hint_done(
        hs_common_virtio_balloon_t *dev);
/**
 * \brief 在持锁上下文中置位统计请求标志。
 *
 * \param dev 设备实例指针，不可为 NULL；调用方必须已持有设备锁，函数内部不重复加锁且不刷新 IRQ。
 */
void hs_common_virtio_balloon_request_stats_locked(hs_common_virtio_balloon_t *dev);
/**
 * \brief 置位统计请求标志并及时刷新 IRQ。
 *
 * \param dev 设备实例指针；NULL 时按函数语义安全返回错误或直接返回。
 */
void hs_common_virtio_balloon_request_stats(hs_common_virtio_balloon_t *dev);
/**
 * \brief 在持锁上下文中读取 Balloon 页面数量。
 *
 * \param dev 设备实例指针，不可为 NULL；调用方必须已持有设备锁，函数内部不重复加锁且不刷新 IRQ。
 *
 * \return 当前字段值；dev 为 NULL 时返回 0。
 */
uint32_t hs_common_virtio_balloon_get_num_pages_locked(
        const hs_common_virtio_balloon_t *dev);
/**
 * \brief 读取 Balloon 页面数量（内部加锁并刷新 IRQ）。
 *
 * \param dev 设备实例指针；NULL 时按函数语义安全返回错误或直接返回。
 *
 * \return 当前字段值；dev 为 NULL 时返回 0。
 */
uint32_t hs_common_virtio_balloon_get_num_pages(
        const hs_common_virtio_balloon_t *dev);
/**
 * \brief 在持锁上下文中读取 Balloon 当前实际页面数量。
 *
 * \param dev 设备实例指针，不可为 NULL；调用方必须已持有设备锁，函数内部不重复加锁且不刷新 IRQ。
 *
 * \return 当前字段值；dev 为 NULL 时返回 0。
 */
uint32_t hs_common_virtio_balloon_get_actual_locked(
        const hs_common_virtio_balloon_t *dev);
/**
 * \brief 读取 Balloon 当前实际页面数量（内部加锁并刷新 IRQ）。
 *
 * \param dev 设备实例指针；NULL 时按函数语义安全返回错误或直接返回。
 *
 * \return 当前字段值；dev 为 NULL 时返回 0。
 */
uint32_t hs_common_virtio_balloon_get_actual(
        const hs_common_virtio_balloon_t *dev);
/**
 * \brief 在持锁上下文中读取页毒化填充值。
 *
 * \param dev 设备实例指针，不可为 NULL；调用方必须已持有设备锁，函数内部不重复加锁且不刷新 IRQ。
 *
 * \return 当前字段值；dev 为 NULL 时返回 0。
 */
uint32_t hs_common_virtio_balloon_get_poison_val_locked(
        const hs_common_virtio_balloon_t *dev);
/**
 * \brief 读取页毒化填充值（内部加锁并刷新 IRQ）。
 *
 * \param dev 设备实例指针；NULL 时按函数语义安全返回错误或直接返回。
 *
 * \return 当前字段值；dev 为 NULL 时返回 0。
 */
uint32_t hs_common_virtio_balloon_get_poison_val(
        const hs_common_virtio_balloon_t *dev);
/**
 * \brief 在持锁上下文中读取自由页提示命令 ID。
 *
 * \param dev 设备实例指针，不可为 NULL；调用方必须已持有设备锁，函数内部不重复加锁且不刷新 IRQ。
 *
 * \return 当前字段值；dev 为 NULL 时返回 0。
 */
uint32_t hs_common_virtio_balloon_get_hint_cmd_id_locked(
        const hs_common_virtio_balloon_t *dev);
/**
 * \brief 读取自由页提示命令 ID（内部加锁并刷新 IRQ）。
 *
 * \param dev 设备实例指针；NULL 时按函数语义安全返回错误或直接返回。
 *
 * \return 当前字段值；dev 为 NULL 时返回 0。
 */
uint32_t hs_common_virtio_balloon_get_hint_cmd_id(
        const hs_common_virtio_balloon_t *dev);

/**
 * \brief 初始化Balloon 设备运行时配置（清零并将传输版本设为默认 V3）。
 *
 * \param runtime 运行时配置结构体指针；NULL 时直接返回。
 */
void hs_common_virtio_balloon_runtime_init(hs_common_virtio_balloon_runtime_t *runtime);
/**
 * \brief 设置Balloon 设备运行时 I/O 配置（guest 内存、锁与中断回调）。
 *
 * \param runtime 运行时配置结构体指针；NULL 时直接返回。
 * \param mem guest 内存访问回调配置指针；为 NULL 时清空该字段。
 * \param lock 锁回调配置指针；为 NULL 时清空该字段。
 * \param irq 中断回调函数指针；NULL 表示不使用中断。
 * \param irq_usr 中断回调用户数据指针，可为 NULL。
 */
void hs_common_virtio_balloon_runtime_set_io(hs_common_virtio_balloon_runtime_t *runtime,
        const hs_common_virtio_guest_mem_t *mem,
        const hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t irq, void *irq_usr);
/**
 * \brief 读取Balloon 设备运行时 I/O 配置（guest 内存、锁与中断回调）。
 *
 * \param runtime 运行时配置结构体指针，可为 NULL（为 NULL 时输出安全默认值或返回 0）。
 * \param mem 输出 guest 内存访问回调配置结构体的存储位置，可为 NULL。
 * \param lock 输出锁回调配置结构体的存储位置，可为 NULL。
 * \param irq 输出中断回调函数指针的存储位置，可为 NULL。
 * \param irq_usr 输出中断回调用户数据指针的存储位置，可为 NULL。
 */
void hs_common_virtio_balloon_runtime_get_io(const hs_common_virtio_balloon_runtime_t *runtime,
        hs_common_virtio_guest_mem_t *mem, hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t *irq, void **irq_usr);
/**
 * \brief 设置Balloon 设备运行时传输版本号。
 *
 * \param runtime 运行时配置结构体指针；NULL 时直接返回。
 * \param transport_version 传输版本号（如 HS_COMMON_VIRTIO_MMIO_VERSION_3），用于选择 legacy/modern 格式。
 */
void hs_common_virtio_balloon_runtime_set_transport_version(hs_common_virtio_balloon_runtime_t *runtime,
        uint32_t transport_version);
/**
 * \brief 读取Balloon 设备运行时传输版本号。
 *
 * \param runtime 运行时配置结构体指针，可为 NULL（为 NULL 时输出安全默认值或返回 0）。
 *
 * \return 传输版本号；runtime 为 NULL 时返回 0。
 */
uint32_t hs_common_virtio_balloon_runtime_get_transport_version(const hs_common_virtio_balloon_runtime_t *runtime);

/**
 * \brief 初始化 Balloon pages 访问器结构体为零值。
 *
 * \param pages Balloon pages 访问器结构体指针；NULL 时直接返回。
 */
void hs_common_virtio_balloon_pages_init(hs_common_virtio_balloon_pages_t *pages);
/**
 * \brief 设置 Balloon pages 访问器（上下文、页段数量与读写回调）。
 *
 * \param pages Balloon pages 访问器结构体指针；NULL 时直接返回。
 * \param ctx 请求/页访问上下文指针，绑定到访问器供后续回调校验；可为 NULL（由设备管理生命周期）。
 * \param count pages 访问器中的可写页段数量
 * \param get 页信息读取回调函数指针，可为 NULL；具体必需性由设备初始化校验。
 * \param write 页写访问回调函数指针，可为 NULL；具体必需性由设备初始化校验。
 */
void hs_common_virtio_balloon_pages_set_accessor(hs_common_virtio_balloon_pages_t *pages,
        hs_common_virtio_balloon_page_ctx_t *ctx, uint16_t count,
        bool (*get)(hs_common_virtio_balloon_page_ctx_t *ctx, uint64_t token,
                uint32_t generation, uint16_t index, uint64_t *gpa, size_t *len),
        bool (*write)(hs_common_virtio_balloon_page_ctx_t *ctx, uint64_t token,
                uint32_t generation, uint16_t index, size_t off,
                const uint8_t *data, size_t len));
/**
 * \brief 读取 Balloon pages 访问器（上下文、页段数量与读写回调）。
 *
 * \param pages Balloon pages 访问器结构体指针，可为 NULL（为 NULL 时输出安全默认值）。
 * \param ctx 输出访问上下文指针的存储位置，可为 NULL。
 * \param count 输出pages 访问器中的可写页段数量的存储位置，可为 NULL；输入源为空时写入安全默认值。
 * \param get 输出页信息读取回调函数指针的存储位置，可为 NULL。
 * \param write 输出页写访问回调函数指针的存储位置，可为 NULL。
 */
void hs_common_virtio_balloon_pages_get_accessor(
        const hs_common_virtio_balloon_pages_t *pages,
        hs_common_virtio_balloon_page_ctx_t **ctx, uint16_t *count,
        bool (**get)(hs_common_virtio_balloon_page_ctx_t *ctx, uint64_t token,
                uint32_t generation, uint16_t index, uint64_t *gpa, size_t *len),
        bool (**write)(hs_common_virtio_balloon_page_ctx_t *ctx, uint64_t token,
                uint32_t generation, uint16_t index, size_t off,
                const uint8_t *data, size_t len));

/**
 * \brief 将Balloon 设备后端配置初始化为安全默认值（全部清零）。
 *
 * \param backend 后端配置结构体指针；NULL 时直接返回。
 */
void hs_common_virtio_balloon_backend_init(hs_common_virtio_balloon_backend_t *backend);
/**
 * \brief 设置Balloon 设备后端用户数据指针。
 *
 * \param backend 后端配置结构体指针，可为 NULL（NULL 时安全返回）。
 * \param usr 后端用户数据指针，可为 NULL；设备回调时通过 backend.usr 取回。
 */
void hs_common_virtio_balloon_backend_set_usr(hs_common_virtio_balloon_backend_t *backend,
        void *usr);
/**
 * \brief 读取Balloon 设备后端用户数据指针。
 *
 * \param backend 后端配置结构体指针，可为 NULL（为 NULL 时输出安全默认值）。
 *
 * \return 后端用户数据指针；backend 为 NULL 时返回 NULL。
 */
void *hs_common_virtio_balloon_backend_get_usr(
        const hs_common_virtio_balloon_backend_t *backend);
/**
 * \brief 设置 Balloon 后端策略（特性能力位与 MUST_TELL_HOST/报告毒化约束）。
 *
 * \param backend 后端配置结构体指针，可为 NULL（NULL 时安全返回）。
 * \param capabilities 特性能力位掩码（bit0..bit5）。
 * \param require_must_tell_host 未协商 MUST_TELL_HOST 时是否要求现代驱动拒绝（true 表示要求）
 * \param reporting_requires_poison 报告页功能是否要求提供 PAGE_POISON 能力
 */
void hs_common_virtio_balloon_backend_set_policy(
        hs_common_virtio_balloon_backend_t *backend, uint32_t capabilities,
        bool require_must_tell_host, bool reporting_requires_poison);
/**
 * \brief 读取 Balloon 后端策略（特性能力位与 MUST_TELL_HOST/报告毒化约束）。
 *
 * \param backend 后端配置结构体指针，可为 NULL（为 NULL 时输出安全默认值）。
 * \param capabilities 输出特性能力位掩码的存储位置，可为 NULL。
 * \param require_must_tell_host 输出未协商 MUST_TELL_HOST 时是否要求现代驱动拒绝（true 表示要求）的存储位置，可为 NULL；输入源为空时写入安全默认值。
 * \param reporting_requires_poison 输出报告页功能是否要求提供 PAGE_POISON 能力的存储位置，可为 NULL；输入源为空时写入安全默认值。
 */
void hs_common_virtio_balloon_backend_get_policy(
        const hs_common_virtio_balloon_backend_t *backend, uint32_t *capabilities,
        bool *require_must_tell_host, bool *reporting_requires_poison);
/**
 * \brief 设置 Balloon 后端 inflate/deflate 页 PFN 回调组。
 *
 * \param backend 后端配置结构体指针，可为 NULL（NULL 时安全返回）。
 * \param inflate_pfn inflate 页 PFN 处理回调函数指针，可为 NULL；具体必需性由设备初始化校验。
 * \param deflate_pfn deflate 页 PFN 处理回调函数指针，可为 NULL；具体必需性由设备初始化校验。
 */
void hs_common_virtio_balloon_backend_set_page_callbacks(
        hs_common_virtio_balloon_backend_t *backend,
        bool (*inflate_pfn)(hs_common_virtio_balloon_t *dev, uint32_t pfn),
        bool (*deflate_pfn)(hs_common_virtio_balloon_t *dev, uint32_t pfn));
/**
 * \brief 读取 Balloon 后端 inflate/deflate 页 PFN 回调组。
 *
 * \param backend 后端配置结构体指针，可为 NULL（为 NULL 时输出安全默认值）。
 * \param inflate_pfn 输出inflate 页 PFN 处理回调函数指针的存储位置，可为 NULL。
 * \param deflate_pfn 输出deflate 页 PFN 处理回调函数指针的存储位置，可为 NULL。
 */
void hs_common_virtio_balloon_backend_get_page_callbacks(
        const hs_common_virtio_balloon_backend_t *backend,
        bool (**inflate_pfn)(hs_common_virtio_balloon_t *dev, uint32_t pfn),
        bool (**deflate_pfn)(hs_common_virtio_balloon_t *dev, uint32_t pfn));
/**
 * \brief 设置 Balloon 后端统计回调组（begin/tag/commit/poll/reset）。
 *
 * \param backend 后端配置结构体指针，可为 NULL（NULL 时安全返回）。
 * \param stats_begin 统计遍历开始回调函数指针，可为 NULL；具体必需性由设备初始化校验。
 * \param stats_tag 统计项上报回调函数指针，可为 NULL；具体必需性由设备初始化校验。
 * \param stats_commit 统计遍历提交回调函数指针，可为 NULL；具体必需性由设备初始化校验。
 * \param stats_poll 统计轮询回调函数指针，可为 NULL；具体必需性由设备初始化校验。
 * \param stats_reset 统计缓存复位回调函数指针，可为 NULL；具体必需性由设备初始化校验。
 */
void hs_common_virtio_balloon_backend_set_stats_callbacks(
        hs_common_virtio_balloon_backend_t *backend,
        void (*stats_begin)(hs_common_virtio_balloon_t *dev),
        void (*stats_tag)(hs_common_virtio_balloon_t *dev, uint16_t tag, uint64_t val),
        void (*stats_commit)(hs_common_virtio_balloon_t *dev),
        bool (*stats_poll)(hs_common_virtio_balloon_t *dev),
        void (*stats_reset)(hs_common_virtio_balloon_t *dev));
/**
 * \brief 读取 Balloon 后端统计回调组（begin/tag/commit/poll/reset）。
 *
 * \param backend 后端配置结构体指针，可为 NULL（为 NULL 时输出安全默认值）。
 * \param stats_begin 输出统计遍历开始回调函数指针的存储位置，可为 NULL。
 * \param stats_tag 输出统计项上报回调函数指针的存储位置，可为 NULL。
 * \param stats_commit 输出统计遍历提交回调函数指针的存储位置，可为 NULL。
 * \param stats_poll 输出统计轮询回调函数指针的存储位置，可为 NULL。
 * \param stats_reset 输出统计缓存复位回调函数指针的存储位置，可为 NULL。
 */
void hs_common_virtio_balloon_backend_get_stats_callbacks(
        const hs_common_virtio_balloon_backend_t *backend,
        void (**stats_begin)(hs_common_virtio_balloon_t *dev),
        void (**stats_tag)(hs_common_virtio_balloon_t *dev, uint16_t tag, uint64_t val),
        void (**stats_commit)(hs_common_virtio_balloon_t *dev),
        bool (**stats_poll)(hs_common_virtio_balloon_t *dev),
        void (**stats_reset)(hs_common_virtio_balloon_t *dev));
/**
 * \brief 设置 Balloon 后端自由页提示、页报告与取消回调组。
 *
 * \param backend 后端配置结构体指针，可为 NULL（NULL 时安全返回）。
 * \param hint_pages 自由页提示请求回调函数指针，可为 NULL；具体必需性由设备初始化校验。
 * \param report_pages 自由页报告请求回调函数指针，可为 NULL；具体必需性由设备初始化校验。
 * \param cancel 异步请求取消回调函数指针，可为 NULL；具体必需性由设备初始化校验。
 */
void hs_common_virtio_balloon_backend_set_request_callbacks(
        hs_common_virtio_balloon_backend_t *backend,
        hs_common_virtio_balloon_backend_result_t (*hint_pages)(
                hs_common_virtio_balloon_t *dev, uint64_t token, void *ctx,
                uint32_t cmd_id, const hs_common_virtio_balloon_pages_t *pages),
        hs_common_virtio_balloon_backend_result_t (*report_pages)(
                hs_common_virtio_balloon_t *dev, uint64_t token, void *ctx,
                const hs_common_virtio_balloon_pages_t *pages,
                bool poison_negotiated, uint32_t poison_val),
        void (*cancel)(hs_common_virtio_balloon_t *dev, uint64_t token, void *ctx));
/**
 * \brief 读取 Balloon 后端自由页提示、页报告与取消回调组。
 *
 * \param backend 后端配置结构体指针，可为 NULL（为 NULL 时输出安全默认值）。
 * \param hint_pages 输出自由页提示请求回调函数指针的存储位置，可为 NULL。
 * \param report_pages 输出自由页报告请求回调函数指针的存储位置，可为 NULL。
 * \param cancel 输出异步请求取消回调函数指针的存储位置，可为 NULL。
 */
void hs_common_virtio_balloon_backend_get_request_callbacks(
        const hs_common_virtio_balloon_backend_t *backend,
        hs_common_virtio_balloon_backend_result_t (**hint_pages)(
                hs_common_virtio_balloon_t *dev, uint64_t token, void *ctx,
                uint32_t cmd_id, const hs_common_virtio_balloon_pages_t *pages),
        hs_common_virtio_balloon_backend_result_t (**report_pages)(
                hs_common_virtio_balloon_t *dev, uint64_t token, void *ctx,
                const hs_common_virtio_balloon_pages_t *pages,
                bool poison_negotiated, uint32_t poison_val),
        void (**cancel)(hs_common_virtio_balloon_t *dev, uint64_t token, void *ctx));
/**
 * \brief 设置 Balloon 后端 actual/poison_val 配置变化回调组。
 *
 * \param backend 后端配置结构体指针，可为 NULL（NULL 时安全返回）。
 * \param actual_changed actual 配置变化回调函数指针，可为 NULL；具体必需性由设备初始化校验。
 * \param poison_val_changed poison_val 配置变化回调函数指针，可为 NULL；具体必需性由设备初始化校验。
 */
void hs_common_virtio_balloon_backend_set_config_callbacks(
        hs_common_virtio_balloon_backend_t *backend,
        void (*actual_changed)(hs_common_virtio_balloon_t *dev, uint32_t actual),
        void (*poison_val_changed)(hs_common_virtio_balloon_t *dev,
                uint32_t poison_val));
/**
 * \brief 读取 Balloon 后端 actual/poison_val 配置变化回调组。
 *
 * \param backend 后端配置结构体指针，可为 NULL（为 NULL 时输出安全默认值）。
 * \param actual_changed 输出actual 配置变化回调函数指针的存储位置，可为 NULL。
 * \param poison_val_changed 输出poison_val 配置变化回调函数指针的存储位置，可为 NULL。
 */
void hs_common_virtio_balloon_backend_get_config_callbacks(
        const hs_common_virtio_balloon_backend_t *backend,
        void (**actual_changed)(hs_common_virtio_balloon_t *dev, uint32_t actual),
        void (**poison_val_changed)(hs_common_virtio_balloon_t *dev,
                uint32_t poison_val));
/**
 * \brief 设置Balloon 设备后端生命周期控制回调组（挂起、复位或反初始化等）。
 *
 * \param backend 后端配置结构体指针，可为 NULL（NULL 时安全返回）。
 * \param suspend 挂起/恢复协商回调函数指针，可为 NULL；具体必需性由设备初始化校验。
 * \param reset 后端复位回调函数指针，可为 NULL；具体必需性由设备初始化校验。
 * \param deinit 后端反初始化回调函数指针，可为 NULL；具体必需性由设备初始化校验。
 */
void hs_common_virtio_balloon_backend_set_lifecycle(
        hs_common_virtio_balloon_backend_t *backend,
        hs_common_virtio_suspend_result_t (*suspend)(hs_common_virtio_balloon_t *dev,
                bool suspend),
        void (*reset)(hs_common_virtio_balloon_t *dev),
        void (*deinit)(hs_common_virtio_balloon_t *dev));
/**
 * \brief 读取Balloon 设备后端生命周期控制回调组（挂起、复位或反初始化等）。
 *
 * \param backend 后端配置结构体指针，可为 NULL（为 NULL 时输出安全默认值）。
 * \param suspend 输出挂起/恢复协商回调函数指针的存储位置，可为 NULL。
 * \param reset 输出后端复位回调函数指针的存储位置，可为 NULL。
 * \param deinit 输出后端反初始化回调函数指针的存储位置，可为 NULL。
 */
void hs_common_virtio_balloon_backend_get_lifecycle(
        const hs_common_virtio_balloon_backend_t *backend,
        hs_common_virtio_suspend_result_t (**suspend)(hs_common_virtio_balloon_t *dev,
                bool suspend),
        void (**reset)(hs_common_virtio_balloon_t *dev),
        void (**deinit)(hs_common_virtio_balloon_t *dev));

#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_VIRTIO_DEVICE_BALLOON_H__
