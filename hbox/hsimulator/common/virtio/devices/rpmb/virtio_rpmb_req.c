/***************************************************************
 * Name:      virtio_rpmb_req.c
 * Purpose:   实现virtio-rpmb请求解析与响应
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_rpmb_internal.h"
#include <string.h>

typedef struct
{
    uint8_t key_mac[32];
    uint8_t data[256];
    uint8_t nonce[16];
    uint32_t write_counter;
    uint16_t address;
    uint16_t block_count;
    uint16_t result;
    uint16_t req_resp;
} virtio_rpmb_frame_fields_t;

static bool hs_common_virtio_rpmb_key_available(hs_common_virtio_rpmb_t *dev)
{
    return dev->backend_copy.key_present(dev);
}

static void hs_common_virtio_rpmb_frame_fill(hs_common_virtio_rpmb_t *dev, uint16_t result,
        uint16_t req_resp, uint32_t counter, uint16_t address, uint16_t block_count,
        const uint8_t *nonce, const uint8_t *data)
{
    virtio_rpmb_frame_init(dev->resp_frame);
    if(data != NULL)
    {
        memcpy(dev->resp_frame + VIRTIO_RPMB_FRAME_OFF_DATA, data, 256);
    }
    if(nonce != NULL)
    {
        memcpy(dev->resp_frame + VIRTIO_RPMB_FRAME_OFF_NONCE, nonce, 16);
    }
    virtio_rpmb_put_u32_be(dev->resp_frame + VIRTIO_RPMB_FRAME_OFF_WRITE_COUNTER, counter);
    virtio_rpmb_put_u16_be(dev->resp_frame + VIRTIO_RPMB_FRAME_OFF_ADDRESS, address);
    virtio_rpmb_put_u16_be(dev->resp_frame + VIRTIO_RPMB_FRAME_OFF_BLOCK_COUNT, block_count);
    virtio_rpmb_put_u16_be(dev->resp_frame + VIRTIO_RPMB_FRAME_OFF_RESULT, result);
    virtio_rpmb_put_u16_be(dev->resp_frame + VIRTIO_RPMB_FRAME_OFF_REQ_RESP, req_resp);
}

static bool hs_common_virtio_rpmb_mac_single(hs_common_virtio_rpmb_t *dev)
{
    if(!dev->auth_key_valid || !hs_common_virtio_rpmb_key_available(dev))
    {
        return false;
    }
    if(!dev->backend_copy.mac_begin(dev, dev->auth_key) ||
       !dev->backend_copy.mac_update(dev,
               dev->resp_frame + VIRTIO_RPMB_FRAME_OFF_DATA,
               VIRTIO_RPMB_FRAME_MAC_LEN) ||
       !dev->backend_copy.mac_final(dev,
               dev->resp_frame + VIRTIO_RPMB_FRAME_OFF_KEY_MAC))
    {
        memset(dev->resp_frame + VIRTIO_RPMB_FRAME_OFF_KEY_MAC, 0, 32);
        return false;
    }
    return true;
}

static hs_common_virtio_error_t hs_common_virtio_rpmb_write_frame_at(hs_common_virtio_rpmb_t *dev,
        uint32_t frame_idx, const uint8_t frame[512])
{
    return hs_common_virtio_chain_write(&dev->active_ctx.chain, &dev->base.mem,
            (uint64_t)frame_idx * 512u, frame, 512, NULL);
}

static hs_common_virtio_error_t hs_common_virtio_rpmb_single_response(hs_common_virtio_rpmb_t *dev,
        uint16_t result, uint16_t req_resp, uint32_t counter, uint16_t address,
        const uint8_t *nonce, const uint8_t *data, bool compute_mac)
{
    hs_common_virtio_rpmb_frame_fill(dev, result, req_resp, counter, address, 0, nonce, data);
    if(compute_mac)
    {
        (void)hs_common_virtio_rpmb_mac_single(dev);
    }
    return hs_common_virtio_rpmb_write_frame_at(dev, 0, dev->resp_frame);
}

static hs_common_virtio_error_t hs_common_virtio_rpmb_complete_locked(hs_common_virtio_rpmb_t *dev,
        const hs_common_virtio_chain_t *chain, uint32_t used_len, bool has_write)
{
    hs_common_virtio_queue_t *q = hs_common_virtio_device_queue_get_locked(&dev->base, 0);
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

static bool hs_common_virtio_rpmb_read_fields(hs_common_virtio_rpmb_t *dev, uint32_t frame_idx,
        virtio_rpmb_frame_fields_t *f)
{
    uint8_t tail[12];
    if(!hs_common_virtio_rpmb_req_frame_read_locked(dev, frame_idx, 500,
            tail, sizeof(tail)))
    {
        return false;
    }
    memset(f, 0, sizeof(*f));
    f->write_counter = virtio_rpmb_get_u32_be(tail + 0);
    f->address = virtio_rpmb_get_u16_be(tail + 4);
    f->block_count = virtio_rpmb_get_u16_be(tail + 6);
    f->result = virtio_rpmb_get_u16_be(tail + 8);
    f->req_resp = virtio_rpmb_get_u16_be(tail + 10);
    return true;
}

static bool hs_common_virtio_rpmb_read_key_mac(hs_common_virtio_rpmb_t *dev, uint32_t frame_idx,
        uint8_t mac[32])
{
    return hs_common_virtio_rpmb_req_frame_read_locked(dev, frame_idx,
            VIRTIO_RPMB_FRAME_OFF_KEY_MAC, mac, 32);
}

static bool hs_common_virtio_rpmb_read_nonce(hs_common_virtio_rpmb_t *dev, uint32_t frame_idx,
        uint8_t nonce[16])
{
    return hs_common_virtio_rpmb_req_frame_read_locked(dev, frame_idx,
            VIRTIO_RPMB_FRAME_OFF_NONCE, nonce, 16);
}

static bool hs_common_virtio_rpmb_read_data(hs_common_virtio_rpmb_t *dev, uint32_t frame_idx,
        uint8_t data[256])
{
    return hs_common_virtio_rpmb_req_frame_read_locked(dev, frame_idx,
            VIRTIO_RPMB_FRAME_OFF_DATA, data, 256);
}

static hs_common_virtio_error_t hs_common_virtio_rpmb_handle_program_key(hs_common_virtio_rpmb_t *dev,
        virtio_rpmb_frame_fields_t *f0, uint32_t frames)
{
    bool has_rr = false;
    if(frames == 2)
    {
        virtio_rpmb_frame_fields_t f1;
        if(!hs_common_virtio_rpmb_read_fields(dev, 1, &f1))
        {
            return HS_COMMON_VIRTIO_ERR_IO;
        }
        if(f1.req_resp != HS_COMMON_VIRTIO_RPMB_REQ_RESULT_READ)
        {
            return hs_common_virtio_rpmb_complete_locked(dev, &dev->active_ctx.chain, 0, false);
        }
        has_rr = true;
        if(dev->active_ctx.chain.writable_len < 512 ||
           (dev->active_ctx.chain.writable_len % 512u) != 0)
        {
            return hs_common_virtio_rpmb_complete_locked(dev, &dev->active_ctx.chain, 0, false);
        }
        if(f1.block_count != 1)
        {
            uint32_t cnt = dev->backend_copy.counter_get(dev);
            hs_common_virtio_error_t err = hs_common_virtio_rpmb_single_response(dev,
                    HS_COMMON_VIRTIO_RPMB_RES_GENERAL_FAILURE,
                    HS_COMMON_VIRTIO_RPMB_RESP_PROGRAM_KEY, cnt, 0, NULL, NULL,
                    hs_common_virtio_rpmb_key_available(dev));
            if(err != HS_COMMON_VIRTIO_OK)
            {
                return err;
            }
            return hs_common_virtio_rpmb_complete_locked(dev, &dev->active_ctx.chain, 512, true);
        }
    }
    else if(frames != 1)
    {
        return hs_common_virtio_rpmb_complete_locked(dev, &dev->active_ctx.chain, 0, false);
    }
    uint16_t result;
    if(f0->block_count != 1)
    {
        result = HS_COMMON_VIRTIO_RPMB_RES_GENERAL_FAILURE;
    }
    else
    {
        uint8_t key[32];
        if(!hs_common_virtio_rpmb_read_key_mac(dev, 0, key))
        {
            return HS_COMMON_VIRTIO_ERR_IO;
        }
        if(dev->backend_copy.key_program(dev, key))
        {
            memcpy(dev->auth_key, key, 32);
            dev->auth_key_valid = 1;
            virtio_rpmb_key_cache_store(dev->backend_copy.usr, key);
            result = HS_COMMON_VIRTIO_RPMB_RES_OK;
        }
        else
        {
            result = HS_COMMON_VIRTIO_RPMB_RES_WRITE_FAILURE;
        }
    }
    if(has_rr)
    {
        uint32_t cnt = dev->backend_copy.counter_get(dev);
        hs_common_virtio_error_t err = hs_common_virtio_rpmb_single_response(dev, result,
                HS_COMMON_VIRTIO_RPMB_RESP_PROGRAM_KEY, cnt, 0, NULL, NULL,
                hs_common_virtio_rpmb_key_available(dev));
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        return hs_common_virtio_rpmb_complete_locked(dev, &dev->active_ctx.chain, 512, true);
    }
    return hs_common_virtio_rpmb_complete_locked(dev, &dev->active_ctx.chain, 0, false);
}

static hs_common_virtio_error_t hs_common_virtio_rpmb_handle_get_counter(hs_common_virtio_rpmb_t *dev,
        virtio_rpmb_frame_fields_t *f0, uint32_t frames)
{
    if(frames != 1 || dev->active_ctx.chain.writable_len != 512)
    {
        return hs_common_virtio_rpmb_complete_locked(dev, &dev->active_ctx.chain, 0, false);
    }
    uint16_t result;
    bool key_present = hs_common_virtio_rpmb_key_available(dev);
    if(!key_present)
    {
        result = HS_COMMON_VIRTIO_RPMB_RES_NO_AUTH_KEY;
    }
    else if(f0->block_count != 1)
    {
        result = HS_COMMON_VIRTIO_RPMB_RES_GENERAL_FAILURE;
    }
    else
    {
        result = HS_COMMON_VIRTIO_RPMB_RES_OK;
    }
    uint8_t nonce[16];
    if(!hs_common_virtio_rpmb_read_nonce(dev, 0, nonce))
    {
        return HS_COMMON_VIRTIO_ERR_IO;
    }
    uint32_t cnt = dev->backend_copy.counter_get(dev);
    hs_common_virtio_error_t err = hs_common_virtio_rpmb_single_response(dev, result,
            HS_COMMON_VIRTIO_RPMB_RESP_GET_COUNTER, cnt, 0, nonce, NULL,
            key_present);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    return hs_common_virtio_rpmb_complete_locked(dev, &dev->active_ctx.chain, 512, true);
}

static hs_common_virtio_error_t hs_common_virtio_rpmb_handle_data_write(hs_common_virtio_rpmb_t *dev,
        virtio_rpmb_frame_fields_t *f0, uint32_t frames)
{
    uint64_t wlen = dev->active_ctx.chain.writable_len;
    uint16_t n = f0->block_count;
    if(f0->req_resp != HS_COMMON_VIRTIO_RPMB_REQ_DATA_WRITE)
    {
        return hs_common_virtio_rpmb_complete_locked(dev, &dev->active_ctx.chain, 0, false);
    }
    bool has_rr = false;
    bool tail_block_ok = true;
    if(n == 0)
    {
        /* N=0 时帧 0 仍为请求头帧；可附带 1 个 RESULT_READ 尾帧。 */
        if(frames == 2)
        {
            virtio_rpmb_frame_fields_t ft;
            if(!hs_common_virtio_rpmb_read_fields(dev, 1, &ft))
            {
                return HS_COMMON_VIRTIO_ERR_IO;
            }
            if(ft.req_resp != HS_COMMON_VIRTIO_RPMB_REQ_RESULT_READ)
            {
                return hs_common_virtio_rpmb_complete_locked(dev, &dev->active_ctx.chain, 0, false);
            }
            has_rr = true;
            tail_block_ok = ft.block_count == 1;
        }
        else if(frames != 1)
        {
            return hs_common_virtio_rpmb_complete_locked(dev, &dev->active_ctx.chain, 0, false);
        }
    }
    else if(frames == (uint32_t)n + 1u)
    {
        virtio_rpmb_frame_fields_t ft;
        if(!hs_common_virtio_rpmb_read_fields(dev, (uint32_t)n, &ft))
        {
            return HS_COMMON_VIRTIO_ERR_IO;
        }
        if(ft.req_resp != HS_COMMON_VIRTIO_RPMB_REQ_RESULT_READ)
        {
            return hs_common_virtio_rpmb_complete_locked(dev, &dev->active_ctx.chain, 0, false);
        }
        has_rr = true;
        tail_block_ok = ft.block_count == 1;
    }
    else if(frames != (uint32_t)n)
    {
        return hs_common_virtio_rpmb_complete_locked(dev, &dev->active_ctx.chain, 0, false);
    }
    if(has_rr &&
       (wlen < 512 || (wlen % 512u) != 0))
    {
        return hs_common_virtio_rpmb_complete_locked(dev, &dev->active_ctx.chain, 0, false);
    }
    bool structure_ok = tail_block_ok;
    if(structure_ok && n > 0)
    {
        for(uint32_t i = 0; i < (uint32_t)n; i++)
        {
            virtio_rpmb_frame_fields_t fi;
            if(!hs_common_virtio_rpmb_read_fields(dev, i, &fi))
            {
                return HS_COMMON_VIRTIO_ERR_IO;
            }
            if(fi.req_resp != HS_COMMON_VIRTIO_RPMB_REQ_DATA_WRITE ||
               fi.address != f0->address ||
               fi.block_count != f0->block_count ||
               fi.write_counter != f0->write_counter)
            {
                structure_ok = false;
                break;
            }
        }
    }
    if(!structure_ok)
    {
        if(has_rr)
        {
            uint32_t cnt = dev->backend_copy.counter_get(dev);
            hs_common_virtio_error_t err = hs_common_virtio_rpmb_single_response(dev,
                    HS_COMMON_VIRTIO_RPMB_RES_GENERAL_FAILURE,
                    HS_COMMON_VIRTIO_RPMB_RESP_DATA_WRITE, cnt, f0->address,
                    NULL, NULL, hs_common_virtio_rpmb_key_available(dev));
            if(err != HS_COMMON_VIRTIO_OK)
            {
                return err;
            }
            return hs_common_virtio_rpmb_complete_locked(dev, &dev->active_ctx.chain, 512, true);
        }
        return hs_common_virtio_rpmb_complete_locked(dev, &dev->active_ctx.chain, 0, false);
    }
    uint16_t result = HS_COMMON_VIRTIO_RPMB_RES_OK;
    bool key_present = hs_common_virtio_rpmb_key_available(dev);
    uint32_t current = dev->backend_copy.counter_get(dev);
    uint32_t total_blocks = (uint32_t)dev->config.capacity * 512u;
    if(!key_present)
    {
        result = HS_COMMON_VIRTIO_RPMB_RES_NO_AUTH_KEY;
    }
    else if(n == 0 || (dev->config.max_wr_cnt != 0 && n > dev->config.max_wr_cnt))
    {
        result = HS_COMMON_VIRTIO_RPMB_RES_GENERAL_FAILURE;
    }
    else if(current == 0xffffffffu)
    {
        result = HS_COMMON_VIRTIO_RPMB_RES_WRITE_COUNTER_EXPIRED;
    }
    else if((uint32_t)f0->address + (uint32_t)n > total_blocks)
    {
        result = HS_COMMON_VIRTIO_RPMB_RES_ADDR_FAILURE;
    }
    else
    {
        bool auth_ok = true;
        if(!dev->auth_key_valid)
        {
            auth_ok = false;
        }
        else if(!dev->backend_copy.mac_begin(dev, dev->auth_key))
        {
            auth_ok = false;
        }
        else
        {
            for(uint32_t i = 0; i < (uint32_t)n && auth_ok; i++)
            {
                if(i + 1u < (uint32_t)n)
                {
                    uint8_t km[32];
                    if(!hs_common_virtio_rpmb_read_key_mac(dev, i, km))
                    {
                        return HS_COMMON_VIRTIO_ERR_IO;
                    }
                    for(uint32_t b = 0; b < 32; b++)
                    {
                        if(km[b] != 0)
                        {
                            auth_ok = false;
                            break;
                        }
                    }
                }
                if(!hs_common_virtio_rpmb_req_frame_read_locked(dev, i,
                        VIRTIO_RPMB_FRAME_OFF_DATA, dev->mac_buf,
                        VIRTIO_RPMB_FRAME_MAC_LEN))
                {
                    return HS_COMMON_VIRTIO_ERR_IO;
                }
                if(!dev->backend_copy.mac_update(dev,
                        dev->mac_buf, VIRTIO_RPMB_FRAME_MAC_LEN))
                {
                    auth_ok = false;
                }
            }
            uint8_t out[32];
            uint8_t last_km[32];
            if(auth_ok &&
               (!dev->backend_copy.mac_final(dev, out) ||
                !hs_common_virtio_rpmb_read_key_mac(dev, (uint32_t)n - 1u, last_km)))
            {
                auth_ok = false;
            }
            if(auth_ok && memcmp(out, last_km, 32) != 0)
            {
                auth_ok = false;
            }
        }
        if(!auth_ok)
        {
            result = HS_COMMON_VIRTIO_RPMB_RES_AUTH_FAILURE;
        }
        else if(f0->write_counter != current)
        {
            result = HS_COMMON_VIRTIO_RPMB_RES_COUNT_FAILURE;
        }
        else
        {
            bool write_ok = true;
            for(uint32_t i = 0; i < (uint32_t)n; i++)
            {
                if(!hs_common_virtio_rpmb_read_data(dev, i, dev->data_buf))
                {
                    return HS_COMMON_VIRTIO_ERR_IO;
                }
                if(!dev->backend_copy.data_write_block(dev,
                        (uint16_t)(f0->address + i), dev->data_buf))
                {
                    write_ok = false;
                    break;
                }
            }
            if(!write_ok)
            {
                result = HS_COMMON_VIRTIO_RPMB_RES_WRITE_FAILURE;
            }
            else if(!dev->backend_copy.counter_commit(dev, current + 1u))
            {
                result = HS_COMMON_VIRTIO_RPMB_RES_GENERAL_FAILURE;
            }
            else
            {
                result = HS_COMMON_VIRTIO_RPMB_RES_OK;
                current = current + 1u;
            }
        }
    }
    if(has_rr)
    {
        hs_common_virtio_error_t err = hs_common_virtio_rpmb_single_response(dev, result,
                HS_COMMON_VIRTIO_RPMB_RESP_DATA_WRITE, current, f0->address,
                NULL, NULL, key_present);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        return hs_common_virtio_rpmb_complete_locked(dev, &dev->active_ctx.chain, 512, true);
    }
    return hs_common_virtio_rpmb_complete_locked(dev, &dev->active_ctx.chain, 0, false);
}

static hs_common_virtio_error_t hs_common_virtio_rpmb_handle_data_read(hs_common_virtio_rpmb_t *dev,
        virtio_rpmb_frame_fields_t *f0, uint32_t frames)
{
    uint64_t wlen = dev->active_ctx.chain.writable_len;
    if(frames != 1 || (wlen % 512u) != 0 || wlen < 512)
    {
        return hs_common_virtio_rpmb_complete_locked(dev, &dev->active_ctx.chain, 0, false);
    }
    uint8_t nonce[16];
    if(!hs_common_virtio_rpmb_read_nonce(dev, 0, nonce))
    {
        return HS_COMMON_VIRTIO_ERR_IO;
    }
    uint16_t n = f0->block_count;
    bool key_present = hs_common_virtio_rpmb_key_available(dev);
    uint32_t current = dev->backend_copy.counter_get(dev);
    uint32_t total_blocks = (uint32_t)dev->config.capacity * 512u;
    bool n_ok = n >= 1 && (dev->config.max_rd_cnt == 0 || n <= dev->config.max_rd_cnt);
    uint64_t need_bytes = (uint64_t)n * 512u;
    bool can_write_n = n_ok && wlen >= need_bytes;
    uint16_t result = HS_COMMON_VIRTIO_RPMB_RES_OK;
    if(!key_present)
    {
        result = HS_COMMON_VIRTIO_RPMB_RES_NO_AUTH_KEY;
    }
    else if(!n_ok || !can_write_n)
    {
        /* N=0/超限或 N 合法但可写缓冲不足以容纳 N 帧：单帧错误响应，不得伪报 OK。 */
        result = HS_COMMON_VIRTIO_RPMB_RES_GENERAL_FAILURE;
    }
    else if((uint32_t)f0->address + (uint32_t)n > total_blocks)
    {
        result = HS_COMMON_VIRTIO_RPMB_RES_ADDR_FAILURE;
    }
    if(!can_write_n)
    {
        uint16_t result_single = key_present ? HS_COMMON_VIRTIO_RPMB_RES_GENERAL_FAILURE :
                HS_COMMON_VIRTIO_RPMB_RES_NO_AUTH_KEY;
        hs_common_virtio_error_t err = hs_common_virtio_rpmb_single_response(dev, result_single,
                HS_COMMON_VIRTIO_RPMB_RESP_DATA_READ, current, f0->address, nonce,
                NULL, key_present);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        return hs_common_virtio_rpmb_complete_locked(dev, &dev->active_ctx.chain, 512, true);
    }
    bool use_mac = key_present && dev->auth_key_valid &&
                   dev->backend_copy.mac_begin(dev, dev->auth_key);
    bool any_write = false;
    hs_common_virtio_error_t write_err = HS_COMMON_VIRTIO_OK;
    if(result == HS_COMMON_VIRTIO_RPMB_RES_OK)
    {
        for(uint32_t i = 0; i < (uint32_t)n; i++)
        {
            if(!dev->backend_copy.data_read_block(dev,
                    (uint16_t)(f0->address + i), dev->data_buf))
            {
                result = HS_COMMON_VIRTIO_RPMB_RES_READ_FAILURE;
                break;
            }
            hs_common_virtio_rpmb_frame_fill(dev, result, HS_COMMON_VIRTIO_RPMB_RESP_DATA_READ,
                    current, f0->address, n, nonce, dev->data_buf);
            write_err = hs_common_virtio_rpmb_write_frame_at(dev, i, dev->resp_frame);
            if(write_err != HS_COMMON_VIRTIO_OK)
            {
                return write_err;
            }
            any_write = true;
            if(use_mac)
            {
                if(!dev->backend_copy.mac_update(dev,
                        dev->resp_frame + VIRTIO_RPMB_FRAME_OFF_DATA,
                        VIRTIO_RPMB_FRAME_MAC_LEN))
                {
                    use_mac = false;
                }
            }
        }
    }
    if(result != HS_COMMON_VIRTIO_RPMB_RES_OK)
    {
        /* 任一块读取失败/无密钥/地址错误：统一重写全部 N 帧，失败时 data 全 0、不泄漏部分数据。 */
        if(use_mac)
        {
            use_mac = dev->backend_copy.mac_begin(dev,
                    dev->auth_key);
        }
        for(uint32_t i = 0; i < (uint32_t)n; i++)
        {
            hs_common_virtio_rpmb_frame_fill(dev, result, HS_COMMON_VIRTIO_RPMB_RESP_DATA_READ,
                    current, f0->address, n, nonce, NULL);
            write_err = hs_common_virtio_rpmb_write_frame_at(dev, i, dev->resp_frame);
            if(write_err != HS_COMMON_VIRTIO_OK)
            {
                return write_err;
            }
            any_write = true;
            if(use_mac)
            {
                if(!dev->backend_copy.mac_update(dev,
                        dev->resp_frame + VIRTIO_RPMB_FRAME_OFF_DATA,
                        VIRTIO_RPMB_FRAME_MAC_LEN))
                {
                    use_mac = false;
                }
            }
        }
    }
    (void)any_write;
    if(use_mac)
    {
        uint8_t mac[32];
        if(dev->backend_copy.mac_final(dev, mac))
        {
            hs_common_virtio_error_t err = hs_common_virtio_chain_write(
                    &dev->active_ctx.chain, &dev->base.mem,
                    (uint64_t)((uint32_t)n - 1u) * 512u + VIRTIO_RPMB_FRAME_OFF_KEY_MAC,
                    mac, 32, NULL);
            if(err != HS_COMMON_VIRTIO_OK)
            {
                return err;
            }
        }
    }
    return hs_common_virtio_rpmb_complete_locked(dev, &dev->active_ctx.chain,
            (uint32_t)n * 512u, true);
}

hs_common_virtio_error_t virtio_rpmb_process_active_locked(hs_common_virtio_rpmb_t *dev)
{
    if(!dev->active)
    {
        return HS_COMMON_VIRTIO_OK;
    }
    uint64_t wlen = dev->active_ctx.chain.writable_len;
    uint64_t rlen = dev->active_ctx.chain.readable_len;
    if(rlen < 512 || (rlen % 512u) != 0 || (wlen % 512u) != 0)
    {
        hs_common_virtio_error_t err =
            hs_common_virtio_rpmb_complete_locked(dev, &dev->active_ctx.chain, 0, false);
        dev->active = 0;
        return err;
    }
    uint32_t frames = (uint32_t)(rlen / 512u);
    virtio_rpmb_frame_fields_t f0;
    if(!hs_common_virtio_rpmb_read_fields(dev, 0, &f0))
    {
        return HS_COMMON_VIRTIO_ERR_IO;
    }
    hs_common_virtio_error_t err;
    switch(f0.req_resp)
    {
    case HS_COMMON_VIRTIO_RPMB_REQ_PROGRAM_KEY:
        err = hs_common_virtio_rpmb_handle_program_key(dev, &f0, frames);
        break;
    case HS_COMMON_VIRTIO_RPMB_REQ_GET_WRITE_COUNTER:
        err = hs_common_virtio_rpmb_handle_get_counter(dev, &f0, frames);
        break;
    case HS_COMMON_VIRTIO_RPMB_REQ_DATA_WRITE:
        err = hs_common_virtio_rpmb_handle_data_write(dev, &f0, frames);
        break;
    case HS_COMMON_VIRTIO_RPMB_REQ_DATA_READ:
        err = hs_common_virtio_rpmb_handle_data_read(dev, &f0, frames);
        break;
    default:
        err = hs_common_virtio_rpmb_complete_locked(dev, &dev->active_ctx.chain, 0, false);
        break;
    }
    if(err == HS_COMMON_VIRTIO_OK)
    {
        dev->active = 0;
        memset(&dev->active_ctx, 0, sizeof(dev->active_ctx));
        dev->active_ctx.state = VIRTIO_RPMB_SLOT_IDLE;
    }
    return err;
}

hs_common_virtio_error_t virtio_rpmb_queue_notify_cb(hs_common_virtio_device_t *base, uint32_t queue_index,
        const hs_common_virtio_notify_data_t *notify)
{
    (void)notify;
    hs_common_virtio_rpmb_t *dev = (hs_common_virtio_rpmb_t *)base;
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(queue_index != 0)
    {
        return HS_COMMON_VIRTIO_ERR_QUEUE;
    }
    if(dev->active)
    {
        return HS_COMMON_VIRTIO_OK;
    }
    hs_common_virtio_queue_t *q = hs_common_virtio_device_queue_get_locked(&dev->base, 0);
    if(q == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_STATE;
    }
    hs_common_virtio_chain_t chain;
    hs_common_virtio_error_t err = hs_common_virtio_queue_pop_locked(q, &chain);
    if(err == HS_COMMON_VIRTIO_ERR_EMPTY || err == HS_COMMON_VIRTIO_ERR_STATE)
    {
        return HS_COMMON_VIRTIO_OK;
    }
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    memset(&dev->active_ctx, 0, sizeof(dev->active_ctx));
    dev->active_ctx.chain = chain;
    dev->active_ctx.state = VIRTIO_RPMB_SLOT_ARMED;
    dev->active = 1;
    return HS_COMMON_VIRTIO_OK;
}

hs_common_virtio_error_t virtio_rpmb_queue_reset_cb(hs_common_virtio_device_t *base, uint32_t queue_index)
{
    hs_common_virtio_rpmb_t *dev = (hs_common_virtio_rpmb_t *)base;
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(queue_index != 0)
    {
        return HS_COMMON_VIRTIO_ERR_QUEUE;
    }
    dev->active = 0;
    memset(&dev->active_ctx, 0, sizeof(dev->active_ctx));
    memset(dev->resp_frame, 0, sizeof(dev->resp_frame));
    memset(dev->data_buf, 0, sizeof(dev->data_buf));
    memset(dev->mac_buf, 0, sizeof(dev->mac_buf));
    dev->active_ctx.state = VIRTIO_RPMB_SLOT_IDLE;
    return HS_COMMON_VIRTIO_OK;
}

void virtio_rpmb_reset_cb(hs_common_virtio_device_t *base, bool legacy)
{
    (void)legacy;
    hs_common_virtio_rpmb_t *dev = (hs_common_virtio_rpmb_t *)base;
    if(dev == NULL)
    {
        return;
    }
    dev->active = 0;
    memset(&dev->active_ctx, 0, sizeof(dev->active_ctx));
    memset(dev->resp_frame, 0, sizeof(dev->resp_frame));
    memset(dev->data_buf, 0, sizeof(dev->data_buf));
    memset(dev->mac_buf, 0, sizeof(dev->mac_buf));
    dev->active_ctx.state = VIRTIO_RPMB_SLOT_IDLE;
    /* 保留认证密钥缓存以支持跨复位 MAC；后端持久状态不变 */
}

hs_common_virtio_error_t virtio_rpmb_loop_cb(hs_common_virtio_device_t *base)
{
    hs_common_virtio_rpmb_t *dev = (hs_common_virtio_rpmb_t *)base;
    if(dev == NULL || base == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    bool active = hs_common_virtio_device_can_process_locked(base) &&
                  hs_common_virtio_device_config_update_allowed_locked(base);
    bool drain = hs_common_virtio_device_suspend_pending_locked(base);
    if(!active && !drain)
    {
        return HS_COMMON_VIRTIO_OK;
    }
    hs_common_virtio_error_t err = virtio_rpmb_process_active_locked(dev);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    if(!active)
    {
        return HS_COMMON_VIRTIO_OK;
    }
    hs_common_virtio_queue_t *q = hs_common_virtio_device_queue_get_locked(
            (hs_common_virtio_device_t *)base, 0);
    if(q == NULL || !hs_common_virtio_queue_is_ready_locked(q))
    {
        return HS_COMMON_VIRTIO_OK;
    }
    for(;;)
    {
        if(dev->active)
        {
            break;
        }
        hs_common_virtio_chain_t chain;
        err = hs_common_virtio_queue_pop_locked(q, &chain);
        if(err == HS_COMMON_VIRTIO_ERR_EMPTY || err == HS_COMMON_VIRTIO_ERR_STATE)
        {
            break;
        }
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        memset(&dev->active_ctx, 0, sizeof(dev->active_ctx));
        dev->active_ctx.chain = chain;
        dev->active_ctx.state = VIRTIO_RPMB_SLOT_ARMED;
        dev->active = 1;
        err = virtio_rpmb_process_active_locked(dev);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
    }
    return HS_COMMON_VIRTIO_OK;
}
