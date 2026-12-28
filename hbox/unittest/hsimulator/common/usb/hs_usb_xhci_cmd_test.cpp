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
    hs_common_usb_xhci_mmio_write(&g_xhci, HS_COMMON_USB_XHCI_OP_USBSTS, 4,
            HS_COMMON_USB_XHCI_STS_PCD | HS_COMMON_USB_XHCI_STS_EINT);

    hs_usb_test_mem_write_le64(0x3000 + 8, 0x2000);
    hs_common_usb_xhci_mmio_write(&g_xhci, HS_COMMON_USB_XHCI_OP_DCBAAP, 4, 0x3000);
    hs_common_usb_xhci_mmio_write(&g_xhci, HS_COMMON_USB_XHCI_OP_DCBAAP + 4, 4, 0);
    hs_common_usb_xhci_mmio_write(&g_xhci, HS_COMMON_USB_XHCI_OP_CONFIG, 4, 8);

    /* 输入上下文：slot+EP0 */
    hs_usb_test_mem_write_le32(0x5000, 0);
    hs_usb_test_mem_write_le32(0x5004, 0x3);
    hs_usb_test_mem_write_le32(0x5020, 1u << 27);
    hs_usb_test_mem_write_le32(0x5024, 1u << 16);
    hs_usb_test_mem_write_le32(0x5044, (4u << 3) | (64u << 16));
    hs_usb_test_mem_write_le32(0x5048, 0x7000 | 1u);
    cmd_wr(0x4000, 0, HS_COMMON_USB_XHCI_TRB_ENABLE_SLOT, 0, 0);
    cmd_wr(0x4010, 0x5000, HS_COMMON_USB_XHCI_TRB_ADDRESS_DEVICE, 1, 0);

    /* 配置端点 DCI3 = EP1 IN interrupt */
    hs_usb_test_mem_write_le32(0x5100, 0);
    hs_usb_test_mem_write_le32(0x5104, 1u << 3);
    hs_usb_test_mem_write_le32(0x5120, 3u << 27);
    hs_usb_test_mem_write_le32(0x5180, 7u << 16);
    hs_usb_test_mem_write_le32(0x5184, (7u << 3) | (8u << 16));
    hs_usb_test_mem_write_le32(0x5188, 0x7000 | 1u);
    cmd_wr(0x4020, 0x5100, HS_COMMON_USB_XHCI_TRB_CONFIGURE_ENDPOINT, 1, 0);

    /* Evaluate Context */
    hs_usb_test_mem_write_le32(0x5200, 0);
    hs_usb_test_mem_write_le32(0x5204, 1);
    hs_usb_test_mem_write_le32(0x5224, 0x1234);
    hs_usb_test_mem_write_le32(0x5228, 1u << 22);
    cmd_wr(0x4030, 0x5200, HS_COMMON_USB_XHCI_TRB_EVALUATE_CONTEXT, 1, 0);

    cmd_wr(0x4040, 0, HS_COMMON_USB_XHCI_TRB_STOP_ENDPOINT, 1, 3);
    cmd_wr(0x4050, 0x7001, HS_COMMON_USB_XHCI_TRB_SET_TR_DEQUEUE, 1, 3);
    cmd_wr(0x4060, 0, HS_COMMON_USB_XHCI_TRB_CMD_NOOP, 0, 0);
    cmd_wr(0x4070, 0, HS_COMMON_USB_XHCI_TRB_DISABLE_SLOT, 1, 0);

    hs_common_usb_xhci_mmio_write(&g_xhci, HS_COMMON_USB_XHCI_DOORBELL_BASE, 4, 0);
    HS_USB_TEST_CHECK((hs_common_usb_xhci_mmio_read(&g_xhci, HS_COMMON_USB_XHCI_OP_USBSTS, 4) & HS_COMMON_USB_XHCI_STS_HCE) == 0);
    uint64_t param;
    uint32_t status, control;
    for(uint32_t i = 0; i < 7; i++)
    {
        hs_usb_test_trb_read(0x9000 + i * 16, &param, &status, &control);
        HS_USB_TEST_CHECK(((control >> 10) & 0x3f) == HS_COMMON_USB_XHCI_TRB_COMMAND_COMPLETION);
        HS_USB_TEST_CHECK(((status >> 24) & 0xff) == HS_COMMON_USB_XHCI_CC_SUCCESS);
        HS_USB_TEST_CHECK((param & 0xffff) == (0x4000 + i * 16));
    }
    hs_usb_test_trb_read(0x9000, &param, &status, &control);
    HS_USB_TEST_CHECK(((control >> 24) & 0xff) == 1);
    hs_usb_test_trb_read(0x9000 + 5 * 16, &param, &status, &control);
    /* 输出 slot ctx DW3: Slot State=Configured, DeviceAddress=1 */
    HS_USB_TEST_CHECK((hs_common_usb_load_le32(hs_usb_test_mem_buf + 0x200c) >> 27) ==
            HS_COMMON_USB_XHCI_SLOT_STATE_CONFIGURED);
    HS_USB_TEST_CHECK((hs_common_usb_load_le32(hs_usb_test_mem_buf + 0x200c) & 0xffu) == 1u);
    /* Evaluate Context 更新输出 slot ctx 字段 */
    HS_USB_TEST_CHECK((hs_common_usb_load_le32(hs_usb_test_mem_buf + 0x2004) & 0xffffu) == 0x1234u);
    HS_USB_TEST_CHECK((hs_common_usb_load_le32(hs_usb_test_mem_buf + 0x2008) & (0x3ffu << 22)) == (1u << 22));
    /* Set TR Dequeue 更新输出 EP3 ctx：state=Stopped, dequeue=0x7000, DCS=1 */
    HS_USB_TEST_CHECK((hs_common_usb_load_le32(hs_usb_test_mem_buf + 0x2060) & 0x7u) == HS_COMMON_USB_XHCI_EP_STATE_STOPPED);
    HS_USB_TEST_CHECK(hs_common_usb_load_le32(hs_usb_test_mem_buf + 0x2068) == 0x7001u);

    /* 禁用的 slot 再 Address Device -> Slot Not Enabled */
    cmd_wr(0x4080, 0x5000, HS_COMMON_USB_XHCI_TRB_ADDRESS_DEVICE, 1, 0);
    hs_common_usb_xhci_mmio_write(&g_xhci, HS_COMMON_USB_XHCI_DOORBELL_BASE, 4, 0);
    hs_usb_test_trb_read(0x9000 + 8 * 16, &param, &status, &control);
    HS_USB_TEST_CHECK(((status >> 24) & 0xff) == HS_COMMON_USB_XHCI_CC_SLOT_NOT_ENABLED);
    /* 越界命令 slot -> TRB Error */
    cmd_wr(0x4090, 0, HS_COMMON_USB_XHCI_TRB_RESET_DEVICE, 9, 0);
    hs_common_usb_xhci_mmio_write(&g_xhci, HS_COMMON_USB_XHCI_DOORBELL_BASE, 4, 0);
    hs_usb_test_trb_read(0x9000 + 9 * 16, &param, &status, &control);
    HS_USB_TEST_CHECK(((status >> 24) & 0xff) == HS_COMMON_USB_XHCI_CC_TRB_ERROR);
    /* CRCR CRR 运行与 CS 停止命令环 */
    uint32_t crcr = (uint32_t)hs_common_usb_xhci_mmio_read(&g_xhci, HS_COMMON_USB_XHCI_OP_CRCR, 4);
    HS_USB_TEST_CHECK((crcr & HS_COMMON_USB_XHCI_CRCR_CRR) != 0);
    uint32_t deq_before = crcr & ~(HS_COMMON_USB_XHCI_CRCR_CRR | 0x38u);
    hs_common_usb_xhci_mmio_write(&g_xhci, HS_COMMON_USB_XHCI_OP_CRCR, 4, HS_COMMON_USB_XHCI_CRCR_CS);
    hs_common_usb_xhci_mmio_write(&g_xhci, HS_COMMON_USB_XHCI_OP_CRCR + 4, 4, 0);
    hs_usb_test_trb_read(0x9000 + 10 * 16, &param, &status, &control);
    HS_USB_TEST_CHECK(((control >> 10) & 0x3f) == HS_COMMON_USB_XHCI_TRB_COMMAND_COMPLETION);
    HS_USB_TEST_CHECK(((status >> 24) & 0xff) == HS_COMMON_USB_XHCI_CC_COMMAND_RING_STOPPED);
    HS_USB_TEST_CHECK(param == 0);
    crcr = (uint32_t)hs_common_usb_xhci_mmio_read(&g_xhci, HS_COMMON_USB_XHCI_OP_CRCR, 4);
    HS_USB_TEST_CHECK((crcr & HS_COMMON_USB_XHCI_CRCR_CRR) == 0);
    HS_USB_TEST_CHECK((crcr & ~0x38u) == deq_before);
    hs_common_usb_xhci_deinit(&g_xhci);
    hs_common_usb_hid_mouse_deinit(&g_mouse);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
