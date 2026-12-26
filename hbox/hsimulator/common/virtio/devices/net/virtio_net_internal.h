/***************************************************************
 * Name:      virtio_net_internal.h
 * Purpose:   声明virtio-net内部辅助
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_VIRTIO_DEVICE_NET_INTERNAL_H__
#define __HS_COMMON_VIRTIO_DEVICE_NET_INTERNAL_H__
#include "virtio_net.h"

hs_common_virtio_error_t virtio_net_get_features_cb(void *usr,
        const hs_common_virtio_device_t *base, hs_common_virtio_features_t *out);
hs_common_virtio_error_t virtio_net_validate_features_cb(void *usr,
        const hs_common_virtio_device_t *base, const hs_common_virtio_features_t *guest);
void virtio_net_features_commit_cb(void *usr, hs_common_virtio_device_t *base, bool legacy);
uint32_t virtio_net_config_size_cb(void *usr, const hs_common_virtio_device_t *base);
bool virtio_net_config_read_cb(void *usr, uint32_t offset, uint8_t *buf, size_t len,
        bool legacy_native);
bool virtio_net_config_write_cb(void *usr, uint32_t offset, const uint8_t *buf, size_t len,
        bool legacy_native);
bool virtio_net_neg_locked(const hs_common_virtio_net_t *dev, uint32_t bit);
bool virtio_net_host_has_cb(const hs_common_virtio_net_t *dev, uint32_t bit);
uint32_t virtio_net_hdr_len_locked(const hs_common_virtio_net_t *dev);
uint32_t virtio_net_effective_pairs_locked(const hs_common_virtio_net_t *dev);
uint32_t virtio_net_effective_nq_locked(const hs_common_virtio_net_t *dev);
uint32_t virtio_net_ctrl_index_locked(const hs_common_virtio_net_t *dev);
uint32_t virtio_net_queue_role_locked(const hs_common_virtio_net_t *dev, uint32_t index);
uint32_t virtio_net_queue_size_locked(const hs_common_virtio_net_t *dev, uint32_t index);
uint32_t virtio_net_queue_size_max_get_cb(void *usr,
        const hs_common_virtio_device_t *base, uint32_t index);
uint32_t virtio_net_queue_role_get_cb(void *usr,
        const hs_common_virtio_device_t *base, uint32_t index);
hs_common_virtio_error_t virtio_net_pending_events_apply_locked(hs_common_virtio_net_t *dev);
void virtio_net_update_mac_locked(hs_common_virtio_net_t *dev, const uint8_t mac[6], bool notify_backend);
bool virtio_net_set_mac_locked(hs_common_virtio_net_t *dev, const uint8_t mac[6],
        bool legacy_silent);
hs_common_virtio_error_t virtio_net_ctrl_process_locked(hs_common_virtio_net_t *dev,
        hs_common_virtio_queue_t *q, uint32_t limit);
hs_common_virtio_error_t virtio_net_tx_kick_locked(hs_common_virtio_net_t *dev, uint32_t qidx);
hs_common_virtio_error_t virtio_net_tx_poll_locked(hs_common_virtio_net_t *dev);
hs_common_virtio_error_t virtio_net_rx_process_locked(hs_common_virtio_net_t *dev);
hs_common_virtio_error_t virtio_net_coal_process_locked(hs_common_virtio_net_t *dev);
hs_common_virtio_error_t virtio_net_drain_queue_locked(hs_common_virtio_net_t *dev,
        uint32_t qidx);
hs_common_virtio_error_t virtio_net_tx_reset_queue_locked(hs_common_virtio_net_t *dev, uint32_t qidx);
hs_common_virtio_error_t virtio_net_queue_notify_cb(void *usr, uint32_t queue_index,
        const hs_common_virtio_notify_data_t *notify);
hs_common_virtio_error_t virtio_net_queue_reset_cb(void *usr, uint32_t queue_index);
hs_common_virtio_suspend_result_t virtio_net_suspend_ready_cb(void *usr,
        const hs_common_virtio_device_t *base, bool suspend);
void virtio_net_reset_cb(void *usr, const hs_common_virtio_device_t *base, bool legacy);
hs_common_virtio_error_t virtio_net_loop_cb(void *usr, const hs_common_virtio_device_t *base);
hs_common_virtio_error_t virtio_net_ops_init_cb(void *usr);
void virtio_net_ops_deinit_cb(void *usr);
void virtio_net_apply_config_change_locked(hs_common_virtio_net_t *dev);

#endif // __HS_COMMON_VIRTIO_DEVICE_NET_INTERNAL_H__
