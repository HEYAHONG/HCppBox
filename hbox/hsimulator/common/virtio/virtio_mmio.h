/***************************************************************
 * Name:      virtio_mmio.h
 * Purpose:   声明virtio MMIO传输接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-25
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_VIRTIO_CORE_VIRTIO_MMIO_H__
#define __HS_COMMON_VIRTIO_CORE_VIRTIO_MMIO_H__
#include "virtio_device.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#define HS_COMMON_VIRTIO_MMIO_CONFIG_BASE 0x100u
#define HS_COMMON_VIRTIO_MMIO_SHM_SEL_NONE 0xffffffffu

typedef struct hs_common_virtio_mmio
{
    hs_common_virtio_device_t *dev;
    uint32_t version;
    uint32_t device_features_sel;
    uint32_t driver_features_sel;
    uint32_t queue_sel;
    uint32_t host_features_sel;
    uint32_t guest_features_sel;
    uint32_t shm_sel;
    uint32_t guest_page_size;
    struct
    {
        uint32_t initialized : 1;
        uint32_t reset_pending : 1;
        uint32_t legacy : 1;
    } flags;
} hs_common_virtio_mmio_t;

/**
 * \brief 获取 MMIO 传输结构体占用的字节大小
 * \return 返回 MMIO 传输结构体字节大小
 */
size_t hs_common_virtio_mmio_get_size(void);
/**
 * \brief 将 MMIO 传输实例绑定到已初始化设备并校验版本一致性
 * \param mmio MMIO 传输实例指针，不可为空
 * \param dev 已初始化的设备实例指针，不可为空
 * \param version 传输版本号（1/2/3），须与设备版本一致
 * \return 成功返回 HS_COMMON_VIRTIO_OK；参数非法返回 ERR_INVALID_ARG，设备未初始化或重复绑定返回 ERR_STATE
 */
hs_common_virtio_error_t hs_common_virtio_mmio_init(hs_common_virtio_mmio_t *mmio,
        hs_common_virtio_device_t *dev, uint32_t version);
/**
 * \brief 解除 MMIO 传输绑定并清零 MMIO 实例
 * \param mmio MMIO 传输实例指针，可为空
 */
void hs_common_virtio_mmio_deinit(hs_common_virtio_mmio_t *mmio);
/**
 * \brief 执行一次 MMIO 总线读访问
 * \param mmio MMIO 传输实例指针，可为空（为空时安全返回/无操作）
 * \param offset MMIO 寄存器字节偏移
 * \param width 访问宽度（字节，控制寄存器须为4，配置区支持1/2/4）
 * \return 返回读到的32位寄存器/配置数据；非法宽度、偏移或状态时返回0
 */
uint32_t hs_common_virtio_mmio_bus_read(hs_common_virtio_mmio_t *mmio,
        uint32_t offset, uint8_t width);
/**
 * \brief 执行一次 MMIO 总线写访问
 * \param mmio MMIO 传输实例指针，可为空（为空时安全返回/无操作）
 * \param offset MMIO 寄存器字节偏移
 * \param width 访问宽度（字节，控制寄存器须为4，配置区支持1/2/4）
 * \param data 写入的32位数据
 */
void hs_common_virtio_mmio_bus_write(hs_common_virtio_mmio_t *mmio,
        uint32_t offset, uint8_t width, uint32_t data);
/**
 * \brief 推进 MMIO 异步复位/队列复位并驱动设备 loop
 * \param mmio MMIO 传输实例指针，不可为空
 * \return 成功返回 HS_COMMON_VIRTIO_OK；设备 loop 失败返回对应错误码
 * \note Version 3 下先处理异步复位/QueueReset 再驱动设备 loop。
 */
hs_common_virtio_error_t hs_common_virtio_mmio_loop(hs_common_virtio_mmio_t *mmio);

/* 内部跨文件接口 */
/**
 * \brief 读取现代公共控制寄存器（辅助接口）；调用者须已持锁，函数不自动加锁
 * \param mmio MMIO 传输实例指针，可为空（为空时安全返回/无操作）
 * \param offset 偏移（字节单位）
 * \return 返回对应现代控制寄存器值；未知偏移返回0
 */
uint32_t hs_common_virtio_mmio_regs_read_locked(hs_common_virtio_mmio_t *mmio,
        uint32_t offset);
/**
 * \brief 写入现代公共控制寄存器（辅助接口）；调用者须已持锁，函数不自动加锁
 * \param mmio MMIO 传输实例指针，可为空（为空时安全返回/无操作）
 * \param offset 偏移（字节单位）
 * \param data 32位寄存器写入数据
 */
void hs_common_virtio_mmio_regs_write_locked(hs_common_virtio_mmio_t *mmio,
        uint32_t offset, uint32_t data);
/**
 * \brief 按访问宽度读取配置空间（辅助接口）；调用者须已持锁，函数不自动加锁
 * \param mmio MMIO 传输实例指针，可为空（为空时安全返回/无操作）
 * \param config_offset 配置空间内偏移（字节单位）
 * \param width 访问宽度（字节，仅支持1/2/4）
 * \return 返回读到的配置值；非法宽度/对齐/范围或回调失败返回0
 * \note 配置空间访问宽度仅支持1/2/4字节；读失败返回0。
 */
uint32_t hs_common_virtio_mmio_config_read_locked(hs_common_virtio_mmio_t *mmio,
        uint32_t config_offset, uint8_t width);
/**
 * \brief 按访问宽度写入配置空间（辅助接口）；调用者须已持锁，函数不自动加锁
 * \param mmio MMIO 传输实例指针，可为空（为空时安全返回/无操作）
 * \param config_offset 配置空间内偏移（字节单位）
 * \param width 访问宽度（字节，仅支持1/2/4）
 * \param data 32位寄存器写入数据
 * \note 配置空间访问宽度仅支持1/2/4字节；挂起/复位等状态下写入被忽略。
 */
void hs_common_virtio_mmio_config_write_locked(hs_common_virtio_mmio_t *mmio,
        uint32_t config_offset, uint8_t width, uint32_t data);
/**
 * \brief 读取共享内存寄存器值（辅助接口）；调用者须已持锁，函数不自动加锁
 * \param mmio MMIO 传输实例指针，可为空（为空时安全返回/无操作）
 * \param offset 偏移（字节单位）
 * \return 返回共享内存寄存器值；区域不存在时返回0xffffffff
 */
uint32_t hs_common_virtio_mmio_shm_reg_read_locked(hs_common_virtio_mmio_t *mmio,
        uint32_t offset);
/**
 * \brief 写入 SHMSel 选择共享内存区域（辅助接口）；调用者须已持锁，函数不自动加锁
 * \param mmio MMIO 传输实例指针，可为空（为空时安全返回/无操作）
 * \param data 32位寄存器写入数据
 */
void hs_common_virtio_mmio_shm_sel_write_locked(hs_common_virtio_mmio_t *mmio,
        uint32_t data);
/**
 * \brief 查询当前选中的共享内存区域基址与长度（辅助接口）；调用者须已持锁，函数不自动加锁
 * \param mmio MMIO 传输实例指针，可为空（为空时安全返回/无操作）
 * \param shmid 共享内存区域 ID
 * \param base 输出共享内存基址（字节单位），可为空
 * \param length 输出共享内存长度（字节单位），可为空
 * \return 区域存在且校验合法返回 true 并输出 base/length，否则返回 false
 */
bool hs_common_virtio_mmio_shm_region_get_locked(hs_common_virtio_mmio_t *mmio,
        uint32_t shmid, uint64_t *base, uint64_t *length);
/**
 * \brief 复位 MMIO 选择器与本地状态（辅助接口）；调用者须已持锁，函数不自动加锁
 * \param mmio MMIO 传输实例指针，可为空（为空时安全返回/无操作）
 */
void hs_common_virtio_mmio_reset_state_locked(hs_common_virtio_mmio_t *mmio);
/**
 * \brief 同步完成设备复位并复位 MMIO 本地状态（辅助接口）；调用者须已持锁，函数不自动加锁
 * \param mmio MMIO 传输实例指针，可为空（为空时安全返回/无操作）
 */
void hs_common_virtio_mmio_reset_sync_locked(hs_common_virtio_mmio_t *mmio);
/**
 * \brief 按传输版本分派 Status 写0复位流程（辅助接口）；调用者须已持锁，函数不自动加锁
 * \param mmio MMIO 传输实例指针，可为空（为空时安全返回/无操作）
 */
void hs_common_virtio_mmio_reset_status_zero_locked(hs_common_virtio_mmio_t *mmio);
/**
 * \brief 按传输版本启动选中队列的 QueueReset（辅助接口）；调用者须已持锁，函数不自动加锁
 * \param mmio MMIO 传输实例指针，可为空（为空时安全返回/无操作）
 * \param q 待复位的队列实例指针，不可为空
 */
void hs_common_virtio_mmio_queue_reset_write_locked(hs_common_virtio_mmio_t *mmio,
        hs_common_virtio_queue_t *q);

#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_VIRTIO_CORE_VIRTIO_MMIO_H__
