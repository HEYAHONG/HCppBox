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

void hs_common_virtio_blk_backend_config_init(hs_common_virtio_blk_backend_config_t *config);
void hs_common_virtio_blk_backend_config_set_capacity(hs_common_virtio_blk_backend_config_t *config,
        uint64_t capacity_sectors, uint32_t size_max, uint32_t seg_max);
void hs_common_virtio_blk_backend_config_get_capacity(
        const hs_common_virtio_blk_backend_config_t *config,
        uint64_t *capacity_sectors, uint32_t *size_max, uint32_t *seg_max);
void hs_common_virtio_blk_backend_config_set_block_size(
        hs_common_virtio_blk_backend_config_t *config, uint32_t blk_size);
uint32_t hs_common_virtio_blk_backend_config_get_block_size(
        const hs_common_virtio_blk_backend_config_t *config);
void hs_common_virtio_blk_backend_config_set_queues(
        hs_common_virtio_blk_backend_config_t *config, uint16_t num_queues);
uint16_t hs_common_virtio_blk_backend_config_get_queues(
        const hs_common_virtio_blk_backend_config_t *config);
void hs_common_virtio_blk_backend_config_set_cache(
        hs_common_virtio_blk_backend_config_t *config,
        uint8_t read_only, uint8_t supports_flush,
        uint8_t supports_config_wce, uint8_t initial_writeback);
void hs_common_virtio_blk_backend_config_get_cache(
        const hs_common_virtio_blk_backend_config_t *config,
        uint8_t *read_only, uint8_t *supports_flush,
        uint8_t *supports_config_wce, uint8_t *initial_writeback);
void hs_common_virtio_blk_backend_config_set_geometry(
        hs_common_virtio_blk_backend_config_t *config,
        uint8_t valid, uint16_t cylinders, uint8_t heads, uint8_t sectors);
void hs_common_virtio_blk_backend_config_get_geometry(
        const hs_common_virtio_blk_backend_config_t *config,
        uint8_t *valid, uint16_t *cylinders, uint8_t *heads, uint8_t *sectors);
void hs_common_virtio_blk_backend_config_set_topology(
        hs_common_virtio_blk_backend_config_t *config,
        uint8_t valid, uint8_t physical_block_exp, uint8_t alignment_offset,
        uint16_t min_io_size, uint32_t opt_io_size);
void hs_common_virtio_blk_backend_config_get_topology(
        const hs_common_virtio_blk_backend_config_t *config,
        uint8_t *valid, uint8_t *physical_block_exp, uint8_t *alignment_offset,
        uint16_t *min_io_size, uint32_t *opt_io_size);
void hs_common_virtio_blk_backend_config_set_discard(
        hs_common_virtio_blk_backend_config_t *config,
        uint8_t supports_discard, uint32_t max_discard_sectors,
        uint32_t max_discard_seg, uint32_t discard_sector_alignment);
void hs_common_virtio_blk_backend_config_get_discard(
        const hs_common_virtio_blk_backend_config_t *config,
        uint8_t *supports_discard, uint32_t *max_discard_sectors,
        uint32_t *max_discard_seg, uint32_t *discard_sector_alignment);
void hs_common_virtio_blk_backend_config_set_write_zeroes(
        hs_common_virtio_blk_backend_config_t *config,
        uint8_t supports_write_zeroes, uint32_t max_write_zeroes_sectors,
        uint32_t max_write_zeroes_seg, uint8_t write_zeroes_may_unmap);
void hs_common_virtio_blk_backend_config_get_write_zeroes(
        const hs_common_virtio_blk_backend_config_t *config,
        uint8_t *supports_write_zeroes, uint32_t *max_write_zeroes_sectors,
        uint32_t *max_write_zeroes_seg, uint8_t *write_zeroes_may_unmap);
void hs_common_virtio_blk_backend_config_set_lifetime(
        hs_common_virtio_blk_backend_config_t *config, uint8_t supports_lifetime);
uint8_t hs_common_virtio_blk_backend_config_get_lifetime(
        const hs_common_virtio_blk_backend_config_t *config);
void hs_common_virtio_blk_backend_config_set_secure_erase(
        hs_common_virtio_blk_backend_config_t *config,
        uint8_t supports_secure_erase, uint32_t max_secure_erase_sectors,
        uint32_t max_secure_erase_seg, uint32_t secure_erase_sector_alignment);
void hs_common_virtio_blk_backend_config_get_secure_erase(
        const hs_common_virtio_blk_backend_config_t *config,
        uint8_t *supports_secure_erase, uint32_t *max_secure_erase_sectors,
        uint32_t *max_secure_erase_seg, uint32_t *secure_erase_sector_alignment);
void hs_common_virtio_blk_backend_config_set_zoned(
        hs_common_virtio_blk_backend_config_t *config,
        uint8_t zoned_model, uint32_t zone_sectors, uint32_t max_open_zones,
        uint32_t max_active_zones, uint32_t max_append_sectors,
        uint32_t write_granularity);
void hs_common_virtio_blk_backend_config_get_zoned(
        const hs_common_virtio_blk_backend_config_t *config,
        uint8_t *zoned_model, uint32_t *zone_sectors, uint32_t *max_open_zones,
        uint32_t *max_active_zones, uint32_t *max_append_sectors,
        uint32_t *write_granularity);
void hs_common_virtio_blk_backend_config_set_req_flags(
        hs_common_virtio_blk_backend_config_t *config,
        uint8_t supports_req_flags, uint8_t supports_req_flags_fua);
void hs_common_virtio_blk_backend_config_get_req_flags(
        const hs_common_virtio_blk_backend_config_t *config,
        uint8_t *supports_req_flags, uint8_t *supports_req_flags_fua);
void hs_common_virtio_blk_backend_config_set_id(
        hs_common_virtio_blk_backend_config_t *config, const uint8_t id[20]);
void hs_common_virtio_blk_backend_config_get_id(
        const hs_common_virtio_blk_backend_config_t *config, uint8_t id[20]);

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

void hs_common_virtio_blk_discard_write_zeroes_init(
        hs_common_virtio_blk_discard_write_zeroes_t *seg);
void hs_common_virtio_blk_discard_write_zeroes_set(
        hs_common_virtio_blk_discard_write_zeroes_t *seg,
        uint64_t sector, uint32_t num_sectors, bool unmap);
void hs_common_virtio_blk_discard_write_zeroes_get(
        const hs_common_virtio_blk_discard_write_zeroes_t *seg,
        uint64_t *sector, uint32_t *num_sectors, bool *unmap);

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

void hs_common_virtio_blk_req_view_init(hs_common_virtio_blk_req_view_t *view);
void hs_common_virtio_blk_req_view_set_request(hs_common_virtio_blk_req_view_t *view,
        uint32_t type, uint32_t flags, uint64_t sector, uint64_t data_len,
        uint32_t fua, uint32_t unmap, uint32_t legacy);
void hs_common_virtio_blk_req_view_get_request(const hs_common_virtio_blk_req_view_t *view,
        uint32_t *type, uint32_t *flags, uint64_t *sector, uint64_t *data_len,
        uint32_t *fua, uint32_t *unmap, uint32_t *legacy);
void hs_common_virtio_blk_req_view_set_layout(hs_common_virtio_blk_req_view_t *view,
        uint32_t data_offset, uint32_t segment_count, uint32_t data_offset_rd);
void hs_common_virtio_blk_req_view_get_layout(const hs_common_virtio_blk_req_view_t *view,
        uint32_t *data_offset, uint32_t *segment_count, uint32_t *data_offset_rd);
void hs_common_virtio_blk_req_view_set_stability(hs_common_virtio_blk_req_view_t *view,
        uint32_t stable, uint32_t writeback_snapshot);
void hs_common_virtio_blk_req_view_get_stability(const hs_common_virtio_blk_req_view_t *view,
        uint32_t *stable, uint32_t *writeback_snapshot);
void hs_common_virtio_blk_req_view_set_read_plan(hs_common_virtio_blk_req_view_t *view,
        uint32_t read_plan_index, uint32_t read_plan_count,
        uint64_t read_range_sector, uint32_t read_range_len,
        uint32_t read_range_offset, uint32_t zone_index);
void hs_common_virtio_blk_req_view_get_read_plan(const hs_common_virtio_blk_req_view_t *view,
        uint32_t *read_plan_index, uint32_t *read_plan_count,
        uint64_t *read_range_sector, uint32_t *read_range_len,
        uint32_t *read_range_offset, uint32_t *zone_index);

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

void hs_common_virtio_blk_zone_init(hs_common_virtio_blk_zone_t *zone);
void hs_common_virtio_blk_zone_set(hs_common_virtio_blk_zone_t *zone,
        uint64_t z_cap, uint64_t z_start, uint64_t z_wp,
        uint8_t z_type, uint8_t z_state);
void hs_common_virtio_blk_zone_get(const hs_common_virtio_blk_zone_t *zone,
        uint64_t *z_cap, uint64_t *z_start, uint64_t *z_wp,
        uint8_t *z_type, uint8_t *z_state);

typedef hs_common_virtio_blk_backend_result_t (*hs_common_virtio_blk_submit_callback_t)(
        hs_common_virtio_blk_t *dev,
        const hs_common_virtio_blk_req_view_t *req_view,
        uint64_t token, void *ctx);
typedef void (*hs_common_virtio_blk_get_lifetime_callback_t)(
        hs_common_virtio_blk_t *dev, uint16_t *pre_eol_info,
        uint16_t *typ_a, uint16_t *typ_b);
typedef bool (*hs_common_virtio_blk_set_cache_mode_callback_t)(
        hs_common_virtio_blk_t *dev, bool writeback);
typedef uint8_t (*hs_common_virtio_blk_zone_type_callback_t)(
        hs_common_virtio_blk_t *dev, uint32_t zone_index);
typedef void (*hs_common_virtio_blk_cancel_callback_t)(
        hs_common_virtio_blk_t *dev, uint64_t token, void *ctx);
typedef void (*hs_common_virtio_blk_poll_callback_t)(hs_common_virtio_blk_t *dev);
typedef void (*hs_common_virtio_blk_reset_callback_t)(hs_common_virtio_blk_t *dev);
typedef void (*hs_common_virtio_blk_deinit_callback_t)(hs_common_virtio_blk_t *dev);

typedef struct hs_common_virtio_blk_backend
{
    void *usr;
    const hs_common_virtio_blk_backend_config_t *config;
    hs_common_virtio_blk_submit_callback_t submit;
    hs_common_virtio_blk_get_lifetime_callback_t get_lifetime;
    hs_common_virtio_blk_set_cache_mode_callback_t set_cache_mode;
    hs_common_virtio_blk_zone_type_callback_t zone_type;
    hs_common_virtio_blk_cancel_callback_t cancel;
    hs_common_virtio_blk_poll_callback_t poll;
    hs_common_virtio_blk_reset_callback_t reset;
    hs_common_virtio_blk_deinit_callback_t deinit;
} hs_common_virtio_blk_backend_t;

void hs_common_virtio_blk_backend_init(hs_common_virtio_blk_backend_t *backend);
void hs_common_virtio_blk_backend_set_usr(hs_common_virtio_blk_backend_t *backend, void *usr);
void *hs_common_virtio_blk_backend_get_usr(const hs_common_virtio_blk_backend_t *backend);
void hs_common_virtio_blk_backend_set_config(hs_common_virtio_blk_backend_t *backend,
        const hs_common_virtio_blk_backend_config_t *config);
const hs_common_virtio_blk_backend_config_t *hs_common_virtio_blk_backend_get_config(
        const hs_common_virtio_blk_backend_t *backend);
void hs_common_virtio_blk_backend_set_request_callbacks(
        hs_common_virtio_blk_backend_t *backend,
        hs_common_virtio_blk_submit_callback_t submit,
        hs_common_virtio_blk_get_lifetime_callback_t get_lifetime);
void hs_common_virtio_blk_backend_get_request_callbacks(
        const hs_common_virtio_blk_backend_t *backend,
        hs_common_virtio_blk_submit_callback_t *submit,
        hs_common_virtio_blk_get_lifetime_callback_t *get_lifetime);
void hs_common_virtio_blk_backend_set_cache_callbacks(
        hs_common_virtio_blk_backend_t *backend,
        hs_common_virtio_blk_set_cache_mode_callback_t set_cache_mode);
void hs_common_virtio_blk_backend_get_cache_callbacks(
        const hs_common_virtio_blk_backend_t *backend,
        hs_common_virtio_blk_set_cache_mode_callback_t *set_cache_mode);
void hs_common_virtio_blk_backend_set_zoned_callbacks(
        hs_common_virtio_blk_backend_t *backend,
        hs_common_virtio_blk_zone_type_callback_t zone_type);
void hs_common_virtio_blk_backend_get_zoned_callbacks(
        const hs_common_virtio_blk_backend_t *backend,
        hs_common_virtio_blk_zone_type_callback_t *zone_type);
void hs_common_virtio_blk_backend_set_async_callbacks(
        hs_common_virtio_blk_backend_t *backend,
        hs_common_virtio_blk_cancel_callback_t cancel,
        hs_common_virtio_blk_poll_callback_t poll);
void hs_common_virtio_blk_backend_get_async_callbacks(
        const hs_common_virtio_blk_backend_t *backend,
        hs_common_virtio_blk_cancel_callback_t *cancel,
        hs_common_virtio_blk_poll_callback_t *poll);
void hs_common_virtio_blk_backend_set_lifecycle_callbacks(
        hs_common_virtio_blk_backend_t *backend,
        hs_common_virtio_blk_reset_callback_t reset,
        hs_common_virtio_blk_deinit_callback_t deinit);
void hs_common_virtio_blk_backend_get_lifecycle_callbacks(
        const hs_common_virtio_blk_backend_t *backend,
        hs_common_virtio_blk_reset_callback_t *reset,
        hs_common_virtio_blk_deinit_callback_t *deinit);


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

struct hs_common_virtio_blk_t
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
};

typedef struct hs_common_virtio_blk_runtime
{
    hs_common_virtio_guest_mem_t mem;
    hs_common_virtio_lock_t lock;
    hs_common_virtio_irq_callback_t irq;
    void *irq_usr;
    uint32_t transport_version;
} hs_common_virtio_blk_runtime_t;

void hs_common_virtio_blk_runtime_init(hs_common_virtio_blk_runtime_t *runtime);
void hs_common_virtio_blk_runtime_set_io(hs_common_virtio_blk_runtime_t *runtime,
        const hs_common_virtio_guest_mem_t *mem,
        const hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t irq, void *irq_usr);
void hs_common_virtio_blk_runtime_get_io(const hs_common_virtio_blk_runtime_t *runtime,
        hs_common_virtio_guest_mem_t *mem,
        hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t *irq, void **irq_usr);
void hs_common_virtio_blk_runtime_set_transport_version(
        hs_common_virtio_blk_runtime_t *runtime, uint32_t transport_version);
uint32_t hs_common_virtio_blk_runtime_get_transport_version(
        const hs_common_virtio_blk_runtime_t *runtime);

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
