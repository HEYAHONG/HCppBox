#include "hs_pci_test_common.h"

static hs_common_pci_rtl8169_t g_rtl;

static uint16_t test_rtl_eeprom_read(hs_common_pci_device_t *dev, uint8_t addr)
{
    uint8_t pins = HS_COMMON_PCI_RTL8169_EEPROM_EEMODE_PRG |
                   HS_COMMON_PCI_RTL8169_EEPROM_SEL;
    uint64_t v = 0;
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 2, 0x50, 1, pins) == HS_COMMON_PCI_OK);
    for(uint32_t i = 0; i < 12u; i++)
    {
        uint8_t p = (uint8_t)(pins & ~(HS_COMMON_PCI_RTL8169_EEPROM_DIN |
                                       HS_COMMON_PCI_RTL8169_EEPROM_CLK));
        if(i >= 3u && i <= 11u)
        {
            uint32_t bit = (addr >> (11u - i)) & 1u;
            if(bit != 0)
            {
                p |= HS_COMMON_PCI_RTL8169_EEPROM_DIN;
            }
        }
        p |= HS_COMMON_PCI_RTL8169_EEPROM_CLK;
        HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 2, 0x50, 1, p) == HS_COMMON_PCI_OK);
        HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 2, 0x50, 1, &v) == HS_COMMON_PCI_OK);
        pins = (uint8_t)v;
        pins = (uint8_t)(pins & ~HS_COMMON_PCI_RTL8169_EEPROM_CLK);
        HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 2, 0x50, 1, pins) == HS_COMMON_PCI_OK);
    }
    uint16_t word = 0;
    for(uint32_t i = 0; i < 16u; i++)
    {
        uint8_t p = (uint8_t)(pins | HS_COMMON_PCI_RTL8169_EEPROM_CLK);
        HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 2, 0x50, 1, p) == HS_COMMON_PCI_OK);
        HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 2, 0x50, 1, &v) == HS_COMMON_PCI_OK);
        pins = (uint8_t)v;
        if((pins & HS_COMMON_PCI_RTL8169_EEPROM_DOU) != 0)
        {
            word |= (uint16_t)(1u << (15u - i));
        }
        pins = (uint8_t)(pins & ~HS_COMMON_PCI_RTL8169_EEPROM_CLK);
        HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 2, 0x50, 1, pins) == HS_COMMON_PCI_OK);
    }
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 2, 0x50, 1, 0) == HS_COMMON_PCI_OK);
    return word;
}

static bool run(void)
{
    hs_common_pci_rtl8169_config_t cfg;
    memset(&cfg, 0, sizeof(cfg));
    HS_PCI_TEST_CHECK(hs_common_pci_rtl8169_get_size() == sizeof(hs_common_pci_rtl8169_t));
    HS_PCI_TEST_CHECK(hs_common_pci_rtl8169_init(&g_rtl, &cfg) == HS_COMMON_PCI_OK);
    hs_common_pci_device_t *dev = hs_common_pci_rtl8169_device_get(&g_rtl);
    uint32_t v = 0;
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(dev, 0x00, 4, &v) == HS_COMMON_PCI_OK && v == 0x816810ecu);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(dev, 0x08, 4, &v) == HS_COMMON_PCI_OK && v == 0x0200000cu);
    HS_PCI_TEST_CHECK(!hs_common_pci_bar_present(dev, 0));
    HS_PCI_TEST_CHECK(hs_common_pci_bar_present(dev, 2));
    HS_PCI_TEST_CHECK(hs_common_pci_bar_size_get(dev, 2) == 0x1000);
    HS_PCI_TEST_CHECK(hs_pci_test_bar_map32(dev, 2, 0x20000000u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_pci_test_cmd_enable(dev, HS_COMMON_PCI_CMD_MEMORY | HS_COMMON_PCI_CMD_BUS_MASTER) == HS_COMMON_PCI_OK);

    uint64_t bv = 0;
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 2, 0x00, 4, &bv) == HS_COMMON_PCI_OK && bv == 0x12005452u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 2, 0x04, 4, &bv) == HS_COMMON_PCI_OK && bv == 0x00005634u);
    uint8_t mac[6];
    HS_PCI_TEST_CHECK(hs_common_pci_rtl8169_mac_get(&g_rtl, mac) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(mac[0] == 0x52 && mac[1] == 0x54 && mac[2] == 0 && mac[3] == 0x12 && mac[4] == 0x34 && mac[5] == 0x56);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 2, 0x00, 4, 0x44332211u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_rtl8169_mac_get(&g_rtl, mac) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(mac[0] == 0x11 && mac[1] == 0x22 && mac[2] == 0x33 && mac[3] == 0x44 && mac[4] == 0x34 && mac[5] == 0x56);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 2, 0x08, 4, 0xdeadbeefu) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 2, 0x08, 4, &bv) == HS_COMMON_PCI_OK && bv == 0xdeadbeefu);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 2, 0x40, 4, &bv) == HS_COMMON_PCI_OK && bv == 0x3b000700u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 2, 0x44, 2, &bv) == HS_COMMON_PCI_OK && bv == 0xe70fu);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 2, 0x44, 2, 0x1234) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 2, 0x44, 2, &bv) == HS_COMMON_PCI_OK && bv == 0x1234);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 2, 0x6c, 4, &bv) == HS_COMMON_PCI_OK && bv == 0x73u);

    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 2, 0x60, 4, 0x80010000u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 2, 0x60, 4, &bv) == HS_COMMON_PCI_OK && (bv & 0xffffu) == 0x796du);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 2, 0x60, 4, 0x80020000u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 2, 0x60, 4, &bv) == HS_COMMON_PCI_OK && (bv & 0xffffu) == 0x001cu);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 2, 0x60, 4, 0x00000140u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 2, 0x60, 4, 0x80000000u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 2, 0x60, 4, &bv) == HS_COMMON_PCI_OK && (bv & 0xffffu) == 0x0140u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 2, 0x74, 4, 0x8000000au) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 2, 0x70, 4, &bv) == HS_COMMON_PCI_OK && bv == 0x3800u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 2, 0x74, 4, &bv) == HS_COMMON_PCI_OK && bv == 0x0000000au);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 2, 0x80, 4, 0x80010000u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 2, 0x80, 4, &bv) == HS_COMMON_PCI_OK && (bv & 0xffffu) == 0x796du);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 2, 0xb0, 4, &bv) == HS_COMMON_PCI_OK && bv == 0x3800u);

    HS_PCI_TEST_CHECK(test_rtl_eeprom_read(dev, 0x00) == 0x8129u);
    HS_PCI_TEST_CHECK(test_rtl_eeprom_read(dev, 0x07) == 0x2211u);
    HS_PCI_TEST_CHECK(test_rtl_eeprom_read(dev, 0x08) == 0x4433u);
    HS_PCI_TEST_CHECK(test_rtl_eeprom_read(dev, 0x09) == 0x5634u);

    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 2, 0x3e, 2, &bv) == HS_COMMON_PCI_OK && bv == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_rtl8169_link_set(&g_rtl, false) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 2, 0x6c, 4, &bv) == HS_COMMON_PCI_OK && bv == 0x71u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 2, 0x3e, 2, &bv) == HS_COMMON_PCI_OK && (bv & HS_COMMON_PCI_RTL8169_ISR_LCG) != 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 2, 0x60, 4, 0x80010000u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 2, 0x60, 4, &bv) == HS_COMMON_PCI_OK && (bv & 0xffffu) == 0x7949u);
    HS_PCI_TEST_CHECK(hs_common_pci_rtl8169_link_set(&g_rtl, true) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 2, 0x6c, 4, &bv) == HS_COMMON_PCI_OK && bv == 0x73u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 2, 0x60, 4, 0x80010000u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 2, 0x60, 4, &bv) == HS_COMMON_PCI_OK && (bv & 0xffffu) == 0x796du);

    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 2, 0x34, 4, 0x0c000000u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 2, 0x34, 4, &bv) == HS_COMMON_PCI_OK && bv == 0x0c000000u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 2, 0x37, 1, HS_COMMON_PCI_RTL8169_CR_RST) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 2, 0x34, 4, &bv) == HS_COMMON_PCI_OK && bv == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 2, 0x44, 2, &bv) == HS_COMMON_PCI_OK && bv == 0xe70fu);
    HS_PCI_TEST_CHECK(hs_common_pci_rtl8169_mac_get(&g_rtl, mac) == HS_COMMON_PCI_OK && mac[0] == 0x11);

    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 2, 0x100, 4, &bv) == HS_COMMON_PCI_OK && bv == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 2, 0x1000, 1, &bv) == HS_COMMON_PCI_ERR_RANGE);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 2, 0x38, 8, &bv) == HS_COMMON_PCI_ERR_NOT_SUPPORTED);
    hs_common_pci_rtl8169_deinit(&g_rtl);
    hs_common_pci_rtl8169_deinit(&g_rtl);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
