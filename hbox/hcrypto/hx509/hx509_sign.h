/***************************************************************
 * Name:      hx509_sign.h
 * Purpose:   声明hx509接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-03
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HX509_SIGN_H__
#define __HX509_SIGN_H__
#include "hx509_types.h"
#include "../hrsa/hpss.h"
#include "../hdsa/hdsa.h"
#include "../hgost.h"

#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

/** \brief 签名私钥
 */
typedef struct
{
    const uint8_t *rsa_n;
    size_t rsa_n_length;
    const uint8_t *rsa_e;
    size_t rsa_e_length;
    const uint8_t *rsa_d;
    size_t rsa_d_length;
    const uint8_t *rsa_p;
    size_t rsa_p_length;
    const uint8_t *rsa_q;
    size_t rsa_q_length;
    const uint8_t *rsa_dp;
    size_t rsa_dp_length;
    const uint8_t *rsa_dq;
    size_t rsa_dq_length;
    const uint8_t *rsa_qinv;
    size_t rsa_qinv_length;
    hpss_hash_algorithm_t pss_hash;
    hpss_hash_algorithm_t pss_mgf1_hash;
    size_t pss_salt_length;
    hx509_ec_curve_t ec_curve;
    const uint8_t *ec_private_key;
    size_t ec_private_key_length;
    const uint8_t *eddsa_secret;
    size_t eddsa_secret_length;
    const uint8_t *sm2_private_key;
    size_t sm2_private_key_length;
    const hdsa_key_t *dsa_key;
    const uint8_t *ml_dsa_secret;               /**< ML-DSA私钥(FIPS 204扩展私钥) */
    size_t ml_dsa_secret_length;
    const uint8_t *slh_dsa_secret;              /**< SLH-DSA私钥(FIPS 205私钥) */
    size_t slh_dsa_secret_length;
    const uint8_t *hss_private_key;             /**< HSS/LMS私钥(RFC 8554) */
    size_t hss_private_key_length;
    hgost_curve_id_t gost_curve;                /**< GOST R 34.10-2012曲线 */
    const uint8_t *gost_private_key;            /**< GOST R 34.10-2012私钥（大端字节串） */
    size_t gost_private_key_length;
    /* ABI追加字段：可选HSM密钥绑定。为NULL时保持原有软件私钥路径；
       非NULL时所有私钥运算仅通过HSM对象句柄执行，失败时不得回落软件私钥。
       调用方应先memset或置NULL，再使用hx509_private_key_bind_hsm设置。 */
    const struct hx509_hsm_key_binding *hsm_key;
}   hx509_private_key_t;

/** \brief 对证书TBS签名
 *
 * 本接口建议用于无状态签名算法。HSS/LMS为有状态签名算法,签名成功后
 * 必须更新私钥中的叶序号;本接口接收只读私钥,无法写回状态,因此对
 * HX509_SIGNATURE_ALGORITHM_HSS_LMS一律返回false,调用方必须使用
 * hx509_tbs_sign_stateful,否则会导致叶节点(OTS密钥)重用。
 *
 * \param algorithm hx509_signature_algorithm_t 签名算法
 * \param tbs const uint8_t* TBS DER
 * \param tbs_length size_t TBS长度
 * \param key const hx509_private_key_t* 私钥
 * \param signature uint8_t* 签名输出
 * \param signature_length size_t* 签名长度
 * \return bool 是否成功
 */
bool hx509_tbs_sign(hx509_signature_algorithm_t algorithm,const uint8_t *tbs,size_t tbs_length,const hx509_private_key_t *key,uint8_t *signature,size_t *signature_length);

/** \brief 对证书TBS签名(支持有状态签名算法)
 *
 * 与hx509_tbs_sign相同,但对HSS/LMS直接使用调用方的私钥进行签名,并由
 * hhss_sign写回底层叶序号(q递增)。调用方必须保证key->hss_private_key
 * 指向可写缓冲区,且在签名成功后持久化更新后的私钥。同一私钥连续签名时
 * 叶序号会依次推进,不得回滚到旧状态。
 *
 * 其他签名算法委托hx509_tbs_sign,行为保持不变。
 *
 * \param algorithm hx509_signature_algorithm_t 签名算法
 * \param tbs const uint8_t* TBS DER
 * \param tbs_length size_t TBS长度
 * \param key hx509_private_key_t* 私钥(HSS/LMS私钥缓冲区必须可写)
 * \param signature uint8_t* 签名输出
 * \param signature_length size_t* 签名长度
 * \return bool 是否成功
 */
bool hx509_tbs_sign_stateful(hx509_signature_algorithm_t algorithm,const uint8_t *tbs,size_t tbs_length,hx509_private_key_t *key,uint8_t *signature,size_t *signature_length);

/** \brief 对证书TBS签名(显式指定RSA-PSS盐长度)
 *
 * 仅支持HX509_SIGNATURE_ALGORITHM_RSA_PSS,其他算法返回false。
 * salt_length为实际盐长度,0表示空盐,不按key->pss_salt_length解释为默认摘要长度。
 * salt为NULL时使用salt_length字节随机盐(salt_length为0时为空盐);
 * salt非NULL时使用调用方提供的确定性盐,长度为salt_length。
 * signature_length输入为signature缓冲区容量,失败时置0。
 *
 * \param algorithm hx509_signature_algorithm_t 签名算法
 * \param tbs const uint8_t* TBS DER
 * \param tbs_length size_t TBS长度
 * \param key const hx509_private_key_t* 私钥
 * \param salt const uint8_t* 确定性盐(可为NULL)
 * \param salt_length size_t PSS盐长度(0表示空盐)
 * \param signature uint8_t* 签名输出
 * \param signature_length size_t* 签名长度
 * \return bool 是否成功
 */
bool hx509_tbs_sign_pss_ex(hx509_signature_algorithm_t algorithm,const uint8_t *tbs,size_t tbs_length,const hx509_private_key_t *key,const uint8_t *salt,size_t salt_length,uint8_t *signature,size_t *signature_length);

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __HX509_SIGN_H__
