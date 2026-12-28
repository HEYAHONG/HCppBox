#include "hs_pci_nvme_test_common.h"

static uint8_t g_backend_buf[512u * 512u];
static hs_common_pci_nvme_t g_nvme;

static bool enable_controller(uint32_t sq_entries, uint32_t cq_entries)
{
    hs_common_pci_device_t *dev = hs_common_pci_nvme_device_get(&g_nvme);
    HS_PCI_TEST_CHECK(hs_pci_test_bar_map64(dev, 0, 0x40000000ull) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_pci_test_cmd_enable(dev, HS_COMMON_PCI_CMD_MEMORY | HS_COMMON_PCI_CMD_BUS_MASTER) == HS_COMMON_PCI_OK);
    uint32_t aqa = (sq_entries - 1u) | ((cq_entries - 1u) << 16);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x24, 4, aqa) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x28, 8, HS_PCI_NVME_TEST_ADMIN_SQ) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x30, 8, HS_PCI_NVME_TEST_ADMIN_CQ) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x14, 4, 0x00460001u) == HS_COMMON_PCI_OK);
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
    HS_PCI_TEST_CHECK(hs_common_pci_nvme_init(&g_nvme, &cfg) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(enable_controller(64, 64));
    hs_common_pci_device_t *dev = hs_common_pci_nvme_device_get(&g_nvme);
    uint16_t sq_tail = 0;
    uint16_t cq_head = 0;
    uint8_t sqe[64];
    uint8_t cqe[16];

    hs_pci_nvme_test_build_sqe(sqe, HS_COMMON_PCI_NVME_ADM_IDENTIFY, 0x1234, 0, 0x4000, 0, 0x01, 0, 0);
    hs_pci_nvme_test_admin_cmd(&g_nvme, &sq_tail, &cq_head, sqe, cqe);
    HS_PCI_TEST_CHECK(hs_pci_nvme_test_cqe_status(cqe) == 0);
    HS_PCI_TEST_CHECK(hs_pci_nvme_test_cqe_dw2(cqe) == 0x00000001u);
    HS_PCI_TEST_CHECK(hs_pci_nvme_test_cqe_dw3(cqe) == 0x00011234u);
    HS_PCI_TEST_CHECK(hs_pci_test_mem_buf[0x4000] == 0x36 && hs_pci_test_mem_buf[0x4001] == 0x1b);
    HS_PCI_TEST_CHECK(hs_pci_test_mem_buf[0x4002] == 0x36 && hs_pci_test_mem_buf[0x4003] == 0x1b);
    HS_PCI_TEST_CHECK(memcmp(hs_pci_test_mem_buf + 0x4004, "HBOXNVME0001", 12) == 0);
    HS_PCI_TEST_CHECK(memcmp(hs_pci_test_mem_buf + 0x4018, "HBox NVMe Controller", 20) == 0);
    HS_PCI_TEST_CHECK(memcmp(hs_pci_test_mem_buf + 0x4040, "1.0", 3) == 0);
    HS_PCI_TEST_CHECK(hs_pci_test_mem_buf[0x404d] == 5);
    HS_PCI_TEST_CHECK(hs_pci_test_mem_read_u32(0x4050) == 0x00010400u);
    HS_PCI_TEST_CHECK(hs_pci_test_mem_buf[0x4200] == 0x66 && hs_pci_test_mem_buf[0x4201] == 0x44);
    HS_PCI_TEST_CHECK(hs_pci_test_mem_read_u32(0x4204) == 1);
    HS_PCI_TEST_CHECK(hs_pci_test_mem_buf[0x420d] == 1);
    HS_PCI_TEST_CHECK(memcmp(hs_pci_test_mem_buf + 0x4300, "nqn.2026-12.hbox:nvme:1", 23) == 0);

    hs_pci_nvme_test_build_sqe(sqe, HS_COMMON_PCI_NVME_ADM_IDENTIFY, 0x1235, 1, 0x5000, 0, 0x00, 0, 0);
    hs_pci_nvme_test_admin_cmd(&g_nvme, &sq_tail, &cq_head, sqe, cqe);
    HS_PCI_TEST_CHECK(hs_pci_nvme_test_cqe_status(cqe) == 0);
    HS_PCI_TEST_CHECK(hs_pci_test_mem_read_u64(0x5000) == 512);
    HS_PCI_TEST_CHECK(hs_pci_test_mem_read_u64(0x5008) == 512);
    HS_PCI_TEST_CHECK(hs_pci_test_mem_read_u64(0x5010) == 512);
    HS_PCI_TEST_CHECK(hs_pci_test_mem_buf[0x5082] == 9);

    hs_pci_nvme_test_build_sqe(sqe, HS_COMMON_PCI_NVME_ADM_IDENTIFY, 0x1236, 0, 0x6000, 0, 0x02, 0, 0);
    hs_pci_nvme_test_admin_cmd(&g_nvme, &sq_tail, &cq_head, sqe, cqe);
    HS_PCI_TEST_CHECK(hs_pci_nvme_test_cqe_status(cqe) == 0);
    HS_PCI_TEST_CHECK(hs_pci_test_mem_read_u32(0x6000) == 1);

    hs_pci_nvme_test_build_sqe(sqe, HS_COMMON_PCI_NVME_ADM_IDENTIFY, 0x1237, 2, 0x6000, 0, 0x00, 0, 0);
    hs_pci_nvme_test_admin_cmd(&g_nvme, &sq_tail, &cq_head, sqe, cqe);
    HS_PCI_TEST_CHECK(hs_pci_nvme_test_cqe_status(cqe) == HS_COMMON_PCI_NVME_SC_INVALID_NAMESPACE);

    hs_pci_nvme_test_build_sqe(sqe, HS_COMMON_PCI_NVME_ADM_IDENTIFY, 0x1238, 0, 0x6000, 0, 0x03, 0, 0);
    hs_pci_nvme_test_admin_cmd(&g_nvme, &sq_tail, &cq_head, sqe, cqe);
    HS_PCI_TEST_CHECK(hs_pci_nvme_test_cqe_status(cqe) == HS_COMMON_PCI_NVME_SC_INVALID_FIELD);

    memset(hs_pci_test_mem_buf + 0x4f00, 0, 0x1100);
    hs_pci_nvme_test_build_sqe(sqe, HS_COMMON_PCI_NVME_ADM_IDENTIFY, 0x1239, 0, 0x4f00, 0x7000, 0x01, 0, 0);
    hs_pci_nvme_test_admin_cmd(&g_nvme, &sq_tail, &cq_head, sqe, cqe);
    HS_PCI_TEST_CHECK(hs_pci_nvme_test_cqe_status(cqe) == 0);
    HS_PCI_TEST_CHECK(hs_pci_test_mem_buf[0x4f00] == 0x36 && hs_pci_test_mem_buf[0x4f01] == 0x1b);
    HS_PCI_TEST_CHECK(memcmp(hs_pci_test_mem_buf + 0x7200, "nqn.2026-12.hbox:nvme:1", 23) == 0);

    mem.fail_write_at_addr = 1;
    mem.fail_write_addr = 0x4000;
    hs_pci_nvme_test_build_sqe(sqe, HS_COMMON_PCI_NVME_ADM_IDENTIFY, 0x123a, 0, 0x4000, 0, 0x01, 0, 0);
    hs_pci_nvme_test_admin_cmd(&g_nvme, &sq_tail, &cq_head, sqe, cqe);
    HS_PCI_TEST_CHECK(hs_pci_nvme_test_cqe_status(cqe) == HS_COMMON_PCI_NVME_SC_DATA_TRANSFER_ERROR);
    mem.fail_write_at_addr = 0;

    HS_PCI_TEST_CHECK(hs_common_pci_device_reset(dev) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(enable_controller(2, 2));
    memset(hs_pci_test_mem_buf + 0x2000, 0, 0x100);
    hs_pci_nvme_test_build_sqe_mem(0x1000, HS_COMMON_PCI_NVME_ADM_IDENTIFY, 0x2001, 0, 0x4000, 0, 0x01, 0, 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, HS_PCI_NVME_TEST_ADMIN_DB_SQ, 4, 1) == HS_COMMON_PCI_OK);
    hs_pci_nvme_test_read_cqe(HS_PCI_NVME_TEST_ADMIN_CQ, 0, cqe);
    HS_PCI_TEST_CHECK(hs_pci_nvme_test_cqe_status(cqe) == 0);
    HS_PCI_TEST_CHECK((hs_pci_nvme_test_cqe_dw3(cqe) & HS_COMMON_PCI_NVME_CQE_PHASE) != 0);

    hs_pci_nvme_test_build_sqe_mem(0x1040, HS_COMMON_PCI_NVME_ADM_IDENTIFY, 0x2002, 0, 0x4000, 0, 0x01, 0, 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, HS_PCI_NVME_TEST_ADMIN_DB_SQ, 4, 0) == HS_COMMON_PCI_OK);
    hs_pci_nvme_test_read_cqe(HS_PCI_NVME_TEST_ADMIN_CQ, 1, cqe);
    HS_PCI_TEST_CHECK(hs_pci_nvme_test_cqe_dw3(cqe) == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, HS_PCI_NVME_TEST_ADMIN_DB_CQ, 4, 1) == HS_COMMON_PCI_OK);
    hs_pci_nvme_test_read_cqe(HS_PCI_NVME_TEST_ADMIN_CQ, 1, cqe);
    HS_PCI_TEST_CHECK(hs_pci_nvme_test_cqe_status(cqe) == 0);
    HS_PCI_TEST_CHECK(hs_pci_nvme_test_cqe_dw2(cqe) == 0);
    HS_PCI_TEST_CHECK((hs_pci_nvme_test_cqe_dw3(cqe) & HS_COMMON_PCI_NVME_CQE_PHASE) != 0);
    HS_PCI_TEST_CHECK((hs_pci_nvme_test_cqe_dw3(cqe) & 0xffffu) == 0x2002u);
    HS_PCI_TEST_CHECK(g_nvme.cq[0].phase == 0);
    hs_common_pci_nvme_deinit(&g_nvme);
    HS_PCI_TEST_CHECK(lock.depth == 0 && lock.nested_lock_errors == 0 && lock.unlock_errors == 0);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
