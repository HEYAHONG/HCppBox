/***************************************************************
 * Name:      virtio_crypto_session.c
 * Purpose:   实现virtio-crypto会话表管理
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_crypto_internal.h"
#include <string.h>

hs_common_virtio_crypto_session_t *virtio_crypto_session_find_active_locked(
        hs_common_virtio_crypto_t *dev, uint64_t session_id)
{
    if(dev == NULL || session_id == 0)
    {
        return NULL;
    }
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_CRYPTO_MAX_SESSIONS; i++)
    {
        hs_common_virtio_crypto_session_t *s = &dev->sessions[i];
        if(s->state == 2u && s->session_id == session_id)
        {
            return s;
        }
    }
    return NULL;
}

hs_common_virtio_crypto_session_t *virtio_crypto_session_find_index_locked(
        hs_common_virtio_crypto_t *dev, uint32_t index)
{
    if(dev == NULL || index >= HS_COMMON_VIRTIO_CRYPTO_MAX_SESSIONS)
    {
        return NULL;
    }
    return &dev->sessions[index];
}

int virtio_crypto_session_alloc_locked(hs_common_virtio_crypto_t *dev)
{
    if(dev == NULL)
    {
        return -1;
    }
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_CRYPTO_MAX_SESSIONS; i++)
    {
        if(dev->sessions[i].state == 0)
        {
            return (int)i;
        }
    }
    return -1;
}

uint64_t virtio_crypto_session_alloc_id_locked(hs_common_virtio_crypto_t *dev)
{
    if(dev == NULL)
    {
        return 0;
    }
    for(uint32_t guard = 0; guard < HS_COMMON_VIRTIO_CRYPTO_MAX_SESSIONS + 2u; guard++)
    {
        dev->next_session_id++;
        if(dev->next_session_id == 0)
        {
            dev->next_session_id = 1;
        }
        uint64_t id = dev->next_session_id;
        bool used = false;
        for(uint32_t i = 0; i < HS_COMMON_VIRTIO_CRYPTO_MAX_SESSIONS; i++)
        {
            if(dev->sessions[i].state != 0 &&
               dev->sessions[i].session_id == id)
            {
                used = true;
                break;
            }
        }
        if(!used)
        {
            return id;
        }
    }
    return dev->next_session_id;
}

void virtio_crypto_session_release_locked(hs_common_virtio_crypto_t *dev,
        uint32_t index)
{
    if(dev == NULL || index >= HS_COMMON_VIRTIO_CRYPTO_MAX_SESSIONS)
    {
        return;
    }
    memset(&dev->sessions[index], 0, sizeof(dev->sessions[index]));
}

void virtio_crypto_sessions_clear_locked(hs_common_virtio_crypto_t *dev)
{
    if(dev == NULL)
    {
        return;
    }
    memset(dev->sessions, 0, sizeof(dev->sessions));
}
