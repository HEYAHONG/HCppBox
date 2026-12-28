/***************************************************************
 * Name:      pci_config_api_common.c
 * Purpose:   实现PCI公共输入结构(guest内存/锁/设备ops)配置访问器
 **************************************************************/
#include "pci_types.h"
#include "pci_guest_mem.h"
#include "pci_device.h"
#include <string.h>

/* pci_guest_mem */
void hs_common_pci_guest_mem_init(hs_common_pci_guest_mem_t *mem)
{
    if(mem == NULL) return;
    memset(mem, 0, sizeof(*mem));
}

void hs_common_pci_guest_mem_callbacks_set(hs_common_pci_guest_mem_t *mem,
        hs_common_pci_guest_mem_read_callback_t read,
        hs_common_pci_guest_mem_write_callback_t write, void *usr)
{
    if(mem == NULL) return;
    mem->read = read;
    mem->write = write;
    mem->usr = usr;
}

void hs_common_pci_guest_mem_callbacks_get(const hs_common_pci_guest_mem_t *mem,
        hs_common_pci_guest_mem_read_callback_t *read,
        hs_common_pci_guest_mem_write_callback_t *write, void **usr)
{
    if(mem == NULL) return;
    if(read != NULL) *read = mem->read;
    if(write != NULL) *write = mem->write;
    if(usr != NULL) *usr = mem->usr;
}

/* pci_lock */
void hs_common_pci_lock_init(hs_common_pci_lock_t *lock)
{
    if(lock == NULL) return;
    memset(lock, 0, sizeof(*lock));
}

void hs_common_pci_lock_callbacks_set(hs_common_pci_lock_t *lock,
        void (*lock_cb)(hs_common_pci_lock_t *lock),
        void (*unlock_cb)(hs_common_pci_lock_t *lock), void *usr)
{
    if(lock == NULL) return;
    lock->lock = lock_cb;
    lock->unlock = unlock_cb;
    lock->usr = usr;
}

void hs_common_pci_lock_callbacks_get(const hs_common_pci_lock_t *lock,
        void (**lock_cb)(hs_common_pci_lock_t *lock),
        void (**unlock_cb)(hs_common_pci_lock_t *lock), void **usr)
{
    if(lock == NULL) return;
    if(lock_cb != NULL) *lock_cb = lock->lock;
    if(unlock_cb != NULL) *unlock_cb = lock->unlock;
    if(usr != NULL) *usr = lock->usr;
}

/* pci_device_ops */
void hs_common_pci_device_ops_init(hs_common_pci_device_ops_t *ops)
{
    if(ops == NULL) return;
    memset(ops, 0, sizeof(*ops));
}

void hs_common_pci_device_ops_config_set(hs_common_pci_device_ops_t *ops,
        bool (*config_read_cb)(hs_common_pci_device_t *dev, uint32_t offset,
                uint8_t width, uint32_t *value),
        void (*config_write_cb)(hs_common_pci_device_t *dev, uint32_t offset,
                uint8_t width, uint32_t data))
{
    if(ops == NULL) return;
    ops->config_read = config_read_cb;
    ops->config_write = config_write_cb;
}

void hs_common_pci_device_ops_config_get(const hs_common_pci_device_ops_t *ops,
        bool (**config_read_cb)(hs_common_pci_device_t *dev, uint32_t offset,
                uint8_t width, uint32_t *value),
        void (**config_write_cb)(hs_common_pci_device_t *dev, uint32_t offset,
                uint8_t width, uint32_t data))
{
    if(ops == NULL) return;
    if(config_read_cb != NULL) *config_read_cb = ops->config_read;
    if(config_write_cb != NULL) *config_write_cb = ops->config_write;
}

void hs_common_pci_device_ops_bar_set(hs_common_pci_device_ops_t *ops,
        uint64_t (*bar_read_cb)(hs_common_pci_device_t *dev, uint8_t bar,
                uint64_t offset, uint8_t width),
        void (*bar_write_cb)(hs_common_pci_device_t *dev, uint8_t bar,
                uint64_t offset, uint8_t width, uint64_t data),
        bool (*bar_access_valid_cb)(hs_common_pci_device_t *dev, uint8_t bar,
                uint64_t offset, uint8_t width))
{
    if(ops == NULL) return;
    ops->bar_read = bar_read_cb;
    ops->bar_write = bar_write_cb;
    ops->bar_access_valid = bar_access_valid_cb;
}

void hs_common_pci_device_ops_bar_get(const hs_common_pci_device_ops_t *ops,
        uint64_t (**bar_read_cb)(hs_common_pci_device_t *dev, uint8_t bar,
                uint64_t offset, uint8_t width),
        void (**bar_write_cb)(hs_common_pci_device_t *dev, uint8_t bar,
                uint64_t offset, uint8_t width, uint64_t data),
        bool (**bar_access_valid_cb)(hs_common_pci_device_t *dev, uint8_t bar,
                uint64_t offset, uint8_t width))
{
    if(ops == NULL) return;
    if(bar_read_cb != NULL) *bar_read_cb = ops->bar_read;
    if(bar_write_cb != NULL) *bar_write_cb = ops->bar_write;
    if(bar_access_valid_cb != NULL) *bar_access_valid_cb = ops->bar_access_valid;
}

void hs_common_pci_device_ops_lifecycle_set(hs_common_pci_device_ops_t *ops,
        hs_common_pci_error_t (*init_cb)(hs_common_pci_device_t *dev),
        void (*deinit_cb)(hs_common_pci_device_t *dev),
        hs_common_pci_error_t (*reset_cb)(hs_common_pci_device_t *dev,
                bool fundamental),
        hs_common_pci_error_t (*loop_cb)(hs_common_pci_device_t *dev),
        void (*flush_cb)(hs_common_pci_device_t *dev))
{
    if(ops == NULL) return;
    ops->init = init_cb;
    ops->deinit = deinit_cb;
    ops->reset = reset_cb;
    ops->loop = loop_cb;
    ops->flush = flush_cb;
}

void hs_common_pci_device_ops_lifecycle_get(const hs_common_pci_device_ops_t *ops,
        hs_common_pci_error_t (**init_cb)(hs_common_pci_device_t *dev),
        void (**deinit_cb)(hs_common_pci_device_t *dev),
        hs_common_pci_error_t (**reset_cb)(hs_common_pci_device_t *dev,
                bool fundamental),
        hs_common_pci_error_t (**loop_cb)(hs_common_pci_device_t *dev),
        void (**flush_cb)(hs_common_pci_device_t *dev))
{
    if(ops == NULL) return;
    if(init_cb != NULL) *init_cb = ops->init;
    if(deinit_cb != NULL) *deinit_cb = ops->deinit;
    if(reset_cb != NULL) *reset_cb = ops->reset;
    if(loop_cb != NULL) *loop_cb = ops->loop;
    if(flush_cb != NULL) *flush_cb = ops->flush;
}
