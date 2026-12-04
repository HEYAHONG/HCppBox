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

typedef enum
{
    HTLS_CIPHER_RSA_AES128_SHA                  = 0x002F,
    HTLS_CIPHER_RSA_AES256_SHA                  = 0x0035,
    HTLS_CIPHER_RSA_AES128_SHA256               = 0x003C,
    HTLS_CIPHER_RSA_AES256_SHA256               = 0x003D,
    HTLS_CIPHER_ECDHE_RSA_AES128_GCM_SHA256     = 0xC02F,
    HTLS_CIPHER_ECDHE_RSA_AES256_GCM_SHA384     = 0xC030,
    HTLS_CIPHER_ECDHE_RSA_AES128_SHA256         = 0xC027,
    HTLS_CIPHER_ECDHE_RSA_AES256_SHA384         = 0xC028,
    HTLS_CIPHER_ECDHE_RSA_CHACHA20_POLY1305_SHA256 = 0xCCA8,
    HTLS_CIPHER_ECDHE_ECDSA_AES128_GCM_SHA256   = 0xC02B,
    HTLS_CIPHER_ECDHE_ECDSA_AES256_GCM_SHA384   = 0xC02C,
    HTLS_CIPHER_ECDHE_ECDSA_AES128_SHA256       = 0xC023,
    HTLS_CIPHER_ECDHE_ECDSA_AES256_SHA384       = 0xC024,
    HTLS_CIPHER_ECDHE_ECDSA_CHACHA20_POLY1305_SHA256 = 0xCCA9
}   htls_cipher_suite_id_t;

typedef enum
{
    HTLS_EC_CURVE_P256 = 0,
    HTLS_EC_CURVE_P384 = 1,
    HTLS_EC_CURVE_P521 = 2,
    HTLS_EC_CURVE_P224 = 3,
    HTLS_EC_CURVE_SECP256K1 = 4,
    HTLS_EC_CURVE_BRAINPOOL_P256R1 = 5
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
    const uint8_t *der;
    size_t length;
}   htls_certificate_t;

typedef struct htls_context htls_context_t;

typedef void (*htls_lock_callback_t)(void *usr);
typedef void (*htls_unlock_callback_t)(void *usr);
typedef bool (*htls_revocation_fetch_callback_t)(htls_context_t *context,const uint8_t *uri,size_t uri_length,uint8_t **data,size_t *data_length,void *usr);
typedef bool (*htls_verify_callback_t)(htls_context_t *context,const uint8_t *certificate,size_t certificate_length,void *usr);
typedef void (*htls_ocsp_response_callback_t)(htls_context_t *context,const uint8_t *response,size_t response_length,void *usr);
typedef bool (*htls_sni_callback_t)(htls_context_t *context,const char *server_name,void *usr);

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
    HTLS_ERROR_RECORD_TOO_LARGE         = 17
}   htls_error_t;

/** \brief 网络读回调
 *
 * \param context htls上下文
 * \param buffer 缓冲区
 * \param length 缓冲区长度
 * \return int >0字节数,0无数据,<0错误
 */
typedef int (*htls_read_callback_t)(htls_context_t *context,uint8_t *buffer,size_t length);

/** \brief 网络写回调
 *
 * \param context htls上下文
 * \param buffer 缓冲区
 * \param length 缓冲区长度
 * \return int >0字节数,0不可写,<0错误
 */
typedef int (*htls_write_callback_t)(htls_context_t *context,const uint8_t *buffer,size_t length);

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __HTLS_TYPES_H__
