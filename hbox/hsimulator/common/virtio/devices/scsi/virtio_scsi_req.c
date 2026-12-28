/***************************************************************
 * Name:      virtio_scsi_req.c
 * Purpose:   实现virtio-scsi请求处理与访问器
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_scsi_internal.h"
#include <string.h>

void virtio_scsi_slot_reset(hs_common_virtio_scsi_slot_t *slot)
{
    if(slot != NULL)
    {
        memset(slot, 0, sizeof(*slot));
        slot->state = VIRTIO_SCSI_SLOT_IDLE;
    }
}

uint64_t virtio_scsi_next_token_locked(hs_common_virtio_scsi_t *dev)
{
    do
    {
        dev->next_token++;
    } while(dev->next_token == 0);
    return dev->next_token;
}

hs_common_virtio_scsi_slot_t *virtio_scsi_find_req_slot_locked(
        hs_common_virtio_scsi_t *dev, uint64_t token)
{
    if(dev == NULL || token == 0)
    {
        return NULL;
    }
    for(uint32_t q = 0; q < HS_COMMON_VIRTIO_SCSI_MAX_QUEUES; q++)
    {
        for(uint32_t i = 0; i < HS_COMMON_VIRTIO_SCSI_REQ_SLOTS; i++)
        {
            hs_common_virtio_scsi_slot_t *s = &dev->req_slots[q][i];
            if(s->state == VIRTIO_SCSI_SLOT_ACTIVE && !s->is_ctrl && s->token == token)
            {
                return s;
            }
        }
    }
    return NULL;
}

hs_common_virtio_scsi_slot_t *virtio_scsi_find_ctrl_slot_locked(
        hs_common_virtio_scsi_t *dev, uint64_t token)
{
    if(dev == NULL || token == 0)
    {
        return NULL;
    }
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_SCSI_CTRL_SLOTS; i++)
    {
        hs_common_virtio_scsi_slot_t *s = &dev->ctrl_slots[i];
        if(s->state == VIRTIO_SCSI_SLOT_ACTIVE && s->token == token)
        {
            return s;
        }
    }
    return NULL;
}

static hs_common_virtio_scsi_slot_t *hs_common_virtio_scsi_alloc_req_slot(
        hs_common_virtio_scsi_t *dev, uint32_t pool_index)
{
    if(pool_index >= HS_COMMON_VIRTIO_SCSI_MAX_QUEUES)
    {
        return NULL;
    }
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_SCSI_REQ_SLOTS; i++)
    {
        if(dev->req_slots[pool_index][i].state == VIRTIO_SCSI_SLOT_IDLE)
        {
            return &dev->req_slots[pool_index][i];
        }
    }
    return NULL;
}

hs_common_virtio_scsi_slot_t *virtio_scsi_alloc_ctrl_slot_locked(
        hs_common_virtio_scsi_t *dev)
{
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_SCSI_CTRL_SLOTS; i++)
    {
        if(dev->ctrl_slots[i].state == VIRTIO_SCSI_SLOT_IDLE)
        {
            return &dev->ctrl_slots[i];
        }
    }
    return NULL;
}

hs_common_virtio_error_t virtio_scsi_complete_req_chain_locked(
        hs_common_virtio_scsi_t *dev, uint32_t qidx,
        const hs_common_virtio_chain_t *chain, uint32_t used_len, bool has_write)
{
    hs_common_virtio_queue_t *q = hs_common_virtio_device_queue_get_locked(
            &dev->base, qidx);
    if(q == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_STATE;
    }
    hs_common_virtio_completion_t c;
    memset(&c, 0, sizeof(c));
    c.id = chain->id;
    c.len = used_len;
    c.ndescs = chain->ndescs;
    c.seq = chain->seq;
    c.has_write = has_write ? 1u : 0u;
    return hs_common_virtio_queue_complete_locked(q, &c, NULL);
}

static hs_common_virtio_error_t hs_common_virtio_scsi_zero_writable_locked(
        hs_common_virtio_scsi_t *dev, const hs_common_virtio_chain_t *chain,
        uint32_t offset, uint32_t len)
{
    uint8_t zeros[128];
    memset(zeros, 0, sizeof(zeros));
    uint32_t done = 0;
    while(done < len)
    {
        uint32_t chunk = len - done;
        if(chunk > sizeof(zeros))
        {
            chunk = sizeof(zeros);
        }
        hs_common_virtio_error_t err = hs_common_virtio_chain_write(chain,
                &dev->base.mem, (uint64_t)offset + done, zeros, chunk, NULL);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        done += chunk;
    }
    return HS_COMMON_VIRTIO_OK;
}

static hs_common_virtio_error_t hs_common_virtio_scsi_error_response_locked(
        hs_common_virtio_scsi_t *dev, uint32_t qidx,
        const hs_common_virtio_chain_t *chain, uint32_t writable_len,
        uint64_t need, uint8_t response, bool legacy_native)
{
    if(writable_len < 12)
    {
        return virtio_scsi_complete_req_chain_locked(dev, qidx, chain, 0, false);
    }
    uint64_t clear_len64 = need < (uint64_t)writable_len ? need : (uint64_t)writable_len;
    if(clear_len64 > 0xffffffffULL)
    {
        clear_len64 = 0xffffffffULL;
    }
    uint32_t clear_len = (uint32_t)clear_len64;
    hs_common_virtio_error_t err = hs_common_virtio_scsi_zero_writable_locked(dev, chain,
            0, clear_len);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    uint8_t hdr[12];
    memset(hdr, 0, sizeof(hdr));
    hs_common_virtio_encode_u32(hdr + 0, 0, legacy_native);
    hs_common_virtio_encode_u32(hdr + 4, 0, legacy_native);
    hs_common_virtio_encode_u16(hdr + 8, 0, legacy_native);
    hdr[10] = 0;
    hdr[11] = response;
    err = hs_common_virtio_chain_write(chain, &dev->base.mem, 0, hdr,
            sizeof(hdr), NULL);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    return virtio_scsi_complete_req_chain_locked(dev, qidx, chain, clear_len, true);
}

static uint32_t hs_common_virtio_scsi_count_stream_segs(const hs_common_virtio_chain_t *chain,
        bool is_write, uint64_t start, uint64_t end)
{
    if(end <= start)
    {
        return 0;
    }
    uint64_t offset = 0;
    uint32_t count = 0;
    for(uint32_t i = 0; i < chain->seg_count; i++)
    {
        const hs_common_virtio_seg_t *seg = &chain->segs[i];
        if((seg->write != 0) != is_write)
        {
            continue;
        }
        uint64_t seg_start = offset;
        uint64_t seg_end = offset + seg->len;
        offset = seg_end;
        if(seg_end > start && seg_start < end)
        {
            count++;
        }
    }
    return count;
}

static bool hs_common_virtio_scsi_req_slot_done_ready(hs_common_virtio_scsi_t *dev,
        hs_common_virtio_scsi_slot_t *slot)
{
    (void)dev;
    return slot != NULL && slot->state == VIRTIO_SCSI_SLOT_ACTIVE &&
           !slot->is_ctrl && slot->done;
}

hs_common_virtio_error_t virtio_scsi_complete_req_slot_locked(
        hs_common_virtio_scsi_t *dev, hs_common_virtio_scsi_slot_t *slot)
{
    if(!hs_common_virtio_scsi_req_slot_done_ready(dev, slot))
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    hs_common_virtio_chain_t chain = slot->chain;
    uint32_t qidx = slot->queue_index;
    hs_common_virtio_scsi_cmd_result_t result = slot->result;
    if(!slot->has_result)
    {
        memset(&result, 0, sizeof(result));
        result.response = HS_COMMON_VIRTIO_SCSI_S_OK;
        result.data_in_len = slot->datain_len;
    }
    if(result.response > HS_COMMON_VIRTIO_SCSI_S_FAILURE)
    {
        result.response = HS_COMMON_VIRTIO_SCSI_S_FAILURE;
    }
    if(result.sense_len > slot->sense_size)
    {
        result.sense_len = slot->sense_size;
    }
    if(result.data_in_len > slot->datain_len)
    {
        result.data_in_len = slot->datain_len;
    }
    uint64_t total_data = (uint64_t)slot->dataout_len + (uint64_t)slot->datain_len;
    if((uint64_t)result.residual > total_data)
    {
        result.residual = total_data > 0xffffffffULL ? 0xffffffffu :
                (uint32_t)total_data;
    }
    uint8_t hdr[12];
    memset(hdr, 0, sizeof(hdr));
    bool legacy_native = slot->legacy != 0;
    hs_common_virtio_encode_u32(hdr + 0, result.sense_len, legacy_native);
    hs_common_virtio_encode_u32(hdr + 4, result.residual, legacy_native);
    hs_common_virtio_encode_u16(hdr + 8, result.status_qualifier, legacy_native);
    hdr[10] = result.status;
    hdr[11] = result.response;
    hs_common_virtio_error_t err = hs_common_virtio_chain_write(&chain,
            &dev->base.mem, 0, hdr, sizeof(hdr), NULL);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    uint32_t used_len = slot->need + result.data_in_len;
    err = virtio_scsi_complete_req_chain_locked(dev, qidx, &chain, used_len, true);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    virtio_scsi_slot_reset(slot);
    return HS_COMMON_VIRTIO_OK;
}

bool virtio_scsi_validate_lun_for_req_locked(hs_common_virtio_scsi_t *dev,
        const uint8_t lun[8])
{
    if(dev->backend_copy.lun_info == NULL)
    {
        return true;
    }
    hs_common_virtio_scsi_lun_info_t info;
    memset(&info, 0, sizeof(info));
    if(!dev->backend_copy.lun_info(dev, lun, &info))
    {
        return false;
    }
    return info.exists != 0;
}

bool virtio_scsi_validate_lun_for_ctrl_locked(hs_common_virtio_scsi_t *dev,
        const uint8_t lun[8], uint8_t *response)
{
    if(response != NULL)
    {
        *response = HS_COMMON_VIRTIO_SCSI_S_OK;
    }
    if(lun == NULL)
    {
        if(response != NULL)
        {
            *response = HS_COMMON_VIRTIO_SCSI_S_INCORRECT_LUN;
        }
        return false;
    }
    bool report_luns = lun[0] == 0xc1u && lun[1] == 0x01u && lun[2] == 0 &&
                       lun[3] == 0 && lun[4] == 0 && lun[5] == 0 &&
                       lun[6] == 0 && lun[7] == 0;
    if(!report_luns && lun[0] != 1u)
    {
        if(response != NULL)
        {
            *response = HS_COMMON_VIRTIO_SCSI_S_INCORRECT_LUN;
        }
        return false;
    }
    if(dev->backend_copy.lun_info != NULL)
    {
        hs_common_virtio_scsi_lun_info_t info;
        memset(&info, 0, sizeof(info));
        if(!dev->backend_copy.lun_info(dev, lun, &info) ||
           info.exists == 0)
        {
            if(response != NULL)
            {
                *response = HS_COMMON_VIRTIO_SCSI_S_BAD_TARGET;
            }
            return false;
        }
    }
    return true;
}

static hs_common_virtio_scsi_slot_t *hs_common_virtio_scsi_oldest_in_pool_req(
        hs_common_virtio_scsi_t *dev, uint32_t pool)
{
    hs_common_virtio_scsi_slot_t *oldest = NULL;
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_SCSI_REQ_SLOTS; i++)
    {
        hs_common_virtio_scsi_slot_t *s = &dev->req_slots[pool][i];
        if(s->state == VIRTIO_SCSI_SLOT_ACTIVE &&
           (oldest == NULL || s->order < oldest->order))
        {
            oldest = s;
        }
    }
    return oldest;
}

static hs_common_virtio_error_t hs_common_virtio_scsi_try_complete_req_slot_locked(
        hs_common_virtio_scsi_t *dev, hs_common_virtio_scsi_slot_t *slot)
{
    if(dev == NULL || slot == NULL || slot->state != VIRTIO_SCSI_SLOT_ACTIVE ||
       !slot->done)
    {
        return HS_COMMON_VIRTIO_OK;
    }
    if(hs_common_virtio_scsi_oldest_in_pool_req(dev, slot->pool_index) != slot)
    {
        return HS_COMMON_VIRTIO_OK;
    }
    return virtio_scsi_complete_req_slot_locked(dev, slot);
}

static hs_common_virtio_error_t hs_common_virtio_scsi_req_handle_chain_locked(
        hs_common_virtio_scsi_t *dev, uint32_t qidx, uint32_t pool_index,
        const hs_common_virtio_chain_t *chain)
{
    bool legacy = hs_common_virtio_device_is_legacy_locked(&dev->base);
    uint64_t rlen64 = chain->readable_len;
    uint64_t wlen64 = chain->writable_len;
    if(rlen64 > 0xffffffffULL || wlen64 > 0xffffffffULL)
    {
        return hs_common_virtio_scsi_error_response_locked(dev, qidx, chain,
                wlen64 > 0xffffffffULL ? 0xffffffffu : (uint32_t)wlen64,
                12ull + (uint64_t)dev->sense_size,
                HS_COMMON_VIRTIO_SCSI_S_FAILURE, legacy);
    }
    uint32_t rlen = (uint32_t)rlen64;
    uint32_t wlen = (uint32_t)wlen64;
    uint32_t cdb_size = dev->cdb_size;
    uint32_t sense_size = dev->sense_size;
    uint64_t base_need = 12ull + (uint64_t)sense_size;
    bool pi_neg = hs_common_virtio_device_feature_negotiated_locked(&dev->base,
            HS_COMMON_VIRTIO_SCSI_F_T10_PI);
    uint32_t pi_bytesout = 0;
    uint32_t pi_bytesin = 0;
    uint64_t need = base_need;
    uint64_t dataout_off;
    if(pi_neg)
    {
        if(rlen < (uint64_t)27u + cdb_size)
        {
            return hs_common_virtio_scsi_error_response_locked(dev, qidx, chain, wlen,
                    base_need, HS_COMMON_VIRTIO_SCSI_S_FAILURE, legacy);
        }
        uint8_t pibuf[8];
        hs_common_virtio_error_t err = hs_common_virtio_chain_read(chain,
                &dev->base.mem, (uint64_t)19u + cdb_size, pibuf, sizeof(pibuf), NULL);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        pi_bytesout = hs_common_virtio_decode_u32(pibuf, legacy);
        pi_bytesin = hs_common_virtio_decode_u32(pibuf + 4, legacy);
        need = base_need + (uint64_t)pi_bytesin;
        dataout_off = (uint64_t)27u + cdb_size + pi_bytesout;
        if(dataout_off > rlen)
        {
            return hs_common_virtio_scsi_error_response_locked(dev, qidx, chain, wlen,
                    need, HS_COMMON_VIRTIO_SCSI_S_FAILURE, legacy);
        }
    }
    else
    {
        uint64_t min_head = (uint64_t)19u + cdb_size;
        if(rlen64 < min_head)
        {
            return hs_common_virtio_scsi_error_response_locked(dev, qidx, chain, wlen,
                    base_need, HS_COMMON_VIRTIO_SCSI_S_FAILURE, legacy);
        }
        dataout_off = min_head;
    }
    if((uint64_t)wlen < need)
    {
        return hs_common_virtio_scsi_error_response_locked(dev, qidx, chain, wlen,
                need, HS_COMMON_VIRTIO_SCSI_S_FAILURE, legacy);
    }
    uint32_t dataout_len = (uint32_t)((uint64_t)rlen - dataout_off);
    uint32_t datain_len = (uint32_t)((uint64_t)wlen - need);
    uint8_t head[19];
    hs_common_virtio_error_t err = hs_common_virtio_chain_read(chain,
            &dev->base.mem, 0, head, sizeof(head), NULL);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    hs_common_virtio_scsi_req_view_t view;
    memset(&view, 0, sizeof(view));
    memcpy(view.lun, head, 8);
    view.id = hs_common_virtio_decode_u64(head + 8, legacy);
    view.task_attr = head[16];
    view.prio = head[17];
    view.crn = head[18];
    view.cdb_size = cdb_size;
    view.sense_size = sense_size;
    view.pi_bytesout = pi_bytesout;
    view.pi_bytesin = pi_bytesin;
    view.dataout_len = dataout_len;
    view.datain_len = datain_len;
    view.readable_len = rlen;
    view.writable_len = wlen;
    view.bidirectional = (dataout_len > 0 && datain_len > 0) ? 1u : 0u;
    view.legacy = legacy ? 1u : 0u;
    view.dataout_offset = (uint32_t)dataout_off;
    view.datain_offset = (uint32_t)need;
    if(dev->config.seg_max != 0)
    {
        if(dataout_len != 0 &&
           hs_common_virtio_scsi_count_stream_segs(chain, false, dataout_off, rlen) >
                   dev->config.seg_max)
        {
            return hs_common_virtio_scsi_error_response_locked(dev, qidx, chain, wlen,
                    need, HS_COMMON_VIRTIO_SCSI_S_FAILURE, legacy);
        }
        if(datain_len != 0 &&
           hs_common_virtio_scsi_count_stream_segs(chain, true, need, wlen) >
                   dev->config.seg_max)
        {
            return hs_common_virtio_scsi_error_response_locked(dev, qidx, chain, wlen,
                    need, HS_COMMON_VIRTIO_SCSI_S_FAILURE, legacy);
        }
    }
    if(view.bidirectional &&
       !hs_common_virtio_device_feature_negotiated_locked(&dev->base,
               HS_COMMON_VIRTIO_SCSI_F_INOUT))
    {
        return hs_common_virtio_scsi_error_response_locked(dev, qidx, chain, wlen,
                need, HS_COMMON_VIRTIO_SCSI_S_FAILURE, legacy);
    }
    if(!virtio_scsi_validate_lun_for_req_locked(dev, view.lun))
    {
        return hs_common_virtio_scsi_error_response_locked(dev, qidx, chain, wlen,
                need, HS_COMMON_VIRTIO_SCSI_S_BAD_TARGET, legacy);
    }
    err = hs_common_virtio_scsi_zero_writable_locked(dev, chain, 0, (uint32_t)need);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    hs_common_virtio_scsi_slot_t *slot = hs_common_virtio_scsi_alloc_req_slot(dev, pool_index);
    if(slot == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_FULL;
    }
    virtio_scsi_slot_reset(slot);
    slot->state = VIRTIO_SCSI_SLOT_ACTIVE;
    slot->chain = *chain;
    slot->token = virtio_scsi_next_token_locked(dev);
    slot->queue_index = qidx;
    slot->pool_index = pool_index;
    slot->order = ++dev->next_order;
    slot->legacy = legacy ? 1u : 0u;
    slot->is_ctrl = 0;
    slot->cdb_size = cdb_size;
    slot->sense_size = sense_size;
    slot->readable_len = rlen;
    slot->writable_len = wlen;
    slot->pi_bytesout = pi_bytesout;
    slot->pi_bytesin = pi_bytesin;
    slot->dataout_len = dataout_len;
    slot->datain_len = datain_len;
    slot->dataout_offset = (uint32_t)dataout_off;
    slot->datain_offset = (uint32_t)need;
    slot->need = (uint32_t)need;
    memcpy(slot->lun, view.lun, 8);
    slot->id = view.id;
    slot->task_attr = view.task_attr;
    slot->prio = view.prio;
    slot->crn = view.crn;
    hs_common_virtio_scsi_backend_status_t st = dev->backend_copy.submit(
            dev, &view, slot->token, slot);
    if(st == HS_COMMON_VIRTIO_SCSI_BACKEND_PENDING)
    {
        return HS_COMMON_VIRTIO_OK;
    }
    if(st == HS_COMMON_VIRTIO_SCSI_BACKEND_OK)
    {
        if(!slot->done)
        {
            memset(&slot->result, 0, sizeof(slot->result));
            slot->result.response = HS_COMMON_VIRTIO_SCSI_S_OK;
            slot->result.data_in_len = datain_len;
            slot->has_result = 1;
            slot->done = 1;
        }
    }
    else
    {
        memset(&slot->result, 0, sizeof(slot->result));
        slot->result.response = HS_COMMON_VIRTIO_SCSI_S_FAILURE;
        slot->has_result = 1;
        slot->done = 1;
    }
    return hs_common_virtio_scsi_try_complete_req_slot_locked(dev, slot);
}

hs_common_virtio_error_t virtio_scsi_process_req_locked(hs_common_virtio_scsi_t *dev,
        uint32_t qidx, uint32_t pool_index)
{
    hs_common_virtio_queue_t *q = hs_common_virtio_device_queue_get_locked(
            &dev->base, qidx);
    if(q == NULL || !hs_common_virtio_queue_is_ready_locked(q))
    {
        return HS_COMMON_VIRTIO_OK;
    }
    for(;;)
    {
        if(hs_common_virtio_scsi_alloc_req_slot(dev, pool_index) == NULL)
        {
            break;
        }
        hs_common_virtio_chain_t chain;
        hs_common_virtio_error_t err = hs_common_virtio_queue_pop_locked(q, &chain);
        if(err == HS_COMMON_VIRTIO_ERR_EMPTY || err == HS_COMMON_VIRTIO_ERR_STATE)
        {
            break;
        }
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        err = hs_common_virtio_scsi_req_handle_chain_locked(dev, qidx, pool_index, &chain);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
    }
    return HS_COMMON_VIRTIO_OK;
}

static hs_common_virtio_scsi_slot_t *hs_common_virtio_scsi_req_slot_by_token_checked(
        hs_common_virtio_scsi_t *dev, uint64_t token, void *ctx)
{
    hs_common_virtio_scsi_slot_t *s = virtio_scsi_find_req_slot_locked(dev, token);
    if(s == NULL)
    {
        return NULL;
    }
    if(ctx != NULL && ctx != (void *)s)
    {
        return NULL;
    }
    return s;
}

bool hs_common_virtio_scsi_req_read_locked(hs_common_virtio_scsi_t *dev, uint64_t token,
        uint32_t offset, void *buf, uint32_t len)
{
    hs_common_virtio_scsi_slot_t *s = virtio_scsi_find_req_slot_locked(dev, token);
    if(s == NULL || (buf == NULL && len != 0))
    {
        return false;
    }
    if((uint64_t)offset + (uint64_t)len > s->readable_len)
    {
        return false;
    }
    return hs_common_virtio_chain_read(&s->chain, &dev->base.mem, offset,
            buf, len, NULL) == HS_COMMON_VIRTIO_OK;
}

bool hs_common_virtio_scsi_req_write_locked(hs_common_virtio_scsi_t *dev, uint64_t token,
        uint32_t offset, const void *buf, uint32_t len)
{
    hs_common_virtio_scsi_slot_t *s = virtio_scsi_find_req_slot_locked(dev, token);
    if(s == NULL || (buf == NULL && len != 0))
    {
        return false;
    }
    if((uint64_t)offset + (uint64_t)len > s->writable_len)
    {
        return false;
    }
    return hs_common_virtio_chain_write(&s->chain, &dev->base.mem, offset,
            buf, len, NULL) == HS_COMMON_VIRTIO_OK;
}

bool hs_common_virtio_scsi_req_read_cdb_locked(hs_common_virtio_scsi_t *dev, uint64_t token,
        uint8_t *buf, uint32_t len)
{
    hs_common_virtio_scsi_slot_t *s = virtio_scsi_find_req_slot_locked(dev, token);
    if(s == NULL || (buf == NULL && len != 0) || len > s->cdb_size)
    {
        return false;
    }
    if((uint64_t)19u + len > s->readable_len)
    {
        return false;
    }
    return hs_common_virtio_chain_read(&s->chain, &dev->base.mem,
            19u, buf, len, NULL) == HS_COMMON_VIRTIO_OK;
}

bool hs_common_virtio_scsi_req_read_dataout_locked(hs_common_virtio_scsi_t *dev, uint64_t token,
        uint32_t off, void *buf, uint32_t len)
{
    hs_common_virtio_scsi_slot_t *s = virtio_scsi_find_req_slot_locked(dev, token);
    if(s == NULL || (buf == NULL && len != 0))
    {
        return false;
    }
    if((uint64_t)off + (uint64_t)len > s->dataout_len)
    {
        return false;
    }
    return hs_common_virtio_chain_read(&s->chain, &dev->base.mem,
            (uint64_t)s->dataout_offset + off, buf, len, NULL) ==
            HS_COMMON_VIRTIO_OK;
}

bool hs_common_virtio_scsi_req_write_datain_locked(hs_common_virtio_scsi_t *dev,
        uint64_t token, uint32_t off, const void *buf, uint32_t len)
{
    hs_common_virtio_scsi_slot_t *s = virtio_scsi_find_req_slot_locked(dev, token);
    if(s == NULL || (buf == NULL && len != 0))
    {
        return false;
    }
    if((uint64_t)off + (uint64_t)len > s->datain_len)
    {
        return false;
    }
    return hs_common_virtio_chain_write(&s->chain, &dev->base.mem,
            (uint64_t)s->need + off, buf, len, NULL) == HS_COMMON_VIRTIO_OK;
}

bool hs_common_virtio_scsi_req_write_sense_locked(hs_common_virtio_scsi_t *dev,
        uint64_t token, uint32_t off, const void *buf, uint32_t len)
{
    hs_common_virtio_scsi_slot_t *s = virtio_scsi_find_req_slot_locked(dev, token);
    if(s == NULL || (buf == NULL && len != 0))
    {
        return false;
    }
    if((uint64_t)off + (uint64_t)len > s->sense_size)
    {
        return false;
    }
    return hs_common_virtio_chain_write(&s->chain, &dev->base.mem,
            12u + (uint64_t)off, buf, len, NULL) == HS_COMMON_VIRTIO_OK;
}

bool hs_common_virtio_scsi_req_write_pi_in_locked(hs_common_virtio_scsi_t *dev,
        uint64_t token, uint32_t off, const void *buf, uint32_t len)
{
    hs_common_virtio_scsi_slot_t *s = virtio_scsi_find_req_slot_locked(dev, token);
    if(s == NULL || (buf == NULL && len != 0))
    {
        return false;
    }
    if((uint64_t)off + (uint64_t)len > s->pi_bytesin)
    {
        return false;
    }
    return hs_common_virtio_chain_write(&s->chain, &dev->base.mem,
            12u + (uint64_t)s->sense_size + off, buf, len, NULL) ==
            HS_COMMON_VIRTIO_OK;
}

void hs_common_virtio_scsi_req_complete_locked(hs_common_virtio_scsi_t *dev, uint64_t token,
        void *ctx, const hs_common_virtio_scsi_cmd_result_t *result)
{
    hs_common_virtio_scsi_slot_t *s = hs_common_virtio_scsi_req_slot_by_token_checked(dev, token, ctx);
    if(s == NULL || s->done)
    {
        return;
    }
    if(result != NULL)
    {
        s->result = *result;
    }
    else
    {
        memset(&s->result, 0, sizeof(s->result));
        s->result.response = HS_COMMON_VIRTIO_SCSI_S_OK;
        s->result.data_in_len = s->datain_len;
    }
    s->has_result = 1;
    s->done = 1;
}

void hs_common_virtio_scsi_req_complete(hs_common_virtio_scsi_t *dev, uint64_t token,
        void *ctx, const hs_common_virtio_scsi_cmd_result_t *result)
{
    if(dev == NULL)
    {
        return;
    }
    hs_common_virtio_device_lock(&dev->base);
    hs_common_virtio_scsi_req_complete_locked(dev, token, ctx, result);
    hs_common_virtio_device_unlock_and_flush(&dev->base);
}

bool hs_common_virtio_scsi_req_read(hs_common_virtio_scsi_t *dev, uint64_t token,
        uint32_t offset, void *buf, uint32_t len)
{
    if(dev == NULL)
    {
        return false;
    }
    hs_common_virtio_device_lock(&dev->base);
    bool ok = hs_common_virtio_scsi_req_read_locked(dev, token, offset, buf, len);
    hs_common_virtio_device_unlock_and_flush(&dev->base);
    return ok;
}

bool hs_common_virtio_scsi_req_write(hs_common_virtio_scsi_t *dev, uint64_t token,
        uint32_t offset, const void *buf, uint32_t len)
{
    if(dev == NULL)
    {
        return false;
    }
    hs_common_virtio_device_lock(&dev->base);
    bool ok = hs_common_virtio_scsi_req_write_locked(dev, token, offset, buf, len);
    hs_common_virtio_device_unlock_and_flush(&dev->base);
    return ok;
}

bool hs_common_virtio_scsi_req_read_cdb(hs_common_virtio_scsi_t *dev, uint64_t token,
        uint8_t *buf, uint32_t len)
{
    if(dev == NULL)
    {
        return false;
    }
    hs_common_virtio_device_lock(&dev->base);
    bool ok = hs_common_virtio_scsi_req_read_cdb_locked(dev, token, buf, len);
    hs_common_virtio_device_unlock_and_flush(&dev->base);
    return ok;
}

bool hs_common_virtio_scsi_req_read_dataout(hs_common_virtio_scsi_t *dev, uint64_t token,
        uint32_t off, void *buf, uint32_t len)
{
    if(dev == NULL)
    {
        return false;
    }
    hs_common_virtio_device_lock(&dev->base);
    bool ok = hs_common_virtio_scsi_req_read_dataout_locked(dev, token, off, buf, len);
    hs_common_virtio_device_unlock_and_flush(&dev->base);
    return ok;
}

bool hs_common_virtio_scsi_req_write_datain(hs_common_virtio_scsi_t *dev, uint64_t token,
        uint32_t off, const void *buf, uint32_t len)
{
    if(dev == NULL)
    {
        return false;
    }
    hs_common_virtio_device_lock(&dev->base);
    bool ok = hs_common_virtio_scsi_req_write_datain_locked(dev, token, off, buf, len);
    hs_common_virtio_device_unlock_and_flush(&dev->base);
    return ok;
}

bool hs_common_virtio_scsi_req_write_sense(hs_common_virtio_scsi_t *dev, uint64_t token,
        uint32_t off, const void *buf, uint32_t len)
{
    if(dev == NULL)
    {
        return false;
    }
    hs_common_virtio_device_lock(&dev->base);
    bool ok = hs_common_virtio_scsi_req_write_sense_locked(dev, token, off, buf, len);
    hs_common_virtio_device_unlock_and_flush(&dev->base);
    return ok;
}

bool hs_common_virtio_scsi_req_write_pi_in(hs_common_virtio_scsi_t *dev, uint64_t token,
        uint32_t off, const void *buf, uint32_t len)
{
    if(dev == NULL)
    {
        return false;
    }
    hs_common_virtio_device_lock(&dev->base);
    bool ok = hs_common_virtio_scsi_req_write_pi_in_locked(dev, token, off, buf, len);
    hs_common_virtio_device_unlock_and_flush(&dev->base);
    return ok;
}

void hs_common_virtio_scsi_req_view_init(hs_common_virtio_scsi_req_view_t *view)
{
    if(view != NULL)
    {
        memset(view, 0, sizeof(*view));
    }
}

void hs_common_virtio_scsi_req_view_set_header(hs_common_virtio_scsi_req_view_t *view,
        const uint8_t lun[8], uint64_t id, uint8_t task_attr, uint8_t prio, uint8_t crn)
{
    if(view == NULL)
    {
        return;
    }
    if(lun != NULL)
    {
        memcpy(view->lun, lun, 8u);
    }
    else
    {
        memset(view->lun, 0, sizeof(view->lun));
    }
    view->id = id;
    view->task_attr = task_attr;
    view->prio = prio;
    view->crn = crn;
}

void hs_common_virtio_scsi_req_view_get_header(const hs_common_virtio_scsi_req_view_t *view,
        uint8_t lun[8], uint64_t *id, uint8_t *task_attr, uint8_t *prio, uint8_t *crn)
{
    if(lun != NULL)
    {
        if(view != NULL) memcpy(lun, view->lun, 8u);
        else memset(lun, 0, 8u);
    }
    if(id != NULL) *id = view != NULL ? view->id : 0u;
    if(task_attr != NULL) *task_attr = view != NULL ? view->task_attr : 0u;
    if(prio != NULL) *prio = view != NULL ? view->prio : 0u;
    if(crn != NULL) *crn = view != NULL ? view->crn : 0u;
}

void hs_common_virtio_scsi_req_view_set_layout(hs_common_virtio_scsi_req_view_t *view,
        uint32_t cdb_size, uint32_t sense_size,
        uint32_t readable_len, uint32_t writable_len, uint32_t legacy)
{
    if(view == NULL)
    {
        return;
    }
    view->cdb_size = cdb_size;
    view->sense_size = sense_size;
    view->readable_len = readable_len;
    view->writable_len = writable_len;
    view->legacy = legacy;
}

void hs_common_virtio_scsi_req_view_get_layout(const hs_common_virtio_scsi_req_view_t *view,
        uint32_t *cdb_size, uint32_t *sense_size,
        uint32_t *readable_len, uint32_t *writable_len, uint32_t *legacy)
{
    if(cdb_size != NULL) *cdb_size = view != NULL ? view->cdb_size : 0u;
    if(sense_size != NULL) *sense_size = view != NULL ? view->sense_size : 0u;
    if(readable_len != NULL) *readable_len = view != NULL ? view->readable_len : 0u;
    if(writable_len != NULL) *writable_len = view != NULL ? view->writable_len : 0u;
    if(legacy != NULL) *legacy = view != NULL ? view->legacy : 0u;
}

void hs_common_virtio_scsi_req_view_set_transfer(hs_common_virtio_scsi_req_view_t *view,
        uint32_t pi_bytesout, uint32_t pi_bytesin,
        uint32_t dataout_len, uint32_t datain_len, uint32_t bidirectional,
        uint32_t dataout_offset, uint32_t datain_offset)
{
    if(view == NULL)
    {
        return;
    }
    view->pi_bytesout = pi_bytesout;
    view->pi_bytesin = pi_bytesin;
    view->dataout_len = dataout_len;
    view->datain_len = datain_len;
    view->bidirectional = bidirectional;
    view->dataout_offset = dataout_offset;
    view->datain_offset = datain_offset;
}

void hs_common_virtio_scsi_req_view_get_transfer(const hs_common_virtio_scsi_req_view_t *view,
        uint32_t *pi_bytesout, uint32_t *pi_bytesin,
        uint32_t *dataout_len, uint32_t *datain_len, uint32_t *bidirectional,
        uint32_t *dataout_offset, uint32_t *datain_offset)
{
    if(pi_bytesout != NULL) *pi_bytesout = view != NULL ? view->pi_bytesout : 0u;
    if(pi_bytesin != NULL) *pi_bytesin = view != NULL ? view->pi_bytesin : 0u;
    if(dataout_len != NULL) *dataout_len = view != NULL ? view->dataout_len : 0u;
    if(datain_len != NULL) *datain_len = view != NULL ? view->datain_len : 0u;
    if(bidirectional != NULL) *bidirectional = view != NULL ? view->bidirectional : 0u;
    if(dataout_offset != NULL) *dataout_offset = view != NULL ? view->dataout_offset : 0u;
    if(datain_offset != NULL) *datain_offset = view != NULL ? view->datain_offset : 0u;
}
