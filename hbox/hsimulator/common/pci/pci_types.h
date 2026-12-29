/***************************************************************
 * Name:      pci_types.h
 * Purpose:   声明PCI/PCIe公共类型与常量
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-27
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_PCI_CORE_PCI_TYPES_H__
#define __HS_COMMON_PCI_CORE_PCI_TYPES_H__
#include "stdint.h"
#include "stdlib.h"
#include "stddef.h"
#include "stdbool.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

typedef enum
{
    HS_COMMON_PCI_OK = 0,
    HS_COMMON_PCI_ERR_INVALID_ARG = -1,
    HS_COMMON_PCI_ERR_NOT_SUPPORTED = -2,
    HS_COMMON_PCI_ERR_STATE = -3,
    HS_COMMON_PCI_ERR_RANGE = -4,
    HS_COMMON_PCI_ERR_ALIGN = -5,
    HS_COMMON_PCI_ERR_FULL = -6,
    HS_COMMON_PCI_ERR_NOT_FOUND = -7,
    HS_COMMON_PCI_ERR_IO = -8,
    HS_COMMON_PCI_ERR_OVERLAP = -9,
    HS_COMMON_PCI_ERR_BUSY = -10,
} hs_common_pci_error_t;

typedef struct hs_common_pci_lock hs_common_pci_lock_t;

struct hs_common_pci_lock
{
    void (*lock)(hs_common_pci_lock_t *lock);
    void (*unlock)(hs_common_pci_lock_t *lock);
    void *usr;
};

/**
 * \brief 初始化组件实例
 * \param lock 锁结构指针，可为空
 */
void hs_common_pci_lock_init(hs_common_pci_lock_t *lock);
/**
 * \brief 设置组件相关参数
 * \param lock 锁结构指针，可为空
 * \param lock_cb 加锁回调函数指针，可为空
 * \param unlock_cb 解锁回调函数指针，可为空
 * \param usr 用户上下文指针，可为空
 */
void hs_common_pci_lock_callbacks_set(hs_common_pci_lock_t *lock,
        void (*lock_cb)(hs_common_pci_lock_t *lock),
        void (*unlock_cb)(hs_common_pci_lock_t *lock), void *usr);
/**
 * \brief 读取组件相关状态/参数
 * \param lock 锁结构指针，可为空
 * \param void (**lock_cb)(hs_common_pci_lock_t *lock) void (**lock_cb)(hs_common_pci_lock_t *lock) 参数
 * \param void (**unlock_cb)(hs_common_pci_lock_t *lock) void (**unlock_cb)(hs_common_pci_lock_t *lock) 参数
 * \param usr 用户上下文指针，可为空
 */
void hs_common_pci_lock_callbacks_get(const hs_common_pci_lock_t *lock,
        void (**lock_cb)(hs_common_pci_lock_t *lock),
        void (**unlock_cb)(hs_common_pci_lock_t *lock), void **usr);

typedef uint16_t hs_common_pci_bdf_t; /* (bus << 8) | devfn */

#define HS_COMMON_PCI_DEVFN(slot, func) ((((slot) & 0x1f) << 3) | ((func) & 0x07))
#define HS_COMMON_PCI_BDF(bus, devfn) ((((bus) & 0xff) << 8) | ((devfn) & 0xff))
#define HS_COMMON_PCI_BDF_BUS(bdf) (((bdf) >> 8) & 0xff)
#define HS_COMMON_PCI_BDF_DEVFN(bdf) ((bdf) & 0xff)
#define HS_COMMON_PCI_DEVFN_SLOT(devfn) (((devfn) >> 3) & 0x1f)
#define HS_COMMON_PCI_DEVFN_FUNC(devfn) ((devfn) & 0x07)
#define HS_COMMON_PCI_CLASS_CODE(cls, sub, pi) \
    (((uint32_t)(cls) << 24) | ((uint32_t)(sub) << 16) | ((uint32_t)(pi) << 8))

#ifndef HS_COMMON_PCI_CONFIG_SIZE_LEGACY
#define HS_COMMON_PCI_CONFIG_SIZE_LEGACY 256u
#endif
#ifndef HS_COMMON_PCI_CONFIG_SIZE_MAX
#define HS_COMMON_PCI_CONFIG_SIZE_MAX 4096u
#endif
#ifndef HS_COMMON_PCI_BAR_MAX
#define HS_COMMON_PCI_BAR_MAX 6u
#endif
#ifndef HS_COMMON_PCI_CAP_MAX
#define HS_COMMON_PCI_CAP_MAX 16u
#endif
#ifndef HS_COMMON_PCI_EXT_CAP_MAX
#define HS_COMMON_PCI_EXT_CAP_MAX 8u
#endif
#ifndef HS_COMMON_PCI_MSIX_MAX
#define HS_COMMON_PCI_MSIX_MAX 32u
#endif
#ifndef HS_COMMON_PCI_BUS_DEV_MAX
#define HS_COMMON_PCI_BUS_DEV_MAX 32u
#endif
#ifndef HS_COMMON_PCI_BUS_CHILD_MAX
#define HS_COMMON_PCI_BUS_CHILD_MAX 4u
#endif
#ifndef HS_COMMON_PCI_HOST_WINDOWS_MAX
#define HS_COMMON_PCI_HOST_WINDOWS_MAX 4u
#endif
#ifndef HS_COMMON_PCI_HOST_INTX_SOURCES_MAX
#define HS_COMMON_PCI_HOST_INTX_SOURCES_MAX 32u
#endif

#define HS_COMMON_PCI_VENDOR_ID_DEFAULT 0x4853u
#define HS_COMMON_PCI_DEVICE_ID_SERIAL 0x0001u
#define HS_COMMON_PCI_DEVICE_ID_BRIDGE 0x0002u

#define HS_COMMON_PCI_HEADER_TYPE_0 0u
#define HS_COMMON_PCI_HEADER_TYPE_1 1u
#define HS_COMMON_PCI_HEADER_TYPE_MASK 0x7fu
#define HS_COMMON_PCI_HEADER_TYPE_MULTIFUNCTION 0x80u

#define HS_COMMON_PCI_BAR_F_IO (1u << 0)
#define HS_COMMON_PCI_BAR_F_64 (1u << 1)
#define HS_COMMON_PCI_BAR_F_PREFETCH (1u << 2)

#define HS_COMMON_PCI_INTX_PIN_NONE 0u
#define HS_COMMON_PCI_INTX_PIN_INTA 1u
#define HS_COMMON_PCI_INTX_PIN_INTB 2u
#define HS_COMMON_PCI_INTX_PIN_INTC 3u
#define HS_COMMON_PCI_INTX_PIN_INTD 4u

#define HS_COMMON_PCI_INTERRUPT_PIN_NONE 0u
#define HS_COMMON_PCI_INTERRUPT_PIN_INTA 1u
#define HS_COMMON_PCI_INTERRUPT_PIN_INTB 2u
#define HS_COMMON_PCI_INTERRUPT_PIN_INTC 3u
#define HS_COMMON_PCI_INTERRUPT_PIN_INTD 4u

#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_PCI_CORE_PCI_TYPES_H__
