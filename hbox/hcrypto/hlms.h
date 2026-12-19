/***************************************************************
 * Name:      hlms.h
 * Purpose:   声明LMS/HSS(RFC 8554)接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 *
 * LMS/HSS实现遵循RFC 8554,参数集与编码格式与OpenSSL一致。
 * LMS是有状态签名算法,同一叶节点(私钥状态)只能签名一次。
 **************************************************************/
#ifndef __HLMS_H__
#define __HLMS_H__

#include "stdint.h"
#include "stddef.h"
#include "stdbool.h"

#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

/*
 * LMS类型(IANA/SP800-208)
 */
#define HLMS_LMS_TYPE_SHA256_M32_H5    0x00000005u
#define HLMS_LMS_TYPE_SHA256_M32_H10   0x00000006u
#define HLMS_LMS_TYPE_SHA256_M32_H15   0x00000007u
#define HLMS_LMS_TYPE_SHA256_M32_H20   0x00000008u
#define HLMS_LMS_TYPE_SHA256_M32_H25   0x00000009u
#define HLMS_LMS_TYPE_SHA256_M24_H5    0x0000000Au
#define HLMS_LMS_TYPE_SHA256_M24_H10   0x0000000Bu
#define HLMS_LMS_TYPE_SHA256_M24_H15   0x0000000Cu
#define HLMS_LMS_TYPE_SHA256_M24_H20   0x0000000Du
#define HLMS_LMS_TYPE_SHA256_M24_H25   0x0000000Eu
#define HLMS_LMS_TYPE_SHAKE_M32_H5     0x0000000Fu
#define HLMS_LMS_TYPE_SHAKE_M32_H10    0x00000010u
#define HLMS_LMS_TYPE_SHAKE_M32_H15    0x00000011u
#define HLMS_LMS_TYPE_SHAKE_M32_H20    0x00000012u
#define HLMS_LMS_TYPE_SHAKE_M32_H25    0x00000013u
#define HLMS_LMS_TYPE_SHAKE_M24_H5     0x00000014u
#define HLMS_LMS_TYPE_SHAKE_M24_H10    0x00000015u
#define HLMS_LMS_TYPE_SHAKE_M24_H15    0x00000016u
#define HLMS_LMS_TYPE_SHAKE_M24_H20    0x00000017u
#define HLMS_LMS_TYPE_SHAKE_M24_H25    0x00000018u

/*
 * LM-OTS类型(IANA/SP800-208)
 */
#define HLMS_LMOTS_TYPE_SHA256_N32_W1  0x00000001u
#define HLMS_LMOTS_TYPE_SHA256_N32_W2  0x00000002u
#define HLMS_LMOTS_TYPE_SHA256_N32_W4  0x00000003u
#define HLMS_LMOTS_TYPE_SHA256_N32_W8  0x00000004u
#define HLMS_LMOTS_TYPE_SHA256_N24_W1  0x00000005u
#define HLMS_LMOTS_TYPE_SHA256_N24_W2  0x00000006u
#define HLMS_LMOTS_TYPE_SHA256_N24_W4  0x00000007u
#define HLMS_LMOTS_TYPE_SHA256_N24_W8  0x00000008u
#define HLMS_LMOTS_TYPE_SHAKE_N32_W1   0x00000009u
#define HLMS_LMOTS_TYPE_SHAKE_N32_W2   0x0000000Au
#define HLMS_LMOTS_TYPE_SHAKE_N32_W4   0x0000000Bu
#define HLMS_LMOTS_TYPE_SHAKE_N32_W8   0x0000000Cu
#define HLMS_LMOTS_TYPE_SHAKE_N24_W1   0x0000000Du
#define HLMS_LMOTS_TYPE_SHAKE_N24_W2   0x0000000Eu
#define HLMS_LMOTS_TYPE_SHAKE_N24_W4   0x0000000Fu
#define HLMS_LMOTS_TYPE_SHAKE_N24_W8   0x00000010u

#define HLMS_MAX_LEVELS                8
#define HLMS_MAX_HASH_BYTES            32

/** \brief LMS参数(树参数与LM-OTS参数组合)
 */
typedef struct hlms_params
{
    uint32_t lms_type;              /**< LMS类型 */
    uint32_t ots_type;              /**< LM-OTS类型 */
} hlms_params_t;

/** \brief HSS参数(各级LMS参数)
 */
typedef struct hhss_params
{
    size_t levels;                  /**< 层数,1~HLMS_MAX_LEVELS */
    hlms_params_t level[HLMS_MAX_LEVELS]; /**< 各级参数,0为根 */
} hhss_params_t;

/** \brief 初始化LMS参数
 *
 * \param params hlms_params_t* 参数
 * \param lms_type uint32_t LMS类型
 * \param ots_type uint32_t LM-OTS类型
 * \return bool 参数是否有效
 */
bool hlms_params_init(hlms_params_t *params,uint32_t lms_type,uint32_t ots_type);

/** \brief 初始化HSS参数
 *
 * \param params hhss_params_t* 参数
 * \param levels size_t 层数(1~HLMS_MAX_LEVELS)
 * \param level_params const hlms_params_t* 各级参数数组
 * \return bool 参数是否有效
 */
bool hhss_params_init(hhss_params_t *params,size_t levels,const hlms_params_t *level_params);

/** \brief LMS公钥长度
 *
 * \param params const hlms_params_t* 参数
 * \return size_t 公钥长度,无效参数返回0
 */
size_t hlms_public_key_size(const hlms_params_t *params);

/** \brief LMS私钥长度
 *
 * 私钥编码为SEED(n字节)||I(16字节)||q(4字节),q为大端叶序号。
 *
 * \param params const hlms_params_t* 参数
 * \return size_t 私钥长度,无效参数返回0
 */
size_t hlms_private_key_size(const hlms_params_t *params);

/** \brief LMS签名长度
 *
 * \param params const hlms_params_t* 参数
 * \return size_t 签名长度,无效参数返回0
 */
size_t hlms_signature_size(const hlms_params_t *params);

/** \brief LMS生成密钥对
 *
 * \param params const hlms_params_t* 参数
 * \param public_key uint8_t* 公钥(hlms_public_key_size)
 * \param public_key_length size_t 公钥缓冲区长度
 * \param private_key uint8_t* 私钥(hlms_private_key_size),叶序号初始化为0
 * \param private_key_length size_t 私钥缓冲区长度
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hlms_keypair(const hlms_params_t *params,uint8_t *public_key,size_t public_key_length,uint8_t *private_key,size_t private_key_length);

/** \brief LMS确定性生成密钥对
 *
 * \param params const hlms_params_t* 参数
 * \param public_key uint8_t* 公钥
 * \param public_key_length size_t 公钥缓冲区长度
 * \param private_key uint8_t* 私钥
 * \param private_key_length size_t 私钥缓冲区长度
 * \param seed const uint8_t* 私钥种子(n字节,对应RFC 8554附录A的SEED)
 * \param identifier const uint8_t* 16字节标识I
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hlms_keypair_derand(const hlms_params_t *params,uint8_t *public_key,size_t public_key_length,uint8_t *private_key,size_t private_key_length,const uint8_t *seed,const uint8_t *identifier);

/** \brief LMS签名(随机化C)
 *
 * 成功后在私钥中递增叶序号。
 *
 * \param params const hlms_params_t* 参数
 * \param signature uint8_t* 签名(hlms_signature_size)
 * \param signature_length size_t 签名缓冲区长度
 * \param message const uint8_t* 消息(NULL且长度为0时视为空消息)
 * \param message_length size_t 消息长度
 * \param private_key uint8_t* 私钥(签名后更新叶序号)
 * \param private_key_length size_t 私钥缓冲区长度
 * \return bool 是否成功,失败时清零非NULL输出(叶序号耗尽时失败)
 */
bool hlms_sign(const hlms_params_t *params,uint8_t *signature,size_t signature_length,const uint8_t *message,size_t message_length,uint8_t *private_key,size_t private_key_length);

/** \brief LMS确定性签名(指定随机化C)
 *
 * \param params const hlms_params_t* 参数
 * \param signature uint8_t* 签名
 * \param signature_length size_t 签名缓冲区长度
 * \param message const uint8_t* 消息
 * \param message_length size_t 消息长度
 * \param private_key uint8_t* 私钥(签名后更新叶序号)
 * \param private_key_length size_t 私钥缓冲区长度
 * \param randomizer const uint8_t* 随机化C(n字节)
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hlms_sign_derand(const hlms_params_t *params,uint8_t *signature,size_t signature_length,const uint8_t *message,size_t message_length,uint8_t *private_key,size_t private_key_length,const uint8_t *randomizer);

/** \brief LMS验签
 *
 * 公钥与签名的类型/长度均从公钥中解析并校验。
 *
 * \param signature const uint8_t* 签名
 * \param signature_length size_t 签名长度
 * \param message const uint8_t* 消息
 * \param message_length size_t 消息长度
 * \param public_key const uint8_t* 公钥
 * \param public_key_length size_t 公钥长度
 * \return bool 是否通过
 */
bool hlms_verify(const uint8_t *signature,size_t signature_length,const uint8_t *message,size_t message_length,const uint8_t *public_key,size_t public_key_length);

/** \brief HSS公钥长度(u32层数||根LMS公钥)
 *
 * \param params const hhss_params_t* 参数
 * \return size_t 公钥长度,无效参数返回0
 */
size_t hhss_public_key_size(const hhss_params_t *params);

/** \brief HSS私钥长度(实现内部编码)
 *
 * \param params const hhss_params_t* 参数
 * \return size_t 私钥长度,无效参数返回0
 */
size_t hhss_private_key_size(const hhss_params_t *params);

/** \brief HSS签名长度
 *
 * \param params const hhss_params_t* 参数
 * \return size_t 签名长度,无效参数返回0
 */
size_t hhss_signature_size(const hhss_params_t *params);

/** \brief HSS生成密钥对
 *
 * \param params const hhss_params_t* 参数
 * \param public_key uint8_t* 公钥(hhss_public_key_size)
 * \param public_key_length size_t 公钥缓冲区长度
 * \param private_key uint8_t* 私钥(hhss_private_key_size)
 * \param private_key_length size_t 私钥缓冲区长度
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hhss_keypair(const hhss_params_t *params,uint8_t *public_key,size_t public_key_length,uint8_t *private_key,size_t private_key_length);

/** \brief HSS签名
 *
 * 成功后在私钥中更新底层叶序号。底层树耗尽时返回失败(不自动重建)。
 *
 * \param signature uint8_t* 签名(hhss_signature_size)
 * \param signature_length size_t 签名缓冲区长度
 * \param message const uint8_t* 消息
 * \param message_length size_t 消息长度
 * \param private_key uint8_t* 私钥(签名后更新叶序号)
 * \param private_key_length size_t 私钥缓冲区长度
 * \return bool 是否成功,失败时清零非NULL输出
 */
bool hhss_sign(uint8_t *signature,size_t signature_length,const uint8_t *message,size_t message_length,uint8_t *private_key,size_t private_key_length);

/** \brief HSS验签
 *
 * \param signature const uint8_t* 签名
 * \param signature_length size_t 签名长度
 * \param message const uint8_t* 消息
 * \param message_length size_t 消息长度
 * \param public_key const uint8_t* 公钥
 * \param public_key_length size_t 公钥长度
 * \return bool 是否通过
 */
bool hhss_verify(const uint8_t *signature,size_t signature_length,const uint8_t *message,size_t message_length,const uint8_t *public_key,size_t public_key_length);

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __HLMS_H__
