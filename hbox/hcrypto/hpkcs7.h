/***************************************************************
 * Name:      hpkcs7.h
 * Purpose:   声明hpkcs7(PKCS#7/CMS核心结构及严格DER/BER/PEM编解码)接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-21
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HPKCS7_H__
#define __HPKCS7_H__
#include "../hdefaults.h"
#include "stdint.h"
#include "stdlib.h"
#include "stdbool.h"
#include "hasn1.h"
#include "hx509/hx509_types.h"
#include "hx509/hx509_sign.h"
#include "hdh.h"

#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#ifndef HPKCS7_MAX_INPUT_LENGTH
#define HPKCS7_MAX_INPUT_LENGTH                     (16u*1024u*1024u)   /**< 单个输入DER/BER/PEM数据的最大长度 */
#endif // HPKCS7_MAX_INPUT_LENGTH

#ifndef HPKCS7_MAX_DEPTH
#define HPKCS7_MAX_DEPTH                            32u                 /**< ASN.1嵌套深度上限 */
#endif // HPKCS7_MAX_DEPTH

#ifndef HPKCS7_MAX_ELEMENTS
#define HPKCS7_MAX_ELEMENTS                         4096u               /**< ASN.1元素总数上限 */
#endif // HPKCS7_MAX_ELEMENTS

#ifndef HPKCS7_MAX_CONTENT_LENGTH
#define HPKCS7_MAX_CONTENT_LENGTH                   (8u*1024u*1024u)    /**< 内容/属性值/算法参数的最大长度 */
#endif // HPKCS7_MAX_CONTENT_LENGTH

#ifndef HPKCS7_MAX_OID_LENGTH
#define HPKCS7_MAX_OID_LENGTH                       128u                /**< OID内容字节数上限 */
#endif // HPKCS7_MAX_OID_LENGTH

#ifndef HPKCS7_MAX_ALGORITHM_PARAMETERS_LENGTH
#define HPKCS7_MAX_ALGORITHM_PARAMETERS_LENGTH      4096u               /**< AlgorithmIdentifier参数的最大DER长度 */
#endif // HPKCS7_MAX_ALGORITHM_PARAMETERS_LENGTH

#ifndef HPKCS7_MAX_ATTRIBUTES
#define HPKCS7_MAX_ATTRIBUTES                       64u                 /**< 属性集合中Attribute数量上限 */
#endif // HPKCS7_MAX_ATTRIBUTES

#ifndef HPKCS7_MAX_ATTRIBUTE_VALUES
#define HPKCS7_MAX_ATTRIBUTE_VALUES                 64u                 /**< 单个Attribute中值的数量上限 */
#endif // HPKCS7_MAX_ATTRIBUTE_VALUES

#ifndef HPKCS7_MAX_CERTIFICATES
#define HPKCS7_MAX_CERTIFICATES                     64u                 /**< 证书集合中证书数量上限 */
#endif // HPKCS7_MAX_CERTIFICATES

#ifndef HPKCS7_MAX_CRLS
#define HPKCS7_MAX_CRLS                             64u                 /**< CRL集合中CRL数量上限 */
#endif // HPKCS7_MAX_CRLS

#ifndef HPKCS7_MAX_SIGNERS
#define HPKCS7_MAX_SIGNERS                          16u                 /**< SignedData签名者数量上限 */
#endif // HPKCS7_MAX_SIGNERS

#ifndef HPKCS7_MAX_SIGNATURE_LENGTH
#define HPKCS7_MAX_SIGNATURE_LENGTH                 65536u              /**< 单签名值最大长度 */
#endif // HPKCS7_MAX_SIGNATURE_LENGTH

#ifndef HPKCS7_MAX_RECIPIENTS
#define HPKCS7_MAX_RECIPIENTS                       16u                 /**< EnvelopedData接收者数量上限 */
#endif // HPKCS7_MAX_RECIPIENTS

#ifndef HPKCS7_MAX_ENCRYPTED_KEY_LENGTH
#define HPKCS7_MAX_ENCRYPTED_KEY_LENGTH             4096u               /**< 单接收者加密密钥最大长度 */
#endif // HPKCS7_MAX_ENCRYPTED_KEY_LENGTH

#ifndef HPKCS7_MAX_KDF_ITERATIONS
#define HPKCS7_MAX_KDF_ITERATIONS                   10000000u           /**< 基于口令的密钥派生最大迭代次数 */
#endif // HPKCS7_MAX_KDF_ITERATIONS

#ifndef HPKCS7_MAX_SALT_LENGTH
#define HPKCS7_MAX_SALT_LENGTH                      1024u               /**< 盐值最大长度 */
#endif // HPKCS7_MAX_SALT_LENGTH

#ifndef HPKCS7_MAX_IV_LENGTH
#define HPKCS7_MAX_IV_LENGTH                        64u                 /**< IV/Nonce最大长度 */
#endif // HPKCS7_MAX_IV_LENGTH

#ifndef HPKCS7_MAX_PASSWORD_LENGTH
#define HPKCS7_MAX_PASSWORD_LENGTH                  1024u               /**< 口令最大长度 */
#endif // HPKCS7_MAX_PASSWORD_LENGTH

#ifndef HPKCS7_ALLOW_WEAK_ALGORITHMS
#define HPKCS7_ALLOW_WEAK_ALGORITHMS                0                   /**< 默认是否允许MD5/SHA-1等弱摘要算法 */
#endif // HPKCS7_ALLOW_WEAK_ALGORITHMS

#ifndef HPKCS7_PEM_MAX_LABEL_LENGTH
#define HPKCS7_PEM_MAX_LABEL_LENGTH                 64u                 /**< PEM标签最大长度 */
#endif // HPKCS7_PEM_MAX_LABEL_LENGTH

#ifndef HPKCS7_PEM_MAX_LINE_LENGTH
#define HPKCS7_PEM_MAX_LINE_LENGTH                  255u                /**< PEM输入行最大长度 */
#endif // HPKCS7_PEM_MAX_LINE_LENGTH

#ifndef HPKCS7_PEM_LINE_LENGTH
#define HPKCS7_PEM_LINE_LENGTH                      64u                 /**< PEM编码每行Base64字符数，应为4的整数倍 */
#endif // HPKCS7_PEM_LINE_LENGTH

/** \brief 状态码
 */
typedef enum
{
    HPKCS7_OK                                   = 0,    /**< 成功 */
    HPKCS7_ERROR_INVALID_ARGUMENT               = -1,   /**< 参数无效 */
    HPKCS7_ERROR_TRUNCATED                      = -2,   /**< 数据截断或长度不足 */
    HPKCS7_ERROR_MALFORMED                      = -3,   /**< ASN.1/PEM结构畸形 */
    HPKCS7_ERROR_NONCANONICAL                   = -4,   /**< 非规范DER编码 */
    HPKCS7_ERROR_TRAILING_DATA                  = -5,   /**< 尾随数据或多余字段 */
    HPKCS7_ERROR_UNSUPPORTED                    = -6,   /**< 不支持的格式或能力 */
    HPKCS7_ERROR_TOO_LARGE                      = -7,   /**< 长度超过上限 */
    HPKCS7_ERROR_TOO_MANY_ELEMENTS              = -8,   /**< 元素数量超过上限 */
    HPKCS7_ERROR_DEPTH_EXCEEDED                 = -9,   /**< 递归深度超过上限 */
    HPKCS7_ERROR_DUPLICATE                      = -10,  /**< 不允许的重复字段或属性 */
    HPKCS7_ERROR_MISSING                        = -11,  /**< 缺少必需字段 */
    HPKCS7_ERROR_INVALID_INTEGER                = -12,  /**< 整数符号或数值不合要求 */
    HPKCS7_ERROR_INVALID_OID                    = -13,  /**< OID编码不合要求 */
    HPKCS7_ERROR_INVALID_PARAMETERS             = -14,  /**< AlgorithmIdentifier参数不合要求 */
    HPKCS7_ERROR_BUFFER_TOO_SMALL               = -15,  /**< 输出缓冲区容量不足 */
    HPKCS7_ERROR_ALLOCATION                     = -16,  /**< 内存分配失败 */
    HPKCS7_ERROR_PEM                            = -17,  /**< PEM装甲格式错误 */
    HPKCS7_ERROR_UNKNOWN_OID                    = -18,  /**< 未知内容类型OID */
    HPKCS7_ERROR_UNEXPECTED_TAG                 = -19,  /**< 标签与期望字段不符 */
    HPKCS7_ERROR_INVALID_SIGNATURE              = -20,  /**< 签名验证失败 */
    HPKCS7_ERROR_INVALID_ATTRIBUTE              = -21,  /**< 属性内容或组合不合要求 */
    HPKCS7_ERROR_CERTIFICATE_NOT_FOUND          = -22,  /**< 未找到匹配签名者的证书 */
    HPKCS7_ERROR_INVALID_CERTIFICATE            = -23,  /**< 证书或证书链校验失败 */
    HPKCS7_ERROR_WEAK_ALGORITHM                 = -24,  /**< 算法过弱且未显式允许 */
    HPKCS7_ERROR_UNSUPPORTED_ALGORITHM          = -25,  /**< 不支持的摘要、签名或加密算法 */
    HPKCS7_ERROR_SIGNING_FAILED                 = -26,  /**< 签名运算失败 */
    HPKCS7_ERROR_DECRYPTION_FAILED              = -27,  /**< 内容解密或认证失败 */
    HPKCS7_ERROR_RECIPIENT_NOT_FOUND            = -28,  /**< 未找到匹配接收者 */
    HPKCS7_ERROR_KEY_OPERATION_FAILED           = -29,  /**< 接收者密钥解密、解包或KDF失败 */
    HPKCS7_ERROR_POLICY_DENIED                  = -30,  /**< 密钥策略或HSM策略拒绝 */
    HPKCS7_ERROR_KEY_AGREEMENT_FAILED           = -31   /**< 密钥协商失败 */
}   hpkcs7_status_t;

/** \brief 解析与编码上限
 *
 * 传入NULL时使用宏定义的默认值。字段为0表示对应上限为0。
 */
typedef struct
{
    size_t max_input_length;                    /**< 输入长度上限 */
    size_t max_depth;                           /**< 嵌套深度上限 */
    size_t max_elements;                        /**< 元素总数上限 */
    size_t max_content_length;                  /**< 内容/属性值长度上限 */
    size_t max_oid_length;                      /**< OID内容长度上限 */
    size_t max_algorithm_parameters_length;     /**< 算法参数DER长度上限 */
    size_t max_attributes;                      /**< 属性数量上限 */
    size_t max_attribute_values;                /**< 单属性值数量上限 */
    size_t max_certificates;                    /**< 证书数量上限 */
    size_t max_crls;                            /**< CRL数量上限 */
    size_t max_signers;                         /**< SignedData签名者数量上限 */
    size_t max_signature_length;                /**< 单个签名值长度上限 */
    size_t max_recipients;                      /**< EnvelopedData接收者数量上限 */
    size_t max_encrypted_key_length;            /**< 单接收者加密密钥长度上限 */
    size_t max_kdf_iterations;                  /**< 密钥派生最大迭代次数 */
    size_t max_salt_length;                     /**< 盐值长度上限 */
    size_t max_iv_length;                       /**< IV/Nonce长度上限 */
    size_t max_password_length;                 /**< 口令长度上限 */
}   hpkcs7_limits_t;

/** \brief ASN.1编码规则
 */
typedef enum
{
    HPKCS7_ASN1_DER                            = 0,    /**< 严格DER(规范BER子集) */
    HPKCS7_ASN1_BER                            = 1     /**< BER(允许非规范长度、不定长及非规范布尔等BER编码) */
}   hpkcs7_asn1_encoding_t;

/** \brief 解析得到的TLV元素
 */
typedef struct
{
    hasn1_ber_type_t type;                      /**< 标签 */
    const uint8_t *raw;                         /**< 完整TLV起始地址 */
    size_t length;                              /**< 完整TLV长度 */
    const uint8_t *value;                       /**< 值起始地址 */
    size_t value_length;                        /**< 值长度 */
    bool constructed;                           /**< 是否为构造类型 */
    bool indefinite;                            /**< 是否为BER不定长编码 */
}   hpkcs7_tlv_t;

/** \brief 获取默认上限
 *
 * \param limits hpkcs7_limits_t* 上限结构
 */
void hpkcs7_limits_init(hpkcs7_limits_t *limits);

/** \brief 获取状态码说明
 *
 * \param status hpkcs7_status_t 状态码
 * \return const char* 说明字符串
 */
const char *hpkcs7_status_string(hpkcs7_status_t status);

/** \brief ASN.1校验
 *
 * DER按X.690规范编码严格校验，包括标签、最小长度编码、原始/构造类型、
 * 整数最小编码、BOOLEAN真值、OID子标识最小编码、NULL/BIT STRING内容、
 * SET元素排序、递归深度、元素总数及尾随数据。
 * BER模式校验BER结构合法性，允许非规范长度、不定长及非规范布尔等编码。
 *
 * \param data const uint8_t* 输入数据
 * \param length size_t 输入长度
 * \param encoding hpkcs7_asn1_encoding_t 编码规则
 * \param limits const hpkcs7_limits_t* 上限，可为NULL
 * \return hpkcs7_status_t 状态
 */
hpkcs7_status_t hpkcs7_asn1_validate(const uint8_t *data,size_t length,hpkcs7_asn1_encoding_t encoding,const hpkcs7_limits_t *limits);

/** \brief 严格DER校验
 *
 * \param data const uint8_t* 输入数据
 * \param length size_t 输入长度
 * \param limits const hpkcs7_limits_t* 上限，可为NULL
 * \return hpkcs7_status_t 状态
 */
hpkcs7_status_t hpkcs7_der_validate(const uint8_t *data,size_t length,const hpkcs7_limits_t *limits);

/** \brief BER校验
 *
 * \param data const uint8_t* 输入数据
 * \param length size_t 输入长度
 * \param limits const hpkcs7_limits_t* 上限，可为NULL
 * \return hpkcs7_status_t 状态
 */
hpkcs7_status_t hpkcs7_ber_validate(const uint8_t *data,size_t length,const hpkcs7_limits_t *limits);

/** \brief 解析一个TLV元素
 *
 * 仅解析并校验起始位置的一个完整TLV，允许其后存在未消费数据。
 *
 * \param data const uint8_t* 输入数据
 * \param length size_t 输入长度
 * \param encoding hpkcs7_asn1_encoding_t 编码规则
 * \param limits const hpkcs7_limits_t* 上限，可为NULL
 * \param tlv hpkcs7_tlv_t* 输出TLV信息
 * \param consumed size_t* 输出已消费字节数
 * \return hpkcs7_status_t 状态
 */
hpkcs7_status_t hpkcs7_tlv_parse(const uint8_t *data,size_t length,hpkcs7_asn1_encoding_t encoding,const hpkcs7_limits_t *limits,hpkcs7_tlv_t *tlv,size_t *consumed);

/** \brief 判断TLV是否为指定通用类标签
 */
bool hpkcs7_tlv_is_universal(const hpkcs7_tlv_t *tlv,uint64_t tag,bool constructed);

/** \brief 判断TLV是否为指定上下文类标签
 */
bool hpkcs7_tlv_is_context(const hpkcs7_tlv_t *tlv,uint64_t tag,bool constructed);

/** \brief OID对象(拥有数据所有权)
 */
typedef struct
{
    uint8_t *data;                              /**< OID内容字节(不含TLV头) */
    size_t length;                              /**< OID内容长度 */
}   hpkcs7_oid_t;

/** \brief OID初始化
 */
void hpkcs7_oid_init(hpkcs7_oid_t *oid);

/** \brief OID释放并清零
 */
void hpkcs7_oid_free(hpkcs7_oid_t *oid);

/** \brief OID复制
 *
 * \param oid hpkcs7_oid_t* 目标OID
 * \param data const uint8_t* OID内容字节
 * \param length size_t 长度
 * \param limits const hpkcs7_limits_t* 上限，可为NULL
 * \return hpkcs7_status_t 状态
 */
hpkcs7_status_t hpkcs7_oid_copy(hpkcs7_oid_t *oid,const uint8_t *data,size_t length,const hpkcs7_limits_t *limits);

/** \brief OID比较
 */
bool hpkcs7_oid_equal(const hpkcs7_oid_t *oid,const uint8_t *data,size_t length);

/** \brief 解码DER OBJECT IDENTIFIER
 *
 * \param der const uint8_t* 完整DER TLV
 * \param der_length size_t DER长度
 * \param oid hpkcs7_oid_t* 输出OID
 * \param limits const hpkcs7_limits_t* 上限，可为NULL
 * \return hpkcs7_status_t 状态
 */
hpkcs7_status_t hpkcs7_oid_decode(const uint8_t *der,size_t der_length,hpkcs7_oid_t *oid,const hpkcs7_limits_t *limits);

/** \brief 编码DER OBJECT IDENTIFIER
 *
 * output为NULL时仅计算所需长度。
 *
 * \param oid const hpkcs7_oid_t* OID
 * \param output uint8_t* 输出缓冲区
 * \param output_capacity size_t 输出容量
 * \param output_length size_t* 输出长度
 * \param limits const hpkcs7_limits_t* 上限，可为NULL
 * \return hpkcs7_status_t 状态
 */
hpkcs7_status_t hpkcs7_oid_encode(const hpkcs7_oid_t *oid,uint8_t *output,size_t output_capacity,size_t *output_length,const hpkcs7_limits_t *limits);

/** \brief 内容类型
 */
typedef enum
{
    HPKCS7_CONTENT_TYPE_UNKNOWN                  = 0,    /**< 未知 */
    HPKCS7_CONTENT_TYPE_DATA                     = 1,    /**< id-data */
    HPKCS7_CONTENT_TYPE_SIGNED_DATA              = 2,    /**< id-signedData */
    HPKCS7_CONTENT_TYPE_ENVELOPED_DATA           = 3,    /**< id-envelopedData */
    HPKCS7_CONTENT_TYPE_SIGNED_AND_ENVELOPED     = 4,    /**< id-signedAndEnvelopedData */
    HPKCS7_CONTENT_TYPE_DIGESTED_DATA            = 5,    /**< id-digestedData */
    HPKCS7_CONTENT_TYPE_ENCRYPTED_DATA           = 6,    /**< id-encryptedData */
    HPKCS7_CONTENT_TYPE_AUTHENTICATED_DATA       = 7,    /**< id-ct-authData */
    HPKCS7_CONTENT_TYPE_COMPRESSED_DATA          = 8,    /**< id-ct-compressedData */
    HPKCS7_CONTENT_TYPE_AUTH_ENVELOPED_DATA      = 9     /**< id-ct-authEnvelopedData */
}   hpkcs7_content_type_t;

/** \brief 获取内容类型OID
 *
 * \param type hpkcs7_content_type_t 内容类型
 * \param length size_t* 输出OID内容长度
 * \return const uint8_t* OID内容字节，未知类型返回NULL
 */
const uint8_t *hpkcs7_content_type_oid(hpkcs7_content_type_t type,size_t *length);

/** \brief 由OID内容获取内容类型
 *
 * \param oid const uint8_t* OID内容字节
 * \param length size_t 长度
 * \return hpkcs7_content_type_t 内容类型
 */
hpkcs7_content_type_t hpkcs7_content_type_from_oid(const uint8_t *oid,size_t length);

/** \brief 严格PEM解码
 *
 * 仅接受单个完整PEM块，前后只允许空白字符；标签须与expected_label一致(为NULL时不检查)。
 * der为NULL时仅计算所需长度；失败时不写入部分结果。
 *
 * \param pem const uint8_t* PEM输入
 * \param pem_length size_t PEM长度
 * \param expected_label const char* 期望标签，可为NULL
 * \param der uint8_t* DER输出缓冲区，可为NULL
 * \param der_capacity size_t DER缓冲区容量
 * \param der_length size_t* 输出DER长度
 * \param limits const hpkcs7_limits_t* 上限，可为NULL
 * \return hpkcs7_status_t 状态
 */
hpkcs7_status_t hpkcs7_pem_decode(const uint8_t *pem,size_t pem_length,const char *expected_label,uint8_t *der,size_t der_capacity,size_t *der_length,const hpkcs7_limits_t *limits);

/** \brief PEM编码
 *
 * pem为NULL时仅计算所需长度。
 *
 * \param der const uint8_t* DER输入
 * \param der_length size_t DER长度
 * \param label const char* PEM标签
 * \param pem uint8_t* PEM输出缓冲区，可为NULL
 * \param pem_capacity size_t PEM缓冲区容量
 * \param pem_length size_t* 输出PEM长度
 * \return hpkcs7_status_t 状态
 */
hpkcs7_status_t hpkcs7_pem_encode(const uint8_t *der,size_t der_length,const char *label,uint8_t *pem,size_t pem_capacity,size_t *pem_length);

/** \brief 解码版本号(严格DER非负整数)
 *
 * 拒绝负数、非最小整数编码、空内容及超出uint32_t的值。
 *
 * \param der const uint8_t* 完整DER INTEGER TLV
 * \param der_length size_t DER长度
 * \param version uint32_t* 输出版本号
 * \param limits const hpkcs7_limits_t* 上限，可为NULL
 * \return hpkcs7_status_t 状态
 */
hpkcs7_status_t hpkcs7_version_parse(const uint8_t *der,size_t der_length,uint32_t *version,const hpkcs7_limits_t *limits);

/** \brief 编码版本号
 *
 * output为NULL时仅计算所需长度。
 *
 * \param version uint32_t 版本号
 * \param output uint8_t* 输出缓冲区
 * \param output_capacity size_t 输出容量
 * \param output_length size_t* 输出长度
 * \return hpkcs7_status_t 状态
 */
hpkcs7_status_t hpkcs7_version_encode(uint32_t version,uint8_t *output,size_t output_capacity,size_t *output_length);

/** \brief 算法标识
 */
typedef struct
{
    hpkcs7_oid_t algorithm;                     /**< 算法OID */
    uint8_t *parameters;                        /**< 参数完整DER TLV */
    size_t parameters_length;                   /**< 参数DER长度 */
    bool has_parameters;                        /**< 是否携带参数 */
}   hpkcs7_algorithm_identifier_t;

/** \brief 算法标识初始化
 */
void hpkcs7_algorithm_identifier_init(hpkcs7_algorithm_identifier_t *algorithm);

/** \brief 算法标识释放并清零
 */
void hpkcs7_algorithm_identifier_free(hpkcs7_algorithm_identifier_t *algorithm);

/** \brief 设置算法标识
 *
 * parameters_der为NULL且parameters_length为0时表示无参数；否则须为单个完整DER TLV。
 *
 * \param algorithm hpkcs7_algorithm_identifier_t* 目标
 * \param oid const uint8_t* 算法OID内容
 * \param oid_length size_t OID长度
 * \param parameters_der const uint8_t* 参数DER TLV，可为NULL
 * \param parameters_length size_t 参数DER长度
 * \param limits const hpkcs7_limits_t* 上限，可为NULL
 * \return hpkcs7_status_t 状态
 */
hpkcs7_status_t hpkcs7_algorithm_identifier_set(hpkcs7_algorithm_identifier_t *algorithm,const uint8_t *oid,size_t oid_length,const uint8_t *parameters_der,size_t parameters_length,const hpkcs7_limits_t *limits);

/** \brief 解析DER AlgorithmIdentifier
 *
 * 结构为SEQUENCE { algorithm OID, parameters ANY DEFINED BY algorithm OPTIONAL }，
 * 参数至多一个且必须为规范DER TLV。
 *
 * \param der const uint8_t* 完整DER TLV
 * \param der_length size_t DER长度
 * \param algorithm hpkcs7_algorithm_identifier_t* 输出
 * \param limits const hpkcs7_limits_t* 上限，可为NULL
 * \return hpkcs7_status_t 状态
 */
hpkcs7_status_t hpkcs7_algorithm_identifier_parse(const uint8_t *der,size_t der_length,hpkcs7_algorithm_identifier_t *algorithm,const hpkcs7_limits_t *limits);

/** \brief 编码DER AlgorithmIdentifier
 *
 * output为NULL时仅计算所需长度。
 */
hpkcs7_status_t hpkcs7_algorithm_identifier_encode(const hpkcs7_algorithm_identifier_t *algorithm,uint8_t *output,size_t output_capacity,size_t *output_length,const hpkcs7_limits_t *limits);

/** \brief 属性
 */
typedef struct
{
    hpkcs7_oid_t type;                          /**< 属性类型OID */
    uint8_t **values;                           /**< 属性值(每个为完整DER TLV) */
    size_t *value_lengths;                      /**< 属性值长度 */
    size_t value_count;                         /**< 属性值数量 */
}   hpkcs7_attribute_t;

/** \brief 属性初始化
 */
void hpkcs7_attribute_init(hpkcs7_attribute_t *attribute);

/** \brief 属性释放并清零
 */
void hpkcs7_attribute_free(hpkcs7_attribute_t *attribute);

/** \brief 解析DER Attribute
 *
 * 结构为SEQUENCE { type OID, values SET OF ANY }，values至少一个元素。
 */
hpkcs7_status_t hpkcs7_attribute_parse(const uint8_t *der,size_t der_length,const hpkcs7_limits_t *limits,hpkcs7_attribute_t *attribute);

/** \brief 编码DER Attribute
 *
 * 属性值按DER SET OF规则排序后编码；output为NULL时仅计算所需长度。
 */
hpkcs7_status_t hpkcs7_attribute_encode(const hpkcs7_attribute_t *attribute,uint8_t *output,size_t output_capacity,size_t *output_length,const hpkcs7_limits_t *limits);

/** \brief 属性集合
 */
typedef struct
{
    hpkcs7_attribute_t *items;                  /**< 属性数组 */
    size_t count;                               /**< 属性数量 */
}   hpkcs7_attributes_t;

/** \brief 属性集合初始化
 */
void hpkcs7_attributes_init(hpkcs7_attributes_t *attributes);

/** \brief 属性集合释放并清零
 */
void hpkcs7_attributes_free(hpkcs7_attributes_t *attributes);

/** \brief 解析DER SET OF Attribute
 *
 * 输入须为完整DER SET TLV；重复属性类型返回HPKCS7_ERROR_DUPLICATE。
 */
hpkcs7_status_t hpkcs7_attributes_parse(const uint8_t *der,size_t der_length,const hpkcs7_limits_t *limits,hpkcs7_attributes_t *attributes);

/** \brief 编码DER SET OF Attribute
 *
 * 属性按DER SET OF规则排序后编码；output为NULL时仅计算所需长度。
 */
hpkcs7_status_t hpkcs7_attributes_encode(const hpkcs7_attributes_t *attributes,uint8_t *output,size_t output_capacity,size_t *output_length,const hpkcs7_limits_t *limits);

/** \brief 查找属性
 */
hpkcs7_status_t hpkcs7_attributes_get(const hpkcs7_attributes_t *attributes,const uint8_t *oid,size_t oid_length,const hpkcs7_attribute_t **attribute);

/** \brief ContentInfo
 *
 * content保存内容类型的完整DER TLV(显式[0]内部对象)。已知类型为id-data时，
 * data保存OCTET STRING内容副本，其余内容类型仅作为不透明DER容器保留，
 * 供上层协议按各自结构解析。
 */
typedef struct
{
    hpkcs7_oid_t content_type;                  /**< 内容类型OID */
    hpkcs7_content_type_t known_type;           /**< 已知内容类型 */
    bool has_content;                           /**< 是否携带content字段 */
    uint8_t *content;                           /**< 内容完整DER TLV */
    size_t content_length;                      /**< 内容DER长度 */
    uint8_t *data;                              /**< id-data的OCTET STRING内容副本 */
    size_t data_length;                         /**< id-data内容长度 */
}   hpkcs7_content_info_t;

/** \brief ContentInfo初始化
 */
void hpkcs7_content_info_init(hpkcs7_content_info_t *info);

/** \brief ContentInfo释放并清零
 */
void hpkcs7_content_info_free(hpkcs7_content_info_t *info);

/** \brief 设置id-data内容
 *
 * 生成OCTET STRING内容并设置内容类型为id-data。info须已初始化或为零。
 */
hpkcs7_status_t hpkcs7_content_info_set_data(hpkcs7_content_info_t *info,const uint8_t *data,size_t data_length,const hpkcs7_limits_t *limits);

/** \brief 解析DER ContentInfo
 *
 * 结构为SEQUENCE { contentType OID, content [0] EXPLICIT ANY }。
 * contentType须为已声明的内容类型OID且必须携带content字段。
 * 内容必须是单个规范DER TLV且完整校验其子树。
 */
hpkcs7_status_t hpkcs7_content_info_parse(const uint8_t *der,size_t der_length,const hpkcs7_limits_t *limits,hpkcs7_content_info_t *info);

/** \brief 严格PEM解码并解析ContentInfo
 *
 * \param pem const uint8_t* PEM输入
 * \param pem_length size_t PEM长度
 * \param expected_label const char* 期望PEM标签，可为NULL
 * \param limits const hpkcs7_limits_t* 上限，可为NULL
 * \param info hpkcs7_content_info_t* 输出
 * \return hpkcs7_status_t 状态
 */
hpkcs7_status_t hpkcs7_content_info_parse_pem(const uint8_t *pem,size_t pem_length,const char *expected_label,const hpkcs7_limits_t *limits,hpkcs7_content_info_t *info);

/** \brief 编码DER ContentInfo
 *
 * output为NULL时仅计算所需长度。
 */
hpkcs7_status_t hpkcs7_content_info_encode(const hpkcs7_content_info_t *info,uint8_t *output,size_t output_capacity,size_t *output_length,const hpkcs7_limits_t *limits);

/** \brief 证书选择类型
 */
typedef enum
{
    HPKCS7_CERTIFICATE_CHOICE_CERTIFICATE          = 0,    /**< Certificate (SEQUENCE) */
    HPKCS7_CERTIFICATE_CHOICE_EXTENDED             = 1,    /**< extendedCertificate [0] */
    HPKCS7_CERTIFICATE_CHOICE_ATTRIBUTE_V1         = 2,    /**< v1AttrCert [1] */
    HPKCS7_CERTIFICATE_CHOICE_ATTRIBUTE_V2         = 3,    /**< v2AttrCert [2] */
    HPKCS7_CERTIFICATE_CHOICE_OTHER                = 4     /**< other [3] */
}   hpkcs7_certificate_choice_type_t;

/** \brief 证书引用(保存完整DER TLV)
 */
typedef struct
{
    hpkcs7_certificate_choice_type_t type;      /**< 选择类型 */
    uint8_t *der;                               /**< 完整DER TLV */
    size_t der_length;                          /**< DER长度 */
}   hpkcs7_certificate_choice_t;

/** \brief 证书选择释放并清零
 */
void hpkcs7_certificate_choice_free(hpkcs7_certificate_choice_t *choice);

/** \brief 解析证书选择
 */
hpkcs7_status_t hpkcs7_certificate_choice_parse(const uint8_t *der,size_t der_length,const hpkcs7_limits_t *limits,hpkcs7_certificate_choice_t *choice);

/** \brief 编码证书选择
 *
 * output为NULL时仅计算所需长度。
 */
hpkcs7_status_t hpkcs7_certificate_choice_encode(const hpkcs7_certificate_choice_t *choice,uint8_t *output,size_t output_capacity,size_t *output_length,const hpkcs7_limits_t *limits);

/** \brief 证书集合([0] IMPLICIT SET OF CertificateChoices)
 */
typedef struct
{
    hpkcs7_certificate_choice_t *items;         /**< 证书选择数组 */
    size_t count;                               /**< 数量 */
}   hpkcs7_certificate_set_t;

/** \brief 证书集合初始化
 */
void hpkcs7_certificate_set_init(hpkcs7_certificate_set_t *set);

/** \brief 证书集合释放并清零
 */
void hpkcs7_certificate_set_free(hpkcs7_certificate_set_t *set);

/** \brief 解析[0] IMPLICIT SET OF CertificateChoices
 */
hpkcs7_status_t hpkcs7_certificate_set_parse(const uint8_t *der,size_t der_length,const hpkcs7_limits_t *limits,hpkcs7_certificate_set_t *set);

/** \brief 编码[0] IMPLICIT SET OF CertificateChoices
 */
hpkcs7_status_t hpkcs7_certificate_set_encode(const hpkcs7_certificate_set_t *set,uint8_t *output,size_t output_capacity,size_t *output_length,const hpkcs7_limits_t *limits);

/** \brief CRL选择类型
 */
typedef enum
{
    HPKCS7_REVOCATION_CHOICE_CRL                   = 0,    /**< CertificateList (SEQUENCE) */
    HPKCS7_REVOCATION_CHOICE_OTHER                 = 1     /**< other [1] */
}   hpkcs7_revocation_choice_type_t;

/** \brief CRL引用(保存完整DER TLV)
 */
typedef struct
{
    hpkcs7_revocation_choice_type_t type;       /**< 选择类型 */
    uint8_t *der;                               /**< 完整DER TLV */
    size_t der_length;                          /**< DER长度 */
}   hpkcs7_revocation_choice_t;

/** \brief CRL选择释放并清零
 */
void hpkcs7_revocation_choice_free(hpkcs7_revocation_choice_t *choice);

/** \brief 解析CRL选择
 */
hpkcs7_status_t hpkcs7_revocation_choice_parse(const uint8_t *der,size_t der_length,const hpkcs7_limits_t *limits,hpkcs7_revocation_choice_t *choice);

/** \brief 编码CRL选择
 */
hpkcs7_status_t hpkcs7_revocation_choice_encode(const hpkcs7_revocation_choice_t *choice,uint8_t *output,size_t output_capacity,size_t *output_length,const hpkcs7_limits_t *limits);

/** \brief CRL集合([1] IMPLICIT SET OF RevocationInfoChoices)
 */
typedef struct
{
    hpkcs7_revocation_choice_t *items;          /**< CRL选择数组 */
    size_t count;                               /**< 数量 */
}   hpkcs7_revocation_set_t;

/** \brief CRL集合初始化
 */
void hpkcs7_revocation_set_init(hpkcs7_revocation_set_t *set);

/** \brief CRL集合释放并清零
 */
void hpkcs7_revocation_set_free(hpkcs7_revocation_set_t *set);

/** \brief 解析[1] IMPLICIT SET OF RevocationInfoChoices
 */
hpkcs7_status_t hpkcs7_revocation_set_parse(const uint8_t *der,size_t der_length,const hpkcs7_limits_t *limits,hpkcs7_revocation_set_t *set);

/** \brief 编码[1] IMPLICIT SET OF RevocationInfoChoices
 */
hpkcs7_status_t hpkcs7_revocation_set_encode(const hpkcs7_revocation_set_t *set,uint8_t *output,size_t output_capacity,size_t *output_length,const hpkcs7_limits_t *limits);

/** \brief 签名者标识类型
 */
typedef enum
{
    HPKCS7_SIGNER_IDENTIFIER_ISSUER_AND_SERIAL      = 0,    /**< IssuerAndSerialNumber */
    HPKCS7_SIGNER_IDENTIFIER_SUBJECT_KEY_IDENTIFIER = 1     /**< SubjectKeyIdentifier */
}   hpkcs7_signer_identifier_type_t;

/** \brief 签名者标识
 *
 * IssuerAndSerialNumber模式下issuer为Name完整DER TLV，serial_number为
 * INTEGER完整DER TLV；SubjectKeyIdentifier模式下subject_key_identifier
 * 为OCTET STRING内容字节。
 */
typedef struct
{
    hpkcs7_signer_identifier_type_t type;       /**< 标识类型 */
    uint8_t *issuer;                            /**< 签发者Name完整DER TLV */
    size_t issuer_length;                       /**< 签发者Name DER长度 */
    uint8_t *serial_number;                     /**< 序列号完整DER INTEGER TLV */
    size_t serial_number_length;                /**< 序列号DER长度 */
    uint8_t *subject_key_identifier;            /**< SubjectKeyIdentifier内容 */
    size_t subject_key_identifier_length;       /**< SubjectKeyIdentifier长度 */
}   hpkcs7_signer_identifier_t;

/** \brief 签名者标识初始化
 */
void hpkcs7_signer_identifier_init(hpkcs7_signer_identifier_t *identifier);

/** \brief 签名者标识释放并清零
 */
void hpkcs7_signer_identifier_free(hpkcs7_signer_identifier_t *identifier);

/** \brief 解析DER SignerIdentifier
 */
hpkcs7_status_t hpkcs7_signer_identifier_parse(const uint8_t *der,size_t der_length,const hpkcs7_limits_t *limits,hpkcs7_signer_identifier_t *identifier);

/** \brief 编码DER SignerIdentifier
 *
 * output为NULL时仅计算所需长度。
 */
hpkcs7_status_t hpkcs7_signer_identifier_encode(const hpkcs7_signer_identifier_t *identifier,uint8_t *output,size_t output_capacity,size_t *output_length,const hpkcs7_limits_t *limits);

/** \brief 算法标识集合(SET OF AlgorithmIdentifier)
 */
typedef struct
{
    hpkcs7_algorithm_identifier_t *items;       /**< 算法标识数组 */
    size_t count;                               /**< 数量 */
}   hpkcs7_algorithm_identifier_set_t;

/** \brief 算法标识集合初始化
 */
void hpkcs7_algorithm_identifier_set_init(hpkcs7_algorithm_identifier_set_t *set);

/** \brief 算法标识集合释放并清零
 */
void hpkcs7_algorithm_identifier_set_free(hpkcs7_algorithm_identifier_set_t *set);

/** \brief 封装内容信息
 *
 * content为eContent OCTET STRING的内容字节(不含TLV标签与长度)。
 */
typedef struct
{
    hpkcs7_oid_t content_type;                  /**< eContentType OID */
    bool has_content;                           /**< 是否携带eContent */
    uint8_t *content;                           /**< eContent内容字节 */
    size_t content_length;                      /**< eContent内容长度 */
}   hpkcs7_encapsulated_content_info_t;

/** \brief 封装内容信息初始化
 */
void hpkcs7_encapsulated_content_info_init(hpkcs7_encapsulated_content_info_t *info);

/** \brief 封装内容信息释放并清零
 */
void hpkcs7_encapsulated_content_info_free(hpkcs7_encapsulated_content_info_t *info);

/** \brief SignerInfo
 */
typedef struct
{
    uint32_t version;                           /**< SignerInfo版本(1或3) */
    hpkcs7_signer_identifier_t sid;             /**< 签名者标识 */
    hpkcs7_algorithm_identifier_t digest_algorithm;     /**< 摘要算法 */
    bool has_signed_attributes;                 /**< 是否携带signedAttrs */
    hpkcs7_attributes_t signed_attributes;      /**< signedAttrs */
    hpkcs7_algorithm_identifier_t signature_algorithm;  /**< 签名算法 */
    uint8_t *signature;                         /**< 签名值(OCTET STRING内容) */
    size_t signature_length;                    /**< 签名值长度 */
    bool has_unsigned_attributes;               /**< 是否携带unsignedAttrs */
    hpkcs7_attributes_t unsigned_attributes;    /**< unsignedAttrs */
}   hpkcs7_signer_info_t;

/** \brief SignerInfo初始化
 */
void hpkcs7_signer_info_init(hpkcs7_signer_info_t *info);

/** \brief SignerInfo释放并清零
 */
void hpkcs7_signer_info_free(hpkcs7_signer_info_t *info);

/** \brief SignedData
 */
typedef struct
{
    uint32_t version;                           /**< SignedData版本 */
    hpkcs7_algorithm_identifier_set_t digest_algorithms;    /**< digestAlgorithms */
    hpkcs7_encapsulated_content_info_t encapsulated_content_info;   /**< encapContentInfo */
    bool has_certificates;                      /**< 是否携带certificates */
    hpkcs7_certificate_set_t certificates;      /**< certificates */
    bool has_crls;                              /**< 是否携带crls */
    hpkcs7_revocation_set_t crls;               /**< crls */
    hpkcs7_signer_info_t *signer_infos;         /**< signerInfos数组 */
    size_t signer_info_count;                   /**< signerInfos数量 */
}   hpkcs7_signed_data_t;

/** \brief SignedData初始化
 */
void hpkcs7_signed_data_init(hpkcs7_signed_data_t *signed_data);

/** \brief SignedData释放并清零
 */
void hpkcs7_signed_data_free(hpkcs7_signed_data_t *signed_data);

/** \brief 解析DER ContentInfo(签名数据)
 *
 * 输入为完整ContentInfo DER, contentType必须为id-signedData。
 */
hpkcs7_status_t hpkcs7_signed_data_parse(const uint8_t *der,size_t der_length,const hpkcs7_limits_t *limits,hpkcs7_signed_data_t *signed_data);

/** \brief 严格PEM解码并解析ContentInfo(签名数据)
 */
hpkcs7_status_t hpkcs7_signed_data_parse_pem(const uint8_t *pem,size_t pem_length,const char *expected_label,const hpkcs7_limits_t *limits,hpkcs7_signed_data_t *signed_data);

/** \brief 编码DER ContentInfo(签名数据)
 *
 * 生成规范DER并排序SET OF字段；output为NULL时仅计算所需长度。
 */
hpkcs7_status_t hpkcs7_signed_data_encode(const hpkcs7_signed_data_t *signed_data,uint8_t *output,size_t output_capacity,size_t *output_length,const hpkcs7_limits_t *limits);

/** \brief 单个签名者配置
 */
typedef struct
{
    const uint8_t *certificate;                 /**< 签名者X.509证书DER */
    size_t certificate_length;                  /**< 证书DER长度 */
    const hx509_private_key_t *private_key;     /**< 私钥，可绑定HSM密钥 */
    hx509_signature_algorithm_t signature_algorithm;    /**< 签名算法 */
    hx509_digest_algorithm_t digest_algorithm;  /**< 摘要算法，NONE时按签名算法或默认值推导 */
    hpkcs7_signer_identifier_type_t identifier_type;    /**< 签名者标识类型 */
    bool omit_signed_attributes;                /**< 是否省略signedAttrs */
    bool include_signing_time;                  /**< 是否添加signing-time属性 */
    int64_t signing_time;                       /**< signing-time Unix时间，0表示当前时间 */
    const hpkcs7_attributes_t *additional_signed_attributes;    /**< 额外signedAttrs，不得与自动属性重复 */
    const hpkcs7_attributes_t *unsigned_attributes;     /**< unsignedAttrs，可为NULL */
    bool omit_certificate;                      /**< 是否不将签名者证书嵌入certificates */
}   hpkcs7_signer_params_t;

/** \brief SignedData签名配置
 */
typedef struct
{
    const uint8_t *content_type;                /**< 封装内容类型OID内容，NULL表示id-data */
    size_t content_type_length;                 /**< 封装内容类型OID长度 */
    const uint8_t *content;                     /**< 待签名内容 */
    size_t content_length;                      /**< 内容长度 */
    bool detached;                              /**< 是否生成detached SignedData */
    const hpkcs7_signer_params_t *signers;      /**< 签名者配置数组 */
    size_t signer_count;                        /**< 签名者数量 */
    const hpkcs7_certificate_choice_t *certificates;    /**< 额外嵌入证书 */
    size_t certificate_count;                   /**< 额外证书数量 */
    const hpkcs7_revocation_choice_t *crls;     /**< 嵌入CRL */
    size_t crl_count;                           /**< CRL数量 */
    bool allow_weak_algorithms;                 /**< 是否允许弱摘要算法 */
}   hpkcs7_signed_data_sign_params_t;

/** \brief 生成SignedData签名
 *
 * 每个签名者必须提供证书与私钥；签名算法与摘要算法须兼容。
 * HSM绑定的私钥仅通过HSM完成签名，失败时不回落软件私钥。
 */
hpkcs7_status_t hpkcs7_signed_data_sign(const hpkcs7_signed_data_sign_params_t *params,hpkcs7_signed_data_t *signed_data,const hpkcs7_limits_t *limits);

/** \brief DER数据切片
 */
typedef struct
{
    const uint8_t *data;                        /**< 数据地址 */
    size_t length;                              /**< 数据长度 */
}   hpkcs7_slice_t;

/** \brief SignedData验签配置
 */
typedef struct
{
    const uint8_t *detached_content;            /**< detached内容，仅detached SignedData使用 */
    size_t detached_content_length;             /**< detached内容长度 */
    const hpkcs7_slice_t *extra_certificates;   /**< 外部候选证书 */
    size_t extra_certificate_count;             /**< 外部候选证书数量 */
    const hpkcs7_slice_t *extra_crls;           /**< 外部CRL */
    size_t extra_crl_count;                     /**< 外部CRL数量 */
    const hpkcs7_slice_t *trusted_certificates; /**< 链路验证信任锚 */
    size_t trusted_certificate_count;           /**< 信任锚数量 */
    bool validate_certificate_chain;            /**< 是否校验证书链 */
    bool check_revocation;                      /**< 链路验证时是否检查CRL吊销 */
    bool revocation_soft_fail;                  /**< 无法确定吊销状态时是否容忍 */
    int64_t validation_time;                    /**< 链验证Unix时间，0表示当前时间 */
    hx509_key_purpose_t purpose;                /**< 链验证用途 */
    bool allow_weak_algorithms;                 /**< 是否允许弱摘要算法 */
}   hpkcs7_signed_data_verify_options_t;

/** \brief SignedData验签
 *
 * 验证所有签名者：signerIdentifier匹配证书、signedAttrs(若存在)的
 * content-type/message-digest、签名值及可选的证书链/吊销状态。
 */
hpkcs7_status_t hpkcs7_signed_data_verify(const hpkcs7_signed_data_t *signed_data,const hpkcs7_signed_data_verify_options_t *options,const hpkcs7_limits_t *limits);

/** \brief RecipientInfo类型
 */
typedef enum
{
    HPKCS7_RECIPIENT_INFO_KEY_TRANS              = 0,    /**< KeyTransRecipientInfo */
    HPKCS7_RECIPIENT_INFO_KEY_AGREE              = 1,    /**< KeyAgreeRecipientInfo */
    HPKCS7_RECIPIENT_INFO_KEK                    = 2,    /**< KEKRecipientInfo */
    HPKCS7_RECIPIENT_INFO_PASSWORD               = 3,    /**< PasswordRecipientInfo */
    HPKCS7_RECIPIENT_INFO_OTHER                  = 4     /**< OtherRecipientInfo(id-ori-kem) */
}   hpkcs7_recipient_info_type_t;

/** \brief 接收者标识类型
 */
typedef enum
{
    HPKCS7_RECIPIENT_IDENTIFIER_ISSUER_AND_SERIAL      = 0,    /**< IssuerAndSerialNumber */
    HPKCS7_RECIPIENT_IDENTIFIER_SUBJECT_KEY_IDENTIFIER = 1     /**< SubjectKeyIdentifier */
}   hpkcs7_recipient_identifier_type_t;

/** \brief 接收者标识
 *
 * IssuerAndSerialNumber模式下issuer为Name完整DER TLV，serial_number为
 * INTEGER完整DER TLV；SubjectKeyIdentifier模式下保存标识内容字节。
 * KeyAgreeRecipientIdentifier的RecipientKeyIdentifier可选date与other保存完整DER TLV。
 */
typedef struct
{
    hpkcs7_recipient_identifier_type_t type;    /**< 标识类型 */
    uint8_t *issuer;                            /**< 签发者Name完整DER TLV */
    size_t issuer_length;                       /**< 签发者Name DER长度 */
    uint8_t *serial_number;                     /**< 序列号完整DER INTEGER TLV */
    size_t serial_number_length;                /**< 序列号DER长度 */
    uint8_t *subject_key_identifier;            /**< SubjectKeyIdentifier内容 */
    size_t subject_key_identifier_length;       /**< SubjectKeyIdentifier长度 */
    bool has_date;                              /**< KeyAgree标识是否携带date */
    uint8_t *date;                              /**< GeneralizedTime完整DER TLV */
    size_t date_length;                         /**< date DER长度 */
    bool has_other;                             /**< KeyAgree标识是否携带other */
    uint8_t *other;                             /**< OtherKeyAttribute完整DER TLV */
    size_t other_length;                        /**< other DER长度 */
}   hpkcs7_recipient_identifier_t;

void hpkcs7_recipient_identifier_init(hpkcs7_recipient_identifier_t *identifier);
void hpkcs7_recipient_identifier_free(hpkcs7_recipient_identifier_t *identifier);
hpkcs7_status_t hpkcs7_recipient_identifier_parse(const uint8_t *der,size_t der_length,const hpkcs7_limits_t *limits,hpkcs7_recipient_identifier_t *identifier);
hpkcs7_status_t hpkcs7_recipient_identifier_encode(const hpkcs7_recipient_identifier_t *identifier,uint8_t *output,size_t output_capacity,size_t *output_length,const hpkcs7_limits_t *limits);
/** \brief 按接收者上下文解析/编码RecipientIdentifier
 *
 * key_agree为true时按KeyAgreeRecipientIdentifier处理constructed [0]
 * RecipientKeyIdentifier(可含date/other)；false时按KeyTransRecipientIdentifier
 * 处理primitive [0] SubjectKeyIdentifier。旧接口等价于key_agree=false。
 */
hpkcs7_status_t hpkcs7_recipient_identifier_parse_ex(const uint8_t *der,size_t der_length,const hpkcs7_limits_t *limits,bool key_agree,hpkcs7_recipient_identifier_t *identifier);
hpkcs7_status_t hpkcs7_recipient_identifier_encode_ex(const hpkcs7_recipient_identifier_t *identifier,bool key_agree,uint8_t *output,size_t output_capacity,size_t *output_length,const hpkcs7_limits_t *limits);

/** \brief Originator标识类型
 */
typedef enum
{
    HPKCS7_ORIGINATOR_IDENTIFIER_ISSUER_AND_SERIAL      = 0,    /**< IssuerAndSerialNumber */
    HPKCS7_ORIGINATOR_IDENTIFIER_SUBJECT_KEY_IDENTIFIER = 1,    /**< SubjectKeyIdentifier */
    HPKCS7_ORIGINATOR_IDENTIFIER_KEY                    = 2     /**< OriginatorPublicKey */
}   hpkcs7_originator_identifier_type_t;

/** \brief Originator标识
 *
 * OriginatorPublicKey模式下originator_key保存完整SubjectPublicKeyInfo DER TLV。
 */
typedef struct
{
    hpkcs7_originator_identifier_type_t type;   /**< 标识类型 */
    uint8_t *issuer;                            /**< 签发者Name完整DER TLV */
    size_t issuer_length;                       /**< 签发者Name DER长度 */
    uint8_t *serial_number;                     /**< 序列号完整DER INTEGER TLV */
    size_t serial_number_length;                /**< 序列号DER长度 */
    uint8_t *subject_key_identifier;            /**< SubjectKeyIdentifier内容 */
    size_t subject_key_identifier_length;       /**< SubjectKeyIdentifier长度 */
    uint8_t *originator_key;                    /**< SubjectPublicKeyInfo完整DER TLV */
    size_t originator_key_length;               /**< SubjectPublicKeyInfo DER长度 */
}   hpkcs7_originator_identifier_t;

void hpkcs7_originator_identifier_init(hpkcs7_originator_identifier_t *identifier);
void hpkcs7_originator_identifier_free(hpkcs7_originator_identifier_t *identifier);
hpkcs7_status_t hpkcs7_originator_identifier_parse(const uint8_t *der,size_t der_length,const hpkcs7_limits_t *limits,hpkcs7_originator_identifier_t *identifier);
hpkcs7_status_t hpkcs7_originator_identifier_encode(const hpkcs7_originator_identifier_t *identifier,uint8_t *output,size_t output_capacity,size_t *output_length,const hpkcs7_limits_t *limits);

/** \brief KEK标识
 *
 * date为GeneralizedTime完整DER TLV，other为OtherKeyAttribute完整DER TLV。
 */
typedef struct
{
    uint8_t *key_identifier;                    /**< 密钥标识内容 */
    size_t key_identifier_length;               /**< 密钥标识长度 */
    bool has_date;                              /**< 是否携带date */
    uint8_t *date;                              /**< GeneralizedTime完整DER TLV */
    size_t date_length;                         /**< date DER长度 */
    bool has_other;                             /**< 是否携带other */
    uint8_t *other;                             /**< OtherKeyAttribute完整DER TLV */
    size_t other_length;                        /**< other DER长度 */
}   hpkcs7_kek_identifier_t;

void hpkcs7_kek_identifier_init(hpkcs7_kek_identifier_t *identifier);
void hpkcs7_kek_identifier_free(hpkcs7_kek_identifier_t *identifier);

/** \brief KeyTransRecipientInfo
 */
typedef struct
{
    uint32_t version;                           /**< 版本(0或2) */
    hpkcs7_recipient_identifier_t rid;          /**< 接收者标识 */
    hpkcs7_algorithm_identifier_t key_encryption_algorithm; /**< 密钥加密算法 */
    uint8_t *encrypted_key;                     /**< 加密的内容密钥 */
    size_t encrypted_key_length;                /**< 加密密钥长度 */
}   hpkcs7_key_trans_recipient_info_t;

/** \brief 密钥协商接收者加密密钥
 */
typedef struct
{
    hpkcs7_recipient_identifier_t rid;          /**< 接收者标识 */
    uint8_t *encrypted_key;                     /**< 加密的内容密钥 */
    size_t encrypted_key_length;                /**< 加密密钥长度 */
}   hpkcs7_recipient_encrypted_key_t;

/** \brief KeyAgreeRecipientInfo
 */
typedef struct
{
    uint32_t version;                           /**< 版本(3) */
    hpkcs7_originator_identifier_t originator;  /**< Originator标识 */
    bool has_user_keying_material;              /**< 是否携带ukm */
    uint8_t *user_keying_material;              /**< 用户密钥材料 */
    size_t user_keying_material_length;         /**< 用户密钥材料长度 */
    hpkcs7_algorithm_identifier_t key_encryption_algorithm; /**< 密钥协商与包装算法 */
    hpkcs7_recipient_encrypted_key_t *recipient_encrypted_keys; /**< 接收者加密密钥数组 */
    size_t recipient_encrypted_key_count;       /**< 接收者加密密钥数量 */
}   hpkcs7_key_agree_recipient_info_t;

/** \brief KEKRecipientInfo
 */
typedef struct
{
    uint32_t version;                           /**< 版本(4) */
    hpkcs7_kek_identifier_t kekid;              /**< KEK标识 */
    hpkcs7_algorithm_identifier_t key_encryption_algorithm; /**< 密钥包装算法 */
    uint8_t *encrypted_key;                     /**< 包装后的内容密钥 */
    size_t encrypted_key_length;                /**< 包装后的密钥长度 */
}   hpkcs7_kek_recipient_info_t;

/** \brief PasswordRecipientInfo
 */
typedef struct
{
    uint32_t version;                           /**< 版本(0) */
    bool has_key_derivation_algorithm;          /**< 是否携带keyDerivationAlgorithm */
    hpkcs7_algorithm_identifier_t key_derivation_algorithm; /**< 密钥派生算法 */
    hpkcs7_algorithm_identifier_t key_encryption_algorithm; /**< 密钥加密算法 */
    uint8_t *encrypted_key;                     /**< 加密的内容密钥 */
    size_t encrypted_key_length;                /**< 加密密钥长度 */
}   hpkcs7_password_recipient_info_t;

/** \brief KEMRecipientInfo(RFC 9629)
 *
 * 位于OtherRecipientInfo(id-ori-kem)内；version固定为0，kek_length为KEK
 * 字节长度。ukm为可选的[0]显式UserKeyingMaterial。
 */
typedef struct
{
    uint32_t version;                           /**< 版本(0) */
    hpkcs7_recipient_identifier_t rid;          /**< 接收者标识 */
    hpkcs7_algorithm_identifier_t kem;          /**< KEM算法标识(如ML-KEM) */
    uint8_t *kem_ciphertext;                    /**< KEM封装密文 */
    size_t kem_ciphertext_length;               /**< KEM密文长度 */
    hpkcs7_algorithm_identifier_t kdf;          /**< 密钥派生算法标识 */
    uint32_t kek_length;                        /**< KEK字节长度(1..65535) */
    bool has_ukm;                               /**< 是否携带ukm */
    uint8_t *ukm;                               /**< 用户密钥材料 */
    size_t ukm_length;                          /**< 用户密钥材料长度 */
    hpkcs7_algorithm_identifier_t wrap;         /**< 内容密钥加密算法标识 */
    uint8_t *encrypted_key;                     /**< 加密后的内容密钥 */
    size_t encrypted_key_length;                /**< 加密内容密钥长度 */
}   hpkcs7_kem_recipient_info_t;

void hpkcs7_kem_recipient_info_init(hpkcs7_kem_recipient_info_t *info);
void hpkcs7_kem_recipient_info_free(hpkcs7_kem_recipient_info_t *info);
hpkcs7_status_t hpkcs7_kem_recipient_info_parse(const uint8_t *der,size_t der_length,const hpkcs7_limits_t *limits,hpkcs7_kem_recipient_info_t *info);
hpkcs7_status_t hpkcs7_kem_recipient_info_encode(const hpkcs7_kem_recipient_info_t *info,uint8_t *output,size_t output_capacity,size_t *output_length,const hpkcs7_limits_t *limits);

/** \brief RecipientInfo
 */
typedef struct
{
    hpkcs7_recipient_info_type_t type;          /**< 接收者信息类型 */
    union
    {
        hpkcs7_key_trans_recipient_info_t key_trans;
        hpkcs7_key_agree_recipient_info_t key_agree;
        hpkcs7_kek_recipient_info_t kek;
        hpkcs7_password_recipient_info_t password;
        hpkcs7_kem_recipient_info_t other;      /**< OtherRecipientInfo(id-ori-kem) */
    } content;
}   hpkcs7_recipient_info_t;

void hpkcs7_recipient_info_init(hpkcs7_recipient_info_t *info);
void hpkcs7_recipient_info_free(hpkcs7_recipient_info_t *info);
hpkcs7_status_t hpkcs7_recipient_info_parse(const uint8_t *der,size_t der_length,const hpkcs7_limits_t *limits,hpkcs7_recipient_info_t *info);
hpkcs7_status_t hpkcs7_recipient_info_encode(const hpkcs7_recipient_info_t *info,uint8_t *output,size_t output_capacity,size_t *output_length,const hpkcs7_limits_t *limits);

/** \brief RecipientInfo集合
 */
typedef struct
{
    hpkcs7_recipient_info_t *items;             /**< 接收者信息数组 */
    size_t count;                               /**< 数量 */
}   hpkcs7_recipient_info_set_t;

void hpkcs7_recipient_info_set_init(hpkcs7_recipient_info_set_t *set);
void hpkcs7_recipient_info_set_free(hpkcs7_recipient_info_set_t *set);
hpkcs7_status_t hpkcs7_recipient_info_set_parse(const uint8_t *der,size_t der_length,const hpkcs7_limits_t *limits,hpkcs7_recipient_info_set_t *set);
hpkcs7_status_t hpkcs7_recipient_info_set_encode(const hpkcs7_recipient_info_set_t *set,uint8_t *output,size_t output_capacity,size_t *output_length,const hpkcs7_limits_t *limits);

/** \brief OriginatorInfo
 */
typedef struct
{
    bool has_certificates;                      /**< 是否携带certificates */
    hpkcs7_certificate_set_t certificates;      /**< certificates */
    bool has_crls;                              /**< 是否携带crls */
    hpkcs7_revocation_set_t crls;               /**< crls */
}   hpkcs7_originator_info_t;

void hpkcs7_originator_info_init(hpkcs7_originator_info_t *info);
void hpkcs7_originator_info_free(hpkcs7_originator_info_t *info);

/** \brief 加密内容信息
 */
typedef struct
{
    hpkcs7_oid_t content_type;                  /**< 内容类型OID */
    hpkcs7_algorithm_identifier_t content_encryption_algorithm; /**< 内容加密算法 */
    bool has_encrypted_content;                 /**< 是否携带encryptedContent */
    uint8_t *encrypted_content;                 /**< 加密内容字节 */
    size_t encrypted_content_length;            /**< 加密内容长度 */
}   hpkcs7_encrypted_content_info_t;

void hpkcs7_encrypted_content_info_init(hpkcs7_encrypted_content_info_t *info);
void hpkcs7_encrypted_content_info_free(hpkcs7_encrypted_content_info_t *info);
hpkcs7_status_t hpkcs7_encrypted_content_info_parse(const uint8_t *der,size_t der_length,const hpkcs7_limits_t *limits,hpkcs7_encrypted_content_info_t *info);
hpkcs7_status_t hpkcs7_encrypted_content_info_encode(const hpkcs7_encrypted_content_info_t *info,uint8_t *output,size_t output_capacity,size_t *output_length,const hpkcs7_limits_t *limits);

/** \brief EnvelopedData
 */
typedef struct
{
    uint32_t version;                           /**< 版本 */
    bool has_originator_info;                   /**< 是否携带originatorInfo */
    hpkcs7_originator_info_t originator_info;   /**< originatorInfo */
    hpkcs7_recipient_info_set_t recipient_infos; /**< recipientInfos */
    hpkcs7_encrypted_content_info_t encrypted_content_info; /**< encryptedContentInfo */
    bool has_unprotected_attributes;            /**< 是否携带unprotectedAttrs */
    hpkcs7_attributes_t unprotected_attributes; /**< unprotectedAttrs */
}   hpkcs7_enveloped_data_t;

void hpkcs7_enveloped_data_init(hpkcs7_enveloped_data_t *data);
void hpkcs7_enveloped_data_free(hpkcs7_enveloped_data_t *data);
hpkcs7_status_t hpkcs7_enveloped_data_parse(const uint8_t *der,size_t der_length,const hpkcs7_limits_t *limits,hpkcs7_enveloped_data_t *data);
hpkcs7_status_t hpkcs7_enveloped_data_parse_pem(const uint8_t *pem,size_t pem_length,const char *expected_label,const hpkcs7_limits_t *limits,hpkcs7_enveloped_data_t *data);
hpkcs7_status_t hpkcs7_enveloped_data_encode(const hpkcs7_enveloped_data_t *data,uint8_t *output,size_t output_capacity,size_t *output_length,const hpkcs7_limits_t *limits);
hpkcs7_status_t hpkcs7_enveloped_data_encode_pem(const hpkcs7_enveloped_data_t *data,const char *label,uint8_t *pem,size_t pem_capacity,size_t *pem_length,const hpkcs7_limits_t *limits);

/** \brief AuthEnvelopedData
 */
typedef struct
{
    uint32_t version;                           /**< 版本(0) */
    bool has_originator_info;                   /**< 是否携带originatorInfo */
    hpkcs7_originator_info_t originator_info;   /**< originatorInfo */
    hpkcs7_recipient_info_set_t recipient_infos; /**< recipientInfos */
    hpkcs7_encrypted_content_info_t encrypted_content_info; /**< encryptedContentInfo */
    bool has_auth_attributes;                   /**< 是否携带authAttrs */
    hpkcs7_attributes_t auth_attributes;        /**< authAttrs */
    uint8_t *mac;                               /**< 认证标签 */
    size_t mac_length;                          /**< 认证标签长度 */
    bool has_unprotected_attributes;            /**< 是否携带unprotectedAttrs */
    hpkcs7_attributes_t unprotected_attributes; /**< unprotectedAttrs */
}   hpkcs7_auth_enveloped_data_t;

void hpkcs7_auth_enveloped_data_init(hpkcs7_auth_enveloped_data_t *data);
void hpkcs7_auth_enveloped_data_free(hpkcs7_auth_enveloped_data_t *data);
hpkcs7_status_t hpkcs7_auth_enveloped_data_parse(const uint8_t *der,size_t der_length,const hpkcs7_limits_t *limits,hpkcs7_auth_enveloped_data_t *data);
hpkcs7_status_t hpkcs7_auth_enveloped_data_parse_pem(const uint8_t *pem,size_t pem_length,const char *expected_label,const hpkcs7_limits_t *limits,hpkcs7_auth_enveloped_data_t *data);
hpkcs7_status_t hpkcs7_auth_enveloped_data_encode(const hpkcs7_auth_enveloped_data_t *data,uint8_t *output,size_t output_capacity,size_t *output_length,const hpkcs7_limits_t *limits);
hpkcs7_status_t hpkcs7_auth_enveloped_data_encode_pem(const hpkcs7_auth_enveloped_data_t *data,const char *label,uint8_t *pem,size_t pem_capacity,size_t *pem_length,const hpkcs7_limits_t *limits);

/** \brief EncryptedData
 */
typedef struct
{
    uint32_t version;                           /**< 版本(0或2) */
    hpkcs7_encrypted_content_info_t encrypted_content_info; /**< encryptedContentInfo */
    bool has_unprotected_attributes;            /**< 是否携带unprotectedAttrs */
    hpkcs7_attributes_t unprotected_attributes; /**< unprotectedAttrs */
}   hpkcs7_encrypted_data_t;

void hpkcs7_encrypted_data_init(hpkcs7_encrypted_data_t *data);
void hpkcs7_encrypted_data_free(hpkcs7_encrypted_data_t *data);
hpkcs7_status_t hpkcs7_encrypted_data_parse(const uint8_t *der,size_t der_length,const hpkcs7_limits_t *limits,hpkcs7_encrypted_data_t *data);
hpkcs7_status_t hpkcs7_encrypted_data_parse_pem(const uint8_t *pem,size_t pem_length,const char *expected_label,const hpkcs7_limits_t *limits,hpkcs7_encrypted_data_t *data);
hpkcs7_status_t hpkcs7_encrypted_data_encode(const hpkcs7_encrypted_data_t *data,uint8_t *output,size_t output_capacity,size_t *output_length,const hpkcs7_limits_t *limits);
hpkcs7_status_t hpkcs7_encrypted_data_encode_pem(const hpkcs7_encrypted_data_t *data,const char *label,uint8_t *pem,size_t pem_capacity,size_t *pem_length,const hpkcs7_limits_t *limits);

/** \brief 内容加密算法
 */
typedef enum
{
    HPKCS7_CONTENT_CIPHER_DEFAULT               = 0,    /**< 默认(AES128-CBC) */
    HPKCS7_CONTENT_CIPHER_AES128_CBC            = 1,    /**< AES-128-CBC */
    HPKCS7_CONTENT_CIPHER_AES192_CBC            = 2,    /**< AES-192-CBC */
    HPKCS7_CONTENT_CIPHER_AES256_CBC            = 3,    /**< AES-256-CBC */
    HPKCS7_CONTENT_CIPHER_AES128_GCM            = 4,    /**< AES-128-GCM */
    HPKCS7_CONTENT_CIPHER_AES192_GCM            = 5,    /**< AES-192-GCM */
    HPKCS7_CONTENT_CIPHER_AES256_GCM            = 6,    /**< AES-256-GCM */
    HPKCS7_CONTENT_CIPHER_AES128_CCM            = 7,    /**< AES-128-CCM */
    HPKCS7_CONTENT_CIPHER_AES192_CCM            = 8,    /**< AES-192-CCM */
    HPKCS7_CONTENT_CIPHER_AES256_CCM            = 9,    /**< AES-256-CCM */
    HPKCS7_CONTENT_CIPHER_CHACHA20_POLY1305     = 10    /**< ChaCha20-Poly1305 */
}   hpkcs7_content_cipher_t;

/** \brief 密钥封装算法
 */
typedef enum
{
    HPKCS7_KEY_ENCAPSULATION_RSA_PKCS1_V1_5     = 0,    /**< RSAES-PKCS1-v1_5 */
    HPKCS7_KEY_ENCAPSULATION_RSA_OAEP           = 1,    /**< RSAES-OAEP */
    HPKCS7_KEY_ENCAPSULATION_RSA_RSASVE         = 2     /**< RSA-KEM(RSASVE) */
}   hpkcs7_key_encapsulation_t;

/** \brief 密钥协商算法
 */
typedef enum
{
    HPKCS7_KEY_AGREEMENT_AUTO                   = 0,    /**< 按接收者公钥推导 */
    HPKCS7_KEY_AGREEMENT_ECDH                   = 1,    /**< 椭圆曲线ECDH */
    HPKCS7_KEY_AGREEMENT_X25519                 = 2,    /**< X25519 */
    HPKCS7_KEY_AGREEMENT_X448                   = 3,    /**< X448 */
    HPKCS7_KEY_AGREEMENT_SM2                    = 4,    /**< SM2 ECDH */
    HPKCS7_KEY_AGREEMENT_DH                     = 5,    /**< 静态DH(FFDHE) */
    HPKCS7_KEY_AGREEMENT_GOST                   = 6,    /**< GOST VKO */
    HPKCS7_KEY_AGREEMENT_KEM                    = 7,    /**< DH/EC KEM */
    HPKCS7_KEY_AGREEMENT_HPKE                   = 8     /**< HPKE base模式 */
}   hpkcs7_key_agreement_algorithm_t;

/** \brief 密钥包装算法
 */
typedef enum
{
    HPKCS7_KEY_WRAP_AUTO                        = 0,    /**< 按内容密钥长度选择 */
    HPKCS7_KEY_WRAP_AES128                      = 1,    /**< id-aes128-wrap */
    HPKCS7_KEY_WRAP_AES192                      = 2,    /**< id-aes192-wrap */
    HPKCS7_KEY_WRAP_AES256                      = 3,    /**< id-aes256-wrap */
    HPKCS7_KEY_WRAP_AES128_PAD                  = 4,    /**< id-aes128-wrap-pad */
    HPKCS7_KEY_WRAP_AES192_PAD                  = 5,    /**< id-aes192-wrap-pad */
    HPKCS7_KEY_WRAP_AES256_PAD                  = 6     /**< id-aes256-wrap-pad */
}   hpkcs7_key_wrap_algorithm_t;

/** \brief 接收者加密配置
 */
typedef struct
{
    hpkcs7_recipient_info_type_t type;          /**< 接收者类型 */
    const uint8_t *certificate;                 /**< 接收者证书DER */
    size_t certificate_length;                  /**< 证书DER长度 */
    const uint8_t *subject_public_key_info;     /**< 接收者公钥SPKI DER(无证书时使用) */
    size_t subject_public_key_info_length;      /**< SPKI长度 */
    const hpkcs7_recipient_identifier_t *recipient_identifier; /**< 显式接收者标识 */
    bool use_subject_key_identifier;            /**< 证书存在SKI时优先使用SKI标识 */
    hpkcs7_key_encapsulation_t key_encapsulation; /**< KeyTrans密钥封装算法 */
    hx509_digest_algorithm_t hash_algorithm;    /**< OAEP/KDF摘要，NONE时使用SHA-256 */
    hx509_digest_algorithm_t mgf_hash_algorithm; /**< OAEP MGF1摘要，NONE时跟随hash_algorithm */
    const uint8_t *label;                       /**< OAEP标签 */
    size_t label_length;                        /**< OAEP标签长度 */
    hpkcs7_key_agreement_algorithm_t agreement_algorithm; /**< 密钥协商算法 */
    bool use_hkdf;                              /**< 协商KDF使用HKDF而非X9.63 */
    const hx509_private_key_t *originator_private_key; /**< Originator私钥，可为NULL */
    const uint8_t *originator_private_key_material; /**< Originator原始私钥材料(X25519/X448/DH) */
    size_t originator_private_key_material_length; /**< Originator原始私钥长度 */
    bool use_originator_certificate;            /**< 使用originator_certificate构造标识 */
    const uint8_t *originator_certificate;      /**< Originator证书DER */
    size_t originator_certificate_length;       /**< Originator证书长度 */
    const uint8_t *user_keying_material;        /**< ukm/UKM */
    size_t user_keying_material_length;         /**< ukm长度 */
    hdh_group_t dh_group;                       /**< FFDHE组，0表示FFDHE2048 */
    hpkcs7_key_wrap_algorithm_t key_wrap_algorithm; /**< 密钥包装算法 */
    const uint8_t *kek;                         /**< KEKRecipientInfo密钥加密密钥 */
    size_t kek_length;                          /**< KEK长度 */
    const uint8_t *key_identifier;              /**< KEK标识 */
    size_t key_identifier_length;               /**< KEK标识长度 */
    const uint8_t *password;                    /**< PasswordRecipientInfo口令 */
    size_t password_length;                     /**< 口令长度 */
    uint32_t kdf_iterations;                    /**< PBKDF2迭代次数，0表示默认值 */
    const uint8_t *salt;                        /**< PBKDF2盐值 */
    size_t salt_length;                         /**< 盐值长度 */
    hpkcs7_content_cipher_t key_encryption_cipher; /**< PasswordRecipientInfo密钥加密算法(仅AES-CBC)，DEFAULT按内容密钥长度选择 */
}   hpkcs7_recipient_encrypt_params_t;

/** \brief EnvelopedData/AuthEnvelopedData加密配置
 */
typedef struct
{
    const uint8_t *content_type;                /**< 内容类型OID，NULL表示id-data */
    size_t content_type_length;                 /**< 内容类型OID长度 */
    hpkcs7_content_cipher_t cipher;             /**< 内容加密算法 */
    const uint8_t *iv;                          /**< IV或Nonce，NULL时随机生成 */
    size_t iv_length;                           /**< IV/Nonce长度 */
    uint8_t tag_length;                         /**< AEAD标签长度，0表示默认值 */
    const uint8_t *content;                     /**< 明文内容 */
    size_t content_length;                      /**< 明文长度 */
    const hpkcs7_recipient_encrypt_params_t *recipients; /**< 接收者配置数组 */
    size_t recipient_count;                     /**< 接收者数量 */
    const hpkcs7_originator_info_t *originator_info; /**< 可选originatorInfo */
    const hpkcs7_attributes_t *unprotected_attributes; /**< 可选unprotectedAttrs */
    const hpkcs7_attributes_t *auth_attributes; /**< 可选authAttrs，仅AEAD内容加密使用 */
    bool allow_weak_algorithms;                 /**< 是否允许弱算法 */
}   hpkcs7_enveloped_encrypt_params_t;

/** \brief 接收者解密配置
 */
typedef struct
{
    const hx509_private_key_t *private_key;     /**< 接收者私钥，可绑定HSM密钥 */
    const uint8_t *certificate;                 /**< 接收者证书DER，用于匹配rid与曲线 */
    size_t certificate_length;                  /**< 证书DER长度 */
    hpkcs7_key_agreement_algorithm_t agreement_algorithm; /**< 密钥协商算法提示 */
    const uint8_t *raw_private_key;             /**< X25519/X448/DH/ML-KEM原始私钥 */
    size_t raw_private_key_length;              /**< 原始私钥长度 */
    hdh_group_t dh_group;                       /**< FFDHE组，0表示FFDHE2048 */
    const uint8_t *password;                    /**< PasswordRecipientInfo口令 */
    size_t password_length;                     /**< 口令长度 */
    const uint8_t *kek;                         /**< KEKRecipientInfo密钥加密密钥 */
    size_t kek_length;                          /**< KEK长度 */
    const uint8_t *key_identifier;              /**< 期望的KEK标识 */
    size_t key_identifier_length;               /**< 期望的KEK标识长度 */
    const hpkcs7_slice_t *extra_certificates;   /**< 外部候选证书 */
    size_t extra_certificate_count;             /**< 外部候选证书数量 */
    size_t recipient_index;                     /**< 指定接收者索引 */
    bool use_recipient_index;                   /**< 是否限定使用recipient_index */
    bool allow_weak_algorithms;                 /**< 是否允许弱算法 */
}   hpkcs7_recipient_decrypt_options_t;

/** \brief EncryptedData加密配置
 */
typedef struct
{
    const uint8_t *content_type;                /**< 内容类型OID，NULL表示id-data */
    size_t content_type_length;                 /**< 内容类型OID长度 */
    hpkcs7_content_cipher_t cipher;             /**< 内容加密算法，仅AES-CBC */
    const uint8_t *key;                         /**< 内容加密密钥 */
    size_t key_length;                          /**< 密钥长度 */
    const uint8_t *iv;                          /**< IV，NULL时随机生成 */
    size_t iv_length;                           /**< IV长度 */
    const uint8_t *content;                     /**< 明文内容 */
    size_t content_length;                      /**< 明文长度 */
    const hpkcs7_attributes_t *unprotected_attributes; /**< 可选unprotectedAttrs */
}   hpkcs7_encrypted_data_encrypt_params_t;

/** \brief 生成EnvelopedData或AuthEnvelopedData
 *
 * CBC内容加密生成id-envelopedData；GCM/CCM/ChaCha20-Poly1305生成id-ct-authEnvelopedData。
 * 每个接收者分别加密同一内容密钥；output为NULL时仅计算所需长度。
 */
hpkcs7_status_t hpkcs7_enveloped_data_encrypt(const hpkcs7_enveloped_encrypt_params_t *params,uint8_t *output,size_t output_capacity,size_t *output_length,const hpkcs7_limits_t *limits);

/** \brief 解密EnvelopedData或AuthEnvelopedData
 *
 * 接受id-envelopedData与id-ct-authEnvelopedData ContentInfo。失败时不输出部分明文。
 * plaintext为NULL且capacity为0时仅计算明文长度。
 */
hpkcs7_status_t hpkcs7_enveloped_data_decrypt(const uint8_t *der,size_t der_length,const hpkcs7_recipient_decrypt_options_t *options,uint8_t *plaintext,size_t plaintext_capacity,size_t *plaintext_length,const hpkcs7_limits_t *limits);

/** \brief PEM解码后解密EnvelopedData或AuthEnvelopedData
 */
hpkcs7_status_t hpkcs7_enveloped_data_decrypt_pem(const uint8_t *pem,size_t pem_length,const char *expected_label,const hpkcs7_recipient_decrypt_options_t *options,uint8_t *plaintext,size_t plaintext_capacity,size_t *plaintext_length,const hpkcs7_limits_t *limits);

/** \brief 生成EncryptedData
 */
hpkcs7_status_t hpkcs7_encrypted_data_encrypt(const hpkcs7_encrypted_data_encrypt_params_t *params,uint8_t *output,size_t output_capacity,size_t *output_length,const hpkcs7_limits_t *limits);

/** \brief 解密EncryptedData
 */
hpkcs7_status_t hpkcs7_encrypted_data_decrypt(const uint8_t *der,size_t der_length,const uint8_t *key,size_t key_length,uint8_t *plaintext,size_t plaintext_capacity,size_t *plaintext_length,const hpkcs7_limits_t *limits);

/** \brief PEM解码后解密EncryptedData
 */
hpkcs7_status_t hpkcs7_encrypted_data_decrypt_pem(const uint8_t *pem,size_t pem_length,const char *expected_label,const uint8_t *key,size_t key_length,uint8_t *plaintext,size_t plaintext_capacity,size_t *plaintext_length,const hpkcs7_limits_t *limits);

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __HPKCS7_H__
