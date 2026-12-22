/***************************************************************
 * Name:      hhsm_runtime_mechanism.c
 * Purpose:   实现hhsm机制查询、算法映射与多段操作公共运行时接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-20
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hhsm_internal.h"
#include "hhsm_mechanism_internal.h"

hhsm_error_t hhsm_provider_get_mechanism_info(hhsm_provider_t *provider,hhsm_mechanism_t mechanism,
        hhsm_mechanism_info_t *info)
{
    if((provider==NULL)||(info==NULL)) return HHSM_ERR_INVALID_ARGUMENT;
    if(!hhsm_mech_lookup_info(mechanism,NULL)) return HHSM_ERR_NOT_SUPPORTED;
    hhsm_error_t err=hhsm_provider_acquire(provider);
    if(err!=HHSM_OK) return err;
    memset(info,0,sizeof(*info));
    if(provider->ops.mechanism_get_info==NULL)
    {
        err=HHSM_ERR_NOT_SUPPORTED;
    }
    else
    {
        err=provider->ops.mechanism_get_info(provider->usr,mechanism,info);
        if(err==HHSM_OK)
        {
            info->struct_size=(uint32_t)sizeof(*info);
        }
    }
    hhsm_provider_release(provider);
    return err;
}

hhsm_error_t hhsm_signature_algorithm_to_mechanism(hx509_signature_algorithm_t algorithm,
        hhsm_mechanism_t *mechanism,hhsm_hash_algorithm_t *hash)
{
    if((mechanism==NULL)||(hash==NULL)) return HHSM_ERR_INVALID_ARGUMENT;
    hhsm_mechanism_t m=HHSM_MECH_NONE;
    hhsm_hash_algorithm_t h=HHSM_HASH_NONE;
    switch(algorithm)
    {
    case HX509_SIGNATURE_ALGORITHM_RSA_MD5: m=HHSM_MECH_RSA_PKCS1_V15; h=HHSM_HASH_MD5; break;
    case HX509_SIGNATURE_ALGORITHM_RSA_SHA1: m=HHSM_MECH_RSA_PKCS1_V15; h=HHSM_HASH_SHA1; break;
    case HX509_SIGNATURE_ALGORITHM_RSA_SHA224: m=HHSM_MECH_RSA_PKCS1_V15; h=HHSM_HASH_SHA224; break;
    case HX509_SIGNATURE_ALGORITHM_RSA_SHA256: m=HHSM_MECH_RSA_PKCS1_V15; h=HHSM_HASH_SHA256; break;
    case HX509_SIGNATURE_ALGORITHM_RSA_SHA384: m=HHSM_MECH_RSA_PKCS1_V15; h=HHSM_HASH_SHA384; break;
    case HX509_SIGNATURE_ALGORITHM_RSA_SHA512: m=HHSM_MECH_RSA_PKCS1_V15; h=HHSM_HASH_SHA512; break;
    case HX509_SIGNATURE_ALGORITHM_RSA_SHA512_224: m=HHSM_MECH_RSA_PKCS1_V15; h=HHSM_HASH_SHA512_224; break;
    case HX509_SIGNATURE_ALGORITHM_RSA_SHA512_256: m=HHSM_MECH_RSA_PKCS1_V15; h=HHSM_HASH_SHA512_256; break;
    case HX509_SIGNATURE_ALGORITHM_RSA_SHA3_224: m=HHSM_MECH_RSA_PKCS1_V15; h=HHSM_HASH_SHA3_224; break;
    case HX509_SIGNATURE_ALGORITHM_RSA_SHA3_256: m=HHSM_MECH_RSA_PKCS1_V15; h=HHSM_HASH_SHA3_256; break;
    case HX509_SIGNATURE_ALGORITHM_RSA_SHA3_384: m=HHSM_MECH_RSA_PKCS1_V15; h=HHSM_HASH_SHA3_384; break;
    case HX509_SIGNATURE_ALGORITHM_RSA_SHA3_512: m=HHSM_MECH_RSA_PKCS1_V15; h=HHSM_HASH_SHA3_512; break;
    case HX509_SIGNATURE_ALGORITHM_RSA_SM3: m=HHSM_MECH_RSA_PKCS1_V15; h=HHSM_HASH_SM3; break;
    case HX509_SIGNATURE_ALGORITHM_RSA_PSS: m=HHSM_MECH_RSA_PSS; h=HHSM_HASH_SHA256; break;
    case HX509_SIGNATURE_ALGORITHM_ECDSA_SHA1: m=HHSM_MECH_ECDSA; h=HHSM_HASH_SHA1; break;
    case HX509_SIGNATURE_ALGORITHM_ECDSA_SHA224: m=HHSM_MECH_ECDSA; h=HHSM_HASH_SHA224; break;
    case HX509_SIGNATURE_ALGORITHM_ECDSA_SHA256: m=HHSM_MECH_ECDSA; h=HHSM_HASH_SHA256; break;
    case HX509_SIGNATURE_ALGORITHM_ECDSA_SHA384: m=HHSM_MECH_ECDSA; h=HHSM_HASH_SHA384; break;
    case HX509_SIGNATURE_ALGORITHM_ECDSA_SHA512: m=HHSM_MECH_ECDSA; h=HHSM_HASH_SHA512; break;
    case HX509_SIGNATURE_ALGORITHM_ECDSA_SHA3_224: m=HHSM_MECH_ECDSA; h=HHSM_HASH_SHA3_224; break;
    case HX509_SIGNATURE_ALGORITHM_ECDSA_SHA3_256: m=HHSM_MECH_ECDSA; h=HHSM_HASH_SHA3_256; break;
    case HX509_SIGNATURE_ALGORITHM_ECDSA_SHA3_384: m=HHSM_MECH_ECDSA; h=HHSM_HASH_SHA3_384; break;
    case HX509_SIGNATURE_ALGORITHM_ECDSA_SHA3_512: m=HHSM_MECH_ECDSA; h=HHSM_HASH_SHA3_512; break;
    case HX509_SIGNATURE_ALGORITHM_ED25519:
    case HX509_SIGNATURE_ALGORITHM_ED448:
        m=HHSM_MECH_EDDSA; h=HHSM_HASH_NONE; break;
    case HX509_SIGNATURE_ALGORITHM_SM2_SM3:
        m=HHSM_MECH_SM2; h=HHSM_HASH_SM3; break;
    case HX509_SIGNATURE_ALGORITHM_DSA_SHA1: m=HHSM_MECH_DSA; h=HHSM_HASH_SHA1; break;
    case HX509_SIGNATURE_ALGORITHM_DSA_SHA224: m=HHSM_MECH_DSA; h=HHSM_HASH_SHA224; break;
    case HX509_SIGNATURE_ALGORITHM_DSA_SHA256: m=HHSM_MECH_DSA; h=HHSM_HASH_SHA256; break;
    case HX509_SIGNATURE_ALGORITHM_DSA_SHA384: m=HHSM_MECH_DSA; h=HHSM_HASH_SHA384; break;
    case HX509_SIGNATURE_ALGORITHM_DSA_SHA512: m=HHSM_MECH_DSA; h=HHSM_HASH_SHA512; break;
    case HX509_SIGNATURE_ALGORITHM_GOST_R3410_2012_256:
        m=HHSM_MECH_GOST_R3410_2012; h=HHSM_HASH_STREEBOG256; break;
    case HX509_SIGNATURE_ALGORITHM_GOST_R3410_2012_512:
        m=HHSM_MECH_GOST_R3410_2012; h=HHSM_HASH_STREEBOG512; break;
    case HX509_SIGNATURE_ALGORITHM_ML_DSA_44:
    case HX509_SIGNATURE_ALGORITHM_ML_DSA_65:
    case HX509_SIGNATURE_ALGORITHM_ML_DSA_87:
        m=HHSM_MECH_ML_DSA; h=HHSM_HASH_NONE; break;
    case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_128S:
    case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_128F:
    case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_192S:
    case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_192F:
    case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_256S:
    case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_256F:
    case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_128S:
    case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_128F:
    case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_192S:
    case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_192F:
    case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_256S:
    case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_256F:
        m=HHSM_MECH_SLH_DSA; h=HHSM_HASH_NONE; break;
    case HX509_SIGNATURE_ALGORITHM_HSS_LMS:
        m=HHSM_MECH_HSS; h=HHSM_HASH_NONE; break;
    default:
        return HHSM_ERR_NOT_SUPPORTED;
    }
    *mechanism=m;
    *hash=h;
    return HHSM_OK;
}

hhsm_error_t hhsm_mechanism_params_from_signature_algorithm(hx509_signature_algorithm_t algorithm,
        hhsm_mechanism_params_t *params)
{
    if(params==NULL) return HHSM_ERR_INVALID_ARGUMENT;
    hhsm_mechanism_t mechanism=HHSM_MECH_NONE;
    hhsm_hash_algorithm_t hash=HHSM_HASH_NONE;
    hhsm_error_t err=hhsm_signature_algorithm_to_mechanism(algorithm,&mechanism,&hash);
    if(err!=HHSM_OK) return err;
    hhsm_mechanism_params_init(params);
    params->mechanism=mechanism;
    params->hash=hash;
    params->mgf_hash=hash;
    if(mechanism==HHSM_MECH_RSA_PSS)
    {
        params->hash=HHSM_HASH_SHA256;
        params->mgf_hash=HHSM_HASH_SHA256;
    }
    else if(mechanism==HHSM_MECH_ECDSA)
    {
        params->curve=HHSM_CURVE_P256;
    }
    else if(mechanism==HHSM_MECH_EDDSA)
    {
        params->algorithm=(algorithm==HX509_SIGNATURE_ALGORITHM_ED448)?HHSM_EDDSA_ED448:HHSM_EDDSA_ED25519;
        params->variant=HHSM_EDDSA_VARIANT_PURE;
    }
    else if(mechanism==HHSM_MECH_GOST_R3410_2012)
    {
        params->curve=(algorithm==HX509_SIGNATURE_ALGORITHM_GOST_R3410_2012_512)?HHSM_CURVE_GC512B:HHSM_CURVE_GC256B;
    }
    else if(mechanism==HHSM_MECH_ML_DSA)
    {
        if(algorithm==HX509_SIGNATURE_ALGORITHM_ML_DSA_44) params->variant=HHSM_MLDSA_44;
        else if(algorithm==HX509_SIGNATURE_ALGORITHM_ML_DSA_65) params->variant=HHSM_MLDSA_65;
        else params->variant=HHSM_MLDSA_87;
    }
    else if(mechanism==HHSM_MECH_SLH_DSA)
    {
        switch(algorithm)
        {
        case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_128S: params->variant=HHSM_SLHDSA_SHA2_128S; break;
        case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_128F: params->variant=HHSM_SLHDSA_SHA2_128F; break;
        case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_192S: params->variant=HHSM_SLHDSA_SHA2_192S; break;
        case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_192F: params->variant=HHSM_SLHDSA_SHA2_192F; break;
        case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_256S: params->variant=HHSM_SLHDSA_SHA2_256S; break;
        case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_256F: params->variant=HHSM_SLHDSA_SHA2_256F; break;
        case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_128S: params->variant=HHSM_SLHDSA_SHAKE_128S; break;
        case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_128F: params->variant=HHSM_SLHDSA_SHAKE_128F; break;
        case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_192S: params->variant=HHSM_SLHDSA_SHAKE_192S; break;
        case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_192F: params->variant=HHSM_SLHDSA_SHAKE_192F; break;
        case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_256S: params->variant=HHSM_SLHDSA_SHAKE_256S; break;
        case HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_256F: params->variant=HHSM_SLHDSA_SHAKE_256F; break;
        default: break;
        }
    }
    return HHSM_OK;
}

hhsm_error_t hhsm_mechanism_to_signature_algorithm(const hhsm_mechanism_params_t *params,
        hx509_signature_algorithm_t *algorithm)
{
    if((params==NULL)||(algorithm==NULL)) return HHSM_ERR_INVALID_ARGUMENT;
    hhsm_hash_algorithm_t hash=params->hash;
    if(hash==HHSM_HASH_NONE)
    {
        switch(params->mechanism)
        {
        case HHSM_MECH_ECDSA: hash=HHSM_HASH_SHA256; break;
        case HHSM_MECH_DSA: hash=HHSM_HASH_SHA256; break;
        case HHSM_MECH_RSA_PKCS1_V15: hash=HHSM_HASH_SHA256; break;
        default: break;
        }
    }
    hx509_signature_algorithm_t out=HX509_SIGNATURE_ALGORITHM_UNKNOWN;
    switch(params->mechanism)
    {
    case HHSM_MECH_RSA_PKCS1_V15:
        switch(hash)
        {
        case HHSM_HASH_MD5: out=HX509_SIGNATURE_ALGORITHM_RSA_MD5; break;
        case HHSM_HASH_SHA1: out=HX509_SIGNATURE_ALGORITHM_RSA_SHA1; break;
        case HHSM_HASH_SHA224: out=HX509_SIGNATURE_ALGORITHM_RSA_SHA224; break;
        case HHSM_HASH_SHA256: out=HX509_SIGNATURE_ALGORITHM_RSA_SHA256; break;
        case HHSM_HASH_SHA384: out=HX509_SIGNATURE_ALGORITHM_RSA_SHA384; break;
        case HHSM_HASH_SHA512: out=HX509_SIGNATURE_ALGORITHM_RSA_SHA512; break;
        case HHSM_HASH_SHA512_224: out=HX509_SIGNATURE_ALGORITHM_RSA_SHA512_224; break;
        case HHSM_HASH_SHA512_256: out=HX509_SIGNATURE_ALGORITHM_RSA_SHA512_256; break;
        case HHSM_HASH_SHA3_224: out=HX509_SIGNATURE_ALGORITHM_RSA_SHA3_224; break;
        case HHSM_HASH_SHA3_256: out=HX509_SIGNATURE_ALGORITHM_RSA_SHA3_256; break;
        case HHSM_HASH_SHA3_384: out=HX509_SIGNATURE_ALGORITHM_RSA_SHA3_384; break;
        case HHSM_HASH_SHA3_512: out=HX509_SIGNATURE_ALGORITHM_RSA_SHA3_512; break;
        case HHSM_HASH_SM3: out=HX509_SIGNATURE_ALGORITHM_RSA_SM3; break;
        default: break;
        }
        break;
    case HHSM_MECH_RSA_PSS: out=HX509_SIGNATURE_ALGORITHM_RSA_PSS; break;
    case HHSM_MECH_ECDSA:
        switch(hash)
        {
        case HHSM_HASH_SHA1: out=HX509_SIGNATURE_ALGORITHM_ECDSA_SHA1; break;
        case HHSM_HASH_SHA224: out=HX509_SIGNATURE_ALGORITHM_ECDSA_SHA224; break;
        case HHSM_HASH_SHA256: out=HX509_SIGNATURE_ALGORITHM_ECDSA_SHA256; break;
        case HHSM_HASH_SHA384: out=HX509_SIGNATURE_ALGORITHM_ECDSA_SHA384; break;
        case HHSM_HASH_SHA512: out=HX509_SIGNATURE_ALGORITHM_ECDSA_SHA512; break;
        case HHSM_HASH_SHA3_224: out=HX509_SIGNATURE_ALGORITHM_ECDSA_SHA3_224; break;
        case HHSM_HASH_SHA3_256: out=HX509_SIGNATURE_ALGORITHM_ECDSA_SHA3_256; break;
        case HHSM_HASH_SHA3_384: out=HX509_SIGNATURE_ALGORITHM_ECDSA_SHA3_384; break;
        case HHSM_HASH_SHA3_512: out=HX509_SIGNATURE_ALGORITHM_ECDSA_SHA3_512; break;
        default: break;
        }
        break;
    case HHSM_MECH_EDDSA:
        out=(params->algorithm==HHSM_EDDSA_ED448)?HX509_SIGNATURE_ALGORITHM_ED448:HX509_SIGNATURE_ALGORITHM_ED25519;
        break;
    case HHSM_MECH_SM2: out=HX509_SIGNATURE_ALGORITHM_SM2_SM3; break;
    case HHSM_MECH_DSA:
        switch(hash)
        {
        case HHSM_HASH_SHA1: out=HX509_SIGNATURE_ALGORITHM_DSA_SHA1; break;
        case HHSM_HASH_SHA224: out=HX509_SIGNATURE_ALGORITHM_DSA_SHA224; break;
        case HHSM_HASH_SHA256: out=HX509_SIGNATURE_ALGORITHM_DSA_SHA256; break;
        case HHSM_HASH_SHA384: out=HX509_SIGNATURE_ALGORITHM_DSA_SHA384; break;
        case HHSM_HASH_SHA512: out=HX509_SIGNATURE_ALGORITHM_DSA_SHA512; break;
        default: break;
        }
        break;
    case HHSM_MECH_GOST_R3410_2012:
        if((params->curve>=HHSM_CURVE_GC512A)||(hash==HHSM_HASH_STREEBOG512))
        {
            out=HX509_SIGNATURE_ALGORITHM_GOST_R3410_2012_512;
        }
        else
        {
            out=HX509_SIGNATURE_ALGORITHM_GOST_R3410_2012_256;
        }
        break;
    case HHSM_MECH_ML_DSA:
        if(params->variant==HHSM_MLDSA_44) out=HX509_SIGNATURE_ALGORITHM_ML_DSA_44;
        else if(params->variant==HHSM_MLDSA_65) out=HX509_SIGNATURE_ALGORITHM_ML_DSA_65;
        else if(params->variant==HHSM_MLDSA_87) out=HX509_SIGNATURE_ALGORITHM_ML_DSA_87;
        else out=HX509_SIGNATURE_ALGORITHM_ML_DSA_65;
        break;
    case HHSM_MECH_SLH_DSA:
        switch(params->variant)
        {
        case HHSM_SLHDSA_SHA2_128S: out=HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_128S; break;
        case HHSM_SLHDSA_SHA2_128F: out=HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_128F; break;
        case HHSM_SLHDSA_SHA2_192S: out=HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_192S; break;
        case HHSM_SLHDSA_SHA2_192F: out=HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_192F; break;
        case HHSM_SLHDSA_SHA2_256S: out=HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_256S; break;
        case HHSM_SLHDSA_SHA2_256F: out=HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_256F; break;
        case HHSM_SLHDSA_SHAKE_128S: out=HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_128S; break;
        case HHSM_SLHDSA_SHAKE_128F: out=HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_128F; break;
        case HHSM_SLHDSA_SHAKE_192S: out=HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_192S; break;
        case HHSM_SLHDSA_SHAKE_192F: out=HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_192F; break;
        case HHSM_SLHDSA_SHAKE_256S: out=HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_256S; break;
        case HHSM_SLHDSA_SHAKE_256F: out=HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_256F; break;
        case HHSM_SLHDSA_DEFAULT: out=HX509_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_128S; break;
        default: break;
        }
        break;
    case HHSM_MECH_LMS:
    case HHSM_MECH_HSS:
        out=HX509_SIGNATURE_ALGORITHM_HSS_LMS;
        break;
    default:
        break;
    }
    if(out==HX509_SIGNATURE_ALGORITHM_UNKNOWN) return HHSM_ERR_NOT_SUPPORTED;
    *algorithm=out;
    return HHSM_OK;
}

hhsm_error_t hhsm_object_export_public_key(hhsm_object_t *object,uint8_t *output,size_t output_capacity,
        size_t *output_length)
{
    if(output_length==NULL) return HHSM_ERR_INVALID_ARGUMENT;
    *output_length=0U;
    if((output==NULL)&&(output_capacity>0U)) return HHSM_ERR_INVALID_ARGUMENT;
    hhsm_session_call_t call;
    hhsm_error_t err=hhsm_object_call_begin(object,HHSM_PERM_CRYPTO_USE,&call);
    if(err!=HHSM_OK) return err;
    hhsm_provider_t *provider=call.provider;
    if(provider->ops.object_export_public_key==NULL)
    {
        err=HHSM_ERR_NOT_SUPPORTED;
    }
    else
    {
        err=provider->ops.object_export_public_key(provider->usr,call.backend_session,call.session_id,
                object->backend_handle,output,output_capacity,output_length);
        if((err!=HHSM_OK)&&(err!=HHSM_ERR_BUFFER_TOO_SMALL))
        {
            if((output!=NULL)&&(output_capacity>0U)) hsecure_zero(output,output_capacity);
            *output_length=0U;
        }
    }
    hhsm_session_admin_end(&call);
    return err;
}

static bool hhsm_mechanism_operation_valid(const hhsm_mechanism_operation_t *operation)
{
    return (operation!=NULL)&&(operation->magic==HHSM_MECHANISM_OPERATION_MAGIC)&&(!operation->closed);
}

static hhsm_error_t hhsm_mechanism_operation_handle_error(const hhsm_mechanism_operation_t *operation)
{
    if((operation==NULL)||(operation->magic!=HHSM_MECHANISM_OPERATION_MAGIC))
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    if(operation->closed)
    {
        return hhsm_wrapper_cleanup_error(operation->cleanup_reason);
    }
    return HHSM_OK;
}

hhsm_error_t hhsm_mechanism_operation_open(hhsm_session_t *session,hhsm_object_t *key,
        const hhsm_mechanism_params_t *params,hhsm_mechanism_operation_t **out_operation)
{
    if(out_operation==NULL) return HHSM_ERR_INVALID_ARGUMENT;
    *out_operation=NULL;
    if((session==NULL)||(params==NULL)) return HHSM_ERR_INVALID_ARGUMENT;
    if(!hhsm_struct_size_ok(params->struct_size,sizeof(hhsm_mechanism_params_t)))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if((params->flags&~HHSM_PARAM_FLAG_MASK)!=0U) return HHSM_ERR_INVALID_ARGUMENT;
    if((params->mechanism==HHSM_MECH_NONE)||(params->kind==HHSM_OPERATION_KIND_NONE))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if((key!=NULL)&&(!hhsm_object_valid(key))) return HHSM_ERR_INVALID_HANDLE;
    if((key!=NULL)&&(key->session!=session)) return HHSM_ERR_INVALID_ARGUMENT;
    hhsm_session_call_t call;
    hhsm_error_t err=hhsm_session_admin_begin(session,HHSM_PERM_CRYPTO_USE,&call);
    if(err!=HHSM_OK) return err;
    if((key!=NULL)&&((key->provider!=call.provider)||(key->session_id!=call.session_id)||(key->closed)||(key->destroyed)))
    {
        hhsm_session_admin_end(&call);
        return HHSM_ERR_INVALID_HANDLE;
    }
    hhsm_provider_t *provider=call.provider;
    if(provider->ops.mechanism_operation_open==NULL)
    {
        hhsm_session_admin_end(&call);
        return HHSM_ERR_NOT_SUPPORTED;
    }
    void *backend_operation=NULL;
    uint64_t backend_handle=(key!=NULL)?key->backend_handle:0U;
    err=provider->ops.mechanism_operation_open(provider->usr,call.backend_session,call.session_id,
            backend_handle,params,&backend_operation);
    if((err==HHSM_OK)&&(backend_operation==NULL))
    {
        err=HHSM_ERR_PROVIDER_FAILURE;
    }
    if(err!=HHSM_OK)
    {
        if((backend_operation!=NULL)&&(provider->ops.mechanism_operation_abort!=NULL))
        {
            (void)provider->ops.mechanism_operation_abort(provider->usr,call.backend_session,call.session_id,backend_operation);
        }
        hhsm_session_admin_end(&call);
        return err;
    }
    hhsm_context_t *context=call.context;
    hhsm_mechanism_operation_t *operation=(hhsm_mechanism_operation_t *)context->services.alloc(sizeof(hhsm_mechanism_operation_t),context->services.mem_usr);
    if(operation==NULL)
    {
        if(provider->ops.mechanism_operation_abort!=NULL)
        {
            (void)provider->ops.mechanism_operation_abort(provider->usr,call.backend_session,call.session_id,backend_operation);
        }
        hhsm_session_admin_end(&call);
        return HHSM_ERR_NO_MEMORY;
    }
    memset(operation,0,sizeof(*operation));
    operation->magic=HHSM_MECHANISM_OPERATION_MAGIC;
    operation->context=context;
    operation->provider=provider;
    operation->session=session;
    operation->backend_session=call.backend_session;
    operation->session_id=call.session_id;
    operation->mechanism=params->mechanism;
    operation->kind=params->kind;
    operation->backend_operation=backend_operation;
    hhsm_context_lock(context);
    if((provider->magic!=HHSM_PROVIDER_MAGIC)||(!provider->registered)||provider->removing)
    {
        err=HHSM_ERR_INVALID_HANDLE;
    }
    else
    {
        operation->next=provider->mechanism_handles;
        provider->mechanism_handles=operation;
    }
    hhsm_context_unlock(context);
    if(err!=HHSM_OK)
    {
        if(backend_operation!=NULL&&provider->ops.mechanism_operation_abort!=NULL)
        {
            (void)provider->ops.mechanism_operation_abort(provider->usr,call.backend_session,call.session_id,backend_operation);
        }
        operation->magic=0U;
        hhsm_secure_zero(operation,sizeof(*operation));
        context->services.free(operation,context->services.mem_usr);
        hhsm_session_admin_end(&call);
        return err;
    }
    hhsm_session_admin_end(&call);
    *out_operation=operation;
    return HHSM_OK;
}

hhsm_error_t hhsm_mechanism_operation_update(hhsm_mechanism_operation_t *operation,
        const uint8_t *input,size_t input_length,
        uint8_t *output,size_t output_capacity,size_t *output_length)
{
    size_t local_output_length=0U;
    if(output_length==NULL) output_length=&local_output_length;
    *output_length=0U;
    hhsm_error_t op_error=hhsm_mechanism_operation_handle_error(operation);
    if((op_error!=HHSM_OK) ||
            ((input==NULL)&&(input_length>0U)) ||
            ((output==NULL)&&(output_capacity>0U)) ||
            operation->finished||(operation->backend_operation==NULL))
    {
        hhsm_fail_output(output,output_capacity,output_length);
        if(op_error!=HHSM_OK) return op_error;
        return (((input==NULL)&&(input_length>0U))||((output==NULL)&&(output_capacity>0U)))?
               HHSM_ERR_INVALID_ARGUMENT:HHSM_ERR_INVALID_STATE;
    }
    hhsm_session_call_t call;
    hhsm_error_t err=hhsm_session_admin_begin(operation->session,HHSM_PERM_CRYPTO_USE,&call);
    if(err!=HHSM_OK)
    {
        hhsm_fail_output(output,output_capacity,output_length);
        return err;
    }
    if((call.provider!=operation->provider)||(call.session_id!=operation->session_id))
    {
        hhsm_session_admin_end(&call);
        hhsm_fail_output(output,output_capacity,output_length);
        return HHSM_ERR_INVALID_HANDLE;
    }
    hhsm_provider_t *provider=call.provider;
    if(provider->ops.mechanism_operation_update==NULL)
    {
        err=HHSM_ERR_NOT_SUPPORTED;
    }
    else
    {
        err=provider->ops.mechanism_operation_update(provider->usr,call.backend_session,call.session_id,
                operation->backend_operation,input,input_length,output,output_capacity,output_length);
    }
    if(err!=HHSM_OK)
    {
        hhsm_fail_output(output,output_capacity,output_length);
    }
    hhsm_session_admin_end(&call);
    return err;
}

hhsm_error_t hhsm_mechanism_operation_final(hhsm_mechanism_operation_t *operation,
        uint8_t *output,size_t output_capacity,size_t *output_length)
{
    size_t local_output_length=0U;
    if(output_length==NULL) output_length=&local_output_length;
    *output_length=0U;
    hhsm_error_t op_error=hhsm_mechanism_operation_handle_error(operation);
    if((op_error!=HHSM_OK) ||
            ((output==NULL)&&(output_capacity>0U)) ||
            operation->finished||(operation->backend_operation==NULL))
    {
        hhsm_fail_output(output,output_capacity,output_length);
        if(op_error!=HHSM_OK) return op_error;
        return (((output==NULL)&&(output_capacity>0U))?HHSM_ERR_INVALID_ARGUMENT:HHSM_ERR_INVALID_STATE);
    }
    hhsm_session_call_t call;
    hhsm_error_t err=hhsm_session_admin_begin(operation->session,HHSM_PERM_CRYPTO_USE,&call);
    if(err!=HHSM_OK)
    {
        hhsm_fail_output(output,output_capacity,output_length);
        return err;
    }
    if((call.provider!=operation->provider)||(call.session_id!=operation->session_id))
    {
        hhsm_session_admin_end(&call);
        hhsm_fail_output(output,output_capacity,output_length);
        return HHSM_ERR_INVALID_HANDLE;
    }
    hhsm_provider_t *provider=call.provider;
    if(provider->ops.mechanism_operation_final==NULL)
    {
        err=HHSM_ERR_NOT_SUPPORTED;
    }
    else
    {
        err=provider->ops.mechanism_operation_final(provider->usr,call.backend_session,call.session_id,
                operation->backend_operation,output,output_capacity,output_length);
        if(err!=HHSM_ERR_NOT_SUPPORTED)
        {
            operation->finished=true;
            operation->backend_operation=NULL;
        }
    }
    if(err!=HHSM_OK)
    {
        hhsm_fail_output(output,output_capacity,output_length);
    }
    hhsm_session_admin_end(&call);
    return err;
}

hhsm_error_t hhsm_mechanism_operation_abort(hhsm_mechanism_operation_t *operation)
{
    if(operation==NULL) return HHSM_ERR_INVALID_HANDLE;
    if(operation->magic!=HHSM_MECHANISM_OPERATION_MAGIC) return HHSM_ERR_INVALID_HANDLE;
    if(operation->closed)
    {
        if(operation->cleanup_reason!=HHSM_WRAPPER_CLEANUP_NONE)
        {
            operation->cleanup_reason=HHSM_WRAPPER_CLEANUP_NONE;
            return HHSM_OK;
        }
        return HHSM_ERR_INVALID_HANDLE;
    }
    hhsm_error_t err=HHSM_OK;
    if((!operation->finished)&&(operation->backend_operation!=NULL))
    {
        hhsm_provider_t *provider=operation->provider;
        if(hhsm_provider_acquire(provider)==HHSM_OK)
        {
            if(provider->ops.mechanism_operation_abort!=NULL)
            {
                err=provider->ops.mechanism_operation_abort(provider->usr,operation->backend_session,
                        operation->session_id,operation->backend_operation);
            }
            hhsm_provider_release(provider);
        }
    }
    operation->backend_operation=NULL;
    operation->finished=true;
    operation->closed=true;
    return err;
}
