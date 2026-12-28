#include "hs_pci_virtio_test_common.h"

static hs_common_virtio_device_t g_vdev;
static hs_common_pci_virtio_t g_pdev;

static bool run(void)
{
    hs_pci_test_lock_t lock;
    hs_pci_test_lock_init(&lock);
    hs_common_virtio_lock_t vlock;
    vlock.lock = hs_pci_virtio_test_vlock_cb;
    vlock.unlock = hs_pci_virtio_test_vunlock_cb;
    vlock.usr = &lock;
    HS_PCI_TEST_CHECK(hs_pci_virtio_test_device_init(&g_vdev,
            HS_COMMON_VIRTIO_MMIO_VERSION_2, &vlock) == HS_COMMON_VIRTIO_OK);
    hs_common_pci_virtio_config_t cfg;
    memset(&cfg, 0, sizeof(cfg));
    cfg.vdev = &g_vdev;
    cfg.lock.lock = reinterpret_cast<void (*)(hs_common_pci_lock_t *)>(hs_pci_virtio_test_vlock_cb);
    cfg.lock.unlock = reinterpret_cast<void (*)(hs_common_pci_lock_t *)>(hs_pci_virtio_test_vunlock_cb);
    cfg.lock.usr = &lock;
    HS_PCI_TEST_CHECK(hs_common_pci_virtio_init(&g_pdev, &cfg) == HS_COMMON_PCI_ERR_INVALID_ARG);
    HS_PCI_TEST_CHECK(g_vdev.flags.transport_bound == 0);
    HS_PCI_TEST_CHECK(g_vdev.irq == NULL);
    HS_PCI_TEST_CHECK(lock.depth == 0);
    hs_common_virtio_device_deinit(&g_vdev);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
