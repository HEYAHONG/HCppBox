/***************************************************************
 * Name:      virtio_blk.h
 * Purpose:   声明virtio-blk设备接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_VIRTIO_DEVICE_BLK_H__
#define __HS_COMMON_VIRTIO_DEVICE_BLK_H__
#include "../../virtio.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#ifndef HS_COMMON_VIRTIO_BLK_MAX_QUEUES
#define HS_COMMON_VIRTIO_BLK_MAX_QUEUES 4u
#endif
#ifndef HS_COMMON_VIRTIO_BLK_QUEUE_SIZE_MAX
#define HS_COMMON_VIRTIO_BLK_QUEUE_SIZE_MAX 64u
#endif
#ifndef HS_COMMON_VIRTIO_BLK_REQ_SLOTS
#define HS_COMMON_VIRTIO_BLK_REQ_SLOTS 16u
#endif
#ifndef HS_COMMON_VIRTIO_BLK_MAX_ZONES
#define HS_COMMON_VIRTIO_BLK_MAX_ZONES 256u
#endif
#define HS_COMMON_VIRTIO_BLK_ROLE_REQUEST 1u
#define HS_COMMON_VIRTIO_BLK_REQ_HDR_SIZE 16u
#define HS_COMMON_VIRTIO_BLK_ID_BYTES 20u

#define HS_COMMON_VIRTIO_BLK_F_BARRIER 0u
#define HS_COMMON_VIRTIO_BLK_F_SIZE_MAX 1u
#define HS_COMMON_VIRTIO_BLK_F_SEG_MAX 2u
#define HS_COMMON_VIRTIO_BLK_F_GEOMETRY 4u
#define HS_COMMON_VIRTIO_BLK_F_RO 5u
#define HS_COMMON_VIRTIO_BLK_F_BLK_SIZE 6u
#define HS_COMMON_VIRTIO_BLK_F_SCSI 7u
#define HS_COMMON_VIRTIO_BLK_F_FLUSH 9u
#define HS_COMMON_VIRTIO_BLK_F_TOPOLOGY 10u
#define HS_COMMON_VIRTIO_BLK_F_CONFIG_WCE 11u
#define HS_COMMON_VIRTIO_BLK_F_MQ 12u
#define HS_COMMON_VIRTIO_BLK_F_DISCARD 13u
#define HS_COMMON_VIRTIO_BLK_F_WRITE_ZEROES 14u
#define HS_COMMON_VIRTIO_BLK_F_LIFETIME 15u
#define HS_COMMON_VIRTIO_BLK_F_SECURE_ERASE 16u
#define HS_COMMON_VIRTIO_BLK_F_ZONED 17u
#define HS_COMMON_VIRTIO_BLK_F_REQ_FLAGS 18u
#define HS_COMMON_VIRTIO_BLK_F_REQ_FLAGS_OUT_FUA 19u

#define HS_COMMON_VIRTIO_BLK_T_IN 0u
#define HS_COMMON_VIRTIO_BLK_T_OUT 1u
#define HS_COMMON_VIRTIO_BLK_T_SCSI_CMD 2u
#define HS_COMMON_VIRTIO_BLK_T_SCSI_CMD_OUT 3u
#define HS_COMMON_VIRTIO_BLK_T_FLUSH 4u
#define HS_COMMON_VIRTIO_BLK_T_FLUSH_OUT 5u
#define HS_COMMON_VIRTIO_BLK_T_GET_ID 8u
#define HS_COMMON_VIRTIO_BLK_T_GET_LIFETIME 10u
#define HS_COMMON_VIRTIO_BLK_T_DISCARD 11u
#define HS_COMMON_VIRTIO_BLK_T_WRITE_ZEROES 13u
#define HS_COMMON_VIRTIO_BLK_T_SECURE_ERASE 14u
#define HS_COMMON_VIRTIO_BLK_T_ZONE_APPEND 15u
#define HS_COMMON_VIRTIO_BLK_T_ZONE_REPORT 16u
#define HS_COMMON_VIRTIO_BLK_T_ZONE_OPEN 18u
#define HS_COMMON_VIRTIO_BLK_T_ZONE_CLOSE 20u
#define HS_COMMON_VIRTIO_BLK_T_ZONE_FINISH 22u
#define HS_COMMON_VIRTIO_BLK_T_ZONE_RESET 24u
#define HS_COMMON_VIRTIO_BLK_T_ZONE_RESET_ALL 26u
#define HS_COMMON_VIRTIO_BLK_T_BARRIER 0x80000000u

#define HS_COMMON_VIRTIO_BLK_S_OK 0u
#define HS_COMMON_VIRTIO_BLK_S_IOERR 1u
#define HS_COMMON_VIRTIO_BLK_S_UNSUPP 2u
#define HS_COMMON_VIRTIO_BLK_S_ZONE_INVALID_CMD 3u
#define HS_COMMON_VIRTIO_BLK_S_ZONE_UNALIGNED_WP 4u
#define HS_COMMON_VIRTIO_BLK_S_ZONE_OPEN_RESOURCE 5u
#define HS_COMMON_VIRTIO_BLK_S_ZONE_ACTIVE_RESOURCE 6u

#define HS_COMMON_VIRTIO_BLK_Z_NONE 0u
#define HS_COMMON_VIRTIO_BLK_Z_HM 1u
#define HS_COMMON_VIRTIO_BLK_Z_HA 2u
#define HS_COMMON_VIRTIO_BLK_ZT_CONV 1u
#define HS_COMMON_VIRTIO_BLK_ZT_SWR 2u
#define HS_COMMON_VIRTIO_BLK_ZT_SWP 3u
#define HS_COMMON_VIRTIO_BLK_ZS_NOT_WP 0u
#define HS_COMMON_VIRTIO_BLK_ZS_EMPTY 1u
#define HS_COMMON_VIRTIO_BLK_ZS_IOPEN 2u
#define HS_COMMON_VIRTIO_BLK_ZS_EOPEN 3u
#define HS_COMMON_VIRTIO_BLK_ZS_CLOSED 4u
#define HS_COMMON_VIRTIO_BLK_ZS_RDONLY 13u
#define HS_COMMON_VIRTIO_BLK_ZS_FULL 14u
#define HS_COMMON_VIRTIO_BLK_ZS_OFFLINE 15u
#define HS_COMMON_VIRTIO_BLK_PRE_EOL_INFO_UNDEFINED 0u
#define HS_COMMON_VIRTIO_BLK_PRE_EOL_INFO_NORMAL 1u
#define HS_COMMON_VIRTIO_BLK_PRE_EOL_INFO_WARNING 2u
#define HS_COMMON_VIRTIO_BLK_PRE_EOL_INFO_URGENT 3u
#define HS_COMMON_VIRTIO_BLK_REQ_FLAG_OUT_FUA 0u

typedef struct hs_common_virtio_blk_backend_config
{
    uint64_t capacity_sectors;
    uint32_t size_max;
    uint32_t seg_max;
    uint8_t geometry_valid;
    uint16_t geometry_cylinders;
    uint8_t geometry_heads;
    uint8_t geometry_sectors;
    uint32_t blk_size;
    uint8_t topology_valid;
    uint8_t physical_block_exp;
    uint8_t alignment_offset;
    uint16_t min_io_size;
    uint32_t opt_io_size;
    uint8_t read_only;
    uint8_t supports_flush;
    uint8_t supports_config_wce;
    uint8_t initial_writeback;
    uint16_t num_queues;
    uint8_t supports_discard;
    uint32_t max_discard_sectors;
    uint32_t max_discard_seg;
    uint32_t discard_sector_alignment;
    uint8_t supports_write_zeroes;
    uint32_t max_write_zeroes_sectors;
    uint32_t max_write_zeroes_seg;
    uint8_t write_zeroes_may_unmap;
    uint8_t supports_lifetime;
    uint8_t supports_secure_erase;
    uint32_t max_secure_erase_sectors;
    uint32_t max_secure_erase_seg;
    uint32_t secure_erase_sector_alignment;
    uint8_t zoned_model;
    uint32_t zone_sectors;
    uint32_t max_open_zones;
    uint32_t max_active_zones;
    uint32_t max_append_sectors;
    uint32_t write_granularity;
    uint8_t supports_req_flags;
    uint8_t supports_req_flags_fua;
    uint8_t id[20];
} hs_common_virtio_blk_backend_config_t;

typedef enum
{
    HS_COMMON_VIRTIO_BLK_BACKEND_OK = 0,
    HS_COMMON_VIRTIO_BLK_BACKEND_IOERR = 1,
    HS_COMMON_VIRTIO_BLK_BACKEND_UNSUPP = 2,
    HS_COMMON_VIRTIO_BLK_BACKEND_ZONE_INVALID_CMD = 3,
    HS_COMMON_VIRTIO_BLK_BACKEND_ZONE_UNALIGNED_WP = 4,
    HS_COMMON_VIRTIO_BLK_BACKEND_ZONE_OPEN_RESOURCE = 5,
    HS_COMMON_VIRTIO_BLK_BACKEND_ZONE_ACTIVE_RESOURCE = 6,
    HS_COMMON_VIRTIO_BLK_BACKEND_PENDING = 0x100
} hs_common_virtio_blk_backend_result_t;

typedef struct hs_common_virtio_blk_discard_write_zeroes
{
    uint64_t sector;
    uint32_t num_sectors;
    struct
    {
        uint32_t unmap : 1;
        uint32_t reserved : 31;
    } flags;
} hs_common_virtio_blk_discard_write_zeroes_t;

typedef struct hs_common_virtio_blk_req_view
{
    uint32_t type;
    uint32_t flags;
    uint64_t sector;
    uint64_t data_len;
    uint32_t data_offset;
    uint32_t segment_count;
    uint32_t data_offset_rd;
    uint32_t stable;
    uint32_t writeback_snapshot;
    uint32_t read_plan_index;
    uint32_t read_plan_count;
    uint64_t read_range_sector;
    uint32_t read_range_len;
    uint32_t read_range_offset;
    uint32_t zone_index;
    uint32_t legacy;
    uint32_t fua;
    uint32_t unmap;
} hs_common_virtio_blk_req_view_t;

typedef struct hs_common_virtio_blk_t hs_common_virtio_blk_t;
typedef struct hs_common_virtio_blk_zone
{
    uint64_t z_cap;
    uint64_t z_start;
    uint64_t z_wp;
    uint8_t z_type;
    uint8_t z_state;
    uint16_t reserved;
} hs_common_virtio_blk_zone_t;

typedef struct hs_common_virtio_blk_backend
{
    void *usr;
    const hs_common_virtio_blk_backend_config_t *config;
    hs_common_virtio_blk_backend_result_t (*submit)(hs_common_virtio_blk_t *dev,
            const hs_common_virtio_blk_req_view_t *req_view,
            uint64_t token, void *ctx);
    void (*get_lifetime)(hs_common_virtio_blk_t *dev, uint16_t *pre_eol_info,
                         uint16_t *typ_a, uint16_t *typ_b);
    bool (*set_cache_mode)(hs_common_virtio_blk_t *dev, bool writeback);
    uint8_t (*zone_type)(hs_common_virtio_blk_t *dev, uint32_t zone_index);
    void (*cancel)(hs_common_virtio_blk_t *dev,
                   uint64_t token, void *ctx);
    void (*poll)(hs_common_virtio_blk_t *dev);
    void (*reset)(hs_common_virtio_blk_t *dev);
    void (*deinit)(hs_common_virtio_blk_t *dev);
} hs_common_virtio_blk_backend_t;

#define VIRTIO_BLK_SLOT_IDLE 0u
#define VIRTIO_BLK_SLOT_ACTIVE 1u

#define VIRTIO_BLK_ZONE_ACTION_NONE 0u
#define VIRTIO_BLK_ZONE_ACTION_WRITE 1u
#define VIRTIO_BLK_ZONE_ACTION_APPEND 2u
#define VIRTIO_BLK_ZONE_ACTION_OPEN 3u
#define VIRTIO_BLK_ZONE_ACTION_CLOSE 4u
#define VIRTIO_BLK_ZONE_ACTION_FINISH 5u
#define VIRTIO_BLK_ZONE_ACTION_RESET 6u
#define VIRTIO_BLK_ZONE_ACTION_RESET_ALL 7u
#define VIRTIO_BLK_ZONE_ACTION_SECURE_ERASE 8u

typedef struct hs_common_virtio_blk_slot
{
    hs_common_virtio_chain_t chain;
    uint64_t token;
    uint32_t state;
    uint32_t queue_index;
    uint32_t pool_index;
    uint32_t order;
    uint32_t legacy;
    uint32_t cmd_type;
    uint32_t req_flags;
    uint64_t sector;
    uint64_t data_len;
    uint32_t data_offset;
    uint32_t segment_count;
    uint32_t stable;
    uint32_t writeback_snapshot;
    uint32_t done;
    uint32_t has_result;
    uint32_t result_status;
    uint64_t result_append;
    uint64_t append_sector;
    uint32_t append_override;
    uint32_t zone_action;
    uint32_t zone_idx;
    uint32_t zone_new_state;
    uint64_t zone_new_wp;
    int32_t open_delta;
    int32_t active_delta;
    uint32_t plan_count;
    uint32_t plan_index;
    uint64_t range_sector;
    uint32_t range_len;
    uint32_t range_offset;
    uint32_t used_len;
    uint32_t has_write;
    uint32_t zone_op_start; /* 0 无,1 zoned reset/se */
} hs_common_virtio_blk_slot_t;

typedef struct hs_common_virtio_blk_t
{
    hs_common_virtio_device_t base;
    hs_common_virtio_mmio_t mmio;
    hs_common_virtio_device_ops_t ops;
    const hs_common_virtio_blk_backend_t *backend;
    hs_common_virtio_blk_backend_t backend_copy;
    hs_common_virtio_blk_backend_config_t config;
    hs_common_virtio_blk_slot_t req_slots[HS_COMMON_VIRTIO_BLK_MAX_QUEUES]
            [HS_COMMON_VIRTIO_BLK_REQ_SLOTS];
    uint64_t next_token;
    uint32_t next_order;
    uint64_t capacity_sectors;
    uint8_t writeback;
    uint8_t initial_writeback;
    uint64_t pending_capacity;
    uint32_t pending_capacity_valid : 1;
    uint32_t pending_wz_unmap : 1;
    uint32_t pending_wz_valid : 1;
    uint32_t pending_wz_value : 1;
    uint32_t zoned_hidden : 1;
    uint32_t zoned_offered : 1;
    uint32_t reserved_flags : 26;
    uint8_t write_zeroes_may_unmap;
    uint32_t zone_count;
    uint32_t open_zones;
    uint32_t active_zones;
    hs_common_virtio_blk_zone_t zones[HS_COMMON_VIRTIO_BLK_MAX_ZONES];
} hs_common_virtio_blk_t;

typedef struct hs_common_virtio_blk_runtime
{
    hs_common_virtio_guest_mem_t mem;
    hs_common_virtio_lock_t lock;
    hs_common_virtio_irq_callback_t irq;
    void *irq_usr;
    uint32_t transport_version;
} hs_common_virtio_blk_runtime_t;

size_t hs_common_virtio_blk_get_size(void);
hs_common_virtio_error_t hs_common_virtio_blk_init(hs_common_virtio_blk_t *dev,
        const hs_common_virtio_blk_backend_t *backend,
        const hs_common_virtio_blk_runtime_t *runtime);
void hs_common_virtio_blk_deinit(hs_common_virtio_blk_t *dev);
hs_common_virtio_error_t hs_common_virtio_blk_loop(hs_common_virtio_blk_t *dev);
void hs_common_virtio_blk_set_capacity(hs_common_virtio_blk_t *dev,
        uint64_t capacity_sectors);
void hs_common_virtio_blk_set_write_zeroes_may_unmap(hs_common_virtio_blk_t *dev,
        bool may_unmap);
bool hs_common_virtio_blk_req_read_locked(hs_common_virtio_blk_t *dev,
        uint64_t token, uint32_t offset, void *buf, uint32_t len);
bool hs_common_virtio_blk_req_write_locked(hs_common_virtio_blk_t *dev,
        uint64_t token, uint32_t offset, const void *buf, uint32_t len);
bool hs_common_virtio_blk_req_segment_locked(hs_common_virtio_blk_t *dev,
        uint64_t token, uint32_t idx,
        hs_common_virtio_blk_discard_write_zeroes_t *seg);
void hs_common_virtio_blk_req_complete_locked(hs_common_virtio_blk_t *dev,
        uint64_t token, void *ctx, hs_common_virtio_blk_backend_result_t status,
        uint64_t append_sector);
bool hs_common_virtio_blk_req_read(hs_common_virtio_blk_t *dev, uint64_t token,
        uint32_t offset, void *buf, uint32_t len);
bool hs_common_virtio_blk_req_write(hs_common_virtio_blk_t *dev, uint64_t token,
        uint32_t offset, const void *buf, uint32_t len);
bool hs_common_virtio_blk_req_segment(hs_common_virtio_blk_t *dev, uint64_t token,
        uint32_t idx, hs_common_virtio_blk_discard_write_zeroes_t *seg);
void hs_common_virtio_blk_req_complete(hs_common_virtio_blk_t *dev,
        uint64_t token, void *ctx, hs_common_virtio_blk_backend_result_t status,
        uint64_t append_sector);

#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_VIRTIO_DEVICE_BLK_H__
