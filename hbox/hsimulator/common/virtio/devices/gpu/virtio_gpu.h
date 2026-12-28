/***************************************************************
 * Name:      virtio_gpu.h
 * Purpose:   声明virtio-gpu设备接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_VIRTIO_DEVICE_GPU_H__
#define __HS_COMMON_VIRTIO_DEVICE_GPU_H__
#include "../../virtio.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#ifndef HS_COMMON_VIRTIO_GPU_MAX_RESOURCES
#define HS_COMMON_VIRTIO_GPU_MAX_RESOURCES 64u
#endif
#ifndef HS_COMMON_VIRTIO_GPU_MAX_BACKING_ENTRIES
#define HS_COMMON_VIRTIO_GPU_MAX_BACKING_ENTRIES 64u
#endif
#ifndef HS_COMMON_VIRTIO_GPU_MAX_CONTEXTS
#define HS_COMMON_VIRTIO_GPU_MAX_CONTEXTS 16u
#endif
#ifndef HS_COMMON_VIRTIO_GPU_MAX_CAPSETS
#define HS_COMMON_VIRTIO_GPU_MAX_CAPSETS 8u
#endif
#ifndef HS_COMMON_VIRTIO_GPU_MAX_QUEUE_SIZE
#define HS_COMMON_VIRTIO_GPU_MAX_QUEUE_SIZE 1024u
#endif
#ifndef HS_COMMON_VIRTIO_GPU_MAX_DIM
#define HS_COMMON_VIRTIO_GPU_MAX_DIM 16384u
#endif
#ifndef HS_COMMON_VIRTIO_GPU_MAX_RESOURCE_BYTES
#define HS_COMMON_VIRTIO_GPU_MAX_RESOURCE_BYTES (64u * 1024u * 1024u)
#endif
#ifndef HS_COMMON_VIRTIO_GPU_MAX_3D_CMD_SIZE
#define HS_COMMON_VIRTIO_GPU_MAX_3D_CMD_SIZE 65536u
#endif
#ifndef HS_COMMON_VIRTIO_GPU_COPY_CHUNK
#define HS_COMMON_VIRTIO_GPU_COPY_CHUNK 256u
#endif

#define HS_COMMON_VIRTIO_GPU_ROLE_CONTROL 1u
#define HS_COMMON_VIRTIO_GPU_ROLE_CURSOR 2u

#define HS_COMMON_VIRTIO_GPU_OK 0
#define HS_COMMON_VIRTIO_GPU_PENDING 0x7fffffff
#define HS_COMMON_VIRTIO_GPU_ERR_UNSPEC 0x1200
#define HS_COMMON_VIRTIO_GPU_ERR_OUT_OF_MEMORY 0x1201
#define HS_COMMON_VIRTIO_GPU_ERR_INVALID_SCANOUT_ID 0x1202
#define HS_COMMON_VIRTIO_GPU_ERR_INVALID_RESOURCE_ID 0x1203
#define HS_COMMON_VIRTIO_GPU_ERR_INVALID_CONTEXT_ID 0x1204
#define HS_COMMON_VIRTIO_GPU_ERR_INVALID_PARAMETER 0x1205

/* GPU device features */
#define HS_COMMON_VIRTIO_GPU_F_VIRGL 0u
#define HS_COMMON_VIRTIO_GPU_F_EDID 1u
#define HS_COMMON_VIRTIO_GPU_F_RESOURCE_UUID 2u
#define HS_COMMON_VIRTIO_GPU_F_RESOURCE_BLOB 3u
#define HS_COMMON_VIRTIO_GPU_F_CONTEXT_INIT 4u
#define HS_COMMON_VIRTIO_GPU_F_BLOB_ALIGNMENT 5u

/* wire command/response values */
#ifndef VIRTIO_GPU_UNDEFINED
#define VIRTIO_GPU_UNDEFINED 0
#endif
#ifndef VIRTIO_GPU_CMD_GET_DISPLAY_INFO
#define VIRTIO_GPU_CMD_GET_DISPLAY_INFO 0x0100u
#endif
#ifndef VIRTIO_GPU_CMD_RESOURCE_CREATE_2D
#define VIRTIO_GPU_CMD_RESOURCE_CREATE_2D 0x0101u
#endif
#ifndef VIRTIO_GPU_CMD_RESOURCE_UNREF
#define VIRTIO_GPU_CMD_RESOURCE_UNREF 0x0102u
#endif
#ifndef VIRTIO_GPU_CMD_SET_SCANOUT
#define VIRTIO_GPU_CMD_SET_SCANOUT 0x0103u
#endif
#ifndef VIRTIO_GPU_CMD_RESOURCE_FLUSH
#define VIRTIO_GPU_CMD_RESOURCE_FLUSH 0x0104u
#endif
#ifndef VIRTIO_GPU_CMD_TRANSFER_TO_HOST_2D
#define VIRTIO_GPU_CMD_TRANSFER_TO_HOST_2D 0x0105u
#endif
#ifndef VIRTIO_GPU_CMD_RESOURCE_ATTACH_BACKING
#define VIRTIO_GPU_CMD_RESOURCE_ATTACH_BACKING 0x0106u
#endif
#ifndef VIRTIO_GPU_CMD_RESOURCE_DETACH_BACKING
#define VIRTIO_GPU_CMD_RESOURCE_DETACH_BACKING 0x0107u
#endif
#ifndef VIRTIO_GPU_CMD_GET_CAPSET_INFO
#define VIRTIO_GPU_CMD_GET_CAPSET_INFO 0x0108u
#endif
#ifndef VIRTIO_GPU_CMD_GET_CAPSET
#define VIRTIO_GPU_CMD_GET_CAPSET 0x0109u
#endif
#ifndef VIRTIO_GPU_CMD_GET_EDID
#define VIRTIO_GPU_CMD_GET_EDID 0x010Au
#endif
#ifndef VIRTIO_GPU_CMD_RESOURCE_ASSIGN_UUID
#define VIRTIO_GPU_CMD_RESOURCE_ASSIGN_UUID 0x010Bu
#endif
#ifndef VIRTIO_GPU_CMD_RESOURCE_CREATE_BLOB
#define VIRTIO_GPU_CMD_RESOURCE_CREATE_BLOB 0x010Cu
#endif
#ifndef VIRTIO_GPU_CMD_SET_SCANOUT_BLOB
#define VIRTIO_GPU_CMD_SET_SCANOUT_BLOB 0x010Du
#endif
#ifndef VIRTIO_GPU_CMD_CTX_CREATE
#define VIRTIO_GPU_CMD_CTX_CREATE 0x0200u
#endif
#ifndef VIRTIO_GPU_CMD_CTX_DESTROY
#define VIRTIO_GPU_CMD_CTX_DESTROY 0x0201u
#endif
#ifndef VIRTIO_GPU_CMD_CTX_ATTACH_RESOURCE
#define VIRTIO_GPU_CMD_CTX_ATTACH_RESOURCE 0x0202u
#endif
#ifndef VIRTIO_GPU_CMD_CTX_DETACH_RESOURCE
#define VIRTIO_GPU_CMD_CTX_DETACH_RESOURCE 0x0203u
#endif
#ifndef VIRTIO_GPU_CMD_RESOURCE_CREATE_3D
#define VIRTIO_GPU_CMD_RESOURCE_CREATE_3D 0x0204u
#endif
#ifndef VIRTIO_GPU_CMD_TRANSFER_TO_HOST_3D
#define VIRTIO_GPU_CMD_TRANSFER_TO_HOST_3D 0x0205u
#endif
#ifndef VIRTIO_GPU_CMD_TRANSFER_FROM_HOST_3D
#define VIRTIO_GPU_CMD_TRANSFER_FROM_HOST_3D 0x0206u
#endif
#ifndef VIRTIO_GPU_CMD_SUBMIT_3D
#define VIRTIO_GPU_CMD_SUBMIT_3D 0x0207u
#endif
#ifndef VIRTIO_GPU_CMD_RESOURCE_MAP_BLOB
#define VIRTIO_GPU_CMD_RESOURCE_MAP_BLOB 0x0208u
#endif
#ifndef VIRTIO_GPU_CMD_RESOURCE_UNMAP_BLOB
#define VIRTIO_GPU_CMD_RESOURCE_UNMAP_BLOB 0x0209u
#endif
#ifndef VIRTIO_GPU_CMD_UPDATE_CURSOR
#define VIRTIO_GPU_CMD_UPDATE_CURSOR 0x0300u
#endif
#ifndef VIRTIO_GPU_CMD_MOVE_CURSOR
#define VIRTIO_GPU_CMD_MOVE_CURSOR 0x0301u
#endif
#ifndef VIRTIO_GPU_RESP_OK_NODATA
#define VIRTIO_GPU_RESP_OK_NODATA 0x1100u
#endif
#ifndef VIRTIO_GPU_RESP_OK_DISPLAY_INFO
#define VIRTIO_GPU_RESP_OK_DISPLAY_INFO 0x1101u
#endif
#ifndef VIRTIO_GPU_RESP_OK_CAPSET_INFO
#define VIRTIO_GPU_RESP_OK_CAPSET_INFO 0x1102u
#endif
#ifndef VIRTIO_GPU_RESP_OK_CAPSET
#define VIRTIO_GPU_RESP_OK_CAPSET 0x1103u
#endif
#ifndef VIRTIO_GPU_RESP_OK_EDID
#define VIRTIO_GPU_RESP_OK_EDID 0x1104u
#endif
#ifndef VIRTIO_GPU_RESP_OK_RESOURCE_UUID
#define VIRTIO_GPU_RESP_OK_RESOURCE_UUID 0x1105u
#endif
#ifndef VIRTIO_GPU_RESP_OK_MAP_INFO
#define VIRTIO_GPU_RESP_OK_MAP_INFO 0x1106u
#endif

#ifndef VIRTIO_GPU_FLAG_FENCE
#define VIRTIO_GPU_FLAG_FENCE (1u << 0)
#endif
#ifndef VIRTIO_GPU_FLAG_INFO_RING_IDX
#define VIRTIO_GPU_FLAG_INFO_RING_IDX (1u << 1)
#endif
#ifndef VIRTIO_GPU_MAX_SCANOUTS
#define VIRTIO_GPU_MAX_SCANOUTS 16u
#endif
#ifndef VIRTIO_GPU_CONTEXT_INIT_CAPSET_ID_MASK
#define VIRTIO_GPU_CONTEXT_INIT_CAPSET_ID_MASK 0x000000ffu
#endif
#ifndef VIRTIO_GPU_EVENT_DISPLAY
#define VIRTIO_GPU_EVENT_DISPLAY (1u << 0)
#endif

#define VIRTIO_GPU_CAPSET_VIRGL 1u
#define VIRTIO_GPU_CAPSET_VIRGL2 2u
#define VIRTIO_GPU_CAPSET_GFXSTREAM 3u
#define VIRTIO_GPU_CAPSET_VENUS 4u
#define VIRTIO_GPU_CAPSET_CROSS_DOMAIN 5u

#define VIRTIO_GPU_SHM_ID_UNDEFINED 0u
#define VIRTIO_GPU_SHM_ID_HOST_VISIBLE 1u

#define VIRTIO_GPU_BLOB_MEM_GUEST 0x0001u
#define VIRTIO_GPU_BLOB_MEM_HOST3D 0x0002u
#define VIRTIO_GPU_BLOB_MEM_HOST3D_GUEST 0x0003u
#define VIRTIO_GPU_BLOB_FLAG_USE_MAPPABLE 0x0001u
#define VIRTIO_GPU_BLOB_FLAG_USE_SHAREABLE 0x0002u
#define VIRTIO_GPU_BLOB_FLAG_USE_CROSS_DEVICE 0x0004u
#define VIRTIO_GPU_RESOURCE_FLAG_Y_0_TOP (1u << 0)

#define VIRTIO_GPU_MAP_CACHE_MASK 0x0fu
#define VIRTIO_GPU_MAP_CACHE_NONE 0x00u
#define VIRTIO_GPU_MAP_CACHE_CACHED 0x01u
#define VIRTIO_GPU_MAP_CACHE_UNCACHED 0x02u
#define VIRTIO_GPU_MAP_CACHE_WC 0x03u

typedef struct hs_common_virtio_gpu_cursor_pos
{
    uint32_t scanout_id, x, y;
} hs_common_virtio_gpu_cursor_pos_t;

typedef struct hs_common_virtio_gpu_rect
{
    uint32_t x, y, width, height;
} hs_common_virtio_gpu_rect_t;

typedef struct hs_common_virtio_gpu_mem_entry
{
    uint64_t addr;
    uint32_t length;
} hs_common_virtio_gpu_mem_entry_t;

typedef struct hs_common_virtio_gpu_resource_create_3d
{
    uint32_t resource_id, target, format, bind, width, height, depth;
    uint32_t array_size, last_level, nr_samples, flags;
} hs_common_virtio_gpu_resource_create_3d_t;

typedef struct hs_common_virtio_gpu_transfer_host_3d
{
    uint32_t x, y, z, w, h, d;
    uint64_t offset;
    uint32_t resource_id, level, stride, layer_stride;
} hs_common_virtio_gpu_transfer_host_3d_t;

typedef struct hs_common_virtio_gpu_scanout_cfg
{
    uint32_t x, y, width, height;
    uint32_t resource_id;
    uint32_t enabled;
} hs_common_virtio_gpu_scanout_cfg_t;

typedef struct hs_common_virtio_gpu_caps
{
    uint32_t virgl : 1;
    uint32_t edid : 1;
    uint32_t resource_uuid : 1;
    uint32_t resource_blob : 1;
    uint32_t context_init : 1;
    uint32_t blob_alignment_valid : 1;
    uint32_t has_host_visible_shm : 1;
    uint32_t reserved : 25;
    uint32_t num_scanouts;
    uint32_t num_capsets;
    uint32_t blob_alignment;
    uint32_t max_capset_size;
    uint64_t host_visible_shm_size;
} hs_common_virtio_gpu_caps_t;

typedef struct hs_common_virtio_gpu_t hs_common_virtio_gpu_t;
typedef struct hs_common_virtio_gpu_backend
{
    void *usr;
    hs_common_virtio_gpu_caps_t caps;
    uint32_t queue_size;
    uint32_t max_resources;
    uint32_t max_backing_entries;
    uint32_t max_contexts;

    int (*get_caps)(hs_common_virtio_gpu_t *dev, hs_common_virtio_gpu_caps_t *caps);
    int (*get_shm_region)(hs_common_virtio_gpu_t *dev, uint32_t shmid, uint64_t *base, uint64_t *length);

    int (*get_display_info)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx, uint32_t scanout_id,
                            hs_common_virtio_gpu_scanout_cfg_t *info);
    int (*get_edid)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx, uint32_t scanout_id,
                    uint8_t edid[1024], uint32_t *size);
    int (*set_scanout)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx, uint32_t scanout_id,
                       const hs_common_virtio_gpu_scanout_cfg_t *cfg, uint32_t format,
                       const uint32_t strides[4], const uint32_t offsets[4], uint64_t blob_size);
    int (*flush)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx, uint32_t resource_id,
                 const hs_common_virtio_gpu_rect_t *rect);
    int (*cursor_update)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx,
                         const hs_common_virtio_gpu_cursor_pos_t *pos,
                         uint32_t resource_id, uint32_t hot_x, uint32_t hot_y);
    int (*cursor_move)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx,
                       const hs_common_virtio_gpu_cursor_pos_t *pos);

    int (*resource_create_2d)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx, uint32_t resource_id,
                              uint32_t format, uint32_t width, uint32_t height);
    int (*resource_unref)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx, uint32_t resource_id,
                          int is_blob, int is_3d);
    int (*resource_attach_backing)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx, uint32_t resource_id,
                                   const hs_common_virtio_gpu_mem_entry_t *entries, uint32_t nr_entries);
    int (*resource_detach_backing)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx, uint32_t resource_id);
    int (*resource_write)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx, uint32_t resource_id,
                          uint64_t offset, const uint8_t *data, uint32_t len);
    int (*resource_read)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx, uint32_t resource_id,
                         uint64_t offset, uint8_t *data, uint32_t len);

    int (*resource_create_blob)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx, uint32_t resource_id,
                                uint32_t blob_mem, uint32_t blob_flags, uint64_t blob_id, uint64_t size);
    int (*resource_uuid)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx, uint32_t resource_id, uint8_t uuid[16]);
    int (*map_blob)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx, uint32_t resource_id, uint64_t offset,
                    uint32_t *map_info);
    int (*unmap_blob)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx, uint32_t resource_id);
    int (*get_capset_info)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx, uint32_t index,
                           uint32_t *capset_id, uint32_t *max_version, uint32_t *max_size);
    int (*read_capset)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx, uint32_t capset_id,
                       uint32_t version, uint32_t offset, uint8_t *buf, uint32_t len, uint32_t *copied);

    int (*ctx_create)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx, uint32_t ctx_id,
                      uint32_t context_init, const char *debug_name);
    int (*ctx_destroy)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx, uint32_t ctx_id);
    int (*ctx_attach_resource)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx, uint32_t ctx_id, uint32_t resource_id);
    int (*ctx_detach_resource)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx, uint32_t ctx_id, uint32_t resource_id);
    int (*resource_create_3d)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx, uint32_t resource_id,
                              const hs_common_virtio_gpu_resource_create_3d_t *args);
    int (*transfer_3d)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx, const hs_common_virtio_guest_mem_t *mem,
                       uint32_t ctx_id, uint32_t resource_id,
                       const hs_common_virtio_gpu_transfer_host_3d_t *args, int to_host);
    int (*submit_3d)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx, uint32_t ctx_id,
                     const uint8_t *cmd, uint32_t size);

    int (*poll_completions)(hs_common_virtio_gpu_t *dev,
            void (*cb)(hs_common_virtio_gpu_t *dev, uint64_t token, void *req_ctx, int status),
            hs_common_virtio_gpu_t *poll_ctx, uint32_t max);
    int (*poll_events)(hs_common_virtio_gpu_t *dev, void (*event_cb)(hs_common_virtio_gpu_t *dev, uint32_t event_mask),
                       hs_common_virtio_gpu_t *poll_ctx);

    void (*cancel)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx);
    void (*reset)(hs_common_virtio_gpu_t *dev);
} hs_common_virtio_gpu_backend_t;

typedef struct hs_common_virtio_gpu_slot hs_common_virtio_gpu_slot_t;

/* 规范线上消息结构（little-endian，显式布局） */
struct virtio_gpu_ctrl_hdr
{
    uint32_t type;
    uint32_t flags;
    uint64_t fence_id;
    uint32_t ctx_id;
    uint8_t ring_idx;
    uint8_t padding[3];
};
struct virtio_gpu_rect { uint32_t x, y, width, height; };
struct virtio_gpu_cursor_pos { uint32_t scanout_id, x, y, padding; };
struct virtio_gpu_update_cursor
{
    struct virtio_gpu_ctrl_hdr hdr;
    struct virtio_gpu_cursor_pos pos;
    uint32_t resource_id, hot_x, hot_y, padding;
};
struct virtio_gpu_resource_create_2d
{
    struct virtio_gpu_ctrl_hdr hdr;
    uint32_t resource_id, format, width, height;
};
struct virtio_gpu_resource_unref
{
    struct virtio_gpu_ctrl_hdr hdr;
    uint32_t resource_id, padding;
};
struct virtio_gpu_set_scanout
{
    struct virtio_gpu_ctrl_hdr hdr;
    struct virtio_gpu_rect r;
    uint32_t scanout_id, resource_id;
};
struct virtio_gpu_resource_flush
{
    struct virtio_gpu_ctrl_hdr hdr;
    struct virtio_gpu_rect r;
    uint32_t resource_id, padding;
};
struct virtio_gpu_transfer_to_host_2d
{
    struct virtio_gpu_ctrl_hdr hdr;
    struct virtio_gpu_rect r;
    uint64_t offset;
    uint32_t resource_id, padding;
};
struct virtio_gpu_resource_attach_backing
{
    struct virtio_gpu_ctrl_hdr hdr;
    uint32_t resource_id, nr_entries;
};
struct virtio_gpu_mem_entry
{
    uint64_t addr;
    uint32_t length, padding;
};
struct virtio_gpu_resource_detach_backing
{
    struct virtio_gpu_ctrl_hdr hdr;
    uint32_t resource_id, padding;
};
struct virtio_gpu_display_one
{
    struct virtio_gpu_rect r;
    uint32_t enabled, flags;
};
struct virtio_gpu_resp_display_info
{
    struct virtio_gpu_ctrl_hdr hdr;
    struct virtio_gpu_display_one pmodes[VIRTIO_GPU_MAX_SCANOUTS];
};
struct virtio_gpu_get_edid
{
    struct virtio_gpu_ctrl_hdr hdr;
    uint32_t scanout, padding;
};
struct virtio_gpu_resp_edid
{
    struct virtio_gpu_ctrl_hdr hdr;
    uint32_t size, padding;
    uint8_t edid[1024];
};
struct virtio_gpu_get_capset_info
{
    struct virtio_gpu_ctrl_hdr hdr;
    uint32_t capset_index, padding;
};
struct virtio_gpu_resp_capset_info
{
    struct virtio_gpu_ctrl_hdr hdr;
    uint32_t capset_id, capset_max_version, capset_max_size, padding;
};
struct virtio_gpu_get_capset
{
    struct virtio_gpu_ctrl_hdr hdr;
    uint32_t capset_id, capset_version;
};
struct virtio_gpu_resource_assign_uuid
{
    struct virtio_gpu_ctrl_hdr hdr;
    uint32_t resource_id, padding;
};
struct virtio_gpu_resp_resource_uuid
{
    struct virtio_gpu_ctrl_hdr hdr;
    uint8_t uuid[16];
};
struct virtio_gpu_resource_create_blob
{
    struct virtio_gpu_ctrl_hdr hdr;
    uint32_t resource_id, blob_mem, blob_flags, nr_entries;
    uint64_t blob_id, size;
};
struct virtio_gpu_set_scanout_blob
{
    struct virtio_gpu_ctrl_hdr hdr;
    struct virtio_gpu_rect r;
    uint32_t scanout_id, resource_id;
    uint32_t width, height, format, padding;
    uint32_t strides[4];
    uint32_t offsets[4];
};
struct virtio_gpu_resource_map_blob
{
    struct virtio_gpu_ctrl_hdr hdr;
    uint32_t resource_id, padding;
    uint64_t offset;
};
struct virtio_gpu_resp_map_info
{
    struct virtio_gpu_ctrl_hdr hdr;
    uint32_t map_info, padding;
};
struct virtio_gpu_resource_unmap_blob
{
    struct virtio_gpu_ctrl_hdr hdr;
    uint32_t resource_id, padding;
};
struct virtio_gpu_box { uint32_t x, y, z, w, h, d; };
struct virtio_gpu_resource_create_3d
{
    struct virtio_gpu_ctrl_hdr hdr;
    uint32_t resource_id, target, format, bind;
    uint32_t width, height, depth, array_size;
    uint32_t last_level, nr_samples, flags, padding;
};
struct virtio_gpu_ctx_create
{
    struct virtio_gpu_ctrl_hdr hdr;
    uint32_t nlen, context_init;
    char debug_name[64];
};
struct virtio_gpu_ctx_destroy { struct virtio_gpu_ctrl_hdr hdr; };
struct virtio_gpu_ctx_resource
{
    struct virtio_gpu_ctrl_hdr hdr;
    uint32_t resource_id, padding;
};
struct virtio_gpu_transfer_host_3d
{
    struct virtio_gpu_ctrl_hdr hdr;
    struct virtio_gpu_box box;
    uint64_t offset;
    uint32_t resource_id, level, stride, layer_stride;
};
struct virtio_gpu_cmd_submit
{
    struct virtio_gpu_ctrl_hdr hdr;
    uint32_t size, padding;
};

typedef struct hs_common_virtio_gpu_resource
{
    uint32_t used : 1;
    uint32_t mapped : 1;
    uint32_t uuid_valid : 1;
    uint32_t reserved_bits : 29;
    uint32_t resource_id;
    uint32_t kind; /* 1=2D,2=3D,3=BLOB */
    uint32_t format, width, height;
    uint32_t blob_mem, blob_flags;
    uint64_t blob_id, size;
    uint32_t backing_count;
    uint64_t backing_total;
    hs_common_virtio_gpu_mem_entry_t backing[HS_COMMON_VIRTIO_GPU_MAX_BACKING_ENTRIES];
    uint64_t mapped_offset;
    uint8_t uuid[16];
} hs_common_virtio_gpu_resource_t;

typedef struct hs_common_virtio_gpu_context
{
    uint32_t used;
    uint32_t ctx_id;
    uint32_t context_init;
} hs_common_virtio_gpu_context_t;

typedef struct hs_common_virtio_gpu_scanout_state
{
    uint32_t enabled;
    uint32_t resource_id;
    uint32_t x, y, width, height;
    uint32_t format;
    uint32_t strides[4];
    uint32_t offsets[4];
    uint64_t blob_size;
} hs_common_virtio_gpu_scanout_state_t;

typedef struct hs_common_virtio_gpu_capset_cache
{
    uint32_t valid;
    uint32_t capset_id;
    uint32_t max_version;
    uint32_t max_size;
} hs_common_virtio_gpu_capset_cache_t;

struct hs_common_virtio_gpu_slot
{
    hs_common_virtio_gpu_t *dev;
    hs_common_virtio_chain_t chain;
    uint64_t token;
    uint32_t qidx;
    uint32_t in_use : 1;
    uint32_t pending : 1;
    uint32_t completion_ready : 1;
    uint32_t has_write : 1;
    uint32_t reserved_bits : 28;
    int completion_status;
    uint32_t op;
    uint32_t req_type;
    uint32_t req_flags;
    uint64_t fence_id;
    uint32_t req_ctx_id;
    uint8_t ring_idx;
    uint32_t scanout_id;
    uint32_t resource_id;
    uint32_t format, width, height;
    hs_common_virtio_gpu_scanout_cfg_t scanout_cfg;
    uint32_t scanout_format;
    uint32_t strides[4];
    uint32_t offsets[4];
    uint64_t blob_size;
    hs_common_virtio_gpu_rect_t rect;
    hs_common_virtio_gpu_cursor_pos_t pos;
    uint32_t hot_x, hot_y;
    uint32_t capset_index;
    uint32_t capset_id;
    uint32_t capset_version;
    uint32_t capset_max_version;
    uint32_t capset_max_size;
    uint32_t map_info;
    uint32_t reset_session;
    uint32_t blob_mem, blob_flags;
    uint64_t blob_id;
    uint32_t nr_entries;
    hs_common_virtio_gpu_mem_entry_t entries[HS_COMMON_VIRTIO_GPU_MAX_BACKING_ENTRIES];
    uint8_t uuid[16];
    uint8_t edid[1024];
    uint32_t edid_size;
    char debug_name[65];
    uint32_t context_init;
    hs_common_virtio_gpu_resource_create_3d_t args3d;
    hs_common_virtio_gpu_transfer_host_3d_t transfer;
    uint32_t to_host;
    uint32_t submit_size;
    uint8_t submit_cmd[HS_COMMON_VIRTIO_GPU_MAX_3D_CMD_SIZE];
    /* resource_unref stepper */
    uint32_t unref_phase;
    uint32_t unref_scanout;
    uint32_t unref_is_blob;
    uint32_t unref_is_3d;
};

struct hs_common_virtio_gpu_t
{
    hs_common_virtio_device_t base;
    hs_common_virtio_mmio_t mmio;
    hs_common_virtio_device_ops_t ops;
    const hs_common_virtio_gpu_backend_t *backend;
    hs_common_virtio_gpu_caps_t caps;
    uint32_t num_scanouts;
    uint32_t num_capsets;
    uint32_t blob_alignment;
    uint32_t max_capset_size;
    uint32_t max_resources;
    uint32_t max_backing_entries;
    uint32_t max_contexts;
    uint32_t queue_size;
    hs_common_virtio_gpu_resource_t resources[HS_COMMON_VIRTIO_GPU_MAX_RESOURCES];
    hs_common_virtio_gpu_context_t contexts[HS_COMMON_VIRTIO_GPU_MAX_CONTEXTS];
    hs_common_virtio_gpu_scanout_state_t scanouts[VIRTIO_GPU_MAX_SCANOUTS];
    hs_common_virtio_gpu_capset_cache_t capsets[HS_COMMON_VIRTIO_GPU_MAX_CAPSETS];
    hs_common_virtio_gpu_slot_t slots[2];
    uint8_t copy_chunk[HS_COMMON_VIRTIO_GPU_COPY_CHUNK];
    uint64_t next_token;
    uint32_t pending_events;
    uint32_t deferred_display_event : 1;
    uint32_t reserved_flags : 31;
};

typedef struct hs_common_virtio_gpu_runtime
{
    hs_common_virtio_guest_mem_t mem;
    hs_common_virtio_lock_t lock;
    hs_common_virtio_irq_callback_t irq;
    void *irq_usr;
    uint32_t transport_version;
} hs_common_virtio_gpu_runtime_t;

size_t hs_common_virtio_gpu_get_size(void);
hs_common_virtio_error_t hs_common_virtio_gpu_init(hs_common_virtio_gpu_t *dev,
        const hs_common_virtio_gpu_backend_t *backend,
        const hs_common_virtio_gpu_runtime_t *runtime);
void hs_common_virtio_gpu_deinit(hs_common_virtio_gpu_t *dev);
hs_common_virtio_error_t hs_common_virtio_gpu_loop(hs_common_virtio_gpu_t *dev);

void hs_common_virtio_gpu_event_display_set(hs_common_virtio_gpu_t *dev);
void hs_common_virtio_gpu_event_display_set_locked(hs_common_virtio_gpu_t *dev);

hs_common_virtio_error_t hs_common_virtio_gpu_guest_read_locked(
        hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx,
        uint64_t addr, uint8_t *buf, size_t len);
hs_common_virtio_error_t hs_common_virtio_gpu_guest_write_locked(
        hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx,
        uint64_t addr, const uint8_t *buf, size_t len);

/* 公开运行时/后端/协议结构辅助函数 */
void hs_common_virtio_gpu_runtime_init(hs_common_virtio_gpu_runtime_t *runtime);
void hs_common_virtio_gpu_runtime_set_io(hs_common_virtio_gpu_runtime_t *runtime,
        const hs_common_virtio_guest_mem_t *mem,
        const hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t irq, void *irq_usr);
void hs_common_virtio_gpu_runtime_get_io(const hs_common_virtio_gpu_runtime_t *runtime,
        hs_common_virtio_guest_mem_t *mem,
        hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t *irq, void **irq_usr);
void hs_common_virtio_gpu_runtime_set_transport_version(
        hs_common_virtio_gpu_runtime_t *runtime, uint32_t transport_version);
uint32_t hs_common_virtio_gpu_runtime_get_transport_version(
        const hs_common_virtio_gpu_runtime_t *runtime);

void hs_common_virtio_gpu_backend_init(hs_common_virtio_gpu_backend_t *backend);
void hs_common_virtio_gpu_backend_set_usr(hs_common_virtio_gpu_backend_t *backend,
        void *usr);
void *hs_common_virtio_gpu_backend_get_usr(
        const hs_common_virtio_gpu_backend_t *backend);
void hs_common_virtio_gpu_virtio_gpu_ctrl_hdr_init(struct virtio_gpu_ctrl_hdr *msg);
void hs_common_virtio_gpu_virtio_gpu_rect_init(struct virtio_gpu_rect *msg);
void hs_common_virtio_gpu_virtio_gpu_cursor_pos_init(struct virtio_gpu_cursor_pos *msg);
void hs_common_virtio_gpu_virtio_gpu_update_cursor_init(struct virtio_gpu_update_cursor *msg);
void hs_common_virtio_gpu_virtio_gpu_resource_create_2d_init(struct virtio_gpu_resource_create_2d *msg);
void hs_common_virtio_gpu_virtio_gpu_resource_unref_init(struct virtio_gpu_resource_unref *msg);
void hs_common_virtio_gpu_virtio_gpu_set_scanout_init(struct virtio_gpu_set_scanout *msg);
void hs_common_virtio_gpu_virtio_gpu_resource_flush_init(struct virtio_gpu_resource_flush *msg);
void hs_common_virtio_gpu_virtio_gpu_transfer_to_host_2d_init(struct virtio_gpu_transfer_to_host_2d *msg);
void hs_common_virtio_gpu_virtio_gpu_resource_attach_backing_init(struct virtio_gpu_resource_attach_backing *msg);
void hs_common_virtio_gpu_virtio_gpu_mem_entry_init(struct virtio_gpu_mem_entry *msg);
void hs_common_virtio_gpu_virtio_gpu_resource_detach_backing_init(struct virtio_gpu_resource_detach_backing *msg);
void hs_common_virtio_gpu_virtio_gpu_display_one_init(struct virtio_gpu_display_one *msg);
void hs_common_virtio_gpu_virtio_gpu_resp_display_info_init(struct virtio_gpu_resp_display_info *msg);
void hs_common_virtio_gpu_virtio_gpu_get_edid_init(struct virtio_gpu_get_edid *msg);
void hs_common_virtio_gpu_virtio_gpu_resp_edid_init(struct virtio_gpu_resp_edid *msg);
void hs_common_virtio_gpu_virtio_gpu_get_capset_info_init(struct virtio_gpu_get_capset_info *msg);
void hs_common_virtio_gpu_virtio_gpu_resp_capset_info_init(struct virtio_gpu_resp_capset_info *msg);
void hs_common_virtio_gpu_virtio_gpu_get_capset_init(struct virtio_gpu_get_capset *msg);
void hs_common_virtio_gpu_virtio_gpu_resource_assign_uuid_init(struct virtio_gpu_resource_assign_uuid *msg);
void hs_common_virtio_gpu_virtio_gpu_resp_resource_uuid_init(struct virtio_gpu_resp_resource_uuid *msg);
void hs_common_virtio_gpu_virtio_gpu_resource_create_blob_init(struct virtio_gpu_resource_create_blob *msg);
void hs_common_virtio_gpu_virtio_gpu_set_scanout_blob_init(struct virtio_gpu_set_scanout_blob *msg);
void hs_common_virtio_gpu_virtio_gpu_resource_map_blob_init(struct virtio_gpu_resource_map_blob *msg);
void hs_common_virtio_gpu_virtio_gpu_resp_map_info_init(struct virtio_gpu_resp_map_info *msg);
void hs_common_virtio_gpu_virtio_gpu_resource_unmap_blob_init(struct virtio_gpu_resource_unmap_blob *msg);
void hs_common_virtio_gpu_virtio_gpu_box_init(struct virtio_gpu_box *msg);
void hs_common_virtio_gpu_virtio_gpu_resource_create_3d_init(struct virtio_gpu_resource_create_3d *msg);
void hs_common_virtio_gpu_virtio_gpu_ctx_create_init(struct virtio_gpu_ctx_create *msg);
void hs_common_virtio_gpu_virtio_gpu_ctx_destroy_init(struct virtio_gpu_ctx_destroy *msg);
void hs_common_virtio_gpu_virtio_gpu_ctx_resource_init(struct virtio_gpu_ctx_resource *msg);
void hs_common_virtio_gpu_virtio_gpu_transfer_host_3d_init(struct virtio_gpu_transfer_host_3d *msg);
void hs_common_virtio_gpu_virtio_gpu_cmd_submit_init(struct virtio_gpu_cmd_submit *msg);

void hs_common_virtio_gpu_cursor_pos_init(hs_common_virtio_gpu_cursor_pos_t *pos);
void hs_common_virtio_gpu_cursor_pos_set(hs_common_virtio_gpu_cursor_pos_t *pos,
        uint32_t scanout_id, uint32_t x, uint32_t y);
void hs_common_virtio_gpu_cursor_pos_get(const hs_common_virtio_gpu_cursor_pos_t *pos,
        uint32_t *scanout_id, uint32_t *x, uint32_t *y);

void hs_common_virtio_gpu_rect_init(hs_common_virtio_gpu_rect_t *rect);
void hs_common_virtio_gpu_rect_set(hs_common_virtio_gpu_rect_t *rect,
        uint32_t x, uint32_t y, uint32_t width, uint32_t height);
void hs_common_virtio_gpu_rect_get(const hs_common_virtio_gpu_rect_t *rect,
        uint32_t *x, uint32_t *y, uint32_t *width, uint32_t *height);

void hs_common_virtio_gpu_mem_entry_init(hs_common_virtio_gpu_mem_entry_t *entry);
void hs_common_virtio_gpu_mem_entry_set(hs_common_virtio_gpu_mem_entry_t *entry,
        uint64_t addr, uint32_t length);
void hs_common_virtio_gpu_mem_entry_get(const hs_common_virtio_gpu_mem_entry_t *entry,
        uint64_t *addr, uint32_t *length);

void hs_common_virtio_gpu_resource_create_3d_init(
        hs_common_virtio_gpu_resource_create_3d_t *args);
void hs_common_virtio_gpu_resource_create_3d_set_identity(
        hs_common_virtio_gpu_resource_create_3d_t *args,
        uint32_t resource_id, uint32_t target, uint32_t format, uint32_t bind);
void hs_common_virtio_gpu_resource_create_3d_get_identity(
        const hs_common_virtio_gpu_resource_create_3d_t *args,
        uint32_t *resource_id, uint32_t *target, uint32_t *format, uint32_t *bind);
void hs_common_virtio_gpu_resource_create_3d_set_geometry(
        hs_common_virtio_gpu_resource_create_3d_t *args,
        uint32_t width, uint32_t height, uint32_t depth, uint32_t array_size);
void hs_common_virtio_gpu_resource_create_3d_get_geometry(
        const hs_common_virtio_gpu_resource_create_3d_t *args,
        uint32_t *width, uint32_t *height, uint32_t *depth, uint32_t *array_size);
void hs_common_virtio_gpu_resource_create_3d_set_sampling(
        hs_common_virtio_gpu_resource_create_3d_t *args,
        uint32_t last_level, uint32_t nr_samples, uint32_t flags);
void hs_common_virtio_gpu_resource_create_3d_get_sampling(
        const hs_common_virtio_gpu_resource_create_3d_t *args,
        uint32_t *last_level, uint32_t *nr_samples, uint32_t *flags);

void hs_common_virtio_gpu_transfer_host_3d_init(
        hs_common_virtio_gpu_transfer_host_3d_t *args);
void hs_common_virtio_gpu_transfer_host_3d_set_box(
        hs_common_virtio_gpu_transfer_host_3d_t *args,
        uint32_t x, uint32_t y, uint32_t z, uint32_t w, uint32_t h, uint32_t d);
void hs_common_virtio_gpu_transfer_host_3d_get_box(
        const hs_common_virtio_gpu_transfer_host_3d_t *args,
        uint32_t *x, uint32_t *y, uint32_t *z, uint32_t *w, uint32_t *h, uint32_t *d);
void hs_common_virtio_gpu_transfer_host_3d_set_buffer(
        hs_common_virtio_gpu_transfer_host_3d_t *args,
        uint64_t offset, uint32_t resource_id, uint32_t level,
        uint32_t stride, uint32_t layer_stride);
void hs_common_virtio_gpu_transfer_host_3d_get_buffer(
        const hs_common_virtio_gpu_transfer_host_3d_t *args,
        uint64_t *offset, uint32_t *resource_id, uint32_t *level,
        uint32_t *stride, uint32_t *layer_stride);

void hs_common_virtio_gpu_scanout_cfg_init(hs_common_virtio_gpu_scanout_cfg_t *cfg);
void hs_common_virtio_gpu_scanout_cfg_set_rect(
        hs_common_virtio_gpu_scanout_cfg_t *cfg,
        uint32_t x, uint32_t y, uint32_t width, uint32_t height);
void hs_common_virtio_gpu_scanout_cfg_get_rect(
        const hs_common_virtio_gpu_scanout_cfg_t *cfg,
        uint32_t *x, uint32_t *y, uint32_t *width, uint32_t *height);
void hs_common_virtio_gpu_scanout_cfg_set_target(
        hs_common_virtio_gpu_scanout_cfg_t *cfg,
        uint32_t resource_id, uint32_t enabled);
void hs_common_virtio_gpu_scanout_cfg_get_target(
        const hs_common_virtio_gpu_scanout_cfg_t *cfg,
        uint32_t *resource_id, uint32_t *enabled);

void hs_common_virtio_gpu_caps_init(hs_common_virtio_gpu_caps_t *caps);
void hs_common_virtio_gpu_caps_set_features(hs_common_virtio_gpu_caps_t *caps,
        bool virgl, bool edid, bool resource_uuid, bool resource_blob,
        bool context_init, bool blob_alignment_valid, bool has_host_visible_shm);
void hs_common_virtio_gpu_caps_get_features(const hs_common_virtio_gpu_caps_t *caps,
        bool *virgl, bool *edid, bool *resource_uuid, bool *resource_blob,
        bool *context_init, bool *blob_alignment_valid, bool *has_host_visible_shm);
void hs_common_virtio_gpu_caps_set_config(hs_common_virtio_gpu_caps_t *caps,
        uint32_t num_scanouts, uint32_t num_capsets, uint32_t blob_alignment,
        uint32_t max_capset_size, uint64_t host_visible_shm_size);
void hs_common_virtio_gpu_caps_get_config(const hs_common_virtio_gpu_caps_t *caps,
        uint32_t *num_scanouts, uint32_t *num_capsets, uint32_t *blob_alignment,
        uint32_t *max_capset_size, uint64_t *host_visible_shm_size);

void hs_common_virtio_gpu_backend_set_caps_display(
        hs_common_virtio_gpu_backend_t *backend,
        const hs_common_virtio_gpu_caps_t *caps,
        uint32_t queue_size, uint32_t max_resources,
        uint32_t max_backing_entries, uint32_t max_contexts,
        int (*get_caps)(hs_common_virtio_gpu_t *dev, hs_common_virtio_gpu_caps_t *caps),
        int (*get_shm_region)(hs_common_virtio_gpu_t *dev, uint32_t shmid,
                uint64_t *base, uint64_t *length),
        int (*get_display_info)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx,
                uint32_t scanout_id, hs_common_virtio_gpu_scanout_cfg_t *info),
        int (*get_edid)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx,
                uint32_t scanout_id, uint8_t edid[1024], uint32_t *size),
        int (*get_capset_info)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx,
                uint32_t index, uint32_t *capset_id, uint32_t *max_version,
                uint32_t *max_size),
        int (*read_capset)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx,
                uint32_t capset_id, uint32_t version, uint32_t offset,
                uint8_t *buf, uint32_t len, uint32_t *copied));
void hs_common_virtio_gpu_backend_get_caps_display(
        const hs_common_virtio_gpu_backend_t *backend,
        hs_common_virtio_gpu_caps_t *caps,
        uint32_t *queue_size, uint32_t *max_resources,
        uint32_t *max_backing_entries, uint32_t *max_contexts,
        int (**get_caps)(hs_common_virtio_gpu_t *dev, hs_common_virtio_gpu_caps_t *caps),
        int (**get_shm_region)(hs_common_virtio_gpu_t *dev, uint32_t shmid,
                uint64_t *base, uint64_t *length),
        int (**get_display_info)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx,
                uint32_t scanout_id, hs_common_virtio_gpu_scanout_cfg_t *info),
        int (**get_edid)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx,
                uint32_t scanout_id, uint8_t edid[1024], uint32_t *size),
        int (**get_capset_info)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx,
                uint32_t index, uint32_t *capset_id, uint32_t *max_version,
                uint32_t *max_size),
        int (**read_capset)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx,
                uint32_t capset_id, uint32_t version, uint32_t offset,
                uint8_t *buf, uint32_t len, uint32_t *copied));
void hs_common_virtio_gpu_backend_set_scanout_cursor(
        hs_common_virtio_gpu_backend_t *backend,
        int (*set_scanout)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx,
                uint32_t scanout_id, const hs_common_virtio_gpu_scanout_cfg_t *cfg,
                uint32_t format, const uint32_t strides[4], const uint32_t offsets[4],
                uint64_t blob_size),
        int (*flush)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx,
                uint32_t resource_id, const hs_common_virtio_gpu_rect_t *rect),
        int (*cursor_update)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx,
                const hs_common_virtio_gpu_cursor_pos_t *pos,
                uint32_t resource_id, uint32_t hot_x, uint32_t hot_y),
        int (*cursor_move)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx,
                const hs_common_virtio_gpu_cursor_pos_t *pos));
void hs_common_virtio_gpu_backend_get_scanout_cursor(
        const hs_common_virtio_gpu_backend_t *backend,
        int (**set_scanout)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx,
                uint32_t scanout_id, const hs_common_virtio_gpu_scanout_cfg_t *cfg,
                uint32_t format, const uint32_t strides[4], const uint32_t offsets[4],
                uint64_t blob_size),
        int (**flush)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx,
                uint32_t resource_id, const hs_common_virtio_gpu_rect_t *rect),
        int (**cursor_update)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx,
                const hs_common_virtio_gpu_cursor_pos_t *pos,
                uint32_t resource_id, uint32_t hot_x, uint32_t hot_y),
        int (**cursor_move)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx,
                const hs_common_virtio_gpu_cursor_pos_t *pos));
void hs_common_virtio_gpu_backend_set_resource_callbacks(
        hs_common_virtio_gpu_backend_t *backend,
        int (*resource_create_2d)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx,
                uint32_t resource_id, uint32_t format, uint32_t width, uint32_t height),
        int (*resource_unref)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx,
                uint32_t resource_id, int is_blob, int is_3d),
        int (*resource_attach_backing)(hs_common_virtio_gpu_t *dev, uint64_t token,
                void *ctx, uint32_t resource_id,
                const hs_common_virtio_gpu_mem_entry_t *entries, uint32_t nr_entries),
        int (*resource_detach_backing)(hs_common_virtio_gpu_t *dev, uint64_t token,
                void *ctx, uint32_t resource_id),
        int (*resource_write)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx,
                uint32_t resource_id, uint64_t offset, const uint8_t *data, uint32_t len),
        int (*resource_read)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx,
                uint32_t resource_id, uint64_t offset, uint8_t *data, uint32_t len),
        int (*resource_create_blob)(hs_common_virtio_gpu_t *dev, uint64_t token,
                void *ctx, uint32_t resource_id, uint32_t blob_mem,
                uint32_t blob_flags, uint64_t blob_id, uint64_t size),
        int (*resource_uuid)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx,
                uint32_t resource_id, uint8_t uuid[16]),
        int (*map_blob)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx,
                uint32_t resource_id, uint64_t offset, uint32_t *map_info),
        int (*unmap_blob)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx,
                uint32_t resource_id));
void hs_common_virtio_gpu_backend_get_resource_callbacks(
        const hs_common_virtio_gpu_backend_t *backend,
        int (**resource_create_2d)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx,
                uint32_t resource_id, uint32_t format, uint32_t width, uint32_t height),
        int (**resource_unref)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx,
                uint32_t resource_id, int is_blob, int is_3d),
        int (**resource_attach_backing)(hs_common_virtio_gpu_t *dev, uint64_t token,
                void *ctx, uint32_t resource_id,
                const hs_common_virtio_gpu_mem_entry_t *entries, uint32_t nr_entries),
        int (**resource_detach_backing)(hs_common_virtio_gpu_t *dev, uint64_t token,
                void *ctx, uint32_t resource_id),
        int (**resource_write)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx,
                uint32_t resource_id, uint64_t offset, const uint8_t *data, uint32_t len),
        int (**resource_read)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx,
                uint32_t resource_id, uint64_t offset, uint8_t *data, uint32_t len),
        int (**resource_create_blob)(hs_common_virtio_gpu_t *dev, uint64_t token,
                void *ctx, uint32_t resource_id, uint32_t blob_mem,
                uint32_t blob_flags, uint64_t blob_id, uint64_t size),
        int (**resource_uuid)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx,
                uint32_t resource_id, uint8_t uuid[16]),
        int (**map_blob)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx,
                uint32_t resource_id, uint64_t offset, uint32_t *map_info),
        int (**unmap_blob)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx,
                uint32_t resource_id));
void hs_common_virtio_gpu_backend_set_3d_context_callbacks(
        hs_common_virtio_gpu_backend_t *backend,
        int (*ctx_create)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx,
                uint32_t ctx_id, uint32_t context_init, const char *debug_name),
        int (*ctx_destroy)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx,
                uint32_t ctx_id),
        int (*ctx_attach_resource)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx,
                uint32_t ctx_id, uint32_t resource_id),
        int (*ctx_detach_resource)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx,
                uint32_t ctx_id, uint32_t resource_id),
        int (*resource_create_3d)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx,
                uint32_t resource_id, const hs_common_virtio_gpu_resource_create_3d_t *args),
        int (*transfer_3d)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx,
                const hs_common_virtio_guest_mem_t *mem, uint32_t ctx_id,
                uint32_t resource_id,
                const hs_common_virtio_gpu_transfer_host_3d_t *args, int to_host),
        int (*submit_3d)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx,
                uint32_t ctx_id, const uint8_t *cmd, uint32_t size));
void hs_common_virtio_gpu_backend_get_3d_context_callbacks(
        const hs_common_virtio_gpu_backend_t *backend,
        int (**ctx_create)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx,
                uint32_t ctx_id, uint32_t context_init, const char *debug_name),
        int (**ctx_destroy)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx,
                uint32_t ctx_id),
        int (**ctx_attach_resource)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx,
                uint32_t ctx_id, uint32_t resource_id),
        int (**ctx_detach_resource)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx,
                uint32_t ctx_id, uint32_t resource_id),
        int (**resource_create_3d)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx,
                uint32_t resource_id,
                const hs_common_virtio_gpu_resource_create_3d_t *args),
        int (**transfer_3d)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx,
                const hs_common_virtio_guest_mem_t *mem, uint32_t ctx_id,
                uint32_t resource_id,
                const hs_common_virtio_gpu_transfer_host_3d_t *args, int to_host),
        int (**submit_3d)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx,
                uint32_t ctx_id, const uint8_t *cmd, uint32_t size));
void hs_common_virtio_gpu_backend_set_completion_events_callbacks(
        hs_common_virtio_gpu_backend_t *backend,
        int (*poll_completions)(hs_common_virtio_gpu_t *dev,
                void (*cb)(hs_common_virtio_gpu_t *dev, uint64_t token, void *req_ctx,
                        int status),
                hs_common_virtio_gpu_t *poll_ctx, uint32_t max),
        int (*poll_events)(hs_common_virtio_gpu_t *dev,
                void (*event_cb)(hs_common_virtio_gpu_t *dev, uint32_t event_mask),
                hs_common_virtio_gpu_t *poll_ctx));
void hs_common_virtio_gpu_backend_get_completion_events_callbacks(
        const hs_common_virtio_gpu_backend_t *backend,
        int (**poll_completions)(hs_common_virtio_gpu_t *dev,
                void (*cb)(hs_common_virtio_gpu_t *dev, uint64_t token, void *req_ctx,
                        int status),
                hs_common_virtio_gpu_t *poll_ctx, uint32_t max),
        int (**poll_events)(hs_common_virtio_gpu_t *dev,
                void (*event_cb)(hs_common_virtio_gpu_t *dev, uint32_t event_mask),
                hs_common_virtio_gpu_t *poll_ctx));
void hs_common_virtio_gpu_backend_set_lifecycle_callbacks(
        hs_common_virtio_gpu_backend_t *backend,
        void (*cancel)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx),
        void (*reset)(hs_common_virtio_gpu_t *dev));
void hs_common_virtio_gpu_backend_get_lifecycle_callbacks(
        const hs_common_virtio_gpu_backend_t *backend,
        void (**cancel)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx),
        void (**reset)(hs_common_virtio_gpu_t *dev));

#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_VIRTIO_DEVICE_GPU_H__
