/***************************************************************
 * Name:      htls_dtls_config.c
 * Purpose:   实现htls DTLS配置
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-06
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "htls_dtls_config.h"
#include "string.h"

void htls_dtls_config_init(htls_dtls_config_t *config,htls_role_t role,htls_tls_profile_t profile)
{
    if(config==NULL)
    {
        return;
    }
    memset(config,0,sizeof(*config));
    htls_tls_config_init(&config->tls,role,profile);
    config->dtls_version=HTLS_DTLS_VERSION_1_2;
    config->max_datagram_size=1200;
    config->anti_replay_window=64;
    config->retransmit_timeout_ms=1000;
    config->max_retransmit=6;
    config->tls.min_version=HTLS_VERSION_TLS12;
    config->tls.max_version=HTLS_VERSION_TLS12;
    htls_net_set_stream(&config->tls.net,false);
}

void htls_dtls_config_set_nonblocking(htls_dtls_config_t *config,bool nonblocking)
{
    if(config==NULL) return;
    config->tls.flags.nonblocking=nonblocking;
}

void htls_dtls_config_set_lock(htls_dtls_config_t *config,htls_lock_callback_t lock_callback,htls_unlock_callback_t unlock_callback,void *usr)
{
    if(config==NULL)
    {
        return;
    }
    htls_tls_config_set_lock(&config->tls,lock_callback,unlock_callback,usr);
}

void htls_dtls_config_set_hsm_binding(htls_dtls_config_t *config,const hx509_hsm_key_binding_t *binding,htls_hsm_stateful_algorithm_t stateful_algorithm)
{
    if(config==NULL)
    {
        return;
    }
    htls_tls_config_set_hsm_key_binding(&config->tls,binding);
    if(binding!=NULL)
    {
        htls_tls_config_set_hsm_stateful_signature(&config->tls,stateful_algorithm);
    }
}

void htls_dtls_config_set_version(htls_dtls_config_t *config,uint16_t dtls_version)
{
    if(config==NULL)
    {
        return;
    }
    config->dtls_version=dtls_version;
    if(dtls_version==HTLS_DTLS_VERSION_1_3)
    {
        config->tls.min_version=HTLS_VERSION_TLS13;
        config->tls.max_version=HTLS_VERSION_TLS13;
    }
    else
    {
        config->tls.min_version=HTLS_VERSION_TLS12;
        config->tls.max_version=HTLS_VERSION_TLS12;
    }
}

void htls_dtls_config_set_max_datagram_size(htls_dtls_config_t *config,uint16_t max_datagram_size)
{
    if(config==NULL)
    {
        return;
    }
    config->max_datagram_size=max_datagram_size;
}

void htls_dtls_config_set_anti_replay_window(htls_dtls_config_t *config,uint16_t window)
{
    if(config==NULL)
    {
        return;
    }
    config->anti_replay_window=window;
}

void htls_dtls_config_set_retransmit(htls_dtls_config_t *config,uint32_t timeout_ms,uint32_t max_retransmit)
{
    if(config==NULL)
    {
        return;
    }
    config->retransmit_timeout_ms=timeout_ms;
    config->max_retransmit=max_retransmit;
}

void htls_dtls_config_set_cookie_secret(htls_dtls_config_t *config,const uint8_t *secret,size_t length)
{
    if(config==NULL)
    {
        return;
    }
    config->cookie_secret=secret;
    config->cookie_secret_length=length;
}

void htls_dtls_config_set_connection_id(htls_dtls_config_t *config,const uint8_t *connection_id,size_t length)
{
    if(config==NULL)
    {
        return;
    }
    config->connection_id=connection_id;
    config->connection_id_length=length;
}

static bool htls_dtls_srtp_profile_supported(uint16_t profile)
{
    switch(profile)
    {
    case HTLS_SRTP_PROFILE_AES128_CM_HMAC_SHA1_80:
    case HTLS_SRTP_PROFILE_AES128_CM_HMAC_SHA1_32:
    case HTLS_SRTP_PROFILE_AEAD_AES_128_GCM:
    case HTLS_SRTP_PROFILE_AEAD_AES_256_GCM:
        return true;
    default:
        return false;
    }
}

void htls_dtls_config_set_srtp_profiles(htls_dtls_config_t *config,const uint16_t *profiles,size_t count)
{
    if(config==NULL)
    {
        return;
    }
    size_t stored=0;
    if((profiles!=NULL) && (count>0))
    {
        for(size_t i=0; (i<count) && (stored<HTLS_SRTP_MAX_PROFILES); i++)
        {
            uint16_t profile=profiles[i];
            if(!htls_dtls_srtp_profile_supported(profile))
            {
                continue;
            }
            bool duplicate=false;
            for(size_t j=0; j<stored; j++)
            {
                if(config->srtp_profiles[j]==profile)
                {
                    duplicate=true;
                    break;
                }
            }
            if(!duplicate)
            {
                config->srtp_profiles[stored++]=profile;
            }
        }
    }
    config->srtp_profile_count=stored;
    if(stored==0)
    {
        memset(config->srtp_profiles,0,sizeof(config->srtp_profiles));
    }
}

void htls_dtls_config_set_srtp_mki(htls_dtls_config_t *config,const uint8_t *mki,size_t length)
{
    if((config==NULL) || (length>HTLS_SRTP_MAX_MKI_LENGTH) || ((mki==NULL) && (length>0)))
    {
        return;
    }
    memset(config->srtp_mki,0,sizeof(config->srtp_mki));
    if(length>0)
    {
        memcpy(config->srtp_mki,mki,length);
    }
    config->srtp_mki_length=length;
}

void htls_dtls_config_set_srtp_policy(htls_dtls_config_t *config,htls_srtp_policy_t policy)
{
    if(config==NULL)
    {
        return;
    }
    if((policy!=HTLS_SRTP_POLICY_SERVER_PREFERENCE) && (policy!=HTLS_SRTP_POLICY_CLIENT_PREFERENCE))
    {
        return;
    }
    config->srtp_policy=policy;
}

static void htls_dtls_config_set_profile_defaults(htls_dtls_config_t *config,htls_role_t role,htls_dtls_profile_t profile)
{
    if(config==NULL)
    {
        return;
    }
    switch(profile)
    {
    case HTLS_DTLS_PROFILE_MIN:
        htls_tls_config_apply_profile(&config->tls,role,HTLS_TLS_PROFILE_MIN);
        config->dtls_version=HTLS_DTLS_VERSION_1_2;
        config->max_datagram_size=512;
        config->anti_replay_window=32;
        config->retransmit_timeout_ms=1000;
        config->max_retransmit=3;
        config->cookie_secret=NULL;
        config->cookie_secret_length=0;
        config->connection_id=NULL;
        config->connection_id_length=0;
        config->tls.min_version=HTLS_VERSION_TLS12;
        config->tls.max_version=HTLS_VERSION_TLS12;
        config->tls.flags.request_session_ticket=false;
        config->tls.flags.post_handshake_auth=false;
        config->tls.flags.early_data=false;
        break;
    case HTLS_DTLS_PROFILE_FULL:
        htls_tls_config_apply_profile(&config->tls,role,HTLS_TLS_PROFILE_FULL);
        config->dtls_version=HTLS_DTLS_VERSION_1_3;
        config->max_datagram_size=1200;
        config->anti_replay_window=64;
        config->retransmit_timeout_ms=1000;
        config->max_retransmit=6;
        config->tls.min_version=HTLS_VERSION_TLS13;
        config->tls.max_version=HTLS_VERSION_TLS13;
        config->tls.flags.request_session_ticket=true;
        config->tls.flags.post_handshake_auth=true;
        config->tls.flags.early_data=true;
        break;
    case HTLS_DTLS_PROFILE_DEFAULT:
    default:
        htls_tls_config_apply_profile(&config->tls,role,HTLS_TLS_PROFILE_DEFAULT);
        config->dtls_version=HTLS_DTLS_VERSION_1_2;
        config->max_datagram_size=1200;
        config->anti_replay_window=64;
        config->retransmit_timeout_ms=1000;
        config->max_retransmit=6;
        config->tls.min_version=HTLS_VERSION_TLS12;
        config->tls.max_version=HTLS_VERSION_TLS12;
        config->tls.flags.early_data=false;
        break;
    }
}

htls_profile_status_t htls_dtls_config_init_profile(htls_dtls_config_t *config,htls_role_t role,htls_dtls_profile_t profile)
{
    if(config==NULL)
    {
        return HTLS_PROFILE_STATUS_INVALID;
    }
    if((profile!=HTLS_DTLS_PROFILE_DEFAULT) && (profile!=HTLS_DTLS_PROFILE_MIN) && (profile!=HTLS_DTLS_PROFILE_FULL))
    {
        htls_dtls_config_init(config,role,HTLS_TLS_PROFILE_DEFAULT);
        htls_dtls_config_set_profile_defaults(config,role,HTLS_DTLS_PROFILE_DEFAULT);
        return HTLS_PROFILE_STATUS_INVALID;
    }
    htls_dtls_config_init(config,role,HTLS_TLS_PROFILE_DEFAULT);
    htls_dtls_config_set_profile_defaults(config,role,profile);
    return HTLS_PROFILE_STATUS_OK;
}

htls_profile_status_t htls_dtls_config_apply_profile(htls_dtls_config_t *config,htls_dtls_profile_t profile)
{
    if(config==NULL)
    {
        return HTLS_PROFILE_STATUS_INVALID;
    }
    if((profile!=HTLS_DTLS_PROFILE_DEFAULT) && (profile!=HTLS_DTLS_PROFILE_MIN) && (profile!=HTLS_DTLS_PROFILE_FULL))
    {
        htls_dtls_config_set_profile_defaults(config,config->tls.role,HTLS_DTLS_PROFILE_DEFAULT);
        return HTLS_PROFILE_STATUS_INVALID;
    }
    htls_profile_status_t status=HTLS_PROFILE_STATUS_OK;
    if((profile==HTLS_DTLS_PROFILE_FULL) && (config->dtls_version!=HTLS_DTLS_VERSION_1_3))
    {
        status=HTLS_PROFILE_STATUS_FALLBACK;
    }
    if((profile==HTLS_DTLS_PROFILE_MIN) && (config->dtls_version!=HTLS_DTLS_VERSION_1_2))
    {
        status=HTLS_PROFILE_STATUS_FALLBACK;
    }
    htls_dtls_config_set_profile_defaults(config,config->tls.role,profile);
    return status;
}

#if HTLS_ENABLE_OPS_HOOKS
bool htls_dtls_config_set_ops_hooks(htls_dtls_config_t *config,const htls_ops_hooks_t *hooks)
{
    if(config==NULL)
    {
        return false;
    }
    return htls_tls_config_set_ops_hooks(&config->tls,hooks);
}
#endif
