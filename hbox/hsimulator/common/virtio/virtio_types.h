/***************************************************************
 * Name:      virtio_types.h
 * Purpose:   声明virtio公共类型与常量
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-25
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_VIRTIO_CORE_VIRTIO_TYPES_H__
#define __HS_COMMON_VIRTIO_CORE_VIRTIO_TYPES_H__
#include "stdint.h"
#include "stdlib.h"
#include "stdbool.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

typedef enum
{
    HS_COMMON_VIRTIO_OK = 0,
    HS_COMMON_VIRTIO_ERR_INVALID_ARG = -1,
    HS_COMMON_VIRTIO_ERR_NOT_SUPPORTED = -2,
    HS_COMMON_VIRTIO_ERR_STATE = -3,
    HS_COMMON_VIRTIO_ERR_BAD_FEATURES = -4,
    HS_COMMON_VIRTIO_ERR_RANGE = -5,
    HS_COMMON_VIRTIO_ERR_IO = -6,
    HS_COMMON_VIRTIO_ERR_DESC = -7,
    HS_COMMON_VIRTIO_ERR_DESC_LIMIT = -8,
    HS_COMMON_VIRTIO_ERR_QUEUE = -9,
    HS_COMMON_VIRTIO_ERR_FULL = -10,
    HS_COMMON_VIRTIO_ERR_EMPTY = -11,
    HS_COMMON_VIRTIO_ERR_ORDER = -12,
    HS_COMMON_VIRTIO_ERR_RESET_PENDING = -13,
} hs_common_virtio_error_t;

typedef uint16_t hs_common_virtio_le16_t;
typedef uint32_t hs_common_virtio_le32_t;
typedef uint64_t hs_common_virtio_le64_t;

/* MMIO 传输版本 */
#define HS_COMMON_VIRTIO_MMIO_VERSION_1 1u /* legacy */
#define HS_COMMON_VIRTIO_MMIO_VERSION_2 2u /* modern */
#define HS_COMMON_VIRTIO_MMIO_VERSION_3 3u /* modern + 异步复位 */
#define HS_COMMON_VIRTIO_MMIO_VERSION_V1_BIT (1u << 1)
#define HS_COMMON_VIRTIO_MMIO_VERSION_V2_BIT (1u << 2)
#define HS_COMMON_VIRTIO_MMIO_VERSION_V3_BIT (1u << 3)
#define HS_COMMON_VIRTIO_MMIO_VERSION_MASK(v) (1u << (v))

#define HS_COMMON_VIRTIO_MAGIC_VALUE 0x74726976u
#define HS_COMMON_VIRTIO_DEFAULT_VENDOR_ID 0x48535948u

typedef enum
{
    HS_COMMON_VIRTIO_DEVICE_ID_INVALID = 0,
    HS_COMMON_VIRTIO_DEVICE_ID_NET = 1,
    HS_COMMON_VIRTIO_DEVICE_ID_BLK = 2,
    HS_COMMON_VIRTIO_DEVICE_ID_CONSOLE = 3,
    HS_COMMON_VIRTIO_DEVICE_ID_ENTROPY = 4,
    HS_COMMON_VIRTIO_DEVICE_ID_BALLOON = 5,
    HS_COMMON_VIRTIO_DEVICE_ID_SCSI = 8,
    HS_COMMON_VIRTIO_DEVICE_ID_GPU = 16,
    HS_COMMON_VIRTIO_DEVICE_ID_RTC = 17,
    HS_COMMON_VIRTIO_DEVICE_ID_INPUT = 18,
    HS_COMMON_VIRTIO_DEVICE_ID_VSOCK = 19,
    HS_COMMON_VIRTIO_DEVICE_ID_CRYPTO = 20,
    HS_COMMON_VIRTIO_DEVICE_ID_IOMMU = 23,
    HS_COMMON_VIRTIO_DEVICE_ID_MEM = 24,
    HS_COMMON_VIRTIO_DEVICE_ID_SOUND = 25,
    HS_COMMON_VIRTIO_DEVICE_ID_FS = 26,
    HS_COMMON_VIRTIO_DEVICE_ID_PMEM = 27,
    HS_COMMON_VIRTIO_DEVICE_ID_RPMB = 28,
    HS_COMMON_VIRTIO_DEVICE_ID_SCMI = 32,
    HS_COMMON_VIRTIO_DEVICE_ID_I2C = 34,
    HS_COMMON_VIRTIO_DEVICE_ID_CAN = 36,
    HS_COMMON_VIRTIO_DEVICE_ID_GPIO = 41,
    HS_COMMON_VIRTIO_DEVICE_ID_SPI = 45,
    HS_COMMON_VIRTIO_DEVICE_ID_MEDIA = 48,
} hs_common_virtio_device_id_t;

#define HS_COMMON_VIRTIO_STATUS_ACKNOWLEDGE 0x01u
#define HS_COMMON_VIRTIO_STATUS_DRIVER 0x02u
#define HS_COMMON_VIRTIO_STATUS_DRIVER_OK 0x04u
#define HS_COMMON_VIRTIO_STATUS_FEATURES_OK 0x08u
#define HS_COMMON_VIRTIO_STATUS_SUSPEND 0x10u
#define HS_COMMON_VIRTIO_STATUS_DEVICE_NEEDS_RESET 0x40u
#define HS_COMMON_VIRTIO_STATUS_FAILED 0x80u
#define HS_COMMON_VIRTIO_STATUS_VALID_MASK 0xDFu
#define HS_COMMON_VIRTIO_STATUS_DRIVER_SET_MASK \
    (HS_COMMON_VIRTIO_STATUS_ACKNOWLEDGE | HS_COMMON_VIRTIO_STATUS_DRIVER | \
     HS_COMMON_VIRTIO_STATUS_DRIVER_OK | HS_COMMON_VIRTIO_STATUS_FEATURES_OK | \
     HS_COMMON_VIRTIO_STATUS_FAILED)

#define HS_COMMON_VIRTIO_DESC_F_NEXT 0x0001u
#define HS_COMMON_VIRTIO_DESC_F_WRITE 0x0002u
#define HS_COMMON_VIRTIO_DESC_F_INDIRECT 0x0004u
#define HS_COMMON_VIRTIO_DESC_F_AVAIL 0x0080u
#define HS_COMMON_VIRTIO_DESC_F_USED 0x8000u
#define HS_COMMON_VIRTIO_AVAIL_F_NO_INTERRUPT 0x0001u
#define HS_COMMON_VIRTIO_USED_F_NO_NOTIFY 0x0001u
#define HS_COMMON_VIRTIO_RING_EVENT_FLAGS_ENABLE 0x0u
#define HS_COMMON_VIRTIO_RING_EVENT_FLAGS_DISABLE 0x1u
#define HS_COMMON_VIRTIO_RING_EVENT_FLAGS_DESC 0x2u

#define HS_COMMON_VIRTIO_QUEUE_SIZE_MAX 32768u
#define HS_COMMON_VIRTIO_QUEUE_INDEX_MAX 65535u
#ifndef HS_COMMON_VIRTIO_QUEUE_MAX
#define HS_COMMON_VIRTIO_QUEUE_MAX 64u
#endif
#ifndef HS_COMMON_VIRTIO_CHAIN_SEG_MAX
#define HS_COMMON_VIRTIO_CHAIN_SEG_MAX 32u
#endif
#define HS_COMMON_VIRTIO_FEATURE_WORDS 4u
#define HS_COMMON_VIRTIO_FEATURE_BITS 128u

typedef uint32_t hs_common_virtio_queue_role_t;
#define HS_COMMON_VIRTIO_QUEUE_ROLE_NONE 0u
#define HS_COMMON_VIRTIO_QUEUE_ROLE_DEFAULT 1u

typedef struct hs_common_virtio_features
{
    uint32_t word[HS_COMMON_VIRTIO_FEATURE_WORDS];
} hs_common_virtio_features_t;

/* 通用/legacy 特性位 */
#define HS_COMMON_VIRTIO_F_NOTIFY_ON_EMPTY 24u
#define HS_COMMON_VIRTIO_F_ANY_LAYOUT 27u
#define HS_COMMON_VIRTIO_F_RING_INDIRECT_DESC 28u
#define HS_COMMON_VIRTIO_F_RING_EVENT_IDX 29u
#define HS_COMMON_VIRTIO_F_BAD_FEATURE 30u
#define HS_COMMON_VIRTIO_F_VERSION_1 32u
#define HS_COMMON_VIRTIO_F_ACCESS_PLATFORM 33u
#define HS_COMMON_VIRTIO_F_RING_PACKED 34u
#define HS_COMMON_VIRTIO_F_IN_ORDER 35u
#define HS_COMMON_VIRTIO_F_ORDER_PLATFORM 36u
#define HS_COMMON_VIRTIO_F_SR_IOV 37u
#define HS_COMMON_VIRTIO_F_NOTIFICATION_DATA 38u
#define HS_COMMON_VIRTIO_F_NOTIF_CONFIG_DATA 39u
#define HS_COMMON_VIRTIO_F_RING_RESET 40u
#define HS_COMMON_VIRTIO_F_ADMIN_VQ 41u
#define HS_COMMON_VIRTIO_F_SUSPEND 43u

typedef struct hs_common_virtio_notify_data
{
    uint16_t vq_index;
    uint16_t next_off;
    uint32_t next_wrap : 1;
} hs_common_virtio_notify_data_t;

typedef struct hs_common_virtio_seg
{
    uint64_t addr;
    uint32_t len;
    uint32_t write : 1;
} hs_common_virtio_seg_t;

typedef struct hs_common_virtio_chain
{
    uint32_t id;
    uint32_t ndescs;
    uint32_t seq;
    uint32_t seg_count;
    uint64_t readable_len;
    uint64_t writable_len;
    uint32_t has_write : 1;
    uint32_t indirect : 1;
    uint32_t legacy : 1;
    hs_common_virtio_seg_t segs[HS_COMMON_VIRTIO_CHAIN_SEG_MAX];
} hs_common_virtio_chain_t;

typedef struct hs_common_virtio_completion
{
    uint32_t id;
    uint32_t len;
    uint32_t ndescs;
    uint32_t seq;
    uint32_t has_write : 1;
} hs_common_virtio_completion_t;

#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_VIRTIO_CORE_VIRTIO_TYPES_H__
