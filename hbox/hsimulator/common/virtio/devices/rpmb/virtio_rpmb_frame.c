/***************************************************************
 * Name:      virtio_rpmb_frame.c
 * Purpose:   实现virtio-rpmb帧与访问器辅助
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_rpmb_internal.h"
#include <string.h>

void virtio_rpmb_put_u16_be(uint8_t *p, uint16_t v)
{
    if(p == NULL)
    {
        return;
    }
    p[0] = (uint8_t)(v >> 8);
    p[1] = (uint8_t)(v & 0xffu);
}

void virtio_rpmb_put_u32_be(uint8_t *p, uint32_t v)
{
    if(p == NULL)
    {
        return;
    }
    p[0] = (uint8_t)(v >> 24);
    p[1] = (uint8_t)(v >> 16);
    p[2] = (uint8_t)(v >> 8);
    p[3] = (uint8_t)(v & 0xffu);
}

uint16_t virtio_rpmb_get_u16_be(const uint8_t *p)
{
    if(p == NULL)
    {
        return 0;
    }
    return (uint16_t)(((uint16_t)p[0] << 8) | (uint16_t)p[1]);
}

uint32_t virtio_rpmb_get_u32_be(const uint8_t *p)
{
    if(p == NULL)
    {
        return 0;
    }
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) |
           ((uint32_t)p[2] << 8) | (uint32_t)p[3];
}

void virtio_rpmb_frame_init(uint8_t frame[512])
{
    if(frame != NULL)
    {
        memset(frame, 0, 512);
    }
}

bool hs_common_virtio_rpmb_req_read_locked(hs_common_virtio_rpmb_t *dev,
        uint32_t offset, void *buf, uint32_t len)
{
    if(dev == NULL || !dev->active || (buf == NULL && len != 0))
    {
        return false;
    }
    if((uint64_t)offset + (uint64_t)len > dev->active_ctx.chain.readable_len)
    {
        return false;
    }
    return hs_common_virtio_chain_read(&dev->active_ctx.chain, &dev->base.mem,
            offset, buf, len, NULL) == HS_COMMON_VIRTIO_OK;
}

bool hs_common_virtio_rpmb_req_frame_read_locked(hs_common_virtio_rpmb_t *dev,
        uint32_t frame_idx, uint32_t frame_off, void *buf, uint32_t len)
{
    if(dev == NULL || (buf == NULL && len != 0) || frame_off > 512u ||
       len > 512u - frame_off)
    {
        return false;
    }
    uint64_t off = (uint64_t)frame_idx * 512u + frame_off;
    if(off > 0xffffffffULL)
    {
        return false;
    }
    return hs_common_virtio_rpmb_req_read_locked(dev, (uint32_t)off, buf, len);
}

bool hs_common_virtio_rpmb_req_write_locked(hs_common_virtio_rpmb_t *dev,
        uint32_t offset, const void *buf, uint32_t len)
{
    if(dev == NULL || !dev->active || (buf == NULL && len != 0))
    {
        return false;
    }
    if((uint64_t)offset + (uint64_t)len > dev->active_ctx.chain.writable_len)
    {
        return false;
    }
    return hs_common_virtio_chain_write(&dev->active_ctx.chain, &dev->base.mem,
            offset, buf, len, NULL) == HS_COMMON_VIRTIO_OK;
}

bool hs_common_virtio_rpmb_req_read(hs_common_virtio_rpmb_t *dev,
        uint32_t offset, void *buf, uint32_t len)
{
    if(dev == NULL)
    {
        return false;
    }
    hs_common_virtio_device_lock(&dev->base);
    bool ok = hs_common_virtio_rpmb_req_read_locked(dev, offset, buf, len);
    hs_common_virtio_device_unlock_and_flush(&dev->base);
    return ok;
}

bool hs_common_virtio_rpmb_req_frame_read(hs_common_virtio_rpmb_t *dev,
        uint32_t frame_idx, uint32_t frame_off, void *buf, uint32_t len)
{
    if(dev == NULL)
    {
        return false;
    }
    hs_common_virtio_device_lock(&dev->base);
    bool ok = hs_common_virtio_rpmb_req_frame_read_locked(dev, frame_idx, frame_off,
            buf, len);
    hs_common_virtio_device_unlock_and_flush(&dev->base);
    return ok;
}

bool hs_common_virtio_rpmb_req_write(hs_common_virtio_rpmb_t *dev,
        uint32_t offset, const void *buf, uint32_t len)
{
    if(dev == NULL)
    {
        return false;
    }
    hs_common_virtio_device_lock(&dev->base);
    bool ok = hs_common_virtio_rpmb_req_write_locked(dev, offset, buf, len);
    hs_common_virtio_device_unlock_and_flush(&dev->base);
    return ok;
}

void hs_common_virtio_rpmb_frame_init(hs_common_virtio_rpmb_frame_t *frame)
{
    if(frame != NULL)
    {
        memset(frame, 0, sizeof(*frame));
    }
}

void hs_common_virtio_rpmb_frame_set_key_mac(hs_common_virtio_rpmb_frame_t *frame,
        const uint8_t key_mac[32])
{
    if(frame == NULL)
    {
        return;
    }
    if(key_mac != NULL) memcpy(frame->key_mac, key_mac, 32u);
    else memset(frame->key_mac, 0, sizeof(frame->key_mac));
}

void hs_common_virtio_rpmb_frame_get_key_mac(const hs_common_virtio_rpmb_frame_t *frame,
        uint8_t key_mac[32])
{
    if(key_mac == NULL)
    {
        return;
    }
    if(frame != NULL) memcpy(key_mac, frame->key_mac, 32u);
    else memset(key_mac, 0, 32u);
}

void hs_common_virtio_rpmb_frame_set_data(hs_common_virtio_rpmb_frame_t *frame,
        const uint8_t data[256])
{
    if(frame == NULL)
    {
        return;
    }
    if(data != NULL) memcpy(frame->data, data, 256u);
    else memset(frame->data, 0, sizeof(frame->data));
}

void hs_common_virtio_rpmb_frame_get_data(const hs_common_virtio_rpmb_frame_t *frame,
        uint8_t data[256])
{
    if(data == NULL)
    {
        return;
    }
    if(frame != NULL) memcpy(data, frame->data, 256u);
    else memset(data, 0, 256u);
}

void hs_common_virtio_rpmb_frame_set_nonce(hs_common_virtio_rpmb_frame_t *frame,
        const uint8_t nonce[16])
{
    if(frame == NULL)
    {
        return;
    }
    if(nonce != NULL) memcpy(frame->nonce, nonce, 16u);
    else memset(frame->nonce, 0, sizeof(frame->nonce));
}

void hs_common_virtio_rpmb_frame_get_nonce(const hs_common_virtio_rpmb_frame_t *frame,
        uint8_t nonce[16])
{
    if(nonce == NULL)
    {
        return;
    }
    if(frame != NULL) memcpy(nonce, frame->nonce, 16u);
    else memset(nonce, 0, 16u);
}

void hs_common_virtio_rpmb_frame_set_header(hs_common_virtio_rpmb_frame_t *frame,
        uint32_t write_counter, uint16_t address, uint16_t block_count,
        uint16_t result, uint16_t req_resp)
{
    if(frame == NULL)
    {
        return;
    }
    virtio_rpmb_put_u32_be(frame->write_counter, write_counter);
    virtio_rpmb_put_u16_be(frame->address, address);
    virtio_rpmb_put_u16_be(frame->block_count, block_count);
    virtio_rpmb_put_u16_be(frame->result, result);
    virtio_rpmb_put_u16_be(frame->req_resp, req_resp);
}

void hs_common_virtio_rpmb_frame_get_header(const hs_common_virtio_rpmb_frame_t *frame,
        uint32_t *write_counter, uint16_t *address, uint16_t *block_count,
        uint16_t *result, uint16_t *req_resp)
{
    if(write_counter != NULL)
    {
        *write_counter = frame != NULL ?
                virtio_rpmb_get_u32_be(frame->write_counter) : 0u;
    }
    if(address != NULL)
    {
        *address = frame != NULL ? virtio_rpmb_get_u16_be(frame->address) : 0u;
    }
    if(block_count != NULL)
    {
        *block_count = frame != NULL ?
                virtio_rpmb_get_u16_be(frame->block_count) : 0u;
    }
    if(result != NULL)
    {
        *result = frame != NULL ? virtio_rpmb_get_u16_be(frame->result) : 0u;
    }
    if(req_resp != NULL)
    {
        *req_resp = frame != NULL ? virtio_rpmb_get_u16_be(frame->req_resp) : 0u;
    }
}

void hs_common_virtio_rpmb_req_ctx_init(hs_common_virtio_rpmb_req_ctx_t *ctx)
{
    if(ctx == NULL)
    {
        return;
    }
    memset(ctx, 0, sizeof(*ctx));
    hs_common_virtio_chain_init(&ctx->chain);
}

void hs_common_virtio_rpmb_req_ctx_set(hs_common_virtio_rpmb_req_ctx_t *ctx,
        const hs_common_virtio_chain_t *chain, uint32_t state)
{
    if(ctx == NULL)
    {
        return;
    }
    if(chain != NULL)
    {
        ctx->chain = *chain;
    }
    else
    {
        hs_common_virtio_chain_init(&ctx->chain);
    }
    ctx->state = state;
    ctx->reserved_flags = 0u;
}

void hs_common_virtio_rpmb_req_ctx_get(const hs_common_virtio_rpmb_req_ctx_t *ctx,
        hs_common_virtio_chain_t *chain, uint32_t *state)
{
    if(chain != NULL)
    {
        if(ctx != NULL) *chain = ctx->chain;
        else hs_common_virtio_chain_init(chain);
    }
    if(state != NULL)
    {
        *state = ctx != NULL ? ctx->state : 0u;
    }
}
