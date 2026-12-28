/***************************************************************
 * Name:      virtio_util.h
 * Purpose:   声明virtio工具函数
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-25
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_VIRTIO_CORE_VIRTIO_UTIL_H__
#define __HS_COMMON_VIRTIO_CORE_VIRTIO_UTIL_H__
#include "virtio_types.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

uint16_t hs_common_virtio_le16_to_cpu(uint16_t v);
uint32_t hs_common_virtio_le32_to_cpu(uint32_t v);
uint64_t hs_common_virtio_le64_to_cpu(uint64_t v);
uint16_t hs_common_virtio_cpu_to_le16(uint16_t v);
uint32_t hs_common_virtio_cpu_to_le32(uint32_t v);
uint64_t hs_common_virtio_cpu_to_le64(uint64_t v);
void hs_common_virtio_encode_u16(uint8_t *buf, uint16_t v, bool legacy_native);
void hs_common_virtio_encode_u32(uint8_t *buf, uint32_t v, bool legacy_native);
void hs_common_virtio_encode_u64(uint8_t *buf, uint64_t v, bool legacy_native);
uint16_t hs_common_virtio_decode_u16(const uint8_t *buf, bool legacy_native);
uint32_t hs_common_virtio_decode_u32(const uint8_t *buf, bool legacy_native);
uint64_t hs_common_virtio_decode_u64(const uint8_t *buf, bool legacy_native);

bool hs_common_virtio_is_power_of_two(uint32_t x);
uint32_t hs_common_virtio_align_up_u32(uint32_t x, uint32_t align);
uint64_t hs_common_virtio_align_up_u64(uint64_t x, uint64_t align);
bool hs_common_virtio_range_valid(uint64_t addr, uint64_t len);
bool hs_common_virtio_need_event(uint16_t event_idx, uint16_t new_idx, uint16_t old_idx);
void hs_common_virtio_barrier(void);
void hs_common_virtio_read_barrier(void);
void hs_common_virtio_write_barrier(void);

uint32_t hs_common_virtio_notify_data_encode(const hs_common_virtio_notify_data_t *d);
void hs_common_virtio_notify_data_decode(uint32_t raw, hs_common_virtio_notify_data_t *d);
void hs_common_virtio_notify_data_init(hs_common_virtio_notify_data_t *d);
void hs_common_virtio_notify_data_set(hs_common_virtio_notify_data_t *d,
        uint16_t vq_index, uint16_t next_off, bool next_wrap);
void hs_common_virtio_notify_data_get(const hs_common_virtio_notify_data_t *d,
        uint16_t *vq_index, uint16_t *next_off, bool *next_wrap);

void hs_common_virtio_seg_init(hs_common_virtio_seg_t *seg);
void hs_common_virtio_seg_set(hs_common_virtio_seg_t *seg, uint64_t addr,
        uint32_t len, bool write);
void hs_common_virtio_seg_get(const hs_common_virtio_seg_t *seg,
        uint64_t *addr, uint32_t *len, bool *write);

void hs_common_virtio_chain_init(hs_common_virtio_chain_t *chain);

void hs_common_virtio_completion_init(hs_common_virtio_completion_t *completion);
void hs_common_virtio_completion_set(hs_common_virtio_completion_t *completion,
        uint32_t id, uint32_t len, uint32_t ndescs, uint32_t seq, bool has_write);
void hs_common_virtio_completion_get(const hs_common_virtio_completion_t *completion,
        uint32_t *id, uint32_t *len, uint32_t *ndescs, uint32_t *seq, bool *has_write);

void hs_common_virtio_features_init(hs_common_virtio_features_t *f);
void hs_common_virtio_features_zero(hs_common_virtio_features_t *f);
bool hs_common_virtio_feature_test(const hs_common_virtio_features_t *f, uint32_t bit);
void hs_common_virtio_feature_set(hs_common_virtio_features_t *f, uint32_t bit);
void hs_common_virtio_feature_clear(hs_common_virtio_features_t *f, uint32_t bit);
bool hs_common_virtio_features_subset(const hs_common_virtio_features_t *a,
                                      const hs_common_virtio_features_t *b);
bool hs_common_virtio_features_equal(const hs_common_virtio_features_t *a,
                                     const hs_common_virtio_features_t *b);
void hs_common_virtio_features_and(hs_common_virtio_features_t *out,
        const hs_common_virtio_features_t *a, const hs_common_virtio_features_t *b);
void hs_common_virtio_features_or(hs_common_virtio_features_t *out,
        const hs_common_virtio_features_t *a, const hs_common_virtio_features_t *b);

#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_VIRTIO_CORE_VIRTIO_UTIL_H__
