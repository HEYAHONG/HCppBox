/***************************************************************
 * Name:      virtio_vsock_internal.h
 * Purpose:   声明virtio-vsock内部辅助
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_VIRTIO_DEVICE_VSOCK_INTERNAL_H__
#define __HS_COMMON_VIRTIO_DEVICE_VSOCK_INTERNAL_H__
#include "virtio_vsock.h"

bool virtio_vsock_cid_valid(uint64_t cid);
bool virtio_vsock_neg_locked(const hs_common_virtio_vsock_t *dev, uint32_t bit);
bool virtio_vsock_host_has_cb(const hs_common_virtio_vsock_t *dev, uint32_t bit);
bool virtio_vsock_stream_enabled_locked(const hs_common_virtio_vsock_t *dev);
bool virtio_vsock_seqpacket_enabled_locked(const hs_common_virtio_vsock_t *dev);
hs_common_virtio_error_t virtio_vsock_get_features_cb(void *usr,
        const hs_common_virtio_device_t *base, hs_common_virtio_features_t *out);
hs_common_virtio_error_t virtio_vsock_validate_features_cb(void *usr,
        const hs_common_virtio_device_t *base, const hs_common_virtio_features_t *guest);
uint32_t virtio_vsock_config_size_cb(void *usr, const hs_common_virtio_device_t *base);
bool virtio_vsock_config_read_cb(void *usr, uint32_t offset, uint8_t *buf, size_t len,
        bool legacy_native);
bool virtio_vsock_config_write_cb(void *usr, uint32_t offset, const uint8_t *buf,
        size_t len, bool legacy_native);
hs_common_virtio_error_t virtio_vsock_update_cid_locked(hs_common_virtio_vsock_t *dev,
        uint64_t new_cid);

uint32_t virtio_vsock_queue_role_locked(const hs_common_virtio_vsock_t *dev,
        uint32_t index);
uint32_t virtio_vsock_queue_size_locked(const hs_common_virtio_vsock_t *dev,
        uint32_t index);
uint32_t virtio_vsock_queue_size_max_get_cb(void *usr,
        const hs_common_virtio_device_t *base, uint32_t index);
uint32_t virtio_vsock_queue_role_get_cb(void *usr,
        const hs_common_virtio_device_t *base, uint32_t index);
uint64_t virtio_vsock_next_token_locked(hs_common_virtio_vsock_t *dev);
uint32_t virtio_vsock_next_backend_id_locked(hs_common_virtio_vsock_t *dev);

hs_common_virtio_vsock_conn_t *virtio_vsock_conn_find_tuple_locked(
        hs_common_virtio_vsock_t *dev, uint64_t remote_cid, uint32_t remote_port,
        uint32_t guest_port, uint16_t type, int32_t *slot_out);
hs_common_virtio_vsock_conn_t *virtio_vsock_conn_find_backend_locked(
        hs_common_virtio_vsock_t *dev, uint32_t backend_id, int32_t *slot_out);
uint32_t virtio_vsock_conn_alloc_locked(hs_common_virtio_vsock_t *dev);
void virtio_vsock_conn_release_locked(hs_common_virtio_vsock_t *dev, uint32_t slot,
        bool notify_closed);
void virtio_vsock_conn_notify_peer_rst_locked(hs_common_virtio_vsock_t *dev,
        hs_common_virtio_vsock_conn_t *conn);
void virtio_vsock_conn_queue_rst_locked(hs_common_virtio_vsock_t *dev, uint32_t slot);
void virtio_vsock_conn_notify_connected_locked(hs_common_virtio_vsock_t *dev,
        hs_common_virtio_vsock_conn_t *conn);
void virtio_vsock_conn_notify_credit_changed_locked(hs_common_virtio_vsock_t *dev,
        hs_common_virtio_vsock_conn_t *conn, uint32_t alloc, uint32_t fwd);

bool virtio_vsock_ctrl_out_can_push_locked(const hs_common_virtio_vsock_t *dev);
bool virtio_vsock_ctrl_out_push_locked(hs_common_virtio_vsock_t *dev,
        const hs_common_virtio_vsock_ctrl_out_t *item);
void virtio_vsock_ctrl_out_pop_front_locked(hs_common_virtio_vsock_t *dev);
void virtio_vsock_ctrl_out_clear_locked(hs_common_virtio_vsock_t *dev);
bool virtio_vsock_ctrl_out_push_conn_locked(hs_common_virtio_vsock_t *dev,
        int32_t slot, hs_common_virtio_vsock_conn_t *conn, uint16_t op, uint32_t flags);
bool virtio_vsock_ctrl_out_push_rst_snapshot_locked(hs_common_virtio_vsock_t *dev,
        uint64_t src_cid, uint64_t dst_cid, uint32_t src_port, uint32_t dst_port,
        uint16_t type, uint32_t flags);
hs_common_virtio_error_t virtio_vsock_send_ctrl_out_locked(hs_common_virtio_vsock_t *dev,
        hs_common_virtio_queue_t *q);

void virtio_vsock_transport_reset_cleanup_locked(hs_common_virtio_vsock_t *dev);
void virtio_vsock_event_shutdown_locked(hs_common_virtio_vsock_t *dev,
        uint32_t slot, uint32_t flags_mask);
bool virtio_vsock_event_reset_locked(hs_common_virtio_vsock_t *dev, uint32_t slot);
hs_common_virtio_error_t virtio_vsock_pending_events_apply_locked(
        hs_common_virtio_vsock_t *dev);

void virtio_vsock_rx_prefetch_locked(hs_common_virtio_vsock_t *dev);
void virtio_vsock_event_prefetch_locked(hs_common_virtio_vsock_t *dev);
hs_common_virtio_error_t virtio_vsock_tx_prefetch_locked(hs_common_virtio_vsock_t *dev);
hs_common_virtio_error_t virtio_vsock_tx_kick_locked(hs_common_virtio_vsock_t *dev);
hs_common_virtio_error_t virtio_vsock_poll_completions_locked(
        hs_common_virtio_vsock_t *dev);
hs_common_virtio_error_t virtio_vsock_send_host_data_locked(
        hs_common_virtio_vsock_t *dev);
hs_common_virtio_error_t virtio_vsock_send_event_locked(hs_common_virtio_vsock_t *dev);
void virtio_vsock_timeouts_locked(hs_common_virtio_vsock_t *dev);
hs_common_virtio_error_t virtio_vsock_drain_all_locked(hs_common_virtio_vsock_t *dev);
void virtio_vsock_reset_state_locked(hs_common_virtio_vsock_t *dev, bool full_reset);

hs_common_virtio_error_t virtio_vsock_queue_notify_cb(void *usr, uint32_t queue_index,
        const hs_common_virtio_notify_data_t *notify);
hs_common_virtio_error_t virtio_vsock_queue_reset_cb(void *usr, uint32_t queue_index);
hs_common_virtio_suspend_result_t virtio_vsock_suspend_ready_cb(void *usr,
        const hs_common_virtio_device_t *base, bool suspend);
void virtio_vsock_reset_cb(void *usr, const hs_common_virtio_device_t *base, bool legacy);
hs_common_virtio_error_t virtio_vsock_loop_cb(void *usr,
        const hs_common_virtio_device_t *base);
hs_common_virtio_error_t virtio_vsock_ops_init_cb(void *usr);
void virtio_vsock_ops_deinit_cb(void *usr);

#endif // __HS_COMMON_VIRTIO_DEVICE_VSOCK_INTERNAL_H__
