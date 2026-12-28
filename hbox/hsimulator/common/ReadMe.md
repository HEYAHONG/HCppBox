# 说明

本目录主要用于一些模拟器中的公共组件代码。

本目录中以下文件用于本目录以外的组件使用(其余文件若未特殊说明，均为内部文件(不要在外部使用)):

- [hs_common.h](hs_common.h)
- [hs_common.c](hs_common.c):此文件通常由hsimulator.c包含，用户无需将此文件添加至源代码列表。

# 组件说明

## 8250串口

本组件用于实现8250串口及其兼容型号（如16550）的相关辅助代码。

8250串口兼容外设广泛运用于各种SOC中。

使用串口可方便打开一个控制台，进行基础交互。

在[Qemu](https://www.qemu.org/)的非x86平台模拟中，无论是运行操作系统（如Linux），还是直接跑裸机代码，串口是最基础的交互方式。

具体说明见[serial/8250](serial/8250)。

## virtio外设

本组件用于实现基于MMIO传输的virtio外设模拟（支持MMIO Version 1/2/3以及规范定义的23类设备），提供静态内存布局、可选锁回调与loop驱动接口，数据面通过后端回调接入。

具体说明见[virtio](virtio)。

## PCI/PCIe外设

本组件用于实现基于MMIO传输的PCI/PCIe虚拟外设模拟，提供配置空间、BAR、Capability、MSI/MSI-X、INTx、ECAM/legacy配置访问、PCI总线/桥/主机桥及PCI串口设备，并在`pci/devices/`提供EDU、Bochs Display、RTL8169网卡、NVMe控制器、AC97音频与Virtio PCI等常用外设。

具体说明见[pci](pci)。

## USB外设

本组件用于实现基于MMIO的USB虚拟外设模拟，提供USB设备核心、端口、HID键盘/鼠标/平板设备以及EHCI/XHCI主机控制器模型，并在`pci/devices/`提供EHCI/XHCI的PCI封装。

具体说明见[usb](usb)。
