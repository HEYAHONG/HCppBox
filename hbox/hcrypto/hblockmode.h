/* 内部分组密码工作模式实现(CTR/CFB128/OFB)。 */
#ifndef __HBLOCKMODE_H__
#define __HBLOCKMODE_H__
#include "stdint.h"
#include "stddef.h"
#include "stdbool.h"
#ifdef __cplusplus
extern "C" {
#endif

#define HBLOCKMODE_MAX_BLOCK_SIZE 16

/** 分组加密函数指针
 *
 * \param ctx const void* 算法上下文
 * \param in const uint8_t* 输入分组
 * \param out uint8_t* 输出分组，允许与in相同
 * \return bool 是否成功
 */
typedef bool (*hblockmode_encrypt_block_t)(const void *ctx,const uint8_t *in,uint8_t *out);

/** \brief CTR模式
 *
 * 计数器按大端递增(跨块进位)，长度可以是任意字节数。
 *
 * \param ctx const void* 算法上下文
 * \param encrypt_block hblockmode_encrypt_block_t 分组加密函数
 * \param block_size size_t 分组大小
 * \param counter uint8_t* 计数器，必须可读写
 * \param in const uint8_t* 输入数据
 * \param out uint8_t* 输出数据
 * \param length size_t 数据长度
 * \return bool 是否成功
 */
bool hblockmode_ctr(const void *ctx,hblockmode_encrypt_block_t encrypt_block,size_t block_size,uint8_t *counter,const uint8_t *in,uint8_t *out,size_t length);

/** \brief CFB128模式
 *
 * 支持任意字节长度，ivec与num共同保存流式状态。
 *
 * \param ctx const void* 算法上下文
 * \param encrypt_block hblockmode_encrypt_block_t 分组加密函数
 * \param block_size size_t 分组大小
 * \param ivec uint8_t* 反馈向量，必须可读写
 * \param num size_t* 当前块内偏移(0到block_size-1)，首次调用前须为0
 * \param in const uint8_t* 输入数据
 * \param out uint8_t* 输出数据
 * \param length size_t 数据长度
 * \param enc bool 是否为加密
 * \return bool 是否成功
 */
bool hblockmode_cfb128(const void *ctx,hblockmode_encrypt_block_t encrypt_block,size_t block_size,uint8_t *ivec,size_t *num,const uint8_t *in,uint8_t *out,size_t length,bool enc);

/** \brief OFB模式
 *
 * 支持任意字节长度，ivec与num共同保存流式状态。
 *
 * \param ctx const void* 算法上下文
 * \param encrypt_block hblockmode_encrypt_block_t 分组加密函数
 * \param block_size size_t 分组大小
 * \param ivec uint8_t* 密钥流向量，必须可读写
 * \param num size_t* 当前块内偏移(0到block_size-1)，首次调用前须为0
 * \param in const uint8_t* 输入数据
 * \param out uint8_t* 输出数据
 * \param length size_t 数据长度
 * \return bool 是否成功
 */
bool hblockmode_ofb(const void *ctx,hblockmode_encrypt_block_t encrypt_block,size_t block_size,uint8_t *ivec,size_t *num,const uint8_t *in,uint8_t *out,size_t length);

#ifdef __cplusplus
}
#endif
#endif
