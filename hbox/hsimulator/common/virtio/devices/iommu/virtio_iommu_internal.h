/***************************************************************
 * Name:      virtio_iommu_internal.h
 * Purpose:   声明virtio-iommu内部辅助接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_VIRTIO_DEVICE_IOMMU_INTERNAL_H__
#define __HS_COMMON_VIRTIO_DEVICE_IOMMU_INTERNAL_H__
#include "virtio_iommu.h"

hs_common_virtio_error_t virtio_iommu_get_features_cb(void *usr,
        const hs_common_virtio_device_t *base, hs_common_virtio_features_t *out);
hs_common_virtio_error_t virtio_iommu_validate_features_cb(void *usr,
        const hs_common_virtio_device_t *base, const hs_common_virtio_features_t *guest);
void virtio_iommu_features_commit_cb(void *usr, hs_common_virtio_device_t *base,
        bool legacy);
uint32_t virtio_iommu_config_size_cb(void *usr, const hs_common_virtio_device_t *base);
bool virtio_iommu_config_read_cb(void *usr, uint32_t offset, uint8_t *buf, size_t len,
        bool legacy_native);
bool virtio_iommu_config_write_cb(void *usr, uint32_t offset, const uint8_t *buf,
        size_t len, bool legacy_native);
uint32_t virtio_iommu_queue_size_max_get_cb(void *usr,
        const hs_common_virtio_device_t *base, uint32_t index);
uint32_t virtio_iommu_queue_role_get_cb(void *usr,
        const hs_common_virtio_device_t *base, uint32_t index);

hs_common_virtio_error_t virtio_iommu_ops_init_cb(void *usr);
void virtio_iommu_ops_deinit_cb(void *usr);
hs_common_virtio_error_t virtio_iommu_queue_notify_cb(void *usr, uint32_t queue_index,
        const hs_common_virtio_notify_data_t *notify);
hs_common_virtio_error_t virtio_iommu_queue_reset_cb(void *usr, uint32_t queue_index);
void virtio_iommu_reset_cb(void *usr, const hs_common_virtio_device_t *base, bool legacy);
hs_common_virtio_error_t virtio_iommu_loop_cb(void *usr,
        const hs_common_virtio_device_t *base);

bool virtio_iommu_neg_locked(const hs_common_virtio_iommu_t *dev, uint32_t bit);
bool virtio_iommu_offered_locked(const hs_common_virtio_iommu_t *dev, uint32_t bit);
uint64_t virtio_iommu_next_token_locked(hs_common_virtio_iommu_t *dev);
void virtio_iommu_apply_pending_bypass_locked(hs_common_virtio_iommu_t *dev);
void virtio_iommu_reset_state_locked(hs_common_virtio_iommu_t *dev, bool cancel_backend);
void virtio_iommu_request_cancel_locked(hs_common_virtio_iommu_t *dev);

hs_common_virtio_iommu_endpoint_t *virtio_iommu_endpoint_find_locked(
        hs_common_virtio_iommu_t *dev, uint32_t endpoint_id);
int virtio_iommu_endpoint_alloc_locked(hs_common_virtio_iommu_t *dev);
int virtio_iommu_endpoint_exists_locked(hs_common_virtio_iommu_t *dev,
        uint32_t endpoint_id);
hs_common_virtio_iommu_domain_t *virtio_iommu_domain_find_locked(
        hs_common_virtio_iommu_t *dev, uint32_t domain_id);
int virtio_iommu_domain_alloc_locked(hs_common_virtio_iommu_t *dev);
void virtio_iommu_domain_destroy_locked(hs_common_virtio_iommu_t *dev, uint32_t domain_id);
int virtio_iommu_mapping_alloc_locked(hs_common_virtio_iommu_t *dev);

hs_common_virtio_error_t virtio_iommu_tail_respond_locked(hs_common_virtio_iommu_t *dev,
        uint32_t status);
hs_common_virtio_error_t virtio_iommu_probe_finish_locked(hs_common_virtio_iommu_t *dev,
        uint32_t status);
hs_common_virtio_error_t virtio_iommu_probe_zero_tail_locked(hs_common_virtio_iommu_t *dev,
        uint32_t status);
hs_common_virtio_error_t virtio_iommu_process_requestq_locked(hs_common_virtio_iommu_t *dev);
hs_common_virtio_error_t virtio_iommu_request_handle_completion_locked(
        hs_common_virtio_iommu_t *dev, int status);

bool virtio_iommu_eventq_valid_locked(hs_common_virtio_iommu_t *dev);
hs_common_virtio_error_t virtio_iommu_fault_send_locked(hs_common_virtio_iommu_t *dev);
void virtio_iommu_fault_poll_locked(hs_common_virtio_iommu_t *dev);
void virtio_iommu_fault_clear_locked(hs_common_virtio_iommu_t *dev);
int virtio_iommu_fault_push_internal_locked(hs_common_virtio_iommu_t *dev,
        const hs_common_virtio_iommu_fault_rec_t *fault);

#endif // __HS_COMMON_VIRTIO_DEVICE_IOMMU_INTERNAL_H__
