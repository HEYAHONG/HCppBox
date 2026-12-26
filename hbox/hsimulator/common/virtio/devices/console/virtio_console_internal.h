/***************************************************************
 * Name:      virtio_console_internal.h
 * Purpose:   声明virtio-console内部辅助
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_VIRTIO_DEVICE_CONSOLE_INTERNAL_H__
#define __HS_COMMON_VIRTIO_DEVICE_CONSOLE_INTERNAL_H__
#include "virtio_console.h"

hs_common_virtio_error_t virtio_console_get_features_cb(void *usr,
        const hs_common_virtio_device_t *base, hs_common_virtio_features_t *out);
hs_common_virtio_error_t virtio_console_validate_features_cb(void *usr,
        const hs_common_virtio_device_t *base, const hs_common_virtio_features_t *guest);
uint32_t virtio_console_config_size_cb(void *usr, const hs_common_virtio_device_t *base);
bool virtio_console_config_read_cb(void *usr, uint32_t offset, uint8_t *buf, size_t len,
        bool legacy_native);
bool virtio_console_config_write_cb(void *usr, uint32_t offset, const uint8_t *buf,
        size_t len, bool legacy_native);
bool virtio_console_neg_locked(const hs_common_virtio_console_t *dev, uint32_t bit);
bool virtio_console_host_has_cb(const hs_common_virtio_console_t *dev, uint32_t bit);
uint32_t virtio_console_queue_role_locked(const hs_common_virtio_console_t *dev,
        uint32_t index, uint32_t *port_out, bool *ctrl_out);
uint32_t virtio_console_queue_size_locked(const hs_common_virtio_console_t *dev,
        uint32_t index);
uint32_t virtio_console_queue_size_max_get_cb(void *usr,
        const hs_common_virtio_device_t *base, uint32_t index);
uint32_t virtio_console_queue_role_get_cb(void *usr,
        const hs_common_virtio_device_t *base, uint32_t index);
bool virtio_console_event_can_push_locked(hs_common_virtio_console_t *dev,
        uint16_t id, uint16_t event);
bool virtio_console_event_push_locked(hs_common_virtio_console_t *dev,
        uint16_t id, uint16_t event, uint16_t value, uint16_t cols, uint16_t rows,
        const uint8_t *name, uint8_t name_len, bool merge);
bool virtio_console_event_pop_locked(hs_common_virtio_console_t *dev,
        hs_common_virtio_console_event_t *out);
bool virtio_console_port_usable_locked(const hs_common_virtio_console_t *dev,
        uint32_t port);
void virtio_console_pending_control_enqueue_locked(hs_common_virtio_console_t *dev);
hs_common_virtio_error_t virtio_console_send_ctrl_event_locked(
        hs_common_virtio_console_t *dev, hs_common_virtio_queue_t *q);
hs_common_virtio_error_t virtio_console_ctrl_tx_process_locked(
        hs_common_virtio_console_t *dev, hs_common_virtio_queue_t *q);
hs_common_virtio_error_t virtio_console_rx_process_locked(hs_common_virtio_console_t *dev);
hs_common_virtio_error_t virtio_console_port_tx_kick_locked(hs_common_virtio_console_t *dev,
        uint32_t port);
hs_common_virtio_error_t virtio_console_port_prefetch_rx_locked(
        hs_common_virtio_console_t *dev, uint32_t port);
hs_common_virtio_error_t virtio_console_ctrl_prefetch_rx_locked(
        hs_common_virtio_console_t *dev);
void virtio_console_port_stop_data_locked(hs_common_virtio_console_t *dev, uint32_t port,
        bool complete);
hs_common_virtio_error_t virtio_console_pending_events_apply_locked(
        hs_common_virtio_console_t *dev);
void virtio_console_reset_state_locked(hs_common_virtio_console_t *dev,
        bool full_reset);
hs_common_virtio_error_t virtio_console_queue_notify_cb(void *usr, uint32_t queue_index,
        const hs_common_virtio_notify_data_t *notify);
hs_common_virtio_error_t virtio_console_queue_reset_cb(void *usr, uint32_t queue_index);
hs_common_virtio_suspend_result_t virtio_console_suspend_ready_cb(void *usr,
        const hs_common_virtio_device_t *base, bool suspend);
void virtio_console_reset_cb(void *usr, const hs_common_virtio_device_t *base, bool legacy);
hs_common_virtio_error_t virtio_console_loop_cb(void *usr,
        const hs_common_virtio_device_t *base);
hs_common_virtio_error_t virtio_console_ops_init_cb(void *usr);
void virtio_console_ops_deinit_cb(void *usr);

#endif // __HS_COMMON_VIRTIO_DEVICE_CONSOLE_INTERNAL_H__
