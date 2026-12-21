/***************************************************************
 * Name:      htls_tls_config.c
 * Purpose:   实现htls配置接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-04
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
/* 本文件由htls.c包含,不单独编译。 */
#include "htls_tls.h"
#include "htls_internal.h"

void htls_tls_config_apply_profile(htls_tls_config_t *config,htls_role_t role,htls_tls_profile_t profile)
{
    if(config==NULL)
    {
        return;
    }
    switch(profile)
    {
    case HTLS_TLS_PROFILE_MIN:
    {
        config->max_record_size=512;
        config->max_transcript_size=512;
        config->max_handshake_size=(role==HTLS_ROLE_CLIENT)?1536:1024;
        config->min_version=HTLS_VERSION_TLS10;
        config->max_version=HTLS_VERSION_TLS12;
        config->flags.request_session_ticket=false;
        config->flags.post_handshake_auth=false;
        break;
    }
    case HTLS_TLS_PROFILE_FULL:
    {
        config->max_record_size=16384;
        config->max_handshake_size=65535;
        config->max_transcript_size=65535;
        config->max_certificate_chain=32;
        config->revocation_max_age=86400;
        config->min_version=HTLS_VERSION_TLS10;
        config->max_version=HTLS_VERSION_TLS13;
        config->flags.request_session_ticket=true;
        config->flags.post_handshake_auth=true;
        break;
    }
    case HTLS_TLS_PROFILE_DEFAULT:
    default:
    {
        config->max_record_size=0;
        config->max_handshake_size=0;
        config->max_transcript_size=0;
        config->max_certificate_chain=0;
        config->revocation_max_age=0;
        config->min_version=0;
        config->max_version=0;
        config->flags.request_session_ticket=false;
        config->flags.post_handshake_auth=false;
        break;
    }
    }
}

void htls_tls_config_init(htls_tls_config_t *config,htls_role_t role,htls_tls_profile_t profile)
{
    if(config==NULL)
    {
        return;
    }
    memset(config,0,sizeof(*config));
    config->role=role;
    config->session_ticket_lifetime=86400;
    config->ticket_age_tolerance_ms=10000;
    htls_net_init(&config->net);
    htls_tls_config_apply_profile(config,role,profile);
}

static bool htls_tls_config_set_certificate_type_list(uint8_t *types,size_t *type_count,
        const uint8_t *new_types,size_t count)
{
    if(type_count==NULL)
    {
        return false;
    }
    if(count==0)
    {
        memset(types,0,HTLS_MAX_CERTIFICATE_TYPES);
        *type_count=0;
        return true;
    }
    if((new_types==NULL) || (count>HTLS_MAX_CERTIFICATE_TYPES))
    {
        return false;
    }
    for(size_t i=0; i<count; i++)
    {
        if(!htls_certificate_type_valid(new_types[i]))
        {
            return false;
        }
        for(size_t j=0; j<i; j++)
        {
            if(new_types[j]==new_types[i])
            {
                return false;
            }
        }
    }
    memset(types,0,HTLS_MAX_CERTIFICATE_TYPES);
    memcpy(types,new_types,count);
    *type_count=count;
    return true;
}

bool htls_tls_config_set_server_certificate_types(htls_tls_config_t *config,const uint8_t *types,size_t count)
{
    if(config==NULL)
    {
        return false;
    }
    return htls_tls_config_set_certificate_type_list(config->server_certificate_types,
            &config->server_certificate_type_count,types,count);
}

bool htls_tls_config_set_client_certificate_types(htls_tls_config_t *config,const uint8_t *types,size_t count)
{
    if(config==NULL)
    {
        return false;
    }
    return htls_tls_config_set_certificate_type_list(config->client_certificate_types,
            &config->client_certificate_type_count,types,count);
}

void htls_tls_config_set_io(htls_tls_config_t *config,htls_net_read_callback_t read_callback,htls_net_write_callback_t write_callback,void *io_usr)
{
    if(config==NULL) return;
    config->net.read_callback=read_callback;
    config->net.write_callback=write_callback;
    config->net.user=io_usr;
    config->net.flags.stream=1;
}

void htls_tls_config_set_net(htls_tls_config_t *config,const htls_net_t *net)
{
    if(config==NULL) return;
    if(net==NULL)
    {
        htls_net_init(&config->net);
        return;
    }
    config->net=*net;
}

void htls_tls_config_set_certificate(htls_tls_config_t *config,const uint8_t *certificate,size_t certificate_length,const htls_certificate_t *certificate_chain,size_t certificate_chain_count)
{
    if(config==NULL) return;
    config->certificate=certificate;
    config->certificate_length=certificate_length;
    config->certificate_chain=certificate_chain;
    config->certificate_chain_count=certificate_chain_count;
}

void htls_tls_config_set_rsa_private_key(htls_tls_config_t *config,const uint8_t *rsa_n,size_t rsa_n_length,const uint8_t *rsa_e,size_t rsa_e_length,const uint8_t *rsa_d,size_t rsa_d_length)
{
    if(config==NULL) return;
    config->rsa_n=rsa_n;
    config->rsa_n_length=rsa_n_length;
    config->rsa_e=rsa_e;
    config->rsa_e_length=rsa_e_length;
    config->rsa_d=rsa_d;
    config->rsa_d_length=rsa_d_length;
    /* 更新n/d时清除旧CRT参数，避免CRT与密钥不匹配 */
    config->rsa_p=NULL;
    config->rsa_p_length=0;
    config->rsa_q=NULL;
    config->rsa_q_length=0;
    config->rsa_dp=NULL;
    config->rsa_dp_length=0;
    config->rsa_dq=NULL;
    config->rsa_dq_length=0;
    config->rsa_qinv=NULL;
    config->rsa_qinv_length=0;
}

void htls_tls_config_set_rsa_crt(htls_tls_config_t *config,const uint8_t *rsa_p,size_t rsa_p_length,const uint8_t *rsa_q,size_t rsa_q_length,const uint8_t *rsa_dp,size_t rsa_dp_length,const uint8_t *rsa_dq,size_t rsa_dq_length,const uint8_t *rsa_qinv,size_t rsa_qinv_length)
{
    if(config==NULL) return;
    config->rsa_p=rsa_p;
    config->rsa_p_length=rsa_p_length;
    config->rsa_q=rsa_q;
    config->rsa_q_length=rsa_q_length;
    config->rsa_dp=rsa_dp;
    config->rsa_dp_length=rsa_dp_length;
    config->rsa_dq=rsa_dq;
    config->rsa_dq_length=rsa_dq_length;
    config->rsa_qinv=rsa_qinv;
    config->rsa_qinv_length=rsa_qinv_length;
}

void htls_tls_config_set_ec_private_key(htls_tls_config_t *config,htls_ec_curve_t ec_curve,const uint8_t *ec_private_key,size_t ec_private_key_length)
{
    if(config==NULL) return;
    config->ec_curve=ec_curve;
    config->ec_private_key=ec_private_key;
    config->ec_private_key_length=ec_private_key_length;
}

void htls_tls_config_set_dsa_private_key(htls_tls_config_t *config,const uint8_t *p,size_t p_length,const uint8_t *q,size_t q_length,const uint8_t *g,size_t g_length,const uint8_t *x,size_t x_length)
{
    if(config==NULL) return;
    config->dsa_p=p;
    config->dsa_p_length=p_length;
    config->dsa_q=q;
    config->dsa_q_length=q_length;
    config->dsa_g=g;
    config->dsa_g_length=g_length;
    config->dsa_x=x;
    config->dsa_x_length=x_length;
}

void htls_tls_config_set_sm2_private_key(htls_tls_config_t *config,const uint8_t *private_key,size_t private_key_length)
{
    if(config==NULL) return;
    config->sm2_private_key=private_key;
    config->sm2_private_key_length=private_key_length;
}

void htls_tls_config_set_dh_private_key(htls_tls_config_t *config,const uint8_t *private_key,size_t private_key_length)
{
    if(config==NULL) return;
    config->dh_private_key=private_key;
    config->dh_private_key_length=private_key_length;
}

void htls_tls_config_set_gost_private_key(htls_tls_config_t *config,htls_gost_curve_t curve,const uint8_t *private_key,size_t private_key_length)
{
    if(config==NULL) return;
    config->gost_curve=curve;
    config->gost_private_key=private_key;
    config->gost_private_key_length=private_key_length;
}

void htls_tls_config_set_eddsa_private_key(htls_tls_config_t *config,htls_eddsa_algorithm_t algorithm,const uint8_t *eddsa_private_key,size_t eddsa_private_key_length)
{
    if(config==NULL) return;
    config->eddsa_algorithm=algorithm;
    config->eddsa_private_key=eddsa_private_key;
    config->eddsa_private_key_length=eddsa_private_key_length;
}

void htls_tls_config_set_pq_private_key(htls_tls_config_t *config,htls_pq_signature_algorithm_t algorithm,const uint8_t *pq_private_key,size_t pq_private_key_length)
{
    if(config==NULL) return;
    config->pq_signature_algorithm=algorithm;
    config->pq_private_key=pq_private_key;
    config->pq_private_key_length=pq_private_key_length;
}

void htls_tls_config_set_hsm_key_binding(htls_tls_config_t *config,const hx509_hsm_key_binding_t *binding)
{
    if(config==NULL)
    {
        return;
    }
    config->hsm_key=binding;
    if(binding==NULL)
    {
        config->hsm_stateful_algorithm=HTLS_HSM_STATEFUL_NONE;
    }
}

void htls_tls_config_set_hsm_stateful_signature(htls_tls_config_t *config,htls_hsm_stateful_algorithm_t algorithm)
{
    if(config==NULL)
    {
        return;
    }
    if((algorithm==HTLS_HSM_STATEFUL_NONE) || (algorithm==HTLS_HSM_STATEFUL_LMS)
            || (algorithm==HTLS_HSM_STATEFUL_HSS) || (algorithm==HTLS_HSM_STATEFUL_XMSS))
    {
        config->hsm_stateful_algorithm=algorithm;
    }
}

void htls_server_certificate_set_hsm_binding(htls_server_certificate_t *certificate,const hx509_hsm_key_binding_t *binding,htls_hsm_stateful_algorithm_t stateful_algorithm)
{
    if(certificate==NULL)
    {
        return;
    }
    certificate->hsm_key=binding;
    if(binding==NULL)
    {
        certificate->hsm_stateful_algorithm=HTLS_HSM_STATEFUL_NONE;
    }
    else if((stateful_algorithm==HTLS_HSM_STATEFUL_NONE) || (stateful_algorithm==HTLS_HSM_STATEFUL_LMS)
            || (stateful_algorithm==HTLS_HSM_STATEFUL_HSS) || (stateful_algorithm==HTLS_HSM_STATEFUL_XMSS))
    {
        certificate->hsm_stateful_algorithm=stateful_algorithm;
    }
}

void htls_tls_config_set_rsa_signature(htls_tls_config_t *config,htls_rsa_signature_t rsa_signature)
{
    if(config==NULL) return;
    config->rsa_signature=rsa_signature;
}

void htls_tls_config_set_encrypt_then_mac(htls_tls_config_t *config,htls_etm_mode_t encrypt_then_mac)
{
    if(config==NULL) return;
    config->encrypt_then_mac=encrypt_then_mac;
}

void htls_tls_config_set_verify(htls_tls_config_t *config,htls_verify_mode_t verify_mode,const uint8_t *trust_anchor,size_t trust_anchor_length,const char *server_name,bool require_hostname)
{
    if(config==NULL) return;
    config->verify_mode=verify_mode;
    config->trust_anchor=trust_anchor;
    config->trust_anchor_length=trust_anchor_length;
    config->trust_anchors=NULL;
    config->trust_anchor_count=0;
    config->server_name=server_name;
    config->flags.require_hostname=require_hostname;
}

void htls_tls_config_set_client_auth(htls_tls_config_t *config,bool request_client_certificate,bool require_client_certificate,const htls_certificate_t *client_trust_anchors,size_t client_trust_anchor_count)
{
    if(config==NULL) return;
    config->flags.request_client_certificate=request_client_certificate;
    config->flags.require_client_certificate=require_client_certificate;
    config->client_trust_anchors=client_trust_anchors;
    config->client_trust_anchor_count=client_trust_anchor_count;
}

void htls_tls_config_set_protocol(htls_tls_config_t *config,uint16_t min_version,uint16_t max_version,const uint16_t *cipher_suites,size_t cipher_suite_count)
{
    if(config==NULL) return;
    config->min_version=min_version;
    config->max_version=max_version;
    config->cipher_suites=cipher_suites;
    config->cipher_suite_count=cipher_suite_count;
    config->single_cipher_suite=0;
}

void htls_tls_config_set_alpn(htls_tls_config_t *config,const char * const *alpn_protocols,size_t alpn_protocol_count)
{
    if(config==NULL) return;
    config->alpn_protocols=alpn_protocols;
    config->alpn_protocol_count=alpn_protocol_count;
}

void htls_tls_config_set_sni_callback(htls_tls_config_t *config,htls_sni_callback_t sni_callback,void *sni_usr)
{
    if(config==NULL) return;
    config->sni_callback=sni_callback;
    config->sni_usr=sni_usr;
}

void htls_tls_config_set_verify_callback(htls_tls_config_t *config,htls_verify_callback_t verify_callback,void *verify_usr)
{
    if(config==NULL) return;
    config->verify_callback=verify_callback;
    config->verify_usr=verify_usr;
}

void htls_tls_config_set_ocsp(htls_tls_config_t *config,bool request_ocsp_stapling,const uint8_t *ocsp_response,size_t ocsp_response_length,htls_ocsp_response_callback_t ocsp_response_callback,void *ocsp_response_usr)
{
    if(config==NULL) return;
    config->flags.request_ocsp_stapling=request_ocsp_stapling;
    config->ocsp_response=ocsp_response;
    config->ocsp_response_length=ocsp_response_length;
    config->ocsp_response_callback=ocsp_response_callback;
    config->ocsp_response_usr=ocsp_response_usr;
}

void htls_tls_config_set_ocsp_nonce(htls_tls_config_t *config,const uint8_t *nonce,size_t nonce_length)
{
    if(config==NULL) return;
    config->ocsp_nonce=nonce;
    config->ocsp_nonce_length=nonce_length;
}

void htls_tls_config_set_signed_certificate_timestamp(htls_tls_config_t *config,const uint8_t *sct,size_t sct_length)
{
    if(config==NULL) return;
    config->signed_certificate_timestamp=sct;
    config->signed_certificate_timestamp_length=sct_length;
}

void htls_tls_config_set_verify_ocsp_stapling(htls_tls_config_t *config,bool verify_ocsp_stapling)
{
    if(config==NULL) return;
    config->flags.verify_ocsp_stapling=verify_ocsp_stapling;
}

void htls_tls_config_set_revocation(htls_tls_config_t *config,htls_revocation_mode_t revocation_mode,bool revocation_soft_fail,const htls_certificate_t *crls,size_t crl_count,const htls_certificate_t *ocsp_responses,size_t ocsp_response_count)
{
    if(config==NULL) return;
    config->revocation_mode=revocation_mode;
    config->flags.revocation_soft_fail=revocation_soft_fail;
    config->crls=crls;
    config->crl_count=crl_count;
    config->ocsp_responses=ocsp_responses;
    config->ocsp_response_count=ocsp_response_count;
}

void htls_tls_config_set_revocation_max_age(htls_tls_config_t *config,uint32_t revocation_max_age)
{
    if(config==NULL) return;
    config->revocation_max_age=revocation_max_age;
}

void htls_tls_config_set_session_ticket_keys(htls_tls_config_t *config,const uint8_t *session_ticket_keys,size_t session_ticket_key_length,size_t session_ticket_key_count)
{
    if(config==NULL) return;
    config->session_ticket_keys=session_ticket_keys;
    config->session_ticket_key_length=session_ticket_key_length;
    config->session_ticket_key_count=session_ticket_key_count;
    config->session_ticket_key=NULL;
    config->ticket_key_ring=NULL;
}

void htls_tls_config_set_session_ticket_key_ring(htls_tls_config_t *config,htls_ticket_key_ring_t *ring)
{
    if(config==NULL) return;
    config->ticket_key_ring=ring;
    if(ring!=NULL)
    {
        config->session_ticket_key=NULL;
        config->session_ticket_key_length=0;
        config->session_ticket_keys=NULL;
        config->session_ticket_key_count=0;
    }
}

void htls_tls_config_set_revocation_fetch(htls_tls_config_t *config,htls_revocation_fetch_callback_t revocation_fetch_callback,void *usr)
{
    if(config==NULL) return;
    config->revocation_fetch_callback=revocation_fetch_callback;
    config->revocation_fetch_usr=usr;
}

void htls_tls_config_set_custom_extensions(htls_tls_config_t *config,const htls_custom_extension_set_t *extensions)
{
    if(config==NULL) return;
    config->custom_extensions=extensions;
}

void htls_tls_config_set_certificate_store(htls_tls_config_t *config,const htls_certificate_store_t *certificate_store)
{
    if(config==NULL) return;
    config->certificate_store=certificate_store;
}

void htls_tls_config_set_max_early_data_size(htls_tls_config_t *config,uint32_t max_early_data_size)
{
    if(config==NULL)
    {
        return;
    }
    config->max_early_data_size=max_early_data_size;
}

void htls_tls_config_set_early_data_replay_check(htls_tls_config_t *config,htls_early_data_replay_check_t callback,void *usr)
{
    if(config==NULL)
    {
        return;
    }
    config->early_data_replay_check=callback;
    config->early_data_replay_usr=usr;
}

void htls_tls_config_set_early_data_replay_cache(htls_tls_config_t *config,bool enable,uint32_t window_ms,uint32_t capacity)
{
    if(config==NULL)
    {
        return;
    }
    config->flags.early_data_replay_cache=enable;
    if(enable)
    {
        htls_replay_cache_configure(window_ms,capacity);
    }
}

void htls_tls_config_set_early_data_replay_persistence(htls_tls_config_t *config,const htls_persist_config_t *persist)
{
    if(config==NULL)
    {
        return;
    }
    if(persist==NULL)
    {
        memset(&config->early_data_replay_persist,0,sizeof(config->early_data_replay_persist));
    }
    else
    {
        config->early_data_replay_persist=*persist;
    }
}

void htls_tls_config_set_ech_client(htls_tls_config_t *config,const htls_ech_client_config_t *ech_config)
{
    if(config==NULL)
    {
        return;
    }
    config->ech_config=ech_config;
    config->flags.ech_enabled=(ech_config!=NULL);
}

void htls_tls_config_set_ech_server(htls_tls_config_t *config,const htls_ech_server_config_t *ech_config)
{
    if(config==NULL)
    {
        return;
    }
    config->ech_config=ech_config;
    config->flags.ech_enabled=(ech_config!=NULL);
}

void htls_tls_config_set_ech_fallback(htls_tls_config_t *config,bool fallback)
{
    if(config==NULL)
    {
        return;
    }
    config->flags.ech_fallback=fallback;
}

void htls_tls_config_set_session_cache(htls_tls_config_t *config,htls_session_cache_t *session_cache)
{
    if(config==NULL) return;
    config->session_cache=session_cache;
}

void htls_tls_config_set_quic_transport_parameters(htls_tls_config_t *config,const uint8_t *parameters,size_t length)
{
    if(config==NULL) return;
    config->quic_transport_parameters=parameters;
    config->quic_transport_parameters_length=length;
}

void htls_tls_config_set_session_ticket_lifetime(htls_tls_config_t *config,uint32_t lifetime_seconds)
{
    if(config==NULL)
    {
        return;
    }
    config->session_ticket_lifetime=lifetime_seconds;
}

void htls_tls_config_set_ticket_age_tolerance(htls_tls_config_t *config,uint32_t tolerance_ms)
{
    if(config==NULL)
    {
        return;
    }
    config->ticket_age_tolerance_ms=tolerance_ms;
}

void htls_tls_config_set_signature_algorithms(htls_tls_config_t *config,const uint16_t *algorithms,size_t count)
{
    if(config==NULL)
    {
        return;
    }
    config->signature_algorithms=algorithms;
    config->signature_algorithm_count=count;
}

void htls_tls_config_set_certificate_signature_algorithms(htls_tls_config_t *config,const uint16_t *algorithms,size_t count)
{
    if(config==NULL) return;
    config->certificate_signature_algorithms=algorithms;
    config->certificate_signature_algorithm_count=count;
}

void htls_tls_config_set_max_certificate_chain(htls_tls_config_t *config,size_t max_chain)
{
    if(config==NULL) return;
    if(max_chain>HTLS_MAX_CERTIFICATE_CHAIN)
    {
        max_chain=HTLS_MAX_CERTIFICATE_CHAIN;
    }
    config->max_certificate_chain=max_chain;
}

void htls_tls_config_set_send_fallback_scsv(htls_tls_config_t *config,bool enable)
{
    if(config==NULL) return;
    config->flags.send_fallback_scsv=enable;
}

void htls_tls_config_set_no_renegotiation(htls_tls_config_t *config,bool disable)
{
    if(config==NULL) return;
    config->flags.no_renegotiation=disable;
}

void htls_tls_config_set_keylog(htls_tls_config_t *config,htls_keylog_callback_t callback,void *usr)
{
    if(config==NULL) return;
    config->keylog_callback=callback;
    config->keylog_usr=usr;
}

void htls_tls_config_set_hybrid_kem(htls_tls_config_t *config,bool enable)
{
    if(config==NULL) return;
    config->flags.hybrid_kem=enable;
    /* 该接口固定表示X25519MLKEM768，清除可能存在的其它组选择。 */
    config->hybrid_kem_group_count=0;
    memset(config->hybrid_kem_groups,0,sizeof(config->hybrid_kem_groups));
}

static bool htls_tls_config_is_hybrid_kem_group(uint16_t group)
{
    switch(group)
    {
    case HTLS_HYBRID_KEM_GROUP_SECP256R1MLKEM512:
    case HTLS_HYBRID_KEM_GROUP_MLKEM512X25519:
    case HTLS_HYBRID_KEM_GROUP_SECP256R1MLKEM768:
    case HTLS_HYBRID_KEM_GROUP_X25519MLKEM768:
    case HTLS_HYBRID_KEM_GROUP_SECP384R1MLKEM1024:
    case HTLS_HYBRID_KEM_GROUP_CURVESM2MLKEM768:
    case HTLS_HYBRID_KEM_GROUP_MLKEM1024X448:
        return true;
    default:
        return false;
    }
}

void htls_tls_config_set_hybrid_kem_group(htls_tls_config_t *config,uint16_t group)
{
    if(config==NULL) return;
    if(!htls_tls_config_is_hybrid_kem_group(group))
    {
        return;
    }
    config->hybrid_kem_groups[0]=group;
    config->hybrid_kem_group_count=1;
    config->flags.hybrid_kem=true;
}

void htls_tls_config_set_hybrid_kem_groups(htls_tls_config_t *config,const uint16_t *groups,size_t count)
{
    if(config==NULL) return;
    size_t stored=0;
    if((groups!=NULL) && (count>0))
    {
        for(size_t i=0; (i<count) && (stored<HTLS_MAX_HYBRID_KEM_GROUPS); i++)
        {
            uint16_t group=groups[i];
            if(!htls_tls_config_is_hybrid_kem_group(group))
            {
                continue;
            }
            bool duplicate=false;
            for(size_t j=0; j<stored; j++)
            {
                if(config->hybrid_kem_groups[j]==group)
                {
                    duplicate=true;
                    break;
                }
            }
            if(!duplicate)
            {
                config->hybrid_kem_groups[stored++]=group;
            }
        }
    }
    if(stored>0)
    {
        config->hybrid_kem_group_count=stored;
        config->flags.hybrid_kem=true;
    }
    else
    {
        /* 全部组非法：关闭混合KEM，避免继续使用旧的flags状态。 */
        config->hybrid_kem_group_count=0;
        memset(config->hybrid_kem_groups,0,sizeof(config->hybrid_kem_groups));
        config->flags.hybrid_kem=false;
    }
}

static bool htls_tls_config_is_tls13_ffdhe_group(uint16_t group)
{
    switch(group)
    {
    case HTLS_FFDHE2048:
    case HTLS_FFDHE3072:
    case HTLS_FFDHE4096:
    case HTLS_FFDHE6144:
    case HTLS_FFDHE8192:
        return true;
    default:
        return false;
    }
}

void htls_tls_config_set_tls13_ffdhe_group(htls_tls_config_t *config,uint16_t group)
{
    if(config==NULL)
    {
        return;
    }
    if(!htls_tls_config_is_tls13_ffdhe_group(group))
    {
        return;
    }
    config->tls13_ffdhe_groups[0]=group;
    config->tls13_ffdhe_group_count=1;
    config->flags.tls13_ffdhe=true;
}

void htls_tls_config_set_tls13_ffdhe_groups(htls_tls_config_t *config,const uint16_t *groups,size_t count)
{
    if(config==NULL)
    {
        return;
    }
    size_t stored=0;
    if((groups!=NULL) && (count>0))
    {
        for(size_t i=0; (i<count) && (stored<HTLS_MAX_TLS13_FFDHE_GROUPS); i++)
        {
            uint16_t group=groups[i];
            if(!htls_tls_config_is_tls13_ffdhe_group(group))
            {
                continue;
            }
            bool duplicate=false;
            for(size_t j=0; j<stored; j++)
            {
                if(config->tls13_ffdhe_groups[j]==group)
                {
                    duplicate=true;
                    break;
                }
            }
            if(!duplicate)
            {
                config->tls13_ffdhe_groups[stored++]=group;
            }
        }
    }
    if(stored>0)
    {
        config->tls13_ffdhe_group_count=stored;
        config->flags.tls13_ffdhe=true;
    }
    else
    {
        config->tls13_ffdhe_group_count=0;
        memset(config->tls13_ffdhe_groups,0,sizeof(config->tls13_ffdhe_groups));
        config->flags.tls13_ffdhe=false;
    }
}

void htls_tls_config_set_lock(htls_tls_config_t *config,htls_lock_callback_t lock_callback,htls_unlock_callback_t unlock_callback,void *usr)
{
    if(config==NULL)
    {
        return;
    }
    config->lock_callback=lock_callback;
    config->unlock_callback=unlock_callback;
    config->lock_usr=usr;
}

void htls_tls_config_set_nonblocking(htls_tls_config_t *config,bool nonblocking)
{
    if(config==NULL) return;
    config->flags.nonblocking=nonblocking;
}

bool htls_tls_config_get_nonblocking(const htls_tls_config_t *config)
{
    return (config!=NULL)&&config->flags.nonblocking;
}

void htls_tls_config_set_session_ticket(htls_tls_config_t *config,bool request_session_ticket,const uint8_t *session_ticket_key,size_t session_ticket_key_length)
{
    if(config==NULL) return;
    config->flags.request_session_ticket=request_session_ticket;
    config->session_ticket_key=session_ticket_key;
    config->session_ticket_key_length=session_ticket_key_length;
    config->session_ticket_keys=NULL;
    config->session_ticket_key_count=0;
    config->ticket_key_ring=NULL;
}

void htls_tls_config_set_buffer_sizes(htls_tls_config_t *config,uint16_t max_record_size,uint16_t max_handshake_size)
{
    if(config==NULL) return;
    config->max_record_size=max_record_size;
    config->max_handshake_size=max_handshake_size;
}

void htls_tls_config_set_max_record_size(htls_tls_config_t *config,uint16_t max_record_size)
{
    if(config==NULL) return;
    config->max_record_size=max_record_size;
}

void htls_tls_config_set_max_handshake_size(htls_tls_config_t *config,uint16_t max_handshake_size)
{
    if(config==NULL) return;
    config->max_handshake_size=max_handshake_size;
}

void htls_tls_config_set_max_transcript_size(htls_tls_config_t *config,uint16_t max_transcript_size)
{
    if(config==NULL) return;
    config->max_transcript_size=max_transcript_size;
}

void htls_tls_config_set_role(htls_tls_config_t *config,htls_role_t role)
{
    if(config==NULL) return;
    config->role=role;
}

void htls_tls_config_set_server_name(htls_tls_config_t *config,const char *server_name)
{
    if(config==NULL) return;
    config->server_name=server_name;
}

void htls_tls_config_set_psk(htls_tls_config_t *config,const uint8_t *psk,size_t psk_length,const uint8_t *identity,size_t identity_length)
{
    if(config==NULL) return;
    config->psk=psk;
    config->psk_length=psk_length;
    config->psk_identity=identity;
    config->psk_identity_length=identity_length;
}

void htls_tls_config_set_psk_entries(htls_tls_config_t *config,const htls_psk_entry_t *entries,size_t count)
{
    if(config==NULL) return;
    config->psk_entries=entries;
    config->psk_entry_count=count;
}

void htls_tls_config_set_psk_key_exchange_modes(htls_tls_config_t *config,uint8_t modes)
{
    if(config==NULL) return;
    config->psk_key_exchange_modes=modes;
}

void htls_tls_config_set_srp_client(htls_tls_config_t *config,const char *username,const char *password)
{
    if(config==NULL) return;
    config->srp_username=username;
    config->srp_password=password;
}

void htls_tls_config_set_srp_server(htls_tls_config_t *config,htls_srp_verifier_callback_t callback,void *usr)
{
    if(config==NULL) return;
    config->srp_verifier_callback=callback;
    config->srp_verifier_usr=usr;
}

void htls_tls_config_set_srp_group(htls_tls_config_t *config,uint16_t bits)
{
    if(config==NULL) return;
    if(bits==0)
    {
        config->srp_group_bits=0;
        return;
    }
    if((bits==1024) || (bits==1536) || (bits==2048))
    {
        config->srp_group_bits=bits;
    }
}

void htls_tls_config_set_trust_anchor(htls_tls_config_t *config,const uint8_t *trust_anchor,size_t trust_anchor_length)
{
    if(config==NULL) return;
    config->trust_anchor=trust_anchor;
    config->trust_anchor_length=trust_anchor_length;
    config->trust_anchors=NULL;
    config->trust_anchor_count=0;
}

void htls_tls_config_set_trust_anchors(htls_tls_config_t *config,const htls_certificate_t *trust_anchors,size_t trust_anchor_count)
{
    if(config==NULL) return;
    config->trust_anchors=trust_anchors;
    config->trust_anchor_count=trust_anchor_count;
    config->trust_anchor=NULL;
    config->trust_anchor_length=0;
}

void htls_tls_config_set_cipher_suites(htls_tls_config_t *config,const uint16_t *cipher_suites,size_t cipher_suite_count)
{
    if(config==NULL) return;
    config->cipher_suites=cipher_suites;
    config->cipher_suite_count=cipher_suite_count;
    config->single_cipher_suite=0;
}

void htls_tls_config_set_cipher_suite(htls_tls_config_t *config,uint16_t cipher_suite)
{
    if(config==NULL) return;
    config->single_cipher_suite=cipher_suite;
    config->cipher_suites=NULL;
    config->cipher_suite_count=0;
}

void htls_tls_config_set_min_version(htls_tls_config_t *config,uint16_t min_version)
{
    if(config==NULL) return;
    config->min_version=min_version;
}

void htls_tls_config_set_max_version(htls_tls_config_t *config,uint16_t max_version)
{
    if(config==NULL) return;
    config->max_version=max_version;
}

void htls_tls_config_set_min_tls_version(htls_tls_config_t *config,uint16_t min_version)
{
    htls_tls_config_set_min_version(config,min_version);
}

void htls_tls_config_set_max_tls_version(htls_tls_config_t *config,uint16_t max_version)
{
    htls_tls_config_set_max_version(config,max_version);
}

void htls_tls_config_set_request_client_certificate(htls_tls_config_t *config,bool request_client_certificate)
{
    if(config==NULL) return;
    config->flags.request_client_certificate=request_client_certificate;
}

void htls_tls_config_set_require_client_certificate(htls_tls_config_t *config,bool require_client_certificate)
{
    if(config==NULL) return;
    config->flags.require_client_certificate=require_client_certificate;
}

void htls_tls_config_set_require_client_ca_match(htls_tls_config_t *config,bool require_client_ca_match)
{
    if(config==NULL) return;
    config->flags.require_client_ca_match=require_client_ca_match;
}

void htls_tls_config_set_request_ocsp_stapling(htls_tls_config_t *config,bool request_ocsp_stapling)
{
    if(config==NULL) return;
    config->flags.request_ocsp_stapling=request_ocsp_stapling;
}

void htls_tls_config_set_ocsp_response(htls_tls_config_t *config,const uint8_t *ocsp_response,size_t ocsp_response_length)
{
    if(config==NULL) return;
    config->ocsp_response=ocsp_response;
    config->ocsp_response_length=ocsp_response_length;
}

void htls_tls_config_set_require_hostname(htls_tls_config_t *config,bool require_hostname)
{
    if(config==NULL) return;
    config->flags.require_hostname=require_hostname;
}

void htls_tls_config_set_verify_mode(htls_tls_config_t *config,htls_verify_mode_t verify_mode)
{
    if(config==NULL) return;
    config->verify_mode=verify_mode;
}

#if HTLS_ENABLE_OPS_HOOKS
bool htls_tls_config_set_ops_hooks(htls_tls_config_t *config,const htls_ops_hooks_t *hooks)
{
    if(config==NULL)
    {
        return false;
    }
    if((hooks!=NULL) && !htls_ops_hooks_valid(hooks))
    {
        return false;
    }
    config->ops_hooks=hooks;
    return true;
}
#endif
