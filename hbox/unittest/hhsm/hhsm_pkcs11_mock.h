/***************************************************************
 * Name:      hhsm_pkcs11_mock.h
 * Purpose:   声明测试用mock PKCS#11模块控制接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-21
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HHSM_PKCS11_MOCK_H__
#define __HHSM_PKCS11_MOCK_H__
#include "stdbool.h"
#include "../../hcrypto/hhsm/hhsm_pkcs11_abi.h"

#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#define HHSM_PKCS11_MOCK_FAULT_INIT             (1U << 0)
#define HHSM_PKCS11_MOCK_FAULT_GET_INFO         (1U << 1)
#define HHSM_PKCS11_MOCK_FAULT_SLOT_LIST        (1U << 2)
#define HHSM_PKCS11_MOCK_FAULT_SLOT_INFO        (1U << 3)
#define HHSM_PKCS11_MOCK_FAULT_TOKEN_INFO       (1U << 4)
#define HHSM_PKCS11_MOCK_FAULT_OPEN_SESSION     (1U << 5)
#define HHSM_PKCS11_MOCK_FAULT_LOGIN            (1U << 6)
#define HHSM_PKCS11_MOCK_FAULT_CREATE_OBJECT    (1U << 7)
#define HHSM_PKCS11_MOCK_FAULT_FIND_OBJECTS     (1U << 8)
#define HHSM_PKCS11_MOCK_FAULT_SIGN             (1U << 9)
#define HHSM_PKCS11_MOCK_FAULT_ENCRYPT          (1U << 10)
#define HHSM_PKCS11_MOCK_FAULT_DECRYPT          (1U << 11)
#define HHSM_PKCS11_MOCK_FAULT_DIGEST           (1U << 12)
#define HHSM_PKCS11_MOCK_FAULT_RANDOM           (1U << 13)
#define HHSM_PKCS11_MOCK_FAULT_GENERATE         (1U << 14)
#define HHSM_PKCS11_MOCK_FAULT_WRAP             (1U << 15)
#define HHSM_PKCS11_MOCK_FAULT_UNWRAP           (1U << 16)
#define HHSM_PKCS11_MOCK_FAULT_DERIVE           (1U << 17)
#define HHSM_PKCS11_MOCK_FAULT_GET_ATTR         (1U << 18)
#define HHSM_PKCS11_MOCK_FAULT_SET_ATTR         (1U << 19)
#define HHSM_PKCS11_MOCK_FAULT_GET_SESSION_INFO (1U << 20)
#define HHSM_PKCS11_MOCK_FAULT_PIN              (1U << 21)
#define HHSM_PKCS11_MOCK_FAULT_DESTROY_OBJECT   (1U << 22)
#define HHSM_PKCS11_MOCK_FAULT_DECRYPT_DATA     (1U << 23)

typedef struct hhsm_pkcs11_mock_trace
{
    CK_MECHANISM_TYPE last_mechanism;
    CK_ULONG last_param_length;
    CK_ULONG gcm_iv_length;
    CK_ULONG gcm_aad_length;
    CK_ULONG gcm_tag_bits;
    CK_BYTE gcm_iv[32];
    CK_MECHANISM_TYPE pss_hash;
    CK_MECHANISM_TYPE pss_mgf;
    CK_ULONG pss_salt_length;
    CK_MECHANISM_TYPE oaep_hash;
    CK_MECHANISM_TYPE oaep_mgf;
    CK_BYTE oaep_label[128];
    CK_ULONG oaep_label_length;
    CK_BYTE eddsa_context[256];
    CK_ULONG eddsa_context_length;
    CK_BBOOL eddsa_ph_flag;
    CK_BYTE ecdh_public[256];
    CK_ULONG ecdh_public_length;
    CK_BYTE hkdf_info[256];
    CK_ULONG hkdf_info_length;
} hhsm_pkcs11_mock_trace_t;

void hhsm_pkcs11_mock_reset(void);
void hhsm_pkcs11_mock_set_fault(uint32_t fault_mask);
void hhsm_pkcs11_mock_set_next_error(CK_RV rv);
void hhsm_pkcs11_mock_set_version(CK_BYTE major,CK_BYTE minor);
void hhsm_pkcs11_mock_set_token_present(bool present);
void hhsm_pkcs11_mock_invalidate_sessions(void);
void hhsm_pkcs11_mock_set_mechanism_enabled(CK_MECHANISM_TYPE mechanism,bool enabled);
void hhsm_pkcs11_mock_set_mechanism_list(const CK_MECHANISM_TYPE *mechanisms,size_t count);
void hhsm_pkcs11_mock_get_trace(hhsm_pkcs11_mock_trace_t *trace);
CK_ULONG hhsm_pkcs11_mock_total_calls(void);
CK_ULONG hhsm_pkcs11_mock_finalize_calls(void);
CK_FUNCTION_LIST_PTR hhsm_pkcs11_mock_function_list(void);

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __HHSM_PKCS11_MOCK_H__
