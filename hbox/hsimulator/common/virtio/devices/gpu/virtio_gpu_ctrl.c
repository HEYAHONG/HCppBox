/***************************************************************
 * Name:      virtio_gpu_ctrl.c
 * Purpose:   实现virtio-gpu controlq/cursorq请求解析与分派
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_gpu_internal.h"
#include <string.h>

#define VIRTIO_GPU_LOOP_LIMIT 16u
#define VIRTIO_GPU_CAPSET_CHUNK 256u

static uint32_t hs_common_gpu_rd32(const uint8_t *buf, uint32_t off)
{
    return hs_common_virtio_decode_u32(buf + off, false);
}

static uint64_t hs_common_gpu_rd64(const uint8_t *buf, uint32_t off)
{
    return hs_common_virtio_decode_u64(buf + off, false);
}

static void hs_common_gpu_wr32(uint8_t *buf, uint32_t v)
{
    hs_common_virtio_encode_u32(buf, v, false);
}

static hs_common_virtio_error_t hs_common_gpu_read_req_locked(hs_common_virtio_gpu_t *dev,
        hs_common_virtio_gpu_slot_t *slot, uint32_t off, uint8_t *buf, size_t len)
{
    if(hs_common_virtio_chain_read(&slot->chain, &dev->base.mem, off, buf, len,
            NULL) != HS_COMMON_VIRTIO_OK)
    {
        virtio_gpu_slot_release_locked(slot);
        return HS_COMMON_VIRTIO_ERR_IO;
    }
    return HS_COMMON_VIRTIO_OK;
}

static bool hs_common_gpu_u64_add(uint64_t a, uint64_t b, uint64_t *out)
{
    if(a > UINT64_MAX - b)
    {
        return false;
    }
    *out = a + b;
    return true;
}

static bool hs_common_gpu_u64_mul(uint64_t a, uint64_t b, uint64_t *out)
{
    if(a != 0 && b > UINT64_MAX / a)
    {
        return false;
    }
    *out = a * b;
    return true;
}

static bool hs_common_gpu_read_backing_locked(hs_common_virtio_gpu_t *dev,
        const hs_common_virtio_gpu_resource_t *res, uint64_t offset,
        uint8_t *buf, uint32_t len)
{
    if(res == NULL || buf == NULL)
    {
        return false;
    }
    if(offset > res->backing_total || (uint64_t)len > res->backing_total - offset)
    {
        return false;
    }
    uint64_t pos = offset;
    uint32_t done = 0;
    for(uint32_t i = 0; i < res->backing_count && done < len; i++)
    {
        uint64_t elen = res->backing[i].length;
        if(pos >= elen)
        {
            pos -= elen;
            continue;
        }
        uint32_t skip = (uint32_t)pos;
        uint32_t avail = res->backing[i].length - skip;
        uint32_t take = avail < (len - done) ? avail : (len - done);
        if(hs_common_virtio_guest_mem_read(&dev->base.mem,
                res->backing[i].addr + skip, buf + done, take) != HS_COMMON_VIRTIO_OK)
        {
            return false;
        }
        done += take;
        pos = 0;
    }
    return done == len;
}

static hs_common_virtio_error_t hs_common_gpu_cmd_get_display_info_locked(
        hs_common_virtio_gpu_t *dev, hs_common_virtio_gpu_slot_t *slot)
{
    if(slot->chain.writable_len < 408u)
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_INVALID_PARAMETER);
    }
    uint8_t payload[384];
    memset(payload, 0, sizeof(payload));
    uint64_t token = hs_common_virtio_gpu_prepare_op_locked(dev, slot, VIRTIO_GPU_OP_NONE);
    for(uint32_t i = 0; i < dev->num_scanouts; i++)
    {
        hs_common_virtio_gpu_scanout_cfg_t info;
        memset(&info, 0, sizeof(info));
        if(dev->backend->get_display_info != NULL)
        {
            int st = dev->backend->get_display_info(dev, token, slot,
                    i, &info);
            if(st == HS_COMMON_VIRTIO_GPU_PENDING)
            {
                return virtio_gpu_respond_error_locked(dev, slot,
                        HS_COMMON_VIRTIO_GPU_ERR_UNSPEC);
            }
            if(st != 0)
            {
                return virtio_gpu_respond_error_locked(dev, slot,
                        (uint32_t)virtio_gpu_map_backend_error(st));
            }
        }
        uint8_t *p = payload + i * 24u;
        hs_common_gpu_wr32(p + 0, info.x);
        hs_common_gpu_wr32(p + 4, info.y);
        hs_common_gpu_wr32(p + 8, info.width);
        hs_common_gpu_wr32(p + 12, info.height);
        hs_common_gpu_wr32(p + 16, info.enabled ? 1u : 0u);
        hs_common_gpu_wr32(p + 20, 0);
    }
    return virtio_gpu_respond_locked(dev, slot, VIRTIO_GPU_RESP_OK_DISPLAY_INFO,
            payload, sizeof(payload));
}

static hs_common_virtio_error_t hs_common_gpu_cmd_get_capset_locked(hs_common_virtio_gpu_t *dev,
        hs_common_virtio_gpu_slot_t *slot)
{
    if(slot->chain.readable_len < 32u)
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_INVALID_PARAMETER);
    }
    uint8_t buf[32];
    hs_common_virtio_error_t err = hs_common_gpu_read_req_locked(dev, slot, 0, buf, sizeof(buf));
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    uint32_t capset_id = hs_common_gpu_rd32(buf, 24);
    uint32_t capset_version = hs_common_gpu_rd32(buf, 28);
    uint64_t token = hs_common_virtio_gpu_prepare_op_locked(dev, slot, VIRTIO_GPU_OP_NONE);
    hs_common_virtio_gpu_capset_cache_t *match = NULL;
    for(uint32_t i = 0; i < dev->num_capsets && i < HS_COMMON_VIRTIO_GPU_MAX_CAPSETS; i++)
    {
        if(dev->capsets[i].valid && dev->capsets[i].capset_id == capset_id)
        {
            match = &dev->capsets[i];
            break;
        }
    }
    if(match == NULL && dev->backend->get_capset_info != NULL)
    {
        for(uint32_t i = 0; i < dev->num_capsets && i < HS_COMMON_VIRTIO_GPU_MAX_CAPSETS; i++)
        {
            slot->capset_id = 0;
            slot->capset_max_version = 0;
            slot->capset_max_size = 0;
            int st = dev->backend->get_capset_info(dev, token, slot, i,
                    &slot->capset_id, &slot->capset_max_version, &slot->capset_max_size);
            if(st != 0)
            {
                break;
            }
            dev->capsets[i].valid = 1;
            dev->capsets[i].capset_id = slot->capset_id;
            dev->capsets[i].max_version = slot->capset_max_version;
            dev->capsets[i].max_size = slot->capset_max_size;
            if(slot->capset_id == capset_id)
            {
                match = &dev->capsets[i];
                break;
            }
        }
    }
    if(match == NULL || match->capset_id < 1u || match->capset_id > 5u ||
       capset_version > match->max_version ||
       match->max_size > dev->max_capset_size)
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_INVALID_PARAMETER);
    }
    uint64_t need = 24u + (uint64_t)match->max_size;
    if(need > slot->chain.writable_len)
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_INVALID_PARAMETER);
    }
    if(dev->backend->read_capset == NULL)
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_UNSPEC);
    }
    uint32_t done = 0;
    while(done < match->max_size)
    {
        uint32_t chunk = match->max_size - done;
        if(chunk > VIRTIO_GPU_CAPSET_CHUNK)
        {
            chunk = VIRTIO_GPU_CAPSET_CHUNK;
        }
        uint32_t copied = 0;
        int st = dev->backend->read_capset(dev, token, slot,
                capset_id, capset_version, done, dev->copy_chunk, chunk, &copied);
        if(st == HS_COMMON_VIRTIO_GPU_PENDING || st != 0 || copied != chunk)
        {
            return virtio_gpu_respond_error_locked(dev, slot,
                    HS_COMMON_VIRTIO_GPU_ERR_UNSPEC);
        }
        if(hs_common_virtio_chain_write(&slot->chain, &dev->base.mem, 24u + done,
                dev->copy_chunk, chunk, NULL) != HS_COMMON_VIRTIO_OK)
        {
            virtio_gpu_slot_release_locked(slot);
            return HS_COMMON_VIRTIO_ERR_IO;
        }
        done += chunk;
    }
    uint8_t hdr[24];
    memset(hdr, 0, sizeof(hdr));
    hs_common_gpu_wr32(hdr + 0, VIRTIO_GPU_RESP_OK_CAPSET);
    if((slot->req_flags & VIRTIO_GPU_FLAG_FENCE) != 0)
    {
        hs_common_gpu_wr32(hdr + 4, VIRTIO_GPU_FLAG_FENCE);
        hs_common_virtio_encode_u64(hdr + 8, slot->fence_id, false);
    }
    hs_common_gpu_wr32(hdr + 16, slot->req_ctx_id);
    if(hs_common_virtio_chain_write(&slot->chain, &dev->base.mem, 0, hdr, sizeof(hdr),
            NULL) != HS_COMMON_VIRTIO_OK)
    {
        virtio_gpu_slot_release_locked(slot);
        return HS_COMMON_VIRTIO_ERR_IO;
    }
    return virtio_gpu_complete_slot_locked(dev, slot, (uint32_t)need, true);
}

static hs_common_virtio_error_t hs_common_gpu_cmd_transfer_2d_locked(hs_common_virtio_gpu_t *dev,
        hs_common_virtio_gpu_slot_t *slot)
{
    if(slot->chain.readable_len < 56u)
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_INVALID_PARAMETER);
    }
    uint8_t buf[56];
    hs_common_virtio_error_t err = hs_common_gpu_read_req_locked(dev, slot, 0, buf, sizeof(buf));
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    uint32_t rx = hs_common_gpu_rd32(buf, 24);
    uint32_t ry = hs_common_gpu_rd32(buf, 28);
    uint32_t rw = hs_common_gpu_rd32(buf, 32);
    uint32_t rh = hs_common_gpu_rd32(buf, 36);
    uint64_t offset = hs_common_gpu_rd64(buf, 40);
    uint32_t resource_id = hs_common_gpu_rd32(buf, 48);
    hs_common_virtio_gpu_resource_t *res = virtio_gpu_resource_find_locked(dev,
            resource_id);
    if(res == NULL || res->kind != 1u || res->backing_count == 0)
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_INVALID_RESOURCE_ID);
    }
    if(rw == 0 || rh == 0 ||
       (uint64_t)rx + rw > res->width || (uint64_t)ry + rh > res->height)
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_INVALID_PARAMETER);
    }
    uint64_t stride = (uint64_t)res->width * 4u;
    uint64_t last_row = 0, tail = 0, total_end = 0;
    if(!hs_common_gpu_u64_mul((uint64_t)(rh - 1u), stride, &last_row) ||
       !hs_common_gpu_u64_mul((uint64_t)rw, 4u, &tail) ||
       !hs_common_gpu_u64_add(offset, last_row, &total_end) ||
       !hs_common_gpu_u64_add(total_end, tail, &total_end) ||
       total_end > res->backing_total)
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_INVALID_PARAMETER);
    }
    if(dev->backend->resource_write == NULL)
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_UNSPEC);
    }
    uint64_t token = hs_common_virtio_gpu_prepare_op_locked(dev, slot, VIRTIO_GPU_OP_NONE);
    uint32_t row_bytes = rw * 4u;
    for(uint32_t h = 0; h < rh; h++)
    {
        uint64_t row_off = 0;
        if(!hs_common_gpu_u64_mul((uint64_t)h, stride, &row_off) ||
           !hs_common_gpu_u64_add(offset, row_off, &row_off))
        {
            return virtio_gpu_respond_error_locked(dev, slot,
                    HS_COMMON_VIRTIO_GPU_ERR_INVALID_PARAMETER);
        }
        uint64_t dst_off = 0;
        if(!hs_common_gpu_u64_mul((uint64_t)(ry + h), stride, &dst_off) ||
           !hs_common_gpu_u64_add(dst_off, (uint64_t)rx * 4u, &dst_off))
        {
            return virtio_gpu_respond_error_locked(dev, slot,
                    HS_COMMON_VIRTIO_GPU_ERR_INVALID_PARAMETER);
        }
        uint32_t done = 0;
        while(done < row_bytes)
        {
            uint32_t chunk = row_bytes - done;
            if(chunk > HS_COMMON_VIRTIO_GPU_COPY_CHUNK)
            {
                chunk = HS_COMMON_VIRTIO_GPU_COPY_CHUNK;
            }
            if(!hs_common_gpu_read_backing_locked(dev, res, row_off + done, dev->copy_chunk, chunk))
            {
                return virtio_gpu_respond_error_locked(dev, slot,
                        HS_COMMON_VIRTIO_GPU_ERR_UNSPEC);
            }
            int st = dev->backend->resource_write(dev, token, slot,
                    resource_id, dst_off + done, dev->copy_chunk, chunk);
            if(st == HS_COMMON_VIRTIO_GPU_PENDING)
            {
                return virtio_gpu_respond_error_locked(dev, slot,
                        HS_COMMON_VIRTIO_GPU_ERR_UNSPEC);
            }
            if(st != 0)
            {
                return virtio_gpu_respond_error_locked(dev, slot,
                        (uint32_t)virtio_gpu_map_backend_error(st));
            }
            done += chunk;
        }
    }
    return virtio_gpu_respond_locked(dev, slot, VIRTIO_GPU_RESP_OK_NODATA, NULL, 0);
}

static hs_common_virtio_error_t hs_common_gpu_cmd_attach_locked(hs_common_virtio_gpu_t *dev,
        hs_common_virtio_gpu_slot_t *slot)
{
    if(slot->chain.readable_len < 32u)
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_INVALID_PARAMETER);
    }
    uint8_t buf[32];
    hs_common_virtio_error_t err = hs_common_gpu_read_req_locked(dev, slot, 0, buf, sizeof(buf));
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    uint32_t resource_id = hs_common_gpu_rd32(buf, 24);
    uint32_t nr = hs_common_gpu_rd32(buf, 28);
    uint64_t total = 32u + (uint64_t)nr * 16u;
    if(total < 32u || total > slot->chain.readable_len)
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_INVALID_PARAMETER);
    }
    hs_common_virtio_gpu_resource_t *res = virtio_gpu_resource_find_locked(dev,
            resource_id);
    if(res == NULL)
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_INVALID_RESOURCE_ID);
    }
    if(res->backing_count != 0)
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_UNSPEC);
    }
    if(nr == 0)
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_INVALID_PARAMETER);
    }
    if(nr > dev->max_backing_entries)
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_OUT_OF_MEMORY);
    }
    if(res->kind == 3u && res->blob_mem == VIRTIO_GPU_BLOB_MEM_HOST3D)
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_INVALID_PARAMETER);
    }
    uint64_t total_len = 0;
    for(uint32_t i = 0; i < nr; i++)
    {
        uint8_t ebuf[16];
        uint64_t off = 32u + (uint64_t)i * 16u;
        if(hs_common_gpu_read_req_locked(dev, slot, (uint32_t)off, ebuf, sizeof(ebuf)) !=
           HS_COMMON_VIRTIO_OK)
        {
            return HS_COMMON_VIRTIO_ERR_IO;
        }
        uint64_t addr = hs_common_gpu_rd64(ebuf, 0);
        uint32_t length = hs_common_gpu_rd32(ebuf, 8);
        uint64_t end = 0;
        if(length == 0 || !hs_common_gpu_u64_add(addr, length, &end))
        {
            return virtio_gpu_respond_error_locked(dev, slot,
                    HS_COMMON_VIRTIO_GPU_ERR_INVALID_PARAMETER);
        }
        if(!hs_common_gpu_u64_add(total_len, length, &total_len))
        {
            return virtio_gpu_respond_error_locked(dev, slot,
                    HS_COMMON_VIRTIO_GPU_ERR_INVALID_PARAMETER);
        }
        slot->entries[i].addr = addr;
        slot->entries[i].length = length;
    }
    if(res->kind == 3u &&
       (res->blob_mem == VIRTIO_GPU_BLOB_MEM_GUEST ||
        res->blob_mem == VIRTIO_GPU_BLOB_MEM_HOST3D_GUEST) &&
       total_len < res->size)
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_INVALID_PARAMETER);
    }
    if(dev->backend->resource_attach_backing == NULL)
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_UNSPEC);
    }
    slot->resource_id = resource_id;
    slot->nr_entries = nr;
    uint64_t token = hs_common_virtio_gpu_prepare_op_locked(dev, slot, VIRTIO_GPU_OP_ATTACH);
    int st = dev->backend->resource_attach_backing(dev, token, slot,
            resource_id, slot->entries, nr);
    if(st == HS_COMMON_VIRTIO_GPU_PENDING)
    {
        slot->pending = 1;
        return HS_COMMON_VIRTIO_OK;
    }
    return virtio_gpu_handle_completion_locked(dev, slot, st);
}

static hs_common_virtio_error_t hs_common_gpu_cmd_set_scanout_locked(hs_common_virtio_gpu_t *dev,
        hs_common_virtio_gpu_slot_t *slot)
{
    if(slot->chain.readable_len < 48u)
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_INVALID_PARAMETER);
    }
    uint8_t buf[48];
    hs_common_virtio_error_t err = hs_common_gpu_read_req_locked(dev, slot, 0, buf, sizeof(buf));
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    uint32_t rx = hs_common_gpu_rd32(buf, 24);
    uint32_t ry = hs_common_gpu_rd32(buf, 28);
    uint32_t rw = hs_common_gpu_rd32(buf, 32);
    uint32_t rh = hs_common_gpu_rd32(buf, 36);
    uint32_t scanout_id = hs_common_gpu_rd32(buf, 40);
    uint32_t resource_id = hs_common_gpu_rd32(buf, 44);
    if(scanout_id >= dev->num_scanouts)
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_INVALID_SCANOUT_ID);
    }
    if(resource_id == 0)
    {
        memset(&slot->scanout_cfg, 0, sizeof(slot->scanout_cfg));
        memset(slot->strides, 0, sizeof(slot->strides));
        memset(slot->offsets, 0, sizeof(slot->offsets));
        slot->scanout_id = scanout_id;
        slot->resource_id = 0;
        slot->scanout_format = 0;
        slot->blob_size = 0;
    }
    else
    {
        hs_common_virtio_gpu_resource_t *res = virtio_gpu_resource_find_locked(dev,
                resource_id);
        if(res == NULL || res->kind != 1u)
        {
            return virtio_gpu_respond_error_locked(dev, slot,
                    HS_COMMON_VIRTIO_GPU_ERR_INVALID_RESOURCE_ID);
        }
        if(rw == 0 || rh == 0 ||
           (uint64_t)rx + rw > res->width || (uint64_t)ry + rh > res->height)
        {
            return virtio_gpu_respond_error_locked(dev, slot,
                    HS_COMMON_VIRTIO_GPU_ERR_INVALID_PARAMETER);
        }
        memset(&slot->scanout_cfg, 0, sizeof(slot->scanout_cfg));
        slot->scanout_cfg.x = rx;
        slot->scanout_cfg.y = ry;
        slot->scanout_cfg.width = rw;
        slot->scanout_cfg.height = rh;
        slot->scanout_cfg.resource_id = resource_id;
        slot->scanout_cfg.enabled = 1;
        slot->scanout_id = scanout_id;
        slot->resource_id = resource_id;
        slot->scanout_format = res->format;
        memset(slot->strides, 0, sizeof(slot->strides));
        memset(slot->offsets, 0, sizeof(slot->offsets));
        slot->blob_size = 0;
    }
    if(dev->backend->set_scanout == NULL)
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_UNSPEC);
    }
    static const uint32_t zero_strides[4] = { 0, 0, 0, 0 };
    static const uint32_t zero_offsets[4] = { 0, 0, 0, 0 };
    const uint32_t *strides = NULL;
    const uint32_t *offsets = NULL;
    if(slot->resource_id == 0)
    {
        strides = zero_strides;
        offsets = zero_offsets;
    }
    uint64_t token = hs_common_virtio_gpu_prepare_op_locked(dev, slot, VIRTIO_GPU_OP_SET_SCANOUT);
    int st = dev->backend->set_scanout(dev, token, slot,
            slot->scanout_id, &slot->scanout_cfg, slot->scanout_format,
            strides, offsets, slot->blob_size);
    if(st == HS_COMMON_VIRTIO_GPU_PENDING)
    {
        slot->pending = 1;
        return HS_COMMON_VIRTIO_OK;
    }
    return virtio_gpu_handle_completion_locked(dev, slot, st);
}

static hs_common_virtio_error_t hs_common_gpu_cmd_flush_locked(hs_common_virtio_gpu_t *dev,
        hs_common_virtio_gpu_slot_t *slot)
{
    if(slot->chain.readable_len < 48u)
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_INVALID_PARAMETER);
    }
    uint8_t buf[48];
    hs_common_virtio_error_t err = hs_common_gpu_read_req_locked(dev, slot, 0, buf, sizeof(buf));
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    uint32_t rx = hs_common_gpu_rd32(buf, 24);
    uint32_t ry = hs_common_gpu_rd32(buf, 28);
    uint32_t rw = hs_common_gpu_rd32(buf, 32);
    uint32_t rh = hs_common_gpu_rd32(buf, 36);
    uint32_t resource_id = hs_common_gpu_rd32(buf, 40);
    hs_common_virtio_gpu_resource_t *res = virtio_gpu_resource_find_locked(dev,
            resource_id);
    if(res == NULL)
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_INVALID_RESOURCE_ID);
    }
    if(res->kind == 1u &&
       ((uint64_t)rx + rw > res->width || (uint64_t)ry + rh > res->height))
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_INVALID_PARAMETER);
    }
    if(dev->backend->flush == NULL)
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_UNSPEC);
    }
    slot->resource_id = resource_id;
    slot->rect.x = rx;
    slot->rect.y = ry;
    slot->rect.width = rw;
    slot->rect.height = rh;
    uint64_t token = hs_common_virtio_gpu_prepare_op_locked(dev, slot, VIRTIO_GPU_OP_FLUSH);
    int st = dev->backend->flush(dev, token, slot, resource_id,
            &slot->rect);
    if(st == HS_COMMON_VIRTIO_GPU_PENDING)
    {
        slot->pending = 1;
        return HS_COMMON_VIRTIO_OK;
    }
    return virtio_gpu_handle_completion_locked(dev, slot, st);
}

static hs_common_virtio_error_t hs_common_gpu_cmd_create_2d_locked(hs_common_virtio_gpu_t *dev,
        hs_common_virtio_gpu_slot_t *slot)
{
    if(slot->chain.readable_len < 40u)
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_INVALID_PARAMETER);
    }
    uint8_t buf[40];
    hs_common_virtio_error_t err = hs_common_gpu_read_req_locked(dev, slot, 0, buf, sizeof(buf));
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    uint32_t resource_id = hs_common_gpu_rd32(buf, 24);
    uint32_t format = hs_common_gpu_rd32(buf, 28);
    uint32_t width = hs_common_gpu_rd32(buf, 32);
    uint32_t height = hs_common_gpu_rd32(buf, 36);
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
    uint64_t pixels = 0, bytes = 0;
    if(!virtio_gpu_format_valid(format) || width == 0 || height == 0 ||
       width > HS_COMMON_VIRTIO_GPU_MAX_DIM || height > HS_COMMON_VIRTIO_GPU_MAX_DIM ||
       !hs_common_gpu_u64_mul(width, height, &pixels) ||
       !hs_common_gpu_u64_mul(pixels, 4u, &bytes) ||
       bytes > HS_COMMON_VIRTIO_GPU_MAX_RESOURCE_BYTES)
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_INVALID_PARAMETER);
    }
    if(dev->backend->resource_create_2d == NULL)
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_UNSPEC);
    }
    slot->resource_id = resource_id;
    slot->format = format;
    slot->width = width;
    slot->height = height;
    uint64_t token = hs_common_virtio_gpu_prepare_op_locked(dev, slot, VIRTIO_GPU_OP_CREATE_2D);
    int st = dev->backend->resource_create_2d(dev, token, slot,
            resource_id, format, width, height);
    if(st == HS_COMMON_VIRTIO_GPU_PENDING)
    {
        slot->pending = 1;
        return HS_COMMON_VIRTIO_OK;
    }
    return virtio_gpu_handle_completion_locked(dev, slot, st);
}

static hs_common_virtio_error_t hs_common_gpu_cmd_get_edid_locked(hs_common_virtio_gpu_t *dev,
        hs_common_virtio_gpu_slot_t *slot)
{
    if(!virtio_gpu_neg_locked(dev, HS_COMMON_VIRTIO_GPU_F_EDID))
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
    hs_common_virtio_error_t err = hs_common_gpu_read_req_locked(dev, slot, 0, buf, sizeof(buf));
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    uint32_t scanout = hs_common_gpu_rd32(buf, 24);
    if(scanout >= dev->num_scanouts)
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_INVALID_PARAMETER);
    }
    if(slot->chain.writable_len < 1056u)
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_INVALID_PARAMETER);
    }
    memset(slot->edid, 0, sizeof(slot->edid));
    slot->edid_size = 0;
    slot->scanout_id = scanout;
    uint64_t token = hs_common_virtio_gpu_prepare_op_locked(dev, slot, VIRTIO_GPU_OP_EDID);
    int st = dev->backend->get_edid != NULL ?
            dev->backend->get_edid(dev, token, slot, scanout,
                    slot->edid, &slot->edid_size) :
            HS_COMMON_VIRTIO_GPU_ERR_UNSPEC;
    if(st == HS_COMMON_VIRTIO_GPU_PENDING)
    {
        slot->pending = 1;
        return HS_COMMON_VIRTIO_OK;
    }
    return virtio_gpu_handle_completion_locked(dev, slot, st);
}

static hs_common_virtio_error_t hs_common_gpu_cmd_get_capset_info_locked(
        hs_common_virtio_gpu_t *dev, hs_common_virtio_gpu_slot_t *slot)
{
    if(slot->chain.readable_len < 32u)
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_INVALID_PARAMETER);
    }
    uint8_t buf[32];
    hs_common_virtio_error_t err = hs_common_gpu_read_req_locked(dev, slot, 0, buf, sizeof(buf));
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    uint32_t index = hs_common_gpu_rd32(buf, 24);
    if(index >= dev->num_capsets)
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_INVALID_PARAMETER);
    }
    if(slot->chain.writable_len < 40u)
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_INVALID_PARAMETER);
    }
    slot->capset_index = index;
    slot->capset_id = 0;
    slot->capset_max_version = 0;
    slot->capset_max_size = 0;
    if(dev->backend->get_capset_info == NULL)
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_UNSPEC);
    }
    uint64_t token = hs_common_virtio_gpu_prepare_op_locked(dev, slot, VIRTIO_GPU_OP_CAPSET_INFO);
    int st = dev->backend->get_capset_info(dev, token, slot, index,
            &slot->capset_id, &slot->capset_max_version, &slot->capset_max_size);
    if(st == HS_COMMON_VIRTIO_GPU_PENDING)
    {
        slot->pending = 1;
        return HS_COMMON_VIRTIO_OK;
    }
    return virtio_gpu_handle_completion_locked(dev, slot, st);
}

static hs_common_virtio_error_t hs_common_gpu_cmd_uuid_locked(hs_common_virtio_gpu_t *dev,
        hs_common_virtio_gpu_slot_t *slot)
{
    if(!virtio_gpu_neg_locked(dev, HS_COMMON_VIRTIO_GPU_F_RESOURCE_UUID))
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
    hs_common_virtio_error_t err = hs_common_gpu_read_req_locked(dev, slot, 0, buf, sizeof(buf));
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    uint32_t resource_id = hs_common_gpu_rd32(buf, 24);
    hs_common_virtio_gpu_resource_t *res = virtio_gpu_resource_find_locked(dev,
            resource_id);
    if(res == NULL)
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_INVALID_RESOURCE_ID);
    }
    if(slot->chain.writable_len < 40u)
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_INVALID_PARAMETER);
    }
    slot->resource_id = resource_id;
    if(res->uuid_valid != 0)
    {
        memcpy(slot->uuid, res->uuid, 16);
        return virtio_gpu_respond_locked(dev, slot, VIRTIO_GPU_RESP_OK_RESOURCE_UUID,
                slot->uuid, 16);
    }
    if(dev->backend->resource_uuid == NULL)
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_UNSPEC);
    }
    memset(slot->uuid, 0, sizeof(slot->uuid));
    uint64_t token = hs_common_virtio_gpu_prepare_op_locked(dev, slot, VIRTIO_GPU_OP_UUID);
    int st = dev->backend->resource_uuid(dev, token, slot,
            resource_id, slot->uuid);
    if(st == HS_COMMON_VIRTIO_GPU_PENDING)
    {
        slot->pending = 1;
        return HS_COMMON_VIRTIO_OK;
    }
    return virtio_gpu_handle_completion_locked(dev, slot, st);
}

static hs_common_virtio_error_t hs_common_gpu_cmd_detach_locked(hs_common_virtio_gpu_t *dev,
        hs_common_virtio_gpu_slot_t *slot)
{
    if(slot->chain.readable_len < 32u)
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_INVALID_PARAMETER);
    }
    uint8_t buf[32];
    hs_common_virtio_error_t err = hs_common_gpu_read_req_locked(dev, slot, 0, buf, sizeof(buf));
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    uint32_t resource_id = hs_common_gpu_rd32(buf, 24);
    hs_common_virtio_gpu_resource_t *res = virtio_gpu_resource_find_locked(dev,
            resource_id);
    if(res == NULL)
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_INVALID_RESOURCE_ID);
    }
    slot->resource_id = resource_id;
    if(dev->backend->resource_detach_backing == NULL)
    {
        return virtio_gpu_handle_completion_locked(dev, slot, 0);
    }
    uint64_t token = hs_common_virtio_gpu_prepare_op_locked(dev, slot, VIRTIO_GPU_OP_DETACH);
    int st = dev->backend->resource_detach_backing(dev, token, slot,
            resource_id);
    if(st == HS_COMMON_VIRTIO_GPU_PENDING)
    {
        slot->pending = 1;
        return HS_COMMON_VIRTIO_OK;
    }
    return virtio_gpu_handle_completion_locked(dev, slot, st);
}

static hs_common_virtio_error_t hs_common_gpu_cmd_unref_locked(hs_common_virtio_gpu_t *dev,
        hs_common_virtio_gpu_slot_t *slot)
{
    if(slot->chain.readable_len < 32u)
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_INVALID_PARAMETER);
    }
    uint8_t buf[32];
    hs_common_virtio_error_t err = hs_common_gpu_read_req_locked(dev, slot, 0, buf, sizeof(buf));
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    slot->resource_id = hs_common_gpu_rd32(buf, 24);
    return virtio_gpu_blob_unref_start_locked(dev, slot);
}

static hs_common_virtio_error_t hs_common_gpu_cmd_ctx_create_locked(hs_common_virtio_gpu_t *dev,
        hs_common_virtio_gpu_slot_t *slot)
{
    if(slot->chain.readable_len < 96u)
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_INVALID_PARAMETER);
    }
    uint8_t buf[96];
    hs_common_virtio_error_t err = hs_common_gpu_read_req_locked(dev, slot, 0, buf, sizeof(buf));
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    uint32_t nlen = hs_common_gpu_rd32(buf, 24);
    uint32_t context_init = hs_common_gpu_rd32(buf, 28);
    if(nlen > 64u)
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_INVALID_PARAMETER);
    }
    if(virtio_gpu_context_find_locked(dev, slot->req_ctx_id) != NULL)
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_INVALID_CONTEXT_ID);
    }
    if(virtio_gpu_context_alloc_locked(dev) == NULL)
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_OUT_OF_MEMORY);
    }
    memset(slot->debug_name, 0, sizeof(slot->debug_name));
    memcpy(slot->debug_name, buf + 32, nlen);
    slot->debug_name[nlen] = '\0';
    slot->context_init = context_init;
    if(dev->backend->ctx_create == NULL)
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_UNSPEC);
    }
    uint64_t token = hs_common_virtio_gpu_prepare_op_locked(dev, slot, VIRTIO_GPU_OP_CTX_CREATE);
    int st = dev->backend->ctx_create(dev, token, slot,
            slot->req_ctx_id, context_init, slot->debug_name);
    if(st == HS_COMMON_VIRTIO_GPU_PENDING)
    {
        slot->pending = 1;
        return HS_COMMON_VIRTIO_OK;
    }
    return virtio_gpu_handle_completion_locked(dev, slot, st);
}

static hs_common_virtio_error_t hs_common_gpu_cmd_ctx_destroy_locked(hs_common_virtio_gpu_t *dev,
        hs_common_virtio_gpu_slot_t *slot)
{
    if(virtio_gpu_context_find_locked(dev, slot->req_ctx_id) == NULL)
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_INVALID_CONTEXT_ID);
    }
    if(dev->backend->ctx_destroy == NULL)
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_UNSPEC);
    }
    uint64_t token = hs_common_virtio_gpu_prepare_op_locked(dev, slot, VIRTIO_GPU_OP_CTX_DESTROY);
    int st = dev->backend->ctx_destroy(dev, token, slot, slot->req_ctx_id);
    if(st == HS_COMMON_VIRTIO_GPU_PENDING)
    {
        slot->pending = 1;
        return HS_COMMON_VIRTIO_OK;
    }
    return virtio_gpu_handle_completion_locked(dev, slot, st);
}

static hs_common_virtio_error_t hs_common_gpu_cmd_ctx_resource_locked(
        hs_common_virtio_gpu_t *dev, hs_common_virtio_gpu_slot_t *slot, bool attach)
{
    if(slot->chain.readable_len < 32u)
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_INVALID_PARAMETER);
    }
    uint8_t buf[32];
    hs_common_virtio_error_t err = hs_common_gpu_read_req_locked(dev, slot, 0, buf, sizeof(buf));
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    uint32_t resource_id = hs_common_gpu_rd32(buf, 24);
    if(virtio_gpu_context_find_locked(dev, slot->req_ctx_id) == NULL)
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_INVALID_CONTEXT_ID);
    }
    if(virtio_gpu_resource_find_locked(dev, resource_id) == NULL)
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_INVALID_RESOURCE_ID);
    }
    int (*cb)(hs_common_virtio_gpu_t *, uint64_t, void *, uint32_t, uint32_t) =
            attach ? dev->backend->ctx_attach_resource :
                     dev->backend->ctx_detach_resource;
    if(cb == NULL)
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_UNSPEC);
    }
    slot->resource_id = resource_id;
    uint64_t token = hs_common_virtio_gpu_prepare_op_locked(dev, slot,
            attach ? VIRTIO_GPU_OP_CTX_ATTACH : VIRTIO_GPU_OP_CTX_DETACH);
    int st = cb(dev, token, slot, slot->req_ctx_id, resource_id);
    if(st == HS_COMMON_VIRTIO_GPU_PENDING)
    {
        slot->pending = 1;
        return HS_COMMON_VIRTIO_OK;
    }
    return virtio_gpu_handle_completion_locked(dev, slot, st);
}

static hs_common_virtio_error_t hs_common_gpu_cmd_create_3d_locked(hs_common_virtio_gpu_t *dev,
        hs_common_virtio_gpu_slot_t *slot)
{
    if(slot->chain.readable_len < 72u)
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_INVALID_PARAMETER);
    }
    uint8_t buf[72];
    hs_common_virtio_error_t err = hs_common_gpu_read_req_locked(dev, slot, 0, buf, sizeof(buf));
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    uint32_t resource_id = hs_common_gpu_rd32(buf, 24);
    uint32_t flags = hs_common_gpu_rd32(buf, 64);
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
    if((flags & ~VIRTIO_GPU_RESOURCE_FLAG_Y_0_TOP) != 0)
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_INVALID_PARAMETER);
    }
    memset(&slot->args3d, 0, sizeof(slot->args3d));
    slot->args3d.resource_id = resource_id;
    slot->args3d.target = hs_common_gpu_rd32(buf, 28);
    slot->args3d.format = hs_common_gpu_rd32(buf, 32);
    slot->args3d.bind = hs_common_gpu_rd32(buf, 36);
    slot->args3d.width = hs_common_gpu_rd32(buf, 40);
    slot->args3d.height = hs_common_gpu_rd32(buf, 44);
    slot->args3d.depth = hs_common_gpu_rd32(buf, 48);
    slot->args3d.array_size = hs_common_gpu_rd32(buf, 52);
    slot->args3d.last_level = hs_common_gpu_rd32(buf, 56);
    slot->args3d.nr_samples = hs_common_gpu_rd32(buf, 60);
    slot->args3d.flags = flags;
    if(dev->backend->resource_create_3d == NULL)
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_UNSPEC);
    }
    slot->resource_id = resource_id;
    uint64_t token = hs_common_virtio_gpu_prepare_op_locked(dev, slot, VIRTIO_GPU_OP_CREATE_3D);
    int st = dev->backend->resource_create_3d(dev, token, slot,
            resource_id, &slot->args3d);
    if(st == HS_COMMON_VIRTIO_GPU_PENDING)
    {
        slot->pending = 1;
        return HS_COMMON_VIRTIO_OK;
    }
    return virtio_gpu_handle_completion_locked(dev, slot, st);
}

static hs_common_virtio_error_t hs_common_gpu_cmd_transfer_3d_locked(hs_common_virtio_gpu_t *dev,
        hs_common_virtio_gpu_slot_t *slot, bool to_host)
{
    if(slot->chain.readable_len < 72u)
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_INVALID_PARAMETER);
    }
    uint8_t buf[72];
    hs_common_virtio_error_t err = hs_common_gpu_read_req_locked(dev, slot, 0, buf, sizeof(buf));
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    uint32_t bx = hs_common_gpu_rd32(buf, 24);
    uint32_t by = hs_common_gpu_rd32(buf, 28);
    uint32_t bz = hs_common_gpu_rd32(buf, 32);
    uint32_t bw = hs_common_gpu_rd32(buf, 36);
    uint32_t bh = hs_common_gpu_rd32(buf, 40);
    uint32_t bd = hs_common_gpu_rd32(buf, 44);
    uint64_t offset = hs_common_gpu_rd64(buf, 48);
    uint32_t resource_id = hs_common_gpu_rd32(buf, 56);
    if(virtio_gpu_context_find_locked(dev, slot->req_ctx_id) == NULL)
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_INVALID_CONTEXT_ID);
    }
    hs_common_virtio_gpu_resource_t *res = virtio_gpu_resource_find_locked(dev,
            resource_id);
    if(res == NULL || res->kind != 2u)
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_INVALID_RESOURCE_ID);
    }
    if(bw == 0 || bh == 0 || bd == 0 ||
       (uint64_t)bx + bw > UINT32_MAX || (uint64_t)by + bh > UINT32_MAX ||
       (uint64_t)bz + bd > UINT32_MAX)
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_INVALID_PARAMETER);
    }
    memset(&slot->transfer, 0, sizeof(slot->transfer));
    slot->transfer.x = bx;
    slot->transfer.y = by;
    slot->transfer.z = bz;
    slot->transfer.w = bw;
    slot->transfer.h = bh;
    slot->transfer.d = bd;
    slot->transfer.offset = offset;
    slot->transfer.resource_id = resource_id;
    slot->transfer.level = hs_common_gpu_rd32(buf, 60);
    slot->transfer.stride = hs_common_gpu_rd32(buf, 64);
    slot->transfer.layer_stride = hs_common_gpu_rd32(buf, 68);
    slot->resource_id = resource_id;
    slot->to_host = to_host ? 1u : 0u;
    if(dev->backend->transfer_3d == NULL)
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_UNSPEC);
    }
    uint64_t token = hs_common_virtio_gpu_prepare_op_locked(dev, slot, VIRTIO_GPU_OP_TRANSFER_3D);
    int st = dev->backend->transfer_3d(dev, token, slot,
            &dev->base.mem, slot->req_ctx_id, resource_id, &slot->transfer,
            to_host ? 1 : 0);
    if(st == HS_COMMON_VIRTIO_GPU_PENDING)
    {
        slot->pending = 1;
        return HS_COMMON_VIRTIO_OK;
    }
    return virtio_gpu_handle_completion_locked(dev, slot, st);
}

static hs_common_virtio_error_t hs_common_gpu_cmd_submit_3d_locked(hs_common_virtio_gpu_t *dev,
        hs_common_virtio_gpu_slot_t *slot)
{
    if(slot->chain.readable_len < 32u)
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_INVALID_PARAMETER);
    }
    uint8_t buf[32];
    hs_common_virtio_error_t err = hs_common_gpu_read_req_locked(dev, slot, 0, buf, sizeof(buf));
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    uint32_t size = hs_common_gpu_rd32(buf, 24);
    if(size == 0)
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_INVALID_PARAMETER);
    }
    if(size > HS_COMMON_VIRTIO_GPU_MAX_3D_CMD_SIZE)
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_OUT_OF_MEMORY);
    }
    if((uint64_t)size + 32u > slot->chain.readable_len)
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_INVALID_PARAMETER);
    }
    if(virtio_gpu_context_find_locked(dev, slot->req_ctx_id) == NULL)
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_INVALID_CONTEXT_ID);
    }
    if(hs_common_gpu_read_req_locked(dev, slot, 32, slot->submit_cmd, size) !=
       HS_COMMON_VIRTIO_OK)
    {
        return HS_COMMON_VIRTIO_ERR_IO;
    }
    slot->submit_size = size;
    if(dev->backend->submit_3d == NULL)
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_UNSPEC);
    }
    uint64_t token = hs_common_virtio_gpu_prepare_op_locked(dev, slot, VIRTIO_GPU_OP_SUBMIT_3D);
    int st = dev->backend->submit_3d(dev, token, slot,
            slot->req_ctx_id, slot->submit_cmd, size);
    if(st == HS_COMMON_VIRTIO_GPU_PENDING)
    {
        slot->pending = 1;
        return HS_COMMON_VIRTIO_OK;
    }
    return virtio_gpu_handle_completion_locked(dev, slot, st);
}

static hs_common_virtio_error_t hs_common_gpu_handle_ctrl_locked(hs_common_virtio_gpu_t *dev,
        hs_common_virtio_gpu_slot_t *slot)
{
    switch(slot->req_type)
    {
    case VIRTIO_GPU_CMD_GET_DISPLAY_INFO:
        return hs_common_gpu_cmd_get_display_info_locked(dev, slot);
    case VIRTIO_GPU_CMD_GET_EDID:
        return hs_common_gpu_cmd_get_edid_locked(dev, slot);
    case VIRTIO_GPU_CMD_RESOURCE_CREATE_2D:
        return hs_common_gpu_cmd_create_2d_locked(dev, slot);
    case VIRTIO_GPU_CMD_RESOURCE_UNREF:
        return hs_common_gpu_cmd_unref_locked(dev, slot);
    case VIRTIO_GPU_CMD_RESOURCE_ATTACH_BACKING:
        return hs_common_gpu_cmd_attach_locked(dev, slot);
    case VIRTIO_GPU_CMD_RESOURCE_DETACH_BACKING:
        return hs_common_gpu_cmd_detach_locked(dev, slot);
    case VIRTIO_GPU_CMD_SET_SCANOUT:
        return hs_common_gpu_cmd_set_scanout_locked(dev, slot);
    case VIRTIO_GPU_CMD_RESOURCE_FLUSH:
        return hs_common_gpu_cmd_flush_locked(dev, slot);
    case VIRTIO_GPU_CMD_TRANSFER_TO_HOST_2D:
        return hs_common_gpu_cmd_transfer_2d_locked(dev, slot);
    case VIRTIO_GPU_CMD_GET_CAPSET_INFO:
        return hs_common_gpu_cmd_get_capset_info_locked(dev, slot);
    case VIRTIO_GPU_CMD_GET_CAPSET:
        return hs_common_gpu_cmd_get_capset_locked(dev, slot);
    case VIRTIO_GPU_CMD_RESOURCE_ASSIGN_UUID:
        return hs_common_gpu_cmd_uuid_locked(dev, slot);
    case VIRTIO_GPU_CMD_RESOURCE_CREATE_BLOB:
        return virtio_gpu_blob_cmd_create_locked(dev, slot);
    case VIRTIO_GPU_CMD_SET_SCANOUT_BLOB:
        return virtio_gpu_blob_cmd_set_scanout_locked(dev, slot);
    case VIRTIO_GPU_CMD_RESOURCE_MAP_BLOB:
        return virtio_gpu_blob_cmd_map_locked(dev, slot);
    case VIRTIO_GPU_CMD_RESOURCE_UNMAP_BLOB:
        return virtio_gpu_blob_cmd_unmap_locked(dev, slot);
    case VIRTIO_GPU_CMD_CTX_CREATE:
    case VIRTIO_GPU_CMD_CTX_DESTROY:
    case VIRTIO_GPU_CMD_CTX_ATTACH_RESOURCE:
    case VIRTIO_GPU_CMD_CTX_DETACH_RESOURCE:
    case VIRTIO_GPU_CMD_RESOURCE_CREATE_3D:
    case VIRTIO_GPU_CMD_TRANSFER_TO_HOST_3D:
    case VIRTIO_GPU_CMD_TRANSFER_FROM_HOST_3D:
    case VIRTIO_GPU_CMD_SUBMIT_3D:
        if(!virtio_gpu_neg_locked(dev, HS_COMMON_VIRTIO_GPU_F_VIRGL))
        {
            return virtio_gpu_respond_error_locked(dev, slot,
                    HS_COMMON_VIRTIO_GPU_ERR_INVALID_PARAMETER);
        }
        if(slot->req_type == VIRTIO_GPU_CMD_CTX_CREATE)
        {
            return hs_common_gpu_cmd_ctx_create_locked(dev, slot);
        }
        if(slot->req_type == VIRTIO_GPU_CMD_CTX_DESTROY)
        {
            return hs_common_gpu_cmd_ctx_destroy_locked(dev, slot);
        }
        if(slot->req_type == VIRTIO_GPU_CMD_CTX_ATTACH_RESOURCE)
        {
            return hs_common_gpu_cmd_ctx_resource_locked(dev, slot, true);
        }
        if(slot->req_type == VIRTIO_GPU_CMD_CTX_DETACH_RESOURCE)
        {
            return hs_common_gpu_cmd_ctx_resource_locked(dev, slot, false);
        }
        if(slot->req_type == VIRTIO_GPU_CMD_RESOURCE_CREATE_3D)
        {
            return hs_common_gpu_cmd_create_3d_locked(dev, slot);
        }
        if(slot->req_type == VIRTIO_GPU_CMD_TRANSFER_TO_HOST_3D)
        {
            return hs_common_gpu_cmd_transfer_3d_locked(dev, slot, true);
        }
        if(slot->req_type == VIRTIO_GPU_CMD_TRANSFER_FROM_HOST_3D)
        {
            return hs_common_gpu_cmd_transfer_3d_locked(dev, slot, false);
        }
        return hs_common_gpu_cmd_submit_3d_locked(dev, slot);
    default:
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_UNSPEC);
    }
}

static hs_common_virtio_error_t hs_common_gpu_handle_cursor_locked(hs_common_virtio_gpu_t *dev,
        hs_common_virtio_gpu_slot_t *slot)
{
    if(slot->req_type != VIRTIO_GPU_CMD_UPDATE_CURSOR &&
       slot->req_type != VIRTIO_GPU_CMD_MOVE_CURSOR)
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_UNSPEC);
    }
    if(slot->chain.readable_len < 56u)
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_INVALID_PARAMETER);
    }
    uint8_t buf[56];
    hs_common_virtio_error_t err = hs_common_gpu_read_req_locked(dev, slot, 0, buf, sizeof(buf));
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    uint32_t scanout_id = hs_common_gpu_rd32(buf, 24);
    uint32_t pos_x = hs_common_gpu_rd32(buf, 28);
    uint32_t pos_y = hs_common_gpu_rd32(buf, 32);
    uint32_t resource_id = hs_common_gpu_rd32(buf, 40);
    uint32_t hot_x = hs_common_gpu_rd32(buf, 44);
    uint32_t hot_y = hs_common_gpu_rd32(buf, 48);
    if(scanout_id >= dev->num_scanouts)
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_INVALID_SCANOUT_ID);
    }
    slot->pos.scanout_id = scanout_id;
    slot->pos.x = pos_x;
    slot->pos.y = pos_y;
    slot->resource_id = resource_id;
    slot->hot_x = hot_x;
    slot->hot_y = hot_y;
    if(slot->req_type == VIRTIO_GPU_CMD_UPDATE_CURSOR)
    {
        hs_common_virtio_gpu_resource_t *res = virtio_gpu_resource_find_locked(dev,
                resource_id);
        if(res == NULL)
        {
            return virtio_gpu_respond_error_locked(dev, slot,
                    HS_COMMON_VIRTIO_GPU_ERR_INVALID_RESOURCE_ID);
        }
        if(res->kind != 1u || res->width != 64u || res->height != 64u ||
           hot_x >= 64u || hot_y >= 64u)
        {
            return virtio_gpu_respond_error_locked(dev, slot,
                    HS_COMMON_VIRTIO_GPU_ERR_INVALID_PARAMETER);
        }
        if(dev->backend->cursor_update == NULL)
        {
            return virtio_gpu_respond_error_locked(dev, slot,
                    HS_COMMON_VIRTIO_GPU_ERR_UNSPEC);
        }
        uint64_t token = hs_common_virtio_gpu_prepare_op_locked(dev, slot,
                VIRTIO_GPU_OP_CURSOR_UPDATE);
        int st = dev->backend->cursor_update(dev, token, slot,
                &slot->pos, resource_id, hot_x, hot_y);
        if(st == HS_COMMON_VIRTIO_GPU_PENDING)
        {
            slot->pending = 1;
            return HS_COMMON_VIRTIO_OK;
        }
        return virtio_gpu_handle_completion_locked(dev, slot, st);
    }
    if(dev->backend->cursor_move == NULL)
    {
        return virtio_gpu_respond_error_locked(dev, slot,
                HS_COMMON_VIRTIO_GPU_ERR_UNSPEC);
    }
    uint64_t token = hs_common_virtio_gpu_prepare_op_locked(dev, slot, VIRTIO_GPU_OP_CURSOR_MOVE);
    int st = dev->backend->cursor_move(dev, token, slot, &slot->pos);
    if(st == HS_COMMON_VIRTIO_GPU_PENDING)
    {
        slot->pending = 1;
        return HS_COMMON_VIRTIO_OK;
    }
    return virtio_gpu_handle_completion_locked(dev, slot, st);
}

hs_common_virtio_error_t virtio_gpu_process_queue_locked(hs_common_virtio_gpu_t *dev,
        uint32_t qidx)
{
    if(dev == NULL || qidx > 1u)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    hs_common_virtio_gpu_slot_t *slot = &dev->slots[qidx];
    hs_common_virtio_queue_t *q =
            hs_common_virtio_device_queue_get_locked(&dev->base, qidx);
    if(q == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_QUEUE;
    }
    for(uint32_t limit = 0; limit < VIRTIO_GPU_LOOP_LIMIT; limit++)
    {
        if(slot->in_use)
        {
            break;
        }
        hs_common_virtio_chain_t chain;
        memset(&chain, 0, sizeof(chain));
        hs_common_virtio_error_t err = hs_common_virtio_queue_pop_locked(q, &chain);
        if(err == HS_COMMON_VIRTIO_ERR_EMPTY || err == HS_COMMON_VIRTIO_ERR_STATE)
        {
            break;
        }
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        hs_common_virtio_gpu_t *slot_dev = slot->dev;
        uint32_t slot_qidx = slot->qidx;
        memset(slot, 0, sizeof(*slot));
        slot->dev = slot_dev;
        slot->qidx = slot_qidx;
        slot->in_use = 1;
        slot->chain = chain;
        if(chain.readable_len < 24u || chain.writable_len < 24u)
        {
            err = virtio_gpu_complete_slot_locked(dev, slot, 0, false);
            if(err != HS_COMMON_VIRTIO_OK)
            {
                return err;
            }
            continue;
        }
        uint8_t hdr[24];
        err = hs_common_gpu_read_req_locked(dev, slot, 0, hdr, sizeof(hdr));
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        slot->req_type = hs_common_gpu_rd32(hdr, 0);
        slot->req_flags = hs_common_gpu_rd32(hdr, 4);
        slot->fence_id = hs_common_gpu_rd64(hdr, 8);
        slot->req_ctx_id = hs_common_gpu_rd32(hdr, 16);
        slot->ring_idx = hdr[20];
        if(((slot->req_flags & VIRTIO_GPU_FLAG_INFO_RING_IDX) != 0 &&
            !virtio_gpu_neg_locked(dev, HS_COMMON_VIRTIO_GPU_F_CONTEXT_INIT)) ||
           slot->ring_idx > 63u)
        {
            err = virtio_gpu_respond_error_locked(dev, slot,
                    HS_COMMON_VIRTIO_GPU_ERR_INVALID_PARAMETER);
            if(err != HS_COMMON_VIRTIO_OK)
            {
                return err;
            }
            continue;
        }
        err = qidx == 0 ? hs_common_gpu_handle_ctrl_locked(dev, slot) :
                hs_common_gpu_handle_cursor_locked(dev, slot);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        if(slot->in_use)
        {
            break;
        }
    }
    return HS_COMMON_VIRTIO_OK;
}

hs_common_virtio_error_t virtio_gpu_queue_notify_cb(hs_common_virtio_device_t *dev, uint32_t queue_index,
        const hs_common_virtio_notify_data_t *notify)
{
    (void)notify;
    hs_common_virtio_gpu_t *d = (hs_common_virtio_gpu_t *)dev;
    if(d == NULL || queue_index > 1u)
    {
        return HS_COMMON_VIRTIO_ERR_QUEUE;
    }
    return virtio_gpu_process_queue_locked(d, queue_index);
}
