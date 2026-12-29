/***************************************************************
 * Name:      pci_util.h
 * Purpose:   声明PCI/PCIe工具函数
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-27
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_PCI_CORE_PCI_UTIL_H__
#define __HS_COMMON_PCI_CORE_PCI_UTIL_H__
#include "pci_types.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

/**
 * \brief 从字节序列按小端读取 16 位值
 * \param p 字节数据指针，不可为空
 * \return 返回对应数值或状态值
 */
uint16_t hs_common_pci_load_le16(const uint8_t *p);
/**
 * \brief 从字节序列按小端读取 32 位值
 * \param p 字节数据指针，不可为空
 * \return 返回对应数值或状态值
 */
uint32_t hs_common_pci_load_le32(const uint8_t *p);
/**
 * \brief 从字节序列按小端读取 64 位值
 * \param p 字节数据指针，不可为空
 * \return 返回对应数值或状态值
 */
uint64_t hs_common_pci_load_le64(const uint8_t *p);
/**
 * \brief 将 16 位值按小端写入字节序列
 * \param p 字节数据指针，不可为空
 * \param v 值
 */
void hs_common_pci_store_le16(uint8_t *p, uint16_t v);
/**
 * \brief 将 32 位值按小端写入字节序列
 * \param p 字节数据指针，不可为空
 * \param v 值
 */
void hs_common_pci_store_le32(uint8_t *p, uint32_t v);
/**
 * \brief 将 64 位值按小端写入字节序列
 * \param p 字节数据指针，不可为空
 * \param v 值
 */
void hs_common_pci_store_le64(uint8_t *p, uint64_t v);

/**
 * \brief 检查地址与长度范围是否合法且无溢出
 * \param addr 地址（字节单位）
 * \param len 数据长度（字节）
 * \return 满足条件或成功返回 true，否则返回 false
 */
bool hs_common_pci_range_valid(uint64_t addr, uint64_t len);
/**
 * \brief 检查访问宽度是否为合法字节宽度
 * \param width 访问宽度（字节）
 * \return 满足条件或成功返回 true，否则返回 false
 */
bool hs_common_pci_width_valid(uint8_t width);
/**
 * \brief 检查 MMIO 访问宽度是否为 1/2/4/8 字节
 * \param width 访问宽度（字节）
 * \return 满足条件或成功返回 true，否则返回 false
 */
bool hs_common_pci_mmio_width_valid(uint8_t width);
/**
 * \brief 检查访问偏移是否按指定宽度对齐
 * \param offset 寄存器/配置空间字节偏移
 * \param width 访问宽度（字节）
 * \return 满足条件或成功返回 true，否则返回 false
 */
bool hs_common_pci_access_aligned(uint64_t offset, uint8_t width);
/**
 * \brief 判断数值是否为 2 的幂
 * \param v 待检查的值
 * \return 满足条件或成功返回 true，否则返回 false
 */
bool hs_common_pci_power_of_two(uint64_t v);
/**
 * \brief 向下对齐到指定对齐值
 * \param v 值
 * \param align 对齐值（2 的幂）
 * \return 返回对应数值或状态值
 */
uint64_t hs_common_pci_align_down(uint64_t v, uint64_t align);
/**
 * \brief 向上对齐到指定对齐值
 * \param v 值
 * \param align 对齐值（2 的幂）
 * \return 返回对应数值或状态值
 */
uint64_t hs_common_pci_align_up(uint64_t v, uint64_t align);

#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_PCI_CORE_PCI_UTIL_H__
