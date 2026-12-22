/***************************************************************
 * Name:      htls_tls.c
 * Purpose:   实现htls接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-04
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "htls_internal.h"
#include "htls_lock.c"
#include "htls_heap.c"

#include "htls_net.c"
#include "htls_bio.h"
#include "htls_bio.c"
#include "htls_ops.c"
#include "htls_util.c"
#include "htls_gost.c"
static bool htls_hsm_dh_derive(htls_context_t *context,
                               const uint8_t *prime,size_t prime_length,
                               const uint8_t *generator,size_t generator_length,
                               const uint8_t *peer_public,size_t peer_public_length,
                               uint8_t *shared,size_t *shared_length);
static bool htls_hsm_ecdh(htls_context_t *context,uint16_t named_curve,
                          const uint8_t *peer_compressed,size_t peer_compressed_length,
                          uint8_t *shared,size_t *shared_length);
#include "htls_crypto.c"
#include "htls_hsm.c"
#include "htls_persist.c"
#include "htls_srp.c"
#include "htls_ech.c"
#include "htls_session.c"
#include "htls_certificate.c"
#include "htls_certstore.c"
#include "htls_record.c"
#include "htls_handshake.c"
#include "htls_tls_config.c"
#include "htls_credentials.c"

static bool htls_tls_config_get_certificate_info_ex(const htls_tls_config_t *config,uint8_t *certificate_key_type,uint16_t *certificate_ec_named_curve,htls_rsa_pss_info_t *certificate_pss,htls_pq_signature_algorithm_t *certificate_pq_algorithm,htls_tls_rsa_key_cache_t *cache,bool validate_private_key)
{
    *certificate_key_type=HTLS_CERTIFICATE_KEY_NONE;
    *certificate_ec_named_curve=0;
    memset(certificate_pss,0,sizeof(*certificate_pss));
    if(certificate_pq_algorithm!=NULL)
    {
        *certificate_pq_algorithm=HTLS_PQ_SIGNATURE_ALGORITHM_NONE;
    }
    bool is_server=(config->role==HTLS_ROLE_SERVER);
    const uint8_t *leaf_certificate=config->certificate;
    size_t leaf_certificate_length=config->certificate_length;
    bool has_certificate=(config->certificate_chain_count>0)
                         || ((leaf_certificate!=NULL) && (leaf_certificate_length>0));
    if(!is_server && !has_certificate)
    {
        return true;
    }
    if(is_server && !has_certificate
            && (htls_tls_config_has_psk(config) || (config->srp_verifier_callback!=NULL)))
    {
        return true;
    }
    bool hsm_key=(config->hsm_key!=NULL);
    if(hsm_key && !hx509_hsm_key_binding_valid(config->hsm_key))
    {
        return false;
    }
    if(config->certificate_chain_count>0)
    {
        if((config->certificate_chain==NULL) || (config->certificate_chain[0].der==NULL) || (config->certificate_chain[0].length==0))
        {
            return false;
        }
        leaf_certificate=config->certificate_chain[0].der;
        leaf_certificate_length=config->certificate_chain[0].length;
    }
    if((leaf_certificate==NULL) || (leaf_certificate_length==0))
    {
        return false;
    }
    hasn1_file_pem_object_t certificate_object;
    if(!hasn1_file_pem_parse_object(leaf_certificate,leaf_certificate_length,"CERTIFICATE",&certificate_object,NULL,NULL)
            || (certificate_object.type!=HASN1_FILE_PEM_OBJECT_TYPE_CERTIFICATE))
    {
        return false;
    }
    const hasn1_file_pem_slice_t *spki=&certificate_object.data.certificate.subject_public_key_info;
    hasn1_file_pem_object_t key_object;
    if(!hasn1_file_pem_parse_object(spki->data,spki->length,"PUBLIC KEY",&key_object,NULL,NULL)
            || (key_object.type!=HASN1_FILE_PEM_OBJECT_TYPE_PUBLIC_KEY))
    {
        return false;
    }
    hasn1_file_pem_pkey_algorithm_t algorithm_type=key_object.data.pkey.algorithm_type;
    htls_pq_signature_algorithm_t pq_algorithm=htls_pq_from_asn1_pkey(algorithm_type);
    if(pq_algorithm!=HTLS_PQ_SIGNATURE_ALGORITHM_NONE)
    {
        size_t expected_length=0;
        bool key_ok=false;
        if(hsm_key)
        {
            key_ok=(config->pq_signature_algorithm==HTLS_PQ_SIGNATURE_ALGORITHM_NONE)
                   || (config->pq_signature_algorithm==pq_algorithm);
        }
        else
        {
            key_ok=(config->pq_signature_algorithm==pq_algorithm)
                   && (config->pq_private_key!=NULL)
                   && htls_pq_secret_key_size(pq_algorithm,&expected_length)
                   && (config->pq_private_key_length==expected_length);
        }
        if(!key_ok)
        {
            return false;
        }
        if(certificate_pq_algorithm!=NULL)
        {
            *certificate_pq_algorithm=pq_algorithm;
        }
        *certificate_key_type=HTLS_CERTIFICATE_KEY_PQ;
        return true;
    }
    if(algorithm_type==HASN1_FILE_PEM_PKEY_ALGORITHM_RSA)
    {
        if(validate_private_key && !hsm_key)
        {
            htls_rsa_private_key_view_t view;
            if(!htls_rsa_private_key_view_build(config->rsa_n,config->rsa_n_length,
                                                config->rsa_e,config->rsa_e_length,
                                                config->rsa_d,config->rsa_d_length,
                                                config->rsa_p,config->rsa_p_length,
                                                config->rsa_q,config->rsa_q_length,
                                                config->rsa_dp,config->rsa_dp_length,
                                                config->rsa_dq,config->rsa_dq_length,
                                                config->rsa_qinv,config->rsa_qinv_length,
                                                &view))
            {
                return false;
            }
            if(view.has_crt)
            {
                bool crt_ok=false;
                bool crt_checked=false;
                if(cache!=NULL)
                {
                    uint8_t digest[32];
                    if(!htls_rsa_private_key_view_digest(&view,digest))
                    {
                        return false;
                    }
                    if(cache->digest_set && htls_secure_equal(cache->digest,digest,sizeof(digest)))
                    {
                        if(!cache->valid)
                        {
                            return false;
                        }
                        crt_checked=true;
                    }
                    else
                    {
                        crt_ok=htls_rsa_private_key_crt_validate(&view);
                        memcpy(cache->digest,digest,sizeof(digest));
                        cache->digest_set=true;
                        cache->valid=crt_ok;
                        if(!crt_ok)
                        {
                            return false;
                        }
                        crt_checked=true;
                    }
                }
                if(!crt_checked && !htls_rsa_private_key_crt_validate(&view))
                {
                    return false;
                }
            }
        }
        if(htls_pss_info_from_algorithm(&key_object.data.pkey.algorithm,certificate_pss))
        {
            if(certificate_pss->flags.has_parameters)
            {
                if((certificate_pss->htls_tls_hash==0) || (htls_pss_pss_scheme(certificate_pss->htls_tls_hash)==0))
                {
                    return false;
                }
            }
            *certificate_key_type=HTLS_CERTIFICATE_KEY_RSA_PSS;
        }
        else
        {
            *certificate_key_type=HTLS_CERTIFICATE_KEY_RSA;
        }
        return true;
    }
    if(algorithm_type==HASN1_FILE_PEM_PKEY_ALGORITHM_EC)
    {
        uint16_t named_curve=htls_ec_curve_from_algorithm(&key_object.data.pkey.algorithm);
        if((named_curve==0)
                || (!hsm_key && ((config->ec_private_key==NULL) || (config->ec_private_key_length==0))))
        {
            return false;
        }
        *certificate_ec_named_curve=named_curve;
        *certificate_key_type=HTLS_CERTIFICATE_KEY_EC;
        return true;
    }
    if((algorithm_type==HASN1_FILE_PEM_PKEY_ALGORITHM_GOST_R3410_2012_256)
            || (algorithm_type==HASN1_FILE_PEM_PKEY_ALGORITHM_GOST_R3410_2012_512))
    {
        bool is512=(algorithm_type==HASN1_FILE_PEM_PKEY_ALGORITHM_GOST_R3410_2012_512);
        const hgost_curve_t *curve=htls_gost_curve_from_index((uint8_t)config->gost_curve);
        if((curve==NULL) || (curve->bytes!=(is512?64u:32u)))
        {
            return false;
        }
        uint8_t cert_curve=0;
        uint8_t cert_public[128];
        size_t cert_public_length=0;
        if(!htls_gost_parse_spki(spki->data,spki->length,&cert_curve,cert_public,&cert_public_length)
                || (cert_curve!=(uint8_t)config->gost_curve))
        {
            return false;
        }
        if(!hsm_key)
        {
            uint8_t private_key_le[64];
            uint8_t derived_public[128];
            if(!htls_gost_config_private_le(config,curve,private_key_le)
                    || !hgost_public_key_from_private(curve,private_key_le,derived_public)
                    || !htls_secure_equal(derived_public,cert_public,cert_public_length))
            {
                htls_secure_zero(private_key_le,sizeof(private_key_le));
                htls_secure_zero(derived_public,sizeof(derived_public));
                return false;
            }
            htls_secure_zero(private_key_le,sizeof(private_key_le));
            htls_secure_zero(derived_public,sizeof(derived_public));
        }
        *certificate_key_type=is512?HTLS_CERTIFICATE_KEY_GOST_512:HTLS_CERTIFICATE_KEY_GOST_256;
        return true;
    }
    if(algorithm_type==HASN1_FILE_PEM_PKEY_ALGORITHM_DSA)
    {
        if(!hsm_key && ((config->dsa_p==NULL) || (config->dsa_p_length==0)
                || (config->dsa_q==NULL) || (config->dsa_q_length==0)
                || (config->dsa_g==NULL) || (config->dsa_g_length==0)
                || (config->dsa_x==NULL) || (config->dsa_x_length==0)))
        {
            return false;
        }
        *certificate_key_type=HTLS_CERTIFICATE_KEY_DSA;
        return true;
    }
    if(algorithm_type==HASN1_FILE_PEM_PKEY_ALGORITHM_SM2)
    {
        if(!hsm_key && ((config->sm2_private_key==NULL) || (config->sm2_private_key_length!=HSM2_BYTES)))
        {
            return false;
        }
        *certificate_key_type=HTLS_CERTIFICATE_KEY_SM2;
        return true;
    }
    if(algorithm_type==HASN1_FILE_PEM_PKEY_ALGORITHM_ED25519)
    {
        if(!hsm_key && ((config->eddsa_private_key==NULL)
                || (config->eddsa_private_key_length!=HED25519_EDSIGN_SECRET_KEY_SIZE)
                || (config->eddsa_algorithm!=HTLS_EDDSA_ED25519)))
        {
            return false;
        }
        *certificate_key_type=HTLS_CERTIFICATE_KEY_ED25519;
        return true;
    }
    if(algorithm_type==HASN1_FILE_PEM_PKEY_ALGORITHM_ED448)
    {
        if(!hsm_key && ((config->eddsa_private_key==NULL)
                || (config->eddsa_private_key_length!=HED448_SECRET_KEY_SIZE)
                || (config->eddsa_algorithm!=HTLS_EDDSA_ED448)))
        {
            return false;
        }
        *certificate_key_type=HTLS_CERTIFICATE_KEY_ED448;
        return true;
    }
    if(algorithm_type==HASN1_FILE_PEM_PKEY_ALGORITHM_DH)
    {
        if(!hsm_key && ((config->dh_private_key==NULL) || (config->dh_private_key_length==0)
                || (config->dh_private_key_length>1024)))
        {
            return false;
        }
        *certificate_key_type=HTLS_CERTIFICATE_KEY_DH;
        return true;
    }
    if(hsm_key && (config->hsm_stateful_algorithm!=HTLS_HSM_STATEFUL_NONE))
    {
        /* 有状态证书的SPKI可能为HSS/LMS或XMSS；绑定对象由HSM签名路径校验。 */
        *certificate_key_type=HTLS_CERTIFICATE_KEY_STATEFUL;
        return true;
    }
    return false;
}

static bool htls_tls_config_get_certificate_info(const htls_tls_config_t *config,uint8_t *certificate_key_type,uint16_t *certificate_ec_named_curve,htls_rsa_pss_info_t *certificate_pss,htls_pq_signature_algorithm_t *certificate_pq_algorithm)
{
    return htls_tls_config_get_certificate_info_ex(config,certificate_key_type,certificate_ec_named_curve,certificate_pss,certificate_pq_algorithm,NULL,true);
}

static void htls_tls_config_apply_server_certificate(htls_tls_config_t *config,const htls_server_certificate_t *certificate)
{
    if((config==NULL) || (certificate==NULL))
    {
        return;
    }
    config->certificate=certificate->certificate;
    config->certificate_length=certificate->certificate_length;
    config->certificate_chain=certificate->certificate_chain;
    config->certificate_chain_count=certificate->certificate_chain_count;
    config->rsa_n=certificate->rsa_n;
    config->rsa_n_length=certificate->rsa_n_length;
    config->rsa_e=certificate->rsa_e;
    config->rsa_e_length=certificate->rsa_e_length;
    config->rsa_d=certificate->rsa_d;
    config->rsa_d_length=certificate->rsa_d_length;
    config->rsa_p=certificate->rsa_p;
    config->rsa_p_length=certificate->rsa_p_length;
    config->rsa_q=certificate->rsa_q;
    config->rsa_q_length=certificate->rsa_q_length;
    config->rsa_dp=certificate->rsa_dp;
    config->rsa_dp_length=certificate->rsa_dp_length;
    config->rsa_dq=certificate->rsa_dq;
    config->rsa_dq_length=certificate->rsa_dq_length;
    config->rsa_qinv=certificate->rsa_qinv;
    config->rsa_qinv_length=certificate->rsa_qinv_length;
    config->ec_curve=certificate->ec_curve;
    config->ec_private_key=certificate->ec_private_key;
    config->ec_private_key_length=certificate->ec_private_key_length;
    config->eddsa_algorithm=certificate->eddsa_algorithm;
    config->eddsa_private_key=certificate->eddsa_private_key;
    config->eddsa_private_key_length=certificate->eddsa_private_key_length;
    config->pq_signature_algorithm=certificate->pq_signature_algorithm;
    config->pq_private_key=certificate->pq_private_key;
    config->pq_private_key_length=certificate->pq_private_key_length;
    config->dh_private_key=certificate->dh_private_key;
    config->dh_private_key_length=certificate->dh_private_key_length;
    config->gost_curve=certificate->gost_curve;
    config->gost_private_key=certificate->gost_private_key;
    config->gost_private_key_length=certificate->gost_private_key_length;
    config->hsm_key=certificate->hsm_key;
    config->hsm_stateful_algorithm=certificate->hsm_stateful_algorithm;
}

static bool htls_context_apply_server_certificate(htls_context_t *context,const char *server_name,bool tls13)
{
    if((context==NULL) || (context->htls_tls_role!=HTLS_ROLE_SERVER))
    {
        return true;
    }
    if(context->peer_certificate_key_types_mismatch)
    {
        htls_set_error(context,HTLS_ERROR_BAD_CERTIFICATE);
        return false;
    }
    uint8_t ec_capabilities=0;
    if(tls13)
    {
        for(size_t i=0; i<context->tls13_peer_sig_alg_count; i++)
        {
            uint16_t scheme=context->tls13_peer_sig_algs[i];
            switch(scheme)
            {
            case HTLS_SIGNATURE_ALGORITHM_ECDSA_SHA256:
            case HTLS_SIGNATURE_ALGORITHM_ECDSA_SHA384:
            case HTLS_SIGNATURE_ALGORITHM_ECDSA_SHA512:
            case HTLS_SIGNATURE_ALGORITHM_ECDSA_SHA3_256:
            case HTLS_SIGNATURE_ALGORITHM_ECDSA_SHA3_384:
            case HTLS_SIGNATURE_ALGORITHM_ECDSA_SHA3_512:
                ec_capabilities|=HTLS_EC_SIG_CAP_GENERIC;
                break;
            case HTLS_SIGNATURE_ALGORITHM_ECDSA_BRAINPOOLP256R1TLS13_SHA256:
                ec_capabilities|=HTLS_EC_SIG_CAP_BRAINPOOL256;
                break;
            case HTLS_SIGNATURE_ALGORITHM_ECDSA_BRAINPOOLP384R1TLS13_SHA384:
                ec_capabilities|=HTLS_EC_SIG_CAP_BRAINPOOL384;
                break;
            case HTLS_SIGNATURE_ALGORITHM_ECDSA_BRAINPOOLP512R1TLS13_SHA512:
                ec_capabilities|=HTLS_EC_SIG_CAP_BRAINPOOL512;
                break;
            default:
                break;
            }
        }
    }
    else if((context->peer_certificate_key_types & HTLS_CERTIFICATE_KEY_MASK_EC)!=0)
    {
        /* TLS1.2没有brainpool专用签名方案，普通ECDSA方案适用于所有曲线。 */
        ec_capabilities=HTLS_EC_SIG_CAP_GENERIC;
    }
    const htls_server_certificate_t *certificate=NULL;
    if(context->htls_tls_config.certificate_store!=NULL)
    {
        if(tls13 && (context->tls13_state!=NULL))
        {
            certificate=htls_certificate_store_select_for_tls13_signature(context->htls_tls_config.certificate_store,server_name,context->peer_certificate_key_types,ec_capabilities,context->peer_gost_sig_capabilities,context->tls13_state->peer_sig_algs,context->tls13_state->peer_sig_alg_count);
        }
        else
        {
            certificate=htls_certificate_store_select_for_tls12_signature(context->htls_tls_config.certificate_store,server_name,context->peer_certificate_key_types,ec_capabilities,context->peer_gost_sig_capabilities);
        }
        if(certificate==NULL)
        {
            htls_set_error(context,HTLS_ERROR_BAD_CERTIFICATE);
            return false;
        }
        htls_tls_config_apply_server_certificate(&context->htls_tls_config,certificate);
    }
    uint8_t certificate_key_type=HTLS_CERTIFICATE_KEY_NONE;
    uint16_t certificate_ec_named_curve=0;
    htls_rsa_pss_info_t certificate_pss;
    htls_pq_signature_algorithm_t certificate_pq_algorithm=HTLS_PQ_SIGNATURE_ALGORITHM_NONE;
    memset(&certificate_pss,0,sizeof(certificate_pss));
    if(!htls_tls_config_get_certificate_info_ex(&context->htls_tls_config,&certificate_key_type,&certificate_ec_named_curve,&certificate_pss,&certificate_pq_algorithm,&context->certificate_rsa_key_cache,true))
    {
        htls_set_error(context,HTLS_ERROR_BAD_CERTIFICATE);
        return false;
    }
    context->certificate_key_type=certificate_key_type;
    context->flags.certificate_is_ec=(certificate_key_type==HTLS_CERTIFICATE_KEY_EC);
    context->certificate_ec_named_curve=certificate_ec_named_curve;
    context->certificate_pss=certificate_pss;
    context->certificate_pq_algorithm=certificate_pq_algorithm;
    {
        const uint8_t *leaf=context->htls_tls_config.certificate;
        size_t leaf_length=context->htls_tls_config.certificate_length;
        if((context->htls_tls_config.certificate_chain!=NULL) && (context->htls_tls_config.certificate_chain_count>0))
        {
            leaf=context->htls_tls_config.certificate_chain[0].der;
            leaf_length=context->htls_tls_config.certificate_chain[0].length;
        }
        if((leaf!=NULL) && (leaf_length>0) && !htls_tls13_cert_signature_allowed(context,leaf,leaf_length))
        {
            htls_set_error(context,HTLS_ERROR_BAD_CERTIFICATE);
            return false;
        }
    }
    return true;
}

static bool htls_custom_extension_type_is_standard(uint16_t type)
{
    switch(type)
    {
    case HTLS_EXTENSION_SERVER_NAME:
    case HTLS_EXTENSION_MAX_FRAGMENT_LENGTH:
    case HTLS_EXTENSION_ALPN:
    case HTLS_EXTENSION_SUPPORTED_GROUPS:
    case HTLS_EXTENSION_EC_POINT_FORMATS:
    case HTLS_EXTENSION_SIGNATURE_ALGORITHMS:
    case HTLS_EXTENSION_RECORD_SIZE_LIMIT:
    case HTLS_EXTENSION_ENCRYPT_THEN_MAC:
    case HTLS_EXTENSION_SERVER_CERTIFICATE_TYPE:
    case HTLS_EXTENSION_CLIENT_CERTIFICATE_TYPE:
    case HTLS_EXTENSION_PADDING:
    case HTLS_EXTENSION_EXTENDED_MASTER_SECRET:
    case HTLS_EXTENSION_RENEGOTIATION_INFO:
    case HTLS_EXTENSION_ENCRYPTED_CLIENT_HELLO:
    case HTLS_EXTENSION_ECH_OUTER_EXTENSIONS:
    case HTLS_EXTENSION_SUPPORTED_VERSIONS:
    case HTLS_EXTENSION_KEY_SHARE:
    case HTLS_EXTENSION_PRE_SHARED_KEY:
    case HTLS_EXTENSION_PSK_KEY_EXCHANGE_MODES:
    case HTLS_EXTENSION_POST_HANDSHAKE_AUTH:
    case HTLS_EXTENSION_COOKIE:
    case HTLS_EXTENSION_CONNECTION_ID:
    case HTLS_EXTENSION_QUIC_TRANSPORT_PARAMETERS:
    case HTLS_EXTENSION_CERTIFICATE_AUTHORITIES:
    case HTLS_EXTENSION_EARLY_DATA:
    case HTLS_EXTENSION_SIGNATURE_ALGORITHMS_CERT:
    case HTLS_EXTENSION_COMPRESS_CERTIFICATE:
        return true;
    default:
        break;
    }
    return false;
}

static bool htls_tls_config_check_custom_extensions(const htls_tls_config_t *config)
{
    if(config->custom_extensions==NULL)
    {
        return true;
    }
    const htls_custom_extension_set_t *set=config->custom_extensions;
    if((set->extensions==NULL) || (set->count==0) || (set->count>8))
    {
        return false;
    }
    uint32_t allowed=HTLS_CUSTOM_EXTENSION_CLIENT_HELLO|HTLS_CUSTOM_EXTENSION_SERVER_HELLO
                     |HTLS_CUSTOM_EXTENSION_ENCRYPTED_EXTENSIONS|HTLS_CUSTOM_EXTENSION_CERTIFICATE;
    for(size_t i=0;i<set->count;i++)
    {
        const htls_custom_extension_t *ext=&set->extensions[i];
        if((ext->type==0) || htls_custom_extension_type_is_standard(ext->type)
                || ((ext->contexts&~allowed)!=0) || (ext->contexts==0)
                || ((ext->build==NULL) && (ext->parse==NULL)))
        {
            return false;
        }
        for(size_t j=0;j<i;j++)
        {
            if(set->extensions[j].type==ext->type)
            {
                return false;
            }
        }
    }
    return true;
}

/* 判断套件在配置的版本范围内是否至少存在一个可下发的组合。 */
static bool htls_tls_config_suite_sendable(const htls_tls_config_t *config,uint16_t suite,
        uint16_t min_version,uint16_t max_version)
{
    const htls_cipher_suite_info_t *info=htls_cipher_suite_info_get(suite);
    if(info==NULL)
    {
        return false;
    }
    if(info->flags.tls13)
    {
        if((max_version<HTLS_VERSION_TLS13) || (min_version>HTLS_VERSION_TLS13))
        {
            return false;
        }
        return true;
    }
    if((max_version<HTLS_VERSION_TLS10) || (min_version>HTLS_VERSION_TLS12))
    {
        return false;
    }
    if((info->key_exchange==HTLS_KEY_EXCHANGE_PSK)
            || (info->key_exchange==HTLS_KEY_EXCHANGE_ECDHE_PSK)
            || (info->key_exchange==HTLS_KEY_EXCHANGE_DHE_PSK)
            || (info->key_exchange==HTLS_KEY_EXCHANGE_RSA_PSK))
    {
        if(!htls_tls_config_has_psk(config))
        {
            return false;
        }
    }
    return true;
}

static bool htls_tls_config_has_sendable_suite(const htls_tls_config_t *config,
        uint16_t min_version,uint16_t max_version)
{
    if(config->single_cipher_suite!=0)
    {
        return htls_tls_config_suite_sendable(config,config->single_cipher_suite,min_version,max_version);
    }
    if((config->cipher_suites!=NULL) && (config->cipher_suite_count>0))
    {
        for(size_t i=0; i<config->cipher_suite_count; i++)
        {
            if(htls_tls_config_suite_sendable(config,config->cipher_suites[i],min_version,max_version))
            {
                return true;
            }
        }
        return false;
    }
    /* 未显式配置时的默认列表：TLS1.3、TLS1.2与TLS1.0/1.1均有非空默认集合。 */
    if((min_version<=HTLS_VERSION_TLS13) && (max_version>=HTLS_VERSION_TLS13))
    {
        return true;
    }
    if((max_version>=HTLS_VERSION_TLS10) && (min_version<=HTLS_VERSION_TLS12))
    {
        return true;
    }
    return false;
}

bool htls_tls_config_check(const htls_tls_config_t *config)
{
    if((config==NULL) || (config->net.read_callback==NULL) || (config->net.write_callback==NULL))
    {
        return false;
    }
    if((config->role!=HTLS_ROLE_CLIENT) && (config->role!=HTLS_ROLE_SERVER))
    {
        return false;
    }
    if((config->hsm_key!=NULL) && !hx509_hsm_key_binding_valid(config->hsm_key))
    {
        return false;
    }
#if HTLS_ENABLE_OPS_HOOKS
    if(!htls_ops_hooks_valid(config->ops_hooks))
    {
        return false;
    }
#endif
    if((config->hsm_stateful_algorithm!=HTLS_HSM_STATEFUL_NONE)
            && (config->hsm_stateful_algorithm!=HTLS_HSM_STATEFUL_LMS)
            && (config->hsm_stateful_algorithm!=HTLS_HSM_STATEFUL_HSS)
            && (config->hsm_stateful_algorithm!=HTLS_HSM_STATEFUL_XMSS))
    {
        return false;
    }
    if(config->max_certificate_chain>HTLS_MAX_CERTIFICATE_CHAIN)
    {
        /* 解析器使用固定大小的证书栈数组，配置不得超过该上限。 */
        return false;
    }
    if((config->cipher_suite_count>0) && (config->cipher_suites==NULL))
    {
        return false;
    }
    if(config->cipher_suite_count>HTLS_MAX_CIPHER_SUITES)
    {
        /* ClientHello套件缓存按HTLS_MAX_CIPHER_SUITES分配，配置不得超过该上限。 */
        return false;
    }
    for(size_t i=0; i<config->cipher_suite_count; i++)
    {
        if(!htls_cipher_suite_supported(config->cipher_suites[i]))
        {
            return false;
        }
    }
    if((config->single_cipher_suite!=0) && !htls_cipher_suite_supported(config->single_cipher_suite))
    {
        return false;
    }
    if(config->psk_length>0)
    {
        if((config->psk==NULL) || (config->psk_length>128)
                || (config->psk_identity_length>128)
                || ((config->psk_identity_length>0) && (config->psk_identity==NULL)))
        {
            return false;
        }
    }
    else if(config->psk_identity_length>0)
    {
        return false;
    }
    if(config->psk_entry_count>0)
    {
        if((config->psk_entries==NULL) || (config->psk_entry_count>32))
        {
            return false;
        }
        for(size_t i=0; i<config->psk_entry_count; i++)
        {
            const htls_psk_entry_t *entry=&config->psk_entries[i];
            if((entry->psk==NULL) || (entry->psk_length==0) || (entry->psk_length>128)
                    || (entry->identity_length>128)
                    || ((entry->identity_length>0) && (entry->identity==NULL)))
            {
                return false;
            }
        }
    }
    if((config->psk_key_exchange_modes&~((uint8_t)(HTLS_TLS13_PSK_KE|HTLS_TLS13_PSK_DHE_KE)))!=0)
    {
        return false;
    }
    if((config->srp_group_bits!=0) && (config->srp_group_bits!=1024)
            && (config->srp_group_bits!=1536) && (config->srp_group_bits!=2048))
    {
        return false;
    }
    if(config->srp_username!=NULL)
    {
        size_t username_length=strlen(config->srp_username);
        if((username_length==0) || (username_length>255) || (config->srp_password==NULL))
        {
            return false;
        }
    }
    if(!htls_tls_config_check_custom_extensions(config))
    {
        return false;
    }
    if((config->server_certificate_type_count>HTLS_MAX_CERTIFICATE_TYPES)
            || (config->client_certificate_type_count>HTLS_MAX_CERTIFICATE_TYPES))
    {
        return false;
    }
    for(size_t i=0; i<config->server_certificate_type_count; i++)
    {
        if(!htls_certificate_type_valid(config->server_certificate_types[i]))
        {
            return false;
        }
        for(size_t j=0; j<i; j++)
        {
            if(config->server_certificate_types[j]==config->server_certificate_types[i])
            {
                return false;
            }
        }
    }
    for(size_t i=0; i<config->client_certificate_type_count; i++)
    {
        if(!htls_certificate_type_valid(config->client_certificate_types[i]))
        {
            return false;
        }
        for(size_t j=0; j<i; j++)
        {
            if(config->client_certificate_types[j]==config->client_certificate_types[i])
            {
                return false;
            }
        }
    }
    if(config->tls13_ffdhe_group_count>HTLS_MAX_TLS13_FFDHE_GROUPS)
    {
        return false;
    }
    for(size_t i=0; i<config->tls13_ffdhe_group_count; i++)
    {
        uint16_t group=config->tls13_ffdhe_groups[i];
        if((group!=HTLS_FFDHE2048) && (group!=HTLS_FFDHE3072) && (group!=HTLS_FFDHE4096)
                && (group!=HTLS_FFDHE6144) && (group!=HTLS_FFDHE8192))
        {
            return false;
        }
        for(size_t j=0; j<i; j++)
        {
            if(config->tls13_ffdhe_groups[j]==group)
            {
                return false;
            }
        }
    }
    uint16_t min_version=(config->min_version==0)?HTLS_VERSION_TLS12:config->min_version;
    uint16_t max_version=(config->max_version==0)?min_version:config->max_version;
    if((min_version<HTLS_VERSION_TLS10) || (min_version>HTLS_VERSION_TLS13))
    {
        return false;
    }
    if((max_version<HTLS_VERSION_TLS10) || (max_version>HTLS_VERSION_TLS13))
    {
        return false;
    }
    if(min_version>max_version)
    {
        return false;
    }
    if(!htls_tls_config_has_sendable_suite(config,min_version,max_version))
    {
        /* 至少需要一个与版本范围匹配且可用于握手的套件。 */
        return false;
    }
    if((config->role==HTLS_ROLE_CLIENT)
            && (config->verify_mode==HTLS_VERIFY_PEER)
            && !htls_tls_config_has_server_trust_anchor(config))
    {
        return false;
    }
    if((config->role==HTLS_ROLE_CLIENT) && config->flags.require_hostname
            && ((config->server_name==NULL) || (config->server_name[0]=='\0')))
    {
        return false;
    }
    if((config->server_name!=NULL)
            && (strlen(config->server_name)>=sizeof(((htls_session_entry_t *)0)->htls_tls_host)))
    {
        /* 主机名必须能完整写入会话缓存，拒绝而不是截断。 */
        return false;
    }
    if((config->trust_anchor_count>0) && (config->trust_anchors==NULL))
    {
        return false;
    }
    if(config->trust_anchor_count>8)
    {
        /* 与证书验证阶段的固定信任锚数组上限一致，失败关闭。 */
        return false;
    }
    if((config->client_trust_anchor_count>0) && (config->client_trust_anchors==NULL))
    {
        return false;
    }
    if(config->client_trust_anchor_count>8)
    {
        return false;
    }
    if(config->session_ticket_key_count>0)
    {
        if((config->session_ticket_keys==NULL)
                || ((config->session_ticket_key_length!=16)
                    && (config->session_ticket_key_length!=24)
                    && (config->session_ticket_key_length!=32)))
        {
            return false;
        }
    }
    if(config->session_ticket_key!=NULL)
    {
        if((config->session_ticket_key_length!=16)
                && (config->session_ticket_key_length!=24)
                && (config->session_ticket_key_length!=32))
        {
            return false;
        }
    }
    if((config->role==HTLS_ROLE_CLIENT) && config->flags.verify_ocsp_stapling && !config->flags.request_ocsp_stapling)
    {
        return false;
    }
    if((config->alpn_protocol_count>0) && (config->alpn_protocols==NULL))
    {
        return false;
    }
    if(config->session_ticket_keys!=NULL)
    {
        if((config->session_ticket_key_count==0)
                || ((config->session_ticket_key_length!=16)
                    && (config->session_ticket_key_length!=24)
                    && (config->session_ticket_key_length!=32))
                || (config->session_ticket_key_count>(SIZE_MAX/config->session_ticket_key_length)))
        {
            return false;
        }
    }
    if(config->ticket_key_ring!=NULL)
    {
        size_t ring_key_length=htls_ticket_key_ring_key_length(config->ticket_key_ring);
        if(((ring_key_length!=16) && (ring_key_length!=24) && (ring_key_length!=32))
                || (config->session_ticket_key!=NULL) || (config->session_ticket_keys!=NULL))
        {
            return false;
        }
    }
    if((config->max_record_size!=0) && ((config->max_record_size<512) || (config->max_record_size>16384)))
    {
        return false;
    }
    if((config->max_handshake_size!=0) && (config->max_handshake_size<512))
    {
        return false;
    }
    if((config->max_transcript_size!=0) && (config->max_transcript_size<512))
    {
        return false;
    }
    if((config->encrypt_then_mac!=HTLS_ETM_REQUIRE)
            && (config->encrypt_then_mac!=HTLS_ETM_PREFER)
            && (config->encrypt_then_mac!=HTLS_ETM_DISABLED))
    {
        return false;
    }
#if !HTLS_ENABLE_INSECURE_MTE
    if(config->encrypt_then_mac!=HTLS_ETM_REQUIRE)
    {
        return false;
    }
#endif
    if((config->revocation_mode!=HTLS_REVOCATION_NONE)
            && (config->revocation_mode!=HTLS_REVOCATION_CRL)
            && (config->revocation_mode!=HTLS_REVOCATION_OCSP)
            && (config->revocation_mode!=HTLS_REVOCATION_CRL_OR_OCSP))
    {
        return false;
    }
    if(((config->crl_count>0) && (config->crls==NULL))
            || ((config->ocsp_response_count>0) && (config->ocsp_responses==NULL)))
    {
        return false;
    }
    if((config->crl_count>16) || (config->ocsp_response_count>16))
    {
        return false;
    }
    if((config->role==HTLS_ROLE_SERVER)
            && (config->flags.request_client_certificate || config->flags.require_client_certificate)
            && ((config->client_trust_anchors==NULL) || (config->client_trust_anchor_count==0)))
    {
        /* 请求客户端证书时必须提供信任锚,否则无法验证客户端身份。 */
        return false;
    }
    if((config->role==HTLS_ROLE_SERVER) && (config->certificate_store!=NULL))
    {
        return htls_certificate_store_count(config->certificate_store)>0;
    }
    uint8_t certificate_key_type=HTLS_CERTIFICATE_KEY_NONE;
    uint16_t certificate_ec_named_curve=0;
    htls_rsa_pss_info_t certificate_pss;
    htls_pq_signature_algorithm_t certificate_pq_algorithm=HTLS_PQ_SIGNATURE_ALGORITHM_NONE;
    if(!htls_tls_config_get_certificate_info(config,&certificate_key_type,&certificate_ec_named_curve,&certificate_pss,&certificate_pq_algorithm))
    {
        return false;
    }
    return true;
}

size_t htls_context_size(void)
{
    return sizeof(htls_context_t);
}

size_t htls_context_alignment(void)
{
    return sizeof(uint64_t);
}

static size_t htls_align_size(size_t size)
{
    size_t alignment=htls_context_alignment();
    return (size+alignment-1)&(~(alignment-1));
}

static bool h_htls_context_reload_server_certificate(htls_context_t *context,const htls_server_certificate_t *certificate)
{
    if((context==NULL) || (certificate==NULL) || (context->htls_tls_role!=HTLS_ROLE_SERVER))
    {
        return false;
    }
    if(context->htls_tls_config.certificate_store!=NULL)
    {
        /* 使用证书存储时请通过存储追加新证书。 */
        return false;
    }
    htls_tls_config_apply_server_certificate(&context->htls_tls_config,certificate);
    return htls_context_apply_server_certificate(context,NULL,false);
}

static size_t htls_context_heap_capacity(const htls_tls_config_t *config)
{
    if(config==NULL)
    {
        return 0;
    }
    size_t capacity=0;
    bool need_sct=(config->role==HTLS_ROLE_CLIENT) && config->flags.request_sct;
    bool need_nonce=(config->role==HTLS_ROLE_SERVER)
                    || config->flags.request_ocsp_stapling
                    || (config->ocsp_nonce_length>0);
    if(need_sct)
    {
        capacity+=sizeof(htls_heap_block_t)+htls_align_size(1024);
    }
    if(need_nonce)
    {
        capacity+=sizeof(htls_heap_block_t)+htls_align_size(64);
    }
    if(config->flags.hybrid_kem)
    {
        capacity+=sizeof(htls_heap_block_t)+htls_align_size(sizeof(htls_tls13_hybrid_state_t));
    }
    if(capacity>0)
    {
        /* 首块头+一次拆分余量。 */
        capacity+=sizeof(htls_heap_block_t)+HTLS_HEAP_ALIGNMENT;
    }
    return htls_align_size(capacity);
}

static bool htls_context_layout(const htls_tls_config_t *config,size_t *rx_capacity,size_t *tx_capacity,size_t *handshake_capacity,size_t *message_capacity,size_t *transcript_capacity,size_t *early_capacity,size_t *total_size,bool *tls13_state_enabled,bool *psk_state_enabled,bool *ticket_state_enabled,bool *client_auth_state_enabled)
{
    if(config==NULL)
    {
        return false;
    }
    size_t record_size=(config->max_record_size==0)?HTLS_MAX_PLAINTEXT:config->max_record_size;
    size_t handshake_size=(config->max_handshake_size==0)?HTLS_MAX_HANDSHAKE:config->max_handshake_size;
    if((record_size<512) || (record_size>16384))
    {
        return false;
    }
    if((handshake_size<512) || (handshake_size>65535))
    {
        return false;
    }
    size_t rx=record_size+512+5;
    size_t tx_max=(record_size>handshake_size)?record_size:handshake_size;
    size_t tx=tx_max+512+5;
    size_t handshake_buffer_size=(handshake_size>record_size)?handshake_size:record_size;
    size_t handshake=handshake_buffer_size+4;
    size_t message=handshake_size+16;

    uint8_t certificate_key_type=HTLS_CERTIFICATE_KEY_NONE;
    uint16_t certificate_ec_named_curve=0;
    htls_rsa_pss_info_t certificate_pss;
    htls_pq_signature_algorithm_t certificate_pq_algorithm=HTLS_PQ_SIGNATURE_ALGORITHM_NONE;
    (void)htls_tls_config_get_certificate_info_ex(config,&certificate_key_type,&certificate_ec_named_curve,&certificate_pss,&certificate_pq_algorithm,NULL,false);
    bool need_transcript=(config->role==HTLS_ROLE_CLIENT)
                         && ((certificate_key_type==HTLS_CERTIFICATE_KEY_ED25519)
                             || (certificate_key_type==HTLS_CERTIFICATE_KEY_ED448)
                             || (certificate_key_type==HTLS_CERTIFICATE_KEY_RSA_PSS)
                             || (certificate_key_type==HTLS_CERTIFICATE_KEY_DSA)
                             || (certificate_key_type==HTLS_CERTIFICATE_KEY_SM2)
                             || (certificate_key_type==HTLS_CERTIFICATE_KEY_GOST_256)
                             || (certificate_key_type==HTLS_CERTIFICATE_KEY_GOST_512)
                             || (certificate_key_type==HTLS_CERTIFICATE_KEY_PQ));
    if((config->role==HTLS_ROLE_CLIENT)
            && (config->flags.prefer_sha3_signatures || (config->hsm_key!=NULL)))
    {
        /* HSM路径使用完整握手转录作为签名输入，避免依赖软件私钥预哈希。 */
        need_transcript=true;
    }
    if((config->role==HTLS_ROLE_SERVER) && (config->flags.request_client_certificate || config->flags.require_client_certificate))
    {
        need_transcript=true;
    }
    size_t transcript=0;
    if(need_transcript)
    {
        transcript=(config->max_transcript_size==0)?HTLS_MAX_TRANSCRIPT:config->max_transcript_size;
        if((transcript<512) || (transcript>65535))
        {
            return false;
        }
    }
    size_t early=0;
    if((config->role==HTLS_ROLE_SERVER) && (config->max_early_data_size>0))
    {
        early=config->max_early_data_size;
        if(early>HTLS_MAX_EARLY_DATA)
        {
            early=HTLS_MAX_EARLY_DATA;
        }
        early+=HTLS_EARLY_DATA_HEADROOM;
    }
    uint16_t max_version=(config->max_version==0)?((config->min_version==0)?HTLS_VERSION_TLS12:config->min_version):config->max_version;
    bool has_tls13_state=(max_version>=HTLS_VERSION_TLS13);
    bool has_psk_state=has_tls13_state
                       && ((config->session_cache!=NULL)
                           || config->flags.request_session_ticket
                           || (config->session_ticket_key!=NULL)
                           || (config->session_ticket_keys!=NULL)
                           || (config->ticket_key_ring!=NULL)
                           || htls_tls_config_has_psk(config));
    if(tls13_state_enabled!=NULL)
    {
        *tls13_state_enabled=has_tls13_state;
    }
    bool has_ticket_state=(config->session_cache!=NULL)
                           || config->flags.request_session_ticket
                           || (config->session_ticket_key!=NULL)
                           || (config->session_ticket_keys!=NULL)
                           || (config->ticket_key_ring!=NULL);
    if(psk_state_enabled!=NULL)
    {
        *psk_state_enabled=has_psk_state;
    }
    if(ticket_state_enabled!=NULL)
    {
        *ticket_state_enabled=has_ticket_state;
    }
    bool has_client_auth_state=(config->role==HTLS_ROLE_SERVER)
                               && (config->flags.request_client_certificate || config->flags.require_client_certificate
                                   || (config->sni_callback!=NULL) || config->flags.post_handshake_auth);
    if(client_auth_state_enabled!=NULL)
    {
        *client_auth_state_enabled=has_client_auth_state;
    }
    size_t total=sizeof(htls_context_t);
    if(has_tls13_state)
    {
        total=htls_align_size(total)+sizeof(htls_tls13_state_t);
    }
    if(has_psk_state)
    {
        total=htls_align_size(total)+sizeof(htls_tls13_psk_state_t);
    }
    if(has_ticket_state)
    {
        total=htls_align_size(total)+sizeof(htls_ticket_state_t);
    }
    if(has_client_auth_state)
    {
        total=htls_align_size(total)+sizeof(htls_client_auth_state_t);
    }
    total=htls_align_size(total)+rx;
    total=htls_align_size(total)+tx;
    total=htls_align_size(total)+handshake;
    total=htls_align_size(total)+message;
    total=htls_align_size(total)+transcript;
    total=htls_align_size(total)+early;
    total=htls_align_size(total)+htls_context_heap_capacity(config);
    total=htls_align_size(total);
    *rx_capacity=rx;
    *tx_capacity=tx;
    *handshake_capacity=handshake;
    *message_capacity=message;
    *transcript_capacity=transcript;
    *early_capacity=early;
    *total_size=total;
    return true;
}

size_t htls_context_buffer_size(const htls_tls_config_t *config)
{
    size_t rx_capacity=0;
    size_t tx_capacity=0;
    size_t handshake_capacity=0;
    size_t message_capacity=0;
    size_t transcript_capacity=0;
    size_t early_capacity=0;
    size_t total_size=0;
    bool tls13_state_enabled=false;
    bool psk_state_enabled=false;
    bool ticket_state_enabled=false;
    bool client_auth_state_enabled=false;
    if(!htls_context_layout(config,&rx_capacity,&tx_capacity,&handshake_capacity,&message_capacity,&transcript_capacity,&early_capacity,&total_size,&tls13_state_enabled,&psk_state_enabled,&ticket_state_enabled,&client_auth_state_enabled))
    {
        return 0;
    }
    return total_size;
}

htls_context_t *htls_context_init(void *buffer,size_t buffer_size,const htls_tls_config_t *config)
{
    size_t rx_capacity=0;
    size_t tx_capacity=0;
    size_t handshake_capacity=0;
    size_t message_capacity=0;
    size_t transcript_capacity=0;
    size_t early_capacity=0;
    size_t total_size=0;
    bool tls13_state_enabled=false;
    bool psk_state_enabled=false;
    bool ticket_state_enabled=false;
    bool client_auth_state_enabled=false;
    if((buffer==NULL) || (config==NULL))
    {
        return NULL;
    }
    if((((uintptr_t)buffer)%htls_context_alignment())!=0)
    {
        return NULL;
    }
    if(!htls_context_layout(config,&rx_capacity,&tx_capacity,&handshake_capacity,&message_capacity,&transcript_capacity,&early_capacity,&total_size,&tls13_state_enabled,&psk_state_enabled,&ticket_state_enabled,&client_auth_state_enabled))
    {
        return NULL;
    }
    if(buffer_size<total_size)
    {
        return NULL;
    }
    if(!htls_tls_config_check(config))
    {
        return NULL;
    }
    /*
     * 不同运行时/分配器不保证调用方缓冲区为零，这里统一清零，
     * 避免任何路径依赖未初始化内存。
     */
    memset(buffer,0,buffer_size);
    htls_tls_config_t effective_config=*config;
    const htls_server_certificate_t *selected_server_certificate=NULL;
    if((config->role==HTLS_ROLE_SERVER) && (config->certificate_store!=NULL))
    {
        selected_server_certificate=htls_certificate_store_select(config->certificate_store,NULL);
        if(selected_server_certificate==NULL)
        {
            if(htls_certificate_store_count(config->certificate_store)==0)
            {
                return NULL;
            }
        }
        else
        {
            htls_tls_config_apply_server_certificate(&effective_config,selected_server_certificate);
        }
    }
    uint8_t certificate_key_type=HTLS_CERTIFICATE_KEY_NONE;
    uint16_t certificate_ec_named_curve=0;
    htls_rsa_pss_info_t certificate_pss;
    htls_pq_signature_algorithm_t certificate_pq_algorithm=HTLS_PQ_SIGNATURE_ALGORITHM_NONE;
    memset(&certificate_pss,0,sizeof(certificate_pss));
    bool deferred_certificate_info=(config->role==HTLS_ROLE_SERVER)
                                   && (config->certificate_store!=NULL)
                                   && (selected_server_certificate==NULL);
    if(!deferred_certificate_info
            && !htls_tls_config_get_certificate_info(&effective_config,&certificate_key_type,&certificate_ec_named_curve,&certificate_pss,&certificate_pq_algorithm))
    {
        return NULL;
    }
    htls_context_t *context=(htls_context_t *)buffer;
    memset(context,0,sizeof(*context));
    size_t offset=htls_align_size(sizeof(htls_context_t));
    if(tls13_state_enabled)
    {
        context->tls13_state=(htls_tls13_state_t *)((uint8_t *)buffer+offset);
        memset(context->tls13_state,0,sizeof(*context->tls13_state));
        offset=htls_align_size(offset+sizeof(htls_tls13_state_t));
        if(psk_state_enabled)
        {
            context->tls13_state->psk_state=(htls_tls13_psk_state_t *)((uint8_t *)buffer+offset);
            memset(context->tls13_state->psk_state,0,sizeof(*context->tls13_state->psk_state));
            offset=htls_align_size(offset+sizeof(htls_tls13_psk_state_t));
        }
    }
    if(ticket_state_enabled)
    {
        context->ticket_state=(htls_ticket_state_t *)((uint8_t *)buffer+offset);
        memset(context->ticket_state,0,sizeof(*context->ticket_state));
        offset=htls_align_size(offset+sizeof(htls_ticket_state_t));
    }
    if(client_auth_state_enabled)
    {
        context->client_auth_state=(htls_client_auth_state_t *)((uint8_t *)buffer+offset);
        memset(context->client_auth_state,0,sizeof(*context->client_auth_state));
        offset=htls_align_size(offset+sizeof(htls_client_auth_state_t));
    }
    context->rx_buffer=(uint8_t *)buffer+offset;
    context->rx_capacity=rx_capacity;
    offset=htls_align_size(offset+rx_capacity);
    context->tx_buffer=(uint8_t *)buffer+offset;
    context->tx_capacity=tx_capacity;
    offset=htls_align_size(offset+tx_capacity);
    context->handshake_buffer=(uint8_t *)buffer+offset;
    context->handshake_capacity=handshake_capacity;
    offset=htls_align_size(offset+handshake_capacity);
    context->message_buffer=(uint8_t *)buffer+offset;
    context->message_capacity=message_capacity;
    offset=htls_align_size(offset+message_capacity);
    if(transcript_capacity>0)
    {
        context->transcript_buffer=(uint8_t *)buffer+offset;
        context->transcript_capacity=transcript_capacity;
        offset=htls_align_size(offset+transcript_capacity);
    }
    if((early_capacity>0) && (context->tls13_state!=NULL))
    {
        context->tls13_state->early_data_buffer=(uint8_t *)buffer+offset;
        context->tls13_state->early_data_capacity=early_capacity;
        offset=htls_align_size(offset+early_capacity);
    }
    {
        size_t heap_capacity=htls_context_heap_capacity(config);
        if(heap_capacity>0)
        {
            context->heap_region=(uint8_t *)buffer+offset;
            context->heap_region_capacity=heap_capacity;
            if(!htls_heap_init(&context->heap,context->heap_region,heap_capacity))
            {
                return NULL;
            }
            offset=htls_align_size(offset+heap_capacity);
            if((config->role==HTLS_ROLE_CLIENT) && config->flags.request_sct)
            {
                context->htls_tls_sct=(uint8_t *)htls_heap_alloc(&context->heap,1024);
                if(context->htls_tls_sct==NULL)
                {
                    return NULL;
                }
                context->htls_tls_sct_capacity=1024;
            }
            if((config->role==HTLS_ROLE_SERVER) || config->flags.request_ocsp_stapling || (config->ocsp_nonce_length>0))
            {
                context->htls_tls_ocsp_nonce=(uint8_t *)htls_heap_alloc(&context->heap,64);
                if(context->htls_tls_ocsp_nonce==NULL)
                {
                    return NULL;
                }
                context->htls_tls_ocsp_nonce_capacity=64;
            }
        }
    }
    context->total_size=total_size;
    context->max_record_size=(config->max_record_size==0)?HTLS_MAX_PLAINTEXT:config->max_record_size;
    context->peer_max_record_size=HTLS_MAX_PLAINTEXT;
    context->max_handshake_size=(config->max_handshake_size==0)?HTLS_MAX_HANDSHAKE:config->max_handshake_size;

    context->htls_tls_config=effective_config;
    context->htls_tls_net=effective_config.net;
    context->flags.nonblocking=effective_config.flags.nonblocking;
    if(context->htls_tls_config.flags.require_client_certificate)
    {
        context->htls_tls_config.flags.request_client_certificate=true;
    }
    if(config->single_cipher_suite!=0)
    {
        context->single_cipher_suite=config->single_cipher_suite;
        context->htls_tls_config.cipher_suites=&context->single_cipher_suite;
        context->htls_tls_config.cipher_suite_count=1;
    }
    context->htls_tls_role=config->role;
    context->htls_tls_state=(config->role==HTLS_ROLE_CLIENT)?HTLS_STATE_CLIENT_HELLO:HTLS_STATE_SERVER_CLIENT_HELLO;
    context->flags.client_certificate_ca_allowed=true;
    context->htls_tls_error=HTLS_ERROR_NONE;
    context->hsm_error=HHSM_OK;
    context->min_version=(config->min_version==0)?HTLS_VERSION_TLS12:config->min_version;
    context->max_version=(config->max_version==0)?context->min_version:config->max_version;
    context->prf_hash=HTLS_PRF_SHA256;
    context->flags.certificate_is_ec=(certificate_key_type==HTLS_CERTIFICATE_KEY_EC);
    context->certificate_key_type=certificate_key_type;
    context->certificate_ec_named_curve=certificate_ec_named_curve;
    context->certificate_pss=certificate_pss;
    context->certificate_pq_algorithm=certificate_pq_algorithm;
    context->certificate_stateful_algorithm=context->htls_tls_config.hsm_stateful_algorithm;
    context->flags.heap_allocated=false;
    if((config->role==HTLS_ROLE_SERVER) && (context->htls_tls_config.ticket_key_ring!=NULL))
    {
        (void)htls_ticket_key_ring_prepare_server(context->htls_tls_config.ticket_key_ring);
    }
    if(config->role==HTLS_ROLE_CLIENT)
    {
        if((config->session_cache!=NULL) && htls_persist_config_any(&config->session_cache->persist))
        {
            int cache_lock_token=htls_session_cache_lock(config->session_cache);
            bool need_load=!config->session_cache->persist_loaded;
            htls_session_cache_unlock(config->session_cache,cache_lock_token);
            if(need_load)
            {
                (void)htls_session_cache_load_persistent(config->session_cache);
            }
        }
        if((config->session_cache!=NULL) && (config->server_name!=NULL))
        {
            htls_session_entry_t entry;
            if(htls_session_cache_get_by_host(config->session_cache,config->server_name,context->max_version>=HTLS_VERSION_TLS13,&entry)
                    && entry.flags.valid && htls_session_revocation_valid(context,&entry))
            {
                memcpy(context->session_id,entry.id,entry.id_length);
                context->session_id_length=entry.id_length;
                if(entry.flags.tls13 && (context->max_version>=HTLS_VERSION_TLS13))
                {
                    if(htls_session_entry_tls13_ticket_valid_at(&entry,htls_time_now())
                            && htls_tls13_context_resume_digest_available(context,entry.prf_hash))
                    {
                        context->flags.tls13_resume_requested=true;
                        context->flags.tls13_resume_binding_ok=htls_session_entry_binding_matches_client(context,&entry);
                        memcpy(context->tls13_resume_secret,entry.resumption_secret,sizeof(context->tls13_resume_secret));
                        memcpy(context->tls13_resume_nonce,entry.ticket_nonce,entry.ticket_nonce_length);
                        context->tls13_resume_nonce_length=entry.ticket_nonce_length;
                        context->tls13_resume_age_add=entry.ticket_age_add;
                        context->tls13_resume_lifetime=(entry.ticket_lifetime>HTLS_TLS13_TICKET_MAX_LIFETIME)
                                                        ?HTLS_TLS13_TICKET_MAX_LIFETIME:entry.ticket_lifetime;
                        context->tls13_resume_timestamp=entry.htls_tls_timestamp;
                        context->tls13_max_early_data=entry.max_early_data;
                        context->tls13_resume_cipher_suite=entry.cipher_suite;
                        context->tls13_resume_prf_hash=entry.prf_hash;
                        if(entry.flags.has_ticket && (entry.ticket_length>0) && (entry.ticket_length<=sizeof(context->client_ticket)))
                        {
                            memcpy(context->client_ticket,entry.htls_tls_ticket,entry.ticket_length);
                            context->client_ticket_length=entry.ticket_length;
                            context->flags.ticket_requested=true;
                        }
                    }
                    else
                    {
                        context->flags.tls13_resume_requested=false;
                        context->flags.tls13_resume_binding_ok=false;
                    }
                }
                else if(!entry.flags.tls13)
                {
                    memcpy(context->resume_master_secret,entry.master_secret,sizeof(context->resume_master_secret));
                    context->resume_cipher_suite=entry.cipher_suite;
                    context->resume_prf_hash=entry.prf_hash;
                    context->flags.resume_use_extended_master_secret=entry.flags.use_extended_master_secret;
                    context->flags.resume_requested=true;
                    if(entry.flags.has_ticket && (entry.ticket_length>0) && (entry.ticket_length<=sizeof(context->client_ticket)))
                    {
                        memcpy(context->client_ticket,entry.htls_tls_ticket,entry.ticket_length);
                        context->client_ticket_length=entry.ticket_length;
                        context->flags.ticket_requested=true;
                    }
                }
            }
        }
        if(config->flags.request_session_ticket)
        {
            context->flags.ticket_requested=true;
        }
    }
    if(!htls_random_init(context))
    {
        htls_secure_zero(context,total_size);
        return NULL;
    }
    if((hsha2_sha256_starts(&context->transcript_sha256)!=0)
            || (hsha2_sha384_starts(&context->transcript_sha384)!=0)
            || (hsha2_sha512_starts(&context->transcript_sha512)!=0)
            || (hmd5_starts(&context->transcript_md5)!=0)
            || (hsha1_starts(&context->transcript_sha1)!=0)
            || (hsm3_starts(&context->transcript_sm3)!=0)
            || (hstreebog256_starts(&context->transcript_gost)!=0))
    {
        htls_secure_zero(context,total_size);
        return NULL;
    }
    if(config->role==HTLS_ROLE_CLIENT)
    {
        htls_random(context,context->client_random,sizeof(context->client_random));
    }
    if((context->htls_tls_role==HTLS_ROLE_SERVER) && context->htls_tls_config.flags.early_data_replay_cache)
    {
        if(!htls_replay_cache_acquire())
        {
            return NULL;
        }
        if(htls_persist_config_any(&context->htls_tls_config.early_data_replay_persist))
        {
            (void)htls_replay_cache_load_auto(&context->htls_tls_config.early_data_replay_persist);
        }
    }
    return context;
}

htls_context_t *htls_context_create(const htls_tls_config_t *config)
{
    size_t buffer_size=htls_context_buffer_size(config);
    if(buffer_size==0)
    {
        return NULL;
    }
    void *buffer=hmalloc(buffer_size);
    if(buffer==NULL)
    {
        return NULL;
    }
    htls_context_t *context=htls_context_init(buffer,buffer_size,config);
    if(context==NULL)
    {
        hfree(buffer);
        return NULL;
    }
    context->flags.heap_allocated=true;
    return context;
}

static void h_htls_context_deinit(htls_context_t *context)
{
    if(context!=NULL)
    {
        htls_net_close(&context->htls_tls_net);
        htls_ech_context_cleanup(context);
        if((context->htls_tls_role==HTLS_ROLE_SERVER) && context->htls_tls_config.flags.early_data_replay_cache)
        {
            htls_replay_cache_release();
        }
        htls_renegotiation_free(context);
        if(context->peer_leaf_certificate!=NULL)
        {
            htls_secure_zero(context->peer_leaf_certificate,context->peer_leaf_certificate_length);
            hfree(context->peer_leaf_certificate);
        }
        if(context->peer_issuer_certificate!=NULL)
        {
            htls_secure_zero(context->peer_issuer_certificate,context->peer_issuer_certificate_length);
            hfree(context->peer_issuer_certificate);
        }
        if(context->read_des3!=NULL)
        {
            htls_secure_zero(context->read_des3,sizeof(hdes3_key_t));
            hfree(context->read_des3);
            context->read_des3=NULL;
        }
        if(context->write_des3!=NULL)
        {
            htls_secure_zero(context->write_des3,sizeof(hdes3_key_t));
            hfree(context->write_des3);
            context->write_des3=NULL;
        }
        htls_peer_key_clear(context);
        htls_client_peer_key_clear(context);
        if(context->custom_extension_state!=NULL)
        {
            htls_secure_zero(context->custom_extension_state,sizeof(htls_custom_extension_state_t));
            hfree(context->custom_extension_state);
            context->custom_extension_state=NULL;
        }
        if((context->htls_tls_protection.cbc.is_aria || context->htls_tls_protection.cbc.is_camellia
                || context->htls_tls_protection.cbc.is_seed || context->htls_tls_protection.cbc.is_idea)
                && (context->htls_tls_protection.cbc.keys.dynamic_keys!=NULL))
        {
            htls_secure_zero(context->htls_tls_protection.cbc.keys.dynamic_keys,sizeof(htls_block_cipher_keys_t));
            hfree(context->htls_tls_protection.cbc.keys.dynamic_keys);
            context->htls_tls_protection.cbc.keys.dynamic_keys=NULL;
        }
        if(context->dh_state!=NULL)
        {
            htls_secure_zero(context->dh_state,sizeof(htls_dh_state_t));
            hfree(context->dh_state);
            context->dh_state=NULL;
        }
        if(context->srp_state!=NULL)
        {
            htls_secure_zero(context->srp_state,sizeof(htls_srp_state_t));
            hfree(context->srp_state);
            context->srp_state=NULL;
        }
        size_t total_size=context->total_size;
        if(total_size<sizeof(*context))
        {
            total_size=sizeof(*context);
        }
        htls_secure_zero(context,total_size);
    }
}

static void h_htls_context_free(htls_context_t *context)
{
    if(context!=NULL)
    {
        bool heap_allocated=context->flags.heap_allocated;
        h_htls_context_deinit(context);
        if(heap_allocated)
        {
            hfree(context);
        }
    }
}

static void *h_htls_context_get_io_usr(const htls_context_t *context)
{
    if(context==NULL)
    {
        return NULL;
    }
    return context->htls_tls_net.user;
}

static htls_net_t *h_htls_context_get_net(htls_context_t *context)
{
    if(context==NULL)
    {
        return NULL;
    }
    return &context->htls_tls_net;
}

const char *htls_error_string(htls_error_t error)
{
    switch(error)
    {
    case HTLS_ERROR_NONE:
        return "none";
    case HTLS_ERROR_INVALID_ARGUMENT:
        return "invalid argument";
    case HTLS_ERROR_INVALID_STATE:
        return "invalid state";
    case HTLS_ERROR_IO:
        return "io error";
    case HTLS_ERROR_PROTOCOL:
        return "protocol error";
    case HTLS_ERROR_DECODE:
        return "decode error";
    case HTLS_ERROR_DECRYPT:
        return "decrypt error";
    case HTLS_ERROR_BAD_CERTIFICATE:
        return "bad certificate";
    case HTLS_ERROR_CERTIFICATE_EXPIRED:
        return "certificate expired";
    case HTLS_ERROR_HOSTNAME_MISMATCH:
        return "hostname mismatch";
    case HTLS_ERROR_UNKNOWN_CA:
        return "unknown ca";
    case HTLS_ERROR_UNSUPPORTED:
        return "unsupported";
    case HTLS_ERROR_NO_CIPHER:
        return "no cipher";
    case HTLS_ERROR_ALERT_RECEIVED:
        return "alert received";
    case HTLS_ERROR_INTERNAL:
        return "internal error";
    case HTLS_ERROR_CERTIFICATE_CHAIN_TOO_LONG:
        return "certificate chain too long";
    case HTLS_ERROR_HANDSHAKE_TOO_LARGE:
        return "handshake too large";
    case HTLS_ERROR_RECORD_TOO_LARGE:
        return "record too large";
    case HTLS_ERROR_ILLEGAL_PARAMETER:
        return "illegal parameter";
    case HTLS_ERROR_ECH_REJECTED:
        return "ech rejected";
    case HTLS_ERROR_MISSING_EXTENSION:
        return "missing extension";
    case HTLS_ERROR_UNKNOWN_PSK_IDENTITY:
        return "unknown psk identity";
    case HTLS_ERROR_UNSUPPORTED_EXTENSION:
        return "unsupported extension";
    case HTLS_ERROR_NO_APPLICATION_PROTOCOL:
        return "no application protocol";
    case HTLS_ERROR_UNSUPPORTED_CERTIFICATE:
        return "unsupported certificate";
    case HTLS_ERROR_WRONG_CERTIFICATE_TYPE:
        return "wrong certificate type";
    case HTLS_ERROR_CERTIFICATE_REQUIRED:
        return "certificate required";
    case HTLS_ERROR_HSM:
        return "hsm error";
    case HTLS_ERROR_HSM_PENDING:
        return "hsm operation pending";
    default:
        break;
    }
    return "unknown error";
}

static htls_error_t h_htls_get_error(const htls_context_t *context)
{
    if(context==NULL)
    {
        return HTLS_ERROR_INVALID_ARGUMENT;
    }
    return context->htls_tls_error;
}

static hhsm_error_t h_htls_get_hsm_error(const htls_context_t *context)
{
    if(context==NULL)
    {
        return HHSM_ERR_INVALID_ARGUMENT;
    }
    return context->hsm_error;
}

static size_t h_htls_get_error_history(const htls_context_t *context,htls_error_t *errors,size_t capacity)
{
    if(context==NULL)
    {
        return 0;
    }
    size_t count=context->error_queue_count;
    if(count>capacity)
    {
        count=capacity;
    }
    if(errors!=NULL)
    {
        for(size_t i=0;i<count;i++)
        {
            size_t index=(context->error_queue_head+HTLS_ERROR_QUEUE_CAPACITY-1-i)%HTLS_ERROR_QUEUE_CAPACITY;
            errors[i]=(htls_error_t)context->error_queue[index];
        }
    }
    else
    {
        count=context->error_queue_count;
    }
    return count;
}

static void h_htls_clear_error_history(htls_context_t *context)
{
    if(context==NULL)
    {
        return;
    }
    memset(context->error_queue,0,sizeof(context->error_queue));
    context->error_queue_head=0;
    context->error_queue_count=0;
}

static bool h_htls_is_ech_accepted(const htls_context_t *context)
{
    return (context!=NULL) && (context->tls13_state!=NULL) && context->tls13_state->ech_accepted;
}

static htls_result_t h_htls_renegotiate(htls_context_t *context)
{
    if(context==NULL)
    {
        return HTLS_ERROR;
    }
    if(context->htls_tls_role!=HTLS_ROLE_CLIENT)
    {
        htls_set_error(context,HTLS_ERROR_UNSUPPORTED);
        return HTLS_ERROR;
    }
    if(!htls_renegotiation_client_start(context))
    {
        htls_set_error(context,HTLS_ERROR_PROTOCOL);
        return HTLS_ERROR;
    }
    return HTLS_OK;
}

static void h_htls_set_nonblocking(htls_context_t *context,bool nonblocking)
{
    if(context==NULL) return;
    context->flags.nonblocking=nonblocking;
    context->htls_tls_config.flags.nonblocking=nonblocking;
}

static bool h_htls_is_nonblocking(const htls_context_t *context)
{
    return (context!=NULL)&&context->flags.nonblocking;
}

static htls_result_t h_htls_connect(htls_context_t *context)
{
    if(context==NULL)
    {
        return HTLS_ERROR;
    }
    if(context->htls_tls_state!=HTLS_STATE_CONNECTED)
    {
        if((context->htls_tls_state==HTLS_STATE_CLOSED) || context->flags.closed)
        {
            return HTLS_CLOSED;
        }
        if(context->htls_tls_state==HTLS_STATE_ERROR)
        {
            return HTLS_ERROR;
        }
    }

    if(context->htls_tls_state!=HTLS_STATE_CONNECTED)
    {
        htls_ops_emit_handshake_start(context);
    }
    for(;;)
    {
        htls_result_t result=htls_flush(context);
        if(result!=HTLS_OK)
        {
            return result;
        }
        if(context->flags.dtls)
        {
            result=h_htls_dtls_resume_handshake_send(context);
            if(result==HTLS_WANT_WRITE)
            {
                return result;
            }
        }
        if((result==HTLS_OK) && (context->htls_tls_role==HTLS_ROLE_CLIENT))
        {
            result=htls_tls13_pha_client_continue(context);
            if(result==HTLS_WANT_WRITE)
            {
                return result;
            }
        }
        if(result==HTLS_OK)
        {
            if(context->htls_tls_state==HTLS_STATE_CONNECTED)
            {
                htls_ops_emit_handshake_complete(context);
                return HTLS_OK;
            }
            if((context->htls_tls_state==HTLS_STATE_CLOSED) || context->flags.closed)
            {
                return HTLS_CLOSED;
            }
            if(context->htls_tls_state==HTLS_STATE_ERROR)
            {
                return HTLS_ERROR;
            }
            result=(context->htls_tls_role==HTLS_ROLE_CLIENT)?htls_client_step(context):htls_server_step(context);
        }
        if(result!=HTLS_OK)
        {
            if(context->flags.dtls && (result!=HTLS_ERROR))
            {
                htls_result_t retransmit_result=htls_dtls_retransmit_flight(context);
                if(retransmit_result==HTLS_ERROR)
                {
                    result=HTLS_ERROR;
                }
                else if((retransmit_result==HTLS_WANT_WRITE) && (result==HTLS_WANT_READ))
                {
                    result=HTLS_WANT_WRITE;
                }
            }
            if(result==HTLS_ERROR)
            {
                if(context->htls_tls_error==HTLS_ERROR_NONE)
                {
                    htls_set_error(context,HTLS_ERROR_INTERNAL);
                }
                htls_ops_emit_handshake_failure(context,(uint32_t)context->htls_tls_error);
                htls_session_cache_invalidate_context(context);
                htls_try_send_fatal_alert(context);
                htls_net_close(&context->htls_tls_net);
            }
            return result;
        }
    }
}

static htls_result_t h_htls_read(htls_context_t *context,uint8_t *buffer,size_t length,size_t *read_length)
{
    if((context==NULL) || (buffer==NULL) || (read_length==NULL))
    {
        return HTLS_ERROR;
    }
    *read_length=0;
    if((context->tls13_state!=NULL) && (context->htls_tls_role==HTLS_ROLE_SERVER)
            && (context->tls13_state->early_data_offset < context->tls13_state->early_data_length))
    {
        size_t available=context->tls13_state->early_data_length-context->tls13_state->early_data_offset;
        size_t copy_length=(length<available)?length:available;
        memcpy(buffer,context->tls13_state->early_data_buffer+context->tls13_state->early_data_offset,copy_length);
        context->tls13_state->early_data_offset+=copy_length;
        *read_length=copy_length;
        return HTLS_OK;
    }
    if((context->htls_tls_state!=HTLS_STATE_CONNECTED) && !context->flags.renegotiating)
    {
        htls_set_error(context,HTLS_ERROR_INVALID_STATE);
        return (context->htls_tls_state==HTLS_STATE_CLOSED)?HTLS_CLOSED:HTLS_ERROR;
    }
    if(context->application_offset < context->application_length)
    {
        size_t available=context->application_length-context->application_offset;
        size_t copy_length=(length<available)?length:available;
        memcpy(buffer,context->handshake_buffer+context->application_offset,copy_length);
        context->application_offset+=copy_length;
        *read_length=copy_length;
        return HTLS_OK;
    }
    context->application_offset=0;
    context->application_length=0;

    for(;;)
    {
        if(context->flags.renegotiating && (context->htls_tls_state!=HTLS_STATE_CONNECTED))
        {
            /* 重协商期间由read驱动握手，完成后继续返回应用数据。 */
            htls_result_t reneg_result=h_htls_connect(context);
            if(reneg_result==HTLS_ERROR)
            {
                return HTLS_ERROR;
            }
            if(reneg_result==HTLS_CLOSED)
            {
                return HTLS_CLOSED;
            }
            if(reneg_result==HTLS_WANT_WRITE)
            {
                return HTLS_WANT_WRITE;
            }
        }
        if(context->flags.dtls)
        {
            htls_result_t pending_result=h_htls_dtls_resume_handshake_send(context);
            if(pending_result!=HTLS_OK)
            {
                return pending_result;
            }
            /* CONNECTED后仍需驱动后握手flight（Finished/NST/KeyUpdate）重传。 */
            htls_result_t retransmit_result=htls_dtls_retransmit_flight(context);
            if(retransmit_result==HTLS_ERROR)
            {
                return HTLS_ERROR;
            }
            if(retransmit_result==HTLS_WANT_WRITE)
            {
                return HTLS_WANT_WRITE;
            }
        }
        if(context->htls_tls_role==HTLS_ROLE_CLIENT)
        {
            htls_result_t pha_result=htls_tls13_pha_client_continue(context);
            if(pha_result!=HTLS_OK)
            {
                return pha_result;
            }
        }
        if(context->tx_length > context->tx_offset)
        {
            htls_result_t flush_result=htls_flush(context);
            if(flush_result!=HTLS_OK)
            {
                return flush_result;
            }
        }
        int result=htls_pump(context);
        if(context->application_offset < context->application_length)
        {
            size_t available=context->application_length-context->application_offset;
            size_t copy_length=(length<available)?length:available;
            memcpy(buffer,context->handshake_buffer+context->application_offset,copy_length);
            context->application_offset+=copy_length;
            *read_length=copy_length;
            return HTLS_OK;
        }
        if(result==HTLS_WANT_READ)
        {
            return HTLS_WANT_READ;
        }
        if(result!=0)
        {
            if(context->htls_tls_state!=HTLS_STATE_CLOSED)
            {
                if(context->htls_tls_error==HTLS_ERROR_NONE)
                {
                    htls_set_error(context,HTLS_ERROR_PROTOCOL);
                }
                htls_try_send_fatal_alert(context);
                htls_net_close(&context->htls_tls_net);
            }
            return (context->htls_tls_state==HTLS_STATE_CLOSED)?HTLS_CLOSED:HTLS_ERROR;
        }
        if(context->htls_tls_state==HTLS_STATE_CLOSED)
        {
            return HTLS_CLOSED;
        }
    }
}

static htls_result_t h_htls_write(htls_context_t *context,const uint8_t *buffer,size_t length,size_t *written_length)
{
    if((context==NULL) || ((buffer==NULL) && (length>0)) || (written_length==NULL))
    {
        return HTLS_ERROR;
    }
    *written_length=0;
    if((context->htls_tls_state!=HTLS_STATE_CONNECTED) && !context->flags.renegotiating)
    {
        htls_set_error(context,HTLS_ERROR_INVALID_STATE);
        return (context->htls_tls_state==HTLS_STATE_CLOSED)?HTLS_CLOSED:HTLS_ERROR;
    }
    if(context->flags.renegotiating && (context->htls_tls_state!=HTLS_STATE_CONNECTED))
    {
        /* 重协商握手期间不交错应用数据，调用方应排队并在完成后重试。 */
        return HTLS_WANT_WRITE;
    }
    if(context->flags.dtls)
    {
        htls_result_t pending_result=h_htls_dtls_resume_handshake_send(context);
        if(pending_result!=HTLS_OK)
        {
            return pending_result;
        }
    }
    if(context->htls_tls_role==HTLS_ROLE_CLIENT)
    {
        htls_result_t pha_result=htls_tls13_pha_client_continue(context);
        if(pha_result!=HTLS_OK)
        {
            return pha_result;
        }
    }
    if(context->tx_length > context->tx_offset)
    {
        htls_result_t result=htls_flush(context);
        if(result!=HTLS_OK)
        {
            return result;
        }
    }

    size_t offset=0;
    while(offset < length)
    {
        size_t chunk=length-offset;
        size_t tx_record_size=htls_tx_record_size(context);
        if(chunk > tx_record_size)
        {
            chunk=tx_record_size;
        }
        if(!htls_record_append(context,HTLS_CONTENT_APPLICATION_DATA,buffer+offset,chunk))
        {
            htls_set_error(context,HTLS_ERROR_INTERNAL);
            return HTLS_ERROR;
        }
        offset+=chunk;
        *written_length=offset;
        htls_result_t result=htls_flush(context);
        if(result!=HTLS_OK)
        {
            return result;
        }
    }
    return HTLS_OK;
}

static htls_result_t h_htls_send_fatal_alert(htls_context_t *context,uint8_t alert)
{
    if(context==NULL)
    {
        return HTLS_ERROR;
    }
    if(context->flags.quic)
    {
        htls_set_error(context,HTLS_ERROR_UNSUPPORTED);
        return HTLS_ERROR;
    }
    uint8_t description=0;
    if(!htls_fatal_alert_wire_description(context,alert,&description))
    {
        htls_set_error(context,HTLS_ERROR_INVALID_ARGUMENT);
        return HTLS_ERROR;
    }
    if(context->flags.app_fatal_alert)
    {
        if(description!=(uint8_t)context->flags.fatal_alert_description)
        {
            htls_set_error(context,HTLS_ERROR_INVALID_STATE);
            return HTLS_ERROR;
        }
    }
    else
    {
        if(context->flags.alert_sent || context->flags.peer_fatal_alert
                || context->flags.closed
                || (context->htls_tls_state==HTLS_STATE_CLOSED)
                || (context->htls_tls_state==HTLS_STATE_ERROR))
        {
            htls_set_error(context,HTLS_ERROR_INVALID_STATE);
            return HTLS_ERROR;
        }
        context->flags.alert_sent=true;
        context->flags.app_fatal_alert=true;
        context->flags.fatal_alert_queued=false;
        context->flags.fatal_alert_description=description;
        htls_session_cache_invalidate_context(context);
        htls_dtls_stop_timer(context);
        context->htls_tls_state=HTLS_STATE_ERROR;
    }
    htls_result_t result=htls_fatal_alert_dispatch(context);
    if(result==HTLS_OK)
    {
        context->flags.app_fatal_alert=false;
        context->flags.fatal_alert_queued=false;
        context->htls_tls_state=HTLS_STATE_ERROR;
        htls_set_error(context,HTLS_ERROR_INVALID_STATE);
        htls_net_close(&context->htls_tls_net);
        htls_ops_emit_connection_close(context,HTLS_OPS_REASON_FATAL_ALERT,description);
    }
    else if(result!=HTLS_WANT_WRITE)
    {
        context->flags.app_fatal_alert=false;
        context->flags.fatal_alert_queued=false;
        context->htls_tls_state=HTLS_STATE_ERROR;
        if(context->htls_tls_error==HTLS_ERROR_NONE)
        {
            htls_set_error(context,HTLS_ERROR_INVALID_STATE);
        }
        htls_net_close(&context->htls_tls_net);
        htls_ops_emit_connection_close(context,HTLS_OPS_REASON_FATAL_ALERT,description);
    }
    else
    {
        context->htls_tls_state=HTLS_STATE_ERROR;
        htls_set_error(context,HTLS_ERROR_INVALID_STATE);
    }
    return result;
}

static htls_result_t h_htls_shutdown(htls_context_t *context)
{
    if(context==NULL)
    {
        return HTLS_ERROR;
    }
    if(context->htls_tls_state==HTLS_STATE_CLOSED)
    {
        return HTLS_OK;
    }
    if((context->htls_tls_state==HTLS_STATE_ERROR) || context->flags.alert_sent || context->flags.peer_fatal_alert)
    {
        htls_set_error(context,HTLS_ERROR_INVALID_STATE);
        return HTLS_ERROR;
    }
    if(context->htls_tls_state==HTLS_STATE_CONNECTED)
    {
        if(!context->flags.closed)
        {
            if(!htls_record_append(context,HTLS_CONTENT_ALERT,(const uint8_t *)"\x01\x00",2))
            {
                htls_set_error(context,HTLS_ERROR_INTERNAL);
                return HTLS_ERROR;
            }
            htls_ops_emit_alert_sent(context,1,0);
            context->flags.closed=true;
        }
        htls_result_t result=htls_flush(context);
        if(result!=HTLS_OK)
        {
            return result;
        }
    }
    context->htls_tls_state=HTLS_STATE_CLOSED;
    htls_net_close(&context->htls_tls_net);
    htls_ops_emit_connection_close(context,HTLS_OPS_REASON_SHUTDOWN,0);
    return HTLS_OK;
}

static bool h_htls_export_keying_material(const htls_context_t *context,const char *label,const uint8_t *context_value,size_t context_length,uint8_t *output,size_t output_length)
{
    static const uint8_t empty[1]={0};
    if((context==NULL) || (label==NULL) || (output==NULL) || (output_length==0) || !context->flags.tls13)
    {
        return false;
    }
    if((context_value==NULL) && (context_length>0))
    {
        return false;
    }
    uint8_t secret[HTLS_MAX_HASH_LENGTH];
    uint8_t context_hash[HTLS_MAX_HASH_LENGTH];
    size_t hash_length=context->tls13_hash_length;
    if((hash_length==0) || (hash_length>sizeof(secret)))
    {
        return false;
    }
    if(context->prf_hash==HTLS_PRF_GOST)
    {
        (void)hstreebog256((context_length>0)?context_value:empty,context_length,context_hash);
    }
    else if(context->prf_hash==HTLS_PRF_SHA384)
    {
        (void)hsha2_sha384((context_length>0)?context_value:empty,context_length,context_hash);
    }
    else if(context->prf_hash==HTLS_PRF_SM3)
    {
        (void)hsm3_sm3((context_length>0)?context_value:empty,context_length,context_hash);
    }
    else
    {
        (void)hsha2_sha256((context_length>0)?context_value:empty,context_length,context_hash);
    }
    bool ok=htls_tls13_derive_secret_empty(context->flags.dtls13,context->prf_hash,context->tls13_exporter_master_secret,hash_length,label,secret)
            && htls_hkdf_expand_label(context->flags.dtls13,context->prf_hash,secret,hash_length,"exporter",context_hash,hash_length,output,output_length);
    htls_secure_zero(secret,sizeof(secret));
    return ok;
}

static htls_result_t h_htls_key_update(htls_context_t *context,bool request_update)
{
    if((context==NULL) || !context->flags.tls13 || (context->htls_tls_state!=HTLS_STATE_CONNECTED))
    {
        return HTLS_ERROR;
    }
    uint8_t body=request_update?1:0;
    if(context->flags.dtls13)
    {
        return htls_dtls13_send_key_update(context,request_update);
    }
    htls_result_t result=htls_send_post_handshake(context,HTLS_HANDSHAKE_KEY_UPDATE,&body,1);
    if(result==HTLS_ERROR)
    {
        return HTLS_ERROR;
    }
    if(!htls_tls13_update_traffic_secret(context,true))
    {
        return HTLS_ERROR;
    }
    return result;
}

static uint16_t h_htls_get_version(const htls_context_t *context)
{
    if(context==NULL)
    {
        return 0;
    }
    return context->negotiated_version;
}

static uint16_t h_htls_get_cipher_suite(const htls_context_t *context)
{
    if(context==NULL)
    {
        return 0;
    }
    return context->cipher_suite;
}

static const char *h_htls_get_alpn_protocol(const htls_context_t *context)
{
    if((context==NULL) || (context->alpn_protocol[0]=='\0'))
    {
        return NULL;
    }
    return context->alpn_protocol;
}

static bool h_htls_is_extended_master_secret(const htls_context_t *context)
{
    return (context!=NULL) && context->flags.use_extended_master_secret;
}

static bool h_htls_is_encrypt_then_mac(const htls_context_t *context)
{
    return (context!=NULL) && context->flags.encrypt_then_mac;
}

static const uint8_t *h_htls_get_signed_certificate_timestamp(const htls_context_t *context,size_t *length)
{
    if((context==NULL) || !context->flags.sct_received || (context->htls_tls_sct==NULL) || (context->htls_tls_sct_length==0))
    {
        if(length!=NULL) *length=0;
        return NULL;
    }
    if(length!=NULL) *length=context->htls_tls_sct_length;
    return context->htls_tls_sct;
}

static const uint8_t *h_htls_get_ocsp_nonce(const htls_context_t *context,size_t *length)
{
    if((context==NULL) || (context->htls_tls_ocsp_nonce==NULL) || (context->htls_tls_ocsp_nonce_length==0))
    {
        if(length!=NULL) *length=0;
        return NULL;
    }
    if(length!=NULL) *length=context->htls_tls_ocsp_nonce_length;
    return context->htls_tls_ocsp_nonce;
}

static bool h_htls_is_session_reused(const htls_context_t *context)
{
    if(context==NULL)
    {
        return false;
    }
    return context->flags.resuming
           || (context->flags.tls13 && context->flags.tls13_psk_selected
               && (context->tls13_psk_source==HTLS_TLS13_PSK_SOURCE_RESUMPTION));
}

static const char *h_htls_get_server_name(const htls_context_t *context)
{
    if(context==NULL)
    {
        return NULL;
    }
    if(context->flags.server_name_set)
    {
        return context->server_name;
    }
    return context->htls_tls_config.server_name;
}

#if HTLS_ENABLE_INTERNAL_TEST_API
bool htls_internal_test_renegotiating(const htls_context_t *context)
{
    return (context!=NULL) && context->flags.renegotiating;
}
bool htls_internal_test_dhe_psk_parse(htls_context_t *context,uint16_t suite,const uint8_t *body,size_t body_length)
{
    if(context==NULL)
    {
        return false;
    }
    context->htls_tls_role=HTLS_ROLE_CLIENT;
    context->negotiated_version=HTLS_VERSION_TLS12;
    if(!htls_cipher_suite_setup(context,suite))
    {
        return false;
    }
    return htls_parse_server_key_exchange(context,body,body_length);
}

const uint8_t *htls_internal_test_ffdhe2048(size_t *length)
{
    if(length!=NULL)
    {
        *length=sizeof(htls_ffdhe2048_p);
    }
    return htls_ffdhe2048_p;
}
#endif // HTLS_ENABLE_INTERNAL_TEST_API

static bool h_htls_is_post_handshake_auth_complete(const htls_context_t *context)
{
    if(context==NULL)
    {
        return false;
    }
    return context->flags.tls13_pha_complete;
}

static bool h_htls_request_post_handshake_auth(htls_context_t *context)
{
    if((context==NULL) || (context->htls_tls_role!=HTLS_ROLE_SERVER) || !context->flags.tls13
            || (context->htls_tls_state!=HTLS_STATE_CONNECTED) || !context->flags.tls13_pha_offered
            || (context->tls13_state==NULL) || (context->client_auth_state==NULL))
    {
        return false;
    }
    if(context->flags.tls13_pha_pending)
    {
        return false;
    }
    if(context->flags.client_certificate_type_mismatch)
    {
        if(context->htls_tls_config.flags.require_client_certificate)
        {
            htls_set_error(context,HTLS_ERROR_CERTIFICATE_REQUIRED);
            htls_try_send_fatal_alert(context);
            context->htls_tls_state=HTLS_STATE_CLOSED;
            htls_net_close(&context->htls_tls_net);
        }
        else
        {
            htls_set_error(context,HTLS_ERROR_WRONG_CERTIFICATE_TYPE);
        }
        return false;
    }
    if(!htls_tls13_pha_prepare(context))
    {
        return false;
    }
    context->tls13_state->pha_context_length=32;
    htls_random(context,context->tls13_state->pha_context,32);
    context->flags.tls13_pha_active=true;
    size_t body_length=0;
    bool ok=htls_tls13_build_certificate_request(context,context->message_buffer+4,context->message_capacity-4,&body_length);
    context->flags.tls13_pha_active=false;
    if(!ok)
    {
        return false;
    }
    htls_result_t result=htls_send_handshake(context,HTLS_HANDSHAKE_CERTIFICATE_REQUEST,context->message_buffer+4,body_length);
    if(result==HTLS_ERROR)
    {
        return false;
    }
    context->flags.tls13_pha_pending=true;
    context->flags.tls13_pha_complete=false;
    context->tls13_state->pha_step=0;
    return true;
}


static htls_result_t h_htls_write_early_data(htls_context_t *context,const uint8_t *buffer,size_t length,size_t *written_length)
{
    if((context==NULL) || ((buffer==NULL) && (length>0)) || (written_length==NULL))
    {
        return HTLS_ERROR;
    }
    *written_length=0;
    if((context->htls_tls_role!=HTLS_ROLE_CLIENT) || (context->max_version<HTLS_VERSION_TLS13)
            || (context->htls_tls_state!=HTLS_STATE_CLIENT_SERVER_HELLO)
            || context->flags.tls13_hrr_received
            || !context->flags.tls13_early_data_offered || (context->tls13_max_early_data==0)
            || (context->tls13_state==NULL) || !context->tls13_state->early_flags.initialized)
    {
        htls_set_error(context,HTLS_ERROR_INVALID_STATE);
        return HTLS_ERROR;
    }
    size_t offset=0;
    while(offset<length)
    {
        size_t sent=context->tls13_state->early_data_sent_length;
        if(sent>=context->tls13_max_early_data)
        {
            break;
        }
        size_t chunk=length-offset;
        size_t allowed=context->tls13_max_early_data-sent;
        size_t tx_record_size=htls_tx_record_size(context);
        if(chunk>tx_record_size)
        {
            chunk=tx_record_size;
        }
        if(chunk>allowed)
        {
            chunk=allowed;
        }
        if(!htls_record_append_early(context,HTLS_CONTENT_APPLICATION_DATA,buffer+offset,chunk))
        {
            htls_set_error(context,HTLS_ERROR_INTERNAL);
            return HTLS_ERROR;
        }
        offset+=chunk;
        context->tls13_state->early_data_sent_length+=chunk;
        *written_length=offset;
        htls_result_t result=htls_flush(context);
        if(result!=HTLS_OK)
        {
            return result;
        }
    }
    context->flags.tls13_early_data_sent=true;
    return HTLS_OK;
}

static bool h_htls_is_early_data_accepted(const htls_context_t *context)
{
    if(context==NULL)
    {
        return false;
    }
    return context->flags.tls13_early_data_accepted;
}


static int h_tls_lock(const htls_context_t *context)
{
    if(context==NULL)
    {
        return 0;
    }
    return htls_lock_acquire(context->htls_tls_config.lock_callback,context->htls_tls_config.unlock_callback,context->htls_tls_config.lock_usr);
}

static void h_tls_unlock(int lock_token,const htls_context_t *context)
{
    if(context==NULL)
    {
        return;
    }
#if HTLS_ENABLE_OPS_HOOKS
    htls_ops_dispatch_snapshot_t ops_snapshot;
    htls_ops_snapshot_take((htls_context_t *)context,&ops_snapshot);
#endif
    if(lock_token!=0)
    {
        htls_lock_release(lock_token,context->htls_tls_config.unlock_callback,context->htls_tls_config.lock_usr);
    }
#if HTLS_ENABLE_OPS_HOOKS
    htls_ops_snapshot_dispatch(&ops_snapshot);
#endif
}
bool htls_context_reload_server_certificate(htls_context_t *context,const htls_server_certificate_t *certificate)
{
    int lock_token=h_tls_lock(context);
    bool result=h_htls_context_reload_server_certificate(context,certificate);
    h_tls_unlock(lock_token,context);
    return result;
}
void *htls_context_get_io_usr(const htls_context_t *context)
{
    int lock_token=h_tls_lock(context);
    void *result=h_htls_context_get_io_usr(context);
    h_tls_unlock(lock_token,context);
    return result;
}
htls_net_t *htls_context_get_net(htls_context_t *context)
{
    int lock_token=h_tls_lock(context);
    htls_net_t *result=h_htls_context_get_net(context);
    h_tls_unlock(lock_token,context);
    return result;
}
htls_error_t htls_get_error(const htls_context_t *context)
{
    int lock_token=h_tls_lock(context);
    htls_error_t result=h_htls_get_error(context);
    h_tls_unlock(lock_token,context);
    return result;
}
hhsm_error_t htls_get_hsm_error(const htls_context_t *context)
{
    int lock_token=h_tls_lock(context);
    hhsm_error_t result=h_htls_get_hsm_error(context);
    h_tls_unlock(lock_token,context);
    return result;
}
size_t htls_get_error_history(const htls_context_t *context,htls_error_t *errors,size_t capacity)
{
    int lock_token=h_tls_lock(context);
    size_t result=h_htls_get_error_history(context,errors,capacity);
    h_tls_unlock(lock_token,context);
    return result;
}
void htls_clear_error_history(htls_context_t *context)
{
    int lock_token=h_tls_lock(context);
    h_htls_clear_error_history(context);
    h_tls_unlock(lock_token,context);
}
void htls_set_nonblocking(htls_context_t *context,bool nonblocking)
{
    int lock_token=h_tls_lock(context);
    h_htls_set_nonblocking(context,nonblocking);
    h_tls_unlock(lock_token,context);
}
bool htls_is_nonblocking(const htls_context_t *context)
{
    int lock_token=h_tls_lock(context);
    bool result=h_htls_is_nonblocking(context);
    h_tls_unlock(lock_token,context);
    return result;
}
htls_result_t htls_connect(htls_context_t *context)
{
    int lock_token=h_tls_lock(context);
    htls_result_t result=h_htls_connect(context);
    h_tls_unlock(lock_token,context);
    return result;
}
htls_result_t htls_renegotiate(htls_context_t *context)
{
    int lock_token=h_tls_lock(context);
    htls_result_t result=h_htls_renegotiate(context);
    h_tls_unlock(lock_token,context);
    return result;
}
bool htls_is_ech_accepted(const htls_context_t *context)
{
    int lock_token=h_tls_lock(context);
    bool result=h_htls_is_ech_accepted(context);
    h_tls_unlock(lock_token,context);
    return result;
}
bool htls_ech_get_retry_configs(const htls_context_t *context,const uint8_t **retry_configs,size_t *retry_configs_length)
{
    int lock_token=h_tls_lock(context);
    bool result=h_htls_ech_get_retry_configs(context,retry_configs,retry_configs_length);
    h_tls_unlock(lock_token,context);
    return result;
}
htls_result_t htls_read(htls_context_t *context,uint8_t *buffer,size_t length,size_t *read_length)
{
    int lock_token=h_tls_lock(context);
    htls_result_t result=h_htls_read(context,buffer,length,read_length);
    h_tls_unlock(lock_token,context);
    return result;
}
htls_result_t htls_write(htls_context_t *context,const uint8_t *buffer,size_t length,size_t *written_length)
{
    int lock_token=h_tls_lock(context);
    htls_result_t result=h_htls_write(context,buffer,length,written_length);
    h_tls_unlock(lock_token,context);
    return result;
}
htls_result_t htls_shutdown(htls_context_t *context)
{
    int lock_token=h_tls_lock(context);
    htls_result_t result=h_htls_shutdown(context);
    h_tls_unlock(lock_token,context);
    return result;
}
htls_result_t htls_send_fatal_alert(htls_context_t *context,uint8_t alert)
{
    int lock_token=h_tls_lock(context);
    htls_result_t result=h_htls_send_fatal_alert(context,alert);
    h_tls_unlock(lock_token,context);
    return result;
}
uint16_t htls_get_version(const htls_context_t *context)
{
    int lock_token=h_tls_lock(context);
    uint16_t result=h_htls_get_version(context);
    h_tls_unlock(lock_token,context);
    return result;
}
uint16_t htls_get_cipher_suite(const htls_context_t *context)
{
    int lock_token=h_tls_lock(context);
    uint16_t result=h_htls_get_cipher_suite(context);
    h_tls_unlock(lock_token,context);
    return result;
}
const char *htls_get_alpn_protocol(const htls_context_t *context)
{
    int lock_token=h_tls_lock(context);
    const char *result=h_htls_get_alpn_protocol(context);
    h_tls_unlock(lock_token,context);
    return result;
}
const char *htls_get_server_name(const htls_context_t *context)
{
    int lock_token=h_tls_lock(context);
    const char *result=h_htls_get_server_name(context);
    h_tls_unlock(lock_token,context);
    return result;
}
bool htls_export_keying_material(const htls_context_t *context,const char *label,const uint8_t *context_value,size_t context_length,uint8_t *output,size_t output_length)
{
    int lock_token=h_tls_lock(context);
    bool result=h_htls_export_keying_material(context,label,context_value,context_length,output,output_length);
    h_tls_unlock(lock_token,context);
    return result;
}
htls_result_t htls_key_update(htls_context_t *context,bool request_update)
{
    int lock_token=h_tls_lock(context);
    htls_result_t result=h_htls_key_update(context,request_update);
    h_tls_unlock(lock_token,context);
    return result;
}
bool htls_is_session_reused(const htls_context_t *context)
{
    int lock_token=h_tls_lock(context);
    bool result=h_htls_is_session_reused(context);
    h_tls_unlock(lock_token,context);
    return result;
}
bool htls_is_extended_master_secret(const htls_context_t *context)
{
    int lock_token=h_tls_lock(context);
    bool result=h_htls_is_extended_master_secret(context);
    h_tls_unlock(lock_token,context);
    return result;
}
bool htls_is_encrypt_then_mac(const htls_context_t *context)
{
    int lock_token=h_tls_lock(context);
    bool result=h_htls_is_encrypt_then_mac(context);
    h_tls_unlock(lock_token,context);
    return result;
}
const uint8_t *htls_get_signed_certificate_timestamp(const htls_context_t *context,size_t *length)
{
    int lock_token=h_tls_lock(context);
    const uint8_t *result=h_htls_get_signed_certificate_timestamp(context,length);
    h_tls_unlock(lock_token,context);
    return result;
}
const uint8_t *htls_get_ocsp_nonce(const htls_context_t *context,size_t *length)
{
    int lock_token=h_tls_lock(context);
    const uint8_t *result=h_htls_get_ocsp_nonce(context,length);
    h_tls_unlock(lock_token,context);
    return result;
}
bool htls_request_post_handshake_auth(htls_context_t *context)
{
    int lock_token=h_tls_lock(context);
    bool result=h_htls_request_post_handshake_auth(context);
    h_tls_unlock(lock_token,context);
    return result;
}
htls_result_t htls_write_early_data(htls_context_t *context,const uint8_t *buffer,size_t length,size_t *written_length)
{
    int lock_token=h_tls_lock(context);
    htls_result_t result=h_htls_write_early_data(context,buffer,length,written_length);
    h_tls_unlock(lock_token,context);
    return result;
}
bool htls_is_early_data_accepted(const htls_context_t *context)
{
    int lock_token=h_tls_lock(context);
    bool result=h_htls_is_early_data_accepted(context);
    h_tls_unlock(lock_token,context);
    return result;
}
bool htls_is_post_handshake_auth_complete(const htls_context_t *context)
{
    int lock_token=h_tls_lock(context);
    bool result=h_htls_is_post_handshake_auth_complete(context);
    h_tls_unlock(lock_token,context);
    return result;
}
void htls_context_deinit(htls_context_t *context)
{
    if(context==NULL)
    {
        return;
    }
    htls_lock_callback_t lock_callback=context->htls_tls_config.lock_callback;
    htls_unlock_callback_t unlock_callback=context->htls_tls_config.unlock_callback;
    void *lock_usr=context->htls_tls_config.lock_usr;
    int lock_token=htls_lock_acquire(lock_callback,unlock_callback,lock_usr);
#if HTLS_ENABLE_OPS_HOOKS
    htls_ops_destroy_capture_t ops_capture;
    htls_ops_capture_destroy(context,&ops_capture);
#endif
    h_htls_context_deinit(context);
    htls_lock_release(lock_token,unlock_callback,lock_usr);
#if HTLS_ENABLE_OPS_HOOKS
    htls_ops_dispatch_destroy(&ops_capture);
#endif
}

void htls_context_free(htls_context_t *context)
{
    if(context==NULL)
    {
        return;
    }
    htls_lock_callback_t lock_callback=context->htls_tls_config.lock_callback;
    htls_unlock_callback_t unlock_callback=context->htls_tls_config.unlock_callback;
    void *lock_usr=context->htls_tls_config.lock_usr;
    int lock_token=htls_lock_acquire(lock_callback,unlock_callback,lock_usr);
    bool heap_allocated=context->flags.heap_allocated;
#if HTLS_ENABLE_OPS_HOOKS
    htls_ops_destroy_capture_t ops_capture;
    htls_ops_capture_destroy(context,&ops_capture);
    h_htls_context_deinit(context);
    if(heap_allocated)
    {
        hfree(context);
    }
    htls_lock_release(lock_token,unlock_callback,lock_usr);
    htls_ops_dispatch_destroy(&ops_capture);
#else
    h_htls_context_deinit(context);
    if(heap_allocated)
    {
        hfree(context);
    }
    htls_lock_release(lock_token,unlock_callback,lock_usr);
#endif
}
