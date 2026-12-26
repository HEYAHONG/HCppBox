/***************************************************************
 * Name:      virtio_balloon_internal.h
 * Purpose:   声明virtio-balloon内部辅助
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-25
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_VIRTIO_DEVICE_BALLOON_INTERNAL_H__
#define __HS_COMMON_VIRTIO_DEVICE_BALLOON_INTERNAL_H__
#include "virtio_balloon.h"

/* 聚合编译时跨文件共享的队列处理入口 */
hs_common_virtio_error_t hs_common_virtio_balloon_process_queues_locked(
        hs_common_virtio_balloon_t *dev, bool active);

/* 仅用于 hs_common.c 聚合编译时共享设备内部页阶段常量 */
#define VIRTIO_BALLOON_PAGE_PHASE_IDLE 0u
#define VIRTIO_BALLOON_PAGE_PHASE_SYNC 1u
#define VIRTIO_BALLOON_PAGE_PHASE_WAIT 2u

#endif // __HS_COMMON_VIRTIO_DEVICE_BALLOON_INTERNAL_H__
