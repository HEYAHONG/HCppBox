/***************************************************************
 * Name:      pci_config_api_backend.c
 * Purpose:   实现PCI设备后端回调配置访问器
 **************************************************************/
#include "devices/ac97/pci_ac97.h"
#include "devices/nvme/pci_nvme.h"
#include <string.h>

/* pci_ac97_backend */
void hs_common_pci_ac97_backend_init(hs_common_pci_ac97_backend_t *backend)
{
    if(backend == NULL) return;
    memset(backend, 0, sizeof(*backend));
}

void hs_common_pci_ac97_backend_callbacks_set(hs_common_pci_ac97_backend_t *backend,
        bool (*pcm_out_cb)(void *usr, hs_common_pci_ac97_t *dev, uint8_t channel,
                const uint8_t *buf, size_t len, uint32_t rate),
        bool (*pcm_in_cb)(void *usr, hs_common_pci_ac97_t *dev, uint8_t channel,
                uint8_t *buf, size_t len, uint32_t rate),
        void *usr)
{
    if(backend == NULL) return;
    backend->pcm_out = pcm_out_cb;
    backend->pcm_in = pcm_in_cb;
    backend->usr = usr;
}

void hs_common_pci_ac97_backend_callbacks_get(const hs_common_pci_ac97_backend_t *backend,
        bool (**pcm_out_cb)(void *usr, hs_common_pci_ac97_t *dev, uint8_t channel,
                const uint8_t *buf, size_t len, uint32_t rate),
        bool (**pcm_in_cb)(void *usr, hs_common_pci_ac97_t *dev, uint8_t channel,
                uint8_t *buf, size_t len, uint32_t rate),
        void **usr)
{
    if(backend == NULL) return;
    if(pcm_out_cb != NULL) *pcm_out_cb = backend->pcm_out;
    if(pcm_in_cb != NULL) *pcm_in_cb = backend->pcm_in;
    if(usr != NULL) *usr = backend->usr;
}

/* pci_nvme_backend */
void hs_common_pci_nvme_backend_init(hs_common_pci_nvme_backend_t *backend)
{
    if(backend == NULL) return;
    memset(backend, 0, sizeof(*backend));
}

void hs_common_pci_nvme_backend_callbacks_set(hs_common_pci_nvme_backend_t *backend,
        bool (*read_cb)(void *usr, hs_common_pci_nvme_t *dev,
                uint64_t lba, uint8_t *buf, uint32_t lba_count),
        bool (*write_cb)(void *usr, hs_common_pci_nvme_t *dev,
                uint64_t lba, const uint8_t *buf, uint32_t lba_count),
        bool (*flush_cb)(void *usr, hs_common_pci_nvme_t *dev),
        void *usr)
{
    if(backend == NULL) return;
    backend->read = read_cb;
    backend->write = write_cb;
    backend->flush = flush_cb;
    backend->usr = usr;
}

void hs_common_pci_nvme_backend_callbacks_get(const hs_common_pci_nvme_backend_t *backend,
        bool (**read_cb)(void *usr, hs_common_pci_nvme_t *dev,
                uint64_t lba, uint8_t *buf, uint32_t lba_count),
        bool (**write_cb)(void *usr, hs_common_pci_nvme_t *dev,
                uint64_t lba, const uint8_t *buf, uint32_t lba_count),
        bool (**flush_cb)(void *usr, hs_common_pci_nvme_t *dev),
        void **usr)
{
    if(backend == NULL) return;
    if(read_cb != NULL) *read_cb = backend->read;
    if(write_cb != NULL) *write_cb = backend->write;
    if(flush_cb != NULL) *flush_cb = backend->flush;
    if(usr != NULL) *usr = backend->usr;
}

void hs_common_pci_nvme_backend_block_count_set(hs_common_pci_nvme_backend_t *backend,
        uint64_t block_count)
{
    if(backend == NULL) return;
    backend->block_count = block_count;
}

uint64_t hs_common_pci_nvme_backend_block_count_get(const hs_common_pci_nvme_backend_t *backend)
{
    return backend != NULL ? backend->block_count : 0;
}
