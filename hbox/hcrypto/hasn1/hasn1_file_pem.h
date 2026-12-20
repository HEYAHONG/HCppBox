/***************************************************************
 * Name:      hasn1_file_pem.h
 * Purpose:   声明hasn1_file_pem接口(PEM/Base64/二进制流式编解码)
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-03
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HASN1_FILE_PEM_H__
#define __HASN1_FILE_PEM_H__
#include "../../hdefaults.h"
#include "stdint.h"
#include "stdlib.h"
#include "stdbool.h"
#include "string.h"
#include "../hrsa.h"
#include "../hecdsa.h"
#include "../hsm2.h"
#include "../hsm4.h"

#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

/*
 * 常用PEM文件的流式编解码，复用hbase64实现。
 * 解码支持PEM装甲、无装甲Base64及二进制；编码支持PEM及无装甲Base64。
 * 输入可任意分片，输出通过回调完成。流式解码仍不解密数据，
 * 加密PEM可使用hasn1_file_pem_private_key_read_ex()读取解密后的DER。
 */

#ifndef HASN1_FILE_PEM_LABEL_MAX_LENGTH
#define HASN1_FILE_PEM_LABEL_MAX_LENGTH 64            /**< PEM标签最大长度(不含结束符) */
#endif // HASN1_FILE_PEM_LABEL_MAX_LENGTH

#ifndef HASN1_FILE_PEM_LINE_MAX_LENGTH
#define HASN1_FILE_PEM_LINE_MAX_LENGTH 255            /**< 输入行最大长度(不含换行符) */
#endif // HASN1_FILE_PEM_LINE_MAX_LENGTH

#ifndef HASN1_FILE_PEM_LINE_LENGTH
#define HASN1_FILE_PEM_LINE_LENGTH 64                 /**< 编码时Base64每行字符数，应为4的整数倍 */
#endif // HASN1_FILE_PEM_LINE_LENGTH

#ifndef HASN1_FILE_PEM_DECODE_BUFFER_SIZE
#define HASN1_FILE_PEM_DECODE_BUFFER_SIZE 64          /**< 解码输出缓冲区长度 */
#endif // HASN1_FILE_PEM_DECODE_BUFFER_SIZE

#define HASN1_FILE_PEM_ENCODE_BUFFER_SIZE ((HASN1_FILE_PEM_LINE_LENGTH/4)*3) /**< 编码输入缓冲区长度 */

/** \brief 解码模式
 */
typedef enum
{
    HASN1_FILE_PEM_MODE_AUTO                    = 0,    /**< 自动识别PEM装甲或二进制 */
    HASN1_FILE_PEM_MODE_BINARY                  = 1,    /**< 二进制，直接输出 */
    HASN1_FILE_PEM_MODE_BASE64                  = 2,    /**< 无装甲Base64文本 */
    HASN1_FILE_PEM_MODE_PEM                     = 3     /**< PEM装甲文本 */
}   hasn1_file_pem_mode_t;

/** \brief 事件类型
 *
 *  BEGIN 事件表示一个数据块开始(label为PEM标签)。
 *  DATA  事件表示数据(解码时为二进制数据，编码时为PEM文本)。
 *  END   事件表示一个数据块结束(label为PEM标签)。
 *  HEADER事件表示PEM头的一行(解码时为去掉换行的文本，不含冒号后的数据解释)。
 *
 *  编码时，BEGIN/END事件的data为对应PEM首尾行(无装甲Base64时为空)，
 *  调用者可以直接按事件顺序写入data即可得到完整PEM文本。
 *  解码时，BEGIN/END事件的data为NULL。
 */
typedef enum
{
    HASN1_FILE_PEM_EVENT_BEGIN                  = 0,    /**< 数据块开始 */
    HASN1_FILE_PEM_EVENT_DATA                   = 1,    /**< 数据 */
    HASN1_FILE_PEM_EVENT_END                    = 2,    /**< 数据块结束 */
    HASN1_FILE_PEM_EVENT_HEADER                 = 3     /**< PEM头(解码) */
}   hasn1_file_pem_event_t;

/** \brief 事件回调
 *
 * \param usr void*                         用户参数
 * \param event hasn1_file_pem_event_t      事件
 * \param label const char*                 PEM标签(二进制/无装甲Base64时为NULL)
 * \param data const uint8_t*               数据，可为NULL
 * \param length size_t                     数据长度
 * \return bool 是否继续处理，返回false将终止编解码
 */
typedef bool (*hasn1_file_pem_callback_t)(void *usr,hasn1_file_pem_event_t event,const char *label,const uint8_t *data,size_t length);

typedef struct hasn1_file_pem_decode_context hasn1_file_pem_decode_context_t;
struct hasn1_file_pem_decode_context
{
    hasn1_file_pem_mode_t requested_mode;                               /**< 初始化时指定的模式 */
    hasn1_file_pem_mode_t mode;                                         /**< 当前实际模式(自动识别后确定) */
    hasn1_file_pem_callback_t callback;                                 /**< 回调 */
    void *usr;                                                          /**< 用户参数 */

    uint8_t state;                                                      /**< 内部状态 */
    uint8_t auto_buffer[16];                                            /**< 自动识别时暂存的空白字符 */
    size_t auto_length;                                                 /**< 自动识别暂存长度 */

    char line[HASN1_FILE_PEM_LINE_MAX_LENGTH+1];                        /**< 当前行缓冲区 */
    size_t line_length;                                                 /**< 当前行长度 */

    char label[HASN1_FILE_PEM_LABEL_MAX_LENGTH+1];                      /**< 当前PEM标签 */
    size_t label_length;                                                /**< 当前PEM标签长度 */

    char group[4];                                                      /**< Base64四字符分组 */
    size_t group_length;                                                /**< Base64分组长度 */

    uint8_t output[HASN1_FILE_PEM_DECODE_BUFFER_SIZE];                  /**< 解码输出缓冲区 */
    size_t output_length;                                               /**< 解码输出缓冲区长度 */
    size_t block_data_length;                                           /**< 当前块已解码数据长度 */

    struct
    {
        uint8_t first_line:1;                                           /**< 是否为第一行 */
        uint8_t group_padded:1;                                         /**< 当前块是否已出现Base64填充 */
        uint8_t block_open:1;                                           /**< 是否处于数据块中 */
        uint8_t saw_block:1;                                            /**< 是否见到过PEM块 */
        uint8_t error:1;                                                /**< 是否出错 */
    } flags;                                                            /**< 标志 */
};

/** \brief 解码器初始化
 *
 * \param decoder hasn1_file_pem_decode_context_t* 解码器
 * \param mode hasn1_file_pem_mode_t               解码模式
 * \param callback hasn1_file_pem_callback_t       回调，可为NULL(此时仅解析不输出)
 * \param usr void*                                 用户参数
 *
 */
void hasn1_file_pem_decode_init(hasn1_file_pem_decode_context_t *decoder,hasn1_file_pem_mode_t mode,hasn1_file_pem_callback_t callback,void *usr);

/** \brief 输入解码数据(可任意分片)
 *
 * \param decoder hasn1_file_pem_decode_context_t* 解码器
 * \param data const uint8_t*                       输入数据
 * \param length size_t                             输入数据长度
 * \return bool 是否处理成功
 *
 */
bool hasn1_file_pem_decode_update(hasn1_file_pem_decode_context_t *decoder,const uint8_t *data,size_t length);

/** \brief 结束解码
 *
 * \param decoder hasn1_file_pem_decode_context_t* 解码器
 * \return bool 是否处理成功(输入不完整时返回false)
 *
 */
bool hasn1_file_pem_decode_finish(hasn1_file_pem_decode_context_t *decoder);

typedef struct hasn1_file_pem_encode_context hasn1_file_pem_encode_context_t;
struct hasn1_file_pem_encode_context
{
    hasn1_file_pem_callback_t callback;                                 /**< 回调 */
    void *usr;                                                          /**< 用户参数 */
    char label[HASN1_FILE_PEM_LABEL_MAX_LENGTH+1];                      /**< PEM标签，为空时仅输出Base64 */
    const char *header;                                                 /**< 可选PEM头，须在首次输出前保持有效 */

    uint8_t pending[HASN1_FILE_PEM_ENCODE_BUFFER_SIZE];                 /**< 待编码数据 */
    size_t pending_length;                                              /**< 待编码数据长度 */

    struct
    {
        uint8_t started:1;                                              /**< 是否已输出块开始 */
        uint8_t finished:1;                                             /**< 是否已结束 */
        uint8_t error:1;                                                /**< 是否出错 */
    } flags;                                                            /**< 标志 */
};

/** \brief 编码器初始化
 *
 * \param encoder hasn1_file_pem_encode_context_t* 编码器
 * \param label const char*                         PEM标签，为NULL或者空字符串时仅输出无装甲Base64
 * \param header const char*                        可选的PEM头，不需要时传NULL，须在首次输出前保持有效
 * \param callback hasn1_file_pem_callback_t        回调
 * \param usr void*                                 用户参数
 *
 */
void hasn1_file_pem_encode_init(hasn1_file_pem_encode_context_t *encoder,const char *label,const char *header,hasn1_file_pem_callback_t callback,void *usr);

/** \brief 输入编码数据(可任意分片)
 *
 * \param encoder hasn1_file_pem_encode_context_t* 编码器
 * \param data const uint8_t*                       输入数据
 * \param length size_t                             输入数据长度
 * \return bool 是否处理成功
 *
 */
bool hasn1_file_pem_encode_update(hasn1_file_pem_encode_context_t *encoder,const uint8_t *data,size_t length);

/** \brief 结束编码
 *
 * \param encoder hasn1_file_pem_encode_context_t* 编码器
 * \return bool 是否处理成功
 *
 */
bool hasn1_file_pem_encode_finish(hasn1_file_pem_encode_context_t *encoder);

/** \brief ASN.1数据片，指向完整DER元素(TLV)
 */
typedef struct
{
    const uint8_t *data;                            /**< 数据地址 */
    size_t length;                                  /**< 数据长度 */
} hasn1_file_pem_slice_t;

/** \brief PEM对象类型
 */
typedef enum
{
    HASN1_FILE_PEM_OBJECT_TYPE_UNKNOWN              = 0,
    HASN1_FILE_PEM_OBJECT_TYPE_RSA_PUBLIC_KEY       = 1,    /**< RSA PUBLIC KEY */
    HASN1_FILE_PEM_OBJECT_TYPE_RSA_PRIVATE_KEY      = 2,    /**< RSA PRIVATE KEY */
    HASN1_FILE_PEM_OBJECT_TYPE_PUBLIC_KEY           = 3,    /**< PUBLIC KEY(SubjectPublicKeyInfo) */
    HASN1_FILE_PEM_OBJECT_TYPE_PRIVATE_KEY          = 4,    /**< PRIVATE KEY(PKCS#8) */
    HASN1_FILE_PEM_OBJECT_TYPE_CERTIFICATE          = 5,    /**< CERTIFICATE */
    HASN1_FILE_PEM_OBJECT_TYPE_CERTIFICATE_REQUEST  = 6,    /**< CERTIFICATE REQUEST */
    HASN1_FILE_PEM_OBJECT_TYPE_DSA_PRIVATE_KEY      = 7,    /**< DSA PRIVATE KEY */
    HASN1_FILE_PEM_OBJECT_TYPE_EC_PRIVATE_KEY       = 8     /**< EC PRIVATE KEY */
}   hasn1_file_pem_object_type_t;

typedef enum
{
    HASN1_FILE_PEM_PKEY_ALGORITHM_UNKNOWN           = 0,
    HASN1_FILE_PEM_PKEY_ALGORITHM_RSA               = 1,
    HASN1_FILE_PEM_PKEY_ALGORITHM_DSA               = 2,
    HASN1_FILE_PEM_PKEY_ALGORITHM_EC                = 3,
    HASN1_FILE_PEM_PKEY_ALGORITHM_DH                = 4,
    HASN1_FILE_PEM_PKEY_ALGORITHM_ED25519           = 5,
    HASN1_FILE_PEM_PKEY_ALGORITHM_ED448             = 6,
    HASN1_FILE_PEM_PKEY_ALGORITHM_X25519            = 7,
    HASN1_FILE_PEM_PKEY_ALGORITHM_X448              = 8,
    HASN1_FILE_PEM_PKEY_ALGORITHM_SM2               = 9,
    HASN1_FILE_PEM_PKEY_ALGORITHM_ML_DSA_44         = 10,
    HASN1_FILE_PEM_PKEY_ALGORITHM_ML_DSA_65         = 11,
    HASN1_FILE_PEM_PKEY_ALGORITHM_ML_DSA_87         = 12,
    HASN1_FILE_PEM_PKEY_ALGORITHM_SLH_DSA_SHA2_128S = 13,
    HASN1_FILE_PEM_PKEY_ALGORITHM_SLH_DSA_SHA2_128F = 14,
    HASN1_FILE_PEM_PKEY_ALGORITHM_SLH_DSA_SHA2_192S = 15,
    HASN1_FILE_PEM_PKEY_ALGORITHM_SLH_DSA_SHA2_192F = 16,
    HASN1_FILE_PEM_PKEY_ALGORITHM_SLH_DSA_SHA2_256S = 17,
    HASN1_FILE_PEM_PKEY_ALGORITHM_SLH_DSA_SHA2_256F = 18,
    HASN1_FILE_PEM_PKEY_ALGORITHM_SLH_DSA_SHAKE_128S = 19,
    HASN1_FILE_PEM_PKEY_ALGORITHM_SLH_DSA_SHAKE_128F = 20,
    HASN1_FILE_PEM_PKEY_ALGORITHM_SLH_DSA_SHAKE_192S = 21,
    HASN1_FILE_PEM_PKEY_ALGORITHM_SLH_DSA_SHAKE_192F = 22,
    HASN1_FILE_PEM_PKEY_ALGORITHM_SLH_DSA_SHAKE_256S = 23,
    HASN1_FILE_PEM_PKEY_ALGORITHM_SLH_DSA_SHAKE_256F = 24,
    HASN1_FILE_PEM_PKEY_ALGORITHM_GOST_R3410_2012_256 = 25,
    HASN1_FILE_PEM_PKEY_ALGORITHM_GOST_R3410_2012_512 = 26
}   hasn1_file_pem_pkey_algorithm_t;

typedef struct
{
    hasn1_file_pem_pkey_algorithm_t algorithm_type;
    hasn1_file_pem_slice_t algorithm;               /**< AlgorithmIdentifier */
    hasn1_file_pem_slice_t public_key;              /**< SubjectPublicKeyInfo中的BIT STRING */
    hasn1_file_pem_slice_t private_key;             /**< PKCS#8中的OCTET STRING */
}   hasn1_file_pem_pkey_t;

typedef struct
{
    hasn1_file_pem_slice_t algorithm;               /**< AlgorithmIdentifier，PKCS#1格式时为空 */
    hasn1_file_pem_slice_t public_key;              /**< SubjectPublicKeyInfo中的BIT STRING，PKCS#1格式时为空 */
    hasn1_file_pem_slice_t modulus;
    hasn1_file_pem_slice_t public_exponent;
}   hasn1_file_pem_rsa_public_key_t;

typedef struct
{
    hasn1_file_pem_slice_t algorithm;               /**< AlgorithmIdentifier，PKCS#1格式时为空 */
    hasn1_file_pem_slice_t private_key;             /**< PKCS#8中的OCTET STRING，PKCS#1格式时为空 */
    hasn1_file_pem_slice_t version;
    hasn1_file_pem_slice_t modulus;
    hasn1_file_pem_slice_t public_exponent;
    hasn1_file_pem_slice_t private_exponent;
    hasn1_file_pem_slice_t prime1;
    hasn1_file_pem_slice_t prime2;
    hasn1_file_pem_slice_t exponent1;
    hasn1_file_pem_slice_t exponent2;
    hasn1_file_pem_slice_t coefficient;
    hasn1_file_pem_slice_t other_prime_infos;
}   hasn1_file_pem_rsa_private_key_t;

typedef struct
{
    hasn1_file_pem_slice_t version;
    hasn1_file_pem_slice_t p;
    hasn1_file_pem_slice_t q;
    hasn1_file_pem_slice_t g;
    hasn1_file_pem_slice_t public_key;
    hasn1_file_pem_slice_t private_key;
}   hasn1_file_pem_dsa_private_key_t;

typedef struct
{
    hasn1_file_pem_slice_t version;
    hasn1_file_pem_slice_t private_key;
    hasn1_file_pem_slice_t parameters;
    hasn1_file_pem_slice_t public_key;
}   hasn1_file_pem_ec_private_key_t;

typedef struct
{
    hasn1_file_pem_slice_t tbs_certificate;
    hasn1_file_pem_slice_t version;
    hasn1_file_pem_slice_t serial_number;
    hasn1_file_pem_slice_t tbs_signature_algorithm;
    hasn1_file_pem_slice_t issuer;
    hasn1_file_pem_slice_t not_before;
    hasn1_file_pem_slice_t not_after;
    hasn1_file_pem_slice_t subject;
    hasn1_file_pem_slice_t subject_public_key_info;
    hasn1_file_pem_slice_t issuer_unique_id;
    hasn1_file_pem_slice_t subject_unique_id;
    hasn1_file_pem_slice_t extensions;
    hasn1_file_pem_slice_t signature_algorithm;
    hasn1_file_pem_slice_t signature;
}   hasn1_file_pem_certificate_t;

typedef struct
{
    hasn1_file_pem_slice_t certification_request_info;
    hasn1_file_pem_slice_t version;
    hasn1_file_pem_slice_t subject;
    hasn1_file_pem_slice_t subject_public_key_info;
    hasn1_file_pem_slice_t attributes;
    hasn1_file_pem_slice_t signature_algorithm;
    hasn1_file_pem_slice_t signature;
}   hasn1_file_pem_certificate_request_t;

typedef struct hasn1_file_pem_object hasn1_file_pem_object_t;
struct hasn1_file_pem_object
{
    hasn1_file_pem_object_type_t type;
    char label[HASN1_FILE_PEM_LABEL_MAX_LENGTH+1];
    hasn1_file_pem_slice_t der;
    struct
    {
        hasn1_file_pem_pkey_t pkey;
        hasn1_file_pem_rsa_public_key_t rsa_public_key;
        hasn1_file_pem_rsa_private_key_t rsa_private_key;
        hasn1_file_pem_dsa_private_key_t dsa_private_key;
        hasn1_file_pem_ec_private_key_t ec_private_key;
        hasn1_file_pem_certificate_t certificate;
        hasn1_file_pem_certificate_request_t certificate_request;
    } data;
};

/** \brief 解析字段类型
 */
typedef enum
{
    HASN1_FILE_PEM_FIELD_VERSION                    = 0,
    HASN1_FILE_PEM_FIELD_ALGORITHM                  = 1,
    HASN1_FILE_PEM_FIELD_PUBLIC_KEY                 = 2,
    HASN1_FILE_PEM_FIELD_MODULUS                    = 3,
    HASN1_FILE_PEM_FIELD_PUBLIC_EXPONENT            = 4,
    HASN1_FILE_PEM_FIELD_PRIVATE_KEY                = 5,
    HASN1_FILE_PEM_FIELD_PRIVATE_EXPONENT           = 6,
    HASN1_FILE_PEM_FIELD_PRIME1                     = 7,
    HASN1_FILE_PEM_FIELD_PRIME2                     = 8,
    HASN1_FILE_PEM_FIELD_EXPONENT1                  = 9,
    HASN1_FILE_PEM_FIELD_EXPONENT2                  = 10,
    HASN1_FILE_PEM_FIELD_COEFFICIENT                = 11,
    HASN1_FILE_PEM_FIELD_OTHER_PRIME_INFOS          = 12,
    HASN1_FILE_PEM_FIELD_TBS_CERTIFICATE            = 13,
    HASN1_FILE_PEM_FIELD_SERIAL_NUMBER              = 14,
    HASN1_FILE_PEM_FIELD_TBS_SIGNATURE_ALGORITHM    = 15,
    HASN1_FILE_PEM_FIELD_ISSUER                     = 16,
    HASN1_FILE_PEM_FIELD_NOT_BEFORE                 = 17,
    HASN1_FILE_PEM_FIELD_NOT_AFTER                  = 18,
    HASN1_FILE_PEM_FIELD_SUBJECT                    = 19,
    HASN1_FILE_PEM_FIELD_SUBJECT_PUBLIC_KEY_INFO    = 20,
    HASN1_FILE_PEM_FIELD_ISSUER_UNIQUE_ID           = 21,
    HASN1_FILE_PEM_FIELD_SUBJECT_UNIQUE_ID          = 22,
    HASN1_FILE_PEM_FIELD_EXTENSIONS                 = 23,
    HASN1_FILE_PEM_FIELD_SIGNATURE_ALGORITHM        = 24,
    HASN1_FILE_PEM_FIELD_SIGNATURE                  = 25,
    HASN1_FILE_PEM_FIELD_CERTIFICATION_REQUEST_INFO = 26,
    HASN1_FILE_PEM_FIELD_ATTRIBUTES                 = 27,
    HASN1_FILE_PEM_FIELD_PARAMETERS                 = 28,
    HASN1_FILE_PEM_FIELD_P                          = 29,
    HASN1_FILE_PEM_FIELD_Q                          = 30,
    HASN1_FILE_PEM_FIELD_G                          = 31
}   hasn1_file_pem_field_t;

/** \brief 字段回调
 *
 * \param usr void*                                 用户参数
 * \param type hasn1_file_pem_object_type_t         对象类型
 * \param label const char*                         PEM标签
 * \param field hasn1_file_pem_field_t              字段类型
 * \param value const hasn1_file_pem_slice_t*       字段数据(完整DER元素)
 * \return bool 是否继续处理
 */
typedef bool (*hasn1_file_pem_field_callback_t)(void *usr,hasn1_file_pem_object_type_t type,const char *label,hasn1_file_pem_field_t field,const hasn1_file_pem_slice_t *value);

/** \brief 获取PEM对象类型
 *
 * \param label const char*     PEM标签
 * \param label_length size_t   标签长度
 * \return hasn1_file_pem_object_type_t 对象类型
 */
hasn1_file_pem_object_type_t hasn1_file_pem_object_type_get(const char *label,size_t label_length);

/** \brief 获取DER元素的值
 *
 * \param slice const hasn1_file_pem_slice_t*   完整DER元素
 * \param value hasn1_file_pem_slice_t*         值
 * \return bool 是否成功
 */
bool hasn1_file_pem_slice_value(const hasn1_file_pem_slice_t *slice,hasn1_file_pem_slice_t *value);

/** \brief 解析PEM对象
 *
 * \param der const uint8_t*                         DER数据
 * \param der_length size_t                          DER数据长度
 * \param label const char*                          PEM标签
 * \param object hasn1_file_pem_object_t*            对象，可为NULL
 * \param callback hasn1_file_pem_field_callback_t   字段回调，可为NULL
 * \param usr void*                                  用户参数
 * \return bool 是否解析成功
 */
bool hasn1_file_pem_parse_object(const uint8_t *der,size_t der_length,const char *label,hasn1_file_pem_object_t *object,hasn1_file_pem_field_callback_t callback,void *usr);

/** \brief 读取PEM私钥并解密
 *
 * 读取首个私钥块并输出解密后的DER。支持传统加密PEM(Proc-Type/DEK-Info，
 * AES-128/192/256-CBC、DES-EDE3-CBC)与PKCS#8 EncryptedPrivateKeyInfo。
 * 传统加密保留原PEM标签，PKCS#8加密输出"PRIVATE KEY"。
 * password为NULL时不做解密，输出原始块数据。
 *
 * \param pem const uint8_t*        PEM/Base64/二进制输入
 * \param pem_length size_t         输入长度
 * \param password const uint8_t*   口令，可为NULL
 * \param password_length size_t    口令长度
 * \param der uint8_t*              输出DER缓冲区
 * \param der_capacity size_t       输出缓冲区长度
 * \param der_length size_t*        输出DER长度
 * \param label char*               输出PEM标签缓冲区
 * \param label_capacity size_t     标签缓冲区长度
 * \return bool 是否成功
 */
bool hasn1_file_pem_private_key_read_ex(const uint8_t *pem,size_t pem_length,const uint8_t *password,size_t password_length,uint8_t *der,size_t der_capacity,size_t *der_length,char *label,size_t label_capacity);

bool hasn1_file_pem_hrsa1024_public_key_read(const uint8_t *pem,size_t pem_length,hrsa1024_public_key_t *key);
bool hasn1_file_pem_hrsa1024_public_key_write(hasn1_file_pem_callback_t callback,void *usr,const hrsa1024_public_key_t *key);
bool hasn1_file_pem_hrsa1024_private_key_read(const uint8_t *pem,size_t pem_length,hrsa1024_private_key_t *key);
bool hasn1_file_pem_hrsa1024_private_key_write(hasn1_file_pem_callback_t callback,void *usr,const hrsa1024_private_key_t *key,const hrsa1024_public_key_t *public_key);

bool hasn1_file_pem_hrsa2048_public_key_read(const uint8_t *pem,size_t pem_length,hrsa2048_public_key_t *key);
bool hasn1_file_pem_hrsa2048_public_key_write(hasn1_file_pem_callback_t callback,void *usr,const hrsa2048_public_key_t *key);
bool hasn1_file_pem_hrsa2048_private_key_read(const uint8_t *pem,size_t pem_length,hrsa2048_private_key_t *key);
bool hasn1_file_pem_hrsa2048_private_key_write(hasn1_file_pem_callback_t callback,void *usr,const hrsa2048_private_key_t *key,const hrsa2048_public_key_t *public_key);

bool hasn1_file_pem_hrsa3072_public_key_read(const uint8_t *pem,size_t pem_length,hrsa3072_public_key_t *key);
bool hasn1_file_pem_hrsa3072_public_key_write(hasn1_file_pem_callback_t callback,void *usr,const hrsa3072_public_key_t *key);
bool hasn1_file_pem_hrsa3072_private_key_read(const uint8_t *pem,size_t pem_length,hrsa3072_private_key_t *key);
bool hasn1_file_pem_hrsa3072_private_key_write(hasn1_file_pem_callback_t callback,void *usr,const hrsa3072_private_key_t *key,const hrsa3072_public_key_t *public_key);

bool hasn1_file_pem_hrsa4096_public_key_read(const uint8_t *pem,size_t pem_length,hrsa4096_public_key_t *key);
bool hasn1_file_pem_hrsa4096_public_key_write(hasn1_file_pem_callback_t callback,void *usr,const hrsa4096_public_key_t *key);
bool hasn1_file_pem_hrsa4096_private_key_read(const uint8_t *pem,size_t pem_length,hrsa4096_private_key_t *key);
bool hasn1_file_pem_hrsa4096_private_key_write(hasn1_file_pem_callback_t callback,void *usr,const hrsa4096_private_key_t *key,const hrsa4096_public_key_t *public_key);

bool hasn1_file_pem_hecdsa256_public_key_read(const uint8_t *pem,size_t pem_length,hecdsa256_public_key_t key);
bool hasn1_file_pem_hecdsa256_public_key_write(hasn1_file_pem_callback_t callback,void *usr,const hecdsa256_public_key_t key);
bool hasn1_file_pem_hecdsa256_private_key_read(const uint8_t *pem,size_t pem_length,hecdsa256_private_key_t key);
bool hasn1_file_pem_hecdsa256_private_key_write(hasn1_file_pem_callback_t callback,void *usr,const hecdsa256_private_key_t key);

bool hasn1_file_pem_hecdsa224_public_key_read(const uint8_t *pem,size_t pem_length,hecdsa224_public_key_t key);
bool hasn1_file_pem_hecdsa224_public_key_write(hasn1_file_pem_callback_t callback,void *usr,const hecdsa224_public_key_t key);
bool hasn1_file_pem_hecdsa224_private_key_read(const uint8_t *pem,size_t pem_length,hecdsa224_private_key_t key);
bool hasn1_file_pem_hecdsa224_private_key_write(hasn1_file_pem_callback_t callback,void *usr,const hecdsa224_private_key_t key);

bool hasn1_file_pem_hecdsa384_public_key_read(const uint8_t *pem,size_t pem_length,hecdsa384_public_key_t key);
bool hasn1_file_pem_hecdsa384_public_key_write(hasn1_file_pem_callback_t callback,void *usr,const hecdsa384_public_key_t key);
bool hasn1_file_pem_hecdsa384_private_key_read(const uint8_t *pem,size_t pem_length,hecdsa384_private_key_t key);
bool hasn1_file_pem_hecdsa384_private_key_write(hasn1_file_pem_callback_t callback,void *usr,const hecdsa384_private_key_t key);

bool hasn1_file_pem_hecdsa521_public_key_read(const uint8_t *pem,size_t pem_length,hecdsa521_public_key_t key);
bool hasn1_file_pem_hecdsa521_public_key_write(hasn1_file_pem_callback_t callback,void *usr,const hecdsa521_public_key_t key);
bool hasn1_file_pem_hecdsa521_private_key_read(const uint8_t *pem,size_t pem_length,hecdsa521_private_key_t key);
bool hasn1_file_pem_hecdsa521_private_key_write(hasn1_file_pem_callback_t callback,void *usr,const hecdsa521_private_key_t key);

bool hasn1_file_pem_hsm2_public_key_read(const uint8_t *pem,size_t pem_length,hsm2_public_key_t key);
bool hasn1_file_pem_hsm2_public_key_write(hasn1_file_pem_callback_t callback,void *usr,const hsm2_public_key_t key);
bool hasn1_file_pem_hsm2_private_key_read(const uint8_t *pem,size_t pem_length,hsm2_private_key_t key);
bool hasn1_file_pem_hsm2_private_key_write(hasn1_file_pem_callback_t callback,void *usr,const hsm2_private_key_t key);

bool hasn1_file_pem_hsm4_key_read(const uint8_t *pem,size_t pem_length,hsm4_key_t *encrypt_key,hsm4_key_t *decrypt_key);
bool hasn1_file_pem_hsm4_key_write(hasn1_file_pem_callback_t callback,void *usr,const hsm4_key_t *key);

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __HASN1_FILE_PEM_H__
