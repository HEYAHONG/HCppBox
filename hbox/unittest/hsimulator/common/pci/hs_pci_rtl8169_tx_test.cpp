#include "hs_pci_test_common.h"

static hs_common_pci_rtl8169_t g_rtl;

typedef struct test_tx_state
{
    uint32_t calls;
    uint32_t fail;
    uint8_t frame[4096];
    size_t len;
} test_tx_state_t;

static test_tx_state_t g_tx;

static bool test_tx_cb(void *usr, hs_common_pci_rtl8169_t *dev,
        const uint8_t *frame, size_t len)
{
    (void)dev;
    test_tx_state_t *s = (test_tx_state_t *)usr;
    s->calls++;
    if(len <= sizeof(s->frame))
    {
        memcpy(s->frame, frame, len);
    }
    s->len = len;
    return s->fail == 0;
}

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
    memset(&g_tx, 0, sizeof(g_tx));
    hs_common_pci_rtl8169_config_t cfg;
    memset(&cfg, 0, sizeof(cfg));
    cfg.mem = hs_pci_test_mem_guest(&mem);
    cfg.tx = test_tx_cb;
    cfg.tx_usr = &g_tx;
    HS_PCI_TEST_CHECK(hs_common_pci_rtl8169_init(&g_rtl, &cfg) == HS_COMMON_PCI_OK);
    hs_common_pci_device_t *dev = hs_common_pci_rtl8169_device_get(&g_rtl);
    HS_PCI_TEST_CHECK(hs_pci_test_bar_map32(dev, 2, 0x20000000u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_pci_test_cmd_enable(dev, HS_COMMON_PCI_CMD_MEMORY | HS_COMMON_PCI_CMD_BUS_MASTER) == HS_COMMON_PCI_OK);
    uint64_t bv = 0;
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 2, 0x20, 4, 0x1000u | 0xffu) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 2, 0x20, 4, &bv) == HS_COMMON_PCI_OK && bv == 0x1000u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 2, 0x24, 4, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 2, 0x37, 1, HS_COMMON_PCI_RTL8169_CR_TE) == HS_COMMON_PCI_OK);

    memcpy(hs_pci_test_mem_buf + 0x2000, "HELLO", 5);
    test_set_desc(0x1000, HS_COMMON_PCI_RTL8169_DESC_OWN | HS_COMMON_PCI_RTL8169_DESC_EOR |
                  HS_COMMON_PCI_RTL8169_DESC_FS | HS_COMMON_PCI_RTL8169_DESC_LS | 5u, 0x2000);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 2, 0x38, 1, HS_COMMON_PCI_RTL8169_TPOLL_NPQ) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(g_tx.calls == 1 && g_tx.len == 5 && memcmp(g_tx.frame, "HELLO", 5) == 0);
    HS_PCI_TEST_CHECK(hs_pci_test_mem_read_u32(0x1000) == HS_COMMON_PCI_RTL8169_DESC_TXSTA);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 2, 0x3e, 2, &bv) == HS_COMMON_PCI_OK && (bv & HS_COMMON_PCI_RTL8169_ISR_TOK) != 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 2, 0x3e, 2, HS_COMMON_PCI_RTL8169_ISR_TOK) == HS_COMMON_PCI_OK);

    memcpy(hs_pci_test_mem_buf + 0x2100, "ABC", 3);
    memcpy(hs_pci_test_mem_buf + 0x2110, "DEF", 3);
    test_set_desc(0x1000, HS_COMMON_PCI_RTL8169_DESC_OWN | HS_COMMON_PCI_RTL8169_DESC_FS | 3u, 0x2100);
    test_set_desc(0x1010, HS_COMMON_PCI_RTL8169_DESC_OWN | HS_COMMON_PCI_RTL8169_DESC_EOR |
                  HS_COMMON_PCI_RTL8169_DESC_LS | 3u, 0x2110);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 2, 0x38, 1, HS_COMMON_PCI_RTL8169_TPOLL_HPQ) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(g_tx.calls == 2 && g_tx.len == 6 && memcmp(g_tx.frame, "ABCDEF", 6) == 0);
    HS_PCI_TEST_CHECK(hs_pci_test_mem_read_u32(0x1000) == HS_COMMON_PCI_RTL8169_DESC_FS);
    HS_PCI_TEST_CHECK(hs_pci_test_mem_read_u32(0x1010) == (HS_COMMON_PCI_RTL8169_DESC_EOR | HS_COMMON_PCI_RTL8169_DESC_LS));
    HS_PCI_TEST_CHECK(g_rtl.tx_ring.index == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 2, 0x3e, 2, HS_COMMON_PCI_RTL8169_ISR_TOK) == HS_COMMON_PCI_OK);

    memcpy(hs_pci_test_mem_buf + 0x2120, "X", 1);
    test_set_desc(0x1000, HS_COMMON_PCI_RTL8169_DESC_OWN | HS_COMMON_PCI_RTL8169_DESC_EOR |
                  HS_COMMON_PCI_RTL8169_DESC_FS | HS_COMMON_PCI_RTL8169_DESC_LS | 1u, 0x2120);
    g_tx.fail = 1;
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 2, 0x38, 1, HS_COMMON_PCI_RTL8169_TPOLL_NPQ) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(g_tx.calls == 3);
    HS_PCI_TEST_CHECK((hs_pci_test_mem_read_u32(0x1000) & HS_COMMON_PCI_RTL8169_DESC_OWN) == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 2, 0x3e, 2, &bv) == HS_COMMON_PCI_OK && (bv & HS_COMMON_PCI_RTL8169_ISR_TER) != 0);
    g_tx.fail = 0;
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 2, 0x3e, 2, HS_COMMON_PCI_RTL8169_ISR_TER) == HS_COMMON_PCI_OK);

    test_set_desc(0x1000, HS_COMMON_PCI_RTL8169_DESC_OWN | HS_COMMON_PCI_RTL8169_DESC_EOR |
                  HS_COMMON_PCI_RTL8169_DESC_LS | 1u, 0x2120);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 2, 0x38, 1, HS_COMMON_PCI_RTL8169_TPOLL_NPQ) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 2, 0x3e, 2, &bv) == HS_COMMON_PCI_OK && (bv & HS_COMMON_PCI_RTL8169_ISR_TER) != 0);
    HS_PCI_TEST_CHECK((hs_pci_test_mem_read_u32(0x1000) & HS_COMMON_PCI_RTL8169_DESC_OWN) == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 2, 0x3e, 2, HS_COMMON_PCI_RTL8169_ISR_TER) == HS_COMMON_PCI_OK);

    test_set_desc(0x1000, HS_COMMON_PCI_RTL8169_DESC_OWN | HS_COMMON_PCI_RTL8169_DESC_EOR |
                  HS_COMMON_PCI_RTL8169_DESC_FS | HS_COMMON_PCI_RTL8169_DESC_LS | 3000u, 0x2120);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 2, 0x38, 1, HS_COMMON_PCI_RTL8169_TPOLL_NPQ) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 2, 0x3e, 2, &bv) == HS_COMMON_PCI_OK && (bv & HS_COMMON_PCI_RTL8169_ISR_TER) != 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 2, 0x3e, 2, HS_COMMON_PCI_RTL8169_ISR_TER) == HS_COMMON_PCI_OK);

    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 2, 0x37, 1, 0) == HS_COMMON_PCI_OK);
    uint32_t calls_before = g_tx.calls;
    test_set_desc(0x1000, HS_COMMON_PCI_RTL8169_DESC_OWN | HS_COMMON_PCI_RTL8169_DESC_EOR |
                  HS_COMMON_PCI_RTL8169_DESC_FS | HS_COMMON_PCI_RTL8169_DESC_LS | 1u, 0x2120);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 2, 0x38, 1, HS_COMMON_PCI_RTL8169_TPOLL_NPQ) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(g_tx.calls == calls_before);
    HS_PCI_TEST_CHECK((hs_pci_test_mem_read_u32(0x1000) & HS_COMMON_PCI_RTL8169_DESC_OWN) != 0);
    hs_common_pci_rtl8169_deinit(&g_rtl);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
