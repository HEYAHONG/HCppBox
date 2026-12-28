#include "hs_pci_test_common.h"

static bool run(void)
{
    hs_pci_test_mem_t mem;
    hs_pci_test_mem_init(&mem);
    hs_common_pci_guest_mem_t g = hs_pci_test_mem_guest(&mem);
    HS_PCI_TEST_CHECK(hs_common_pci_guest_mem_write_u16(&g, 0x11, 0x1234) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(mem.buf[0x11] == 0x34 && mem.buf[0x12] == 0x12);
    uint16_t v16 = 0;
    HS_PCI_TEST_CHECK(hs_common_pci_guest_mem_read_u16(&g, 0x11, &v16) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(v16 == 0x1234);
    HS_PCI_TEST_CHECK(hs_common_pci_guest_mem_write_u32(&g, 0x21, 0x89abcdefu) == HS_COMMON_PCI_OK);
    uint32_t v32 = 0;
    HS_PCI_TEST_CHECK(hs_common_pci_guest_mem_read_u32(&g, 0x21, &v32) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(v32 == 0x89abcdefu);
    HS_PCI_TEST_CHECK(hs_common_pci_guest_mem_write_u64(&g, 0x31, 0x0123456789abcdefull) == HS_COMMON_PCI_OK);
    uint64_t v64 = 0;
    HS_PCI_TEST_CHECK(hs_common_pci_guest_mem_read_u64(&g, 0x31, &v64) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(v64 == 0x0123456789abcdefull);

    uint8_t raw[4] = {1, 2, 3, 4};
    HS_PCI_TEST_CHECK(hs_common_pci_guest_mem_write(&g, 0x40, raw, sizeof(raw)) == HS_COMMON_PCI_OK);
    uint8_t out[4] = {0};
    HS_PCI_TEST_CHECK(hs_common_pci_guest_mem_read(&g, 0x40, out, sizeof(out)) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(memcmp(raw, out, sizeof(raw)) == 0);
    HS_PCI_TEST_CHECK(hs_common_pci_guest_mem_write(&g, 0x100, raw, 0) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(hs_common_pci_guest_mem_read(NULL, 0, out, 0) == HS_COMMON_PCI_OK);

    uint32_t calls_before = mem.write_calls;
    HS_PCI_TEST_CHECK(hs_common_pci_guest_mem_write(&g, UINT64_MAX - 1u, raw, 4) == HS_COMMON_PCI_ERR_RANGE);
    HS_PCI_TEST_CHECK(mem.write_calls == calls_before);
    mem.fail_write = 1;
    HS_PCI_TEST_CHECK(hs_common_pci_guest_mem_write_u32(&g, 0x50, 0x1234) == HS_COMMON_PCI_ERR_IO);
    mem.fail_write = 0;
    mem.fail_read = 1;
    HS_PCI_TEST_CHECK(hs_common_pci_guest_mem_read_u32(&g, 0x50, &v32) == HS_COMMON_PCI_ERR_IO);
    mem.fail_read = 0;

    hs_common_pci_guest_mem_t empty;
    memset(&empty, 0, sizeof(empty));
    HS_PCI_TEST_CHECK(hs_common_pci_guest_mem_read(&empty, 0, out, 1) == HS_COMMON_PCI_ERR_INVALID_ARG);
    HS_PCI_TEST_CHECK(hs_common_pci_guest_mem_write(&empty, 0, raw, 1) == HS_COMMON_PCI_ERR_INVALID_ARG);
    HS_PCI_TEST_CHECK(hs_common_pci_guest_mem_read(&g, 0, NULL, 1) == HS_COMMON_PCI_ERR_INVALID_ARG);
    HS_PCI_TEST_CHECK(hs_common_pci_guest_mem_read_u32(&g, 0, NULL) == HS_COMMON_PCI_ERR_INVALID_ARG);
    HS_PCI_TEST_CHECK(hs_common_pci_guest_mem_write_u32(&g, 0, 0xdeadbeefu) == HS_COMMON_PCI_OK);
    HS_PCI_TEST_CHECK(mem.last_write_addr == 0 && mem.last_write_value == 0xdeadbeefu);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
