/***************************************************************
 * Name:      pci_nvme_internal.h
 * Purpose:   声明NVMe内部接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-28
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_PCI_DEVICE_NVME_INTERNAL_H__
#define __HS_COMMON_PCI_DEVICE_NVME_INTERNAL_H__
#include "pci_nvme.h"

typedef struct hs_common_pci_nvme_prp_iter
{
    uint64_t prp1;
    uint64_t prp2;
    uint64_t current_addr;
    uint32_t current_len;
    uint32_t remaining;
    uint32_t page_index;
    uint32_t pages_used;
    uint64_t list_page;
    uint32_t list_offset;
    uint32_t state;
} hs_common_pci_nvme_prp_iter_t;

/**
 * \brief 初始化NVMe实例
 * \param iter iter 参数
 * \param prp1 prp1 参数
 * \param prp2 prp2 参数
 * \param total_len 总长度（字节）
 * \return 成功返回 HS_COMMON_PCI_OK，失败返回对应错误码
 */
hs_common_pci_error_t hs_common_pci_nvme_prp_init(
        hs_common_pci_nvme_prp_iter_t *iter, uint64_t prp1, uint64_t prp2,
        uint32_t total_len);
/**
 * \brief 写入NVMe相关数据/寄存器
 * \param dev 设备实例指针，可为空
 * \param iter iter 参数
 * \param buf 数据缓冲区指针
 * \param len 数据长度（字节）
 * \return 成功返回 HS_COMMON_PCI_OK，失败返回对应错误码
 */
hs_common_pci_error_t hs_common_pci_nvme_prp_write(hs_common_pci_nvme_t *dev,
        hs_common_pci_nvme_prp_iter_t *iter, const uint8_t *buf, uint32_t len);
/**
 * \brief 读取NVMe相关数据/寄存器
 * \param dev 设备实例指针，可为空
 * \param iter iter 参数
 * \param buf 数据缓冲区指针
 * \param len 数据长度（字节）
 * \return 成功返回 HS_COMMON_PCI_OK，失败返回对应错误码
 */
hs_common_pci_error_t hs_common_pci_nvme_prp_read(hs_common_pci_nvme_t *dev,
        hs_common_pci_nvme_prp_iter_t *iter, uint8_t *buf, uint32_t len);

/**
 * \brief 执行NVMe公开接口操作
 * \param dev 设备实例指针，可为空
 * \return 返回对应数值或状态值
 */
uint32_t hs_common_pci_nvme_irq_vectors_locked(const hs_common_pci_nvme_t *dev);
/**
 * \brief 设置NVMe相关参数
 * \param dev 设备实例指针，可为空
 * \param qid qid 参数
 * \param is_cq is_cq 参数
 * \param base 基址（字节）
 * \param size 大小（字节）
 * \param cqid cqid 参数
 * \param vector 中断向量号
 * \param ien ien 参数
 */
void hs_common_pci_nvme_queue_setup_locked(hs_common_pci_nvme_t *dev, uint8_t qid,
        bool is_cq, uint64_t base, uint16_t size, uint16_t cqid, uint16_t vector,
        bool ien);
/**
 * \brief 执行NVMe公开接口操作
 * \param dev 设备实例指针，可为空
 * \param qid qid 参数
 * \param is_cq is_cq 参数
 */
void hs_common_pci_nvme_queue_clear_locked(hs_common_pci_nvme_t *dev, uint8_t qid,
        bool is_cq);
/**
 * \brief 执行NVMe公开接口操作
 * \param cq cq 参数
 * \return 满足条件或成功返回 true，否则返回 false
 */
bool hs_common_pci_nvme_cq_has_space(const hs_common_pci_nvme_queue_t *cq);
/**
 * \brief 更新NVMe状态
 * \param dev 设备实例指针，可为空
 */
void hs_common_pci_nvme_irq_update_all_locked(hs_common_pci_nvme_t *dev);
/**
 * \brief 执行NVMe公开接口操作
 * \param dev 设备实例指针，可为空
 * \param qid qid 参数
 */
void hs_common_pci_nvme_process_sq_locked(hs_common_pci_nvme_t *dev, uint8_t qid);
/**
 * \brief 写入NVMe相关数据/寄存器
 * \param dev 设备实例指针，可为空
 * \param index 索引
 * \param value 值或输出指针，可为空
 */
void hs_common_pci_nvme_doorbell_write_locked(hs_common_pci_nvme_t *dev,
        uint32_t index, uint32_t value);
/**
 * \brief 复位NVMe实例
 * \param dev 设备实例指针，可为空
 */
void hs_common_pci_nvme_controller_reset_locked(hs_common_pci_nvme_t *dev);

/**
 * \brief 执行NVMe公开接口操作
 * \param dev 设备实例指针，可为空
 * \param sqe sqe 参数
 * \param status 状态值
 * \param dw0 dw0 参数
 */
void hs_common_pci_nvme_admin_cmd_locked(hs_common_pci_nvme_t *dev,
        const uint8_t sqe[HS_COMMON_PCI_NVME_SQE_SIZE],
        uint16_t *status, uint32_t *dw0);
/**
 * \brief 执行NVMe公开接口操作
 * \param dev 设备实例指针，可为空
 * \param sqe sqe 参数
 * \param status 状态值
 * \param dw0 dw0 参数
 */
void hs_common_pci_nvme_io_cmd_locked(hs_common_pci_nvme_t *dev,
        const uint8_t sqe[HS_COMMON_PCI_NVME_SQE_SIZE],
        uint16_t *status, uint32_t *dw0);

#endif // __HS_COMMON_PCI_DEVICE_NVME_INTERNAL_H__
