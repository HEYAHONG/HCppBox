#include "hs_pci_test_common.h"

static hs_common_pci_edu_t g_edu;

static bool run(void)
{
    hs_pci_test_mem_t mem;
    hs_pci_test_mem_init(&mem);
    hs_pci_test_lock_t lock;
    hs_pci_test_lock_init(&lock);
    hs_pci_test_intx_t intx;
    hs_pci_test_intx_init(&intx, &lock);
    hs_common_pci_edu_config_t cfg;
    memset(&cfg, 0, sizeof(cfg));
    cfg.mem = hs_pci_test_mem_guest(&mem);
    cfg.lock = hs_pci_test_lock_get(&lock);
    cfg.intx = hs_pci_test_intx_cb;
    cfg.intx_usr = &intx;
    cfg.dma_mask = 0x0000ffffull;
    HS_PCI_TEST_CHECK(hs_common_pci_edu_init(&g_edu, &cfg) == HS_COMMON_PCI_OK);
    hs_common_pci_device_t *dev = hs_common_pci_edu_device_get(&g_edu);
    HS_PCI_TEST_CHECK(hs_pci_test_bar_map32(dev, 0, 0x10000000u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_pci_test_cmd_enable(dev, HS_COMMON_PCI_CMD_MEMORY | HS_COMMON_PCI_CMD_BUS_MASTER) == HS_COMMON_PCI_OK);

    uint64_t bv = 0;
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x80, 8, 0x1122334455667788ull) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x80, 8, &bv) == HS_COMMON_PCI_OK && bv == 0x1122334455667788ull);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x80, 4, &bv) == HS_COMMON_PCI_OK && bv == 0x55667788u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x84, 4, &bv) == HS_COMMON_PCI_OK && bv == 0x11223344u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x84, 4, 0xaabbccdd) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x80, 8, &bv) == HS_COMMON_PCI_OK && bv == 0xaabbccdd55667788ull);

    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x40000, 4, 0x44332211u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x40000, 4, &bv) == HS_COMMON_PCI_OK && bv == 0x44332211u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x40004, 2, 0x6655u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x40004, 2, &bv) == HS_COMMON_PCI_OK && bv == 0x6655u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x40006, 1, 0x77) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x40006, 1, &bv) == HS_COMMON_PCI_OK && bv == 0x77);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x40008, 8, 0x0123456789abcdefull) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x40008, 8, &bv) == HS_COMMON_PCI_OK && bv == 0x0123456789abcdefull);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x41000, 1, &bv) == HS_COMMON_PCI_ERR_NOT_SUPPORTED);

    const uint8_t msg[5] = {'H', 'E', 'L', 'L', 'O'};
    memcpy(hs_pci_test_mem_buf + 0x1000, msg, sizeof(msg));
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x80, 8, 0x11000u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x88, 8, 0x40000u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x90, 8, 5u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x98, 8, HS_COMMON_PCI_EDU_DMA_CMD_RUN | HS_COMMON_PCI_EDU_DMA_CMD_IRQ) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x98, 8, &bv) == HS_COMMON_PCI_OK && (bv & HS_COMMON_PCI_EDU_DMA_CMD_RUN) != 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x80, 8, 0x9999u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x80, 8, &bv) == HS_COMMON_PCI_OK && bv == 0x11000u);
    HS_PCI_TEST_CHECK(hs_common_pci_edu_loop(&g_edu) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x98, 8, &bv) == HS_COMMON_PCI_OK && (bv & HS_COMMON_PCI_EDU_DMA_CMD_RUN) == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x40000, 4, &bv) == HS_COMMON_PCI_OK && bv == 0x4c4c4548u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x40004, 1, &bv) == HS_COMMON_PCI_OK && bv == 'O');
    HS_PCI_TEST_CHECK(mem.last_read_addr == 0x1000u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x24, 4, &bv) == HS_COMMON_PCI_OK && bv == HS_COMMON_PCI_EDU_IRQ_DMA);
    HS_PCI_TEST_CHECK(intx.calls == 1 && intx.level == 1);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x64, 4, HS_COMMON_PCI_EDU_IRQ_DMA) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(intx.calls == 2 && intx.level == 0);

    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x40010, 4, 0x44434241u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x80, 8, 0x40010u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x88, 8, 0x2000u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x90, 8, 4u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x98, 8, HS_COMMON_PCI_EDU_DMA_CMD_RUN | HS_COMMON_PCI_EDU_DMA_CMD_DIR) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_edu_loop(&g_edu) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_pci_test_mem_read_u32(0x2000) == 0x44434241u);
    HS_PCI_TEST_CHECK(intx.calls == 2);

    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x80, 8, 0x1000u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x88, 8, 0x41000u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x90, 8, 4u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x98, 8, HS_COMMON_PCI_EDU_DMA_CMD_RUN | HS_COMMON_PCI_EDU_DMA_CMD_IRQ) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_edu_loop(&g_edu) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x24, 4, &bv) == HS_COMMON_PCI_OK && bv == HS_COMMON_PCI_EDU_IRQ_DMA);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x64, 4, HS_COMMON_PCI_EDU_IRQ_DMA) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x98, 8, HS_COMMON_PCI_EDU_DMA_CMD_RUN) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_edu_loop(&g_edu) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x24, 4, &bv) == HS_COMMON_PCI_OK && bv == 0);

    mem.fail_read = 1;
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x40000, 4, 0x11111111u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x80, 8, 0x1000u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x88, 8, 0x40000u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x90, 8, 4u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x98, 8, HS_COMMON_PCI_EDU_DMA_CMD_RUN | HS_COMMON_PCI_EDU_DMA_CMD_IRQ) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_edu_loop(&g_edu) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x40000, 4, &bv) == HS_COMMON_PCI_OK && bv == 0x11111111u);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x24, 4, &bv) == HS_COMMON_PCI_OK && bv == HS_COMMON_PCI_EDU_IRQ_DMA);
    mem.fail_read = 0;
    HS_PCI_TEST_CHECK(hs_common_pci_device_reset(dev) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_pci_test_cmd_enable(dev, HS_COMMON_PCI_CMD_MEMORY | HS_COMMON_PCI_CMD_BUS_MASTER) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x80, 8, &bv) == HS_COMMON_PCI_OK && bv == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 0, 0x40000, 4, &bv) == HS_COMMON_PCI_OK && bv == 0);
    hs_common_pci_edu_deinit(&g_edu);
    HS_PCI_TEST_CHECK(lock.depth == 0 && lock.nested_lock_errors == 0 && lock.unlock_errors == 0);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
