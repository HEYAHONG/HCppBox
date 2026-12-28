#include "hs_pci_virtio_test_common.h"

static hs_common_virtio_device_t g_vdev;
static hs_common_pci_virtio_t g_pdev;

static bool setup_pci(uint32_t version)
{
    hs_pci_test_mem_t mem;
    hs_pci_test_mem_init(&mem);
    g_vdev.mem = hs_pci_virtio_test_vmem();
    hs_common_pci_virtio_config_t cfg;
    memset(&cfg, 0, sizeof(cfg));
    cfg.vdev = &g_vdev;
    cfg.transport_version = version;
    HS_PCI_TEST_CHECK(hs_common_pci_virtio_init(&g_pdev, &cfg) == HS_COMMON_PCI_OK);
    hs_common_pci_device_t *dev = hs_common_pci_virtio_device_get(&g_pdev);
    HS_PCI_TEST_CHECK(hs_pci_test_bar_map32(dev, 0, 0x20000000u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_pci_test_cmd_enable(dev, HS_COMMON_PCI_CMD_MEMORY | HS_COMMON_PCI_CMD_BUS_MASTER) == HS_COMMON_PCI_OK);
    return true;
}

static bool setup_queue(hs_common_pci_device_t *dev)
{
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x16, 2, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x18, 2, 8) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x20, 8, 0x1000) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x28, 8, 0x2000) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x30, 8, 0x3000) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x1c, 2, 1) == HS_COMMON_PCI_OK);
    return true;
}

static bool negotiate_features(hs_common_pci_device_t *dev, uint32_t word1_extra)
{
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x08, 4, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x0c, 4, 1) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x08, 4, 1) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x0c, 4, 1u | word1_extra) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x14, 1, 1) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x14, 1, 3) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x14, 1, 0x0b) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x14, 1, 0x0f) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(g_vdev.flags.features_ok != 0);
    return true;
}

static bool run(void)
{
    /* version 2 未协商 F_RING_RESET 时 queue_reset 读写均忽略 */
    HS_PCI_TEST_CHECK(hs_pci_virtio_test_device_init(&g_vdev,
            HS_COMMON_VIRTIO_MMIO_VERSION_2, NULL) == HS_COMMON_VIRTIO_OK);
    HS_PCI_TEST_CHECK(setup_pci(HS_COMMON_VIRTIO_MMIO_VERSION_2));
    hs_common_pci_device_t *dev = hs_common_pci_virtio_device_get(&g_pdev);
    HS_PCI_TEST_CHECK(negotiate_features(dev, 0));
    HS_PCI_TEST_CHECK(setup_queue(dev));
    HS_PCI_TEST_CHECK(g_vdev.queues[0].flags.ready != 0);
    uint64_t bv = 0;
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x38, 2, &bv) == HS_COMMON_PCI_OK && bv == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x38, 2, 1) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(g_vdev.queues[0].flags.ready != 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x38, 2, &bv) == HS_COMMON_PCI_OK && bv == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x1c, 2, &bv) == HS_COMMON_PCI_OK && bv == 1);
    hs_common_pci_virtio_deinit(&g_pdev);
    hs_common_virtio_device_deinit(&g_vdev);

    /* version 3 协商 F_RING_RESET 后延迟队列复位由通用 device_loop 推进 */
    hs_pci_virtio_test_add_feature(HS_COMMON_VIRTIO_F_RING_RESET);
    HS_PCI_TEST_CHECK(hs_pci_virtio_test_device_init(&g_vdev,
            HS_COMMON_VIRTIO_MMIO_VERSION_3, NULL) == HS_COMMON_VIRTIO_OK);
    HS_PCI_TEST_CHECK(setup_pci(HS_COMMON_VIRTIO_MMIO_VERSION_3));
    dev = hs_common_pci_virtio_device_get(&g_pdev);
    HS_PCI_TEST_CHECK(negotiate_features(dev, 1u << (HS_COMMON_VIRTIO_F_RING_RESET - 32u)));
    HS_PCI_TEST_CHECK(setup_queue(dev));
    HS_PCI_TEST_CHECK(g_vdev.queues[0].flags.ready != 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x38, 2, 1) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(g_vdev.queues[0].flags.resetting != 0);
    HS_PCI_TEST_CHECK(g_vdev.queues[0].flags.ready == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x38, 2, &bv) == HS_COMMON_PCI_OK && bv == 1);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x18, 2, 4) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(g_vdev.queues[0].size == 8);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x20, 8, 0x9000) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(g_vdev.queues[0].desc_addr == 0x1000);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x1c, 2, 1) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(g_vdev.queues[0].flags.ready == 0);
    HS_PCI_TEST_CHECK(hs_pci_virtio_test_state.loop_calls == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_loop(dev) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_pci_virtio_test_state.loop_calls == 1);
    HS_PCI_TEST_CHECK(g_vdev.queues[0].flags.resetting == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x38, 2, &bv) == HS_COMMON_PCI_OK && bv == 0);
    HS_PCI_TEST_CHECK(setup_queue(dev));
    HS_PCI_TEST_CHECK(g_vdev.queues[0].flags.ready != 0);

    /* version 3 写 STATUS=0 触发延迟复位，复位挂起期间 common 配置写被阻止 */
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x14, 1, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(g_vdev.flags.resetting != 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x16, 2, 1) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(g_pdev.mmio.queue_sel == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x14, 1, &bv) == HS_COMMON_PCI_OK && bv != 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_loop(dev) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(g_vdev.flags.resetting == 0);
    HS_PCI_TEST_CHECK(g_vdev.status == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x14, 1, &bv) == HS_COMMON_PCI_OK && bv == 0);
    HS_PCI_TEST_CHECK(hs_pci_virtio_test_state.loop_calls == 1);
    hs_common_pci_virtio_deinit(&g_pdev);
    HS_PCI_TEST_CHECK(g_vdev.flags.transport_bound == 0);
    hs_common_virtio_device_deinit(&g_vdev);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
