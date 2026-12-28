/***************************************************************
 * Name:      pci.h
 * Purpose:   声明PCI/PCIe公共接口聚合
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-27
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_PCI_CORE_PCI_H__
#define __HS_COMMON_PCI_CORE_PCI_H__
#include "pci_types.h"
#include "pci_regs.h"
#include "pci_util.h"
#include "pci_guest_mem.h"
#include "pci_bar.h"
#include "pci_caps.h"
#include "pci_msi.h"
#include "pci_msix.h"
#include "pci_pcie.h"
#include "pci_device.h"
#include "pci_endpoint.h"
#include "pci_bus.h"
#include "pci_bridge.h"
#include "pci_host.h"
#include "pci_serial.h"
#include "devices/edu/pci_edu.h"
#include "devices/bochs/pci_bochs_display.h"
#include "devices/rtl8169/pci_rtl8169.h"
#include "devices/nvme/pci_nvme.h"
#include "devices/ac97/pci_ac97.h"
#include "devices/virtio_pci/pci_virtio.h"
#include "devices/ehci/pci_ehci.h"
#include "devices/xhci/pci_xhci.h"
#endif // __HS_COMMON_PCI_CORE_PCI_H__
