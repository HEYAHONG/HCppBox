# 说明

本目录实现基于 MMIO 传输的 PCI/PCIe 虚拟外设模拟组件，支持配置空间、BAR、Capability、MSI/MSI-X、INTx 及多种常用外设模型。

# 子组件

- 核心：提供设备基类、配置空间、BAR、Capability、MSI/MSI-X、INTx 及中断分发。
- 拓扑：提供端点、总线、桥与主机桥的 ECAM、legacy CF8-CFC、MMIO 窗口和 INTx 路由。
- 设备：`devices/` 下实现 EDU、Bochs Display、RTL8169、NVMe、AC97、Virtio PCI、EHCI PCI、XHCI PCI 共 8 类设备模型。

# 使用

准备静态设备实例并填写 guest 内存、锁和中断回调，调用 `hs_common_pci_<name>_init` 初始化，通过 `hs_common_pci_host_ecam_read`/`write`、`hs_common_pci_host_legacy_io_read`/`write` 或 `hs_common_pci_host_mmio_read`/`write` 访问配置与 MMIO 空间，并在主循环调用 `loop` 推进状态、调用 `deinit` 释放资源。
