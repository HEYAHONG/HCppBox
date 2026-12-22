/***************************************************************
 * Name:      hhsm_mechanism.c
 * Purpose:   实现hhsm机制元数据、策略、参数复制与操作引擎分发
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-20
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hhsm_object_internal.h"
#include "hhsm_mechanism_internal.h"

typedef struct hhsm_mech_meta
{
    hhsm_mechanism_t mechanism;
    uint32_t flags;
    uint64_t kinds;
    uint16_t min_key_length;
    uint16_t max_key_length;
    uint16_t block_size;
    uint16_t iv_length;
    uint16_t tag_length;
    uint16_t output_length;
} hhsm_mech_meta_t;

#define HHSM_K_DIGEST   HHSM_MECH_KIND_BIT(HHSM_OPERATION_KIND_DIGEST)
#define HHSM_K_ENC      HHSM_MECH_KIND_BIT(HHSM_OPERATION_KIND_ENCRYPT)
#define HHSM_K_DEC      HHSM_MECH_KIND_BIT(HHSM_OPERATION_KIND_DECRYPT)
#define HHSM_K_SIGN     HHSM_MECH_KIND_BIT(HHSM_OPERATION_KIND_SIGN)
#define HHSM_K_VERIFY   HHSM_MECH_KIND_BIT(HHSM_OPERATION_KIND_VERIFY)
#define HHSM_K_DERIVE   HHSM_MECH_KIND_BIT(HHSM_OPERATION_KIND_DERIVE)
#define HHSM_K_WRAP     HHSM_MECH_KIND_BIT(HHSM_OPERATION_KIND_WRAP)
#define HHSM_K_UNWRAP   HHSM_MECH_KIND_BIT(HHSM_OPERATION_KIND_UNWRAP)
#define HHSM_K_RANDOM   HHSM_MECH_KIND_BIT(HHSM_OPERATION_KIND_RANDOM)

#define HHSM_MF_AEAD    (HHSM_MECH_FLAG_CIPHER|HHSM_MECH_FLAG_AEAD|HHSM_MECH_FLAG_KEYED|HHSM_MECH_FLAG_STREAMING)
#define HHSM_MF_BLOCK   (HHSM_MECH_FLAG_CIPHER|HHSM_MECH_FLAG_KEYED|HHSM_MECH_FLAG_STREAMING)
#define HHSM_MF_CIPHER  (HHSM_MECH_FLAG_CIPHER|HHSM_MECH_FLAG_KEYED)
#define HHSM_MF_HASH    (HHSM_MECH_FLAG_DIGEST|HHSM_MECH_FLAG_STREAMING)
#define HHSM_MF_XOF     (HHSM_MECH_FLAG_DIGEST|HHSM_MECH_FLAG_XOF|HHSM_MECH_FLAG_STREAMING)
#define HHSM_MF_MAC     (HHSM_MECH_FLAG_MAC|HHSM_MECH_FLAG_KEYED|HHSM_MECH_FLAG_STREAMING)
#define HHSM_MF_MAC1    (HHSM_MECH_FLAG_MAC|HHSM_MECH_FLAG_KEYED)
#define HHSM_MF_KDF     (HHSM_MECH_FLAG_KDF)
#define HHSM_MF_DRBG    (HHSM_MECH_FLAG_DRBG|HHSM_MECH_FLAG_RANDOM)

#define HHSM_KM(mech,flags,kinds,mink,maxk,blk,iv,tag,out) \
    { (mech),(flags),(kinds),(uint16_t)(mink),(uint16_t)(maxk),(uint16_t)(blk),(uint16_t)(iv),(uint16_t)(tag),(uint16_t)(out) }

static const hhsm_mech_meta_t hhsm_mech_meta_table[]=
{
    /* AES */
    HHSM_KM(HHSM_MECH_AES_ECB,HHSM_MF_BLOCK,HHSM_K_ENC|HHSM_K_DEC,16,32,16,0,0,0),
    HHSM_KM(HHSM_MECH_AES_CBC,HHSM_MF_BLOCK,HHSM_K_ENC|HHSM_K_DEC,16,32,16,16,0,0),
    HHSM_KM(HHSM_MECH_AES_CTR,HHSM_MF_BLOCK,HHSM_K_ENC|HHSM_K_DEC,16,32,16,16,0,0),
    HHSM_KM(HHSM_MECH_AES_CFB,HHSM_MF_BLOCK,HHSM_K_ENC|HHSM_K_DEC,16,32,16,16,0,0),
    HHSM_KM(HHSM_MECH_AES_OFB,HHSM_MF_BLOCK,HHSM_K_ENC|HHSM_K_DEC,16,32,16,16,0,0),
    HHSM_KM(HHSM_MECH_AES_GCM,HHSM_MF_AEAD,HHSM_K_ENC|HHSM_K_DEC,16,32,16,12,16,0),
    HHSM_KM(HHSM_MECH_AES_CCM,HHSM_MF_AEAD,HHSM_K_ENC|HHSM_K_DEC,16,32,16,12,16,0),
    HHSM_KM(HHSM_MECH_AES_OCB,HHSM_MF_AEAD,HHSM_K_ENC|HHSM_K_DEC,16,32,16,12,16,0),
    HHSM_KM(HHSM_MECH_AES_SIV,HHSM_MF_AEAD,HHSM_K_ENC|HHSM_K_DEC,32,64,16,0,16,0),
    HHSM_KM(HHSM_MECH_AES_GCM_SIV,HHSM_MF_AEAD,HHSM_K_ENC|HHSM_K_DEC,16,32,16,12,16,0),
    HHSM_KM(HHSM_MECH_AES_EAX,HHSM_MF_AEAD,HHSM_K_ENC|HHSM_K_DEC,16,32,16,12,16,0),
    HHSM_KM(HHSM_MECH_AES_XTS,HHSM_MF_CIPHER,HHSM_K_ENC|HHSM_K_DEC,32,64,16,16,0,0),
    HHSM_KM(HHSM_MECH_AES_CTS,HHSM_MF_CIPHER,HHSM_K_ENC|HHSM_K_DEC,16,32,16,16,0,0),
    HHSM_KM(HHSM_MECH_AES_KEY_WRAP,HHSM_MF_CIPHER,HHSM_K_ENC|HHSM_K_DEC|HHSM_K_WRAP|HHSM_K_UNWRAP,16,32,8,0,8,0),
    HHSM_KM(HHSM_MECH_AES_KEY_WRAP_PAD,HHSM_MF_CIPHER,HHSM_K_ENC|HHSM_K_DEC|HHSM_K_WRAP|HHSM_K_UNWRAP,16,32,8,0,8,0),
    HHSM_KM(HHSM_MECH_DES3_KEY_WRAP,HHSM_MF_CIPHER|HHSM_MECH_FLAG_LEGACY,HHSM_K_ENC|HHSM_K_DEC|HHSM_K_WRAP|HHSM_K_UNWRAP,24,24,8,0,8,0),
    /* ARIA */
    HHSM_KM(HHSM_MECH_ARIA_ECB,HHSM_MF_BLOCK,HHSM_K_ENC|HHSM_K_DEC,16,32,16,0,0,0),
    HHSM_KM(HHSM_MECH_ARIA_CBC,HHSM_MF_BLOCK,HHSM_K_ENC|HHSM_K_DEC,16,32,16,16,0,0),
    HHSM_KM(HHSM_MECH_ARIA_CTR,HHSM_MF_BLOCK,HHSM_K_ENC|HHSM_K_DEC,16,32,16,16,0,0),
    HHSM_KM(HHSM_MECH_ARIA_CFB,HHSM_MF_BLOCK,HHSM_K_ENC|HHSM_K_DEC,16,32,16,16,0,0),
    HHSM_KM(HHSM_MECH_ARIA_OFB,HHSM_MF_BLOCK,HHSM_K_ENC|HHSM_K_DEC,16,32,16,16,0,0),
    HHSM_KM(HHSM_MECH_ARIA_GCM,HHSM_MF_AEAD,HHSM_K_ENC|HHSM_K_DEC,16,32,16,12,16,0),
    HHSM_KM(HHSM_MECH_ARIA_CCM,HHSM_MF_AEAD,HHSM_K_ENC|HHSM_K_DEC,16,32,16,12,16,0),
    /* Camellia */
    HHSM_KM(HHSM_MECH_CAMELLIA_ECB,HHSM_MF_BLOCK,HHSM_K_ENC|HHSM_K_DEC,16,32,16,0,0,0),
    HHSM_KM(HHSM_MECH_CAMELLIA_CBC,HHSM_MF_BLOCK,HHSM_K_ENC|HHSM_K_DEC,16,32,16,16,0,0),
    HHSM_KM(HHSM_MECH_CAMELLIA_CTR,HHSM_MF_BLOCK,HHSM_K_ENC|HHSM_K_DEC,16,32,16,16,0,0),
    HHSM_KM(HHSM_MECH_CAMELLIA_CFB,HHSM_MF_BLOCK,HHSM_K_ENC|HHSM_K_DEC,16,32,16,16,0,0),
    HHSM_KM(HHSM_MECH_CAMELLIA_OFB,HHSM_MF_BLOCK,HHSM_K_ENC|HHSM_K_DEC,16,32,16,16,0,0),
    HHSM_KM(HHSM_MECH_CAMELLIA_GCM,HHSM_MF_AEAD,HHSM_K_ENC|HHSM_K_DEC,16,32,16,12,16,0),
    /* SM4 */
    HHSM_KM(HHSM_MECH_SM4_ECB,HHSM_MF_BLOCK,HHSM_K_ENC|HHSM_K_DEC,16,16,16,0,0,0),
    HHSM_KM(HHSM_MECH_SM4_CBC,HHSM_MF_BLOCK,HHSM_K_ENC|HHSM_K_DEC,16,16,16,16,0,0),
    HHSM_KM(HHSM_MECH_SM4_CTR,HHSM_MF_BLOCK,HHSM_K_ENC|HHSM_K_DEC,16,16,16,16,0,0),
    HHSM_KM(HHSM_MECH_SM4_CFB,HHSM_MF_BLOCK,HHSM_K_ENC|HHSM_K_DEC,16,16,16,16,0,0),
    HHSM_KM(HHSM_MECH_SM4_OFB,HHSM_MF_BLOCK,HHSM_K_ENC|HHSM_K_DEC,16,16,16,16,0,0),
    HHSM_KM(HHSM_MECH_SM4_GCM,HHSM_MF_AEAD,HHSM_K_ENC|HHSM_K_DEC,16,16,16,12,16,0),
    HHSM_KM(HHSM_MECH_SM4_CCM,HHSM_MF_AEAD,HHSM_K_ENC|HHSM_K_DEC,16,16,16,12,16,0),
    HHSM_KM(HHSM_MECH_SM4_XTS,HHSM_MF_CIPHER,HHSM_K_ENC|HHSM_K_DEC,32,32,16,16,0,0),
    /* legacy/weak block ciphers */
    HHSM_KM(HHSM_MECH_DES_ECB,HHSM_MF_BLOCK|HHSM_MECH_FLAG_WEAK|HHSM_MECH_FLAG_LEGACY,HHSM_K_ENC|HHSM_K_DEC,8,8,8,0,0,0),
    HHSM_KM(HHSM_MECH_DES_CBC,HHSM_MF_BLOCK|HHSM_MECH_FLAG_WEAK|HHSM_MECH_FLAG_LEGACY,HHSM_K_ENC|HHSM_K_DEC,8,8,8,8,0,0),
    HHSM_KM(HHSM_MECH_DES3_ECB,HHSM_MF_BLOCK|HHSM_MECH_FLAG_LEGACY,HHSM_K_ENC|HHSM_K_DEC,24,24,8,0,0,0),
    HHSM_KM(HHSM_MECH_DES3_CBC,HHSM_MF_BLOCK|HHSM_MECH_FLAG_LEGACY,HHSM_K_ENC|HHSM_K_DEC,24,24,8,8,0,0),
    HHSM_KM(HHSM_MECH_DESX_ECB,HHSM_MF_BLOCK|HHSM_MECH_FLAG_WEAK|HHSM_MECH_FLAG_LEGACY,HHSM_K_ENC|HHSM_K_DEC,24,24,8,0,0,0),
    HHSM_KM(HHSM_MECH_DESX_CBC,HHSM_MF_BLOCK|HHSM_MECH_FLAG_WEAK|HHSM_MECH_FLAG_LEGACY,HHSM_K_ENC|HHSM_K_DEC,24,24,8,8,0,0),
    HHSM_KM(HHSM_MECH_BLOWFISH_ECB,HHSM_MF_BLOCK|HHSM_MECH_FLAG_LEGACY,HHSM_K_ENC|HHSM_K_DEC,4,56,8,0,0,0),
    HHSM_KM(HHSM_MECH_BLOWFISH_CBC,HHSM_MF_BLOCK|HHSM_MECH_FLAG_LEGACY,HHSM_K_ENC|HHSM_K_DEC,4,56,8,8,0,0),
    HHSM_KM(HHSM_MECH_CAST5_ECB,HHSM_MF_BLOCK|HHSM_MECH_FLAG_LEGACY,HHSM_K_ENC|HHSM_K_DEC,5,16,8,0,0,0),
    HHSM_KM(HHSM_MECH_CAST5_CBC,HHSM_MF_BLOCK|HHSM_MECH_FLAG_LEGACY,HHSM_K_ENC|HHSM_K_DEC,5,16,8,8,0,0),
    HHSM_KM(HHSM_MECH_IDEA_ECB,HHSM_MF_BLOCK|HHSM_MECH_FLAG_LEGACY,HHSM_K_ENC|HHSM_K_DEC,16,16,8,0,0,0),
    HHSM_KM(HHSM_MECH_IDEA_CBC,HHSM_MF_BLOCK|HHSM_MECH_FLAG_LEGACY,HHSM_K_ENC|HHSM_K_DEC,16,16,8,8,0,0),
    HHSM_KM(HHSM_MECH_RC2_ECB,HHSM_MF_BLOCK|HHSM_MECH_FLAG_WEAK|HHSM_MECH_FLAG_LEGACY,HHSM_K_ENC|HHSM_K_DEC,1,128,8,0,0,0),
    HHSM_KM(HHSM_MECH_RC2_CBC,HHSM_MF_BLOCK|HHSM_MECH_FLAG_WEAK|HHSM_MECH_FLAG_LEGACY,HHSM_K_ENC|HHSM_K_DEC,1,128,8,8,0,0),
    HHSM_KM(HHSM_MECH_RC2_CTR,HHSM_MF_BLOCK|HHSM_MECH_FLAG_WEAK|HHSM_MECH_FLAG_LEGACY,HHSM_K_ENC|HHSM_K_DEC,1,128,8,8,0,0),
    HHSM_KM(HHSM_MECH_RC2_CFB,HHSM_MF_BLOCK|HHSM_MECH_FLAG_WEAK|HHSM_MECH_FLAG_LEGACY,HHSM_K_ENC|HHSM_K_DEC,1,128,8,8,0,0),
    HHSM_KM(HHSM_MECH_RC2_OFB,HHSM_MF_BLOCK|HHSM_MECH_FLAG_WEAK|HHSM_MECH_FLAG_LEGACY,HHSM_K_ENC|HHSM_K_DEC,1,128,8,8,0,0),
    HHSM_KM(HHSM_MECH_RC5_ECB,HHSM_MF_BLOCK|HHSM_MECH_FLAG_LEGACY,HHSM_K_ENC|HHSM_K_DEC,1,255,8,0,0,0),
    HHSM_KM(HHSM_MECH_RC5_CBC,HHSM_MF_BLOCK|HHSM_MECH_FLAG_LEGACY,HHSM_K_ENC|HHSM_K_DEC,1,255,8,8,0,0),
    HHSM_KM(HHSM_MECH_SEED_ECB,HHSM_MF_BLOCK|HHSM_MECH_FLAG_LEGACY,HHSM_K_ENC|HHSM_K_DEC,16,16,16,0,0,0),
    HHSM_KM(HHSM_MECH_SEED_CBC,HHSM_MF_BLOCK|HHSM_MECH_FLAG_LEGACY,HHSM_K_ENC|HHSM_K_DEC,16,16,16,16,0,0),
    HHSM_KM(HHSM_MECH_SERPENT_ECB,HHSM_MF_BLOCK|HHSM_MECH_FLAG_LEGACY,HHSM_K_ENC|HHSM_K_DEC,16,32,16,0,0,0),
    HHSM_KM(HHSM_MECH_SERPENT_CBC,HHSM_MF_BLOCK|HHSM_MECH_FLAG_LEGACY,HHSM_K_ENC|HHSM_K_DEC,16,32,16,16,0,0),
    HHSM_KM(HHSM_MECH_SERPENT_CTR,HHSM_MF_BLOCK|HHSM_MECH_FLAG_LEGACY,HHSM_K_ENC|HHSM_K_DEC,16,32,16,16,0,0),
    HHSM_KM(HHSM_MECH_SERPENT_CFB,HHSM_MF_BLOCK|HHSM_MECH_FLAG_LEGACY,HHSM_K_ENC|HHSM_K_DEC,16,32,16,16,0,0),
    HHSM_KM(HHSM_MECH_SERPENT_OFB,HHSM_MF_BLOCK|HHSM_MECH_FLAG_LEGACY,HHSM_K_ENC|HHSM_K_DEC,16,32,16,16,0,0),
    HHSM_KM(HHSM_MECH_TWOFISH_ECB,HHSM_MF_BLOCK|HHSM_MECH_FLAG_LEGACY,HHSM_K_ENC|HHSM_K_DEC,16,32,16,0,0,0),
    HHSM_KM(HHSM_MECH_TWOFISH_CBC,HHSM_MF_BLOCK|HHSM_MECH_FLAG_LEGACY,HHSM_K_ENC|HHSM_K_DEC,16,32,16,16,0,0),
    HHSM_KM(HHSM_MECH_TWOFISH_CTR,HHSM_MF_BLOCK|HHSM_MECH_FLAG_LEGACY,HHSM_K_ENC|HHSM_K_DEC,16,32,16,16,0,0),
    HHSM_KM(HHSM_MECH_TWOFISH_CFB,HHSM_MF_BLOCK|HHSM_MECH_FLAG_LEGACY,HHSM_K_ENC|HHSM_K_DEC,16,32,16,16,0,0),
    HHSM_KM(HHSM_MECH_TWOFISH_OFB,HHSM_MF_BLOCK|HHSM_MECH_FLAG_LEGACY,HHSM_K_ENC|HHSM_K_DEC,16,32,16,16,0,0),
    /* stream/other */
    HHSM_KM(HHSM_MECH_CHACHA20,HHSM_MF_BLOCK,HHSM_K_ENC|HHSM_K_DEC,32,32,1,12,0,0),
    HHSM_KM(HHSM_MECH_SALSA20,HHSM_MF_BLOCK,HHSM_K_ENC|HHSM_K_DEC,32,32,1,8,0,0),
    HHSM_KM(HHSM_MECH_RC4,HHSM_MF_BLOCK|HHSM_MECH_FLAG_WEAK|HHSM_MECH_FLAG_LEGACY,HHSM_K_ENC|HHSM_K_DEC,1,256,1,0,0,0),
    HHSM_KM(HHSM_MECH_RC4_HMAC_MD5,HHSM_MF_CIPHER|HHSM_MECH_FLAG_WEAK|HHSM_MECH_FLAG_LEGACY,HHSM_K_ENC|HHSM_K_DEC,16,256,1,0,16,0),
    HHSM_KM(HHSM_MECH_NULL_CIPHER,HHSM_MECH_FLAG_CIPHER|HHSM_MECH_FLAG_STREAMING,HHSM_K_ENC|HHSM_K_DEC,0,0,1,0,0,0),
    HHSM_KM(HHSM_MECH_ASCON_AEAD128,HHSM_MF_AEAD,HHSM_K_ENC|HHSM_K_DEC,16,16,16,16,16,0),
    HHSM_KM(HHSM_MECH_CHACHA20_POLY1305,HHSM_MF_AEAD,HHSM_K_ENC|HHSM_K_DEC,32,32,16,12,16,0),
    HHSM_KM(HHSM_MECH_MAGMA_ECB,HHSM_MF_BLOCK|HHSM_MECH_FLAG_LEGACY,HHSM_K_ENC|HHSM_K_DEC,32,32,8,0,0,0),
    HHSM_KM(HHSM_MECH_KUZNYECHIK_ECB,HHSM_MF_BLOCK|HHSM_MECH_FLAG_LEGACY,HHSM_K_ENC|HHSM_K_DEC,32,32,16,0,0,0),
    HHSM_KM(HHSM_MECH_GOST28147_ECB,HHSM_MF_BLOCK|HHSM_MECH_FLAG_LEGACY,HHSM_K_ENC|HHSM_K_DEC,32,32,8,0,0,0),
    HHSM_KM(HHSM_MECH_MAGMA_CTR,HHSM_MF_BLOCK|HHSM_MECH_FLAG_LEGACY,HHSM_K_ENC|HHSM_K_DEC,32,32,8,8,0,0),
    HHSM_KM(HHSM_MECH_KUZNYECHIK_CTR,HHSM_MF_BLOCK|HHSM_MECH_FLAG_LEGACY,HHSM_K_ENC|HHSM_K_DEC,32,32,16,16,0,0),
    HHSM_KM(HHSM_MECH_MAGMA_MGM,HHSM_MF_AEAD|HHSM_MECH_FLAG_LEGACY,HHSM_K_ENC|HHSM_K_DEC,32,32,8,8,16,0),
    HHSM_KM(HHSM_MECH_KUZNYECHIK_MGM,HHSM_MF_AEAD|HHSM_MECH_FLAG_LEGACY,HHSM_K_ENC|HHSM_K_DEC,32,32,16,16,16,0),
    HHSM_KM(HHSM_MECH_GOST28147_CNT,HHSM_MF_BLOCK|HHSM_MECH_FLAG_LEGACY,HHSM_K_ENC|HHSM_K_DEC,32,32,1,8,0,0),
    /* digest */
    HHSM_KM(HHSM_MECH_SHA256,HHSM_MF_HASH,HHSM_K_DIGEST,0,0,64,0,0,32),
    HHSM_KM(HHSM_MECH_SHA384,HHSM_MF_HASH,HHSM_K_DIGEST,0,0,128,0,0,48),
    HHSM_KM(HHSM_MECH_SHA512,HHSM_MF_HASH,HHSM_K_DIGEST,0,0,128,0,0,64),
    HHSM_KM(HHSM_MECH_SHA3_256,HHSM_MF_HASH,HHSM_K_DIGEST,0,0,136,0,0,32),
    HHSM_KM(HHSM_MECH_SHA3_224,HHSM_MF_HASH,HHSM_K_DIGEST,0,0,144,0,0,28),
    HHSM_KM(HHSM_MECH_SHA3_384,HHSM_MF_HASH,HHSM_K_DIGEST,0,0,104,0,0,48),
    HHSM_KM(HHSM_MECH_SHA3_512,HHSM_MF_HASH,HHSM_K_DIGEST,0,0,72,0,0,64),
    HHSM_KM(HHSM_MECH_SHA3_SHAKE128,HHSM_MF_XOF,HHSM_K_DIGEST,0,0,168,0,0,0),
    HHSM_KM(HHSM_MECH_SHA3_SHAKE256,HHSM_MF_XOF,HHSM_K_DIGEST,0,0,136,0,0,0),
    HHSM_KM(HHSM_MECH_SHA1,HHSM_MF_HASH|HHSM_MECH_FLAG_WEAK|HHSM_MECH_FLAG_LEGACY,HHSM_K_DIGEST,0,0,64,0,0,20),
    HHSM_KM(HHSM_MECH_SHA224,HHSM_MF_HASH,HHSM_K_DIGEST,0,0,64,0,0,28),
    HHSM_KM(HHSM_MECH_SHA512_224,HHSM_MF_HASH,HHSM_K_DIGEST,0,0,128,0,0,28),
    HHSM_KM(HHSM_MECH_SHA512_256,HHSM_MF_HASH,HHSM_K_DIGEST,0,0,128,0,0,32),
    HHSM_KM(HHSM_MECH_MD4,HHSM_MF_HASH|HHSM_MECH_FLAG_WEAK|HHSM_MECH_FLAG_LEGACY,HHSM_K_DIGEST,0,0,64,0,0,16),
    HHSM_KM(HHSM_MECH_MD5,HHSM_MF_HASH|HHSM_MECH_FLAG_WEAK|HHSM_MECH_FLAG_LEGACY,HHSM_K_DIGEST,0,0,64,0,0,16),
    HHSM_KM(HHSM_MECH_MD2,HHSM_MF_HASH|HHSM_MECH_FLAG_WEAK|HHSM_MECH_FLAG_LEGACY,HHSM_K_DIGEST,0,0,16,0,0,16),
    HHSM_KM(HHSM_MECH_MDC2,HHSM_MF_HASH|HHSM_MECH_FLAG_WEAK|HHSM_MECH_FLAG_LEGACY,HHSM_K_DIGEST,0,0,8,0,0,16),
    HHSM_KM(HHSM_MECH_WHIRLPOOL,HHSM_MF_HASH|HHSM_MECH_FLAG_LEGACY,HHSM_K_DIGEST,0,0,64,0,0,64),
    HHSM_KM(HHSM_MECH_BLAKE2B,HHSM_MF_XOF,HHSM_K_DIGEST,0,0,128,0,0,64),
    HHSM_KM(HHSM_MECH_BLAKE2S,HHSM_MF_XOF,HHSM_K_DIGEST,0,0,64,0,0,32),
    HHSM_KM(HHSM_MECH_CSHAKE128,HHSM_MF_XOF,HHSM_K_DIGEST,0,0,168,0,0,0),
    HHSM_KM(HHSM_MECH_CSHAKE256,HHSM_MF_XOF,HHSM_K_DIGEST,0,0,136,0,0,0),
    HHSM_KM(HHSM_MECH_TURBOSHAKE128,HHSM_MF_XOF,HHSM_K_DIGEST,0,0,168,0,0,0),
    HHSM_KM(HHSM_MECH_TURBOSHAKE256,HHSM_MF_XOF,HHSM_K_DIGEST,0,0,136,0,0,0),
    HHSM_KM(HHSM_MECH_KT128,HHSM_MF_XOF,HHSM_K_DIGEST,0,0,168,0,0,0),
    HHSM_KM(HHSM_MECH_KT256,HHSM_MF_XOF,HHSM_K_DIGEST,0,0,136,0,0,0),
    HHSM_KM(HHSM_MECH_RIPEMD160,HHSM_MF_HASH|HHSM_MECH_FLAG_WEAK|HHSM_MECH_FLAG_LEGACY,HHSM_K_DIGEST,0,0,64,0,0,20),
    HHSM_KM(HHSM_MECH_SM3,HHSM_MF_HASH,HHSM_K_DIGEST,0,0,64,0,0,32),
    HHSM_KM(HHSM_MECH_NULL_DIGEST,HHSM_MF_HASH,HHSM_K_DIGEST,0,0,1,0,0,0),
    HHSM_KM(HHSM_MECH_ASCON_HASH256,HHSM_MF_HASH,HHSM_K_DIGEST,0,0,8,0,0,32),
    HHSM_KM(HHSM_MECH_STREEBOG256,HHSM_MF_HASH,HHSM_K_DIGEST,0,0,64,0,0,32),
    HHSM_KM(HHSM_MECH_STREEBOG512,HHSM_MF_HASH,HHSM_K_DIGEST,0,0,64,0,0,64),
    /* HMAC */
    HHSM_KM(HHSM_MECH_HMAC_SHA256,HHSM_MF_MAC,HHSM_K_SIGN|HHSM_K_VERIFY,1,4096,64,0,0,32),
    HHSM_KM(HHSM_MECH_HMAC_SHA1,HHSM_MF_MAC|HHSM_MECH_FLAG_WEAK|HHSM_MECH_FLAG_LEGACY,HHSM_K_SIGN|HHSM_K_VERIFY,1,4096,64,0,0,20),
    HHSM_KM(HHSM_MECH_HMAC_SHA224,HHSM_MF_MAC,HHSM_K_SIGN|HHSM_K_VERIFY,1,4096,64,0,0,28),
    HHSM_KM(HHSM_MECH_HMAC_SHA384,HHSM_MF_MAC,HHSM_K_SIGN|HHSM_K_VERIFY,1,4096,128,0,0,48),
    HHSM_KM(HHSM_MECH_HMAC_SHA512,HHSM_MF_MAC,HHSM_K_SIGN|HHSM_K_VERIFY,1,4096,128,0,0,64),
    HHSM_KM(HHSM_MECH_HMAC_SHA3_224,HHSM_MF_MAC,HHSM_K_SIGN|HHSM_K_VERIFY,1,4096,144,0,0,28),
    HHSM_KM(HHSM_MECH_HMAC_SHA3_256,HHSM_MF_MAC,HHSM_K_SIGN|HHSM_K_VERIFY,1,4096,136,0,0,32),
    HHSM_KM(HHSM_MECH_HMAC_SHA3_384,HHSM_MF_MAC,HHSM_K_SIGN|HHSM_K_VERIFY,1,4096,104,0,0,48),
    HHSM_KM(HHSM_MECH_HMAC_SHA3_512,HHSM_MF_MAC,HHSM_K_SIGN|HHSM_K_VERIFY,1,4096,72,0,0,64),
    HHSM_KM(HHSM_MECH_HMAC_SM3,HHSM_MF_MAC,HHSM_K_SIGN|HHSM_K_VERIFY,1,4096,64,0,0,32),
    HHSM_KM(HHSM_MECH_HMAC_RIPEMD160,HHSM_MF_MAC|HHSM_MECH_FLAG_WEAK|HHSM_MECH_FLAG_LEGACY,HHSM_K_SIGN|HHSM_K_VERIFY,1,4096,64,0,0,20),
    HHSM_KM(HHSM_MECH_HMAC_MD5,HHSM_MF_MAC|HHSM_MECH_FLAG_WEAK|HHSM_MECH_FLAG_LEGACY,HHSM_K_SIGN|HHSM_K_VERIFY,1,4096,64,0,0,16),
    HHSM_KM(HHSM_MECH_HMAC_MD4,HHSM_MF_MAC|HHSM_MECH_FLAG_WEAK|HHSM_MECH_FLAG_LEGACY,HHSM_K_SIGN|HHSM_K_VERIFY,1,4096,64,0,0,16),
    HHSM_KM(HHSM_MECH_HMAC_STREEBOG256,HHSM_MF_MAC,HHSM_K_SIGN|HHSM_K_VERIFY,1,4096,64,0,0,32),
    HHSM_KM(HHSM_MECH_HMAC_STREEBOG512,HHSM_MF_MAC,HHSM_K_SIGN|HHSM_K_VERIFY,1,4096,64,0,0,64),
    /* other MAC */
    HHSM_KM(HHSM_MECH_CMAC_AES,HHSM_MF_MAC,HHSM_K_SIGN|HHSM_K_VERIFY,16,32,16,0,16,16),
    HHSM_KM(HHSM_MECH_CMAC_DES3,HHSM_MF_MAC|HHSM_MECH_FLAG_LEGACY,HHSM_K_SIGN|HHSM_K_VERIFY,24,24,8,0,8,8),
    HHSM_KM(HHSM_MECH_GMAC_AES,HHSM_MF_MAC1,HHSM_K_SIGN|HHSM_K_VERIFY,16,32,16,12,16,16),
    HHSM_KM(HHSM_MECH_KMAC128,HHSM_MF_MAC,HHSM_K_SIGN|HHSM_K_VERIFY,1,4096,168,0,0,0),
    HHSM_KM(HHSM_MECH_KMAC256,HHSM_MF_MAC,HHSM_K_SIGN|HHSM_K_VERIFY,1,4096,136,0,0,0),
    HHSM_KM(HHSM_MECH_POLY1305,HHSM_MF_MAC,HHSM_K_SIGN|HHSM_K_VERIFY,32,32,16,0,16,16),
    HHSM_KM(HHSM_MECH_UMAC,HHSM_MF_MAC1,HHSM_K_SIGN|HHSM_K_VERIFY,16,16,16,8,16,16),
    HHSM_KM(HHSM_MECH_SIPHASH,HHSM_MF_MAC,HHSM_K_SIGN|HHSM_K_VERIFY,16,16,8,0,8,8),
    HHSM_KM(HHSM_MECH_SIPHASH13,HHSM_MF_MAC,HHSM_K_SIGN|HHSM_K_VERIFY,16,16,8,0,8,8),
    HHSM_KM(HHSM_MECH_OMAC_GOST,HHSM_MF_MAC1|HHSM_MECH_FLAG_LEGACY,HHSM_K_SIGN|HHSM_K_VERIFY,32,32,16,0,8,0),
    HHSM_KM(HHSM_MECH_IMIT_GOST28147,HHSM_MF_MAC1|HHSM_MECH_FLAG_LEGACY,HHSM_K_SIGN|HHSM_K_VERIFY,32,32,8,8,4,4),
    /* KDF */
    HHSM_KM(HHSM_MECH_HKDF,HHSM_MF_KDF,HHSM_K_DERIVE,0,4096,64,0,0,0),
    HHSM_KM(HHSM_MECH_PBKDF2,HHSM_MF_KDF,HHSM_K_DERIVE,0,4096,64,0,0,0),
    HHSM_KM(HHSM_MECH_PBKDF1,HHSM_MF_KDF|HHSM_MECH_FLAG_LEGACY,HHSM_K_DERIVE,0,4096,64,0,0,0),
    HHSM_KM(HHSM_MECH_SCRYPT,HHSM_MF_KDF,HHSM_K_DERIVE,0,4096,64,0,0,0),
    HHSM_KM(HHSM_MECH_ARGON2_D,HHSM_MF_KDF,HHSM_K_DERIVE,0,4096,64,0,0,0),
    HHSM_KM(HHSM_MECH_ARGON2_I,HHSM_MF_KDF,HHSM_K_DERIVE,0,4096,64,0,0,0),
    HHSM_KM(HHSM_MECH_ARGON2_ID,HHSM_MF_KDF,HHSM_K_DERIVE,0,4096,64,0,0,0),
    HHSM_KM(HHSM_MECH_SSHKDF,HHSM_MF_KDF,HHSM_K_DERIVE,0,4096,64,0,0,0),
    HHSM_KM(HHSM_MECH_IKEV2KDF,HHSM_MF_KDF,HHSM_K_DERIVE,0,4096,64,0,0,0),
    HHSM_KM(HHSM_MECH_KRB5KDF,HHSM_MF_KDF,HHSM_K_DERIVE,0,4096,16,0,0,0),
    HHSM_KM(HHSM_MECH_SNMPKDF,HHSM_MF_KDF,HHSM_K_DERIVE,0,4096,64,0,0,0),
    HHSM_KM(HHSM_MECH_SRTPKDF,HHSM_MF_KDF,HHSM_K_DERIVE,0,4096,16,0,0,0),
    HHSM_KM(HHSM_MECH_PVKKDF,HHSM_MF_KDF|HHSM_MECH_FLAG_WEAK|HHSM_MECH_FLAG_LEGACY,HHSM_K_DERIVE,0,4096,64,0,0,0),
    HHSM_KM(HHSM_MECH_HMACDRBG_KDF,HHSM_MF_KDF,HHSM_K_DERIVE,0,4096,64,0,0,0),
    HHSM_KM(HHSM_MECH_KBKDF,HHSM_MF_KDF,HHSM_K_DERIVE,0,4096,64,0,0,0),
    HHSM_KM(HHSM_MECH_SSKDF,HHSM_MF_KDF,HHSM_K_DERIVE,0,4096,64,0,0,0),
    HHSM_KM(HHSM_MECH_X963KDF,HHSM_MF_KDF,HHSM_K_DERIVE,0,4096,64,0,0,0),
    HHSM_KM(HHSM_MECH_X942KDF,HHSM_MF_KDF,HHSM_K_DERIVE,0,4096,64,0,0,0),
    HHSM_KM(HHSM_MECH_TLS_PRF,HHSM_MF_KDF,HHSM_K_DERIVE,0,4096,64,0,0,0),
    /* asymmetric */
    HHSM_KM(HHSM_MECH_RSA_PKCS1_V15,HHSM_MECH_FLAG_ASYMMETRIC,HHSM_K_SIGN|HHSM_K_VERIFY|HHSM_K_ENC|HHSM_K_DEC,0,0,0,0,0,0),
    HHSM_KM(HHSM_MECH_RSA_PSS,HHSM_MECH_FLAG_ASYMMETRIC|HHSM_MECH_FLAG_SIGNATURE,HHSM_K_SIGN|HHSM_K_VERIFY,0,0,0,0,0,0),
    HHSM_KM(HHSM_MECH_RSA_OAEP,HHSM_MECH_FLAG_ASYMMETRIC,HHSM_K_ENC|HHSM_K_DEC,0,0,0,0,0,0),
    HHSM_KM(HHSM_MECH_RSA_RSASVE,HHSM_MECH_FLAG_ASYMMETRIC,HHSM_K_ENC|HHSM_K_DEC,0,0,0,0,0,0),
    HHSM_KM(HHSM_MECH_ECDSA,HHSM_MECH_FLAG_ASYMMETRIC|HHSM_MECH_FLAG_SIGNATURE,HHSM_K_SIGN|HHSM_K_VERIFY,0,0,0,0,0,0),
    HHSM_KM(HHSM_MECH_EDDSA,HHSM_MECH_FLAG_ASYMMETRIC|HHSM_MECH_FLAG_SIGNATURE,HHSM_K_SIGN|HHSM_K_VERIFY,0,0,0,0,0,0),
    HHSM_KM(HHSM_MECH_SM2,HHSM_MECH_FLAG_ASYMMETRIC,HHSM_K_SIGN|HHSM_K_VERIFY|HHSM_K_ENC|HHSM_K_DEC,0,0,0,0,0,0),
    HHSM_KM(HHSM_MECH_DSA,HHSM_MECH_FLAG_ASYMMETRIC|HHSM_MECH_FLAG_SIGNATURE,HHSM_K_SIGN|HHSM_K_VERIFY,0,0,0,0,0,0),
    HHSM_KM(HHSM_MECH_GOST_R3410_2012,HHSM_MECH_FLAG_ASYMMETRIC|HHSM_MECH_FLAG_SIGNATURE,HHSM_K_SIGN|HHSM_K_VERIFY,0,0,0,0,0,0),
    /* key agreement/KEM/HPKE */
    HHSM_KM(HHSM_MECH_ECDH,HHSM_MECH_FLAG_ASYMMETRIC|HHSM_MECH_FLAG_AGREEMENT,HHSM_K_DERIVE,0,0,0,0,0,0),
    HHSM_KM(HHSM_MECH_DH,HHSM_MECH_FLAG_ASYMMETRIC|HHSM_MECH_FLAG_AGREEMENT,HHSM_K_DERIVE,0,0,0,0,0,0),
    HHSM_KM(HHSM_MECH_X25519,HHSM_MECH_FLAG_ASYMMETRIC|HHSM_MECH_FLAG_AGREEMENT,HHSM_K_DERIVE,32,32,0,0,0,32),
    HHSM_KM(HHSM_MECH_X448,HHSM_MECH_FLAG_ASYMMETRIC|HHSM_MECH_FLAG_AGREEMENT,HHSM_K_DERIVE,56,56,0,0,0,56),
    HHSM_KM(HHSM_MECH_SM2_ECDH,HHSM_MECH_FLAG_ASYMMETRIC|HHSM_MECH_FLAG_AGREEMENT,HHSM_K_DERIVE,32,32,0,0,0,32),
    HHSM_KM(HHSM_MECH_GOST_VKO,HHSM_MECH_FLAG_ASYMMETRIC|HHSM_MECH_FLAG_AGREEMENT,HHSM_K_DERIVE,0,0,0,0,0,0),
    HHSM_KM(HHSM_MECH_KEM,HHSM_MECH_FLAG_ASYMMETRIC|HHSM_MECH_FLAG_KEYED|HHSM_MECH_FLAG_KEM,HHSM_K_ENC|HHSM_K_DEC|HHSM_K_DERIVE,0,0,0,0,0,0),
    HHSM_KM(HHSM_MECH_ML_KEM,HHSM_MECH_FLAG_ASYMMETRIC|HHSM_MECH_FLAG_KEYED|HHSM_MECH_FLAG_KEM|HHSM_MECH_FLAG_POST_QUANTUM,HHSM_K_ENC|HHSM_K_DEC,0,0,0,0,0,0),
    HHSM_KM(HHSM_MECH_FRODO_KEM,HHSM_MECH_FLAG_ASYMMETRIC|HHSM_MECH_FLAG_KEYED|HHSM_MECH_FLAG_KEM|HHSM_MECH_FLAG_POST_QUANTUM,HHSM_K_ENC|HHSM_K_DEC,0,0,0,0,0,0),
    HHSM_KM(HHSM_MECH_SNTRUP_KEM,HHSM_MECH_FLAG_ASYMMETRIC|HHSM_MECH_FLAG_KEYED|HHSM_MECH_FLAG_KEM|HHSM_MECH_FLAG_POST_QUANTUM,HHSM_K_ENC|HHSM_K_DEC,0,0,0,0,0,0),
    HHSM_KM(HHSM_MECH_HYBRID_KEM,HHSM_MECH_FLAG_ASYMMETRIC|HHSM_MECH_FLAG_KEYED|HHSM_MECH_FLAG_KEM|HHSM_MECH_FLAG_POST_QUANTUM,HHSM_K_ENC|HHSM_K_DEC,0,0,0,0,0,0),
    HHSM_KM(HHSM_MECH_HPKE,HHSM_MECH_FLAG_ASYMMETRIC|HHSM_MECH_FLAG_KEYED|HHSM_MECH_FLAG_HPKE,HHSM_K_ENC|HHSM_K_DEC,0,0,0,0,0,0),
    HHSM_KM(HHSM_MECH_ML_DSA,HHSM_MECH_FLAG_ASYMMETRIC|HHSM_MECH_FLAG_SIGNATURE|HHSM_MECH_FLAG_POST_QUANTUM,HHSM_K_SIGN|HHSM_K_VERIFY,0,0,0,0,0,0),
    HHSM_KM(HHSM_MECH_SLH_DSA,HHSM_MECH_FLAG_ASYMMETRIC|HHSM_MECH_FLAG_SIGNATURE|HHSM_MECH_FLAG_POST_QUANTUM,HHSM_K_SIGN|HHSM_K_VERIFY,0,0,0,0,0,0),
    HHSM_KM(HHSM_MECH_FALCON,HHSM_MECH_FLAG_ASYMMETRIC|HHSM_MECH_FLAG_SIGNATURE|HHSM_MECH_FLAG_POST_QUANTUM,HHSM_K_SIGN|HHSM_K_VERIFY,0,0,0,0,0,0),
    HHSM_KM(HHSM_MECH_LMS,HHSM_MECH_FLAG_ASYMMETRIC|HHSM_MECH_FLAG_SIGNATURE|HHSM_MECH_FLAG_STATEFUL|HHSM_MECH_FLAG_POST_QUANTUM,HHSM_K_SIGN|HHSM_K_VERIFY,0,0,0,0,0,0),
    HHSM_KM(HHSM_MECH_HSS,HHSM_MECH_FLAG_ASYMMETRIC|HHSM_MECH_FLAG_SIGNATURE|HHSM_MECH_FLAG_STATEFUL|HHSM_MECH_FLAG_POST_QUANTUM,HHSM_K_SIGN|HHSM_K_VERIFY,0,0,0,0,0,0),
    HHSM_KM(HHSM_MECH_XMSS,HHSM_MECH_FLAG_ASYMMETRIC|HHSM_MECH_FLAG_SIGNATURE|HHSM_MECH_FLAG_STATEFUL|HHSM_MECH_FLAG_POST_QUANTUM,HHSM_K_SIGN|HHSM_K_VERIFY,0,0,0,0,0,0),
    /* RNG/DRBG */
    HHSM_KM(HHSM_MECH_RANDOM,HHSM_MECH_FLAG_RANDOM|HHSM_MECH_FLAG_STREAMING,HHSM_K_RANDOM,0,0,1,0,0,0),
    HHSM_KM(HHSM_MECH_DRBG_CTR,HHSM_MF_DRBG,HHSM_K_RANDOM,0,0,16,0,0,0),
    HHSM_KM(HHSM_MECH_DRBG_HASH,HHSM_MF_DRBG,HHSM_K_RANDOM,0,0,64,0,0,0),
    HHSM_KM(HHSM_MECH_DRBG_HMAC,HHSM_MF_DRBG,HHSM_K_RANDOM,0,0,64,0,0,0)
};

#undef HHSM_KM

static const hhsm_mech_meta_t *hhsm_mech_find_meta(hhsm_mechanism_t mechanism)
{
    for(size_t i=0; i<(sizeof(hhsm_mech_meta_table)/sizeof(hhsm_mech_meta_table[0])); i++)
    {
        if(hhsm_mech_meta_table[i].mechanism==mechanism)
        {
            return &hhsm_mech_meta_table[i];
        }
    }
    return NULL;
}

size_t hhsm_mech_known_count(void)
{
    return sizeof(hhsm_mech_meta_table)/sizeof(hhsm_mech_meta_table[0]);
}

bool hhsm_mech_known_at(size_t index,hhsm_mechanism_t *mechanism)
{
    if((mechanism==NULL) || (index>=hhsm_mech_known_count()))
    {
        return false;
    }
    *mechanism=hhsm_mech_meta_table[index].mechanism;
    return true;
}

bool hhsm_mech_mechanism_known(hhsm_mechanism_t mechanism)
{
    if(hhsm_mech_find_meta(mechanism)!=NULL)
    {
        return true;
    }
    switch(mechanism)
    {
    case HHSM_MECH_NONE:
    case HHSM_MECH_ECDH:
    case HHSM_MECH_DH:
    case HHSM_MECH_KEM:
    case HHSM_MECH_ML_KEM:
    case HHSM_MECH_FRODO_KEM:
    case HHSM_MECH_SNTRUP_KEM:
    case HHSM_MECH_HYBRID_KEM:
    case HHSM_MECH_ML_DSA:
    case HHSM_MECH_SLH_DSA:
    case HHSM_MECH_FALCON:
    case HHSM_MECH_LMS:
    case HHSM_MECH_HSS:
    case HHSM_MECH_XMSS:
        return true;
    default:
        return false;
    }
}

bool hhsm_mech_lookup_info(hhsm_mechanism_t mechanism,hhsm_mechanism_info_t *info)
{
    const hhsm_mech_meta_t *meta=hhsm_mech_find_meta(mechanism);
    if(meta==NULL)
    {
        return false;
    }
    if(info!=NULL)
    {
        memset(info,0,sizeof(*info));
        info->struct_size=(uint32_t)sizeof(*info);
        info->flags=meta->flags;
        info->mechanism=meta->mechanism;
        info->supported_kinds=meta->kinds;
        info->min_key_length=meta->min_key_length;
        info->max_key_length=meta->max_key_length;
        info->block_size=meta->block_size;
        info->iv_length=meta->iv_length;
        info->tag_length=meta->tag_length;
        info->output_length=meta->output_length;
    }
    return true;
}

bool hhsm_mech_policy_allows(hhsm_mechanism_t mechanism,uint32_t policy_flags)
{
    const hhsm_mech_meta_t *meta=hhsm_mech_find_meta(mechanism);
    if(meta==NULL)
    {
        return false;
    }
    if(((meta->flags&HHSM_MECH_FLAG_WEAK)!=0U) &&
            ((policy_flags&HHSM_MECHANISM_POLICY_ALLOW_WEAK)==0U))
    {
        return false;
    }
    if(((meta->flags&HHSM_MECH_FLAG_LEGACY)!=0U) &&
            ((policy_flags&HHSM_MECHANISM_POLICY_ALLOW_LEGACY)==0U))
    {
        return false;
    }
    return true;
}

bool hhsm_mech_hash_policy_allows(hhsm_hash_algorithm_t hash,uint32_t policy_flags)
{
    switch(hash)
    {
    case HHSM_HASH_NONE:
        return true;
    case HHSM_HASH_MD2:
    case HHSM_HASH_MD4:
    case HHSM_HASH_MD5:
    case HHSM_HASH_SHA1:
    case HHSM_HASH_MDC2:
    case HHSM_HASH_RIPEMD160:
        return (policy_flags&HHSM_MECHANISM_POLICY_ALLOW_WEAK)!=0U;
    case HHSM_HASH_WHIRLPOOL:
        return (policy_flags&HHSM_MECHANISM_POLICY_ALLOW_LEGACY)!=0U;
    default:
        return true;
    }
}

bool hhsm_mech_params_policy_allows(const hhsm_mechanism_params_t *params,uint32_t policy_flags)
{
    if(params==NULL)
    {
        return false;
    }
    if(!hhsm_mech_policy_allows(params->mechanism,policy_flags))
    {
        return false;
    }
    if(!hhsm_mech_hash_policy_allows(params->hash,policy_flags)||
            !hhsm_mech_hash_policy_allows(params->mgf_hash,policy_flags)||
            !hhsm_mech_hash_policy_allows(params->prf_hash,policy_flags))
    {
        return false;
    }
    return true;
}

bool hhsm_mech_requires_key(hhsm_mechanism_t mechanism)
{
    const hhsm_mech_meta_t *meta=hhsm_mech_find_meta(mechanism);
    if(meta==NULL)
    {
        return false;
    }
    if((meta->flags&HHSM_MECH_FLAG_ASYMMETRIC)!=0U)
    {
        return true;
    }
    if((meta->flags&HHSM_MECH_FLAG_KDF)!=0U)
    {
        return false;
    }
    if((meta->flags&HHSM_MECH_FLAG_KEYED)==0U)
    {
        return false;
    }
    return (meta->flags&(HHSM_MECH_FLAG_CIPHER|HHSM_MECH_FLAG_MAC))!=0U;
}

bool hhsm_mech_is_supported_kind(hhsm_mechanism_t mechanism,hhsm_operation_kind_t kind)
{
    const hhsm_mech_meta_t *meta=hhsm_mech_find_meta(mechanism);
    if((meta==NULL) || (kind<=HHSM_OPERATION_KIND_NONE) || (kind>=32))
    {
        return false;
    }
    if((meta->kinds&HHSM_MECH_KIND_BIT(kind))==0U)
    {
        return false;
    }
    /* 非对称签名/加解密/协商按元数据声明的操作类型执行。 */
    if(((meta->flags&HHSM_MECH_FLAG_ASYMMETRIC)!=0U) &&
            ((kind!=HHSM_OPERATION_KIND_SIGN) && (kind!=HHSM_OPERATION_KIND_VERIFY) &&
             (kind!=HHSM_OPERATION_KIND_ENCRYPT) && (kind!=HHSM_OPERATION_KIND_DECRYPT) &&
             (kind!=HHSM_OPERATION_KIND_DERIVE)))
    {
        return false;
    }
    return true;
}

void *hhsm_mech_alloc(const hhsm_services_t *services,size_t size)
{
    if(size==0U)
    {
        size=1U;
    }
    if((services!=NULL) && (services->alloc!=NULL))
    {
        return services->alloc(size,services->mem_usr);
    }
    return hdefaults_malloc(size,NULL);
}

void hhsm_mech_free(const hhsm_services_t *services,void *ptr,size_t size)
{
    if(ptr==NULL)
    {
        return;
    }
    if(size>0U)
    {
        hsecure_zero(ptr,size);
    }
    if((services!=NULL) && (services->free!=NULL))
    {
        services->free(ptr,services->mem_usr);
    }
    else
    {
        hdefaults_free(ptr,NULL);
    }
}

void hhsm_mechanism_params_init(hhsm_mechanism_params_t *params)
{
    if(params==NULL)
    {
        return;
    }
    memset(params,0,sizeof(*params));
    params->struct_size=(uint32_t)sizeof(*params);
}

bool hhsm_mech_get_nonce(const hhsm_mechanism_params_t *params,const uint8_t **data,size_t *length)
{
    if((params==NULL) || (data==NULL) || (length==NULL))
    {
        return false;
    }
    if((params->nonce!=NULL) && (params->nonce_length>0U))
    {
        *data=params->nonce;
        *length=params->nonce_length;
        return true;
    }
    if((params->iv!=NULL) && (params->iv_length>0U))
    {
        *data=params->iv;
        *length=params->iv_length;
        return true;
    }
    *data=NULL;
    *length=0U;
    return false;
}

static hhsm_error_t hhsm_mech_owned_copy(hhsm_mech_context_t *ctx,const uint8_t *src,size_t length,
        const uint8_t **dst)
{
    if(dst==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    *dst=NULL;
    if(length==0U)
    {
        return HHSM_OK;
    }
    if(src==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if(ctx->owned_count>=HHSM_MECH_MAX_OWNED_BUFFERS)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    uint8_t *copy=(uint8_t *)hhsm_mech_alloc(&ctx->services,length);
    if(copy==NULL)
    {
        return HHSM_ERR_NO_MEMORY;
    }
    memcpy(copy,src,length);
    ctx->owned[ctx->owned_count]=copy;
    ctx->owned_lengths[ctx->owned_count]=length;
    ctx->owned_count++;
    *dst=copy;
    return HHSM_OK;
}

hhsm_error_t hhsm_mech_param_copy(hhsm_mech_context_t *ctx,const hhsm_mechanism_params_t *params)
{
    if((ctx==NULL) || (params==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    ctx->params=*params;
    hhsm_mechanism_params_t *p=&ctx->params;
    struct
    {
        const uint8_t *src;
        size_t length;
        const uint8_t **dst;
    } fields[]=
    {
        {params->nonce,params->nonce_length,&p->nonce},
        {params->iv,params->iv_length,&p->iv},
        {params->aad,params->aad_length,&p->aad},
        {params->tag,params->tag_length,&p->tag},
        {params->salt,params->salt_length,&p->salt},
        {params->info,params->info_length,&p->info},
        {params->label,params->label_length,&p->label},
        {params->context,params->context_length,&p->context},
        {params->id,params->id_length,&p->id},
        {params->custom,params->custom_length,&p->custom},
        {params->secret,params->secret_length,&p->secret},
        {params->ad,params->ad_length,&p->ad},
        {params->nonce2,params->nonce2_length,&p->nonce2},
        {params->info2,params->info2_length,&p->info2},
        {params->info3,params->info3_length,&p->info3},
        {params->spii,params->spii_length,&p->spii},
        {params->spir,params->spir_length,&p->spir},
        {params->dh_p,params->dh_p_length,&p->dh_p},
        {params->dh_g,params->dh_g_length,&p->dh_g},
        {params->dh_q,params->dh_q_length,&p->dh_q},
        {params->ukm,params->ukm_length,&p->ukm},
        {params->seed,params->seed_length,&p->seed},
        {params->randomizer,params->randomizer_length,&p->randomizer},
        {params->mu,params->mu_length,&p->mu}
    };
    for(size_t i=0; i<(sizeof(fields)/sizeof(fields[0])); i++)
    {
        hhsm_error_t err=hhsm_mech_owned_copy(ctx,fields[i].src,fields[i].length,fields[i].dst);
        if(err!=HHSM_OK)
        {
            return err;
        }
    }
    if(params->pss_salt!=NULL)
    {
        hhsm_error_t err=hhsm_mech_owned_copy(ctx,params->pss_salt,params->pss_salt_length,&p->pss_salt);
        if(err!=HHSM_OK)
        {
            return err;
        }
    }
    else
    {
        p->pss_salt=NULL;
    }
    return HHSM_OK;
}

hhsm_error_t hhsm_mech_validate_params(const hhsm_mechanism_params_t *params)
{
    if(params==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if(!hhsm_struct_size_ok(params->struct_size,sizeof(hhsm_mechanism_params_t)))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if((params->flags&~HHSM_PARAM_FLAG_MASK)!=0U)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if(!hhsm_mech_lookup_info(params->mechanism,NULL))
    {
        return HHSM_ERR_NOT_SUPPORTED;
    }
    if(!hhsm_mech_is_supported_kind(params->mechanism,params->kind))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if((params->output_length>HHSM_MECHANISM_MAX_OUTPUT_LENGTH))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if((params->aad_length>HHSM_MECHANISM_MAX_AAD_LENGTH) ||
            (params->salt_length>HHSM_MECHANISM_MAX_INPUT_LENGTH) ||
            (params->info_length>HHSM_MECHANISM_MAX_INPUT_LENGTH) ||
            (params->info2_length>HHSM_MECHANISM_MAX_INPUT_LENGTH) ||
            (params->info3_length>HHSM_MECHANISM_MAX_INPUT_LENGTH) ||
            (params->custom_length>HHSM_MECHANISM_MAX_INPUT_LENGTH) ||
            (params->context_length>HHSM_MECHANISM_MAX_INPUT_LENGTH) ||
            (params->nonce_length>HHSM_MECHANISM_MAX_INPUT_LENGTH) ||
            (params->nonce2_length>HHSM_MECHANISM_MAX_INPUT_LENGTH) ||
            (params->iv_length>HHSM_MECHANISM_MAX_INPUT_LENGTH) ||
            (params->tag_length>HHSM_MECHANISM_MAX_INPUT_LENGTH) ||
            (params->label_length>HHSM_MECHANISM_MAX_INPUT_LENGTH) ||
            (params->id_length>HHSM_MECHANISM_MAX_INPUT_LENGTH) ||
            (params->secret_length>HHSM_MECHANISM_MAX_INPUT_LENGTH) ||
            (params->ad_length>HHSM_MECHANISM_MAX_INPUT_LENGTH) ||
            (params->pss_salt_length>HHSM_MECHANISM_MAX_INPUT_LENGTH) ||
            (params->spii_length>HHSM_MECHANISM_MAX_INPUT_LENGTH) ||
            (params->spir_length>HHSM_MECHANISM_MAX_INPUT_LENGTH) ||
            (params->seed_length>HHSM_MECHANISM_MAX_INPUT_LENGTH) ||
            (params->randomizer_length>HHSM_MECHANISM_MAX_INPUT_LENGTH) ||
            (params->mu_length>HHSM_MECHANISM_MAX_INPUT_LENGTH) ||
            (params->dh_p_length>HHSM_MAX_DH_PARAM_BYTES) ||
            (params->dh_g_length>HHSM_MAX_DH_PARAM_BYTES) ||
            (params->dh_q_length>HHSM_MAX_DH_PARAM_BYTES) ||
            (params->ukm_length>HGOST_CURVE_BYTES_MAX) ||
            (params->hpke_mode>HHSM_HPKE_MODE_AUTH_PSK))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if(((params->nonce_length>0U)&&(params->nonce==NULL)) ||
            ((params->nonce2_length>0U)&&(params->nonce2==NULL)) ||
            ((params->iv_length>0U)&&(params->iv==NULL)) ||
            ((params->aad_length>0U)&&(params->aad==NULL)) ||
            ((params->tag_length>0U)&&(params->tag==NULL)) ||
            ((params->salt_length>0U)&&(params->salt==NULL)) ||
            ((params->info_length>0U)&&(params->info==NULL)) ||
            ((params->info2_length>0U)&&(params->info2==NULL)) ||
            ((params->info3_length>0U)&&(params->info3==NULL)) ||
            ((params->label_length>0U)&&(params->label==NULL)) ||
            ((params->id_length>0U)&&(params->id==NULL)) ||
            ((params->custom_length>0U)&&(params->custom==NULL)) ||
            ((params->secret_length>0U)&&(params->secret==NULL)) ||
            ((params->ad_length>0U)&&(params->ad==NULL)) ||
            ((params->dh_p_length>0U)&&(params->dh_p==NULL)) ||
            ((params->dh_g_length>0U)&&(params->dh_g==NULL)) ||
            ((params->dh_q_length>0U)&&(params->dh_q==NULL)) ||
            ((params->ukm_length>0U)&&(params->ukm==NULL)) ||
            ((params->seed_length>0U)&&(params->seed==NULL)) ||
            ((params->randomizer_length>0U)&&(params->randomizer==NULL)) ||
            ((params->mu_length>0U)&&(params->mu==NULL)) ||
            ((params->context_length>0U)&&(params->context==NULL)))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if(params->context_length>255U)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    return HHSM_OK;
}

bool hhsm_mech_buffer_append(hhsm_mech_context_t *ctx,const uint8_t *data,size_t length,size_t limit)
{
    if((ctx==NULL) || ((data==NULL) && (length>0U)))
    {
        return false;
    }
    if(length==0U)
    {
        return true;
    }
    if((ctx->input_length>limit) || (length>(limit-ctx->input_length)))
    {
        return false;
    }
    size_t needed=ctx->input_length+length;
    if(needed>ctx->input_capacity)
    {
        size_t new_capacity=ctx->input_capacity;
        if(new_capacity==0U)
        {
            new_capacity=256U;
        }
        while(new_capacity<needed)
        {
            if(new_capacity>(SIZE_MAX/2U))
            {
                new_capacity=needed;
                break;
            }
            new_capacity*=2U;
        }
        if(new_capacity>limit)
        {
            new_capacity=limit;
        }
        uint8_t *new_buffer=(uint8_t *)hhsm_mech_alloc(&ctx->services,new_capacity);
        if(new_buffer==NULL)
        {
            return false;
        }
        if(ctx->input!=NULL)
        {
            memcpy(new_buffer,ctx->input,ctx->input_length);
            hhsm_mech_free(&ctx->services,ctx->input,ctx->input_capacity);
        }
        ctx->input=new_buffer;
        ctx->input_capacity=new_capacity;
    }
    memcpy(ctx->input+ctx->input_length,data,length);
    ctx->input_length+=length;
    return true;
}

void hhsm_mech_context_cleanup(hhsm_mech_context_t *ctx)
{
    if(ctx==NULL)
    {
        return;
    }
    for(size_t i=0; i<ctx->owned_count; i++)
    {
        if(ctx->owned[i]!=NULL)
        {
            hhsm_mech_free(&ctx->services,ctx->owned[i],ctx->owned_lengths[i]);
            ctx->owned[i]=NULL;
        }
    }
    if(ctx->key!=NULL)
    {
        hhsm_mech_free(&ctx->services,ctx->key,ctx->key_length);
        ctx->key=NULL;
        ctx->key_length=0U;
    }
    if(ctx->input!=NULL)
    {
        hhsm_mech_free(&ctx->services,ctx->input,ctx->input_capacity);
        ctx->input=NULL;
        ctx->input_length=0U;
        ctx->input_capacity=0U;
    }
    hsecure_zero(ctx,sizeof(*ctx));
}

/* 解析请求参数并创建引擎上下文。 */
static hhsm_error_t hhsm_mech_context_from_request(hhsm_mech_context_t *ctx,const hhsm_object_record_t *record,
        const hhsm_object_operation_request_t *request,const hhsm_services_t *services,
        hhsm_mechanism_params_t *out_params,const uint8_t **out_input,size_t *out_input_length)
{
    if((ctx==NULL) || (request==NULL) || (out_params==NULL) || (out_input==NULL) || (out_input_length==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_mechanism_params_t params;
    hhsm_mechanism_params_init(&params);
    bool has_parameters_field=(request->struct_size==0U) ||
            ((size_t)request->struct_size>=offsetof(hhsm_object_operation_request_t,parameters)+sizeof(request->parameters));
    if(has_parameters_field && request->parameters!=NULL)
    {
        const hhsm_mechanism_params_t *provided=request->parameters;
        if(!hhsm_struct_size_ok(provided->struct_size,sizeof(hhsm_mechanism_params_t)))
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        size_t copy_size=sizeof(params);
        if((provided->struct_size!=0U) && ((size_t)provided->struct_size<copy_size))
        {
            copy_size=provided->struct_size;
        }
        memcpy(&params,provided,copy_size);
        params.struct_size=(uint32_t)sizeof(params);
    }
    if(params.mechanism==HHSM_MECH_NONE)
    {
        params.mechanism=request->mechanism;
    }
    else if((request->mechanism!=HHSM_MECH_NONE) && (params.mechanism!=request->mechanism))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if(params.kind==HHSM_OPERATION_KIND_NONE)
    {
        params.kind=request->kind;
    }
    else if((request->kind!=HHSM_OPERATION_KIND_NONE) && (params.kind!=request->kind))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_error_t err=hhsm_mech_validate_params(&params);
    if(err!=HHSM_OK)
    {
        return err;
    }
    if(request->input_length>HHSM_MECHANISM_MAX_INPUT_LENGTH)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    /* 变长输出机制未指定长度时，一次性调用按输出缓冲容量推导。 */
    if((params.output_length==0U) && ((request->output_capacity>0U)&&(request->output_capacity<=HHSM_MECHANISM_MAX_OUTPUT_LENGTH)))
    {
        const hhsm_mechanism_info_t *unused=NULL;
        (void)unused;
        bool variable_output=false;
        const hhsm_mech_meta_t *meta=hhsm_mech_find_meta(params.mechanism);
        if(meta!=NULL)
        {
            if(((meta->flags&HHSM_MECH_FLAG_XOF)!=0U) ||
                    ((meta->flags&HHSM_MECH_FLAG_KDF)!=0U) ||
                    ((meta->flags&HHSM_MECH_FLAG_DRBG)!=0U) ||
                    ((meta->flags&HHSM_MECH_FLAG_RANDOM)!=0U))
            {
                variable_output=true;
            }
            if((params.mechanism==HHSM_MECH_KMAC128)||(params.mechanism==HHSM_MECH_KMAC256)||
                    (params.mechanism==HHSM_MECH_BLAKE2B)||(params.mechanism==HHSM_MECH_BLAKE2S))
            {
                variable_output=true;
            }
        }
        if(variable_output)
        {
            params.output_length=request->output_capacity;
        }
    }
    *out_params=params;
    *out_input=request->input;
    *out_input_length=request->input_length;
    return hhsm_mech_context_init(ctx,record,&params,services);
}

hhsm_error_t hhsm_mech_context_init(hhsm_mech_context_t *ctx,const hhsm_object_record_t *record,
        const hhsm_mechanism_params_t *params,const hhsm_services_t *services)
{
    if((ctx==NULL) || (params==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    memset(ctx,0,sizeof(*ctx));
    ctx->magic=HHSM_MECH_CONTEXT_MAGIC;
    if(services!=NULL)
    {
        memcpy(&ctx->services,services,sizeof(ctx->services));
    }
    hhsm_error_t err=hhsm_mech_validate_params(params);
    if(err!=HHSM_OK)
    {
        hhsm_mech_context_cleanup(ctx);
        return err;
    }
    ctx->mechanism=params->mechanism;
    ctx->kind=params->kind;
    ctx->flags=params->flags;
    ctx->output_length=params->output_length;
    err=hhsm_mech_param_copy(ctx,params);
    if(err!=HHSM_OK)
    {
        hhsm_mech_context_cleanup(ctx);
        return err;
    }
    if(record!=NULL)
    {
        if(record->material_length>HHSM_SOFT_MAX_OBJECT_BYTES)
        {
            hhsm_mech_context_cleanup(ctx);
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        if(record->material_length>0U)
        {
            ctx->key=(uint8_t *)hhsm_mech_alloc(&ctx->services,record->material_length);
            if(ctx->key==NULL)
            {
                hhsm_mech_context_cleanup(ctx);
                return HHSM_ERR_NO_MEMORY;
            }
            memcpy(ctx->key,record->material,record->material_length);
            ctx->key_length=record->material_length;
        }
    }
    if(hhsm_mech_requires_key(ctx->mechanism) && ((record==NULL) || (ctx->key_length==0U)))
    {
        hhsm_mech_context_cleanup(ctx);
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if(hhsm_mech_sym_handles(ctx->mechanism))
    {
        err=hhsm_mech_sym_init(ctx);
    }
    else if(hhsm_mech_asym_handles(ctx->mechanism))
    {
        err=hhsm_mech_asym_init(ctx);
    }
    else if(hhsm_mech_agree_handles(ctx->mechanism))
    {
        err=hhsm_mech_agree_init(ctx);
    }
    else if(hhsm_mech_pq_handles(ctx->mechanism))
    {
        err=hhsm_mech_pq_init(ctx);
    }
    else if(hhsm_mech_stateful_handles(ctx->mechanism))
    {
        err=hhsm_mech_stateful_init(ctx);
    }
    else
    {
        err=HHSM_ERR_NOT_SUPPORTED;
    }
    if(err!=HHSM_OK)
    {
        if((params->shared_secret!=NULL)&&(params->shared_secret_capacity>0U))
        {
            hsecure_zero(params->shared_secret,params->shared_secret_capacity);
        }
        if(params->shared_secret_length!=NULL)
        {
            *params->shared_secret_length=0U;
        }
        ctx->failed=true;
        ctx->error=err;
        hhsm_mech_context_cleanup(ctx);
        return err;
    }
    ctx->started=true;
    return HHSM_OK;
}

hhsm_error_t hhsm_mech_context_update(hhsm_mech_context_t *ctx,const uint8_t *input,size_t input_length,
        uint8_t *output,size_t output_capacity,size_t *output_length)
{
    if(output_length!=NULL)
    {
        *output_length=0U;
    }
    if((ctx==NULL) || (ctx->magic!=HHSM_MECH_CONTEXT_MAGIC))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if(ctx->failed)
    {
        return ctx->error!=HHSM_OK?ctx->error:HHSM_ERR_INVALID_STATE;
    }
    if((!ctx->started) || ctx->finalized)
    {
        return HHSM_ERR_INVALID_STATE;
    }
    if((input==NULL) && (input_length>0U))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if((output==NULL) && (output_capacity>0U))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    size_t local_length=0U;
    if(output_length==NULL)
    {
        output_length=&local_length;
    }
    hhsm_error_t err;
    if(hhsm_mech_sym_handles(ctx->mechanism))
    {
        err=hhsm_mech_sym_update(ctx,input,input_length,output,output_capacity,output_length);
    }
    else if(hhsm_mech_asym_handles(ctx->mechanism))
    {
        err=hhsm_mech_asym_update(ctx,input,input_length,output,output_capacity,output_length);
    }
    else if(hhsm_mech_agree_handles(ctx->mechanism))
    {
        err=hhsm_mech_agree_update(ctx,input,input_length,output,output_capacity,output_length);
    }
    else if(hhsm_mech_pq_handles(ctx->mechanism))
    {
        err=hhsm_mech_pq_update(ctx,input,input_length,output,output_capacity,output_length);
    }
    else if(hhsm_mech_stateful_handles(ctx->mechanism))
    {
        err=hhsm_mech_stateful_update(ctx,input,input_length,output,output_capacity,output_length);
    }
    else
    {
        err=HHSM_ERR_NOT_SUPPORTED;
    }
    if((err!=HHSM_OK) && (output!=NULL) && (output_capacity>0U))
    {
        hsecure_zero(output,output_capacity);
        *output_length=0U;
    }
    if(err!=HHSM_OK)
    {
        ctx->failed=true;
        ctx->error=err;
    }
    return err;
}

hhsm_error_t hhsm_mech_context_final(hhsm_mech_context_t *ctx,uint8_t *output,size_t output_capacity,size_t *output_length)
{
    if(output_length!=NULL)
    {
        *output_length=0U;
    }
    if((ctx==NULL) || (ctx->magic!=HHSM_MECH_CONTEXT_MAGIC))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if(ctx->failed)
    {
        return ctx->error!=HHSM_OK?ctx->error:HHSM_ERR_INVALID_STATE;
    }
    if((!ctx->started) || ctx->finalized)
    {
        return HHSM_ERR_INVALID_STATE;
    }
    if((output==NULL) && (output_capacity>0U))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    size_t local_length=0U;
    if(output_length==NULL)
    {
        output_length=&local_length;
    }
    hhsm_error_t err;
    if(hhsm_mech_sym_handles(ctx->mechanism))
    {
        err=hhsm_mech_sym_final(ctx,output,output_capacity,output_length);
    }
    else if(hhsm_mech_asym_handles(ctx->mechanism))
    {
        err=hhsm_mech_asym_final(ctx,output,output_capacity,output_length);
    }
    else if(hhsm_mech_agree_handles(ctx->mechanism))
    {
        err=hhsm_mech_agree_final(ctx,output,output_capacity,output_length);
    }
    else if(hhsm_mech_pq_handles(ctx->mechanism))
    {
        err=hhsm_mech_pq_final(ctx,output,output_capacity,output_length);
    }
    else if(hhsm_mech_stateful_handles(ctx->mechanism))
    {
        err=hhsm_mech_stateful_final(ctx,output,output_capacity,output_length);
    }
    else
    {
        err=HHSM_ERR_NOT_SUPPORTED;
    }
    if(err!=HHSM_OK)
    {
        if((output!=NULL) && (output_capacity>0U))
        {
            hsecure_zero(output,output_capacity);
        }
        if((ctx->params.shared_secret!=NULL) && (ctx->params.shared_secret_capacity>0U))
        {
            hsecure_zero(ctx->params.shared_secret,ctx->params.shared_secret_capacity);
        }
        if(ctx->params.shared_secret_length!=NULL)
        {
            *ctx->params.shared_secret_length=0U;
        }
        *output_length=0U;
        ctx->failed=true;
        ctx->error=err;
        return err;
    }
    ctx->finalized=true;
    return HHSM_OK;
}

hhsm_error_t hhsm_mech_execute_once(const hhsm_object_record_t *record,
        const hhsm_object_operation_request_t *request,const hhsm_services_t *services)
{
    if(request==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    size_t local_output_length=0U;
    hhsm_object_operation_request_t local_request;
    memset(&local_request,0,sizeof(local_request));
    size_t request_copy_size=sizeof(local_request);
    if((request->struct_size!=0U)&&((size_t)request->struct_size<request_copy_size))
    {
        request_copy_size=(size_t)request->struct_size;
    }
    memcpy(&local_request,request,request_copy_size);
    local_request.struct_size=(uint32_t)sizeof(local_request);
    if(local_request.output_length==NULL)
    {
        local_request.output_length=&local_output_length;
    }
    request=&local_request;
    *request->output_length=0U;
    hhsm_mech_context_t ctx;
    memset(&ctx,0,sizeof(ctx));
    hhsm_mechanism_params_t params;
    const uint8_t *input=NULL;
    size_t input_length=0U;
    hhsm_error_t err=hhsm_mech_context_from_request(&ctx,record,request,services,&params,&input,&input_length);
    if(err!=HHSM_OK)
    {
        if((request->output!=NULL) && (request->output_capacity>0U))
        {
            hsecure_zero(request->output,request->output_capacity);
        }
        return err;
    }
    size_t produced=0U;
    if(request->kind==HHSM_OPERATION_KIND_RANDOM)
    {
        /* RNG一次性操作直接final。 */
        err=hhsm_mech_context_final(&ctx,request->output,request->output_capacity,&produced);
    }
    else
    {
        size_t updated=0U;
        err=hhsm_mech_context_update(&ctx,input,input_length,request->output,request->output_capacity,&updated);
        if(err==HHSM_OK)
        {
            /* 对真实流式密码/摘要/MAC,输出在此已生成；final仅收尾。 */
            uint8_t *final_output=request->output;
            size_t final_capacity=request->output_capacity;
            if(updated>0U)
            {
                /* 流式输出已写入，不覆盖；final可能输出标签，使用临时缓冲。 */
                uint8_t tag_buffer[64];
                size_t tag_length=0U;
                memset(tag_buffer,0,sizeof(tag_buffer));
                err=hhsm_mech_context_final(&ctx,tag_buffer,sizeof(tag_buffer),&tag_length);
                if(err==HHSM_OK)
                {
                    const hhsm_mech_meta_t *meta=hhsm_mech_find_meta(ctx.mechanism);
                    bool aead=((meta!=NULL)&&((meta->flags&HHSM_MECH_FLAG_AEAD)!=0U));
                    if((tag_length==0U) && (!aead))
                    {
                        produced=updated;
                    }
                    else if((tag_length>0U) && (updated+tag_length<=request->output_capacity))
                    {
                        memcpy(request->output+updated,tag_buffer,tag_length);
                        produced=updated+tag_length;
                    }
                    else if(aead && (tag_length==0U))
                    {
                        produced=updated;
                    }
                    else
                    {
                        err=(updated>request->output_capacity)?HHSM_ERR_BUFFER_TOO_SMALL:HHSM_ERR_BUFFER_TOO_SMALL;
                    }
                }
                hsecure_zero(tag_buffer,sizeof(tag_buffer));
                (void)final_output;
                (void)final_capacity;
            }
            else
            {
                err=hhsm_mech_context_final(&ctx,request->output,request->output_capacity,&produced);
            }
        }
    }
    if(err==HHSM_OK)
    {
        *request->output_length=produced;
    }
    else
    {
        if((request->output!=NULL) && (request->output_capacity>0U))
        {
            hsecure_zero(request->output,request->output_capacity);
        }
        if((ctx.params.shared_secret!=NULL) && (ctx.params.shared_secret_capacity>0U))
        {
            hsecure_zero(ctx.params.shared_secret,ctx.params.shared_secret_capacity);
        }
        if(ctx.params.shared_secret_length!=NULL)
        {
            *ctx.params.shared_secret_length=0U;
        }
        *request->output_length=0U;
    }
    hhsm_mech_context_cleanup(&ctx);
    return err;
}

/* 通用生成/校验分发。 */
hhsm_error_t hhsm_mech_generate_key(hhsm_object_record_t *record,
        const hhsm_mechanism_params_t *params,const hhsm_services_t *services)
{
    if(record==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if(record->object_class==HHSM_OBJECT_CLASS_SECRET_KEY)
    {
        return hhsm_mech_sym_generate_key(record,params,services);
    }
    if(record->object_class!=HHSM_OBJECT_CLASS_PRIVATE_KEY)
    {
        return HHSM_ERR_POLICY;
    }
    if(hhsm_mech_asym_handles(record->algorithm))
    {
        return hhsm_mech_asym_generate_key(record,params,services);
    }
    if(hhsm_mech_agree_handles(record->algorithm))
    {
        return hhsm_mech_agree_generate_key(record,params,services);
    }
    if(hhsm_mech_pq_handles(record->algorithm))
    {
        return hhsm_mech_pq_generate_key(record,params,services);
    }
    if(hhsm_mech_stateful_handles(record->algorithm))
    {
        return hhsm_mech_stateful_generate_key(record,params,services);
    }
    return HHSM_ERR_NOT_SUPPORTED;
}

hhsm_error_t hhsm_mech_validate_key(const hhsm_object_record_t *record)
{
    if(record==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if((record->object_class==HHSM_OBJECT_CLASS_SECRET_KEY) ||
            (record->object_class==HHSM_OBJECT_CLASS_DATA) ||
            (record->object_class==HHSM_OBJECT_CLASS_CERTIFICATE) ||
            (record->object_class==HHSM_OBJECT_CLASS_DOMAIN_PARAMETERS))
    {
        if(record->object_class==HHSM_OBJECT_CLASS_SECRET_KEY)
        {
            return hhsm_mech_sym_validate_key(record);
        }
        return HHSM_OK;
    }
    if((record->object_class==HHSM_OBJECT_CLASS_PRIVATE_KEY) ||
            (record->object_class==HHSM_OBJECT_CLASS_PUBLIC_KEY))
    {
        if(hhsm_mech_asym_handles(record->algorithm))
        {
            return hhsm_mech_asym_validate_key(record);
        }
        if(hhsm_mech_agree_handles(record->algorithm))
        {
            return hhsm_mech_agree_validate_key(record);
        }
        if(hhsm_mech_pq_handles(record->algorithm))
        {
            return hhsm_mech_pq_validate_key(record);
        }
        if(hhsm_mech_stateful_handles(record->algorithm))
        {
            return hhsm_mech_stateful_validate_key(record);
        }
        if(hhsm_mech_sym_handles(record->algorithm))
        {
            return hhsm_mech_sym_validate_key(record);
        }
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    return HHSM_ERR_INVALID_ARGUMENT;
}

hhsm_error_t hhsm_mech_export_public_key(const hhsm_object_record_t *record,
        uint8_t *output,size_t output_capacity,size_t *output_length,const hhsm_services_t *services)
{
    if((record==NULL) || (output_length==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    *output_length=0U;
    if(record->object_class==HHSM_OBJECT_CLASS_PUBLIC_KEY)
    {
        if((!hhsm_mech_asym_handles(record->algorithm))&&(!hhsm_mech_agree_handles(record->algorithm))&&
                (!hhsm_mech_pq_handles(record->algorithm))&&(!hhsm_mech_stateful_handles(record->algorithm)))
        {
            return HHSM_ERR_NOT_SUPPORTED;
        }
        *output_length=record->material_length;
        if((output==NULL) || (output_capacity<record->material_length))
        {
            return HHSM_ERR_BUFFER_TOO_SMALL;
        }
        if(record->material_length>0U)
        {
            memcpy(output,record->material,record->material_length);
        }
        return HHSM_OK;
    }
    if(record->object_class!=HHSM_OBJECT_CLASS_PRIVATE_KEY)
    {
        return HHSM_ERR_POLICY;
    }
    if(hhsm_mech_asym_handles(record->algorithm))
    {
        return hhsm_mech_asym_export_public_key(record,output,output_capacity,output_length,services);
    }
    if(hhsm_mech_agree_handles(record->algorithm))
    {
        return hhsm_mech_agree_export_public_key(record,output,output_capacity,output_length,services);
    }
    if(hhsm_mech_pq_handles(record->algorithm))
    {
        return hhsm_mech_pq_export_public_key(record,output,output_capacity,output_length,services);
    }
    if(hhsm_mech_stateful_handles(record->algorithm))
    {
        return hhsm_mech_stateful_export_public_key(record,output,output_capacity,output_length,services);
    }
    return HHSM_ERR_NOT_SUPPORTED;
}
