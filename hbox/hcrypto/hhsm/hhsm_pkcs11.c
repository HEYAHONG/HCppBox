/***************************************************************
 * Name:      hhsm_pkcs11.c
 * Purpose:   实现hhsm可选PKCS#11 provider核心与对象管理
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-21
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hhsm_pkcs11_internal.h"

#if HHSM_PKCS11_ENABLE

/* ------------------------------------------------------------------------- */
/* 基础辅助                                                                   */
/* ------------------------------------------------------------------------- */

static bool hhsm_pkcs11_range_contains(const void *base,size_t count,size_t element_size,const void *ptr)
{
    if((base==NULL) || (ptr==NULL) || (element_size==0U) || (count==0U))
    {
        return false;
    }
    uintptr_t start=(uintptr_t)base;
    uintptr_t address=(uintptr_t)ptr;
    size_t total=count*element_size;
    if((address<start) || ((address-start)>=total))
    {
        return false;
    }
    return (((address-start)%element_size)==0U);
}

bool hhsm_pkcs11_state_valid(const hhsm_pkcs11_state_t *state)
{
    return (state!=NULL) && (state->magic==HHSM_PKCS11_MAGIC);
}

void hhsm_pkcs11_lock(hhsm_pkcs11_state_t *state)
{
    state->services.lock(state->services.lock_usr);
}

void hhsm_pkcs11_unlock(hhsm_pkcs11_state_t *state)
{
    state->services.unlock(state->services.lock_usr);
}

uint64_t hhsm_pkcs11_now(const hhsm_pkcs11_state_t *state)
{
    if((state==NULL) || (state->services.time_ms==NULL))
    {
        return 0U;
    }
    return state->services.time_ms(state->services.time_usr);
}

hhsm_error_t hhsm_pkcs11_map_rv(CK_RV rv)
{
    if((rv & CKR_VENDOR_DEFINED)!=0U)
    {
        return HHSM_ERR_PROVIDER_FAILURE;
    }
    switch(rv)
    {
    case CKR_OK:
        return HHSM_OK;
    case CKR_CANCEL:
    case CKR_FUNCTION_CANCELED:
        return HHSM_ERR_OPERATION_CANCELLED;
    case CKR_HOST_MEMORY:
    case CKR_DEVICE_MEMORY:
        return HHSM_ERR_NO_MEMORY;
    case CKR_SLOT_ID_INVALID:
        return HHSM_ERR_SLOT_NOT_FOUND;
    case CKR_TOKEN_NOT_PRESENT:
        return HHSM_ERR_TOKEN_NOT_PRESENT;
    case CKR_DEVICE_REMOVED:
        return HHSM_ERR_TOKEN_REMOVED;
    case CKR_TOKEN_NOT_RECOGNIZED:
        return HHSM_ERR_TOKEN_NOT_INITIALIZED;
    case CKR_TOKEN_WRITE_PROTECTED:
        return HHSM_ERR_READ_ONLY;
    case CKR_SESSION_CLOSED:
    case CKR_SESSION_HANDLE_INVALID:
        return HHSM_ERR_SESSION_CLOSED;
    case CKR_SESSION_COUNT:
        return HHSM_ERR_SESSION_LIMIT;
    case CKR_SESSION_READ_ONLY:
    case CKR_SESSION_READ_ONLY_EXISTS:
        return HHSM_ERR_READ_ONLY;
    case CKR_SESSION_EXISTS:
    case CKR_SESSION_READ_WRITE_SO_EXISTS:
        return HHSM_ERR_ALREADY_EXISTS;
    case CKR_SESSION_PARALLEL_NOT_SUPPORTED:
        return HHSM_ERR_NOT_SUPPORTED;
    case CKR_PIN_INCORRECT:
        return HHSM_ERR_PIN_INCORRECT;
    case CKR_PIN_INVALID:
    case CKR_PIN_LEN_RANGE:
        return HHSM_ERR_PIN_INVALID;
    case CKR_PIN_EXPIRED:
        return HHSM_ERR_PIN_LOCKED;
    case CKR_PIN_LOCKED:
        return HHSM_ERR_PIN_LOCKED;
    case CKR_USER_PIN_NOT_INITIALIZED:
        return HHSM_ERR_PIN_NOT_INITIALIZED;
    case CKR_USER_NOT_LOGGED_IN:
        return HHSM_ERR_NOT_LOGGED_IN;
    case CKR_USER_ALREADY_LOGGED_IN:
    case CKR_USER_ANOTHER_ALREADY_LOGGED_IN:
        return HHSM_ERR_ALREADY_LOGGED_IN;
    case CKR_USER_TYPE_INVALID:
        return HHSM_ERR_ROLE_INVALID;
    case CKR_USER_TOO_MANY_TYPES:
        return HHSM_ERR_PROVIDER_FAILURE;
    case CKR_OBJECT_HANDLE_INVALID:
    case CKR_KEY_HANDLE_INVALID:
    case CKR_WRAPPING_KEY_HANDLE_INVALID:
    case CKR_UNWRAPPING_KEY_HANDLE_INVALID:
        return HHSM_ERR_INVALID_HANDLE;
    case CKR_KEY_UNEXTRACTABLE:
    case CKR_KEY_NOT_WRAPPABLE:
    case CKR_ACTION_PROHIBITED:
    case CKR_KEY_FUNCTION_NOT_PERMITTED:
    case CKR_ATTRIBUTE_SENSITIVE:
        return HHSM_ERR_POLICY;
    case CKR_ATTRIBUTE_READ_ONLY:
        return HHSM_ERR_POLICY;
    case CKR_ATTRIBUTE_TYPE_INVALID:
    case CKR_ATTRIBUTE_VALUE_INVALID:
    case CKR_ARGUMENTS_BAD:
    case CKR_DATA_LEN_RANGE:
    case CKR_ENCRYPTED_DATA_LEN_RANGE:
    case CKR_SIGNATURE_LEN_RANGE:
    case CKR_WRAPPED_KEY_LEN_RANGE:
    case CKR_KEY_SIZE_RANGE:
    case CKR_KEY_TYPE_INCONSISTENT:
    case CKR_MECHANISM_PARAM_INVALID:
    case CKR_TEMPLATE_INCOMPLETE:
    case CKR_TEMPLATE_INCONSISTENT:
        return HHSM_ERR_INVALID_ARGUMENT;
    case CKR_ENCRYPTED_DATA_INVALID:
    case CKR_SIGNATURE_INVALID:
        return HHSM_ERR_AUTHENTICATION;
    case CKR_WRAPPED_KEY_INVALID:
        return HHSM_ERR_AUTHENTICATION;
    case CKR_DATA_INVALID:
        return HHSM_ERR_INVALID_ARGUMENT;
    case CKR_BUFFER_TOO_SMALL:
        return HHSM_ERR_BUFFER_TOO_SMALL;
    case CKR_MECHANISM_INVALID:
    case CKR_FUNCTION_NOT_SUPPORTED:
    case CKR_FUNCTION_REJECTED:
        return HHSM_ERR_NOT_SUPPORTED;
    case CKR_RANDOM_SEED_NOT_SUPPORTED:
    case CKR_RANDOM_NO_RNG:
        return HHSM_ERR_NOT_SUPPORTED;
    case CKR_OPERATION_ACTIVE:
    case CKR_OPERATION_NOT_INITIALIZED:
        return HHSM_ERR_INVALID_STATE;
    case CKR_CRYPTOKI_NOT_INITIALIZED:
        return HHSM_ERR_NOT_INITIALIZED;
    case CKR_CRYPTOKI_ALREADY_INITIALIZED:
        return HHSM_ERR_ALREADY_EXISTS;
    case CKR_DEVICE_ERROR:
    case CKR_FUNCTION_FAILED:
    case CKR_GENERAL_ERROR:
    case CKR_CANT_LOCK:
    case CKR_MUTEX_BAD:
    case CKR_MUTEX_NOT_LOCKED:
    default:
        return HHSM_ERR_PROVIDER_FAILURE;
    }
}

hhsm_error_t hhsm_pkcs11_error_from_ckr(CK_RV rv)
{
    return hhsm_pkcs11_map_rv(rv);
}

hhsm_error_t hhsm_pkcs11_audit(hhsm_pkcs11_state_t *state,uint32_t event_type,hhsm_error_t result,
        hhsm_role_t role,hhsm_slot_id_t slot_id,hhsm_token_id_t token_id,
        hhsm_session_id_t session_id,hhsm_object_id_t object_id,uint64_t now)
{
    if((state==NULL) || (state->services.audit==NULL))
    {
        return HHSM_OK;
    }
    hhsm_audit_emit(state->services.audit,state->services.audit_usr,event_type,result,role,
                    slot_id,token_id,session_id,object_id,now);
    return HHSM_OK;
}

bool hhsm_pkcs11_extension_ready(const hhsm_pkcs11_state_t *state)
{
    return (state!=NULL)&&(state->has_extension);
}

bool hhsm_pkcs11_ext_has_token_uninit(const hhsm_pkcs11_state_t *state)
{
    return hhsm_pkcs11_extension_ready(state) && (state->extension.token_uninit!=NULL);
}

bool hhsm_pkcs11_ext_has_factory_reset(const hhsm_pkcs11_state_t *state)
{
    return hhsm_pkcs11_extension_ready(state) && (state->extension.token_factory_reset!=NULL);
}

bool hhsm_pkcs11_ext_has_user_pin_unblock(const hhsm_pkcs11_state_t *state)
{
    return hhsm_pkcs11_extension_ready(state) && (state->extension.user_pin_unblock!=NULL);
}

bool hhsm_pkcs11_ext_has_async(const hhsm_pkcs11_state_t *state)
{
    return hhsm_pkcs11_extension_ready(state) && (state->extension.async_submit!=NULL) &&
           (state->extension.async_poll!=NULL) && (state->extension.async_release!=NULL);
}

bool hhsm_pkcs11_ext_has_state(const hhsm_pkcs11_state_t *state)
{
    return hhsm_pkcs11_extension_ready(state) && (state->extension.state_open!=NULL) &&
           (state->extension.state_read!=NULL) && (state->extension.state_compare_and_swap!=NULL);
}

bool hhsm_pkcs11_ext_has_backup(const hhsm_pkcs11_state_t *state)
{
    return hhsm_pkcs11_extension_ready(state) &&
           ((state->extension.session_backup_export!=NULL) ||
            (state->extension.session_backup_restore!=NULL) ||
            (state->extension.backup_export!=NULL) ||
            (state->extension.backup_restore!=NULL));
}

bool hhsm_pkcs11_ext_has_stateful(const hhsm_pkcs11_state_t *state)
{
    return hhsm_pkcs11_extension_ready(state) && (state->extension.stateful_sign!=NULL) &&
           (state->extension.stateful_info!=NULL);
}

bool hhsm_pkcs11_ext_has_hpke(const hhsm_pkcs11_state_t *state)
{
    return hhsm_pkcs11_extension_ready(state) && (state->extension.hpke_sender_setup!=NULL) &&
           (state->extension.hpke_receiver_setup!=NULL) && (state->extension.hpke_seal!=NULL) &&
           (state->extension.hpke_open!=NULL) && (state->extension.hpke_export!=NULL) &&
           (state->extension.hpke_release!=NULL);
}

bool hhsm_pkcs11_ext_has_kem(const hhsm_pkcs11_state_t *state)
{
    return hhsm_pkcs11_extension_ready(state) && (state->extension.kem_encapsulate!=NULL) &&
           (state->extension.kem_decapsulate!=NULL);
}

/* ------------------------------------------------------------------------- */
/* 模板构造                                                                   */
/* ------------------------------------------------------------------------- */

void hhsm_pkcs11_template_init(hhsm_pkcs11_template_t *builder)
{
    if(builder!=NULL)
    {
        memset(builder,0,sizeof(*builder));
    }
}

bool hhsm_pkcs11_template_add_raw(hhsm_pkcs11_template_t *builder,CK_ATTRIBUTE_TYPE type,
        const void *value,size_t length)
{
    if((builder==NULL) || (builder->count>=HHSM_PKCS11_TEMPLATE_MAX_ATTRS))
    {
        return false;
    }
    if((value==NULL) && (length>0U))
    {
        return false;
    }
    CK_ATTRIBUTE *attr=&builder->attrs[builder->count];
    attr->type=type;
    attr->pValue=(CK_VOID_PTR)(uintptr_t)value;
    attr->ulValueLen=(CK_ULONG)length;
    builder->count++;
    return true;
}

bool hhsm_pkcs11_template_add_bool(hhsm_pkcs11_template_t *builder,CK_ATTRIBUTE_TYPE type,bool value)
{
    if((builder==NULL) || (builder->bool_count>=16U))
    {
        return false;
    }
    size_t index=builder->bool_count;
    builder->bools[index]=value?CK_TRUE:CK_FALSE;
    if(!hhsm_pkcs11_template_add_raw(builder,type,&builder->bools[index],sizeof(CK_BBOOL)))
    {
        return false;
    }
    builder->bool_count++;
    return true;
}

bool hhsm_pkcs11_template_add_ulong(hhsm_pkcs11_template_t *builder,CK_ATTRIBUTE_TYPE type,CK_ULONG value)
{
    if((builder==NULL) || (builder->ulong_count>=12U))
    {
        return false;
    }
    size_t index=builder->ulong_count;
    builder->ulongs[index]=value;
    if(!hhsm_pkcs11_template_add_raw(builder,type,&builder->ulongs[index],sizeof(CK_ULONG)))
    {
        return false;
    }
    builder->ulong_count++;
    return true;
}

bool hhsm_pkcs11_template_add_bytes(hhsm_pkcs11_template_t *builder,CK_ATTRIBUTE_TYPE type,
        const void *value,size_t length)
{
    if((builder==NULL) || (builder->count>=HHSM_PKCS11_TEMPLATE_MAX_ATTRS))
    {
        return false;
    }
    if((value==NULL) && (length>0U))
    {
        return false;
    }
    if(length>(HHSM_PKCS11_TEMPLATE_BYTES-builder->byte_count))
    {
        return false;
    }
    uint8_t *destination=&builder->bytes[builder->byte_count];
    if(length>0U)
    {
        memcpy(destination,value,length);
    }
    builder->byte_count+=length;
    return hhsm_pkcs11_template_add_raw(builder,type,destination,length);
}

static bool hhsm_pkcs11_template_remove(hhsm_pkcs11_template_t *builder,CK_ATTRIBUTE_TYPE type)
{
    if(builder==NULL) return false;
    bool removed=false;
    for(size_t i=0U;i<builder->count;)
    {
        if(builder->attrs[i].type==type)
        {
            if((i+1U)<builder->count)
            {
                memmove(&builder->attrs[i],&builder->attrs[i+1U],
                        (builder->count-i-1U)*sizeof(builder->attrs[0]));
            }
            builder->count--;
            removed=true;
        }
        else
        {
            i++;
        }
    }
    return removed;
}

/* ------------------------------------------------------------------------- */
/* 曲线/编码与机制映射                                                        */
/* ------------------------------------------------------------------------- */

bool hhsm_pkcs11_curve_to_oid(hhsm_curve_t curve,CK_BYTE *output,size_t capacity,size_t *output_length)
{
    static const uint8_t oid_p256[]={0x06,0x08,0x2A,0x86,0x48,0xCE,0x3D,0x03,0x01,0x07};
    static const uint8_t oid_p384[]={0x06,0x05,0x2B,0x81,0x04,0x00,0x22};
    static const uint8_t oid_p521[]={0x06,0x05,0x2B,0x81,0x04,0x00,0x23};
    static const uint8_t oid_secp256k1[]={0x06,0x05,0x2B,0x81,0x04,0x00,0x0A};
    static const uint8_t oid_x25519[]={0x06,0x03,0x2B,0x65,0x6E};
    static const uint8_t oid_x448[]={0x06,0x03,0x2B,0x65,0x6F};
    const uint8_t *oid=NULL;
    size_t length=0U;
    switch(curve)
    {
    case HHSM_CURVE_P256: oid=oid_p256; length=sizeof(oid_p256); break;
    case HHSM_CURVE_SECP384R1: oid=oid_p384; length=sizeof(oid_p384); break;
    case HHSM_CURVE_P521: oid=oid_p521; length=sizeof(oid_p521); break;
    case HHSM_CURVE_SECP256K1: oid=oid_secp256k1; length=sizeof(oid_secp256k1); break;
    case HHSM_CURVE_X25519: oid=oid_x25519; length=sizeof(oid_x25519); break;
    case HHSM_CURVE_X448: oid=oid_x448; length=sizeof(oid_x448); break;
    case HHSM_CURVE_SECP192R1:
    case HHSM_CURVE_PRIME192V1:
    default:
        break;
    }
    if((oid==NULL) && (curve==HHSM_CURVE_NONE))
    {
        /* 非曲线类算法不生成OID。 */
    }
    if(oid==NULL)
    {
        return false;
    }
    if((output==NULL) || (output_length==NULL) || (capacity<length))
    {
        if(output_length!=NULL) *output_length=length;
        return false;
    }
    memcpy(output,oid,length);
    *output_length=length;
    return true;
}

static bool hhsm_pkcs11_ed_curve_to_oid(hhsm_eddsa_algorithm_t algorithm,CK_BYTE *output,size_t capacity,
        size_t *output_length)
{
    static const uint8_t oid_ed25519[]={0x06,0x03,0x2B,0x65,0x70};
    static const uint8_t oid_ed448[]={0x06,0x03,0x2B,0x65,0x71};
    const uint8_t *oid=(algorithm==HHSM_EDDSA_ED448)?oid_ed448:oid_ed25519;
    size_t length=(algorithm==HHSM_EDDSA_ED448)?sizeof(oid_ed448):sizeof(oid_ed25519);
    if((output==NULL) || (output_length==NULL) || (capacity<length))
    {
        if(output_length!=NULL) *output_length=length;
        return false;
    }
    memcpy(output,oid,length);
    *output_length=length;
    return true;
}

hhsm_curve_t hhsm_pkcs11_oid_to_curve(const uint8_t *data,size_t length)
{
    static const uint8_t oid_p256[]={0x2A,0x86,0x48,0xCE,0x3D,0x03,0x01,0x07};
    static const uint8_t oid_p384[]={0x2B,0x81,0x04,0x00,0x22};
    static const uint8_t oid_p521[]={0x2B,0x81,0x04,0x00,0x23};
    static const uint8_t oid_secp256k1[]={0x2B,0x81,0x04,0x00,0x0A};
    static const uint8_t oid_x25519[]={0x2B,0x65,0x6E};
    static const uint8_t oid_x448[]={0x2B,0x65,0x6F};
    if((data==NULL) || (length==0U))
    {
        return HHSM_CURVE_NONE;
    }
    if((data[0]==0x06U) && (length>=2U))
    {
        size_t offset=1U;
        size_t oid_length=data[offset++];
        if((oid_length&0x80U)!=0U)
        {
            size_t bytes=oid_length&0x7FU;
            if((bytes==0U) || (bytes>2U) || ((offset+bytes)>length))
            {
                return HHSM_CURVE_NONE;
            }
            oid_length=0U;
            for(size_t i=0;i<bytes;i++)
            {
                oid_length=(oid_length<<8U)|data[offset++];
            }
        }
        if((offset+oid_length)!=length)
        {
            return HHSM_CURVE_NONE;
        }
        data+=offset;
        length=oid_length;
    }
#define HHSM_PKCS11_OID_MATCH(symbol,curve) \
    if((length==sizeof(symbol)) && (memcmp(data,symbol,length)==0)) return (curve)
    HHSM_PKCS11_OID_MATCH(oid_p256,HHSM_CURVE_P256);
    HHSM_PKCS11_OID_MATCH(oid_p384,HHSM_CURVE_SECP384R1);
    HHSM_PKCS11_OID_MATCH(oid_p521,HHSM_CURVE_P521);
    HHSM_PKCS11_OID_MATCH(oid_secp256k1,HHSM_CURVE_SECP256K1);
    HHSM_PKCS11_OID_MATCH(oid_x25519,HHSM_CURVE_X25519);
    HHSM_PKCS11_OID_MATCH(oid_x448,HHSM_CURVE_X448);
#undef HHSM_PKCS11_OID_MATCH
    return HHSM_CURVE_NONE;
}

bool hhsm_pkcs11_der_wrap_octet_string(const uint8_t *data,size_t length,
        uint8_t *output,size_t capacity,size_t *output_length)
{
    if((data==NULL) || (length>255U) || (output==NULL) || (output_length==NULL))
    {
        return false;
    }
    size_t header=(length<128U)?2U:3U;
    if(capacity<(header+length))
    {
        if(output_length!=NULL) *output_length=header+length;
        return false;
    }
    output[0]=0x04U;
    if(length<128U)
    {
        output[1]=(uint8_t)length;
    }
    else
    {
        output[1]=0x81U;
        output[2]=(uint8_t)length;
    }
    memcpy(output+header,data,length);
    *output_length=header+length;
    return true;
}

const uint8_t *hhsm_pkcs11_der_unwrap_octet_string(const uint8_t *data,size_t length,size_t *out_length)
{
    if((data==NULL) || (length<2U))
    {
        return NULL;
    }
    if(data[0]!=0x04U)
    {
        if(out_length!=NULL) *out_length=length;
        return data;
    }
    if(data[1]<0x80U)
    {
        size_t len=data[1];
        if((2U+len)!=length)
        {
            return NULL;
        }
        if(out_length!=NULL) *out_length=len;
        return data+2U;
    }
    if((data[1]==0x81U) && (length>=3U) && ((size_t)data[2]+3U==length))
    {
        if(out_length!=NULL) *out_length=data[2];
        return data+3U;
    }
    return NULL;
}

bool hhsm_pkcs11_compress_point(hhsm_curve_t curve,const uint8_t *point,size_t point_length,
        uint8_t *output,size_t capacity,size_t *output_length)
{
    size_t bytes=hhsm_ec_curve_bytes(curve);
    if((bytes==0U) || (point==NULL) || (output==NULL) || (output_length==NULL))
    {
        return false;
    }
    if(point_length==(bytes+1U))
    {
        if(point[0]==0x02U || point[0]==0x03U)
        {
            if(capacity<point_length)
            {
                *output_length=point_length;
                return false;
            }
            memcpy(output,point,point_length);
            *output_length=point_length;
            return true;
        }
        if(point[0]==0x04U)
        {
            /* 长度不足，不能是未压缩点。 */
            return false;
        }
        /* 某些令牌直接返回X坐标。 */
        if(capacity<point_length)
        {
            *output_length=point_length;
            return false;
        }
        output[0]=0x02U;
        memcpy(output+1U,point,bytes);
        *output_length=point_length;
        return true;
    }
    if(point_length==(1U+2U*bytes))
    {
        if((point[0]!=0x04U) || (capacity<(bytes+1U)))
        {
            if(output_length!=NULL) *output_length=bytes+1U;
            return false;
        }
        output[0]=(uint8_t)(0x02U|(point[point_length-1U]&0x01U));
        memcpy(output+1U,point+1U,bytes);
        *output_length=bytes+1U;
        return true;
    }
    if(point_length==bytes)
    {
        if(capacity<(bytes+1U))
        {
            *output_length=bytes+1U;
            return false;
        }
        output[0]=0x02U;
        memcpy(output+1U,point,bytes);
        *output_length=bytes+1U;
        return true;
    }
    return false;
}

bool hhsm_pkcs11_hash_to_ckm(hhsm_hash_algorithm_t hash,CK_MECHANISM_TYPE *out_mech)
{
    CK_MECHANISM_TYPE dummy_mech=0U;
    if(out_mech==NULL) out_mech=&dummy_mech;
    switch(hash)
    {
    case HHSM_HASH_MD5: *out_mech=CKM_MD5; return true;
    case HHSM_HASH_SHA1: *out_mech=CKM_SHA_1; return true;
    case HHSM_HASH_SHA224: *out_mech=CKM_SHA224; return true;
    case HHSM_HASH_SHA256: *out_mech=CKM_SHA256; return true;
    case HHSM_HASH_SHA384: *out_mech=CKM_SHA384; return true;
    case HHSM_HASH_SHA512: *out_mech=CKM_SHA512; return true;
    case HHSM_HASH_SHA3_256: *out_mech=CKM_SHA3_256; return true;
    case HHSM_HASH_SHA3_384: *out_mech=CKM_SHA3_384; return true;
    case HHSM_HASH_SHA3_512: *out_mech=CKM_SHA3_512; return true;
    case HHSM_HASH_SM3: *out_mech=CKM_SM3; return true;
    default: return false;
    }
}

bool hhsm_pkcs11_digest_to_ckm(hhsm_mechanism_t mechanism,CK_MECHANISM_TYPE *out_mech)
{
    CK_MECHANISM_TYPE dummy_mech=0U;
    if(out_mech==NULL) out_mech=&dummy_mech;
    switch(mechanism)
    {
    case HHSM_MECH_MD5: *out_mech=CKM_MD5; return true;
    case HHSM_MECH_SHA1: *out_mech=CKM_SHA_1; return true;
    case HHSM_MECH_SHA224: *out_mech=CKM_SHA224; return true;
    case HHSM_MECH_SHA256: *out_mech=CKM_SHA256; return true;
    case HHSM_MECH_SHA384: *out_mech=CKM_SHA384; return true;
    case HHSM_MECH_SHA512: *out_mech=CKM_SHA512; return true;
    case HHSM_MECH_SHA3_256: *out_mech=CKM_SHA3_256; return true;
    case HHSM_MECH_SHA3_384: *out_mech=CKM_SHA3_384; return true;
    case HHSM_MECH_SHA3_512: *out_mech=CKM_SHA3_512; return true;
    case HHSM_MECH_SM3: *out_mech=CKM_SM3; return true;
    default: return false;
    }
}

bool hhsm_pkcs11_hmac_to_ckm(hhsm_mechanism_t mechanism,CK_MECHANISM_TYPE *out_mech)
{
    CK_MECHANISM_TYPE dummy_mech=0U;
    if(out_mech==NULL) out_mech=&dummy_mech;
    switch(mechanism)
    {
    case HHSM_MECH_HMAC_MD5: *out_mech=CKM_MD5_HMAC; return true;
    case HHSM_MECH_HMAC_SHA1: *out_mech=CKM_SHA_1_HMAC; return true;
    case HHSM_MECH_HMAC_SHA224: *out_mech=CKM_SHA224_HMAC; return true;
    case HHSM_MECH_HMAC_SHA256: *out_mech=CKM_SHA256_HMAC; return true;
    case HHSM_MECH_HMAC_SHA384: *out_mech=CKM_SHA384_HMAC; return true;
    case HHSM_MECH_HMAC_SHA512: *out_mech=CKM_SHA512_HMAC; return true;
    case HHSM_MECH_HMAC_SHA3_256: *out_mech=CKM_SHA3_256_HMAC; return true;
    case HHSM_MECH_HMAC_SHA3_384: *out_mech=CKM_SHA3_384_HMAC; return true;
    case HHSM_MECH_HMAC_SHA3_512: *out_mech=CKM_SHA3_512_HMAC; return true;
    case HHSM_MECH_HMAC_SM3: *out_mech=CKM_SM3_HMAC; return true;
    default: return false;
    }
}

bool hhsm_pkcs11_mac_to_ckm(hhsm_mechanism_t mechanism,CK_MECHANISM_TYPE *out_mech)
{
    if(hhsm_pkcs11_hmac_to_ckm(mechanism,out_mech))
    {
        return true;
    }
    CK_MECHANISM_TYPE dummy_mech=0U;
    if(out_mech==NULL) out_mech=&dummy_mech;
    switch(mechanism)
    {
    case HHSM_MECH_CMAC_AES: *out_mech=CKM_AES_CMAC; return true;
    case HHSM_MECH_GMAC_AES: *out_mech=CKM_AES_GMAC; return true;
    default: return false;
    }
}

bool hhsm_pkcs11_cipher_to_ckm(hhsm_mechanism_t mechanism,CK_MECHANISM_TYPE *out_mech)
{
    CK_MECHANISM_TYPE dummy_mech=0U;
    if(out_mech==NULL) out_mech=&dummy_mech;
    switch(mechanism)
    {
    case HHSM_MECH_AES_ECB: *out_mech=CKM_AES_ECB; return true;
    case HHSM_MECH_AES_CBC: *out_mech=CKM_AES_CBC; return true;
    case HHSM_MECH_AES_CTR: *out_mech=CKM_AES_CTR; return true;
    case HHSM_MECH_AES_GCM: *out_mech=CKM_AES_GCM; return true;
    case HHSM_MECH_AES_CCM: *out_mech=CKM_AES_CCM; return true;
    case HHSM_MECH_AES_OCB: *out_mech=CKM_AES_OCB; return true;
    case HHSM_MECH_CHACHA20_POLY1305: *out_mech=CKM_CHACHA20_POLY1305; return true;
    case HHSM_MECH_AES_CTS: *out_mech=CKM_AES_CTS; return true;
    case HHSM_MECH_AES_KEY_WRAP: *out_mech=CKM_AES_KEY_WRAP; return true;
    case HHSM_MECH_AES_KEY_WRAP_PAD: *out_mech=CKM_AES_KEY_WRAP_PAD; return true;
    case HHSM_MECH_DES_ECB: *out_mech=CKM_DES_ECB; return true;
    case HHSM_MECH_DES_CBC: *out_mech=CKM_DES_CBC; return true;
    case HHSM_MECH_DES3_ECB: *out_mech=CKM_DES3_ECB; return true;
    case HHSM_MECH_DES3_CBC: *out_mech=CKM_DES3_CBC; return true;
    case HHSM_MECH_ARIA_ECB: *out_mech=CKM_ARIA_ECB; return true;
    case HHSM_MECH_ARIA_CBC: *out_mech=CKM_ARIA_CBC; return true;
    case HHSM_MECH_ARIA_GCM: *out_mech=CKM_ARIA_GCM; return true;
    case HHSM_MECH_CAMELLIA_ECB: *out_mech=CKM_CAMELLIA_ECB; return true;
    case HHSM_MECH_CAMELLIA_CBC: *out_mech=CKM_CAMELLIA_CBC; return true;
    case HHSM_MECH_CAMELLIA_GCM: *out_mech=CKM_CAMELLIA_GCM; return true;
    case HHSM_MECH_SM4_ECB: *out_mech=CKM_SM4_ECB; return true;
    case HHSM_MECH_SM4_CBC: *out_mech=CKM_SM4_CBC; return true;
    case HHSM_MECH_SM4_GCM: *out_mech=CKM_SM4_GCM; return true;
    case HHSM_MECH_SEED_ECB: *out_mech=CKM_SEED_ECB; return true;
    case HHSM_MECH_SEED_CBC: *out_mech=CKM_SEED_CBC; return true;
    case HHSM_MECH_BLOWFISH_CBC: *out_mech=CKM_BLOWFISH_CBC; return true;
    case HHSM_MECH_TWOFISH_CBC: *out_mech=CKM_TWOFISH_CBC; return true;
    default: return false;
    }
}

bool hhsm_pkcs11_key_type(hhsm_object_class_t object_class,hhsm_mechanism_t mechanism,CK_KEY_TYPE *out_type)
{
    CK_KEY_TYPE dummy_type=0U;
    if(out_type==NULL) out_type=&dummy_type;
    if(object_class==HHSM_OBJECT_CLASS_SECRET_KEY)
    {
        switch(mechanism)
        {
        case HHSM_MECH_AES_ECB: case HHSM_MECH_AES_CBC: case HHSM_MECH_AES_CTR:
        case HHSM_MECH_AES_GCM: case HHSM_MECH_AES_CCM: case HHSM_MECH_AES_CTS:
        case HHSM_MECH_AES_OCB:
        case HHSM_MECH_AES_KEY_WRAP: case HHSM_MECH_AES_KEY_WRAP_PAD:
        case HHSM_MECH_CMAC_AES: case HHSM_MECH_GMAC_AES:
            *out_type=CKK_AES; return true;
        case HHSM_MECH_CHACHA20_POLY1305:
            *out_type=CKK_CHACHA20; return true;
        case HHSM_MECH_DES_ECB: case HHSM_MECH_DES_CBC:
            *out_type=CKK_DES; return true;
        case HHSM_MECH_DES3_ECB: case HHSM_MECH_DES3_CBC: case HHSM_MECH_DES3_KEY_WRAP:
        case HHSM_MECH_CMAC_DES3:
            *out_type=CKK_DES3; return true;
        case HHSM_MECH_ARIA_ECB: case HHSM_MECH_ARIA_CBC: case HHSM_MECH_ARIA_GCM:
            *out_type=CKK_ARIA; return true;
        case HHSM_MECH_CAMELLIA_ECB: case HHSM_MECH_CAMELLIA_CBC: case HHSM_MECH_CAMELLIA_GCM:
            *out_type=CKK_CAMELLIA; return true;
        case HHSM_MECH_SM4_ECB: case HHSM_MECH_SM4_CBC: case HHSM_MECH_SM4_GCM:
            *out_type=CKK_GENERIC_SECRET; return true;
        case HHSM_MECH_SEED_ECB: case HHSM_MECH_SEED_CBC:
            *out_type=CKK_SEED; return true;
        case HHSM_MECH_BLOWFISH_CBC: *out_type=CKK_BLOWFISH; return true;
        case HHSM_MECH_TWOFISH_CBC: *out_type=CKK_TWOFISH; return true;
        case HHSM_MECH_IDEA_ECB: case HHSM_MECH_IDEA_CBC: *out_type=CKK_IDEA; return true;
        case HHSM_MECH_RC5_ECB: case HHSM_MECH_RC5_CBC: *out_type=CKK_RC5; return true;
        default:
            *out_type=CKK_GENERIC_SECRET; return true;
        }
    }
    if((object_class!=HHSM_OBJECT_CLASS_PUBLIC_KEY) && (object_class!=HHSM_OBJECT_CLASS_PRIVATE_KEY))
    {
        *out_type=CKK_GENERIC_SECRET;
        return true;
    }
    switch(mechanism)
    {
    case HHSM_MECH_RSA_PKCS1_V15: case HHSM_MECH_RSA_PSS:
    case HHSM_MECH_RSA_OAEP: case HHSM_MECH_RSA_RSASVE:
        *out_type=CKK_RSA; return true;
    case HHSM_MECH_ECDSA: case HHSM_MECH_ECDH: case HHSM_MECH_SM2: case HHSM_MECH_SM2_ECDH:
    case HHSM_MECH_GOST_R3410_2012: case HHSM_MECH_GOST_VKO:
        *out_type=CKK_EC; return true;
    case HHSM_MECH_EDDSA:
        *out_type=CKK_EC_EDWARDS; return true;
    case HHSM_MECH_X25519: case HHSM_MECH_X448:
        *out_type=CKK_EC_MONTGOMERY; return true;
    case HHSM_MECH_DSA: case HHSM_MECH_DH:
        *out_type=CKK_DH; return true;
    case HHSM_MECH_ML_KEM:
        *out_type=CKK_ML_KEM; return true;
    case HHSM_MECH_ML_DSA:
        *out_type=CKK_ML_DSA; return true;
    case HHSM_MECH_SLH_DSA:
        *out_type=CKK_SLH_DSA; return true;
    case HHSM_MECH_FALCON:
        *out_type=CKK_FALCON; return true;
    case HHSM_MECH_LMS:
        *out_type=CKK_LMS; return true;
    case HHSM_MECH_HSS:
        *out_type=CKK_HSS; return true;
    case HHSM_MECH_XMSS:
        *out_type=CKK_XMSS; return true;
    default:
        return false;
    }
}

bool hhsm_pkcs11_mechanism_to_ckm(hhsm_mechanism_t mechanism,CK_MECHANISM_TYPE *out_mech)
{
    if(hhsm_pkcs11_digest_to_ckm(mechanism,out_mech)) return true;
    if(hhsm_pkcs11_mac_to_ckm(mechanism,out_mech)) return true;
    if(hhsm_pkcs11_cipher_to_ckm(mechanism,out_mech)) return true;
    CK_MECHANISM_TYPE dummy_mech=0U;
    if(out_mech==NULL) out_mech=&dummy_mech;
    switch(mechanism)
    {
    case HHSM_MECH_RSA_PKCS1_V15: *out_mech=CKM_RSA_PKCS; return true;
    case HHSM_MECH_RSA_PSS: *out_mech=CKM_RSA_PKCS_PSS; return true;
    case HHSM_MECH_RSA_OAEP: *out_mech=CKM_RSA_PKCS_OAEP; return true;
    case HHSM_MECH_ECDSA: *out_mech=CKM_ECDSA; return true;
    case HHSM_MECH_ECDH: case HHSM_MECH_X25519: case HHSM_MECH_X448:
        *out_mech=CKM_ECDH1_DERIVE; return true;
    case HHSM_MECH_EDDSA: *out_mech=CKM_EDDSA; return true;
    case HHSM_MECH_HKDF: *out_mech=CKM_HKDF_DERIVE; return true;
    case HHSM_MECH_ML_KEM: *out_mech=CKM_ML_KEM; return true;
    case HHSM_MECH_ML_DSA: *out_mech=CKM_ML_DSA; return true;
    case HHSM_MECH_SLH_DSA: *out_mech=CKM_SLH_DSA; return true;
    default: return false;
    }
}

bool hhsm_pkcs11_key_type_state(const hhsm_pkcs11_state_t *state,hhsm_object_class_t object_class,
        hhsm_mechanism_t mechanism,CK_KEY_TYPE *out_type)
{
    CK_KEY_TYPE dummy_type=0U;
    if(out_type==NULL) out_type=&dummy_type;
    hhsm_pkcs11_mech_binding_t binding;
    if(hhsm_pkcs11_mechanism_binding(state,mechanism,&binding) &&
            ((binding.flags&(HHSM_PKCS11_MECH_BINDING_FLAG_SIGN|
                             HHSM_PKCS11_MECH_BINDING_FLAG_KEM|
                             HHSM_PKCS11_MECH_BINDING_FLAG_STATEFUL))!=0U) &&
            ((object_class==HHSM_OBJECT_CLASS_PUBLIC_KEY)||(object_class==HHSM_OBJECT_CLASS_PRIVATE_KEY)))
    {
        *out_type=binding.key_type;
        return true;
    }
    return hhsm_pkcs11_key_type(object_class,mechanism,out_type);
}

bool hhsm_pkcs11_mechanism_binding(const hhsm_pkcs11_state_t *state,hhsm_mechanism_t mechanism,
        hhsm_pkcs11_mech_binding_t *binding)
{
    if((binding==NULL) || (!hhsm_mechanism_is_valid(mechanism)) || (mechanism==HHSM_MECH_NONE))
    {
        return false;
    }
    memset(binding,0,sizeof(*binding));
    binding->mechanism=mechanism;
    if(state!=NULL)
    {
        for(uint32_t i=0U;i<state->mechanism_map_count;i++)
        {
            const hhsm_pkcs11_mechanism_map_t *map=&state->mechanism_maps[i];
            if(map->mechanism!=mechanism) continue;
            binding->operation_mechanism=map->operation_mechanism;
            binding->keygen_mechanism=map->keygen_mechanism;
            binding->key_type=map->key_type;
            binding->parameter_set=map->parameter_set;
            if(map->keygen_mechanism!=0U) binding->flags|=HHSM_PKCS11_MECH_BINDING_FLAG_KEYGEN;
            if(map->operation_mechanism!=0U)
            {
                if(hhsm_mech_stateful_handles(mechanism))
                {
                    binding->flags|=HHSM_PKCS11_MECH_BINDING_FLAG_STATEFUL;
                }
                else if(mechanism==HHSM_MECH_HPKE)
                {
                    binding->flags|=HHSM_PKCS11_MECH_BINDING_FLAG_HPKE;
                }
                else if(hhsm_mechanism_is_post_quantum(mechanism) &&
                        (hhsm_mech_lookup_info(mechanism,NULL)))
                {
                    hhsm_mechanism_info_t info;
                    memset(&info,0,sizeof(info));
                    if(hhsm_mech_lookup_info(mechanism,&info))
                    {
                        if((info.flags&HHSM_MECH_FLAG_KEM)!=0U)
                            binding->flags|=HHSM_PKCS11_MECH_BINDING_FLAG_KEM;
                        else if((info.flags&HHSM_MECH_FLAG_SIGNATURE)!=0U)
                            binding->flags|=HHSM_PKCS11_MECH_BINDING_FLAG_SIGN;
                    }
                }
                else if(hhsm_mech_lookup_info(mechanism,NULL))
                {
                    hhsm_mechanism_info_t info;
                    memset(&info,0,sizeof(info));
                    if(hhsm_mech_lookup_info(mechanism,&info))
                    {
                        if((info.flags&HHSM_MECH_FLAG_KEM)!=0U)
                            binding->flags|=HHSM_PKCS11_MECH_BINDING_FLAG_KEM;
                        else if((info.flags&HHSM_MECH_FLAG_SIGNATURE)!=0U)
                            binding->flags|=HHSM_PKCS11_MECH_BINDING_FLAG_SIGN;
                        else if((info.flags&HHSM_MECH_FLAG_HPKE)!=0U)
                            binding->flags|=HHSM_PKCS11_MECH_BINDING_FLAG_HPKE;
                    }
                }
            }
            if((binding->flags&HHSM_PKCS11_MECH_BINDING_FLAG_PARAM_SET)==0U &&
                    (mechanism==HHSM_MECH_ML_KEM || mechanism==HHSM_MECH_ML_DSA ||
                     mechanism==HHSM_MECH_SLH_DSA || mechanism==HHSM_MECH_FALCON))
            {
                binding->flags|=HHSM_PKCS11_MECH_BINDING_FLAG_PARAM_SET;
            }
            return true;
        }
    }
    switch(mechanism)
    {
    case HHSM_MECH_ML_KEM:
        binding->operation_mechanism=CKM_ML_KEM;
        binding->keygen_mechanism=CKM_ML_KEM_KEY_PAIR_GEN;
        binding->key_type=CKK_ML_KEM;
        binding->flags=HHSM_PKCS11_MECH_BINDING_FLAG_KEM|HHSM_PKCS11_MECH_BINDING_FLAG_KEYGEN|
                       HHSM_PKCS11_MECH_BINDING_FLAG_PARAM_SET;
        return true;
    case HHSM_MECH_ML_DSA:
        binding->operation_mechanism=CKM_ML_DSA;
        binding->keygen_mechanism=CKM_ML_DSA_KEY_PAIR_GEN;
        binding->key_type=CKK_ML_DSA;
        binding->flags=HHSM_PKCS11_MECH_BINDING_FLAG_SIGN|HHSM_PKCS11_MECH_BINDING_FLAG_KEYGEN|
                       HHSM_PKCS11_MECH_BINDING_FLAG_PARAM_SET;
        return true;
    case HHSM_MECH_SLH_DSA:
        binding->operation_mechanism=CKM_SLH_DSA;
        binding->keygen_mechanism=CKM_SLH_DSA_KEY_PAIR_GEN;
        binding->key_type=CKK_SLH_DSA;
        binding->flags=HHSM_PKCS11_MECH_BINDING_FLAG_SIGN|HHSM_PKCS11_MECH_BINDING_FLAG_KEYGEN|
                       HHSM_PKCS11_MECH_BINDING_FLAG_PARAM_SET;
        return true;
    case HHSM_MECH_FALCON:
        binding->operation_mechanism=CKM_FALCON;
        binding->keygen_mechanism=CKM_FALCON_KEY_PAIR_GEN;
        binding->key_type=CKK_FALCON;
        binding->flags=HHSM_PKCS11_MECH_BINDING_FLAG_SIGN|HHSM_PKCS11_MECH_BINDING_FLAG_KEYGEN|
                       HHSM_PKCS11_MECH_BINDING_FLAG_PARAM_SET;
        return true;
    case HHSM_MECH_LMS:
        binding->operation_mechanism=CKM_LMS;
        binding->keygen_mechanism=CKM_LMS_KEY_PAIR_GEN;
        binding->key_type=CKK_LMS;
        binding->flags=HHSM_PKCS11_MECH_BINDING_FLAG_STATEFUL|HHSM_PKCS11_MECH_BINDING_FLAG_KEYGEN;
        return true;
    case HHSM_MECH_HSS:
        binding->operation_mechanism=CKM_HSS;
        binding->keygen_mechanism=CKM_HSS_KEY_PAIR_GEN;
        binding->key_type=CKK_HSS;
        binding->flags=HHSM_PKCS11_MECH_BINDING_FLAG_STATEFUL|HHSM_PKCS11_MECH_BINDING_FLAG_KEYGEN;
        return true;
    case HHSM_MECH_XMSS:
        binding->operation_mechanism=CKM_XMSS;
        binding->keygen_mechanism=CKM_XMSS_KEY_PAIR_GEN;
        binding->key_type=CKK_XMSS;
        binding->flags=HHSM_PKCS11_MECH_BINDING_FLAG_STATEFUL|HHSM_PKCS11_MECH_BINDING_FLAG_KEYGEN;
        return true;
    case HHSM_MECH_HPKE:
        binding->operation_mechanism=CKM_HPKE;
        binding->flags=HHSM_PKCS11_MECH_BINDING_FLAG_HPKE;
        return true;
    default:
        return false;
    }
}

bool hhsm_pkcs11_mechanism_parameter_set(const hhsm_pkcs11_state_t *state,hhsm_mechanism_t mechanism,
        const hhsm_mechanism_params_t *params,CK_ULONG *out_parameter_set,
        const hhsm_pkcs11_mech_binding_t *binding)
{
    if(out_parameter_set==NULL)
    {
        return false;
    }
    *out_parameter_set=0U;
    uint32_t variant=(params!=NULL)?params->variant:0U;
    CK_ULONG builtin=0U;
    switch(mechanism)
    {
    case HHSM_MECH_ML_KEM:
        if(variant==0U) variant=HHSM_MLKEM_768;
        if(variant==HHSM_MLKEM_512) builtin=CKP_ML_KEM_512;
        else if(variant==HHSM_MLKEM_768) builtin=CKP_ML_KEM_768;
        else if(variant==HHSM_MLKEM_1024) builtin=CKP_ML_KEM_1024;
        else return false;
        break;
    case HHSM_MECH_ML_DSA:
        if(variant==0U) variant=HHSM_MLDSA_65;
        if(variant==HHSM_MLDSA_44) builtin=CKP_ML_DSA_44;
        else if(variant==HHSM_MLDSA_65) builtin=CKP_ML_DSA_65;
        else if(variant==HHSM_MLDSA_87) builtin=CKP_ML_DSA_87;
        else return false;
        break;
    case HHSM_MECH_SLH_DSA:
        if(variant==0U) variant=HHSM_SLHDSA_SHA2_128S;
        switch(variant)
        {
        case HHSM_SLHDSA_SHA2_128S: builtin=CKP_SLH_DSA_SHA2_128S; break;
        case HHSM_SLHDSA_SHAKE_128S: builtin=CKP_SLH_DSA_SHAKE_128S; break;
        case HHSM_SLHDSA_SHA2_128F: builtin=CKP_SLH_DSA_SHA2_128F; break;
        case HHSM_SLHDSA_SHAKE_128F: builtin=CKP_SLH_DSA_SHAKE_128F; break;
        case HHSM_SLHDSA_SHA2_192S: builtin=CKP_SLH_DSA_SHA2_192S; break;
        case HHSM_SLHDSA_SHAKE_192S: builtin=CKP_SLH_DSA_SHAKE_192S; break;
        case HHSM_SLHDSA_SHA2_192F: builtin=CKP_SLH_DSA_SHA2_192F; break;
        case HHSM_SLHDSA_SHAKE_192F: builtin=CKP_SLH_DSA_SHAKE_192F; break;
        case HHSM_SLHDSA_SHA2_256S: builtin=CKP_SLH_DSA_SHA2_256S; break;
        case HHSM_SLHDSA_SHAKE_256S: builtin=CKP_SLH_DSA_SHAKE_256S; break;
        case HHSM_SLHDSA_SHA2_256F: builtin=CKP_SLH_DSA_SHA2_256F; break;
        case HHSM_SLHDSA_SHAKE_256F: builtin=CKP_SLH_DSA_SHAKE_256F; break;
        default: return false;
        }
        break;
    case HHSM_MECH_FALCON:
        if(variant==0U) variant=HHSM_FALCON_512;
        if(variant==HHSM_FALCON_512) builtin=CKP_FALCON_512;
        else if(variant==HHSM_FALCON_1024) builtin=CKP_FALCON_1024;
        else return false;
        break;
    default:
        break;
    }
    if(binding==NULL)
    {
        hhsm_pkcs11_mech_binding_t resolved;
        if(hhsm_pkcs11_mechanism_binding(state,mechanism,&resolved))
        {
            binding=&resolved;
        }
    }
    if((binding!=NULL) && (binding->parameter_set!=0U))
    {
        *out_parameter_set=binding->parameter_set;
        return true;
    }
    if(builtin==0U)
    {
        return false;
    }
    *out_parameter_set=builtin;
    return true;
}

static hhsm_error_t hhsm_pkcs11_slot_has_mechanism_locked_query(hhsm_pkcs11_state_t *state,uint32_t slot_index,
        CK_MECHANISM_TYPE ckm,bool *supported)
{
    if((state==NULL) || (supported==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    *supported=false;
    CK_SLOT_ID ck_slot=0U;
    hhsm_pkcs11_lock(state);
    if(slot_index>=state->slot_count)
    {
        hhsm_pkcs11_unlock(state);
        return HHSM_ERR_SLOT_NOT_FOUND;
    }
    ck_slot=state->slots[slot_index];
    hhsm_pkcs11_unlock(state);
    if(state->fn->C_GetMechanismList==NULL)
    {
        return HHSM_ERR_NOT_SUPPORTED;
    }
    CK_ULONG count=0U;
    CK_RV rv=state->fn->C_GetMechanismList(ck_slot,NULL,&count);
    if(rv!=CKR_OK)
    {
        return hhsm_pkcs11_map_rv(rv);
    }
    if(count==0U)
    {
        return HHSM_OK;
    }
    CK_MECHANISM_TYPE stack_list[128];
    CK_MECHANISM_TYPE *list=stack_list;
    bool allocated=false;
    if(count>(CK_ULONG)128U)
    {
        if((count>65536U) || ((size_t)count>(SIZE_MAX/sizeof(CK_MECHANISM_TYPE))))
        {
            return HHSM_ERR_PROVIDER_FAILURE;
        }
        list=(CK_MECHANISM_TYPE *)state->services.alloc(sizeof(CK_MECHANISM_TYPE)*(size_t)count,
                state->services.mem_usr);
        if(list==NULL)
        {
            return HHSM_ERR_NO_MEMORY;
        }
        allocated=true;
    }
    CK_ULONG actual=count;
    rv=state->fn->C_GetMechanismList(ck_slot,list,&actual);
    if(rv==CKR_OK)
    {
        for(CK_ULONG i=0;i<actual;i++)
        {
            if(list[i]==ckm)
            {
                /* 机制在列表中声明后仍需通过Info查询确认模块可提供其信息。 */
                CK_MECHANISM_INFO mechanism_info;
                memset(&mechanism_info,0,sizeof(mechanism_info));
                CK_RV info_rv=(state->fn->C_GetMechanismInfo!=NULL)?
                    state->fn->C_GetMechanismInfo(ck_slot,ckm,&mechanism_info):CKR_FUNCTION_NOT_SUPPORTED;
                if(info_rv==CKR_OK)
                {
                    *supported=true;
                }
                break;
            }
        }
    }
    if(allocated)
    {
        state->services.free(list,state->services.mem_usr);
    }
    return (rv==CKR_OK)?HHSM_OK:hhsm_pkcs11_map_rv(rv);
}

hhsm_error_t hhsm_pkcs11_slot_has_mechanism(hhsm_pkcs11_state_t *state,uint32_t slot_index,
        CK_MECHANISM_TYPE ckm,bool *supported)
{
    return hhsm_pkcs11_slot_has_mechanism_locked_query(state,slot_index,ckm,supported);
}

static bool hhsm_pkcs11_any_slot_has(hhsm_pkcs11_state_t *state,CK_MECHANISM_TYPE ckm)
{
    uint32_t slot_count=0U;
    if(state==NULL)
    {
        return false;
    }
    hhsm_pkcs11_lock(state);
    slot_count=state->slot_count;
    hhsm_pkcs11_unlock(state);
    for(uint32_t i=0;i<slot_count;i++)
    {
        bool found=false;
        if(hhsm_pkcs11_slot_has_mechanism_locked_query(state,i,ckm,&found)==HHSM_OK && found)
        {
            return true;
        }
    }
    return false;
}

bool hhsm_pkcs11_supports_mechanism(hhsm_pkcs11_state_t *state,hhsm_mechanism_t mechanism)
{
    if((state==NULL) || (mechanism==HHSM_MECH_NONE))
    {
        return false;
    }
    if(!hhsm_mech_lookup_info(mechanism,NULL))
    {
        return false;
    }
    if(!hhsm_mech_policy_allows(mechanism,state->mechanism_policy))
    {
        return false;
    }
    CK_MECHANISM_TYPE ckm=0U;
    if(hhsm_pkcs11_digest_to_ckm(mechanism,&ckm) ||
            hhsm_pkcs11_mac_to_ckm(mechanism,&ckm) ||
            hhsm_pkcs11_cipher_to_ckm(mechanism,&ckm))
    {
        return hhsm_pkcs11_any_slot_has(state,ckm);
    }
    switch(mechanism)
    {
    case HHSM_MECH_RSA_PKCS1_V15:
        return hhsm_pkcs11_any_slot_has(state,CKM_RSA_PKCS) ||
               hhsm_pkcs11_any_slot_has(state,CKM_SHA256_RSA_PKCS);
    case HHSM_MECH_RSA_PSS:
        return hhsm_pkcs11_any_slot_has(state,CKM_RSA_PKCS_PSS) ||
               hhsm_pkcs11_any_slot_has(state,CKM_SHA256_RSA_PKCS_PSS);
    case HHSM_MECH_RSA_OAEP:
        return hhsm_pkcs11_any_slot_has(state,CKM_RSA_PKCS_OAEP);
    case HHSM_MECH_ECDSA:
        return hhsm_pkcs11_any_slot_has(state,CKM_ECDSA);
    case HHSM_MECH_ECDH:
    case HHSM_MECH_X25519:
    case HHSM_MECH_X448:
        return hhsm_pkcs11_any_slot_has(state,CKM_ECDH1_DERIVE);
    case HHSM_MECH_EDDSA:
        return hhsm_pkcs11_any_slot_has(state,CKM_EDDSA);
    case HHSM_MECH_DH:
        return hhsm_pkcs11_any_slot_has(state,CKM_DH_PKCS_DERIVE);
    case HHSM_MECH_HKDF:
        return hhsm_pkcs11_any_slot_has(state,CKM_HKDF_DERIVE);
    case HHSM_MECH_RANDOM:
        return state->fn->C_GenerateRandom!=NULL;
    default:
        break;
    }
    hhsm_pkcs11_mech_binding_t binding;
    if(!hhsm_pkcs11_mechanism_binding(state,mechanism,&binding))
    {
        return false;
    }
    if(binding.operation_mechanism==0U)
    {
        return false;
    }
    if(!hhsm_pkcs11_any_slot_has(state,binding.operation_mechanism))
    {
        return false;
    }
    if((binding.flags&HHSM_PKCS11_MECH_BINDING_FLAG_STATEFUL)!=0U)
    {
        return hhsm_pkcs11_ext_has_stateful(state);
    }
    if((binding.flags&HHSM_PKCS11_MECH_BINDING_FLAG_HPKE)!=0U)
    {
        return hhsm_pkcs11_ext_has_hpke(state);
    }
    if((binding.flags&HHSM_PKCS11_MECH_BINDING_FLAG_KEM)!=0U)
    {
        return hhsm_pkcs11_ext_has_kem(state);
    }
    if((binding.flags&HHSM_PKCS11_MECH_BINDING_FLAG_SIGN)!=0U)
    {
        return true;
    }
    return false;
}

hhsm_error_t hhsm_pkcs11_mechanism_info_from_ck(hhsm_mechanism_t mechanism,hhsm_mechanism_info_t *info)
{
    if(info==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if(!hhsm_mech_lookup_info(mechanism,info))
    {
        return HHSM_ERR_NOT_SUPPORTED;
    }
    return HHSM_OK;
}

/* ------------------------------------------------------------------------- */
/* 会话与对象内部查找                                                         */
/* ------------------------------------------------------------------------- */

static hhsm_error_t hhsm_pkcs11_session_require_locked(hhsm_pkcs11_state_t *state,void *session_usr,
        hhsm_session_id_t session_id,uint64_t now,bool require_login,bool require_rw,
        hhsm_pkcs11_session_t *out_session)
{
    if((state==NULL) || (out_session==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if(!hhsm_pkcs11_range_contains(state->sessions,HHSM_PKCS11_MAX_SESSIONS,
            sizeof(hhsm_pkcs11_session_t),session_usr))
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    hhsm_pkcs11_session_t *session=(hhsm_pkcs11_session_t *)session_usr;
    if((!session->in_use) || (session->session_id!=session_id))
    {
        return HHSM_ERR_SESSION_CLOSED;
    }
    if(session->state==HHSM_SESSION_STATE_CLOSED)
    {
        return HHSM_ERR_SESSION_CLOSED;
    }
    if(session->state==HHSM_SESSION_STATE_EXPIRED)
    {
        return HHSM_ERR_SESSION_EXPIRED;
    }
    if((state->session_timeout_ms>0U) && (now>=session->last_activity_ms) &&
            ((now-session->last_activity_ms)>=state->session_timeout_ms))
    {
        session->state=HHSM_SESSION_STATE_EXPIRED;
        session->role=HHSM_ROLE_PUBLIC;
        return HHSM_ERR_SESSION_EXPIRED;
    }
    if(require_login)
    {
        if(session->state!=HHSM_SESSION_STATE_LOGGED_IN)
        {
            return HHSM_ERR_NOT_LOGGED_IN;
        }
        if((session->role!=HHSM_ROLE_USER) && (session->role!=HHSM_ROLE_SO))
        {
            return HHSM_ERR_ACCESS_DENIED;
        }
    }
    if(require_rw && ((session->flags&HHSM_SESSION_FLAG_READ_WRITE)==0U))
    {
        return HHSM_ERR_READ_ONLY;
    }
    session->last_activity_ms=now;
    *out_session=*session;
    return HHSM_OK;
}

static int hhsm_pkcs11_session_index_locked(hhsm_pkcs11_state_t *state,void *session_usr,
        hhsm_session_id_t session_id);

static void hhsm_pkcs11_cleanup_session_ops(hhsm_pkcs11_state_t *state,void *session_usr,
        hhsm_session_id_t session_id)
{
    if((state==NULL)||(session_usr==NULL))
    {
        return;
    }
    hhsm_pkcs11_lock(state);
    int session_index=hhsm_pkcs11_session_index_locked(state,session_usr,session_id);
    if(session_index>=0)
    {
        for(size_t i=0U;i<HHSM_PKCS11_MAX_OBJECTS;i++)
        {
            hhsm_pkcs11_object_t *object=&state->objects[i];
            if(object->in_use)
            {
                object->ck_handles[session_index]=CK_INVALID_HANDLE;
                object->ck_public_handles[session_index]=CK_INVALID_HANDLE;
            }
        }
    }
    hhsm_pkcs11_unlock(state);
    for(size_t i=0U;i<HHSM_PKCS11_MAX_MECHANISM_OPERATIONS;i++)
    {
        hhsm_pkcs11_op_t *op=&state->ops[i];
        bool match=false;
        hhsm_pkcs11_lock(state);
        if(op->in_use&&(op->session_usr==session_usr)&&(op->session_id==session_id)&&(!op->busy))
        {
            match=true;
        }
        hhsm_pkcs11_unlock(state);
        if(match)
        {
            (void)hhsm_pkcs11_mechanism_operation_abort(state,session_usr,session_id,op);
        }
    }
}

hhsm_error_t hhsm_pkcs11_require_session(hhsm_pkcs11_state_t *state,void *session_usr,
        hhsm_session_id_t session_id,uint64_t now,bool require_login,bool require_rw,
        hhsm_pkcs11_session_t *out_session)
{
    if((!hhsm_pkcs11_state_valid(state)) || (out_session==NULL))
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    hhsm_pkcs11_lock(state);
    hhsm_error_t err=hhsm_pkcs11_session_require_locked(state,session_usr,session_id,now,
            require_login,require_rw,out_session);
    hhsm_pkcs11_unlock(state);
    if(err==HHSM_ERR_SESSION_EXPIRED)
    {
        hhsm_pkcs11_cleanup_session_ops(state,session_usr,session_id);
    }
    return err;
}

hhsm_error_t hhsm_pkcs11_require_login(hhsm_pkcs11_state_t *state,void *session_usr,
        hhsm_session_id_t session_id,uint64_t now,hhsm_pkcs11_session_t *out_session)
{
    return hhsm_pkcs11_require_session(state,session_usr,session_id,now,true,false,out_session);
}

static hhsm_pkcs11_object_t *hhsm_pkcs11_object_in_range(hhsm_pkcs11_state_t *state,uint64_t handle)
{
    if(state==NULL)
    {
        return NULL;
    }
    hhsm_slot_id_t slot_id=0U;
    size_t index=0U;
    uint32_t generation=0U;
    if(hhsm_object_handle_decode(handle,&slot_id,&index,&generation)!=HHSM_OK)
    {
        return NULL;
    }
    if(index>=HHSM_PKCS11_MAX_OBJECTS)
    {
        return NULL;
    }
    hhsm_pkcs11_object_t *object=&state->objects[index];
    if((!object->in_use) || (object->handle!=handle) || (object->handle_generation!=generation) ||
            (object->slot_id!=slot_id))
    {
        return NULL;
    }
    return object;
}

hhsm_object_id_t hhsm_pkcs11_object_id_from_handle_locked(hhsm_pkcs11_state_t *state,uint64_t handle)
{
    hhsm_pkcs11_object_t *object=hhsm_pkcs11_object_in_range(state,handle);
    return (object!=NULL)?object->object_id:0U;
}

hhsm_error_t hhsm_pkcs11_object_lookup_locked(hhsm_pkcs11_state_t *state,hhsm_slot_id_t slot_id,
        uint64_t handle,hhsm_pkcs11_object_t *out_object)
{
    if((state==NULL) || (out_object==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_pkcs11_object_t *object=hhsm_pkcs11_object_in_range(state,handle);
    if((object==NULL) || (object->slot_id!=slot_id))
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    *out_object=*object;
    return HHSM_OK;
}

hhsm_error_t hhsm_pkcs11_object_get(hhsm_pkcs11_state_t *state,hhsm_slot_id_t slot_id,
        uint64_t handle,hhsm_pkcs11_object_t *out_object)
{
    if(!hhsm_pkcs11_state_valid(state))
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    hhsm_pkcs11_lock(state);
    hhsm_error_t err=hhsm_pkcs11_object_lookup_locked(state,slot_id,handle,out_object);
    hhsm_pkcs11_unlock(state);
    return err;
}

void hhsm_pkcs11_object_attributes(const hhsm_pkcs11_object_t *object,hhsm_object_attributes_t *attributes)
{
    if((object==NULL) || (attributes==NULL))
    {
        return;
    }
    memset(attributes,0,sizeof(*attributes));
    attributes->struct_size=(uint32_t)sizeof(*attributes);
    attributes->object_id=object->object_id;
    attributes->object_class=object->object_class;
    attributes->flags=object->flags;
    attributes->usage=object->usage;
    attributes->algorithm=object->algorithm;
    attributes->generation=object->generation;
    attributes->allowed_mechanism_count=object->allowed_mechanism_count;
    attributes->id_length=object->id_length;
    attributes->material_length=object->material_length;
    attributes->created_ms=object->created_ms;
    attributes->modified_ms=object->modified_ms;
    memcpy(attributes->allowed_mechanisms,object->allowed_mechanisms,sizeof(attributes->allowed_mechanisms));
    memcpy(attributes->id,object->id,sizeof(attributes->id));
    hhsm_copy_string(attributes->label,sizeof(attributes->label),object->label);
}

hhsm_error_t hhsm_pkcs11_object_check_usage(const hhsm_pkcs11_object_t *object,
        hhsm_operation_kind_t kind,hhsm_mechanism_t mechanism)
{
    if(object==NULL)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    uint32_t usage=HHSM_OBJECT_USAGE_NONE;
    if(!hhsm_object_kind_usage(kind,&usage))
    {
        return HHSM_ERR_POLICY;
    }
    if((object->usage&usage)==0U)
    {
        return HHSM_ERR_POLICY;
    }
    if((!hhsm_mechanism_is_valid(mechanism)) || (mechanism==HHSM_MECH_NONE))
    {
        return HHSM_ERR_POLICY;
    }
    for(uint32_t i=0;i<object->allowed_mechanism_count;i++)
    {
        if(object->allowed_mechanisms[i]==mechanism)
        {
            return HHSM_OK;
        }
    }
    return HHSM_ERR_POLICY;
}

hhsm_error_t hhsm_pkcs11_object_check_plain_export(const hhsm_pkcs11_object_t *object)
{
    if(object==NULL)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    if((object->object_class!=HHSM_OBJECT_CLASS_PUBLIC_KEY) &&
            (object->object_class!=HHSM_OBJECT_CLASS_CERTIFICATE) &&
            (object->object_class!=HHSM_OBJECT_CLASS_DATA))
    {
        return HHSM_ERR_POLICY;
    }
    if((object->flags&HHSM_OBJECT_FLAG_SENSITIVE)!=0U)
    {
        return HHSM_ERR_POLICY;
    }
    if((object->flags&HHSM_OBJECT_FLAG_EXTRACTABLE)==0U)
    {
        return HHSM_ERR_POLICY;
    }
    if((object->flags&HHSM_OBJECT_FLAG_NEVER_EXTRACTABLE)!=0U)
    {
        return HHSM_ERR_POLICY;
    }
    return HHSM_OK;
}

hhsm_error_t hhsm_pkcs11_object_check_wrap_export(const hhsm_pkcs11_object_t *object)
{
    if(object==NULL)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    if((object->flags&HHSM_OBJECT_FLAG_EXTRACTABLE)==0U)
    {
        return HHSM_ERR_POLICY;
    }
    if((object->flags&HHSM_OBJECT_FLAG_NEVER_EXTRACTABLE)!=0U)
    {
        return HHSM_ERR_POLICY;
    }
    if((object->object_class==HHSM_OBJECT_CLASS_PRIVATE_KEY) &&
            hhsm_mech_stateful_handles(object->algorithm))
    {
        return HHSM_ERR_POLICY;
    }
    return HHSM_OK;
}

hhsm_error_t hhsm_pkcs11_object_alloc_handle(hhsm_pkcs11_state_t *state,hhsm_slot_id_t slot_id,
        const hhsm_pkcs11_object_t *object,uint64_t *out_handle)
{
    if((state==NULL) || (object==NULL) || (out_handle==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    *out_handle=0U;
    hhsm_pkcs11_lock(state);
    size_t index=HHSM_PKCS11_MAX_OBJECTS;
    for(size_t i=0;i<HHSM_PKCS11_MAX_OBJECTS;i++)
    {
        if(!state->objects[i].in_use)
        {
            index=i;
            break;
        }
    }
    hhsm_error_t err=HHSM_OK;
    if(index==HHSM_PKCS11_MAX_OBJECTS)
    {
        err=HHSM_ERR_NO_MEMORY;
    }
    else
    {
        state->next_handle_generation++;
        if(state->next_handle_generation==0U)
        {
            state->next_handle_generation=1U;
        }
        state->next_object_id++;
        if(state->next_object_id==0U)
        {
            state->next_object_id=1U;
        }
        hhsm_pkcs11_object_t *stored=&state->objects[index];
        memset(stored,0,sizeof(*stored));
        *stored=*object;
        stored->in_use=true;
        stored->slot_id=slot_id;
        stored->object_id=(hhsm_object_id_t)state->next_object_id;
        stored->handle_generation=state->next_handle_generation;
        stored->handle_refs=1U;
        stored->handle=hhsm_object_handle_encode(slot_id,index,stored->handle_generation);
        if(stored->handle==0U)
        {
            *stored=*object;
            stored->handle=0U;
            err=HHSM_ERR_PROVIDER_FAILURE;
        }
        else
        {
            *out_handle=stored->handle;
        }
    }
    hhsm_pkcs11_unlock(state);
    return err;
}

/* ------------------------------------------------------------------------- */
/* 模板属性构造与对象创建                                                     */
/* ------------------------------------------------------------------------- */

static bool hhsm_pkcs11_object_class_valid(hhsm_object_class_t object_class)
{
    return (object_class>=HHSM_OBJECT_CLASS_DATA) &&
           (object_class<=HHSM_OBJECT_CLASS_DOMAIN_PARAMETERS);
}

static bool hhsm_pkcs11_class_is_key(hhsm_object_class_t object_class)
{
    return (object_class==HHSM_OBJECT_CLASS_PRIVATE_KEY) ||
           (object_class==HHSM_OBJECT_CLASS_PUBLIC_KEY) ||
           (object_class==HHSM_OBJECT_CLASS_SECRET_KEY);
}

static bool hhsm_pkcs11_class_usage_allowed(hhsm_object_class_t object_class,uint32_t usage)
{
    if((usage&~HHSM_OBJECT_USAGE_MASK)!=0U) return false;
    switch(object_class)
    {
    case HHSM_OBJECT_CLASS_PRIVATE_KEY:
        return (usage&~(HHSM_OBJECT_USAGE_SIGN|HHSM_OBJECT_USAGE_DECRYPT|
                          HHSM_OBJECT_USAGE_DERIVE|HHSM_OBJECT_USAGE_WRAP|
                          HHSM_OBJECT_USAGE_UNWRAP))==0U;
    case HHSM_OBJECT_CLASS_PUBLIC_KEY:
        return (usage&~(HHSM_OBJECT_USAGE_VERIFY|HHSM_OBJECT_USAGE_ENCRYPT|
                          HHSM_OBJECT_USAGE_WRAP))==0U;
    case HHSM_OBJECT_CLASS_SECRET_KEY:
        return true;
    case HHSM_OBJECT_CLASS_CERTIFICATE:
    case HHSM_OBJECT_CLASS_DATA:
    case HHSM_OBJECT_CLASS_DOMAIN_PARAMETERS:
        return usage==HHSM_OBJECT_USAGE_NONE;
    default:
        return false;
    }
}

static hhsm_error_t hhsm_pkcs11_normalize_metadata(const hhsm_object_template_t *tmpl,
        hhsm_pkcs11_object_t *object)
{
    if((tmpl==NULL) || (object==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    memset(object,0,sizeof(*object));
    if(!hhsm_pkcs11_object_class_valid(tmpl->object_class))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if((tmpl->flags&~HHSM_OBJECT_FLAG_MASK)!=0U ||
            (tmpl->usage&~HHSM_OBJECT_USAGE_MASK)!=0U)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if(!hhsm_mechanism_is_valid(tmpl->algorithm))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    bool is_key=hhsm_pkcs11_class_is_key(tmpl->object_class);
    if(is_key && (tmpl->algorithm==HHSM_MECH_NONE))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if(!hhsm_pkcs11_class_usage_allowed(tmpl->object_class,tmpl->usage))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if(tmpl->id_length>HHSM_OBJECT_ID_MAX)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    size_t label_length=hhsm_bounded_string_length(tmpl->label,HHSM_OBJECT_LABEL_MAX);
    if((label_length==0U) || (label_length>=HHSM_OBJECT_LABEL_MAX))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if(tmpl->allowed_mechanism_count>HHSM_OBJECT_MAX_MECHANISMS)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    uint32_t normalized_count=0U;
    hhsm_mechanism_t normalized[HHSM_OBJECT_MAX_MECHANISMS];
    memset(normalized,0,sizeof(normalized));
    for(uint32_t i=0U;i<tmpl->allowed_mechanism_count;i++)
    {
        hhsm_mechanism_t mechanism=tmpl->allowed_mechanisms[i];
        if((!hhsm_mechanism_is_valid(mechanism)) || (mechanism==HHSM_MECH_NONE))
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        bool duplicate=false;
        for(uint32_t j=0;j<normalized_count;j++)
        {
            if(normalized[j]==mechanism)
            {
                duplicate=true;
                break;
            }
        }
        if(duplicate) continue;
        uint32_t position=normalized_count;
        while((position>0U) && (normalized[position-1U]>mechanism))
        {
            normalized[position]=normalized[position-1U];
            position--;
        }
        normalized[position]=mechanism;
        normalized_count++;
    }
    object->object_class=tmpl->object_class;
    object->usage=tmpl->usage;
    object->algorithm=tmpl->algorithm;
    object->id_length=tmpl->id_length;
    if(tmpl->id_length>0U)
    {
        memcpy(object->id,tmpl->id,tmpl->id_length);
    }
    hhsm_copy_string(object->label,sizeof(object->label),tmpl->label);
    object->allowed_mechanism_count=normalized_count;
    memcpy(object->allowed_mechanisms,normalized,sizeof(normalized));
    uint32_t flags=tmpl->flags;
    bool is_secret=(object->object_class==HHSM_OBJECT_CLASS_PRIVATE_KEY) ||
                   (object->object_class==HHSM_OBJECT_CLASS_SECRET_KEY);
    if(is_secret)
    {
        flags|=HHSM_OBJECT_FLAG_SENSITIVE|HHSM_OBJECT_FLAG_MODIFIABLE|HHSM_OBJECT_FLAG_DESTROYABLE;
        if((flags&HHSM_OBJECT_FLAG_EXTRACTABLE)!=0U)
        {
            if((flags&HHSM_OBJECT_FLAG_NEVER_EXTRACTABLE)!=0U)
            {
                flags&=(uint32_t)~HHSM_OBJECT_FLAG_EXTRACTABLE;
            }
        }
        else
        {
            flags|=HHSM_OBJECT_FLAG_NEVER_EXTRACTABLE;
        }
    }
    else
    {
        flags|=HHSM_OBJECT_FLAG_EXTRACTABLE|HHSM_OBJECT_FLAG_MODIFIABLE|
               HHSM_OBJECT_FLAG_COPYABLE|HHSM_OBJECT_FLAG_DESTROYABLE;
        if((flags&HHSM_OBJECT_FLAG_EXTRACTABLE)!=0U)
        {
            if((flags&HHSM_OBJECT_FLAG_NEVER_EXTRACTABLE)!=0U)
            {
                flags&=(uint32_t)~HHSM_OBJECT_FLAG_EXTRACTABLE;
            }
        }
        else
        {
            flags|=HHSM_OBJECT_FLAG_NEVER_EXTRACTABLE;
        }
    }
    if(is_key && (object->object_class==HHSM_OBJECT_CLASS_PUBLIC_KEY))
    {
        flags|=(HHSM_OBJECT_FLAG_MODIFIABLE|HHSM_OBJECT_FLAG_COPYABLE|HHSM_OBJECT_FLAG_DESTROYABLE);
    }
    object->flags=flags;
    if(!is_key && (object->allowed_mechanism_count==0U) && (object->usage!=HHSM_OBJECT_USAGE_NONE))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    object->generation=1U;
    return HHSM_OK;
}

static void hhsm_pkcs11_usage_attrs(hhsm_pkcs11_template_t *builder,hhsm_object_class_t object_class,uint32_t usage)
{
    bool is_public=(object_class==HHSM_OBJECT_CLASS_PUBLIC_KEY);
    bool is_private=(object_class==HHSM_OBJECT_CLASS_PRIVATE_KEY);
    bool is_secret=(object_class==HHSM_OBJECT_CLASS_SECRET_KEY);
    if(!is_public && !is_private && !is_secret) return;
    if(!is_public)
    {
        hhsm_pkcs11_template_add_bool(builder,CKA_SIGN,(usage&HHSM_OBJECT_USAGE_SIGN)!=0U);
        hhsm_pkcs11_template_add_bool(builder,CKA_DECRYPT,(usage&HHSM_OBJECT_USAGE_DECRYPT)!=0U);
        hhsm_pkcs11_template_add_bool(builder,CKA_UNWRAP,(usage&HHSM_OBJECT_USAGE_UNWRAP)!=0U);
        hhsm_pkcs11_template_add_bool(builder,CKA_DERIVE,(usage&HHSM_OBJECT_USAGE_DERIVE)!=0U);
    }
    if(!is_private)
    {
        hhsm_pkcs11_template_add_bool(builder,CKA_VERIFY,(usage&HHSM_OBJECT_USAGE_VERIFY)!=0U);
        hhsm_pkcs11_template_add_bool(builder,CKA_ENCRYPT,(usage&HHSM_OBJECT_USAGE_ENCRYPT)!=0U);
        hhsm_pkcs11_template_add_bool(builder,CKA_WRAP,(usage&HHSM_OBJECT_USAGE_WRAP)!=0U);
    }
}

static CK_ATTRIBUTE_TYPE hhsm_pkcs11_object_id_attr(hhsm_object_class_t object_class)
{
    /* CKO_DATA使用CKA_OBJECT_ID承载标识；其余对象类使用CKA_ID。 */
    return (object_class==HHSM_OBJECT_CLASS_DATA)?CKA_OBJECT_ID:CKA_ID;
}

static int hhsm_pkcs11_session_index_locked(hhsm_pkcs11_state_t *state,void *session_usr,
        hhsm_session_id_t session_id)
{
    if((state==NULL)||(!hhsm_pkcs11_range_contains(state->sessions,HHSM_PKCS11_MAX_SESSIONS,
            sizeof(hhsm_pkcs11_session_t),session_usr)))
    {
        return -1;
    }
    hhsm_pkcs11_session_t *session=(hhsm_pkcs11_session_t *)session_usr;
    if((!session->in_use)||(session->session_id!=session_id))
    {
        return -1;
    }
    return (int)(session-&state->sessions[0]);
}

static bool hhsm_pkcs11_class_to_ck_class(hhsm_object_class_t object_class,CK_OBJECT_CLASS *out)
{
    if(out==NULL) return false;
    switch(object_class)
    {
    case HHSM_OBJECT_CLASS_DATA: *out=CKO_DATA; return true;
    case HHSM_OBJECT_CLASS_CERTIFICATE: *out=CKO_CERTIFICATE; return true;
    case HHSM_OBJECT_CLASS_PUBLIC_KEY: *out=CKO_PUBLIC_KEY; return true;
    case HHSM_OBJECT_CLASS_PRIVATE_KEY: *out=CKO_PRIVATE_KEY; return true;
    case HHSM_OBJECT_CLASS_SECRET_KEY: *out=CKO_SECRET_KEY; return true;
    case HHSM_OBJECT_CLASS_DOMAIN_PARAMETERS: *out=CKO_DOMAIN_PARAMETERS; return true;
    default: return false;
    }
}

static hhsm_error_t hhsm_pkcs11_find_ck_object(hhsm_pkcs11_state_t *state,CK_SESSION_HANDLE ck_session,
        hhsm_object_class_t object_class,const uint8_t *id,size_t id_length,const char *label,
        CK_OBJECT_HANDLE *out_handle)
{
    if((state==NULL)||(out_handle==NULL)) return HHSM_ERR_INVALID_ARGUMENT;
    *out_handle=CK_INVALID_HANDLE;
    CK_OBJECT_CLASS ck_class=CKO_DATA;
    if(!hhsm_pkcs11_class_to_ck_class(object_class,&ck_class)) return HHSM_ERR_NOT_SUPPORTED;
    if((state->fn->C_FindObjectsInit==NULL)||(state->fn->C_FindObjects==NULL))
    {
        return HHSM_ERR_NOT_SUPPORTED;
    }
    CK_ATTRIBUTE attrs[3];
    memset(attrs,0,sizeof(attrs));
    CK_ULONG count=0U;
    attrs[count].type=CKA_CLASS;
    attrs[count].pValue=&ck_class;
    attrs[count].ulValueLen=sizeof(ck_class);
    count++;
    if((id!=NULL)&&(id_length>0U))
    {
        attrs[count].type=hhsm_pkcs11_object_id_attr(object_class);
        attrs[count].pValue=(CK_VOID_PTR)(uintptr_t)id;
        attrs[count].ulValueLen=(CK_ULONG)id_length;
        count++;
    }
    size_t label_length=hhsm_bounded_string_length(label,HHSM_OBJECT_LABEL_MAX);
    if(label_length>0U)
    {
        attrs[count].type=CKA_LABEL;
        attrs[count].pValue=(CK_VOID_PTR)(uintptr_t)label;
        attrs[count].ulValueLen=(CK_ULONG)label_length;
        count++;
    }
    CK_RV rv=state->fn->C_FindObjectsInit(ck_session,attrs,count);
    if(rv!=CKR_OK) return hhsm_pkcs11_map_rv(rv);
    CK_OBJECT_HANDLE found=CK_INVALID_HANDLE;
    CK_ULONG got=0U;
    rv=state->fn->C_FindObjects(ck_session,&found,1U,&got);
    if(state->fn->C_FindObjectsFinal!=NULL)
    {
        (void)state->fn->C_FindObjectsFinal(ck_session);
    }
    if(rv!=CKR_OK) return hhsm_pkcs11_map_rv(rv);
    if((got==0U)||(found==CK_INVALID_HANDLE)) return HHSM_ERR_INVALID_HANDLE;
    *out_handle=found;
    return HHSM_OK;
}

static void hhsm_pkcs11_clear_session_handles_locked(hhsm_pkcs11_state_t *state,int session_index)
{
    if((state==NULL)||(session_index<0)||(session_index>=(int)HHSM_PKCS11_MAX_SESSIONS))
    {
        return;
    }
    for(size_t i=0U;i<HHSM_PKCS11_MAX_OBJECTS;i++)
    {
        hhsm_pkcs11_object_t *object=&state->objects[i];
        if(object->in_use)
        {
            object->ck_handles[session_index]=CK_INVALID_HANDLE;
            object->ck_public_handles[session_index]=CK_INVALID_HANDLE;
        }
    }
}

static void hhsm_pkcs11_clear_session_handles(hhsm_pkcs11_state_t *state,void *session_usr,
        hhsm_session_id_t session_id)
{
    if((state==NULL)||(session_usr==NULL)) return;
    hhsm_pkcs11_lock(state);
    int session_index=hhsm_pkcs11_session_index_locked(state,session_usr,session_id);
    hhsm_pkcs11_clear_session_handles_locked(state,session_index);
    hhsm_pkcs11_unlock(state);
}

hhsm_error_t hhsm_pkcs11_object_get_session(hhsm_pkcs11_state_t *state,void *session_usr,
        hhsm_session_id_t session_id,CK_SESSION_HANDLE ck_session,hhsm_slot_id_t slot_id,
        uint64_t handle,hhsm_pkcs11_object_t *out_object)
{
    if((state==NULL)||(out_object==NULL)) return HHSM_ERR_INVALID_ARGUMENT;
    hhsm_pkcs11_lock(state);
    int session_index=hhsm_pkcs11_session_index_locked(state,session_usr,session_id);
    hhsm_pkcs11_object_t *entry=hhsm_pkcs11_object_in_range(state,handle);
    if((entry==NULL)||(entry->slot_id!=slot_id)||(session_index<0))
    {
        hhsm_pkcs11_unlock(state);
        return HHSM_ERR_INVALID_HANDLE;
    }
    if(entry->ck_handles[session_index]!=CK_INVALID_HANDLE)
    {
        hhsm_pkcs11_object_t snapshot=*entry;
        snapshot.ck_handle=entry->ck_handles[session_index];
        snapshot.ck_public_handle=entry->ck_public_handles[session_index];
        hhsm_pkcs11_unlock(state);
        *out_object=snapshot;
        return HHSM_OK;
    }
    hhsm_pkcs11_object_t base=*entry;
    hhsm_pkcs11_unlock(state);
    CK_OBJECT_HANDLE found=CK_INVALID_HANDLE;
    hhsm_error_t err=hhsm_pkcs11_find_ck_object(state,ck_session,base.object_class,
            base.id,base.id_length,base.label,&found);
    if(err!=HHSM_OK) return err;
    CK_OBJECT_HANDLE public_found=CK_INVALID_HANDLE;
    if(base.object_class==HHSM_OBJECT_CLASS_PRIVATE_KEY)
    {
        if(hhsm_pkcs11_find_ck_object(state,ck_session,HHSM_OBJECT_CLASS_PUBLIC_KEY,
                base.id,base.id_length,base.label,&public_found)!=HHSM_OK)
        {
            public_found=CK_INVALID_HANDLE;
        }
    }
    hhsm_pkcs11_lock(state);
    session_index=hhsm_pkcs11_session_index_locked(state,session_usr,session_id);
    entry=hhsm_pkcs11_object_in_range(state,handle);
    if((entry==NULL)||(entry->slot_id!=slot_id)||(session_index<0))
    {
        hhsm_pkcs11_unlock(state);
        return HHSM_ERR_INVALID_HANDLE;
    }
    entry->ck_handles[session_index]=found;
    entry->ck_public_handles[session_index]=public_found;
    entry->ck_handle=found;
    entry->ck_public_handle=public_found;
    hhsm_pkcs11_object_t snapshot=*entry;
    snapshot.ck_handle=found;
    snapshot.ck_public_handle=public_found;
    hhsm_pkcs11_unlock(state);
    *out_object=snapshot;
    return HHSM_OK;
}

hhsm_error_t hhsm_pkcs11_object_bind_session(hhsm_pkcs11_state_t *state,uint64_t handle,
        void *session_usr,hhsm_session_id_t session_id,CK_OBJECT_HANDLE ck_handle,
        CK_OBJECT_HANDLE ck_public_handle)
{
    if(state==NULL) return HHSM_ERR_INVALID_ARGUMENT;
    hhsm_pkcs11_lock(state);
    int session_index=hhsm_pkcs11_session_index_locked(state,session_usr,session_id);
    hhsm_pkcs11_object_t *entry=hhsm_pkcs11_object_in_range(state,handle);
    if((entry==NULL)||(session_index<0))
    {
        hhsm_pkcs11_unlock(state);
        return HHSM_ERR_INVALID_HANDLE;
    }
    entry->ck_handles[session_index]=ck_handle;
    entry->ck_public_handles[session_index]=ck_public_handle;
    entry->ck_handle=ck_handle;
    entry->ck_public_handle=ck_public_handle;
    hhsm_pkcs11_unlock(state);
    return HHSM_OK;
}

static bool hhsm_pkcs11_object_common_attrs(const hhsm_pkcs11_state_t *state,
        hhsm_pkcs11_template_t *builder,const hhsm_pkcs11_object_t *object)
{
    CK_OBJECT_CLASS ck_class=CKO_DATA;
    switch(object->object_class)
    {
    case HHSM_OBJECT_CLASS_DATA: ck_class=CKO_DATA; break;
    case HHSM_OBJECT_CLASS_CERTIFICATE: ck_class=CKO_CERTIFICATE; break;
    case HHSM_OBJECT_CLASS_PUBLIC_KEY: ck_class=CKO_PUBLIC_KEY; break;
    case HHSM_OBJECT_CLASS_PRIVATE_KEY: ck_class=CKO_PRIVATE_KEY; break;
    case HHSM_OBJECT_CLASS_SECRET_KEY: ck_class=CKO_SECRET_KEY; break;
    case HHSM_OBJECT_CLASS_DOMAIN_PARAMETERS: ck_class=CKO_DOMAIN_PARAMETERS; break;
    default: return false;
    }
    if(!hhsm_pkcs11_template_add_ulong(builder,CKA_CLASS,(CK_ULONG)ck_class)) return false;
    if(!hhsm_pkcs11_template_add_bool(builder,CKA_TOKEN,true)) return false;
    bool is_private=(object->object_class==HHSM_OBJECT_CLASS_PRIVATE_KEY) ||
                    (object->object_class==HHSM_OBJECT_CLASS_SECRET_KEY);
    if(!hhsm_pkcs11_template_add_bool(builder,CKA_PRIVATE,is_private)) return false;
    size_t label_length=hhsm_bounded_string_length(object->label,HHSM_OBJECT_LABEL_MAX);
    if(!hhsm_pkcs11_template_add_bytes(builder,CKA_LABEL,object->label,label_length)) return false;
    if(object->id_length>0U)
    {
        CK_ATTRIBUTE_TYPE id_attr=hhsm_pkcs11_object_id_attr(object->object_class);
        if(!hhsm_pkcs11_template_add_bytes(builder,id_attr,object->id,object->id_length)) return false;
    }
    if(!hhsm_pkcs11_template_add_bool(builder,CKA_MODIFIABLE,(object->flags&HHSM_OBJECT_FLAG_MODIFIABLE)!=0U)) return false;
    if(!hhsm_pkcs11_template_add_bool(builder,CKA_COPYABLE,(object->flags&HHSM_OBJECT_FLAG_COPYABLE)!=0U)) return false;
    if(!hhsm_pkcs11_template_add_bool(builder,CKA_DESTROYABLE,(object->flags&HHSM_OBJECT_FLAG_DESTROYABLE)!=0U)) return false;
    if(object->object_class==HHSM_OBJECT_CLASS_CERTIFICATE)
    {
        if(!hhsm_pkcs11_template_add_ulong(builder,CKA_CERTIFICATE_TYPE,0U)) return false;
    }
    if(hhsm_pkcs11_class_is_key(object->object_class))
    {
        CK_KEY_TYPE key_type=CKK_GENERIC_SECRET;
        if(!hhsm_pkcs11_key_type_state(state,object->object_class,object->algorithm,&key_type)) return false;
        if(!hhsm_pkcs11_template_add_ulong(builder,CKA_KEY_TYPE,(CK_ULONG)key_type)) return false;
        if(object->object_class!=HHSM_OBJECT_CLASS_PUBLIC_KEY)
        {
            if(!hhsm_pkcs11_template_add_bool(builder,CKA_SENSITIVE,(object->flags&HHSM_OBJECT_FLAG_SENSITIVE)!=0U)) return false;
            if(!hhsm_pkcs11_template_add_bool(builder,CKA_EXTRACTABLE,(object->flags&HHSM_OBJECT_FLAG_EXTRACTABLE)!=0U)) return false;
        }
        hhsm_pkcs11_usage_attrs(builder,object->object_class,object->usage);
    }
    if((object->flags&HHSM_OBJECT_FLAG_TRUSTED)!=0U &&
            ((object->object_class==HHSM_OBJECT_CLASS_PUBLIC_KEY) ||
             (object->object_class==HHSM_OBJECT_CLASS_CERTIFICATE)))
    {
        hhsm_pkcs11_template_add_bool(builder,CKA_TRUSTED,true);
    }
    return true;
}

typedef struct hhsm_pkcs11_import_ctx
{
    uint8_t buffer[160];
    uint8_t ec_params[64];
    size_t ec_params_length;
    hhsm_curve_t curve;
} hhsm_pkcs11_import_ctx_t;

static hhsm_error_t hhsm_pkcs11_import_key_attrs(const hhsm_pkcs11_state_t *state,
        hhsm_pkcs11_template_t *builder,
        hhsm_pkcs11_object_t *object,const hhsm_object_template_t *tmpl,
        const uint8_t *material,size_t material_length)
{
    if((builder==NULL) || (object==NULL) || (material==NULL) || (material_length==0U))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_pkcs11_import_ctx_t ctx;
    memset(&ctx,0,sizeof(ctx));
    if((object->object_class==HHSM_OBJECT_CLASS_DATA) ||
            (object->object_class==HHSM_OBJECT_CLASS_CERTIFICATE))
    {
        if(!hhsm_pkcs11_template_add_raw(builder,CKA_VALUE,material,material_length))
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        return HHSM_OK;
    }
    if(object->object_class==HHSM_OBJECT_CLASS_SECRET_KEY)
    {
        if(!hhsm_pkcs11_template_add_raw(builder,CKA_VALUE,material,material_length))
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        /* C_CreateObject由模块根据CKA_VALUE推导长度，显式CKA_VALUE_LEN会被严格模块拒绝。 */
        return HHSM_OK;
    }
    if((object->object_class!=HHSM_OBJECT_CLASS_PRIVATE_KEY) &&
            (object->object_class!=HHSM_OBJECT_CLASS_PUBLIC_KEY))
    {
        return HHSM_ERR_NOT_SUPPORTED;
    }
    hhsm_mechanism_t algorithm=object->algorithm;
    bool is_private=(object->object_class==HHSM_OBJECT_CLASS_PRIVATE_KEY);
    if((algorithm==HHSM_MECH_RSA_PKCS1_V15) || (algorithm==HHSM_MECH_RSA_PSS) ||
            (algorithm==HHSM_MECH_RSA_OAEP) || (algorithm==HHSM_MECH_RSA_RSASVE))
    {
        hhsm_asym_blob_t blob;
        if(!hhsm_asym_is_blob(material,material_length) ||
                !hhsm_asym_blob_parse(material,material_length,&blob))
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        if((is_private && blob.kind!=HHSM_ASYM_KIND_PRIVATE) ||
                ((!is_private) && blob.kind!=HHSM_ASYM_KIND_PUBLIC))
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        const hhsm_asym_field_t *n=hhsm_asym_field_find(&blob,1);
        const hhsm_asym_field_t *e=hhsm_asym_field_find(&blob,2);
        if((n==NULL) || (e==NULL))
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        if(!hhsm_pkcs11_template_add_raw(builder,CKA_MODULUS,n->data,n->length)) return HHSM_ERR_INVALID_ARGUMENT;
        if(!hhsm_pkcs11_template_add_raw(builder,CKA_PUBLIC_EXPONENT,e->data,e->length)) return HHSM_ERR_INVALID_ARGUMENT;
        if(is_private)
        {
            const hhsm_asym_field_t *d=hhsm_asym_field_find(&blob,3);
            if(d==NULL) return HHSM_ERR_INVALID_ARGUMENT;
            if(!hhsm_pkcs11_template_add_raw(builder,CKA_PRIVATE_EXPONENT,d->data,d->length)) return HHSM_ERR_INVALID_ARGUMENT;
            const hhsm_asym_field_t *p=hhsm_asym_field_find(&blob,4);
            const hhsm_asym_field_t *q=hhsm_asym_field_find(&blob,5);
            const hhsm_asym_field_t *dp=hhsm_asym_field_find(&blob,6);
            const hhsm_asym_field_t *dq=hhsm_asym_field_find(&blob,7);
            const hhsm_asym_field_t *qinv=hhsm_asym_field_find(&blob,8);
            if((p!=NULL) && (q!=NULL) && (dp!=NULL) && (dq!=NULL) && (qinv!=NULL))
            {
                if(!hhsm_pkcs11_template_add_raw(builder,CKA_PRIME_1,p->data,p->length)) return HHSM_ERR_INVALID_ARGUMENT;
                if(!hhsm_pkcs11_template_add_raw(builder,CKA_PRIME_2,q->data,q->length)) return HHSM_ERR_INVALID_ARGUMENT;
                if(!hhsm_pkcs11_template_add_raw(builder,CKA_EXPONENT_1,dp->data,dp->length)) return HHSM_ERR_INVALID_ARGUMENT;
                if(!hhsm_pkcs11_template_add_raw(builder,CKA_EXPONENT_2,dq->data,dq->length)) return HHSM_ERR_INVALID_ARGUMENT;
                if(!hhsm_pkcs11_template_add_raw(builder,CKA_COEFFICIENT,qinv->data,qinv->length)) return HHSM_ERR_INVALID_ARGUMENT;
            }
        }
        return HHSM_OK;
    }
    if((algorithm==HHSM_MECH_ECDSA) || (algorithm==HHSM_MECH_ECDH))
    {
        hhsm_curve_t curve=HHSM_CURVE_NONE;
        const uint8_t *key_data=NULL;
        size_t key_length=0U;
        uint8_t point[160];
        memset(point,0,sizeof(point));
        size_t point_length=0U;
        if(hhsm_asym_is_blob(material,material_length))
        {
            hhsm_asym_blob_t blob;
            if(!hhsm_asym_blob_parse(material,material_length,&blob))
            {
                return HHSM_ERR_INVALID_ARGUMENT;
            }
            if((is_private && blob.kind!=HHSM_ASYM_KIND_PRIVATE) ||
                    ((!is_private) && blob.kind!=HHSM_ASYM_KIND_PUBLIC))
            {
                return HHSM_ERR_INVALID_ARGUMENT;
            }
            curve=hhsm_asym_curve_from_key_blob(&blob);
            const hhsm_asym_field_t *f=hhsm_asym_field_find(&blob,is_private?1U:2U);
            if(f==NULL) return HHSM_ERR_INVALID_ARGUMENT;
            key_data=f->data; key_length=f->length;
        }
        else
        {
            key_data=material; key_length=material_length;
            if((tmpl!=NULL) && (tmpl->struct_size==0U || tmpl->struct_size>=offsetof(hhsm_object_template_t,parameters)+sizeof(tmpl->parameters)))
            {
                if((tmpl->parameters!=NULL) && (tmpl->parameters->curve!=HHSM_CURVE_NONE))
                {
                    curve=tmpl->parameters->curve;
                }
            }
            if(curve==HHSM_CURVE_NONE)
            {
                curve=HHSM_CURVE_P256;
            }
        }
        if(curve==HHSM_CURVE_NONE)
        {
            curve=HHSM_CURVE_P256;
        }
        if(!hhsm_pkcs11_curve_to_oid(curve,ctx.ec_params,sizeof(ctx.ec_params),&ctx.ec_params_length))
        {
            return HHSM_ERR_NOT_SUPPORTED;
        }
        ctx.curve=curve;
        if(!hhsm_pkcs11_template_add_bytes(builder,CKA_EC_PARAMS,ctx.ec_params,ctx.ec_params_length))
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        if(is_private)
        {
            size_t curve_bytes=hhsm_ec_curve_bytes(curve);
            if(curve_bytes==0U || key_length!=curve_bytes)
            {
                return HHSM_ERR_INVALID_ARGUMENT;
            }
            if(!hhsm_pkcs11_template_add_raw(builder,CKA_VALUE,key_data,key_length))
            {
                return HHSM_ERR_INVALID_ARGUMENT;
            }
            /* 缓存压缩公钥点；同时尝试提供CKA_EC_POINT，严格模块拒绝时创建阶段自动移除。 */
            if(hhsm_ec_prime_pub_from_priv(curve,point,sizeof(point),&point_length,key_data,key_length))
            {
                if(point_length<=sizeof(object->cached_public_point))
                {
                    memcpy(object->cached_public_point,point,point_length);
                    object->cached_public_point_length=(uint32_t)point_length;
                }
                uint8_t uncompressed[160];
                size_t uncompressed_length=0U;
                if(point_length==(curve_bytes+1U) &&
                        hhsm_ec_uncompress_public(curve,point,point_length,uncompressed,sizeof(uncompressed),&uncompressed_length))
                {
                    uint8_t der[256];
                    size_t der_length=0U;
                    if(hhsm_pkcs11_der_wrap_octet_string(uncompressed,uncompressed_length,der,sizeof(der),&der_length))
                    {
                        hhsm_pkcs11_template_add_bytes(builder,CKA_EC_POINT,der,der_length);
                    }
                }
            }
        }
        else
        {
            if(key_length==(hhsm_ec_curve_bytes(curve)+1U) && (key_data[0]==0x02U || key_data[0]==0x03U))
            {
                uint8_t uncompressed[160];
                size_t uncompressed_length=0U;
                if(!hhsm_ec_uncompress_public(curve,key_data,key_length,uncompressed,sizeof(uncompressed),&uncompressed_length))
                {
                    return HHSM_ERR_INVALID_ARGUMENT;
                }
                if(!hhsm_pkcs11_der_wrap_octet_string(uncompressed,uncompressed_length,ctx.buffer,sizeof(ctx.buffer),&point_length))
                {
                    return HHSM_ERR_INVALID_ARGUMENT;
                }
                if(!hhsm_pkcs11_template_add_bytes(builder,CKA_EC_POINT,ctx.buffer,point_length))
                {
                    return HHSM_ERR_INVALID_ARGUMENT;
                }
            }
            else if(key_length==(1U+2U*hhsm_ec_curve_bytes(curve)) || key_length==hhsm_ec_curve_bytes(curve) ||
                    (key_length==(hhsm_ec_curve_bytes(curve)+1U)))
            {
                if(key_length==(hhsm_ec_curve_bytes(curve)+1U) && key_data[0]==0x04U)
                {
                    return HHSM_ERR_INVALID_ARGUMENT;
                }
                const uint8_t *raw_point=key_data;
                size_t raw_length=key_length;
                if(key_length==(hhsm_ec_curve_bytes(curve)+1U))
                {
                    raw_point++;
                    raw_length--;
                }
                if(!hhsm_pkcs11_der_wrap_octet_string(raw_point,raw_length,ctx.buffer,sizeof(ctx.buffer),&point_length))
                {
                    return HHSM_ERR_INVALID_ARGUMENT;
                }
                if(!hhsm_pkcs11_template_add_bytes(builder,CKA_EC_POINT,ctx.buffer,point_length))
                {
                    return HHSM_ERR_INVALID_ARGUMENT;
                }
            }
            else
            {
                return HHSM_ERR_INVALID_ARGUMENT;
            }
        }
        (void)ctx.curve;
        return HHSM_OK;
    }
    if(algorithm==HHSM_MECH_EDDSA)
    {
        size_t point_length=0U;
        hhsm_eddsa_algorithm_t ed_alg;
        if(tmpl!=NULL && (tmpl->struct_size==0U || tmpl->struct_size>=offsetof(hhsm_object_template_t,parameters)+sizeof(tmpl->parameters)) &&
                (tmpl->parameters!=NULL) && (tmpl->parameters->algorithm==HHSM_EDDSA_ED448))
        {
            ed_alg=HHSM_EDDSA_ED448;
        }
        else
        {
            ed_alg=(material_length==57U)?HHSM_EDDSA_ED448:HHSM_EDDSA_ED25519;
        }
        size_t expected=(ed_alg==HHSM_EDDSA_ED448)?57U:32U;
        if(material_length!=expected)
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        if(!hhsm_pkcs11_ed_curve_to_oid(ed_alg,ctx.ec_params,sizeof(ctx.ec_params),&ctx.ec_params_length))
        {
            return HHSM_ERR_NOT_SUPPORTED;
        }
        if(!hhsm_pkcs11_template_add_bytes(builder,CKA_EC_PARAMS,ctx.ec_params,ctx.ec_params_length)) return HHSM_ERR_INVALID_ARGUMENT;
        if(is_private)
        {
            if(!hhsm_pkcs11_template_add_raw(builder,CKA_VALUE,material,material_length)) return HHSM_ERR_INVALID_ARGUMENT;
        }
        else
        {
            if(!hhsm_pkcs11_der_wrap_octet_string(material,material_length,ctx.buffer,sizeof(ctx.buffer),&point_length))
            {
                return HHSM_ERR_INVALID_ARGUMENT;
            }
            if(!hhsm_pkcs11_template_add_bytes(builder,CKA_EC_POINT,ctx.buffer,point_length)) return HHSM_ERR_INVALID_ARGUMENT;
        }
        return HHSM_OK;
    }
    if((algorithm==HHSM_MECH_X25519) || (algorithm==HHSM_MECH_X448))
    {
        hhsm_curve_t curve=(algorithm==HHSM_MECH_X448)?HHSM_CURVE_X448:HHSM_CURVE_X25519;
        if(!hhsm_pkcs11_curve_to_oid(curve,ctx.ec_params,sizeof(ctx.ec_params),&ctx.ec_params_length))
        {
            return HHSM_ERR_NOT_SUPPORTED;
        }
        if(!hhsm_pkcs11_template_add_bytes(builder,CKA_EC_PARAMS,ctx.ec_params,ctx.ec_params_length)) return HHSM_ERR_INVALID_ARGUMENT;
        if(is_private)
        {
            if(!hhsm_pkcs11_template_add_raw(builder,CKA_VALUE,material,material_length)) return HHSM_ERR_INVALID_ARGUMENT;
        }
        else
        {
            if(!hhsm_pkcs11_template_add_raw(builder,CKA_EC_POINT,material,material_length)) return HHSM_ERR_INVALID_ARGUMENT;
        }
        return HHSM_OK;
    }
    hhsm_pkcs11_mech_binding_t binding;
    if(hhsm_pkcs11_mechanism_binding(state,algorithm,&binding) &&
            ((binding.flags&(HHSM_PKCS11_MECH_BINDING_FLAG_SIGN|
                             HHSM_PKCS11_MECH_BINDING_FLAG_KEM))!=0U))
    {
        const hhsm_mechanism_params_t *mechanism_params=NULL;
        if(tmpl!=NULL && (tmpl->struct_size==0U ||
                tmpl->struct_size>=offsetof(hhsm_object_template_t,parameters)+sizeof(tmpl->parameters)) &&
                (tmpl->parameters!=NULL))
        {
            if(!hhsm_struct_size_ok(tmpl->parameters->struct_size,sizeof(hhsm_mechanism_params_t)))
            {
                return HHSM_ERR_INVALID_ARGUMENT;
            }
            mechanism_params=tmpl->parameters;
        }
        CK_ULONG parameter_set=0U;
        if(!hhsm_pkcs11_mechanism_parameter_set(state,algorithm,mechanism_params,
                &parameter_set,&binding))
        {
            return HHSM_ERR_NOT_SUPPORTED;
        }
        if(!hhsm_pkcs11_template_add_raw(builder,CKA_VALUE,material,material_length))
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        if(!hhsm_pkcs11_template_add_ulong(builder,CKA_PARAMETER_SET,parameter_set))
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        (void)is_private;
        return HHSM_OK;
    }
    return HHSM_ERR_NOT_SUPPORTED;
}

static hhsm_error_t hhsm_pkcs11_import_object(hhsm_pkcs11_state_t *state,void *session_usr,
        hhsm_session_id_t session_id,const hhsm_object_template_t *params,
        hhsm_pkcs11_template_t *builder,hhsm_pkcs11_object_t *object_out)
{
    if((state==NULL) || (params==NULL) || (builder==NULL) || (object_out==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if(!hhsm_struct_size_ok(params->struct_size,offsetof(hhsm_object_template_t,parameters)))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if((params->material==NULL) && (params->material_length!=0U))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if((params->material==NULL) || (params->material_length==0U))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_pkcs11_object_t meta;
    memset(&meta,0,sizeof(meta));
    hhsm_error_t err=hhsm_pkcs11_normalize_metadata(params,&meta);
    if(err!=HHSM_OK)
    {
        return err;
    }
    if(hhsm_pkcs11_class_is_key(meta.object_class))
    {
        if((meta.object_class==HHSM_OBJECT_CLASS_PRIVATE_KEY) &&
                ((meta.flags&HHSM_OBJECT_FLAG_COPYABLE)!=0U))
        {
            /* 保留模板值，复制策略由provider层再次判定。 */
        }
        hhsm_object_record_t *record=(hhsm_object_record_t *)state->services.alloc(sizeof(hhsm_object_record_t),
                state->services.mem_usr);
        if(record==NULL)
        {
            return HHSM_ERR_NO_MEMORY;
        }
        memset(record,0,sizeof(*record));
        record->object_class=params->object_class;
        record->flags=params->flags;
        record->usage=params->usage;
        record->algorithm=params->algorithm;
        record->allowed_mechanism_count=params->allowed_mechanism_count;
        memcpy(record->allowed_mechanisms,params->allowed_mechanisms,sizeof(record->allowed_mechanisms));
        record->id_length=params->id_length;
        if(params->id_length<=HHSM_OBJECT_ID_MAX)
        {
            memcpy(record->id,params->id,params->id_length);
        }
        memcpy(record->label,params->label,sizeof(record->label));
        uint64_t now=hhsm_pkcs11_now(state);
        err=hhsm_object_normalize_record(record,params->material,params->material_length,true,now);
        if((err==HHSM_OK) && (!hhsm_mech_pq_handles(record->algorithm)) &&
                (!hhsm_mech_stateful_handles(record->algorithm)))
        {
            err=hhsm_mech_validate_key(record);
        }
        if(err==HHSM_OK)
        {
            meta.flags=record->flags;
            meta.allowed_mechanism_count=record->allowed_mechanism_count;
            memcpy(meta.allowed_mechanisms,record->allowed_mechanisms,sizeof(meta.allowed_mechanisms));
            meta.material_length=(uint32_t)record->material_length;
        }
        hhsm_secure_zero(record,sizeof(*record));
        state->services.free(record,state->services.mem_usr);
        if(err!=HHSM_OK)
        {
            return err;
        }
    }
    else
    {
        meta.flags=0U;
        meta.flags|=HHSM_OBJECT_FLAG_EXTRACTABLE|HHSM_OBJECT_FLAG_MODIFIABLE|
                     HHSM_OBJECT_FLAG_COPYABLE|HHSM_OBJECT_FLAG_DESTROYABLE;
        if(params->flags&HHSM_OBJECT_FLAG_NEVER_EXTRACTABLE)
        {
            meta.flags|=HHSM_OBJECT_FLAG_NEVER_EXTRACTABLE;
            meta.flags&=(uint32_t)~HHSM_OBJECT_FLAG_EXTRACTABLE;
        }
        if(params->flags&HHSM_OBJECT_FLAG_TRUSTED) meta.flags|=HHSM_OBJECT_FLAG_TRUSTED;
        if(params->flags&HHSM_OBJECT_FLAG_SENSITIVE) meta.flags|=HHSM_OBJECT_FLAG_SENSITIVE;
        meta.material_length=(uint32_t)params->material_length;
    }
    if(!hhsm_pkcs11_object_common_attrs(state,builder,&meta))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if(hhsm_pkcs11_class_is_key(meta.object_class))
    {
        err=hhsm_pkcs11_import_key_attrs(state,builder,&meta,params,params->material,params->material_length);
        if(err!=HHSM_OK)
        {
            return err;
        }
    }
    else
    {
        if(!hhsm_pkcs11_template_add_raw(builder,CKA_VALUE,params->material,params->material_length))
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        if((meta.object_class!=HHSM_OBJECT_CLASS_DATA) &&
                (meta.object_class!=HHSM_OBJECT_CLASS_CERTIFICATE))
        {
            return HHSM_ERR_NOT_SUPPORTED;
        }
    }
    /* 导入的明文数据/证书对象允许更新属性与删除。 */
    if((meta.object_class==HHSM_OBJECT_CLASS_DATA) ||
            (meta.object_class==HHSM_OBJECT_CLASS_CERTIFICATE))
    {
        meta.flags|=HHSM_OBJECT_FLAG_EXTRACTABLE|HHSM_OBJECT_FLAG_MODIFIABLE|
                    HHSM_OBJECT_FLAG_COPYABLE|HHSM_OBJECT_FLAG_DESTROYABLE;
    }
    (void)session_usr;
    (void)session_id;
    *object_out=meta;
    return HHSM_OK;
}

static CK_MECHANISM_TYPE hhsm_pkcs11_secret_keygen_mechanism(hhsm_mechanism_t algorithm,
        size_t *default_length)
{
    if(default_length==NULL) return 0U;
    switch(algorithm)
    {
    case HHSM_MECH_AES_ECB: case HHSM_MECH_AES_CBC: case HHSM_MECH_AES_CTR:
    case HHSM_MECH_AES_GCM: case HHSM_MECH_AES_CCM: case HHSM_MECH_AES_CTS:
    case HHSM_MECH_AES_KEY_WRAP: case HHSM_MECH_AES_KEY_WRAP_PAD:
    case HHSM_MECH_CMAC_AES: case HHSM_MECH_GMAC_AES:
        *default_length=32U; return CKM_AES_KEY_GEN;
    case HHSM_MECH_DES_ECB: case HHSM_MECH_DES_CBC:
        *default_length=8U; return CKM_DES_KEY_GEN;
    case HHSM_MECH_DES3_ECB: case HHSM_MECH_DES3_CBC: case HHSM_MECH_DES3_KEY_WRAP:
    case HHSM_MECH_CMAC_DES3:
        *default_length=24U; return CKM_DES3_KEY_GEN;
    case HHSM_MECH_ARIA_ECB: case HHSM_MECH_ARIA_CBC: case HHSM_MECH_ARIA_GCM:
        *default_length=32U; return CKM_ARIA_KEY_GEN;
    case HHSM_MECH_CAMELLIA_ECB: case HHSM_MECH_CAMELLIA_CBC: case HHSM_MECH_CAMELLIA_GCM:
        *default_length=32U; return CKM_CAMELLIA_KEY_GEN;
    case HHSM_MECH_SM4_ECB: case HHSM_MECH_SM4_CBC: case HHSM_MECH_SM4_GCM:
        *default_length=16U; return CKM_SM4_KEY_GEN;
    case HHSM_MECH_SEED_ECB: case HHSM_MECH_SEED_CBC:
        *default_length=16U; return CKM_SEED_KEY_GEN;
    case HHSM_MECH_BLOWFISH_CBC:
        *default_length=16U; return CKM_BLOWFISH_KEY_GEN;
    case HHSM_MECH_TWOFISH_CBC:
        *default_length=32U; return CKM_TWOFISH_KEY_GEN;
    default:
        *default_length=32U; return CKM_GENERIC_SECRET_KEY_GEN;
    }
}

static hhsm_error_t hhsm_pkcs11_generate_object(hhsm_pkcs11_state_t *state,void *session_usr,
        hhsm_session_id_t session_id,const hhsm_object_template_t *params,
        CK_SESSION_HANDLE ck_session,hhsm_pkcs11_object_t *object_out,
        CK_OBJECT_HANDLE *out_ck_handle,CK_OBJECT_HANDLE *out_ck_public_handle)
{
    if((state==NULL) || (params==NULL) || (object_out==NULL) || (out_ck_handle==NULL) ||
            (out_ck_public_handle==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    *out_ck_handle=CK_INVALID_HANDLE;
    *out_ck_public_handle=CK_INVALID_HANDLE;
    if((params->material!=NULL) || (params->material_length!=0U))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_pkcs11_object_t meta;
    memset(&meta,0,sizeof(meta));
    hhsm_error_t err=hhsm_pkcs11_normalize_metadata(params,&meta);
    if(err!=HHSM_OK)
    {
        return err;
    }
    if(!hhsm_mech_lookup_info(meta.algorithm,NULL))
    {
        return HHSM_ERR_NOT_SUPPORTED;
    }
    if(!hhsm_mech_policy_allows(meta.algorithm,state->mechanism_policy))
    {
        return HHSM_ERR_POLICY;
    }
    if(!hhsm_pkcs11_supports_mechanism(state,meta.algorithm))
    {
        return HHSM_ERR_NOT_SUPPORTED;
    }
    hhsm_pkcs11_template_t *builder=(hhsm_pkcs11_template_t *)state->services.alloc(
            sizeof(hhsm_pkcs11_template_t),state->services.mem_usr);
    if(builder==NULL)
    {
        return HHSM_ERR_NO_MEMORY;
    }
    hhsm_pkcs11_template_init(builder);
    CK_MECHANISM mechanism;
    memset(&mechanism,0,sizeof(mechanism));
    uint8_t param_storage[64];
    memset(param_storage,0,sizeof(param_storage));
    CK_RV rv=CKR_FUNCTION_NOT_SUPPORTED;
    if(meta.object_class==HHSM_OBJECT_CLASS_SECRET_KEY)
    {
        size_t default_length=32U;
        CK_MECHANISM_TYPE keygen=hhsm_pkcs11_secret_keygen_mechanism(meta.algorithm,&default_length);
        size_t length=default_length;
        if((params->struct_size==0U) || (params->struct_size>=offsetof(hhsm_object_template_t,parameters)+sizeof(params->parameters)))
        {
            if((params->parameters!=NULL) && (params->parameters->key_bits!=0U))
            {
                if((params->parameters->key_bits%8U)!=0U)
                {
                    state->services.free(builder,state->services.mem_usr);
                    return HHSM_ERR_INVALID_ARGUMENT;
                }
                length=params->parameters->key_bits/8U;
            }
        }
        if((length==0U) || (length>256U))
        {
            state->services.free(builder,state->services.mem_usr);
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        if(!hhsm_pkcs11_object_common_attrs(state,builder,&meta))
        {
            state->services.free(builder,state->services.mem_usr);
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        if((keygen==CKM_DES_KEY_GEN) || (keygen==CKM_DES3_KEY_GEN))
        {
            length=default_length;
        }
        else
        {
            hhsm_pkcs11_template_add_ulong(builder,CKA_VALUE_LEN,(CK_ULONG)length);
        }
        mechanism.mechanism=keygen;
        rv=state->fn->C_GenerateKey!=NULL?
           state->fn->C_GenerateKey(ck_session,&mechanism,builder->attrs,(CK_ULONG)builder->count,out_ck_handle):
           CKR_FUNCTION_NOT_SUPPORTED;
        meta.material_length=(uint32_t)length;
    }
    else if((meta.object_class==HHSM_OBJECT_CLASS_PRIVATE_KEY) ||
            (meta.object_class==HHSM_OBJECT_CLASS_PUBLIC_KEY))
    {
        if(meta.object_class!=HHSM_OBJECT_CLASS_PRIVATE_KEY)
        {
            state->services.free(builder,state->services.mem_usr);
            return HHSM_ERR_POLICY;
        }
        hhsm_pkcs11_template_t *public_builder=(hhsm_pkcs11_template_t *)state->services.alloc(
                sizeof(hhsm_pkcs11_template_t),state->services.mem_usr);
        if(public_builder==NULL)
        {
            state->services.free(builder,state->services.mem_usr);
            return HHSM_ERR_NO_MEMORY;
        }
        hhsm_pkcs11_template_init(public_builder);
        hhsm_pkcs11_object_t public_meta=meta;
        public_meta.object_class=HHSM_OBJECT_CLASS_PUBLIC_KEY;
        public_meta.usage=HHSM_OBJECT_USAGE_NONE;
        if(meta.usage&HHSM_OBJECT_USAGE_SIGN) public_meta.usage|=HHSM_OBJECT_USAGE_VERIFY;
        if(meta.usage&HHSM_OBJECT_USAGE_DECRYPT) public_meta.usage|=HHSM_OBJECT_USAGE_ENCRYPT;
        if(meta.usage&HHSM_OBJECT_USAGE_UNWRAP) public_meta.usage|=HHSM_OBJECT_USAGE_WRAP;
        if(meta.usage&HHSM_OBJECT_USAGE_DERIVE) public_meta.usage|=HHSM_OBJECT_USAGE_NONE;
        public_meta.flags=HHSM_OBJECT_FLAG_EXTRACTABLE|HHSM_OBJECT_FLAG_MODIFIABLE|
                          HHSM_OBJECT_FLAG_COPYABLE|HHSM_OBJECT_FLAG_DESTROYABLE;
        if(!hhsm_pkcs11_object_common_attrs(state,public_builder,&public_meta) ||
                !hhsm_pkcs11_object_common_attrs(state,builder,&meta))
        {
            state->services.free(public_builder,state->services.mem_usr);
            state->services.free(builder,state->services.mem_usr);
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        hhsm_mechanism_t algorithm=meta.algorithm;
        CK_OBJECT_HANDLE pub_handle=CK_INVALID_HANDLE;
        CK_OBJECT_HANDLE priv_handle=CK_INVALID_HANDLE;
        CK_KEY_TYPE key_type=CKK_RSA;
        hhsm_pkcs11_mech_binding_t binding;
        bool has_binding=hhsm_pkcs11_mechanism_binding(state,algorithm,&binding);
        if(!hhsm_pkcs11_key_type_state(state,HHSM_OBJECT_CLASS_PRIVATE_KEY,algorithm,&key_type))
        {
            state->services.free(public_builder,state->services.mem_usr);
            state->services.free(builder,state->services.mem_usr);
            return HHSM_ERR_NOT_SUPPORTED;
        }
        const hhsm_mechanism_params_t *mechanism_params=NULL;
        if((params->struct_size==0U) ||
                (params->struct_size>=offsetof(hhsm_object_template_t,parameters)+sizeof(params->parameters)))
        {
            if(params->parameters!=NULL)
            {
                if(!hhsm_struct_size_ok(params->parameters->struct_size,sizeof(hhsm_mechanism_params_t)))
                {
                    state->services.free(public_builder,state->services.mem_usr);
                    state->services.free(builder,state->services.mem_usr);
                    return HHSM_ERR_INVALID_ARGUMENT;
                }
                mechanism_params=params->parameters;
            }
        }
        if(key_type==CKK_RSA)
        {
            mechanism.mechanism=CKM_RSA_PKCS_KEY_PAIR_GEN;
            size_t bits=2048U;
            uint32_t exponent=65537U;
            if((params->struct_size==0U) || (params->struct_size>=offsetof(hhsm_object_template_t,parameters)+sizeof(params->parameters)))
            {
                if(params->parameters!=NULL)
                {
                    if(params->parameters->key_bits!=0U) bits=params->parameters->key_bits;
                    if(params->parameters->public_exponent!=0U) exponent=params->parameters->public_exponent;
                }
            }
            if((bits<512U) || (bits>16384U))
            {
                state->services.free(public_builder,state->services.mem_usr);
                state->services.free(builder,state->services.mem_usr);
                return HHSM_ERR_INVALID_ARGUMENT;
            }
            uint8_t exponent_bytes[8];
            size_t exponent_length=0U;
            uint32_t value=exponent;
            while(value>0U)
            {
                exponent_bytes[sizeof(exponent_bytes)-1U-exponent_length]=(uint8_t)(value&0xFFU);
                exponent_length++;
                value>>=8U;
            }
            hhsm_pkcs11_template_add_ulong(public_builder,CKA_MODULUS_BITS,(CK_ULONG)bits);
            hhsm_pkcs11_template_add_bytes(public_builder,CKA_PUBLIC_EXPONENT,
                    exponent_bytes+sizeof(exponent_bytes)-exponent_length,exponent_length);
            meta.material_length=(uint32_t)((bits+7U)/8U);
        }
        else if(key_type==CKK_EC)
        {
            hhsm_curve_t curve=HHSM_CURVE_P256;
            if((params->struct_size==0U) || (params->struct_size>=offsetof(hhsm_object_template_t,parameters)+sizeof(params->parameters)))
            {
                if((params->parameters!=NULL) && (params->parameters->curve!=HHSM_CURVE_NONE))
                {
                    curve=params->parameters->curve;
                }
            }
            uint8_t oid[64];
            size_t oid_length=0U;
            if(!hhsm_pkcs11_curve_to_oid(curve,oid,sizeof(oid),&oid_length))
            {
                state->services.free(public_builder,state->services.mem_usr);
                state->services.free(builder,state->services.mem_usr);
                return HHSM_ERR_NOT_SUPPORTED;
            }
            /* CKA_EC_PARAMS只能出现在公钥生成模板，私钥模板携带会被严格模块拒绝。 */
            if(!hhsm_pkcs11_template_add_bytes(public_builder,CKA_EC_PARAMS,oid,oid_length))
            {
                state->services.free(public_builder,state->services.mem_usr);
                state->services.free(builder,state->services.mem_usr);
                return HHSM_ERR_INVALID_ARGUMENT;
            }
            mechanism.mechanism=CKM_EC_KEY_PAIR_GEN;
            meta.material_length=(uint32_t)hhsm_ec_curve_bytes(curve);
        }
        else if(key_type==CKK_EC_EDWARDS)
        {
            hhsm_eddsa_algorithm_t ed_alg=HHSM_EDDSA_ED25519;
            if((params->struct_size==0U) || (params->struct_size>=offsetof(hhsm_object_template_t,parameters)+sizeof(params->parameters)))
            {
                if((params->parameters!=NULL) && (params->parameters->algorithm==HHSM_EDDSA_ED448))
                {
                    ed_alg=HHSM_EDDSA_ED448;
                }
            }
            uint8_t oid[16];
            size_t oid_length=0U;
            if(!hhsm_pkcs11_ed_curve_to_oid(ed_alg,oid,sizeof(oid),&oid_length))
            {
                state->services.free(public_builder,state->services.mem_usr);
                state->services.free(builder,state->services.mem_usr);
                return HHSM_ERR_NOT_SUPPORTED;
            }
            /* CKA_EC_PARAMS只能出现在公钥生成模板，私钥模板携带会被严格模块拒绝。 */
            if(!hhsm_pkcs11_template_add_bytes(public_builder,CKA_EC_PARAMS,oid,oid_length))
            {
                state->services.free(public_builder,state->services.mem_usr);
                state->services.free(builder,state->services.mem_usr);
                return HHSM_ERR_INVALID_ARGUMENT;
            }
            mechanism.mechanism=CKM_EC_EDWARDS_KEY_PAIR_GEN;
            meta.material_length=(ed_alg==HHSM_EDDSA_ED448)?57U:32U;
        }
        else if(key_type==CKK_EC_MONTGOMERY)
        {
            hhsm_curve_t curve=(algorithm==HHSM_MECH_X448)?HHSM_CURVE_X448:HHSM_CURVE_X25519;
            uint8_t oid[16];
            size_t oid_length=0U;
            if(!hhsm_pkcs11_curve_to_oid(curve,oid,sizeof(oid),&oid_length))
            {
                state->services.free(public_builder,state->services.mem_usr);
                state->services.free(builder,state->services.mem_usr);
                return HHSM_ERR_NOT_SUPPORTED;
            }
            /* CKA_EC_PARAMS只能出现在公钥生成模板，私钥模板携带会被严格模块拒绝。 */
            if(!hhsm_pkcs11_template_add_bytes(public_builder,CKA_EC_PARAMS,oid,oid_length))
            {
                state->services.free(public_builder,state->services.mem_usr);
                state->services.free(builder,state->services.mem_usr);
                return HHSM_ERR_INVALID_ARGUMENT;
            }
            mechanism.mechanism=CKM_EC_MONTGOMERY_KEY_PAIR_GEN;
            meta.material_length=(algorithm==HHSM_MECH_X448)?56U:32U;
        }
        else if(has_binding && (binding.flags&(HHSM_PKCS11_MECH_BINDING_FLAG_SIGN|
                                              HHSM_PKCS11_MECH_BINDING_FLAG_KEM|
                                              HHSM_PKCS11_MECH_BINDING_FLAG_STATEFUL))!=0U)
        {
            if((binding.keygen_mechanism==0U) ||
                    ((binding.flags&HHSM_PKCS11_MECH_BINDING_FLAG_KEYGEN)==0U))
            {
                state->services.free(public_builder,state->services.mem_usr);
                state->services.free(builder,state->services.mem_usr);
                return HHSM_ERR_NOT_SUPPORTED;
            }
            if(!hhsm_pkcs11_any_slot_has(state,binding.keygen_mechanism))
            {
                state->services.free(public_builder,state->services.mem_usr);
                state->services.free(builder,state->services.mem_usr);
                return HHSM_ERR_NOT_SUPPORTED;
            }
            bool attributes_ok=true;
            if((binding.flags&HHSM_PKCS11_MECH_BINDING_FLAG_PARAM_SET)!=0U)
            {
                CK_ULONG parameter_set=0U;
                if(!hhsm_pkcs11_mechanism_parameter_set(state,algorithm,mechanism_params,
                        &parameter_set,&binding))
                {
                    state->services.free(public_builder,state->services.mem_usr);
                    state->services.free(builder,state->services.mem_usr);
                    return HHSM_ERR_NOT_SUPPORTED;
                }
                attributes_ok=attributes_ok &&
                    hhsm_pkcs11_template_add_ulong(public_builder,CKA_PARAMETER_SET,parameter_set) &&
                    hhsm_pkcs11_template_add_ulong(builder,CKA_PARAMETER_SET,parameter_set);
            }
            else if((binding.flags&HHSM_PKCS11_MECH_BINDING_FLAG_STATEFUL)!=0U)
            {
                if(binding.parameter_set!=0U)
                {
                    attributes_ok=attributes_ok &&
                        hhsm_pkcs11_template_add_ulong(public_builder,CKA_PARAMETER_SET,binding.parameter_set) &&
                        hhsm_pkcs11_template_add_ulong(builder,CKA_PARAMETER_SET,binding.parameter_set);
                }
                if(algorithm==HHSM_MECH_HSS)
                {
                    CK_ULONG levels=(mechanism_params!=NULL)?(CK_ULONG)mechanism_params->hss_levels:0U;
                    if(levels==0U) levels=2U;
                    attributes_ok=attributes_ok &&
                        hhsm_pkcs11_template_add_ulong(public_builder,CKA_HSS_LEVELS,levels) &&
                        hhsm_pkcs11_template_add_ulong(builder,CKA_HSS_LEVELS,levels);
                    if((mechanism_params!=NULL)&&(mechanism_params->lms_type!=0U))
                    {
                        attributes_ok=attributes_ok &&
                            hhsm_pkcs11_template_add_ulong(public_builder,CKA_HSS_LMS_TYPE,
                                    (CK_ULONG)mechanism_params->lms_type) &&
                            hhsm_pkcs11_template_add_ulong(builder,CKA_HSS_LMS_TYPE,
                                    (CK_ULONG)mechanism_params->lms_type);
                    }
                    if((mechanism_params!=NULL)&&(mechanism_params->ots_type!=0U))
                    {
                        attributes_ok=attributes_ok &&
                            hhsm_pkcs11_template_add_ulong(public_builder,CKA_HSS_LMOTS_TYPE,
                                    (CK_ULONG)mechanism_params->ots_type) &&
                            hhsm_pkcs11_template_add_ulong(builder,CKA_HSS_LMOTS_TYPE,
                                    (CK_ULONG)mechanism_params->ots_type);
                    }
                }
                else if(algorithm==HHSM_MECH_XMSS)
                {
                    CK_ULONG oid=(mechanism_params!=NULL)?(CK_ULONG)mechanism_params->variant:0U;
                    if(oid!=0U)
                    {
                        attributes_ok=attributes_ok &&
                            hhsm_pkcs11_template_add_ulong(public_builder,CKA_PARAMETER_SET,oid) &&
                            hhsm_pkcs11_template_add_ulong(builder,CKA_PARAMETER_SET,oid);
                    }
                }
                else if(algorithm==HHSM_MECH_LMS)
                {
                    if((mechanism_params!=NULL)&&(mechanism_params->lms_type!=0U))
                    {
                        attributes_ok=attributes_ok &&
                            hhsm_pkcs11_template_add_ulong(public_builder,CKA_HSS_LMS_TYPE,
                                    (CK_ULONG)mechanism_params->lms_type) &&
                            hhsm_pkcs11_template_add_ulong(builder,CKA_HSS_LMS_TYPE,
                                    (CK_ULONG)mechanism_params->lms_type);
                    }
                    if((mechanism_params!=NULL)&&(mechanism_params->ots_type!=0U))
                    {
                        attributes_ok=attributes_ok &&
                            hhsm_pkcs11_template_add_ulong(public_builder,CKA_HSS_LMOTS_TYPE,
                                    (CK_ULONG)mechanism_params->ots_type) &&
                            hhsm_pkcs11_template_add_ulong(builder,CKA_HSS_LMOTS_TYPE,
                                    (CK_ULONG)mechanism_params->ots_type);
                    }
                }
            }
            if(!attributes_ok)
            {
                state->services.free(public_builder,state->services.mem_usr);
                state->services.free(builder,state->services.mem_usr);
                return HHSM_ERR_INVALID_ARGUMENT;
            }
            mechanism.mechanism=binding.keygen_mechanism;
            meta.material_length=0U;
        }
        else
        {
            state->services.free(public_builder,state->services.mem_usr);
            state->services.free(builder,state->services.mem_usr);
            return HHSM_ERR_NOT_SUPPORTED;
        }
        rv=state->fn->C_GenerateKeyPair!=NULL?
           state->fn->C_GenerateKeyPair(ck_session,&mechanism,public_builder->attrs,(CK_ULONG)public_builder->count,
                   builder->attrs,(CK_ULONG)builder->count,&pub_handle,&priv_handle):
           CKR_FUNCTION_NOT_SUPPORTED;
        if(rv==CKR_OK)
        {
            *out_ck_handle=priv_handle;
            *out_ck_public_handle=pub_handle;
        }
        state->services.free(public_builder,state->services.mem_usr);
    }
    else
    {
        state->services.free(builder,state->services.mem_usr);
        return HHSM_ERR_NOT_SUPPORTED;
    }
    (void)param_storage;
    state->services.free(builder,state->services.mem_usr);
    if(rv!=CKR_OK)
    {
        return hhsm_pkcs11_map_rv(rv);
    }
    if(*out_ck_handle==CK_INVALID_HANDLE)
    {
        return HHSM_ERR_PROVIDER_FAILURE;
    }
    meta.token_object=true;
    meta.ck_handle=*out_ck_handle;
    meta.generation=1U;
    (void)session_usr;
    (void)session_id;
    *object_out=meta;
    return HHSM_OK;
}

static hhsm_error_t hhsm_pkcs11_object_create_common(void *usr,void *session_usr,hhsm_session_id_t session_id,
        const hhsm_object_template_t *params,uint64_t *out_handle,hhsm_object_attributes_t *out_attributes,
        bool generate_mode)
{
    if((usr==NULL) || (params==NULL) || (out_handle==NULL) || (out_attributes==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_pkcs11_state_t *state=(hhsm_pkcs11_state_t *)usr;
    if(!hhsm_pkcs11_state_valid(state))
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    *out_handle=0U;
    memset(out_attributes,0,sizeof(*out_attributes));
    uint64_t now=hhsm_pkcs11_now(state);
    hhsm_pkcs11_session_t session;
    hhsm_error_t err=hhsm_pkcs11_require_session(state,session_usr,session_id,now,true,true,&session);
    if(err!=HHSM_OK)
    {
        return err;
    }
    hhsm_object_template_t local;
    memset(&local,0,sizeof(local));
    size_t copy_size=sizeof(local);
    if(params->struct_size!=0U && (size_t)params->struct_size<copy_size)
    {
        copy_size=params->struct_size;
    }
    memcpy(&local,params,copy_size);
    local.struct_size=(uint32_t)sizeof(local);
    hhsm_pkcs11_template_t *builder=(hhsm_pkcs11_template_t *)state->services.alloc(
            sizeof(hhsm_pkcs11_template_t),state->services.mem_usr);
    if(builder==NULL)
    {
        return HHSM_ERR_NO_MEMORY;
    }
    hhsm_pkcs11_template_init(builder);
    hhsm_pkcs11_object_t object;
    memset(&object,0,sizeof(object));
    CK_OBJECT_HANDLE ck_handle=CK_INVALID_HANDLE;
    CK_OBJECT_HANDLE ck_public_handle=CK_INVALID_HANDLE;
    if(generate_mode)
    {
        err=hhsm_pkcs11_generate_object(state,session_usr,session_id,&local,session.ck_session,&object,
                &ck_handle,&ck_public_handle);
    }
    else
    {
        err=hhsm_pkcs11_import_object(state,session_usr,session_id,&local,builder,&object);
    }
    if(err==HHSM_OK)
    {
        if(!generate_mode)
        {
            CK_RV rv=state->fn->C_CreateObject!=NULL?
               state->fn->C_CreateObject(session.ck_session,builder->attrs,(CK_ULONG)builder->count,&ck_handle):
               CKR_FUNCTION_NOT_SUPPORTED;
            if((rv!=CKR_OK) &&
                    (object.object_class==HHSM_OBJECT_CLASS_PRIVATE_KEY) &&
                    ((object.algorithm==HHSM_MECH_ECDSA) || (object.algorithm==HHSM_MECH_ECDH)) &&
                    (object.cached_public_point_length>0U) &&
                    hhsm_pkcs11_template_remove(builder,CKA_EC_POINT))
            {
                /* 严格模块不允许私钥模板携带CKA_EC_POINT，移除后重试，公钥导出使用缓存点。 */
                rv=state->fn->C_CreateObject!=NULL?
                   state->fn->C_CreateObject(session.ck_session,builder->attrs,(CK_ULONG)builder->count,&ck_handle):
                   CKR_FUNCTION_NOT_SUPPORTED;
            }
            if(rv!=CKR_OK)
            {
                err=hhsm_pkcs11_map_rv(rv);
            }
            else if(ck_handle==CK_INVALID_HANDLE)
            {
                err=HHSM_ERR_PROVIDER_FAILURE;
            }
            else
            {
                object.token_object=true;
                object.ck_handle=ck_handle;
                object.generation=1U;
            }
        }
    }
    state->services.free(builder,state->services.mem_usr);
    if(err==HHSM_OK)
    {
        object.created_ms=now;
        object.modified_ms=now;
        object.ck_handle=ck_handle;
        object.ck_public_handle=ck_public_handle;
        uint64_t handle=0U;
        err=hhsm_pkcs11_object_alloc_handle(state,session.slot_id,&object,&handle);
        if(err==HHSM_OK)
        {
            err=hhsm_pkcs11_object_bind_session(state,handle,session_usr,session_id,ck_handle,ck_public_handle);
        }
        if(err==HHSM_OK)
        {
            hhsm_pkcs11_object_t stored;
            if(hhsm_pkcs11_object_get_session(state,session_usr,session_id,session.ck_session,session.slot_id,handle,&stored)==HHSM_OK)
            {
                *out_handle=handle;
                object.object_id=stored.object_id;
                hhsm_pkcs11_object_attributes(&stored,out_attributes);
            }
            else
            {
                err=HHSM_ERR_INVALID_HANDLE;
            }
        }
        else if(ck_handle!=CK_INVALID_HANDLE && state->fn->C_DestroyObject!=NULL)
        {
            (void)state->fn->C_DestroyObject(session.ck_session,ck_handle);
            if(ck_public_handle!=CK_INVALID_HANDLE)
            {
                (void)state->fn->C_DestroyObject(session.ck_session,ck_public_handle);
            }
        }
    }
    uint32_t audit_event=generate_mode?HHSM_AUDIT_EVENT_OBJECT_CREATE:
                          ((local.create_flags&HHSM_OBJECT_CREATE_FLAG_IMPORT)!=0U?
                           HHSM_AUDIT_EVENT_OBJECT_IMPORT:HHSM_AUDIT_EVENT_OBJECT_CREATE);
    hhsm_pkcs11_audit(state,audit_event,err,session.role,session.slot_id,session.token_id,
            session_id,(*out_handle!=0U)?object.object_id:0U,now);
    return err;
}

/* ------------------------------------------------------------------------- */
/* Provider回调：信息/槽位/会话/令牌/对象生命周期                             */
/* ------------------------------------------------------------------------- */

static void hhsm_pkcs11_ck_string_copy(char *dst,size_t dst_capacity,const CK_UTF8CHAR *src,size_t src_length,const char *fallback);

static hhsm_error_t hhsm_pkcs11_get_info(void *usr,hhsm_provider_info_t *info)
{
    if((usr==NULL) || (info==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_pkcs11_state_t *state=(hhsm_pkcs11_state_t *)usr;
    if(!hhsm_pkcs11_state_valid(state))
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    memset(info,0,sizeof(*info));
    info->struct_size=(uint32_t)sizeof(*info);
    info->abi_version=HHSM_ABI_VERSION;
    info->capabilities=HHSM_CAP_SESSION_RO|HHSM_CAP_SESSION_RW|
                       HHSM_CAP_OBJECT_STORE|HHSM_CAP_AUDIT;
    /* 算法能力位按模块实际声明且可执行的机制计算，避免过度声明。 */
    size_t mechanism_count=hhsm_mech_known_count();
    for(size_t i=0;i<mechanism_count;i++)
    {
        hhsm_mechanism_t mechanism=HHSM_MECH_NONE;
        if(!hhsm_mech_known_at(i,&mechanism))
        {
            continue;
        }
        if(!hhsm_pkcs11_supports_mechanism(state,mechanism))
        {
            continue;
        }
        hhsm_mechanism_info_t mechanism_info;
        memset(&mechanism_info,0,sizeof(mechanism_info));
        if(!hhsm_mech_lookup_info(mechanism,&mechanism_info))
        {
            continue;
        }
        uint32_t flags=mechanism_info.flags;
        if((flags&HHSM_MECH_FLAG_ASYMMETRIC)!=0U)
        {
            info->capabilities|=HHSM_CAP_ASYMMETRIC;
        }
        else if((flags&(HHSM_MECH_FLAG_CIPHER|HHSM_MECH_FLAG_MAC))!=0U)
        {
            info->capabilities|=HHSM_CAP_SYMMETRIC;
        }
        if((flags&HHSM_MECH_FLAG_AGREEMENT)!=0U)
        {
            info->capabilities|=HHSM_CAP_KEY_AGREEMENT;
        }
        if((flags&HHSM_MECH_FLAG_KEM)!=0U)
        {
            info->capabilities|=HHSM_CAP_KEM;
        }
        if((flags&HHSM_MECH_FLAG_HPKE)!=0U)
        {
            info->capabilities|=HHSM_CAP_HPKE;
        }
        if((flags&HHSM_MECH_FLAG_POST_QUANTUM)!=0U)
        {
            info->capabilities|=HHSM_CAP_POST_QUANTUM;
        }
        if((flags&HHSM_MECH_FLAG_STATEFUL)!=0U)
        {
            info->capabilities|=HHSM_CAP_STATEFUL_SIGNATURE;
        }
        if((flags&HHSM_MECH_FLAG_RANDOM)!=0U)
        {
            info->capabilities|=HHSM_CAP_RANDOM;
        }
    }
    if(state->fn->C_SetPIN!=NULL)
    {
        info->capabilities|=HHSM_CAP_SO_PIN;
    }
    if((state->fn->C_SetPIN!=NULL)&&(state->fn->C_InitPIN!=NULL))
    {
        info->capabilities|=HHSM_CAP_USER_PIN;
    }
    if(state->fn->C_InitToken!=NULL)
    {
        info->capabilities|=HHSM_CAP_TOKEN_INIT;
    }
    if(hhsm_pkcs11_ext_has_token_uninit(state))
    {
        info->capabilities|=HHSM_CAP_TOKEN_UNINIT;
    }
    if(hhsm_pkcs11_ext_has_factory_reset(state))
    {
        info->capabilities|=HHSM_CAP_FACTORY_RESET;
    }
    if(hhsm_pkcs11_ext_has_user_pin_unblock(state))
    {
        info->capabilities|=HHSM_CAP_USER_PIN_UNBLOCK;
    }
    if(hhsm_pkcs11_ext_has_backup(state))
    {
        info->capabilities|=HHSM_CAP_BACKUP;
    }
    if(hhsm_pkcs11_ext_has_async(state))
    {
        info->capabilities|=HHSM_CAP_ASYNC;
    }
    hhsm_pkcs11_lock(state);
    info->slot_count=state->slot_count;
    CK_INFO ck_info=state->ck_info;
    hhsm_pkcs11_unlock(state);
    hhsm_pkcs11_ck_string_copy(info->name,sizeof(info->name),
            ck_info.libraryDescription,sizeof(ck_info.libraryDescription),"pkcs11");
    hhsm_pkcs11_ck_string_copy(info->manufacturer,sizeof(info->manufacturer),
            ck_info.manufacturerID,sizeof(ck_info.manufacturerID),"");
    hhsm_copy_string(info->model,sizeof(info->model),"PKCS#11");
    char version[16];
    snprintf(version,sizeof(version),"%u.%u",(unsigned)ck_info.cryptokiVersion.major,
             (unsigned)ck_info.cryptokiVersion.minor);
    hhsm_copy_string(info->version,sizeof(info->version),version);
    return HHSM_OK;
}

static void hhsm_pkcs11_ck_string_copy(char *dst,size_t dst_capacity,const CK_UTF8CHAR *src,size_t src_length,
        const char *fallback);

static void hhsm_pkcs11_ck_string_copy(char *dst,size_t dst_capacity,const CK_UTF8CHAR *src,size_t src_length,
        const char *fallback)
{
    if((dst==NULL) || (dst_capacity==0U))
    {
        return;
    }
    memset(dst,0,dst_capacity);
    size_t length=0U;
    if(src!=NULL)
    {
        while((length<src_length) && (src[length]!='\0'))
        {
            length++;
        }
        while((length>0U) && (src[length-1U]==' '))
        {
            length--;
        }
    }
    if(length==0U)
    {
        if(fallback!=NULL)
        {
            hhsm_copy_string(dst,dst_capacity,fallback);
        }
        return;
    }
    if(length>=dst_capacity) length=dst_capacity-1U;
    memcpy(dst,src,length);
    dst[length]='\0';
}

static hhsm_error_t hhsm_pkcs11_refresh_slots(hhsm_pkcs11_state_t *state)
{
    if(!hhsm_pkcs11_state_valid(state))
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    if(state->fn->C_GetSlotList==NULL)
    {
        return HHSM_ERR_NOT_SUPPORTED;
    }
    CK_ULONG count=0U;
    CK_RV rv=state->fn->C_GetSlotList(CK_FALSE,NULL,&count);
    if(rv!=CKR_OK) return hhsm_pkcs11_map_rv(rv);
    if(count>HHSM_PKCS11_MAX_SLOTS)
    {
        return HHSM_ERR_NOT_SUPPORTED;
    }
    CK_SLOT_ID slots[HHSM_PKCS11_MAX_SLOTS];
    memset(slots,0,sizeof(slots));
    if(count>0U)
    {
        CK_ULONG actual=count;
        rv=state->fn->C_GetSlotList(CK_FALSE,slots,&actual);
        if(rv!=CKR_OK) return hhsm_pkcs11_map_rv(rv);
        if(actual>HHSM_PKCS11_MAX_SLOTS) return HHSM_ERR_PROVIDER_FAILURE;
        count=actual;
    }
    hhsm_pkcs11_lock(state);
    state->slot_count=(uint32_t)count;
    memcpy(state->slots,slots,sizeof(state->slots));
    hhsm_pkcs11_unlock(state);
    return HHSM_OK;
}

static hhsm_error_t hhsm_pkcs11_translate_slot(hhsm_pkcs11_state_t *state,hhsm_slot_id_t slot_id,
        CK_SLOT_ID *out_ck_slot)
{
    if((state==NULL) || (out_ck_slot==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if(slot_id>=HHSM_PKCS11_MAX_SLOTS)
    {
        return HHSM_ERR_SLOT_NOT_FOUND;
    }
    hhsm_pkcs11_lock(state);
    if(slot_id>=state->slot_count)
    {
        hhsm_pkcs11_unlock(state);
        return HHSM_ERR_SLOT_NOT_FOUND;
    }
    *out_ck_slot=state->slots[slot_id];
    hhsm_pkcs11_unlock(state);
    return HHSM_OK;
}

static hhsm_error_t hhsm_pkcs11_get_slot_list(void *usr,hhsm_slot_id_t *slots,size_t *count)
{
    if((usr==NULL) || (count==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_pkcs11_state_t *state=(hhsm_pkcs11_state_t *)usr;
    if(!hhsm_pkcs11_state_valid(state))
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    hhsm_error_t err=hhsm_pkcs11_refresh_slots(state);
    if(err!=HHSM_OK)
    {
        return err;
    }
    size_t total=0U;
    hhsm_pkcs11_lock(state);
    total=state->slot_count;
    hhsm_pkcs11_unlock(state);
    if(slots==NULL)
    {
        *count=total;
        return HHSM_OK;
    }
    if(*count<total)
    {
        *count=total;
        return HHSM_ERR_BUFFER_TOO_SMALL;
    }
    for(size_t i=0;i<total;i++)
    {
        slots[i]=(hhsm_slot_id_t)i;
    }
    *count=total;
    return HHSM_OK;
}

static hhsm_error_t hhsm_pkcs11_get_slot_info(void *usr,hhsm_slot_id_t slot_id,hhsm_slot_info_t *info)
{
    if((usr==NULL) || (info==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_pkcs11_state_t *state=(hhsm_pkcs11_state_t *)usr;
    if(!hhsm_pkcs11_state_valid(state))
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    CK_SLOT_ID ck_slot=0U;
    hhsm_error_t err=hhsm_pkcs11_translate_slot(state,slot_id,&ck_slot);
    if(err!=HHSM_OK) return err;
    CK_SLOT_INFO ck_info;
    memset(&ck_info,0,sizeof(ck_info));
    CK_RV rv=state->fn->C_GetSlotInfo(ck_slot,&ck_info);
    if(rv!=CKR_OK) return hhsm_pkcs11_map_rv(rv);
    memset(info,0,sizeof(*info));
    info->struct_size=(uint32_t)sizeof(*info);
    info->slot_id=slot_id;
    info->flags=((ck_info.flags&CKF_TOKEN_PRESENT)!=0U)?HHSM_SLOT_FLAG_TOKEN_PRESENT:0U;
    hhsm_pkcs11_ck_string_copy(info->description,sizeof(info->description),
            ck_info.slotDescription,sizeof(ck_info.slotDescription),"PKCS#11 slot");
    hhsm_pkcs11_ck_string_copy(info->manufacturer,sizeof(info->manufacturer),
            ck_info.manufacturerID,sizeof(ck_info.manufacturerID),"");
    return HHSM_OK;
}

static hhsm_error_t hhsm_pkcs11_get_token_info(void *usr,hhsm_slot_id_t slot_id,hhsm_token_info_t *info)
{
    if((usr==NULL) || (info==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_pkcs11_state_t *state=(hhsm_pkcs11_state_t *)usr;
    if(!hhsm_pkcs11_state_valid(state))
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    CK_SLOT_ID ck_slot=0U;
    hhsm_error_t err=hhsm_pkcs11_translate_slot(state,slot_id,&ck_slot);
    if(err!=HHSM_OK) return err;
    CK_TOKEN_INFO ck_info;
    memset(&ck_info,0,sizeof(ck_info));
    CK_RV rv=state->fn->C_GetTokenInfo(ck_slot,&ck_info);
    if(rv!=CKR_OK) return hhsm_pkcs11_map_rv(rv);
    memset(info,0,sizeof(*info));
    info->struct_size=(uint32_t)sizeof(*info);
    info->slot_id=slot_id;
    info->token_id=slot_id+1U;
    info->flags=0U;
    if((ck_info.flags&CKF_TOKEN_INITIALIZED)!=0U) info->flags|=HHSM_TOKEN_FLAG_INITIALIZED;
    if((ck_info.flags&CKF_USER_PIN_INITIALIZED)!=0U) info->flags|=HHSM_TOKEN_FLAG_USER_PIN_INITIALIZED;
    if((ck_info.flags&CKF_USER_PIN_LOCKED)!=0U) info->flags|=HHSM_TOKEN_FLAG_USER_PIN_LOCKED;
    if((ck_info.flags&CKF_SO_PIN_LOCKED)!=0U) info->flags|=HHSM_TOKEN_FLAG_SO_PIN_LOCKED;
    if((ck_info.flags&CKF_LOGIN_REQUIRED)!=0U) info->flags|=HHSM_TOKEN_FLAG_LOGIN_REQUIRED;
    info->capabilities=0U;
    hhsm_provider_info_t provider_info;
    if(hhsm_pkcs11_get_info(usr,&provider_info)==HHSM_OK)
    {
        info->capabilities=provider_info.capabilities;
    }
    info->min_pin_length=(ck_info.ulMinPinLen<=0xFFFFFFFFUL)?(uint32_t)ck_info.ulMinPinLen:0U;
    info->max_pin_length=(ck_info.ulMaxPinLen<=0xFFFFFFFFUL)?(uint32_t)ck_info.ulMaxPinLen:0U;
    info->pin_max_tries=3U;
    if((ck_info.flags&CKF_USER_PIN_LOCKED)!=0U) info->user_pin_retries_left=0U;
    else if((ck_info.flags&CKF_USER_PIN_FINAL_TRY)!=0U) info->user_pin_retries_left=1U;
    else if((ck_info.flags&CKF_USER_PIN_COUNT_LOW)!=0U) info->user_pin_retries_left=2U;
    else info->user_pin_retries_left=3U;
    if((ck_info.flags&CKF_SO_PIN_LOCKED)!=0U) info->so_pin_retries_left=0U;
    else if((ck_info.flags&CKF_SO_PIN_FINAL_TRY)!=0U) info->so_pin_retries_left=1U;
    else if((ck_info.flags&CKF_SO_PIN_COUNT_LOW)!=0U) info->so_pin_retries_left=2U;
    else info->so_pin_retries_left=3U;
    hhsm_pkcs11_ck_string_copy(info->label,sizeof(info->label),ck_info.label,sizeof(ck_info.label),"");
    hhsm_pkcs11_ck_string_copy(info->manufacturer,sizeof(info->manufacturer),
            ck_info.manufacturerID,sizeof(ck_info.manufacturerID),"");
    hhsm_pkcs11_ck_string_copy(info->model,sizeof(info->model),ck_info.model,sizeof(ck_info.model),"");
    return HHSM_OK;
}

static void hhsm_pkcs11_session_to_info(const hhsm_pkcs11_session_t *session,hhsm_session_info_t *info)
{
    memset(info,0,sizeof(*info));
    info->struct_size=(uint32_t)sizeof(*info);
    info->state=session->state;
    info->role=session->role;
    info->flags=session->flags;
    info->session_id=session->session_id;
    info->slot_id=session->slot_id;
    info->token_id=session->token_id;
}

static hhsm_error_t hhsm_pkcs11_open_session(void *usr,const hhsm_session_open_params_t *params,
        void **out_session_usr,hhsm_session_info_t *info)
{
    if((usr==NULL) || (params==NULL) || (out_session_usr==NULL) || (info==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_pkcs11_state_t *state=(hhsm_pkcs11_state_t *)usr;
    if(!hhsm_pkcs11_state_valid(state))
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    *out_session_usr=NULL;
    memset(info,0,sizeof(*info));
    if((params->flags&~HHSM_SESSION_FLAG_MASK)!=0U)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    uint64_t now=hhsm_pkcs11_now(state);
    CK_SLOT_ID ck_slot=0U;
    hhsm_error_t err=hhsm_pkcs11_translate_slot(state,params->slot_id,&ck_slot);
    if(err!=HHSM_OK)
    {
        hhsm_pkcs11_audit(state,HHSM_AUDIT_EVENT_SESSION_OPEN,err,HHSM_ROLE_PUBLIC,
                params->slot_id,0U,0U,0U,now);
        return err;
    }
    CK_FLAGS ck_flags=CKF_SERIAL_SESSION;
    if((params->flags&HHSM_SESSION_FLAG_READ_WRITE)!=0U)
    {
        ck_flags|=CKF_RW_SESSION;
    }
    CK_SESSION_HANDLE ck_session=CK_INVALID_HANDLE;
    CK_RV rv=state->fn->C_OpenSession(ck_slot,ck_flags,NULL,NULL,&ck_session);
    err=hhsm_pkcs11_map_rv(rv);
    if(err==HHSM_OK && ck_session==CK_INVALID_HANDLE)
    {
        err=HHSM_ERR_PROVIDER_FAILURE;
    }
    if(err==HHSM_OK)
    {
        hhsm_pkcs11_lock(state);
        hhsm_pkcs11_session_t *slot=NULL;
        uint64_t active=0U;
        for(size_t i=0;i<HHSM_PKCS11_MAX_SESSIONS;i++)
        {
            if(state->sessions[i].in_use) active++;
            else if(slot==NULL) slot=&state->sessions[i];
        }
        if(active>=state->max_sessions)
        {
            err=HHSM_ERR_SESSION_LIMIT;
        }
        else if(slot==NULL)
        {
            err=HHSM_ERR_SESSION_LIMIT;
        }
        else
        {
            state->next_session_id++;
            if(state->next_session_id==0U) state->next_session_id=1U;
            memset(slot,0,sizeof(*slot));
            slot->in_use=true;
            slot->session_id=(hhsm_session_id_t)state->next_session_id;
            slot->ck_session=ck_session;
            slot->slot_id=params->slot_id;
            slot->token_id=params->slot_id+1U;
            slot->role=HHSM_ROLE_PUBLIC;
            slot->state=HHSM_SESSION_STATE_OPEN;
            slot->flags=params->flags;
            slot->last_activity_ms=now;
            *out_session_usr=slot;
            hhsm_pkcs11_session_to_info(slot,info);
        }
        hhsm_pkcs11_unlock(state);
        if(err!=HHSM_OK && state->fn->C_CloseSession!=NULL)
        {
            (void)state->fn->C_CloseSession(ck_session);
        }
    }
    hhsm_pkcs11_audit(state,HHSM_AUDIT_EVENT_SESSION_OPEN,err,HHSM_ROLE_PUBLIC,
            params->slot_id,params->slot_id+1U,(info->session_id),0U,now);
    return err;
}

static hhsm_error_t hhsm_pkcs11_close_session(void *usr,void *session_usr,hhsm_session_id_t session_id)
{
    if(usr==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_pkcs11_state_t *state=(hhsm_pkcs11_state_t *)usr;
    if(!hhsm_pkcs11_state_valid(state))
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    if(!hhsm_pkcs11_range_contains(state->sessions,HHSM_PKCS11_MAX_SESSIONS,
            sizeof(hhsm_pkcs11_session_t),session_usr))
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    uint64_t now=hhsm_pkcs11_now(state);
    hhsm_pkcs11_session_t session;
    memset(&session,0,sizeof(session));
    hhsm_pkcs11_lock(state);
    hhsm_pkcs11_session_t *entry=(hhsm_pkcs11_session_t *)session_usr;
    bool valid=(entry->in_use && entry->session_id==session_id);
    if(valid)
    {
        session=*entry;
    }
    hhsm_pkcs11_unlock(state);
    if(!valid)
    {
        return HHSM_OK;
    }
    hhsm_pkcs11_cleanup_session_ops(state,session_usr,session_id);
    CK_RV rv=state->fn->C_CloseSession!=NULL?
       state->fn->C_CloseSession(session.ck_session):CKR_FUNCTION_NOT_SUPPORTED;
    hhsm_error_t err=hhsm_pkcs11_map_rv(rv);
    if(err==HHSM_ERR_SESSION_CLOSED) err=HHSM_OK;
    if(err==HHSM_OK)
    {
        hhsm_pkcs11_lock(state);
        entry=(hhsm_pkcs11_session_t *)session_usr;
        if(entry->in_use && entry->session_id==session_id)
        {
            memset(entry,0,sizeof(*entry));
        }
        hhsm_pkcs11_unlock(state);
    }
    hhsm_pkcs11_audit(state,HHSM_AUDIT_EVENT_SESSION_CLOSE,err,session.role,session.slot_id,
            session.token_id,session_id,0U,now);
    return err;
}

static hhsm_error_t hhsm_pkcs11_get_session_info(void *usr,void *session_usr,hhsm_session_id_t session_id,
        hhsm_session_info_t *info)
{
    if((usr==NULL) || (info==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_pkcs11_state_t *state=(hhsm_pkcs11_state_t *)usr;
    if(!hhsm_pkcs11_state_valid(state))
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    uint64_t now=hhsm_pkcs11_now(state);
    if(!hhsm_pkcs11_range_contains(state->sessions,HHSM_PKCS11_MAX_SESSIONS,
            sizeof(hhsm_pkcs11_session_t),session_usr))
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    hhsm_pkcs11_session_t session;
    memset(&session,0,sizeof(session));
    bool expired=false;
    hhsm_pkcs11_lock(state);
    hhsm_pkcs11_session_t *entry=(hhsm_pkcs11_session_t *)session_usr;
    if((!entry->in_use) || (entry->session_id!=session_id) ||
            (entry->state==HHSM_SESSION_STATE_CLOSED))
    {
        hhsm_pkcs11_unlock(state);
        return HHSM_ERR_SESSION_CLOSED;
    }
    if((state->session_timeout_ms>0U) && (now>=entry->last_activity_ms) &&
            ((now-entry->last_activity_ms)>=state->session_timeout_ms))
    {
        entry->state=HHSM_SESSION_STATE_EXPIRED;
        entry->role=HHSM_ROLE_PUBLIC;
        expired=true;
    }
    if(!expired)
    {
        entry->last_activity_ms=now;
    }
    session=*entry;
    hhsm_pkcs11_unlock(state);
    if(expired)
    {
        hhsm_pkcs11_cleanup_session_ops(state,session_usr,session_id);
        hhsm_pkcs11_session_to_info(&session,info);
        hhsm_pkcs11_audit(state,HHSM_AUDIT_EVENT_SESSION_EXPIRED,HHSM_ERR_SESSION_EXPIRED,
                HHSM_ROLE_PUBLIC,session.slot_id,session.token_id,session_id,0U,now);
        return HHSM_OK;
    }
    CK_SESSION_INFO ck_info;
    memset(&ck_info,0,sizeof(ck_info));
    CK_RV rv=state->fn->C_GetSessionInfo!=NULL?
       state->fn->C_GetSessionInfo(session.ck_session,&ck_info):CKR_FUNCTION_NOT_SUPPORTED;
    hhsm_error_t err=hhsm_pkcs11_map_rv(rv);
    if(err!=HHSM_OK)
    {
        return err;
    }
    hhsm_pkcs11_lock(state);
    entry=(hhsm_pkcs11_session_t *)session_usr;
    if(entry->in_use && entry->session_id==session_id)
    {
        if((ck_info.state==CKS_RO_PUBLIC_SESSION) || (ck_info.state==CKS_RW_PUBLIC_SESSION))
        {
            entry->state=HHSM_SESSION_STATE_OPEN;
            entry->role=HHSM_ROLE_PUBLIC;
        }
        else if((ck_info.state==CKS_RO_USER_FUNCTIONS) || (ck_info.state==CKS_RW_USER_FUNCTIONS))
        {
            entry->state=HHSM_SESSION_STATE_LOGGED_IN;
            entry->role=HHSM_ROLE_USER;
        }
        else if(ck_info.state==CKS_RW_SO_FUNCTIONS)
        {
            entry->state=HHSM_SESSION_STATE_LOGGED_IN;
            entry->role=HHSM_ROLE_SO;
        }
        session=*entry;
    }
    hhsm_pkcs11_unlock(state);
    hhsm_pkcs11_session_to_info(&session,info);
    return HHSM_OK;
}

static hhsm_error_t hhsm_pkcs11_login(void *usr,void *session_usr,hhsm_session_id_t session_id,
        hhsm_role_t role,const uint8_t *pin,size_t pin_length)
{
    if(usr==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_pkcs11_state_t *state=(hhsm_pkcs11_state_t *)usr;
    if(!hhsm_pkcs11_state_valid(state))
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    uint64_t now=hhsm_pkcs11_now(state);
    hhsm_pkcs11_session_t session;
    hhsm_error_t err=hhsm_pkcs11_require_session(state,session_usr,session_id,now,false,false,&session);
    if(err==HHSM_OK)
    {
        if(session.state==HHSM_SESSION_STATE_LOGGED_IN)
        {
            err=HHSM_ERR_ALREADY_LOGGED_IN;
        }
        else if((role!=HHSM_ROLE_USER) && (role!=HHSM_ROLE_SO))
        {
            err=HHSM_ERR_ROLE_INVALID;
        }
        else if((pin==NULL) || (pin_length==0U) || (pin_length>1024U))
        {
            err=HHSM_ERR_PIN_INVALID;
        }
    }
    CK_RV rv=CKR_OK;
    if(err==HHSM_OK)
    {
        CK_USER_TYPE ck_user=(role==HHSM_ROLE_SO)?CKU_SO:CKU_USER;
        rv=state->fn->C_Login(session.ck_session,ck_user,(CK_UTF8CHAR_PTR)(uintptr_t)pin,(CK_ULONG)pin_length);
        if(rv==CKR_USER_ALREADY_LOGGED_IN)
        {
            CK_SESSION_INFO ck_info;
            memset(&ck_info,0,sizeof(ck_info));
            if(state->fn->C_GetSessionInfo(session.ck_session,&ck_info)==CKR_OK)
            {
                bool role_match=((role==HHSM_ROLE_SO) && (ck_info.state==CKS_RW_SO_FUNCTIONS)) ||
                                ((role==HHSM_ROLE_USER) &&
                                 ((ck_info.state==CKS_RO_USER_FUNCTIONS)||(ck_info.state==CKS_RW_USER_FUNCTIONS)));
                if(role_match)
                {
                    rv=CKR_OK;
                }
            }
        }
        err=hhsm_pkcs11_map_rv(rv);
    }
    if(err==HHSM_OK)
    {
        hhsm_pkcs11_lock(state);
        hhsm_pkcs11_session_t *entry=(hhsm_pkcs11_session_t *)session_usr;
        if(entry->in_use && entry->session_id==session_id)
        {
            entry->state=HHSM_SESSION_STATE_LOGGED_IN;
            entry->role=role;
            entry->last_activity_ms=now;
        }
        else
        {
            err=HHSM_ERR_SESSION_CLOSED;
        }
        hhsm_pkcs11_unlock(state);
    }
    hhsm_pkcs11_audit(state,(err==HHSM_OK)?HHSM_AUDIT_EVENT_SESSION_LOGIN:HHSM_AUDIT_EVENT_AUTH_FAILURE,
            err,role,session.slot_id,session.token_id,session_id,0U,now);
    return err;
}

static hhsm_error_t hhsm_pkcs11_logout(void *usr,void *session_usr,hhsm_session_id_t session_id)
{
    if(usr==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_pkcs11_state_t *state=(hhsm_pkcs11_state_t *)usr;
    if(!hhsm_pkcs11_state_valid(state))
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    uint64_t now=hhsm_pkcs11_now(state);
    hhsm_pkcs11_session_t session;
    hhsm_error_t err=hhsm_pkcs11_require_session(state,session_usr,session_id,now,false,false,&session);
    if(err!=HHSM_OK)
    {
        return err;
    }
    if(session.state!=HHSM_SESSION_STATE_LOGGED_IN)
    {
        return HHSM_ERR_NOT_LOGGED_IN;
    }
    CK_RV rv=state->fn->C_Logout(session.ck_session);
    err=hhsm_pkcs11_map_rv(rv);
    if(err==HHSM_ERR_NOT_LOGGED_IN)
    {
        err=HHSM_OK;
    }
    if(err==HHSM_OK)
    {
        hhsm_pkcs11_lock(state);
        hhsm_pkcs11_session_t *entry=(hhsm_pkcs11_session_t *)session_usr;
        if(entry->in_use && entry->session_id==session_id)
        {
            entry->state=HHSM_SESSION_STATE_OPEN;
            entry->role=HHSM_ROLE_PUBLIC;
            entry->last_activity_ms=now;
        }
        hhsm_pkcs11_unlock(state);
    }
    hhsm_pkcs11_audit(state,HHSM_AUDIT_EVENT_SESSION_LOGOUT,err,session.role,session.slot_id,
            session.token_id,session_id,0U,now);
    return err;
}

static void hhsm_pkcs11_invalidate_slot_locked(hhsm_pkcs11_state_t *state,hhsm_slot_id_t slot_id)
{
    if(state==NULL) return;
    for(size_t i=0;i<HHSM_PKCS11_MAX_SESSIONS;i++)
    {
        hhsm_pkcs11_session_t *session=&state->sessions[i];
        if(session->in_use && session->slot_id==slot_id)
        {
            session->state=HHSM_SESSION_STATE_CLOSED;
            session->role=HHSM_ROLE_PUBLIC;
        }
    }
    for(size_t i=0;i<HHSM_PKCS11_MAX_OBJECTS;i++)
    {
        hhsm_pkcs11_object_t *object=&state->objects[i];
        if(object->in_use && object->slot_id==slot_id)
        {
            hsecure_zero(object,sizeof(*object));
        }
    }
}

static hhsm_error_t hhsm_pkcs11_token_init(void *usr,hhsm_slot_id_t slot_id,
        const uint8_t *so_pin,size_t so_pin_length,const char *label)
{
    if(usr==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_pkcs11_state_t *state=(hhsm_pkcs11_state_t *)usr;
    if(!hhsm_pkcs11_state_valid(state))
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    if((so_pin==NULL) || (so_pin_length==0U) || (so_pin_length>1024U))
    {
        return HHSM_ERR_PIN_INVALID;
    }
    if(label==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    size_t label_length=hhsm_bounded_string_length(label,32U);
    if(label_length>32U)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    CK_SLOT_ID ck_slot=0U;
    hhsm_error_t err=hhsm_pkcs11_translate_slot(state,slot_id,&ck_slot);
    if(err!=HHSM_OK) return err;
    CK_UTF8CHAR ck_label[32];
    memset(ck_label,' ',sizeof(ck_label));
    memcpy(ck_label,label,label_length);
    uint64_t now=hhsm_pkcs11_now(state);
    CK_RV rv=state->fn->C_InitToken!=NULL?
       state->fn->C_InitToken(ck_slot,(CK_UTF8CHAR_PTR)(uintptr_t)so_pin,(CK_ULONG)so_pin_length,ck_label):
       CKR_FUNCTION_NOT_SUPPORTED;
    err=hhsm_pkcs11_map_rv(rv);
    if(err==HHSM_OK)
    {
        hhsm_pkcs11_lock(state);
        hhsm_pkcs11_invalidate_slot_locked(state,slot_id);
        hhsm_pkcs11_unlock(state);
    }
    hhsm_pkcs11_audit(state,HHSM_AUDIT_EVENT_TOKEN_INIT,err,HHSM_ROLE_SO,slot_id,slot_id+1U,0U,0U,now);
    return err;
}

static hhsm_error_t hhsm_pkcs11_pin_change_common(hhsm_pkcs11_state_t *state,void *session_usr,
        hhsm_session_id_t session_id,hhsm_role_t required_role,const uint8_t *old_pin,size_t old_pin_length,
        const uint8_t *new_pin,size_t new_pin_length,uint32_t audit_event)
{
    uint64_t now=hhsm_pkcs11_now(state);
    hhsm_pkcs11_session_t session;
    hhsm_error_t err=hhsm_pkcs11_require_session(state,session_usr,session_id,now,true,true,&session);
    if(err==HHSM_OK && session.role!=required_role)
    {
        err=HHSM_ERR_ACCESS_DENIED;
    }
    if(err==HHSM_OK && ((old_pin==NULL) || (old_pin_length==0U) || (new_pin==NULL) || (new_pin_length==0U) ||
            old_pin_length>1024U || new_pin_length>1024U))
    {
        err=HHSM_ERR_PIN_INVALID;
    }
    CK_RV rv=CKR_OK;
    if(err==HHSM_OK)
    {
        if(state->fn->C_SetPIN==NULL)
        {
            err=HHSM_ERR_NOT_SUPPORTED;
        }
        else
        {
            rv=state->fn->C_SetPIN(session.ck_session,(CK_UTF8CHAR_PTR)(uintptr_t)old_pin,(CK_ULONG)old_pin_length,
                    (CK_UTF8CHAR_PTR)(uintptr_t)new_pin,(CK_ULONG)new_pin_length);
            err=hhsm_pkcs11_map_rv(rv);
        }
    }
    hhsm_pkcs11_audit(state,audit_event,err,session.role,session.slot_id,session.token_id,session_id,0U,now);
    return err;
}

static hhsm_error_t hhsm_pkcs11_so_pin_change(void *usr,void *session_usr,hhsm_session_id_t session_id,
        const uint8_t *old_pin,size_t old_pin_length,const uint8_t *new_pin,size_t new_pin_length)
{
    if(usr==NULL) return HHSM_ERR_INVALID_ARGUMENT;
    hhsm_pkcs11_state_t *state=(hhsm_pkcs11_state_t *)usr;
    if(!hhsm_pkcs11_state_valid(state)) return HHSM_ERR_INVALID_HANDLE;
    return hhsm_pkcs11_pin_change_common(state,session_usr,session_id,HHSM_ROLE_SO,old_pin,old_pin_length,
            new_pin,new_pin_length,HHSM_AUDIT_EVENT_SO_PIN_CHANGE);
}

static hhsm_error_t hhsm_pkcs11_user_pin_change(void *usr,void *session_usr,hhsm_session_id_t session_id,
        const uint8_t *old_pin,size_t old_pin_length,const uint8_t *new_pin,size_t new_pin_length)
{
    if(usr==NULL) return HHSM_ERR_INVALID_ARGUMENT;
    hhsm_pkcs11_state_t *state=(hhsm_pkcs11_state_t *)usr;
    if(!hhsm_pkcs11_state_valid(state)) return HHSM_ERR_INVALID_HANDLE;
    return hhsm_pkcs11_pin_change_common(state,session_usr,session_id,HHSM_ROLE_USER,old_pin,old_pin_length,
            new_pin,new_pin_length,HHSM_AUDIT_EVENT_USER_PIN_CHANGE);
}

static hhsm_error_t hhsm_pkcs11_user_pin_set(void *usr,void *session_usr,hhsm_session_id_t session_id,
        const uint8_t *user_pin,size_t user_pin_length)
{
    if(usr==NULL) return HHSM_ERR_INVALID_ARGUMENT;
    hhsm_pkcs11_state_t *state=(hhsm_pkcs11_state_t *)usr;
    if(!hhsm_pkcs11_state_valid(state)) return HHSM_ERR_INVALID_HANDLE;
    uint64_t now=hhsm_pkcs11_now(state);
    hhsm_pkcs11_session_t session;
    hhsm_error_t err=hhsm_pkcs11_require_session(state,session_usr,session_id,now,true,true,&session);
    if(err==HHSM_OK && session.role!=HHSM_ROLE_SO)
    {
        err=HHSM_ERR_ACCESS_DENIED;
    }
    if(err==HHSM_OK && ((user_pin==NULL) || (user_pin_length==0U) || user_pin_length>1024U))
    {
        err=HHSM_ERR_PIN_INVALID;
    }
    if(err==HHSM_OK)
    {
        CK_RV rv=state->fn->C_InitPIN!=NULL?
           state->fn->C_InitPIN(session.ck_session,(CK_UTF8CHAR_PTR)(uintptr_t)user_pin,(CK_ULONG)user_pin_length):
           CKR_FUNCTION_NOT_SUPPORTED;
        err=hhsm_pkcs11_map_rv(rv);
    }
    hhsm_pkcs11_audit(state,HHSM_AUDIT_EVENT_USER_PIN_SET,err,session.role,session.slot_id,
            session.token_id,session_id,0U,now);
    return err;
}

static hhsm_error_t hhsm_pkcs11_token_admin_extension(void *usr,void *session_usr,
        hhsm_session_id_t session_id,uint32_t action,uint32_t audit_event)
{
    if((usr==NULL) || (session_usr==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_pkcs11_state_t *state=(hhsm_pkcs11_state_t *)usr;
    if(!hhsm_pkcs11_state_valid(state)) return HHSM_ERR_INVALID_HANDLE;
    uint64_t now=hhsm_pkcs11_now(state);
    hhsm_pkcs11_session_t session;
    memset(&session,0,sizeof(session));
    hhsm_error_t err=hhsm_pkcs11_require_session(state,session_usr,session_id,now,true,true,&session);
    if((err==HHSM_OK) && (session.role!=HHSM_ROLE_SO))
    {
        err=HHSM_ERR_ACCESS_DENIED;
    }
    if(err==HHSM_OK)
    {
        bool available=false;
        if(action==0U) available=hhsm_pkcs11_ext_has_token_uninit(state);
        else if(action==1U) available=hhsm_pkcs11_ext_has_factory_reset(state);
        else if(action==2U) available=hhsm_pkcs11_ext_has_user_pin_unblock(state);
        if(!available)
        {
            err=HHSM_ERR_NOT_SUPPORTED;
        }
    }
    if(err==HHSM_OK)
    {
        if(action==0U)
        {
            err=state->extension.token_uninit(state->extension.usr,session_usr,session_id);
        }
        else if(action==1U)
        {
            err=state->extension.token_factory_reset(state->extension.usr,session_usr,session_id);
        }
        else
        {
            err=state->extension.user_pin_unblock(state->extension.usr,session_usr,session_id);
        }
    }
    if((err==HHSM_OK) && (action==0U || action==1U))
    {
        hhsm_pkcs11_lock(state);
        hhsm_pkcs11_invalidate_slot_locked(state,session.slot_id);
        hhsm_pkcs11_unlock(state);
    }
    hhsm_pkcs11_audit(state,audit_event,err,session.role,session.slot_id,session.token_id,
            session_id,0U,now);
    return err;
}

static hhsm_error_t hhsm_pkcs11_user_pin_unblock(void *usr,void *session_usr,hhsm_session_id_t session_id)
{
    return hhsm_pkcs11_token_admin_extension(usr,session_usr,session_id,2U,
            HHSM_AUDIT_EVENT_USER_PIN_UNBLOCK);
}

static hhsm_error_t hhsm_pkcs11_token_uninit(void *usr,void *session_usr,hhsm_session_id_t session_id)
{
    return hhsm_pkcs11_token_admin_extension(usr,session_usr,session_id,0U,
            HHSM_AUDIT_EVENT_TOKEN_UNINIT);
}

static hhsm_error_t hhsm_pkcs11_token_factory_reset(void *usr,void *session_usr,hhsm_session_id_t session_id)
{
    return hhsm_pkcs11_token_admin_extension(usr,session_usr,session_id,1U,
            HHSM_AUDIT_EVENT_TOKEN_FACTORY_RESET);
}

static hhsm_error_t hhsm_pkcs11_has_mechanism(void *usr,hhsm_mechanism_t mechanism,bool *supported)
{
    if((usr==NULL) || (supported==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_pkcs11_state_t *state=(hhsm_pkcs11_state_t *)usr;
    if(!hhsm_pkcs11_state_valid(state))
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    *supported=hhsm_pkcs11_supports_mechanism(state,mechanism);
    return HHSM_OK;
}

static hhsm_error_t hhsm_pkcs11_mechanism_get_info(void *usr,hhsm_mechanism_t mechanism,hhsm_mechanism_info_t *info)
{
    if((usr==NULL) || (info==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_pkcs11_state_t *state=(hhsm_pkcs11_state_t *)usr;
    if(!hhsm_pkcs11_state_valid(state))
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    if(!hhsm_pkcs11_supports_mechanism(state,mechanism))
    {
        return HHSM_ERR_NOT_SUPPORTED;
    }
    return hhsm_pkcs11_mechanism_info_from_ck(mechanism,info);
}

static hhsm_error_t hhsm_pkcs11_object_create(void *usr,void *session_usr,hhsm_session_id_t session_id,
        const hhsm_object_template_t *params,uint64_t *out_handle,hhsm_object_attributes_t *out_attributes)
{
    return hhsm_pkcs11_object_create_common(usr,session_usr,session_id,params,out_handle,out_attributes,false);
}

static hhsm_error_t hhsm_pkcs11_object_generate(void *usr,void *session_usr,hhsm_session_id_t session_id,
        const hhsm_object_template_t *params,uint64_t *out_handle,hhsm_object_attributes_t *out_attributes)
{
    return hhsm_pkcs11_object_create_common(usr,session_usr,session_id,params,out_handle,out_attributes,true);
}

static hhsm_error_t hhsm_pkcs11_object_open(void *usr,void *session_usr,hhsm_session_id_t session_id,
        hhsm_object_id_t object_id,uint64_t *out_handle,hhsm_object_attributes_t *out_attributes)
{
    if((usr==NULL) || (out_handle==NULL) || (out_attributes==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_pkcs11_state_t *state=(hhsm_pkcs11_state_t *)usr;
    if(!hhsm_pkcs11_state_valid(state))
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    *out_handle=0U;
    memset(out_attributes,0,sizeof(*out_attributes));
    uint64_t now=hhsm_pkcs11_now(state);
    hhsm_pkcs11_session_t session;
    hhsm_error_t err=hhsm_pkcs11_require_session(state,session_usr,session_id,now,true,false,&session);
    if(err!=HHSM_OK) return err;
    if(object_id==0U) return HHSM_ERR_INVALID_ARGUMENT;
    hhsm_pkcs11_lock(state);
    hhsm_pkcs11_object_t *found=NULL;
    for(size_t i=0;i<HHSM_PKCS11_MAX_OBJECTS;i++)
    {
        hhsm_pkcs11_object_t *object=&state->objects[i];
        if(object->in_use && object->slot_id==session.slot_id && object->object_id==object_id)
        {
            object->handle_refs++;
            found=object;
            break;
        }
    }
    if(found!=NULL)
    {
        *out_handle=found->handle;
        hhsm_pkcs11_object_attributes(found,out_attributes);
    }
    else
    {
        err=HHSM_ERR_NOT_FOUND;
    }
    hhsm_pkcs11_unlock(state);
    return err;
}

static hhsm_error_t hhsm_pkcs11_object_get_attributes(void *usr,void *session_usr,hhsm_session_id_t session_id,
        uint64_t handle,hhsm_object_attributes_t *out_attributes)
{
    if((usr==NULL) || (out_attributes==NULL)) return HHSM_ERR_INVALID_ARGUMENT;
    hhsm_pkcs11_state_t *state=(hhsm_pkcs11_state_t *)usr;
    if(!hhsm_pkcs11_state_valid(state)) return HHSM_ERR_INVALID_HANDLE;
    memset(out_attributes,0,sizeof(*out_attributes));
    uint64_t now=hhsm_pkcs11_now(state);
    hhsm_pkcs11_session_t session;
    hhsm_error_t err=hhsm_pkcs11_require_login(state,session_usr,session_id,now,&session);
    if(err!=HHSM_OK) return err;
    hhsm_pkcs11_object_t object;
    err=hhsm_pkcs11_object_get_session(state,session_usr,session_id,session.ck_session,session.slot_id,handle,&object);
    if(err!=HHSM_OK) return err;
    hhsm_pkcs11_object_attributes(&object,out_attributes);
    return HHSM_OK;
}

static bool hhsm_pkcs11_normalize_label(const char *label,char *output,size_t capacity)
{
    if((label==NULL) || (output==NULL) || (capacity==0U)) return false;
    size_t length=hhsm_bounded_string_length(label,capacity);
    if((length==0U) || (length>=capacity)) return false;
    memset(output,0,capacity);
    memcpy(output,label,length);
    return true;
}

static hhsm_error_t hhsm_pkcs11_object_update_attributes(void *usr,void *session_usr,hhsm_session_id_t session_id,
        uint64_t handle,const hhsm_object_update_params_t *params,hhsm_object_attributes_t *out_attributes)
{
    if((usr==NULL) || (params==NULL) || (out_attributes==NULL)) return HHSM_ERR_INVALID_ARGUMENT;
    hhsm_pkcs11_state_t *state=(hhsm_pkcs11_state_t *)usr;
    if(!hhsm_pkcs11_state_valid(state)) return HHSM_ERR_INVALID_HANDLE;
    if(!hhsm_struct_size_ok(params->struct_size,sizeof(hhsm_object_update_params_t))) return HHSM_ERR_INVALID_ARGUMENT;
    if((params->update_mask&~HHSM_OBJECT_UPDATE_MASK)!=0U) return HHSM_ERR_INVALID_ARGUMENT;
    memset(out_attributes,0,sizeof(*out_attributes));
    uint64_t now=hhsm_pkcs11_now(state);
    hhsm_pkcs11_session_t session;
    hhsm_error_t err=hhsm_pkcs11_require_session(state,session_usr,session_id,now,true,true,&session);
    if(err!=HHSM_OK) return err;
    hhsm_pkcs11_object_t object;
    err=hhsm_pkcs11_object_get_session(state,session_usr,session_id,session.ck_session,session.slot_id,handle,&object);
    if(err!=HHSM_OK) return err;
    if((object.flags&HHSM_OBJECT_FLAG_MODIFIABLE)==0U) return HHSM_ERR_POLICY;
    hhsm_pkcs11_object_t updated=object;
    if(params->update_mask&HHSM_OBJECT_UPDATE_LABEL)
    {
        char label[HHSM_OBJECT_LABEL_MAX];
        if(!hhsm_pkcs11_normalize_label(params->label,label,sizeof(label))) return HHSM_ERR_INVALID_ARGUMENT;
        hhsm_copy_string(updated.label,sizeof(updated.label),label);
    }
    if(params->update_mask&HHSM_OBJECT_UPDATE_ID)
    {
        if(params->id_length>HHSM_OBJECT_ID_MAX) return HHSM_ERR_INVALID_ARGUMENT;
        memset(updated.id,0,sizeof(updated.id));
        if(params->id_length>0U) memcpy(updated.id,params->id,params->id_length);
        updated.id_length=params->id_length;
    }
    if(params->update_mask&HHSM_OBJECT_UPDATE_USAGE)
    {
        if(!hhsm_pkcs11_class_usage_allowed(updated.object_class,params->usage)) return HHSM_ERR_INVALID_ARGUMENT;
        updated.usage=params->usage;
    }
    if(params->update_mask&HHSM_OBJECT_UPDATE_MECHANISMS)
    {
        if(params->allowed_mechanism_count>HHSM_OBJECT_MAX_MECHANISMS) return HHSM_ERR_INVALID_ARGUMENT;
        hhsm_mechanism_t normalized[HHSM_OBJECT_MAX_MECHANISMS];
        memset(normalized,0,sizeof(normalized));
        uint32_t count=0U;
        for(uint32_t i=0;i<params->allowed_mechanism_count;i++)
        {
            hhsm_mechanism_t mechanism=params->allowed_mechanisms[i];
            if((!hhsm_mechanism_is_valid(mechanism)) || (mechanism==HHSM_MECH_NONE)) return HHSM_ERR_INVALID_ARGUMENT;
            bool duplicate=false;
            for(uint32_t j=0;j<count;j++)
            {
                if(normalized[j]==mechanism) { duplicate=true; break; }
            }
            if(duplicate) continue;
            uint32_t pos=count;
            while((pos>0U)&&(normalized[pos-1U]>mechanism))
            {
                normalized[pos]=normalized[pos-1U];
                pos--;
            }
            normalized[pos]=mechanism;
            count++;
        }
        memset(updated.allowed_mechanisms,0,sizeof(updated.allowed_mechanisms));
        memcpy(updated.allowed_mechanisms,normalized,sizeof(normalized));
        updated.allowed_mechanism_count=count;
    }
    if(params->update_mask&HHSM_OBJECT_UPDATE_FLAGS)
    {
        uint32_t new_flags=params->flags;
        if((new_flags&~HHSM_OBJECT_FLAG_MASK)!=0U) return HHSM_ERR_INVALID_ARGUMENT;
        if(((object.flags&HHSM_OBJECT_FLAG_SENSITIVE)!=0U) && ((new_flags&HHSM_OBJECT_FLAG_SENSITIVE)==0U)) return HHSM_ERR_POLICY;
        if(((object.flags&HHSM_OBJECT_FLAG_NEVER_EXTRACTABLE)!=0U) && ((new_flags&HHSM_OBJECT_FLAG_NEVER_EXTRACTABLE)==0U)) return HHSM_ERR_POLICY;
        if(((new_flags&HHSM_OBJECT_FLAG_EXTRACTABLE)!=0U) && ((new_flags&HHSM_OBJECT_FLAG_NEVER_EXTRACTABLE)!=0U)) return HHSM_ERR_POLICY;
        if((new_flags&HHSM_OBJECT_FLAG_NEVER_EXTRACTABLE)!=0U)
        {
            new_flags&=(uint32_t)~HHSM_OBJECT_FLAG_EXTRACTABLE;
        }
        if((updated.object_class==HHSM_OBJECT_CLASS_PRIVATE_KEY) ||
                (updated.object_class==HHSM_OBJECT_CLASS_SECRET_KEY))
        {
            new_flags|=HHSM_OBJECT_FLAG_SENSITIVE;
        }
        updated.flags=new_flags;
    }
    hhsm_pkcs11_template_t *builder=(hhsm_pkcs11_template_t *)state->services.alloc(sizeof(*builder),state->services.mem_usr);
    if(builder==NULL) return HHSM_ERR_NO_MEMORY;
    hhsm_pkcs11_template_init(builder);
    bool build_ok=true;
    if((params->update_mask&HHSM_OBJECT_UPDATE_LABEL)!=0U)
    {
        build_ok=build_ok && hhsm_pkcs11_template_add_bytes(builder,CKA_LABEL,updated.label,
                hhsm_bounded_string_length(updated.label,HHSM_OBJECT_LABEL_MAX));
    }
    if((params->update_mask&HHSM_OBJECT_UPDATE_ID)!=0U)
    {
        CK_ATTRIBUTE_TYPE id_attr=hhsm_pkcs11_object_id_attr(updated.object_class);
        build_ok=build_ok && hhsm_pkcs11_template_add_bytes(builder,id_attr,updated.id,updated.id_length);
    }
    if((params->update_mask&HHSM_OBJECT_UPDATE_USAGE)!=0U)
    {
        build_ok=build_ok &&
            hhsm_pkcs11_template_add_bool(builder,CKA_SIGN,(updated.usage&HHSM_OBJECT_USAGE_SIGN)!=0U) &&
            hhsm_pkcs11_template_add_bool(builder,CKA_VERIFY,(updated.usage&HHSM_OBJECT_USAGE_VERIFY)!=0U) &&
            hhsm_pkcs11_template_add_bool(builder,CKA_ENCRYPT,(updated.usage&HHSM_OBJECT_USAGE_ENCRYPT)!=0U) &&
            hhsm_pkcs11_template_add_bool(builder,CKA_DECRYPT,(updated.usage&HHSM_OBJECT_USAGE_DECRYPT)!=0U) &&
            hhsm_pkcs11_template_add_bool(builder,CKA_WRAP,(updated.usage&HHSM_OBJECT_USAGE_WRAP)!=0U) &&
            hhsm_pkcs11_template_add_bool(builder,CKA_UNWRAP,(updated.usage&HHSM_OBJECT_USAGE_UNWRAP)!=0U) &&
            hhsm_pkcs11_template_add_bool(builder,CKA_DERIVE,(updated.usage&HHSM_OBJECT_USAGE_DERIVE)!=0U);
    }
    if((params->update_mask&HHSM_OBJECT_UPDATE_FLAGS)!=0U)
    {
        build_ok=build_ok &&
            hhsm_pkcs11_template_add_bool(builder,CKA_MODIFIABLE,(updated.flags&HHSM_OBJECT_FLAG_MODIFIABLE)!=0U) &&
            hhsm_pkcs11_template_add_bool(builder,CKA_COPYABLE,(updated.flags&HHSM_OBJECT_FLAG_COPYABLE)!=0U) &&
            hhsm_pkcs11_template_add_bool(builder,CKA_DESTROYABLE,(updated.flags&HHSM_OBJECT_FLAG_DESTROYABLE)!=0U);
        if((updated.flags&HHSM_OBJECT_FLAG_SENSITIVE)!=(object.flags&HHSM_OBJECT_FLAG_SENSITIVE))
        {
            build_ok=build_ok && hhsm_pkcs11_template_add_bool(builder,CKA_SENSITIVE,
                    (updated.flags&HHSM_OBJECT_FLAG_SENSITIVE)!=0U);
        }
        if((updated.flags&HHSM_OBJECT_FLAG_EXTRACTABLE)!=(object.flags&HHSM_OBJECT_FLAG_EXTRACTABLE))
        {
            build_ok=build_ok && hhsm_pkcs11_template_add_bool(builder,CKA_EXTRACTABLE,
                    (updated.flags&HHSM_OBJECT_FLAG_EXTRACTABLE)!=0U);
        }
        if((updated.flags&HHSM_OBJECT_FLAG_TRUSTED)!=(object.flags&HHSM_OBJECT_FLAG_TRUSTED))
        {
            build_ok=build_ok && hhsm_pkcs11_template_add_bool(builder,CKA_TRUSTED,
                    (updated.flags&HHSM_OBJECT_FLAG_TRUSTED)!=0U);
        }
    }
    if(!build_ok)
    {
        state->services.free(builder,state->services.mem_usr);
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    CK_RV rv=state->fn->C_SetAttributeValue!=NULL?
       state->fn->C_SetAttributeValue(session.ck_session,object.ck_handle,builder->attrs,(CK_ULONG)builder->count):
       CKR_FUNCTION_NOT_SUPPORTED;
    err=hhsm_pkcs11_map_rv(rv);
    state->services.free(builder,state->services.mem_usr);
    if(err!=HHSM_OK)
    {
        hhsm_pkcs11_audit(state,HHSM_AUDIT_EVENT_OBJECT_UPDATE,err,session.role,session.slot_id,
                session.token_id,session_id,object.object_id,now);
        return err;
    }
    err=hhsm_pkcs11_object_get_session(state,session_usr,session_id,session.ck_session,session.slot_id,handle,&object);
    if(err==HHSM_OK)
    {
        updated.generation=object.generation+1U;
        if(updated.generation==0U) updated.generation=1U;
        updated.modified_ms=now;
        hhsm_pkcs11_lock(state);
        hhsm_pkcs11_object_t *entry=NULL;
        hhsm_object_id_t found_id=0U;
        for(size_t i=0;i<HHSM_PKCS11_MAX_OBJECTS;i++)
        {
            if(state->objects[i].in_use && state->objects[i].handle==handle)
            {
                entry=&state->objects[i];
                found_id=entry->object_id;
                break;
            }
        }
        if(entry!=NULL)
        {
            /* 保留新锁定的句柄/ID/引用计数，只更新可变元数据。 */
            entry->flags=updated.flags;
            entry->usage=updated.usage;
            entry->allowed_mechanism_count=updated.allowed_mechanism_count;
            memcpy(entry->allowed_mechanisms,updated.allowed_mechanisms,sizeof(entry->allowed_mechanisms));
            entry->id_length=updated.id_length;
            memcpy(entry->id,updated.id,sizeof(entry->id));
            hhsm_copy_string(entry->label,sizeof(entry->label),updated.label);
            entry->generation=updated.generation;
            entry->modified_ms=updated.modified_ms;
            hhsm_pkcs11_object_attributes(entry,out_attributes);
        }
        hhsm_pkcs11_unlock(state);
        err=(entry!=NULL)?HHSM_OK:HHSM_ERR_INVALID_HANDLE;
        hhsm_pkcs11_audit(state,HHSM_AUDIT_EVENT_OBJECT_UPDATE,err,session.role,session.slot_id,
                session.token_id,session_id,found_id,now);
    }
    return err;
}

/* 查询令牌对象的属性并同步到provider对象表。 */
static CK_RV hhsm_pkcs11_get_attr(hhsm_pkcs11_state_t *state,CK_SESSION_HANDLE ck_session,
        CK_OBJECT_HANDLE ck_object,CK_ATTRIBUTE_TYPE type,void *value,size_t capacity,size_t *length)
{
    if((state==NULL) || (length==NULL))
    {
        return CKR_ARGUMENTS_BAD;
    }
    CK_ATTRIBUTE attr;
    memset(&attr,0,sizeof(attr));
    attr.type=type;
    attr.pValue=value;
    attr.ulValueLen=(CK_ULONG)capacity;
    CK_RV rv=state->fn->C_GetAttributeValue(ck_session,ck_object,&attr,1U);
    if((rv!=CKR_OK) && (rv!=CKR_BUFFER_TOO_SMALL))
    {
        *length=0U;
        return rv;
    }
    if(attr.ulValueLen==CK_UNAVAILABLE_INFORMATION)
    {
        *length=0U;
        return CKR_ATTRIBUTE_TYPE_INVALID;
    }
    size_t needed=(size_t)attr.ulValueLen;
    *length=needed;
    if((value!=NULL) && (capacity<needed))
    {
        return CKR_BUFFER_TOO_SMALL;
    }
    return rv;
}

static bool hhsm_pkcs11_attr_bool(CK_BBOOL value)
{
    return value!=CK_FALSE;
}

static hhsm_mechanism_t hhsm_pkcs11_algorithm_from_attrs(CK_OBJECT_CLASS ck_class,CK_KEY_TYPE key_type,
        const uint8_t *ec_params,size_t ec_params_length,bool can_sign,bool can_verify,bool can_encrypt,
        bool can_decrypt,bool can_derive)
{
    (void)ck_class;
    switch(key_type)
    {
    case CKK_RSA:
        return HHSM_MECH_RSA_PKCS1_V15;
    case CKK_EC:
    {
        if(can_derive && (!can_sign) && (!can_verify))
        {
            return HHSM_MECH_ECDH;
        }
        (void)ec_params; (void)ec_params_length;
        return HHSM_MECH_ECDSA;
    }
    case CKK_EC_EDWARDS:
        return HHSM_MECH_EDDSA;
    case CKK_EC_MONTGOMERY:
    {
        hhsm_curve_t curve=hhsm_pkcs11_oid_to_curve(ec_params,ec_params_length);
        return (curve==HHSM_CURVE_X448)?HHSM_MECH_X448:HHSM_MECH_X25519;
    }
    case CKK_ML_DSA:
        return HHSM_MECH_ML_DSA;
    case CKK_ML_KEM:
        return HHSM_MECH_ML_KEM;
    case CKK_SLH_DSA:
        return HHSM_MECH_SLH_DSA;
    case CKK_FALCON:
        return HHSM_MECH_FALCON;
    case CKK_LMS:
        return HHSM_MECH_LMS;
    case CKK_HSS:
        return HHSM_MECH_HSS;
    case CKK_XMSS:
        return HHSM_MECH_XMSS;
    case CKK_DES:
        return HHSM_MECH_DES_ECB;
    case CKK_DES3:
        return HHSM_MECH_DES3_ECB;
    case CKK_ARIA:
        return HHSM_MECH_ARIA_GCM;
    case CKK_CAMELLIA:
        return HHSM_MECH_CAMELLIA_GCM;
    case CKK_CHACHA20:
        return HHSM_MECH_CHACHA20_POLY1305;
    case CKK_AES:
        if(can_sign && !can_encrypt && !can_decrypt) return HHSM_MECH_CMAC_AES;
        if(can_encrypt || can_decrypt) return HHSM_MECH_AES_GCM;
        if(can_verify && !can_sign) return HHSM_MECH_CMAC_AES;
        return HHSM_MECH_AES_GCM;
    case CKK_GENERIC_SECRET:
        if(can_derive && !can_sign && !can_verify && !can_encrypt && !can_decrypt) return HHSM_MECH_HKDF;
        if(can_sign || can_verify) return HHSM_MECH_HMAC_SHA256;
        return HHSM_MECH_HKDF;
    default:
        return HHSM_MECH_NONE;
    }
}

static hhsm_error_t hhsm_pkcs11_sync_object(hhsm_pkcs11_state_t *state,hhsm_slot_id_t slot_id,
        int session_index,CK_SESSION_HANDLE ck_session,CK_OBJECT_HANDLE ck_handle,uint64_t now,
        hhsm_pkcs11_object_t *out_object)
{
    if((state==NULL) || (out_object==NULL) || (session_index<0) ||
            (session_index>=(int)HHSM_PKCS11_MAX_SESSIONS))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_pkcs11_lock(state);
    for(size_t i=0;i<HHSM_PKCS11_MAX_OBJECTS;i++)
    {
        hhsm_pkcs11_object_t *object=&state->objects[i];
        if(object->in_use && object->slot_id==slot_id &&
                object->ck_handles[session_index]==ck_handle)
        {
            hhsm_pkcs11_object_t snapshot=*object;
            snapshot.ck_handle=ck_handle;
            snapshot.ck_public_handle=object->ck_public_handles[session_index];
            hhsm_pkcs11_unlock(state);
            if(out_object!=NULL) *out_object=snapshot;
            return HHSM_OK;
        }
    }
    hhsm_pkcs11_unlock(state);
    CK_OBJECT_CLASS ck_class=CKO_DATA;
    CK_KEY_TYPE key_type=CKK_GENERIC_SECRET;
    uint8_t label[HHSM_OBJECT_LABEL_MAX];
    uint8_t id[HHSM_OBJECT_ID_MAX];
    uint8_t ec_params[64];
    memset(label,0,sizeof(label));
    memset(id,0,sizeof(id));
    memset(ec_params,0,sizeof(ec_params));
    size_t label_length=0U,id_length=0U,ec_params_length=0U;
    CK_RV rv=hhsm_pkcs11_get_attr(state,ck_session,ck_handle,CKA_CLASS,&ck_class,sizeof(ck_class),&label_length);
    if(rv!=CKR_OK) return hhsm_pkcs11_map_rv(rv);
    if((ck_class==CKO_PUBLIC_KEY)||(ck_class==CKO_PRIVATE_KEY)||(ck_class==CKO_SECRET_KEY))
    {
        rv=hhsm_pkcs11_get_attr(state,ck_session,ck_handle,CKA_KEY_TYPE,&key_type,sizeof(key_type),&label_length);
        if(rv!=CKR_OK) return hhsm_pkcs11_map_rv(rv);
    }
    rv=hhsm_pkcs11_get_attr(state,ck_session,ck_handle,CKA_LABEL,label,sizeof(label)-1U,&label_length);
    if(rv!=CKR_OK) { label_length=0U; }
    if(label_length>=HHSM_OBJECT_LABEL_MAX) label_length=HHSM_OBJECT_LABEL_MAX-1U;
    label[label_length]='\0';
    if(label_length==0U)
    {
        memcpy(label,"pkcs11",7U);
        label_length=6U;
    }
    if(ck_class==CKO_DATA)
    {
        rv=hhsm_pkcs11_get_attr(state,ck_session,ck_handle,CKA_OBJECT_ID,id,sizeof(id),&id_length);
        if(rv!=CKR_OK)
        {
            rv=hhsm_pkcs11_get_attr(state,ck_session,ck_handle,CKA_ID,id,sizeof(id),&id_length);
        }
    }
    else
    {
        rv=hhsm_pkcs11_get_attr(state,ck_session,ck_handle,CKA_ID,id,sizeof(id),&id_length);
        if(rv!=CKR_OK)
        {
            rv=hhsm_pkcs11_get_attr(state,ck_session,ck_handle,CKA_OBJECT_ID,id,sizeof(id),&id_length);
        }
    }
    if(rv!=CKR_OK) { id_length=0U; }
    if(id_length>HHSM_OBJECT_ID_MAX) id_length=HHSM_OBJECT_ID_MAX;
    rv=hhsm_pkcs11_get_attr(state,ck_session,ck_handle,CKA_EC_PARAMS,ec_params,sizeof(ec_params),&ec_params_length);
    if(rv!=CKR_OK) { ec_params_length=0U; }
    CK_BBOOL ck_sensitive=CK_FALSE,ck_extractable=CK_FALSE,ck_never=CK_FALSE;
    CK_BBOOL ck_modifiable=CK_FALSE,ck_copyable=CK_FALSE,ck_destroyable=CK_FALSE,ck_trusted=CK_FALSE;
    CK_BBOOL ck_sign=CK_FALSE,ck_verify=CK_FALSE,ck_encrypt=CK_FALSE,ck_decrypt=CK_FALSE;
    CK_BBOOL ck_wrap=CK_FALSE,ck_unwrap=CK_FALSE,ck_derive=CK_FALSE;
    CK_ULONG value_len=0U;
    size_t tmp_length=0U;
    rv=hhsm_pkcs11_get_attr(state,ck_session,ck_handle,CKA_SENSITIVE,&ck_sensitive,sizeof(ck_sensitive),&tmp_length); (void)rv;
    rv=hhsm_pkcs11_get_attr(state,ck_session,ck_handle,CKA_EXTRACTABLE,&ck_extractable,sizeof(ck_extractable),&tmp_length); (void)rv;
    rv=hhsm_pkcs11_get_attr(state,ck_session,ck_handle,CKA_NEVER_EXTRACTABLE,&ck_never,sizeof(ck_never),&tmp_length); (void)rv;
    rv=hhsm_pkcs11_get_attr(state,ck_session,ck_handle,CKA_MODIFIABLE,&ck_modifiable,sizeof(ck_modifiable),&tmp_length); (void)rv;
    rv=hhsm_pkcs11_get_attr(state,ck_session,ck_handle,CKA_COPYABLE,&ck_copyable,sizeof(ck_copyable),&tmp_length); (void)rv;
    rv=hhsm_pkcs11_get_attr(state,ck_session,ck_handle,CKA_DESTROYABLE,&ck_destroyable,sizeof(ck_destroyable),&tmp_length); (void)rv;
    rv=hhsm_pkcs11_get_attr(state,ck_session,ck_handle,CKA_TRUSTED,&ck_trusted,sizeof(ck_trusted),&tmp_length); (void)rv;
    rv=hhsm_pkcs11_get_attr(state,ck_session,ck_handle,CKA_SIGN,&ck_sign,sizeof(ck_sign),&tmp_length); (void)rv;
    rv=hhsm_pkcs11_get_attr(state,ck_session,ck_handle,CKA_VERIFY,&ck_verify,sizeof(ck_verify),&tmp_length); (void)rv;
    rv=hhsm_pkcs11_get_attr(state,ck_session,ck_handle,CKA_ENCRYPT,&ck_encrypt,sizeof(ck_encrypt),&tmp_length); (void)rv;
    rv=hhsm_pkcs11_get_attr(state,ck_session,ck_handle,CKA_DECRYPT,&ck_decrypt,sizeof(ck_decrypt),&tmp_length); (void)rv;
    rv=hhsm_pkcs11_get_attr(state,ck_session,ck_handle,CKA_WRAP,&ck_wrap,sizeof(ck_wrap),&tmp_length); (void)rv;
    rv=hhsm_pkcs11_get_attr(state,ck_session,ck_handle,CKA_UNWRAP,&ck_unwrap,sizeof(ck_unwrap),&tmp_length); (void)rv;
    rv=hhsm_pkcs11_get_attr(state,ck_session,ck_handle,CKA_DERIVE,&ck_derive,sizeof(ck_derive),&tmp_length); (void)rv;
    rv=hhsm_pkcs11_get_attr(state,ck_session,ck_handle,CKA_VALUE_LEN,&value_len,sizeof(value_len),&tmp_length);
    if(rv!=CKR_OK) value_len=0U;
    hhsm_pkcs11_object_t object;
    memset(&object,0,sizeof(object));
    switch(ck_class)
    {
    case CKO_DATA: object.object_class=HHSM_OBJECT_CLASS_DATA; break;
    case CKO_CERTIFICATE: object.object_class=HHSM_OBJECT_CLASS_CERTIFICATE; break;
    case CKO_PUBLIC_KEY: object.object_class=HHSM_OBJECT_CLASS_PUBLIC_KEY; break;
    case CKO_PRIVATE_KEY: object.object_class=HHSM_OBJECT_CLASS_PRIVATE_KEY; break;
    case CKO_SECRET_KEY: object.object_class=HHSM_OBJECT_CLASS_SECRET_KEY; break;
    case CKO_DOMAIN_PARAMETERS: object.object_class=HHSM_OBJECT_CLASS_DOMAIN_PARAMETERS; break;
    default: return HHSM_ERR_NOT_SUPPORTED;
    }
    bool is_key=hhsm_pkcs11_class_is_key(object.object_class);
    if(is_key)
    {
        object.algorithm=hhsm_pkcs11_algorithm_from_attrs(ck_class,key_type,ec_params,ec_params_length,
                hhsm_pkcs11_attr_bool(ck_sign),hhsm_pkcs11_attr_bool(ck_verify),
                hhsm_pkcs11_attr_bool(ck_encrypt),hhsm_pkcs11_attr_bool(ck_decrypt),
                hhsm_pkcs11_attr_bool(ck_derive));
        if(object.algorithm==HHSM_MECH_NONE) return HHSM_ERR_NOT_SUPPORTED;
    }
    else
    {
        object.algorithm=HHSM_MECH_NONE;
    }
    object.flags=0U;
    if(hhsm_pkcs11_attr_bool(ck_sensitive)) object.flags|=HHSM_OBJECT_FLAG_SENSITIVE;
    if(hhsm_pkcs11_attr_bool(ck_extractable)) object.flags|=HHSM_OBJECT_FLAG_EXTRACTABLE;
    if(hhsm_pkcs11_attr_bool(ck_never)) object.flags|=HHSM_OBJECT_FLAG_NEVER_EXTRACTABLE;
    if(hhsm_pkcs11_attr_bool(ck_trusted)) object.flags|=HHSM_OBJECT_FLAG_TRUSTED;
    if(hhsm_pkcs11_attr_bool(ck_modifiable)) object.flags|=HHSM_OBJECT_FLAG_MODIFIABLE;
    if(hhsm_pkcs11_attr_bool(ck_copyable)) object.flags|=HHSM_OBJECT_FLAG_COPYABLE;
    if(hhsm_pkcs11_attr_bool(ck_destroyable)) object.flags|=HHSM_OBJECT_FLAG_DESTROYABLE;
    if(!is_key)
    {
        object.flags|=HHSM_OBJECT_FLAG_EXTRACTABLE|HHSM_OBJECT_FLAG_MODIFIABLE|
                      HHSM_OBJECT_FLAG_COPYABLE|HHSM_OBJECT_FLAG_DESTROYABLE;
    }
    if(is_key)
    {
        if(hhsm_pkcs11_attr_bool(ck_sign)) object.usage|=HHSM_OBJECT_USAGE_SIGN;
        if(hhsm_pkcs11_attr_bool(ck_verify)) object.usage|=HHSM_OBJECT_USAGE_VERIFY;
        if(hhsm_pkcs11_attr_bool(ck_encrypt)) object.usage|=HHSM_OBJECT_USAGE_ENCRYPT;
        if(hhsm_pkcs11_attr_bool(ck_decrypt)) object.usage|=HHSM_OBJECT_USAGE_DECRYPT;
        if(hhsm_pkcs11_attr_bool(ck_wrap)) object.usage|=HHSM_OBJECT_USAGE_WRAP;
        if(hhsm_pkcs11_attr_bool(ck_unwrap)) object.usage|=HHSM_OBJECT_USAGE_UNWRAP;
        if(hhsm_pkcs11_attr_bool(ck_derive)) object.usage|=HHSM_OBJECT_USAGE_DERIVE;
    }
    object.id_length=(uint32_t)id_length;
    memcpy(object.id,id,id_length);
    memset(object.label,0,sizeof(object.label));
    memcpy(object.label,label,label_length);
    object.ck_handle=ck_handle;
    object.token_object=true;
    object.material_length=(value_len<=0xFFFFFFFFUL)?(uint32_t)value_len:0U;
    object.created_ms=now;
    object.modified_ms=now;
    object.generation=1U;
    /* 填充允许机制列表：按使用位与实际算法补齐常见映射，模块仍执行真实策略。 */
    hhsm_mechanism_t mechanisms[HHSM_OBJECT_MAX_MECHANISMS];
    memset(mechanisms,0,sizeof(mechanisms));
    uint32_t mechanism_count=0U;
    if(is_key)
    {
        if(object.algorithm!=HHSM_MECH_NONE)
        {
            mechanisms[mechanism_count++]=object.algorithm;
        }
        if(object.object_class==HHSM_OBJECT_CLASS_SECRET_KEY)
        {
            if((object.usage&(HHSM_OBJECT_USAGE_ENCRYPT|HHSM_OBJECT_USAGE_DECRYPT))!=0U)
            {
                hhsm_mechanism_t add[]={HHSM_MECH_AES_ECB,HHSM_MECH_AES_CBC,HHSM_MECH_AES_CTR,HHSM_MECH_AES_GCM,
                    HHSM_MECH_AES_CCM,HHSM_MECH_AES_CTS,HHSM_MECH_ARIA_ECB,HHSM_MECH_ARIA_CBC,HHSM_MECH_ARIA_GCM,
                    HHSM_MECH_CAMELLIA_ECB,HHSM_MECH_CAMELLIA_CBC,HHSM_MECH_CAMELLIA_GCM,
                    HHSM_MECH_DES_ECB,HHSM_MECH_DES_CBC,HHSM_MECH_DES3_ECB,HHSM_MECH_DES3_CBC,
                    HHSM_MECH_SM4_ECB,HHSM_MECH_SM4_CBC,HHSM_MECH_SM4_GCM,
                    HHSM_MECH_AES_KEY_WRAP,HHSM_MECH_AES_KEY_WRAP_PAD};
                for(size_t i=0;i<sizeof(add)/sizeof(add[0]) && mechanism_count<HHSM_OBJECT_MAX_MECHANISMS;i++)
                {
                    bool exists=false;
                    for(uint32_t j=0;j<mechanism_count;j++) if(mechanisms[j]==add[i]) { exists=true; break; }
                    if(!exists) mechanisms[mechanism_count++]=add[i];
                }
            }
            if((object.usage&(HHSM_OBJECT_USAGE_SIGN|HHSM_OBJECT_USAGE_VERIFY))!=0U)
            {
                hhsm_mechanism_t add[]={HHSM_MECH_HMAC_SHA256,HHSM_MECH_HMAC_SHA384,HHSM_MECH_HMAC_SHA512,
                    HHSM_MECH_HMAC_SHA1,HHSM_MECH_CMAC_AES};
                for(size_t i=0;i<sizeof(add)/sizeof(add[0]) && mechanism_count<HHSM_OBJECT_MAX_MECHANISMS;i++)
                {
                    bool exists=false;
                    for(uint32_t j=0;j<mechanism_count;j++) if(mechanisms[j]==add[i]) { exists=true; break; }
                    if(!exists) mechanisms[mechanism_count++]=add[i];
                }
            }
            if((object.usage&HHSM_OBJECT_USAGE_DERIVE)!=0U && mechanism_count<HHSM_OBJECT_MAX_MECHANISMS)
            {
                mechanisms[mechanism_count++]=HHSM_MECH_HKDF;
            }
        }
        else if(object.object_class==HHSM_OBJECT_CLASS_PRIVATE_KEY || object.object_class==HHSM_OBJECT_CLASS_PUBLIC_KEY)
        {
            if(object.algorithm==HHSM_MECH_ECDSA || object.algorithm==HHSM_MECH_ECDH)
            {
                hhsm_mechanism_t add[]={HHSM_MECH_ECDSA,HHSM_MECH_ECDH,HHSM_MECH_EDDSA,HHSM_MECH_X25519,HHSM_MECH_X448};
                for(size_t i=0;i<sizeof(add)/sizeof(add[0]) && mechanism_count<HHSM_OBJECT_MAX_MECHANISMS;i++)
                {
                    bool exists=false;
                    for(uint32_t j=0;j<mechanism_count;j++) if(mechanisms[j]==add[i]) { exists=true; break; }
                    if(!exists) mechanisms[mechanism_count++]=add[i];
                }
            }
            else if(object.algorithm==HHSM_MECH_EDDSA)
            {
                if(mechanism_count<HHSM_OBJECT_MAX_MECHANISMS) mechanisms[mechanism_count++]=HHSM_MECH_ECDSA;
            }
            else if((object.algorithm==HHSM_MECH_RSA_PKCS1_V15)||(object.algorithm==HHSM_MECH_RSA_PSS)||
                    (object.algorithm==HHSM_MECH_RSA_OAEP))
            {
                hhsm_mechanism_t add[]={HHSM_MECH_RSA_PKCS1_V15,HHSM_MECH_RSA_PSS,HHSM_MECH_RSA_OAEP};
                for(size_t i=0;i<sizeof(add)/sizeof(add[0]) && mechanism_count<HHSM_OBJECT_MAX_MECHANISMS;i++)
                {
                    bool exists=false;
                    for(uint32_t j=0;j<mechanism_count;j++) if(mechanisms[j]==add[i]) { exists=true; break; }
                    if(!exists) mechanisms[mechanism_count++]=add[i];
                }
            }
        }
    }
    object.allowed_mechanism_count=mechanism_count;
    memcpy(object.allowed_mechanisms,mechanisms,sizeof(mechanisms));
    hhsm_pkcs11_lock(state);
    for(size_t i=0;i<HHSM_PKCS11_MAX_OBJECTS;i++)
    {
        hhsm_pkcs11_object_t *entry=&state->objects[i];
        if(entry->in_use && entry->slot_id==slot_id &&
                entry->object_class==object.object_class &&
                entry->algorithm==object.algorithm &&
                entry->id_length==object.id_length &&
                ((object.id_length==0U)||(memcmp(entry->id,object.id,object.id_length)==0)) &&
                (strcmp(entry->label,object.label)==0))
        {
            entry->ck_handles[session_index]=ck_handle;
            if(entry->ck_public_handles[session_index]==CK_INVALID_HANDLE)
            {
                entry->ck_public_handles[session_index]=CK_INVALID_HANDLE;
            }
            hhsm_pkcs11_object_t snapshot=*entry;
            snapshot.ck_handle=ck_handle;
            snapshot.ck_public_handle=entry->ck_public_handles[session_index];
            hhsm_pkcs11_unlock(state);
            if(out_object!=NULL) *out_object=snapshot;
            return HHSM_OK;
        }
    }
    hhsm_pkcs11_unlock(state);
    uint64_t handle=0U;
    hhsm_error_t err=hhsm_pkcs11_object_alloc_handle(state,slot_id,&object,&handle);
    if(err!=HHSM_OK) return err;
    /* 重新读取以确保返回带object_id的元数据。 */
    hhsm_pkcs11_lock(state);
    for(size_t i=0;i<HHSM_PKCS11_MAX_OBJECTS;i++)
    {
        hhsm_pkcs11_object_t *entry=&state->objects[i];
        if(entry->in_use && entry->handle==handle)
        {
            /* 查找同步的对象尚无调用方包装引用，仅在显式打开时计数。 */
            entry->handle_refs=0U;
            entry->ck_handles[session_index]=ck_handle;
            hhsm_pkcs11_object_t snapshot=*entry;
            snapshot.ck_handle=ck_handle;
            snapshot.ck_public_handle=entry->ck_public_handles[session_index];
            if(out_object!=NULL) *out_object=snapshot;
            break;
        }
    }
    hhsm_pkcs11_unlock(state);
    return HHSM_OK;
}

static hhsm_error_t hhsm_pkcs11_object_find(void *usr,void *session_usr,hhsm_session_id_t session_id,
        const hhsm_object_find_params_t *filter,hhsm_object_id_t *object_ids,size_t *count)
{
    if((usr==NULL) || (filter==NULL) || (count==NULL)) return HHSM_ERR_INVALID_ARGUMENT;
    hhsm_pkcs11_state_t *state=(hhsm_pkcs11_state_t *)usr;
    if(!hhsm_pkcs11_state_valid(state)) return HHSM_ERR_INVALID_HANDLE;
    if(!hhsm_struct_size_ok(filter->struct_size,sizeof(hhsm_object_find_params_t)) ||
            ((filter->match_flags&~HHSM_OBJECT_FIND_MATCH_MASK)!=0U))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    uint64_t now=hhsm_pkcs11_now(state);
    hhsm_pkcs11_session_t session;
    hhsm_error_t err=hhsm_pkcs11_require_login(state,session_usr,session_id,now,&session);
    if(err!=HHSM_OK) return err;
    hhsm_pkcs11_template_t *builder=(hhsm_pkcs11_template_t *)state->services.alloc(sizeof(*builder),state->services.mem_usr);
    if(builder==NULL) return HHSM_ERR_NO_MEMORY;
    hhsm_pkcs11_template_init(builder);
    bool build_ok=true;
    if(filter->match_flags&HHSM_OBJECT_FIND_MATCH_CLASS)
    {
        CK_OBJECT_CLASS ck_class=CKO_DATA;
        switch(filter->object_class)
        {
        case HHSM_OBJECT_CLASS_DATA: ck_class=CKO_DATA; break;
        case HHSM_OBJECT_CLASS_CERTIFICATE: ck_class=CKO_CERTIFICATE; break;
        case HHSM_OBJECT_CLASS_PUBLIC_KEY: ck_class=CKO_PUBLIC_KEY; break;
        case HHSM_OBJECT_CLASS_PRIVATE_KEY: ck_class=CKO_PRIVATE_KEY; break;
        case HHSM_OBJECT_CLASS_SECRET_KEY: ck_class=CKO_SECRET_KEY; break;
        case HHSM_OBJECT_CLASS_DOMAIN_PARAMETERS: ck_class=CKO_DOMAIN_PARAMETERS; break;
        default: build_ok=false; break;
        }
        if(build_ok) build_ok=hhsm_pkcs11_template_add_ulong(builder,CKA_CLASS,(CK_ULONG)ck_class);
    }
    if((build_ok) && (filter->match_flags&HHSM_OBJECT_FIND_MATCH_LABEL))
    {
        size_t label_length=hhsm_bounded_string_length(filter->label,HHSM_OBJECT_LABEL_MAX);
        if((label_length==0U) || (label_length>=HHSM_OBJECT_LABEL_MAX)) build_ok=false;
        else build_ok=hhsm_pkcs11_template_add_bytes(builder,CKA_LABEL,filter->label,label_length);
    }
    if((build_ok) && (filter->match_flags&HHSM_OBJECT_FIND_MATCH_ID))
    {
        if(filter->id_length>HHSM_OBJECT_ID_MAX) build_ok=false;
        else if((filter->match_flags&HHSM_OBJECT_FIND_MATCH_CLASS)!=0U)
        {
            CK_ATTRIBUTE_TYPE id_attr=hhsm_pkcs11_object_id_attr(filter->object_class);
            build_ok=hhsm_pkcs11_template_add_bytes(builder,id_attr,filter->id,filter->id_length);
        }
        /* 未指定对象类时仅依赖本地元数据过滤，避免CKO_DATA与其他对象类标识属性不同。 */
    }
    if(!build_ok)
    {
        state->services.free(builder,state->services.mem_usr);
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    CK_RV rv=state->fn->C_FindObjectsInit!=NULL?
       state->fn->C_FindObjectsInit(session.ck_session,builder->attrs,(CK_ULONG)builder->count):
       CKR_FUNCTION_NOT_SUPPORTED;
    state->services.free(builder,state->services.mem_usr);
    err=hhsm_pkcs11_map_rv(rv);
    if(err!=HHSM_OK) return err;
    CK_OBJECT_HANDLE found[HHSM_PKCS11_MAX_OBJECTS];
    size_t found_count=0U;
    bool more=true;
    while(more && found_count<HHSM_PKCS11_MAX_OBJECTS)
    {
        CK_ULONG got=0U;
        rv=state->fn->C_FindObjects(session.ck_session,&found[found_count],1U,&got);
        if(rv!=CKR_OK)
        {
            err=hhsm_pkcs11_map_rv(rv);
            break;
        }
        if(got==0U)
        {
            more=false;
        }
        else
        {
            found_count++;
        }
    }
    if(state->fn->C_FindObjectsFinal!=NULL)
    {
        (void)state->fn->C_FindObjectsFinal(session.ck_session);
    }
    if(err!=HHSM_OK) return err;
    hhsm_object_id_t ids[HHSM_PKCS11_MAX_OBJECTS];
    memset(ids,0,sizeof(ids));
    size_t total=0U;
    int session_index=-1;
    hhsm_pkcs11_lock(state);
    session_index=hhsm_pkcs11_session_index_locked(state,session_usr,session_id);
    hhsm_pkcs11_unlock(state);
    if(session_index<0) return HHSM_ERR_INVALID_HANDLE;
    for(size_t i=0;i<found_count;i++)
    {
        hhsm_pkcs11_object_t object;
        memset(&object,0,sizeof(object));
        err=hhsm_pkcs11_sync_object(state,session.slot_id,session_index,session.ck_session,found[i],now,&object);
        if(err!=HHSM_OK) continue;
        hhsm_pkcs11_object_t filtered=object;
        /* 与filter的本地元数据再做一次匹配（防止令牌忽略某些过滤属性）。 */
        bool match=true;
        if(filter->match_flags&HHSM_OBJECT_FIND_MATCH_CLASS)
        {
            match=match && (object.object_class==filter->object_class);
        }
        if(filter->match_flags&HHSM_OBJECT_FIND_MATCH_LABEL)
        {
            size_t record_length=hhsm_bounded_string_length(object.label,HHSM_OBJECT_LABEL_MAX);
            size_t filter_length=hhsm_bounded_string_length(filter->label,HHSM_OBJECT_LABEL_MAX);
            match=match && (record_length==filter_length) &&
                  ((record_length==0U)||(memcmp(object.label,filter->label,record_length)==0));
        }
        if(filter->match_flags&HHSM_OBJECT_FIND_MATCH_ID)
        {
            match=match && (object.id_length==filter->id_length) &&
                  ((object.id_length==0U)||(memcmp(object.id,filter->id,object.id_length)==0));
        }
        (void)filtered;
        if(!match) continue;
        if(total<HHSM_PKCS11_MAX_OBJECTS)
        {
            ids[total]=object.object_id;
        }
        total++;
    }
    if(object_ids==NULL)
    {
        *count=total;
        return HHSM_OK;
    }
    if(*count<total)
    {
        *count=total;
        return HHSM_ERR_BUFFER_TOO_SMALL;
    }
    size_t copy_count=(total>HHSM_PKCS11_MAX_OBJECTS)?HHSM_PKCS11_MAX_OBJECTS:total;
    for(size_t i=0;i<copy_count;i++) object_ids[i]=ids[i];
    *count=total;
    return HHSM_OK;
}

static hhsm_error_t hhsm_pkcs11_object_release(void *usr,uint64_t handle)
{
    if(usr==NULL) return HHSM_ERR_INVALID_ARGUMENT;
    hhsm_pkcs11_state_t *state=(hhsm_pkcs11_state_t *)usr;
    if(!hhsm_pkcs11_state_valid(state)) return HHSM_ERR_INVALID_HANDLE;
    if(handle==0U) return HHSM_ERR_INVALID_ARGUMENT;
    hhsm_pkcs11_lock(state);
    hhsm_pkcs11_object_t *object=hhsm_pkcs11_object_in_range(state,handle);
    if((object!=NULL) && (object->handle_refs>0U))
    {
        object->handle_refs--;
    }
    hhsm_pkcs11_unlock(state);
    return HHSM_OK;
}

static hhsm_error_t hhsm_pkcs11_object_destroy(void *usr,void *session_usr,hhsm_session_id_t session_id,uint64_t handle)
{
    if(usr==NULL) return HHSM_ERR_INVALID_ARGUMENT;
    hhsm_pkcs11_state_t *state=(hhsm_pkcs11_state_t *)usr;
    if(!hhsm_pkcs11_state_valid(state)) return HHSM_ERR_INVALID_HANDLE;
    uint64_t now=hhsm_pkcs11_now(state);
    hhsm_pkcs11_session_t session;
    hhsm_error_t err=hhsm_pkcs11_require_session(state,session_usr,session_id,now,true,true,&session);
    if(err!=HHSM_OK) return err;
    hhsm_pkcs11_object_t object;
    err=hhsm_pkcs11_object_get_session(state,session_usr,session_id,session.ck_session,session.slot_id,handle,&object);
    if(err!=HHSM_OK) return err;
    if(object.handle_refs>1U) return HHSM_ERR_BUSY;
    if((object.flags&HHSM_OBJECT_FLAG_DESTROYABLE)==0U) return HHSM_ERR_POLICY;
    CK_RV rv=state->fn->C_DestroyObject!=NULL?
       state->fn->C_DestroyObject(session.ck_session,object.ck_handle):CKR_FUNCTION_NOT_SUPPORTED;
    if((rv==CKR_OK) && (object.ck_public_handle!=CK_INVALID_HANDLE) &&
            (state->fn->C_DestroyObject!=NULL))
    {
        CK_RV pub_rv=state->fn->C_DestroyObject(session.ck_session,object.ck_public_handle);
        if((pub_rv!=CKR_OK) && (pub_rv!=CKR_OBJECT_HANDLE_INVALID))
        {
            rv=pub_rv;
        }
    }
    err=hhsm_pkcs11_map_rv(rv);
    if(err==HHSM_OK)
    {
        hhsm_pkcs11_lock(state);
        hhsm_pkcs11_object_t *entry=NULL;
        for(size_t i=0;i<HHSM_PKCS11_MAX_OBJECTS;i++)
        {
            if(state->objects[i].in_use && state->objects[i].handle==handle)
            {
                entry=&state->objects[i];
                state->next_handle_generation++;
                if(state->next_handle_generation==0U) state->next_handle_generation=1U;
                hsecure_zero(entry,sizeof(*entry));
                break;
            }
        }
        hhsm_pkcs11_unlock(state);
        if(entry==NULL) err=HHSM_ERR_INVALID_HANDLE;
    }
    hhsm_pkcs11_audit(state,HHSM_AUDIT_EVENT_OBJECT_DESTROY,err,session.role,session.slot_id,
            session.token_id,session_id,object.object_id,now);
    return err;
}

static hhsm_error_t hhsm_pkcs11_object_copy(void *usr,void *session_usr,hhsm_session_id_t session_id,
        uint64_t handle,const hhsm_object_copy_params_t *params,uint64_t *out_handle,
        hhsm_object_attributes_t *out_attributes)
{
    if((usr==NULL) || (params==NULL) || (out_handle==NULL) || (out_attributes==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_pkcs11_state_t *state=(hhsm_pkcs11_state_t *)usr;
    if(!hhsm_pkcs11_state_valid(state)) return HHSM_ERR_INVALID_HANDLE;
    *out_handle=0U;
    memset(out_attributes,0,sizeof(*out_attributes));
    if(!hhsm_struct_size_ok(params->struct_size,sizeof(hhsm_object_copy_params_t)) ||
            ((params->flags&~HHSM_OBJECT_COPY_FLAG_MASK)!=0U))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    uint64_t now=hhsm_pkcs11_now(state);
    hhsm_pkcs11_session_t session;
    hhsm_error_t err=hhsm_pkcs11_require_session(state,session_usr,session_id,now,true,true,&session);
    if(err!=HHSM_OK) return err;
    hhsm_pkcs11_object_t object;
    err=hhsm_pkcs11_object_get_session(state,session_usr,session_id,session.ck_session,session.slot_id,handle,&object);
    if(err!=HHSM_OK) return err;
    if((object.flags&HHSM_OBJECT_FLAG_COPYABLE)==0U) return HHSM_ERR_POLICY;
    if((object.object_class==HHSM_OBJECT_CLASS_PRIVATE_KEY) && hhsm_mech_stateful_handles(object.algorithm))
    {
        return HHSM_ERR_POLICY;
    }
    hhsm_pkcs11_template_t *builder=(hhsm_pkcs11_template_t *)state->services.alloc(sizeof(*builder),state->services.mem_usr);
    if(builder==NULL) return HHSM_ERR_NO_MEMORY;
    hhsm_pkcs11_template_init(builder);
    bool build_ok=hhsm_pkcs11_template_add_bool(builder,CKA_TOKEN,true);
    hhsm_pkcs11_object_t copy_meta=object;
    if(params->flags&HHSM_OBJECT_COPY_FLAG_SET_LABEL)
    {
        char label[HHSM_OBJECT_LABEL_MAX];
        if(!hhsm_pkcs11_normalize_label(params->label,label,sizeof(label)))
        {
            state->services.free(builder,state->services.mem_usr);
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        hhsm_copy_string(copy_meta.label,sizeof(copy_meta.label),label);
        build_ok=build_ok && hhsm_pkcs11_template_add_bytes(builder,CKA_LABEL,copy_meta.label,
                hhsm_bounded_string_length(copy_meta.label,HHSM_OBJECT_LABEL_MAX));
    }
    if(params->flags&HHSM_OBJECT_COPY_FLAG_SET_ID)
    {
        if(params->id_length>HHSM_OBJECT_ID_MAX)
        {
            state->services.free(builder,state->services.mem_usr);
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        memset(copy_meta.id,0,sizeof(copy_meta.id));
        if(params->id_length>0U) memcpy(copy_meta.id,params->id,params->id_length);
        copy_meta.id_length=params->id_length;
        CK_ATTRIBUTE_TYPE id_attr=hhsm_pkcs11_object_id_attr(copy_meta.object_class);
        build_ok=build_ok && hhsm_pkcs11_template_add_bytes(builder,id_attr,copy_meta.id,copy_meta.id_length);
    }
    if(!build_ok)
    {
        state->services.free(builder,state->services.mem_usr);
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    CK_OBJECT_HANDLE new_handle=CK_INVALID_HANDLE;
    CK_RV rv=state->fn->C_CopyObject!=NULL?
       state->fn->C_CopyObject(session.ck_session,object.ck_handle,builder->attrs,(CK_ULONG)builder->count,&new_handle):
       CKR_FUNCTION_NOT_SUPPORTED;
    state->services.free(builder,state->services.mem_usr);
    err=hhsm_pkcs11_map_rv(rv);
    if(err!=HHSM_OK) return err;
    copy_meta.ck_handle=new_handle;
    copy_meta.ck_public_handle=CK_INVALID_HANDLE;
    copy_meta.token_object=true;
    copy_meta.created_ms=now;
    copy_meta.modified_ms=now;
    copy_meta.generation=1U;
    uint64_t allocated=0U;
    err=hhsm_pkcs11_object_alloc_handle(state,session.slot_id,&copy_meta,&allocated);
    if(err==HHSM_OK)
    {
        err=hhsm_pkcs11_object_bind_session(state,allocated,session_usr,session_id,new_handle,CK_INVALID_HANDLE);
    }
    if(err!=HHSM_OK)
    {
        if(state->fn->C_DestroyObject!=NULL) (void)state->fn->C_DestroyObject(session.ck_session,new_handle);
        return err;
    }
    hhsm_pkcs11_object_t stored;
    if(hhsm_pkcs11_object_get_session(state,session_usr,session_id,session.ck_session,session.slot_id,allocated,&stored)==HHSM_OK)
    {
        *out_handle=allocated;
        hhsm_pkcs11_object_attributes(&stored,out_attributes);
        hhsm_pkcs11_audit(state,HHSM_AUDIT_EVENT_OBJECT_COPY,HHSM_OK,session.role,session.slot_id,
                session.token_id,session_id,stored.object_id,now);
    }
    else
    {
        err=HHSM_ERR_INVALID_HANDLE;
    }
    return err;
}

static hhsm_error_t hhsm_pkcs11_object_rotate(void *usr,void *session_usr,hhsm_session_id_t session_id,
        uint64_t handle,const hhsm_object_rotate_params_t *params,hhsm_object_attributes_t *attributes)
{
    if((usr==NULL) || (params==NULL) || (attributes==NULL)) return HHSM_ERR_INVALID_ARGUMENT;
    hhsm_pkcs11_state_t *state=(hhsm_pkcs11_state_t *)usr;
    if(!hhsm_pkcs11_state_valid(state)) return HHSM_ERR_INVALID_HANDLE;
    if(!hhsm_struct_size_ok(params->struct_size,sizeof(hhsm_object_rotate_params_t))) return HHSM_ERR_INVALID_ARGUMENT;
    if((params->new_material==NULL) || (params->new_material_length==0U)) return HHSM_ERR_INVALID_ARGUMENT;
    memset(attributes,0,sizeof(*attributes));
    uint64_t now=hhsm_pkcs11_now(state);
    hhsm_pkcs11_session_t session;
    hhsm_error_t err=hhsm_pkcs11_require_session(state,session_usr,session_id,now,true,true,&session);
    if(err!=HHSM_OK) return err;
    hhsm_pkcs11_object_t object;
    err=hhsm_pkcs11_object_get_session(state,session_usr,session_id,session.ck_session,session.slot_id,handle,&object);
    if(err!=HHSM_OK) return err;
    if((params->expected_generation!=0U) && (params->expected_generation!=object.generation))
    {
        return HHSM_ERR_CONFLICT;
    }
    if((object.flags&HHSM_OBJECT_FLAG_MODIFIABLE)==0U || (object.object_class==HHSM_OBJECT_CLASS_DATA) ||
            (object.object_class==HHSM_OBJECT_CLASS_CERTIFICATE))
    {
        return HHSM_ERR_POLICY;
    }
    hhsm_object_template_t *tmpl=(hhsm_object_template_t *)state->services.alloc(sizeof(*tmpl),state->services.mem_usr);
    hhsm_pkcs11_template_t *builder=(hhsm_pkcs11_template_t *)state->services.alloc(sizeof(*builder),state->services.mem_usr);
    if((tmpl==NULL) || (builder==NULL))
    {
        if(tmpl!=NULL) state->services.free(tmpl,state->services.mem_usr);
        if(builder!=NULL) state->services.free(builder,state->services.mem_usr);
        return HHSM_ERR_NO_MEMORY;
    }
    hhsm_object_template_init(tmpl);
    tmpl->object_class=object.object_class;
    tmpl->flags=object.flags;
    tmpl->usage=object.usage;
    tmpl->algorithm=object.algorithm;
    tmpl->allowed_mechanism_count=object.allowed_mechanism_count;
    memcpy(tmpl->allowed_mechanisms,object.allowed_mechanisms,sizeof(tmpl->allowed_mechanisms));
    tmpl->id_length=object.id_length;
    memcpy(tmpl->id,object.id,sizeof(tmpl->id));
    hhsm_copy_string(tmpl->label,sizeof(tmpl->label),object.label);
    tmpl->material=params->new_material;
    tmpl->material_length=params->new_material_length;
    hhsm_pkcs11_object_t replacement;
    memset(&replacement,0,sizeof(replacement));
    hhsm_pkcs11_template_init(builder);
    err=hhsm_pkcs11_import_object(state,session_usr,session_id,tmpl,builder,&replacement);
    if(err==HHSM_OK)
    {
        CK_OBJECT_HANDLE new_ck=CK_INVALID_HANDLE;
        CK_RV rv=state->fn->C_CreateObject!=NULL?
           state->fn->C_CreateObject(session.ck_session,builder->attrs,(CK_ULONG)builder->count,&new_ck):
           CKR_FUNCTION_NOT_SUPPORTED;
        err=hhsm_pkcs11_map_rv(rv);
        if(err==HHSM_OK && new_ck==CK_INVALID_HANDLE) err=HHSM_ERR_PROVIDER_FAILURE;
        if(err==HHSM_OK)
        {
            bool committed=false;
            hhsm_pkcs11_lock(state);
            hhsm_pkcs11_object_t *entry=hhsm_pkcs11_object_in_range(state,handle);
            if(entry==NULL)
            {
                err=HHSM_ERR_INVALID_HANDLE;
            }
            else if(entry->generation!=object.generation)
            {
                err=HHSM_ERR_CONFLICT;
            }
            else
            {
                memset(entry->ck_handles,0,sizeof(entry->ck_handles));
                memset(entry->ck_public_handles,0,sizeof(entry->ck_public_handles));
                int session_index=hhsm_pkcs11_session_index_locked(state,session_usr,session_id);
                if(session_index>=0)
                {
                    entry->ck_handles[session_index]=new_ck;
                    entry->ck_public_handles[session_index]=CK_INVALID_HANDLE;
                }
                entry->ck_handle=new_ck;
                entry->ck_public_handle=CK_INVALID_HANDLE;
                entry->material_length=replacement.material_length;
                entry->generation++;
                if(entry->generation==0U) entry->generation=1U;
                entry->modified_ms=now;
                replacement=*entry;
                committed=true;
            }
            hhsm_pkcs11_unlock(state);
            if(committed)
            {
                if(state->fn->C_DestroyObject!=NULL)
                {
                    (void)state->fn->C_DestroyObject(session.ck_session,object.ck_handle);
                    if(object.ck_public_handle!=CK_INVALID_HANDLE)
                    {
                        (void)state->fn->C_DestroyObject(session.ck_session,object.ck_public_handle);
                    }
                }
                memset(attributes,0,sizeof(*attributes));
                hhsm_pkcs11_object_attributes(&replacement,attributes);
            }
            else if(state->fn->C_DestroyObject!=NULL)
            {
                (void)state->fn->C_DestroyObject(session.ck_session,new_ck);
            }
        }
    }
    state->services.free(tmpl,state->services.mem_usr);
    state->services.free(builder,state->services.mem_usr);
    hhsm_pkcs11_audit(state,HHSM_AUDIT_EVENT_OBJECT_ROTATE,err,session.role,session.slot_id,
            session.token_id,session_id,object.object_id,now);
    return err;
}

static hhsm_error_t hhsm_pkcs11_object_policy_check(void *usr,void *session_usr,hhsm_session_id_t session_id,
        uint64_t handle,hhsm_operation_kind_t kind,hhsm_mechanism_t mechanism)
{
    if(usr==NULL) return HHSM_ERR_INVALID_ARGUMENT;
    hhsm_pkcs11_state_t *state=(hhsm_pkcs11_state_t *)usr;
    if(!hhsm_pkcs11_state_valid(state)) return HHSM_ERR_INVALID_HANDLE;
    uint64_t now=hhsm_pkcs11_now(state);
    hhsm_pkcs11_session_t session;
    hhsm_error_t err=hhsm_pkcs11_require_login(state,session_usr,session_id,now,&session);
    if(err!=HHSM_OK) return err;
    hhsm_pkcs11_object_t object;
    err=hhsm_pkcs11_object_get_session(state,session_usr,session_id,session.ck_session,session.slot_id,handle,&object);
    if(err!=HHSM_OK) return err;
    err=hhsm_pkcs11_object_check_usage(&object,kind,mechanism);
    if(err!=HHSM_OK) return err;
    if(!hhsm_pkcs11_supports_mechanism(state,mechanism)) return HHSM_ERR_NOT_SUPPORTED;
    return HHSM_OK;
}

/* ------------------------------------------------------------------------- */
/* 可选扩展回调适配：异步/状态/备份/厂商操作                                  */
/* ------------------------------------------------------------------------- */

hhsm_error_t hhsm_pkcs11_ext_async_submit(void *usr,const hhsm_operation_request_t *request,
        void **out_operation_usr)
{
    if((usr==NULL) || (request==NULL) || (out_operation_usr==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    *out_operation_usr=NULL;
    hhsm_pkcs11_state_t *state=(hhsm_pkcs11_state_t *)usr;
    if(!hhsm_pkcs11_state_valid(state)) return HHSM_ERR_INVALID_HANDLE;
    if(!hhsm_pkcs11_ext_has_async(state))
    {
        return HHSM_ERR_NOT_SUPPORTED;
    }
    hhsm_error_t err=state->extension.async_submit(state->extension.usr,request,out_operation_usr);
    if((err==HHSM_OK) && (*out_operation_usr==NULL))
    {
        err=HHSM_ERR_PROVIDER_FAILURE;
    }
    return err;
}

hhsm_error_t hhsm_pkcs11_ext_async_poll(void *usr,void *operation_usr,hhsm_operation_status_t *status)
{
    if((usr==NULL) || (status==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_pkcs11_state_t *state=(hhsm_pkcs11_state_t *)usr;
    if(!hhsm_pkcs11_state_valid(state)) return HHSM_ERR_INVALID_HANDLE;
    if(!hhsm_pkcs11_ext_has_async(state))
    {
        return HHSM_ERR_NOT_SUPPORTED;
    }
    return state->extension.async_poll(state->extension.usr,operation_usr,status);
}

hhsm_error_t hhsm_pkcs11_ext_async_cancel(void *usr,void *operation_usr)
{
    if(usr==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_pkcs11_state_t *state=(hhsm_pkcs11_state_t *)usr;
    if(!hhsm_pkcs11_state_valid(state)) return HHSM_ERR_INVALID_HANDLE;
    if(!hhsm_pkcs11_ext_has_async(state) || (state->extension.async_cancel==NULL))
    {
        return HHSM_ERR_NOT_SUPPORTED;
    }
    return state->extension.async_cancel(state->extension.usr,operation_usr);
}

hhsm_error_t hhsm_pkcs11_ext_async_release(void *usr,void *operation_usr)
{
    if(usr==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_pkcs11_state_t *state=(hhsm_pkcs11_state_t *)usr;
    if(!hhsm_pkcs11_state_valid(state)) return HHSM_ERR_INVALID_HANDLE;
    if(!hhsm_pkcs11_ext_has_async(state))
    {
        return HHSM_ERR_NOT_SUPPORTED;
    }
    return state->extension.async_release(state->extension.usr,operation_usr);
}

hhsm_error_t hhsm_pkcs11_ext_state_open(void *usr,void *session_usr,hhsm_session_id_t session_id,
        uint64_t object_handle)
{
    if((usr==NULL) || (session_usr==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_pkcs11_state_t *state=(hhsm_pkcs11_state_t *)usr;
    if(!hhsm_pkcs11_state_valid(state)) return HHSM_ERR_INVALID_HANDLE;
    if(!hhsm_pkcs11_ext_has_state(state)) return HHSM_ERR_NOT_SUPPORTED;
    uint64_t now=hhsm_pkcs11_now(state);
    hhsm_pkcs11_session_t session;
    hhsm_error_t err=hhsm_pkcs11_require_session(state,session_usr,session_id,now,true,true,&session);
    if(err!=HHSM_OK) return err;
    hhsm_pkcs11_object_t object;
    err=hhsm_pkcs11_object_get_session(state,session_usr,session_id,session.ck_session,session.slot_id,object_handle,&object);
    if(err!=HHSM_OK) return err;
    if(hhsm_object_class_is_key(object.object_class))
    {
        return HHSM_ERR_POLICY;
    }
    return state->extension.state_open(state->extension.usr,session_usr,session_id,object_handle);
}

hhsm_error_t hhsm_pkcs11_ext_state_read(void *usr,void *session_usr,hhsm_session_id_t session_id,
        uint64_t object_handle,uint8_t *data,size_t *length,uint64_t *generation)
{
    if((usr==NULL) || (session_usr==NULL) || (length==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    size_t capacity=*length;
    hhsm_pkcs11_state_t *state=(hhsm_pkcs11_state_t *)usr;
    if(!hhsm_pkcs11_state_valid(state)) return HHSM_ERR_INVALID_HANDLE;
    if(!hhsm_pkcs11_ext_has_state(state)) return HHSM_ERR_NOT_SUPPORTED;
    uint64_t now=hhsm_pkcs11_now(state);
    hhsm_pkcs11_session_t session;
    hhsm_error_t err=hhsm_pkcs11_require_session(state,session_usr,session_id,now,true,true,&session);
    if(err!=HHSM_OK) return err;
    hhsm_pkcs11_object_t object;
    err=hhsm_pkcs11_object_get_session(state,session_usr,session_id,session.ck_session,session.slot_id,object_handle,&object);
    if(err!=HHSM_OK) return err;
    if(hhsm_object_class_is_key(object.object_class))
    {
        if((data!=NULL) && (capacity>0U)) hsecure_zero(data,capacity);
        *length=0U;
        if(generation!=NULL) *generation=0U;
        return HHSM_ERR_POLICY;
    }
    err=state->extension.state_read(state->extension.usr,session_usr,session_id,
            object_handle,data,length,generation);
    if((err!=HHSM_OK) && (err!=HHSM_ERR_BUFFER_TOO_SMALL))
    {
        if((data!=NULL) && (capacity>0U)) hsecure_zero(data,capacity);
        *length=0U;
        if(generation!=NULL) *generation=0U;
    }
    return err;
}

hhsm_error_t hhsm_pkcs11_ext_state_compare_and_swap(void *usr,void *session_usr,hhsm_session_id_t session_id,
        uint64_t object_handle,uint64_t expected_generation,const uint8_t *data,size_t length,
        uint64_t *new_generation)
{
    if((usr==NULL) || (session_usr==NULL) || ((data==NULL) && (length>0U)))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_pkcs11_state_t *state=(hhsm_pkcs11_state_t *)usr;
    if(!hhsm_pkcs11_state_valid(state)) return HHSM_ERR_INVALID_HANDLE;
    if(!hhsm_pkcs11_ext_has_state(state)) return HHSM_ERR_NOT_SUPPORTED;
    uint64_t now=hhsm_pkcs11_now(state);
    hhsm_pkcs11_session_t session;
    hhsm_error_t err=hhsm_pkcs11_require_session(state,session_usr,session_id,now,true,true,&session);
    if(err!=HHSM_OK) return err;
    hhsm_pkcs11_object_t object;
    err=hhsm_pkcs11_object_get_session(state,session_usr,session_id,session.ck_session,session.slot_id,object_handle,&object);
    if(err!=HHSM_OK) return err;
    if(hhsm_object_class_is_key(object.object_class))
    {
        return HHSM_ERR_POLICY;
    }
    return state->extension.state_compare_and_swap(state->extension.usr,session_usr,session_id,
            object_handle,expected_generation,data,length,new_generation);
}

hhsm_error_t hhsm_pkcs11_ext_state_release(void *usr,uint64_t object_handle)
{
    if(usr==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_pkcs11_state_t *state=(hhsm_pkcs11_state_t *)usr;
    if(!hhsm_pkcs11_state_valid(state)) return HHSM_ERR_INVALID_HANDLE;
    if(!hhsm_pkcs11_ext_has_state(state)) return HHSM_ERR_NOT_SUPPORTED;
    if(state->extension.state_release==NULL)
    {
        return HHSM_OK;
    }
    return state->extension.state_release(state->extension.usr,object_handle);
}

static hhsm_error_t hhsm_pkcs11_session_backup_export(void *usr,void *session_usr,
        hhsm_session_id_t session_id,hhsm_slot_id_t slot_id,
        const hhsm_backup_params_t *params,uint8_t *output,size_t output_capacity,size_t *output_length)
{
    if((usr==NULL) || (params==NULL) || (output_length==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    *output_length=0U;
    hhsm_pkcs11_state_t *state=(hhsm_pkcs11_state_t *)usr;
    if(!hhsm_pkcs11_state_valid(state)) return HHSM_ERR_INVALID_HANDLE;
    uint64_t now=hhsm_pkcs11_now(state);
    hhsm_pkcs11_session_t session;
    hhsm_error_t err=hhsm_pkcs11_require_session(state,session_usr,session_id,now,true,true,&session);
    if(err==HHSM_OK && session.role!=HHSM_ROLE_SO)
    {
        err=HHSM_ERR_ACCESS_DENIED;
    }
    if((err==HHSM_OK) && (session.slot_id!=slot_id))
    {
        err=HHSM_ERR_ACCESS_DENIED;
    }
    CK_SLOT_ID ck_slot=0U;
    if(err==HHSM_OK)
    {
        err=hhsm_pkcs11_translate_slot(state,slot_id,&ck_slot);
        (void)ck_slot;
    }
    if(err!=HHSM_OK)
    {
        if((output!=NULL) && (output_capacity>0U)) hsecure_zero(output,output_capacity);
        hhsm_pkcs11_audit(state,HHSM_AUDIT_EVENT_BACKUP_EXPORT,err,
                (err==HHSM_ERR_ACCESS_DENIED)?HHSM_ROLE_PUBLIC:HHSM_ROLE_SO,
                slot_id,slot_id+1U,session_id,0U,now);
        return err;
    }
    if(!hhsm_pkcs11_extension_ready(state))
    {
        err=HHSM_ERR_NOT_SUPPORTED;
    }
    else if(state->extension.session_backup_export!=NULL)
    {
        err=state->extension.session_backup_export(state->extension.usr,session_usr,session_id,
                slot_id,params,output,output_capacity,output_length);
    }
    else if(state->extension.backup_export!=NULL)
    {
        err=state->extension.backup_export(state->extension.usr,slot_id,params,
                output,output_capacity,output_length);
    }
    else
    {
        err=HHSM_ERR_NOT_SUPPORTED;
    }
    if((err!=HHSM_OK) && (err!=HHSM_ERR_BUFFER_TOO_SMALL))
    {
        if((output!=NULL) && (output_capacity>0U)) hsecure_zero(output,output_capacity);
        *output_length=0U;
    }
    hhsm_pkcs11_audit(state,HHSM_AUDIT_EVENT_BACKUP_EXPORT,err,session.role,
            slot_id,session.token_id,session_id,0U,now);
    return err;
}

static hhsm_error_t hhsm_pkcs11_session_backup_restore(void *usr,void *session_usr,
        hhsm_session_id_t session_id,hhsm_slot_id_t slot_id,
        const hhsm_backup_params_t *params,const uint8_t *input,size_t input_length)
{
    if((usr==NULL) || (params==NULL) || (input==NULL) || (input_length==0U))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_pkcs11_state_t *state=(hhsm_pkcs11_state_t *)usr;
    if(!hhsm_pkcs11_state_valid(state)) return HHSM_ERR_INVALID_HANDLE;
    uint64_t now=hhsm_pkcs11_now(state);
    hhsm_pkcs11_session_t session;
    hhsm_error_t err=hhsm_pkcs11_require_session(state,session_usr,session_id,now,true,true,&session);
    if(err==HHSM_OK && session.role!=HHSM_ROLE_SO)
    {
        err=HHSM_ERR_ACCESS_DENIED;
    }
    if((err==HHSM_OK) && (session.slot_id!=slot_id))
    {
        err=HHSM_ERR_ACCESS_DENIED;
    }
    CK_SLOT_ID ck_slot=0U;
    if(err==HHSM_OK)
    {
        err=hhsm_pkcs11_translate_slot(state,slot_id,&ck_slot);
        (void)ck_slot;
    }
    if(err!=HHSM_OK)
    {
        hhsm_pkcs11_audit(state,HHSM_AUDIT_EVENT_BACKUP_RESTORE,err,
                (err==HHSM_ERR_ACCESS_DENIED)?HHSM_ROLE_PUBLIC:HHSM_ROLE_SO,
                slot_id,slot_id+1U,session_id,0U,now);
        return err;
    }
    if(!hhsm_pkcs11_extension_ready(state))
    {
        err=HHSM_ERR_NOT_SUPPORTED;
    }
    else if(state->extension.session_backup_restore!=NULL)
    {
        err=state->extension.session_backup_restore(state->extension.usr,session_usr,session_id,
                slot_id,params,input,input_length);
    }
    else if(state->extension.backup_restore!=NULL)
    {
        err=state->extension.backup_restore(state->extension.usr,slot_id,params,input,input_length);
    }
    else
    {
        err=HHSM_ERR_NOT_SUPPORTED;
    }
    hhsm_pkcs11_audit(state,HHSM_AUDIT_EVENT_BACKUP_RESTORE,err,session.role,
            slot_id,session.token_id,session_id,0U,now);
    return err;
}

hhsm_error_t hhsm_pkcs11_ext_backup_export(void *usr,hhsm_slot_id_t slot_id,
        const hhsm_backup_params_t *params,uint8_t *output,size_t output_capacity,size_t *output_length)
{
    if((usr==NULL) || (params==NULL) || (output_length==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    (void)slot_id;
    hhsm_fail_output(output,output_capacity,output_length);
    return HHSM_ERR_ACCESS_DENIED;
}

hhsm_error_t hhsm_pkcs11_ext_backup_restore(void *usr,hhsm_slot_id_t slot_id,
        const hhsm_backup_params_t *params,const uint8_t *input,size_t input_length)
{
    if((usr==NULL) || (params==NULL) || (input==NULL) || (input_length==0U))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    (void)slot_id;
    return HHSM_ERR_ACCESS_DENIED;
}

hhsm_error_t hhsm_pkcs11_ext_vendor_call(void *usr,uint32_t operation,
        const uint8_t *input,size_t input_length,uint8_t *output,size_t output_capacity,size_t *output_length)
{
    if((usr==NULL) || (output_length==NULL) ||
            ((input==NULL)&&(input_length>0U)) || ((output==NULL)&&(output_capacity>0U)))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    *output_length=0U;
    hhsm_pkcs11_state_t *state=(hhsm_pkcs11_state_t *)usr;
    if(!hhsm_pkcs11_state_valid(state)) return HHSM_ERR_INVALID_HANDLE;
    if(!hhsm_pkcs11_extension_ready(state) || (state->extension.vendor_call==NULL))
    {
        return HHSM_ERR_NOT_SUPPORTED;
    }
    hhsm_error_t err=state->extension.vendor_call(state->extension.usr,operation,
            input,input_length,output,output_capacity,output_length);
    if((err!=HHSM_OK) && (err!=HHSM_ERR_BUFFER_TOO_SMALL))
    {
        if((output!=NULL) && (output_capacity>0U)) hsecure_zero(output,output_capacity);
        *output_length=0U;
    }
    return err;
}

/* ------------------------------------------------------------------------- */
/* 未支持能力占位与provider创建/销毁                                          */
/* ------------------------------------------------------------------------- */

static void hhsm_pkcs11_free_ops(hhsm_pkcs11_state_t *state)
{
    for(size_t i=0;i<HHSM_PKCS11_MAX_MECHANISM_OPERATIONS;i++)
    {
        hhsm_pkcs11_op_t *op=&state->ops[i];
        if(op->input!=NULL)
        {
            hsecure_zero(op->input,op->input_capacity);
            state->services.free(op->input,state->services.mem_usr);
        }
        if(op->tag!=NULL)
        {
            hsecure_zero(op->tag,op->tag_length);
            state->services.free(op->tag,state->services.mem_usr);
        }
        if(op->nonce!=NULL)
        {
            hsecure_zero(op->nonce,op->nonce_length);
            state->services.free(op->nonce,state->services.mem_usr);
        }
        if(op->iv!=NULL)
        {
            hsecure_zero(op->iv,op->iv_length);
            state->services.free(op->iv,state->services.mem_usr);
        }
        if(op->aad!=NULL)
        {
            hsecure_zero(op->aad,op->aad_length);
            state->services.free(op->aad,state->services.mem_usr);
        }
        if(op->label!=NULL)
        {
            hsecure_zero(op->label,op->label_length);
            state->services.free(op->label,state->services.mem_usr);
        }
        if(op->context!=NULL)
        {
            hsecure_zero(op->context,op->context_length);
            state->services.free(op->context,state->services.mem_usr);
        }
        hsecure_zero(op,sizeof(*op));
    }
}

static void hhsm_pkcs11_destroy_state(hhsm_pkcs11_state_t *state)
{
    if(state==NULL) return;
    if(state->fn!=NULL)
    {
        for(size_t i=0;i<HHSM_PKCS11_MAX_SESSIONS;i++)
        {
            hhsm_pkcs11_session_t *session=&state->sessions[i];
            if(session->in_use && state->fn->C_CloseSession!=NULL)
            {
                (void)state->fn->C_CloseSession(session->ck_session);
            }
        }
    }
    hhsm_pkcs11_free_ops(state);
    if(state->initialized && state->initialized_by_us && state->fn!=NULL && state->fn->C_Finalize!=NULL)
    {
        (void)state->fn->C_Finalize(NULL);
        state->initialized=false;
    }
    if(state->module_dynamic && state->module_handle!=NULL)
    {
        hdlclose(state->module_handle);
        state->module_handle=NULL;
    }
    hhsm_free_callback_t free_callback=state->services.free;
    void *mem_usr=state->services.mem_usr;
    state->magic=0U;
    hsecure_zero(state,sizeof(*state));
    if(free_callback!=NULL)
    {
        free_callback(state,mem_usr);
    }
}

static bool hhsm_pkcs11_required_functions_present(const CK_FUNCTION_LIST *fn)
{
    if(fn==NULL) return false;
    if(fn->C_Initialize==NULL || fn->C_Finalize==NULL || fn->C_GetInfo==NULL ||
            fn->C_GetSlotList==NULL || fn->C_GetSlotInfo==NULL || fn->C_GetTokenInfo==NULL ||
            fn->C_GetMechanismList==NULL || fn->C_GetMechanismInfo==NULL ||
            fn->C_OpenSession==NULL || fn->C_CloseSession==NULL || fn->C_GetSessionInfo==NULL ||
            fn->C_Login==NULL || fn->C_Logout==NULL || fn->C_CreateObject==NULL ||
            fn->C_DestroyObject==NULL || fn->C_GetAttributeValue==NULL ||
            fn->C_FindObjectsInit==NULL || fn->C_FindObjects==NULL || fn->C_FindObjectsFinal==NULL ||
            fn->C_EncryptInit==NULL || fn->C_Encrypt==NULL || fn->C_DecryptInit==NULL ||
            fn->C_Decrypt==NULL || fn->C_DigestInit==NULL || fn->C_Digest==NULL ||
            fn->C_SignInit==NULL || fn->C_Sign==NULL || fn->C_VerifyInit==NULL ||
            fn->C_Verify==NULL || fn->C_GenerateRandom==NULL)
    {
        return false;
    }
    return true;
}

static bool hhsm_pkcs11_function_list_version_ok(const CK_VERSION *version)
{
    if(version==NULL) return false;
    if((version->major<2U) || (version->major>3U))
    {
        return false;
    }
    return true;
}

void hhsm_pkcs11_config_init(hhsm_pkcs11_config_t *config)
{
    if(config==NULL) return;
    memset(config,0,sizeof(*config));
    config->struct_size=(uint32_t)sizeof(*config);
    config->flags=HHSM_PKCS11_FLAG_INIT_OS_LOCKING;
    config->max_sessions=HHSM_PKCS11_MAX_SESSIONS;
    config->session_timeout_ms=HHSM_SOFT_SESSION_TIMEOUT_MS;
    config->mechanism_policy=HHSM_MECHANISM_POLICY_DEFAULT;
}

void hhsm_pkcs11_extension_init(hhsm_pkcs11_extension_t *extension)
{
    if(extension==NULL) return;
    memset(extension,0,sizeof(*extension));
    extension->abi_version=HHSM_PKCS11_EXTENSION_ABI_VERSION;
    extension->struct_size=(uint32_t)sizeof(*extension);
}

void hhsm_pkcs11_mechanism_map_init(hhsm_pkcs11_mechanism_map_t *map)
{
    if(map==NULL) return;
    memset(map,0,sizeof(*map));
    map->struct_size=(uint32_t)sizeof(*map);
}

static void hhsm_pkcs11_destroy(void *usr)
{
    hhsm_pkcs11_destroy_state((hhsm_pkcs11_state_t *)usr);
}

static const hhsm_provider_ops_t hhsm_pkcs11_ops=
{
    HHSM_PROVIDER_ABI_VERSION,
    (uint32_t)sizeof(hhsm_provider_ops_t),
    hhsm_pkcs11_get_info,
    hhsm_pkcs11_get_slot_list,
    hhsm_pkcs11_get_slot_info,
    hhsm_pkcs11_get_token_info,
    hhsm_pkcs11_open_session,
    hhsm_pkcs11_close_session,
    hhsm_pkcs11_get_session_info,
    hhsm_pkcs11_login,
    hhsm_pkcs11_logout,
    hhsm_pkcs11_token_init,
    hhsm_pkcs11_token_uninit,
    hhsm_pkcs11_token_factory_reset,
    hhsm_pkcs11_so_pin_change,
    hhsm_pkcs11_user_pin_set,
    hhsm_pkcs11_user_pin_change,
    hhsm_pkcs11_user_pin_unblock,
    hhsm_pkcs11_has_mechanism,
    hhsm_pkcs11_ext_async_submit,
    hhsm_pkcs11_ext_async_poll,
    hhsm_pkcs11_ext_async_cancel,
    hhsm_pkcs11_ext_async_release,
    hhsm_pkcs11_destroy,
    hhsm_pkcs11_object_create,
    hhsm_pkcs11_object_generate,
    hhsm_pkcs11_object_open,
    hhsm_pkcs11_object_get_attributes,
    hhsm_pkcs11_object_update_attributes,
    hhsm_pkcs11_object_find,
    hhsm_pkcs11_object_release,
    hhsm_pkcs11_object_destroy,
    hhsm_pkcs11_object_copy,
    hhsm_pkcs11_object_rotate,
    hhsm_pkcs11_object_export,
    hhsm_pkcs11_object_policy_check,
    hhsm_pkcs11_object_use,
    hhsm_pkcs11_object_wrap,
    hhsm_pkcs11_object_unwrap,
    hhsm_pkcs11_ext_state_open,
    hhsm_pkcs11_ext_state_read,
    hhsm_pkcs11_ext_state_compare_and_swap,
    hhsm_pkcs11_ext_state_release,
    hhsm_pkcs11_ext_backup_export,
    hhsm_pkcs11_ext_backup_restore,
    hhsm_pkcs11_mechanism_get_info,
    hhsm_pkcs11_object_export_public_key,
    hhsm_pkcs11_mechanism_operation_open,
    hhsm_pkcs11_mechanism_operation_update,
    hhsm_pkcs11_mechanism_operation_final,
    hhsm_pkcs11_mechanism_operation_abort,
    hhsm_pkcs11_object_derive,
    hhsm_pkcs11_object_wrap_ex,
    hhsm_pkcs11_object_unwrap_ex,
    hhsm_pkcs11_ext_hpke_sender_setup,
    hhsm_pkcs11_ext_hpke_receiver_setup,
    hhsm_pkcs11_ext_hpke_seal,
    hhsm_pkcs11_ext_hpke_open,
    hhsm_pkcs11_ext_hpke_export,
    hhsm_pkcs11_ext_hpke_release,
    hhsm_pkcs11_object_stateful_sign,
    hhsm_pkcs11_object_stateful_info,
    hhsm_pkcs11_ext_vendor_call,
    hhsm_pkcs11_session_backup_export,
    hhsm_pkcs11_session_backup_restore
};

hhsm_error_t hhsm_pkcs11_provider_create(hhsm_context_t *context,const hhsm_pkcs11_config_t *config,
        hhsm_provider_t **out_provider)
{
    if(out_provider==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    *out_provider=NULL;
    if((context==NULL) || (config==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if((config->struct_size!=0U) &&
            ((size_t)config->struct_size<offsetof(hhsm_pkcs11_config_t,extension)))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_pkcs11_config_t effective;
    memset(&effective,0,sizeof(effective));
    size_t copy_size=sizeof(effective);
    if((config->struct_size!=0U) && ((size_t)config->struct_size<copy_size))
    {
        copy_size=config->struct_size;
    }
    memcpy(&effective,config,copy_size);
    effective.struct_size=(uint32_t)sizeof(effective);
    if(config->struct_size!=0U)
    {
        size_t provided=(size_t)config->struct_size;
        if(provided<(offsetof(hhsm_pkcs11_config_t,extension)+sizeof(effective.extension)))
        {
            effective.extension=NULL;
        }
        if(provided<(offsetof(hhsm_pkcs11_config_t,mechanism_maps)+sizeof(effective.mechanism_maps)))
        {
            effective.mechanism_maps=NULL;
        }
        if(provided<(offsetof(hhsm_pkcs11_config_t,mechanism_map_count)+sizeof(effective.mechanism_map_count)))
        {
            effective.mechanism_map_count=0U;
        }
    }
    if((effective.flags&~HHSM_PKCS11_FLAG_MASK)!=0U)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if((effective.mechanism_policy&~HHSM_MECHANISM_POLICY_MASK)!=0U)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if((effective.module_path==NULL) == (effective.functions==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if(effective.max_sessions==0U)
    {
        effective.max_sessions=HHSM_PKCS11_MAX_SESSIONS;
    }
    if(effective.max_sessions>HHSM_PKCS11_MAX_SESSIONS)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if(effective.session_timeout_ms==0U)
    {
        effective.session_timeout_ms=HHSM_SOFT_SESSION_TIMEOUT_MS;
    }
    hhsm_pkcs11_extension_t effective_extension;
    memset(&effective_extension,0,sizeof(effective_extension));
    bool has_extension=false;
    if(effective.extension!=NULL)
    {
        const hhsm_pkcs11_extension_t *source=effective.extension;
        if(source->abi_version!=HHSM_PKCS11_EXTENSION_ABI_VERSION)
        {
            return HHSM_ERR_VERSION;
        }
        if((source->struct_size!=0U) &&
                (((size_t)source->struct_size<offsetof(hhsm_pkcs11_extension_t,token_uninit)) ||
                 ((size_t)source->struct_size>sizeof(hhsm_pkcs11_extension_t))))
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        size_t extension_size=sizeof(effective_extension);
        if((source->struct_size!=0U) && ((size_t)source->struct_size<extension_size))
        {
            extension_size=source->struct_size;
        }
        memcpy(&effective_extension,source,extension_size);
        effective_extension.abi_version=HHSM_PKCS11_EXTENSION_ABI_VERSION;
        effective_extension.struct_size=(uint32_t)sizeof(effective_extension);
        has_extension=true;
    }
    hhsm_pkcs11_mechanism_map_t effective_maps[HHSM_PKCS11_MAX_MECHANISM_MAPS];
    memset(effective_maps,0,sizeof(effective_maps));
    uint32_t effective_map_count=0U;
    if((effective.mechanism_map_count>0U) || (effective.mechanism_maps!=NULL))
    {
        if((effective.mechanism_maps==NULL) ||
                (effective.mechanism_map_count>HHSM_PKCS11_MAX_MECHANISM_MAPS))
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        effective_map_count=effective.mechanism_map_count;
        for(uint32_t i=0U;i<effective_map_count;i++)
        {
            const hhsm_pkcs11_mechanism_map_t *source=&effective.mechanism_maps[i];
            if(!hhsm_struct_size_ok(source->struct_size,sizeof(hhsm_pkcs11_mechanism_map_t)))
            {
                return HHSM_ERR_INVALID_ARGUMENT;
            }
            if((source->flags!=0U) || (!hhsm_mechanism_is_valid(source->mechanism)) ||
                    (source->mechanism==HHSM_MECH_NONE) || (source->operation_mechanism==0U))
            {
                return HHSM_ERR_INVALID_ARGUMENT;
            }
            if(!hhsm_mech_lookup_info(source->mechanism,NULL))
            {
                return HHSM_ERR_NOT_SUPPORTED;
            }
            for(uint32_t j=0U;j<i;j++)
            {
                if(effective_maps[j].mechanism==source->mechanism)
                {
                    return HHSM_ERR_INVALID_ARGUMENT;
                }
            }
            memcpy(&effective_maps[i],source,sizeof(effective_maps[i]));
            effective_maps[i].struct_size=(uint32_t)sizeof(effective_maps[i]);
        }
    }
    hhsm_services_t services;
    hhsm_error_t err=hhsm_context_copy_services(context,&services);
    if(err!=HHSM_OK)
    {
        return err;
    }
    const CK_FUNCTION_LIST *fn=effective.functions;
    void *module_handle=NULL;
    bool module_dynamic=false;
    if(effective.module_path!=NULL)
    {
        module_handle=hdlopen(effective.module_path,HRTLD_NOW|HRTLD_LOCAL);
        if(module_handle==NULL)
        {
            return HHSM_ERR_NOT_FOUND;
        }
        void *symbol=hdlsym(module_handle,"C_GetFunctionList");
        if(symbol==NULL)
        {
            hdlclose(module_handle);
            return HHSM_ERR_NOT_SUPPORTED;
        }
        CK_C_GetFunctionList getter=NULL;
        if(sizeof(getter)>sizeof(symbol))
        {
            hdlclose(module_handle);
            return HHSM_ERR_NOT_SUPPORTED;
        }
        memcpy(&getter,&symbol,sizeof(getter));
        CK_FUNCTION_LIST *loaded=NULL;
        CK_RV rv=getter(&loaded);
        if((rv!=CKR_OK) || (loaded==NULL))
        {
            hdlclose(module_handle);
            return (rv==CKR_OK)?HHSM_ERR_PROVIDER_FAILURE:hhsm_pkcs11_map_rv(rv);
        }
        fn=loaded;
        module_dynamic=true;
    }
    if(!hhsm_pkcs11_function_list_version_ok(&fn->version))
    {
        if(module_dynamic) hdlclose(module_handle);
        return HHSM_ERR_VERSION;
    }
    if(!hhsm_pkcs11_required_functions_present(fn))
    {
        if(module_dynamic) hdlclose(module_handle);
        return HHSM_ERR_NOT_SUPPORTED;
    }
    hhsm_pkcs11_state_t *state=(hhsm_pkcs11_state_t *)services.alloc(sizeof(*state),services.mem_usr);
    if(state==NULL)
    {
        if(module_dynamic) hdlclose(module_handle);
        return HHSM_ERR_NO_MEMORY;
    }
    memset(state,0,sizeof(*state));
    state->magic=HHSM_PKCS11_MAGIC;
    memcpy(&state->services,&services,sizeof(state->services));
    state->config=effective;
    state->fn=fn;
    state->module_handle=module_handle;
    state->module_dynamic=module_dynamic;
    state->max_sessions=effective.max_sessions;
    state->session_timeout_ms=effective.session_timeout_ms;
    state->mechanism_policy=effective.mechanism_policy;
    state->has_extension=has_extension;
    state->extension=effective_extension;
    state->mechanism_map_count=effective_map_count;
    memcpy(state->mechanism_maps,effective_maps,sizeof(state->mechanism_maps));
    CK_RV rv=CKR_OK;
    if((effective.flags&HHSM_PKCS11_FLAG_INIT_OS_LOCKING)!=0U)
    {
        CK_C_INITIALIZE_ARGS args;
        memset(&args,0,sizeof(args));
        args.flags=CKF_OS_LOCKING_OK;
        rv=fn->C_Initialize(&args);
    }
    else
    {
        rv=fn->C_Initialize(NULL);
    }
    if((rv!=CKR_OK) && (rv!=CKR_CRYPTOKI_ALREADY_INITIALIZED))
    {
        err=hhsm_pkcs11_map_rv(rv);
        hhsm_pkcs11_destroy_state(state);
        return err;
    }
    state->initialized=true;
    state->initialized_by_us=(rv==CKR_OK);
    memset(&state->ck_info,0,sizeof(state->ck_info));
    rv=fn->C_GetInfo(&state->ck_info);
    if(rv!=CKR_OK)
    {
        err=hhsm_pkcs11_map_rv(rv);
        hhsm_pkcs11_destroy_state(state);
        return err;
    }
    if((state->ck_info.cryptokiVersion.major<2U) || (state->ck_info.cryptokiVersion.major>3U))
    {
        hhsm_pkcs11_destroy_state(state);
        return HHSM_ERR_VERSION;
    }
    err=hhsm_pkcs11_refresh_slots(state);
    if(err!=HHSM_OK)
    {
        hhsm_pkcs11_destroy_state(state);
        return err;
    }
    err=hhsm_context_register_provider(context,"pkcs11",&hhsm_pkcs11_ops,state,out_provider);
    if(err!=HHSM_OK)
    {
        hhsm_pkcs11_destroy_state(state);
        return err;
    }
    return HHSM_OK;
}

#endif // HHSM_PKCS11_ENABLE
