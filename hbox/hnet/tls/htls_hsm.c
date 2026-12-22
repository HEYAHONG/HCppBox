/***************************************************************
 * Name:      htls_hsm.c
 * Purpose:   实现htls的HSM密钥句柄绑定与私钥运算分派
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-21
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
/* 本文件由htls.c包含,不单独编译。 */
#include "htls_internal.h"

static bool htls_hsm_config_has_binding(const htls_tls_config_t *config)
{
    return (config!=NULL) && (config->hsm_key!=NULL);
}

static void htls_hsm_record_error(htls_context_t *context,hhsm_error_t error)
{
    if(context==NULL)
    {
        return;
    }
    if(error==HHSM_OK)
    {
        context->hsm_error=HHSM_OK;
        context->flags.hsm_pending=false;
        return;
    }
    context->hsm_error=error;
    if(error==HHSM_ERR_OPERATION_PENDING)
    {
        context->flags.hsm_pending=true;
        htls_set_error(context,HTLS_ERROR_HSM_PENDING);
    }
    else
    {
        htls_set_error(context,HTLS_ERROR_HSM);
    }
#if HTLS_ENABLE_OPS_HOOKS
    htls_ops_emit_hsm_error(context,(uint32_t)error,error==HHSM_ERR_OPERATION_PENDING);
#endif
}

static bool htls_hsm_context_ready(htls_context_t *context)
{
    if(context==NULL)
    {
        return false;
    }
    if(!htls_hsm_config_has_binding(&context->htls_tls_config))
    {
        return false;
    }
    if(!hx509_hsm_key_binding_valid(context->htls_tls_config.hsm_key))
    {
        htls_hsm_record_error(context,HHSM_ERR_INVALID_ARGUMENT);
        return false;
    }
    return true;
}

static hhsm_curve_t htls_hsm_curve_from_named_curve(uint16_t named_curve)
{
    switch(named_curve)
    {
    case HTLS_NAMED_CURVE_SECP224R1:
        return HHSM_CURVE_SECP224R1;
    case HTLS_NAMED_CURVE_SECP256R1:
        return HHSM_CURVE_P256;
    case HTLS_NAMED_CURVE_SECP384R1:
        return HHSM_CURVE_SECP384R1;
    case HTLS_NAMED_CURVE_SECP521R1:
        return HHSM_CURVE_P521;
    case HTLS_NAMED_CURVE_SECP256K1:
        return HHSM_CURVE_SECP256K1;
    case HTLS_NAMED_CURVE_BRAINPOOLP256R1:
    case HTLS_NAMED_CURVE_BRAINPOOLP256R1_TLS13:
        return HHSM_CURVE_BRAINPOOL_P256R1;
    case HTLS_NAMED_CURVE_BRAINPOOLP384R1:
    case HTLS_NAMED_CURVE_BRAINPOOLP384R1_TLS13:
        return HHSM_CURVE_BRAINPOOL_P384R1;
    case HTLS_NAMED_CURVE_BRAINPOOLP512R1:
    case HTLS_NAMED_CURVE_BRAINPOOLP512R1_TLS13:
        return HHSM_CURVE_BRAINPOOL_P512R1;
    case HTLS_NAMED_CURVE_X25519:
        return HHSM_CURVE_X25519;
    case HTLS_NAMED_CURVE_X448:
        return HHSM_CURVE_X448;
    default:
        break;
    }
    return HHSM_CURVE_NONE;
}

static bool htls_tls_sign_key(htls_context_t *context,hx509_signature_algorithm_t algorithm,
                              const uint8_t *tbs,size_t tbs_length,hx509_private_key_t *key,
                              uint8_t *signature,size_t *signature_length)
{
    if((context==NULL) || (key==NULL) || (signature==NULL) || (signature_length==NULL))
    {
        return false;
    }
    if(htls_hsm_config_has_binding(&context->htls_tls_config) && (key->hsm_key==NULL))
    {
        key->hsm_key=context->htls_tls_config.hsm_key;
    }
    if(key->hsm_key!=NULL)
    {
        if(!htls_hsm_context_ready(context) || !hx509_hsm_key_binding_valid(key->hsm_key))
        {
            if(context->hsm_error==HHSM_OK)
            {
                htls_hsm_record_error(context,HHSM_ERR_INVALID_ARGUMENT);
            }
            if(*signature_length>0)
            {
                htls_secure_zero(signature,*signature_length);
            }
            *signature_length=0;
            return false;
        }
        hhsm_error_t error=hx509_hsm_tbs_sign(algorithm,tbs,tbs_length,key,signature,signature_length);
        if(error==HHSM_OK)
        {
            htls_hsm_record_error(context,HHSM_OK);
            return true;
        }
        htls_hsm_record_error(context,error);
        return false;
    }
    return hx509_tbs_sign(algorithm,tbs,tbs_length,key,signature,signature_length);
}

static bool htls_hsm_sign_pq(htls_context_t *context,htls_pq_signature_algorithm_t algorithm,
                             const uint8_t *message,size_t message_length,
                             uint8_t *signature,size_t *signature_length)
{
    if((context==NULL) || (signature==NULL) || (signature_length==NULL))
    {
        return false;
    }
    size_t capacity=*signature_length;
    if(!htls_hsm_context_ready(context))
    {
        htls_secure_zero(signature,capacity);
        *signature_length=0;
        return false;
    }
    hx509_private_key_t key;
    memset(&key,0,sizeof(key));
    key.hsm_key=context->htls_tls_config.hsm_key;
    hx509_signature_algorithm_t hx509_algorithm=htls_pq_hx509_algorithm(algorithm);
    if(hx509_algorithm==HX509_SIGNATURE_ALGORITHM_UNKNOWN)
    {
        htls_hsm_record_error(context,HHSM_ERR_NOT_SUPPORTED);
        htls_secure_zero(signature,capacity);
        *signature_length=0;
        return false;
    }
    hhsm_error_t error=hx509_hsm_tbs_sign(hx509_algorithm,message,message_length,&key,signature,signature_length);
    if(error==HHSM_OK)
    {
        htls_hsm_record_error(context,HHSM_OK);
        return true;
    }
    htls_secure_zero(signature,capacity);
    htls_hsm_record_error(context,error);
    return false;
}

static bool htls_hsm_sign_stateful(htls_context_t *context,const uint8_t *message,size_t message_length,
                                   uint8_t *signature,size_t *signature_length)
{
    if((context==NULL) || (signature==NULL) || (signature_length==NULL))
    {
        return false;
    }
    size_t capacity=*signature_length;
    if(!htls_hsm_context_ready(context))
    {
        htls_secure_zero(signature,capacity);
        *signature_length=0;
        return false;
    }
    if(!htls_hsm_config_has_binding(&context->htls_tls_config)
            || (context->htls_tls_config.hsm_stateful_algorithm==HTLS_HSM_STATEFUL_NONE))
    {
        htls_hsm_record_error(context,HHSM_ERR_POLICY);
        htls_secure_zero(signature,capacity);
        *signature_length=0;
        return false;
    }
    const hx509_hsm_key_binding_t *binding=context->htls_tls_config.hsm_key;
    hhsm_object_attributes_t attributes;
    memset(&attributes,0,sizeof(attributes));
    hhsm_error_t error=hhsm_object_get_attributes(binding->key,&attributes);
    if(error==HHSM_OK)
    {
        hhsm_mechanism_t expected=HHSM_MECH_NONE;
        switch(context->htls_tls_config.hsm_stateful_algorithm)
        {
        case HTLS_HSM_STATEFUL_LMS:
            expected=HHSM_MECH_LMS;
            break;
        case HTLS_HSM_STATEFUL_HSS:
            expected=HHSM_MECH_HSS;
            break;
        case HTLS_HSM_STATEFUL_XMSS:
            expected=HHSM_MECH_XMSS;
            break;
        default:
            break;
        }
        if((expected==HHSM_MECH_NONE) || (attributes.algorithm!=expected))
        {
            error=HHSM_ERR_POLICY;
        }
    }
    if(error==HHSM_OK)
    {
        hhsm_mechanism_params_t params;
        hhsm_mechanism_params_init(&params);
        params.mechanism=attributes.algorithm;
        params.kind=HHSM_OPERATION_KIND_SIGN;
        error=hx509_hsm_stateful_sign(binding,attributes.algorithm,message,message_length,
                                      &params,signature,signature_length);
    }
    if(error==HHSM_OK)
    {
        htls_hsm_record_error(context,HHSM_OK);
        return true;
    }
    htls_secure_zero(signature,capacity);
    *signature_length=0;
    htls_hsm_record_error(context,error);
    return false;
}

static bool htls_hsm_sign_gost(htls_context_t *context,bool is512,const uint8_t *message,size_t message_length,
                               uint8_t *signature,size_t *signature_length)
{
    if((context==NULL) || (signature==NULL) || (signature_length==NULL))
    {
        return false;
    }
    size_t capacity=*signature_length;
    if(!htls_hsm_context_ready(context))
    {
        htls_secure_zero(signature,capacity);
        *signature_length=0;
        return false;
    }
    size_t expected=(is512?64U:32U)*2U;
    if(capacity<expected)
    {
        htls_hsm_record_error(context,HHSM_ERR_BUFFER_TOO_SMALL);
        htls_secure_zero(signature,capacity);
        *signature_length=0;
        return false;
    }
    hhsm_mechanism_params_t params;
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_GOST_R3410_2012;
    params.kind=HHSM_OPERATION_KIND_SIGN;
    params.flags=HHSM_PARAM_FLAG_RAW_SIGNATURE;
    params.curve=HHSM_CURVE_NONE;
    size_t output_length=0;
    hhsm_error_t error=hx509_hsm_key_use(context->htls_tls_config.hsm_key,
                                         HHSM_OPERATION_KIND_SIGN,&params,
                                         message,message_length,NULL,0,
                                         signature,capacity,&output_length);
    if((error==HHSM_OK) && (output_length!=expected))
    {
        error=HHSM_ERR_PROVIDER_FAILURE;
    }
    if(error==HHSM_OK)
    {
        *signature_length=output_length;
        htls_hsm_record_error(context,HHSM_OK);
        return true;
    }
    htls_secure_zero(signature,capacity);
    htls_hsm_record_error(context,error);
    *signature_length=0;
    return false;
}

static bool htls_hsm_rsa_modulus_length(const htls_tls_config_t *config,size_t *modulus_length)
{
    if((config==NULL) || (modulus_length==NULL))
    {
        return false;
    }
    *modulus_length=0;
    if((config->rsa_n!=NULL) && (config->rsa_n_length>0)
            && htls_rsa_key_size(config->rsa_n,config->rsa_n_length,modulus_length)
            && (*modulus_length>0))
    {
        return true;
    }
    const uint8_t *leaf=config->certificate;
    size_t leaf_length=config->certificate_length;
    if((config->certificate_chain!=NULL) && (config->certificate_chain_count>0))
    {
        leaf=config->certificate_chain[0].der;
        leaf_length=config->certificate_chain[0].length;
    }
    if((leaf==NULL) || (leaf_length==0))
    {
        return false;
    }
    hasn1_file_pem_object_t certificate_object;
    if(!hasn1_file_pem_parse_object(leaf,leaf_length,"CERTIFICATE",&certificate_object,NULL,NULL)
            || (certificate_object.type!=HASN1_FILE_PEM_OBJECT_TYPE_CERTIFICATE))
    {
        return false;
    }
    const hasn1_file_pem_slice_t *spki=&certificate_object.data.certificate.subject_public_key_info;
    hasn1_file_pem_object_t key_object;
    if(!hasn1_file_pem_parse_object(spki->data,spki->length,"PUBLIC KEY",&key_object,NULL,NULL)
            || (key_object.type!=HASN1_FILE_PEM_OBJECT_TYPE_PUBLIC_KEY)
            || (key_object.data.pkey.algorithm_type!=HASN1_FILE_PEM_PKEY_ALGORITHM_RSA))
    {
        return false;
    }
    const hasn1_file_pem_slice_t *modulus=&key_object.data.rsa_public_key.modulus;
    if((modulus->data==NULL) || (modulus->length==0))
    {
        return false;
    }
    const uint8_t *data=modulus->data;
    size_t data_length=modulus->length;
    if(data[0]==0x02)
    {
        hasn1_ber_type_t type;
        hasn1_ber_length_t ber_length;
        size_t type_length=hasn1_ber_type_get(&type,modulus->data,modulus->length);
        size_t length_length=hasn1_ber_length_get(&ber_length,modulus->data,modulus->length);
        size_t header_length=type_length+length_length;
        if((type_length>0) && (length_length>0) && (header_length<=modulus->length)
                && (ber_length.length==(uint64_t)(modulus->length-header_length)))
        {
            data=modulus->data+header_length;
            data_length=(size_t)ber_length.length;
        }
    }
    while((data_length>0) && (data[0]==0))
    {
        data++;
        data_length--;
    }
    if(data_length==0)
    {
        return false;
    }
    *modulus_length=data_length;
    return true;
}

static bool htls_hsm_rsa_decrypt_premaster(htls_context_t *context,const uint8_t *cipher,size_t cipher_length,
                                           uint8_t *premaster,hhsm_error_t *error_out)
{
    if(error_out!=NULL)
    {
        *error_out=HHSM_ERR_INVALID_ARGUMENT;
    }
    if((context==NULL) || (cipher==NULL) || (premaster==NULL))
    {
        return false;
    }
    if(!htls_hsm_context_ready(context))
    {
        if(error_out!=NULL)
        {
            *error_out=context->hsm_error;
        }
        return false;
    }
    hhsm_mechanism_params_t params;
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_RSA_PKCS1_V15;
    params.kind=HHSM_OPERATION_KIND_DECRYPT;
    uint8_t plaintext[64];
    size_t plaintext_length=0;
    memset(plaintext,0,sizeof(plaintext));
    hhsm_error_t error=hx509_hsm_key_decrypt(context->htls_tls_config.hsm_key,&params,
                                             cipher,cipher_length,
                                             plaintext,sizeof(plaintext),&plaintext_length);
    if((error==HHSM_OK) && (plaintext_length!=48U))
    {
        error=HHSM_ERR_AUTHENTICATION;
    }
    bool padding_failure=(error==HHSM_ERR_AUTHENTICATION);
    if(error==HHSM_ERR_INVALID_ARGUMENT)
    {
        size_t modulus_length=0;
        if(htls_hsm_rsa_modulus_length(&context->htls_tls_config,&modulus_length)
                && (modulus_length>0) && (cipher_length!=modulus_length))
        {
            error=HHSM_ERR_AUTHENTICATION;
            padding_failure=true;
        }
    }
    if(error==HHSM_OK)
    {
        memcpy(premaster,plaintext,48U);
        htls_hsm_record_error(context,HHSM_OK);
    }
    else
    {
        htls_secure_zero(premaster,48U);
        if(!padding_failure)
        {
            htls_hsm_record_error(context,error);
        }
    }
    htls_secure_zero(plaintext,sizeof(plaintext));
    if(error_out!=NULL)
    {
        *error_out=error;
    }
    return error==HHSM_OK;
}

static bool htls_hsm_ecdh(htls_context_t *context,uint16_t named_curve,
                          const uint8_t *peer_compressed,size_t peer_compressed_length,
                          uint8_t *shared,size_t *shared_length)
{
    if((context==NULL) || (shared==NULL) || (shared_length==NULL))
    {
        return false;
    }
    size_t capacity=*shared_length;
    if(!htls_hsm_context_ready(context))
    {
        htls_secure_zero(shared,capacity);
        *shared_length=0;
        return false;
    }
    hhsm_curve_t curve=htls_hsm_curve_from_named_curve(named_curve);
    if(curve==HHSM_CURVE_NONE)
    {
        htls_hsm_record_error(context,HHSM_ERR_NOT_SUPPORTED);
        htls_secure_zero(shared,capacity);
        *shared_length=0;
        return false;
    }
    hhsm_mechanism_params_t params;
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_ECDH;
    params.kind=HHSM_OPERATION_KIND_DERIVE;
    params.curve=curve;
    size_t output_length=0;
    hhsm_error_t error=hx509_hsm_key_agree(context->htls_tls_config.hsm_key,&params,
                                          peer_compressed,peer_compressed_length,
                                          shared,capacity,&output_length);
    if(error==HHSM_OK)
    {
        size_t expected=htls_ec_field_bytes(named_curve);
        if(output_length!=expected)
        {
            htls_secure_zero(shared,capacity);
            error=HHSM_ERR_PROVIDER_FAILURE;
        }
        else
        {
            *shared_length=output_length;
            htls_hsm_record_error(context,HHSM_OK);
            return true;
        }
    }
    htls_secure_zero(shared,capacity);
    htls_hsm_record_error(context,error);
    *shared_length=0;
    return false;
}

static bool htls_hsm_dh_derive(htls_context_t *context,
                               const uint8_t *prime,size_t prime_length,
                               const uint8_t *generator,size_t generator_length,
                               const uint8_t *peer_public,size_t peer_public_length,
                               uint8_t *shared,size_t *shared_length)
{
    if((context==NULL) || (shared==NULL) || (shared_length==NULL))
    {
        return false;
    }
    size_t capacity=*shared_length;
    if(!htls_hsm_context_ready(context))
    {
        htls_secure_zero(shared,capacity);
        *shared_length=0;
        return false;
    }
    hhsm_mechanism_params_t params;
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_DH;
    params.kind=HHSM_OPERATION_KIND_DERIVE;
    params.dh_p=prime;
    params.dh_p_length=prime_length;
    params.dh_g=generator;
    params.dh_g_length=generator_length;
    size_t output_length=0;
    hhsm_error_t error=hx509_hsm_key_agree(context->htls_tls_config.hsm_key,&params,
                                          peer_public,peer_public_length,
                                          shared,capacity,&output_length);
    if(error==HHSM_OK)
    {
        *shared_length=output_length;
        htls_hsm_record_error(context,HHSM_OK);
        return true;
    }
    htls_secure_zero(shared,capacity);
    htls_hsm_record_error(context,error);
    *shared_length=0;
    return false;
}

static bool htls_hsm_gost_vko(htls_context_t *context,
                              const uint8_t *peer_public,size_t peer_public_length,
                              const uint8_t *ukm,size_t ukm_length,
                              uint8_t *output,size_t *output_length)
{
    if((context==NULL) || (output==NULL) || (output_length==NULL))
    {
        return false;
    }
    size_t capacity=*output_length;
    if(!htls_hsm_context_ready(context))
    {
        htls_secure_zero(output,capacity);
        *output_length=0;
        return false;
    }
    hhsm_mechanism_params_t params;
    hhsm_mechanism_params_init(&params);
    params.mechanism=HHSM_MECH_GOST_VKO;
    params.kind=HHSM_OPERATION_KIND_DERIVE;
    params.curve=HHSM_CURVE_NONE;
    params.ukm=ukm;
    params.ukm_length=ukm_length;
    size_t result_length=0;
    hhsm_error_t error=hx509_hsm_key_agree(context->htls_tls_config.hsm_key,&params,
                                          peer_public,peer_public_length,
                                          output,capacity,&result_length);
    if(error==HHSM_OK)
    {
        *output_length=result_length;
        htls_hsm_record_error(context,HHSM_OK);
        return true;
    }
    htls_secure_zero(output,capacity);
    htls_hsm_record_error(context,error);
    *output_length=0;
    return false;
}

static bool htls_hsm_gost_keg(htls_context_t *context,const hgost_curve_t *curve,
                              const uint8_t *peer_public_key,const uint8_t hash[32],
                              uint8_t output[64])
{
    if((context==NULL) || (curve==NULL) || (peer_public_key==NULL) || (hash==NULL) || (output==NULL))
    {
        return false;
    }
    uint8_t ukm[16];
    htls_gost_keg_ukm(hash,ukm);
    bool ok=false;
    if(curve->bytes==32)
    {
        uint8_t vko[32];
        size_t vko_length=sizeof(vko);
        if(htls_hsm_gost_vko(context,peer_public_key,2U*curve->bytes,ukm,sizeof(ukm),vko,&vko_length)
                && (vko_length==sizeof(vko)))
        {
            ok=hgost_kdf_tree_gost3411_2012_256(vko,(const uint8_t *)"kdf tree",8,hash+16,8,1,output,64);
        }
        htls_secure_zero(vko,sizeof(vko));
    }
    else
    {
        size_t vko_length=64U;
        ok=htls_hsm_gost_vko(context,peer_public_key,2U*curve->bytes,ukm,sizeof(ukm),output,&vko_length)
           && (vko_length==64U);
    }
    htls_secure_zero(ukm,sizeof(ukm));
    if(!ok) htls_secure_zero(output,64U);
    return ok;
}

static bool htls_hsm_gost_keg_28147(htls_context_t *context,const hgost_curve_t *curve,
                                    const uint8_t *peer_public_key,const uint8_t hash[32],
                                    uint8_t key[32])
{
    if((context==NULL) || (curve==NULL) || (peer_public_key==NULL) || (hash==NULL) || (key==NULL))
    {
        return false;
    }
    uint8_t vko[32];
    size_t vko_length=sizeof(vko);
    bool ok=htls_hsm_gost_vko(context,peer_public_key,2U*curve->bytes,hash,8U,vko,&vko_length)
            && (vko_length==sizeof(vko))
            && hgost28147_cp_diversify(vko,hash,key);
    htls_secure_zero(vko,sizeof(vko));
    if(!ok) htls_secure_zero(key,32U);
    return ok;
}

static bool htls_hsm_stateful_verify_spki(const uint8_t *spki,size_t spki_length,uint16_t scheme,
                                          const uint8_t *signature,size_t signature_length,
                                          const uint8_t *message,size_t message_length)
{
    if((spki==NULL) || (spki_length==0) || (signature==NULL)
            || ((message==NULL) && (message_length>0)))
    {
        return false;
    }
    hasn1_file_pem_object_t key_object;
    if(!hasn1_file_pem_parse_object(spki,spki_length,"PUBLIC KEY",&key_object,NULL,NULL)
            || (key_object.type!=HASN1_FILE_PEM_OBJECT_TYPE_PUBLIC_KEY))
    {
        return false;
    }
    const uint8_t *public_key=NULL;
    size_t public_key_length=0;
    if(!htls_bit_string_value(&key_object.data.pkey.public_key,&public_key,&public_key_length)
            || (public_key==NULL) || (public_key_length==0))
    {
        return false;
    }
    if(message==NULL)
    {
        message=(const uint8_t *)"";
    }
    switch(scheme)
    {
    case HTLS_SIGNATURE_SCHEME_HSM_LMS:
        return hlms_verify(signature,signature_length,message,message_length,public_key,public_key_length);
    case HTLS_SIGNATURE_SCHEME_HSM_HSS:
        return hhss_verify(signature,signature_length,message,message_length,public_key,public_key_length);
    case HTLS_SIGNATURE_SCHEME_HSM_XMSS:
        return hxmss_verify(signature,signature_length,message,message_length,public_key,public_key_length);
    default:
        break;
    }
    return false;
}
