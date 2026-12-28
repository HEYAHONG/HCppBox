/***************************************************************
 * Name:      pci_ac97.c
 * Purpose:   实现AC97 PCI音频控制器寄存器与生命周期
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-28
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "pci_ac97.h"
#include "pci_ac97_internal.h"
#include "../../pci_msi.h"
#include "../../pci_regs.h"
#include "../../pci_util.h"
#include "../../pci_internal.h"
#include <string.h>

void hs_common_pci_ac97_reset_mixer_locked(hs_common_pci_ac97_t *dev)
{
    if(dev == NULL)
    {
        return;
    }
    memset(dev->mixer, 0, sizeof(dev->mixer));
    dev->mixer[HS_COMMON_PCI_AC97_MIX_MASTER_VOLUME / 2u] = 0x8000u;
    dev->mixer[HS_COMMON_PCI_AC97_MIX_PCM_OUT_VOLUME / 2u] = 0x8808u;
    dev->mixer[HS_COMMON_PCI_AC97_MIX_RECORD_GAIN / 2u] = 0x8808u;
    dev->mixer[HS_COMMON_PCI_AC97_MIX_POWERDOWN / 2u] = 0x000fu;
    dev->mixer[HS_COMMON_PCI_AC97_MIX_EXT_AUDIO_ID / 2u] =
        HS_COMMON_PCI_AC97_MIX_EXT_AUDIO_ID_DEFAULT;
    dev->mixer[HS_COMMON_PCI_AC97_MIX_EXT_AUDIO_CTRL / 2u] =
        HS_COMMON_PCI_AC97_MIX_EXT_AUDIO_CTRL_DEFAULT;
    dev->mixer[HS_COMMON_PCI_AC97_MIX_PCM_FRONT_DAC_RATE / 2u] =
        HS_COMMON_PCI_AC97_MIX_RATE_DEFAULT;
    dev->mixer[HS_COMMON_PCI_AC97_MIX_PCM_LR_ADC_RATE / 2u] =
        HS_COMMON_PCI_AC97_MIX_RATE_DEFAULT;
    dev->mixer[HS_COMMON_PCI_AC97_MIX_MIC_ADC_RATE / 2u] =
        HS_COMMON_PCI_AC97_MIX_RATE_DEFAULT;
    dev->mixer[HS_COMMON_PCI_AC97_MIX_VENDOR_ID1 / 2u] =
        HS_COMMON_PCI_AC97_MIX_VENDOR_ID1_DEFAULT;
    dev->mixer[HS_COMMON_PCI_AC97_MIX_VENDOR_ID2 / 2u] =
        HS_COMMON_PCI_AC97_MIX_VENDOR_ID2_DEFAULT;
}

void hs_common_pci_ac97_channel_reset_locked(hs_common_pci_ac97_t *dev, uint8_t channel)
{
    if(dev == NULL || channel >= HS_COMMON_PCI_AC97_CH_MAX)
    {
        return;
    }
    hs_common_pci_ac97_channel_t *ch = &dev->ch[channel];
    ch->bdbar = 0;
    ch->civ = 0;
    ch->lvi = 0;
    ch->sr = HS_COMMON_PCI_AC97_SR_DCH;
    ch->picb = 0;
    ch->piv = 0;
    ch->cr &= (HS_COMMON_PCI_AC97_CR_IOCE | HS_COMMON_PCI_AC97_CR_FEIE |
               HS_COMMON_PCI_AC97_CR_LVBIE);
}

void hs_common_pci_ac97_update_irq_locked(hs_common_pci_ac97_t *dev)
{
    if(dev == NULL)
    {
        return;
    }
    uint32_t sta = dev->glob_sta &
                   ~(HS_COMMON_PCI_AC97_GS_PIINT | HS_COMMON_PCI_AC97_GS_POINT |
                     HS_COMMON_PCI_AC97_GS_MINT);
    bool level = false;
    for(uint8_t i = 0; i < HS_COMMON_PCI_AC97_CH_MAX; i++)
    {
        const hs_common_pci_ac97_channel_t *ch = &dev->ch[i];
        bool pending = ((ch->sr & HS_COMMON_PCI_AC97_SR_FIFOE) &&
                        (ch->cr & HS_COMMON_PCI_AC97_CR_FEIE)) ||
                       ((ch->sr & HS_COMMON_PCI_AC97_SR_BCIS) &&
                        (ch->cr & HS_COMMON_PCI_AC97_CR_IOCE)) ||
                       ((ch->sr & HS_COMMON_PCI_AC97_SR_LVBCI) &&
                        (ch->cr & HS_COMMON_PCI_AC97_CR_LVBIE));
        if(pending)
        {
            uint32_t mask = (i == HS_COMMON_PCI_AC97_CH_PI) ?
                            HS_COMMON_PCI_AC97_GS_PIINT :
                            (i == HS_COMMON_PCI_AC97_CH_PO) ?
                            HS_COMMON_PCI_AC97_GS_POINT :
                            HS_COMMON_PCI_AC97_GS_MINT;
            sta |= mask;
            level = true;
        }
    }
    dev->glob_sta = sta;
    if(level != (dev->flags.irq_level != 0))
    {
        dev->flags.irq_level = level ? 1u : 0u;
        (void)hs_common_pci_irq_set_locked(&dev->ep.dev, 0, level);
    }
}

static uint16_t hs_common_pci_ac97_mixer_read_locked(hs_common_pci_ac97_t *dev,
        uint32_t offset)
{
    if(dev == NULL || offset >= 0x80u || (offset & 1u) != 0)
    {
        return 0;
    }
    dev->cas = 0;
    return dev->mixer[offset / 2u];
}

static void hs_common_pci_ac97_mixer_write_locked(hs_common_pci_ac97_t *dev,
        uint32_t offset, uint16_t value)
{
    if(dev == NULL || offset >= 0x80u || (offset & 1u) != 0)
    {
        return;
    }
    dev->cas = 0;
    if(offset == HS_COMMON_PCI_AC97_MIX_RESET)
    {
        hs_common_pci_ac97_reset_mixer_locked(dev);
        return;
    }
    if(offset == HS_COMMON_PCI_AC97_MIX_EXT_AUDIO_ID ||
       offset == HS_COMMON_PCI_AC97_MIX_VENDOR_ID1 ||
       offset == HS_COMMON_PCI_AC97_MIX_VENDOR_ID2 ||
       offset == 0x04u || offset == 0x06u || offset == 0x08u ||
       offset == 0x0au || offset == 0x0cu || offset == 0x0eu ||
       offset == 0x10u || offset == 0x12u || offset == 0x14u ||
       offset == 0x16u || offset == 0x1eu || offset == 0x20u ||
       offset == 0x22u)
    {
        return;
    }
    if(offset == HS_COMMON_PCI_AC97_MIX_EXT_AUDIO_CTRL)
    {
        value &= (HS_COMMON_PCI_AC97_EACS_VRA | HS_COMMON_PCI_AC97_EACS_VRM);
        if((value & HS_COMMON_PCI_AC97_EACS_VRA) == 0)
        {
            dev->mixer[HS_COMMON_PCI_AC97_MIX_PCM_FRONT_DAC_RATE / 2u] =
                HS_COMMON_PCI_AC97_MIX_RATE_DEFAULT;
            dev->mixer[HS_COMMON_PCI_AC97_MIX_PCM_LR_ADC_RATE / 2u] =
                HS_COMMON_PCI_AC97_MIX_RATE_DEFAULT;
        }
        if((value & HS_COMMON_PCI_AC97_EACS_VRM) == 0)
        {
            dev->mixer[HS_COMMON_PCI_AC97_MIX_MIC_ADC_RATE / 2u] =
                HS_COMMON_PCI_AC97_MIX_RATE_DEFAULT;
        }
        dev->mixer[offset / 2u] = value;
        return;
    }
    if(offset == HS_COMMON_PCI_AC97_MIX_PCM_FRONT_DAC_RATE ||
       offset == HS_COMMON_PCI_AC97_MIX_PCM_LR_ADC_RATE)
    {
        if((dev->mixer[HS_COMMON_PCI_AC97_MIX_EXT_AUDIO_CTRL / 2u] &
            HS_COMMON_PCI_AC97_EACS_VRA) != 0)
        {
            dev->mixer[offset / 2u] = value;
        }
        return;
    }
    if(offset == HS_COMMON_PCI_AC97_MIX_MIC_ADC_RATE)
    {
        if((dev->mixer[HS_COMMON_PCI_AC97_MIX_EXT_AUDIO_CTRL / 2u] &
            HS_COMMON_PCI_AC97_EACS_VRM) != 0)
        {
            dev->mixer[offset / 2u] = value;
        }
        return;
    }
    if(offset == HS_COMMON_PCI_AC97_MIX_MASTER_VOLUME)
    {
        value &= 0xbf3fu;
    }
    else if(offset == HS_COMMON_PCI_AC97_MIX_PCM_OUT_VOLUME)
    {
        value &= 0x9f1fu;
    }
    else if(offset == HS_COMMON_PCI_AC97_MIX_RECORD_GAIN)
    {
        value &= 0x8f0fu;
    }
    else if(offset == HS_COMMON_PCI_AC97_MIX_RECORD_SELECT)
    {
        value = (uint16_t)((value & 0x0007u) | ((value >> 8) & 0x0007u) << 8);
    }
    else if(offset == HS_COMMON_PCI_AC97_MIX_POWERDOWN)
    {
        value = (uint16_t)((value & (uint16_t)(~0x800fu)) |
                (dev->mixer[offset / 2u] & 0x000fu));
    }
    dev->mixer[offset / 2u] = value;
}

static int32_t hs_common_pci_ac97_nabm_channel(uint32_t offset)
{
    if(offset < 0x2cu)
    {
        return (int32_t)(offset / 0x10u);
    }
    return -1;
}

static uint8_t hs_common_pci_ac97_nabm_read_byte_locked(hs_common_pci_ac97_t *dev,
        uint32_t offset)
{
    if(dev == NULL || offset >= HS_COMMON_PCI_AC97_BAR1_SIZE)
    {
        return 0;
    }
    int32_t ci = hs_common_pci_ac97_nabm_channel(offset);
    if(ci >= 0 && ci < (int32_t)HS_COMMON_PCI_AC97_CH_MAX)
    {
        const hs_common_pci_ac97_channel_t *ch = &dev->ch[ci];
        uint32_t r = offset & 0x0fu;
        switch(r)
        {
        case HS_COMMON_PCI_AC97_BM_BDBAR:
        case HS_COMMON_PCI_AC97_BM_BDBAR + 1u:
        case HS_COMMON_PCI_AC97_BM_BDBAR + 2u:
        case HS_COMMON_PCI_AC97_BM_BDBAR + 3u:
            return (uint8_t)((ch->bdbar >> (r * 8u)) & 0xffu);
        case HS_COMMON_PCI_AC97_BM_CIV:
            return ch->civ;
        case HS_COMMON_PCI_AC97_BM_LVI:
            return ch->lvi;
        case HS_COMMON_PCI_AC97_BM_SR:
            return (uint8_t)(ch->sr & 0xffu);
        case HS_COMMON_PCI_AC97_BM_SR + 1u:
            return (uint8_t)((ch->sr >> 8) & 0xffu);
        case HS_COMMON_PCI_AC97_BM_PICB:
            return (uint8_t)(ch->picb & 0xffu);
        case HS_COMMON_PCI_AC97_BM_PICB + 1u:
            return (uint8_t)((ch->picb >> 8) & 0xffu);
        case HS_COMMON_PCI_AC97_BM_PIV:
            return ch->piv;
        case HS_COMMON_PCI_AC97_BM_CR:
            return ch->cr;
        default:
            return 0;
        }
    }
    if(offset >= HS_COMMON_PCI_AC97_BM_GLOB_CNT &&
       offset < HS_COMMON_PCI_AC97_BM_GLOB_CNT + 4u)
    {
        uint32_t shift = (offset - HS_COMMON_PCI_AC97_BM_GLOB_CNT) * 8u;
        return (uint8_t)((dev->glob_cnt >> shift) & 0xffu);
    }
    if(offset >= HS_COMMON_PCI_AC97_BM_GLOB_STA &&
       offset < HS_COMMON_PCI_AC97_BM_GLOB_STA + 4u)
    {
        uint32_t value = (dev->glob_sta | HS_COMMON_PCI_AC97_GS_S0CR) &
                         HS_COMMON_PCI_AC97_GS_VALID_MASK;
        uint32_t shift = (offset - HS_COMMON_PCI_AC97_BM_GLOB_STA) * 8u;
        return (uint8_t)((value >> shift) & 0xffu);
    }
    if(offset == HS_COMMON_PCI_AC97_BM_CAS)
    {
        return (uint8_t)(dev->cas & 0xffu);
    }
    if(offset > HS_COMMON_PCI_AC97_BM_CAS &&
       offset < HS_COMMON_PCI_AC97_BM_CAS + 4u)
    {
        return 0;
    }
    return 0;
}

static void hs_common_pci_ac97_nabm_write_byte_locked(hs_common_pci_ac97_t *dev,
        uint32_t offset, uint8_t value)
{
    if(dev == NULL || offset >= HS_COMMON_PCI_AC97_BAR1_SIZE)
    {
        return;
    }
    int32_t ci = hs_common_pci_ac97_nabm_channel(offset);
    if(ci >= 0 && ci < (int32_t)HS_COMMON_PCI_AC97_CH_MAX)
    {
        hs_common_pci_ac97_channel_t *ch = &dev->ch[ci];
        uint32_t r = offset & 0x0fu;
        if(r <= 3u)
        {
            uint32_t shift = r * 8u;
            ch->bdbar = (ch->bdbar & ~(0xffu << shift)) |
                        (((uint32_t)value) << shift);
            ch->bdbar &= ~3u;
        }
        else if(r == HS_COMMON_PCI_AC97_BM_LVI)
        {
            ch->lvi = (uint8_t)(value & 0x1fu);
        }
        else if(r == HS_COMMON_PCI_AC97_BM_SR)
        {
            ch->sr &= (uint16_t)(~(value & HS_COMMON_PCI_AC97_SR_WCLEAR_MASK));
            hs_common_pci_ac97_update_irq_locked(dev);
        }
        else if(r == HS_COMMON_PCI_AC97_BM_CR)
        {
            uint8_t cr = (uint8_t)(value & HS_COMMON_PCI_AC97_CR_VALID_MASK);
            if((cr & HS_COMMON_PCI_AC97_CR_RR) != 0)
            {
                hs_common_pci_ac97_channel_reset_locked(dev, (uint8_t)ci);
            }
            else
            {
                ch->cr = cr;
                if((cr & HS_COMMON_PCI_AC97_CR_RPBM) == 0)
                {
                    ch->sr |= HS_COMMON_PCI_AC97_SR_DCH;
                }
                else
                {
                    ch->sr &= (uint16_t)(~(HS_COMMON_PCI_AC97_SR_DCH |
                                           HS_COMMON_PCI_AC97_SR_CELV));
                }
            }
            hs_common_pci_ac97_update_irq_locked(dev);
        }
        return;
    }
    if(offset >= HS_COMMON_PCI_AC97_BM_GLOB_CNT &&
       offset < HS_COMMON_PCI_AC97_BM_GLOB_CNT + 4u)
    {
        uint32_t shift = (offset - HS_COMMON_PCI_AC97_BM_GLOB_CNT) * 8u;
        uint32_t mask = 0xffu << shift;
        dev->glob_cnt = (dev->glob_cnt & ~mask) |
                        (((uint32_t)value) << shift);
        dev->glob_cnt &= HS_COMMON_PCI_AC97_GC_VALID_MASK;
        return;
    }
    if(offset >= HS_COMMON_PCI_AC97_BM_GLOB_STA &&
       offset < HS_COMMON_PCI_AC97_BM_GLOB_STA + 4u)
    {
        uint32_t shift = (offset - HS_COMMON_PCI_AC97_BM_GLOB_STA) * 8u;
        uint32_t wr = ((uint32_t)value) << shift;
        uint32_t byte_mask = 0xffu << shift;
        uint32_t rw_byte_mask = HS_COMMON_PCI_AC97_GS_RW_MASK & byte_mask;
        dev->glob_sta &= ~(wr & HS_COMMON_PCI_AC97_GS_WCLEAR_MASK);
        dev->glob_sta = (dev->glob_sta & ~rw_byte_mask) |
                        (wr & rw_byte_mask);
        dev->glob_sta &= HS_COMMON_PCI_AC97_GS_VALID_MASK;
        hs_common_pci_ac97_update_irq_locked(dev);
        return;
    }
    if(offset >= HS_COMMON_PCI_AC97_BM_CAS &&
       offset < HS_COMMON_PCI_AC97_BM_CAS + 4u)
    {
        return;
    }
}

static hs_common_pci_error_t hs_common_pci_ac97_ops_init(hs_common_pci_device_t *dev)
{
    if(dev == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    hs_common_pci_error_t err = hs_common_pci_bar_add(dev, 0,
            HS_COMMON_PCI_AC97_BAR0_SIZE, 0);
    if(err != HS_COMMON_PCI_OK)
    {
        return err;
    }
    return hs_common_pci_bar_add(dev, 1, HS_COMMON_PCI_AC97_BAR1_SIZE, 0);
}

static bool hs_common_pci_ac97_ops_bar_access_valid(hs_common_pci_device_t *dev,
        uint8_t bar, uint64_t offset, uint8_t width)
{
    (void)dev;
    if(bar == 0)
    {
        return offset < 0x80u && (offset & 1u) == 0 && width == 2u;
    }
    if(bar == 1)
    {
        if(offset >= HS_COMMON_PCI_AC97_BAR1_SIZE ||
           (uint64_t)width > (uint64_t)HS_COMMON_PCI_AC97_BAR1_SIZE - offset)
        {
            return false;
        }
        return width == 1u || width == 2u || width == 4u;
    }
    return false;
}

static uint64_t hs_common_pci_ac97_ops_bar_read(hs_common_pci_device_t *dev,
        uint8_t bar, uint64_t offset, uint8_t width)
{
    if(dev == NULL || dev->usr == NULL)
    {
        return 0;
    }
    hs_common_pci_ac97_t *ac97 = (hs_common_pci_ac97_t *)dev->usr;
    if(bar == 0)
    {
        return hs_common_pci_ac97_mixer_read_locked(ac97, (uint32_t)offset);
    }
    if(bar == 1)
    {
        uint64_t value = 0;
        for(uint8_t i = 0; i < width; i++)
        {
            value |= ((uint64_t)hs_common_pci_ac97_nabm_read_byte_locked(ac97,
                    (uint32_t)offset + i)) << (i * 8u);
        }
        if(offset <= HS_COMMON_PCI_AC97_BM_CAS &&
           offset + width > HS_COMMON_PCI_AC97_BM_CAS)
        {
            ac97->cas = 1;
        }
        return value;
    }
    return 0;
}

static void hs_common_pci_ac97_ops_bar_write(hs_common_pci_device_t *dev,
        uint8_t bar, uint64_t offset, uint8_t width, uint64_t data)
{
    if(dev == NULL || dev->usr == NULL)
    {
        return;
    }
    hs_common_pci_ac97_t *ac97 = (hs_common_pci_ac97_t *)dev->usr;
    if(bar == 0)
    {
        hs_common_pci_ac97_mixer_write_locked(ac97, (uint32_t)offset, (uint16_t)data);
    }
    else if(bar == 1)
    {
        for(uint8_t i = 0; i < width; i++)
        {
            hs_common_pci_ac97_nabm_write_byte_locked(ac97, (uint32_t)offset + i,
                    (uint8_t)((data >> (i * 8u)) & 0xffu));
        }
        hs_common_pci_ac97_update_irq_locked(ac97);
    }
}

static hs_common_pci_error_t hs_common_pci_ac97_ops_reset(hs_common_pci_device_t *dev,
        bool fundamental)
{
    (void)fundamental;
    if(dev == NULL || dev->usr == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    hs_common_pci_ac97_t *ac97 = (hs_common_pci_ac97_t *)dev->usr;
    hs_common_pci_ac97_reset_mixer_locked(ac97);
    for(uint8_t i = 0; i < HS_COMMON_PCI_AC97_CH_MAX; i++)
    {
        ac97->ch[i].cr = 0;
        hs_common_pci_ac97_channel_reset_locked(ac97, i);
    }
    ac97->glob_cnt = 0;
    ac97->glob_sta = 0;
    ac97->cas = 0;
    hs_common_pci_ac97_update_irq_locked(ac97);
    return HS_COMMON_PCI_OK;
}

static hs_common_pci_error_t hs_common_pci_ac97_ops_loop(hs_common_pci_device_t *dev)
{
    if(dev == NULL || dev->usr == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    hs_common_pci_ac97_t *ac97 = (hs_common_pci_ac97_t *)dev->usr;
    uint32_t budget = ac97->max_bdl_per_loop;
    if(budget == 0)
    {
        budget = HS_COMMON_PCI_AC97_MAX_BDL_PER_LOOP;
    }
    for(uint8_t i = 0; i < HS_COMMON_PCI_AC97_CH_MAX; i++)
    {
        hs_common_pci_ac97_process_channel_locked(ac97, i, budget);
    }
    hs_common_pci_ac97_update_irq_locked(ac97);
    return HS_COMMON_PCI_OK;
}

static const hs_common_pci_device_ops_t hs_common_pci_ac97_ops =
{
    hs_common_pci_ac97_ops_init,
    NULL,
    NULL,
    NULL,
    hs_common_pci_ac97_ops_bar_read,
    hs_common_pci_ac97_ops_bar_write,
    hs_common_pci_ac97_ops_bar_access_valid,
    hs_common_pci_ac97_ops_reset,
    hs_common_pci_ac97_ops_loop,
    NULL
};

size_t hs_common_pci_ac97_get_size(void)
{
    return sizeof(hs_common_pci_ac97_t);
}

hs_common_pci_error_t hs_common_pci_ac97_init(hs_common_pci_ac97_t *dev,
        const hs_common_pci_ac97_config_t *cfg)
{
    if(dev == NULL || cfg == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    memset(dev, 0, sizeof(*dev));
    if(cfg->backend != NULL)
    {
        dev->backend = *cfg->backend;
    }
    dev->max_bdl_per_loop = (cfg->max_bdl_per_loop == 0) ?
                            HS_COMMON_PCI_AC97_MAX_BDL_PER_LOOP : cfg->max_bdl_per_loop;
    dev->flags.msi_enable = cfg->msi_enable ? 1u : 0u;
    hs_common_pci_ac97_reset_mixer_locked(dev);
    for(uint8_t i = 0; i < HS_COMMON_PCI_AC97_CH_MAX; i++)
    {
        hs_common_pci_ac97_channel_reset_locked(dev, i);
    }
    hs_common_pci_endpoint_config_t epcfg;
    memset(&epcfg, 0, sizeof(epcfg));
    epcfg.ops = &hs_common_pci_ac97_ops;
    epcfg.usr = dev;
    epcfg.mem = cfg->mem;
    epcfg.lock = cfg->lock;
    epcfg.msi_send = cfg->msi_send;
    epcfg.msi_usr = cfg->msi_usr;
    epcfg.intx = cfg->intx;
    epcfg.intx_usr = cfg->intx_usr;
    epcfg.config_size = HS_COMMON_PCI_CFG_SPACE_SIZE;
    epcfg.vendor_id = (cfg->vendor_id == 0) ? HS_COMMON_PCI_AC97_VENDOR_ID : cfg->vendor_id;
    epcfg.device_id = (cfg->device_id == 0) ? HS_COMMON_PCI_AC97_DEVICE_ID : cfg->device_id;
    epcfg.subsystem_vendor_id = cfg->subsystem_vendor_id;
    epcfg.subsystem_id = cfg->subsystem_id;
    epcfg.revision = (cfg->revision == 0) ? HS_COMMON_PCI_AC97_REVISION : cfg->revision;
    epcfg.prog_if = 0;
    epcfg.subclass = 0x01;
    epcfg.class_code = 0x04;
    epcfg.interrupt_pin = HS_COMMON_PCI_INTERRUPT_PIN_INTA;
    epcfg.pcie = 0;
    epcfg.pcie_cfg = NULL;
    hs_common_pci_error_t err = hs_common_pci_endpoint_init(&dev->ep, &epcfg);
    if(err != HS_COMMON_PCI_OK)
    {
        memset(dev, 0, sizeof(*dev));
        return err;
    }
    if(cfg->msi_enable)
    {
        hs_common_pci_msi_config_t mcfg;
        memset(&mcfg, 0, sizeof(mcfg));
        mcfg.vector_count = 1;
        mcfg.maskable = 1;
        err = hs_common_pci_msi_init(&dev->ep.dev, &mcfg, NULL);
        if(err != HS_COMMON_PCI_OK)
        {
            hs_common_pci_endpoint_deinit(&dev->ep);
            memset(dev, 0, sizeof(*dev));
            return err;
        }
    }
    dev->flags.initialized = 1;
    return HS_COMMON_PCI_OK;
}

void hs_common_pci_ac97_deinit(hs_common_pci_ac97_t *dev)
{
    if(dev == NULL)
    {
        return;
    }
    if(dev->flags.initialized)
    {
        hs_common_pci_endpoint_deinit(&dev->ep);
    }
    memset(dev, 0, sizeof(*dev));
}

hs_common_pci_error_t hs_common_pci_ac97_loop(hs_common_pci_ac97_t *dev)
{
    if(dev == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    if(!dev->flags.initialized)
    {
        return HS_COMMON_PCI_ERR_STATE;
    }
    return hs_common_pci_endpoint_loop(&dev->ep);
}

hs_common_pci_device_t *hs_common_pci_ac97_device_get(hs_common_pci_ac97_t *dev)
{
    if(dev == NULL)
    {
        return NULL;
    }
    return &dev->ep.dev;
}
