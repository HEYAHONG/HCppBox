#include "hs_pci_test_common.h"

static hs_common_pci_ac97_t g_ac97;

static bool run(void)
{
    hs_pci_test_lock_t lock;
    hs_pci_test_lock_init(&lock);
    hs_pci_test_intx_t intx;
    hs_pci_test_intx_init(&intx, &lock);
    hs_common_pci_ac97_config_t cfg;
    memset(&cfg, 0, sizeof(cfg));
    cfg.lock = hs_pci_test_lock_get(&lock);
    cfg.intx = hs_pci_test_intx_cb;
    cfg.intx_usr = &intx;
    HS_PCI_TEST_CHECK(hs_common_pci_ac97_get_size() == sizeof(hs_common_pci_ac97_t));
    HS_PCI_TEST_CHECK(hs_common_pci_ac97_init(&g_ac97, &cfg) == HS_COMMON_PCI_OK);
    hs_common_pci_device_t *dev = hs_common_pci_ac97_device_get(&g_ac97);
    uint32_t v = 0;
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(dev, 0x00, 4, &v) == HS_COMMON_PCI_OK && v == 0x24158086u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(dev, 0x08, 4, &v) == HS_COMMON_PCI_OK && v == 0x04010001u);
    HS_PCI_TEST_CHECK(hs_common_pci_bar_present(dev, 0) && hs_common_pci_bar_present(dev, 1));
    HS_PCI_TEST_CHECK(hs_common_pci_bar_size_get(dev, 0) == 0x100);
    HS_PCI_TEST_CHECK(hs_common_pci_bar_size_get(dev, 1) == 0x40);
    HS_PCI_TEST_CHECK(hs_pci_test_bar_map32(dev, 0, 0x20000000u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_pci_test_bar_map32(dev, 1, 0x30000000u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_pci_test_cmd_enable(dev, HS_COMMON_PCI_CMD_MEMORY | HS_COMMON_PCI_CMD_BUS_MASTER) == HS_COMMON_PCI_OK);

    uint64_t bv = 0;
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x7c, 2, &bv) == HS_COMMON_PCI_OK && bv == 0x8384u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x7e, 2, &bv) == HS_COMMON_PCI_OK && bv == 0x7600u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x28, 2, &bv) == HS_COMMON_PCI_OK && bv == 0x0809u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x2a, 2, &bv) == HS_COMMON_PCI_OK && bv == 0x0009u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x2c, 2, &bv) == HS_COMMON_PCI_OK && bv == 0xbb80u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x02, 2, &bv) == HS_COMMON_PCI_OK && bv == 0x8000u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x18, 2, &bv) == HS_COMMON_PCI_OK && bv == 0x8808u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x02, 2, 0x1234u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x02, 2, &bv) == HS_COMMON_PCI_OK && bv == 0x1234u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x7c, 2, 0xffffu) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x7c, 2, &bv) == HS_COMMON_PCI_OK && bv == 0x8384u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x2c, 2, 44100) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x2c, 2, &bv) == HS_COMMON_PCI_OK && bv == 44100u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x00, 2, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x02, 2, &bv) == HS_COMMON_PCI_OK && bv == 0x8000u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x2c, 2, &bv) == HS_COMMON_PCI_OK && bv == 0xbb80u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x02, 1, &bv) == HS_COMMON_PCI_ERR_NOT_SUPPORTED);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x00, 4, &bv) == HS_COMMON_PCI_ERR_NOT_SUPPORTED);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x03, 2, &bv) == HS_COMMON_PCI_ERR_ALIGN);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x80, 2, &bv) == HS_COMMON_PCI_ERR_NOT_SUPPORTED);

    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 1, 0x10, 4, &bv) == HS_COMMON_PCI_OK && bv == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 1, 0x16, 2, &bv) == HS_COMMON_PCI_OK && bv == 1);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 1, 0x1b, 1, &bv) == HS_COMMON_PCI_OK && bv == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 1, 0x15, 1, 0x25) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 1, 0x15, 1, &bv) == HS_COMMON_PCI_OK && bv == 0x05);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 1, 0x10, 4, 0x12345679u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 1, 0x10, 4, &bv) == HS_COMMON_PCI_OK && bv == 0x12345678u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 1, 0x1b, 1, HS_COMMON_PCI_AC97_CR_RPBM | HS_COMMON_PCI_AC97_CR_IOCE) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 1, 0x16, 2, &bv) == HS_COMMON_PCI_OK && (bv & HS_COMMON_PCI_AC97_SR_DCH) == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 1, 0x1b, 1, HS_COMMON_PCI_AC97_CR_RR) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 1, 0x10, 4, &bv) == HS_COMMON_PCI_OK && bv == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 1, 0x15, 1, &bv) == HS_COMMON_PCI_OK && bv == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 1, 0x16, 2, &bv) == HS_COMMON_PCI_OK && (bv & HS_COMMON_PCI_AC97_SR_DCH) != 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 1, 0x2c, 4, 0x21u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 1, 0x2c, 4, &bv) == HS_COMMON_PCI_OK && bv == 0x21u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 1, 0x30, 4, HS_COMMON_PCI_AC97_GS_MD3 | HS_COMMON_PCI_AC97_GS_AD3) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 1, 0x30, 4, &bv) == HS_COMMON_PCI_OK &&
            bv == (HS_COMMON_PCI_AC97_GS_S0CR | HS_COMMON_PCI_AC97_GS_MD3 | HS_COMMON_PCI_AC97_GS_AD3));
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 1, 0x30, 1, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 1, 0x30, 4, &bv) == HS_COMMON_PCI_OK &&
            (bv & (HS_COMMON_PCI_AC97_GS_MD3 | HS_COMMON_PCI_AC97_GS_AD3)) ==
            (HS_COMMON_PCI_AC97_GS_MD3 | HS_COMMON_PCI_AC97_GS_AD3));
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 1, 0x30, 4, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 1, 0x30, 4, &bv) == HS_COMMON_PCI_OK &&
            (bv & (HS_COMMON_PCI_AC97_GS_MD3 | HS_COMMON_PCI_AC97_GS_AD3)) == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x02, 2, &bv) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 1, 0x34, 4, &bv) == HS_COMMON_PCI_OK && bv == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 1, 0x34, 4, &bv) == HS_COMMON_PCI_OK && bv == 1);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 1, 0x34, 4, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 1, 0x34, 1, &bv) == HS_COMMON_PCI_OK && bv == 1);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x02, 2, &bv) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 1, 0x34, 4, &bv) == HS_COMMON_PCI_OK && bv == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 1, 0x00, 8, &bv) == HS_COMMON_PCI_ERR_NOT_SUPPORTED);

    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x02, 2, 0xffffu) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x02, 2, &bv) == HS_COMMON_PCI_OK && bv == 0xbf3fu);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x18, 2, 0xffffu) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x18, 2, &bv) == HS_COMMON_PCI_OK && bv == 0x9f1fu);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x1a, 2, 0xffffu) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x1a, 2, &bv) == HS_COMMON_PCI_OK && bv == 0x0707u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x2a, 2, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x2c, 2, 44100) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x2c, 2, &bv) == HS_COMMON_PCI_OK && bv == 48000u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x2a, 2, HS_COMMON_PCI_AC97_EACS_VRA | HS_COMMON_PCI_AC97_EACS_VRM) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x2c, 2, 44100) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x2c, 2, &bv) == HS_COMMON_PCI_OK && bv == 44100u);

    HS_PCI_TEST_CHECK(hs_common_pci_device_reset(dev) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_pci_test_cmd_enable(dev, HS_COMMON_PCI_CMD_MEMORY | HS_COMMON_PCI_CMD_BUS_MASTER) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x02, 2, &bv) == HS_COMMON_PCI_OK && bv == 0x8000u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 1, 0x10, 4, &bv) == HS_COMMON_PCI_OK && bv == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 1, 0x2c, 4, &bv) == HS_COMMON_PCI_OK && bv == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 1, 0x30, 4, &bv) == HS_COMMON_PCI_OK &&
            (bv & (HS_COMMON_PCI_AC97_GS_MD3 | HS_COMMON_PCI_AC97_GS_AD3)) == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 1, 0x34, 4, &bv) == HS_COMMON_PCI_OK && bv == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 1, 0x16, 2, &bv) == HS_COMMON_PCI_OK && (bv & HS_COMMON_PCI_AC97_SR_DCH) != 0);
    HS_PCI_TEST_CHECK(hs_common_pci_ac97_loop(&g_ac97) == HS_COMMON_PCI_OK);
    hs_common_pci_ac97_deinit(&g_ac97);
    hs_common_pci_ac97_deinit(&g_ac97);
    HS_PCI_TEST_CHECK(lock.depth == 0 && lock.nested_lock_errors == 0 && lock.unlock_errors == 0);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
