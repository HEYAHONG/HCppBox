/***************************************************************
 * Name:      virtio_gpu_blob.c
 * Purpose:   实现virtio-gpu blob命令与资源释放状态机
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_gpu_internal.h"
#include <string.h>

static bool hs_common_virtio_gpu_u64_add_overflow(uint64_t a, uint64_t b, uint64_t *out)
{
    if(a > UINT64_MAX - b)
    {
        return true;
    }
    *out = a + b;
    return false;
}

static bool hs_common_virtio_gpu_u64_mul_overflow(uint64_t a, uint64_t b, uint64_t *out)
{
    if(a != 0 && b > UINT64_MAX / a)
    {
        return true;
    }
    *out = a * b;
    return false;
}

hs_common_virtio_error_t virtio_gpu_blob_cmd_create_locked(hs_common_virtio_gpu_t *dev,
        hs_common_virtio_gpu_slot_t *slot)
{
    if(!virtio_gpu_neg_locked(dev, HS_COMMON_VIRTIO_GPU_F_RESOURCE_BLOB))
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_INVALID_PARAMETER);
    }
    if(slot->chain.readable_len < 56u)
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_INVALID_PARAMETER);
    }
    uint8_t buf[56];
    if(hs_common_virtio_chain_read(&slot->chain, &dev->base.mem, 0, buf, sizeof(buf),
            NULL) != HS_COMMON_VIRTIO_OK)
    {
        virtio_gpu_slot_release_locked(slot);
        return HS_COMMON_VIRTIO_ERR_IO;
    }
    uint32_t resource_id = hs_common_virtio_decode_u32(buf + 24, false);
    uint32_t blob_mem = hs_common_virtio_decode_u32(buf + 28, false);
    uint32_t blob_flags = hs_common_virtio_decode_u32(buf + 32, false);
    uint32_t nr_entries = hs_common_virtio_decode_u32(buf + 36, false);
    uint64_t blob_id = hs_common_virtio_decode_u64(buf + 40, false);
    uint64_t size = hs_common_virtio_decode_u64(buf + 48, false);
    uint64_t total_read = 56u + (uint64_t)nr_entries * 16u;
    if(total_read < 56u || total_read > slot->chain.readable_len)
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_INVALID_PARAMETER);
    }
    if(resource_id == 0 ||
       virtio_gpu_resource_find_locked(dev, resource_id) != NULL)
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_INVALID_RESOURCE_ID);
    }
    if(virtio_gpu_resource_alloc_locked(dev) == NULL)
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_OUT_OF_MEMORY);
    }
    if(blob_mem < VIRTIO_GPU_BLOB_MEM_GUEST || blob_mem > VIRTIO_GPU_BLOB_MEM_HOST3D_GUEST)
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_INVALID_PARAMETER);
    }
    if((blob_mem == VIRTIO_GPU_BLOB_MEM_HOST3D ||
        blob_mem == VIRTIO_GPU_BLOB_MEM_HOST3D_GUEST) &&
       !virtio_gpu_neg_locked(dev, HS_COMMON_VIRTIO_GPU_F_VIRGL))
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_INVALID_PARAMETER);
    }
    if((blob_flags & ~(VIRTIO_GPU_BLOB_FLAG_USE_MAPPABLE |
                       VIRTIO_GPU_BLOB_FLAG_USE_SHAREABLE |
                       VIRTIO_GPU_BLOB_FLAG_USE_CROSS_DEVICE)) != 0)
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_INVALID_PARAMETER);
    }
    if((blob_flags & VIRTIO_GPU_BLOB_FLAG_USE_MAPPABLE) != 0 &&
       !virtio_gpu_shm_exists(dev))
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_INVALID_PARAMETER);
    }
    if((blob_flags & VIRTIO_GPU_BLOB_FLAG_USE_CROSS_DEVICE) != 0 &&
       !virtio_gpu_neg_locked(dev, HS_COMMON_VIRTIO_GPU_F_RESOURCE_UUID))
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_INVALID_PARAMETER);
    }
    if(size == 0)
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_INVALID_PARAMETER);
    }
    if(virtio_gpu_neg_locked(dev, HS_COMMON_VIRTIO_GPU_F_BLOB_ALIGNMENT) &&
       (size % dev->blob_alignment) != 0)
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_INVALID_PARAMETER);
    }
    if(blob_mem == VIRTIO_GPU_BLOB_MEM_HOST3D && nr_entries != 0)
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_INVALID_PARAMETER);
    }
    if(nr_entries > dev->max_backing_entries)
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_OUT_OF_MEMORY);
    }
    uint64_t entries_total = 0;
    for(uint32_t i = 0; i < nr_entries; i++)
    {
        uint8_t ebuf[16];
        uint64_t off = 56u + (uint64_t)i * 16u;
        if(hs_common_virtio_chain_read(&slot->chain, &dev->base.mem, off, ebuf,
                sizeof(ebuf), NULL) != HS_COMMON_VIRTIO_OK)
        {
            virtio_gpu_slot_release_locked(slot);
            return HS_COMMON_VIRTIO_ERR_IO;
        }
        uint64_t addr = hs_common_virtio_decode_u64(ebuf + 0, false);
        uint32_t length = hs_common_virtio_decode_u32(ebuf + 8, false);
        uint64_t end = 0;
        if(length == 0 || hs_common_virtio_gpu_u64_add_overflow(addr, length, &end))
        {
            return virtio_gpu_respond_error_locked(dev, slot,
                    HS_COMMON_VIRTIO_GPU_ERR_INVALID_PARAMETER);
        }
        uint64_t next_total = 0;
        if(hs_common_virtio_gpu_u64_add_overflow(entries_total, length, &next_total))
        {
            return virtio_gpu_respond_error_locked(dev, slot,
                    HS_COMMON_VIRTIO_GPU_ERR_INVALID_PARAMETER);
        }
        entries_total = next_total;
        slot->entries[i].addr = addr;
        slot->entries[i].length = length;
    }
    if((blob_mem == VIRTIO_GPU_BLOB_MEM_GUEST ||
        blob_mem == VIRTIO_GPU_BLOB_MEM_HOST3D_GUEST) &&
       nr_entries > 0 && entries_total < size)
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_INVALID_PARAMETER);
    }
    if(dev->backend->resource_create_blob == NULL)
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_UNSPEC);
    }
    slot->resource_id = resource_id;
    slot->blob_mem = blob_mem;
    slot->blob_flags = blob_flags;
    slot->blob_id = blob_id;
    slot->blob_size = size;
    slot->nr_entries = nr_entries;
    uint64_t token = hs_common_virtio_gpu_prepare_op_locked(dev, slot,
            VIRTIO_GPU_OP_CREATE_BLOB);
    int st = dev->backend->resource_create_blob(dev, token, slot,
            resource_id, blob_mem, blob_flags, blob_id, size);
    if(st == HS_COMMON_VIRTIO_GPU_PENDING)
    {
        slot->pending = 1;
        return HS_COMMON_VIRTIO_OK;
    }
    return virtio_gpu_handle_completion_locked(dev, slot, st);
}

hs_common_virtio_error_t virtio_gpu_blob_cmd_set_scanout_locked(hs_common_virtio_gpu_t *dev,
        hs_common_virtio_gpu_slot_t *slot)
{
    if(!virtio_gpu_neg_locked(dev, HS_COMMON_VIRTIO_GPU_F_RESOURCE_BLOB))
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_INVALID_PARAMETER);
    }
    if(slot->chain.readable_len < 96u)
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_INVALID_PARAMETER);
    }
    uint8_t buf[96];
    if(hs_common_virtio_chain_read(&slot->chain, &dev->base.mem, 0, buf, sizeof(buf),
            NULL) != HS_COMMON_VIRTIO_OK)
    {
        virtio_gpu_slot_release_locked(slot);
        return HS_COMMON_VIRTIO_ERR_IO;
    }
    uint32_t rx = hs_common_virtio_decode_u32(buf + 24, false);
    uint32_t ry = hs_common_virtio_decode_u32(buf + 28, false);
    uint32_t rw = hs_common_virtio_decode_u32(buf + 32, false);
    uint32_t rh = hs_common_virtio_decode_u32(buf + 36, false);
    uint32_t scanout_id = hs_common_virtio_decode_u32(buf + 40, false);
    uint32_t resource_id = hs_common_virtio_decode_u32(buf + 44, false);
    uint32_t width = hs_common_virtio_decode_u32(buf + 48, false);
    uint32_t height = hs_common_virtio_decode_u32(buf + 52, false);
    uint32_t format = hs_common_virtio_decode_u32(buf + 56, false);
    uint32_t strides[4], offsets[4];
    for(uint32_t i = 0; i < 4u; i++)
    {
        strides[i] = hs_common_virtio_decode_u32(buf + 64u + 4u * i, false);
        offsets[i] = hs_common_virtio_decode_u32(buf + 80u + 4u * i, false);
    }
    if(scanout_id >= dev->num_scanouts)
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_INVALID_SCANOUT_ID);
    }
    slot->scanout_id = scanout_id;
    slot->resource_id = resource_id;
    memset(&slot->scanout_cfg, 0, sizeof(slot->scanout_cfg));
    memset(slot->strides, 0, sizeof(slot->strides));
    memset(slot->offsets, 0, sizeof(slot->offsets));
    slot->scanout_format = 0;
    slot->blob_size = 0;
    if(resource_id != 0)
    {
        hs_common_virtio_gpu_resource_t *res = virtio_gpu_resource_find_locked(dev,
                resource_id);
        if(res == NULL || res->kind != 3u)
        {
            return virtio_gpu_respond_error_locked(dev, slot,
                    HS_COMMON_VIRTIO_GPU_ERR_INVALID_RESOURCE_ID);
        }
        if(rw == 0 || rh == 0 || width == 0 || height == 0 ||
           !virtio_gpu_format_valid(format))
        {
            return virtio_gpu_respond_error_locked(dev, slot,
                    HS_COMMON_VIRTIO_GPU_ERR_INVALID_PARAMETER);
        }
        uint64_t bpp = 4u;
        uint64_t width_bytes = 0;
        if(hs_common_virtio_gpu_u64_mul_overflow((uint64_t)width, bpp, &width_bytes))
        {
            return virtio_gpu_respond_error_locked(dev, slot,
                    HS_COMMON_VIRTIO_GPU_ERR_INVALID_PARAMETER);
        }
        if((uint64_t)strides[0] < width_bytes)
        {
            return virtio_gpu_respond_error_locked(dev, slot,
                    HS_COMMON_VIRTIO_GPU_ERR_INVALID_PARAMETER);
        }
        if(rw != 0)
        {
            uint64_t rwidth_bytes = 0;
            if(hs_common_virtio_gpu_u64_mul_overflow((uint64_t)rw, bpp, &rwidth_bytes) ||
               (uint64_t)strides[0] < rwidth_bytes)
            {
                return virtio_gpu_respond_error_locked(dev, slot,
                        HS_COMMON_VIRTIO_GPU_ERR_INVALID_PARAMETER);
            }
        }
        uint64_t off0 = offsets[0];
        uint64_t tmp = 0;
        uint64_t row = 0;
        if(hs_common_virtio_gpu_u64_mul_overflow((uint64_t)ry, strides[0], &row) ||
           hs_common_virtio_gpu_u64_add_overflow(off0, row, &tmp))
        {
            return virtio_gpu_respond_error_locked(dev, slot,
                    HS_COMMON_VIRTIO_GPU_ERR_INVALID_PARAMETER);
        }
        off0 = tmp;
        if(hs_common_virtio_gpu_u64_mul_overflow((uint64_t)rx, bpp, &row) ||
           hs_common_virtio_gpu_u64_add_overflow(off0, row, &tmp))
        {
            return virtio_gpu_respond_error_locked(dev, slot,
                    HS_COMMON_VIRTIO_GPU_ERR_INVALID_PARAMETER);
        }
        off0 = tmp;
        uint64_t span = 0;
        if(hs_common_virtio_gpu_u64_mul_overflow((uint64_t)rh, strides[0], &span) ||
           hs_common_virtio_gpu_u64_add_overflow(off0, span, &tmp) ||
           tmp > res->size)
        {
            return virtio_gpu_respond_error_locked(dev, slot,
                    HS_COMMON_VIRTIO_GPU_ERR_INVALID_PARAMETER);
        }
        for(uint32_t p = 1u; p < 4u; p++)
        {
            if(strides[p] == 0)
            {
                continue;
            }
            uint64_t rwidth_bytes = 0;
            if(rw != 0 &&
               (hs_common_virtio_gpu_u64_mul_overflow((uint64_t)rw, bpp, &rwidth_bytes) ||
                (uint64_t)strides[p] < rwidth_bytes))
            {
                return virtio_gpu_respond_error_locked(dev, slot,
                        HS_COMMON_VIRTIO_GPU_ERR_INVALID_PARAMETER);
            }
            uint64_t pspan = 0;
            if(hs_common_virtio_gpu_u64_mul_overflow((uint64_t)rh, strides[p], &pspan) ||
               hs_common_virtio_gpu_u64_add_overflow(offsets[p], pspan, &tmp) ||
               tmp > res->size)
            {
                return virtio_gpu_respond_error_locked(dev, slot,
                        HS_COMMON_VIRTIO_GPU_ERR_INVALID_PARAMETER);
            }
        }
        slot->scanout_cfg.x = rx;
        slot->scanout_cfg.y = ry;
        slot->scanout_cfg.width = rw;
        slot->scanout_cfg.height = rh;
        slot->scanout_cfg.resource_id = resource_id;
        slot->scanout_cfg.enabled = 1;
        slot->scanout_format = format;
        memcpy(slot->strides, strides, sizeof(strides));
        memcpy(slot->offsets, offsets, sizeof(offsets));
        slot->blob_size = res->size;
    }
    if(dev->backend->set_scanout == NULL)
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_UNSPEC);
    }
    uint64_t token = hs_common_virtio_gpu_prepare_op_locked(dev, slot,
            VIRTIO_GPU_OP_SET_SCANOUT_BLOB);
    int st = dev->backend->set_scanout(dev, token, slot,
            slot->scanout_id, &slot->scanout_cfg, slot->scanout_format,
            slot->strides, slot->offsets, slot->blob_size);
    if(st == HS_COMMON_VIRTIO_GPU_PENDING)
    {
        slot->pending = 1;
        return HS_COMMON_VIRTIO_OK;
    }
    return virtio_gpu_handle_completion_locked(dev, slot, st);
}

hs_common_virtio_error_t virtio_gpu_blob_cmd_map_locked(hs_common_virtio_gpu_t *dev,
        hs_common_virtio_gpu_slot_t *slot)
{
    if(!virtio_gpu_neg_locked(dev, HS_COMMON_VIRTIO_GPU_F_RESOURCE_BLOB) ||
       !virtio_gpu_shm_exists(dev))
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_INVALID_PARAMETER);
    }
    if(slot->chain.readable_len < 40u)
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_INVALID_PARAMETER);
    }
    uint8_t buf[40];
    if(hs_common_virtio_chain_read(&slot->chain, &dev->base.mem, 0, buf, sizeof(buf),
            NULL) != HS_COMMON_VIRTIO_OK)
    {
        virtio_gpu_slot_release_locked(slot);
        return HS_COMMON_VIRTIO_ERR_IO;
    }
    uint32_t resource_id = hs_common_virtio_decode_u32(buf + 24, false);
    uint64_t offset = hs_common_virtio_decode_u64(buf + 32, false);
    hs_common_virtio_gpu_resource_t *res = virtio_gpu_resource_find_locked(dev,
            resource_id);
    if(res == NULL || res->kind != 3u)
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_INVALID_RESOURCE_ID);
    }
    if(res->blob_mem != VIRTIO_GPU_BLOB_MEM_HOST3D ||
       (res->blob_flags & VIRTIO_GPU_BLOB_FLAG_USE_MAPPABLE) == 0 ||
       res->mapped != 0)
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_INVALID_PARAMETER);
    }
    if(virtio_gpu_neg_locked(dev, HS_COMMON_VIRTIO_GPU_F_BLOB_ALIGNMENT) &&
       (offset % dev->blob_alignment) != 0)
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_INVALID_PARAMETER);
    }
    uint64_t shm_base = 0, shm_len = 0;
    if(!virtio_gpu_shm_get(dev, &shm_base, &shm_len))
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_INVALID_PARAMETER);
    }
    uint64_t end = 0;
    if(hs_common_virtio_gpu_u64_add_overflow(offset, res->size, &end) || end > shm_len)
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_INVALID_PARAMETER);
    }
    if(dev->backend->map_blob == NULL)
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_UNSPEC);
    }
    slot->resource_id = resource_id;
    slot->blob_id = offset;
    slot->map_info = 0;
    uint64_t token = hs_common_virtio_gpu_prepare_op_locked(dev, slot,
            VIRTIO_GPU_OP_MAP_BLOB);
    int st = dev->backend->map_blob(dev, token, slot, resource_id,
            offset, &slot->map_info);
    if(st == HS_COMMON_VIRTIO_GPU_PENDING)
    {
        slot->pending = 1;
        return HS_COMMON_VIRTIO_OK;
    }
    return virtio_gpu_handle_completion_locked(dev, slot, st);
}

hs_common_virtio_error_t virtio_gpu_blob_cmd_unmap_locked(hs_common_virtio_gpu_t *dev,
        hs_common_virtio_gpu_slot_t *slot)
{
    if(!virtio_gpu_neg_locked(dev, HS_COMMON_VIRTIO_GPU_F_RESOURCE_BLOB) ||
       !virtio_gpu_shm_exists(dev))
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_INVALID_PARAMETER);
    }
    if(slot->chain.readable_len < 32u)
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_INVALID_PARAMETER);
    }
    uint8_t buf[32];
    if(hs_common_virtio_chain_read(&slot->chain, &dev->base.mem, 0, buf, sizeof(buf),
            NULL) != HS_COMMON_VIRTIO_OK)
    {
        virtio_gpu_slot_release_locked(slot);
        return HS_COMMON_VIRTIO_ERR_IO;
    }
    uint32_t resource_id = hs_common_virtio_decode_u32(buf + 24, false);
    hs_common_virtio_gpu_resource_t *res = virtio_gpu_resource_find_locked(dev,
            resource_id);
    if(res == NULL || res->kind != 3u)
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_INVALID_RESOURCE_ID);
    }
    if(res->mapped == 0)
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_INVALID_PARAMETER);
    }
    if(dev->backend->unmap_blob == NULL)
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_UNSPEC);
    }
    slot->resource_id = resource_id;
    uint64_t token = hs_common_virtio_gpu_prepare_op_locked(dev, slot,
            VIRTIO_GPU_OP_UNMAP_BLOB);
    int st = dev->backend->unmap_blob(dev, token, slot, resource_id);
    if(st == HS_COMMON_VIRTIO_GPU_PENDING)
    {
        slot->pending = 1;
        return HS_COMMON_VIRTIO_OK;
    }
    return virtio_gpu_handle_completion_locked(dev, slot, st);
}

hs_common_virtio_error_t virtio_gpu_blob_unref_start_locked(hs_common_virtio_gpu_t *dev,
        hs_common_virtio_gpu_slot_t *slot)
{
    hs_common_virtio_gpu_resource_t *res = virtio_gpu_resource_find_locked(dev,
            slot->resource_id);
    if(res == NULL)
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_INVALID_RESOURCE_ID);
    }
    slot->unref_phase = 0;
    slot->unref_scanout = 0;
    slot->unref_is_blob = (res->kind == 3u) ? 1u : 0u;
    slot->unref_is_3d = (res->kind == 2u) ? 1u : 0u;
    slot->op = VIRTIO_GPU_OP_UNREF;
    return virtio_gpu_blob_handle_locked(dev, slot);
}

hs_common_virtio_error_t virtio_gpu_blob_handle_locked(hs_common_virtio_gpu_t *dev,
        hs_common_virtio_gpu_slot_t *slot)
{
    for(;;)
    {
        if(slot->unref_phase == 10u)
        {
            if(slot->scanout_id < VIRTIO_GPU_MAX_SCANOUTS)
            {
                hs_common_virtio_gpu_scanout_state_t *so =
                        &dev->scanouts[slot->scanout_id];
                memset(so, 0, sizeof(*so));
            }
            slot->unref_phase = 0;
        }
        else if(slot->unref_phase == 11u)
        {
            hs_common_virtio_gpu_resource_t *res = virtio_gpu_resource_find_locked(dev,
                    slot->resource_id);
            if(res != NULL)
            {
                res->mapped = 0;
                res->mapped_offset = 0;
            }
            slot->unref_phase = 2;
        }
        else if(slot->unref_phase == 12u)
        {
            hs_common_virtio_gpu_resource_t *res = virtio_gpu_resource_find_locked(dev,
                    slot->resource_id);
            if(res != NULL)
            {
                memset(res, 0, sizeof(*res));
            }
            return virtio_gpu_respond_locked(dev, slot, VIRTIO_GPU_RESP_OK_NODATA,
                    NULL, 0);
        }
        if(slot->unref_phase == 0u)
        {
            bool found = false;
            for(uint32_t i = slot->unref_scanout; i < dev->num_scanouts; i++)
            {
                if(dev->scanouts[i].enabled != 0 &&
                   dev->scanouts[i].resource_id == slot->resource_id)
                {
                    slot->unref_scanout = i + 1u;
                    slot->scanout_id = i;
                    found = true;
                    break;
                }
            }
            if(found)
            {
                hs_common_virtio_gpu_scanout_cfg_t zero_cfg;
                memset(&zero_cfg, 0, sizeof(zero_cfg));
                uint32_t zero_strides[4] = { 0, 0, 0, 0 };
                uint32_t zero_offsets[4] = { 0, 0, 0, 0 };
                if(dev->backend->set_scanout == NULL)
                {
                    slot->unref_phase = 10u;
                    continue;
                }
                uint64_t token = hs_common_virtio_gpu_prepare_op_locked(dev, slot,
                        VIRTIO_GPU_OP_UNREF);
                int st = dev->backend->set_scanout(dev, token, slot,
                        slot->scanout_id, &zero_cfg, 0, zero_strides, zero_offsets, 0);
                if(st == HS_COMMON_VIRTIO_GPU_PENDING)
                {
                    slot->unref_phase = 10u;
                    slot->pending = 1;
                    return HS_COMMON_VIRTIO_OK;
                }
                if(st != 0)
                {
                    return virtio_gpu_respond_error_locked(dev, slot,
                            (uint32_t)virtio_gpu_map_backend_error(st));
                }
                slot->unref_phase = 10u;
                continue;
            }
            slot->unref_phase = 1u;
        }
        if(slot->unref_phase == 1u)
        {
            hs_common_virtio_gpu_resource_t *res = virtio_gpu_resource_find_locked(dev,
                    slot->resource_id);
            if(res != NULL && res->mapped != 0 && dev->backend->unmap_blob != NULL)
            {
                uint64_t token = hs_common_virtio_gpu_prepare_op_locked(dev, slot,
                        VIRTIO_GPU_OP_UNREF);
                int st = dev->backend->unmap_blob(dev, token, slot,
                        slot->resource_id);
                if(st == HS_COMMON_VIRTIO_GPU_PENDING)
                {
                    slot->unref_phase = 11u;
                    slot->pending = 1;
                    return HS_COMMON_VIRTIO_OK;
                }
                if(st != 0)
                {
                    return virtio_gpu_respond_error_locked(dev, slot,
                            (uint32_t)virtio_gpu_map_backend_error(st));
                }
                slot->unref_phase = 11u;
                continue;
            }
            slot->unref_phase = 2u;
        }
        if(slot->unref_phase == 2u)
        {
            if(dev->backend->resource_unref != NULL)
            {
                uint64_t token = hs_common_virtio_gpu_prepare_op_locked(dev, slot,
                        VIRTIO_GPU_OP_UNREF);
                int st = dev->backend->resource_unref(dev, token, slot,
                        slot->resource_id, (int)slot->unref_is_blob,
                        (int)slot->unref_is_3d);
                if(st == HS_COMMON_VIRTIO_GPU_PENDING)
                {
                    slot->unref_phase = 12u;
                    slot->pending = 1;
                    return HS_COMMON_VIRTIO_OK;
                }
                if(st != 0)
                {
                    return virtio_gpu_respond_error_locked(dev, slot,
                            (uint32_t)virtio_gpu_map_backend_error(st));
                }
            }
            slot->unref_phase = 12u;
            continue;
        }
        if(slot->unref_phase == 12u)
        {
            continue;
        }
        slot->unref_phase = 12u;
    }
}
