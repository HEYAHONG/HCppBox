/***************************************************************
 * Name:      hx509_hsm.h
 * Purpose:   声明hx509 HSM密钥句柄绑定与导入导出接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-21
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HX509_HSM_H__
#define __HX509_HSM_H__

#include "hx509_sign.h"
#include "../hhsm/hhsm.h"

#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

/*
 * HSM密钥绑定ABI版本。
 * 绑定结构通过struct_size/abi_version校验，句柄为借用语义，
 * 调用方负责会话与HSM对象生命周期。绑定后密钥的签名、解密、
 * 密钥协商等私钥运算全部经由HSM provider/对象策略执行，
 * 不读取软件私钥字段，也不在失败、策略拒绝或异步未完成时回落软件实现。
 */
#define HX509_HSM_KEY_BINDING_ABI_VERSION       (1U)

typedef struct hx509_hsm_key_binding
{
    uint32_t struct_size;
    uint32_t abi_version;
    hhsm_session_t *session;                    /**< 已登录且具备密码使用权限的HSM会话 */
    hhsm_object_t *key;                         /**< 私钥或公钥对象句柄（借用） */
    uint32_t flags;                             /**< 保留，必须为0 */
    uint32_t reserved;
}   hx509_hsm_key_binding_t;

void hx509_hsm_key_binding_init(hx509_hsm_key_binding_t *binding,hhsm_session_t *session,hhsm_object_t *key);
bool hx509_hsm_key_binding_valid(const hx509_hsm_key_binding_t *binding);
void hx509_private_key_bind_hsm(hx509_private_key_t *key,const hx509_hsm_key_binding_t *binding);
bool hx509_private_key_is_hsm(const hx509_private_key_t *key);

/* 显式返回HSM错误码的TBS签名接口；key->hsm_key必须为有效HSM绑定。 */
hhsm_error_t hx509_hsm_tbs_sign(hx509_signature_algorithm_t algorithm,const uint8_t *tbs,size_t tbs_length,const hx509_private_key_t *key,uint8_t *signature,size_t *signature_length);
hhsm_error_t hx509_hsm_tbs_sign_pss_ex(hx509_signature_algorithm_t algorithm,const uint8_t *tbs,size_t tbs_length,const hx509_private_key_t *key,const uint8_t *salt,size_t salt_length,uint8_t *signature,size_t *signature_length);
hhsm_error_t hx509_hsm_tbs_sign_stateful(hx509_signature_algorithm_t algorithm,const uint8_t *tbs,size_t tbs_length,const hx509_private_key_t *key,uint8_t *signature,size_t *signature_length);
/* 直接对HSM有状态签名对象(LMS/HSS/XMSS)签名，原子推进HSM-05状态。 */
hhsm_error_t hx509_hsm_stateful_sign(const hx509_hsm_key_binding_t *binding,hhsm_mechanism_t mechanism,const uint8_t *tbs,size_t tbs_length,const hhsm_mechanism_params_t *params,uint8_t *signature,size_t *signature_length);

/* 通用HSM密钥操作入口与常用封装（均按对象策略校验，失败清零输出）。 */
hhsm_error_t hx509_hsm_key_use(const hx509_hsm_key_binding_t *binding,hhsm_operation_kind_t kind,const hhsm_mechanism_params_t *params,const uint8_t *input,size_t input_length,const uint8_t *tag,size_t tag_length,uint8_t *output,size_t output_capacity,size_t *output_length);
hhsm_error_t hx509_hsm_key_encrypt(const hx509_hsm_key_binding_t *binding,const hhsm_mechanism_params_t *params,const uint8_t *plaintext,size_t plaintext_length,uint8_t *ciphertext,size_t ciphertext_capacity,size_t *ciphertext_length);
hhsm_error_t hx509_hsm_key_decrypt(const hx509_hsm_key_binding_t *binding,const hhsm_mechanism_params_t *params,const uint8_t *ciphertext,size_t ciphertext_length,uint8_t *plaintext,size_t plaintext_capacity,size_t *plaintext_length);
hhsm_error_t hx509_hsm_key_agree(const hx509_hsm_key_binding_t *binding,const hhsm_mechanism_params_t *params,const uint8_t *peer_public,size_t peer_public_length,uint8_t *shared_secret,size_t shared_capacity,size_t *shared_length);
/* 验签：*valid为false且返回HHSM_OK表示签名无效；其他错误返回对应HSM错误码。 */
hhsm_error_t hx509_hsm_key_verify(const hx509_hsm_key_binding_t *binding,hx509_signature_algorithm_t algorithm,const uint8_t *signature,size_t signature_length,const uint8_t *message,size_t message_length,bool *valid);

/* 将机制原生格式密钥材料导入HSM，默认敏感且不可明文导出。 */
hhsm_error_t hx509_hsm_import_private_key_material(hhsm_session_t *session,hhsm_mechanism_t algorithm,const hhsm_mechanism_params_t *params,const uint8_t *material,size_t material_length,const hhsm_object_template_t *key_template,hhsm_object_t **out_object);
/* 从hx509私钥结构体导入HSM（零时副本使用后清零）。 */
hhsm_error_t hx509_hsm_import_private_key_struct(hhsm_session_t *session,const hx509_private_key_t *key,hx509_signature_algorithm_t algorithm,const hhsm_object_template_t *key_template,hhsm_object_t **out_object);
/* DER/PEM(含加密PKCS#8与传统加密PEM)/PKCS#12私钥导入HSM。 */
hhsm_error_t hx509_hsm_import_private_key_der(hhsm_session_t *session,const uint8_t *der,size_t der_length,const uint8_t *password,size_t password_length,const hhsm_object_template_t *key_template,hhsm_object_t **out_object);
hhsm_error_t hx509_hsm_import_private_key_pem(hhsm_session_t *session,const uint8_t *pem,size_t pem_length,const uint8_t *password,size_t password_length,const hhsm_object_template_t *key_template,hhsm_object_t **out_object);
hhsm_error_t hx509_hsm_import_private_key_pkcs12(hhsm_session_t *session,const uint8_t *pfx,size_t pfx_length,const uint8_t *password,size_t password_length,const hhsm_object_template_t *key_template,hhsm_object_t **out_object);

/* 公钥/证书导入与导出。 */
hhsm_error_t hx509_hsm_import_public_key_spki(hhsm_session_t *session,const uint8_t *spki,size_t spki_length,const hhsm_object_template_t *key_template,hhsm_object_t **out_object);
hhsm_error_t hx509_hsm_import_certificate(hhsm_session_t *session,const uint8_t *cert,size_t cert_length,const char *label,hhsm_object_t **out_object);
hhsm_error_t hx509_hsm_export_public_key_spki(hhsm_object_t *key,uint8_t *spki,size_t spki_capacity,size_t *spki_length);
hhsm_error_t hx509_hsm_export_public_key_pem(hhsm_object_t *key,char *pem,size_t pem_capacity,size_t *pem_length);
hhsm_error_t hx509_hsm_export_certificate_pem(const uint8_t *cert_der,size_t cert_length,char *pem,size_t pem_capacity,size_t *pem_length);

/* 受策略保护的私钥包装导出/解包；明文私钥导出始终返回HHSM_ERR_POLICY。 */
hhsm_error_t hx509_hsm_export_private_key_wrapped(const hx509_hsm_key_binding_t *binding,hhsm_object_t *wrapping_key,const hhsm_mechanism_params_t *mechanism_params,uint8_t *output,size_t output_capacity,size_t *output_length);
hhsm_error_t hx509_hsm_unwrap_private_key(hhsm_object_t *wrapping_key,const hhsm_mechanism_params_t *mechanism_params,const hhsm_object_template_t *key_template,const uint8_t *wrapped,size_t wrapped_length,hhsm_object_t **out_object);
hhsm_error_t hx509_hsm_export_private_key_plaintext(const hx509_hsm_key_binding_t *binding,uint8_t *output,size_t output_capacity,size_t *output_length);

/* 使用SPKI验证证书请求(CSR)签名。 */
bool hx509_certificate_request_verify(const uint8_t *csr_der,size_t csr_length,const uint8_t *issuer_spki,size_t issuer_spki_length);

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __HX509_HSM_H__
