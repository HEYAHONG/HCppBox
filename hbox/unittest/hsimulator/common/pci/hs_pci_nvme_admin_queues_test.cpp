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
    HS_PCI_TEST_CHECK(enable_controller(&g_nvme));
    hs_common_pci_device_t *dev = hs_common_pci_nvme_device_get(&g_nvme);
    uint16_t sq_tail = 0;
    uint16_t cq_head = 0;
    uint8_t sqe[64];
    uint8_t cqe[16];

    hs_pci_nvme_test_build_sqe(sqe, HS_COMMON_PCI_NVME_ADM_CREATE_IO_CQ, 0x101, 0, 0x3000, 0,
            1u | (3u << 16), 1u | (1u << 1), 0);
    hs_pci_nvme_test_admin_cmd(&g_nvme, &sq_tail, &cq_head, sqe, cqe);
    HS_PCI_TEST_CHECK(hs_pci_nvme_test_cqe_status(cqe) == 0);
    HS_PCI_TEST_CHECK((hs_pci_nvme_test_cqe_dw2(cqe) & 0xffffu) == 1);
    HS_PCI_TEST_CHECK(g_nvme.cq[1].enabled && g_nvme.cq[1].size == 4 && g_nvme.cq[1].vector == 0 && g_nvme.cq[1].ien);

    hs_pci_nvme_test_build_sqe(sqe, HS_COMMON_PCI_NVME_ADM_CREATE_IO_CQ, 0x102, 0, 0x3000, 0,
            1u | (3u << 16), 1u | (1u << 1), 0);
    hs_pci_nvme_test_admin_cmd(&g_nvme, &sq_tail, &cq_head, sqe, cqe);
    HS_PCI_TEST_CHECK(hs_pci_nvme_test_cqe_status(cqe) == HS_COMMON_PCI_NVME_STATUS_INVALID_QUEUE);
    hs_pci_nvme_test_build_sqe(sqe, HS_COMMON_PCI_NVME_ADM_CREATE_IO_CQ, 0x103, 0, 0x3000, 0,
            0u | (3u << 16), 1u, 0);
    hs_pci_nvme_test_admin_cmd(&g_nvme, &sq_tail, &cq_head, sqe, cqe);
    HS_PCI_TEST_CHECK(hs_pci_nvme_test_cqe_status(cqe) == HS_COMMON_PCI_NVME_STATUS_INVALID_QUEUE);
    hs_pci_nvme_test_build_sqe(sqe, HS_COMMON_PCI_NVME_ADM_CREATE_IO_CQ, 0x104, 0, 0x3000, 0,
            5u | (3u << 16), 1u, 0);
    hs_pci_nvme_test_admin_cmd(&g_nvme, &sq_tail, &cq_head, sqe, cqe);
    HS_PCI_TEST_CHECK(hs_pci_nvme_test_cqe_status(cqe) == HS_COMMON_PCI_NVME_STATUS_INVALID_QUEUE);
    hs_pci_nvme_test_build_sqe(sqe, HS_COMMON_PCI_NVME_ADM_CREATE_IO_CQ, 0x105, 0, 0x3000, 0,
            2u | (0u << 16), 1u, 0);
    hs_pci_nvme_test_admin_cmd(&g_nvme, &sq_tail, &cq_head, sqe, cqe);
    HS_PCI_TEST_CHECK(hs_pci_nvme_test_cqe_status(cqe) == HS_COMMON_PCI_NVME_STATUS_INVALID_QUEUE_SIZE);
    hs_pci_nvme_test_build_sqe(sqe, HS_COMMON_PCI_NVME_ADM_CREATE_IO_CQ, 0x106, 0, 0x3000, 0,
            2u | (64u << 16), 1u, 0);
    hs_pci_nvme_test_admin_cmd(&g_nvme, &sq_tail, &cq_head, sqe, cqe);
    HS_PCI_TEST_CHECK(hs_pci_nvme_test_cqe_status(cqe) == HS_COMMON_PCI_NVME_STATUS_INVALID_QUEUE_SIZE);
    hs_pci_nvme_test_build_sqe(sqe, HS_COMMON_PCI_NVME_ADM_CREATE_IO_CQ, 0x107, 0, 0x3000, 0,
            2u | (3u << 16), 0u, 0);
    hs_pci_nvme_test_admin_cmd(&g_nvme, &sq_tail, &cq_head, sqe, cqe);
    HS_PCI_TEST_CHECK(hs_pci_nvme_test_cqe_status(cqe) == HS_COMMON_PCI_NVME_SC_INVALID_FIELD);
    hs_pci_nvme_test_build_sqe(sqe, HS_COMMON_PCI_NVME_ADM_CREATE_IO_CQ, 0x108, 0, 0x3000, 0,
            2u | (3u << 16), 1u | (4u << 16), 0);
    hs_pci_nvme_test_admin_cmd(&g_nvme, &sq_tail, &cq_head, sqe, cqe);
    HS_PCI_TEST_CHECK(hs_pci_nvme_test_cqe_status(cqe) == HS_COMMON_PCI_NVME_STATUS_INVALID_IRQ_VECTOR);
    hs_pci_nvme_test_build_sqe(sqe, HS_COMMON_PCI_NVME_ADM_CREATE_IO_CQ, 0x10a, 0, 0x3000, 0,
            2u | (3u << 16), 1u | (1u << 16), 0);
    hs_pci_nvme_test_admin_cmd(&g_nvme, &sq_tail, &cq_head, sqe, cqe);
    HS_PCI_TEST_CHECK(hs_pci_nvme_test_cqe_status(cqe) == HS_COMMON_PCI_NVME_STATUS_INVALID_IRQ_VECTOR);
    hs_pci_nvme_test_build_sqe(sqe, HS_COMMON_PCI_NVME_ADM_CREATE_IO_CQ, 0x109, 0, 0, 0,
            2u | (3u << 16), 1u, 0);
    hs_pci_nvme_test_admin_cmd(&g_nvme, &sq_tail, &cq_head, sqe, cqe);
    HS_PCI_TEST_CHECK(hs_pci_nvme_test_cqe_status(cqe) == HS_COMMON_PCI_NVME_SC_INVALID_FIELD);

    hs_pci_nvme_test_build_sqe(sqe, HS_COMMON_PCI_NVME_ADM_CREATE_IO_SQ, 0x110, 0, 0x4000, 0,
            1u | (3u << 16), 1u | (1u << 16), 0);
    hs_pci_nvme_test_admin_cmd(&g_nvme, &sq_tail, &cq_head, sqe, cqe);
    HS_PCI_TEST_CHECK(hs_pci_nvme_test_cqe_status(cqe) == 0);
    HS_PCI_TEST_CHECK(g_nvme.sq[1].enabled && g_nvme.sq[1].cqid == 1);
    hs_pci_nvme_test_build_sqe(sqe, HS_COMMON_PCI_NVME_ADM_CREATE_IO_SQ, 0x111, 0, 0x4000, 0,
            1u | (3u << 16), 1u | (1u << 16), 0);
    hs_pci_nvme_test_admin_cmd(&g_nvme, &sq_tail, &cq_head, sqe, cqe);
    HS_PCI_TEST_CHECK(hs_pci_nvme_test_cqe_status(cqe) == HS_COMMON_PCI_NVME_STATUS_INVALID_QUEUE);
    hs_pci_nvme_test_build_sqe(sqe, HS_COMMON_PCI_NVME_ADM_CREATE_IO_SQ, 0x112, 0, 0x4000, 0,
            2u | (3u << 16), 1u | (2u << 16), 0);
    hs_pci_nvme_test_admin_cmd(&g_nvme, &sq_tail, &cq_head, sqe, cqe);
    HS_PCI_TEST_CHECK(hs_pci_nvme_test_cqe_status(cqe) == HS_COMMON_PCI_NVME_STATUS_INVALID_CQ);
    hs_pci_nvme_test_build_sqe(sqe, HS_COMMON_PCI_NVME_ADM_CREATE_IO_SQ, 0x113, 0, 0x4000, 0,
            2u | (3u << 16), 0u | (1u << 16), 0);
    hs_pci_nvme_test_admin_cmd(&g_nvme, &sq_tail, &cq_head, sqe, cqe);
    HS_PCI_TEST_CHECK(hs_pci_nvme_test_cqe_status(cqe) == HS_COMMON_PCI_NVME_SC_INVALID_FIELD);
    hs_pci_nvme_test_build_sqe(sqe, HS_COMMON_PCI_NVME_ADM_CREATE_IO_SQ, 0x114, 0, 0, 0,
            2u | (3u << 16), 1u | (1u << 16), 0);
    hs_pci_nvme_test_admin_cmd(&g_nvme, &sq_tail, &cq_head, sqe, cqe);
    HS_PCI_TEST_CHECK(hs_pci_nvme_test_cqe_status(cqe) == HS_COMMON_PCI_NVME_SC_INVALID_FIELD);

    hs_pci_nvme_test_build_sqe(sqe, HS_COMMON_PCI_NVME_ADM_DELETE_IO_CQ, 0x120, 0, 0, 0, 1, 0, 0);
    hs_pci_nvme_test_admin_cmd(&g_nvme, &sq_tail, &cq_head, sqe, cqe);
    HS_PCI_TEST_CHECK(hs_pci_nvme_test_cqe_status(cqe) == HS_COMMON_PCI_NVME_STATUS_INVALID_QUEUE_DELETION);
    hs_pci_nvme_test_build_sqe(sqe, HS_COMMON_PCI_NVME_ADM_DELETE_IO_SQ, 0x121, 0, 0, 0, 1, 0, 0);
    hs_pci_nvme_test_admin_cmd(&g_nvme, &sq_tail, &cq_head, sqe, cqe);
    HS_PCI_TEST_CHECK(hs_pci_nvme_test_cqe_status(cqe) == 0);
    hs_pci_nvme_test_build_sqe(sqe, HS_COMMON_PCI_NVME_ADM_DELETE_IO_SQ, 0x122, 0, 0, 0, 1, 0, 0);
    hs_pci_nvme_test_admin_cmd(&g_nvme, &sq_tail, &cq_head, sqe, cqe);
    HS_PCI_TEST_CHECK(hs_pci_nvme_test_cqe_status(cqe) == HS_COMMON_PCI_NVME_STATUS_INVALID_QUEUE);
    hs_pci_nvme_test_build_sqe(sqe, HS_COMMON_PCI_NVME_ADM_DELETE_IO_CQ, 0x123, 0, 0, 0, 1, 0, 0);
    hs_pci_nvme_test_admin_cmd(&g_nvme, &sq_tail, &cq_head, sqe, cqe);
    HS_PCI_TEST_CHECK(hs_pci_nvme_test_cqe_status(cqe) == 0);
    hs_pci_nvme_test_build_sqe(sqe, HS_COMMON_PCI_NVME_ADM_DELETE_IO_CQ, 0x124, 0, 0, 0, 1, 0, 0);
    hs_pci_nvme_test_admin_cmd(&g_nvme, &sq_tail, &cq_head, sqe, cqe);
    HS_PCI_TEST_CHECK(hs_pci_nvme_test_cqe_status(cqe) == HS_COMMON_PCI_NVME_STATUS_INVALID_QUEUE);

    hs_pci_nvme_test_build_sqe(sqe, HS_COMMON_PCI_NVME_ADM_GET_FEATURES, 0x130, 0, 0, 0,
            HS_COMMON_PCI_NVME_FEAT_NUM_QUEUES, 0, 0);
    hs_pci_nvme_test_admin_cmd(&g_nvme, &sq_tail, &cq_head, sqe, cqe);
    HS_PCI_TEST_CHECK(hs_pci_nvme_test_cqe_status(cqe) == 0 && hs_pci_nvme_test_cqe_dw0(cqe) == 0x00030003u);
    hs_pci_nvme_test_build_sqe(sqe, HS_COMMON_PCI_NVME_ADM_GET_FEATURES, 0x131, 0, 0, 0,
            HS_COMMON_PCI_NVME_FEAT_VOLATILE_WC, 0, 0);
    hs_pci_nvme_test_admin_cmd(&g_nvme, &sq_tail, &cq_head, sqe, cqe);
    HS_PCI_TEST_CHECK(hs_pci_nvme_test_cqe_status(cqe) == 0 && hs_pci_nvme_test_cqe_dw0(cqe) == 0);
    hs_pci_nvme_test_build_sqe(sqe, HS_COMMON_PCI_NVME_ADM_SET_FEATURES, 0x132, 0, 0, 0,
            HS_COMMON_PCI_NVME_FEAT_VOLATILE_WC, 1, 0);
    hs_pci_nvme_test_admin_cmd(&g_nvme, &sq_tail, &cq_head, sqe, cqe);
    HS_PCI_TEST_CHECK(hs_pci_nvme_test_cqe_status(cqe) == 0);
    hs_pci_nvme_test_build_sqe(sqe, HS_COMMON_PCI_NVME_ADM_GET_FEATURES, 0x133, 0, 0, 0,
            HS_COMMON_PCI_NVME_FEAT_VOLATILE_WC, 0, 0);
    hs_pci_nvme_test_admin_cmd(&g_nvme, &sq_tail, &cq_head, sqe, cqe);
    HS_PCI_TEST_CHECK(hs_pci_nvme_test_cqe_status(cqe) == 0 && hs_pci_nvme_test_cqe_dw0(cqe) == 1);
    hs_pci_nvme_test_build_sqe(sqe, HS_COMMON_PCI_NVME_ADM_SET_FEATURES, 0x134, 0, 0, 0,
            HS_COMMON_PCI_NVME_FEAT_NUM_QUEUES, 0x00050002u, 0);
    hs_pci_nvme_test_admin_cmd(&g_nvme, &sq_tail, &cq_head, sqe, cqe);
    HS_PCI_TEST_CHECK(hs_pci_nvme_test_cqe_status(cqe) == 0 && hs_pci_nvme_test_cqe_dw0(cqe) == 0x00030002u);
    hs_pci_nvme_test_build_sqe(sqe, HS_COMMON_PCI_NVME_ADM_GET_FEATURES, 0x135, 0, 0, 0,
            HS_COMMON_PCI_NVME_FEAT_IRQ_COALESCE, 0, 0);
    hs_pci_nvme_test_admin_cmd(&g_nvme, &sq_tail, &cq_head, sqe, cqe);
    HS_PCI_TEST_CHECK(hs_pci_nvme_test_cqe_status(cqe) == 0 && hs_pci_nvme_test_cqe_dw0(cqe) == 0);
    hs_pci_nvme_test_build_sqe(sqe, HS_COMMON_PCI_NVME_ADM_GET_FEATURES, 0x136, 0, 0, 0, 0x09, 0, 0);
    hs_pci_nvme_test_admin_cmd(&g_nvme, &sq_tail, &cq_head, sqe, cqe);
    HS_PCI_TEST_CHECK(hs_pci_nvme_test_cqe_status(cqe) == HS_COMMON_PCI_NVME_SC_INVALID_FIELD);
    hs_pci_nvme_test_build_sqe(sqe, 0x7f, 0x137, 0, 0, 0, 0, 0, 0);
    hs_pci_nvme_test_admin_cmd(&g_nvme, &sq_tail, &cq_head, sqe, cqe);
    HS_PCI_TEST_CHECK(hs_pci_nvme_test_cqe_status(cqe) == HS_COMMON_PCI_NVME_SC_INVALID_OPCODE);

    uint32_t calls_before = intx.calls;
    hs_pci_nvme_test_build_sqe_mem(HS_PCI_NVME_TEST_ADMIN_SQ + (uint64_t)sq_tail * 64u,
            HS_COMMON_PCI_NVME_ADM_IDENTIFY, 0x140, 0, 0x4000, 0, 0x01, 0, 0);
    sq_tail++;
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, HS_PCI_NVME_TEST_ADMIN_DB_SQ, 4, sq_tail) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(intx.calls == calls_before + 1u && intx.level == 1 && intx.in_lock_calls == 0);
    hs_pci_nvme_test_read_cqe(HS_PCI_NVME_TEST_ADMIN_CQ, cq_head, cqe);
    HS_PCI_TEST_CHECK(hs_pci_nvme_test_cqe_status(cqe) == 0);
    cq_head++;
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, HS_PCI_NVME_TEST_ADMIN_DB_CQ, 4, cq_head) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(intx.calls == calls_before + 2u && intx.level == 0);
    hs_common_pci_nvme_deinit(&g_nvme);
    HS_PCI_TEST_CHECK(lock.depth == 0 && lock.nested_lock_errors == 0 && lock.unlock_errors == 0);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
