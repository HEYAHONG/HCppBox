#include "hs_pci_test_common.h"

typedef struct test_user_io
{
    void *expected_usr;
    uint32_t calls;
    uint32_t transmit;
    uint32_t receive;
    uint32_t tick;
    uint32_t irq;
    uint32_t usr_mismatch;
} test_user_io_t;

static bool test_serial_user_io(hs_common_serial_8250_t *dev,
        hs_common_serial_8250_io_operate_t op, uint8_t *data)
{
    (void)data;
    test_user_io_t *r = (test_user_io_t *)dev->usr;
    if(r == NULL)
    {
        return false;
    }
    if(r->expected_usr != dev->usr)
    {
        r->usr_mismatch++;
    }
    r->calls++;
    switch(op)
    {
    case HS_COMMON_SERIAL_8250_IO_OPERATE_TRANSMIT_BYTE:
        r->transmit++;
        break;
    case HS_COMMON_SERIAL_8250_IO_OPERATE_RECEIVE_BYTE:
        r->receive++;
        break;
    case HS_COMMON_SERIAL_8250_IO_OPERATE_TICK:
        r->tick++;
        break;
    case HS_COMMON_SERIAL_8250_IO_OPERATE_IRQ:
        r->irq++;
        break;
    default:
        break;
    }
    return true;
}

static bool run(void)
{
    test_user_io_t uio;
    memset(&uio, 0, sizeof(uio));
    uio.expected_usr = &uio;
    hs_pci_test_lock_t lock;
    hs_pci_test_lock_init(&lock);
    hs_pci_test_mem_t mem;
    hs_pci_test_mem_init(&mem);
    hs_pci_test_intx_t intx;
    hs_pci_test_intx_init(&intx, &lock);
    hs_common_pci_serial_config_t scfg;
    memset(&scfg, 0, sizeof(scfg));
    scfg.mem = hs_pci_test_mem_guest(&mem);
    scfg.lock = hs_pci_test_lock_get(&lock);
    scfg.intx = hs_pci_test_intx_cb;
    scfg.intx_usr = &intx;
    scfg.io = test_serial_user_io;
    scfg.io_usr = &uio;
    hs_common_pci_serial_t serial;
    HS_PCI_TEST_CHECK(hs_common_pci_serial_get_size() == sizeof(hs_common_pci_serial_t));
    HS_PCI_TEST_CHECK(hs_common_pci_serial_init(&serial, &scfg) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(serial.flags.initialized != 0);
    hs_common_serial_8250_t *uart = hs_common_pci_serial_uart_get(&serial);
    HS_PCI_TEST_CHECK(uart == &serial.uart);
    hs_common_pci_device_t *dev = &serial.ep.dev;
    uint32_t v = 0;
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(dev, 0x00, 4, &v) == HS_COMMON_PCI_OK && v == 0x00014853u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(dev, 0x08, 4, &v) == HS_COMMON_PCI_OK && v == 0x07000201u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(dev, 0x3c, 4, &v) == HS_COMMON_PCI_OK && (v & 0xffffu) == 0x0100u);
    HS_PCI_TEST_CHECK(hs_common_pci_bar_present(dev, 0));
    HS_PCI_TEST_CHECK(hs_common_pci_bar_size_get(dev, 0) == 8);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(dev, 0x10, 4, 0xffffffffu) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(dev, 0x10, 4, &v) == HS_COMMON_PCI_OK && v == 0xfffffff8u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(dev, 0x10, 4, 0x1000u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_bar_addr_get(dev, 0) == 0x1000u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(dev, 0x04, 2, HS_COMMON_PCI_CMD_MEMORY) == HS_COMMON_PCI_OK);

    uint64_t bv = 0;
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 3, 1, 0x03) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 3, 1, &bv) == HS_COMMON_PCI_OK && bv == 0x03);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 7, 1, 0x5a) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 7, 1, &bv) == HS_COMMON_PCI_OK && bv == 0x5a);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 3, 1, 0x83) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0, 1, 0x01) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 1, 1, 0x00) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0, 1, &bv) == HS_COMMON_PCI_OK && bv == 0x01);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 1, 1, &bv) == HS_COMMON_PCI_OK && bv == 0x00);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 3, 1, 0x03) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 4, 1, 0x10) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0, 1, 0x41) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 5, 1, &bv) == HS_COMMON_PCI_OK && (bv & 1u) != 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0, 1, &bv) == HS_COMMON_PCI_OK && bv == 0x41);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 5, 1, &bv) == HS_COMMON_PCI_OK && (bv & 1u) == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 4, 1, 0x00) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0, 1, &bv) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(uio.transmit >= 1 && uio.receive >= 1 && uio.usr_mismatch == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0, 2, &bv) == HS_COMMON_PCI_ERR_NOT_SUPPORTED);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0, 4, 0) == HS_COMMON_PCI_ERR_NOT_SUPPORTED);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 8, 1, &bv) == HS_COMMON_PCI_ERR_RANGE);

    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 1, 1, 0x02) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_serial_loop(&serial) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(uio.tick >= 1 && uio.irq >= 1);
    HS_PCI_TEST_CHECK(intx.calls == 1 && intx.level == 1 && intx.pin == 1);
    HS_PCI_TEST_CHECK(hs_common_pci_device_reset(dev) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(intx.calls == 2 && intx.level == 0);
    uint8_t reg = 0xff;
    hs_common_serial_8250_bus_read(uart, HS_COMMON_SERIAL_8250_REGISTER_SCR, &reg);
    HS_PCI_TEST_CHECK(reg == 0);
    hs_common_pci_serial_deinit(&serial);
    hs_common_pci_serial_deinit(&serial);

    memset(&uio, 0, sizeof(uio));
    uio.expected_usr = &uio;
    hs_pci_test_intx_init(&intx, &lock);
    hs_pci_test_msi_t msi;
    hs_pci_test_msi_init(&msi);
    memset(&scfg, 0, sizeof(scfg));
    scfg.lock = hs_pci_test_lock_get(&lock);
    scfg.msi_send = hs_pci_test_msi_cb;
    scfg.msi_usr = &msi;
    scfg.intx = hs_pci_test_intx_cb;
    scfg.intx_usr = &intx;
    scfg.io = test_serial_user_io;
    scfg.io_usr = &uio;
    scfg.msi_enable = 1;
    HS_PCI_TEST_CHECK(hs_common_pci_serial_init(&serial, &scfg) == HS_COMMON_PCI_OK);
    dev = &serial.ep.dev;
    uint8_t msi_off = 0;
    HS_PCI_TEST_CHECK(hs_common_pci_device_cap_find(dev, HS_COMMON_PCI_CAP_ID_MSI, &msi_off) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(dev, 0x04, 2, HS_COMMON_PCI_CMD_MEMORY | HS_COMMON_PCI_CMD_BUS_MASTER) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(dev, msi_off + 2, 2, 0x0001) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(dev, msi_off + 4, 4, 0xfee00000u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(dev, msi_off + 8, 4, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(dev, msi_off + 0x0c, 2, 0x0044) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 1, 1, 0x02) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_serial_loop(&serial) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(msi.calls == 1 && msi.last_addr == 0xfee00000ull && msi.last_data == 0x44u);
    HS_PCI_TEST_CHECK(intx.calls == 0);
    hs_common_pci_serial_deinit(&serial);
    HS_PCI_TEST_CHECK(lock.depth == 0 && lock.nested_lock_errors == 0 && lock.unlock_errors == 0);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
