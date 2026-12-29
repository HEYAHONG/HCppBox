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

/** \brief 返回 IOMMU 设备结构体大小（字节）
 *
 * \return 返回设备状态结构体大小（字节）
 */
size_t hs_common_virtio_iommu_get_size(void);
/** \brief 初始化 IOMMU 设备并绑定后端与运行时配置
 *
 * \param dev 待初始化的 IOMMU 设备对象指针，不可为 NULL
 * \param backend 后端配置结构体指针，不可为 NULL，设备保存其地址
 * \param runtime 运行时配置结构体指针，不可为 NULL（含 mem/lock/irq/transport_version）
 *
 * \return 成功返回 HS_COMMON_VIRTIO_OK；参数无效或版本/后端配置错误返回对应负错误码
 */
hs_common_virtio_error_t hs_common_virtio_iommu_init(hs_common_virtio_iommu_t *dev,
        const hs_common_virtio_iommu_backend_t *backend,
        const hs_common_virtio_iommu_runtime_t *runtime);
/** \brief 反初始化 IOMMU 设备
 *
 * \param dev 指向待操作结构体的指针；为 NULL 时忽略本次操作
 */
void hs_common_virtio_iommu_deinit(hs_common_virtio_iommu_t *dev);
/** \brief 轮询并推进 IOMMU 请求、完成与故障事件
 *
 * \param dev 指向待操作结构体的指针；为 NULL 时忽略本次操作
 *
 * \return 成功返回 HS_COMMON_VIRTIO_OK；队列/设备错误返回对应负错误码
 */
hs_common_virtio_error_t hs_common_virtio_iommu_loop(hs_common_virtio_iommu_t *dev);

/** \brief 执行 IOMMU 系统复位（自锁公共包装）
 *
 * \param dev IOMMU 设备对象指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_iommu_system_reset(hs_common_virtio_iommu_t *dev);
/** \brief 执行 IOMMU 系统复位（调用者需持有设备锁）
 *
 * \param dev IOMMU 设备对象指针，调用者需持锁；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_iommu_system_reset_locked(hs_common_virtio_iommu_t *dev);
/** \brief 向 IOMMU 故障环注入故障记录（自锁公共包装）
 *
 * \param dev IOMMU 设备对象指针；不可为 NULL（为空时返回负 EINVAL）
 * \param fault 待注入的故障记录指针，不可为 NULL
 *
 * \return 成功返回 0；参数/记录非法返回负 EINVAL；故障环已满返回负 ENOSPC
 */
int hs_common_virtio_iommu_fault_push(hs_common_virtio_iommu_t *dev,
        const hs_common_virtio_iommu_fault_rec_t *fault);
/** \brief 向 IOMMU 故障环注入故障记录（调用者需持有设备锁）
 *
 * \param dev IOMMU 设备对象指针，调用者需持锁；不可为 NULL（为空时返回负 EINVAL）
 * \param fault 待注入的故障记录指针，不可为 NULL
 *
 * \return 成功返回 0；参数/记录非法返回负 EINVAL；故障环已满返回负 ENOSPC
 */
int hs_common_virtio_iommu_fault_push_locked(hs_common_virtio_iommu_t *dev,
        const hs_common_virtio_iommu_fault_rec_t *fault);

/* 公开运行时/后端/协议结构辅助函数 */
/** \brief 初始化 IOMMU 运行时配置结构体（清零并默认 transport_version=V3）
 *
 * \param runtime 运行时配置结构体指针；为 NULL 时忽略本次操作
 */
void hs_common_virtio_iommu_runtime_init(hs_common_virtio_iommu_runtime_t *runtime);
/** \brief 设置 IOMMU 运行时 I/O 配置（guest 内存、锁、IRQ 与 IRQ 用户数据同组设置）
 *
 * \param runtime 指向待设置运行时配置的指针；为 NULL 时忽略本次操作
 * \param mem 输入 guest 内存访问接口指针；可为 NULL（为空时清零 mem 配置）
 * \param lock 输入设备锁接口指针；可为 NULL（为空时清零 lock 配置）
 * \param irq 输入 IRQ 回调函数指针；可为 NULL（表示不使用中断）
 * \param irq_usr 输入 IRQ 用户上下文指针；可为 NULL
 */
void hs_common_virtio_iommu_runtime_set_io(hs_common_virtio_iommu_runtime_t *runtime,
        const hs_common_virtio_guest_mem_t *mem,
        const hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t irq, void *irq_usr);
/** \brief 获取 IOMMU 运行时 I/O 配置
 *
 * \param runtime 运行时配置只读指针；可为 NULL（为空时输出默认值）
 * \param mem 输出 guest 内存接口；可为 NULL（为空时忽略）
 * \param lock 输出设备锁接口；可为 NULL（为空时忽略）
 * \param irq 输出 IRQ 回调函数指针；可为 NULL（为空时忽略）
 * \param irq_usr 输出 IRQ 用户上下文指针；可为 NULL（为空时忽略）
 */
void hs_common_virtio_iommu_runtime_get_io(const hs_common_virtio_iommu_runtime_t *runtime,
        hs_common_virtio_guest_mem_t *mem,
        hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t *irq, void **irq_usr);
/** \brief 设置 IOMMU 运行时传输版本（独立于 I/O 配置）
 *
 * \param runtime 运行时配置结构体指针；为 NULL 时忽略本次操作
 * \param transport_version 输入传输版本号（如 HS_COMMON_VIRTIO_MMIO_VERSION_2/3）
 */
void hs_common_virtio_iommu_runtime_set_transport_version(
        hs_common_virtio_iommu_runtime_t *runtime, uint32_t transport_version);
/** \brief 获取 IOMMU 运行时传输版本
 *
 * \param runtime 运行时配置结构体只读指针；可为 NULL（返回 0）
 *
 * \return 返回配置的 transport_version；runtime 为 NULL 时返回 0
 */
uint32_t hs_common_virtio_iommu_runtime_get_transport_version(
        const hs_common_virtio_iommu_runtime_t *runtime);

/** \brief 初始化 IOMMU 后端配置结构体（清零所有字段）
 *
 * \param backend 后端配置结构体指针；为 NULL 时忽略本次操作
 */
void hs_common_virtio_iommu_backend_init(hs_common_virtio_iommu_backend_t *backend);
/** \brief 设置 IOMMU 后端用户数据指针（独立字段）
 *
 * \param backend 后端配置结构体指针；为 NULL 时忽略本次操作
 * \param usr 输入后端用户数据指针；可为 NULL
 */
void hs_common_virtio_iommu_backend_set_usr(hs_common_virtio_iommu_backend_t *backend,
        void *usr);
void *hs_common_virtio_iommu_backend_get_usr(
        const hs_common_virtio_iommu_backend_t *backend);
/** \brief 清零并初始化 virtio_iommu_req_head 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_iommu_virtio_iommu_req_head_init(struct virtio_iommu_req_head *msg);
/** \brief 清零并初始化 virtio_iommu_req_tail 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_iommu_virtio_iommu_req_tail_init(struct virtio_iommu_req_tail *msg);
/** \brief 清零并初始化 virtio_iommu_req_attach 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_iommu_virtio_iommu_req_attach_init(struct virtio_iommu_req_attach *msg);
/** \brief 清零并初始化 virtio_iommu_req_detach 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_iommu_virtio_iommu_req_detach_init(struct virtio_iommu_req_detach *msg);
/** \brief 清零并初始化 virtio_iommu_req_map 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_iommu_virtio_iommu_req_map_init(struct virtio_iommu_req_map *msg);
/** \brief 清零并初始化 virtio_iommu_req_unmap 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_iommu_virtio_iommu_req_unmap_init(struct virtio_iommu_req_unmap *msg);
/** \brief 清零并初始化 virtio_iommu_req_probe 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_iommu_virtio_iommu_req_probe_init(struct virtio_iommu_req_probe *msg);
/** \brief 清零并初始化 virtio_iommu_probe_property 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_iommu_virtio_iommu_probe_property_init(struct virtio_iommu_probe_property *msg);
/** \brief 清零并初始化 virtio_iommu_probe_resv_mem 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_iommu_virtio_iommu_probe_resv_mem_init(struct virtio_iommu_probe_resv_mem *msg);
/** \brief 清零并初始化 virtio_iommu_fault 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_iommu_virtio_iommu_fault_init(struct virtio_iommu_fault *msg);

/* 公开结构辅助函数 */
/** \brief 初始化 IOMMU 能力配置结构体（清零默认值）
 *
 * \param obj 指向待操作结构体的指针；为 NULL 时忽略本次操作
 */
void hs_common_virtio_iommu_caps_init(hs_common_virtio_iommu_caps_t *obj);
/** \brief 初始化 IOMMU 探测属性结构体（清零默认值）
 *
 * \param obj 指向待操作结构体的指针；为 NULL 时忽略本次操作
 */
void hs_common_virtio_iommu_probe_prop_init(hs_common_virtio_iommu_probe_prop_t *obj);
/** \brief 初始化 IOMMU 故障记录结构体（清零默认值）
 *
 * \param obj 指向待操作结构体的指针；为 NULL 时忽略本次操作
 */
void hs_common_virtio_iommu_fault_rec_init(hs_common_virtio_iommu_fault_rec_t *obj);
/** \brief 设置 IOMMU 能力配置的特性位字段
 *
 * \param obj 指向待操作结构体的指针；为 NULL 时忽略本次操作
 * \param input_range_valid 输入是否提供输入范围（布尔值）
 * \param domain_range_valid 输入是否提供域范围（布尔值）
 * \param map_unmap 输入是否支持 map/unmap 特性（布尔值）
 * \param bypass 输入是否支持 bypass 特性（布尔值）
 * \param probe 输入后端回调函数指针（探测端点属性）；可为 NULL（表示未提供该回调）
 * \param mmio 输入是否支持 MMIO 特性（布尔值）
 * \param bypass_config 输入是否支持 bypass 配置特性（布尔值）
 */
void hs_common_virtio_iommu_caps_set_features(hs_common_virtio_iommu_caps_t *obj, bool input_range_valid, bool domain_range_valid, bool map_unmap, bool bypass, bool probe, bool mmio, bool bypass_config);
/** \brief 获取 IOMMU 能力配置的特性位字段
 *
 * \param obj 指向目标结构体的只读指针；可为 NULL（为空时输出默认值/返回零值或 false）
 * \param input_range_valid 输出是否提供输入范围；可为 NULL（为空时忽略）
 * \param domain_range_valid 输出是否提供域范围；可为 NULL（为空时忽略）
 * \param map_unmap 输出是否支持 map/unmap 特性；可为 NULL（为空时忽略）
 * \param bypass 输出是否支持 bypass 特性；可为 NULL（为空时忽略）
 * \param probe 输出后端回调函数指针（探测端点属性）；可为 NULL（为空时忽略）
 * \param mmio 输出是否支持 MMIO 特性；可为 NULL（为空时忽略）
 * \param bypass_config 输出是否支持 bypass 配置特性；可为 NULL（为空时忽略）
 */
void hs_common_virtio_iommu_caps_get_features(const hs_common_virtio_iommu_caps_t *obj, bool * input_range_valid, bool * domain_range_valid, bool * map_unmap, bool * bypass, bool * probe, bool * mmio, bool * bypass_config);
/** \brief 设置 IOMMU 能力配置的input_range字段
 *
 * \param obj 指向待操作结构体的指针；为 NULL 时忽略本次操作
 * \param page_size_mask 输入支持的页大小掩码
 * \param input_start 输入输入地址起始（字节）
 * \param input_end 输入输入地址结束（字节）
 */
void hs_common_virtio_iommu_caps_set_input_range(hs_common_virtio_iommu_caps_t *obj, uint64_t page_size_mask, uint64_t input_start, uint64_t input_end);
/** \brief 获取 IOMMU 能力配置的input_range字段
 *
 * \param obj 指向目标结构体的只读指针；可为 NULL（为空时输出默认值/返回零值或 false）
 * \param page_size_mask 输出支持的页大小掩码；可为 NULL（为空时忽略）
 * \param input_start 输出输入地址起始（字节）；可为 NULL（为空时忽略）
 * \param input_end 输出输入地址结束（字节）；可为 NULL（为空时忽略）
 */
void hs_common_virtio_iommu_caps_get_input_range(const hs_common_virtio_iommu_caps_t *obj, uint64_t * page_size_mask, uint64_t * input_start, uint64_t * input_end);
/** \brief 设置 IOMMU 能力配置的domain_range字段
 *
 * \param obj 指向待操作结构体的指针；为 NULL 时忽略本次操作
 * \param domain_start 输入最小域编号
 * \param domain_end 输入最大域编号
 */
void hs_common_virtio_iommu_caps_set_domain_range(hs_common_virtio_iommu_caps_t *obj, uint32_t domain_start, uint32_t domain_end);
/** \brief 获取 IOMMU 能力配置的domain_range字段
 *
 * \param obj 指向目标结构体的只读指针；可为 NULL（为空时输出默认值/返回零值或 false）
 * \param domain_start 输出最小域编号；可为 NULL（为空时忽略）
 * \param domain_end 输出最大域编号；可为 NULL（为空时忽略）
 */
void hs_common_virtio_iommu_caps_get_domain_range(const hs_common_virtio_iommu_caps_t *obj, uint32_t * domain_start, uint32_t * domain_end);
/** \brief 设置 IOMMU 能力配置的probe字段
 *
 * \param obj 指向待操作结构体的指针；为 NULL 时忽略本次操作
 * \param probe_size 输入探测属性最大字节数
 * \param initial_bypass 输入初始 bypass 状态
 * \param phys_addr_limit 输入物理地址上限
 */
void hs_common_virtio_iommu_caps_set_probe(hs_common_virtio_iommu_caps_t *obj, uint32_t probe_size, uint8_t initial_bypass, uint64_t phys_addr_limit);
/** \brief 获取 IOMMU 能力配置的probe字段
 *
 * \param obj 指向目标结构体的只读指针；可为 NULL（为空时输出默认值/返回零值或 false）
 * \param probe_size 输出探测属性最大字节数；可为 NULL（为空时忽略）
 * \param initial_bypass 输出初始 bypass 状态；可为 NULL（为空时忽略）
 * \param phys_addr_limit 输出物理地址上限；可为 NULL（为空时忽略）
 */
void hs_common_virtio_iommu_caps_get_probe(const hs_common_virtio_iommu_caps_t *obj, uint32_t * probe_size, uint8_t * initial_bypass, uint64_t * phys_addr_limit);
/** \brief 设置 IOMMU 探测属性的全部字段字段
 *
 * \param obj 指向待操作结构体的指针；为 NULL 时忽略本次操作
 * \param subtype 输入属性子类型
 * \param start 输入起始地址
 * \param end 输入结束地址
 */
void hs_common_virtio_iommu_probe_prop_set_all(hs_common_virtio_iommu_probe_prop_t *obj, uint8_t subtype, uint64_t start, uint64_t end);
/** \brief 获取 IOMMU 探测属性的全部字段字段
 *
 * \param obj 指向目标结构体的只读指针；可为 NULL（为空时输出默认值/返回零值或 false）
 * \param subtype 输出属性子类型；可为 NULL（为空时忽略）
 * \param start 输出起始地址；可为 NULL（为空时忽略）
 * \param end 输出结束地址；可为 NULL（为空时忽略）
 */
void hs_common_virtio_iommu_probe_prop_get_all(const hs_common_virtio_iommu_probe_prop_t *obj, uint8_t * subtype, uint64_t * start, uint64_t * end);
/** \brief 设置 IOMMU 故障记录的全部字段字段
 *
 * \param obj 指向待操作结构体的指针；为 NULL 时忽略本次操作
 * \param reason 输入故障原因码
 * \param flags 输入标志位掩码
 * \param endpoint 输入端点编号
 * \param address 输入故障地址
 */
void hs_common_virtio_iommu_fault_rec_set_all(hs_common_virtio_iommu_fault_rec_t *obj, uint8_t reason, uint32_t flags, uint32_t endpoint, uint64_t address);
/** \brief 获取 IOMMU 故障记录的全部字段字段
 *
 * \param obj 指向目标结构体的只读指针；可为 NULL（为空时输出默认值/返回零值或 false）
 * \param reason 输出故障原因码；可为 NULL（为空时忽略）
 * \param flags 输出标志位掩码；可为 NULL（为空时忽略）
 * \param endpoint 输出端点编号；可为 NULL（为空时忽略）
 * \param address 输出故障地址；可为 NULL（为空时忽略）
 */
void hs_common_virtio_iommu_fault_rec_get_all(const hs_common_virtio_iommu_fault_rec_t *obj, uint8_t * reason, uint32_t * flags, uint32_t * endpoint, uint64_t * address);

/** \brief 设置 IOMMU 后端能力、探测与端点回调相关字段与回调
 *
 * \param backend 后端配置结构体指针；为 NULL 时忽略本次操作
 * \param requestq_size 输入请求队列大小
 * \param eventq_size 输入事件队列大小
 * \param caps 输入能力配置结构体指针；可为 NULL（按函数约定清零或不设置）
 * \param get_caps 输入后端回调函数指针（获取后端能力）；可为 NULL（表示未提供该回调）
 * \param endpoint_exists 输入后端回调函数指针（查询端点是否存在）；可为 NULL（表示未提供该回调）
 * \param probe 输入后端回调函数指针（探测端点属性）；可为 NULL（表示未提供该回调）
 */
void hs_common_virtio_iommu_backend_set_caps_probe(
        hs_common_virtio_iommu_backend_t *backend,
        uint32_t requestq_size, uint32_t eventq_size,
        const hs_common_virtio_iommu_caps_t *caps,
        int (*get_caps)(hs_common_virtio_iommu_t *dev, hs_common_virtio_iommu_caps_t *caps),
        int (*endpoint_exists)(hs_common_virtio_iommu_t *dev, uint32_t endpoint),
        int (*probe)(hs_common_virtio_iommu_t *dev, uint64_t token, void *ctx,
                uint32_t endpoint, hs_common_virtio_iommu_probe_prop_t *props,
                uint32_t max_props, uint32_t *count));
/** \brief 获取 IOMMU 后端能力、探测与端点回调相关字段与回调
 *
 * \param backend 后端配置结构体只读指针；可为 NULL（为空时输出零值/NULL）
 * \param requestq_size 输出请求队列大小；可为 NULL（为空时忽略）
 * \param eventq_size 输出事件队列大小；可为 NULL（为空时忽略）
 * \param caps 输出能力配置结构体指针；可为 NULL（为空时忽略）
 * \param get_caps 输出后端回调函数指针（获取后端能力）；可为 NULL（为空时忽略）
 * \param endpoint_exists 输出后端回调函数指针（查询端点是否存在）；可为 NULL（为空时忽略）
 * \param probe 输出后端回调函数指针（探测端点属性）；可为 NULL（为空时忽略）
 */
void hs_common_virtio_iommu_backend_get_caps_probe(
        const hs_common_virtio_iommu_backend_t *backend,
        uint32_t *requestq_size, uint32_t *eventq_size,
        hs_common_virtio_iommu_caps_t *caps,
        int (**get_caps)(hs_common_virtio_iommu_t *dev, hs_common_virtio_iommu_caps_t *caps),
        int (**endpoint_exists)(hs_common_virtio_iommu_t *dev, uint32_t endpoint),
        int (**probe)(hs_common_virtio_iommu_t *dev, uint64_t token, void *ctx,
                uint32_t endpoint, hs_common_virtio_iommu_probe_prop_t *props,
                uint32_t max_props, uint32_t *count));
/** \brief 设置 IOMMU 后端attach/detach 回调相关字段与回调
 *
 * \param backend 后端配置结构体指针；为 NULL 时忽略本次操作
 * \param attach 输入后端回调函数指针（设备附加到域）；可为 NULL（表示未提供该回调）
 * \param detach 输入后端回调函数指针（设备从域分离）；可为 NULL（表示未提供该回调）
 */
void hs_common_virtio_iommu_backend_set_attach_detach_callbacks(
        hs_common_virtio_iommu_backend_t *backend,
        int (*attach)(hs_common_virtio_iommu_t *dev, uint64_t token, void *ctx, uint32_t endpoint, uint32_t domain, uint32_t flags),
        int (*detach)(hs_common_virtio_iommu_t *dev, uint64_t token, void *ctx, uint32_t endpoint, uint32_t domain));
/** \brief 获取 IOMMU 后端attach/detach 回调相关字段与回调
 *
 * \param backend 后端配置结构体只读指针；可为 NULL（为空时输出零值/NULL）
 * \param attach 输出后端回调函数指针（设备附加到域）；可为 NULL（为空时忽略）
 * \param detach 输出后端回调函数指针（设备从域分离）；可为 NULL（为空时忽略）
 */
void hs_common_virtio_iommu_backend_get_attach_detach_callbacks(
        const hs_common_virtio_iommu_backend_t *backend,
        int (**attach)(hs_common_virtio_iommu_t *dev, uint64_t token, void *ctx, uint32_t endpoint, uint32_t domain, uint32_t flags),
        int (**detach)(hs_common_virtio_iommu_t *dev, uint64_t token, void *ctx, uint32_t endpoint, uint32_t domain));
/** \brief 设置 IOMMU 后端map/unmap 回调相关字段与回调
 *
 * \param backend 后端配置结构体指针；为 NULL 时忽略本次操作
 * \param map 输入后端回调函数指针（建立映射）；可为 NULL（表示未提供该回调）
 * \param unmap 输入后端回调函数指针（解除映射）；可为 NULL（表示未提供该回调）
 */
void hs_common_virtio_iommu_backend_set_map_unmap_callbacks(
        hs_common_virtio_iommu_backend_t *backend,
        int (*map)(hs_common_virtio_iommu_t *dev, uint64_t token, void *ctx, uint32_t domain, uint64_t virt_start, uint64_t virt_end, uint64_t phys_start, uint32_t flags),
        int (*unmap)(hs_common_virtio_iommu_t *dev, uint64_t token, void *ctx, uint32_t domain, uint64_t virt_start, uint64_t virt_end));
/** \brief 获取 IOMMU 后端map/unmap 回调相关字段与回调
 *
 * \param backend 后端配置结构体只读指针；可为 NULL（为空时输出零值/NULL）
 * \param map 输出后端回调函数指针（建立映射）；可为 NULL（为空时忽略）
 * \param unmap 输出后端回调函数指针（解除映射）；可为 NULL（为空时忽略）
 */
void hs_common_virtio_iommu_backend_get_map_unmap_callbacks(
        const hs_common_virtio_iommu_backend_t *backend,
        int (**map)(hs_common_virtio_iommu_t *dev, uint64_t token, void *ctx, uint32_t domain, uint64_t virt_start, uint64_t virt_end, uint64_t phys_start, uint32_t flags),
        int (**unmap)(hs_common_virtio_iommu_t *dev, uint64_t token, void *ctx, uint32_t domain, uint64_t virt_start, uint64_t virt_end));
/** \brief 设置 IOMMU 后端完成与故障轮询回调相关字段与回调
 *
 * \param backend 后端配置结构体指针；为 NULL 时忽略本次操作
 * \param poll_completions 输入后端回调函数指针（轮询完成事件）；可为 NULL（表示未提供该回调）
 * \param poll_faults 输入后端回调函数指针（轮询故障事件）；可为 NULL（表示未提供该回调）
 */
void hs_common_virtio_iommu_backend_set_poll_callbacks(
        hs_common_virtio_iommu_backend_t *backend,
        int (*poll_completions)(hs_common_virtio_iommu_t *dev, void (*cb)(hs_common_virtio_iommu_t *dev, uint64_t token, void *req_ctx, int status), hs_common_virtio_iommu_t *poll_ctx, uint32_t max),
        int (*poll_faults)(hs_common_virtio_iommu_t *dev, void (*cb)(hs_common_virtio_iommu_t *dev, const hs_common_virtio_iommu_fault_rec_t *f), hs_common_virtio_iommu_t *poll_ctx, uint32_t max));
/** \brief 获取 IOMMU 后端完成与故障轮询回调相关字段与回调
 *
 * \param backend 后端配置结构体只读指针；可为 NULL（为空时输出零值/NULL）
 * \param poll_completions 输出后端回调函数指针（轮询完成事件）；可为 NULL（为空时忽略）
 * \param poll_faults 输出后端回调函数指针（轮询故障事件）；可为 NULL（为空时忽略）
 */
void hs_common_virtio_iommu_backend_get_poll_callbacks(
        const hs_common_virtio_iommu_backend_t *backend,
        int (**poll_completions)(hs_common_virtio_iommu_t *dev, void (*cb)(hs_common_virtio_iommu_t *dev, uint64_t token, void *req_ctx, int status), hs_common_virtio_iommu_t *poll_ctx, uint32_t max),
        int (**poll_faults)(hs_common_virtio_iommu_t *dev, void (*cb)(hs_common_virtio_iommu_t *dev, const hs_common_virtio_iommu_fault_rec_t *f), hs_common_virtio_iommu_t *poll_ctx, uint32_t max));
/** \brief 设置 IOMMU 后端生命周期取消/复位回调相关字段与回调
 *
 * \param backend 后端配置结构体指针；为 NULL 时忽略本次操作
 * \param cancel 输入后端回调函数指针（取消异步请求）；可为 NULL（表示未提供该回调）
 * \param reset 输入后端回调函数指针（复位后端）；可为 NULL（表示未提供该回调）
 */
void hs_common_virtio_iommu_backend_set_lifecycle_callbacks(
        hs_common_virtio_iommu_backend_t *backend,
        void (*cancel)(hs_common_virtio_iommu_t *dev, uint64_t token, void *ctx),
        void (*reset)(hs_common_virtio_iommu_t *dev));
/** \brief 获取 IOMMU 后端生命周期取消/复位回调相关字段与回调
 *
 * \param backend 后端配置结构体只读指针；可为 NULL（为空时输出零值/NULL）
 * \param cancel 输出后端回调函数指针（取消异步请求）；可为 NULL（为空时忽略）
 * \param reset 输出后端回调函数指针（复位后端）；可为 NULL（为空时忽略）
 */
void hs_common_virtio_iommu_backend_get_lifecycle_callbacks(
        const hs_common_virtio_iommu_backend_t *backend,
        void (**cancel)(hs_common_virtio_iommu_t *dev, uint64_t token, void *ctx),
        void (**reset)(hs_common_virtio_iommu_t *dev));

#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_VIRTIO_DEVICE_IOMMU_H__
