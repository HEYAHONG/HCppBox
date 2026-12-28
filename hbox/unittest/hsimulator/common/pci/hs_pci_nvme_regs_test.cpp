#include "hs_pci_nvme_test_common.h"

static uint8_t g_backend_buf[512u * 512u];
static hs_common_pci_nvme_t g_nvme;

static bool run(void)
{
    hs_pci_test_mem_t mem;
    hs_pci_test_mem_init(&mem);
    hs_pci_test_lock_t lock;
    hs_pci_test_lock_init(&lock);
    hs_pci_test_intx_t intx;
    hs_pci_test_intx_init(&intx, &lock);
    hs_common_pci_nvme_backend_t backend;
    hs_pci_nvme_test_backend_state_t bstate;
    hs_pci_nvme_test_backend_init(&backend, &bstate, g_backend_buf, 512);
    hs_common_pci_nvme_config_t cfg;
    memset(&cfg, 0, sizeof(cfg));
    cfg.mem = hs_pci_test_mem_guest(&mem);
    cfg.lock = hs_pci_test_lock_get(&lock);
    cfg.intx = hs_pci_test_intx_cb;
    cfg.intx_usr = &intx;
    cfg.backend = &backend;
    HS_PCI_TEST_CHECK(hs_common_pci_nvme_get_size() == sizeof(hs_common_pci_nvme_t));
    HS_PCI_TEST_CHECK(hs_common_pci_nvme_init(&g_nvme, &cfg) == HS_COMMON_PCI_OK);
    hs_common_pci_device_t *dev = hs_common_pci_nvme_device_get(&g_nvme);
    uint8_t cap = 0;
    HS_PCI_TEST_CHECK(hs_common_pci_device_cap_find(dev, HS_COMMON_PCI_CAP_ID_PCIE, &cap) == HS_COMMON_PCI_OK);
    uint32_t v = 0;
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(dev, 0x00, 4, &v) == HS_COMMON_PCI_OK && v == 0x00101b36u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(dev, 0x08, 4, &v) == HS_COMMON_PCI_OK && v == 0x01080201u);
    HS_PCI_TEST_CHECK(hs_common_pci_bar_present(dev, 0) && hs_common_pci_bar_present(dev, 1));
    HS_PCI_TEST_CHECK(hs_common_pci_bar_size_get(dev, 0) == 0x4000);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(dev, 0x10, 4, 0xffffffffu) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(dev, 0x10, 4, &v) == HS_COMMON_PCI_OK && v == 0xffffc004u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(dev, 0x14, 4, 0xffffffffu) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(dev, 0x14, 4, &v) == HS_COMMON_PCI_OK && v == 0xffffffffu);
    HS_PCI_TEST_CHECK(hs_pci_test_bar_map64(dev, 0, 0x40000000ull) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_bar_addr_get(dev, 0) == 0x40000000ull);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(dev, 0x10, 4, &v) == HS_COMMON_PCI_OK && v == 0x40000004u);
    HS_PCI_TEST_CHECK(hs_pci_test_cmd_enable(dev, HS_COMMON_PCI_CMD_MEMORY | HS_COMMON_PCI_CMD_BUS_MASTER) == HS_COMMON_PCI_OK);

    uint64_t bv = 0;
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x00, 8, &bv) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(bv == 0x000000201401003full);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x08, 4, &bv) == HS_COMMON_PCI_OK && bv == 0x00010400u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x00, 2, &bv) == HS_COMMON_PCI_ERR_NOT_SUPPORTED);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x08, 8, &bv) == HS_COMMON_PCI_ERR_NOT_SUPPORTED);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x100, 4, &bv) == HS_COMMON_PCI_OK && bv == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x1000, 4, &bv) == HS_COMMON_PCI_OK && bv == 0);

    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x14, 4, 0x00000001u | HS_COMMON_PCI_NVME_CC_AMS_MASK) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x1c, 4, &bv) == HS_COMMON_PCI_OK && bv == 0x2u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x14, 4, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x1c, 4, &bv) == HS_COMMON_PCI_OK && bv == 0);

    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x24, 4, 0x00010001u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x28, 4, 0x12345678u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x2c, 4, 0x00000001u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x28, 8, &bv) == HS_COMMON_PCI_OK && bv == 0x0000000112345000ull);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x28, 8, 0x0000000000001000ull) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x30, 8, 0x0000000000002000ull) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x24, 4, &bv) == HS_COMMON_PCI_OK && bv == 0x00010001u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x30, 8, &bv) == HS_COMMON_PCI_OK && bv == 0x2000ull);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x14, 4, 0x00460001u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x14, 4, &bv) == HS_COMMON_PCI_OK && bv == 0x00460001u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x1c, 4, &bv) == HS_COMMON_PCI_OK && bv == 0x1u);

    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x14, 4, 0x0000e001u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x14, 4, &bv) == HS_COMMON_PCI_OK && bv == 0x00460001u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x14, 4, 0x00008001u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x1c, 4, &bv) == HS_COMMON_PCI_OK && bv == 0x9u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x14, 4, 0x00460001u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x1c, 4, &bv) == HS_COMMON_PCI_OK && bv == 0x1u);

    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x0c, 4, 0x3u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x0c, 4, &bv) == HS_COMMON_PCI_OK && bv == 0x3u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x10, 4, &bv) == HS_COMMON_PCI_OK && bv == 0x3u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x10, 4, 0x1u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x0c, 4, &bv) == HS_COMMON_PCI_OK && bv == 0x2u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x10, 4, 0x2u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x0c, 4, &bv) == HS_COMMON_PCI_OK && bv == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x1008, 4, 1) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_nvme_loop(&g_nvme) == HS_COMMON_PCI_OK);

    HS_PCI_TEST_CHECK(hs_common_pci_device_reset(dev) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_pci_test_cmd_enable(dev, HS_COMMON_PCI_CMD_MEMORY | HS_COMMON_PCI_CMD_BUS_MASTER) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x14, 4, &bv) == HS_COMMON_PCI_OK && bv == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x1c, 4, &bv) == HS_COMMON_PCI_OK && bv == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x24, 4, &bv) == HS_COMMON_PCI_OK && bv == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x28, 8, &bv) == HS_COMMON_PCI_OK && bv == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x30, 8, &bv) == HS_COMMON_PCI_OK && bv == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x0c, 4, &bv) == HS_COMMON_PCI_OK && bv == 0);
    hs_common_pci_nvme_deinit(&g_nvme);
    hs_common_pci_nvme_deinit(&g_nvme);
    HS_PCI_TEST_CHECK(lock.depth == 0 && lock.nested_lock_errors == 0 && lock.unlock_errors == 0);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
