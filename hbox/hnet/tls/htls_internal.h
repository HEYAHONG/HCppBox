/***************************************************************
 * Name:      htls_internal.h
 * Purpose:   声明htls内部接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-04
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HTLS_INTERNAL_H__
#define __HTLS_INTERNAL_H__
#include "htls_tls.h"
#include "htls_heap.h"
#include "htls_dtls_config.h"
#include "htls_dtls.h"
#include "../../hdefaults.h"
#if defined(HTLS_RSA_MAX_MODULUS_BITS) && !defined(HRSA_RSA_MAX_MODULUS_BITS)
#define HRSA_RSA_MAX_MODULUS_BITS HTLS_RSA_MAX_MODULUS_BITS
#endif
#if defined(HTLS_RSA_MAX_EXPONENT_BITS) && !defined(HRSA_RSA_MAX_EXPONENT_BITS)
#define HRSA_RSA_MAX_EXPONENT_BITS HTLS_RSA_MAX_EXPONENT_BITS
#endif
#if defined(HTLS_RSA_MIN_MODULUS_BITS) && !defined(HRSA_RSA_MIN_MODULUS_BITS)
#define HRSA_RSA_MIN_MODULUS_BITS HTLS_RSA_MIN_MODULUS_BITS
#endif
#include "../../hcrypto.h"
#include "htls_dh_groups.h"
#include "htls_srp.h"

/*
 * RSA策略边界宏别名。默认与hcrypto共用HRSA_RSA_*宏，可在编译时通过
 * HTLS_RSA_*或HRSA_RSA_*覆盖；模数默认范围512~16384位，指数默认最多256位。
 */
#ifndef HTLS_RSA_MIN_MODULUS_BITS
#define HTLS_RSA_MIN_MODULUS_BITS HRSA_RSA_MIN_MODULUS_BITS
#endif
#ifndef HTLS_RSA_MAX_MODULUS_BITS
#define HTLS_RSA_MAX_MODULUS_BITS HRSA_RSA_MAX_MODULUS_BITS
#endif
#ifndef HTLS_RSA_MAX_EXPONENT_BITS
#define HTLS_RSA_MAX_EXPONENT_BITS HRSA_RSA_MAX_EXPONENT_BITS
#endif

#include "string.h"

/* 复制主机名到固定缓冲区，超长时返回false而不是截断。 */
static inline bool htls_copy_host(char *output,size_t output_size,const char *host)
{
    if((output==NULL) || (output_size==0))
    {
        return false;
    }
    if(host==NULL)
    {
        output[0]='\0';
        return true;
    }
    size_t length=strlen(host);
    if(length>=output_size)
    {
        return false;
    }
    memcpy(output,host,length+1);
    return true;
}

/*
 * 实现TLS 1.2（RFC 5246）：
 *  - 密钥交换：RSA
 *  - 加密套件：TLS_RSA_WITH_AES_128_CBC_SHA
 *              TLS_RSA_WITH_AES_256_CBC_SHA
 *              TLS_RSA_WITH_AES_128_CBC_SHA256
 *              TLS_RSA_WITH_AES_256_CBC_SHA256
 *  - 支持extended master secret与安全重协商扩展
 */

#ifndef HTLS_MAX_PLAINTEXT
#define HTLS_MAX_PLAINTEXT      16384
#endif // HTLS_MAX_PLAINTEXT
#ifndef HTLS_MAX_HANDSHAKE
#define HTLS_MAX_HANDSHAKE      16384
#endif // HTLS_MAX_HANDSHAKE
#ifndef HTLS_MAX_TRANSCRIPT
#define HTLS_MAX_TRANSCRIPT     16384
#endif // HTLS_MAX_TRANSCRIPT

#ifndef HTLS_MAX_EARLY_DATA
#define HTLS_MAX_EARLY_DATA     65535
#endif // HTLS_MAX_EARLY_DATA

#ifndef HTLS_HSM_SIGNATURE_MAX
#define HTLS_HSM_SIGNATURE_MAX  65535U
#endif // HTLS_HSM_SIGNATURE_MAX

/* 会话票据上限：需容纳48字节密钥、ALPN/SNI绑定及GCM开销。 */
#ifndef HTLS_MAX_SESSION_TICKET
#define HTLS_MAX_SESSION_TICKET 768
#endif // HTLS_MAX_SESSION_TICKET

/* RFC 9846 4.7.1：TLS1.3票据生命周期上限7天，0表示立即丢弃。 */
#define HTLS_TLS13_TICKET_MAX_LIFETIME 604800U

/* 非EtM CBC每条失败记录最多做256次MAC计算，以每连接预算限制CPU放大。 */
#ifndef HTLS_CBC_MAX_MAC_FAILURES
#define HTLS_CBC_MAX_MAC_FAILURES   32
#endif // HTLS_CBC_MAX_MAC_FAILURES

/* 每连接忽略的warning告警上限，超过后按协议错误关闭。 */
#ifndef HTLS_MAX_IGNORED_WARNING_ALERTS
#define HTLS_MAX_IGNORED_WARNING_ALERTS 16
#endif

#ifndef HTLS_SESSION_CACHE_TICKETS_PER_HOST
#define HTLS_SESSION_CACHE_TICKETS_PER_HOST 4
#endif // HTLS_SESSION_CACHE_TICKETS_PER_HOST

/* EndOfEarlyData等早钥控制记录的scratch余量。 */
#define HTLS_EARLY_DATA_HEADROOM 64

#ifndef HTLS_ERROR_QUEUE_CAPACITY
#define HTLS_ERROR_QUEUE_CAPACITY 8
#endif
#ifndef HTLS_ENABLE_INSECURE_MTE
#define HTLS_ENABLE_INSECURE_MTE 0
#endif // HTLS_ENABLE_INSECURE_MTE

#ifndef HTLS_ENABLE_INTERNAL_TEST_API
#define HTLS_ENABLE_INTERNAL_TEST_API 0
#endif // HTLS_ENABLE_INTERNAL_TEST_API

/*
 * 仅供单元测试使用的内部接口。生产构建默认关闭，避免导出测试符号。
 */
#if HTLS_ENABLE_INTERNAL_TEST_API
typedef enum
{
    HTLS_TEST_RECORD_CIPHER_NONE = 0,
    HTLS_TEST_RECORD_CIPHER_AES = 1,
    HTLS_TEST_RECORD_CIPHER_CAMELLIA = 2,
    HTLS_TEST_RECORD_CIPHER_ARIA = 3,
    HTLS_TEST_RECORD_CIPHER_SEED = 4,
    HTLS_TEST_RECORD_CIPHER_IDEA = 5,
    HTLS_TEST_RECORD_CIPHER_3DES = 6,
    HTLS_TEST_RECORD_CIPHER_SM4 = 7,
    HTLS_TEST_RECORD_CIPHER_CHACHA20_POLY1305 = 8,
    HTLS_TEST_RECORD_CIPHER_CCM = 9,
    HTLS_TEST_RECORD_CIPHER_RC4 = 10,
    HTLS_TEST_RECORD_CIPHER_NULL = 11
}   htls_test_record_cipher_t;
#ifdef __cplusplus
extern "C"
{
#endif

void htls_internal_test_force_signature_algorithm(htls_context_t *context,uint16_t scheme);
void htls_internal_test_set_dh_group(htls_context_t *context,uint16_t group);
void htls_internal_test_force_server_psk_ke(htls_context_t *context,bool enabled);
bool htls_internal_test_tls13_ee_early_data(htls_context_t *context);
bool htls_internal_test_tls13_hrr_group_check(htls_context_t *context,uint16_t hrr_group,uint16_t candidate);
void htls_internal_test_force_client_certificate_verify_scheme(htls_context_t *context,uint16_t scheme);
void htls_internal_test_force_hrr(htls_context_t *context,uint16_t group);
bool htls_internal_test_parse_hello_retry_request(htls_context_t *context,const uint8_t *body,size_t body_length);
void htls_internal_test_set_compressed_certificate_mode(htls_context_t *context,uint8_t mode);
void htls_internal_test_quic_handle_ack(htls_quic_context_t *context,uint64_t largest_acked,uint64_t first_range,const uint64_t *gaps,const uint64_t *lengths,size_t range_count);
void htls_internal_test_quic_reset_token(htls_quic_context_t *context,uint64_t sequence,uint8_t token[16]);
void htls_internal_test_quic_set_role(htls_quic_context_t *context,uint8_t role);
void htls_internal_test_quic_set_peer_address(htls_quic_context_t *context,const uint8_t *address,size_t address_length);
bool htls_internal_test_quic_implicit_stream(htls_quic_context_t *context,uint64_t stream_id);
bool htls_internal_test_quic_allocate_stream(htls_quic_context_t *context,uint64_t stream_id,bool local);
void htls_internal_test_quic_peer_ack_params(const htls_quic_context_t *context,uint64_t *ack_delay_exponent,uint64_t *max_ack_delay_ms);
bool htls_internal_test_quic_parse_transport_parameters(htls_quic_context_t *context,const uint8_t *data,size_t length);
uint64_t htls_internal_test_quic_retire_sent(htls_quic_context_t *context);
uint64_t htls_internal_test_quic_effective_idle_ms(htls_quic_context_t *context);
bool htls_internal_test_quic_vn_dcid_changed(htls_quic_context_t *context);
bool htls_internal_test_quic_pacing(htls_quic_context_t *context,uint64_t last_us,uint64_t now_us,size_t packet_size);
bool htls_internal_test_quic_local_transport_parameters(htls_quic_context_t *context,const uint8_t **data,size_t *length);
bool htls_internal_test_quic_frame_allowed(uint8_t level,uint8_t type);
bool htls_internal_test_quic_process_frames(htls_quic_context_t *context,uint8_t level,const uint8_t *data,size_t length);
size_t htls_internal_test_quic_fill_pending_control(htls_quic_context_t *context,size_t count);
size_t htls_internal_test_quic_pending_control_count(const htls_quic_context_t *context);
bool htls_internal_test_quic_flush_control(htls_quic_context_t *context);
bool htls_internal_test_quic_pending_crypto_valid(const htls_quic_context_t *context,uint8_t level);
uint64_t htls_internal_test_quic_pending_crypto_offset(const htls_quic_context_t *context,uint8_t level);
void htls_internal_test_quic_set_stream_alloc_fail(htls_quic_context_t *context,bool fail);
void htls_internal_test_quic_stream_limits(const htls_quic_context_t *context,size_t *table,size_t *remote_limit,size_t *remote_count);
size_t htls_internal_test_quic_crypto_capacity(const htls_quic_context_t *context,uint8_t level);
size_t htls_internal_test_quic_crypto_offset(const htls_quic_context_t *context,uint8_t level);
void htls_internal_test_quic_local_stream_credits(const htls_quic_context_t *context,uint64_t *bidi,uint64_t *uni);
bool htls_internal_test_quic_force_retransmit(htls_quic_context_t *context);
bool htls_internal_test_quic_crypto_receive(htls_quic_context_t *context,uint8_t level,uint64_t offset,const uint8_t *data,size_t length);
bool htls_internal_test_quic_cert_compression_disabled(const htls_quic_context_t *context);
htls_error_t htls_internal_test_quic_tls_error(const htls_quic_context_t *context);
void htls_internal_test_quic_disable_certificate_compression(htls_quic_context_t *context,bool disable);
size_t htls_internal_test_quic_stream_rx_capacity(const htls_quic_context_t *context,uint64_t stream_id);
bool htls_internal_test_quic_stream_receive(htls_quic_context_t *context,uint64_t stream_id,uint64_t offset,const uint8_t *data,size_t length,bool fin);
bool htls_internal_test_quic_late_stream(htls_quic_context_t *context,uint64_t stream_id,uint64_t offset,const uint8_t *data,size_t length,bool fin);
bool htls_internal_test_quic_late_reset(htls_quic_context_t *context,uint64_t stream_id,uint64_t final_size);
void htls_internal_test_quic_late_stop(htls_quic_context_t *context,uint64_t stream_id);
void htls_internal_test_quic_late_max_stream_data(htls_quic_context_t *context,uint64_t stream_id,uint64_t maximum);
bool htls_internal_test_quic_send_new_connection_id(htls_quic_context_t *context,uint64_t sequence,uint64_t retire_prior_to,const uint8_t *cid,size_t cid_length);
uint32_t htls_internal_test_quic_now_ms(void);
bool htls_internal_test_quic_retry_token_generate(htls_quic_context_t *context,const uint8_t *odcid,size_t odcid_length,const uint8_t *scid,size_t scid_length,uint8_t *token,size_t *token_length);
bool htls_internal_test_quic_retry_token_validate(htls_quic_context_t *context,const uint8_t *token,size_t token_length,const uint8_t *odcid,size_t odcid_length,const uint8_t *scid,size_t scid_length,uint32_t now_ms);
bool htls_internal_test_quic_retry_integrity_tag(const uint8_t *odcid,size_t odcid_length,const uint8_t *retry_packet,size_t retry_length,uint8_t tag[16]);
void htls_internal_test_quic_set_amplification(htls_quic_context_t *context,uint64_t received,uint64_t sent,bool validated);
bool htls_internal_test_quic_amplification_allows(const htls_quic_context_t *context,size_t length);
bool htls_internal_test_quic_initial_datagram_allowed(const htls_quic_context_t *context,const uint8_t *data,size_t length);
bool htls_internal_test_dtls13_empty_ack(htls_context_t *context);
bool htls_internal_test_dtls13_out_of_order_message(htls_context_t *context,uint32_t message_seq);
void htls_internal_test_dtls13_sequences(htls_context_t *context,uint64_t *read_epoch,uint64_t *read_sequence,uint64_t *write_epoch,uint64_t *write_sequence);
bool htls_internal_test_dtls13_old_local_cid(htls_context_t *context,const uint8_t **cid,size_t *length);
bool htls_internal_test_dtls13_post_handshake_bounds(htls_context_t *context,const uint8_t *content,size_t content_length);
bool htls_internal_test_tls13_process_post_handshake(htls_context_t *context,const uint8_t *content,size_t content_length);
bool htls_internal_test_dtls13_process_post_handshake(htls_context_t *context,const uint8_t *content,size_t content_length);
bool htls_internal_test_dtls13_replay_key_update(htls_context_t *context,bool force);
bool htls_internal_test_dtls13_ack_record(htls_context_t *context,uint64_t epoch,uint64_t sequence);
bool htls_internal_test_dtls13_send_ticket(htls_context_t *context);
bool htls_internal_test_tls13_external_psk_binder(htls_context_t *context,const uint8_t *body,size_t body_length,size_t prefix_length,
        const uint8_t *psk,size_t psk_length,uint8_t *binder,size_t *binder_length);
bool htls_internal_test_tls13_client_hello_prefix_hash(htls_context_t *context,uint8_t prf_hash,const uint8_t *body,size_t body_length,size_t prefix_length,
        uint8_t *hash,size_t *hash_length);
bool htls_internal_test_range_valid(size_t offset,size_t length,size_t total);
bool htls_internal_test_dtls_replay_check(htls_context_t *context,uint16_t epoch,uint64_t sequence);
size_t htls_internal_test_certificate_chain_limit(size_t configured);
void htls_internal_test_corrupt_transcript(htls_context_t *context);
void htls_internal_test_corrupt_client_finished(htls_context_t *context);
void htls_internal_test_corrupt_certificate_verify(htls_context_t *context,uint8_t mode);
bool htls_internal_test_renegotiating(const htls_context_t *context);
void htls_internal_test_set_resume_ticket_age_offset(htls_context_t *context,uint32_t offset_ms);
void htls_internal_test_set_hybrid_mode(htls_context_t *context,uint8_t mode);
uint16_t htls_internal_test_get_negotiated_group(const htls_context_t *context);
void htls_internal_test_push_error(htls_context_t *context,htls_error_t error);
void htls_internal_test_set_custom_extension_mode(htls_context_t *context,uint8_t mode);
bool htls_internal_test_send_alert(htls_context_t *context,uint8_t level,uint8_t description,const uint8_t *extra,size_t extra_length);
bool htls_internal_test_last_alert(const htls_context_t *context,uint8_t *level,uint8_t *description);
bool htls_internal_test_send_key_update(htls_context_t *context,const uint8_t *body,size_t body_length);
bool htls_internal_test_parse_encrypted_extensions(htls_context_t *context,const uint8_t *body,size_t body_length);
bool htls_internal_test_srtp_build_offer(const htls_context_t *context,uint8_t *output,size_t capacity,size_t *length);
bool htls_internal_test_srtp_build_response(const htls_context_t *context,uint8_t *output,size_t capacity,size_t *length);
bool htls_internal_test_srtp_parse_offer(htls_context_t *context,const uint8_t *data,size_t length);
bool htls_internal_test_srtp_parse_response(htls_context_t *context,const uint8_t *data,size_t length);
bool htls_internal_test_tls13_default_cipher_suite(uint16_t suite,bool dtls13);
bool htls_internal_test_tls12_default_cipher_suite(uint16_t suite);
bool htls_internal_test_tls12_psk_cipher_suite(uint16_t suite);
bool htls_internal_test_cipher_suite_info(uint16_t suite,uint8_t *prf_hash,uint8_t *mac_hash);
bool htls_internal_test_cipher_suite_parameters(uint16_t suite,uint8_t *prf_hash,uint8_t *mac_hash,uint8_t *mac_key_length,uint8_t *enc_key_length,uint8_t *fixed_iv_length,uint8_t *tag_length,uint8_t *protection);
bool htls_internal_test_tls13_cipher_suite(uint16_t suite);
uint8_t htls_internal_test_cipher_suite_key_exchange(uint16_t suite);
bool htls_internal_test_cipher_suite_allowed(const htls_context_t *context,uint16_t suite);
uint8_t htls_internal_test_record_cipher(const htls_context_t *context);
void htls_internal_test_set_offered_cipher_suites(htls_context_t *context,const uint16_t *suites,size_t count);
bool htls_internal_test_parse_client_hello(htls_context_t *context,const uint8_t *body,size_t body_length);
bool htls_internal_test_parse_server_hello(htls_context_t *context,const uint8_t *body,size_t body_length);
bool htls_internal_test_parse_tls13_server_hello(htls_context_t *context,const uint8_t *body,size_t body_length);
bool htls_internal_test_parse_tls13_certificate_request(htls_context_t *context,const uint8_t *body,size_t body_length);
bool htls_internal_test_parse_tls13_certificate_verify(htls_context_t *context,const uint8_t *body,size_t body_length);
bool htls_internal_test_parse_tls13_client_certificate_verify(htls_context_t *context,const uint8_t *body,size_t body_length);
bool htls_internal_test_parse_certificate_status(htls_context_t *context,const uint8_t *body,size_t body_length);
bool htls_internal_test_parse_server_key_exchange(htls_context_t *context,const uint8_t *body,size_t body_length);
bool htls_internal_test_parse_client_key_exchange(htls_context_t *context,const uint8_t *body,size_t body_length);
void htls_internal_test_mark_extension_offered(htls_context_t *context,uint16_t type);
void htls_internal_test_set_peer_point_formats(htls_context_t *context,bool formats_set,bool uncompressed,bool compressed);
void htls_internal_test_set_local_point_formats(htls_context_t *context,bool formats_set,bool uncompressed,bool compressed);
bool htls_internal_test_hrr_group_allowed(uint16_t group);
bool htls_internal_test_parse_tls13_client_hello(htls_context_t *context,const uint8_t *body,size_t body_length);
void htls_internal_test_set_peer_spki_mode(htls_context_t *context,uint8_t mode);
void htls_internal_test_set_peer_client_spki_mode(htls_context_t *context,uint8_t mode);
void htls_internal_test_disable_certificate_compression(htls_context_t *context,bool disable);
int htls_internal_test_peer_spki_source(const htls_context_t *context);

bool htls_internal_test_dhe_psk_parse(htls_context_t *context,uint16_t suite,const uint8_t *body,size_t body_length);
const uint8_t *htls_internal_test_ffdhe2048(size_t *length);
const uint8_t *htls_internal_test_ffdhe_prime(uint16_t group,size_t *length);
void htls_internal_test_set_client_ffdhe_groups(htls_context_t *context,const uint16_t *groups,size_t count);
uint16_t htls_internal_test_dh_negotiated_group(const htls_context_t *context);
size_t htls_internal_test_dh_private_bits(htls_context_t *context,uint16_t group);
bool htls_internal_test_dh_peer_public_valid(const uint8_t *peer,size_t peer_length,const uint8_t *prime,size_t prime_length);
bool htls_internal_test_dh_shared_secret_padded(uint16_t group,const uint8_t *private_key,size_t private_length,
        const uint8_t *peer_public,size_t peer_length,uint8_t *output,size_t output_length);
void htls_internal_test_set_srp_private(htls_context_t *context,const uint8_t *private_key,size_t length);
bool htls_internal_test_static_dh_shared_secret(const uint8_t *prime,size_t prime_length,
        const uint8_t *generator,size_t generator_length,
        const uint8_t *private_key,size_t private_length,
        const uint8_t *peer_public,size_t peer_public_length,
        uint8_t *output,size_t output_capacity,size_t *output_length);

size_t htls_internal_test_dh_secret_trim(uint8_t *secret,size_t length);
bool htls_internal_test_rsa_verify_hash(uint8_t hash_algorithm,const uint8_t *n,size_t n_length,const uint8_t *e,size_t e_length,const uint8_t *hash,size_t hash_length,const uint8_t *signature,size_t signature_length);
bool htls_internal_test_rsa_verify_message(uint8_t hash_algorithm,const uint8_t *n,size_t n_length,const uint8_t *e,size_t e_length,const uint8_t *message,size_t message_length,const uint8_t *signature,size_t signature_length);
bool htls_internal_test_rsa_sign_hash_ex(uint8_t hash_algorithm,const uint8_t *n,size_t n_length,const uint8_t *d,size_t d_length,
        const uint8_t *p,size_t p_length,const uint8_t *q,size_t q_length,
        const uint8_t *dp,size_t dp_length,const uint8_t *dq,size_t dq_length,
        const uint8_t *qinv,size_t qinv_length,
        const uint8_t *hash,size_t hash_length,uint8_t *signature,size_t *signature_length);
bool htls_internal_test_rsa_pss_verify_message(const uint8_t *n,size_t n_length,const uint8_t *e,size_t e_length,
        uint8_t hash,uint8_t mgf1_hash,const uint8_t *message,size_t message_length,
        const uint8_t *signature,size_t signature_length,size_t salt_length,bool enforce_salt_length);
bool htls_internal_test_rsa_encrypt_premaster(const uint8_t *n,size_t n_length,const uint8_t *e,size_t e_length,const uint8_t *premaster,uint8_t *cipher,size_t *cipher_length);
bool htls_internal_test_rsa_decrypt_premaster_ex(const uint8_t *n,size_t n_length,const uint8_t *d,size_t d_length,
        const uint8_t *p,size_t p_length,const uint8_t *q,size_t q_length,
        const uint8_t *dp,size_t dp_length,const uint8_t *dq,size_t dq_length,
        const uint8_t *qinv,size_t qinv_length,
        const uint8_t *cipher,size_t cipher_length,uint8_t *premaster);
bool htls_internal_test_rsa_sign_raw_config(const htls_tls_config_t *config,const uint8_t *data,size_t data_length,uint8_t *signature,size_t *signature_length);
void htls_internal_test_rsa_modpow_reset(void);
size_t htls_internal_test_rsa_modpow_count(void);
void htls_internal_test_set_credentials_free_hook(void (*hook)(const uint8_t *data,size_t length));
void htls_internal_test_force_tls13_pss_parameters(htls_context_t *context,uint8_t hash_override,uint8_t mgf_override,int32_t salt_override,bool salt_override_set);
void htls_internal_test_set_tls13_certificate_verify_capture(void *usr,void (*hook)(void *usr,const uint8_t *content,size_t content_length,const uint8_t *signature,size_t signature_length));
bool htls_internal_test_parse_server_certificate_suite(htls_context_t *context,uint16_t suite,const uint8_t *certificate,size_t certificate_length);

/* QUIC 测试时钟：线程局部，用于确定性时序用例。 */
void htls_internal_test_quic_time_snapshot(void);
void htls_internal_test_quic_advance_time_us(uint64_t delta_us);
void htls_internal_test_quic_clear_time(void);
void htls_internal_test_quic_force_random_failure(bool fail);

#ifdef __cplusplus
}
#endif
#endif // HTLS_ENABLE_INTERNAL_TEST_API

uint64_t htls_internal_monotonic_now_us(void);
uint64_t htls_internal_monotonic_now_ms(void);
htls_result_t htls_internal_dtls_check_timers(htls_context_t *context);

#if HTLS_ENABLE_OPS_HOOKS
#define HTLS_OPS_STATE_HANDSHAKE_STARTED    0x0001U
#define HTLS_OPS_STATE_HANDSHAKE_COMPLETE   0x0002U
#define HTLS_OPS_STATE_HANDSHAKE_FAILED     0x0004U
#define HTLS_OPS_STATE_CLOSE_EMITTED        0x0008U
#define HTLS_OPS_STATE_DESTROY_EMITTED      0x0010U
#define HTLS_OPS_STATE_RESUME_OFFERED       0x0020U
#define HTLS_OPS_STATE_EARLY_OFFERED        0x0040U
#define HTLS_OPS_STATE_DECISIONS_EMITTED    0x0080U

/* 解锁前在持锁期间捕获的事件/指标与回调快照，解锁后仅分发该快照。 */
typedef struct htls_ops_dispatch_snapshot
{
    htls_ops_hooks_t hooks;
#if HTLS_ENABLE_AUDIT_HOOK || HTLS_ENABLE_LOG_HOOK
    uint16_t event_count;
    htls_ops_event_t events[HTLS_OPS_EVENT_QUEUE_CAPACITY];
#endif
#if HTLS_ENABLE_TELEMETRY_HOOK
    bool metrics_valid;
    htls_ops_event_t metric_template;
    uint64_t metrics[HTLS_OPS_METRIC_COUNT];
#endif
}   htls_ops_dispatch_snapshot_t;

/* 上下文销毁前在持锁期间捕获的回调表与销毁事件。 */
typedef struct htls_ops_destroy_capture
{
    htls_ops_hooks_t hooks;
    htls_ops_event_t event;
}   htls_ops_destroy_capture_t;
#else
#define htls_ops_event_emit(context,type,severity,error_code,reason_code,value) ((void)0)
#define htls_ops_metric_add(context,metric,delta) ((void)0)
#define htls_ops_emit_handshake_start(context) ((void)0)
#define htls_ops_emit_handshake_complete(context) ((void)0)
#define htls_ops_emit_handshake_failure(context,error_code) ((void)0)
#define htls_ops_emit_alert_sent(context,level,description) ((void)0)
#define htls_ops_emit_alert_received(context,level,description) ((void)0)
#define htls_ops_emit_cert_verify_failure(context,error_code,reason) ((void)0)
#define htls_ops_emit_client_certificate(context,success,error_code) ((void)0)
#define htls_ops_emit_pha(context,success,error_code) ((void)0)
#define htls_ops_emit_ticket_issued(context) ((void)0)
#define htls_ops_emit_ticket_received(context) ((void)0)
#define htls_ops_note_resume_offered(context) ((void)0)
#define htls_ops_note_early_data_offered(context) ((void)0)
#define htls_ops_emit_key_update(context,received,request_update) ((void)0)
#define htls_ops_emit_connection_close(context,reason,error_code) ((void)0)
#define htls_ops_emit_timeout(context,reason,error_code) ((void)0)
#define htls_ops_emit_hsm_error(context,hsm_error,pending) ((void)0)
#define htls_ops_capture_destroy(context,capture) ((void)0)
#define htls_ops_dispatch_destroy(capture) ((void)0)
#endif

/* TLS1.3仅完整性套件使用与摘要等长的HMAC密钥（SHA384为48字节）。 */
#define HTLS_MAX_KEY            48
#ifndef HTLS_MAX_CERTIFICATE_CHAIN
#define HTLS_MAX_CERTIFICATE_CHAIN 32
#endif
/* 可配置加密套件上限：与套件表条目数一致，ClientHello缓存按此分配。 */
#ifndef HTLS_MAX_CIPHER_SUITES
#define HTLS_MAX_CIPHER_SUITES 264
#endif

#define HTLS_CONTENT_CHANGE_CIPHER_SPEC 20
#define HTLS_CONTENT_ALERT              21
#define HTLS_CONTENT_HANDSHAKE          22
#define HTLS_CONTENT_APPLICATION_DATA   23

#define HTLS_HANDSHAKE_CLIENT_HELLO         1
#define HTLS_HANDSHAKE_SERVER_HELLO         2
#define HTLS_HANDSHAKE_HELLO_VERIFY_REQUEST 3
#define HTLS_HANDSHAKE_CERTIFICATE          11
#define HTLS_HANDSHAKE_SERVER_KEY_EXCHANGE  12
#define HTLS_HANDSHAKE_CERTIFICATE_REQUEST  13
#define HTLS_HANDSHAKE_SERVER_HELLO_DONE    14
#define HTLS_HANDSHAKE_CERTIFICATE_VERIFY   15
#define HTLS_HANDSHAKE_CLIENT_KEY_EXCHANGE  16
#define HTLS_HANDSHAKE_NEW_SESSION_TICKET   4
#define HTLS_HANDSHAKE_CERTIFICATE_STATUS   22
#define HTLS_HANDSHAKE_FINISHED             20
#define HTLS_HANDSHAKE_ENCRYPTED_EXTENSIONS 8
#define HTLS_HANDSHAKE_END_OF_EARLY_DATA    5
#define HTLS_HANDSHAKE_KEY_UPDATE           24
#define HTLS_HANDSHAKE_REQUEST_CONNECTION_ID 9
#define HTLS_HANDSHAKE_NEW_CONNECTION_ID    10

#define HTLS_EXTENSION_SERVER_NAME          0x0000
#define HTLS_EXTENSION_MAX_FRAGMENT_LENGTH  0x0001
#define HTLS_EXTENSION_SRP                  0x000C
#define HTLS_EXTENSION_ALPN                 0x0010
#define HTLS_EXTENSION_SUPPORTED_GROUPS     0x000A
#define HTLS_EXTENSION_EC_POINT_FORMATS     0x000B
#define HTLS_EXTENSION_SIGNATURE_ALGORITHMS 0x000D
#define HTLS_EXTENSION_USE_SRTP             0x000E
#define HTLS_EXTENSION_RECORD_SIZE_LIMIT    0x001C
#define HTLS_EXTENSION_ENCRYPT_THEN_MAC     0x0016
#define HTLS_EXTENSION_SERVER_CERTIFICATE_TYPE 20
#define HTLS_EXTENSION_CLIENT_CERTIFICATE_TYPE 19
#define HTLS_EXTENSION_PADDING              21
#define HTLS_EXTENSION_EXTENDED_MASTER_SECRET 0x0017
#define HTLS_EXTENSION_RENEGOTIATION_INFO   0xFF01
#define HTLS_EXTENSION_ENCRYPTED_CLIENT_HELLO 0xFE0D
#define HTLS_EXTENSION_ECH_OUTER_EXTENSIONS  0xFD00
#define HTLS_EXTENSION_SUPPORTED_VERSIONS   0x002B
#define HTLS_EXTENSION_KEY_SHARE            0x0033
#define HTLS_EXTENSION_PRE_SHARED_KEY       0x0029
#define HTLS_EXTENSION_PSK_KEY_EXCHANGE_MODES 0x002D
#define HTLS_EXTENSION_POST_HANDSHAKE_AUTH 0x0031
#define HTLS_EXTENSION_COOKIE               0x002C
#define HTLS_EXTENSION_CONNECTION_ID        0x0036
#define HTLS_EXTENSION_QUIC_TRANSPORT_PARAMETERS 0x0039
#define HTLS_EXTENSION_CERTIFICATE_AUTHORITIES 0x002F
#define HTLS_EXTENSION_EARLY_DATA           0x002A
#define HTLS_EXTENSION_SIGNATURE_ALGORITHMS_CERT 0x0032
#define HTLS_EXTENSION_COMPRESS_CERTIFICATE 0x001B
#define HTLS_HANDSHAKE_COMPRESSED_CERTIFICATE 25
#define HTLS_MAX_OFFERED_EXTENSIONS         64

#define HTLS_NAMED_CURVE_SECP224R1          21
#define HTLS_NAMED_CURVE_SECP256K1          22
#define HTLS_NAMED_CURVE_SECP256R1          23
#define HTLS_NAMED_CURVE_SECP384R1          24
#define HTLS_NAMED_CURVE_SECP521R1          25
#define HTLS_NAMED_CURVE_BRAINPOOLP256R1    26
#define HTLS_NAMED_CURVE_BRAINPOOLP384R1    27
#define HTLS_NAMED_CURVE_BRAINPOOLP512R1    28
#define HTLS_NAMED_CURVE_X25519             29
#define HTLS_NAMED_CURVE_X448               30
#define HTLS_NAMED_CURVE_SECP256R1MLKEM512  0x11E9
#define HTLS_NAMED_CURVE_MLKEM512X25519     0x11EA
#define HTLS_NAMED_CURVE_SECP256R1MLKEM768  0x11EB
#define HTLS_NAMED_CURVE_X25519MLKEM768     0x11EC
#define HTLS_NAMED_CURVE_SECP384R1MLKEM1024 0x11ED
#define HTLS_NAMED_CURVE_CURVESM2MLKEM768   0x11EE
#define HTLS_NAMED_CURVE_MLKEM1024X448      0x11EF
#define HTLS_NAMED_CURVE_BRAINPOOLP256R1_TLS13 31
#define HTLS_NAMED_CURVE_BRAINPOOLP384R1_TLS13 32
#define HTLS_NAMED_CURVE_BRAINPOOLP512R1_TLS13 33
#define HTLS_NAMED_CURVE_GC256A             34
#define HTLS_NAMED_CURVE_GC256B             35
#define HTLS_NAMED_CURVE_GC256C             36
#define HTLS_NAMED_CURVE_GC256D             37
#define HTLS_NAMED_CURVE_GC512A             38
#define HTLS_NAMED_CURVE_GC512B             39
#define HTLS_NAMED_CURVE_GC512C             40

#define HTLS_TLS13_HRR_RANDOM {0xCF,0x21,0xAD,0x74,0xE5,0x9A,0x61,0x11,0xBE,0x1D,0x8C,0x02,0x1E,0x65,0xB8,0x91,0xC2,0xA2,0x11,0x16,0x7A,0xBB,0x8C,0x5E,0x07,0x9E,0x09,0xE2,0xC8,0xA8,0x33,0x9C}
#define HTLS_EC_GROUP_IS_RAW(g) (((g)==HTLS_NAMED_CURVE_X25519)||((g)==HTLS_NAMED_CURVE_X448))
#define HTLS_EC_GROUP_IS_HYBRID(g) (((g)==HTLS_NAMED_CURVE_SECP256R1MLKEM512) \
                                    ||((g)==HTLS_NAMED_CURVE_MLKEM512X25519) \
                                    ||((g)==HTLS_NAMED_CURVE_SECP256R1MLKEM768) \
                                    ||((g)==HTLS_NAMED_CURVE_X25519MLKEM768) \
                                    ||((g)==HTLS_NAMED_CURVE_SECP384R1MLKEM1024) \
                                    ||((g)==HTLS_NAMED_CURVE_CURVESM2MLKEM768) \
                                    ||((g)==HTLS_NAMED_CURVE_MLKEM1024X448))
#define HTLS_X25519MLKEM768_CLIENT_SHARE_BYTES   HMLXKEM_X25519_MLKEM768_PUBLIC_KEY_BYTES
#define HTLS_X25519MLKEM768_SERVER_SHARE_BYTES   HMLXKEM_X25519_MLKEM768_CIPHERTEXT_BYTES
#define HTLS_X25519MLKEM768_SHARED_SECRET_BYTES  HMLXKEM_X25519_MLKEM768_SHARED_SECRET_BYTES
/* 混合组状态的最大长度：SecP384r1MLKEM1024（公钥/密文1665、共享80、私钥3216），MLKEM1024X448共享88/私钥3224。 */
#define HTLS_HYBRID_MAX_CLIENT_SHARE_BYTES      1665
#define HTLS_HYBRID_MAX_SERVER_SHARE_BYTES      1665
#define HTLS_HYBRID_MAX_SHARED_SECRET_BYTES     88
#define HTLS_TLS13_MAX_SHARED_SECRET_BYTES      1024
#define HTLS_HYBRID_MAX_SECRET_KEY_BYTES        3224
#define HTLS_SIGNATURE_ALGORITHM_RSA_SHA1 0x0201
#define HTLS_SIGNATURE_ALGORITHM_ECDSA_SHA1 0x0203
#define HTLS_SIGNATURE_ALGORITHM_RSA_SHA256 0x0401
#define HTLS_SIGNATURE_ALGORITHM_RSA_SHA384 0x0501
#define HTLS_SIGNATURE_ALGORITHM_RSA_SHA512 0x0601
#define HTLS_SIGNATURE_ALGORITHM_ECDSA_SHA256 0x0403
#define HTLS_SIGNATURE_ALGORITHM_ECDSA_SHA384 0x0503
#define HTLS_SIGNATURE_ALGORITHM_ECDSA_SHA512 0x0603
#define HTLS_SIGNATURE_ALGORITHM_ECDSA_BRAINPOOLP256R1TLS13_SHA256 0x081A
#define HTLS_SIGNATURE_ALGORITHM_ECDSA_BRAINPOOLP384R1TLS13_SHA384 0x081B
#define HTLS_SIGNATURE_ALGORITHM_ECDSA_BRAINPOOLP512R1TLS13_SHA512 0x081C
#define HTLS_SIGNATURE_ALGORITHM_RSA_PSS_RSAE_SHA256 0x0804
#define HTLS_SIGNATURE_ALGORITHM_RSA_PSS_RSAE_SHA384 0x0805
#define HTLS_SIGNATURE_ALGORITHM_RSA_PSS_RSAE_SHA512 0x0806
#define HTLS_SIGNATURE_ALGORITHM_ED25519 0x0807
#define HTLS_SIGNATURE_ALGORITHM_ED448 0x0808
#define HTLS_SIGNATURE_ALGORITHM_RSA_PSS_PSS_SHA256 0x0809
#define HTLS_SIGNATURE_ALGORITHM_RSA_PSS_PSS_SHA384 0x080A
#define HTLS_SIGNATURE_ALGORITHM_RSA_PSS_PSS_SHA512 0x080B
#define HTLS_SIGNATURE_ALGORITHM_DSA_SHA1 0x0202
#define HTLS_SIGNATURE_ALGORITHM_DSA_SHA256 0x0402
#define HTLS_SIGNATURE_ALGORITHM_DSA_SHA384 0x0502
#define HTLS_SIGNATURE_ALGORITHM_DSA_SHA512 0x0602
#define HTLS_SIGNATURE_ALGORITHM_SM2_SM3 0x0708
#define HTLS_SIGNATURE_ALGORITHM_RSA_SHA3_256 0x0A01
#define HTLS_SIGNATURE_ALGORITHM_RSA_SHA3_384 0x0B01
#define HTLS_SIGNATURE_ALGORITHM_RSA_SHA3_512 0x0C01
#define HTLS_SIGNATURE_ALGORITHM_ECDSA_SHA3_256 0x0A03
#define HTLS_SIGNATURE_ALGORITHM_ECDSA_SHA3_384 0x0B03
#define HTLS_SIGNATURE_ALGORITHM_ECDSA_SHA3_512 0x0C03
#define HTLS_SIGNATURE_ALGORITHM_GOST_2012_256 0x0840
#define HTLS_SIGNATURE_ALGORITHM_GOST_2012_512 0x0841
#define HTLS_SIGNATURE_SCHEME_GOST_2012_256A 0x0709
#define HTLS_SIGNATURE_SCHEME_GOST_2012_256B 0x070A
#define HTLS_SIGNATURE_SCHEME_GOST_2012_256C 0x070B
#define HTLS_SIGNATURE_SCHEME_GOST_2012_256D 0x070C
#define HTLS_SIGNATURE_SCHEME_GOST_2012_512A 0x070D
#define HTLS_SIGNATURE_SCHEME_GOST_2012_512B 0x070E
#define HTLS_SIGNATURE_SCHEME_GOST_2012_512C 0x070F
#define HTLS_SIGNATURE_ALGORITHM_ML_DSA_44 HTLS_SIGNATURE_SCHEME_ML_DSA_44
#define HTLS_SIGNATURE_ALGORITHM_ML_DSA_65 HTLS_SIGNATURE_SCHEME_ML_DSA_65
#define HTLS_SIGNATURE_ALGORITHM_ML_DSA_87 HTLS_SIGNATURE_SCHEME_ML_DSA_87
#define HTLS_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_128S HTLS_SIGNATURE_SCHEME_SLH_DSA_SHA2_128S
#define HTLS_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_128F HTLS_SIGNATURE_SCHEME_SLH_DSA_SHA2_128F
#define HTLS_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_192S HTLS_SIGNATURE_SCHEME_SLH_DSA_SHA2_192S
#define HTLS_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_192F HTLS_SIGNATURE_SCHEME_SLH_DSA_SHA2_192F
#define HTLS_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_256S HTLS_SIGNATURE_SCHEME_SLH_DSA_SHA2_256S
#define HTLS_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_256F HTLS_SIGNATURE_SCHEME_SLH_DSA_SHA2_256F
#define HTLS_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_128S HTLS_SIGNATURE_SCHEME_SLH_DSA_SHAKE_128S
#define HTLS_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_128F HTLS_SIGNATURE_SCHEME_SLH_DSA_SHAKE_128F
#define HTLS_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_192S HTLS_SIGNATURE_SCHEME_SLH_DSA_SHAKE_192S
#define HTLS_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_192F HTLS_SIGNATURE_SCHEME_SLH_DSA_SHAKE_192F
#define HTLS_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_256S HTLS_SIGNATURE_SCHEME_SLH_DSA_SHAKE_256S
#define HTLS_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_256F HTLS_SIGNATURE_SCHEME_SLH_DSA_SHAKE_256F

/* HSM有状态证书签名私有TLS签名方案（项目内部配对使用，避免与IANA码点冲突）。 */
#define HTLS_SIGNATURE_SCHEME_HSM_LMS 0xFE01
#define HTLS_SIGNATURE_SCHEME_HSM_HSS 0xFE02
#define HTLS_SIGNATURE_SCHEME_HSM_XMSS 0xFE03

/* 证书存储内部扩展的能力位，不改变公共8位掩码ABI。 */
#define HTLS_CERTIFICATE_KEY_MASK_STATEFUL_LMS  0x0100U
#define HTLS_CERTIFICATE_KEY_MASK_STATEFUL_HSS  0x0200U
#define HTLS_CERTIFICATE_KEY_MASK_STATEFUL_XMSS 0x0400U
#define HTLS_CERTIFICATE_KEY_MASK_STATEFUL      (HTLS_CERTIFICATE_KEY_MASK_STATEFUL_LMS \
                                                 |HTLS_CERTIFICATE_KEY_MASK_STATEFUL_HSS \
                                                 |HTLS_CERTIFICATE_KEY_MASK_STATEFUL_XMSS)

/* TLS1.3 PSK来源，用于区分票据恢复与外部配置PSK。 */
typedef enum
{
    HTLS_TLS13_PSK_SOURCE_NONE = 0,
    HTLS_TLS13_PSK_SOURCE_EXTERNAL = 1,
    HTLS_TLS13_PSK_SOURCE_RESUMPTION = 2
}   htls_tls13_psk_source_t;

/* TLS 1.2中对新签名算法使用intrinsic hash值(8) */
#define HTLS_SIGNATURE_ALGORITHM_INTRINSIC_HASH 0x08

typedef enum
{
    HTLS_CERTIFICATE_KEY_NONE = 0,
    HTLS_CERTIFICATE_KEY_RSA = 1,
    HTLS_CERTIFICATE_KEY_RSA_PSS = 2,
    HTLS_CERTIFICATE_KEY_EC = 3,
    HTLS_CERTIFICATE_KEY_ED25519 = 4,
    HTLS_CERTIFICATE_KEY_ED448 = 5,
    HTLS_CERTIFICATE_KEY_DSA = 6,
    HTLS_CERTIFICATE_KEY_SM2 = 7,
    HTLS_CERTIFICATE_KEY_PQ = 8,
    HTLS_CERTIFICATE_KEY_DH = 9,
    HTLS_CERTIFICATE_KEY_GOST_256 = 10,
    HTLS_CERTIFICATE_KEY_GOST_512 = 11,
    HTLS_CERTIFICATE_KEY_STATEFUL = 12
}   htls_certificate_key_type_t;

#define HTLS_GOST_SIG_CAP_GC256A 0x01
#define HTLS_GOST_SIG_CAP_GC256B 0x02
#define HTLS_GOST_SIG_CAP_GC256C 0x04
#define HTLS_GOST_SIG_CAP_GC256D 0x08
#define HTLS_GOST_SIG_CAP_GC512A 0x10
#define HTLS_GOST_SIG_CAP_GC512B 0x20
#define HTLS_GOST_SIG_CAP_GC512C 0x40
#define HTLS_GOST_SIG_CAP_512_TEST 0x80

#define HTLS_PQ_MAX_PUBLIC_KEY_BYTES 2592

typedef struct
{
    struct
    {
        unsigned has_parameters:1;
    } flags;
    uint8_t htls_tls_hash;                   /**< hpss_hash_algorithm_t */
    uint8_t mgf_hash;               /**< MGF1摘要，hpss_hash_algorithm_t */
    uint16_t salt_length;           /**< PSS盐长度 */
}   htls_rsa_pss_info_t;

#define HTLS_MAX_HASH_LENGTH    48

#define HTLS_MAC_NONE           0
#define HTLS_MAC_SHA1           1
#define HTLS_MAC_SHA256         2
#define HTLS_MAC_SHA384         3
#define HTLS_MAC_MD5            4
#define HTLS_MAC_SM3            5
#define HTLS_MAC_GOST           6

typedef enum
{
    HTLS_PROTECTION_CBC = 0,
    HTLS_PROTECTION_GCM = 1,
    HTLS_PROTECTION_CHACHA20_POLY1305 = 2,
    HTLS_PROTECTION_CCM = 3,
    HTLS_PROTECTION_RC4 = 4,
    HTLS_PROTECTION_NULL = 5,
    HTLS_PROTECTION_SM4_GCM = 6,
    HTLS_PROTECTION_SM4_CCM = 7,
    HTLS_PROTECTION_INTEGRITY_ONLY = 8,
    HTLS_PROTECTION_GOST_CTR_OMAC = 9,
    HTLS_PROTECTION_GOST_CNT_IMIT = 10,
    HTLS_PROTECTION_GOST_MGM_L = 11,
    HTLS_PROTECTION_GOST_MGM_S = 12
}   htls_protection_t;

typedef enum
{
    HTLS_KEY_EXCHANGE_RSA = 0,
    HTLS_KEY_EXCHANGE_ECDHE_RSA = 1,
    HTLS_KEY_EXCHANGE_ECDHE_ECDSA = 2,
    HTLS_KEY_EXCHANGE_TLS13 = 3,
    HTLS_KEY_EXCHANGE_DHE_RSA = 4,
    HTLS_KEY_EXCHANGE_PSK = 5,
    HTLS_KEY_EXCHANGE_ECDHE_PSK = 6,
    HTLS_KEY_EXCHANGE_DHE_PSK = 7,
    HTLS_KEY_EXCHANGE_RSA_PSK = 8,
    HTLS_KEY_EXCHANGE_SRP = 9,
    HTLS_KEY_EXCHANGE_SRP_RSA = 10,
    HTLS_KEY_EXCHANGE_SRP_DSS = 11,
    HTLS_KEY_EXCHANGE_DHE_DSS = 12,
    HTLS_KEY_EXCHANGE_DH_ANON = 13,
    HTLS_KEY_EXCHANGE_ECDH_ANON = 14,
    HTLS_KEY_EXCHANGE_ECDH_ECDSA_STATIC = 15,
    HTLS_KEY_EXCHANGE_ECDH_RSA_STATIC = 16,
    HTLS_KEY_EXCHANGE_DH_RSA_STATIC = 17,
    HTLS_KEY_EXCHANGE_DH_DSS_STATIC = 18,
    HTLS_KEY_EXCHANGE_GOST = 19
}   htls_key_exchange_t;

/* 匿名密钥交换不认证服务端，无法抵御中间人攻击，仅用于兼容性测试。 */
static inline bool htls_key_exchange_is_anonymous(uint8_t key_exchange)
{
    return (key_exchange==HTLS_KEY_EXCHANGE_DH_ANON)
           || (key_exchange==HTLS_KEY_EXCHANGE_ECDH_ANON);
}

/*
 * 静态ECDH：服务端证书包含静态EC公钥，没有ServerKeyExchange/签名。
 * 客户端在ClientKeyExchange中发送临时EC公钥，双方以
 * ECDH(客户端临时私钥, 服务端证书公钥)作为premaster。
 * ECDH_RSA家族同样使用EC证书（与wolfSSL的静态ECDH实现一致）。
 */
static inline bool htls_key_exchange_is_static_ecdh(uint8_t key_exchange)
{
    return (key_exchange==HTLS_KEY_EXCHANGE_ECDH_ECDSA_STATIC)
           || (key_exchange==HTLS_KEY_EXCHANGE_ECDH_RSA_STATIC);
}

static inline bool htls_certificate_type_valid(uint8_t certificate_type)
{
    return (certificate_type==HTLS_CERTIFICATE_TYPE_X509)
           || (certificate_type==HTLS_CERTIFICATE_TYPE_RAW_PUBLIC_KEY);
}

static inline bool htls_certificate_type_list_contains(const uint8_t *types,size_t count,uint8_t certificate_type)
{
    for(size_t i=0; (types!=NULL) && (i<count); i++)
    {
        if(types[i]==certificate_type)
        {
            return true;
        }
    }
    return false;
}

static inline void htls_tls_config_effective_certificate_types(const htls_tls_config_t *config,
        bool for_server_certificate,const uint8_t **types,size_t *count)
{
    static const uint8_t x509_only[1]={HTLS_CERTIFICATE_TYPE_X509};
    static const uint8_t rpk_only[1]={HTLS_CERTIFICATE_TYPE_RAW_PUBLIC_KEY};
    if(for_server_certificate)
    {
        if((config!=NULL) && (config->server_certificate_type_count>0))
        {
            *types=config->server_certificate_types;
            *count=config->server_certificate_type_count;
            return;
        }
        /* 旧raw_public_key开关兼容：仅启用RPK服务器证书。 */
        if((config!=NULL) && config->flags.raw_public_key)
        {
            *types=rpk_only;
            *count=1;
            return;
        }
    }
    else if((config!=NULL) && (config->client_certificate_type_count>0))
    {
        *types=config->client_certificate_types;
        *count=config->client_certificate_type_count;
        return;
    }
    *types=x509_only;
    *count=1;
}

static inline bool htls_key_exchange_is_srp(uint8_t key_exchange)
{
    return (key_exchange==HTLS_KEY_EXCHANGE_SRP)
           || (key_exchange==HTLS_KEY_EXCHANGE_SRP_RSA)
           || (key_exchange==HTLS_KEY_EXCHANGE_SRP_DSS);
}

static inline bool htls_key_exchange_is_static_dh(uint8_t key_exchange)
{
    return (key_exchange==HTLS_KEY_EXCHANGE_DH_RSA_STATIC)
           || (key_exchange==HTLS_KEY_EXCHANGE_DH_DSS_STATIC);
}

/* 证书签名算法分类：静态ECDH_RSA要求EC证书由RSA签名，ECDH_ECDSA要求ECDSA签名。 */
static inline bool htls_certificate_signature_is_rsa(hx509_signature_algorithm_t algorithm)
{
    switch(algorithm)
    {
    case HX509_SIGNATURE_ALGORITHM_RSA_MD5:
    case HX509_SIGNATURE_ALGORITHM_RSA_SHA1:
    case HX509_SIGNATURE_ALGORITHM_RSA_SHA224:
    case HX509_SIGNATURE_ALGORITHM_RSA_SHA256:
    case HX509_SIGNATURE_ALGORITHM_RSA_SHA384:
    case HX509_SIGNATURE_ALGORITHM_RSA_SHA512:
    case HX509_SIGNATURE_ALGORITHM_RSA_SHA512_224:
    case HX509_SIGNATURE_ALGORITHM_RSA_SHA512_256:
    case HX509_SIGNATURE_ALGORITHM_RSA_SHA3_224:
    case HX509_SIGNATURE_ALGORITHM_RSA_SHA3_256:
    case HX509_SIGNATURE_ALGORITHM_RSA_SHA3_384:
    case HX509_SIGNATURE_ALGORITHM_RSA_SHA3_512:
    case HX509_SIGNATURE_ALGORITHM_RSA_SM3:
    case HX509_SIGNATURE_ALGORITHM_RSA_PSS:
        return true;
    default:
        return false;
    }
}

static inline bool htls_certificate_signature_is_ecdsa(hx509_signature_algorithm_t algorithm)
{
    switch(algorithm)
    {
    case HX509_SIGNATURE_ALGORITHM_ECDSA_SHA1:
    case HX509_SIGNATURE_ALGORITHM_ECDSA_SHA224:
    case HX509_SIGNATURE_ALGORITHM_ECDSA_SHA256:
    case HX509_SIGNATURE_ALGORITHM_ECDSA_SHA384:
    case HX509_SIGNATURE_ALGORITHM_ECDSA_SHA512:
    case HX509_SIGNATURE_ALGORITHM_ECDSA_SHA3_224:
    case HX509_SIGNATURE_ALGORITHM_ECDSA_SHA3_256:
    case HX509_SIGNATURE_ALGORITHM_ECDSA_SHA3_384:
    case HX509_SIGNATURE_ALGORITHM_ECDSA_SHA3_512:
        return true;
    default:
        return false;
    }
}

static inline bool htls_certificate_signature_is_gost(hx509_signature_algorithm_t algorithm)
{
    return (algorithm==HX509_SIGNATURE_ALGORITHM_GOST_R3410_2012_256)
           || (algorithm==HX509_SIGNATURE_ALGORITHM_GOST_R3410_2012_512);
}

static inline bool htls_certificate_signature_is_dsa(hx509_signature_algorithm_t algorithm)
{
    switch(algorithm)
    {
    case HX509_SIGNATURE_ALGORITHM_DSA_SHA1:
    case HX509_SIGNATURE_ALGORITHM_DSA_SHA224:
    case HX509_SIGNATURE_ALGORITHM_DSA_SHA256:
    case HX509_SIGNATURE_ALGORITHM_DSA_SHA384:
    case HX509_SIGNATURE_ALGORITHM_DSA_SHA512:
        return true;
    default:
        return false;
    }
}

typedef enum
{
    HTLS_PRF_SHA256 = 0,
    HTLS_PRF_SHA384 = 1,
    HTLS_PRF_TLS10 = 2,
    HTLS_PRF_SM3 = 3,
    HTLS_PRF_GOST = 4
}   htls_prf_hash_t;

/* RFC 9001 4.2：QUIC仅使用TLS1.3 AEAD套件中的AES-GCM与ChaCha20-Poly1305。 */
static inline bool htls_quic_cipher_suite_allowed(uint16_t suite)
{
    return (suite==HTLS_CIPHER_AES_128_GCM_SHA256)
           || (suite==HTLS_CIPHER_AES_256_GCM_SHA384)
           || (suite==HTLS_CIPHER_CHACHA20_POLY1305_SHA256);
}

static inline bool htls_cipher_suite_is_gost_suite(uint16_t suite)
{
    return (suite>=HTLS_CIPHER_GOSTR341112_256_WITH_KUZNYECHIK_CTR_OMAC)
           && (suite<=HTLS_CIPHER_GOSTR341112_256_WITH_MAGMA_MGM_S);
}

typedef struct
{
    uint16_t htls_tls_identifier;
    uint8_t mac_key_length;
    uint8_t enc_key_length;
    uint8_t fixed_iv_length;
    uint8_t tag_length;
    uint8_t prf_hash;
    uint8_t htls_tls_protection;
    uint8_t key_exchange;
    uint8_t mac_hash;
    struct
    {
        unsigned tls13:1;
    } flags;
}   htls_cipher_suite_info_t;

#if !defined(__cplusplus)
/* C++单元测试仅使用内部结构/测试钩子，不需要这些C实现专用静态表。 */
static const htls_cipher_suite_info_t htls_cipher_suite_infos[]=
{
    {HTLS_CIPHER_RSA_RC4_128_MD5,16,16,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_RC4,HTLS_KEY_EXCHANGE_RSA,HTLS_MAC_MD5,{false}},
    {HTLS_CIPHER_RSA_RC4_128_SHA,20,16,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_RC4,HTLS_KEY_EXCHANGE_RSA,HTLS_MAC_SHA1,{false}},
    {HTLS_CIPHER_RSA_3DES_EDE_CBC_SHA,20,24,8,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_RSA,HTLS_MAC_SHA1,{false}},
    {HTLS_CIPHER_RSA_SEED_CBC_SHA,20,16,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_RSA,HTLS_MAC_SHA1,{false}},
    {HTLS_CIPHER_DHE_RSA_SEED_CBC_SHA,20,16,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_DHE_RSA,HTLS_MAC_SHA1,{false}},
    {HTLS_CIPHER_DHE_DSS_SEED_CBC_SHA,20,16,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_DHE_DSS,HTLS_MAC_SHA1,{false}},
    {HTLS_CIPHER_DH_ANON_RC4_128_MD5,16,16,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_RC4,HTLS_KEY_EXCHANGE_DH_ANON,HTLS_MAC_MD5,{false}},
    {HTLS_CIPHER_DH_ANON_3DES_EDE_CBC_SHA,20,24,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_DH_ANON,HTLS_MAC_SHA1,{false}},
    {HTLS_CIPHER_DH_ANON_AES128_CBC_SHA,20,16,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_DH_ANON,HTLS_MAC_SHA1,{false}},
    {HTLS_CIPHER_DH_ANON_AES256_CBC_SHA,20,32,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_DH_ANON,HTLS_MAC_SHA1,{false}},
    {HTLS_CIPHER_DH_ANON_AES128_CBC_SHA256,32,16,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_DH_ANON,HTLS_MAC_SHA256,{false}},
    {HTLS_CIPHER_DH_ANON_AES256_CBC_SHA256,32,32,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_DH_ANON,HTLS_MAC_SHA256,{false}},
    {HTLS_CIPHER_DH_ANON_AES128_GCM_SHA256,0,16,4,16,HTLS_PRF_SHA256,HTLS_PROTECTION_GCM,HTLS_KEY_EXCHANGE_DH_ANON,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_DH_ANON_AES256_GCM_SHA384,0,32,4,16,HTLS_PRF_SHA384,HTLS_PROTECTION_GCM,HTLS_KEY_EXCHANGE_DH_ANON,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_DH_ANON_CAMELLIA_128_CBC_SHA,20,16,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_DH_ANON,HTLS_MAC_SHA1,{false}},
    {HTLS_CIPHER_DH_ANON_CAMELLIA_256_CBC_SHA,20,32,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_DH_ANON,HTLS_MAC_SHA1,{false}},
    {HTLS_CIPHER_DH_ANON_CAMELLIA_128_CBC_SHA256,32,16,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_DH_ANON,HTLS_MAC_SHA256,{false}},
    {HTLS_CIPHER_DH_ANON_CAMELLIA_256_CBC_SHA256,32,32,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_DH_ANON,HTLS_MAC_SHA256,{false}},
    {HTLS_CIPHER_DH_ANON_SEED_CBC_SHA,20,16,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_DH_ANON,HTLS_MAC_SHA1,{false}},
    {HTLS_CIPHER_ECDH_ANON_NULL_SHA,20,0,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_NULL,HTLS_KEY_EXCHANGE_ECDH_ANON,HTLS_MAC_SHA1,{false}},
    {HTLS_CIPHER_ECDH_ANON_RC4_128_SHA,20,16,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_RC4,HTLS_KEY_EXCHANGE_ECDH_ANON,HTLS_MAC_SHA1,{false}},
    {HTLS_CIPHER_ECDH_ANON_3DES_EDE_CBC_SHA,20,24,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_ECDH_ANON,HTLS_MAC_SHA1,{false}},
    {HTLS_CIPHER_ECDH_ANON_AES128_CBC_SHA,20,16,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_ECDH_ANON,HTLS_MAC_SHA1,{false}},
    {HTLS_CIPHER_ECDH_ANON_AES256_CBC_SHA,20,32,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_ECDH_ANON,HTLS_MAC_SHA1,{false}},
    {HTLS_CIPHER_ECDH_ECDSA_NULL_SHA,20,0,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_NULL,HTLS_KEY_EXCHANGE_ECDH_ECDSA_STATIC,HTLS_MAC_SHA1,{false}},
    {HTLS_CIPHER_ECDH_ECDSA_RC4_128_SHA,20,16,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_RC4,HTLS_KEY_EXCHANGE_ECDH_ECDSA_STATIC,HTLS_MAC_SHA1,{false}},
    {HTLS_CIPHER_ECDH_ECDSA_3DES_EDE_CBC_SHA,20,24,8,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_ECDH_ECDSA_STATIC,HTLS_MAC_SHA1,{false}},
    {HTLS_CIPHER_ECDH_ECDSA_AES128_CBC_SHA,20,16,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_ECDH_ECDSA_STATIC,HTLS_MAC_SHA1,{false}},
    {HTLS_CIPHER_ECDH_ECDSA_AES256_CBC_SHA,20,32,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_ECDH_ECDSA_STATIC,HTLS_MAC_SHA1,{false}},
    {HTLS_CIPHER_ECDH_RSA_NULL_SHA,20,0,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_NULL,HTLS_KEY_EXCHANGE_ECDH_RSA_STATIC,HTLS_MAC_SHA1,{false}},
    {HTLS_CIPHER_ECDH_RSA_RC4_128_SHA,20,16,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_RC4,HTLS_KEY_EXCHANGE_ECDH_RSA_STATIC,HTLS_MAC_SHA1,{false}},
    {HTLS_CIPHER_ECDH_RSA_3DES_EDE_CBC_SHA,20,24,8,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_ECDH_RSA_STATIC,HTLS_MAC_SHA1,{false}},
    {HTLS_CIPHER_ECDH_RSA_AES128_CBC_SHA,20,16,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_ECDH_RSA_STATIC,HTLS_MAC_SHA1,{false}},
    {HTLS_CIPHER_ECDH_RSA_AES256_CBC_SHA,20,32,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_ECDH_RSA_STATIC,HTLS_MAC_SHA1,{false}},
    {HTLS_CIPHER_ECDH_ECDSA_AES128_CBC_SHA256,32,16,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_ECDH_ECDSA_STATIC,HTLS_MAC_SHA256,{false}},
    {HTLS_CIPHER_ECDH_ECDSA_AES256_CBC_SHA384,48,32,0,0,HTLS_PRF_SHA384,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_ECDH_ECDSA_STATIC,HTLS_MAC_SHA384,{false}},
    {HTLS_CIPHER_ECDH_RSA_AES128_CBC_SHA256,32,16,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_ECDH_RSA_STATIC,HTLS_MAC_SHA256,{false}},
    {HTLS_CIPHER_ECDH_RSA_AES256_CBC_SHA384,48,32,0,0,HTLS_PRF_SHA384,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_ECDH_RSA_STATIC,HTLS_MAC_SHA384,{false}},
    {HTLS_CIPHER_ECDH_ECDSA_AES128_GCM_SHA256,0,16,4,16,HTLS_PRF_SHA256,HTLS_PROTECTION_GCM,HTLS_KEY_EXCHANGE_ECDH_ECDSA_STATIC,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_ECDH_ECDSA_AES256_GCM_SHA384,0,32,4,16,HTLS_PRF_SHA384,HTLS_PROTECTION_GCM,HTLS_KEY_EXCHANGE_ECDH_ECDSA_STATIC,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_ECDH_RSA_AES128_GCM_SHA256,0,16,4,16,HTLS_PRF_SHA256,HTLS_PROTECTION_GCM,HTLS_KEY_EXCHANGE_ECDH_RSA_STATIC,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_ECDH_RSA_AES256_GCM_SHA384,0,32,4,16,HTLS_PRF_SHA384,HTLS_PROTECTION_GCM,HTLS_KEY_EXCHANGE_ECDH_RSA_STATIC,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_RSA_NULL_MD5,16,0,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_NULL,HTLS_KEY_EXCHANGE_RSA,HTLS_MAC_MD5,{false}},
    {HTLS_CIPHER_RSA_NULL_SHA,20,0,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_NULL,HTLS_KEY_EXCHANGE_RSA,HTLS_MAC_SHA1,{false}},
    {HTLS_CIPHER_RSA_NULL_SHA256,32,0,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_NULL,HTLS_KEY_EXCHANGE_RSA,HTLS_MAC_SHA256,{false}},
    {HTLS_CIPHER_PSK_NULL_SHA,20,0,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_NULL,HTLS_KEY_EXCHANGE_PSK,HTLS_MAC_SHA1,{false}},
    {HTLS_CIPHER_DHE_PSK_NULL_SHA,20,0,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_NULL,HTLS_KEY_EXCHANGE_DHE_PSK,HTLS_MAC_SHA1,{false}},
    {HTLS_CIPHER_RSA_PSK_NULL_SHA,20,0,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_NULL,HTLS_KEY_EXCHANGE_RSA_PSK,HTLS_MAC_SHA1,{false}},
    {HTLS_CIPHER_PSK_NULL_SHA256,32,0,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_NULL,HTLS_KEY_EXCHANGE_PSK,HTLS_MAC_SHA256,{false}},
    {HTLS_CIPHER_PSK_NULL_SHA384,48,0,0,0,HTLS_PRF_SHA384,HTLS_PROTECTION_NULL,HTLS_KEY_EXCHANGE_PSK,HTLS_MAC_SHA384,{false}},
    {HTLS_CIPHER_DHE_PSK_NULL_SHA256,32,0,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_NULL,HTLS_KEY_EXCHANGE_DHE_PSK,HTLS_MAC_SHA256,{false}},
    {HTLS_CIPHER_DHE_PSK_NULL_SHA384,48,0,0,0,HTLS_PRF_SHA384,HTLS_PROTECTION_NULL,HTLS_KEY_EXCHANGE_DHE_PSK,HTLS_MAC_SHA384,{false}},
    {HTLS_CIPHER_RSA_PSK_NULL_SHA256,32,0,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_NULL,HTLS_KEY_EXCHANGE_RSA_PSK,HTLS_MAC_SHA256,{false}},
    {HTLS_CIPHER_RSA_PSK_NULL_SHA384,48,0,0,0,HTLS_PRF_SHA384,HTLS_PROTECTION_NULL,HTLS_KEY_EXCHANGE_RSA_PSK,HTLS_MAC_SHA384,{false}},
    {HTLS_CIPHER_ECDHE_ECDSA_NULL_SHA,20,0,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_NULL,HTLS_KEY_EXCHANGE_ECDHE_ECDSA,HTLS_MAC_SHA1,{false}},
    {HTLS_CIPHER_ECDHE_RSA_NULL_SHA,20,0,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_NULL,HTLS_KEY_EXCHANGE_ECDHE_RSA,HTLS_MAC_SHA1,{false}},
    {HTLS_CIPHER_ECDHE_PSK_NULL_SHA,20,0,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_NULL,HTLS_KEY_EXCHANGE_ECDHE_PSK,HTLS_MAC_SHA1,{false}},
    {HTLS_CIPHER_ECDHE_PSK_NULL_SHA256,32,0,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_NULL,HTLS_KEY_EXCHANGE_ECDHE_PSK,HTLS_MAC_SHA256,{false}},
    {HTLS_CIPHER_ECDHE_PSK_NULL_SHA384,48,0,0,0,HTLS_PRF_SHA384,HTLS_PROTECTION_NULL,HTLS_KEY_EXCHANGE_ECDHE_PSK,HTLS_MAC_SHA384,{false}},
    {HTLS_CIPHER_RSA_IDEA_CBC_SHA,20,16,8,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_RSA,HTLS_MAC_SHA1,{false}},
    {HTLS_CIPHER_DHE_RSA_3DES_EDE_CBC_SHA,20,24,8,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_DHE_RSA,HTLS_MAC_SHA1,{false}},
    {HTLS_CIPHER_DHE_DSS_3DES_EDE_CBC_SHA,20,24,8,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_DHE_DSS,HTLS_MAC_SHA1,{false}},
    {HTLS_CIPHER_DHE_RSA_AES128_SHA,20,16,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_DHE_RSA,HTLS_MAC_SHA1,{false}},
    {HTLS_CIPHER_DHE_DSS_AES128_SHA,20,16,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_DHE_DSS,HTLS_MAC_SHA1,{false}},
    {HTLS_CIPHER_DHE_RSA_AES256_SHA,20,32,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_DHE_RSA,HTLS_MAC_SHA1,{false}},
    {HTLS_CIPHER_DHE_DSS_AES256_SHA,20,32,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_DHE_DSS,HTLS_MAC_SHA1,{false}},
    {HTLS_CIPHER_DHE_RSA_AES128_SHA256,32,16,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_DHE_RSA,HTLS_MAC_SHA256,{false}},
    {HTLS_CIPHER_DHE_DSS_AES128_SHA256,32,16,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_DHE_DSS,HTLS_MAC_SHA256,{false}},
    {HTLS_CIPHER_DHE_RSA_AES256_SHA256,32,32,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_DHE_RSA,HTLS_MAC_SHA256,{false}},
    {HTLS_CIPHER_DHE_DSS_AES256_SHA256,32,32,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_DHE_DSS,HTLS_MAC_SHA256,{false}},
    {HTLS_CIPHER_DHE_RSA_AES128_GCM_SHA256,0,16,4,16,HTLS_PRF_SHA256,HTLS_PROTECTION_GCM,HTLS_KEY_EXCHANGE_DHE_RSA,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_DHE_DSS_AES128_GCM_SHA256,0,16,4,16,HTLS_PRF_SHA256,HTLS_PROTECTION_GCM,HTLS_KEY_EXCHANGE_DHE_DSS,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_DHE_RSA_AES256_GCM_SHA384,0,32,4,16,HTLS_PRF_SHA384,HTLS_PROTECTION_GCM,HTLS_KEY_EXCHANGE_DHE_RSA,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_DHE_DSS_AES256_GCM_SHA384,0,32,4,16,HTLS_PRF_SHA384,HTLS_PROTECTION_GCM,HTLS_KEY_EXCHANGE_DHE_DSS,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_RSA_AES128_GCM_SHA256,0,16,4,16,HTLS_PRF_SHA256,HTLS_PROTECTION_GCM,HTLS_KEY_EXCHANGE_RSA,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_RSA_AES256_GCM_SHA384,0,32,4,16,HTLS_PRF_SHA384,HTLS_PROTECTION_GCM,HTLS_KEY_EXCHANGE_RSA,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_PSK_AES128_GCM_SHA256,0,16,4,16,HTLS_PRF_SHA256,HTLS_PROTECTION_GCM,HTLS_KEY_EXCHANGE_PSK,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_PSK_AES256_GCM_SHA384,0,32,4,16,HTLS_PRF_SHA384,HTLS_PROTECTION_GCM,HTLS_KEY_EXCHANGE_PSK,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_PSK_AES128_CBC_SHA256,32,16,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_PSK,HTLS_MAC_SHA256,{false}},
    {HTLS_CIPHER_PSK_AES256_CBC_SHA384,48,32,0,0,HTLS_PRF_SHA384,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_PSK,HTLS_MAC_SHA384,{false}},
    {HTLS_CIPHER_PSK_AES128_CBC_SHA,20,16,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_PSK,HTLS_MAC_SHA1,{false}},
    {HTLS_CIPHER_PSK_AES256_CBC_SHA,20,32,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_PSK,HTLS_MAC_SHA1,{false}},
    {HTLS_CIPHER_RSA_PSK_AES128_GCM_SHA256,0,16,4,16,HTLS_PRF_SHA256,HTLS_PROTECTION_GCM,HTLS_KEY_EXCHANGE_RSA_PSK,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_RSA_PSK_AES256_GCM_SHA384,0,32,4,16,HTLS_PRF_SHA384,HTLS_PROTECTION_GCM,HTLS_KEY_EXCHANGE_RSA_PSK,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_RSA_PSK_AES128_CBC_SHA256,32,16,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_RSA_PSK,HTLS_MAC_SHA256,{false}},
    {HTLS_CIPHER_RSA_PSK_AES256_CBC_SHA384,48,32,0,0,HTLS_PRF_SHA384,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_RSA_PSK,HTLS_MAC_SHA384,{false}},
    {HTLS_CIPHER_RSA_PSK_AES128_CBC_SHA,20,16,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_RSA_PSK,HTLS_MAC_SHA1,{false}},
    {HTLS_CIPHER_RSA_PSK_AES256_CBC_SHA,20,32,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_RSA_PSK,HTLS_MAC_SHA1,{false}},
    {HTLS_CIPHER_RSA_PSK_RC4_128_SHA,20,16,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_RC4,HTLS_KEY_EXCHANGE_RSA_PSK,HTLS_MAC_SHA1,{false}},
    {HTLS_CIPHER_RSA_PSK_3DES_EDE_CBC_SHA,20,24,8,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_RSA_PSK,HTLS_MAC_SHA1,{false}},
    {HTLS_CIPHER_PSK_RC4_128_SHA,20,16,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_RC4,HTLS_KEY_EXCHANGE_PSK,HTLS_MAC_SHA1,{false}},
    {HTLS_CIPHER_PSK_3DES_EDE_CBC_SHA,20,24,8,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_PSK,HTLS_MAC_SHA1,{false}},
    {HTLS_CIPHER_DHE_PSK_RC4_128_SHA,20,16,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_RC4,HTLS_KEY_EXCHANGE_DHE_PSK,HTLS_MAC_SHA1,{false}},
    {HTLS_CIPHER_DHE_PSK_3DES_EDE_CBC_SHA,20,24,8,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_DHE_PSK,HTLS_MAC_SHA1,{false}},
    {HTLS_CIPHER_ECDHE_PSK_RC4_128_SHA,20,16,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_RC4,HTLS_KEY_EXCHANGE_ECDHE_PSK,HTLS_MAC_SHA1,{false}},
    {HTLS_CIPHER_ECDHE_PSK_3DES_EDE_CBC_SHA,20,24,8,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_ECDHE_PSK,HTLS_MAC_SHA1,{false}},
    {HTLS_CIPHER_DHE_PSK_AES128_GCM_SHA256,0,16,4,16,HTLS_PRF_SHA256,HTLS_PROTECTION_GCM,HTLS_KEY_EXCHANGE_DHE_PSK,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_DHE_PSK_AES256_GCM_SHA384,0,32,4,16,HTLS_PRF_SHA384,HTLS_PROTECTION_GCM,HTLS_KEY_EXCHANGE_DHE_PSK,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_DHE_PSK_AES128_CBC_SHA256,32,16,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_DHE_PSK,HTLS_MAC_SHA256,{false}},
    {HTLS_CIPHER_DHE_PSK_AES256_CBC_SHA384,48,32,0,0,HTLS_PRF_SHA384,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_DHE_PSK,HTLS_MAC_SHA384,{false}},
    {HTLS_CIPHER_DHE_PSK_AES128_CBC_SHA,20,16,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_DHE_PSK,HTLS_MAC_SHA1,{false}},
    {HTLS_CIPHER_DHE_PSK_AES256_CBC_SHA,20,32,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_DHE_PSK,HTLS_MAC_SHA1,{false}},
    {HTLS_CIPHER_ECDHE_PSK_AES128_CBC_SHA,20,16,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_ECDHE_PSK,HTLS_MAC_SHA1,{false}},
    {HTLS_CIPHER_ECDHE_RSA_SM4_CBC_SM3,32,16,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_ECDHE_RSA,HTLS_MAC_SM3,{false}},
    {HTLS_CIPHER_ECDHE_PSK_AES256_CBC_SHA,20,32,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_ECDHE_PSK,HTLS_MAC_SHA1,{false}},
    {HTLS_CIPHER_ECDHE_PSK_AES128_GCM_SHA256,0,16,4,16,HTLS_PRF_SHA256,HTLS_PROTECTION_GCM,HTLS_KEY_EXCHANGE_ECDHE_PSK,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_ECDHE_PSK_AES256_GCM_SHA384,0,32,4,16,HTLS_PRF_SHA384,HTLS_PROTECTION_GCM,HTLS_KEY_EXCHANGE_ECDHE_PSK,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_ECDHE_PSK_AES128_CBC_SHA256,32,16,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_ECDHE_PSK,HTLS_MAC_SHA256,{false}},
    {HTLS_CIPHER_ECDHE_PSK_AES256_CBC_SHA384,48,32,0,0,HTLS_PRF_SHA384,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_ECDHE_PSK,HTLS_MAC_SHA384,{false}},
    {HTLS_CIPHER_ECDHE_PSK_AES128_CCM_SHA256,0,16,4,16,HTLS_PRF_SHA256,HTLS_PROTECTION_CCM,HTLS_KEY_EXCHANGE_ECDHE_PSK,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_ECDHE_PSK_AES128_CCM_8_SHA256,0,16,4,8,HTLS_PRF_SHA256,HTLS_PROTECTION_CCM,HTLS_KEY_EXCHANGE_ECDHE_PSK,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_RSA_AES128_SHA,20,16,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_RSA,HTLS_MAC_SHA1,{false}},
    {HTLS_CIPHER_RSA_AES256_SHA,20,32,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_RSA,HTLS_MAC_SHA1,{false}},
    {HTLS_CIPHER_RSA_AES128_SHA256,32,16,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_RSA,HTLS_MAC_SHA256,{false}},
    {HTLS_CIPHER_RSA_CAMELLIA_128_CBC_SHA,20,16,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_RSA,HTLS_MAC_SHA1,{false}},
    {HTLS_CIPHER_DHE_RSA_CAMELLIA_128_CBC_SHA,20,16,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_DHE_RSA,HTLS_MAC_SHA1,{false}},
    {HTLS_CIPHER_DHE_DSS_CAMELLIA_128_CBC_SHA,20,16,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_DHE_DSS,HTLS_MAC_SHA1,{false}},
    {HTLS_CIPHER_RSA_CAMELLIA_256_CBC_SHA,20,32,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_RSA,HTLS_MAC_SHA1,{false}},
    {HTLS_CIPHER_DHE_RSA_CAMELLIA_256_CBC_SHA,20,32,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_DHE_RSA,HTLS_MAC_SHA1,{false}},
    {HTLS_CIPHER_DHE_DSS_CAMELLIA_256_CBC_SHA,20,32,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_DHE_DSS,HTLS_MAC_SHA1,{false}},
    {HTLS_CIPHER_ECDHE_RSA_CAMELLIA_128_CBC_SHA256,32,16,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_ECDHE_RSA,HTLS_MAC_SHA256,{false}},
    {HTLS_CIPHER_ECDHE_RSA_CAMELLIA_256_CBC_SHA256,48,32,0,0,HTLS_PRF_SHA384,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_ECDHE_RSA,HTLS_MAC_SHA384,{false}},
    {HTLS_CIPHER_ECDHE_ECDSA_CAMELLIA_128_CBC_SHA256,32,16,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_ECDHE_ECDSA,HTLS_MAC_SHA256,{false}},
    {HTLS_CIPHER_ECDHE_ECDSA_CAMELLIA_256_CBC_SHA256,48,32,0,0,HTLS_PRF_SHA384,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_ECDHE_ECDSA,HTLS_MAC_SHA384,{false}},
    {HTLS_CIPHER_ECDHE_ECDSA_ARIA_128_CBC_SHA256,32,16,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_ECDHE_ECDSA,HTLS_MAC_SHA256,{false}},
    {HTLS_CIPHER_ECDHE_ECDSA_ARIA_256_CBC_SHA384,48,32,0,0,HTLS_PRF_SHA384,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_ECDHE_ECDSA,HTLS_MAC_SHA384,{false}},
    {HTLS_CIPHER_ECDHE_RSA_ARIA_128_CBC_SHA256,32,16,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_ECDHE_RSA,HTLS_MAC_SHA256,{false}},
    {HTLS_CIPHER_ECDHE_RSA_ARIA_256_CBC_SHA384,48,32,0,0,HTLS_PRF_SHA384,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_ECDHE_RSA,HTLS_MAC_SHA384,{false}},
    {HTLS_CIPHER_RSA_ARIA_128_CBC_SHA256,32,16,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_RSA,HTLS_MAC_SHA256,{false}},
    {HTLS_CIPHER_RSA_ARIA_256_CBC_SHA384,48,32,0,0,HTLS_PRF_SHA384,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_RSA,HTLS_MAC_SHA384,{false}},
    {HTLS_CIPHER_DHE_RSA_ARIA_128_CBC_SHA256,32,16,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_DHE_RSA,HTLS_MAC_SHA256,{false}},
    {HTLS_CIPHER_DHE_RSA_ARIA_256_CBC_SHA384,48,32,0,0,HTLS_PRF_SHA384,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_DHE_RSA,HTLS_MAC_SHA384,{false}},
    {HTLS_CIPHER_DHE_DSS_ARIA_128_CBC_SHA256,32,16,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_DHE_DSS,HTLS_MAC_SHA256,{false}},
    {HTLS_CIPHER_DHE_DSS_ARIA_256_CBC_SHA384,48,32,0,0,HTLS_PRF_SHA384,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_DHE_DSS,HTLS_MAC_SHA384,{false}},
    {HTLS_CIPHER_DH_ANON_ARIA_128_CBC_SHA256,32,16,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_DH_ANON,HTLS_MAC_SHA256,{false}},
    {HTLS_CIPHER_DH_ANON_ARIA_256_CBC_SHA384,48,32,0,0,HTLS_PRF_SHA384,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_DH_ANON,HTLS_MAC_SHA384,{false}},
    {HTLS_CIPHER_ECDH_ECDSA_ARIA_128_CBC_SHA256,32,16,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_ECDH_ECDSA_STATIC,HTLS_MAC_SHA256,{false}},
    {HTLS_CIPHER_ECDH_ECDSA_ARIA_256_CBC_SHA384,48,32,0,0,HTLS_PRF_SHA384,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_ECDH_ECDSA_STATIC,HTLS_MAC_SHA384,{false}},
    {HTLS_CIPHER_ECDH_RSA_ARIA_128_CBC_SHA256,32,16,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_ECDH_RSA_STATIC,HTLS_MAC_SHA256,{false}},
    {HTLS_CIPHER_ECDH_RSA_ARIA_256_CBC_SHA384,48,32,0,0,HTLS_PRF_SHA384,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_ECDH_RSA_STATIC,HTLS_MAC_SHA384,{false}},
    {HTLS_CIPHER_ECDH_ECDSA_ARIA_128_GCM_SHA256,0,16,4,16,HTLS_PRF_SHA256,HTLS_PROTECTION_GCM,HTLS_KEY_EXCHANGE_ECDH_ECDSA_STATIC,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_ECDH_ECDSA_ARIA_256_GCM_SHA384,0,32,4,16,HTLS_PRF_SHA384,HTLS_PROTECTION_GCM,HTLS_KEY_EXCHANGE_ECDH_ECDSA_STATIC,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_ECDH_RSA_ARIA_128_GCM_SHA256,0,16,4,16,HTLS_PRF_SHA256,HTLS_PROTECTION_GCM,HTLS_KEY_EXCHANGE_ECDH_RSA_STATIC,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_ECDH_RSA_ARIA_256_GCM_SHA384,0,32,4,16,HTLS_PRF_SHA384,HTLS_PROTECTION_GCM,HTLS_KEY_EXCHANGE_ECDH_RSA_STATIC,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_ECDH_ECDSA_CAMELLIA_128_CBC_SHA256,32,16,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_ECDH_ECDSA_STATIC,HTLS_MAC_SHA256,{false}},
    {HTLS_CIPHER_ECDH_ECDSA_CAMELLIA_256_CBC_SHA384,48,32,0,0,HTLS_PRF_SHA384,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_ECDH_ECDSA_STATIC,HTLS_MAC_SHA384,{false}},
    {HTLS_CIPHER_ECDH_RSA_CAMELLIA_128_CBC_SHA256,32,16,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_ECDH_RSA_STATIC,HTLS_MAC_SHA256,{false}},
    {HTLS_CIPHER_ECDH_RSA_CAMELLIA_256_CBC_SHA384,48,32,0,0,HTLS_PRF_SHA384,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_ECDH_RSA_STATIC,HTLS_MAC_SHA384,{false}},
    {HTLS_CIPHER_PSK_ARIA_128_CBC_SHA256,32,16,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_PSK,HTLS_MAC_SHA256,{false}},
    {HTLS_CIPHER_PSK_ARIA_256_CBC_SHA384,48,32,0,0,HTLS_PRF_SHA384,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_PSK,HTLS_MAC_SHA384,{false}},
    {HTLS_CIPHER_DHE_PSK_ARIA_128_CBC_SHA256,32,16,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_DHE_PSK,HTLS_MAC_SHA256,{false}},
    {HTLS_CIPHER_DHE_PSK_ARIA_256_CBC_SHA384,48,32,0,0,HTLS_PRF_SHA384,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_DHE_PSK,HTLS_MAC_SHA384,{false}},
    {HTLS_CIPHER_RSA_PSK_ARIA_128_CBC_SHA256,32,16,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_RSA_PSK,HTLS_MAC_SHA256,{false}},
    {HTLS_CIPHER_RSA_PSK_ARIA_256_CBC_SHA384,48,32,0,0,HTLS_PRF_SHA384,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_RSA_PSK,HTLS_MAC_SHA384,{false}},
    {HTLS_CIPHER_ECDHE_PSK_ARIA_128_CBC_SHA256,32,16,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_ECDHE_PSK,HTLS_MAC_SHA256,{false}},
    {HTLS_CIPHER_ECDHE_PSK_ARIA_256_CBC_SHA384,48,32,0,0,HTLS_PRF_SHA384,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_ECDHE_PSK,HTLS_MAC_SHA384,{false}},
    {HTLS_CIPHER_RSA_AES256_SHA256,32,32,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_RSA,HTLS_MAC_SHA256,{false}},
    {HTLS_CIPHER_ECDHE_RSA_AES128_GCM_SHA256,0,16,4,16,HTLS_PRF_SHA256,HTLS_PROTECTION_GCM,HTLS_KEY_EXCHANGE_ECDHE_RSA,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_ECDHE_RSA_AES256_GCM_SHA384,0,32,4,16,HTLS_PRF_SHA384,HTLS_PROTECTION_GCM,HTLS_KEY_EXCHANGE_ECDHE_RSA,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_ECDHE_RSA_AES128_SHA256,32,16,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_ECDHE_RSA,HTLS_MAC_SHA256,{false}},
    {HTLS_CIPHER_ECDHE_RSA_AES256_SHA384,48,32,0,0,HTLS_PRF_SHA384,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_ECDHE_RSA,HTLS_MAC_SHA384,{false}},
    {HTLS_CIPHER_ECDHE_RSA_CHACHA20_POLY1305_SHA256,0,32,12,16,HTLS_PRF_SHA256,HTLS_PROTECTION_CHACHA20_POLY1305,HTLS_KEY_EXCHANGE_ECDHE_RSA,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_DHE_RSA_CHACHA20_POLY1305_SHA256,0,32,12,16,HTLS_PRF_SHA256,HTLS_PROTECTION_CHACHA20_POLY1305,HTLS_KEY_EXCHANGE_DHE_RSA,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_PSK_CHACHA20_POLY1305_SHA256,0,32,12,16,HTLS_PRF_SHA256,HTLS_PROTECTION_CHACHA20_POLY1305,HTLS_KEY_EXCHANGE_PSK,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_ECDHE_PSK_CHACHA20_POLY1305_SHA256,0,32,12,16,HTLS_PRF_SHA256,HTLS_PROTECTION_CHACHA20_POLY1305,HTLS_KEY_EXCHANGE_ECDHE_PSK,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_DHE_PSK_CHACHA20_POLY1305_SHA256,0,32,12,16,HTLS_PRF_SHA256,HTLS_PROTECTION_CHACHA20_POLY1305,HTLS_KEY_EXCHANGE_DHE_PSK,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_RSA_PSK_CHACHA20_POLY1305_SHA256,0,32,12,16,HTLS_PRF_SHA256,HTLS_PROTECTION_CHACHA20_POLY1305,HTLS_KEY_EXCHANGE_RSA_PSK,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_SRP_SHA_3DES_EDE_CBC_SHA,20,24,8,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_SRP,HTLS_MAC_SHA1,{false}},
    {HTLS_CIPHER_SRP_SHA_RSA_3DES_EDE_CBC_SHA,20,24,8,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_SRP_RSA,HTLS_MAC_SHA1,{false}},
    {HTLS_CIPHER_SRP_SHA_DSS_3DES_EDE_CBC_SHA,20,24,8,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_SRP_DSS,HTLS_MAC_SHA1,{false}},
    {HTLS_CIPHER_SRP_SHA_AES128_CBC_SHA,20,16,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_SRP,HTLS_MAC_SHA1,{false}},
    {HTLS_CIPHER_SRP_SHA_RSA_AES128_CBC_SHA,20,16,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_SRP_RSA,HTLS_MAC_SHA1,{false}},
    {HTLS_CIPHER_SRP_SHA_DSS_AES128_CBC_SHA,20,16,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_SRP_DSS,HTLS_MAC_SHA1,{false}},
    {HTLS_CIPHER_SRP_SHA_AES256_CBC_SHA,20,32,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_SRP,HTLS_MAC_SHA1,{false}},
    {HTLS_CIPHER_SRP_SHA_RSA_AES256_CBC_SHA,20,32,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_SRP_RSA,HTLS_MAC_SHA1,{false}},
    {HTLS_CIPHER_SRP_SHA_DSS_AES256_CBC_SHA,20,32,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_SRP_DSS,HTLS_MAC_SHA1,{false}},
    {HTLS_CIPHER_ECDHE_RSA_RC4_128_SHA,20,16,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_RC4,HTLS_KEY_EXCHANGE_ECDHE_RSA,HTLS_MAC_SHA1,{false}},
    {HTLS_CIPHER_ECDHE_RSA_3DES_EDE_CBC_SHA,20,24,8,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_ECDHE_RSA,HTLS_MAC_SHA1,{false}},
    {HTLS_CIPHER_ECDHE_RSA_AES128_CBC_SHA,20,16,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_ECDHE_RSA,HTLS_MAC_SHA1,{false}},
    {HTLS_CIPHER_ECDHE_RSA_AES256_CBC_SHA,20,32,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_ECDHE_RSA,HTLS_MAC_SHA1,{false}},
    {HTLS_CIPHER_ECDHE_ECDSA_AES128_GCM_SHA256,0,16,4,16,HTLS_PRF_SHA256,HTLS_PROTECTION_GCM,HTLS_KEY_EXCHANGE_ECDHE_ECDSA,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_ECDHE_ECDSA_AES256_GCM_SHA384,0,32,4,16,HTLS_PRF_SHA384,HTLS_PROTECTION_GCM,HTLS_KEY_EXCHANGE_ECDHE_ECDSA,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_ECDHE_ECDSA_AES128_SHA256,32,16,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_ECDHE_ECDSA,HTLS_MAC_SHA256,{false}},
    {HTLS_CIPHER_ECDHE_ECDSA_AES256_SHA384,48,32,0,0,HTLS_PRF_SHA384,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_ECDHE_ECDSA,HTLS_MAC_SHA384,{false}},
    {HTLS_CIPHER_ECDHE_ECDSA_CHACHA20_POLY1305_SHA256,0,32,12,16,HTLS_PRF_SHA256,HTLS_PROTECTION_CHACHA20_POLY1305,HTLS_KEY_EXCHANGE_ECDHE_ECDSA,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_ECDHE_ECDSA_RC4_128_SHA,20,16,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_RC4,HTLS_KEY_EXCHANGE_ECDHE_ECDSA,HTLS_MAC_SHA1,{false}},
    {HTLS_CIPHER_ECDHE_ECDSA_3DES_EDE_CBC_SHA,20,24,8,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_ECDHE_ECDSA,HTLS_MAC_SHA1,{false}},
    {HTLS_CIPHER_ECDHE_ECDSA_AES128_CBC_SHA,20,16,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_ECDHE_ECDSA,HTLS_MAC_SHA1,{false}},
    {HTLS_CIPHER_ECDHE_ECDSA_AES256_CBC_SHA,20,32,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_ECDHE_ECDSA,HTLS_MAC_SHA1,{false}},
    {HTLS_CIPHER_RSA_AES128_CCM,0,16,4,16,HTLS_PRF_SHA256,HTLS_PROTECTION_CCM,HTLS_KEY_EXCHANGE_RSA,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_RSA_AES256_CCM,0,32,4,16,HTLS_PRF_SHA256,HTLS_PROTECTION_CCM,HTLS_KEY_EXCHANGE_RSA,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_ECDHE_ECDSA_AES128_CCM,0,16,4,16,HTLS_PRF_SHA256,HTLS_PROTECTION_CCM,HTLS_KEY_EXCHANGE_ECDHE_ECDSA,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_ECDHE_ECDSA_AES256_CCM,0,32,4,16,HTLS_PRF_SHA256,HTLS_PROTECTION_CCM,HTLS_KEY_EXCHANGE_ECDHE_ECDSA,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_ECDHE_RSA_AES128_CCM,0,16,4,16,HTLS_PRF_SHA256,HTLS_PROTECTION_CCM,HTLS_KEY_EXCHANGE_ECDHE_RSA,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_ECDHE_RSA_AES256_CCM,0,32,4,16,HTLS_PRF_SHA256,HTLS_PROTECTION_CCM,HTLS_KEY_EXCHANGE_ECDHE_RSA,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_DHE_RSA_AES128_CCM,0,16,4,16,HTLS_PRF_SHA256,HTLS_PROTECTION_CCM,HTLS_KEY_EXCHANGE_DHE_RSA,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_DHE_RSA_AES256_CCM,0,32,4,16,HTLS_PRF_SHA256,HTLS_PROTECTION_CCM,HTLS_KEY_EXCHANGE_DHE_RSA,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_RSA_AES128_CCM_8,0,16,4,8,HTLS_PRF_SHA256,HTLS_PROTECTION_CCM,HTLS_KEY_EXCHANGE_RSA,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_RSA_AES256_CCM_8,0,32,4,8,HTLS_PRF_SHA256,HTLS_PROTECTION_CCM,HTLS_KEY_EXCHANGE_RSA,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_DHE_RSA_AES128_CCM_8,0,16,4,8,HTLS_PRF_SHA256,HTLS_PROTECTION_CCM,HTLS_KEY_EXCHANGE_DHE_RSA,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_DHE_RSA_AES256_CCM_8,0,32,4,8,HTLS_PRF_SHA256,HTLS_PROTECTION_CCM,HTLS_KEY_EXCHANGE_DHE_RSA,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_PSK_AES128_CCM,0,16,4,16,HTLS_PRF_SHA256,HTLS_PROTECTION_CCM,HTLS_KEY_EXCHANGE_PSK,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_PSK_AES256_CCM,0,32,4,16,HTLS_PRF_SHA256,HTLS_PROTECTION_CCM,HTLS_KEY_EXCHANGE_PSK,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_DHE_PSK_AES128_CCM,0,16,4,16,HTLS_PRF_SHA256,HTLS_PROTECTION_CCM,HTLS_KEY_EXCHANGE_DHE_PSK,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_DHE_PSK_AES256_CCM,0,32,4,16,HTLS_PRF_SHA256,HTLS_PROTECTION_CCM,HTLS_KEY_EXCHANGE_DHE_PSK,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_PSK_AES128_CCM_8,0,16,4,8,HTLS_PRF_SHA256,HTLS_PROTECTION_CCM,HTLS_KEY_EXCHANGE_PSK,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_PSK_AES256_CCM_8,0,32,4,8,HTLS_PRF_SHA256,HTLS_PROTECTION_CCM,HTLS_KEY_EXCHANGE_PSK,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_PSK_DHE_AES128_CCM_8,0,16,4,8,HTLS_PRF_SHA256,HTLS_PROTECTION_CCM,HTLS_KEY_EXCHANGE_DHE_PSK,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_PSK_DHE_AES256_CCM_8,0,32,4,8,HTLS_PRF_SHA256,HTLS_PROTECTION_CCM,HTLS_KEY_EXCHANGE_DHE_PSK,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_ECDHE_ECDSA_AES128_CCM_8,0,16,4,8,HTLS_PRF_SHA256,HTLS_PROTECTION_CCM,HTLS_KEY_EXCHANGE_ECDHE_ECDSA,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_ECDHE_ECDSA_AES256_CCM_8,0,32,4,8,HTLS_PRF_SHA256,HTLS_PROTECTION_CCM,HTLS_KEY_EXCHANGE_ECDHE_ECDSA,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_DHE_RSA_ARIA_128_GCM_SHA256,0,16,4,16,HTLS_PRF_SHA256,HTLS_PROTECTION_GCM,HTLS_KEY_EXCHANGE_DHE_RSA,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_DHE_DSS_ARIA_128_GCM_SHA256,0,16,4,16,HTLS_PRF_SHA256,HTLS_PROTECTION_GCM,HTLS_KEY_EXCHANGE_DHE_DSS,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_DHE_RSA_ARIA_256_GCM_SHA384,0,32,4,16,HTLS_PRF_SHA384,HTLS_PROTECTION_GCM,HTLS_KEY_EXCHANGE_DHE_RSA,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_DHE_DSS_ARIA_256_GCM_SHA384,0,32,4,16,HTLS_PRF_SHA384,HTLS_PROTECTION_GCM,HTLS_KEY_EXCHANGE_DHE_DSS,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_RSA_ARIA_128_GCM_SHA256,0,16,4,16,HTLS_PRF_SHA256,HTLS_PROTECTION_GCM,HTLS_KEY_EXCHANGE_RSA,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_RSA_ARIA_256_GCM_SHA384,0,32,4,16,HTLS_PRF_SHA384,HTLS_PROTECTION_GCM,HTLS_KEY_EXCHANGE_RSA,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_ECDHE_ECDSA_ARIA_128_GCM_SHA256,0,16,4,16,HTLS_PRF_SHA256,HTLS_PROTECTION_GCM,HTLS_KEY_EXCHANGE_ECDHE_ECDSA,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_ECDHE_ECDSA_ARIA_256_GCM_SHA384,0,32,4,16,HTLS_PRF_SHA384,HTLS_PROTECTION_GCM,HTLS_KEY_EXCHANGE_ECDHE_ECDSA,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_ECDHE_RSA_ARIA_128_GCM_SHA256,0,16,4,16,HTLS_PRF_SHA256,HTLS_PROTECTION_GCM,HTLS_KEY_EXCHANGE_ECDHE_RSA,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_ECDHE_RSA_ARIA_256_GCM_SHA384,0,32,4,16,HTLS_PRF_SHA384,HTLS_PROTECTION_GCM,HTLS_KEY_EXCHANGE_ECDHE_RSA,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_PSK_ARIA_128_GCM_SHA256,0,16,4,16,HTLS_PRF_SHA256,HTLS_PROTECTION_GCM,HTLS_KEY_EXCHANGE_PSK,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_PSK_ARIA_256_GCM_SHA384,0,32,4,16,HTLS_PRF_SHA384,HTLS_PROTECTION_GCM,HTLS_KEY_EXCHANGE_PSK,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_DHE_PSK_ARIA_128_GCM_SHA256,0,16,4,16,HTLS_PRF_SHA256,HTLS_PROTECTION_GCM,HTLS_KEY_EXCHANGE_DHE_PSK,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_DHE_PSK_ARIA_256_GCM_SHA384,0,32,4,16,HTLS_PRF_SHA384,HTLS_PROTECTION_GCM,HTLS_KEY_EXCHANGE_DHE_PSK,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_RSA_PSK_ARIA_128_GCM_SHA256,0,16,4,16,HTLS_PRF_SHA256,HTLS_PROTECTION_GCM,HTLS_KEY_EXCHANGE_RSA_PSK,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_RSA_PSK_ARIA_256_GCM_SHA384,0,32,4,16,HTLS_PRF_SHA384,HTLS_PROTECTION_GCM,HTLS_KEY_EXCHANGE_RSA_PSK,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_RSA_CAMELLIA_128_GCM_SHA256,0,16,4,16,HTLS_PRF_SHA256,HTLS_PROTECTION_GCM,HTLS_KEY_EXCHANGE_RSA,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_RSA_CAMELLIA_256_GCM_SHA384,0,32,4,16,HTLS_PRF_SHA384,HTLS_PROTECTION_GCM,HTLS_KEY_EXCHANGE_RSA,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_DHE_RSA_CAMELLIA_128_GCM_SHA256,0,16,4,16,HTLS_PRF_SHA256,HTLS_PROTECTION_GCM,HTLS_KEY_EXCHANGE_DHE_RSA,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_DHE_RSA_CAMELLIA_256_GCM_SHA384,0,32,4,16,HTLS_PRF_SHA384,HTLS_PROTECTION_GCM,HTLS_KEY_EXCHANGE_DHE_RSA,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_DHE_DSS_CAMELLIA_128_GCM_SHA256,0,16,4,16,HTLS_PRF_SHA256,HTLS_PROTECTION_GCM,HTLS_KEY_EXCHANGE_DHE_DSS,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_DHE_DSS_CAMELLIA_256_GCM_SHA384,0,32,4,16,HTLS_PRF_SHA384,HTLS_PROTECTION_GCM,HTLS_KEY_EXCHANGE_DHE_DSS,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_DH_ANON_CAMELLIA_128_GCM_SHA256,0,16,4,16,HTLS_PRF_SHA256,HTLS_PROTECTION_GCM,HTLS_KEY_EXCHANGE_DH_ANON,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_DH_ANON_CAMELLIA_256_GCM_SHA384,0,32,4,16,HTLS_PRF_SHA384,HTLS_PROTECTION_GCM,HTLS_KEY_EXCHANGE_DH_ANON,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_ECDHE_ECDSA_CAMELLIA_128_GCM_SHA256,0,16,4,16,HTLS_PRF_SHA256,HTLS_PROTECTION_GCM,HTLS_KEY_EXCHANGE_ECDHE_ECDSA,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_ECDHE_ECDSA_CAMELLIA_256_GCM_SHA384,0,32,4,16,HTLS_PRF_SHA384,HTLS_PROTECTION_GCM,HTLS_KEY_EXCHANGE_ECDHE_ECDSA,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_ECDH_ECDSA_CAMELLIA_128_GCM_SHA256,0,16,4,16,HTLS_PRF_SHA256,HTLS_PROTECTION_GCM,HTLS_KEY_EXCHANGE_ECDH_ECDSA_STATIC,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_ECDH_ECDSA_CAMELLIA_256_GCM_SHA384,0,32,4,16,HTLS_PRF_SHA384,HTLS_PROTECTION_GCM,HTLS_KEY_EXCHANGE_ECDH_ECDSA_STATIC,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_ECDHE_RSA_CAMELLIA_128_GCM_SHA256,0,16,4,16,HTLS_PRF_SHA256,HTLS_PROTECTION_GCM,HTLS_KEY_EXCHANGE_ECDHE_RSA,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_ECDHE_RSA_CAMELLIA_256_GCM_SHA384,0,32,4,16,HTLS_PRF_SHA384,HTLS_PROTECTION_GCM,HTLS_KEY_EXCHANGE_ECDHE_RSA,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_ECDH_RSA_CAMELLIA_128_GCM_SHA256,0,16,4,16,HTLS_PRF_SHA256,HTLS_PROTECTION_GCM,HTLS_KEY_EXCHANGE_ECDH_RSA_STATIC,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_ECDH_RSA_CAMELLIA_256_GCM_SHA384,0,32,4,16,HTLS_PRF_SHA384,HTLS_PROTECTION_GCM,HTLS_KEY_EXCHANGE_ECDH_RSA_STATIC,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_PSK_CAMELLIA_128_GCM_SHA256,0,16,4,16,HTLS_PRF_SHA256,HTLS_PROTECTION_GCM,HTLS_KEY_EXCHANGE_PSK,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_PSK_CAMELLIA_256_GCM_SHA384,0,32,4,16,HTLS_PRF_SHA384,HTLS_PROTECTION_GCM,HTLS_KEY_EXCHANGE_PSK,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_DHE_PSK_CAMELLIA_128_GCM_SHA256,0,16,4,16,HTLS_PRF_SHA256,HTLS_PROTECTION_GCM,HTLS_KEY_EXCHANGE_DHE_PSK,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_DHE_PSK_CAMELLIA_256_GCM_SHA384,0,32,4,16,HTLS_PRF_SHA384,HTLS_PROTECTION_GCM,HTLS_KEY_EXCHANGE_DHE_PSK,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_RSA_PSK_CAMELLIA_128_GCM_SHA256,0,16,4,16,HTLS_PRF_SHA256,HTLS_PROTECTION_GCM,HTLS_KEY_EXCHANGE_RSA_PSK,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_RSA_PSK_CAMELLIA_256_GCM_SHA384,0,32,4,16,HTLS_PRF_SHA384,HTLS_PROTECTION_GCM,HTLS_KEY_EXCHANGE_RSA_PSK,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_RSA_CAMELLIA_128_CBC_SHA256,32,16,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_RSA,HTLS_MAC_SHA256,{false}},
    {HTLS_CIPHER_DHE_RSA_CAMELLIA_128_CBC_SHA256,32,16,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_DHE_RSA,HTLS_MAC_SHA256,{false}},
    {HTLS_CIPHER_DHE_DSS_CAMELLIA_128_CBC_SHA256,32,16,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_DHE_DSS,HTLS_MAC_SHA256,{false}},
    {HTLS_CIPHER_RSA_CAMELLIA_256_CBC_SHA256,32,32,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_RSA,HTLS_MAC_SHA256,{false}},
    {HTLS_CIPHER_DHE_RSA_CAMELLIA_256_CBC_SHA256,32,32,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_DHE_RSA,HTLS_MAC_SHA256,{false}},
    {HTLS_CIPHER_DHE_DSS_CAMELLIA_256_CBC_SHA256,32,32,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_DHE_DSS,HTLS_MAC_SHA256,{false}},
    {HTLS_CIPHER_PSK_CAMELLIA_128_CBC_SHA256,32,16,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_PSK,HTLS_MAC_SHA256,{false}},
    {HTLS_CIPHER_PSK_CAMELLIA_256_CBC_SHA384,48,32,0,0,HTLS_PRF_SHA384,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_PSK,HTLS_MAC_SHA384,{false}},
    {HTLS_CIPHER_DHE_PSK_CAMELLIA_128_CBC_SHA256,32,16,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_DHE_PSK,HTLS_MAC_SHA256,{false}},
    {HTLS_CIPHER_DHE_PSK_CAMELLIA_256_CBC_SHA384,48,32,0,0,HTLS_PRF_SHA384,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_DHE_PSK,HTLS_MAC_SHA384,{false}},
    {HTLS_CIPHER_RSA_PSK_CAMELLIA_128_CBC_SHA256,32,16,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_RSA_PSK,HTLS_MAC_SHA256,{false}},
    {HTLS_CIPHER_RSA_PSK_CAMELLIA_256_CBC_SHA384,48,32,0,0,HTLS_PRF_SHA384,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_RSA_PSK,HTLS_MAC_SHA384,{false}},
    {HTLS_CIPHER_ECDHE_PSK_CAMELLIA_128_CBC_SHA256,32,16,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_ECDHE_PSK,HTLS_MAC_SHA256,{false}},
    {HTLS_CIPHER_ECDHE_PSK_CAMELLIA_256_CBC_SHA384,48,32,0,0,HTLS_PRF_SHA384,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_ECDHE_PSK,HTLS_MAC_SHA384,{false}},
    /* 静态DH TLS1.2套件（DH-RSA/DH-DSS证书公钥携带静态DH参数）。 */
    {HTLS_CIPHER_DH_DSS_AES128_SHA,20,16,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_DH_DSS_STATIC,HTLS_MAC_SHA1,{false}},
    {HTLS_CIPHER_DH_RSA_AES128_SHA,20,16,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_DH_RSA_STATIC,HTLS_MAC_SHA1,{false}},
    {HTLS_CIPHER_DH_DSS_AES256_SHA,20,32,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_DH_DSS_STATIC,HTLS_MAC_SHA1,{false}},
    {HTLS_CIPHER_DH_RSA_AES256_SHA,20,32,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_DH_RSA_STATIC,HTLS_MAC_SHA1,{false}},
    {HTLS_CIPHER_DH_DSS_AES128_SHA256,32,16,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_DH_DSS_STATIC,HTLS_MAC_SHA256,{false}},
    {HTLS_CIPHER_DH_RSA_AES128_SHA256,32,16,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_DH_RSA_STATIC,HTLS_MAC_SHA256,{false}},
    {HTLS_CIPHER_DH_DSS_AES256_SHA256,32,32,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_DH_DSS_STATIC,HTLS_MAC_SHA256,{false}},
    {HTLS_CIPHER_DH_RSA_AES256_SHA256,32,32,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_DH_RSA_STATIC,HTLS_MAC_SHA256,{false}},
    {HTLS_CIPHER_DH_DSS_CAMELLIA_128_CBC_SHA,20,16,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_DH_DSS_STATIC,HTLS_MAC_SHA1,{false}},
    {HTLS_CIPHER_DH_RSA_CAMELLIA_128_CBC_SHA,20,16,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_DH_RSA_STATIC,HTLS_MAC_SHA1,{false}},
    {HTLS_CIPHER_DH_DSS_CAMELLIA_256_CBC_SHA,20,32,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_DH_DSS_STATIC,HTLS_MAC_SHA1,{false}},
    {HTLS_CIPHER_DH_RSA_CAMELLIA_256_CBC_SHA,20,32,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_DH_RSA_STATIC,HTLS_MAC_SHA1,{false}},
    {HTLS_CIPHER_DH_DSS_SEED_CBC_SHA,20,16,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_DH_DSS_STATIC,HTLS_MAC_SHA1,{false}},
    {HTLS_CIPHER_DH_RSA_SEED_CBC_SHA,20,16,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_DH_RSA_STATIC,HTLS_MAC_SHA1,{false}},
    {HTLS_CIPHER_DH_RSA_AES128_GCM_SHA256,0,16,4,16,HTLS_PRF_SHA256,HTLS_PROTECTION_GCM,HTLS_KEY_EXCHANGE_DH_RSA_STATIC,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_DH_RSA_AES256_GCM_SHA384,0,32,4,16,HTLS_PRF_SHA384,HTLS_PROTECTION_GCM,HTLS_KEY_EXCHANGE_DH_RSA_STATIC,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_DH_DSS_AES128_GCM_SHA256,0,16,4,16,HTLS_PRF_SHA256,HTLS_PROTECTION_GCM,HTLS_KEY_EXCHANGE_DH_DSS_STATIC,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_DH_DSS_AES256_GCM_SHA384,0,32,4,16,HTLS_PRF_SHA384,HTLS_PROTECTION_GCM,HTLS_KEY_EXCHANGE_DH_DSS_STATIC,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_DH_DSS_CAMELLIA_128_CBC_SHA256,32,16,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_DH_DSS_STATIC,HTLS_MAC_SHA256,{false}},
    {HTLS_CIPHER_DH_RSA_CAMELLIA_128_CBC_SHA256,32,16,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_DH_RSA_STATIC,HTLS_MAC_SHA256,{false}},
    {HTLS_CIPHER_DH_DSS_CAMELLIA_256_CBC_SHA256,32,32,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_DH_DSS_STATIC,HTLS_MAC_SHA256,{false}},
    {HTLS_CIPHER_DH_RSA_CAMELLIA_256_CBC_SHA256,32,32,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_DH_RSA_STATIC,HTLS_MAC_SHA256,{false}},
    {HTLS_CIPHER_DH_DSS_ARIA_128_CBC_SHA256,32,16,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_DH_DSS_STATIC,HTLS_MAC_SHA256,{false}},
    {HTLS_CIPHER_DH_DSS_ARIA_256_CBC_SHA384,48,32,0,0,HTLS_PRF_SHA384,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_DH_DSS_STATIC,HTLS_MAC_SHA384,{false}},
    {HTLS_CIPHER_DH_RSA_ARIA_128_CBC_SHA256,32,16,0,0,HTLS_PRF_SHA256,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_DH_RSA_STATIC,HTLS_MAC_SHA256,{false}},
    {HTLS_CIPHER_DH_RSA_ARIA_256_CBC_SHA384,48,32,0,0,HTLS_PRF_SHA384,HTLS_PROTECTION_CBC,HTLS_KEY_EXCHANGE_DH_RSA_STATIC,HTLS_MAC_SHA384,{false}},
    {HTLS_CIPHER_DH_RSA_ARIA_128_GCM_SHA256,0,16,4,16,HTLS_PRF_SHA256,HTLS_PROTECTION_GCM,HTLS_KEY_EXCHANGE_DH_RSA_STATIC,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_DH_RSA_ARIA_256_GCM_SHA384,0,32,4,16,HTLS_PRF_SHA384,HTLS_PROTECTION_GCM,HTLS_KEY_EXCHANGE_DH_RSA_STATIC,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_DH_DSS_ARIA_128_GCM_SHA256,0,16,4,16,HTLS_PRF_SHA256,HTLS_PROTECTION_GCM,HTLS_KEY_EXCHANGE_DH_DSS_STATIC,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_DH_DSS_ARIA_256_GCM_SHA384,0,32,4,16,HTLS_PRF_SHA384,HTLS_PROTECTION_GCM,HTLS_KEY_EXCHANGE_DH_DSS_STATIC,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_DH_RSA_CAMELLIA_128_GCM_SHA256,0,16,4,16,HTLS_PRF_SHA256,HTLS_PROTECTION_GCM,HTLS_KEY_EXCHANGE_DH_RSA_STATIC,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_DH_RSA_CAMELLIA_256_GCM_SHA384,0,32,4,16,HTLS_PRF_SHA384,HTLS_PROTECTION_GCM,HTLS_KEY_EXCHANGE_DH_RSA_STATIC,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_DH_DSS_CAMELLIA_128_GCM_SHA256,0,16,4,16,HTLS_PRF_SHA256,HTLS_PROTECTION_GCM,HTLS_KEY_EXCHANGE_DH_DSS_STATIC,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_DH_DSS_CAMELLIA_256_GCM_SHA384,0,32,4,16,HTLS_PRF_SHA384,HTLS_PROTECTION_GCM,HTLS_KEY_EXCHANGE_DH_DSS_STATIC,HTLS_MAC_NONE,{false}},
    {HTLS_CIPHER_SM4_GCM_SM3,0,16,12,16,HTLS_PRF_SM3,HTLS_PROTECTION_SM4_GCM,HTLS_KEY_EXCHANGE_TLS13,HTLS_MAC_NONE,{true}},
    {HTLS_CIPHER_SM4_CCM_SM3,0,16,12,16,HTLS_PRF_SM3,HTLS_PROTECTION_SM4_CCM,HTLS_KEY_EXCHANGE_TLS13,HTLS_MAC_NONE,{true}},
    {HTLS_CIPHER_AES_128_GCM_SHA256,0,16,12,16,HTLS_PRF_SHA256,HTLS_PROTECTION_GCM,HTLS_KEY_EXCHANGE_TLS13,HTLS_MAC_NONE,{true}},
    {HTLS_CIPHER_AES_256_GCM_SHA384,0,32,12,16,HTLS_PRF_SHA384,HTLS_PROTECTION_GCM,HTLS_KEY_EXCHANGE_TLS13,HTLS_MAC_NONE,{true}},
    {HTLS_CIPHER_CHACHA20_POLY1305_SHA256,0,32,12,16,HTLS_PRF_SHA256,HTLS_PROTECTION_CHACHA20_POLY1305,HTLS_KEY_EXCHANGE_TLS13,HTLS_MAC_NONE,{true}},
    {HTLS_CIPHER_AES_128_CCM_SHA256,0,16,12,16,HTLS_PRF_SHA256,HTLS_PROTECTION_CCM,HTLS_KEY_EXCHANGE_TLS13,HTLS_MAC_NONE,{true}},
    {HTLS_CIPHER_AES_128_CCM_8_SHA256,0,16,12,8,HTLS_PRF_SHA256,HTLS_PROTECTION_CCM,HTLS_KEY_EXCHANGE_TLS13,HTLS_MAC_NONE,{true}},
    /*
     * TLS1.3仅完整性保护（OpenSSL TLS_SHA256_SHA256/TLS_SHA384_SHA384）：
     * key/IV/tag长度均等于摘要长度，key schedule仍使用套件摘要。
     * 与OpenSSL一致，该类套件默认不启用，需通过cipher_suites显式配置。
     */
    {HTLS_CIPHER_TLS_SHA256_SHA256,0,32,32,32,HTLS_PRF_SHA256,HTLS_PROTECTION_INTEGRITY_ONLY,HTLS_KEY_EXCHANGE_TLS13,HTLS_MAC_NONE,{true}},
    {HTLS_CIPHER_TLS_SHA384_SHA384,0,48,48,48,HTLS_PRF_SHA384,HTLS_PROTECTION_INTEGRITY_ONLY,HTLS_KEY_EXCHANGE_TLS13,HTLS_MAC_NONE,{true}},
    /* GOST套件仅支持TLS1.2/1.3且默认不启用，需显式配置cipher_suites。 */
    {HTLS_CIPHER_GOSTR341112_256_WITH_KUZNYECHIK_CTR_OMAC,32,32,8,16,HTLS_PRF_GOST,HTLS_PROTECTION_GOST_CTR_OMAC,HTLS_KEY_EXCHANGE_GOST,HTLS_MAC_GOST,{false}},
    {HTLS_CIPHER_GOSTR341112_256_WITH_MAGMA_CTR_OMAC,32,32,4,8,HTLS_PRF_GOST,HTLS_PROTECTION_GOST_CTR_OMAC,HTLS_KEY_EXCHANGE_GOST,HTLS_MAC_GOST,{false}},
    {HTLS_CIPHER_GOSTR341112_256_WITH_28147_CNT_IMIT,32,32,8,4,HTLS_PRF_GOST,HTLS_PROTECTION_GOST_CNT_IMIT,HTLS_KEY_EXCHANGE_GOST,HTLS_MAC_GOST,{false}},
    {HTLS_CIPHER_GOSTR341112_256_WITH_KUZNYECHIK_MGM_L,0,32,16,16,HTLS_PRF_GOST,HTLS_PROTECTION_GOST_MGM_L,HTLS_KEY_EXCHANGE_TLS13,HTLS_MAC_NONE,{true}},
    {HTLS_CIPHER_GOSTR341112_256_WITH_MAGMA_MGM_L,0,32,8,8,HTLS_PRF_GOST,HTLS_PROTECTION_GOST_MGM_L,HTLS_KEY_EXCHANGE_TLS13,HTLS_MAC_NONE,{true}},
    {HTLS_CIPHER_GOSTR341112_256_WITH_KUZNYECHIK_MGM_S,0,32,16,16,HTLS_PRF_GOST,HTLS_PROTECTION_GOST_MGM_S,HTLS_KEY_EXCHANGE_TLS13,HTLS_MAC_NONE,{true}},
    {HTLS_CIPHER_GOSTR341112_256_WITH_MAGMA_MGM_S,0,32,8,8,HTLS_PRF_GOST,HTLS_PROTECTION_GOST_MGM_S,HTLS_KEY_EXCHANGE_TLS13,HTLS_MAC_NONE,{true}}
};

/*
 * 默认仅启用AES-GCM与ChaCha20-Poly1305（与OpenSSL默认TLS1.3套件一致）。
 * CCM/CCM_8仍受支持，但需要调用方显式配置；CCM_8的8字节标签不进入默认集合。
 */
static const uint16_t htls_tls13_default_cipher_suites[]=
{
    HTLS_CIPHER_AES_128_GCM_SHA256,
    HTLS_CIPHER_AES_256_GCM_SHA384,
    HTLS_CIPHER_CHACHA20_POLY1305_SHA256
};

/* DTLS1.3不含CCM_8：8字节标签缺少伪造上限。 */
static const uint16_t htls_dtls13_default_cipher_suites[]=
{
    HTLS_CIPHER_AES_128_GCM_SHA256,
    HTLS_CIPHER_AES_256_GCM_SHA384,
    HTLS_CIPHER_CHACHA20_POLY1305_SHA256,
    HTLS_CIPHER_AES_128_CCM_SHA256
};

/*
 * 项目私有的 ECDHE_RSA_AES128/256_CCM（0xFF01/0xFF02，private use）与
 * ECDHE_RSA_SM4_CBC_SM3（0xFF03，private use）在套件表中受支持，但默认不下发：
 * 需要调用方显式通过 cipher_suites 配置。这样默认握手不会选中该套件，
 * 同时保留显式配置能力与互操作测试入口。IANA 没有对应的 ECDHE_RSA AES-CCM 套件；
 * 0xC0AE/0xC0AF 是 ECDHE_ECDSA_AES_128/256_CCM_8，本项目已实现该标准套件。
 */
static const uint16_t htls_default_cipher_suites[]=
{
    /* 默认仅启用前向保密+AEAD套件；静态RSA/CBC需显式配置。 */
    HTLS_CIPHER_DHE_RSA_AES128_GCM_SHA256,
    HTLS_CIPHER_DHE_RSA_AES256_GCM_SHA384,
    HTLS_CIPHER_ECDHE_RSA_AES128_GCM_SHA256,
    HTLS_CIPHER_ECDHE_RSA_CHACHA20_POLY1305_SHA256,
    HTLS_CIPHER_ECDHE_RSA_AES256_GCM_SHA384,
    HTLS_CIPHER_ECDHE_ECDSA_AES128_GCM_SHA256,
    HTLS_CIPHER_ECDHE_ECDSA_AES256_GCM_SHA384,
    HTLS_CIPHER_ECDHE_ECDSA_CHACHA20_POLY1305_SHA256
};

/*
 * TLS1.0/1.1默认套件：AEAD套件需要TLS1.2，legacy-only握手必须使用CBC-SHA套件。
 * 仅当协议范围完全落在TLS1.0/1.1且未显式配置套件时使用。
 */
static const uint16_t htls_legacy_default_cipher_suites[]=
{
    HTLS_CIPHER_ECDHE_RSA_AES128_CBC_SHA,
    HTLS_CIPHER_ECDHE_RSA_AES256_CBC_SHA,
    HTLS_CIPHER_DHE_RSA_AES128_SHA,
    HTLS_CIPHER_DHE_RSA_AES256_SHA,
    HTLS_CIPHER_ECDHE_ECDSA_AES128_CBC_SHA,
    HTLS_CIPHER_ECDHE_ECDSA_AES256_CBC_SHA,
    HTLS_CIPHER_RSA_AES128_SHA,
    HTLS_CIPHER_RSA_AES256_SHA
};

static const uint16_t htls_psk_cipher_suites[]=
{
    /* 默认不启用NULL/RC4/3DES等弱套件；RFC 8442 ECDHE_PSK CCM套件仅在配置PSK时提供。 */
    HTLS_CIPHER_RSA_PSK_AES128_GCM_SHA256,
    HTLS_CIPHER_RSA_PSK_AES256_GCM_SHA384,
    HTLS_CIPHER_RSA_PSK_AES128_CBC_SHA256,
    HTLS_CIPHER_RSA_PSK_AES256_CBC_SHA384,
    HTLS_CIPHER_RSA_PSK_AES128_CBC_SHA,
    HTLS_CIPHER_RSA_PSK_AES256_CBC_SHA,
    HTLS_CIPHER_DHE_PSK_AES128_GCM_SHA256,
    HTLS_CIPHER_DHE_PSK_AES256_GCM_SHA384,
    HTLS_CIPHER_DHE_PSK_AES128_CBC_SHA,
    HTLS_CIPHER_DHE_PSK_AES256_CBC_SHA,
    HTLS_CIPHER_ECDHE_PSK_AES128_GCM_SHA256,
    HTLS_CIPHER_ECDHE_PSK_AES256_GCM_SHA384,
    HTLS_CIPHER_ECDHE_PSK_AES128_CCM_SHA256,
    HTLS_CIPHER_ECDHE_PSK_AES128_CCM_8_SHA256,
    HTLS_CIPHER_ECDHE_PSK_AES128_CBC_SHA256,
    HTLS_CIPHER_ECDHE_PSK_AES256_CBC_SHA384,
    HTLS_CIPHER_ECDHE_PSK_AES128_CBC_SHA,
    HTLS_CIPHER_ECDHE_PSK_AES256_CBC_SHA,
    HTLS_CIPHER_PSK_AES128_GCM_SHA256,
    HTLS_CIPHER_PSK_AES256_GCM_SHA384,
    HTLS_CIPHER_PSK_AES128_CBC_SHA256,
    HTLS_CIPHER_PSK_AES256_CBC_SHA384,
    HTLS_CIPHER_PSK_AES128_CBC_SHA,
    HTLS_CIPHER_PSK_AES256_CBC_SHA,
    HTLS_CIPHER_PSK_CHACHA20_POLY1305_SHA256,
    HTLS_CIPHER_ECDHE_PSK_CHACHA20_POLY1305_SHA256,
    HTLS_CIPHER_DHE_PSK_CHACHA20_POLY1305_SHA256,
    HTLS_CIPHER_RSA_PSK_CHACHA20_POLY1305_SHA256,
    HTLS_CIPHER_PSK_AES128_CCM,
    HTLS_CIPHER_PSK_AES256_CCM,
    HTLS_CIPHER_DHE_PSK_AES128_CCM,
    HTLS_CIPHER_DHE_PSK_AES256_CCM,
    HTLS_CIPHER_PSK_ARIA_128_GCM_SHA256,
    HTLS_CIPHER_PSK_ARIA_256_GCM_SHA384,
    HTLS_CIPHER_DHE_PSK_ARIA_128_GCM_SHA256,
    HTLS_CIPHER_DHE_PSK_ARIA_256_GCM_SHA384,
    HTLS_CIPHER_RSA_PSK_ARIA_128_GCM_SHA256,
    HTLS_CIPHER_RSA_PSK_ARIA_256_GCM_SHA384,
    HTLS_CIPHER_PSK_CAMELLIA_128_CBC_SHA256,
    HTLS_CIPHER_PSK_CAMELLIA_256_CBC_SHA384,
    HTLS_CIPHER_DHE_PSK_CAMELLIA_128_CBC_SHA256,
    HTLS_CIPHER_DHE_PSK_CAMELLIA_256_CBC_SHA384,
    HTLS_CIPHER_RSA_PSK_CAMELLIA_128_CBC_SHA256,
    HTLS_CIPHER_RSA_PSK_CAMELLIA_256_CBC_SHA384,
    HTLS_CIPHER_ECDHE_PSK_CAMELLIA_128_CBC_SHA256,
    HTLS_CIPHER_ECDHE_PSK_CAMELLIA_256_CBC_SHA384,
    HTLS_CIPHER_PSK_ARIA_128_CBC_SHA256,
    HTLS_CIPHER_PSK_ARIA_256_CBC_SHA384,
    HTLS_CIPHER_DHE_PSK_ARIA_128_CBC_SHA256,
    HTLS_CIPHER_DHE_PSK_ARIA_256_CBC_SHA384,
    HTLS_CIPHER_RSA_PSK_ARIA_128_CBC_SHA256,
    HTLS_CIPHER_RSA_PSK_ARIA_256_CBC_SHA384,
    HTLS_CIPHER_ECDHE_PSK_ARIA_128_CBC_SHA256,
    HTLS_CIPHER_ECDHE_PSK_ARIA_256_CBC_SHA384,
    HTLS_CIPHER_PSK_CAMELLIA_128_GCM_SHA256,
    HTLS_CIPHER_PSK_CAMELLIA_256_GCM_SHA384,
    HTLS_CIPHER_DHE_PSK_CAMELLIA_128_GCM_SHA256,
    HTLS_CIPHER_DHE_PSK_CAMELLIA_256_GCM_SHA384,
    HTLS_CIPHER_RSA_PSK_CAMELLIA_128_GCM_SHA256,
    HTLS_CIPHER_RSA_PSK_CAMELLIA_256_GCM_SHA384
};
#endif /* !__cplusplus */

typedef struct
{
    struct
    {
        unsigned valid:1;
        unsigned use_extended_master_secret:1;
        unsigned revocation_checked:1;
        unsigned has_ticket:1;
        unsigned tls13:1;
    } flags;
    char htls_tls_host[256];
    uint8_t id[32];
    size_t id_length;
    uint8_t master_secret[48];
    uint16_t cipher_suite;
    uint8_t prf_hash;
    int64_t htls_tls_timestamp;
    int64_t revocation_check_time;
    uint8_t htls_tls_ticket[HTLS_MAX_SESSION_TICKET];
    size_t ticket_length;
    uint8_t resumption_secret[48];
    uint8_t ticket_nonce[16];
    size_t ticket_nonce_length;
    uint32_t ticket_age_add;
    uint32_t ticket_lifetime;
    uint32_t max_early_data;
    uint8_t alpn[256];
    size_t alpn_length;
    uint8_t sni[256];
    size_t sni_length;
    uint64_t htls_tls_sequence;
}   htls_session_entry_t;

#if HTLS_ENABLE_INTERNAL_TEST_API
#ifdef __cplusplus
extern "C" {
#endif
bool htls_internal_test_ec_public_key_valid(uint16_t named_curve,const uint8_t *point,size_t point_length);
bool htls_internal_test_ticket_age_valid(htls_context_t *context,const htls_session_entry_t *entry,uint32_t obfuscated_age,uint64_t now);
bool htls_internal_test_session_cache_put(htls_session_cache_t *cache,const htls_session_entry_t *entry);
bool htls_internal_test_ticket_decrypt(htls_context_t *context,const uint8_t *ticket,size_t ticket_length,htls_session_entry_t *entry);
bool htls_internal_test_store_tls13_new_session_ticket(htls_context_t *context,const uint8_t *body,size_t body_length);
bool htls_internal_test_quic_handle_new_session_ticket(htls_quic_context_t *context,const uint8_t *data,size_t length);
bool htls_internal_test_quic_prepare_nst_state(htls_quic_context_t *context,uint16_t cipher_suite,uint8_t prf_hash,
        const char *alpn,const uint8_t *secret,size_t secret_length);
bool htls_internal_test_hrr_tls12_clear(htls_context_t *context);
bool htls_internal_test_record_version_valid(htls_context_t *context,uint16_t version);
bool htls_internal_test_cbc_bad_record(htls_context_t *context,size_t nonce);
bool htls_internal_test_selected_identity_valid(htls_context_t *context,uint16_t selected_identity);
bool htls_internal_test_selected_identity_value(uint16_t selected_identity,bool psk_available);
bool htls_internal_test_cert_signature_allowed(htls_context_t *context,const uint8_t *certificate,size_t certificate_length);
void htls_internal_test_omit_etm_extension(htls_context_t *context);
void htls_internal_test_omit_ems_extension(htls_context_t *context,bool omit);
void htls_internal_test_omit_psk_modes_extension(htls_context_t *context,bool omit);
void htls_internal_test_force_ems_extension(htls_context_t *context,bool force);
void htls_internal_test_set_renegotiation_mode(htls_context_t *context,uint8_t mode);
void htls_internal_test_set_ech_corrupt_confirmation(bool corrupt);
void htls_internal_test_set_ech_corrupt_mode(htls_context_t *context,uint8_t mode);
void htls_internal_test_set_ech_hrr_mode(uint8_t mode);
void htls_internal_test_set_ech_padding_mode(uint8_t mode);
bool htls_internal_test_ech_expand(const uint8_t *outer,size_t outer_length,const uint8_t *inner,size_t inner_length,
                                   uint8_t *output,size_t capacity,size_t *output_length);
bool htls_internal_test_ech_transcript_snapshot_roundtrip(htls_context_t *context);
void htls_internal_test_advance_replay_cache_time(uint64_t milliseconds);
void htls_internal_test_reset_replay_cache(void);
#ifdef __cplusplus
}
#endif
#endif

struct htls_session_cache
{
    htls_session_entry_t *htls_tls_entries;
    size_t htls_tls_capacity;
    size_t htls_tls_count;
    uint32_t htls_tls_timeout;
    uint64_t htls_tls_next_sequence;
    htls_lock_callback_t lock_callback;
    htls_unlock_callback_t unlock_callback;
    void *lock_usr;
    htls_persist_config_t persist;
    uint64_t persist_generation;
    bool persist_loaded;
    bool persist_save_failed;
    bool persist_saving;
};

struct htls_ticket_key_ring
{
    uint8_t keys[HTLS_TICKET_KEY_RING_MAX_KEYS][32];
    size_t key_count;
    size_t capacity;
    size_t key_length;
    htls_persist_config_t persist;
    uint64_t persist_generation;
    bool persist_loaded;
    bool persist_save_failed;
    bool persist_unavailable;
    bool persist_load_failed;
    bool persist_saving;
    htls_lock_callback_t lock_callback;
    htls_unlock_callback_t unlock_callback;
    void *lock_usr;
};

/* 会话票据密钥环内部辅助（htls_session.c实现）。 */
size_t htls_ticket_key_ring_key_count(const htls_ticket_key_ring_t *ring);
size_t htls_ticket_key_ring_key_length(const htls_ticket_key_ring_t *ring);
bool htls_ticket_key_ring_copy_key(const htls_ticket_key_ring_t *ring,size_t index,uint8_t *key,size_t *key_length);
bool htls_ticket_key_ring_prepare_server(const htls_ticket_key_ring_t *ring);

static inline bool htls_tls_config_has_server_trust_anchor(const htls_tls_config_t *config)
{
    return (config!=NULL)
           && (((config->trust_anchor!=NULL) && (config->trust_anchor_length>0))
               || ((config->trust_anchors!=NULL) && (config->trust_anchor_count>0)));
}

static inline bool htls_revocation_policy_active(const htls_tls_config_t *config)
{
    return (config!=NULL) && ((config->flags.verify_ocsp_stapling)
                              || (config->revocation_mode!=HTLS_REVOCATION_NONE));
}

typedef enum
{
    HTLS_STATE_INIT = 0,
    HTLS_STATE_CLIENT_HELLO,
    HTLS_STATE_CLIENT_SERVER_HELLO,
    HTLS_STATE_CLIENT_CERTIFICATE,
    HTLS_STATE_CLIENT_CERTIFICATE_STATUS,
    HTLS_STATE_CLIENT_SERVER_KEY_EXCHANGE,
    HTLS_STATE_CLIENT_CERTIFICATE_REQUEST,
    HTLS_STATE_CLIENT_SERVER_HELLO_DONE,
    HTLS_STATE_CLIENT_KEY_EXCHANGE,
    HTLS_STATE_CLIENT_CERTIFICATE_VERIFY,
    HTLS_STATE_CLIENT_CHANGE_CIPHER_SPEC,
    HTLS_STATE_CLIENT_FINISHED,
    HTLS_STATE_CLIENT_WAIT_CHANGE_CIPHER_SPEC,
    HTLS_STATE_CLIENT_WAIT_FINISHED,
    HTLS_STATE_SERVER_CLIENT_HELLO,
    HTLS_STATE_SERVER_SERVER_HELLO,
    HTLS_STATE_SERVER_CERTIFICATE,
    HTLS_STATE_SERVER_CERTIFICATE_STATUS,
    HTLS_STATE_SERVER_SERVER_KEY_EXCHANGE,
    HTLS_STATE_SERVER_CERTIFICATE_REQUEST,
    HTLS_STATE_SERVER_HELLO_DONE,
    HTLS_STATE_SERVER_CLIENT_CERTIFICATE,
    HTLS_STATE_SERVER_CLIENT_KEY_EXCHANGE,
    HTLS_STATE_SERVER_CLIENT_CERTIFICATE_VERIFY,
    HTLS_STATE_SERVER_WAIT_CHANGE_CIPHER_SPEC,
    HTLS_STATE_SERVER_WAIT_FINISHED,
    HTLS_STATE_SERVER_CHANGE_CIPHER_SPEC,
    HTLS_STATE_SERVER_FINISHED,
    HTLS_STATE_CLIENT_RESUME_WAIT_CHANGE_CIPHER_SPEC,
    HTLS_STATE_CLIENT_RESUME_WAIT_FINISHED,
    HTLS_STATE_CLIENT_RESUME_SEND_CHANGE_CIPHER_SPEC,
    HTLS_STATE_CLIENT_RESUME_SEND_FINISHED,
    HTLS_STATE_SERVER_RESUME_SEND_CHANGE_CIPHER_SPEC,
    HTLS_STATE_SERVER_RESUME_SEND_FINISHED,
    HTLS_STATE_SERVER_RESUME_WAIT_CHANGE_CIPHER_SPEC,
    HTLS_STATE_SERVER_RESUME_WAIT_FINISHED,
    HTLS_STATE_CLIENT_TLS13_WAIT_ENCRYPTED_EXTENSIONS,
    HTLS_STATE_CLIENT_TLS13_WAIT_CERTIFICATE_REQUEST,
    HTLS_STATE_CLIENT_TLS13_WAIT_CERTIFICATE,
    HTLS_STATE_CLIENT_TLS13_WAIT_CERTIFICATE_VERIFY,
    HTLS_STATE_CLIENT_TLS13_WAIT_FINISHED,
    HTLS_STATE_CLIENT_TLS13_SEND_CERTIFICATE,
    HTLS_STATE_CLIENT_TLS13_SEND_CERTIFICATE_VERIFY,
    HTLS_STATE_CLIENT_TLS13_SEND_FINISHED,
    HTLS_STATE_SERVER_TLS13_SEND_SERVER_HELLO,
    HTLS_STATE_SERVER_TLS13_SEND_ENCRYPTED_EXTENSIONS,
    HTLS_STATE_SERVER_TLS13_SEND_CERTIFICATE_REQUEST,
    HTLS_STATE_SERVER_TLS13_SEND_CERTIFICATE,
    HTLS_STATE_SERVER_TLS13_SEND_CERTIFICATE_VERIFY,
    HTLS_STATE_SERVER_TLS13_SEND_FINISHED,
    HTLS_STATE_SERVER_TLS13_WAIT_CLIENT_CERTIFICATE,
    HTLS_STATE_SERVER_TLS13_WAIT_CLIENT_CERTIFICATE_VERIFY,
    HTLS_STATE_SERVER_TLS13_WAIT_FINISHED,
    HTLS_STATE_CLIENT_KEY_EXCHANGE_CONTINUE,
    HTLS_STATE_SERVER_TLS13_SEND_SERVER_HELLO_FINALIZE,
    HTLS_STATE_CONNECTED,
    HTLS_STATE_CLOSED,
    HTLS_STATE_ERROR
}   htls_state_t;

typedef struct
{
    haes_key_t read_aes;
    haes_key_t write_aes;
    hsm4_key_t read_sm4;
    hsm4_key_t write_sm4;
}   htls_cbc_symmetric_keys_t;

typedef union
{
    htls_cbc_symmetric_keys_t symmetric;
    /* ARIA/Camellia密钥调度按需分配，与AES/SM4共享存储，避免默认上下文膨胀 */
    void *dynamic_keys;
}   htls_cbc_key_state_t;

typedef struct
{
    union
    {
        struct
        {
            haria_context_t read;
            haria_context_t write;
        }   aria;
        struct
        {
            hcamellia_context_t read;
            hcamellia_context_t write;
        }   camellia;
        struct
        {
            hseed_key_t read;
            hseed_key_t write;
        }   seed;
        struct
        {
            hidea_key_t read;
            hidea_key_t write;
        }   idea;
    }   schedule;
}   htls_block_cipher_keys_t;

typedef struct
{
    uint8_t read_mac[HTLS_MAX_HASH_LENGTH];
    uint8_t write_mac[HTLS_MAX_HASH_LENGTH];
    htls_cbc_key_state_t keys;
    uint8_t block_size;
    unsigned is_des3:1;
    unsigned is_sm4:1;
    unsigned is_aria:1;
    unsigned is_camellia:1;
    unsigned is_seed:1;
    unsigned is_idea:1;
}   htls_cbc_protection_t;

typedef struct
{
    hrc4_context_t htls_tls_read;
    hrc4_context_t htls_tls_write;
}   htls_rc4_protection_t;

typedef struct
{
    haes_gcm_context_t htls_tls_read;
    haes_gcm_context_t htls_tls_write;
    haria_gcm_context_t aria_read;
    haria_gcm_context_t aria_write;
    hcamellia_gcm_context_t camellia_read;
    hcamellia_gcm_context_t camellia_write;
    unsigned read_is_aria:1;
    unsigned write_is_aria:1;
    unsigned read_is_camellia:1;
    unsigned write_is_camellia:1;
}   htls_gcm_protection_t;

typedef struct
{
    hccm_context_t htls_tls_read;
    hccm_context_t htls_tls_write;
}   htls_ccm_protection_t;

typedef struct
{
    hsm4_gcm_context_t htls_tls_read;
    hsm4_gcm_context_t htls_tls_write;
}   htls_sm4_gcm_protection_t;

typedef struct
{
    hsm4_ccm_context_t htls_tls_read;
    hsm4_ccm_context_t htls_tls_write;
}   htls_sm4_ccm_protection_t;

typedef union
{
    htls_cbc_protection_t cbc;
    htls_gcm_protection_t gcm;
    htls_ccm_protection_t ccm;
    htls_sm4_gcm_protection_t sm4_gcm;
    htls_sm4_ccm_protection_t sm4_ccm;
    htls_rc4_protection_t rc4;
}   htls_protection_state_t;

/** \brief TLS1.2密钥快照（仅用于RFC5746安全重协商） */
typedef struct
{
    uint8_t read_mac_key[HTLS_MAX_HASH_LENGTH];
    uint8_t write_mac_key[HTLS_MAX_HASH_LENGTH];
    uint8_t read_enc_key[HTLS_MAX_KEY];
    uint8_t write_enc_key[HTLS_MAX_KEY];
    uint8_t read_iv[16];
    uint8_t write_iv[16];
    htls_protection_state_t protection;
    uint64_t read_sequence;
    uint64_t write_sequence;
}   htls_reneg_key_spec_t;

/** \brief 重协商期间新旧密钥共存状态（按需堆分配） */
typedef struct
{
    htls_reneg_key_spec_t old_spec;
    htls_reneg_key_spec_t new_spec;
    bool have_new;
    bool read_switched;
    bool write_switched;
}   htls_renegotiation_keys_t;

typedef struct
{
    uint8_t *n;
    size_t n_length;
    size_t n_capacity;
    bool n_heap_allocated; /**< 1=hmalloc回退,0=连接heap */
    uint8_t *e;
    size_t e_length;
    size_t e_capacity;
    bool e_heap_allocated; /**< 1=hmalloc回退,0=连接heap */
}   htls_rsa_peer_key_t;

typedef struct
{
    uint8_t *spki;
    size_t spki_length;
    size_t spki_capacity;
    bool spki_heap_allocated; /**< 1=hmalloc回退,0=连接heap */
}   htls_ec_peer_key_t;

typedef union
{
    htls_rsa_peer_key_t rsa;
    htls_ec_peer_key_t ec;
}   htls_peer_key_t;

typedef struct
{
    uint8_t digest[32];
    bool digest_set;
    bool valid;
}   htls_tls_rsa_key_cache_t;

typedef struct
{
    uint8_t *n;
    size_t n_length;
    size_t n_capacity;
    bool n_heap_allocated; /**< 1=hmalloc回退,0=连接heap */
    uint8_t *e;
    size_t e_length;
    size_t e_capacity;
    bool e_heap_allocated; /**< 1=hmalloc回退,0=连接heap */
}   htls_rsa_client_key_t;

typedef struct
{
    uint8_t public_key[67];
    size_t public_key_length;
    uint16_t htls_tls_curve;
}   htls_ec_client_key_t;

typedef union
{
    htls_rsa_client_key_t rsa;
    htls_ec_client_key_t ec;
}   htls_client_peer_key_t;

typedef struct
{
    uint8_t htls_tls_data[133];
    size_t htls_tls_length;
}   htls_ec_public_t;

typedef union
{
    htls_ec_public_t public_key;
    htls_ec_public_t peer_public_key;
}   htls_ec_public_state_t;

typedef struct
{
    uint8_t psk[128];
    size_t psk_length;
    uint8_t resume_secret[48];
    uint8_t resume_nonce[16];
    size_t resume_nonce_length;
    uint32_t resume_age_add;
    uint32_t resume_lifetime;
    uint32_t resume_timestamp;
    uint32_t max_early_data;
    uint16_t resume_cipher_suite;
    uint8_t resume_prf_hash;
    uint8_t resumption_secret[48];
    size_t resumption_secret_length;
    uint8_t nst_nonce[16];
    size_t nst_nonce_length;
}   htls_tls13_psk_state_t;

/*
 * 自定义扩展提供记录：用于TLS1.2 ServerHello与TLS1.3 EE/Certificate按需发送。
 * 仅在注册/收到自定义扩展时分配。
 */
typedef struct
{
    uint16_t types[8];
    size_t count;
}   htls_custom_extension_state_t;

/*
 * TLS1.3混合密钥交换状态。仅在启用混合组时从连接堆按需分配。
 * 各混合组均由hmlxkem按标准分量顺序统一处理。
 */
typedef struct
{
    uint16_t group;                                                 /**< 当前混合组 */
    uint8_t client_public[HTLS_HYBRID_MAX_CLIENT_SHARE_BYTES];      /**< 客户端key_share */
    size_t client_public_length;
    uint8_t secret_key[HTLS_HYBRID_MAX_SECRET_KEY_BYTES];           /**< 私钥（hmlxkem） */
    uint8_t server_share[HTLS_HYBRID_MAX_SERVER_SHARE_BYTES];       /**< 服务端key_share */
    size_t server_share_length;
    uint8_t peer_public[HTLS_HYBRID_MAX_CLIENT_SHARE_BYTES];        /**< 服务端收到的客户端key_share */
    size_t peer_public_length;
}   htls_tls13_hybrid_state_t;

typedef struct
{
    uint8_t client_hs_secret[48];
    uint8_t server_hs_secret[48];
    uint8_t client_ap_secret[48];
    uint8_t server_ap_secret[48];
    uint8_t client_finished_key[48];
    uint8_t server_finished_key[48];
    uint8_t master_secret[48];
    uint8_t handshake_secret[48];
    uint8_t exporter_master_secret[48];
    uint8_t read_traffic_secret[48];
    uint8_t write_traffic_secret[48];
    uint8_t read_sn_key[HTLS_MAX_KEY];
    uint8_t write_sn_key[HTLS_MAX_KEY];
    size_t hash_length;
    size_t key_length;
    uint32_t read_generation;
    uint32_t write_generation;
    uint8_t peer_public_key[133];
    size_t peer_public_key_length;
    uint16_t peer_group;
    uint8_t shared_secret[HTLS_TLS13_MAX_SHARED_SECRET_BYTES];
    size_t shared_secret_length;
    uint8_t private_key[66];
    size_t private_key_length;
    uint8_t public_key[133];
    size_t public_key_length;
    uint16_t supported_groups[32];
    size_t supported_group_count;
    uint16_t hrr_group;
    uint8_t replay_nonce[16];
    size_t replay_nonce_length;
    uint8_t hrr_cookie[256];
    size_t hrr_cookie_length;
    uint16_t key_share_groups[5];
    uint8_t key_share_private[5][66];
    size_t key_share_private_lengths[5];
    uint8_t key_share_public[5][133];
    size_t key_share_public_lengths[5];
    size_t key_share_count;
    htls_tls13_hybrid_state_t *hybrid_state; /**< 按需分配的混合组状态 */
    uint16_t peer_sig_algs[64];
    size_t peer_sig_alg_count;
    uint16_t selected_sig_alg;
    uint16_t client_cert_sig_algs[64];
    size_t client_cert_sig_alg_count;
    uint16_t cert_sig_algs[64];
    size_t cert_sig_alg_count;
    htls_tls13_psk_state_t *psk_state;
    bool ech_offered;
    bool ech_accepted;
    bool ech_rejected;
    bool ech_reject_early_skip; /**< ECH被拒后丢弃客户端已发送的0-RTT记录 */
    void *ech_state;
    uint8_t pha_context[32];
    size_t pha_context_length;
    uint8_t pha_step;
    uint8_t early_secret[48];
    uint8_t early_traffic_secret[48];
    uint8_t early_key[HTLS_MAX_KEY];
    uint8_t early_sn_key[HTLS_MAX_KEY];
    uint8_t early_write_iv[HTLS_MAX_HASH_LENGTH];
    uint8_t early_read_iv[HTLS_MAX_HASH_LENGTH];
    uint64_t early_write_sequence;
    uint64_t early_read_sequence;
    size_t early_key_length;
    htls_protection_state_t early_protection;
    uint8_t *early_data_buffer;
    size_t early_data_capacity;
    size_t early_data_length;
    size_t early_data_offset;
    size_t early_data_sent_length;
    struct
    {
        unsigned initialized:1;
    } early_flags;
    struct
    {
        unsigned early_ready:1;
        unsigned handshake_ready:1;
        unsigned application_ready:1;
    } secret_flags;
}   htls_tls13_state_t;

typedef struct
{
    uint8_t htls_tls_ticket[HTLS_MAX_SESSION_TICKET];
    size_t htls_tls_length;
    struct
    {
        unsigned nst_received:1;
    } flags;
}   htls_ticket_state_t;

typedef struct
{
    uint8_t peer_client_key_type;
    htls_rsa_pss_info_t peer_client_pss;
    htls_client_peer_key_t peer_client_key;
    uint8_t peer_client_gost_curve;
    uint8_t peer_client_gost_public_key[128];
    size_t peer_client_gost_public_key_length;
    uint8_t *peer_client_spki;
    size_t peer_client_spki_length;
    size_t peer_client_spki_capacity;
    bool peer_client_spki_heap_allocated; /**< 1=hmalloc回退,0=连接heap */
}   htls_client_auth_state_t;

typedef struct
{
    uint16_t htls_tls_group;
    uint8_t htls_tls_prime[1024];
    size_t prime_length;
    uint8_t generator[1024];
    size_t generator_length;
    uint8_t private_key[1024];
    size_t private_key_length;
    struct
    {
        unsigned static_key:1;
    } flags;
    uint8_t public_key[1024];
    size_t public_key_length;
    uint8_t peer_public[1024];
    size_t peer_public_length;
    /*
     * DHE_PSK premaster为2字节other长度+最大DH共享密钥(8192位=1024字节)
     * +2字节PSK长度+最大PSK(128字节)。
     */
    uint8_t htls_tls_secret[2+1024+2+128];
    size_t secret_length;
    const uint8_t *psk;
    size_t psk_length;
    const uint8_t *htls_tls_identity;
    size_t identity_length;
}   htls_dh_state_t;

/*
 * RFC5054 SRP状态。仅在显式协商SRP套件时按需分配。
 * 大端定长缓冲区；长度字段记录有效字节数。
 */
#define HTLS_SRP_MAX_MODULUS 256
#define HTLS_SRP_MAX_SECRET  512
typedef struct
{
    uint16_t bits;
    uint8_t modulus[HTLS_SRP_MAX_MODULUS];
    size_t modulus_length;
    uint8_t generator[1];
    size_t generator_length;
    uint8_t username[256];
    size_t username_length;
    uint8_t salt[256];
    size_t salt_length;
    uint8_t verifier[HTLS_SRP_MAX_MODULUS];
    size_t verifier_length;
    uint8_t private_key[64];
    size_t private_key_length;
    uint8_t public_key[HTLS_SRP_MAX_MODULUS];
    size_t public_key_length;
    uint8_t peer_public[HTLS_SRP_MAX_MODULUS];
    size_t peer_public_length;
    uint8_t premaster[HTLS_SRP_MAX_SECRET];
    size_t premaster_length;
    uint8_t params[800];
    size_t params_length;
}   htls_srp_state_t;

/*
 * DTLS 运行时状态：重传、分片重组、cookie与抗重放。
 * 由htls_dtls_context在上下文缓冲区尾部分配，并通过htls_context_t::dtls_state引用。
 */
#ifndef HTLS_DTLS_FLIGHT_MAX_DATAGRAMS
#define HTLS_DTLS_FLIGHT_MAX_DATAGRAMS  8
#ifndef HTLS_DTLS_FLIGHT_MAX_RECORDS
#define HTLS_DTLS_FLIGHT_MAX_RECORDS    64
#endif
#endif

#ifndef HTLS_DTLS_FLIGHT_DATAGRAM_SIZE
#define HTLS_DTLS_FLIGHT_DATAGRAM_SIZE  2048
#endif

#ifndef HTLS_DTLS_REASSEMBLY_INTERVALS
#define HTLS_DTLS_REASSEMBLY_INTERVALS  8
#endif

#ifndef HTLS_DTLS_COOKIE_MAX_LENGTH
#define HTLS_DTLS_COOKIE_MAX_LENGTH     64
#endif

#ifndef HTLS_DTLS13_CID_MAX
#define HTLS_DTLS13_CID_MAX             20
#endif

#ifndef HTLS_DTLS13_KEY_UPDATES_PER_RECORD
#define HTLS_DTLS13_KEY_UPDATES_PER_RECORD  8
#endif

typedef struct
{
    uint32_t htls_dtls_offset;
    uint32_t htls_dtls_length;
}   htls_dtls_interval_t;

typedef struct
{
    struct
    {
        unsigned flight_active:1;       /**< 当前存在可重传的flight */
        unsigned flight_overflow:1;     /**< flight过大，无法完整重传 */
        unsigned cookie_sent:1;         /**< 服务端已发送HelloVerifyRequest */
        unsigned cookie_verified:1;     /**< 服务端已校验客户端cookie */
        unsigned reassembly_active:1;   /**< 正在重组握手消息 */
        unsigned dtls13_key_update_pending:1; /**< 已发送KeyUpdate，等待ACK */
        unsigned dtls13_key_update_ack_received:1; /**< KeyUpdate已ACK，等待前序记录确认 */
        unsigned dtls13_key_update_reply_pending:1; /**< 待发送对request_update的回复 */
        unsigned dtls13_key_update_received:1; /**< 已处理当前epoch的KeyUpdate */
        unsigned dtls13_old_read_valid:1; /**< 已保留上一代读密钥 */
        unsigned dtls13_peer_cid_offered:1;   /**< 对端已提供connection_id扩展 */
        unsigned dtls13_last_write_handshake:1; /**< 最后一个记录为握手记录 */
        unsigned flight_replaying:1;     /**< 正在重放flight，抑制再次捕获 */
        unsigned handshake_tx_pending:1; /**< 存在未发送完成的DTLS握手消息分片 */
        unsigned handshake_tx_encrypted:1; /**< 待续发握手消息使用的写加密状态 */
    } flags;
    uint8_t *flight_data;               /**< flight明文记录缓冲区 */
    size_t flight_capacity;
    uint8_t *flight_inline;             /**< 内嵌flight缓冲区 */
    size_t flight_inline_capacity;
    uint8_t *flight_extra;              /**< 按需扩展的flight缓冲区 */
    size_t flight_length;
    size_t flight_count;
    size_t flight_offsets[HTLS_DTLS_FLIGHT_MAX_RECORDS+1];
    uint8_t *handshake_tx_buffer;       /**< 待续发握手消息体缓冲区 */
    size_t handshake_tx_capacity;
    uint32_t handshake_tx_body_length;
    uint32_t handshake_tx_offset;
    uint16_t handshake_tx_message_seq;
    uint16_t handshake_tx_epoch;
    uint8_t handshake_tx_type;
    uint32_t rto_ms;                    /**< 当前重传超时 */
    uint32_t retransmit_count;
    uint64_t flight_sent_time;
    uint8_t htls_dtls_cookie[HTLS_DTLS_COOKIE_MAX_LENGTH];
    size_t cookie_length;
    uint16_t replay_epoch;
    uint64_t replay_highest;
    uint64_t replay_bitmap;
    uint16_t reassembly_message_seq;
    uint32_t reassembly_length;
    uint8_t reassembly_type;
    size_t reassembly_interval_count;
    htls_dtls_interval_t reassembly_intervals[HTLS_DTLS_REASSEMBLY_INTERVALS];
    uint16_t dtls13_read_epoch;
    uint16_t dtls13_write_epoch;
    uint16_t dtls13_old_read_epoch;     /**< 保留的上一代读密钥epoch */
    uint64_t dtls13_old_read_sequence;  /**< 上一代读记录序号 */
    uint64_t dtls13_old_replay_highest; /**< 上一代读抗重放最高序号 */
    uint64_t dtls13_old_replay_bitmap;  /**< 上一代读抗重放位图 */
    uint8_t dtls13_old_read_enc_key[HTLS_MAX_KEY];
    uint8_t dtls13_old_read_sn_key[HTLS_MAX_KEY];
    uint8_t dtls13_old_read_iv[12];
    htls_protection_state_t dtls13_old_read_protection; /**< 上一代读保护上下文 */
    uint16_t dtls13_key_update_read_epoch; /**< 已处理KeyUpdate所在记录epoch */
    uint16_t dtls13_last_read_wire_epoch; /**< 最近解密DTLS1.3记录的wire epoch */
    uint16_t dtls13_rx_key_update_message_seqs[HTLS_DTLS13_KEY_UPDATES_PER_RECORD]; /**< 当前记录中KeyUpdate的message_seq */
    size_t dtls13_rx_key_update_count;   /**< 当前记录中KeyUpdate数量 */
    size_t dtls13_rx_key_update_index;   /**< 当前记录中已处理的KeyUpdate数量 */
    uint16_t dtls13_key_update_message_seq; /**< 已处理KeyUpdate的message_seq */
    uint8_t dtls13_local_cid[HTLS_DTLS13_CID_MAX];
    size_t dtls13_local_cid_length;
    uint8_t dtls13_old_local_cid[HTLS_DTLS13_CID_MAX];
    size_t dtls13_old_local_cid_length;
    uint8_t dtls13_peer_cid[HTLS_DTLS13_CID_MAX];
    size_t dtls13_peer_cid_length;
    uint8_t dtls13_spare_cid[HTLS_DTLS13_CID_MAX];
    size_t dtls13_spare_cid_length;
    uint64_t dtls13_ack_epochs[HTLS_DTLS_FLIGHT_MAX_RECORDS];
    uint64_t dtls13_ack_sequences[HTLS_DTLS_FLIGHT_MAX_RECORDS];
    size_t dtls13_ack_count;
    uint64_t dtls13_flight_epochs[HTLS_DTLS_FLIGHT_MAX_RECORDS];
    uint64_t dtls13_flight_sequences[HTLS_DTLS_FLIGHT_MAX_RECORDS];
    size_t dtls13_flight_record_count;
    uint64_t dtls13_key_update_epoch;
    uint64_t dtls13_key_update_sequence;
    uint64_t dtls13_key_update_sequences[4]; /**< 同一KeyUpdate各次重传的记录序号 */
    size_t dtls13_key_update_sequence_count;
    uint64_t dtls13_last_write_epoch;
    uint64_t dtls13_last_write_sequence;
}   htls_dtls_state_t;

struct htls_context
{
    htls_tls_config_t htls_tls_config;
    htls_net_t htls_tls_net;
    htls_role_t htls_tls_role;
    htls_state_t htls_tls_state;

    struct
    {
        unsigned peer_change_cipher_spec:1;
        unsigned sent_change_cipher_spec:1;
        unsigned read_encrypted:1;
        unsigned write_encrypted:1;
        unsigned closed:1;
        unsigned nonblocking:1;
        unsigned use_extended_master_secret:1;
        unsigned peer_encrypt_then_mac:1;
        unsigned encrypt_then_mac:1;
        unsigned alert_sent:1;
        unsigned peer_fatal_alert:1;
        unsigned app_fatal_alert:1; /**< 公共API待重试的致命告警 */
        unsigned fatal_alert_queued:1; /**< 致命告警记录已写入发送缓冲 */
        unsigned fatal_alert_description:8; /**< 当前致命告警描述 */
        unsigned record_bad_mac:1; /**< 记录层AEAD/CBC校验失败，致命告警应为bad_record_mac(20) */
        unsigned certificate_is_ec:1;
        unsigned client_certificate_requested:1;
        unsigned client_certificate_present:1;
        unsigned client_certificate_ca_allowed:1;
        unsigned client_certificate_rsa_allowed:1;
        unsigned client_certificate_rsa_sha1_allowed:1;
        unsigned client_certificate_rsa_sha384_allowed:1;
        unsigned client_certificate_rsa_sha512_allowed:1;
        unsigned client_certificate_rsa_sha3_256_allowed:1;
        unsigned client_certificate_rsa_sha3_384_allowed:1;
        unsigned client_certificate_rsa_sha3_512_allowed:1;
        unsigned client_certificate_rsa_pss_sha256_allowed:1;
        unsigned client_certificate_rsa_pss_sha384_allowed:1;
        unsigned client_certificate_rsa_pss_sha512_allowed:1;
        unsigned client_certificate_rsa_pss_pss_sha256_allowed:1;
        unsigned client_certificate_rsa_pss_pss_sha384_allowed:1;
        unsigned client_certificate_rsa_pss_pss_sha512_allowed:1;
        unsigned client_certificate_ecdsa_allowed:1;
        unsigned client_certificate_ecdsa_sha1_allowed:1;
        unsigned client_certificate_ecdsa_sha256_allowed:1;
        unsigned client_certificate_ecdsa_sha384_allowed:1;
        unsigned client_certificate_ecdsa_sha512_allowed:1;
        unsigned client_certificate_ecdsa_sha3_256_allowed:1;
        unsigned client_certificate_ecdsa_sha3_384_allowed:1;
        unsigned client_certificate_ecdsa_sha3_512_allowed:1;
        unsigned client_certificate_dsa_allowed:1;
        unsigned client_certificate_sm2_allowed:1;
        unsigned client_certificate_ed25519_allowed:1;
        unsigned client_certificate_ed448_allowed:1;
        unsigned ocsp_stapling_requested:1;
        unsigned ocsp_status_received:1;
        unsigned server_name_set:1;
        unsigned tls13:1;
        unsigned tls13_offered:1;
        unsigned resuming:1;
        unsigned resume_requested:1;
        unsigned ticket_requested:1;
        unsigned ticket_supported:1;
        unsigned resume_use_extended_master_secret:1;
        unsigned rng_ready:1;
        unsigned heap_allocated:1;
        unsigned tls13_hrr_received:1;
        unsigned tls13_hrr_sent:1;
        unsigned tls13_hrr_needed:1;
        unsigned tls13_resume_requested:1;
        unsigned tls13_resume_binding_ok:1;
        unsigned tls13_psk_offered:1;
        unsigned tls13_peer_psk_modes:1;
        unsigned tls13_psk_selected:1;
        unsigned tls13_psk_ke:1;
        unsigned tls13_psk_ke_offered:1;
        unsigned tls13_raw_public_key:1;
        unsigned sct_received:1;
        unsigned sct_requested:1;
        unsigned tls13_peer_zlib_cert:1;
        unsigned tls13_client_cert_zlib:1;
        unsigned tls13_client_cert_sig_algs_set:1;
        unsigned tls13_cert_sig_algs_set:1;
        unsigned tls13_pha_offered:1;
        unsigned tls13_pha_pending:1;
        unsigned tls13_pha_active:1;
        unsigned tls13_pha_complete:1;
        unsigned tls13_early_data_offered:1;
        unsigned tls13_early_data_accepted:1;
        unsigned tls13_early_data_sent:1;
        unsigned tls13_early_data_ended:1;
        unsigned tls13_early_data_replay_ok:1;
        unsigned tls13_early_data_replay_pending:1;
        unsigned tls13_ech_inner_build:1;
        unsigned tls12_nst_sent:1;
        unsigned tls13_client_ccs_seen:1;
        unsigned dtls:1;
        unsigned dtls13:1;
        unsigned dtls_inner:1;
        unsigned dtls13_skip_ack:1;
        unsigned quic:1;
        unsigned transcript_overflow:1;
        unsigned peer_record_size_limit_set:1;
        unsigned renegotiating:1;
        unsigned reneg_client_verify_set:1;
        unsigned reneg_server_verify_set:1;
        unsigned reneg_client_supported:1;
        unsigned reneg_server_supported:1;
        unsigned reneg_read_switched:1;
        unsigned reneg_write_switched:1;
        unsigned srtp_negotiated:1;
        unsigned client_certificate_gost_256_allowed:1;
        unsigned client_certificate_gost_512_allowed:1;
        unsigned tls13_client_cert_raw_public_key:1;
        unsigned server_certificate_type_mismatch:1;
        unsigned client_certificate_type_mismatch:1;
        unsigned hsm_pending:1; /**< HSM provider返回PENDING，需显式错误处理 */
    } flags;
    uint8_t server_certificate_type; /**< 协商后的服务器证书类型(RFC7250) */
    uint8_t client_certificate_type; /**< 协商后的客户端证书类型(RFC7250) */
    htls_tls13_state_t *tls13_state;
    htls_ticket_state_t *ticket_state;
    uint8_t certificate_key_type;
    uint8_t tls13_psk_source; /**< htls_tls13_psk_source_t */
    uint16_t certificate_ec_named_curve;
    htls_rsa_pss_info_t certificate_pss;
    htls_pq_signature_algorithm_t certificate_pq_algorithm;
    htls_hsm_stateful_algorithm_t certificate_stateful_algorithm;
    htls_tls_rsa_key_cache_t certificate_rsa_key_cache;
    uint16_t selected_signature_algorithm;
    uint8_t peer_key_type;
    htls_rsa_pss_info_t peer_pss;
    htls_pq_signature_algorithm_t peer_pq_algorithm;
    htls_pq_signature_algorithm_t peer_client_pq_algorithm;
    htls_hsm_stateful_algorithm_t peer_stateful_algorithm;
    htls_hsm_stateful_algorithm_t peer_client_stateful_algorithm;
    char alpn_protocol[256];
    char server_name[256];
    uint8_t session_id[32];
    size_t session_id_length;
    uint16_t offered_extensions[HTLS_MAX_OFFERED_EXTENSIONS]; /**< ClientHello中实际提供的扩展类型 */
    size_t offered_extension_count;
    bool peer_point_formats_set;       /**< 对端提供了ec_point_formats */
    bool peer_supports_uncompressed;   /**< 对端支持uncompressed点 */
    bool peer_supports_compressed;     /**< 对端支持compressed点 */
    bool local_point_formats_set;      /**< 本端已确定发送的点格式 */
    bool local_supports_uncompressed;  /**< 本端支持uncompressed点 */
    bool local_supports_compressed;    /**< 本端支持compressed点 */
    uint8_t resume_master_secret[48];
    uint16_t resume_cipher_suite;
    uint8_t resume_prf_hash;
    hrng_chacha20_context_t rng;

    htls_error_t htls_tls_error;
    hhsm_error_t hsm_error; /**< 最近一次HSM provider错误码 */
    htls_custom_extension_state_t *custom_extension_state;
    uint8_t error_queue[HTLS_ERROR_QUEUE_CAPACITY];
    uint8_t error_queue_head;
    uint8_t error_queue_count;
    uint16_t ignored_warning_alerts; /**< 已忽略的warning告警计数 */
#if HTLS_ENABLE_OPS_HOOKS
    htls_ops_event_t ops_pending[HTLS_OPS_EVENT_QUEUE_CAPACITY]; /**< 待解锁后分发的审计/日志事件 */
    uint16_t ops_pending_count;
    uint16_t ops_pending_dropped;
    uint32_t ops_flags;
    uint64_t ops_metrics[HTLS_OPS_METRIC_COUNT]; /**< 待分发的遥测指标增量 */
    uint64_t ops_handshake_start_us;
#endif
#if HTLS_ENABLE_INTERNAL_TEST_API
    uint16_t forced_signature_algorithm;
    uint8_t tls13_test_pss_hash_override;
    uint8_t tls13_test_pss_mgf_override;
    bool tls13_test_pss_salt_override_set;
    int32_t tls13_test_pss_salt_override;
    bool forced_server_psk_ke;
    bool forced_dh_group_valid;
    bool test_omit_etm_extension;
    bool test_omit_ems_extension;
    bool test_omit_psk_modes_extension;
    bool test_force_ems_extension;
    uint8_t renegotiation_test_mode;
    uint16_t forced_hrr_group;
    uint8_t compressed_certificate_test_mode;
    uint32_t tls13_test_resume_age_offset_ms;
    uint8_t hybrid_test_mode;
    uint8_t tls13_test_cv_corrupt_mode;
    uint8_t custom_extension_test_mode;
    uint8_t peer_spki_test_mode;
    uint8_t peer_client_spki_test_mode;
    bool certificate_compression_disabled;
    bool test_corrupt_client_finished;
    uint8_t srp_test_private[64];
    size_t srp_test_private_length;
    uint16_t test_client_ffdhe_groups[4];
    size_t test_client_ffdhe_group_count;
    uint8_t last_alert_level;
    uint8_t last_alert_description;
    bool last_alert_valid;
#endif
    uint16_t min_version;
    uint16_t max_version;

    uint16_t negotiated_version;
    uint16_t client_hello_version;
    uint16_t cipher_suite;
    uint16_t offered_cipher_suites[HTLS_MAX_CIPHER_SUITES]; /**< ClientHello实际发出的套件，用于校验ServerHello。 */
    size_t offered_cipher_suite_count;
    uint16_t single_cipher_suite;
    const htls_cipher_suite_info_t *suite_info;
    size_t mac_key_length;
    uint8_t mac_hash;
    size_t enc_key_length;
    size_t fixed_iv_length;
    uint8_t tag_length;
    uint8_t prf_hash;

    uint8_t client_random[32];
    uint8_t server_random[32];
    uint8_t premaster_secret[HTLS_SRP_MAX_SECRET];
    size_t premaster_length;
    uint8_t master_secret[48];
    uint8_t reneg_client_verify[12];
    uint8_t reneg_server_verify[12];
    htls_renegotiation_keys_t *renegotiation_keys;

    uint8_t read_mac_key[HTLS_MAX_HASH_LENGTH];
    uint8_t write_mac_key[HTLS_MAX_HASH_LENGTH];
    hdes3_key_t *read_des3;
    hdes3_key_t *write_des3;
    uint8_t read_enc_key[HTLS_MAX_KEY];
    uint8_t write_enc_key[HTLS_MAX_KEY];
    uint8_t read_iv[HTLS_MAX_HASH_LENGTH];
    uint8_t write_iv[HTLS_MAX_HASH_LENGTH];

    htls_protection_state_t htls_tls_protection;

    uint16_t ec_named_curve;
    uint8_t ec_private[66];
    htls_ec_public_state_t ec_public_state;

    htls_client_auth_state_t *client_auth_state;
    htls_dh_state_t *dh_state;
    htls_srp_state_t *srp_state;
    uint16_t dh_server_group;

    uint64_t read_sequence;
    uint64_t write_sequence;
    uint32_t cbc_mac_failures;
    uint16_t dtls_epoch;
    uint16_t dtls_read_epoch;
    uint64_t dtls_read_sequence;
    uint64_t dtls_write_sequence;
    uint16_t dtls_read_message_seq;
    uint16_t dtls_write_message_seq;
    htls_dtls_state_t *dtls_state;
    uint16_t dtls_max_datagram_size;
    uint16_t dtls_anti_replay_window;
    uint32_t dtls_retransmit_timeout_ms;
    uint32_t dtls_max_retransmit;
    const uint8_t *dtls_cookie_secret;
    size_t dtls_cookie_secret_length;
    htls_srtp_policy_t srtp_policy;
    uint16_t srtp_profiles[HTLS_SRTP_MAX_PROFILES];
    size_t srtp_profile_count;
    uint8_t srtp_mki[HTLS_SRTP_MAX_MKI_LENGTH];
    size_t srtp_mki_length;
    uint8_t srtp_negotiated_mki[HTLS_SRTP_MAX_MKI_LENGTH];
    size_t srtp_negotiated_mki_length;
    uint16_t srtp_selected_profile;
    void *quic_usr;
    bool (*quic_crypto_write)(struct htls_context *context,uint8_t level,const uint8_t *data,size_t length);
    uint8_t quic_peer_transport_parameters[512];
    size_t quic_peer_transport_parameters_length;
    uint8_t *htls_tls_ocsp_nonce;
    size_t htls_tls_ocsp_nonce_length;
    size_t htls_tls_ocsp_nonce_capacity;
    uint8_t *htls_tls_sct;
    size_t htls_tls_sct_length;
    size_t htls_tls_sct_capacity;
    htls_heap_t heap;
    uint8_t *heap_region;
    size_t heap_region_capacity;

    htls_peer_key_t peer_key;
    uint8_t peer_gost_curve;
    uint8_t peer_gost_public_key[128];
    size_t peer_gost_public_key_length;
    uint8_t gost_private_key_le[64];
    uint8_t gost_public_key[128];
    size_t gost_public_key_length;
    hgost28147_cnt_context_t gost_read_cnt;
    hgost28147_cnt_context_t gost_write_cnt;
    hgost28147_imit_context_t gost_read_imit;
    hgost28147_imit_context_t gost_write_imit;
    uint8_t gost_record_state_flags;
    uint8_t gost_selected_curve;
    uint8_t gost_peer_public_key[128];
    size_t gost_peer_public_key_length;

    hsha2_sha256_context_t transcript_sha256;
    hsha2_sha384_context_t transcript_sha384;
    hsha2_sha512_context_t transcript_sha512;
    hmd5_context_t transcript_md5;
    hsha1_context_t transcript_sha1;
    hsm3_context_t transcript_sm3;
    hstreebog256_context_t transcript_gost;

    uint8_t *rx_buffer;
    size_t rx_capacity;
    size_t rx_length;

    uint8_t *tx_buffer;
    size_t tx_capacity;
    size_t tx_length;
    size_t tx_offset;

    uint8_t *handshake_buffer;
    size_t handshake_capacity;
    size_t handshake_length;

    uint8_t *message_buffer;
    size_t message_capacity;
    uint8_t iv_buffer[16];

    uint8_t *peer_leaf_certificate;
    size_t peer_leaf_certificate_length;
    uint8_t *peer_issuer_certificate;
    size_t peer_issuer_certificate_length;

    uint8_t *transcript_buffer;
    size_t transcript_capacity;
    size_t transcript_length;

    size_t total_size;
    size_t max_record_size;
    size_t peer_max_record_size;
    uint16_t peer_certificate_key_types;
    uint8_t peer_gost_sig_capabilities;
    bool peer_certificate_key_types_mismatch;
    uint8_t peer_max_fragment_length_code;
    size_t max_handshake_size;

    size_t application_length;
    size_t application_offset;};

#ifdef __cplusplus
extern "C" {
#endif
/* RFC5746 TLS1.2安全重协商（内部接口，同一翻译单元使用） */
bool htls_renegotiation_begin(htls_context_t *context);
void htls_renegotiation_free(htls_context_t *context);
bool htls_renegotiation_prepare(htls_context_t *context);
bool htls_renegotiation_derive_keys(htls_context_t *context);
void htls_renegotiation_switch_read(htls_context_t *context);
void htls_renegotiation_switch_write(htls_context_t *context);
bool htls_renegotiation_suite_supported(const htls_context_t *context);
bool htls_renegotiation_server_accept(htls_context_t *context);
bool htls_renegotiation_client_start(htls_context_t *context);
void htls_renegotiation_finish(htls_context_t *context);

/* RFC8446 0-RTT内置重放缓存（进程级共享，按需分配） */
void htls_replay_cache_configure(uint32_t window_ms,uint32_t capacity);
bool htls_replay_cache_acquire(void);
void htls_replay_cache_release(void);
void htls_replay_cache_reset(void);
bool htls_replay_cache_check(const uint8_t *ticket_nonce,size_t ticket_nonce_length);
bool htls_early_data_replay_check(htls_context_t *context,const uint8_t *ticket_nonce,size_t ticket_nonce_length);
bool htls_replay_cache_load_auto(const htls_persist_config_t *persist);
bool htls_replay_cache_check_persistent(const htls_persist_config_t *persist,const uint8_t *ticket_nonce,size_t ticket_nonce_length);
void htls_ech_context_cleanup(htls_context_t *context);
bool htls_ech_get_retry_configs(const htls_context_t *context,const uint8_t **retry_configs,size_t *retry_configs_length);
bool htls_ech_hpke_sender_init(hhpke_context_ex_t *context,const htls_ech_config_t *config,
                               const uint8_t *ephemeral_private_key,size_t ephemeral_private_key_length,
                               uint8_t *enc,size_t enc_capacity,size_t *enc_length,
                               uint16_t *kdf_id,uint16_t *aead_id);
bool htls_ech_hpke_receiver_init(hhpke_context_ex_t *context,const htls_ech_config_t *config,
                                 const uint8_t *private_key,size_t private_key_length,
                                 const uint8_t *enc,size_t enc_length,
                                 uint16_t kdf_id,uint16_t aead_id);
#ifdef __cplusplus
}
#endif

#define client_ticket ticket_state->htls_tls_ticket
#define client_ticket_length ticket_state->htls_tls_length
#define peer_client_key_type client_auth_state->peer_client_key_type
#define peer_client_pss client_auth_state->peer_client_pss
#define peer_client_key client_auth_state->peer_client_key
#define peer_client_gost_curve client_auth_state->peer_client_gost_curve
#define peer_client_gost_public_key client_auth_state->peer_client_gost_public_key
#define peer_client_gost_public_key_length client_auth_state->peer_client_gost_public_key_length
#define peer_client_spki client_auth_state->peer_client_spki
#define peer_client_spki_length client_auth_state->peer_client_spki_length

#define tls13_client_hs_secret tls13_state->client_hs_secret
#define tls13_server_hs_secret tls13_state->server_hs_secret
#define tls13_client_ap_secret tls13_state->client_ap_secret
#define tls13_server_ap_secret tls13_state->server_ap_secret
#define tls13_client_finished_key tls13_state->client_finished_key
#define tls13_server_finished_key tls13_state->server_finished_key
#define tls13_master_secret tls13_state->master_secret
#define tls13_handshake_secret tls13_state->handshake_secret
#define tls13_exporter_master_secret tls13_state->exporter_master_secret
#define tls13_read_traffic_secret tls13_state->read_traffic_secret
#define tls13_write_traffic_secret tls13_state->write_traffic_secret
#define tls13_hash_length tls13_state->hash_length
#define tls13_key_length tls13_state->key_length
#define tls13_read_generation tls13_state->read_generation
#define tls13_write_generation tls13_state->write_generation
#define tls13_peer_public_key tls13_state->peer_public_key
#define tls13_peer_public_key_length tls13_state->peer_public_key_length
#define tls13_peer_group tls13_state->peer_group
#define tls13_shared_secret tls13_state->shared_secret
#define tls13_shared_secret_length tls13_state->shared_secret_length
#define tls13_private_key tls13_state->private_key
#define tls13_private_key_length tls13_state->private_key_length
#define tls13_public_key tls13_state->public_key
#define tls13_public_key_length tls13_state->public_key_length
#define tls13_supported_groups tls13_state->supported_groups
#define tls13_supported_group_count tls13_state->supported_group_count
#define tls13_hrr_group tls13_state->hrr_group
#define tls13_replay_nonce tls13_state->replay_nonce
#define tls13_replay_nonce_length tls13_state->replay_nonce_length
#define tls13_hrr_cookie tls13_state->hrr_cookie
#define tls13_hrr_cookie_length tls13_state->hrr_cookie_length
#define tls13_key_share_groups tls13_state->key_share_groups
#define tls13_key_share_private tls13_state->key_share_private
#define tls13_key_share_private_lengths tls13_state->key_share_private_lengths
#define tls13_key_share_public tls13_state->key_share_public
#define tls13_key_share_public_lengths tls13_state->key_share_public_lengths
#define tls13_key_share_count tls13_state->key_share_count
#define tls13_peer_sig_algs tls13_state->peer_sig_algs
#define tls13_peer_sig_alg_count tls13_state->peer_sig_alg_count
#define tls13_selected_sig_alg tls13_state->selected_sig_alg
#define tls13_client_cert_sig_algs tls13_state->client_cert_sig_algs
#define tls13_client_cert_sig_alg_count tls13_state->client_cert_sig_alg_count
#define tls13_cert_sig_algs tls13_state->cert_sig_algs
#define tls13_cert_sig_alg_count tls13_state->cert_sig_alg_count
#define tls13_psk tls13_state->psk_state->psk
#define tls13_psk_length tls13_state->psk_state->psk_length
#define tls13_resume_secret tls13_state->psk_state->resume_secret
#define tls13_resume_nonce tls13_state->psk_state->resume_nonce
#define tls13_resume_nonce_length tls13_state->psk_state->resume_nonce_length
#define tls13_resume_age_add tls13_state->psk_state->resume_age_add
#define tls13_resume_timestamp tls13_state->psk_state->resume_timestamp
#define tls13_resume_lifetime tls13_state->psk_state->resume_lifetime
#define tls13_max_early_data tls13_state->psk_state->max_early_data
#define tls13_resume_cipher_suite tls13_state->psk_state->resume_cipher_suite
#define tls13_resume_prf_hash tls13_state->psk_state->resume_prf_hash
#define tls13_resumption_secret tls13_state->psk_state->resumption_secret
#define tls13_resumption_secret_length tls13_state->psk_state->resumption_secret_length
#define tls13_nst_nonce tls13_state->psk_state->nst_nonce
#define tls13_nst_nonce_length tls13_state->psk_state->nst_nonce_length

#if !defined(__cplusplus)
static bool htls_context_apply_server_certificate(htls_context_t *context,const char *server_name,bool tls13);
#endif

typedef struct
{
    const uint8_t *htls_tls_data;
    size_t htls_tls_length;
    size_t htls_tls_offset;
    struct
    {
        unsigned ok:1;
    } flags;
}   htls_reader_t;

typedef struct
{
    uint8_t *htls_tls_data;
    size_t htls_tls_capacity;
    size_t htls_tls_length;
    struct
    {
        unsigned ok:1;
    } flags;
}   htls_writer_t;

#if !defined(__cplusplus)
static htls_result_t h_htls_dtls_resume_handshake_send(htls_context_t *context);
static bool htls_tls13_pha_client_handle(htls_context_t *context,const uint8_t *message,size_t message_length);
static bool htls_tls13_pha_server_handle(htls_context_t *context,const uint8_t *message,size_t message_length);
static htls_result_t htls_tls13_pha_client_continue(htls_context_t *context);
#endif

static inline bool htls_ct_equal(const uint8_t *a,const uint8_t *b,size_t length)
{
    uint8_t difference=0;
    for(size_t i=0; i<length; i++)
    {
        difference|=(uint8_t)(a[i]^b[i]);
    }
    return difference==0;
}

static inline bool htls_tls_config_has_psk(const htls_tls_config_t *config)
{
    if(config==NULL)
    {
        return false;
    }
    return ((config->psk!=NULL) && (config->psk_length>0))
           || ((config->psk_entries!=NULL) && (config->psk_entry_count>0));
}

static inline bool htls_tls_config_psk_select(const htls_tls_config_t *config,const uint8_t **identity,size_t *identity_length,const uint8_t **psk,size_t *psk_length)
{
    if(config==NULL)
    {
        return false;
    }
    if((config->psk_entries!=NULL) && (config->psk_entry_count>0))
    {
        const htls_psk_entry_t *entry=&config->psk_entries[0];
        if((entry->psk!=NULL) && (entry->psk_length>0))
        {
            *identity=entry->identity;
            *identity_length=entry->identity_length;
            *psk=entry->psk;
            *psk_length=entry->psk_length;
            return true;
        }
    }
    if((config->psk!=NULL) && (config->psk_length>0))
    {
        *identity=config->psk_identity;
        *identity_length=config->psk_identity_length;
        *psk=config->psk;
        *psk_length=config->psk_length;
        return true;
    }
    return false;
}

static inline bool htls_tls_config_psk_lookup(const htls_tls_config_t *config,const uint8_t *identity,size_t identity_length,const uint8_t **psk,size_t *psk_length)
{
    if(config==NULL)
    {
        return false;
    }
    const uint8_t *found_psk=NULL;
    size_t found_length=0;
    if((config->psk_entries!=NULL) && (config->psk_entry_count>0))
    {
        for(size_t i=0; i<config->psk_entry_count; i++)
        {
            const htls_psk_entry_t *entry=&config->psk_entries[i];
            if((entry->psk==NULL) || (entry->psk_length==0))
            {
                continue;
            }
            bool available=(entry->identity_length==identity_length);
            bool match=available && ((identity_length==0) || htls_ct_equal(entry->identity,identity,identity_length));
            if(match)
            {
                found_psk=entry->psk;
                found_length=entry->psk_length;
            }
        }
    }
    if(found_psk==NULL)
    {
        bool available=(config->psk_identity_length==identity_length);
        bool match=available && (config->psk!=NULL) && (config->psk_length>0)
                   && ((identity_length==0) || htls_ct_equal(config->psk_identity,identity,identity_length));
        if(match)
        {
            found_psk=config->psk;
            found_length=config->psk_length;
        }
    }
    if(found_psk==NULL)
    {
        return false;
    }
    *psk=found_psk;
    *psk_length=found_length;
    return true;
}

#endif // __HTLS_INTERNAL_H__
