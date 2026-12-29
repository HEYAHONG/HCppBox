/***************************************************************
 * Name:      virtio_spi.h
 * Purpose:   声明virtio-spi设备接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-25
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_VIRTIO_DEVICE_SPI_H__
#define __HS_COMMON_VIRTIO_DEVICE_SPI_H__
#include "../../virtio.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#ifndef HS_COMMON_VIRTIO_SPI_REQUESTQ_SIZE_MAX
#define HS_COMMON_VIRTIO_SPI_REQUESTQ_SIZE_MAX 64u
#endif

#define HS_COMMON_VIRTIO_SPI_TRANS_OK 0u
#define HS_COMMON_VIRTIO_SPI_TRANS_PARAM_ERR 1u
#define HS_COMMON_VIRTIO_SPI_TRANS_ERR 2u

typedef enum
{
    HS_COMMON_VIRTIO_SPI_BACKEND_OK = 0,
    HS_COMMON_VIRTIO_SPI_BACKEND_TRANS_ERR = 1,
    HS_COMMON_VIRTIO_SPI_BACKEND_PENDING = 2
} hs_common_virtio_spi_backend_result_t;

typedef struct hs_common_virtio_spi_t hs_common_virtio_spi_t;
typedef struct hs_common_virtio_spi_req_ctx hs_common_virtio_spi_req_ctx_t;

typedef struct hs_common_virtio_spi_buf
{
    hs_common_virtio_spi_req_ctx_t *ctx;
    uint32_t kind;
    uint32_t reserved;
    size_t len;
    bool (*read)(hs_common_virtio_spi_req_ctx_t *ctx, uint64_t token,
                 uint32_t generation, size_t off, uint8_t *data, size_t len);
    bool (*write)(hs_common_virtio_spi_req_ctx_t *ctx, uint64_t token,
                  uint32_t generation, size_t off, const uint8_t *data, size_t len);
} hs_common_virtio_spi_buf_t;

typedef struct hs_common_virtio_spi_transfer_head_cfg
{
    uint8_t chip_select_id;
    uint8_t bits_per_word;
    uint8_t cs_change;
    uint8_t tx_nbits;
    uint8_t rx_nbits;
    uint8_t reserved[3];
    uint32_t mode;
    uint32_t freq;
    uint32_t word_delay_ns;
    uint32_t cs_setup_ns;
    uint32_t cs_delay_hold_ns;
    uint32_t cs_change_delay_inactive_ns;
} hs_common_virtio_spi_transfer_head_cfg_t;

typedef struct hs_common_virtio_spi_config
{
    uint8_t cs_max_number;
    uint8_t cs_change_supported;
    uint8_t tx_nbits_supported;
    uint8_t rx_nbits_supported;
    uint32_t bits_per_word_mask;
    uint32_t mode_func_supported;
    uint32_t max_freq_hz;
    uint32_t max_word_delay_ns;
    uint32_t max_cs_setup_ns;
    uint32_t max_cs_hold_ns;
    uint32_t max_cs_inactive_ns;
} hs_common_virtio_spi_config_t;

typedef struct hs_common_virtio_spi_backend
{
    void *usr;
    hs_common_virtio_spi_config_t config;
    hs_common_virtio_spi_backend_result_t (*transfer)(
            hs_common_virtio_spi_t *dev, uint64_t token, void *ctx,
            const hs_common_virtio_spi_transfer_head_cfg_t *head,
            const hs_common_virtio_spi_buf_t *tx,
            const hs_common_virtio_spi_buf_t *rx);
    void (*cancel)(hs_common_virtio_spi_t *dev, uint64_t token, void *ctx);
    hs_common_virtio_suspend_result_t (*suspend)(hs_common_virtio_spi_t *dev, bool suspend);
    void (*deinit)(hs_common_virtio_spi_t *dev);
} hs_common_virtio_spi_backend_t;

struct hs_common_virtio_spi_req_ctx
{
    hs_common_virtio_chain_t chain;
    uint64_t token;
    uint32_t generation;
    uint32_t tx_len, rx_len, in_len, out_len;
    uint32_t rx_written;
    uint32_t state;
    uint8_t result;
    uint32_t is_read : 1;
    uint32_t is_write : 1;
    uint32_t full_duplex : 1;
    uint32_t has_write : 1;
    uint32_t used_is_in_len : 1;
    uint32_t done : 1;
    uint32_t async_pending : 1;
    uint32_t rx_written_full : 1;
    uint32_t reserved_bits : 24;
    uint32_t used_len;
    hs_common_virtio_spi_buf_t tx_buf, rx_buf;
    hs_common_virtio_spi_t *owner;
    uint32_t result_off;
};

struct hs_common_virtio_spi_t
{
    hs_common_virtio_device_t base;
    hs_common_virtio_mmio_t mmio;
    hs_common_virtio_device_ops_t ops;
    const hs_common_virtio_spi_backend_t *backend;
    hs_common_virtio_spi_backend_t backend_copy;
    hs_common_virtio_spi_req_ctx_t active_ctx;
    uint64_t next_token;
    uint32_t priv_generation;
    uint32_t request_work_pending : 1;
    uint32_t reserved_flags : 31;
};

typedef struct hs_common_virtio_spi_runtime
{
    hs_common_virtio_guest_mem_t mem;
    hs_common_virtio_lock_t lock;
    hs_common_virtio_irq_callback_t irq;
    void *irq_usr;
    uint32_t transport_version;
} hs_common_virtio_spi_runtime_t;

/**
 * \brief 获取SPI 控制器结构体所需字节数。
 *
 *
 * \return 设备结构体所需字节数。
 */
size_t hs_common_virtio_spi_get_size(void);
/**
 * \brief 初始化SPI 控制器实例并绑定后端与运行时配置。
 *
 * \param dev 设备实例指针；NULL 时按函数语义安全返回错误或直接返回。
 * \param backend 后端配置结构体指针；不可为 NULL，设备初始化时复制其内容。
 * \param runtime 运行时配置结构体指针；不可为 NULL，NULL 时返回 HS_COMMON_VIRTIO_ERR_INVALID_ARG。
 *
 * \return HS_COMMON_VIRTIO_OK 表示成功，否则返回对应错误码（参数/配置非法或初始化失败）。
 */
hs_common_virtio_error_t hs_common_virtio_spi_init(hs_common_virtio_spi_t *dev,
        const hs_common_virtio_spi_backend_t *backend,
        const hs_common_virtio_spi_runtime_t *runtime);
/**
 * \brief 反初始化SPI 控制器实例并释放相关资源。
 *
 * \param dev 设备实例指针；NULL 时按函数语义安全返回错误或直接返回。
 */
void hs_common_virtio_spi_deinit(hs_common_virtio_spi_t *dev);
/**
 * \brief 驱动SPI 控制器处理队列请求、异步完成与状态机。
 *
 * \param dev 设备实例指针；NULL 时按函数语义安全返回错误或直接返回。
 *
 * \return HS_COMMON_VIRTIO_OK 表示成功；队列或状态异常时返回对应错误码并由核心标记需要复位。
 */
hs_common_virtio_error_t hs_common_virtio_spi_loop(hs_common_virtio_spi_t *dev);
/**
 * \brief 在持锁上下文中提交 SPI 异步传输结果（不重复加锁、不刷新 IRQ）。
 *
 * \param dev 设备实例指针，不可为 NULL；调用方必须已持有设备锁，函数内部不重复加锁且不刷新 IRQ。
 * \param ctx 异步请求上下文指针（由后端回调原样回传，用于校验 token/generation 并拒绝过期复用）；NULL 时忽略。
 * \param token 异步请求令牌，用于匹配待完成请求并拒绝过期调用；0 表示无效令牌。
 * \param result SPI 后端传输结果（HS_COMMON_VIRTIO_SPI_BACKEND_*）。
 */
void hs_common_virtio_spi_complete_locked(hs_common_virtio_spi_t *dev, void *ctx,
        uint64_t token, hs_common_virtio_spi_backend_result_t result);
/**
 * \brief 提交 SPI 异步传输结果并及时刷新 IRQ。
 *
 * \param dev 设备实例指针；NULL 时按函数语义安全返回错误或直接返回。
 * \param ctx 异步请求上下文指针（由后端回调原样回传，用于校验 token/generation 并拒绝过期复用）；NULL 时忽略。
 * \param token 异步请求令牌，用于匹配待完成请求并拒绝过期调用；0 表示无效令牌。
 * \param result SPI 后端传输结果（HS_COMMON_VIRTIO_SPI_BACKEND_*）。
 */
void hs_common_virtio_spi_complete(hs_common_virtio_spi_t *dev, void *ctx,
        uint64_t token, hs_common_virtio_spi_backend_result_t result);

/**
 * \brief 初始化SPI 控制器运行时配置（清零并将传输版本设为默认 V3）。
 *
 * \param runtime 运行时配置结构体指针；NULL 时直接返回。
 */
void hs_common_virtio_spi_runtime_init(hs_common_virtio_spi_runtime_t *runtime);
/**
 * \brief 设置SPI 控制器运行时 I/O 配置（guest 内存、锁与中断回调）。
 *
 * \param runtime 运行时配置结构体指针；NULL 时直接返回。
 * \param mem guest 内存访问回调配置指针；为 NULL 时清空该字段。
 * \param lock 锁回调配置指针；为 NULL 时清空该字段。
 * \param irq 中断回调函数指针；NULL 表示不使用中断。
 * \param irq_usr 中断回调用户数据指针，可为 NULL。
 */
void hs_common_virtio_spi_runtime_set_io(hs_common_virtio_spi_runtime_t *runtime,
        const hs_common_virtio_guest_mem_t *mem,
        const hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t irq, void *irq_usr);
/**
 * \brief 读取SPI 控制器运行时 I/O 配置（guest 内存、锁与中断回调）。
 *
 * \param runtime 运行时配置结构体指针，可为 NULL（为 NULL 时输出安全默认值或返回 0）。
 * \param mem 输出 guest 内存访问回调配置结构体的存储位置，可为 NULL。
 * \param lock 输出锁回调配置结构体的存储位置，可为 NULL。
 * \param irq 输出中断回调函数指针的存储位置，可为 NULL。
 * \param irq_usr 输出中断回调用户数据指针的存储位置，可为 NULL。
 */
void hs_common_virtio_spi_runtime_get_io(const hs_common_virtio_spi_runtime_t *runtime,
        hs_common_virtio_guest_mem_t *mem, hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t *irq, void **irq_usr);
/**
 * \brief 设置SPI 控制器运行时传输版本号。
 *
 * \param runtime 运行时配置结构体指针；NULL 时直接返回。
 * \param transport_version 传输版本号（如 HS_COMMON_VIRTIO_MMIO_VERSION_3），用于选择 legacy/modern 格式。
 */
void hs_common_virtio_spi_runtime_set_transport_version(hs_common_virtio_spi_runtime_t *runtime,
        uint32_t transport_version);
/**
 * \brief 读取SPI 控制器运行时传输版本号。
 *
 * \param runtime 运行时配置结构体指针，可为 NULL（为 NULL 时输出安全默认值或返回 0）。
 *
 * \return 传输版本号；runtime 为 NULL 时返回 0。
 */
uint32_t hs_common_virtio_spi_runtime_get_transport_version(const hs_common_virtio_spi_runtime_t *runtime);

/**
 * \brief 初始化 SPI 缓冲区访问器结构体为零值。
 *
 * \param buf 缓冲区描述结构体指针；NULL 时直接返回。
 */
void hs_common_virtio_spi_buf_init(hs_common_virtio_spi_buf_t *buf);
/**
 * \brief 设置 SPI 缓冲区访问器（上下文、长度与读写回调）。
 *
 * \param buf 缓冲区描述结构体指针；NULL 时直接返回。
 * \param ctx 请求/页访问上下文指针，绑定到访问器供后续回调校验；可为 NULL（由设备管理生命周期）。
 * \param len 缓冲区可访问长度（单位：字节）。
 * \param read 缓冲区读访问回调函数指针，可为 NULL；具体必需性由设备初始化校验。
 * \param write 缓冲区写访问回调函数指针，可为 NULL；具体必需性由设备初始化校验。
 */
void hs_common_virtio_spi_buf_set_accessor(hs_common_virtio_spi_buf_t *buf,
        hs_common_virtio_spi_req_ctx_t *ctx, size_t len,
        bool (*read)(hs_common_virtio_spi_req_ctx_t *ctx, uint64_t token,
                uint32_t generation, size_t off, uint8_t *data, size_t len),
        bool (*write)(hs_common_virtio_spi_req_ctx_t *ctx, uint64_t token,
                uint32_t generation, size_t off, const uint8_t *data, size_t len));
/**
 * \brief 读取 SPI 缓冲区访问器（上下文、长度与读写回调）。
 *
 * \param buf 缓冲区描述结构体指针，可为 NULL（为 NULL 时输出安全默认值）。
 * \param ctx 输出访问上下文指针的存储位置，可为 NULL。
 * \param len 输出缓冲区可访问长度的存储位置，可为 NULL。
 * \param read 输出缓冲区读访问回调函数指针的存储位置，可为 NULL。
 * \param write 输出缓冲区写访问回调函数指针的存储位置，可为 NULL。
 */
void hs_common_virtio_spi_buf_get_accessor(const hs_common_virtio_spi_buf_t *buf,
        hs_common_virtio_spi_req_ctx_t **ctx, size_t *len,
        bool (**read)(hs_common_virtio_spi_req_ctx_t *ctx, uint64_t token,
                uint32_t generation, size_t off, uint8_t *data, size_t len),
        bool (**write)(hs_common_virtio_spi_req_ctx_t *ctx, uint64_t token,
                uint32_t generation, size_t off, const uint8_t *data, size_t len));
/**
 * \brief 设置 SPI 缓冲区类型标记（发送/接收）。
 *
 * \param buf 缓冲区描述结构体指针；NULL 时直接返回。
 * \param kind SPI 缓冲区类型标记（如发送/接收）
 */
void hs_common_virtio_spi_buf_set_kind(hs_common_virtio_spi_buf_t *buf,
        uint32_t kind);
/**
 * \brief 读取 SPI 缓冲区类型标记（发送/接收）。
 *
 * \param buf 缓冲区描述结构体指针，可为 NULL（为 NULL 时输出安全默认值）。
 *
 * \return 缓冲区类型标记；buf 为 NULL 时返回 0。
 */
uint32_t hs_common_virtio_spi_buf_get_kind(const hs_common_virtio_spi_buf_t *buf);

/**
 * \brief 初始化 SPI 传输头配置结构体为零值。
 *
 * \param head SPI 传输头配置结构体指针；NULL 时直接返回。
 */
void hs_common_virtio_spi_transfer_head_cfg_init(
        hs_common_virtio_spi_transfer_head_cfg_t *head);
/**
 * \brief 设置 SPI 传输头片选配置（片选 ID 与片选切换标志）。
 *
 * \param head SPI 传输头配置结构体指针；NULL 时直接返回。
 * \param chip_select_id 片选编号
 * \param cs_change 片选切换标志
 */
void hs_common_virtio_spi_transfer_head_cfg_set_chip_select(
        hs_common_virtio_spi_transfer_head_cfg_t *head, uint8_t chip_select_id,
        uint8_t cs_change);
/**
 * \brief 读取 SPI 传输头片选配置（片选 ID 与片选切换标志）。
 *
 * \param head SPI 传输头配置结构体指针，可为 NULL（为 NULL 时输出安全默认值）。
 * \param chip_select_id 输出片选编号的存储位置，可为 NULL；输入源为空时写入安全默认值。
 * \param cs_change 输出片选切换标志的存储位置，可为 NULL；输入源为空时写入安全默认值。
 */
void hs_common_virtio_spi_transfer_head_cfg_get_chip_select(
        const hs_common_virtio_spi_transfer_head_cfg_t *head,
        uint8_t *chip_select_id, uint8_t *cs_change);
/**
 * \brief 设置 SPI 传输头格式配置（字长、模式与收发线宽）。
 *
 * \param head SPI 传输头配置结构体指针；NULL 时直接返回。
 * \param bits_per_word 每字位数（如 8/16）
 * \param mode SPI 模式（CPOL/CPHA 组合）
 * \param tx_nbits 发送线宽（nbits 编码）
 * \param rx_nbits 接收线宽（nbits 编码）
 */
void hs_common_virtio_spi_transfer_head_cfg_set_format(
        hs_common_virtio_spi_transfer_head_cfg_t *head, uint8_t bits_per_word,
        uint32_t mode, uint8_t tx_nbits, uint8_t rx_nbits);
/**
 * \brief 读取 SPI 传输头格式配置（字长、模式与收发线宽）。
 *
 * \param head SPI 传输头配置结构体指针，可为 NULL（为 NULL 时输出安全默认值）。
 * \param bits_per_word 输出每字位数（如 8/16）的存储位置，可为 NULL；输入源为空时写入安全默认值。
 * \param mode 输出SPI 模式（CPOL/CPHA 组合）的存储位置，可为 NULL；输入源为空时写入安全默认值。
 * \param tx_nbits 输出发送线宽（nbits 编码）的存储位置，可为 NULL；输入源为空时写入安全默认值。
 * \param rx_nbits 输出接收线宽（nbits 编码）的存储位置，可为 NULL；输入源为空时写入安全默认值。
 */
void hs_common_virtio_spi_transfer_head_cfg_get_format(
        const hs_common_virtio_spi_transfer_head_cfg_t *head,
        uint8_t *bits_per_word, uint32_t *mode, uint8_t *tx_nbits, uint8_t *rx_nbits);
/**
 * \brief 设置 SPI 传输头时序参数（频率与各延迟）。
 *
 * \param head SPI 传输头配置结构体指针；NULL 时直接返回。
 * \param freq 时钟频率（单位：Hz）
 * \param word_delay_ns 字间延迟（单位：纳秒）
 * \param cs_setup_ns 片选建立时间（单位：纳秒）
 * \param cs_delay_hold_ns 片选保持延迟（单位：纳秒）
 * \param cs_change_delay_inactive_ns 片选切换非活动延迟（单位：纳秒）
 */
void hs_common_virtio_spi_transfer_head_cfg_set_timing(
        hs_common_virtio_spi_transfer_head_cfg_t *head, uint32_t freq,
        uint32_t word_delay_ns, uint32_t cs_setup_ns, uint32_t cs_delay_hold_ns,
        uint32_t cs_change_delay_inactive_ns);
/**
 * \brief 读取 SPI 传输头时序参数（频率与各延迟）。
 *
 * \param head SPI 传输头配置结构体指针，可为 NULL（为 NULL 时输出安全默认值）。
 * \param freq 输出时钟频率（单位：Hz）的存储位置，可为 NULL；输入源为空时写入安全默认值。
 * \param word_delay_ns 输出字间延迟（单位：纳秒）的存储位置，可为 NULL；输入源为空时写入安全默认值。
 * \param cs_setup_ns 输出片选建立时间（单位：纳秒）的存储位置，可为 NULL；输入源为空时写入安全默认值。
 * \param cs_delay_hold_ns 输出片选保持延迟（单位：纳秒）的存储位置，可为 NULL；输入源为空时写入安全默认值。
 * \param cs_change_delay_inactive_ns 输出片选切换非活动延迟（单位：纳秒）的存储位置，可为 NULL；输入源为空时写入安全默认值。
 */
void hs_common_virtio_spi_transfer_head_cfg_get_timing(
        const hs_common_virtio_spi_transfer_head_cfg_t *head, uint32_t *freq,
        uint32_t *word_delay_ns, uint32_t *cs_setup_ns, uint32_t *cs_delay_hold_ns,
        uint32_t *cs_change_delay_inactive_ns);

/**
 * \brief 初始化 SPI 后端能力配置结构体为零值。
 *
 * \param config SPI 能力配置结构体指针；NULL 时直接返回。
 */
void hs_common_virtio_spi_config_init(hs_common_virtio_spi_config_t *config);
/**
 * \brief 设置 SPI 片选能力配置（最大片选数与切换支持）。
 *
 * \param config SPI 能力配置结构体指针；NULL 时直接返回。
 * \param cs_max_number 支持的最大片选数量
 * \param cs_change_supported 是否支持片选切换
 */
void hs_common_virtio_spi_config_set_chip_select(hs_common_virtio_spi_config_t *config,
        uint8_t cs_max_number, bool cs_change_supported);
/**
 * \brief 读取 SPI 片选能力配置（最大片选数与切换支持）。
 *
 * \param config SPI 能力配置结构体指针，可为 NULL（为 NULL 时输出安全默认值）。
 * \param cs_max_number 输出支持的最大片选数量的存储位置，可为 NULL；输入源为空时写入安全默认值。
 * \param cs_change_supported 输出是否支持片选切换的存储位置，可为 NULL；输入源为空时写入安全默认值。
 */
void hs_common_virtio_spi_config_get_chip_select(
        const hs_common_virtio_spi_config_t *config, uint8_t *cs_max_number,
        bool *cs_change_supported);
/**
 * \brief 设置 SPI 线宽能力配置（收发 nbits 支持掩码）。
 *
 * \param config SPI 能力配置结构体指针；NULL 时直接返回。
 * \param tx_nbits_supported 发送线宽支持掩码
 * \param rx_nbits_supported 接收线宽支持掩码
 */
void hs_common_virtio_spi_config_set_nbits(hs_common_virtio_spi_config_t *config,
        uint8_t tx_nbits_supported, uint8_t rx_nbits_supported);
/**
 * \brief 读取 SPI 线宽能力配置（收发 nbits 支持掩码）。
 *
 * \param config SPI 能力配置结构体指针，可为 NULL（为 NULL 时输出安全默认值）。
 * \param tx_nbits_supported 输出发送线宽支持掩码的存储位置，可为 NULL；输入源为空时写入安全默认值。
 * \param rx_nbits_supported 输出接收线宽支持掩码的存储位置，可为 NULL；输入源为空时写入安全默认值。
 */
void hs_common_virtio_spi_config_get_nbits(const hs_common_virtio_spi_config_t *config,
        uint8_t *tx_nbits_supported, uint8_t *rx_nbits_supported);
/**
 * \brief 设置 SPI 格式能力配置（字长与模式支持掩码）。
 *
 * \param config SPI 能力配置结构体指针；NULL 时直接返回。
 * \param bits_per_word_mask 每字位数支持掩码
 * \param mode_func_supported SPI 模式支持掩码
 */
void hs_common_virtio_spi_config_set_format(hs_common_virtio_spi_config_t *config,
        uint32_t bits_per_word_mask, uint32_t mode_func_supported);
/**
 * \brief 读取 SPI 格式能力配置（字长与模式支持掩码）。
 *
 * \param config SPI 能力配置结构体指针，可为 NULL（为 NULL 时输出安全默认值）。
 * \param bits_per_word_mask 输出每字位数支持掩码的存储位置，可为 NULL；输入源为空时写入安全默认值。
 * \param mode_func_supported 输出SPI 模式支持掩码的存储位置，可为 NULL；输入源为空时写入安全默认值。
 */
void hs_common_virtio_spi_config_get_format(const hs_common_virtio_spi_config_t *config,
        uint32_t *bits_per_word_mask, uint32_t *mode_func_supported);
/**
 * \brief 设置 SPI 时序限制配置（最大频率与各延迟上限）。
 *
 * \param config SPI 能力配置结构体指针；NULL 时直接返回。
 * \param max_freq_hz 最大时钟频率（单位：Hz）
 * \param max_word_delay_ns 最大字间延迟（单位：纳秒）
 * \param max_cs_setup_ns 最大片选建立时间（单位：纳秒）
 * \param max_cs_hold_ns 最大片选保持时间（单位：纳秒）
 * \param max_cs_inactive_ns 最大片选非活动时间（单位：纳秒）
 */
void hs_common_virtio_spi_config_set_limits(hs_common_virtio_spi_config_t *config,
        uint32_t max_freq_hz, uint32_t max_word_delay_ns, uint32_t max_cs_setup_ns,
        uint32_t max_cs_hold_ns, uint32_t max_cs_inactive_ns);
/**
 * \brief 读取 SPI 时序限制配置（最大频率与各延迟上限）。
 *
 * \param config SPI 能力配置结构体指针，可为 NULL（为 NULL 时输出安全默认值）。
 * \param max_freq_hz 输出最大时钟频率（单位：Hz）的存储位置，可为 NULL；输入源为空时写入安全默认值。
 * \param max_word_delay_ns 输出最大字间延迟（单位：纳秒）的存储位置，可为 NULL；输入源为空时写入安全默认值。
 * \param max_cs_setup_ns 输出最大片选建立时间（单位：纳秒）的存储位置，可为 NULL；输入源为空时写入安全默认值。
 * \param max_cs_hold_ns 输出最大片选保持时间（单位：纳秒）的存储位置，可为 NULL；输入源为空时写入安全默认值。
 * \param max_cs_inactive_ns 输出最大片选非活动时间（单位：纳秒）的存储位置，可为 NULL；输入源为空时写入安全默认值。
 */
void hs_common_virtio_spi_config_get_limits(const hs_common_virtio_spi_config_t *config,
        uint32_t *max_freq_hz, uint32_t *max_word_delay_ns, uint32_t *max_cs_setup_ns,
        uint32_t *max_cs_hold_ns, uint32_t *max_cs_inactive_ns);

/**
 * \brief 将SPI 控制器后端配置初始化为安全默认值（全部清零）。
 *
 * \param backend 后端配置结构体指针；NULL 时直接返回。
 */
void hs_common_virtio_spi_backend_init(hs_common_virtio_spi_backend_t *backend);
/**
 * \brief 设置SPI 控制器后端用户数据指针。
 *
 * \param backend 后端配置结构体指针，可为 NULL（NULL 时安全返回）。
 * \param usr 后端用户数据指针，可为 NULL；设备回调时通过 backend.usr 取回。
 */
void hs_common_virtio_spi_backend_set_usr(hs_common_virtio_spi_backend_t *backend,
        void *usr);
/**
 * \brief 读取SPI 控制器后端用户数据指针。
 *
 * \param backend 后端配置结构体指针，可为 NULL（为 NULL 时输出安全默认值）。
 *
 * \return 后端用户数据指针；backend 为 NULL 时返回 NULL。
 */
void *hs_common_virtio_spi_backend_get_usr(const hs_common_virtio_spi_backend_t *backend);
/**
 * \brief 设置 SPI 后端能力配置。
 *
 * \param backend 后端配置结构体指针，可为 NULL（NULL 时安全返回）。
 * \param config SPI 后端能力配置指针；可为 NULL（为 NULL 时重置为零配置）。
 */
void hs_common_virtio_spi_backend_set_config(hs_common_virtio_spi_backend_t *backend,
        const hs_common_virtio_spi_config_t *config);
/**
 * \brief 读取 SPI 后端能力配置。
 *
 * \param backend 后端配置结构体指针，可为 NULL（为 NULL 时输出安全默认值）。
 * \param config 输出 SPI 后端能力配置结构体的存储位置，可为 NULL。
 */
void hs_common_virtio_spi_backend_get_config(const hs_common_virtio_spi_backend_t *backend,
        hs_common_virtio_spi_config_t *config);
/**
 * \brief 设置 SPI 后端传输回调。
 *
 * \param backend 后端配置结构体指针，可为 NULL（NULL 时安全返回）。
 * \param transfer SPI 传输请求回调函数指针，可为 NULL；具体必需性由设备初始化校验。
 */
void hs_common_virtio_spi_backend_set_callbacks(hs_common_virtio_spi_backend_t *backend,
        hs_common_virtio_spi_backend_result_t (*transfer)(hs_common_virtio_spi_t *dev,
                uint64_t token, void *ctx,
                const hs_common_virtio_spi_transfer_head_cfg_t *head,
                const hs_common_virtio_spi_buf_t *tx,
                const hs_common_virtio_spi_buf_t *rx));
/**
 * \brief 读取 SPI 后端传输回调。
 *
 * \param backend 后端配置结构体指针，可为 NULL（为 NULL 时输出安全默认值）。
 * \param transfer 输出SPI 传输请求回调函数指针的存储位置，可为 NULL。
 */
void hs_common_virtio_spi_backend_get_callbacks(const hs_common_virtio_spi_backend_t *backend,
        hs_common_virtio_spi_backend_result_t (**transfer)(hs_common_virtio_spi_t *dev,
                uint64_t token, void *ctx,
                const hs_common_virtio_spi_transfer_head_cfg_t *head,
                const hs_common_virtio_spi_buf_t *tx,
                const hs_common_virtio_spi_buf_t *rx));
/**
 * \brief 设置SPI 控制器后端生命周期控制回调组（挂起、复位或反初始化等）。
 *
 * \param backend 后端配置结构体指针，可为 NULL（NULL 时安全返回）。
 * \param cancel 异步请求取消回调函数指针，可为 NULL；具体必需性由设备初始化校验。
 * \param suspend 挂起/恢复协商回调函数指针，可为 NULL；具体必需性由设备初始化校验。
 * \param deinit 后端反初始化回调函数指针，可为 NULL；具体必需性由设备初始化校验。
 */
void hs_common_virtio_spi_backend_set_lifecycle(hs_common_virtio_spi_backend_t *backend,
        void (*cancel)(hs_common_virtio_spi_t *dev, uint64_t token, void *ctx),
        hs_common_virtio_suspend_result_t (*suspend)(hs_common_virtio_spi_t *dev,
                bool suspend),
        void (*deinit)(hs_common_virtio_spi_t *dev));
/**
 * \brief 读取SPI 控制器后端生命周期控制回调组（挂起、复位或反初始化等）。
 *
 * \param backend 后端配置结构体指针，可为 NULL（为 NULL 时输出安全默认值）。
 * \param cancel 输出异步请求取消回调函数指针的存储位置，可为 NULL。
 * \param suspend 输出挂起/恢复协商回调函数指针的存储位置，可为 NULL。
 * \param deinit 输出后端反初始化回调函数指针的存储位置，可为 NULL。
 */
void hs_common_virtio_spi_backend_get_lifecycle(const hs_common_virtio_spi_backend_t *backend,
        void (**cancel)(hs_common_virtio_spi_t *dev, uint64_t token, void *ctx),
        hs_common_virtio_suspend_result_t (**suspend)(hs_common_virtio_spi_t *dev,
                bool suspend),
        void (**deinit)(hs_common_virtio_spi_t *dev));

#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_VIRTIO_DEVICE_SPI_H__
