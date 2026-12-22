/***************************************************************
 * Name:      hhsm_pkcs11_mech.c
 * Purpose:   实现hhsm可选PKCS#11适配层机制、对象使用与包装派生
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-21
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hhsm_pkcs11_internal.h"

#if HHSM_PKCS11_ENABLE

/* ------------------------------------------------------------------------- */
/* 通用辅助                                                                   */
/* ------------------------------------------------------------------------- */

static bool hhsm_pkcs11_ck_length_le(CK_ULONG length,size_t capacity)
{
    return ((uint64_t)length)<=(uint64_t)capacity;
}

static void hhsm_pkcs11_op_release_buffers(hhsm_pkcs11_state_t *state,hhsm_pkcs11_op_t *op)
{
    if((state==NULL) || (op==NULL))
    {
        return;
    }
    if(op->input!=NULL)
    {
        hsecure_zero(op->input,op->input_capacity);
        state->services.free(op->input,state->services.mem_usr);
        op->input=NULL;
        op->input_length=0U;
        op->input_capacity=0U;
    }
    if(op->tag!=NULL)
    {
        hsecure_zero(op->tag,op->tag_length);
        state->services.free(op->tag,state->services.mem_usr);
        op->tag=NULL;
        op->tag_length=0U;
    }
    if(op->nonce!=NULL)
    {
        hsecure_zero(op->nonce,op->nonce_length);
        state->services.free(op->nonce,state->services.mem_usr);
        op->nonce=NULL;
        op->nonce_length=0U;
    }
    if(op->iv!=NULL)
    {
        hsecure_zero(op->iv,op->iv_length);
        state->services.free(op->iv,state->services.mem_usr);
        op->iv=NULL;
        op->iv_length=0U;
    }
    if(op->aad!=NULL)
    {
        hsecure_zero(op->aad,op->aad_length);
        state->services.free(op->aad,state->services.mem_usr);
        op->aad=NULL;
        op->aad_length=0U;
    }
    if(op->label!=NULL)
    {
        hsecure_zero(op->label,op->label_length);
        state->services.free(op->label,state->services.mem_usr);
        op->label=NULL;
        op->label_length=0U;
    }
    if(op->context!=NULL)
    {
        hsecure_zero(op->context,op->context_length);
        state->services.free(op->context,state->services.mem_usr);
        op->context=NULL;
        op->context_length=0U;
    }
}

static hhsm_pkcs11_op_t *hhsm_pkcs11_op_in_range(hhsm_pkcs11_state_t *state,void *operation_usr)
{
    if((state==NULL) || (operation_usr==NULL))
    {
        return NULL;
    }
    if(!hhsm_pkcs11_range_contains(state->ops,HHSM_PKCS11_MAX_MECHANISM_OPERATIONS,
            sizeof(hhsm_pkcs11_op_t),operation_usr))
    {
        return NULL;
    }
    return (hhsm_pkcs11_op_t *)operation_usr;
}

static hhsm_error_t hhsm_pkcs11_alloc_copy(hhsm_pkcs11_state_t *state,const uint8_t *src,size_t length,
        uint8_t **out_copy)
{
    if(out_copy==NULL) return HHSM_ERR_INVALID_ARGUMENT;
    *out_copy=NULL;
    if((length==0U) || (src==NULL))
    {
        return HHSM_OK;
    }
    uint8_t *copy=(uint8_t *)state->services.alloc(length,state->services.mem_usr);
    if(copy==NULL)
    {
        return HHSM_ERR_NO_MEMORY;
    }
    memcpy(copy,src,length);
    *out_copy=copy;
    return HHSM_OK;
}

static hhsm_error_t hhsm_pkcs11_op_copy_params(hhsm_pkcs11_state_t *state,hhsm_pkcs11_op_t *op,
        const hhsm_mechanism_params_t *params)
{
    if((state==NULL) || (op==NULL) || (params==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    op->saved_params=*params;
    hhsm_mechanism_params_t *saved=&op->saved_params;
    hhsm_error_t err=HHSM_OK;
    saved->nonce=NULL;
    if(err==HHSM_OK) err=hhsm_pkcs11_alloc_copy(state,params->nonce,params->nonce_length,&op->nonce);
    if(err==HHSM_OK) { op->nonce_length=params->nonce_length; saved->nonce=op->nonce; saved->nonce_length=op->nonce_length; }
    saved->iv=NULL;
    if(err==HHSM_OK) err=hhsm_pkcs11_alloc_copy(state,params->iv,params->iv_length,&op->iv);
    if(err==HHSM_OK) { op->iv_length=params->iv_length; saved->iv=op->iv; saved->iv_length=op->iv_length; }
    saved->aad=NULL;
    if(err==HHSM_OK) err=hhsm_pkcs11_alloc_copy(state,params->aad,params->aad_length,&op->aad);
    if(err==HHSM_OK) { op->aad_length=params->aad_length; saved->aad=op->aad; saved->aad_length=op->aad_length; }
    saved->tag=NULL;
    if(err==HHSM_OK) err=hhsm_pkcs11_alloc_copy(state,params->tag,params->tag_length,&op->tag);
    if(err==HHSM_OK) { op->tag_length=params->tag_length; saved->tag=op->tag; saved->tag_length=op->tag_length; }
    saved->label=NULL;
    if(err==HHSM_OK) err=hhsm_pkcs11_alloc_copy(state,params->label,params->label_length,&op->label);
    if(err==HHSM_OK) { op->label_length=params->label_length; saved->label=op->label; saved->label_length=op->label_length; }
    saved->context=NULL;
    if(err==HHSM_OK) err=hhsm_pkcs11_alloc_copy(state,params->context,params->context_length,&op->context);
    if(err==HHSM_OK) { op->context_length=params->context_length; saved->context=op->context; saved->context_length=op->context_length; }
    /* 其余缓冲字段（salt/info/custom等）在缓冲模式机制中不参与运算，清零避免悬空。 */
    saved->salt=NULL; saved->salt_length=0U;
    saved->info=NULL; saved->info_length=0U;
    saved->custom=NULL; saved->custom_length=0U;
    saved->id=NULL; saved->id_length=0U;
    saved->secret=NULL; saved->secret_length=0U;
    saved->ad=NULL; saved->ad_length=0U;
    saved->nonce2=NULL; saved->nonce2_length=0U;
    saved->info2=NULL; saved->info2_length=0U;
    saved->info3=NULL; saved->info3_length=0U;
    saved->spii=NULL; saved->spii_length=0U;
    saved->spir=NULL; saved->spir_length=0U;
    saved->dh_p=NULL; saved->dh_p_length=0U;
    saved->dh_g=NULL; saved->dh_g_length=0U;
    saved->dh_q=NULL; saved->dh_q_length=0U;
    saved->ukm=NULL; saved->ukm_length=0U;
    saved->seed=NULL; saved->seed_length=0U;
    saved->randomizer=NULL; saved->randomizer_length=0U;
    saved->mu=NULL; saved->mu_length=0U;
    saved->pss_salt=NULL; saved->pss_salt_length=0U;
    if(err!=HHSM_OK)
    {
        hhsm_pkcs11_op_release_buffers(state,op);
    }
    return err;
}

static bool hhsm_pkcs11_get_nonce(const hhsm_mechanism_params_t *params,const uint8_t **data,size_t *length)
{
    if((params==NULL) || (data==NULL) || (length==NULL)) return false;
    if((params->nonce!=NULL) && (params->nonce_length>0U))
    {
        *data=params->nonce;
        *length=params->nonce_length;
        return true;
    }
    if((params->iv!=NULL) && (params->iv_length>0U))
    {
        *data=params->iv;
        *length=params->iv_length;
        return true;
    }
    *data=NULL;
    *length=0U;
    return false;
}

static size_t hhsm_pkcs11_hash_length(hhsm_hash_algorithm_t hash)
{
    switch(hash)
    {
    case HHSM_HASH_MD5: return 16U;
    case HHSM_HASH_SHA1: return 20U;
    case HHSM_HASH_SHA224: return 28U;
    case HHSM_HASH_SHA256: return 32U;
    case HHSM_HASH_SHA384: return 48U;
    case HHSM_HASH_SHA512: return 64U;
    case HHSM_HASH_SHA3_224: return 28U;
    case HHSM_HASH_SHA3_256: return 32U;
    case HHSM_HASH_SHA3_384: return 48U;
    case HHSM_HASH_SHA3_512: return 64U;
    case HHSM_HASH_SM3: return 32U;
    default: return 0U;
    }
}

static bool hhsm_pkcs11_mgf_value(hhsm_hash_algorithm_t hash,CK_MECHANISM_TYPE *out_mgf)
{
    if(out_mgf==NULL) return false;
    switch(hash)
    {
    case HHSM_HASH_SHA1: *out_mgf=CKG_MGF1_SHA1; return true;
    case HHSM_HASH_SHA224: *out_mgf=CKG_MGF1_SHA224; return true;
    case HHSM_HASH_SHA256: *out_mgf=CKG_MGF1_SHA256; return true;
    case HHSM_HASH_SHA384: *out_mgf=CKG_MGF1_SHA384; return true;
    case HHSM_HASH_SHA512: *out_mgf=CKG_MGF1_SHA512; return true;
    default: return false;
    }
}

static bool hhsm_pkcs11_rsa_pkcs1_sign_ckm(hhsm_hash_algorithm_t hash,CK_MECHANISM_TYPE *out_mech)
{
    if(out_mech==NULL) return false;
    switch(hash)
    {
    case HHSM_HASH_MD5: *out_mech=CKM_MD5_RSA_PKCS; return true;
    case HHSM_HASH_SHA1: *out_mech=CKM_SHA1_RSA_PKCS; return true;
    case HHSM_HASH_SHA224: *out_mech=CKM_SHA224_RSA_PKCS; return true;
    case HHSM_HASH_SHA256: *out_mech=CKM_SHA256_RSA_PKCS; return true;
    case HHSM_HASH_SHA384: *out_mech=CKM_SHA384_RSA_PKCS; return true;
    case HHSM_HASH_SHA512: *out_mech=CKM_SHA512_RSA_PKCS; return true;
    default: return false;
    }
}

static bool hhsm_pkcs11_rsa_pss_ckm(hhsm_hash_algorithm_t hash,CK_MECHANISM_TYPE *out_mech)
{
    if(out_mech==NULL) return false;
    switch(hash)
    {
    case HHSM_HASH_SHA1: *out_mech=CKM_SHA1_RSA_PKCS_PSS; return true;
    case HHSM_HASH_SHA224: *out_mech=CKM_SHA224_RSA_PKCS_PSS; return true;
    case HHSM_HASH_SHA256: *out_mech=CKM_SHA256_RSA_PKCS_PSS; return true;
    case HHSM_HASH_SHA384: *out_mech=CKM_SHA384_RSA_PKCS_PSS; return true;
    case HHSM_HASH_SHA512: *out_mech=CKM_SHA512_RSA_PKCS_PSS; return true;
    default: return false;
    }
}

static bool hhsm_pkcs11_cipher_streaming(hhsm_mechanism_t mechanism)
{
    switch(mechanism)
    {
    case HHSM_MECH_AES_ECB: case HHSM_MECH_AES_CBC: case HHSM_MECH_AES_CTR:
    case HHSM_MECH_DES_ECB: case HHSM_MECH_DES_CBC:
    case HHSM_MECH_DES3_ECB: case HHSM_MECH_DES3_CBC:
    case HHSM_MECH_ARIA_ECB: case HHSM_MECH_ARIA_CBC:
    case HHSM_MECH_CAMELLIA_ECB: case HHSM_MECH_CAMELLIA_CBC:
    case HHSM_MECH_SM4_ECB: case HHSM_MECH_SM4_CBC:
    case HHSM_MECH_SEED_ECB: case HHSM_MECH_SEED_CBC:
    case HHSM_MECH_BLOWFISH_CBC: case HHSM_MECH_TWOFISH_CBC:
        return true;
    default:
        return false;
    }
}

static bool hhsm_pkcs11_is_aead(hhsm_mechanism_t mechanism)
{
    switch(mechanism)
    {
    case HHSM_MECH_AES_GCM: case HHSM_MECH_AES_CCM: case HHSM_MECH_AES_OCB:
    case HHSM_MECH_CHACHA20_POLY1305:
    case HHSM_MECH_ARIA_GCM: case HHSM_MECH_CAMELLIA_GCM: case HHSM_MECH_SM4_GCM:
        return true;
    default:
        return false;
    }
}

typedef struct hhsm_pkcs11_mech_holder
{
    CK_MECHANISM mech;
    CK_GCM_PARAMS gcm;
    CK_CCM_PARAMS ccm;
    CK_AES_CTR_PARAMS ctr;
    CK_RSA_PKCS_PSS_PARAMS pss;
    CK_RSA_PKCS_OAEP_PARAMS oaep;
    CK_EDDSA_PARAMS eddsa;
    CK_ECDH1_DERIVE_PARAMS ecdh;
    CK_HKDF_PARAMS hkdf;
    CK_SIGN_ADDITIONAL_CONTEXT addctx;
    CK_MECHANISM_TYPE hash_ckm;
    uint8_t iv_storage[16];
} hhsm_pkcs11_mech_holder_t;

static hhsm_error_t hhsm_pkcs11_prepare_mechanism(const hhsm_pkcs11_state_t *state,
        const hhsm_pkcs11_object_t *object,
        const hhsm_mechanism_params_t *params,size_t data_length,hhsm_pkcs11_mech_holder_t *holder)
{
    if((params==NULL) || (holder==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    memset(holder,0,sizeof(*holder));
    CK_MECHANISM_TYPE ckm=0U;
    hhsm_mechanism_t mechanism=params->mechanism;
    hhsm_operation_kind_t kind=params->kind;
    if(hhsm_pkcs11_digest_to_ckm(mechanism,&ckm))
    {
        holder->mech.mechanism=ckm;
        return HHSM_OK;
    }
    if(hhsm_pkcs11_mac_to_ckm(mechanism,&ckm))
    {
        holder->mech.mechanism=ckm;
        if(mechanism==HHSM_MECH_GMAC_AES)
        {
            const uint8_t *nonce=NULL;
            size_t nonce_length=0U;
            if(!hhsm_pkcs11_get_nonce(params,&nonce,&nonce_length) || (nonce_length!=12U))
            {
                return HHSM_ERR_INVALID_ARGUMENT;
            }
            holder->gcm.pIv=(CK_BYTE_PTR)(uintptr_t)nonce;
            holder->gcm.ulIvLen=(CK_ULONG)nonce_length;
            holder->gcm.ulIvBits=(CK_ULONG)(nonce_length*8U);
            holder->gcm.pAAD=NULL;
            holder->gcm.ulAADLen=0U;
            holder->gcm.ulTagBits=128U;
            holder->mech.pParameter=&holder->gcm;
            holder->mech.ulParameterLen=(CK_ULONG)sizeof(holder->gcm);
        }
        return HHSM_OK;
    }
    if(hhsm_pkcs11_cipher_to_ckm(mechanism,&ckm))
    {
        holder->mech.mechanism=ckm;
        if((mechanism==HHSM_MECH_AES_GCM) || (mechanism==HHSM_MECH_AES_OCB) ||
                (mechanism==HHSM_MECH_CHACHA20_POLY1305) ||
                (mechanism==HHSM_MECH_ARIA_GCM) ||
                (mechanism==HHSM_MECH_CAMELLIA_GCM) || (mechanism==HHSM_MECH_SM4_GCM))
        {
            const uint8_t *nonce=NULL;
            size_t nonce_length=0U;
            if(!hhsm_pkcs11_get_nonce(params,&nonce,&nonce_length) || (nonce_length==0U))
            {
                return HHSM_ERR_INVALID_ARGUMENT;
            }
            size_t tag_size=(params->tag_size!=0U)?params->tag_size:16U;
            if((tag_size!=16U) && (mechanism==HHSM_MECH_AES_GCM || mechanism==HHSM_MECH_AES_OCB ||
                    mechanism==HHSM_MECH_CHACHA20_POLY1305 ||
                    mechanism==HHSM_MECH_ARIA_GCM ||
                    mechanism==HHSM_MECH_CAMELLIA_GCM || mechanism==HHSM_MECH_SM4_GCM) && (params->tag_size!=0U))
            {
                return HHSM_ERR_INVALID_ARGUMENT;
            }
            if((kind==HHSM_OPERATION_KIND_DECRYPT) && (params->tag_length>0U))
            {
                tag_size=params->tag_length;
            }
            holder->gcm.pIv=(CK_BYTE_PTR)(uintptr_t)nonce;
            holder->gcm.ulIvLen=(CK_ULONG)nonce_length;
            holder->gcm.ulIvBits=(CK_ULONG)(nonce_length*8U);
            holder->gcm.pAAD=(CK_BYTE_PTR)(uintptr_t)params->aad;
            holder->gcm.ulAADLen=(CK_ULONG)params->aad_length;
            holder->gcm.ulTagBits=(CK_ULONG)(tag_size*8U);
            holder->mech.pParameter=&holder->gcm;
            holder->mech.ulParameterLen=(CK_ULONG)sizeof(holder->gcm);
            return HHSM_OK;
        }
        if(mechanism==HHSM_MECH_AES_CCM)
        {
            const uint8_t *nonce=NULL;
            size_t nonce_length=0U;
            if(!hhsm_pkcs11_get_nonce(params,&nonce,&nonce_length) || (nonce_length<7U) || (nonce_length>13U))
            {
                return HHSM_ERR_INVALID_ARGUMENT;
            }
            size_t tag_size=(params->tag_size!=0U)?params->tag_size:16U;
            if((kind==HHSM_OPERATION_KIND_DECRYPT) && (params->tag_length>0U))
            {
                tag_size=params->tag_length;
            }
            if((tag_size<4U) || (tag_size>16U) || ((tag_size&1U)!=0U))
            {
                return HHSM_ERR_INVALID_ARGUMENT;
            }
            holder->ccm.ulDataLen=(CK_ULONG)data_length;
            holder->ccm.pNonce=(CK_BYTE_PTR)(uintptr_t)nonce;
            holder->ccm.ulNonceLen=(CK_ULONG)nonce_length;
            holder->ccm.pAAD=(CK_BYTE_PTR)(uintptr_t)params->aad;
            holder->ccm.ulAADLen=(CK_ULONG)params->aad_length;
            holder->ccm.ulMacLen=(CK_ULONG)tag_size;
            holder->mech.pParameter=&holder->ccm;
            holder->mech.ulParameterLen=(CK_ULONG)sizeof(holder->ccm);
            return HHSM_OK;
        }
        if(mechanism==HHSM_MECH_AES_CTR)
        {
            const uint8_t *iv=NULL;
            size_t iv_length=0U;
            if(!hhsm_pkcs11_get_nonce(params,&iv,&iv_length) || (iv_length!=16U))
            {
                return HHSM_ERR_INVALID_ARGUMENT;
            }
            holder->ctr.ulCounterBits=128U;
            memcpy(holder->ctr.cb,iv,16U);
            holder->mech.pParameter=&holder->ctr;
            holder->mech.ulParameterLen=(CK_ULONG)sizeof(holder->ctr);
            return HHSM_OK;
        }
        if((mechanism==HHSM_MECH_AES_CBC) || (mechanism==HHSM_MECH_AES_CTS) ||
                (mechanism==HHSM_MECH_DES_CBC) || (mechanism==HHSM_MECH_DES3_CBC) ||
                (mechanism==HHSM_MECH_ARIA_CBC) || (mechanism==HHSM_MECH_CAMELLIA_CBC) ||
                (mechanism==HHSM_MECH_SM4_CBC) || (mechanism==HHSM_MECH_SEED_CBC) ||
                (mechanism==HHSM_MECH_BLOWFISH_CBC) || (mechanism==HHSM_MECH_TWOFISH_CBC))
        {
            const uint8_t *iv=NULL;
            size_t iv_length=0U;
            if(!hhsm_pkcs11_get_nonce(params,&iv,&iv_length) || (iv_length==0U) || (iv_length>sizeof(holder->iv_storage)))
            {
                return HHSM_ERR_INVALID_ARGUMENT;
            }
            memcpy(holder->iv_storage,iv,iv_length);
            holder->mech.pParameter=holder->iv_storage;
            holder->mech.ulParameterLen=(CK_ULONG)iv_length;
        }
        return HHSM_OK;
    }
    if(mechanism==HHSM_MECH_RSA_PKCS1_V15)
    {
        if((kind==HHSM_OPERATION_KIND_SIGN) || (kind==HHSM_OPERATION_KIND_VERIFY))
        {
            hhsm_hash_algorithm_t hash=(params->hash!=HHSM_HASH_NONE)?params->hash:HHSM_HASH_SHA256;
            if(!hhsm_pkcs11_rsa_pkcs1_sign_ckm(hash,&ckm))
            {
                return HHSM_ERR_NOT_SUPPORTED;
            }
            holder->mech.mechanism=ckm;
        }
        else if((kind==HHSM_OPERATION_KIND_ENCRYPT) || (kind==HHSM_OPERATION_KIND_DECRYPT))
        {
            holder->mech.mechanism=CKM_RSA_PKCS;
        }
        else
        {
            return HHSM_ERR_NOT_SUPPORTED;
        }
        return HHSM_OK;
    }
    if(mechanism==HHSM_MECH_RSA_PSS)
    {
        if((kind!=HHSM_OPERATION_KIND_SIGN) && (kind!=HHSM_OPERATION_KIND_VERIFY))
        {
            return HHSM_ERR_NOT_SUPPORTED;
        }
        if((params->pss_salt!=NULL) || ((params->flags&HHSM_PARAM_FLAG_DETERMINISTIC)!=0U))
        {
            return HHSM_ERR_NOT_SUPPORTED;
        }
        hhsm_hash_algorithm_t hash=(params->hash!=HHSM_HASH_NONE)?params->hash:HHSM_HASH_SHA256;
        hhsm_hash_algorithm_t mgf_hash=(params->mgf_hash!=HHSM_HASH_NONE)?params->mgf_hash:hash;
        CK_MECHANISM_TYPE hash_ckm=0U,mgf_ckm=0U;
        if(!hhsm_pkcs11_hash_to_ckm(hash,&hash_ckm) ||
                !hhsm_pkcs11_rsa_pss_ckm(hash,&ckm) ||
                !hhsm_pkcs11_mgf_value(mgf_hash,&mgf_ckm))
        {
            return HHSM_ERR_NOT_SUPPORTED;
        }
        size_t hash_length=hhsm_pkcs11_hash_length(hash);
        size_t salt_length=hash_length;
        if((params->flags&HHSM_PARAM_FLAG_PSS_EXPLICIT_SALT)!=0U)
        {
            salt_length=params->pss_salt_length;
        }
        if(salt_length>4096U)
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        holder->pss.hashAlg=hash_ckm;
        holder->pss.mgf=mgf_ckm;
        holder->pss.sLen=(CK_ULONG)salt_length;
        holder->mech.mechanism=ckm;
        holder->mech.pParameter=&holder->pss;
        holder->mech.ulParameterLen=(CK_ULONG)sizeof(holder->pss);
        return HHSM_OK;
    }
    if(mechanism==HHSM_MECH_RSA_OAEP)
    {
        if((kind!=HHSM_OPERATION_KIND_ENCRYPT) && (kind!=HHSM_OPERATION_KIND_DECRYPT))
        {
            return HHSM_ERR_NOT_SUPPORTED;
        }
        hhsm_hash_algorithm_t hash=(params->hash!=HHSM_HASH_NONE)?params->hash:HHSM_HASH_SHA256;
        hhsm_hash_algorithm_t mgf_hash=(params->mgf_hash!=HHSM_HASH_NONE)?params->mgf_hash:hash;
        CK_MECHANISM_TYPE hash_ckm=0U,mgf_ckm=0U;
        if(!hhsm_pkcs11_hash_to_ckm(hash,&hash_ckm) || !hhsm_pkcs11_mgf_value(mgf_hash,&mgf_ckm))
        {
            return HHSM_ERR_NOT_SUPPORTED;
        }
        holder->oaep.hashAlg=hash_ckm;
        holder->oaep.mgf=mgf_ckm;
        holder->oaep.source=CKZ_DATA_SPECIFIED;
        holder->oaep.pSourceData=(CK_VOID_PTR)(uintptr_t)params->label;
        holder->oaep.ulSourceDataLen=(CK_ULONG)params->label_length;
        holder->mech.mechanism=CKM_RSA_PKCS_OAEP;
        holder->mech.pParameter=&holder->oaep;
        holder->mech.ulParameterLen=(CK_ULONG)sizeof(holder->oaep);
        return HHSM_OK;
    }
    if(mechanism==HHSM_MECH_ECDSA)
    {
        if((kind!=HHSM_OPERATION_KIND_SIGN) && (kind!=HHSM_OPERATION_KIND_VERIFY))
        {
            return HHSM_ERR_NOT_SUPPORTED;
        }
        holder->mech.mechanism=CKM_ECDSA;
        return HHSM_OK;
    }
    if(mechanism==HHSM_MECH_EDDSA)
    {
        if((kind!=HHSM_OPERATION_KIND_SIGN) && (kind!=HHSM_OPERATION_KIND_VERIFY))
        {
            return HHSM_ERR_NOT_SUPPORTED;
        }
        holder->mech.mechanism=CKM_EDDSA;
        if((params->variant==HHSM_EDDSA_VARIANT_PH) || (params->variant==HHSM_EDDSA_VARIANT_CTX) ||
                (params->context_length>0U))
        {
            holder->eddsa.phFlag=(params->variant==HHSM_EDDSA_VARIANT_PH)?CK_TRUE:CK_FALSE;
            holder->eddsa.ulContextDataLen=(CK_ULONG)params->context_length;
            holder->eddsa.pContextData=(CK_BYTE_PTR)(uintptr_t)params->context;
            holder->mech.pParameter=&holder->eddsa;
            holder->mech.ulParameterLen=(CK_ULONG)sizeof(holder->eddsa);
        }
        return HHSM_OK;
    }
    hhsm_pkcs11_mech_binding_t binding;
    if(hhsm_pkcs11_mechanism_binding(state,mechanism,&binding) &&
            ((binding.flags&HHSM_PKCS11_MECH_BINDING_FLAG_SIGN)!=0U) &&
            ((kind==HHSM_OPERATION_KIND_SIGN)||(kind==HHSM_OPERATION_KIND_VERIFY)))
    {
        if(binding.operation_mechanism==0U)
        {
            return HHSM_ERR_NOT_SUPPORTED;
        }
        if(((params->mode==HHSM_SIGNATURE_MODE_PREHASH) ||
                (params->mode==HHSM_SIGNATURE_MODE_EXTERNAL_MU) ||
                (params->mu_length>0U)) &&
                (mechanism==HHSM_MECH_ML_DSA || mechanism==HHSM_MECH_SLH_DSA ||
                 mechanism==HHSM_MECH_FALCON))
        {
            return HHSM_ERR_NOT_SUPPORTED;
        }
        if((mechanism==HHSM_MECH_FALCON) &&
                (((params->flags&HHSM_PARAM_FLAG_DETERMINISTIC)!=0U) ||
                 (params->randomizer!=NULL) || (params->randomizer_length>0U) ||
                 (params->context_length>0U)))
        {
            return HHSM_ERR_NOT_SUPPORTED;
        }
        holder->mech.mechanism=binding.operation_mechanism;
        if(params->context_length>0U)
        {
            holder->addctx.hedgeVariant=0U;
            holder->addctx.pContext=(CK_BYTE_PTR)(uintptr_t)params->context;
            holder->addctx.ulContextLen=(CK_ULONG)params->context_length;
            holder->mech.pParameter=&holder->addctx;
            holder->mech.ulParameterLen=(CK_ULONG)sizeof(holder->addctx);
        }
        return HHSM_OK;
    }
    if(mechanism==HHSM_MECH_RANDOM)
    {
        return HHSM_OK;
    }
    if(mechanism==HHSM_MECH_DH)
    {
        return HHSM_ERR_NOT_SUPPORTED;
    }
    (void)object;
    return HHSM_ERR_NOT_SUPPORTED;
}

static hhsm_error_t hhsm_pkcs11_mech_get_attr(hhsm_pkcs11_state_t *state,CK_SESSION_HANDLE ck_session,
        CK_OBJECT_HANDLE ck_object,CK_ATTRIBUTE_TYPE type,void *value,size_t capacity,size_t *length)
{
    if((state==NULL) || (length==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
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
        return hhsm_pkcs11_map_rv(rv);
    }
    if(attr.ulValueLen==CK_UNAVAILABLE_INFORMATION)
    {
        *length=0U;
        return HHSM_ERR_NOT_SUPPORTED;
    }
    *length=(size_t)attr.ulValueLen;
    if((value!=NULL) && (capacity<*length))
    {
        return HHSM_ERR_BUFFER_TOO_SMALL;
    }
    return HHSM_OK;
}

static hhsm_error_t hhsm_pkcs11_object_curve(hhsm_pkcs11_state_t *state,CK_SESSION_HANDLE ck_session,
        CK_OBJECT_HANDLE ck_object,hhsm_curve_t *out_curve)
{
    if((state==NULL) || (out_curve==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    uint8_t ec_params[64];
    memset(ec_params,0,sizeof(ec_params));
    size_t ec_params_length=0U;
    hhsm_error_t err=hhsm_pkcs11_mech_get_attr(state,ck_session,ck_object,CKA_EC_PARAMS,
            ec_params,sizeof(ec_params),&ec_params_length);
    if(err!=HHSM_OK)
    {
        return err;
    }
    hhsm_curve_t curve=hhsm_pkcs11_oid_to_curve(ec_params,ec_params_length);
    if(curve==HHSM_CURVE_NONE)
    {
        return HHSM_ERR_NOT_SUPPORTED;
    }
    *out_curve=curve;
    return HHSM_OK;
}

static hhsm_error_t hhsm_pkcs11_digest_message(hhsm_pkcs11_state_t *state,CK_SESSION_HANDLE ck_session,
        hhsm_hash_algorithm_t hash,const uint8_t *input,size_t input_length,
        uint8_t *digest,size_t capacity,size_t *digest_length)
{
    if((state==NULL) || (digest==NULL) || (digest_length==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if((input==NULL) && (input_length>0U)) return HHSM_ERR_INVALID_ARGUMENT;
    CK_MECHANISM_TYPE ckm=0U;
    if(!hhsm_pkcs11_hash_to_ckm(hash,&ckm))
    {
        return HHSM_ERR_NOT_SUPPORTED;
    }
    CK_MECHANISM mech;
    memset(&mech,0,sizeof(mech));
    mech.mechanism=ckm;
    CK_RV rv=state->fn->C_DigestInit(ck_session,&mech);
    if(rv!=CKR_OK)
    {
        return hhsm_pkcs11_map_rv(rv);
    }
    CK_ULONG len=(CK_ULONG)capacity;
    rv=state->fn->C_Digest(ck_session,(CK_BYTE_PTR)(uintptr_t)input,(CK_ULONG)input_length,digest,&len);
    if(rv!=CKR_OK)
    {
        return hhsm_pkcs11_map_rv(rv);
    }
    if(!hhsm_pkcs11_ck_length_le(len,capacity))
    {
        return HHSM_ERR_PROVIDER_FAILURE;
    }
    *digest_length=(size_t)len;
    return HHSM_OK;
}

/* ECDSA raw r||s与DER编解码。 */
static bool hhsm_pkcs11_ecc_sig_to_der(const uint8_t *raw,size_t raw_length,uint8_t *output,
        size_t capacity,size_t *output_length)
{
    if((raw==NULL) || (output==NULL) || (output_length==NULL) || (raw_length==0U) || ((raw_length&1U)!=0U))
    {
        return false;
    }
    size_t half=raw_length/2U;
    uint8_t r_der[136],s_der[136];
    if(half>132U) return false;
    size_t r_len=half,s_len=half;
    const uint8_t *r=raw;
    const uint8_t *s=raw+half;
    while((r_len>1U) && (r[0]==0U)) { r++; r_len--; }
    while((s_len>1U) && (s[0]==0U)) { s++; s_len--; }
    size_t r_out=0U,s_out=0U;
    r_der[r_out++]=0x02U;
    size_t r_payload=r_len;
    size_t r_header=2U;
    if((r[0]&0x80U)!=0U) r_payload++;
    if(r_payload>=128U) return false;
    r_der[r_out++]=(uint8_t)r_payload;
    if((r[0]&0x80U)!=0U) r_der[r_out++]=0x00U;
    memcpy(r_der+r_out,r,r_len);
    r_out+=r_len;
    s_der[s_out++]=0x02U;
    size_t s_payload=s_len;
    if((s[0]&0x80U)!=0U) s_payload++;
    if(s_payload>=128U) return false;
    s_der[s_out++]=(uint8_t)s_payload;
    if((s[0]&0x80U)!=0U) s_der[s_out++]=0x00U;
    memcpy(s_der+s_out,s,s_len);
    s_out+=s_len;
    size_t content=r_out+s_out;
    if(content>=128U) return false;
    if(capacity<(2U+content)) return false;
    output[0]=0x30U;
    output[1]=(uint8_t)content;
    memcpy(output+2U,r_der,r_out);
    memcpy(output+2U+r_out,s_der,s_out);
    *output_length=2U+content;
    (void)r_header;
    return true;
}

static bool hhsm_pkcs11_der_read_length(const uint8_t *data,size_t length,size_t *offset,size_t *value)
{
    if((data==NULL) || (offset==NULL) || (value==NULL) || (*offset>=length))
    {
        return false;
    }
    uint8_t first=data[(*offset)++];
    if(first<0x80U)
    {
        *value=first;
        return (*value<=(length-*offset));
    }
    size_t bytes=first&0x7FU;
    if((bytes==0U) || (bytes>2U) || ((*offset+bytes)>length))
    {
        return false;
    }
    size_t result=0U;
    for(size_t i=0;i<bytes;i++)
    {
        result=(result<<8U)|data[(*offset)++];
    }
    *value=result;
    return (result<=(length-*offset));
}

static bool hhsm_pkcs11_ecc_sig_from_der(const uint8_t *der,size_t der_length,uint8_t *raw,
        size_t raw_capacity,size_t *raw_length)
{
    if((der==NULL) || (raw==NULL) || (raw_length==NULL) || (der_length<8U) || (raw_capacity<8U))
    {
        return false;
    }
    size_t offset=0U;
    if(der[offset++]!=0x30U) return false;
    size_t seq_len=0U;
    if(!hhsm_pkcs11_der_read_length(der,der_length,&offset,&seq_len)) return false;
    if((offset+seq_len)!=der_length) return false;
    if((offset>=der_length) || (der[offset++]!=0x02U)) return false;
    size_t r_len=0U;
    if(!hhsm_pkcs11_der_read_length(der,der_length,&offset,&r_len)) return false;
    const uint8_t *r=der+offset;
    offset+=r_len;
    if((offset>=der_length) || (der[offset++]!=0x02U)) return false;
    size_t s_len=0U;
    if(!hhsm_pkcs11_der_read_length(der,der_length,&offset,&s_len)) return false;
    const uint8_t *s=der+offset;
    offset+=s_len;
    if(offset!=der_length) return false;
    while((r_len>0U) && (*r==0U)) { r++; r_len--; }
    while((s_len>0U) && (*s==0U)) { s++; s_len--; }
    size_t half=raw_capacity/2U;
    if((r_len>half) || (s_len>half)) return false;
    memset(raw,0,half*2U);
    memcpy(raw+half-r_len,r,r_len);
    memcpy(raw+2U*half-s_len,s,s_len);
    *raw_length=half*2U;
    return true;
}

/* ------------------------------------------------------------------------- */
/* 单次机制操作                                                               */
/* ------------------------------------------------------------------------- */

static hhsm_error_t hhsm_pkcs11_do_operation_once(hhsm_pkcs11_state_t *state,CK_SESSION_HANDLE ck_session,
        const hhsm_pkcs11_object_t *object,CK_OBJECT_HANDLE ck_key,const hhsm_mechanism_params_t *params,
        const uint8_t *input,size_t input_length,uint8_t *output,size_t output_capacity,size_t *output_length)
{
    if((state==NULL) || (params==NULL) || (output_length==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    *output_length=0U;
    if((input==NULL) && (input_length>0U)) return HHSM_ERR_INVALID_ARGUMENT;
    if((output==NULL) && (output_capacity>0U)) return HHSM_ERR_INVALID_ARGUMENT;
    if((input_length>HHSM_MECHANISM_MAX_INPUT_LENGTH) ||
            (output_capacity>HHSM_MECHANISM_MAX_OUTPUT_LENGTH))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_mechanism_t mechanism=params->mechanism;
    hhsm_operation_kind_t kind=params->kind;
    if(mechanism==HHSM_MECH_RANDOM)
    {
        size_t length=params->output_length;
        if(length==0U) length=output_capacity;
        if((length==0U) || (length>HHSM_MECHANISM_MAX_OUTPUT_LENGTH) || (output==NULL) || (output_capacity<length))
        {
            return HHSM_ERR_BUFFER_TOO_SMALL;
        }
        CK_RV rv=state->fn->C_GenerateRandom(ck_session,output,(CK_ULONG)length);
        if(rv!=CKR_OK) return hhsm_pkcs11_map_rv(rv);
        *output_length=length;
        return HHSM_OK;
    }
    hhsm_pkcs11_mech_binding_t op_binding;
    bool has_binding=hhsm_pkcs11_mechanism_binding(state,mechanism,&op_binding);
    if(has_binding && (op_binding.flags&HHSM_PKCS11_MECH_BINDING_FLAG_KEM)!=0U)
    {
        if((kind!=HHSM_OPERATION_KIND_ENCRYPT) && (kind!=HHSM_OPERATION_KIND_DECRYPT))
        {
            return HHSM_ERR_NOT_SUPPORTED;
        }
        if(!hhsm_pkcs11_ext_has_kem(state))
        {
            return HHSM_ERR_NOT_SUPPORTED;
        }
        if((object==NULL) || (object->handle==0U) ||
                (params->shared_secret==NULL) || (params->shared_secret_length==NULL))
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        size_t shared_capacity=params->shared_secret_capacity;
        *params->shared_secret_length=0U;
        hhsm_error_t ext_err=HHSM_OK;
        if(kind==HHSM_OPERATION_KIND_ENCRYPT)
        {
            ext_err=state->extension.kem_encapsulate(state->extension.usr,object->handle,params,
                    output,output_capacity,output_length,
                    params->shared_secret,shared_capacity,params->shared_secret_length);
            if((ext_err==HHSM_OK) &&
                    ((*output_length>output_capacity) || (*params->shared_secret_length>shared_capacity)))
            {
                ext_err=HHSM_ERR_PROVIDER_FAILURE;
            }
        }
        else
        {
            if((input==NULL) || (input_length==0U))
            {
                return HHSM_ERR_INVALID_ARGUMENT;
            }
            ext_err=state->extension.kem_decapsulate(state->extension.usr,object->handle,params,
                    input,input_length,params->shared_secret,shared_capacity,params->shared_secret_length);
            if((ext_err==HHSM_OK) && (*params->shared_secret_length>shared_capacity))
            {
                ext_err=HHSM_ERR_PROVIDER_FAILURE;
            }
        }
        if(ext_err!=HHSM_OK)
        {
            if((output!=NULL) && (output_capacity>0U)) hsecure_zero(output,output_capacity);
            *output_length=0U;
            if(shared_capacity>0U) hsecure_zero(params->shared_secret,shared_capacity);
            *params->shared_secret_length=0U;
        }
        return ext_err;
    }
    if(mechanism==HHSM_MECH_RSA_RSASVE || mechanism==HHSM_MECH_HPKE ||
            mechanism==HHSM_MECH_DH || mechanism==HHSM_MECH_SM2 ||
            mechanism==HHSM_MECH_SM2_ECDH || mechanism==HHSM_MECH_GOST_R3410_2012 ||
            mechanism==HHSM_MECH_GOST_VKO || mechanism==HHSM_MECH_DSA ||
            mechanism==HHSM_MECH_FRODO_KEM || mechanism==HHSM_MECH_SNTRUP_KEM ||
            mechanism==HHSM_MECH_HYBRID_KEM)
    {
        return HHSM_ERR_NOT_SUPPORTED;
    }
    if(kind==HHSM_OPERATION_KIND_DERIVE)
    {
        /* 直接输出派生字节的旧入口不在PKCS#11通用机制中伪装，派生密钥对象走derive回调。 */
        return HHSM_ERR_NOT_SUPPORTED;
    }
    if(hhsm_mech_stateful_handles(mechanism))
    {
        return HHSM_ERR_NOT_SUPPORTED;
    }
    bool keyless=((object==NULL) && (ck_key==CK_INVALID_HANDLE));
    if(hhsm_mech_requires_key(mechanism) && keyless)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_pkcs11_mech_holder_t *holder=(hhsm_pkcs11_mech_holder_t *)state->services.alloc(
            sizeof(hhsm_pkcs11_mech_holder_t),state->services.mem_usr);
    if(holder==NULL)
    {
        return HHSM_ERR_NO_MEMORY;
    }
    hhsm_error_t err=HHSM_OK;
    /* AEAD/非流式密码需要根据输入长度准备CCM参数。 */
    size_t aead_tag_size=0U;
    bool aead=hhsm_pkcs11_is_aead(mechanism) &&
              ((kind==HHSM_OPERATION_KIND_ENCRYPT)||(kind==HHSM_OPERATION_KIND_DECRYPT));
    size_t data_length=input_length;
    if(aead && (kind==HHSM_OPERATION_KIND_DECRYPT))
    {
        aead_tag_size=(params->tag_length>0U)?params->tag_length:((params->tag_size!=0U)?params->tag_size:16U);
        if((params->tag==NULL) || (params->tag_length==0U))
        {
            state->services.free(holder,state->services.mem_usr);
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        /* input仅包含密文，标签经params->tag单独传入。 */
        data_length=input_length;
    }
    if(aead && (kind==HHSM_OPERATION_KIND_ENCRYPT))
    {
        aead_tag_size=(params->tag_size!=0U)?params->tag_size:16U;
    }
    err=hhsm_pkcs11_prepare_mechanism(state,object,params,data_length,holder);
    if(err!=HHSM_OK)
    {
        state->services.free(holder,state->services.mem_usr);
        return err;
    }
    if(mechanism==HHSM_MECH_ECDSA)
    {
        hhsm_hash_algorithm_t hash=(params->hash!=HHSM_HASH_NONE)?params->hash:HHSM_HASH_SHA256;
        uint8_t digest[64];
        size_t digest_length=0U;
        memset(digest,0,sizeof(digest));
        err=hhsm_pkcs11_digest_message(state,ck_session,hash,input,input_length,digest,sizeof(digest),&digest_length);
        if(err!=HHSM_OK)
        {
            state->services.free(holder,state->services.mem_usr);
            return err;
        }
        if(kind==HHSM_OPERATION_KIND_SIGN)
        {
            uint8_t raw[132];
            size_t raw_length=0U;
            CK_RV rv=state->fn->C_SignInit(ck_session,&holder->mech,ck_key);
            if(rv==CKR_OK)
            {
                CK_ULONG raw_len=(CK_ULONG)sizeof(raw);
                rv=state->fn->C_Sign(ck_session,digest,(CK_ULONG)digest_length,raw,&raw_len);
                if((rv==CKR_OK)&&(!hhsm_pkcs11_ck_length_le(raw_len,sizeof(raw))))
                {
                    rv=CKR_GENERAL_ERROR;
                }
                else if(rv==CKR_OK)
                {
                    raw_length=(size_t)raw_len;
                }
            }
            if(rv==CKR_OK)
            {
                if((params->flags&HHSM_PARAM_FLAG_RAW_SIGNATURE)!=0U)
                {
                    if(output_capacity<raw_length)
                    {
                        err=HHSM_ERR_BUFFER_TOO_SMALL;
                    }
                    else
                    {
                        memcpy(output,raw,raw_length);
                        *output_length=raw_length;
                    }
                }
                else
                {
                    size_t der_length=0U;
                    if(!hhsm_pkcs11_ecc_sig_to_der(raw,raw_length,output,output_capacity,&der_length))
                    {
                        err=HHSM_ERR_BUFFER_TOO_SMALL;
                    }
                    else
                    {
                        *output_length=der_length;
                    }
                }
            }
            else
            {
                err=hhsm_pkcs11_map_rv(rv);
            }
            hsecure_zero(raw,sizeof(raw));
        }
        else if(kind==HHSM_OPERATION_KIND_VERIFY)
        {
            if((params->tag==NULL) || (params->tag_length==0U))
            {
                err=HHSM_ERR_INVALID_ARGUMENT;
            }
            else
            {
                hhsm_curve_t curve=HHSM_CURVE_P256;
                (void)hhsm_pkcs11_object_curve(state,ck_session,ck_key,&curve);
                size_t curve_bytes=hhsm_ec_curve_bytes(curve);
                uint8_t raw[132];
                size_t raw_length=0U;
                bool decoded=false;
                if((params->flags&HHSM_PARAM_FLAG_RAW_SIGNATURE)!=0U)
                {
                    if(params->tag_length==(curve_bytes*2U))
                    {
                        memcpy(raw,params->tag,params->tag_length);
                        raw_length=params->tag_length;
                        decoded=true;
                    }
                }
                else if((curve_bytes>0U) && (curve_bytes<=66U) &&
                        hhsm_pkcs11_ecc_sig_from_der(params->tag,params->tag_length,raw,curve_bytes*2U,&raw_length))
                {
                    decoded=true;
                }
                if(!decoded)
                {
                    err=HHSM_ERR_AUTHENTICATION;
                }
                else
                {
                    CK_RV rv=state->fn->C_VerifyInit(ck_session,&holder->mech,ck_key);
                    if(rv==CKR_OK)
                    {
                        rv=state->fn->C_Verify(ck_session,digest,(CK_ULONG)digest_length,raw,(CK_ULONG)raw_length);
                    }
                    if((rv==CKR_OK) || (rv==CKR_SIGNATURE_INVALID) || (rv==CKR_SIGNATURE_LEN_RANGE))
                    {
                        err=(rv==CKR_OK)?HHSM_OK:HHSM_ERR_AUTHENTICATION;
                    }
                    else
                    {
                        err=hhsm_pkcs11_map_rv(rv);
                    }
                }
                hsecure_zero(raw,sizeof(raw));
            }
        }
        else
        {
            err=HHSM_ERR_INVALID_ARGUMENT;
        }
        hsecure_zero(digest,sizeof(digest));
        state->services.free(holder,state->services.mem_usr);
        return err;
    }
    if(hhsm_pkcs11_is_aead(mechanism) &&
            ((kind==HHSM_OPERATION_KIND_ENCRYPT)||(kind==HHSM_OPERATION_KIND_DECRYPT)))
    {
        if(kind==HHSM_OPERATION_KIND_ENCRYPT)
        {
            if(input_length>(SIZE_MAX-aead_tag_size)) return HHSM_ERR_INVALID_ARGUMENT;
            size_t needed=input_length+aead_tag_size;
            uint8_t *temp=(uint8_t *)state->services.alloc(needed,state->services.mem_usr);
            if(temp==NULL)
            {
                state->services.free(holder,state->services.mem_usr);
                return HHSM_ERR_NO_MEMORY;
            }
            CK_RV rv=state->fn->C_EncryptInit(ck_session,&holder->mech,ck_key);
            if(rv==CKR_OK)
            {
                CK_ULONG out_len=(CK_ULONG)needed;
                rv=state->fn->C_Encrypt(ck_session,(CK_BYTE_PTR)(uintptr_t)input,(CK_ULONG)input_length,
                        temp,&out_len);
                if(rv==CKR_OK)
                {
                    size_t produced=(size_t)out_len;
                    if((!hhsm_pkcs11_ck_length_le(out_len,needed)) || (produced<aead_tag_size))
                    {
                        err=HHSM_ERR_PROVIDER_FAILURE;
                    }
                    else
                    {
                        size_t data_len=produced-aead_tag_size;
                        const uint8_t *tag=temp+data_len;
                        if(params->tag_out!=NULL)
                        {
                            if((params->tag_out_capacity<aead_tag_size) ||
                                    (output_capacity<data_len) || (data_len>0U && output==NULL))
                            {
                                err=HHSM_ERR_BUFFER_TOO_SMALL;
                            }
                            else
                            {
                                if(data_len>0U) memcpy(output,temp,data_len);
                                memcpy(params->tag_out,tag,aead_tag_size);
                                if(params->tag_out_length!=NULL) *params->tag_out_length=aead_tag_size;
                                *output_length=data_len;
                            }
                        }
                        else
                        {
                            if((output_capacity<produced) || (produced>0U && output==NULL))
                            {
                                err=HHSM_ERR_BUFFER_TOO_SMALL;
                            }
                            else
                            {
                                if(produced>0U) memcpy(output,temp,produced);
                                *output_length=produced;
                                if(params->tag_out_length!=NULL) *params->tag_out_length=aead_tag_size;
                            }
                        }
                    }
                }
                else
                {
                    err=hhsm_pkcs11_map_rv(rv);
                }
            }
            else
            {
                err=hhsm_pkcs11_map_rv(rv);
            }
            hsecure_zero(temp,needed);
            state->services.free(temp,state->services.mem_usr);
        }
        else
        {
            if((params->tag_length>HHSM_MECHANISM_MAX_INPUT_LENGTH) ||
                    (input_length>(SIZE_MAX-params->tag_length)))
            {
                return HHSM_ERR_INVALID_ARGUMENT;
            }
            size_t combined_length=input_length+params->tag_length;
            uint8_t *combined=(uint8_t *)state->services.alloc(combined_length,state->services.mem_usr);
            if(combined==NULL)
            {
                state->services.free(holder,state->services.mem_usr);
                return HHSM_ERR_NO_MEMORY;
            }
            if(input_length>0U) memcpy(combined,input,input_length);
            memcpy(combined+input_length,params->tag,params->tag_length);
            CK_RV rv=state->fn->C_DecryptInit(ck_session,&holder->mech,ck_key);
            if(rv==CKR_OK)
            {
                CK_ULONG out_len=(CK_ULONG)output_capacity;
                rv=state->fn->C_Decrypt(ck_session,combined,(CK_ULONG)combined_length,output,&out_len);
                if(rv==CKR_OK)
                {
                    if(!hhsm_pkcs11_ck_length_le(out_len,output_capacity))
                    {
                        err=HHSM_ERR_PROVIDER_FAILURE;
                    }
                    else
                    {
                        *output_length=(size_t)out_len;
                    }
                }
                else
                {
                    err=hhsm_pkcs11_map_rv(rv);
                    /* 部分真实模块(如SoftHSM)在AEAD标签校验失败时返回CKR_GENERAL_ERROR，归一化为认证失败。 */
                    if(rv==CKR_GENERAL_ERROR) err=HHSM_ERR_AUTHENTICATION;
                }
            }
            else
            {
                err=hhsm_pkcs11_map_rv(rv);
            }
            hsecure_zero(combined,combined_length);
            state->services.free(combined,state->services.mem_usr);
        }
        state->services.free(holder,state->services.mem_usr);
        return err;
    }
    if(hhsm_pkcs11_digest_to_ckm(mechanism,NULL))
    {
        CK_RV rv=state->fn->C_DigestInit(ck_session,&holder->mech);
        if(rv!=CKR_OK)
        {
            state->services.free(holder,state->services.mem_usr);
            return hhsm_pkcs11_map_rv(rv);
        }
        CK_ULONG out_len=(CK_ULONG)output_capacity;
        rv=state->fn->C_Digest(ck_session,(CK_BYTE_PTR)(uintptr_t)input,(CK_ULONG)input_length,output,&out_len);
        err=(rv==CKR_OK)?HHSM_OK:hhsm_pkcs11_map_rv(rv);
        if(err==HHSM_OK)
        {
            if(!hhsm_pkcs11_ck_length_le(out_len,output_capacity)) err=HHSM_ERR_PROVIDER_FAILURE;
            else *output_length=(size_t)out_len;
        }
        state->services.free(holder,state->services.mem_usr);
        return err;
    }
    if(hhsm_pkcs11_mac_to_ckm(mechanism,NULL))
    {
        if(kind==HHSM_OPERATION_KIND_SIGN)
        {
            CK_RV rv=state->fn->C_SignInit(ck_session,&holder->mech,ck_key);
            if(rv==CKR_OK)
            {
                CK_ULONG sig_len=(CK_ULONG)output_capacity;
                rv=state->fn->C_Sign(ck_session,(CK_BYTE_PTR)(uintptr_t)input,(CK_ULONG)input_length,
                        output,&sig_len);
                if((rv==CKR_OK)&&(!hhsm_pkcs11_ck_length_le(sig_len,output_capacity)))
                {
                    rv=CKR_GENERAL_ERROR;
                }
                else if(rv==CKR_OK)
                {
                    *output_length=(size_t)sig_len;
                }
            }
            err=(rv==CKR_OK)?HHSM_OK:hhsm_pkcs11_map_rv(rv);
        }
        else if(kind==HHSM_OPERATION_KIND_VERIFY)
        {
            if((params->tag==NULL) || (params->tag_length==0U))
            {
                err=HHSM_ERR_INVALID_ARGUMENT;
            }
            else
            {
                CK_RV rv=state->fn->C_VerifyInit(ck_session,&holder->mech,ck_key);
                if(rv==CKR_OK)
                {
                    rv=state->fn->C_Verify(ck_session,(CK_BYTE_PTR)(uintptr_t)input,(CK_ULONG)input_length,
                            (CK_BYTE_PTR)(uintptr_t)params->tag,(CK_ULONG)params->tag_length);
                }
                if(rv==CKR_OK) err=HHSM_OK;
                else if((rv==CKR_SIGNATURE_INVALID)||(rv==CKR_SIGNATURE_LEN_RANGE)) err=HHSM_ERR_AUTHENTICATION;
                else err=hhsm_pkcs11_map_rv(rv);
            }
        }
        else
        {
            err=HHSM_ERR_INVALID_ARGUMENT;
        }
        state->services.free(holder,state->services.mem_usr);
        return err;
    }
    if(hhsm_pkcs11_cipher_to_ckm(mechanism,NULL))
    {
        bool encrypt=(kind==HHSM_OPERATION_KIND_ENCRYPT)||(kind==HHSM_OPERATION_KIND_WRAP);
        bool decrypt=(kind==HHSM_OPERATION_KIND_DECRYPT)||(kind==HHSM_OPERATION_KIND_UNWRAP);
        if((!encrypt) && (!decrypt))
        {
            state->services.free(holder,state->services.mem_usr);
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        CK_RV rv=encrypt?
            state->fn->C_EncryptInit(ck_session,&holder->mech,ck_key):
            state->fn->C_DecryptInit(ck_session,&holder->mech,ck_key);
        if(rv==CKR_OK)
        {
            CK_ULONG out_len=(CK_ULONG)output_capacity;
            if(encrypt)
            {
                rv=state->fn->C_Encrypt(ck_session,(CK_BYTE_PTR)(uintptr_t)input,(CK_ULONG)input_length,
                        output,&out_len);
            }
            else
            {
                rv=state->fn->C_Decrypt(ck_session,(CK_BYTE_PTR)(uintptr_t)input,(CK_ULONG)input_length,
                        output,&out_len);
            }
            if((rv==CKR_OK)&&(!hhsm_pkcs11_ck_length_le(out_len,output_capacity)))
            {
                rv=CKR_GENERAL_ERROR;
            }
            else if(rv==CKR_OK)
            {
                *output_length=(size_t)out_len;
            }
        }
        err=(rv==CKR_OK)?HHSM_OK:hhsm_pkcs11_map_rv(rv);
        state->services.free(holder,state->services.mem_usr);
        return err;
    }
    if((mechanism==HHSM_MECH_RSA_PKCS1_V15) || (mechanism==HHSM_MECH_RSA_PSS) ||
            (mechanism==HHSM_MECH_RSA_OAEP))
    {
        if((kind==HHSM_OPERATION_KIND_SIGN) || (kind==HHSM_OPERATION_KIND_VERIFY))
        {
            if(kind==HHSM_OPERATION_KIND_SIGN)
            {
                CK_RV rv=state->fn->C_SignInit(ck_session,&holder->mech,ck_key);
                if(rv==CKR_OK)
                {
                    CK_ULONG sig_len=(CK_ULONG)output_capacity;
                    rv=state->fn->C_Sign(ck_session,(CK_BYTE_PTR)(uintptr_t)input,(CK_ULONG)input_length,
                            output,&sig_len);
                    if((rv==CKR_OK)&&(!hhsm_pkcs11_ck_length_le(sig_len,output_capacity)))
                    {
                        rv=CKR_GENERAL_ERROR;
                    }
                    else if(rv==CKR_OK)
                    {
                        *output_length=(size_t)sig_len;
                    }
                }
                err=(rv==CKR_OK)?HHSM_OK:hhsm_pkcs11_map_rv(rv);
            }
            else
            {
                if((params->tag==NULL) || (params->tag_length==0U))
                {
                    err=HHSM_ERR_INVALID_ARGUMENT;
                }
                else
                {
                    CK_RV rv=state->fn->C_VerifyInit(ck_session,&holder->mech,ck_key);
                    if(rv==CKR_OK)
                    {
                        rv=state->fn->C_Verify(ck_session,(CK_BYTE_PTR)(uintptr_t)input,(CK_ULONG)input_length,
                                (CK_BYTE_PTR)(uintptr_t)params->tag,(CK_ULONG)params->tag_length);
                    }
                    if(rv==CKR_OK) err=HHSM_OK;
                    else if((rv==CKR_SIGNATURE_INVALID)||(rv==CKR_SIGNATURE_LEN_RANGE)) err=HHSM_ERR_AUTHENTICATION;
                    else err=hhsm_pkcs11_map_rv(rv);
                }
            }
        }
        else if((kind==HHSM_OPERATION_KIND_ENCRYPT) || (kind==HHSM_OPERATION_KIND_DECRYPT))
        {
            bool encrypt=(kind==HHSM_OPERATION_KIND_ENCRYPT);
            CK_RV rv=encrypt?
                state->fn->C_EncryptInit(ck_session,&holder->mech,ck_key):
                state->fn->C_DecryptInit(ck_session,&holder->mech,ck_key);
            if(rv==CKR_OK)
            {
                CK_ULONG out_len=(CK_ULONG)output_capacity;
                if(encrypt)
                {
                    rv=state->fn->C_Encrypt(ck_session,(CK_BYTE_PTR)(uintptr_t)input,(CK_ULONG)input_length,
                            output,&out_len);
                }
                else
                {
                    rv=state->fn->C_Decrypt(ck_session,(CK_BYTE_PTR)(uintptr_t)input,(CK_ULONG)input_length,
                            output,&out_len);
                }
                if((rv==CKR_OK)&&(!hhsm_pkcs11_ck_length_le(out_len,output_capacity)))
                {
                    rv=CKR_GENERAL_ERROR;
                }
                else if(rv==CKR_OK)
                {
                    *output_length=(size_t)out_len;
                }
            }
            err=(rv==CKR_OK)?HHSM_OK:hhsm_pkcs11_map_rv(rv);
        }
        else
        {
            err=HHSM_ERR_INVALID_ARGUMENT;
        }
        state->services.free(holder,state->services.mem_usr);
        return err;
    }
    if(mechanism==HHSM_MECH_EDDSA)
    {
        if(kind==HHSM_OPERATION_KIND_SIGN)
        {
            CK_RV rv=state->fn->C_SignInit(ck_session,&holder->mech,ck_key);
            if(rv==CKR_OK)
            {
                CK_ULONG sig_len=(CK_ULONG)output_capacity;
                rv=state->fn->C_Sign(ck_session,(CK_BYTE_PTR)(uintptr_t)input,(CK_ULONG)input_length,
                        output,&sig_len);
                if((rv==CKR_OK)&&(!hhsm_pkcs11_ck_length_le(sig_len,output_capacity)))
                {
                    rv=CKR_GENERAL_ERROR;
                }
                else if(rv==CKR_OK)
                {
                    *output_length=(size_t)sig_len;
                }
            }
            err=(rv==CKR_OK)?HHSM_OK:hhsm_pkcs11_map_rv(rv);
        }
        else if(kind==HHSM_OPERATION_KIND_VERIFY)
        {
            if((params->tag==NULL) || (params->tag_length==0U))
            {
                err=HHSM_ERR_INVALID_ARGUMENT;
            }
            else
            {
                CK_RV rv=state->fn->C_VerifyInit(ck_session,&holder->mech,ck_key);
                if(rv==CKR_OK)
                {
                    rv=state->fn->C_Verify(ck_session,(CK_BYTE_PTR)(uintptr_t)input,(CK_ULONG)input_length,
                            (CK_BYTE_PTR)(uintptr_t)params->tag,(CK_ULONG)params->tag_length);
                }
                if(rv==CKR_OK) err=HHSM_OK;
                else if((rv==CKR_SIGNATURE_INVALID)||(rv==CKR_SIGNATURE_LEN_RANGE)) err=HHSM_ERR_AUTHENTICATION;
                else err=hhsm_pkcs11_map_rv(rv);
            }
        }
        else
        {
            err=HHSM_ERR_INVALID_ARGUMENT;
        }
        state->services.free(holder,state->services.mem_usr);
        return err;
    }
    if(has_binding && ((op_binding.flags&HHSM_PKCS11_MECH_BINDING_FLAG_SIGN)!=0U) &&
            ((kind==HHSM_OPERATION_KIND_SIGN)||(kind==HHSM_OPERATION_KIND_VERIFY)))
    {
        if(kind==HHSM_OPERATION_KIND_SIGN)
        {
            CK_RV rv=state->fn->C_SignInit(ck_session,&holder->mech,ck_key);
            if(rv==CKR_OK)
            {
                CK_ULONG sig_len=(CK_ULONG)output_capacity;
                rv=state->fn->C_Sign(ck_session,(CK_BYTE_PTR)(uintptr_t)input,(CK_ULONG)input_length,
                        output,&sig_len);
                if((rv==CKR_OK)&&(!hhsm_pkcs11_ck_length_le(sig_len,output_capacity)))
                {
                    rv=CKR_GENERAL_ERROR;
                }
                else if(rv==CKR_OK)
                {
                    *output_length=(size_t)sig_len;
                }
            }
            err=(rv==CKR_OK)?HHSM_OK:hhsm_pkcs11_map_rv(rv);
        }
        else if(kind==HHSM_OPERATION_KIND_VERIFY)
        {
            if((params->tag==NULL) || (params->tag_length==0U))
            {
                err=HHSM_ERR_INVALID_ARGUMENT;
            }
            else
            {
                CK_RV rv=state->fn->C_VerifyInit(ck_session,&holder->mech,ck_key);
                if(rv==CKR_OK)
                {
                    rv=state->fn->C_Verify(ck_session,(CK_BYTE_PTR)(uintptr_t)input,(CK_ULONG)input_length,
                            (CK_BYTE_PTR)(uintptr_t)params->tag,(CK_ULONG)params->tag_length);
                }
                if(rv==CKR_OK) err=HHSM_OK;
                else if((rv==CKR_SIGNATURE_INVALID)||(rv==CKR_SIGNATURE_LEN_RANGE)) err=HHSM_ERR_AUTHENTICATION;
                else err=hhsm_pkcs11_map_rv(rv);
            }
        }
        else
        {
            err=HHSM_ERR_INVALID_ARGUMENT;
        }
        state->services.free(holder,state->services.mem_usr);
        return err;
    }
    state->services.free(holder,state->services.mem_usr);
    return HHSM_ERR_NOT_SUPPORTED;
}

hhsm_error_t hhsm_pkcs11_resolve_request(const hhsm_object_operation_request_t *request,
        hhsm_mechanism_params_t *out_params)
{
    if((request==NULL) || (out_params==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if(!hhsm_struct_size_ok(request->struct_size,offsetof(hhsm_object_operation_request_t,parameters)))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_mechanism_params_t params;
    hhsm_mechanism_params_init(&params);
    bool has_parameters=(request->struct_size==0U) ||
        ((size_t)request->struct_size>=offsetof(hhsm_object_operation_request_t,parameters)+sizeof(request->parameters));
    if(has_parameters && (request->parameters!=NULL))
    {
        const hhsm_mechanism_params_t *provided=request->parameters;
        if(!hhsm_struct_size_ok(provided->struct_size,sizeof(hhsm_mechanism_params_t)))
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        size_t copy_size=sizeof(params);
        if((provided->struct_size!=0U) && ((size_t)provided->struct_size<copy_size))
        {
            copy_size=provided->struct_size;
        }
        memcpy(&params,provided,copy_size);
        params.struct_size=(uint32_t)sizeof(params);
    }
    if(params.mechanism==HHSM_MECH_NONE) params.mechanism=request->mechanism;
    else if((request->mechanism!=HHSM_MECH_NONE) && (params.mechanism!=request->mechanism))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if(params.kind==HHSM_OPERATION_KIND_NONE) params.kind=request->kind;
    else if((request->kind!=HHSM_OPERATION_KIND_NONE) && (params.kind!=request->kind))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_error_t err=hhsm_mech_validate_params(&params);
    if(err!=HHSM_OK)
    {
        return err;
    }
    *out_params=params;
    return HHSM_OK;
}

hhsm_error_t hhsm_pkcs11_object_use(void *usr,void *session_usr,hhsm_session_id_t session_id,
        uint64_t handle,const hhsm_object_operation_request_t *request)
{
    if((usr==NULL) || (request==NULL))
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
    hhsm_error_t err=hhsm_pkcs11_require_session(state,session_usr,session_id,now,true,true,&session);
    if(err!=HHSM_OK) return err;
    hhsm_pkcs11_object_t object;
    err=hhsm_pkcs11_object_get_session(state,session_usr,session_id,session.ck_session,session.slot_id,handle,&object);
    if(err!=HHSM_OK) return err;
    hhsm_mechanism_params_t params;
    err=hhsm_pkcs11_resolve_request(request,&params);
    if(err!=HHSM_OK) return err;
    if((params.kind==HHSM_OPERATION_KIND_SIGN) && hhsm_mech_stateful_handles(params.mechanism))
    {
        return HHSM_ERR_NOT_SUPPORTED;
    }
    err=hhsm_pkcs11_object_check_usage(&object,params.kind,params.mechanism);
    if(err==HHSM_OK)
    {
        if(!hhsm_mech_params_policy_allows(&params,state->mechanism_policy))
        {
            err=HHSM_ERR_POLICY;
        }
        else if(!hhsm_pkcs11_supports_mechanism(state,params.mechanism))
        {
            err=HHSM_ERR_NOT_SUPPORTED;
        }
    }
    if(err!=HHSM_OK)
    {
        hhsm_pkcs11_audit(state,HHSM_AUDIT_EVENT_OBJECT_USE,err,session.role,session.slot_id,
                session.token_id,session_id,object.object_id,now);
        return err;
    }
    size_t output_length=0U;
    if(request->output_length!=NULL) output_length=*request->output_length;
    else output_length=0U;
    if(request->output_length==NULL) output_length=0U;
    size_t *out_len_ptr=(request->output_length!=NULL)?request->output_length:&output_length;
    if(request->output_length==NULL) *out_len_ptr=0U;
    if(request->output_length!=NULL) *request->output_length=0U;
    if((request->input_length>HHSM_MECHANISM_MAX_INPUT_LENGTH) ||
            (request->output_capacity>HHSM_MECHANISM_MAX_OUTPUT_LENGTH))
    {
        err=HHSM_ERR_INVALID_ARGUMENT;
    }
    else
    {
        err=hhsm_pkcs11_do_operation_once(state,session.ck_session,&object,object.ck_handle,&params,
                request->input,request->input_length,request->output,request->output_capacity,out_len_ptr);
    }
    if(err!=HHSM_OK)
    {
        if((request->output!=NULL) && (request->output_capacity>0U))
        {
            hsecure_zero(request->output,request->output_capacity);
        }
        if(request->output_length!=NULL) *request->output_length=0U;
        if((params.tag_out!=NULL)&&(params.tag_out_capacity>0U))
        {
            hsecure_zero(params.tag_out,params.tag_out_capacity);
        }
        if(params.tag_out_length!=NULL) *params.tag_out_length=0U;
        if((params.shared_secret!=NULL)&&(params.shared_secret_capacity>0U))
        {
            hsecure_zero(params.shared_secret,params.shared_secret_capacity);
        }
        if(params.shared_secret_length!=NULL) *params.shared_secret_length=0U;
    }
    hhsm_pkcs11_audit(state,HHSM_AUDIT_EVENT_OBJECT_USE,err,session.role,session.slot_id,
            session.token_id,session_id,object.object_id,now);
    return err;
}

/* ------------------------------------------------------------------------- */
/* 多段机制操作                                                               */
/* ------------------------------------------------------------------------- */

static bool hhsm_pkcs11_op_session_valid(hhsm_pkcs11_state_t *state,hhsm_pkcs11_op_t *op,
        void *session_usr,hhsm_session_id_t session_id)
{
    if((state==NULL) || (op==NULL)) return false;
    if((op->session_usr!=session_usr) || (op->session_id!=session_id)) return false;
    return true;
}

static void hhsm_pkcs11_cancel_active_operation(hhsm_pkcs11_state_t *state,CK_SESSION_HANDLE ck_session,
        hhsm_pkcs11_op_mode_t mode,bool decrypt)
{
    if((state==NULL) || (state->fn==NULL)) return;
    uint8_t dummy[64];
    memset(dummy,0,sizeof(dummy));
    if(mode==HHSM_PKCS11_OP_DIGEST)
    {
        CK_ULONG len=sizeof(dummy);
        if(state->fn->C_DigestFinal!=NULL) (void)state->fn->C_DigestFinal(ck_session,dummy,&len);
    }
    else if(mode==HHSM_PKCS11_OP_MAC_SIGN)
    {
        CK_ULONG len=sizeof(dummy);
        if(state->fn->C_SignFinal!=NULL) (void)state->fn->C_SignFinal(ck_session,dummy,&len);
    }
    else if(mode==HHSM_PKCS11_OP_MAC_VERIFY)
    {
        uint8_t fake[1]={0};
        if(state->fn->C_VerifyFinal!=NULL) (void)state->fn->C_VerifyFinal(ck_session,fake,0U);
    }
    else if(mode==HHSM_PKCS11_OP_CIPHER_STREAM)
    {
        CK_ULONG len=sizeof(dummy);
        if(decrypt)
        {
            if(state->fn->C_DecryptFinal!=NULL) (void)state->fn->C_DecryptFinal(ck_session,dummy,&len);
        }
        else
        {
            if(state->fn->C_EncryptFinal!=NULL) (void)state->fn->C_EncryptFinal(ck_session,dummy,&len);
        }
    }
    hsecure_zero(dummy,sizeof(dummy));
}

hhsm_error_t hhsm_pkcs11_mechanism_operation_open(void *usr,void *session_usr,hhsm_session_id_t session_id,
        uint64_t handle,const hhsm_mechanism_params_t *params,void **out_operation_usr)
{
    if((usr==NULL) || (params==NULL) || (out_operation_usr==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    *out_operation_usr=NULL;
    hhsm_pkcs11_state_t *state=(hhsm_pkcs11_state_t *)usr;
    if(!hhsm_pkcs11_state_valid(state)) return HHSM_ERR_INVALID_HANDLE;
    if(!hhsm_struct_size_ok(params->struct_size,sizeof(hhsm_mechanism_params_t)))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if((params->flags&~HHSM_PARAM_FLAG_MASK)!=0U) return HHSM_ERR_INVALID_ARGUMENT;
    hhsm_error_t err=hhsm_mech_validate_params(params);
    if(err!=HHSM_OK) return err;
    if(!hhsm_mech_params_policy_allows(params,state->mechanism_policy))
    {
        return HHSM_ERR_POLICY;
    }
    uint64_t now=hhsm_pkcs11_now(state);
    hhsm_pkcs11_session_t session;
    err=hhsm_pkcs11_require_session(state,session_usr,session_id,now,true,true,&session);
    if(err!=HHSM_OK) return err;
    hhsm_pkcs11_object_t object;
    memset(&object,0,sizeof(object));
    bool has_key=(handle!=0U);
    if(has_key)
    {
        err=hhsm_pkcs11_object_get_session(state,session_usr,session_id,session.ck_session,session.slot_id,handle,&object);
        if(err!=HHSM_OK) return err;
        err=hhsm_pkcs11_object_check_usage(&object,params->kind,params->mechanism);
        if(err!=HHSM_OK) return err;
    }
    else if(hhsm_mech_requires_key(params->mechanism))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if(!hhsm_pkcs11_supports_mechanism(state,params->mechanism))
    {
        return HHSM_ERR_NOT_SUPPORTED;
    }
    hhsm_pkcs11_mech_holder_t *holder=(hhsm_pkcs11_mech_holder_t *)state->services.alloc(
            sizeof(hhsm_pkcs11_mech_holder_t),state->services.mem_usr);
    if(holder==NULL) return HHSM_ERR_NO_MEMORY;
    size_t data_length=0U;
    err=hhsm_pkcs11_prepare_mechanism(state,&object,params,data_length,holder);
    if(err!=HHSM_OK)
    {
        state->services.free(holder,state->services.mem_usr);
        return err;
    }
    hhsm_pkcs11_op_mode_t mode=HHSM_PKCS11_OP_NONE;
    CK_MECHANISM_TYPE ckm=holder->mech.mechanism;
    hhsm_pkcs11_mech_binding_t mode_binding;
    bool mapped_sign_mechanism=hhsm_pkcs11_mechanism_binding(state,params->mechanism,&mode_binding) &&
            ((mode_binding.flags&HHSM_PKCS11_MECH_BINDING_FLAG_SIGN)!=0U);
    bool streaming_cipher=hhsm_pkcs11_cipher_to_ckm(params->mechanism,NULL) &&
                          hhsm_pkcs11_cipher_streaming(params->mechanism) &&
                          !hhsm_pkcs11_is_aead(params->mechanism) &&
                          ((params->kind==HHSM_OPERATION_KIND_ENCRYPT)||(params->kind==HHSM_OPERATION_KIND_DECRYPT));
    if(hhsm_pkcs11_digest_to_ckm(params->mechanism,NULL))
    {
        mode=HHSM_PKCS11_OP_DIGEST;
        CK_RV rv=state->fn->C_DigestInit(session.ck_session,&holder->mech);
        err=hhsm_pkcs11_map_rv(rv);
        if(rv==CKR_OK) mode=HHSM_PKCS11_OP_DIGEST;
    }
    else if(hhsm_pkcs11_mac_to_ckm(params->mechanism,NULL))
    {
        if(params->kind==HHSM_OPERATION_KIND_SIGN)
        {
            CK_RV rv=state->fn->C_SignInit(session.ck_session,&holder->mech,object.ck_handle);
            err=hhsm_pkcs11_map_rv(rv);
            mode=HHSM_PKCS11_OP_MAC_SIGN;
        }
        else if(params->kind==HHSM_OPERATION_KIND_VERIFY)
        {
            CK_RV rv=state->fn->C_VerifyInit(session.ck_session,&holder->mech,object.ck_handle);
            err=hhsm_pkcs11_map_rv(rv);
            mode=HHSM_PKCS11_OP_MAC_VERIFY;
        }
        else
        {
            err=HHSM_ERR_INVALID_ARGUMENT;
        }
    }
    else if(streaming_cipher)
    {
        bool encrypt=(params->kind==HHSM_OPERATION_KIND_ENCRYPT);
        CK_RV rv=encrypt?
            state->fn->C_EncryptInit(session.ck_session,&holder->mech,object.ck_handle):
            state->fn->C_DecryptInit(session.ck_session,&holder->mech,object.ck_handle);
        err=hhsm_pkcs11_map_rv(rv);
        mode=HHSM_PKCS11_OP_CIPHER_STREAM;
    }
    else if((params->mechanism==HHSM_MECH_RANDOM) && (params->kind==HHSM_OPERATION_KIND_RANDOM))
    {
        mode=HHSM_PKCS11_OP_RANDOM;
    }
    else if((params->mechanism==HHSM_MECH_ECDSA) ||
            (params->mechanism==HHSM_MECH_EDDSA) ||
            (params->mechanism==HHSM_MECH_RSA_PKCS1_V15) ||
            (params->mechanism==HHSM_MECH_RSA_PSS) ||
            (params->mechanism==HHSM_MECH_RSA_OAEP) ||
            mapped_sign_mechanism ||
            (hhsm_pkcs11_is_aead(params->mechanism) &&
             ((params->kind==HHSM_OPERATION_KIND_ENCRYPT)||(params->kind==HHSM_OPERATION_KIND_DECRYPT))) ||
            (hhsm_pkcs11_cipher_to_ckm(params->mechanism,NULL) &&
             ((params->kind==HHSM_OPERATION_KIND_ENCRYPT)||(params->kind==HHSM_OPERATION_KIND_DECRYPT)||
              (params->kind==HHSM_OPERATION_KIND_WRAP)||(params->kind==HHSM_OPERATION_KIND_UNWRAP))))
    {
        if(params->kind==HHSM_OPERATION_KIND_SIGN) mode=HHSM_PKCS11_OP_SIGN;
        else if(params->kind==HHSM_OPERATION_KIND_VERIFY) mode=HHSM_PKCS11_OP_VERIFY;
        else if(params->kind==HHSM_OPERATION_KIND_DECRYPT || params->kind==HHSM_OPERATION_KIND_UNWRAP)
            mode=HHSM_PKCS11_OP_AEAD_BUFFER;
        else mode=HHSM_PKCS11_OP_AEAD_BUFFER;
    }
    else
    {
        err=HHSM_ERR_NOT_SUPPORTED;
    }
    (void)ckm;
    state->services.free(holder,state->services.mem_usr);
    if(err!=HHSM_OK) return err;
    bool active_op_initialized=(mode==HHSM_PKCS11_OP_DIGEST)||(mode==HHSM_PKCS11_OP_MAC_SIGN)||
                               (mode==HHSM_PKCS11_OP_MAC_VERIFY)||(mode==HHSM_PKCS11_OP_CIPHER_STREAM);
    bool active_op_decrypt=(params->kind==HHSM_OPERATION_KIND_DECRYPT)||(params->kind==HHSM_OPERATION_KIND_UNWRAP);
    hhsm_pkcs11_lock(state);
    hhsm_pkcs11_op_t *slot=NULL;
    size_t active=0U;
    for(size_t i=0;i<HHSM_PKCS11_MAX_MECHANISM_OPERATIONS;i++)
    {
        hhsm_pkcs11_op_t *op=&state->ops[i];
        if(op->in_use) active++;
        else if(slot==NULL) slot=op;
    }
    if((slot==NULL) || (active>=HHSM_PKCS11_MAX_MECHANISM_OPERATIONS))
    {
        hhsm_pkcs11_unlock(state);
        if(active_op_initialized) hhsm_pkcs11_cancel_active_operation(state,session.ck_session,mode,active_op_decrypt);
        return HHSM_ERR_BUSY;
    }
    memset(slot,0,sizeof(*slot));
    slot->in_use=true;
    slot->busy=true;
    slot->session_usr=session_usr;
    slot->session_id=session_id;
    slot->mechanism=params->mechanism;
    slot->kind=params->kind;
    slot->mode=mode;
    slot->ck_session=session.ck_session;
    slot->ck_key=has_key?object.ck_handle:CK_INVALID_HANDLE;
    slot->has_key=has_key;
    if(has_key) slot->key_object=object;
    slot->decrypt=(params->kind==HHSM_OPERATION_KIND_DECRYPT)||(params->kind==HHSM_OPERATION_KIND_UNWRAP);
    slot->aead=hhsm_pkcs11_is_aead(params->mechanism);
    hhsm_pkcs11_unlock(state);
    /* 缓冲模式保存参数与输入，流式模式参数在Init时已由模块复制。 */
    if(mode==HHSM_PKCS11_OP_SIGN || mode==HHSM_PKCS11_OP_VERIFY ||
            mode==HHSM_PKCS11_OP_AEAD_BUFFER)
    {
        err=hhsm_pkcs11_op_copy_params(state,slot,params);
        if(err==HHSM_OK)
        {
            slot->saved_params.kind=params->kind;
            slot->saved_params.mechanism=params->mechanism;
        }
    }
    else
    {
        slot->saved_params=*params;
        if((mode==HHSM_PKCS11_OP_MAC_VERIFY) || (mode==HHSM_PKCS11_OP_MAC_SIGN))
        {
            if((params->tag!=NULL) && (params->tag_length>0U))
            {
                err=hhsm_pkcs11_alloc_copy(state,params->tag,params->tag_length,&slot->tag);
                if(err==HHSM_OK)
                {
                    slot->tag_length=params->tag_length;
                    slot->saved_params.tag=slot->tag;
                }
            }
        }
    }
    if(err!=HHSM_OK)
    {
        hhsm_pkcs11_op_release_buffers(state,slot);
        if(active_op_initialized) hhsm_pkcs11_cancel_active_operation(state,slot->ck_session,slot->mode,slot->decrypt);
        hhsm_pkcs11_lock(state);
        memset(slot,0,sizeof(*slot));
        hhsm_pkcs11_unlock(state);
        return err;
    }
    hhsm_pkcs11_lock(state);
    slot->busy=false;
    hhsm_pkcs11_unlock(state);
    *out_operation_usr=slot;
    return HHSM_OK;
}

hhsm_error_t hhsm_pkcs11_mechanism_operation_update(void *usr,void *session_usr,hhsm_session_id_t session_id,
        void *operation_usr,const uint8_t *input,size_t input_length,
        uint8_t *output,size_t output_capacity,size_t *output_length)
{
    if(output_length!=NULL) *output_length=0U;
    if((usr==NULL) || (operation_usr==NULL)) return HHSM_ERR_INVALID_ARGUMENT;
    if((input==NULL) && (input_length>0U)) return HHSM_ERR_INVALID_ARGUMENT;
    if((output==NULL) && (output_capacity>0U)) return HHSM_ERR_INVALID_ARGUMENT;
    hhsm_pkcs11_state_t *state=(hhsm_pkcs11_state_t *)usr;
    if(!hhsm_pkcs11_state_valid(state)) return HHSM_ERR_INVALID_HANDLE;
    uint64_t now=hhsm_pkcs11_now(state);
    hhsm_pkcs11_session_t session;
    hhsm_error_t err=hhsm_pkcs11_require_session(state,session_usr,session_id,now,true,true,&session);
    if(err!=HHSM_OK) return err;
    hhsm_pkcs11_op_t *op=hhsm_pkcs11_op_in_range(state,operation_usr);
    if(op==NULL) return HHSM_ERR_INVALID_HANDLE;
    hhsm_pkcs11_lock(state);
    if((!op->in_use) || (!hhsm_pkcs11_op_session_valid(state,op,session_usr,session_id)))
    {
        hhsm_pkcs11_unlock(state);
        return HHSM_ERR_INVALID_HANDLE;
    }
    if(op->busy)
    {
        hhsm_pkcs11_unlock(state);
        return HHSM_ERR_BUSY;
    }
    op->busy=true;
    hhsm_pkcs11_op_mode_t mode=op->mode;
    hhsm_pkcs11_object_t key_object=op->key_object;
    bool has_key=op->has_key;
    uint8_t *tag_copy=NULL;
    size_t tag_copy_length=0U;
    if((mode==HHSM_PKCS11_OP_MAC_VERIFY) && (op->tag!=NULL))
    {
        tag_copy=op->tag;
        tag_copy_length=op->tag_length;
    }
    hhsm_pkcs11_unlock(state);
    (void)key_object; (void)has_key; (void)tag_copy; (void)tag_copy_length;
    if(mode==HHSM_PKCS11_OP_DIGEST)
    {
        CK_RV rv=state->fn->C_DigestUpdate(session.ck_session,(CK_BYTE_PTR)(uintptr_t)input,(CK_ULONG)input_length);
        err=hhsm_pkcs11_map_rv(rv);
    }
    else if(mode==HHSM_PKCS11_OP_MAC_SIGN)
    {
        CK_RV rv=state->fn->C_SignUpdate(session.ck_session,(CK_BYTE_PTR)(uintptr_t)input,(CK_ULONG)input_length);
        err=hhsm_pkcs11_map_rv(rv);
    }
    else if(mode==HHSM_PKCS11_OP_MAC_VERIFY)
    {
        CK_RV rv=state->fn->C_VerifyUpdate(session.ck_session,(CK_BYTE_PTR)(uintptr_t)input,(CK_ULONG)input_length);
        err=hhsm_pkcs11_map_rv(rv);
    }
    else if(mode==HHSM_PKCS11_OP_CIPHER_STREAM)
    {
        CK_ULONG out_len=(CK_ULONG)output_capacity;
        CK_RV rv;
        if(op->decrypt)
        {
            rv=state->fn->C_DecryptUpdate(session.ck_session,(CK_BYTE_PTR)(uintptr_t)input,(CK_ULONG)input_length,
                    output,&out_len);
        }
        else
        {
            rv=state->fn->C_EncryptUpdate(session.ck_session,(CK_BYTE_PTR)(uintptr_t)input,(CK_ULONG)input_length,
                    output,&out_len);
        }
        err=hhsm_pkcs11_map_rv(rv);
        if((err==HHSM_OK) && (!hhsm_pkcs11_ck_length_le(out_len,output_capacity)))
        {
            err=HHSM_ERR_PROVIDER_FAILURE;
        }
        if((err==HHSM_OK) && (output_length!=NULL)) *output_length=(size_t)out_len;
    }
    else if(mode==HHSM_PKCS11_OP_AEAD_BUFFER || mode==HHSM_PKCS11_OP_SIGN || mode==HHSM_PKCS11_OP_VERIFY)
    {
        if(input_length>(HHSM_MECHANISM_MAX_INPUT_LENGTH-op->input_length))
        {
            err=HHSM_ERR_INVALID_ARGUMENT;
        }
        else if(input_length>0U)
        {
            size_t needed=op->input_length+input_length;
            if(needed>op->input_capacity)
            {
                size_t new_capacity=(op->input_capacity==0U)?256U:op->input_capacity;
                while(new_capacity<needed && new_capacity<(HHSM_MECHANISM_MAX_INPUT_LENGTH/2U))
                {
                    new_capacity*=2U;
                }
                if(new_capacity>HHSM_MECHANISM_MAX_INPUT_LENGTH) new_capacity=HHSM_MECHANISM_MAX_INPUT_LENGTH;
                if(new_capacity<needed) err=HHSM_ERR_NO_MEMORY;
                else
                {
                    uint8_t *new_buffer=(uint8_t *)state->services.alloc(new_capacity,state->services.mem_usr);
                    if(new_buffer==NULL) err=HHSM_ERR_NO_MEMORY;
                    else
                    {
                        if(op->input!=NULL)
                        {
                            if(op->input_length>0U) memcpy(new_buffer,op->input,op->input_length);
                            hsecure_zero(op->input,op->input_capacity);
                            state->services.free(op->input,state->services.mem_usr);
                        }
                        op->input=new_buffer;
                        op->input_capacity=new_capacity;
                    }
                }
            }
            if(err==HHSM_OK)
            {
                memcpy(op->input+op->input_length,input,input_length);
                op->input_length+=input_length;
            }
        }
    }
    else if(mode==HHSM_PKCS11_OP_RANDOM)
    {
        err=HHSM_OK;
    }
    hhsm_pkcs11_lock(state);
    if(op->in_use) op->busy=false;
    hhsm_pkcs11_unlock(state);
    return err;
}

hhsm_error_t hhsm_pkcs11_mechanism_operation_final(void *usr,void *session_usr,hhsm_session_id_t session_id,
        void *operation_usr,uint8_t *output,size_t output_capacity,size_t *output_length)
{
    size_t local_length=0U;
    if(output_length==NULL) output_length=&local_length;
    *output_length=0U;
    if((usr==NULL) || (operation_usr==NULL)) return HHSM_ERR_INVALID_ARGUMENT;
    if((output==NULL) && (output_capacity>0U)) return HHSM_ERR_INVALID_ARGUMENT;
    hhsm_pkcs11_state_t *state=(hhsm_pkcs11_state_t *)usr;
    if(!hhsm_pkcs11_state_valid(state)) return HHSM_ERR_INVALID_HANDLE;
    hhsm_pkcs11_op_t *op=hhsm_pkcs11_op_in_range(state,operation_usr);
    if(op==NULL) return HHSM_ERR_INVALID_HANDLE;
    hhsm_pkcs11_lock(state);
    if((!op->in_use) || (!hhsm_pkcs11_op_session_valid(state,op,session_usr,session_id)))
    {
        hhsm_pkcs11_unlock(state);
        return HHSM_ERR_INVALID_HANDLE;
    }
    if(op->busy)
    {
        hhsm_pkcs11_unlock(state);
        return HHSM_ERR_BUSY;
    }
    op->busy=true;
    hhsm_pkcs11_op_t snapshot=*op;
    hhsm_pkcs11_op_mode_t mode=op->mode;
    bool decrypt=op->decrypt;
    hhsm_pkcs11_unlock(state);
    uint64_t now=hhsm_pkcs11_now(state);
    hhsm_pkcs11_session_t session;
    hhsm_error_t err=hhsm_pkcs11_require_session(state,session_usr,session_id,now,true,true,&session);
    if(err==HHSM_OK)
    {
        if(mode==HHSM_PKCS11_OP_DIGEST)
        {
            CK_ULONG len=(CK_ULONG)output_capacity;
            CK_RV rv=state->fn->C_DigestFinal(session.ck_session,output,&len);
            err=hhsm_pkcs11_map_rv(rv);
            if((err==HHSM_OK)&&(!hhsm_pkcs11_ck_length_le(len,output_capacity))) err=HHSM_ERR_PROVIDER_FAILURE;
            else if(err==HHSM_OK) *output_length=(size_t)len;
        }
        else if(mode==HHSM_PKCS11_OP_MAC_SIGN)
        {
            CK_ULONG len=(CK_ULONG)output_capacity;
            CK_RV rv=state->fn->C_SignFinal(session.ck_session,output,&len);
            err=hhsm_pkcs11_map_rv(rv);
            if((err==HHSM_OK)&&(!hhsm_pkcs11_ck_length_le(len,output_capacity))) err=HHSM_ERR_PROVIDER_FAILURE;
            else if(err==HHSM_OK) *output_length=(size_t)len;
        }
        else if(mode==HHSM_PKCS11_OP_MAC_VERIFY)
        {
            if((snapshot.saved_params.tag==NULL) || (snapshot.saved_params.tag_length==0U))
            {
                err=HHSM_ERR_INVALID_ARGUMENT;
            }
            else
            {
                CK_RV rv=state->fn->C_VerifyFinal(session.ck_session,
                        (CK_BYTE_PTR)(uintptr_t)snapshot.saved_params.tag,
                        (CK_ULONG)snapshot.saved_params.tag_length);
                if(rv==CKR_OK) err=HHSM_OK;
                else if((rv==CKR_SIGNATURE_INVALID)||(rv==CKR_SIGNATURE_LEN_RANGE)) err=HHSM_ERR_AUTHENTICATION;
                else err=hhsm_pkcs11_map_rv(rv);
            }
        }
        else if(mode==HHSM_PKCS11_OP_CIPHER_STREAM)
        {
            CK_ULONG len=(CK_ULONG)output_capacity;
            CK_RV rv=decrypt?
                state->fn->C_DecryptFinal(session.ck_session,output,&len):
                state->fn->C_EncryptFinal(session.ck_session,output,&len);
            err=hhsm_pkcs11_map_rv(rv);
            if((err==HHSM_OK)&&(!hhsm_pkcs11_ck_length_le(len,output_capacity))) err=HHSM_ERR_PROVIDER_FAILURE;
            else if(err==HHSM_OK) *output_length=(size_t)len;
        }
        else if(mode==HHSM_PKCS11_OP_AEAD_BUFFER || mode==HHSM_PKCS11_OP_SIGN || mode==HHSM_PKCS11_OP_VERIFY)
        {
            /* 快照中的指针已被op_copy_params重定向到op自有缓冲；重新定位到当前op地址。 */
            hhsm_mechanism_params_t params=snapshot.saved_params;
            params.nonce=op->nonce; params.nonce_length=op->nonce_length;
            params.iv=op->iv; params.iv_length=op->iv_length;
            params.aad=op->aad; params.aad_length=op->aad_length;
            params.tag=op->tag; params.tag_length=op->tag_length;
            params.label=op->label; params.label_length=op->label_length;
            params.context=op->context; params.context_length=op->context_length;
            err=hhsm_pkcs11_do_operation_once(state,session.ck_session,
                    snapshot.has_key?&snapshot.key_object:NULL,snapshot.ck_key,&params,
                    op->input,op->input_length,output,output_capacity,output_length);
        }
        else if(mode==HHSM_PKCS11_OP_RANDOM)
        {
            size_t length=snapshot.saved_params.output_length;
            if(length==0U) length=output_capacity;
            if((length==0U) || (length>HHSM_MECHANISM_MAX_OUTPUT_LENGTH) ||
                    (output==NULL) || (output_capacity<length))
            {
                err=HHSM_ERR_BUFFER_TOO_SMALL;
            }
            else
            {
                CK_RV rv=state->fn->C_GenerateRandom(session.ck_session,output,(CK_ULONG)length);
                err=hhsm_pkcs11_map_rv(rv);
                if(err==HHSM_OK) *output_length=length;
            }
        }
        else
        {
            err=HHSM_ERR_INVALID_STATE;
        }
    }
    /* 无论成败都释放操作槽位；先释放缓冲避免在锁内回调用户free。 */
    hhsm_pkcs11_op_release_buffers(state,op);
    hhsm_pkcs11_lock(state);
    if(op->in_use)
    {
        memset(op,0,sizeof(*op));
    }
    hhsm_pkcs11_unlock(state);
    if(err!=HHSM_OK)
    {
        if((output!=NULL) && (output_capacity>0U)) hsecure_zero(output,output_capacity);
        *output_length=0U;
    }
    return err;
}

hhsm_error_t hhsm_pkcs11_mechanism_operation_abort(void *usr,void *session_usr,hhsm_session_id_t session_id,
        void *operation_usr)
{
    (void)session_id;
    if((usr==NULL) || (operation_usr==NULL)) return HHSM_ERR_INVALID_ARGUMENT;
    hhsm_pkcs11_state_t *state=(hhsm_pkcs11_state_t *)usr;
    if(!hhsm_pkcs11_state_valid(state)) return HHSM_ERR_INVALID_HANDLE;
    hhsm_pkcs11_op_t *op=hhsm_pkcs11_op_in_range(state,operation_usr);
    if(op==NULL) return HHSM_ERR_INVALID_HANDLE;
    hhsm_pkcs11_lock(state);
    if((!op->in_use) || (!hhsm_pkcs11_op_session_valid(state,op,session_usr,session_id)))
    {
        hhsm_pkcs11_unlock(state);
        return HHSM_OK;
    }
    if(op->busy)
    {
        hhsm_pkcs11_unlock(state);
        return HHSM_ERR_BUSY;
    }
    op->busy=true;
    hhsm_pkcs11_op_mode_t mode=op->mode;
    CK_SESSION_HANDLE ck_session=op->ck_session;
    bool decrypt=op->decrypt;
    hhsm_pkcs11_unlock(state);
    uint8_t dummy[64];
    memset(dummy,0,sizeof(dummy));
    if(mode==HHSM_PKCS11_OP_DIGEST)
    {
        CK_ULONG len=sizeof(dummy);
        (void)state->fn->C_DigestFinal(ck_session,dummy,&len);
    }
    else if(mode==HHSM_PKCS11_OP_MAC_SIGN)
    {
        CK_ULONG len=sizeof(dummy);
        (void)state->fn->C_SignFinal(ck_session,dummy,&len);
    }
    else if(mode==HHSM_PKCS11_OP_MAC_VERIFY)
    {
        uint8_t fake[1]={0};
        (void)state->fn->C_VerifyFinal(ck_session,fake,0U);
    }
    else if(mode==HHSM_PKCS11_OP_CIPHER_STREAM)
    {
        CK_ULONG len=sizeof(dummy);
        if(decrypt) (void)state->fn->C_DecryptFinal(ck_session,dummy,&len);
        else (void)state->fn->C_EncryptFinal(ck_session,dummy,&len);
    }
    hhsm_pkcs11_op_release_buffers(state,op);
    hhsm_pkcs11_lock(state);
    if(op->in_use)
    {
        memset(op,0,sizeof(*op));
    }
    hhsm_pkcs11_unlock(state);
    return HHSM_OK;
}

/* ------------------------------------------------------------------------- */
/* 导出/公钥导出                                                              */
/* ------------------------------------------------------------------------- */

static hhsm_error_t hhsm_pkcs11_export_public_blob(hhsm_pkcs11_state_t *state,CK_SESSION_HANDLE ck_session,
        const hhsm_pkcs11_object_t *object,uint8_t *output,size_t output_capacity,size_t *output_length)
{
    if((state==NULL) || (object==NULL) || (output_length==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    *output_length=0U;
    if((object->object_class!=HHSM_OBJECT_CLASS_PRIVATE_KEY) &&
            (object->object_class!=HHSM_OBJECT_CLASS_PUBLIC_KEY))
    {
        return HHSM_ERR_POLICY;
    }
    CK_OBJECT_HANDLE attr_handle=object->ck_handle;
    if((object->object_class==HHSM_OBJECT_CLASS_PRIVATE_KEY) &&
            (object->ck_public_handle!=CK_INVALID_HANDLE))
    {
        attr_handle=object->ck_public_handle;
    }
    hhsm_mechanism_t algorithm=object->algorithm;
    if((algorithm==HHSM_MECH_RSA_PKCS1_V15) || (algorithm==HHSM_MECH_RSA_PSS) ||
            (algorithm==HHSM_MECH_RSA_OAEP) || (algorithm==HHSM_MECH_RSA_RSASVE))
    {
        uint8_t modulus[512];
        uint8_t exponent[64];
        size_t modulus_length=0U,exponent_length=0U;
        hhsm_error_t err=hhsm_pkcs11_mech_get_attr(state,ck_session,attr_handle,CKA_MODULUS,
                modulus,sizeof(modulus),&modulus_length);
        if(err!=HHSM_OK) return err;
        err=hhsm_pkcs11_mech_get_attr(state,ck_session,attr_handle,CKA_PUBLIC_EXPONENT,
                exponent,sizeof(exponent),&exponent_length);
        if(err!=HHSM_OK) return err;
        const uint8_t *np=modulus;
        size_t nl=modulus_length;
        const uint8_t *ep=exponent;
        size_t el=exponent_length;
        hhsm_asym_normalize_field(&np,&nl);
        hhsm_asym_normalize_field(&ep,&el);
        hhsm_asym_field_t fields[2];
        memset(fields,0,sizeof(fields));
        fields[0].tag=1; fields[0].data=np; fields[0].length=nl;
        fields[1].tag=2; fields[1].data=ep; fields[1].length=el;
        size_t needed=hhsm_asym_blob_size(fields,2U);
        *output_length=needed;
        if((output==NULL) || (output_capacity<needed)) return HHSM_ERR_BUFFER_TOO_SMALL;
        size_t built=0U;
        if(!hhsm_asym_blob_build(HHSM_ASYM_KIND_PUBLIC,(uint16_t)algorithm,fields,2U,
                output,output_capacity,&built))
        {
            return HHSM_ERR_BUFFER_TOO_SMALL;
        }
        *output_length=built;
        return HHSM_OK;
    }
    if((algorithm==HHSM_MECH_ECDSA) || (algorithm==HHSM_MECH_ECDH))
    {
        hhsm_curve_t curve=HHSM_CURVE_NONE;
        hhsm_error_t err=hhsm_pkcs11_object_curve(state,ck_session,attr_handle,&curve);
        if(err!=HHSM_OK) return err;
        size_t curve_bytes=hhsm_ec_curve_bytes(curve);
        if(curve_bytes==0U) return HHSM_ERR_NOT_SUPPORTED;
        uint8_t compressed[160];
        size_t compressed_length=0U;
        if((object->object_class==HHSM_OBJECT_CLASS_PRIVATE_KEY) &&
                (object->cached_public_point_length>0U))
        {
            compressed_length=object->cached_public_point_length;
            memcpy(compressed,object->cached_public_point,compressed_length);
        }
        else
        {
            uint8_t point_der[256];
            size_t point_der_length=0U;
            err=hhsm_pkcs11_mech_get_attr(state,ck_session,attr_handle,CKA_EC_POINT,
                    point_der,sizeof(point_der),&point_der_length);
            if(err!=HHSM_OK) return err;
            size_t raw_length=0U;
            const uint8_t *raw=hhsm_pkcs11_der_unwrap_octet_string(point_der,point_der_length,&raw_length);
            if(raw==NULL) return HHSM_ERR_PROVIDER_FAILURE;
            if(!hhsm_pkcs11_compress_point(curve,raw,raw_length,compressed,sizeof(compressed),&compressed_length))
            {
                return HHSM_ERR_PROVIDER_FAILURE;
            }
        }
        uint8_t curve_le[4];
        hhsm_asym_put_u32_le(curve_le,(uint32_t)curve);
        hhsm_asym_field_t fields[2];
        memset(fields,0,sizeof(fields));
        fields[0].tag=2; fields[0].data=compressed; fields[0].length=compressed_length;
        fields[1].tag=3; fields[1].data=curve_le; fields[1].length=sizeof(curve_le);
        size_t needed=hhsm_asym_blob_size(fields,2U);
        *output_length=needed;
        if((output==NULL) || (output_capacity<needed)) return HHSM_ERR_BUFFER_TOO_SMALL;
        size_t built=0U;
        if(!hhsm_asym_blob_build(HHSM_ASYM_KIND_PUBLIC,(uint16_t)algorithm,fields,2U,
                output,output_capacity,&built))
        {
            return HHSM_ERR_BUFFER_TOO_SMALL;
        }
        *output_length=built;
        return HHSM_OK;
    }
    if(algorithm==HHSM_MECH_EDDSA)
    {
        uint8_t point_der[256];
        size_t point_der_length=0U;
        hhsm_error_t err=hhsm_pkcs11_mech_get_attr(state,ck_session,attr_handle,CKA_EC_POINT,
                point_der,sizeof(point_der),&point_der_length);
        if(err!=HHSM_OK) return err;
        size_t raw_length=0U;
        const uint8_t *raw=hhsm_pkcs11_der_unwrap_octet_string(point_der,point_der_length,&raw_length);
        if(raw==NULL) return HHSM_ERR_PROVIDER_FAILURE;
        *output_length=raw_length;
        if((output==NULL) || (output_capacity<raw_length)) return HHSM_ERR_BUFFER_TOO_SMALL;
        if(raw_length>0U) memcpy(output,raw,raw_length);
        return HHSM_OK;
    }
    if((algorithm==HHSM_MECH_X25519) || (algorithm==HHSM_MECH_X448))
    {
        uint8_t point_der[128];
        size_t point_der_length=0U;
        hhsm_error_t err=hhsm_pkcs11_mech_get_attr(state,ck_session,attr_handle,CKA_EC_POINT,
                point_der,sizeof(point_der),&point_der_length);
        if(err!=HHSM_OK) return err;
        size_t raw_length=0U;
        const uint8_t *raw=hhsm_pkcs11_der_unwrap_octet_string(point_der,point_der_length,&raw_length);
        if(raw==NULL) return HHSM_ERR_PROVIDER_FAILURE;
        *output_length=raw_length;
        if((output==NULL) || (output_capacity<raw_length)) return HHSM_ERR_BUFFER_TOO_SMALL;
        if(raw_length>0U) memcpy(output,raw,raw_length);
        return HHSM_OK;
    }
    hhsm_pkcs11_mech_binding_t binding;
    bool mapped_key_export=hhsm_pkcs11_mechanism_binding(state,algorithm,&binding) &&
            ((binding.flags&(HHSM_PKCS11_MECH_BINDING_FLAG_SIGN|
                             HHSM_PKCS11_MECH_BINDING_FLAG_KEM))!=0U);
    if(mapped_key_export)
    {
        CK_ATTRIBUTE attr;
        memset(&attr,0,sizeof(attr));
        attr.type=CKA_PUBLIC_KEY_INFO;
        attr.pValue=NULL;
        attr.ulValueLen=0U;
        CK_RV rv=state->fn->C_GetAttributeValue(ck_session,attr_handle,&attr,1U);
        if(rv!=CKR_OK) return hhsm_pkcs11_map_rv(rv);
        if(attr.ulValueLen==CK_UNAVAILABLE_INFORMATION) return HHSM_ERR_NOT_SUPPORTED;
        size_t needed=(size_t)attr.ulValueLen;
        if((needed==0U) || (needed>HHSM_SOFT_MAX_OBJECT_BYTES)) return HHSM_ERR_PROVIDER_FAILURE;
        *output_length=needed;
        if((output==NULL) || (output_capacity<needed)) return HHSM_ERR_BUFFER_TOO_SMALL;
        attr.pValue=output;
        attr.ulValueLen=(CK_ULONG)output_capacity;
        rv=state->fn->C_GetAttributeValue(ck_session,attr_handle,&attr,1U);
        if(rv!=CKR_OK) return hhsm_pkcs11_map_rv(rv);
        if((attr.ulValueLen==CK_UNAVAILABLE_INFORMATION) ||
                (!hhsm_pkcs11_ck_length_le(attr.ulValueLen,output_capacity)))
        {
            return HHSM_ERR_PROVIDER_FAILURE;
        }
        *output_length=(size_t)attr.ulValueLen;
        return HHSM_OK;
    }
    return HHSM_ERR_NOT_SUPPORTED;
}

hhsm_error_t hhsm_pkcs11_object_export_public_key(void *usr,void *session_usr,hhsm_session_id_t session_id,
        uint64_t handle,uint8_t *output,size_t output_capacity,size_t *output_length)
{
    if((usr==NULL) || (output_length==NULL)) return HHSM_ERR_INVALID_ARGUMENT;
    *output_length=0U;
    hhsm_pkcs11_state_t *state=(hhsm_pkcs11_state_t *)usr;
    if(!hhsm_pkcs11_state_valid(state)) return HHSM_ERR_INVALID_HANDLE;
    uint64_t now=hhsm_pkcs11_now(state);
    hhsm_pkcs11_session_t session;
    hhsm_error_t err=hhsm_pkcs11_require_login(state,session_usr,session_id,now,&session);
    if(err!=HHSM_OK) return err;
    hhsm_pkcs11_object_t object;
    err=hhsm_pkcs11_object_get_session(state,session_usr,session_id,session.ck_session,session.slot_id,handle,&object);
    if(err!=HHSM_OK) return err;
    return hhsm_pkcs11_export_public_blob(state,session.ck_session,&object,output,output_capacity,output_length);
}

hhsm_error_t hhsm_pkcs11_object_export(void *usr,void *session_usr,hhsm_session_id_t session_id,
        uint64_t handle,uint8_t *output,size_t output_capacity,size_t *output_length)
{
    if((usr==NULL) || (output_length==NULL)) return HHSM_ERR_INVALID_ARGUMENT;
    *output_length=0U;
    hhsm_pkcs11_state_t *state=(hhsm_pkcs11_state_t *)usr;
    if(!hhsm_pkcs11_state_valid(state)) return HHSM_ERR_INVALID_HANDLE;
    uint64_t now=hhsm_pkcs11_now(state);
    hhsm_pkcs11_session_t session;
    hhsm_error_t err=hhsm_pkcs11_require_login(state,session_usr,session_id,now,&session);
    if(err!=HHSM_OK) return err;
    hhsm_pkcs11_object_t object;
    err=hhsm_pkcs11_object_get_session(state,session_usr,session_id,session.ck_session,session.slot_id,handle,&object);
    if(err!=HHSM_OK) return err;
    err=hhsm_pkcs11_object_check_plain_export(&object);
    if(err!=HHSM_OK) return err;
    if(object.object_class==HHSM_OBJECT_CLASS_PUBLIC_KEY)
    {
        return hhsm_pkcs11_export_public_blob(state,session.ck_session,&object,output,output_capacity,output_length);
    }
    if((object.object_class!=HHSM_OBJECT_CLASS_DATA) &&
            (object.object_class!=HHSM_OBJECT_CLASS_CERTIFICATE))
    {
        return HHSM_ERR_POLICY;
    }
    CK_ATTRIBUTE attr;
    memset(&attr,0,sizeof(attr));
    attr.type=CKA_VALUE;
    attr.pValue=NULL;
    attr.ulValueLen=0U;
    CK_RV rv=state->fn->C_GetAttributeValue(session.ck_session,object.ck_handle,&attr,1U);
    if(rv!=CKR_OK) return hhsm_pkcs11_map_rv(rv);
    if(attr.ulValueLen==CK_UNAVAILABLE_INFORMATION) return HHSM_ERR_PROVIDER_FAILURE;
    size_t needed=(size_t)attr.ulValueLen;
    if((output==NULL) || (output_capacity<needed))
    {
        *output_length=needed;
        return HHSM_ERR_BUFFER_TOO_SMALL;
    }
    attr.pValue=output;
    attr.ulValueLen=(CK_ULONG)output_capacity;
    rv=state->fn->C_GetAttributeValue(session.ck_session,object.ck_handle,&attr,1U);
    if(rv!=CKR_OK) return hhsm_pkcs11_map_rv(rv);
    if((attr.ulValueLen==CK_UNAVAILABLE_INFORMATION) || ((size_t)attr.ulValueLen>output_capacity))
    {
        return HHSM_ERR_PROVIDER_FAILURE;
    }
    *output_length=(size_t)attr.ulValueLen;
    return HHSM_OK;
}

/* ------------------------------------------------------------------------- */
/* 包装/解包（HHP11W01元数据信封+PKCS#11 C_WrapKey/C_UnwrapKey）               */
/* ------------------------------------------------------------------------- */

static const uint8_t hhsm_pkcs11_wrap_magic[8]={'H','H','P','1','1','W','0','1'};

static void hhsm_pkcs11_put_u32(uint8_t *out,uint32_t value)
{
    for(size_t i=0;i<4U;i++) out[i]=(uint8_t)((value>>(8U*i))&0xFFU);
}

static uint32_t hhsm_pkcs11_get_u32(const uint8_t *in)
{
    return (uint32_t)in[0] | ((uint32_t)in[1]<<8U) | ((uint32_t)in[2]<<16U) | ((uint32_t)in[3]<<24U);
}

static hhsm_error_t hhsm_pkcs11_wrap_mechanism(hhsm_pkcs11_state_t *state,const hhsm_pkcs11_object_t *wrapping,
        const hhsm_mechanism_params_t *mechanism_params,CK_MECHANISM_TYPE *out_ckm,
        hhsm_pkcs11_mech_holder_t *holder,bool unwrap)
{
    if((state==NULL) || (wrapping==NULL) || (out_ckm==NULL) || (holder==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    memset(holder,0,sizeof(*holder));
    hhsm_mechanism_t mechanism=HHSM_MECH_NONE;
    if((mechanism_params!=NULL) && (mechanism_params->mechanism!=HHSM_MECH_NONE))
    {
        mechanism=mechanism_params->mechanism;
    }
    else
    {
        CK_KEY_TYPE key_type=CKK_GENERIC_SECRET;
        if(!hhsm_pkcs11_key_type(wrapping->object_class,wrapping->algorithm,&key_type))
        {
            return HHSM_ERR_NOT_SUPPORTED;
        }
        if(key_type==CKK_AES) mechanism=HHSM_MECH_AES_KEY_WRAP;
        else if(key_type==CKK_RSA) mechanism=HHSM_MECH_RSA_OAEP;
        else return HHSM_ERR_NOT_SUPPORTED;
    }
    if((mechanism!=HHSM_MECH_AES_KEY_WRAP) && (mechanism!=HHSM_MECH_AES_KEY_WRAP_PAD) &&
            (mechanism!=HHSM_MECH_RSA_OAEP) && (mechanism!=HHSM_MECH_RSA_PKCS1_V15))
    {
        return HHSM_ERR_NOT_SUPPORTED;
    }
    hhsm_operation_kind_t kind=unwrap?HHSM_OPERATION_KIND_UNWRAP:HHSM_OPERATION_KIND_WRAP;
    hhsm_error_t err=hhsm_pkcs11_object_check_usage(wrapping,kind,mechanism);
    if(err!=HHSM_OK) return err;
    if(mechanism_params!=NULL)
    {
        if(!hhsm_mech_params_policy_allows(mechanism_params,state->mechanism_policy))
        {
            return HHSM_ERR_POLICY;
        }
    }
    else if(!hhsm_mech_policy_allows(mechanism,state->mechanism_policy))
    {
        return HHSM_ERR_POLICY;
    }
    hhsm_mechanism_params_t local;
    hhsm_mechanism_params_init(&local);
    if(mechanism_params!=NULL) local=*mechanism_params;
    local.mechanism=mechanism;
    local.kind=kind;
    if(mechanism==HHSM_MECH_AES_KEY_WRAP)
    {
        *out_ckm=CKM_AES_KEY_WRAP;
        return HHSM_OK;
    }
    if(mechanism==HHSM_MECH_AES_KEY_WRAP_PAD)
    {
        *out_ckm=CKM_AES_KEY_WRAP_PAD;
        return HHSM_OK;
    }
    if((mechanism==HHSM_MECH_RSA_OAEP) && ((kind==HHSM_OPERATION_KIND_WRAP)||(kind==HHSM_OPERATION_KIND_UNWRAP)))
    {
        hhsm_hash_algorithm_t hash=(local.hash!=HHSM_HASH_NONE)?local.hash:HHSM_HASH_SHA256;
        hhsm_hash_algorithm_t mgf_hash=(local.mgf_hash!=HHSM_HASH_NONE)?local.mgf_hash:hash;
        CK_MECHANISM_TYPE hash_ckm=0U,mgf_ckm=0U;
        if(!hhsm_pkcs11_hash_to_ckm(hash,&hash_ckm) || !hhsm_pkcs11_mgf_value(mgf_hash,&mgf_ckm))
        {
            return HHSM_ERR_NOT_SUPPORTED;
        }
        holder->oaep.hashAlg=hash_ckm;
        holder->oaep.mgf=mgf_ckm;
        holder->oaep.source=CKZ_DATA_SPECIFIED;
        holder->oaep.pSourceData=(CK_VOID_PTR)(uintptr_t)local.label;
        holder->oaep.ulSourceDataLen=(CK_ULONG)local.label_length;
        *out_ckm=CKM_RSA_PKCS_OAEP;
        holder->mech.mechanism=*out_ckm;
        holder->mech.pParameter=&holder->oaep;
        holder->mech.ulParameterLen=(CK_ULONG)sizeof(holder->oaep);
        return HHSM_OK;
    }
    if(mechanism==HHSM_MECH_RSA_PKCS1_V15)
    {
        *out_ckm=CKM_RSA_PKCS;
        holder->mech.mechanism=*out_ckm;
        return HHSM_OK;
    }
    return HHSM_ERR_NOT_SUPPORTED;
}

static size_t hhsm_pkcs11_wrap_header_size(const hhsm_pkcs11_object_t *object)
{
    size_t label_length=hhsm_bounded_string_length(object->label,HHSM_OBJECT_LABEL_MAX);
    return 48U + object->allowed_mechanism_count*4U + object->id_length + label_length;
}

static void hhsm_pkcs11_wrap_header_fill(uint8_t *output,const hhsm_pkcs11_object_t *object,uint32_t wrapped_length)
{
    size_t offset=0U;
    memcpy(output+offset,hhsm_pkcs11_wrap_magic,8U); offset+=8U;
    hhsm_pkcs11_put_u32(output+offset,1U); offset+=4U;
    hhsm_pkcs11_put_u32(output+offset,(uint32_t)object->object_class); offset+=4U;
    hhsm_pkcs11_put_u32(output+offset,object->flags); offset+=4U;
    hhsm_pkcs11_put_u32(output+offset,object->usage); offset+=4U;
    hhsm_pkcs11_put_u32(output+offset,(uint32_t)object->algorithm); offset+=4U;
    hhsm_pkcs11_put_u32(output+offset,object->allowed_mechanism_count); offset+=4U;
    hhsm_pkcs11_put_u32(output+offset,object->id_length); offset+=4U;
    size_t label_length=hhsm_bounded_string_length(object->label,HHSM_OBJECT_LABEL_MAX);
    hhsm_pkcs11_put_u32(output+offset,(uint32_t)label_length); offset+=4U;
    hhsm_pkcs11_put_u32(output+offset,object->material_length); offset+=4U;
    hhsm_pkcs11_put_u32(output+offset,wrapped_length); offset+=4U;
    /* 复核头部大小：8+4+8*4+4*4 = 56? 字段数量为class/flags/usage/alg/count/id/len/material/wrapped共9个u32=36; 8+4+36=48 */
    for(uint32_t i=0;i<object->allowed_mechanism_count;i++)
    {
        hhsm_pkcs11_put_u32(output+offset,(uint32_t)object->allowed_mechanisms[i]);
        offset+=4U;
    }
    if(object->id_length>0U)
    {
        memcpy(output+offset,object->id,object->id_length);
        offset+=object->id_length;
    }
    if(label_length>0U)
    {
        memcpy(output+offset,object->label,label_length);
        offset+=label_length;
    }
}

hhsm_error_t hhsm_pkcs11_object_wrap_ex(void *usr,void *session_usr,hhsm_session_id_t session_id,
        uint64_t wrapping_key_handle,uint64_t target_handle,
        const hhsm_mechanism_params_t *mechanism_params,
        uint8_t *output,size_t output_capacity,size_t *output_length)
{
    if((usr==NULL) || (output_length==NULL)) return HHSM_ERR_INVALID_ARGUMENT;
    *output_length=0U;
    hhsm_pkcs11_state_t *state=(hhsm_pkcs11_state_t *)usr;
    if(!hhsm_pkcs11_state_valid(state)) return HHSM_ERR_INVALID_HANDLE;
    if((mechanism_params!=NULL) && !hhsm_struct_size_ok(mechanism_params->struct_size,sizeof(hhsm_mechanism_params_t)))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    uint64_t now=hhsm_pkcs11_now(state);
    hhsm_pkcs11_session_t session;
    hhsm_error_t err=hhsm_pkcs11_require_session(state,session_usr,session_id,now,true,true,&session);
    if(err!=HHSM_OK) return err;
    hhsm_pkcs11_object_t wrapping;
    hhsm_pkcs11_object_t target;
    err=hhsm_pkcs11_object_get_session(state,session_usr,session_id,session.ck_session,session.slot_id,wrapping_key_handle,&wrapping);
    if(err!=HHSM_OK) return err;
    err=hhsm_pkcs11_object_get_session(state,session_usr,session_id,session.ck_session,session.slot_id,target_handle,&target);
    if(err!=HHSM_OK) return err;
    if(target.object_class!=HHSM_OBJECT_CLASS_SECRET_KEY)
    {
        return HHSM_ERR_NOT_SUPPORTED;
    }
    err=hhsm_pkcs11_object_check_wrap_export(&target);
    if(err!=HHSM_OK) return err;
    hhsm_pkcs11_mech_holder_t *holder=(hhsm_pkcs11_mech_holder_t *)state->services.alloc(sizeof(*holder),state->services.mem_usr);
    if(holder==NULL) return HHSM_ERR_NO_MEMORY;
    CK_MECHANISM_TYPE ckm=0U;
    err=hhsm_pkcs11_wrap_mechanism(state,&wrapping,mechanism_params,&ckm,holder,false);
    if(err!=HHSM_OK)
    {
        state->services.free(holder,state->services.mem_usr);
        if((output!=NULL)&&(output_capacity>0U)) hsecure_zero(output,output_capacity);
        return err;
    }
    if(mechanism_params==NULL || !holder->mech.mechanism)
    {
        holder->mech.mechanism=ckm;
        holder->mech.pParameter=NULL;
        holder->mech.ulParameterLen=0U;
    }
    if(holder->mech.pParameter==NULL)
    {
        holder->mech.mechanism=ckm;
    }
    CK_ULONG wrapped_len=0U;
    CK_RV rv=state->fn->C_WrapKey!=NULL?
        state->fn->C_WrapKey(session.ck_session,&holder->mech,wrapping.ck_handle,target.ck_handle,NULL,&wrapped_len):
        CKR_FUNCTION_NOT_SUPPORTED;
    if(rv!=CKR_OK)
    {
        err=hhsm_pkcs11_map_rv(rv);
        state->services.free(holder,state->services.mem_usr);
        return err;
    }
    if((uint64_t)wrapped_len>(uint64_t)HHSM_MECHANISM_MAX_OUTPUT_LENGTH)
    {
        state->services.free(holder,state->services.mem_usr);
        if((output!=NULL)&&(output_capacity>0U)) hsecure_zero(output,output_capacity);
        return HHSM_ERR_PROVIDER_FAILURE;
    }
    size_t header_size=hhsm_pkcs11_wrap_header_size(&target);
    size_t required=header_size+(size_t)wrapped_len;
    if((output==NULL) || (output_capacity<required))
    {
        *output_length=required;
        state->services.free(holder,state->services.mem_usr);
        return HHSM_ERR_BUFFER_TOO_SMALL;
    }
    hhsm_pkcs11_wrap_header_fill(output,&target,(uint32_t)wrapped_len);
    CK_ULONG actual_len=(CK_ULONG)(output_capacity-header_size);
    rv=state->fn->C_WrapKey(session.ck_session,&holder->mech,wrapping.ck_handle,target.ck_handle,
            output+header_size,&actual_len);
    state->services.free(holder,state->services.mem_usr);
    if(rv!=CKR_OK)
    {
        err=hhsm_pkcs11_map_rv(rv);
        if(output_capacity>0U) hsecure_zero(output,output_capacity);
        return err;
    }
    if((size_t)actual_len>wrapped_len)
    {
        return HHSM_ERR_PROVIDER_FAILURE;
    }
    *output_length=header_size+(size_t)actual_len;
    hhsm_pkcs11_audit(state,HHSM_AUDIT_EVENT_OBJECT_WRAP,HHSM_OK,session.role,session.slot_id,
            session.token_id,session_id,target.object_id,now);
    return HHSM_OK;
}

hhsm_error_t hhsm_pkcs11_object_wrap(void *usr,void *session_usr,hhsm_session_id_t session_id,
        uint64_t wrapping_key_handle,uint64_t target_handle,
        uint8_t *output,size_t output_capacity,size_t *output_length)
{
    return hhsm_pkcs11_object_wrap_ex(usr,session_usr,session_id,wrapping_key_handle,target_handle,NULL,
            output,output_capacity,output_length);
}

static bool hhsm_pkcs11_wrap_metadata_matches(const hhsm_pkcs11_object_t *header_meta,
        const hhsm_pkcs11_object_t *template_meta)
{
    if((header_meta==NULL) || (template_meta==NULL)) return false;
    if((header_meta->object_class!=template_meta->object_class) ||
            (header_meta->flags!=template_meta->flags) ||
            (header_meta->usage!=template_meta->usage) ||
            (header_meta->algorithm!=template_meta->algorithm) ||
            (header_meta->allowed_mechanism_count!=template_meta->allowed_mechanism_count) ||
            (header_meta->id_length!=template_meta->id_length) ||
            (header_meta->material_length!=template_meta->material_length))
    {
        return false;
    }
    if((header_meta->id_length>0U) &&
            (memcmp(header_meta->id,template_meta->id,header_meta->id_length)!=0))
    {
        return false;
    }
    size_t header_label_length=hhsm_bounded_string_length(header_meta->label,HHSM_OBJECT_LABEL_MAX);
    size_t template_label_length=hhsm_bounded_string_length(template_meta->label,HHSM_OBJECT_LABEL_MAX);
    if((header_label_length!=template_label_length) ||
            ((header_label_length>0U) &&
             (memcmp(header_meta->label,template_meta->label,header_label_length)!=0)))
    {
        return false;
    }
    for(uint32_t i=0U;i<header_meta->allowed_mechanism_count;i++)
    {
        if(header_meta->allowed_mechanisms[i]!=template_meta->allowed_mechanisms[i])
        {
            return false;
        }
    }
    return true;
}

hhsm_error_t hhsm_pkcs11_object_unwrap_ex(void *usr,void *session_usr,hhsm_session_id_t session_id,
        uint64_t wrapping_key_handle,const hhsm_mechanism_params_t *mechanism_params,
        const hhsm_object_template_t *params,const uint8_t *wrapped,size_t wrapped_length,
        uint64_t *out_handle,hhsm_object_attributes_t *out_attributes)
{
    if((usr==NULL) || (wrapped==NULL) || (out_handle==NULL) || (out_attributes==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    *out_handle=0U;
    memset(out_attributes,0,sizeof(*out_attributes));
    hhsm_pkcs11_state_t *state=(hhsm_pkcs11_state_t *)usr;
    if(!hhsm_pkcs11_state_valid(state)) return HHSM_ERR_INVALID_HANDLE;
    if((mechanism_params!=NULL) && !hhsm_struct_size_ok(mechanism_params->struct_size,sizeof(hhsm_mechanism_params_t)))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if(params==NULL || !hhsm_struct_size_ok(params->struct_size,offsetof(hhsm_object_template_t,parameters)))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    uint64_t now=hhsm_pkcs11_now(state);
    hhsm_pkcs11_session_t session;
    hhsm_error_t err=hhsm_pkcs11_require_session(state,session_usr,session_id,now,true,true,&session);
    if(err!=HHSM_OK) return err;
    hhsm_pkcs11_object_t wrapping;
    err=hhsm_pkcs11_object_get_session(state,session_usr,session_id,session.ck_session,session.slot_id,wrapping_key_handle,&wrapping);
    if(err!=HHSM_OK) return err;
    /* 解析信封头部；头部字段仅用于与调用方完整模板交叉校验，不作为策略来源。 */
    if(wrapped_length<48U) return HHSM_ERR_INTEGRITY;
    if(memcmp(wrapped,hhsm_pkcs11_wrap_magic,8U)!=0) return HHSM_ERR_INTEGRITY;
    size_t offset=8U;
    uint32_t version=hhsm_pkcs11_get_u32(wrapped+offset); offset+=4U;
    if(version!=1U) return HHSM_ERR_VERSION;
    hhsm_pkcs11_object_t meta;
    memset(&meta,0,sizeof(meta));
    meta.object_class=(hhsm_object_class_t)hhsm_pkcs11_get_u32(wrapped+offset); offset+=4U;
    meta.flags=hhsm_pkcs11_get_u32(wrapped+offset); offset+=4U;
    meta.usage=hhsm_pkcs11_get_u32(wrapped+offset); offset+=4U;
    meta.algorithm=(hhsm_mechanism_t)hhsm_pkcs11_get_u32(wrapped+offset); offset+=4U;
    uint32_t allowed_count=hhsm_pkcs11_get_u32(wrapped+offset); offset+=4U;
    uint32_t id_length=hhsm_pkcs11_get_u32(wrapped+offset); offset+=4U;
    uint32_t label_length=hhsm_pkcs11_get_u32(wrapped+offset); offset+=4U;
    meta.material_length=hhsm_pkcs11_get_u32(wrapped+offset); offset+=4U;
    uint32_t ck_wrapped_length=hhsm_pkcs11_get_u32(wrapped+offset); offset+=4U;
    if((allowed_count>HHSM_OBJECT_MAX_MECHANISMS) || (id_length>HHSM_OBJECT_ID_MAX) ||
            (label_length>=HHSM_OBJECT_LABEL_MAX))
    {
        return HHSM_ERR_INTEGRITY;
    }
    size_t fields_size=offset + (size_t)allowed_count*4U + id_length + label_length;
    if((fields_size>wrapped_length) || (ck_wrapped_length>(wrapped_length-fields_size)))
    {
        return HHSM_ERR_INTEGRITY;
    }
    if((fields_size+ck_wrapped_length)!=wrapped_length)
    {
        return HHSM_ERR_INTEGRITY;
    }
    if((size_t)ck_wrapped_length==0U) return HHSM_ERR_INTEGRITY;
    if((meta.object_class!=HHSM_OBJECT_CLASS_SECRET_KEY) || (meta.material_length==0U))
    {
        return HHSM_ERR_INTEGRITY;
    }
    meta.allowed_mechanism_count=allowed_count;
    for(uint32_t i=0;i<allowed_count;i++)
    {
        meta.allowed_mechanisms[i]=(hhsm_mechanism_t)hhsm_pkcs11_get_u32(wrapped+offset);
        offset+=4U;
    }
    if(id_length>0U)
    {
        memcpy(meta.id,wrapped+offset,id_length);
        offset+=id_length;
    }
    meta.id_length=id_length;
    if(label_length>0U)
    {
        memcpy(meta.label,wrapped+offset,label_length);
        offset+=label_length;
    }
    meta.label[label_length]='\0';
    const uint8_t *ck_wrapped=wrapped+offset;
    /* 调用方模板必须完整指定对象策略与身份字段，并与信封头部完全一致。 */
    if((params->object_class!=HHSM_OBJECT_CLASS_SECRET_KEY) ||
            (params->algorithm==HHSM_MECH_NONE) ||
            (params->usage==HHSM_OBJECT_USAGE_NONE) ||
            (params->allowed_mechanism_count==0U) ||
            (params->allowed_mechanism_count>HHSM_OBJECT_MAX_MECHANISMS) ||
            (params->label[0]=='\0') ||
            (params->material_length==0U) || (params->material_length>(size_t)UINT32_MAX))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_pkcs11_object_t normalized;
    err=hhsm_pkcs11_normalize_metadata(params,&normalized);
    if(err!=HHSM_OK) return err;
    normalized.material_length=(uint32_t)params->material_length;
    if(!hhsm_pkcs11_wrap_metadata_matches(&meta,&normalized))
    {
        return HHSM_ERR_INTEGRITY;
    }
    hhsm_pkcs11_template_t *builder=(hhsm_pkcs11_template_t *)state->services.alloc(sizeof(*builder),state->services.mem_usr);
    hhsm_pkcs11_mech_holder_t *holder=(hhsm_pkcs11_mech_holder_t *)state->services.alloc(sizeof(*holder),state->services.mem_usr);
    if((builder==NULL) || (holder==NULL))
    {
        if(builder!=NULL) state->services.free(builder,state->services.mem_usr);
        if(holder!=NULL) state->services.free(holder,state->services.mem_usr);
        return HHSM_ERR_NO_MEMORY;
    }
    hhsm_pkcs11_template_init(builder);
    if(!hhsm_pkcs11_object_common_attrs(state,builder,&normalized))
    {
        err=HHSM_ERR_INVALID_ARGUMENT;
    }
    /* C_UnwrapKey模板不携带CKA_VALUE_LEN，由模块根据解包结果确定长度。 */
    CK_MECHANISM_TYPE ckm=0U;
    if(err==HHSM_OK)
    {
        err=hhsm_pkcs11_wrap_mechanism(state,&wrapping,mechanism_params,&ckm,holder,true);
        if(err==HHSM_OK && holder->mech.pParameter==NULL)
        {
            holder->mech.mechanism=ckm;
            holder->mech.pParameter=NULL;
            holder->mech.ulParameterLen=0U;
        }
    }
    CK_OBJECT_HANDLE new_ck=CK_INVALID_HANDLE;
    if(err==HHSM_OK)
    {
        CK_RV rv=state->fn->C_UnwrapKey!=NULL?
            state->fn->C_UnwrapKey(session.ck_session,&holder->mech,wrapping.ck_handle,
                    (CK_BYTE_PTR)(uintptr_t)ck_wrapped,(CK_ULONG)ck_wrapped_length,
                    builder->attrs,(CK_ULONG)builder->count,&new_ck):
            CKR_FUNCTION_NOT_SUPPORTED;
        err=hhsm_pkcs11_map_rv(rv);
        /* 部分真实模块对包装完整性校验失败返回CKR_GENERAL_ERROR，归一化为认证失败。 */
        if(rv==CKR_GENERAL_ERROR) err=HHSM_ERR_AUTHENTICATION;
        if(err==HHSM_OK && new_ck==CK_INVALID_HANDLE) err=HHSM_ERR_PROVIDER_FAILURE;
    }
    if(err==HHSM_OK)
    {
        normalized.ck_handle=new_ck;
        normalized.token_object=true;
        normalized.created_ms=now;
        normalized.modified_ms=now;
        normalized.generation=1U;
        uint64_t new_handle=0U;
        err=hhsm_pkcs11_object_alloc_handle(state,session.slot_id,&normalized,&new_handle);
        if(err==HHSM_OK)
        {
            err=hhsm_pkcs11_object_bind_session(state,new_handle,session_usr,session_id,new_ck,CK_INVALID_HANDLE);
        }
        if(err==HHSM_OK)
        {
            hhsm_pkcs11_object_t stored;
            if(hhsm_pkcs11_object_get_session(state,session_usr,session_id,session.ck_session,session.slot_id,new_handle,&stored)==HHSM_OK)
            {
                *out_handle=new_handle;
                hhsm_pkcs11_object_attributes(&stored,out_attributes);
                hhsm_pkcs11_audit(state,HHSM_AUDIT_EVENT_OBJECT_UNWRAP,HHSM_OK,session.role,session.slot_id,
                        session.token_id,session_id,stored.object_id,now);
            }
            else
            {
                err=HHSM_ERR_INVALID_HANDLE;
            }
        }
        else if(state->fn->C_DestroyObject!=NULL)
        {
            (void)state->fn->C_DestroyObject(session.ck_session,new_ck);
        }
    }
    state->services.free(builder,state->services.mem_usr);
    state->services.free(holder,state->services.mem_usr);
    if(err!=HHSM_OK)
    {
        hhsm_pkcs11_audit(state,HHSM_AUDIT_EVENT_OBJECT_UNWRAP,err,session.role,session.slot_id,
                session.token_id,session_id,0U,now);
    }
    return err;
}

hhsm_error_t hhsm_pkcs11_object_unwrap(void *usr,void *session_usr,hhsm_session_id_t session_id,
        uint64_t wrapping_key_handle,const hhsm_object_template_t *params,
        const uint8_t *wrapped,size_t wrapped_length,
        uint64_t *out_handle,hhsm_object_attributes_t *out_attributes)
{
    return hhsm_pkcs11_object_unwrap_ex(usr,session_usr,session_id,wrapping_key_handle,NULL,
            params,wrapped,wrapped_length,out_handle,out_attributes);
}

/* ------------------------------------------------------------------------- */
/* 派生                                                                       */
/* ------------------------------------------------------------------------- */

static size_t hhsm_pkcs11_curve_secret_length(hhsm_curve_t curve)
{
    if(curve==HHSM_CURVE_X448) return 56U;
    if(curve==HHSM_CURVE_X25519) return 32U;
    return hhsm_ec_curve_bytes(curve);
}

static size_t hhsm_pkcs11_default_secret_length(const hhsm_mechanism_params_t *params,
        hhsm_curve_t curve)
{
    if((params!=NULL) && (params->output_length>0U)) return params->output_length;
    size_t curve_length=hhsm_pkcs11_curve_secret_length(curve);
    return (curve_length>0U)?curve_length:32U;
}

hhsm_error_t hhsm_pkcs11_object_derive(void *usr,void *session_usr,hhsm_session_id_t session_id,
        uint64_t base_handle,const hhsm_object_operation_request_t *request,
        const hhsm_object_template_t *derived_template,
        uint64_t *out_handle,hhsm_object_attributes_t *out_attributes)
{
    if((usr==NULL) || (request==NULL) || (derived_template==NULL) || (out_handle==NULL) || (out_attributes==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    *out_handle=0U;
    memset(out_attributes,0,sizeof(*out_attributes));
    hhsm_pkcs11_state_t *state=(hhsm_pkcs11_state_t *)usr;
    if(!hhsm_pkcs11_state_valid(state)) return HHSM_ERR_INVALID_HANDLE;
    if(!hhsm_struct_size_ok(derived_template->struct_size,sizeof(hhsm_object_template_t)))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    uint64_t now=hhsm_pkcs11_now(state);
    hhsm_pkcs11_session_t session;
    hhsm_error_t err=hhsm_pkcs11_require_session(state,session_usr,session_id,now,true,true,&session);
    if(err!=HHSM_OK) return err;
    hhsm_pkcs11_object_t base;
    err=hhsm_pkcs11_object_get_session(state,session_usr,session_id,session.ck_session,session.slot_id,base_handle,&base);
    if(err!=HHSM_OK) return err;
    hhsm_mechanism_params_t params;
    err=hhsm_pkcs11_resolve_request(request,&params);
    if(err!=HHSM_OK) return err;
    if(params.kind!=HHSM_OPERATION_KIND_DERIVE) return HHSM_ERR_INVALID_ARGUMENT;
    hhsm_mechanism_t mechanism=params.mechanism;
    err=hhsm_pkcs11_object_check_usage(&base,HHSM_OPERATION_KIND_DERIVE,mechanism);
    if(err!=HHSM_OK) return err;
    if(!hhsm_mech_params_policy_allows(&params,state->mechanism_policy)) return HHSM_ERR_POLICY;
    if(!hhsm_pkcs11_supports_mechanism(state,mechanism)) return HHSM_ERR_NOT_SUPPORTED;
    hhsm_pkcs11_object_t derived;
    memset(&derived,0,sizeof(derived));
    err=hhsm_pkcs11_normalize_metadata(derived_template,&derived);
    if(err!=HHSM_OK) return err;
    if(derived.object_class!=HHSM_OBJECT_CLASS_SECRET_KEY)
    {
        return HHSM_ERR_POLICY;
    }
    hhsm_curve_t derive_curve=HHSM_CURVE_NONE;
    if((mechanism==HHSM_MECH_ECDH)||(mechanism==HHSM_MECH_X25519)||(mechanism==HHSM_MECH_X448))
    {
        err=hhsm_pkcs11_object_curve(state,session.ck_session,base.ck_handle,&derive_curve);
        if(err!=HHSM_OK) return err;
        if((params.curve!=HHSM_CURVE_NONE)&&(params.curve!=derive_curve))
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        if((mechanism==HHSM_MECH_X25519)&&(derive_curve!=HHSM_CURVE_X25519))
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        if((mechanism==HHSM_MECH_X448)&&(derive_curve!=HHSM_CURVE_X448))
        {
            return HHSM_ERR_INVALID_ARGUMENT;
        }
        if((mechanism==HHSM_MECH_ECDH)&&(hhsm_ec_curve_bytes(derive_curve)==0U))
        {
            return HHSM_ERR_NOT_SUPPORTED;
        }
    }
    size_t value_length=hhsm_pkcs11_default_secret_length(&params,derive_curve);
    if((mechanism==HHSM_MECH_HKDF) && (params.output_length==0U))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if((value_length==0U) || (value_length>256U)) return HHSM_ERR_INVALID_ARGUMENT;
    derived.material_length=(uint32_t)value_length;
    hhsm_pkcs11_template_t *builder=(hhsm_pkcs11_template_t *)state->services.alloc(sizeof(*builder),state->services.mem_usr);
    hhsm_pkcs11_mech_holder_t *holder=(hhsm_pkcs11_mech_holder_t *)state->services.alloc(sizeof(*holder),state->services.mem_usr);
    uint8_t *peer_public=NULL;
    if((builder==NULL) || (holder==NULL))
    {
        if(builder!=NULL) state->services.free(builder,state->services.mem_usr);
        if(holder!=NULL) state->services.free(holder,state->services.mem_usr);
        return HHSM_ERR_NO_MEMORY;
    }
    hhsm_pkcs11_template_init(builder);
    memset(holder,0,sizeof(*holder));
    CK_MECHANISM mechanism_ck;
    memset(&mechanism_ck,0,sizeof(mechanism_ck));
    CK_MECHANISM_TYPE ckm=0U;
    if(mechanism==HHSM_MECH_HKDF)
    {
        CK_MECHANISM_TYPE hash_ckm=0U;
        hhsm_hash_algorithm_t hash=(params.hash!=HHSM_HASH_NONE)?params.hash:HHSM_HASH_SHA256;
        if(!hhsm_pkcs11_hash_to_ckm(hash,&hash_ckm))
        {
            err=HHSM_ERR_NOT_SUPPORTED;
        }
        else
        {
            ckm=CKM_HKDF_DERIVE;
            holder->mech.mechanism=ckm;
            memset(&holder->hkdf,0,sizeof(holder->hkdf));
            holder->hkdf.bExtract=CK_TRUE;
            holder->hkdf.bExpand=CK_TRUE;
            holder->hkdf.prfHashMechanism=hash_ckm;
            holder->hkdf.ulSaltType=((params.salt!=NULL)&&(params.salt_length>0U))?CKF_HKDF_SALT_DATA:CKF_HKDF_SALT_NULL;
            holder->hkdf.pSalt=(CK_BYTE_PTR)(uintptr_t)params.salt;
            holder->hkdf.ulSaltLen=(CK_ULONG)params.salt_length;
            holder->hkdf.hSaltKey=CK_INVALID_HANDLE;
            holder->hkdf.pInfo=(CK_BYTE_PTR)(uintptr_t)params.info;
            holder->hkdf.ulInfoLen=(CK_ULONG)params.info_length;
            holder->mech.pParameter=&holder->hkdf;
            holder->mech.ulParameterLen=(CK_ULONG)sizeof(holder->hkdf);
        }
    }
    else if((mechanism==HHSM_MECH_ECDH)||(mechanism==HHSM_MECH_X25519)||(mechanism==HHSM_MECH_X448))
    {
        if((request->input==NULL) || (request->input_length==0U))
        {
            err=HHSM_ERR_INVALID_ARGUMENT;
        }
        else
        {
            const uint8_t *public_data=request->input;
            size_t public_length=request->input_length;
            if(mechanism==HHSM_MECH_ECDH)
            {
                hhsm_curve_t curve=derive_curve;
                if(hhsm_asym_is_blob(public_data,public_length))
                {
                    hhsm_asym_blob_t blob;
                    if(!hhsm_asym_blob_parse(public_data,public_length,&blob) ||
                            blob.kind!=HHSM_ASYM_KIND_PUBLIC ||
                            (blob.algorithm!=(uint16_t)HHSM_MECH_ECDH && blob.algorithm!=(uint16_t)HHSM_MECH_ECDSA))
                    {
                        err=HHSM_ERR_INVALID_ARGUMENT;
                    }
                    else
                    {
                        const hhsm_asym_field_t *field=hhsm_asym_field_find(&blob,2);
                        hhsm_curve_t blob_curve=hhsm_asym_curve_from_key_blob(&blob);
                        if(field==NULL || blob_curve==HHSM_CURVE_NONE || blob_curve!=curve)
                        {
                            err=HHSM_ERR_INVALID_ARGUMENT;
                        }
                        else
                        {
                            public_data=field->data;
                            public_length=field->length;
                        }
                    }
                }
                if(err==HHSM_OK)
                {
                    size_t curve_bytes=hhsm_ec_curve_bytes(curve);
                    if(curve_bytes==0U || public_length!=(curve_bytes+1U) ||
                            (public_data[0]!=0x02U && public_data[0]!=0x03U))
                    {
                        err=HHSM_ERR_INVALID_ARGUMENT;
                    }
                    else
                    {
                        peer_public=(uint8_t *)state->services.alloc(1U+2U*curve_bytes,state->services.mem_usr);
                        if(peer_public==NULL)
                        {
                            err=HHSM_ERR_NO_MEMORY;
                        }
                        else
                        {
                            size_t uncompressed_length=0U;
                            if(!hhsm_ec_uncompress_public(curve,public_data,public_length,peer_public,
                                    1U+2U*curve_bytes,&uncompressed_length) || uncompressed_length!=(1U+2U*curve_bytes))
                            {
                                err=HHSM_ERR_INVALID_ARGUMENT;
                            }
                            else
                            {
                                holder->ecdh.kdf=CKD_NULL;
                                holder->ecdh.pSharedData=NULL;
                                holder->ecdh.ulSharedDataLen=0U;
                                holder->ecdh.pPublicData=peer_public;
                                holder->ecdh.ulPublicDataLen=(CK_ULONG)uncompressed_length;
                                holder->mech.mechanism=CKM_ECDH1_DERIVE;
                                holder->mech.pParameter=&holder->ecdh;
                                holder->mech.ulParameterLen=(CK_ULONG)sizeof(holder->ecdh);
                            }
                        }
                    }
                }
            }
            else
            {
                size_t expected=(mechanism==HHSM_MECH_X448)?56U:32U;
                if(public_length!=expected)
                {
                    err=HHSM_ERR_INVALID_ARGUMENT;
                }
                else
                {
                    holder->ecdh.kdf=CKD_NULL;
                    holder->ecdh.pSharedData=NULL;
                    holder->ecdh.ulSharedDataLen=0U;
                    holder->ecdh.pPublicData=(CK_BYTE_PTR)(uintptr_t)public_data;
                    holder->ecdh.ulPublicDataLen=(CK_ULONG)public_length;
                    holder->mech.mechanism=CKM_ECDH1_DERIVE;
                    holder->mech.pParameter=&holder->ecdh;
                    holder->mech.ulParameterLen=(CK_ULONG)sizeof(holder->ecdh);
                }
            }
        }
    }
    else
    {
        err=HHSM_ERR_NOT_SUPPORTED;
    }
    if(err==HHSM_OK)
    {
        CK_KEY_TYPE key_type=CKK_GENERIC_SECRET;
        if(!hhsm_pkcs11_key_type(HHSM_OBJECT_CLASS_SECRET_KEY,derived.algorithm,&key_type))
        {
            err=HHSM_ERR_NOT_SUPPORTED;
        }
        else
        {
            derived.algorithm=derived_template->algorithm;
            derived.usage=derived_template->usage;
            derived.flags=derived.flags;
            if(!hhsm_pkcs11_object_common_attrs(state,builder,&derived))
            {
                err=HHSM_ERR_INVALID_ARGUMENT;
            }
            else if(!hhsm_pkcs11_template_add_ulong(builder,CKA_VALUE_LEN,(CK_ULONG)value_length))
            {
                err=HHSM_ERR_INVALID_ARGUMENT;
            }
            else
            {
                CK_OBJECT_HANDLE new_ck=CK_INVALID_HANDLE;
                CK_RV rv=state->fn->C_DeriveKey!=NULL?
                    state->fn->C_DeriveKey(session.ck_session,&holder->mech,base.ck_handle,
                            builder->attrs,(CK_ULONG)builder->count,&new_ck):
                    CKR_FUNCTION_NOT_SUPPORTED;
                err=hhsm_pkcs11_map_rv(rv);
                if(err==HHSM_OK && new_ck==CK_INVALID_HANDLE) err=HHSM_ERR_PROVIDER_FAILURE;
                if(err==HHSM_OK)
                {
                    derived.ck_handle=new_ck;
                    derived.token_object=true;
                    derived.created_ms=now;
                    derived.modified_ms=now;
                    derived.generation=1U;
                    uint64_t new_handle=0U;
                    err=hhsm_pkcs11_object_alloc_handle(state,session.slot_id,&derived,&new_handle);
                    if(err==HHSM_OK)
                    {
                        err=hhsm_pkcs11_object_bind_session(state,new_handle,session_usr,session_id,new_ck,CK_INVALID_HANDLE);
                    }
                    if(err==HHSM_OK)
                    {
                        hhsm_pkcs11_object_t stored;
                        if(hhsm_pkcs11_object_get_session(state,session_usr,session_id,session.ck_session,session.slot_id,new_handle,&stored)==HHSM_OK)
                        {
                            *out_handle=new_handle;
                            hhsm_pkcs11_object_attributes(&stored,out_attributes);
                            hhsm_pkcs11_audit(state,HHSM_AUDIT_EVENT_OBJECT_CREATE,HHSM_OK,session.role,
                                    session.slot_id,session.token_id,session_id,stored.object_id,now);
                        }
                        else
                        {
                            err=HHSM_ERR_INVALID_HANDLE;
                        }
                    }
                    else if(state->fn->C_DestroyObject!=NULL)
                    {
                        (void)state->fn->C_DestroyObject(session.ck_session,new_ck);
                    }
                }
            }
        }
    }
    (void)mechanism_ck;
    if(peer_public!=NULL) state->services.free(peer_public,state->services.mem_usr);
    state->services.free(builder,state->services.mem_usr);
    state->services.free(holder,state->services.mem_usr);
    return err;
}

hhsm_error_t hhsm_pkcs11_object_stateful_sign(void *usr,void *session_usr,hhsm_session_id_t session_id,
        uint64_t handle,const hhsm_object_operation_request_t *request)
{
    if((usr==NULL) || (request==NULL) || (session_usr==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_pkcs11_state_t *state=(hhsm_pkcs11_state_t *)usr;
    if(!hhsm_pkcs11_state_valid(state)) return HHSM_ERR_INVALID_HANDLE;
    uint64_t now=hhsm_pkcs11_now(state);
    hhsm_pkcs11_session_t session;
    hhsm_error_t err=hhsm_pkcs11_require_session(state,session_usr,session_id,now,true,true,&session);
    if(err!=HHSM_OK) return err;
    hhsm_pkcs11_object_t object;
    err=hhsm_pkcs11_object_get_session(state,session_usr,session_id,session.ck_session,session.slot_id,handle,&object);
    if(err!=HHSM_OK) return err;
    hhsm_mechanism_params_t params;
    err=hhsm_pkcs11_resolve_request(request,&params);
    if(err!=HHSM_OK) return err;
    if((params.kind!=HHSM_OPERATION_KIND_SIGN) ||
            (!hhsm_mech_stateful_handles(params.mechanism)))
    {
        err=HHSM_ERR_NOT_SUPPORTED;
    }
    else
    {
        err=hhsm_pkcs11_object_check_usage(&object,params.kind,params.mechanism);
    }
    if((err==HHSM_OK) && (!hhsm_mech_params_policy_allows(&params,state->mechanism_policy)))
    {
        err=HHSM_ERR_POLICY;
    }
    if((err==HHSM_OK) && (!hhsm_pkcs11_supports_mechanism(state,params.mechanism)))
    {
        err=HHSM_ERR_NOT_SUPPORTED;
    }
    if((err==HHSM_OK) && (!hhsm_pkcs11_ext_has_stateful(state)))
    {
        err=HHSM_ERR_NOT_SUPPORTED;
    }
    if(err==HHSM_OK)
    {
        err=state->extension.stateful_sign(state->extension.usr,session_usr,session_id,handle,request);
    }
    if(err!=HHSM_OK)
    {
        if((request->output!=NULL) && (request->output_capacity>0U))
        {
            hsecure_zero(request->output,request->output_capacity);
        }
        if(request->output_length!=NULL) *request->output_length=0U;
    }
    hhsm_pkcs11_audit(state,HHSM_AUDIT_EVENT_OBJECT_USE,err,session.role,session.slot_id,
            session.token_id,session_id,object.object_id,now);
    return err;
}

hhsm_error_t hhsm_pkcs11_object_stateful_info(void *usr,void *session_usr,hhsm_session_id_t session_id,
        uint64_t handle,hhsm_stateful_signature_info_t *info)
{
    if((usr==NULL) || (session_usr==NULL) || (info==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    memset(info,0,sizeof(*info));
    info->struct_size=(uint32_t)sizeof(*info);
    hhsm_pkcs11_state_t *state=(hhsm_pkcs11_state_t *)usr;
    if(!hhsm_pkcs11_state_valid(state)) return HHSM_ERR_INVALID_HANDLE;
    uint64_t now=hhsm_pkcs11_now(state);
    hhsm_pkcs11_session_t session;
    hhsm_error_t err=hhsm_pkcs11_require_session(state,session_usr,session_id,now,true,true,&session);
    if(err!=HHSM_OK) return err;
    hhsm_pkcs11_object_t object;
    err=hhsm_pkcs11_object_get_session(state,session_usr,session_id,session.ck_session,session.slot_id,handle,&object);
    if(err!=HHSM_OK) return err;
    if((object.object_class!=HHSM_OBJECT_CLASS_PRIVATE_KEY) ||
            (!hhsm_mech_stateful_handles(object.algorithm)) ||
            (!hhsm_pkcs11_supports_mechanism(state,object.algorithm)) ||
            (!hhsm_pkcs11_ext_has_stateful(state)))
    {
        return HHSM_ERR_NOT_SUPPORTED;
    }
    err=state->extension.stateful_info(state->extension.usr,session_usr,session_id,handle,info);
    if(err!=HHSM_OK)
    {
        memset(info,0,sizeof(*info));
        info->struct_size=(uint32_t)sizeof(*info);
    }
    else
    {
        info->struct_size=(uint32_t)sizeof(*info);
        if(info->mechanism==HHSM_MECH_NONE)
        {
            info->mechanism=object.algorithm;
        }
    }
    return err;
}

static bool hhsm_pkcs11_hpke_params_valid(const hhsm_hpke_params_t *params)
{
    if(params==NULL) return false;
    if(!hhsm_struct_size_ok(params->struct_size,sizeof(hhsm_hpke_params_t)))
    {
        return false;
    }
    if(params->mode>HHSM_HPKE_MODE_AUTH_PSK) return false;
    if((params->kem_id!=HHSM_HPKE_KEM_P256) && (params->kem_id!=HHSM_HPKE_KEM_P384) &&
            (params->kem_id!=HHSM_HPKE_KEM_P521) && (params->kem_id!=HHSM_HPKE_KEM_X25519) &&
            (params->kem_id!=HHSM_HPKE_KEM_X448))
    {
        return false;
    }
    if((params->kdf_id!=HHSM_HPKE_KDF_SHA256) && (params->kdf_id!=HHSM_HPKE_KDF_SHA384) &&
            (params->kdf_id!=HHSM_HPKE_KDF_SHA512))
    {
        return false;
    }
    if((params->aead_id!=HHSM_HPKE_AEAD_AES128_GCM) && (params->aead_id!=HHSM_HPKE_AEAD_AES256_GCM) &&
            (params->aead_id!=HHSM_HPKE_AEAD_CHACHA20_POLY1305) &&
            (params->aead_id!=HHSM_HPKE_AEAD_EXPORT_ONLY))
    {
        return false;
    }
    if(((params->info==NULL)&&(params->info_length>0U)) ||
            ((params->psk==NULL)&&(params->psk_length>0U)) ||
            ((params->psk_id==NULL)&&(params->psk_id_length>0U)))
    {
        return false;
    }
    if(((params->mode==HHSM_HPKE_MODE_PSK)||(params->mode==HHSM_HPKE_MODE_AUTH_PSK)) &&
            ((params->psk==NULL)||(params->psk_length==0U)))
    {
        return false;
    }
    return true;
}

static hhsm_error_t hhsm_pkcs11_hpke_check_object(const hhsm_pkcs11_object_t *object,
        hhsm_operation_kind_t kind,bool allow_public,bool allow_private)
{
    if(object==NULL)
    {
        return HHSM_ERR_INVALID_HANDLE;
    }
    bool class_ok=((allow_public && (object->object_class==HHSM_OBJECT_CLASS_PUBLIC_KEY)) ||
                   (allow_private && (object->object_class==HHSM_OBJECT_CLASS_PRIVATE_KEY)));
    if(!class_ok)
    {
        return HHSM_ERR_POLICY;
    }
    return hhsm_pkcs11_object_check_usage(object,kind,HHSM_MECH_HPKE);
}

hhsm_error_t hhsm_pkcs11_ext_hpke_sender_setup(void *usr,void *session_usr,hhsm_session_id_t session_id,
        uint64_t recipient_handle,uint64_t sender_handle,const hhsm_hpke_params_t *params,
        uint8_t *enc,size_t enc_capacity,size_t *enc_length,void **out_context)
{
    if((usr==NULL) || (session_usr==NULL) || (params==NULL) || (enc_length==NULL) || (out_context==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    *enc_length=0U;
    *out_context=NULL;
    hhsm_pkcs11_state_t *state=(hhsm_pkcs11_state_t *)usr;
    if(!hhsm_pkcs11_state_valid(state)) return HHSM_ERR_INVALID_HANDLE;
    if(!hhsm_pkcs11_ext_has_hpke(state) || !hhsm_pkcs11_supports_mechanism(state,HHSM_MECH_HPKE))
    {
        if((enc!=NULL)&&(enc_capacity>0U)) hsecure_zero(enc,enc_capacity);
        *enc_length=0U;
        return HHSM_ERR_NOT_SUPPORTED;
    }
    if(!hhsm_pkcs11_hpke_params_valid(params) || ((enc==NULL)&&(enc_capacity>0U)))
    {
        if((enc!=NULL)&&(enc_capacity>0U)) hsecure_zero(enc,enc_capacity);
        *enc_length=0U;
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    uint64_t now=hhsm_pkcs11_now(state);
    hhsm_pkcs11_session_t session;
    hhsm_error_t err=hhsm_pkcs11_require_session(state,session_usr,session_id,now,true,true,&session);
    if(err!=HHSM_OK)
    {
        if((enc!=NULL)&&(enc_capacity>0U)) hsecure_zero(enc,enc_capacity);
        *enc_length=0U;
        return err;
    }
    hhsm_pkcs11_object_t recipient;
    err=hhsm_pkcs11_object_get_session(state,session_usr,session_id,session.ck_session,session.slot_id,recipient_handle,&recipient);
    if(err==HHSM_OK)
    {
        err=hhsm_pkcs11_hpke_check_object(&recipient,HHSM_OPERATION_KIND_ENCRYPT,true,true);
    }
    if((err==HHSM_OK) && (sender_handle!=0U))
    {
        hhsm_pkcs11_object_t sender;
        err=hhsm_pkcs11_object_get_session(state,session_usr,session_id,session.ck_session,session.slot_id,sender_handle,&sender);
        if(err==HHSM_OK)
        {
            err=hhsm_pkcs11_hpke_check_object(&sender,HHSM_OPERATION_KIND_DERIVE,false,true);
        }
    }
    if(err!=HHSM_OK)
    {
        if((enc!=NULL)&&(enc_capacity>0U)) hsecure_zero(enc,enc_capacity);
        *enc_length=0U;
        return err;
    }
    void *context=NULL;
    err=state->extension.hpke_sender_setup(state->extension.usr,session_usr,session_id,
            recipient_handle,sender_handle,params,enc,enc_capacity,enc_length,&context);
    if((err==HHSM_OK) && (context==NULL)) err=HHSM_ERR_PROVIDER_FAILURE;
    if((err==HHSM_OK) && (*enc_length>enc_capacity)) err=HHSM_ERR_PROVIDER_FAILURE;
    if(err!=HHSM_OK)
    {
        if((context!=NULL) && (state->extension.hpke_release!=NULL))
        {
            (void)state->extension.hpke_release(state->extension.usr,context);
        }
        if((enc!=NULL)&&(enc_capacity>0U)) hsecure_zero(enc,enc_capacity);
        *enc_length=0U;
        *out_context=NULL;
        return err;
    }
    *out_context=context;
    return HHSM_OK;
}

hhsm_error_t hhsm_pkcs11_ext_hpke_receiver_setup(void *usr,void *session_usr,hhsm_session_id_t session_id,
        uint64_t recipient_handle,uint64_t sender_handle,const hhsm_hpke_params_t *params,
        const uint8_t *enc,size_t enc_length,void **out_context)
{
    if((usr==NULL) || (session_usr==NULL) || (params==NULL) || (enc==NULL) ||
            (enc_length==0U) || (out_context==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    *out_context=NULL;
    hhsm_pkcs11_state_t *state=(hhsm_pkcs11_state_t *)usr;
    if(!hhsm_pkcs11_state_valid(state)) return HHSM_ERR_INVALID_HANDLE;
    if(!hhsm_pkcs11_ext_has_hpke(state) || !hhsm_pkcs11_supports_mechanism(state,HHSM_MECH_HPKE))
    {
        return HHSM_ERR_NOT_SUPPORTED;
    }
    if(!hhsm_pkcs11_hpke_params_valid(params))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    uint64_t now=hhsm_pkcs11_now(state);
    hhsm_pkcs11_session_t session;
    hhsm_error_t err=hhsm_pkcs11_require_session(state,session_usr,session_id,now,true,true,&session);
    if(err!=HHSM_OK) return err;
    hhsm_pkcs11_object_t recipient;
    err=hhsm_pkcs11_object_get_session(state,session_usr,session_id,session.ck_session,session.slot_id,recipient_handle,&recipient);
    if(err==HHSM_OK)
    {
        err=hhsm_pkcs11_hpke_check_object(&recipient,HHSM_OPERATION_KIND_DECRYPT,false,true);
    }
    if((err==HHSM_OK) && (sender_handle!=0U))
    {
        hhsm_pkcs11_object_t sender;
        err=hhsm_pkcs11_object_get_session(state,session_usr,session_id,session.ck_session,session.slot_id,sender_handle,&sender);
        if(err==HHSM_OK)
        {
            err=hhsm_pkcs11_hpke_check_object(&sender,HHSM_OPERATION_KIND_VERIFY,true,true);
        }
    }
    if(err!=HHSM_OK) return err;
    void *context=NULL;
    err=state->extension.hpke_receiver_setup(state->extension.usr,session_usr,session_id,
            recipient_handle,sender_handle,params,enc,enc_length,&context);
    if((err==HHSM_OK) && (context==NULL)) err=HHSM_ERR_PROVIDER_FAILURE;
    if(err!=HHSM_OK)
    {
        if((context!=NULL) && (state->extension.hpke_release!=NULL))
        {
            (void)state->extension.hpke_release(state->extension.usr,context);
        }
        *out_context=NULL;
        return err;
    }
    *out_context=context;
    return HHSM_OK;
}

static hhsm_error_t hhsm_pkcs11_hpke_context_common(void *usr,void *session_usr,
        hhsm_session_id_t session_id,void *context,uint64_t *out_now)
{
    if((usr==NULL) || (session_usr==NULL) || (context==NULL))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_pkcs11_state_t *state=(hhsm_pkcs11_state_t *)usr;
    if(!hhsm_pkcs11_state_valid(state)) return HHSM_ERR_INVALID_HANDLE;
    if(!hhsm_pkcs11_ext_has_hpke(state) || !hhsm_pkcs11_supports_mechanism(state,HHSM_MECH_HPKE))
    {
        return HHSM_ERR_NOT_SUPPORTED;
    }
    uint64_t now=hhsm_pkcs11_now(state);
    hhsm_pkcs11_session_t session;
    hhsm_error_t err=hhsm_pkcs11_require_session(state,session_usr,session_id,now,true,true,&session);
    if(err!=HHSM_OK) return err;
    if(out_now!=NULL) *out_now=now;
    return HHSM_OK;
}

hhsm_error_t hhsm_pkcs11_ext_hpke_seal(void *usr,void *session_usr,hhsm_session_id_t session_id,
        void *context,const uint8_t *aad,size_t aad_length,const uint8_t *plaintext,size_t plaintext_length,
        uint8_t *ciphertext,size_t ciphertext_capacity,size_t *ciphertext_length)
{
    if(ciphertext_length==NULL) return HHSM_ERR_INVALID_ARGUMENT;
    *ciphertext_length=0U;
    if(((aad==NULL)&&(aad_length>0U)) || ((plaintext==NULL)&&(plaintext_length>0U)) ||
            ((ciphertext==NULL)&&(ciphertext_capacity>0U)))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_error_t err=hhsm_pkcs11_hpke_context_common(usr,session_usr,session_id,context,NULL);
    if(err!=HHSM_OK) return err;
    hhsm_pkcs11_state_t *state=(hhsm_pkcs11_state_t *)usr;
    err=state->extension.hpke_seal(state->extension.usr,session_usr,session_id,context,
            aad,aad_length,plaintext,plaintext_length,ciphertext,ciphertext_capacity,ciphertext_length);
    if((err==HHSM_OK) && (*ciphertext_length>ciphertext_capacity))
    {
        err=HHSM_ERR_PROVIDER_FAILURE;
    }
    if(err!=HHSM_OK)
    {
        if((ciphertext!=NULL)&&(ciphertext_capacity>0U)) hsecure_zero(ciphertext,ciphertext_capacity);
        *ciphertext_length=0U;
    }
    return err;
}

hhsm_error_t hhsm_pkcs11_ext_hpke_open(void *usr,void *session_usr,hhsm_session_id_t session_id,
        void *context,const uint8_t *aad,size_t aad_length,const uint8_t *ciphertext,size_t ciphertext_length,
        uint8_t *plaintext,size_t plaintext_capacity,size_t *plaintext_length)
{
    if(plaintext_length==NULL) return HHSM_ERR_INVALID_ARGUMENT;
    *plaintext_length=0U;
    if((ciphertext==NULL) || (ciphertext_length==0U) ||
            ((aad==NULL)&&(aad_length>0U)) || ((plaintext==NULL)&&(plaintext_capacity>0U)))
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_error_t err=hhsm_pkcs11_hpke_context_common(usr,session_usr,session_id,context,NULL);
    if(err!=HHSM_OK) return err;
    hhsm_pkcs11_state_t *state=(hhsm_pkcs11_state_t *)usr;
    err=state->extension.hpke_open(state->extension.usr,session_usr,session_id,context,
            aad,aad_length,ciphertext,ciphertext_length,plaintext,plaintext_capacity,plaintext_length);
    if((err==HHSM_OK) && (*plaintext_length>plaintext_capacity))
    {
        err=HHSM_ERR_PROVIDER_FAILURE;
    }
    if(err!=HHSM_OK)
    {
        if((plaintext!=NULL)&&(plaintext_capacity>0U)) hsecure_zero(plaintext,plaintext_capacity);
        *plaintext_length=0U;
    }
    return err;
}

hhsm_error_t hhsm_pkcs11_ext_hpke_export(void *usr,void *session_usr,hhsm_session_id_t session_id,
        void *context,const uint8_t *exporter_context,size_t exporter_context_length,
        uint8_t *output,size_t output_capacity,size_t *output_length)
{
    if(output_length==NULL) return HHSM_ERR_INVALID_ARGUMENT;
    size_t requested=*output_length;
    if((exporter_context==NULL)&&(exporter_context_length>0U))
    {
        *output_length=0U;
        if((output!=NULL)&&(output_capacity>0U)) hsecure_zero(output,output_capacity);
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if((output==NULL)&&(output_capacity>0U))
    {
        *output_length=0U;
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    hhsm_error_t err=hhsm_pkcs11_hpke_context_common(usr,session_usr,session_id,context,NULL);
    if(err!=HHSM_OK)
    {
        *output_length=0U;
        if((output!=NULL)&&(output_capacity>0U)) hsecure_zero(output,output_capacity);
        return err;
    }
    if(requested==0U) requested=output_capacity;
    if(requested==0U)
    {
        *output_length=0U;
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    if((output==NULL)||(output_capacity<requested))
    {
        *output_length=0U;
        if((output!=NULL)&&(output_capacity>0U)) hsecure_zero(output,output_capacity);
        return HHSM_ERR_BUFFER_TOO_SMALL;
    }
    hhsm_pkcs11_state_t *state=(hhsm_pkcs11_state_t *)usr;
    *output_length=requested;
    err=state->extension.hpke_export(state->extension.usr,session_usr,session_id,context,
            exporter_context,exporter_context_length,output,output_capacity,output_length);
    if((err==HHSM_OK) && (*output_length>output_capacity))
    {
        err=HHSM_ERR_PROVIDER_FAILURE;
    }
    if(err!=HHSM_OK)
    {
        if((output!=NULL)&&(output_capacity>0U)) hsecure_zero(output,output_capacity);
        *output_length=0U;
    }
    return err;
}

hhsm_error_t hhsm_pkcs11_ext_hpke_release(void *usr,void *context)
{
    if(usr==NULL) return HHSM_ERR_INVALID_ARGUMENT;
    hhsm_pkcs11_state_t *state=(hhsm_pkcs11_state_t *)usr;
    if(!hhsm_pkcs11_state_valid(state)) return HHSM_ERR_INVALID_HANDLE;
    if(!hhsm_pkcs11_ext_has_hpke(state))
    {
        return HHSM_ERR_NOT_SUPPORTED;
    }
    if(context==NULL) return HHSM_ERR_INVALID_ARGUMENT;
    return state->extension.hpke_release(state->extension.usr,context);
}

#endif // HHSM_PKCS11_ENABLE
