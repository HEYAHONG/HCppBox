/***************************************************************
 * Name:      pci_device.c
 * Purpose:   实现PCI通用设备生命周期与中断刷新
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-27
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "pci_device.h"
#include "pci_regs.h"
#include "pci_util.h"
#include "pci_internal.h"
#include <string.h>

static void hs_common_pci_device_notify_intx_raw(hs_common_pci_bus_t *bus,
        hs_common_pci_intx_callback_t cb, void *usr,
        hs_common_pci_device_t *dev, uint8_t pin, bool level)
{
    if(pin == 0)
    {
        return;
    }
    if(bus != NULL)
    {
        hs_common_pci_bus_intx_notify(bus, dev, (uint8_t)(pin - 1u), level);
    }
    else if(cb != NULL)
    {
        cb(usr, dev, pin, level);
    }
}

size_t hs_common_pci_device_get_size(void)
{
    return sizeof(hs_common_pci_device_t);
}

static void hs_common_pci_device_build_header(hs_common_pci_device_t *dev)
{
    hs_common_pci_store_le16(&dev->config[HS_COMMON_PCI_REG_VENDOR_ID], dev->vendor_id);
    hs_common_pci_store_le16(&dev->config[HS_COMMON_PCI_REG_DEVICE_ID], dev->device_id);
    dev->config[HS_COMMON_PCI_REG_REVISION] = dev->revision;
    dev->config[HS_COMMON_PCI_REG_PROG_IF] = dev->prog_if;
    dev->config[HS_COMMON_PCI_REG_SUBCLASS] = dev->subclass;
    dev->config[HS_COMMON_PCI_REG_CLASS_CODE] = dev->class_code;
    dev->config[HS_COMMON_PCI_REG_HEADER_TYPE] = dev->header_type;
    if(dev->header_type == HS_COMMON_PCI_HEADER_TYPE_0)
    {
        hs_common_pci_store_le16(&dev->config[HS_COMMON_PCI_REG_SUBSYSTEM_VENDOR_ID],
                dev->subsystem_vendor_id);
        hs_common_pci_store_le16(&dev->config[HS_COMMON_PCI_REG_SUBSYSTEM_ID],
                dev->subsystem_id);
        dev->wmask[HS_COMMON_PCI_REG_CACHE_LINE] = 0xffu;
        dev->wmask[HS_COMMON_PCI_REG_LATENCY_TIMER] = 0xffu;
    }
    else
    {
        dev->wmask[HS_COMMON_PCI_REG_SECONDARY_BUS] = 0xffu;
        dev->wmask[HS_COMMON_PCI_REG_SUBORDINATE_BUS] = 0xffu;
        dev->wmask[HS_COMMON_PCI_REG_SEC_LATENCY_TIMER] = 0xffu;
        dev->wmask[HS_COMMON_PCI_REG_IO_BASE] = 0xf0u;
        dev->wmask[HS_COMMON_PCI_REG_IO_LIMIT] = 0xf0u;
        dev->wmask[HS_COMMON_PCI_REG_MEMORY_BASE] = 0xf0u;
        dev->wmask[HS_COMMON_PCI_REG_MEMORY_BASE + 1u] = 0xffu;
        dev->wmask[HS_COMMON_PCI_REG_MEMORY_LIMIT] = 0xf0u;
        dev->wmask[HS_COMMON_PCI_REG_MEMORY_LIMIT + 1u] = 0xffu;
        dev->wmask[HS_COMMON_PCI_REG_PREF_MEMORY_BASE] = 0xf0u;
        dev->wmask[HS_COMMON_PCI_REG_PREF_MEMORY_BASE + 1u] = 0xffu;
        dev->wmask[HS_COMMON_PCI_REG_PREF_MEMORY_LIMIT] = 0xf0u;
        dev->wmask[HS_COMMON_PCI_REG_PREF_MEMORY_LIMIT + 1u] = 0xffu;
    }
    dev->wmask[HS_COMMON_PCI_REG_INTERRUPT_LINE] = 0xffu;
    dev->config[HS_COMMON_PCI_REG_INTERRUPT_PIN] = dev->interrupt_pin;
}

hs_common_pci_error_t hs_common_pci_device_init(hs_common_pci_device_t *dev,
        const hs_common_pci_device_config_t *cfg)
{
    if(dev == NULL || cfg == NULL || cfg->ops == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    if((cfg->lock.lock == NULL) != (cfg->lock.unlock == NULL))
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    if(cfg->config_size != HS_COMMON_PCI_CFG_SPACE_SIZE &&
       cfg->config_size != HS_COMMON_PCI_CFG_SPACE_EXP_SIZE)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    if(cfg->header_type != HS_COMMON_PCI_HEADER_TYPE_0 &&
       cfg->header_type != HS_COMMON_PCI_HEADER_TYPE_1)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    if(cfg->interrupt_pin > HS_COMMON_PCI_INTERRUPT_PIN_INTD)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    memset(dev, 0, sizeof(*dev));
    dev->ops = cfg->ops;
    dev->usr = cfg->usr;
    dev->mem = cfg->mem;
    dev->lock = cfg->lock;
    dev->msi_send = cfg->msi_send;
    dev->msi_usr = cfg->msi_usr;
    dev->intx = cfg->intx;
    dev->intx_usr = cfg->intx_usr;
    dev->vendor_id = cfg->vendor_id;
    dev->device_id = cfg->device_id;
    dev->subsystem_vendor_id = cfg->subsystem_vendor_id;
    dev->subsystem_id = cfg->subsystem_id;
    dev->revision = cfg->revision;
    dev->prog_if = cfg->prog_if;
    dev->subclass = cfg->subclass;
    dev->class_code = cfg->class_code;
    dev->header_type = cfg->header_type;
    dev->interrupt_pin = cfg->interrupt_pin;
    dev->config_size = cfg->config_size;
    dev->flags.header_type1 = (cfg->header_type == HS_COMMON_PCI_HEADER_TYPE_1) ? 1u : 0u;
    dev->flags.config_4k = (cfg->config_size == HS_COMMON_PCI_CFG_SPACE_EXP_SIZE) ? 1u : 0u;
    hs_common_pci_device_build_header(dev);
    if(cfg->multifunction)
    {
        dev->config[HS_COMMON_PCI_REG_HEADER_TYPE] |= HS_COMMON_PCI_HEADER_TYPE_MULTIFUNCTION;
    }
    dev->flags.initializing = 1;
    hs_common_pci_error_t err = HS_COMMON_PCI_OK;
    if(dev->ops->init != NULL)
    {
        err = dev->ops->init(dev);
    }
    if(err != HS_COMMON_PCI_OK)
    {
        if(dev->ops != NULL && dev->ops->deinit != NULL)
        {
            dev->ops->deinit(dev);
        }
        memset(dev, 0, sizeof(*dev));
        return err;
    }
    dev->flags.initializing = 0;
    dev->flags.initialized = 1;
    return HS_COMMON_PCI_OK;
}

void hs_common_pci_device_deinit(hs_common_pci_device_t *dev)
{
    if(dev == NULL)
    {
        return;
    }
    if(dev->flags.attached && dev->bus != NULL)
    {
        (void)hs_common_pci_bus_remove_device(dev->bus, dev->devfn);
    }
    hs_common_pci_device_lock(dev);
    bool was_high = (dev->flags.intx_out != 0);
    uint8_t pin = dev->interrupt_pin;
    hs_common_pci_intx_callback_t cb = dev->intx;
    void *usr = dev->intx_usr;
    bool was_initialized = (dev->flags.initialized != 0);
    dev->flags.intx_raw = 0;
    dev->flags.intx_out = 0;
    dev->flags.intx_notify_pending = 0;
    dev->flags.initialized = 0;
    if(was_initialized)
    {
        uint16_t status = hs_common_pci_load_le16(&dev->config[HS_COMMON_PCI_REG_STATUS]);
        status &= (uint16_t)(~HS_COMMON_PCI_STATUS_INTERRUPT);
        hs_common_pci_store_le16(&dev->config[HS_COMMON_PCI_REG_STATUS], status);
    }
    hs_common_pci_device_unlock(dev);
    if(was_high && pin != 0 && cb != NULL)
    {
        cb(usr, dev, pin, false);
    }
    if(was_initialized && dev->ops != NULL && dev->ops->deinit != NULL)
    {
        dev->ops->deinit(dev);
    }
    memset(dev, 0, sizeof(*dev));
}

void hs_common_pci_device_lock(hs_common_pci_device_t *dev)
{
    if(dev != NULL && dev->lock.lock != NULL)
    {
        dev->lock.lock(&dev->lock);
    }
}

void hs_common_pci_device_unlock(hs_common_pci_device_t *dev)
{
    if(dev != NULL && dev->lock.unlock != NULL)
    {
        dev->lock.unlock(&dev->lock);
    }
}

void hs_common_pci_device_unlock_and_flush(hs_common_pci_device_t *dev)
{
    if(dev == NULL)
    {
        return;
    }
    bool notify = (dev->flags.intx_notify_pending != 0);
    bool level = (dev->flags.intx_out != 0);
    uint8_t pin = dev->interrupt_pin;
    hs_common_pci_bus_t *bus = dev->bus;
    hs_common_pci_intx_callback_t cb = dev->intx;
    void *usr = dev->intx_usr;
    dev->flags.intx_notify_pending = 0;
    hs_common_pci_device_unlock(dev);
    if(dev->ops != NULL && dev->ops->flush != NULL)
    {
        dev->ops->flush(dev);
    }
    if(notify && pin != 0)
    {
        hs_common_pci_device_notify_intx_raw(bus, cb, usr, dev, pin, level);
    }
}

static hs_common_pci_error_t hs_common_pci_device_reset_locked(hs_common_pci_device_t *dev)
{
    if(dev == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    if(!dev->flags.initialized)
    {
        return HS_COMMON_PCI_ERR_STATE;
    }
    hs_common_pci_store_le16(&dev->config[HS_COMMON_PCI_REG_COMMAND], 0);
    uint16_t status = hs_common_pci_load_le16(&dev->config[HS_COMMON_PCI_REG_STATUS]);
    status &= (uint16_t)(~HS_COMMON_PCI_STATUS_W1C_MASK);
    if(dev->flags.cap_list)
    {
        status |= HS_COMMON_PCI_STATUS_CAP_LIST;
    }
    hs_common_pci_store_le16(&dev->config[HS_COMMON_PCI_REG_STATUS], status);
    for(uint8_t i = 0; i < HS_COMMON_PCI_BAR_MAX; i++)
    {
        dev->bars[i].addr = 0;
        dev->bars[i].flags.probe = 0;
    }
    dev->rom_bar.addr = 0;
    dev->rom_bar.flags.probe = 0;
    dev->flags.rom_enabled = 0;
    hs_common_pci_msi_reset_locked(dev);
    hs_common_pci_msix_reset_locked(dev);
    dev->flags.intx_raw = 0;
    hs_common_pci_irq_update_intx_locked(dev);
    hs_common_pci_error_t err = HS_COMMON_PCI_OK;
    if(dev->ops != NULL && dev->ops->reset != NULL)
    {
        err = dev->ops->reset(dev, false);
    }
    return err;
}

hs_common_pci_error_t hs_common_pci_device_reset(hs_common_pci_device_t *dev)
{
    if(dev == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    hs_common_pci_device_lock(dev);
    hs_common_pci_error_t err = hs_common_pci_device_reset_locked(dev);
    hs_common_pci_device_unlock_and_flush(dev);
    return err;
}

hs_common_pci_error_t hs_common_pci_device_loop_locked(hs_common_pci_device_t *dev)
{
    if(dev == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    if(!dev->flags.initialized)
    {
        return HS_COMMON_PCI_ERR_STATE;
    }
    if(dev->ops != NULL && dev->ops->loop != NULL)
    {
        return dev->ops->loop(dev);
    }
    return HS_COMMON_PCI_OK;
}

hs_common_pci_error_t hs_common_pci_device_loop(hs_common_pci_device_t *dev)
{
    if(dev == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    hs_common_pci_device_lock(dev);
    hs_common_pci_error_t err = hs_common_pci_device_loop_locked(dev);
    hs_common_pci_device_unlock_and_flush(dev);
    return err;
}

hs_common_pci_error_t hs_common_pci_device_config_read(hs_common_pci_device_t *dev,
        uint32_t offset, uint8_t width, uint32_t *value)
{
    if(dev == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    hs_common_pci_device_lock(dev);
    hs_common_pci_error_t err = hs_common_pci_device_config_read_locked(dev, offset, width, value);
    hs_common_pci_device_unlock_and_flush(dev);
    return err;
}

hs_common_pci_error_t hs_common_pci_device_config_write(hs_common_pci_device_t *dev,
        uint32_t offset, uint8_t width, uint32_t data)
{
    if(dev == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    hs_common_pci_device_lock(dev);
    hs_common_pci_error_t err = hs_common_pci_device_config_write_locked(dev, offset, width, data);
    hs_common_pci_device_unlock_and_flush(dev);
    return err;
}

hs_common_pci_error_t hs_common_pci_device_config_writable_set(
        hs_common_pci_device_t *dev, uint32_t offset, uint32_t len, bool writable)
{
    if(dev == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    if(!dev->flags.initialized && !dev->flags.initializing)
    {
        return HS_COMMON_PCI_ERR_STATE;
    }
    if(len == 0)
    {
        return HS_COMMON_PCI_OK;
    }
    if(offset >= dev->config_size || len > dev->config_size - offset)
    {
        return HS_COMMON_PCI_ERR_RANGE;
    }
    hs_common_pci_device_lock(dev);
    uint8_t mask = writable ? 0xffu : 0x00u;
    for(uint32_t i = 0; i < len; i++)
    {
        dev->wmask[offset + i] = mask;
    }
    hs_common_pci_device_unlock(dev);
    return HS_COMMON_PCI_OK;
}

void hs_common_pci_device_status_raise(hs_common_pci_device_t *dev, uint16_t bits)
{
    if(dev == NULL || !dev->flags.initialized)
    {
        return;
    }
    hs_common_pci_device_lock(dev);
    bits &= HS_COMMON_PCI_STATUS_W1C_MASK;
    uint16_t status = hs_common_pci_load_le16(&dev->config[HS_COMMON_PCI_REG_STATUS]);
    status |= bits;
    hs_common_pci_store_le16(&dev->config[HS_COMMON_PCI_REG_STATUS], status);
    hs_common_pci_device_unlock(dev);
}

hs_common_pci_error_t hs_common_pci_device_irq_set(hs_common_pci_device_t *dev,
        uint32_t vector, bool level)
{
    if(dev == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    hs_common_pci_device_lock(dev);
    hs_common_pci_error_t err = hs_common_pci_irq_set_locked(dev, vector, level);
    hs_common_pci_device_unlock_and_flush(dev);
    return err;
}

hs_common_pci_error_t hs_common_pci_device_irq_raise(hs_common_pci_device_t *dev,
        uint32_t vector)
{
    return hs_common_pci_device_irq_set(dev, vector, true);
}

hs_common_pci_error_t hs_common_pci_device_irq_lower(hs_common_pci_device_t *dev,
        uint32_t vector)
{
    return hs_common_pci_device_irq_set(dev, vector, false);
}

bool hs_common_pci_device_intx_level_get(const hs_common_pci_device_t *dev)
{
    if(dev == NULL)
    {
        return false;
    }
    return dev->flags.intx_out != 0;
}
