/***************************************************************
 * Name:      virtio_net.h
 * Purpose:   声明virtio-net设备接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_VIRTIO_DEVICE_NET_H__
#define __HS_COMMON_VIRTIO_DEVICE_NET_H__
#include "../../virtio.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#ifndef HS_COMMON_VIRTIO_NET_MAX_QUEUE_PAIRS
#define HS_COMMON_VIRTIO_NET_MAX_QUEUE_PAIRS 16u
#endif
#ifndef HS_COMMON_VIRTIO_NET_DATA_QUEUE_SIZE
#define HS_COMMON_VIRTIO_NET_DATA_QUEUE_SIZE 8u
#endif
#ifndef HS_COMMON_VIRTIO_NET_CTRL_QUEUE_SIZE
#define HS_COMMON_VIRTIO_NET_CTRL_QUEUE_SIZE 4u
#endif
#ifndef HS_COMMON_VIRTIO_NET_RSS_MAX_KEY_SIZE
#define HS_COMMON_VIRTIO_NET_RSS_MAX_KEY_SIZE 40u
#endif
#ifndef HS_COMMON_VIRTIO_NET_RSS_MAX_TABLE_LEN
#define HS_COMMON_VIRTIO_NET_RSS_MAX_TABLE_LEN 128u
#endif
#ifndef HS_COMMON_VIRTIO_NET_MAX_RSS_CONTEXTS
#define HS_COMMON_VIRTIO_NET_MAX_RSS_CONTEXTS 4u
#endif
#ifndef HS_COMMON_VIRTIO_NET_MAX_MAC_TABLE
#define HS_COMMON_VIRTIO_NET_MAX_MAC_TABLE 64u
#endif
#define HS_COMMON_VIRTIO_NET_MAX_QUEUES (2u * HS_COMMON_VIRTIO_NET_MAX_QUEUE_PAIRS + 1u)

#define HS_COMMON_VIRTIO_NET_ROLE_RX 1u
#define HS_COMMON_VIRTIO_NET_ROLE_TX 2u
#define HS_COMMON_VIRTIO_NET_ROLE_CTRL 3u

#define HS_COMMON_VIRTIO_NET_F_CSUM 0u
#define HS_COMMON_VIRTIO_NET_F_GUEST_CSUM 1u
#define HS_COMMON_VIRTIO_NET_F_CTRL_GUEST_OFFLOADS 2u
#define HS_COMMON_VIRTIO_NET_F_MTU 3u
#define HS_COMMON_VIRTIO_NET_F_MAC 5u
#define HS_COMMON_VIRTIO_NET_F_GSO 6u
#define HS_COMMON_VIRTIO_NET_F_GUEST_TSO4 7u
#define HS_COMMON_VIRTIO_NET_F_GUEST_TSO6 8u
#define HS_COMMON_VIRTIO_NET_F_GUEST_ECN 9u
#define HS_COMMON_VIRTIO_NET_F_GUEST_UFO 10u
#define HS_COMMON_VIRTIO_NET_F_HOST_TSO4 11u
#define HS_COMMON_VIRTIO_NET_F_HOST_TSO6 12u
#define HS_COMMON_VIRTIO_NET_F_HOST_ECN 13u
#define HS_COMMON_VIRTIO_NET_F_HOST_UFO 14u
#define HS_COMMON_VIRTIO_NET_F_MRG_RXBUF 15u
#define HS_COMMON_VIRTIO_NET_F_STATUS 16u
#define HS_COMMON_VIRTIO_NET_F_CTRL_VQ 17u
#define HS_COMMON_VIRTIO_NET_F_CTRL_RX 18u
#define HS_COMMON_VIRTIO_NET_F_CTRL_VLAN 19u
#define HS_COMMON_VIRTIO_NET_F_CTRL_RX_EXTRA 20u
#define HS_COMMON_VIRTIO_NET_F_GUEST_ANNOUNCE 21u
#define HS_COMMON_VIRTIO_NET_F_MQ 22u
#define HS_COMMON_VIRTIO_NET_F_CTRL_MAC_ADDR 23u
#define HS_COMMON_VIRTIO_NET_F_DEVICE_STATS 50u
#define HS_COMMON_VIRTIO_NET_F_HASH_TUNNEL 51u
#define HS_COMMON_VIRTIO_NET_F_VQ_NOTF_COAL 52u
#define HS_COMMON_VIRTIO_NET_F_NOTF_COAL 53u
#define HS_COMMON_VIRTIO_NET_F_GUEST_USO4 54u
#define HS_COMMON_VIRTIO_NET_F_GUEST_USO6 55u
#define HS_COMMON_VIRTIO_NET_F_HOST_USO 56u
#define HS_COMMON_VIRTIO_NET_F_HASH_REPORT 57u
#define HS_COMMON_VIRTIO_NET_F_GUEST_HDRLEN 59u
#define HS_COMMON_VIRTIO_NET_F_RSS 60u
#define HS_COMMON_VIRTIO_NET_F_RSC_EXT 61u
#define HS_COMMON_VIRTIO_NET_F_STANDBY 62u
#define HS_COMMON_VIRTIO_NET_F_SPEED_DUPLEX 63u
#define HS_COMMON_VIRTIO_NET_F_RSS_CONTEXT 64u
#define HS_COMMON_VIRTIO_NET_F_GUEST_UDP_TUNNEL_GSO 65u
#define HS_COMMON_VIRTIO_NET_F_GUEST_UDP_TUNNEL_GSO_CSUM 66u
#define HS_COMMON_VIRTIO_NET_F_HOST_UDP_TUNNEL_GSO 67u
#define HS_COMMON_VIRTIO_NET_F_HOST_UDP_TUNNEL_GSO_CSUM 68u
#define HS_COMMON_VIRTIO_NET_F_OUT_NET_HEADER 69u
#define HS_COMMON_VIRTIO_NET_F_IPSEC 70u

#define HS_COMMON_VIRTIO_NET_CTRL_RX 0u
#define HS_COMMON_VIRTIO_NET_CTRL_RX_PROMISC 0u
#define HS_COMMON_VIRTIO_NET_CTRL_RX_ALLMULTI 1u
#define HS_COMMON_VIRTIO_NET_CTRL_RX_ALLUNI 2u
#define HS_COMMON_VIRTIO_NET_CTRL_RX_NOMULTI 3u
#define HS_COMMON_VIRTIO_NET_CTRL_RX_NOUNI 4u
#define HS_COMMON_VIRTIO_NET_CTRL_RX_NOBCAST 5u

#define HS_COMMON_VIRTIO_NET_CTRL_MAC 1u
#define HS_COMMON_VIRTIO_NET_CTRL_MAC_TABLE_SET 0u
#define HS_COMMON_VIRTIO_NET_CTRL_MAC_ADDR_SET 1u

#define HS_COMMON_VIRTIO_NET_CTRL_VLAN 2u
#define HS_COMMON_VIRTIO_NET_CTRL_VLAN_ADD 0u
#define HS_COMMON_VIRTIO_NET_CTRL_VLAN_DEL 1u

#define HS_COMMON_VIRTIO_NET_CTRL_ANNOUNCE 3u
#define HS_COMMON_VIRTIO_NET_CTRL_ANNOUNCE_ACK 0u

#define HS_COMMON_VIRTIO_NET_CTRL_MQ 4u
#define HS_COMMON_VIRTIO_NET_CTRL_MQ_VQ_PAIRS_SET 0u
#define HS_COMMON_VIRTIO_NET_CTRL_MQ_RSS_CONFIG 1u
#define HS_COMMON_VIRTIO_NET_CTRL_MQ_HASH_CONFIG 2u
#define HS_COMMON_VIRTIO_NET_CTRL_MQ_VQ_PAIRS_MIN 1u
#define HS_COMMON_VIRTIO_NET_CTRL_MQ_VQ_PAIRS_MAX 0x8000u

#define HS_COMMON_VIRTIO_NET_CTRL_GUEST_OFFLOADS 5u
#define HS_COMMON_VIRTIO_NET_CTRL_GUEST_OFFLOADS_SET 0u

#define HS_COMMON_VIRTIO_NET_CTRL_NOTF_COAL 6u
#define HS_COMMON_VIRTIO_NET_CTRL_NOTF_COAL_TX_SET 0u
#define HS_COMMON_VIRTIO_NET_CTRL_NOTF_COAL_RX_SET 1u
#define HS_COMMON_VIRTIO_NET_CTRL_NOTF_COAL_VQ_SET 2u
#define HS_COMMON_VIRTIO_NET_CTRL_NOTF_COAL_VQ_GET 3u

#define HS_COMMON_VIRTIO_NET_CTRL_HASH_TUNNEL 7u
#define HS_COMMON_VIRTIO_NET_CTRL_HASH_TUNNEL_SET 0u

#define HS_COMMON_VIRTIO_NET_CTRL_STATS 8u
#define HS_COMMON_VIRTIO_NET_CTRL_STATS_QUERY 0u
#define HS_COMMON_VIRTIO_NET_CTRL_STATS_GET 1u
#define HS_COMMON_VIRTIO_NET_STATS_TYPE_REPLY_RX_BASIC 0u
#define HS_COMMON_VIRTIO_NET_STATS_TYPE_REPLY_RX_CSUM 1u
#define HS_COMMON_VIRTIO_NET_STATS_TYPE_REPLY_RX_GSO 2u
#define HS_COMMON_VIRTIO_NET_STATS_TYPE_REPLY_RX_SPEED 3u
#define HS_COMMON_VIRTIO_NET_STATS_TYPE_REPLY_TX_BASIC 16u
#define HS_COMMON_VIRTIO_NET_STATS_TYPE_REPLY_TX_CSUM 17u
#define HS_COMMON_VIRTIO_NET_STATS_TYPE_REPLY_TX_GSO 18u
#define HS_COMMON_VIRTIO_NET_STATS_TYPE_REPLY_TX_SPEED 19u
#define HS_COMMON_VIRTIO_NET_STATS_TYPE_REPLY_CVQ 32u

#define HS_COMMON_VIRTIO_NET_CTRL_RSS_CONTEXT 9u
#define HS_COMMON_VIRTIO_NET_CTRL_RSS_CONTEXT_CAP_GET 0u
#define HS_COMMON_VIRTIO_NET_CTRL_RSS_CONTEXT_ADD 1u
#define HS_COMMON_VIRTIO_NET_CTRL_RSS_CONTEXT_MOD 2u
#define HS_COMMON_VIRTIO_NET_CTRL_RSS_CONTEXT_DEL 3u

#define HS_COMMON_VIRTIO_NET_OK 0u
#define HS_COMMON_VIRTIO_NET_ERR 1u

#define HS_COMMON_VIRTIO_NET_HDR_F_NEEDS_CSUM 0x01u
#define HS_COMMON_VIRTIO_NET_HDR_F_DATA_VALID 0x02u
#define HS_COMMON_VIRTIO_NET_HDR_F_RSC_INFO 0x04u
#define HS_COMMON_VIRTIO_NET_HDR_F_UDP_TUNNEL_CSUM 0x08u
#define HS_COMMON_VIRTIO_NET_HDR_F_SECURITY 0x10u
#define HS_COMMON_VIRTIO_NET_HDR_F_SECURITY_ERR 0x20u
#define HS_COMMON_VIRTIO_NET_HDR_F_SECURITY_SOFT_EXPIRY 0x40u
#define HS_COMMON_VIRTIO_NET_HDR_GSO_NONE 0x00u
#define HS_COMMON_VIRTIO_NET_HDR_GSO_TCPV4 0x01u
#define HS_COMMON_VIRTIO_NET_HDR_GSO_UDP 0x03u
#define HS_COMMON_VIRTIO_NET_HDR_GSO_TCPV6 0x04u
#define HS_COMMON_VIRTIO_NET_HDR_GSO_UDP_L4 0x05u
#define HS_COMMON_VIRTIO_NET_HDR_GSO_UDP_TUNNEL_IPV4 0x20u
#define HS_COMMON_VIRTIO_NET_HDR_GSO_UDP_TUNNEL_IPV6 0x40u
#define HS_COMMON_VIRTIO_NET_HDR_GSO_ECN 0x80u

#define HS_COMMON_VIRTIO_NET_CAP_TX_CSUM (1ULL << 0)
#define HS_COMMON_VIRTIO_NET_CAP_RX_CSUM (1ULL << 1)
#define HS_COMMON_VIRTIO_NET_CAP_TX_GSO (1ULL << 2)
#define HS_COMMON_VIRTIO_NET_CAP_RX_GSO (1ULL << 3)
#define HS_COMMON_VIRTIO_NET_CAP_TX_TUNNEL_GSO (1ULL << 4)
#define HS_COMMON_VIRTIO_NET_CAP_RX_TUNNEL_GSO (1ULL << 5)
#define HS_COMMON_VIRTIO_NET_CAP_RX_HASH (1ULL << 6)
#define HS_COMMON_VIRTIO_NET_CAP_HASH_TUNNEL (1ULL << 7)
#define HS_COMMON_VIRTIO_NET_CAP_RX_QUEUE_HINT (1ULL << 8)

typedef struct hs_common_virtio_net_t hs_common_virtio_net_t;

typedef struct hs_common_virtio_net_tx_meta
{
    uint8_t flags;
    uint8_t gso_type;
    uint16_t hdr_len;
    uint16_t gso_size;
    uint16_t csum_start;
    uint16_t csum_offset;
    uint16_t outer_th_offset;
    uint16_t inner_nh_offset;
    uint16_t outer_nh_offset;
    uint32_t payload_len;
} hs_common_virtio_net_tx_meta_t;

typedef struct hs_common_virtio_net_tx_slot hs_common_virtio_net_tx_slot_t;

/** \brief virtio-net发送包负载读取回调
 *
 * \param ctx 读取上下文（发送槽指针）
 * \param token 发送事务令牌，按值匹配活动发送槽
 * \param off 包内读取偏移（字节）
 * \param buf 输出缓冲区指针，len为0时可为NULL
 * \param len 待读取字节数
 * \return 读取成功返回true，否则返回false
 */
typedef bool (*hs_common_virtio_net_tx_read_fn)(hs_common_virtio_net_tx_slot_t *ctx,
        uint64_t token, uint32_t off, uint8_t *buf, size_t len);

typedef struct hs_common_virtio_net_tx_packet
{
    uint16_t queue_index;
    uint32_t slot;
    hs_common_virtio_net_tx_meta_t meta;
    hs_common_virtio_net_tx_read_fn read;
    hs_common_virtio_net_tx_slot_t *read_ctx;
} hs_common_virtio_net_tx_packet_t;

typedef enum
{
    HS_COMMON_VIRTIO_NET_TX_DONE = 0,
    HS_COMMON_VIRTIO_NET_TX_PENDING = 1,
    HS_COMMON_VIRTIO_NET_TX_DROPPED = 2,
    HS_COMMON_VIRTIO_NET_TX_BLOCKED = 3
} hs_common_virtio_net_tx_result_t;

typedef struct hs_common_virtio_net_tx_completion
{
    uint64_t token;
    void *ctx;
    uint8_t status;
    uint8_t pad[3];
    uint32_t tx_bytes;
    uint32_t segments;
    uint64_t segments_bytes;
} hs_common_virtio_net_tx_completion_t;

typedef struct hs_common_virtio_net_rx_packet
{
    uint16_t queue_hint;
    uint8_t flags;
    uint8_t gso_type;
    uint16_t hdr_len;
    uint16_t gso_size;
    uint16_t csum_start;
    uint16_t csum_offset;
    uint16_t outer_th_offset;
    uint16_t inner_nh_offset;
    uint16_t outer_nh_offset;
    uint32_t hash_value;
    uint16_t hash_report;
    uint16_t rsc_segments;
    uint16_t rsc_dup_acks;
    uint32_t rsc_valid : 1;
    uint32_t csum_bad : 1;
    uint32_t gso_ecn : 1;
    const uint8_t *payload;
    uint32_t payload_len;
} hs_common_virtio_net_rx_packet_t;

typedef struct hs_common_virtio_net_params
{
    uint8_t mac[6];
    uint16_t max_virtqueue_pairs;
    uint16_t mtu;
    uint32_t speed;
    uint8_t duplex;
    uint8_t rss_max_key_size;
    uint16_t rss_max_indirection_table_length;
    uint32_t supported_hash_types;
    uint32_t supported_tunnel_types;
    uint16_t max_rss_contexts;
    hs_common_virtio_features_t requested_features;
    uint32_t link_up : 1;
    uint32_t standby : 1;
    uint32_t reserved : 30;
} hs_common_virtio_net_params_t;

typedef struct hs_common_virtio_net_backend
{
    void *usr;
    uint64_t caps[2];
    hs_common_virtio_net_params_t params;

    hs_common_virtio_net_tx_result_t (*tx)(hs_common_virtio_net_t *dev,
            const hs_common_virtio_net_tx_packet_t *pkt,
            uint64_t token, void *ctx);
    bool (*tx_poll)(hs_common_virtio_net_t *dev, hs_common_virtio_net_tx_completion_t *out);
    void (*tx_cancel)(hs_common_virtio_net_t *dev, uint64_t token, void *ctx);

    int (*rx_poll)(hs_common_virtio_net_t *dev, hs_common_virtio_net_rx_packet_t *pkt);
    void (*rx_release)(hs_common_virtio_net_t *dev, const hs_common_virtio_net_rx_packet_t *pkt);

    uint64_t (*time_us)(hs_common_virtio_net_t *dev);

    void (*guest_offloads_changed)(hs_common_virtio_net_t *dev, uint64_t offloads);
    void (*mq_changed)(hs_common_virtio_net_t *dev, uint16_t enabled_tx_pairs, uint16_t enabled_rx_pairs);
    void (*rss_changed)(hs_common_virtio_net_t *dev, const uint16_t *table, uint16_t table_len,
            uint16_t unclassified);
    void (*hash_changed)(hs_common_virtio_net_t *dev, uint32_t hash_types, const uint8_t *key,
            uint32_t key_len, uint32_t tunnel_types);
    void (*mac_changed)(hs_common_virtio_net_t *dev, const uint8_t mac[6]);
    void (*stop)(hs_common_virtio_net_t *dev);
    void (*reset)(hs_common_virtio_net_t *dev);
} hs_common_virtio_net_backend_t;

#define VIRTIO_NET_SLOT_IDLE 0u
#define VIRTIO_NET_SLOT_HELD 1u
#define VIRTIO_NET_SLOT_BLOCKED 2u
#define VIRTIO_NET_SLOT_PENDING 3u
#define VIRTIO_NET_SLOT_DONE 4u

struct hs_common_virtio_net_tx_slot
{
    hs_common_virtio_chain_t chain;
    hs_common_virtio_net_t *dev;
    uint64_t token;
    uint32_t generation;
    uint32_t state;
    uint32_t queue_index;
    uint32_t header_len;
    uint32_t payload_len;
    hs_common_virtio_net_tx_meta_t meta;
    uint32_t completion_status;
    uint32_t completion_tx_bytes;
    uint32_t completion_segments;
    uint64_t completion_segments_bytes;
    uint32_t done : 1;
    uint32_t reserved_bits : 31;
};

typedef struct hs_common_virtio_net_queue_state
{
    hs_common_virtio_net_tx_slot_t tx_slots[HS_COMMON_VIRTIO_NET_DATA_QUEUE_SIZE];
    uint32_t tx_head, tx_tail, tx_count;
    hs_common_virtio_chain_t rx_pool[HS_COMMON_VIRTIO_NET_DATA_QUEUE_SIZE];
    uint32_t rx_head, rx_count;
    uint32_t coal_max_packets, coal_max_usecs;
    uint32_t pending_pkts;
    uint64_t first_pkt_us;
    uint32_t coal_check : 1;
    uint32_t first_pkt_valid : 1;
    uint32_t reserved_bits : 30;
    uint64_t rx_notifications, rx_packets, rx_bytes, rx_interrupts;
    uint64_t rx_drops, rx_drop_overruns;
    uint64_t tx_notifications, tx_packets, tx_bytes, tx_interrupts;
    uint64_t tx_drops, tx_drop_malformed;
    uint64_t rx_csum_valid, rx_needs_csum, rx_csum_none, rx_csum_bad;
    uint64_t tx_csum_none, tx_needs_csum;
    uint64_t rx_gso_packets, rx_gso_bytes, rx_gso_packets_coalesced, rx_gso_bytes_coalesced;
    uint64_t tx_gso_packets, tx_gso_bytes, tx_gso_segments, tx_gso_segments_bytes;
    uint64_t tx_gso_packets_noseg, tx_gso_bytes_noseg;
    uint64_t rx_packets_allowance_exceeded, rx_bytes_allowance_exceeded;
    uint64_t tx_packets_allowance_exceeded, tx_bytes_allowance_exceeded;
} hs_common_virtio_net_queue_state_t;

typedef struct hs_common_virtio_net_rss_config
{
    uint32_t hash_types;
    uint16_t indirection_mask;
    uint16_t unclassified;
    uint16_t table_len;
    uint16_t table[HS_COMMON_VIRTIO_NET_RSS_MAX_TABLE_LEN];
    uint16_t max_tx_vq;
    uint8_t key_len;
    uint8_t key[HS_COMMON_VIRTIO_NET_RSS_MAX_KEY_SIZE];
} hs_common_virtio_net_rss_config_t;

typedef struct hs_common_virtio_net_rss_context
{
    uint32_t used : 1;
    uint32_t reserved_bits : 31;
    uint16_t id;
    hs_common_virtio_net_rss_config_t cfg;
} hs_common_virtio_net_rss_context_t;

struct hs_common_virtio_net_t
{
    hs_common_virtio_device_t base;
    hs_common_virtio_mmio_t mmio;
    hs_common_virtio_device_ops_t ops;
    const hs_common_virtio_net_backend_t *backend;
    hs_common_virtio_net_backend_t backend_copy;
    hs_common_virtio_net_params_t params;

    uint8_t mac[6];
    uint8_t initial_mac[6];
    uint8_t mac_shadow[6];
    uint32_t mac_shadow_mask;
    uint16_t mtu;
    uint32_t speed;
    uint8_t duplex;
    uint8_t initial_duplex;
    uint32_t initial_speed;
    uint32_t initial_link_up : 1;
    uint32_t link_up : 1;
    uint32_t announce : 1;
    uint32_t standby : 1;
    uint32_t reserved_bits0 : 28;

    uint32_t rx_mode_promisc : 1;
    uint32_t rx_mode_allmulti : 1;
    uint32_t rx_mode_alluni : 1;
    uint32_t rx_mode_nomulti : 1;
    uint32_t rx_mode_nouni : 1;
    uint32_t rx_mode_nobcast : 1;
    uint32_t u_overflow : 1;
    uint32_t m_overflow : 1;
    uint32_t reserved_net_flags : 24;
    uint8_t unicast_table[HS_COMMON_VIRTIO_NET_MAX_MAC_TABLE][6];
    uint8_t multicast_table[HS_COMMON_VIRTIO_NET_MAX_MAC_TABLE][6];
    uint32_t unicast_count, multicast_count;
    uint32_t vlan_bitmap[128];

    uint32_t mq_mode;
    uint32_t active_tx_pairs, active_rx_pairs;
    uint32_t enabled_tx_mask, enabled_rx_mask;
    hs_common_virtio_net_rss_config_t rss_cfg;
    uint32_t hash_types;
    uint8_t hash_key_len;
    uint8_t hash_key[HS_COMMON_VIRTIO_NET_RSS_MAX_KEY_SIZE];
    uint32_t tunnel_types;
    uint64_t guest_offloads;
    hs_common_virtio_net_rss_context_t rss_contexts[HS_COMMON_VIRTIO_NET_MAX_RSS_CONTEXTS];

    uint32_t tx_def_packets, tx_def_usecs;
    uint32_t rx_def_packets, rx_def_usecs;

    uint32_t pending_link_valid : 1;
    uint32_t pending_link_up : 1;
    uint32_t pending_announce_valid : 1;
    uint32_t pending_mac_valid : 1;
    uint32_t pending_speed_valid : 1;
    uint32_t reserved_pending_flags : 27;
    uint8_t pending_mac[6];
    uint32_t pending_speed;
    uint8_t pending_duplex;

    hs_common_virtio_net_queue_state_t qstate[HS_COMMON_VIRTIO_NET_MAX_QUEUES];
    uint64_t cvq_command_num, cvq_ok_num;
    uint64_t next_token;
    uint32_t next_generation;
    uint32_t last_rx_rr;
    uint32_t suspend_failed : 1;
    uint32_t drain_for_suspend : 1;
    uint32_t rx_poll_wanted : 1;
    uint32_t reserved_runtime_flags : 29;
};

typedef struct hs_common_virtio_net_runtime
{
    hs_common_virtio_guest_mem_t mem;
    hs_common_virtio_lock_t lock;
    hs_common_virtio_irq_callback_t irq;
    void *irq_usr;
    uint32_t transport_version;
} hs_common_virtio_net_runtime_t;


/** \brief 初始化virtio-net发送元数据为全零
 *
 * \param meta 元数据指针，可为NULL；为NULL时不做任何操作
 */
void hs_common_virtio_net_tx_meta_init(hs_common_virtio_net_tx_meta_t *meta);
/** \brief 设置发送元数据的包头标志与GSO参数
 *
 * \param meta 元数据指针，可为NULL；为NULL时不做任何操作
 * \param flags 包头标志位（HS_COMMON_VIRTIO_NET_HDR_F_*）
 * \param gso_type GSO类型（HS_COMMON_VIRTIO_NET_HDR_GSO_*）
 * \param hdr_len 协议头长度（字节）
 * \param gso_size GSO分段大小（字节）
 */
void hs_common_virtio_net_tx_meta_set_flags_gso(hs_common_virtio_net_tx_meta_t *meta,
        uint8_t flags, uint8_t gso_type, uint16_t hdr_len, uint16_t gso_size);
/** \brief 读取发送元数据的包头标志与GSO参数
 *
 * \param meta 输入元数据指针，可为NULL；为NULL时读取结果为0
 * \param flags 输出包头标志指针，可为NULL
 * \param gso_type 输出GSO类型指针，可为NULL
 * \param hdr_len 输出协议头长度（字节）指针，可为NULL
 * \param gso_size 输出GSO分段大小（字节）指针，可为NULL
 */
void hs_common_virtio_net_tx_meta_get_flags_gso(const hs_common_virtio_net_tx_meta_t *meta,
        uint8_t *flags, uint8_t *gso_type, uint16_t *hdr_len, uint16_t *gso_size);
/** \brief 设置发送元数据的校验和参数
 *
 * \param meta 元数据指针，可为NULL；为NULL时不做任何操作
 * \param csum_start 校验和起始偏移（字节）
 * \param csum_offset 校验和字段相对偏移（字节）
 */
void hs_common_virtio_net_tx_meta_set_csum(hs_common_virtio_net_tx_meta_t *meta,
        uint16_t csum_start, uint16_t csum_offset);
/** \brief 读取发送元数据的校验和参数
 *
 * \param meta 输入元数据指针，可为NULL；为NULL时读取结果为0
 * \param csum_start 输出校验和起始偏移（字节）指针，可为NULL
 * \param csum_offset 输出校验和字段相对偏移（字节）指针，可为NULL
 */
void hs_common_virtio_net_tx_meta_get_csum(const hs_common_virtio_net_tx_meta_t *meta,
        uint16_t *csum_start, uint16_t *csum_offset);
/** \brief 设置发送元数据的隧道偏移参数
 *
 * \param meta 元数据指针，可为NULL；为NULL时不做任何操作
 * \param outer_th_offset 外层传输头偏移（字节）
 * \param inner_nh_offset 内层网络头偏移（字节）
 * \param outer_nh_offset 外层网络头偏移（字节）
 */
void hs_common_virtio_net_tx_meta_set_tunnel(hs_common_virtio_net_tx_meta_t *meta,
        uint16_t outer_th_offset, uint16_t inner_nh_offset, uint16_t outer_nh_offset);
/** \brief 读取发送元数据的隧道偏移参数
 *
 * \param meta 输入元数据指针，可为NULL；为NULL时读取结果为0
 * \param outer_th_offset 输出外层传输头偏移（字节）指针，可为NULL
 * \param inner_nh_offset 输出内层网络头偏移（字节）指针，可为NULL
 * \param outer_nh_offset 输出外层网络头偏移（字节）指针，可为NULL
 */
void hs_common_virtio_net_tx_meta_get_tunnel(const hs_common_virtio_net_tx_meta_t *meta,
        uint16_t *outer_th_offset, uint16_t *inner_nh_offset, uint16_t *outer_nh_offset);
/** \brief 设置发送元数据的负载长度
 *
 * \param meta 元数据指针，可为NULL；为NULL时不做任何操作
 * \param payload_len 负载长度（字节）
 */
void hs_common_virtio_net_tx_meta_set_payload_len(hs_common_virtio_net_tx_meta_t *meta,
        uint32_t payload_len);
/** \brief 读取发送元数据的负载长度
 *
 * \param meta 输入元数据指针，可为NULL
 * \return 负载长度（字节）；meta为NULL时返回0
 */
uint32_t hs_common_virtio_net_tx_meta_get_payload_len(
        const hs_common_virtio_net_tx_meta_t *meta);

/** \brief 初始化virtio-net发送包为全零
 *
 * \param pkt 发送包指针，可为NULL；为NULL时不做任何操作
 */
void hs_common_virtio_net_tx_packet_init(hs_common_virtio_net_tx_packet_t *pkt);
/** \brief 设置发送包所属队列与槽编号
 *
 * \param pkt 发送包指针，可为NULL；为NULL时不做任何操作
 * \param queue_index 发送virtqueue索引
 * \param slot 发送槽编号
 */
void hs_common_virtio_net_tx_packet_set_queue(hs_common_virtio_net_tx_packet_t *pkt,
        uint16_t queue_index, uint32_t slot);
/** \brief 读取发送包所属队列与槽编号
 *
 * \param pkt 输入发送包指针，可为NULL；为NULL时读取结果为0
 * \param queue_index 输出发送virtqueue索引指针，可为NULL
 * \param slot 输出发送槽编号指针，可为NULL
 */
void hs_common_virtio_net_tx_packet_get_queue(const hs_common_virtio_net_tx_packet_t *pkt,
        uint16_t *queue_index, uint32_t *slot);
/** \brief 设置发送包元数据
 *
 * \param pkt 发送包指针，可为NULL；为NULL时不做任何操作
 * \param meta 发送元数据指针，可为NULL；为NULL时将包内元数据重置为全零
 */
void hs_common_virtio_net_tx_packet_set_meta(hs_common_virtio_net_tx_packet_t *pkt,
        const hs_common_virtio_net_tx_meta_t *meta);
/** \brief 读取发送包元数据
 *
 * \param pkt 输入发送包指针，可为NULL；为NULL时输出全零元数据
 * \param meta 输出元数据指针，可为NULL
 */
void hs_common_virtio_net_tx_packet_get_meta(const hs_common_virtio_net_tx_packet_t *pkt,
        hs_common_virtio_net_tx_meta_t *meta);
/** \brief 设置发送包负载读取回调及上下文
 *
 * \param pkt 发送包指针，可为NULL；为NULL时不做任何操作
 * \param read 包读取回调，可为NULL以禁用读取
 * \param read_ctx 读取回调上下文（发送槽指针），可为NULL
 */
void hs_common_virtio_net_tx_packet_set_reader(hs_common_virtio_net_tx_packet_t *pkt,
        hs_common_virtio_net_tx_read_fn read, hs_common_virtio_net_tx_slot_t *read_ctx);
/** \brief 读取发送包负载读取回调及上下文
 *
 * \param pkt 输入发送包指针，可为NULL；为NULL时读取结果为NULL
 * \param read 输出读取回调指针，可为NULL
 * \param read_ctx 输出读取上下文指针，可为NULL
 */
void hs_common_virtio_net_tx_packet_get_reader(const hs_common_virtio_net_tx_packet_t *pkt,
        hs_common_virtio_net_tx_read_fn *read, hs_common_virtio_net_tx_slot_t **read_ctx);

/** \brief 初始化virtio-net发送完成项为全零
 *
 * \param completion 完成项指针，可为NULL；为NULL时不做任何操作
 */
void hs_common_virtio_net_tx_completion_init(
        hs_common_virtio_net_tx_completion_t *completion);
/** \brief 设置发送完成项的事务令牌与上下文
 *
 * \param completion 完成项指针，可为NULL；为NULL时不做任何操作
 * \param token 发送事务令牌，按值匹配异步完成项
 * \param ctx 后端私有上下文指针，随完成项原样回传，可为NULL
 */
void hs_common_virtio_net_tx_completion_set_token(
        hs_common_virtio_net_tx_completion_t *completion, uint64_t token, void *ctx);
/** \brief 读取发送完成项的事务令牌与上下文
 *
 * \param completion 输入完成项指针，可为NULL；为NULL时读取结果为0/NULL
 * \param token 输出事务令牌指针，可为NULL
 * \param ctx 输出上下文指针指针，可为NULL
 */
void hs_common_virtio_net_tx_completion_get_token(
        const hs_common_virtio_net_tx_completion_t *completion, uint64_t *token, void **ctx);
/** \brief 设置发送完成状态与统计结果（同时清零保留填充）
 *
 * \param completion 完成项指针，可为NULL；为NULL时不做任何操作
 * \param status 完成状态码
 * \param tx_bytes 已发送字节数
 * \param segments GSO分段数
 * \param segments_bytes GSO分段总字节数
 */
void hs_common_virtio_net_tx_completion_set_result(
        hs_common_virtio_net_tx_completion_t *completion, uint8_t status,
        uint32_t tx_bytes, uint32_t segments, uint64_t segments_bytes);
/** \brief 读取发送完成状态与统计结果
 *
 * \param completion 输入完成项指针，可为NULL；为NULL时读取结果为0
 * \param status 输出完成状态码指针，可为NULL
 * \param tx_bytes 输出已发送字节数指针，可为NULL
 * \param segments 输出GSO分段数指针，可为NULL
 * \param segments_bytes 输出GSO分段总字节数指针，可为NULL
 */
void hs_common_virtio_net_tx_completion_get_result(
        const hs_common_virtio_net_tx_completion_t *completion, uint8_t *status,
        uint32_t *tx_bytes, uint32_t *segments, uint64_t *segments_bytes);

/** \brief 初始化virtio-net接收包为全零
 *
 * \param pkt 接收包指针，可为NULL；为NULL时不做任何操作
 */
void hs_common_virtio_net_rx_packet_init(hs_common_virtio_net_rx_packet_t *pkt);
/** \brief 设置接收包的队列提示
 *
 * \param pkt 接收包指针，可为NULL；为NULL时不做任何操作
 * \param queue_hint 接收队列提示（从0开始的队列编号）
 */
void hs_common_virtio_net_rx_packet_set_queue_hint(
        hs_common_virtio_net_rx_packet_t *pkt, uint16_t queue_hint);
/** \brief 读取接收包的队列提示
 *
 * \param pkt 输入接收包指针，可为NULL
 * \return 接收队列提示；pkt为NULL时返回0
 */
uint16_t hs_common_virtio_net_rx_packet_get_queue_hint(
        const hs_common_virtio_net_rx_packet_t *pkt);
/** \brief 设置接收包的包头标志与GSO信息
 *
 * \param pkt 接收包指针，可为NULL；为NULL时不做任何操作
 * \param flags 包头标志位（HS_COMMON_VIRTIO_NET_HDR_F_*）
 * \param gso_type GSO类型（HS_COMMON_VIRTIO_NET_HDR_GSO_*）
 * \param hdr_len 协议头长度（字节）
 * \param gso_size GSO分段大小（字节）
 * \param gso_ecn 是否启用ECN（true表示启用）
 */
void hs_common_virtio_net_rx_packet_set_flags_gso(hs_common_virtio_net_rx_packet_t *pkt,
        uint8_t flags, uint8_t gso_type, uint16_t hdr_len, uint16_t gso_size,
        bool gso_ecn);
/** \brief 读取接收包的包头标志与GSO信息
 *
 * \param pkt 输入接收包指针，可为NULL；为NULL时读取结果为0/false
 * \param flags 输出包头标志指针，可为NULL
 * \param gso_type 输出GSO类型指针，可为NULL
 * \param hdr_len 输出协议头长度（字节）指针，可为NULL
 * \param gso_size 输出GSO分段大小（字节）指针，可为NULL
 * \param gso_ecn 输出是否启用ECN指针，可为NULL
 */
void hs_common_virtio_net_rx_packet_get_flags_gso(const hs_common_virtio_net_rx_packet_t *pkt,
        uint8_t *flags, uint8_t *gso_type, uint16_t *hdr_len, uint16_t *gso_size,
        bool *gso_ecn);
/** \brief 设置接收包的校验和结果
 *
 * \param pkt 接收包指针，可为NULL；为NULL时不做任何操作
 * \param csum_start 校验和起始偏移（字节）
 * \param csum_offset 校验和字段相对偏移（字节）
 * \param csum_bad 校验和错误标志（true表示校验失败）
 */
void hs_common_virtio_net_rx_packet_set_csum(hs_common_virtio_net_rx_packet_t *pkt,
        uint16_t csum_start, uint16_t csum_offset, bool csum_bad);
/** \brief 读取接收包的校验和结果
 *
 * \param pkt 输入接收包指针，可为NULL；为NULL时读取结果为0/false
 * \param csum_start 输出校验和起始偏移（字节）指针，可为NULL
 * \param csum_offset 输出校验和字段相对偏移（字节）指针，可为NULL
 * \param csum_bad 输出校验和错误标志指针，可为NULL
 */
void hs_common_virtio_net_rx_packet_get_csum(const hs_common_virtio_net_rx_packet_t *pkt,
        uint16_t *csum_start, uint16_t *csum_offset, bool *csum_bad);
/** \brief 设置接收包的隧道偏移参数
 *
 * \param pkt 接收包指针，可为NULL；为NULL时不做任何操作
 * \param outer_th_offset 外层传输头偏移（字节）
 * \param inner_nh_offset 内层网络头偏移（字节）
 * \param outer_nh_offset 外层网络头偏移（字节）
 */
void hs_common_virtio_net_rx_packet_set_tunnel(hs_common_virtio_net_rx_packet_t *pkt,
        uint16_t outer_th_offset, uint16_t inner_nh_offset, uint16_t outer_nh_offset);
/** \brief 读取接收包的隧道偏移参数
 *
 * \param pkt 输入接收包指针，可为NULL；为NULL时读取结果为0
 * \param outer_th_offset 输出外层传输头偏移（字节）指针，可为NULL
 * \param inner_nh_offset 输出内层网络头偏移（字节）指针，可为NULL
 * \param outer_nh_offset 输出外层网络头偏移（字节）指针，可为NULL
 */
void hs_common_virtio_net_rx_packet_get_tunnel(const hs_common_virtio_net_rx_packet_t *pkt,
        uint16_t *outer_th_offset, uint16_t *inner_nh_offset, uint16_t *outer_nh_offset);
/** \brief 设置接收包的哈希值及报告类型
 *
 * \param pkt 接收包指针，可为NULL；为NULL时不做任何操作
 * \param hash_value 哈希值
 * \param hash_report 哈希报告类型
 */
void hs_common_virtio_net_rx_packet_set_hash(hs_common_virtio_net_rx_packet_t *pkt,
        uint32_t hash_value, uint16_t hash_report);
/** \brief 读取接收包的哈希值及报告类型
 *
 * \param pkt 输入接收包指针，可为NULL；为NULL时读取结果为0
 * \param hash_value 输出哈希值指针，可为NULL
 * \param hash_report 输出哈希报告类型指针，可为NULL
 */
void hs_common_virtio_net_rx_packet_get_hash(const hs_common_virtio_net_rx_packet_t *pkt,
        uint32_t *hash_value, uint16_t *hash_report);
/** \brief 设置接收包的RSC信息
 *
 * \param pkt 接收包指针，可为NULL；为NULL时不做任何操作
 * \param rsc_segments RSC合并段数
 * \param rsc_dup_acks 重复ACK数量
 * \param rsc_valid RSC信息是否有效
 */
void hs_common_virtio_net_rx_packet_set_rsc(hs_common_virtio_net_rx_packet_t *pkt,
        uint16_t rsc_segments, uint16_t rsc_dup_acks, bool rsc_valid);
/** \brief 读取接收包的RSC信息
 *
 * \param pkt 输入接收包指针，可为NULL；为NULL时读取结果为0/false
 * \param rsc_segments 输出RSC合并段数指针，可为NULL
 * \param rsc_dup_acks 输出重复ACK数量指针，可为NULL
 * \param rsc_valid 输出RSC信息有效标志指针，可为NULL
 */
void hs_common_virtio_net_rx_packet_get_rsc(const hs_common_virtio_net_rx_packet_t *pkt,
        uint16_t *rsc_segments, uint16_t *rsc_dup_acks, bool *rsc_valid);
/** \brief 设置接收包的负载数据（借用指针）
 *
 * \param pkt 接收包指针，可为NULL；为NULL时不做任何操作
 * \param payload 负载数据指针（借用，调用方需保证释放前有效），可为NULL
 * \param payload_len 负载长度（字节）；为0时清空负载
 */
void hs_common_virtio_net_rx_packet_set_payload(hs_common_virtio_net_rx_packet_t *pkt,
        const uint8_t *payload, uint32_t payload_len);
/** \brief 读取接收包的负载数据（借用指针）
 *
 * \param pkt 输入接收包指针，可为NULL；为NULL时读取结果为NULL/0
 * \param payload 输出负载数据指针指针，可为NULL
 * \param payload_len 输出负载长度（字节）指针，可为NULL
 */
void hs_common_virtio_net_rx_packet_get_payload(const hs_common_virtio_net_rx_packet_t *pkt,
        const uint8_t **payload, uint32_t *payload_len);

/** \brief 初始化virtio-net后端参数为默认值（MAC 02:00:00:00:00:01、MTU 1500、单队列对等）
 *
 * \param params 参数指针，可为NULL；为NULL时不做任何操作
 */
void hs_common_virtio_net_params_init(hs_common_virtio_net_params_t *params);
/** \brief 设置virtio-net参数中的MAC地址
 *
 * \param params 参数指针，可为NULL；为NULL时不做任何操作
 * \param mac 6字节MAC地址数组，为NULL时清零MAC
 */
void hs_common_virtio_net_params_set_mac(hs_common_virtio_net_params_t *params,
        const uint8_t mac[6]);
/** \brief 读取virtio-net参数中的MAC地址
 *
 * \param params 输入参数指针，可为NULL；为NULL时输出全零MAC
 * \param mac 输出6字节MAC地址缓冲区，可为NULL
 */
void hs_common_virtio_net_params_get_mac(const hs_common_virtio_net_params_t *params,
        uint8_t mac[6]);
/** \brief 设置virtio-net参数中的链路与队列属性
 *
 * \param params 参数指针，可为NULL；为NULL时不做任何操作
 * \param max_virtqueue_pairs 最大virtqueue对数
 * \param mtu 最大传输单元（字节）
 * \param speed 链路速率（Mbps）
 * \param duplex 双工模式（0半双工、1全双工）
 * \param link_up 链路是否UP
 * \param standby 是否处于待机状态
 */
void hs_common_virtio_net_params_set_link(hs_common_virtio_net_params_t *params,
        uint16_t max_virtqueue_pairs, uint16_t mtu, uint32_t speed, uint8_t duplex,
        bool link_up, bool standby);
/** \brief 读取virtio-net参数中的链路与队列属性
 *
 * \param params 输入参数指针，可为NULL；为NULL时输出0/false
 * \param max_virtqueue_pairs 输出最大virtqueue对数指针，可为NULL
 * \param mtu 输出最大传输单元（字节）指针，可为NULL
 * \param speed 输出链路速率（Mbps）指针，可为NULL
 * \param duplex 输出双工模式指针，可为NULL
 * \param link_up 输出链路是否UP指针，可为NULL
 * \param standby 输出是否待机指针，可为NULL
 */
void hs_common_virtio_net_params_get_link(const hs_common_virtio_net_params_t *params,
        uint16_t *max_virtqueue_pairs, uint16_t *mtu, uint32_t *speed, uint8_t *duplex,
        bool *link_up, bool *standby);
/** \brief 设置virtio-net参数中的RSS能力属性
 *
 * \param params 参数指针，可为NULL；为NULL时不做任何操作
 * \param rss_max_key_size RSS密钥最大长度（字节）
 * \param rss_max_indirection_table_length RSS间接表最大项数
 * \param supported_hash_types 支持的哈希类型位图
 * \param supported_tunnel_types 支持的隧道哈希类型位图
 * \param max_rss_contexts 最大RSS上下文数量
 */
void hs_common_virtio_net_params_set_rss(hs_common_virtio_net_params_t *params,
        uint8_t rss_max_key_size, uint16_t rss_max_indirection_table_length,
        uint32_t supported_hash_types, uint32_t supported_tunnel_types,
        uint16_t max_rss_contexts);
/** \brief 读取virtio-net参数中的RSS能力属性
 *
 * \param params 输入参数指针，可为NULL；为NULL时输出0
 * \param rss_max_key_size 输出RSS密钥最大长度（字节）指针，可为NULL
 * \param rss_max_indirection_table_length 输出RSS间接表最大项数指针，可为NULL
 * \param supported_hash_types 输出支持的哈希类型位图指针，可为NULL
 * \param supported_tunnel_types 输出支持的隧道哈希类型位图指针，可为NULL
 * \param max_rss_contexts 输出最大RSS上下文数量指针，可为NULL
 */
void hs_common_virtio_net_params_get_rss(const hs_common_virtio_net_params_t *params,
        uint8_t *rss_max_key_size, uint16_t *rss_max_indirection_table_length,
        uint32_t *supported_hash_types, uint32_t *supported_tunnel_types,
        uint16_t *max_rss_contexts);
/** \brief 设置virtio-net参数中请求的特性位图
 *
 * \param params 参数指针，可为NULL；为NULL时不做任何操作
 * \param requested_features 请求特性位图指针，可为NULL（视为全零）
 */
void hs_common_virtio_net_params_set_features(hs_common_virtio_net_params_t *params,
        const hs_common_virtio_features_t *requested_features);
/** \brief 读取virtio-net参数中请求的特性位图
 *
 * \param params 输入参数指针，可为NULL；为NULL时输出全零位图
 * \param requested_features 输出特性位图指针，可为NULL
 */
void hs_common_virtio_net_params_get_features(const hs_common_virtio_net_params_t *params,
        hs_common_virtio_features_t *requested_features);

/** \brief 初始化virtio-net RSS配置为全零
 *
 * \param cfg RSS配置指针，可为NULL；为NULL时不做任何操作
 */
void hs_common_virtio_net_rss_config_init(hs_common_virtio_net_rss_config_t *cfg);
/** \brief 设置RSS配置中的哈希与队列映射参数
 *
 * \param cfg RSS配置指针，可为NULL；为NULL时不做任何操作
 * \param hash_types 哈希类型位图
 * \param indirection_mask 间接表长度掩码（表项数减1）
 * \param unclassified 未分类包接收队列ID
 */
void hs_common_virtio_net_rss_config_set_hash(hs_common_virtio_net_rss_config_t *cfg,
        uint32_t hash_types, uint16_t indirection_mask, uint16_t unclassified);
/** \brief 读取RSS配置中的哈希与队列映射参数
 *
 * \param cfg 输入RSS配置指针，可为NULL；为NULL时读取结果为0
 * \param hash_types 输出哈希类型位图指针，可为NULL
 * \param indirection_mask 输出间接表长度掩码指针，可为NULL
 * \param unclassified 输出未分类包接收队列ID指针，可为NULL
 */
void hs_common_virtio_net_rss_config_get_hash(const hs_common_virtio_net_rss_config_t *cfg,
        uint32_t *hash_types, uint16_t *indirection_mask, uint16_t *unclassified);
/** \brief 设置RSS配置中的间接表
 *
 * \param cfg RSS配置指针，可为NULL；为NULL时不做任何操作
 * \param table RSS队列表项数组指针，可为NULL或table_len为0时清空表
 * \param table_len 表项数量，最大HS_COMMON_VIRTIO_NET_RSS_MAX_TABLE_LEN，超出截断
 */
void hs_common_virtio_net_rss_config_set_table(hs_common_virtio_net_rss_config_t *cfg,
        const uint16_t *table, uint16_t table_len);
/** \brief 读取RSS配置中的间接表
 *
 * \param cfg 输入RSS配置指针，可为NULL；为NULL时输出全零表
 * \param table 输出表项缓冲区（长度HS_COMMON_VIRTIO_NET_RSS_MAX_TABLE_LEN），可为NULL
 * \param table_len 输出表项数量指针，可为NULL
 */
void hs_common_virtio_net_rss_config_get_table(const hs_common_virtio_net_rss_config_t *cfg,
        uint16_t table[HS_COMMON_VIRTIO_NET_RSS_MAX_TABLE_LEN], uint16_t *table_len);
/** \brief 设置RSS配置中的哈希密钥
 *
 * \param cfg RSS配置指针，可为NULL；为NULL时不做任何操作
 * \param key RSS哈希密钥字节数组指针，可为NULL或key_len为0时清空密钥
 * \param key_len 密钥长度（字节），最大HS_COMMON_VIRTIO_NET_RSS_MAX_KEY_SIZE，超出截断
 */
void hs_common_virtio_net_rss_config_set_key(hs_common_virtio_net_rss_config_t *cfg,
        const uint8_t *key, uint8_t key_len);
/** \brief 读取RSS配置中的哈希密钥
 *
 * \param cfg 输入RSS配置指针，可为NULL；为NULL时输出全零密钥
 * \param key 输出密钥缓冲区（长度HS_COMMON_VIRTIO_NET_RSS_MAX_KEY_SIZE），可为NULL
 * \param key_len 输出密钥长度（字节）指针，可为NULL
 */
void hs_common_virtio_net_rss_config_get_key(const hs_common_virtio_net_rss_config_t *cfg,
        uint8_t key[HS_COMMON_VIRTIO_NET_RSS_MAX_KEY_SIZE], uint8_t *key_len);
/** \brief 设置RSS配置中的最大发送virtqueue数量
 *
 * \param cfg RSS配置指针，可为NULL；为NULL时不做任何操作
 * \param max_tx_vq 最大发送virtqueue数量（max_tx_vq）
 */
void hs_common_virtio_net_rss_config_set_max_tx_vq(hs_common_virtio_net_rss_config_t *cfg,
        uint16_t max_tx_vq);
/** \brief 读取RSS配置中的最大发送virtqueue数量
 *
 * \param cfg 输入RSS配置指针，可为NULL
 * \return 最大发送virtqueue数量；cfg为NULL时返回0
 */
uint16_t hs_common_virtio_net_rss_config_get_max_tx_vq(
        const hs_common_virtio_net_rss_config_t *cfg);

/** \brief 初始化virtio-net RSS上下文为全零
 *
 * \param ctx RSS上下文指针，可为NULL；为NULL时不做任何操作
 */
void hs_common_virtio_net_rss_context_init(hs_common_virtio_net_rss_context_t *ctx);
/** \brief 设置RSS上下文是否已使用
 *
 * \param ctx RSS上下文指针，可为NULL；为NULL时不做任何操作
 * \param used 是否已使用标志
 */
void hs_common_virtio_net_rss_context_set_used(hs_common_virtio_net_rss_context_t *ctx,
        bool used);
/** \brief 读取RSS上下文是否已使用
 *
 * \param ctx 输入RSS上下文指针，可为NULL
 * \return 是否已使用；ctx为NULL时返回false
 */
bool hs_common_virtio_net_rss_context_get_used(const hs_common_virtio_net_rss_context_t *ctx);
/** \brief 设置RSS上下文ID
 *
 * \param ctx RSS上下文指针，可为NULL；为NULL时不做任何操作
 * \param id RSS上下文ID
 */
void hs_common_virtio_net_rss_context_set_id(hs_common_virtio_net_rss_context_t *ctx,
        uint16_t id);
/** \brief 读取RSS上下文ID
 *
 * \param ctx 输入RSS上下文指针，可为NULL
 * \return RSS上下文ID；ctx为NULL时返回0
 */
uint16_t hs_common_virtio_net_rss_context_get_id(
        const hs_common_virtio_net_rss_context_t *ctx);
/** \brief 设置RSS上下文配置
 *
 * \param ctx RSS上下文指针，可为NULL；为NULL时不做任何操作
 * \param cfg RSS配置指针，可为NULL（重置为空配置）
 */
void hs_common_virtio_net_rss_context_set_config(hs_common_virtio_net_rss_context_t *ctx,
        const hs_common_virtio_net_rss_config_t *cfg);
/** \brief 读取RSS上下文配置
 *
 * \param ctx 输入RSS上下文指针，可为NULL；为NULL时输出空配置
 * \param cfg 输出RSS配置指针，可为NULL
 */
void hs_common_virtio_net_rss_context_get_config(const hs_common_virtio_net_rss_context_t *ctx,
        hs_common_virtio_net_rss_config_t *cfg);

/** \brief 初始化virtio-net后端结构为默认值（清零、默认参数、回调为NULL）
 *
 * \param backend 后端指针，可为NULL；为NULL时不做任何操作
 */
void hs_common_virtio_net_backend_init(hs_common_virtio_net_backend_t *backend);
/** \brief 设置virtio-net后端用户私有指针
 *
 * \param backend 后端指针，可为NULL；为NULL时不做任何操作
 * \param usr 用户私有指针，可为NULL
 */
void hs_common_virtio_net_backend_set_usr(hs_common_virtio_net_backend_t *backend, void *usr);
/** \brief 读取virtio-net后端用户私有指针
 *
 * \param backend 后端指针，可为NULL
 * \return 用户私有指针；backend为NULL时返回NULL
 */
void *hs_common_virtio_net_backend_get_usr(const hs_common_virtio_net_backend_t *backend);
/** \brief 设置virtio-net后端能力位图
 *
 * \param backend 后端指针，可为NULL；为NULL时不做任何操作
 * \param caps0 能力位图第0个64位字
 * \param caps1 能力位图第1个64位字
 */
void hs_common_virtio_net_backend_set_caps(hs_common_virtio_net_backend_t *backend,
        uint64_t caps0, uint64_t caps1);
/** \brief 读取virtio-net后端能力位图
 *
 * \param backend 后端指针，可为NULL；为NULL时读取结果为0
 * \param caps0 输出能力位图第0个64位字指针，可为NULL
 * \param caps1 输出能力位图第1个64位字指针，可为NULL
 */
void hs_common_virtio_net_backend_get_caps(const hs_common_virtio_net_backend_t *backend,
        uint64_t *caps0, uint64_t *caps1);
/** \brief 设置virtio-net后端参数
 *
 * \param backend 后端指针，可为NULL；为NULL时不做任何操作
 * \param params 参数指针，可为NULL（重置为默认参数）
 */
void hs_common_virtio_net_backend_set_params(hs_common_virtio_net_backend_t *backend,
        const hs_common_virtio_net_params_t *params);
/** \brief 读取virtio-net后端参数
 *
 * \param backend 后端指针，可为NULL；为NULL时输出默认参数
 * \param params 输出参数指针，可为NULL
 */
void hs_common_virtio_net_backend_get_params(const hs_common_virtio_net_backend_t *backend,
        hs_common_virtio_net_params_t *params);
/** \brief 设置virtio-net后端发送回调组
 *
 * \param backend 后端指针，可为NULL；为NULL时不做任何操作
 * \param tx 发送回调指针，可为NULL；返回TX_DONE/PENDING/DROPPED/BLOCKED，PENDING时以token和ctx按值匹配完成项
 * \param tx_poll 完成轮询回调指针，可为NULL；取出一个匹配的完成项并填充out
 * \param tx_cancel 取消回调指针，可为NULL；在reset/queue_reset时按token和ctx取消未完成事务
 */
void hs_common_virtio_net_backend_set_tx_callbacks(hs_common_virtio_net_backend_t *backend,
        hs_common_virtio_net_tx_result_t (*tx)(hs_common_virtio_net_t *dev,
                const hs_common_virtio_net_tx_packet_t *pkt, uint64_t token, void *ctx),
        bool (*tx_poll)(hs_common_virtio_net_t *dev,
                hs_common_virtio_net_tx_completion_t *out),
        void (*tx_cancel)(hs_common_virtio_net_t *dev, uint64_t token, void *ctx));
/** \brief 读取virtio-net后端发送回调组
 *
 * \param backend 后端指针，可为NULL；为NULL时输出全NULL
 * \param tx 输出发送回调指针的指针，可为NULL
 * \param tx_poll 输出完成轮询回调指针的指针，可为NULL
 * \param tx_cancel 输出取消回调指针的指针，可为NULL
 */
void hs_common_virtio_net_backend_get_tx_callbacks(
        const hs_common_virtio_net_backend_t *backend,
        hs_common_virtio_net_tx_result_t (**tx)(hs_common_virtio_net_t *dev,
                const hs_common_virtio_net_tx_packet_t *pkt, uint64_t token, void *ctx),
        bool (**tx_poll)(hs_common_virtio_net_t *dev,
                hs_common_virtio_net_tx_completion_t *out),
        void (**tx_cancel)(hs_common_virtio_net_t *dev, uint64_t token, void *ctx));
/** \brief 设置virtio-net后端接收回调组
 *
 * \param backend 后端指针，可为NULL；为NULL时不做任何操作
 * \param rx_poll 接收轮询回调指针，可为NULL；返回1有包/0无包/负数错误，成功取得包后需调用rx_release
 * \param rx_release 接收包释放回调指针，可为NULL；释放rx_poll返回的包
 */
void hs_common_virtio_net_backend_set_rx_callbacks(hs_common_virtio_net_backend_t *backend,
        int (*rx_poll)(hs_common_virtio_net_t *dev, hs_common_virtio_net_rx_packet_t *pkt),
        void (*rx_release)(hs_common_virtio_net_t *dev,
                const hs_common_virtio_net_rx_packet_t *pkt));
/** \brief 读取virtio-net后端接收回调组
 *
 * \param backend 后端指针，可为NULL；为NULL时输出全NULL
 * \param rx_poll 输出接收轮询回调指针的指针，可为NULL
 * \param rx_release 输出接收包释放回调指针的指针，可为NULL
 */
void hs_common_virtio_net_backend_get_rx_callbacks(
        const hs_common_virtio_net_backend_t *backend,
        int (**rx_poll)(hs_common_virtio_net_t *dev,
                hs_common_virtio_net_rx_packet_t *pkt),
        void (**rx_release)(hs_common_virtio_net_t *dev,
                const hs_common_virtio_net_rx_packet_t *pkt));
/** \brief 设置virtio-net后端控制事件回调组
 *
 * \param backend 后端指针，可为NULL；为NULL时不做任何操作
 * \param guest_offloads_changed 客户机offloads变化回调，可为NULL；offloads为新offloads位图
 * \param mq_changed 多队列对数变化回调，可为NULL；参数为启用的发送/接收对数
 * \param rss_changed RSS配置变化回调，可为NULL；参数为indirection表、长度及未分类队列
 * \param hash_changed 哈希配置变化回调，可为NULL；参数为哈希类型、密钥、密钥长度及隧道类型
 * \param mac_changed MAC地址变化回调，可为NULL；参数为新的6字节MAC地址
 */
void hs_common_virtio_net_backend_set_control_callbacks(
        hs_common_virtio_net_backend_t *backend,
        void (*guest_offloads_changed)(hs_common_virtio_net_t *dev, uint64_t offloads),
        void (*mq_changed)(hs_common_virtio_net_t *dev, uint16_t enabled_tx_pairs,
                uint16_t enabled_rx_pairs),
        void (*rss_changed)(hs_common_virtio_net_t *dev, const uint16_t *table,
                uint16_t table_len, uint16_t unclassified),
        void (*hash_changed)(hs_common_virtio_net_t *dev, uint32_t hash_types,
                const uint8_t *key, uint32_t key_len, uint32_t tunnel_types),
        void (*mac_changed)(hs_common_virtio_net_t *dev, const uint8_t mac[6]));
/** \brief 读取virtio-net后端控制事件回调组
 *
 * \param backend 后端指针，可为NULL；为NULL时输出全NULL
 * \param guest_offloads_changed 输出offloads变化回调指针的指针，可为NULL
 * \param mq_changed 输出多队列变化回调指针的指针，可为NULL
 * \param rss_changed 输出RSS变化回调指针的指针，可为NULL
 * \param hash_changed 输出哈希变化回调指针的指针，可为NULL
 * \param mac_changed 输出MAC变化回调指针的指针，可为NULL
 */
void hs_common_virtio_net_backend_get_control_callbacks(
        const hs_common_virtio_net_backend_t *backend,
        void (**guest_offloads_changed)(hs_common_virtio_net_t *dev, uint64_t offloads),
        void (**mq_changed)(hs_common_virtio_net_t *dev, uint16_t enabled_tx_pairs,
                uint16_t enabled_rx_pairs),
        void (**rss_changed)(hs_common_virtio_net_t *dev, const uint16_t *table,
                uint16_t table_len, uint16_t unclassified),
        void (**hash_changed)(hs_common_virtio_net_t *dev, uint32_t hash_types,
                const uint8_t *key, uint32_t key_len, uint32_t tunnel_types),
        void (**mac_changed)(hs_common_virtio_net_t *dev, const uint8_t mac[6]));
/** \brief 设置virtio-net后端时间查询回调
 *
 * \param backend 后端指针，可为NULL；为NULL时不做任何操作
 * \param time_us 当前时间（微秒）回调指针，可为NULL
 */
void hs_common_virtio_net_backend_set_time_callback(hs_common_virtio_net_backend_t *backend,
        uint64_t (*time_us)(hs_common_virtio_net_t *dev));
/** \brief 读取virtio-net后端时间查询回调
 *
 * \param backend 后端指针，可为NULL；为NULL时输出NULL
 * \param time_us 输出时间回调指针的指针，可为NULL
 */
void hs_common_virtio_net_backend_get_time_callback(
        const hs_common_virtio_net_backend_t *backend,
        uint64_t (**time_us)(hs_common_virtio_net_t *dev));
/** \brief 设置virtio-net后端生命周期回调组
 *
 * \param backend 后端指针，可为NULL；为NULL时不做任何操作
 * \param stop 停止回调指针，可为NULL；在deinit时调用
 * \param reset 复位回调指针，可为NULL；在设备复位时调用
 */
void hs_common_virtio_net_backend_set_lifecycle_callbacks(
        hs_common_virtio_net_backend_t *backend,
        void (*stop)(hs_common_virtio_net_t *dev),
        void (*reset)(hs_common_virtio_net_t *dev));
/** \brief 读取virtio-net后端生命周期回调组
 *
 * \param backend 后端指针，可为NULL；为NULL时输出全NULL
 * \param stop 输出停止回调指针的指针，可为NULL
 * \param reset 输出复位回调指针的指针，可为NULL
 */
void hs_common_virtio_net_backend_get_lifecycle_callbacks(
        const hs_common_virtio_net_backend_t *backend,
        void (**stop)(hs_common_virtio_net_t *dev),
        void (**reset)(hs_common_virtio_net_t *dev));

/** \brief 初始化virtio-net运行时配置（清零并设置默认传输版本V3）
 *
 * \param runtime 运行时配置指针，可为NULL；为NULL时不做任何操作
 */
void hs_common_virtio_net_runtime_init(hs_common_virtio_net_runtime_t *runtime);
/** \brief 设置virtio-net运行时I/O相关配置（内存、锁、中断）
 *
 * \param runtime 运行时配置指针，可为NULL；为NULL时不做任何操作
 * \param mem 客户机内存访问配置指针，可为NULL（置空配置）
 * \param lock 锁回调配置指针，可为NULL（置空配置）
 * \param irq 中断回调，可为NULL
 * \param irq_usr 中断回调用户指针，可为NULL
 */
void hs_common_virtio_net_runtime_set_io(hs_common_virtio_net_runtime_t *runtime,
        const hs_common_virtio_guest_mem_t *mem, const hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t irq, void *irq_usr);
/** \brief 设置virtio-net运行时传输版本（与I/O配置独立）
 *
 * \param runtime 运行时配置指针，可为NULL；为NULL时不做任何操作
 * \param version 传输版本（HS_COMMON_VIRTIO_MMIO_VERSION_x）
 */
void hs_common_virtio_net_runtime_set_transport_version(
        hs_common_virtio_net_runtime_t *runtime, uint32_t version);
/** \brief 读取virtio-net运行时I/O相关配置（内存、锁、中断）
 *
 * \param runtime 运行时配置指针，可为NULL；为NULL时输出空配置
 * \param mem 输出客户机内存访问配置指针，可为NULL
 * \param lock 输出锁回调配置指针，可为NULL
 * \param irq 输出中断回调指针，可为NULL
 * \param irq_usr 输出中断回调用户指针的指针，可为NULL
 */
void hs_common_virtio_net_runtime_get_io(const hs_common_virtio_net_runtime_t *runtime,
        hs_common_virtio_guest_mem_t *mem, hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t *irq, void **irq_usr);
/** \brief 读取virtio-net运行时传输版本
 *
 * \param runtime 运行时配置指针，可为NULL
 * \return 传输版本；runtime为NULL时返回0
 */
uint32_t hs_common_virtio_net_runtime_get_transport_version(
        const hs_common_virtio_net_runtime_t *runtime);

/** \brief 获取virtio-net设备结构大小
 *
 * \return virtio-net设备结构字节大小
 */
size_t hs_common_virtio_net_get_size(void);
/** \brief 初始化virtio-net设备
 *
 * \param dev 设备指针，不可为NULL；需由调用方提供足够存储空间
 * \param backend 后端配置指针，不可为NULL；设备内部复制其内容
 * \param runtime 运行时配置指针，不可为NULL；设备内部复制其内容
 * \return HS_COMMON_VIRTIO_OK表示成功；参数或队列数量等不合法时返回对应错误码
 */
hs_common_virtio_error_t hs_common_virtio_net_init(hs_common_virtio_net_t *dev,
        const hs_common_virtio_net_backend_t *backend,
        const hs_common_virtio_net_runtime_t *runtime);
/** \brief 反初始化virtio-net设备
 *
 * \param dev 设备指针，可为NULL；为NULL时不做任何操作
 */
void hs_common_virtio_net_deinit(hs_common_virtio_net_t *dev);
/** \brief 执行一次virtio-net设备循环处理
 *
 * \param dev 设备指针，不可为NULL
 * \return HS_COMMON_VIRTIO_OK表示成功；参数或内部处理错误时返回对应错误码
 */
hs_common_virtio_error_t hs_common_virtio_net_loop(hs_common_virtio_net_t *dev);

/** \brief 通知virtio-net设备后端有接收数据待轮询（仅置位循环标志，不访问客户机）
 *
 * \param dev 设备指针，可为NULL；为NULL时不做任何操作
 */
void hs_common_virtio_net_rx_event(hs_common_virtio_net_t *dev);
/** \brief 报告链路状态变化事件
 *
 * \param dev 设备指针，可为NULL
 * \param up 新链路状态，true表示UP，false表示DOWN
 * \return true表示事件已接受（或挂起缓存）；dev为NULL时返回false
 */
bool hs_common_virtio_net_link_event(hs_common_virtio_net_t *dev, bool up);
/** \brief 报告客户机announce请求事件
 *
 * \param dev 设备指针，可为NULL；为NULL时不做任何操作
 */
void hs_common_virtio_net_announce_event(hs_common_virtio_net_t *dev);
/** \brief 报告MAC地址变化事件
 *
 * \param dev 设备指针，可为NULL
 * \param mac 新的6字节MAC地址数组，不可为NULL且不能全0或全0xFF
 * \return true表示事件已接受（或挂起缓存）；参数无效、未提供F_MAC或dev为NULL时返回false
 */
bool hs_common_virtio_net_mac_event(hs_common_virtio_net_t *dev, const uint8_t mac[6]);
/** \brief 报告链路速率与双工模式变化事件
 *
 * \param dev 设备指针，可为NULL
 * \param speed 链路速率（Mbps）
 * \param duplex 双工模式（0半双工、1全双工）
 * \return 参数合法且事件已接受（或挂起缓存）时返回true，否则返回false
 */
bool hs_common_virtio_net_speed_duplex_event(hs_common_virtio_net_t *dev,
        uint32_t speed, uint8_t duplex);
/** \brief 报告队列因速度限制丢弃报文的统计事件
 *
 * \param dev 设备指针，可为NULL；为NULL时不做任何操作
 * \param qidx 队列索引，超出最大队列数时忽略
 * \param is_rx 是否为接收方向（true为RX，false为TX）
 * \param packets 超出配额的报文数量
 * \param bytes 超出配额的字节数
 */
void hs_common_virtio_net_speed_drop_event(hs_common_virtio_net_t *dev,
        uint32_t qidx, bool is_rx, uint64_t packets, uint64_t bytes);

/** \brief 在已持锁状态下按令牌与偏移读取发送包负载（供后端异步访问）
 *
 * \param dev 设备指针，不可为NULL；调用者必须已持有设备锁
 * \param token 发送事务令牌，按值匹配活动发送槽
 * \param off 包内读取偏移（字节）
 * \param buf 输出缓冲区指针，len为0时可为NULL
 * \param len 待读取字节数
 * \return 读取成功返回true；令牌/槽/偏移/长度/内存访问无效时返回false
 */
bool hs_common_virtio_net_tx_read_locked(hs_common_virtio_net_t *dev,
        uint64_t token, uint32_t off, uint8_t *buf, size_t len);
/** \brief 按令牌与偏移读取发送包负载（内部加锁并在完成后刷新）
 *
 * \param dev 设备指针，不可为NULL
 * \param token 发送事务令牌，按值匹配活动发送槽
 * \param off 包内读取偏移（字节）
 * \param buf 输出缓冲区指针，len为0时可为NULL
 * \param len 待读取字节数
 * \return 读取成功返回true；dev/令牌/偏移/长度/内存访问无效时返回false
 */
bool hs_common_virtio_net_tx_read(hs_common_virtio_net_t *dev,
        uint64_t token, uint32_t off, uint8_t *buf, size_t len);

#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_VIRTIO_DEVICE_NET_H__
