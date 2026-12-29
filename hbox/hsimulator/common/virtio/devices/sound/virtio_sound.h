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

/** \brief 返回音频设备结构体大小（字节）
 *
 * \return 返回设备状态结构体大小（字节）
 */
size_t hs_common_virtio_sound_get_size(void);
/** \brief 初始化音频设备并绑定后端与运行时配置
 *
 * \param dev 待初始化的音频设备对象指针，不可为 NULL
 * \param backend 后端配置结构体指针，不可为 NULL，设备保存其地址
 * \param runtime 运行时配置结构体指针，不可为 NULL（含 mem/lock/irq/transport_version）
 *
 * \return 成功返回 HS_COMMON_VIRTIO_OK；参数无效或版本/后端配置错误返回对应负错误码
 */
hs_common_virtio_error_t hs_common_virtio_sound_init(hs_common_virtio_sound_t *dev,
        const hs_common_virtio_sound_backend_t *backend,
        const hs_common_virtio_sound_runtime_t *runtime);
/** \brief 反初始化音频设备
 *
 * \param dev 指向待操作结构体的指针；为 NULL 时忽略本次操作
 */
void hs_common_virtio_sound_deinit(hs_common_virtio_sound_t *dev);
/** \brief 轮询并推进音频设备队列、完成与事件处理
 *
 * \param dev 指向待操作结构体的指针；为 NULL 时忽略本次操作
 *
 * \return 成功返回 HS_COMMON_VIRTIO_OK；队列/设备错误返回对应负错误码
 */
hs_common_virtio_error_t hs_common_virtio_sound_loop(hs_common_virtio_sound_t *dev);

/** \brief 向音频事件环注入事件（自锁公共包装）
 *
 * \param dev 音频设备对象指针；不可为 NULL（为空时返回负 EINVAL）
 * \param ev 待注入事件记录指针，不可为 NULL
 *
 * \return 成功返回 0；参数/事件非法返回负 EINVAL；事件环已满返回负 ENOSPC
 */
int hs_common_virtio_sound_event_push(hs_common_virtio_sound_t *dev,
        const hs_common_virtio_sound_event_rec_t *ev);
/** \brief 向音频事件环注入事件（调用者需持有设备锁）
 *
 * \param dev 音频设备对象指针，调用者需持锁；不可为 NULL（为空时返回负 EINVAL）
 * \param ev 待注入事件记录指针，不可为 NULL
 *
 * \return 成功返回 0；参数/事件非法返回负 EINVAL；事件环已满返回负 ENOSPC
 */
int hs_common_virtio_sound_event_push_locked(hs_common_virtio_sound_t *dev,
        const hs_common_virtio_sound_event_rec_t *ev);
/** \brief 设置插孔连接状态并注入对应事件（自锁公共包装）
 *
 * \param dev 音频设备对象指针；不可为 NULL（为空时返回负 EINVAL）
 * \param jack_id 插孔编号（须小于 jack_count）
 * \param connected 是否连接（true 连接，false 断开）
 *
 * \return 成功返回 0；参数非法返回负 EINVAL；事件环已满返回负 ENOSPC
 */
int hs_common_virtio_sound_jack_set_connected(hs_common_virtio_sound_t *dev,
        uint32_t jack_id, bool connected);
/** \brief 设置插孔连接状态并注入对应事件（调用者需持有设备锁）
 *
 * \param dev 音频设备对象指针，调用者需持锁；不可为 NULL（为空时返回负 EINVAL）
 * \param jack_id 插孔编号（须小于 jack_count）
 * \param connected 是否连接（true 连接，false 断开）
 *
 * \return 成功返回 0；参数非法返回负 EINVAL；事件环已满返回负 ENOSPC
 */
int hs_common_virtio_sound_jack_set_connected_locked(hs_common_virtio_sound_t *dev,
        uint32_t jack_id, bool connected);
/** \brief 从 guest 内存读取 PCM/控制数据（调用者需持锁，按 token/ctx 校验活动槽）
 *
 * \param dev 音频设备对象指针，不可为 NULL，调用者需持锁
 * \param token 异步请求令牌，按值传递，用于校验活动槽
 * \param ctx 设备槽上下文指针，需与 token 匹配，不可为 NULL
 * \param addr guest 内存地址（字节）
 * \param buf 输出数据缓冲区指针，不可为 NULL
 * \param len 读取长度（字节）
 *
 * \return 成功返回 HS_COMMON_VIRTIO_OK；参数无效返回 ERR_INVALID_ARG；token/ctx 失效返回 ERR_STATE；guest 访问失败返回对应错误
 */
hs_common_virtio_error_t hs_common_virtio_sound_guest_read_locked(
        hs_common_virtio_sound_t *dev, uint64_t token, void *ctx,
        uint64_t addr, uint8_t *buf, size_t len);
/** \brief 向 guest 内存写入 PCM/控制数据（调用者需持锁，按 token/ctx 校验活动槽）
 *
 * \param dev 音频设备对象指针，不可为 NULL，调用者需持锁
 * \param token 异步请求令牌，按值传递，用于校验活动槽
 * \param ctx 设备槽上下文指针，需与 token 匹配，不可为 NULL
 * \param addr guest 内存地址（字节）
 * \param buf 输入数据缓冲区指针，不可为 NULL
 * \param len 写入长度（字节）
 *
 * \return 成功返回 HS_COMMON_VIRTIO_OK；参数无效返回 ERR_INVALID_ARG；token/ctx 失效返回 ERR_STATE；guest 访问失败返回对应错误
 */
hs_common_virtio_error_t hs_common_virtio_sound_guest_write_locked(
        hs_common_virtio_sound_t *dev, uint64_t token, void *ctx,
        uint64_t addr, const uint8_t *buf, size_t len);

/* 公开运行时/后端/协议结构辅助函数 */
/** \brief 初始化 音频（sound） 运行时配置结构体（清零并默认 transport_version=V3）
 *
 * \param runtime 运行时配置结构体指针；为 NULL 时忽略本次操作
 */
void hs_common_virtio_sound_runtime_init(hs_common_virtio_sound_runtime_t *runtime);
/** \brief 设置 音频（sound） 运行时 I/O 配置（guest 内存、锁、IRQ 与 IRQ 用户数据同组设置）
 *
 * \param runtime 指向待设置运行时配置的指针；为 NULL 时忽略本次操作
 * \param mem 输入 guest 内存访问接口指针；可为 NULL（为空时清零 mem 配置）
 * \param lock 输入设备锁接口指针；可为 NULL（为空时清零 lock 配置）
 * \param irq 输入 IRQ 回调函数指针；可为 NULL（表示不使用中断）
 * \param irq_usr 输入 IRQ 用户上下文指针；可为 NULL
 */
void hs_common_virtio_sound_runtime_set_io(hs_common_virtio_sound_runtime_t *runtime,
        const hs_common_virtio_guest_mem_t *mem,
        const hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t irq, void *irq_usr);
/** \brief 获取 音频（sound） 运行时 I/O 配置
 *
 * \param runtime 运行时配置只读指针；可为 NULL（为空时输出默认值）
 * \param mem 输出 guest 内存接口；可为 NULL（为空时忽略）
 * \param lock 输出设备锁接口；可为 NULL（为空时忽略）
 * \param irq 输出 IRQ 回调函数指针；可为 NULL（为空时忽略）
 * \param irq_usr 输出 IRQ 用户上下文指针；可为 NULL（为空时忽略）
 */
void hs_common_virtio_sound_runtime_get_io(const hs_common_virtio_sound_runtime_t *runtime,
        hs_common_virtio_guest_mem_t *mem,
        hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t *irq, void **irq_usr);
/** \brief 设置 音频（sound） 运行时传输版本（独立于 I/O 配置）
 *
 * \param runtime 运行时配置结构体指针；为 NULL 时忽略本次操作
 * \param transport_version 输入传输版本号（如 HS_COMMON_VIRTIO_MMIO_VERSION_2/3）
 */
void hs_common_virtio_sound_runtime_set_transport_version(
        hs_common_virtio_sound_runtime_t *runtime, uint32_t transport_version);
/** \brief 获取 音频（sound） 运行时传输版本
 *
 * \param runtime 运行时配置结构体只读指针；可为 NULL（返回 0）
 *
 * \return 返回配置的 transport_version；runtime 为 NULL 时返回 0
 */
uint32_t hs_common_virtio_sound_runtime_get_transport_version(
        const hs_common_virtio_sound_runtime_t *runtime);

/** \brief 初始化 音频（sound） 后端配置结构体（清零所有字段）
 *
 * \param backend 后端配置结构体指针；为 NULL 时忽略本次操作
 */
void hs_common_virtio_sound_backend_init(hs_common_virtio_sound_backend_t *backend);
/** \brief 设置 音频（sound） 后端用户数据指针（独立字段）
 *
 * \param backend 后端配置结构体指针；为 NULL 时忽略本次操作
 * \param usr 输入后端用户数据指针；可为 NULL
 */
void hs_common_virtio_sound_backend_set_usr(hs_common_virtio_sound_backend_t *backend,
        void *usr);
void *hs_common_virtio_sound_backend_get_usr(
        const hs_common_virtio_sound_backend_t *backend);
/** \brief 清零并初始化 virtio_snd_hdr 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_sound_virtio_snd_hdr_init(struct virtio_snd_hdr *msg);
/** \brief 清零并初始化 virtio_snd_event 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_sound_virtio_snd_event_init(struct virtio_snd_event *msg);
/** \brief 清零并初始化 virtio_snd_info 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_sound_virtio_snd_info_init(struct virtio_snd_info *msg);
/** \brief 清零并初始化 virtio_snd_query_info 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_sound_virtio_snd_query_info_init(struct virtio_snd_query_info *msg);
/** \brief 清零并初始化 virtio_snd_jack_hdr 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_sound_virtio_snd_jack_hdr_init(struct virtio_snd_jack_hdr *msg);
/** \brief 清零并初始化 virtio_snd_jack_remap 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_sound_virtio_snd_jack_remap_init(struct virtio_snd_jack_remap *msg);
/** \brief 清零并初始化 virtio_snd_pcm_hdr 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_sound_virtio_snd_pcm_hdr_init(struct virtio_snd_pcm_hdr *msg);
/** \brief 清零并初始化 virtio_snd_pcm_set_params 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_sound_virtio_snd_pcm_set_params_init(struct virtio_snd_pcm_set_params *msg);
/** \brief 清零并初始化 virtio_snd_pcm_xfer 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_sound_virtio_snd_pcm_xfer_init(struct virtio_snd_pcm_xfer *msg);
/** \brief 清零并初始化 virtio_snd_pcm_status 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_sound_virtio_snd_pcm_status_init(struct virtio_snd_pcm_status *msg);
/** \brief 清零并初始化 virtio_snd_ctl_hdr 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_sound_virtio_snd_ctl_hdr_init(struct virtio_snd_ctl_hdr *msg);
/** \brief 清零并初始化 virtio_snd_ctl_iec958 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_sound_virtio_snd_ctl_iec958_init(struct virtio_snd_ctl_iec958 *msg);
/** \brief 清零并初始化 virtio_snd_ctl_value 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_sound_virtio_snd_ctl_value_init(struct virtio_snd_ctl_value *msg);
/** \brief 清零并初始化 virtio_snd_ctl_tlv 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_sound_virtio_snd_ctl_tlv_init(struct virtio_snd_ctl_tlv *msg);
/** \brief 清零并初始化 virtio_snd_ctl_event 协议结构体
 *
 * \param msg 指向待清零初始化的协议结构体指针；可为 NULL（为空时忽略本次操作）
 */
void hs_common_virtio_sound_virtio_snd_ctl_event_init(struct virtio_snd_ctl_event *msg);

/* 公开结构辅助函数 */
/** \brief 初始化 音频（sound） 插孔配置结构体（清零默认值）
 *
 * \param obj 指向待操作结构体的指针；为 NULL 时忽略本次操作
 */
void hs_common_virtio_sound_jack_cfg_init(hs_common_virtio_sound_jack_cfg_t *obj);
/** \brief 初始化 音频（sound） PCM 流配置结构体（清零默认值）
 *
 * \param obj 指向待操作结构体的指针；为 NULL 时忽略本次操作
 */
void hs_common_virtio_sound_stream_cfg_init(hs_common_virtio_sound_stream_cfg_t *obj);
/** \brief 初始化 音频（sound） 声道映射配置结构体（清零默认值）
 *
 * \param obj 指向待操作结构体的指针；为 NULL 时忽略本次操作
 */
void hs_common_virtio_sound_chmap_cfg_init(hs_common_virtio_sound_chmap_cfg_t *obj);
/** \brief 初始化 音频（sound） 控制项配置结构体（清零默认值）
 *
 * \param obj 指向待操作结构体的指针；为 NULL 时忽略本次操作
 */
void hs_common_virtio_sound_ctl_cfg_init(hs_common_virtio_sound_ctl_cfg_t *obj);
/** \brief 初始化 音频（sound） 事件记录结构体（清零默认值）
 *
 * \param obj 指向待操作结构体的指针；为 NULL 时忽略本次操作
 */
void hs_common_virtio_sound_event_rec_init(hs_common_virtio_sound_event_rec_t *obj);
/** \brief 初始化 音频（sound） PCM 参数结构体（清零默认值）
 *
 * \param obj 指向待操作结构体的指针；为 NULL 时忽略本次操作
 */
void hs_common_virtio_sound_pcm_params_init(hs_common_virtio_sound_pcm_params_t *obj);
/** \brief 设置 音频（sound） 插孔配置的标识信息字段
 *
 * \param obj 指向待操作结构体的指针；为 NULL 时忽略本次操作
 * \param hda_fn_nid 输入HDA 功能节点 ID
 * \param features 输入特性位掩码
 * \param hda_reg_defconf 输入HDA 默认配置寄存器值
 * \param hda_reg_caps 输入HDA 能力寄存器值
 */
void hs_common_virtio_sound_jack_cfg_set_identity(hs_common_virtio_sound_jack_cfg_t *obj, uint32_t hda_fn_nid, uint32_t features, uint32_t hda_reg_defconf, uint32_t hda_reg_caps);
/** \brief 获取 音频（sound） 插孔配置的标识信息字段
 *
 * \param obj 指向目标结构体的只读指针；可为 NULL（为空时输出默认值/返回零值或 false）
 * \param hda_fn_nid 输出HDA 功能节点 ID；可为 NULL（为空时忽略）
 * \param features 输出特性位掩码；可为 NULL（为空时忽略）
 * \param hda_reg_defconf 输出HDA 默认配置寄存器值；可为 NULL（为空时忽略）
 * \param hda_reg_caps 输出HDA 能力寄存器值；可为 NULL（为空时忽略）
 */
void hs_common_virtio_sound_jack_cfg_get_identity(const hs_common_virtio_sound_jack_cfg_t *obj, uint32_t * hda_fn_nid, uint32_t * features, uint32_t * hda_reg_defconf, uint32_t * hda_reg_caps);
/** \brief 设置 音频（sound） 插孔配置的连接状态字段
 *
 * \param obj 指向待操作结构体的指针；为 NULL 时忽略本次操作
 * \param connected 输入是否连接（布尔值）
 */
void hs_common_virtio_sound_jack_cfg_set_connected(hs_common_virtio_sound_jack_cfg_t *obj,
        bool connected);
/** \brief 获取 音频（sound） 插孔配置的连接状态字段
 *
 * \param obj 指向目标结构体的只读指针；可为 NULL（为空时输出默认值/返回零值或 false）
 *
 * \return 返回插孔是否连接；obj 为 NULL 时返回 false
 */
bool hs_common_virtio_sound_jack_cfg_get_connected(
        const hs_common_virtio_sound_jack_cfg_t *obj);
/** \brief 设置 音频（sound） PCM 流配置的头部字段字段
 *
 * \param obj 指向待操作结构体的指针；为 NULL 时忽略本次操作
 * \param hda_fn_nid 输入HDA 功能节点 ID
 * \param features 输入特性位掩码
 * \param formats 输入支持格式位掩码（64 位）
 * \param rates 输入支持采样率位掩码（64 位）
 */
void hs_common_virtio_sound_stream_cfg_set_header(hs_common_virtio_sound_stream_cfg_t *obj, uint32_t hda_fn_nid, uint32_t features, uint64_t formats, uint64_t rates);
/** \brief 获取 音频（sound） PCM 流配置的头部字段字段
 *
 * \param obj 指向目标结构体的只读指针；可为 NULL（为空时输出默认值/返回零值或 false）
 * \param hda_fn_nid 输出HDA 功能节点 ID；可为 NULL（为空时忽略）
 * \param features 输出特性位掩码；可为 NULL（为空时忽略）
 * \param formats 输出支持格式位掩码（64 位）；可为 NULL（为空时忽略）
 * \param rates 输出支持采样率位掩码（64 位）；可为 NULL（为空时忽略）
 */
void hs_common_virtio_sound_stream_cfg_get_header(const hs_common_virtio_sound_stream_cfg_t *obj, uint32_t * hda_fn_nid, uint32_t * features, uint64_t * formats, uint64_t * rates);
/** \brief 设置 音频（sound） PCM 流配置的格式字段字段
 *
 * \param obj 指向待操作结构体的指针；为 NULL 时忽略本次操作
 * \param direction 输入数据方向
 * \param channels_min 输入最小声道数
 * \param channels_max 输入最大声道数
 * \param max_buffer_bytes 输入最大缓冲区大小（字节）
 */
void hs_common_virtio_sound_stream_cfg_set_format(hs_common_virtio_sound_stream_cfg_t *obj, uint8_t direction, uint8_t channels_min, uint8_t channels_max, uint32_t max_buffer_bytes);
/** \brief 获取 音频（sound） PCM 流配置的格式字段字段
 *
 * \param obj 指向目标结构体的只读指针；可为 NULL（为空时输出默认值/返回零值或 false）
 * \param direction 输出数据方向；可为 NULL（为空时忽略）
 * \param channels_min 输出最小声道数；可为 NULL（为空时忽略）
 * \param channels_max 输出最大声道数；可为 NULL（为空时忽略）
 * \param max_buffer_bytes 输出最大缓冲区大小（字节）；可为 NULL（为空时忽略）
 */
void hs_common_virtio_sound_stream_cfg_get_format(const hs_common_virtio_sound_stream_cfg_t *obj, uint8_t * direction, uint8_t * channels_min, uint8_t * channels_max, uint32_t * max_buffer_bytes);
/** \brief 设置 音频（sound） 声道映射配置的头部字段字段
 *
 * \param obj 指向待操作结构体的指针；为 NULL 时忽略本次操作
 * \param hda_fn_nid 输入HDA 功能节点 ID
 * \param direction 输入数据方向
 * \param channels 输入声道数
 */
void hs_common_virtio_sound_chmap_cfg_set_header(hs_common_virtio_sound_chmap_cfg_t *obj, uint32_t hda_fn_nid, uint8_t direction, uint8_t channels);
/** \brief 获取 音频（sound） 声道映射配置的头部字段字段
 *
 * \param obj 指向目标结构体的只读指针；可为 NULL（为空时输出默认值/返回零值或 false）
 * \param hda_fn_nid 输出HDA 功能节点 ID；可为 NULL（为空时忽略）
 * \param direction 输出数据方向；可为 NULL（为空时忽略）
 * \param channels 输出声道数；可为 NULL（为空时忽略）
 */
void hs_common_virtio_sound_chmap_cfg_get_header(const hs_common_virtio_sound_chmap_cfg_t *obj, uint32_t * hda_fn_nid, uint8_t * direction, uint8_t * channels);
/** \brief 设置 音频（sound） 声道映射配置的声道路由位置字段
 *
 * \param obj 指向待操作结构体的指针；为 NULL 时忽略本次操作
 * \param positions 输入声道位置数组指针（数组）；可为 NULL（按函数约定清零或不设置）
 */
void hs_common_virtio_sound_chmap_cfg_set_positions(
        hs_common_virtio_sound_chmap_cfg_t *obj,
        const uint8_t positions[VIRTIO_SND_CHMAP_MAX_SIZE]);
/** \brief 获取 音频（sound） 声道映射配置的声道路由位置字段
 *
 * \param obj 指向目标结构体的只读指针；可为 NULL（为空时输出默认值/返回零值或 false）
 * \param positions 输出声道位置数组指针；可为 NULL（为空时忽略）
 */
void hs_common_virtio_sound_chmap_cfg_get_positions(
        const hs_common_virtio_sound_chmap_cfg_t *obj,
        uint8_t positions[VIRTIO_SND_CHMAP_MAX_SIZE]);
/** \brief 设置 音频（sound） 控制项配置的头部字段字段
 *
 * \param obj 指向待操作结构体的指针；为 NULL 时忽略本次操作
 * \param hda_fn_nid 输入HDA 功能节点 ID
 * \param role 输入角色
 * \param type 输入类型
 * \param access 输入访问权限位掩码
 * \param count 输入数量
 * \param index 输入索引
 */
void hs_common_virtio_sound_ctl_cfg_set_header(hs_common_virtio_sound_ctl_cfg_t *obj, uint32_t hda_fn_nid, uint32_t role, uint32_t type, uint32_t access, uint32_t count, uint32_t index);
/** \brief 获取 音频（sound） 控制项配置的头部字段字段
 *
 * \param obj 指向目标结构体的只读指针；可为 NULL（为空时输出默认值/返回零值或 false）
 * \param hda_fn_nid 输出HDA 功能节点 ID；可为 NULL（为空时忽略）
 * \param role 输出角色；可为 NULL（为空时忽略）
 * \param type 输出类型；可为 NULL（为空时忽略）
 * \param access 输出访问权限位掩码；可为 NULL（为空时忽略）
 * \param count 输出数量；可为 NULL（为空时忽略）
 * \param index 输出索引；可为 NULL（为空时忽略）
 */
void hs_common_virtio_sound_ctl_cfg_get_header(const hs_common_virtio_sound_ctl_cfg_t *obj, uint32_t * hda_fn_nid, uint32_t * role, uint32_t * type, uint32_t * access, uint32_t * count, uint32_t * index);
/** \brief 设置 音频（sound） 控制项配置的名称字段
 *
 * \param obj 指向待操作结构体的指针；为 NULL 时忽略本次操作
 * \param name 输入名称字符串（最长 43 字节，自动补 NUL）；可为 NULL（按函数约定清零或不设置）
 */
void hs_common_virtio_sound_ctl_cfg_set_name(hs_common_virtio_sound_ctl_cfg_t *obj,
        const char *name);
/** \brief 获取 音频（sound） 控制项配置的名称字段
 *
 * \param obj 指向目标结构体的只读指针；可为 NULL（为空时输出默认值/返回零值或 false）
 * \param name 输出名称字符串（最长 43 字节，自动补 NUL）；可为 NULL（为空时忽略）
 */
void hs_common_virtio_sound_ctl_cfg_get_name(const hs_common_virtio_sound_ctl_cfg_t *obj,
        char name[44]);
/** \brief 设置 音频（sound） 控制项配置的整数取值范围字段
 *
 * \param obj 指向待操作结构体的指针；为 NULL 时忽略本次操作
 * \param min 输入最小值
 * \param max 输入最大值
 * \param step 输入步长
 */
void hs_common_virtio_sound_ctl_cfg_set_integer(hs_common_virtio_sound_ctl_cfg_t *obj,
        uint32_t min, uint32_t max, uint32_t step);
/** \brief 获取 音频（sound） 控制项配置的整数取值范围字段
 *
 * \param obj 指向目标结构体的只读指针；可为 NULL（为空时输出默认值/返回零值或 false）
 * \param min 输出最小值；可为 NULL（为空时忽略）
 * \param max 输出最大值；可为 NULL（为空时忽略）
 * \param step 输出步长；可为 NULL（为空时忽略）
 */
void hs_common_virtio_sound_ctl_cfg_get_integer(const hs_common_virtio_sound_ctl_cfg_t *obj,
        uint32_t *min, uint32_t *max, uint32_t *step);
/** \brief 设置 音频（sound） 控制项配置的64 位整数取值范围字段
 *
 * \param obj 指向待操作结构体的指针；为 NULL 时忽略本次操作
 * \param min 输入最小值
 * \param max 输入最大值
 * \param step 输入步长
 */
void hs_common_virtio_sound_ctl_cfg_set_integer64(hs_common_virtio_sound_ctl_cfg_t *obj,
        uint64_t min, uint64_t max, uint64_t step);
/** \brief 获取 音频（sound） 控制项配置的64 位整数取值范围字段
 *
 * \param obj 指向目标结构体的只读指针；可为 NULL（为空时输出默认值/返回零值或 false）
 * \param min 输出最小值；可为 NULL（为空时忽略）
 * \param max 输出最大值；可为 NULL（为空时忽略）
 * \param step 输出步长；可为 NULL（为空时忽略）
 */
void hs_common_virtio_sound_ctl_cfg_get_integer64(const hs_common_virtio_sound_ctl_cfg_t *obj,
        uint64_t *min, uint64_t *max, uint64_t *step);
/** \brief 设置 音频（sound） 控制项配置的枚举项数字段
 *
 * \param obj 指向待操作结构体的指针；为 NULL 时忽略本次操作
 * \param items 输入枚举项数量
 */
void hs_common_virtio_sound_ctl_cfg_set_enumerated(hs_common_virtio_sound_ctl_cfg_t *obj,
        uint32_t items);
/** \brief 获取 音频（sound） 控制项配置的枚举项数字段
 *
 * \param obj 指向目标结构体的只读指针；可为 NULL（为空时输出默认值/返回零值或 false）
 *
 * \return 返回枚举项数；obj 为 NULL 时返回 0
 */
uint32_t hs_common_virtio_sound_ctl_cfg_get_enumerated(
        const hs_common_virtio_sound_ctl_cfg_t *obj);
/** \brief 设置 音频（sound） 事件记录的全部字段字段
 *
 * \param obj 指向待操作结构体的指针；为 NULL 时忽略本次操作
 * \param type 输入类型
 * \param arg0 输入事件参数 0
 * \param arg1 输入事件参数 1
 */
void hs_common_virtio_sound_event_rec_set_all(hs_common_virtio_sound_event_rec_t *obj, uint32_t type, uint32_t arg0, uint32_t arg1);
/** \brief 获取 音频（sound） 事件记录的全部字段字段
 *
 * \param obj 指向目标结构体的只读指针；可为 NULL（为空时输出默认值/返回零值或 false）
 * \param type 输出类型；可为 NULL（为空时忽略）
 * \param arg0 输出事件参数 0；可为 NULL（为空时忽略）
 * \param arg1 输出事件参数 1；可为 NULL（为空时忽略）
 */
void hs_common_virtio_sound_event_rec_get_all(const hs_common_virtio_sound_event_rec_t *obj, uint32_t * type, uint32_t * arg0, uint32_t * arg1);
/** \brief 设置 音频（sound） PCM 参数的缓冲区信息字段
 *
 * \param obj 指向待操作结构体的指针；为 NULL 时忽略本次操作
 * \param buffer_bytes 输入PCM 缓冲区大小（字节）
 * \param period_bytes 输入PCM 周期大小（字节）
 * \param features 输入特性位掩码
 */
void hs_common_virtio_sound_pcm_params_set_buffer(hs_common_virtio_sound_pcm_params_t *obj, uint32_t buffer_bytes, uint32_t period_bytes, uint32_t features);
/** \brief 获取 音频（sound） PCM 参数的缓冲区信息字段
 *
 * \param obj 指向目标结构体的只读指针；可为 NULL（为空时输出默认值/返回零值或 false）
 * \param buffer_bytes 输出PCM 缓冲区大小（字节）；可为 NULL（为空时忽略）
 * \param period_bytes 输出PCM 周期大小（字节）；可为 NULL（为空时忽略）
 * \param features 输出特性位掩码；可为 NULL（为空时忽略）
 */
void hs_common_virtio_sound_pcm_params_get_buffer(const hs_common_virtio_sound_pcm_params_t *obj, uint32_t * buffer_bytes, uint32_t * period_bytes, uint32_t * features);
/** \brief 设置 音频（sound） PCM 参数的格式字段字段
 *
 * \param obj 指向待操作结构体的指针；为 NULL 时忽略本次操作
 * \param channels 输入声道数
 * \param format 输入格式编号/位掩码
 * \param rate 输入采样率索引
 */
void hs_common_virtio_sound_pcm_params_set_format(hs_common_virtio_sound_pcm_params_t *obj, uint8_t channels, uint8_t format, uint8_t rate);
/** \brief 获取 音频（sound） PCM 参数的格式字段字段
 *
 * \param obj 指向目标结构体的只读指针；可为 NULL（为空时输出默认值/返回零值或 false）
 * \param channels 输出声道数；可为 NULL（为空时忽略）
 * \param format 输出格式编号/位掩码；可为 NULL（为空时忽略）
 * \param rate 输出采样率索引；可为 NULL（为空时忽略）
 */
void hs_common_virtio_sound_pcm_params_get_format(const hs_common_virtio_sound_pcm_params_t *obj, uint8_t * channels, uint8_t * format, uint8_t * rate);

/** \brief 设置 音频（sound） 后端配置字段相关字段与回调
 *
 * \param backend 后端配置结构体指针；为 NULL 时忽略本次操作
 * \param queue_size 输入队列大小
 * \param flags 输入标志位掩码
 */
void hs_common_virtio_sound_backend_set_config(hs_common_virtio_sound_backend_t *backend,
        uint32_t queue_size, uint32_t flags);
/** \brief 获取 音频（sound） 后端配置字段相关字段与回调
 *
 * \param backend 后端配置结构体只读指针；可为 NULL（为空时输出零值/NULL）
 * \param queue_size 输出队列大小；可为 NULL（为空时忽略）
 * \param flags 输出标志位掩码；可为 NULL（为空时忽略）
 */
void hs_common_virtio_sound_backend_get_config(const hs_common_virtio_sound_backend_t *backend,
        uint32_t *queue_size, uint32_t *flags);
/** \brief 设置 音频（sound） 后端插孔配置与回调相关字段与回调
 *
 * \param backend 后端配置结构体指针；为 NULL 时忽略本次操作
 * \param jacks 输入插孔配置数组；可为 NULL（按函数约定清零或不设置）
 * \param jack_count 输入插孔数量
 * \param jack_remap 输入后端回调函数指针（重映射插孔关联）；可为 NULL（表示未提供该回调）
 */
void hs_common_virtio_sound_backend_set_jacks(hs_common_virtio_sound_backend_t *backend,
        const hs_common_virtio_sound_jack_cfg_t *jacks, uint32_t jack_count,
        int (*jack_remap)(hs_common_virtio_sound_t *dev, uint64_t token, void *ctx,
                uint32_t jack_id, uint32_t association, uint32_t sequence));
/** \brief 获取 音频（sound） 后端插孔配置与回调相关字段与回调
 *
 * \param backend 后端配置结构体只读指针；可为 NULL（为空时输出零值/NULL）
 * \param jacks 输出插孔配置数组；可为 NULL（为空时忽略）
 * \param jack_count 输出插孔数量；可为 NULL（为空时忽略）
 * \param jack_remap 输出后端回调函数指针（重映射插孔关联）；可为 NULL（为空时忽略）
 */
void hs_common_virtio_sound_backend_get_jacks(const hs_common_virtio_sound_backend_t *backend,
        const hs_common_virtio_sound_jack_cfg_t **jacks, uint32_t *jack_count,
        int (**jack_remap)(hs_common_virtio_sound_t *dev, uint64_t token, void *ctx,
                uint32_t jack_id, uint32_t association, uint32_t sequence));
/** \brief 设置 音频（sound） 后端PCM 流配置与控制回调相关字段与回调
 *
 * \param backend 后端配置结构体指针；为 NULL 时忽略本次操作
 * \param streams 输入PCM 流配置数组；可为 NULL（按函数约定清零或不设置）
 * \param stream_count 输入PCM 流数量
 * \param pcm_set_params 输入后端回调函数指针（设置 PCM 流参数）；可为 NULL（表示未提供该回调）
 * \param pcm_prepare 输入后端回调函数指针（准备 PCM 流）；可为 NULL（表示未提供该回调）
 * \param pcm_release 输入后端回调函数指针（释放 PCM 流）；可为 NULL（表示未提供该回调）
 * \param pcm_start 输入后端回调函数指针（启动 PCM 流）；可为 NULL（表示未提供该回调）
 * \param pcm_stop 输入后端回调函数指针（停止 PCM 流）；可为 NULL（表示未提供该回调）
 */
void hs_common_virtio_sound_backend_set_streams(hs_common_virtio_sound_backend_t *backend,
        const hs_common_virtio_sound_stream_cfg_t *streams, uint32_t stream_count,
        int (*pcm_set_params)(hs_common_virtio_sound_t *dev, uint64_t token, void *ctx,
                uint32_t stream_id, const hs_common_virtio_sound_pcm_params_t *p),
        int (*pcm_prepare)(hs_common_virtio_sound_t *dev, uint64_t token, void *ctx,
                uint32_t stream_id),
        int (*pcm_release)(hs_common_virtio_sound_t *dev, uint64_t token, void *ctx,
                uint32_t stream_id),
        int (*pcm_start)(hs_common_virtio_sound_t *dev, uint64_t token, void *ctx,
                uint32_t stream_id),
        int (*pcm_stop)(hs_common_virtio_sound_t *dev, uint64_t token, void *ctx,
                uint32_t stream_id));
/** \brief 获取 音频（sound） 后端PCM 流配置与控制回调相关字段与回调
 *
 * \param backend 后端配置结构体只读指针；可为 NULL（为空时输出零值/NULL）
 * \param streams 输出PCM 流配置数组；可为 NULL（为空时忽略）
 * \param stream_count 输出PCM 流数量；可为 NULL（为空时忽略）
 * \param pcm_set_params 输出后端回调函数指针（设置 PCM 流参数）；可为 NULL（为空时忽略）
 * \param pcm_prepare 输出后端回调函数指针（准备 PCM 流）；可为 NULL（为空时忽略）
 * \param pcm_release 输出后端回调函数指针（释放 PCM 流）；可为 NULL（为空时忽略）
 * \param pcm_start 输出后端回调函数指针（启动 PCM 流）；可为 NULL（为空时忽略）
 * \param pcm_stop 输出后端回调函数指针（停止 PCM 流）；可为 NULL（为空时忽略）
 */
void hs_common_virtio_sound_backend_get_streams(const hs_common_virtio_sound_backend_t *backend,
        const hs_common_virtio_sound_stream_cfg_t **streams, uint32_t *stream_count,
        int (**pcm_set_params)(hs_common_virtio_sound_t *dev, uint64_t token, void *ctx,
                uint32_t stream_id, const hs_common_virtio_sound_pcm_params_t *p),
        int (**pcm_prepare)(hs_common_virtio_sound_t *dev, uint64_t token, void *ctx,
                uint32_t stream_id),
        int (**pcm_release)(hs_common_virtio_sound_t *dev, uint64_t token, void *ctx,
                uint32_t stream_id),
        int (**pcm_start)(hs_common_virtio_sound_t *dev, uint64_t token, void *ctx,
                uint32_t stream_id),
        int (**pcm_stop)(hs_common_virtio_sound_t *dev, uint64_t token, void *ctx,
                uint32_t stream_id));
/** \brief 设置 音频（sound） 后端PCM 读写 I/O 回调相关字段与回调
 *
 * \param backend 后端配置结构体指针；为 NULL 时忽略本次操作
 * \param pcm_write 输入后端回调函数指针（写入 PCM 输出数据）；可为 NULL（表示未提供该回调）
 * \param pcm_read 输入后端回调函数指针（读取 PCM 输入数据）；可为 NULL（表示未提供该回调）
 */
void hs_common_virtio_sound_backend_set_pcm_io_callbacks(
        hs_common_virtio_sound_backend_t *backend,
        int (*pcm_write)(hs_common_virtio_sound_t *dev, uint64_t token, void *ctx, uint32_t stream_id, const uint8_t *data, uint32_t len, uint32_t *written, uint32_t *latency_bytes),
        int (*pcm_read)(hs_common_virtio_sound_t *dev, uint64_t token, void *ctx, uint32_t stream_id, uint8_t *buf, uint32_t max_len, uint32_t *read_len, uint32_t *latency_bytes));
/** \brief 获取 音频（sound） 后端PCM 读写 I/O 回调相关字段与回调
 *
 * \param backend 后端配置结构体只读指针；可为 NULL（为空时输出零值/NULL）
 * \param pcm_write 输出后端回调函数指针（写入 PCM 输出数据）；可为 NULL（为空时忽略）
 * \param pcm_read 输出后端回调函数指针（读取 PCM 输入数据）；可为 NULL（为空时忽略）
 */
void hs_common_virtio_sound_backend_get_pcm_io_callbacks(
        const hs_common_virtio_sound_backend_t *backend,
        int (**pcm_write)(hs_common_virtio_sound_t *dev, uint64_t token, void *ctx, uint32_t stream_id, const uint8_t *data, uint32_t len, uint32_t *written, uint32_t *latency_bytes),
        int (**pcm_read)(hs_common_virtio_sound_t *dev, uint64_t token, void *ctx, uint32_t stream_id, uint8_t *buf, uint32_t max_len, uint32_t *read_len, uint32_t *latency_bytes));
/** \brief 设置 音频（sound） 后端声道映射配置相关字段与回调
 *
 * \param backend 后端配置结构体指针；为 NULL 时忽略本次操作
 * \param chmaps 输入声道映射配置数组；可为 NULL（按函数约定清零或不设置）
 * \param chmap_count 输入声道映射数量
 */
void hs_common_virtio_sound_backend_set_chmaps(hs_common_virtio_sound_backend_t *backend,
        const hs_common_virtio_sound_chmap_cfg_t *chmaps, uint32_t chmap_count);
/** \brief 获取 音频（sound） 后端声道映射配置相关字段与回调
 *
 * \param backend 后端配置结构体只读指针；可为 NULL（为空时输出零值/NULL）
 * \param chmaps 输出声道映射配置数组；可为 NULL（为空时忽略）
 * \param chmap_count 输出声道映射数量；可为 NULL（为空时忽略）
 */
void hs_common_virtio_sound_backend_get_chmaps(const hs_common_virtio_sound_backend_t *backend,
        const hs_common_virtio_sound_chmap_cfg_t **chmaps, uint32_t *chmap_count);
/** \brief 设置 音频（sound） 后端控制项配置与回调相关字段与回调
 *
 * \param backend 后端配置结构体指针；为 NULL 时忽略本次操作
 * \param controls 输入控制项配置数组；可为 NULL（按函数约定清零或不设置）
 * \param control_count 输入控制项数量
 * \param ctl_read 输入后端回调函数指针（读取控制项值）；可为 NULL（表示未提供该回调）
 * \param ctl_write 输入后端回调函数指针（写入控制项值）；可为 NULL（表示未提供该回调）
 * \param ctl_enum_item 输入后端回调函数指针（读取枚举项）；可为 NULL（表示未提供该回调）
 * \param tlv_info 输入后端回调函数指针（查询 TLV 信息）；可为 NULL（表示未提供该回调）
 * \param tlv_read 输入后端回调函数指针（读取 TLV 数据）；可为 NULL（表示未提供该回调）
 * \param tlv_write 输入后端回调函数指针（写入 TLV 数据）；可为 NULL（表示未提供该回调）
 * \param tlv_command 输入后端回调函数指针（执行 TLV 命令）；可为 NULL（表示未提供该回调）
 */
void hs_common_virtio_sound_backend_set_controls(hs_common_virtio_sound_backend_t *backend,
        const hs_common_virtio_sound_ctl_cfg_t *controls, uint32_t control_count,
        int (*ctl_read)(hs_common_virtio_sound_t *dev, uint64_t token, void *ctx,
                uint32_t control_id, uint8_t value[512]),
        int (*ctl_write)(hs_common_virtio_sound_t *dev, uint64_t token, void *ctx,
                uint32_t control_id, const uint8_t value[512]),
        int (*ctl_enum_item)(hs_common_virtio_sound_t *dev, uint64_t token, void *ctx,
                uint32_t control_id, uint32_t item_index, uint8_t item[64]),
        int (*tlv_info)(hs_common_virtio_sound_t *dev, uint64_t token, void *ctx,
                uint32_t control_id, uint32_t *type, uint32_t *length),
        int (*tlv_read)(hs_common_virtio_sound_t *dev, uint64_t token, void *ctx,
                uint32_t control_id, uint32_t offset, uint8_t *buf, uint32_t len,
                uint32_t *copied),
        int (*tlv_write)(hs_common_virtio_sound_t *dev, uint64_t token, void *ctx,
                uint32_t control_id, uint32_t type, const uint8_t *value, uint32_t length),
        int (*tlv_command)(hs_common_virtio_sound_t *dev, uint64_t token, void *ctx,
                uint32_t control_id, uint32_t type, const uint8_t *value, uint32_t length));
/** \brief 获取 音频（sound） 后端控制项配置与回调相关字段与回调
 *
 * \param backend 后端配置结构体只读指针；可为 NULL（为空时输出零值/NULL）
 * \param controls 输出控制项配置数组；可为 NULL（为空时忽略）
 * \param control_count 输出控制项数量；可为 NULL（为空时忽略）
 * \param ctl_read 输出后端回调函数指针（读取控制项值）；可为 NULL（为空时忽略）
 * \param ctl_write 输出后端回调函数指针（写入控制项值）；可为 NULL（为空时忽略）
 * \param ctl_enum_item 输出后端回调函数指针（读取枚举项）；可为 NULL（为空时忽略）
 * \param tlv_info 输出后端回调函数指针（查询 TLV 信息）；可为 NULL（为空时忽略）
 * \param tlv_read 输出后端回调函数指针（读取 TLV 数据）；可为 NULL（为空时忽略）
 * \param tlv_write 输出后端回调函数指针（写入 TLV 数据）；可为 NULL（为空时忽略）
 * \param tlv_command 输出后端回调函数指针（执行 TLV 命令）；可为 NULL（为空时忽略）
 */
void hs_common_virtio_sound_backend_get_controls(const hs_common_virtio_sound_backend_t *backend,
        const hs_common_virtio_sound_ctl_cfg_t **controls, uint32_t *control_count,
        int (**ctl_read)(hs_common_virtio_sound_t *dev, uint64_t token, void *ctx,
                uint32_t control_id, uint8_t value[512]),
        int (**ctl_write)(hs_common_virtio_sound_t *dev, uint64_t token, void *ctx,
                uint32_t control_id, const uint8_t value[512]),
        int (**ctl_enum_item)(hs_common_virtio_sound_t *dev, uint64_t token, void *ctx,
                uint32_t control_id, uint32_t item_index, uint8_t item[64]),
        int (**tlv_info)(hs_common_virtio_sound_t *dev, uint64_t token, void *ctx,
                uint32_t control_id, uint32_t *type, uint32_t *length),
        int (**tlv_read)(hs_common_virtio_sound_t *dev, uint64_t token, void *ctx,
                uint32_t control_id, uint32_t offset, uint8_t *buf, uint32_t len,
                uint32_t *copied),
        int (**tlv_write)(hs_common_virtio_sound_t *dev, uint64_t token, void *ctx,
                uint32_t control_id, uint32_t type, const uint8_t *value, uint32_t length),
        int (**tlv_command)(hs_common_virtio_sound_t *dev, uint64_t token, void *ctx,
                uint32_t control_id, uint32_t type, const uint8_t *value, uint32_t length));
/** \brief 设置 音频（sound） 后端事件回调相关字段与回调
 *
 * \param backend 后端配置结构体指针；为 NULL 时忽略本次操作
 * \param poll_completions 输入后端回调函数指针（轮询完成事件）；可为 NULL（表示未提供该回调）
 * \param poll_events 输入后端回调函数指针（轮询异步事件）；可为 NULL（表示未提供该回调）
 */
void hs_common_virtio_sound_backend_set_event_callbacks(
        hs_common_virtio_sound_backend_t *backend,
        int (*poll_completions)(hs_common_virtio_sound_t *dev, void (*cb)(hs_common_virtio_sound_t *dev, uint64_t token, void *req_ctx, int status), hs_common_virtio_sound_t *poll_ctx, uint32_t max),
        int (*poll_events)(hs_common_virtio_sound_t *dev, void (*cb)(hs_common_virtio_sound_t *dev, const hs_common_virtio_sound_event_rec_t *ev), hs_common_virtio_sound_t *poll_ctx, uint32_t max));
/** \brief 获取 音频（sound） 后端事件回调相关字段与回调
 *
 * \param backend 后端配置结构体只读指针；可为 NULL（为空时输出零值/NULL）
 * \param poll_completions 输出后端回调函数指针（轮询完成事件）；可为 NULL（为空时忽略）
 * \param poll_events 输出后端回调函数指针（轮询异步事件）；可为 NULL（为空时忽略）
 */
void hs_common_virtio_sound_backend_get_event_callbacks(
        const hs_common_virtio_sound_backend_t *backend,
        int (**poll_completions)(hs_common_virtio_sound_t *dev, void (*cb)(hs_common_virtio_sound_t *dev, uint64_t token, void *req_ctx, int status), hs_common_virtio_sound_t *poll_ctx, uint32_t max),
        int (**poll_events)(hs_common_virtio_sound_t *dev, void (*cb)(hs_common_virtio_sound_t *dev, const hs_common_virtio_sound_event_rec_t *ev), hs_common_virtio_sound_t *poll_ctx, uint32_t max));
/** \brief 设置 音频（sound） 后端生命周期取消/复位回调相关字段与回调
 *
 * \param backend 后端配置结构体指针；为 NULL 时忽略本次操作
 * \param cancel 输入后端回调函数指针（取消异步请求）；可为 NULL（表示未提供该回调）
 * \param reset 输入后端回调函数指针（复位后端）；可为 NULL（表示未提供该回调）
 */
void hs_common_virtio_sound_backend_set_lifecycle_callbacks(
        hs_common_virtio_sound_backend_t *backend,
        void (*cancel)(hs_common_virtio_sound_t *dev, uint64_t token, void *ctx),
        void (*reset)(hs_common_virtio_sound_t *dev));
/** \brief 获取 音频（sound） 后端生命周期取消/复位回调相关字段与回调
 *
 * \param backend 后端配置结构体只读指针；可为 NULL（为空时输出零值/NULL）
 * \param cancel 输出后端回调函数指针（取消异步请求）；可为 NULL（为空时忽略）
 * \param reset 输出后端回调函数指针（复位后端）；可为 NULL（为空时忽略）
 */
void hs_common_virtio_sound_backend_get_lifecycle_callbacks(
        const hs_common_virtio_sound_backend_t *backend,
        void (**cancel)(hs_common_virtio_sound_t *dev, uint64_t token, void *ctx),
        void (**reset)(hs_common_virtio_sound_t *dev));

#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_VIRTIO_DEVICE_SOUND_H__
