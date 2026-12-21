/***************************************************************
 * Name:      htls_quic_config.c
 * Purpose:   实现htls QUIC配置
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-06
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "htls_quic_config.h"
#include "string.h"

void htls_quic_config_init(htls_quic_config_t *config,htls_role_t role)
{
    if(config==NULL)
    {
        return;
    }
    memset(config,0,sizeof(*config));
    htls_tls_config_init(&config->tls,role,HTLS_TLS_PROFILE_DEFAULT);
    config->tls.min_version=HTLS_VERSION_TLS13;
    config->tls.max_version=HTLS_VERSION_TLS13;
    htls_net_init(&config->net);
    htls_net_set_stream(&config->net,false);
    config->role=role;
    config->idle_timeout_ms=HTLS_QUIC_DEFAULT_IDLE_TIMEOUT_MS;
    config->max_datagram_size=HTLS_QUIC_DEFAULT_MAX_DATAGRAM_SIZE;
    config->initial_max_data=1048576;
    config->initial_max_stream_data=262144;
    config->initial_max_streams_bidi=16;
    config->initial_max_streams_uni=16;
    config->max_stream_table=HTLS_QUIC_MAX_STREAM_TABLE;
    config->max_ack_delay_ms=0;
    config->initial_rtt_ms=333;
    config->version=1;
    config->flags.retry_enabled=false;
}

void htls_quic_config_set_io(htls_quic_config_t *config,htls_net_read_callback_t read_callback,htls_net_write_callback_t write_callback,void *usr)
{
    if(config==NULL)
    {
        return;
    }
    config->net.read_callback=read_callback;
    config->net.write_callback=write_callback;
    config->net.user=usr;
    config->tls.net.read_callback=read_callback;
    config->tls.net.write_callback=write_callback;
    config->tls.net.user=usr;
    htls_net_set_stream(&config->tls.net,false);
}

void htls_quic_config_set_nonblocking(htls_quic_config_t *config,bool nonblocking)
{
    if(config==NULL)
    {
        return;
    }
    config->tls.flags.nonblocking=nonblocking;
}

void htls_quic_config_set_lock(htls_quic_config_t *config,htls_lock_callback_t lock_callback,htls_unlock_callback_t unlock_callback,void *usr)
{
    if(config==NULL)
    {
        return;
    }
    htls_tls_config_set_lock(&config->tls,lock_callback,unlock_callback,usr);
}

void htls_quic_config_set_hsm_binding(htls_quic_config_t *config,const hx509_hsm_key_binding_t *binding,htls_hsm_stateful_algorithm_t stateful_algorithm)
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

void htls_quic_config_set_idle_timeout(htls_quic_config_t *config,uint32_t idle_timeout_ms)
{
    if(config==NULL)
    {
        return;
    }
    config->idle_timeout_ms=idle_timeout_ms;
}

void htls_quic_config_set_ack_delay(htls_quic_config_t *config,uint32_t max_ack_delay_ms)
{
    if(config==NULL)
    {
        return;
    }
    config->max_ack_delay_ms=max_ack_delay_ms;
}

void htls_quic_config_set_initial_rtt(htls_quic_config_t *config,uint32_t initial_rtt_ms)
{
    if(config==NULL)
    {
        return;
    }
    config->initial_rtt_ms=initial_rtt_ms;
}

void htls_quic_config_set_version(htls_quic_config_t *config,uint32_t version)
{
    if(config==NULL)
    {
        return;
    }
    config->version=version;
}

void htls_quic_config_set_retry(htls_quic_config_t *config,bool enabled,const uint8_t *key,size_t key_length)
{
    if(config==NULL)
    {
        return;
    }
    config->flags.retry_enabled=enabled;
    config->retry_key=key;
    config->retry_key_length=key_length;
}

void htls_quic_config_set_preferred_address(htls_quic_config_t *config,const uint8_t ipv4[4],uint16_t port,const uint8_t *cid,size_t cid_length)
{
    if(config==NULL)
    {
        return;
    }
    config->preferred_address_ipv4=ipv4;
    config->preferred_address_port=port;
    config->preferred_address_cid=cid;
    config->preferred_address_cid_length=cid_length;
}

void htls_quic_config_set_max_datagram_size(htls_quic_config_t *config,uint32_t max_datagram_size)
{
    if(config==NULL)
    {
        return;
    }
    config->max_datagram_size=max_datagram_size;
}

void htls_quic_config_set_initial_connection_id(htls_quic_config_t *config,const uint8_t *cid,size_t length,bool destination)
{
    if(config==NULL)
    {
        return;
    }
    if(destination)
    {
        config->initial_destination_connection_id=cid;
        config->initial_destination_connection_id_length=length;
    }
    else
    {
        config->initial_source_connection_id=cid;
        config->initial_source_connection_id_length=length;
    }
}

bool htls_quic_config_check(const htls_quic_config_t *config)
{
    if(config==NULL)
    {
        return false;
    }
    if((config->role!=HTLS_ROLE_CLIENT) && (config->role!=HTLS_ROLE_SERVER))
    {
        return false;
    }
    uint32_t stream_table_cap=(config->max_stream_table==0)?HTLS_QUIC_MAX_STREAM_TABLE:config->max_stream_table;
    if((stream_table_cap==0) || (stream_table_cap>HTLS_QUIC_ABSOLUTE_MAX_STREAM_TABLE)
            || (((uint64_t)config->initial_max_streams_bidi+(uint64_t)config->initial_max_streams_uni)>stream_table_cap))
    {
        return false;
    }
    if((config->max_datagram_size<HTLS_QUIC_MIN_DATAGRAM_SIZE) || (config->max_datagram_size>HTLS_QUIC_MAX_DATAGRAM_SIZE))
    {
        return false;
    }
    if(config->initial_source_connection_id_length>HTLS_QUIC_MAX_CID_LENGTH)
    {
        return false;
    }
    if((config->initial_source_connection_id==NULL) && (config->initial_source_connection_id_length>0))
    {
        return false;
    }
    if(config->initial_destination_connection_id_length>HTLS_QUIC_MAX_CID_LENGTH)
    {
        return false;
    }
    if((config->initial_destination_connection_id==NULL) && (config->initial_destination_connection_id_length>0))
    {
        return false;
    }
    if(config->flags.retry_enabled && ((config->retry_key==NULL) || (config->retry_key_length==0)))
    {
        return false;
    }
    if((config->preferred_address_ipv4==NULL) && (config->preferred_address_cid_length>0))
    {
        return false;
    }
    if((config->preferred_address_cid==NULL) && (config->preferred_address_cid_length>0))
    {
        return false;
    }
    /* preferred_address同时要求地址和CID。 */
    if((config->preferred_address_ipv4!=NULL) && (config->preferred_address_cid_length==0))
    {
        return false;
    }
    if(config->preferred_address_cid_length>HTLS_QUIC_MAX_CID_LENGTH)
    {
        return false;
    }
    if(config->initial_max_stream_data>HTLS_QUIC_STREAM_BUFFER_MAX)
    {
        return false;
    }
    if(htls_net_is_stream(&config->net))
    {
        return false;
    }
    if((config->tls.min_version!=HTLS_VERSION_TLS13) || (config->tls.max_version!=HTLS_VERSION_TLS13))
    {
        return false;
    }
    if((config->tls.cipher_suites!=NULL) && (config->tls.cipher_suite_count>0))
    {
        for(size_t i=0; i<config->tls.cipher_suite_count; i++)
        {
            if(htls_cipher_suite_is_gost_suite(config->tls.cipher_suites[i]))
            {
                /* QUIC不协商GOST套件。 */
                return false;
            }
        }
    }
    if((config->tls.single_cipher_suite!=0)
            && !htls_quic_cipher_suite_allowed(config->tls.single_cipher_suite))
    {
        /* QUIC仅允许AES-GCM与ChaCha20-Poly1305；显式套件列表仍由ClientHello过滤。 */
        return false;
    }
    return true;
}

static void htls_quic_config_set_profile_defaults(htls_quic_config_t *config,htls_role_t role,htls_quic_profile_t profile)
{
    if(config==NULL)
    {
        return;
    }
    switch(profile)
    {
    case HTLS_QUIC_PROFILE_MIN:
        htls_tls_config_apply_profile(&config->tls,role,HTLS_TLS_PROFILE_MIN);
        config->tls.min_version=HTLS_VERSION_TLS13;
        config->tls.max_version=HTLS_VERSION_TLS13;
        config->tls.flags.request_session_ticket=false;
        config->tls.flags.post_handshake_auth=false;
        config->tls.flags.early_data=false;
        config->idle_timeout_ms=10000;
        config->max_datagram_size=HTLS_QUIC_DEFAULT_MAX_DATAGRAM_SIZE;
        config->initial_max_data=65536;
        config->initial_max_stream_data=16384;
        config->initial_max_streams_bidi=4;
        config->initial_max_streams_uni=4;
        config->max_stream_table=HTLS_QUIC_MAX_STREAM_TABLE;
        config->max_ack_delay_ms=0;
        config->initial_rtt_ms=333;
        config->flags.retry_enabled=false;
        config->flags.disable_migration=true;
        config->flags.disable_connection_id=true;
        config->preferred_address_ipv4=NULL;
        config->preferred_address_port=0;
        config->preferred_address_cid=NULL;
        config->preferred_address_cid_length=0;
        break;
    case HTLS_QUIC_PROFILE_FULL:
        htls_tls_config_apply_profile(&config->tls,role,HTLS_TLS_PROFILE_FULL);
        config->tls.min_version=HTLS_VERSION_TLS13;
        config->tls.max_version=HTLS_VERSION_TLS13;
        config->tls.flags.request_session_ticket=true;
        config->tls.flags.post_handshake_auth=false;
        config->tls.flags.early_data=true;
        config->idle_timeout_ms=60000;
        config->max_datagram_size=HTLS_QUIC_DEFAULT_MAX_DATAGRAM_SIZE;
        config->initial_max_data=4194304;
        config->initial_max_stream_data=1048576;
        config->initial_max_streams_bidi=64;
        config->initial_max_streams_uni=64;
        config->max_stream_table=128;
        config->max_ack_delay_ms=25;
        config->initial_rtt_ms=333;
        config->flags.retry_enabled=false;
        config->flags.disable_migration=false;
        config->flags.disable_connection_id=false;
        break;
    case HTLS_QUIC_PROFILE_DEFAULT:
    default:
        htls_tls_config_apply_profile(&config->tls,role,HTLS_TLS_PROFILE_DEFAULT);
        config->tls.min_version=HTLS_VERSION_TLS13;
        config->tls.max_version=HTLS_VERSION_TLS13;
        config->tls.flags.request_session_ticket=false;
        config->tls.flags.post_handshake_auth=false;
        config->tls.flags.early_data=false;
        config->idle_timeout_ms=HTLS_QUIC_DEFAULT_IDLE_TIMEOUT_MS;
        config->max_datagram_size=HTLS_QUIC_DEFAULT_MAX_DATAGRAM_SIZE;
        config->initial_max_data=1048576;
        config->initial_max_stream_data=262144;
        config->initial_max_streams_bidi=16;
        config->initial_max_streams_uni=16;
        config->max_stream_table=HTLS_QUIC_MAX_STREAM_TABLE;
        config->max_ack_delay_ms=0;
        config->initial_rtt_ms=333;
        config->flags.retry_enabled=false;
        config->flags.disable_migration=false;
        config->flags.disable_connection_id=false;
        break;
    }
}

htls_profile_status_t htls_quic_config_init_profile(htls_quic_config_t *config,htls_role_t role,htls_quic_profile_t profile)
{
    if(config==NULL)
    {
        return HTLS_PROFILE_STATUS_INVALID;
    }
    if((profile!=HTLS_QUIC_PROFILE_DEFAULT) && (profile!=HTLS_QUIC_PROFILE_MIN) && (profile!=HTLS_QUIC_PROFILE_FULL))
    {
        htls_quic_config_init(config,role);
        htls_quic_config_set_profile_defaults(config,role,HTLS_QUIC_PROFILE_DEFAULT);
        return HTLS_PROFILE_STATUS_INVALID;
    }
    htls_quic_config_init(config,role);
    htls_quic_config_set_profile_defaults(config,role,profile);
    return HTLS_PROFILE_STATUS_OK;
}

htls_profile_status_t htls_quic_config_apply_profile(htls_quic_config_t *config,htls_quic_profile_t profile)
{
    if(config==NULL)
    {
        return HTLS_PROFILE_STATUS_INVALID;
    }
    if((profile!=HTLS_QUIC_PROFILE_DEFAULT) && (profile!=HTLS_QUIC_PROFILE_MIN) && (profile!=HTLS_QUIC_PROFILE_FULL))
    {
        htls_quic_config_set_profile_defaults(config,config->role,HTLS_QUIC_PROFILE_DEFAULT);
        return HTLS_PROFILE_STATUS_INVALID;
    }
    htls_profile_status_t status=HTLS_PROFILE_STATUS_OK;
    if(config->tls.min_version>HTLS_VERSION_TLS13)
    {
        return HTLS_PROFILE_STATUS_INVALID;
    }
    if(config->tls.max_version<HTLS_VERSION_TLS13)
    {
        status=HTLS_PROFILE_STATUS_FALLBACK;
    }
    if((profile==HTLS_QUIC_PROFILE_MIN)
            && (config->tls.flags.early_data || config->tls.flags.request_session_ticket))
    {
        status=HTLS_PROFILE_STATUS_FALLBACK;
    }
    htls_quic_config_set_profile_defaults(config,config->role,profile);
    return status;
}

#if HTLS_ENABLE_OPS_HOOKS
bool htls_quic_config_set_ops_hooks(htls_quic_config_t *config,const htls_ops_hooks_t *hooks)
{
    if(config==NULL)
    {
        return false;
    }
    return htls_tls_config_set_ops_hooks(&config->tls,hooks);
}
#endif
