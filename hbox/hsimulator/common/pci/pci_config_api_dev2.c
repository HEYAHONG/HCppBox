/***************************************************************
 * Name:      pci_config_api_dev2.c
 * Purpose:   实现NVMe/AC97/Virtio PCI配置访问器
 **************************************************************/
#include "devices/nvme/pci_nvme.h"
#include "devices/ac97/pci_ac97.h"
#include "devices/virtio_pci/pci_virtio.h"
#include <string.h>

/* pci_nvme */
void hs_common_pci_nvme_config_init(hs_common_pci_nvme_config_t *cfg)
{
    if(cfg == NULL) return;
    memset(cfg, 0, sizeof(*cfg));
}

void hs_common_pci_nvme_config_mem_set(hs_common_pci_nvme_config_t *cfg, const hs_common_pci_guest_mem_t *value)
{
    if(cfg == NULL || value == NULL) return;
    cfg->mem = *value;
}

void hs_common_pci_nvme_config_mem_get(const hs_common_pci_nvme_config_t *cfg, hs_common_pci_guest_mem_t *value)
{
    if(cfg == NULL || value == NULL) return;
    *value = cfg->mem;
}

void hs_common_pci_nvme_config_lock_set(hs_common_pci_nvme_config_t *cfg, const hs_common_pci_lock_t *value)
{
    if(cfg == NULL || value == NULL) return;
    cfg->lock = *value;
}

void hs_common_pci_nvme_config_lock_get(const hs_common_pci_nvme_config_t *cfg, hs_common_pci_lock_t *value)
{
    if(cfg == NULL || value == NULL) return;
    *value = cfg->lock;
}

void hs_common_pci_nvme_config_msi_set(hs_common_pci_nvme_config_t *cfg, hs_common_pci_msi_send_callback_t callback, void *usr)
{
    if(cfg == NULL) return;
    cfg->msi_send = callback;
    cfg->msi_usr = usr;
}

void hs_common_pci_nvme_config_msi_get(const hs_common_pci_nvme_config_t *cfg, hs_common_pci_msi_send_callback_t *callback, void **usr)
{
    if(cfg == NULL) return;
    if(callback != NULL) *callback = cfg->msi_send;
    if(usr != NULL) *usr = cfg->msi_usr;
}

void hs_common_pci_nvme_config_intx_set(hs_common_pci_nvme_config_t *cfg, hs_common_pci_intx_callback_t callback, void *usr)
{
    if(cfg == NULL) return;
    cfg->intx = callback;
    cfg->intx_usr = usr;
}

void hs_common_pci_nvme_config_intx_get(const hs_common_pci_nvme_config_t *cfg, hs_common_pci_intx_callback_t *callback, void **usr)
{
    if(cfg == NULL) return;
    if(callback != NULL) *callback = cfg->intx;
    if(usr != NULL) *usr = cfg->intx_usr;
}

void hs_common_pci_nvme_config_ids_set(hs_common_pci_nvme_config_t *cfg, uint16_t vendor_id, uint16_t device_id, uint16_t subsystem_vendor_id, uint16_t subsystem_id, uint8_t revision)
{
    if(cfg == NULL) return;
    cfg->vendor_id = vendor_id;
    cfg->device_id = device_id;
    cfg->subsystem_vendor_id = subsystem_vendor_id;
    cfg->subsystem_id = subsystem_id;
    cfg->revision = revision;
}

void hs_common_pci_nvme_config_ids_get(const hs_common_pci_nvme_config_t *cfg, uint16_t *vendor_id, uint16_t *device_id, uint16_t *subsystem_vendor_id, uint16_t *subsystem_id, uint8_t *revision)
{
    if(cfg == NULL) return;
    if(vendor_id != NULL) *vendor_id = cfg->vendor_id;
    if(device_id != NULL) *device_id = cfg->device_id;
    if(subsystem_vendor_id != NULL) *subsystem_vendor_id = cfg->subsystem_vendor_id;
    if(subsystem_id != NULL) *subsystem_id = cfg->subsystem_id;
    if(revision != NULL) *revision = cfg->revision;
}

void hs_common_pci_nvme_config_backend_set(hs_common_pci_nvme_config_t *cfg, const hs_common_pci_nvme_backend_t *value)
{
    if(cfg == NULL) return;
    cfg->backend = value;
}

const hs_common_pci_nvme_backend_t *hs_common_pci_nvme_config_backend_get(const hs_common_pci_nvme_config_t *cfg)
{
    return cfg != NULL ? cfg->backend : NULL;
}

void hs_common_pci_nvme_config_io_queues_set(hs_common_pci_nvme_config_t *cfg, uint8_t io_queues)
{
    if(cfg == NULL) return;
    cfg->io_queues = io_queues;
}

uint8_t hs_common_pci_nvme_config_io_queues_get(const hs_common_pci_nvme_config_t *cfg)
{
    return cfg != NULL ? cfg->io_queues : 0;
}

void hs_common_pci_nvme_config_strings_set(hs_common_pci_nvme_config_t *cfg, const char *serial, const char *model, const char *firmware, const char *nqn)
{
    if(cfg == NULL) return;
    cfg->serial = serial;
    cfg->model = model;
    cfg->firmware = firmware;
    cfg->nqn = nqn;
}

void hs_common_pci_nvme_config_strings_get(const hs_common_pci_nvme_config_t *cfg, const char **serial, const char **model, const char **firmware, const char **nqn)
{
    if(cfg == NULL) return;
    if(serial != NULL) *serial = cfg->serial;
    if(model != NULL) *model = cfg->model;
    if(firmware != NULL) *firmware = cfg->firmware;
    if(nqn != NULL) *nqn = cfg->nqn;
}

void hs_common_pci_nvme_config_msi_enable_set(hs_common_pci_nvme_config_t *cfg, bool msi_enable)
{
    if(cfg == NULL) return;
    cfg->msi_enable = msi_enable ? 1u : 0u;
}

bool hs_common_pci_nvme_config_msi_enable_get(const hs_common_pci_nvme_config_t *cfg)
{
    return cfg != NULL && cfg->msi_enable != 0;
}

void hs_common_pci_nvme_config_msix_enable_set(hs_common_pci_nvme_config_t *cfg, bool msix_enable)
{
    if(cfg == NULL) return;
    cfg->msix_enable = msix_enable ? 1u : 0u;
}

bool hs_common_pci_nvme_config_msix_enable_get(const hs_common_pci_nvme_config_t *cfg)
{
    return cfg != NULL && cfg->msix_enable != 0;
}

void hs_common_pci_nvme_config_msix_entries_set(hs_common_pci_nvme_config_t *cfg, uint8_t msix_entries)
{
    if(cfg == NULL) return;
    cfg->msix_entries = msix_entries;
}

uint8_t hs_common_pci_nvme_config_msix_entries_get(const hs_common_pci_nvme_config_t *cfg)
{
    return cfg != NULL ? cfg->msix_entries : 0;
}

void hs_common_pci_nvme_config_pcie_cfg_set(hs_common_pci_nvme_config_t *cfg, const hs_common_pci_pcie_config_t *value)
{
    if(cfg == NULL) return;
    cfg->pcie_cfg = value;
}

const hs_common_pci_pcie_config_t *hs_common_pci_nvme_config_pcie_cfg_get(const hs_common_pci_nvme_config_t *cfg)
{
    return cfg != NULL ? cfg->pcie_cfg : NULL;
}

/* pci_ac97 */
void hs_common_pci_ac97_config_init(hs_common_pci_ac97_config_t *cfg)
{
    if(cfg == NULL) return;
    memset(cfg, 0, sizeof(*cfg));
}

void hs_common_pci_ac97_config_mem_set(hs_common_pci_ac97_config_t *cfg, const hs_common_pci_guest_mem_t *value)
{
    if(cfg == NULL || value == NULL) return;
    cfg->mem = *value;
}

void hs_common_pci_ac97_config_mem_get(const hs_common_pci_ac97_config_t *cfg, hs_common_pci_guest_mem_t *value)
{
    if(cfg == NULL || value == NULL) return;
    *value = cfg->mem;
}

void hs_common_pci_ac97_config_lock_set(hs_common_pci_ac97_config_t *cfg, const hs_common_pci_lock_t *value)
{
    if(cfg == NULL || value == NULL) return;
    cfg->lock = *value;
}

void hs_common_pci_ac97_config_lock_get(const hs_common_pci_ac97_config_t *cfg, hs_common_pci_lock_t *value)
{
    if(cfg == NULL || value == NULL) return;
    *value = cfg->lock;
}

void hs_common_pci_ac97_config_msi_set(hs_common_pci_ac97_config_t *cfg, hs_common_pci_msi_send_callback_t callback, void *usr)
{
    if(cfg == NULL) return;
    cfg->msi_send = callback;
    cfg->msi_usr = usr;
}

void hs_common_pci_ac97_config_msi_get(const hs_common_pci_ac97_config_t *cfg, hs_common_pci_msi_send_callback_t *callback, void **usr)
{
    if(cfg == NULL) return;
    if(callback != NULL) *callback = cfg->msi_send;
    if(usr != NULL) *usr = cfg->msi_usr;
}

void hs_common_pci_ac97_config_intx_set(hs_common_pci_ac97_config_t *cfg, hs_common_pci_intx_callback_t callback, void *usr)
{
    if(cfg == NULL) return;
    cfg->intx = callback;
    cfg->intx_usr = usr;
}

void hs_common_pci_ac97_config_intx_get(const hs_common_pci_ac97_config_t *cfg, hs_common_pci_intx_callback_t *callback, void **usr)
{
    if(cfg == NULL) return;
    if(callback != NULL) *callback = cfg->intx;
    if(usr != NULL) *usr = cfg->intx_usr;
}

void hs_common_pci_ac97_config_ids_set(hs_common_pci_ac97_config_t *cfg, uint16_t vendor_id, uint16_t device_id, uint16_t subsystem_vendor_id, uint16_t subsystem_id, uint8_t revision)
{
    if(cfg == NULL) return;
    cfg->vendor_id = vendor_id;
    cfg->device_id = device_id;
    cfg->subsystem_vendor_id = subsystem_vendor_id;
    cfg->subsystem_id = subsystem_id;
    cfg->revision = revision;
}

void hs_common_pci_ac97_config_ids_get(const hs_common_pci_ac97_config_t *cfg, uint16_t *vendor_id, uint16_t *device_id, uint16_t *subsystem_vendor_id, uint16_t *subsystem_id, uint8_t *revision)
{
    if(cfg == NULL) return;
    if(vendor_id != NULL) *vendor_id = cfg->vendor_id;
    if(device_id != NULL) *device_id = cfg->device_id;
    if(subsystem_vendor_id != NULL) *subsystem_vendor_id = cfg->subsystem_vendor_id;
    if(subsystem_id != NULL) *subsystem_id = cfg->subsystem_id;
    if(revision != NULL) *revision = cfg->revision;
}

void hs_common_pci_ac97_config_backend_set(hs_common_pci_ac97_config_t *cfg, const hs_common_pci_ac97_backend_t *value)
{
    if(cfg == NULL) return;
    cfg->backend = value;
}

const hs_common_pci_ac97_backend_t *hs_common_pci_ac97_config_backend_get(const hs_common_pci_ac97_config_t *cfg)
{
    return cfg != NULL ? cfg->backend : NULL;
}

void hs_common_pci_ac97_config_max_bdl_per_loop_set(hs_common_pci_ac97_config_t *cfg, uint32_t max_bdl_per_loop)
{
    if(cfg == NULL) return;
    cfg->max_bdl_per_loop = max_bdl_per_loop;
}

uint32_t hs_common_pci_ac97_config_max_bdl_per_loop_get(const hs_common_pci_ac97_config_t *cfg)
{
    return cfg != NULL ? cfg->max_bdl_per_loop : 0;
}

void hs_common_pci_ac97_config_msi_enable_set(hs_common_pci_ac97_config_t *cfg, bool msi_enable)
{
    if(cfg == NULL) return;
    cfg->msi_enable = msi_enable ? 1u : 0u;
}

bool hs_common_pci_ac97_config_msi_enable_get(const hs_common_pci_ac97_config_t *cfg)
{
    return cfg != NULL && cfg->msi_enable != 0;
}

/* pci_virtio */
void hs_common_pci_virtio_config_init(hs_common_pci_virtio_config_t *cfg)
{
    if(cfg == NULL) return;
    memset(cfg, 0, sizeof(*cfg));
}

void hs_common_pci_virtio_config_vdev_set(hs_common_pci_virtio_config_t *cfg, hs_common_virtio_device_t *value)
{
    if(cfg == NULL) return;
    cfg->vdev = value;
}

hs_common_virtio_device_t *hs_common_pci_virtio_config_vdev_get(const hs_common_pci_virtio_config_t *cfg)
{
    return cfg != NULL ? cfg->vdev : NULL;
}

void hs_common_pci_virtio_config_lock_set(hs_common_pci_virtio_config_t *cfg, const hs_common_pci_lock_t *value)
{
    if(cfg == NULL || value == NULL) return;
    cfg->lock = *value;
}

void hs_common_pci_virtio_config_lock_get(const hs_common_pci_virtio_config_t *cfg, hs_common_pci_lock_t *value)
{
    if(cfg == NULL || value == NULL) return;
    *value = cfg->lock;
}

void hs_common_pci_virtio_config_msi_set(hs_common_pci_virtio_config_t *cfg, hs_common_pci_msi_send_callback_t callback, void *usr)
{
    if(cfg == NULL) return;
    cfg->msi_send = callback;
    cfg->msi_usr = usr;
}

void hs_common_pci_virtio_config_msi_get(const hs_common_pci_virtio_config_t *cfg, hs_common_pci_msi_send_callback_t *callback, void **usr)
{
    if(cfg == NULL) return;
    if(callback != NULL) *callback = cfg->msi_send;
    if(usr != NULL) *usr = cfg->msi_usr;
}

void hs_common_pci_virtio_config_intx_set(hs_common_pci_virtio_config_t *cfg, hs_common_pci_intx_callback_t callback, void *usr)
{
    if(cfg == NULL) return;
    cfg->intx = callback;
    cfg->intx_usr = usr;
}

void hs_common_pci_virtio_config_intx_get(const hs_common_pci_virtio_config_t *cfg, hs_common_pci_intx_callback_t *callback, void **usr)
{
    if(cfg == NULL) return;
    if(callback != NULL) *callback = cfg->intx;
    if(usr != NULL) *usr = cfg->intx_usr;
}

void hs_common_pci_virtio_config_ids_set(hs_common_pci_virtio_config_t *cfg, uint16_t vendor_id, uint16_t device_id, uint16_t subsystem_vendor_id, uint16_t subsystem_id, uint8_t revision)
{
    if(cfg == NULL) return;
    cfg->vendor_id = vendor_id;
    cfg->device_id = device_id;
    cfg->subsystem_vendor_id = subsystem_vendor_id;
    cfg->subsystem_id = subsystem_id;
    cfg->revision = revision;
}

void hs_common_pci_virtio_config_ids_get(const hs_common_pci_virtio_config_t *cfg, uint16_t *vendor_id, uint16_t *device_id, uint16_t *subsystem_vendor_id, uint16_t *subsystem_id, uint8_t *revision)
{
    if(cfg == NULL) return;
    if(vendor_id != NULL) *vendor_id = cfg->vendor_id;
    if(device_id != NULL) *device_id = cfg->device_id;
    if(subsystem_vendor_id != NULL) *subsystem_vendor_id = cfg->subsystem_vendor_id;
    if(subsystem_id != NULL) *subsystem_id = cfg->subsystem_id;
    if(revision != NULL) *revision = cfg->revision;
}

void hs_common_pci_virtio_config_class_set(hs_common_pci_virtio_config_t *cfg, uint8_t class_code, uint8_t subclass, uint8_t prog_if)
{
    if(cfg == NULL) return;
    cfg->class_code = class_code;
    cfg->subclass = subclass;
    cfg->prog_if = prog_if;
}

void hs_common_pci_virtio_config_class_get(const hs_common_pci_virtio_config_t *cfg, uint8_t *class_code, uint8_t *subclass, uint8_t *prog_if)
{
    if(cfg == NULL) return;
    if(class_code != NULL) *class_code = cfg->class_code;
    if(subclass != NULL) *subclass = cfg->subclass;
    if(prog_if != NULL) *prog_if = cfg->prog_if;
}

void hs_common_pci_virtio_config_transport_version_set(hs_common_pci_virtio_config_t *cfg, uint32_t transport_version)
{
    if(cfg == NULL) return;
    cfg->transport_version = transport_version;
}

uint32_t hs_common_pci_virtio_config_transport_version_get(const hs_common_pci_virtio_config_t *cfg)
{
    return cfg != NULL ? cfg->transport_version : 0;
}

void hs_common_pci_virtio_config_msi_enable_set(hs_common_pci_virtio_config_t *cfg, bool msi_enable)
{
    if(cfg == NULL) return;
    cfg->msi_enable = msi_enable ? 1u : 0u;
}

bool hs_common_pci_virtio_config_msi_enable_get(const hs_common_pci_virtio_config_t *cfg)
{
    return cfg != NULL && cfg->msi_enable != 0;
}

