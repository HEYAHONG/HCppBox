/***************************************************************
 * Name:      hgost.h
 * Purpose:   声明GOST算法接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-16
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HGOST_H__
#define __HGOST_H__
#include "stdint.h"
#include "stddef.h"
#include "stdbool.h"

#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#define HGOST_KEY_SIZE          32
#define HGOST_MAX_BLOCK_SIZE    16
#define HGOST_MAX_HASH_SIZE     64

#define HGOST_TLSTREE_MODE_CTR_OMAC 0
#define HGOST_TLSTREE_MODE_MGM_S    1
#define HGOST_TLSTREE_MODE_MGM_L    2

/*
 * GOST R 34.12-2015 Magma（64位分组）
 */
typedef struct hmagma_context hmagma_context_t;
struct hmagma_context
{
    uint32_t key[8];
};

bool hmagma_set_key(hmagma_context_t *ctx,const uint8_t key[HGOST_KEY_SIZE]);
bool hmagma_encrypt_block(const hmagma_context_t *ctx,const uint8_t in[8],uint8_t out[8]);
bool hmagma_decrypt_block(const hmagma_context_t *ctx,const uint8_t in[8],uint8_t out[8]);
bool hmagma_ecb_crypt(const hmagma_context_t *ctx,const uint8_t *in,uint8_t *out,size_t length,bool enc);

/*
 * GOST R 34.12-2015 Kuznyechik（128位分组）
 */
typedef struct hkuznyechik_context hkuznyechik_context_t;
struct hkuznyechik_context
{
    uint8_t round_keys[10][16];
};

bool hkuznyechik_set_key(hkuznyechik_context_t *ctx,const uint8_t key[HGOST_KEY_SIZE]);
bool hkuznyechik_encrypt_block(const hkuznyechik_context_t *ctx,const uint8_t in[16],uint8_t out[16]);
bool hkuznyechik_decrypt_block(const hkuznyechik_context_t *ctx,const uint8_t in[16],uint8_t out[16]);
bool hkuznyechik_ecb_crypt(const hkuznyechik_context_t *ctx,const uint8_t *in,uint8_t *out,size_t length,bool enc);

/*
 * GOST 28147-89（id-tc26-gost-28147-param-Z参数集）
 */
typedef struct hgost28147_context hgost28147_context_t;
struct hgost28147_context
{
    uint32_t key[8];
};

bool hgost28147_set_key(hgost28147_context_t *ctx,const uint8_t key[HGOST_KEY_SIZE]);
bool hgost28147_encrypt_block(const hgost28147_context_t *ctx,const uint8_t in[8],uint8_t out[8]);
bool hgost28147_decrypt_block(const hgost28147_context_t *ctx,const uint8_t in[8],uint8_t out[8]);
bool hgost28147_ecb_crypt(const hgost28147_context_t *ctx,const uint8_t *in,uint8_t *out,size_t length,bool enc);
bool hgost28147_key_meshing(hgost28147_context_t *ctx,uint8_t *iv);
bool hgost28147_cp_diversify(const uint8_t key[HGOST_KEY_SIZE],const uint8_t ukm[8],uint8_t output[HGOST_KEY_SIZE]);

/* 统计流模式上下文（跨消息连续使用，每1024字节key meshing） */
typedef struct hgost28147_cnt_context hgost28147_cnt_context_t;
struct hgost28147_cnt_context
{
    hgost28147_context_t cipher;
    uint8_t iv[8];
    uint8_t buffer[8];
    size_t buffer_pos;
    size_t count;
    bool started;
};

bool hgost28147_cnt_init(hgost28147_cnt_context_t *ctx,const uint8_t key[HGOST_KEY_SIZE],const uint8_t iv[8]);
bool hgost28147_cnt_crypt(hgost28147_cnt_context_t *ctx,const uint8_t *in,uint8_t *out,size_t length);

typedef struct hgost28147_imit_context hgost28147_imit_context_t;
struct hgost28147_imit_context
{
    hgost28147_context_t cipher;
    uint8_t state[8];
    uint8_t partial[8];
    size_t partial_length;
    size_t count;
    size_t total_length;
};

bool hgost28147_imit_init(hgost28147_imit_context_t *ctx,const uint8_t key[HGOST_KEY_SIZE],const uint8_t iv[8]);
bool hgost28147_imit_update(hgost28147_imit_context_t *ctx,const uint8_t *data,size_t length);
bool hgost28147_imit_final(const hgost28147_imit_context_t *ctx,uint8_t mac[4]);

/*
 * 通用分组密码抽象（用于OMAC/CTR/MGM及TLS套件）
 */
typedef enum
{
    HGOST_CIPHER_MAGMA = 0,
    HGOST_CIPHER_KUZNYECHIK = 1,
    HGOST_CIPHER_GOST28147 = 2
}   hgost_cipher_t;

typedef struct hgost_block_context hgost_block_context_t;
struct hgost_block_context
{
    hgost_cipher_t cipher;
    size_t block_size;
    union
    {
        hmagma_context_t magma;
        hkuznyechik_context_t kuznyechik;
        hgost28147_context_t gost28147;
    } ctx;
};

size_t hgost_block_size(hgost_cipher_t cipher);
bool hgost_block_set_key(hgost_block_context_t *ctx,hgost_cipher_t cipher,const uint8_t key[HGOST_KEY_SIZE]);
bool hgost_block_encrypt(const hgost_block_context_t *ctx,const uint8_t *in,uint8_t *out);

/*
 * OMAC（CMAC）上下文
 */
typedef struct hgost_omac_context hgost_omac_context_t;
struct hgost_omac_context
{
    hgost_block_context_t cipher;
    uint8_t k1[HGOST_MAX_BLOCK_SIZE];
    uint8_t k2[HGOST_MAX_BLOCK_SIZE];
    uint8_t state[HGOST_MAX_BLOCK_SIZE];
    uint8_t last[HGOST_MAX_BLOCK_SIZE];
    size_t last_length;
};

bool hgost_omac_init(hgost_omac_context_t *ctx,hgost_cipher_t cipher,const uint8_t key[HGOST_KEY_SIZE]);
void hgost_omac_update(hgost_omac_context_t *ctx,const uint8_t *data,size_t length);
void hgost_omac_final(const hgost_omac_context_t *ctx,uint8_t *mac);
bool hgost_omac(hgost_cipher_t cipher,const uint8_t key[HGOST_KEY_SIZE],const uint8_t *data,size_t length,uint8_t *mac);

/*
 * CTR/CTR-ACPKM
 */
bool hgost_ctr_crypt(const hgost_block_context_t *ctx,const uint8_t *iv,size_t iv_length,const uint8_t *in,uint8_t *out,size_t length);
bool hgost_ctr_acpkm_crypt(const uint8_t key[HGOST_KEY_SIZE],hgost_cipher_t cipher,size_t section_size,const uint8_t *icn,size_t icn_length,const uint8_t *in,uint8_t *out,size_t length);

/*
 * MGM AEAD（RFC 9058/RFC 9367）
 */
bool hgost_mgm_encrypt(const hgost_block_context_t *ctx,const uint8_t *nonce,size_t nonce_length,const uint8_t *aad,size_t aad_length,const uint8_t *in,size_t length,uint8_t *out,uint8_t *tag);
bool hgost_mgm_decrypt(const hgost_block_context_t *ctx,const uint8_t *nonce,size_t nonce_length,const uint8_t *aad,size_t aad_length,const uint8_t *in,size_t length,const uint8_t *tag,uint8_t *out);

/*
 * GOST R 34.11-2012 Streebog
 */
typedef uint8_t hstreebog256_hash_t[32];
typedef uint8_t hstreebog512_hash_t[64];
typedef uint8_t hstreebog_message_block_t[64];

typedef struct hstreebog_context hstreebog_context_t;
typedef struct hstreebog_context hstreebog256_context_t;
typedef struct hstreebog_context hstreebog512_context_t;
struct hstreebog_context
{
    uint64_t h[8];
    uint64_t N[8];
    uint64_t Sigma[8];
    uint8_t buffer[64];
    size_t buffer_length;
    bool is512;
};

int hstreebog256_starts(hstreebog256_context_t *ctx);
int hstreebog256_update(hstreebog256_context_t *ctx,const uint8_t *input,size_t ilen);
int hstreebog256_finish(hstreebog256_context_t *ctx,hstreebog256_hash_t output);
int hstreebog256(const uint8_t *input,size_t ilen,hstreebog256_hash_t output);

int hstreebog512_starts(hstreebog512_context_t *ctx);
int hstreebog512_update(hstreebog512_context_t *ctx,const uint8_t *input,size_t ilen);
int hstreebog512_finish(hstreebog512_context_t *ctx,hstreebog512_hash_t output);
int hstreebog512(const uint8_t *input,size_t ilen,hstreebog512_hash_t output);

/*
 * KDF/PRF/TLSTREE
 */
bool hgost_kdf_tree_gost3411_2012_256(const uint8_t key[HGOST_KEY_SIZE],const uint8_t *label,size_t label_length,const uint8_t *seed,size_t seed_length,size_t representation,uint8_t *output,size_t output_length);
bool hgost_kdf_gost3411_2012_256(const uint8_t key[HGOST_KEY_SIZE],const uint8_t *label,size_t label_length,const uint8_t *seed,size_t seed_length,uint8_t output[32]);
bool hgost_prf_tls_gost3411_2012_256(const uint8_t *secret,size_t secret_length,const uint8_t *label,size_t label_length,const uint8_t *seed,size_t seed_length,uint8_t *output,size_t output_length);
bool hgost_prf_tls_gost3411_2012_512(const uint8_t *secret,size_t secret_length,const uint8_t *label,size_t label_length,const uint8_t *seed,size_t seed_length,uint8_t *output,size_t output_length);
bool hgost_tlstree(const uint8_t key[HGOST_KEY_SIZE],uint64_t sequence,hgost_cipher_t cipher,int mode,uint8_t output[HGOST_KEY_SIZE]);

/*
 * GOST R 34.10-2012椭圆曲线、签名与VKO
 */
#define HGOST_CURVE_BYTES_MAX   64
#define HGOST_SIGNATURE_BYTES_MAX 128

typedef enum
{
    HGOST_CURVE_UNKNOWN = -1,
    HGOST_CURVE_GC256A = 0,
    HGOST_CURVE_GC256B = 1,
    HGOST_CURVE_GC256C = 2,
    HGOST_CURVE_GC256D = 3,
    HGOST_CURVE_GC512A = 4,
    HGOST_CURVE_GC512B = 5,
    HGOST_CURVE_GC512C = 6,
    HGOST_CURVE_GC512_TEST = 7
}   hgost_curve_id_t;

typedef struct hgost_curve hgost_curve_t;
struct hgost_curve
{
    hgost_curve_id_t id;
    uint16_t tls_group;
    uint16_t signature_scheme;
    size_t bytes;
    uint8_t cofactor;
    const uint8_t *p;
    const uint8_t *a;
    const uint8_t *b;
    const uint8_t *q;
    const uint8_t *x;
    const uint8_t *y;
    const uint8_t *oid;
    size_t oid_length;
};

const hgost_curve_t *hgost_curve_get(hgost_curve_id_t id);
bool hgost_curve_id_from_oid(const uint8_t *oid,size_t oid_length,hgost_curve_id_t *id);

/*
 * 曲线参数须来自hgost_curve_get返回的内置曲线描述符(或其等价副本),
 * bytes仅支持32/64;以下输出接口失败时清零非NULL输出。
 * VKO的ukm_length不超过HGOST_CURVE_BYTES_MAX;空或全零UKM按1处理,
 * 超过曲线字节数的UKM按完整值对曲线阶取模。
 */
bool hgost_public_key_from_private(const hgost_curve_t *curve,const uint8_t *private_key,uint8_t *public_key);
bool hgost_public_key_check(const hgost_curve_t *curve,const uint8_t *public_key);
bool hgost_keygen(const hgost_curve_t *curve,uint8_t *public_key,uint8_t *private_key);
bool hgost_sign_digest(const hgost_curve_t *curve,const uint8_t *private_key,const uint8_t *digest,size_t digest_length,const uint8_t *random,uint8_t *signature);
bool hgost_verify_digest(const hgost_curve_t *curve,const uint8_t *public_key,const uint8_t *digest,size_t digest_length,const uint8_t *signature);
bool hgost_sign(const hgost_curve_t *curve,const uint8_t *private_key,const uint8_t *message,size_t message_length,const uint8_t *random,uint8_t *signature);
bool hgost_verify(const hgost_curve_t *curve,const uint8_t *public_key,const uint8_t *message,size_t message_length,const uint8_t *signature);
bool hgost_vko_gost3410_2012_256(const hgost_curve_t *curve,const uint8_t *private_key,const uint8_t *public_key,const uint8_t *ukm,size_t ukm_length,uint8_t output[32]);
bool hgost_vko_gost3410_2012_512(const hgost_curve_t *curve,const uint8_t *private_key,const uint8_t *public_key,const uint8_t *ukm,size_t ukm_length,uint8_t output[64]);
bool hgost_ecdh(const hgost_curve_t *curve,const uint8_t *private_key,const uint8_t *public_key,uint8_t *shared_x);

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __HGOST_H__
