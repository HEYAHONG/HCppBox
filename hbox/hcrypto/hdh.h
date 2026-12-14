/***************************************************************
 * Name:      hdh.h
 * Purpose:   声明DH密钥管理/交换接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HDH_H__
#define __HDH_H__
#include "stdint.h"
#include "stddef.h"
#include "stdbool.h"

#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#define HDH_MAX_KEY_BYTES       (1024)

typedef enum
{
    HDH_GROUP_FFDHE2048     = 1,    /**< RFC 7919 ffdhe2048 */
    HDH_GROUP_FFDHE3072     = 2,    /**< RFC 7919 ffdhe3072 */
    HDH_GROUP_FFDHE4096     = 3,    /**< RFC 7919 ffdhe4096 */
    HDH_GROUP_FFDHE6144     = 4,    /**< RFC 7919 ffdhe6144 */
    HDH_GROUP_FFDHE8192     = 5     /**< RFC 7919 ffdhe8192 */
}   hdh_group_t;

typedef struct
{
    uint8_t p[HDH_MAX_KEY_BYTES];       /**< 素数p,大端模式 */
    size_t  p_length;
    uint8_t g[HDH_MAX_KEY_BYTES];       /**< 生成元g,大端模式 */
    size_t  g_length;
    uint8_t q[HDH_MAX_KEY_BYTES];       /**< 子群阶q,大端模式(可选,由参数生成填充) */
    size_t  q_length;
}   hdh_params_t;

typedef struct
{
    uint8_t x[HDH_MAX_KEY_BYTES];       /**< 私钥x,大端模式 */
    size_t  x_length;
    uint8_t y[HDH_MAX_KEY_BYTES];       /**< 公钥y=g^x mod p,大端模式 */
    size_t  y_length;
}   hdh_key_t;

/** \brief 获取RFC 7919 FFDHE组参数
 *
 * \param group hdh_group_t 组
 * \param params hdh_params_t* 参数输出
 * \return bool 是否成功
 *
 */
bool hdh_get_group_params(hdh_group_t group,hdh_params_t *params);

/** \brief 获取参数位数
 *
 * \param params const hdh_params_t* 参数
 * \return size_t 素数p的位数(0表示参数无效)
 *
 */
size_t hdh_params_bits(const hdh_params_t *params);

/** \brief 检查参数是否有效
 *
 * 检查p素数性、1<g<p以及g在p的二次剩余子群中。
 * 若提供q(q_length>0),则要求q至少160位且小于p,并检查q为素数、
 * q|p-1且g^q mod p=1(即g的阶为q)。
 * RFC 7919 FFDHE组直接按已知素数返回有效。
 *
 * \param params const hdh_params_t* 参数
 * \return bool 是否有效
 *
 */
bool hdh_params_is_ok(const hdh_params_t *params);

/** \brief 检查参数是否有效(可选择跳过素数判定)
 *
 * check_primality为true时与hdh_params_is_ok一致。
 * check_primality为false时只检查结构、子群关系与q位长关系,不执行素数判定,
 * 适用于素数性已由其它途径确认的参数(如预置组参数)。
 *
 * \param params const hdh_params_t* 参数
 * \param check_primality bool 是否执行素数判定
 * \return bool 是否有效
 *
 */
bool hdh_params_is_ok_ex(const hdh_params_t *params,bool check_primality);

/** \brief 生成DH参数(p,g)
 *
 * 生成FIPS 186风格参数:p=k*q+1(q为素数),g为q阶子群生成元。
 * 支持1024/2048/3072/4096/6144/8192位素数p。生成时同时填充params->q与q_length。
 *
 * \param params hdh_params_t* 参数输出
 * \param bits uint16_t 素数p位数
 * \return bool 是否成功
 *
 */
bool hdh_params_generate(hdh_params_t *params,uint16_t bits);

/** \brief 生成DH密钥对
 *
 * 私钥随机生成,公钥为g^x mod p。
 *
 * \param params const hdh_params_t* 参数
 * \param key hdh_key_t* 密钥输出
 * \return bool 是否成功
 *
 */
bool hdh_keygen(const hdh_params_t *params,hdh_key_t *key);

/** \brief 由私钥计算公钥
 *
 * \param params const hdh_params_t* 参数
 * \param private_key const uint8_t* 私钥x,大端模式
 * \param private_key_length size_t 私钥长度
 * \param public_key uint8_t* 公钥输出,长度为素数p的字节数
 * \param public_key_length size_t* 输入为公钥缓冲区容量,输出为公钥长度
 * \return bool 是否成功
 *
 */
bool hdh_compute_public_key(const hdh_params_t *params,const uint8_t *private_key,size_t private_key_length,uint8_t *public_key,size_t *public_key_length);

/** \brief 计算DH共享密钥
 *
 * 校验对端公钥满足1 < y < p-1。
 * 子群检查策略:已知RFC 7919 FFDHE组始终检查;自定义参数在提供q
 * (q_length>0)时检查q阶子群。自定义参数未提供q时无法推断子群阶,
 * 不执行子群检查,此时调用方必须自行确认参数可信。
 *
 * \param params const hdh_params_t* 参数
 * \param key const hdh_key_t* 本地密钥(需要x)
 * \param peer_public_key const uint8_t* 对端公钥,大端模式
 * \param peer_public_key_length size_t 对端公钥长度
 * \param secret uint8_t* 共享密钥输出,长度为素数p的字节数(左侧补0)
 * \param secret_length size_t* 输入为共享密钥缓冲区容量,输出为共享密钥长度
 * \return bool 是否成功
 *
 */
bool hdh_shared_secret(const hdh_params_t *params,const hdh_key_t *key,const uint8_t *peer_public_key,size_t peer_public_key_length,uint8_t *secret,size_t *secret_length);

/** \brief 计算DH共享密钥(可选子群检查)
 *
 * check_subgroup为true时要求对端公钥满足子群检查:params提供q(q_length>0)时
 * 校验q非零、q < p-1且q | (p-1),然后检查y^q mod p = 1;上述q校验任一失败即
 * 返回失败,不会静默跳过子群检查。params未提供q时按安全素数群回退检查
 * y^((p-1)/2) mod p = 1,该回退假设p为奇素数(p-1为偶数),若p为偶数则直接失败。
 *
 * \param check_subgroup bool 是否检查子群
 * \return bool 是否成功
 *
 */
bool hdh_shared_secret_ex(const hdh_params_t *params,const hdh_key_t *key,const uint8_t *peer_public_key,size_t peer_public_key_length,uint8_t *secret,size_t *secret_length,bool check_subgroup);

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __HDH_H__
