/***************************************************************
 * Name:      pci_guest_mem.h
 * Purpose:   声明PCI guest内存访问接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-27
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_PCI_CORE_PCI_GUEST_MEM_H__
#define __HS_COMMON_PCI_CORE_PCI_GUEST_MEM_H__
#include "pci_types.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

typedef struct hs_common_pci_guest_mem hs_common_pci_guest_mem_t;

typedef bool (*hs_common_pci_guest_mem_read_callback_t)(hs_common_pci_guest_mem_t *mem,
        uint64_t addr, uint8_t *buf, size_t len);
typedef bool (*hs_common_pci_guest_mem_write_callback_t)(hs_common_pci_guest_mem_t *mem,
        uint64_t addr, const uint8_t *buf, size_t len);

struct hs_common_pci_guest_mem
{
    hs_common_pci_guest_mem_read_callback_t read;
    hs_common_pci_guest_mem_write_callback_t write;
    void *usr;
};

void hs_common_pci_guest_mem_init(hs_common_pci_guest_mem_t *mem);
void hs_common_pci_guest_mem_callbacks_set(hs_common_pci_guest_mem_t *mem,
        hs_common_pci_guest_mem_read_callback_t read,
        hs_common_pci_guest_mem_write_callback_t write, void *usr);
void hs_common_pci_guest_mem_callbacks_get(const hs_common_pci_guest_mem_t *mem,
        hs_common_pci_guest_mem_read_callback_t *read,
        hs_common_pci_guest_mem_write_callback_t *write, void **usr);

hs_common_pci_error_t hs_common_pci_guest_mem_read(const hs_common_pci_guest_mem_t *m,
        uint64_t addr, void *buf, size_t len);
hs_common_pci_error_t hs_common_pci_guest_mem_write(const hs_common_pci_guest_mem_t *m,
        uint64_t addr, const void *buf, size_t len);
hs_common_pci_error_t hs_common_pci_guest_mem_read_u16(const hs_common_pci_guest_mem_t *m,
        uint64_t addr, uint16_t *val);
hs_common_pci_error_t hs_common_pci_guest_mem_read_u32(const hs_common_pci_guest_mem_t *m,
        uint64_t addr, uint32_t *val);
hs_common_pci_error_t hs_common_pci_guest_mem_read_u64(const hs_common_pci_guest_mem_t *m,
        uint64_t addr, uint64_t *val);
hs_common_pci_error_t hs_common_pci_guest_mem_write_u16(const hs_common_pci_guest_mem_t *m,
        uint64_t addr, uint16_t val);
hs_common_pci_error_t hs_common_pci_guest_mem_write_u32(const hs_common_pci_guest_mem_t *m,
        uint64_t addr, uint32_t val);
hs_common_pci_error_t hs_common_pci_guest_mem_write_u64(const hs_common_pci_guest_mem_t *m,
        uint64_t addr, uint64_t val);

#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_PCI_CORE_PCI_GUEST_MEM_H__
