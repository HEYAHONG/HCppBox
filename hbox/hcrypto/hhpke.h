/* HPKE (RFC 9180) minimal: X25519 + HKDF-SHA256 + AES-GCM/ChaCha20-Poly1305. */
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
#define HHPKE_KEM_X25519 0x0020
#define HHPKE_KDF_SHA256 0x0001
#define HHPKE_AEAD_AES128_GCM 0x0001
#define HHPKE_AEAD_AES256_GCM 0x0002
#define HHPKE_AEAD_CHACHA20_POLY1305 0x0003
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
bool hhpke_setup_sender(hhpke_context_t *ctx,uint8_t enc[32],const uint8_t pkR[32],uint8_t mode,const uint8_t *psk,size_t psk_length,const uint8_t *psk_id,size_t psk_id_length,const uint8_t *info,size_t info_length,uint16_t aead_id);
bool hhpke_setup_sender_derand(hhpke_context_t *ctx,uint8_t enc[32],const uint8_t pkR[32],const uint8_t skE[32],uint8_t mode,const uint8_t *psk,size_t psk_length,const uint8_t *psk_id,size_t psk_id_length,const uint8_t *info,size_t info_length,uint16_t aead_id);
bool hhpke_setup_receiver(hhpke_context_t *ctx,const uint8_t enc[32],const uint8_t skR[32],uint8_t mode,const uint8_t *psk,size_t psk_length,const uint8_t *psk_id,size_t psk_id_length,const uint8_t *info,size_t info_length,uint16_t aead_id);
bool hhpke_seal(hhpke_context_t *ctx,const uint8_t *aad,size_t aad_length,const uint8_t *pt,size_t pt_length,uint8_t *ct);
bool hhpke_open(hhpke_context_t *ctx,const uint8_t *aad,size_t aad_length,const uint8_t *ct,size_t ct_length,uint8_t *pt);
bool hhpke_export(const hhpke_context_t *ctx,const uint8_t *exporter_context,size_t exporter_context_length,uint8_t *out,size_t out_length);
void hhpke_cleanup(hhpke_context_t *ctx);
#ifdef __cplusplus
}
#endif
#endif
