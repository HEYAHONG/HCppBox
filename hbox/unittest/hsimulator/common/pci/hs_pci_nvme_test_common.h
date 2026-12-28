/*
 * NVMe 单元测试公共辅助
 */
#ifndef __HS_PCI_NVME_TEST_COMMON_H__
#define __HS_PCI_NVME_TEST_COMMON_H__
#include "hs_pci_test_common.h"

#define HS_PCI_NVME_TEST_ADMIN_SQ 0x1000u
#define HS_PCI_NVME_TEST_ADMIN_CQ 0x2000u
#define HS_PCI_NVME_TEST_ADMIN_DB_SQ 0x1000u
#define HS_PCI_NVME_TEST_ADMIN_DB_CQ 0x1004u
#define HS_PCI_NVME_TEST_IO_SQ 0x9000u
#define HS_PCI_NVME_TEST_IO_CQ 0x8000u
#define HS_PCI_NVME_TEST_IO_DB_SQ 0x1008u
#define HS_PCI_NVME_TEST_IO_DB_CQ 0x100cu

typedef struct hs_pci_nvme_test_backend_state
{
    uint8_t *buf;
    uint64_t block_count;
    uint32_t read_calls;
    uint32_t write_calls;
    uint32_t flush_calls;
    uint32_t fail_read : 1;
    uint32_t fail_write : 1;
    uint32_t fail_flush : 1;
    uint32_t reserved : 29;
} hs_pci_nvme_test_backend_state_t;

static inline bool hs_pci_nvme_test_backend_read(void *usr, hs_common_pci_nvme_t *dev,
        uint64_t lba, uint8_t *buf, uint32_t lba_count)
{
    (void)dev;
    hs_pci_nvme_test_backend_state_t *s = (hs_pci_nvme_test_backend_state_t *)usr;
    s->read_calls++;
    if(s->fail_read || lba >= s->block_count || (uint64_t)lba_count > s->block_count - lba)
    {
        return false;
    }
    memcpy(buf, s->buf + lba * 512u, (size_t)lba_count * 512u);
    return true;
}

static inline bool hs_pci_nvme_test_backend_write(void *usr, hs_common_pci_nvme_t *dev,
        uint64_t lba, const uint8_t *buf, uint32_t lba_count)
{
    (void)dev;
    hs_pci_nvme_test_backend_state_t *s = (hs_pci_nvme_test_backend_state_t *)usr;
    s->write_calls++;
    if(s->fail_write || lba >= s->block_count || (uint64_t)lba_count > s->block_count - lba)
    {
        return false;
    }
    memcpy(s->buf + lba * 512u, buf, (size_t)lba_count * 512u);
    return true;
}

static inline bool hs_pci_nvme_test_backend_flush(void *usr, hs_common_pci_nvme_t *dev)
{
    (void)dev;
    hs_pci_nvme_test_backend_state_t *s = (hs_pci_nvme_test_backend_state_t *)usr;
    s->flush_calls++;
    return !s->fail_flush;
}

static inline void hs_pci_nvme_test_backend_init(hs_common_pci_nvme_backend_t *b,
        hs_pci_nvme_test_backend_state_t *s, uint8_t *buf, uint64_t blocks)
{
    memset(s, 0, sizeof(*s));
    s->buf = buf;
    s->block_count = blocks;
    memset(b, 0, sizeof(*b));
    b->usr = s;
    b->block_count = blocks;
    b->read = hs_pci_nvme_test_backend_read;
    b->write = hs_pci_nvme_test_backend_write;
    b->flush = hs_pci_nvme_test_backend_flush;
}

static inline void hs_pci_nvme_test_put16(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)(v & 0xffu);
    p[1] = (uint8_t)((v >> 8) & 0xffu);
}

static inline void hs_pci_nvme_test_put32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v & 0xffu);
    p[1] = (uint8_t)((v >> 8) & 0xffu);
    p[2] = (uint8_t)((v >> 16) & 0xffu);
    p[3] = (uint8_t)((v >> 24) & 0xffu);
}

static inline void hs_pci_nvme_test_put64(uint8_t *p, uint64_t v)
{
    hs_pci_nvme_test_put32(p, (uint32_t)(v & 0xffffffffu));
    hs_pci_nvme_test_put32(p + 4, (uint32_t)(v >> 32));
}

static inline void hs_pci_nvme_test_build_sqe(uint8_t sqe[64], uint8_t opcode, uint16_t cid,
        uint32_t nsid, uint64_t prp1, uint64_t prp2, uint32_t cdw10, uint32_t cdw11,
        uint32_t cdw12)
{
    memset(sqe, 0, 64);
    sqe[0] = opcode;
    hs_pci_nvme_test_put16(sqe + 0x02, cid);
    hs_pci_nvme_test_put32(sqe + 0x04, nsid);
    hs_pci_nvme_test_put64(sqe + 0x18, prp1);
    hs_pci_nvme_test_put64(sqe + 0x20, prp2);
    hs_pci_nvme_test_put32(sqe + 0x28, cdw10);
    hs_pci_nvme_test_put32(sqe + 0x2c, cdw11);
    hs_pci_nvme_test_put32(sqe + 0x30, cdw12);
}

static inline void hs_pci_nvme_test_build_sqe_mem(uint64_t addr, uint8_t opcode,
        uint16_t cid, uint32_t nsid, uint64_t prp1, uint64_t prp2, uint32_t cdw10,
        uint32_t cdw11, uint32_t cdw12)
{
    uint8_t sqe[64];
    hs_pci_nvme_test_build_sqe(sqe, opcode, cid, nsid, prp1, prp2, cdw10, cdw11, cdw12);
    memcpy(hs_pci_test_mem_buf + addr, sqe, 64u);
}

static inline void hs_pci_nvme_test_read_cqe(uint64_t cq_base, uint16_t index, uint8_t cqe[16])
{
    memcpy(cqe, hs_pci_test_mem_buf + cq_base + (uint64_t)index * 16u, 16u);
}

static inline uint32_t hs_pci_nvme_test_cqe_dw0(const uint8_t cqe[16])
{
    return (uint32_t)cqe[0] | ((uint32_t)cqe[1] << 8) |
           ((uint32_t)cqe[2] << 16) | ((uint32_t)cqe[3] << 24);
}

static inline uint32_t hs_pci_nvme_test_cqe_dw2(const uint8_t cqe[16])
{
    return (uint32_t)cqe[8] | ((uint32_t)cqe[9] << 8) |
           ((uint32_t)cqe[10] << 16) | ((uint32_t)cqe[11] << 24);
}

static inline uint32_t hs_pci_nvme_test_cqe_dw3(const uint8_t cqe[16])
{
    return (uint32_t)cqe[12] | ((uint32_t)cqe[13] << 8) |
           ((uint32_t)cqe[14] << 16) | ((uint32_t)cqe[15] << 24);
}

static inline uint32_t hs_pci_nvme_test_cqe_status(const uint8_t cqe[16])
{
    return (hs_pci_nvme_test_cqe_dw3(cqe) >> 17) & 0x7fffu;
}

static inline void hs_pci_nvme_test_admin_cmd(hs_common_pci_nvme_t *dev,
        uint16_t *sq_tail, uint16_t *cq_head, const uint8_t sqe[64], uint8_t cqe[16])
{
    uint64_t sq_addr = HS_PCI_NVME_TEST_ADMIN_SQ + (uint64_t)(*sq_tail) * 64u;
    memcpy(hs_pci_test_mem_buf + sq_addr, sqe, 64u);
    (*sq_tail)++;
    (void)hs_common_pci_device_bar_write(&dev->ep.dev, 0, HS_PCI_NVME_TEST_ADMIN_DB_SQ, 4, *sq_tail);
    hs_pci_nvme_test_read_cqe(HS_PCI_NVME_TEST_ADMIN_CQ, *cq_head, cqe);
    (*cq_head)++;
    (void)hs_common_pci_device_bar_write(&dev->ep.dev, 0, HS_PCI_NVME_TEST_ADMIN_DB_CQ, 4, *cq_head);
}

#endif
