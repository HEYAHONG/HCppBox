#include "hs_pci_test_common.h"

static hs_pci_test_mem_t g_mem;
static hs_pci_test_lock_t g_lock;
static hs_pci_test_msi_t g_msi;
static hs_pci_test_intx_t g_intx;
static hs_common_pci_nvme_backend_t g_nvme_backend;
static uint8_t g_usr;
static uint8_t g_vram[4096];

static void g_bochs_update_cb(void *usr, hs_common_pci_bochs_display_t *dev,
        const hs_common_pci_bochs_display_mode_t *mode)
{
    (void)usr;
    (void)dev;
    (void)mode;
}

static bool g_rtl_tx_cb(void *usr, hs_common_pci_rtl8169_t *dev,
        const uint8_t *frame, size_t len)
{
    (void)usr;
    (void)dev;
    (void)frame;
    (void)len;
    return true;
}

static void init_common_io(void)
{
    hs_pci_test_mem_init(&g_mem);
    hs_pci_test_lock_init(&g_lock);
    hs_pci_test_msi_init(&g_msi);
    hs_pci_test_intx_init(&g_intx, &g_lock);
}

static bool test_edu_config(void)
{
    static hs_common_pci_edu_config_t cfg;
    memset(&cfg, 0x5a, sizeof(cfg));
    hs_common_pci_edu_config_init(&cfg);
    HS_PCI_TEST_CHECK(hs_common_pci_edu_config_dma_mask_get(&cfg) == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_edu_config_fact_steps_get(&cfg) == 0);
    hs_common_pci_guest_mem_t mem_out;
    hs_common_pci_lock_t lock_out;
    hs_common_pci_msi_send_callback_t msi = NULL;
    hs_common_pci_intx_callback_t intx = NULL;
    void *usr = NULL;
    hs_common_pci_edu_config_mem_get(&cfg, &mem_out);
    hs_common_pci_edu_config_lock_get(&cfg, &lock_out);
    HS_PCI_TEST_CHECK(mem_out.read == NULL && mem_out.write == NULL &&
            mem_out.usr == NULL);
    HS_PCI_TEST_CHECK(lock_out.lock == NULL && lock_out.unlock == NULL &&
            lock_out.usr == NULL);
    hs_common_pci_edu_config_msi_get(&cfg, &msi, &usr);
    HS_PCI_TEST_CHECK(msi == NULL && usr == NULL);
    hs_common_pci_edu_config_intx_get(&cfg, &intx, &usr);
    HS_PCI_TEST_CHECK(intx == NULL && usr == NULL);

    init_common_io();
    hs_common_pci_guest_mem_t mem = hs_pci_test_mem_guest(&g_mem);
    hs_common_pci_lock_t lock = hs_pci_test_lock_get(&g_lock);
    uint16_t vendor = 0, device = 0, sub_vendor = 0, sub_id = 0;
    uint8_t revision = 0;
    hs_common_pci_edu_config_mem_set(&cfg, &mem);
    hs_common_pci_edu_config_mem_get(&cfg, &mem_out);
    HS_PCI_TEST_CHECK(mem_out.read == mem.read && mem_out.write == mem.write &&
            mem_out.usr == mem.usr);
    hs_common_pci_edu_config_lock_set(&cfg, &lock);
    hs_common_pci_edu_config_lock_get(&cfg, &lock_out);
    HS_PCI_TEST_CHECK(lock_out.lock == lock.lock && lock_out.unlock == lock.unlock &&
            lock_out.usr == lock.usr);
    hs_common_pci_edu_config_msi_set(&cfg, hs_pci_test_msi_cb, &g_msi);
    hs_common_pci_edu_config_msi_get(&cfg, &msi, &usr);
    HS_PCI_TEST_CHECK(msi == hs_pci_test_msi_cb && usr == &g_msi);
    hs_common_pci_edu_config_intx_set(&cfg, hs_pci_test_intx_cb, &g_intx);
    hs_common_pci_edu_config_intx_get(&cfg, &intx, &usr);
    HS_PCI_TEST_CHECK(intx == hs_pci_test_intx_cb && usr == &g_intx);
    hs_common_pci_edu_config_ids_set(&cfg, 0x1234, 0x5678, 0x9abc, 0xdef0, 0x04);
    hs_common_pci_edu_config_ids_get(&cfg, &vendor, &device, &sub_vendor,
            &sub_id, &revision);
    HS_PCI_TEST_CHECK(vendor == 0x1234 && device == 0x5678 && sub_vendor == 0x9abc &&
            sub_id == 0xdef0 && revision == 0x04);
    hs_common_pci_edu_config_dma_mask_set(&cfg, 0xffffffffffffffffull);
    HS_PCI_TEST_CHECK(hs_common_pci_edu_config_dma_mask_get(&cfg) ==
            0xffffffffffffffffull);
    hs_common_pci_edu_config_fact_steps_set(&cfg, 12345);
    HS_PCI_TEST_CHECK(hs_common_pci_edu_config_fact_steps_get(&cfg) == 12345);
    return true;
}

static bool test_bochs_config(void)
{
    static hs_common_pci_bochs_display_config_t cfg;
    memset(&cfg, 0x5a, sizeof(cfg));
    hs_common_pci_bochs_display_config_init(&cfg);
    hs_common_pci_lock_t lock_out;
    uint8_t *vram = g_vram;
    size_t vram_size = 1;
    hs_common_pci_bochs_display_update_callback_t update = g_bochs_update_cb;
    void *usr = &g_usr;
    hs_common_pci_bochs_display_config_lock_get(&cfg, &lock_out);
    HS_PCI_TEST_CHECK(lock_out.lock == NULL && lock_out.unlock == NULL &&
            lock_out.usr == NULL);
    hs_common_pci_bochs_display_config_vram_get(&cfg, &vram, &vram_size);
    HS_PCI_TEST_CHECK(vram == NULL && vram_size == 0);
    hs_common_pci_bochs_display_config_update_get(&cfg, &update, &usr);
    HS_PCI_TEST_CHECK(update == NULL && usr == NULL);

    init_common_io();
    hs_common_pci_lock_t lock = hs_pci_test_lock_get(&g_lock);
    uint16_t vendor = 0, device = 0, sub_vendor = 0, sub_id = 0;
    uint8_t revision = 0;
    hs_common_pci_bochs_display_config_lock_set(&cfg, &lock);
    hs_common_pci_bochs_display_config_lock_get(&cfg, &lock_out);
    HS_PCI_TEST_CHECK(lock_out.lock == lock.lock && lock_out.unlock == lock.unlock &&
            lock_out.usr == lock.usr);
    hs_common_pci_bochs_display_config_ids_set(&cfg, 0x4321, 0x8765, 0xcba9, 0x0fed, 0x06);
    hs_common_pci_bochs_display_config_ids_get(&cfg, &vendor, &device,
            &sub_vendor, &sub_id, &revision);
    HS_PCI_TEST_CHECK(vendor == 0x4321 && device == 0x8765 && sub_vendor == 0xcba9 &&
            sub_id == 0x0fed && revision == 0x06);
    hs_common_pci_bochs_display_config_vram_set(&cfg, g_vram, sizeof(g_vram));
    hs_common_pci_bochs_display_config_vram_get(&cfg, &vram, &vram_size);
    HS_PCI_TEST_CHECK(vram == g_vram && vram_size == sizeof(g_vram));
    hs_common_pci_bochs_display_config_update_set(&cfg, g_bochs_update_cb, &g_usr);
    hs_common_pci_bochs_display_config_update_get(&cfg, &update, &usr);
    HS_PCI_TEST_CHECK(update == g_bochs_update_cb && usr == &g_usr);
    return true;
}

static bool test_rtl8169_config(void)
{
    static hs_common_pci_rtl8169_config_t cfg;
    memset(&cfg, 0x5a, sizeof(cfg));
    hs_common_pci_rtl8169_config_init(&cfg);
    hs_common_pci_guest_mem_t mem_out;
    hs_common_pci_lock_t lock_out;
    hs_common_pci_msi_send_callback_t msi = NULL;
    hs_common_pci_intx_callback_t intx = NULL;
    hs_common_pci_rtl8169_tx_callback_t tx = g_rtl_tx_cb;
    void *usr = &g_usr;
    uint8_t mac[6];
    hs_common_pci_rtl8169_config_mem_get(&cfg, &mem_out);
    hs_common_pci_rtl8169_config_lock_get(&cfg, &lock_out);
    hs_common_pci_rtl8169_config_msi_get(&cfg, &msi, &usr);
    HS_PCI_TEST_CHECK(mem_out.read == NULL && mem_out.write == NULL &&
            mem_out.usr == NULL);
    HS_PCI_TEST_CHECK(lock_out.lock == NULL && lock_out.unlock == NULL &&
            lock_out.usr == NULL);
    HS_PCI_TEST_CHECK(msi == NULL && usr == NULL);
    hs_common_pci_rtl8169_config_intx_get(&cfg, &intx, &usr);
    HS_PCI_TEST_CHECK(intx == NULL && usr == NULL);
    hs_common_pci_rtl8169_config_mac_get(&cfg, mac);
    HS_PCI_TEST_CHECK(mac[0] == 0 && mac[1] == 0 && mac[2] == 0 &&
            mac[3] == 0 && mac[4] == 0 && mac[5] == 0);
    hs_common_pci_rtl8169_config_tx_get(&cfg, &tx, &usr);
    HS_PCI_TEST_CHECK(tx == NULL && usr == NULL);
    HS_PCI_TEST_CHECK(!hs_common_pci_rtl8169_config_msi_enable_get(&cfg));
    HS_PCI_TEST_CHECK(!hs_common_pci_rtl8169_config_link_down_get(&cfg));

    init_common_io();
    hs_common_pci_guest_mem_t mem = hs_pci_test_mem_guest(&g_mem);
    hs_common_pci_lock_t lock = hs_pci_test_lock_get(&g_lock);
    uint16_t vendor = 0, device = 0, sub_vendor = 0, sub_id = 0;
    uint8_t revision = 0;
    static const uint8_t mac_in[6] = {0x02, 0x11, 0x22, 0x33, 0x44, 0x55};
    hs_common_pci_rtl8169_config_mem_set(&cfg, &mem);
    hs_common_pci_rtl8169_config_mem_get(&cfg, &mem_out);
    HS_PCI_TEST_CHECK(mem_out.read == mem.read && mem_out.write == mem.write &&
            mem_out.usr == mem.usr);
    hs_common_pci_rtl8169_config_lock_set(&cfg, &lock);
    hs_common_pci_rtl8169_config_lock_get(&cfg, &lock_out);
    HS_PCI_TEST_CHECK(lock_out.lock == lock.lock && lock_out.unlock == lock.unlock &&
            lock_out.usr == lock.usr);
    hs_common_pci_rtl8169_config_msi_set(&cfg, hs_pci_test_msi_cb, &g_msi);
    hs_common_pci_rtl8169_config_msi_get(&cfg, &msi, &usr);
    HS_PCI_TEST_CHECK(msi == hs_pci_test_msi_cb && usr == &g_msi);
    hs_common_pci_rtl8169_config_intx_set(&cfg, hs_pci_test_intx_cb, &g_intx);
    hs_common_pci_rtl8169_config_intx_get(&cfg, &intx, &usr);
    HS_PCI_TEST_CHECK(intx == hs_pci_test_intx_cb && usr == &g_intx);
    hs_common_pci_rtl8169_config_ids_set(&cfg, 0x10ec, 0x8168, 0x1af4, 0x1100, 0x15);
    hs_common_pci_rtl8169_config_ids_get(&cfg, &vendor, &device, &sub_vendor,
            &sub_id, &revision);
    HS_PCI_TEST_CHECK(vendor == 0x10ec && device == 0x8168 && sub_vendor == 0x1af4 &&
            sub_id == 0x1100 && revision == 0x15);
    hs_common_pci_rtl8169_config_mac_set(&cfg, mac_in);
    hs_common_pci_rtl8169_config_mac_get(&cfg, mac);
    HS_PCI_TEST_CHECK(memcmp(mac, mac_in, 6) == 0);
    hs_common_pci_rtl8169_config_tx_set(&cfg, g_rtl_tx_cb, &g_usr);
    hs_common_pci_rtl8169_config_tx_get(&cfg, &tx, &usr);
    HS_PCI_TEST_CHECK(tx == g_rtl_tx_cb && usr == &g_usr);
    hs_common_pci_rtl8169_config_msi_enable_set(&cfg, true);
    HS_PCI_TEST_CHECK(hs_common_pci_rtl8169_config_msi_enable_get(&cfg));
    hs_common_pci_rtl8169_config_link_down_set(&cfg, true);
    HS_PCI_TEST_CHECK(hs_common_pci_rtl8169_config_link_down_get(&cfg));
    hs_common_pci_rtl8169_config_msi_enable_set(&cfg, false);
    hs_common_pci_rtl8169_config_link_down_set(&cfg, false);
    HS_PCI_TEST_CHECK(!hs_common_pci_rtl8169_config_msi_enable_get(&cfg));
    HS_PCI_TEST_CHECK(!hs_common_pci_rtl8169_config_link_down_get(&cfg));
    return true;
}

static bool test_nvme_config(void)
{
    static hs_common_pci_nvme_config_t cfg;
    memset(&cfg, 0x5a, sizeof(cfg));
    hs_common_pci_nvme_config_init(&cfg);
    HS_PCI_TEST_CHECK(hs_common_pci_nvme_config_backend_get(&cfg) == NULL);
    HS_PCI_TEST_CHECK(hs_common_pci_nvme_config_io_queues_get(&cfg) == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_nvme_config_msix_entries_get(&cfg) == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_nvme_config_pcie_cfg_get(&cfg) == NULL);
    HS_PCI_TEST_CHECK(!hs_common_pci_nvme_config_msi_enable_get(&cfg));
    HS_PCI_TEST_CHECK(!hs_common_pci_nvme_config_msix_enable_get(&cfg));
    const char *serial = "a", *model = "b", *firmware = "c", *nqn = "d";
    hs_common_pci_nvme_config_strings_get(&cfg, &serial, &model, &firmware, &nqn);
    HS_PCI_TEST_CHECK(serial == NULL && model == NULL && firmware == NULL &&
            nqn == NULL);

    init_common_io();
    hs_common_pci_guest_mem_t mem = hs_pci_test_mem_guest(&g_mem);
    hs_common_pci_lock_t lock = hs_pci_test_lock_get(&g_lock);
    hs_common_pci_guest_mem_t mem_out;
    hs_common_pci_lock_t lock_out;
    hs_common_pci_msi_send_callback_t msi = NULL;
    hs_common_pci_intx_callback_t intx = NULL;
    void *usr = NULL;
    uint16_t vendor = 0, device = 0, sub_vendor = 0, sub_id = 0;
    uint8_t revision = 0;
    static const char *serial_in = "SN123";
    static const char *model_in = "ModelX";
    static const char *firmware_in = "1.2";
    static const char *nqn_in = "nqn.test";
    static hs_common_pci_pcie_config_t pcie_cfg;
    g_nvme_backend.usr = &g_usr;
    g_nvme_backend.block_count = 1024;

    hs_common_pci_nvme_config_mem_set(&cfg, &mem);
    hs_common_pci_nvme_config_mem_get(&cfg, &mem_out);
    HS_PCI_TEST_CHECK(mem_out.read == mem.read && mem_out.write == mem.write &&
            mem_out.usr == mem.usr);
    hs_common_pci_nvme_config_lock_set(&cfg, &lock);
    hs_common_pci_nvme_config_lock_get(&cfg, &lock_out);
    HS_PCI_TEST_CHECK(lock_out.lock == lock.lock && lock_out.unlock == lock.unlock &&
            lock_out.usr == lock.usr);
    hs_common_pci_nvme_config_msi_set(&cfg, hs_pci_test_msi_cb, &g_msi);
    hs_common_pci_nvme_config_msi_get(&cfg, &msi, &usr);
    HS_PCI_TEST_CHECK(msi == hs_pci_test_msi_cb && usr == &g_msi);
    hs_common_pci_nvme_config_intx_set(&cfg, hs_pci_test_intx_cb, &g_intx);
    hs_common_pci_nvme_config_intx_get(&cfg, &intx, &usr);
    HS_PCI_TEST_CHECK(intx == hs_pci_test_intx_cb && usr == &g_intx);
    hs_common_pci_nvme_config_ids_set(&cfg, 0x1b36, 0x0010, 0x1af4, 0x1001, 0x07);
    hs_common_pci_nvme_config_ids_get(&cfg, &vendor, &device, &sub_vendor,
            &sub_id, &revision);
    HS_PCI_TEST_CHECK(vendor == 0x1b36 && device == 0x0010 && sub_vendor == 0x1af4 &&
            sub_id == 0x1001 && revision == 0x07);
    hs_common_pci_nvme_config_backend_set(&cfg, &g_nvme_backend);
    HS_PCI_TEST_CHECK(hs_common_pci_nvme_config_backend_get(&cfg) == &g_nvme_backend);
    hs_common_pci_nvme_config_io_queues_set(&cfg, 4);
    HS_PCI_TEST_CHECK(hs_common_pci_nvme_config_io_queues_get(&cfg) == 4);
    hs_common_pci_nvme_config_strings_set(&cfg, serial_in, model_in,
            firmware_in, nqn_in);
    hs_common_pci_nvme_config_strings_get(&cfg, &serial, &model, &firmware, &nqn);
    HS_PCI_TEST_CHECK(serial == serial_in && model == model_in &&
            firmware == firmware_in && nqn == nqn_in);
    hs_common_pci_nvme_config_msi_enable_set(&cfg, true);
    HS_PCI_TEST_CHECK(hs_common_pci_nvme_config_msi_enable_get(&cfg));
    hs_common_pci_nvme_config_msix_enable_set(&cfg, true);
    HS_PCI_TEST_CHECK(hs_common_pci_nvme_config_msix_enable_get(&cfg));
    hs_common_pci_nvme_config_msix_entries_set(&cfg, 8);
    HS_PCI_TEST_CHECK(hs_common_pci_nvme_config_msix_entries_get(&cfg) == 8);
    hs_common_pci_nvme_config_pcie_cfg_set(&cfg, &pcie_cfg);
    HS_PCI_TEST_CHECK(hs_common_pci_nvme_config_pcie_cfg_get(&cfg) == &pcie_cfg);
    hs_common_pci_nvme_config_msi_enable_set(&cfg, false);
    hs_common_pci_nvme_config_msix_enable_set(&cfg, false);
    HS_PCI_TEST_CHECK(!hs_common_pci_nvme_config_msi_enable_get(&cfg));
    HS_PCI_TEST_CHECK(!hs_common_pci_nvme_config_msix_enable_get(&cfg));
    return true;
}

static bool run(void)
{
    return test_edu_config() && test_bochs_config() &&
           test_rtl8169_config() && test_nvme_config();
}

int main(void)
{
    return run() ? 0 : 1;
}
