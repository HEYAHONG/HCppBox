/* HPKE (RFC 9180): X25519 + HKDF-SHA256/384/512 + AES-GCM/ChaCha20-Poly1305/ExportOnly. */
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
#define HHPKE_KEM_X25519 0x0020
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

bool hhpke_setup_sender_auth(hhpke_context_ex_t *ctx,uint8_t enc[32],const uint8_t pkR[32],const uint8_t skS[32],uint16_t kdf_id,uint16_t aead_id,const uint8_t *info,size_t info_length);
bool hhpke_setup_sender_auth_derand(hhpke_context_ex_t *ctx,uint8_t enc[32],const uint8_t pkR[32],const uint8_t skE[32],const uint8_t skS[32],uint16_t kdf_id,uint16_t aead_id,const uint8_t *info,size_t info_length);
bool hhpke_setup_receiver_auth(hhpke_context_ex_t *ctx,const uint8_t enc[32],const uint8_t skR[32],const uint8_t pkS[32],uint16_t kdf_id,uint16_t aead_id,const uint8_t *info,size_t info_length);
bool hhpke_setup_sender_auth_psk(hhpke_context_ex_t *ctx,uint8_t enc[32],const uint8_t pkR[32],const uint8_t skS[32],uint16_t kdf_id,uint16_t aead_id,const uint8_t *psk,size_t psk_length,const uint8_t *psk_id,size_t psk_id_length,const uint8_t *info,size_t info_length);
bool hhpke_setup_sender_auth_psk_derand(hhpke_context_ex_t *ctx,uint8_t enc[32],const uint8_t pkR[32],const uint8_t skE[32],const uint8_t skS[32],uint16_t kdf_id,uint16_t aead_id,const uint8_t *psk,size_t psk_length,const uint8_t *psk_id,size_t psk_id_length,const uint8_t *info,size_t info_length);
bool hhpke_setup_receiver_auth_psk(hhpke_context_ex_t *ctx,const uint8_t enc[32],const uint8_t skR[32],const uint8_t pkS[32],uint16_t kdf_id,uint16_t aead_id,const uint8_t *psk,size_t psk_length,const uint8_t *psk_id,size_t psk_id_length,const uint8_t *info,size_t info_length);
#ifdef __cplusplus
}
#endif
#endif
