/***************************************************************
 * Name:      pci_ac97_internal.h
 * Purpose:   声明AC97内部接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-28
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_PCI_DEVICE_AC97_INTERNAL_H__
#define __HS_COMMON_PCI_DEVICE_AC97_INTERNAL_H__
#include "pci_ac97.h"

/**
 * \brief 复位AC97实例
 * \param dev 设备实例指针，可为空
 */
void hs_common_pci_ac97_reset_mixer_locked(hs_common_pci_ac97_t *dev);
/**
 * \brief 复位AC97实例
 * \param dev 设备实例指针，可为空
 * \param channel 通道号
 */
void hs_common_pci_ac97_channel_reset_locked(hs_common_pci_ac97_t *dev, uint8_t channel);
/**
 * \brief 更新AC97状态
 * \param dev 设备实例指针，可为空
 */
void hs_common_pci_ac97_update_irq_locked(hs_common_pci_ac97_t *dev);
/**
 * \brief 执行AC97公开接口操作
 * \param dev 设备实例指针，可为空
 * \param channel 通道号
 * \param budget budget 参数
 */
void hs_common_pci_ac97_process_channel_locked(hs_common_pci_ac97_t *dev,
        uint8_t channel, uint32_t budget);

#endif // __HS_COMMON_PCI_DEVICE_AC97_INTERNAL_H__
