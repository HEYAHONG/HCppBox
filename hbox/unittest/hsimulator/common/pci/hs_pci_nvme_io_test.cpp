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

static void io_submit(hs_common_pci_nvme_t *dev, uint16_t *sq_tail, const uint8_t sqe[64])
{
    uint64_t addr = HS_PCI_NVME_TEST_IO_SQ + (uint64_t)(*sq_tail) * 64u;
    memcpy(hs_pci_test_mem_buf + addr, sqe, 64u);
    (*sq_tail)++;
    (void)hs_common_pci_device_bar_write(&dev->ep.dev, 0, HS_PCI_NVME_TEST_IO_DB_SQ, 4, *sq_tail);
}

static void io_consume(hs_common_pci_nvme_t *dev, uint16_t *cq_head)
{
    (*cq_head)++;
    (void)hs_common_pci_device_bar_write(&dev->ep.dev, 0, HS_PCI_NVME_TEST_IO_DB_CQ, 4, *cq_head);
}

static void fill_pattern(uint8_t *buf, size_t len, uint32_t seed)
{
    for(size_t i = 0; i < len; i++)
    {
        buf[i] = (uint8_t)((i * 7u + seed) & 0xffu);
    }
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
    cfg.msix_enable = 1;
    cfg.msix_entries = 4;
    cfg.backend = &backend;
    HS_PCI_TEST_CHECK(hs_common_pci_nvme_init(&g_nvme, &cfg) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(enable_controller(&g_nvme));
    hs_common_pci_device_t *dev = hs_common_pci_nvme_device_get(&g_nvme);
    uint8_t msix_off = 0;
    HS_PCI_TEST_CHECK(hs_common_pci_device_cap_find(dev, HS_COMMON_PCI_CAP_ID_MSIX, &msix_off) == HS_COMMON_PCI_OK);
    for(uint32_t i = 0; i < 4u; i++)
    {
        uint64_t base = 0x2000u + (uint64_t)i * 16u;
        HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, base, 4, 0xfee00000u + i * 0x100u) == HS_COMMON_PCI_OK);
        HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, base + 4, 4, 0) == HS_COMMON_PCI_OK);
        HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, base + 8, 4, 0x100u + i) == HS_COMMON_PCI_OK);
        HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, base + 12, 4, 0) == HS_COMMON_PCI_OK);
    }
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(dev, msix_off + 2, 2, 0x8000) == HS_COMMON_PCI_OK);

    uint16_t sq_tail = 0;
    uint16_t cq_head = 0;
    uint8_t sqe[64];
    uint8_t cqe[16];
    hs_pci_nvme_test_build_sqe(sqe, HS_COMMON_PCI_NVME_ADM_CREATE_IO_CQ, 0x101, 0, HS_PCI_NVME_TEST_IO_CQ, 0,
            1u | (63u << 16), 1u | (1u << 1) | (1u << 16), 0);
    hs_pci_nvme_test_admin_cmd(&g_nvme, &sq_tail, &cq_head, sqe, cqe);
    HS_PCI_TEST_CHECK(hs_pci_nvme_test_cqe_status(cqe) == 0);
    hs_pci_nvme_test_build_sqe(sqe, HS_COMMON_PCI_NVME_ADM_CREATE_IO_SQ, 0x102, 0, HS_PCI_NVME_TEST_IO_SQ, 0,
            1u | (63u << 16), 1u | (1u << 16), 0);
    hs_pci_nvme_test_admin_cmd(&g_nvme, &sq_tail, &cq_head, sqe, cqe);
    HS_PCI_TEST_CHECK(hs_pci_nvme_test_cqe_status(cqe) == 0);
    hs_pci_test_msi_init(&msi);
    uint16_t io_sq_tail = 0;
    uint16_t io_cq_head = 0;

    fill_pattern(hs_pci_test_mem_buf + 0x10000, 4u * 512u, 3);
    hs_pci_nvme_test_build_sqe(sqe, HS_COMMON_PCI_NVME_IO_WRITE, 0x2001, 1, 0x10000, 0, 10, 0, 3);
    io_submit(&g_nvme, &io_sq_tail, sqe);
    hs_pci_nvme_test_read_cqe(HS_PCI_NVME_TEST_IO_CQ, io_cq_head, cqe);
    HS_PCI_TEST_CHECK(hs_pci_nvme_test_cqe_status(cqe) == 0);
    HS_PCI_TEST_CHECK((hs_pci_nvme_test_cqe_dw3(cqe) & 0xffffu) == 0x2001u);
    HS_PCI_TEST_CHECK((hs_pci_nvme_test_cqe_dw3(cqe) & HS_COMMON_PCI_NVME_CQE_PHASE) != 0);
    HS_PCI_TEST_CHECK(hs_pci_nvme_test_cqe_dw2(cqe) == (1u | (1u << 16)));
    HS_PCI_TEST_CHECK(memcmp(g_backend_buf + 10u * 512u, hs_pci_test_mem_buf + 0x10000, 4u * 512u) == 0);
    HS_PCI_TEST_CHECK(msi.calls == 1 && msi.last_data == 0x101u);
    io_consume(&g_nvme, &io_cq_head);

    fill_pattern(g_backend_buf + 20u * 512u, 3u * 512u, 11);
    memset(hs_pci_test_mem_buf + 0x11000, 0, 3u * 512u);
    hs_pci_test_msi_init(&msi);
    hs_pci_nvme_test_build_sqe(sqe, HS_COMMON_PCI_NVME_IO_READ, 0x2002, 1, 0x11000, 0, 20, 0, 2);
    io_submit(&g_nvme, &io_sq_tail, sqe);
    hs_pci_nvme_test_read_cqe(HS_PCI_NVME_TEST_IO_CQ, io_cq_head, cqe);
    HS_PCI_TEST_CHECK(hs_pci_nvme_test_cqe_status(cqe) == 0);
    HS_PCI_TEST_CHECK(hs_pci_nvme_test_cqe_dw2(cqe) == (2u | (1u << 16)));
    HS_PCI_TEST_CHECK(memcmp(hs_pci_test_mem_buf + 0x11000, g_backend_buf + 20u * 512u, 3u * 512u) == 0);
    HS_PCI_TEST_CHECK(msi.calls == 1 && msi.last_data == 0x101u);
    io_consume(&g_nvme, &io_cq_head);

    hs_pci_test_msi_init(&msi);
    hs_pci_nvme_test_build_sqe(sqe, HS_COMMON_PCI_NVME_IO_FLUSH, 0x2003, 1, 0, 0, 0, 0, 0);
    io_submit(&g_nvme, &io_sq_tail, sqe);
    hs_pci_nvme_test_read_cqe(HS_PCI_NVME_TEST_IO_CQ, io_cq_head, cqe);
    HS_PCI_TEST_CHECK(hs_pci_nvme_test_cqe_status(cqe) == 0 && bstate.flush_calls == 1);
    HS_PCI_TEST_CHECK(msi.calls == 1 && msi.last_data == 0x101u);
    io_consume(&g_nvme, &io_cq_head);

    fill_pattern(g_backend_buf + 30u * 512u, 4u * 512u, 21);
    memset(hs_pci_test_mem_buf + 0x17f00, 0, 0x800);
    hs_pci_nvme_test_build_sqe(sqe, HS_COMMON_PCI_NVME_IO_READ, 0x2004, 1, 0x17f00, 0x18000, 30, 0, 3);
    io_submit(&g_nvme, &io_sq_tail, sqe);
    hs_pci_nvme_test_read_cqe(HS_PCI_NVME_TEST_IO_CQ, io_cq_head, cqe);
    HS_PCI_TEST_CHECK(hs_pci_nvme_test_cqe_status(cqe) == 0);
    HS_PCI_TEST_CHECK(memcmp(hs_pci_test_mem_buf + 0x17f00, g_backend_buf + 30u * 512u, 256) == 0);
    HS_PCI_TEST_CHECK(memcmp(hs_pci_test_mem_buf + 0x18000, g_backend_buf + 30u * 512u + 256, 1792) == 0);
    io_consume(&g_nvme, &io_cq_head);

    fill_pattern(g_backend_buf + 40u * 512u, 16u * 512u, 31);
    memset(hs_pci_test_mem_buf + 0x12f00, 0, 256);
    memset(hs_pci_test_mem_buf + 0x15000, 0, 4096);
    memset(hs_pci_test_mem_buf + 0x16000, 0, 3840);
    hs_pci_test_mem_write_u64(0x14000, 0x15000);
    hs_pci_test_mem_write_u64(0x14008, 0x16000);
    hs_pci_nvme_test_build_sqe(sqe, HS_COMMON_PCI_NVME_IO_READ, 0x2005, 1, 0x12f00, 0x14000, 40, 0, 15);
    io_submit(&g_nvme, &io_sq_tail, sqe);
    hs_pci_nvme_test_read_cqe(HS_PCI_NVME_TEST_IO_CQ, io_cq_head, cqe);
    HS_PCI_TEST_CHECK(hs_pci_nvme_test_cqe_status(cqe) == 0);
    HS_PCI_TEST_CHECK(memcmp(hs_pci_test_mem_buf + 0x12f00, g_backend_buf + 40u * 512u, 256) == 0);
    HS_PCI_TEST_CHECK(memcmp(hs_pci_test_mem_buf + 0x15000, g_backend_buf + 40u * 512u + 256, 4096) == 0);
    HS_PCI_TEST_CHECK(memcmp(hs_pci_test_mem_buf + 0x16000, g_backend_buf + 40u * 512u + 4352, 3840) == 0);
    io_consume(&g_nvme, &io_cq_head);

    fill_pattern(g_backend_buf, 256u * 512u, 41);
    memset(hs_pci_test_mem_buf + 0x10000, 0, 256u * 512u);
    for(uint32_t i = 0; i < 31u; i++)
    {
        hs_pci_test_mem_write_u64(0x14000u + i * 8u, 0x15000u + i * 0x1000u);
    }
    hs_pci_nvme_test_build_sqe(sqe, HS_COMMON_PCI_NVME_IO_READ, 0x2006, 1, 0x10000, 0x14000, 0, 0, 255);
    io_submit(&g_nvme, &io_sq_tail, sqe);
    hs_pci_nvme_test_read_cqe(HS_PCI_NVME_TEST_IO_CQ, io_cq_head, cqe);
    HS_PCI_TEST_CHECK(hs_pci_nvme_test_cqe_status(cqe) == 0);
    HS_PCI_TEST_CHECK(memcmp(hs_pci_test_mem_buf + 0x10000, g_backend_buf, 4096u) == 0);
    for(uint32_t i = 0; i < 31u; i++)
    {
        HS_PCI_TEST_CHECK(memcmp(hs_pci_test_mem_buf + 0x15000u + i * 0x1000u,
                g_backend_buf + (i + 1u) * 4096u, 4096u) == 0);
    }
    io_consume(&g_nvme, &io_cq_head);

    hs_pci_nvme_test_build_sqe(sqe, HS_COMMON_PCI_NVME_IO_READ, 0x2010, 1, 0x10000, 0, 512, 0, 0);
    io_submit(&g_nvme, &io_sq_tail, sqe);
    hs_pci_nvme_test_read_cqe(HS_PCI_NVME_TEST_IO_CQ, io_cq_head, cqe);
    HS_PCI_TEST_CHECK(hs_pci_nvme_test_cqe_status(cqe) == HS_COMMON_PCI_NVME_SC_LBA_RANGE);
    io_consume(&g_nvme, &io_cq_head);
    hs_pci_nvme_test_build_sqe(sqe, HS_COMMON_PCI_NVME_IO_READ, 0x2011, 2, 0x10000, 0, 0, 0, 0);
    io_submit(&g_nvme, &io_sq_tail, sqe);
    hs_pci_nvme_test_read_cqe(HS_PCI_NVME_TEST_IO_CQ, io_cq_head, cqe);
    HS_PCI_TEST_CHECK(hs_pci_nvme_test_cqe_status(cqe) == HS_COMMON_PCI_NVME_SC_INVALID_NAMESPACE);
    io_consume(&g_nvme, &io_cq_head);
    hs_pci_nvme_test_build_sqe(sqe, HS_COMMON_PCI_NVME_IO_READ, 0x2012, 1, 0x10000, 0, 0, 0, 256);
    io_submit(&g_nvme, &io_sq_tail, sqe);
    hs_pci_nvme_test_read_cqe(HS_PCI_NVME_TEST_IO_CQ, io_cq_head, cqe);
    HS_PCI_TEST_CHECK(hs_pci_nvme_test_cqe_status(cqe) == HS_COMMON_PCI_NVME_SC_INVALID_FIELD);
    io_consume(&g_nvme, &io_cq_head);
    hs_pci_nvme_test_build_sqe(sqe, 0x7f, 0x2013, 1, 0x10000, 0, 0, 0, 0);
    io_submit(&g_nvme, &io_sq_tail, sqe);
    hs_pci_nvme_test_read_cqe(HS_PCI_NVME_TEST_IO_CQ, io_cq_head, cqe);
    HS_PCI_TEST_CHECK(hs_pci_nvme_test_cqe_status(cqe) == HS_COMMON_PCI_NVME_SC_INVALID_OPCODE);
    io_consume(&g_nvme, &io_cq_head);

    bstate.fail_read = 1;
    hs_pci_nvme_test_build_sqe(sqe, HS_COMMON_PCI_NVME_IO_READ, 0x2020, 1, 0x10000, 0, 0, 0, 0);
    io_submit(&g_nvme, &io_sq_tail, sqe);
    hs_pci_nvme_test_read_cqe(HS_PCI_NVME_TEST_IO_CQ, io_cq_head, cqe);
    HS_PCI_TEST_CHECK(hs_pci_nvme_test_cqe_status(cqe) == HS_COMMON_PCI_NVME_SC_DATA_TRANSFER_ERROR);
    bstate.fail_read = 0;
    io_consume(&g_nvme, &io_cq_head);
    bstate.fail_write = 1;
    hs_pci_nvme_test_build_sqe(sqe, HS_COMMON_PCI_NVME_IO_WRITE, 0x2021, 1, 0x10000, 0, 0, 0, 0);
    io_submit(&g_nvme, &io_sq_tail, sqe);
    hs_pci_nvme_test_read_cqe(HS_PCI_NVME_TEST_IO_CQ, io_cq_head, cqe);
    HS_PCI_TEST_CHECK(hs_pci_nvme_test_cqe_status(cqe) == HS_COMMON_PCI_NVME_SC_DATA_TRANSFER_ERROR);
    bstate.fail_write = 0;
    io_consume(&g_nvme, &io_cq_head);

    mem.fail_read_at_addr = 1;
    mem.fail_read_addr = 0x1a000;
    hs_pci_nvme_test_build_sqe(sqe, HS_COMMON_PCI_NVME_IO_WRITE, 0x2022, 1, 0x1a000, 0, 0, 0, 0);
    io_submit(&g_nvme, &io_sq_tail, sqe);
    hs_pci_nvme_test_read_cqe(HS_PCI_NVME_TEST_IO_CQ, io_cq_head, cqe);
    HS_PCI_TEST_CHECK(hs_pci_nvme_test_cqe_status(cqe) == HS_COMMON_PCI_NVME_SC_DATA_TRANSFER_ERROR);
    mem.fail_read_at_addr = 0;
    io_consume(&g_nvme, &io_cq_head);
    mem.fail_write_at_addr = 1;
    mem.fail_write_addr = 0x1b000;
    hs_pci_nvme_test_build_sqe(sqe, HS_COMMON_PCI_NVME_IO_READ, 0x2023, 1, 0x1b000, 0, 0, 0, 0);
    io_submit(&g_nvme, &io_sq_tail, sqe);
    hs_pci_nvme_test_read_cqe(HS_PCI_NVME_TEST_IO_CQ, io_cq_head, cqe);
    HS_PCI_TEST_CHECK(hs_pci_nvme_test_cqe_status(cqe) == HS_COMMON_PCI_NVME_SC_DATA_TRANSFER_ERROR);
    mem.fail_write_at_addr = 0;
    io_consume(&g_nvme, &io_cq_head);

    hs_pci_test_msi_init(&msi);
    hs_pci_nvme_test_build_sqe(sqe, HS_COMMON_PCI_NVME_IO_FLUSH, 0x2030, 1, 0, 0, 0, 0, 0);
    io_submit(&g_nvme, &io_sq_tail, sqe);
    hs_pci_nvme_test_read_cqe(HS_PCI_NVME_TEST_IO_CQ, io_cq_head, cqe);
    HS_PCI_TEST_CHECK(hs_pci_nvme_test_cqe_status(cqe) == 0);
    HS_PCI_TEST_CHECK(msi.calls == 1 && msi.last_data == 0x101u);
    io_consume(&g_nvme, &io_cq_head);
    HS_PCI_TEST_CHECK(msi.calls == 1);

    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x0c, 4, 0x2) == HS_COMMON_PCI_OK);
    hs_pci_test_msi_init(&msi);
    hs_pci_nvme_test_build_sqe(sqe, HS_COMMON_PCI_NVME_IO_FLUSH, 0x2031, 1, 0, 0, 0, 0, 0);
    io_submit(&g_nvme, &io_sq_tail, sqe);
    hs_pci_nvme_test_read_cqe(HS_PCI_NVME_TEST_IO_CQ, io_cq_head, cqe);
    HS_PCI_TEST_CHECK(hs_pci_nvme_test_cqe_status(cqe) == 0);
    HS_PCI_TEST_CHECK(msi.calls == 0 && (g_nvme.vector_pending & 0x2u) != 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x10, 4, 0x2) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(msi.calls == 1 && msi.last_data == 0x101u);
    io_consume(&g_nvme, &io_cq_head);

    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x201c, 4, 1) == HS_COMMON_PCI_OK);
    hs_pci_test_msi_init(&msi);
    hs_pci_nvme_test_build_sqe(sqe, HS_COMMON_PCI_NVME_IO_FLUSH, 0x2032, 1, 0, 0, 0, 0, 0);
    io_submit(&g_nvme, &io_sq_tail, sqe);
    hs_pci_nvme_test_read_cqe(HS_PCI_NVME_TEST_IO_CQ, io_cq_head, cqe);
    HS_PCI_TEST_CHECK(hs_pci_nvme_test_cqe_status(cqe) == 0);
    HS_PCI_TEST_CHECK(msi.calls == 0);
    uint64_t bv = 0;
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x3000, 4, &bv) == HS_COMMON_PCI_OK && (bv & 2u) != 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x201c, 4, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(msi.calls == 1 && msi.last_data == 0x101u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x3000, 4, &bv) == HS_COMMON_PCI_OK && bv == 0);
    io_consume(&g_nvme, &io_cq_head);

    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(dev, msix_off + 2, 2, 0xc000) == HS_COMMON_PCI_OK);
    hs_pci_test_msi_init(&msi);
    hs_pci_nvme_test_build_sqe(sqe, HS_COMMON_PCI_NVME_IO_FLUSH, 0x2033, 1, 0, 0, 0, 0, 0);
    io_submit(&g_nvme, &io_sq_tail, sqe);
    hs_pci_nvme_test_read_cqe(HS_PCI_NVME_TEST_IO_CQ, io_cq_head, cqe);
    HS_PCI_TEST_CHECK(hs_pci_nvme_test_cqe_status(cqe) == 0);
    HS_PCI_TEST_CHECK(msi.calls == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(dev, msix_off + 2, 2, 0x8000) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(msi.calls == 1 && msi.last_data == 0x101u);
    io_consume(&g_nvme, &io_cq_head);

    hs_pci_nvme_test_build_sqe(sqe, HS_COMMON_PCI_NVME_ADM_CREATE_IO_CQ, 0x104, 0, 0x7000, 0,
            2u | (3u << 16), 1u, 0);
    hs_pci_nvme_test_admin_cmd(&g_nvme, &sq_tail, &cq_head, sqe, cqe);
    HS_PCI_TEST_CHECK(hs_pci_nvme_test_cqe_status(cqe) == 0);
    hs_pci_nvme_test_build_sqe(sqe, HS_COMMON_PCI_NVME_ADM_CREATE_IO_SQ, 0x105, 0, 0x9800, 0,
            2u | (3u << 16), 1u | (2u << 16), 0);
    hs_pci_nvme_test_admin_cmd(&g_nvme, &sq_tail, &cq_head, sqe, cqe);
    HS_PCI_TEST_CHECK(hs_pci_nvme_test_cqe_status(cqe) == 0);
    hs_pci_test_msi_init(&msi);
    hs_pci_nvme_test_build_sqe_mem(0x9800, HS_COMMON_PCI_NVME_IO_FLUSH, 0x2040, 1, 0, 0, 0, 0, 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x1010, 4, 1) == HS_COMMON_PCI_OK);
    hs_pci_nvme_test_read_cqe(0x7000, 0, cqe);
    HS_PCI_TEST_CHECK(hs_pci_nvme_test_cqe_status(cqe) == 0);
    HS_PCI_TEST_CHECK(msi.calls == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x1014, 4, 1) == HS_COMMON_PCI_OK);

    hs_pci_nvme_test_build_sqe(sqe, HS_COMMON_PCI_NVME_ADM_CREATE_IO_CQ, 0x106, 0, 0x6000, 0,
            3u | (3u << 16), 1u | (1u << 1) | (2u << 16), 0);
    hs_pci_nvme_test_admin_cmd(&g_nvme, &sq_tail, &cq_head, sqe, cqe);
    HS_PCI_TEST_CHECK(hs_pci_nvme_test_cqe_status(cqe) == 0);
    hs_pci_nvme_test_build_sqe(sqe, HS_COMMON_PCI_NVME_ADM_CREATE_IO_SQ, 0x107, 0, 0x9c00, 0,
            3u | (3u << 16), 1u | (3u << 16), 0);
    hs_pci_nvme_test_admin_cmd(&g_nvme, &sq_tail, &cq_head, sqe, cqe);
    HS_PCI_TEST_CHECK(hs_pci_nvme_test_cqe_status(cqe) == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_write(dev, msix_off + 2, 2, 0) == HS_COMMON_PCI_OK);
    hs_pci_test_intx_init(&intx, &lock);
    hs_pci_test_msi_init(&msi);
    hs_pci_nvme_test_build_sqe(sqe, HS_COMMON_PCI_NVME_IO_FLUSH, 0x2050, 1, 0, 0, 0, 0, 0);
    io_submit(&g_nvme, &io_sq_tail, sqe);
    hs_pci_nvme_test_build_sqe_mem(0x9c00, HS_COMMON_PCI_NVME_IO_FLUSH, 0x2051, 1, 0, 0, 0, 0, 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x1018, 4, 1) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(intx.calls == 1 && intx.level == 1 && intx.in_lock_calls == 0);
    HS_PCI_TEST_CHECK(msi.calls == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, HS_PCI_NVME_TEST_IO_DB_CQ, 4, io_cq_head + 1) == HS_COMMON_PCI_OK);
    io_cq_head++;
    HS_PCI_TEST_CHECK(intx.calls == 1 && intx.level == 1);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x101c, 4, 1) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(intx.calls == 2 && intx.level == 0);

    hs_common_pci_nvme_deinit(&g_nvme);
    HS_PCI_TEST_CHECK(lock.depth == 0 && lock.nested_lock_errors == 0 && lock.unlock_errors == 0);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
