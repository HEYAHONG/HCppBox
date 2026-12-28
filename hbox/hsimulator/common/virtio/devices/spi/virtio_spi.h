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

size_t hs_common_virtio_spi_get_size(void);
hs_common_virtio_error_t hs_common_virtio_spi_init(hs_common_virtio_spi_t *dev,
        const hs_common_virtio_spi_backend_t *backend,
        const hs_common_virtio_spi_runtime_t *runtime);
void hs_common_virtio_spi_deinit(hs_common_virtio_spi_t *dev);
hs_common_virtio_error_t hs_common_virtio_spi_loop(hs_common_virtio_spi_t *dev);
void hs_common_virtio_spi_complete_locked(hs_common_virtio_spi_t *dev, void *ctx,
        uint64_t token, hs_common_virtio_spi_backend_result_t result);
void hs_common_virtio_spi_complete(hs_common_virtio_spi_t *dev, void *ctx,
        uint64_t token, hs_common_virtio_spi_backend_result_t result);

void hs_common_virtio_spi_runtime_init(hs_common_virtio_spi_runtime_t *runtime);
void hs_common_virtio_spi_runtime_set_io(hs_common_virtio_spi_runtime_t *runtime,
        const hs_common_virtio_guest_mem_t *mem,
        const hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t irq, void *irq_usr);
void hs_common_virtio_spi_runtime_get_io(const hs_common_virtio_spi_runtime_t *runtime,
        hs_common_virtio_guest_mem_t *mem, hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t *irq, void **irq_usr);
void hs_common_virtio_spi_runtime_set_transport_version(hs_common_virtio_spi_runtime_t *runtime,
        uint32_t transport_version);
uint32_t hs_common_virtio_spi_runtime_get_transport_version(const hs_common_virtio_spi_runtime_t *runtime);

void hs_common_virtio_spi_buf_init(hs_common_virtio_spi_buf_t *buf);
void hs_common_virtio_spi_buf_set_accessor(hs_common_virtio_spi_buf_t *buf,
        hs_common_virtio_spi_req_ctx_t *ctx, size_t len,
        bool (*read)(hs_common_virtio_spi_req_ctx_t *ctx, uint64_t token,
                uint32_t generation, size_t off, uint8_t *data, size_t len),
        bool (*write)(hs_common_virtio_spi_req_ctx_t *ctx, uint64_t token,
                uint32_t generation, size_t off, const uint8_t *data, size_t len));
void hs_common_virtio_spi_buf_get_accessor(const hs_common_virtio_spi_buf_t *buf,
        hs_common_virtio_spi_req_ctx_t **ctx, size_t *len,
        bool (**read)(hs_common_virtio_spi_req_ctx_t *ctx, uint64_t token,
                uint32_t generation, size_t off, uint8_t *data, size_t len),
        bool (**write)(hs_common_virtio_spi_req_ctx_t *ctx, uint64_t token,
                uint32_t generation, size_t off, const uint8_t *data, size_t len));
void hs_common_virtio_spi_buf_set_kind(hs_common_virtio_spi_buf_t *buf,
        uint32_t kind);
uint32_t hs_common_virtio_spi_buf_get_kind(const hs_common_virtio_spi_buf_t *buf);

void hs_common_virtio_spi_transfer_head_cfg_init(
        hs_common_virtio_spi_transfer_head_cfg_t *head);
void hs_common_virtio_spi_transfer_head_cfg_set_chip_select(
        hs_common_virtio_spi_transfer_head_cfg_t *head, uint8_t chip_select_id,
        uint8_t cs_change);
void hs_common_virtio_spi_transfer_head_cfg_get_chip_select(
        const hs_common_virtio_spi_transfer_head_cfg_t *head,
        uint8_t *chip_select_id, uint8_t *cs_change);
void hs_common_virtio_spi_transfer_head_cfg_set_format(
        hs_common_virtio_spi_transfer_head_cfg_t *head, uint8_t bits_per_word,
        uint32_t mode, uint8_t tx_nbits, uint8_t rx_nbits);
void hs_common_virtio_spi_transfer_head_cfg_get_format(
        const hs_common_virtio_spi_transfer_head_cfg_t *head,
        uint8_t *bits_per_word, uint32_t *mode, uint8_t *tx_nbits, uint8_t *rx_nbits);
void hs_common_virtio_spi_transfer_head_cfg_set_timing(
        hs_common_virtio_spi_transfer_head_cfg_t *head, uint32_t freq,
        uint32_t word_delay_ns, uint32_t cs_setup_ns, uint32_t cs_delay_hold_ns,
        uint32_t cs_change_delay_inactive_ns);
void hs_common_virtio_spi_transfer_head_cfg_get_timing(
        const hs_common_virtio_spi_transfer_head_cfg_t *head, uint32_t *freq,
        uint32_t *word_delay_ns, uint32_t *cs_setup_ns, uint32_t *cs_delay_hold_ns,
        uint32_t *cs_change_delay_inactive_ns);

void hs_common_virtio_spi_config_init(hs_common_virtio_spi_config_t *config);
void hs_common_virtio_spi_config_set_chip_select(hs_common_virtio_spi_config_t *config,
        uint8_t cs_max_number, bool cs_change_supported);
void hs_common_virtio_spi_config_get_chip_select(
        const hs_common_virtio_spi_config_t *config, uint8_t *cs_max_number,
        bool *cs_change_supported);
void hs_common_virtio_spi_config_set_nbits(hs_common_virtio_spi_config_t *config,
        uint8_t tx_nbits_supported, uint8_t rx_nbits_supported);
void hs_common_virtio_spi_config_get_nbits(const hs_common_virtio_spi_config_t *config,
        uint8_t *tx_nbits_supported, uint8_t *rx_nbits_supported);
void hs_common_virtio_spi_config_set_format(hs_common_virtio_spi_config_t *config,
        uint32_t bits_per_word_mask, uint32_t mode_func_supported);
void hs_common_virtio_spi_config_get_format(const hs_common_virtio_spi_config_t *config,
        uint32_t *bits_per_word_mask, uint32_t *mode_func_supported);
void hs_common_virtio_spi_config_set_limits(hs_common_virtio_spi_config_t *config,
        uint32_t max_freq_hz, uint32_t max_word_delay_ns, uint32_t max_cs_setup_ns,
        uint32_t max_cs_hold_ns, uint32_t max_cs_inactive_ns);
void hs_common_virtio_spi_config_get_limits(const hs_common_virtio_spi_config_t *config,
        uint32_t *max_freq_hz, uint32_t *max_word_delay_ns, uint32_t *max_cs_setup_ns,
        uint32_t *max_cs_hold_ns, uint32_t *max_cs_inactive_ns);

void hs_common_virtio_spi_backend_init(hs_common_virtio_spi_backend_t *backend);
void hs_common_virtio_spi_backend_set_usr(hs_common_virtio_spi_backend_t *backend,
        void *usr);
void *hs_common_virtio_spi_backend_get_usr(const hs_common_virtio_spi_backend_t *backend);
void hs_common_virtio_spi_backend_set_config(hs_common_virtio_spi_backend_t *backend,
        const hs_common_virtio_spi_config_t *config);
void hs_common_virtio_spi_backend_get_config(const hs_common_virtio_spi_backend_t *backend,
        hs_common_virtio_spi_config_t *config);
void hs_common_virtio_spi_backend_set_callbacks(hs_common_virtio_spi_backend_t *backend,
        hs_common_virtio_spi_backend_result_t (*transfer)(hs_common_virtio_spi_t *dev,
                uint64_t token, void *ctx,
                const hs_common_virtio_spi_transfer_head_cfg_t *head,
                const hs_common_virtio_spi_buf_t *tx,
                const hs_common_virtio_spi_buf_t *rx));
void hs_common_virtio_spi_backend_get_callbacks(const hs_common_virtio_spi_backend_t *backend,
        hs_common_virtio_spi_backend_result_t (**transfer)(hs_common_virtio_spi_t *dev,
                uint64_t token, void *ctx,
                const hs_common_virtio_spi_transfer_head_cfg_t *head,
                const hs_common_virtio_spi_buf_t *tx,
                const hs_common_virtio_spi_buf_t *rx));
void hs_common_virtio_spi_backend_set_lifecycle(hs_common_virtio_spi_backend_t *backend,
        void (*cancel)(hs_common_virtio_spi_t *dev, uint64_t token, void *ctx),
        hs_common_virtio_suspend_result_t (*suspend)(hs_common_virtio_spi_t *dev,
                bool suspend),
        void (*deinit)(hs_common_virtio_spi_t *dev));
void hs_common_virtio_spi_backend_get_lifecycle(const hs_common_virtio_spi_backend_t *backend,
        void (**cancel)(hs_common_virtio_spi_t *dev, uint64_t token, void *ctx),
        hs_common_virtio_suspend_result_t (**suspend)(hs_common_virtio_spi_t *dev,
                bool suspend),
        void (**deinit)(hs_common_virtio_spi_t *dev));

#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_VIRTIO_DEVICE_SPI_H__
