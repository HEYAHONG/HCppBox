/***************************************************************
 * Name:      virtio_fs_notify.c
 * Purpose:   实现virtio-fs通知队列投递
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_fs_internal.h"
#include <string.h>

hs_common_virtio_error_t virtio_fs_deliver_notifications_locked(hs_common_virtio_fs_t *dev,
        bool force)
{
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(!dev->flags.notify_supported ||
       !hs_common_virtio_device_feature_negotiated_locked(&dev->base,
               HS_COMMON_VIRTIO_FS_F_NOTIFICATION) ||
       !dev->flags.session_valid ||
       !hs_common_virtio_device_config_update_allowed_locked(&dev->base))
    {
        return HS_COMMON_VIRTIO_OK;
    }
    if(!force && !dev->flags.notify_pending)
    {
        return HS_COMMON_VIRTIO_OK;
    }
    hs_common_virtio_queue_t *q = hs_common_virtio_device_queue_get_locked(&dev->base, 1);
    if(q == NULL || !hs_common_virtio_queue_is_ready_locked(q) ||
       !hs_common_virtio_device_can_process_locked(&dev->base))
    {
        return HS_COMMON_VIRTIO_OK;
    }
    uint32_t big_endian = dev->flags.session_big_endian ? 1u : 0u;
    for(;;)
    {
        bool has = false;
        hs_common_virtio_error_t err = hs_common_virtio_queue_has_avail_locked(q, &has);
        if(err == HS_COMMON_VIRTIO_ERR_EMPTY || err == HS_COMMON_VIRTIO_ERR_STATE)
        {
            return HS_COMMON_VIRTIO_OK;
        }
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        if(!has)
        {
            return HS_COMMON_VIRTIO_OK;
        }
        hs_common_virtio_queue_cursor_t cursor;
        err = hs_common_virtio_queue_peek_begin_locked(q, &cursor);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err == HS_COMMON_VIRTIO_ERR_STATE ? HS_COMMON_VIRTIO_OK : err;
        }
        hs_common_virtio_chain_t chain;
        err = hs_common_virtio_queue_peek_next_locked(q, &cursor, &chain);
        if(err == HS_COMMON_VIRTIO_ERR_EMPTY || err == HS_COMMON_VIRTIO_ERR_STATE)
        {
            hs_common_virtio_queue_peek_rollback_locked(q, &cursor);
            return HS_COMMON_VIRTIO_OK;
        }
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        if(chain.writable_len < dev->config.notify_buf_size)
        {
            err = hs_common_virtio_queue_peek_commit_locked(q, &cursor);
            if(err != HS_COMMON_VIRTIO_OK)
            {
                return err;
            }
            err = virtio_fs_complete_chain_locked(dev, 1, &chain, 0, false);
            if(err != HS_COMMON_VIRTIO_OK)
            {
                return err;
            }
            continue;
        }
        if(dev->backend_copy.notify_poll == NULL)
        {
            hs_common_virtio_queue_peek_rollback_locked(q, &cursor);
            return HS_COMMON_VIRTIO_OK;
        }
        uint32_t code = 0;
        const uint8_t *payload = NULL;
        uint32_t payload_len = 0;
        if(!dev->backend_copy.notify_poll(dev->backend_copy.usr, dev, &code,
                &payload, &payload_len))
        {
            hs_common_virtio_queue_peek_rollback_locked(q, &cursor);
            dev->flags.notify_pending = 0;
            return HS_COMMON_VIRTIO_OK;
        }
        if(payload_len > dev->config.notify_buf_size - 16u ||
           (payload_len != 0 && payload == NULL))
        {
            err = hs_common_virtio_queue_peek_commit_locked(q, &cursor);
            if(err != HS_COMMON_VIRTIO_OK)
            {
                return err;
            }
            if(dev->backend_copy.notify_ack != NULL)
            {
                dev->backend_copy.notify_ack(dev->backend_copy.usr, dev, false);
            }
            err = virtio_fs_complete_chain_locked(dev, 1, &chain, 0, false);
            if(err != HS_COMMON_VIRTIO_OK)
            {
                return err;
            }
            continue;
        }
        err = hs_common_virtio_queue_peek_commit_locked(q, &cursor);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        if(chain.writable_len < dev->config.notify_buf_size)
        {
            if(dev->backend_copy.notify_ack != NULL)
            {
                dev->backend_copy.notify_ack(dev->backend_copy.usr, dev, false);
            }
            err = virtio_fs_complete_chain_locked(dev, 1, &chain, 0, false);
            if(err != HS_COMMON_VIRTIO_OK)
            {
                return err;
            }
            continue;
        }
        uint8_t hdr[16];
        memset(hdr, 0, sizeof(hdr));
        virtio_fs_encode_u32_endian(hdr, 16u + payload_len, big_endian);
        virtio_fs_encode_u32_endian(hdr + 4, code, big_endian);
        virtio_fs_encode_u64_endian(hdr + 8, 0, big_endian);
        err = hs_common_virtio_chain_write(&chain, &dev->base.mem, 0, hdr,
                sizeof(hdr), NULL);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            if(dev->backend_copy.notify_ack != NULL)
            {
                dev->backend_copy.notify_ack(dev->backend_copy.usr, dev, false);
            }
            return err;
        }
        if(payload_len != 0)
        {
            err = hs_common_virtio_chain_write(&chain, &dev->base.mem, 16,
                    payload, payload_len, NULL);
            if(err != HS_COMMON_VIRTIO_OK)
            {
                if(dev->backend_copy.notify_ack != NULL)
                {
                    dev->backend_copy.notify_ack(dev->backend_copy.usr, dev, false);
                }
                return err;
            }
        }
        if(dev->backend_copy.notify_ack != NULL)
        {
            dev->backend_copy.notify_ack(dev->backend_copy.usr, dev, true);
        }
        err = virtio_fs_complete_chain_locked(dev, 1, &chain, 16u + payload_len, true);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
    }
}
