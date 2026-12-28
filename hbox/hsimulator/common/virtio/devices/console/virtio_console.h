/***************************************************************
 * Name:      virtio_console.h
 * Purpose:   声明virtio-console设备接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_VIRTIO_DEVICE_CONSOLE_H__
#define __HS_COMMON_VIRTIO_DEVICE_CONSOLE_H__
#include "../../virtio.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#ifndef HS_COMMON_VIRTIO_CONSOLE_MAX_PORTS
#define HS_COMMON_VIRTIO_CONSOLE_MAX_PORTS 16u
#endif
#ifndef HS_COMMON_VIRTIO_CONSOLE_DATA_QUEUE_SIZE
#define HS_COMMON_VIRTIO_CONSOLE_DATA_QUEUE_SIZE 4u
#endif
#ifndef HS_COMMON_VIRTIO_CONSOLE_CTRL_QUEUE_SIZE
#define HS_COMMON_VIRTIO_CONSOLE_CTRL_QUEUE_SIZE 4u
#endif
#ifndef HS_COMMON_VIRTIO_CONSOLE_MAX_NAME
#define HS_COMMON_VIRTIO_CONSOLE_MAX_NAME 64u
#endif
#ifndef HS_COMMON_VIRTIO_CONSOLE_TX_CHUNK
#define HS_COMMON_VIRTIO_CONSOLE_TX_CHUNK 256u
#endif
#ifndef HS_COMMON_VIRTIO_CONSOLE_CTRL_QUEUE_LEN
#define HS_COMMON_VIRTIO_CONSOLE_CTRL_QUEUE_LEN (2u * HS_COMMON_VIRTIO_CONSOLE_MAX_PORTS + 8u)
#endif
#define HS_COMMON_VIRTIO_CONSOLE_MAX_QUEUES (2u + 2u * HS_COMMON_VIRTIO_CONSOLE_MAX_PORTS)

#define HS_COMMON_VIRTIO_CONSOLE_ROLE_RX 1u
#define HS_COMMON_VIRTIO_CONSOLE_ROLE_TX 2u
#define HS_COMMON_VIRTIO_CONSOLE_ROLE_CTRL_RX 3u
#define HS_COMMON_VIRTIO_CONSOLE_ROLE_CTRL_TX 4u

#define HS_COMMON_VIRTIO_CONSOLE_F_SIZE 0u
#define HS_COMMON_VIRTIO_CONSOLE_F_MULTIPORT 1u
#define HS_COMMON_VIRTIO_CONSOLE_F_EMERG_WRITE 2u

#define HS_COMMON_VIRTIO_CONSOLE_DEVICE_READY 0u
#define HS_COMMON_VIRTIO_CONSOLE_DEVICE_ADD 1u
#define HS_COMMON_VIRTIO_CONSOLE_DEVICE_REMOVE 2u
#define HS_COMMON_VIRTIO_CONSOLE_PORT_READY 3u
#define HS_COMMON_VIRTIO_CONSOLE_CONSOLE_PORT 4u
#define HS_COMMON_VIRTIO_CONSOLE_RESIZE 5u
#define HS_COMMON_VIRTIO_CONSOLE_PORT_OPEN 6u
#define HS_COMMON_VIRTIO_CONSOLE_PORT_NAME 7u

typedef struct hs_common_virtio_console_t hs_common_virtio_console_t;

typedef struct hs_common_virtio_console_port_cfg
{
    uint16_t cols, rows;
    const char *name;
    uint8_t name_len;
    uint32_t is_console : 1;
    uint32_t exists : 1;
    uint32_t host_open : 1;
    uint32_t reserved : 29;
} hs_common_virtio_console_port_cfg_t;

typedef struct hs_common_virtio_console_params
{
    uint16_t features;
    uint16_t cols, rows;
    uint32_t max_nr_ports;
    uint32_t cols_rows_valid : 1;
    uint32_t reserved : 31;
    const hs_common_virtio_console_port_cfg_t *ports;
} hs_common_virtio_console_params_t;

typedef struct hs_common_virtio_console_backend
{
    void *usr;
    hs_common_virtio_console_params_t params;
    void (*emerg_write)(hs_common_virtio_console_t *dev, uint8_t ch);
    size_t (*port_tx)(hs_common_virtio_console_t *dev, uint32_t port_id, const uint8_t *data, size_t len,
            uint64_t token, void *ctx);
    void (*port_tx_cancel)(hs_common_virtio_console_t *dev, uint64_t token, void *ctx);
    int (*rx_poll)(hs_common_virtio_console_t *dev, uint32_t port_id, const uint8_t **data, size_t *len);
    void (*rx_consume)(hs_common_virtio_console_t *dev, uint32_t port_id, size_t consumed);
    void (*port_open)(hs_common_virtio_console_t *dev, uint32_t port_id, bool open);
    void (*port_ready)(hs_common_virtio_console_t *dev, uint32_t port_id);
    void (*port_removed)(hs_common_virtio_console_t *dev, uint32_t port_id);
    void (*queue_reset)(hs_common_virtio_console_t *dev, uint16_t queue_index);
    void (*reset)(hs_common_virtio_console_t *dev);
    void (*stop)(hs_common_virtio_console_t *dev);
} hs_common_virtio_console_backend_t;

#define VIRTIO_CONSOLE_TX_SLOT_IDLE 0u
#define VIRTIO_CONSOLE_TX_SLOT_HELD 1u
#define VIRTIO_CONSOLE_TX_SLOT_BLOCKED 2u

typedef struct hs_common_virtio_console_tx_slot
{
    hs_common_virtio_chain_t chain;
    uint64_t token;
    uint32_t generation;
    uint32_t state;
    uint32_t offset;
} hs_common_virtio_console_tx_slot_t;

typedef struct hs_common_virtio_console_port
{
    uint32_t exists : 1;
    uint32_t added : 1;
    uint32_t add_pending : 1;
    uint32_t remove_pending : 1;
    uint32_t guest_ready : 1;
    uint32_t is_console : 1;
    uint32_t guest_open : 1;
    uint32_t host_open : 1;
    uint32_t name_sent : 1;
    uint32_t console_sent : 1;
    uint32_t open_sent : 1;
    uint32_t initial_exists : 1;
    uint32_t initial_is_console : 1;
    uint32_t tx_blocked : 1;
    uint32_t tx_writable : 1;
    uint32_t rx_pending : 1;
    uint32_t pend_input : 1;
    uint32_t pend_writable : 1;
    uint32_t pend_add : 1;
    uint32_t pend_remove : 1;
    uint32_t pend_open : 1;
    uint32_t pend_resize : 1;
    uint32_t pend_add_is_console : 1;
    uint32_t pend_open_value : 1;
    uint32_t reserved_bits : 8;
    uint8_t name[HS_COMMON_VIRTIO_CONSOLE_MAX_NAME];
    uint8_t name_len;
    uint8_t initial_name[HS_COMMON_VIRTIO_CONSOLE_MAX_NAME];
    uint8_t initial_name_len;
    uint8_t pend_add_name[HS_COMMON_VIRTIO_CONSOLE_MAX_NAME];
    uint8_t pend_add_name_len;
    uint16_t cols, rows;
    uint16_t pend_resize_cols, pend_resize_rows;
    hs_common_virtio_chain_t rx_pool[HS_COMMON_VIRTIO_CONSOLE_DATA_QUEUE_SIZE];
    uint32_t rx_head, rx_count;
    hs_common_virtio_console_tx_slot_t tx_slots[HS_COMMON_VIRTIO_CONSOLE_DATA_QUEUE_SIZE];
    uint32_t tx_head, tx_tail, tx_count;
    uint8_t tx_chunk[HS_COMMON_VIRTIO_CONSOLE_TX_CHUNK];
    uint32_t tx_chunk_len, tx_chunk_pos;
} hs_common_virtio_console_port_t;

typedef struct hs_common_virtio_console_event
{
    uint16_t id;
    uint16_t event;
    uint16_t value;
    uint16_t cols, rows;
    uint8_t name_len;
    uint8_t name[HS_COMMON_VIRTIO_CONSOLE_MAX_NAME];
} hs_common_virtio_console_event_t;

struct hs_common_virtio_console_t
{
    hs_common_virtio_device_t base;
    hs_common_virtio_mmio_t mmio;
    hs_common_virtio_device_ops_t ops;
    const hs_common_virtio_console_backend_t *backend;
    hs_common_virtio_console_backend_t backend_copy;
    hs_common_virtio_console_params_t params;
    uint16_t cols, rows;
    uint32_t max_nr_ports;
    uint32_t features_requested;
    hs_common_virtio_console_port_t ports[HS_COMMON_VIRTIO_CONSOLE_MAX_PORTS];
    hs_common_virtio_chain_t ctrl_rx_pool[HS_COMMON_VIRTIO_CONSOLE_CTRL_QUEUE_SIZE];
    uint32_t ctrl_rx_count;
    hs_common_virtio_console_event_t events[HS_COMMON_VIRTIO_CONSOLE_CTRL_QUEUE_LEN];
    uint32_t events_head, events_count;
    uint64_t next_token;
    uint32_t next_generation;
    uint32_t driver_device_ready : 1;
    uint32_t drain_for_suspend : 1;
    uint32_t backend_failed : 1;
    uint32_t suspend_failed : 1;
    uint32_t reserved_runtime_flags : 28;
};

typedef struct hs_common_virtio_console_runtime
{
    hs_common_virtio_guest_mem_t mem;
    hs_common_virtio_lock_t lock;
    hs_common_virtio_irq_callback_t irq;
    void *irq_usr;
    uint32_t transport_version;
} hs_common_virtio_console_runtime_t;


void hs_common_virtio_console_port_cfg_init(hs_common_virtio_console_port_cfg_t *cfg);
void hs_common_virtio_console_port_cfg_set_size(hs_common_virtio_console_port_cfg_t *cfg,
        uint16_t cols, uint16_t rows);
void hs_common_virtio_console_port_cfg_get_size(const hs_common_virtio_console_port_cfg_t *cfg,
        uint16_t *cols, uint16_t *rows);
void hs_common_virtio_console_port_cfg_set_name(hs_common_virtio_console_port_cfg_t *cfg,
        const char *name, uint8_t name_len);
void hs_common_virtio_console_port_cfg_get_name(const hs_common_virtio_console_port_cfg_t *cfg,
        const char **name, uint8_t *name_len);
void hs_common_virtio_console_port_cfg_set_flags(hs_common_virtio_console_port_cfg_t *cfg,
        bool is_console, bool exists, bool host_open);
void hs_common_virtio_console_port_cfg_get_flags(const hs_common_virtio_console_port_cfg_t *cfg,
        bool *is_console, bool *exists, bool *host_open);

void hs_common_virtio_console_params_init(hs_common_virtio_console_params_t *params);
void hs_common_virtio_console_params_set_features(hs_common_virtio_console_params_t *params,
        uint16_t features);
void hs_common_virtio_console_params_get_features(const hs_common_virtio_console_params_t *params,
        uint16_t *features);
void hs_common_virtio_console_params_set_size(hs_common_virtio_console_params_t *params,
        uint16_t cols, uint16_t rows);
void hs_common_virtio_console_params_get_size(const hs_common_virtio_console_params_t *params,
        uint16_t *cols, uint16_t *rows, bool *cols_rows_valid);
void hs_common_virtio_console_params_set_ports(hs_common_virtio_console_params_t *params,
        const hs_common_virtio_console_port_cfg_t *ports, uint32_t max_nr_ports);
void hs_common_virtio_console_params_get_ports(const hs_common_virtio_console_params_t *params,
        const hs_common_virtio_console_port_cfg_t **ports, uint32_t *max_nr_ports);

void hs_common_virtio_console_backend_init(hs_common_virtio_console_backend_t *backend);
void hs_common_virtio_console_backend_set_usr(hs_common_virtio_console_backend_t *backend,
        void *usr);
void *hs_common_virtio_console_backend_get_usr(const hs_common_virtio_console_backend_t *backend);
void hs_common_virtio_console_backend_set_params(hs_common_virtio_console_backend_t *backend,
        const hs_common_virtio_console_params_t *params);
void hs_common_virtio_console_backend_get_params(const hs_common_virtio_console_backend_t *backend,
        hs_common_virtio_console_params_t *params);
void hs_common_virtio_console_backend_set_event_callbacks(
        hs_common_virtio_console_backend_t *backend,
        void (*emerg_write)(hs_common_virtio_console_t *dev, uint8_t ch),
        void (*port_open)(hs_common_virtio_console_t *dev, uint32_t port_id, bool open),
        void (*port_ready)(hs_common_virtio_console_t *dev, uint32_t port_id),
        void (*port_removed)(hs_common_virtio_console_t *dev, uint32_t port_id));
void hs_common_virtio_console_backend_get_event_callbacks(
        const hs_common_virtio_console_backend_t *backend,
        void (**emerg_write)(hs_common_virtio_console_t *dev, uint8_t ch),
        void (**port_open)(hs_common_virtio_console_t *dev, uint32_t port_id, bool open),
        void (**port_ready)(hs_common_virtio_console_t *dev, uint32_t port_id),
        void (**port_removed)(hs_common_virtio_console_t *dev, uint32_t port_id));
void hs_common_virtio_console_backend_set_tx_callbacks(
        hs_common_virtio_console_backend_t *backend,
        size_t (*port_tx)(hs_common_virtio_console_t *dev, uint32_t port_id,
                const uint8_t *data, size_t len, uint64_t token, void *ctx),
        void (*port_tx_cancel)(hs_common_virtio_console_t *dev, uint64_t token, void *ctx));
void hs_common_virtio_console_backend_get_tx_callbacks(
        const hs_common_virtio_console_backend_t *backend,
        size_t (**port_tx)(hs_common_virtio_console_t *dev, uint32_t port_id,
                const uint8_t *data, size_t len, uint64_t token, void *ctx),
        void (**port_tx_cancel)(hs_common_virtio_console_t *dev, uint64_t token, void *ctx));
void hs_common_virtio_console_backend_set_rx_callbacks(
        hs_common_virtio_console_backend_t *backend,
        int (*rx_poll)(hs_common_virtio_console_t *dev, uint32_t port_id,
                const uint8_t **data, size_t *len),
        void (*rx_consume)(hs_common_virtio_console_t *dev, uint32_t port_id,
                size_t consumed));
void hs_common_virtio_console_backend_get_rx_callbacks(
        const hs_common_virtio_console_backend_t *backend,
        int (**rx_poll)(hs_common_virtio_console_t *dev, uint32_t port_id,
                const uint8_t **data, size_t *len),
        void (**rx_consume)(hs_common_virtio_console_t *dev, uint32_t port_id,
                size_t consumed));
void hs_common_virtio_console_backend_set_lifecycle_callbacks(
        hs_common_virtio_console_backend_t *backend,
        void (*queue_reset)(hs_common_virtio_console_t *dev, uint16_t queue_index),
        void (*reset)(hs_common_virtio_console_t *dev),
        void (*stop)(hs_common_virtio_console_t *dev));
void hs_common_virtio_console_backend_get_lifecycle_callbacks(
        const hs_common_virtio_console_backend_t *backend,
        void (**queue_reset)(hs_common_virtio_console_t *dev, uint16_t queue_index),
        void (**reset)(hs_common_virtio_console_t *dev),
        void (**stop)(hs_common_virtio_console_t *dev));

void hs_common_virtio_console_runtime_init(hs_common_virtio_console_runtime_t *runtime);
void hs_common_virtio_console_runtime_set_io(hs_common_virtio_console_runtime_t *runtime,
        const hs_common_virtio_guest_mem_t *mem, const hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t irq, void *irq_usr);
void hs_common_virtio_console_runtime_set_transport_version(
        hs_common_virtio_console_runtime_t *runtime, uint32_t version);
void hs_common_virtio_console_runtime_get_io(const hs_common_virtio_console_runtime_t *runtime,
        hs_common_virtio_guest_mem_t *mem, hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t *irq, void **irq_usr);
uint32_t hs_common_virtio_console_runtime_get_transport_version(
        const hs_common_virtio_console_runtime_t *runtime);

size_t hs_common_virtio_console_get_size(void);
hs_common_virtio_error_t hs_common_virtio_console_init(hs_common_virtio_console_t *dev,
        const hs_common_virtio_console_backend_t *backend,
        const hs_common_virtio_console_runtime_t *runtime);
void hs_common_virtio_console_deinit(hs_common_virtio_console_t *dev);
hs_common_virtio_error_t hs_common_virtio_console_loop(hs_common_virtio_console_t *dev);

bool hs_common_virtio_console_input_event(hs_common_virtio_console_t *dev, uint32_t port);
bool hs_common_virtio_console_port_writable(hs_common_virtio_console_t *dev, uint32_t port);
bool hs_common_virtio_console_port_open_event(hs_common_virtio_console_t *dev,
        uint32_t port, bool open);
bool hs_common_virtio_console_port_add_event(hs_common_virtio_console_t *dev,
        uint32_t id, bool is_console, const char *name, uint8_t name_len);
bool hs_common_virtio_console_port_remove_event(hs_common_virtio_console_t *dev,
        uint32_t id);
bool hs_common_virtio_console_resize_event(hs_common_virtio_console_t *dev,
        uint32_t id, uint16_t cols, uint16_t rows);

#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_VIRTIO_DEVICE_CONSOLE_H__
