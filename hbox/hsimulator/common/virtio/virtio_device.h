/***************************************************************
 * Name:      virtio_device.h
 * Purpose:   声明virtio设备基类接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-25
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_VIRTIO_CORE_VIRTIO_DEVICE_H__
#define __HS_COMMON_VIRTIO_CORE_VIRTIO_DEVICE_H__
#include "virtio_types.h"
#include "virtio_util.h"
#include "virtio_guest_mem.h"
#include "virtio_queue.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

typedef struct hs_common_virtio_lock hs_common_virtio_lock_t;

struct hs_common_virtio_lock
{
    void (*lock)(hs_common_virtio_lock_t *lock);
    void (*unlock)(hs_common_virtio_lock_t *lock);
    void *usr;
};

void hs_common_virtio_lock_init(hs_common_virtio_lock_t *lock);
void hs_common_virtio_lock_set_callbacks(hs_common_virtio_lock_t *lock,
        void (*lock_cb)(hs_common_virtio_lock_t *lock),
        void (*unlock_cb)(hs_common_virtio_lock_t *lock), void *usr);
void hs_common_virtio_lock_get_callbacks(const hs_common_virtio_lock_t *lock,
        void (**lock_cb)(hs_common_virtio_lock_t *lock),
        void (**unlock_cb)(hs_common_virtio_lock_t *lock));
void *hs_common_virtio_lock_get_usr(const hs_common_virtio_lock_t *lock);

typedef struct hs_common_virtio_device hs_common_virtio_device_t;

typedef void (*hs_common_virtio_irq_callback_t)(hs_common_virtio_device_t *dev, bool level);

typedef struct hs_common_virtio_shm_region
{
    uint32_t id;
    uint64_t base;
    uint64_t length;
} hs_common_virtio_shm_region_t;

void hs_common_virtio_shm_region_init(hs_common_virtio_shm_region_t *region);
void hs_common_virtio_shm_region_set(hs_common_virtio_shm_region_t *region,
        uint32_t id, uint64_t base, uint64_t length);
void hs_common_virtio_shm_region_get(const hs_common_virtio_shm_region_t *region,
        uint32_t *id, uint64_t *base, uint64_t *length);

typedef enum
{
    HS_COMMON_VIRTIO_SUSPEND_PENDING = 0,
    HS_COMMON_VIRTIO_SUSPEND_READY = 1,
    HS_COMMON_VIRTIO_SUSPEND_FAILED = 2
} hs_common_virtio_suspend_result_t;

typedef struct hs_common_virtio_device_ops
{
    uint8_t device_id;
    uint32_t vendor_id;
    uint32_t supported_versions;
    uint32_t config_size_max;
    uint32_t queue_count_max;
    const uint32_t *queue_max_sizes;
    hs_common_virtio_features_t device_features;
    const hs_common_virtio_shm_region_t *shm_regions;
    uint32_t shm_count;

    hs_common_virtio_error_t (*init)(hs_common_virtio_device_t *dev);
    void (*deinit)(hs_common_virtio_device_t *dev);
    hs_common_virtio_error_t (*get_features)(hs_common_virtio_device_t *dev,
            hs_common_virtio_features_t *out);
    hs_common_virtio_error_t (*validate_features)(hs_common_virtio_device_t *dev,
            const hs_common_virtio_features_t *guest);
    void (*features_commit)(hs_common_virtio_device_t *dev, bool legacy);

    uint32_t (*config_size_get)(hs_common_virtio_device_t *dev);
    bool (*config_read)(hs_common_virtio_device_t *dev, uint32_t offset, uint8_t *buf,
            size_t len, bool legacy_native);
    bool (*config_write)(hs_common_virtio_device_t *dev, uint32_t offset,
            const uint8_t *buf, size_t len, bool legacy_native);

    uint32_t (*queue_size_max_get)(hs_common_virtio_device_t *dev, uint32_t index);
    uint32_t (*queue_role_get)(hs_common_virtio_device_t *dev, uint32_t index);
    bool (*get_shm_region)(hs_common_virtio_device_t *dev,
                           uint32_t shmid, uint64_t *base, uint64_t *length);

    hs_common_virtio_error_t (*queue_notify)(hs_common_virtio_device_t *dev, uint32_t queue_index,
            const hs_common_virtio_notify_data_t *notify);
    hs_common_virtio_error_t (*queue_reset)(hs_common_virtio_device_t *dev, uint32_t queue_index);
    hs_common_virtio_suspend_result_t (*suspend_ready)(hs_common_virtio_device_t *dev, bool suspend);
    void (*reset)(hs_common_virtio_device_t *dev, bool legacy);
    hs_common_virtio_error_t (*loop)(hs_common_virtio_device_t *dev);
} hs_common_virtio_device_ops_t;

void hs_common_virtio_device_ops_init(hs_common_virtio_device_ops_t *ops);
void hs_common_virtio_device_ops_set_identity(hs_common_virtio_device_ops_t *ops,
        uint8_t device_id, uint32_t vendor_id, uint32_t supported_versions);
void hs_common_virtio_device_ops_get_identity(const hs_common_virtio_device_ops_t *ops,
        uint8_t *device_id, uint32_t *vendor_id, uint32_t *supported_versions);
uint8_t hs_common_virtio_device_ops_get_device_id(const hs_common_virtio_device_ops_t *ops);
uint32_t hs_common_virtio_device_ops_get_vendor_id(const hs_common_virtio_device_ops_t *ops);
uint32_t hs_common_virtio_device_ops_get_supported_versions(
        const hs_common_virtio_device_ops_t *ops);
void hs_common_virtio_device_ops_set_capacity(hs_common_virtio_device_ops_t *ops,
        uint32_t config_size_max, uint32_t queue_count_max,
        const uint32_t *queue_max_sizes);
void hs_common_virtio_device_ops_get_capacity(const hs_common_virtio_device_ops_t *ops,
        uint32_t *config_size_max, uint32_t *queue_count_max,
        const uint32_t **queue_max_sizes);
void hs_common_virtio_device_ops_set_features(hs_common_virtio_device_ops_t *ops,
        const hs_common_virtio_features_t *device_features);
void hs_common_virtio_device_ops_get_features(const hs_common_virtio_device_ops_t *ops,
        hs_common_virtio_features_t *device_features);
void hs_common_virtio_device_ops_set_shm(hs_common_virtio_device_ops_t *ops,
        const hs_common_virtio_shm_region_t *regions, uint32_t count,
        bool (*get_shm_region)(hs_common_virtio_device_t *dev, uint32_t shmid,
                uint64_t *base, uint64_t *length));
void hs_common_virtio_device_ops_get_shm(const hs_common_virtio_device_ops_t *ops,
        const hs_common_virtio_shm_region_t **regions, uint32_t *count,
        bool (**get_shm_region)(hs_common_virtio_device_t *dev, uint32_t shmid,
                uint64_t *base, uint64_t *length));
void hs_common_virtio_device_ops_set_lifecycle_callbacks(hs_common_virtio_device_ops_t *ops,
        hs_common_virtio_error_t (*init)(hs_common_virtio_device_t *dev),
        void (*deinit)(hs_common_virtio_device_t *dev),
        void (*reset)(hs_common_virtio_device_t *dev, bool legacy),
        hs_common_virtio_error_t (*loop)(hs_common_virtio_device_t *dev),
        hs_common_virtio_suspend_result_t (*suspend_ready)(hs_common_virtio_device_t *dev,
                bool suspend));
void hs_common_virtio_device_ops_set_feature_callbacks(hs_common_virtio_device_ops_t *ops,
        hs_common_virtio_error_t (*get_features)(hs_common_virtio_device_t *dev,
                hs_common_virtio_features_t *out),
        hs_common_virtio_error_t (*validate_features)(hs_common_virtio_device_t *dev,
                const hs_common_virtio_features_t *guest),
        void (*features_commit)(hs_common_virtio_device_t *dev, bool legacy));
void hs_common_virtio_device_ops_set_config_callbacks(hs_common_virtio_device_ops_t *ops,
        uint32_t (*config_size_get)(hs_common_virtio_device_t *dev),
        bool (*config_read)(hs_common_virtio_device_t *dev, uint32_t offset,
                uint8_t *buf, size_t len, bool legacy_native),
        bool (*config_write)(hs_common_virtio_device_t *dev, uint32_t offset,
                const uint8_t *buf, size_t len, bool legacy_native));
void hs_common_virtio_device_ops_set_queue_callbacks(hs_common_virtio_device_ops_t *ops,
        uint32_t (*queue_size_max_get)(hs_common_virtio_device_t *dev, uint32_t index),
        uint32_t (*queue_role_get)(hs_common_virtio_device_t *dev, uint32_t index),
        hs_common_virtio_error_t (*queue_notify)(hs_common_virtio_device_t *dev,
                uint32_t queue_index, const hs_common_virtio_notify_data_t *notify),
        hs_common_virtio_error_t (*queue_reset)(hs_common_virtio_device_t *dev,
                uint32_t queue_index));

typedef struct hs_common_virtio_device_config
{
    const hs_common_virtio_device_ops_t *ops;
    void *usr;
    hs_common_virtio_guest_mem_t mem;
    hs_common_virtio_lock_t lock;
    hs_common_virtio_irq_callback_t irq;
    void *irq_usr;
    uint32_t transport_version;
} hs_common_virtio_device_config_t;

void hs_common_virtio_device_config_init(hs_common_virtio_device_config_t *cfg);
void hs_common_virtio_device_config_set_ops(hs_common_virtio_device_config_t *cfg,
        const hs_common_virtio_device_ops_t *ops, void *usr);
void hs_common_virtio_device_config_set_io(hs_common_virtio_device_config_t *cfg,
        const hs_common_virtio_guest_mem_t *mem,
        const hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t irq, void *irq_usr);
void hs_common_virtio_device_config_set_transport_version(
        hs_common_virtio_device_config_t *cfg, uint32_t version);
const hs_common_virtio_device_ops_t *hs_common_virtio_device_config_get_ops(
        const hs_common_virtio_device_config_t *cfg);
void *hs_common_virtio_device_config_get_usr(
        const hs_common_virtio_device_config_t *cfg);
void hs_common_virtio_device_config_get_io(const hs_common_virtio_device_config_t *cfg,
        hs_common_virtio_guest_mem_t *mem, hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t *irq, void **irq_usr);
uint32_t hs_common_virtio_device_config_get_transport_version(
        const hs_common_virtio_device_config_t *cfg);

struct hs_common_virtio_device
{
    const hs_common_virtio_device_ops_t *ops;
    void *usr;
    hs_common_virtio_guest_mem_t mem;
    hs_common_virtio_lock_t lock;
    hs_common_virtio_irq_callback_t irq;
    void *irq_usr;

    uint8_t device_id;
    uint32_t vendor_id;
    uint32_t transport_version;
    uint32_t config_size_max;
    uint32_t queue_count_max;
    uint32_t config_generation;
    uint8_t status;
    uint32_t isr;
    hs_common_virtio_features_t host_features;
    hs_common_virtio_features_t guest_features;
    hs_common_virtio_queue_t queues[HS_COMMON_VIRTIO_QUEUE_MAX];

    struct
    {
        uint32_t initialized       : 1;
        uint32_t ops_init_called   : 1;
        uint32_t features_ok       : 1;
        uint32_t resetting         : 1;
        uint32_t suspended         : 1;
        uint32_t suspend_pending   : 1;
        uint32_t resume_pending    : 1;
        uint32_t irq_line          : 1;
        uint32_t irq_dirty         : 1;
        uint32_t legacy            : 1;
        uint32_t transport_bound   : 1;
    } flags;
};

size_t hs_common_virtio_device_get_size(void);
hs_common_virtio_error_t hs_common_virtio_device_init(hs_common_virtio_device_t *dev,
        const hs_common_virtio_device_config_t *cfg);
void hs_common_virtio_device_deinit(hs_common_virtio_device_t *dev);
void hs_common_virtio_device_lock(hs_common_virtio_device_t *dev);
void hs_common_virtio_device_unlock(hs_common_virtio_device_t *dev);

hs_common_virtio_error_t hs_common_virtio_device_features_calc_locked(
        hs_common_virtio_device_t *dev);

uint32_t hs_common_virtio_device_transport_version_get(const hs_common_virtio_device_t *dev);
uint32_t hs_common_virtio_device_transport_version_get_locked(const hs_common_virtio_device_t *dev);
bool hs_common_virtio_device_is_legacy(const hs_common_virtio_device_t *dev);
bool hs_common_virtio_device_is_legacy_locked(const hs_common_virtio_device_t *dev);
bool hs_common_virtio_device_features_ok(const hs_common_virtio_device_t *dev);
bool hs_common_virtio_device_features_ok_locked(const hs_common_virtio_device_t *dev);
bool hs_common_virtio_device_features_negotiated(const hs_common_virtio_device_t *dev);
bool hs_common_virtio_device_features_negotiated_locked(const hs_common_virtio_device_t *dev);
bool hs_common_virtio_device_feature_negotiated(const hs_common_virtio_device_t *dev, uint32_t bit);
bool hs_common_virtio_device_feature_negotiated_locked(
        const hs_common_virtio_device_t *dev, uint32_t bit);
const hs_common_virtio_features_t *hs_common_virtio_device_host_features_get(
        const hs_common_virtio_device_t *dev);
const hs_common_virtio_features_t *hs_common_virtio_device_host_features_get_locked(
        const hs_common_virtio_device_t *dev);
const hs_common_virtio_features_t *hs_common_virtio_device_guest_features_get(
        const hs_common_virtio_device_t *dev);
const hs_common_virtio_features_t *hs_common_virtio_device_guest_features_get_locked(
        const hs_common_virtio_device_t *dev);
uint32_t hs_common_virtio_device_host_features_read(
        const hs_common_virtio_device_t *dev, uint32_t sel);
uint32_t hs_common_virtio_device_host_features_read_locked(
        const hs_common_virtio_device_t *dev, uint32_t sel);
hs_common_virtio_error_t hs_common_virtio_device_host_features_refresh(
        hs_common_virtio_device_t *dev);
hs_common_virtio_error_t hs_common_virtio_device_host_features_refresh_locked(
        hs_common_virtio_device_t *dev);
hs_common_virtio_error_t hs_common_virtio_device_driver_features_write(
        hs_common_virtio_device_t *dev, uint32_t sel, uint32_t value);
hs_common_virtio_error_t hs_common_virtio_device_driver_features_write_locked(
        hs_common_virtio_device_t *dev, uint32_t sel, uint32_t value);

uint8_t hs_common_virtio_device_status_get(hs_common_virtio_device_t *dev);
uint8_t hs_common_virtio_device_status_get_locked(const hs_common_virtio_device_t *dev);
hs_common_virtio_error_t hs_common_virtio_device_status_write(
        hs_common_virtio_device_t *dev, uint8_t value);
hs_common_virtio_error_t hs_common_virtio_device_status_write_locked(
        hs_common_virtio_device_t *dev, uint8_t value);
bool hs_common_virtio_device_can_process_locked(const hs_common_virtio_device_t *dev);
bool hs_common_virtio_device_suspended_locked(const hs_common_virtio_device_t *dev);
bool hs_common_virtio_device_suspend_pending_locked(const hs_common_virtio_device_t *dev);
bool hs_common_virtio_device_resume_pending_locked(const hs_common_virtio_device_t *dev);
bool hs_common_virtio_device_resetting_locked(const hs_common_virtio_device_t *dev);
bool hs_common_virtio_device_config_update_allowed_locked(const hs_common_virtio_device_t *dev);
bool hs_common_virtio_device_suspended(const hs_common_virtio_device_t *dev);
bool hs_common_virtio_device_suspend_pending(const hs_common_virtio_device_t *dev);
bool hs_common_virtio_device_resume_pending(const hs_common_virtio_device_t *dev);
bool hs_common_virtio_device_resetting(const hs_common_virtio_device_t *dev);
bool hs_common_virtio_device_config_update_allowed(const hs_common_virtio_device_t *dev);
hs_common_virtio_error_t hs_common_virtio_device_begin_reset(hs_common_virtio_device_t *dev);
hs_common_virtio_error_t hs_common_virtio_device_begin_reset_locked(hs_common_virtio_device_t *dev);
hs_common_virtio_error_t hs_common_virtio_device_reset(hs_common_virtio_device_t *dev);
hs_common_virtio_error_t hs_common_virtio_device_reset_locked(hs_common_virtio_device_t *dev);
hs_common_virtio_error_t hs_common_virtio_device_needs_reset(hs_common_virtio_device_t *dev);
hs_common_virtio_error_t hs_common_virtio_device_needs_reset_locked(hs_common_virtio_device_t *dev);
void hs_common_virtio_device_queue_error_locked(hs_common_virtio_device_t *dev,
        hs_common_virtio_queue_t *queue);

uint32_t hs_common_virtio_device_config_size_get(const hs_common_virtio_device_t *dev);
uint32_t hs_common_virtio_device_config_size_get_locked(const hs_common_virtio_device_t *dev);
hs_common_virtio_error_t hs_common_virtio_device_config_read(hs_common_virtio_device_t *dev,
        uint32_t offset, uint8_t *buf, size_t len, bool legacy_native);
hs_common_virtio_error_t hs_common_virtio_device_config_read_locked(hs_common_virtio_device_t *dev,
        uint32_t offset, uint8_t *buf, size_t len, bool legacy_native);
hs_common_virtio_error_t hs_common_virtio_device_config_write(hs_common_virtio_device_t *dev,
        uint32_t offset, const uint8_t *buf, size_t len, bool legacy_native);
hs_common_virtio_error_t hs_common_virtio_device_config_write_locked(hs_common_virtio_device_t *dev,
        uint32_t offset, const uint8_t *buf, size_t len, bool legacy_native);
uint32_t hs_common_virtio_device_config_generation_get(const hs_common_virtio_device_t *dev);
uint32_t hs_common_virtio_device_config_generation_get_locked(const hs_common_virtio_device_t *dev);
hs_common_virtio_error_t hs_common_virtio_device_config_generation_bump_locked(
        hs_common_virtio_device_t *dev);
hs_common_virtio_error_t hs_common_virtio_device_config_generation_bump(
        hs_common_virtio_device_t *dev);
hs_common_virtio_error_t hs_common_virtio_device_config_changed_locked(
        hs_common_virtio_device_t *dev, bool notify);
hs_common_virtio_error_t hs_common_virtio_device_config_changed_ex(
        hs_common_virtio_device_t *dev, bool notify);
hs_common_virtio_error_t hs_common_virtio_device_config_changed(
        hs_common_virtio_device_t *dev);

uint32_t hs_common_virtio_device_interrupt_status_get(hs_common_virtio_device_t *dev);
uint32_t hs_common_virtio_device_interrupt_status_get_locked(
        const hs_common_virtio_device_t *dev);
void hs_common_virtio_device_interrupt_ack(hs_common_virtio_device_t *dev, uint32_t mask);
void hs_common_virtio_device_interrupt_ack_locked(hs_common_virtio_device_t *dev, uint32_t mask);
void hs_common_virtio_device_interrupt_raise_locked(hs_common_virtio_device_t *dev, uint32_t bits);
void hs_common_virtio_device_irq_flush_prepare_locked(hs_common_virtio_device_t *dev,
        bool *changed, bool *level);
void hs_common_virtio_device_irq_flush(hs_common_virtio_device_t *dev);

void hs_common_virtio_device_queues_refresh(hs_common_virtio_device_t *dev);
void hs_common_virtio_device_queues_refresh_locked(hs_common_virtio_device_t *dev);
void hs_common_virtio_device_queue_refresh(hs_common_virtio_device_t *dev, uint32_t index);
void hs_common_virtio_device_queue_refresh_locked(hs_common_virtio_device_t *dev, uint32_t index);
hs_common_virtio_queue_t *hs_common_virtio_device_queue_get(
        hs_common_virtio_device_t *dev, uint32_t index);
uint32_t hs_common_virtio_device_queue_size_max_locked(
        hs_common_virtio_device_t *dev, uint32_t index);
uint32_t hs_common_virtio_device_queue_role_locked(
        const hs_common_virtio_device_t *dev, uint32_t index);
void hs_common_virtio_device_queue_notify_locked(
        hs_common_virtio_device_t *dev, uint32_t raw);

hs_common_virtio_error_t hs_common_virtio_device_loop(hs_common_virtio_device_t *dev);
hs_common_virtio_error_t hs_common_virtio_device_loop_locked(hs_common_virtio_device_t *dev);

static inline void hs_common_virtio_device_unlock_and_flush(hs_common_virtio_device_t *dev)
{
    bool changed = false;
    bool level = false;
    hs_common_virtio_device_irq_flush_prepare_locked(dev, &changed, &level);
    hs_common_virtio_device_unlock(dev);
    if(changed && dev != NULL && dev->irq != NULL)
    {
        dev->irq(dev, level);
    }
}

#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_VIRTIO_CORE_VIRTIO_DEVICE_H__
