/***************************************************************
 * Name:      virtio_media_v4l2.c
 * Purpose:   实现virtio-media V4L2精确指针字段回填规则
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_media_internal.h"
#include <string.h>

static uint32_t hs_common_mv_rd32(const uint8_t *buf)
{
    return hs_common_virtio_decode_u32(buf, false);
}

static bool hs_common_mv_nonzero8(const uint8_t *buf)
{
    for(uint32_t i = 0; i < 8u; i++)
    {
        if(buf[i] != 0)
        {
            return true;
        }
    }
    return false;
}

static bool hs_common_mv_fits(uint32_t len, uint32_t off, uint32_t size)
{
    return off <= len && size <= len - off;
}

void virtio_media_ioctl_apply_pointer_rules_locked(hs_common_virtio_media_t *dev)
{
    if(dev == NULL)
    {
        return;
    }
    hs_common_virtio_media_cmd_slot_t *s = &dev->cmd;
    if(s->dir != 3u)
    {
        return;
    }
    const uint8_t *in = s->ioctl_in;
    uint8_t *out = s->ioctl_out;
    uint32_t in_len = s->ioctl_in_len;
    uint32_t out_len = s->ioctl_out_len;
    uint32_t code = s->code;
    if(code == MEDIA_VIDIOC_QUERYBUF || code == MEDIA_VIDIOC_QBUF ||
       code == MEDIA_VIDIOC_PREPARE_BUF)
    {
        if(in_len < MEDIA_V4L2_BUFFER_SIZE || out_len < MEDIA_V4L2_BUFFER_SIZE)
        {
            return;
        }
        uint32_t type = hs_common_mv_rd32(in + MEDIA_V4L2_BUFFER_OFF_TYPE);
        uint32_t memory = hs_common_mv_rd32(in + MEDIA_V4L2_BUFFER_OFF_MEMORY);
        bool multi = (type == MEDIA_V4L2_BUF_TYPE_VIDEO_CAPTURE_MPLANE ||
                      type == MEDIA_V4L2_BUF_TYPE_VIDEO_OUTPUT_MPLANE);
        if(multi)
        {
            uint32_t count = hs_common_mv_rd32(in + MEDIA_V4L2_BUFFER_OFF_LENGTH);
            const uint8_t *in_ptr = in + MEDIA_V4L2_BUFFER_OFF_M;
            if(count > 0 || hs_common_mv_nonzero8(in_ptr))
            {
                memcpy(out + MEDIA_V4L2_BUFFER_OFF_M, in_ptr, 8u);
            }
            for(uint32_t i = 0; i < count && i < VIRTIO_MEDIA_MAX_PLANES; i++)
            {
                uint32_t poff = MEDIA_V4L2_BUFFER_SIZE + i * MEDIA_V4L2_PLANE_SIZE;
                if(!hs_common_mv_fits(in_len, poff, MEDIA_V4L2_PLANE_SIZE) ||
                   !hs_common_mv_fits(out_len, poff, MEDIA_V4L2_PLANE_SIZE))
                {
                    break;
                }
                if(memory == MEDIA_V4L2_MEMORY_USERPTR)
                {
                    memcpy(out + poff + MEDIA_V4L2_PLANE_OFF_M,
                            in + poff + MEDIA_V4L2_PLANE_OFF_M, 8u);
                }
                else if(memory == MEDIA_V4L2_MEMORY_DMABUF)
                {
                    memcpy(out + poff + MEDIA_V4L2_PLANE_OFF_M,
                            in + poff + MEDIA_V4L2_PLANE_OFF_M, 4u);
                }
            }
        }
        else
        {
            if(memory == MEDIA_V4L2_MEMORY_USERPTR)
            {
                memcpy(out + MEDIA_V4L2_BUFFER_OFF_M,
                        in + MEDIA_V4L2_BUFFER_OFF_M, 8u);
            }
            else if(memory == MEDIA_V4L2_MEMORY_DMABUF)
            {
                memcpy(out + MEDIA_V4L2_BUFFER_OFF_M,
                        in + MEDIA_V4L2_BUFFER_OFF_M, 4u);
            }
        }
        return;
    }
    if(code == MEDIA_VIDIOC_G_EXT_CTRLS ||
       code == MEDIA_VIDIOC_S_EXT_CTRLS ||
       code == MEDIA_VIDIOC_TRY_EXT_CTRLS)
    {
        if(in_len < MEDIA_V4L2_EXT_CONTROLS_SIZE ||
           out_len < MEDIA_V4L2_EXT_CONTROLS_SIZE)
        {
            return;
        }
        uint32_t count = hs_common_mv_rd32(in + MEDIA_V4L2_EXT_CONTROLS_OFF_COUNT);
        const uint8_t *in_ptr = in + MEDIA_V4L2_EXT_CONTROLS_OFF_CONTROLS;
        if(count > 0 || hs_common_mv_nonzero8(in_ptr))
        {
            memcpy(out + MEDIA_V4L2_EXT_CONTROLS_OFF_CONTROLS, in_ptr, 8u);
        }
        for(uint32_t i = 0; i < count; i++)
        {
            uint32_t coff = MEDIA_V4L2_EXT_CONTROLS_SIZE +
                    i * MEDIA_V4L2_EXT_CONTROL_SIZE;
            if(!hs_common_mv_fits(in_len, coff, MEDIA_V4L2_EXT_CONTROL_SIZE) ||
               !hs_common_mv_fits(out_len, coff, MEDIA_V4L2_EXT_CONTROL_SIZE))
            {
                break;
            }
            uint32_t size = hs_common_mv_rd32(in + coff + MEDIA_V4L2_EXT_CONTROL_OFF_SIZE);
            const uint8_t *u = in + coff + MEDIA_V4L2_EXT_CONTROL_OFF_VALUE;
            if(size > 0)
            {
                memcpy(out + coff + MEDIA_V4L2_EXT_CONTROL_OFF_VALUE, u, 8u);
            }
        }
        return;
    }
    if(code == MEDIA_VIDIOC_EXPBUF)
    {
        if(hs_common_mv_fits(in_len, MEDIA_V4L2_EXPORTBUFFER_OFF_FD, 4u) &&
           hs_common_mv_fits(out_len, MEDIA_V4L2_EXPORTBUFFER_OFF_FD, 4u))
        {
            memcpy(out + MEDIA_V4L2_EXPORTBUFFER_OFF_FD,
                    in + MEDIA_V4L2_EXPORTBUFFER_OFF_FD, 4u);
        }
        return;
    }
}
