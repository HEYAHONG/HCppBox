#include "hs_pci_test_common.h"

static hs_common_pci_rtl8169_t g_rtl;

static void test_set_desc(uint64_t addr, uint32_t flags, uint64_t buf)
{
    hs_pci_test_mem_write_u32(addr, flags);
    hs_pci_test_mem_write_u32(addr + 4, 0);
    hs_pci_test_mem_write_u64(addr + 8, buf);
}

static bool run(void)
{
    hs_pci_test_mem_t mem;
    hs_pci_test_mem_init(&mem);
    hs_pci_test_lock_t lock;
    hs_pci_test_lock_init(&lock);
    hs_pci_test_intx_t intx;
    hs_pci_test_intx_init(&intx, &lock);
    hs_common_pci_rtl8169_config_t cfg;
    memset(&cfg, 0, sizeof(cfg));
    cfg.mem = hs_pci_test_mem_guest(&mem);
    cfg.lock = hs_pci_test_lock_get(&lock);
    cfg.intx = hs_pci_test_intx_cb;
    cfg.intx_usr = &intx;
    HS_PCI_TEST_CHECK(hs_common_pci_rtl8169_init(&g_rtl, &cfg) == HS_COMMON_PCI_OK);
    hs_common_pci_device_t *dev = hs_common_pci_rtl8169_device_get(&g_rtl);
    HS_PCI_TEST_CHECK(hs_pci_test_bar_map32(dev, 2, 0x20000000u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_pci_test_cmd_enable(dev, HS_COMMON_PCI_CMD_MEMORY | HS_COMMON_PCI_CMD_BUS_MASTER) == HS_COMMON_PCI_OK);
    uint64_t bv = 0;
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 2, 0xe4, 4, 0x3000u | 0xffu) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 2, 0xe4, 4, &bv) == HS_COMMON_PCI_OK && bv == 0x3000u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 2, 0xe8, 4, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 2, 0x3c, 2, HS_COMMON_PCI_RTL8169_ISR_ROK) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 2, 0x37, 1, HS_COMMON_PCI_RTL8169_CR_RE) == HS_COMMON_PCI_OK);

    const uint8_t pkt[3] = {'a', 'b', 'c'};
    test_set_desc(0x3000, HS_COMMON_PCI_RTL8169_DESC_OWN | HS_COMMON_PCI_RTL8169_DESC_EOR | 0x600u, 0x4000);
    HS_PCI_TEST_CHECK(hs_common_pci_rtl8169_rx_inject(&g_rtl, pkt, sizeof(pkt)) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(intx.calls == 1 && intx.level == 1 && intx.in_lock_calls == 0);
    HS_PCI_TEST_CHECK(memcmp(hs_pci_test_mem_buf + 0x4000, pkt, sizeof(pkt)) == 0);
    HS_PCI_TEST_CHECK(hs_pci_test_mem_buf[0x4003] == 0 && hs_pci_test_mem_buf[0x4006] == 0);
    uint32_t flags = hs_pci_test_mem_read_u32(0x3000);
    HS_PCI_TEST_CHECK(flags == (HS_COMMON_PCI_RTL8169_DESC_EOR | HS_COMMON_PCI_RTL8169_DESC_RXSTA | 7u));
    HS_PCI_TEST_CHECK(g_rtl.rx_ring.index == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 2, 0x3e, 2, &bv) == HS_COMMON_PCI_OK && (bv & HS_COMMON_PCI_RTL8169_ISR_ROK) != 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 2, 0x3e, 2, HS_COMMON_PCI_RTL8169_ISR_ROK) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(intx.calls == 2 && intx.level == 0);

    test_set_desc(0x3000, HS_COMMON_PCI_RTL8169_DESC_OWN | 0x600u, 0x4100);
    test_set_desc(0x3010, HS_COMMON_PCI_RTL8169_DESC_OWN | HS_COMMON_PCI_RTL8169_DESC_EOR | 0x600u, 0x4200);
    HS_PCI_TEST_CHECK(hs_common_pci_rtl8169_rx_inject(&g_rtl, pkt, sizeof(pkt)) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(g_rtl.rx_ring.index == 1);
    HS_PCI_TEST_CHECK(hs_common_pci_rtl8169_rx_inject(&g_rtl, pkt, sizeof(pkt)) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(g_rtl.rx_ring.index == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 2, 0x3e, 2, HS_COMMON_PCI_RTL8169_ISR_ROK) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(intx.calls == 4 && intx.level == 0);

    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 2, 0x37, 1, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_rtl8169_rx_inject(&g_rtl, pkt, sizeof(pkt)) == HS_COMMON_PCI_ERR_STATE);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 2, 0x3e, 2, &bv) == HS_COMMON_PCI_OK && bv == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 2, 0x37, 1, HS_COMMON_PCI_RTL8169_CR_RE) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 2, 0xe4, 4, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_rtl8169_rx_inject(&g_rtl, pkt, sizeof(pkt)) == HS_COMMON_PCI_ERR_STATE);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 2, 0xe4, 4, 0x3000u) == HS_COMMON_PCI_OK);

    test_set_desc(0x3000, 0, 0x4000);
    HS_PCI_TEST_CHECK(hs_common_pci_rtl8169_rx_inject(&g_rtl, pkt, sizeof(pkt)) == HS_COMMON_PCI_ERR_BUSY);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 2, 0x3e, 2, &bv) == HS_COMMON_PCI_OK && (bv & HS_COMMON_PCI_RTL8169_ISR_RDU) != 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 2, 0x3e, 2, HS_COMMON_PCI_RTL8169_ISR_RDU) == HS_COMMON_PCI_OK);

    test_set_desc(0x3000, HS_COMMON_PCI_RTL8169_DESC_OWN | HS_COMMON_PCI_RTL8169_DESC_EOR | 2u, 0x4000);
    HS_PCI_TEST_CHECK(hs_common_pci_rtl8169_rx_inject(&g_rtl, pkt, sizeof(pkt)) == HS_COMMON_PCI_ERR_RANGE);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 2, 0x3e, 2, &bv) == HS_COMMON_PCI_OK && (bv & HS_COMMON_PCI_RTL8169_ISR_RER) != 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 2, 0x3e, 2, HS_COMMON_PCI_RTL8169_ISR_RER) == HS_COMMON_PCI_OK);

    test_set_desc(0x3000, HS_COMMON_PCI_RTL8169_DESC_OWN | HS_COMMON_PCI_RTL8169_DESC_EOR | 0x600u, 0x4000);
    mem.fail_write = 1;
    HS_PCI_TEST_CHECK(hs_common_pci_rtl8169_rx_inject(&g_rtl, pkt, sizeof(pkt)) == HS_COMMON_PCI_ERR_IO);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 2, 0x3e, 2, &bv) == HS_COMMON_PCI_OK && (bv & HS_COMMON_PCI_RTL8169_ISR_RER) != 0);
    mem.fail_write = 0;
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 2, 0x3e, 2, HS_COMMON_PCI_RTL8169_ISR_RER) == HS_COMMON_PCI_OK);

    HS_PCI_TEST_CHECK(hs_common_pci_rtl8169_rx_inject(&g_rtl, NULL, 1) == HS_COMMON_PCI_ERR_INVALID_ARG);
    HS_PCI_TEST_CHECK(hs_common_pci_rtl8169_rx_inject(&g_rtl, pkt, 0) == HS_COMMON_PCI_ERR_INVALID_ARG);
    HS_PCI_TEST_CHECK(hs_common_pci_rtl8169_rx_inject(&g_rtl, pkt, HS_COMMON_PCI_RTL8169_FRAME_MAX + 1u) == HS_COMMON_PCI_ERR_INVALID_ARG);

    test_set_desc(0x3000, HS_COMMON_PCI_RTL8169_DESC_OWN | HS_COMMON_PCI_RTL8169_DESC_EOR | 0x600u, 0x4000);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 2, 0x3c, 2, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 2, 0x3e, 2, HS_COMMON_PCI_RTL8169_ISR_ROK) == HS_COMMON_PCI_OK);
    uint32_t calls_before = intx.calls;
    HS_PCI_TEST_CHECK(hs_common_pci_rtl8169_rx_inject(&g_rtl, pkt, sizeof(pkt)) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 2, 0x3e, 2, &bv) == HS_COMMON_PCI_OK && (bv & HS_COMMON_PCI_RTL8169_ISR_ROK) != 0);
    HS_PCI_TEST_CHECK(intx.calls == calls_before && intx.level == 0);
    hs_common_pci_rtl8169_deinit(&g_rtl);
    HS_PCI_TEST_CHECK(lock.depth == 0 && lock.nested_lock_errors == 0 && lock.unlock_errors == 0);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
