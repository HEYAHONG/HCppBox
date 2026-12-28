#include "hs_pci_test_common.h"

static hs_pci_test_mem_t g_mem;
static hs_pci_test_lock_t g_lock;
static hs_pci_test_msi_t g_msi;
static hs_pci_test_intx_t g_intx;
static uint8_t g_usr;

static bool g_serial_io_cb(hs_common_serial_8250_t *dev,
        hs_common_serial_8250_io_operate_t op, uint8_t *data)
{
    (void)dev;
    (void)op;
    (void)data;
    return true;
}

static bool test_capability_configs(void)
{
    static hs_common_pci_msi_config_t msi;
    memset(&msi, 0x5a, sizeof(msi));
    hs_common_pci_msi_config_init(&msi);
    uint8_t vectors = 1;
    bool maskable = true;
    hs_common_pci_msi_config_params_get(&msi, &vectors, &maskable);
    HS_PCI_TEST_CHECK(vectors == 0 && !maskable);
    hs_common_pci_msi_config_params_set(&msi, 8, true);
    hs_common_pci_msi_config_params_get(&msi, &vectors, &maskable);
    HS_PCI_TEST_CHECK(vectors == 8 && maskable);
    hs_common_pci_msi_config_params_set(&msi, 1, false);
    hs_common_pci_msi_config_params_get(&msi, &vectors, &maskable);
    HS_PCI_TEST_CHECK(vectors == 1 && !maskable);

    static hs_common_pci_msix_config_t msix;
    memset(&msix, 0x5a, sizeof(msix));
    hs_common_pci_msix_config_init(&msix);
    uint8_t entries = 1, table_bar = 1, pba_bar = 1;
    uint32_t table_offset = 1, pba_offset = 1;
    hs_common_pci_msix_config_table_get(&msix, &entries, &table_bar, &table_offset);
    hs_common_pci_msix_config_pba_get(&msix, &pba_bar, &pba_offset);
    HS_PCI_TEST_CHECK(entries == 0 && table_bar == 0 && table_offset == 0 &&
            pba_bar == 0 && pba_offset == 0);
    hs_common_pci_msix_config_table_set(&msix, 4, 1, 0x1000);
    hs_common_pci_msix_config_pba_set(&msix, 2, 0x2000);
    hs_common_pci_msix_config_table_get(&msix, &entries, &table_bar, &table_offset);
    hs_common_pci_msix_config_pba_get(&msix, &pba_bar, &pba_offset);
    HS_PCI_TEST_CHECK(entries == 4 && table_bar == 1 && table_offset == 0x1000 &&
            pba_bar == 2 && pba_offset == 0x2000);

    static hs_common_pci_pcie_config_t pcie;
    memset(&pcie, 0x5a, sizeof(pcie));
    hs_common_pci_pcie_config_init(&pcie);
    HS_PCI_TEST_CHECK(hs_common_pci_pcie_config_type_get(&pcie) ==
            HS_COMMON_PCI_PCIE_TYPE_ENDPOINT);
    HS_PCI_TEST_CHECK(!hs_common_pci_pcie_config_slot_implemented_get(&pcie));
    uint32_t cap32 = 0, status32 = 0, cap32_2 = 0;
    uint16_t ctl16 = 0, wmask16 = 0, status16 = 0, ctl16_2 = 0, wmask16_2 = 0;
    uint16_t status16_2 = 0, root_ctl = 0, root_wmask = 0, root_cap = 0;
    hs_common_pci_pcie_config_device_get(&pcie, &cap32, &ctl16, &wmask16);
    HS_PCI_TEST_CHECK(cap32 == 0 && ctl16 == 0 && wmask16 == 0);
    hs_common_pci_pcie_config_device2_get(&pcie, &cap32_2, &ctl16_2,
            &wmask16_2, &status16_2);
    HS_PCI_TEST_CHECK(cap32_2 == 0 && ctl16_2 == 0 && wmask16_2 == 0 &&
            status16_2 == 0);
    hs_common_pci_pcie_config_link_get(&pcie, &cap32, &ctl16, &wmask16, &status16);
    HS_PCI_TEST_CHECK(cap32 == 0 && ctl16 == 0 && wmask16 == 0 && status16 == 0);
    hs_common_pci_pcie_config_link2_get(&pcie, &cap32, &ctl16, &wmask16, &status16);
    HS_PCI_TEST_CHECK(cap32 == 0 && ctl16 == 0 && wmask16 == 0 && status16 == 0);
    hs_common_pci_pcie_config_slot_get(&pcie, &cap32, &ctl16, &wmask16, &status16);
    HS_PCI_TEST_CHECK(cap32 == 0 && ctl16 == 0 && wmask16 == 0 && status16 == 0);
    hs_common_pci_pcie_config_root_get(&pcie, &root_ctl, &root_wmask,
            &root_cap, &status32);
    HS_PCI_TEST_CHECK(root_ctl == 0 && root_wmask == 0 && root_cap == 0 &&
            status32 == 0);

    hs_common_pci_pcie_config_type_set(&pcie,
            HS_COMMON_PCI_PCIE_TYPE_ROOT_PORT);
    hs_common_pci_pcie_config_slot_implemented_set(&pcie, true);
    HS_PCI_TEST_CHECK(hs_common_pci_pcie_config_type_get(&pcie) ==
            HS_COMMON_PCI_PCIE_TYPE_ROOT_PORT);
    HS_PCI_TEST_CHECK(hs_common_pci_pcie_config_slot_implemented_get(&pcie));
    hs_common_pci_pcie_config_device_set(&pcie, 0x11112222, 0x3333, 0x4444);
    hs_common_pci_pcie_config_device_get(&pcie, &cap32, &ctl16, &wmask16);
    HS_PCI_TEST_CHECK(cap32 == 0x11112222 && ctl16 == 0x3333 && wmask16 == 0x4444);
    hs_common_pci_pcie_config_device2_set(&pcie, 0x55556666, 0x7777, 0x8888,
            0x9999);
    hs_common_pci_pcie_config_device2_get(&pcie, &cap32_2, &ctl16_2,
            &wmask16_2, &status16_2);
    HS_PCI_TEST_CHECK(cap32_2 == 0x55556666 && ctl16_2 == 0x7777 &&
            wmask16_2 == 0x8888 && status16_2 == 0x9999);
    hs_common_pci_pcie_config_link_set(&pcie, 0xaaaa0001, 0xbbbb, 0xcccc, 0xdddd);
    hs_common_pci_pcie_config_link_get(&pcie, &cap32, &ctl16, &wmask16, &status16);
    HS_PCI_TEST_CHECK(cap32 == 0xaaaa0001 && ctl16 == 0xbbbb &&
            wmask16 == 0xcccc && status16 == 0xdddd);
    hs_common_pci_pcie_config_link2_set(&pcie, 0x12340002, 0x5678, 0x9abc, 0xdef0);
    hs_common_pci_pcie_config_link2_get(&pcie, &cap32, &ctl16, &wmask16, &status16);
    HS_PCI_TEST_CHECK(cap32 == 0x12340002 && ctl16 == 0x5678 &&
            wmask16 == 0x9abc && status16 == 0xdef0);
    hs_common_pci_pcie_config_slot_set(&pcie, 0x00010003, 0x1111, 0x2222, 0x3333);
    hs_common_pci_pcie_config_slot_get(&pcie, &cap32, &ctl16, &wmask16, &status16);
    HS_PCI_TEST_CHECK(cap32 == 0x00010003 && ctl16 == 0x1111 &&
            wmask16 == 0x2222 && status16 == 0x3333);
    hs_common_pci_pcie_config_root_set(&pcie, 0x4444, 0x5555, 0x6666, 0x77778888);
    hs_common_pci_pcie_config_root_get(&pcie, &root_ctl, &root_wmask,
            &root_cap, &status32);
    HS_PCI_TEST_CHECK(root_ctl == 0x4444 && root_wmask == 0x5555 &&
            root_cap == 0x6666 && status32 == 0x77778888);
    return true;
}

static bool test_serial_config(void)
{
    static hs_common_pci_serial_config_t cfg;
    memset(&cfg, 0x5a, sizeof(cfg));
    hs_common_pci_serial_config_init(&cfg);
    HS_PCI_TEST_CHECK(hs_common_pci_serial_config_clk_freq_get(&cfg) == 0);
    HS_PCI_TEST_CHECK(!hs_common_pci_serial_config_msi_enable_get(&cfg));

    hs_pci_test_mem_init(&g_mem);
    hs_pci_test_lock_init(&g_lock);
    hs_common_pci_guest_mem_t mem = hs_pci_test_mem_guest(&g_mem);
    hs_common_pci_lock_t lock = hs_pci_test_lock_get(&g_lock);
    hs_common_pci_guest_mem_t mem_out;
    hs_common_pci_lock_t lock_out;
    hs_common_pci_msi_send_callback_t msi = NULL;
    hs_common_pci_intx_callback_t intx = NULL;
    hs_common_serial_8250_io_callback_t io = NULL;
    void *usr = NULL;
    uint16_t vendor = 0, device = 0, sub_vendor = 0, sub_id = 0;
    uint8_t revision = 0;

    hs_common_pci_serial_config_mem_set(&cfg, &mem);
    hs_common_pci_serial_config_mem_get(&cfg, &mem_out);
    HS_PCI_TEST_CHECK(mem_out.read == mem.read && mem_out.write == mem.write &&
            mem_out.usr == mem.usr);
    hs_common_pci_serial_config_lock_set(&cfg, &lock);
    hs_common_pci_serial_config_lock_get(&cfg, &lock_out);
    HS_PCI_TEST_CHECK(lock_out.lock == lock.lock && lock_out.unlock == lock.unlock &&
            lock_out.usr == lock.usr);
    hs_common_pci_serial_config_msi_set(&cfg, hs_pci_test_msi_cb, &g_msi);
    hs_common_pci_serial_config_msi_get(&cfg, &msi, &usr);
    HS_PCI_TEST_CHECK(msi == hs_pci_test_msi_cb && usr == &g_msi);
    hs_common_pci_serial_config_intx_set(&cfg, hs_pci_test_intx_cb, &g_intx);
    hs_common_pci_serial_config_intx_get(&cfg, &intx, &usr);
    HS_PCI_TEST_CHECK(intx == hs_pci_test_intx_cb && usr == &g_intx);
    hs_common_pci_serial_config_ids_set(&cfg, 0x1357, 0x2468, 0x369c, 0x48ae, 0x03);
    hs_common_pci_serial_config_ids_get(&cfg, &vendor, &device, &sub_vendor,
            &sub_id, &revision);
    HS_PCI_TEST_CHECK(vendor == 0x1357 && device == 0x2468 && sub_vendor == 0x369c &&
            sub_id == 0x48ae && revision == 0x03);
    hs_common_pci_serial_config_io_set(&cfg, g_serial_io_cb, &g_usr);
    hs_common_pci_serial_config_io_get(&cfg, &io, &usr);
    HS_PCI_TEST_CHECK(io == g_serial_io_cb && usr == &g_usr);
    hs_common_pci_serial_config_clk_freq_set(&cfg, 115200);
    HS_PCI_TEST_CHECK(hs_common_pci_serial_config_clk_freq_get(&cfg) == 115200);
    hs_common_pci_serial_config_msi_enable_set(&cfg, true);
    HS_PCI_TEST_CHECK(hs_common_pci_serial_config_msi_enable_get(&cfg));
    hs_common_pci_serial_config_msi_enable_set(&cfg, false);
    HS_PCI_TEST_CHECK(!hs_common_pci_serial_config_msi_enable_get(&cfg));
    return true;
}

static bool run(void)
{
    return test_capability_configs() && test_serial_config();
}

int main(void)
{
    return run() ? 0 : 1;
}
