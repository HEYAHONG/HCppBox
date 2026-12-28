# 说明

本目录实现基于 MMIO 传输的 virtio 外设模拟组件，支持 virtio 规范 v1.4-cs01、MMIO Version 1/2/3 及规范定义的 23 类设备。

# 子组件

- 核心：提供设备基类、特性协商、配置空间、状态与复位、中断、挂起及后端异步辅助。
- 队列：提供 split/packed ring、indirect descriptor、event idx、通知及队列复位等功能。
- MMIO 传输：提供 MMIO Version 1（legacy）、Version 2、Version 3 控制寄存器与配置空间访问。
- 设备：`devices/` 下实现 net、blk、console、entropy、balloon、scsi、gpu、rtc、input、vsock、crypto、iommu、mem、sound、fs、pmem、rpmb、scmi、i2c、can、gpio、spi、media 共 23 类设备模型。

# 使用

准备设备实例并填写后端与 guest 内存/锁/中断回调，调用 `hs_common_virtio_<name>_init` 初始化，通过 `hs_common_virtio_mmio_bus_read`/`write` 访问 MMIO 寄存器，并在主循环调用 `loop` 推进内部状态、调用 `deinit` 释放资源。
