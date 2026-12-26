/***************************************************************
 * Name:      virtio_sound.h
 * Purpose:   声明virtio-sound设备接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_VIRTIO_DEVICE_SOUND_H__
#define __HS_COMMON_VIRTIO_DEVICE_SOUND_H__
#include "../../virtio.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#ifndef HS_COMMON_VIRTIO_SND_MAX_JACKS
#define HS_COMMON_VIRTIO_SND_MAX_JACKS 8u
#endif
#ifndef HS_COMMON_VIRTIO_SND_MAX_STREAMS
#define HS_COMMON_VIRTIO_SND_MAX_STREAMS 8u
#endif
#ifndef HS_COMMON_VIRTIO_SND_MAX_CHMAPS
#define HS_COMMON_VIRTIO_SND_MAX_CHMAPS 8u
#endif
#ifndef HS_COMMON_VIRTIO_SND_MAX_CONTROLS
#define HS_COMMON_VIRTIO_SND_MAX_CONTROLS 32u
#endif
#ifndef HS_COMMON_VIRTIO_SND_MAX_PENDING_IO
#define HS_COMMON_VIRTIO_SND_MAX_PENDING_IO 64u
#endif
#ifndef HS_COMMON_VIRTIO_SND_MAX_PENDING_EVENTS
#define HS_COMMON_VIRTIO_SND_MAX_PENDING_EVENTS 32u
#endif
#ifndef HS_COMMON_VIRTIO_SND_CHUNK_SIZE
#define HS_COMMON_VIRTIO_SND_CHUNK_SIZE 4096u
#endif
#ifndef HS_COMMON_VIRTIO_SND_MAX_BUFFER_BYTES
#define HS_COMMON_VIRTIO_SND_MAX_BUFFER_BYTES 262144u
#endif
#ifndef HS_COMMON_VIRTIO_SND_MAX_QUEUE_SIZE
#define HS_COMMON_VIRTIO_SND_MAX_QUEUE_SIZE 1024u
#endif

#define HS_COMMON_VIRTIO_SND_OK 0
#define HS_COMMON_VIRTIO_SND_PENDING 0x7fffffff

#define HS_COMMON_VIRTIO_SND_ROLE_CONTROL 1u
#define HS_COMMON_VIRTIO_SND_ROLE_EVENT 2u
#define HS_COMMON_VIRTIO_SND_ROLE_TX 3u
#define HS_COMMON_VIRTIO_SND_ROLE_RX 4u

#define VIRTIO_SND_F_CTLS 0u

#define VIRTIO_SND_R_JACK_INFO 1u
#define VIRTIO_SND_R_JACK_REMAP 2u
#define VIRTIO_SND_R_PCM_INFO 0x0100u
#define VIRTIO_SND_R_PCM_SET_PARAMS 0x0101u
#define VIRTIO_SND_R_PCM_PREPARE 0x0102u
#define VIRTIO_SND_R_PCM_RELEASE 0x0103u
#define VIRTIO_SND_R_PCM_START 0x0104u
#define VIRTIO_SND_R_PCM_STOP 0x0105u
#define VIRTIO_SND_R_CHMAP_INFO 0x0200u
#define VIRTIO_SND_R_CTL_INFO 0x0300u
#define VIRTIO_SND_R_CTL_ENUM_ITEMS 0x0301u
#define VIRTIO_SND_R_CTL_READ 0x0302u
#define VIRTIO_SND_R_CTL_WRITE 0x0303u
#define VIRTIO_SND_R_CTL_TLV_READ 0x0304u
#define VIRTIO_SND_R_CTL_TLV_WRITE 0x0305u
#define VIRTIO_SND_R_CTL_TLV_COMMAND 0x0306u

#define VIRTIO_SND_EVT_JACK_CONNECTED 0x1000u
#define VIRTIO_SND_EVT_JACK_DISCONNECTED 0x1001u
#define VIRTIO_SND_EVT_PCM_PERIOD_ELAPSED 0x1100u
#define VIRTIO_SND_EVT_PCM_XRUN 0x1101u
#define VIRTIO_SND_EVT_CTL_NOTIFY 0x1200u

#define VIRTIO_SND_S_OK 0x8000u
#define VIRTIO_SND_S_BAD_MSG 0x8001u
#define VIRTIO_SND_S_NOT_SUPP 0x8002u
#define VIRTIO_SND_S_IO_ERR 0x8003u

#define VIRTIO_SND_D_OUTPUT 0u
#define VIRTIO_SND_D_INPUT 1u

#define VIRTIO_SND_JACK_F_REMAP 0u
#define VIRTIO_SND_PCM_F_SHMEM_HOST 0u
#define VIRTIO_SND_PCM_F_SHMEM_GUEST 1u
#define VIRTIO_SND_PCM_F_MSG_POLLING 2u
#define VIRTIO_SND_PCM_F_EVT_SHMEM_PERIODS 3u
#define VIRTIO_SND_PCM_F_EVT_XRUNS 4u

#define VIRTIO_SND_PCM_FMT_IMA_ADPCM 0u
#define VIRTIO_SND_PCM_FMT_MU_LAW 1u
#define VIRTIO_SND_PCM_FMT_A_LAW 2u
#define VIRTIO_SND_PCM_FMT_S8 3u
#define VIRTIO_SND_PCM_FMT_U8 4u
#define VIRTIO_SND_PCM_FMT_S16 5u
#define VIRTIO_SND_PCM_FMT_U16 6u
#define VIRTIO_SND_PCM_FMT_S18_3 7u
#define VIRTIO_SND_PCM_FMT_U18_3 8u
#define VIRTIO_SND_PCM_FMT_S20_3 9u
#define VIRTIO_SND_PCM_FMT_U20_3 10u
#define VIRTIO_SND_PCM_FMT_S24_3 11u
#define VIRTIO_SND_PCM_FMT_U24_3 12u
#define VIRTIO_SND_PCM_FMT_S20 13u
#define VIRTIO_SND_PCM_FMT_U20 14u
#define VIRTIO_SND_PCM_FMT_S24 15u
#define VIRTIO_SND_PCM_FMT_U24 16u
#define VIRTIO_SND_PCM_FMT_S32 17u
#define VIRTIO_SND_PCM_FMT_U32 18u
#define VIRTIO_SND_PCM_FMT_FLOAT 19u
#define VIRTIO_SND_PCM_FMT_FLOAT64 20u
#define VIRTIO_SND_PCM_FMT_DSD_U8 21u
#define VIRTIO_SND_PCM_FMT_DSD_U16 22u
#define VIRTIO_SND_PCM_FMT_DSD_U32 23u
#define VIRTIO_SND_PCM_FMT_IEC958_SUBFRAME 24u

#define VIRTIO_SND_PCM_RATE_5512 0u
#define VIRTIO_SND_PCM_RATE_8000 1u
#define VIRTIO_SND_PCM_RATE_11025 2u
#define VIRTIO_SND_PCM_RATE_16000 3u
#define VIRTIO_SND_PCM_RATE_22050 4u
#define VIRTIO_SND_PCM_RATE_32000 5u
#define VIRTIO_SND_PCM_RATE_44100 6u
#define VIRTIO_SND_PCM_RATE_48000 7u
#define VIRTIO_SND_PCM_RATE_64000 8u
#define VIRTIO_SND_PCM_RATE_88200 9u
#define VIRTIO_SND_PCM_RATE_96000 10u
#define VIRTIO_SND_PCM_RATE_176400 11u
#define VIRTIO_SND_PCM_RATE_192000 12u
#define VIRTIO_SND_PCM_RATE_384000 13u
#define VIRTIO_SND_PCM_RATE_12000 14u
#define VIRTIO_SND_PCM_RATE_24000 15u

#define VIRTIO_SND_CHMAP_MAX_SIZE 18u
#define VIRTIO_SND_CHMAP_NONE 0u
#define VIRTIO_SND_CHMAP_NA 1u
#define VIRTIO_SND_CHMAP_MONO 2u
#define VIRTIO_SND_CHMAP_FL 3u
#define VIRTIO_SND_CHMAP_FR 4u
#define VIRTIO_SND_CHMAP_RL 5u
#define VIRTIO_SND_CHMAP_RR 6u
#define VIRTIO_SND_CHMAP_FC 7u
#define VIRTIO_SND_CHMAP_LFE 8u
#define VIRTIO_SND_CHMAP_SL 9u
#define VIRTIO_SND_CHMAP_SR 10u
#define VIRTIO_SND_CHMAP_RC 11u
#define VIRTIO_SND_CHMAP_FLC 12u
#define VIRTIO_SND_CHMAP_FRC 13u
#define VIRTIO_SND_CHMAP_RLC 14u
#define VIRTIO_SND_CHMAP_RRC 15u
#define VIRTIO_SND_CHMAP_FLW 16u
#define VIRTIO_SND_CHMAP_FRW 17u
#define VIRTIO_SND_CHMAP_FLH 18u
#define VIRTIO_SND_CHMAP_FCH 19u
#define VIRTIO_SND_CHMAP_FRH 20u
#define VIRTIO_SND_CHMAP_TC 21u
#define VIRTIO_SND_CHMAP_TFL 22u
#define VIRTIO_SND_CHMAP_TFR 23u
#define VIRTIO_SND_CHMAP_TFC 24u
#define VIRTIO_SND_CHMAP_TRL 25u
#define VIRTIO_SND_CHMAP_TRR 26u
#define VIRTIO_SND_CHMAP_TRC 27u
#define VIRTIO_SND_CHMAP_TFLC 28u
#define VIRTIO_SND_CHMAP_TFRC 29u
#define VIRTIO_SND_CHMAP_TSL 30u
#define VIRTIO_SND_CHMAP_TSR 31u
#define VIRTIO_SND_CHMAP_LLFE 32u
#define VIRTIO_SND_CHMAP_RLFE 33u
#define VIRTIO_SND_CHMAP_BC 34u
#define VIRTIO_SND_CHMAP_BLC 35u
#define VIRTIO_SND_CHMAP_BRC 36u

#define VIRTIO_SND_CTL_ROLE_UNDEFINED 0u
#define VIRTIO_SND_CTL_TYPE_BOOLEAN 0u
#define VIRTIO_SND_CTL_TYPE_INTEGER 1u
#define VIRTIO_SND_CTL_TYPE_INTEGER64 2u
#define VIRTIO_SND_CTL_TYPE_ENUMERATED 3u
#define VIRTIO_SND_CTL_TYPE_BYTES 4u
#define VIRTIO_SND_CTL_TYPE_IEC958 5u
#define VIRTIO_SND_CTL_ACCESS_READ 0u
#define VIRTIO_SND_CTL_ACCESS_WRITE 1u
#define VIRTIO_SND_CTL_ACCESS_VOLATILE 2u
#define VIRTIO_SND_CTL_ACCESS_INACTIVE 3u
#define VIRTIO_SND_CTL_ACCESS_TLV_READ 4u
#define VIRTIO_SND_CTL_ACCESS_TLV_WRITE 5u
#define VIRTIO_SND_CTL_ACCESS_TLV_COMMAND 6u
#define VIRTIO_SND_CTL_EVT_MASK_VALUE 0x1u
#define VIRTIO_SND_CTL_EVT_MASK_INFO 0x2u
#define VIRTIO_SND_CTL_EVT_MASK_TLV 0x4u

struct virtio_snd_hdr { uint32_t code; };
struct virtio_snd_event { struct virtio_snd_hdr hdr; uint32_t data; };
struct virtio_snd_info { uint32_t hda_fn_nid; };
struct virtio_snd_query_info
{
    struct virtio_snd_hdr hdr;
    uint32_t start_id;
    uint32_t count;
    uint32_t size;
};
struct virtio_snd_jack_hdr { struct virtio_snd_hdr hdr; uint32_t jack_id; };
struct virtio_snd_jack_remap
{
    struct virtio_snd_hdr hdr;
    uint32_t jack_id, association, sequence;
};
struct virtio_snd_pcm_hdr { struct virtio_snd_hdr hdr; uint32_t stream_id; };
struct virtio_snd_pcm_set_params
{
    struct virtio_snd_pcm_hdr hdr;
    uint32_t buffer_bytes, period_bytes, features;
    uint8_t channels, format, rate, padding;
};
struct virtio_snd_pcm_xfer { uint32_t stream_id; };
struct virtio_snd_pcm_status { uint32_t status, latency_bytes; };
struct virtio_snd_ctl_hdr { struct virtio_snd_hdr hdr; uint32_t control_id; };
struct virtio_snd_ctl_iec958
{
    uint8_t status[24];
    uint8_t subcode[147];
    uint8_t pad;
    uint8_t dig_subframe[4];
};
struct virtio_snd_ctl_value
{
    union
    {
        uint32_t integer[128];
        uint64_t integer64[64];
        uint32_t enumerated[128];
        uint8_t bytes[512];
        struct virtio_snd_ctl_iec958 iec958;
    } value;
};
struct virtio_snd_ctl_tlv
{
    uint32_t type;
    uint32_t length;
};
struct virtio_snd_ctl_event
{
    struct virtio_snd_hdr hdr;
    uint16_t control_id;
    uint16_t mask;
};

typedef struct hs_common_virtio_sound_jack_cfg
{
    uint32_t hda_fn_nid, features, hda_reg_defconf, hda_reg_caps;
    uint8_t connected;
    uint8_t reserved[3];
} hs_common_virtio_sound_jack_cfg_t;

typedef struct hs_common_virtio_sound_stream_cfg
{
    uint32_t hda_fn_nid;
    uint32_t features;
    uint64_t formats;
    uint64_t rates;
    uint8_t direction, channels_min, channels_max;
    uint32_t max_buffer_bytes;
} hs_common_virtio_sound_stream_cfg_t;

typedef struct hs_common_virtio_sound_chmap_cfg
{
    uint32_t hda_fn_nid;
    uint8_t direction, channels;
    uint8_t positions[VIRTIO_SND_CHMAP_MAX_SIZE];
} hs_common_virtio_sound_chmap_cfg_t;

typedef struct hs_common_virtio_sound_ctl_cfg
{
    uint32_t hda_fn_nid, role, type, access, count, index;
    uint8_t name[44];
    union
    {
        struct { uint32_t min, max, step; } integer;
        struct { uint64_t min, max, step; } integer64;
        struct { uint32_t items; } enumerated;
    } value;
} hs_common_virtio_sound_ctl_cfg_t;

typedef struct hs_common_virtio_sound_event_rec
{
    uint32_t type, arg0, arg1;
} hs_common_virtio_sound_event_rec_t;

typedef struct hs_common_virtio_sound_pcm_params
{
    uint32_t buffer_bytes, period_bytes, features;
    uint8_t channels, format, rate;
} hs_common_virtio_sound_pcm_params_t;

typedef struct hs_common_virtio_sound_t hs_common_virtio_sound_t;
typedef struct hs_common_virtio_sound_backend
{
    void *usr;
    uint32_t queue_size;
    uint32_t flags;
    hs_common_virtio_sound_jack_cfg_t jacks[HS_COMMON_VIRTIO_SND_MAX_JACKS];
    uint32_t jack_count;
    hs_common_virtio_sound_stream_cfg_t streams[HS_COMMON_VIRTIO_SND_MAX_STREAMS];
    uint32_t stream_count;
    hs_common_virtio_sound_chmap_cfg_t chmaps[HS_COMMON_VIRTIO_SND_MAX_CHMAPS];
    uint32_t chmap_count;
    hs_common_virtio_sound_ctl_cfg_t controls[HS_COMMON_VIRTIO_SND_MAX_CONTROLS];
    uint32_t control_count;

    int (*pcm_set_params)(hs_common_virtio_sound_t *dev, uint64_t token, void *ctx, uint32_t stream_id,
                          const hs_common_virtio_sound_pcm_params_t *p);
    int (*pcm_prepare)(hs_common_virtio_sound_t *dev, uint64_t token, void *ctx, uint32_t stream_id);
    int (*pcm_release)(hs_common_virtio_sound_t *dev, uint64_t token, void *ctx, uint32_t stream_id);
    int (*pcm_start)(hs_common_virtio_sound_t *dev, uint64_t token, void *ctx, uint32_t stream_id);
    int (*pcm_stop)(hs_common_virtio_sound_t *dev, uint64_t token, void *ctx, uint32_t stream_id);
    int (*jack_remap)(hs_common_virtio_sound_t *dev, uint64_t token, void *ctx, uint32_t jack_id,
                      uint32_t association, uint32_t sequence);
    int (*pcm_write)(hs_common_virtio_sound_t *dev, uint64_t token, void *ctx, uint32_t stream_id,
                     const uint8_t *data, uint32_t len,
                     uint32_t *written, uint32_t *latency_bytes);
    int (*pcm_read)(hs_common_virtio_sound_t *dev, uint64_t token, void *ctx, uint32_t stream_id,
                    uint8_t *buf, uint32_t max_len,
                    uint32_t *read_len, uint32_t *latency_bytes);
    int (*ctl_read)(hs_common_virtio_sound_t *dev, uint64_t token, void *ctx, uint32_t control_id,
                    uint8_t value[512]);
    int (*ctl_write)(hs_common_virtio_sound_t *dev, uint64_t token, void *ctx, uint32_t control_id,
                     const uint8_t value[512]);
    int (*ctl_enum_item)(hs_common_virtio_sound_t *dev, uint64_t token, void *ctx, uint32_t control_id,
                         uint32_t item_index, uint8_t item[64]);
    int (*tlv_info)(hs_common_virtio_sound_t *dev, uint64_t token, void *ctx, uint32_t control_id,
                    uint32_t *type, uint32_t *length);
    int (*tlv_read)(hs_common_virtio_sound_t *dev, uint64_t token, void *ctx, uint32_t control_id,
                    uint32_t offset, uint8_t *buf, uint32_t len, uint32_t *copied);
    int (*tlv_write)(hs_common_virtio_sound_t *dev, uint64_t token, void *ctx, uint32_t control_id,
                     uint32_t type, const uint8_t *value, uint32_t length);
    int (*tlv_command)(hs_common_virtio_sound_t *dev, uint64_t token, void *ctx, uint32_t control_id,
                       uint32_t type, const uint8_t *value, uint32_t length);
    int (*poll_completions)(hs_common_virtio_sound_t *dev,
            void (*cb)(hs_common_virtio_sound_t *dev, uint64_t token, void *req_ctx, int status),
            hs_common_virtio_sound_t *poll_ctx, uint32_t max);
    int (*poll_events)(hs_common_virtio_sound_t *dev,
            void (*cb)(hs_common_virtio_sound_t *dev, const hs_common_virtio_sound_event_rec_t *ev),
            hs_common_virtio_sound_t *poll_ctx, uint32_t max);
    void (*cancel)(hs_common_virtio_sound_t *dev, uint64_t token, void *ctx);
    void (*reset)(hs_common_virtio_sound_t *dev);
} hs_common_virtio_sound_backend_t;


typedef struct hs_common_virtio_sound_jack_state
{
    hs_common_virtio_sound_jack_cfg_t cfg;
    uint32_t initial_connected;
    uint32_t connected;
    uint32_t association, sequence;
} hs_common_virtio_sound_jack_state_t;

typedef struct hs_common_virtio_sound_stream_state
{
    hs_common_virtio_sound_stream_cfg_t cfg;
    uint32_t state;
    uint32_t releasing : 1;
    uint32_t reserved_bits : 31;
    hs_common_virtio_sound_pcm_params_t params;
    uint32_t latency_bytes;
} hs_common_virtio_sound_stream_state_t;

typedef struct hs_common_virtio_sound_io_slot
{
    hs_common_virtio_sound_t *dev;
    hs_common_virtio_chain_t chain;
    uint64_t token;
    uint32_t stream_id;
    uint32_t active : 1;
    uint32_t direction : 1;
    uint32_t reserved_bits : 30;
    uint32_t frame_len; /* tx readable payload bytes */
    uint32_t consumed;
    uint32_t capacity; /* rx writable payload bytes */
    uint32_t recorded;
    uint32_t seq;
} hs_common_virtio_sound_io_slot_t;

typedef struct hs_common_virtio_sound_ctrl_slot
{
    hs_common_virtio_sound_t *dev;
    hs_common_virtio_chain_t chain;
    uint64_t token;
    uint32_t active : 1;
    uint32_t pending : 1;
    uint32_t completion_ready : 1;
    uint32_t release_owned : 1;
    uint32_t reserved_bits : 28;
    int completion_status;
    uint32_t opcode;
    uint32_t stream_id;
    uint32_t jack_id;
    uint32_t association, sequence;
    uint32_t control_id;
    uint32_t phase;
    uint32_t tlv_type;
    uint32_t tlv_total_len;
    uint32_t tlv_write_len;
    uint32_t tlv_offset;
    uint32_t tlv_copied;
    uint32_t enum_index;
    uint32_t enum_total;
    hs_common_virtio_sound_pcm_params_t params;
    uint8_t ctl_value[512];
    uint8_t ctl_item[64];
} hs_common_virtio_sound_ctrl_slot_t;

struct hs_common_virtio_sound_t
{
    hs_common_virtio_device_t base;
    hs_common_virtio_mmio_t mmio;
    hs_common_virtio_device_ops_t ops;
    const hs_common_virtio_sound_backend_t *backend;
    uint32_t queue_size;
    hs_common_virtio_sound_jack_state_t jacks[HS_COMMON_VIRTIO_SND_MAX_JACKS];
    hs_common_virtio_sound_stream_state_t streams[HS_COMMON_VIRTIO_SND_MAX_STREAMS];
    hs_common_virtio_sound_chmap_cfg_t chmaps[HS_COMMON_VIRTIO_SND_MAX_CHMAPS];
    hs_common_virtio_sound_ctl_cfg_t controls[HS_COMMON_VIRTIO_SND_MAX_CONTROLS];
    uint32_t jack_count, stream_count, chmap_count, control_count;
    hs_common_virtio_sound_io_slot_t tx_slots[HS_COMMON_VIRTIO_SND_MAX_PENDING_IO];
    hs_common_virtio_sound_io_slot_t rx_slots[HS_COMMON_VIRTIO_SND_MAX_PENDING_IO];
    uint32_t tx_seq, rx_seq;
    hs_common_virtio_sound_ctrl_slot_t ctrl;
    uint8_t chunk[HS_COMMON_VIRTIO_SND_CHUNK_SIZE];
    uint8_t tlv_buf[65536];
    hs_common_virtio_sound_event_rec_t events[HS_COMMON_VIRTIO_SND_MAX_PENDING_EVENTS];
    uint32_t events_head, events_count;
    uint32_t pending_jack_valid_mask;
    uint32_t pending_jack_connected_mask;
    uint64_t next_token;
};

typedef struct hs_common_virtio_sound_runtime
{
    hs_common_virtio_guest_mem_t mem;
    hs_common_virtio_lock_t lock;
    hs_common_virtio_irq_callback_t irq;
    void *irq_usr;
    uint32_t transport_version;
} hs_common_virtio_sound_runtime_t;

size_t hs_common_virtio_sound_get_size(void);
hs_common_virtio_error_t hs_common_virtio_sound_init(hs_common_virtio_sound_t *dev,
        const hs_common_virtio_sound_backend_t *backend,
        const hs_common_virtio_sound_runtime_t *runtime);
void hs_common_virtio_sound_deinit(hs_common_virtio_sound_t *dev);
hs_common_virtio_error_t hs_common_virtio_sound_loop(hs_common_virtio_sound_t *dev);

int hs_common_virtio_sound_event_push(hs_common_virtio_sound_t *dev,
        const hs_common_virtio_sound_event_rec_t *ev);
int hs_common_virtio_sound_event_push_locked(hs_common_virtio_sound_t *dev,
        const hs_common_virtio_sound_event_rec_t *ev);
int hs_common_virtio_sound_jack_set_connected(hs_common_virtio_sound_t *dev,
        uint32_t jack_id, bool connected);
int hs_common_virtio_sound_jack_set_connected_locked(hs_common_virtio_sound_t *dev,
        uint32_t jack_id, bool connected);
hs_common_virtio_error_t hs_common_virtio_sound_guest_read_locked(
        hs_common_virtio_sound_t *dev, uint64_t token, void *ctx,
        uint64_t addr, uint8_t *buf, size_t len);
hs_common_virtio_error_t hs_common_virtio_sound_guest_write_locked(
        hs_common_virtio_sound_t *dev, uint64_t token, void *ctx,
        uint64_t addr, const uint8_t *buf, size_t len);

#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_VIRTIO_DEVICE_SOUND_H__
