/***************************************************************
 * Name:      htls_config.c
 * Purpose:   实现htls配置接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-04
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
/* 本文件由htls.c包含,不单独编译。 */
#include "htls.h"

void htls_config_init(htls_config_t *config,htls_role_t role)
{
    if(config==NULL)
    {
        return;
    }
    memset(config,0,sizeof(*config));
    config->role=role;
}

void htls_config_set_io(htls_config_t *config,htls_read_callback_t read_callback,htls_write_callback_t write_callback,void *io_usr)
{
    if(config==NULL) return;
    config->read_callback=read_callback;
    config->write_callback=write_callback;
    config->io_usr=io_usr;
}

void htls_config_set_certificate(htls_config_t *config,const uint8_t *certificate,size_t certificate_length,const htls_certificate_t *certificate_chain,size_t certificate_chain_count)
{
    if(config==NULL) return;
    config->certificate=certificate;
    config->certificate_length=certificate_length;
    config->certificate_chain=certificate_chain;
    config->certificate_chain_count=certificate_chain_count;
}

void htls_config_set_rsa_private_key(htls_config_t *config,const uint8_t *rsa_n,size_t rsa_n_length,const uint8_t *rsa_e,size_t rsa_e_length,const uint8_t *rsa_d,size_t rsa_d_length)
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

void htls_config_set_rsa_crt(htls_config_t *config,const uint8_t *rsa_p,size_t rsa_p_length,const uint8_t *rsa_q,size_t rsa_q_length,const uint8_t *rsa_dp,size_t rsa_dp_length,const uint8_t *rsa_dq,size_t rsa_dq_length,const uint8_t *rsa_qinv,size_t rsa_qinv_length)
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

void htls_config_set_ec_private_key(htls_config_t *config,htls_ec_curve_t ec_curve,const uint8_t *ec_private_key,size_t ec_private_key_length)
{
    if(config==NULL) return;
    config->ec_curve=ec_curve;
    config->ec_private_key=ec_private_key;
    config->ec_private_key_length=ec_private_key_length;
}

void htls_config_set_eddsa_private_key(htls_config_t *config,htls_eddsa_algorithm_t algorithm,const uint8_t *eddsa_private_key,size_t eddsa_private_key_length)
{
    if(config==NULL) return;
    config->eddsa_algorithm=algorithm;
    config->eddsa_private_key=eddsa_private_key;
    config->eddsa_private_key_length=eddsa_private_key_length;
}

void htls_config_set_rsa_signature(htls_config_t *config,htls_rsa_signature_t rsa_signature)
{
    if(config==NULL) return;
    config->rsa_signature=rsa_signature;
}

void htls_config_set_encrypt_then_mac(htls_config_t *config,htls_etm_mode_t encrypt_then_mac)
{
    if(config==NULL) return;
    config->encrypt_then_mac=encrypt_then_mac;
}

void htls_config_set_verify(htls_config_t *config,htls_verify_mode_t verify_mode,const uint8_t *trust_anchor,size_t trust_anchor_length,const char *server_name,bool require_hostname)
{
    if(config==NULL) return;
    config->verify_mode=verify_mode;
    config->trust_anchor=trust_anchor;
    config->trust_anchor_length=trust_anchor_length;
    config->server_name=server_name;
    config->require_hostname=require_hostname;
}

void htls_config_set_client_auth(htls_config_t *config,bool request_client_certificate,bool require_client_certificate,const htls_certificate_t *client_trust_anchors,size_t client_trust_anchor_count)
{
    if(config==NULL) return;
    config->request_client_certificate=request_client_certificate;
    config->require_client_certificate=require_client_certificate;
    config->client_trust_anchors=client_trust_anchors;
    config->client_trust_anchor_count=client_trust_anchor_count;
}

void htls_config_set_protocol(htls_config_t *config,uint16_t min_version,uint16_t max_version,const uint16_t *cipher_suites,size_t cipher_suite_count)
{
    if(config==NULL) return;
    config->min_version=min_version;
    config->max_version=max_version;
    config->cipher_suites=cipher_suites;
    config->cipher_suite_count=cipher_suite_count;
    config->single_cipher_suite=0;
}

void htls_config_set_alpn(htls_config_t *config,const char * const *alpn_protocols,size_t alpn_protocol_count)
{
    if(config==NULL) return;
    config->alpn_protocols=alpn_protocols;
    config->alpn_protocol_count=alpn_protocol_count;
}

void htls_config_set_sni_callback(htls_config_t *config,htls_sni_callback_t sni_callback,void *sni_usr)
{
    if(config==NULL) return;
    config->sni_callback=sni_callback;
    config->sni_usr=sni_usr;
}

void htls_config_set_verify_callback(htls_config_t *config,htls_verify_callback_t verify_callback,void *verify_usr)
{
    if(config==NULL) return;
    config->verify_callback=verify_callback;
    config->verify_usr=verify_usr;
}

void htls_config_set_ocsp(htls_config_t *config,bool request_ocsp_stapling,const uint8_t *ocsp_response,size_t ocsp_response_length,htls_ocsp_response_callback_t ocsp_response_callback,void *ocsp_response_usr)
{
    if(config==NULL) return;
    config->request_ocsp_stapling=request_ocsp_stapling;
    config->ocsp_response=ocsp_response;
    config->ocsp_response_length=ocsp_response_length;
    config->ocsp_response_callback=ocsp_response_callback;
    config->ocsp_response_usr=ocsp_response_usr;
}

void htls_config_set_verify_ocsp_stapling(htls_config_t *config,bool verify_ocsp_stapling)
{
    if(config==NULL) return;
    config->verify_ocsp_stapling=verify_ocsp_stapling;
}

void htls_config_set_revocation(htls_config_t *config,htls_revocation_mode_t revocation_mode,bool revocation_soft_fail,const htls_certificate_t *crls,size_t crl_count,const htls_certificate_t *ocsp_responses,size_t ocsp_response_count)
{
    if(config==NULL) return;
    config->revocation_mode=revocation_mode;
    config->revocation_soft_fail=revocation_soft_fail;
    config->crls=crls;
    config->crl_count=crl_count;
    config->ocsp_responses=ocsp_responses;
    config->ocsp_response_count=ocsp_response_count;
}

void htls_config_set_revocation_max_age(htls_config_t *config,uint32_t revocation_max_age)
{
    if(config==NULL) return;
    config->revocation_max_age=revocation_max_age;
}

void htls_config_set_session_ticket_keys(htls_config_t *config,const uint8_t *session_ticket_keys,size_t session_ticket_key_length,size_t session_ticket_key_count)
{
    if(config==NULL) return;
    config->session_ticket_keys=session_ticket_keys;
    config->session_ticket_key_length=session_ticket_key_length;
    config->session_ticket_key_count=session_ticket_key_count;
    config->session_ticket_key=NULL;
}

void htls_config_set_revocation_fetch(htls_config_t *config,htls_revocation_fetch_callback_t revocation_fetch_callback,void *usr)
{
    if(config==NULL) return;
    config->revocation_fetch_callback=revocation_fetch_callback;
    config->revocation_fetch_usr=usr;
}

void htls_config_set_certificate_store(htls_config_t *config,const htls_certificate_store_t *certificate_store)
{
    if(config==NULL) return;
    config->certificate_store=certificate_store;
}

void htls_config_set_session_cache(htls_config_t *config,htls_session_cache_t *session_cache)
{
    if(config==NULL) return;
    config->session_cache=session_cache;
}

void htls_config_set_session_ticket(htls_config_t *config,bool request_session_ticket,const uint8_t *session_ticket_key,size_t session_ticket_key_length)
{
    if(config==NULL) return;
    config->request_session_ticket=request_session_ticket;
    config->session_ticket_key=session_ticket_key;
    config->session_ticket_key_length=session_ticket_key_length;
    config->session_ticket_keys=NULL;
    config->session_ticket_key_count=0;
}

void htls_config_set_buffer_sizes(htls_config_t *config,uint16_t max_record_size,uint16_t max_handshake_size)
{
    if(config==NULL) return;
    config->max_record_size=max_record_size;
    config->max_handshake_size=max_handshake_size;
}

void htls_config_set_max_record_size(htls_config_t *config,uint16_t max_record_size)
{
    if(config==NULL) return;
    config->max_record_size=max_record_size;
}

void htls_config_set_max_handshake_size(htls_config_t *config,uint16_t max_handshake_size)
{
    if(config==NULL) return;
    config->max_handshake_size=max_handshake_size;
}

void htls_config_set_max_transcript_size(htls_config_t *config,uint16_t max_transcript_size)
{
    if(config==NULL) return;
    config->max_transcript_size=max_transcript_size;
}

void htls_config_set_role(htls_config_t *config,htls_role_t role)
{
    if(config==NULL) return;
    config->role=role;
}

void htls_config_set_server_name(htls_config_t *config,const char *server_name)
{
    if(config==NULL) return;
    config->server_name=server_name;
}

void htls_config_set_trust_anchor(htls_config_t *config,const uint8_t *trust_anchor,size_t trust_anchor_length)
{
    if(config==NULL) return;
    config->trust_anchor=trust_anchor;
    config->trust_anchor_length=trust_anchor_length;
}

void htls_config_set_cipher_suites(htls_config_t *config,const uint16_t *cipher_suites,size_t cipher_suite_count)
{
    if(config==NULL) return;
    config->cipher_suites=cipher_suites;
    config->cipher_suite_count=cipher_suite_count;
    config->single_cipher_suite=0;
}

void htls_config_set_cipher_suite(htls_config_t *config,uint16_t cipher_suite)
{
    if(config==NULL) return;
    config->single_cipher_suite=cipher_suite;
    config->cipher_suites=NULL;
    config->cipher_suite_count=0;
}

void htls_config_set_min_version(htls_config_t *config,uint16_t min_version)
{
    if(config==NULL) return;
    config->min_version=min_version;
}

void htls_config_set_max_version(htls_config_t *config,uint16_t max_version)
{
    if(config==NULL) return;
    config->max_version=max_version;
}

void htls_config_set_request_client_certificate(htls_config_t *config,bool request_client_certificate)
{
    if(config==NULL) return;
    config->request_client_certificate=request_client_certificate;
}

void htls_config_set_require_client_certificate(htls_config_t *config,bool require_client_certificate)
{
    if(config==NULL) return;
    config->require_client_certificate=require_client_certificate;
}

void htls_config_set_require_client_ca_match(htls_config_t *config,bool require_client_ca_match)
{
    if(config==NULL) return;
    config->require_client_ca_match=require_client_ca_match;
}

void htls_config_set_request_ocsp_stapling(htls_config_t *config,bool request_ocsp_stapling)
{
    if(config==NULL) return;
    config->request_ocsp_stapling=request_ocsp_stapling;
}

void htls_config_set_ocsp_response(htls_config_t *config,const uint8_t *ocsp_response,size_t ocsp_response_length)
{
    if(config==NULL) return;
    config->ocsp_response=ocsp_response;
    config->ocsp_response_length=ocsp_response_length;
}

void htls_config_set_require_hostname(htls_config_t *config,bool require_hostname)
{
    if(config==NULL) return;
    config->require_hostname=require_hostname;
}

void htls_config_set_verify_mode(htls_config_t *config,htls_verify_mode_t verify_mode)
{
    if(config==NULL) return;
    config->verify_mode=verify_mode;
}
