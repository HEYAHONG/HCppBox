#include "hs_pci_virtio_test_common.h"

static hs_common_virtio_device_t g_vdev;
static hs_common_pci_virtio_t g_pdev;

static bool run(void)
{
    hs_pci_virtio_test_add_feature(HS_COMMON_VIRTIO_F_NOTIFICATION_DATA);
    HS_PCI_TEST_CHECK(hs_pci_virtio_test_device_init(&g_vdev,
            HS_COMMON_VIRTIO_MMIO_VERSION_2, NULL) == HS_COMMON_VIRTIO_OK);
    hs_pci_test_mem_t mem;
    hs_pci_test_mem_init(&mem);
    g_vdev.mem = hs_pci_virtio_test_vmem();
    hs_common_pci_virtio_config_t cfg;
    memset(&cfg, 0, sizeof(cfg));
    cfg.vdev = &g_vdev;
    cfg.transport_version = HS_COMMON_VIRTIO_MMIO_VERSION_2;
    HS_PCI_TEST_CHECK(hs_common_pci_virtio_init(&g_pdev, &cfg) == HS_COMMON_PCI_OK);
    hs_common_pci_device_t *dev = hs_common_pci_virtio_device_get(&g_pdev);
    HS_PCI_TEST_CHECK(hs_pci_test_bar_map32(dev, 0, 0x20000000u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_pci_test_cmd_enable(dev, HS_COMMON_PCI_CMD_MEMORY | HS_COMMON_PCI_CMD_BUS_MASTER) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x08, 4, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x0c, 4, 1) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x08, 4, 1) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x0c, 4,
            1u | (1u << (HS_COMMON_VIRTIO_F_NOTIFICATION_DATA - 32u))) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x14, 1, 1) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x14, 1, 3) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x14, 1, 0x0b) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x14, 1, 0x0f) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x16, 2, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x18, 2, 8) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x20, 8, 0x1000) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x28, 8, 0x2000) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x30, 8, 0x3000) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x1c, 2, 1) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(g_vdev.queues[0].flags.ready != 0);

    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x3000, 2, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_pci_virtio_test_state.notify_calls == 1);
    HS_PCI_TEST_CHECK(hs_pci_virtio_test_state.last_notify_vq_index == 0);
    HS_PCI_TEST_CHECK(hs_pci_virtio_test_state.last_notify_next_off == 0);
    HS_PCI_TEST_CHECK(hs_pci_virtio_test_state.last_notify_next_wrap == 0);

    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x3000, 4, 0x00010001u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_pci_virtio_test_state.notify_calls == 1);
    uint32_t raw = (1u << 31) | (0x1234u << 16) | 0u;
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x3000, 4, raw) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_pci_virtio_test_state.notify_calls == 2);
    HS_PCI_TEST_CHECK(hs_pci_virtio_test_state.last_notify_vq_index == 0);
    HS_PCI_TEST_CHECK(hs_pci_virtio_test_state.last_notify_next_off == 0x1234u);
    HS_PCI_TEST_CHECK(hs_pci_virtio_test_state.last_notify_next_wrap == 1);

    hs_common_pci_virtio_deinit(&g_pdev);
    hs_common_virtio_device_deinit(&g_vdev);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
