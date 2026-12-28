#include "hs_pci_virtio_test_common.h"

static hs_common_virtio_device_t g_vdev;
static hs_common_pci_virtio_t g_pdev;

static bool run(void)
{
    HS_PCI_TEST_CHECK(hs_pci_virtio_test_device_init(&g_vdev,
            HS_COMMON_VIRTIO_MMIO_VERSION_2, NULL) == HS_COMMON_VIRTIO_OK);
    hs_pci_test_mem_t mem;
    hs_pci_test_mem_init(&mem);
    hs_common_pci_virtio_config_t cfg;
    memset(&cfg, 0, sizeof(cfg));
    cfg.vdev = &g_vdev;
    cfg.msi_enable = 0;
    cfg.transport_version = HS_COMMON_VIRTIO_MMIO_VERSION_2;
    HS_PCI_TEST_CHECK(hs_common_pci_virtio_get_size() == sizeof(hs_common_pci_virtio_t));
    HS_PCI_TEST_CHECK(hs_common_pci_virtio_init(&g_pdev, &cfg) == HS_COMMON_PCI_OK);
    hs_common_pci_device_t *dev = hs_common_pci_virtio_device_get(&g_pdev);
    uint32_t v = 0;
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(dev, 0x00, 4, &v) == HS_COMMON_PCI_OK && v == 0x10411af4u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(dev, 0x08, 4, &v) == HS_COMMON_PCI_OK && v == 0x02000001u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(dev, 0x06, 2, &v) == HS_COMMON_PCI_OK && (v & HS_COMMON_PCI_STATUS_CAP_LIST) != 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(dev, 0x34, 1, &v) == HS_COMMON_PCI_OK && v == 0x40);
    uint8_t cap = 0;
    HS_PCI_TEST_CHECK(hs_common_pci_device_cap_find(dev, HS_COMMON_PCI_CAP_ID_VENDOR, &cap) == HS_COMMON_PCI_OK && cap == 0x40);
    static const uint8_t expect_type[4] = {1, 2, 3, 4};
    static const uint32_t expect_off[4] = {0x0000, 0x3000, 0x1000, 0x2000};
    static const uint32_t expect_len[4] = {0x40, 0x1000, 1, 16};
    uint32_t cur = 0x40;
    for(uint32_t i = 0; i < 4; i++)
    {
        HS_PCI_TEST_CHECK(g_pdev.ep.dev.config[cur + 2] == 16);
        HS_PCI_TEST_CHECK(g_pdev.ep.dev.config[cur + 3] == expect_type[i]);
        HS_PCI_TEST_CHECK(g_pdev.ep.dev.config[cur + 4] == 0);
        HS_PCI_TEST_CHECK(hs_common_pci_load_le32(&g_pdev.ep.dev.config[cur + 8]) == expect_off[i]);
        HS_PCI_TEST_CHECK(hs_common_pci_load_le32(&g_pdev.ep.dev.config[cur + 12]) == expect_len[i]);
        uint8_t next = g_pdev.ep.dev.config[cur + 1];
        if(i < 3)
        {
            HS_PCI_TEST_CHECK(next == cur + 16);
            cur = next;
        }
        else
        {
            HS_PCI_TEST_CHECK(next == 0);
        }
    }
    HS_PCI_TEST_CHECK(hs_common_pci_bar_present(dev, 0));
    HS_PCI_TEST_CHECK(hs_common_pci_bar_size_get(dev, 0) == HS_COMMON_PCI_VIRTIO_BAR0_SIZE);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(dev, 0x10, 4, 0xffffffffu) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_read(dev, 0x10, 4, &v) == HS_COMMON_PCI_OK && v == 0xffffc000u);
    HS_PCI_TEST_CHECK(hs_pci_test_bar_map32(dev, 0, 0x20000000u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_pci_test_cmd_enable(dev, HS_COMMON_PCI_CMD_MEMORY | HS_COMMON_PCI_CMD_BUS_MASTER) == HS_COMMON_PCI_OK);

    uint64_t bv = 0;
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x00, 4, &bv) == HS_COMMON_PCI_OK && bv == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x00, 4, 1) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x04, 4, &bv) == HS_COMMON_PCI_OK && bv == 1);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x00, 4, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x04, 4, &bv) == HS_COMMON_PCI_OK && bv == 1);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x12, 2, &bv) == HS_COMMON_PCI_OK && bv == 1);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x14, 1, &bv) == HS_COMMON_PCI_OK && bv == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x14, 1, 1) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x14, 1, &bv) == HS_COMMON_PCI_OK && bv == 1);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x14, 1, 3) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x14, 1, &bv) == HS_COMMON_PCI_OK && bv == 3);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x08, 4, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x0c, 4, 1) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x0c, 4, &bv) == HS_COMMON_PCI_OK && bv == 1);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x15, 1, &bv) == HS_COMMON_PCI_OK && bv == 0);

    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x2000, 4, &bv) == HS_COMMON_PCI_OK && bv == 0x53525150u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x2002, 2, 0xabcd) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x2000, 4, &bv) == HS_COMMON_PCI_OK && bv == 0xabcd5150u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x2000, 1, &bv) == HS_COMMON_PCI_OK && bv == 0x50);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x3000, 2, &bv) == HS_COMMON_PCI_OK && bv == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x1000, 1, &bv) == HS_COMMON_PCI_OK && bv == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x2000, 8, &bv) == HS_COMMON_PCI_ERR_NOT_SUPPORTED);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x3000, 1, &bv) == HS_COMMON_PCI_ERR_NOT_SUPPORTED);
    HS_PCI_TEST_CHECK(hs_pci_virtio_test_state.config_read_calls >= 3);
    HS_PCI_TEST_CHECK(hs_pci_virtio_test_state.config_write_calls == 1);
    HS_PCI_TEST_CHECK(hs_common_pci_load_le32(&hs_pci_virtio_test_state.config[0]) == 0xabcd5150u);

    hs_common_pci_virtio_deinit(&g_pdev);
    hs_common_pci_virtio_deinit(&g_pdev);
    HS_PCI_TEST_CHECK(g_vdev.flags.transport_bound == 0);
    HS_PCI_TEST_CHECK(g_vdev.irq == NULL);
    HS_PCI_TEST_CHECK(g_vdev.flags.initialized != 0);
    hs_common_virtio_device_deinit(&g_vdev);

    HS_PCI_TEST_CHECK(hs_pci_virtio_test_device_init(&g_vdev,
            HS_COMMON_VIRTIO_MMIO_VERSION_3, NULL) == HS_COMMON_VIRTIO_OK);
    memset(&cfg, 0, sizeof(cfg));
    cfg.vdev = &g_vdev;
    HS_PCI_TEST_CHECK(hs_common_pci_virtio_init(&g_pdev, &cfg) == HS_COMMON_PCI_OK);
    hs_common_pci_virtio_deinit(&g_pdev);
    hs_common_virtio_device_deinit(&g_vdev);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
