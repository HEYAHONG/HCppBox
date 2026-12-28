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

void hs_common_pci_ac97_reset_mixer_locked(hs_common_pci_ac97_t *dev);
void hs_common_pci_ac97_channel_reset_locked(hs_common_pci_ac97_t *dev, uint8_t channel);
void hs_common_pci_ac97_update_irq_locked(hs_common_pci_ac97_t *dev);
void hs_common_pci_ac97_process_channel_locked(hs_common_pci_ac97_t *dev,
        uint8_t channel, uint32_t budget);

#endif // __HS_COMMON_PCI_DEVICE_AC97_INTERNAL_H__
