/***************************************************************
 * Name:      virtio_vsock_config.c
 * Purpose:   实现virtio-vsock配置、特性与CID管理
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_vsock_internal.h"
#include <string.h>

bool virtio_vsock_cid_valid(uint64_t cid)
{
    return (cid >> 32) == 0 && cid >= 3u && cid <= 0xfffffffeull;
}

bool virtio_vsock_neg_locked(const hs_common_virtio_vsock_t *dev, uint32_t bit)
{
    return hs_common_virtio_device_feature_negotiated_locked(&dev->base, bit);
}

bool virtio_vsock_host_has_cb(const hs_common_virtio_vsock_t *dev, uint32_t bit)
{
    const hs_common_virtio_features_t *host =
            hs_common_virtio_device_host_features_get_locked(&dev->base);
    return host != NULL && hs_common_virtio_feature_test(host, bit);
}

bool virtio_vsock_stream_enabled_locked(const hs_common_virtio_vsock_t *dev)
{
    bool stream = virtio_vsock_neg_locked(dev, HS_COMMON_VIRTIO_VSOCK_F_STREAM);
    bool seq = virtio_vsock_neg_locked(dev, HS_COMMON_VIRTIO_VSOCK_F_SEQPACKET);
    bool no_implied = virtio_vsock_neg_locked(dev,
            HS_COMMON_VIRTIO_VSOCK_F_NO_IMPLIED_STREAM);
    if(stream)
    {
        return true;
    }
    if(!seq && !no_implied)
    {
        return true;
    }
    if(seq && !no_implied)
    {
        return true;
    }
    return false;
}

bool virtio_vsock_seqpacket_enabled_locked(const hs_common_virtio_vsock_t *dev)
{
    return virtio_vsock_neg_locked(dev, HS_COMMON_VIRTIO_VSOCK_F_SEQPACKET);
}

hs_common_virtio_error_t virtio_vsock_get_features_cb(void *usr,
        const hs_common_virtio_device_t *base, hs_common_virtio_features_t *out)
{
    hs_common_virtio_vsock_t *dev = (hs_common_virtio_vsock_t *)usr;
    if(dev == NULL || base == NULL || out == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    hs_common_virtio_features_zero(out);
    uint32_t requested = dev->params.features;
    uint32_t caps = dev->backend_copy.caps;
    if((requested & (1u << HS_COMMON_VIRTIO_VSOCK_F_STREAM)) != 0 &&
       (caps & HS_COMMON_VIRTIO_VSOCK_CAP_STREAM) != 0)
    {
        hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_VSOCK_F_STREAM);
    }
    if((requested & (1u << HS_COMMON_VIRTIO_VSOCK_F_SEQPACKET)) != 0 &&
       (caps & HS_COMMON_VIRTIO_VSOCK_CAP_SEQPACKET) != 0)
    {
        hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_VSOCK_F_SEQPACKET);
    }
    if((requested & (1u << HS_COMMON_VIRTIO_VSOCK_F_NO_IMPLIED_STREAM)) != 0)
    {
        hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_VSOCK_F_NO_IMPLIED_STREAM);
    }
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_RING_INDIRECT_DESC);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_RING_EVENT_IDX);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_RING_PACKED);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_IN_ORDER);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_NOTIFICATION_DATA);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_RING_RESET);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_SUSPEND);
    return HS_COMMON_VIRTIO_OK;
}

hs_common_virtio_error_t virtio_vsock_validate_features_cb(void *usr,
        const hs_common_virtio_device_t *base, const hs_common_virtio_features_t *guest)
{
    (void)usr;
    (void)base;
    (void)guest;
    return HS_COMMON_VIRTIO_OK;
}

uint32_t virtio_vsock_config_size_cb(void *usr, const hs_common_virtio_device_t *base)
{
    (void)usr;
    (void)base;
    return 8u;
}

bool virtio_vsock_config_read_cb(void *usr, uint32_t offset, uint8_t *buf, size_t len,
        bool legacy_native)
{
    hs_common_virtio_vsock_t *dev = (hs_common_virtio_vsock_t *)usr;
    (void)legacy_native;
    if(dev == NULL || buf == NULL || len == 0 ||
       (uint64_t)offset + (uint64_t)len > 8u)
    {
        return false;
    }
    uint8_t image[8];
    hs_common_virtio_encode_u64(image, dev->guest_cid, false);
    memcpy(buf, image + offset, len);
    return true;
}

bool virtio_vsock_config_write_cb(void *usr, uint32_t offset, const uint8_t *buf,
        size_t len, bool legacy_native)
{
    (void)usr;
    (void)offset;
    (void)buf;
    (void)len;
    (void)legacy_native;
    return true;
}

hs_common_virtio_error_t virtio_vsock_update_cid_locked(hs_common_virtio_vsock_t *dev,
        uint64_t new_cid)
{
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(new_cid == dev->guest_cid)
    {
        return HS_COMMON_VIRTIO_OK;
    }
    uint64_t old = dev->guest_cid;
    dev->guest_cid = new_cid;
    if(hs_common_virtio_device_config_changed_locked(&dev->base, true) !=
       HS_COMMON_VIRTIO_OK)
    {
        dev->guest_cid = old;
        return HS_COMMON_VIRTIO_ERR_STATE;
    }
    return HS_COMMON_VIRTIO_OK;
}

uint32_t virtio_vsock_queue_role_locked(const hs_common_virtio_vsock_t *dev,
        uint32_t index)
{
    (void)dev;
    if(index == 0u) return HS_COMMON_VIRTIO_VSOCK_ROLE_RX;
    if(index == 1u) return HS_COMMON_VIRTIO_VSOCK_ROLE_TX;
    if(index == 2u) return HS_COMMON_VIRTIO_VSOCK_ROLE_EVENT;
    return 0;
}

uint32_t virtio_vsock_queue_size_locked(const hs_common_virtio_vsock_t *dev,
        uint32_t index)
{
    (void)dev;
    if(index == 0u || index == 1u) return HS_COMMON_VIRTIO_VSOCK_DATA_QUEUE_SIZE;
    if(index == 2u) return HS_COMMON_VIRTIO_VSOCK_EVENT_QUEUE_SIZE;
    return 0;
}

uint32_t virtio_vsock_queue_size_max_get_cb(void *usr,
        const hs_common_virtio_device_t *base, uint32_t index)
{
    (void)base;
    hs_common_virtio_vsock_t *dev = (hs_common_virtio_vsock_t *)usr;
    if(dev == NULL) return 0;
    return virtio_vsock_queue_size_locked(dev, index);
}

uint32_t virtio_vsock_queue_role_get_cb(void *usr,
        const hs_common_virtio_device_t *base, uint32_t index)
{
    (void)base;
    hs_common_virtio_vsock_t *dev = (hs_common_virtio_vsock_t *)usr;
    if(dev == NULL) return 0;
    return virtio_vsock_queue_role_locked(dev, index);
}

uint64_t virtio_vsock_next_token_locked(hs_common_virtio_vsock_t *dev)
{
    do
    {
        dev->next_token++;
        if(dev->next_token == 0) dev->next_token = 1;
    } while(dev->next_token == 0);
    return dev->next_token;
}

uint32_t virtio_vsock_next_backend_id_locked(hs_common_virtio_vsock_t *dev)
{
    for(uint32_t guard = 0; guard < 0xffffu; guard++)
    {
        dev->next_backend_id++;
        if(dev->next_backend_id == 0) dev->next_backend_id = 1;
        bool used = false;
        for(uint32_t i = 0; i < HS_COMMON_VIRTIO_VSOCK_MAX_CONNS; i++)
        {
            if(dev->conns[i].state != HS_COMMON_VIRTIO_VSOCK_CONN_FREE &&
               dev->conns[i].backend_id == dev->next_backend_id)
            {
                used = true;
                break;
            }
        }
        if(!used)
        {
            return dev->next_backend_id;
        }
    }
    return dev->next_backend_id;
}
