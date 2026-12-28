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


void hs_common_virtio_net_tx_meta_init(hs_common_virtio_net_tx_meta_t *meta);
void hs_common_virtio_net_tx_meta_set_flags_gso(hs_common_virtio_net_tx_meta_t *meta,
        uint8_t flags, uint8_t gso_type, uint16_t hdr_len, uint16_t gso_size);
void hs_common_virtio_net_tx_meta_get_flags_gso(const hs_common_virtio_net_tx_meta_t *meta,
        uint8_t *flags, uint8_t *gso_type, uint16_t *hdr_len, uint16_t *gso_size);
void hs_common_virtio_net_tx_meta_set_csum(hs_common_virtio_net_tx_meta_t *meta,
        uint16_t csum_start, uint16_t csum_offset);
void hs_common_virtio_net_tx_meta_get_csum(const hs_common_virtio_net_tx_meta_t *meta,
        uint16_t *csum_start, uint16_t *csum_offset);
void hs_common_virtio_net_tx_meta_set_tunnel(hs_common_virtio_net_tx_meta_t *meta,
        uint16_t outer_th_offset, uint16_t inner_nh_offset, uint16_t outer_nh_offset);
void hs_common_virtio_net_tx_meta_get_tunnel(const hs_common_virtio_net_tx_meta_t *meta,
        uint16_t *outer_th_offset, uint16_t *inner_nh_offset, uint16_t *outer_nh_offset);
void hs_common_virtio_net_tx_meta_set_payload_len(hs_common_virtio_net_tx_meta_t *meta,
        uint32_t payload_len);
uint32_t hs_common_virtio_net_tx_meta_get_payload_len(
        const hs_common_virtio_net_tx_meta_t *meta);

void hs_common_virtio_net_tx_packet_init(hs_common_virtio_net_tx_packet_t *pkt);
void hs_common_virtio_net_tx_packet_set_queue(hs_common_virtio_net_tx_packet_t *pkt,
        uint16_t queue_index, uint32_t slot);
void hs_common_virtio_net_tx_packet_get_queue(const hs_common_virtio_net_tx_packet_t *pkt,
        uint16_t *queue_index, uint32_t *slot);
void hs_common_virtio_net_tx_packet_set_meta(hs_common_virtio_net_tx_packet_t *pkt,
        const hs_common_virtio_net_tx_meta_t *meta);
void hs_common_virtio_net_tx_packet_get_meta(const hs_common_virtio_net_tx_packet_t *pkt,
        hs_common_virtio_net_tx_meta_t *meta);
void hs_common_virtio_net_tx_packet_set_reader(hs_common_virtio_net_tx_packet_t *pkt,
        hs_common_virtio_net_tx_read_fn read, hs_common_virtio_net_tx_slot_t *read_ctx);
void hs_common_virtio_net_tx_packet_get_reader(const hs_common_virtio_net_tx_packet_t *pkt,
        hs_common_virtio_net_tx_read_fn *read, hs_common_virtio_net_tx_slot_t **read_ctx);

void hs_common_virtio_net_tx_completion_init(
        hs_common_virtio_net_tx_completion_t *completion);
void hs_common_virtio_net_tx_completion_set_token(
        hs_common_virtio_net_tx_completion_t *completion, uint64_t token, void *ctx);
void hs_common_virtio_net_tx_completion_get_token(
        const hs_common_virtio_net_tx_completion_t *completion, uint64_t *token, void **ctx);
void hs_common_virtio_net_tx_completion_set_result(
        hs_common_virtio_net_tx_completion_t *completion, uint8_t status,
        uint32_t tx_bytes, uint32_t segments, uint64_t segments_bytes);
void hs_common_virtio_net_tx_completion_get_result(
        const hs_common_virtio_net_tx_completion_t *completion, uint8_t *status,
        uint32_t *tx_bytes, uint32_t *segments, uint64_t *segments_bytes);

void hs_common_virtio_net_rx_packet_init(hs_common_virtio_net_rx_packet_t *pkt);
void hs_common_virtio_net_rx_packet_set_queue_hint(
        hs_common_virtio_net_rx_packet_t *pkt, uint16_t queue_hint);
uint16_t hs_common_virtio_net_rx_packet_get_queue_hint(
        const hs_common_virtio_net_rx_packet_t *pkt);
void hs_common_virtio_net_rx_packet_set_flags_gso(hs_common_virtio_net_rx_packet_t *pkt,
        uint8_t flags, uint8_t gso_type, uint16_t hdr_len, uint16_t gso_size,
        bool gso_ecn);
void hs_common_virtio_net_rx_packet_get_flags_gso(const hs_common_virtio_net_rx_packet_t *pkt,
        uint8_t *flags, uint8_t *gso_type, uint16_t *hdr_len, uint16_t *gso_size,
        bool *gso_ecn);
void hs_common_virtio_net_rx_packet_set_csum(hs_common_virtio_net_rx_packet_t *pkt,
        uint16_t csum_start, uint16_t csum_offset, bool csum_bad);
void hs_common_virtio_net_rx_packet_get_csum(const hs_common_virtio_net_rx_packet_t *pkt,
        uint16_t *csum_start, uint16_t *csum_offset, bool *csum_bad);
void hs_common_virtio_net_rx_packet_set_tunnel(hs_common_virtio_net_rx_packet_t *pkt,
        uint16_t outer_th_offset, uint16_t inner_nh_offset, uint16_t outer_nh_offset);
void hs_common_virtio_net_rx_packet_get_tunnel(const hs_common_virtio_net_rx_packet_t *pkt,
        uint16_t *outer_th_offset, uint16_t *inner_nh_offset, uint16_t *outer_nh_offset);
void hs_common_virtio_net_rx_packet_set_hash(hs_common_virtio_net_rx_packet_t *pkt,
        uint32_t hash_value, uint16_t hash_report);
void hs_common_virtio_net_rx_packet_get_hash(const hs_common_virtio_net_rx_packet_t *pkt,
        uint32_t *hash_value, uint16_t *hash_report);
void hs_common_virtio_net_rx_packet_set_rsc(hs_common_virtio_net_rx_packet_t *pkt,
        uint16_t rsc_segments, uint16_t rsc_dup_acks, bool rsc_valid);
void hs_common_virtio_net_rx_packet_get_rsc(const hs_common_virtio_net_rx_packet_t *pkt,
        uint16_t *rsc_segments, uint16_t *rsc_dup_acks, bool *rsc_valid);
void hs_common_virtio_net_rx_packet_set_payload(hs_common_virtio_net_rx_packet_t *pkt,
        const uint8_t *payload, uint32_t payload_len);
void hs_common_virtio_net_rx_packet_get_payload(const hs_common_virtio_net_rx_packet_t *pkt,
        const uint8_t **payload, uint32_t *payload_len);

void hs_common_virtio_net_params_init(hs_common_virtio_net_params_t *params);
void hs_common_virtio_net_params_set_mac(hs_common_virtio_net_params_t *params,
        const uint8_t mac[6]);
void hs_common_virtio_net_params_get_mac(const hs_common_virtio_net_params_t *params,
        uint8_t mac[6]);
void hs_common_virtio_net_params_set_link(hs_common_virtio_net_params_t *params,
        uint16_t max_virtqueue_pairs, uint16_t mtu, uint32_t speed, uint8_t duplex,
        bool link_up, bool standby);
void hs_common_virtio_net_params_get_link(const hs_common_virtio_net_params_t *params,
        uint16_t *max_virtqueue_pairs, uint16_t *mtu, uint32_t *speed, uint8_t *duplex,
        bool *link_up, bool *standby);
void hs_common_virtio_net_params_set_rss(hs_common_virtio_net_params_t *params,
        uint8_t rss_max_key_size, uint16_t rss_max_indirection_table_length,
        uint32_t supported_hash_types, uint32_t supported_tunnel_types,
        uint16_t max_rss_contexts);
void hs_common_virtio_net_params_get_rss(const hs_common_virtio_net_params_t *params,
        uint8_t *rss_max_key_size, uint16_t *rss_max_indirection_table_length,
        uint32_t *supported_hash_types, uint32_t *supported_tunnel_types,
        uint16_t *max_rss_contexts);
void hs_common_virtio_net_params_set_features(hs_common_virtio_net_params_t *params,
        const hs_common_virtio_features_t *requested_features);
void hs_common_virtio_net_params_get_features(const hs_common_virtio_net_params_t *params,
        hs_common_virtio_features_t *requested_features);

void hs_common_virtio_net_rss_config_init(hs_common_virtio_net_rss_config_t *cfg);
void hs_common_virtio_net_rss_config_set_hash(hs_common_virtio_net_rss_config_t *cfg,
        uint32_t hash_types, uint16_t indirection_mask, uint16_t unclassified);
void hs_common_virtio_net_rss_config_get_hash(const hs_common_virtio_net_rss_config_t *cfg,
        uint32_t *hash_types, uint16_t *indirection_mask, uint16_t *unclassified);
void hs_common_virtio_net_rss_config_set_table(hs_common_virtio_net_rss_config_t *cfg,
        const uint16_t *table, uint16_t table_len);
void hs_common_virtio_net_rss_config_get_table(const hs_common_virtio_net_rss_config_t *cfg,
        uint16_t table[HS_COMMON_VIRTIO_NET_RSS_MAX_TABLE_LEN], uint16_t *table_len);
void hs_common_virtio_net_rss_config_set_key(hs_common_virtio_net_rss_config_t *cfg,
        const uint8_t *key, uint8_t key_len);
void hs_common_virtio_net_rss_config_get_key(const hs_common_virtio_net_rss_config_t *cfg,
        uint8_t key[HS_COMMON_VIRTIO_NET_RSS_MAX_KEY_SIZE], uint8_t *key_len);
void hs_common_virtio_net_rss_config_set_max_tx_vq(hs_common_virtio_net_rss_config_t *cfg,
        uint16_t max_tx_vq);
uint16_t hs_common_virtio_net_rss_config_get_max_tx_vq(
        const hs_common_virtio_net_rss_config_t *cfg);

void hs_common_virtio_net_rss_context_init(hs_common_virtio_net_rss_context_t *ctx);
void hs_common_virtio_net_rss_context_set_used(hs_common_virtio_net_rss_context_t *ctx,
        bool used);
bool hs_common_virtio_net_rss_context_get_used(const hs_common_virtio_net_rss_context_t *ctx);
void hs_common_virtio_net_rss_context_set_id(hs_common_virtio_net_rss_context_t *ctx,
        uint16_t id);
uint16_t hs_common_virtio_net_rss_context_get_id(
        const hs_common_virtio_net_rss_context_t *ctx);
void hs_common_virtio_net_rss_context_set_config(hs_common_virtio_net_rss_context_t *ctx,
        const hs_common_virtio_net_rss_config_t *cfg);
void hs_common_virtio_net_rss_context_get_config(const hs_common_virtio_net_rss_context_t *ctx,
        hs_common_virtio_net_rss_config_t *cfg);

void hs_common_virtio_net_backend_init(hs_common_virtio_net_backend_t *backend);
void hs_common_virtio_net_backend_set_usr(hs_common_virtio_net_backend_t *backend, void *usr);
void *hs_common_virtio_net_backend_get_usr(const hs_common_virtio_net_backend_t *backend);
void hs_common_virtio_net_backend_set_caps(hs_common_virtio_net_backend_t *backend,
        uint64_t caps0, uint64_t caps1);
void hs_common_virtio_net_backend_get_caps(const hs_common_virtio_net_backend_t *backend,
        uint64_t *caps0, uint64_t *caps1);
void hs_common_virtio_net_backend_set_params(hs_common_virtio_net_backend_t *backend,
        const hs_common_virtio_net_params_t *params);
void hs_common_virtio_net_backend_get_params(const hs_common_virtio_net_backend_t *backend,
        hs_common_virtio_net_params_t *params);
void hs_common_virtio_net_backend_set_tx_callbacks(hs_common_virtio_net_backend_t *backend,
        hs_common_virtio_net_tx_result_t (*tx)(hs_common_virtio_net_t *dev,
                const hs_common_virtio_net_tx_packet_t *pkt, uint64_t token, void *ctx),
        bool (*tx_poll)(hs_common_virtio_net_t *dev,
                hs_common_virtio_net_tx_completion_t *out),
        void (*tx_cancel)(hs_common_virtio_net_t *dev, uint64_t token, void *ctx));
void hs_common_virtio_net_backend_get_tx_callbacks(
        const hs_common_virtio_net_backend_t *backend,
        hs_common_virtio_net_tx_result_t (**tx)(hs_common_virtio_net_t *dev,
                const hs_common_virtio_net_tx_packet_t *pkt, uint64_t token, void *ctx),
        bool (**tx_poll)(hs_common_virtio_net_t *dev,
                hs_common_virtio_net_tx_completion_t *out),
        void (**tx_cancel)(hs_common_virtio_net_t *dev, uint64_t token, void *ctx));
void hs_common_virtio_net_backend_set_rx_callbacks(hs_common_virtio_net_backend_t *backend,
        int (*rx_poll)(hs_common_virtio_net_t *dev, hs_common_virtio_net_rx_packet_t *pkt),
        void (*rx_release)(hs_common_virtio_net_t *dev,
                const hs_common_virtio_net_rx_packet_t *pkt));
void hs_common_virtio_net_backend_get_rx_callbacks(
        const hs_common_virtio_net_backend_t *backend,
        int (**rx_poll)(hs_common_virtio_net_t *dev,
                hs_common_virtio_net_rx_packet_t *pkt),
        void (**rx_release)(hs_common_virtio_net_t *dev,
                const hs_common_virtio_net_rx_packet_t *pkt));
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
void hs_common_virtio_net_backend_set_time_callback(hs_common_virtio_net_backend_t *backend,
        uint64_t (*time_us)(hs_common_virtio_net_t *dev));
void hs_common_virtio_net_backend_get_time_callback(
        const hs_common_virtio_net_backend_t *backend,
        uint64_t (**time_us)(hs_common_virtio_net_t *dev));
void hs_common_virtio_net_backend_set_lifecycle_callbacks(
        hs_common_virtio_net_backend_t *backend,
        void (*stop)(hs_common_virtio_net_t *dev),
        void (*reset)(hs_common_virtio_net_t *dev));
void hs_common_virtio_net_backend_get_lifecycle_callbacks(
        const hs_common_virtio_net_backend_t *backend,
        void (**stop)(hs_common_virtio_net_t *dev),
        void (**reset)(hs_common_virtio_net_t *dev));

void hs_common_virtio_net_runtime_init(hs_common_virtio_net_runtime_t *runtime);
void hs_common_virtio_net_runtime_set_io(hs_common_virtio_net_runtime_t *runtime,
        const hs_common_virtio_guest_mem_t *mem, const hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t irq, void *irq_usr);
void hs_common_virtio_net_runtime_set_transport_version(
        hs_common_virtio_net_runtime_t *runtime, uint32_t version);
void hs_common_virtio_net_runtime_get_io(const hs_common_virtio_net_runtime_t *runtime,
        hs_common_virtio_guest_mem_t *mem, hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t *irq, void **irq_usr);
uint32_t hs_common_virtio_net_runtime_get_transport_version(
        const hs_common_virtio_net_runtime_t *runtime);

size_t hs_common_virtio_net_get_size(void);
hs_common_virtio_error_t hs_common_virtio_net_init(hs_common_virtio_net_t *dev,
        const hs_common_virtio_net_backend_t *backend,
        const hs_common_virtio_net_runtime_t *runtime);
void hs_common_virtio_net_deinit(hs_common_virtio_net_t *dev);
hs_common_virtio_error_t hs_common_virtio_net_loop(hs_common_virtio_net_t *dev);

void hs_common_virtio_net_rx_event(hs_common_virtio_net_t *dev);
bool hs_common_virtio_net_link_event(hs_common_virtio_net_t *dev, bool up);
void hs_common_virtio_net_announce_event(hs_common_virtio_net_t *dev);
bool hs_common_virtio_net_mac_event(hs_common_virtio_net_t *dev, const uint8_t mac[6]);
bool hs_common_virtio_net_speed_duplex_event(hs_common_virtio_net_t *dev,
        uint32_t speed, uint8_t duplex);
void hs_common_virtio_net_speed_drop_event(hs_common_virtio_net_t *dev,
        uint32_t qidx, bool is_rx, uint64_t packets, uint64_t bytes);

bool hs_common_virtio_net_tx_read_locked(hs_common_virtio_net_t *dev,
        uint64_t token, uint32_t off, uint8_t *buf, size_t len);
bool hs_common_virtio_net_tx_read(hs_common_virtio_net_t *dev,
        uint64_t token, uint32_t off, uint8_t *buf, size_t len);

#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_VIRTIO_DEVICE_NET_H__
