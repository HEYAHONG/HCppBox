/* HPKE (RFC 9180): X25519/X448/P-256/P-384/P-521 + HKDF-SHA256/384/512 + AES-GCM/ChaCha20-Poly1305/ExportOnly. */
#ifndef __HHPKE_H__
#define __HHPKE_H__
#include "stdint.h"
#include "stddef.h"
#include "stdbool.h"
#include "haes.h"
#ifdef __cplusplus
extern "C" {
#endif
#define HHPKE_MODE_BASE 0
#define HHPKE_MODE_PSK  1
#define HHPKE_MODE_AUTH 2
#define HHPKE_MODE_AUTH_PSK 3
#define HHPKE_KEM_P256   0x0010
#define HHPKE_KEM_P384   0x0011
#define HHPKE_KEM_P521   0x0012
#define HHPKE_KEM_X25519 0x0020
#define HHPKE_KEM_X448   0x0021
#define HHPKE_KDF_SHA256 0x0001
#define HHPKE_KDF_SHA384 0x0002
#define HHPKE_KDF_SHA512 0x0003
#define HHPKE_AEAD_AES128_GCM 0x0001
#define HHPKE_AEAD_AES256_GCM 0x0002
#define HHPKE_AEAD_CHACHA20_POLY1305 0x0003
#define HHPKE_AEAD_EXPORT_ONLY 0xFFFF
#define HHPKE_MAX_KEY_LENGTH 32
#define HHPKE_MAX_NONCE_LENGTH 12
#define HHPKE_MAX_EXPORTER_SECRET_LENGTH 64
#define HHPKE_MAX_KEM_ENC_LENGTH 133
#define HHPKE_MAX_KEM_PRIVATE_KEY_LENGTH 66
#define HHPKE_MAX_KEM_SHARED_SECRET_LENGTH 64
/* 套件字符串最长长度(含结尾NUL)。 */
#define HHPKE_SUITE_STRING_MAX_LENGTH 64

/* 套件组件名称(OpenSSL HPKE命名，解析时大小写不敏感并接受数值同义词)。 */
#define HHPKE_KEM_NAME_P256 "P-256"
#define HHPKE_KEM_NAME_P384 "P-384"
#define HHPKE_KEM_NAME_P521 "P-521"
#define HHPKE_KEM_NAME_X25519 "X25519"
#define HHPKE_KEM_NAME_X448 "X448"
#define HHPKE_KDF_NAME_SHA256 "hkdf-sha256"
#define HHPKE_KDF_NAME_SHA384 "hkdf-sha384"
#define HHPKE_KDF_NAME_SHA512 "hkdf-sha512"
#define HHPKE_AEAD_NAME_AES128_GCM "aes-128-gcm"
#define HHPKE_AEAD_NAME_AES256_GCM "aes-256-gcm"
#define HHPKE_AEAD_NAME_CHACHA20_POLY1305 "chacha20-poly1305"
#define HHPKE_AEAD_NAME_EXPORT_ONLY "exporter"

typedef struct
{
    uint16_t kem_id;
    uint16_t kdf_id;
    uint16_t aead_id;
} hhpke_suite_t;

#define HHPKE_SUITE_DEFAULT {HHPKE_KEM_X25519,HHPKE_KDF_SHA256,HHPKE_AEAD_AES128_GCM}
typedef struct
{
    uint8_t mode;
    uint16_t aead_id;
    uint8_t key[32];
    uint8_t base_nonce[12];
    uint8_t exporter_secret[32];
    uint64_t sequence;
    haes_gcm_context_t gcm;
    bool gcm_ready;
} hhpke_context_t;

/*
 * 扩展上下文：在保持旧hhpke_context_t ABI不变的前提下，
 * 支持KDF切换（SHA256/SHA384/SHA512）与ExportOnly模式。
 */
typedef struct
{
    uint8_t mode;
    uint16_t kdf_id;
    uint16_t aead_id;
    uint8_t key[HHPKE_MAX_KEY_LENGTH];
    uint8_t base_nonce[HHPKE_MAX_NONCE_LENGTH];
    uint8_t exporter_secret[HHPKE_MAX_EXPORTER_SECRET_LENGTH];
    size_t key_length;
    size_t exporter_secret_length;
    uint64_t sequence;
    haes_gcm_context_t gcm;
    bool gcm_ready;
    uint16_t kem_id;
} hhpke_context_ex_t;

bool hhpke_setup_sender(hhpke_context_t *ctx,uint8_t enc[32],const uint8_t pkR[32],uint8_t mode,const uint8_t *psk,size_t psk_length,const uint8_t *psk_id,size_t psk_id_length,const uint8_t *info,size_t info_length,uint16_t aead_id);
bool hhpke_setup_sender_derand(hhpke_context_t *ctx,uint8_t enc[32],const uint8_t pkR[32],const uint8_t skE[32],uint8_t mode,const uint8_t *psk,size_t psk_length,const uint8_t *psk_id,size_t psk_id_length,const uint8_t *info,size_t info_length,uint16_t aead_id);
bool hhpke_setup_receiver(hhpke_context_t *ctx,const uint8_t enc[32],const uint8_t skR[32],uint8_t mode,const uint8_t *psk,size_t psk_length,const uint8_t *psk_id,size_t psk_id_length,const uint8_t *info,size_t info_length,uint16_t aead_id);
bool hhpke_seal(hhpke_context_t *ctx,const uint8_t *aad,size_t aad_length,const uint8_t *pt,size_t pt_length,uint8_t *ct);
bool hhpke_open(hhpke_context_t *ctx,const uint8_t *aad,size_t aad_length,const uint8_t *ct,size_t ct_length,uint8_t *pt);
bool hhpke_export(const hhpke_context_t *ctx,const uint8_t *exporter_context,size_t exporter_context_length,uint8_t *out,size_t out_length);
void hhpke_cleanup(hhpke_context_t *ctx);

bool hhpke_setup_sender_ex(hhpke_context_ex_t *ctx,uint8_t enc[32],const uint8_t pkR[32],uint8_t mode,uint16_t kdf_id,uint16_t aead_id,const uint8_t *psk,size_t psk_length,const uint8_t *psk_id,size_t psk_id_length,const uint8_t *info,size_t info_length,const uint8_t *skS);
bool hhpke_setup_sender_derand_ex(hhpke_context_ex_t *ctx,uint8_t enc[32],const uint8_t pkR[32],const uint8_t skE[32],uint8_t mode,uint16_t kdf_id,uint16_t aead_id,const uint8_t *psk,size_t psk_length,const uint8_t *psk_id,size_t psk_id_length,const uint8_t *info,size_t info_length,const uint8_t *skS);
bool hhpke_setup_receiver_ex(hhpke_context_ex_t *ctx,const uint8_t enc[32],const uint8_t skR[32],uint8_t mode,uint16_t kdf_id,uint16_t aead_id,const uint8_t *psk,size_t psk_length,const uint8_t *psk_id,size_t psk_id_length,const uint8_t *info,size_t info_length,const uint8_t *pkS);
bool hhpke_seal_ex(hhpke_context_ex_t *ctx,const uint8_t *aad,size_t aad_length,const uint8_t *pt,size_t pt_length,uint8_t *ct);
bool hhpke_open_ex(hhpke_context_ex_t *ctx,const uint8_t *aad,size_t aad_length,const uint8_t *ct,size_t ct_length,uint8_t *pt);
bool hhpke_export_ex(const hhpke_context_ex_t *ctx,const uint8_t *exporter_context,size_t exporter_context_length,uint8_t *out,size_t out_length);
void hhpke_cleanup_ex(hhpke_context_ex_t *ctx);

/* P-256/384/521公钥与enc均为未压缩SEC1格式(0x04||X||Y)。 */
size_t hhpke_kem_enc_length(uint16_t kem_id);
size_t hhpke_kem_private_key_length(uint16_t kem_id);
size_t hhpke_kem_shared_secret_length(uint16_t kem_id);
bool hhpke_kem_keygen(uint16_t kem_id,uint8_t *public_key,size_t public_key_length,uint8_t *private_key,size_t private_key_length);
bool hhpke_kem_public_key_from_private(uint16_t kem_id,const uint8_t *private_key,size_t private_key_length,uint8_t *public_key,size_t public_key_length);
bool hhpke_setup_sender_kem_ex(hhpke_context_ex_t *ctx,uint8_t *enc,size_t enc_length,const uint8_t *pkR,size_t pkR_length,uint16_t kem_id,uint8_t mode,uint16_t kdf_id,uint16_t aead_id,const uint8_t *psk,size_t psk_length,const uint8_t *psk_id,size_t psk_id_length,const uint8_t *info,size_t info_length,const uint8_t *skS,size_t skS_length);
bool hhpke_setup_sender_kem_derand_ex(hhpke_context_ex_t *ctx,uint8_t *enc,size_t enc_length,const uint8_t *pkR,size_t pkR_length,const uint8_t *skE,size_t skE_length,uint16_t kem_id,uint8_t mode,uint16_t kdf_id,uint16_t aead_id,const uint8_t *psk,size_t psk_length,const uint8_t *psk_id,size_t psk_id_length,const uint8_t *info,size_t info_length,const uint8_t *skS,size_t skS_length);
bool hhpke_setup_receiver_kem_ex(hhpke_context_ex_t *ctx,const uint8_t *enc,size_t enc_length,const uint8_t *skR,size_t skR_length,uint16_t kem_id,uint8_t mode,uint16_t kdf_id,uint16_t aead_id,const uint8_t *psk,size_t psk_length,const uint8_t *psk_id,size_t psk_id_length,const uint8_t *info,size_t info_length,const uint8_t *pkS,size_t pkS_length);

bool hhpke_setup_sender_auth(hhpke_context_ex_t *ctx,uint8_t enc[32],const uint8_t pkR[32],const uint8_t skS[32],uint16_t kdf_id,uint16_t aead_id,const uint8_t *info,size_t info_length);
bool hhpke_setup_sender_auth_derand(hhpke_context_ex_t *ctx,uint8_t enc[32],const uint8_t pkR[32],const uint8_t skE[32],const uint8_t skS[32],uint16_t kdf_id,uint16_t aead_id,const uint8_t *info,size_t info_length);
bool hhpke_setup_receiver_auth(hhpke_context_ex_t *ctx,const uint8_t enc[32],const uint8_t skR[32],const uint8_t pkS[32],uint16_t kdf_id,uint16_t aead_id,const uint8_t *info,size_t info_length);
bool hhpke_setup_sender_auth_psk(hhpke_context_ex_t *ctx,uint8_t enc[32],const uint8_t pkR[32],const uint8_t skS[32],uint16_t kdf_id,uint16_t aead_id,const uint8_t *psk,size_t psk_length,const uint8_t *psk_id,size_t psk_id_length,const uint8_t *info,size_t info_length);
bool hhpke_setup_sender_auth_psk_derand(hhpke_context_ex_t *ctx,uint8_t enc[32],const uint8_t pkR[32],const uint8_t skE[32],const uint8_t skS[32],uint16_t kdf_id,uint16_t aead_id,const uint8_t *psk,size_t psk_length,const uint8_t *psk_id,size_t psk_id_length,const uint8_t *info,size_t info_length);
bool hhpke_setup_receiver_auth_psk(hhpke_context_ex_t *ctx,const uint8_t enc[32],const uint8_t skR[32],const uint8_t pkS[32],uint16_t kdf_id,uint16_t aead_id,const uint8_t *psk,size_t psk_length,const uint8_t *psk_id,size_t psk_id_length,const uint8_t *info,size_t info_length);

/* 工具接口：套件/模式/名称/长度查询，非法参数返回false/0/NULL。 */
const char *hhpke_kem_name(uint16_t kem_id);
const char *hhpke_kdf_name(uint16_t kdf_id);
const char *hhpke_aead_name(uint16_t aead_id);
bool hhpke_kem_from_name(const char *name,uint16_t *kem_id);
bool hhpke_kdf_from_name(const char *name,uint16_t *kdf_id);
bool hhpke_aead_from_name(const char *name,uint16_t *aead_id);
bool hhpke_suite_from_ids(uint16_t kem_id,uint16_t kdf_id,uint16_t aead_id,hhpke_suite_t *suite);
bool hhpke_suite_is_valid(const hhpke_suite_t *suite);
bool hhpke_suite_from_string(const char *string,hhpke_suite_t *suite);
bool hhpke_suite_to_string(const hhpke_suite_t *suite,char *buffer,size_t buffer_length);
bool hhpke_mode_is_supported(const hhpke_suite_t *suite,uint8_t mode);
bool hhpke_get_suite(const hhpke_context_t *ctx,hhpke_suite_t *suite);
bool hhpke_get_suite_ex(const hhpke_context_ex_t *ctx,hhpke_suite_t *suite);
size_t hhpke_kem_public_key_length(uint16_t kem_id);
size_t hhpke_kdf_output_length(uint16_t kdf_id);
size_t hhpke_aead_key_length(uint16_t aead_id);
size_t hhpke_aead_nonce_length(uint16_t aead_id);
size_t hhpke_aead_tag_length(uint16_t aead_id);
size_t hhpke_suite_public_key_size(const hhpke_suite_t *suite);
size_t hhpke_suite_encapsulation_size(const hhpke_suite_t *suite);
size_t hhpke_suite_private_key_size(const hhpke_suite_t *suite);
size_t hhpke_suite_shared_secret_size(const hhpke_suite_t *suite);
size_t hhpke_suite_aead_key_size(const hhpke_suite_t *suite);
size_t hhpke_suite_aead_nonce_size(const hhpke_suite_t *suite);
size_t hhpke_suite_aead_tag_size(const hhpke_suite_t *suite);
#ifdef __cplusplus
}
#endif
#endif
