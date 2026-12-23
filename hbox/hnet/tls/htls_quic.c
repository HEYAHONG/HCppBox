/***************************************************************
 * Name:      htls_quic.c
 * Purpose:   实现htls QUIC传输基础
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-06
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "htls_quic.h"
#include "htls_internal.h"

#define HTLS_QUIC_VERSION_1                 0x00000001U
#define HTLS_QUIC_FRAME_BUFFER_SIZE         1400
#define HTLS_QUIC_DEFAULT_CID_LENGTH        8
#define HTLS_QUIC_CONNECT_MAX_ITERATIONS    100000
#define HTLS_QUIC_READ_MAX_ITERATIONS       100000

#define HTLS_QUIC_STREAM_PRESENT_BYTES      ((HTLS_QUIC_STREAM_BUFFER_SIZE+7)/8)

typedef struct
{
    uint8_t *data;
    uint8_t *present;
    size_t capacity;
    uint64_t base_offset;                   /**< 缓冲索引0对应的绝对CRYPTO偏移 */
    struct
    {
        unsigned heap_allocated:1;
    } flags;
}   htls_quic_crypto_buffer_t;

#define HTLS_QUIC_PENDING_CONTROL_COUNT     4

typedef struct
{
    struct
    {
        unsigned used:1;
        unsigned ack_eliciting:1;
    } flags;
    uint8_t priority;
    uint8_t frame_type;
    uint8_t packet_type;
    htls_quic_packet_number_space_t space;
    size_t payload_length;
    uint8_t payload[HTLS_QUIC_FRAME_BUFFER_SIZE];
}   htls_quic_pending_control_t;

#define HTLS_QUIC_PENDING_CRYPTO_MAX         65536

typedef struct
{
    uint8_t *data;
    size_t capacity;
    size_t length;
    uint64_t offset;
    struct
    {
        unsigned valid:1;
    } flags;
}   htls_quic_pending_crypto_t;

typedef struct
{
    struct
    {
        unsigned used:1;
        unsigned bidirectional:1;
        unsigned local_initiated:1;
        unsigned fin_sent:1;
        unsigned fin_received:1;
        unsigned reset_sent:1;
        unsigned reset_received:1;
        unsigned credit_returned:1;
        unsigned rx_heap_allocated:1;
    } flags;
    uint64_t stream_id;
    uint64_t send_offset;
    uint64_t send_limit;
    uint64_t recv_offset;
    uint64_t recv_highest;
    uint64_t recv_limit;
    uint64_t recv_data;
    uint64_t final_size;
    uint64_t reset_error_code;
    uint64_t rx_base;
    uint64_t rx_read_offset;
    uint8_t *rx_data;
    uint8_t *rx_present;
    size_t rx_capacity;
}   htls_quic_stream_t;

typedef struct
{
    struct
    {
        unsigned used:1;
        unsigned fin:1;
        unsigned reset:1;
    } flags;
    uint64_t stream_id;
    uint64_t final_size;
}   htls_quic_closed_stream_t;

#define HTLS_QUIC_MAX_SENT_PACKETS           16
#define HTLS_QUIC_MAX_PEER_CIDS              8
#define HTLS_QUIC_MAX_RETRANSMIT_PAYLOAD     512
#define HTLS_QUIC_MAX_FRAME_PAYLOAD          (HTLS_QUIC_MAX_RETRANSMIT_PAYLOAD-64)
#define HTLS_QUIC_INITIAL_RTT_US             333000ULL
#define HTLS_QUIC_TIMER_GRANULARITY_US       1000ULL
#ifndef HTLS_QUIC_CRYPTO_BUFFER_INITIAL
#define HTLS_QUIC_CRYPTO_BUFFER_INITIAL      4096
#endif
#ifndef HTLS_QUIC_CRYPTO_BUFFER_MAX
#define HTLS_QUIC_CRYPTO_BUFFER_MAX          65536
#endif
#define HTLS_QUIC_PACKET_THRESHOLD           3
#define HTLS_QUIC_TIME_THRESHOLD_NUM         9
#define HTLS_QUIC_TIME_THRESHOLD_DEN         8

typedef struct
{
    struct
    {
        unsigned used:1;
        unsigned in_flight:1;
        unsigned retransmittable:1;
    } flags;
    uint8_t htls_quic_level;
    uint64_t packet_number;
    uint64_t sent_time_us;
    size_t packet_size;
    size_t payload_length;
    uint8_t htls_quic_payload[HTLS_QUIC_MAX_RETRANSMIT_PAYLOAD];
}   htls_quic_sent_packet_t;

struct htls_quic_context
{
    htls_quic_config_t htls_quic_config;
    htls_net_t htls_quic_net;
    htls_context_t *htls_quic_tls;
    htls_quic_state_t htls_quic_state;
    uint8_t scid[HTLS_QUIC_MAX_CID_LENGTH];
    size_t scid_length;
    uint8_t dcid[HTLS_QUIC_MAX_CID_LENGTH];
    size_t dcid_length;
    uint64_t next_packet_number[HTLS_QUIC_PN_SPACE_COUNT];
    uint64_t largest_received[HTLS_QUIC_PN_SPACE_COUNT];
    uint64_t last_activity_ms;
    uint64_t idle_deadline_ms;
    uint8_t rx_buffer[2048];
    size_t rx_length;
    uint64_t peer_max_data;
    uint64_t peer_max_udp_payload_size;
    uint64_t peer_active_cid_limit;
    uint64_t peer_max_idle_timeout_ms;
    uint64_t peer_ack_delay_exponent;
    uint64_t peer_max_ack_delay_ms;
    uint64_t peer_retire_prior_to;
    uint8_t peer_stateless_reset_token[16];
    uint64_t send_data_total;
    uint64_t local_max_data;
    uint64_t recv_data_total;
    uint64_t local_advertised_max_data;
    uint64_t peer_max_stream_data_bidi_local;
    uint64_t peer_max_stream_data_bidi_remote;
    uint64_t peer_max_stream_data_uni;
    uint64_t peer_max_streams_bidi;
    uint64_t peer_max_streams_uni;
    uint64_t local_max_streams_bidi;
    uint64_t local_max_streams_uni;
    uint64_t local_next_bidi;
    uint64_t local_next_uni;
    uint64_t remote_next_bidi;
    uint64_t remote_next_uni;
    htls_quic_stream_t *htls_quic_streams;
    size_t htls_quic_stream_count;
    size_t remote_stream_count;
    size_t remote_stream_limit;
    uint64_t transport_error_code;
    htls_quic_closed_stream_t closed_streams[HTLS_QUIC_CLOSED_HISTORY];
    size_t closed_stream_next;
    htls_quic_sent_packet_t sent_packets[HTLS_QUIC_MAX_SENT_PACKETS];
    uint64_t received_pn_bitmap[HTLS_QUIC_PN_SPACE_COUNT];
    uint64_t largest_received_time_us[HTLS_QUIC_PN_SPACE_COUNT];
    uint64_t ack_deadline_us[HTLS_QUIC_PN_SPACE_COUNT];
    uint64_t latest_rtt_us;
    uint64_t smoothed_rtt_us;
    uint64_t rttvar_us;
    uint64_t min_rtt_us;
    uint64_t max_ack_delay_us;
    uint64_t congestion_window;
    uint64_t htls_quic_ssthresh;
    uint64_t bytes_in_flight;
    uint64_t bytes_received;
    uint64_t bytes_sent;
    uint64_t recovery_start_us;
    uint64_t pacing_tokens;
    uint64_t pacing_last_us;
    uint64_t pto_count;
    uint64_t pto_deadline_us;
    uint64_t lost_packets;
    uint64_t retransmitted_packets;
    uint64_t acked_packets;
    uint8_t local_transport_parameters[256];
    size_t local_transport_parameters_length;
    uint8_t original_dcid[HTLS_QUIC_MAX_CID_LENGTH];
    size_t original_dcid_length;
    uint32_t htls_quic_version;
    uint8_t retry_key[32];
    size_t retry_key_length;
    uint8_t *retry_token;
    size_t retry_token_length;
    size_t retry_token_capacity;
    htls_heap_t heap;
    uint8_t *heap_region;
    size_t heap_region_capacity;
    uint64_t retry_count;
    uint64_t version_negotiation_count;
    uint8_t initial_crypto[2048];
    size_t initial_crypto_length;
    htls_quic_pending_crypto_t pending_crypto[4];
    htls_quic_pending_control_t pending_control[HTLS_QUIC_PENDING_CONTROL_COUNT];
    uint8_t preferred_address_ipv4[4];
    uint16_t preferred_address_port;
    uint8_t preferred_address_cid[HTLS_QUIC_MAX_CID_LENGTH];
    size_t preferred_address_cid_length;
    uint8_t preferred_address_reset_token[16];
    htls_net_t pending_net;
    uint8_t path_challenge[8];
    uint64_t migration_deadline_ms;
    uint64_t path_challenge_count;
    uint64_t path_response_count;
    struct
    {
        struct
        {
            unsigned used:1;
        } flags;
        uint64_t htls_quic_cid_sequence;
        uint8_t cid[HTLS_QUIC_MAX_CID_LENGTH];
        size_t cid_length;
        uint8_t reset_token[16];
    } peer_cids[HTLS_QUIC_MAX_PEER_CIDS];
    size_t peer_cid_count;
    uint64_t current_peer_cid_sequence;
    uint64_t retire_connection_id_sent;
    uint64_t early_data_bytes_sent;
    uint64_t close_error_code;
    uint64_t close_deadline_ms;
    uint8_t write_key[4][32];
    uint8_t write_iv[4][12];
    uint8_t write_hp[4][32];
    size_t write_key_length[4];
    uint8_t read_key[4][32];
    uint8_t read_iv[4][12];
    uint8_t read_hp[4][32];
    size_t read_key_length[4];
    uint64_t crypto_send_offset[4];
    uint64_t crypto_receive_offset[4];
    htls_quic_crypto_buffer_t crypto_receive[4];
    uint8_t read_key_prev[32];
    uint8_t read_iv_prev[12];
    uint8_t read_hp_prev[32];
    size_t read_key_length_prev;
    uint64_t read_key_update_generation;
    uint64_t write_key_update_generation;
    uint64_t write_key_phase_lowest_pn;
    uint64_t largest_acked_1rtt_pn;
    struct
    {
        unsigned heap_allocated:1;
        unsigned initial_read_ready:1;
        unsigned initial_write_ready:1;
        unsigned early_read_ready:1;
        unsigned early_write_ready:1;
        unsigned handshake_read_ready:1;
        unsigned handshake_write_ready:1;
        unsigned app_read_ready:1;
        unsigned app_write_ready:1;
        unsigned peer_params_parsed:1;
        unsigned handshake_done_sent:1;
        unsigned handshake_done_received:1;
        unsigned in_timers:1;
        unsigned stream_alloc_test_fail:1;
        unsigned ack_pending:4;
        unsigned rtt_initialized:1;
        unsigned address_validated:1;
        unsigned in_recovery:1;
        unsigned retry_enabled:1;
        unsigned retry_sent:1;
        unsigned retry_received:1;
        unsigned version_negotiation_sent:1;
        unsigned version_negotiation_received:1;
        unsigned version_negotiation_dcid_changed:1;
        unsigned version_negotiation_odcid_updated:1;
        unsigned server_packet_received:1;
        unsigned preferred_address_present:1;
        unsigned path_validated:1;
        unsigned migration_pending:1;
        unsigned migration_failed:1;
        unsigned early_data_reset_done:1;
        unsigned stateless_reset_received:1;
        unsigned close_received:1;
        unsigned idle_timeout:1;
        unsigned read_key_phase:1;
        unsigned write_key_phase:1;
        unsigned read_key_phase_prev:1;
        unsigned read_key_prev_valid:1;
        unsigned handshake_confirmed:1;
        unsigned write_key_phase_lowest_valid:1;
        unsigned largest_acked_1rtt_valid:1;
        unsigned peer_stateless_reset_token_valid:1;
        unsigned peer_disable_active_migration:1;
        unsigned idle_send_reset_used:1;
    } flags;
};

static htls_result_t htls_quic_send_packet(htls_quic_context_t *context,uint8_t type,htls_quic_packet_number_space_t space,uint8_t *payload,size_t payload_length,bool ack_eliciting);
static htls_result_t htls_quic_send_frame(htls_quic_context_t *context,uint8_t type,htls_quic_packet_number_space_t space,const htls_quic_frame_t *frame);
static bool htls_quic_frame_is_ack_eliciting(uint8_t type);
static void htls_quic_transport_close(htls_quic_context_t *context,uint64_t error_code,uint64_t frame_type);
static htls_result_t h_htls_quic_stream_read(htls_quic_context_t *context,uint64_t stream_id,uint8_t *buffer,size_t length,size_t *read_length,bool *fin);

static bool htls_quic_nonblocking(const htls_quic_context_t *context)
{
    return (context!=NULL) && context->htls_quic_config.tls.flags.nonblocking;
}

static bool htls_quic_ack_pending_get(const htls_quic_context_t *context,htls_quic_packet_number_space_t space)
{
    if((context==NULL) || (space>=HTLS_QUIC_PN_SPACE_COUNT))
    {
        return false;
    }
    return ((context->flags.ack_pending>>(unsigned)space)&1U)!=0;
}

static void htls_quic_ack_pending_set(htls_quic_context_t *context,htls_quic_packet_number_space_t space,bool pending)
{
    if((context==NULL) || (space>=HTLS_QUIC_PN_SPACE_COUNT))
    {
        return;
    }
    unsigned mask=1U<<(unsigned)space;
    if(pending)
    {
        context->flags.ack_pending|=mask;
    }
    else
    {
        context->flags.ack_pending&=~mask;
    }
}

static uint8_t htls_quic_pending_control_priority(uint8_t frame_type)
{
    switch(frame_type)
    {
    case HTLS_QUIC_FRAME_CONNECTION_CLOSE:
    case HTLS_QUIC_FRAME_CONNECTION_CLOSE_APP:
        return 3;
    case HTLS_QUIC_FRAME_HANDSHAKE_DONE:
        return 2;
    case HTLS_QUIC_FRAME_PATH_RESPONSE:
        return 1;
    default:
        return 0;
    }
}

static bool htls_quic_pending_control_push(htls_quic_context_t *context,uint8_t packet_type,htls_quic_packet_number_space_t space,const htls_quic_frame_t *frame)
{
    uint8_t payload[HTLS_QUIC_FRAME_BUFFER_SIZE];
    size_t payload_length=0;
    if(!htls_quic_frame_encode(payload,sizeof(payload),frame,&payload_length))
    {
        return false;
    }
    uint8_t priority=htls_quic_pending_control_priority(frame->type);
    size_t slot=HTLS_QUIC_PENDING_CONTROL_COUNT;
    for(size_t i=0; i<HTLS_QUIC_PENDING_CONTROL_COUNT; i++)
    {
        htls_quic_pending_control_t *pending=&context->pending_control[i];
        if(pending->flags.used
                && (pending->packet_type==packet_type)
                && (pending->space==space)
                && (pending->payload_length==payload_length)
                && (memcmp(pending->payload,payload,payload_length)==0))
        {
            return true;
        }
        if(!pending->flags.used && (slot==HTLS_QUIC_PENDING_CONTROL_COUNT))
        {
            slot=i;
        }
    }
    if(slot>=HTLS_QUIC_PENDING_CONTROL_COUNT)
    {
        /* 队列满时仅允许高优先级控制帧覆盖低优先级帧。 */
        for(size_t i=0; i<HTLS_QUIC_PENDING_CONTROL_COUNT; i++)
        {
            htls_quic_pending_control_t *candidate=&context->pending_control[i];
            if((slot>=HTLS_QUIC_PENDING_CONTROL_COUNT) || (candidate->priority<context->pending_control[slot].priority))
            {
                slot=i;
            }
        }
        if((slot>=HTLS_QUIC_PENDING_CONTROL_COUNT) || (context->pending_control[slot].priority>=priority))
        {
            return false;
        }
        htls_quic_pending_control_t *evicted=&context->pending_control[slot];
        if(evicted->frame_type==HTLS_QUIC_FRAME_HANDSHAKE_DONE)
        {
            /* HANDSHAKE_DONE被覆盖后允许后续定时器重新发送。 */
            context->flags.handshake_done_sent=false;
        }
        evicted->flags.used=false;
    }
    htls_quic_pending_control_t *pending=&context->pending_control[slot];
    pending->flags.used=true;
    pending->priority=priority;
    pending->frame_type=frame->type;
    pending->packet_type=packet_type;
    pending->space=space;
    pending->flags.ack_eliciting=htls_quic_frame_is_ack_eliciting(frame->type);
    pending->payload_length=payload_length;
    memcpy(pending->payload,payload,payload_length);
    return true;
}

static bool htls_quic_flush_control_frames(htls_quic_context_t *context)
{
    if(context==NULL)
    {
        return true;
    }
    bool ok=true;
    for(size_t i=0; i<HTLS_QUIC_PENDING_CONTROL_COUNT; i++)
    {
        htls_quic_pending_control_t *pending=&context->pending_control[i];
        if(!pending->flags.used)
        {
            continue;
        }
        htls_result_t result=htls_quic_send_packet(context,pending->packet_type,pending->space,pending->payload,pending->payload_length,pending->flags.ack_eliciting);
        if(result==HTLS_WANT_WRITE)
        {
            return false;
        }
        if(result==HTLS_ERROR)
        {
            /* 发送失败时保留帧，交由调用方重试，避免CLOSE/HANDSHAKE_DONE静默丢失。 */
            ok=false;
            continue;
        }
        pending->flags.used=false;
    }
    return ok;
}

static bool htls_quic_has_pending_output(const htls_quic_context_t *context)
{
    if(context==NULL)
    {
        return false;
    }
    for(uint8_t level=0; level<4; level++)
    {
        if(context->pending_crypto[level].flags.valid)
        {
            return true;
        }
    }
    for(size_t i=0; i<HTLS_QUIC_PENDING_CONTROL_COUNT; i++)
    {
        if(context->pending_control[i].flags.used)
        {
            return true;
        }
    }
    return false;
}

static htls_result_t htls_quic_send_control_frame(htls_quic_context_t *context,uint8_t type,htls_quic_packet_number_space_t space,const htls_quic_frame_t *frame,bool *accepted)
{
    if(accepted!=NULL)
    {
        *accepted=false;
    }
    htls_result_t result=htls_quic_send_frame(context,type,space,frame);
    if(result==HTLS_OK)
    {
        if(accepted!=NULL)
        {
            *accepted=true;
        }
        return HTLS_OK;
    }
    if((result==HTLS_WANT_WRITE) && htls_quic_nonblocking(context))
    {
        if(htls_quic_pending_control_push(context,type,space,frame))
        {
            if(accepted!=NULL)
            {
                *accepted=true;
            }
            return HTLS_WANT_WRITE;
        }
        /* 队列满且无法覆盖时显式失败，避免关键控制帧被当作已发送。 */
        return HTLS_ERROR;
    }
    return result;
}

static uint64_t htls_quic_real_now_ms(void)
{
    return htls_internal_monotonic_now_ms();
}

#if HTLS_ENABLE_INTERNAL_TEST_API
#if defined(_MSC_VER)
#define HTLS_QUIC_TEST_THREAD_LOCAL __declspec(thread)
#else
#define HTLS_QUIC_TEST_THREAD_LOCAL _Thread_local
#endif
static HTLS_QUIC_TEST_THREAD_LOCAL bool htls_quic_test_time_enabled=false;
static HTLS_QUIC_TEST_THREAD_LOCAL uint64_t htls_quic_test_time_us=0;
static HTLS_QUIC_TEST_THREAD_LOCAL bool htls_quic_test_random_fail=false;

void htls_internal_test_quic_time_snapshot(void)
{
    htls_quic_test_time_us=htls_quic_real_now_ms()*1000ULL;
    htls_quic_test_time_enabled=true;
}

void htls_internal_test_quic_advance_time_us(uint64_t delta_us)
{
    if(htls_quic_test_time_enabled)
    {
        htls_quic_test_time_us+=delta_us;
    }
}

void htls_internal_test_quic_clear_time(void)
{
    htls_quic_test_time_enabled=false;
    htls_quic_test_time_us=0;
}

void htls_internal_test_quic_force_random_failure(bool fail)
{
    htls_quic_test_random_fail=fail;
}
#endif

static uint64_t htls_quic_now_us(void)
{
#if HTLS_ENABLE_INTERNAL_TEST_API
    if(htls_quic_test_time_enabled)
    {
        return htls_quic_test_time_us;
    }
#endif
    return htls_quic_real_now_ms()*1000ULL;
}

static uint64_t htls_quic_now_ms(void)
{
    return htls_quic_now_us()/1000ULL;
}

/*
 * 获取随机字节；系统随机源不可用时退化为时间与地址混合的伪随机字节，
 * 保证连接ID等字段不为全零。
 */
static void htls_quic_fill_random(uint8_t *buffer,size_t length)
{
    if((buffer==NULL) || (length==0))
    {
        return;
    }
    bool system_ok=false;
#if HTLS_ENABLE_INTERNAL_TEST_API
    if(!htls_quic_test_random_fail)
    {
#endif
        system_ok=(hgetrandom(buffer,length,0)==(hgetrandom_ssize_t)length);
#if HTLS_ENABLE_INTERNAL_TEST_API
    }
#endif
    if(system_ok)
    {
        return;
    }
    uint64_t mix=htls_quic_now_us()^((uint64_t)(uintptr_t)buffer*0x9E3779B97F4A7C15ULL);
    for(size_t i=0; i<length; i++)
    {
        mix^=mix>>12;
        mix^=mix<<25;
        mix^=mix>>27;
        mix*=0x2545F4914F6CDD1DULL;
        buffer[i]=(uint8_t)(mix>>32);
    }
    if(buffer[0]==0)
    {
        buffer[0]=1;
    }
}

static uint64_t htls_quic_effective_max_datagram_size(const htls_quic_context_t *context)
{
    if(context==NULL)
    {
        return 0;
    }
    uint64_t local=context->htls_quic_config.max_datagram_size;
    uint64_t peer=(context->peer_max_udp_payload_size==0)?local:context->peer_max_udp_payload_size;
    return (peer<local)?peer:local;
}

static uint64_t htls_quic_initial_cwnd(const htls_quic_context_t *context)
{
    uint64_t mtu=htls_quic_effective_max_datagram_size(context);
    uint64_t cwnd=10*mtu;
    uint64_t floor=2*mtu;
    if(floor<14720)
    {
        floor=14720;
    }
    if(cwnd>floor)
    {
        cwnd=floor;
    }
    if(cwnd<(2*mtu))
    {
        cwnd=2*mtu;
    }
    return cwnd;
}

static uint64_t htls_quic_base_rtt_us(const htls_quic_context_t *context)
{
    uint64_t base=(uint64_t)context->htls_quic_config.initial_rtt_ms*1000ULL;
    return (base>0)?base:HTLS_QUIC_INITIAL_RTT_US;
}

static uint64_t htls_quic_pto_base_us(const htls_quic_context_t *context)
{
    uint64_t base_rtt=htls_quic_base_rtt_us(context);
    uint64_t srtt=context->flags.rtt_initialized?context->smoothed_rtt_us:base_rtt;
    uint64_t rttvar=context->flags.rtt_initialized?context->rttvar_us:(base_rtt/2);
    uint64_t pto=srtt+4*rttvar+context->max_ack_delay_us;
    if(pto<HTLS_QUIC_TIMER_GRANULARITY_US)
    {
        pto=HTLS_QUIC_TIMER_GRANULARITY_US;
    }
    return pto;
}

static uint64_t htls_quic_pto_us(const htls_quic_context_t *context)
{
    uint64_t pto=htls_quic_pto_base_us(context);
    uint64_t shift=(context->pto_count>10)?10:context->pto_count;
    if((pto<<shift)<pto)
    {
        return UINT64_MAX;
    }
    return pto<<shift;
}

static uint64_t htls_quic_pacing_interval_us(const htls_quic_context_t *context,size_t packet_size)
{
    uint64_t srtt=context->flags.rtt_initialized?context->smoothed_rtt_us:htls_quic_base_rtt_us(context);
    if(srtt==0)
    {
        srtt=htls_quic_base_rtt_us(context);
    }
    uint64_t cwnd=(context->congestion_window>0)?context->congestion_window:1;
    if(packet_size==0)
    {
        packet_size=(size_t)htls_quic_effective_max_datagram_size(context);
    }
    uint64_t interval=(srtt*(uint64_t)packet_size)/cwnd;
    return (interval>0)?interval:1;
}

static bool htls_quic_pacing_allow(htls_quic_context_t *context,size_t packet_size,uint64_t now_us)
{
    uint64_t datagram_size=htls_quic_effective_max_datagram_size(context);
    uint64_t burst=datagram_size*8;
    if(burst==0)
    {
        burst=9600;
    }
    uint64_t srtt=context->flags.rtt_initialized?context->smoothed_rtt_us:htls_quic_base_rtt_us(context);
    if(srtt==0)
    {
        srtt=htls_quic_base_rtt_us(context);
    }
    uint64_t rate=(context->congestion_window>0)?context->congestion_window:datagram_size;
    if(context->pacing_last_us==0)
    {
        context->pacing_tokens=burst;
        context->pacing_last_us=now_us;
    }
    else
    {
        uint64_t elapsed=(now_us>context->pacing_last_us)?(now_us-context->pacing_last_us):0;
        uint64_t add=0;
        if((srtt>0) && (rate>0))
        {
            if(elapsed>(UINT64_MAX/rate))
            {
                add=UINT64_MAX;
            }
            else
            {
                add=(elapsed*rate)/srtt;
            }
        }
        if((add>burst) || (context->pacing_tokens>(burst-add)))
        {
            context->pacing_tokens=burst;
        }
        else
        {
            context->pacing_tokens+=add;
        }
        context->pacing_last_us=now_us;
    }
    if(context->pacing_tokens<packet_size)
    {
        return false;
    }
    context->pacing_tokens-=packet_size;
    return true;
}

static htls_quic_sent_packet_t *htls_quic_sent_packet_alloc(htls_quic_context_t *context)
{
    for(size_t i=0; i<HTLS_QUIC_MAX_SENT_PACKETS; i++)
    {
        if(!context->sent_packets[i].flags.used)
        {
            return &context->sent_packets[i];
        }
    }
    size_t oldest=0;
    for(size_t i=1; i<HTLS_QUIC_MAX_SENT_PACKETS; i++)
    {
        if(context->sent_packets[i].sent_time_us<context->sent_packets[oldest].sent_time_us)
        {
            oldest=i;
        }
    }
    htls_quic_sent_packet_t *packet=&context->sent_packets[oldest];
    if(packet->flags.in_flight)
    {
        if(context->bytes_in_flight>=packet->packet_size)
        {
            context->bytes_in_flight-=packet->packet_size;
        }
        else
        {
            context->bytes_in_flight=0;
        }
    }
    memset(packet,0,sizeof(*packet));
    return packet;
}

static void htls_quic_update_pto_deadline(htls_quic_context_t *context)
{
    bool found=false;
    uint64_t oldest=0;
    for(size_t i=0; i<HTLS_QUIC_MAX_SENT_PACKETS; i++)
    {
        const htls_quic_sent_packet_t *packet=&context->sent_packets[i];
        if(packet->flags.used && packet->flags.in_flight)
        {
            if(!found || (packet->sent_time_us<oldest))
            {
                oldest=packet->sent_time_us;
                found=true;
            }
        }
    }
    if(!found)
    {
        context->pto_deadline_us=0;
        context->pto_count=0;
        return;
    }
    context->pto_deadline_us=oldest+htls_quic_pto_us(context);
}

static void htls_quic_record_sent_packet(htls_quic_context_t *context,uint8_t level,uint64_t packet_number,const uint8_t *payload,size_t payload_length,size_t packet_size)
{
    if((payload==NULL) || (payload_length==0))
    {
        return;
    }
    htls_quic_sent_packet_t *packet=htls_quic_sent_packet_alloc(context);
    memset(packet,0,sizeof(*packet));
    packet->flags.used=true;
    packet->htls_quic_level=level;
    packet->packet_number=packet_number;
    packet->sent_time_us=htls_quic_now_us();
    packet->packet_size=packet_size;
    packet->flags.in_flight=true;
    if(payload_length<=HTLS_QUIC_MAX_RETRANSMIT_PAYLOAD)
    {
        memcpy(packet->htls_quic_payload,payload,payload_length);
        packet->payload_length=payload_length;
        packet->flags.retransmittable=true;
    }
    context->bytes_in_flight+=packet_size;
    htls_quic_update_pto_deadline(context);
}

static uint32_t htls_quic_read_u32(const uint8_t *data)
{
    return ((uint32_t)data[0]<<24)|((uint32_t)data[1]<<16)|((uint32_t)data[2]<<8)|data[3];
}

static void htls_quic_touch(htls_quic_context_t *context);
static void htls_quic_touch_receive(htls_quic_context_t *context);
static void htls_quic_touch_send(htls_quic_context_t *context,bool ack_eliciting);
static bool htls_quic_parse_transport_parameters(htls_quic_context_t *context);
static htls_quic_stream_t *htls_quic_stream_find(htls_quic_context_t *context,uint64_t stream_id);
static void htls_quic_generate_reset_token(htls_quic_context_t *context,uint64_t sequence,uint8_t token[16]);
static void htls_quic_discard_handshake_packets(htls_quic_context_t *context);
static htls_result_t htls_quic_send_frame(htls_quic_context_t *context,uint8_t type,htls_quic_packet_number_space_t space,const htls_quic_frame_t *frame);
static bool htls_quic_crypto_receive(htls_quic_context_t *context,uint8_t level,uint64_t offset,const uint8_t *data,size_t length);
static void htls_quic_crypto_reset(htls_quic_context_t *context,uint8_t level);



static bool htls_quic_hkdf_expand(uint8_t prf_hash,const uint8_t *secret,size_t secret_length,const char *label,uint8_t *output,size_t output_length)
{
    return htls_hkdf_expand_label(false,prf_hash,secret,secret_length,label,NULL,0,output,output_length);
}

static const uint8_t htls_quic_initial_salt[20]=
{
    0x38,0x76,0x2c,0xf7,0xf5,0x59,0x34,0xb3,0x4d,0x17,
    0x9a,0xe6,0xa4,0xc8,0x0c,0xad,0xcc,0xbb,0x7f,0x0a
};

static bool htls_quic_derive_initial_keys(htls_quic_context_t *context,const uint8_t *dcid,size_t dcid_length)
{
    if((context==NULL) || (dcid==NULL) || (dcid_length==0))
    {
        return false;
    }
    uint8_t initial_secret[32];
    uint8_t client_secret[32];
    uint8_t server_secret[32];
    if(!htls_hkdf_extract(HTLS_PRF_SHA256,htls_quic_initial_salt,sizeof(htls_quic_initial_salt),dcid,dcid_length,initial_secret)
            || !htls_quic_hkdf_expand(HTLS_PRF_SHA256,initial_secret,sizeof(initial_secret),"client in",client_secret,sizeof(client_secret))
            || !htls_quic_hkdf_expand(HTLS_PRF_SHA256,initial_secret,sizeof(initial_secret),"server in",server_secret,sizeof(server_secret)))
    {
        return false;
    }
    const uint8_t *write_secret=(context->htls_quic_config.role==HTLS_ROLE_CLIENT)?client_secret:server_secret;
    const uint8_t *read_secret=(context->htls_quic_config.role==HTLS_ROLE_CLIENT)?server_secret:client_secret;
    for(size_t i=0; i<2; i++)
    {
        const uint8_t *secret=(i==0)?write_secret:read_secret;
        uint8_t key[16];
        uint8_t iv[12];
        uint8_t hp[16];
        if(!htls_quic_hkdf_expand(HTLS_PRF_SHA256,secret,sizeof(client_secret),"quic key",key,sizeof(key))
                || !htls_quic_hkdf_expand(HTLS_PRF_SHA256,secret,sizeof(client_secret),"quic iv",iv,sizeof(iv))
                || !htls_quic_hkdf_expand(HTLS_PRF_SHA256,secret,sizeof(client_secret),"quic hp",hp,sizeof(hp)))
        {
            return false;
        }
        if(i==0)
        {
            memcpy(context->write_key[0],key,sizeof(key));
            memcpy(context->write_iv[0],iv,sizeof(iv));
            memcpy(context->write_hp[0],hp,sizeof(hp));
            context->write_key_length[0]=sizeof(key);
            context->flags.initial_write_ready=true;
        }
        else
        {
            memcpy(context->read_key[0],key,sizeof(key));
            memcpy(context->read_iv[0],iv,sizeof(iv));
            memcpy(context->read_hp[0],hp,sizeof(hp));
            context->read_key_length[0]=sizeof(key);
            context->flags.initial_read_ready=true;
        }
    }
    return true;
}

static bool htls_quic_derive_level_keys(htls_quic_context_t *context,uint8_t level,bool write,const uint8_t *secret,size_t secret_length,uint8_t prf_hash,size_t key_length)
{
    if((context==NULL) || (secret==NULL) || (secret_length==0) || (key_length==0) || (key_length>32))
    {
        return false;
    }
    uint8_t key[32];
    uint8_t iv[12];
    uint8_t hp[32];
    if(!htls_quic_hkdf_expand(prf_hash,secret,secret_length,"quic key",key,key_length)
            || !htls_quic_hkdf_expand(prf_hash,secret,secret_length,"quic iv",iv,sizeof(iv))
            || !htls_quic_hkdf_expand(prf_hash,secret,secret_length,"quic hp",hp,key_length))
    {
        return false;
    }
    if(write)
    {
        memcpy(context->write_key[level],key,key_length);
        memcpy(context->write_iv[level],iv,sizeof(iv));
        memcpy(context->write_hp[level],hp,key_length);
        context->write_key_length[level]=key_length;
    }
    else
    {
        memcpy(context->read_key[level],key,key_length);
        memcpy(context->read_iv[level],iv,sizeof(iv));
        memcpy(context->read_hp[level],hp,key_length);
        context->read_key_length[level]=key_length;
    }
    return true;
}

static void htls_quic_refresh_keys(htls_quic_context_t *context)
{
    if((context==NULL) || (context->htls_quic_tls==NULL) || (context->htls_quic_tls->tls13_state==NULL))
    {
        return;
    }
    htls_context_t *tls=context->htls_quic_tls;
    htls_tls13_state_t *state=tls->tls13_state;
    size_t hash_length=tls->tls13_hash_length;
    uint8_t prf_hash=tls->prf_hash;
    size_t key_length=tls->tls13_key_length;
    if((hash_length==0) || (key_length==0))
    {
        return;
    }
    if(state->secret_flags.early_ready)
    {
        if((context->htls_quic_config.role==HTLS_ROLE_CLIENT) && !context->flags.early_write_ready)
        {
            if(htls_quic_derive_level_keys(context,1,true,state->early_traffic_secret,hash_length,prf_hash,key_length))
            {
                context->flags.early_write_ready=true;
            }
        }
        if((context->htls_quic_config.role==HTLS_ROLE_SERVER) && !context->flags.early_read_ready)
        {
            if(htls_quic_derive_level_keys(context,1,false,state->early_traffic_secret,hash_length,prf_hash,key_length))
            {
                context->flags.early_read_ready=true;
            }
        }
    }
    if(state->secret_flags.handshake_ready && !context->flags.handshake_read_ready && !context->flags.handshake_write_ready)
    {
        const uint8_t *write_secret=(context->htls_quic_config.role==HTLS_ROLE_CLIENT)?tls->tls13_client_hs_secret:tls->tls13_server_hs_secret;
        const uint8_t *read_secret=(context->htls_quic_config.role==HTLS_ROLE_CLIENT)?tls->tls13_server_hs_secret:tls->tls13_client_hs_secret;
        if(htls_quic_derive_level_keys(context,2,true,write_secret,hash_length,prf_hash,key_length)
                && htls_quic_derive_level_keys(context,2,false,read_secret,hash_length,prf_hash,key_length))
        {
            context->flags.handshake_write_ready=true;
            context->flags.handshake_read_ready=true;
        }
    }
    if(state->secret_flags.application_ready && !context->flags.app_read_ready && !context->flags.app_write_ready)
    {
        const uint8_t *write_secret=tls->tls13_write_traffic_secret;
        const uint8_t *read_secret=tls->tls13_read_traffic_secret;
        if(htls_quic_derive_level_keys(context,3,true,write_secret,hash_length,prf_hash,key_length)
                && htls_quic_derive_level_keys(context,3,false,read_secret,hash_length,prf_hash,key_length))
        {
            context->flags.app_write_ready=true;
            context->flags.app_read_ready=true;
        }
    }
}

static bool htls_quic_hp_mask_with_key(htls_quic_context_t *context,bool write,uint8_t level,const uint8_t *hp,size_t key_length,const uint8_t sample[16],uint8_t mask[5])
{
    (void)write;
    if((hp==NULL) || (key_length==0))
    {
        return false;
    }
    if((context->htls_quic_tls!=NULL) && (context->htls_quic_tls->suite_info!=NULL)
            && (context->htls_quic_tls->suite_info->htls_tls_protection==HTLS_PROTECTION_CHACHA20_POLY1305) && (level!=0))
    {
        uint8_t zeros[5];
        memset(zeros,0,sizeof(zeros));
        uint32_t counter=(uint32_t)sample[0]|((uint32_t)sample[1]<<8)|((uint32_t)sample[2]<<16)|((uint32_t)sample[3]<<24);
        return hchacha20_crypt(hp,sample+4,counter,sizeof(zeros),zeros,mask)==0;
    }
    haes_key_t key;
    memset(&key,0,sizeof(key));
    if(haes_set_encrypt_key(hp,(int)(key_length*8),&key)!=0)
    {
        return false;
    }
    uint8_t full_mask[16];
    haes_encrypt(sample,full_mask,&key);
    memcpy(mask,full_mask,5);
    memset(&key,0,sizeof(key));
    return true;
}

static bool htls_quic_hp_mask(htls_quic_context_t *context,bool write,uint8_t level,const uint8_t sample[16],uint8_t mask[5])
{
    const uint8_t *hp=write?context->write_hp[level]:context->read_hp[level];
    size_t key_length=write?context->write_key_length[level]:context->read_key_length[level];
    return htls_quic_hp_mask_with_key(context,write,level,hp,key_length,sample,mask);
}

static void htls_quic_packet_nonce(const uint8_t iv[12],uint64_t packet_number,uint8_t nonce[12])
{
    memcpy(nonce,iv,12);
    for(size_t i=0; i<8; i++)
    {
        nonce[4+i]^=(uint8_t)(packet_number>>((7-i)*8));
    }
}

static uint8_t htls_quic_level_packet_type(uint8_t level)
{
    switch(level)
    {
    case 0:
        return HTLS_QUIC_PACKET_INITIAL;
    case 1:
        return HTLS_QUIC_PACKET_ZERO_RTT;
    case 2:
        return HTLS_QUIC_PACKET_HANDSHAKE;
    default:
        return HTLS_QUIC_PACKET_ONE_RTT;
    }
}

static htls_quic_packet_number_space_t htls_quic_level_pn_space(uint8_t level)
{
    if(level==0)
    {
        return HTLS_QUIC_PN_SPACE_INITIAL;
    }
    if(level==2)
    {
        return HTLS_QUIC_PN_SPACE_HANDSHAKE;
    }
    return HTLS_QUIC_PN_SPACE_APPLICATION;
}

static uint8_t htls_quic_retransmit_level(const htls_quic_context_t *context,uint8_t level)
{
    /*
     * RFC 9001 4.5：0-RTT与1-RTT共用Application包号空间。握手完成后
     * 0-RTT密钥不再使用，未确认的0-RTT数据用1-RTT重传。
     */
    if((level==1) && (context!=NULL) && context->flags.app_write_ready)
    {
        return 3;
    }
    return level;
}

static bool htls_quic_packet_protect(htls_quic_context_t *context,uint8_t level,const uint8_t *plaintext,size_t plaintext_length,uint8_t *output,size_t capacity,size_t *output_length)
{
    if((context==NULL) || (output==NULL) || (output_length==NULL))
    {
        return false;
    }
    bool ready=(level==0)?context->flags.initial_write_ready:
               ((level==1)?context->flags.early_write_ready:
                ((level==2)?context->flags.handshake_write_ready:context->flags.app_write_ready));
    if(!ready)
    {
        return false;
    }
    size_t key_length=context->write_key_length[level];
    size_t tag_length=16;
    uint8_t packet_type=htls_quic_level_packet_type(level);
    htls_quic_packet_number_space_t space=htls_quic_level_pn_space(level);
    uint64_t packet_number=context->next_packet_number[space];
    uint8_t pn_length=2;
    htls_quic_packet_header_t header;
    memset(&header,0,sizeof(header));
    header.flags.long_header=(packet_type!=HTLS_QUIC_PACKET_ONE_RTT);
    header.type=packet_type;
    header.version=context->htls_quic_version;
    header.packet_number_length=pn_length;
    header.packet_number=packet_number&0xFFFF;
    header.flags.key_phase=context->flags.write_key_phase;
    if((packet_type==HTLS_QUIC_PACKET_INITIAL) && (context->retry_token_length>0))
    {
        header.token_length=context->retry_token_length;
        memcpy(header.token,context->retry_token,context->retry_token_length);
    }
    header.dcid_length=context->dcid_length;
    memcpy(header.dcid,context->dcid,context->dcid_length);
    if(header.flags.long_header)
    {
        header.scid_length=context->scid_length;
        memcpy(header.scid,context->scid,context->scid_length);
        header.payload_length=plaintext_length+tag_length;
    }
    size_t header_length=0;
    if(!htls_quic_packet_header_encode(output,capacity,&header,&header_length))
    {
        return false;
    }
    {
    }
    size_t pn_offset=header_length-pn_length;
    uint8_t padded_plaintext[HTLS_QUIC_FRAME_BUFFER_SIZE];
    size_t minimum_packet_length=pn_offset+4+16;
    size_t required_plaintext=(minimum_packet_length>header_length+tag_length)?(minimum_packet_length-header_length-tag_length):0;
    if(header.flags.long_header)
    {
        required_plaintext+=4;
    }
    if(level==0)
    {
        size_t target=(size_t)htls_quic_effective_max_datagram_size(context);
        if(target<1200)
        {
            target=1200;
        }
        /* 发送侧缓冲上限1400；配置更大时仅放宽接收/通告能力，不放大发送包。 */
        if(target>sizeof(padded_plaintext))
        {
            target=sizeof(padded_plaintext);
        }
        htls_quic_packet_header_t target_header=header;
        size_t target_header_length=header_length;
        size_t target_pn_offset=pn_offset;
        size_t candidate=0;
        size_t last_candidate=0;
        bool padding=false;
        for(size_t iteration=0; iteration<4; iteration++)
        {
            if(target<=(target_header_length+tag_length))
            {
                padding=false;
                break;
            }
            size_t next_candidate=target-target_header_length-tag_length;
            if(next_candidate<=plaintext_length)
            {
                padding=false;
                break;
            }
            htls_quic_packet_header_t trial=target_header;
            trial.payload_length=next_candidate+tag_length;
            size_t trial_length=0;
            if(!htls_quic_packet_header_encode(output,capacity,&trial,&trial_length))
            {
                return false;
            }
            bool stable=(trial_length==target_header_length) && (iteration>0) && (next_candidate==last_candidate);
            target_header=trial;
            target_header_length=trial_length;
            target_pn_offset=trial_length-pn_length;
            last_candidate=next_candidate;
            candidate=next_candidate;
            padding=true;
            if(stable)
            {
                break;
            }
        }
        if(padding && (candidate>required_plaintext))
        {
            header=target_header;
            header_length=target_header_length;
            pn_offset=target_pn_offset;
            required_plaintext=candidate;
        }
    }
    if(required_plaintext>plaintext_length)
    {
        if(required_plaintext>sizeof(padded_plaintext))
        {
            return false;
        }
        memcpy(padded_plaintext,plaintext,plaintext_length);
        memset(padded_plaintext+plaintext_length,0,required_plaintext-plaintext_length);
        plaintext=padded_plaintext;
        plaintext_length=required_plaintext;
        header.payload_length=plaintext_length+tag_length;
        if(!htls_quic_packet_header_encode(output,capacity,&header,&header_length))
        {
            return false;
        }
        pn_offset=header_length-pn_length;
    }
    if((header_length+plaintext_length+tag_length)>capacity)
    {
        return false;
    }
    uint8_t nonce[12];
    htls_quic_packet_nonce(context->write_iv[level],packet_number,nonce);
    uint8_t *ciphertext=output+header_length;
    if((level==0) || (context->htls_quic_tls==NULL) || (context->htls_quic_tls->suite_info==NULL)
            || (context->htls_quic_tls->suite_info->htls_tls_protection==HTLS_PROTECTION_GCM))
    {
        htls_protection_state_t protection;
        memset(&protection,0,sizeof(protection));
        if(haes_gcm_set_key(&protection.gcm.htls_tls_write,context->write_key[level],(int)(key_length*8))!=0)
        {
            return false;
        }
        if(!haes_gcm_encrypt(&protection.gcm.htls_tls_write,nonce,sizeof(nonce),output,header_length,plaintext,plaintext_length,ciphertext,ciphertext+plaintext_length))
        {
            return false;
        }
    }
    else if(context->htls_quic_tls->suite_info->htls_tls_protection==HTLS_PROTECTION_CHACHA20_POLY1305)
    {
        if(!hchacha20_poly1305_encrypt(context->write_key[level],nonce,output,header_length,plaintext,plaintext_length,ciphertext,ciphertext+plaintext_length))
        {
            return false;
        }
    }
    else
    {
        return false;
    }
    uint8_t mask[5];
    if(!htls_quic_hp_mask(context,true,level,output+pn_offset+4,mask))
    {
        return false;
    }
    output[0]^=(uint8_t)(mask[0]&(header.flags.long_header?0x0F:0x1F));
    for(size_t i=0; i<pn_length; i++)
    {
        output[pn_offset+i]^=mask[1+i];
    }
    context->next_packet_number[space]=packet_number+1;
    *output_length=header_length+plaintext_length+tag_length;
    return true;
}

static bool htls_quic_try_unprotect_with_keys(htls_quic_context_t *context,uint8_t *packet,size_t packet_length,
        size_t short_dcid_length,bool long_header,size_t pn_offset,uint8_t level,
        const uint8_t *key,size_t key_length,const uint8_t *iv,const uint8_t *hp,
        htls_quic_packet_header_t *header,const uint8_t **plaintext,size_t *plaintext_length)
{
    if((context==NULL) || (packet==NULL) || (key==NULL) || (iv==NULL) || (hp==NULL)
            || (key_length==0) || (key_length>32))
    {
        return false;
    }
    uint8_t mask[5];
    if(!htls_quic_hp_mask_with_key(context,false,level,hp,key_length,packet+pn_offset+4,mask))
    {
        return false;
    }
    uint8_t header_copy[384];
    if((pn_offset+4)>sizeof(header_copy))
    {
        return false;
    }
    memcpy(header_copy,packet,pn_offset);
    header_copy[0]^=(uint8_t)(mask[0]&(long_header?0x0F:0x1F));
    if((header_copy[0]&(long_header?0x0C:0x18))!=0)
    {
        return false;
    }
    uint8_t pn_length=(uint8_t)((header_copy[0]&0x03)+1);
    if((pn_offset+pn_length)>sizeof(header_copy) || ((pn_offset+pn_length)>packet_length))
    {
        return false;
    }
    memcpy(header_copy+pn_offset,packet+pn_offset,pn_length);
    for(size_t i=0; i<pn_length; i++)
    {
        header_copy[pn_offset+i]^=mask[1+i];
    }
    if(!htls_quic_packet_header_decode(header_copy,packet_length,short_dcid_length,header))
    {
        return false;
    }
    size_t header_length=pn_offset+pn_length;
    size_t cipher_length=packet_length-header_length;
    size_t tag_length=16;
    if(cipher_length<tag_length)
    {
        return false;
    }
    htls_quic_packet_number_space_t space=htls_quic_level_pn_space(level);
    uint64_t packet_number=0;
    for(size_t i=0; i<pn_length; i++)
    {
        packet_number=(packet_number<<8)|header_copy[pn_offset+i];
    }
    packet_number=htls_quic_packet_number_decode(context->largest_received[space],packet_number,pn_length);
    uint8_t nonce[12];
    htls_quic_packet_nonce(iv,packet_number,nonce);
    uint8_t *output=packet+header_length;
    if((level==0) || (context->htls_quic_tls==NULL) || (context->htls_quic_tls->suite_info==NULL)
            || (context->htls_quic_tls->suite_info->htls_tls_protection==HTLS_PROTECTION_GCM))
    {
        htls_protection_state_t protection;
        memset(&protection,0,sizeof(protection));
        if(haes_gcm_set_key(&protection.gcm.htls_tls_read,key,(int)(key_length*8))!=0)
        {
            return false;
        }
        if(!haes_gcm_decrypt(&protection.gcm.htls_tls_read,nonce,sizeof(nonce),header_copy,header_length,packet+header_length,cipher_length-tag_length,packet+header_length+cipher_length-tag_length,output))
        {
            return false;
        }
    }
    else if(context->htls_quic_tls->suite_info->htls_tls_protection==HTLS_PROTECTION_CHACHA20_POLY1305)
    {
        if(!hchacha20_poly1305_decrypt(key,nonce,header_copy,header_length,packet+header_length,cipher_length-tag_length,packet+header_length+cipher_length-tag_length,output))
        {
            return false;
        }
    }
    else
    {
        return false;
    }
    header->packet_number=packet_number;
    *plaintext=output;
    *plaintext_length=cipher_length-tag_length;
    return true;
}

static bool htls_quic_packet_unprotect(htls_quic_context_t *context,uint8_t *packet,size_t packet_length,size_t short_dcid_length,htls_quic_packet_header_t *header,const uint8_t **plaintext,size_t *plaintext_length)
{
    if((context==NULL) || (packet==NULL) || (header==NULL) || (plaintext==NULL) || (plaintext_length==NULL) || (packet_length<1))
    {
        return false;
    }
    uint8_t first=packet[0];
    bool long_header=((first&0x80)!=0);
    uint8_t packet_type=0;
    size_t offset=1;
    size_t payload_field=0;
    size_t pn_offset=0;
    if(long_header)
    {
        if((offset+4)>packet_length)
        {
            return false;
        }
        uint32_t version=htls_quic_read_u32(packet+offset);
        offset+=4;
        if(version==0)
        {
            return false;
        }
        packet_type=(uint8_t)((first>>4)&0x03);
        if((offset+1)>packet_length)
        {
            return false;
        }
        size_t dcid_length=packet[offset++];
        if((offset+dcid_length+1)>packet_length)
        {
            return false;
        }
        offset+=dcid_length;
        size_t scid_length=packet[offset++];
        if((offset+scid_length)>packet_length)
        {
            return false;
        }
        offset+=scid_length;
        if(packet_type==HTLS_QUIC_PACKET_RETRY)
        {
            return false;
        }
        if(packet_type==HTLS_QUIC_PACKET_INITIAL)
        {
            uint64_t token_length=0;
            size_t token_consumed=0;
            if(!htls_quic_varint_decode(packet+offset,packet_length-offset,&token_length,&token_consumed))
            {
                return false;
            }
            offset+=token_consumed;
            if((offset+token_length)>packet_length)
            {
                return false;
            }
            offset+=(size_t)token_length;
        }
        size_t length_consumed=0;
        uint64_t length_value=0;
        if(!htls_quic_varint_decode(packet+offset,packet_length-offset,&length_value,&length_consumed))
        {
            return false;
        }
        offset+=length_consumed;
        pn_offset=offset;
        payload_field=(size_t)length_value;
        if((pn_offset+payload_field)>packet_length)
        {
            return false;
        }
        packet_length=pn_offset+payload_field;
    }
    else
    {
        packet_type=HTLS_QUIC_PACKET_ONE_RTT;
        if((offset+short_dcid_length)>packet_length)
        {
            return false;
        }
        offset+=short_dcid_length;
        pn_offset=offset;
        payload_field=packet_length-pn_offset;
    }
    if((pn_offset+4+16)>packet_length)
    {
        return false;
    }
    uint8_t level=(packet_type==HTLS_QUIC_PACKET_INITIAL)?0:
                  ((packet_type==HTLS_QUIC_PACKET_ZERO_RTT)?1:
                   ((packet_type==HTLS_QUIC_PACKET_HANDSHAKE)?2:3));
    if(level==0)
    {
        size_t dcid_length=packet[5];
        if(!context->flags.initial_read_ready)
        {
            if(!htls_quic_derive_initial_keys(context,packet+6,dcid_length))
            {
                return false;
            }
        }
    }
    bool ready=(level==0)?context->flags.initial_read_ready:
               ((level==1)?context->flags.early_read_ready:
                ((level==2)?context->flags.handshake_read_ready:context->flags.app_read_ready));
    if(!ready)
    {
        return false;
    }
    if(level!=3)
    {
        return htls_quic_try_unprotect_with_keys(context,packet,packet_length,short_dcid_length,long_header,pn_offset,level,
                                                context->read_key[level],context->read_key_length[level],
                                                context->read_iv[level],context->read_hp[level],header,plaintext,plaintext_length);
    }
    uint8_t packet_copy[2048];
    if(packet_length>sizeof(packet_copy))
    {
        return false;
    }
    /* 先尝试当前密钥。 */
    memcpy(packet_copy,packet,packet_length);
    if(htls_quic_try_unprotect_with_keys(context,packet_copy,packet_length,short_dcid_length,long_header,pn_offset,level,
                                         context->read_key[3],context->read_key_length[3],
                                         context->read_iv[3],context->read_hp[3],header,plaintext,plaintext_length))
    {
        size_t header_length=header->header_length;
        memcpy(packet+header_length,*plaintext,*plaintext_length);
        *plaintext=packet+header_length;
        return true;
    }
    /* 再尝试上一代密钥（乱序旧Key Phase包）。 */
    if(context->flags.read_key_prev_valid)
    {
        memcpy(packet_copy,packet,packet_length);
        if(htls_quic_try_unprotect_with_keys(context,packet_copy,packet_length,short_dcid_length,long_header,pn_offset,level,
                                             context->read_key_prev,context->read_key_length_prev,
                                             context->read_iv_prev,context->read_hp_prev,header,plaintext,plaintext_length))
        {
            size_t header_length=header->header_length;
            memcpy(packet+header_length,*plaintext,*plaintext_length);
            *plaintext=packet+header_length;
            return true;
        }
    }
    /* 最后尝试从当前读密钥派生下一代密钥（对端主动Key Phase更新）。 */
    {
        htls_context_t *tls=context->htls_quic_tls;
        size_t hash_length=(tls!=NULL)?tls->tls13_hash_length:0;
        size_t key_length=(tls!=NULL)?tls->tls13_key_length:0;
        uint8_t next_secret[HTLS_MAX_HASH_LENGTH];
        uint8_t next_key[32];
        uint8_t next_iv[12];
        if((tls!=NULL) && (hash_length>0) && (hash_length<=sizeof(next_secret)) && (key_length>0) && (key_length<=sizeof(next_key))
                && htls_hkdf_expand_label(false,tls->prf_hash,tls->tls13_read_traffic_secret,hash_length,"quic ku",NULL,0,next_secret,hash_length)
                && htls_quic_hkdf_expand(tls->prf_hash,next_secret,hash_length,"quic key",next_key,key_length)
                && htls_quic_hkdf_expand(tls->prf_hash,next_secret,hash_length,"quic iv",next_iv,sizeof(next_iv)))
        {
            memcpy(packet_copy,packet,packet_length);
            if(htls_quic_try_unprotect_with_keys(context,packet_copy,packet_length,short_dcid_length,long_header,pn_offset,level,
                                                 next_key,key_length,next_iv,context->read_hp[3],header,plaintext,plaintext_length))
            {
                /* 提交下一代读密钥；HP密钥不更新。 */
                memcpy(context->read_key_prev,context->read_key[3],context->read_key_length[3]);
                memcpy(context->read_iv_prev,context->read_iv[3],sizeof(context->read_iv_prev));
                memcpy(context->read_hp_prev,context->read_hp[3],context->read_key_length[3]);
                context->read_key_length_prev=context->read_key_length[3];
                context->flags.read_key_phase_prev=context->flags.read_key_phase;
                context->flags.read_key_prev_valid=true;
                memcpy(context->read_key[3],next_key,key_length);
                memcpy(context->read_iv[3],next_iv,sizeof(next_iv));
                context->read_key_length[3]=key_length;
                context->flags.read_key_phase=!context->flags.read_key_phase;
                memcpy(tls->tls13_read_traffic_secret,next_secret,hash_length);
                tls->tls13_read_generation++;
                context->read_key_update_generation++;
                /* 响应方也应推进写密钥，使双方进入同一Key Phase。 */
                if(context->write_key_update_generation<context->read_key_update_generation)
                {
                    uint8_t write_secret[HTLS_MAX_HASH_LENGTH];
                    uint8_t write_key[32];
                    uint8_t write_iv[12];
                    if((hash_length<=sizeof(write_secret)) && (key_length<=sizeof(write_key))
                            && htls_hkdf_expand_label(false,tls->prf_hash,tls->tls13_write_traffic_secret,hash_length,"quic ku",NULL,0,write_secret,hash_length)
                            && htls_quic_hkdf_expand(tls->prf_hash,write_secret,hash_length,"quic key",write_key,key_length)
                            && htls_quic_hkdf_expand(tls->prf_hash,write_secret,hash_length,"quic iv",write_iv,sizeof(write_iv)))
                    {
                        memcpy(context->write_key[3],write_key,key_length);
                        memcpy(context->write_iv[3],write_iv,sizeof(write_iv));
                        context->write_key_length[3]=key_length;
                        context->flags.write_key_phase=!context->flags.write_key_phase;
                        memcpy(tls->tls13_write_traffic_secret,write_secret,hash_length);
                        tls->tls13_write_generation++;
                        context->write_key_update_generation=context->read_key_update_generation;
                        context->write_key_phase_lowest_pn=context->next_packet_number[HTLS_QUIC_PN_SPACE_APPLICATION];
                        context->flags.write_key_phase_lowest_valid=true;
                    }
                    memset(write_secret,0,sizeof(write_secret));
                    memset(write_key,0,sizeof(write_key));
                    memset(write_iv,0,sizeof(write_iv));
                }
                size_t header_length=header->header_length;
                memcpy(packet+header_length,*plaintext,*plaintext_length);
                *plaintext=packet+header_length;
                htls_ops_emit_key_update(tls,true,false);
                memset(next_secret,0,sizeof(next_secret));
                memset(next_key,0,sizeof(next_key));
                memset(next_iv,0,sizeof(next_iv));
                return true;
            }
        }
        memset(next_secret,0,sizeof(next_secret));
        memset(next_key,0,sizeof(next_key));
        memset(next_iv,0,sizeof(next_iv));
    }
    return false;
}


static void htls_quic_write_u32(uint8_t *data,uint32_t value)
{
    data[0]=(uint8_t)(value>>24);
    data[1]=(uint8_t)(value>>16);
    data[2]=(uint8_t)(value>>8);
    data[3]=(uint8_t)value;
}

size_t htls_quic_varint_size(uint64_t value)
{
    if(value<64)
    {
        return 1;
    }
    if(value<16384)
    {
        return 2;
    }
    if(value<1073741824ULL)
    {
        return 4;
    }
    if(value<=HTLS_QUIC_VARINT_MAX)
    {
        return 8;
    }
    return 0;
}

bool htls_quic_varint_encode(uint8_t *output,size_t capacity,uint64_t value,size_t *written)
{
    size_t length=htls_quic_varint_size(value);
    if((output==NULL) || (written==NULL) || (length==0) || (capacity<length))
    {
        return false;
    }
    for(size_t i=0; i<length; i++)
    {
        output[length-1-i]=(uint8_t)(value>>(i*8));
    }
    output[0]|=(uint8_t)((length==1)?0x00:((length==2)?0x40:((length==4)?0x80:0xC0)));
    *written=length;
    return true;
}

bool htls_quic_varint_decode(const uint8_t *data,size_t length,uint64_t *value,size_t *consumed)
{
    if((data==NULL) || (value==NULL) || (consumed==NULL) || (length==0))
    {
        return false;
    }
    size_t varint_length=(size_t)1<<(data[0]>>6);
    if(length<varint_length)
    {
        return false;
    }
    uint64_t result=(uint64_t)(data[0]&0x3F);
    for(size_t i=1; i<varint_length; i++)
    {
        result=(result<<8)|data[i];
    }
    *value=result;
    *consumed=varint_length;
    return true;
}

bool htls_quic_packet_number_encode(uint64_t packet_number,uint8_t packet_number_length,uint8_t *output,size_t capacity,size_t *written)
{
    if((output==NULL) || (written==NULL) || (packet_number_length<1) || (packet_number_length>4)
            || (capacity<packet_number_length))
    {
        return false;
    }
    for(size_t i=0; i<packet_number_length; i++)
    {
        output[packet_number_length-1-i]=(uint8_t)(packet_number>>(i*8));
    }
    *written=packet_number_length;
    return true;
}

uint64_t htls_quic_packet_number_decode(uint64_t largest_received,uint64_t truncated,uint8_t packet_number_length)
{
    if((packet_number_length<1) || (packet_number_length>4))
    {
        return truncated;
    }
    uint64_t packet_number_window=UINT64_C(1)<<(packet_number_length*8);
    uint64_t packet_number_half_window=packet_number_window/2;
    uint64_t packet_number_mask=packet_number_window-1;
    uint64_t expected=largest_received+1;
    uint64_t result=(expected&(~packet_number_mask))|(truncated&packet_number_mask);
    if((result+packet_number_half_window)<=expected)
    {
        result+=packet_number_window;
    }
    else if((result>expected) && ((result-expected)>=packet_number_half_window))
    {
        if(result>=packet_number_window)
        {
            result-=packet_number_window;
        }
    }
    return result;
}

static size_t htls_quic_header_type_bits(uint8_t type)
{
    switch(type)
    {
    case HTLS_QUIC_PACKET_INITIAL:
        return 0xC0;
    case HTLS_QUIC_PACKET_ZERO_RTT:
        return 0xD0;
    case HTLS_QUIC_PACKET_HANDSHAKE:
        return 0xE0;
    case HTLS_QUIC_PACKET_RETRY:
        return 0xF0;
    default:
        return 0;
    }
}

bool htls_quic_packet_header_encode(uint8_t *output,size_t capacity,const htls_quic_packet_header_t *header,size_t *written)
{
    if((output==NULL) || (header==NULL) || (written==NULL)
            || (header->dcid_length>HTLS_QUIC_MAX_CID_LENGTH)
            || (header->scid_length>HTLS_QUIC_MAX_CID_LENGTH)
            || (header->token_length>HTLS_QUIC_MAX_TOKEN_LENGTH))
    {
        return false;
    }
    if((header->type!=HTLS_QUIC_PACKET_RETRY) && (header->type!=HTLS_QUIC_PACKET_VERSION_NEGOTIATION)
            && ((header->packet_number_length<1) || (header->packet_number_length>4)))
    {
        return false;
    }
    size_t offset=0;
    if(!header->flags.long_header)
    {
        if(capacity<(1+header->dcid_length+header->packet_number_length))
        {
            return false;
        }
        output[offset++]=(uint8_t)(0x40|(header->flags.key_phase?0x04:0x00)|(header->packet_number_length-1));
        memcpy(output+offset,header->dcid,header->dcid_length);
        offset+=header->dcid_length;
        size_t pn_length=0;
        if(!htls_quic_packet_number_encode(header->packet_number,header->packet_number_length,output+offset,capacity-offset,&pn_length))
        {
            return false;
        }
        offset+=pn_length;
        *written=offset;
        return true;
    }
    if(header->type==HTLS_QUIC_PACKET_VERSION_NEGOTIATION)
    {
        if(capacity<(1+4+1+header->dcid_length+1+header->scid_length+4*header->supported_version_count))
        {
            return false;
        }
        output[offset++]=0x80;
        htls_quic_write_u32(output+offset,0);
        offset+=4;
        output[offset++]=(uint8_t)header->dcid_length;
        memcpy(output+offset,header->dcid,header->dcid_length);
        offset+=header->dcid_length;
        output[offset++]=(uint8_t)header->scid_length;
        memcpy(output+offset,header->scid,header->scid_length);
        offset+=header->scid_length;
        for(size_t i=0; i<header->supported_version_count; i++)
        {
            htls_quic_write_u32(output+offset,header->supported_versions[i]);
            offset+=4;
        }
        *written=offset;
        return true;
    }
    size_t type_bits=htls_quic_header_type_bits(header->type);
    if(type_bits==0)
    {
        return false;
    }
    if(header->type==HTLS_QUIC_PACKET_RETRY)
    {
        if(capacity<(1+4+1+header->dcid_length+1+header->scid_length+header->token_length))
        {
            return false;
        }
        output[offset++]=(uint8_t)type_bits;
        htls_quic_write_u32(output+offset,header->version);
        offset+=4;
        output[offset++]=(uint8_t)header->dcid_length;
        memcpy(output+offset,header->dcid,header->dcid_length);
        offset+=header->dcid_length;
        output[offset++]=(uint8_t)header->scid_length;
        memcpy(output+offset,header->scid,header->scid_length);
        offset+=header->scid_length;
        memcpy(output+offset,header->token,header->token_length);
        offset+=header->token_length;
        *written=offset;
        return true;
    }
    size_t token_field=0;
    if(header->type==HTLS_QUIC_PACKET_INITIAL)
    {
        token_field=htls_quic_varint_size(header->token_length)+header->token_length;
    }
    size_t length_field=htls_quic_varint_size(header->packet_number_length+header->payload_length);
    size_t total=1+4+1+header->dcid_length+1+header->scid_length+token_field+length_field+header->packet_number_length;
    if(capacity<total)
    {
        return false;
    }
    output[offset++]=(uint8_t)(type_bits|(header->packet_number_length-1));
    htls_quic_write_u32(output+offset,header->version);
    offset+=4;
    output[offset++]=(uint8_t)header->dcid_length;
    memcpy(output+offset,header->dcid,header->dcid_length);
    offset+=header->dcid_length;
    output[offset++]=(uint8_t)header->scid_length;
    memcpy(output+offset,header->scid,header->scid_length);
    offset+=header->scid_length;
    if(header->type==HTLS_QUIC_PACKET_INITIAL)
    {
        size_t token_length=0;
        if(!htls_quic_varint_encode(output+offset,capacity-offset,header->token_length,&token_length))
        {
            return false;
        }
        offset+=token_length;
        memcpy(output+offset,header->token,header->token_length);
        offset+=header->token_length;
    }
    size_t length_length=0;
    if(!htls_quic_varint_encode(output+offset,capacity-offset,header->packet_number_length+header->payload_length,&length_length))
    {
        return false;
    }
    offset+=length_length;
    size_t pn_length=0;
    if(!htls_quic_packet_number_encode(header->packet_number,header->packet_number_length,output+offset,capacity-offset,&pn_length))
    {
        return false;
    }
    offset+=pn_length;
    *written=offset;
    return true;
}

bool htls_quic_packet_header_decode(const uint8_t *data,size_t length,size_t short_dcid_length,htls_quic_packet_header_t *header)
{
    if((data==NULL) || (header==NULL) || (length<1))
    {
        return false;
    }
    memset(header,0,sizeof(*header));
    size_t offset=0;
    uint8_t first=data[offset++];
    header->flags.long_header=((first&0x80)!=0);
    header->packet_number_length=(uint8_t)((first&0x03)+1);
    if(!header->flags.long_header)
    {
        if((first&0x40)==0)
        {
            return false;
        }
        header->type=HTLS_QUIC_PACKET_ONE_RTT;
        header->version=0;
        header->flags.key_phase=((first&0x04)!=0);
        if((short_dcid_length>HTLS_QUIC_MAX_CID_LENGTH) || ((offset+short_dcid_length+header->packet_number_length)>length))
        {
            return false;
        }
        header->dcid_length=short_dcid_length;
        memcpy(header->dcid,data+offset,short_dcid_length);
        offset+=short_dcid_length;
        header->packet_number=0;
        for(size_t i=0; i<header->packet_number_length; i++)
        {
            header->packet_number=(header->packet_number<<8)|data[offset+i];
        }
        offset+=header->packet_number_length;
        header->header_length=offset;
        header->payload_length=length-offset;
        return true;
    }
    if((offset+4)>length)
    {
        return false;
    }
    header->version=htls_quic_read_u32(data+offset);
    offset+=4;
    if(header->version==0)
    {
        header->type=HTLS_QUIC_PACKET_VERSION_NEGOTIATION;
        if((offset+1)>length)
        {
            return false;
        }
        header->dcid_length=data[offset++];
        if((header->dcid_length>HTLS_QUIC_MAX_CID_LENGTH) || ((offset+header->dcid_length+1)>length))
        {
            return false;
        }
        memcpy(header->dcid,data+offset,header->dcid_length);
        offset+=header->dcid_length;
        header->scid_length=data[offset++];
        if((header->scid_length>HTLS_QUIC_MAX_CID_LENGTH) || ((offset+header->scid_length)>length))
        {
            return false;
        }
        memcpy(header->scid,data+offset,header->scid_length);
        offset+=header->scid_length;
        while((offset+4)<=length)
        {
            if(header->supported_version_count<sizeof(header->supported_versions)/sizeof(header->supported_versions[0]))
            {
                header->supported_versions[header->supported_version_count++]=htls_quic_read_u32(data+offset);
            }
            offset+=4;
        }
        header->header_length=offset;
        header->payload_length=0;
        return (offset==length) && (header->supported_version_count>0);
    }
    if((first&0x40)==0)
    {
        return false;
    }
    header->type=(uint8_t)((first>>4)&0x03);
    if((offset+1)>length)
    {
        return false;
    }
    header->dcid_length=data[offset++];
    if((header->dcid_length>HTLS_QUIC_MAX_CID_LENGTH) || ((offset+header->dcid_length+1)>length))
    {
        return false;
    }
    memcpy(header->dcid,data+offset,header->dcid_length);
    offset+=header->dcid_length;
    header->scid_length=data[offset++];
    if((header->scid_length>HTLS_QUIC_MAX_CID_LENGTH) || ((offset+header->scid_length)>length))
    {
        return false;
    }
    memcpy(header->scid,data+offset,header->scid_length);
    offset+=header->scid_length;
    if(header->type==HTLS_QUIC_PACKET_RETRY)
    {
        header->token_length=length-offset;
        if(header->token_length>HTLS_QUIC_MAX_TOKEN_LENGTH)
        {
            return false;
        }
        memcpy(header->token,data+offset,header->token_length);
        offset+=header->token_length;
        header->header_length=offset;
        header->payload_length=0;
        return true;
    }
    if(header->type==HTLS_QUIC_PACKET_INITIAL)
    {
        size_t token_length=0;
        uint64_t token_value=0;
        if(!htls_quic_varint_decode(data+offset,length-offset,&token_value,&token_length) || (token_value>HTLS_QUIC_MAX_TOKEN_LENGTH))
        {
            return false;
        }
        offset+=token_length;
        if((offset+token_value)>length)
        {
            return false;
        }
        header->token_length=(size_t)token_value;
        memcpy(header->token,data+offset,header->token_length);
        offset+=header->token_length;
    }
    uint64_t payload_field=0;
    size_t length_length=0;
    if(!htls_quic_varint_decode(data+offset,length-offset,&payload_field,&length_length))
    {
        return false;
    }
    offset+=length_length;
    if((payload_field<header->packet_number_length) || (payload_field>0xFFFFFF))
    {
        return false;
    }
    header->payload_length=(size_t)payload_field-header->packet_number_length;
    if((offset+payload_field)>length)
    {
        return false;
    }
    header->packet_number=0;
    for(size_t i=0; i<header->packet_number_length; i++)
    {
        header->packet_number=(header->packet_number<<8)|data[offset+i];
    }
    offset+=header->packet_number_length;
    header->header_length=offset;
    switch(header->type)
    {
    case 0:
        header->type=HTLS_QUIC_PACKET_INITIAL;
        break;
    case 1:
        header->type=HTLS_QUIC_PACKET_ZERO_RTT;
        break;
    case 2:
        header->type=HTLS_QUIC_PACKET_HANDSHAKE;
        break;
    default:
        return false;
    }
    return true;
}

static bool htls_quic_frame_put_varint(uint8_t *output,size_t capacity,size_t *offset,uint64_t value)
{
    size_t written=0;
    if(!htls_quic_varint_encode(output+*offset,capacity-*offset,value,&written))
    {
        return false;
    }
    *offset+=written;
    return true;
}

static bool htls_quic_frame_get_varint(const uint8_t *data,size_t length,size_t *offset,uint64_t *value)
{
    size_t consumed=0;
    if(!htls_quic_varint_decode(data+*offset,length-*offset,value,&consumed))
    {
        return false;
    }
    *offset+=consumed;
    return true;
}

bool htls_quic_frame_encode(uint8_t *output,size_t capacity,const htls_quic_frame_t *frame,size_t *written)
{
    if((output==NULL) || (frame==NULL) || (written==NULL))
    {
        return false;
    }
    size_t offset=0;
    uint8_t type=frame->type;
    if(!htls_quic_frame_put_varint(output,capacity,&offset,type))
    {
        return false;
    }
    switch(type)
    {
    case HTLS_QUIC_FRAME_PADDING:
    {
        uint64_t padding=frame->u.padding.length;
        if(padding==0)
        {
            padding=1;
        }
        if(((uint64_t)(capacity-offset))<(padding-1))
        {
            return false;
        }
        memset(output+offset,0,(size_t)(padding-1));
        offset+=(size_t)(padding-1);
        break;
    }
    case HTLS_QUIC_FRAME_PING:
    case HTLS_QUIC_FRAME_HANDSHAKE_DONE:
        break;
    case HTLS_QUIC_FRAME_ACK:
    case HTLS_QUIC_FRAME_ACK_ECN:
    {
        if((frame->u.ack.range_count>HTLS_QUIC_MAX_ACK_RANGES)
                || !htls_quic_frame_put_varint(output,capacity,&offset,frame->u.ack.largest_acked)
                || !htls_quic_frame_put_varint(output,capacity,&offset,frame->u.ack.ack_delay)
                || !htls_quic_frame_put_varint(output,capacity,&offset,frame->u.ack.range_count)
                || !htls_quic_frame_put_varint(output,capacity,&offset,frame->u.ack.first_range))
        {
            return false;
        }
        for(size_t i=0; i<frame->u.ack.range_count; i++)
        {
            if(!htls_quic_frame_put_varint(output,capacity,&offset,frame->u.ack.ranges[i].gap)
                    || !htls_quic_frame_put_varint(output,capacity,&offset,frame->u.ack.ranges[i].length))
            {
                return false;
            }
        }
        if((type==HTLS_QUIC_FRAME_ACK_ECN)
                && (!htls_quic_frame_put_varint(output,capacity,&offset,frame->u.ack.ect0)
                    || !htls_quic_frame_put_varint(output,capacity,&offset,frame->u.ack.ect1)
                    || !htls_quic_frame_put_varint(output,capacity,&offset,frame->u.ack.ce)))
        {
            return false;
        }
        break;
    }
    case HTLS_QUIC_FRAME_RESET_STREAM:
        if(!htls_quic_frame_put_varint(output,capacity,&offset,frame->u.reset_stream.stream_id)
                || !htls_quic_frame_put_varint(output,capacity,&offset,frame->u.reset_stream.error_code)
                || !htls_quic_frame_put_varint(output,capacity,&offset,frame->u.reset_stream.final_size))
        {
            return false;
        }
        break;
    case HTLS_QUIC_FRAME_STOP_SENDING:
        if(!htls_quic_frame_put_varint(output,capacity,&offset,frame->u.stop_sending.stream_id)
                || !htls_quic_frame_put_varint(output,capacity,&offset,frame->u.stop_sending.error_code))
        {
            return false;
        }
        break;
    case HTLS_QUIC_FRAME_CRYPTO:
        if(!htls_quic_frame_put_varint(output,capacity,&offset,frame->u.crypto.offset)
                || !htls_quic_frame_put_varint(output,capacity,&offset,frame->u.crypto.length)
                || ((offset+frame->u.crypto.length)>capacity))
        {
            return false;
        }
        if(frame->u.crypto.length>0)
        {
            memcpy(output+offset,frame->u.crypto.data,frame->u.crypto.length);
        }
        offset+=frame->u.crypto.length;
        break;
    case HTLS_QUIC_FRAME_NEW_TOKEN:
        if(!htls_quic_frame_put_varint(output,capacity,&offset,frame->u.new_token.length)
                || ((offset+frame->u.new_token.length)>capacity))
        {
            return false;
        }
        if(frame->u.new_token.length>0)
        {
            memcpy(output+offset,frame->u.new_token.token,frame->u.new_token.length);
        }
        offset+=frame->u.new_token.length;
        break;
    case HTLS_QUIC_FRAME_STREAM:
    case (HTLS_QUIC_FRAME_STREAM+1):
    case (HTLS_QUIC_FRAME_STREAM+2):
    case (HTLS_QUIC_FRAME_STREAM+3):
    case (HTLS_QUIC_FRAME_STREAM+4):
    case (HTLS_QUIC_FRAME_STREAM+5):
    case (HTLS_QUIC_FRAME_STREAM+6):
    case (HTLS_QUIC_FRAME_STREAM+7):
        if(!htls_quic_frame_put_varint(output,capacity,&offset,frame->u.stream.stream_id))
        {
            return false;
        }
        if((type&0x04)!=0)
        {
            if(!htls_quic_frame_put_varint(output,capacity,&offset,frame->u.stream.offset))
            {
                return false;
            }
        }
        if((type&0x02)!=0)
        {
            if(!htls_quic_frame_put_varint(output,capacity,&offset,frame->u.stream.length))
            {
                return false;
            }
        }
        if((offset+frame->u.stream.length)>capacity)
        {
            return false;
        }
        if(frame->u.stream.length>0)
        {
            memcpy(output+offset,frame->u.stream.data,frame->u.stream.length);
        }
        offset+=frame->u.stream.length;
        break;
    case HTLS_QUIC_FRAME_MAX_DATA:
    case HTLS_QUIC_FRAME_DATA_BLOCKED:
        if(!htls_quic_frame_put_varint(output,capacity,&offset,frame->u.max_data.maximum))
        {
            return false;
        }
        break;
    case HTLS_QUIC_FRAME_MAX_STREAM_DATA:
    case HTLS_QUIC_FRAME_STREAM_DATA_BLOCKED:
        if(!htls_quic_frame_put_varint(output,capacity,&offset,frame->u.max_stream_data.stream_id)
                || !htls_quic_frame_put_varint(output,capacity,&offset,frame->u.max_stream_data.maximum))
        {
            return false;
        }
        break;
    case HTLS_QUIC_FRAME_MAX_STREAMS_BIDI:
    case HTLS_QUIC_FRAME_MAX_STREAMS_UNI:
    case HTLS_QUIC_FRAME_STREAMS_BLOCKED_BIDI:
    case HTLS_QUIC_FRAME_STREAMS_BLOCKED_UNI:
        if(!htls_quic_frame_put_varint(output,capacity,&offset,frame->u.max_streams.maximum))
        {
            return false;
        }
        break;
    case HTLS_QUIC_FRAME_NEW_CONNECTION_ID:
        if((frame->u.new_connection_id.cid_length>HTLS_QUIC_MAX_CID_LENGTH)
                || !htls_quic_frame_put_varint(output,capacity,&offset,frame->u.new_connection_id.sequence)
                || !htls_quic_frame_put_varint(output,capacity,&offset,frame->u.new_connection_id.retire_prior_to)
                || ((offset+1+frame->u.new_connection_id.cid_length+16)>capacity))
        {
            return false;
        }
        output[offset++]=(uint8_t)frame->u.new_connection_id.cid_length;
        memcpy(output+offset,frame->u.new_connection_id.cid,frame->u.new_connection_id.cid_length);
        offset+=frame->u.new_connection_id.cid_length;
        memcpy(output+offset,frame->u.new_connection_id.reset_token,16);
        offset+=16;
        break;
    case HTLS_QUIC_FRAME_RETIRE_CONNECTION_ID:
        if(!htls_quic_frame_put_varint(output,capacity,&offset,frame->u.retire_connection_id.sequence))
        {
            return false;
        }
        break;
    case HTLS_QUIC_FRAME_PATH_CHALLENGE:
    case HTLS_QUIC_FRAME_PATH_RESPONSE:
        if((offset+8)>capacity)
        {
            return false;
        }
        memcpy(output+offset,frame->u.path_challenge.data,8);
        offset+=8;
        break;
    case HTLS_QUIC_FRAME_CONNECTION_CLOSE:
    case HTLS_QUIC_FRAME_CONNECTION_CLOSE_APP:
        if(!htls_quic_frame_put_varint(output,capacity,&offset,frame->u.connection_close.error_code))
        {
            return false;
        }
        if((type==HTLS_QUIC_FRAME_CONNECTION_CLOSE)
                && !htls_quic_frame_put_varint(output,capacity,&offset,frame->u.connection_close.frame_type))
        {
            return false;
        }
        if(!htls_quic_frame_put_varint(output,capacity,&offset,frame->u.connection_close.reason_length)
                || ((offset+frame->u.connection_close.reason_length)>capacity))
        {
            return false;
        }
        if(frame->u.connection_close.reason_length>0)
        {
            memcpy(output+offset,frame->u.connection_close.reason,frame->u.connection_close.reason_length);
        }
        offset+=frame->u.connection_close.reason_length;
        break;
    default:
        return false;
    }
    *written=offset;
    return true;
}

bool htls_quic_frame_decode(const uint8_t *data,size_t length,htls_quic_frame_t *frame,size_t *consumed)
{
    if((data==NULL) || (frame==NULL) || (consumed==NULL) || (length==0))
    {
        return false;
    }
    memset(frame,0,sizeof(*frame));
    size_t offset=0;
    uint64_t type_value=0;
    if(!htls_quic_frame_get_varint(data,length,&offset,&type_value) || (type_value>0x1e))
    {
        return false;
    }
    frame->type=(uint8_t)type_value;
    switch(frame->type)
    {
    case HTLS_QUIC_FRAME_PADDING:
    {
        size_t padding=1;
        while((offset<length) && (data[offset]==0))
        {
            padding++;
            offset++;
        }
        frame->u.padding.length=padding;
        break;
    }
    case HTLS_QUIC_FRAME_PING:
    case HTLS_QUIC_FRAME_HANDSHAKE_DONE:
        break;
    case HTLS_QUIC_FRAME_ACK:
    case HTLS_QUIC_FRAME_ACK_ECN:
    {
        uint64_t range_count=0;
        if(!htls_quic_frame_get_varint(data,length,&offset,&frame->u.ack.largest_acked)
                || !htls_quic_frame_get_varint(data,length,&offset,&frame->u.ack.ack_delay)
                || !htls_quic_frame_get_varint(data,length,&offset,&range_count)
                || (range_count>HTLS_QUIC_MAX_ACK_RANGES)
                || !htls_quic_frame_get_varint(data,length,&offset,&frame->u.ack.first_range))
        {
            return false;
        }
        frame->u.ack.range_count=(size_t)range_count;
        for(size_t i=0; i<frame->u.ack.range_count; i++)
        {
            if(!htls_quic_frame_get_varint(data,length,&offset,&frame->u.ack.ranges[i].gap)
                    || !htls_quic_frame_get_varint(data,length,&offset,&frame->u.ack.ranges[i].length))
            {
                return false;
            }
        }
        if((frame->type==HTLS_QUIC_FRAME_ACK_ECN)
                && (!htls_quic_frame_get_varint(data,length,&offset,&frame->u.ack.ect0)
                    || !htls_quic_frame_get_varint(data,length,&offset,&frame->u.ack.ect1)
                    || !htls_quic_frame_get_varint(data,length,&offset,&frame->u.ack.ce)))
        {
            return false;
        }
        break;
    }
    case HTLS_QUIC_FRAME_RESET_STREAM:
        if(!htls_quic_frame_get_varint(data,length,&offset,&frame->u.reset_stream.stream_id)
                || !htls_quic_frame_get_varint(data,length,&offset,&frame->u.reset_stream.error_code)
                || !htls_quic_frame_get_varint(data,length,&offset,&frame->u.reset_stream.final_size))
        {
            return false;
        }
        break;
    case HTLS_QUIC_FRAME_STOP_SENDING:
        if(!htls_quic_frame_get_varint(data,length,&offset,&frame->u.stop_sending.stream_id)
                || !htls_quic_frame_get_varint(data,length,&offset,&frame->u.stop_sending.error_code))
        {
            return false;
        }
        break;
    case HTLS_QUIC_FRAME_CRYPTO:
    {
        uint64_t crypto_length=0;
        if(!htls_quic_frame_get_varint(data,length,&offset,&frame->u.crypto.offset)
                || !htls_quic_frame_get_varint(data,length,&offset,&crypto_length)
                || ((offset+crypto_length)>length))
        {
            return false;
        }
        frame->u.crypto.data=data+offset;
        frame->u.crypto.length=(size_t)crypto_length;
        offset+=(size_t)crypto_length;
        break;
    }
    case HTLS_QUIC_FRAME_NEW_TOKEN:
    {
        uint64_t token_length=0;
        if(!htls_quic_frame_get_varint(data,length,&offset,&token_length)
                || ((offset+token_length)>length))
        {
            return false;
        }
        frame->u.new_token.token=data+offset;
        frame->u.new_token.length=(size_t)token_length;
        offset+=(size_t)token_length;
        break;
    }
    case HTLS_QUIC_FRAME_STREAM+0:
    case HTLS_QUIC_FRAME_STREAM+1:
    case HTLS_QUIC_FRAME_STREAM+2:
    case HTLS_QUIC_FRAME_STREAM+3:
    case HTLS_QUIC_FRAME_STREAM+4:
    case HTLS_QUIC_FRAME_STREAM+5:
    case HTLS_QUIC_FRAME_STREAM+6:
    case HTLS_QUIC_FRAME_STREAM+7:
    {
        if(!htls_quic_frame_get_varint(data,length,&offset,&frame->u.stream.stream_id))
        {
            return false;
        }
        if((frame->type&0x04)!=0)
        {
            if(!htls_quic_frame_get_varint(data,length,&offset,&frame->u.stream.offset))
            {
                return false;
            }
        }
        uint64_t stream_length=length-offset;
        if((frame->type&0x02)!=0)
        {
            if(!htls_quic_frame_get_varint(data,length,&offset,&stream_length)
                    || ((offset+stream_length)>length))
            {
                return false;
            }
        }
        frame->u.stream.data=data+offset;
        frame->u.stream.length=(size_t)stream_length;
        frame->u.stream.flags.fin=((frame->type&0x01)!=0);
        offset+=(size_t)stream_length;
        break;
    }
    case HTLS_QUIC_FRAME_MAX_DATA:
    case HTLS_QUIC_FRAME_DATA_BLOCKED:
        if(!htls_quic_frame_get_varint(data,length,&offset,&frame->u.max_data.maximum))
        {
            return false;
        }
        break;
    case HTLS_QUIC_FRAME_MAX_STREAM_DATA:
    case HTLS_QUIC_FRAME_STREAM_DATA_BLOCKED:
        if(!htls_quic_frame_get_varint(data,length,&offset,&frame->u.max_stream_data.stream_id)
                || !htls_quic_frame_get_varint(data,length,&offset,&frame->u.max_stream_data.maximum))
        {
            return false;
        }
        break;
    case HTLS_QUIC_FRAME_MAX_STREAMS_BIDI:
    case HTLS_QUIC_FRAME_MAX_STREAMS_UNI:
    case HTLS_QUIC_FRAME_STREAMS_BLOCKED_BIDI:
    case HTLS_QUIC_FRAME_STREAMS_BLOCKED_UNI:
        if(!htls_quic_frame_get_varint(data,length,&offset,&frame->u.max_streams.maximum))
        {
            return false;
        }
        break;
    case HTLS_QUIC_FRAME_NEW_CONNECTION_ID:
    {
        uint64_t cid_length=0;
        if(!htls_quic_frame_get_varint(data,length,&offset,&frame->u.new_connection_id.sequence)
                || !htls_quic_frame_get_varint(data,length,&offset,&frame->u.new_connection_id.retire_prior_to)
                || ((offset+1+16)>length)
                || ((cid_length=data[offset])>HTLS_QUIC_MAX_CID_LENGTH))
        {
            return false;
        }
        frame->u.new_connection_id.cid_length=(size_t)cid_length;
        offset+=1;
        if((offset+frame->u.new_connection_id.cid_length+16)>length)
        {
            return false;
        }
        memcpy(frame->u.new_connection_id.cid,data+offset,frame->u.new_connection_id.cid_length);
        offset+=frame->u.new_connection_id.cid_length;
        memcpy(frame->u.new_connection_id.reset_token,data+offset,16);
        offset+=16;
        break;
    }
    case HTLS_QUIC_FRAME_RETIRE_CONNECTION_ID:
        if(!htls_quic_frame_get_varint(data,length,&offset,&frame->u.retire_connection_id.sequence))
        {
            return false;
        }
        break;
    case HTLS_QUIC_FRAME_PATH_CHALLENGE:
    case HTLS_QUIC_FRAME_PATH_RESPONSE:
        if((offset+8)>length)
        {
            return false;
        }
        memcpy(frame->u.path_challenge.data,data+offset,8);
        offset+=8;
        break;
    case HTLS_QUIC_FRAME_CONNECTION_CLOSE:
    case HTLS_QUIC_FRAME_CONNECTION_CLOSE_APP:
    {
        uint64_t reason_length=0;
        if(!htls_quic_frame_get_varint(data,length,&offset,&frame->u.connection_close.error_code))
        {
            return false;
        }
        if((frame->type==HTLS_QUIC_FRAME_CONNECTION_CLOSE)
                && !htls_quic_frame_get_varint(data,length,&offset,&frame->u.connection_close.frame_type))
        {
            return false;
        }
        if(!htls_quic_frame_get_varint(data,length,&offset,&reason_length)
                || ((offset+reason_length)>length))
        {
            return false;
        }
        frame->u.connection_close.reason=data+offset;
        frame->u.connection_close.reason_length=(size_t)reason_length;
        offset+=(size_t)reason_length;
        break;
    }
    default:
        return false;
    }
    *consumed=offset;
    return true;
}



static bool htls_quic_transport_parameter_add(uint8_t *buffer,size_t capacity,size_t *offset,uint64_t id,uint64_t value)
{
    size_t written=0;
    if(!htls_quic_varint_encode(buffer+*offset,capacity-*offset,id,&written))
    {
        return false;
    }
    *offset+=written;
    size_t value_length=htls_quic_varint_size(value);
    if(!htls_quic_varint_encode(buffer+*offset,capacity-*offset,value_length,&written))
    {
        return false;
    }
    *offset+=written;
    if(!htls_quic_varint_encode(buffer+*offset,capacity-*offset,value,&written))
    {
        return false;
    }
    *offset+=written;
    return true;
}

static bool htls_quic_transport_parameter_add_raw(uint8_t *buffer,size_t capacity,size_t *offset,uint64_t id,const uint8_t *value,size_t value_length)
{
    size_t written=0;
    if(!htls_quic_varint_encode(buffer+*offset,capacity-*offset,id,&written))
    {
        return false;
    }
    *offset+=written;
    if(!htls_quic_varint_encode(buffer+*offset,capacity-*offset,value_length,&written))
    {
        return false;
    }
    *offset+=written;
    if((*offset+value_length)>capacity)
    {
        return false;
    }
    if(value_length>0)
    {
        memcpy(buffer+*offset,value,value_length);
    }
    *offset+=value_length;
    return true;
}

static uint64_t htls_quic_stream_data_limit(const htls_quic_context_t *context)
{
    uint64_t limit=context->htls_quic_config.initial_max_stream_data;
    if(limit>HTLS_QUIC_STREAM_BUFFER_MAX)
    {
        limit=HTLS_QUIC_STREAM_BUFFER_MAX;
    }
    return limit;
}

static void htls_quic_build_transport_parameters(htls_quic_context_t *context)
{
    size_t offset=0;
    uint64_t stream_data_limit=htls_quic_stream_data_limit(context);
    context->local_transport_parameters_length=0;
    if((context->htls_quic_config.role==HTLS_ROLE_SERVER) && (context->original_dcid_length>0))
    {
        if(!htls_quic_transport_parameter_add_raw(context->local_transport_parameters,sizeof(context->local_transport_parameters),&offset,0x00,context->original_dcid,context->original_dcid_length))
        {
            return;
        }
    }
    if(!htls_quic_transport_parameter_add(context->local_transport_parameters,sizeof(context->local_transport_parameters),&offset,0x01,context->htls_quic_config.idle_timeout_ms))
    {
        return;
    }
    if(!htls_quic_transport_parameter_add(context->local_transport_parameters,sizeof(context->local_transport_parameters),&offset,0x03,context->htls_quic_config.max_datagram_size))
    {
        return;
    }
    if(!htls_quic_transport_parameter_add(context->local_transport_parameters,sizeof(context->local_transport_parameters),&offset,0x04,context->htls_quic_config.initial_max_data)
            || !htls_quic_transport_parameter_add(context->local_transport_parameters,sizeof(context->local_transport_parameters),&offset,0x05,stream_data_limit)
            || !htls_quic_transport_parameter_add(context->local_transport_parameters,sizeof(context->local_transport_parameters),&offset,0x06,stream_data_limit)
            || !htls_quic_transport_parameter_add(context->local_transport_parameters,sizeof(context->local_transport_parameters),&offset,0x07,stream_data_limit)
            || !htls_quic_transport_parameter_add(context->local_transport_parameters,sizeof(context->local_transport_parameters),&offset,0x08,context->htls_quic_config.initial_max_streams_bidi)
            || !htls_quic_transport_parameter_add(context->local_transport_parameters,sizeof(context->local_transport_parameters),&offset,0x09,context->htls_quic_config.initial_max_streams_uni))
    {
        return;
    }
    if(context->htls_quic_config.flags.disable_migration)
    {
        if(!htls_quic_transport_parameter_add_raw(context->local_transport_parameters,sizeof(context->local_transport_parameters),&offset,0x0c,NULL,0))
        {
            return;
        }
    }
    if((context->htls_quic_config.role==HTLS_ROLE_SERVER) && context->flags.preferred_address_present)
    {
        uint8_t value[4+2+16+2+1+HTLS_QUIC_MAX_CID_LENGTH+16];
        size_t value_length=0;
        memcpy(value+value_length,context->preferred_address_ipv4,4);
        value_length+=4;
        value[value_length++]=(uint8_t)(context->preferred_address_port>>8);
        value[value_length++]=(uint8_t)context->preferred_address_port;
        memset(value+value_length,0,16);
        value_length+=16;
        value[value_length++]=0;
        value[value_length++]=0;
        value[value_length++]=(uint8_t)context->preferred_address_cid_length;
        memcpy(value+value_length,context->preferred_address_cid,context->preferred_address_cid_length);
        value_length+=context->preferred_address_cid_length;
        memcpy(value+value_length,context->preferred_address_reset_token,16);
        value_length+=16;
        if(!htls_quic_transport_parameter_add_raw(context->local_transport_parameters,sizeof(context->local_transport_parameters),&offset,0x0d,value,value_length))
        {
            return;
        }
    }
    if((context->htls_quic_config.role==HTLS_ROLE_SERVER) && context->flags.retry_sent && (context->scid_length>0))
    {
        if(!htls_quic_transport_parameter_add_raw(context->local_transport_parameters,sizeof(context->local_transport_parameters),&offset,0x10,context->scid,context->scid_length))
        {
            return;
        }
    }
    if(context->scid_length>0)
    {
        size_t written=0;
        if(!htls_quic_varint_encode(context->local_transport_parameters+offset,sizeof(context->local_transport_parameters)-offset,0x0f,&written))
        {
            return;
        }
        offset+=written;
        if(!htls_quic_varint_encode(context->local_transport_parameters+offset,sizeof(context->local_transport_parameters)-offset,context->scid_length,&written))
        {
            return;
        }
        offset+=written;
        if((offset+context->scid_length)>sizeof(context->local_transport_parameters))
        {
            return;
        }
        memcpy(context->local_transport_parameters+offset,context->scid,context->scid_length);
        offset+=context->scid_length;
    }
    context->local_transport_parameters_length=offset;
}

static void htls_quic_refresh_transport_parameters(htls_quic_context_t *context)
{
    htls_quic_build_transport_parameters(context);
    if(context->htls_quic_tls!=NULL)
    {
        context->htls_quic_tls->htls_tls_config.quic_transport_parameters=context->local_transport_parameters;
        context->htls_quic_tls->htls_tls_config.quic_transport_parameters_length=context->local_transport_parameters_length;
    }
}

static bool htls_quic_amplification_allows(const htls_quic_context_t *context,size_t length);
static int htls_quic_net_write_counted(htls_quic_context_t *context,const uint8_t *buffer,size_t length);
static bool htls_quic_initial_datagram_allowed(const htls_quic_context_t *context,const uint8_t *data,size_t length);

static size_t htls_quic_max_send_payload(const htls_quic_context_t *context)
{
    uint64_t datagram_size=htls_quic_effective_max_datagram_size(context);
    size_t payload=(datagram_size>256)?(size_t)(datagram_size-256):512;
    if(payload>HTLS_QUIC_MAX_FRAME_PAYLOAD)
    {
        payload=HTLS_QUIC_MAX_FRAME_PAYLOAD;
    }
    return payload;
}

static size_t htls_quic_send_crypto_range(htls_quic_context_t *context,uint8_t level,uint64_t offset,const uint8_t *data,size_t length)
{
    size_t sent=0;
    while(sent<length)
    {
        size_t chunk=length-sent;
        size_t max_chunk=htls_quic_max_send_payload(context);
        if(chunk>max_chunk)
        {
            chunk=max_chunk;
        }
        uint8_t payload[HTLS_QUIC_FRAME_BUFFER_SIZE];
        htls_quic_frame_t frame;
        memset(&frame,0,sizeof(frame));
        frame.type=HTLS_QUIC_FRAME_CRYPTO;
        frame.u.crypto.offset=offset+sent;
        frame.u.crypto.data=data+sent;
        frame.u.crypto.length=chunk;
        size_t payload_length=0;
        if(!htls_quic_frame_encode(payload,sizeof(payload),&frame,&payload_length))
        {
            break;
        }
        uint8_t packet[HTLS_QUIC_FRAME_BUFFER_SIZE+256];
        size_t packet_length=0;
        if(!htls_quic_packet_protect(context,level,payload,payload_length,packet,sizeof(packet),&packet_length))
        {
            break;
        }
        if(!htls_quic_amplification_allows(context,packet_length))
        {
            break;
        }
        int written=htls_quic_net_write_counted(context,packet,packet_length);
        if(written!=(int)packet_length)
        {
            break;
        }
        /* 记录Initial/Handshake CRYPTO包，供PTO/丢包检测重传。 */
        htls_quic_packet_number_space_t space=htls_quic_level_pn_space(level);
        if(context->next_packet_number[space]>0)
        {
            htls_quic_record_sent_packet(context,level,context->next_packet_number[space]-1,payload,payload_length,packet_length);
        }
        sent+=chunk;
    }
    return sent;
}

static bool htls_quic_pending_crypto_any(const htls_quic_context_t *context)
{
    for(uint8_t level=0; level<4; level++)
    {
        if(context->pending_crypto[level].flags.valid)
        {
            return true;
        }
    }
    return false;
}

static void htls_quic_pending_crypto_release(htls_quic_pending_crypto_t *pending)
{
    if(pending->data!=NULL)
    {
        hfree(pending->data);
    }
    pending->data=NULL;
    pending->capacity=0;
    pending->length=0;
    pending->offset=0;
    pending->flags.valid=false;
}

static bool htls_quic_pending_crypto_reserve(htls_quic_pending_crypto_t *pending,size_t need)
{
    if(need<=pending->capacity)
    {
        return true;
    }
    if(need>HTLS_QUIC_PENDING_CRYPTO_MAX)
    {
        return false;
    }
    size_t capacity=(pending->capacity>0)?pending->capacity:2048;
    while(capacity<need)
    {
        size_t next=capacity*2;
        if((next<=capacity) || (next>HTLS_QUIC_PENDING_CRYPTO_MAX))
        {
            next=HTLS_QUIC_PENDING_CRYPTO_MAX;
        }
        capacity=next;
    }
    uint8_t *data=(uint8_t *)hmalloc(capacity);
    if(data==NULL)
    {
        return false;
    }
    if((pending->data!=NULL) && (pending->length>0))
    {
        memcpy(data,pending->data,pending->length);
    }
    if(pending->data!=NULL)
    {
        hfree(pending->data);
    }
    pending->data=data;
    pending->capacity=capacity;
    return true;
}

static bool htls_quic_crypto_buffer_append(htls_quic_context_t *context,uint8_t level,uint64_t offset,const uint8_t *data,size_t length)
{
    if((context==NULL) || (level>3) || ((data==NULL) && (length>0)))
    {
        return false;
    }
    if(length==0)
    {
        return true;
    }
    htls_quic_pending_crypto_t *pending=&context->pending_crypto[level];
    if(pending->flags.valid)
    {
        if(offset!=(pending->offset+(uint64_t)pending->length))
        {
            return false;
        }
    }
    else
    {
        pending->offset=offset;
        pending->length=0;
    }
    if((length>HTLS_QUIC_PENDING_CRYPTO_MAX)
            || (pending->length>(HTLS_QUIC_PENDING_CRYPTO_MAX-length)))
    {
        return false;
    }
    if(!htls_quic_pending_crypto_reserve(pending,pending->length+length))
    {
        return false;
    }
    memcpy(pending->data+pending->length,data,length);
    pending->length+=length;
    pending->flags.valid=true;
    return true;
}

static bool htls_quic_flush_pending_crypto(htls_quic_context_t *context)
{
    for(uint8_t level=0; level<4; level++)
    {
        htls_quic_pending_crypto_t *pending=&context->pending_crypto[level];
        if(!pending->flags.valid)
        {
            continue;
        }
        size_t sent=htls_quic_send_crypto_range(context,level,pending->offset,pending->data,pending->length);
        if(sent>0)
        {
            if(sent>=pending->length)
            {
                htls_quic_pending_crypto_release(pending);
                continue;
            }
            memmove(pending->data,pending->data+sent,pending->length-sent);
            pending->offset+=sent;
            pending->length-=sent;
        }
        /* 当前级别仍有待发送数据，暂不处理更高层CRYPTO。 */
        return false;
    }
    return true;
}

static bool htls_quic_tls_crypto_write(htls_context_t *tls,uint8_t level,const uint8_t *data,size_t length)
{
    if((tls==NULL) || (data==NULL) || (tls->quic_usr==NULL) || (level>3))
    {
        return false;
    }
    htls_quic_context_t *context=(htls_quic_context_t *)tls->quic_usr;
    htls_quic_refresh_keys(context);
    if((level==0) && (context->htls_quic_config.role==HTLS_ROLE_CLIENT)
            && ((context->initial_crypto_length+length)<=sizeof(context->initial_crypto)))
    {
        memcpy(context->initial_crypto+context->initial_crypto_length,data,length);
        context->initial_crypto_length+=length;
    }
    size_t sent=0;
    if(!htls_quic_pending_crypto_any(context))
    {
        sent=htls_quic_send_crypto_range(context,level,context->crypto_send_offset[level],data,length);
    }
    if((sent<length)
            && !htls_quic_crypto_buffer_append(context,level,context->crypto_send_offset[level]+sent,data+sent,length-sent))
    {
        return false;
    }
    context->crypto_send_offset[level]+=length;
    htls_quic_touch_send(context,true);
    return true;
}

static bool htls_quic_tls_input(htls_quic_context_t *context,uint8_t level,const uint8_t *data,size_t length)
{
    if((context==NULL) || (context->htls_quic_tls==NULL) || (data==NULL))
    {
        return false;
    }
    if((context->htls_quic_tls->handshake_length+length)>context->htls_quic_tls->handshake_capacity)
    {
        return false;
    }
    memcpy(context->htls_quic_tls->handshake_buffer+context->htls_quic_tls->handshake_length,data,length);
    context->htls_quic_tls->handshake_length+=length;
    (void)level;
    return true;
}

static htls_result_t htls_quic_drive_tls(htls_quic_context_t *context)
{
    if((context==NULL) || (context->htls_quic_tls==NULL))
    {
        return HTLS_ERROR;
    }
    bool nonblocking=htls_quic_nonblocking(context);
    size_t max_iterations=nonblocking?10000:16;
    htls_result_t result=HTLS_WANT_READ;
    for(size_t i=0; i<max_iterations; i++)
    {
        result=h_htls_connect(context->htls_quic_tls);
        htls_quic_refresh_keys(context);
        if(result==HTLS_ERROR)
        {
            context->htls_quic_state=HTLS_QUIC_STATE_CLOSED;
            htls_ops_emit_connection_close(context->htls_quic_tls,HTLS_OPS_REASON_LOCAL,(uint32_t)context->htls_quic_tls->htls_tls_error);
            return HTLS_ERROR;
        }
        if(result==HTLS_WANT_READ || result==HTLS_WANT_WRITE)
        {
            break;
        }
        if(nonblocking && (context->htls_quic_tls->htls_tls_state==HTLS_STATE_CONNECTED))
        {
            break;
        }
    }
    if((context->htls_quic_tls->htls_tls_state==HTLS_STATE_CONNECTED)
            && (context->htls_quic_state!=HTLS_QUIC_STATE_CLOSING) && (context->htls_quic_state!=HTLS_QUIC_STATE_DRAINING)
            && (context->htls_quic_state!=HTLS_QUIC_STATE_CLOSED))
    {
        if(context->htls_quic_state!=HTLS_QUIC_STATE_CONNECTED)
        {
            context->flags.path_validated=true;
        }
        context->htls_quic_state=HTLS_QUIC_STATE_CONNECTED;
        if(context->htls_quic_config.role==HTLS_ROLE_SERVER)
        {
            context->flags.handshake_confirmed=true;
        }
        /* 握手完成，Initial/Handshake空间不再重传；1-RTT负责后续恢复。 */
        htls_quic_discard_handshake_packets(context);
        if((context->htls_quic_config.role==HTLS_ROLE_CLIENT)
                && (context->early_data_bytes_sent>0) && !context->flags.early_data_reset_done
                && !context->htls_quic_tls->flags.tls13_early_data_accepted)
        {
            /* RFC 9001 4.6.2：0-RTT被拒绝时重置流状态，允许1-RTT从offset 0重发。 */
            htls_quic_stream_t *early_stream=htls_quic_stream_find(context,0);
            if(early_stream!=NULL)
            {
                if(context->send_data_total>=context->early_data_bytes_sent)
                {
                    context->send_data_total-=context->early_data_bytes_sent;
                }
                else
                {
                    context->send_data_total=0;
                }
                early_stream->send_offset=0;
                early_stream->flags.fin_sent=false;
                early_stream->send_limit=context->peer_max_stream_data_bidi_remote;
            }
            context->early_data_bytes_sent=0;
            context->flags.early_data_reset_done=true;
            context->flags.early_write_ready=false;
            context->flags.early_read_ready=false;
            /* 0-RTT被拒绝：丢弃0-RTT在途包，避免与1-RTT重发数据冲突。 */
            for(size_t i=0; i<HTLS_QUIC_MAX_SENT_PACKETS; i++)
            {
                htls_quic_sent_packet_t *packet=&context->sent_packets[i];
                if(!packet->flags.used || !packet->flags.in_flight || (packet->htls_quic_level!=1))
                {
                    continue;
                }
                if(context->bytes_in_flight>=packet->packet_size)
                {
                    context->bytes_in_flight-=packet->packet_size;
                }
                else
                {
                    context->bytes_in_flight=0;
                }
                memset(packet,0,sizeof(*packet));
            }
            htls_quic_update_pto_deadline(context);
        }
        if((context->htls_quic_config.role==HTLS_ROLE_SERVER) && !context->flags.handshake_done_sent)
        {
            htls_quic_frame_t done;
            memset(&done,0,sizeof(done));
            done.type=HTLS_QUIC_FRAME_HANDSHAKE_DONE;
            bool accepted=false;
            htls_result_t done_result=htls_quic_send_control_frame(context,HTLS_QUIC_PACKET_ONE_RTT,HTLS_QUIC_PN_SPACE_APPLICATION,&done,&accepted);
            if((done_result==HTLS_OK) || ((done_result==HTLS_WANT_WRITE) && accepted))
            {
                context->flags.handshake_done_sent=true;
            }
        }
        if(!context->flags.peer_params_parsed)
        {
            if(!htls_quic_parse_transport_parameters(context))
            {
                context->transport_error_code=HTLS_QUIC_ERROR_TRANSPORT_PARAMETER_ERROR;
                htls_quic_transport_close(context,HTLS_QUIC_ERROR_TRANSPORT_PARAMETER_ERROR,0);
                return HTLS_ERROR;
            }
            context->flags.peer_params_parsed=true;
        }
    }
    return result;
}

static uint64_t htls_quic_effective_idle_timeout_ms(const htls_quic_context_t *context)
{
    if(context==NULL)
    {
        return 0;
    }
    uint64_t local=context->htls_quic_config.idle_timeout_ms;
    uint64_t peer=context->peer_max_idle_timeout_ms;
    uint64_t effective=0;
    if((local==0) || (peer==0))
    {
        effective=(local==0)?peer:local;
    }
    else
    {
        effective=(local<peer)?local:peer;
    }
    /* RFC 9000 10.1：idle timeout不得小于3×PTO（不含指数退避）。 */
    uint64_t pto_ms=htls_quic_pto_base_us(context)/1000ULL;
    uint64_t minimum=pto_ms*3;
    if(effective==0)
    {
        return 0;
    }
    return (effective<minimum)?minimum:effective;
}

static void htls_quic_refresh_idle_deadline(htls_quic_context_t *context)
{
    if(context==NULL)
    {
        return;
    }
    uint64_t effective=htls_quic_effective_idle_timeout_ms(context);
    if(effective==0)
    {
        context->idle_deadline_ms=0;
    }
    else
    {
        context->idle_deadline_ms=context->last_activity_ms+effective;
    }
}

static void htls_quic_touch(htls_quic_context_t *context)
{
    context->last_activity_ms=htls_quic_now_ms();
    htls_quic_refresh_idle_deadline(context);
}

static void htls_quic_touch_receive(htls_quic_context_t *context)
{
    context->flags.idle_send_reset_used=false;
    htls_quic_touch(context);
}

static void htls_quic_touch_send(htls_quic_context_t *context,bool ack_eliciting)
{
    if(!ack_eliciting || context->flags.idle_send_reset_used)
    {
        return;
    }
    context->flags.idle_send_reset_used=true;
    htls_quic_touch(context);
}

static void htls_quic_set_state(htls_quic_context_t *context,htls_quic_state_t state)
{
    context->htls_quic_state=state;
}

static bool htls_quic_check_idle(htls_quic_context_t *context)
{
    if((context->htls_quic_state==HTLS_QUIC_STATE_HANDSHAKE) || (context->htls_quic_state==HTLS_QUIC_STATE_CONNECTED))
    {
        uint64_t now=htls_quic_now_ms();
        if((context->idle_deadline_ms!=0) && (now>context->idle_deadline_ms))
        {
            context->flags.idle_timeout=true;
            context->htls_quic_state=HTLS_QUIC_STATE_CLOSED;
            htls_net_close(&context->htls_quic_net);
            htls_ops_emit_timeout(context->htls_quic_tls,HTLS_OPS_REASON_IDLE_TIMEOUT,0);
            htls_ops_emit_connection_close(context->htls_quic_tls,HTLS_OPS_REASON_IDLE_TIMEOUT,0);
            return false;
        }
    }
    return true;
}

static bool htls_quic_frame_is_ack_eliciting(uint8_t type)
{
    switch(type)
    {
    case HTLS_QUIC_FRAME_PADDING:
    case HTLS_QUIC_FRAME_ACK:
    case HTLS_QUIC_FRAME_ACK_ECN:
    case HTLS_QUIC_FRAME_CONNECTION_CLOSE:
    case HTLS_QUIC_FRAME_CONNECTION_CLOSE_APP:
        return false;
    default:
        return true;
    }
}

static bool htls_quic_amplification_allows(const htls_quic_context_t *context,size_t length)
{
    if((context==NULL) || (context->htls_quic_config.role!=HTLS_ROLE_SERVER) || context->flags.address_validated)
    {
        return true;
    }
    uint64_t limit=context->bytes_received*3;
    return (context->bytes_sent+(uint64_t)length)<=limit;
}

static bool htls_quic_initial_datagram_allowed(const htls_quic_context_t *context,const uint8_t *data,size_t length)
{
    if((context==NULL) || (data==NULL) || (length==0))
    {
        return false;
    }
    if(context->htls_quic_config.role!=HTLS_ROLE_SERVER)
    {
        return true;
    }
    if((data[0]&0x80)==0)
    {
        return true;
    }
    if((((data[0]>>4)&0x03)!=HTLS_QUIC_PACKET_INITIAL))
    {
        return true;
    }
    /* RFC 9000 14.1：服务端必须丢弃小于1200字节的Initial数据报。 */
    return length>=1200;
}

static int htls_quic_net_write_counted(htls_quic_context_t *context,const uint8_t *buffer,size_t length)
{
    int written=htls_net_write(&context->htls_quic_net,buffer,length);
    if(written>0)
    {
        context->bytes_sent+=(uint64_t)written;
        htls_ops_metric_add(context->htls_quic_tls,HTLS_OPS_METRIC_BYTES_SENT,(uint64_t)written);
        htls_ops_metric_add(context->htls_quic_tls,HTLS_OPS_METRIC_RECORDS_SENT,1);
    }
    return written;
}

static htls_result_t htls_quic_send_packet(htls_quic_context_t *context,uint8_t type,htls_quic_packet_number_space_t space,uint8_t *payload,size_t payload_length,bool ack_eliciting)
{
    uint8_t level=(type==HTLS_QUIC_PACKET_INITIAL)?0:
                  ((type==HTLS_QUIC_PACKET_ZERO_RTT)?1:
                   ((type==HTLS_QUIC_PACKET_HANDSHAKE)?2:3));
    uint64_t now_us=htls_quic_now_us();
    size_t estimate=payload_length+64;
    if((level==3) && ack_eliciting)
    {
        if((context->congestion_window>0)
                && ((context->bytes_in_flight+estimate)>context->congestion_window))
        {
            return HTLS_WANT_WRITE;
        }
        if(!htls_quic_pacing_allow(context,estimate,now_us))
        {
            return HTLS_WANT_WRITE;
        }
    }
    const uint8_t *record_payload=payload;
    size_t record_payload_length=payload_length;
    uint8_t packet[HTLS_QUIC_FRAME_BUFFER_SIZE+256];
    size_t packet_length=0;
    if(!htls_quic_packet_protect(context,level,payload,payload_length,packet,sizeof(packet),&packet_length))
    {
        return HTLS_ERROR;
    }
    if((uint64_t)packet_length>htls_quic_effective_max_datagram_size(context))
    {
        return HTLS_ERROR;
    }
    if(!htls_quic_amplification_allows(context,packet_length))
    {
        return HTLS_WANT_WRITE;
    }
    int written=htls_quic_net_write_counted(context,packet,packet_length);
    if(written<0)
    {
        return HTLS_ERROR;
    }
    if(written==0)
    {
        return HTLS_WANT_WRITE;
    }
    if((size_t)written!=packet_length)
    {
        return HTLS_ERROR;
    }
    if(level==3)
    {
        uint64_t packet_number=context->next_packet_number[space]-1;
        if(!context->flags.write_key_phase_lowest_valid || (packet_number<context->write_key_phase_lowest_pn))
        {
            context->write_key_phase_lowest_pn=packet_number;
            context->flags.write_key_phase_lowest_valid=true;
        }
    }
    if(((level==0) || (level==1) || (level==2) || (level==3)) && ack_eliciting && (context->next_packet_number[space]>0))
    {
        htls_quic_record_sent_packet(context,level,context->next_packet_number[space]-1,record_payload,record_payload_length,packet_length);
    }
    htls_quic_touch_send(context,ack_eliciting);
    return HTLS_OK;
}

static htls_result_t htls_quic_send_frame(htls_quic_context_t *context,uint8_t type,htls_quic_packet_number_space_t space,const htls_quic_frame_t *frame)
{
    uint8_t payload[HTLS_QUIC_FRAME_BUFFER_SIZE];
    size_t payload_length=0;
    if(!htls_quic_frame_encode(payload,sizeof(payload),frame,&payload_length))
    {
        return HTLS_ERROR;
    }
    return htls_quic_send_packet(context,type,space,payload,payload_length,htls_quic_frame_is_ack_eliciting(type));
}

static bool htls_quic_build_ack_frame(const htls_quic_context_t *context,htls_quic_packet_number_space_t space,htls_quic_frame_t *frame)
{
    uint64_t bitmap=context->received_pn_bitmap[space];
    if(bitmap==0)
    {
        return false;
    }
    memset(frame,0,sizeof(*frame));
    frame->type=HTLS_QUIC_FRAME_ACK;
    frame->u.ack.largest_acked=context->largest_received[space];
    size_t first=0;
    while((first<64) && ((bitmap&(UINT64_C(1)<<first))!=0))
    {
        first++;
    }
    if(first==0)
    {
        return false;
    }
    frame->u.ack.first_range=(uint64_t)(first-1);
    size_t previous_high=first-1;
    size_t position=first;
    size_t range_count=0;
    while((position<64) && (range_count<HTLS_QUIC_MAX_ACK_RANGES))
    {
        while((position<64) && ((bitmap&(UINT64_C(1)<<position))==0))
        {
            position++;
        }
        if(position>=64)
        {
            break;
        }
        size_t low=position;
        size_t high=position;
        while(((high+1)<64) && ((bitmap&(UINT64_C(1)<<(high+1)))!=0))
        {
            high++;
        }
        position=high+1;
        if((low<previous_high+2))
        {
            break;
        }
        frame->u.ack.ranges[range_count].gap=(uint64_t)(low-previous_high-2);
        frame->u.ack.ranges[range_count].length=(uint64_t)(high-low);
        range_count++;
        previous_high=high;
    }
    frame->u.ack.range_count=range_count;
    return true;
}

static void htls_quic_send_ack(htls_quic_context_t *context,uint8_t level,htls_quic_packet_number_space_t space)
{
    if(!htls_quic_ack_pending_get(context,space))
    {
        return;
    }
    htls_quic_frame_t frame;
    if(!htls_quic_build_ack_frame(context,space,&frame))
    {
        htls_quic_ack_pending_set(context,space,false);
        context->ack_deadline_us[space]=0;
        return;
    }
    uint64_t now_us=htls_quic_now_us();
    uint64_t delay_us=(now_us>context->largest_received_time_us[space])?(now_us-context->largest_received_time_us[space]):0;
    frame.u.ack.ack_delay=delay_us>>3;
    htls_result_t result=htls_quic_send_frame(context,htls_quic_level_packet_type(level),space,&frame);
    if(result==HTLS_OK)
    {
        htls_quic_ack_pending_set(context,space,false);
        context->ack_deadline_us[space]=0;
    }
}

static void htls_quic_update_rtt(htls_quic_context_t *context,uint64_t latest_rtt_us,uint64_t ack_delay_us)
{
    if(latest_rtt_us==0)
    {
        return;
    }
    if(!context->flags.rtt_initialized)
    {
        context->min_rtt_us=latest_rtt_us;
        context->smoothed_rtt_us=latest_rtt_us;
        context->rttvar_us=latest_rtt_us/2;
        context->latest_rtt_us=latest_rtt_us;
        context->flags.rtt_initialized=true;
        return;
    }
    if(latest_rtt_us<context->min_rtt_us)
    {
        context->min_rtt_us=latest_rtt_us;
    }
    uint64_t adjusted=latest_rtt_us;
    if((latest_rtt_us>(context->min_rtt_us+ack_delay_us)))
    {
        adjusted=latest_rtt_us-ack_delay_us;
    }
    uint64_t difference=(context->smoothed_rtt_us>adjusted)?(context->smoothed_rtt_us-adjusted):(adjusted-context->smoothed_rtt_us);
    context->rttvar_us=(3*context->rttvar_us+difference)/4;
    context->smoothed_rtt_us=(7*context->smoothed_rtt_us+adjusted)/8;
    context->latest_rtt_us=latest_rtt_us;
}

static bool htls_quic_acknowledge_packet(htls_quic_context_t *context,uint64_t packet_number,uint64_t largest_acked,uint64_t ack_delay_us,uint64_t now_us,uint8_t level)
{
    for(size_t i=0; i<HTLS_QUIC_MAX_SENT_PACKETS; i++)
    {
        htls_quic_sent_packet_t *packet=&context->sent_packets[i];
        if(!packet->flags.used || !packet->flags.in_flight || (htls_quic_level_pn_space(packet->htls_quic_level)!=htls_quic_level_pn_space(level)) || (packet->packet_number!=packet_number))
        {
            continue;
        }
        if(context->bytes_in_flight>=packet->packet_size)
        {
            context->bytes_in_flight-=packet->packet_size;
        }
        else
        {
            context->bytes_in_flight=0;
        }
        if(packet->packet_number==largest_acked)
        {
            uint64_t latest_rtt_us=(now_us>packet->sent_time_us)?(now_us-packet->sent_time_us):1;
            htls_quic_update_rtt(context,latest_rtt_us,ack_delay_us);
        }
        if(context->flags.in_recovery && (packet->sent_time_us>context->recovery_start_us))
        {
            context->flags.in_recovery=false;
        }
        if(!context->flags.in_recovery)
        {
            if(context->congestion_window<context->htls_quic_ssthresh)
            {
                context->congestion_window+=packet->packet_size;
            }
            else if(context->congestion_window>0)
            {
                uint64_t increment=(htls_quic_effective_max_datagram_size(context)*packet->packet_size)/context->congestion_window;
                context->congestion_window+=(increment>0)?increment:1;
            }
        }
        if(packet->htls_quic_level==3)
        {
            if(!context->flags.largest_acked_1rtt_valid || (packet->packet_number>context->largest_acked_1rtt_pn))
            {
                context->largest_acked_1rtt_pn=packet->packet_number;
                context->flags.largest_acked_1rtt_valid=true;
            }
        }
        packet->flags.used=false;
        context->acked_packets++;
        return true;
    }
    return false;
}

static void htls_quic_sent_packet_release(htls_quic_context_t *context,size_t index,uint8_t level,uint64_t packet_number)
{
    if((context==NULL) || (index>=HTLS_QUIC_MAX_SENT_PACKETS))
    {
        return;
    }
    htls_quic_sent_packet_t *packet=&context->sent_packets[index];
    if(!packet->flags.used || !packet->flags.in_flight
            || (packet->htls_quic_level!=level) || (packet->packet_number!=packet_number))
    {
        /* 原槽位已被新的在途记录复用，字节统计已由分配逻辑更新。 */
        return;
    }
    if(context->bytes_in_flight>=packet->packet_size)
    {
        context->bytes_in_flight-=packet->packet_size;
    }
    else
    {
        context->bytes_in_flight=0;
    }
    memset(packet,0,sizeof(*packet));
}

static void htls_quic_detect_lost(htls_quic_context_t *context,uint64_t largest_acked,uint64_t now_us,uint8_t level)
{
    uint64_t base=context->smoothed_rtt_us;
    if(context->latest_rtt_us>base)
    {
        base=context->latest_rtt_us;
    }
    uint64_t loss_delay=(base*HTLS_QUIC_TIME_THRESHOLD_NUM)/HTLS_QUIC_TIME_THRESHOLD_DEN;
    if(loss_delay<HTLS_QUIC_TIMER_GRANULARITY_US)
    {
        loss_delay=HTLS_QUIC_TIMER_GRANULARITY_US;
    }
    uint8_t payloads[HTLS_QUIC_MAX_SENT_PACKETS][HTLS_QUIC_MAX_RETRANSMIT_PAYLOAD];
    size_t payload_lengths[HTLS_QUIC_MAX_SENT_PACKETS];
    size_t lost_indices[HTLS_QUIC_MAX_SENT_PACKETS];
    uint8_t lost_levels[HTLS_QUIC_MAX_SENT_PACKETS];
    uint64_t lost_numbers[HTLS_QUIC_MAX_SENT_PACKETS];
    size_t lost_count=0;
    for(size_t i=0; i<HTLS_QUIC_MAX_SENT_PACKETS; i++)
    {
        htls_quic_sent_packet_t *packet=&context->sent_packets[i];
        if(!packet->flags.used || !packet->flags.in_flight || (htls_quic_level_pn_space(packet->htls_quic_level)!=htls_quic_level_pn_space(level)))
        {
            continue;
        }
        if(packet->packet_number>largest_acked)
        {
            continue;
        }
        bool lost=((largest_acked-packet->packet_number)>=HTLS_QUIC_PACKET_THRESHOLD)
                  || ((now_us>=packet->sent_time_us) && ((now_us-packet->sent_time_us)>=loss_delay));
        if(!lost || (lost_count>=HTLS_QUIC_MAX_SENT_PACKETS))
        {
            continue;
        }
        lost_indices[lost_count]=i;
        lost_levels[lost_count]=packet->htls_quic_level;
        lost_numbers[lost_count]=packet->packet_number;
        payload_lengths[lost_count]=0;
        if(packet->flags.retransmittable && (packet->payload_length>0))
        {
            memcpy(payloads[lost_count],packet->htls_quic_payload,packet->payload_length);
            payload_lengths[lost_count]=packet->payload_length;
        }
        lost_count++;
    }
    if((lost_count>0) && !context->flags.in_recovery)
    {
        uint64_t minimum=2*htls_quic_effective_max_datagram_size(context);
        context->congestion_window/=2;
        if(context->congestion_window<minimum)
        {
            context->congestion_window=minimum;
        }
        context->htls_quic_ssthresh=context->congestion_window;
        context->flags.in_recovery=true;
        context->recovery_start_us=now_us;
    }
    for(size_t i=0; i<lost_count; i++)
    {
        if(payload_lengths[i]>0)
        {
            uint8_t retransmit_level=htls_quic_retransmit_level(context,lost_levels[i]);
            uint8_t retransmit_type=htls_quic_level_packet_type(retransmit_level);
            htls_quic_packet_number_space_t retransmit_space=htls_quic_level_pn_space(retransmit_level);
            htls_result_t result=htls_quic_send_packet(context,retransmit_type,retransmit_space,payloads[i],payload_lengths[i],true);
            if(result!=HTLS_OK)
            {
                /* 发送未成功：保留原包在途状态与payload，等待后续重试。 */
                continue;
            }
            context->retransmitted_packets++;
        }
        htls_quic_sent_packet_release(context,lost_indices[i],lost_levels[i],lost_numbers[i]);
        context->lost_packets++;
    }
    htls_quic_update_pto_deadline(context);
}

static void htls_quic_handle_ack(htls_quic_context_t *context,const htls_quic_frame_t *frame,uint8_t level)
{
    if((context==NULL) || (frame==NULL) || (level>3))
    {
        return;
    }
    uint64_t largest_acked=frame->u.ack.largest_acked;
    uint64_t ack_delay_exponent=context->peer_ack_delay_exponent;
    if(ack_delay_exponent>20)
    {
        ack_delay_exponent=20;
    }
    uint64_t ack_delay_raw=frame->u.ack.ack_delay;
    uint64_t ack_delay_us=(ack_delay_raw>(UINT64_MAX>>ack_delay_exponent))?UINT64_MAX:(ack_delay_raw<<ack_delay_exponent);
    uint64_t peer_max_ack_delay_us=context->peer_max_ack_delay_ms*1000ULL;
    if(ack_delay_us>peer_max_ack_delay_us)
    {
        ack_delay_us=peer_max_ack_delay_us;
    }
    uint64_t now_us=htls_quic_now_us();
    /*
     * 先把ACK范围解码为有界数组，再遍历实际跟踪的sent_packets。
     * 不能按远端给出的包号逐号循环：largest_acked/first_range可接近2^64，
     * 会造成未认证的超大循环（DoS）。
     */
    struct
    {
        uint64_t start;
        uint64_t end;
    } ranges[HTLS_QUIC_MAX_ACK_RANGES+1];
    size_t range_total=0;
    uint64_t previous_start=largest_acked;
    if(frame->u.ack.first_range<=largest_acked)
    {
        ranges[range_total].start=largest_acked-frame->u.ack.first_range;
        ranges[range_total].end=largest_acked;
        range_total++;
        previous_start=ranges[0].start;
    }
    for(size_t i=0; (i<frame->u.ack.range_count) && (range_total<(sizeof(ranges)/sizeof(ranges[0]))); i++)
    {
        if(previous_start<(frame->u.ack.ranges[i].gap+2))
        {
            break;
        }
        uint64_t end=previous_start-frame->u.ack.ranges[i].gap-2;
        if(frame->u.ack.ranges[i].length>end)
        {
            break;
        }
        uint64_t start=end-frame->u.ack.ranges[i].length;
        ranges[range_total].start=start;
        ranges[range_total].end=end;
        range_total++;
        previous_start=start;
    }
    for(size_t i=0; i<HTLS_QUIC_MAX_SENT_PACKETS; i++)
    {
        htls_quic_sent_packet_t *packet=&context->sent_packets[i];
        if(!packet->flags.used || !packet->flags.in_flight || (htls_quic_level_pn_space(packet->htls_quic_level)!=htls_quic_level_pn_space(level)))
        {
            continue;
        }
        bool acknowledged=false;
        for(size_t r=0; r<range_total; r++)
        {
            if((packet->packet_number>=ranges[r].start) && (packet->packet_number<=ranges[r].end))
            {
                acknowledged=true;
                break;
            }
        }
        if(acknowledged)
        {
            (void)htls_quic_acknowledge_packet(context,packet->packet_number,largest_acked,ack_delay_us,now_us,level);
        }
    }
    /* 收到ACK即重置PTO退避。 */
    context->pto_count=0;
    if(context->flags.rtt_initialized)
    {
        htls_quic_detect_lost(context,largest_acked,now_us,level);
    }
    htls_quic_update_pto_deadline(context);
}

static void htls_quic_discard_handshake_packets(htls_quic_context_t *context)
{
    for(size_t i=0; i<HTLS_QUIC_MAX_SENT_PACKETS; i++)
    {
        htls_quic_sent_packet_t *packet=&context->sent_packets[i];
        if(!packet->flags.used || !packet->flags.in_flight || ((packet->htls_quic_level!=0) && (packet->htls_quic_level!=2)))
        {
            continue;
        }
        if(context->bytes_in_flight>=packet->packet_size)
        {
            context->bytes_in_flight-=packet->packet_size;
        }
        else
        {
            context->bytes_in_flight=0;
        }
        memset(packet,0,sizeof(*packet));
    }
    htls_quic_update_pto_deadline(context);
}

static bool htls_quic_retransmit_saved(htls_quic_context_t *context,size_t index,uint8_t level,
                                       uint64_t packet_number,uint8_t *payload,size_t payload_length)
{
    uint8_t retransmit_level=htls_quic_retransmit_level(context,level);
    uint8_t retransmit_type=htls_quic_level_packet_type(retransmit_level);
    htls_quic_packet_number_space_t retransmit_space=htls_quic_level_pn_space(retransmit_level);
    htls_result_t result=HTLS_ERROR;
    if(payload_length>0)
    {
        result=htls_quic_send_packet(context,retransmit_type,retransmit_space,payload,payload_length,true);
    }
    else
    {
        htls_quic_frame_t frame;
        memset(&frame,0,sizeof(frame));
        frame.type=HTLS_QUIC_FRAME_PING;
        result=htls_quic_send_frame(context,retransmit_type,retransmit_space,&frame);
    }
    if(result!=HTLS_OK)
    {
        /* 发送未成功时保留原包在途状态与payload，交由后续重试。 */
        return false;
    }
    htls_quic_sent_packet_release(context,index,level,packet_number);
    context->retransmitted_packets++;
    return true;
}

static bool htls_quic_retransmit_oldest(htls_quic_context_t *context,uint64_t now_us)
{
    (void)now_us;
    if(context==NULL)
    {
        return false;
    }
    size_t oldest=HTLS_QUIC_MAX_SENT_PACKETS;
    for(size_t i=0; i<HTLS_QUIC_MAX_SENT_PACKETS; i++)
    {
        htls_quic_sent_packet_t *packet=&context->sent_packets[i];
        if(!packet->flags.used || !packet->flags.in_flight)
        {
            continue;
        }
        if((oldest>=HTLS_QUIC_MAX_SENT_PACKETS) || (packet->sent_time_us<context->sent_packets[oldest].sent_time_us))
        {
            oldest=i;
        }
    }
    if(oldest>=HTLS_QUIC_MAX_SENT_PACKETS)
    {
        return false;
    }
    /*
     * RFC 9002 6.2.4：Initial空间的一次PTO最多发送两个探测包，
     * 用于重发未确认的CRYPTO数据（如跨多个Initial包的ClientHello）。
     */
    size_t max_probes=(htls_quic_level_pn_space(context->sent_packets[oldest].htls_quic_level)==HTLS_QUIC_PN_SPACE_INITIAL)?2:1;
    htls_quic_packet_number_space_t target_space=htls_quic_level_pn_space(context->sent_packets[oldest].htls_quic_level);
    size_t probe_indices[2];
    uint8_t probe_levels[2];
    uint64_t probe_numbers[2];
    uint8_t probe_payloads[2][HTLS_QUIC_MAX_RETRANSMIT_PAYLOAD];
    size_t probe_payload_lengths[2];
    size_t probe_count=0;
    for(size_t round=0; round<max_probes; round++)
    {
        size_t candidate=HTLS_QUIC_MAX_SENT_PACKETS;
        for(size_t i=0; i<HTLS_QUIC_MAX_SENT_PACKETS; i++)
        {
            htls_quic_sent_packet_t *packet=&context->sent_packets[i];
            if(!packet->flags.used || !packet->flags.in_flight
                    || (htls_quic_level_pn_space(packet->htls_quic_level)!=target_space))
            {
                continue;
            }
            bool already_chosen=false;
            for(size_t j=0; j<probe_count; j++)
            {
                if(probe_indices[j]==i)
                {
                    already_chosen=true;
                    break;
                }
            }
            if(already_chosen)
            {
                continue;
            }
            if((candidate>=HTLS_QUIC_MAX_SENT_PACKETS)
                    || (packet->sent_time_us<context->sent_packets[candidate].sent_time_us))
            {
                candidate=i;
            }
        }
        if(candidate>=HTLS_QUIC_MAX_SENT_PACKETS)
        {
            break;
        }
        htls_quic_sent_packet_t *source=&context->sent_packets[candidate];
        probe_indices[probe_count]=candidate;
        probe_levels[probe_count]=source->htls_quic_level;
        probe_numbers[probe_count]=source->packet_number;
        probe_payload_lengths[probe_count]=0;
        if(source->flags.retransmittable && (source->payload_length>0))
        {
            memcpy(probe_payloads[probe_count],source->htls_quic_payload,source->payload_length);
            probe_payload_lengths[probe_count]=source->payload_length;
        }
        probe_count++;
    }
    bool sent=false;
    for(size_t i=0; i<probe_count; i++)
    {
        if(!htls_quic_retransmit_saved(context,probe_indices[i],probe_levels[i],probe_numbers[i],
                                       probe_payloads[i],probe_payload_lengths[i]))
        {
            break;
        }
        sent=true;
    }
    return sent;
}

static htls_result_t htls_quic_process_timers_internal(htls_quic_context_t *context)
{
    if((context==NULL) || context->flags.in_timers)
    {
        return HTLS_OK;
    }
    context->flags.in_timers=true;
    uint64_t now_us=htls_quic_now_us();
    if(!htls_quic_check_idle(context))
    {
        context->flags.in_timers=false;
        return HTLS_CLOSED;
    }
    if((context->htls_quic_state==HTLS_QUIC_STATE_CLOSING) || (context->htls_quic_state==HTLS_QUIC_STATE_DRAINING))
    {
        uint64_t now_ms=now_us/1000;
        if((context->close_deadline_ms!=0) && (now_ms>=context->close_deadline_ms))
        {
            context->htls_quic_state=HTLS_QUIC_STATE_CLOSED;
            htls_net_close(&context->htls_quic_net);
            htls_ops_emit_connection_close(context->htls_quic_tls,HTLS_OPS_REASON_TIMEOUT,(uint32_t)context->close_error_code);
            context->flags.in_timers=false;
            return HTLS_CLOSED;
        }
    }
    if(context->flags.migration_pending && (context->migration_deadline_ms!=0) && ((now_us/1000)>=context->migration_deadline_ms))
    {
        context->flags.migration_pending=false;
        context->flags.migration_failed=true;
    }
    for(uint8_t level=0; level<4; level++)
    {
        if(level==1)
        {
            continue;
        }
        htls_quic_packet_number_space_t space=htls_quic_level_pn_space(level);
        if(htls_quic_ack_pending_get(context,space) && (context->ack_deadline_us[space]!=0) && (now_us>=context->ack_deadline_us[space]))
        {
            htls_quic_send_ack(context,level,space);
        }
    }
    if((context->htls_quic_config.role==HTLS_ROLE_SERVER) && (context->htls_quic_state==HTLS_QUIC_STATE_CONNECTED) && !context->flags.handshake_done_sent)
    {
        htls_quic_frame_t done;
        memset(&done,0,sizeof(done));
        done.type=HTLS_QUIC_FRAME_HANDSHAKE_DONE;
        bool accepted=false;
        htls_result_t done_result=htls_quic_send_control_frame(context,HTLS_QUIC_PACKET_ONE_RTT,HTLS_QUIC_PN_SPACE_APPLICATION,&done,&accepted);
        if((done_result==HTLS_OK) || ((done_result==HTLS_WANT_WRITE) && accepted))
        {
            context->flags.handshake_done_sent=true;
        }
    }
    if((context->bytes_in_flight>0) && (context->pto_deadline_us!=0) && (now_us>=context->pto_deadline_us))
    {
        (void)htls_quic_retransmit_oldest(context,now_us);
        context->pto_count++;
        context->pto_deadline_us=now_us+htls_quic_pto_us(context);
    }
    context->flags.in_timers=false;
    return HTLS_OK;
}

static bool htls_quic_hmac_sha256(const htls_quic_context_t *context,const uint8_t *data,size_t length,uint8_t output[32])
{
    hhmac_sha2_sha256_context_t hmac;
    if((context==NULL) || (context->retry_key_length==0)
            || (hhmac_sha2_sha256_starts(&hmac,context->retry_key,context->retry_key_length)!=0))
    {
        return false;
    }
    if((length>0) && (hhmac_sha2_sha256_update(&hmac,data,length)!=0))
    {
        return false;
    }
    if(hhmac_sha2_sha256_finish(&hmac)!=0)
    {
        return false;
    }
    memcpy(output,hmac.hash_result,32);
    return true;
}

#define HTLS_QUIC_RETRY_TOKEN_TTL_MS 10000U

static bool htls_quic_retry_token_generate(const htls_quic_context_t *context,
        const uint8_t *odcid,size_t odcid_length,
        const uint8_t *scid,size_t scid_length,
        uint8_t *token,size_t *token_length)
{
    if((context==NULL) || (token==NULL) || (token_length==NULL)
            || (odcid_length>HTLS_QUIC_MAX_CID_LENGTH) || (scid_length>HTLS_QUIC_MAX_CID_LENGTH)
            || ((odcid_length>0) && (odcid==NULL)) || ((scid_length>0) && (scid==NULL)))
    {
        return false;
    }
    size_t address_length=context->htls_quic_net.peer_address_length;
    if(address_length>HTLS_NET_ADDRESS_MAX)
    {
        address_length=HTLS_NET_ADDRESS_MAX;
    }
    /* 写入前计算最终长度，避免先越界写入再检查。 */
    size_t required=4+4+1+odcid_length+1+scid_length+1+address_length+16;
    if(required>HTLS_QUIC_MAX_TOKEN_LENGTH)
    {
        return false;
    }
    size_t offset=0;
    token[offset++]='H';
    token[offset++]='T';
    token[offset++]='R';
    token[offset++]='2';
    htls_quic_write_u32(token+offset,(uint32_t)htls_quic_now_ms());
    offset+=4;
    token[offset++]=(uint8_t)odcid_length;
    if(odcid_length>0)
    {
        memcpy(token+offset,odcid,odcid_length);
        offset+=odcid_length;
    }
    token[offset++]=(uint8_t)scid_length;
    if(scid_length>0)
    {
        memcpy(token+offset,scid,scid_length);
        offset+=scid_length;
    }
    token[offset++]=(uint8_t)address_length;
    if(address_length>0)
    {
        memcpy(token+offset,context->htls_quic_net.peer_address,address_length);
        offset+=address_length;
    }
    if((offset+16)>HTLS_QUIC_MAX_TOKEN_LENGTH)
    {
        return false;
    }
    uint8_t mac[32];
    if(!htls_quic_hmac_sha256(context,token,offset,mac))
    {
        return false;
    }
    memcpy(token+offset,mac,16);
    offset+=16;
    *token_length=offset;
    return true;
}

static bool htls_quic_retry_token_validate(const htls_quic_context_t *context,
        const uint8_t *token,size_t token_length,
        const uint8_t *odcid,size_t odcid_length,
        const uint8_t *scid,size_t scid_length,
        uint32_t now_ms)
{
    if((context==NULL) || (token==NULL) || (token_length<27)
            || (memcmp(token,"HTR2",4)!=0) || (odcid_length>HTLS_QUIC_MAX_CID_LENGTH)
            || (scid_length>HTLS_QUIC_MAX_CID_LENGTH))
    {
        return false;
    }
    size_t offset=4;
    uint32_t timestamp=htls_quic_read_u32(token+offset);
    offset+=4;
    uint8_t token_odcid_length=token[offset++];
    if(((size_t)token_odcid_length>odcid_length) || ((offset+token_odcid_length)>token_length)
            || ((odcid_length>0) && (memcmp(token+offset,odcid,token_odcid_length)!=0))
            || (token_odcid_length!=odcid_length))
    {
        return false;
    }
    offset+=token_odcid_length;
    if((offset+1)>token_length)
    {
        return false;
    }
    uint8_t token_scid_length=token[offset++];
    if((token_scid_length>scid_length) || ((offset+token_scid_length)>token_length)
            || ((scid_length>0) && (memcmp(token+offset,scid,token_scid_length)!=0))
            || (token_scid_length!=scid_length))
    {
        return false;
    }
    offset+=token_scid_length;
    if((offset+1)>token_length)
    {
        return false;
    }
    uint8_t token_address_length=token[offset++];
    size_t address_length=context->htls_quic_net.peer_address_length;
    if(address_length>HTLS_NET_ADDRESS_MAX)
    {
        address_length=HTLS_NET_ADDRESS_MAX;
    }
    if((token_address_length>address_length) || ((offset+token_address_length)>token_length)
            || ((address_length>0) && (memcmp(token+offset,context->htls_quic_net.peer_address,token_address_length)!=0))
            || (token_address_length!=address_length))
    {
        return false;
    }
    offset+=token_address_length;
    if(((offset+16)!=token_length))
    {
        return false;
    }
    uint32_t age=now_ms-timestamp;
    if(age>HTLS_QUIC_RETRY_TOKEN_TTL_MS)
    {
        return false;
    }
    uint8_t mac[32];
    if(!htls_quic_hmac_sha256(context,token,offset,mac))
    {
        return false;
    }
    uint8_t difference=0;
    for(size_t i=0; i<16; i++)
    {
        difference|=(uint8_t)(mac[i]^token[offset+i]);
    }
    return difference==0;
}

static bool htls_quic_retry_integrity_tag(const uint8_t *odcid,size_t odcid_length,const uint8_t *retry_packet,size_t retry_length,uint8_t tag[16])
{
    static const uint8_t retry_key[16]= {0xbe,0x0c,0x69,0x0b,0x9f,0x66,0x57,0x5a,0x1d,0x76,0x6b,0x54,0xe3,0x68,0xc8,0x4e};
    static const uint8_t retry_nonce[12]= {0x46,0x15,0x99,0xd3,0x5d,0x63,0x2b,0xf2,0x23,0x98,0x25,0xbb};
    if((odcid==NULL) || (retry_packet==NULL) || (tag==NULL)
            || (odcid_length>HTLS_QUIC_MAX_CID_LENGTH))
    {
        return false;
    }
    uint8_t pseudo[1+HTLS_QUIC_MAX_CID_LENGTH+HTLS_QUIC_MAX_TOKEN_LENGTH+64];
    if((1+odcid_length+retry_length)>sizeof(pseudo))
    {
        return false;
    }
    size_t pseudo_length=0;
    pseudo[pseudo_length++]=(uint8_t)odcid_length;
    if(odcid_length>0)
    {
        memcpy(pseudo+pseudo_length,odcid,odcid_length);
        pseudo_length+=odcid_length;
    }
    memcpy(pseudo+pseudo_length,retry_packet,retry_length);
    pseudo_length+=retry_length;
    haes_gcm_context_t gcm;
    if(haes_gcm_set_key(&gcm,retry_key,128)!=0)
    {
        return false;
    }
    uint8_t dummy=0;
    return haes_gcm_encrypt(&gcm,retry_nonce,sizeof(retry_nonce),pseudo,pseudo_length,&dummy,0,&dummy,tag);
}

static void htls_quic_send_version_negotiation(htls_quic_context_t *context,const htls_quic_packet_header_t *incoming)
{
    htls_quic_packet_header_t header;
    memset(&header,0,sizeof(header));
    header.flags.long_header=true;
    header.type=HTLS_QUIC_PACKET_VERSION_NEGOTIATION;
    header.version=0;
    header.dcid_length=incoming->scid_length;
    memcpy(header.dcid,incoming->scid,incoming->scid_length);
    /* RFC 9000 17.2.1：VN的SCID复制触发包的DCID，DCID复制触发包的SCID。 */
    header.scid_length=incoming->dcid_length;
    memcpy(header.scid,incoming->dcid,incoming->dcid_length);
    header.supported_versions[0]=HTLS_QUIC_VERSION_1;
    header.supported_version_count=1;
    uint8_t packet[128];
    size_t packet_length=0;
    if(htls_quic_packet_header_encode(packet,sizeof(packet),&header,&packet_length))
    {
        if(htls_quic_amplification_allows(context,packet_length)
                && (htls_quic_net_write_counted(context,packet,packet_length)==(int)packet_length))
        {
            context->flags.version_negotiation_sent=true;
            context->version_negotiation_count++;
            htls_quic_touch_send(context,true);
        }
    }
}

static void htls_quic_send_retry(htls_quic_context_t *context,const htls_quic_packet_header_t *incoming)
{
    uint8_t token[HTLS_QUIC_MAX_TOKEN_LENGTH];
    size_t token_length=0;
    if((context->original_dcid_length==0)
            || !htls_quic_retry_token_generate(context,context->original_dcid,context->original_dcid_length,
                                               incoming->scid,incoming->scid_length,token,&token_length))
    {
        return;
    }
    htls_quic_packet_header_t header;
    memset(&header,0,sizeof(header));
    header.flags.long_header=true;
    header.type=HTLS_QUIC_PACKET_RETRY;
    header.version=context->htls_quic_version;
    header.dcid_length=incoming->scid_length;
    memcpy(header.dcid,incoming->scid,incoming->scid_length);
    header.scid_length=context->scid_length;
    memcpy(header.scid,context->scid,context->scid_length);
    header.token_length=token_length;
    memcpy(header.token,token,token_length);
    uint8_t packet[HTLS_QUIC_MAX_TOKEN_LENGTH+64+16];
    size_t packet_length=0;
    if(!htls_quic_packet_header_encode(packet,sizeof(packet),&header,&packet_length))
    {
        return;
    }
    uint8_t integrity_tag[16];
    if(!htls_quic_retry_integrity_tag(context->original_dcid,context->original_dcid_length,packet,packet_length,integrity_tag))
    {
        return;
    }
    memcpy(packet+packet_length,integrity_tag,sizeof(integrity_tag));
    packet_length+=sizeof(integrity_tag);
    if(!htls_quic_amplification_allows(context,packet_length)
            || (htls_quic_net_write_counted(context,packet,packet_length)!=(int)packet_length))
    {
        return;
    }
    context->flags.retry_sent=true;
    context->retry_count++;
    htls_quic_refresh_transport_parameters(context);
    context->flags.initial_read_ready=false;
    context->flags.initial_write_ready=false;
    context->next_packet_number[HTLS_QUIC_PN_SPACE_INITIAL]=0;
    context->largest_received[HTLS_QUIC_PN_SPACE_INITIAL]=0;
    context->received_pn_bitmap[HTLS_QUIC_PN_SPACE_INITIAL]=0;
    if(!htls_quic_derive_initial_keys(context,context->scid,context->scid_length))
    {
        context->htls_quic_state=HTLS_QUIC_STATE_CLOSED;
    }
    htls_quic_touch_send(context,true);
}

static void htls_quic_reset_initial_state(htls_quic_context_t *context)
{
    context->next_packet_number[HTLS_QUIC_PN_SPACE_INITIAL]=0;
    context->largest_received[HTLS_QUIC_PN_SPACE_INITIAL]=0;
    context->received_pn_bitmap[HTLS_QUIC_PN_SPACE_INITIAL]=0;
    context->largest_received_time_us[HTLS_QUIC_PN_SPACE_INITIAL]=0;
    context->crypto_send_offset[0]=0;
    /* 丢弃首写阻塞时残留的待发送CRYPTO，避免重试后按旧偏移重复发送。 */
    htls_quic_pending_crypto_release(&context->pending_crypto[0]);
    htls_quic_crypto_reset(context,0);
    htls_quic_ack_pending_set(context,HTLS_QUIC_PN_SPACE_INITIAL,false);
    context->ack_deadline_us[HTLS_QUIC_PN_SPACE_INITIAL]=0;
}

static bool htls_quic_resend_initial(htls_quic_context_t *context)
{
    if(context->initial_crypto_length==0)
    {
        return false;
    }
    htls_quic_reset_initial_state(context);
    size_t offset=0;
    while(offset<context->initial_crypto_length)
    {
        size_t chunk=context->initial_crypto_length-offset;
        size_t max_chunk=htls_quic_max_send_payload(context);
        if(chunk>max_chunk)
        {
            chunk=max_chunk;
        }
        htls_quic_frame_t frame;
        memset(&frame,0,sizeof(frame));
        frame.type=HTLS_QUIC_FRAME_CRYPTO;
        frame.u.crypto.offset=offset;
        frame.u.crypto.data=context->initial_crypto+offset;
        frame.u.crypto.length=chunk;
        htls_result_t result=htls_quic_send_frame(context,HTLS_QUIC_PACKET_INITIAL,HTLS_QUIC_PN_SPACE_INITIAL,&frame);
        if(result!=HTLS_OK)
        {
            break;
        }
        offset+=chunk;
    }
    context->crypto_send_offset[0]=offset;
    return offset==context->initial_crypto_length;
}

static void htls_quic_handle_retry(htls_quic_context_t *context,const htls_quic_packet_header_t *retry)
{
    if((context->htls_quic_config.role!=HTLS_ROLE_CLIENT) || context->flags.retry_received
            || context->flags.server_packet_received || (retry->scid_length==0)
            || (retry->token_length==0) || (retry->version!=context->htls_quic_version))
    {
        return;
    }
    /* RFC 9000 17.2.5：Retry的DCID必须等于客户端Initial的SCID。 */
    if((retry->dcid_length!=context->scid_length)
            || ((retry->dcid_length>0) && (memcmp(retry->dcid,context->scid,retry->dcid_length)!=0)))
    {
        return;
    }
    context->flags.retry_received=true;
    context->flags.server_packet_received=true;
    context->retry_count++;
    context->dcid_length=retry->scid_length;
    memcpy(context->dcid,retry->scid,retry->scid_length);
    context->retry_token_length=(retry->token_length>context->retry_token_capacity)?context->retry_token_capacity:retry->token_length;
    memcpy(context->retry_token,retry->token,context->retry_token_length);
    context->flags.initial_read_ready=false;
    context->flags.initial_write_ready=false;
    if(htls_quic_derive_initial_keys(context,context->dcid,context->dcid_length))
    {
        (void)htls_quic_resend_initial(context);
    }
    else
    {
        context->htls_quic_state=HTLS_QUIC_STATE_CLOSED;
    }
}

static void htls_quic_handle_version_negotiation(htls_quic_context_t *context,const htls_quic_packet_header_t *negotiation)
{
    if(context->htls_quic_config.role!=HTLS_ROLE_CLIENT)
    {
        return;
    }
    /* RFC 9000 6.2：已处理过服务端报文后不再接受VN；伪造连接ID的VN静默丢弃。 */
    if(context->flags.version_negotiation_received || context->flags.retry_received
            || context->flags.server_packet_received || (context->original_dcid_length==0))
    {
        return;
    }
    if((negotiation->scid_length!=context->original_dcid_length)
            || (memcmp(negotiation->scid,context->original_dcid,negotiation->scid_length)!=0))
    {
        return;
    }
    if((negotiation->dcid_length!=context->scid_length)
            || ((negotiation->dcid_length>0) && (memcmp(negotiation->dcid,context->scid,negotiation->dcid_length)!=0)))
    {
        return;
    }
    bool contains_current=false;
    bool contains_v1=false;
    for(size_t i=0; i<negotiation->supported_version_count; i++)
    {
        if(negotiation->supported_versions[i]==context->htls_quic_version)
        {
            contains_current=true;
        }
        if(negotiation->supported_versions[i]==HTLS_QUIC_VERSION_1)
        {
            contains_v1=true;
        }
    }
    if(contains_current)
    {
        /* RFC 9000 6.2：VN列出了当前版本时必须忽略且不得改变状态。 */
        return;
    }
    context->flags.version_negotiation_received=true;
    context->flags.server_packet_received=true;
    context->version_negotiation_count++;
    if(!contains_v1)
    {
        context->htls_quic_state=HTLS_QUIC_STATE_CLOSED;
        htls_net_close(&context->htls_quic_net);
        htls_ops_emit_connection_close(context->htls_quic_tls,HTLS_OPS_REASON_VERSION_NEGOTIATION,0);
        return;
    }
    context->htls_quic_version=HTLS_QUIC_VERSION_1;
    context->retry_token_length=0;
    context->flags.retry_received=false;
    context->flags.initial_read_ready=false;
    context->flags.initial_write_ready=false;
    /* RFC 9000 6.2：VN后必须更换DCID，避免同salt/DCID/PN 0的密钥复用。 */
    {
        size_t new_length=(context->dcid_length>0)?context->dcid_length:HTLS_QUIC_DEFAULT_CID_LENGTH;
        if(new_length>HTLS_QUIC_MAX_CID_LENGTH)
        {
            new_length=HTLS_QUIC_MAX_CID_LENGTH;
        }
        htls_quic_fill_random(context->dcid,new_length);
        context->dcid_length=new_length;
        context->flags.version_negotiation_dcid_changed=true;
        context->original_dcid_length=new_length;
        memcpy(context->original_dcid,context->dcid,new_length);
    }
    if(htls_quic_derive_initial_keys(context,context->dcid,context->dcid_length))
    {
        (void)htls_quic_resend_initial(context);
    }
    else
    {
        context->htls_quic_state=HTLS_QUIC_STATE_CLOSED;
    }
}

static void htls_quic_send_retire_connection_id(htls_quic_context_t *context,uint64_t sequence)
{
    htls_quic_frame_t frame;
    memset(&frame,0,sizeof(frame));
    frame.type=HTLS_QUIC_FRAME_RETIRE_CONNECTION_ID;
    frame.u.retire_connection_id.sequence=sequence;
    if(htls_quic_send_frame(context,HTLS_QUIC_PACKET_ONE_RTT,HTLS_QUIC_PN_SPACE_APPLICATION,&frame)==HTLS_OK)
    {
        context->retire_connection_id_sent++;
    }
}

static bool htls_quic_handle_new_connection_id(htls_quic_context_t *context,const htls_quic_frame_t *frame)
{
    if((context==NULL) || (frame==NULL))
    {
        return false;
    }
    const uint8_t *cid=frame->u.new_connection_id.cid;
    size_t cid_length=frame->u.new_connection_id.cid_length;
    uint64_t sequence=frame->u.new_connection_id.sequence;
    uint64_t retire_prior_to=frame->u.new_connection_id.retire_prior_to;
    if((cid_length==0) || (cid_length>HTLS_QUIC_MAX_CID_LENGTH) || (retire_prior_to>sequence))
    {
        context->transport_error_code=HTLS_QUIC_ERROR_FRAME_ENCODING_ERROR;
        return false;
    }
    if(context->htls_quic_config.flags.disable_connection_id)
    {
        return true;
    }
    size_t existing_slot=HTLS_QUIC_MAX_PEER_CIDS;
    for(size_t i=0; i<HTLS_QUIC_MAX_PEER_CIDS; i++)
    {
        if(context->peer_cids[i].flags.used && (context->peer_cids[i].htls_quic_cid_sequence==sequence))
        {
            existing_slot=i;
            break;
        }
    }
    if(existing_slot<HTLS_QUIC_MAX_PEER_CIDS)
    {
        if((context->peer_cids[existing_slot].cid_length!=cid_length)
                || (memcmp(context->peer_cids[existing_slot].cid,cid,cid_length)!=0)
                || (memcmp(context->peer_cids[existing_slot].reset_token,frame->u.new_connection_id.reset_token,16)!=0))
        {
            context->transport_error_code=HTLS_QUIC_ERROR_PROTOCOL_VIOLATION;
            return false;
        }
    }
    uint64_t old_retire=context->peer_retire_prior_to;
    uint64_t effective_retire=(retire_prior_to>old_retire)?retire_prior_to:old_retire;
    bool retire_current_sent=false;
    /* 按retire_prior_to淘汰旧CID并回送RETIRE_CONNECTION_ID。 */
    for(size_t i=0; i<HTLS_QUIC_MAX_PEER_CIDS; i++)
    {
        if(context->peer_cids[i].flags.used
                && (context->peer_cids[i].htls_quic_cid_sequence<effective_retire))
        {
            uint64_t retired_sequence=context->peer_cids[i].htls_quic_cid_sequence;
            (void)htls_quic_send_retire_connection_id(context,retired_sequence);
            if(retired_sequence==context->current_peer_cid_sequence)
            {
                retire_current_sent=true;
            }
            memset(&context->peer_cids[i],0,sizeof(context->peer_cids[i]));
            if(context->peer_cid_count>0)
            {
                context->peer_cid_count--;
            }
        }
    }
    bool current_retired=(context->current_peer_cid_sequence<effective_retire);
    if(current_retired && !retire_current_sent)
    {
        (void)htls_quic_send_retire_connection_id(context,context->current_peer_cid_sequence);
        retire_current_sent=true;
    }
    context->peer_retire_prior_to=effective_retire;
    if(existing_slot>=HTLS_QUIC_MAX_PEER_CIDS)
    {
        if(sequence<effective_retire)
        {
            (void)htls_quic_send_retire_connection_id(context,sequence);
        }
        else
        {
            uint64_t active_count=(uint64_t)context->peer_cid_count+((effective_retire==0)?1U:0U);
            if((active_count>=(uint64_t)HTLS_QUIC_MAX_PEER_CIDS)
                    || (active_count>=context->peer_active_cid_limit))
            {
                context->transport_error_code=HTLS_QUIC_ERROR_CONNECTION_ID_LIMIT_ERROR;
                return false;
            }
            size_t slot=HTLS_QUIC_MAX_PEER_CIDS;
            for(size_t i=0; i<HTLS_QUIC_MAX_PEER_CIDS; i++)
            {
                if(!context->peer_cids[i].flags.used)
                {
                    slot=i;
                    break;
                }
            }
            if(slot>=HTLS_QUIC_MAX_PEER_CIDS)
            {
                context->transport_error_code=HTLS_QUIC_ERROR_CONNECTION_ID_LIMIT_ERROR;
                return false;
            }
            context->peer_cids[slot].flags.used=true;
            context->peer_cids[slot].htls_quic_cid_sequence=sequence;
            context->peer_cids[slot].cid_length=cid_length;
            memcpy(context->peer_cids[slot].cid,cid,cid_length);
            memcpy(context->peer_cids[slot].reset_token,frame->u.new_connection_id.reset_token,16);
            context->peer_cid_count++;
        }
    }
    /* 仅当前CID被淘汰时切换，选择未退休的最小sequence CID。 */
    if(current_retired)
    {
        size_t best_slot=HTLS_QUIC_MAX_PEER_CIDS;
        uint64_t best_sequence=0;
        for(size_t i=0; i<HTLS_QUIC_MAX_PEER_CIDS; i++)
        {
            if(!context->peer_cids[i].flags.used
                    || (context->peer_cids[i].htls_quic_cid_sequence<effective_retire))
            {
                continue;
            }
            if((best_slot>=HTLS_QUIC_MAX_PEER_CIDS)
                    || (context->peer_cids[i].htls_quic_cid_sequence<best_sequence))
            {
                best_slot=i;
                best_sequence=context->peer_cids[i].htls_quic_cid_sequence;
            }
        }
        if(best_slot<HTLS_QUIC_MAX_PEER_CIDS)
        {
            context->dcid_length=context->peer_cids[best_slot].cid_length;
            memcpy(context->dcid,context->peer_cids[best_slot].cid,context->dcid_length);
            context->current_peer_cid_sequence=best_sequence;
        }
    }
    return true;
}

static void htls_quic_handle_path_challenge(htls_quic_context_t *context,const htls_quic_frame_t *frame)
{
    context->path_challenge_count++;
    htls_quic_frame_t response;
    memset(&response,0,sizeof(response));
    response.type=HTLS_QUIC_FRAME_PATH_RESPONSE;
    memcpy(response.u.path_challenge.data,frame->u.path_challenge.data,8);
    /* 入队失败时对端会重发PATH_CHALLENGE，可安全丢弃本次响应。 */
    (void)htls_quic_send_control_frame(context,HTLS_QUIC_PACKET_ONE_RTT,HTLS_QUIC_PN_SPACE_APPLICATION,&response,NULL);
}

static void htls_quic_handle_path_response(htls_quic_context_t *context,const htls_quic_frame_t *frame)
{
    context->path_response_count++;
    if(context->flags.migration_pending && (memcmp(frame->u.path_challenge.data,context->path_challenge,8)==0))
    {
        /* RFC 9000 8.2：验证通过后才切换路径，并重置拥塞/RTT状态。 */
        context->htls_quic_net=context->pending_net;
        context->flags.migration_pending=false;
        context->flags.migration_failed=false;
        context->flags.path_validated=true;
        context->congestion_window=htls_quic_initial_cwnd(context);
        context->htls_quic_ssthresh=UINT64_MAX;
        context->flags.rtt_initialized=false;
        context->latest_rtt_us=0;
        context->smoothed_rtt_us=0;
        context->rttvar_us=0;
        context->min_rtt_us=0;
        context->pto_count=0;
        context->flags.in_recovery=false;
        context->bytes_in_flight=0;
    }
}

static bool htls_quic_check_stateless_reset(htls_quic_context_t *context,const uint8_t *data,size_t length)
{
    if((data==NULL) || (length<16) || ((data[0]&0x80)!=0))
    {
        return false;
    }
    const uint8_t *token=data+length-16;
    if(context->flags.peer_stateless_reset_token_valid && (memcmp(context->peer_stateless_reset_token,token,16)==0))
    {
        context->flags.stateless_reset_received=true;
        context->htls_quic_state=HTLS_QUIC_STATE_CLOSED;
        htls_net_close(&context->htls_quic_net);
        htls_ops_emit_connection_close(context->htls_quic_tls,HTLS_OPS_REASON_STATELESS_RESET,0);
        return true;
    }
    if(context->flags.preferred_address_present && (memcmp(context->preferred_address_reset_token,token,16)==0))
    {
        context->flags.stateless_reset_received=true;
        context->htls_quic_state=HTLS_QUIC_STATE_CLOSED;
        htls_net_close(&context->htls_quic_net);
        htls_ops_emit_connection_close(context->htls_quic_tls,HTLS_OPS_REASON_STATELESS_RESET,0);
        return true;
    }
    for(size_t i=0; i<HTLS_QUIC_MAX_PEER_CIDS; i++)
    {
        if(context->peer_cids[i].flags.used && (memcmp(context->peer_cids[i].reset_token,token,16)==0))
        {
            context->flags.stateless_reset_received=true;
            context->htls_quic_state=HTLS_QUIC_STATE_CLOSED;
            htls_net_close(&context->htls_quic_net);
            htls_ops_emit_connection_close(context->htls_quic_tls,HTLS_OPS_REASON_STATELESS_RESET,0);
            return true;
        }
    }
    return false;
}

static bool htls_quic_stream_is_local(const htls_quic_context_t *context,uint64_t stream_id)
{
    uint64_t local_bit=(context->htls_quic_config.role==HTLS_ROLE_CLIENT)?0:1;
    return (stream_id&0x01)==local_bit;
}

static bool htls_quic_stream_is_uni(uint64_t stream_id)
{
    return (stream_id&0x02)!=0;
}

static htls_quic_stream_t *htls_quic_stream_find(htls_quic_context_t *context,uint64_t stream_id)
{
    for(size_t i=0; i<context->htls_quic_stream_count; i++)
    {
        if(context->htls_quic_streams[i].flags.used && (context->htls_quic_streams[i].stream_id==stream_id))
        {
            return &context->htls_quic_streams[i];
        }
    }
    return NULL;
}

static void htls_quic_closed_stream_add(htls_quic_context_t *context,const htls_quic_stream_t *stream)
{
    htls_quic_closed_stream_t *entry=&context->closed_streams[context->closed_stream_next%HTLS_QUIC_CLOSED_HISTORY];
    memset(entry,0,sizeof(*entry));
    entry->flags.used=true;
    entry->stream_id=stream->stream_id;
    entry->final_size=stream->final_size;
    entry->flags.fin=stream->flags.fin_received;
    entry->flags.reset=stream->flags.reset_received;
    context->closed_stream_next=(context->closed_stream_next+1)%HTLS_QUIC_CLOSED_HISTORY;
}

static bool htls_quic_closed_stream_find(const htls_quic_context_t *context,uint64_t stream_id,uint64_t *final_size,bool *fin,bool *reset)
{
    for(size_t i=0; i<HTLS_QUIC_CLOSED_HISTORY; i++)
    {
        const htls_quic_closed_stream_t *entry=&context->closed_streams[i];
        if(entry->flags.used && (entry->stream_id==stream_id))
        {
            if(final_size!=NULL) *final_size=entry->final_size;
            if(fin!=NULL) *fin=entry->flags.fin;
            if(reset!=NULL) *reset=entry->flags.reset;
            return true;
        }
    }
    return false;
}

static bool htls_quic_stream_fully_closed(const htls_quic_stream_t *stream)
{
    bool send_closed=stream->flags.fin_sent || stream->flags.reset_sent;
    bool recv_closed=stream->flags.fin_received || stream->flags.reset_received;
    if(!stream->flags.bidirectional)
    {
        send_closed=stream->flags.local_initiated?(stream->flags.fin_sent || stream->flags.reset_sent):true;
        recv_closed=stream->flags.local_initiated?true:(stream->flags.fin_received || stream->flags.reset_received);
    }
    if(!send_closed || !recv_closed)
    {
        return false;
    }
    if(stream->flags.fin_received && !stream->flags.reset_received)
    {
        if(stream->rx_read_offset<stream->final_size)
        {
            return false;
        }
    }
    return true;
}

static void htls_quic_stream_rx_free(htls_quic_context_t *context,htls_quic_stream_t *stream);
static void htls_quic_stream_send_credit(htls_quic_context_t *context,htls_quic_stream_t *stream);

static void htls_quic_stream_maybe_release(htls_quic_context_t *context,htls_quic_stream_t *stream)
{
    if((stream==NULL) || !stream->flags.used || !htls_quic_stream_fully_closed(stream))
    {
        return;
    }
    if(!stream->flags.local_initiated && (context->remote_stream_count>0))
    {
        context->remote_stream_count--;
    }
    htls_quic_stream_send_credit(context,stream);
    htls_quic_stream_rx_free(context,stream);
    htls_quic_closed_stream_add(context,stream);
    memset(stream,0,sizeof(*stream));
}

static uint64_t htls_quic_stream_initial_send_limit(const htls_quic_context_t *context,const htls_quic_stream_t *stream)
{
    if(!stream->flags.bidirectional)
    {
        return context->peer_max_stream_data_uni;
    }
    return stream->flags.local_initiated?context->peer_max_stream_data_bidi_remote:context->peer_max_stream_data_bidi_local;
}

static htls_quic_stream_t *htls_quic_stream_allocate(htls_quic_context_t *context,uint64_t stream_id,bool local)
{
#if HTLS_ENABLE_INTERNAL_TEST_API
    if(context->flags.stream_alloc_test_fail)
    {
        context->transport_error_code=HTLS_QUIC_ERROR_INTERNAL_ERROR;
        return NULL;
    }
#endif
    for(size_t i=0; i<context->htls_quic_stream_count; i++)
    {
        if(!context->htls_quic_streams[i].flags.used)
        {
            htls_quic_stream_t *stream=&context->htls_quic_streams[i];
            memset(stream,0,sizeof(*stream));
            stream->flags.used=true;
            stream->stream_id=stream_id;
            stream->flags.bidirectional=!htls_quic_stream_is_uni(stream_id);
            stream->flags.local_initiated=local;
            stream->send_limit=htls_quic_stream_initial_send_limit(context,stream);
            stream->recv_limit=htls_quic_stream_data_limit(context);
            if(!local)
            {
                context->remote_stream_count++;
            }
            return stream;
        }
    }
    return NULL;
}

static htls_quic_stream_t *htls_quic_stream_get_or_create(htls_quic_context_t *context,uint64_t stream_id,bool *ok)
{
    *ok=true;
    htls_quic_stream_t *stream=htls_quic_stream_find(context,stream_id);
    if(stream!=NULL)
    {
        return stream;
    }
    bool local=htls_quic_stream_is_local(context,stream_id);
    if(local)
    {
        return NULL;
    }
    bool uni=htls_quic_stream_is_uni(stream_id);
    uint64_t expected=(uni?context->remote_next_uni:context->remote_next_bidi);
    if((stream_id<expected) || (((stream_id-expected)%4)!=0))
    {
        context->transport_error_code=HTLS_QUIC_ERROR_STREAM_STATE_ERROR;
        *ok=false;
        return NULL;
    }
    uint64_t limit=uni?context->local_max_streams_uni:context->local_max_streams_bidi;
    if((stream_id/4)>=limit)
    {
        context->transport_error_code=HTLS_QUIC_ERROR_STREAM_LIMIT_ERROR;
        *ok=false;
        return NULL;
    }
    /* RFC 9000 3.2：收到更高stream_id时隐式打开中间流。 */
    while(expected<stream_id)
    {
        if(htls_quic_stream_allocate(context,expected,false)==NULL)
        {
            *ok=false;
            return NULL;
        }
        expected+=4;
    }
    stream=htls_quic_stream_allocate(context,stream_id,false);
    if(stream==NULL)
    {
        *ok=false;
        return NULL;
    }
    if(uni)
    {
        context->remote_next_uni=stream_id+4;
    }
    else
    {
        context->remote_next_bidi=stream_id+4;
    }
    return stream;
}

static void htls_quic_send_blocked_frames(htls_quic_context_t *context,const htls_quic_stream_t *stream,uint64_t limit)
{
    htls_quic_frame_t frame;
    memset(&frame,0,sizeof(frame));
    frame.type=HTLS_QUIC_FRAME_DATA_BLOCKED;
    frame.u.max_data.maximum=limit;
    /* 阻塞通知属于提示性帧，流控恢复后可依据后续事件重建。 */
    (void)htls_quic_send_frame(context,HTLS_QUIC_PACKET_ONE_RTT,HTLS_QUIC_PN_SPACE_APPLICATION,&frame);
    if(stream!=NULL)
    {
        memset(&frame,0,sizeof(frame));
        frame.type=HTLS_QUIC_FRAME_STREAM_DATA_BLOCKED;
        frame.u.max_stream_data.stream_id=stream->stream_id;
        frame.u.max_stream_data.maximum=limit;
        /* 阻塞通知可在后续发送尝试中重建。 */
        (void)htls_quic_send_frame(context,HTLS_QUIC_PACKET_ONE_RTT,HTLS_QUIC_PN_SPACE_APPLICATION,&frame);
    }
}

static void htls_quic_stream_send_credit(htls_quic_context_t *context,htls_quic_stream_t *stream)
{
    if((stream==NULL) || stream->flags.local_initiated)
    {
        return;
    }
    htls_quic_frame_t frame;
    memset(&frame,0,sizeof(frame));
    if(stream->flags.bidirectional)
    {
        context->local_max_streams_bidi++;
        frame.type=HTLS_QUIC_FRAME_MAX_STREAMS_BIDI;
        frame.u.max_streams.maximum=context->local_max_streams_bidi;
    }
    else
    {
        context->local_max_streams_uni++;
        frame.type=HTLS_QUIC_FRAME_MAX_STREAMS_UNI;
        frame.u.max_streams.maximum=context->local_max_streams_uni;
    }
    /* 流数上限可在后续流创建时重新通告。 */
    (void)htls_quic_send_frame(context,HTLS_QUIC_PACKET_ONE_RTT,HTLS_QUIC_PN_SPACE_APPLICATION,&frame);
}

static void htls_quic_stream_rx_free(htls_quic_context_t *context,htls_quic_stream_t *stream)
{
    if((stream==NULL) || (stream->rx_data==NULL))
    {
        return;
    }
    size_t present_bytes=(stream->rx_capacity+7)/8;
    htls_secure_zero(stream->rx_data,stream->rx_capacity+present_bytes);
    if(stream->flags.rx_heap_allocated)
    {
        hfree(stream->rx_data);
    }
    else
    {
        htls_heap_free(&context->heap,stream->rx_data);
    }
    stream->rx_data=NULL;
    stream->rx_present=NULL;
    stream->rx_capacity=0;
    stream->flags.rx_heap_allocated=false;
}

static bool htls_quic_stream_rx_ensure(htls_quic_context_t *context,htls_quic_stream_t *stream,size_t need)
{
    if((context==NULL) || (stream==NULL) || (need>HTLS_QUIC_STREAM_BUFFER_MAX))
    {
        return false;
    }
    uint64_t limit=stream->recv_limit;
    if(limit>HTLS_QUIC_STREAM_BUFFER_MAX)
    {
        limit=HTLS_QUIC_STREAM_BUFFER_MAX;
    }
    if((limit!=0) && (need>limit))
    {
        return false;
    }
    if(stream->rx_capacity>=need)
    {
        return true;
    }
    size_t capacity=(stream->rx_capacity==0)?HTLS_QUIC_STREAM_BUFFER_SIZE:stream->rx_capacity;
    while(capacity<need)
    {
        size_t next=capacity*2;
        if((limit!=0) && (next>limit))
        {
            next=(size_t)limit;
        }
        if(next<=capacity)
        {
            capacity=(size_t)limit;
            break;
        }
        capacity=next;
        if(capacity>=HTLS_QUIC_STREAM_BUFFER_MAX)
        {
            capacity=HTLS_QUIC_STREAM_BUFFER_MAX;
            break;
        }
    }
    if(capacity<need)
    {
        return false;
    }
    size_t present_bytes=(capacity+7)/8;
    uint8_t *data=NULL;
    bool heap_allocated=false;
    if(context->heap.initialized)
    {
        data=(uint8_t *)htls_heap_alloc(&context->heap,capacity+present_bytes);
    }
    if(data==NULL)
    {
        data=(uint8_t *)hmalloc(capacity+present_bytes);
        heap_allocated=true;
    }
    if(data==NULL)
    {
        return false;
    }
    memset(data,0,capacity+present_bytes);
    if(stream->rx_data!=NULL)
    {
        size_t old_present=(stream->rx_capacity+7)/8;
        memcpy(data,stream->rx_data,stream->rx_capacity);
        memcpy(data+capacity,stream->rx_present,old_present);
        htls_secure_zero(stream->rx_data,stream->rx_capacity+old_present);
        if(stream->flags.rx_heap_allocated)
        {
            hfree(stream->rx_data);
        }
        else
        {
            htls_heap_free(&context->heap,stream->rx_data);
        }
    }
    stream->rx_data=data;
    stream->rx_present=data+capacity;
    stream->rx_capacity=capacity;
    stream->flags.rx_heap_allocated=heap_allocated;
    return true;
}

static bool htls_quic_stream_present_get(const htls_quic_stream_t *stream,size_t index)
{
    if((stream->rx_present==NULL) || (index>=stream->rx_capacity))
    {
        return false;
    }
    return ((stream->rx_present[index>>3]>>(index&7))&1)!=0;
}

static void htls_quic_stream_present_set(htls_quic_stream_t *stream,size_t index)
{
    if((stream->rx_present!=NULL) && (index<stream->rx_capacity))
    {
        stream->rx_present[index>>3]|=(uint8_t)(1U<<(index&7));
    }
}

static void htls_quic_stream_compact(htls_quic_stream_t *stream)
{
    if((stream==NULL) || (stream->rx_data==NULL) || (stream->rx_read_offset<=stream->rx_base))
    {
        return;
    }
    uint64_t shift64=stream->rx_read_offset-stream->rx_base;
    if(shift64>=stream->rx_capacity)
    {
        memset(stream->rx_data,0,stream->rx_capacity);
        memset(stream->rx_present,0,(stream->rx_capacity+7)/8);
        stream->rx_base=stream->rx_read_offset;
        return;
    }
    size_t shift=(size_t)shift64;
    memmove(stream->rx_data,stream->rx_data+shift,stream->rx_capacity-shift);
    memset(stream->rx_data+(stream->rx_capacity-shift),0,shift);
    for(size_t i=0; (i+shift)<stream->rx_capacity; i++)
    {
        if(htls_quic_stream_present_get(stream,i+shift))
        {
            stream->rx_present[i>>3]|=(uint8_t)(1U<<(i&7));
        }
        else
        {
            stream->rx_present[i>>3]&=(uint8_t)~(1U<<(i&7));
        }
    }
    for(size_t i=(stream->rx_capacity-shift); i<stream->rx_capacity; i++)
    {
        stream->rx_present[i>>3]&=(uint8_t)~(1U<<(i&7));
    }
    stream->rx_base+=shift;
}

static bool htls_quic_stream_receive(htls_quic_context_t *context,const htls_quic_frame_t *frame)
{
    bool ok=false;
    uint64_t frame_start=frame->u.stream.offset;
    uint64_t frame_end=frame_start+frame->u.stream.length;
    if(frame_end<frame_start)
    {
        context->transport_error_code=HTLS_QUIC_ERROR_FRAME_ENCODING_ERROR;
        return false;
    }
    htls_quic_stream_t *stream=htls_quic_stream_find(context,frame->u.stream.stream_id);
    if(stream==NULL)
    {
        uint64_t closed_final=0;
        bool closed_fin=false;
        bool closed_reset=false;
        if(htls_quic_closed_stream_find(context,frame->u.stream.stream_id,&closed_final,&closed_fin,&closed_reset))
        {
            /* 已关闭流：只允许不超出final_size的迟到数据，静默忽略。 */
            if((frame_end>closed_final) || (frame->u.stream.flags.fin && (frame_end!=closed_final)))
            {
                context->transport_error_code=HTLS_QUIC_ERROR_FINAL_SIZE_ERROR;
                return false;
            }
            return true;
        }
        bool local=htls_quic_stream_is_local(context,frame->u.stream.stream_id);
        uint64_t next=local?context->local_next_bidi:context->remote_next_bidi;
        if(htls_quic_stream_is_uni(frame->u.stream.stream_id))
        {
            next=local?context->local_next_uni:context->remote_next_uni;
        }
        if(frame->u.stream.stream_id<next)
        {
            /* 历史已淘汰的已关闭流：忽略迟到帧。 */
            return true;
        }
    }
    stream=htls_quic_stream_get_or_create(context,frame->u.stream.stream_id,&ok);
    if(!ok || (stream==NULL))
    {
        return false;
    }
    if(stream->flags.reset_received)
    {
        if((frame_end>stream->final_size) || (frame->u.stream.flags.fin && (frame_end!=stream->final_size)))
        {
            context->transport_error_code=HTLS_QUIC_ERROR_FINAL_SIZE_ERROR;
            return false;
        }
        return true;
    }
    if(frame_end>stream->recv_limit)
    {
        context->transport_error_code=HTLS_QUIC_ERROR_FLOW_CONTROL_ERROR;
        return false;
    }
    if(stream->flags.fin_received)
    {
        if((frame->u.stream.flags.fin && (frame_end!=stream->final_size)) || (frame_end>stream->final_size))
        {
            context->transport_error_code=HTLS_QUIC_ERROR_FINAL_SIZE_ERROR;
            return false;
        }
    }
    if(frame->u.stream.flags.fin && (frame_end<stream->recv_highest))
    {
        /* FIN final_size不得小于已收到数据的最高偏移。 */
        context->transport_error_code=HTLS_QUIC_ERROR_FINAL_SIZE_ERROR;
        return false;
    }
    uint64_t new_highest=(frame_end>stream->recv_highest)?frame_end:stream->recv_highest;
    uint64_t delta=new_highest-stream->recv_highest;
    if((delta>context->local_max_data) || (context->recv_data_total>(context->local_max_data-delta)))
    {
        context->transport_error_code=HTLS_QUIC_ERROR_FLOW_CONTROL_ERROR;
        return false;
    }
    if((stream->rx_capacity==0) || (frame_end>(stream->rx_base+stream->rx_capacity)))
    {
        htls_quic_stream_compact(stream);
    }
    if(frame_end>(stream->rx_base+stream->rx_capacity))
    {
        size_t need=(size_t)(frame_end-stream->rx_base);
        if(!htls_quic_stream_rx_ensure(context,stream,need))
        {
            context->transport_error_code=HTLS_QUIC_ERROR_INTERNAL_ERROR;
            return false;
        }
    }
    uint64_t copy_start=(frame_start>stream->rx_base)?frame_start:stream->rx_base;
    if(copy_start<frame_end)
    {
        uint64_t new_bytes=0;
        for(uint64_t absolute=copy_start; absolute<frame_end; absolute++)
        {
            size_t index=(size_t)(absolute-stream->rx_base);
            if(!htls_quic_stream_present_get(stream,index))
            {
                stream->rx_data[index]=frame->u.stream.data[absolute-frame_start];
                htls_quic_stream_present_set(stream,index);
                new_bytes++;
            }
        }
        stream->recv_data+=new_bytes;
    }
    context->recv_data_total+=delta;
    stream->recv_highest=new_highest;
    if(frame->u.stream.flags.fin)
    {
        stream->flags.fin_received=true;
        stream->final_size=frame_end;
    }
    while((stream->recv_offset<(stream->rx_base+stream->rx_capacity))
            && htls_quic_stream_present_get(stream,(size_t)(stream->recv_offset-stream->rx_base)))
    {
        stream->recv_offset++;
    }
    htls_quic_stream_maybe_release(context,stream);
    return true;
}

static bool htls_quic_stream_reset_received(htls_quic_context_t *context,const htls_quic_frame_t *frame)
{
    bool ok=false;
    htls_quic_stream_t *stream=htls_quic_stream_find(context,frame->u.reset_stream.stream_id);
    if(stream==NULL)
    {
        uint64_t closed_final=0;
        if(htls_quic_closed_stream_find(context,frame->u.reset_stream.stream_id,&closed_final,NULL,NULL))
        {
            if(frame->u.reset_stream.final_size!=closed_final)
            {
                context->transport_error_code=HTLS_QUIC_ERROR_FINAL_SIZE_ERROR;
                return false;
            }
            return true;
        }
        bool local=htls_quic_stream_is_local(context,frame->u.reset_stream.stream_id);
        uint64_t next=local?context->local_next_bidi:context->remote_next_bidi;
        if(htls_quic_stream_is_uni(frame->u.reset_stream.stream_id))
        {
            next=local?context->local_next_uni:context->remote_next_uni;
        }
        if(frame->u.reset_stream.stream_id<next)
        {
            return true;
        }
    }
    stream=htls_quic_stream_get_or_create(context,frame->u.reset_stream.stream_id,&ok);
    if(!ok || (stream==NULL))
    {
        return false;
    }
    uint64_t final_size=frame->u.reset_stream.final_size;
    if(stream->flags.reset_received)
    {
        if(final_size!=stream->final_size)
        {
            context->transport_error_code=HTLS_QUIC_ERROR_FINAL_SIZE_ERROR;
            return false;
        }
        return true;
    }
    if(stream->flags.fin_received)
    {
        if(final_size!=stream->final_size)
        {
            context->transport_error_code=HTLS_QUIC_ERROR_FINAL_SIZE_ERROR;
            return false;
        }
        return true;
    }
    if(final_size<stream->recv_highest)
    {
        context->transport_error_code=HTLS_QUIC_ERROR_FINAL_SIZE_ERROR;
        return false;
    }
    if(final_size>stream->recv_limit)
    {
        context->transport_error_code=HTLS_QUIC_ERROR_FLOW_CONTROL_ERROR;
        return false;
    }
    uint64_t extra=final_size-stream->recv_highest;
    if((extra>context->local_max_data) || (context->recv_data_total>(context->local_max_data-extra)))
    {
        context->transport_error_code=HTLS_QUIC_ERROR_FLOW_CONTROL_ERROR;
        return false;
    }
    context->recv_data_total+=extra;
    stream->recv_highest=final_size;
    stream->final_size=final_size;
    stream->flags.reset_received=true;
    stream->reset_error_code=frame->u.reset_stream.error_code;
    htls_quic_stream_maybe_release(context,stream);
    return true;
}

static void htls_quic_handle_stream(htls_quic_context_t *context,const htls_quic_frame_t *frame)
{
    if(!htls_quic_stream_receive(context,frame))
    {
        uint64_t code=(context->transport_error_code!=0)?context->transport_error_code:HTLS_QUIC_ERROR_INTERNAL_ERROR;
        htls_quic_transport_close(context,code,frame->type);
    }
}

static void htls_quic_handle_reset_stream(htls_quic_context_t *context,const htls_quic_frame_t *frame)
{
    if(!htls_quic_stream_reset_received(context,frame))
    {
        uint64_t code=(context->transport_error_code!=0)?context->transport_error_code:HTLS_QUIC_ERROR_INTERNAL_ERROR;
        htls_quic_transport_close(context,code,frame->type);
    }
}

static void htls_quic_handle_stop_sending(htls_quic_context_t *context,const htls_quic_frame_t *frame)
{
    bool ok=false;
    htls_quic_stream_t *stream=htls_quic_stream_find(context,frame->u.stop_sending.stream_id);
    if(stream==NULL)
    {
        uint64_t closed_final=0;
        if(htls_quic_closed_stream_find(context,frame->u.stop_sending.stream_id,&closed_final,NULL,NULL))
        {
            return;
        }
        bool local=htls_quic_stream_is_local(context,frame->u.stop_sending.stream_id);
        uint64_t next=local?context->local_next_bidi:context->remote_next_bidi;
        if(htls_quic_stream_is_uni(frame->u.stop_sending.stream_id))
        {
            next=local?context->local_next_uni:context->remote_next_uni;
        }
        if(frame->u.stop_sending.stream_id<next)
        {
            return;
        }
    }
    stream=htls_quic_stream_get_or_create(context,frame->u.stop_sending.stream_id,&ok);
    if(!ok || (stream==NULL) || stream->flags.reset_sent || stream->flags.fin_sent)
    {
        return;
    }
    if(!stream->flags.bidirectional && !stream->flags.local_initiated)
    {
        /* 对端单向流的接收侧没有发送方向，STOP_SENDING非法。 */
        htls_quic_transport_close(context,HTLS_QUIC_ERROR_STREAM_STATE_ERROR,frame->type);
        return;
    }
    htls_quic_frame_t reset;
    memset(&reset,0,sizeof(reset));
    reset.type=HTLS_QUIC_FRAME_RESET_STREAM;
    reset.u.reset_stream.stream_id=stream->stream_id;
    reset.u.reset_stream.error_code=frame->u.stop_sending.error_code;
    reset.u.reset_stream.final_size=stream->send_offset;
    /* 对端可重发STOP_SENDING；重置状态保留，不依赖本次发送成功。 */
    (void)htls_quic_send_frame(context,HTLS_QUIC_PACKET_ONE_RTT,HTLS_QUIC_PN_SPACE_APPLICATION,&reset);
    stream->flags.reset_sent=true;
    stream->reset_error_code=frame->u.stop_sending.error_code;
    htls_quic_stream_maybe_release(context,stream);
}

static void htls_quic_handle_max_data(htls_quic_context_t *context,const htls_quic_frame_t *frame)
{
    if(frame->u.max_data.maximum>context->peer_max_data)
    {
        context->peer_max_data=frame->u.max_data.maximum;
    }
}

static void htls_quic_handle_max_stream_data(htls_quic_context_t *context,const htls_quic_frame_t *frame)
{
    htls_quic_stream_t *stream=htls_quic_stream_find(context,frame->u.max_stream_data.stream_id);
    if(stream==NULL)
    {
        return;
    }
    if(!stream->flags.bidirectional && !stream->flags.local_initiated)
    {
        /* 对端单向流的接收侧没有发送方向，MAX_STREAM_DATA非法。 */
        htls_quic_transport_close(context,HTLS_QUIC_ERROR_STREAM_STATE_ERROR,frame->type);
        return;
    }
    if(frame->u.max_stream_data.maximum>stream->send_limit)
    {
        stream->send_limit=frame->u.max_stream_data.maximum;
    }
}

static void htls_quic_handle_max_streams(htls_quic_context_t *context,const htls_quic_frame_t *frame)
{
    if((frame->type==HTLS_QUIC_FRAME_MAX_STREAMS_BIDI) && (frame->u.max_streams.maximum>context->peer_max_streams_bidi))
    {
        context->peer_max_streams_bidi=frame->u.max_streams.maximum;
    }
    else if((frame->type==HTLS_QUIC_FRAME_MAX_STREAMS_UNI) && (frame->u.max_streams.maximum>context->peer_max_streams_uni))
    {
        context->peer_max_streams_uni=frame->u.max_streams.maximum;
    }
}

static bool htls_quic_transport_parameter_uint(const uint8_t *data,size_t length,uint64_t *value)
{
    size_t consumed=0;
    if((data==NULL) || (value==NULL) || (length==0))
    {
        return false;
    }
    if(!htls_quic_varint_decode(data,length,value,&consumed))
    {
        return false;
    }
    return consumed==length;
}

static bool htls_quic_parse_transport_parameters(htls_quic_context_t *context)
{
    if((context==NULL) || (context->htls_quic_tls==NULL)
            || (context->htls_quic_tls->quic_peer_transport_parameters_length==0))
    {
        return false;
    }
    const uint8_t *data=context->htls_quic_tls->quic_peer_transport_parameters;
    size_t length=context->htls_quic_tls->quic_peer_transport_parameters_length;
    size_t offset=0;
    uint64_t seen_ids[sizeof(context->htls_quic_tls->quic_peer_transport_parameters)/2];
    size_t seen_count=0;
    bool is_server=(context->htls_quic_config.role==HTLS_ROLE_SERVER);
    bool has_odcid=false;
    bool has_initial_scid=false;
    bool has_retry_scid=false;
    while(offset<length)
    {
        uint64_t id=0;
        uint64_t value_length64=0;
        size_t consumed=0;
        if(!htls_quic_varint_decode(data+offset,length-offset,&id,&consumed))
        {
            return false;
        }
        offset+=consumed;
        if(!htls_quic_varint_decode(data+offset,length-offset,&value_length64,&consumed))
        {
            return false;
        }
        offset+=consumed;
        if((value_length64>(uint64_t)(length-offset)))
        {
            return false;
        }
        size_t value_length=(size_t)value_length64;
        bool duplicate=false;
        for(size_t i=0; i<seen_count; i++)
        {
            if(seen_ids[i]==id)
            {
                duplicate=true;
                break;
            }
        }
        if(duplicate || (seen_count>=(sizeof(seen_ids)/sizeof(seen_ids[0]))))
        {
            return false;
        }
        seen_ids[seen_count++]=id;
        const uint8_t *value_data=data+offset;
        if(id==0x00)
        {
            /* 仅服务端可发送original_destination_connection_id。 */
            if(is_server || (value_length!=context->original_dcid_length)
                    || ((value_length>0) && (memcmp(value_data,context->original_dcid,value_length)!=0)))
            {
                return false;
            }
            has_odcid=true;
        }
        else if(id==0x01)
        {
            uint64_t value=0;
            if(!htls_quic_transport_parameter_uint(value_data,value_length,&value))
            {
                return false;
            }
            context->peer_max_idle_timeout_ms=value;
        }
        else if(id==0x02)
        {
            /* stateless_reset_token仅由服务端发送，长度固定16字节。 */
            if(is_server || (value_length!=16))
            {
                return false;
            }
            memcpy(context->peer_stateless_reset_token,value_data,16);
            context->flags.peer_stateless_reset_token_valid=true;
        }
        else if(id==0x03)
        {
            uint64_t value=0;
            if(!htls_quic_transport_parameter_uint(value_data,value_length,&value)
                    || (value<1200) || (value>65527))
            {
                return false;
            }
            context->peer_max_udp_payload_size=value;
        }
        else if((id==0x04) || (id==0x05) || (id==0x06) || (id==0x07) || (id==0x08) || (id==0x09))
        {
            uint64_t value=0;
            if(!htls_quic_transport_parameter_uint(value_data,value_length,&value))
            {
                return false;
            }
            switch(id)
            {
            case 0x04:
                context->peer_max_data=value;
                break;
            case 0x05:
                context->peer_max_stream_data_bidi_local=value;
                break;
            case 0x06:
                context->peer_max_stream_data_bidi_remote=value;
                break;
            case 0x07:
                context->peer_max_stream_data_uni=value;
                break;
            case 0x08:
                context->peer_max_streams_bidi=value;
                break;
            case 0x09:
                context->peer_max_streams_uni=value;
                break;
            default:
                break;
            }
        }
        else if(id==0x0a)
        {
            uint64_t value=0;
            if(!htls_quic_transport_parameter_uint(value_data,value_length,&value) || (value>20))
            {
                return false;
            }
            context->peer_ack_delay_exponent=value;
        }
        else if(id==0x0b)
        {
            uint64_t value=0;
            if(!htls_quic_transport_parameter_uint(value_data,value_length,&value)
                    || (value>=(UINT64_C(1)<<14)))
            {
                return false;
            }
            context->peer_max_ack_delay_ms=value;
        }
        else if(id==0x0c)
        {
            /* disable_active_migration必须为零长度。 */
            if(value_length!=0)
            {
                return false;
            }
            context->flags.peer_disable_active_migration=true;
        }
        else if(id==0x0d)
        {
            /* preferred_address仅服务端可发送，长度与CID长度必须严格匹配。 */
            if(is_server || (value_length<(4+2+16+2+1)))
            {
                return false;
            }
            size_t cid_length=value_data[24];
            if((cid_length==0) || (cid_length>HTLS_QUIC_MAX_CID_LENGTH)
                    || (value_length!=(4+2+16+2+1+cid_length+16)))
            {
                return false;
            }
            memcpy(context->preferred_address_ipv4,value_data,4);
            context->preferred_address_port=(uint16_t)(((uint16_t)value_data[4]<<8)|value_data[5]);
            context->preferred_address_cid_length=cid_length;
            memcpy(context->preferred_address_cid,value_data+25,cid_length);
            memcpy(context->preferred_address_reset_token,value_data+25+cid_length,16);
            context->flags.preferred_address_present=true;
        }
        else if(id==0x0e)
        {
            uint64_t value=0;
            if(!htls_quic_transport_parameter_uint(value_data,value_length,&value) || (value<2))
            {
                return false;
            }
            context->peer_active_cid_limit=(value>(uint64_t)HTLS_QUIC_MAX_PEER_CIDS)?(uint64_t)HTLS_QUIC_MAX_PEER_CIDS:value;
        }
        else if(id==0x0f)
        {
            /* initial_source_connection_id必须等于对端使用的SCID。 */
            if((value_length!=context->dcid_length)
                    || ((value_length>0) && (memcmp(value_data,context->dcid,value_length)!=0)))
            {
                return false;
            }
            has_initial_scid=true;
        }
        else if(id==0x10)
        {
            /* 仅服务端（且发送过Retry）可发送retry_source_connection_id。 */
            if(is_server || !context->flags.retry_received || (value_length!=context->dcid_length)
                    || ((value_length>0) && (memcmp(value_data,context->dcid,value_length)!=0)))
            {
                return false;
            }
            has_retry_scid=true;
        }
        offset+=value_length;
    }
    if(context->local_advertised_max_data==0)
    {
        context->local_advertised_max_data=context->local_max_data;
    }
    htls_quic_refresh_idle_deadline(context);
    /* 参数到达前分配的流，按发起方向补齐初始流级发送限额。 */
    for(size_t i=0; i<context->htls_quic_stream_count; i++)
    {
        htls_quic_stream_t *stream=&context->htls_quic_streams[i];
        if(!stream->flags.used || (stream->send_limit!=0)
                || (!stream->flags.bidirectional && !stream->flags.local_initiated))
        {
            continue;
        }
        stream->send_limit=htls_quic_stream_initial_send_limit(context,stream);
    }
    if(!has_initial_scid)
    {
        return false;
    }
    if(!is_server)
    {
        if(!has_odcid)
        {
            return false;
        }
        if(context->flags.retry_received && !has_retry_scid)
        {
            return false;
        }
    }
    return true;
}


static bool htls_quic_handle_new_session_ticket(htls_quic_context_t *context,const uint8_t *data,size_t length)
{
    if((context==NULL) || (context->htls_quic_tls==NULL) || (data==NULL) || (length<4))
    {
        return true;
    }
    if(htls_session_cache_store_tls13_new_session_ticket(context->htls_quic_tls,data+4,length-4))
    {
        htls_ops_emit_ticket_received(context->htls_quic_tls);
    }
    return true;
}

static uint8_t htls_quic_header_level(const htls_quic_packet_header_t *header)
{
    if(header->type==HTLS_QUIC_PACKET_INITIAL)
    {
        return 0;
    }
    if(header->type==HTLS_QUIC_PACKET_ZERO_RTT)
    {
        return 1;
    }
    if(header->type==HTLS_QUIC_PACKET_HANDSHAKE)
    {
        return 2;
    }
    return 3;
}

static bool htls_quic_packet_is_duplicate(const htls_quic_context_t *context,htls_quic_packet_number_space_t space,uint64_t packet_number)
{
    uint64_t largest=context->largest_received[space];
    if(packet_number>largest)
    {
        return false;
    }
    uint64_t delta=largest-packet_number;
    if(delta>=64)
    {
        return true;
    }
    return ((context->received_pn_bitmap[space]>>delta)&1)!=0;
}

static void htls_quic_received_pn_update(htls_quic_context_t *context,htls_quic_packet_number_space_t space,uint64_t packet_number,uint64_t now_us)
{
    uint64_t largest=context->largest_received[space];
    if(packet_number>largest)
    {
        uint64_t shift=packet_number-largest;
        if(shift>=64)
        {
            context->received_pn_bitmap[space]=0;
        }
        else
        {
            context->received_pn_bitmap[space]<<=shift;
        }
        context->received_pn_bitmap[space]|=1;
        context->largest_received[space]=packet_number;
    }
    else
    {
        uint64_t delta=largest-packet_number;
        if(delta<64)
        {
            context->received_pn_bitmap[space]|=(UINT64_C(1)<<delta);
        }
    }
    context->largest_received_time_us[space]=now_us;
}

static void htls_quic_crypto_buffer_free(htls_quic_context_t *context,uint8_t level)
{
    if((context==NULL) || (level>3))
    {
        return;
    }
    htls_quic_crypto_buffer_t *buffer=&context->crypto_receive[level];
    if(buffer->data!=NULL)
    {
        size_t present_bytes=(buffer->capacity+7)/8;
        htls_secure_zero(buffer->data,buffer->capacity+present_bytes);
        if(buffer->flags.heap_allocated)
        {
            hfree(buffer->data);
        }
        else
        {
            htls_heap_free(&context->heap,buffer->data);
        }
    }
    buffer->data=NULL;
    buffer->present=NULL;
    buffer->capacity=0;
    buffer->flags.heap_allocated=false;
}

static bool htls_quic_crypto_buffer_ensure(htls_quic_context_t *context,uint8_t level,size_t need)
{
    if((context==NULL) || (level>3) || (need>HTLS_QUIC_CRYPTO_BUFFER_MAX))
    {
        return false;
    }
    htls_quic_crypto_buffer_t *buffer=&context->crypto_receive[level];
    if(buffer->capacity>=need)
    {
        return true;
    }
    size_t capacity=(buffer->capacity==0)?HTLS_QUIC_CRYPTO_BUFFER_INITIAL:buffer->capacity;
    while(capacity<need)
    {
        if(capacity>(HTLS_QUIC_CRYPTO_BUFFER_MAX/2))
        {
            capacity=HTLS_QUIC_CRYPTO_BUFFER_MAX;
            break;
        }
        capacity*=2;
    }
    if(capacity>HTLS_QUIC_CRYPTO_BUFFER_MAX)
    {
        capacity=HTLS_QUIC_CRYPTO_BUFFER_MAX;
    }
    size_t present_bytes=(capacity+7)/8;
    uint8_t *data=NULL;
    bool heap_allocated=false;
    if(context->heap.initialized)
    {
        data=(uint8_t *)htls_heap_alloc(&context->heap,capacity+present_bytes);
    }
    if(data==NULL)
    {
        data=(uint8_t *)hmalloc(capacity+present_bytes);
        heap_allocated=true;
    }
    if(data==NULL)
    {
        return false;
    }
    memset(data,0,capacity+present_bytes);
    if(buffer->data!=NULL)
    {
        size_t old_present=(buffer->capacity+7)/8;
        memcpy(data,buffer->data,buffer->capacity);
        memcpy(data+capacity,buffer->present,old_present);
        htls_secure_zero(buffer->data,buffer->capacity+old_present);
        if(buffer->flags.heap_allocated)
        {
            hfree(buffer->data);
        }
        else
        {
            htls_heap_free(&context->heap,buffer->data);
        }
    }
    buffer->data=data;
    buffer->present=data+capacity;
    buffer->capacity=capacity;
    buffer->flags.heap_allocated=heap_allocated;
    return true;
}

static bool htls_quic_crypto_present_get(const htls_quic_context_t *context,uint8_t level,size_t index)
{
    const htls_quic_crypto_buffer_t *buffer=&context->crypto_receive[level];
    if((buffer->present==NULL) || (index>=buffer->capacity))
    {
        return false;
    }
    return ((buffer->present[index>>3]>>(index&7))&1)!=0;
}

static void htls_quic_crypto_present_set(htls_quic_context_t *context,uint8_t level,size_t index)
{
    htls_quic_crypto_buffer_t *buffer=&context->crypto_receive[level];
    if((buffer->present!=NULL) && (index<buffer->capacity))
    {
        buffer->present[index>>3]|=(uint8_t)(1U<<(index&7));
    }
}

static void htls_quic_crypto_compact(htls_quic_context_t *context,uint8_t level)
{
    htls_quic_crypto_buffer_t *buffer=&context->crypto_receive[level];
    uint64_t consumed_abs=context->crypto_receive_offset[level];
    uint64_t base=buffer->base_offset;
    if((consumed_abs<=base) || (buffer->capacity==0) || (buffer->data==NULL) || (buffer->present==NULL))
    {
        return;
    }
    uint64_t consumed64=consumed_abs-base;
    if(consumed64>=buffer->capacity)
    {
        memset(buffer->data,0,buffer->capacity);
        memset(buffer->present,0,(buffer->capacity+7)/8);
        buffer->base_offset=consumed_abs;
        return;
    }
    size_t consumed=(size_t)consumed64;
    size_t remaining=buffer->capacity-consumed;
    memmove(buffer->data,buffer->data+consumed,remaining);
    memset(buffer->data+remaining,0,consumed);
    /*
     * present位图左移consumed位。按目标字节升序处理：源位索引等于目标索引加
     * consumed，因此源字节不小于目标字节；读取目标字节时其源字节尚未被覆盖。
     */
    size_t present_bytes=(buffer->capacity+7)/8;
    for(size_t i=0; i<present_bytes; i++)
    {
        uint8_t value=0;
        for(size_t bit=0; bit<8; bit++)
        {
            size_t dst=(i*8)+bit;
            size_t src=dst+consumed;
            if(src>=buffer->capacity)
            {
                break;
            }
            if(htls_quic_crypto_present_get(context,level,src))
            {
                value|=(uint8_t)(1U<<bit);
            }
        }
        buffer->present[i]=value;
    }
    buffer->base_offset=consumed_abs;
}

static bool htls_quic_crypto_receive(htls_quic_context_t *context,uint8_t level,uint64_t offset,const uint8_t *data,size_t length)
{
    if((context==NULL) || (data==NULL) || (level>3))
    {
        return false;
    }
    htls_quic_crypto_buffer_t *buffer=&context->crypto_receive[level];
    uint64_t base=buffer->base_offset;
    if(offset<base)
    {
        /* 已消费前缀：整段重复直接忽略，部分重叠时裁剪到窗口起点。 */
        uint64_t skip=base-offset;
        if(skip>=(uint64_t)length)
        {
            return true;
        }
        offset=base;
        data+=(size_t)skip;
        length-=(size_t)skip;
    }
    if(offset>(UINT64_MAX-length))
    {
        return false;
    }
    uint64_t relative=offset-base;
    if((relative+length)>HTLS_QUIC_CRYPTO_BUFFER_MAX)
    {
        return false;
    }
    if(!htls_quic_crypto_buffer_ensure(context,level,(size_t)(relative+length)))
    {
        return false;
    }
    buffer=&context->crypto_receive[level];
    for(size_t i=0; i<length; i++)
    {
        size_t index=(size_t)(relative+i);
        if(!htls_quic_crypto_present_get(context,level,index))
        {
            buffer->data[index]=data[i];
            htls_quic_crypto_present_set(context,level,index);
        }
    }
    size_t consumed_index=0;
    if(context->crypto_receive_offset[level]>base)
    {
        consumed_index=(size_t)(context->crypto_receive_offset[level]-base);
    }
    size_t contiguous=consumed_index;
    while((contiguous<buffer->capacity) && htls_quic_crypto_present_get(context,level,contiguous))
    {
        contiguous++;
    }
    if(level==3)
    {
        size_t start=consumed_index;
        while((start+4)<=contiguous)
        {
            uint8_t *message=buffer->data+start;
            size_t message_length=4+(((size_t)message[1]<<16)|((size_t)message[2]<<8)|message[3]);
            if((message_length>buffer->capacity) || ((start+message_length)>contiguous))
            {
                break;
            }
            if(message[0]==HTLS_HANDSHAKE_NEW_SESSION_TICKET)
            {
                (void)htls_quic_handle_new_session_ticket(context,message,message_length);
            }
            else if(message[0]==HTLS_HANDSHAKE_KEY_UPDATE)
            {
                /* RFC 9001 6.1：QUIC不使用TLS KeyUpdate，只在完整消息到达后忽略。 */
            }
            else if(!htls_quic_tls_input(context,level,message,message_length))
            {
                return false;
            }
            start+=message_length;
            context->crypto_receive_offset[level]=base+start;
        }
    }
    else if(contiguous>consumed_index)
    {
        size_t chunk=contiguous-consumed_index;
        if(!htls_quic_tls_input(context,level,buffer->data+consumed_index,chunk))
        {
            return false;
        }
        context->crypto_receive_offset[level]=base+contiguous;
    }
    /* 压缩已消费前缀，使缓冲上限约束未消费窗口而非连接累计字节数。 */
    htls_quic_crypto_compact(context,level);
    return true;
}

static void htls_quic_crypto_reset(htls_quic_context_t *context,uint8_t level)
{
    if((context!=NULL) && (level<=3))
    {
        htls_quic_crypto_buffer_t *buffer=&context->crypto_receive[level];
        if(buffer->present!=NULL)
        {
            memset(buffer->present,0,(buffer->capacity+7)/8);
        }
        context->crypto_receive_offset[level]=0;
        buffer->base_offset=0;
    }
}

static bool htls_quic_frame_allowed_for_level(uint8_t level,uint8_t type)
{
    if(level==3)
    {
        return true;
    }
    if((level==0) || (level==2))
    {
        return (type==HTLS_QUIC_FRAME_PADDING)
               || (type==HTLS_QUIC_FRAME_PING)
               || (type==HTLS_QUIC_FRAME_ACK)
               || (type==HTLS_QUIC_FRAME_ACK_ECN)
               || (type==HTLS_QUIC_FRAME_CRYPTO)
               || (type==HTLS_QUIC_FRAME_CONNECTION_CLOSE);
    }
    if(level==1)
    {
        return (type==HTLS_QUIC_FRAME_PADDING)
               || (type==HTLS_QUIC_FRAME_PING)
               || (type==HTLS_QUIC_FRAME_RESET_STREAM)
               || (type==HTLS_QUIC_FRAME_STOP_SENDING)
               || ((type>=HTLS_QUIC_FRAME_STREAM) && (type<=(HTLS_QUIC_FRAME_STREAM+7)))
               || (type==HTLS_QUIC_FRAME_MAX_DATA)
               || (type==HTLS_QUIC_FRAME_MAX_STREAM_DATA)
               || (type==HTLS_QUIC_FRAME_MAX_STREAMS_BIDI)
               || (type==HTLS_QUIC_FRAME_MAX_STREAMS_UNI)
               || (type==HTLS_QUIC_FRAME_DATA_BLOCKED)
               || (type==HTLS_QUIC_FRAME_STREAM_DATA_BLOCKED)
               || (type==HTLS_QUIC_FRAME_STREAMS_BLOCKED_BIDI)
               || (type==HTLS_QUIC_FRAME_STREAMS_BLOCKED_UNI)
               || (type==HTLS_QUIC_FRAME_CONNECTION_CLOSE_APP);
    }
    return false;
}

static void htls_quic_transport_close(htls_quic_context_t *context,uint64_t error_code,uint64_t frame_type)
{
    if(context==NULL)
    {
        return;
    }
    context->transport_error_code=error_code;
    context->close_error_code=error_code;
    if((context->htls_quic_state==HTLS_QUIC_STATE_CONNECTED) || (context->htls_quic_state==HTLS_QUIC_STATE_HANDSHAKE))
    {
        htls_quic_frame_t close_frame;
        memset(&close_frame,0,sizeof(close_frame));
        close_frame.type=HTLS_QUIC_FRAME_CONNECTION_CLOSE;
        close_frame.u.connection_close.error_code=error_code;
        close_frame.u.connection_close.frame_type=frame_type;
        uint8_t level=HTLS_QUIC_PACKET_ONE_RTT;
        htls_quic_packet_number_space_t space=HTLS_QUIC_PN_SPACE_APPLICATION;
        if(!context->flags.app_write_ready)
        {
            if(context->flags.handshake_write_ready)
            {
                level=HTLS_QUIC_PACKET_HANDSHAKE;
                space=HTLS_QUIC_PN_SPACE_HANDSHAKE;
            }
            else
            {
                level=HTLS_QUIC_PACKET_INITIAL;
                space=HTLS_QUIC_PN_SPACE_INITIAL;
            }
        }
        /* 本地致命错误必须进入关闭流程，关闭帧发送为best-effort。 */
        (void)htls_quic_send_control_frame(context,level,space,&close_frame,NULL);
        context->htls_quic_state=HTLS_QUIC_STATE_CLOSING;
        uint64_t pto_ms=htls_quic_pto_us(context)/1000;
        if(pto_ms<50)
        {
            pto_ms=50;
        }
        context->close_deadline_ms=htls_quic_now_ms()+3*pto_ms;
        htls_ops_emit_connection_close(context->htls_quic_tls,HTLS_OPS_REASON_LOCAL,(uint32_t)error_code);
    }
}

static htls_result_t htls_quic_process_frames(htls_quic_context_t *context,uint8_t level,const uint8_t *plaintext,size_t plaintext_length,bool *ack_eliciting_out)
{
    size_t offset=0;
    bool ack_eliciting=false;
    while(offset<plaintext_length)
    {
        htls_quic_frame_t frame;
        size_t consumed=0;
        if(!htls_quic_frame_decode(plaintext+offset,plaintext_length-offset,&frame,&consumed) || (consumed==0))
        {
            htls_quic_transport_close(context,HTLS_QUIC_ERROR_FRAME_ENCODING_ERROR,0);
            return HTLS_ERROR;
        }
        if(!htls_quic_frame_allowed_for_level(level,frame.type))
        {
            /* RFC 9000 12.4：帧出现在不允许的加密级别。 */
            htls_quic_transport_close(context,HTLS_QUIC_ERROR_PROTOCOL_VIOLATION,frame.type);
            return HTLS_ERROR;
        }
        offset+=consumed;
        if(htls_quic_frame_is_ack_eliciting(frame.type))
        {
            ack_eliciting=true;
        }
        if(frame.type==HTLS_QUIC_FRAME_CRYPTO)
        {
            if(level==1)
            {
                /* RFC 9001：0-RTT中不允许CRYPTO帧。 */
            }
            else if((level==0) || (level==2))
            {
                if(!htls_quic_crypto_receive(context,level,frame.u.crypto.offset,frame.u.crypto.data,frame.u.crypto.length))
                {
                    htls_quic_transport_close(context,HTLS_QUIC_ERROR_CRYPTO_BUFFER_EXCEEDED,frame.type);
                    return HTLS_ERROR;
                }
            }
            else
            {
                if(!htls_quic_crypto_receive(context,level,frame.u.crypto.offset,frame.u.crypto.data,frame.u.crypto.length))
                {
                    htls_quic_transport_close(context,HTLS_QUIC_ERROR_CRYPTO_BUFFER_EXCEEDED,frame.type);
                    return HTLS_ERROR;
                }
            }
        }
        else if((frame.type>=HTLS_QUIC_FRAME_STREAM) && (frame.type<=(HTLS_QUIC_FRAME_STREAM+7)))
        {
            if((level==3) && (context->htls_quic_state==HTLS_QUIC_STATE_CONNECTED))
            {
                htls_quic_handle_stream(context,&frame);
                if(context->htls_quic_state==HTLS_QUIC_STATE_CLOSING)
                {
                    return HTLS_ERROR;
                }
            }
            else if(level==1)
            {
                /*
                 * 0-RTT STREAM只在服务端接受且重放检查通过后交付。
                 * 若TLS尚未处理ClientHello，先驱动一次握手以得到接受结果。
                 */
                if((context->htls_quic_config.role==HTLS_ROLE_SERVER)
                        && (context->htls_quic_tls!=NULL)
                        && !context->htls_quic_tls->flags.tls13_early_data_accepted)
                {
                    (void)htls_quic_drive_tls(context);
                }
                if((context->htls_quic_config.role==HTLS_ROLE_SERVER)
                        && (context->htls_quic_tls!=NULL)
                        && context->htls_quic_tls->flags.tls13_early_data_accepted)
                {
                    htls_quic_handle_stream(context,&frame);
                    if(context->htls_quic_state==HTLS_QUIC_STATE_CLOSING)
                    {
                        return HTLS_ERROR;
                    }
                }
            }
        }
        else if(frame.type==HTLS_QUIC_FRAME_RESET_STREAM)
        {
            htls_quic_handle_reset_stream(context,&frame);
            if(context->htls_quic_state==HTLS_QUIC_STATE_CLOSING)
            {
                return HTLS_ERROR;
            }
        }
        else if(frame.type==HTLS_QUIC_FRAME_STOP_SENDING)
        {
            htls_quic_handle_stop_sending(context,&frame);
            if(context->htls_quic_state==HTLS_QUIC_STATE_CLOSING)
            {
                return HTLS_ERROR;
            }
        }
        else if(frame.type==HTLS_QUIC_FRAME_MAX_DATA)
        {
            htls_quic_handle_max_data(context,&frame);
        }
        else if(frame.type==HTLS_QUIC_FRAME_MAX_STREAM_DATA)
        {
            htls_quic_handle_max_stream_data(context,&frame);
            if(context->htls_quic_state==HTLS_QUIC_STATE_CLOSING)
            {
                return HTLS_ERROR;
            }
        }
        else if((frame.type==HTLS_QUIC_FRAME_MAX_STREAMS_BIDI) || (frame.type==HTLS_QUIC_FRAME_MAX_STREAMS_UNI))
        {
            htls_quic_handle_max_streams(context,&frame);
        }
        else if((frame.type==HTLS_QUIC_FRAME_ACK) || (frame.type==HTLS_QUIC_FRAME_ACK_ECN))
        {
            htls_quic_handle_ack(context,&frame,level);
        }
        else if(frame.type==HTLS_QUIC_FRAME_NEW_CONNECTION_ID)
        {
            if(!htls_quic_handle_new_connection_id(context,&frame))
            {
                uint64_t code=(context->transport_error_code!=0)?context->transport_error_code:HTLS_QUIC_ERROR_FRAME_ENCODING_ERROR;
                htls_quic_transport_close(context,code,frame.type);
                return HTLS_ERROR;
            }
        }
        else if(frame.type==HTLS_QUIC_FRAME_PATH_CHALLENGE)
        {
            htls_quic_handle_path_challenge(context,&frame);
        }
        else if(frame.type==HTLS_QUIC_FRAME_PATH_RESPONSE)
        {
            htls_quic_handle_path_response(context,&frame);
        }
        else if(frame.type==HTLS_QUIC_FRAME_HANDSHAKE_DONE)
        {
            if(context->htls_quic_config.role==HTLS_ROLE_CLIENT)
            {
                /* RFC 9001 4.9.2：客户端收到HANDSHAKE_DONE后可丢弃Handshake密钥。 */
                context->flags.handshake_done_received=true;
                context->flags.handshake_confirmed=true;
                htls_quic_discard_handshake_packets(context);
            }
        }
        else if((frame.type==HTLS_QUIC_FRAME_CONNECTION_CLOSE) || (frame.type==HTLS_QUIC_FRAME_CONNECTION_CLOSE_APP))
        {
            context->flags.close_received=true;
            context->close_error_code=frame.u.connection_close.error_code;
            context->htls_quic_state=HTLS_QUIC_STATE_DRAINING;
            context->close_deadline_ms=htls_quic_now_ms()+htls_quic_pto_us(context)/1000+1;
            htls_ops_emit_connection_close(context->htls_quic_tls,HTLS_OPS_REASON_PEER,(uint32_t)frame.u.connection_close.error_code);
            return HTLS_OK;
        }
    }
    if(ack_eliciting_out!=NULL)
    {
        *ack_eliciting_out=ack_eliciting;
    }
    return HTLS_OK;
}

static htls_result_t htls_quic_process_packet(htls_quic_context_t *context,const uint8_t *data,size_t length)
{
    if((context==NULL) || (data==NULL) || (length<1))
    {
        return HTLS_OK;
    }
    if((data[0]&0x80)!=0)
    {
        uint8_t peek_type=(uint8_t)((data[0]>>4)&0x03);
        if((peek_type==HTLS_QUIC_PACKET_RETRY) && (context->htls_quic_config.role==HTLS_ROLE_CLIENT))
        {
            /* RFC 9001 5.8：Retry包尾部16字节为integrity tag。 */
            if(length<17)
            {
                return HTLS_OK;
            }
            size_t retry_length=length-16;
            uint8_t expected_tag[16];
            if(!htls_quic_retry_integrity_tag(context->original_dcid,context->original_dcid_length,
                                              data,retry_length,expected_tag)
                    || (memcmp(expected_tag,data+retry_length,16)!=0))
            {
                return HTLS_OK;
            }
            htls_quic_packet_header_t peek;
            if(htls_quic_packet_header_decode(data,retry_length,context->scid_length,&peek))
            {
                htls_quic_handle_retry(context,&peek);
            }
            return HTLS_OK;
        }
        htls_quic_packet_header_t peek;
        if(htls_quic_packet_header_decode(data,length,context->scid_length,&peek))
        {
            if((peek.type==HTLS_QUIC_PACKET_VERSION_NEGOTIATION) && (context->htls_quic_config.role==HTLS_ROLE_CLIENT))
            {
                htls_quic_handle_version_negotiation(context,&peek);
                return HTLS_OK;
            }
            if((context->htls_quic_config.role==HTLS_ROLE_SERVER) && (peek.type==HTLS_QUIC_PACKET_INITIAL))
            {
                bool reset_odcid=false;
                if((context->original_dcid_length==0)
                        || ((context->flags.version_negotiation_sent)
                            && !context->flags.version_negotiation_odcid_updated
                            && (peek.version==HTLS_QUIC_VERSION_1)
                            && ((context->original_dcid_length!=peek.dcid_length)
                                || (memcmp(context->original_dcid,peek.dcid,peek.dcid_length)!=0))))
                {
                    context->original_dcid_length=peek.dcid_length;
                    memcpy(context->original_dcid,peek.dcid,peek.dcid_length);
                    if(context->flags.version_negotiation_sent)
                    {
                        context->flags.version_negotiation_odcid_updated=true;
                    }
                    reset_odcid=true;
                }
                if(reset_odcid)
                {
                    htls_quic_refresh_transport_parameters(context);
                }
                if(peek.version!=HTLS_QUIC_VERSION_1)
                {
                    htls_quic_send_version_negotiation(context,&peek);
                    return HTLS_OK;
                }
                if(context->flags.retry_enabled)
                {
                    bool token_valid=htls_quic_retry_token_validate(context,peek.token,peek.token_length,
                            context->original_dcid,context->original_dcid_length,
                            peek.scid,peek.scid_length,(uint32_t)htls_quic_now_ms());
                    if(!token_valid)
                    {
                        if(!context->flags.retry_sent)
                        {
                            htls_quic_send_retry(context,&peek);
                        }
                        return HTLS_OK;
                    }
                    /* 有效Retry token已绑定地址/时间/ODCID，可视为地址已验证。 */
                    context->flags.address_validated=true;
                }
            }
        }
    }
    htls_quic_packet_header_t header;
    const uint8_t *plaintext=NULL;
    size_t plaintext_length=0;
    {
    }
    if(!htls_quic_packet_unprotect(context,(uint8_t *)data,length,context->scid_length,&header,&plaintext,&plaintext_length))
    {
        if(htls_quic_check_stateless_reset(context,data,length))
        {
            return HTLS_CLOSED;
        }
        /* 无效QUIC包静默丢弃。 */
        return HTLS_OK;
    }
    if(context->htls_quic_config.role==HTLS_ROLE_CLIENT)
    {
        context->flags.server_packet_received=true;
    }
    uint8_t level=htls_quic_header_level(&header);
    if((context->htls_quic_config.role==HTLS_ROLE_SERVER) && (level==2))
    {
        /* 收到Handshake包即完成地址验证（RFC 9000 8.1）。 */
        context->flags.address_validated=true;
    }
    htls_quic_packet_number_space_t space=htls_quic_level_pn_space(level);
    if(htls_quic_packet_is_duplicate(context,space,header.packet_number))
    {
        return HTLS_OK;
    }
    if((header.type==HTLS_QUIC_PACKET_INITIAL) && (context->htls_quic_config.role==HTLS_ROLE_SERVER))
    {
        context->dcid_length=header.scid_length;
        if(header.scid_length>0)
        {
            memcpy(context->dcid,header.scid,header.scid_length);
        }
    }
    else if((header.type==HTLS_QUIC_PACKET_INITIAL) && (header.scid_length>0))
    {
        context->dcid_length=header.scid_length;
        memcpy(context->dcid,header.scid,header.scid_length);
    }
    bool ack_eliciting=false;
    htls_result_t frames_result=htls_quic_process_frames(context,level,plaintext,plaintext_length,&ack_eliciting);
    if(frames_result!=HTLS_OK)
    {
        return frames_result;
    }
    uint64_t now_us=htls_quic_now_us();
    htls_quic_received_pn_update(context,space,header.packet_number,now_us);
    if((level!=1) && ack_eliciting)
    {
        htls_quic_ack_pending_set(context,space,true);
        if(context->max_ack_delay_us==0)
        {
            htls_quic_send_ack(context,level,space);
        }
        else
        {
            context->ack_deadline_us[space]=now_us+context->max_ack_delay_us;
        }
    }
    htls_quic_touch_receive(context);
    return HTLS_OK;
}

static htls_result_t htls_quic_process_datagram(htls_quic_context_t *context,const uint8_t *data,size_t length)
{
    if(!htls_quic_initial_datagram_allowed(context,data,length))
    {
        return HTLS_OK;
    }
    size_t offset=0;
    while(offset<length)
    {
        const uint8_t *packet=data+offset;
        size_t remaining=length-offset;
        if((packet[0]&0x80)==0)
        {
            return htls_quic_process_packet(context,packet,remaining);
        }
        htls_quic_packet_header_t header;
        if(!htls_quic_packet_header_decode(packet,remaining,context->scid_length,&header))
        {
            return htls_quic_process_packet(context,packet,remaining);
        }
        if((header.type==HTLS_QUIC_PACKET_RETRY) || (header.type==HTLS_QUIC_PACKET_VERSION_NEGOTIATION))
        {
            return htls_quic_process_packet(context,packet,remaining);
        }
        size_t total=header.header_length+header.payload_length;
        if((total==0) || (total>remaining))
        {
            return htls_quic_process_packet(context,packet,remaining);
        }
        htls_result_t result=htls_quic_process_packet(context,packet,total);
        if((result==HTLS_ERROR) || (result==HTLS_CLOSED))
        {
            return result;
        }
        offset+=total;
    }
    return HTLS_OK;
}

static htls_result_t htls_quic_pump(htls_quic_context_t *context)
{
    if(context->flags.migration_pending)
    {
        /* 路径验证期间优先从候选路径读取。 */
        int pending_length=htls_net_read(&context->pending_net,context->rx_buffer,sizeof(context->rx_buffer));
        if(pending_length<0)
        {
            return HTLS_ERROR;
        }
        if(pending_length>0)
        {
            context->bytes_received+=(uint64_t)pending_length;
            htls_ops_metric_add(context->htls_quic_tls,HTLS_OPS_METRIC_BYTES_RECEIVED,(uint64_t)pending_length);
            htls_ops_metric_add(context->htls_quic_tls,HTLS_OPS_METRIC_RECORDS_RECEIVED,1);
            return htls_quic_process_datagram(context,context->rx_buffer,(size_t)pending_length);
        }
    }
    int read_length=htls_net_read(&context->htls_quic_net,context->rx_buffer,sizeof(context->rx_buffer));
    if(read_length<0)
    {
        return HTLS_ERROR;
    }
    if(read_length==0)
    {
        return HTLS_WANT_READ;
    }
    if((size_t)read_length>sizeof(context->rx_buffer))
    {
        return HTLS_ERROR;
    }
    context->bytes_received+=(uint64_t)read_length;
    htls_ops_metric_add(context->htls_quic_tls,HTLS_OPS_METRIC_BYTES_RECEIVED,(uint64_t)read_length);
    htls_ops_metric_add(context->htls_quic_tls,HTLS_OPS_METRIC_RECORDS_RECEIVED,1);
    return htls_quic_process_datagram(context,context->rx_buffer,(size_t)read_length);
}

size_t htls_quic_context_size(void)
{
    return sizeof(htls_quic_context_t);
}

static size_t htls_quic_stream_table_capacity(const htls_quic_config_t *config)
{
    if(config==NULL)
    {
        return 0;
    }
    uint64_t cap=(config->max_stream_table==0)?HTLS_QUIC_MAX_STREAM_TABLE:config->max_stream_table;
    uint64_t bidi=config->initial_max_streams_bidi;
    uint64_t uni=config->initial_max_streams_uni;
    if(bidi>cap)
    {
        bidi=cap;
    }
    if(uni>cap)
    {
        uni=cap;
    }
    return (size_t)(bidi+uni+HTLS_QUIC_LOCAL_STREAM_RESERVE);
}

static size_t htls_quic_heap_capacity(const htls_quic_config_t *config)
{
    size_t capacity=sizeof(htls_heap_block_t)+((HTLS_QUIC_MAX_TOKEN_LENGTH+HTLS_HEAP_ALIGNMENT-1U)&~(size_t)(HTLS_HEAP_ALIGNMENT-1U));
    size_t stream_count=htls_quic_stream_table_capacity(config);
    if(stream_count>0)
    {
        size_t stream_bytes=(stream_count*sizeof(htls_quic_stream_t)+HTLS_HEAP_ALIGNMENT-1U)&~(size_t)(HTLS_HEAP_ALIGNMENT-1U);
        capacity+=sizeof(htls_heap_block_t)+stream_bytes;
    }
    capacity+=sizeof(htls_heap_block_t)+HTLS_HEAP_ALIGNMENT;
    return (capacity+HTLS_HEAP_ALIGNMENT-1U)&~(size_t)(HTLS_HEAP_ALIGNMENT-1U);
}

size_t htls_quic_context_buffer_size(const htls_quic_config_t *config)
{
    if(!htls_quic_config_check(config))
    {
        return 0;
    }
    return htls_align_size(sizeof(htls_quic_context_t))+htls_quic_heap_capacity(config);
}

htls_quic_context_t *htls_quic_context_init(void *buffer,size_t buffer_size,const htls_quic_config_t *config)
{
    size_t required_size=htls_quic_context_buffer_size(config);
    if((buffer==NULL) || (required_size==0) || (buffer_size<required_size)
            || (((uintptr_t)buffer)%sizeof(uint64_t))!=0)
    {
        return NULL;
    }
    htls_quic_context_t *context=(htls_quic_context_t *)buffer;
    memset(context,0,sizeof(*context));
    context->heap_region=(uint8_t *)buffer+htls_align_size(sizeof(*context));
    context->heap_region_capacity=htls_quic_heap_capacity(config);
    if(!htls_heap_init(&context->heap,context->heap_region,context->heap_region_capacity))
    {
        return NULL;
    }
    context->retry_token=(uint8_t *)htls_heap_alloc(&context->heap,HTLS_QUIC_MAX_TOKEN_LENGTH);
    if(context->retry_token==NULL)
    {
        return NULL;
    }
    context->retry_token_capacity=HTLS_QUIC_MAX_TOKEN_LENGTH;
    context->htls_quic_stream_count=htls_quic_stream_table_capacity(config);
    if(context->htls_quic_stream_count>0)
    {
        size_t stream_bytes=context->htls_quic_stream_count*sizeof(htls_quic_stream_t);
        context->htls_quic_streams=(htls_quic_stream_t *)htls_heap_alloc(&context->heap,stream_bytes);
        if(context->htls_quic_streams==NULL)
        {
            return NULL;
        }
        memset(context->htls_quic_streams,0,stream_bytes);
    }
    context->htls_quic_config=*config;
    context->htls_quic_net=config->net;
    context->htls_quic_state=HTLS_QUIC_STATE_IDLE;
    context->congestion_window=htls_quic_initial_cwnd(context);
    context->htls_quic_ssthresh=UINT64_MAX;
    context->max_ack_delay_us=(uint64_t)config->max_ack_delay_ms*1000ULL;
    context->htls_quic_version=(config->role==HTLS_ROLE_SERVER)?HTLS_QUIC_VERSION_1:((config->version!=0)?config->version:HTLS_QUIC_VERSION_1);
    context->flags.retry_enabled=config->flags.retry_enabled;
    if((config->retry_key!=NULL) && (config->retry_key_length>0))
    {
        context->retry_key_length=(config->retry_key_length>sizeof(context->retry_key))?sizeof(context->retry_key):config->retry_key_length;
        memcpy(context->retry_key,config->retry_key,context->retry_key_length);
    }
    context->flags.preferred_address_present=(config->preferred_address_ipv4!=NULL) && (config->preferred_address_cid_length>0);
    if(context->flags.preferred_address_present)
    {
        memcpy(context->preferred_address_ipv4,config->preferred_address_ipv4,4);
        context->preferred_address_port=config->preferred_address_port;
        context->preferred_address_cid_length=config->preferred_address_cid_length;
        memcpy(context->preferred_address_cid,config->preferred_address_cid,config->preferred_address_cid_length);
    }
    context->local_max_data=config->initial_max_data;
    context->local_advertised_max_data=config->initial_max_data;
    context->peer_max_udp_payload_size=65527;
    context->peer_active_cid_limit=2;
    context->peer_max_idle_timeout_ms=0;
    context->peer_ack_delay_exponent=3;
    context->peer_max_ack_delay_ms=25;
    context->local_max_streams_bidi=config->initial_max_streams_bidi;
    context->local_max_streams_uni=config->initial_max_streams_uni;
    context->remote_stream_limit=(size_t)config->initial_max_streams_bidi+config->initial_max_streams_uni;
    context->remote_stream_count=0;
    context->local_next_bidi=(config->role==HTLS_ROLE_CLIENT)?0:1;
    context->local_next_uni=(config->role==HTLS_ROLE_CLIENT)?2:3;
    context->remote_next_bidi=(config->role==HTLS_ROLE_CLIENT)?1:0;
    context->remote_next_uni=(config->role==HTLS_ROLE_CLIENT)?3:2;
    context->scid_length=config->initial_source_connection_id_length;
    if(context->scid_length==0)
    {
        context->scid_length=HTLS_QUIC_DEFAULT_CID_LENGTH;
        htls_quic_fill_random(context->scid,context->scid_length);
    }
    else
    {
        memcpy(context->scid,config->initial_source_connection_id,context->scid_length);
    }
    if(context->flags.preferred_address_present)
    {
        htls_quic_generate_reset_token(context,UINT64_MAX,context->preferred_address_reset_token);
        /* 全零token不可用于重置检测。 */
        bool token_zero=true;
        for(size_t i=0; i<16; i++)
        {
            if(context->preferred_address_reset_token[i]!=0)
            {
                token_zero=false;
                break;
            }
        }
        if(token_zero)
        {
            context->preferred_address_reset_token[0]=1;
        }
    }
    if(config->role==HTLS_ROLE_CLIENT)
    {
        if(config->initial_destination_connection_id_length>0)
        {
            context->dcid_length=config->initial_destination_connection_id_length;
            memcpy(context->dcid,config->initial_destination_connection_id,context->dcid_length);
        }
        else
        {
            /* RFC 9000 7.2：客户端未显式指定时生成随机初始DCID。 */
            context->dcid_length=HTLS_QUIC_DEFAULT_CID_LENGTH;
            htls_quic_fill_random(context->dcid,context->dcid_length);
        }
    }
    htls_quic_build_transport_parameters(context);
    htls_tls_config_t tls_config=config->tls;
    tls_config.role=config->role;
    tls_config.min_version=HTLS_VERSION_TLS13;
    tls_config.max_version=HTLS_VERSION_TLS13;
    tls_config.quic_transport_parameters=(context->local_transport_parameters_length>0)?context->local_transport_parameters:NULL;
    tls_config.quic_transport_parameters_length=context->local_transport_parameters_length;
    context->htls_quic_tls=htls_context_create(&tls_config);
    if(context->htls_quic_tls==NULL)
    {
        memset(context,0,sizeof(*context));
        return NULL;
    }
    context->htls_quic_tls->flags.quic=true;
    context->htls_quic_tls->quic_usr=context;
    context->htls_quic_tls->quic_crypto_write=htls_quic_tls_crypto_write;
    if((config->role==HTLS_ROLE_CLIENT) && (context->dcid_length>0))
    {
        context->original_dcid_length=context->dcid_length;
        memcpy(context->original_dcid,context->dcid,context->dcid_length);
        if(!htls_quic_derive_initial_keys(context,context->dcid,context->dcid_length))
        {
            h_htls_context_free(context->htls_quic_tls);
            context->htls_quic_tls=NULL;
            memset(context,0,sizeof(*context));
            return NULL;
        }
    }
    htls_quic_touch(context);
    return context;
}

htls_quic_context_t *htls_quic_context_create(const htls_quic_config_t *config)
{
    size_t size=htls_quic_context_buffer_size(config);
    if(size==0)
    {
        return NULL;
    }
    void *buffer=hmalloc(size);
    if(buffer==NULL)
    {
        return NULL;
    }
    htls_quic_context_t *context=htls_quic_context_init(buffer,size,config);
    if(context==NULL)
    {
        hfree(buffer);
        return NULL;
    }
    context->flags.heap_allocated=true;
    return context;
}

static void h_htls_quic_context_deinit(htls_quic_context_t *context)
{
    if(context==NULL)
    {
        return;
    }
    if(context->htls_quic_tls!=NULL)
    {
        h_htls_context_free(context->htls_quic_tls);
        context->htls_quic_tls=NULL;
    }
    htls_net_close(&context->htls_quic_net);
    for(uint8_t level=0;level<4;level++)
    {
        htls_quic_crypto_buffer_free(context,level);
        htls_quic_pending_crypto_release(&context->pending_crypto[level]);
    }
    for(size_t i=0;i<context->htls_quic_stream_count;i++)
    {
        htls_quic_stream_rx_free(context,&context->htls_quic_streams[i]);
    }
    context->htls_quic_config.tls.lock_callback=NULL;
    context->htls_quic_config.tls.unlock_callback=NULL;
    context->htls_quic_config.tls.lock_usr=NULL;
    context->htls_quic_state=HTLS_QUIC_STATE_CLOSED;
}

static htls_result_t htls_quic_connect_nonblocking(htls_quic_context_t *context)
{
    (void)htls_quic_process_timers_internal(context);
    (void)htls_quic_flush_pending_crypto(context);
    (void)htls_quic_flush_control_frames(context);
    if((context->htls_quic_state==HTLS_QUIC_STATE_CLOSED) || (context->htls_quic_state==HTLS_QUIC_STATE_CLOSING) || (context->htls_quic_state==HTLS_QUIC_STATE_DRAINING))
    {
        return HTLS_CLOSED;
    }
    if(context->htls_quic_state==HTLS_QUIC_STATE_IDLE)
    {
        htls_quic_set_state(context,HTLS_QUIC_STATE_HANDSHAKE);
        if(context->htls_quic_config.role==HTLS_ROLE_CLIENT)
        {
            htls_result_t result=htls_quic_drive_tls(context);
            if(result==HTLS_ERROR)
            {
                return HTLS_ERROR;
            }
            (void)htls_quic_flush_pending_crypto(context);
            (void)htls_quic_flush_control_frames(context);
            if(htls_quic_has_pending_output(context))
            {
                return HTLS_WANT_WRITE;
            }
            if(context->htls_quic_state==HTLS_QUIC_STATE_CONNECTED)
            {
                return HTLS_OK;
            }
        }
    }
    for(size_t i=0; i<HTLS_QUIC_CONNECT_MAX_ITERATIONS; i++)
    {
        htls_result_t pump_result=htls_quic_pump(context);
        if(pump_result==HTLS_ERROR)
        {
            return HTLS_ERROR;
        }
        if(pump_result==HTLS_CLOSED)
        {
            return HTLS_CLOSED;
        }
        if(pump_result==HTLS_WANT_WRITE)
        {
            return HTLS_WANT_WRITE;
        }
        htls_result_t drive_result=htls_quic_drive_tls(context);
        if(drive_result==HTLS_ERROR)
        {
            return HTLS_ERROR;
        }
        (void)htls_quic_flush_pending_crypto(context);
        (void)htls_quic_flush_control_frames(context);
        if(htls_quic_has_pending_output(context))
        {
            return HTLS_WANT_WRITE;
        }
        if(context->htls_quic_state==HTLS_QUIC_STATE_CONNECTED)
        {
            return HTLS_OK;
        }
        if((context->htls_quic_state==HTLS_QUIC_STATE_CLOSING) || (context->htls_quic_state==HTLS_QUIC_STATE_DRAINING) || (context->htls_quic_state==HTLS_QUIC_STATE_CLOSED))
        {
            return HTLS_CLOSED;
        }
        if(pump_result==HTLS_WANT_READ)
        {
            return HTLS_WANT_READ;
        }
    }
    return HTLS_WANT_READ;
}

static htls_result_t h_htls_quic_connect(htls_quic_context_t *context)
{
    if(context==NULL)
    {
        return HTLS_ERROR;
    }
    if(!htls_quic_check_idle(context))
    {
        return HTLS_CLOSED;
    }
    if(context->htls_quic_state==HTLS_QUIC_STATE_CLOSED)
    {
        return HTLS_CLOSED;
    }
    if(htls_quic_nonblocking(context))
    {
        return htls_quic_connect_nonblocking(context);
    }
    (void)htls_quic_process_timers_internal(context);
    (void)htls_quic_flush_pending_crypto(context);
    if((context->htls_quic_state==HTLS_QUIC_STATE_CLOSED) || (context->htls_quic_state==HTLS_QUIC_STATE_CLOSING) || (context->htls_quic_state==HTLS_QUIC_STATE_DRAINING))
    {
        return HTLS_CLOSED;
    }
    if(context->htls_quic_state==HTLS_QUIC_STATE_IDLE)
    {
        htls_quic_set_state(context,HTLS_QUIC_STATE_HANDSHAKE);
        if(context->htls_quic_config.role==HTLS_ROLE_CLIENT)
        {
            htls_result_t result=htls_quic_drive_tls(context);
            if(result==HTLS_ERROR)
            {
                return HTLS_ERROR;
            }
            return (context->htls_quic_state==HTLS_QUIC_STATE_CONNECTED)?HTLS_OK:HTLS_WANT_READ;
        }
    }
    htls_result_t pump_result=htls_quic_pump(context);
    (void)htls_quic_flush_pending_crypto(context);
    if(pump_result==HTLS_ERROR)
    {
        return HTLS_ERROR;
    }
    if(pump_result==HTLS_CLOSED)
    {
        return HTLS_CLOSED;
    }
    htls_result_t drive_result=htls_quic_drive_tls(context);
    if(drive_result==HTLS_ERROR)
    {
        return HTLS_ERROR;
    }
    if(context->htls_quic_state==HTLS_QUIC_STATE_CONNECTED)
    {
        return HTLS_OK;
    }
    return HTLS_WANT_READ;
}

static htls_result_t htls_quic_stream_send_data(htls_quic_context_t *context,htls_quic_stream_t *stream,const uint8_t *buffer,size_t length,bool fin,size_t *written_length)
{
    *written_length=0;
    (void)htls_quic_process_timers_internal(context);
    if(htls_quic_nonblocking(context))
    {
        if(!htls_quic_flush_pending_crypto(context) || !htls_quic_flush_control_frames(context))
        {
            return HTLS_WANT_WRITE;
        }
    }
    if((stream==NULL) || stream->flags.reset_sent || stream->flags.fin_sent
            || ((!stream->flags.bidirectional) && (!stream->flags.local_initiated)))
    {
        return HTLS_ERROR;
    }
    if(length==0)
    {
        if(fin)
        {
            htls_quic_frame_t frame;
            memset(&frame,0,sizeof(frame));
            frame.type=HTLS_QUIC_FRAME_STREAM+0x07;
            frame.u.stream.stream_id=stream->stream_id;
            frame.u.stream.offset=stream->send_offset;
            frame.u.stream.length=0;
            frame.u.stream.flags.fin=true;
            htls_result_t result=htls_quic_send_frame(context,HTLS_QUIC_PACKET_ONE_RTT,HTLS_QUIC_PN_SPACE_APPLICATION,&frame);
            if(result!=HTLS_OK)
            {
                return result;
            }
            stream->flags.fin_sent=true;
                    htls_quic_stream_maybe_release(context,stream);
        }
        return HTLS_OK;
    }
    size_t offset=0;
    bool blocked=false;
    while(offset<length)
    {
        uint64_t connection_available=(context->peer_max_data>context->send_data_total)?(context->peer_max_data-context->send_data_total):0;
        uint64_t stream_available=(stream->send_limit>stream->send_offset)?(stream->send_limit-stream->send_offset):0;
        size_t chunk=length-offset;
        size_t max_payload=htls_quic_max_send_payload(context);
        if(chunk>max_payload)
        {
            chunk=max_payload;
        }
        if((uint64_t)chunk>connection_available)
        {
            chunk=(size_t)connection_available;
        }
        if((uint64_t)chunk>stream_available)
        {
            chunk=(size_t)stream_available;
        }
        if(chunk==0)
        {
            htls_quic_send_blocked_frames(context,stream,context->peer_max_data);
            break;
        }
        bool last=(offset+chunk)==length;
        bool frame_fin=fin && last;
        htls_quic_frame_t frame;
        memset(&frame,0,sizeof(frame));
        frame.type=HTLS_QUIC_FRAME_STREAM+0x06+(frame_fin?0x01:0x00);
        frame.u.stream.stream_id=stream->stream_id;
        frame.u.stream.offset=stream->send_offset;
        frame.u.stream.data=buffer+offset;
        frame.u.stream.length=chunk;
        frame.u.stream.flags.fin=frame_fin;
        htls_result_t result=htls_quic_send_frame(context,HTLS_QUIC_PACKET_ONE_RTT,HTLS_QUIC_PN_SPACE_APPLICATION,&frame);
        if(result!=HTLS_OK)
        {
            blocked=(result==HTLS_WANT_WRITE);
            break;
        }
        stream->send_offset+=chunk;
        context->send_data_total+=chunk;
        offset+=chunk;
        if(frame_fin)
        {
            stream->flags.fin_sent=true;
                    htls_quic_stream_maybe_release(context,stream);
        }
    }
    *written_length=offset;
    if((offset==0) && blocked)
    {
        return HTLS_WANT_WRITE;
    }
    return HTLS_OK;
}

static htls_result_t h_htls_quic_stream_open(htls_quic_context_t *context,bool bidirectional,uint64_t *stream_id)
{
    if((context==NULL) || (stream_id==NULL) || (context->htls_quic_state!=HTLS_QUIC_STATE_CONNECTED))
    {
        return HTLS_ERROR;
    }
    uint64_t id=0;
    if(bidirectional)
    {
        if((context->local_next_bidi/4)>=context->peer_max_streams_bidi)
        {
            htls_quic_frame_t frame;
            memset(&frame,0,sizeof(frame));
            frame.type=HTLS_QUIC_FRAME_STREAMS_BLOCKED_BIDI;
            frame.u.max_streams.maximum=context->peer_max_streams_bidi;
            /* 调用方收到WANT_WRITE后可重试，阻塞帧可重建。 */
            (void)htls_quic_send_frame(context,HTLS_QUIC_PACKET_ONE_RTT,HTLS_QUIC_PN_SPACE_APPLICATION,&frame);
            return HTLS_WANT_WRITE;
        }
        id=context->local_next_bidi;
    }
    else
    {
        if((context->local_next_uni/4)>=context->peer_max_streams_uni)
        {
            htls_quic_frame_t frame;
            memset(&frame,0,sizeof(frame));
            frame.type=HTLS_QUIC_FRAME_STREAMS_BLOCKED_UNI;
            frame.u.max_streams.maximum=context->peer_max_streams_uni;
            /* 调用方收到WANT_WRITE后可重试，阻塞帧可重建。 */
            (void)htls_quic_send_frame(context,HTLS_QUIC_PACKET_ONE_RTT,HTLS_QUIC_PN_SPACE_APPLICATION,&frame);
            return HTLS_WANT_WRITE;
        }
        id=context->local_next_uni;
    }
    htls_quic_stream_t *stream=htls_quic_stream_allocate(context,id,true);
    if(stream==NULL)
    {
        return HTLS_ERROR;
    }
    /* RFC 9000 3.1：分配成功后才提交流ID，失败不留下空洞。 */
    if(bidirectional)
    {
        context->local_next_bidi+=4;
    }
    else
    {
        context->local_next_uni+=4;
    }
    *stream_id=id;
    return HTLS_OK;
}

static htls_result_t h_htls_quic_stream_write(htls_quic_context_t *context,uint64_t stream_id,const uint8_t *buffer,size_t length,bool fin,size_t *written_length)
{
    if((context==NULL) || ((buffer==NULL) && (length>0)) || (written_length==NULL)
            || (context->htls_quic_state!=HTLS_QUIC_STATE_CONNECTED))
    {
        return HTLS_ERROR;
    }
    htls_quic_stream_t *stream=htls_quic_stream_find(context,stream_id);
    if(stream==NULL)
    {
        bool stream_ok=false;
        stream=htls_quic_stream_get_or_create(context,stream_id,&stream_ok);
        if(!stream_ok || (stream==NULL))
        {
            return HTLS_ERROR;
        }
    }
    return htls_quic_stream_send_data(context,stream,buffer,length,fin,written_length);
}

static htls_result_t htls_quic_stream_read_nonblocking(htls_quic_context_t *context,uint64_t stream_id,uint8_t *buffer,size_t length,size_t *read_length,bool *fin)
{
    for(size_t attempt=0; attempt<HTLS_QUIC_READ_MAX_ITERATIONS; attempt++)
    {
        htls_result_t result=htls_quic_pump(context);
        if(result==HTLS_ERROR)
        {
            return HTLS_ERROR;
        }
        if(result==HTLS_CLOSED)
        {
            return HTLS_CLOSED;
        }
        htls_result_t drive_result=htls_quic_drive_tls(context);
        if(drive_result==HTLS_ERROR)
        {
            return HTLS_ERROR;
        }
        bool flushed=htls_quic_flush_pending_crypto(context) && htls_quic_flush_control_frames(context);
        if((context->htls_quic_state==HTLS_QUIC_STATE_CLOSED) || (context->htls_quic_state==HTLS_QUIC_STATE_CLOSING) || (context->htls_quic_state==HTLS_QUIC_STATE_DRAINING))
        {
            return HTLS_CLOSED;
        }
        htls_quic_stream_t *stream=htls_quic_stream_find(context,stream_id);
        if((stream!=NULL) && (stream->rx_read_offset<stream->recv_offset))
        {
            /* 读路径在返回数据前持续drain已注入的数据报；写阻塞时优先交付已有数据。 */
            if(!flushed || (result==HTLS_WANT_READ) || (drive_result==HTLS_WANT_WRITE))
            {
                return h_htls_quic_stream_read(context,stream_id,buffer,length,read_length,fin);
            }
            continue;
        }
        if((stream!=NULL) && stream->flags.fin_received && (stream->rx_read_offset>=stream->final_size) && (length>0))
        {
            return HTLS_WANT_READ;
        }
        if((stream!=NULL) && stream->flags.reset_received)
        {
            return HTLS_CLOSED;
        }
        if(!flushed || (result==HTLS_WANT_WRITE) || (drive_result==HTLS_WANT_WRITE))
        {
            return HTLS_WANT_WRITE;
        }
        if(result==HTLS_WANT_READ)
        {
            break;
        }
    }
    htls_quic_stream_t *stream=htls_quic_stream_find(context,stream_id);
    if((stream!=NULL) && (stream->rx_read_offset<stream->recv_offset))
    {
        return h_htls_quic_stream_read(context,stream_id,buffer,length,read_length,fin);
    }
    if((stream!=NULL) && stream->flags.reset_received)
    {
        return HTLS_CLOSED;
    }
    /* FIN已交付且无可读数据时与原路径一致返回WANT_READ。 */
    return HTLS_WANT_READ;
}

static htls_result_t h_htls_quic_stream_read(htls_quic_context_t *context,uint64_t stream_id,uint8_t *buffer,size_t length,size_t *read_length,bool *fin)
{
    if((context==NULL) || ((buffer==NULL) && (length>0)) || (read_length==NULL))
    {
        return HTLS_ERROR;
    }
    *read_length=0;
    if(fin!=NULL)
    {
        *fin=false;
    }
    if(!htls_quic_check_idle(context))
    {
        return HTLS_CLOSED;
    }
    if(context->htls_quic_state==HTLS_QUIC_STATE_CLOSED)
    {
        return HTLS_CLOSED;
    }
    (void)htls_quic_process_timers_internal(context);
    if((context->htls_quic_state==HTLS_QUIC_STATE_CLOSED) || (context->htls_quic_state==HTLS_QUIC_STATE_CLOSING) || (context->htls_quic_state==HTLS_QUIC_STATE_DRAINING))
    {
        return HTLS_CLOSED;
    }
    htls_quic_stream_t *stream=htls_quic_stream_find(context,stream_id);
    if((stream!=NULL) && (stream->rx_read_offset<stream->recv_offset))
    {
        uint64_t available=stream->recv_offset-stream->rx_read_offset;
        size_t copy_length=(length<(size_t)available)?length:(size_t)available;
        size_t index=(size_t)(stream->rx_read_offset-stream->rx_base);
        memcpy(buffer,stream->rx_data+index,copy_length);
        stream->rx_read_offset+=copy_length;
        *read_length=copy_length;
        if(fin!=NULL)
        {
            *fin=stream->flags.fin_received && (stream->rx_read_offset>=stream->final_size);
        }
        uint64_t consumed=copy_length;
        if(consumed>0)
        {
            stream->recv_limit+=consumed;
            context->local_max_data+=consumed;
            context->local_advertised_max_data=context->local_max_data;
            htls_quic_frame_t frame;
            memset(&frame,0,sizeof(frame));
            frame.type=HTLS_QUIC_FRAME_MAX_DATA;
            frame.u.max_data.maximum=context->local_advertised_max_data;
            /* 流控窗口可依据后续读取重新计算并通告。 */
            (void)htls_quic_send_frame(context,HTLS_QUIC_PACKET_ONE_RTT,HTLS_QUIC_PN_SPACE_APPLICATION,&frame);
            memset(&frame,0,sizeof(frame));
            frame.type=HTLS_QUIC_FRAME_MAX_STREAM_DATA;
            frame.u.max_stream_data.stream_id=stream_id;
            frame.u.max_stream_data.maximum=stream->recv_limit;
            /* 流级窗口可依据后续读取重新计算并通告。 */
            (void)htls_quic_send_frame(context,HTLS_QUIC_PACKET_ONE_RTT,HTLS_QUIC_PN_SPACE_APPLICATION,&frame);
        }
        htls_quic_stream_compact(stream);
            htls_quic_stream_maybe_release(context,stream);
        return HTLS_OK;
    }
    if(htls_quic_nonblocking(context))
    {
        return htls_quic_stream_read_nonblocking(context,stream_id,buffer,length,read_length,fin);
    }
    htls_result_t result=htls_quic_pump(context);
    if(result==HTLS_ERROR)
    {
        return HTLS_ERROR;
    }
    if(result==HTLS_CLOSED)
    {
        return HTLS_CLOSED;
    }
    stream=htls_quic_stream_find(context,stream_id);
    if((stream!=NULL) && (stream->rx_read_offset<stream->recv_offset))
    {
        return h_htls_quic_stream_read(context,stream_id,buffer,length,read_length,fin);
    }
    if((stream!=NULL) && stream->flags.fin_received && (stream->rx_read_offset>=stream->final_size) && (length>0))
    {
        /* FIN已交付但无剩余数据，读取返回CLOSED的语义由调用方通过fin处理。 */
        return HTLS_WANT_READ;
    }
    if(stream!=NULL && stream->flags.reset_received)
    {
        return HTLS_CLOSED;
    }
    return HTLS_WANT_READ;
}

static htls_result_t h_htls_quic_stream_reset(htls_quic_context_t *context,uint64_t stream_id,uint64_t error_code)
{
    if((context==NULL) || (context->htls_quic_state!=HTLS_QUIC_STATE_CONNECTED))
    {
        return HTLS_ERROR;
    }
    htls_quic_stream_t *stream=htls_quic_stream_find(context,stream_id);
    if((stream==NULL) || stream->flags.reset_sent || stream->flags.fin_sent)
    {
        return HTLS_ERROR;
    }
    htls_quic_frame_t frame;
    memset(&frame,0,sizeof(frame));
    frame.type=HTLS_QUIC_FRAME_RESET_STREAM;
    frame.u.reset_stream.stream_id=stream_id;
    frame.u.reset_stream.error_code=error_code;
    frame.u.reset_stream.final_size=stream->send_offset;
    htls_result_t result=htls_quic_send_frame(context,HTLS_QUIC_PACKET_ONE_RTT,HTLS_QUIC_PN_SPACE_APPLICATION,&frame);
    if(result!=HTLS_OK)
    {
        return result;
    }
    stream->flags.reset_sent=true;
    stream->reset_error_code=error_code;
    htls_quic_stream_maybe_release(context,stream);
    return HTLS_OK;
}

static htls_result_t h_htls_quic_stream_stop_sending(htls_quic_context_t *context,uint64_t stream_id,uint64_t error_code)
{
    if((context==NULL) || (context->htls_quic_state!=HTLS_QUIC_STATE_CONNECTED))
    {
        return HTLS_ERROR;
    }
    htls_quic_frame_t frame;
    memset(&frame,0,sizeof(frame));
    frame.type=HTLS_QUIC_FRAME_STOP_SENDING;
    frame.u.stop_sending.stream_id=stream_id;
    frame.u.stop_sending.error_code=error_code;
    return htls_quic_send_frame(context,HTLS_QUIC_PACKET_ONE_RTT,HTLS_QUIC_PN_SPACE_APPLICATION,&frame);
}

static bool h_htls_quic_stream_get_info(const htls_quic_context_t *context,uint64_t stream_id,htls_quic_stream_info_t *info)
{
    if((context==NULL) || (info==NULL))
    {
        return false;
    }
    memset(info,0,sizeof(*info));
    info->stream_id=stream_id;
    info->flags.bidirectional=!htls_quic_stream_is_uni(stream_id);
    info->flags.local_initiated=htls_quic_stream_is_local(context,stream_id);
    htls_quic_stream_t *stream=htls_quic_stream_find((htls_quic_context_t *)context,stream_id);
    if(stream==NULL)
    {
        uint64_t closed_final=0;
        bool closed_fin=false;
        bool closed_reset=false;
        if(htls_quic_closed_stream_find(context,stream_id,&closed_final,&closed_fin,&closed_reset))
        {
            info->state=HTLS_QUIC_STREAM_CLOSED;
            info->flags.fin_received=closed_fin;
            info->flags.reset_received=closed_reset;
            info->recv_offset=closed_final;
            return true;
        }
        info->state=HTLS_QUIC_STREAM_IDLE;
        return true;
    }
    info->flags.fin_sent=stream->flags.fin_sent;
    info->flags.fin_received=stream->flags.fin_received;
    info->flags.reset_sent=stream->flags.reset_sent;
    info->flags.reset_received=stream->flags.reset_received;
    info->send_offset=stream->send_offset;
    info->recv_offset=stream->recv_offset;
    info->send_limit=stream->send_limit;
    info->recv_limit=stream->recv_limit;
    info->reset_error_code=stream->reset_error_code;
    if(stream->flags.reset_sent || stream->flags.reset_received)
    {
        info->state=HTLS_QUIC_STREAM_RESET;
    }
    else if((stream->flags.fin_sent || (!stream->flags.bidirectional && !stream->flags.local_initiated))
            && (stream->flags.fin_received || (!stream->flags.bidirectional && stream->flags.local_initiated)))
    {
        info->state=HTLS_QUIC_STREAM_CLOSED;
    }
    else if(stream->flags.fin_sent)
    {
        info->state=HTLS_QUIC_STREAM_SEND_CLOSED;
    }
    else if(stream->flags.fin_received)
    {
        info->state=HTLS_QUIC_STREAM_RECV_CLOSED;
    }
    else
    {
        info->state=HTLS_QUIC_STREAM_OPEN;
    }
    return true;
}

static bool h_htls_quic_get_flow_control(const htls_quic_context_t *context,uint64_t *send_limit,uint64_t *send_used,uint64_t *recv_limit,uint64_t *recv_used)
{
    if(context==NULL)
    {
        return false;
    }
    if(send_limit!=NULL) *send_limit=context->peer_max_data;
    if(send_used!=NULL) *send_used=context->send_data_total;
    if(recv_limit!=NULL) *recv_limit=context->local_max_data;
    if(recv_used!=NULL) *recv_used=context->recv_data_total;
    return true;
}

static bool h_htls_quic_get_recovery_stats(const htls_quic_context_t *context,htls_quic_recovery_stats_t *stats)
{
    if((context==NULL) || (stats==NULL))
    {
        return false;
    }
    memset(stats,0,sizeof(*stats));
    stats->flags.rtt_initialized=context->flags.rtt_initialized;
    stats->latest_rtt_us=context->latest_rtt_us;
    stats->smoothed_rtt_us=context->smoothed_rtt_us;
    stats->rttvar_us=context->rttvar_us;
    stats->min_rtt_us=context->min_rtt_us;
    stats->pto_us=htls_quic_pto_us(context);
    stats->congestion_window=context->congestion_window;
    stats->ssthresh=context->htls_quic_ssthresh;
    stats->bytes_in_flight=context->bytes_in_flight;
    stats->pacing_interval_us=htls_quic_pacing_interval_us(context,(size_t)htls_quic_effective_max_datagram_size(context));
    stats->pto_count=context->pto_count;
    stats->lost_packets=context->lost_packets;
    stats->retransmitted_packets=context->retransmitted_packets;
    stats->acked_packets=context->acked_packets;
    return true;
}

static htls_result_t h_htls_quic_check_timers(htls_quic_context_t *context)
{
    if(context==NULL)
    {
        return HTLS_ERROR;
    }
    htls_result_t result=htls_quic_process_timers_internal(context);
    if(!htls_quic_nonblocking(context) || (result==HTLS_ERROR) || (result==HTLS_CLOSED))
    {
        return result;
    }
    if(!htls_quic_flush_pending_crypto(context) || !htls_quic_flush_control_frames(context))
    {
        return HTLS_WANT_WRITE;
    }
    return result;
}

static bool h_htls_quic_get_connection_stats(const htls_quic_context_t *context,htls_quic_connection_stats_t *stats)
{
    if((context==NULL) || (stats==NULL))
    {
        return false;
    }
    memset(stats,0,sizeof(*stats));
    stats->flags.retry_sent=context->flags.retry_sent;
    stats->flags.retry_received=context->flags.retry_received;
    stats->flags.version_negotiation_sent=context->flags.version_negotiation_sent;
    stats->flags.version_negotiation_received=context->flags.version_negotiation_received;
    stats->negotiated_version=context->htls_quic_version;
    stats->retry_count=context->retry_count;
    stats->version_negotiation_count=context->version_negotiation_count;
    stats->flags.preferred_address_present=context->flags.preferred_address_present;
    stats->flags.path_validated=context->flags.path_validated;
    stats->flags.migration_pending=context->flags.migration_pending;
    stats->flags.migration_failed=context->flags.migration_failed;
    stats->path_challenge_count=context->path_challenge_count;
    stats->path_response_count=context->path_response_count;
    stats->flags.stateless_reset_received=context->flags.stateless_reset_received;
    stats->flags.close_received=context->flags.close_received;
    stats->close_error_code=context->close_error_code;
    stats->flags.idle_timeout=context->flags.idle_timeout;
    stats->peer_connection_id_count=context->peer_cid_count;
    return true;
}

static bool h_htls_quic_get_preferred_address(const htls_quic_context_t *context,uint8_t ipv4[4],uint16_t *port,const uint8_t **cid,size_t *length)
{
    if((context==NULL) || !context->flags.preferred_address_present)
    {
        return false;
    }
    if(ipv4!=NULL)
    {
        memcpy(ipv4,context->preferred_address_ipv4,4);
    }
    if(port!=NULL)
    {
        *port=context->preferred_address_port;
    }
    if(cid!=NULL)
    {
        *cid=context->preferred_address_cid;
    }
    if(length!=NULL)
    {
        *length=context->preferred_address_cid_length;
    }
    return true;
}

static void h_htls_quic_set_io(htls_quic_context_t *context,htls_net_read_callback_t read_callback,htls_net_write_callback_t write_callback,void *usr)
{
    if(context==NULL)
    {
        return;
    }
    context->htls_quic_net.read_callback=read_callback;
    context->htls_quic_net.write_callback=write_callback;
    context->htls_quic_net.user=usr;
    if(context->htls_quic_tls!=NULL)
    {
        context->htls_quic_tls->htls_tls_config.net.read_callback=read_callback;
        context->htls_quic_tls->htls_tls_config.net.write_callback=write_callback;
        context->htls_quic_tls->htls_tls_config.net.user=usr;
    }
}

static htls_result_t h_htls_quic_migrate(htls_quic_context_t *context,htls_net_read_callback_t read_callback,htls_net_write_callback_t write_callback,void *usr)
{
    if((context==NULL) || (context->htls_quic_state!=HTLS_QUIC_STATE_CONNECTED) || (read_callback==NULL) || (write_callback==NULL))
    {
        return HTLS_ERROR;
    }
    context->pending_net=context->htls_quic_net;
    context->pending_net.read_callback=read_callback;
    context->pending_net.write_callback=write_callback;
    context->pending_net.close_callback=NULL;
    context->pending_net.flags.closed=0;
    context->pending_net.htls_net_user=usr;
    htls_quic_fill_random(context->path_challenge,sizeof(context->path_challenge));
    context->flags.migration_pending=true;
    context->flags.migration_failed=false;
    context->flags.path_validated=false;
    context->migration_deadline_ms=htls_quic_now_ms()+htls_quic_pto_us(context)/1000+1;
    htls_quic_frame_t frame;
    memset(&frame,0,sizeof(frame));
    frame.type=HTLS_QUIC_FRAME_PATH_CHALLENGE;
    memcpy(frame.u.path_challenge.data,context->path_challenge,8);
    /* 在候选路径上发送PATH_CHALLENGE，验证成功前不切换主路径。 */
    htls_net_t saved_net=context->htls_quic_net;
    context->htls_quic_net=context->pending_net;
    htls_result_t result=htls_quic_send_frame(context,HTLS_QUIC_PACKET_ONE_RTT,HTLS_QUIC_PN_SPACE_APPLICATION,&frame);
    context->htls_quic_net=saved_net;
    if(result!=HTLS_OK)
    {
        context->flags.migration_pending=false;
        context->flags.migration_failed=true;
        return result;
    }
    return HTLS_OK;
}

static bool h_htls_quic_is_path_validated(const htls_quic_context_t *context)
{
    return (context!=NULL) && context->flags.path_validated;
}

static void htls_quic_generate_reset_token(htls_quic_context_t *context,uint64_t sequence,uint8_t token[16])
{
    if((context==NULL) || (token==NULL))
    {
        return;
    }
    if(hgetrandom(token,16,0)==(hgetrandom_ssize_t)16)
    {
        return;
    }
    /* hgetrandom失败时使用上下文相关的确定性摘要，避免退化为可预测的sequence字节。 */
    uint8_t seed[128];
    size_t seed_length=0;
    if(context->scid_length<=sizeof(context->scid))
    {
        memcpy(seed+seed_length,context->scid,context->scid_length);
        seed_length+=context->scid_length;
    }
    for(size_t i=0; (i<8) && ((seed_length+1)<sizeof(seed)); i++)
    {
        seed[seed_length++]=(uint8_t)(sequence>>(i*8));
    }
    uint64_t now=htls_quic_now_us();
    for(size_t i=0; (i<8) && ((seed_length+1)<sizeof(seed)); i++)
    {
        seed[seed_length++]=(uint8_t)(now>>(i*8));
    }
    size_t address_length=context->htls_quic_net.peer_address_length;
    if(address_length>HTLS_NET_ADDRESS_MAX)
    {
        address_length=HTLS_NET_ADDRESS_MAX;
    }
    if((seed_length+address_length)<sizeof(seed))
    {
        memcpy(seed+seed_length,context->htls_quic_net.peer_address,address_length);
        seed_length+=address_length;
    }
    uint8_t digest[32];
    (void)hsha2_sha256(seed,seed_length,digest);
    memcpy(token,digest,16);
    memset(digest,0,sizeof(digest));
    memset(seed,0,sizeof(seed));
}

static htls_result_t h_htls_quic_issue_connection_id(htls_quic_context_t *context,uint64_t sequence)
{
    if((context==NULL) || (context->htls_quic_state!=HTLS_QUIC_STATE_CONNECTED)
            || context->htls_quic_config.flags.disable_connection_id)
    {
        return HTLS_ERROR;
    }
    htls_quic_frame_t frame;
    memset(&frame,0,sizeof(frame));
    frame.type=HTLS_QUIC_FRAME_NEW_CONNECTION_ID;
    frame.u.new_connection_id.sequence=sequence;
    frame.u.new_connection_id.retire_prior_to=0;
    frame.u.new_connection_id.cid_length=context->scid_length;
    memcpy(frame.u.new_connection_id.cid,context->scid,context->scid_length);
    frame.u.new_connection_id.cid[context->scid_length-1]^=(uint8_t)(sequence&0xFF);
    htls_quic_generate_reset_token(context,sequence,frame.u.new_connection_id.reset_token);
    return htls_quic_send_frame(context,HTLS_QUIC_PACKET_ONE_RTT,HTLS_QUIC_PN_SPACE_APPLICATION,&frame);
}

static bool h_htls_quic_get_peer_stateless_reset_token(const htls_quic_context_t *context,uint8_t token[16])
{
    if((context==NULL) || (token==NULL))
    {
        return false;
    }
    for(size_t i=0; i<HTLS_QUIC_MAX_PEER_CIDS; i++)
    {
        if(context->peer_cids[i].flags.used)
        {
            memcpy(token,context->peer_cids[i].reset_token,16);
            return true;
        }
    }
    if(context->flags.peer_stateless_reset_token_valid)
    {
        memcpy(token,context->peer_stateless_reset_token,16);
        return true;
    }
    return false;
}

static htls_result_t h_htls_quic_close(htls_quic_context_t *context,uint64_t error_code,const char *reason)
{
    if(context==NULL)
    {
        return HTLS_ERROR;
    }
    if((context->htls_quic_state!=HTLS_QUIC_STATE_CONNECTED) && (context->htls_quic_state!=HTLS_QUIC_STATE_HANDSHAKE))
    {
        return HTLS_ERROR;
    }
    context->close_error_code=error_code;
    htls_quic_frame_t frame;
    memset(&frame,0,sizeof(frame));
    frame.type=HTLS_QUIC_FRAME_CONNECTION_CLOSE_APP;
    frame.u.connection_close.error_code=error_code;
    frame.u.connection_close.reason=(const uint8_t *)reason;
    frame.u.connection_close.reason_length=(reason!=NULL)?strlen(reason):0;
    (void)htls_quic_send_control_frame(context,HTLS_QUIC_PACKET_ONE_RTT,HTLS_QUIC_PN_SPACE_APPLICATION,&frame,NULL);
    context->htls_quic_state=HTLS_QUIC_STATE_CLOSING;
    uint64_t pto_ms=htls_quic_pto_us(context)/1000;
    if(pto_ms<50)
    {
        pto_ms=50;
    }
    context->close_deadline_ms=htls_quic_now_ms()+3*pto_ms;
    htls_ops_emit_connection_close(context->htls_quic_tls,HTLS_OPS_REASON_LOCAL,(uint32_t)error_code);
    return HTLS_OK;
}

static htls_result_t h_htls_quic_read(htls_quic_context_t *context,uint8_t *buffer,size_t length,size_t *read_length)
{
    return h_htls_quic_stream_read(context,0,buffer,length,read_length,NULL);
}

static htls_result_t h_htls_quic_write(htls_quic_context_t *context,const uint8_t *buffer,size_t length,size_t *written_length)
{
    if((context==NULL) || (written_length==NULL))
    {
        return HTLS_ERROR;
    }
    *written_length=0;
    htls_quic_stream_t *stream=htls_quic_stream_find(context,0);
    if(stream==NULL && (context->htls_quic_state==HTLS_QUIC_STATE_CONNECTED))
    {
        uint64_t stream_id=0;
        htls_result_t open_result=h_htls_quic_stream_open(context,true,&stream_id);
        if(open_result!=HTLS_OK || stream_id!=0)
        {
            return open_result==HTLS_OK?HTLS_ERROR:open_result;
        }
        stream=htls_quic_stream_find(context,0);
    }
    if(stream==NULL)
    {
        return HTLS_ERROR;
    }
    return htls_quic_stream_send_data(context,stream,buffer,length,false,written_length);
}

static htls_result_t h_htls_quic_shutdown(htls_quic_context_t *context)
{
    if(context==NULL)
    {
        return HTLS_ERROR;
    }
    if((context->htls_quic_state==HTLS_QUIC_STATE_CONNECTED) || (context->htls_quic_state==HTLS_QUIC_STATE_HANDSHAKE))
    {
        htls_quic_frame_t frame;
        memset(&frame,0,sizeof(frame));
        frame.type=HTLS_QUIC_FRAME_CONNECTION_CLOSE;
        /* 关闭前尽力发送一次，随后立即释放本地网络。 */
        (void)htls_quic_send_frame(context,HTLS_QUIC_PACKET_ONE_RTT,HTLS_QUIC_PN_SPACE_APPLICATION,&frame);
    }
    context->htls_quic_state=HTLS_QUIC_STATE_CLOSED;
    htls_net_close(&context->htls_quic_net);
    htls_ops_emit_connection_close(context->htls_quic_tls,HTLS_OPS_REASON_SHUTDOWN,0);
    return HTLS_OK;
}

static htls_quic_state_t h_htls_quic_get_state(const htls_quic_context_t *context)
{
    return (context!=NULL)?context->htls_quic_state:HTLS_QUIC_STATE_CLOSED;
}

static bool h_htls_quic_is_connected(const htls_quic_context_t *context)
{
    return (context!=NULL) && (context->htls_quic_state==HTLS_QUIC_STATE_CONNECTED);
}

static void h_htls_quic_set_nonblocking(htls_quic_context_t *context,bool nonblocking)
{
    if(context==NULL)
    {
        return;
    }
    context->htls_quic_config.tls.flags.nonblocking=nonblocking;
    if(context->htls_quic_tls!=NULL)
    {
        h_htls_set_nonblocking(context->htls_quic_tls,nonblocking);
    }
}

static bool h_htls_quic_is_nonblocking(const htls_quic_context_t *context)
{
    return htls_quic_nonblocking(context);
}

static void h_htls_quic_set_idle_timeout(htls_quic_context_t *context,uint32_t idle_timeout_ms)
{
    if(context==NULL)
    {
        return;
    }
    context->htls_quic_config.idle_timeout_ms=idle_timeout_ms;
    context->last_activity_ms=htls_quic_now_ms();
    htls_quic_refresh_idle_deadline(context);
}

static uint64_t h_htls_quic_get_idle_deadline(const htls_quic_context_t *context)
{
    return (context!=NULL)?context->idle_deadline_ms:0;
}

static bool h_htls_quic_get_source_connection_id(const htls_quic_context_t *context,const uint8_t **cid,size_t *length)
{
    if((context==NULL) || (cid==NULL) || (length==NULL))
    {
        return false;
    }
    *cid=context->scid;
    *length=context->scid_length;
    return true;
}

static bool h_htls_quic_get_destination_connection_id(const htls_quic_context_t *context,const uint8_t **cid,size_t *length)
{
    if((context==NULL) || (cid==NULL) || (length==NULL))
    {
        return false;
    }
    *cid=context->dcid;
    *length=context->dcid_length;
    return true;
}

static bool h_htls_quic_get_peer_transport_parameters(const htls_quic_context_t *context,const uint8_t **parameters,size_t *length)
{
    if((context==NULL) || (context->htls_quic_tls==NULL) || (parameters==NULL) || (length==NULL))
    {
        return false;
    }
    *parameters=context->htls_quic_tls->quic_peer_transport_parameters;
    *length=context->htls_quic_tls->quic_peer_transport_parameters_length;
    return true;
}

static const char *h_htls_quic_get_alpn(const htls_quic_context_t *context)
{
    if((context==NULL) || (context->htls_quic_tls==NULL))
    {
        return NULL;
    }
    return context->htls_quic_tls->alpn_protocol;
}

static bool h_htls_quic_is_early_data_accepted(const htls_quic_context_t *context)
{
    if((context==NULL) || (context->htls_quic_tls==NULL))
    {
        return false;
    }
    return context->htls_quic_tls->flags.tls13_early_data_accepted;
}

static htls_result_t h_htls_quic_write_early_data(htls_quic_context_t *context,const uint8_t *buffer,size_t length,size_t *written_length)
{
    if((context==NULL) || ((buffer==NULL) && (length>0)) || (written_length==NULL))
    {
        return HTLS_ERROR;
    }
    *written_length=0;
    if(!context->flags.early_write_ready)
    {
        return HTLS_ERROR;
    }
    if(length>0)
    {
        htls_quic_stream_t *stream=htls_quic_stream_find(context,0);
        if(stream==NULL)
        {
            stream=htls_quic_stream_allocate(context,0,true);
            if(stream==NULL)
            {
                return HTLS_ERROR;
            }
        }
        size_t max_payload=htls_quic_max_send_payload(context);
        size_t chunk=(length<max_payload)?length:max_payload;
        /* 已获得对端参数时按连接级流控裁剪。 */
        if(context->peer_max_data>0)
        {
            uint64_t available=(context->peer_max_data>context->send_data_total)?(context->peer_max_data-context->send_data_total):0;
            if((uint64_t)chunk>available)
            {
                chunk=(size_t)available;
            }
        }
        if((stream->send_limit>0) && (stream->send_offset<stream->send_limit))
        {
            uint64_t stream_available=stream->send_limit-stream->send_offset;
            if((uint64_t)chunk>stream_available)
            {
                chunk=(size_t)stream_available;
            }
        }
        if(chunk==0)
        {
            return HTLS_OK;
        }
        htls_quic_frame_t frame;
        memset(&frame,0,sizeof(frame));
        frame.type=HTLS_QUIC_FRAME_STREAM+0x06;
        frame.u.stream.stream_id=0;
        frame.u.stream.offset=stream->send_offset;
        frame.u.stream.data=buffer;
        frame.u.stream.length=chunk;
        htls_result_t result=htls_quic_send_frame(context,HTLS_QUIC_PACKET_ZERO_RTT,HTLS_QUIC_PN_SPACE_APPLICATION,&frame);
        if(result==HTLS_ERROR)
        {
            return HTLS_ERROR;
        }
        if(result!=HTLS_OK)
        {
            return result;
        }
        stream->send_offset+=chunk;
        context->send_data_total+=chunk;
        context->early_data_bytes_sent+=chunk;
        *written_length=chunk;
    }
    return HTLS_OK;
}

static htls_result_t h_htls_quic_key_update(htls_quic_context_t *context,bool request_update)
{
    (void)request_update;
    if((context==NULL) || (context->htls_quic_tls==NULL) || (context->htls_quic_state!=HTLS_QUIC_STATE_CONNECTED)
            || !context->flags.app_write_ready || !context->flags.handshake_confirmed
            || !context->flags.write_key_phase_lowest_valid || !context->flags.largest_acked_1rtt_valid
            || (context->largest_acked_1rtt_pn<context->write_key_phase_lowest_pn))
    {
        return HTLS_ERROR;
    }
    htls_context_t *tls=context->htls_quic_tls;
    size_t hash_length=tls->tls13_hash_length;
    size_t key_length=tls->tls13_key_length;
    uint8_t next_secret[HTLS_MAX_HASH_LENGTH];
    uint8_t next_key[32];
    uint8_t next_iv[12];
    if((hash_length==0) || (hash_length>sizeof(next_secret)) || (key_length==0) || (key_length>sizeof(next_key))
            || !htls_hkdf_expand_label(false,tls->prf_hash,tls->tls13_write_traffic_secret,hash_length,"quic ku",NULL,0,next_secret,hash_length)
            || !htls_quic_hkdf_expand(tls->prf_hash,next_secret,hash_length,"quic key",next_key,key_length)
            || !htls_quic_hkdf_expand(tls->prf_hash,next_secret,hash_length,"quic iv",next_iv,sizeof(next_iv)))
    {
        return HTLS_ERROR;
    }
    /* RFC 9001 6.1：标签"quic ku"，仅更新key/iv，HP密钥不变。 */
    memcpy(context->write_key[3],next_key,key_length);
    memcpy(context->write_iv[3],next_iv,sizeof(next_iv));
    context->write_key_length[3]=key_length;
    memcpy(tls->tls13_write_traffic_secret,next_secret,hash_length);
    tls->tls13_write_generation++;
    context->write_key_update_generation++;
    context->flags.write_key_phase=!context->flags.write_key_phase;
    context->write_key_phase_lowest_pn=context->next_packet_number[HTLS_QUIC_PN_SPACE_APPLICATION];
    context->flags.write_key_phase_lowest_valid=true;
    context->flags.app_write_ready=true;
    htls_ops_emit_key_update(tls,false,request_update);
    memset(next_secret,0,sizeof(next_secret));
    memset(next_key,0,sizeof(next_key));
    memset(next_iv,0,sizeof(next_iv));
    return HTLS_OK;
}

#if HTLS_ENABLE_INTERNAL_TEST_API
bool htls_internal_test_quic_pacing(htls_quic_context_t *context,uint64_t last_us,uint64_t now_us,size_t packet_size)
{
    if(context==NULL)
    {
        return false;
    }
    context->pacing_last_us=last_us;
    context->pacing_tokens=0;
    return htls_quic_pacing_allow(context,packet_size,now_us);
}

bool htls_internal_test_quic_vn_dcid_changed(htls_quic_context_t *context)
{
    return (context!=NULL) && context->flags.version_negotiation_dcid_changed;
}

uint64_t htls_internal_test_quic_effective_idle_ms(htls_quic_context_t *context)
{
    return htls_quic_effective_idle_timeout_ms(context);
}

bool htls_internal_test_quic_local_transport_parameters(htls_quic_context_t *context,const uint8_t **data,size_t *length)
{
    if((context==NULL) || (data==NULL) || (length==NULL))
    {
        return false;
    }
    *data=context->local_transport_parameters;
    *length=context->local_transport_parameters_length;
    return true;
}

bool htls_internal_test_quic_frame_allowed(uint8_t level,uint8_t type)
{
    return htls_quic_frame_allowed_for_level(level,type);
}

bool htls_internal_test_quic_process_frames(htls_quic_context_t *context,uint8_t level,const uint8_t *data,size_t length)
{
    bool ack_eliciting=false;
    return htls_quic_process_frames(context,level,data,length,&ack_eliciting)==HTLS_OK;
}

size_t htls_internal_test_quic_fill_pending_control(htls_quic_context_t *context,size_t count)
{
    if(context==NULL)
    {
        return 0;
    }
    size_t filled=0;
    for(size_t i=0; i<count; i++)
    {
        htls_quic_frame_t frame;
        memset(&frame,0,sizeof(frame));
        frame.type=HTLS_QUIC_FRAME_PATH_RESPONSE;
        uint64_t marker=i+1;
        for(size_t j=0; j<8; j++)
        {
            frame.u.path_challenge.data[j]=(uint8_t)(marker>>(8*(j%8)));
        }
        if(!htls_quic_pending_control_push(context,HTLS_QUIC_PACKET_ONE_RTT,HTLS_QUIC_PN_SPACE_APPLICATION,&frame))
        {
            break;
        }
        filled++;
    }
    return filled;
}

size_t htls_internal_test_quic_pending_control_count(const htls_quic_context_t *context)
{
    if(context==NULL)
    {
        return 0;
    }
    size_t count=0;
    for(size_t i=0; i<HTLS_QUIC_PENDING_CONTROL_COUNT; i++)
    {
        if(context->pending_control[i].flags.used)
        {
            count++;
        }
    }
    return count;
}

bool htls_internal_test_quic_flush_control(htls_quic_context_t *context)
{
    return htls_quic_flush_control_frames(context);
}

bool htls_internal_test_quic_pending_crypto_valid(const htls_quic_context_t *context,uint8_t level)
{
    if((context==NULL) || (level>3))
    {
        return false;
    }
    return context->pending_crypto[level].flags.valid;
}

uint64_t htls_internal_test_quic_pending_crypto_offset(const htls_quic_context_t *context,uint8_t level)
{
    if((context==NULL) || (level>3))
    {
        return 0;
    }
    return context->pending_crypto[level].offset;
}

void htls_internal_test_quic_set_stream_alloc_fail(htls_quic_context_t *context,bool fail)
{
    if(context!=NULL)
    {
        context->flags.stream_alloc_test_fail=fail;
    }
}

void htls_internal_test_quic_stream_limits(const htls_quic_context_t *context,size_t *table,size_t *remote_limit,size_t *remote_count)
{
    if(table!=NULL) *table=context?context->htls_quic_stream_count:0;
    if(remote_limit!=NULL) *remote_limit=context?context->remote_stream_limit:0;
    if(remote_count!=NULL) *remote_count=context?context->remote_stream_count:0;
}

void htls_internal_test_quic_disable_certificate_compression(htls_quic_context_t *context,bool disable)
{
    if((context!=NULL) && (context->htls_quic_tls!=NULL))
    {
        htls_internal_test_disable_certificate_compression(context->htls_quic_tls,disable);
    }
}

htls_error_t htls_internal_test_quic_tls_error(const htls_quic_context_t *context)
{
    return ((context!=NULL) && (context->htls_quic_tls!=NULL))?h_htls_get_error(context->htls_quic_tls):HTLS_ERROR_INVALID_ARGUMENT;
}

bool htls_internal_test_quic_cert_compression_disabled(const htls_quic_context_t *context)
{
    return (context!=NULL) && (context->htls_quic_tls!=NULL) && context->htls_quic_tls->certificate_compression_disabled;
}

size_t htls_internal_test_quic_crypto_capacity(const htls_quic_context_t *context,uint8_t level)
{
    if((context==NULL) || (level>3))
    {
        return 0;
    }
    return context->crypto_receive[level].capacity;
}

size_t htls_internal_test_quic_crypto_offset(const htls_quic_context_t *context,uint8_t level)
{
    if((context==NULL) || (level>3))
    {
        return 0;
    }
    return (size_t)context->crypto_receive_offset[level];
}

void htls_internal_test_quic_local_stream_credits(const htls_quic_context_t *context,uint64_t *bidi,uint64_t *uni)
{
    if(bidi!=NULL) *bidi=context?context->local_max_streams_bidi:0;
    if(uni!=NULL) *uni=context?context->local_max_streams_uni:0;
}

bool htls_internal_test_quic_force_retransmit(htls_quic_context_t *context)
{
    if(context==NULL)
    {
        return false;
    }
    return htls_quic_retransmit_oldest(context,htls_quic_now_us());
}

bool htls_internal_test_quic_crypto_receive(htls_quic_context_t *context,uint8_t level,uint64_t offset,const uint8_t *data,size_t length)
{
    return htls_quic_crypto_receive(context,level,offset,data,length);
}

size_t htls_internal_test_quic_stream_rx_capacity(const htls_quic_context_t *context,uint64_t stream_id)
{
    if(context==NULL)
    {
        return 0;
    }
    htls_quic_stream_t *stream=htls_quic_stream_find((htls_quic_context_t *)context,stream_id);
    return (stream!=NULL)?stream->rx_capacity:0;
}

bool htls_internal_test_quic_stream_receive(htls_quic_context_t *context,uint64_t stream_id,uint64_t offset,const uint8_t *data,size_t length,bool fin)
{
    if((context==NULL) || ((data==NULL) && (length>0)))
    {
        return false;
    }
    htls_quic_frame_t frame;
    memset(&frame,0,sizeof(frame));
    frame.type=HTLS_QUIC_FRAME_STREAM+0x06+(fin?0x01:0x00);
    frame.u.stream.stream_id=stream_id;
    frame.u.stream.offset=offset;
    frame.u.stream.length=length;
    frame.u.stream.data=data;
    frame.u.stream.flags.fin=fin;
    return htls_quic_stream_receive(context,&frame);
}

uint64_t htls_internal_test_quic_retire_sent(htls_quic_context_t *context)
{
    return (context!=NULL)?context->retire_connection_id_sent:0;
}

bool htls_internal_test_quic_send_new_connection_id(htls_quic_context_t *context,uint64_t sequence,uint64_t retire_prior_to,const uint8_t *cid,size_t cid_length)
{
    if((context==NULL) || (cid==NULL) || (cid_length>HTLS_QUIC_MAX_CID_LENGTH))
    {
        return false;
    }
    htls_quic_frame_t frame;
    memset(&frame,0,sizeof(frame));
    frame.type=HTLS_QUIC_FRAME_NEW_CONNECTION_ID;
    frame.u.new_connection_id.sequence=sequence;
    frame.u.new_connection_id.retire_prior_to=retire_prior_to;
    frame.u.new_connection_id.cid_length=cid_length;
    memcpy(frame.u.new_connection_id.cid,cid,cid_length);
    htls_quic_generate_reset_token(context,sequence,frame.u.new_connection_id.reset_token);
    return htls_quic_send_frame(context,HTLS_QUIC_PACKET_ONE_RTT,HTLS_QUIC_PN_SPACE_APPLICATION,&frame)==HTLS_OK;
}

bool htls_internal_test_quic_parse_transport_parameters(htls_quic_context_t *context,const uint8_t *data,size_t length)
{
    if((context==NULL) || (context->htls_quic_tls==NULL) || (data==NULL)
            || (length>sizeof(context->htls_quic_tls->quic_peer_transport_parameters)))
    {
        return false;
    }
    memcpy(context->htls_quic_tls->quic_peer_transport_parameters,data,length);
    context->htls_quic_tls->quic_peer_transport_parameters_length=length;
    return htls_quic_parse_transport_parameters(context);
}

bool htls_internal_test_quic_implicit_stream(htls_quic_context_t *context,uint64_t stream_id)
{
    if(context==NULL)
    {
        return false;
    }
    bool ok=false;
    htls_quic_stream_t *stream=htls_quic_stream_get_or_create(context,stream_id,&ok);
    return ok && (stream!=NULL);
}

bool htls_internal_test_quic_allocate_stream(htls_quic_context_t *context,uint64_t stream_id,bool local)
{
    if((context==NULL) || (htls_quic_stream_find(context,stream_id)!=NULL))
    {
        return false;
    }
    return htls_quic_stream_allocate(context,stream_id,local)!=NULL;
}

void htls_internal_test_quic_peer_ack_params(const htls_quic_context_t *context,uint64_t *ack_delay_exponent,uint64_t *max_ack_delay_ms)
{
    if(ack_delay_exponent!=NULL) *ack_delay_exponent=context?context->peer_ack_delay_exponent:0;
    if(max_ack_delay_ms!=NULL) *max_ack_delay_ms=context?context->peer_max_ack_delay_ms:0;
}

void htls_internal_test_quic_set_peer_address(htls_quic_context_t *context,const uint8_t *address,size_t address_length)
{
    if(context==NULL)
    {
        return;
    }
    if(address_length>sizeof(context->htls_quic_net.peer_address))
    {
        address_length=sizeof(context->htls_quic_net.peer_address);
    }
    if((address!=NULL) && (address_length>0))
    {
        memcpy(context->htls_quic_net.peer_address,address,address_length);
    }
    context->htls_quic_net.peer_address_length=address_length;
}

uint32_t htls_internal_test_quic_now_ms(void)
{
    return (uint32_t)htls_quic_now_ms();
}

bool htls_internal_test_quic_retry_token_generate(htls_quic_context_t *context,
        const uint8_t *odcid,size_t odcid_length,const uint8_t *scid,size_t scid_length,
        uint8_t *token,size_t *token_length)
{
    return htls_quic_retry_token_generate(context,odcid,odcid_length,scid,scid_length,token,token_length);
}

bool htls_internal_test_quic_retry_token_validate(htls_quic_context_t *context,
        const uint8_t *token,size_t token_length,const uint8_t *odcid,size_t odcid_length,
        const uint8_t *scid,size_t scid_length,uint32_t now_ms)
{
    return htls_quic_retry_token_validate(context,token,token_length,odcid,odcid_length,scid,scid_length,now_ms);
}

bool htls_internal_test_quic_retry_integrity_tag(const uint8_t *odcid,size_t odcid_length,const uint8_t *retry_packet,size_t retry_length,uint8_t tag[16])
{
    return htls_quic_retry_integrity_tag(odcid,odcid_length,retry_packet,retry_length,tag);
}

void htls_internal_test_quic_set_role(htls_quic_context_t *context,uint8_t role)
{
    if(context!=NULL)
    {
        context->htls_quic_config.role=(htls_role_t)role;
    }
}

void htls_internal_test_quic_set_amplification(htls_quic_context_t *context,uint64_t received,uint64_t sent,bool validated)
{
    if(context!=NULL)
    {
        context->bytes_received=received;
        context->bytes_sent=sent;
        context->flags.address_validated=validated;
    }
}

bool htls_internal_test_quic_amplification_allows(const htls_quic_context_t *context,size_t length)
{
    return htls_quic_amplification_allows(context,length);
}

bool htls_internal_test_quic_initial_datagram_allowed(const htls_quic_context_t *context,const uint8_t *data,size_t length)
{
    return htls_quic_initial_datagram_allowed(context,data,length);
}

void htls_internal_test_quic_reset_token(htls_quic_context_t *context,uint64_t sequence,uint8_t token[16])
{
    htls_quic_generate_reset_token(context,sequence,token);
}

bool htls_internal_test_quic_late_stream(htls_quic_context_t *context,uint64_t stream_id,uint64_t offset,const uint8_t *data,size_t length,bool fin)
{
    htls_quic_frame_t frame;
    memset(&frame,0,sizeof(frame));
    frame.type=HTLS_QUIC_FRAME_STREAM+0x06+(fin?0x01:0x00);
    frame.u.stream.stream_id=stream_id;
    frame.u.stream.offset=offset;
    frame.u.stream.data=data;
    frame.u.stream.length=length;
    frame.u.stream.flags.fin=fin;
    return htls_quic_stream_receive(context,&frame);
}

bool htls_internal_test_quic_late_reset(htls_quic_context_t *context,uint64_t stream_id,uint64_t final_size)
{
    htls_quic_frame_t frame;
    memset(&frame,0,sizeof(frame));
    frame.type=HTLS_QUIC_FRAME_RESET_STREAM;
    frame.u.reset_stream.stream_id=stream_id;
    frame.u.reset_stream.final_size=final_size;
    return htls_quic_stream_reset_received(context,&frame);
}

void htls_internal_test_quic_late_stop(htls_quic_context_t *context,uint64_t stream_id)
{
    htls_quic_frame_t frame;
    memset(&frame,0,sizeof(frame));
    frame.type=HTLS_QUIC_FRAME_STOP_SENDING;
    frame.u.stop_sending.stream_id=stream_id;
    htls_quic_handle_stop_sending(context,&frame);
}

void htls_internal_test_quic_late_max_stream_data(htls_quic_context_t *context,uint64_t stream_id,uint64_t maximum)
{
    htls_quic_frame_t frame;
    memset(&frame,0,sizeof(frame));
    frame.type=HTLS_QUIC_FRAME_MAX_STREAM_DATA;
    frame.u.max_stream_data.stream_id=stream_id;
    frame.u.max_stream_data.maximum=maximum;
    htls_quic_handle_max_stream_data(context,&frame);
}

void htls_internal_test_quic_handle_ack(htls_quic_context_t *context,uint64_t largest_acked,uint64_t first_range,const uint64_t *gaps,const uint64_t *lengths,size_t range_count)
{
    if(context==NULL)
    {
        return;
    }
    htls_quic_frame_t frame;
    memset(&frame,0,sizeof(frame));
    frame.type=HTLS_QUIC_FRAME_ACK;
    frame.u.ack.largest_acked=largest_acked;
    frame.u.ack.first_range=first_range;
    frame.u.ack.range_count=(range_count>HTLS_QUIC_MAX_ACK_RANGES)?HTLS_QUIC_MAX_ACK_RANGES:range_count;
    for(size_t i=0; i<frame.u.ack.range_count; i++)
    {
        frame.u.ack.ranges[i].gap=(gaps!=NULL)?gaps[i]:0;
        frame.u.ack.ranges[i].length=(lengths!=NULL)?lengths[i]:0;
    }
    htls_quic_handle_ack(context,&frame,3);
}
#endif


static int h_quic_lock(const htls_quic_context_t *context)
{
    if(context==NULL)
    {
        return 0;
    }
    return htls_lock_acquire(context->htls_quic_config.tls.lock_callback,context->htls_quic_config.tls.unlock_callback,context->htls_quic_config.tls.lock_usr);
}

static void h_quic_unlock(int lock_token,const htls_quic_context_t *context)
{
    if(context==NULL)
    {
        return;
    }
#if HTLS_ENABLE_OPS_HOOKS
    htls_ops_dispatch_snapshot_t ops_snapshot;
    htls_ops_snapshot_take(context->htls_quic_tls,&ops_snapshot);
#endif
    if(lock_token!=0)
    {
        htls_lock_release(lock_token,context->htls_quic_config.tls.unlock_callback,context->htls_quic_config.tls.lock_usr);
    }
#if HTLS_ENABLE_OPS_HOOKS
    htls_ops_snapshot_dispatch(&ops_snapshot);
#endif
}
htls_result_t htls_quic_connect(htls_quic_context_t *context)
{
    int lock_token=h_quic_lock(context);
    htls_result_t result=h_htls_quic_connect(context);
    h_quic_unlock(lock_token,context);
    return result;
}
htls_result_t htls_quic_read(htls_quic_context_t *context,uint8_t *buffer,size_t length,size_t *read_length)
{
    int lock_token=h_quic_lock(context);
    htls_result_t result=h_htls_quic_read(context,buffer,length,read_length);
    h_quic_unlock(lock_token,context);
    return result;
}
htls_result_t htls_quic_write(htls_quic_context_t *context,const uint8_t *buffer,size_t length,size_t *written_length)
{
    int lock_token=h_quic_lock(context);
    htls_result_t result=h_htls_quic_write(context,buffer,length,written_length);
    h_quic_unlock(lock_token,context);
    return result;
}
htls_result_t htls_quic_stream_open(htls_quic_context_t *context,bool bidirectional,uint64_t *stream_id)
{
    int lock_token=h_quic_lock(context);
    htls_result_t result=h_htls_quic_stream_open(context,bidirectional,stream_id);
    h_quic_unlock(lock_token,context);
    return result;
}
htls_result_t htls_quic_stream_write(htls_quic_context_t *context,uint64_t stream_id,const uint8_t *buffer,size_t length,bool fin,size_t *written_length)
{
    int lock_token=h_quic_lock(context);
    htls_result_t result=h_htls_quic_stream_write(context,stream_id,buffer,length,fin,written_length);
    h_quic_unlock(lock_token,context);
    return result;
}
htls_result_t htls_quic_stream_read(htls_quic_context_t *context,uint64_t stream_id,uint8_t *buffer,size_t length,size_t *read_length,bool *fin)
{
    int lock_token=h_quic_lock(context);
    htls_result_t result=h_htls_quic_stream_read(context,stream_id,buffer,length,read_length,fin);
    h_quic_unlock(lock_token,context);
    return result;
}
htls_result_t htls_quic_stream_reset(htls_quic_context_t *context,uint64_t stream_id,uint64_t error_code)
{
    int lock_token=h_quic_lock(context);
    htls_result_t result=h_htls_quic_stream_reset(context,stream_id,error_code);
    h_quic_unlock(lock_token,context);
    return result;
}
htls_result_t htls_quic_stream_stop_sending(htls_quic_context_t *context,uint64_t stream_id,uint64_t error_code)
{
    int lock_token=h_quic_lock(context);
    htls_result_t result=h_htls_quic_stream_stop_sending(context,stream_id,error_code);
    h_quic_unlock(lock_token,context);
    return result;
}
bool htls_quic_stream_get_info(const htls_quic_context_t *context,uint64_t stream_id,htls_quic_stream_info_t *info)
{
    int lock_token=h_quic_lock(context);
    bool result=h_htls_quic_stream_get_info(context,stream_id,info);
    h_quic_unlock(lock_token,context);
    return result;
}
bool htls_quic_get_flow_control(const htls_quic_context_t *context,uint64_t *send_limit,uint64_t *send_used,uint64_t *recv_limit,uint64_t *recv_used)
{
    int lock_token=h_quic_lock(context);
    bool result=h_htls_quic_get_flow_control(context,send_limit,send_used,recv_limit,recv_used);
    h_quic_unlock(lock_token,context);
    return result;
}
bool htls_quic_get_recovery_stats(const htls_quic_context_t *context,htls_quic_recovery_stats_t *stats)
{
    int lock_token=h_quic_lock(context);
    bool result=h_htls_quic_get_recovery_stats(context,stats);
    h_quic_unlock(lock_token,context);
    return result;
}
htls_result_t htls_quic_check_timers(htls_quic_context_t *context)
{
    int lock_token=h_quic_lock(context);
    htls_result_t result=h_htls_quic_check_timers(context);
    h_quic_unlock(lock_token,context);
    return result;
}
bool htls_quic_get_connection_stats(const htls_quic_context_t *context,htls_quic_connection_stats_t *stats)
{
    int lock_token=h_quic_lock(context);
    bool result=h_htls_quic_get_connection_stats(context,stats);
    h_quic_unlock(lock_token,context);
    return result;
}
bool htls_quic_get_preferred_address(const htls_quic_context_t *context,uint8_t ipv4[4],uint16_t *port,const uint8_t **cid,size_t *length)
{
    int lock_token=h_quic_lock(context);
    bool result=h_htls_quic_get_preferred_address(context,ipv4,port,cid,length);
    h_quic_unlock(lock_token,context);
    return result;
}
void htls_quic_set_io(htls_quic_context_t *context,htls_net_read_callback_t read_callback,htls_net_write_callback_t write_callback,void *usr)
{
    int lock_token=h_quic_lock(context);
    h_htls_quic_set_io(context,read_callback,write_callback,usr);
    h_quic_unlock(lock_token,context);
}
htls_result_t htls_quic_migrate(htls_quic_context_t *context,htls_net_read_callback_t read_callback,htls_net_write_callback_t write_callback,void *usr)
{
    int lock_token=h_quic_lock(context);
    htls_result_t result=h_htls_quic_migrate(context,read_callback,write_callback,usr);
    h_quic_unlock(lock_token,context);
    return result;
}
bool htls_quic_is_path_validated(const htls_quic_context_t *context)
{
    int lock_token=h_quic_lock(context);
    bool result=h_htls_quic_is_path_validated(context);
    h_quic_unlock(lock_token,context);
    return result;
}
htls_result_t htls_quic_issue_connection_id(htls_quic_context_t *context,uint64_t sequence)
{
    int lock_token=h_quic_lock(context);
    htls_result_t result=h_htls_quic_issue_connection_id(context,sequence);
    h_quic_unlock(lock_token,context);
    return result;
}
bool htls_quic_get_peer_stateless_reset_token(const htls_quic_context_t *context,uint8_t token[16])
{
    int lock_token=h_quic_lock(context);
    bool result=h_htls_quic_get_peer_stateless_reset_token(context,token);
    h_quic_unlock(lock_token,context);
    return result;
}
htls_result_t htls_quic_close(htls_quic_context_t *context,uint64_t error_code,const char *reason)
{
    int lock_token=h_quic_lock(context);
    htls_result_t result=h_htls_quic_close(context,error_code,reason);
    h_quic_unlock(lock_token,context);
    return result;
}
htls_result_t htls_quic_shutdown(htls_quic_context_t *context)
{
    int lock_token=h_quic_lock(context);
    htls_result_t result=h_htls_quic_shutdown(context);
    h_quic_unlock(lock_token,context);
    return result;
}
htls_quic_state_t htls_quic_get_state(const htls_quic_context_t *context)
{
    int lock_token=h_quic_lock(context);
    htls_quic_state_t result=h_htls_quic_get_state(context);
    h_quic_unlock(lock_token,context);
    return result;
}
bool htls_quic_is_connected(const htls_quic_context_t *context)
{
    int lock_token=h_quic_lock(context);
    bool result=h_htls_quic_is_connected(context);
    h_quic_unlock(lock_token,context);
    return result;
}
hhsm_error_t htls_quic_get_hsm_error(const htls_quic_context_t *context)
{
    int lock_token=h_quic_lock(context);
    hhsm_error_t result=((context!=NULL) && (context->htls_quic_tls!=NULL))
                        ?context->htls_quic_tls->hsm_error
                        :HHSM_ERR_INVALID_ARGUMENT;
    h_quic_unlock(lock_token,context);
    return result;
}
void htls_quic_set_nonblocking(htls_quic_context_t *context,bool nonblocking)
{
    int lock_token=h_quic_lock(context);
    h_htls_quic_set_nonblocking(context,nonblocking);
    h_quic_unlock(lock_token,context);
}
bool htls_quic_is_nonblocking(const htls_quic_context_t *context)
{
    int lock_token=h_quic_lock(context);
    bool result=h_htls_quic_is_nonblocking(context);
    h_quic_unlock(lock_token,context);
    return result;
}
void htls_quic_set_idle_timeout(htls_quic_context_t *context,uint32_t idle_timeout_ms)
{
    int lock_token=h_quic_lock(context);
    h_htls_quic_set_idle_timeout(context,idle_timeout_ms);
    h_quic_unlock(lock_token,context);
}
uint64_t htls_quic_get_idle_deadline(const htls_quic_context_t *context)
{
    int lock_token=h_quic_lock(context);
    uint64_t result=h_htls_quic_get_idle_deadline(context);
    h_quic_unlock(lock_token,context);
    return result;
}
bool htls_quic_get_source_connection_id(const htls_quic_context_t *context,const uint8_t **cid,size_t *length)
{
    int lock_token=h_quic_lock(context);
    bool result=h_htls_quic_get_source_connection_id(context,cid,length);
    h_quic_unlock(lock_token,context);
    return result;
}
bool htls_quic_get_destination_connection_id(const htls_quic_context_t *context,const uint8_t **cid,size_t *length)
{
    int lock_token=h_quic_lock(context);
    bool result=h_htls_quic_get_destination_connection_id(context,cid,length);
    h_quic_unlock(lock_token,context);
    return result;
}
bool htls_quic_get_peer_transport_parameters(const htls_quic_context_t *context,const uint8_t **parameters,size_t *length)
{
    int lock_token=h_quic_lock(context);
    bool result=h_htls_quic_get_peer_transport_parameters(context,parameters,length);
    h_quic_unlock(lock_token,context);
    return result;
}
const char *htls_quic_get_alpn(const htls_quic_context_t *context)
{
    int lock_token=h_quic_lock(context);
    const char *result=h_htls_quic_get_alpn(context);
    h_quic_unlock(lock_token,context);
    return result;
}
bool htls_quic_is_early_data_accepted(const htls_quic_context_t *context)
{
    int lock_token=h_quic_lock(context);
    bool result=h_htls_quic_is_early_data_accepted(context);
    h_quic_unlock(lock_token,context);
    return result;
}
htls_result_t htls_quic_write_early_data(htls_quic_context_t *context,const uint8_t *buffer,size_t length,size_t *written_length)
{
    int lock_token=h_quic_lock(context);
    htls_result_t result=h_htls_quic_write_early_data(context,buffer,length,written_length);
    h_quic_unlock(lock_token,context);
    return result;
}
htls_result_t htls_quic_key_update(htls_quic_context_t *context,bool request_update)
{
    int lock_token=h_quic_lock(context);
    htls_result_t result=h_htls_quic_key_update(context,request_update);
    h_quic_unlock(lock_token,context);
    return result;
}
void htls_quic_context_deinit(htls_quic_context_t *context)
{
    if(context==NULL)
    {
        return;
    }
    htls_lock_callback_t lock_callback=context->htls_quic_config.tls.lock_callback;
    htls_unlock_callback_t unlock_callback=context->htls_quic_config.tls.unlock_callback;
    void *lock_usr=context->htls_quic_config.tls.lock_usr;
    int lock_token=htls_lock_acquire(lock_callback,unlock_callback,lock_usr);
#if HTLS_ENABLE_OPS_HOOKS
    htls_ops_destroy_capture_t ops_capture;
    htls_ops_capture_destroy(context->htls_quic_tls,&ops_capture);
#endif
    h_htls_quic_context_deinit(context);
    htls_lock_release(lock_token,unlock_callback,lock_usr);
#if HTLS_ENABLE_OPS_HOOKS
    htls_ops_dispatch_destroy(&ops_capture);
#endif
}

void htls_quic_context_free(htls_quic_context_t *context)
{
    if(context==NULL)
    {
        return;
    }
    htls_lock_callback_t lock_callback=context->htls_quic_config.tls.lock_callback;
    htls_unlock_callback_t unlock_callback=context->htls_quic_config.tls.unlock_callback;
    void *lock_usr=context->htls_quic_config.tls.lock_usr;
    int lock_token=htls_lock_acquire(lock_callback,unlock_callback,lock_usr);
    bool heap_allocated=context->flags.heap_allocated;
#if HTLS_ENABLE_OPS_HOOKS
    htls_ops_destroy_capture_t ops_capture;
    htls_ops_capture_destroy(context->htls_quic_tls,&ops_capture);
    h_htls_quic_context_deinit(context);
    if(heap_allocated)
    {
        hfree(context);
    }
    htls_lock_release(lock_token,unlock_callback,lock_usr);
    htls_ops_dispatch_destroy(&ops_capture);
#else
    h_htls_quic_context_deinit(context);
    if(heap_allocated)
    {
        hfree(context);
    }
    htls_lock_release(lock_token,unlock_callback,lock_usr);
#endif
}

#if HTLS_ENABLE_INTERNAL_TEST_API
bool htls_internal_test_quic_handle_new_session_ticket(htls_quic_context_t *context,const uint8_t *data,size_t length)
{
    return htls_quic_handle_new_session_ticket(context,data,length);
}

bool htls_internal_test_quic_prepare_nst_state(htls_quic_context_t *context,uint16_t cipher_suite,uint8_t prf_hash,
        const char *alpn,const uint8_t *secret,size_t secret_length)
{
    if((context==NULL) || (context->htls_quic_tls==NULL) || (secret==NULL)
            || (secret_length==0) || (secret_length>sizeof(context->htls_quic_tls->tls13_resumption_secret)))
    {
        return false;
    }
    context->htls_quic_tls->cipher_suite=cipher_suite;
    context->htls_quic_tls->prf_hash=prf_hash;
    if(alpn!=NULL)
    {
        size_t alpn_length=strlen(alpn);
        if(alpn_length>=sizeof(context->htls_quic_tls->alpn_protocol))
        {
            return false;
        }
        memcpy(context->htls_quic_tls->alpn_protocol,alpn,alpn_length+1);
    }
    memcpy(context->htls_quic_tls->tls13_resumption_secret,secret,secret_length);
    context->htls_quic_tls->tls13_resumption_secret_length=secret_length;
    return true;
}
#endif
