#include "hs_usb_test_common.h"

static hs_common_usb_ehci_t g_ehci;
static hs_common_usb_hid_keyboard_t g_kbd;

static void wr_qtd(uint32_t addr, uint32_t next, uint32_t alt, uint32_t token,
        uint32_t buf0)
{
    hs_usb_test_mem_write_le32(addr + 0, next);
    hs_usb_test_mem_write_le32(addr + 4, alt);
    hs_usb_test_mem_write_le32(addr + 8, token);
    hs_usb_test_mem_write_le32(addr + 12, buf0);
    for(uint32_t i = 1; i < 5; i++) hs_usb_test_mem_write_le32(addr + 12 + i * 4, 0);
}

static void wr_qh(uint32_t addr, uint32_t next, uint32_t epchar, uint32_t current,
        uint32_t next_qtd, uint32_t alt, uint32_t token, uint32_t buf0)
{
    hs_usb_test_mem_write_le32(addr + 0, next);
    hs_usb_test_mem_write_le32(addr + 4, epchar);
    hs_usb_test_mem_write_le32(addr + 8, 0);
    hs_usb_test_mem_write_le32(addr + 12, current);
    hs_usb_test_mem_write_le32(addr + 16, next_qtd);
    hs_usb_test_mem_write_le32(addr + 20, alt);
    hs_usb_test_mem_write_le32(addr + 24, token);
    hs_usb_test_mem_write_le32(addr + 28, buf0);
    for(uint32_t i = 1; i < 5; i++) hs_usb_test_mem_write_le32(addr + 28 + i * 4, 0);
}

static uint32_t rd32(uint32_t addr)
{
    return hs_common_usb_load_le32(hs_usb_test_mem_buf + addr);
}

static bool run(void)
{
    hs_usb_test_mem_t mem;
    hs_usb_test_mem_init(&mem);
    hs_common_usb_ehci_config_t cfg;
    memset(&cfg, 0, sizeof(cfg));
    cfg.mem = hs_usb_test_guest_mem(&mem);
    HS_USB_TEST_CHECK(hs_common_usb_ehci_init(&g_ehci, &cfg) == HS_COMMON_USB_OK);
    hs_common_usb_hid_config_t hcfg;
    memset(&hcfg, 0, sizeof(hcfg));
    HS_USB_TEST_CHECK(hs_common_usb_hid_keyboard_init(&g_kbd, &hcfg) == HS_COMMON_USB_OK);
    HS_USB_TEST_CHECK(hs_common_usb_ehci_usb_attach(&g_ehci, 0,
            hs_common_usb_hid_keyboard_device_get(&g_kbd)) == HS_COMMON_USB_OK);

    uint32_t setup = 0x3000;
    hs_usb_test_mem_buf[setup + 0] = 0x80;
    hs_usb_test_mem_buf[setup + 1] = HS_COMMON_USB_REQ_GET_DESCRIPTOR;
    hs_usb_test_mem_write_le16(setup + 2, 0x0100);
    hs_usb_test_mem_write_le16(setup + 4, 0);
    hs_usb_test_mem_write_le16(setup + 6, 18);
    wr_qh(0x1000, 1, 0, 0, 0x1100, 1, 0, 0);
    uint32_t tok_setup = (HS_COMMON_USB_EHCI_QTD_PID_SETUP << 8) |
            HS_COMMON_USB_EHCI_QTD_TOKEN_ACTIVE | (8u << 16);
    uint32_t tok_data = (HS_COMMON_USB_EHCI_QTD_PID_IN << 8) |
            HS_COMMON_USB_EHCI_QTD_TOKEN_ACTIVE | (18u << 16) | HS_COMMON_USB_EHCI_QTD_TOKEN_IOC;
    uint32_t tok_status = (HS_COMMON_USB_EHCI_QTD_PID_OUT << 8) |
            HS_COMMON_USB_EHCI_QTD_TOKEN_ACTIVE | HS_COMMON_USB_EHCI_QTD_TOKEN_IOC;
    wr_qtd(0x1100, 0x1120, 1, tok_setup, setup);
    wr_qtd(0x1120, 0x1140, 1, tok_data, 0x4000);
    wr_qtd(0x1140, 1, 1, tok_status, 0);
    hs_common_usb_ehci_mmio_write(&g_ehci, 0x38, 4, 0x1000);
    hs_common_usb_ehci_mmio_write(&g_ehci, 0x20, 4, HS_COMMON_USB_EHCI_USBCMD_RS | HS_COMMON_USB_EHCI_USBCMD_ASE);
    HS_USB_TEST_CHECK(hs_common_usb_ehci_loop(&g_ehci) == HS_COMMON_USB_OK);
    HS_USB_TEST_CHECK((rd32(0x1108) & HS_COMMON_USB_EHCI_QTD_TOKEN_ACTIVE) == 0);
    HS_USB_TEST_CHECK((rd32(0x1128) & HS_COMMON_USB_EHCI_QTD_TOKEN_ACTIVE) == 0);
    HS_USB_TEST_CHECK((rd32(0x1148) & HS_COMMON_USB_EHCI_QTD_TOKEN_ACTIVE) == 0);
    HS_USB_TEST_CHECK(hs_usb_test_mem_buf[0x4000] == 18 && hs_usb_test_mem_buf[0x4001] == 1);
    HS_USB_TEST_CHECK(hs_usb_test_mem_buf[0x4002] == 0x00 && hs_usb_test_mem_buf[0x4003] == 0x02);
    HS_USB_TEST_CHECK((hs_common_usb_ehci_mmio_read(&g_ehci, 0x24, 4) & HS_COMMON_USB_EHCI_USBSTS_INT) != 0);

    for(uint32_t i = 0; i < 1024; i++)
    {
        hs_usb_test_mem_write_le32(0x2000 + i * 4, 0x1202);
    }
    wr_qh(0x1200, 1, (1u << HS_COMMON_USB_EHCI_QH_EPCHAR_EP_SHIFT), 0, 0x1300, 1, 0, 0);
    uint32_t tok_in = (HS_COMMON_USB_EHCI_QTD_PID_IN << 8) |
            HS_COMMON_USB_EHCI_QTD_TOKEN_ACTIVE | (8u << 16) | HS_COMMON_USB_EHCI_QTD_TOKEN_IOC;
    wr_qtd(0x1300, 1, 1, tok_in, 0x5000);
    hs_common_usb_ehci_mmio_write(&g_ehci, 0x24, 4, HS_COMMON_USB_EHCI_USBSTS_INT | HS_COMMON_USB_EHCI_USBSTS_ERRINT);
    hs_common_usb_ehci_mmio_write(&g_ehci, 0x34, 4, 0x2000);
    hs_common_usb_ehci_mmio_write(&g_ehci, 0x2c, 4, 0);
    hs_common_usb_ehci_mmio_write(&g_ehci, 0x20, 4, HS_COMMON_USB_EHCI_USBCMD_RS | HS_COMMON_USB_EHCI_USBCMD_PSE);
    HS_USB_TEST_CHECK(hs_common_usb_ehci_loop(&g_ehci) == HS_COMMON_USB_OK);
    HS_USB_TEST_CHECK((rd32(0x1308) & HS_COMMON_USB_EHCI_QTD_TOKEN_ACTIVE) != 0);
    HS_USB_TEST_CHECK(hs_common_usb_hid_keyboard_key_set(&g_kbd, 0x04, true));
    HS_USB_TEST_CHECK(hs_common_usb_ehci_loop(&g_ehci) == HS_COMMON_USB_OK);
    HS_USB_TEST_CHECK((rd32(0x1308) & HS_COMMON_USB_EHCI_QTD_TOKEN_ACTIVE) == 0);
    HS_USB_TEST_CHECK(hs_usb_test_mem_buf[0x5000] == 0 && hs_usb_test_mem_buf[0x5002] == 4);
    HS_USB_TEST_CHECK((hs_common_usb_ehci_mmio_read(&g_ehci, 0x24, 4) & HS_COMMON_USB_EHCI_USBSTS_INT) != 0);

    wr_qh(0x1400, 1, (2u << HS_COMMON_USB_EHCI_QH_EPCHAR_EP_SHIFT), 0, 0x1500, 1, 0, 0);
    uint32_t tok_bad = (HS_COMMON_USB_EHCI_QTD_PID_IN << 8) |
            HS_COMMON_USB_EHCI_QTD_TOKEN_ACTIVE | (4u << 16) | HS_COMMON_USB_EHCI_QTD_TOKEN_IOC;
    wr_qtd(0x1500, 1, 1, tok_bad, 0x6000);
    hs_common_usb_ehci_mmio_write(&g_ehci, 0x24, 4, HS_COMMON_USB_EHCI_USBSTS_INT | HS_COMMON_USB_EHCI_USBSTS_ERRINT);
    hs_common_usb_ehci_mmio_write(&g_ehci, 0x38, 4, 0x1400);
    hs_common_usb_ehci_mmio_write(&g_ehci, 0x20, 4, HS_COMMON_USB_EHCI_USBCMD_RS | HS_COMMON_USB_EHCI_USBCMD_ASE);
    HS_USB_TEST_CHECK(hs_common_usb_ehci_loop(&g_ehci) == HS_COMMON_USB_OK);
    HS_USB_TEST_CHECK((rd32(0x1508) & HS_COMMON_USB_EHCI_QTD_TOKEN_HALT) != 0);
    HS_USB_TEST_CHECK((rd32(0x1508) & HS_COMMON_USB_EHCI_QTD_TOKEN_ACTIVE) == 0);
    HS_USB_TEST_CHECK((hs_common_usb_ehci_mmio_read(&g_ehci, 0x24, 4) & HS_COMMON_USB_EHCI_USBSTS_ERRINT) != 0);

    /* 控制 OUT（SET_REPORT LED）验证 OUT qTD TBYTES=0 */
    uint32_t setup_out = 0x3100;
    hs_usb_test_mem_buf[setup_out + 0] = 0x21;
    hs_usb_test_mem_buf[setup_out + 1] = HS_COMMON_USB_HID_REQ_SET_REPORT;
    hs_usb_test_mem_write_le16(setup_out + 2, 0x0200);
    hs_usb_test_mem_write_le16(setup_out + 4, 0);
    hs_usb_test_mem_write_le16(setup_out + 6, 1);
    hs_usb_test_mem_buf[0x6100] = 0x07;
    wr_qh(0x1600, 1, 0, 0, 0x1700, 1, 0, 0);
    wr_qtd(0x1700, 0x1720, 1,
            (HS_COMMON_USB_EHCI_QTD_PID_SETUP << 8) | HS_COMMON_USB_EHCI_QTD_TOKEN_ACTIVE | (8u << 16), setup_out);
    wr_qtd(0x1720, 0x1740, 1,
            (HS_COMMON_USB_EHCI_QTD_PID_OUT << 8) | HS_COMMON_USB_EHCI_QTD_TOKEN_ACTIVE | (1u << 16), 0x6100);
    wr_qtd(0x1740, 1, 1,
            (HS_COMMON_USB_EHCI_QTD_PID_IN << 8) | HS_COMMON_USB_EHCI_QTD_TOKEN_ACTIVE, 0);
    hs_common_usb_ehci_mmio_write(&g_ehci, 0x24, 4, HS_COMMON_USB_EHCI_USBSTS_INT | HS_COMMON_USB_EHCI_USBSTS_ERRINT);
    hs_common_usb_ehci_mmio_write(&g_ehci, 0x38, 4, 0x1600);
    hs_common_usb_ehci_mmio_write(&g_ehci, 0x20, 4, HS_COMMON_USB_EHCI_USBCMD_RS | HS_COMMON_USB_EHCI_USBCMD_ASE);
    HS_USB_TEST_CHECK(hs_common_usb_ehci_loop(&g_ehci) == HS_COMMON_USB_OK);
    HS_USB_TEST_CHECK(g_kbd.hid.leds == 0x07);
    HS_USB_TEST_CHECK((rd32(0x1728) & HS_COMMON_USB_EHCI_QTD_TOKEN_ACTIVE) == 0);
    HS_USB_TEST_CHECK((rd32(0x1728) & HS_COMMON_USB_EHCI_QTD_TOKEN_TBYTES_MASK) == 0);

    mem.fail_read = 1;
    HS_USB_TEST_CHECK(hs_common_usb_ehci_loop(&g_ehci) == HS_COMMON_USB_OK);
    mem.fail_read = 0;
    HS_USB_TEST_CHECK((hs_common_usb_ehci_mmio_read(&g_ehci, 0x24, 4) & HS_COMMON_USB_EHCI_USBSTS_HSE) != 0);
    HS_USB_TEST_CHECK((hs_common_usb_ehci_mmio_read(&g_ehci, 0x20, 4) & HS_COMMON_USB_EHCI_USBCMD_RS) == 0);
    hs_common_usb_ehci_deinit(&g_ehci);
    hs_common_usb_hid_keyboard_deinit(&g_kbd);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
