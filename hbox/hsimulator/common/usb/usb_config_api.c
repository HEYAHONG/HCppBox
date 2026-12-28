/***************************************************************
 * Name:      usb_config_api.c
 * Purpose:   实现USB设备/控制器配置访问器
 **************************************************************/
#include "usb_device.h"
#include "usb_hid.h"
#include "ehci/ehci.h"
#include "xhci/xhci.h"
#include <string.h>

/* usb_guest_mem */
void hs_common_usb_guest_mem_init(hs_common_usb_guest_mem_t *mem)
{
    if(mem == NULL) return;
    memset(mem, 0, sizeof(*mem));
}

void hs_common_usb_guest_mem_callbacks_set(hs_common_usb_guest_mem_t *mem,
        bool (*read_cb)(void *usr, uint64_t addr, uint8_t *buf, size_t len),
        bool (*write_cb)(void *usr, uint64_t addr, const uint8_t *buf, size_t len),
        void *usr)
{
    if(mem == NULL) return;
    mem->read = read_cb;
    mem->write = write_cb;
    mem->usr = usr;
}

void hs_common_usb_guest_mem_callbacks_get(const hs_common_usb_guest_mem_t *mem,
        bool (**read_cb)(void *usr, uint64_t addr, uint8_t *buf, size_t len),
        bool (**write_cb)(void *usr, uint64_t addr, const uint8_t *buf, size_t len),
        void **usr)
{
    if(mem == NULL) return;
    if(read_cb != NULL) *read_cb = mem->read;
    if(write_cb != NULL) *write_cb = mem->write;
    if(usr != NULL) *usr = mem->usr;
}

/* usb_lock */
void hs_common_usb_lock_init(hs_common_usb_lock_t *lock)
{
    if(lock == NULL) return;
    memset(lock, 0, sizeof(*lock));
}

void hs_common_usb_lock_callbacks_set(hs_common_usb_lock_t *lock,
        void (*lock_cb)(hs_common_usb_lock_t *lock),
        void (*unlock_cb)(hs_common_usb_lock_t *lock), void *usr)
{
    if(lock == NULL) return;
    lock->lock = lock_cb;
    lock->unlock = unlock_cb;
    lock->usr = usr;
}

void hs_common_usb_lock_callbacks_get(const hs_common_usb_lock_t *lock,
        void (**lock_cb)(hs_common_usb_lock_t *lock),
        void (**unlock_cb)(hs_common_usb_lock_t *lock), void **usr)
{
    if(lock == NULL) return;
    if(lock_cb != NULL) *lock_cb = lock->lock;
    if(unlock_cb != NULL) *unlock_cb = lock->unlock;
    if(usr != NULL) *usr = lock->usr;
}

/* usb_setup */
void hs_common_usb_setup_init(hs_common_usb_setup_t *setup)
{
    if(setup == NULL) return;
    memset(setup, 0, sizeof(*setup));
}

void hs_common_usb_setup_request_set(hs_common_usb_setup_t *setup,
        uint8_t request_type, uint8_t request)
{
    if(setup == NULL) return;
    setup->request_type = request_type;
    setup->request = request;
}

void hs_common_usb_setup_request_get(const hs_common_usb_setup_t *setup,
        uint8_t *request_type, uint8_t *request)
{
    if(setup == NULL) return;
    if(request_type != NULL) *request_type = setup->request_type;
    if(request != NULL) *request = setup->request;
}

void hs_common_usb_setup_params_set(hs_common_usb_setup_t *setup,
        uint16_t value, uint16_t index, uint16_t length)
{
    if(setup == NULL) return;
    setup->value = value;
    setup->index = index;
    setup->length = length;
}

void hs_common_usb_setup_params_get(const hs_common_usb_setup_t *setup,
        uint16_t *value, uint16_t *index, uint16_t *length)
{
    if(setup == NULL) return;
    if(value != NULL) *value = setup->value;
    if(index != NULL) *index = setup->index;
    if(length != NULL) *length = setup->length;
}

/* usb_device_ops */
void hs_common_usb_device_ops_init(hs_common_usb_device_ops_t *ops)
{
    if(ops == NULL) return;
    memset(ops, 0, sizeof(*ops));
}

void hs_common_usb_device_ops_control_set(hs_common_usb_device_ops_t *ops,
        hs_common_usb_error_t (*descriptor_get_cb)(hs_common_usb_device_t *dev,
                uint8_t type, uint8_t index, const uint8_t **data, size_t *len),
        hs_common_usb_error_t (*control_cb)(hs_common_usb_device_t *dev,
                const hs_common_usb_setup_t *setup, uint8_t *data,
                size_t capacity, size_t *actual))
{
    if(ops == NULL) return;
    ops->descriptor_get = descriptor_get_cb;
    ops->control = control_cb;
}

void hs_common_usb_device_ops_control_get(const hs_common_usb_device_ops_t *ops,
        hs_common_usb_error_t (**descriptor_get_cb)(hs_common_usb_device_t *dev,
                uint8_t type, uint8_t index, const uint8_t **data, size_t *len),
        hs_common_usb_error_t (**control_cb)(hs_common_usb_device_t *dev,
                const hs_common_usb_setup_t *setup, uint8_t *data,
                size_t capacity, size_t *actual))
{
    if(ops == NULL) return;
    if(descriptor_get_cb != NULL) *descriptor_get_cb = ops->descriptor_get;
    if(control_cb != NULL) *control_cb = ops->control;
}

void hs_common_usb_device_ops_endpoint_set(hs_common_usb_device_ops_t *ops,
        hs_common_usb_error_t (*endpoint_in_cb)(hs_common_usb_device_t *dev,
                uint8_t ep_addr, uint8_t *buf, size_t max_len, size_t *actual),
        hs_common_usb_error_t (*endpoint_out_cb)(hs_common_usb_device_t *dev,
                uint8_t ep_addr, const uint8_t *buf, size_t len, size_t *actual))
{
    if(ops == NULL) return;
    ops->endpoint_in = endpoint_in_cb;
    ops->endpoint_out = endpoint_out_cb;
}

void hs_common_usb_device_ops_endpoint_get(const hs_common_usb_device_ops_t *ops,
        hs_common_usb_error_t (**endpoint_in_cb)(hs_common_usb_device_t *dev,
                uint8_t ep_addr, uint8_t *buf, size_t max_len, size_t *actual),
        hs_common_usb_error_t (**endpoint_out_cb)(hs_common_usb_device_t *dev,
                uint8_t ep_addr, const uint8_t *buf, size_t len, size_t *actual))
{
    if(ops == NULL) return;
    if(endpoint_in_cb != NULL) *endpoint_in_cb = ops->endpoint_in;
    if(endpoint_out_cb != NULL) *endpoint_out_cb = ops->endpoint_out;
}

void hs_common_usb_device_ops_lifecycle_set(hs_common_usb_device_ops_t *ops,
        void (*reset_cb)(hs_common_usb_device_t *dev),
        hs_common_usb_error_t (*loop_cb)(hs_common_usb_device_t *dev))
{
    if(ops == NULL) return;
    ops->reset = reset_cb;
    ops->loop = loop_cb;
}

void hs_common_usb_device_ops_lifecycle_get(const hs_common_usb_device_ops_t *ops,
        void (**reset_cb)(hs_common_usb_device_t *dev),
        hs_common_usb_error_t (**loop_cb)(hs_common_usb_device_t *dev))
{
    if(ops == NULL) return;
    if(reset_cb != NULL) *reset_cb = ops->reset;
    if(loop_cb != NULL) *loop_cb = ops->loop;
}

/* usb_device */
void hs_common_usb_device_config_init(hs_common_usb_device_config_t *cfg)
{
    if(cfg == NULL) return;
    memset(cfg, 0, sizeof(*cfg));
}

void hs_common_usb_device_config_ops_set(hs_common_usb_device_config_t *cfg, const hs_common_usb_device_ops_t *ops, void *usr)
{
    if(cfg == NULL) return;
    cfg->ops = ops;
    cfg->usr = usr;
}

void hs_common_usb_device_config_ops_get(const hs_common_usb_device_config_t *cfg, const hs_common_usb_device_ops_t **ops, void **usr)
{
    if(cfg == NULL) return;
    if(ops != NULL) *ops = cfg->ops;
    if(usr != NULL) *usr = cfg->usr;
}

void hs_common_usb_device_config_lock_set(hs_common_usb_device_config_t *cfg, const hs_common_usb_lock_t *value)
{
    if(cfg == NULL || value == NULL) return;
    cfg->lock = *value;
}

void hs_common_usb_device_config_lock_get(const hs_common_usb_device_config_t *cfg, hs_common_usb_lock_t *value)
{
    if(cfg == NULL || value == NULL) return;
    *value = cfg->lock;
}

void hs_common_usb_device_config_speed_set(hs_common_usb_device_config_t *cfg, uint8_t speed)
{
    if(cfg == NULL) return;
    cfg->speed = speed;
}

uint8_t hs_common_usb_device_config_speed_get(const hs_common_usb_device_config_t *cfg)
{
    return cfg != NULL ? cfg->speed : 0;
}

/* usb_hid */
void hs_common_usb_hid_config_init(hs_common_usb_hid_config_t *cfg)
{
    if(cfg == NULL) return;
    memset(cfg, 0, sizeof(*cfg));
}

void hs_common_usb_hid_config_lock_set(hs_common_usb_hid_config_t *cfg, const hs_common_usb_lock_t *value)
{
    if(cfg == NULL || value == NULL) return;
    cfg->lock = *value;
}

void hs_common_usb_hid_config_lock_get(const hs_common_usb_hid_config_t *cfg, hs_common_usb_lock_t *value)
{
    if(cfg == NULL || value == NULL) return;
    *value = cfg->lock;
}

/* usb_ehci */
void hs_common_usb_ehci_config_init(hs_common_usb_ehci_config_t *cfg)
{
    if(cfg == NULL) return;
    memset(cfg, 0, sizeof(*cfg));
}

void hs_common_usb_ehci_config_mem_set(hs_common_usb_ehci_config_t *cfg, const hs_common_usb_guest_mem_t *value)
{
    if(cfg == NULL || value == NULL) return;
    cfg->mem = *value;
}

void hs_common_usb_ehci_config_mem_get(const hs_common_usb_ehci_config_t *cfg, hs_common_usb_guest_mem_t *value)
{
    if(cfg == NULL || value == NULL) return;
    *value = cfg->mem;
}

void hs_common_usb_ehci_config_lock_set(hs_common_usb_ehci_config_t *cfg, const hs_common_usb_lock_t *value)
{
    if(cfg == NULL || value == NULL) return;
    cfg->lock = *value;
}

void hs_common_usb_ehci_config_lock_get(const hs_common_usb_ehci_config_t *cfg, hs_common_usb_lock_t *value)
{
    if(cfg == NULL || value == NULL) return;
    *value = cfg->lock;
}

void hs_common_usb_ehci_config_irq_set(hs_common_usb_ehci_config_t *cfg, hs_common_usb_irq_callback_t callback, void *usr)
{
    if(cfg == NULL) return;
    cfg->irq = callback;
    cfg->irq_usr = usr;
}

void hs_common_usb_ehci_config_irq_get(const hs_common_usb_ehci_config_t *cfg, hs_common_usb_irq_callback_t *callback, void **usr)
{
    if(cfg == NULL) return;
    if(callback != NULL) *callback = cfg->irq;
    if(usr != NULL) *usr = cfg->irq_usr;
}

void hs_common_usb_ehci_config_loop_budget_set(hs_common_usb_ehci_config_t *cfg, uint32_t max_qh_per_loop, uint32_t max_qtd_per_qh, uint32_t uframes_per_loop)
{
    if(cfg == NULL) return;
    cfg->max_qh_per_loop = max_qh_per_loop;
    cfg->max_qtd_per_qh = max_qtd_per_qh;
    cfg->uframes_per_loop = uframes_per_loop;
}

void hs_common_usb_ehci_config_loop_budget_get(const hs_common_usb_ehci_config_t *cfg, uint32_t *max_qh_per_loop, uint32_t *max_qtd_per_qh, uint32_t *uframes_per_loop)
{
    if(cfg == NULL) return;
    if(max_qh_per_loop != NULL) *max_qh_per_loop = cfg->max_qh_per_loop;
    if(max_qtd_per_qh != NULL) *max_qtd_per_qh = cfg->max_qtd_per_qh;
    if(uframes_per_loop != NULL) *uframes_per_loop = cfg->uframes_per_loop;
}

/* usb_xhci */
void hs_common_usb_xhci_config_init(hs_common_usb_xhci_config_t *cfg)
{
    if(cfg == NULL) return;
    memset(cfg, 0, sizeof(*cfg));
}

void hs_common_usb_xhci_config_mem_set(hs_common_usb_xhci_config_t *cfg, const hs_common_usb_guest_mem_t *value)
{
    if(cfg == NULL || value == NULL) return;
    cfg->mem = *value;
}

void hs_common_usb_xhci_config_mem_get(const hs_common_usb_xhci_config_t *cfg, hs_common_usb_guest_mem_t *value)
{
    if(cfg == NULL || value == NULL) return;
    *value = cfg->mem;
}

void hs_common_usb_xhci_config_lock_set(hs_common_usb_xhci_config_t *cfg, const hs_common_usb_lock_t *value)
{
    if(cfg == NULL || value == NULL) return;
    cfg->lock = *value;
}

void hs_common_usb_xhci_config_lock_get(const hs_common_usb_xhci_config_t *cfg, hs_common_usb_lock_t *value)
{
    if(cfg == NULL || value == NULL) return;
    *value = cfg->lock;
}

void hs_common_usb_xhci_config_irq_set(hs_common_usb_xhci_config_t *cfg, hs_common_usb_irq_callback_t callback, void *usr)
{
    if(cfg == NULL) return;
    cfg->irq = callback;
    cfg->irq_usr = usr;
}

void hs_common_usb_xhci_config_irq_get(const hs_common_usb_xhci_config_t *cfg, hs_common_usb_irq_callback_t *callback, void **usr)
{
    if(cfg == NULL) return;
    if(callback != NULL) *callback = cfg->irq;
    if(usr != NULL) *usr = cfg->irq_usr;
}

void hs_common_usb_xhci_config_loop_budget_set(hs_common_usb_xhci_config_t *cfg, uint32_t max_cmds_per_loop, uint32_t max_trbs_per_loop, uint32_t max_trbs_per_td, uint32_t uframes_per_loop)
{
    if(cfg == NULL) return;
    cfg->max_cmds_per_loop = max_cmds_per_loop;
    cfg->max_trbs_per_loop = max_trbs_per_loop;
    cfg->max_trbs_per_td = max_trbs_per_td;
    cfg->uframes_per_loop = uframes_per_loop;
}

void hs_common_usb_xhci_config_loop_budget_get(const hs_common_usb_xhci_config_t *cfg, uint32_t *max_cmds_per_loop, uint32_t *max_trbs_per_loop, uint32_t *max_trbs_per_td, uint32_t *uframes_per_loop)
{
    if(cfg == NULL) return;
    if(max_cmds_per_loop != NULL) *max_cmds_per_loop = cfg->max_cmds_per_loop;
    if(max_trbs_per_loop != NULL) *max_trbs_per_loop = cfg->max_trbs_per_loop;
    if(max_trbs_per_td != NULL) *max_trbs_per_td = cfg->max_trbs_per_td;
    if(uframes_per_loop != NULL) *uframes_per_loop = cfg->uframes_per_loop;
}

