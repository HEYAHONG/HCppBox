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

/** \brief 返回 GPU 设备结构体大小（字节）
 *
 * \return 返回设备状态结构体大小（字节）
 */
size_t hs_common_virtio_gpu_get_size(void);
/** \brief 初始化 GPU 设备并绑定后端与运行时配置
 *
 * \param dev 待初始化的 GPU 设备对象指针，不可为 NULL
 * \param backend 后端配置结构体指针，不可为 NULL，设备保存其地址
 * \param runtime 运行时配置结构体指针，不可为 NULL（含 mem/lock/irq/transport_version）
 *
 * \return 成功返回 HS_COMMON_VIRTIO_OK；参数无效或版本/后端配置错误返回对应负错误码
 */
hs_common_virtio_error_t hs_common_virtio_gpu_init(hs_common_virtio_gpu_t *dev,
        const hs_common_virtio_gpu_backend_t *backend,
        const hs_common_virtio_gpu_runtime_t *runtime);
/** \brief 反初始化 GPU 设备
 *
 * \param dev 指向待操作结构体的指针；为 NULL 时忽略本次操作
 */
void hs_common_virtio_gpu_deinit(hs_common_virtio_gpu_t *dev);
/** \brief 轮询并推进 GPU 设备队列、完成与事件处理
 *
 * \param dev 指向待操作结构体的指针；为 NULL 时忽略本次操作
 *
 * \return 成功返回 HS_COMMON_VIRTIO_OK；队列/设备错误返回对应负错误码
 */
hs_common_virtio_error_t hs_common_virtio_gpu_loop(hs_common_virtio_gpu_t *dev);

/** \brief 触发 GPU 显示配置变更事件（自锁公共包装）
 *
 * \param dev 指向待操作结构体的指针；为 NULL 时忽略本次操作
 */
void hs_common_virtio_gpu_event_display_set(hs_common_virtio_gpu_t *dev);
/** \brief 触发 GPU 显示配置变更事件（调用者需持有设备锁）
 *
 * \param dev 指向待操作结构体的指针；为 NULL 时忽略本次操作
 */
void hs_common_virtio_gpu_event_display_set_locked(hs_common_virtio_gpu_t *dev);

/** \brief 从 guest 内存读取数据（调用者需持锁，按 token/ctx 校验活动槽）
 *
 * \param dev GPU 设备对象指针，不可为 NULL，调用者需持锁
 * \param token 异步请求令牌，按值传递，用于校验活动槽
 * \param ctx 设备槽上下文指针，需与 token 匹配，不可为 NULL
 * \param addr guest 内存地址（字节）
 * \param buf 输出数据缓冲区指针，不可为 NULL
 * \param len 读取长度（字节）
 *
 * \return 成功返回 HS_COMMON_VIRTIO_OK；参数无效返回 ERR_INVALID_ARG；token/ctx 失效返回 ERR_STATE；guest 访问失败返回对应错误
 */
hs_common_virtio_error_t hs_common_virtio_gpu_guest_read_locked(
        hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx,
        uint64_t addr, uint8_t *buf, size_t len);
/** \brief 向 guest 内存写入数据（调用者需持锁，按 token/ctx 校验活动槽）
 *
 * \param dev GPU 设备对象指针，不可为 NULL，调用者需持锁
 * \param token 异步请求令牌，按值传递，用于校验活动槽
 * \param ctx 设备槽上下文指针，需与 token 匹配，不可为 NULL
 * \param addr guest 内存地址（字节）
 * \param buf 输入数据缓冲区指针，不可为 NULL
 * \param len 写入长度（字节）
 *
 * \return 成功返回 HS_COMMON_VIRTIO_OK；参数无效返回 ERR_INVALID_ARG；token/ctx 失效返回 ERR_STATE；guest 访问失败返回对应错误
 */
hs_common_virtio_error_t hs_common_virtio_gpu_guest_write_locked(
        hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx,
        uint64_t addr, const uint8_t *buf, size_t len);

/* 公开运行时/后端/协议结构辅助函数 */
/** \brief 初始化 GPU 运行时配置结构体（清零并默认 transport_version=V3）
 *
 * \param runtime 运行时配置结构体指针；为 NULL 时忽略本次操作
 */
void hs_common_virtio_gpu_runtime_init(hs_common_virtio_gpu_runtime_t *runtime);
/** \brief 设置 GPU 运行时 I/O 配置（guest 内存、锁、IRQ 与 IRQ 用户数据同组设置）
 *
 * \param runtime 指向待设置运行时配置的指针；为 NULL 时忽略本次操作
 * \param mem 输入 guest 内存访问接口指针；可为 NULL（为空时清零 mem 配置）
 * \param lock 输入设备锁接口指针；可为 NULL（为空时清零 lock 配置）
 * \param irq 输入 IRQ 回调函数指针；可为 NULL（表示不使用中断）
 * \param irq_usr 输入 IRQ 用户上下文指针；可为 NULL
 */
void hs_common_virtio_gpu_runtime_set_io(hs_common_virtio_gpu_runtime_t *runtime,
        const hs_common_virtio_guest_mem_t *mem,
        const hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t irq, void *irq_usr);
/** \brief 获取 GPU 运行时 I/O 配置
 *
 * \param runtime 运行时配置只读指针；可为 NULL（为空时输出默认值）
 * \param mem 输出 guest 内存接口；可为 NULL（为空时忽略）
 * \param lock 输出设备锁接口；可为 NULL（为空时忽略）
 * \param irq 输出 IRQ 回调函数指针；可为 NULL（为空时忽略）
 * \param irq_usr 输出 IRQ 用户上下文指针；可为 NULL（为空时忽略）
 */
void hs_common_virtio_gpu_runtime_get_io(const hs_common_virtio_gpu_runtime_t *runtime,
        hs_common_virtio_guest_mem_t *mem,
        hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t *irq, void **irq_usr);
/** \brief 设置 GPU 运行时传输版本（独立于 I/O 配置）
 *
 * \param runtime 运行时配置结构体指针；为 NULL 时忽略本次操作
 * \param transport_version 输入传输版本号（如 HS_COMMON_VIRTIO_MMIO_VERSION_2/3）
 */
void hs_common_virtio_gpu_runtime_set_transport_version(
        hs_common_virtio_gpu_runtime_t *runtime, uint32_t transport_version);
/** \brief 获取 GPU 运行时传输版本
 *
 * \param runtime 运行时配置结构体只读指针；可为 NULL（返回 0）
 *
 * \return 返回配置的 transport_version；runtime 为 NULL 时返回 0
 */
uint32_t hs_common_virtio_gpu_runtime_get_transport_version(
        const hs_common_virtio_gpu_runtime_t *runtime);

/** \brief 初始化 GPU 后端配置结构体（清零所有字段）
 *
 * \param backend 后端配置结构体指针；为 NULL 时忽略本次操作
 */
void hs_common_virtio_gpu_backend_init(hs_common_virtio_gpu_backend_t *backend);
/** \brief 设置 GPU 后端用户数据指针（独立字段）
 *
 * \param backend 后端配置结构体指针；为 NULL 时忽略本次操作
 * \param usr 输入后端用户数据指针；可为 NULL
 */
void hs_common_virtio_gpu_backend_set_usr(hs_common_virtio_gpu_backend_t *backend,
        void *usr);
void *hs_common_virtio_gpu_backend_get_usr(
        const hs_common_virtio_gpu_backend_t *backend);
/** \brief 清零并初始化 virtio_gpu_ctrl_hdr 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_gpu_virtio_gpu_ctrl_hdr_init(struct virtio_gpu_ctrl_hdr *msg);
/** \brief 清零并初始化 virtio_gpu_rect 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_gpu_virtio_gpu_rect_init(struct virtio_gpu_rect *msg);
/** \brief 清零并初始化 virtio_gpu_cursor_pos 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_gpu_virtio_gpu_cursor_pos_init(struct virtio_gpu_cursor_pos *msg);
/** \brief 清零并初始化 virtio_gpu_update_cursor 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_gpu_virtio_gpu_update_cursor_init(struct virtio_gpu_update_cursor *msg);
/** \brief 清零并初始化 virtio_gpu_resource_create_2d 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_gpu_virtio_gpu_resource_create_2d_init(struct virtio_gpu_resource_create_2d *msg);
/** \brief 清零并初始化 virtio_gpu_resource_unref 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_gpu_virtio_gpu_resource_unref_init(struct virtio_gpu_resource_unref *msg);
/** \brief 清零并初始化 virtio_gpu_set_scanout 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_gpu_virtio_gpu_set_scanout_init(struct virtio_gpu_set_scanout *msg);
/** \brief 清零并初始化 virtio_gpu_resource_flush 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_gpu_virtio_gpu_resource_flush_init(struct virtio_gpu_resource_flush *msg);
/** \brief 清零并初始化 virtio_gpu_transfer_to_host_2d 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_gpu_virtio_gpu_transfer_to_host_2d_init(struct virtio_gpu_transfer_to_host_2d *msg);
/** \brief 清零并初始化 virtio_gpu_resource_attach_backing 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_gpu_virtio_gpu_resource_attach_backing_init(struct virtio_gpu_resource_attach_backing *msg);
/** \brief 清零并初始化 virtio_gpu_mem_entry 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_gpu_virtio_gpu_mem_entry_init(struct virtio_gpu_mem_entry *msg);
/** \brief 清零并初始化 virtio_gpu_resource_detach_backing 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_gpu_virtio_gpu_resource_detach_backing_init(struct virtio_gpu_resource_detach_backing *msg);
/** \brief 清零并初始化 virtio_gpu_display_one 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_gpu_virtio_gpu_display_one_init(struct virtio_gpu_display_one *msg);
/** \brief 清零并初始化 virtio_gpu_resp_display_info 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_gpu_virtio_gpu_resp_display_info_init(struct virtio_gpu_resp_display_info *msg);
/** \brief 清零并初始化 virtio_gpu_get_edid 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_gpu_virtio_gpu_get_edid_init(struct virtio_gpu_get_edid *msg);
/** \brief 清零并初始化 virtio_gpu_resp_edid 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_gpu_virtio_gpu_resp_edid_init(struct virtio_gpu_resp_edid *msg);
/** \brief 清零并初始化 virtio_gpu_get_capset_info 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_gpu_virtio_gpu_get_capset_info_init(struct virtio_gpu_get_capset_info *msg);
/** \brief 清零并初始化 virtio_gpu_resp_capset_info 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_gpu_virtio_gpu_resp_capset_info_init(struct virtio_gpu_resp_capset_info *msg);
/** \brief 清零并初始化 virtio_gpu_get_capset 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_gpu_virtio_gpu_get_capset_init(struct virtio_gpu_get_capset *msg);
/** \brief 清零并初始化 virtio_gpu_resource_assign_uuid 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_gpu_virtio_gpu_resource_assign_uuid_init(struct virtio_gpu_resource_assign_uuid *msg);
/** \brief 清零并初始化 virtio_gpu_resp_resource_uuid 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_gpu_virtio_gpu_resp_resource_uuid_init(struct virtio_gpu_resp_resource_uuid *msg);
/** \brief 清零并初始化 virtio_gpu_resource_create_blob 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_gpu_virtio_gpu_resource_create_blob_init(struct virtio_gpu_resource_create_blob *msg);
/** \brief 清零并初始化 virtio_gpu_set_scanout_blob 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_gpu_virtio_gpu_set_scanout_blob_init(struct virtio_gpu_set_scanout_blob *msg);
/** \brief 清零并初始化 virtio_gpu_resource_map_blob 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_gpu_virtio_gpu_resource_map_blob_init(struct virtio_gpu_resource_map_blob *msg);
/** \brief 清零并初始化 virtio_gpu_resp_map_info 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_gpu_virtio_gpu_resp_map_info_init(struct virtio_gpu_resp_map_info *msg);
/** \brief 清零并初始化 virtio_gpu_resource_unmap_blob 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_gpu_virtio_gpu_resource_unmap_blob_init(struct virtio_gpu_resource_unmap_blob *msg);
/** \brief 清零并初始化 virtio_gpu_box 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_gpu_virtio_gpu_box_init(struct virtio_gpu_box *msg);
/** \brief 清零并初始化 virtio_gpu_resource_create_3d 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_gpu_virtio_gpu_resource_create_3d_init(struct virtio_gpu_resource_create_3d *msg);
/** \brief 清零并初始化 virtio_gpu_ctx_create 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_gpu_virtio_gpu_ctx_create_init(struct virtio_gpu_ctx_create *msg);
/** \brief 清零并初始化 virtio_gpu_ctx_destroy 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_gpu_virtio_gpu_ctx_destroy_init(struct virtio_gpu_ctx_destroy *msg);
/** \brief 清零并初始化 virtio_gpu_ctx_resource 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_gpu_virtio_gpu_ctx_resource_init(struct virtio_gpu_ctx_resource *msg);
/** \brief 清零并初始化 virtio_gpu_transfer_host_3d 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_gpu_virtio_gpu_transfer_host_3d_init(struct virtio_gpu_transfer_host_3d *msg);
/** \brief 清零并初始化 virtio_gpu_cmd_submit 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_gpu_virtio_gpu_cmd_submit_init(struct virtio_gpu_cmd_submit *msg);

/** \brief 初始化 GPU 光标位置结构体（清零默认值）
 *
 * \param pos 指向待操作结构体的指针；为 NULL 时忽略本次操作
 */
void hs_common_virtio_gpu_cursor_pos_init(hs_common_virtio_gpu_cursor_pos_t *pos);
/** \brief 设置 GPU 光标位置全部字段
 *
 * \param pos 指向待操作结构体的指针；为 NULL 时忽略本次操作
 * \param scanout_id 输入扫描输出编号
 * \param x 输入X 坐标或起始值
 * \param y 输入Y 坐标
 */
void hs_common_virtio_gpu_cursor_pos_set(hs_common_virtio_gpu_cursor_pos_t *pos,
        uint32_t scanout_id, uint32_t x, uint32_t y);
/** \brief 获取 GPU 光标位置全部字段
 *
 * \param pos 指向目标结构体的只读指针；可为 NULL（为空时输出默认值/返回零值或 false）
 * \param scanout_id 输出扫描输出编号；可为 NULL（为空时忽略）
 * \param x 输出X 坐标或起始值；可为 NULL（为空时忽略）
 * \param y 输出Y 坐标；可为 NULL（为空时忽略）
 */
void hs_common_virtio_gpu_cursor_pos_get(const hs_common_virtio_gpu_cursor_pos_t *pos,
        uint32_t *scanout_id, uint32_t *x, uint32_t *y);

/** \brief 初始化 GPU 矩形结构体（清零默认值）
 *
 * \param rect 指向待操作结构体的指针；为 NULL 时忽略本次操作
 */
void hs_common_virtio_gpu_rect_init(hs_common_virtio_gpu_rect_t *rect);
/** \brief 设置 GPU 矩形全部字段
 *
 * \param rect 指向待操作结构体的指针；为 NULL 时忽略本次操作
 * \param x 输入X 坐标或起始值
 * \param y 输入Y 坐标
 * \param width 输入宽度
 * \param height 输入高度
 */
void hs_common_virtio_gpu_rect_set(hs_common_virtio_gpu_rect_t *rect,
        uint32_t x, uint32_t y, uint32_t width, uint32_t height);
/** \brief 获取 GPU 矩形全部字段
 *
 * \param rect 指向目标结构体的只读指针；可为 NULL（为空时输出默认值/返回零值或 false）
 * \param x 输出X 坐标或起始值；可为 NULL（为空时忽略）
 * \param y 输出Y 坐标；可为 NULL（为空时忽略）
 * \param width 输出宽度；可为 NULL（为空时忽略）
 * \param height 输出高度；可为 NULL（为空时忽略）
 */
void hs_common_virtio_gpu_rect_get(const hs_common_virtio_gpu_rect_t *rect,
        uint32_t *x, uint32_t *y, uint32_t *width, uint32_t *height);

/** \brief 初始化 GPU 内存条目结构体（清零默认值）
 *
 * \param entry 指向待操作结构体的指针；为 NULL 时忽略本次操作
 */
void hs_common_virtio_gpu_mem_entry_init(hs_common_virtio_gpu_mem_entry_t *entry);
/** \brief 设置 GPU 内存条目全部字段
 *
 * \param entry 指向待操作结构体的指针；为 NULL 时忽略本次操作
 * \param addr 输入guest 地址（字节）
 * \param length 输入长度（字节）
 */
void hs_common_virtio_gpu_mem_entry_set(hs_common_virtio_gpu_mem_entry_t *entry,
        uint64_t addr, uint32_t length);
/** \brief 获取 GPU 内存条目全部字段
 *
 * \param entry 指向目标结构体的只读指针；可为 NULL（为空时输出默认值/返回零值或 false）
 * \param addr 输出guest 地址（字节）；可为 NULL（为空时忽略）
 * \param length 输出长度（字节）；可为 NULL（为空时忽略）
 */
void hs_common_virtio_gpu_mem_entry_get(const hs_common_virtio_gpu_mem_entry_t *entry,
        uint64_t *addr, uint32_t *length);

/** \brief 初始化 GPU 3D 资源创建参数结构体（清零默认值）
 *
 * \param args 指向待操作结构体的指针；为 NULL 时忽略本次操作
 */
void hs_common_virtio_gpu_resource_create_3d_init(
        hs_common_virtio_gpu_resource_create_3d_t *args);
/** \brief 设置 GPU 3D 资源创建参数的标识信息字段
 *
 * \param args 指向待操作结构体的指针；为 NULL 时忽略本次操作
 * \param resource_id 输入资源编号
 * \param target 输入目标类型
 * \param format 输入格式编号/位掩码
 * \param bind 输入绑定标志
 */
void hs_common_virtio_gpu_resource_create_3d_set_identity(
        hs_common_virtio_gpu_resource_create_3d_t *args,
        uint32_t resource_id, uint32_t target, uint32_t format, uint32_t bind);
/** \brief 获取 GPU 3D 资源创建参数的标识信息字段
 *
 * \param args 指向目标结构体的只读指针；可为 NULL（为空时输出默认值/返回零值或 false）
 * \param resource_id 输出资源编号；可为 NULL（为空时忽略）
 * \param target 输出目标类型；可为 NULL（为空时忽略）
 * \param format 输出格式编号/位掩码；可为 NULL（为空时忽略）
 * \param bind 输出绑定标志；可为 NULL（为空时忽略）
 */
void hs_common_virtio_gpu_resource_create_3d_get_identity(
        const hs_common_virtio_gpu_resource_create_3d_t *args,
        uint32_t *resource_id, uint32_t *target, uint32_t *format, uint32_t *bind);
/** \brief 设置 GPU 3D 资源创建参数的几何尺寸字段
 *
 * \param args 指向待操作结构体的指针；为 NULL 时忽略本次操作
 * \param width 输入宽度
 * \param height 输入高度
 * \param depth 输入深度
 * \param array_size 输入数组层数
 */
void hs_common_virtio_gpu_resource_create_3d_set_geometry(
        hs_common_virtio_gpu_resource_create_3d_t *args,
        uint32_t width, uint32_t height, uint32_t depth, uint32_t array_size);
/** \brief 获取 GPU 3D 资源创建参数的几何尺寸字段
 *
 * \param args 指向目标结构体的只读指针；可为 NULL（为空时输出默认值/返回零值或 false）
 * \param width 输出宽度；可为 NULL（为空时忽略）
 * \param height 输出高度；可为 NULL（为空时忽略）
 * \param depth 输出深度；可为 NULL（为空时忽略）
 * \param array_size 输出数组层数；可为 NULL（为空时忽略）
 */
void hs_common_virtio_gpu_resource_create_3d_get_geometry(
        const hs_common_virtio_gpu_resource_create_3d_t *args,
        uint32_t *width, uint32_t *height, uint32_t *depth, uint32_t *array_size);
/** \brief 设置 GPU 3D 资源创建参数的采样参数字段
 *
 * \param args 指向待操作结构体的指针；为 NULL 时忽略本次操作
 * \param last_level 输入mipmap 最大层级
 * \param nr_samples 输入采样数
 * \param flags 输入标志位掩码
 */
void hs_common_virtio_gpu_resource_create_3d_set_sampling(
        hs_common_virtio_gpu_resource_create_3d_t *args,
        uint32_t last_level, uint32_t nr_samples, uint32_t flags);
/** \brief 获取 GPU 3D 资源创建参数的采样参数字段
 *
 * \param args 指向目标结构体的只读指针；可为 NULL（为空时输出默认值/返回零值或 false）
 * \param last_level 输出mipmap 最大层级；可为 NULL（为空时忽略）
 * \param nr_samples 输出采样数；可为 NULL（为空时忽略）
 * \param flags 输出标志位掩码；可为 NULL（为空时忽略）
 */
void hs_common_virtio_gpu_resource_create_3d_get_sampling(
        const hs_common_virtio_gpu_resource_create_3d_t *args,
        uint32_t *last_level, uint32_t *nr_samples, uint32_t *flags);

/** \brief 初始化 GPU 3D 宿主传输参数结构体（清零默认值）
 *
 * \param args 指向待操作结构体的指针；为 NULL 时忽略本次操作
 */
void hs_common_virtio_gpu_transfer_host_3d_init(
        hs_common_virtio_gpu_transfer_host_3d_t *args);
/** \brief 设置 GPU 3D 宿主传输参数的盒范围字段
 *
 * \param args 指向待操作结构体的指针；为 NULL 时忽略本次操作
 * \param x 输入X 坐标或起始值
 * \param y 输入Y 坐标
 * \param z 输入Z 坐标
 * \param w 输入宽度或盒尺寸
 * \param h 输入高度或盒尺寸
 * \param d 输入深度或盒尺寸
 */
void hs_common_virtio_gpu_transfer_host_3d_set_box(
        hs_common_virtio_gpu_transfer_host_3d_t *args,
        uint32_t x, uint32_t y, uint32_t z, uint32_t w, uint32_t h, uint32_t d);
/** \brief 获取 GPU 3D 宿主传输参数的盒范围字段
 *
 * \param args 指向目标结构体的只读指针；可为 NULL（为空时输出默认值/返回零值或 false）
 * \param x 输出X 坐标或起始值；可为 NULL（为空时忽略）
 * \param y 输出Y 坐标；可为 NULL（为空时忽略）
 * \param z 输出Z 坐标；可为 NULL（为空时忽略）
 * \param w 输出宽度或盒尺寸；可为 NULL（为空时忽略）
 * \param h 输出高度或盒尺寸；可为 NULL（为空时忽略）
 * \param d 输出深度或盒尺寸；可为 NULL（为空时忽略）
 */
void hs_common_virtio_gpu_transfer_host_3d_get_box(
        const hs_common_virtio_gpu_transfer_host_3d_t *args,
        uint32_t *x, uint32_t *y, uint32_t *z, uint32_t *w, uint32_t *h, uint32_t *d);
/** \brief 设置 GPU 3D 宿主传输参数的缓冲区信息字段
 *
 * \param args 指向待操作结构体的指针；为 NULL 时忽略本次操作
 * \param offset 输入偏移（字节）
 * \param resource_id 输入资源编号
 * \param level 输入mipmap 层级
 * \param stride 输入行跨度（字节）
 * \param layer_stride 输入层跨度（字节）
 */
void hs_common_virtio_gpu_transfer_host_3d_set_buffer(
        hs_common_virtio_gpu_transfer_host_3d_t *args,
        uint64_t offset, uint32_t resource_id, uint32_t level,
        uint32_t stride, uint32_t layer_stride);
/** \brief 获取 GPU 3D 宿主传输参数的缓冲区信息字段
 *
 * \param args 指向目标结构体的只读指针；可为 NULL（为空时输出默认值/返回零值或 false）
 * \param offset 输出偏移（字节）；可为 NULL（为空时忽略）
 * \param resource_id 输出资源编号；可为 NULL（为空时忽略）
 * \param level 输出mipmap 层级；可为 NULL（为空时忽略）
 * \param stride 输出行跨度（字节）；可为 NULL（为空时忽略）
 * \param layer_stride 输出层跨度（字节）；可为 NULL（为空时忽略）
 */
void hs_common_virtio_gpu_transfer_host_3d_get_buffer(
        const hs_common_virtio_gpu_transfer_host_3d_t *args,
        uint64_t *offset, uint32_t *resource_id, uint32_t *level,
        uint32_t *stride, uint32_t *layer_stride);

/** \brief 初始化 GPU 扫描输出配置结构体（清零默认值）
 *
 * \param cfg 指向待操作结构体的指针；为 NULL 时忽略本次操作
 */
void hs_common_virtio_gpu_scanout_cfg_init(hs_common_virtio_gpu_scanout_cfg_t *cfg);
/** \brief 设置 GPU 扫描输出配置的矩形区域字段
 *
 * \param cfg 指向待操作结构体的指针；为 NULL 时忽略本次操作
 * \param x 输入X 坐标或起始值
 * \param y 输入Y 坐标
 * \param width 输入宽度
 * \param height 输入高度
 */
void hs_common_virtio_gpu_scanout_cfg_set_rect(
        hs_common_virtio_gpu_scanout_cfg_t *cfg,
        uint32_t x, uint32_t y, uint32_t width, uint32_t height);
/** \brief 获取 GPU 扫描输出配置的矩形区域字段
 *
 * \param cfg 指向目标结构体的只读指针；可为 NULL（为空时输出默认值/返回零值或 false）
 * \param x 输出X 坐标或起始值；可为 NULL（为空时忽略）
 * \param y 输出Y 坐标；可为 NULL（为空时忽略）
 * \param width 输出宽度；可为 NULL（为空时忽略）
 * \param height 输出高度；可为 NULL（为空时忽略）
 */
void hs_common_virtio_gpu_scanout_cfg_get_rect(
        const hs_common_virtio_gpu_scanout_cfg_t *cfg,
        uint32_t *x, uint32_t *y, uint32_t *width, uint32_t *height);
/** \brief 设置 GPU 扫描输出配置的目标与使能状态字段
 *
 * \param cfg 指向待操作结构体的指针；为 NULL 时忽略本次操作
 * \param resource_id 输入资源编号
 * \param enabled 输入是否使能
 */
void hs_common_virtio_gpu_scanout_cfg_set_target(
        hs_common_virtio_gpu_scanout_cfg_t *cfg,
        uint32_t resource_id, uint32_t enabled);
/** \brief 获取 GPU 扫描输出配置的目标与使能状态字段
 *
 * \param cfg 指向目标结构体的只读指针；可为 NULL（为空时输出默认值/返回零值或 false）
 * \param resource_id 输出资源编号；可为 NULL（为空时忽略）
 * \param enabled 输出是否使能；可为 NULL（为空时忽略）
 */
void hs_common_virtio_gpu_scanout_cfg_get_target(
        const hs_common_virtio_gpu_scanout_cfg_t *cfg,
        uint32_t *resource_id, uint32_t *enabled);

/** \brief 初始化 GPU 能力配置结构体（清零默认值）
 *
 * \param caps 指向待操作结构体的指针；为 NULL 时忽略本次操作
 */
void hs_common_virtio_gpu_caps_init(hs_common_virtio_gpu_caps_t *caps);
/** \brief 设置 GPU 能力配置的特性位字段
 *
 * \param caps 指向待操作结构体的指针；为 NULL 时忽略本次操作
 * \param virgl 输入是否支持 virgl（布尔值）
 * \param edid 输入是否支持 EDID（布尔值）
 * \param resource_uuid 输入后端回调函数指针（分配资源 UUID）；可为 NULL（表示未提供该回调）
 * \param resource_blob 输入是否支持资源 blob（布尔值）
 * \param context_init 输入是否支持上下文初始化（布尔值）
 * \param blob_alignment_valid 输入blob 对齐字段是否有效（布尔值）
 * \param has_host_visible_shm 输入是否提供主机可见共享内存（布尔值）
 */
void hs_common_virtio_gpu_caps_set_features(hs_common_virtio_gpu_caps_t *caps,
        bool virgl, bool edid, bool resource_uuid, bool resource_blob,
        bool context_init, bool blob_alignment_valid, bool has_host_visible_shm);
/** \brief 获取 GPU 能力配置的特性位字段
 *
 * \param caps 指向目标结构体的只读指针；可为 NULL（为空时输出默认值/返回零值或 false）
 * \param virgl 输出是否支持 virgl；可为 NULL（为空时忽略）
 * \param edid 输出是否支持 EDID；可为 NULL（为空时忽略）
 * \param resource_uuid 输出后端回调函数指针（分配资源 UUID）；可为 NULL（为空时忽略）
 * \param resource_blob 输出是否支持资源 blob；可为 NULL（为空时忽略）
 * \param context_init 输出是否支持上下文初始化；可为 NULL（为空时忽略）
 * \param blob_alignment_valid 输出blob 对齐字段是否有效；可为 NULL（为空时忽略）
 * \param has_host_visible_shm 输出是否提供主机可见共享内存；可为 NULL（为空时忽略）
 */
void hs_common_virtio_gpu_caps_get_features(const hs_common_virtio_gpu_caps_t *caps,
        bool *virgl, bool *edid, bool *resource_uuid, bool *resource_blob,
        bool *context_init, bool *blob_alignment_valid, bool *has_host_visible_shm);
/** \brief 设置 GPU 能力配置的配置字段字段
 *
 * \param caps 指向待操作结构体的指针；为 NULL 时忽略本次操作
 * \param num_scanouts 输入扫描输出数量
 * \param num_capsets 输入capset 数量
 * \param blob_alignment 输入blob 对齐字节数
 * \param max_capset_size 输入capset 最大字节数
 * \param host_visible_shm_size 输入主机可见共享内存大小（字节）
 */
void hs_common_virtio_gpu_caps_set_config(hs_common_virtio_gpu_caps_t *caps,
        uint32_t num_scanouts, uint32_t num_capsets, uint32_t blob_alignment,
        uint32_t max_capset_size, uint64_t host_visible_shm_size);
/** \brief 获取 GPU 能力配置的配置字段字段
 *
 * \param caps 指向目标结构体的只读指针；可为 NULL（为空时输出默认值/返回零值或 false）
 * \param num_scanouts 输出扫描输出数量；可为 NULL（为空时忽略）
 * \param num_capsets 输出capset 数量；可为 NULL（为空时忽略）
 * \param blob_alignment 输出blob 对齐字节数；可为 NULL（为空时忽略）
 * \param max_capset_size 输出capset 最大字节数；可为 NULL（为空时忽略）
 * \param host_visible_shm_size 输出主机可见共享内存大小（字节）；可为 NULL（为空时忽略）
 */
void hs_common_virtio_gpu_caps_get_config(const hs_common_virtio_gpu_caps_t *caps,
        uint32_t *num_scanouts, uint32_t *num_capsets, uint32_t *blob_alignment,
        uint32_t *max_capset_size, uint64_t *host_visible_shm_size);

/** \brief 设置 GPU 后端能力、显示、EDID 与 capset 回调相关字段与回调
 *
 * \param backend 后端配置结构体指针；为 NULL 时忽略本次操作
 * \param caps 输入能力配置结构体指针；可为 NULL（按函数约定清零或不设置）
 * \param queue_size 输入队列大小
 * \param max_resources 输入最大资源数
 * \param max_backing_entries 输入最大背页条目数
 * \param max_contexts 输入最大上下文数
 * \param get_caps 输入后端回调函数指针（获取后端能力）；可为 NULL（表示未提供该回调）
 * \param get_shm_region 输入后端回调函数指针（获取主机可见共享内存区域）；可为 NULL（表示未提供该回调）
 * \param get_display_info 输入后端回调函数指针（读取显示输出信息）；可为 NULL（表示未提供该回调）
 * \param get_edid 输入后端回调函数指针（读取 EDID 数据）；可为 NULL（表示未提供该回调）
 * \param get_capset_info 输入后端回调函数指针（读取 capset 信息）；可为 NULL（表示未提供该回调）
 * \param read_capset 输入后端回调函数指针（读取 capset 数据）；可为 NULL（表示未提供该回调）
 */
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
/** \brief 获取 GPU 后端能力、显示、EDID 与 capset 回调相关字段与回调
 *
 * \param backend 后端配置结构体只读指针；可为 NULL（为空时输出零值/NULL）
 * \param caps 输出能力配置结构体指针；可为 NULL（为空时忽略）
 * \param queue_size 输出队列大小；可为 NULL（为空时忽略）
 * \param max_resources 输出最大资源数；可为 NULL（为空时忽略）
 * \param max_backing_entries 输出最大背页条目数；可为 NULL（为空时忽略）
 * \param max_contexts 输出最大上下文数；可为 NULL（为空时忽略）
 * \param get_caps 输出后端回调函数指针（获取后端能力）；可为 NULL（为空时忽略）
 * \param get_shm_region 输出后端回调函数指针（获取主机可见共享内存区域）；可为 NULL（为空时忽略）
 * \param get_display_info 输出后端回调函数指针（读取显示输出信息）；可为 NULL（为空时忽略）
 * \param get_edid 输出后端回调函数指针（读取 EDID 数据）；可为 NULL（为空时忽略）
 * \param get_capset_info 输出后端回调函数指针（读取 capset 信息）；可为 NULL（为空时忽略）
 * \param read_capset 输出后端回调函数指针（读取 capset 数据）；可为 NULL（为空时忽略）
 */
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
/** \brief 设置 GPU 后端扫描输出、刷新与光标回调相关字段与回调
 *
 * \param backend 后端配置结构体指针；为 NULL 时忽略本次操作
 * \param set_scanout 输入后端回调函数指针（设置扫描输出）；可为 NULL（表示未提供该回调）
 * \param flush 输入后端回调函数指针（刷新资源区域）；可为 NULL（表示未提供该回调）
 * \param cursor_update 输入后端回调函数指针（更新光标资源）；可为 NULL（表示未提供该回调）
 * \param cursor_move 输入后端回调函数指针（移动光标）；可为 NULL（表示未提供该回调）
 */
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
/** \brief 获取 GPU 后端扫描输出、刷新与光标回调相关字段与回调
 *
 * \param backend 后端配置结构体只读指针；可为 NULL（为空时输出零值/NULL）
 * \param set_scanout 输出后端回调函数指针（设置扫描输出）；可为 NULL（为空时忽略）
 * \param flush 输出后端回调函数指针（刷新资源区域）；可为 NULL（为空时忽略）
 * \param cursor_update 输出后端回调函数指针（更新光标资源）；可为 NULL（为空时忽略）
 * \param cursor_move 输出后端回调函数指针（移动光标）；可为 NULL（为空时忽略）
 */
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
/** \brief 设置 GPU 后端2D/背页/UUID/blob 资源回调相关字段与回调
 *
 * \param backend 后端配置结构体指针；为 NULL 时忽略本次操作
 * \param resource_create_2d 输入后端回调函数指针（创建 2D 资源）；可为 NULL（表示未提供该回调）
 * \param resource_unref 输入后端回调函数指针（释放资源）；可为 NULL（表示未提供该回调）
 * \param resource_attach_backing 输入后端回调函数指针（附加资源背页）；可为 NULL（表示未提供该回调）
 * \param resource_detach_backing 输入后端回调函数指针（分离资源背页）；可为 NULL（表示未提供该回调）
 * \param resource_write 输入后端回调函数指针（向资源写入数据）；可为 NULL（表示未提供该回调）
 * \param resource_read 输入后端回调函数指针（从资源读取数据）；可为 NULL（表示未提供该回调）
 * \param resource_create_blob 输入后端回调函数指针（创建 blob 资源）；可为 NULL（表示未提供该回调）
 * \param resource_uuid 输入后端回调函数指针（分配资源 UUID）；可为 NULL（表示未提供该回调）
 * \param map_blob 输入后端回调函数指针（映射 blob）；可为 NULL（表示未提供该回调）
 * \param unmap_blob 输入后端回调函数指针（解除 blob 映射）；可为 NULL（表示未提供该回调）
 */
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
/** \brief 获取 GPU 后端2D/背页/UUID/blob 资源回调相关字段与回调
 *
 * \param backend 后端配置结构体只读指针；可为 NULL（为空时输出零值/NULL）
 * \param resource_create_2d 输出后端回调函数指针（创建 2D 资源）；可为 NULL（为空时忽略）
 * \param resource_unref 输出后端回调函数指针（释放资源）；可为 NULL（为空时忽略）
 * \param resource_attach_backing 输出后端回调函数指针（附加资源背页）；可为 NULL（为空时忽略）
 * \param resource_detach_backing 输出后端回调函数指针（分离资源背页）；可为 NULL（为空时忽略）
 * \param resource_write 输出后端回调函数指针（向资源写入数据）；可为 NULL（为空时忽略）
 * \param resource_read 输出后端回调函数指针（从资源读取数据）；可为 NULL（为空时忽略）
 * \param resource_create_blob 输出后端回调函数指针（创建 blob 资源）；可为 NULL（为空时忽略）
 * \param resource_uuid 输出后端回调函数指针（分配资源 UUID）；可为 NULL（为空时忽略）
 * \param map_blob 输出后端回调函数指针（映射 blob）；可为 NULL（为空时忽略）
 * \param unmap_blob 输出后端回调函数指针（解除 blob 映射）；可为 NULL（为空时忽略）
 */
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
/** \brief 设置 GPU 后端3D 与上下文回调相关字段与回调
 *
 * \param backend 后端配置结构体指针；为 NULL 时忽略本次操作
 * \param ctx_create 输入后端回调函数指针（创建上下文）；可为 NULL（表示未提供该回调）
 * \param ctx_destroy 输入后端回调函数指针（销毁上下文）；可为 NULL（表示未提供该回调）
 * \param ctx_attach_resource 输入后端回调函数指针（向上下文附加资源）；可为 NULL（表示未提供该回调）
 * \param ctx_detach_resource 输入后端回调函数指针（从上下文分离资源）；可为 NULL（表示未提供该回调）
 * \param resource_create_3d 输入后端回调函数指针（创建 3D 资源）；可为 NULL（表示未提供该回调）
 * \param transfer_3d 输入后端回调函数指针（3D 数据传输）；可为 NULL（表示未提供该回调）
 * \param submit_3d 输入后端回调函数指针（提交 3D 命令）；可为 NULL（表示未提供该回调）
 */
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
/** \brief 获取 GPU 后端3D 与上下文回调相关字段与回调
 *
 * \param backend 后端配置结构体只读指针；可为 NULL（为空时输出零值/NULL）
 * \param ctx_create 输出后端回调函数指针（创建上下文）；可为 NULL（为空时忽略）
 * \param ctx_destroy 输出后端回调函数指针（销毁上下文）；可为 NULL（为空时忽略）
 * \param ctx_attach_resource 输出后端回调函数指针（向上下文附加资源）；可为 NULL（为空时忽略）
 * \param ctx_detach_resource 输出后端回调函数指针（从上下文分离资源）；可为 NULL（为空时忽略）
 * \param resource_create_3d 输出后端回调函数指针（创建 3D 资源）；可为 NULL（为空时忽略）
 * \param transfer_3d 输出后端回调函数指针（3D 数据传输）；可为 NULL（为空时忽略）
 * \param submit_3d 输出后端回调函数指针（提交 3D 命令）；可为 NULL（为空时忽略）
 */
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
/** \brief 设置 GPU 后端完成与事件轮询回调相关字段与回调
 *
 * \param backend 后端配置结构体指针；为 NULL 时忽略本次操作
 * \param poll_completions 输入后端回调函数指针（轮询完成事件）；可为 NULL（表示未提供该回调）
 * \param poll_events 输入后端回调函数指针（轮询异步事件）；可为 NULL（表示未提供该回调）
 */
void hs_common_virtio_gpu_backend_set_completion_events_callbacks(
        hs_common_virtio_gpu_backend_t *backend,
        int (*poll_completions)(hs_common_virtio_gpu_t *dev,
                void (*cb)(hs_common_virtio_gpu_t *dev, uint64_t token, void *req_ctx,
                        int status),
                hs_common_virtio_gpu_t *poll_ctx, uint32_t max),
        int (*poll_events)(hs_common_virtio_gpu_t *dev,
                void (*event_cb)(hs_common_virtio_gpu_t *dev, uint32_t event_mask),
                hs_common_virtio_gpu_t *poll_ctx));
/** \brief 获取 GPU 后端完成与事件轮询回调相关字段与回调
 *
 * \param backend 后端配置结构体只读指针；可为 NULL（为空时输出零值/NULL）
 * \param poll_completions 输出后端回调函数指针（轮询完成事件）；可为 NULL（为空时忽略）
 * \param poll_events 输出后端回调函数指针（轮询异步事件）；可为 NULL（为空时忽略）
 */
void hs_common_virtio_gpu_backend_get_completion_events_callbacks(
        const hs_common_virtio_gpu_backend_t *backend,
        int (**poll_completions)(hs_common_virtio_gpu_t *dev,
                void (*cb)(hs_common_virtio_gpu_t *dev, uint64_t token, void *req_ctx,
                        int status),
                hs_common_virtio_gpu_t *poll_ctx, uint32_t max),
        int (**poll_events)(hs_common_virtio_gpu_t *dev,
                void (*event_cb)(hs_common_virtio_gpu_t *dev, uint32_t event_mask),
                hs_common_virtio_gpu_t *poll_ctx));
/** \brief 设置 GPU 后端生命周期取消/复位回调相关字段与回调
 *
 * \param backend 后端配置结构体指针；为 NULL 时忽略本次操作
 * \param cancel 输入后端回调函数指针（取消异步请求）；可为 NULL（表示未提供该回调）
 * \param reset 输入后端回调函数指针（复位后端）；可为 NULL（表示未提供该回调）
 */
void hs_common_virtio_gpu_backend_set_lifecycle_callbacks(
        hs_common_virtio_gpu_backend_t *backend,
        void (*cancel)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx),
        void (*reset)(hs_common_virtio_gpu_t *dev));
/** \brief 获取 GPU 后端生命周期取消/复位回调相关字段与回调
 *
 * \param backend 后端配置结构体只读指针；可为 NULL（为空时输出零值/NULL）
 * \param cancel 输出后端回调函数指针（取消异步请求）；可为 NULL（为空时忽略）
 * \param reset 输出后端回调函数指针（复位后端）；可为 NULL（为空时忽略）
 */
void hs_common_virtio_gpu_backend_get_lifecycle_callbacks(
        const hs_common_virtio_gpu_backend_t *backend,
        void (**cancel)(hs_common_virtio_gpu_t *dev, uint64_t token, void *ctx),
        void (**reset)(hs_common_virtio_gpu_t *dev));

#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_VIRTIO_DEVICE_GPU_H__
