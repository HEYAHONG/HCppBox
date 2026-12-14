/***************************************************************
 * Name:      hrsa_dynamic.h
 * Purpose:   声明hrsa动态大数接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-14
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HRSA_DYNAMIC_H__
#define __HRSA_DYNAMIC_H__
#include "stdint.h"
#include "stdbool.h"
#include "stddef.h"
#include "stdlib.h"
#include "../hbignum.h"
#include "hrsa_keygen.h"

#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

/** \brief 获取指定位数RSA模数对应的密钥字节数
 *
 * 返回(bits+7)/8。bits为0或bits+7发生溢出时返回0。
 *
 * \param bits size_t RSA模数位数
 * \return size_t 密钥字节数,失败返回0
 */
size_t hrsa_key_bytes(size_t bits);

typedef struct hrsa_public_key hrsa_public_key_t;
typedef struct hrsa_private_key hrsa_private_key_t;
typedef struct hrsa_private_key_crt hrsa_private_key_crt_t;
typedef struct hrsa_context hrsa_context_t;
typedef struct hrsa_keygen_context hrsa_keygen_context_t;

/** \brief 获取动态RSA公钥所需缓冲区大小
 *
 * 对象包含对齐头部及n、e两个动态大数块,每个字段按huintdynamic_init的bits规则分配容量。
 * bits非法或大小计算溢出时返回0。本组件不进行堆分配,缓冲区由调用方提供。
 *
 * \param bits size_t RSA模数位数
 * \return size_t 所需字节数,失败返回0
 */
size_t hrsa_public_key_size(size_t bits);

/** \brief 在用户缓冲区中初始化动态RSA公钥
 *
 * 校验buffer非NULL、按要求对齐、buffer_size不小于hrsa_public_key_size(bits)且bits合法。
 * 成功时初始化头部及n、e动态大数块并清零,失败返回NULL且不越界写。
 *
 * \param buffer void* 用户缓冲区
 * \param buffer_size size_t 缓冲区字节数
 * \param bits size_t RSA模数位数
 * \return hrsa_public_key_t* 成功返回公钥指针,失败返回NULL
 */
hrsa_public_key_t *hrsa_public_key_init(void *buffer,size_t buffer_size,size_t bits);

/** \brief 获取动态RSA私钥所需缓冲区大小
 *
 * 对象包含对齐头部及n、d两个动态大数块。
 *
 * \param bits size_t RSA模数位数
 * \return size_t 所需字节数,失败返回0
 */
size_t hrsa_private_key_size(size_t bits);

/** \brief 在用户缓冲区中初始化动态RSA私钥
 *
 * 校验规则与hrsa_public_key_init一致,成功时初始化n、d动态大数块。
 *
 * \param buffer void* 用户缓冲区
 * \param buffer_size size_t 缓冲区字节数
 * \param bits size_t RSA模数位数
 * \return hrsa_private_key_t* 成功返回私钥指针,失败返回NULL
 */
hrsa_private_key_t *hrsa_private_key_init(void *buffer,size_t buffer_size,size_t bits);

/** \brief 获取动态RSA CRT私钥所需缓冲区大小
 *
 * 对象包含对齐头部及n、e、d、p、q、dp、dq、qinv字段块与2个保留内部块。
 *
 * \param bits size_t RSA模数位数
 * \return size_t 所需字节数,失败返回0
 */
size_t hrsa_private_key_crt_size(size_t bits);

/** \brief 在用户缓冲区中初始化动态RSA CRT私钥
 *
 * 校验规则与hrsa_public_key_init一致,成功时初始化n、e、d、p、q、dp、dq、qinv及保留内部块。
 *
 * \param buffer void* 用户缓冲区
 * \param buffer_size size_t 缓冲区字节数
 * \param bits size_t RSA模数位数
 * \return hrsa_private_key_crt_t* 成功返回CRT私钥指针,失败返回NULL
 */
hrsa_private_key_crt_t *hrsa_private_key_crt_init(void *buffer,size_t buffer_size,size_t bits);

/** \brief 获取动态RSA运算上下文所需缓冲区大小
 *
 * 上下文包含对齐头部及8个连续动态大数块(等价huintdynamic_state),用于encipher/decipher临时空间。
 * bits非法或大小计算溢出时返回0。
 *
 * \param bits size_t RSA模数位数
 * \return size_t 所需字节数,失败返回0
 */
size_t hrsa_context_size(size_t bits);

/** \brief 在用户缓冲区中初始化动态RSA运算上下文
 *
 * 校验buffer非NULL、按要求对齐、buffer_size不小于hrsa_context_size(bits)且bits合法。
 * 成功时初始化8个动态大数块,失败返回NULL且不越界写。
 *
 * \param buffer void* 用户缓冲区
 * \param buffer_size size_t 缓冲区字节数
 * \param bits size_t RSA模数位数
 * \return hrsa_context_t* 成功返回上下文指针,失败返回NULL
 */
hrsa_context_t *hrsa_context_init(void *buffer,size_t buffer_size,size_t bits);

/** \brief 获取动态RSA密钥生成上下文所需缓冲区大小
 *
 * 支持位数:bits>=256且为32的整数倍；其余位数或大小计算溢出时返回0。
 * 上下文包含对齐头部及24个连续动态大数块(p、q、n、e、d、dp、dq、qinv
 * 与16个临时块),按bits用huintdynamic_init初始化,无堆分配。
 *
 * \param bits size_t RSA模数位数
 * \return size_t 所需字节数,失败返回0
 */
size_t hrsa_keygen_context_size(size_t bits);

/** \brief 在用户缓冲区中初始化动态RSA密钥生成上下文
 *
 * 校验buffer非NULL、按要求对齐、buffer_size不小于hrsa_keygen_context_size(bits)
 * 且bits合法。成功时初始化内部动态大数块并清零,失败返回NULL且不越界写。
 *
 * \param buffer void* 用户缓冲区
 * \param buffer_size size_t 缓冲区字节数
 * \param bits size_t RSA模数位数(>=256且为32的整数倍)
 * \return hrsa_keygen_context_t* 成功返回上下文指针,失败返回NULL
 */
hrsa_keygen_context_t *hrsa_keygen_context_init(void *buffer,size_t buffer_size,size_t bits);

/** \brief 生成动态RSA密钥(默认公钥指数65537)
 *
 * 与固定hrsa1024_*_keygen语义对应:生成的素数p、q位长为bits/2且最高两位为1,
 * 因而n=p*q恰好为bits位并可被hrsa_key_bytes(bits)容纳；d满足
 * e*d≡1 mod (p-1)(q-1),dp=d mod (p-1),dq=d mod (q-1),qinv=q^{-1} mod p。
 * public_key/private_key/private_key_crt可为NULL但不能全为NULL；所有非NULL输出
 * 必须是由对应init函数按相同bits初始化且结构有效的对象,否则返回false且不写出。
 * ctx无效、随机数或生成失败时有界返回false并清零敏感上下文。调用后上下文被
 * 清零,再次生成须重新初始化。
 *
 * \param ctx hrsa_keygen_context_t* 密钥生成上下文
 * \param public_key hrsa_public_key_t* 公钥输出(可为NULL)
 * \param private_key hrsa_private_key_t* 私钥输出(可为NULL)
 * \param private_key_crt hrsa_private_key_crt_t* CRT私钥输出(可为NULL)
 * \return bool 是否成功
 */
bool hrsa_keygen(hrsa_keygen_context_t *ctx,hrsa_public_key_t *public_key,hrsa_private_key_t *private_key,hrsa_private_key_crt_t *private_key_crt);

/** \brief 生成动态RSA密钥(指定公钥指数)
 *
 * 要求exponent为不小于3的奇数且与(p-1)(q-1)互素,其余语义与hrsa_keygen一致。
 *
 * \param ctx hrsa_keygen_context_t* 密钥生成上下文
 * \param public_key hrsa_public_key_t* 公钥输出(可为NULL)
 * \param private_key hrsa_private_key_t* 私钥输出(可为NULL)
 * \param private_key_crt hrsa_private_key_crt_t* CRT私钥输出(可为NULL)
 * \param exponent uint32_t 公钥指数(如3或65537)
 * \return bool 是否成功
 */
bool hrsa_keygen_with_exponent(hrsa_keygen_context_t *ctx,hrsa_public_key_t *public_key,hrsa_private_key_t *private_key,hrsa_private_key_crt_t *private_key_crt,uint32_t exponent);

/*
 * 密钥字段load/store长度语义(所有hrsa公钥/私钥/CRT字段load与store接口一致):
 * - 字段有效宽度为key_bytes=hrsa_key_bytes(bits)。bytes_len为0、bytes为NULL、
 *   key无效或bytes_len超过key_bytes且超出的前缀字节不全是0时,load不做任何修改；
 *   bytes_len超过key_bytes但超出部分全为0(如ASN.1正整数符号前缀)时按低key_bytes字节加载。
 * - store要求bytes非NULL、bytes_len在1..key_bytes之间,否则不做任何写入；
 *   不会写出动态大数块超出key_bytes的额外容量字。
 * - ASN.1加载先校验所有整数字段宽度,任一路由字段超宽(非前导0)时返回false且不修改密钥。
 */

/** \brief 加载公钥n(大端)
 *
 * key无效或参数为空时不做任何修改。
 */
void hrsa_public_key_load_n(hrsa_public_key_t *key,const uint8_t *bytes,size_t bytes_len);
/** \brief 保存公钥n(大端) */
void hrsa_public_key_store_n(uint8_t *bytes,size_t bytes_len,const hrsa_public_key_t *key);
/** \brief 加载公钥e(大端) */
void hrsa_public_key_load_e(hrsa_public_key_t *key,const uint8_t *bytes,size_t bytes_len);
/** \brief 保存公钥e(大端) */
void hrsa_public_key_store_e(uint8_t *bytes,size_t bytes_len,const hrsa_public_key_t *key);

/** \brief 检查动态RSA公钥是否有效(n、e均非0且key结构有效) */
bool hrsa_public_key_is_ok(const hrsa_public_key_t *key);

/** \brief 从ASN.1 RSAPublicKey(大端)加载动态RSA公钥 */
bool hrsa_public_key_load_from_asn1_public_key(hrsa_public_key_t *key,const uint8_t *asn1_bytes,size_t bytes_len);
/** \brief 从ASN.1 RSAPrivateKey(大端)加载动态RSA公钥n、e */
bool hrsa_public_key_load_from_asn1_private_key(hrsa_public_key_t *key,const uint8_t *asn1_bytes,size_t bytes_len);

/** \brief 加载私钥n(大端) */
void hrsa_private_key_load_n(hrsa_private_key_t *key,const uint8_t *bytes,size_t bytes_len);
/** \brief 保存私钥n(大端) */
void hrsa_private_key_store_n(uint8_t *bytes,size_t bytes_len,const hrsa_private_key_t *key);
/** \brief 加载私钥d(大端) */
void hrsa_private_key_load_d(hrsa_private_key_t *key,const uint8_t *bytes,size_t bytes_len);
/** \brief 保存私钥d(大端) */
void hrsa_private_key_store_d(uint8_t *bytes,size_t bytes_len,const hrsa_private_key_t *key);

/** \brief 检查动态RSA私钥是否有效(n、d均非0且key结构有效) */
bool hrsa_private_key_is_ok(const hrsa_private_key_t *key);

/** \brief 从ASN.1 RSAPrivateKey(大端)加载动态RSA私钥n、d */
bool hrsa_private_key_load_from_asn1_private_key(hrsa_private_key_t *key,const uint8_t *asn1_bytes,size_t bytes_len);

/** \brief 加载CRT私钥n(大端),key无效或参数为空时不做任何修改 */
void hrsa_private_key_crt_load_n(hrsa_private_key_crt_t *key,const uint8_t *bytes,size_t bytes_len);
/** \brief 保存CRT私钥n(大端) */
void hrsa_private_key_crt_store_n(uint8_t *bytes,size_t bytes_len,const hrsa_private_key_crt_t *key);
/** \brief 加载CRT私钥e(大端) */
void hrsa_private_key_crt_load_e(hrsa_private_key_crt_t *key,const uint8_t *bytes,size_t bytes_len);
/** \brief 保存CRT私钥e(大端) */
void hrsa_private_key_crt_store_e(uint8_t *bytes,size_t bytes_len,const hrsa_private_key_crt_t *key);
/** \brief 加载CRT私钥d(大端) */
void hrsa_private_key_crt_load_d(hrsa_private_key_crt_t *key,const uint8_t *bytes,size_t bytes_len);
/** \brief 保存CRT私钥d(大端) */
void hrsa_private_key_crt_store_d(uint8_t *bytes,size_t bytes_len,const hrsa_private_key_crt_t *key);
/** \brief 加载CRT私钥p(大端) */
void hrsa_private_key_crt_load_p(hrsa_private_key_crt_t *key,const uint8_t *bytes,size_t bytes_len);
/** \brief 保存CRT私钥p(大端) */
void hrsa_private_key_crt_store_p(uint8_t *bytes,size_t bytes_len,const hrsa_private_key_crt_t *key);
/** \brief 加载CRT私钥q(大端) */
void hrsa_private_key_crt_load_q(hrsa_private_key_crt_t *key,const uint8_t *bytes,size_t bytes_len);
/** \brief 保存CRT私钥q(大端) */
void hrsa_private_key_crt_store_q(uint8_t *bytes,size_t bytes_len,const hrsa_private_key_crt_t *key);
/** \brief 加载CRT私钥dp(大端) */
void hrsa_private_key_crt_load_dp(hrsa_private_key_crt_t *key,const uint8_t *bytes,size_t bytes_len);
/** \brief 保存CRT私钥dp(大端) */
void hrsa_private_key_crt_store_dp(uint8_t *bytes,size_t bytes_len,const hrsa_private_key_crt_t *key);
/** \brief 加载CRT私钥dq(大端) */
void hrsa_private_key_crt_load_dq(hrsa_private_key_crt_t *key,const uint8_t *bytes,size_t bytes_len);
/** \brief 保存CRT私钥dq(大端) */
void hrsa_private_key_crt_store_dq(uint8_t *bytes,size_t bytes_len,const hrsa_private_key_crt_t *key);
/** \brief 加载CRT私钥qinv(大端) */
void hrsa_private_key_crt_load_qinv(hrsa_private_key_crt_t *key,const uint8_t *bytes,size_t bytes_len);
/** \brief 保存CRT私钥qinv(大端) */
void hrsa_private_key_crt_store_qinv(uint8_t *bytes,size_t bytes_len,const hrsa_private_key_crt_t *key);

/** \brief 检查动态RSA CRT私钥是否有效
 *
 * 要求密钥位宽不小于256位,n、e、d、p、q、dp、dq、qinv均非0,p、q实际位长不超过
 * ceil(bits/2)且p*q==n。校验仅读取密钥内容,不修改const对象,不使用堆分配或可变长度数组。
 */
bool hrsa_private_key_crt_is_ok(const hrsa_private_key_crt_t *key);

/** \brief 动态RSA私钥运算(签名方向)
 *
 * 使用上下文中的动态大数完成cipher_message = data_block^d mod n,
 * 输入、输出长度均为hrsa_key_bytes(key位数)。要求上下文与密钥位数一致。
 * 参数为空、结构无效、位数不匹配或密钥无效时返回false且不修改输出。
 *
 * \param ctx hrsa_context_t* 运算上下文
 * \param cipher_message uint8_t* 密文输出(大端)
 * \param data_block const uint8_t* 明文数据块(大端)
 * \param key const hrsa_private_key_t* 私钥
 * \return bool 是否成功
 */
bool hrsa_encipher(hrsa_context_t *ctx,uint8_t *cipher_message,const uint8_t *data_block,const hrsa_private_key_t *key);

/** \brief 动态RSA公钥运算(解密方向)
 *
 * 使用上下文中的动态大数完成data_block = cipher_message^e mod n,
 * 输入、输出长度均为hrsa_key_bytes(key位数)。要求上下文与密钥位数一致。
 * cipher_message必须小于n,否则返回false且不修改输出。
 *
 * \param ctx hrsa_context_t* 运算上下文
 * \param data_block uint8_t* 明文数据块输出(大端)
 * \param cipher_message const uint8_t* 密文(大端)
 * \param key const hrsa_public_key_t* 公钥
 * \return bool 是否成功
 */
bool hrsa_decipher(hrsa_context_t *ctx,uint8_t *data_block,const uint8_t *cipher_message,const hrsa_public_key_t *key);

/** \brief 动态RSA CRT私钥运算
 *
 * 通过hrsa_crt_encipher_huintdynamic直接使用密钥对象中的动态大数完成CRT私钥运算,
 * 不构造字节临时缓冲区,输入、输出长度均为hrsa_key_bytes(key位数)。
 * ctx须为位数足够(hrsa_crt_context_bits(ctx)>=密钥位数)的R-1动态CRT上下文。
 * 参数为空、密钥无效(含位宽过小、p/q超过半长)或上下文无效/位数不足时返回false且不修改输出。
 *
 * \param ctx hrsa_crt_context_t* R-1动态CRT上下文
 * \param cipher_message uint8_t* 密文输出(大端)
 * \param data_block const uint8_t* 明文数据块(大端)
 * \param key const hrsa_private_key_crt_t* CRT私钥
 * \return bool 是否成功
 */
bool hrsa_encipher_crt(hrsa_crt_context_t *ctx,uint8_t *cipher_message,const uint8_t *data_block,const hrsa_private_key_crt_t *key);

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __HRSA_DYNAMIC_H__
