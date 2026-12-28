/***************************************************************
 * Name:      virtio_iommu.h
 * Purpose:   声明virtio-iommu设备接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_VIRTIO_DEVICE_IOMMU_H__
#define __HS_COMMON_VIRTIO_DEVICE_IOMMU_H__
#include "../../virtio.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#ifndef HS_COMMON_VIRTIO_IOMMU_MAX_ENDPOINTS
#define HS_COMMON_VIRTIO_IOMMU_MAX_ENDPOINTS 64u
#endif
#ifndef HS_COMMON_VIRTIO_IOMMU_MAX_DOMAINS
#define HS_COMMON_VIRTIO_IOMMU_MAX_DOMAINS 32u
#endif
#ifndef HS_COMMON_VIRTIO_IOMMU_MAX_MAPPINGS
#define HS_COMMON_VIRTIO_IOMMU_MAX_MAPPINGS 256u
#endif
#ifndef HS_COMMON_VIRTIO_IOMMU_MAX_PROPS_PER_ENDPOINT
#define HS_COMMON_VIRTIO_IOMMU_MAX_PROPS_PER_ENDPOINT 8u
#endif
#ifndef HS_COMMON_VIRTIO_IOMMU_MAX_PENDING_FAULTS
#define HS_COMMON_VIRTIO_IOMMU_MAX_PENDING_FAULTS 16u
#endif
#ifndef HS_COMMON_VIRTIO_IOMMU_MAX_PROBE_SIZE
#define HS_COMMON_VIRTIO_IOMMU_MAX_PROBE_SIZE 1024u
#endif
#ifndef HS_COMMON_VIRTIO_IOMMU_MAX_QUEUE_SIZE
#define HS_COMMON_VIRTIO_IOMMU_MAX_QUEUE_SIZE 1024u
#endif

#define HS_COMMON_VIRTIO_IOMMU_OK 0
#define HS_COMMON_VIRTIO_IOMMU_PENDING 0x7fffffff
#define HS_COMMON_VIRTIO_IOMMU_ROLE_REQUEST 1u
#define HS_COMMON_VIRTIO_IOMMU_ROLE_EVENT 2u

#define VIRTIO_IOMMU_F_INPUT_RANGE 0u
#define VIRTIO_IOMMU_F_DOMAIN_RANGE 1u
#define VIRTIO_IOMMU_F_MAP_UNMAP 2u
#define VIRTIO_IOMMU_F_BYPASS 3u
#define VIRTIO_IOMMU_F_PROBE 4u
#define VIRTIO_IOMMU_F_MMIO 5u
#define VIRTIO_IOMMU_F_BYPASS_CONFIG 6u

#define VIRTIO_IOMMU_T_ATTACH 1u
#define VIRTIO_IOMMU_T_DETACH 2u
#define VIRTIO_IOMMU_T_MAP 3u
#define VIRTIO_IOMMU_T_UNMAP 4u
#define VIRTIO_IOMMU_T_PROBE 5u

#define VIRTIO_IOMMU_S_OK 0u
#define VIRTIO_IOMMU_S_IOERR 1u
#define VIRTIO_IOMMU_S_UNSUPP 2u
#define VIRTIO_IOMMU_S_DEVERR 3u
#define VIRTIO_IOMMU_S_INVAL 4u
#define VIRTIO_IOMMU_S_RANGE 5u
#define VIRTIO_IOMMU_S_NOENT 6u
#define VIRTIO_IOMMU_S_FAULT 7u
#define VIRTIO_IOMMU_S_NOMEM 8u

#define VIRTIO_IOMMU_ATTACH_F_BYPASS (1u << 0)
#define VIRTIO_IOMMU_MAP_F_READ (1u << 0)
#define VIRTIO_IOMMU_MAP_F_WRITE (1u << 1)
#define VIRTIO_IOMMU_MAP_F_MMIO (1u << 2)

#define VIRTIO_IOMMU_PROBE_T_RESV_MEM 1u
#define VIRTIO_IOMMU_PROBE_T_NONE 0u
#define VIRTIO_IOMMU_RESV_MEM_T_RESERVED 0u
#define VIRTIO_IOMMU_RESV_MEM_T_MSI 1u

#define VIRTIO_IOMMU_FAULT_F_READ (1u << 0)
#define VIRTIO_IOMMU_FAULT_F_WRITE (1u << 1)
#define VIRTIO_IOMMU_FAULT_F_ADDRESS (1u << 8)
#define VIRTIO_IOMMU_FAULT_R_UNKNOWN 0u
#define VIRTIO_IOMMU_FAULT_R_DOMAIN 1u
#define VIRTIO_IOMMU_FAULT_R_MAPPING 2u

struct virtio_iommu_req_head { uint8_t type; uint8_t reserved[3]; };
struct virtio_iommu_req_tail { uint8_t status; uint8_t reserved[3]; };
struct virtio_iommu_req_attach
{
    struct virtio_iommu_req_head head;
    uint32_t domain;
    uint32_t endpoint;
    uint32_t flags;
    uint8_t reserved[4];
    struct virtio_iommu_req_tail tail;
};
struct virtio_iommu_req_detach
{
    struct virtio_iommu_req_head head;
    uint32_t domain;
    uint32_t endpoint;
    uint8_t reserved[8];
    struct virtio_iommu_req_tail tail;
};
struct virtio_iommu_req_map
{
    struct virtio_iommu_req_head head;
    uint32_t domain;
    uint64_t virt_start;
    uint64_t virt_end;
    uint64_t phys_start;
    uint32_t flags;
    struct virtio_iommu_req_tail tail;
};
struct virtio_iommu_req_unmap
{
    struct virtio_iommu_req_head head;
    uint32_t domain;
    uint64_t virt_start;
    uint64_t virt_end;
    uint8_t reserved[4];
    struct virtio_iommu_req_tail tail;
};
struct virtio_iommu_req_probe
{
    struct virtio_iommu_req_head head;
    uint32_t endpoint;
    uint8_t reserved[64];
};
struct virtio_iommu_probe_property
{
    uint16_t type;
    uint16_t length;
};
struct virtio_iommu_probe_resv_mem
{
    struct virtio_iommu_probe_property head;
    uint8_t subtype;
    uint8_t reserved[3];
    uint64_t start;
    uint64_t end;
};
struct virtio_iommu_fault
{
    uint8_t reason;
    uint8_t reserved[3];
    uint32_t flags;
    uint32_t endpoint;
    uint8_t reserved1[4];
    uint64_t address;
};

typedef struct hs_common_virtio_iommu_caps
{
    uint32_t input_range_valid : 1;
    uint32_t domain_range_valid : 1;
    uint32_t map_unmap : 1;
    uint32_t bypass : 1;
    uint32_t probe : 1;
    uint32_t mmio : 1;
    uint32_t bypass_config : 1;
    uint32_t reserved : 25;
    uint64_t page_size_mask;
    uint64_t input_start, input_end;
    uint32_t domain_start, domain_end;
    uint32_t probe_size;
    uint8_t initial_bypass, reserved2[3];
    uint32_t reserved3;
    uint64_t phys_addr_limit;
} hs_common_virtio_iommu_caps_t;

typedef struct hs_common_virtio_iommu_probe_prop
{
    uint8_t subtype, reserved[3];
    uint64_t start, end;
} hs_common_virtio_iommu_probe_prop_t;

typedef struct hs_common_virtio_iommu_fault_rec
{
    uint8_t reason, reserved[3];
    uint32_t flags, endpoint;
    uint64_t address;
} hs_common_virtio_iommu_fault_rec_t;

typedef struct hs_common_virtio_iommu_t hs_common_virtio_iommu_t;
typedef struct hs_common_virtio_iommu_backend
{
    void *usr;
    uint32_t requestq_size, eventq_size;
    hs_common_virtio_iommu_caps_t caps;
    int (*get_caps)(hs_common_virtio_iommu_t *dev, hs_common_virtio_iommu_caps_t *caps);
    int (*endpoint_exists)(hs_common_virtio_iommu_t *dev, uint32_t endpoint);
    int (*attach)(hs_common_virtio_iommu_t *dev, uint64_t token, void *ctx, uint32_t endpoint,
                  uint32_t domain, uint32_t flags);
    int (*detach)(hs_common_virtio_iommu_t *dev, uint64_t token, void *ctx, uint32_t endpoint, uint32_t domain);
    int (*map)(hs_common_virtio_iommu_t *dev, uint64_t token, void *ctx, uint32_t domain,
               uint64_t virt_start, uint64_t virt_end, uint64_t phys_start, uint32_t flags);
    int (*unmap)(hs_common_virtio_iommu_t *dev, uint64_t token, void *ctx, uint32_t domain,
                 uint64_t virt_start, uint64_t virt_end);
    int (*probe)(hs_common_virtio_iommu_t *dev, uint64_t token, void *ctx, uint32_t endpoint,
                 hs_common_virtio_iommu_probe_prop_t *props, uint32_t max_props,
                 uint32_t *count);
    int (*poll_completions)(hs_common_virtio_iommu_t *dev,
            void (*cb)(hs_common_virtio_iommu_t *dev, uint64_t token, void *req_ctx, int status),
            hs_common_virtio_iommu_t *poll_ctx, uint32_t max);
    int (*poll_faults)(hs_common_virtio_iommu_t *dev,
            void (*cb)(hs_common_virtio_iommu_t *dev, const hs_common_virtio_iommu_fault_rec_t *f),
            hs_common_virtio_iommu_t *poll_ctx, uint32_t max);
    void (*cancel)(hs_common_virtio_iommu_t *dev, uint64_t token, void *ctx);
    void (*reset)(hs_common_virtio_iommu_t *dev);
} hs_common_virtio_iommu_backend_t;


typedef struct hs_common_virtio_iommu_endpoint
{
    uint32_t used;
    uint32_t endpoint_id;
    uint32_t domain_id;
    uint32_t prop_count;
    hs_common_virtio_iommu_probe_prop_t props[HS_COMMON_VIRTIO_IOMMU_MAX_PROPS_PER_ENDPOINT];
} hs_common_virtio_iommu_endpoint_t;

typedef struct hs_common_virtio_iommu_domain
{
    uint32_t used;
    uint32_t domain_id;
    uint32_t bypass;
    uint32_t endpoint_count;
} hs_common_virtio_iommu_domain_t;

typedef struct hs_common_virtio_iommu_mapping
{
    uint32_t used;
    uint32_t domain_id;
    uint64_t virt_start, virt_end, phys_start;
    uint32_t flags;
} hs_common_virtio_iommu_mapping_t;

typedef struct hs_common_virtio_iommu_request_slot
{
    hs_common_virtio_iommu_t *dev;
    hs_common_virtio_chain_t chain;
    uint64_t token;
    uint32_t active : 1;
    uint32_t pending : 1;
    uint32_t completion_ready : 1;
    uint32_t reserved_bits : 29;
    int completion_status;
    uint32_t type;
    uint32_t domain;
    uint32_t endpoint;
    uint32_t flags;
    uint64_t virt_start, virt_end, phys_start;
    uint32_t endpoint_index;
    uint32_t endpoint_index_valid;
    uint32_t domain_index;
    uint32_t domain_index_valid;
    uint32_t new_domain;
    uint32_t mapping_index;
    uint32_t mapping_index_valid;
    uint32_t has_overlap;
    uint32_t probe_prop_count;
    hs_common_virtio_iommu_probe_prop_t probe_props[HS_COMMON_VIRTIO_IOMMU_MAX_PROPS_PER_ENDPOINT];
} hs_common_virtio_iommu_request_slot_t;

struct hs_common_virtio_iommu_t
{
    hs_common_virtio_device_t base;
    hs_common_virtio_mmio_t mmio;
    hs_common_virtio_device_ops_t ops;
    const hs_common_virtio_iommu_backend_t *backend;
    hs_common_virtio_iommu_caps_t caps;
    uint32_t requestq_size, eventq_size;
    uint32_t bypass;
    uint32_t initial_bypass;
    uint32_t pending_initial_bypass_valid : 1;
    uint32_t pending_initial_bypass : 1;
    uint32_t reserved_flags : 30;
    hs_common_virtio_iommu_endpoint_t endpoints[HS_COMMON_VIRTIO_IOMMU_MAX_ENDPOINTS];
    hs_common_virtio_iommu_domain_t domains[HS_COMMON_VIRTIO_IOMMU_MAX_DOMAINS];
    hs_common_virtio_iommu_mapping_t mappings[HS_COMMON_VIRTIO_IOMMU_MAX_MAPPINGS];
    hs_common_virtio_iommu_request_slot_t request;
    hs_common_virtio_iommu_fault_rec_t faults[HS_COMMON_VIRTIO_IOMMU_MAX_PENDING_FAULTS];
    uint32_t fault_head, fault_count;
    uint64_t next_token;
};

typedef struct hs_common_virtio_iommu_runtime
{
    hs_common_virtio_guest_mem_t mem;
    hs_common_virtio_lock_t lock;
    hs_common_virtio_irq_callback_t irq;
    void *irq_usr;
    uint32_t transport_version;
} hs_common_virtio_iommu_runtime_t;

size_t hs_common_virtio_iommu_get_size(void);
hs_common_virtio_error_t hs_common_virtio_iommu_init(hs_common_virtio_iommu_t *dev,
        const hs_common_virtio_iommu_backend_t *backend,
        const hs_common_virtio_iommu_runtime_t *runtime);
void hs_common_virtio_iommu_deinit(hs_common_virtio_iommu_t *dev);
hs_common_virtio_error_t hs_common_virtio_iommu_loop(hs_common_virtio_iommu_t *dev);

void hs_common_virtio_iommu_system_reset(hs_common_virtio_iommu_t *dev);
void hs_common_virtio_iommu_system_reset_locked(hs_common_virtio_iommu_t *dev);
int hs_common_virtio_iommu_fault_push(hs_common_virtio_iommu_t *dev,
        const hs_common_virtio_iommu_fault_rec_t *fault);
int hs_common_virtio_iommu_fault_push_locked(hs_common_virtio_iommu_t *dev,
        const hs_common_virtio_iommu_fault_rec_t *fault);

/* 公开运行时/后端/协议结构辅助函数 */
void hs_common_virtio_iommu_runtime_init(hs_common_virtio_iommu_runtime_t *runtime);
void hs_common_virtio_iommu_runtime_set_io(hs_common_virtio_iommu_runtime_t *runtime,
        const hs_common_virtio_guest_mem_t *mem,
        const hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t irq, void *irq_usr);
void hs_common_virtio_iommu_runtime_get_io(const hs_common_virtio_iommu_runtime_t *runtime,
        hs_common_virtio_guest_mem_t *mem,
        hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t *irq, void **irq_usr);
void hs_common_virtio_iommu_runtime_set_transport_version(
        hs_common_virtio_iommu_runtime_t *runtime, uint32_t transport_version);
uint32_t hs_common_virtio_iommu_runtime_get_transport_version(
        const hs_common_virtio_iommu_runtime_t *runtime);

void hs_common_virtio_iommu_backend_init(hs_common_virtio_iommu_backend_t *backend);
void hs_common_virtio_iommu_backend_set_usr(hs_common_virtio_iommu_backend_t *backend,
        void *usr);
void *hs_common_virtio_iommu_backend_get_usr(
        const hs_common_virtio_iommu_backend_t *backend);
void hs_common_virtio_iommu_virtio_iommu_req_head_init(struct virtio_iommu_req_head *msg);
void hs_common_virtio_iommu_virtio_iommu_req_tail_init(struct virtio_iommu_req_tail *msg);
void hs_common_virtio_iommu_virtio_iommu_req_attach_init(struct virtio_iommu_req_attach *msg);
void hs_common_virtio_iommu_virtio_iommu_req_detach_init(struct virtio_iommu_req_detach *msg);
void hs_common_virtio_iommu_virtio_iommu_req_map_init(struct virtio_iommu_req_map *msg);
void hs_common_virtio_iommu_virtio_iommu_req_unmap_init(struct virtio_iommu_req_unmap *msg);
void hs_common_virtio_iommu_virtio_iommu_req_probe_init(struct virtio_iommu_req_probe *msg);
void hs_common_virtio_iommu_virtio_iommu_probe_property_init(struct virtio_iommu_probe_property *msg);
void hs_common_virtio_iommu_virtio_iommu_probe_resv_mem_init(struct virtio_iommu_probe_resv_mem *msg);
void hs_common_virtio_iommu_virtio_iommu_fault_init(struct virtio_iommu_fault *msg);

/* 公开结构辅助函数 */
void hs_common_virtio_iommu_caps_init(hs_common_virtio_iommu_caps_t *obj);
void hs_common_virtio_iommu_probe_prop_init(hs_common_virtio_iommu_probe_prop_t *obj);
void hs_common_virtio_iommu_fault_rec_init(hs_common_virtio_iommu_fault_rec_t *obj);
void hs_common_virtio_iommu_caps_set_features(hs_common_virtio_iommu_caps_t *obj, bool input_range_valid, bool domain_range_valid, bool map_unmap, bool bypass, bool probe, bool mmio, bool bypass_config);
void hs_common_virtio_iommu_caps_get_features(const hs_common_virtio_iommu_caps_t *obj, bool * input_range_valid, bool * domain_range_valid, bool * map_unmap, bool * bypass, bool * probe, bool * mmio, bool * bypass_config);
void hs_common_virtio_iommu_caps_set_input_range(hs_common_virtio_iommu_caps_t *obj, uint64_t page_size_mask, uint64_t input_start, uint64_t input_end);
void hs_common_virtio_iommu_caps_get_input_range(const hs_common_virtio_iommu_caps_t *obj, uint64_t * page_size_mask, uint64_t * input_start, uint64_t * input_end);
void hs_common_virtio_iommu_caps_set_domain_range(hs_common_virtio_iommu_caps_t *obj, uint32_t domain_start, uint32_t domain_end);
void hs_common_virtio_iommu_caps_get_domain_range(const hs_common_virtio_iommu_caps_t *obj, uint32_t * domain_start, uint32_t * domain_end);
void hs_common_virtio_iommu_caps_set_probe(hs_common_virtio_iommu_caps_t *obj, uint32_t probe_size, uint8_t initial_bypass, uint64_t phys_addr_limit);
void hs_common_virtio_iommu_caps_get_probe(const hs_common_virtio_iommu_caps_t *obj, uint32_t * probe_size, uint8_t * initial_bypass, uint64_t * phys_addr_limit);
void hs_common_virtio_iommu_probe_prop_set_all(hs_common_virtio_iommu_probe_prop_t *obj, uint8_t subtype, uint64_t start, uint64_t end);
void hs_common_virtio_iommu_probe_prop_get_all(const hs_common_virtio_iommu_probe_prop_t *obj, uint8_t * subtype, uint64_t * start, uint64_t * end);
void hs_common_virtio_iommu_fault_rec_set_all(hs_common_virtio_iommu_fault_rec_t *obj, uint8_t reason, uint32_t flags, uint32_t endpoint, uint64_t address);
void hs_common_virtio_iommu_fault_rec_get_all(const hs_common_virtio_iommu_fault_rec_t *obj, uint8_t * reason, uint32_t * flags, uint32_t * endpoint, uint64_t * address);

void hs_common_virtio_iommu_backend_set_caps_probe(
        hs_common_virtio_iommu_backend_t *backend,
        uint32_t requestq_size, uint32_t eventq_size,
        const hs_common_virtio_iommu_caps_t *caps,
        int (*get_caps)(hs_common_virtio_iommu_t *dev, hs_common_virtio_iommu_caps_t *caps),
        int (*endpoint_exists)(hs_common_virtio_iommu_t *dev, uint32_t endpoint),
        int (*probe)(hs_common_virtio_iommu_t *dev, uint64_t token, void *ctx,
                uint32_t endpoint, hs_common_virtio_iommu_probe_prop_t *props,
                uint32_t max_props, uint32_t *count));
void hs_common_virtio_iommu_backend_get_caps_probe(
        const hs_common_virtio_iommu_backend_t *backend,
        uint32_t *requestq_size, uint32_t *eventq_size,
        hs_common_virtio_iommu_caps_t *caps,
        int (**get_caps)(hs_common_virtio_iommu_t *dev, hs_common_virtio_iommu_caps_t *caps),
        int (**endpoint_exists)(hs_common_virtio_iommu_t *dev, uint32_t endpoint),
        int (**probe)(hs_common_virtio_iommu_t *dev, uint64_t token, void *ctx,
                uint32_t endpoint, hs_common_virtio_iommu_probe_prop_t *props,
                uint32_t max_props, uint32_t *count));
void hs_common_virtio_iommu_backend_set_attach_detach_callbacks(
        hs_common_virtio_iommu_backend_t *backend,
        int (*attach)(hs_common_virtio_iommu_t *dev, uint64_t token, void *ctx, uint32_t endpoint, uint32_t domain, uint32_t flags),
        int (*detach)(hs_common_virtio_iommu_t *dev, uint64_t token, void *ctx, uint32_t endpoint, uint32_t domain));
void hs_common_virtio_iommu_backend_get_attach_detach_callbacks(
        const hs_common_virtio_iommu_backend_t *backend,
        int (**attach)(hs_common_virtio_iommu_t *dev, uint64_t token, void *ctx, uint32_t endpoint, uint32_t domain, uint32_t flags),
        int (**detach)(hs_common_virtio_iommu_t *dev, uint64_t token, void *ctx, uint32_t endpoint, uint32_t domain));
void hs_common_virtio_iommu_backend_set_map_unmap_callbacks(
        hs_common_virtio_iommu_backend_t *backend,
        int (*map)(hs_common_virtio_iommu_t *dev, uint64_t token, void *ctx, uint32_t domain, uint64_t virt_start, uint64_t virt_end, uint64_t phys_start, uint32_t flags),
        int (*unmap)(hs_common_virtio_iommu_t *dev, uint64_t token, void *ctx, uint32_t domain, uint64_t virt_start, uint64_t virt_end));
void hs_common_virtio_iommu_backend_get_map_unmap_callbacks(
        const hs_common_virtio_iommu_backend_t *backend,
        int (**map)(hs_common_virtio_iommu_t *dev, uint64_t token, void *ctx, uint32_t domain, uint64_t virt_start, uint64_t virt_end, uint64_t phys_start, uint32_t flags),
        int (**unmap)(hs_common_virtio_iommu_t *dev, uint64_t token, void *ctx, uint32_t domain, uint64_t virt_start, uint64_t virt_end));
void hs_common_virtio_iommu_backend_set_poll_callbacks(
        hs_common_virtio_iommu_backend_t *backend,
        int (*poll_completions)(hs_common_virtio_iommu_t *dev, void (*cb)(hs_common_virtio_iommu_t *dev, uint64_t token, void *req_ctx, int status), hs_common_virtio_iommu_t *poll_ctx, uint32_t max),
        int (*poll_faults)(hs_common_virtio_iommu_t *dev, void (*cb)(hs_common_virtio_iommu_t *dev, const hs_common_virtio_iommu_fault_rec_t *f), hs_common_virtio_iommu_t *poll_ctx, uint32_t max));
void hs_common_virtio_iommu_backend_get_poll_callbacks(
        const hs_common_virtio_iommu_backend_t *backend,
        int (**poll_completions)(hs_common_virtio_iommu_t *dev, void (*cb)(hs_common_virtio_iommu_t *dev, uint64_t token, void *req_ctx, int status), hs_common_virtio_iommu_t *poll_ctx, uint32_t max),
        int (**poll_faults)(hs_common_virtio_iommu_t *dev, void (*cb)(hs_common_virtio_iommu_t *dev, const hs_common_virtio_iommu_fault_rec_t *f), hs_common_virtio_iommu_t *poll_ctx, uint32_t max));
void hs_common_virtio_iommu_backend_set_lifecycle_callbacks(
        hs_common_virtio_iommu_backend_t *backend,
        void (*cancel)(hs_common_virtio_iommu_t *dev, uint64_t token, void *ctx),
        void (*reset)(hs_common_virtio_iommu_t *dev));
void hs_common_virtio_iommu_backend_get_lifecycle_callbacks(
        const hs_common_virtio_iommu_backend_t *backend,
        void (**cancel)(hs_common_virtio_iommu_t *dev, uint64_t token, void *ctx),
        void (**reset)(hs_common_virtio_iommu_t *dev));

#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_VIRTIO_DEVICE_IOMMU_H__
