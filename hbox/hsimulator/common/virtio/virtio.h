/***************************************************************
 * Name:      virtio.h
 * Purpose:   声明virtio公共接口聚合
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-25
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_VIRTIO_CORE_VIRTIO_H__
#define __HS_COMMON_VIRTIO_CORE_VIRTIO_H__
#include "virtio_types.h"
#include "virtio_util.h"
#include "virtio_guest_mem.h"
#include "virtio_queue.h"
#include "virtio_split.h"
#include "virtio_packed.h"
#include "virtio_device.h"
#include "virtio_backend.h"
#include "virtio_mmio.h"
#include "virtio_mmio_v1.h"
#include "virtio_mmio_v2.h"
#include "virtio_mmio_v3.h"
#include "devices/entropy/virtio_entropy.h"
#include "devices/rtc/virtio_rtc.h"
#include "devices/i2c/virtio_i2c.h"
#include "devices/spi/virtio_spi.h"
#include "devices/gpio/virtio_gpio.h"
#include "devices/can/virtio_can.h"
#include "devices/pmem/virtio_pmem.h"
#include "devices/balloon/virtio_balloon.h"
#include "devices/blk/virtio_blk.h"
#include "devices/scsi/virtio_scsi.h"
#include "devices/rpmb/virtio_rpmb.h"
#include "devices/fs/virtio_fs.h"
#include "devices/mem/virtio_mem.h"
#include "devices/net/virtio_net.h"
#include "devices/console/virtio_console.h"
#include "devices/vsock/virtio_vsock.h"
#include "devices/input/virtio_input.h"
#include "devices/gpu/virtio_gpu.h"
#include "devices/crypto/virtio_crypto.h"
#include "devices/sound/virtio_sound.h"
#include "devices/iommu/virtio_iommu.h"
#include "devices/scmi/virtio_scmi.h"
#include "devices/media/virtio_media.h"
#endif // __HS_COMMON_VIRTIO_CORE_VIRTIO_H__
