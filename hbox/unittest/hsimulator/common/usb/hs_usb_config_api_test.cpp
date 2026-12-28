#include "hs_usb_test_common.h"

static hs_usb_test_mem_t g_mem;
static hs_usb_test_lock_t g_lock;
static hs_usb_test_irq_t g_irq;
static uint8_t g_usr;

static const hs_common_usb_device_ops_t g_usb_ops =
{
    NULL,
    NULL,
    NULL,
    NULL,
    NULL,
    NULL
};

static void init_common_io(void)
{
    hs_usb_test_mem_init(&g_mem);
    hs_usb_test_lock_init(&g_lock);
    hs_usb_test_irq_init(&g_irq);
}

static bool test_usb_device_config(void)
{
    static hs_common_usb_device_config_t cfg;
    memset(&cfg, 0x5a, sizeof(cfg));
    hs_common_usb_device_config_init(&cfg);
    const hs_common_usb_device_ops_t *ops = &g_usb_ops;
    void *usr = &g_usr;
    hs_common_usb_device_config_ops_get(&cfg, &ops, &usr);
    HS_USB_TEST_CHECK(ops == NULL && usr == NULL);
    HS_USB_TEST_CHECK(hs_common_usb_device_config_speed_get(&cfg) == 0);
    hs_common_usb_lock_t lock_out;
    memset(&lock_out, 0x5a, sizeof(lock_out));
    hs_common_usb_device_config_lock_get(&cfg, &lock_out);
    HS_USB_TEST_CHECK(lock_out.lock == NULL && lock_out.unlock == NULL &&
            lock_out.usr == NULL);

    init_common_io();
    hs_common_usb_lock_t lock;
    hs_usb_test_lock_get(&g_lock, &lock);
    hs_common_usb_device_config_ops_set(&cfg, &g_usb_ops, &g_usr);
    hs_common_usb_device_config_ops_get(&cfg, &ops, &usr);
    HS_USB_TEST_CHECK(ops == &g_usb_ops && usr == &g_usr);
    hs_common_usb_device_config_lock_set(&cfg, &lock);
    hs_common_usb_device_config_lock_get(&cfg, &lock_out);
    HS_USB_TEST_CHECK(lock_out.lock == lock.lock && lock_out.unlock == lock.unlock &&
            lock_out.usr == lock.usr);
    hs_common_usb_device_config_speed_set(&cfg, HS_COMMON_USB_SPEED_HIGH);
    HS_USB_TEST_CHECK(hs_common_usb_device_config_speed_get(&cfg) ==
            HS_COMMON_USB_SPEED_HIGH);
    return true;
}

static bool test_usb_hid_config(void)
{
    static hs_common_usb_hid_config_t cfg;
    memset(&cfg, 0x5a, sizeof(cfg));
    hs_common_usb_hid_config_init(&cfg);
    hs_common_usb_lock_t lock_out;
    memset(&lock_out, 0x5a, sizeof(lock_out));
    hs_common_usb_hid_config_lock_get(&cfg, &lock_out);
    HS_USB_TEST_CHECK(lock_out.lock == NULL && lock_out.unlock == NULL &&
            lock_out.usr == NULL);

    init_common_io();
    hs_common_usb_lock_t lock;
    hs_usb_test_lock_get(&g_lock, &lock);
    hs_common_usb_hid_config_lock_set(&cfg, &lock);
    hs_common_usb_hid_config_lock_get(&cfg, &lock_out);
    HS_USB_TEST_CHECK(lock_out.lock == lock.lock && lock_out.unlock == lock.unlock &&
            lock_out.usr == lock.usr);
    return true;
}

static bool test_usb_ehci_config(void)
{
    static hs_common_usb_ehci_config_t cfg;
    memset(&cfg, 0x5a, sizeof(cfg));
    hs_common_usb_ehci_config_init(&cfg);
    hs_common_usb_guest_mem_t mem_out;
    hs_common_usb_lock_t lock_out;
    hs_common_usb_irq_callback_t irq = hs_usb_test_irq_cb;
    void *usr = &g_irq;
    hs_common_usb_ehci_config_mem_get(&cfg, &mem_out);
    hs_common_usb_ehci_config_lock_get(&cfg, &lock_out);
    hs_common_usb_ehci_config_irq_get(&cfg, &irq, &usr);
    HS_USB_TEST_CHECK(mem_out.read == NULL && mem_out.write == NULL &&
            mem_out.usr == NULL);
    HS_USB_TEST_CHECK(lock_out.lock == NULL && lock_out.unlock == NULL &&
            lock_out.usr == NULL);
    HS_USB_TEST_CHECK(irq == NULL && usr == NULL);
    uint32_t max_qh = 1, max_qtd = 1, uframes = 1;
    hs_common_usb_ehci_config_loop_budget_get(&cfg, &max_qh, &max_qtd, &uframes);
    HS_USB_TEST_CHECK(max_qh == 0 && max_qtd == 0 && uframes == 0);

    init_common_io();
    hs_common_usb_guest_mem_t mem = hs_usb_test_guest_mem(&g_mem);
    hs_common_usb_lock_t lock;
    hs_usb_test_lock_get(&g_lock, &lock);
    hs_common_usb_ehci_config_mem_set(&cfg, &mem);
    hs_common_usb_ehci_config_mem_get(&cfg, &mem_out);
    HS_USB_TEST_CHECK(mem_out.read == mem.read && mem_out.write == mem.write &&
            mem_out.usr == mem.usr);
    hs_common_usb_ehci_config_lock_set(&cfg, &lock);
    hs_common_usb_ehci_config_lock_get(&cfg, &lock_out);
    HS_USB_TEST_CHECK(lock_out.lock == lock.lock && lock_out.unlock == lock.unlock &&
            lock_out.usr == lock.usr);
    hs_common_usb_ehci_config_irq_set(&cfg, hs_usb_test_irq_cb, &g_irq);
    hs_common_usb_ehci_config_irq_get(&cfg, &irq, &usr);
    HS_USB_TEST_CHECK(irq == hs_usb_test_irq_cb && usr == &g_irq);
    hs_common_usb_ehci_config_loop_budget_set(&cfg, 3, 4, 5);
    hs_common_usb_ehci_config_loop_budget_get(&cfg, &max_qh, &max_qtd, &uframes);
    HS_USB_TEST_CHECK(max_qh == 3 && max_qtd == 4 && uframes == 5);
    return true;
}

static bool test_usb_xhci_config(void)
{
    static hs_common_usb_xhci_config_t cfg;
    memset(&cfg, 0x5a, sizeof(cfg));
    hs_common_usb_xhci_config_init(&cfg);
    hs_common_usb_guest_mem_t mem_out;
    hs_common_usb_lock_t lock_out;
    hs_common_usb_irq_callback_t irq = hs_usb_test_irq_cb;
    void *usr = &g_irq;
    hs_common_usb_xhci_config_mem_get(&cfg, &mem_out);
    hs_common_usb_xhci_config_lock_get(&cfg, &lock_out);
    hs_common_usb_xhci_config_irq_get(&cfg, &irq, &usr);
    HS_USB_TEST_CHECK(mem_out.read == NULL && mem_out.write == NULL &&
            mem_out.usr == NULL);
    HS_USB_TEST_CHECK(lock_out.lock == NULL && lock_out.unlock == NULL &&
            lock_out.usr == NULL);
    HS_USB_TEST_CHECK(irq == NULL && usr == NULL);
    uint32_t max_cmds = 1, max_trbs = 1, max_td = 1, uframes = 1;
    hs_common_usb_xhci_config_loop_budget_get(&cfg, &max_cmds, &max_trbs,
            &max_td, &uframes);
    HS_USB_TEST_CHECK(max_cmds == 0 && max_trbs == 0 && max_td == 0 &&
            uframes == 0);

    init_common_io();
    hs_common_usb_guest_mem_t mem = hs_usb_test_guest_mem(&g_mem);
    hs_common_usb_lock_t lock;
    hs_usb_test_lock_get(&g_lock, &lock);
    hs_common_usb_xhci_config_mem_set(&cfg, &mem);
    hs_common_usb_xhci_config_mem_get(&cfg, &mem_out);
    HS_USB_TEST_CHECK(mem_out.read == mem.read && mem_out.write == mem.write &&
            mem_out.usr == mem.usr);
    hs_common_usb_xhci_config_lock_set(&cfg, &lock);
    hs_common_usb_xhci_config_lock_get(&cfg, &lock_out);
    HS_USB_TEST_CHECK(lock_out.lock == lock.lock && lock_out.unlock == lock.unlock &&
            lock_out.usr == lock.usr);
    hs_common_usb_xhci_config_irq_set(&cfg, hs_usb_test_irq_cb, &g_irq);
    hs_common_usb_xhci_config_irq_get(&cfg, &irq, &usr);
    HS_USB_TEST_CHECK(irq == hs_usb_test_irq_cb && usr == &g_irq);
    hs_common_usb_xhci_config_loop_budget_set(&cfg, 6, 7, 8, 9);
    hs_common_usb_xhci_config_loop_budget_get(&cfg, &max_cmds, &max_trbs,
            &max_td, &uframes);
    HS_USB_TEST_CHECK(max_cmds == 6 && max_trbs == 7 && max_td == 8 &&
            uframes == 9);
    return true;
}

static bool run(void)
{
    return test_usb_device_config() && test_usb_hid_config() &&
           test_usb_ehci_config() && test_usb_xhci_config();
}

int main(void)
{
    return run() ? 0 : 1;
}
