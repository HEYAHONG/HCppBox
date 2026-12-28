/***************************************************************
 * Name:      pci_ac97_dma.c
 * Purpose:   实现AC97 Bus Master BDL DMA与音频流
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-28
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "pci_ac97_internal.h"
#include "../../pci_guest_mem.h"
#include "../../pci_util.h"
#include "../../pci_internal.h"
#include <string.h>

static void hs_common_pci_ac97_dma_error_locked(hs_common_pci_ac97_t *dev,
        uint8_t channel)
{
    hs_common_pci_ac97_channel_t *ch = &dev->ch[channel];
    ch->sr |= HS_COMMON_PCI_AC97_SR_FIFOE | HS_COMMON_PCI_AC97_SR_DCH;
    ch->cr &= (uint8_t)(~HS_COMMON_PCI_AC97_CR_RPBM);
    hs_common_pci_ac97_update_irq_locked(dev);
}

static uint32_t hs_common_pci_ac97_rate_locked(const hs_common_pci_ac97_t *dev,
        uint8_t channel)
{
    uint32_t offset = HS_COMMON_PCI_AC97_MIX_PCM_LR_ADC_RATE;
    if(channel == HS_COMMON_PCI_AC97_CH_PO)
    {
        offset = HS_COMMON_PCI_AC97_MIX_PCM_FRONT_DAC_RATE;
    }
    else if(channel == HS_COMMON_PCI_AC97_CH_MC)
    {
        offset = HS_COMMON_PCI_AC97_MIX_MIC_ADC_RATE;
    }
    uint32_t rate = dev->mixer[offset / 2u];
    if(rate == 0)
    {
        rate = 48000u;
    }
    return rate;
}

void hs_common_pci_ac97_process_channel_locked(hs_common_pci_ac97_t *dev,
        uint8_t channel, uint32_t budget)
{
    if(dev == NULL || channel >= HS_COMMON_PCI_AC97_CH_MAX || budget == 0)
    {
        return;
    }
    hs_common_pci_ac97_channel_t *ch = &dev->ch[channel];
    for(uint32_t step = 0; step < budget; step++)
    {
        if((ch->cr & HS_COMMON_PCI_AC97_CR_RPBM) == 0 ||
           (ch->sr & HS_COMMON_PCI_AC97_SR_DCH) != 0)
        {
            break;
        }
        uint64_t bd_addr = (uint64_t)ch->bdbar + (uint64_t)(ch->civ & 0x1fu) * 8u;
        uint8_t bd[8];
        if(hs_common_pci_guest_mem_read(&dev->ep.dev.mem, bd_addr, bd, sizeof(bd)) !=
           HS_COMMON_PCI_OK)
        {
            hs_common_pci_ac97_dma_error_locked(dev, channel);
            break;
        }
        uint64_t sample_addr = (uint64_t)hs_common_pci_load_le32(bd) & ~3ull;
        uint32_t ctl_len = hs_common_pci_load_le32(bd + 4u);
        uint32_t len_words = ctl_len & 0xffffu;
        uint32_t bytes = len_words * 2u;
        if(bytes == 0)
        {
            if((ch->civ & 0x1fu) == (ch->lvi & 0x1fu))
            {
                ch->sr |= HS_COMMON_PCI_AC97_SR_DCH | HS_COMMON_PCI_AC97_SR_CELV;
                ch->cr &= (uint8_t)(~HS_COMMON_PCI_AC97_CR_RPBM);
                hs_common_pci_ac97_update_irq_locked(dev);
                break;
            }
            ch->civ = (uint8_t)((ch->civ + 1u) & 0x1fu);
            ch->piv = ch->civ;
            hs_common_pci_ac97_update_irq_locked(dev);
            continue;
        }
        if(bytes > HS_COMMON_PCI_AC97_BUF_SIZE)
        {
            hs_common_pci_ac97_dma_error_locked(dev, channel);
            break;
        }
        ch->piv = ch->civ;
        ch->picb = (uint16_t)len_words;
        uint32_t rate = hs_common_pci_ac97_rate_locked(dev, channel);
        bool ok = true;
        if(channel == HS_COMMON_PCI_AC97_CH_PO)
        {
            if(hs_common_pci_guest_mem_read(&dev->ep.dev.mem, sample_addr,
                    dev->dma_buf, bytes) != HS_COMMON_PCI_OK)
            {
                ok = false;
            }
            else if(dev->backend.pcm_out != NULL)
            {
                ok = dev->backend.pcm_out(dev->backend.usr, dev, channel,
                        dev->dma_buf, bytes, rate);
            }
        }
        else
        {
            if(dev->backend.pcm_in != NULL)
            {
                ok = dev->backend.pcm_in(dev->backend.usr, dev, channel,
                        dev->dma_buf, bytes, rate);
            }
            else
            {
                memset(dev->dma_buf, 0, bytes);
            }
            if(ok && hs_common_pci_guest_mem_write(&dev->ep.dev.mem, sample_addr,
                    dev->dma_buf, bytes) != HS_COMMON_PCI_OK)
            {
                ok = false;
            }
        }
        if(!ok)
        {
            hs_common_pci_ac97_dma_error_locked(dev, channel);
            break;
        }
        ch->picb = 0;
        uint16_t new_sr = ch->sr & (uint16_t)(~HS_COMMON_PCI_AC97_SR_CELV);
        if((ctl_len & HS_COMMON_PCI_AC97_BD_IOC) != 0)
        {
            new_sr |= HS_COMMON_PCI_AC97_SR_BCIS;
        }
        if((ch->civ & 0x1fu) == (ch->lvi & 0x1fu))
        {
            new_sr |= HS_COMMON_PCI_AC97_SR_LVBCI |
                      HS_COMMON_PCI_AC97_SR_DCH |
                      HS_COMMON_PCI_AC97_SR_CELV;
            ch->cr &= (uint8_t)(~HS_COMMON_PCI_AC97_CR_RPBM);
            ch->sr = new_sr;
            hs_common_pci_ac97_update_irq_locked(dev);
            break;
        }
        ch->civ = (uint8_t)((ch->civ + 1u) & 0x1fu);
        ch->piv = ch->civ;
        ch->sr = new_sr;
        hs_common_pci_ac97_update_irq_locked(dev);
    }
}
