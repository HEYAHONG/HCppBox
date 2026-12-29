/***************************************************************
 * Name:      virtio_rtc.h
 * Purpose:   声明virtio-rtc设备接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-25
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_VIRTIO_DEVICE_RTC_H__
#define __HS_COMMON_VIRTIO_DEVICE_RTC_H__
#include "../../virtio.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#ifndef HS_COMMON_VIRTIO_RTC_REQUESTQ_SIZE_MAX
#define HS_COMMON_VIRTIO_RTC_REQUESTQ_SIZE_MAX 64u
#endif
#ifndef HS_COMMON_VIRTIO_RTC_ALARMQ_SIZE_MAX
#define HS_COMMON_VIRTIO_RTC_ALARMQ_SIZE_MAX 64u
#endif
#ifndef HS_COMMON_VIRTIO_RTC_MAX_CLOCKS
#define HS_COMMON_VIRTIO_RTC_MAX_CLOCKS 16u
#endif

#define HS_COMMON_VIRTIO_RTC_F_ALARM 0u
#define HS_COMMON_VIRTIO_RTC_CLOCK_UTC 0u
#define HS_COMMON_VIRTIO_RTC_CLOCK_TAI 1u
#define HS_COMMON_VIRTIO_RTC_CLOCK_MONOTONIC 2u
#define HS_COMMON_VIRTIO_RTC_CLOCK_UTC_SMEARED 3u
#define HS_COMMON_VIRTIO_RTC_CLOCK_UTC_MAYBE_SMEARED 4u

#define HS_COMMON_VIRTIO_RTC_S_OK 0u
#define HS_COMMON_VIRTIO_RTC_S_EOPNOTSUPP 2u
#define HS_COMMON_VIRTIO_RTC_S_ENODEV 3u
#define HS_COMMON_VIRTIO_RTC_S_EINVAL 4u
#define HS_COMMON_VIRTIO_RTC_S_EIO 5u

typedef struct hs_common_virtio_rtc_clock_info
{
    uint8_t type;
    uint8_t leap_second_smearing;
    uint8_t alarm_capable;
    uint8_t reserved;
    uint32_t cross_counter_mask;
} hs_common_virtio_rtc_clock_info_t;

typedef enum
{
    HS_COMMON_VIRTIO_RTC_BACKEND_OK = 0,
    HS_COMMON_VIRTIO_RTC_BACKEND_EOPNOTSUPP = 1,
    HS_COMMON_VIRTIO_RTC_BACKEND_ENODEV = 2,
    HS_COMMON_VIRTIO_RTC_BACKEND_EINVAL = 3,
    HS_COMMON_VIRTIO_RTC_BACKEND_EIO = 4,
    HS_COMMON_VIRTIO_RTC_BACKEND_PENDING = 5
} hs_common_virtio_rtc_backend_result_t;

typedef struct hs_common_virtio_rtc_t hs_common_virtio_rtc_t;

typedef struct hs_common_virtio_rtc_backend
{
    void *usr;
    uint16_t num_clocks;
    const hs_common_virtio_rtc_clock_info_t *clocks;
    hs_common_virtio_rtc_backend_result_t (*read_clock_snapshot)(
            hs_common_virtio_rtc_t *dev, uint16_t clock_id, uint64_t *reading_ns);
    hs_common_virtio_rtc_backend_result_t (*read_clock)(
            hs_common_virtio_rtc_t *dev, uint64_t token, void *ctx, uint16_t clock_id,
            uint64_t *reading_ns);
    hs_common_virtio_rtc_backend_result_t (*read_cross)(
            hs_common_virtio_rtc_t *dev, uint64_t token, void *ctx, uint16_t clock_id,
            uint8_t hw_counter, uint64_t *reading_ns, uint64_t *counter_cycles);
    hs_common_virtio_rtc_backend_result_t (*cross_cap)(
            hs_common_virtio_rtc_t *dev, uint16_t clock_id, uint8_t hw_counter,
            uint8_t *supported);
    void (*cancel)(hs_common_virtio_rtc_t *dev, uint64_t token, void *ctx);
    hs_common_virtio_suspend_result_t (*suspend)(hs_common_virtio_rtc_t *dev, bool suspend);
    void (*deinit)(hs_common_virtio_rtc_t *dev);
} hs_common_virtio_rtc_backend_t;

typedef struct hs_common_virtio_rtc_req_ctx
{
    hs_common_virtio_chain_t chain;
    uint32_t fifo_seq;
    uint64_t token;
    uint32_t generation;
    uint16_t msg_type;
    uint16_t clock_id;
    uint8_t hw_counter;
    uint8_t reserved0;
    uint32_t state;
    uint8_t result_status;
    uint32_t has_write : 1;
    uint32_t used_len_is_header_only : 1;
    uint32_t done : 1;
    uint32_t async_pending : 1;
    uint32_t reserved_bits : 28;
    uint64_t reading_ns;
    uint64_t counter_cycles;
    uint32_t response_size;
} hs_common_virtio_rtc_req_ctx_t;

typedef struct hs_common_virtio_rtc_clock_state
{
    uint64_t alarm_time;
    uint64_t last_notified_time;
    uint64_t last_mono_reading;
    uint64_t last_sampling;
    uint64_t counter_last[17];
    uint32_t counter_valid;
    uint32_t alarm_enabled : 1;
    uint32_t alarm_armed_above : 1;
    uint32_t alarm_event_pending : 1;
    uint32_t last_notified_valid : 1;
    uint32_t last_monotonic_valid : 1;
    uint32_t last_sampling_valid : 1;
    uint32_t reserved : 26;
} hs_common_virtio_rtc_clock_state_t;

struct hs_common_virtio_rtc_t
{
    hs_common_virtio_device_t base;
    hs_common_virtio_mmio_t mmio;
    hs_common_virtio_device_ops_t ops;
    const hs_common_virtio_rtc_backend_t *backend;
    hs_common_virtio_rtc_backend_t backend_copy;
    hs_common_virtio_rtc_req_ctx_t req_ctx[HS_COMMON_VIRTIO_RTC_REQUESTQ_SIZE_MAX];
    hs_common_virtio_rtc_clock_state_t clock_state[HS_COMMON_VIRTIO_RTC_MAX_CLOCKS];
    uint64_t next_token;
    uint32_t priv_generation;
    uint32_t request_work_pending : 1;
    uint32_t alarm_work_pending : 1;
    uint32_t reserved_flags : 30;
};

typedef struct hs_common_virtio_rtc_runtime
{
    hs_common_virtio_guest_mem_t mem;
    hs_common_virtio_lock_t lock;
    hs_common_virtio_irq_callback_t irq;
    void *irq_usr;
    uint32_t transport_version;
} hs_common_virtio_rtc_runtime_t;

/**
 * \brief 获取RTC 时钟设备结构体所需字节数。
 *
 *
 * \return 设备结构体所需字节数。
 */
size_t hs_common_virtio_rtc_get_size(void);
/**
 * \brief 初始化RTC 时钟设备实例并绑定后端与运行时配置。
 *
 * \param dev 设备实例指针；NULL 时按函数语义安全返回错误或直接返回。
 * \param backend 后端配置结构体指针；不可为 NULL，设备初始化时复制其内容。
 * \param runtime 运行时配置结构体指针；不可为 NULL，NULL 时返回 HS_COMMON_VIRTIO_ERR_INVALID_ARG。
 *
 * \return HS_COMMON_VIRTIO_OK 表示成功，否则返回对应错误码（参数/配置非法或初始化失败）。
 */
hs_common_virtio_error_t hs_common_virtio_rtc_init(
        hs_common_virtio_rtc_t *dev,
        const hs_common_virtio_rtc_backend_t *backend,
        const hs_common_virtio_rtc_runtime_t *runtime);
/**
 * \brief 反初始化RTC 时钟设备实例并释放相关资源。
 *
 * \param dev 设备实例指针；NULL 时按函数语义安全返回错误或直接返回。
 */
void hs_common_virtio_rtc_deinit(hs_common_virtio_rtc_t *dev);
/**
 * \brief 驱动RTC 时钟设备处理队列请求、异步完成与状态机。
 *
 * \param dev 设备实例指针；NULL 时按函数语义安全返回错误或直接返回。
 *
 * \return HS_COMMON_VIRTIO_OK 表示成功；队列或状态异常时返回对应错误码并由核心标记需要复位。
 */
hs_common_virtio_error_t hs_common_virtio_rtc_loop(hs_common_virtio_rtc_t *dev);
/**
 * \brief 在持锁上下文中完成 RTC 异步读取请求（不重复加锁、不刷新 IRQ）。
 *
 * \param dev 设备实例指针，不可为 NULL；调用方必须已持有设备锁，函数内部不重复加锁且不刷新 IRQ。
 * \param ctx 异步请求上下文指针（由后端回调原样回传，用于校验 token/generation 并拒绝过期复用）；NULL 时忽略。
 * \param token 异步请求令牌，用于匹配待完成请求并拒绝过期调用；0 表示无效令牌。
 * \param reading_ns 读取到的时钟值（单位：纳秒）。
 */
void hs_common_virtio_rtc_complete_read_locked(hs_common_virtio_rtc_t *dev,
        void *ctx, uint64_t token, uint64_t reading_ns);
/**
 * \brief 完成 RTC 异步读取请求并及时刷新 IRQ。
 *
 * \param dev 设备实例指针；NULL 时按函数语义安全返回错误或直接返回。
 * \param ctx 异步请求上下文指针（由后端回调原样回传，用于校验 token/generation 并拒绝过期复用）；NULL 时忽略。
 * \param token 异步请求令牌，用于匹配待完成请求并拒绝过期调用；0 表示无效令牌。
 * \param reading_ns 读取到的时钟值（单位：纳秒）。
 */
void hs_common_virtio_rtc_complete_read(hs_common_virtio_rtc_t *dev,
        void *ctx, uint64_t token, uint64_t reading_ns);
/**
 * \brief 在持锁上下文中完成 RTC 跨时钟异步读取请求（不重复加锁、不刷新 IRQ）。
 *
 * \param dev 设备实例指针，不可为 NULL；调用方必须已持有设备锁，函数内部不重复加锁且不刷新 IRQ。
 * \param ctx 异步请求上下文指针（由后端回调原样回传，用于校验 token/generation 并拒绝过期复用）；NULL 时忽略。
 * \param token 异步请求令牌，用于匹配待完成请求并拒绝过期调用；0 表示无效令牌。
 * \param reading_ns 读取到的时钟值（单位：纳秒）。
 * \param counter_cycles 跨时钟读取返回的计数器周期数。
 */
void hs_common_virtio_rtc_complete_read_cross_locked(hs_common_virtio_rtc_t *dev,
        void *ctx, uint64_t token, uint64_t reading_ns, uint64_t counter_cycles);
/**
 * \brief 完成 RTC 跨时钟异步读取请求并及时刷新 IRQ。
 *
 * \param dev 设备实例指针；NULL 时按函数语义安全返回错误或直接返回。
 * \param ctx 异步请求上下文指针（由后端回调原样回传，用于校验 token/generation 并拒绝过期复用）；NULL 时忽略。
 * \param token 异步请求令牌，用于匹配待完成请求并拒绝过期调用；0 表示无效令牌。
 * \param reading_ns 读取到的时钟值（单位：纳秒）。
 * \param counter_cycles 跨时钟读取返回的计数器周期数。
 */
void hs_common_virtio_rtc_complete_read_cross(hs_common_virtio_rtc_t *dev,
        void *ctx, uint64_t token, uint64_t reading_ns, uint64_t counter_cycles);
/**
 * \brief 在持锁上下文中以错误状态完成 RTC 异步请求（不重复加锁、不刷新 IRQ）。
 *
 * \param dev 设备实例指针，不可为 NULL；调用方必须已持有设备锁，函数内部不重复加锁且不刷新 IRQ。
 * \param ctx 异步请求上下文指针（由后端回调原样回传，用于校验 token/generation 并拒绝过期复用）；NULL 时忽略。
 * \param token 异步请求令牌，用于匹配待完成请求并拒绝过期调用；0 表示无效令牌。
 * \param status 错误状态码（HS_COMMON_VIRTIO_RTC_S_*）。
 */
void hs_common_virtio_rtc_complete_error_locked(hs_common_virtio_rtc_t *dev,
        void *ctx, uint64_t token, uint8_t status);
/**
 * \brief 以错误状态完成 RTC 异步请求并及时刷新 IRQ。
 *
 * \param dev 设备实例指针；NULL 时按函数语义安全返回错误或直接返回。
 * \param ctx 异步请求上下文指针（由后端回调原样回传，用于校验 token/generation 并拒绝过期复用）；NULL 时忽略。
 * \param token 异步请求令牌，用于匹配待完成请求并拒绝过期调用；0 表示无效令牌。
 * \param status 错误状态码（HS_COMMON_VIRTIO_RTC_S_*）。
 */
void hs_common_virtio_rtc_complete_error(hs_common_virtio_rtc_t *dev,
        void *ctx, uint64_t token, uint8_t status);
/**
 * \brief 在持锁上下文中通知 RTC 闹钟触发（不重复加锁、不刷新 IRQ）。
 *
 * \param dev 设备实例指针，不可为 NULL；调用方必须已持有设备锁，函数内部不重复加锁且不刷新 IRQ。
 * \param clock_id 时钟索引，范围 0..num_clocks-1。
 */
void hs_common_virtio_rtc_notify_alarm_locked(hs_common_virtio_rtc_t *dev,
        uint16_t clock_id);
/**
 * \brief 通知 RTC 闹钟触发并及时刷新 IRQ。
 *
 * \param dev 设备实例指针；NULL 时按函数语义安全返回错误或直接返回。
 * \param clock_id 时钟索引，范围 0..num_clocks-1。
 */
void hs_common_virtio_rtc_notify_alarm(hs_common_virtio_rtc_t *dev,
        uint16_t clock_id);

/**
 * \brief 初始化RTC 时钟设备运行时配置（清零并将传输版本设为默认 V3）。
 *
 * \param runtime 运行时配置结构体指针；NULL 时直接返回。
 */
void hs_common_virtio_rtc_runtime_init(hs_common_virtio_rtc_runtime_t *runtime);
/**
 * \brief 设置RTC 时钟设备运行时 I/O 配置（guest 内存、锁与中断回调）。
 *
 * \param runtime 运行时配置结构体指针；NULL 时直接返回。
 * \param mem guest 内存访问回调配置指针；为 NULL 时清空该字段。
 * \param lock 锁回调配置指针；为 NULL 时清空该字段。
 * \param irq 中断回调函数指针；NULL 表示不使用中断。
 * \param irq_usr 中断回调用户数据指针，可为 NULL。
 */
void hs_common_virtio_rtc_runtime_set_io(hs_common_virtio_rtc_runtime_t *runtime,
        const hs_common_virtio_guest_mem_t *mem,
        const hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t irq, void *irq_usr);
/**
 * \brief 读取RTC 时钟设备运行时 I/O 配置（guest 内存、锁与中断回调）。
 *
 * \param runtime 运行时配置结构体指针，可为 NULL（为 NULL 时输出安全默认值或返回 0）。
 * \param mem 输出 guest 内存访问回调配置结构体的存储位置，可为 NULL。
 * \param lock 输出锁回调配置结构体的存储位置，可为 NULL。
 * \param irq 输出中断回调函数指针的存储位置，可为 NULL。
 * \param irq_usr 输出中断回调用户数据指针的存储位置，可为 NULL。
 */
void hs_common_virtio_rtc_runtime_get_io(const hs_common_virtio_rtc_runtime_t *runtime,
        hs_common_virtio_guest_mem_t *mem, hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t *irq, void **irq_usr);
/**
 * \brief 设置RTC 时钟设备运行时传输版本号。
 *
 * \param runtime 运行时配置结构体指针；NULL 时直接返回。
 * \param transport_version 传输版本号（如 HS_COMMON_VIRTIO_MMIO_VERSION_3），用于选择 legacy/modern 格式。
 */
void hs_common_virtio_rtc_runtime_set_transport_version(hs_common_virtio_rtc_runtime_t *runtime,
        uint32_t transport_version);
/**
 * \brief 读取RTC 时钟设备运行时传输版本号。
 *
 * \param runtime 运行时配置结构体指针，可为 NULL（为 NULL 时输出安全默认值或返回 0）。
 *
 * \return 传输版本号；runtime 为 NULL 时返回 0。
 */
uint32_t hs_common_virtio_rtc_runtime_get_transport_version(const hs_common_virtio_rtc_runtime_t *runtime);

/**
 * \brief 初始化 RTC 时钟信息结构体为零值。
 *
 * \param clock_info RTC 时钟信息结构体指针；NULL 时直接返回。
 */
void hs_common_virtio_rtc_clock_info_init(
        hs_common_virtio_rtc_clock_info_t *clock_info);
/**
 * \brief 设置 RTC 时钟类型与闰秒平滑模式。
 *
 * \param clock_info RTC 时钟信息结构体指针；NULL 时直接返回。
 * \param type RTC 时钟类型（HS_COMMON_VIRTIO_RTC_CLOCK_*）
 * \param leap_second_smearing 闰秒平滑模式
 */
void hs_common_virtio_rtc_clock_info_set_type(
        hs_common_virtio_rtc_clock_info_t *clock_info, uint8_t type,
        uint8_t leap_second_smearing);
/**
 * \brief 读取 RTC 时钟类型与闰秒平滑模式。
 *
 * \param clock_info RTC 时钟信息结构体指针，可为 NULL（为 NULL 时输出安全默认值）。
 * \param type 输出RTC 时钟类型（HS_COMMON_VIRTIO_RTC_CLOCK_*）的存储位置，可为 NULL；输入源为空时写入安全默认值。
 * \param leap_second_smearing 输出闰秒平滑模式的存储位置，可为 NULL；输入源为空时写入安全默认值。
 */
void hs_common_virtio_rtc_clock_info_get_type(
        const hs_common_virtio_rtc_clock_info_t *clock_info, uint8_t *type,
        uint8_t *leap_second_smearing);
/**
 * \brief 设置 RTC 时钟是否支持闹钟。
 *
 * \param clock_info RTC 时钟信息结构体指针；NULL 时直接返回。
 * \param alarm_capable 是否支持闹钟（true 表示支持）
 */
void hs_common_virtio_rtc_clock_info_set_alarm_capable(
        hs_common_virtio_rtc_clock_info_t *clock_info, bool alarm_capable);
/**
 * \brief 查询 RTC 时钟是否支持闹钟。
 *
 * \param clock_info RTC 时钟信息结构体指针，可为 NULL（为 NULL 时输出安全默认值）。
 *
 * \return 时钟支持闹钟时返回 true，否则返回 false。
 */
bool hs_common_virtio_rtc_clock_info_get_alarm_capable(
        const hs_common_virtio_rtc_clock_info_t *clock_info);
/**
 * \brief 设置 RTC 时钟跨时钟计数器能力掩码。
 *
 * \param clock_info RTC 时钟信息结构体指针；NULL 时直接返回。
 * \param mask 跨时钟计数器能力掩码
 */
void hs_common_virtio_rtc_clock_info_set_cross_counter_mask(
        hs_common_virtio_rtc_clock_info_t *clock_info, uint32_t mask);
/**
 * \brief 读取 RTC 时钟跨时钟计数器能力掩码。
 *
 * \param clock_info RTC 时钟信息结构体指针，可为 NULL（为 NULL 时输出安全默认值）。
 *
 * \return 跨时钟计数器能力掩码；clock_info 为 NULL 时返回 0。
 */
uint32_t hs_common_virtio_rtc_clock_info_get_cross_counter_mask(
        const hs_common_virtio_rtc_clock_info_t *clock_info);

/**
 * \brief 将RTC 时钟设备后端配置初始化为安全默认值（全部清零）。
 *
 * \param backend 后端配置结构体指针；NULL 时直接返回。
 */
void hs_common_virtio_rtc_backend_init(hs_common_virtio_rtc_backend_t *backend);
/**
 * \brief 设置RTC 时钟设备后端用户数据指针。
 *
 * \param backend 后端配置结构体指针，可为 NULL（NULL 时安全返回）。
 * \param usr 后端用户数据指针，可为 NULL；设备回调时通过 backend.usr 取回。
 */
void hs_common_virtio_rtc_backend_set_usr(hs_common_virtio_rtc_backend_t *backend,
        void *usr);
/**
 * \brief 读取RTC 时钟设备后端用户数据指针。
 *
 * \param backend 后端配置结构体指针，可为 NULL（为 NULL 时输出安全默认值）。
 *
 * \return 后端用户数据指针；backend 为 NULL 时返回 NULL。
 */
void *hs_common_virtio_rtc_backend_get_usr(const hs_common_virtio_rtc_backend_t *backend);
/**
 * \brief 设置 RTC 后端时钟数量与时钟信息数组。
 *
 * \param backend 后端配置结构体指针，可为 NULL（NULL 时安全返回）。
 * \param clocks 时钟信息数组指针；可为 NULL（num_clocks 为 0 时允许）。
 * \param num_clocks 时钟数量
 */
void hs_common_virtio_rtc_backend_set_clocks(hs_common_virtio_rtc_backend_t *backend,
        const hs_common_virtio_rtc_clock_info_t *clocks, uint16_t num_clocks);
/**
 * \brief 读取 RTC 后端时钟数量与时钟信息数组。
 *
 * \param backend 后端配置结构体指针，可为 NULL（为 NULL 时输出安全默认值）。
 * \param clocks 输出时钟信息数组指针的存储位置，可为 NULL。
 * \param num_clocks 输出时钟数量的存储位置，可为 NULL；输入源为空时写入安全默认值。
 */
void hs_common_virtio_rtc_backend_get_clocks(
        const hs_common_virtio_rtc_backend_t *backend,
        const hs_common_virtio_rtc_clock_info_t **clocks, uint16_t *num_clocks);
/**
 * \brief 设置 RTC 后端的时钟快照、读取、跨时钟读取与能力查询回调组。
 *
 * \param backend 后端配置结构体指针，可为 NULL（NULL 时安全返回）。
 * \param read_clock_snapshot 时钟快照读取回调函数指针，可为 NULL；具体必需性由设备初始化校验。
 * \param read_clock 异步时钟读取回调函数指针，可为 NULL；具体必需性由设备初始化校验。
 * \param read_cross 跨时钟异步读取回调函数指针，可为 NULL；具体必需性由设备初始化校验。
 * \param cross_cap 跨时钟计数器能力查询回调函数指针，可为 NULL；具体必需性由设备初始化校验。
 */
void hs_common_virtio_rtc_backend_set_clock_callbacks(
        hs_common_virtio_rtc_backend_t *backend,
        hs_common_virtio_rtc_backend_result_t (*read_clock_snapshot)(
                hs_common_virtio_rtc_t *dev, uint16_t clock_id,
                uint64_t *reading_ns),
        hs_common_virtio_rtc_backend_result_t (*read_clock)(hs_common_virtio_rtc_t *dev,
                uint64_t token, void *ctx, uint16_t clock_id, uint64_t *reading_ns),
        hs_common_virtio_rtc_backend_result_t (*read_cross)(hs_common_virtio_rtc_t *dev,
                uint64_t token, void *ctx, uint16_t clock_id, uint8_t hw_counter,
                uint64_t *reading_ns, uint64_t *counter_cycles),
        hs_common_virtio_rtc_backend_result_t (*cross_cap)(hs_common_virtio_rtc_t *dev,
                uint16_t clock_id, uint8_t hw_counter, uint8_t *supported));
/**
 * \brief 读取 RTC 后端的时钟快照、读取、跨时钟读取与能力查询回调组。
 *
 * \param backend 后端配置结构体指针，可为 NULL（为 NULL 时输出安全默认值）。
 * \param read_clock_snapshot 输出时钟快照读取回调函数指针的存储位置，可为 NULL。
 * \param read_clock 输出异步时钟读取回调函数指针的存储位置，可为 NULL。
 * \param read_cross 输出跨时钟异步读取回调函数指针的存储位置，可为 NULL。
 * \param cross_cap 输出跨时钟计数器能力查询回调函数指针的存储位置，可为 NULL。
 */
void hs_common_virtio_rtc_backend_get_clock_callbacks(
        const hs_common_virtio_rtc_backend_t *backend,
        hs_common_virtio_rtc_backend_result_t (**read_clock_snapshot)(
                hs_common_virtio_rtc_t *dev, uint16_t clock_id,
                uint64_t *reading_ns),
        hs_common_virtio_rtc_backend_result_t (**read_clock)(hs_common_virtio_rtc_t *dev,
                uint64_t token, void *ctx, uint16_t clock_id, uint64_t *reading_ns),
        hs_common_virtio_rtc_backend_result_t (**read_cross)(hs_common_virtio_rtc_t *dev,
                uint64_t token, void *ctx, uint16_t clock_id, uint8_t hw_counter,
                uint64_t *reading_ns, uint64_t *counter_cycles),
        hs_common_virtio_rtc_backend_result_t (**cross_cap)(hs_common_virtio_rtc_t *dev,
                uint16_t clock_id, uint8_t hw_counter, uint8_t *supported));
/**
 * \brief 设置RTC 时钟设备后端生命周期控制回调组（挂起、复位或反初始化等）。
 *
 * \param backend 后端配置结构体指针，可为 NULL（NULL 时安全返回）。
 * \param cancel 异步请求取消回调函数指针，可为 NULL；具体必需性由设备初始化校验。
 * \param suspend 挂起/恢复协商回调函数指针，可为 NULL；具体必需性由设备初始化校验。
 * \param deinit 后端反初始化回调函数指针，可为 NULL；具体必需性由设备初始化校验。
 */
void hs_common_virtio_rtc_backend_set_lifecycle(
        hs_common_virtio_rtc_backend_t *backend,
        void (*cancel)(hs_common_virtio_rtc_t *dev, uint64_t token, void *ctx),
        hs_common_virtio_suspend_result_t (*suspend)(hs_common_virtio_rtc_t *dev,
                bool suspend),
        void (*deinit)(hs_common_virtio_rtc_t *dev));
/**
 * \brief 读取RTC 时钟设备后端生命周期控制回调组（挂起、复位或反初始化等）。
 *
 * \param backend 后端配置结构体指针，可为 NULL（为 NULL 时输出安全默认值）。
 * \param cancel 输出异步请求取消回调函数指针的存储位置，可为 NULL。
 * \param suspend 输出挂起/恢复协商回调函数指针的存储位置，可为 NULL。
 * \param deinit 输出后端反初始化回调函数指针的存储位置，可为 NULL。
 */
void hs_common_virtio_rtc_backend_get_lifecycle(
        const hs_common_virtio_rtc_backend_t *backend,
        void (**cancel)(hs_common_virtio_rtc_t *dev, uint64_t token, void *ctx),
        hs_common_virtio_suspend_result_t (**suspend)(hs_common_virtio_rtc_t *dev,
                bool suspend),
        void (**deinit)(hs_common_virtio_rtc_t *dev));

#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_VIRTIO_DEVICE_RTC_H__
