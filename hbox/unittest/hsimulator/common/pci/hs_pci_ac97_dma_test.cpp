#include "hs_pci_test_common.h"

static hs_common_pci_ac97_t g_ac97;

typedef struct test_ac97_backend_state
{
    uint32_t out_calls;
    uint32_t in_calls;
    uint32_t last_len;
    uint32_t last_rate;
    uint8_t last_channel;
    uint32_t fail_out : 1;
    uint32_t fail_in : 1;
    uint32_t reserved : 30;
    uint8_t out_data[256];
    uint8_t in_pattern;
} test_ac97_backend_state_t;

static test_ac97_backend_state_t g_be;

static bool test_ac97_pcm_out(void *usr, hs_common_pci_ac97_t *dev, uint8_t channel,
        const uint8_t *buf, size_t len, uint32_t rate)
{
    (void)dev;
    test_ac97_backend_state_t *s = (test_ac97_backend_state_t *)usr;
    s->out_calls++;
    s->last_len = (uint32_t)len;
    s->last_rate = rate;
    s->last_channel = channel;
    if(len <= sizeof(s->out_data))
    {
        memcpy(s->out_data, buf, len);
    }
    return s->fail_out == 0;
}

static bool test_ac97_pcm_in(void *usr, hs_common_pci_ac97_t *dev, uint8_t channel,
        uint8_t *buf, size_t len, uint32_t rate)
{
    (void)dev;
    test_ac97_backend_state_t *s = (test_ac97_backend_state_t *)usr;
    s->in_calls++;
    s->last_len = (uint32_t)len;
    s->last_rate = rate;
    s->last_channel = channel;
    if(s->fail_in)
    {
        return false;
    }
    for(size_t i = 0; i < len; i++)
    {
        buf[i] = (uint8_t)(s->in_pattern + i);
    }
    return true;
}

static void write_u32_bar(hs_common_pci_device_t *dev, uint8_t bar, uint64_t offset,
        uint32_t value)
{
    (void)hs_common_pci_device_bar_write(dev, bar, offset, 4, value);
}

static bool run(void)
{
    hs_pci_test_mem_t mem;
    hs_pci_test_mem_init(&mem);
    memset(&g_be, 0, sizeof(g_be));
    g_be.in_pattern = 0x40;
    hs_pci_test_lock_t lock;
    hs_pci_test_lock_init(&lock);
    hs_pci_test_intx_t intx;
    hs_pci_test_intx_init(&intx, &lock);
    hs_common_pci_ac97_backend_t backend;
    memset(&backend, 0, sizeof(backend));
    backend.usr = &g_be;
    backend.pcm_out = test_ac97_pcm_out;
    backend.pcm_in = test_ac97_pcm_in;
    hs_common_pci_ac97_config_t cfg;
    memset(&cfg, 0, sizeof(cfg));
    cfg.mem = hs_pci_test_mem_guest(&mem);
    cfg.lock = hs_pci_test_lock_get(&lock);
    cfg.intx = hs_pci_test_intx_cb;
    cfg.intx_usr = &intx;
    cfg.backend = &backend;
    cfg.max_bdl_per_loop = 1;
    HS_PCI_TEST_CHECK(hs_common_pci_ac97_init(&g_ac97, &cfg) == HS_COMMON_PCI_OK);
    hs_common_pci_device_t *dev = hs_common_pci_ac97_device_get(&g_ac97);
    HS_PCI_TEST_CHECK(hs_pci_test_bar_map32(dev, 0, 0x20000000u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_pci_test_bar_map32(dev, 1, 0x30000000u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_pci_test_cmd_enable(dev, HS_COMMON_PCI_CMD_MEMORY | HS_COMMON_PCI_CMD_BUS_MASTER) == HS_COMMON_PCI_OK);
    uint64_t bv = 0;

    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x2c, 2, 44100) == HS_COMMON_PCI_OK);
    for(uint32_t i = 0; i < 16u; i++)
    {
        hs_pci_test_mem_buf[0x2000 + i] = (uint8_t)(0xa0 + i);
    }
    hs_pci_test_mem_write_u32(0x1000, 0x2000);
    hs_pci_test_mem_write_u32(0x1004, 8u | HS_COMMON_PCI_AC97_BD_IOC);
    write_u32_bar(dev, 1, 0x10, 0x1000);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 1, 0x15, 1, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 1, 0x1b, 1, HS_COMMON_PCI_AC97_CR_RPBM | HS_COMMON_PCI_AC97_CR_IOCE) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_ac97_loop(&g_ac97) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(g_be.out_calls == 1 && g_be.last_len == 16 && g_be.last_rate == 44100 && g_be.last_channel == HS_COMMON_PCI_AC97_CH_PO);
    HS_PCI_TEST_CHECK(memcmp(g_be.out_data, hs_pci_test_mem_buf + 0x2000, 16) == 0);
    HS_PCI_TEST_CHECK(intx.calls == 1 && intx.level == 1 && intx.in_lock_calls == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 1, 0x16, 2, &bv) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK((bv & (HS_COMMON_PCI_AC97_SR_BCIS | HS_COMMON_PCI_AC97_SR_LVBCI | HS_COMMON_PCI_AC97_SR_DCH | HS_COMMON_PCI_AC97_SR_CELV)) ==
                          (HS_COMMON_PCI_AC97_SR_BCIS | HS_COMMON_PCI_AC97_SR_LVBCI | HS_COMMON_PCI_AC97_SR_DCH | HS_COMMON_PCI_AC97_SR_CELV));
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 1, 0x1b, 1, &bv) == HS_COMMON_PCI_OK && (bv & HS_COMMON_PCI_AC97_CR_RPBM) == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 1, 0x1a, 1, &bv) == HS_COMMON_PCI_OK && bv == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 1, 0x30, 4, &bv) == HS_COMMON_PCI_OK && (bv & HS_COMMON_PCI_AC97_GS_POINT) != 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 1, 0x16, 2, HS_COMMON_PCI_AC97_SR_BCIS | HS_COMMON_PCI_AC97_SR_LVBCI) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 1, 0x16, 2, &bv) == HS_COMMON_PCI_OK && (bv & (HS_COMMON_PCI_AC97_SR_BCIS | HS_COMMON_PCI_AC97_SR_LVBCI)) == 0);
    HS_PCI_TEST_CHECK(intx.calls == 2 && intx.level == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 1, 0x1b, 1, HS_COMMON_PCI_AC97_CR_RR | HS_COMMON_PCI_AC97_CR_IOCE) == HS_COMMON_PCI_OK);

    hs_pci_test_mem_write_u32(0x1010, 0x2100);
    hs_pci_test_mem_write_u32(0x1014, 4);
    hs_pci_test_mem_write_u32(0x1018, 0x2110);
    hs_pci_test_mem_write_u32(0x101c, 4u | HS_COMMON_PCI_AC97_BD_IOC);
    for(uint32_t i = 0; i < 16u; i++)
    {
        hs_pci_test_mem_buf[0x2100 + i] = (uint8_t)(0x10 + i);
    }
    write_u32_bar(dev, 1, 0x10, 0x1010);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 1, 0x15, 1, 1) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 1, 0x1b, 1, HS_COMMON_PCI_AC97_CR_RPBM | HS_COMMON_PCI_AC97_CR_IOCE) == HS_COMMON_PCI_OK);
    g_be.out_calls = 0;
    HS_PCI_TEST_CHECK(hs_common_pci_ac97_loop(&g_ac97) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(g_be.out_calls == 1 && g_be.last_len == 8);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 1, 0x14, 1, &bv) == HS_COMMON_PCI_OK && bv == 1);
    HS_PCI_TEST_CHECK(hs_common_pci_ac97_loop(&g_ac97) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(g_be.out_calls == 2 && g_be.last_len == 8);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 1, 0x16, 2, &bv) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(bv ==
            (HS_COMMON_PCI_AC97_SR_BCIS | HS_COMMON_PCI_AC97_SR_LVBCI |
             HS_COMMON_PCI_AC97_SR_DCH | HS_COMMON_PCI_AC97_SR_CELV));
    HS_PCI_TEST_CHECK(intx.calls == 3 && intx.level == 1);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 1, 0x16, 2, HS_COMMON_PCI_AC97_SR_BCIS | HS_COMMON_PCI_AC97_SR_LVBCI) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(intx.calls == 4 && intx.level == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 1, 0x1b, 1, HS_COMMON_PCI_AC97_CR_RR | HS_COMMON_PCI_AC97_CR_IOCE) == HS_COMMON_PCI_OK);

    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, 0x32, 2, 22050) == HS_COMMON_PCI_OK);
    hs_pci_test_mem_write_u32(0x3000, 0x4000);
    hs_pci_test_mem_write_u32(0x3004, 8u | HS_COMMON_PCI_AC97_BD_IOC);
    write_u32_bar(dev, 1, 0x00, 0x3000);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 1, 0x05, 1, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 1, 0x0b, 1, HS_COMMON_PCI_AC97_CR_RPBM | HS_COMMON_PCI_AC97_CR_IOCE) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_ac97_loop(&g_ac97) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(g_be.in_calls == 1 && g_be.last_len == 16 && g_be.last_rate == 22050 && g_be.last_channel == HS_COMMON_PCI_AC97_CH_PI);
    for(uint32_t i = 0; i < 16u; i++)
    {
        HS_PCI_TEST_CHECK(hs_pci_test_mem_buf[0x4000 + i] == (uint8_t)(0x40 + i));
    }
    HS_PCI_TEST_CHECK(intx.calls == 5 && intx.level == 1);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 1, 0x06, 2, HS_COMMON_PCI_AC97_SR_BCIS | HS_COMMON_PCI_AC97_SR_LVBCI) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(intx.calls == 6 && intx.level == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 1, 0x0b, 1, HS_COMMON_PCI_AC97_CR_RR | HS_COMMON_PCI_AC97_CR_IOCE) == HS_COMMON_PCI_OK);

    hs_pci_test_mem_write_u32(0x5000, 0x6000);
    hs_pci_test_mem_write_u32(0x5004, 8u | HS_COMMON_PCI_AC97_BD_IOC);
    write_u32_bar(dev, 1, 0x10, 0x5000);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 1, 0x15, 1, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 1, 0x1b, 1, HS_COMMON_PCI_AC97_CR_RPBM | HS_COMMON_PCI_AC97_CR_FEIE) == HS_COMMON_PCI_OK);
    mem.fail_read = 1;
    HS_PCI_TEST_CHECK(hs_common_pci_ac97_loop(&g_ac97) == HS_COMMON_PCI_OK);
    mem.fail_read = 0;
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 1, 0x16, 2, &bv) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK((bv & HS_COMMON_PCI_AC97_SR_FIFOE) != 0 && (bv & HS_COMMON_PCI_AC97_SR_DCH) != 0);
    HS_PCI_TEST_CHECK(intx.calls == 7 && intx.level == 1);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 1, 0x16, 2, HS_COMMON_PCI_AC97_SR_FIFOE) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(intx.calls == 8 && intx.level == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 1, 0x1b, 1, HS_COMMON_PCI_AC97_CR_RR | HS_COMMON_PCI_AC97_CR_FEIE) == HS_COMMON_PCI_OK);
    g_be.fail_out = 1;
    write_u32_bar(dev, 1, 0x10, 0x5000);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 1, 0x15, 1, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 1, 0x1b, 1, HS_COMMON_PCI_AC97_CR_RPBM) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_ac97_loop(&g_ac97) == HS_COMMON_PCI_OK);
    g_be.fail_out = 0;
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_read(dev, 1, 0x16, 2, &bv) == HS_COMMON_PCI_OK && (bv & HS_COMMON_PCI_AC97_SR_FIFOE) != 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 1, 0x16, 2, HS_COMMON_PCI_AC97_SR_FIFOE) == HS_COMMON_PCI_OK);
    hs_common_pci_ac97_deinit(&g_ac97);
    HS_PCI_TEST_CHECK(lock.depth == 0 && lock.nested_lock_errors == 0 && lock.unlock_errors == 0);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
