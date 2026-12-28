#include "hs_pci_virtio_test_common.h"

static hs_common_virtio_device_t g_vdev;
static hs_common_pci_virtio_t g_pdev;

static bool run(void)
{
    hs_pci_test_lock_t lock_vdev;
    hs_pci_test_lock_init(&lock_vdev);
    hs_pci_test_lock_t lock_pci;
    hs_pci_test_lock_init(&lock_pci);
    hs_common_virtio_lock_t vlock;
    vlock.lock = hs_pci_virtio_test_vlock_cb;
    vlock.unlock = hs_pci_virtio_test_vunlock_cb;
    vlock.usr = &lock_vdev;
    HS_PCI_TEST_CHECK(hs_pci_virtio_test_device_init(&g_vdev,
            HS_COMMON_VIRTIO_MMIO_VERSION_2, &vlock) == HS_COMMON_VIRTIO_OK);
    hs_pci_test_mem_t mem;
    hs_pci_test_mem_init(&mem);
    g_vdev.mem = hs_pci_virtio_test_vmem();
    hs_pci_test_intx_t intx;
    hs_pci_test_intx_init(&intx, &lock_pci);
    hs_pci_test_msi_t msi;
    hs_pci_test_msi_init(&msi);
    hs_common_pci_virtio_config_t cfg;
    memset(&cfg, 0, sizeof(cfg));
    cfg.vdev = &g_vdev;
    cfg.lock = hs_pci_test_lock_get(&lock_pci);
    cfg.intx = hs_pci_test_intx_cb;
    cfg.intx_usr = &intx;
    cfg.msi_send = hs_pci_test_msi_cb;
    cfg.msi_usr = &msi;
    cfg.msi_enable = 1;
    cfg.transport_version = HS_COMMON_VIRTIO_MMIO_VERSION_2;
    HS_PCI_TEST_CHECK(hs_common_pci_virtio_init(&g_pdev, &cfg) == HS_COMMON_PCI_OK);
    hs_common_pci_device_t *dev = hs_common_pci_virtio_device_get(&g_pdev);
    uint8_t msi_off = 0;
    HS_PCI_TEST_CHECK(hs_common_pci_device_cap_find(dev, HS_COMMON_PCI_CAP_ID_MSI, &msi_off) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_pci_test_bar_map32(dev, 0, 0x20000000u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_pci_test_cmd_enable(dev, HS_COMMON_PCI_CMD_MEMORY | HS_COMMON_PCI_CMD_BUS_MASTER) == HS_COMMON_PCI_OK);
    uint64_t bv = 0;

    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x00, 4, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x04, 4, &bv) == HS_COMMON_PCI_OK && bv == 1);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x00, 4, 1) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x04, 4, &bv) == HS_COMMON_PCI_OK && bv == 1);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x08, 4, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x0c, 4, 1) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x08, 4, 1) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x0c, 4, 1) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x14, 1, 1) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x14, 1, 3) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x14, 1, 0x0b) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x14, 1, &bv) == HS_COMMON_PCI_OK && bv == 0x0b);
    HS_PCI_TEST_CHECK(g_vdev.flags.features_ok != 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x14, 1, 0x0f) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x14, 1, &bv) == HS_COMMON_PCI_OK && bv == 0x0f);

    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x16, 2, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x18, 2, &bv) == HS_COMMON_PCI_OK && bv == 8);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x18, 2, 4) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x18, 2, &bv) == HS_COMMON_PCI_OK && bv == 4);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x20, 8, 0x1000) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x28, 8, 0x2000) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x30, 8, 0x3000) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x20, 8, &bv) == HS_COMMON_PCI_OK && bv == 0x1000);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x28, 4, &bv) == HS_COMMON_PCI_OK && bv == 0x2000);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x34, 4, &bv) == HS_COMMON_PCI_OK && bv == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x1e, 2, &bv) == HS_COMMON_PCI_OK && bv == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x1c, 2, &bv) == HS_COMMON_PCI_OK && bv == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x1c, 2, 1) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x1c, 2, &bv) == HS_COMMON_PCI_OK && bv == 1);
    HS_PCI_TEST_CHECK(g_vdev.queues[0].flags.ready != 0);

    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x3000, 2, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_pci_virtio_test_state.notify_calls == 1);
    HS_PCI_TEST_CHECK(hs_pci_virtio_test_state.last_notify_queue == 0);
    HS_PCI_TEST_CHECK(intx.calls == 1 && intx.level == 1 && intx.in_lock_calls == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x1000, 1, &bv) == HS_COMMON_PCI_OK && bv == 1);
    HS_PCI_TEST_CHECK(intx.calls == 2 && intx.level == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x1000, 1, &bv) == HS_COMMON_PCI_OK && bv == 0);

    hs_pci_virtio_test_state.loop_raise_irq = 1;
    HS_PCI_TEST_CHECK(hs_common_pci_virtio_loop(&g_pdev) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_pci_virtio_test_state.loop_calls == 1);
    HS_PCI_TEST_CHECK(intx.calls == 3 && intx.level == 1);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x1000, 1, &bv) == HS_COMMON_PCI_OK && bv == 1);
    HS_PCI_TEST_CHECK(intx.calls == 4 && intx.level == 0);
    hs_pci_virtio_test_state.loop_raise_irq = 0;
    HS_PCI_TEST_CHECK(hs_common_pci_virtio_loop(&g_pdev) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_pci_virtio_test_state.loop_calls == 2);
    HS_PCI_TEST_CHECK(intx.calls == 4);

    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(dev, msi_off + 2, 2, 0x0001) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(dev, msi_off + 4, 4, 0xfee00000u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(dev, msi_off + 8, 4, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(dev, msi_off + 0x0c, 2, 0x0077) == HS_COMMON_PCI_OK);
    hs_pci_test_msi_init(&msi);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x3000, 2, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(msi.calls == 1 && msi.last_addr == 0xfee00000ull && msi.last_data == 0x77u);
    HS_PCI_TEST_CHECK(intx.calls == 4);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x1000, 1, &bv) == HS_COMMON_PCI_OK && bv == 1);
    HS_PCI_TEST_CHECK(msi.calls == 1);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x1000, 1, &bv) == HS_COMMON_PCI_OK && bv == 0);

    HS_PCI_TEST_CHECK(hs_common_pci_device_reset(dev) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(g_vdev.status == 0);
    HS_PCI_TEST_CHECK(hs_pci_test_cmd_enable(dev, HS_COMMON_PCI_CMD_MEMORY | HS_COMMON_PCI_CMD_BUS_MASTER) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x14, 1, &bv) == HS_COMMON_PCI_OK && bv == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x1c, 2, &bv) == HS_COMMON_PCI_OK && bv == 0);

    hs_common_pci_virtio_deinit(&g_pdev);
    HS_PCI_TEST_CHECK(g_vdev.flags.transport_bound == 0);
    HS_PCI_TEST_CHECK(g_vdev.irq == NULL);
    hs_common_virtio_device_deinit(&g_vdev);
    HS_PCI_TEST_CHECK(lock_pci.depth == 0 && lock_pci.nested_lock_errors == 0 && lock_pci.unlock_errors == 0);
    HS_PCI_TEST_CHECK(lock_vdev.depth == 0 && lock_vdev.nested_lock_errors == 0 && lock_vdev.unlock_errors == 0);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
