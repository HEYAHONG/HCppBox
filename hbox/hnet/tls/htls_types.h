/***************************************************************
 * Name:      htls_types.h
 * Purpose:   声明htls基础类型
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-04
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HTLS_TYPES_H__
#define __HTLS_TYPES_H__
#include "stdint.h"
#include "stdbool.h"
#include "stdlib.h"

#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

typedef enum
{
    HTLS_ROLE_CLIENT = 0,               /**< 客户端 */
    HTLS_ROLE_SERVER = 1                /**< 服务器端 */
}   htls_role_t;

#define HTLS_VERSION_TLS10  0x0301      /**< TLS 1.0 */
#define HTLS_VERSION_TLS11  0x0302      /**< TLS 1.1 */
#define HTLS_VERSION_TLS12  0x0303      /**< TLS 1.2 */
#define HTLS_VERSION_TLS13  0x0304      /**< TLS 1.3 */

/** \brief TLS1.3外部PSK密钥交换模式 */
#define HTLS_TLS13_PSK_KE       0x01    /**< psk_ke，仅PSK */
#define HTLS_TLS13_PSK_DHE_KE   0x02    /**< psk_dhe_ke，PSK+ECDHE */

typedef enum
{
    HTLS_CIPHER_RSA_RC4_128_MD5                 = 0x0004,
    HTLS_CIPHER_RSA_RC4_128_SHA                 = 0x0005,
    HTLS_CIPHER_RSA_IDEA_CBC_SHA                = 0x0007,
    HTLS_CIPHER_RSA_3DES_EDE_CBC_SHA            = 0x000A,
    HTLS_CIPHER_RSA_SEED_CBC_SHA                = 0x0096,
    HTLS_CIPHER_DHE_RSA_SEED_CBC_SHA            = 0x009A,
    HTLS_CIPHER_DHE_DSS_SEED_CBC_SHA            = 0x0099,
    HTLS_CIPHER_DH_ANON_SEED_CBC_SHA            = 0x009B,
    HTLS_CIPHER_DHE_RSA_3DES_EDE_CBC_SHA        = 0x0016,
    HTLS_CIPHER_DHE_DSS_3DES_EDE_CBC_SHA        = 0x0013,
    HTLS_CIPHER_DH_ANON_RC4_128_MD5             = 0x0018,
    HTLS_CIPHER_DH_ANON_3DES_EDE_CBC_SHA        = 0x001B,
    HTLS_CIPHER_RSA_NULL_MD5                    = 0x0001,
    HTLS_CIPHER_RSA_NULL_SHA                    = 0x0002,
    HTLS_CIPHER_RSA_NULL_SHA256                 = 0x003B,
    HTLS_CIPHER_PSK_NULL_SHA                    = 0x002C,
    HTLS_CIPHER_DHE_PSK_NULL_SHA                = 0x002D,
    HTLS_CIPHER_RSA_PSK_NULL_SHA                = 0x002E,
    HTLS_CIPHER_PSK_NULL_SHA256                 = 0x00B0,
    HTLS_CIPHER_PSK_NULL_SHA384                 = 0x00B1,
    HTLS_CIPHER_DHE_PSK_NULL_SHA256             = 0x00B4,
    HTLS_CIPHER_DHE_PSK_NULL_SHA384             = 0x00B5,
    HTLS_CIPHER_RSA_PSK_NULL_SHA256             = 0x00B8,
    HTLS_CIPHER_RSA_PSK_NULL_SHA384             = 0x00B9,
    HTLS_CIPHER_RSA_AES128_SHA                  = 0x002F,
    HTLS_CIPHER_DHE_RSA_AES128_SHA              = 0x0033,
    HTLS_CIPHER_DHE_DSS_AES128_SHA              = 0x0032,
    HTLS_CIPHER_DH_ANON_AES128_CBC_SHA          = 0x0034,
    HTLS_CIPHER_RSA_AES256_SHA                  = 0x0035,
    HTLS_CIPHER_DHE_RSA_AES256_SHA              = 0x0039,
    HTLS_CIPHER_DHE_DSS_AES256_SHA              = 0x0038,
    HTLS_CIPHER_DH_ANON_AES256_CBC_SHA          = 0x003A,
    HTLS_CIPHER_DH_ANON_AES128_CBC_SHA256       = 0x006C,
    HTLS_CIPHER_DH_ANON_AES256_CBC_SHA256       = 0x006D,
    HTLS_CIPHER_DH_ANON_AES128_GCM_SHA256       = 0x00A6,
    HTLS_CIPHER_DH_ANON_AES256_GCM_SHA384       = 0x00A7,
    HTLS_CIPHER_DHE_RSA_AES128_SHA256           = 0x0067,
    HTLS_CIPHER_DHE_DSS_AES128_SHA256           = 0x0040,
    HTLS_CIPHER_DHE_RSA_AES256_SHA256           = 0x006B,
    HTLS_CIPHER_DHE_DSS_AES256_SHA256           = 0x006A,
    HTLS_CIPHER_DHE_RSA_AES128_GCM_SHA256       = 0x009E,
    HTLS_CIPHER_DHE_DSS_AES128_GCM_SHA256       = 0x00A2,
    HTLS_CIPHER_DHE_RSA_AES256_GCM_SHA384       = 0x009F,
    HTLS_CIPHER_DHE_DSS_AES256_GCM_SHA384       = 0x00A3,
    HTLS_CIPHER_RSA_AES128_GCM_SHA256           = 0x009C,
    HTLS_CIPHER_RSA_AES256_GCM_SHA384           = 0x009D,
    HTLS_CIPHER_PSK_AES128_GCM_SHA256           = 0x00A8,
    HTLS_CIPHER_PSK_AES256_GCM_SHA384           = 0x00A9,
    HTLS_CIPHER_PSK_AES128_CBC_SHA256           = 0x00AE,
    HTLS_CIPHER_PSK_AES256_CBC_SHA384           = 0x00AF,
    HTLS_CIPHER_PSK_AES128_CBC_SHA              = 0x008C,
    HTLS_CIPHER_PSK_AES256_CBC_SHA              = 0x008D,
    HTLS_CIPHER_RSA_PSK_AES128_CBC_SHA          = 0x0094,
    HTLS_CIPHER_RSA_PSK_AES256_CBC_SHA          = 0x0095,
    HTLS_CIPHER_RSA_PSK_RC4_128_SHA             = 0x0092,
    HTLS_CIPHER_RSA_PSK_3DES_EDE_CBC_SHA        = 0x0093,
    HTLS_CIPHER_PSK_RC4_128_SHA                 = 0x008A,
    HTLS_CIPHER_PSK_3DES_EDE_CBC_SHA            = 0x008B,
    HTLS_CIPHER_DHE_PSK_RC4_128_SHA             = 0x008E,
    HTLS_CIPHER_DHE_PSK_3DES_EDE_CBC_SHA        = 0x008F,
    HTLS_CIPHER_ECDHE_PSK_RC4_128_SHA           = 0xC033,
    HTLS_CIPHER_ECDHE_PSK_3DES_EDE_CBC_SHA      = 0xC034,
    HTLS_CIPHER_RSA_PSK_AES128_GCM_SHA256       = 0x00AC,
    HTLS_CIPHER_RSA_PSK_AES256_GCM_SHA384       = 0x00AD,
    HTLS_CIPHER_RSA_PSK_AES128_CBC_SHA256       = 0x00B6,
    HTLS_CIPHER_RSA_PSK_AES256_CBC_SHA384       = 0x00B7,
    HTLS_CIPHER_DHE_PSK_AES128_CBC_SHA          = 0x0090,
    HTLS_CIPHER_DHE_PSK_AES256_CBC_SHA          = 0x0091,
    HTLS_CIPHER_DHE_PSK_AES128_GCM_SHA256       = 0x00AA,
    HTLS_CIPHER_DHE_PSK_AES256_GCM_SHA384       = 0x00AB,
    HTLS_CIPHER_DHE_PSK_AES128_CBC_SHA256       = 0x00B2,
    HTLS_CIPHER_DHE_PSK_AES256_CBC_SHA384       = 0x00B3,
    HTLS_CIPHER_ECDHE_PSK_AES128_CBC_SHA        = 0xC035,
    HTLS_CIPHER_ECDHE_PSK_AES256_CBC_SHA        = 0xC036,
    HTLS_CIPHER_ECDHE_PSK_AES128_CBC_SHA256     = 0xC037,
    HTLS_CIPHER_ECDHE_PSK_AES256_CBC_SHA384     = 0xC038,
    HTLS_CIPHER_ECDHE_PSK_AES128_GCM_SHA256     = 0xD001,
    HTLS_CIPHER_ECDHE_PSK_AES256_GCM_SHA384     = 0xD002,
    HTLS_CIPHER_ECDHE_PSK_AES128_CCM_8_SHA256   = 0xD003,
    HTLS_CIPHER_ECDHE_PSK_AES128_CCM_SHA256     = 0xD005,
    HTLS_CIPHER_SRP_SHA_3DES_EDE_CBC_SHA        = 0xC01A,
    HTLS_CIPHER_SRP_SHA_RSA_3DES_EDE_CBC_SHA    = 0xC01B,
    HTLS_CIPHER_SRP_SHA_DSS_3DES_EDE_CBC_SHA    = 0xC01C,
    HTLS_CIPHER_SRP_SHA_AES128_CBC_SHA          = 0xC01D,
    HTLS_CIPHER_SRP_SHA_RSA_AES128_CBC_SHA      = 0xC01E,
    HTLS_CIPHER_SRP_SHA_DSS_AES128_CBC_SHA      = 0xC01F,
    HTLS_CIPHER_SRP_SHA_AES256_CBC_SHA          = 0xC020,
    HTLS_CIPHER_SRP_SHA_RSA_AES256_CBC_SHA      = 0xC021,
    HTLS_CIPHER_SRP_SHA_DSS_AES256_CBC_SHA      = 0xC022,
    HTLS_CIPHER_RSA_AES128_SHA256               = 0x003C,
    HTLS_CIPHER_RSA_CAMELLIA_128_CBC_SHA        = 0x0041,
    HTLS_CIPHER_DHE_RSA_CAMELLIA_128_CBC_SHA    = 0x0045,
    HTLS_CIPHER_DHE_DSS_CAMELLIA_128_CBC_SHA    = 0x0044,
    HTLS_CIPHER_DH_ANON_CAMELLIA_128_CBC_SHA    = 0x0046,
    HTLS_CIPHER_RSA_CAMELLIA_256_CBC_SHA        = 0x0084,
    HTLS_CIPHER_DHE_RSA_CAMELLIA_256_CBC_SHA    = 0x0088,
    HTLS_CIPHER_DHE_DSS_CAMELLIA_256_CBC_SHA    = 0x0087,
    HTLS_CIPHER_DH_ANON_CAMELLIA_256_CBC_SHA    = 0x0089,
    HTLS_CIPHER_ECDHE_RSA_CAMELLIA_128_CBC_SHA256   = 0xC076,
    /* 常量名为历史命名，IANA 中 0xC077 实际使用 SHA384。 */
    HTLS_CIPHER_ECDHE_RSA_CAMELLIA_256_CBC_SHA256   = 0xC077,
    HTLS_CIPHER_ECDHE_ECDSA_CAMELLIA_128_CBC_SHA256 = 0xC072,
    /* 常量名为历史命名，IANA 中 0xC073 实际使用 SHA384。 */
    HTLS_CIPHER_ECDHE_ECDSA_CAMELLIA_256_CBC_SHA256 = 0xC073,
    HTLS_CIPHER_ECDHE_ECDSA_ARIA_128_CBC_SHA256 = 0xC048,
    HTLS_CIPHER_ECDHE_ECDSA_ARIA_256_CBC_SHA384 = 0xC049,
    HTLS_CIPHER_ECDHE_RSA_ARIA_128_CBC_SHA256   = 0xC04C,
    HTLS_CIPHER_ECDHE_RSA_ARIA_256_CBC_SHA384   = 0xC04D,
    HTLS_CIPHER_RSA_ARIA_128_CBC_SHA256         = 0xC03C,
    HTLS_CIPHER_RSA_ARIA_256_CBC_SHA384         = 0xC03D,
    HTLS_CIPHER_DHE_RSA_ARIA_128_CBC_SHA256     = 0xC044,
    HTLS_CIPHER_DHE_RSA_ARIA_256_CBC_SHA384     = 0xC045,
    HTLS_CIPHER_RSA_AES256_SHA256               = 0x003D,
    HTLS_CIPHER_ECDHE_RSA_AES128_GCM_SHA256     = 0xC02F,
    HTLS_CIPHER_ECDHE_RSA_AES256_GCM_SHA384     = 0xC030,
    HTLS_CIPHER_ECDHE_RSA_AES128_SHA256         = 0xC027,
    HTLS_CIPHER_ECDHE_RSA_AES256_SHA384         = 0xC028,
    HTLS_CIPHER_ECDHE_RSA_CHACHA20_POLY1305_SHA256 = 0xCCA8,
    HTLS_CIPHER_DHE_RSA_CHACHA20_POLY1305_SHA256   = 0xCCAA,
    HTLS_CIPHER_PSK_CHACHA20_POLY1305_SHA256       = 0xCCAB,
    HTLS_CIPHER_ECDHE_PSK_CHACHA20_POLY1305_SHA256 = 0xCCAC,
    HTLS_CIPHER_DHE_PSK_CHACHA20_POLY1305_SHA256   = 0xCCAD,
    HTLS_CIPHER_RSA_PSK_CHACHA20_POLY1305_SHA256   = 0xCCAE,
    HTLS_CIPHER_ECDHE_ECDSA_RC4_128_SHA         = 0xC007,
    HTLS_CIPHER_ECDHE_ECDSA_3DES_EDE_CBC_SHA    = 0xC008,
    HTLS_CIPHER_ECDHE_ECDSA_AES128_CBC_SHA      = 0xC009,
    HTLS_CIPHER_ECDHE_ECDSA_AES256_CBC_SHA      = 0xC00A,
    HTLS_CIPHER_ECDHE_RSA_RC4_128_SHA           = 0xC011,
    HTLS_CIPHER_ECDHE_RSA_3DES_EDE_CBC_SHA      = 0xC012,
    HTLS_CIPHER_ECDHE_RSA_AES128_CBC_SHA        = 0xC013,
    HTLS_CIPHER_ECDHE_RSA_AES256_CBC_SHA        = 0xC014,
    HTLS_CIPHER_ECDH_ANON_NULL_SHA              = 0xC015,
    HTLS_CIPHER_ECDH_ANON_RC4_128_SHA           = 0xC016,
    HTLS_CIPHER_ECDH_ANON_3DES_EDE_CBC_SHA      = 0xC017,
    HTLS_CIPHER_ECDH_ANON_AES128_CBC_SHA        = 0xC018,
    HTLS_CIPHER_ECDH_ANON_AES256_CBC_SHA        = 0xC019,
    /* 静态ECDH（服务端证书携带静态EC公钥，无ServerKeyExchange）。 */
    HTLS_CIPHER_ECDH_ECDSA_NULL_SHA             = 0xC001,
    HTLS_CIPHER_ECDH_ECDSA_RC4_128_SHA          = 0xC002,
    HTLS_CIPHER_ECDH_ECDSA_3DES_EDE_CBC_SHA     = 0xC003,
    HTLS_CIPHER_ECDH_ECDSA_AES128_CBC_SHA       = 0xC004,
    HTLS_CIPHER_ECDH_ECDSA_AES256_CBC_SHA       = 0xC005,
    HTLS_CIPHER_ECDH_RSA_NULL_SHA               = 0xC00B,
    HTLS_CIPHER_ECDH_RSA_RC4_128_SHA            = 0xC00C,
    HTLS_CIPHER_ECDH_RSA_3DES_EDE_CBC_SHA       = 0xC00D,
    HTLS_CIPHER_ECDH_RSA_AES128_CBC_SHA         = 0xC00E,
    HTLS_CIPHER_ECDH_RSA_AES256_CBC_SHA         = 0xC00F,
    HTLS_CIPHER_ECDH_ECDSA_AES128_CBC_SHA256    = 0xC025,
    HTLS_CIPHER_ECDH_ECDSA_AES256_CBC_SHA384    = 0xC026,
    HTLS_CIPHER_ECDH_RSA_AES128_CBC_SHA256      = 0xC029,
    HTLS_CIPHER_ECDH_RSA_AES256_CBC_SHA384      = 0xC02A,
    HTLS_CIPHER_ECDH_ECDSA_AES128_GCM_SHA256    = 0xC02D,
    HTLS_CIPHER_ECDH_ECDSA_AES256_GCM_SHA384    = 0xC02E,
    HTLS_CIPHER_ECDH_RSA_AES128_GCM_SHA256      = 0xC031,
    HTLS_CIPHER_ECDH_RSA_AES256_GCM_SHA384      = 0xC032,
    HTLS_CIPHER_ECDHE_ECDSA_NULL_SHA            = 0xC006,
    HTLS_CIPHER_ECDHE_RSA_NULL_SHA              = 0xC010,
    HTLS_CIPHER_ECDHE_PSK_NULL_SHA              = 0xC039,
    HTLS_CIPHER_ECDHE_PSK_NULL_SHA256           = 0xC03A,
    HTLS_CIPHER_ECDHE_PSK_NULL_SHA384           = 0xC03B,
    HTLS_CIPHER_ECDHE_ECDSA_AES128_GCM_SHA256   = 0xC02B,
    HTLS_CIPHER_ECDHE_ECDSA_AES256_GCM_SHA384   = 0xC02C,
    HTLS_CIPHER_ECDHE_ECDSA_AES128_SHA256       = 0xC023,
    HTLS_CIPHER_ECDHE_ECDSA_AES256_SHA384       = 0xC024,
    HTLS_CIPHER_ECDHE_ECDSA_CHACHA20_POLY1305_SHA256 = 0xCCA9,
    HTLS_CIPHER_RSA_AES128_CCM                  = 0xC09C,
    HTLS_CIPHER_RSA_AES256_CCM                  = 0xC09D,
    HTLS_CIPHER_ECDHE_ECDSA_AES128_CCM          = 0xC0AC,
    HTLS_CIPHER_ECDHE_ECDSA_AES256_CCM          = 0xC0AD,
    HTLS_CIPHER_DHE_RSA_AES128_CCM              = 0xC09E,
    HTLS_CIPHER_DHE_RSA_AES256_CCM              = 0xC09F,
    HTLS_CIPHER_RSA_AES128_CCM_8                = 0xC0A0,
    HTLS_CIPHER_RSA_AES256_CCM_8                = 0xC0A1,
    HTLS_CIPHER_DHE_RSA_AES128_CCM_8            = 0xC0A2,
    HTLS_CIPHER_DHE_RSA_AES256_CCM_8            = 0xC0A3,
    HTLS_CIPHER_PSK_AES128_CCM                  = 0xC0A4,
    HTLS_CIPHER_PSK_AES256_CCM                  = 0xC0A5,
    HTLS_CIPHER_DHE_PSK_AES128_CCM              = 0xC0A6,
    HTLS_CIPHER_DHE_PSK_AES256_CCM              = 0xC0A7,
    HTLS_CIPHER_PSK_AES128_CCM_8                = 0xC0A8,
    HTLS_CIPHER_PSK_AES256_CCM_8                = 0xC0A9,
    HTLS_CIPHER_PSK_DHE_AES128_CCM_8            = 0xC0AA,
    HTLS_CIPHER_PSK_DHE_AES256_CCM_8            = 0xC0AB,
    HTLS_CIPHER_ECDHE_ECDSA_AES128_CCM_8        = 0xC0AE,
    HTLS_CIPHER_ECDHE_ECDSA_AES256_CCM_8        = 0xC0AF,
    HTLS_CIPHER_DHE_RSA_ARIA_128_GCM_SHA256     = 0xC052,
    HTLS_CIPHER_DHE_DSS_ARIA_128_GCM_SHA256     = 0xC056,
    HTLS_CIPHER_DHE_RSA_ARIA_256_GCM_SHA384     = 0xC053,
    HTLS_CIPHER_DHE_DSS_ARIA_256_GCM_SHA384     = 0xC057,
    HTLS_CIPHER_RSA_ARIA_128_GCM_SHA256         = 0xC050,
    HTLS_CIPHER_RSA_ARIA_256_GCM_SHA384         = 0xC051,
    HTLS_CIPHER_ECDHE_ECDSA_ARIA_128_GCM_SHA256 = 0xC05C,
    HTLS_CIPHER_ECDHE_ECDSA_ARIA_256_GCM_SHA384 = 0xC05D,
    HTLS_CIPHER_ECDHE_RSA_ARIA_128_GCM_SHA256   = 0xC060,
    HTLS_CIPHER_ECDHE_RSA_ARIA_256_GCM_SHA384   = 0xC061,
    HTLS_CIPHER_PSK_ARIA_128_GCM_SHA256         = 0xC06A,
    HTLS_CIPHER_PSK_ARIA_256_GCM_SHA384         = 0xC06B,
    HTLS_CIPHER_DHE_PSK_ARIA_128_GCM_SHA256     = 0xC06C,
    HTLS_CIPHER_DHE_PSK_ARIA_256_GCM_SHA384     = 0xC06D,
    HTLS_CIPHER_RSA_PSK_ARIA_128_GCM_SHA256     = 0xC06E,
    HTLS_CIPHER_RSA_PSK_ARIA_256_GCM_SHA384     = 0xC06F,
    HTLS_CIPHER_RSA_CAMELLIA_128_CBC_SHA256     = 0x00BA,
    HTLS_CIPHER_DHE_RSA_CAMELLIA_128_CBC_SHA256 = 0x00BE,
    HTLS_CIPHER_DHE_DSS_CAMELLIA_128_CBC_SHA256 = 0x00BD,
    HTLS_CIPHER_DH_ANON_CAMELLIA_128_CBC_SHA256 = 0x00BF,
    HTLS_CIPHER_RSA_CAMELLIA_256_CBC_SHA256     = 0x00C0,
    HTLS_CIPHER_DHE_RSA_CAMELLIA_256_CBC_SHA256 = 0x00C4,
    HTLS_CIPHER_DHE_DSS_CAMELLIA_256_CBC_SHA256 = 0x00C3,
    HTLS_CIPHER_DH_ANON_CAMELLIA_256_CBC_SHA256 = 0x00C5,
    HTLS_CIPHER_PSK_CAMELLIA_128_CBC_SHA256     = 0xC094,
    HTLS_CIPHER_PSK_CAMELLIA_256_CBC_SHA384     = 0xC095,
    HTLS_CIPHER_DHE_PSK_CAMELLIA_128_CBC_SHA256 = 0xC096,
    HTLS_CIPHER_DHE_PSK_CAMELLIA_256_CBC_SHA384 = 0xC097,
    HTLS_CIPHER_RSA_PSK_CAMELLIA_128_CBC_SHA256 = 0xC098,
    HTLS_CIPHER_RSA_PSK_CAMELLIA_256_CBC_SHA384 = 0xC099,
    HTLS_CIPHER_ECDHE_PSK_CAMELLIA_128_CBC_SHA256 = 0xC09A,
    HTLS_CIPHER_ECDHE_PSK_CAMELLIA_256_CBC_SHA384 = 0xC09B,
    /* 项目私有套件（ECDHE_RSA + AES-CCM 16 字节标签），非 IANA；0xFF00-0xFFFF 为 private use。 */
    HTLS_CIPHER_ECDHE_RSA_AES128_CCM            = 0xFF01,
    HTLS_CIPHER_ECDHE_RSA_AES256_CCM            = 0xFF02,
    /* 项目私有套件（ECDHE_RSA + SM4-CBC + HMAC-SM3），非 IANA，使用 private use 码点。 */
    HTLS_CIPHER_ECDHE_RSA_SM4_CBC_SM3           = 0xFF03,
    HTLS_CIPHER_AES_128_GCM_SHA256              = 0x1301,
    HTLS_CIPHER_AES_256_GCM_SHA384              = 0x1302,
    HTLS_CIPHER_CHACHA20_POLY1305_SHA256        = 0x1303,
    HTLS_CIPHER_SM4_GCM_SM3                     = 0x00C6,  /**< TLS1.3：SM4-GCM + SM3 */
    HTLS_CIPHER_SM4_CCM_SM3                     = 0x00C7,  /**< TLS1.3：SM4-CCM + SM3 */
    HTLS_CIPHER_AES_128_CCM_SHA256              = 0x1304,
    HTLS_CIPHER_AES_128_CCM_8_SHA256            = 0x1305,
    /* TLS1.3 仅完整性保护：无加密，HMAC-SHA256/384作为记录认证。 */
    HTLS_CIPHER_TLS_SHA256_SHA256               = 0xC0B4,
    HTLS_CIPHER_TLS_SHA384_SHA384               = 0xC0B5
}   htls_cipher_suite_id_t;

typedef enum
{
    HTLS_EC_CURVE_P256 = 0,
    HTLS_EC_CURVE_P384 = 1,
    HTLS_EC_CURVE_P521 = 2,
    HTLS_EC_CURVE_P224 = 3,
    HTLS_EC_CURVE_SECP256K1 = 4,
    HTLS_EC_CURVE_BRAINPOOL_P256R1 = 5,
    HTLS_EC_CURVE_BRAINPOOL_P384R1 = 6,
    HTLS_EC_CURVE_BRAINPOOL_P512R1 = 7
}   htls_ec_curve_t;

typedef enum
{
    HTLS_EDDSA_ED25519 = 0,
    HTLS_EDDSA_ED448   = 1
}   htls_eddsa_algorithm_t;

typedef enum
{
    HTLS_REVOCATION_NONE = 0,
    HTLS_REVOCATION_CRL = 1,
    HTLS_REVOCATION_OCSP = 2,
    HTLS_REVOCATION_CRL_OR_OCSP = 3
}   htls_revocation_mode_t;

typedef enum
{
    HTLS_ETM_REQUIRE = 0,           /**< CBC套件必须使用Encrypt-then-MAC */
    HTLS_ETM_PREFER  = 1,           /**< 优先Encrypt-then-MAC，允许回退 */
    HTLS_ETM_DISABLED = 2           /**< 不使用Encrypt-then-MAC */
}   htls_etm_mode_t;

typedef enum
{
    HTLS_RSA_SIGNATURE_AUTO  = 0,   /**< 优先RSA-PSS，对端不支持时回退PKCS#1 v1.5 */
    HTLS_RSA_SIGNATURE_PKCS1 = 1,   /**< 仅使用RSA PKCS#1 v1.5 */
    HTLS_RSA_SIGNATURE_PSS   = 2    /**< 仅使用RSA-PSS */
}   htls_rsa_signature_t;

typedef struct
{
    union
    {
        const uint8_t *htls_tls_der;
        const uint8_t *der;
    };
    union
    {
        size_t htls_tls_length;
        size_t length;
    };
}   htls_certificate_t;

typedef struct htls_context htls_context_t;

typedef void (*htls_lock_callback_t)(void *usr);
typedef void (*htls_unlock_callback_t)(void *usr);
typedef bool (*htls_revocation_fetch_callback_t)(htls_context_t *context,const uint8_t *uri,size_t uri_length,uint8_t **data,size_t *data_length,void *usr);
typedef bool (*htls_verify_callback_t)(htls_context_t *context,const uint8_t *certificate,size_t certificate_length,void *usr);
typedef void (*htls_ocsp_response_callback_t)(htls_context_t *context,const uint8_t *response,size_t response_length,void *usr);
typedef bool (*htls_sni_callback_t)(htls_context_t *context,const char *server_name,void *usr);
/**
 * \brief 0-RTT重放检查回调
 *
 * 服务端在接受TLS1.3 0-RTT早期数据前调用。ticket_nonce唯一标识一张票据，
 * 应用应确保同一ticket_nonce只允许一次0-RTT。
 * \return true表示允许（未重放），false表示拒绝早期数据（仍继续完整握手）。
 */
typedef bool (*htls_early_data_replay_check_t)(htls_context_t *context,const uint8_t *ticket_nonce,size_t ticket_nonce_length,void *usr);
/** \brief SRP服务端用户校验器查询回调
 *
 * 按用户名返回salt与verifier（均为大端字节串）。返回false表示用户不存在。
 * salt/verifier指针由回调保证在握手期间有效。
 */
typedef bool (*htls_srp_verifier_callback_t)(void *usr,const char *username,
        const uint8_t **salt,size_t *salt_length,
        const uint8_t **verifier,size_t *verifier_length);
typedef void (*htls_keylog_callback_t)(void *usr,const char *line);
typedef void (*htls_msg_callback_t)(void *usr,bool write,uint8_t content_type,const uint8_t *data,size_t length);

typedef enum
{
    HTLS_OK             = 0,            /**< 成功 */
    HTLS_ERROR          = -1,           /**< 错误 */
    HTLS_CLOSED         = -2,           /**< 连接已关闭 */
    HTLS_WANT_READ      = -3,           /**< 需要等待可读 */
    HTLS_WANT_WRITE     = -4            /**< 需要等待可写 */
}   htls_result_t;

typedef enum
{
    HTLS_ERROR_NONE                     = 0,
    HTLS_ERROR_INVALID_ARGUMENT         = 1,
    HTLS_ERROR_INVALID_STATE            = 2,
    HTLS_ERROR_IO                       = 3,
    HTLS_ERROR_PROTOCOL                 = 4,
    HTLS_ERROR_DECODE                   = 5,
    HTLS_ERROR_DECRYPT                  = 6,
    HTLS_ERROR_BAD_CERTIFICATE          = 7,
    HTLS_ERROR_CERTIFICATE_EXPIRED      = 8,
    HTLS_ERROR_HOSTNAME_MISMATCH        = 9,
    HTLS_ERROR_UNKNOWN_CA               = 10,
    HTLS_ERROR_UNSUPPORTED              = 11,
    HTLS_ERROR_NO_CIPHER                = 12,
    HTLS_ERROR_ALERT_RECEIVED           = 13,
    HTLS_ERROR_INTERNAL                 = 14,
    HTLS_ERROR_CERTIFICATE_CHAIN_TOO_LONG = 15,
    HTLS_ERROR_HANDSHAKE_TOO_LARGE      = 16,
    HTLS_ERROR_RECORD_TOO_LARGE         = 17,
    HTLS_ERROR_ILLEGAL_PARAMETER        = 18,
    HTLS_ERROR_ECH_REJECTED             = 19,
    HTLS_ERROR_MISSING_EXTENSION        = 20,
    HTLS_ERROR_UNSUPPORTED_EXTENSION    = 21,
    HTLS_ERROR_UNKNOWN_PSK_IDENTITY     = 22
}   htls_error_t;

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __HTLS_TYPES_H__
