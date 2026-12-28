#include "hs_pci_test_common.h"

static hs_pci_test_mem_t g_mem;
static hs_pci_test_lock_t g_lock;
static hs_pci_test_msi_t g_msi;
static hs_pci_test_intx_t g_intx;
static hs_pci_test_host_irq_t g_host_irq;
static hs_common_pci_pcie_config_t g_pcie_cfg;
static uint8_t g_usr;

static uint8_t g_irq_map_cb(void *usr, hs_common_pci_bus_t *bus,
        hs_common_pci_device_t *dev, uint8_t pin_index)
{
    (void)usr;
    (void)bus;
    (void)dev;
    return pin_index;
}

static bool test_device_config(void)
{
    static hs_common_pci_device_config_t cfg;
    memset(&cfg, 0x5a, sizeof(cfg));
    hs_common_pci_device_config_init(&cfg);
    HS_PCI_TEST_CHECK(cfg.ops == NULL && cfg.usr == NULL);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_config_size_get(&cfg) ==
            HS_COMMON_PCI_CFG_SPACE_SIZE);
    HS_PCI_TEST_CHECK(!hs_common_pci_device_config_multifunction_get(&cfg));

    uint16_t vendor = 1, device = 1, sub_vendor = 1, sub_id = 1;
    uint8_t revision = 1, class_code = 1, subclass = 1, prog_if = 1;
    uint8_t header_type = 1, pin = 1;
    hs_common_pci_device_config_ids_get(&cfg, &vendor, &device, &sub_vendor,
            &sub_id, &revision);
    HS_PCI_TEST_CHECK(vendor == 0 && device == 0 && sub_vendor == 0 &&
            sub_id == 0 && revision == 0);
    hs_common_pci_device_config_class_get(&cfg, &class_code, &subclass, &prog_if);
    HS_PCI_TEST_CHECK(class_code == 0 && subclass == 0 && prog_if == 0);
    hs_common_pci_device_config_header_get(&cfg, &header_type, &pin);
    HS_PCI_TEST_CHECK(header_type == HS_COMMON_PCI_HEADER_TYPE_0 &&
            pin == HS_COMMON_PCI_INTERRUPT_PIN_INTA);

    hs_pci_test_mem_init(&g_mem);
    hs_pci_test_lock_init(&g_lock);
    hs_common_pci_guest_mem_t mem = hs_pci_test_mem_guest(&g_mem);
    hs_common_pci_lock_t lock = hs_pci_test_lock_get(&g_lock);
    hs_common_pci_guest_mem_t mem_out;
    hs_common_pci_lock_t lock_out;
    const hs_common_pci_device_ops_t *ops = NULL;
    void *usr = NULL;
    hs_common_pci_msi_send_callback_t msi = NULL;
    hs_common_pci_intx_callback_t intx = NULL;

    hs_common_pci_device_config_ops_set(&cfg, &hs_pci_test_device_ops, &g_usr);
    hs_common_pci_device_config_ops_get(&cfg, &ops, &usr);
    HS_PCI_TEST_CHECK(ops == &hs_pci_test_device_ops && usr == &g_usr);
    hs_common_pci_device_config_mem_set(&cfg, &mem);
    hs_common_pci_device_config_mem_get(&cfg, &mem_out);
    HS_PCI_TEST_CHECK(mem_out.read == mem.read && mem_out.write == mem.write &&
            mem_out.usr == mem.usr);
    hs_common_pci_device_config_lock_set(&cfg, &lock);
    hs_common_pci_device_config_lock_get(&cfg, &lock_out);
    HS_PCI_TEST_CHECK(lock_out.lock == lock.lock && lock_out.unlock == lock.unlock &&
            lock_out.usr == lock.usr);
    hs_common_pci_device_config_msi_set(&cfg, hs_pci_test_msi_cb, &g_msi);
    hs_common_pci_device_config_msi_get(&cfg, &msi, &usr);
    HS_PCI_TEST_CHECK(msi == hs_pci_test_msi_cb && usr == &g_msi);
    hs_common_pci_device_config_intx_set(&cfg, hs_pci_test_intx_cb, &g_intx);
    hs_common_pci_device_config_intx_get(&cfg, &intx, &usr);
    HS_PCI_TEST_CHECK(intx == hs_pci_test_intx_cb && usr == &g_intx);
    hs_common_pci_device_config_ids_set(&cfg, 0x1234, 0x5678, 0x9abc, 0xdef0, 0x11);
    hs_common_pci_device_config_ids_get(&cfg, &vendor, &device, &sub_vendor,
            &sub_id, &revision);
    HS_PCI_TEST_CHECK(vendor == 0x1234 && device == 0x5678 && sub_vendor == 0x9abc &&
            sub_id == 0xdef0 && revision == 0x11);
    hs_common_pci_device_config_class_set(&cfg, 0x0c, 0x03, 0x30);
    hs_common_pci_device_config_class_get(&cfg, &class_code, &subclass, &prog_if);
    HS_PCI_TEST_CHECK(class_code == 0x0c && subclass == 0x03 && prog_if == 0x30);
    hs_common_pci_device_config_header_set(&cfg, HS_COMMON_PCI_HEADER_TYPE_1,
            HS_COMMON_PCI_INTERRUPT_PIN_INTB);
    hs_common_pci_device_config_header_get(&cfg, &header_type, &pin);
    HS_PCI_TEST_CHECK(header_type == HS_COMMON_PCI_HEADER_TYPE_1 &&
            pin == HS_COMMON_PCI_INTERRUPT_PIN_INTB);
    hs_common_pci_device_config_multifunction_set(&cfg, true);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_multifunction_get(&cfg));
    hs_common_pci_device_config_multifunction_set(&cfg, false);
    HS_PCI_TEST_CHECK(!hs_common_pci_device_config_multifunction_get(&cfg));
    hs_common_pci_device_config_config_size_set(&cfg,
            HS_COMMON_PCI_CFG_SPACE_EXP_SIZE);
    HS_PCI_TEST_CHECK(hs_common_pci_device_config_config_size_get(&cfg) ==
            HS_COMMON_PCI_CFG_SPACE_EXP_SIZE);
    return true;
}

static bool test_endpoint_config(void)
{
    static hs_common_pci_endpoint_config_t cfg;
    memset(&cfg, 0x5a, sizeof(cfg));
    hs_common_pci_endpoint_config_init(&cfg);
    HS_PCI_TEST_CHECK(cfg.ops == NULL && cfg.usr == NULL);
    HS_PCI_TEST_CHECK(hs_common_pci_endpoint_config_config_size_get(&cfg) ==
            HS_COMMON_PCI_CFG_SPACE_SIZE);
    HS_PCI_TEST_CHECK(hs_common_pci_endpoint_config_interrupt_get(&cfg) ==
            HS_COMMON_PCI_INTERRUPT_PIN_INTA);
    bool pcie = true;
    const hs_common_pci_pcie_config_t *pcie_cfg = &g_pcie_cfg;
    hs_common_pci_endpoint_config_pcie_get(&cfg, &pcie, &pcie_cfg);
    HS_PCI_TEST_CHECK(!pcie && pcie_cfg == NULL);

    hs_pci_test_mem_init(&g_mem);
    hs_pci_test_lock_init(&g_lock);
    hs_common_pci_guest_mem_t mem = hs_pci_test_mem_guest(&g_mem);
    hs_common_pci_lock_t lock = hs_pci_test_lock_get(&g_lock);
    hs_common_pci_guest_mem_t mem_out;
    hs_common_pci_lock_t lock_out;
    const hs_common_pci_device_ops_t *ops = NULL;
    void *usr = NULL;
    hs_common_pci_msi_send_callback_t msi = NULL;
    hs_common_pci_intx_callback_t intx = NULL;
    uint16_t vendor = 0, device = 0, sub_vendor = 0, sub_id = 0;
    uint8_t revision = 0, class_code = 0, subclass = 0, prog_if = 0;

    hs_common_pci_endpoint_config_ops_set(&cfg, &hs_pci_test_device_ops, &g_usr);
    hs_common_pci_endpoint_config_ops_get(&cfg, &ops, &usr);
    HS_PCI_TEST_CHECK(ops == &hs_pci_test_device_ops && usr == &g_usr);
    hs_common_pci_endpoint_config_mem_set(&cfg, &mem);
    hs_common_pci_endpoint_config_mem_get(&cfg, &mem_out);
    HS_PCI_TEST_CHECK(mem_out.read == mem.read && mem_out.write == mem.write &&
            mem_out.usr == mem.usr);
    hs_common_pci_endpoint_config_lock_set(&cfg, &lock);
    hs_common_pci_endpoint_config_lock_get(&cfg, &lock_out);
    HS_PCI_TEST_CHECK(lock_out.lock == lock.lock && lock_out.unlock == lock.unlock &&
            lock_out.usr == lock.usr);
    hs_common_pci_endpoint_config_msi_set(&cfg, hs_pci_test_msi_cb, &g_msi);
    hs_common_pci_endpoint_config_msi_get(&cfg, &msi, &usr);
    HS_PCI_TEST_CHECK(msi == hs_pci_test_msi_cb && usr == &g_msi);
    hs_common_pci_endpoint_config_intx_set(&cfg, hs_pci_test_intx_cb, &g_intx);
    hs_common_pci_endpoint_config_intx_get(&cfg, &intx, &usr);
    HS_PCI_TEST_CHECK(intx == hs_pci_test_intx_cb && usr == &g_intx);
    hs_common_pci_endpoint_config_ids_set(&cfg, 0x1111, 0x2222, 0x3333, 0x4444, 0x05);
    hs_common_pci_endpoint_config_ids_get(&cfg, &vendor, &device, &sub_vendor,
            &sub_id, &revision);
    HS_PCI_TEST_CHECK(vendor == 0x1111 && device == 0x2222 && sub_vendor == 0x3333 &&
            sub_id == 0x4444 && revision == 0x05);
    hs_common_pci_endpoint_config_class_set(&cfg, 0x01, 0x08, 0x02);
    hs_common_pci_endpoint_config_class_get(&cfg, &class_code, &subclass, &prog_if);
    HS_PCI_TEST_CHECK(class_code == 0x01 && subclass == 0x08 && prog_if == 0x02);
    hs_common_pci_endpoint_config_interrupt_set(&cfg, HS_COMMON_PCI_INTERRUPT_PIN_INTD);
    HS_PCI_TEST_CHECK(hs_common_pci_endpoint_config_interrupt_get(&cfg) ==
            HS_COMMON_PCI_INTERRUPT_PIN_INTD);
    hs_common_pci_endpoint_config_config_size_set(&cfg,
            HS_COMMON_PCI_CFG_SPACE_EXP_SIZE);
    HS_PCI_TEST_CHECK(hs_common_pci_endpoint_config_config_size_get(&cfg) ==
            HS_COMMON_PCI_CFG_SPACE_EXP_SIZE);
    hs_common_pci_endpoint_config_pcie_set(&cfg, true, &g_pcie_cfg);
    hs_common_pci_endpoint_config_pcie_get(&cfg, &pcie, &pcie_cfg);
    HS_PCI_TEST_CHECK(pcie && pcie_cfg == &g_pcie_cfg);
    hs_common_pci_endpoint_config_pcie_set(&cfg, false, NULL);
    hs_common_pci_endpoint_config_pcie_get(&cfg, &pcie, &pcie_cfg);
    HS_PCI_TEST_CHECK(!pcie && pcie_cfg == NULL);
    return true;
}

static bool test_bridge_config(void)
{
    static hs_common_pci_bridge_config_t cfg;
    memset(&cfg, 0x5a, sizeof(cfg));
    hs_common_pci_bridge_config_init(&cfg);
    HS_PCI_TEST_CHECK(hs_common_pci_bridge_config_config_size_get(&cfg) == 0);
    hs_common_pci_bridge_type_t type = HS_COMMON_PCI_BRIDGE_TYPE_PCIE_ROOT_PORT;
    uint8_t secondary = 1, subordinate = 1;
    hs_common_pci_bridge_config_bus_get(&cfg, &type, &secondary, &subordinate);
    HS_PCI_TEST_CHECK(type == HS_COMMON_PCI_BRIDGE_TYPE_PCI &&
            secondary == 0 && subordinate == 0);

    hs_pci_test_mem_init(&g_mem);
    hs_pci_test_lock_init(&g_lock);
    hs_common_pci_guest_mem_t mem = hs_pci_test_mem_guest(&g_mem);
    hs_common_pci_lock_t lock = hs_pci_test_lock_get(&g_lock);
    hs_common_pci_guest_mem_t mem_out;
    hs_common_pci_lock_t lock_out;
    hs_common_pci_msi_send_callback_t msi = NULL;
    hs_common_pci_intx_callback_t intx = NULL;
    void *usr = NULL;
    uint16_t vendor = 0, device = 0, sub_vendor = 0, sub_id = 0;
    uint8_t revision = 0;
    static hs_common_pci_pcie_config_t pcie_in;
    static hs_common_pci_pcie_config_t pcie_out;
    pcie_in.port_type = HS_COMMON_PCI_PCIE_TYPE_ROOT_PORT;
    pcie_in.slot_implemented = 1;
    pcie_in.device_cap = 0x12345678;

    hs_common_pci_bridge_config_mem_set(&cfg, &mem);
    hs_common_pci_bridge_config_mem_get(&cfg, &mem_out);
    HS_PCI_TEST_CHECK(mem_out.read == mem.read && mem_out.write == mem.write &&
            mem_out.usr == mem.usr);
    hs_common_pci_bridge_config_lock_set(&cfg, &lock);
    hs_common_pci_bridge_config_lock_get(&cfg, &lock_out);
    HS_PCI_TEST_CHECK(lock_out.lock == lock.lock && lock_out.unlock == lock.unlock &&
            lock_out.usr == lock.usr);
    hs_common_pci_bridge_config_msi_set(&cfg, hs_pci_test_msi_cb, &g_msi);
    hs_common_pci_bridge_config_msi_get(&cfg, &msi, &usr);
    HS_PCI_TEST_CHECK(msi == hs_pci_test_msi_cb && usr == &g_msi);
    hs_common_pci_bridge_config_intx_set(&cfg, hs_pci_test_intx_cb, &g_intx);
    hs_common_pci_bridge_config_intx_get(&cfg, &intx, &usr);
    HS_PCI_TEST_CHECK(intx == hs_pci_test_intx_cb && usr == &g_intx);
    hs_common_pci_bridge_config_ids_set(&cfg, 0xaaaa, 0xbbbb, 0xcccc, 0xdddd, 0x02);
    hs_common_pci_bridge_config_ids_get(&cfg, &vendor, &device, &sub_vendor,
            &sub_id, &revision);
    HS_PCI_TEST_CHECK(vendor == 0xaaaa && device == 0xbbbb && sub_vendor == 0xcccc &&
            sub_id == 0xdddd && revision == 0x02);
    hs_common_pci_bridge_config_bus_set(&cfg,
            HS_COMMON_PCI_BRIDGE_TYPE_PCIE_UPSTREAM, 3, 9);
    hs_common_pci_bridge_config_bus_get(&cfg, &type, &secondary, &subordinate);
    HS_PCI_TEST_CHECK(type == HS_COMMON_PCI_BRIDGE_TYPE_PCIE_UPSTREAM &&
            secondary == 3 && subordinate == 9);
    hs_common_pci_bridge_config_config_size_set(&cfg,
            HS_COMMON_PCI_CFG_SPACE_EXP_SIZE);
    HS_PCI_TEST_CHECK(hs_common_pci_bridge_config_config_size_get(&cfg) ==
            HS_COMMON_PCI_CFG_SPACE_EXP_SIZE);
    hs_common_pci_bridge_config_pcie_cfg_set(&cfg, &pcie_in);
    hs_common_pci_bridge_config_pcie_cfg_get(&cfg, &pcie_out);
    HS_PCI_TEST_CHECK(pcie_out.port_type == pcie_in.port_type &&
            pcie_out.slot_implemented == pcie_in.slot_implemented &&
            pcie_out.device_cap == pcie_in.device_cap);
    return true;
}

static bool test_host_config(void)
{
    static hs_common_pci_host_config_t cfg;
    memset(&cfg, 0x5a, sizeof(cfg));
    hs_common_pci_host_config_init(&cfg);
    HS_PCI_TEST_CHECK(hs_common_pci_host_config_root_bus_get(&cfg) == 0);
    bool enable = true;
    uint64_t base = 1, size = 1;
    uint8_t start_bus = 1;
    uint16_t bus_count = 1;
    hs_common_pci_host_config_ecam_get(&cfg, &enable, &base, &size,
            &start_bus, &bus_count);
    HS_PCI_TEST_CHECK(!enable && base == 0 && size == 0 && start_bus == 0 &&
            bus_count == 0);
    uint16_t addr_port = 0, data_port = 0;
    hs_common_pci_host_config_legacy_get(&cfg, &enable, &addr_port, &data_port);
    HS_PCI_TEST_CHECK(!enable &&
            addr_port == HS_COMMON_PCI_HOST_CFG_ADDR_PORT_DEFAULT &&
            data_port == HS_COMMON_PCI_HOST_CFG_DATA_PORT_DEFAULT);
    HS_PCI_TEST_CHECK(hs_common_pci_host_config_window_get(&cfg, 0, &base, &size));
    HS_PCI_TEST_CHECK(base == 0 && size == 0);

    hs_pci_test_lock_init(&g_lock);
    hs_common_pci_lock_t lock = hs_pci_test_lock_get(&g_lock);
    hs_common_pci_lock_t lock_out;
    hs_common_pci_host_irq_callback_t irq = NULL;
    hs_common_pci_host_irq_map_callback_t irq_map = NULL;
    void *usr = NULL;
    hs_common_pci_host_config_lock_set(&cfg, &lock);
    hs_common_pci_host_config_lock_get(&cfg, &lock_out);
    HS_PCI_TEST_CHECK(lock_out.lock == lock.lock && lock_out.unlock == lock.unlock &&
            lock_out.usr == lock.usr);
    hs_common_pci_host_config_root_bus_set(&cfg, 7);
    HS_PCI_TEST_CHECK(hs_common_pci_host_config_root_bus_get(&cfg) == 7);
    hs_common_pci_host_config_ecam_set(&cfg, true, 0xe0000000ull,
            0x10000000ull, 0, 256);
    hs_common_pci_host_config_ecam_get(&cfg, &enable, &base, &size,
            &start_bus, &bus_count);
    HS_PCI_TEST_CHECK(enable && base == 0xe0000000ull && size == 0x10000000ull &&
            start_bus == 0 && bus_count == 256);
    hs_common_pci_host_config_legacy_set(&cfg, true, 0x8000, 0x8004);
    hs_common_pci_host_config_legacy_get(&cfg, &enable, &addr_port, &data_port);
    HS_PCI_TEST_CHECK(enable && addr_port == 0x8000 && data_port == 0x8004);
    HS_PCI_TEST_CHECK(hs_common_pci_host_config_window_set(&cfg, 0,
            0x10000000ull, 0x10000ull));
    HS_PCI_TEST_CHECK(hs_common_pci_host_config_window_get(&cfg, 0, &base, &size));
    HS_PCI_TEST_CHECK(base == 0x10000000ull && size == 0x10000ull);
    HS_PCI_TEST_CHECK(!hs_common_pci_host_config_window_set(&cfg,
            HS_COMMON_PCI_HOST_WINDOWS_MAX, 0, 0x1000));
    HS_PCI_TEST_CHECK(!hs_common_pci_host_config_window_get(&cfg,
            HS_COMMON_PCI_HOST_WINDOWS_MAX, &base, &size));
    hs_common_pci_host_config_irq_set(&cfg, hs_pci_test_host_irq_cb,
            g_irq_map_cb, &g_host_irq);
    hs_common_pci_host_config_irq_get(&cfg, &irq, &irq_map, &usr);
    HS_PCI_TEST_CHECK(irq == hs_pci_test_host_irq_cb && irq_map == g_irq_map_cb &&
            usr == &g_host_irq);
    return true;
}

static bool run(void)
{
    return test_device_config() && test_endpoint_config() &&
           test_bridge_config() && test_host_config();
}

int main(void)
{
    return run() ? 0 : 1;
}
