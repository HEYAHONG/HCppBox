/***************************************************************
 * Name:      htls_ech.h
 * Purpose:   声明TLS ECH配置与HPKE载荷接口（RFC 9849）
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-07
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HTLS_ECH_H__
#define __HTLS_ECH_H__
#include "stdint.h"
#include "stddef.h"
#include "stdbool.h"

#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#define HTLS_ECH_VERSION                    0xfe0d
#define HTLS_ECH_KEM_P256                   0x0010
#define HTLS_ECH_KEM_P384                   0x0011
#define HTLS_ECH_KEM_P521                   0x0012
#define HTLS_ECH_KEM_X25519                 0x0020
#define HTLS_ECH_KEM_X448                   0x0021
#define HTLS_ECH_KDF_SHA256                 0x0001
#define HTLS_ECH_KDF_SHA384                 0x0002
#define HTLS_ECH_KDF_SHA512                 0x0003
#define HTLS_ECH_AEAD_AES128_GCM            0x0001
#define HTLS_ECH_AEAD_AES256_GCM            0x0002
#define HTLS_ECH_AEAD_CHACHA20_POLY1305     0x0003
#define HTLS_ECH_AEAD_EXPORT_ONLY           0xFFFF
#define HTLS_ECH_PUBLIC_KEY_MAX             133
#define HTLS_ECH_PRIVATE_KEY_MAX            66
#define HTLS_ECH_PUBLIC_NAME_MAX            255
#define HTLS_ECH_CIPHER_SUITE_MAX           4
#define HTLS_ECH_CONFIG_MAX                 8
#define HTLS_ECH_EXTENSIONS_MAX             256
#define HTLS_ECH_RAW_MAX                    512
#define HTLS_ECH_EXTENSION_MANDATORY        0x8000

typedef struct
{
    uint16_t kdf_id;
    uint16_t aead_id;
}   htls_ech_cipher_suite_t;

typedef struct
{
    uint8_t config_id;
    uint16_t kem_id;
    uint8_t public_key[HTLS_ECH_PUBLIC_KEY_MAX];
    size_t public_key_length;
    htls_ech_cipher_suite_t cipher_suites[HTLS_ECH_CIPHER_SUITE_MAX];
    size_t cipher_suite_count;
    uint8_t maximum_name_length;
    char public_name[HTLS_ECH_PUBLIC_NAME_MAX+1];
    size_t public_name_length;
    uint8_t extensions[HTLS_ECH_EXTENSIONS_MAX];
    size_t extensions_length;
    /** 完整ECHConfig编码（含version/length），用于HPKE info绑定。 */
    uint8_t raw[HTLS_ECH_RAW_MAX];
    size_t raw_length;
}   htls_ech_config_t;

/** \brief 解析单个ECHConfig（含version/length） */
bool htls_ech_config_parse(const uint8_t *data,size_t length,htls_ech_config_t *config);

/** \brief 解析ECHConfigList（2字节列表长度+若干ECHConfig）
 *
 * 逐个解析并跳过损坏/不支持的配置；至少一个可用配置即成功，全部不可用才失败。
 */
bool htls_ech_config_list_parse(const uint8_t *data,size_t length,htls_ech_config_t *configs,size_t capacity,size_t *count);

/** \brief 生成一个X25519/ECHConfig（cipher_suites按SHA256+AES128GCM/AES256GCM/ChaCha20顺序）
 *
 * public_name必须通过htls_ech_public_name_valid()（LDH、非IPv4字面量等）。
 */
bool htls_ech_config_init(htls_ech_config_t *config,uint8_t config_id,const uint8_t public_key[32],const char *public_name,uint8_t maximum_name_length);

/** \brief 生成指定KEM的ECHConfig（默认cipher_suites同htls_ech_config_init）
 *
 * 支持X25519/X448/P-256/P-384/P-521；public_key_length必须与KEM公钥长度一致。
 */
bool htls_ech_config_init_kem(htls_ech_config_t *config,uint8_t config_id,uint16_t kem_id,
                              const uint8_t *public_key,size_t public_key_length,
                              const char *public_name,uint8_t maximum_name_length);

/** \brief 编码单个ECHConfig（写入version/length并更新raw）
 *
 * 校验public_name语法与cipher_suites支持情况；非法时返回false。
 */
bool htls_ech_config_encode(htls_ech_config_t *config,uint8_t *output,size_t capacity,size_t *output_length);

/** \brief 编码ECHConfigList */
bool htls_ech_config_list_encode(htls_ech_config_t *configs,size_t count,uint8_t *output,size_t capacity,size_t *output_length);

/** \brief 选择ECHConfig中第一个受支持的cipher suite */
bool htls_ech_config_select_suite(const htls_ech_config_t *config,uint16_t *kdf_id,uint16_t *aead_id);

/** \brief 判断ECHConfig是否明确列出并支持指定HPKE cipher suite */
bool htls_ech_config_suite_supported(const htls_ech_config_t *config,uint16_t kdf_id,uint16_t aead_id);

/** \brief ECHConfig扩展类型回调
 *
 * 用于验证已注册ECHConfig扩展的内容；返回false表示拒绝该ECHConfig。
 */
typedef bool (*htls_ech_config_extension_validator_t)(uint16_t type,const uint8_t *data,size_t length,void *usr);

/** \brief 注册已知ECHConfig扩展类型（RFC 9849预留值不可注册）
 *
 * 当前标准未定义非预留ECHConfig扩展；注册表用于自定义/测试扩展。
 */
bool htls_ech_config_extension_register(uint16_t type,htls_ech_config_extension_validator_t validator,void *usr);

/** \brief 注销已注册ECHConfig扩展类型 */
void htls_ech_config_extension_unregister(uint16_t type);

/** \brief 判断扩展类型是否为RFC 9849保留的GREASE值 */
bool htls_ech_config_extension_is_reserved(uint16_t type);

/** \brief 向ECHConfig添加一个扩展（校验重复、强制位与已注册回调） */
bool htls_ech_config_extension_add(htls_ech_config_t *config,uint16_t type,const uint8_t *data,size_t length);

/** \brief 从ECHConfig查找扩展数据 */
bool htls_ech_config_extension_get(const htls_ech_config_t *config,uint16_t type,const uint8_t **data,size_t *length);

/** \brief 使用ECHConfig公钥HPKE封装内层ClientHello
 *
 * info = "tls ech" || 0x00 || ECHConfig(完整编码)；aad为ClientHelloOuterAAD。
 */
bool htls_ech_hpke_seal(const htls_ech_config_t *config,const uint8_t *inner,size_t inner_length,
                        const uint8_t *aad,size_t aad_length,
                        uint8_t enc[32],uint8_t *payload,size_t capacity,size_t *payload_length);

/** \brief 使用ECH私钥HPKE解封内层ClientHello */
/** \brief 使用指定临时私钥封装（用于先构造enc再计算ClientHelloOuterAAD） */
bool htls_ech_hpke_seal_derand(const htls_ech_config_t *config,const uint8_t *inner,size_t inner_length,
                               const uint8_t *aad,size_t aad_length,const uint8_t ephemeral_private_key[32],
                               uint8_t enc[32],uint8_t *payload,size_t capacity,size_t *payload_length);

bool htls_ech_hpke_open(const htls_ech_config_t *config,const uint8_t private_key[32],
                        const uint8_t enc[32],const uint8_t *aad,size_t aad_length,
                        const uint8_t *payload,size_t payload_length,
                        uint8_t *inner,size_t capacity,size_t *inner_length);

/** \brief 指定KEM的ECH HPKE封装（X25519/X448/P-256/P-384/P-521） */
bool htls_ech_hpke_seal_ex(const htls_ech_config_t *config,const uint8_t *inner,size_t inner_length,
                           const uint8_t *aad,size_t aad_length,
                           uint8_t *enc,size_t enc_capacity,size_t *enc_length,
                           uint8_t *payload,size_t capacity,size_t *payload_length);

/** \brief 指定临时私钥的ECH HPKE封装（_ex） */
bool htls_ech_hpke_seal_derand_ex(const htls_ech_config_t *config,const uint8_t *inner,size_t inner_length,
                                  const uint8_t *aad,size_t aad_length,
                                  const uint8_t *ephemeral_private_key,size_t ephemeral_private_key_length,
                                  uint8_t *enc,size_t enc_capacity,size_t *enc_length,
                                  uint8_t *payload,size_t capacity,size_t *payload_length);

/** \brief 指定KEM的ECH HPKE解封 */
bool htls_ech_hpke_open_ex(const htls_ech_config_t *config,
                           const uint8_t *private_key,size_t private_key_length,
                           const uint8_t *enc,size_t enc_length,
                           const uint8_t *aad,size_t aad_length,
                           const uint8_t *payload,size_t payload_length,
                           uint8_t *inner,size_t capacity,size_t *inner_length);

/** \brief 校验ECH public_name是否为合法LDH主机名（拒绝IPv4字面量与空/超长标签） */
bool htls_ech_public_name_valid(const char *public_name);

typedef struct
{
    htls_ech_config_t configs[HTLS_ECH_CONFIG_MAX];
    size_t count;
}   htls_ech_client_config_t;

typedef struct
{
    htls_ech_config_t config;
    uint8_t private_key[HTLS_ECH_PRIVATE_KEY_MAX];
    size_t private_key_length;
}   htls_ech_server_config_entry_t;

typedef struct
{
    htls_ech_server_config_entry_t entries[HTLS_ECH_CONFIG_MAX];
    size_t count;
    bool reject_all;                        /**< 策略拒绝所有ECH，用于测试/部署开关 */
}   htls_ech_server_config_t;

/** \brief 客户端解析ECHConfigList，跳过public_name非法或不支持的配置 */
bool htls_ech_client_config_parse(const uint8_t *data,size_t length,htls_ech_client_config_t *config);

/** \brief 服务端添加ECH配置+私钥（校验public_key与私钥匹配、config_id唯一） */
bool htls_ech_server_config_add(htls_ech_server_config_t *config,const htls_ech_config_t *entry,const uint8_t private_key[32]);

/** \brief 服务端添加指定KEM ECH配置+私钥 */
bool htls_ech_server_config_add_ex(htls_ech_server_config_t *config,const htls_ech_config_t *entry,
                                   const uint8_t *private_key,size_t private_key_length);

/** \brief 服务端按config_id选择ECH配置 */
const htls_ech_server_config_entry_t *htls_ech_server_config_find(const htls_ech_server_config_t *config,uint8_t config_id);

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __HTLS_ECH_H__
