# 说明

本目录实现基于 MMIO 的 USB 外设模拟组件，提供 USB 设备核心、常用 HID 设备及 EHCI/XHCI 主机控制器模型。

# 子组件

- 核心：提供 USB 设备模型、标准控制请求、描述符处理、端点分发与端口挂载。
- HID 设备：提供键盘、鼠标与平板模型及其报告队列、类控制请求和事件注入接口。
- EHCI：提供 32 位描述符布局的 EHCI 主机控制器 MMIO 模型、端口与传输调度。
- XHCI：提供支持命令环、事件环与设备状态结构的 XHCI 主机控制器 MMIO 模型。

# 使用

准备静态 USB 设备或控制器实例并填写 guest 内存、锁和中断回调，调用 `hs_common_usb_<name>_init` 初始化，通过 `hs_common_usb_<name>_mmio_read`/`write` 访问控制器寄存器、通过端口挂载设备，并在主循环调用 `loop` 推进状态、调用 `deinit` 释放资源。
