#include "hs_pci_usb_test_common.h"

static hs_common_pci_xhci_t g_dev;
static hs_common_usb_hid_mouse_t g_mouse;

static void cmd_wr(uint32_t addr, uint64_t param, uint32_t type, uint8_t slot)
{
    uint32_t ctrl = (type << HS_COMMON_USB_XHCI_TRB_TYPE_SHIFT) | 1u | ((uint32_t)slot << 24);
    hs_pci_usb_test_trb_write(addr, param, 0, ctrl);
}

static bool run(void)
{
    hs_pci_test_mem_t mem;
    hs_pci_test_mem_init(&mem);
    hs_pci_test_lock_t lock;
    hs_pci_test_lock_init(&lock);
    hs_usb_test_lock_t ulock;
    hs_usb_test_lock_init(&ulock);
    hs_common_usb_lock_t usb_lock;
    hs_usb_test_lock_get(&ulock, &usb_lock);
    hs_pci_test_intx_t intx;
    hs_pci_test_intx_init(&intx, &lock);
    hs_common_pci_xhci_config_t cfg;
    memset(&cfg, 0, sizeof(cfg));
    cfg.mem = hs_pci_test_mem_guest(&mem);
    cfg.lock = hs_pci_test_lock_get(&lock);
    cfg.usb_lock = usb_lock;
    cfg.intx = hs_pci_test_intx_cb;
    cfg.intx_usr = &intx;
    HS_PCI_TEST_CHECK(hs_common_pci_xhci_init(&g_dev, &cfg) == HS_COMMON_PCI_OK);
    hs_common_pci_device_t *dev = hs_common_pci_xhci_device_get(&g_dev);
    HS_PCI_TEST_CHECK(hs_pci_test_bar_map32(dev, 0, 0x40000000u) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_pci_test_cmd_enable(dev, HS_COMMON_PCI_CMD_MEMORY | HS_COMMON_PCI_CMD_BUS_MASTER) == HS_COMMON_PCI_OK);
    hs_common_usb_hid_config_t hcfg;
    memset(&hcfg, 0, sizeof(hcfg));
    HS_PCI_TEST_CHECK(hs_common_usb_hid_mouse_init(&g_mouse, &hcfg) == HS_COMMON_USB_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_xhci_usb_attach(&g_dev, 0,
            hs_common_usb_hid_mouse_device_get(&g_mouse)) == HS_COMMON_USB_OK);
    hs_pci_usb_test_conf_event_ring(dev, 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, HS_COMMON_USB_XHCI_PORT_BASE, 4,
            HS_COMMON_USB_XHCI_PORTSC_PP | HS_COMMON_USB_XHCI_PORTSC_CSC) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, HS_COMMON_USB_XHCI_OP_CRCR, 4, 0x4000 | 1) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, HS_COMMON_USB_XHCI_OP_CRCR + 4, 4, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, HS_COMMON_USB_XHCI_OP_USBCMD, 4,
            HS_COMMON_USB_XHCI_CMD_RS | HS_COMMON_USB_XHCI_CMD_INTE) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, HS_COMMON_USB_XHCI_OP_DCBAAP, 4, 0x3000) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, HS_COMMON_USB_XHCI_OP_DCBAAP + 4, 4, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, HS_COMMON_USB_XHCI_OP_CONFIG, 4, 8) == HS_COMMON_PCI_OK);
    hs_pci_usb_test_buf_wr64(0x3000 + 8, 0x2000);
    hs_pci_usb_test_buf_wr32(0x5000, 0);
    hs_pci_usb_test_buf_wr32(0x5004, 3);
    hs_pci_usb_test_buf_wr32(0x5020, 1u << 27);
    hs_pci_usb_test_buf_wr32(0x5024, 1u << 16);
    hs_pci_usb_test_buf_wr32(0x5044, (4u << 3) | (64u << 16));
    hs_pci_usb_test_buf_wr32(0x5048, 0x6000 | 1u);
    cmd_wr(0x4000, 0, HS_COMMON_USB_XHCI_TRB_ENABLE_SLOT, 0);
    cmd_wr(0x4010, 0x5000, HS_COMMON_USB_XHCI_TRB_ADDRESS_DEVICE, 1);
    hs_pci_usb_test_buf_wr32(0x5100, 0);
    hs_pci_usb_test_buf_wr32(0x5104, 1u << 3);
    hs_pci_usb_test_buf_wr32(0x5120, 3u << 27);
    hs_pci_usb_test_buf_wr32(0x5180, 7u << 16);
    hs_pci_usb_test_buf_wr32(0x5184, (7u << 3) | (8u << 16));
    hs_pci_usb_test_buf_wr32(0x5188, 0x7000 | 1u);
    cmd_wr(0x4020, 0x5100, HS_COMMON_USB_XHCI_TRB_CONFIGURE_ENDPOINT, 1);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, HS_COMMON_USB_XHCI_IMAN, 4, HS_COMMON_USB_XHCI_IMAN_IE) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, HS_COMMON_USB_XHCI_DOORBELL_BASE, 4, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(intx.calls == 1 && intx.level == 1 && intx.in_lock_calls == 0);
    uint64_t evp = 0; uint32_t evs = 0, evc = 0;
    evp = hs_common_pci_load_le64(hs_pci_test_mem_buf + 0x9000);
    evs = hs_common_pci_load_le32(hs_pci_test_mem_buf + 0x9008);
    evc = hs_common_pci_load_le32(hs_pci_test_mem_buf + 0x900c);
    HS_PCI_TEST_CHECK(((evc >> 10) & 0x3f) == HS_COMMON_USB_XHCI_TRB_COMMAND_COMPLETION);
    HS_PCI_TEST_CHECK(((evs >> 24) & 0xff) == HS_COMMON_USB_XHCI_CC_SUCCESS && evp == 0x4000);
    /* GET_DESCRIPTOR device */
    uint8_t setup8[8];
    setup8[0] = 0x80; setup8[1] = HS_COMMON_USB_REQ_GET_DESCRIPTOR;
    hs_common_pci_store_le16(setup8 + 2, 0x0100);
    hs_common_pci_store_le16(setup8 + 4, 0);
    hs_common_pci_store_le16(setup8 + 6, 18);
    uint64_t sp = ((uint64_t)hs_common_pci_load_le32(setup8)) |
                  ((uint64_t)hs_common_pci_load_le32(setup8 + 4) << 32);
    hs_pci_usb_test_trb_write(0x6000, sp, 8,
            (HS_COMMON_USB_XHCI_TRB_SETUP << 10) | HS_COMMON_USB_XHCI_TRB_IDT | HS_COMMON_USB_XHCI_TRB_CH | 1);
    hs_pci_usb_test_trb_write(0x6010, 0x6800, 18,
            (HS_COMMON_USB_XHCI_TRB_DATA << 10) | HS_COMMON_USB_XHCI_TRB_DIR | HS_COMMON_USB_XHCI_TRB_CH | 1);
    hs_pci_usb_test_trb_write(0x6020, 0, 0,
            (HS_COMMON_USB_XHCI_TRB_STATUS << 10) | HS_COMMON_USB_XHCI_TRB_IOC | 1);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, HS_COMMON_USB_XHCI_DOORBELL_BASE + 4, 4, 1) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_pci_test_mem_buf[0x6800] == 18 && hs_pci_test_mem_buf[0x6801] == 1);
    /* 中断 IN 报告 */
    hs_pci_usb_test_trb_write(0x7000, 0x6900, 4,
            (HS_COMMON_USB_XHCI_TRB_NORMAL << 10) | HS_COMMON_USB_XHCI_TRB_IOC | 1);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, HS_COMMON_USB_XHCI_DOORBELL_BASE + 4, 4, 3) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_usb_hid_mouse_event(&g_mouse, 0x02, 1, -1, 0));
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, HS_COMMON_USB_XHCI_DOORBELL_BASE + 4, 4, 3) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_pci_test_mem_buf[0x6900] == 2 && hs_pci_test_mem_buf[0x6901] == 1 && hs_pci_test_mem_buf[0x6902] == 0xff);
    HS_PCI_TEST_CHECK(intx.rises >= 1 && intx.in_lock_calls == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_device_bar_write(dev, 0, HS_COMMON_USB_XHCI_IMAN, 4,
            HS_COMMON_USB_XHCI_IMAN_IP | HS_COMMON_USB_XHCI_IMAN_IE) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(intx.level == 0);
    HS_PCI_TEST_CHECK(lock.depth == 0 && lock.nested_lock_errors == 0 && lock.unlock_errors == 0);
    HS_PCI_TEST_CHECK(ulock.depth == 0 && ulock.nested_errors == 0 && ulock.unlock_errors == 0);
    hs_common_pci_xhci_deinit(&g_dev);
    hs_common_usb_hid_mouse_deinit(&g_mouse);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
