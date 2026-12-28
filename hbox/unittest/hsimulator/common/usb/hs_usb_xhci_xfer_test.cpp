#include "hs_usb_xhci_test_common.h"

static hs_common_usb_xhci_t g_xhci;
static hs_common_usb_hid_mouse_t g_mouse;

static void cmd_wr(uint32_t addr, uint64_t param, uint32_t type, uint8_t slot, uint8_t ep)
{
    uint32_t ctrl = hs_usb_test_trb_ctrl(type, 0);
    ctrl |= ((uint32_t)slot << 24) | ((uint32_t)ep << 16);
    hs_usb_test_trb_write(addr, param, 0, ctrl);
}

static bool run(void)
{
    hs_usb_test_mem_t mem;
    hs_usb_test_mem_init(&mem);
    hs_common_usb_xhci_config_t cfg;
    memset(&cfg, 0, sizeof(cfg));
    cfg.mem = hs_usb_test_guest_mem(&mem);
    HS_USB_TEST_CHECK(hs_common_usb_xhci_init(&g_xhci, &cfg) == HS_COMMON_USB_OK);
    hs_common_usb_hid_config_t hcfg;
    memset(&hcfg, 0, sizeof(hcfg));
    HS_USB_TEST_CHECK(hs_common_usb_hid_mouse_init(&g_mouse, &hcfg) == HS_COMMON_USB_OK);
    HS_USB_TEST_CHECK(hs_common_usb_xhci_usb_attach(&g_xhci, 0,
            hs_common_usb_hid_mouse_device_get(&g_mouse)) == HS_COMMON_USB_OK);
    hs_usb_test_xhci_event_ring_setup(&g_xhci);
    hs_common_usb_xhci_mmio_write(&g_xhci, HS_COMMON_USB_XHCI_PORT_BASE, 4,
            HS_COMMON_USB_XHCI_PORTSC_PP | HS_COMMON_USB_XHCI_PORTSC_CSC);
    hs_usb_test_xhci_cmd_ring_setup(&g_xhci, 0x4000);
    hs_common_usb_xhci_mmio_write(&g_xhci, HS_COMMON_USB_XHCI_OP_USBCMD, 4, HS_COMMON_USB_XHCI_CMD_RS);

    hs_usb_test_mem_write_le64(0x3000 + 8, 0x2000);
    hs_common_usb_xhci_mmio_write(&g_xhci, HS_COMMON_USB_XHCI_OP_DCBAAP, 4, 0x3000);
    hs_common_usb_xhci_mmio_write(&g_xhci, HS_COMMON_USB_XHCI_OP_DCBAAP + 4, 4, 0);
    hs_common_usb_xhci_mmio_write(&g_xhci, HS_COMMON_USB_XHCI_OP_CONFIG, 4, 8);
    hs_usb_test_mem_write_le32(0x5000, 0);
    hs_usb_test_mem_write_le32(0x5004, 0x3);
    hs_usb_test_mem_write_le32(0x5020, 1u << 27);
    hs_usb_test_mem_write_le32(0x5024, 1u << 16);
    hs_usb_test_mem_write_le32(0x5044, (4u << 3) | (64u << 16));
    hs_usb_test_mem_write_le32(0x5048, 0x6000 | 1u);
    cmd_wr(0x4000, 0, HS_COMMON_USB_XHCI_TRB_ENABLE_SLOT, 0, 0);
    cmd_wr(0x4010, 0x5000, HS_COMMON_USB_XHCI_TRB_ADDRESS_DEVICE, 1, 0);
    hs_usb_test_mem_write_le32(0x5100, 0);
    hs_usb_test_mem_write_le32(0x5104, 1u << 3);
    hs_usb_test_mem_write_le32(0x5120, 3u << 27);
    hs_usb_test_mem_write_le32(0x5180, 7u << 16);
    hs_usb_test_mem_write_le32(0x5184, (7u << 3) | (8u << 16));
    hs_usb_test_mem_write_le32(0x5188, 0x7000 | 1u);
    cmd_wr(0x4020, 0x5100, HS_COMMON_USB_XHCI_TRB_CONFIGURE_ENDPOINT, 1, 0);
    hs_common_usb_xhci_mmio_write(&g_xhci, HS_COMMON_USB_XHCI_DOORBELL_BASE, 4, 0);
    HS_USB_TEST_CHECK((hs_common_usb_xhci_mmio_read(&g_xhci, HS_COMMON_USB_XHCI_OP_USBSTS, 4) & HS_COMMON_USB_XHCI_STS_HCE) == 0);

    /* EP0 控制 GET_DESCRIPTOR device */
    uint8_t setup8[8];
    setup8[0] = 0x80; setup8[1] = HS_COMMON_USB_REQ_GET_DESCRIPTOR;
    hs_common_usb_store_le16(setup8 + 2, 0x0100);
    hs_common_usb_store_le16(setup8 + 4, 0);
    hs_common_usb_store_le16(setup8 + 6, 18);
    uint64_t setup_param = hs_common_usb_load_le64(setup8);
    hs_usb_test_trb_write(0x6000, setup_param, 8,
            hs_usb_test_trb_ctrl(HS_COMMON_USB_XHCI_TRB_SETUP, HS_COMMON_USB_XHCI_TRB_IDT | HS_COMMON_USB_XHCI_TRB_CH));
    hs_usb_test_trb_write(0x6010, 0x6800, 18,
            hs_usb_test_trb_ctrl(HS_COMMON_USB_XHCI_TRB_DATA, HS_COMMON_USB_XHCI_TRB_DIR | HS_COMMON_USB_XHCI_TRB_CH));
    hs_usb_test_trb_write(0x6020, 0, 0,
            hs_usb_test_trb_ctrl(HS_COMMON_USB_XHCI_TRB_STATUS, HS_COMMON_USB_XHCI_TRB_IOC));
    hs_common_usb_xhci_mmio_write(&g_xhci, HS_COMMON_USB_XHCI_DOORBELL_BASE + 4, 4, 1);
    HS_USB_TEST_CHECK(hs_usb_test_mem_buf[0x6800] == 18 && hs_usb_test_mem_buf[0x6801] == 1);
    HS_USB_TEST_CHECK(hs_usb_test_mem_buf[0x6802] == 0 && hs_usb_test_mem_buf[0x6803] == 2);
    uint64_t param; uint32_t status, control;
    hs_usb_test_trb_read(0x9000 + 3 * 16, &param, &status, &control);
    HS_USB_TEST_CHECK(((control >> 10) & 0x3f) == HS_COMMON_USB_XHCI_TRB_TRANSFER_EVENT);
    HS_USB_TEST_CHECK(((status >> 24) & 0xff) == HS_COMMON_USB_XHCI_CC_SUCCESS);
    HS_USB_TEST_CHECK(param == 0x6020 && (status & 0x1ffffu) == 0);
    HS_USB_TEST_CHECK(hs_common_usb_load_le32(hs_usb_test_mem_buf + 0x2028) == 0x6010u | 1u);

    /* EP1 IN 中断传输：NAK -> 注入报告 -> Short Packet 事件 */
    hs_usb_test_trb_write(0x7000, 0x6900, 4,
            hs_usb_test_trb_ctrl(HS_COMMON_USB_XHCI_TRB_NORMAL, HS_COMMON_USB_XHCI_TRB_IOC));
    hs_common_usb_xhci_mmio_write(&g_xhci, HS_COMMON_USB_XHCI_DOORBELL_BASE + 4, 4, 3);
    hs_usb_test_trb_read(0x9000 + 4 * 16, &param, &status, &control);
    HS_USB_TEST_CHECK((control & 1u) == 0);
    HS_USB_TEST_CHECK(hs_common_usb_hid_mouse_event(&g_mouse, 0x01, 2, 3, 0));
    hs_common_usb_xhci_mmio_write(&g_xhci, HS_COMMON_USB_XHCI_DOORBELL_BASE + 4, 4, 3);
    HS_USB_TEST_CHECK(hs_usb_test_mem_buf[0x6900] == 1 && hs_usb_test_mem_buf[0x6901] == 2 &&
            hs_usb_test_mem_buf[0x6902] == 3 && hs_usb_test_mem_buf[0x6903] == 0);
    hs_usb_test_trb_read(0x9000 + 4 * 16, &param, &status, &control);
    HS_USB_TEST_CHECK(((control >> 10) & 0x3f) == HS_COMMON_USB_XHCI_TRB_TRANSFER_EVENT);
    HS_USB_TEST_CHECK(((status >> 24) & 0xff) == HS_COMMON_USB_XHCI_CC_SUCCESS);
    HS_USB_TEST_CHECK(param == 0x7000);
    HS_USB_TEST_CHECK(hs_common_usb_load_le32(hs_usb_test_mem_buf + 0x2068) == (0x7010u | 1u));
    /* 第二个 TD：请求 8 字节但设备报告 4 字节 -> Short Packet */
    hs_usb_test_trb_write(0x7010, 0x6980, 8,
            hs_usb_test_trb_ctrl(HS_COMMON_USB_XHCI_TRB_NORMAL, HS_COMMON_USB_XHCI_TRB_IOC));
    HS_USB_TEST_CHECK(hs_common_usb_hid_mouse_move(&g_mouse, 4, 5));
    hs_common_usb_xhci_mmio_write(&g_xhci, HS_COMMON_USB_XHCI_DOORBELL_BASE + 4, 4, 3);
    hs_usb_test_trb_read(0x9000 + 5 * 16, &param, &status, &control);
    HS_USB_TEST_CHECK(((status >> 24) & 0xff) == HS_COMMON_USB_XHCI_CC_SHORT_PACKET);
    HS_USB_TEST_CHECK((status & 0x1ffffu) == 4u && param == 0x7010);
    HS_USB_TEST_CHECK(hs_usb_test_mem_buf[0x6980] == 1 && hs_usb_test_mem_buf[0x6981] == 4);

    /* guest 内存失败 -> HCE */
    mem.fail_read = 1;
    hs_common_usb_xhci_mmio_write(&g_xhci, HS_COMMON_USB_XHCI_DOORBELL_BASE + 4, 4, 3);
    mem.fail_read = 0;
    HS_USB_TEST_CHECK((hs_common_usb_xhci_mmio_read(&g_xhci, HS_COMMON_USB_XHCI_OP_USBSTS, 4) & HS_COMMON_USB_XHCI_STS_HCE) != 0);
    hs_common_usb_xhci_deinit(&g_xhci);
    hs_common_usb_hid_mouse_deinit(&g_mouse);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
