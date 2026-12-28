/***************************************************************
 * Name:      virtio_input.h
 * Purpose:   声明virtio-input设备接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_VIRTIO_DEVICE_INPUT_H__
#define __HS_COMMON_VIRTIO_DEVICE_INPUT_H__
#include "../../virtio.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#ifndef HS_COMMON_VIRTIO_INPUT_MAX_CFG_ENTRIES
#define HS_COMMON_VIRTIO_INPUT_MAX_CFG_ENTRIES 32u
#endif
#ifndef HS_COMMON_VIRTIO_INPUT_MAX_SEQUENCE
#define HS_COMMON_VIRTIO_INPUT_MAX_SEQUENCE 32u
#endif
#ifndef HS_COMMON_VIRTIO_INPUT_EVENT_QUEUE_SIZE
#define HS_COMMON_VIRTIO_INPUT_EVENT_QUEUE_SIZE 16u
#endif
#ifndef HS_COMMON_VIRTIO_INPUT_STATUS_QUEUE_SIZE
#define HS_COMMON_VIRTIO_INPUT_STATUS_QUEUE_SIZE 16u
#endif

#define HS_COMMON_VIRTIO_INPUT_ROLE_EVENT 1u
#define HS_COMMON_VIRTIO_INPUT_ROLE_STATUS 2u

#define HS_COMMON_VIRTIO_INPUT_CFG_UNSET 0x00u
#define HS_COMMON_VIRTIO_INPUT_CFG_ID_NAME 0x01u
#define HS_COMMON_VIRTIO_INPUT_CFG_ID_SERIAL 0x02u
#define HS_COMMON_VIRTIO_INPUT_CFG_ID_DEVIDS 0x03u
#define HS_COMMON_VIRTIO_INPUT_CFG_PROP_BITS 0x10u
#define HS_COMMON_VIRTIO_INPUT_CFG_EV_BITS 0x11u
#define HS_COMMON_VIRTIO_INPUT_CFG_ABS_INFO 0x12u

#define HS_COMMON_VIRTIO_INPUT_EV_SYN 0x00u
#define HS_COMMON_VIRTIO_INPUT_SYN_REPORT 0x00u
#define HS_COMMON_VIRTIO_INPUT_EVENT_SIZE 8u
#define HS_COMMON_VIRTIO_INPUT_CONFIG_SIZE 136u

typedef struct hs_common_virtio_input_event
{
    uint16_t type;
    uint16_t code;
    uint32_t value;
} hs_common_virtio_input_event_t;

typedef struct hs_common_virtio_input_cfg_entry
{
    uint8_t select;
    uint8_t subsel;
    uint8_t size;
    uint8_t data[128];
} hs_common_virtio_input_cfg_entry_t;

typedef struct hs_common_virtio_input_t hs_common_virtio_input_t;

typedef struct hs_common_virtio_input_params
{
    const hs_common_virtio_input_cfg_entry_t *entries;
    uint32_t entry_count;
} hs_common_virtio_input_params_t;

typedef struct hs_common_virtio_input_backend
{
    void *usr;
    hs_common_virtio_input_params_t params;
    void (*status)(hs_common_virtio_input_t *dev, const hs_common_virtio_input_event_t *ev);
    void (*active)(hs_common_virtio_input_t *dev, bool active);
    void (*events_dropped)(hs_common_virtio_input_t *dev, uint32_t count);
    void (*queue_reset)(hs_common_virtio_input_t *dev, uint16_t queue_index);
    void (*stop)(hs_common_virtio_input_t *dev);
    void (*reset)(hs_common_virtio_input_t *dev);
} hs_common_virtio_input_backend_t;

struct hs_common_virtio_input_t
{
    hs_common_virtio_device_t base;
    hs_common_virtio_mmio_t mmio;
    hs_common_virtio_device_ops_t ops;
    const hs_common_virtio_input_backend_t *backend;
    hs_common_virtio_input_backend_t backend_copy;
    hs_common_virtio_input_params_t params;
    hs_common_virtio_input_cfg_entry_t cfg_entries[HS_COMMON_VIRTIO_INPUT_MAX_CFG_ENTRIES];
    uint32_t cfg_entry_count;
    uint8_t cfg_select;
    uint8_t cfg_subsel;

    uint16_t seq_type[HS_COMMON_VIRTIO_INPUT_MAX_SEQUENCE];
    uint16_t seq_code[HS_COMMON_VIRTIO_INPUT_MAX_SEQUENCE];
    uint32_t seq_value[HS_COMMON_VIRTIO_INPUT_MAX_SEQUENCE];
    uint8_t seq_close[HS_COMMON_VIRTIO_INPUT_MAX_SEQUENCE];
    uint32_t seq_count;
    uint32_t seq_open_count;
    uint32_t dropped_count;

    hs_common_virtio_chain_t evt_pool[HS_COMMON_VIRTIO_INPUT_EVENT_QUEUE_SIZE];
    uint32_t evt_count;

    uint32_t active_cached : 1;
    uint32_t drain_for_suspend : 1;
    uint32_t suspend_failed : 1;
    uint32_t reserved_flags : 29;
};

typedef struct hs_common_virtio_input_runtime
{
    hs_common_virtio_guest_mem_t mem;
    hs_common_virtio_lock_t lock;
    hs_common_virtio_irq_callback_t irq;
    void *irq_usr;
    uint32_t transport_version;
} hs_common_virtio_input_runtime_t;


void hs_common_virtio_input_event_init(hs_common_virtio_input_event_t *ev);
void hs_common_virtio_input_event_set_type_code(hs_common_virtio_input_event_t *ev,
        uint16_t type, uint16_t code);
void hs_common_virtio_input_event_get_type_code(const hs_common_virtio_input_event_t *ev,
        uint16_t *type, uint16_t *code);
void hs_common_virtio_input_event_set_value(hs_common_virtio_input_event_t *ev,
        uint32_t value);
uint32_t hs_common_virtio_input_event_get_value(const hs_common_virtio_input_event_t *ev);

void hs_common_virtio_input_cfg_entry_init(hs_common_virtio_input_cfg_entry_t *entry);
void hs_common_virtio_input_cfg_entry_set_key(hs_common_virtio_input_cfg_entry_t *entry,
        uint8_t select, uint8_t subsel);
void hs_common_virtio_input_cfg_entry_get_key(const hs_common_virtio_input_cfg_entry_t *entry,
        uint8_t *select, uint8_t *subsel);
void hs_common_virtio_input_cfg_entry_set_data(hs_common_virtio_input_cfg_entry_t *entry,
        const uint8_t *data, uint8_t size);
void hs_common_virtio_input_cfg_entry_get_data(const hs_common_virtio_input_cfg_entry_t *entry,
        uint8_t data[128], uint8_t *size);

void hs_common_virtio_input_params_init(hs_common_virtio_input_params_t *params);
void hs_common_virtio_input_params_set_entries(hs_common_virtio_input_params_t *params,
        const hs_common_virtio_input_cfg_entry_t *entries, uint32_t entry_count);
void hs_common_virtio_input_params_get_entries(const hs_common_virtio_input_params_t *params,
        const hs_common_virtio_input_cfg_entry_t **entries, uint32_t *entry_count);

void hs_common_virtio_input_backend_init(hs_common_virtio_input_backend_t *backend);
void hs_common_virtio_input_backend_set_usr(hs_common_virtio_input_backend_t *backend,
        void *usr);
void *hs_common_virtio_input_backend_get_usr(const hs_common_virtio_input_backend_t *backend);
void hs_common_virtio_input_backend_set_params(hs_common_virtio_input_backend_t *backend,
        const hs_common_virtio_input_params_t *params);
void hs_common_virtio_input_backend_get_params(const hs_common_virtio_input_backend_t *backend,
        hs_common_virtio_input_params_t *params);
void hs_common_virtio_input_backend_set_event_callbacks(
        hs_common_virtio_input_backend_t *backend,
        void (*status)(hs_common_virtio_input_t *dev,
                const hs_common_virtio_input_event_t *ev),
        void (*events_dropped)(hs_common_virtio_input_t *dev, uint32_t count));
void hs_common_virtio_input_backend_get_event_callbacks(
        const hs_common_virtio_input_backend_t *backend,
        void (**status)(hs_common_virtio_input_t *dev,
                const hs_common_virtio_input_event_t *ev),
        void (**events_dropped)(hs_common_virtio_input_t *dev, uint32_t count));
void hs_common_virtio_input_backend_set_active_callback(
        hs_common_virtio_input_backend_t *backend,
        void (*active)(hs_common_virtio_input_t *dev, bool active));
void hs_common_virtio_input_backend_get_active_callback(
        const hs_common_virtio_input_backend_t *backend,
        void (**active)(hs_common_virtio_input_t *dev, bool active));
void hs_common_virtio_input_backend_set_lifecycle_callbacks(
        hs_common_virtio_input_backend_t *backend,
        void (*queue_reset)(hs_common_virtio_input_t *dev, uint16_t queue_index),
        void (*reset)(hs_common_virtio_input_t *dev),
        void (*stop)(hs_common_virtio_input_t *dev));
void hs_common_virtio_input_backend_get_lifecycle_callbacks(
        const hs_common_virtio_input_backend_t *backend,
        void (**queue_reset)(hs_common_virtio_input_t *dev, uint16_t queue_index),
        void (**reset)(hs_common_virtio_input_t *dev),
        void (**stop)(hs_common_virtio_input_t *dev));

void hs_common_virtio_input_runtime_init(hs_common_virtio_input_runtime_t *runtime);
void hs_common_virtio_input_runtime_set_io(hs_common_virtio_input_runtime_t *runtime,
        const hs_common_virtio_guest_mem_t *mem, const hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t irq, void *irq_usr);
void hs_common_virtio_input_runtime_set_transport_version(
        hs_common_virtio_input_runtime_t *runtime, uint32_t version);
void hs_common_virtio_input_runtime_get_io(const hs_common_virtio_input_runtime_t *runtime,
        hs_common_virtio_guest_mem_t *mem, hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t *irq, void **irq_usr);
uint32_t hs_common_virtio_input_runtime_get_transport_version(
        const hs_common_virtio_input_runtime_t *runtime);

size_t hs_common_virtio_input_get_size(void);
hs_common_virtio_error_t hs_common_virtio_input_init(hs_common_virtio_input_t *dev,
        const hs_common_virtio_input_backend_t *backend,
        const hs_common_virtio_input_runtime_t *runtime);
void hs_common_virtio_input_deinit(hs_common_virtio_input_t *dev);
hs_common_virtio_error_t hs_common_virtio_input_loop(hs_common_virtio_input_t *dev);

bool hs_common_virtio_input_event_push(hs_common_virtio_input_t *dev,
        uint16_t type, uint16_t code, uint32_t value);
bool hs_common_virtio_input_event_sequence_push(hs_common_virtio_input_t *dev,
        const hs_common_virtio_input_event_t *evs, size_t count);

#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_VIRTIO_DEVICE_INPUT_H__
