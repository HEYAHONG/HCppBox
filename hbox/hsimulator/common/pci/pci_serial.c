/***************************************************************
 * Name:      pci_serial.c
 * Purpose:   实现PCI串口设备(复用8250)
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-27
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "pci_serial.h"
#include "pci_msi.h"
#include "pci_regs.h"
#include "pci_util.h"
#include "pci_internal.h"
#include <string.h>

static bool hs_common_pci_serial_io_cb(hs_common_serial_8250_t *uart,
        hs_common_serial_8250_io_operate_t op, uint8_t *data);

static hs_common_pci_error_t hs_common_pci_serial_ops_init(hs_common_pci_device_t *dev);
static bool hs_common_pci_serial_ops_bar_access_valid(hs_common_pci_device_t *dev, uint8_t bar,
        uint64_t offset, uint8_t width);
static uint64_t hs_common_pci_serial_ops_bar_read(hs_common_pci_device_t *dev, uint8_t bar,
        uint64_t offset, uint8_t width);
static void hs_common_pci_serial_ops_bar_write(hs_common_pci_device_t *dev, uint8_t bar,
        uint64_t offset, uint8_t width, uint64_t data);
static hs_common_pci_error_t hs_common_pci_serial_ops_reset(hs_common_pci_device_t *dev,
        bool fundamental);
static hs_common_pci_error_t hs_common_pci_serial_ops_loop(hs_common_pci_device_t *dev);

static const hs_common_pci_device_ops_t hs_common_pci_serial_ops =
{
    hs_common_pci_serial_ops_init,
    NULL,
    NULL,
    NULL,
    hs_common_pci_serial_ops_bar_read,
    hs_common_pci_serial_ops_bar_write,
    hs_common_pci_serial_ops_bar_access_valid,
    hs_common_pci_serial_ops_reset,
    hs_common_pci_serial_ops_loop,
    NULL
};

static bool hs_common_pci_serial_io_cb(hs_common_serial_8250_t *uart,
        hs_common_serial_8250_io_operate_t op, uint8_t *data)
{
    if(uart == NULL)
    {
        return false;
    }
    hs_common_pci_serial_t *serial = (hs_common_pci_serial_t *)
            ((uint8_t *)uart - offsetof(hs_common_pci_serial_t, uart));
    if(op == HS_COMMON_SERIAL_8250_IO_OPERATE_IRQ)
    {
        bool level = (data != NULL) && ((*data & 0x01u) == 0);
        serial->flags.intx_active = level ? 1u : 0u;
        (void)hs_common_pci_irq_set_locked(&serial->ep.dev, 0, level);
    }
    if(serial->user_io != NULL)
    {
        return serial->user_io(uart, op, data);
    }
    return true;
}

static hs_common_pci_error_t hs_common_pci_serial_ops_init(hs_common_pci_device_t *dev)
{
    if(dev == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    return hs_common_pci_bar_add(dev, 0, 8u, 0);
}

static bool hs_common_pci_serial_ops_bar_access_valid(hs_common_pci_device_t *dev, uint8_t bar,
        uint64_t offset, uint8_t width)
{
    (void)dev;
    (void)offset;
    return (bar == 0) && (width == 1u);
}

static uint64_t hs_common_pci_serial_ops_bar_read(hs_common_pci_device_t *dev, uint8_t bar,
        uint64_t offset, uint8_t width)
{
    (void)bar;
    (void)width;
    if(dev == NULL || dev->usr == NULL)
    {
        return 0;
    }
    hs_common_pci_serial_t *serial = (hs_common_pci_serial_t *)dev->usr;
    uint8_t value = 0;
    hs_common_serial_8250_bus_read(&serial->uart, (uint8_t)offset, &value);
    return value;
}

static void hs_common_pci_serial_ops_bar_write(hs_common_pci_device_t *dev, uint8_t bar,
        uint64_t offset, uint8_t width, uint64_t data)
{
    (void)bar;
    (void)width;
    if(dev == NULL || dev->usr == NULL)
    {
        return;
    }
    hs_common_pci_serial_t *serial = (hs_common_pci_serial_t *)dev->usr;
    hs_common_serial_8250_bus_write(&serial->uart, (uint8_t)offset, (uint8_t)data);
}

static hs_common_pci_error_t hs_common_pci_serial_ops_reset(hs_common_pci_device_t *dev,
        bool fundamental)
{
    (void)fundamental;
    if(dev == NULL || dev->usr == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    hs_common_pci_serial_t *serial = (hs_common_pci_serial_t *)dev->usr;
    hs_common_serial_8250_init(&serial->uart, hs_common_pci_serial_io_cb,
            serial->user_io_usr, serial->clk_freq);
    serial->flags.intx_active = 0;
    return HS_COMMON_PCI_OK;
}

static hs_common_pci_error_t hs_common_pci_serial_ops_loop(hs_common_pci_device_t *dev)
{
    if(dev == NULL || dev->usr == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    hs_common_pci_serial_t *serial = (hs_common_pci_serial_t *)dev->usr;
    hs_common_serial_8250_bus_tick(&serial->uart);
    return HS_COMMON_PCI_OK;
}

size_t hs_common_pci_serial_get_size(void)
{
    return sizeof(hs_common_pci_serial_t);
}

hs_common_pci_error_t hs_common_pci_serial_init(hs_common_pci_serial_t *serial,
        const hs_common_pci_serial_config_t *cfg)
{
    if(serial == NULL || cfg == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    memset(serial, 0, sizeof(*serial));
    serial->user_io = cfg->io;
    serial->user_io_usr = cfg->io_usr;
    serial->clk_freq = (cfg->clk_freq == 0) ? HS_COMMON_SERIAL_8250_CLK_FREQ : cfg->clk_freq;
    serial->flags.msi_enable = cfg->msi_enable ? 1u : 0u;
    hs_common_serial_8250_init(&serial->uart, hs_common_pci_serial_io_cb,
            serial->user_io_usr, serial->clk_freq);
    hs_common_pci_endpoint_config_t epcfg;
    memset(&epcfg, 0, sizeof(epcfg));
    epcfg.ops = &hs_common_pci_serial_ops;
    epcfg.usr = serial;
    epcfg.mem = cfg->mem;
    epcfg.lock = cfg->lock;
    epcfg.msi_send = cfg->msi_send;
    epcfg.msi_usr = cfg->msi_usr;
    epcfg.intx = cfg->intx;
    epcfg.intx_usr = cfg->intx_usr;
    epcfg.config_size = HS_COMMON_PCI_CFG_SPACE_SIZE;
    epcfg.vendor_id = (cfg->vendor_id == 0) ? HS_COMMON_PCI_VENDOR_ID_DEFAULT : cfg->vendor_id;
    epcfg.device_id = (cfg->device_id == 0) ? HS_COMMON_PCI_DEVICE_ID_SERIAL : cfg->device_id;
    epcfg.subsystem_vendor_id = cfg->subsystem_vendor_id;
    epcfg.subsystem_id = cfg->subsystem_id;
    epcfg.revision = (cfg->revision == 0) ? 1u : cfg->revision;
    epcfg.prog_if = HS_COMMON_PCI_PROG_IF_SERIAL_16550;
    epcfg.subclass = 0;
    epcfg.class_code = HS_COMMON_PCI_CLASS_SERIAL;
    epcfg.interrupt_pin = HS_COMMON_PCI_INTERRUPT_PIN_INTA;
    epcfg.pcie = 0;
    epcfg.pcie_cfg = NULL;
    hs_common_pci_error_t err = hs_common_pci_endpoint_init(&serial->ep, &epcfg);
    if(err != HS_COMMON_PCI_OK)
    {
        memset(serial, 0, sizeof(*serial));
        return err;
    }
    if(cfg->msi_enable)
    {
        hs_common_pci_msi_config_t msi_cfg;
        memset(&msi_cfg, 0, sizeof(msi_cfg));
        msi_cfg.vector_count = 1;
        msi_cfg.maskable = 1;
        err = hs_common_pci_msi_init(&serial->ep.dev, &msi_cfg, NULL);
        if(err != HS_COMMON_PCI_OK)
        {
            hs_common_pci_endpoint_deinit(&serial->ep);
            memset(serial, 0, sizeof(*serial));
            return err;
        }
    }
    serial->flags.initialized = 1;
    return HS_COMMON_PCI_OK;
}

void hs_common_pci_serial_deinit(hs_common_pci_serial_t *serial)
{
    if(serial == NULL)
    {
        return;
    }
    if(serial->flags.initialized)
    {
        hs_common_pci_endpoint_deinit(&serial->ep);
    }
    memset(serial, 0, sizeof(*serial));
}

hs_common_pci_error_t hs_common_pci_serial_loop(hs_common_pci_serial_t *serial)
{
    if(serial == NULL)
    {
        return HS_COMMON_PCI_ERR_INVALID_ARG;
    }
    if(!serial->flags.initialized)
    {
        return HS_COMMON_PCI_ERR_STATE;
    }
    return hs_common_pci_endpoint_loop(&serial->ep);
}

hs_common_serial_8250_t *hs_common_pci_serial_uart_get(hs_common_pci_serial_t *serial)
{
    if(serial == NULL)
    {
        return NULL;
    }
    return &serial->uart;
}
