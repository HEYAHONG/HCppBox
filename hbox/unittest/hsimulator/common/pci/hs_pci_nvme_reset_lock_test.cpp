#include "hs_pci_nvme_test_common.h"

static uint8_t g_backend_buf[512u * 512u];
static hs_common_pci_nvme_t g_nvme;

static bool enable_controller(hs_common_pci_nvme_t *dev)
{
    hs_common_pci_device_t *pdev = hs_common_pci_nvme_device_get(dev);
    HS_PCI_TEST_CHECK(hs_pci_test_bar_map64(pdev, 0, 0x40000000ull) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_pci_test_cmd_enable(pdev, HS_COMMON_PCI_CMD_MEMORY | HS_COMMON_PCI_CMD_BUS_MASTER) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(pdev, 0, 0x24, 4, 0x003f003fu) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(pdev, 0, 0x28, 8, HS_PCI_NVME_TEST_ADMIN_SQ) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(pdev, 0, 0x30, 8, HS_PCI_NVME_TEST_ADMIN_CQ) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(pdev, 0, 0x14, 4, 0x00460001u) == HS_COMMON_PCI_OK);
    return true;
}

static bool run(void)
{
    hs_pci_test_mem_t mem;
    hs_pci_test_mem_init(&mem);
    hs_pci_test_lock_t lock;
    hs_pci_test_lock_init(&lock);
    hs_pci_test_intx_t intx;
    hs_pci_test_intx_init(&intx, &lock);
    hs_pci_test_msi_t msi;
    hs_pci_test_msi_init(&msi);
    hs_common_pci_nvme_backend_t backend;
    hs_pci_nvme_test_backend_state_t bstate;
    hs_pci_nvme_test_backend_init(&backend, &bstate, g_backend_buf, 512);
    hs_common_pci_nvme_config_t cfg;
    memset(&cfg, 0, sizeof(cfg));
    cfg.mem = hs_pci_test_mem_guest(&mem);
    cfg.lock = hs_pci_test_lock_get(&lock);
    cfg.intx = hs_pci_test_intx_cb;
    cfg.intx_usr = &intx;
    cfg.msi_send = hs_pci_test_msi_cb;
    cfg.msi_usr = &msi;
    cfg.backend = &backend;

    HS_PCI_TEST_CHECK(hs_common_pci_nvme_init(NULL, &cfg) == HS_COMMON_PCI_ERR_INVALID_ARG);
    HS_PCI_TEST_CHECK(hs_common_pci_nvme_init(&g_nvme, NULL) == HS_COMMON_PCI_ERR_INVALID_ARG);
    hs_common_pci_nvme_config_t bad = cfg;
    bad.backend = NULL;
    HS_PCI_TEST_CHECK(hs_common_pci_nvme_init(&g_nvme, &bad) == HS_COMMON_PCI_ERR_INVALID_ARG);
    hs_common_pci_nvme_backend_t badb = backend;
    badb.read = NULL;
    bad.backend = &badb;
    HS_PCI_TEST_CHECK(hs_common_pci_nvme_init(&g_nvme, &bad) == HS_COMMON_PCI_ERR_INVALID_ARG);
    badb = backend;
    badb.write = NULL;
    HS_PCI_TEST_CHECK(hs_common_pci_nvme_init(&g_nvme, &bad) == HS_COMMON_PCI_ERR_INVALID_ARG);
    bad = cfg;
    badb = backend;
    badb.block_count = 0;
    bad.backend = &badb;
    HS_PCI_TEST_CHECK(hs_common_pci_nvme_init(&g_nvme, &bad) == HS_COMMON_PCI_ERR_INVALID_ARG);
    bad = cfg;
    bad.io_queues = HS_COMMON_PCI_NVME_IO_QUEUES_MAX + 1u;
    HS_PCI_TEST_CHECK(hs_common_pci_nvme_init(&g_nvme, &bad) == HS_COMMON_PCI_ERR_INVALID_ARG);
    bad = cfg;
    bad.msix_entries = HS_COMMON_PCI_NVME_MSIX_MAX + 1u;
    HS_PCI_TEST_CHECK(hs_common_pci_nvme_init(&g_nvme, &bad) == HS_COMMON_PCI_ERR_INVALID_ARG);

    for(uint32_t combo = 0; combo < 4u; combo++)
    {
        hs_common_pci_nvme_config_t c = cfg;
        c.msi_enable = (combo & 1u) ? 1u : 0u;
        c.msix_enable = (combo & 2u) ? 1u : 0u;
        HS_PCI_TEST_CHECK(hs_common_pci_nvme_init(&g_nvme, &c) == HS_COMMON_PCI_OK);
        hs_common_pci_device_t *dev = hs_common_pci_nvme_device_get(&g_nvme);
        uint8_t off = 0;
        HS_PCI_TEST_CHECK(hs_common_pci_device_cap_find(dev, HS_COMMON_PCI_CAP_ID_PCIE, &off) == HS_COMMON_PCI_OK);
        HS_PCI_TEST_CHECK((hs_common_pci_device_cap_find(dev, HS_COMMON_PCI_CAP_ID_MSI, &off) == HS_COMMON_PCI_OK) == ((combo & 1u) != 0));
        HS_PCI_TEST_CHECK((hs_common_pci_device_cap_find(dev, HS_COMMON_PCI_CAP_ID_MSIX, &off) == HS_COMMON_PCI_OK) == ((combo & 2u) != 0));
        hs_common_pci_nvme_deinit(&g_nvme);
    }

    cfg.msi_enable = 1;
    cfg.msix_enable = 1;
    cfg.msix_entries = 4;
    HS_PCI_TEST_CHECK(hs_common_pci_nvme_get_size() == sizeof(hs_common_pci_nvme_t));
    HS_PCI_TEST_CHECK(hs_common_pci_nvme_init(&g_nvme, &cfg) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(enable_controller(&g_nvme));
    hs_common_pci_device_t *dev = hs_common_pci_nvme_device_get(&g_nvme);
    uint16_t sq_tail = 0;
    uint16_t cq_head = 0;
    uint8_t sqe[64];
    uint8_t cqe[16];
    hs_pci_nvme_test_build_sqe(sqe, HS_COMMON_PCI_NVME_ADM_IDENTIFY, 0x301, 0, 0x4000, 0, 0x01, 0, 0);
    hs_pci_nvme_test_admin_cmd(&g_nvme, &sq_tail, &cq_head, sqe, cqe);
    HS_PCI_TEST_CHECK(hs_pci_nvme_test_cqe_status(cqe) == 0);
    HS_PCI_TEST_CHECK(hs_pci_test_mem_buf[0x4000] == 0x36 && hs_pci_test_mem_buf[0x4001] == 0x1b);
    HS_PCI_TEST_CHECK(g_nvme.flags.rdy != 0 && g_nvme.sq[0].enabled && g_nvme.cq[0].enabled);

    HS_PCI_TEST_CHECK(hs_common_pci_device_reset(dev) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(g_nvme.cc == 0 && g_nvme.flags.rdy == 0 && g_nvme.flags.cfs == 0);
    HS_PCI_TEST_CHECK(g_nvme.aqa == 0 && g_nvme.asq == 0 && g_nvme.acq == 0);
    HS_PCI_TEST_CHECK(g_nvme.irq_mask == 0 && g_nvme.vector_pending == 0 && g_nvme.vector_asserted == 0);
    HS_PCI_TEST_CHECK(!g_nvme.sq[0].enabled && !g_nvme.cq[0].enabled);
    HS_PCI_TEST_CHECK(g_nvme.backend.block_count == 512 && g_nvme.io_queues == 4);
    HS_PCI_TEST_CHECK(strcmp(g_nvme.serial, "HBOXNVME0001") == 0);
    uint8_t off = 0;
    HS_PCI_TEST_CHECK(hs_common_pci_device_cap_find(dev, HS_COMMON_PCI_CAP_ID_MSI, &off) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_cap_find(dev, HS_COMMON_PCI_CAP_ID_MSIX, &off) == HS_COMMON_PCI_OK);

    HS_PCI_TEST_CHECK(enable_controller(&g_nvme));
    sq_tail = 0;
    cq_head = 0;
    memset(hs_pci_test_mem_buf + 0x4000, 0, 4096);
    hs_pci_nvme_test_build_sqe(sqe, HS_COMMON_PCI_NVME_ADM_IDENTIFY, 0x302, 0, 0x4000, 0, 0x01, 0, 0);
    hs_pci_nvme_test_admin_cmd(&g_nvme, &sq_tail, &cq_head, sqe, cqe);
    HS_PCI_TEST_CHECK(hs_pci_nvme_test_cqe_status(cqe) == 0);
    HS_PCI_TEST_CHECK(hs_pci_test_mem_buf[0x4000] == 0x36 && hs_pci_test_mem_buf[0x4001] == 0x1b);
    HS_PCI_TEST_CHECK(hs_common_pci_nvme_loop(&g_nvme) == HS_COMMON_PCI_OK);
    hs_common_pci_nvme_deinit(&g_nvme);
    hs_common_pci_nvme_deinit(&g_nvme);
    HS_PCI_TEST_CHECK(lock.depth == 0 && lock.nested_lock_errors == 0 && lock.unlock_errors == 0);
    HS_PCI_TEST_CHECK(lock.lock_calls == lock.unlock_calls);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
