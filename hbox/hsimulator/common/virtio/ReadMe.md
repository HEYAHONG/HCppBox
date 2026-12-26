# 说明

本目录实现基于 MMIO 传输的 virtio 外设模拟组件，遵循 virtio 规范 v1.4-cs01。

组件不进行动态内存分配，所有状态使用静态结构；需要锁时通过回调注入，单线程用户通过 `loop` 接口推进内部状态。后端数据面（磁盘、网络、音频等）通过设备回调接入。

# 组件结构

- 核心：`virtio_types.h`、`virtio_util.*`、`virtio_guest_mem.*`、`virtio_device.*`、`virtio_backend.*`。
- 队列：`virtio_queue*`、`virtio_split.*`（split ring，含 legacy 布局）、`virtio_packed.*`（packed ring），支持 indirect、event idx、IN_ORDER、RING_RESET 等通用特性。
- MMIO 传输：`virtio_mmio*` 及 `virtio_mmio_v1/v2/v3.*`，实现 Version 1（legacy）、Version 2 与 Version 3（含异步复位/队列复位）。
- 设备（23 类，位于 `devices/`）：net、blk、console、entropy、balloon、scsi、gpu、rtc、input、vsock、crypto、iommu、mem、sound、fs、pmem、rpmb、scmi、i2c、can、gpio、spi、media。

版本支持口径：15 类设备（net/console/blk/entropy/balloon/scsi/rtc/fs/pmem/rpmb/mem/i2c/can/gpio/spi）支持 V1|V2|V3；8 类 modern-only 设备（gpu/input/vsock/crypto/iommu/sound/scmi/media）仅支持 V2|V3。

# 使用

以集成 MMIO 设备为例：

1. 准备静态设备实例，填写后端回调以及运行时配置 `mem`（guest 内存读写回调）、`lock`（可选锁回调）与 `irq`（中断回调）。
2. 调用 `hs_common_virtio_<name>_init` 初始化设备；也可分别通过 `hs_common_virtio_device_init` 与 `hs_common_virtio_mmio_init` 初始化核心与 MMIO 传输。
3. 主设备对 MMIO 地址空间的读写转发到 `hs_common_virtio_mmio_bus_read` / `hs_common_virtio_mmio_bus_write`。
4. 用户循环中调用 `hs_common_virtio_mmio_loop`（或设备 `hs_common_virtio_<name>_loop`）推进异步复位、后端完成与中断刷新。
5. 销毁时调用 `hs_common_virtio_<name>_deinit`（或分别调用 `hs_common_virtio_mmio_deinit`、`hs_common_virtio_device_deinit`）。

各组件结构大小可通过对应 `*_get_size` 查询，用于动态放置静态内存。

# 测试

- 单元测试：`hbox/unittest/hsimulator/common/virtio/`，目标统一以 `hs_virtio_` 开头。
