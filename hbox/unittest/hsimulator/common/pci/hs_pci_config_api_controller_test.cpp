#include "hs_pci_test_common.h"

static hs_pci_test_mem_t g_mem;
static hs_pci_test_lock_t g_lock;
static hs_pci_test_msi_t g_msi;
static hs_pci_test_intx_t g_intx;
static hs_common_pci_ac97_backend_t g_ac97_backend;
static hs_common_virtio_device_t g_vdev;
static uint8_t g_usr;

static void g_usb_lock_cb(hs_common_usb_lock_t *lock)
{
    (void)lock;
}

static void g_usb_unlock_cb(hs_common_usb_lock_t *lock)
{
    (void)lock;
}

static void init_common_io(void)
{
    hs_pci_test_mem_init(&g_mem);
    hs_pci_test_lock_init(&g_lock);
    hs_pci_test_msi_init(&g_msi);
    hs_pci_test_intx_init(&g_intx, &g_lock);
}

static bool test_ac97_config(void)
{
    static hs_common_pci_ac97_config_t cfg;
    memset(&cfg, 0x5a, sizeof(cfg));
    hs_common_pci_ac97_config_init(&cfg);
    HS_PCI_TEST_CHECK(hs_common_pci_ac97_config_backend_get(&cfg) == NULL);
    HS_PCI_TEST_CHECK(hs_common_pci_ac97_config_max_bdl_per_loop_get(&cfg) == 0);
    HS_PCI_TEST_CHECK(!hs_common_pci_ac97_config_msi_enable_get(&cfg));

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
    g_ac97_backend.usr = &g_usr;

    hs_common_pci_ac97_config_mem_set(&cfg, &mem);
    hs_common_pci_ac97_config_mem_get(&cfg, &mem_out);
    HS_PCI_TEST_CHECK(mem_out.read == mem.read && mem_out.write == mem.write &&
            mem_out.usr == mem.usr);
    hs_common_pci_ac97_config_lock_set(&cfg, &lock);
    hs_common_pci_ac97_config_lock_get(&cfg, &lock_out);
    HS_PCI_TEST_CHECK(lock_out.lock == lock.lock && lock_out.unlock == lock.unlock &&
            lock_out.usr == lock.usr);
    hs_common_pci_ac97_config_msi_set(&cfg, hs_pci_test_msi_cb, &g_msi);
    hs_common_pci_ac97_config_msi_get(&cfg, &msi, &usr);
    HS_PCI_TEST_CHECK(msi == hs_pci_test_msi_cb && usr == &g_msi);
    hs_common_pci_ac97_config_intx_set(&cfg, hs_pci_test_intx_cb, &g_intx);
    hs_common_pci_ac97_config_intx_get(&cfg, &intx, &usr);
    HS_PCI_TEST_CHECK(intx == hs_pci_test_intx_cb && usr == &g_intx);
    hs_common_pci_ac97_config_ids_set(&cfg, 0x8086, 0x2415, 0x1af4, 0x1100, 0x01);
    hs_common_pci_ac97_config_ids_get(&cfg, &vendor, &device, &sub_vendor,
            &sub_id, &revision);
    HS_PCI_TEST_CHECK(vendor == 0x8086 && device == 0x2415 && sub_vendor == 0x1af4 &&
            sub_id == 0x1100 && revision == 0x01);
    hs_common_pci_ac97_config_backend_set(&cfg, &g_ac97_backend);
    HS_PCI_TEST_CHECK(hs_common_pci_ac97_config_backend_get(&cfg) == &g_ac97_backend);
    hs_common_pci_ac97_config_max_bdl_per_loop_set(&cfg, 16);
    HS_PCI_TEST_CHECK(hs_common_pci_ac97_config_max_bdl_per_loop_get(&cfg) == 16);
    hs_common_pci_ac97_config_msi_enable_set(&cfg, true);
    HS_PCI_TEST_CHECK(hs_common_pci_ac97_config_msi_enable_get(&cfg));
    hs_common_pci_ac97_config_msi_enable_set(&cfg, false);
    HS_PCI_TEST_CHECK(!hs_common_pci_ac97_config_msi_enable_get(&cfg));
    return true;
}

static bool test_virtio_config(void)
{
    static hs_common_pci_virtio_config_t cfg;
    memset(&cfg, 0x5a, sizeof(cfg));
    hs_common_pci_virtio_config_init(&cfg);
    HS_PCI_TEST_CHECK(hs_common_pci_virtio_config_vdev_get(&cfg) == NULL);
    HS_PCI_TEST_CHECK(hs_common_pci_virtio_config_transport_version_get(&cfg) == 0);
    HS_PCI_TEST_CHECK(!hs_common_pci_virtio_config_msi_enable_get(&cfg));

    init_common_io();
    hs_common_pci_lock_t lock = hs_pci_test_lock_get(&g_lock);
    hs_common_pci_lock_t lock_out;
    hs_common_pci_msi_send_callback_t msi = NULL;
    hs_common_pci_intx_callback_t intx = NULL;
    void *usr = NULL;
    uint16_t vendor = 0, device = 0, sub_vendor = 0, sub_id = 0;
    uint8_t revision = 0, class_code = 0, subclass = 0, prog_if = 0;

    hs_common_pci_virtio_config_vdev_set(&cfg, &g_vdev);
    HS_PCI_TEST_CHECK(hs_common_pci_virtio_config_vdev_get(&cfg) == &g_vdev);
    hs_common_pci_virtio_config_lock_set(&cfg, &lock);
    hs_common_pci_virtio_config_lock_get(&cfg, &lock_out);
    HS_PCI_TEST_CHECK(lock_out.lock == lock.lock && lock_out.unlock == lock.unlock &&
            lock_out.usr == lock.usr);
    hs_common_pci_virtio_config_msi_set(&cfg, hs_pci_test_msi_cb, &g_msi);
    hs_common_pci_virtio_config_msi_get(&cfg, &msi, &usr);
    HS_PCI_TEST_CHECK(msi == hs_pci_test_msi_cb && usr == &g_msi);
    hs_common_pci_virtio_config_intx_set(&cfg, hs_pci_test_intx_cb, &g_intx);
    hs_common_pci_virtio_config_intx_get(&cfg, &intx, &usr);
    HS_PCI_TEST_CHECK(intx == hs_pci_test_intx_cb && usr == &g_intx);
    hs_common_pci_virtio_config_ids_set(&cfg, 0x1af4, 0x1040, 0x1af4, 0x0001, 0x02);
    hs_common_pci_virtio_config_ids_get(&cfg, &vendor, &device, &sub_vendor,
            &sub_id, &revision);
    HS_PCI_TEST_CHECK(vendor == 0x1af4 && device == 0x1040 && sub_vendor == 0x1af4 &&
            sub_id == 0x0001 && revision == 0x02);
    hs_common_pci_virtio_config_class_set(&cfg, 0x02, 0x00, 0x00);
    hs_common_pci_virtio_config_class_get(&cfg, &class_code, &subclass, &prog_if);
    HS_PCI_TEST_CHECK(class_code == 0x02 && subclass == 0x00 && prog_if == 0x00);
    hs_common_pci_virtio_config_transport_version_set(&cfg, 3);
    HS_PCI_TEST_CHECK(hs_common_pci_virtio_config_transport_version_get(&cfg) == 3);
    hs_common_pci_virtio_config_msi_enable_set(&cfg, true);
    HS_PCI_TEST_CHECK(hs_common_pci_virtio_config_msi_enable_get(&cfg));
    hs_common_pci_virtio_config_msi_enable_set(&cfg, false);
    HS_PCI_TEST_CHECK(!hs_common_pci_virtio_config_msi_enable_get(&cfg));
    return true;
}

static bool test_ehci_pci_config(void)
{
    static hs_common_pci_ehci_config_t cfg;
    memset(&cfg, 0x5a, sizeof(cfg));
    hs_common_pci_ehci_config_init(&cfg);
    HS_PCI_TEST_CHECK(hs_common_pci_ehci_config_interrupt_get(&cfg) == 0);
    HS_PCI_TEST_CHECK(!hs_common_pci_ehci_config_msi_enable_get(&cfg));
    uint32_t max_qh = 1, max_qtd = 1, uframes = 1;
    hs_common_pci_ehci_config_loop_budget_get(&cfg, &max_qh, &max_qtd, &uframes);
    HS_PCI_TEST_CHECK(max_qh == 0 && max_qtd == 0 && uframes == 0);

    init_common_io();
    hs_common_pci_guest_mem_t mem = hs_pci_test_mem_guest(&g_mem);
    hs_common_pci_lock_t lock = hs_pci_test_lock_get(&g_lock);
    hs_common_usb_lock_t usb_lock = {g_usb_lock_cb, g_usb_unlock_cb, &g_usr};
    hs_common_pci_guest_mem_t mem_out;
    hs_common_pci_lock_t lock_out;
    hs_common_usb_lock_t usb_lock_out;
    hs_common_pci_msi_send_callback_t msi = NULL;
    hs_common_pci_intx_callback_t intx = NULL;
    void *usr = NULL;
    uint16_t vendor = 0, device = 0, sub_vendor = 0, sub_id = 0;
    uint8_t revision = 0;

    hs_common_pci_ehci_config_mem_set(&cfg, &mem);
    hs_common_pci_ehci_config_mem_get(&cfg, &mem_out);
    HS_PCI_TEST_CHECK(mem_out.read == mem.read && mem_out.write == mem.write &&
            mem_out.usr == mem.usr);
    hs_common_pci_ehci_config_lock_set(&cfg, &lock);
    hs_common_pci_ehci_config_lock_get(&cfg, &lock_out);
    HS_PCI_TEST_CHECK(lock_out.lock == lock.lock && lock_out.unlock == lock.unlock &&
            lock_out.usr == lock.usr);
    hs_common_pci_ehci_config_usb_lock_set(&cfg, &usb_lock);
    hs_common_pci_ehci_config_usb_lock_get(&cfg, &usb_lock_out);
    HS_PCI_TEST_CHECK(usb_lock_out.lock == usb_lock.lock &&
            usb_lock_out.unlock == usb_lock.unlock &&
            usb_lock_out.usr == usb_lock.usr);
    hs_common_pci_ehci_config_msi_set(&cfg, hs_pci_test_msi_cb, &g_msi);
    hs_common_pci_ehci_config_msi_get(&cfg, &msi, &usr);
    HS_PCI_TEST_CHECK(msi == hs_pci_test_msi_cb && usr == &g_msi);
    hs_common_pci_ehci_config_intx_set(&cfg, hs_pci_test_intx_cb, &g_intx);
    hs_common_pci_ehci_config_intx_get(&cfg, &intx, &usr);
    HS_PCI_TEST_CHECK(intx == hs_pci_test_intx_cb && usr == &g_intx);
    hs_common_pci_ehci_config_ids_set(&cfg, 0x8086, 0x265c, 0x1af4, 0x1002, 0x09);
    hs_common_pci_ehci_config_ids_get(&cfg, &vendor, &device, &sub_vendor,
            &sub_id, &revision);
    HS_PCI_TEST_CHECK(vendor == 0x8086 && device == 0x265c && sub_vendor == 0x1af4 &&
            sub_id == 0x1002 && revision == 0x09);
    hs_common_pci_ehci_config_interrupt_set(&cfg, HS_COMMON_PCI_INTERRUPT_PIN_INTD);
    HS_PCI_TEST_CHECK(hs_common_pci_ehci_config_interrupt_get(&cfg) ==
            HS_COMMON_PCI_INTERRUPT_PIN_INTD);
    hs_common_pci_ehci_config_loop_budget_set(&cfg, 5, 6, 7);
    hs_common_pci_ehci_config_loop_budget_get(&cfg, &max_qh, &max_qtd, &uframes);
    HS_PCI_TEST_CHECK(max_qh == 5 && max_qtd == 6 && uframes == 7);
    hs_common_pci_ehci_config_msi_enable_set(&cfg, true);
    HS_PCI_TEST_CHECK(hs_common_pci_ehci_config_msi_enable_get(&cfg));
    hs_common_pci_ehci_config_msi_enable_set(&cfg, false);
    HS_PCI_TEST_CHECK(!hs_common_pci_ehci_config_msi_enable_get(&cfg));
    return true;
}

static bool test_xhci_pci_config(void)
{
    static hs_common_pci_xhci_config_t cfg;
    memset(&cfg, 0x5a, sizeof(cfg));
    hs_common_pci_xhci_config_init(&cfg);
    HS_PCI_TEST_CHECK(hs_common_pci_xhci_config_interrupt_get(&cfg) == 0);
    HS_PCI_TEST_CHECK(!hs_common_pci_xhci_config_msi_enable_get(&cfg));
    HS_PCI_TEST_CHECK(!hs_common_pci_xhci_config_msix_enable_get(&cfg));
    uint32_t max_cmds = 1, max_trbs = 1, max_td = 1, uframes = 1;
    hs_common_pci_xhci_config_loop_budget_get(&cfg, &max_cmds, &max_trbs,
            &max_td, &uframes);
    HS_PCI_TEST_CHECK(max_cmds == 0 && max_trbs == 0 && max_td == 0 &&
            uframes == 0);

    init_common_io();
    hs_common_pci_guest_mem_t mem = hs_pci_test_mem_guest(&g_mem);
    hs_common_pci_lock_t lock = hs_pci_test_lock_get(&g_lock);
    hs_common_usb_lock_t usb_lock = {g_usb_lock_cb, g_usb_unlock_cb, &g_usr};
    hs_common_pci_guest_mem_t mem_out;
    hs_common_pci_lock_t lock_out;
    hs_common_usb_lock_t usb_lock_out;
    hs_common_pci_msi_send_callback_t msi = NULL;
    hs_common_pci_intx_callback_t intx = NULL;
    void *usr = NULL;
    uint16_t vendor = 0, device = 0, sub_vendor = 0, sub_id = 0;
    uint8_t revision = 0;

    hs_common_pci_xhci_config_mem_set(&cfg, &mem);
    hs_common_pci_xhci_config_mem_get(&cfg, &mem_out);
    HS_PCI_TEST_CHECK(mem_out.read == mem.read && mem_out.write == mem.write &&
            mem_out.usr == mem.usr);
    hs_common_pci_xhci_config_lock_set(&cfg, &lock);
    hs_common_pci_xhci_config_lock_get(&cfg, &lock_out);
    HS_PCI_TEST_CHECK(lock_out.lock == lock.lock && lock_out.unlock == lock.unlock &&
            lock_out.usr == lock.usr);
    hs_common_pci_xhci_config_usb_lock_set(&cfg, &usb_lock);
    hs_common_pci_xhci_config_usb_lock_get(&cfg, &usb_lock_out);
    HS_PCI_TEST_CHECK(usb_lock_out.lock == usb_lock.lock &&
            usb_lock_out.unlock == usb_lock.unlock &&
            usb_lock_out.usr == usb_lock.usr);
    hs_common_pci_xhci_config_msi_set(&cfg, hs_pci_test_msi_cb, &g_msi);
    hs_common_pci_xhci_config_msi_get(&cfg, &msi, &usr);
    HS_PCI_TEST_CHECK(msi == hs_pci_test_msi_cb && usr == &g_msi);
    hs_common_pci_xhci_config_intx_set(&cfg, hs_pci_test_intx_cb, &g_intx);
    hs_common_pci_xhci_config_intx_get(&cfg, &intx, &usr);
    HS_PCI_TEST_CHECK(intx == hs_pci_test_intx_cb && usr == &g_intx);
    hs_common_pci_xhci_config_ids_set(&cfg, 0x1b36, 0x000d, 0x1af4, 0x1003, 0x0a);
    hs_common_pci_xhci_config_ids_get(&cfg, &vendor, &device, &sub_vendor,
            &sub_id, &revision);
    HS_PCI_TEST_CHECK(vendor == 0x1b36 && device == 0x000d && sub_vendor == 0x1af4 &&
            sub_id == 0x1003 && revision == 0x0a);
    hs_common_pci_xhci_config_interrupt_set(&cfg, HS_COMMON_PCI_INTERRUPT_PIN_INTA);
    HS_PCI_TEST_CHECK(hs_common_pci_xhci_config_interrupt_get(&cfg) ==
            HS_COMMON_PCI_INTERRUPT_PIN_INTA);
    hs_common_pci_xhci_config_loop_budget_set(&cfg, 11, 12, 13, 14);
    hs_common_pci_xhci_config_loop_budget_get(&cfg, &max_cmds, &max_trbs,
            &max_td, &uframes);
    HS_PCI_TEST_CHECK(max_cmds == 11 && max_trbs == 12 && max_td == 13 &&
            uframes == 14);
    hs_common_pci_xhci_config_msi_enable_set(&cfg, true);
    HS_PCI_TEST_CHECK(hs_common_pci_xhci_config_msi_enable_get(&cfg));
    hs_common_pci_xhci_config_msix_enable_set(&cfg, true);
    HS_PCI_TEST_CHECK(hs_common_pci_xhci_config_msix_enable_get(&cfg));
    hs_common_pci_xhci_config_msi_enable_set(&cfg, false);
    hs_common_pci_xhci_config_msix_enable_set(&cfg, false);
    HS_PCI_TEST_CHECK(!hs_common_pci_xhci_config_msi_enable_get(&cfg));
    HS_PCI_TEST_CHECK(!hs_common_pci_xhci_config_msix_enable_get(&cfg));
    return true;
}

static bool run(void)
{
    return test_ac97_config() && test_virtio_config() &&
           test_ehci_pci_config() && test_xhci_pci_config();
}

int main(void)
{
    return run() ? 0 : 1;
}
