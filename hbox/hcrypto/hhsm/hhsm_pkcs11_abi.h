/***************************************************************
 * Name:      hhsm_pkcs11_abi.h
 * Purpose:   声明可选PKCS#11适配层使用的最小标准ABI定义
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-21
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HHSM_PKCS11_ABI_H__
#define __HHSM_PKCS11_ABI_H__

/*
 * 本文件仅包含PKCS#11 Cryptoki ABI所需的最小标准声明，采用与标准
 * pkcs11t.h/pkcs11f.h一致的CK_*类型布局与函数表顺序，不依赖外部头文件。
 * 所有常量均可由外部配置覆盖(如与平台标准头文件数值不同时)。
 */
#include "stdint.h"
#include "stddef.h"

#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

typedef unsigned char CK_BYTE;
typedef CK_BYTE CK_CHAR;
typedef CK_BYTE CK_UTF8CHAR;
typedef CK_BYTE CK_BBOOL;
typedef unsigned long CK_ULONG;
typedef long CK_LONG;
typedef CK_ULONG CK_FLAGS;
typedef CK_BYTE *CK_BYTE_PTR;
typedef CK_CHAR *CK_CHAR_PTR;
typedef CK_UTF8CHAR *CK_UTF8CHAR_PTR;
typedef CK_ULONG *CK_ULONG_PTR;
typedef void *CK_VOID_PTR;
typedef CK_VOID_PTR *CK_VOID_PTR_PTR;

typedef CK_ULONG CK_RV;
typedef CK_ULONG CK_SLOT_ID;
typedef CK_SLOT_ID *CK_SLOT_ID_PTR;
typedef CK_ULONG CK_SESSION_HANDLE;
typedef CK_SESSION_HANDLE *CK_SESSION_HANDLE_PTR;
typedef CK_ULONG CK_OBJECT_HANDLE;
typedef CK_OBJECT_HANDLE *CK_OBJECT_HANDLE_PTR;
typedef CK_ULONG CK_OBJECT_CLASS;
typedef CK_ULONG CK_KEY_TYPE;
typedef CK_ULONG CK_MECHANISM_TYPE;
typedef CK_MECHANISM_TYPE *CK_MECHANISM_TYPE_PTR;
typedef CK_ULONG CK_ATTRIBUTE_TYPE;
typedef CK_ULONG CK_USER_TYPE;
typedef CK_ULONG CK_STATE;
typedef CK_ULONG CK_NOTIFICATION;
typedef CK_ULONG CK_EC_KDF_TYPE;

#define CK_TRUE                         ((CK_BBOOL)1U)
#define CK_FALSE                        ((CK_BBOOL)0U)
#define CK_INVALID_HANDLE               ((CK_ULONG)0UL)
#define CK_UNAVAILABLE_INFORMATION      ((CK_ULONG)(~0UL))

typedef struct CK_VERSION
{
    CK_BYTE major;
    CK_BYTE minor;
} CK_VERSION;
typedef CK_VERSION *CK_VERSION_PTR;

typedef struct CK_INFO
{
    CK_VERSION cryptokiVersion;
    CK_UTF8CHAR manufacturerID[32];
    CK_FLAGS flags;
    CK_UTF8CHAR libraryDescription[32];
    CK_VERSION libraryVersion;
} CK_INFO;
typedef CK_INFO *CK_INFO_PTR;

typedef struct CK_SLOT_INFO
{
    CK_UTF8CHAR slotDescription[64];
    CK_UTF8CHAR manufacturerID[32];
    CK_FLAGS flags;
    CK_VERSION hardwareVersion;
    CK_VERSION firmwareVersion;
} CK_SLOT_INFO;
typedef CK_SLOT_INFO *CK_SLOT_INFO_PTR;

typedef struct CK_TOKEN_INFO
{
    CK_UTF8CHAR label[32];
    CK_UTF8CHAR manufacturerID[32];
    CK_UTF8CHAR model[16];
    CK_CHAR serialNumber[16];
    CK_FLAGS flags;
    CK_ULONG ulMaxSessionCount;
    CK_ULONG ulSessionCount;
    CK_ULONG ulMaxRwSessionCount;
    CK_ULONG ulRwSessionCount;
    CK_ULONG ulMaxPinLen;
    CK_ULONG ulMinPinLen;
    CK_ULONG ulTotalPublicMemory;
    CK_ULONG ulFreePublicMemory;
    CK_ULONG ulTotalPrivateMemory;
    CK_ULONG ulFreePrivateMemory;
    CK_VERSION hardwareVersion;
    CK_VERSION firmwareVersion;
    CK_CHAR utcTime[16];
} CK_TOKEN_INFO;
typedef CK_TOKEN_INFO *CK_TOKEN_INFO_PTR;

typedef struct CK_SESSION_INFO
{
    CK_SLOT_ID slotID;
    CK_STATE state;
    CK_FLAGS flags;
    CK_ULONG ulDeviceError;
} CK_SESSION_INFO;
typedef CK_SESSION_INFO *CK_SESSION_INFO_PTR;

typedef struct CK_ATTRIBUTE
{
    CK_ATTRIBUTE_TYPE type;
    CK_VOID_PTR pValue;
    CK_ULONG ulValueLen;
} CK_ATTRIBUTE;
typedef CK_ATTRIBUTE *CK_ATTRIBUTE_PTR;

typedef struct CK_MECHANISM
{
    CK_MECHANISM_TYPE mechanism;
    CK_VOID_PTR pParameter;
    CK_ULONG ulParameterLen;
} CK_MECHANISM;
typedef CK_MECHANISM *CK_MECHANISM_PTR;

typedef struct CK_MECHANISM_INFO
{
    CK_ULONG ulMinKeySize;
    CK_ULONG ulMaxKeySize;
    CK_FLAGS flags;
} CK_MECHANISM_INFO;
typedef CK_MECHANISM_INFO *CK_MECHANISM_INFO_PTR;

typedef CK_RV (*CK_NOTIFY)(CK_SESSION_HANDLE hSession,CK_NOTIFICATION event,CK_VOID_PTR pApplication);
typedef CK_RV (*CK_CREATEMUTEX)(CK_VOID_PTR_PTR ppMutex);
typedef CK_RV (*CK_DESTROYMUTEX)(CK_VOID_PTR pMutex);
typedef CK_RV (*CK_LOCKMUTEX)(CK_VOID_PTR pMutex);
typedef CK_RV (*CK_UNLOCKMUTEX)(CK_VOID_PTR pMutex);

typedef struct CK_C_INITIALIZE_ARGS
{
    CK_CREATEMUTEX CreateMutex;
    CK_DESTROYMUTEX DestroyMutex;
    CK_LOCKMUTEX LockMutex;
    CK_UNLOCKMUTEX UnlockMutex;
    CK_FLAGS flags;
    CK_VOID_PTR pReserved;
} CK_C_INITIALIZE_ARGS;
typedef CK_C_INITIALIZE_ARGS *CK_C_INITIALIZE_ARGS_PTR;

typedef struct CK_ECDH1_DERIVE_PARAMS
{
    CK_EC_KDF_TYPE kdf;
    CK_ULONG ulSharedDataLen;
    CK_BYTE_PTR pSharedData;
    CK_ULONG ulPublicDataLen;
    CK_BYTE_PTR pPublicData;
} CK_ECDH1_DERIVE_PARAMS;
typedef CK_ECDH1_DERIVE_PARAMS *CK_ECDH1_DERIVE_PARAMS_PTR;

typedef struct CK_GCM_PARAMS
{
    CK_BYTE_PTR pIv;
    CK_ULONG ulIvLen;
    CK_ULONG ulIvBits;
    CK_BYTE_PTR pAAD;
    CK_ULONG ulAADLen;
    CK_ULONG ulTagBits;
} CK_GCM_PARAMS;
typedef CK_GCM_PARAMS *CK_GCM_PARAMS_PTR;

typedef struct CK_CCM_PARAMS
{
    CK_ULONG ulDataLen;
    CK_BYTE_PTR pNonce;
    CK_ULONG ulNonceLen;
    CK_BYTE_PTR pAAD;
    CK_ULONG ulAADLen;
    CK_ULONG ulMacLen;
} CK_CCM_PARAMS;
typedef CK_CCM_PARAMS *CK_CCM_PARAMS_PTR;

typedef struct CK_AES_CTR_PARAMS
{
    CK_ULONG ulCounterBits;
    CK_BYTE cb[16];
} CK_AES_CTR_PARAMS;
typedef CK_AES_CTR_PARAMS *CK_AES_CTR_PARAMS_PTR;

typedef struct CK_RSA_PKCS_PSS_PARAMS
{
    CK_MECHANISM_TYPE hashAlg;
    CK_MECHANISM_TYPE mgf;
    CK_ULONG sLen;
} CK_RSA_PKCS_PSS_PARAMS;
typedef CK_RSA_PKCS_PSS_PARAMS *CK_RSA_PKCS_PSS_PARAMS_PTR;

typedef struct CK_RSA_PKCS_OAEP_PARAMS
{
    CK_MECHANISM_TYPE hashAlg;
    CK_MECHANISM_TYPE mgf;
    CK_ULONG source;
    CK_VOID_PTR pSourceData;
    CK_ULONG ulSourceDataLen;
} CK_RSA_PKCS_OAEP_PARAMS;
typedef CK_RSA_PKCS_OAEP_PARAMS *CK_RSA_PKCS_OAEP_PARAMS_PTR;

typedef struct CK_EDDSA_PARAMS
{
    CK_BBOOL phFlag;
    CK_ULONG ulContextDataLen;
    CK_BYTE_PTR pContextData;
} CK_EDDSA_PARAMS;
typedef CK_EDDSA_PARAMS *CK_EDDSA_PARAMS_PTR;

typedef struct CK_HKDF_PARAMS
{
    CK_BBOOL bExtract;
    CK_BBOOL bExpand;
    CK_ULONG prfHashMechanism;
    CK_ULONG ulSaltType;
    CK_BYTE_PTR pSalt;
    CK_ULONG ulSaltLen;
    CK_OBJECT_HANDLE hSaltKey;
    CK_BYTE_PTR pInfo;
    CK_ULONG ulInfoLen;
} CK_HKDF_PARAMS;
typedef CK_HKDF_PARAMS *CK_HKDF_PARAMS_PTR;

typedef struct CK_SIGN_ADDITIONAL_CONTEXT
{
    CK_ULONG hedgeVariant;
    CK_BYTE_PTR pContext;
    CK_ULONG ulContextLen;
} CK_SIGN_ADDITIONAL_CONTEXT;
typedef CK_SIGN_ADDITIONAL_CONTEXT *CK_SIGN_ADDITIONAL_CONTEXT_PTR;

/* 通用标志 */
#define CKF_TOKEN_PRESENT               0x00000001UL
#define CKF_REMOVABLE_DEVICE            0x00000002UL
#define CKF_HW_SLOT                     0x00000004UL
#define CKF_RNG                         0x00000001UL
#define CKF_WRITE_PROTECTED             0x00000002UL
#define CKF_LOGIN_REQUIRED              0x00000004UL
#define CKF_USER_PIN_INITIALIZED        0x00000008UL
#define CKF_RESTORE_KEY_NOT_NEEDED      0x00000020UL
#define CKF_CLOCK_ON_TOKEN              0x00000040UL
#define CKF_PROTECTED_AUTHENTICATION_PATH 0x00000100UL
#define CKF_DUAL_CRYPTO_OPERATIONS      0x00000200UL
#define CKF_TOKEN_INITIALIZED           0x00000400UL
#define CKF_SECONDARY_AUTHENTICATION    0x00000800UL
#define CKF_USER_PIN_COUNT_LOW          0x00010000UL
#define CKF_USER_PIN_FINAL_TRY          0x00020000UL
#define CKF_USER_PIN_LOCKED             0x00040000UL
#define CKF_USER_PIN_TO_BE_CHANGED      0x00080000UL
#define CKF_SO_PIN_COUNT_LOW            0x00100000UL
#define CKF_SO_PIN_FINAL_TRY            0x00200000UL
#define CKF_SO_PIN_LOCKED               0x00400000UL
#define CKF_SO_PIN_TO_BE_CHANGED        0x00800000UL
#define CKF_LIBRARY_CANT_CREATE_OS_THREADS 0x00000001UL
#define CKF_OS_LOCKING_OK               0x00000002UL
#define CKF_RW_SESSION                  0x00000002UL
#define CKF_SERIAL_SESSION              0x00000004UL
#define CKF_HW                          0x00000001UL
#define CKF_ENCRYPT                     0x00000100UL
#define CKF_DECRYPT                     0x00000200UL
#define CKF_DIGEST                      0x00000400UL
#define CKF_SIGN                        0x00000800UL
#define CKF_VERIFY                      0x00002000UL
#define CKF_GENERATE                    0x00008000UL
#define CKF_GENERATE_KEY_PAIR           0x00010000UL
#define CKF_WRAP                        0x00020000UL
#define CKF_UNWRAP                      0x00040000UL
#define CKF_DERIVE                      0x00080000UL

#define CKU_SO                          0UL
#define CKU_USER                        1UL
#define CKU_CONTEXT_SPECIFIC            2UL

#define CKS_RO_PUBLIC_SESSION           0UL
#define CKS_RO_USER_FUNCTIONS           1UL
#define CKS_RW_PUBLIC_SESSION           2UL
#define CKS_RW_USER_FUNCTIONS           3UL
#define CKS_RW_SO_FUNCTIONS             4UL

/* 对象类 */
#define CKO_DATA                        0x00000000UL
#define CKO_CERTIFICATE                 0x00000001UL
#define CKO_PUBLIC_KEY                  0x00000002UL
#define CKO_PRIVATE_KEY                 0x00000003UL
#define CKO_SECRET_KEY                  0x00000004UL
#define CKO_DOMAIN_PARAMETERS           0x00000006UL
#define CKO_VENDOR_DEFINED              0x80000000UL

/* 密钥类型 */
#define CKK_VENDOR_DEFINED              0x80000000UL
#define CKK_RSA                         0x00000000UL
#define CKK_DSA                         0x00000001UL
#define CKK_DH                          0x00000002UL
#define CKK_EC                          0x00000003UL
#define CKK_GENERIC_SECRET              0x00000010UL
#define CKK_DES                         0x00000013UL
#define CKK_DES2                        0x00000014UL
#define CKK_DES3                        0x00000015UL
#define CKK_CAST5                       0x00000018UL
#define CKK_RC5                         0x00000019UL
#define CKK_IDEA                        0x0000001AUL
#define CKK_AES                         0x0000001FUL
#define CKK_CHACHA20                    0x00000033UL
#define CKK_BLOWFISH                    0x00000020UL
#define CKK_TWOFISH                     0x00000021UL
#define CKK_CAMELLIA                    0x00000025UL
#define CKK_ARIA                        0x00000026UL
#define CKK_SEED                        0x0000002FUL
#define CKK_EC_EDWARDS                  0x00000040UL
#define CKK_EC_MONTGOMERY               0x00000041UL
#define CKK_HKDF                        0x00000042UL
#ifndef CKK_HSS
#define CKK_HSS                         0x00000046UL
#endif
#ifndef CKK_XMSS
#define CKK_XMSS                        0x00000047UL
#endif
#ifndef CKK_ML_KEM
#define CKK_ML_KEM                      0x00000049UL
#endif
#ifndef CKK_ML_DSA
#define CKK_ML_DSA                      0x0000004AUL
#endif
#ifndef CKK_SLH_DSA
#define CKK_SLH_DSA                     0x0000004BUL
#endif
#ifndef CKK_LMS
#define CKK_LMS                         (0x80000000UL|0x00000101UL)
#endif
#ifndef CKK_FALCON
#define CKK_FALCON                      (0x80000000UL|0x00000102UL)
#endif

/* 对象属性 */
#define CKA_CLASS                       0x00000000UL
#define CKA_TOKEN                       0x00000001UL
#define CKA_PRIVATE                     0x00000002UL
#define CKA_LABEL                       0x00000003UL
#define CKA_APPLICATION                 0x00000010UL
#define CKA_VALUE                       0x00000011UL
#define CKA_OBJECT_ID                   0x00000012UL
#define CKA_CERTIFICATE_TYPE            0x00000080UL
#define CKA_ISSUER                      0x00000081UL
#define CKA_SERIAL_NUMBER               0x00000082UL
#define CKA_TRUSTED                     0x00000086UL
#define CKA_KEY_TYPE                    0x00000100UL
#define CKA_SUBJECT                     0x00000101UL
#define CKA_ID                          0x00000102UL
#define CKA_SENSITIVE                   0x00000103UL
#define CKA_ENCRYPT                     0x00000104UL
#define CKA_DECRYPT                     0x00000105UL
#define CKA_WRAP                        0x00000106UL
#define CKA_UNWRAP                      0x00000107UL
#define CKA_SIGN                        0x00000108UL
#define CKA_SIGN_RECOVER                0x00000109UL
#define CKA_VERIFY                      0x0000010AUL
#define CKA_VERIFY_RECOVER              0x0000010BUL
#define CKA_DERIVE                      0x0000010CUL
#define CKA_MODULUS                     0x00000120UL
#define CKA_MODULUS_BITS                0x00000121UL
#define CKA_PUBLIC_EXPONENT             0x00000122UL
#define CKA_PRIVATE_EXPONENT            0x00000123UL
#define CKA_PRIME_1                     0x00000124UL
#define CKA_PRIME_2                     0x00000125UL
#define CKA_EXPONENT_1                  0x00000126UL
#define CKA_EXPONENT_2                  0x00000127UL
#define CKA_COEFFICIENT                 0x00000128UL
#define CKA_PUBLIC_KEY_INFO             0x00000129UL
#define CKA_PRIME                       0x00000130UL
#define CKA_SUBPRIME                    0x00000131UL
#define CKA_BASE                        0x00000132UL
#define CKA_PRIME_BITS                  0x00000133UL
#define CKA_VALUE_BITS                  0x00000160UL
#define CKA_VALUE_LEN                   0x00000161UL
#define CKA_EXTRACTABLE                 0x00000162UL
#define CKA_LOCAL                       0x00000163UL
#define CKA_NEVER_EXTRACTABLE           0x00000164UL
#define CKA_ALWAYS_SENSITIVE            0x00000165UL
#define CKA_KEY_GEN_MECHANISM           0x00000166UL
#define CKA_MODIFIABLE                  0x00000170UL
#define CKA_COPYABLE                    0x00000171UL
#define CKA_DESTROYABLE                 0x00000172UL
#define CKA_EC_PARAMS                   0x00000180UL
#define CKA_EC_POINT                    0x00000181UL
#define CKA_ALWAYS_AUTHENTICATE         0x00000202UL
#define CKA_WRAP_TEMPLATE               0x40000211UL
#define CKA_UNWRAP_TEMPLATE             0x40000212UL
#define CKA_ALLOWED_MECHANISMS          0x40000600UL
#ifndef CKA_HSS_LEVELS
#define CKA_HSS_LEVELS                  0x00000617UL
#endif
#ifndef CKA_HSS_LMS_TYPE
#define CKA_HSS_LMS_TYPE                0x00000618UL
#endif
#ifndef CKA_HSS_LMOTS_TYPE
#define CKA_HSS_LMOTS_TYPE              0x00000619UL
#endif
#ifndef CKA_HSS_LMS_TYPES
#define CKA_HSS_LMS_TYPES               0x0000061AUL
#endif
#ifndef CKA_HSS_LMOTS_TYPES
#define CKA_HSS_LMOTS_TYPES             0x0000061BUL
#endif
#ifndef CKA_HSS_KEYS_REMAINING
#define CKA_HSS_KEYS_REMAINING          0x0000061CUL
#endif
#define CKA_PARAMETER_SET               0x0000061DUL

/* 机制 */
#define CKM_RSA_PKCS_KEY_PAIR_GEN       0x00000000UL
#define CKM_RSA_PKCS                    0x00000001UL
#define CKM_RSA_X_509                   0x00000003UL
#define CKM_MD5_RSA_PKCS                0x00000005UL
#define CKM_SHA1_RSA_PKCS               0x00000006UL
#define CKM_RSA_PKCS_OAEP               0x00000009UL
#define CKM_RSA_PKCS_PSS                0x0000000DUL
#define CKM_SHA1_RSA_PKCS_PSS           0x0000000EUL
#define CKM_DSA_KEY_PAIR_GEN            0x00000010UL
#define CKM_DSA                         0x00000011UL
#define CKM_DSA_SHA1                    0x00000012UL
#define CKM_DH_PKCS_KEY_PAIR_GEN        0x00000020UL
#define CKM_DH_PKCS_DERIVE              0x00000021UL
#define CKM_SHA256_RSA_PKCS             0x00000040UL
#define CKM_SHA384_RSA_PKCS             0x00000041UL
#define CKM_SHA512_RSA_PKCS             0x00000042UL
#define CKM_SHA256_RSA_PKCS_PSS         0x00000043UL
#define CKM_SHA384_RSA_PKCS_PSS         0x00000044UL
#define CKM_SHA512_RSA_PKCS_PSS         0x00000045UL
#define CKM_SHA224_RSA_PKCS             0x00000046UL
#define CKM_SHA224_RSA_PKCS_PSS         0x00000047UL
#define CKM_RC2_KEY_GEN                 0x00000100UL
#define CKM_RC2_ECB                     0x00000101UL
#define CKM_RC2_CBC                     0x00000102UL
#define CKM_RC2_MAC                     0x00000103UL
#define CKM_RC2_MAC_GENERAL             0x00000104UL
#define CKM_RC2_CBC_PAD                 0x00000105UL
#define CKM_RC4_KEY_GEN                 0x00000110UL
#define CKM_RC4                         0x00000111UL
#define CKM_DES_KEY_GEN                 0x00000120UL
#define CKM_DES_ECB                     0x00000121UL
#define CKM_DES_CBC                     0x00000122UL
#define CKM_DES_CBC_PAD                 0x00000125UL
#define CKM_DES2_KEY_GEN                0x00000130UL
#define CKM_DES3_KEY_GEN                0x00000131UL
#define CKM_DES3_ECB                    0x00000132UL
#define CKM_DES3_CBC                    0x00000133UL
#define CKM_DES3_CBC_PAD                0x00000136UL
#define CKM_MD5                         0x00000210UL
#define CKM_MD5_HMAC                    0x00000211UL
#define CKM_MD5_HMAC_GENERAL            0x00000212UL
#define CKM_SHA_1                       0x00000220UL
#define CKM_SHA_1_HMAC                  0x00000221UL
#define CKM_SHA_1_HMAC_GENERAL          0x00000222UL
#define CKM_SHA256                      0x00000250UL
#define CKM_SHA256_HMAC                 0x00000251UL
#define CKM_SHA256_HMAC_GENERAL         0x00000252UL
#define CKM_SHA224                      0x00000255UL
#define CKM_SHA224_HMAC                 0x00000256UL
#define CKM_SHA224_HMAC_GENERAL         0x00000257UL
#define CKM_SHA384                      0x00000260UL
#define CKM_SHA384_HMAC                 0x00000261UL
#define CKM_SHA384_HMAC_GENERAL         0x00000262UL
#define CKM_SHA512                      0x00000270UL
#define CKM_SHA512_HMAC                 0x00000271UL
#define CKM_SHA512_HMAC_GENERAL         0x00000272UL
#define CKM_SHA3_256                    0x000002B0UL
#define CKM_SHA3_256_HMAC               0x000002B1UL
#define CKM_SHA3_384                    0x000002C0UL
#define CKM_SHA3_384_HMAC               0x000002C1UL
#define CKM_SHA3_512                    0x000002D0UL
#define CKM_SHA3_512_HMAC               0x000002D1UL
#define CKM_GENERIC_SECRET_KEY_GEN      0x00000350UL
#define CKM_AES_KEY_GEN                 0x00001080UL
#define CKM_AES_ECB                     0x00001081UL
#define CKM_AES_CBC                     0x00001082UL
#define CKM_AES_CBC_PAD                 0x00001085UL
#define CKM_AES_CTR                     0x00001086UL
#define CKM_AES_GCM                     0x00001087UL
#define CKM_AES_CCM                     0x00001088UL
#define CKM_AES_CTS                     0x00001089UL
#define CKM_AES_CMAC                    0x0000108AUL
#define CKM_AES_CMAC_GENERAL            0x0000108BUL
#define CKM_AES_GMAC                    0x0000108EUL
#define CKM_AES_OCB                     0x0000108FUL
#define CKM_CHACHA20_POLY1305           0x00004021UL
#define CKM_BLOWFISH_KEY_GEN            0x00001090UL
#define CKM_BLOWFISH_CBC                0x00001091UL
#define CKM_TWOFISH_KEY_GEN             0x00001092UL
#define CKM_TWOFISH_CBC                 0x00001093UL
#define CKM_EC_KEY_PAIR_GEN             0x00001040UL
#define CKM_ECDSA                       0x00001041UL
#define CKM_ECDSA_SHA1                  0x00001042UL
#define CKM_ECDH1_DERIVE                0x00001050UL
#define CKM_ECDH1_COFACTOR_DERIVE       0x00001051UL
#define CKM_EC_EDWARDS_KEY_PAIR_GEN     0x00001055UL
#define CKM_EC_MONTGOMERY_KEY_PAIR_GEN  0x00001056UL
#define CKM_EDDSA                       0x00001057UL
#define CKM_AES_KEY_WRAP                0x00002109UL
#define CKM_AES_KEY_WRAP_PAD            0x0000210AUL
#define CKM_SM4_KEY_GEN                 0x00000150UL
#define CKM_SM4_ECB                     0x00000152UL
#define CKM_SM4_CBC                     0x00000153UL
#define CKM_SM4_GCM                     0x00000154UL
#define CKM_ARIA_KEY_GEN                0x00000160UL
#define CKM_ARIA_ECB                    0x00000161UL
#define CKM_ARIA_CBC                    0x00000162UL
#define CKM_ARIA_GCM                    0x00000163UL
#define CKM_CAMELLIA_KEY_GEN            0x00000170UL
#define CKM_CAMELLIA_ECB                0x00000171UL
#define CKM_CAMELLIA_CBC                0x00000172UL
#define CKM_CAMELLIA_GCM                0x00000173UL
#define CKM_SEED_KEY_GEN                0x00000650UL
#define CKM_SEED_ECB                    0x00000651UL
#define CKM_SEED_CBC                    0x00000652UL
#define CKM_HKDF_DERIVE                 0x0000402AUL
#define CKM_HKDF_DATA                   0x0000402BUL
#define CKM_HKDF_KEY_GEN                0x0000402CUL
#define CKM_SM3                         0x000001A0UL
#define CKM_SM3_HMAC                    0x000001A1UL
#ifndef CKM_ML_KEM_KEY_PAIR_GEN
#define CKM_ML_KEM_KEY_PAIR_GEN         0x0000000FUL
#endif
#ifndef CKM_ML_KEM
#define CKM_ML_KEM                      0x00000017UL
#endif
#ifndef CKM_ML_DSA_KEY_PAIR_GEN
#define CKM_ML_DSA_KEY_PAIR_GEN         0x0000001CUL
#endif
#ifndef CKM_ML_DSA
#define CKM_ML_DSA                      0x0000001DUL
#endif
#ifndef CKM_HASH_ML_DSA
#define CKM_HASH_ML_DSA                 0x0000001FUL
#endif
#ifndef CKM_SLH_DSA_KEY_PAIR_GEN
#define CKM_SLH_DSA_KEY_PAIR_GEN        0x0000002DUL
#endif
#ifndef CKM_SLH_DSA
#define CKM_SLH_DSA                     0x0000002EUL
#endif
#ifndef CKM_HSS_KEY_PAIR_GEN
#define CKM_HSS_KEY_PAIR_GEN            0x00004032UL
#endif
#ifndef CKM_HSS
#define CKM_HSS                         0x00004033UL
#endif
#ifndef CKM_XMSS_KEY_PAIR_GEN
#define CKM_XMSS_KEY_PAIR_GEN           0x00004034UL
#endif
#ifndef CKM_XMSS
#define CKM_XMSS                        0x00004036UL
#endif
#ifndef CKM_LMS_KEY_PAIR_GEN
#define CKM_LMS_KEY_PAIR_GEN            (0x80000000UL|0x00000101UL)
#endif
#ifndef CKM_LMS
#define CKM_LMS                         (0x80000000UL|0x00000102UL)
#endif
#ifndef CKM_FALCON_KEY_PAIR_GEN
#define CKM_FALCON_KEY_PAIR_GEN         (0x80000000UL|0x00000111UL)
#endif
#ifndef CKM_FALCON
#define CKM_FALCON                      (0x80000000UL|0x00000112UL)
#endif
#ifndef CKM_HPKE
#define CKM_HPKE                        (0x80000000UL|0x00000121UL)
#endif
#ifndef CKM_VENDOR_DEFINED
#define CKM_VENDOR_DEFINED              0x80000000UL
#endif

/* 签名/加解密机制参数常量 */
#define CKG_MGF1_SHA1                   0x00000001UL
#define CKG_MGF1_SHA256                 0x00000002UL
#define CKG_MGF1_SHA384                 0x00000003UL
#define CKG_MGF1_SHA512                 0x00000004UL
#define CKG_MGF1_SHA224                 0x00000005UL
#define CKZ_DATA_SPECIFIED              0x00000001UL
#define CKD_NULL                        0x00000001UL
#define CK_ZERO_LENGTH_SALT             0x00000002UL
#define CKF_HKDF_SALT_NULL              0x00000001UL
#define CKF_HKDF_SALT_DATA              0x00000002UL
#define CKF_HKDF_SALT_KEY               0x00000000UL
#define CKP_ML_DSA_44                   0x00000001UL
#define CKP_ML_DSA_65                   0x00000002UL
#define CKP_ML_DSA_87                   0x00000003UL
#ifndef CKP_ML_KEM_512
#define CKP_ML_KEM_512                  0x00000001UL
#endif
#ifndef CKP_ML_KEM_768
#define CKP_ML_KEM_768                  0x00000002UL
#endif
#ifndef CKP_ML_KEM_1024
#define CKP_ML_KEM_1024                 0x00000003UL
#endif
#ifndef CKP_SLH_DSA_SHA2_128S
#define CKP_SLH_DSA_SHA2_128S           0x00000001UL
#endif
#ifndef CKP_SLH_DSA_SHAKE_128S
#define CKP_SLH_DSA_SHAKE_128S          0x00000002UL
#endif
#ifndef CKP_SLH_DSA_SHA2_128F
#define CKP_SLH_DSA_SHA2_128F           0x00000003UL
#endif
#ifndef CKP_SLH_DSA_SHAKE_128F
#define CKP_SLH_DSA_SHAKE_128F          0x00000004UL
#endif
#ifndef CKP_SLH_DSA_SHA2_192S
#define CKP_SLH_DSA_SHA2_192S           0x00000005UL
#endif
#ifndef CKP_SLH_DSA_SHAKE_192S
#define CKP_SLH_DSA_SHAKE_192S          0x00000006UL
#endif
#ifndef CKP_SLH_DSA_SHA2_192F
#define CKP_SLH_DSA_SHA2_192F           0x00000007UL
#endif
#ifndef CKP_SLH_DSA_SHAKE_192F
#define CKP_SLH_DSA_SHAKE_192F          0x00000008UL
#endif
#ifndef CKP_SLH_DSA_SHA2_256S
#define CKP_SLH_DSA_SHA2_256S           0x00000009UL
#endif
#ifndef CKP_SLH_DSA_SHAKE_256S
#define CKP_SLH_DSA_SHAKE_256S          0x0000000AUL
#endif
#ifndef CKP_SLH_DSA_SHA2_256F
#define CKP_SLH_DSA_SHA2_256F           0x0000000BUL
#endif
#ifndef CKP_SLH_DSA_SHAKE_256F
#define CKP_SLH_DSA_SHAKE_256F          0x0000000CUL
#endif
#ifndef CKP_FALCON_512
#define CKP_FALCON_512                  (0x80000000UL|0x00000102UL)
#endif
#ifndef CKP_FALCON_1024
#define CKP_FALCON_1024                 (0x80000000UL|0x00000103UL)
#endif

/* 错误码 */
#define CKR_OK                          0x00000000UL
#define CKR_CANCEL                      0x00000001UL
#define CKR_HOST_MEMORY                 0x00000002UL
#define CKR_SLOT_ID_INVALID             0x00000003UL
#define CKR_GENERAL_ERROR               0x00000005UL
#define CKR_FUNCTION_FAILED             0x00000006UL
#define CKR_ARGUMENTS_BAD               0x00000007UL
#define CKR_NO_EVENT                    0x00000008UL
#define CKR_CANT_LOCK                   0x0000000AUL
#define CKR_ATTRIBUTE_READ_ONLY         0x00000010UL
#define CKR_ATTRIBUTE_SENSITIVE         0x00000011UL
#define CKR_ATTRIBUTE_TYPE_INVALID      0x00000012UL
#define CKR_ATTRIBUTE_VALUE_INVALID     0x00000013UL
#define CKR_ACTION_PROHIBITED           0x0000001BUL
#define CKR_DATA_INVALID                0x00000020UL
#define CKR_DATA_LEN_RANGE              0x00000021UL
#define CKR_DEVICE_ERROR                0x00000030UL
#define CKR_DEVICE_MEMORY               0x00000031UL
#define CKR_DEVICE_REMOVED              0x00000032UL
#define CKR_ENCRYPTED_DATA_INVALID      0x00000040UL
#define CKR_ENCRYPTED_DATA_LEN_RANGE    0x00000041UL
#define CKR_FUNCTION_CANCELED           0x00000050UL
#define CKR_FUNCTION_NOT_PARALLEL       0x00000051UL
#define CKR_FUNCTION_NOT_SUPPORTED      0x00000054UL
#define CKR_KEY_HANDLE_INVALID          0x00000060UL
#define CKR_KEY_SIZE_RANGE              0x00000062UL
#define CKR_KEY_TYPE_INCONSISTENT       0x00000063UL
#define CKR_KEY_NOT_NEEDED              0x00000064UL
#define CKR_KEY_CHANGED                 0x00000065UL
#define CKR_KEY_NEEDED                  0x00000066UL
#define CKR_KEY_INDIGESTIBLE            0x00000067UL
#define CKR_KEY_FUNCTION_NOT_PERMITTED  0x00000068UL
#define CKR_KEY_NOT_WRAPPABLE           0x00000069UL
#define CKR_KEY_UNEXTRACTABLE           0x0000006AUL
#define CKR_MECHANISM_INVALID           0x00000070UL
#define CKR_MECHANISM_PARAM_INVALID     0x00000071UL
#define CKR_OBJECT_HANDLE_INVALID       0x00000082UL
#define CKR_OPERATION_ACTIVE            0x00000090UL
#define CKR_OPERATION_NOT_INITIALIZED   0x00000091UL
#define CKR_PIN_INCORRECT               0x000000A0UL
#define CKR_PIN_INVALID                 0x000000A1UL
#define CKR_PIN_LEN_RANGE               0x000000A2UL
#define CKR_PIN_EXPIRED                 0x000000A3UL
#define CKR_PIN_LOCKED                  0x000000A4UL
#define CKR_SESSION_CLOSED              0x000000B0UL
#define CKR_SESSION_COUNT               0x000000B1UL
#define CKR_SESSION_HANDLE_INVALID      0x000000B3UL
#define CKR_SESSION_PARALLEL_NOT_SUPPORTED 0x000000B4UL
#define CKR_SESSION_READ_ONLY           0x000000B5UL
#define CKR_SESSION_EXISTS              0x000000B6UL
#define CKR_SESSION_READ_ONLY_EXISTS    0x000000B7UL
#define CKR_SESSION_READ_WRITE_SO_EXISTS 0x000000B8UL
#define CKR_SIGNATURE_INVALID           0x000000C0UL
#define CKR_SIGNATURE_LEN_RANGE         0x000000C1UL
#define CKR_TEMPLATE_INCOMPLETE         0x000000D0UL
#define CKR_TEMPLATE_INCONSISTENT       0x000000D1UL
#define CKR_TOKEN_NOT_PRESENT           0x000000E0UL
#define CKR_TOKEN_NOT_RECOGNIZED        0x000000E1UL
#define CKR_TOKEN_WRITE_PROTECTED       0x000000E2UL
#define CKR_UNWRAPPING_KEY_HANDLE_INVALID 0x000000F0UL
#define CKR_UNWRAPPING_KEY_SIZE_RANGE   0x000000F1UL
#define CKR_UNWRAPPING_KEY_TYPE_INCONSISTENT 0x000000F2UL
#define CKR_USER_ALREADY_LOGGED_IN      0x00000100UL
#define CKR_USER_NOT_LOGGED_IN          0x00000101UL
#define CKR_USER_PIN_NOT_INITIALIZED    0x00000102UL
#define CKR_USER_TYPE_INVALID           0x00000103UL
#define CKR_USER_ANOTHER_ALREADY_LOGGED_IN 0x00000104UL
#define CKR_USER_TOO_MANY_TYPES         0x00000105UL
#define CKR_WRAPPED_KEY_INVALID         0x00000110UL
#define CKR_WRAPPED_KEY_LEN_RANGE       0x00000112UL
#define CKR_WRAPPING_KEY_HANDLE_INVALID 0x00000113UL
#define CKR_WRAPPING_KEY_SIZE_RANGE     0x00000114UL
#define CKR_WRAPPING_KEY_TYPE_INCONSISTENT 0x00000115UL
#define CKR_RANDOM_SEED_NOT_SUPPORTED   0x00000120UL
#define CKR_RANDOM_NO_RNG               0x00000121UL
#define CKR_BUFFER_TOO_SMALL            0x00000150UL
#define CKR_CRYPTOKI_NOT_INITIALIZED    0x00000190UL
#define CKR_CRYPTOKI_ALREADY_INITIALIZED 0x00000191UL
#define CKR_MUTEX_BAD                   0x000001A0UL
#define CKR_MUTEX_NOT_LOCKED            0x000001A1UL
#define CKR_FUNCTION_REJECTED           0x00000200UL
#define CKR_VENDOR_DEFINED              0x80000000UL

struct CK_FUNCTION_LIST;
typedef struct CK_FUNCTION_LIST CK_FUNCTION_LIST;
typedef CK_FUNCTION_LIST *CK_FUNCTION_LIST_PTR;
typedef CK_FUNCTION_LIST_PTR *CK_FUNCTION_LIST_PTR_PTR;
typedef CK_RV (*CK_C_GetFunctionList)(CK_FUNCTION_LIST_PTR_PTR ppFunctionList);

struct CK_FUNCTION_LIST
{
    CK_VERSION version;
    CK_RV (*C_Initialize)(CK_VOID_PTR pInitArgs);
    CK_RV (*C_Finalize)(CK_VOID_PTR pReserved);
    CK_RV (*C_GetInfo)(CK_INFO_PTR pInfo);
    CK_RV (*C_GetFunctionList)(CK_FUNCTION_LIST_PTR_PTR ppFunctionList);
    CK_RV (*C_GetSlotList)(CK_BBOOL tokenPresent,CK_SLOT_ID_PTR pSlotList,CK_ULONG_PTR pulCount);
    CK_RV (*C_GetSlotInfo)(CK_SLOT_ID slotID,CK_SLOT_INFO_PTR pInfo);
    CK_RV (*C_GetTokenInfo)(CK_SLOT_ID slotID,CK_TOKEN_INFO_PTR pInfo);
    CK_RV (*C_GetMechanismList)(CK_SLOT_ID slotID,CK_MECHANISM_TYPE_PTR pMechanismList,CK_ULONG_PTR pulCount);
    CK_RV (*C_GetMechanismInfo)(CK_SLOT_ID slotID,CK_MECHANISM_TYPE type,CK_MECHANISM_INFO_PTR pInfo);
    CK_RV (*C_InitToken)(CK_SLOT_ID slotID,CK_UTF8CHAR_PTR pPin,CK_ULONG ulPinLen,CK_UTF8CHAR_PTR pLabel);
    CK_RV (*C_InitPIN)(CK_SESSION_HANDLE hSession,CK_UTF8CHAR_PTR pPin,CK_ULONG ulPinLen);
    CK_RV (*C_SetPIN)(CK_SESSION_HANDLE hSession,CK_UTF8CHAR_PTR pOldPin,CK_ULONG ulOldLen,CK_UTF8CHAR_PTR pNewPin,CK_ULONG ulNewLen);
    CK_RV (*C_OpenSession)(CK_SLOT_ID slotID,CK_FLAGS flags,CK_VOID_PTR pApplication,CK_NOTIFY Notify,CK_SESSION_HANDLE_PTR phSession);
    CK_RV (*C_CloseSession)(CK_SESSION_HANDLE hSession);
    CK_RV (*C_CloseAllSessions)(CK_SLOT_ID slotID);
    CK_RV (*C_GetSessionInfo)(CK_SESSION_HANDLE hSession,CK_SESSION_INFO_PTR pInfo);
    CK_RV (*C_GetOperationState)(CK_SESSION_HANDLE hSession,CK_BYTE_PTR pOperationState,CK_ULONG_PTR pulOperationStateLen);
    CK_RV (*C_SetOperationState)(CK_SESSION_HANDLE hSession,CK_BYTE_PTR pOperationState,CK_ULONG ulOperationStateLen,CK_OBJECT_HANDLE hEncryptionKey,CK_OBJECT_HANDLE hAuthenticationKey);
    CK_RV (*C_Login)(CK_SESSION_HANDLE hSession,CK_USER_TYPE userType,CK_UTF8CHAR_PTR pPin,CK_ULONG ulPinLen);
    CK_RV (*C_Logout)(CK_SESSION_HANDLE hSession);
    CK_RV (*C_CreateObject)(CK_SESSION_HANDLE hSession,CK_ATTRIBUTE_PTR pTemplate,CK_ULONG ulCount,CK_OBJECT_HANDLE_PTR phObject);
    CK_RV (*C_CopyObject)(CK_SESSION_HANDLE hSession,CK_OBJECT_HANDLE hObject,CK_ATTRIBUTE_PTR pTemplate,CK_ULONG ulCount,CK_OBJECT_HANDLE_PTR phNewObject);
    CK_RV (*C_DestroyObject)(CK_SESSION_HANDLE hSession,CK_OBJECT_HANDLE hObject);
    CK_RV (*C_GetObjectSize)(CK_SESSION_HANDLE hSession,CK_OBJECT_HANDLE hObject,CK_ULONG_PTR pulSize);
    CK_RV (*C_GetAttributeValue)(CK_SESSION_HANDLE hSession,CK_OBJECT_HANDLE hObject,CK_ATTRIBUTE_PTR pTemplate,CK_ULONG ulCount);
    CK_RV (*C_SetAttributeValue)(CK_SESSION_HANDLE hSession,CK_OBJECT_HANDLE hObject,CK_ATTRIBUTE_PTR pTemplate,CK_ULONG ulCount);
    CK_RV (*C_FindObjectsInit)(CK_SESSION_HANDLE hSession,CK_ATTRIBUTE_PTR pTemplate,CK_ULONG ulCount);
    CK_RV (*C_FindObjects)(CK_SESSION_HANDLE hSession,CK_OBJECT_HANDLE_PTR phObject,CK_ULONG ulMaxObjectCount,CK_ULONG_PTR pulObjectCount);
    CK_RV (*C_FindObjectsFinal)(CK_SESSION_HANDLE hSession);
    CK_RV (*C_EncryptInit)(CK_SESSION_HANDLE hSession,CK_MECHANISM_PTR pMechanism,CK_OBJECT_HANDLE hKey);
    CK_RV (*C_Encrypt)(CK_SESSION_HANDLE hSession,CK_BYTE_PTR pData,CK_ULONG ulDataLen,CK_BYTE_PTR pEncryptedData,CK_ULONG_PTR pulEncryptedDataLen);
    CK_RV (*C_EncryptUpdate)(CK_SESSION_HANDLE hSession,CK_BYTE_PTR pPart,CK_ULONG ulPartLen,CK_BYTE_PTR pEncryptedPart,CK_ULONG_PTR pulEncryptedPartLen);
    CK_RV (*C_EncryptFinal)(CK_SESSION_HANDLE hSession,CK_BYTE_PTR pLastEncryptedPart,CK_ULONG_PTR pulLastEncryptedPartLen);
    CK_RV (*C_DecryptInit)(CK_SESSION_HANDLE hSession,CK_MECHANISM_PTR pMechanism,CK_OBJECT_HANDLE hKey);
    CK_RV (*C_Decrypt)(CK_SESSION_HANDLE hSession,CK_BYTE_PTR pEncryptedData,CK_ULONG ulEncryptedDataLen,CK_BYTE_PTR pData,CK_ULONG_PTR pulDataLen);
    CK_RV (*C_DecryptUpdate)(CK_SESSION_HANDLE hSession,CK_BYTE_PTR pEncryptedPart,CK_ULONG ulEncryptedPartLen,CK_BYTE_PTR pPart,CK_ULONG_PTR pulPartLen);
    CK_RV (*C_DecryptFinal)(CK_SESSION_HANDLE hSession,CK_BYTE_PTR pLastPart,CK_ULONG_PTR pulLastPartLen);
    CK_RV (*C_DigestInit)(CK_SESSION_HANDLE hSession,CK_MECHANISM_PTR pMechanism);
    CK_RV (*C_Digest)(CK_SESSION_HANDLE hSession,CK_BYTE_PTR pData,CK_ULONG ulDataLen,CK_BYTE_PTR pDigest,CK_ULONG_PTR pulDigestLen);
    CK_RV (*C_DigestUpdate)(CK_SESSION_HANDLE hSession,CK_BYTE_PTR pPart,CK_ULONG ulPartLen);
    CK_RV (*C_DigestKey)(CK_SESSION_HANDLE hSession,CK_OBJECT_HANDLE hKey);
    CK_RV (*C_DigestFinal)(CK_SESSION_HANDLE hSession,CK_BYTE_PTR pDigest,CK_ULONG_PTR pulDigestLen);
    CK_RV (*C_SignInit)(CK_SESSION_HANDLE hSession,CK_MECHANISM_PTR pMechanism,CK_OBJECT_HANDLE hKey);
    CK_RV (*C_Sign)(CK_SESSION_HANDLE hSession,CK_BYTE_PTR pData,CK_ULONG ulDataLen,CK_BYTE_PTR pSignature,CK_ULONG_PTR pulSignatureLen);
    CK_RV (*C_SignUpdate)(CK_SESSION_HANDLE hSession,CK_BYTE_PTR pPart,CK_ULONG ulPartLen);
    CK_RV (*C_SignFinal)(CK_SESSION_HANDLE hSession,CK_BYTE_PTR pSignature,CK_ULONG_PTR pulSignatureLen);
    CK_RV (*C_SignRecoverInit)(CK_SESSION_HANDLE hSession,CK_MECHANISM_PTR pMechanism,CK_OBJECT_HANDLE hKey);
    CK_RV (*C_SignRecover)(CK_SESSION_HANDLE hSession,CK_BYTE_PTR pData,CK_ULONG ulDataLen,CK_BYTE_PTR pSignature,CK_ULONG_PTR pulSignatureLen);
    CK_RV (*C_VerifyInit)(CK_SESSION_HANDLE hSession,CK_MECHANISM_PTR pMechanism,CK_OBJECT_HANDLE hKey);
    CK_RV (*C_Verify)(CK_SESSION_HANDLE hSession,CK_BYTE_PTR pData,CK_ULONG ulDataLen,CK_BYTE_PTR pSignature,CK_ULONG ulSignatureLen);
    CK_RV (*C_VerifyUpdate)(CK_SESSION_HANDLE hSession,CK_BYTE_PTR pPart,CK_ULONG ulPartLen);
    CK_RV (*C_VerifyFinal)(CK_SESSION_HANDLE hSession,CK_BYTE_PTR pSignature,CK_ULONG ulSignatureLen);
    CK_RV (*C_VerifyRecoverInit)(CK_SESSION_HANDLE hSession,CK_MECHANISM_PTR pMechanism,CK_OBJECT_HANDLE hKey);
    CK_RV (*C_VerifyRecover)(CK_SESSION_HANDLE hSession,CK_BYTE_PTR pSignature,CK_ULONG ulSignatureLen,CK_BYTE_PTR pData,CK_ULONG_PTR pulDataLen);
    CK_RV (*C_DigestEncryptUpdate)(CK_SESSION_HANDLE hSession,CK_BYTE_PTR pPart,CK_ULONG ulPartLen,CK_BYTE_PTR pEncryptedPart,CK_ULONG_PTR pulEncryptedPartLen);
    CK_RV (*C_DecryptDigestUpdate)(CK_SESSION_HANDLE hSession,CK_BYTE_PTR pEncryptedPart,CK_ULONG ulEncryptedPartLen,CK_BYTE_PTR pPart,CK_ULONG_PTR pulPartLen);
    CK_RV (*C_SignEncryptUpdate)(CK_SESSION_HANDLE hSession,CK_BYTE_PTR pPart,CK_ULONG ulPartLen,CK_BYTE_PTR pEncryptedPart,CK_ULONG_PTR pulEncryptedPartLen);
    CK_RV (*C_DecryptVerifyUpdate)(CK_SESSION_HANDLE hSession,CK_BYTE_PTR pEncryptedPart,CK_ULONG ulEncryptedPartLen,CK_BYTE_PTR pPart,CK_ULONG_PTR pulPartLen);
    CK_RV (*C_GenerateKey)(CK_SESSION_HANDLE hSession,CK_MECHANISM_PTR pMechanism,CK_ATTRIBUTE_PTR pTemplate,CK_ULONG ulCount,CK_OBJECT_HANDLE_PTR phKey);
    CK_RV (*C_GenerateKeyPair)(CK_SESSION_HANDLE hSession,CK_MECHANISM_PTR pMechanism,CK_ATTRIBUTE_PTR pPublicKeyTemplate,CK_ULONG ulPublicKeyAttributeCount,CK_ATTRIBUTE_PTR pPrivateKeyTemplate,CK_ULONG ulPrivateKeyAttributeCount,CK_OBJECT_HANDLE_PTR phPublicKey,CK_OBJECT_HANDLE_PTR phPrivateKey);
    CK_RV (*C_WrapKey)(CK_SESSION_HANDLE hSession,CK_MECHANISM_PTR pMechanism,CK_OBJECT_HANDLE hWrappingKey,CK_OBJECT_HANDLE hKey,CK_BYTE_PTR pWrappedKey,CK_ULONG_PTR pulWrappedKeyLen);
    CK_RV (*C_UnwrapKey)(CK_SESSION_HANDLE hSession,CK_MECHANISM_PTR pMechanism,CK_OBJECT_HANDLE hUnwrappingKey,CK_BYTE_PTR pWrappedKey,CK_ULONG ulWrappedKeyLen,CK_ATTRIBUTE_PTR pTemplate,CK_ULONG ulAttributeCount,CK_OBJECT_HANDLE_PTR phKey);
    CK_RV (*C_DeriveKey)(CK_SESSION_HANDLE hSession,CK_MECHANISM_PTR pMechanism,CK_OBJECT_HANDLE hBaseKey,CK_ATTRIBUTE_PTR pTemplate,CK_ULONG ulAttributeCount,CK_OBJECT_HANDLE_PTR phKey);
    CK_RV (*C_SeedRandom)(CK_SESSION_HANDLE hSession,CK_BYTE_PTR pSeed,CK_ULONG ulSeedLen);
    CK_RV (*C_GenerateRandom)(CK_SESSION_HANDLE hSession,CK_BYTE_PTR RandomData,CK_ULONG ulRandomLen);
    CK_RV (*C_GetFunctionStatus)(CK_SESSION_HANDLE hSession);
    CK_RV (*C_CancelFunction)(CK_SESSION_HANDLE hSession);
    CK_RV (*C_WaitForSlotEvent)(CK_FLAGS flags,CK_SLOT_ID_PTR pSlot,CK_VOID_PTR pReserved);
};

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __HHSM_PKCS11_ABI_H__
