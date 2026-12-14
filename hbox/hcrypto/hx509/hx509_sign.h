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
}   hx509_private_key_t;

/** \brief 对证书TBS签名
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

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __HX509_SIGN_H__
