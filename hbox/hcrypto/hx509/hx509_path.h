/***************************************************************
 * Name:      hx509_path.h
 * Purpose:   声明hx509接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-03
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HX509_PATH_H__
#define __HX509_PATH_H__
#include "hx509_types.h"

#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

typedef struct hx509_policy_tree hx509_policy_tree_t;

typedef struct
{
    const hx509_policy_oid_t *initial_policies;
    size_t initial_policy_count;
    bool initial_explicit_policy;
    bool initial_policy_mapping_inhibit;
    bool initial_any_policy_inhibit;
    size_t max_depth;
}   hx509_policy_tree_params_t;

/** \brief 创建策略树
 *
 * 使用hmalloc分配内存,需使用hx509_policy_tree_free释放。
 */
hx509_policy_tree_t *hx509_policy_tree_create(const hx509_policy_tree_params_t *params);

/** \brief 释放策略树及其全部节点
 */
void hx509_policy_tree_free(hx509_policy_tree_t *tree);

/** \brief 获取策略树中的策略数量
 */
size_t hx509_policy_tree_policy_count(const hx509_policy_tree_t *tree);

/** \brief 将证书策略应用到策略树
 */
bool hx509_policy_tree_apply(hx509_policy_tree_t *tree,const uint8_t *cert_der,size_t cert_length,bool is_ca);

typedef struct
{
    const hx509_certificate_der_t *trust_anchors;
    size_t trust_anchor_count;
    int64_t validation_time;
    size_t max_depth;
    const hx509_policy_oid_t *initial_policies;
    size_t initial_policy_count;
    bool initial_explicit_policy;
    bool initial_policy_mapping_inhibit;
    bool initial_any_policy_inhibit;
    hx509_revocation_mode_t revocation_mode;
    bool revocation_soft_fail;
    const hx509_certificate_der_t *crls;
    size_t crl_count;
    const hx509_certificate_der_t *delta_crls;
    size_t delta_crl_count;
    const hx509_certificate_der_t *ocsp_responses;
    size_t ocsp_response_count;
    hx509_key_purpose_t purpose;
}   hx509_path_validation_params_t;

/** \brief 证书路径验证(第一阶段)
 *
 * \param cert_der const uint8_t* 叶证书DER
 * \param cert_length size_t 叶证书DER长度
 * \param intermediates const hx509_certificate_der_t* 中间证书列表
 * \param intermediate_count size_t 中间证书数量
 * \param params const hx509_path_validation_params_t* 参数
 * \return hx509_path_validation_result_t 验证结果
 */
hx509_path_validation_result_t hx509_path_validate(const uint8_t *cert_der,size_t cert_length,const hx509_certificate_der_t *intermediates,size_t intermediate_count,const hx509_path_validation_params_t *params);

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __HX509_PATH_H__
