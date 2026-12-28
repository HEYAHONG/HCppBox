#include "hs_pci_test_common.h"

static bool run(void)
{
    uint8_t buf[16] = {0};
    hs_common_pci_store_le16(&buf[1], 0x1234);
    HS_PCI_TEST_CHECK(buf[1] == 0x34 && buf[2] == 0x12);
    HS_PCI_TEST_CHECK(hs_common_pci_load_le16(&buf[1]) == 0x1234);
    hs_common_pci_store_le32(&buf[3], 0x89abcdefu);
    HS_PCI_TEST_CHECK(buf[3] == 0xef && buf[4] == 0xcd && buf[5] == 0xab && buf[6] == 0x89);
    HS_PCI_TEST_CHECK(hs_common_pci_load_le32(&buf[3]) == 0x89abcdefu);
    hs_common_pci_store_le64(&buf[1], 0x0123456789abcdefull);
    HS_PCI_TEST_CHECK(hs_common_pci_load_le64(&buf[1]) == 0x0123456789abcdefull);

    HS_PCI_TEST_CHECK(hs_common_pci_range_valid(0, 10));
    HS_PCI_TEST_CHECK(hs_common_pci_range_valid(UINT64_MAX, 0));
    HS_PCI_TEST_CHECK(hs_common_pci_range_valid(UINT64_MAX - 5u, 5u));
    HS_PCI_TEST_CHECK(!hs_common_pci_range_valid(UINT64_MAX - 5u, 6u));
    HS_PCI_TEST_CHECK(hs_common_pci_width_valid(1));
    HS_PCI_TEST_CHECK(hs_common_pci_width_valid(2));
    HS_PCI_TEST_CHECK(hs_common_pci_width_valid(4));
    HS_PCI_TEST_CHECK(!hs_common_pci_width_valid(0));
    HS_PCI_TEST_CHECK(!hs_common_pci_width_valid(3));
    HS_PCI_TEST_CHECK(!hs_common_pci_width_valid(8));
    HS_PCI_TEST_CHECK(hs_common_pci_mmio_width_valid(8));
    HS_PCI_TEST_CHECK(!hs_common_pci_mmio_width_valid(3));
    HS_PCI_TEST_CHECK(hs_common_pci_access_aligned(0x10, 4));
    HS_PCI_TEST_CHECK(!hs_common_pci_access_aligned(0x12, 4));
    HS_PCI_TEST_CHECK(!hs_common_pci_access_aligned(0x10, 3));
    HS_PCI_TEST_CHECK(hs_common_pci_power_of_two(1));
    HS_PCI_TEST_CHECK(hs_common_pci_power_of_two(0x1000));
    HS_PCI_TEST_CHECK(!hs_common_pci_power_of_two(0));
    HS_PCI_TEST_CHECK(!hs_common_pci_power_of_two(3));
    HS_PCI_TEST_CHECK(hs_common_pci_align_down(0x1234, 0x1000) == 0x1000);
    HS_PCI_TEST_CHECK(hs_common_pci_align_up(0x1234, 0x1000) == 0x2000);
    HS_PCI_TEST_CHECK(hs_common_pci_align_down(0x1234, 0) == 0x1234);

    HS_PCI_TEST_CHECK(HS_COMMON_PCI_DEVFN(3, 2) == ((3u << 3) | 2u));
    HS_PCI_TEST_CHECK(HS_COMMON_PCI_BDF(5, 0x1a) == 0x51a);
    HS_PCI_TEST_CHECK(HS_COMMON_PCI_BDF_BUS(0x51a) == 5);
    HS_PCI_TEST_CHECK(HS_COMMON_PCI_BDF_DEVFN(0x51a) == 0x1a);
    HS_PCI_TEST_CHECK(HS_COMMON_PCI_DEVFN_SLOT(0x1a) == 3);
    HS_PCI_TEST_CHECK(HS_COMMON_PCI_DEVFN_FUNC(0x1a) == 2);
    HS_PCI_TEST_CHECK(HS_COMMON_PCI_CLASS_CODE(0x07, 0x00, 0x02) == 0x07000200u);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
