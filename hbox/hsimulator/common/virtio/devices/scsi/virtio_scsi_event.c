/***************************************************************
 * Name:      virtio_scsi_event.c
 * Purpose:   实现virtio-scsi事件注入与投递
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_scsi_internal.h"
#include <string.h>

static bool hs_common_virtio_scsi_event_allowed_locked(hs_common_virtio_scsi_t *dev,
        uint32_t event, const uint8_t lun[8], uint32_t reason)
{
    uint32_t base = event & 0x7fffffffu;
    if(base > HS_COMMON_VIRTIO_SCSI_T_PARAM_CHANGE)
    {
        return false;
    }
    if(base == HS_COMMON_VIRTIO_SCSI_T_TRANSPORT_RESET)
    {
        if(reason > HS_COMMON_VIRTIO_SCSI_TRANSPORT_RESET_REMOVED)
        {
            return false;
        }
        if((reason == HS_COMMON_VIRTIO_SCSI_TRANSPORT_RESET_RESCAN ||
            reason == HS_COMMON_VIRTIO_SCSI_TRANSPORT_RESET_REMOVED) &&
           !hs_common_virtio_device_feature_negotiated_locked(&dev->base,
                   HS_COMMON_VIRTIO_SCSI_F_HOTPLUG))
        {
            return false;
        }
    }
    else if(base == HS_COMMON_VIRTIO_SCSI_T_PARAM_CHANGE)
    {
        if(!hs_common_virtio_device_feature_negotiated_locked(&dev->base,
                HS_COMMON_VIRTIO_SCSI_F_CHANGE))
        {
            return false;
        }
        if(dev->backend_copy.lun_info == NULL)
        {
            return false;
        }
        hs_common_virtio_scsi_lun_info_t info;
        memset(&info, 0, sizeof(info));
        if(!dev->backend_copy.lun_info(dev, lun, &info) ||
           info.exists == 0 || info.inquiry_type == 5)
        {
            return false;
        }
    }
    else if(base == HS_COMMON_VIRTIO_SCSI_T_ASYNC_NOTIFY)
    {
        if(!virtio_scsi_subscription_allows_locked(dev, lun, reason))
        {
            return false;
        }
    }
    return true;
}

static bool hs_common_virtio_scsi_event_deliver_one_locked(hs_common_virtio_scsi_t *dev,
        uint32_t event, const uint8_t lun[8], uint32_t reason)
{
    hs_common_virtio_queue_t *q = hs_common_virtio_device_queue_get_locked(&dev->base, 1);
    if(q == NULL || !hs_common_virtio_queue_is_ready_locked(q))
    {
        dev->flags.events_dropped = 1;
        return false;
    }
    bool has = false;
    hs_common_virtio_error_t err = hs_common_virtio_queue_has_avail_locked(q, &has);
    if(err != HS_COMMON_VIRTIO_OK || !has)
    {
        dev->flags.events_dropped = 1;
        return false;
    }
    hs_common_virtio_chain_t chain;
    err = hs_common_virtio_queue_pop_locked(q, &chain);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        dev->flags.events_dropped = 1;
        return false;
    }
    bool legacy_native = hs_common_virtio_device_is_legacy_locked(&dev->base);
    if(chain.writable_len < 4)
    {
        (void)virtio_scsi_complete_req_chain_locked(dev, 1, &chain, 0, false);
        return false;
    }
    if(chain.writable_len < 16)
    {
        uint8_t buf[4];
        memset(buf, 0, sizeof(buf));
        hs_common_virtio_encode_u32(buf, HS_COMMON_VIRTIO_SCSI_T_NO_EVENT,
                legacy_native);
        err = hs_common_virtio_chain_write(&chain, &dev->base.mem, 0,
                buf, sizeof(buf), NULL);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return false;
        }
        (void)virtio_scsi_complete_req_chain_locked(dev, 1, &chain, 4, true);
        return false;
    }
    uint32_t event_out = event;
    if(dev->flags.events_dropped)
    {
        event_out |= HS_COMMON_VIRTIO_SCSI_T_EVENTS_MISSED;
        dev->flags.events_dropped = 0;
    }
    uint8_t buf[16];
    memset(buf, 0, sizeof(buf));
    hs_common_virtio_encode_u32(buf, event_out, legacy_native);
    if((event_out & 0x7fffffffu) != HS_COMMON_VIRTIO_SCSI_T_NO_EVENT)
    {
        if(lun != NULL)
        {
            memcpy(buf + 4, lun, 8);
        }
        hs_common_virtio_encode_u32(buf + 12, reason, legacy_native);
    }
    err = hs_common_virtio_chain_write(&chain, &dev->base.mem, 0,
            buf, sizeof(buf), NULL);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return false;
    }
    (void)virtio_scsi_complete_req_chain_locked(dev, 1, &chain, 16, true);
    return true;
}

static hs_common_virtio_error_t hs_common_virtio_scsi_event_deliver_one_checked_locked(
        hs_common_virtio_scsi_t *dev, uint32_t event, const uint8_t lun[8],
        uint32_t reason, bool *delivered)
{
    *delivered = hs_common_virtio_scsi_event_deliver_one_locked(dev, event, lun, reason);
    return HS_COMMON_VIRTIO_OK;
}

hs_common_virtio_error_t virtio_scsi_push_event_locked(hs_common_virtio_scsi_t *dev,
        uint32_t event, const uint8_t lun[8], uint32_t reason, bool *delivered)
{
    if(delivered != NULL)
    {
        *delivered = false;
    }
    if(!hs_common_virtio_scsi_event_allowed_locked(dev, event, lun, reason))
    {
        return HS_COMMON_VIRTIO_OK;
    }
    if(!hs_common_virtio_device_config_update_allowed_locked(&dev->base))
    {
        if(dev->pending_event_count >= HS_COMMON_VIRTIO_SCSI_PENDING_EVENTS)
        {
            dev->flags.events_dropped = 1;
            return HS_COMMON_VIRTIO_OK;
        }
        hs_common_virtio_scsi_event_t *e =
                &dev->pending_events[dev->pending_event_count++];
        e->event = event;
        memset(e->lun, 0, sizeof(e->lun));
        if(lun != NULL)
        {
            memcpy(e->lun, lun, 8);
        }
        e->reason = reason;
        if(delivered != NULL)
        {
            *delivered = true;
        }
        return HS_COMMON_VIRTIO_OK;
    }
    bool d = false;
    hs_common_virtio_error_t err = hs_common_virtio_scsi_event_deliver_one_checked_locked(
            dev, event, lun, reason, &d);
    if(delivered != NULL)
    {
        *delivered = d;
    }
    return err;
}

bool hs_common_virtio_scsi_event_inject_locked(hs_common_virtio_scsi_t *dev,
        uint32_t event, const uint8_t lun[8], uint32_t reason)
{
    if(dev == NULL)
    {
        return false;
    }
    bool delivered = false;
    (void)virtio_scsi_push_event_locked(dev, event, lun, reason, &delivered);
    return delivered;
}

bool hs_common_virtio_scsi_event_inject(hs_common_virtio_scsi_t *dev,
        uint32_t event, const uint8_t lun[8], uint32_t reason)
{
    if(dev == NULL)
    {
        return false;
    }
    hs_common_virtio_device_lock(&dev->base);
    bool delivered = hs_common_virtio_scsi_event_inject_locked(dev, event, lun, reason);
    hs_common_virtio_device_unlock_and_flush(&dev->base);
    return delivered;
}

hs_common_virtio_error_t virtio_scsi_event_deliver_pending_locked(
        hs_common_virtio_scsi_t *dev)
{
    if(dev == NULL || !hs_common_virtio_device_config_update_allowed_locked(&dev->base))
    {
        return HS_COMMON_VIRTIO_OK;
    }
    hs_common_virtio_queue_t *q = hs_common_virtio_device_queue_get_locked(&dev->base, 1);
    if(q == NULL || !hs_common_virtio_queue_is_ready_locked(q))
    {
        return HS_COMMON_VIRTIO_OK;
    }
    while(dev->pending_event_count > 0)
    {
        bool has = false;
        hs_common_virtio_error_t err = hs_common_virtio_queue_has_avail_locked(q, &has);
        if(err != HS_COMMON_VIRTIO_OK || !has)
        {
            break;
        }
        hs_common_virtio_scsi_event_t e = dev->pending_events[0];
        memmove(&dev->pending_events[0], &dev->pending_events[1],
                sizeof(dev->pending_events[0]) * (dev->pending_event_count - 1u));
        dev->pending_event_count--;
        memset(&dev->pending_events[dev->pending_event_count], 0,
                sizeof(dev->pending_events[0]));
        bool delivered = false;
        (void)hs_common_virtio_scsi_event_deliver_one_checked_locked(dev, e.event, e.lun,
                e.reason, &delivered);
    }
    return HS_COMMON_VIRTIO_OK;
}

hs_common_virtio_error_t virtio_scsi_event_deliver_missed_locked(
        hs_common_virtio_scsi_t *dev)
{
    if(dev == NULL || !dev->flags.events_dropped ||
       !hs_common_virtio_device_config_update_allowed_locked(&dev->base))
    {
        return HS_COMMON_VIRTIO_OK;
    }
    hs_common_virtio_queue_t *q = hs_common_virtio_device_queue_get_locked(&dev->base, 1);
    if(q == NULL || !hs_common_virtio_queue_is_ready_locked(q))
    {
        return HS_COMMON_VIRTIO_OK;
    }
    bool has = false;
    if(hs_common_virtio_queue_has_avail_locked(q, &has) != HS_COMMON_VIRTIO_OK || !has)
    {
        return HS_COMMON_VIRTIO_OK;
    }
    uint8_t zero_lun[8];
    memset(zero_lun, 0, sizeof(zero_lun));
    bool delivered = false;
    (void)hs_common_virtio_scsi_event_deliver_one_checked_locked(dev,
            HS_COMMON_VIRTIO_SCSI_T_NO_EVENT, zero_lun, 0, &delivered);
    return HS_COMMON_VIRTIO_OK;
}

void hs_common_virtio_scsi_event_init(hs_common_virtio_scsi_event_t *event)
{
    if(event != NULL)
    {
        memset(event, 0, sizeof(*event));
    }
}

void hs_common_virtio_scsi_event_set(hs_common_virtio_scsi_event_t *event,
        uint32_t type, const uint8_t lun[8], uint32_t reason)
{
    if(event == NULL)
    {
        return;
    }
    event->event = type;
    if(lun != NULL) memcpy(event->lun, lun, 8u);
    else memset(event->lun, 0, sizeof(event->lun));
    event->reason = reason;
}

void hs_common_virtio_scsi_event_get(const hs_common_virtio_scsi_event_t *event,
        uint32_t *type, uint8_t lun[8], uint32_t *reason)
{
    if(type != NULL) *type = event != NULL ? event->event : 0u;
    if(lun != NULL)
    {
        if(event != NULL) memcpy(lun, event->lun, 8u);
        else memset(lun, 0, 8u);
    }
    if(reason != NULL) *reason = event != NULL ? event->reason : 0u;
}

void hs_common_virtio_scsi_subscription_init(
        hs_common_virtio_scsi_subscription_t *subscription)
{
    if(subscription != NULL)
    {
        memset(subscription, 0, sizeof(*subscription));
    }
}

void hs_common_virtio_scsi_subscription_set(
        hs_common_virtio_scsi_subscription_t *subscription,
        const uint8_t lun[8], uint32_t mask, uint32_t valid)
{
    if(subscription == NULL)
    {
        return;
    }
    if(lun != NULL) memcpy(subscription->lun, lun, 8u);
    else memset(subscription->lun, 0, sizeof(subscription->lun));
    subscription->mask = mask;
    subscription->valid = valid;
}

void hs_common_virtio_scsi_subscription_get(
        const hs_common_virtio_scsi_subscription_t *subscription,
        uint8_t lun[8], uint32_t *mask, uint32_t *valid)
{
    if(lun != NULL)
    {
        if(subscription != NULL) memcpy(lun, subscription->lun, 8u);
        else memset(lun, 0, 8u);
    }
    if(mask != NULL) *mask = subscription != NULL ? subscription->mask : 0u;
    if(valid != NULL) *valid = subscription != NULL ? subscription->valid : 0u;
}
