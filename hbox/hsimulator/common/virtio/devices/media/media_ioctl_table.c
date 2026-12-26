/***************************************************************
 * Name:      media_ioctl_table.c
 * Purpose:   实现virtio-media V4L2 ioctl方向/主载荷大小静态表
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_media_internal.h"
#include <string.h>

typedef struct media_ioctl_entry
{
    uint32_t code;
    uint8_t dir;
    uint16_t main_size;
} media_ioctl_entry_t;

static const media_ioctl_entry_t media_ioctl_table[] =
{
    { MEDIA_VIDIOC_ENUM_FMT, 3, 64 },
    { MEDIA_VIDIOC_G_FMT, 3, 208 },
    { MEDIA_VIDIOC_S_FMT, 3, 208 },
    { MEDIA_VIDIOC_REQBUFS, 3, 20 },
    { MEDIA_VIDIOC_QUERYBUF, 3, 88 },
    { MEDIA_VIDIOC_G_FBUF, 2, 48 },
    { MEDIA_VIDIOC_S_FBUF, 1, 48 },
    { MEDIA_VIDIOC_OVERLAY, 1, 4 },
    { MEDIA_VIDIOC_QBUF, 3, 88 },
    { MEDIA_VIDIOC_EXPBUF, 3, 64 },
    { MEDIA_VIDIOC_STREAMON, 1, 4 },
    { MEDIA_VIDIOC_STREAMOFF, 1, 4 },
    { MEDIA_VIDIOC_G_PARM, 3, 204 },
    { MEDIA_VIDIOC_S_PARM, 3, 204 },
    { MEDIA_VIDIOC_G_STD, 2, 8 },
    { MEDIA_VIDIOC_S_STD, 1, 8 },
    { MEDIA_VIDIOC_ENUMSTD, 3, 72 },
    { MEDIA_VIDIOC_ENUMINPUT, 3, 80 },
    { MEDIA_VIDIOC_G_CTRL, 3, 8 },
    { MEDIA_VIDIOC_S_CTRL, 3, 8 },
    { MEDIA_VIDIOC_G_TUNER, 3, 84 },
    { MEDIA_VIDIOC_S_TUNER, 1, 84 },
    { MEDIA_VIDIOC_G_AUDIO, 2, 52 },
    { MEDIA_VIDIOC_S_AUDIO, 1, 52 },
    { MEDIA_VIDIOC_QUERYCTRL, 3, 68 },
    { MEDIA_VIDIOC_QUERYMENU, 3, 44 },
    { MEDIA_VIDIOC_G_INPUT, 2, 4 },
    { MEDIA_VIDIOC_S_INPUT, 3, 4 },
    { MEDIA_VIDIOC_G_EDID, 3, 40 },
    { MEDIA_VIDIOC_S_EDID, 3, 40 },
    { MEDIA_VIDIOC_G_OUTPUT, 2, 4 },
    { MEDIA_VIDIOC_S_OUTPUT, 3, 4 },
    { MEDIA_VIDIOC_ENUMOUTPUT, 3, 72 },
    { MEDIA_VIDIOC_G_AUDOUT, 2, 52 },
    { MEDIA_VIDIOC_S_AUDOUT, 1, 52 },
    { MEDIA_VIDIOC_G_MODULATOR, 3, 68 },
    { MEDIA_VIDIOC_S_MODULATOR, 1, 68 },
    { MEDIA_VIDIOC_G_FREQUENCY, 3, 44 },
    { MEDIA_VIDIOC_S_FREQUENCY, 1, 44 },
    { MEDIA_VIDIOC_CROPCAP, 3, 44 },
    { MEDIA_VIDIOC_G_CROP, 3, 20 },
    { MEDIA_VIDIOC_S_CROP, 1, 20 },
    { MEDIA_VIDIOC_QUERYSTD, 2, 8 },
    { MEDIA_VIDIOC_TRY_FMT, 3, 208 },
    { MEDIA_VIDIOC_ENUMAUDIO, 3, 52 },
    { MEDIA_VIDIOC_ENUMAUDOUT, 3, 52 },
    { MEDIA_VIDIOC_G_PRIORITY, 2, 4 },
    { MEDIA_VIDIOC_S_PRIORITY, 1, 4 },
    { MEDIA_VIDIOC_G_SLICED_VBI_CAP, 3, 116 },
    { MEDIA_VIDIOC_G_EXT_CTRLS, 3, 32 },
    { MEDIA_VIDIOC_S_EXT_CTRLS, 3, 32 },
    { MEDIA_VIDIOC_TRY_EXT_CTRLS, 3, 32 },
    { MEDIA_VIDIOC_ENUM_FRAMESIZES, 3, 44 },
    { MEDIA_VIDIOC_ENUM_FRAMEINTERVALS, 3, 52 },
    { MEDIA_VIDIOC_G_ENC_INDEX, 2, 2072 },
    { MEDIA_VIDIOC_ENCODER_CMD, 3, 40 },
    { MEDIA_VIDIOC_TRY_ENCODER_CMD, 3, 40 },
    { MEDIA_VIDIOC_SUBSCRIBE_EVENT, 1, 32 },
    { MEDIA_VIDIOC_UNSUBSCRIBE_EVENT, 1, 32 },
    { MEDIA_VIDIOC_CREATE_BUFS, 3, 256 },
    { MEDIA_VIDIOC_PREPARE_BUF, 3, 88 },
    { MEDIA_VIDIOC_G_SELECTION, 3, 64 },
    { MEDIA_VIDIOC_S_SELECTION, 3, 64 },
    { MEDIA_VIDIOC_DECODER_CMD, 3, 72 },
    { MEDIA_VIDIOC_TRY_DECODER_CMD, 3, 72 },
    { MEDIA_VIDIOC_QUERY_EXT_CTRL, 3, 232 },
    { MEDIA_VIDIOC_REMOVE_BUFS, 3, 64 },
};

bool virtio_media_ioctl_lookup(uint32_t code, uint8_t *dir, uint32_t *main_size)
{
    /* 规范明确不支持/废弃的 ioctl 返回 ENOTTY */
    if(code == MEDIA_VIDIOC_QUERYCAP ||
       code == MEDIA_VIDIOC_DQBUF ||
       code == MEDIA_VIDIOC_DQEVENT ||
       code == MEDIA_VIDIOC_G_JPEGCOMP ||
       code == MEDIA_VIDIOC_S_JPEGCOMP ||
       code == MEDIA_VIDIOC_LOG_STATUS)
    {
        return false;
    }
    uint32_t count = sizeof(media_ioctl_table) / sizeof(media_ioctl_table[0]);
    for(uint32_t i = 0; i < count; i++)
    {
        if(media_ioctl_table[i].code == code)
        {
            if(dir != NULL)
            {
                *dir = media_ioctl_table[i].dir;
            }
            if(main_size != NULL)
            {
                *main_size = media_ioctl_table[i].main_size;
            }
            return true;
        }
    }
    return false;
}
