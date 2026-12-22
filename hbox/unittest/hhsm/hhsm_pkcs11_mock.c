/***************************************************************
 * Name:      hhsm_pkcs11_mock.c
 * Purpose:   实现测试用mock PKCS#11模块
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-21
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hhsm_pkcs11_mock.h"
#include "string.h"
#include "stdbool.h"

#define MOCK_MAX_SLOTS          (4U)
#define MOCK_MAX_SESSIONS       (16U)
#define MOCK_MAX_OBJECTS        (128U)
#define MOCK_MAX_MECHS          (96U)
#define MOCK_PIN_MAX            (128U)

#if defined(_WIN32)
#define HHSM_PKCS11_MOCK_EXPORT __declspec(dllexport)
#elif defined(__GNUC__) || defined(__clang__)
#define HHSM_PKCS11_MOCK_EXPORT __attribute__((visibility("default")))
#else
#define HHSM_PKCS11_MOCK_EXPORT
#endif

typedef struct mock_slot
{
    bool token_present;
    bool initialized;
    bool user_pin_initialized;
    bool user_pin_locked;
    bool so_pin_locked;
    uint32_t user_pin_failures;
    uint32_t so_pin_failures;
    char label[33];
    char so_pin[MOCK_PIN_MAX];
    CK_ULONG so_pin_len;
    char user_pin[MOCK_PIN_MAX];
    CK_ULONG user_pin_len;
} mock_slot_t;

typedef struct mock_object_binding
{
    bool in_use;
    CK_SESSION_HANDLE session_handle;
    CK_OBJECT_HANDLE handle;
} mock_object_binding_t;

typedef struct mock_object
{
    bool in_use;
    CK_SLOT_ID slot;
    CK_OBJECT_HANDLE handle;
    mock_object_binding_t bindings[MOCK_MAX_SESSIONS];
    CK_OBJECT_CLASS cls;
    CK_KEY_TYPE key_type;
    bool token_object;
    bool private_object;
    CK_BYTE label[64];
    CK_ULONG label_len;
    CK_BYTE id[64];
    CK_ULONG id_len;
    CK_BBOOL sensitive;
    CK_BBOOL extractable;
    CK_BBOOL never_extractable;
    CK_BBOOL modifiable;
    CK_BBOOL copyable;
    CK_BBOOL destroyable;
    CK_BBOOL trusted;
    CK_BBOOL can_sign;
    CK_BBOOL can_verify;
    CK_BBOOL can_encrypt;
    CK_BBOOL can_decrypt;
    CK_BBOOL can_wrap;
    CK_BBOOL can_unwrap;
    CK_BBOOL can_derive;
    CK_BYTE value[1024];
    CK_ULONG value_len;
    CK_ULONG value_len_attr;
    CK_BYTE modulus[512];
    CK_ULONG modulus_len;
    CK_BYTE public_exponent[64];
    CK_ULONG public_exponent_len;
    CK_BYTE private_exponent[512];
    CK_ULONG private_exponent_len;
    CK_BYTE prime_1[256];
    CK_ULONG prime_1_len;
    CK_BYTE prime_2[256];
    CK_ULONG prime_2_len;
    CK_BYTE exponent_1[256];
    CK_ULONG exponent_1_len;
    CK_BYTE exponent_2[256];
    CK_ULONG exponent_2_len;
    CK_BYTE coefficient[256];
    CK_ULONG coefficient_len;
    CK_BYTE ec_params[64];
    CK_ULONG ec_params_len;
    CK_BYTE ec_point[512];
    CK_ULONG ec_point_len;
    CK_ULONG parameter_set;
    CK_ULONG hss_levels;
    CK_ULONG hss_lms_type;
    CK_ULONG hss_lmots_type;
} mock_object_t;

typedef struct mock_session
{
    bool in_use;
    bool invalid;
    CK_SESSION_HANDLE handle;
    CK_SLOT_ID slot;
    CK_FLAGS flags;
    uint32_t active_op;
    CK_MECHANISM_TYPE active_mech;
    CK_OBJECT_HANDLE active_key;
    uint64_t hash_state;
    uint64_t stream_state;
    size_t total_len;
    size_t block_size;
    bool block_aligned_required;
    bool find_active;
    bool filter_class;
    CK_OBJECT_CLASS filter_class_value;
    bool filter_label_set;
    CK_BYTE filter_label[64];
    CK_ULONG filter_label_length;
    bool filter_id;
    CK_BYTE filter_id_value[64];
    CK_ULONG filter_id_length;
    size_t find_next;
} mock_session_t;

typedef struct mock_mechanism_entry
{
    CK_MECHANISM_TYPE mechanism;
    bool enabled;
} mock_mechanism_entry_t;

typedef struct mock_state
{
    bool ready;
    bool initialized;
    CK_BYTE version_major;
    CK_BYTE version_minor;
    bool token_present;
    uint32_t login_role;
    uint32_t fault_mask;
    CK_RV next_error;
    CK_ULONG total_calls;
    CK_ULONG finalize_calls;
    uint64_t counter;
    CK_SESSION_HANDLE next_session_handle;
    CK_OBJECT_HANDLE next_object_handle;
    mock_slot_t slots[MOCK_MAX_SLOTS];
    mock_session_t sessions[MOCK_MAX_SESSIONS];
    mock_object_t objects[MOCK_MAX_OBJECTS];
    mock_mechanism_entry_t mechanisms[MOCK_MAX_MECHS];
    size_t mechanism_count;
    hhsm_pkcs11_mock_trace_t trace;
} mock_state_t;

static mock_state_t g_mock;
static CK_FUNCTION_LIST g_function_list;

static void mock_reset_state(void);
static void mock_ensure(void);
static CK_RV mock_begin(void);
static CK_RV mock_take_next_error(void);

#define MOCK_MECH(mech) { (mech), true }

static void mock_init_mechanisms(void)
{
    static const mock_mechanism_entry_t defaults[]=
    {
        MOCK_MECH(CKM_RSA_PKCS_KEY_PAIR_GEN),
        MOCK_MECH(CKM_RSA_PKCS),
        MOCK_MECH(CKM_MD5_RSA_PKCS),
        MOCK_MECH(CKM_SHA1_RSA_PKCS),
        MOCK_MECH(CKM_SHA224_RSA_PKCS),
        MOCK_MECH(CKM_SHA256_RSA_PKCS),
        MOCK_MECH(CKM_SHA384_RSA_PKCS),
        MOCK_MECH(CKM_SHA512_RSA_PKCS),
        MOCK_MECH(CKM_RSA_PKCS_OAEP),
        MOCK_MECH(CKM_RSA_PKCS_PSS),
        MOCK_MECH(CKM_SHA1_RSA_PKCS_PSS),
        MOCK_MECH(CKM_SHA224_RSA_PKCS_PSS),
        MOCK_MECH(CKM_SHA256_RSA_PKCS_PSS),
        MOCK_MECH(CKM_SHA384_RSA_PKCS_PSS),
        MOCK_MECH(CKM_SHA512_RSA_PKCS_PSS),
        MOCK_MECH(CKM_EC_KEY_PAIR_GEN),
        MOCK_MECH(CKM_ECDSA),
        MOCK_MECH(CKM_ECDH1_DERIVE),
        MOCK_MECH(CKM_EC_EDWARDS_KEY_PAIR_GEN),
        MOCK_MECH(CKM_EC_MONTGOMERY_KEY_PAIR_GEN),
        MOCK_MECH(CKM_EDDSA),
        MOCK_MECH(CKM_AES_KEY_GEN),
        MOCK_MECH(CKM_AES_ECB),
        MOCK_MECH(CKM_AES_CBC),
        MOCK_MECH(CKM_AES_CTR),
        MOCK_MECH(CKM_AES_GCM),
        MOCK_MECH(CKM_AES_CCM),
        MOCK_MECH(CKM_AES_OCB),
        MOCK_MECH(CKM_CHACHA20_POLY1305),
        MOCK_MECH(CKM_AES_CTS),
        MOCK_MECH(CKM_AES_CMAC),
        MOCK_MECH(CKM_AES_GMAC),
        MOCK_MECH(CKM_AES_KEY_WRAP),
        MOCK_MECH(CKM_AES_KEY_WRAP_PAD),
        MOCK_MECH(CKM_DES_KEY_GEN),
        MOCK_MECH(CKM_DES_ECB),
        MOCK_MECH(CKM_DES_CBC),
        MOCK_MECH(CKM_DES3_KEY_GEN),
        MOCK_MECH(CKM_DES3_ECB),
        MOCK_MECH(CKM_DES3_CBC),
        MOCK_MECH(CKM_SM4_KEY_GEN),
        MOCK_MECH(CKM_SM4_ECB),
        MOCK_MECH(CKM_SM4_CBC),
        MOCK_MECH(CKM_SM4_GCM),
        MOCK_MECH(CKM_GENERIC_SECRET_KEY_GEN),
        MOCK_MECH(CKM_MD5),
        MOCK_MECH(CKM_SHA_1),
        MOCK_MECH(CKM_SHA224),
        MOCK_MECH(CKM_SHA256),
        MOCK_MECH(CKM_SHA384),
        MOCK_MECH(CKM_SHA512),
        MOCK_MECH(CKM_SHA3_256),
        MOCK_MECH(CKM_SHA3_384),
        MOCK_MECH(CKM_SHA3_512),
        MOCK_MECH(CKM_SM3),
        MOCK_MECH(CKM_MD5_HMAC),
        MOCK_MECH(CKM_SHA_1_HMAC),
        MOCK_MECH(CKM_SHA224_HMAC),
        MOCK_MECH(CKM_SHA256_HMAC),
        MOCK_MECH(CKM_SHA384_HMAC),
        MOCK_MECH(CKM_SHA512_HMAC),
        MOCK_MECH(CKM_SHA3_256_HMAC),
        MOCK_MECH(CKM_SHA3_384_HMAC),
        MOCK_MECH(CKM_SHA3_512_HMAC),
        MOCK_MECH(CKM_SM3_HMAC),
        MOCK_MECH(CKM_HKDF_DERIVE),
        MOCK_MECH(CKM_ML_DSA_KEY_PAIR_GEN),
        MOCK_MECH(CKM_ML_DSA),
        MOCK_MECH(CKM_ML_KEM_KEY_PAIR_GEN),
        MOCK_MECH(CKM_ML_KEM),
        MOCK_MECH(CKM_SLH_DSA_KEY_PAIR_GEN),
        MOCK_MECH(CKM_SLH_DSA)
    };
    g_mock.mechanism_count=sizeof(defaults)/sizeof(defaults[0]);
    memcpy(g_mock.mechanisms,defaults,sizeof(defaults));
}

static void mock_reset_state(void)
{
    memset(&g_mock,0,sizeof(g_mock));
    g_mock.ready=true;
    g_mock.version_major=2U;
    g_mock.version_minor=40U;
    g_mock.token_present=true;
    g_mock.next_session_handle=1U;
    g_mock.next_object_handle=1U;
    mock_init_mechanisms();
    for(size_t i=0;i<MOCK_MAX_SLOTS;i++)
    {
        g_mock.slots[i].token_present=true;
        g_mock.slots[i].initialized=false;
        memcpy(g_mock.slots[i].so_pin,"123456",6U);
        g_mock.slots[i].so_pin_len=6U;
        memcpy(g_mock.slots[i].user_pin,"1234",4U);
        g_mock.slots[i].user_pin_len=4U;
    }
    g_mock.slots[0].initialized=true;
    g_mock.slots[0].user_pin_initialized=true;
    memcpy(g_mock.slots[0].label,"MockHSM",8U);
    /* slot1默认未初始化，供token_init测试。 */
}

static void mock_ensure(void)
{
    if(!g_mock.ready)
    {
        mock_reset_state();
    }
}

static CK_RV mock_take_next_error(void)
{
    if(g_mock.next_error!=CKR_OK)
    {
        CK_RV rv=g_mock.next_error;
        g_mock.next_error=CKR_OK;
        return rv;
    }
    return CKR_OK;
}

static CK_RV mock_begin(void)
{
    mock_ensure();
    g_mock.total_calls++;
    CK_RV rv=mock_take_next_error();
    if(rv!=CKR_OK) return rv;
    if(!g_mock.initialized) return CKR_CRYPTOKI_NOT_INITIALIZED;
    return CKR_OK;
}

static bool mock_fault(uint32_t bit)
{
    return (g_mock.fault_mask&bit)!=0U;
}

/* ------------------------------------------------------------------------- */
/* 基础哈希/伪随机                                                            */
/* ------------------------------------------------------------------------- */

static uint64_t mock_mix(uint64_t state,const uint8_t *data,size_t length)
{
    state^=0x9E3779B97F4A7C15ULL;
    for(size_t i=0;i<length;i++)
    {
        state^=(uint64_t)data[i]+0x9E3779B97F4A7C15ULL+(state<<6U)+(state>>2U);
        state*=0xBF58476D1CE4E5B9ULL;
        state^=state>>27U;
    }
    state^=(uint64_t)length;
    state*=0x94D049BB133111EBULL;
    state^=state>>31U;
    return state;
}

static uint64_t mock_next_random(uint64_t *state)
{
    uint64_t x=*state;
    x^=x>>12U;
    x^=x<<25U;
    x^=x>>27U;
    *state=x;
    return x*2685821657736338717ULL;
}

static void mock_expand(uint64_t seed,uint8_t *output,size_t length)
{
    uint64_t state=mock_mix(seed,(const uint8_t *)"MOCKS",5U);
    for(size_t i=0;i<length;i++)
    {
        if((i%8U)==0U) state=mock_next_random(&state);
        output[i]=(uint8_t)((state>>(8U*(i%8U)))&0xFFU);
    }
}

static uint64_t mock_hash_step(uint64_t state,const uint8_t *data,size_t length)
{
    for(size_t i=0;i<length;i++)
    {
        state^=(uint64_t)data[i];
        state*=0x100000001B3ULL;
        state^=state>>29U;
    }
    return state;
}

static size_t mock_hash_length_for_mech(CK_MECHANISM_TYPE mech)
{
    switch(mech)
    {
    case CKM_MD5: case CKM_MD5_HMAC: return 16U;
    case CKM_SHA_1: case CKM_SHA_1_HMAC: return 20U;
    case CKM_SHA224: case CKM_SHA224_HMAC: return 28U;
    case CKM_SHA256: case CKM_SHA256_HMAC: return 32U;
    case CKM_SHA384: case CKM_SHA384_HMAC: return 48U;
    case CKM_SHA512: case CKM_SHA512_HMAC: return 64U;
    case CKM_SHA3_256: case CKM_SHA3_256_HMAC: return 32U;
    case CKM_SHA3_384: case CKM_SHA3_384_HMAC: return 48U;
    case CKM_SHA3_512: case CKM_SHA3_512_HMAC: return 64U;
    case CKM_SM3: case CKM_SM3_HMAC: return 32U;
    case CKM_AES_CMAC: case CKM_AES_GMAC: return 16U;
    default: return 32U;
    }
}

static bool mock_is_digest_mech(CK_MECHANISM_TYPE mech)
{
    switch(mech)
    {
    case CKM_MD5: case CKM_SHA_1: case CKM_SHA224: case CKM_SHA256:
    case CKM_SHA384: case CKM_SHA512: case CKM_SHA3_256:
    case CKM_SHA3_384: case CKM_SHA3_512: case CKM_SM3:
        return true;
    default: return false;
    }
}

static bool mock_is_mac_mech(CK_MECHANISM_TYPE mech)
{
    switch(mech)
    {
    case CKM_MD5_HMAC: case CKM_SHA_1_HMAC: case CKM_SHA224_HMAC:
    case CKM_SHA256_HMAC: case CKM_SHA384_HMAC: case CKM_SHA512_HMAC:
    case CKM_SHA3_256_HMAC: case CKM_SHA3_384_HMAC: case CKM_SHA3_512_HMAC:
    case CKM_SM3_HMAC: case CKM_AES_CMAC: case CKM_AES_GMAC:
        return true;
    default: return false;
    }
}

static bool mock_is_pq_signature_mech(CK_MECHANISM_TYPE mech)
{
    return (mech==CKM_ML_DSA)||(mech==CKM_SLH_DSA)||(mech==CKM_FALCON);
}

static size_t mock_pq_signature_length(CK_MECHANISM_TYPE mech)
{
    if(mech==CKM_SLH_DSA) return 4096U;
    if(mech==CKM_FALCON) return 666U;
    return 2420U;
}

static bool mock_is_gcm_mech(CK_MECHANISM_TYPE mech)
{
    return (mech==CKM_AES_GCM)||(mech==CKM_SM4_GCM)||
           (mech==CKM_AES_OCB)||(mech==CKM_CHACHA20_POLY1305);
}

static bool mock_is_ccm_mech(CK_MECHANISM_TYPE mech)
{
    return (mech==CKM_AES_CCM);
}

static bool mock_is_symmetric_cipher(CK_MECHANISM_TYPE mech)
{
    switch(mech)
    {
    case CKM_AES_ECB: case CKM_AES_CBC: case CKM_AES_CTR:
    case CKM_AES_GCM: case CKM_AES_CCM: case CKM_AES_CTS:
    case CKM_AES_OCB: case CKM_CHACHA20_POLY1305:
    case CKM_AES_KEY_WRAP: case CKM_AES_KEY_WRAP_PAD:
    case CKM_DES_ECB: case CKM_DES_CBC:
    case CKM_DES3_ECB: case CKM_DES3_CBC:
    case CKM_SM4_ECB: case CKM_SM4_CBC: case CKM_SM4_GCM:
        return true;
    default: return false;
    }
}

static bool mock_is_rsa_sign_mech(CK_MECHANISM_TYPE mech,CK_MECHANISM_TYPE *out_base)
{
    CK_MECHANISM_TYPE base=CKM_RSA_PKCS;
    switch(mech)
    {
    case CKM_MD5_RSA_PKCS: case CKM_SHA1_RSA_PKCS: case CKM_SHA224_RSA_PKCS:
    case CKM_SHA256_RSA_PKCS: case CKM_SHA384_RSA_PKCS: case CKM_SHA512_RSA_PKCS:
        base=CKM_RSA_PKCS;
        break;
    case CKM_RSA_PKCS_PSS: case CKM_SHA1_RSA_PKCS_PSS: case CKM_SHA224_RSA_PKCS_PSS:
    case CKM_SHA256_RSA_PKCS_PSS: case CKM_SHA384_RSA_PKCS_PSS: case CKM_SHA512_RSA_PKCS_PSS:
        base=CKM_RSA_PKCS_PSS;
        break;
    default:
        return false;
    }
    if(out_base!=NULL) *out_base=base;
    return true;
}

static size_t mock_curve_bytes_from_params(const uint8_t *params,size_t length)
{
    static const uint8_t p256[]={0x06,0x08,0x2A,0x86,0x48,0xCE,0x3D,0x03,0x01,0x07};
    static const uint8_t p384[]={0x06,0x05,0x2B,0x81,0x04,0x00,0x22};
    static const uint8_t p521[]={0x06,0x05,0x2B,0x81,0x04,0x00,0x23};
    static const uint8_t k256[]={0x06,0x05,0x2B,0x81,0x04,0x00,0x0A};
    if((params==NULL) || (length==0U)) return 32U;
    if((length>=4U) && (params[length-4U]==0x03U) && (params[length-3U]==0x01U) &&
            (params[length-2U]==0x07U) && (params[length-1U]==0x07U)) return 32U;
    if((length==sizeof(p256)) && (memcmp(params,p256,length)==0)) return 32U;
    if((length==sizeof(p384)) && (memcmp(params,p384,length)==0)) return 48U;
    if((length==sizeof(p521)) && (memcmp(params,p521,length)==0)) return 66U;
    if((length==sizeof(k256)) && (memcmp(params,k256,length)==0)) return 32U;
    if((length>=3U) && (params[length-3U]==0x2B) && (params[length-2U]==0x81U) &&
            (params[length-1U]==0x04U)) return 48U;
    return 32U;
}

static bool mock_oid_is_p256(const uint8_t *params,size_t length)
{
    static const uint8_t p256[]={0x06,0x08,0x2A,0x86,0x48,0xCE,0x3D,0x03,0x01,0x07};
    return (length==sizeof(p256)) && (memcmp(params,p256,length)==0);
}

static bool mock_oid_is_ed448(const uint8_t *params,size_t length)
{
    return (length>=3U) && (params[length-3U]==0x2B) && (params[length-2U]==0x65U) &&
           (params[length-1U]==0x71U);
}

static bool mock_oid_is_x448(const uint8_t *params,size_t length)
{
    return (length>=3U) && (params[length-3U]==0x2B) && (params[length-2U]==0x65U) &&
           (params[length-1U]==0x6FU);
}

static void mock_der_wrap(const uint8_t *data,size_t length,uint8_t *out,CK_ULONG *out_len)
{
    if(length<128U)
    {
        out[0]=0x04U; out[1]=(uint8_t)length;
        memcpy(out+2U,data,length);
        *out_len=(CK_ULONG)(2U+length);
    }
    else
    {
        out[0]=0x04U; out[1]=0x81U; out[2]=(uint8_t)length;
        memcpy(out+3U,data,length);
        *out_len=(CK_ULONG)(3U+length);
    }
}

static const uint8_t *mock_der_unwrap(const uint8_t *data,size_t length,size_t *out_len)
{
    if((length>=2U) && (data[0]==0x04U))
    {
        if(data[1]<0x80U)
        {
            if((2U+data[1])<=length)
            {
                *out_len=data[1];
                return data+2U;
            }
        }
        else if((length>=3U) && (data[1]==0x81U))
        {
            if((3U+data[2])<=length)
            {
                *out_len=data[2];
                return data+3U;
            }
        }
    }
    *out_len=length;
    return data;
}

/* ------------------------------------------------------------------------- */
/* 对象/会话辅助                                                              */
/* ------------------------------------------------------------------------- */

static bool mock_mech_enabled(CK_MECHANISM_TYPE mech)
{
    for(size_t i=0;i<g_mock.mechanism_count;i++)
    {
        if(g_mock.mechanisms[i].mechanism==mech && g_mock.mechanisms[i].enabled)
        {
            return true;
        }
    }
    return false;
}

static mock_session_t *mock_find_session(CK_SESSION_HANDLE handle)
{
    for(size_t i=0;i<MOCK_MAX_SESSIONS;i++)
    {
        if(g_mock.sessions[i].in_use && g_mock.sessions[i].handle==handle)
        {
            return &g_mock.sessions[i];
        }
    }
    return NULL;
}

static CK_RV mock_get_session(CK_SESSION_HANDLE handle,mock_session_t **out_session)
{
    if(!g_mock.token_present)
    {
        return CKR_DEVICE_REMOVED;
    }
    mock_session_t *session=mock_find_session(handle);
    if(session==NULL) return CKR_SESSION_HANDLE_INVALID;
    if(session->invalid) return CKR_SESSION_HANDLE_INVALID;
    if(out_session!=NULL) *out_session=session;
    return CKR_OK;
}

static CK_RV mock_get_session_rw(CK_SESSION_HANDLE handle,mock_session_t **out_session)
{
    mock_session_t *session=NULL;
    CK_RV rv=mock_get_session(handle,&session);
    if(rv!=CKR_OK) return rv;
    if((session->flags&CKF_RW_SESSION)==0U) return CKR_SESSION_READ_ONLY;
    if(out_session!=NULL) *out_session=session;
    return CKR_OK;
}

static mock_object_t *mock_find_object_in_session(mock_session_t *session,CK_OBJECT_HANDLE handle)
{
    if(session==NULL) return NULL;
    for(size_t i=0;i<MOCK_MAX_OBJECTS;i++)
    {
        mock_object_t *object=&g_mock.objects[i];
        if(!object->in_use || object->slot!=session->slot) continue;
        for(size_t j=0;j<MOCK_MAX_SESSIONS;j++)
        {
            if(object->bindings[j].in_use &&
                    object->bindings[j].session_handle==session->handle &&
                    object->bindings[j].handle==handle)
            {
                return object;
            }
        }
    }
    return NULL;
}

static CK_OBJECT_HANDLE mock_bind_object_handle(mock_session_t *session,mock_object_t *object)
{
    if((session==NULL)||(object==NULL)) return CK_INVALID_HANDLE;
    for(size_t j=0;j<MOCK_MAX_SESSIONS;j++)
    {
        if(object->bindings[j].in_use &&
                object->bindings[j].session_handle==session->handle)
        {
            return object->bindings[j].handle;
        }
    }
    for(size_t j=0;j<MOCK_MAX_SESSIONS;j++)
    {
        if(!object->bindings[j].in_use)
        {
            CK_OBJECT_HANDLE handle=g_mock.next_object_handle++;
            if(handle==CK_INVALID_HANDLE) handle=g_mock.next_object_handle++;
            if(g_mock.next_object_handle==CK_INVALID_HANDLE) g_mock.next_object_handle=1U;
            object->bindings[j].in_use=true;
            object->bindings[j].session_handle=session->handle;
            object->bindings[j].handle=handle;
            return handle;
        }
    }
    return CK_INVALID_HANDLE;
}

static void mock_unbind_session_handles(CK_SESSION_HANDLE session_handle)
{
    for(size_t i=0;i<MOCK_MAX_OBJECTS;i++)
    {
        mock_object_t *object=&g_mock.objects[i];
        if(!object->in_use) continue;
        for(size_t j=0;j<MOCK_MAX_SESSIONS;j++)
        {
            if(object->bindings[j].in_use && object->bindings[j].session_handle==session_handle)
            {
                memset(&object->bindings[j],0,sizeof(object->bindings[j]));
            }
        }
    }
}

static CK_RV mock_check_object_access(mock_object_t *object,bool write_access)
{
    if(object==NULL) return CKR_OBJECT_HANDLE_INVALID;
    if(object->private_object && g_mock.login_role==0U)
    {
        return CKR_USER_NOT_LOGGED_IN;
    }
    if(write_access && (object->token_object || true))
    {
        if(g_mock.login_role==0U) return CKR_USER_NOT_LOGGED_IN;
    }
    return CKR_OK;
}

static CK_SESSION_HANDLE mock_alloc_session(CK_SLOT_ID slot,CK_FLAGS flags)
{
    for(size_t i=0;i<MOCK_MAX_SESSIONS;i++)
    {
        if(!g_mock.sessions[i].in_use)
        {
            memset(&g_mock.sessions[i],0,sizeof(g_mock.sessions[i]));
            g_mock.sessions[i].in_use=true;
            g_mock.sessions[i].slot=slot;
            g_mock.sessions[i].flags=flags;
            g_mock.sessions[i].handle=g_mock.next_session_handle++;
            if(g_mock.next_session_handle==CK_INVALID_HANDLE) g_mock.next_session_handle=1U;
            return g_mock.sessions[i].handle;
        }
    }
    return CK_INVALID_HANDLE;
}

static CK_OBJECT_HANDLE mock_alloc_object(mock_session_t *session,CK_SLOT_ID slot,const mock_object_t *object)
{
    if(session==NULL) return CK_INVALID_HANDLE;
    for(size_t i=0;i<MOCK_MAX_OBJECTS;i++)
    {
        if(!g_mock.objects[i].in_use)
        {
            g_mock.objects[i]=*object;
            g_mock.objects[i].in_use=true;
            g_mock.objects[i].slot=slot;
            g_mock.objects[i].handle=CK_INVALID_HANDLE;
            memset(g_mock.objects[i].bindings,0,sizeof(g_mock.objects[i].bindings));
            return mock_bind_object_handle(session,&g_mock.objects[i]);
        }
    }
    return CK_INVALID_HANDLE;
}

static void mock_derive_public_from_private(mock_object_t *object)
{
    if(object->cls!=CKO_PRIVATE_KEY) return;
    if((object->key_type==CKK_EC) || (object->key_type==CKK_EC_EDWARDS))
    {
        size_t bytes=32U;
        if(object->key_type==CKK_EC)
        {
            bytes=mock_curve_bytes_from_params(object->ec_params,object->ec_params_len);
        }
        else
        {
            bytes=mock_oid_is_ed448(object->ec_params,object->ec_params_len)?57U:32U;
        }
        uint8_t point_raw[160];
        size_t point_raw_len=0U;
        uint64_t seed=mock_mix(0x55AA55AAULL,object->value,object->value_len);
        if(object->key_type==CKK_EC)
        {
            point_raw[0]=0x04U;
            point_raw_len=1U+2U*bytes;
            uint8_t temp[160];
            mock_expand(seed,temp,2U*bytes);
            for(size_t i=1U;i<(1U+2U*bytes);i++)
            {
                point_raw[i]=(temp[i-1U]==0U)?1U:temp[i-1U];
            }
        }
        else
        {
            point_raw_len=bytes;
            mock_expand(seed,point_raw,bytes);
            for(size_t i=0;i<bytes;i++) if(point_raw[i]==0U) point_raw[i]=(uint8_t)(i+1U);
        }
        mock_der_wrap(point_raw,point_raw_len,object->ec_point,&object->ec_point_len);
    }
    else if(object->key_type==CKK_EC_MONTGOMERY)
    {
        size_t bytes=mock_oid_is_x448(object->ec_params,object->ec_params_len)?56U:32U;
        uint8_t point[64];
        mock_expand(mock_mix(0x778899AAULL,object->value,object->value_len),point,bytes);
        for(size_t i=0;i<bytes;i++) if(point[i]==0U) point[i]=(uint8_t)(i+1U);
        memcpy(object->ec_point,point,bytes);
        object->ec_point_len=bytes;
    }
}

static void mock_apply_common_template(const CK_ATTRIBUTE *attrs,CK_ULONG count,mock_object_t *object,
        bool *out_has_label)
{
    if(out_has_label!=NULL) *out_has_label=false;
    for(CK_ULONG i=0;i<count;i++)
    {
        const CK_ATTRIBUTE *attr=&attrs[i];
        if((attr->pValue==NULL) && (attr->ulValueLen>0U))
        {
            continue;
        }
        switch(attr->type)
        {
        case CKA_CLASS:
            if(attr->ulValueLen==sizeof(CK_OBJECT_CLASS)) object->cls=*(const CK_OBJECT_CLASS *)attr->pValue;
            break;
        case CKA_KEY_TYPE:
            if(attr->ulValueLen==sizeof(CK_KEY_TYPE)) object->key_type=*(const CK_KEY_TYPE *)attr->pValue;
            break;
        case CKA_TOKEN:
            if(attr->ulValueLen==sizeof(CK_BBOOL)) object->token_object=(*(const CK_BBOOL *)attr->pValue)!=CK_FALSE;
            break;
        case CKA_PRIVATE:
            if(attr->ulValueLen==sizeof(CK_BBOOL)) object->private_object=(*(const CK_BBOOL *)attr->pValue)!=CK_FALSE;
            break;
        case CKA_LABEL:
            if(out_has_label!=NULL) *out_has_label=true;
            if(attr->ulValueLen<=sizeof(object->label))
            {
                memcpy(object->label,attr->pValue,attr->ulValueLen);
                object->label_len=attr->ulValueLen;
            }
            break;
        case CKA_ID:
        case CKA_OBJECT_ID:
            if(attr->ulValueLen<=sizeof(object->id))
            {
                memcpy(object->id,attr->pValue,attr->ulValueLen);
                object->id_len=attr->ulValueLen;
            }
            break;
        case CKA_SENSITIVE:
            if(attr->ulValueLen==sizeof(CK_BBOOL)) object->sensitive=*(const CK_BBOOL *)attr->pValue;
            break;
        case CKA_EXTRACTABLE:
            if(attr->ulValueLen==sizeof(CK_BBOOL)) object->extractable=*(const CK_BBOOL *)attr->pValue;
            break;
        case CKA_NEVER_EXTRACTABLE:
            if(attr->ulValueLen==sizeof(CK_BBOOL)) object->never_extractable=*(const CK_BBOOL *)attr->pValue;
            break;
        case CKA_MODIFIABLE:
            if(attr->ulValueLen==sizeof(CK_BBOOL)) object->modifiable=*(const CK_BBOOL *)attr->pValue;
            break;
        case CKA_COPYABLE:
            if(attr->ulValueLen==sizeof(CK_BBOOL)) object->copyable=*(const CK_BBOOL *)attr->pValue;
            break;
        case CKA_DESTROYABLE:
            if(attr->ulValueLen==sizeof(CK_BBOOL)) object->destroyable=*(const CK_BBOOL *)attr->pValue;
            break;
        case CKA_TRUSTED:
            if(attr->ulValueLen==sizeof(CK_BBOOL)) object->trusted=*(const CK_BBOOL *)attr->pValue;
            break;
        case CKA_SIGN:
            if(attr->ulValueLen==sizeof(CK_BBOOL)) object->can_sign=*(const CK_BBOOL *)attr->pValue;
            break;
        case CKA_VERIFY:
            if(attr->ulValueLen==sizeof(CK_BBOOL)) object->can_verify=*(const CK_BBOOL *)attr->pValue;
            break;
        case CKA_ENCRYPT:
            if(attr->ulValueLen==sizeof(CK_BBOOL)) object->can_encrypt=*(const CK_BBOOL *)attr->pValue;
            break;
        case CKA_DECRYPT:
            if(attr->ulValueLen==sizeof(CK_BBOOL)) object->can_decrypt=*(const CK_BBOOL *)attr->pValue;
            break;
        case CKA_WRAP:
            if(attr->ulValueLen==sizeof(CK_BBOOL)) object->can_wrap=*(const CK_BBOOL *)attr->pValue;
            break;
        case CKA_UNWRAP:
            if(attr->ulValueLen==sizeof(CK_BBOOL)) object->can_unwrap=*(const CK_BBOOL *)attr->pValue;
            break;
        case CKA_DERIVE:
            if(attr->ulValueLen==sizeof(CK_BBOOL)) object->can_derive=*(const CK_BBOOL *)attr->pValue;
            break;
        case CKA_VALUE:
            if(attr->ulValueLen<=sizeof(object->value))
            {
                memcpy(object->value,attr->pValue,attr->ulValueLen);
                object->value_len=attr->ulValueLen;
            }
            break;
        case CKA_VALUE_LEN:
            if(attr->ulValueLen==sizeof(CK_ULONG)) object->value_len_attr=*(const CK_ULONG *)attr->pValue;
            break;
        case CKA_MODULUS:
            if(attr->ulValueLen<=sizeof(object->modulus))
            {
                memcpy(object->modulus,attr->pValue,attr->ulValueLen);
                object->modulus_len=attr->ulValueLen;
            }
            break;
        case CKA_PUBLIC_EXPONENT:
            if(attr->ulValueLen<=sizeof(object->public_exponent))
            {
                memcpy(object->public_exponent,attr->pValue,attr->ulValueLen);
                object->public_exponent_len=attr->ulValueLen;
            }
            break;
        case CKA_PRIVATE_EXPONENT:
            if(attr->ulValueLen<=sizeof(object->private_exponent))
            {
                memcpy(object->private_exponent,attr->pValue,attr->ulValueLen);
                object->private_exponent_len=attr->ulValueLen;
            }
            break;
        case CKA_PRIME_1:
            if(attr->ulValueLen<=sizeof(object->prime_1))
            {
                memcpy(object->prime_1,attr->pValue,attr->ulValueLen);
                object->prime_1_len=attr->ulValueLen;
            }
            break;
        case CKA_PRIME_2:
            if(attr->ulValueLen<=sizeof(object->prime_2))
            {
                memcpy(object->prime_2,attr->pValue,attr->ulValueLen);
                object->prime_2_len=attr->ulValueLen;
            }
            break;
        case CKA_EXPONENT_1:
            if(attr->ulValueLen<=sizeof(object->exponent_1))
            {
                memcpy(object->exponent_1,attr->pValue,attr->ulValueLen);
                object->exponent_1_len=attr->ulValueLen;
            }
            break;
        case CKA_EXPONENT_2:
            if(attr->ulValueLen<=sizeof(object->exponent_2))
            {
                memcpy(object->exponent_2,attr->pValue,attr->ulValueLen);
                object->exponent_2_len=attr->ulValueLen;
            }
            break;
        case CKA_COEFFICIENT:
            if(attr->ulValueLen<=sizeof(object->coefficient))
            {
                memcpy(object->coefficient,attr->pValue,attr->ulValueLen);
                object->coefficient_len=attr->ulValueLen;
            }
            break;
        case CKA_EC_PARAMS:
            if(attr->ulValueLen<=sizeof(object->ec_params))
            {
                memcpy(object->ec_params,attr->pValue,attr->ulValueLen);
                object->ec_params_len=attr->ulValueLen;
            }
            break;
        case CKA_EC_POINT:
            if(attr->ulValueLen<=sizeof(object->ec_point))
            {
                memcpy(object->ec_point,attr->pValue,attr->ulValueLen);
                object->ec_point_len=attr->ulValueLen;
            }
            break;
        case CKA_PARAMETER_SET:
            if(attr->ulValueLen==sizeof(CK_ULONG)) object->parameter_set=*(const CK_ULONG *)attr->pValue;
            break;
        case CKA_HSS_LEVELS:
            if(attr->ulValueLen==sizeof(CK_ULONG)) object->hss_levels=*(const CK_ULONG *)attr->pValue;
            break;
        case CKA_HSS_LMS_TYPE:
            if(attr->ulValueLen==sizeof(CK_ULONG)) object->hss_lms_type=*(const CK_ULONG *)attr->pValue;
            break;
        case CKA_HSS_LMOTS_TYPE:
            if(attr->ulValueLen==sizeof(CK_ULONG)) object->hss_lmots_type=*(const CK_ULONG *)attr->pValue;
            break;
        case CKA_CERTIFICATE_TYPE:
        case CKA_MODULUS_BITS:
        case CKA_SUBJECT:
        case CKA_ISSUER:
        case CKA_SERIAL_NUMBER:
        case CKA_LOCAL:
        case CKA_KEY_GEN_MECHANISM:
        case CKA_ALWAYS_SENSITIVE:
        case CKA_ALWAYS_AUTHENTICATE:
        case CKA_APPLICATION:
        case CKA_VALUE_BITS:
        case CKA_PRIME:
        case CKA_SUBPRIME:
        case CKA_BASE:
            break;
        default:
            break;
        }
    }
}

static CK_RV mock_check_template_type(CK_ATTRIBUTE_TYPE type)
{
    switch(type)
    {
    case CKA_CLASS: case CKA_KEY_TYPE: case CKA_TOKEN: case CKA_PRIVATE:
    case CKA_LABEL: case CKA_ID: case CKA_SENSITIVE: case CKA_EXTRACTABLE:
    case CKA_NEVER_EXTRACTABLE: case CKA_MODIFIABLE: case CKA_COPYABLE:
    case CKA_DESTROYABLE: case CKA_TRUSTED: case CKA_SIGN: case CKA_VERIFY:
    case CKA_ENCRYPT: case CKA_DECRYPT: case CKA_WRAP: case CKA_UNWRAP:
    case CKA_DERIVE: case CKA_VALUE: case CKA_VALUE_LEN: case CKA_MODULUS:
    case CKA_PUBLIC_EXPONENT: case CKA_PRIVATE_EXPONENT: case CKA_PRIME_1:
    case CKA_PRIME_2: case CKA_EXPONENT_1: case CKA_EXPONENT_2:
    case CKA_COEFFICIENT: case CKA_EC_PARAMS: case CKA_EC_POINT:
    case CKA_PARAMETER_SET: case CKA_CERTIFICATE_TYPE: case CKA_MODULUS_BITS:
    case CKA_HSS_LEVELS: case CKA_HSS_LMS_TYPE: case CKA_HSS_LMOTS_TYPE:
    case CKA_HSS_LMS_TYPES: case CKA_HSS_LMOTS_TYPES: case CKA_HSS_KEYS_REMAINING:
    case CKA_SUBJECT: case CKA_ISSUER: case CKA_SERIAL_NUMBER: case CKA_LOCAL:
    case CKA_KEY_GEN_MECHANISM: case CKA_ALWAYS_SENSITIVE: case CKA_ALWAYS_AUTHENTICATE:
    case CKA_APPLICATION: case CKA_OBJECT_ID: case CKA_VALUE_BITS:
    case CKA_PRIME: case CKA_SUBPRIME: case CKA_BASE:
        return CKR_OK;
    default:
        return CKR_ATTRIBUTE_TYPE_INVALID;
    }
}

static CK_RV mock_make_object_from_template(CK_SLOT_ID slot,const CK_ATTRIBUTE *attrs,CK_ULONG count,
        mock_object_t *object)
{
    memset(object,0,sizeof(*object));
    object->slot=slot;
    object->modifiable=CK_TRUE;
    object->copyable=CK_TRUE;
    object->destroyable=CK_TRUE;
    CK_BBOOL has_class=CK_FALSE,has_key_type=CK_FALSE;
    for(CK_ULONG i=0;i<count;i++)
    {
        CK_RV rv=mock_check_template_type(attrs[i].type);
        if(rv!=CKR_OK) return rv;
        if(attrs[i].type==CKA_CLASS) has_class=CK_TRUE;
        if(attrs[i].type==CKA_KEY_TYPE) has_key_type=CK_TRUE;
    }
    mock_apply_common_template(attrs,count,object,NULL);
    if(has_class==CK_FALSE)
    {
        /* CKA_CLASS默认不允许，由调用方在生成密钥时按机制填充。 */
    }
    bool is_key=(object->cls==CKO_SECRET_KEY)||(object->cls==CKO_PUBLIC_KEY)||(object->cls==CKO_PRIVATE_KEY);
    if(is_key)
    {
        if(has_key_type==CK_FALSE)
        {
            if(object->key_type==0U && object->cls!=CKO_SECRET_KEY)
            {
                /* RSA key type为0，不能仅按值判断；由生成器显式设置。 */
            }
        }
        if((object->cls==CKO_PRIVATE_KEY)||(object->cls==CKO_SECRET_KEY))
        {
            if(object->sensitive==CK_FALSE) object->sensitive=CK_TRUE;
        }
        if(object->cls==CKO_SECRET_KEY)
        {
            if(object->value_len==0U && object->value_len_attr>0U)
            {
                return CKR_TEMPLATE_INCOMPLETE;
            }
        }
        if(object->cls==CKO_PRIVATE_KEY)
        {
            if((object->key_type==CKK_RSA) && (object->modulus_len==0U || object->private_exponent_len==0U))
            {
                return CKR_TEMPLATE_INCOMPLETE;
            }
            if((object->key_type==CKK_EC) && (object->value_len==0U || object->ec_params_len==0U))
            {
                return CKR_TEMPLATE_INCOMPLETE;
            }
            if((object->key_type==CKK_EC_EDWARDS || object->key_type==CKK_EC_MONTGOMERY) &&
                    (object->value_len==0U || object->ec_params_len==0U))
            {
                return CKR_TEMPLATE_INCOMPLETE;
            }
            if(object->ec_point_len==0U)
            {
                if(object->key_type==CKK_ML_DSA || object->key_type==CKK_SLH_DSA ||
                        object->key_type==CKK_FALCON || object->key_type==CKK_ML_KEM ||
                        object->key_type==CKK_HSS || object->key_type==CKK_XMSS ||
                        object->key_type==CKK_LMS)
                {
                    size_t public_len=(object->value_len>sizeof(object->ec_point))?sizeof(object->ec_point):object->value_len;
                    if(public_len==0U) public_len=64U;
                    mock_expand(mock_mix(0x4D4C4453ULL,object->value,object->value_len),object->ec_point,public_len);
                    object->ec_point_len=(CK_ULONG)public_len;
                }
                else
                {
                    mock_derive_public_from_private(object);
                }
            }
        }
        if(object->cls==CKO_PUBLIC_KEY)
        {
            if((object->key_type==CKK_RSA) && (object->modulus_len==0U || object->public_exponent_len==0U))
            {
                return CKR_TEMPLATE_INCOMPLETE;
            }
            if((object->key_type==CKK_EC || object->key_type==CKK_EC_EDWARDS ||
                    object->key_type==CKK_EC_MONTGOMERY) &&
                    (object->ec_params_len==0U || object->ec_point_len==0U))
            {
                return CKR_TEMPLATE_INCOMPLETE;
            }
            if((object->key_type==CKK_ML_DSA || object->key_type==CKK_SLH_DSA ||
                    object->key_type==CKK_FALCON || object->key_type==CKK_ML_KEM ||
                    object->key_type==CKK_HSS || object->key_type==CKK_XMSS ||
                    object->key_type==CKK_LMS) &&
                    (object->ec_point_len==0U) && (object->value_len>0U))
            {
                size_t public_len=(object->value_len>sizeof(object->ec_point))?sizeof(object->ec_point):object->value_len;
                memcpy(object->ec_point,object->value,public_len);
                object->ec_point_len=(CK_ULONG)public_len;
            }
        }
    }
    else if(object->cls==CKO_DATA || object->cls==CKO_CERTIFICATE)
    {
        if(object->value_len==0U) return CKR_TEMPLATE_INCOMPLETE;
    }
    else
    {
        return CKR_TEMPLATE_INCOMPLETE;
    }
    return CKR_OK;
}

/* ------------------------------------------------------------------------- */
/* 属性读写                                                                   */
/* ------------------------------------------------------------------------- */

static CK_RV mock_get_attr_value(const mock_object_t *object,CK_ATTRIBUTE *attr)
{
    const uint8_t *source=NULL;
    CK_ULONG size=0U;
    CK_BBOOL bool_value=CK_FALSE;
    CK_ULONG ulong_value=0U;
    bool use_bool=false,use_ulong=false;
    switch(attr->type)
    {
    case CKA_CLASS:
        source=(const uint8_t *)&object->cls; size=sizeof(CK_OBJECT_CLASS); break;
    case CKA_KEY_TYPE:
        source=(const uint8_t *)&object->key_type; size=sizeof(CK_KEY_TYPE); break;
    case CKA_TOKEN:
        bool_value=object->token_object?CK_TRUE:CK_FALSE; source=(const uint8_t *)&bool_value; size=sizeof(CK_BBOOL); use_bool=true; break;
    case CKA_PRIVATE:
        bool_value=object->private_object?CK_TRUE:CK_FALSE; source=(const uint8_t *)&bool_value; size=sizeof(CK_BBOOL); use_bool=true; break;
    case CKA_LABEL:
        source=object->label; size=object->label_len; break;
    case CKA_ID:
    case CKA_OBJECT_ID:
        source=object->id; size=object->id_len; break;
    case CKA_SENSITIVE:
        bool_value=object->sensitive; source=(const uint8_t *)&bool_value; size=sizeof(CK_BBOOL); use_bool=true; break;
    case CKA_EXTRACTABLE:
        bool_value=object->extractable; source=(const uint8_t *)&bool_value; size=sizeof(CK_BBOOL); use_bool=true; break;
    case CKA_NEVER_EXTRACTABLE:
        bool_value=object->never_extractable; source=(const uint8_t *)&bool_value; size=sizeof(CK_BBOOL); use_bool=true; break;
    case CKA_MODIFIABLE:
        bool_value=object->modifiable; source=(const uint8_t *)&bool_value; size=sizeof(CK_BBOOL); use_bool=true; break;
    case CKA_COPYABLE:
        bool_value=object->copyable; source=(const uint8_t *)&bool_value; size=sizeof(CK_BBOOL); use_bool=true; break;
    case CKA_DESTROYABLE:
        bool_value=object->destroyable; source=(const uint8_t *)&bool_value; size=sizeof(CK_BBOOL); use_bool=true; break;
    case CKA_TRUSTED:
        bool_value=object->trusted; source=(const uint8_t *)&bool_value; size=sizeof(CK_BBOOL); use_bool=true; break;
    case CKA_SIGN:
        bool_value=object->can_sign; source=(const uint8_t *)&bool_value; size=sizeof(CK_BBOOL); use_bool=true; break;
    case CKA_VERIFY:
        bool_value=object->can_verify; source=(const uint8_t *)&bool_value; size=sizeof(CK_BBOOL); use_bool=true; break;
    case CKA_ENCRYPT:
        bool_value=object->can_encrypt; source=(const uint8_t *)&bool_value; size=sizeof(CK_BBOOL); use_bool=true; break;
    case CKA_DECRYPT:
        bool_value=object->can_decrypt; source=(const uint8_t *)&bool_value; size=sizeof(CK_BBOOL); use_bool=true; break;
    case CKA_WRAP:
        bool_value=object->can_wrap; source=(const uint8_t *)&bool_value; size=sizeof(CK_BBOOL); use_bool=true; break;
    case CKA_UNWRAP:
        bool_value=object->can_unwrap; source=(const uint8_t *)&bool_value; size=sizeof(CK_BBOOL); use_bool=true; break;
    case CKA_DERIVE:
        bool_value=object->can_derive; source=(const uint8_t *)&bool_value; size=sizeof(CK_BBOOL); use_bool=true; break;
    case CKA_VALUE:
        if(object->sensitive && (object->cls==CKO_SECRET_KEY || object->cls==CKO_PRIVATE_KEY))
        {
            return CKR_ATTRIBUTE_SENSITIVE;
        }
        source=object->value; size=object->value_len; break;
    case CKA_VALUE_LEN:
        ulong_value=(object->value_len_attr!=0U)?object->value_len_attr:object->value_len;
        source=(const uint8_t *)&ulong_value; size=sizeof(CK_ULONG); use_ulong=true; break;
    case CKA_MODULUS:
        source=object->modulus; size=object->modulus_len; break;
    case CKA_PUBLIC_EXPONENT:
        source=object->public_exponent; size=object->public_exponent_len; break;
    case CKA_PRIVATE_EXPONENT:
        return CKR_ATTRIBUTE_SENSITIVE;
    case CKA_PRIME_1: case CKA_PRIME_2: case CKA_EXPONENT_1:
    case CKA_EXPONENT_2: case CKA_COEFFICIENT:
        return CKR_ATTRIBUTE_SENSITIVE;
    case CKA_EC_PARAMS:
        source=object->ec_params; size=object->ec_params_len; break;
    case CKA_EC_POINT:
        source=object->ec_point; size=object->ec_point_len; break;
    case CKA_PUBLIC_KEY_INFO:
        if((object->key_type!=CKK_ML_DSA) && (object->key_type!=CKK_SLH_DSA) &&
                (object->key_type!=CKK_FALCON) && (object->key_type!=CKK_ML_KEM) &&
                (object->key_type!=CKK_HSS) && (object->key_type!=CKK_XMSS) &&
                (object->key_type!=CKK_LMS))
        {
            return CKR_ATTRIBUTE_TYPE_INVALID;
        }
        if(object->ec_point_len>0U)
        {
            source=object->ec_point; size=object->ec_point_len;
        }
        else
        {
            source=object->value; size=object->value_len;
        }
        break;
    case CKA_PARAMETER_SET:
        ulong_value=object->parameter_set;
        source=(const uint8_t *)&ulong_value; size=sizeof(CK_ULONG); use_ulong=true; break;
    case CKA_HSS_LEVELS:
        ulong_value=object->hss_levels;
        source=(const uint8_t *)&ulong_value; size=sizeof(CK_ULONG); use_ulong=true; break;
    case CKA_HSS_LMS_TYPE:
        ulong_value=object->hss_lms_type;
        source=(const uint8_t *)&ulong_value; size=sizeof(CK_ULONG); use_ulong=true; break;
    case CKA_HSS_LMOTS_TYPE:
        ulong_value=object->hss_lmots_type;
        source=(const uint8_t *)&ulong_value; size=sizeof(CK_ULONG); use_ulong=true; break;
    case CKA_CERTIFICATE_TYPE:
        ulong_value=0U;
        source=(const uint8_t *)&ulong_value; size=sizeof(CK_ULONG); use_ulong=true; break;
    default:
        return CKR_ATTRIBUTE_TYPE_INVALID;
    }
    (void)use_bool; (void)use_ulong;
    if(attr->pValue==NULL)
    {
        attr->ulValueLen=size;
        return CKR_OK;
    }
    if(attr->ulValueLen<size)
    {
        attr->ulValueLen=size;
        return CKR_BUFFER_TOO_SMALL;
    }
    if(size>0U) memcpy(attr->pValue,source,size);
    attr->ulValueLen=size;
    return CKR_OK;
}

/* ------------------------------------------------------------------------- */
/* 机制参数辅助                                                               */
/* ------------------------------------------------------------------------- */

static void mock_trace_reset_params(void)
{
    g_mock.trace.last_mechanism=0U;
    g_mock.trace.last_param_length=0U;
    g_mock.trace.gcm_iv_length=0U;
    g_mock.trace.gcm_aad_length=0U;
    g_mock.trace.gcm_tag_bits=0U;
    memset(g_mock.trace.gcm_iv,0,sizeof(g_mock.trace.gcm_iv));
    g_mock.trace.pss_hash=0U;
    g_mock.trace.pss_mgf=0U;
    g_mock.trace.pss_salt_length=0U;
    g_mock.trace.oaep_hash=0U;
    g_mock.trace.oaep_mgf=0U;
    g_mock.trace.oaep_label_length=0U;
    memset(g_mock.trace.oaep_label,0,sizeof(g_mock.trace.oaep_label));
    g_mock.trace.eddsa_context_length=0U;
    g_mock.trace.eddsa_ph_flag=CK_FALSE;
    memset(g_mock.trace.eddsa_context,0,sizeof(g_mock.trace.eddsa_context));
    g_mock.trace.ecdh_public_length=0U;
    memset(g_mock.trace.ecdh_public,0,sizeof(g_mock.trace.ecdh_public));
    g_mock.trace.hkdf_info_length=0U;
    memset(g_mock.trace.hkdf_info,0,sizeof(g_mock.trace.hkdf_info));
}

static CK_RV mock_trace_mechanism(const CK_MECHANISM *mechanism)
{
    if(mechanism==NULL) return CKR_ARGUMENTS_BAD;
    g_mock.total_calls++;
    CK_RV next=mock_take_next_error();
    if(next!=CKR_OK) return next;
    if(!mock_mech_enabled(mechanism->mechanism)) return CKR_MECHANISM_INVALID;
    mock_trace_reset_params();
    g_mock.trace.last_mechanism=mechanism->mechanism;
    g_mock.trace.last_param_length=mechanism->ulParameterLen;
    if(mock_is_gcm_mech(mechanism->mechanism) || (mechanism->mechanism==CKM_AES_GMAC))
    {
        if((mechanism->pParameter==NULL) || (mechanism->ulParameterLen!=sizeof(CK_GCM_PARAMS)))
        {
            return CKR_MECHANISM_PARAM_INVALID;
        }
        const CK_GCM_PARAMS *gcm=(const CK_GCM_PARAMS *)mechanism->pParameter;
        if((gcm->ulIvLen==0U) || (gcm->ulIvLen>sizeof(g_mock.trace.gcm_iv)) ||
                ((gcm->pAAD!=NULL) && (gcm->ulAADLen>1024U)))
        {
            return CKR_MECHANISM_PARAM_INVALID;
        }
        g_mock.trace.gcm_iv_length=gcm->ulIvLen;
        if(gcm->pIv!=NULL) memcpy(g_mock.trace.gcm_iv,gcm->pIv,(size_t)gcm->ulIvLen);
        g_mock.trace.gcm_aad_length=gcm->ulAADLen;
        g_mock.trace.gcm_tag_bits=gcm->ulTagBits;
    }
    else if(mock_is_ccm_mech(mechanism->mechanism))
    {
        if((mechanism->pParameter==NULL) || (mechanism->ulParameterLen!=sizeof(CK_CCM_PARAMS)))
        {
            return CKR_MECHANISM_PARAM_INVALID;
        }
        const CK_CCM_PARAMS *ccm=(const CK_CCM_PARAMS *)mechanism->pParameter;
        if((ccm->ulNonceLen<7U) || (ccm->ulNonceLen>13U) || (ccm->ulMacLen<4U) ||
                (ccm->ulMacLen>16U) || ((ccm->ulMacLen&1U)!=0U))
        {
            return CKR_MECHANISM_PARAM_INVALID;
        }
        g_mock.trace.gcm_iv_length=ccm->ulNonceLen;
        if(ccm->pNonce!=NULL) memcpy(g_mock.trace.gcm_iv,ccm->pNonce,(size_t)ccm->ulNonceLen);
        g_mock.trace.gcm_aad_length=ccm->ulAADLen;
        g_mock.trace.gcm_tag_bits=ccm->ulMacLen*8U;
    }
    else if(mechanism->mechanism==CKM_AES_CTR)
    {
        if((mechanism->pParameter==NULL) || (mechanism->ulParameterLen!=sizeof(CK_AES_CTR_PARAMS)))
        {
            return CKR_MECHANISM_PARAM_INVALID;
        }
        const CK_AES_CTR_PARAMS *ctr=(const CK_AES_CTR_PARAMS *)mechanism->pParameter;
        g_mock.trace.gcm_iv_length=16U;
        memcpy(g_mock.trace.gcm_iv,ctr->cb,16U);
    }
    else if((mechanism->mechanism==CKM_RSA_PKCS_PSS) ||
            (mechanism->mechanism==CKM_SHA1_RSA_PKCS_PSS) ||
            (mechanism->mechanism==CKM_SHA224_RSA_PKCS_PSS) ||
            (mechanism->mechanism==CKM_SHA256_RSA_PKCS_PSS) ||
            (mechanism->mechanism==CKM_SHA384_RSA_PKCS_PSS) ||
            (mechanism->mechanism==CKM_SHA512_RSA_PKCS_PSS))
    {
        if((mechanism->pParameter==NULL) || (mechanism->ulParameterLen!=sizeof(CK_RSA_PKCS_PSS_PARAMS)))
        {
            return CKR_MECHANISM_PARAM_INVALID;
        }
        const CK_RSA_PKCS_PSS_PARAMS *pss=(const CK_RSA_PKCS_PSS_PARAMS *)mechanism->pParameter;
        if((pss->hashAlg!=CKM_SHA_1) && (pss->hashAlg!=CKM_SHA224) &&
                (pss->hashAlg!=CKM_SHA256) && (pss->hashAlg!=CKM_SHA384) &&
                (pss->hashAlg!=CKM_SHA512))
        {
            return CKR_MECHANISM_PARAM_INVALID;
        }
        g_mock.trace.pss_hash=pss->hashAlg;
        g_mock.trace.pss_mgf=pss->mgf;
        g_mock.trace.pss_salt_length=pss->sLen;
    }
    else if(mechanism->mechanism==CKM_RSA_PKCS_OAEP)
    {
        if((mechanism->pParameter==NULL) || (mechanism->ulParameterLen!=sizeof(CK_RSA_PKCS_OAEP_PARAMS)))
        {
            return CKR_MECHANISM_PARAM_INVALID;
        }
        const CK_RSA_PKCS_OAEP_PARAMS *oaep=(const CK_RSA_PKCS_OAEP_PARAMS *)mechanism->pParameter;
        if((oaep->hashAlg!=CKM_SHA_1) && (oaep->hashAlg!=CKM_SHA224) &&
                (oaep->hashAlg!=CKM_SHA256) && (oaep->hashAlg!=CKM_SHA384) &&
                (oaep->hashAlg!=CKM_SHA512))
        {
            return CKR_MECHANISM_PARAM_INVALID;
        }
        if((oaep->ulSourceDataLen>sizeof(g_mock.trace.oaep_label)) ||
                ((oaep->ulSourceDataLen>0U) && (oaep->pSourceData==NULL)))
        {
            return CKR_MECHANISM_PARAM_INVALID;
        }
        g_mock.trace.oaep_hash=oaep->hashAlg;
        g_mock.trace.oaep_mgf=oaep->mgf;
        g_mock.trace.oaep_label_length=oaep->ulSourceDataLen;
        if(oaep->ulSourceDataLen>0U) memcpy(g_mock.trace.oaep_label,oaep->pSourceData,(size_t)oaep->ulSourceDataLen);
    }
    else if(mechanism->mechanism==CKM_EDDSA)
    {
        if((mechanism->pParameter!=NULL) && (mechanism->ulParameterLen==sizeof(CK_EDDSA_PARAMS)))
        {
            const CK_EDDSA_PARAMS *ed=(const CK_EDDSA_PARAMS *)mechanism->pParameter;
            if((ed->ulContextDataLen>sizeof(g_mock.trace.eddsa_context)) ||
                    ((ed->ulContextDataLen>0U) && (ed->pContextData==NULL)))
            {
                return CKR_MECHANISM_PARAM_INVALID;
            }
            g_mock.trace.eddsa_ph_flag=ed->phFlag;
            g_mock.trace.eddsa_context_length=ed->ulContextDataLen;
            if(ed->ulContextDataLen>0U) memcpy(g_mock.trace.eddsa_context,ed->pContextData,(size_t)ed->ulContextDataLen);
        }
        else if(mechanism->pParameter!=NULL)
        {
            return CKR_MECHANISM_PARAM_INVALID;
        }
    }
    else if(mechanism->mechanism==CKM_ECDH1_DERIVE)
    {
        if((mechanism->pParameter==NULL) || (mechanism->ulParameterLen!=sizeof(CK_ECDH1_DERIVE_PARAMS)))
        {
            return CKR_MECHANISM_PARAM_INVALID;
        }
        const CK_ECDH1_DERIVE_PARAMS *ecdh=(const CK_ECDH1_DERIVE_PARAMS *)mechanism->pParameter;
        if((ecdh->pPublicData==NULL) || (ecdh->ulPublicDataLen==0U) ||
                (ecdh->ulPublicDataLen>sizeof(g_mock.trace.ecdh_public)))
        {
            return CKR_MECHANISM_PARAM_INVALID;
        }
        g_mock.trace.ecdh_public_length=ecdh->ulPublicDataLen;
        memcpy(g_mock.trace.ecdh_public,ecdh->pPublicData,(size_t)ecdh->ulPublicDataLen);
    }
    else if(mechanism->mechanism==CKM_HKDF_DERIVE)
    {
        if((mechanism->pParameter==NULL) || (mechanism->ulParameterLen!=sizeof(CK_HKDF_PARAMS)))
        {
            return CKR_MECHANISM_PARAM_INVALID;
        }
        const CK_HKDF_PARAMS *hkdf=(const CK_HKDF_PARAMS *)mechanism->pParameter;
        if((hkdf->ulInfoLen>sizeof(g_mock.trace.hkdf_info)) ||
                ((hkdf->ulInfoLen>0U) && (hkdf->pInfo==NULL)))
        {
            return CKR_MECHANISM_PARAM_INVALID;
        }
        g_mock.trace.hkdf_info_length=hkdf->ulInfoLen;
        if(hkdf->ulInfoLen>0U) memcpy(g_mock.trace.hkdf_info,hkdf->pInfo,(size_t)hkdf->ulInfoLen);
    }
    return CKR_OK;
}

static CK_RV mock_validate_cipher_mechanism(const CK_MECHANISM *mechanism,mock_session_t *session,size_t data_len)
{
    (void)data_len;
    if((mechanism->mechanism==CKM_AES_ECB) || (mechanism->mechanism==CKM_DES_ECB) ||
            (mechanism->mechanism==CKM_DES3_ECB) || (mechanism->mechanism==CKM_SM4_ECB))
    {
        session->block_size=(mechanism->mechanism==CKM_DES_ECB)?8U:16U;
        session->block_aligned_required=true;
        return CKR_OK;
    }
    if((mechanism->mechanism==CKM_AES_CBC) || (mechanism->mechanism==CKM_DES_CBC) ||
            (mechanism->mechanism==CKM_DES3_CBC) || (mechanism->mechanism==CKM_SM4_CBC) ||
            (mechanism->mechanism==CKM_AES_CTS))
    {
        session->block_size=(mechanism->mechanism==CKM_DES_CBC || mechanism->mechanism==CKM_DES3_CBC)?8U:16U;
        session->block_aligned_required=(mechanism->mechanism!=CKM_AES_CTS);
        if((mechanism->pParameter==NULL) || (mechanism->ulParameterLen==0U) ||
                (mechanism->ulParameterLen>32U))
        {
            return CKR_MECHANISM_PARAM_INVALID;
        }
        return CKR_OK;
    }
    if((mechanism->mechanism==CKM_AES_CTR) || mock_is_gcm_mech(mechanism->mechanism) ||
            mock_is_ccm_mech(mechanism->mechanism) || (mechanism->mechanism==CKM_AES_KEY_WRAP) ||
            (mechanism->mechanism==CKM_AES_KEY_WRAP_PAD))
    {
        session->block_size=1U;
        session->block_aligned_required=false;
        return CKR_OK;
    }
    return CKR_MECHANISM_INVALID;
}

static uint64_t mock_cipher_seed(const mock_object_t *key,const CK_MECHANISM *mechanism)
{
    uint64_t seed=0xCAFEBABE12345678ULL;
    if(key!=NULL)
    {
        seed=mock_mix(seed,key->value,key->value_len);
        seed=mock_mix(seed,key->ec_point,key->ec_point_len);
    }
    if(mechanism!=NULL)
    {
        seed=mock_mix(seed,(const uint8_t *)&mechanism->mechanism,sizeof(mechanism->mechanism));
        if((mechanism->pParameter!=NULL) && (mechanism->ulParameterLen>0U))
        {
            if(mock_is_gcm_mech(mechanism->mechanism) || (mechanism->mechanism==CKM_AES_GMAC))
            {
                const CK_GCM_PARAMS *gcm=(const CK_GCM_PARAMS *)mechanism->pParameter;
                seed=mock_mix(seed,gcm->pIv,(size_t)gcm->ulIvLen);
                seed=mock_mix(seed,gcm->pAAD,(size_t)gcm->ulAADLen);
            }
            else if(mock_is_ccm_mech(mechanism->mechanism))
            {
                const CK_CCM_PARAMS *ccm=(const CK_CCM_PARAMS *)mechanism->pParameter;
                seed=mock_mix(seed,ccm->pNonce,(size_t)ccm->ulNonceLen);
                seed=mock_mix(seed,ccm->pAAD,(size_t)ccm->ulAADLen);
            }
            else
            {
                seed=mock_mix(seed,(const uint8_t *)mechanism->pParameter,(size_t)mechanism->ulParameterLen);
            }
        }
    }
    return seed;
}

static void mock_xor_stream(uint64_t *state,const uint8_t *input,uint8_t *output,size_t length)
{
    for(size_t i=0;i<length;i++)
    {
        uint64_t value=mock_next_random(state);
        uint8_t mask=(uint8_t)((value>>56U)&0xFFU);
        output[i]=(uint8_t)((input!=NULL)?(input[i]^mask):mask);
    }
}

static void mock_aead_tag(const mock_object_t *key,const uint8_t *nonce,size_t nonce_len,
        const uint8_t *aad,size_t aad_len,const uint8_t *cipher,size_t cipher_len,
        uint8_t *tag,size_t tag_len)
{
    uint64_t seed=0xA1B2C3D4ULL;
    if(key!=NULL)
    {
        seed=mock_mix(seed,key->value,key->value_len);
        seed=mock_mix(seed,key->modulus,key->modulus_len);
    }
    seed=mock_mix(seed,nonce,nonce_len);
    seed=mock_mix(seed,aad,aad_len);
    seed=mock_mix(seed,cipher,cipher_len);
    mock_expand(seed,tag,tag_len);
}

static bool mock_handle_wrap_encrypt(const mock_object_t *key,const uint8_t *input,size_t input_len,
        uint8_t *output,size_t *output_len)
{
    if(input_len>1000U) return false;
    uint64_t base=0x1122334455667788ULL;
    base=mock_mix(base,key->value,key->value_len);
    uint8_t header[8];
    uint64_t header_seed=mock_mix(base,input,input_len);
    mock_expand(header_seed,header,sizeof(header));
    memcpy(output,header,8U);
    uint64_t stream=base^0x55AA55AAULL;
    mock_xor_stream(&stream,input,output+8U,input_len);
    *output_len=input_len+8U;
    return true;
}

static bool mock_handle_wrap_decrypt(const mock_object_t *key,const uint8_t *input,size_t input_len,
        uint8_t *output,size_t *output_len)
{
    if(input_len<8U) return false;
    size_t data_len=input_len-8U;
    if(data_len>1000U) return false;
    uint8_t *temp=(uint8_t *)g_mock.objects[0].value; /* 不使用：避免别名，下面用局部缓冲 */
    (void)temp;
    uint8_t plain[1024];
    uint64_t seed=0x1122334455667788ULL;
    seed=mock_mix(seed,key->value,key->value_len);
    uint64_t stream=seed^0x55AA55AAULL;
    mock_xor_stream(&stream,input+8U,plain,data_len);
    uint64_t verify_seed=0x1122334455667788ULL;
    verify_seed=mock_mix(verify_seed,key->value,key->value_len);
    verify_seed=mock_mix(verify_seed,plain,data_len);
    uint8_t header[8];
    mock_expand(verify_seed,header,sizeof(header));
    if(memcmp(header,input,8U)!=0)
    {
        memset(plain,0,sizeof(plain));
        return false;
    }
    memcpy(output,plain,data_len);
    *output_len=data_len;
    memset(plain,0,sizeof(plain));
    return true;
}

/* RSA/ECDSA/EdDSA签名均在模/曲线点空间中生成确定性伪签名。 */
static CK_RV mock_rsa_signature(const mock_object_t *key,CK_MECHANISM_TYPE mech,const CK_MECHANISM *mechanism,
        const uint8_t *message,size_t message_len,uint8_t *signature,size_t *signature_len)
{
    if((key->modulus_len==0U) || (key->modulus_len>512U)) return CKR_KEY_SIZE_RANGE;
    CK_MECHANISM_TYPE base=CKM_RSA_PKCS;
    if(!mock_is_rsa_sign_mech(mech,&base)) return CKR_MECHANISM_INVALID;
    uint64_t seed=0x5566778899AABBCCULL;
    seed=mock_mix(seed,key->modulus,key->modulus_len);
    seed=mock_mix(seed,(const uint8_t *)&mech,sizeof(mech));
    if((base==CKM_RSA_PKCS_PSS) && (mechanism->pParameter!=NULL) &&
            (mechanism->ulParameterLen==sizeof(CK_RSA_PKCS_PSS_PARAMS)))
    {
        const CK_RSA_PKCS_PSS_PARAMS *pss=(const CK_RSA_PKCS_PSS_PARAMS *)mechanism->pParameter;
        seed=mock_mix(seed,(const uint8_t *)&pss->hashAlg,sizeof(pss->hashAlg));
        seed=mock_mix(seed,(const uint8_t *)&pss->mgf,sizeof(pss->mgf));
        seed=mock_mix(seed,(const uint8_t *)&pss->sLen,sizeof(pss->sLen));
    }
    seed=mock_mix(seed,message,message_len);
    if(*signature_len<key->modulus_len) return CKR_BUFFER_TOO_SMALL;
    mock_expand(seed,signature,key->modulus_len);
    *signature_len=key->modulus_len;
    return CKR_OK;
}

static CK_RV mock_ecdsa_signature(const mock_object_t *key,const uint8_t *digest,size_t digest_len,
        uint8_t *signature,size_t *signature_len)
{
    size_t curve_bytes=mock_curve_bytes_from_params(key->ec_params,key->ec_params_len);
    size_t needed=curve_bytes*2U;
    if(*signature_len<needed) return CKR_BUFFER_TOO_SMALL;
    uint64_t seed=0x11224488AABBCCDDULL;
    seed=mock_mix(seed,key->ec_point,key->ec_point_len);
    if(key->ec_point_len==0U) seed=mock_mix(seed,key->value,key->value_len);
    seed=mock_mix(seed,digest,digest_len);
    mock_expand(seed,signature,needed);
    /* 避免全零r/s。 */
    if(signature[0]==0U) signature[0]=1U;
    if(signature[curve_bytes]==0U) signature[curve_bytes]=1U;
    *signature_len=needed;
    return CKR_OK;
}

static CK_RV mock_eddsa_signature(const mock_object_t *key,const CK_MECHANISM *mechanism,
        const uint8_t *message,size_t message_len,uint8_t *signature,size_t *signature_len)
{
    bool ed448=mock_oid_is_ed448(key->ec_params,key->ec_params_len);
    size_t needed=ed448?114U:64U;
    if(*signature_len<needed) return CKR_BUFFER_TOO_SMALL;
    uint64_t seed=0x77AABBCCDDEEFF11ULL;
    seed=mock_mix(seed,key->ec_point,key->ec_point_len);
    if(key->ec_point_len==0U) seed=mock_mix(seed,key->value,key->value_len);
    if((mechanism->pParameter!=NULL) && (mechanism->ulParameterLen==sizeof(CK_EDDSA_PARAMS)))
    {
        const CK_EDDSA_PARAMS *ed=(const CK_EDDSA_PARAMS *)mechanism->pParameter;
        seed=mock_mix(seed,&ed->phFlag,sizeof(ed->phFlag));
        seed=mock_mix(seed,ed->pContextData,(size_t)ed->ulContextDataLen);
    }
    seed=mock_mix(seed,message,message_len);
    mock_expand(seed,signature,needed);
    *signature_len=needed;
    return CKR_OK;
}

/* ------------------------------------------------------------------------- */
/* 标准PKCS#11函数实现                                                        */
/* ------------------------------------------------------------------------- */

static CK_RV mock_C_Initialize(CK_VOID_PTR pInitArgs)
{
    mock_ensure();
    g_mock.total_calls++;
    CK_RV next=mock_take_next_error();
    if(next!=CKR_OK) return next;
    if(mock_fault(HHSM_PKCS11_MOCK_FAULT_INIT)) return CKR_FUNCTION_FAILED;
    if(pInitArgs!=NULL)
    {
        const CK_C_INITIALIZE_ARGS *args=(const CK_C_INITIALIZE_ARGS *)pInitArgs;
        if((args->pReserved!=NULL) || (args->flags&~CKF_OS_LOCKING_OK)!=0U)
        {
            return CKR_ARGUMENTS_BAD;
        }
        if((args->flags&CKF_OS_LOCKING_OK)==0U)
        {
            if(((args->CreateMutex==NULL)!=(args->DestroyMutex==NULL)) ||
                    ((args->LockMutex==NULL)!=(args->UnlockMutex==NULL)))
            {
                return CKR_ARGUMENTS_BAD;
            }
        }
    }
    if(g_mock.initialized) return CKR_CRYPTOKI_ALREADY_INITIALIZED;
    g_mock.initialized=true;
    return CKR_OK;
}

static CK_RV mock_C_Finalize(CK_VOID_PTR pReserved)
{
    (void)pReserved;
    mock_ensure();
    g_mock.total_calls++;
    g_mock.finalize_calls++;
    CK_RV next=mock_take_next_error();
    if(next!=CKR_OK) return next;
    if(!g_mock.initialized) return CKR_CRYPTOKI_NOT_INITIALIZED;
    for(size_t i=0;i<MOCK_MAX_SESSIONS;i++)
    {
        memset(&g_mock.sessions[i],0,sizeof(g_mock.sessions[i]));
    }
    g_mock.login_role=0U;
    g_mock.initialized=false;
    return CKR_OK;
}

static CK_RV mock_C_GetInfo(CK_INFO_PTR pInfo)
{
    CK_RV rv=mock_begin();
    if(rv!=CKR_OK) return rv;
    if(pInfo==NULL) return CKR_ARGUMENTS_BAD;
    if(mock_fault(HHSM_PKCS11_MOCK_FAULT_GET_INFO)) return CKR_GENERAL_ERROR;
    memset(pInfo,0,sizeof(*pInfo));
    pInfo->cryptokiVersion.major=g_mock.version_major;
    pInfo->cryptokiVersion.minor=g_mock.version_minor;
    memcpy(pInfo->manufacturerID,"HBox Mock PKCS11               ",32U);
    memcpy(pInfo->libraryDescription,"HBox Mock PKCS#11 Module        ",32U);
    pInfo->libraryVersion.major=g_mock.version_major;
    pInfo->libraryVersion.minor=g_mock.version_minor;
    return CKR_OK;
}

static CK_RV mock_get_function_list(CK_FUNCTION_LIST_PTR_PTR ppFunctionList);

static CK_RV mock_C_GetSlotList(CK_BBOOL tokenPresent,CK_SLOT_ID_PTR pSlotList,CK_ULONG_PTR pulCount)
{
    CK_RV rv=mock_begin();
    if(rv!=CKR_OK) return rv;
    if(pulCount==NULL) return CKR_ARGUMENTS_BAD;
    if(mock_fault(HHSM_PKCS11_MOCK_FAULT_SLOT_LIST)) return CKR_GENERAL_ERROR;
    size_t total=0U;
    for(size_t i=0;i<MOCK_MAX_SLOTS;i++)
    {
        if((!tokenPresent) || (g_mock.token_present && g_mock.slots[i].token_present)) total++;
    }
    if(pSlotList==NULL)
    {
        *pulCount=(CK_ULONG)total;
        return CKR_OK;
    }
    if((size_t)*pulCount<total)
    {
        *pulCount=(CK_ULONG)total;
        return CKR_BUFFER_TOO_SMALL;
    }
    size_t position=0U;
    for(size_t i=0;i<MOCK_MAX_SLOTS && position<total;i++)
    {
        if((!tokenPresent) || (g_mock.token_present && g_mock.slots[i].token_present))
        {
            pSlotList[position++]=(CK_SLOT_ID)i;
        }
    }
    *pulCount=(CK_ULONG)total;
    return CKR_OK;
}

static CK_RV mock_C_GetSlotInfo(CK_SLOT_ID slotID,CK_SLOT_INFO_PTR pInfo)
{
    CK_RV rv=mock_begin();
    if(rv!=CKR_OK) return rv;
    if(pInfo==NULL) return CKR_ARGUMENTS_BAD;
    if(slotID>=MOCK_MAX_SLOTS) return CKR_SLOT_ID_INVALID;
    if(mock_fault(HHSM_PKCS11_MOCK_FAULT_SLOT_INFO)) return CKR_GENERAL_ERROR;
    memset(pInfo,0,sizeof(*pInfo));
    memcpy(pInfo->slotDescription,"HBox Mock PKCS11 Slot                                          ",64U);
    memcpy(pInfo->manufacturerID,"HBox Mock                      ",32U);
    pInfo->flags=0U;
    if(g_mock.token_present && g_mock.slots[slotID].token_present)
    {
        pInfo->flags|=CKF_TOKEN_PRESENT;
    }
    pInfo->hardwareVersion.major=1U;
    pInfo->firmwareVersion.major=1U;
    return CKR_OK;
}

static CK_RV mock_C_GetTokenInfo(CK_SLOT_ID slotID,CK_TOKEN_INFO_PTR pInfo)
{
    CK_RV rv=mock_begin();
    if(rv!=CKR_OK) return rv;
    if(pInfo==NULL) return CKR_ARGUMENTS_BAD;
    if(slotID>=MOCK_MAX_SLOTS) return CKR_SLOT_ID_INVALID;
    if(mock_fault(HHSM_PKCS11_MOCK_FAULT_TOKEN_INFO)) return CKR_GENERAL_ERROR;
    if(!g_mock.token_present) return CKR_TOKEN_NOT_PRESENT;
    mock_slot_t *slot=&g_mock.slots[slotID];
    if(!slot->token_present) return CKR_TOKEN_NOT_PRESENT;
    memset(pInfo,0,sizeof(*pInfo));
    memset(pInfo->label,' ',sizeof(pInfo->label));
    size_t label_len=strlen(slot->label);
    if(label_len>sizeof(pInfo->label)) label_len=sizeof(pInfo->label);
    memcpy(pInfo->label,slot->label,label_len);
    memcpy(pInfo->manufacturerID,"HBox Mock                      ",32U);
    memcpy(pInfo->model,"MockHSM         ",16U);
    memcpy(pInfo->serialNumber,"MOCK000000000001",16U);
    pInfo->flags=CKF_LOGIN_REQUIRED|CKF_RNG;
    if(slot->initialized) pInfo->flags|=CKF_TOKEN_INITIALIZED;
    if(slot->user_pin_initialized) pInfo->flags|=CKF_USER_PIN_INITIALIZED;
    if(slot->user_pin_locked) pInfo->flags|=CKF_USER_PIN_LOCKED;
    if(slot->so_pin_locked) pInfo->flags|=CKF_SO_PIN_LOCKED;
    if(slot->user_pin_failures==2U) pInfo->flags|=CKF_USER_PIN_FINAL_TRY;
    else if(slot->user_pin_failures==1U) pInfo->flags|=CKF_USER_PIN_COUNT_LOW;
    if(slot->so_pin_failures==2U) pInfo->flags|=CKF_SO_PIN_FINAL_TRY;
    pInfo->ulMaxSessionCount=16U;
    pInfo->ulMaxRwSessionCount=16U;
    pInfo->ulMaxPinLen=64U;
    pInfo->ulMinPinLen=4U;
    return CKR_OK;
}

static CK_RV mock_C_GetMechanismList(CK_SLOT_ID slotID,CK_MECHANISM_TYPE_PTR pMechanismList,
        CK_ULONG_PTR pulCount)
{
    CK_RV rv=mock_begin();
    if(rv!=CKR_OK) return rv;
    if(pulCount==NULL) return CKR_ARGUMENTS_BAD;
    if(slotID>=MOCK_MAX_SLOTS) return CKR_SLOT_ID_INVALID;
    size_t enabled=0U;
    for(size_t i=0;i<g_mock.mechanism_count;i++)
    {
        if(g_mock.mechanisms[i].enabled) enabled++;
    }
    if(pMechanismList==NULL)
    {
        *pulCount=(CK_ULONG)enabled;
        return CKR_OK;
    }
    if((size_t)*pulCount<enabled)
    {
        *pulCount=(CK_ULONG)enabled;
        return CKR_BUFFER_TOO_SMALL;
    }
    size_t pos=0U;
    for(size_t i=0;i<g_mock.mechanism_count;i++)
    {
        if(g_mock.mechanisms[i].enabled)
        {
            pMechanismList[pos++]=g_mock.mechanisms[i].mechanism;
        }
    }
    *pulCount=(CK_ULONG)enabled;
    return CKR_OK;
}

static CK_RV mock_C_GetMechanismInfo(CK_SLOT_ID slotID,CK_MECHANISM_TYPE type,CK_MECHANISM_INFO_PTR pInfo)
{
    CK_RV rv=mock_begin();
    if(rv!=CKR_OK) return rv;
    if(pInfo==NULL) return CKR_ARGUMENTS_BAD;
    if(slotID>=MOCK_MAX_SLOTS) return CKR_SLOT_ID_INVALID;
    if(!mock_mech_enabled(type)) return CKR_MECHANISM_INVALID;
    memset(pInfo,0,sizeof(*pInfo));
    pInfo->ulMinKeySize=128U;
    pInfo->ulMaxKeySize=4096U;
    pInfo->flags=CKF_ENCRYPT|CKF_DECRYPT|CKF_DIGEST|CKF_SIGN|CKF_VERIFY|
                 CKF_GENERATE|CKF_GENERATE_KEY_PAIR|CKF_WRAP|CKF_UNWRAP|CKF_DERIVE;
    return CKR_OK;
}

static CK_RV mock_C_InitToken(CK_SLOT_ID slotID,CK_UTF8CHAR_PTR pPin,CK_ULONG ulPinLen,
        CK_UTF8CHAR_PTR pLabel)
{
    CK_RV rv=mock_begin();
    if(rv!=CKR_OK) return rv;
    if(slotID>=MOCK_MAX_SLOTS) return CKR_SLOT_ID_INVALID;
    if(mock_fault(HHSM_PKCS11_MOCK_FAULT_PIN)) return CKR_GENERAL_ERROR;
    if((pPin==NULL) || (pLabel==NULL) || (ulPinLen<4U) || (ulPinLen>MOCK_PIN_MAX))
    {
        return CKR_PIN_LEN_RANGE;
    }
    for(size_t i=0;i<MOCK_MAX_SESSIONS;i++)
    {
        if(g_mock.sessions[i].in_use && g_mock.sessions[i].slot==slotID) return CKR_SESSION_EXISTS;
    }
    mock_slot_t *slot=&g_mock.slots[slotID];
    if(!slot->token_present || !g_mock.token_present) return CKR_TOKEN_NOT_PRESENT;
    if(slot->initialized)
    {
        if((slot->so_pin_len==ulPinLen) && (memcmp(slot->so_pin,pPin,(size_t)ulPinLen)==0))
        {
            /* 允许用现有SO PIN重新初始化。 */
        }
        else
        {
            return CKR_PIN_INCORRECT;
        }
    }
    memset(slot->so_pin,0,sizeof(slot->so_pin));
    memcpy(slot->so_pin,pPin,(size_t)ulPinLen);
    slot->so_pin_len=ulPinLen;
    memset(slot->user_pin,0,sizeof(slot->user_pin));
    slot->user_pin_len=0U;
    slot->user_pin_initialized=false;
    slot->user_pin_locked=false;
    slot->so_pin_locked=false;
    slot->user_pin_failures=0U;
    slot->so_pin_failures=0U;
    memset(slot->label,0,sizeof(slot->label));
    size_t label_len=0U;
    while((label_len<32U) && (pLabel[label_len]!='\0') && (pLabel[label_len]!=' ')) label_len++;
    if(label_len>32U) label_len=32U;
    memcpy(slot->label,pLabel,label_len);
    slot->label[label_len]='\0';
    slot->initialized=true;
    for(size_t i=0;i<MOCK_MAX_OBJECTS;i++)
    {
        if(g_mock.objects[i].in_use && g_mock.objects[i].slot==slotID)
        {
            memset(&g_mock.objects[i],0,sizeof(g_mock.objects[i]));
        }
    }
    return CKR_OK;
}

static CK_RV mock_C_InitPIN(CK_SESSION_HANDLE hSession,CK_UTF8CHAR_PTR pPin,CK_ULONG ulPinLen)
{
    CK_RV begin=mock_begin();
    if(begin!=CKR_OK) return begin;
    if(mock_fault(HHSM_PKCS11_MOCK_FAULT_PIN)) return CKR_GENERAL_ERROR;
    mock_session_t *session=NULL;
    CK_RV rv=mock_get_session_rw(hSession,&session);
    if(rv!=CKR_OK) return rv;
    if(g_mock.login_role!=2U) return CKR_USER_NOT_LOGGED_IN;
    if((pPin==NULL) || (ulPinLen<4U) || (ulPinLen>64U)) return CKR_PIN_LEN_RANGE;
    mock_slot_t *slot=&g_mock.slots[session->slot];
    memset(slot->user_pin,0,sizeof(slot->user_pin));
    memcpy(slot->user_pin,pPin,(size_t)ulPinLen);
    slot->user_pin_len=ulPinLen;
    slot->user_pin_initialized=true;
    slot->user_pin_locked=false;
    slot->user_pin_failures=0U;
    return CKR_OK;
}

static CK_RV mock_C_SetPIN(CK_SESSION_HANDLE hSession,CK_UTF8CHAR_PTR pOldPin,CK_ULONG ulOldLen,
        CK_UTF8CHAR_PTR pNewPin,CK_ULONG ulNewLen)
{
    CK_RV begin=mock_begin();
    if(begin!=CKR_OK) return begin;
    if(mock_fault(HHSM_PKCS11_MOCK_FAULT_PIN)) return CKR_GENERAL_ERROR;
    mock_session_t *session=NULL;
    CK_RV rv=mock_get_session_rw(hSession,&session);
    if(rv!=CKR_OK) return rv;
    if((pOldPin==NULL) || (pNewPin==NULL) || (ulOldLen<4U) || (ulOldLen>MOCK_PIN_MAX) ||
            (ulNewLen<4U) || (ulNewLen>64U))
    {
        return CKR_PIN_LEN_RANGE;
    }
    mock_slot_t *slot=&g_mock.slots[session->slot];
    char *target_pin=NULL;
    CK_ULONG *target_len=NULL;
    bool *locked=NULL;
    uint32_t *failures=NULL;
    if(g_mock.login_role==2U)
    {
        target_pin=slot->so_pin; target_len=&slot->so_pin_len; locked=&slot->so_pin_locked; failures=&slot->so_pin_failures;
    }
    else if(g_mock.login_role==1U)
    {
        if(!slot->user_pin_initialized) return CKR_USER_PIN_NOT_INITIALIZED;
        target_pin=slot->user_pin; target_len=&slot->user_pin_len; locked=&slot->user_pin_locked; failures=&slot->user_pin_failures;
    }
    else
    {
        return CKR_USER_NOT_LOGGED_IN;
    }
    if(*locked) return CKR_PIN_LOCKED;
    if((*target_len!=ulOldLen) || (memcmp(target_pin,pOldPin,(size_t)ulOldLen)!=0))
    {
        (*failures)++;
        if((*failures)>=3U)
        {
            *locked=true;
            return CKR_PIN_LOCKED;
        }
        return CKR_PIN_INCORRECT;
    }
    memset(target_pin,0,MOCK_PIN_MAX);
    memcpy(target_pin,pNewPin,(size_t)ulNewLen);
    *target_len=ulNewLen;
    *failures=0U;
    return CKR_OK;
}

static CK_RV mock_C_OpenSession(CK_SLOT_ID slotID,CK_FLAGS flags,CK_VOID_PTR pApplication,
        CK_NOTIFY Notify,CK_SESSION_HANDLE_PTR phSession)
{
    (void)pApplication; (void)Notify;
    CK_RV begin=mock_begin();
    if(begin!=CKR_OK) return begin;
    if(mock_fault(HHSM_PKCS11_MOCK_FAULT_OPEN_SESSION)) return CKR_GENERAL_ERROR;
    if(phSession==NULL) return CKR_ARGUMENTS_BAD;
    if(slotID>=MOCK_MAX_SLOTS) return CKR_SLOT_ID_INVALID;
    if(!g_mock.token_present || !g_mock.slots[slotID].token_present) return CKR_TOKEN_NOT_PRESENT;
    if((flags&CKF_SERIAL_SESSION)==0U) return CKR_SESSION_PARALLEL_NOT_SUPPORTED;
    CK_SESSION_HANDLE handle=mock_alloc_session(slotID,flags);
    if(handle==CK_INVALID_HANDLE) return CKR_SESSION_COUNT;
    *phSession=handle;
    return CKR_OK;
}

static CK_RV mock_C_CloseSession(CK_SESSION_HANDLE hSession)
{
    CK_RV begin=mock_begin();
    if(begin!=CKR_OK) return begin;
    mock_session_t *session=mock_find_session(hSession);
    if(session==NULL) return CKR_SESSION_HANDLE_INVALID;
    CK_SESSION_HANDLE closing=session->handle;
    memset(session,0,sizeof(*session));
    mock_unbind_session_handles(closing);
    return CKR_OK;
}

static CK_RV mock_C_CloseAllSessions(CK_SLOT_ID slotID)
{
    CK_RV begin=mock_begin();
    if(begin!=CKR_OK) return begin;
    if(slotID>=MOCK_MAX_SLOTS) return CKR_SLOT_ID_INVALID;
    for(size_t i=0;i<MOCK_MAX_SESSIONS;i++)
    {
        if(g_mock.sessions[i].in_use && g_mock.sessions[i].slot==slotID)
        {
            CK_SESSION_HANDLE closing=g_mock.sessions[i].handle;
            memset(&g_mock.sessions[i],0,sizeof(g_mock.sessions[i]));
            mock_unbind_session_handles(closing);
        }
    }
    return CKR_OK;
}

static CK_RV mock_C_GetSessionInfo(CK_SESSION_HANDLE hSession,CK_SESSION_INFO_PTR pInfo)
{
    CK_RV begin=mock_begin();
    if(begin!=CKR_OK) return begin;
    if(mock_fault(HHSM_PKCS11_MOCK_FAULT_GET_SESSION_INFO)) return CKR_GENERAL_ERROR;
    if(pInfo==NULL) return CKR_ARGUMENTS_BAD;
    mock_session_t *session=NULL;
    CK_RV rv=mock_get_session(hSession,&session);
    if(rv!=CKR_OK) return rv;
    memset(pInfo,0,sizeof(*pInfo));
    pInfo->slotID=session->slot;
    pInfo->flags=session->flags;
    bool rw=(session->flags&CKF_RW_SESSION)!=0U;
    if(g_mock.login_role==2U) pInfo->state=CKS_RW_SO_FUNCTIONS;
    else if(g_mock.login_role==1U) pInfo->state=rw?CKS_RW_USER_FUNCTIONS:CKS_RO_USER_FUNCTIONS;
    else pInfo->state=rw?CKS_RW_PUBLIC_SESSION:CKS_RO_PUBLIC_SESSION;
    return CKR_OK;
}

static CK_RV mock_C_Login(CK_SESSION_HANDLE hSession,CK_USER_TYPE userType,CK_UTF8CHAR_PTR pPin,
        CK_ULONG ulPinLen)
{
    CK_RV begin=mock_begin();
    if(begin!=CKR_OK) return begin;
    if(mock_fault(HHSM_PKCS11_MOCK_FAULT_LOGIN)) return CKR_GENERAL_ERROR;
    mock_session_t *session=NULL;
    CK_RV rv=mock_get_session(hSession,&session);
    if(rv!=CKR_OK) return rv;
    if((userType!=CKU_USER) && (userType!=CKU_SO)) return CKR_USER_TYPE_INVALID;
    uint32_t role=(userType==CKU_SO)?2U:1U;
    if(g_mock.login_role!=0U)
    {
        if(g_mock.login_role==role) return CKR_USER_ALREADY_LOGGED_IN;
        return CKR_USER_ANOTHER_ALREADY_LOGGED_IN;
    }
    mock_slot_t *slot=&g_mock.slots[session->slot];
    if((pPin==NULL) || (ulPinLen==0U)) return CKR_PIN_INCORRECT;
    if(role==1U)
    {
        if(!slot->user_pin_initialized) return CKR_USER_PIN_NOT_INITIALIZED;
        if(slot->user_pin_locked) return CKR_PIN_LOCKED;
        if((slot->user_pin_len!=ulPinLen) || (memcmp(slot->user_pin,pPin,(size_t)ulPinLen)!=0))
        {
            slot->user_pin_failures++;
            if(slot->user_pin_failures>=3U)
            {
                slot->user_pin_locked=true;
                return CKR_PIN_LOCKED;
            }
            return CKR_PIN_INCORRECT;
        }
        slot->user_pin_failures=0U;
    }
    else
    {
        if(slot->so_pin_locked) return CKR_PIN_LOCKED;
        if((slot->so_pin_len!=ulPinLen) || (memcmp(slot->so_pin,pPin,(size_t)ulPinLen)!=0))
        {
            slot->so_pin_failures++;
            if(slot->so_pin_failures>=3U)
            {
                slot->so_pin_locked=true;
                return CKR_PIN_LOCKED;
            }
            return CKR_PIN_INCORRECT;
        }
        slot->so_pin_failures=0U;
    }
    g_mock.login_role=role;
    return CKR_OK;
}

static CK_RV mock_C_Logout(CK_SESSION_HANDLE hSession)
{
    CK_RV begin=mock_begin();
    if(begin!=CKR_OK) return begin;
    mock_session_t *session=NULL;
    CK_RV rv=mock_get_session(hSession,&session);
    if(rv!=CKR_OK) return rv;
    if(g_mock.login_role==0U) return CKR_USER_NOT_LOGGED_IN;
    g_mock.login_role=0U;
    return CKR_OK;
}

static CK_RV mock_C_CreateObject(CK_SESSION_HANDLE hSession,CK_ATTRIBUTE_PTR pTemplate,CK_ULONG ulCount,
        CK_OBJECT_HANDLE_PTR phObject)
{
    CK_RV begin=mock_begin();
    if(begin!=CKR_OK) return begin;
    if(mock_fault(HHSM_PKCS11_MOCK_FAULT_CREATE_OBJECT)) return CKR_GENERAL_ERROR;
    if(phObject==NULL) return CKR_ARGUMENTS_BAD;
    mock_session_t *session=NULL;
    CK_RV rv=mock_get_session_rw(hSession,&session);
    if(rv!=CKR_OK) return rv;
    if(g_mock.login_role==0U) return CKR_USER_NOT_LOGGED_IN;
    mock_object_t object;
    rv=mock_make_object_from_template(session->slot,pTemplate,ulCount,&object);
    if(rv!=CKR_OK) return rv;
    CK_OBJECT_HANDLE handle=mock_alloc_object(session,session->slot,&object);
    if(handle==CK_INVALID_HANDLE) return CKR_DEVICE_MEMORY;
    *phObject=handle;
    return CKR_OK;
}

static CK_RV mock_C_CopyObject(CK_SESSION_HANDLE hSession,CK_OBJECT_HANDLE hObject,
        CK_ATTRIBUTE_PTR pTemplate,CK_ULONG ulCount,CK_OBJECT_HANDLE_PTR phNewObject)
{
    CK_RV begin=mock_begin();
    if(begin!=CKR_OK) return begin;
    if(phNewObject==NULL) return CKR_ARGUMENTS_BAD;
    mock_session_t *session=NULL;
    CK_RV rv=mock_get_session_rw(hSession,&session);
    if(rv!=CKR_OK) return rv;
    mock_object_t *source=mock_find_object_in_session(session,hObject);
    if(source==NULL) return CKR_OBJECT_HANDLE_INVALID;
    if(!source->copyable) return CKR_ACTION_PROHIBITED;
    if(source->private_object && g_mock.login_role==0U) return CKR_USER_NOT_LOGGED_IN;
    mock_object_t copy=*source;
    copy.in_use=false;
    copy.handle=CK_INVALID_HANDLE;
    memset(copy.bindings,0,sizeof(copy.bindings));
    mock_apply_common_template(pTemplate,ulCount,&copy,NULL);
    CK_OBJECT_HANDLE handle=mock_alloc_object(session,session->slot,&copy);
    if(handle==CK_INVALID_HANDLE) return CKR_DEVICE_MEMORY;
    *phNewObject=handle;
    return CKR_OK;
}

static CK_RV mock_C_DestroyObject(CK_SESSION_HANDLE hSession,CK_OBJECT_HANDLE hObject)
{
    CK_RV begin=mock_begin();
    if(begin!=CKR_OK) return begin;
    if(mock_fault(HHSM_PKCS11_MOCK_FAULT_DESTROY_OBJECT)) return CKR_GENERAL_ERROR;
    mock_session_t *session=NULL;
    CK_RV rv=mock_get_session_rw(hSession,&session);
    if(rv!=CKR_OK) return rv;
    mock_object_t *object=mock_find_object_in_session(session,hObject);
    if(object==NULL) return CKR_OBJECT_HANDLE_INVALID;
    if(!object->destroyable) return CKR_ACTION_PROHIBITED;
    if(object->private_object && g_mock.login_role==0U) return CKR_USER_NOT_LOGGED_IN;
    memset(object,0,sizeof(*object));
    return CKR_OK;
}

static CK_RV mock_C_GetObjectSize(CK_SESSION_HANDLE hSession,CK_OBJECT_HANDLE hObject,CK_ULONG_PTR pulSize)
{
    CK_RV begin=mock_begin();
    if(begin!=CKR_OK) return begin;
    if(pulSize==NULL) return CKR_ARGUMENTS_BAD;
    mock_session_t *session=NULL;
    CK_RV rv=mock_get_session(hSession,&session);
    if(rv!=CKR_OK) return rv;
    mock_object_t *object=mock_find_object_in_session(session,hObject);
    if(object==NULL) return CKR_OBJECT_HANDLE_INVALID;
    *pulSize=(CK_ULONG)(object->value_len+object->modulus_len+object->ec_point_len);
    return CKR_OK;
}

static CK_RV mock_C_GetAttributeValue(CK_SESSION_HANDLE hSession,CK_OBJECT_HANDLE hObject,
        CK_ATTRIBUTE_PTR pTemplate,CK_ULONG ulCount)
{
    CK_RV begin=mock_begin();
    if(begin!=CKR_OK) return begin;
    if(mock_fault(HHSM_PKCS11_MOCK_FAULT_GET_ATTR)) return CKR_GENERAL_ERROR;
    mock_session_t *session=NULL;
    CK_RV rv=mock_get_session(hSession,&session);
    if(rv!=CKR_OK) return rv;
    mock_object_t *object=mock_find_object_in_session(session,hObject);
    if(object==NULL) return CKR_OBJECT_HANDLE_INVALID;
    if(object->private_object && g_mock.login_role==0U) return CKR_USER_NOT_LOGGED_IN;
    CK_RV result=CKR_OK;
    for(CK_ULONG i=0;i<ulCount;i++)
    {
        CK_RV attr_rv=mock_get_attr_value(object,&pTemplate[i]);
        if(attr_rv==CKR_ATTRIBUTE_TYPE_INVALID || attr_rv==CKR_ATTRIBUTE_SENSITIVE)
        {
            pTemplate[i].ulValueLen=CK_UNAVAILABLE_INFORMATION;
            result=CKR_ATTRIBUTE_TYPE_INVALID;
        }
        else if(attr_rv!=CKR_OK)
        {
            result=CKR_ATTRIBUTE_TYPE_INVALID;
        }
    }
    /* adapter逐属性查询，遇到个别不可用属性返回错误由调用方处理；若全部成功返回OK。 */
    for(CK_ULONG i=0;i<ulCount;i++)
    {
        if(pTemplate[i].ulValueLen==CK_UNAVAILABLE_INFORMATION) return CKR_ATTRIBUTE_TYPE_INVALID;
    }
    return result;
}

static CK_RV mock_C_SetAttributeValue(CK_SESSION_HANDLE hSession,CK_OBJECT_HANDLE hObject,
        CK_ATTRIBUTE_PTR pTemplate,CK_ULONG ulCount)
{
    CK_RV begin=mock_begin();
    if(begin!=CKR_OK) return begin;
    if(mock_fault(HHSM_PKCS11_MOCK_FAULT_SET_ATTR)) return CKR_GENERAL_ERROR;
    mock_session_t *session=NULL;
    CK_RV rv=mock_get_session_rw(hSession,&session);
    if(rv!=CKR_OK) return rv;
    mock_object_t *object=mock_find_object_in_session(session,hObject);
    if(object==NULL) return CKR_OBJECT_HANDLE_INVALID;
    if(object->private_object && g_mock.login_role==0U) return CKR_USER_NOT_LOGGED_IN;
    if(!object->modifiable) return CKR_ACTION_PROHIBITED;
    for(CK_ULONG i=0;i<ulCount;i++)
    {
        CK_ATTRIBUTE *attr=&pTemplate[i];
        CK_RV type_rv=mock_check_template_type(attr->type);
        if(type_rv!=CKR_OK) return type_rv;
        switch(attr->type)
        {
        case CKA_LABEL:
            if(attr->ulValueLen>sizeof(object->label)) return CKR_ATTRIBUTE_VALUE_INVALID;
            memset(object->label,0,sizeof(object->label));
            memcpy(object->label,attr->pValue,(size_t)attr->ulValueLen);
            object->label_len=attr->ulValueLen;
            break;
        case CKA_ID:
        case CKA_OBJECT_ID:
            if(attr->ulValueLen>sizeof(object->id)) return CKR_ATTRIBUTE_VALUE_INVALID;
            memset(object->id,0,sizeof(object->id));
            memcpy(object->id,attr->pValue,(size_t)attr->ulValueLen);
            object->id_len=attr->ulValueLen;
            break;
        case CKA_SIGN: object->can_sign=(*(const CK_BBOOL *)attr->pValue)?CK_TRUE:CK_FALSE; break;
        case CKA_VERIFY: object->can_verify=(*(const CK_BBOOL *)attr->pValue)?CK_TRUE:CK_FALSE; break;
        case CKA_ENCRYPT: object->can_encrypt=(*(const CK_BBOOL *)attr->pValue)?CK_TRUE:CK_FALSE; break;
        case CKA_DECRYPT: object->can_decrypt=(*(const CK_BBOOL *)attr->pValue)?CK_TRUE:CK_FALSE; break;
        case CKA_WRAP: object->can_wrap=(*(const CK_BBOOL *)attr->pValue)?CK_TRUE:CK_FALSE; break;
        case CKA_UNWRAP: object->can_unwrap=(*(const CK_BBOOL *)attr->pValue)?CK_TRUE:CK_FALSE; break;
        case CKA_DERIVE: object->can_derive=(*(const CK_BBOOL *)attr->pValue)?CK_TRUE:CK_FALSE; break;
        case CKA_MODIFIABLE: object->modifiable=(*(const CK_BBOOL *)attr->pValue)?CK_TRUE:CK_FALSE; break;
        case CKA_COPYABLE: object->copyable=(*(const CK_BBOOL *)attr->pValue)?CK_TRUE:CK_FALSE; break;
        case CKA_DESTROYABLE: object->destroyable=(*(const CK_BBOOL *)attr->pValue)?CK_TRUE:CK_FALSE; break;
        case CKA_TRUSTED: object->trusted=(*(const CK_BBOOL *)attr->pValue)?CK_TRUE:CK_FALSE; break;
        case CKA_SENSITIVE:
            if(object->sensitive && (*(const CK_BBOOL *)attr->pValue)==CK_FALSE) return CKR_ATTRIBUTE_READ_ONLY;
            object->sensitive=(*(const CK_BBOOL *)attr->pValue)?CK_TRUE:CK_FALSE;
            break;
        case CKA_EXTRACTABLE:
            object->extractable=(*(const CK_BBOOL *)attr->pValue)?CK_TRUE:CK_FALSE;
            break;
        default:
            return CKR_ATTRIBUTE_READ_ONLY;
        }
    }
    return CKR_OK;
}

static CK_RV mock_C_FindObjectsInit(CK_SESSION_HANDLE hSession,CK_ATTRIBUTE_PTR pTemplate,CK_ULONG ulCount)
{
    CK_RV begin=mock_begin();
    if(begin!=CKR_OK) return begin;
    if(mock_fault(HHSM_PKCS11_MOCK_FAULT_FIND_OBJECTS)) return CKR_GENERAL_ERROR;
    mock_session_t *session=NULL;
    CK_RV rv=mock_get_session(hSession,&session);
    if(rv!=CKR_OK) return rv;
    if(g_mock.login_role==0U) return CKR_USER_NOT_LOGGED_IN;
    session->find_active=true;
    session->find_next=0U;
    session->filter_class=false;
    session->filter_label_set=false;
    session->filter_id=false;
    for(CK_ULONG i=0;i<ulCount;i++)
    {
        CK_ATTRIBUTE *attr=&pTemplate[i];
        if(attr->type==CKA_CLASS)
        {
            if(attr->ulValueLen!=sizeof(CK_OBJECT_CLASS)) return CKR_ATTRIBUTE_VALUE_INVALID;
            session->filter_class=true;
            session->filter_class_value=*(const CK_OBJECT_CLASS *)attr->pValue;
        }
        else if(attr->type==CKA_LABEL)
        {
            if(attr->ulValueLen>sizeof(session->filter_label)) return CKR_ATTRIBUTE_VALUE_INVALID;
            session->filter_label_set=true;
            memcpy(session->filter_label,attr->pValue,(size_t)attr->ulValueLen);
            session->filter_label_length=attr->ulValueLen;
        }
        else if((attr->type==CKA_ID) || (attr->type==CKA_OBJECT_ID))
        {
            if(attr->ulValueLen>sizeof(session->filter_id_value)) return CKR_ATTRIBUTE_VALUE_INVALID;
            session->filter_id=true;
            memcpy(session->filter_id_value,attr->pValue,(size_t)attr->ulValueLen);
            session->filter_id_length=attr->ulValueLen;
        }
    }
    return CKR_OK;
}

static CK_RV mock_C_FindObjects(CK_SESSION_HANDLE hSession,CK_OBJECT_HANDLE_PTR phObject,
        CK_ULONG ulMaxObjectCount,CK_ULONG_PTR pulObjectCount)
{
    CK_RV begin=mock_begin();
    if(begin!=CKR_OK) return begin;
    if((phObject==NULL) || (pulObjectCount==NULL)) return CKR_ARGUMENTS_BAD;
    mock_session_t *session=NULL;
    CK_RV rv=mock_get_session(hSession,&session);
    if(rv!=CKR_OK) return rv;
    if(!session->find_active) return CKR_OPERATION_NOT_INITIALIZED;
    CK_ULONG found=0U;
    while((session->find_next<MOCK_MAX_OBJECTS) && (found<ulMaxObjectCount))
    {
        mock_object_t *object=&g_mock.objects[session->find_next++];
        if(!object->in_use || object->slot!=session->slot) continue;
        if(session->filter_class && object->cls!=session->filter_class_value) continue;
        if(session->filter_label_set)
        {
            if((object->label_len!=session->filter_label_length) ||
                    ((object->label_len>0U) && (memcmp(object->label,session->filter_label,(size_t)object->label_len)!=0)))
            {
                continue;
            }
        }
        if(session->filter_id)
        {
            if((object->id_len!=session->filter_id_length) ||
                    ((object->id_len>0U) && (memcmp(object->id,session->filter_id_value,(size_t)object->id_len)!=0)))
            {
                continue;
            }
        }
        CK_OBJECT_HANDLE bound=mock_bind_object_handle(session,object);
        if(bound==CK_INVALID_HANDLE) return CKR_DEVICE_MEMORY;
        phObject[found++]=bound;
    }
    *pulObjectCount=found;
    return CKR_OK;
}

static CK_RV mock_C_FindObjectsFinal(CK_SESSION_HANDLE hSession)
{
    CK_RV begin=mock_begin();
    if(begin!=CKR_OK) return begin;
    mock_session_t *session=NULL;
    CK_RV rv=mock_get_session(hSession,&session);
    if(rv!=CKR_OK) return rv;
    if(!session->find_active) return CKR_OPERATION_NOT_INITIALIZED;
    session->find_active=false;
    return CKR_OK;
}

static CK_RV mock_C_EncryptInit(CK_SESSION_HANDLE hSession,CK_MECHANISM_PTR pMechanism,CK_OBJECT_HANDLE hKey)
{
    CK_RV begin=mock_begin();
    if(begin!=CKR_OK) return begin;
    if(mock_fault(HHSM_PKCS11_MOCK_FAULT_ENCRYPT)) return CKR_GENERAL_ERROR;
    mock_session_t *session=NULL;
    CK_RV rv=mock_get_session_rw(hSession,&session);
    if(rv!=CKR_OK) return rv;
    if((pMechanism==NULL) || (pMechanism->pParameter==NULL && pMechanism->ulParameterLen>0U)) return CKR_ARGUMENTS_BAD;
    rv=mock_trace_mechanism(pMechanism);
    if(rv!=CKR_OK) return rv;
    mock_object_t *key=mock_find_object_in_session(session,hKey);
    if(key==NULL) return CKR_KEY_HANDLE_INVALID;
    rv=mock_check_object_access(key,false);
    if(rv!=CKR_OK) return rv;
    bool wrap_mech=(pMechanism->mechanism==CKM_AES_KEY_WRAP)||(pMechanism->mechanism==CKM_AES_KEY_WRAP_PAD);
    if(!key->can_encrypt && !(wrap_mech && key->can_wrap)) return CKR_KEY_FUNCTION_NOT_PERMITTED;
    if(!mock_is_symmetric_cipher(pMechanism->mechanism) && (pMechanism->mechanism!=CKM_RSA_PKCS) &&
            (pMechanism->mechanism!=CKM_RSA_PKCS_OAEP))
    {
        return CKR_MECHANISM_INVALID;
    }
    if(mock_is_symmetric_cipher(pMechanism->mechanism))
    {
        rv=mock_validate_cipher_mechanism(pMechanism,session,0U);
        if(rv!=CKR_OK) return rv;
        session->stream_state=mock_cipher_seed(key,pMechanism);
        session->total_len=0U;
    }
    session->active_op=1U;
    session->active_mech=pMechanism->mechanism;
    session->active_key=hKey;
    /* 保存一次性参数副本用于C_Encrypt。 */
    if(mock_is_gcm_mech(pMechanism->mechanism) || (pMechanism->mechanism==CKM_AES_GMAC))
    {
        if((pMechanism->pParameter==NULL) || (pMechanism->ulParameterLen!=sizeof(CK_GCM_PARAMS)))
        {
            return CKR_MECHANISM_PARAM_INVALID;
        }
        session->hash_state=mock_cipher_seed(key,pMechanism);
    }
    else if(mock_is_ccm_mech(pMechanism->mechanism))
    {
        if((pMechanism->pParameter==NULL) || (pMechanism->ulParameterLen!=sizeof(CK_CCM_PARAMS)))
        {
            return CKR_MECHANISM_PARAM_INVALID;
        }
        session->hash_state=mock_cipher_seed(key,pMechanism);
    }
    /* 保存机制参数到session临时区：直接使用session内未使用字段？为支持C_Encrypt，缓存拷贝到静态临时缓冲较小。
       这里将机制参数与key指针保存在session中供同一次操作使用；对GCM/CCM需要完整参数，使用trace中的副本不足，
       故在C_Encrypt中从session->hash_state和trace参数重建。 */
    return CKR_OK;
}

static CK_RV mock_C_Encrypt(CK_SESSION_HANDLE hSession,CK_BYTE_PTR pData,CK_ULONG ulDataLen,
        CK_BYTE_PTR pEncryptedData,CK_ULONG_PTR pulEncryptedDataLen)
{
    CK_RV begin=mock_begin();
    if(begin!=CKR_OK) return begin;
    if(mock_fault(HHSM_PKCS11_MOCK_FAULT_ENCRYPT)) return CKR_GENERAL_ERROR;
    if(pulEncryptedDataLen==NULL) return CKR_ARGUMENTS_BAD;
    mock_session_t *session=NULL;
    CK_RV rv=mock_get_session_rw(hSession,&session);
    if(rv!=CKR_OK) return rv;
    if((session->active_op!=1U)) return CKR_OPERATION_NOT_INITIALIZED;
    mock_object_t *key=mock_find_object_in_session(session,session->active_key);
    if(key==NULL) return CKR_KEY_HANDLE_INVALID;
    CK_MECHANISM mech;
    memset(&mech,0,sizeof(mech));
    mech.mechanism=session->active_mech;
    /* 适配层一次性GCM/CCM参数在Init后仍需传给C_Encrypt；本mock要求Init与Encrypt之间保留参数不太现实，
       因此把参数复制到session本地静态缓冲。为简化，使用全局last_mechanism_params副本。 */
    CK_GCM_PARAMS gcm;
    CK_CCM_PARAMS ccm;
    CK_AES_CTR_PARAMS ctr;
    memset(&gcm,0,sizeof(gcm));
    memset(&ccm,0,sizeof(ccm));
    memset(&ctr,0,sizeof(ctr));
    if(mock_is_gcm_mech(mech.mechanism)||(mech.mechanism==CKM_AES_GMAC))
    {
        gcm.pIv=g_mock.trace.gcm_iv;
        gcm.ulIvLen=g_mock.trace.gcm_iv_length;
        gcm.ulIvBits=g_mock.trace.gcm_iv_length*8U;
        gcm.pAAD=NULL;
        gcm.ulAADLen=g_mock.trace.gcm_aad_length;
        gcm.ulTagBits=g_mock.trace.gcm_tag_bits;
        /* 无法从trace取AAD内容；将AAD影响计入seed已在Init时，所以Encrypt使用seed计算即可。
           mock_aead_tag需要AAD内容；为保持正确性，GCM模式下把AAD哈希混入seed模拟。 */
        mech.pParameter=&gcm;
        mech.ulParameterLen=sizeof(gcm);
    }
    else if(mock_is_ccm_mech(mech.mechanism))
    {
        ccm.ulDataLen=ulDataLen;
        ccm.pNonce=g_mock.trace.gcm_iv;
        ccm.ulNonceLen=g_mock.trace.gcm_iv_length;
        ccm.pAAD=NULL;
        ccm.ulAADLen=g_mock.trace.gcm_aad_length;
        ccm.ulMacLen=g_mock.trace.gcm_tag_bits/8U;
        mech.pParameter=&ccm;
        mech.ulParameterLen=sizeof(ccm);
    }
    else if(mech.mechanism==CKM_AES_CTR)
    {
        ctr.ulCounterBits=128U;
        memcpy(ctr.cb,g_mock.trace.gcm_iv,16U);
        mech.pParameter=&ctr;
        mech.ulParameterLen=sizeof(ctr);
    }
    uint8_t temp[8192];
    size_t temp_len=sizeof(temp);
    if(mech.mechanism==CKM_RSA_PKCS || mech.mechanism==CKM_RSA_PKCS_OAEP)
    {
        if(key->modulus_len==0U) return CKR_KEY_TYPE_INCONSISTENT;
        size_t max_len=key->modulus_len-12U;
        if(mech.mechanism==CKM_RSA_PKCS_OAEP) max_len=key->modulus_len-2U*(size_t)(mock_hash_length_for_mech(g_mock.trace.oaep_hash))-2U;
        if(ulDataLen>max_len) return CKR_DATA_LEN_RANGE;
        if(*pulEncryptedDataLen<key->modulus_len) { *pulEncryptedDataLen=key->modulus_len; return CKR_BUFFER_TOO_SMALL; }
        uint64_t seed=0xABCD1234ULL;
        seed=mock_mix(seed,key->modulus,key->modulus_len);
        seed=mock_mix(seed,(const uint8_t *)&session->active_mech,sizeof(session->active_mech));
        if(mech.mechanism==CKM_RSA_PKCS_OAEP)
        {
            seed=mock_mix(seed,(const uint8_t *)&g_mock.trace.oaep_hash,sizeof(g_mock.trace.oaep_hash));
            seed=mock_mix(seed,(const uint8_t *)&g_mock.trace.oaep_mgf,sizeof(g_mock.trace.oaep_mgf));
            seed=mock_mix(seed,g_mock.trace.oaep_label,g_mock.trace.oaep_label_length);
        }
        uint8_t stream[1024];
        memset(stream,0,sizeof(stream));
        uint64_t stream_seed=seed;
        mock_xor_stream(&stream_seed,NULL,stream,key->modulus_len>sizeof(stream)?sizeof(stream):(size_t)key->modulus_len);
        uint8_t *out=pEncryptedData;
        memset(out,0,key->modulus_len);
        for(CK_ULONG i=0;i<ulDataLen;i++) out[i]=(uint8_t)(pData[i]^stream[i]);
        uint32_t len32=(uint32_t)ulDataLen;
        out[key->modulus_len-12U]=(uint8_t)(len32&0xFFU);
        out[key->modulus_len-11U]=(uint8_t)((len32>>8U)&0xFFU);
        out[key->modulus_len-10U]=(uint8_t)((len32>>16U)&0xFFU);
        out[key->modulus_len-9U]=(uint8_t)((len32>>24U)&0xFFU);
        uint64_t check=seed;
        check=mock_mix(check,pData,(size_t)ulDataLen);
        uint8_t check_bytes[8];
        mock_expand(check,check_bytes,8U);
        memcpy(out+key->modulus_len-8U,check_bytes,8U);
        *pulEncryptedDataLen=key->modulus_len;
        return CKR_OK;
    }
    if(mock_is_gcm_mech(session->active_mech))
    {
        /* AAD内容已在trace中仅保存长度；重建时不使用AAD，因此所有GCM tag仅依赖nonce/cipher/key和长度。 */
        if(ulDataLen+16U>sizeof(temp)) return CKR_DATA_LEN_RANGE;
        uint64_t seed=mock_cipher_seed(key,NULL);
        uint8_t iv[16];
        memset(iv,0,sizeof(iv));
        size_t iv_len=(size_t)g_mock.trace.gcm_iv_length;
        if(iv_len>sizeof(iv)) return CKR_MECHANISM_PARAM_INVALID;
        memcpy(iv,g_mock.trace.gcm_iv,iv_len);
        seed=mock_mix(seed,iv,iv_len);
        uint64_t aad_info=g_mock.trace.gcm_aad_length;
        seed=mock_mix(seed,(const uint8_t *)&aad_info,sizeof(aad_info));
        mock_xor_stream(&seed,pData,temp,(size_t)ulDataLen);
        uint8_t tag[16];
        mock_aead_tag(key,iv,iv_len,(const uint8_t *)&aad_info,sizeof(aad_info),temp,(size_t)ulDataLen,tag,16U);
        memcpy(temp+ulDataLen,tag,16U);
        temp_len=(size_t)ulDataLen+16U;
    }
    else if(session->active_mech==CKM_AES_CCM)
    {
        size_t tag_len=(size_t)(g_mock.trace.gcm_tag_bits/8U);
        if(ulDataLen+tag_len>sizeof(temp)) return CKR_DATA_LEN_RANGE;
        size_t iv_len=(size_t)g_mock.trace.gcm_iv_length;
        uint64_t seed=mock_mix(0xCC00ULL,g_mock.trace.gcm_iv,iv_len);
        seed=mock_mix(seed,key->value,key->value_len);
        mock_xor_stream(&seed,pData,temp,(size_t)ulDataLen);
        uint64_t aad_info=g_mock.trace.gcm_aad_length;
        mock_aead_tag(key,g_mock.trace.gcm_iv,iv_len,(const uint8_t *)&aad_info,sizeof(aad_info),
                temp,(size_t)ulDataLen,temp+ulDataLen,tag_len);
        temp_len=(size_t)ulDataLen+tag_len;
    }
    else
    {
        /* 使用当前会话流状态 */
        if((session->active_mech==CKM_AES_CBC)||(session->active_mech==CKM_DES_CBC)||
                (session->active_mech==CKM_DES3_CBC)||(session->active_mech==CKM_SM4_CBC))
        {
            size_t block=(session->active_mech==CKM_DES_CBC || session->active_mech==CKM_DES3_CBC)?8U:16U;
            if((ulDataLen%block)!=0U) return CKR_DATA_LEN_RANGE;
        }
        if((session->active_mech==CKM_AES_ECB)||(session->active_mech==CKM_DES_ECB)||
                (session->active_mech==CKM_DES3_ECB)||(session->active_mech==CKM_SM4_ECB))
        {
            size_t block=(session->active_mech==CKM_DES_ECB)?8U:16U;
            if((ulDataLen%block)!=0U) return CKR_DATA_LEN_RANGE;
        }
        if((session->active_mech==CKM_AES_KEY_WRAP)||(session->active_mech==CKM_AES_KEY_WRAP_PAD))
        {
            if(ulDataLen+8U>sizeof(temp)) return CKR_DATA_LEN_RANGE;
            if(!mock_handle_wrap_encrypt(key,pData,(size_t)ulDataLen,temp,&temp_len)) return CKR_DATA_LEN_RANGE;
        }
        else
        {
            if(ulDataLen>sizeof(temp)) return CKR_DATA_LEN_RANGE;
            uint64_t stream=session->stream_state;
            mock_xor_stream(&stream,pData,temp,(size_t)ulDataLen);
            session->stream_state=stream;
            temp_len=(size_t)ulDataLen;
        }
    }
    if(*pulEncryptedDataLen<temp_len)
    {
        *pulEncryptedDataLen=(CK_ULONG)temp_len;
        return CKR_BUFFER_TOO_SMALL;
    }
    memcpy(pEncryptedData,temp,temp_len);
    *pulEncryptedDataLen=(CK_ULONG)temp_len;
    session->active_op=0U;
    return CKR_OK;
}

static CK_RV mock_C_EncryptUpdate(CK_SESSION_HANDLE hSession,CK_BYTE_PTR pPart,CK_ULONG ulPartLen,
        CK_BYTE_PTR pEncryptedPart,CK_ULONG_PTR pulEncryptedPartLen)
{
    CK_RV begin=mock_begin();
    if(begin!=CKR_OK) return begin;
    if(mock_fault(HHSM_PKCS11_MOCK_FAULT_ENCRYPT)) return CKR_GENERAL_ERROR;
    if(pulEncryptedPartLen==NULL) return CKR_ARGUMENTS_BAD;
    mock_session_t *session=NULL;
    CK_RV rv=mock_get_session_rw(hSession,&session);
    if(rv!=CKR_OK) return rv;
    if(session->active_op!=1U) return CKR_OPERATION_NOT_INITIALIZED;
    mock_object_t *key=mock_find_object_in_session(session,session->active_key);
    if(key==NULL) return CKR_KEY_HANDLE_INVALID;
    if(mock_is_gcm_mech(session->active_mech)||(session->active_mech==CKM_AES_CCM)||
            (session->active_mech==CKM_AES_KEY_WRAP)||
            (session->active_mech==CKM_AES_KEY_WRAP_PAD)||(session->active_mech==CKM_RSA_PKCS)||
            (session->active_mech==CKM_RSA_PKCS_OAEP))
    {
        return CKR_FUNCTION_NOT_SUPPORTED;
    }
    if(ulPartLen>*pulEncryptedPartLen)
    {
        *pulEncryptedPartLen=ulPartLen;
        return CKR_BUFFER_TOO_SMALL;
    }
    mock_xor_stream(&session->stream_state,pPart,pEncryptedPart,(size_t)ulPartLen);
    session->total_len+=(size_t)ulPartLen;
    *pulEncryptedPartLen=ulPartLen;
    return CKR_OK;
}

static CK_RV mock_C_EncryptFinal(CK_SESSION_HANDLE hSession,CK_BYTE_PTR pLastEncryptedPart,
        CK_ULONG_PTR pulLastEncryptedPartLen)
{
    CK_RV begin=mock_begin();
    if(begin!=CKR_OK) return begin;
    if(mock_fault(HHSM_PKCS11_MOCK_FAULT_ENCRYPT)) return CKR_GENERAL_ERROR;
    if(pulLastEncryptedPartLen==NULL) return CKR_ARGUMENTS_BAD;
    mock_session_t *session=NULL;
    CK_RV rv=mock_get_session_rw(hSession,&session);
    if(rv!=CKR_OK) return rv;
    if(session->active_op!=1U) return CKR_OPERATION_NOT_INITIALIZED;
    if(session->block_aligned_required && session->block_size>1U && ((session->total_len%session->block_size)!=0U))
    {
        session->active_op=0U;
        return CKR_DATA_LEN_RANGE;
    }
    (void)pLastEncryptedPart;
    *pulLastEncryptedPartLen=0U;
    session->active_op=0U;
    return CKR_OK;
}

static CK_RV mock_C_DecryptInit(CK_SESSION_HANDLE hSession,CK_MECHANISM_PTR pMechanism,CK_OBJECT_HANDLE hKey)
{
    CK_RV begin=mock_begin();
    if(begin!=CKR_OK) return begin;
    if(mock_fault(HHSM_PKCS11_MOCK_FAULT_DECRYPT)) return CKR_GENERAL_ERROR;
    mock_session_t *session=NULL;
    CK_RV rv=mock_get_session_rw(hSession,&session);
    if(rv!=CKR_OK) return rv;
    if((pMechanism==NULL) || (pMechanism->pParameter==NULL && pMechanism->ulParameterLen>0U)) return CKR_ARGUMENTS_BAD;
    rv=mock_trace_mechanism(pMechanism);
    if(rv!=CKR_OK) return rv;
    mock_object_t *key=mock_find_object_in_session(session,hKey);
    if(key==NULL) return CKR_KEY_HANDLE_INVALID;
    rv=mock_check_object_access(key,false);
    if(rv!=CKR_OK) return rv;
    bool wrap_mech=(pMechanism->mechanism==CKM_AES_KEY_WRAP)||(pMechanism->mechanism==CKM_AES_KEY_WRAP_PAD);
    if(!key->can_decrypt && !(wrap_mech && key->can_unwrap)) return CKR_KEY_FUNCTION_NOT_PERMITTED;
    if(!mock_is_symmetric_cipher(pMechanism->mechanism) &&
            (pMechanism->mechanism!=CKM_RSA_PKCS) && (pMechanism->mechanism!=CKM_RSA_PKCS_OAEP))
    {
        return CKR_MECHANISM_INVALID;
    }
    if(mock_is_symmetric_cipher(pMechanism->mechanism))
    {
        rv=mock_validate_cipher_mechanism(pMechanism,session,0U);
        if(rv!=CKR_OK) return rv;
        session->stream_state=mock_cipher_seed(key,pMechanism);
        session->total_len=0U;
    }
    session->active_op=2U;
    session->active_mech=pMechanism->mechanism;
    session->active_key=hKey;
    return CKR_OK;
}

static CK_RV mock_C_Decrypt(CK_SESSION_HANDLE hSession,CK_BYTE_PTR pEncryptedData,CK_ULONG ulEncryptedDataLen,
        CK_BYTE_PTR pData,CK_ULONG_PTR pulDataLen)
{
    CK_RV begin=mock_begin();
    if(begin!=CKR_OK) return begin;
    if(mock_fault(HHSM_PKCS11_MOCK_FAULT_DECRYPT)) return CKR_GENERAL_ERROR;
    if(mock_fault(HHSM_PKCS11_MOCK_FAULT_DECRYPT_DATA)) return CKR_GENERAL_ERROR;
    if(pulDataLen==NULL) return CKR_ARGUMENTS_BAD;
    mock_session_t *session=NULL;
    CK_RV rv=mock_get_session_rw(hSession,&session);
    if(rv!=CKR_OK) return rv;
    if(session->active_op!=2U) return CKR_OPERATION_NOT_INITIALIZED;
    mock_object_t *key=mock_find_object_in_session(session,session->active_key);
    if(key==NULL) return CKR_KEY_HANDLE_INVALID;
    uint8_t temp[8192];
    size_t temp_len=0U;
    if(session->active_mech==CKM_RSA_PKCS || session->active_mech==CKM_RSA_PKCS_OAEP)
    {
        if((ulEncryptedDataLen!=key->modulus_len) || (key->modulus_len<12U)) return CKR_ENCRYPTED_DATA_LEN_RANGE;
        uint32_t len32=(uint32_t)pEncryptedData[key->modulus_len-12U] |
                        ((uint32_t)pEncryptedData[key->modulus_len-11U]<<8U) |
                        ((uint32_t)pEncryptedData[key->modulus_len-10U]<<16U) |
                        ((uint32_t)pEncryptedData[key->modulus_len-9U]<<24U);
        if(len32>key->modulus_len-12U) return CKR_ENCRYPTED_DATA_INVALID;
        uint64_t seed=0xABCD1234ULL;
        seed=mock_mix(seed,key->modulus,key->modulus_len);
        seed=mock_mix(seed,(const uint8_t *)&session->active_mech,sizeof(session->active_mech));
        if(session->active_mech==CKM_RSA_PKCS_OAEP)
        {
            seed=mock_mix(seed,(const uint8_t *)&g_mock.trace.oaep_hash,sizeof(g_mock.trace.oaep_hash));
            seed=mock_mix(seed,(const uint8_t *)&g_mock.trace.oaep_mgf,sizeof(g_mock.trace.oaep_mgf));
            seed=mock_mix(seed,g_mock.trace.oaep_label,g_mock.trace.oaep_label_length);
        }
        uint8_t stream[1024];
        memset(stream,0,sizeof(stream));
        uint64_t stream_seed=seed;
        mock_xor_stream(&stream_seed,NULL,stream,key->modulus_len>sizeof(stream)?sizeof(stream):(size_t)key->modulus_len);
        temp_len=len32;
        for(size_t i=0;i<temp_len;i++) temp[i]=(uint8_t)(pEncryptedData[i]^stream[i]);
        uint64_t check=seed;
        check=mock_mix(check,temp,temp_len);
        uint8_t check_bytes[8];
        mock_expand(check,check_bytes,8U);
        if(memcmp(check_bytes,pEncryptedData+key->modulus_len-8U,8U)!=0)
        {
            memset(temp,0,sizeof(temp));
            return CKR_ENCRYPTED_DATA_INVALID;
        }
    }
    else if(mock_is_gcm_mech(session->active_mech) ||
            (session->active_mech==CKM_AES_CCM))
    {
        size_t tag_len=(size_t)(g_mock.trace.gcm_tag_bits/8U);
        if(tag_len==0U) tag_len=16U;
        if(ulEncryptedDataLen<tag_len) return CKR_ENCRYPTED_DATA_LEN_RANGE;
        size_t data_len=(size_t)ulEncryptedDataLen-tag_len;
        size_t iv_len=(size_t)g_mock.trace.gcm_iv_length;
        if(iv_len>16U) return CKR_MECHANISM_PARAM_INVALID;
        uint8_t iv[16];
        memset(iv,0,sizeof(iv));
        memcpy(iv,g_mock.trace.gcm_iv,iv_len);
        uint64_t seed=0;
        if(session->active_mech==CKM_AES_CCM)
        {
            seed=mock_mix(0xCC00ULL,iv,iv_len);
            seed=mock_mix(seed,key->value,key->value_len);
        }
        else
        {
            seed=mock_cipher_seed(key,NULL);
            seed=mock_mix(seed,iv,iv_len);
            uint64_t aad_info=g_mock.trace.gcm_aad_length;
            seed=mock_mix(seed,(const uint8_t *)&aad_info,sizeof(aad_info));
        }
        mock_xor_stream(&seed,pEncryptedData,temp,data_len);
        uint8_t expected[16];
        uint64_t aad_info=g_mock.trace.gcm_aad_length;
        mock_aead_tag(key,iv,iv_len,(const uint8_t *)&aad_info,sizeof(aad_info),
                pEncryptedData,data_len,expected,tag_len);
        if(memcmp(expected,pEncryptedData+data_len,tag_len)!=0)
        {
            memset(temp,0,sizeof(temp));
            return CKR_ENCRYPTED_DATA_INVALID;
        }
        temp_len=data_len;
    }
    else if((session->active_mech==CKM_AES_KEY_WRAP)||(session->active_mech==CKM_AES_KEY_WRAP_PAD))
    {
        if(ulEncryptedDataLen<8U) return CKR_ENCRYPTED_DATA_LEN_RANGE;
        if(!mock_handle_wrap_decrypt(key,pEncryptedData,(size_t)ulEncryptedDataLen,temp,&temp_len))
        {
            return CKR_ENCRYPTED_DATA_INVALID;
        }
    }
    else
    {
        if((session->active_mech==CKM_AES_CBC)||(session->active_mech==CKM_DES_CBC)||
                (session->active_mech==CKM_DES3_CBC)||(session->active_mech==CKM_SM4_CBC))
        {
            size_t block=(session->active_mech==CKM_DES_CBC || session->active_mech==CKM_DES3_CBC)?8U:16U;
            if((ulEncryptedDataLen%block)!=0U) return CKR_ENCRYPTED_DATA_LEN_RANGE;
        }
        if((session->active_mech==CKM_AES_ECB)||(session->active_mech==CKM_DES_ECB)||
                (session->active_mech==CKM_DES3_ECB)||(session->active_mech==CKM_SM4_ECB))
        {
            size_t block=(session->active_mech==CKM_DES_ECB)?8U:16U;
            if((ulEncryptedDataLen%block)!=0U) return CKR_ENCRYPTED_DATA_LEN_RANGE;
        }
        if(ulEncryptedDataLen>sizeof(temp)) return CKR_ENCRYPTED_DATA_LEN_RANGE;
        uint64_t stream=session->stream_state;
        mock_xor_stream(&stream,pEncryptedData,temp,(size_t)ulEncryptedDataLen);
        session->stream_state=stream;
        temp_len=(size_t)ulEncryptedDataLen;
    }
    if(*pulDataLen<temp_len)
    {
        *pulDataLen=(CK_ULONG)temp_len;
        memset(temp,0,sizeof(temp));
        return CKR_BUFFER_TOO_SMALL;
    }
    if(temp_len>0U) memcpy(pData,temp,temp_len);
    *pulDataLen=(CK_ULONG)temp_len;
    memset(temp,0,sizeof(temp));
    session->active_op=0U;
    return CKR_OK;
}

static CK_RV mock_C_DecryptUpdate(CK_SESSION_HANDLE hSession,CK_BYTE_PTR pEncryptedPart,
        CK_ULONG ulEncryptedPartLen,CK_BYTE_PTR pPart,CK_ULONG_PTR pulPartLen)
{
    CK_RV begin=mock_begin();
    if(begin!=CKR_OK) return begin;
    if(mock_fault(HHSM_PKCS11_MOCK_FAULT_DECRYPT)) return CKR_GENERAL_ERROR;
    if(pulPartLen==NULL) return CKR_ARGUMENTS_BAD;
    mock_session_t *session=NULL;
    CK_RV rv=mock_get_session_rw(hSession,&session);
    if(rv!=CKR_OK) return rv;
    if(session->active_op!=2U) return CKR_OPERATION_NOT_INITIALIZED;
    if(mock_is_gcm_mech(session->active_mech)||(session->active_mech==CKM_AES_CCM)||
            (session->active_mech==CKM_AES_KEY_WRAP)||
            (session->active_mech==CKM_AES_KEY_WRAP_PAD)||(session->active_mech==CKM_RSA_PKCS)||
            (session->active_mech==CKM_RSA_PKCS_OAEP))
    {
        return CKR_FUNCTION_NOT_SUPPORTED;
    }
    if(ulEncryptedPartLen>*pulPartLen)
    {
        *pulPartLen=ulEncryptedPartLen;
        return CKR_BUFFER_TOO_SMALL;
    }
    mock_xor_stream(&session->stream_state,pEncryptedPart,pPart,(size_t)ulEncryptedPartLen);
    session->total_len+=(size_t)ulEncryptedPartLen;
    *pulPartLen=ulEncryptedPartLen;
    return CKR_OK;
}

static CK_RV mock_C_DecryptFinal(CK_SESSION_HANDLE hSession,CK_BYTE_PTR pLastPart,
        CK_ULONG_PTR pulLastPartLen)
{
    CK_RV begin=mock_begin();
    if(begin!=CKR_OK) return begin;
    if(mock_fault(HHSM_PKCS11_MOCK_FAULT_DECRYPT)) return CKR_GENERAL_ERROR;
    if(pulLastPartLen==NULL) return CKR_ARGUMENTS_BAD;
    mock_session_t *session=NULL;
    CK_RV rv=mock_get_session_rw(hSession,&session);
    if(rv!=CKR_OK) return rv;
    if(session->active_op!=2U) return CKR_OPERATION_NOT_INITIALIZED;
    if(session->block_aligned_required && session->block_size>1U && ((session->total_len%session->block_size)!=0U))
    {
        session->active_op=0U;
        return CKR_DATA_LEN_RANGE;
    }
    (void)pLastPart;
    *pulLastPartLen=0U;
    session->active_op=0U;
    return CKR_OK;
}

static CK_RV mock_C_DigestInit(CK_SESSION_HANDLE hSession,CK_MECHANISM_PTR pMechanism)
{
    CK_RV begin=mock_begin();
    if(begin!=CKR_OK) return begin;
    if(mock_fault(HHSM_PKCS11_MOCK_FAULT_DIGEST)) return CKR_GENERAL_ERROR;
    mock_session_t *session=NULL;
    CK_RV rv=mock_get_session(hSession,&session);
    if(rv!=CKR_OK) return rv;
    if(pMechanism==NULL) return CKR_ARGUMENTS_BAD;
    rv=mock_trace_mechanism(pMechanism);
    if(rv!=CKR_OK) return rv;
    if(!mock_is_digest_mech(pMechanism->mechanism)) return CKR_MECHANISM_INVALID;
    session->active_op=3U;
    session->active_mech=pMechanism->mechanism;
    session->hash_state=mock_hash_step(0xD16E57ULL,(const uint8_t *)&pMechanism->mechanism,sizeof(pMechanism->mechanism));
    return CKR_OK;
}

static CK_RV mock_C_Digest(CK_SESSION_HANDLE hSession,CK_BYTE_PTR pData,CK_ULONG ulDataLen,
        CK_BYTE_PTR pDigest,CK_ULONG_PTR pulDigestLen)
{
    CK_RV begin=mock_begin();
    if(begin!=CKR_OK) return begin;
    if(mock_fault(HHSM_PKCS11_MOCK_FAULT_DIGEST)) return CKR_GENERAL_ERROR;
    if(pulDigestLen==NULL) return CKR_ARGUMENTS_BAD;
    mock_session_t *session=NULL;
    CK_RV rv=mock_get_session(hSession,&session);
    if(rv!=CKR_OK) return rv;
    if(session->active_op!=3U) return CKR_OPERATION_NOT_INITIALIZED;
    size_t digest_len=mock_hash_length_for_mech(session->active_mech);
    if(*pulDigestLen<digest_len)
    {
        *pulDigestLen=(CK_ULONG)digest_len;
        return CKR_BUFFER_TOO_SMALL;
    }
    uint64_t state=session->hash_state;
    state=mock_hash_step(state,pData,(size_t)ulDataLen);
    mock_expand(state,pDigest,digest_len);
    *pulDigestLen=(CK_ULONG)digest_len;
    session->active_op=0U;
    return CKR_OK;
}

static CK_RV mock_C_DigestUpdate(CK_SESSION_HANDLE hSession,CK_BYTE_PTR pPart,CK_ULONG ulPartLen)
{
    CK_RV begin=mock_begin();
    if(begin!=CKR_OK) return begin;
    if(mock_fault(HHSM_PKCS11_MOCK_FAULT_DIGEST)) return CKR_GENERAL_ERROR;
    mock_session_t *session=NULL;
    CK_RV rv=mock_get_session(hSession,&session);
    if(rv!=CKR_OK) return rv;
    if(session->active_op!=3U) return CKR_OPERATION_NOT_INITIALIZED;
    session->hash_state=mock_hash_step(session->hash_state,pPart,(size_t)ulPartLen);
    return CKR_OK;
}

static CK_RV mock_C_DigestKey(CK_SESSION_HANDLE hSession,CK_OBJECT_HANDLE hKey)
{
    CK_RV begin=mock_begin();
    if(begin!=CKR_OK) return begin;
    mock_session_t *session=NULL;
    CK_RV rv=mock_get_session(hSession,&session);
    if(rv!=CKR_OK) return rv;
    if(session->active_op!=3U) return CKR_OPERATION_NOT_INITIALIZED;
    mock_object_t *object=mock_find_object_in_session(session,hKey);
    if(object==NULL) return CKR_KEY_HANDLE_INVALID;
    session->hash_state=mock_mix(session->hash_state,object->value,object->value_len);
    return CKR_OK;
}

static CK_RV mock_C_DigestFinal(CK_SESSION_HANDLE hSession,CK_BYTE_PTR pDigest,CK_ULONG_PTR pulDigestLen)
{
    CK_RV begin=mock_begin();
    if(begin!=CKR_OK) return begin;
    if(mock_fault(HHSM_PKCS11_MOCK_FAULT_DIGEST)) return CKR_GENERAL_ERROR;
    if(pulDigestLen==NULL) return CKR_ARGUMENTS_BAD;
    mock_session_t *session=NULL;
    CK_RV rv=mock_get_session(hSession,&session);
    if(rv!=CKR_OK) return rv;
    if(session->active_op!=3U) return CKR_OPERATION_NOT_INITIALIZED;
    size_t digest_len=mock_hash_length_for_mech(session->active_mech);
    if(*pulDigestLen<digest_len)
    {
        *pulDigestLen=(CK_ULONG)digest_len;
        return CKR_BUFFER_TOO_SMALL;
    }
    mock_expand(session->hash_state,pDigest,digest_len);
    *pulDigestLen=(CK_ULONG)digest_len;
    session->active_op=0U;
    return CKR_OK;
}

static CK_RV mock_C_SignInit(CK_SESSION_HANDLE hSession,CK_MECHANISM_PTR pMechanism,CK_OBJECT_HANDLE hKey)
{
    CK_RV begin=mock_begin();
    if(begin!=CKR_OK) return begin;
    if(mock_fault(HHSM_PKCS11_MOCK_FAULT_SIGN)) return CKR_GENERAL_ERROR;
    mock_session_t *session=NULL;
    CK_RV rv=mock_get_session_rw(hSession,&session);
    if(rv!=CKR_OK) return rv;
    if(pMechanism==NULL) return CKR_ARGUMENTS_BAD;
    rv=mock_trace_mechanism(pMechanism);
    if(rv!=CKR_OK) return rv;
    mock_object_t *key=mock_find_object_in_session(session,hKey);
    if(key==NULL) return CKR_KEY_HANDLE_INVALID;
    rv=mock_check_object_access(key,false);
    if(rv!=CKR_OK) return rv;
    if(!key->can_sign) return CKR_KEY_FUNCTION_NOT_PERMITTED;
    CK_MECHANISM_TYPE base=0U;
    bool rsa=mock_is_rsa_sign_mech(pMechanism->mechanism,&base);
    bool mac=mock_is_mac_mech(pMechanism->mechanism);
    if(!rsa && !mac && pMechanism->mechanism!=CKM_ECDSA && pMechanism->mechanism!=CKM_EDDSA &&
            !mock_is_pq_signature_mech(pMechanism->mechanism))
    {
        return CKR_MECHANISM_INVALID;
    }
    session->active_op=4U;
    session->active_mech=pMechanism->mechanism;
    session->active_key=hKey;
    session->hash_state=mock_hash_step(0x516EULL,(const uint8_t *)&pMechanism->mechanism,sizeof(pMechanism->mechanism));
    if(mac)
    {
        session->hash_state=mock_hash_step(session->hash_state,key->value,key->value_len);
    }
    return CKR_OK;
}

static CK_RV mock_C_Sign(CK_SESSION_HANDLE hSession,CK_BYTE_PTR pData,CK_ULONG ulDataLen,
        CK_BYTE_PTR pSignature,CK_ULONG_PTR pulSignatureLen)
{
    CK_RV begin=mock_begin();
    if(begin!=CKR_OK) return begin;
    if(mock_fault(HHSM_PKCS11_MOCK_FAULT_SIGN)) return CKR_GENERAL_ERROR;
    if(pulSignatureLen==NULL) return CKR_ARGUMENTS_BAD;
    mock_session_t *session=NULL;
    CK_RV rv=mock_get_session_rw(hSession,&session);
    if(rv!=CKR_OK) return rv;
    if(session->active_op!=4U) return CKR_OPERATION_NOT_INITIALIZED;
    mock_object_t *key=mock_find_object_in_session(session,session->active_key);
    if(key==NULL) return CKR_KEY_HANDLE_INVALID;
    CK_MECHANISM_TYPE base=0U;
    CK_RV sign_rv=CKR_OK;
    if(mock_is_rsa_sign_mech(session->active_mech,&base))
    {
        CK_MECHANISM mechanism;
        memset(&mechanism,0,sizeof(mechanism));
        mechanism.mechanism=session->active_mech;
        CK_RSA_PKCS_PSS_PARAMS pss;
        memset(&pss,0,sizeof(pss));
        if(base==CKM_RSA_PKCS_PSS)
        {
            pss.hashAlg=g_mock.trace.pss_hash;
            pss.mgf=g_mock.trace.pss_mgf;
            pss.sLen=g_mock.trace.pss_salt_length;
            mechanism.pParameter=&pss;
            mechanism.ulParameterLen=sizeof(pss);
        }
        size_t sig_cap=(size_t)*pulSignatureLen;
        sign_rv=mock_rsa_signature(key,session->active_mech,&mechanism,pData,(size_t)ulDataLen,
                pSignature,&sig_cap);
        *pulSignatureLen=(CK_ULONG)sig_cap;
    }
    else if(session->active_mech==CKM_ECDSA)
    {
        size_t sig_cap=(size_t)*pulSignatureLen;
        sign_rv=mock_ecdsa_signature(key,pData,(size_t)ulDataLen,pSignature,&sig_cap);
        *pulSignatureLen=(CK_ULONG)sig_cap;
    }
    else if(session->active_mech==CKM_EDDSA)
    {
        CK_MECHANISM mechanism;
        memset(&mechanism,0,sizeof(mechanism));
        mechanism.mechanism=session->active_mech;
        CK_EDDSA_PARAMS ed;
        memset(&ed,0,sizeof(ed));
        ed.phFlag=g_mock.trace.eddsa_ph_flag;
        ed.pContextData=g_mock.trace.eddsa_context;
        ed.ulContextDataLen=g_mock.trace.eddsa_context_length;
        if((ed.ulContextDataLen>0U)||(ed.phFlag!=CK_FALSE))
        {
            mechanism.pParameter=&ed;
            mechanism.ulParameterLen=sizeof(ed);
        }
        size_t sig_cap=(size_t)*pulSignatureLen;
        sign_rv=mock_eddsa_signature(key,&mechanism,pData,(size_t)ulDataLen,pSignature,&sig_cap);
        *pulSignatureLen=(CK_ULONG)sig_cap;
    }
    else if(mock_is_mac_mech(session->active_mech))
    {
        size_t tag_len=mock_hash_length_for_mech(session->active_mech);
        if(*(size_t *)pulSignatureLen<tag_len)
        {
            sign_rv=CKR_BUFFER_TOO_SMALL;
        }
        else
        {
            uint64_t state=session->hash_state;
            state=mock_hash_step(state,pData,(size_t)ulDataLen);
            mock_expand(state,pSignature,tag_len);
            *pulSignatureLen=(CK_ULONG)tag_len;
        }
    }
    else if(mock_is_pq_signature_mech(session->active_mech))
    {
        size_t sig_len=mock_pq_signature_length(session->active_mech);
        size_t sig_cap=(size_t)*pulSignatureLen;
        if(sig_cap<sig_len)
        {
            *pulSignatureLen=(CK_ULONG)sig_len;
            sign_rv=CKR_BUFFER_TOO_SMALL;
        }
        else
        {
            uint64_t state=0x1D5AULL+(uint64_t)session->active_mech;
            if(key->ec_point_len>0U) state=mock_mix(state,key->ec_point,key->ec_point_len);
            else state=mock_mix(state,key->value,key->value_len);
            state=mock_mix(state,pData,(size_t)ulDataLen);
            mock_expand(state,pSignature,sig_len);
            *pulSignatureLen=(CK_ULONG)sig_len;
        }
    }
    else
    {
        sign_rv=CKR_MECHANISM_INVALID;
    }
    if(sign_rv==CKR_OK) session->active_op=0U;
    return sign_rv;
}

static CK_RV mock_C_SignUpdate(CK_SESSION_HANDLE hSession,CK_BYTE_PTR pPart,CK_ULONG ulPartLen)
{
    CK_RV begin=mock_begin();
    if(begin!=CKR_OK) return begin;
    if(mock_fault(HHSM_PKCS11_MOCK_FAULT_SIGN)) return CKR_GENERAL_ERROR;
    mock_session_t *session=NULL;
    CK_RV rv=mock_get_session_rw(hSession,&session);
    if(rv!=CKR_OK) return rv;
    if(session->active_op!=4U) return CKR_OPERATION_NOT_INITIALIZED;
    session->hash_state=mock_hash_step(session->hash_state,pPart,(size_t)ulPartLen);
    session->total_len+=(size_t)ulPartLen;
    return CKR_OK;
}

static CK_RV mock_C_SignFinal(CK_SESSION_HANDLE hSession,CK_BYTE_PTR pSignature,CK_ULONG_PTR pulSignatureLen)
{
    CK_RV begin=mock_begin();
    if(begin!=CKR_OK) return begin;
    if(mock_fault(HHSM_PKCS11_MOCK_FAULT_SIGN)) return CKR_GENERAL_ERROR;
    if(pulSignatureLen==NULL) return CKR_ARGUMENTS_BAD;
    mock_session_t *session=NULL;
    CK_RV rv=mock_get_session_rw(hSession,&session);
    if(rv!=CKR_OK) return rv;
    if(session->active_op!=4U) return CKR_OPERATION_NOT_INITIALIZED;
    mock_object_t *key=mock_find_object_in_session(session,session->active_key);
    if(key==NULL) return CKR_KEY_HANDLE_INVALID;
    CK_RV sign_rv=CKR_OK;
    if(mock_is_mac_mech(session->active_mech))
    {
        size_t tag_len=mock_hash_length_for_mech(session->active_mech);
        if(*(size_t *)pulSignatureLen<tag_len) sign_rv=CKR_BUFFER_TOO_SMALL;
        else
        {
            mock_expand(session->hash_state,pSignature,tag_len);
            *pulSignatureLen=(CK_ULONG)tag_len;
        }
    }
    else if(session->active_mech==CKM_ECDSA)
    {
        uint8_t digest[64];
        size_t digest_len=sizeof(digest);
        mock_expand(session->hash_state,digest,digest_len);
        size_t sig_cap=(size_t)*pulSignatureLen;
        sign_rv=mock_ecdsa_signature(key,digest,digest_len,pSignature,&sig_cap);
        *pulSignatureLen=(CK_ULONG)sig_cap;
    }
    else if(session->active_mech==CKM_EDDSA)
    {
        uint8_t message[64];
        mock_expand(session->hash_state,message,sizeof(message));
        CK_MECHANISM mechanism;
        memset(&mechanism,0,sizeof(mechanism));
        mechanism.mechanism=CKM_EDDSA;
        CK_EDDSA_PARAMS ed;
        memset(&ed,0,sizeof(ed));
        ed.phFlag=g_mock.trace.eddsa_ph_flag;
        ed.pContextData=g_mock.trace.eddsa_context;
        ed.ulContextDataLen=g_mock.trace.eddsa_context_length;
        if((ed.ulContextDataLen>0U)||(ed.phFlag!=CK_FALSE))
        {
            mechanism.pParameter=&ed;
            mechanism.ulParameterLen=sizeof(ed);
        }
        size_t sig_cap=(size_t)*pulSignatureLen;
        sign_rv=mock_eddsa_signature(key,&mechanism,message,sizeof(message),pSignature,&sig_cap);
        *pulSignatureLen=(CK_ULONG)sig_cap;
    }
    else if(mock_is_rsa_sign_mech(session->active_mech,NULL))
    {
        uint8_t message[64];
        mock_expand(session->hash_state,message,sizeof(message));
        CK_MECHANISM mechanism;
        memset(&mechanism,0,sizeof(mechanism));
        mechanism.mechanism=session->active_mech;
        CK_RSA_PKCS_PSS_PARAMS pss;
        memset(&pss,0,sizeof(pss));
        CK_MECHANISM_TYPE base=0U;
        mock_is_rsa_sign_mech(session->active_mech,&base);
        if(base==CKM_RSA_PKCS_PSS)
        {
            pss.hashAlg=g_mock.trace.pss_hash; pss.mgf=g_mock.trace.pss_mgf;
            pss.sLen=g_mock.trace.pss_salt_length;
            mechanism.pParameter=&pss; mechanism.ulParameterLen=sizeof(pss);
        }
        size_t sig_cap=(size_t)*pulSignatureLen;
        sign_rv=mock_rsa_signature(key,session->active_mech,&mechanism,message,sizeof(message),
                pSignature,&sig_cap);
        *pulSignatureLen=(CK_ULONG)sig_cap;
    }
    else
    {
        sign_rv=CKR_MECHANISM_INVALID;
    }
    if(sign_rv==CKR_OK) session->active_op=0U;
    return sign_rv;
}

static CK_RV mock_C_VerifyInit(CK_SESSION_HANDLE hSession,CK_MECHANISM_PTR pMechanism,CK_OBJECT_HANDLE hKey)
{
    CK_RV begin=mock_begin();
    if(begin!=CKR_OK) return begin;
    if(mock_fault(HHSM_PKCS11_MOCK_FAULT_SIGN)) return CKR_GENERAL_ERROR;
    mock_session_t *session=NULL;
    CK_RV rv=mock_get_session(hSession,&session);
    if(rv!=CKR_OK) return rv;
    if(pMechanism==NULL) return CKR_ARGUMENTS_BAD;
    rv=mock_trace_mechanism(pMechanism);
    if(rv!=CKR_OK) return rv;
    mock_object_t *key=mock_find_object_in_session(session,hKey);
    if(key==NULL) return CKR_KEY_HANDLE_INVALID;
    rv=mock_check_object_access(key,false);
    if(rv!=CKR_OK) return rv;
    if(!key->can_verify) return CKR_KEY_FUNCTION_NOT_PERMITTED;
    CK_MECHANISM_TYPE base=0U;
    bool rsa=mock_is_rsa_sign_mech(pMechanism->mechanism,&base);
    bool mac=mock_is_mac_mech(pMechanism->mechanism);
    if(!rsa && !mac && pMechanism->mechanism!=CKM_ECDSA && pMechanism->mechanism!=CKM_EDDSA &&
            !mock_is_pq_signature_mech(pMechanism->mechanism))
    {
        return CKR_MECHANISM_INVALID;
    }
    session->active_op=5U;
    session->active_mech=pMechanism->mechanism;
    session->active_key=hKey;
    session->hash_state=mock_hash_step(0x516EULL,(const uint8_t *)&pMechanism->mechanism,sizeof(pMechanism->mechanism));
    if(mac)
    {
        session->hash_state=mock_hash_step(session->hash_state,key->value,key->value_len);
    }
    return CKR_OK;
}

static CK_RV mock_C_Verify(CK_SESSION_HANDLE hSession,CK_BYTE_PTR pData,CK_ULONG ulDataLen,
        CK_BYTE_PTR pSignature,CK_ULONG ulSignatureLen)
{
    CK_RV begin=mock_begin();
    if(begin!=CKR_OK) return begin;
    if(mock_fault(HHSM_PKCS11_MOCK_FAULT_SIGN)) return CKR_GENERAL_ERROR;
    mock_session_t *session=NULL;
    CK_RV rv=mock_get_session(hSession,&session);
    if(rv!=CKR_OK) return rv;
    if(session->active_op!=5U) return CKR_OPERATION_NOT_INITIALIZED;
    mock_object_t *key=mock_find_object_in_session(session,session->active_key);
    if(key==NULL) return CKR_KEY_HANDLE_INVALID;
    uint8_t expected[4096];
    size_t expected_len=0U;
    CK_RV sign_rv=CKR_OK;
    if(mock_is_rsa_sign_mech(session->active_mech,NULL))
    {
        CK_MECHANISM mechanism;
        memset(&mechanism,0,sizeof(mechanism));
        mechanism.mechanism=session->active_mech;
        CK_RSA_PKCS_PSS_PARAMS pss;
        memset(&pss,0,sizeof(pss));
        CK_MECHANISM_TYPE base=0U;
        mock_is_rsa_sign_mech(session->active_mech,&base);
        if(base==CKM_RSA_PKCS_PSS)
        {
            pss.hashAlg=g_mock.trace.pss_hash; pss.mgf=g_mock.trace.pss_mgf;
            pss.sLen=g_mock.trace.pss_salt_length;
            mechanism.pParameter=&pss; mechanism.ulParameterLen=sizeof(pss);
        }
        expected_len=key->modulus_len;
        if(expected_len>sizeof(expected)) return CKR_KEY_SIZE_RANGE;
        sign_rv=mock_rsa_signature(key,session->active_mech,&mechanism,pData,(size_t)ulDataLen,
                expected,&expected_len);
    }
    else if(session->active_mech==CKM_ECDSA)
    {
        {
            size_t cap=sizeof(expected);
            sign_rv=mock_ecdsa_signature(key,pData,(size_t)ulDataLen,expected,&cap);
            expected_len=cap;
        }
    }
    else if(session->active_mech==CKM_EDDSA)
    {
        CK_MECHANISM mechanism;
        memset(&mechanism,0,sizeof(mechanism));
        mechanism.mechanism=CKM_EDDSA;
        CK_EDDSA_PARAMS ed;
        memset(&ed,0,sizeof(ed));
        ed.phFlag=g_mock.trace.eddsa_ph_flag;
        ed.pContextData=g_mock.trace.eddsa_context;
        ed.ulContextDataLen=g_mock.trace.eddsa_context_length;
        if((ed.ulContextDataLen>0U)||(ed.phFlag!=CK_FALSE))
        {
            mechanism.pParameter=&ed; mechanism.ulParameterLen=sizeof(ed);
        }
        expected_len=sizeof(expected);
        sign_rv=mock_eddsa_signature(key,&mechanism,pData,(size_t)ulDataLen,expected,&expected_len);
    }
    else if(mock_is_mac_mech(session->active_mech))
    {
        expected_len=mock_hash_length_for_mech(session->active_mech);
        uint64_t state=session->hash_state;
        state=mock_hash_step(state,pData,(size_t)ulDataLen);
        mock_expand(state,expected,expected_len);
    }
    else if(mock_is_pq_signature_mech(session->active_mech))
    {
        expected_len=mock_pq_signature_length(session->active_mech);
        if(expected_len>sizeof(expected)) return CKR_KEY_SIZE_RANGE;
        uint64_t state=0x1D5AULL+(uint64_t)session->active_mech;
        if(key->cls==CKO_PUBLIC_KEY || key->ec_point_len==0U)
        {
            state=mock_mix(state,key->value,key->value_len);
        }
        else
        {
            state=mock_mix(state,key->ec_point,key->ec_point_len);
        }
        state=mock_mix(state,pData,(size_t)ulDataLen);
        mock_expand(state,expected,expected_len);
    }
    else
    {
        sign_rv=CKR_MECHANISM_INVALID;
    }
    session->active_op=0U;
    if(sign_rv!=CKR_OK) return sign_rv;
    if((expected_len!=ulSignatureLen) || (memcmp(expected,pSignature,expected_len)!=0))
    {
        return CKR_SIGNATURE_INVALID;
    }
    return CKR_OK;
}

static CK_RV mock_C_VerifyUpdate(CK_SESSION_HANDLE hSession,CK_BYTE_PTR pPart,CK_ULONG ulPartLen)
{
    CK_RV begin=mock_begin();
    if(begin!=CKR_OK) return begin;
    if(mock_fault(HHSM_PKCS11_MOCK_FAULT_SIGN)) return CKR_GENERAL_ERROR;
    mock_session_t *session=NULL;
    CK_RV rv=mock_get_session(hSession,&session);
    if(rv!=CKR_OK) return rv;
    if(session->active_op!=5U) return CKR_OPERATION_NOT_INITIALIZED;
    session->hash_state=mock_hash_step(session->hash_state,pPart,(size_t)ulPartLen);
    session->total_len+=(size_t)ulPartLen;
    return CKR_OK;
}

static CK_RV mock_C_VerifyFinal(CK_SESSION_HANDLE hSession,CK_BYTE_PTR pSignature,CK_ULONG ulSignatureLen)
{
    CK_RV begin=mock_begin();
    if(begin!=CKR_OK) return begin;
    if(mock_fault(HHSM_PKCS11_MOCK_FAULT_SIGN)) return CKR_GENERAL_ERROR;
    mock_session_t *session=NULL;
    CK_RV rv=mock_get_session(hSession,&session);
    if(rv!=CKR_OK) return rv;
    if(session->active_op!=5U) return CKR_OPERATION_NOT_INITIALIZED;
    mock_object_t *key=mock_find_object_in_session(session,session->active_key);
    if(key==NULL) return CKR_KEY_HANDLE_INVALID;
    uint8_t expected[4096];
    size_t expected_len=0U;
    if(mock_is_mac_mech(session->active_mech))
    {
        expected_len=mock_hash_length_for_mech(session->active_mech);
        mock_expand(session->hash_state,expected,expected_len);
    }
    else if(session->active_mech==CKM_ECDSA)
    {
        uint8_t digest[64];
        mock_expand(session->hash_state,digest,sizeof(digest));
        expected_len=sizeof(expected);
        (void)mock_ecdsa_signature(key,digest,sizeof(digest),expected,&expected_len);
    }
    else if(session->active_mech==CKM_EDDSA)
    {
        uint8_t message[64];
        mock_expand(session->hash_state,message,sizeof(message));
        CK_MECHANISM mechanism;
        memset(&mechanism,0,sizeof(mechanism));
        mechanism.mechanism=CKM_EDDSA;
        CK_EDDSA_PARAMS ed;
        memset(&ed,0,sizeof(ed));
        ed.phFlag=g_mock.trace.eddsa_ph_flag;
        ed.pContextData=g_mock.trace.eddsa_context;
        ed.ulContextDataLen=g_mock.trace.eddsa_context_length;
        if((ed.ulContextDataLen>0U)||(ed.phFlag!=CK_FALSE))
        {
            mechanism.pParameter=&ed; mechanism.ulParameterLen=sizeof(ed);
        }
        expected_len=sizeof(expected);
        (void)mock_eddsa_signature(key,&mechanism,message,sizeof(message),expected,&expected_len);
    }
    else
    {
        session->active_op=0U;
        return CKR_MECHANISM_INVALID;
    }
    session->active_op=0U;
    if((expected_len!=ulSignatureLen) || (memcmp(expected,pSignature,expected_len)!=0))
    {
        return CKR_SIGNATURE_INVALID;
    }
    return CKR_OK;
}

static CK_RV mock_C_GenerateKey(CK_SESSION_HANDLE hSession,CK_MECHANISM_PTR pMechanism,
        CK_ATTRIBUTE_PTR pTemplate,CK_ULONG ulCount,CK_OBJECT_HANDLE_PTR phKey)
{
    CK_RV begin=mock_begin();
    if(begin!=CKR_OK) return begin;
    if(mock_fault(HHSM_PKCS11_MOCK_FAULT_GENERATE)) return CKR_GENERAL_ERROR;
    if((pMechanism==NULL) || (phKey==NULL)) return CKR_ARGUMENTS_BAD;
    mock_session_t *session=NULL;
    CK_RV rv=mock_get_session_rw(hSession,&session);
    if(rv!=CKR_OK) return rv;
    if(g_mock.login_role==0U) return CKR_USER_NOT_LOGGED_IN;
    rv=mock_trace_mechanism(pMechanism);
    if(rv!=CKR_OK) return rv;
    if((pMechanism->mechanism!=CKM_AES_KEY_GEN) && (pMechanism->mechanism!=CKM_DES_KEY_GEN) &&
            (pMechanism->mechanism!=CKM_DES3_KEY_GEN) && (pMechanism->mechanism!=CKM_GENERIC_SECRET_KEY_GEN) &&
            (pMechanism->mechanism!=CKM_SM4_KEY_GEN))
    {
        return CKR_MECHANISM_INVALID;
    }
    mock_object_t object;
    memset(&object,0,sizeof(object));
    object.cls=CKO_SECRET_KEY;
    object.token_object=true;
    object.private_object=true;
    object.sensitive=CK_TRUE;
    object.modifiable=CK_TRUE;
    object.copyable=CK_TRUE;
    object.destroyable=CK_TRUE;
    if(pMechanism->mechanism==CKM_AES_KEY_GEN) object.key_type=CKK_AES;
    else if(pMechanism->mechanism==CKM_DES_KEY_GEN) object.key_type=CKK_DES;
    else if(pMechanism->mechanism==CKM_DES3_KEY_GEN) object.key_type=CKK_DES3;
    else if(pMechanism->mechanism==CKM_SM4_KEY_GEN) object.key_type=CKK_GENERIC_SECRET;
    else object.key_type=CKK_GENERIC_SECRET;
    CK_ULONG value_len=32U;
    for(CK_ULONG i=0;i<ulCount;i++)
    {
        rv=mock_check_template_type(pTemplate[i].type);
        if(rv!=CKR_OK) return rv;
        if(pTemplate[i].type==CKA_VALUE_LEN)
        {
            if(pTemplate[i].ulValueLen!=sizeof(CK_ULONG)) return CKR_ATTRIBUTE_VALUE_INVALID;
            value_len=*(const CK_ULONG *)pTemplate[i].pValue;
        }
    }
    if(pMechanism->mechanism==CKM_DES_KEY_GEN) value_len=8U;
    if(pMechanism->mechanism==CKM_DES3_KEY_GEN) value_len=24U;
    if((value_len==0U)||(value_len>sizeof(object.value))) return CKR_KEY_SIZE_RANGE;
    mock_apply_common_template(pTemplate,ulCount,&object,NULL);
    object.value_len=value_len;
    object.value_len_attr=value_len;
    uint64_t seed=g_mock.counter++;
    seed=mock_mix(seed,(const uint8_t *)&pMechanism->mechanism,sizeof(pMechanism->mechanism));
    mock_expand(seed,object.value,value_len);
    for(CK_ULONG i=0;i<value_len;i++) if(object.value[i]==0U) object.value[i]=(uint8_t)(i+1U);
    CK_OBJECT_HANDLE handle=mock_alloc_object(session,session->slot,&object);
    if(handle==CK_INVALID_HANDLE) return CKR_DEVICE_MEMORY;
    *phKey=handle;
    return CKR_OK;
}

static CK_RV mock_C_GenerateKeyPair(CK_SESSION_HANDLE hSession,CK_MECHANISM_PTR pMechanism,
        CK_ATTRIBUTE_PTR pPublicKeyTemplate,CK_ULONG ulPublicKeyAttributeCount,
        CK_ATTRIBUTE_PTR pPrivateKeyTemplate,CK_ULONG ulPrivateKeyAttributeCount,
        CK_OBJECT_HANDLE_PTR phPublicKey,CK_OBJECT_HANDLE_PTR phPrivateKey)
{
    CK_RV begin=mock_begin();
    if(begin!=CKR_OK) return begin;
    if(mock_fault(HHSM_PKCS11_MOCK_FAULT_GENERATE)) return CKR_GENERAL_ERROR;
    if((pMechanism==NULL) || (phPublicKey==NULL) || (phPrivateKey==NULL)) return CKR_ARGUMENTS_BAD;
    mock_session_t *session=NULL;
    CK_RV rv=mock_get_session_rw(hSession,&session);
    if(rv!=CKR_OK) return rv;
    if(g_mock.login_role==0U) return CKR_USER_NOT_LOGGED_IN;
    rv=mock_trace_mechanism(pMechanism);
    if(rv!=CKR_OK) return rv;
    mock_object_t pub;
    mock_object_t priv;
    memset(&pub,0,sizeof(pub));
    memset(&priv,0,sizeof(priv));
    pub.cls=CKO_PUBLIC_KEY;
    pub.token_object=true;
    pub.modifiable=CK_TRUE;
    pub.copyable=CK_TRUE;
    pub.destroyable=CK_TRUE;
    priv.cls=CKO_PRIVATE_KEY;
    priv.token_object=true;
    priv.private_object=true;
    priv.sensitive=CK_TRUE;
    priv.modifiable=CK_TRUE;
    priv.destroyable=CK_TRUE;
    CK_ULONG modulus_bits=2048U;
    const uint8_t default_exponent[]={0x01U,0x00U,0x01U};
    for(CK_ULONG i=0;i<ulPublicKeyAttributeCount;i++)
    {
        rv=mock_check_template_type(pPublicKeyTemplate[i].type);
        if(rv!=CKR_OK) return rv;
        if(pPublicKeyTemplate[i].type==CKA_MODULUS_BITS)
        {
            if(pPublicKeyTemplate[i].ulValueLen!=sizeof(CK_ULONG)) return CKR_ATTRIBUTE_VALUE_INVALID;
            modulus_bits=*(const CK_ULONG *)pPublicKeyTemplate[i].pValue;
        }
    }
    mock_apply_common_template(pPublicKeyTemplate,ulPublicKeyAttributeCount,&pub,NULL);
    mock_apply_common_template(pPrivateKeyTemplate,ulPrivateKeyAttributeCount,&priv,NULL);
    uint64_t seed=g_mock.counter++;
    seed=mock_mix(seed,(const uint8_t *)&pMechanism->mechanism,sizeof(pMechanism->mechanism));
    if(pMechanism->mechanism==CKM_RSA_PKCS_KEY_PAIR_GEN)
    {
        pub.key_type=CKK_RSA;
        priv.key_type=CKK_RSA;
        if((modulus_bits<512U)||(modulus_bits>8192U)||((modulus_bits%8U)!=0U)) return CKR_KEY_SIZE_RANGE;
        size_t bytes=(size_t)(modulus_bits/8U);
        if(bytes>sizeof(pub.modulus)) return CKR_KEY_SIZE_RANGE;
        mock_expand(mock_mix(seed,(const uint8_t *)"RSA-N",5U),pub.modulus,bytes);
        pub.modulus[0]|=0x80U;
        pub.modulus[bytes-1U]|=0x01U;
        pub.modulus_len=bytes;
        const uint8_t *exp=default_exponent;
        size_t exp_len=sizeof(default_exponent);
        for(CK_ULONG i=0;i<ulPublicKeyAttributeCount;i++)
        {
            if((pPublicKeyTemplate[i].type==CKA_PUBLIC_EXPONENT) &&
                    (pPublicKeyTemplate[i].pValue!=NULL) &&
                    (pPublicKeyTemplate[i].ulValueLen<=sizeof(pub.public_exponent)))
            {
                memcpy(pub.public_exponent,pPublicKeyTemplate[i].pValue,(size_t)pPublicKeyTemplate[i].ulValueLen);
                pub.public_exponent_len=pPublicKeyTemplate[i].ulValueLen;
            }
        }
        if(pub.public_exponent_len==0U)
        {
            memcpy(pub.public_exponent,exp,exp_len);
            pub.public_exponent_len=exp_len;
        }
        memcpy(priv.modulus,pub.modulus,bytes);
        priv.modulus_len=bytes;
        memcpy(priv.public_exponent,pub.public_exponent,pub.public_exponent_len);
        priv.public_exponent_len=pub.public_exponent_len;
        mock_expand(mock_mix(seed,(const uint8_t *)"RSA-D",5U),priv.private_exponent,bytes);
        priv.private_exponent[0]|=0x80U;
        priv.private_exponent[bytes-1U]|=0x01U;
        priv.private_exponent_len=bytes;
        mock_expand(mock_mix(seed,(const uint8_t *)"RSA-V",5U),priv.value,bytes);
        priv.value_len=(CK_ULONG)bytes;
    }
    else if((pMechanism->mechanism==CKM_EC_KEY_PAIR_GEN) ||
            (pMechanism->mechanism==CKM_EC_EDWARDS_KEY_PAIR_GEN) ||
            (pMechanism->mechanism==CKM_EC_MONTGOMERY_KEY_PAIR_GEN))
    {
        if(pub.ec_params_len==0U)
        {
            return CKR_TEMPLATE_INCOMPLETE;
        }
        if(priv.ec_params_len==0U)
        {
            memcpy(priv.ec_params,pub.ec_params,pub.ec_params_len);
            priv.ec_params_len=pub.ec_params_len;
        }
        if(pMechanism->mechanism==CKM_EC_KEY_PAIR_GEN)
        {
            pub.key_type=CKK_EC;
            priv.key_type=CKK_EC;
            size_t bytes=mock_curve_bytes_from_params(pub.ec_params,pub.ec_params_len);
            uint8_t point_raw[160];
            point_raw[0]=0x04U;
            size_t point_len=1U+2U*bytes;
            static const uint8_t p256_generator[65]={
                0x04U,
                0x6b,0x17,0xd1,0xf2,0xe1,0x2c,0x42,0x47,0xf8,0xbc,0xe6,0xe5,0x63,0xa4,0x40,0xf2,
                0x77,0x03,0x7d,0x81,0x2d,0xeb,0x33,0xa0,0xf4,0xa1,0x39,0x45,0xd8,0x98,0xc2,0x96,
                0x4f,0xe3,0x42,0xe2,0xfe,0x1a,0x7f,0x9b,0x8e,0xe7,0xeb,0x4a,0x7c,0x0f,0x9e,0x16,
                0x2b,0xce,0x33,0x57,0x6b,0x31,0x5e,0xce,0xcb,0xb6,0x40,0x68,0x37,0xbf,0x51,0xf5
            };
            static const uint8_t p384_generator[]={
                0x04U,
                0xAA,0x87,0xCA,0x22,0xBE,0x8B,0x05,0x37,0x8E,0xB1,0xC7,0x1E,0xF3,0x20,0xAD,0x74,
                0x6E,0x1D,0x3B,0x62,0x8B,0xA7,0x9B,0x98,0x59,0xF7,0x41,0xE0,0x82,0x54,0x2A,0x38,
                0x55,0x02,0xF2,0x5D,0xBF,0x55,0x29,0x6C,0x3A,0x54,0x5E,0x38,0x72,0x76,0x0A,0xB7,
                0x36,0x17,0xDE,0x4A,0x96,0x26,0x2C,0x6F,0x5D,0x9E,0x98,0xBF,0x92,0x92,0xDC,0x29,
                0xF8,0xF4,0x1D,0xBD,0x28,0x9A,0x14,0x7C,0xE9,0xDA,0x31,0x13,0xB5,0xF0,0xB8,0xC0,
                0x0A,0x60,0xB1,0xCE,0x1D,0x7E,0x81,0x9D,0x7A,0x43,0x1D,0x7C,0x90,0xEA,0x0E,0x5F
            };
            static const uint8_t p521_generator[]={
                0x04U,
                0x00,0xC6,0x85,0x8E,0x06,0xB7,0x04,0x04,0xE9,0xCD,0x9E,0x3E,0xCB,0x66,0x23,0x95,
                0xB4,0x42,0x9C,0x64,0x81,0x39,0x05,0x3F,0xB5,0x21,0xF8,0x28,0xAF,0x60,0x6B,0x4D,
                0x3D,0xBA,0xA1,0x4B,0x5E,0x77,0xEF,0xE7,0x59,0x28,0xFE,0x1D,0xC1,0x27,0xA2,0xFF,
                0xA8,0xDE,0x33,0x48,0xB3,0xC1,0x85,0x6A,0x42,0x9B,0xF9,0x7E,0x7E,0x31,0xC2,0xE5,
                0xBD,0x66,0x01,0x18,0x39,0x29,0x6A,0x78,0x9A,0x3B,0xC0,0x04,0x5C,0x8A,0x5F,0xB4,
                0x2C,0x7D,0x1B,0xD9,0x98,0xF5,0x44,0x49,0x57,0x9B,0x44,0x68,0x17,0xAF,0xBD,0x17,
                0x27,0x3E,0x66,0x2C,0x97,0xEE,0x72,0x99,0x5E,0xF4,0x26,0x40,0xC5,0x50,0xB9,0x01,
                0x3F,0xAD,0x07,0x61,0x35,0x3C,0x70,0x86,0xA2,0x72,0xC2,0x40,0x88,0xBE,0x94,0x76,
                0x9F,0xD1,0x66,0x50
            };
            if(mock_oid_is_p256(pub.ec_params,pub.ec_params_len) && (bytes==32U))
            {
                memcpy(point_raw,p256_generator,sizeof(p256_generator));
                point_len=sizeof(p256_generator);
            }
            else if((bytes==48U) && true)
            {
                memcpy(point_raw,p384_generator,sizeof(p384_generator));
                point_len=sizeof(p384_generator);
            }
            else if((bytes==66U) && true)
            {
                memcpy(point_raw,p521_generator,sizeof(p521_generator));
                point_len=sizeof(p521_generator);
            }
            else
            {
                uint8_t temp[160];
                mock_expand(mock_mix(seed,(const uint8_t *)"EC-P",4U),temp,2U*bytes);
                for(size_t i=0;i<2U*bytes;i++) point_raw[1U+i]=(temp[i]==0U)?1U:temp[i];
            }
            mock_der_wrap(point_raw,point_len,pub.ec_point,&pub.ec_point_len);
            memcpy(priv.ec_point,pub.ec_point,pub.ec_point_len);
            priv.ec_point_len=pub.ec_point_len;
            mock_expand(mock_mix(seed,(const uint8_t *)"EC-K",4U),priv.value,bytes);
            priv.value[0]|=0x40U;
            priv.value_len=(CK_ULONG)bytes;
        }
        else if(pMechanism->mechanism==CKM_EC_EDWARDS_KEY_PAIR_GEN)
        {
            pub.key_type=CKK_EC_EDWARDS;
            priv.key_type=CKK_EC_EDWARDS;
            size_t bytes=mock_oid_is_ed448(pub.ec_params,pub.ec_params_len)?57U:32U;
            uint8_t point_raw[64];
            mock_expand(mock_mix(seed,(const uint8_t *)"ED-P",4U),point_raw,bytes);
            for(size_t i=0;i<bytes;i++) if(point_raw[i]==0U) point_raw[i]=(uint8_t)(i+1U);
            mock_der_wrap(point_raw,bytes,pub.ec_point,&pub.ec_point_len);
            memcpy(priv.ec_point,pub.ec_point,pub.ec_point_len);
            priv.ec_point_len=pub.ec_point_len;
            mock_expand(mock_mix(seed,(const uint8_t *)"ED-K",4U),priv.value,bytes);
            priv.value_len=(CK_ULONG)bytes;
        }
        else
        {
            pub.key_type=CKK_EC_MONTGOMERY;
            priv.key_type=CKK_EC_MONTGOMERY;
            size_t bytes=mock_oid_is_x448(pub.ec_params,pub.ec_params_len)?56U:32U;
            uint8_t point_raw[64];
            mock_expand(mock_mix(seed,(const uint8_t *)"XM-P",4U),point_raw,bytes);
            for(size_t i=0;i<bytes;i++) if(point_raw[i]==0U) point_raw[i]=(uint8_t)(i+1U);
            memcpy(pub.ec_point,point_raw,bytes);
            pub.ec_point_len=(CK_ULONG)bytes;
            memcpy(priv.ec_point,point_raw,bytes);
            priv.ec_point_len=(CK_ULONG)bytes;
            mock_expand(mock_mix(seed,(const uint8_t *)"XM-K",4U),priv.value,bytes);
            priv.value_len=(CK_ULONG)bytes;
        }
    }
    else if((pMechanism->mechanism==CKM_ML_DSA_KEY_PAIR_GEN) ||
            (pMechanism->mechanism==CKM_SLH_DSA_KEY_PAIR_GEN) ||
            (pMechanism->mechanism==CKM_FALCON_KEY_PAIR_GEN) ||
            (pMechanism->mechanism==CKM_ML_KEM_KEY_PAIR_GEN) ||
            (pMechanism->mechanism==CKM_HSS_KEY_PAIR_GEN) ||
            (pMechanism->mechanism==CKM_XMSS_KEY_PAIR_GEN) ||
            (pMechanism->mechanism==CKM_LMS_KEY_PAIR_GEN))
    {
        CK_KEY_TYPE pq_type=CKK_ML_DSA;
        CK_ULONG default_param=CKP_ML_DSA_65;
        if(pMechanism->mechanism==CKM_SLH_DSA_KEY_PAIR_GEN)
        {
            pq_type=CKK_SLH_DSA; default_param=CKP_SLH_DSA_SHA2_128S;
        }
        else if(pMechanism->mechanism==CKM_FALCON_KEY_PAIR_GEN)
        {
            pq_type=CKK_FALCON; default_param=CKP_FALCON_512;
        }
        else if(pMechanism->mechanism==CKM_ML_KEM_KEY_PAIR_GEN)
        {
            pq_type=CKK_ML_KEM; default_param=CKP_ML_KEM_768;
        }
        else if(pMechanism->mechanism==CKM_HSS_KEY_PAIR_GEN)
        {
            pq_type=CKK_HSS; default_param=0U;
        }
        else if(pMechanism->mechanism==CKM_XMSS_KEY_PAIR_GEN)
        {
            pq_type=CKK_XMSS; default_param=0U;
        }
        else if(pMechanism->mechanism==CKM_LMS_KEY_PAIR_GEN)
        {
            pq_type=CKK_LMS; default_param=0U;
        }
        pub.key_type=pq_type;
        priv.key_type=pq_type;
        pub.parameter_set=priv.parameter_set=pub.parameter_set?pub.parameter_set:default_param;
        uint8_t public_value[64];
        uint8_t private_value[64];
        mock_expand(mock_mix(seed,(const uint8_t *)"PQ-PUB",6U),public_value,sizeof(public_value));
        mock_expand(mock_mix(seed,(const uint8_t *)"PQ-PRIV",7U),private_value,sizeof(private_value));
        memcpy(pub.value,public_value,sizeof(public_value)); pub.value_len=sizeof(public_value);
        memcpy(pub.ec_point,public_value,sizeof(public_value)); pub.ec_point_len=sizeof(public_value);
        memcpy(priv.value,private_value,sizeof(private_value)); priv.value_len=sizeof(private_value);
        memcpy(priv.ec_point,public_value,sizeof(public_value)); priv.ec_point_len=sizeof(public_value);
    }
    else
    {
        return CKR_MECHANISM_INVALID;
    }
    CK_OBJECT_HANDLE pub_handle=mock_alloc_object(session,session->slot,&pub);
    if(pub_handle==CK_INVALID_HANDLE) return CKR_DEVICE_MEMORY;
    CK_OBJECT_HANDLE priv_handle=mock_alloc_object(session,session->slot,&priv);
    if(priv_handle==CK_INVALID_HANDLE) return CKR_DEVICE_MEMORY;
    *phPublicKey=pub_handle;
    *phPrivateKey=priv_handle;
    return CKR_OK;
}

static CK_RV mock_C_WrapKey(CK_SESSION_HANDLE hSession,CK_MECHANISM_PTR pMechanism,
        CK_OBJECT_HANDLE hWrappingKey,CK_OBJECT_HANDLE hKey,CK_BYTE_PTR pWrappedKey,
        CK_ULONG_PTR pulWrappedKeyLen)
{
    CK_RV begin=mock_begin();
    if(begin!=CKR_OK) return begin;
    if(mock_fault(HHSM_PKCS11_MOCK_FAULT_WRAP)) return CKR_GENERAL_ERROR;
    if((pMechanism==NULL) || (pulWrappedKeyLen==NULL)) return CKR_ARGUMENTS_BAD;
    mock_session_t *session=NULL;
    CK_RV rv=mock_get_session_rw(hSession,&session);
    if(rv!=CKR_OK) return rv;
    rv=mock_trace_mechanism(pMechanism);
    if(rv!=CKR_OK) return rv;
    mock_object_t *wrapping=mock_find_object_in_session(session,hWrappingKey);
    if(wrapping==NULL) return CKR_WRAPPING_KEY_HANDLE_INVALID;
    if(!wrapping->can_wrap) return CKR_KEY_FUNCTION_NOT_PERMITTED;
    mock_object_t *target=mock_find_object_in_session(session,hKey);
    if(target==NULL) return CKR_KEY_HANDLE_INVALID;
    if(!target->extractable || target->never_extractable) return CKR_KEY_UNEXTRACTABLE;
    uint8_t temp[2048];
    size_t temp_len=0U;
    if((pMechanism->mechanism==CKM_AES_KEY_WRAP) || (pMechanism->mechanism==CKM_AES_KEY_WRAP_PAD))
    {
        if((target->value_len+8U)>sizeof(temp)) return CKR_KEY_SIZE_RANGE;
        if(!mock_handle_wrap_encrypt(wrapping,target->value,target->value_len,temp,&temp_len)) return CKR_KEY_SIZE_RANGE;
    }
    else if((pMechanism->mechanism==CKM_RSA_PKCS_OAEP) || (pMechanism->mechanism==CKM_RSA_PKCS))
    {
        if(wrapping->modulus_len<32U) return CKR_KEY_SIZE_RANGE;
        size_t max_len=wrapping->modulus_len-12U;
        if(target->value_len>max_len) return CKR_KEY_SIZE_RANGE;
        temp_len=wrapping->modulus_len;
        uint64_t seed=0x99887766ULL;
        seed=mock_mix(seed,wrapping->modulus,wrapping->modulus_len);
        if(pMechanism->mechanism==CKM_RSA_PKCS_OAEP)
        {
            seed=mock_mix(seed,g_mock.trace.oaep_label,g_mock.trace.oaep_label_length);
        }
        uint64_t stream_seed=seed;
        seed=mock_mix(seed,target->value,target->value_len);
        memset(temp,0,temp_len);
        uint8_t stream[512];
        mock_xor_stream(&stream_seed,NULL,stream,sizeof(stream));
        for(CK_ULONG i=0;i<target->value_len;i++) temp[i]=(uint8_t)(target->value[i]^stream[i]);
        uint32_t len32=target->value_len;
        temp[temp_len-12U]=(uint8_t)len32;
        temp[temp_len-11U]=(uint8_t)(len32>>8U);
        temp[temp_len-10U]=(uint8_t)(len32>>16U);
        temp[temp_len-9U]=(uint8_t)(len32>>24U);
        uint8_t check[8];
        mock_expand(seed,check,8U);
        memcpy(temp+temp_len-8U,check,8U);
    }
    else
    {
        return CKR_MECHANISM_INVALID;
    }
    if(pWrappedKey==NULL)
    {
        *pulWrappedKeyLen=(CK_ULONG)temp_len;
        return CKR_OK;
    }
    if(*pulWrappedKeyLen<temp_len)
    {
        *pulWrappedKeyLen=(CK_ULONG)temp_len;
        return CKR_BUFFER_TOO_SMALL;
    }
    memcpy(pWrappedKey,temp,temp_len);
    *pulWrappedKeyLen=(CK_ULONG)temp_len;
    return CKR_OK;
}

static CK_RV mock_C_UnwrapKey(CK_SESSION_HANDLE hSession,CK_MECHANISM_PTR pMechanism,
        CK_OBJECT_HANDLE hUnwrappingKey,CK_BYTE_PTR pWrappedKey,CK_ULONG ulWrappedKeyLen,
        CK_ATTRIBUTE_PTR pTemplate,CK_ULONG ulAttributeCount,CK_OBJECT_HANDLE_PTR phKey)
{
    CK_RV begin=mock_begin();
    if(begin!=CKR_OK) return begin;
    if(mock_fault(HHSM_PKCS11_MOCK_FAULT_UNWRAP)) return CKR_GENERAL_ERROR;
    if((pMechanism==NULL) || (pWrappedKey==NULL) || (phKey==NULL)) return CKR_ARGUMENTS_BAD;
    mock_session_t *session=NULL;
    CK_RV rv=mock_get_session_rw(hSession,&session);
    if(rv!=CKR_OK) return rv;
    rv=mock_trace_mechanism(pMechanism);
    if(rv!=CKR_OK) return rv;
    mock_object_t *unwrapping=mock_find_object_in_session(session,hUnwrappingKey);
    if(unwrapping==NULL) return CKR_UNWRAPPING_KEY_HANDLE_INVALID;
    if(!unwrapping->can_unwrap) return CKR_KEY_FUNCTION_NOT_PERMITTED;
    uint8_t plain[2048];
    size_t plain_len=0U;
    if((pMechanism->mechanism==CKM_AES_KEY_WRAP) || (pMechanism->mechanism==CKM_AES_KEY_WRAP_PAD))
    {
        if(ulWrappedKeyLen<8U) return CKR_WRAPPED_KEY_LEN_RANGE;
        if(!mock_handle_wrap_decrypt(unwrapping,pWrappedKey,(size_t)ulWrappedKeyLen,plain,&plain_len))
        {
            return CKR_WRAPPED_KEY_INVALID;
        }
    }
    else if((pMechanism->mechanism==CKM_RSA_PKCS_OAEP) || (pMechanism->mechanism==CKM_RSA_PKCS))
    {
        if((ulWrappedKeyLen!=unwrapping->modulus_len) || (unwrapping->modulus_len<32U))
        {
            return CKR_WRAPPED_KEY_LEN_RANGE;
        }
        uint32_t len32=(uint32_t)pWrappedKey[ulWrappedKeyLen-12U] |
                        ((uint32_t)pWrappedKey[ulWrappedKeyLen-11U]<<8U) |
                        ((uint32_t)pWrappedKey[ulWrappedKeyLen-10U]<<16U) |
                        ((uint32_t)pWrappedKey[ulWrappedKeyLen-9U]<<24U);
        if(len32>(ulWrappedKeyLen-12U)) return CKR_WRAPPED_KEY_INVALID;
        uint64_t seed=0x99887766ULL;
        seed=mock_mix(seed,unwrapping->modulus,unwrapping->modulus_len);
        if(pMechanism->mechanism==CKM_RSA_PKCS_OAEP)
        {
            seed=mock_mix(seed,g_mock.trace.oaep_label,g_mock.trace.oaep_label_length);
        }
        uint64_t stream_seed=seed;
        uint8_t stream[512];
        mock_xor_stream(&stream_seed,NULL,stream,sizeof(stream));
        plain_len=len32;
        for(size_t i=0;i<plain_len;i++) plain[i]=(uint8_t)(pWrappedKey[i]^stream[i]);
        /* 校验流由相同seed生成；需要重新用未变动seed验证check。 */
        uint64_t seed2=0x99887766ULL;
        seed2=mock_mix(seed2,unwrapping->modulus,unwrapping->modulus_len);
        if(pMechanism->mechanism==CKM_RSA_PKCS_OAEP)
        {
            seed2=mock_mix(seed2,g_mock.trace.oaep_label,g_mock.trace.oaep_label_length);
        }
        seed2=mock_mix(seed2,plain,plain_len);
        uint8_t check[8];
        mock_expand(seed2,check,8U);
        if(memcmp(check,pWrappedKey+ulWrappedKeyLen-8U,8U)!=0)
        {
            memset(plain,0,sizeof(plain));
            return CKR_WRAPPED_KEY_INVALID;
        }
    }
    else
    {
        return CKR_MECHANISM_INVALID;
    }
    mock_object_t object;
    memset(&object,0,sizeof(object));
    object.cls=CKO_SECRET_KEY;
    object.token_object=true;
    object.private_object=true;
    object.sensitive=CK_TRUE;
    object.modifiable=CK_TRUE;
    object.copyable=CK_TRUE;
    object.destroyable=CK_TRUE;
    object.key_type=CKK_GENERIC_SECRET;
    CK_BBOOL has_key_type=CK_FALSE;
    for(CK_ULONG i=0;i<ulAttributeCount;i++)
    {
        rv=mock_check_template_type(pTemplate[i].type);
        if(rv!=CKR_OK) return rv;
        if(pTemplate[i].type==CKA_KEY_TYPE) has_key_type=CK_TRUE;
    }
    mock_apply_common_template(pTemplate,ulAttributeCount,&object,NULL);
    object.cls=CKO_SECRET_KEY;
    (void)has_key_type;
    if(plain_len>sizeof(object.value)) return CKR_KEY_SIZE_RANGE;
    if((object.value_len_attr!=0U) && ((size_t)object.value_len_attr!=plain_len))
    {
        memset(plain,0,sizeof(plain));
        return CKR_WRAPPED_KEY_LEN_RANGE;
    }
    memcpy(object.value,plain,plain_len);
    object.value_len=(CK_ULONG)plain_len;
    object.value_len_attr=(CK_ULONG)plain_len;
    memset(plain,0,sizeof(plain));
    CK_OBJECT_HANDLE handle=mock_alloc_object(session,session->slot,&object);
    if(handle==CK_INVALID_HANDLE) return CKR_DEVICE_MEMORY;
    *phKey=handle;
    return CKR_OK;
}

static CK_RV mock_C_DeriveKey(CK_SESSION_HANDLE hSession,CK_MECHANISM_PTR pMechanism,
        CK_OBJECT_HANDLE hBaseKey,CK_ATTRIBUTE_PTR pTemplate,CK_ULONG ulAttributeCount,
        CK_OBJECT_HANDLE_PTR phKey)
{
    CK_RV begin=mock_begin();
    if(begin!=CKR_OK) return begin;
    if(mock_fault(HHSM_PKCS11_MOCK_FAULT_DERIVE)) return CKR_GENERAL_ERROR;
    if((pMechanism==NULL) || (phKey==NULL)) return CKR_ARGUMENTS_BAD;
    mock_session_t *session=NULL;
    CK_RV rv=mock_get_session_rw(hSession,&session);
    if(rv!=CKR_OK) return rv;
    if(g_mock.login_role==0U) return CKR_USER_NOT_LOGGED_IN;
    rv=mock_trace_mechanism(pMechanism);
    if(rv!=CKR_OK) return rv;
    mock_object_t *base=mock_find_object_in_session(session,hBaseKey);
    if(base==NULL) return CKR_KEY_HANDLE_INVALID;
    if(!base->can_derive) return CKR_KEY_FUNCTION_NOT_PERMITTED;
    uint8_t derived[256];
    size_t derived_len=32U;
    CK_ULONG value_len_attr=0U;
    CK_KEY_TYPE key_type=CKK_GENERIC_SECRET;
    for(CK_ULONG i=0;i<ulAttributeCount;i++)
    {
        rv=mock_check_template_type(pTemplate[i].type);
        if(rv!=CKR_OK) return rv;
        if(pTemplate[i].type==CKA_VALUE_LEN)
        {
            if(pTemplate[i].ulValueLen!=sizeof(CK_ULONG)) return CKR_ATTRIBUTE_VALUE_INVALID;
            value_len_attr=*(const CK_ULONG *)pTemplate[i].pValue;
        }
        if(pTemplate[i].type==CKA_KEY_TYPE)
        {
            if(pTemplate[i].ulValueLen!=sizeof(CK_KEY_TYPE)) return CKR_ATTRIBUTE_VALUE_INVALID;
            key_type=*(const CK_KEY_TYPE *)pTemplate[i].pValue;
        }
    }
    if(value_len_attr>0U) derived_len=(size_t)value_len_attr;
    if((derived_len==0U)||(derived_len>sizeof(derived))) return CKR_KEY_SIZE_RANGE;
    if(pMechanism->mechanism==CKM_ECDH1_DERIVE)
    {
        if((pMechanism->pParameter==NULL) || (pMechanism->ulParameterLen!=sizeof(CK_ECDH1_DERIVE_PARAMS)))
        {
            return CKR_MECHANISM_PARAM_INVALID;
        }
        const CK_ECDH1_DERIVE_PARAMS *ecdh=(const CK_ECDH1_DERIVE_PARAMS *)pMechanism->pParameter;
        if((ecdh->pPublicData==NULL) || (ecdh->ulPublicDataLen==0U)) return CKR_MECHANISM_PARAM_INVALID;
        uint8_t point_a[512];
        size_t point_a_len=0U;
        const uint8_t *point_b=ecdh->pPublicData;
        size_t point_b_len=(size_t)ecdh->ulPublicDataLen;
        if((base->key_type==CKK_EC) || (base->key_type==CKK_EC_EDWARDS))
        {
            const uint8_t *raw=mock_der_unwrap(base->ec_point,base->ec_point_len,&point_a_len);
            if(point_a_len>sizeof(point_a)) return CKR_DEVICE_ERROR;
            memcpy(point_a,raw,point_a_len);
        }
        else
        {
            if(base->ec_point_len>sizeof(point_a)) return CKR_DEVICE_ERROR;
            memcpy(point_a,base->ec_point,base->ec_point_len);
            point_a_len=base->ec_point_len;
        }
        uint64_t seed=0xEC0F00DULL;
        /* 排序两个公钥点以保证双方派生一致。 */
        int cmp=0;
        size_t min_len=point_a_len<point_b_len?point_a_len:point_b_len;
        cmp=memcmp(point_a,point_b,min_len);
        if(cmp==0) cmp=(point_a_len<point_b_len)?-1:((point_a_len>point_b_len)?1:0);
        if(cmp<=0)
        {
            seed=mock_mix(seed,point_a,point_a_len);
            seed=mock_mix(seed,point_b,point_b_len);
        }
        else
        {
            seed=mock_mix(seed,point_b,point_b_len);
            seed=mock_mix(seed,point_a,point_a_len);
        }
        mock_expand(seed,derived,derived_len);
    }
    else if(pMechanism->mechanism==CKM_HKDF_DERIVE)
    {
        if((pMechanism->pParameter==NULL) || (pMechanism->ulParameterLen!=sizeof(CK_HKDF_PARAMS)))
        {
            return CKR_MECHANISM_PARAM_INVALID;
        }
        const CK_HKDF_PARAMS *hkdf=(const CK_HKDF_PARAMS *)pMechanism->pParameter;
        uint64_t seed=0x48BDF00DULL;
        seed=mock_mix(seed,base->value,base->value_len);
        seed=mock_mix(seed,hkdf->pSalt,(size_t)hkdf->ulSaltLen);
        seed=mock_mix(seed,hkdf->pInfo,(size_t)hkdf->ulInfoLen);
        seed=mock_mix(seed,(const uint8_t *)&hkdf->prfHashMechanism,sizeof(hkdf->prfHashMechanism));
        mock_expand(seed,derived,derived_len);
    }
    else
    {
        return CKR_MECHANISM_INVALID;
    }
    mock_object_t object;
    memset(&object,0,sizeof(object));
    object.cls=CKO_SECRET_KEY;
    object.token_object=true;
    object.private_object=true;
    object.sensitive=CK_TRUE;
    object.modifiable=CK_TRUE;
    object.copyable=CK_TRUE;
    object.destroyable=CK_TRUE;
    object.key_type=key_type;
    mock_apply_common_template(pTemplate,ulAttributeCount,&object,NULL);
    object.cls=CKO_SECRET_KEY;
    object.key_type=key_type;
    if(derived_len>sizeof(object.value)) return CKR_KEY_SIZE_RANGE;
    memcpy(object.value,derived,derived_len);
    object.value_len=(CK_ULONG)derived_len;
    object.value_len_attr=(CK_ULONG)derived_len;
    CK_OBJECT_HANDLE handle=mock_alloc_object(session,session->slot,&object);
    if(handle==CK_INVALID_HANDLE) return CKR_DEVICE_MEMORY;
    *phKey=handle;
    return CKR_OK;
}

static CK_RV mock_C_SeedRandom(CK_SESSION_HANDLE hSession,CK_BYTE_PTR pSeed,CK_ULONG ulSeedLen)
{
    CK_RV begin=mock_begin();
    if(begin!=CKR_OK) return begin;
    mock_session_t *session=NULL;
    CK_RV rv=mock_get_session(hSession,&session);
    if(rv!=CKR_OK) return rv;
    if((pSeed!=NULL)&&(ulSeedLen>0U))
    {
        g_mock.counter=mock_mix(g_mock.counter,pSeed,(size_t)ulSeedLen);
    }
    return CKR_OK;
}

static CK_RV mock_C_GenerateRandom(CK_SESSION_HANDLE hSession,CK_BYTE_PTR RandomData,CK_ULONG ulRandomLen)
{
    CK_RV begin=mock_begin();
    if(begin!=CKR_OK) return begin;
    if(mock_fault(HHSM_PKCS11_MOCK_FAULT_RANDOM)) return CKR_GENERAL_ERROR;
    mock_session_t *session=NULL;
    CK_RV rv=mock_get_session(hSession,&session);
    if(rv!=CKR_OK) return rv;
    if(RandomData==NULL) return CKR_ARGUMENTS_BAD;
    uint64_t seed=g_mock.counter++;
    seed=mock_mix(seed,(const uint8_t *)"RNG",3U);
    mock_expand(seed,RandomData,(size_t)ulRandomLen);
    for(CK_ULONG i=0;i<ulRandomLen;i++) if(RandomData[i]==0U) RandomData[i]=(uint8_t)(i+1U);
    return CKR_OK;
}

static CK_RV mock_C_GetFunctionStatus(CK_SESSION_HANDLE hSession) { (void)hSession; return CKR_FUNCTION_NOT_PARALLEL; }
static CK_RV mock_C_CancelFunction(CK_SESSION_HANDLE hSession) { (void)hSession; return CKR_FUNCTION_NOT_PARALLEL; }
static CK_RV mock_C_WaitForSlotEvent(CK_FLAGS flags,CK_SLOT_ID_PTR pSlot,CK_VOID_PTR pReserved)
{
    (void)flags; (void)pSlot; (void)pReserved;
    return CKR_NO_EVENT;
}

static CK_RV mock_C_GetOperationState(CK_SESSION_HANDLE hSession,CK_BYTE_PTR pOperationState,
        CK_ULONG_PTR pulOperationStateLen)
{
    (void)hSession; (void)pOperationState;
    if(pulOperationStateLen!=NULL) *pulOperationStateLen=0U;
    return CKR_FUNCTION_NOT_SUPPORTED;
}

static CK_RV mock_C_SetOperationState(CK_SESSION_HANDLE hSession,CK_BYTE_PTR pOperationState,
        CK_ULONG ulOperationStateLen,CK_OBJECT_HANDLE hEncryptionKey,CK_OBJECT_HANDLE hAuthenticationKey)
{
    (void)hSession; (void)pOperationState; (void)ulOperationStateLen;
    (void)hEncryptionKey; (void)hAuthenticationKey;
    return CKR_FUNCTION_NOT_SUPPORTED;
}

static CK_RV mock_C_SignRecoverInit(CK_SESSION_HANDLE hSession,CK_MECHANISM_PTR pMechanism,CK_OBJECT_HANDLE hKey)
{
    (void)hSession; (void)pMechanism; (void)hKey;
    return CKR_FUNCTION_NOT_SUPPORTED;
}

static CK_RV mock_C_SignRecover(CK_SESSION_HANDLE hSession,CK_BYTE_PTR pData,CK_ULONG ulDataLen,
        CK_BYTE_PTR pSignature,CK_ULONG_PTR pulSignatureLen)
{
    (void)hSession; (void)pData; (void)ulDataLen; (void)pSignature; (void)pulSignatureLen;
    return CKR_FUNCTION_NOT_SUPPORTED;
}

static CK_RV mock_C_VerifyRecoverInit(CK_SESSION_HANDLE hSession,CK_MECHANISM_PTR pMechanism,CK_OBJECT_HANDLE hKey)
{
    (void)hSession; (void)pMechanism; (void)hKey;
    return CKR_FUNCTION_NOT_SUPPORTED;
}

static CK_RV mock_C_VerifyRecover(CK_SESSION_HANDLE hSession,CK_BYTE_PTR pSignature,CK_ULONG ulSignatureLen,
        CK_BYTE_PTR pData,CK_ULONG_PTR pulDataLen)
{
    (void)hSession; (void)pSignature; (void)ulSignatureLen; (void)pData; (void)pulDataLen;
    return CKR_FUNCTION_NOT_SUPPORTED;
}

static CK_RV mock_C_DigestEncryptUpdate(CK_SESSION_HANDLE hSession,CK_BYTE_PTR pPart,CK_ULONG ulPartLen,
        CK_BYTE_PTR pEncryptedPart,CK_ULONG_PTR pulEncryptedPartLen)
{
    (void)hSession; (void)pPart; (void)ulPartLen; (void)pEncryptedPart; (void)pulEncryptedPartLen;
    return CKR_FUNCTION_NOT_SUPPORTED;
}

static CK_RV mock_C_DecryptDigestUpdate(CK_SESSION_HANDLE hSession,CK_BYTE_PTR pEncryptedPart,
        CK_ULONG ulEncryptedPartLen,CK_BYTE_PTR pPart,CK_ULONG_PTR pulPartLen)
{
    (void)hSession; (void)pEncryptedPart; (void)ulEncryptedPartLen; (void)pPart; (void)pulPartLen;
    return CKR_FUNCTION_NOT_SUPPORTED;
}

static CK_RV mock_C_SignEncryptUpdate(CK_SESSION_HANDLE hSession,CK_BYTE_PTR pPart,CK_ULONG ulPartLen,
        CK_BYTE_PTR pEncryptedPart,CK_ULONG_PTR pulEncryptedPartLen)
{
    (void)hSession; (void)pPart; (void)ulPartLen; (void)pEncryptedPart; (void)pulEncryptedPartLen;
    return CKR_FUNCTION_NOT_SUPPORTED;
}

static CK_RV mock_C_DecryptVerifyUpdate(CK_SESSION_HANDLE hSession,CK_BYTE_PTR pEncryptedPart,
        CK_ULONG ulEncryptedPartLen,CK_BYTE_PTR pPart,CK_ULONG_PTR pulPartLen)
{
    (void)hSession; (void)pEncryptedPart; (void)ulEncryptedPartLen; (void)pPart; (void)pulPartLen;
    return CKR_FUNCTION_NOT_SUPPORTED;
}

static CK_RV mock_get_function_list(CK_FUNCTION_LIST_PTR_PTR ppFunctionList)
{
    mock_ensure();
    if(ppFunctionList==NULL) return CKR_ARGUMENTS_BAD;
    g_function_list.version.major=g_mock.version_major;
    g_function_list.version.minor=g_mock.version_minor;
    *ppFunctionList=&g_function_list;
    return CKR_OK;
}

#if !defined(HHSM_PKCS11_MOCK_NO_ENTRY)
HHSM_PKCS11_MOCK_EXPORT CK_RV C_GetFunctionList(CK_FUNCTION_LIST_PTR_PTR ppFunctionList)
{
    return mock_get_function_list(ppFunctionList);
}
#endif

static CK_FUNCTION_LIST g_function_list=
{
    {2U,40U},
    mock_C_Initialize,
    mock_C_Finalize,
    mock_C_GetInfo,
    mock_get_function_list,
    mock_C_GetSlotList,
    mock_C_GetSlotInfo,
    mock_C_GetTokenInfo,
    mock_C_GetMechanismList,
    mock_C_GetMechanismInfo,
    mock_C_InitToken,
    mock_C_InitPIN,
    mock_C_SetPIN,
    mock_C_OpenSession,
    mock_C_CloseSession,
    mock_C_CloseAllSessions,
    mock_C_GetSessionInfo,
    mock_C_GetOperationState,
    mock_C_SetOperationState,
    mock_C_Login,
    mock_C_Logout,
    mock_C_CreateObject,
    mock_C_CopyObject,
    mock_C_DestroyObject,
    mock_C_GetObjectSize,
    mock_C_GetAttributeValue,
    mock_C_SetAttributeValue,
    mock_C_FindObjectsInit,
    mock_C_FindObjects,
    mock_C_FindObjectsFinal,
    mock_C_EncryptInit,
    mock_C_Encrypt,
    mock_C_EncryptUpdate,
    mock_C_EncryptFinal,
    mock_C_DecryptInit,
    mock_C_Decrypt,
    mock_C_DecryptUpdate,
    mock_C_DecryptFinal,
    mock_C_DigestInit,
    mock_C_Digest,
    mock_C_DigestUpdate,
    mock_C_DigestKey,
    mock_C_DigestFinal,
    mock_C_SignInit,
    mock_C_Sign,
    mock_C_SignUpdate,
    mock_C_SignFinal,
    mock_C_SignRecoverInit,
    mock_C_SignRecover,
    mock_C_VerifyInit,
    mock_C_Verify,
    mock_C_VerifyUpdate,
    mock_C_VerifyFinal,
    mock_C_VerifyRecoverInit,
    mock_C_VerifyRecover,
    mock_C_DigestEncryptUpdate,
    mock_C_DecryptDigestUpdate,
    mock_C_SignEncryptUpdate,
    mock_C_DecryptVerifyUpdate,
    mock_C_GenerateKey,
    mock_C_GenerateKeyPair,
    mock_C_WrapKey,
    mock_C_UnwrapKey,
    mock_C_DeriveKey,
    mock_C_SeedRandom,
    mock_C_GenerateRandom,
    mock_C_GetFunctionStatus,
    mock_C_CancelFunction,
    mock_C_WaitForSlotEvent
};

/* ------------------------------------------------------------------------- */
/* 测试控制接口                                                               */
/* ------------------------------------------------------------------------- */

void hhsm_pkcs11_mock_reset(void)
{
    mock_reset_state();
}

void hhsm_pkcs11_mock_set_fault(uint32_t fault_mask)
{
    mock_ensure();
    g_mock.fault_mask=fault_mask;
}

void hhsm_pkcs11_mock_set_next_error(CK_RV rv)
{
    mock_ensure();
    g_mock.next_error=rv;
}

void hhsm_pkcs11_mock_set_version(CK_BYTE major,CK_BYTE minor)
{
    mock_ensure();
    g_mock.version_major=major;
    g_mock.version_minor=minor;
}

void hhsm_pkcs11_mock_set_token_present(bool present)
{
    mock_ensure();
    g_mock.token_present=present;
}

void hhsm_pkcs11_mock_invalidate_sessions(void)
{
    mock_ensure();
    for(size_t i=0;i<MOCK_MAX_SESSIONS;i++)
    {
        if(g_mock.sessions[i].in_use) g_mock.sessions[i].invalid=true;
    }
}

void hhsm_pkcs11_mock_set_mechanism_list(const CK_MECHANISM_TYPE *mechanisms,size_t count)
{
    mock_ensure();
    if(count>MOCK_MAX_MECHS)
    {
        count=MOCK_MAX_MECHS;
    }
    g_mock.mechanism_count=0;
    if(mechanisms==NULL)
    {
        return;
    }
    for(size_t i=0;i<count;i++)
    {
        g_mock.mechanisms[i].mechanism=mechanisms[i];
        g_mock.mechanisms[i].enabled=true;
    }
    g_mock.mechanism_count=count;
}

void hhsm_pkcs11_mock_set_mechanism_enabled(CK_MECHANISM_TYPE mechanism,bool enabled)
{
    mock_ensure();
    for(size_t i=0;i<g_mock.mechanism_count;i++)
    {
        if(g_mock.mechanisms[i].mechanism==mechanism)
        {
            g_mock.mechanisms[i].enabled=enabled;
            return;
        }
    }
    if(enabled && g_mock.mechanism_count<MOCK_MAX_MECHS)
    {
        g_mock.mechanisms[g_mock.mechanism_count].mechanism=mechanism;
        g_mock.mechanisms[g_mock.mechanism_count].enabled=true;
        g_mock.mechanism_count++;
    }
}

void hhsm_pkcs11_mock_get_trace(hhsm_pkcs11_mock_trace_t *trace)
{
    mock_ensure();
    if(trace!=NULL) *trace=g_mock.trace;
}

CK_ULONG hhsm_pkcs11_mock_total_calls(void)
{
    mock_ensure();
    return g_mock.total_calls;
}

CK_ULONG hhsm_pkcs11_mock_finalize_calls(void)
{
    mock_ensure();
    return g_mock.finalize_calls;
}

CK_FUNCTION_LIST_PTR hhsm_pkcs11_mock_function_list(void)
{
    mock_ensure();
    g_function_list.version.major=g_mock.version_major;
    g_function_list.version.minor=g_mock.version_minor;
    return &g_function_list;
}
