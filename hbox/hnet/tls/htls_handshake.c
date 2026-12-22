/***************************************************************
 * Name:      htls_handshake.c
 * Purpose:   实现htls握手
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-04
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
/* 本文件由htls.c包含,不单独编译。 */
#include "htls_internal.h"

#if HTLS_ENABLE_INTERNAL_TEST_API
#define HTLS_TLS13_CERT_COMPRESSION_DISABLED(context) ((context)->certificate_compression_disabled)
#else
#define HTLS_TLS13_CERT_COMPRESSION_DISABLED(context) false
#endif
#include "../../h3rdparty/port/zlib/hzlib.h"

#define HTLS_SIGNATURE_BUFFER_NON_RSA_MAX 256
#define HTLS_ECH_HPKE_TAG_LENGTH 16

#if HTLS_ENABLE_INTERNAL_TEST_API
static void (*htls_tls13_test_cv_capture_hook)(void *usr,const uint8_t *content,size_t content_length,const uint8_t *signature,size_t signature_length)=NULL;
static void *htls_tls13_test_cv_capture_usr=NULL;
#endif

static bool htls_signature_buffer_capacity(const htls_context_t *context,uint8_t key_type,size_t *capacity)
{
    if(capacity==NULL)
    {
        return false;
    }
    *capacity=0;
    if((key_type==HTLS_CERTIFICATE_KEY_RSA) || (key_type==HTLS_CERTIFICATE_KEY_RSA_PSS))
    {
        if(context==NULL)
        {
            return false;
        }
        if((context->htls_tls_config.rsa_n==NULL) && (context->htls_tls_config.hsm_key!=NULL))
        {
            *capacity=HTLS_HSM_SIGNATURE_MAX;
            return true;
        }
        if(context->htls_tls_config.rsa_n==NULL)
        {
            return false;
        }
        size_t key_bytes=0;
        if(!htls_rsa_key_size(context->htls_tls_config.rsa_n,context->htls_tls_config.rsa_n_length,&key_bytes)
                || (key_bytes==0))
        {
            return false;
        }
        *capacity=key_bytes;
        return true;
    }
    if(key_type==HTLS_CERTIFICATE_KEY_PQ)
    {
        if((context==NULL) || !htls_pq_signature_size(context->certificate_pq_algorithm,capacity))
        {
            return false;
        }
        return true;
    }
    if(key_type==HTLS_CERTIFICATE_KEY_STATEFUL)
    {
        if((context==NULL) || (context->htls_tls_config.hsm_key==NULL))
        {
            return false;
        }
        *capacity=HTLS_HSM_SIGNATURE_MAX;
        return true;
    }
    *capacity=HTLS_SIGNATURE_BUFFER_NON_RSA_MAX;
    return true;
}

static bool htls_signature_buffer_alloc(const htls_context_t *context,uint8_t key_type,uint8_t **buffer,size_t *capacity)
{
    if((buffer==NULL) || (capacity==NULL))
    {
        return false;
    }
    *buffer=NULL;
    *capacity=0;
    size_t required=0;
    if(!htls_signature_buffer_capacity(context,key_type,&required) || (required==0))
    {
        return false;
    }
    uint8_t *storage=(uint8_t *)hmalloc(required);
    if(storage==NULL)
    {
        return false;
    }
    memset(storage,0,required);
    *buffer=storage;
    *capacity=required;
    return true;
}

static void htls_signature_buffer_free(uint8_t *buffer,size_t capacity)
{
    if(buffer!=NULL)
    {
        htls_secure_zero(buffer,capacity);
        hfree(buffer);
    }
}

static bool htls_tls13_parse_encrypted_extensions(htls_context_t *context,const uint8_t *body,size_t body_length);
static bool htls_tls13_parse_certificate_request(htls_context_t *context,const uint8_t *body,size_t body_length);
static bool htls_tls13_parse_client_certificate_verify(htls_context_t *context,const uint8_t *body,size_t body_length);
static bool htls_tls13_parse_certificate_verify(htls_context_t *context,const uint8_t *body,size_t body_length);
static bool htls_parse_certificate_status(htls_context_t *context,const uint8_t *body,size_t body_length);

static bool htls_extensions_finish(htls_context_t *context,const htls_reader_t *extensions,const htls_reader_t *message)
{
    if(!extensions->flags.ok || (extensions->htls_tls_offset!=extensions->htls_tls_length)
            || ((message!=NULL) && (!message->flags.ok || (message->htls_tls_offset!=message->htls_tls_length))))
    {
        htls_set_error(context,HTLS_ERROR_DECODE);
        return false;
    }
    return true;
}

static bool htls_extension_vector_valid(uint16_t declared_length,size_t extension_length,size_t prefix_length,size_t element_size)
{
    if(extension_length<prefix_length)
    {
        return false;
    }
    size_t body_length=extension_length-prefix_length;
    return (declared_length==body_length) && ((element_size==0) || ((body_length%element_size)==0));
}

static bool htls_extension_is_known(uint16_t type)
{
    switch(type)
    {
    case 0:  /* server_name */
    case 1:  /* max_fragment_length */
    case 5:  /* status_request */
    case 10: /* supported_groups */
    case 11: /* ec_point_formats */
    case 12: /* srp */
    case 13: /* signature_algorithms */
    case 14: /* use_srtp */
    case 16: /* application_layer_protocol_negotiation */
    case 18: /* signed_certificate_timestamp */
    case 19: /* client_certificate_type */
    case 20: /* server_certificate_type */
    case 21: /* padding */
    case 22: /* encrypt_then_mac */
    case 23: /* extended_master_secret */
    case 27: /* compress_certificate */
    case 28: /* record_size_limit */
    case 35: /* session_ticket */
    case 41: /* pre_shared_key */
    case 42: /* early_data */
    case 43: /* supported_versions */
    case 44: /* cookie */
    case 45: /* psk_key_exchange_modes */
    case 47: /* certificate_authorities */
    case 49: /* post_handshake_auth */
    case 50: /* signature_algorithms_cert */
    case 51: /* key_share */
    case 54: /* connection_id */
    case 57: /* quic_transport_parameters */
    case 0xFE0D: /* encrypted_client_hello */
        return true;
    default:
        return false;
    }
}

static bool htls_extension_mark_known(uint64_t *seen,uint16_t type)
{
    if(!htls_extension_is_known(type))
    {
        return true;
    }
    uint64_t bit=0;
    if(type<64)
    {
        bit=((uint64_t)1)<<type;
    }
    else if(type==HTLS_EXTENSION_ENCRYPTED_CLIENT_HELLO)
    {
        /* 高位扩展类型占用保留位，避免移位未定义。 */
        bit=((uint64_t)1)<<63;
    }
    else
    {
        return true;
    }
    if((*seen&bit)!=0)
    {
        return false;
    }
    *seen|=bit;
    return true;
}

/* 在已解析的扩展块前缀中检查同类型扩展，覆盖已知与未知扩展。 */
static bool htls_extension_duplicate_before(const uint8_t *extensions,size_t current_offset,uint16_t type)
{
    if(extensions==NULL)
    {
        return false;
    }
    size_t offset=0;
    while((offset+4)<=current_offset)
    {
        uint16_t prior_type=(uint16_t)(((uint16_t)extensions[offset]<<8)|extensions[offset+1]);
        uint16_t prior_length=(uint16_t)(((uint16_t)extensions[offset+2]<<8)|extensions[offset+3]);
        if(prior_type==type)
        {
            return true;
        }
        if(((size_t)prior_length>(current_offset-offset-4)))
        {
            break;
        }
        offset+=4+(size_t)prior_length;
    }
    return false;
}

static bool htls_offered_extension_add(htls_context_t *context,uint16_t type)
{
    if(context==NULL)
    {
        return false;
    }
    for(size_t i=0; i<context->offered_extension_count; i++)
    {
        if(context->offered_extensions[i]==type)
        {
            return true;
        }
    }
    if(context->offered_extension_count>=HTLS_MAX_OFFERED_EXTENSIONS)
    {
        return false;
    }
    context->offered_extensions[context->offered_extension_count++]=type;
    return true;
}

typedef enum
{
    HTLS_EXTENSION_MESSAGE_TLS12_SERVER_HELLO,
    HTLS_EXTENSION_MESSAGE_TLS13_SERVER_HELLO,
    HTLS_EXTENSION_MESSAGE_TLS13_HELLO_RETRY_REQUEST,
    HTLS_EXTENSION_MESSAGE_TLS13_ENCRYPTED_EXTENSIONS
}   htls_extension_message_t;

static bool htls_extension_offered(const htls_context_t *context,uint16_t type)
{
    if(context==NULL)
    {
        return false;
    }
    for(size_t i=0; i<context->offered_extension_count; i++)
    {
        if(context->offered_extensions[i]==type)
        {
            return true;
        }
    }
    return false;
}

static bool htls_known_extension_allowed(uint16_t type,htls_extension_message_t message)
{
    switch(message)
    {
    case HTLS_EXTENSION_MESSAGE_TLS12_SERVER_HELLO:
        switch(type)
        {
        case 0:  /* server_name */
        case 1:  /* max_fragment_length */
        case 5:  /* status_request */
        case 11: /* ec_point_formats */
        case 14: /* use_srtp */
        case 16: /* application_layer_protocol_negotiation */
        case 19: /* client_certificate_type */
        case 20: /* server_certificate_type */
        case 22: /* encrypt_then_mac */
        case 23: /* extended_master_secret */
        case 28: /* record_size_limit */
        case 35: /* session_ticket */
        case 0xFF01: /* renegotiation_info */
            return true;
        default:
            return false;
        }
    case HTLS_EXTENSION_MESSAGE_TLS13_SERVER_HELLO:
        switch(type)
        {
        case 43: /* supported_versions */
        case 51: /* key_share */
        case 41: /* pre_shared_key */
            return true;
        default:
            return false;
        }
    case HTLS_EXTENSION_MESSAGE_TLS13_HELLO_RETRY_REQUEST:
        switch(type)
        {
        case 43: /* supported_versions */
        case 51: /* key_share */
        case 44: /* cookie */
        case 0xFE0D: /* encrypted_client_hello */
            return true;
        default:
            return false;
        }
    case HTLS_EXTENSION_MESSAGE_TLS13_ENCRYPTED_EXTENSIONS:
        switch(type)
        {
        case 0:  /* server_name */
        case 1:  /* max_fragment_length */
        case 10: /* supported_groups */
        case 14: /* use_srtp */
        case 16: /* application_layer_protocol_negotiation */
        case 19: /* client_certificate_type */
        case 20: /* server_certificate_type */
        case 28: /* record_size_limit */
        case 42: /* early_data */
        case 54: /* connection_id */
        case 57: /* quic_transport_parameters */
        case 0xFE0D: /* encrypted_client_hello */
            return true;
        default:
            return false;
        }
    }
    return false;
}

static bool htls_server_extension_check(htls_context_t *context,uint16_t type,htls_extension_message_t message)
{
    if(!htls_extension_is_known(type))
    {
        return true;
    }
    if(!htls_known_extension_allowed(type,message))
    {
        htls_set_error(context,HTLS_ERROR_ILLEGAL_PARAMETER);
        return false;
    }
    if(!htls_extension_offered(context,type))
    {
        htls_set_error(context,HTLS_ERROR_UNSUPPORTED_EXTENSION);
        return false;
    }
    return true;
}

static const uint8_t htls_certificate_type_x509_only[1]={HTLS_CERTIFICATE_TYPE_X509};

static void htls_reset_certificate_type_negotiation(htls_context_t *context)
{
    context->server_certificate_type=HTLS_CERTIFICATE_TYPE_X509;
    context->client_certificate_type=HTLS_CERTIFICATE_TYPE_X509;
    context->flags.server_certificate_type_mismatch=false;
    context->flags.client_certificate_type_mismatch=false;
    context->flags.tls13_raw_public_key=false;
    context->flags.tls13_client_cert_raw_public_key=false;
}

static bool htls_certificate_type_extension_parse_list(const uint8_t *ext_data,size_t ext_length,
        const uint8_t **types,size_t *type_count)
{
    if((ext_data==NULL) || (ext_length<2) || (types==NULL) || (type_count==NULL))
    {
        return false;
    }
    uint8_t list_length=ext_data[0];
    if((list_length==0) || ((size_t)list_length!=(ext_length-1)))
    {
        return false;
    }
    *types=ext_data+1;
    *type_count=list_length;
    return true;
}

static bool htls_certificate_type_reconcile(const uint8_t *preferred,size_t preferred_count,
        const uint8_t *other,size_t other_count,uint8_t *selected)
{
    for(size_t i=0; (preferred!=NULL) && (i<preferred_count); i++)
    {
        if(htls_certificate_type_valid(preferred[i])
                && htls_certificate_type_list_contains(other,other_count,preferred[i]))
        {
            *selected=preferred[i];
            return true;
        }
    }
    return false;
}

/* 服务端根据ClientHello中的RFC7250列表与本地列表计算双向选择结果。 */
static void htls_server_reconcile_certificate_types(htls_context_t *context,
        bool has_server_type_extension,const uint8_t *server_types,size_t server_type_count,
        bool has_client_type_extension,const uint8_t *client_types,size_t client_type_count)
{
    const uint8_t *our_types=NULL;
    size_t our_type_count=0;
    const uint8_t *peer_types=NULL;
    size_t peer_type_count=0;
    uint8_t selected=HTLS_CERTIFICATE_TYPE_X509;
    htls_tls_config_effective_certificate_types(&context->htls_tls_config,true,&our_types,&our_type_count);
    if(has_server_type_extension)
    {
        peer_types=server_types;
        peer_type_count=server_type_count;
    }
    else
    {
        peer_types=htls_certificate_type_x509_only;
        peer_type_count=1;
    }
    /* 服务器证书类型：服务端偏好优先。 */
    if(htls_certificate_type_reconcile(our_types,our_type_count,peer_types,peer_type_count,&selected))
    {
        context->server_certificate_type=selected;
        context->flags.server_certificate_type_mismatch=false;
    }
    else
    {
        context->server_certificate_type=HTLS_CERTIFICATE_TYPE_X509;
        context->flags.server_certificate_type_mismatch=true;
    }
    context->flags.tls13_raw_public_key=(context->server_certificate_type==HTLS_CERTIFICATE_TYPE_RAW_PUBLIC_KEY);
    htls_tls_config_effective_certificate_types(&context->htls_tls_config,false,&our_types,&our_type_count);
    if(has_client_type_extension)
    {
        peer_types=client_types;
        peer_type_count=client_type_count;
    }
    else
    {
        peer_types=htls_certificate_type_x509_only;
        peer_type_count=1;
    }
    /* 客户端证书类型：客户端偏好优先。 */
    if(htls_certificate_type_reconcile(peer_types,peer_type_count,our_types,our_type_count,&selected))
    {
        context->client_certificate_type=selected;
        context->flags.client_certificate_type_mismatch=false;
    }
    else
    {
        context->client_certificate_type=HTLS_CERTIFICATE_TYPE_X509;
        context->flags.client_certificate_type_mismatch=true;
    }
    context->flags.tls13_client_cert_raw_public_key=(context->client_certificate_type==HTLS_CERTIFICATE_TYPE_RAW_PUBLIC_KEY);
}

/* 客户端解析服务端在ServerHello/EncryptedExtensions中选择的证书类型。 */
static bool htls_client_parse_certificate_type_extension(htls_context_t *context,uint16_t ext_type,
        const uint8_t *ext_data,size_t ext_length)
{
    if((ext_data==NULL) || (ext_length!=1))
    {
        htls_set_error(context,HTLS_ERROR_DECODE);
        return false;
    }
    bool for_server_certificate=(ext_type==HTLS_EXTENSION_SERVER_CERTIFICATE_TYPE);
    const uint8_t *our_types=NULL;
    size_t our_type_count=0;
    htls_tls_config_effective_certificate_types(&context->htls_tls_config,for_server_certificate,&our_types,&our_type_count);
    uint8_t selected=ext_data[0];
    if(!htls_certificate_type_valid(selected)
            || !htls_certificate_type_list_contains(our_types,our_type_count,selected))
    {
        htls_set_error(context,HTLS_ERROR_DECODE);
        return false;
    }
    if(for_server_certificate)
    {
        context->server_certificate_type=selected;
        context->flags.server_certificate_type_mismatch=false;
        context->flags.tls13_raw_public_key=(selected==HTLS_CERTIFICATE_TYPE_RAW_PUBLIC_KEY);
    }
    else
    {
        context->client_certificate_type=selected;
        context->flags.client_certificate_type_mismatch=false;
        context->flags.tls13_client_cert_raw_public_key=(selected==HTLS_CERTIFICATE_TYPE_RAW_PUBLIC_KEY);
    }
    return true;
}

/* 服务端未发送证书类型扩展时，X.509为隐式选择；本地列表不含X.509记为不匹配。 */
static void htls_client_finalize_certificate_types(htls_context_t *context,
        bool has_server_type_extension,bool has_client_type_extension)
{
    const uint8_t *our_types=NULL;
    size_t our_type_count=0;
    if(!has_server_type_extension)
    {
        context->server_certificate_type=HTLS_CERTIFICATE_TYPE_X509;
        htls_tls_config_effective_certificate_types(&context->htls_tls_config,true,&our_types,&our_type_count);
        context->flags.server_certificate_type_mismatch=!htls_certificate_type_list_contains(our_types,our_type_count,
                HTLS_CERTIFICATE_TYPE_X509);
        context->flags.tls13_raw_public_key=false;
    }
    if(!has_client_type_extension)
    {
        context->client_certificate_type=HTLS_CERTIFICATE_TYPE_X509;
        htls_tls_config_effective_certificate_types(&context->htls_tls_config,false,&our_types,&our_type_count);
        context->flags.client_certificate_type_mismatch=!htls_certificate_type_list_contains(our_types,our_type_count,
                HTLS_CERTIFICATE_TYPE_X509);
        context->flags.tls13_client_cert_raw_public_key=false;
    }
}

static bool htls_tls12_suite_sends_server_certificate(const htls_context_t *context)
{
    if((context==NULL) || context->flags.resuming || (context->suite_info==NULL))
    {
        return false;
    }
    uint8_t key_exchange=context->suite_info->key_exchange;
    if((key_exchange==HTLS_KEY_EXCHANGE_PSK)
            || (key_exchange==HTLS_KEY_EXCHANGE_ECDHE_PSK)
            || (key_exchange==HTLS_KEY_EXCHANGE_DHE_PSK)
            || (key_exchange==HTLS_KEY_EXCHANGE_SRP)
            || htls_key_exchange_is_anonymous(key_exchange))
    {
        return false;
    }
    return true;
}

static bool htls_tls12_suite_allows_client_certificate(const htls_context_t *context)
{
    if((context==NULL) || (context->suite_info==NULL))
    {
        return false;
    }
    uint8_t key_exchange=context->suite_info->key_exchange;
    if((key_exchange==HTLS_KEY_EXCHANGE_PSK)
            || (key_exchange==HTLS_KEY_EXCHANGE_ECDHE_PSK)
            || (key_exchange==HTLS_KEY_EXCHANGE_DHE_PSK)
            || (key_exchange==HTLS_KEY_EXCHANGE_RSA_PSK)
            || htls_key_exchange_is_srp(key_exchange)
            || htls_key_exchange_is_anonymous(key_exchange))
    {
        return false;
    }
    return true;
}

static bool htls_tls12_server_requests_client_certificate(const htls_context_t *context)
{
    if((context==NULL)
            || !(context->htls_tls_config.flags.request_client_certificate || context->htls_tls_config.flags.require_client_certificate)
            || context->flags.resuming
            || context->flags.client_certificate_type_mismatch
            || !htls_tls12_suite_allows_client_certificate(context))
    {
        return false;
    }
    return true;
}

static bool htls_tls13_server_sends_server_certificate(const htls_context_t *context)
{
    return (context!=NULL) && !context->flags.tls13_psk_selected;
}

static bool htls_tls13_server_requests_client_certificate(const htls_context_t *context)
{
    if((context==NULL)
            || !(context->htls_tls_config.flags.request_client_certificate || context->htls_tls_config.flags.require_client_certificate)
            || context->flags.tls13_psk_selected
            || context->flags.client_certificate_type_mismatch)
    {
        return false;
    }
    return true;
}

static bool htls_server_client_auth_configured(const htls_context_t *context,bool tls13)
{
    if((context==NULL)
            || !(context->htls_tls_config.flags.request_client_certificate || context->htls_tls_config.flags.require_client_certificate))
    {
        return false;
    }
    if(!tls13 && !htls_tls12_suite_allows_client_certificate(context))
    {
        return false;
    }
    return true;
}

/* 在构造ServerHello(TLS1.2)/EncryptedExtensions(TLS1.3)前检查并准备证书类型扩展。 */
static bool htls_server_prepare_certificate_type_extensions(htls_context_t *context,bool tls13,
        bool *send_server_type,bool *send_client_type)
{
    if(send_server_type!=NULL) *send_server_type=false;
    if(send_client_type!=NULL) *send_client_type=false;
    bool sends_server_certificate=tls13?htls_tls13_server_sends_server_certificate(context)
                                      :htls_tls12_suite_sends_server_certificate(context);
    if(context->flags.server_certificate_type_mismatch)
    {
        if(sends_server_certificate)
        {
            htls_set_error(context,HTLS_ERROR_UNSUPPORTED_CERTIFICATE);
            return false;
        }
        /* 不交换服务器证书的握手忽略不匹配。 */
        context->server_certificate_type=HTLS_CERTIFICATE_TYPE_X509;
        context->flags.tls13_raw_public_key=false;
        context->flags.server_certificate_type_mismatch=false;
    }
    if(context->server_certificate_type==HTLS_CERTIFICATE_TYPE_RAW_PUBLIC_KEY)
    {
        if(send_server_type!=NULL) *send_server_type=true;
    }
    else if(context->server_certificate_type!=HTLS_CERTIFICATE_TYPE_X509)
    {
        htls_set_error(context,HTLS_ERROR_UNSUPPORTED_CERTIFICATE);
        return false;
    }
    bool configured=htls_server_client_auth_configured(context,tls13);
    if(context->flags.client_certificate_type_mismatch)
    {
        bool required_full_handshake=configured
                && context->htls_tls_config.flags.require_client_certificate
                && (tls13 ? !context->flags.tls13_psk_selected
                          : (!context->flags.resuming && htls_tls12_suite_allows_client_certificate(context)));
        if(required_full_handshake)
        {
            htls_set_error(context,HTLS_ERROR_UNSUPPORTED_CERTIFICATE);
            return false;
        }
        /* 可选客户端认证跳过CertificateRequest；保留mismatch标记供PHA拒绝。 */
        context->client_certificate_type=HTLS_CERTIFICATE_TYPE_X509;
        context->flags.tls13_client_cert_raw_public_key=false;
    }
    else if(context->client_certificate_type==HTLS_CERTIFICATE_TYPE_RAW_PUBLIC_KEY)
    {
        bool send=configured || (tls13 && context->flags.tls13_pha_offered);
        if(send)
        {
            if(send_client_type!=NULL) *send_client_type=true;
        }
        else
        {
            /* 未请求客户端证书时协商结果回退为隐式X.509。 */
            context->client_certificate_type=HTLS_CERTIFICATE_TYPE_X509;
            context->flags.tls13_client_cert_raw_public_key=false;
        }
    }
    else if(context->client_certificate_type!=HTLS_CERTIFICATE_TYPE_X509)
    {
        htls_set_error(context,HTLS_ERROR_UNSUPPORTED_CERTIFICATE);
        return false;
    }
    return true;
}

static void htls_server_write_certificate_type_extension(htls_writer_t *writer,uint16_t type,uint8_t selected)
{
    htls_writer_u16(writer,type);
    htls_writer_u16(writer,1);
    htls_writer_u8(writer,selected);
}

#define HTLS_SRTP_MAX_PEER_PROFILES 32

static bool htls_srtp_profile_valid(uint16_t profile)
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

static size_t htls_srtp_profile_key_material_length(uint16_t profile)
{
    switch(profile)
    {
    case HTLS_SRTP_PROFILE_AES128_CM_HMAC_SHA1_80:
    case HTLS_SRTP_PROFILE_AES128_CM_HMAC_SHA1_32:
        return 2*(16+14);
    case HTLS_SRTP_PROFILE_AEAD_AES_128_GCM:
        return 2*(16+12);
    case HTLS_SRTP_PROFILE_AEAD_AES_256_GCM:
        return 2*(32+12);
    default:
        return 0;
    }
}

static bool htls_srtp_build_offer(const htls_context_t *context,uint8_t *output,size_t capacity,size_t *length)
{
    if((context==NULL) || (output==NULL) || (length==NULL) || (context->srtp_profile_count==0)
            || (context->srtp_profile_count>HTLS_SRTP_MAX_PROFILES)
            || (context->srtp_mki_length>HTLS_SRTP_MAX_MKI_LENGTH))
    {
        return false;
    }
    size_t total=2+2*context->srtp_profile_count+1+context->srtp_mki_length;
    if(capacity<total)
    {
        return false;
    }
    htls_writer_t writer;
    htls_writer_init(&writer,output,capacity);
    htls_writer_u16(&writer,(uint16_t)(2*context->srtp_profile_count));
    for(size_t i=0; i<context->srtp_profile_count; i++)
    {
        htls_writer_u16(&writer,context->srtp_profiles[i]);
    }
    htls_writer_u8(&writer,(uint8_t)context->srtp_mki_length);
    if(context->srtp_mki_length>0)
    {
        htls_writer_bytes(&writer,context->srtp_mki,context->srtp_mki_length);
    }
    if(!writer.flags.ok)
    {
        return false;
    }
    *length=writer.htls_tls_length;
    return true;
}

static bool htls_srtp_build_response(const htls_context_t *context,uint8_t *output,size_t capacity,size_t *length)
{
    if((context==NULL) || (output==NULL) || (length==NULL) || !context->flags.srtp_negotiated
            || !htls_srtp_profile_valid(context->srtp_selected_profile)
            || (context->srtp_negotiated_mki_length>HTLS_SRTP_MAX_MKI_LENGTH))
    {
        return false;
    }
    size_t total=2+2+1+context->srtp_negotiated_mki_length;
    if(capacity<total)
    {
        return false;
    }
    htls_writer_t writer;
    htls_writer_init(&writer,output,capacity);
    htls_writer_u16(&writer,2);
    htls_writer_u16(&writer,context->srtp_selected_profile);
    htls_writer_u8(&writer,(uint8_t)context->srtp_negotiated_mki_length);
    if(context->srtp_negotiated_mki_length>0)
    {
        htls_writer_bytes(&writer,context->srtp_negotiated_mki,context->srtp_negotiated_mki_length);
    }
    if(!writer.flags.ok)
    {
        return false;
    }
    *length=writer.htls_tls_length;
    return true;
}

static bool htls_srtp_write_extension(htls_writer_t *writer,bool server,const htls_context_t *context)
{
    uint8_t data[2+2*HTLS_SRTP_MAX_PROFILES+1+HTLS_SRTP_MAX_MKI_LENGTH];
    size_t data_length=0;
    bool ok=server?(htls_srtp_build_response(context,data,sizeof(data),&data_length))
                  :(htls_srtp_build_offer(context,data,sizeof(data),&data_length));
    if(!ok)
    {
        return false;
    }
    htls_writer_u16(writer,HTLS_EXTENSION_USE_SRTP);
    htls_writer_u16(writer,(uint16_t)data_length);
    htls_writer_bytes(writer,data,data_length);
    return writer->flags.ok;
}

static bool htls_srtp_parse_offer(htls_context_t *context,const uint8_t *data,size_t length)
{
    if((context==NULL) || (data==NULL) || (length==0))
    {
        htls_set_error(context,HTLS_ERROR_DECODE);
        return false;
    }
    htls_reader_t reader;
    htls_reader_init(&reader,data,length);
    uint16_t profile_list_length=htls_reader_u16(&reader);
    if(!reader.flags.ok || (profile_list_length==0) || ((profile_list_length%2)!=0))
    {
        htls_set_error(context,HTLS_ERROR_DECODE);
        return false;
    }
    const uint8_t *profile_list=htls_reader_bytes(&reader,profile_list_length);
    if(!reader.flags.ok || (profile_list==NULL))
    {
        htls_set_error(context,HTLS_ERROR_DECODE);
        return false;
    }
    size_t profile_count=profile_list_length/2;
    if(profile_count>HTLS_SRTP_MAX_PEER_PROFILES)
    {
        htls_set_error(context,HTLS_ERROR_ILLEGAL_PARAMETER);
        return false;
    }
    uint16_t peer_profiles[HTLS_SRTP_MAX_PEER_PROFILES];
    for(size_t i=0; i<profile_count; i++)
    {
        uint16_t profile=(uint16_t)(((uint16_t)profile_list[2*i]<<8)|profile_list[2*i+1]);
        if(!htls_srtp_profile_valid(profile))
        {
            htls_set_error(context,HTLS_ERROR_ILLEGAL_PARAMETER);
            return false;
        }
        for(size_t j=0; j<i; j++)
        {
            if(peer_profiles[j]==profile)
            {
                htls_set_error(context,HTLS_ERROR_ILLEGAL_PARAMETER);
                return false;
            }
        }
        peer_profiles[i]=profile;
    }
    uint8_t mki_length=htls_reader_u8(&reader);
    const uint8_t *mki=htls_reader_bytes(&reader,mki_length);
    if(!reader.flags.ok || ((mki==NULL) && (mki_length>0))
            || (reader.htls_tls_offset!=reader.htls_tls_length))
    {
        htls_set_error(context,HTLS_ERROR_DECODE);
        return false;
    }
    uint16_t selected=0;
    if(context->srtp_policy==HTLS_SRTP_POLICY_CLIENT_PREFERENCE)
    {
        for(size_t i=0; (i<profile_count) && (selected==0); i++)
        {
            for(size_t j=0; j<context->srtp_profile_count; j++)
            {
                if(context->srtp_profiles[j]==peer_profiles[i])
                {
                    selected=peer_profiles[i];
                    break;
                }
            }
        }
    }
    else
    {
        for(size_t i=0; (i<context->srtp_profile_count) && (selected==0); i++)
        {
            for(size_t j=0; j<profile_count; j++)
            {
                if(context->srtp_profiles[i]==peer_profiles[j])
                {
                    selected=context->srtp_profiles[i];
                    break;
                }
            }
        }
    }
    if(selected==0)
    {
        htls_set_error(context,HTLS_ERROR_INSUFFICIENT_SECURITY);
        return false;
    }
    size_t negotiated_mki_length=0;
    if(mki_length>0)
    {
        if((context->srtp_mki_length==0)
                || ((context->srtp_mki_length==mki_length)
                    && (memcmp(context->srtp_mki,mki,mki_length)==0)))
        {
            memcpy(context->srtp_negotiated_mki,mki,mki_length);
            negotiated_mki_length=mki_length;
        }
    }
    context->srtp_selected_profile=selected;
    context->srtp_negotiated_mki_length=negotiated_mki_length;
    context->flags.srtp_negotiated=true;
    return true;
}

static bool htls_srtp_parse_response(htls_context_t *context,const uint8_t *data,size_t length)
{
    if((context==NULL) || (data==NULL) || (length==0))
    {
        htls_set_error(context,HTLS_ERROR_DECODE);
        return false;
    }
    htls_reader_t reader;
    htls_reader_init(&reader,data,length);
    uint16_t profile_list_length=htls_reader_u16(&reader);
    if(!reader.flags.ok || (profile_list_length!=2))
    {
        htls_set_error(context,HTLS_ERROR_DECODE);
        return false;
    }
    uint16_t profile=htls_reader_u16(&reader);
    uint8_t mki_length=htls_reader_u8(&reader);
    const uint8_t *mki=htls_reader_bytes(&reader,mki_length);
    if(!reader.flags.ok || ((mki==NULL) && (mki_length>0))
            || (reader.htls_tls_offset!=reader.htls_tls_length))
    {
        htls_set_error(context,HTLS_ERROR_DECODE);
        return false;
    }
    if((context->srtp_profile_count==0) || !htls_srtp_profile_valid(profile))
    {
        htls_set_error(context,HTLS_ERROR_ILLEGAL_PARAMETER);
        return false;
    }
    bool offered=false;
    for(size_t i=0; i<context->srtp_profile_count; i++)
    {
        if(context->srtp_profiles[i]==profile)
        {
            offered=true;
            break;
        }
    }
    if(!offered)
    {
        htls_set_error(context,HTLS_ERROR_ILLEGAL_PARAMETER);
        return false;
    }
    if(mki_length>0)
    {
        if((context->srtp_mki_length==0) || (context->srtp_mki_length!=mki_length)
                || (memcmp(context->srtp_mki,mki,mki_length)!=0))
        {
            htls_set_error(context,HTLS_ERROR_ILLEGAL_PARAMETER);
            return false;
        }
    }
    context->srtp_selected_profile=profile;
    context->srtp_negotiated_mki_length=mki_length;
    if(mki_length>0)
    {
        memcpy(context->srtp_negotiated_mki,mki,mki_length);
    }
    context->flags.srtp_negotiated=true;
    return true;
}

static const uint16_t htls_tls12_default_signature_algorithms[]=
{
    HTLS_SIGNATURE_ALGORITHM_RSA_PSS_RSAE_SHA256,
    HTLS_SIGNATURE_ALGORITHM_RSA_PSS_RSAE_SHA384,
    HTLS_SIGNATURE_ALGORITHM_RSA_PSS_RSAE_SHA512,
    HTLS_SIGNATURE_ALGORITHM_RSA_PSS_PSS_SHA256,
    HTLS_SIGNATURE_ALGORITHM_RSA_PSS_PSS_SHA384,
    HTLS_SIGNATURE_ALGORITHM_RSA_PSS_PSS_SHA512,
    HTLS_SIGNATURE_ALGORITHM_RSA_SHA256,
    HTLS_SIGNATURE_ALGORITHM_RSA_SHA384,
    HTLS_SIGNATURE_ALGORITHM_RSA_SHA512,
    HTLS_SIGNATURE_ALGORITHM_ECDSA_SHA256,
    HTLS_SIGNATURE_ALGORITHM_ECDSA_SHA384,
    HTLS_SIGNATURE_ALGORITHM_ECDSA_SHA512,
    HTLS_SIGNATURE_ALGORITHM_DSA_SHA256,
    HTLS_SIGNATURE_ALGORITHM_DSA_SHA384,
    HTLS_SIGNATURE_ALGORITHM_DSA_SHA512,
    HTLS_SIGNATURE_ALGORITHM_SM2_SM3,
    HTLS_SIGNATURE_ALGORITHM_ECDSA_BRAINPOOLP256R1TLS13_SHA256,
    HTLS_SIGNATURE_ALGORITHM_ECDSA_BRAINPOOLP384R1TLS13_SHA384,
    HTLS_SIGNATURE_ALGORITHM_ECDSA_BRAINPOOLP512R1TLS13_SHA512,
    HTLS_SIGNATURE_ALGORITHM_ED25519,
    HTLS_SIGNATURE_ALGORITHM_ED448
};

static const uint16_t htls_tls13_default_pq_signature_algorithms[]=
{
    HTLS_SIGNATURE_ALGORITHM_ML_DSA_44,
    HTLS_SIGNATURE_ALGORITHM_ML_DSA_65,
    HTLS_SIGNATURE_ALGORITHM_ML_DSA_87,
    HTLS_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_128S,
    HTLS_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_128F,
    HTLS_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_192S,
    HTLS_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_192F,
    HTLS_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_256S,
    HTLS_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_256F,
    HTLS_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_128S,
    HTLS_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_128F,
    HTLS_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_192S,
    HTLS_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_192F,
    HTLS_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_256S,
    HTLS_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_256F
};

static uint16_t htls_hsm_stateful_tls_scheme(const htls_tls_config_t *config)
{
    if(config==NULL)
    {
        return 0;
    }
    switch(config->hsm_stateful_algorithm)
    {
    case HTLS_HSM_STATEFUL_LMS:
        return HTLS_SIGNATURE_SCHEME_HSM_LMS;
    case HTLS_HSM_STATEFUL_HSS:
        return HTLS_SIGNATURE_SCHEME_HSM_HSS;
    case HTLS_HSM_STATEFUL_XMSS:
        return HTLS_SIGNATURE_SCHEME_HSM_XMSS;
    default:
        break;
    }
    return 0;
}

static const uint16_t htls_hsm_stateful_tls_schemes[]=
{
    HTLS_SIGNATURE_SCHEME_HSM_LMS,
    HTLS_SIGNATURE_SCHEME_HSM_HSS,
    HTLS_SIGNATURE_SCHEME_HSM_XMSS
};

static bool htls_hsm_stateful_tls_scheme_known(uint16_t scheme)
{
    for(size_t i=0; i<(sizeof(htls_hsm_stateful_tls_schemes)/sizeof(htls_hsm_stateful_tls_schemes[0])); i++)
    {
        if(htls_hsm_stateful_tls_schemes[i]==scheme)
        {
            return true;
        }
    }
    return false;
}

static bool htls_tls13_parse_hello_retry_request(htls_context_t *context,const uint8_t *body,size_t body_length);

#if HTLS_ENABLE_INTERNAL_TEST_API
void htls_internal_test_force_signature_algorithm(htls_context_t *context,uint16_t scheme)
{
    if(context!=NULL)
    {
        context->forced_signature_algorithm=scheme;
    }
}

void htls_internal_test_force_tls13_pss_parameters(htls_context_t *context,uint8_t hash_override,uint8_t mgf_override,int32_t salt_override,bool salt_override_set)
{
    if(context!=NULL)
    {
        context->tls13_test_pss_hash_override=hash_override;
        context->tls13_test_pss_mgf_override=mgf_override;
        context->tls13_test_pss_salt_override=salt_override;
        context->tls13_test_pss_salt_override_set=salt_override_set;
    }
}

void htls_internal_test_set_tls13_certificate_verify_capture(void *usr,void (*hook)(void *usr,const uint8_t *content,size_t content_length,const uint8_t *signature,size_t signature_length))
{
    htls_tls13_test_cv_capture_usr=usr;
    htls_tls13_test_cv_capture_hook=hook;
}

void htls_internal_test_omit_etm_extension(htls_context_t *context)
{
    if(context!=NULL)
    {
        context->test_omit_etm_extension=true;
    }
}

void htls_internal_test_omit_ems_extension(htls_context_t *context,bool omit)
{
    if(context!=NULL)
    {
        context->test_omit_ems_extension=omit;
    }
}

void htls_internal_test_omit_psk_modes_extension(htls_context_t *context,bool omit)
{
    if(context!=NULL)
    {
        context->test_omit_psk_modes_extension=omit;
    }
}

void htls_internal_test_force_ems_extension(htls_context_t *context,bool force)
{
    if(context!=NULL)
    {
        context->test_force_ems_extension=force;
    }
}

#if HTLS_ENABLE_INTERNAL_TEST_API
#if defined(_MSC_VER)
#define HTLS_TEST_THREAD_LOCAL __declspec(thread)
#else
#define HTLS_TEST_THREAD_LOCAL _Thread_local
#endif
static HTLS_TEST_THREAD_LOCAL bool htls_ech_corrupt_confirmation_flag=false;
static HTLS_TEST_THREAD_LOCAL uint8_t htls_ech_corrupt_mode_flag=0;
static HTLS_TEST_THREAD_LOCAL uint8_t htls_ech_hrr_mode_flag=0;
static HTLS_TEST_THREAD_LOCAL uint8_t htls_ech_padding_mode_flag=0;
#endif
#endif /* HTLS_ENABLE_INTERNAL_TEST_API：ECH 生产辅助函数必须在生产构建中可见 */

static bool htls_ech_hrr_confirmation(htls_context_t *context,const uint8_t random[32],
                                   const uint8_t *transcript_hash,size_t transcript_hash_length,uint8_t output[8])
{
    size_t hash_length=htls_hash_length(context->prf_hash);
    if((random==NULL) || (hash_length==0) || (hash_length>HTLS_MAX_HASH_LENGTH)
            || (transcript_hash_length!=hash_length))
    {
        return false;
    }
    uint8_t salt[HTLS_MAX_HASH_LENGTH];
    memset(salt,0,sizeof(salt));
    uint8_t secret[HTLS_MAX_HASH_LENGTH];
    if(!htls_hkdf_extract(context->prf_hash,salt,hash_length,random,32,secret))
    {
        return false;
    }
    bool ok=htls_hkdf_expand_label(context->flags.dtls13,context->prf_hash,secret,hash_length,
                                   "hrr ech accept confirmation",transcript_hash,transcript_hash_length,output,8);
    htls_secure_zero(secret,sizeof(secret));
    return ok;
}

static bool htls_ech_hrr_find_extension(const uint8_t *body,size_t body_length,
                                        const uint8_t **data,size_t *data_length)
{
    if((body==NULL) || (body_length<38))
    {
        return false;
    }
    size_t offset=2+32; /* legacy_version + random */
    uint8_t session_id_length=body[offset++];
    if((offset+session_id_length+2+1+2)>body_length)
    {
        return false;
    }
    offset+=session_id_length;
    offset+=2; /* cipher_suite */
    offset+=1; /* compression */
    uint16_t extensions_length=(uint16_t)(((uint16_t)body[offset]<<8)|body[offset+1]);
    offset+=2;
    if((offset+extensions_length)!=body_length)
    {
        return false;
    }
    size_t extensions_end=offset+extensions_length;
    while((offset+4)<=extensions_end)
    {
        uint16_t type=(uint16_t)(((uint16_t)body[offset]<<8)|body[offset+1]);
        uint16_t length=(uint16_t)(((uint16_t)body[offset+2]<<8)|body[offset+3]);
        offset+=4;
        if((offset+length)>extensions_end)
        {
            return false;
        }
        if(type==HTLS_EXTENSION_ENCRYPTED_CLIENT_HELLO)
        {
            if(data!=NULL)
            {
                *data=body+offset;
            }
            if(data_length!=NULL)
            {
                *data_length=length;
            }
            return true;
        }
        offset+=length;
    }
    return false;
}

static bool htls_ech_expand_inner(htls_context_t *context,const uint8_t *outer,size_t outer_length,
                                  const uint8_t *inner,size_t inner_length,
                                  uint8_t *output,size_t capacity,size_t *output_length);

#if HTLS_ENABLE_INTERNAL_TEST_API
bool htls_internal_test_ech_expand(const uint8_t *outer,size_t outer_length,const uint8_t *inner,size_t inner_length,
                                   uint8_t *output,size_t capacity,size_t *output_length)
{
    return htls_ech_expand_inner(NULL,outer,outer_length,inner,inner_length,output,capacity,output_length);
}

void htls_internal_test_set_ech_corrupt_mode(htls_context_t *context,uint8_t mode)
{
    (void)context;
#if HTLS_ENABLE_INTERNAL_TEST_API
    htls_ech_corrupt_mode_flag=mode;
#else
    (void)mode;
#endif
}

void htls_internal_test_set_ech_hrr_mode(uint8_t mode)
{
#if HTLS_ENABLE_INTERNAL_TEST_API
    htls_ech_hrr_mode_flag=mode;
#else
    (void)mode;
#endif
}

void htls_internal_test_set_ech_corrupt_confirmation(bool corrupt)
{
#if HTLS_ENABLE_INTERNAL_TEST_API
    htls_ech_corrupt_confirmation_flag=corrupt;
#else
    (void)corrupt;
#endif
}

void htls_internal_test_set_ech_padding_mode(uint8_t mode)
{
#if HTLS_ENABLE_INTERNAL_TEST_API
    htls_ech_padding_mode_flag=mode;
#else
    (void)mode;
#endif
}

void htls_internal_test_set_renegotiation_mode(htls_context_t *context,uint8_t mode)
{
    if(context!=NULL)
    {
        context->renegotiation_test_mode=mode;
    }
}

void htls_internal_test_set_dh_group(htls_context_t *context,uint16_t group)
{
    if(context!=NULL)
    {
        context->dh_server_group=group;
        context->forced_dh_group_valid=true;
    }
}

void htls_internal_test_set_client_ffdhe_groups(htls_context_t *context,const uint16_t *groups,size_t count)
{
    if((context==NULL) || (groups==NULL))
    {
        return;
    }
    size_t capacity=sizeof(context->test_client_ffdhe_groups)/sizeof(context->test_client_ffdhe_groups[0]);
    if(count>capacity)
    {
        count=capacity;
    }
    memcpy(context->test_client_ffdhe_groups,groups,count*sizeof(uint16_t));
    context->test_client_ffdhe_group_count=count;
}

uint16_t htls_internal_test_dh_negotiated_group(const htls_context_t *context)
{
    if((context==NULL) || (context->dh_state==NULL))
    {
        return 0;
    }
    return context->dh_state->htls_tls_group;
}

size_t htls_internal_test_dh_private_bits(htls_context_t *context,uint16_t group)
{
    if(context==NULL)
    {
        return 0;
    }
    if(!htls_dh_setup(context,group) || !htls_dh_generate_key(context))
    {
        return 0;
    }
    return context->dh_state->private_key_length*8;
}

void htls_internal_test_force_server_psk_ke(htls_context_t *context,bool enabled)
{
    if(context!=NULL)
    {
        context->forced_server_psk_ke=enabled;
    }
}

bool htls_internal_test_tls13_ee_early_data(htls_context_t *context)
{
    if(context==NULL)
    {
        return false;
    }
    static const uint8_t body[]={0x00,0x04,0x00,0x2a,0x00,0x00};
    context->flags.tls13_early_data_offered=false;
    context->flags.tls13_early_data_accepted=false;
    bool ok=htls_tls13_parse_encrypted_extensions(context,body,sizeof(body));
    return ok && context->flags.tls13_early_data_accepted;
}

void htls_internal_test_force_client_certificate_verify_scheme(htls_context_t *context,uint16_t scheme)
{
    if(context!=NULL)
    {
        context->forced_signature_algorithm=scheme;
    }
}

void htls_internal_test_force_hrr(htls_context_t *context,uint16_t group)
{
    if(context!=NULL)
    {
        context->forced_hrr_group=group;
    }
}

bool htls_internal_test_parse_hello_retry_request(htls_context_t *context,const uint8_t *body,size_t body_length)
{
    return htls_tls13_parse_hello_retry_request(context,body,body_length);
}

void htls_internal_test_set_compressed_certificate_mode(htls_context_t *context,uint8_t mode)
{
    if(context!=NULL)
    {
        context->compressed_certificate_test_mode=mode;
    }
}

void htls_internal_test_corrupt_transcript(htls_context_t *context)
{
    static const uint8_t dummy_message[4]={HTLS_HANDSHAKE_FINISHED,0,0,0};
    if(context!=NULL)
    {
        (void)htls_transcript_update(context,dummy_message,sizeof(dummy_message));
    }
}

void htls_internal_test_corrupt_client_finished(htls_context_t *context)
{
    if(context!=NULL)
    {
        context->test_corrupt_client_finished=true;
    }
}

void htls_internal_test_corrupt_certificate_verify(htls_context_t *context,uint8_t mode)
{
    if(context!=NULL)
    {
        context->tls13_test_cv_corrupt_mode=mode;
    }
}

void htls_internal_test_set_resume_ticket_age_offset(htls_context_t *context,uint32_t offset_ms)
{
    if(context!=NULL)
    {
        context->tls13_test_resume_age_offset_ms=offset_ms;
    }
}

void htls_internal_test_set_hybrid_mode(htls_context_t *context,uint8_t mode)
{
    if(context!=NULL)
    {
        context->hybrid_test_mode=mode;
    }
}

uint16_t htls_internal_test_get_negotiated_group(const htls_context_t *context)
{
    if((context==NULL) || (context->tls13_state==NULL))
    {
        return 0;
    }
    return context->tls13_peer_group;
}

void htls_internal_test_push_error(htls_context_t *context,htls_error_t error)
{
    htls_set_error(context,error);
}

void htls_internal_test_set_custom_extension_mode(htls_context_t *context,uint8_t mode)
{
    if(context!=NULL)
    {
        context->custom_extension_test_mode=mode;
    }
}

void htls_internal_test_set_peer_spki_mode(htls_context_t *context,uint8_t mode)
{
    if(context!=NULL)
    {
        context->peer_spki_test_mode=mode;
    }
}

void htls_internal_test_set_peer_client_spki_mode(htls_context_t *context,uint8_t mode)
{
    if(context!=NULL)
    {
        context->peer_client_spki_test_mode=mode;
    }
}

void htls_internal_test_disable_certificate_compression(htls_context_t *context,bool disable)
{
    if(context!=NULL)
    {
        context->certificate_compression_disabled=disable;
    }
}

int htls_internal_test_peer_spki_source(const htls_context_t *context)
{
    if((context==NULL) || (context->peer_key.ec.spki==NULL))
    {
        return 0;
    }
    return context->peer_key.ec.spki_heap_allocated?2:1;
}

#endif // HTLS_ENABLE_INTERNAL_TEST_API

typedef struct
{
    uint16_t group;
    hmlxkem_algorithm_t algorithm;
    size_t client_share_bytes;
    size_t server_share_bytes;
    size_t shared_secret_bytes;
    size_t secret_key_bytes;
}   htls_tls13_hybrid_group_info_t;

static const htls_tls13_hybrid_group_info_t htls_tls13_hybrid_group_table[]=
{
    {
        HTLS_NAMED_CURVE_X25519MLKEM768,HMLXKEM_X25519_MLKEM768,
        HMLXKEM_X25519_MLKEM768_PUBLIC_KEY_BYTES,HMLXKEM_X25519_MLKEM768_CIPHERTEXT_BYTES,
        HMLXKEM_X25519_MLKEM768_SHARED_SECRET_BYTES,HMLXKEM_X25519_MLKEM768_SECRET_KEY_BYTES
    },
    {
        HTLS_NAMED_CURVE_MLKEM512X25519,HMLXKEM_MLKEM512_X25519,
        HMLXKEM_MLKEM512_X25519_PUBLIC_KEY_BYTES,HMLXKEM_MLKEM512_X25519_CIPHERTEXT_BYTES,
        HMLXKEM_MLKEM512_X25519_SHARED_SECRET_BYTES,HMLXKEM_MLKEM512_X25519_SECRET_KEY_BYTES
    },
    {
        HTLS_NAMED_CURVE_SECP256R1MLKEM512,HMLXKEM_SECP256R1_MLKEM512,
        HMLXKEM_SECP256R1_MLKEM512_PUBLIC_KEY_BYTES,HMLXKEM_SECP256R1_MLKEM512_CIPHERTEXT_BYTES,
        HMLXKEM_SECP256R1_MLKEM512_SHARED_SECRET_BYTES,HMLXKEM_SECP256R1_MLKEM512_SECRET_KEY_BYTES
    },
    {
        HTLS_NAMED_CURVE_SECP256R1MLKEM768,HMLXKEM_SECP256R1_MLKEM768,
        HMLXKEM_SECP256R1_MLKEM768_PUBLIC_KEY_BYTES,HMLXKEM_SECP256R1_MLKEM768_CIPHERTEXT_BYTES,
        HMLXKEM_SECP256R1_MLKEM768_SHARED_SECRET_BYTES,HMLXKEM_SECP256R1_MLKEM768_SECRET_KEY_BYTES
    },
    {
        HTLS_NAMED_CURVE_SECP384R1MLKEM1024,HMLXKEM_SECP384R1_MLKEM1024,
        HMLXKEM_SECP384R1_MLKEM1024_PUBLIC_KEY_BYTES,HMLXKEM_SECP384R1_MLKEM1024_CIPHERTEXT_BYTES,
        HMLXKEM_SECP384R1_MLKEM1024_SHARED_SECRET_BYTES,HMLXKEM_SECP384R1_MLKEM1024_SECRET_KEY_BYTES
    },
    {
        HTLS_NAMED_CURVE_CURVESM2MLKEM768,HMLXKEM_CURVESM2_MLKEM768,
        HMLXKEM_CURVESM2_MLKEM768_PUBLIC_KEY_BYTES,HMLXKEM_CURVESM2_MLKEM768_CIPHERTEXT_BYTES,
        HMLXKEM_CURVESM2_MLKEM768_SHARED_SECRET_BYTES,HMLXKEM_CURVESM2_MLKEM768_SECRET_KEY_BYTES
    },
    {
        HTLS_NAMED_CURVE_MLKEM1024X448,HMLXKEM_X448_MLKEM1024,
        HMLXKEM_X448_MLKEM1024_PUBLIC_KEY_BYTES,HMLXKEM_X448_MLKEM1024_CIPHERTEXT_BYTES,
        HMLXKEM_X448_MLKEM1024_SHARED_SECRET_BYTES,HMLXKEM_X448_MLKEM1024_SECRET_KEY_BYTES
    },
};

static const htls_tls13_hybrid_group_info_t *htls_tls13_hybrid_group_info(uint16_t group)
{
    for(size_t i=0; i<(sizeof(htls_tls13_hybrid_group_table)/sizeof(htls_tls13_hybrid_group_table[0])); i++)
    {
        if(htls_tls13_hybrid_group_table[i].group==group)
        {
            return &htls_tls13_hybrid_group_table[i];
        }
    }
    return NULL;
}

static size_t htls_tls13_hybrid_config_groups(const htls_context_t *context,const uint16_t **groups)
{
    static const uint16_t default_group=HTLS_NAMED_CURVE_X25519MLKEM768;
    if((context==NULL) || (groups==NULL))
    {
        return 0;
    }
    if(!context->htls_tls_config.flags.hybrid_kem)
    {
        *groups=NULL;
        return 0;
    }
    if((context->htls_tls_config.hybrid_kem_group_count>0)
            && (context->htls_tls_config.hybrid_kem_group_count<=HTLS_MAX_HYBRID_KEM_GROUPS))
    {
        *groups=context->htls_tls_config.hybrid_kem_groups;
        return context->htls_tls_config.hybrid_kem_group_count;
    }
    *groups=&default_group;
    return 1;
}

static size_t htls_tls13_hybrid_group_priority(const htls_context_t *context,uint16_t group)
{
    const uint16_t *groups=NULL;
    size_t count=htls_tls13_hybrid_config_groups(context,&groups);
    for(size_t i=0; i<count; i++)
    {
        if(groups[i]==group)
        {
            return i;
        }
    }
    return (size_t)-1;
}

static bool htls_tls13_hybrid_group_enabled(const htls_context_t *context,uint16_t group)
{
    return (htls_tls13_hybrid_group_info(group)!=NULL)
           && (htls_tls13_hybrid_group_priority(context,group)!=((size_t)-1));
}

static uint16_t htls_tls13_hybrid_client_group(const htls_context_t *context)
{
    const uint16_t *groups=NULL;
    size_t count=htls_tls13_hybrid_config_groups(context,&groups);
    if((count==0) || (groups==NULL))
    {
        return 0;
    }
    return groups[0];
}

static bool htls_tls13_is_ffdhe_group(uint16_t group)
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

static size_t htls_tls13_ffdhe_prime_length(uint16_t group)
{
    const uint8_t *prime=NULL;
    size_t prime_length=0;
    if(!htls_tls13_is_ffdhe_group(group) || !htls_dh_group_prime(group,&prime,&prime_length))
    {
        return 0;
    }
    return prime_length;
}

static size_t htls_tls13_ffdhe_config_groups(const htls_context_t *context,const uint16_t **groups)
{
    static const uint16_t default_groups[HTLS_MAX_TLS13_FFDHE_GROUPS]=
    {
        HTLS_FFDHE2048,HTLS_FFDHE3072,HTLS_FFDHE4096,HTLS_FFDHE6144,HTLS_FFDHE8192
    };
    if((context==NULL) || (groups==NULL))
    {
        return 0;
    }
    if(!context->htls_tls_config.flags.tls13_ffdhe)
    {
        *groups=NULL;
        return 0;
    }
    if((context->htls_tls_config.tls13_ffdhe_group_count>0)
            && (context->htls_tls_config.tls13_ffdhe_group_count<=HTLS_MAX_TLS13_FFDHE_GROUPS))
    {
        *groups=context->htls_tls_config.tls13_ffdhe_groups;
        return context->htls_tls_config.tls13_ffdhe_group_count;
    }
    *groups=default_groups;
    return HTLS_MAX_TLS13_FFDHE_GROUPS;
}

static size_t htls_tls13_ffdhe_group_priority(const htls_context_t *context,uint16_t group)
{
    const uint16_t *groups=NULL;
    size_t count=htls_tls13_ffdhe_config_groups(context,&groups);
    for(size_t i=0; i<count; i++)
    {
        if(groups[i]==group)
        {
            return i;
        }
    }
    return (size_t)-1;
}

static bool htls_tls13_ffdhe_group_enabled(const htls_context_t *context,uint16_t group)
{
    return htls_tls13_is_ffdhe_group(group)
           && (htls_tls13_ffdhe_group_priority(context,group)!=((size_t)-1));
}

static uint16_t htls_tls13_ffdhe_client_group(const htls_context_t *context)
{
    const uint16_t *groups=NULL;
    size_t count=htls_tls13_ffdhe_config_groups(context,&groups);
    if((count==0) || (groups==NULL))
    {
        return 0;
    }
    return groups[0];
}

/* TLS1.3 HRR/key_share可使用的组：经典NIST曲线、X25519/X448、TLS1.3 brainpool与混合KEM。 */
static bool htls_tls13_hrr_group_allowed(uint16_t group)
{
    switch(group)
    {
    case HTLS_NAMED_CURVE_SECP256R1:
    case HTLS_NAMED_CURVE_SECP384R1:
    case HTLS_NAMED_CURVE_SECP521R1:
    case HTLS_NAMED_CURVE_X25519:
    case HTLS_NAMED_CURVE_X448:
    case HTLS_NAMED_CURVE_BRAINPOOLP256R1_TLS13:
    case HTLS_NAMED_CURVE_BRAINPOOLP384R1_TLS13:
    case HTLS_NAMED_CURVE_BRAINPOOLP512R1_TLS13:
    case HTLS_FFDHE2048:
    case HTLS_FFDHE3072:
    case HTLS_FFDHE4096:
    case HTLS_FFDHE6144:
    case HTLS_FFDHE8192:
        return true;
    default:
        return HTLS_EC_GROUP_IS_HYBRID(group) || htls_tls13_is_gost_group(group);
    }
}

static bool htls_tls13_client_supports_group(const htls_context_t *context,uint16_t group)
{
    if(context==NULL)
    {
        return false;
    }
    for(size_t i=0; i<context->tls13_supported_group_count; i++)
    {
        if(context->tls13_supported_groups[i]==group)
        {
            return true;
        }
    }
    return false;
}

static uint16_t htls_tls13_ffdhe_server_preferred_group(const htls_context_t *context)
{
    const uint16_t *groups=NULL;
    size_t count=htls_tls13_ffdhe_config_groups(context,&groups);
    for(size_t i=0; i<count; i++)
    {
        if(htls_tls13_client_supports_group(context,groups[i]))
        {
            return groups[i];
        }
    }
    return 0;
}

/* 检查EC点格式是否符合对端/本端通告的ec_point_formats。 */
static bool htls_ec_point_format_allowed(uint8_t format,bool formats_set,
        bool supports_uncompressed,bool supports_compressed)
{
    switch(format)
    {
    case 0x04: /* uncompressed */
        return !formats_set || supports_uncompressed;
    case 0x02: /* compressed_prime */
    case 0x03: /* compressed_char2 */
        return formats_set && supports_compressed;
    default:
        return false;
    }
}

/* 服务端配置优先级中，客户端supported_groups里出现的第一个混合组。 */
static uint16_t htls_tls13_hybrid_server_preferred_group(const htls_context_t *context)
{
    const uint16_t *groups=NULL;
    size_t count=htls_tls13_hybrid_config_groups(context,&groups);
    for(size_t i=0; i<count; i++)
    {
        if(htls_tls13_client_supports_group(context,groups[i]))
        {
            return groups[i];
        }
    }
    return 0;
}

/* HRR选择：优先服务端配置的混合组，其次客户端支持的可启用混合组，最后经典组。 */
static uint16_t htls_tls13_choose_hrr_group(const htls_context_t *context)
{
    uint16_t hybrid_group=htls_tls13_hybrid_server_preferred_group(context);
    if(hybrid_group!=0)
    {
        return hybrid_group;
    }
    uint16_t ffdhe_group=htls_tls13_ffdhe_server_preferred_group(context);
    if(ffdhe_group!=0)
    {
        return ffdhe_group;
    }
    if(context==NULL)
    {
        return 0;
    }
    for(size_t i=0; i<context->tls13_supported_group_count; i++)
    {
        uint16_t candidate=context->tls13_supported_groups[i];
        if(HTLS_EC_GROUP_IS_HYBRID(candidate)
                && htls_tls13_hrr_group_allowed(candidate)
                && htls_tls13_hybrid_group_enabled(context,candidate))
        {
            return candidate;
        }
    }
    for(size_t i=0; i<context->tls13_supported_group_count; i++)
    {
        uint16_t candidate=context->tls13_supported_groups[i];
        if(htls_tls13_hrr_group_allowed(candidate)
                && ((htls_ec_field_bytes(candidate)!=0) || htls_tls13_is_gost_group(candidate)))
        {
            return candidate;
        }
    }
    return 0;
}

static htls_tls13_hybrid_state_t *htls_tls13_hybrid_alloc(htls_context_t *context)
{
    if((context==NULL) || (context->tls13_state==NULL))
    {
        return NULL;
    }
    if(context->tls13_state->hybrid_state==NULL)
    {
        context->tls13_state->hybrid_state=(htls_tls13_hybrid_state_t *)htls_heap_calloc(&context->heap,1,sizeof(htls_tls13_hybrid_state_t));
    }
    return context->tls13_state->hybrid_state;
}

static bool htls_tls13_hybrid_client_keygen(htls_context_t *context,uint16_t group)
{
    const htls_tls13_hybrid_group_info_t *info=htls_tls13_hybrid_group_info(group);
    if(info==NULL)
    {
        return false;
    }
    htls_tls13_hybrid_state_t *state=htls_tls13_hybrid_alloc(context);
    if(state==NULL)
    {
        return false;
    }
    state->group=group;
    state->client_public_length=0;
    if(!hmlxkem_keypair(info->algorithm,state->client_public,state->secret_key))
    {
        return false;
    }
    state->client_public_length=info->client_share_bytes;
#if HTLS_ENABLE_INTERNAL_TEST_API
    if(context->hybrid_test_mode==1)
    {
        /* 使客户端key_share确定失效：EC点前缀无效或ML-KEM公钥系数越界。 */
        if((info->algorithm==HMLXKEM_X448_MLKEM1024)
                || (info->algorithm==HMLXKEM_X25519_MLKEM768)
                || (info->algorithm==HMLXKEM_MLKEM512_X25519))
        {
            state->client_public[1]=0xFF;
        }
        else
        {
            state->client_public[0]^=0x01;
        }
    }
#endif
    return true;
}

static bool htls_tls13_hybrid_client_finish(htls_context_t *context)
{
    htls_tls13_hybrid_state_t *state=(context->tls13_state!=NULL)?context->tls13_state->hybrid_state:NULL;
    if(state==NULL)
    {
        htls_set_error(context,HTLS_ERROR_ILLEGAL_PARAMETER);
        return false;
    }
    const htls_tls13_hybrid_group_info_t *info=htls_tls13_hybrid_group_info(state->group);
    if((info==NULL) || (state->server_share_length!=info->server_share_bytes))
    {
        htls_set_error(context,HTLS_ERROR_ILLEGAL_PARAMETER);
        return false;
    }
    if(!hmlxkem_decaps(info->algorithm,context->tls13_shared_secret,state->server_share,state->secret_key))
    {
        context->tls13_shared_secret_length=0;
        htls_set_error(context,HTLS_ERROR_ILLEGAL_PARAMETER);
        return false;
    }
    context->tls13_shared_secret_length=info->shared_secret_bytes;
    return true;
}

static bool htls_tls13_hybrid_server_respond(htls_context_t *context)
{
    htls_tls13_hybrid_state_t *state=(context->tls13_state!=NULL)?context->tls13_state->hybrid_state:NULL;
    if(state==NULL)
    {
        htls_set_error(context,HTLS_ERROR_ILLEGAL_PARAMETER);
        return false;
    }
    const htls_tls13_hybrid_group_info_t *info=htls_tls13_hybrid_group_info(state->group);
    if((info==NULL) || (state->peer_public_length!=info->client_share_bytes))
    {
        htls_set_error(context,HTLS_ERROR_ILLEGAL_PARAMETER);
        return false;
    }
    state->server_share_length=0;
    if(!hmlxkem_encaps(info->algorithm,state->server_share,context->tls13_shared_secret,state->peer_public))
    {
        context->tls13_shared_secret_length=0;
        htls_set_error(context,HTLS_ERROR_ILLEGAL_PARAMETER);
        return false;
    }
    context->tls13_shared_secret_length=info->shared_secret_bytes;
    state->server_share_length=info->server_share_bytes;
#if HTLS_ENABLE_INTERNAL_TEST_API
    if(context->hybrid_test_mode==2)
    {
        state->server_share[0]^=0x01;
    }
#endif
    return true;
}

static const htls_custom_extension_set_t *htls_custom_extension_set(const htls_context_t *context)
{
    if((context==NULL) || (context->htls_tls_config.custom_extensions==NULL))
    {
        return NULL;
    }
    const htls_custom_extension_set_t *set=context->htls_tls_config.custom_extensions;
    if((set->extensions==NULL) || (set->count==0) || (set->count>8))
    {
        return NULL;
    }
    return set;
}

static bool htls_custom_extension_offered(const htls_context_t *context,uint16_t type)
{
    if((context==NULL) || (context->custom_extension_state==NULL))
    {
        return false;
    }
    for(size_t i=0;i<context->custom_extension_state->count;i++)
    {
        if(context->custom_extension_state->types[i]==type)
        {
            return true;
        }
    }
    return false;
}

static void htls_custom_extension_mark_offered(htls_context_t *context,uint16_t type)
{
    if((context==NULL) || htls_custom_extension_offered(context,type))
    {
        return;
    }
    if(context->custom_extension_state==NULL)
    {
        context->custom_extension_state=(htls_custom_extension_state_t *)hmalloc(sizeof(htls_custom_extension_state_t));
        if(context->custom_extension_state==NULL)
        {
            return;
        }
        memset(context->custom_extension_state,0,sizeof(htls_custom_extension_state_t));
    }
    if(context->custom_extension_state->count<sizeof(context->custom_extension_state->types)/sizeof(context->custom_extension_state->types[0]))
    {
        context->custom_extension_state->types[context->custom_extension_state->count++]=type;
    }
}

static bool htls_custom_extension_build_message(htls_context_t *context,uint32_t extension_context,htls_writer_t *writer,bool only_offered)
{
    const htls_custom_extension_set_t *set=htls_custom_extension_set(context);
    if(set==NULL)
    {
        return true;
    }
#if HTLS_ENABLE_INTERNAL_TEST_API
    size_t first_offset=0;
    size_t first_length=0;
    bool first_set=false;
#endif
    for(size_t i=0;i<set->count;i++)
    {
        const htls_custom_extension_t *extension=&set->extensions[i];
        if(((extension->contexts&extension_context)==0) || (extension->build==NULL))
        {
            continue;
        }
        if(only_offered && !htls_custom_extension_offered(context,extension->type))
        {
            continue;
        }
        if((writer->htls_tls_length+4)>writer->htls_tls_capacity)
        {
            writer->flags.ok=false;
            return false;
        }
        size_t type_offset=writer->htls_tls_length;
        htls_writer_u16(writer,extension->type);
        htls_writer_u16(writer,0);
        uint8_t *payload=writer->htls_tls_data+writer->htls_tls_length;
        size_t capacity=writer->htls_tls_capacity-writer->htls_tls_length;
        size_t length=0;
        if(!extension->build(extension->usr,extension_context,payload,capacity,&length)
                || (length>capacity) || (length>0xFFFF))
        {
            return false;
        }
        writer->htls_tls_length+=length;
        writer->htls_tls_data[type_offset+2]=(uint8_t)(length>>8);
        writer->htls_tls_data[type_offset+3]=(uint8_t)length;
#if HTLS_ENABLE_INTERNAL_TEST_API
        if(!first_set)
        {
            first_offset=type_offset;
            first_length=4+length;
            first_set=true;
        }
#endif
        if(extension_context==HTLS_CUSTOM_EXTENSION_CLIENT_HELLO)
        {
            htls_custom_extension_mark_offered(context,extension->type);
        }
    }
#if HTLS_ENABLE_INTERNAL_TEST_API
    if((extension_context==HTLS_CUSTOM_EXTENSION_CLIENT_HELLO) && first_set
            && (context->custom_extension_test_mode==1)
            && ((writer->htls_tls_length+first_length)<=writer->htls_tls_capacity))
    {
        memcpy(writer->htls_tls_data+writer->htls_tls_length,writer->htls_tls_data+first_offset,first_length);
        writer->htls_tls_length+=first_length;
    }
#endif
    return writer->flags.ok;
}

static int htls_custom_extension_parse_message(htls_context_t *context,uint32_t extension_context,uint16_t type,const uint8_t *data,size_t length)
{
    const htls_custom_extension_set_t *set=htls_custom_extension_set(context);
    if(set==NULL)
    {
        return 0;
    }
    for(size_t i=0;i<set->count;i++)
    {
        const htls_custom_extension_t *extension=&set->extensions[i];
        if((extension->type==type) && ((extension->contexts&extension_context)!=0))
        {
            if(extension->parse==NULL)
            {
                return 0;
            }
            if(!extension->parse(extension->usr,extension_context,data,length))
            {
                return -1;
            }
            return 1;
        }
    }
    return 0;
}

static bool htls_custom_extension_registered(const htls_context_t *context,uint32_t extension_context,uint16_t type)
{
    const htls_custom_extension_set_t *set=htls_custom_extension_set(context);
    if(set==NULL)
    {
        return false;
    }
    for(size_t i=0;i<set->count;i++)
    {
        if((set->extensions[i].type==type) && ((set->extensions[i].contexts&extension_context)!=0))
        {
            return true;
        }
    }
    return false;
}

static hx509_ec_curve_t htls_hx509_ec_curve(uint16_t named_curve)
{
    switch(named_curve)
    {
    case HTLS_NAMED_CURVE_SECP384R1:
        return HX509_EC_CURVE_P384;
    case HTLS_NAMED_CURVE_SECP521R1:
        return HX509_EC_CURVE_P521;
    case HTLS_NAMED_CURVE_SECP224R1:
        return HX509_EC_CURVE_P224;
    case HTLS_NAMED_CURVE_SECP256K1:
        return HX509_EC_CURVE_SECP256K1;
    case HTLS_NAMED_CURVE_BRAINPOOLP256R1:
        return HX509_EC_CURVE_BRAINPOOL_P256R1;
    case HTLS_NAMED_CURVE_BRAINPOOLP384R1:
        return HX509_EC_CURVE_BRAINPOOL_P384R1;
    case HTLS_NAMED_CURVE_BRAINPOOLP512R1:
        return HX509_EC_CURVE_BRAINPOOL_P512R1;
    default:
        return HX509_EC_CURVE_P256;
    }
}

/* RFC 8446 4.1.3：TLS1.3-capable服务端协商旧版本时写入降级标记。 */
static void htls_tls13_apply_downgrade_marker(uint16_t version,uint8_t random[32])
{
    static const uint8_t marker[8]={0x44,0x4F,0x57,0x4E,0x47,0x52,0x44,0x01};
    if(random==NULL)
    {
        return;
    }
    memcpy(random+24,marker,7);
    random[31]=(version<=HTLS_VERSION_TLS11)?0x00:0x01;
}

static bool htls_tls13_ffdhe_peer_key_valid(uint16_t group,const uint8_t *key,size_t key_length)
{
    const uint8_t *prime=NULL;
    size_t prime_length=0;
    if(!htls_tls13_is_ffdhe_group(group) || !htls_dh_group_prime(group,&prime,&prime_length))
    {
        return false;
    }
    if((key==NULL) || (key_length!=prime_length))
    {
        return false;
    }
    return htls_dh_peer_public_valid(key,key_length,prime,prime_length);
}

static bool htls_tls13_ffdhe_store_shared_secret(htls_context_t *context)
{
    if((context==NULL) || (context->dh_state==NULL))
    {
        return false;
    }
    size_t prime_length=context->dh_state->prime_length;
    size_t secret_length=context->dh_state->secret_length;
    if((prime_length==0) || (prime_length>sizeof(context->tls13_shared_secret))
            || (secret_length>prime_length))
    {
        return false;
    }
    memset(context->tls13_shared_secret,0,prime_length);
    if(secret_length>0)
    {
        memcpy(context->tls13_shared_secret+prime_length-secret_length,
               context->dh_state->htls_tls_secret,secret_length);
    }
    context->tls13_shared_secret_length=prime_length;
    return true;
}

static bool htls_tls13_ffdhe_client_keygen(htls_context_t *context,uint16_t group)
{
    if(!htls_tls13_is_ffdhe_group(group))
    {
        return false;
    }
    if(!htls_dh_setup(context,group) || !htls_dh_generate_key(context))
    {
        return false;
    }
    size_t prime_length=htls_tls13_ffdhe_prime_length(group);
    return (context->dh_state!=NULL) && (prime_length!=0)
           && (context->dh_state->htls_tls_group==group)
           && (context->dh_state->public_key_length==prime_length);
}

static bool htls_tls13_ffdhe_client_finish(htls_context_t *context,uint16_t group)
{
    size_t prime_length=htls_tls13_ffdhe_prime_length(group);
    if((context==NULL) || (context->dh_state==NULL) || (prime_length==0)
            || (context->dh_state->htls_tls_group!=group)
            || (context->dh_state->prime_length!=prime_length)
            || (context->dh_state->peer_public_length!=prime_length)
            || !htls_dh_peer_public_valid(context->dh_state->peer_public,
                                          context->dh_state->peer_public_length,
                                          context->dh_state->htls_tls_prime,
                                          context->dh_state->prime_length))
    {
        htls_set_error(context,HTLS_ERROR_ILLEGAL_PARAMETER);
        return false;
    }
    if(!htls_dh_compute_secret(context) || !htls_tls13_ffdhe_store_shared_secret(context))
    {
        htls_set_error(context,HTLS_ERROR_DECRYPT);
        return false;
    }
    return true;
}

static bool htls_tls13_ffdhe_server_respond(htls_context_t *context,uint16_t group,const uint8_t *peer_key,size_t peer_key_length)
{
    size_t prime_length=htls_tls13_ffdhe_prime_length(group);
    if((context==NULL) || (prime_length==0) || (peer_key_length!=prime_length)
            || !htls_tls13_ffdhe_peer_key_valid(group,peer_key,peer_key_length))
    {
        htls_set_error(context,HTLS_ERROR_ILLEGAL_PARAMETER);
        return false;
    }
    if(!htls_dh_setup(context,group) || !htls_dh_generate_key(context))
    {
        htls_set_error(context,HTLS_ERROR_INTERNAL);
        return false;
    }
    if((context->dh_state==NULL) || (context->dh_state->htls_tls_group!=group)
            || (context->dh_state->prime_length!=prime_length)
            || (context->dh_state->public_key_length!=prime_length))
    {
        htls_set_error(context,HTLS_ERROR_INTERNAL);
        return false;
    }
    memcpy(context->dh_state->peer_public,peer_key,peer_key_length);
    context->dh_state->peer_public_length=peer_key_length;
    if(!htls_dh_compute_secret(context) || !htls_tls13_ffdhe_store_shared_secret(context))
    {
        htls_set_error(context,HTLS_ERROR_DECRYPT);
        return false;
    }
    return true;
}

static bool htls_tls13_downgrade_marker_present(const uint8_t random[32])
{
    static const uint8_t marker12[8]={0x44,0x4F,0x57,0x4E,0x47,0x52,0x44,0x01};
    static const uint8_t marker10[8]={0x44,0x4F,0x57,0x4E,0x47,0x52,0x44,0x00};
    if(random==NULL)
    {
        return false;
    }
    return (memcmp(random+24,marker12,8)==0) || (memcmp(random+24,marker10,8)==0);
}

/* 返回SPKI EC公钥使用的命名曲线，非EC或未知返回0。 */
static uint16_t htls_spki_ec_named_curve(const uint8_t *spki,size_t spki_length)
{
    if((spki==NULL) || (spki_length==0))
    {
        return 0;
    }
    hasn1_file_pem_object_t key_object;
    if(!hasn1_file_pem_parse_object(spki,spki_length,"PUBLIC KEY",&key_object,NULL,NULL)
            || (key_object.type!=HASN1_FILE_PEM_OBJECT_TYPE_PUBLIC_KEY)
            || (key_object.data.pkey.algorithm_type!=HASN1_FILE_PEM_PKEY_ALGORITHM_EC))
    {
        return 0;
    }
    return htls_ec_curve_from_algorithm(&key_object.data.pkey.algorithm);
}

static uint16_t htls_ecdsa_scheme_curve(uint16_t scheme)
{
    switch(scheme)
    {
    case HTLS_SIGNATURE_ALGORITHM_ECDSA_SHA256:
        return HTLS_NAMED_CURVE_SECP256R1;
    case HTLS_SIGNATURE_ALGORITHM_ECDSA_SHA384:
        return HTLS_NAMED_CURVE_SECP384R1;
    case HTLS_SIGNATURE_ALGORITHM_ECDSA_SHA512:
        return HTLS_NAMED_CURVE_SECP521R1;
    case HTLS_SIGNATURE_ALGORITHM_ECDSA_BRAINPOOLP256R1TLS13_SHA256:
        return HTLS_NAMED_CURVE_BRAINPOOLP256R1;
    case HTLS_SIGNATURE_ALGORITHM_ECDSA_BRAINPOOLP384R1TLS13_SHA384:
        return HTLS_NAMED_CURVE_BRAINPOOLP384R1;
    case HTLS_SIGNATURE_ALGORITHM_ECDSA_BRAINPOOLP512R1TLS13_SHA512:
        return HTLS_NAMED_CURVE_BRAINPOOLP512R1;
    default:
        return 0;
    }
}

/* RFC 8446 4.2.3：ECDSA签名方案必须与证书公钥曲线精确匹配。 */
static bool htls_tls13_ecdsa_scheme_matches_curve(uint16_t scheme,const uint8_t *spki,size_t spki_length)
{
    uint16_t expected=htls_ecdsa_scheme_curve(scheme);
    if(expected==0)
    {
        return false;
    }
    return htls_spki_ec_named_curve(spki,spki_length)==expected;
}

static bool htls_tls13_hrr_key_share_group_allowed(const htls_context_t *context,uint16_t group)
{
    return !(context->flags.tls13_hrr_sent && (context->tls13_hrr_group!=0)
             && (group!=context->tls13_hrr_group));
}

bool htls_internal_test_tls13_hrr_group_check(htls_context_t *context,uint16_t hrr_group,uint16_t candidate)
{
    if(context==NULL)
    {
        return false;
    }
    context->flags.tls13_hrr_sent=true;
    context->tls13_hrr_group=hrr_group;
    return htls_tls13_hrr_key_share_group_allowed(context,candidate);
}

static bool htls_tls12_signature_scheme_offered(const htls_context_t *context,uint16_t scheme)
{
    if(context->negotiated_version<HTLS_VERSION_TLS12)
    {
        return true;
    }
    if(htls_tls13_is_gost_sig_scheme(scheme))
    {
        if((context->htls_tls_config.signature_algorithms!=NULL) && (context->htls_tls_config.signature_algorithm_count>0))
        {
            for(size_t i=0; i<context->htls_tls_config.signature_algorithm_count; i++)
            {
                if(context->htls_tls_config.signature_algorithms[i]==scheme)
                {
                    return true;
                }
            }
            return false;
        }
        return htls_gost_context_offers_tls13_suite(context);
    }
    if(context->htls_tls_config.flags.omit_signature_algorithms)
    {
        return (scheme==HTLS_SIGNATURE_ALGORITHM_RSA_SHA1)
               || (scheme==HTLS_SIGNATURE_ALGORITHM_ECDSA_SHA1)
               || (scheme==HTLS_SIGNATURE_ALGORITHM_DSA_SHA1);
    }
    const uint16_t *algorithms=htls_tls12_default_signature_algorithms;
    size_t count=sizeof(htls_tls12_default_signature_algorithms)/sizeof(htls_tls12_default_signature_algorithms[0]);
    bool custom_algorithms=false;
    if((context->htls_tls_config.signature_algorithms!=NULL) && (context->htls_tls_config.signature_algorithm_count>0))
    {
        algorithms=context->htls_tls_config.signature_algorithms;
        count=context->htls_tls_config.signature_algorithm_count;
        custom_algorithms=true;
    }
    for(size_t i=0; i<count; i++)
    {
        if(algorithms[i]==scheme)
        {
            return true;
        }
    }
    if(!custom_algorithms && (context->negotiated_version>=HTLS_VERSION_TLS13))
    {
        for(size_t i=0; i<(sizeof(htls_tls13_default_pq_signature_algorithms)/sizeof(htls_tls13_default_pq_signature_algorithms[0])); i++)
        {
            if(htls_tls13_default_pq_signature_algorithms[i]==scheme)
            {
                return true;
            }
        }
        if(htls_hsm_stateful_tls_scheme_known(scheme))
        {
            return true;
        }
    }
    return false;
}

static htls_result_t htls_tls13_client_step(htls_context_t *context);
static htls_result_t htls_tls13_server_step(htls_context_t *context);
static bool htls_tls13_client_hello_offers(htls_context_t *context,const uint8_t *body,size_t body_length);
static bool htls_tls13_client_hello_prefix_hash(htls_context_t *context,uint8_t prf_hash,const uint8_t *body,size_t body_length,size_t prefix_length,uint8_t *hash,size_t *hash_length);
static bool htls_tls13_parse_client_hello(htls_context_t *context,const uint8_t *body,size_t body_length);
static bool htls_tls13_is_hello_retry_request(const uint8_t *body,size_t body_length);
static bool htls_tls13_parse_hello_retry_request(htls_context_t *context,const uint8_t *body,size_t body_length);
static bool htls_tls13_build_hello_retry_request(htls_context_t *context,uint8_t *body,size_t capacity,size_t *body_length);
static bool htls_tls13_parse_encrypted_extensions(htls_context_t *context,const uint8_t *body,size_t body_length);
static bool htls_tls13_server_hello_selected(const htls_context_t *context,const uint8_t *body,size_t body_length);
static bool htls_tls13_parse_server_hello(htls_context_t *context,const uint8_t *body,size_t body_length);
static bool htls_tls13_derive_server_handshake_keys(htls_context_t *context);
static bool htls_tls13_derive_client_handshake_keys(htls_context_t *context);
static bool htls_tls13_certificate_verify_content(htls_context_t *context,const char *label,uint8_t *content,size_t *content_length);
static bool htls_tls13_peer_sig_alg_present(const htls_context_t *context,uint16_t algorithm);

/* DTLS在线上使用DTLS版本号，内部仍以TLS版本号表示协商结果。 */
static uint16_t htls_handshake_wire_version(const htls_context_t *context,uint16_t version)
{
    if((context!=NULL) && context->flags.dtls)
    {
        switch(version)
        {
        case HTLS_VERSION_TLS13:
        case HTLS_VERSION_TLS12:
            return HTLS_DTLS_VERSION_1_2;
        case HTLS_VERSION_TLS11:
        case HTLS_VERSION_TLS10:
            return 0xFEFF;
        default:
            break;
        }
    }
    return version;
}

static uint16_t htls_handshake_tls_version(const htls_context_t *context,uint16_t version)
{
    if((context!=NULL) && context->flags.dtls)
    {
        switch(version)
        {
        case HTLS_DTLS_VERSION_1_3:
            return HTLS_VERSION_TLS13;
        case HTLS_DTLS_VERSION_1_2:
            return HTLS_VERSION_TLS12;
        case 0xFEFF:
            return HTLS_VERSION_TLS11;
        default:
            break;
        }
    }
    return version;
}

/* supported_versions扩展在DTLS1.3中使用DTLS版本号。 */
static uint16_t htls_supported_version_wire(const htls_context_t *context,uint16_t tls_version)
{
    if((context!=NULL) && context->flags.dtls13)
    {
        if(tls_version==HTLS_VERSION_TLS13)
        {
            return HTLS_DTLS_VERSION_1_3;
        }
        if(tls_version==HTLS_VERSION_TLS12)
        {
            return HTLS_DTLS_VERSION_1_2;
        }
    }
    return tls_version;
}

static bool htls_supported_version_matches(const htls_context_t *context,uint16_t wire_version,uint16_t tls_version)
{
    return wire_version==htls_supported_version_wire(context,tls_version);
}

static bool htls_alpn_is_offered(const htls_context_t *context,const uint8_t *protocol,size_t protocol_length)
{
    if((context==NULL) || (protocol==NULL) || (protocol_length==0))
    {
        return false;
    }
    if((context->htls_tls_config.alpn_protocols==NULL) || (context->htls_tls_config.alpn_protocol_count==0))
    {
        return false;
    }
    for(size_t i=0; i<context->htls_tls_config.alpn_protocol_count; i++)
    {
        if(context->htls_tls_config.alpn_protocols[i]==NULL)
        {
            continue;
        }
        size_t configured_length=strlen(context->htls_tls_config.alpn_protocols[i]);
        if((configured_length==protocol_length) && (memcmp(context->htls_tls_config.alpn_protocols[i],protocol,protocol_length)==0))
        {
            return true;
        }
    }
    return false;
}

/* RFC 7301 3.1：严格解析客户端ALPN协议列表并在配置ALPN时要求命中。 */
static bool htls_parse_alpn_offer(htls_context_t *context,const uint8_t *ext_data,size_t ext_length)
{
    htls_reader_t alpn_reader;
    htls_reader_init(&alpn_reader,ext_data,ext_length);
    uint16_t list_length=htls_reader_u16(&alpn_reader);
    if(!alpn_reader.flags.ok || !htls_extension_vector_valid(list_length,ext_length,2,0)
            || (list_length==0))
    {
        htls_set_error(context,HTLS_ERROR_DECODE);
        return false;
    }
    bool configured=(context->htls_tls_config.alpn_protocols!=NULL)
                    && (context->htls_tls_config.alpn_protocol_count>0);
    bool matched=false;
    while(alpn_reader.htls_tls_offset<alpn_reader.htls_tls_length)
    {
        uint8_t protocol_length=htls_reader_u8(&alpn_reader);
        if(!alpn_reader.flags.ok || (protocol_length==0))
        {
            htls_set_error(context,HTLS_ERROR_DECODE);
            return false;
        }
        const uint8_t *protocol=htls_reader_bytes(&alpn_reader,protocol_length);
        if(!alpn_reader.flags.ok || (protocol==NULL))
        {
            htls_set_error(context,HTLS_ERROR_DECODE);
            return false;
        }
        if(configured && !matched)
        {
            for(size_t j=0; j<context->htls_tls_config.alpn_protocol_count; j++)
            {
                if(context->htls_tls_config.alpn_protocols[j]==NULL)
                {
                    continue;
                }
                size_t configured_length=strlen(context->htls_tls_config.alpn_protocols[j]);
                if((configured_length==protocol_length)
                        && (memcmp(context->htls_tls_config.alpn_protocols[j],protocol,protocol_length)==0))
                {
                    memcpy(context->alpn_protocol,protocol,protocol_length);
                    context->alpn_protocol[protocol_length]='\0';
                    matched=true;
                    break;
                }
            }
        }
    }
    if(!alpn_reader.flags.ok || (alpn_reader.htls_tls_offset!=alpn_reader.htls_tls_length))
    {
        htls_set_error(context,HTLS_ERROR_DECODE);
        return false;
    }
    if(configured && !matched)
    {
        htls_set_error(context,HTLS_ERROR_NO_APPLICATION_PROTOCOL);
        return false;
    }
    return true;
}

/* RFC 7301 3.1：服务端选中的ALPN必须恰好包含一个客户端提供的协议。 */
static bool htls_parse_alpn_selection(htls_context_t *context,const uint8_t *ext_data,size_t ext_length)
{
    htls_reader_t alpn_reader;
    htls_reader_init(&alpn_reader,ext_data,ext_length);
    uint16_t list_length=htls_reader_u16(&alpn_reader);
    if(!alpn_reader.flags.ok || !htls_extension_vector_valid(list_length,ext_length,2,0)
            || (list_length<2))
    {
        htls_set_error(context,HTLS_ERROR_DECODE);
        return false;
    }
    uint8_t protocol_length=htls_reader_u8(&alpn_reader);
    if(!alpn_reader.flags.ok || (protocol_length==0)
            || (((size_t)protocol_length+1)!=(size_t)list_length))
    {
        htls_set_error(context,HTLS_ERROR_DECODE);
        return false;
    }
    const uint8_t *protocol=htls_reader_bytes(&alpn_reader,protocol_length);
    if(!alpn_reader.flags.ok || (protocol==NULL)
            || (alpn_reader.htls_tls_offset!=alpn_reader.htls_tls_length))
    {
        htls_set_error(context,HTLS_ERROR_DECODE);
        return false;
    }
    if(!htls_alpn_is_offered(context,protocol,protocol_length))
    {
        htls_set_error(context,HTLS_ERROR_ILLEGAL_PARAMETER);
        return false;
    }
    memcpy(context->alpn_protocol,protocol,protocol_length);
    context->alpn_protocol[protocol_length]='\0';
    return true;
}

static size_t htls_handshake_header_length(const htls_context_t *context)
{
    return ((context!=NULL) && context->flags.dtls && !context->flags.dtls13)?HTLS_DTLS_HANDSHAKE_HEADER_LENGTH:4;
}

static int htls_handshake_need(htls_context_t *context)
{
    for(;;)
    {
        size_t header_length=htls_handshake_header_length(context);
        if(context->handshake_length >= header_length)
        {
            size_t message_length=((size_t)context->handshake_buffer[1]<<16)|((size_t)context->handshake_buffer[2]<<8)|context->handshake_buffer[3];
            if(message_length > (context->handshake_capacity-header_length))
            {
                return htls_protocol_fail(context,HTLS_ERROR_HANDSHAKE_TOO_LARGE);
            }
            if(context->handshake_length >= (header_length+message_length))
            {
                return 0;
            }
        }
        int result=htls_pump(context);
        if(result != 0)
        {
            return result;
        }
    }
}

static int htls_handshake_peek(htls_context_t *context,uint8_t *type,const uint8_t **body,size_t *body_length,size_t *total_length)
{
    int result=htls_handshake_need(context);
    if(result != 0)
    {
        return result;
    }
    size_t header_length=htls_handshake_header_length(context);
    size_t message_length=((size_t)context->handshake_buffer[1]<<16)|((size_t)context->handshake_buffer[2]<<8)|context->handshake_buffer[3];
    *type=context->handshake_buffer[0];
    *body=context->handshake_buffer+header_length;
    *body_length=message_length;
    *total_length=header_length+message_length;
    return 0;
}

static void htls_handshake_drop(htls_context_t *context,size_t total_length)
{
    if(context->handshake_length > total_length)
    {
        memmove(context->handshake_buffer,context->handshake_buffer+total_length,context->handshake_length-total_length);
    }
    context->handshake_length-=total_length;
    htls_ops_metric_add(context,HTLS_OPS_METRIC_MESSAGES_RECEIVED,1);
    if(context->flags.dtls)
    {
        /* 已处理对端flight，开始记录本端下一个flight以便重传。 */
        htls_dtls_flight_reset(context);
    }
}

static bool htls_parse_status_request_extensions(htls_context_t *context,const uint8_t *ext_data,size_t ext_length)
{
    if((context==NULL) || (ext_data==NULL) || (ext_length<5) || (ext_data[0]!=1))
    {
        return false;
    }
    size_t offset=1;
    uint16_t responder_length=(uint16_t)(((uint16_t)ext_data[offset]<<8)|ext_data[offset+1]);
    offset+=2;
    if((offset+responder_length+2)>ext_length)
    {
        return false;
    }
    offset+=responder_length;
    uint16_t extensions_length=(uint16_t)(((uint16_t)ext_data[offset]<<8)|ext_data[offset+1]);
    offset+=2;
    if((offset+extensions_length)>ext_length)
    {
        return false;
    }
    context->flags.ocsp_stapling_requested=true;
    if(extensions_length>0)
    {
        const uint8_t *extensions=ext_data+offset;
        static const uint8_t ocsp_nonce_oid[]={0x2b,0x06,0x01,0x05,0x05,0x07,0x30,0x01,0x02};
        if((extensions_length<15) || (extensions[0]!=0x30))
        {
            return false;
        }
        size_t sequence_length=extensions[1];
        if((sequence_length+2)>extensions_length)
        {
            return false;
        }
        if((extensions[2]!=0x06) || (extensions[3]!=sizeof(ocsp_nonce_oid))
                || (memcmp(extensions+4,ocsp_nonce_oid,sizeof(ocsp_nonce_oid))!=0))
        {
            return true;
        }
        if((extensions_length<15) || (extensions[13]!=0x04))
        {
            return false;
        }
        size_t nonce_length=extensions[14];
        if((15+nonce_length)>extensions_length)
        {
            return false;
        }
        if(nonce_length>0)
        {
            if((context->htls_tls_ocsp_nonce==NULL) || (nonce_length>context->htls_tls_ocsp_nonce_capacity))
            {
                return false;
            }
            memcpy(context->htls_tls_ocsp_nonce,extensions+15,nonce_length);
        }
        context->htls_tls_ocsp_nonce_length=nonce_length;
    }
    return true;
}

/*
 * 静态ECDH服务端准备：证书必须是EC证书，配置的EC私钥必须与证书公钥匹配。
 * 返回证书曲线，并记录证书中的静态ECDH公钥。
 */
static bool htls_server_static_ecdh_ready(htls_context_t *context,uint16_t *named_curve)
{
    if((context==NULL) || (named_curve==NULL)
            || (context->certificate_key_type!=HTLS_CERTIFICATE_KEY_EC)
            || ((context->htls_tls_config.hsm_key==NULL)
                && ((context->htls_tls_config.ec_private_key==NULL)
                    || (context->htls_tls_config.ec_private_key_length==0))))
    {
        return false;
    }
    const uint8_t *leaf=context->htls_tls_config.certificate;
    size_t leaf_length=context->htls_tls_config.certificate_length;
    if((context->htls_tls_config.certificate_chain!=NULL) && (context->htls_tls_config.certificate_chain_count>0))
    {
        leaf=context->htls_tls_config.certificate_chain[0].der;
        leaf_length=context->htls_tls_config.certificate_chain[0].length;
    }
    if(context->suite_info!=NULL)
    {
        hx509_signature_algorithm_t signature_algorithm=hx509_signature_algorithm_get(leaf,leaf_length);
        bool signature_ok=(context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_ECDH_ECDSA_STATIC)
                          ?htls_certificate_signature_is_ecdsa(signature_algorithm)
                          :htls_certificate_signature_is_rsa(signature_algorithm);
        if(!signature_ok)
        {
            return false;
        }
    }
    uint16_t cert_curve=0;
    uint8_t cert_public[67];
    size_t cert_public_length=0;
    if(!htls_certificate_ec_public_key(leaf,leaf_length,&cert_curve,cert_public,&cert_public_length)
            || (cert_curve==0)
            || ((context->certificate_ec_named_curve!=0) && (context->certificate_ec_named_curve!=cert_curve)))
    {
        htls_secure_zero(cert_public,sizeof(cert_public));
        return false;
    }
    bool matches=true;
    if(context->htls_tls_config.hsm_key==NULL)
    {
        uint8_t derived_public[67];
        size_t derived_public_length=0;
        if(!htls_ec_public_from_private(cert_curve,context->htls_tls_config.ec_private_key,
                                        context->htls_tls_config.ec_private_key_length,
                                        derived_public,&derived_public_length))
        {
            htls_secure_zero(cert_public,sizeof(cert_public));
            htls_secure_zero(derived_public,sizeof(derived_public));
            return false;
        }
        matches=(derived_public_length==cert_public_length)
                && htls_ct_equal(derived_public,cert_public,derived_public_length);
        htls_secure_zero(derived_public,sizeof(derived_public));
    }
    if(!matches || (cert_public_length>sizeof(context->ec_public_state.public_key.htls_tls_data)))
    {
        htls_secure_zero(cert_public,sizeof(cert_public));
        return false;
    }
    memcpy(context->ec_public_state.public_key.htls_tls_data,cert_public,cert_public_length);
    context->ec_public_state.public_key.htls_tls_length=cert_public_length;
    htls_secure_zero(cert_public,sizeof(cert_public));
    *named_curve=cert_curve;
    return true;
}

/*
 * 静态DH服务端准备：证书必须为DH证书且签名类型匹配套件，配置私钥需与证书公钥一致。
 */
static bool htls_server_static_dh_ready(htls_context_t *context,uint8_t key_exchange)
{
    if((context==NULL)
            || (context->certificate_key_type!=HTLS_CERTIFICATE_KEY_DH)
            || ((context->htls_tls_config.hsm_key==NULL)
                && ((context->htls_tls_config.dh_private_key==NULL)
                    || (context->htls_tls_config.dh_private_key_length==0))))
    {
        return false;
    }
    const uint8_t *leaf=context->htls_tls_config.certificate;
    size_t leaf_length=context->htls_tls_config.certificate_length;
    if((context->htls_tls_config.certificate_chain!=NULL) && (context->htls_tls_config.certificate_chain_count>0))
    {
        leaf=context->htls_tls_config.certificate_chain[0].der;
        leaf_length=context->htls_tls_config.certificate_chain[0].length;
    }
    hx509_signature_algorithm_t signature_algorithm=hx509_signature_algorithm_get(leaf,leaf_length);
    bool signature_ok=(key_exchange==HTLS_KEY_EXCHANGE_DH_RSA_STATIC)
                      ?htls_certificate_signature_is_rsa(signature_algorithm)
                      :htls_certificate_signature_is_dsa(signature_algorithm);
    hasn1_file_pem_object_t certificate_object;
    if(!signature_ok
            || !hasn1_file_pem_parse_object(leaf,leaf_length,"CERTIFICATE",&certificate_object,NULL,NULL)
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
    const uint8_t *dh_prime=NULL;
    size_t dh_prime_length=0;
    const uint8_t *dh_generator=NULL;
    size_t dh_generator_length=0;
    const uint8_t *dh_public=NULL;
    size_t dh_public_length=0;
    if(!htls_certificate_dh_public_key_from_object(&key_object,&dh_prime,&dh_prime_length,
            &dh_generator,&dh_generator_length,&dh_public,&dh_public_length))
    {
        return false;
    }
    if(!htls_dh_setup_static_private(context,dh_prime,dh_prime_length,dh_generator,dh_generator_length,
                                     context->htls_tls_config.dh_private_key,
                                     context->htls_tls_config.dh_private_key_length))
    {
        return false;
    }
    return htls_dh_verify_private_public(context,dh_public,dh_public_length);
}

static bool htls_parse_client_hello(htls_context_t *context,const uint8_t *body,size_t body_length)
{
    context->flags.srtp_negotiated=false;
    context->srtp_selected_profile=0;
    context->srtp_negotiated_mki_length=0;
    context->peer_certificate_key_types_mismatch=false;
    context->peer_gost_sig_capabilities=0;
    htls_reset_certificate_type_negotiation(context);
    htls_reader_t reader;
    htls_reader_init(&reader,body,body_length);
    uint16_t wire_version=htls_reader_u16(&reader);
    uint16_t version=htls_handshake_tls_version(context,wire_version);
    if(!reader.flags.ok || (version < context->min_version))
    {
        htls_set_error(context,HTLS_ERROR_PROTOCOL_VERSION);
        return false;
    }
    {
        uint16_t negotiated_version=version;
        if(negotiated_version>context->max_version)
        {
            negotiated_version=context->max_version;
        }
        if(negotiated_version<context->min_version)
        {
            htls_set_error(context,HTLS_ERROR_PROTOCOL_VERSION);
            return false;
        }
        context->negotiated_version=negotiated_version;
        context->client_hello_version=wire_version;
    }
    const uint8_t *random=htls_reader_bytes(&reader,sizeof(context->client_random));
    if(random==NULL)
    {
        return false;
    }
    memcpy(context->client_random,random,sizeof(context->client_random));

    uint8_t session_id_length=htls_reader_u8(&reader);
    const uint8_t *session_id=htls_reader_bytes(&reader,session_id_length);
    if(!reader.flags.ok || (session_id_length>32) || ((session_id_length>0) && (session_id==NULL)))
    {
        return false;
    }
    context->session_id_length=session_id_length;
    if(session_id_length>0)
    {
        memcpy(context->session_id,session_id,session_id_length);
        htls_ops_note_resume_offered(context);
    }
    if(context->flags.dtls)
    {
        uint8_t cookie_length=htls_reader_u8(&reader);
        const uint8_t *cookie=htls_reader_bytes(&reader,cookie_length);
        if(!reader.flags.ok || ((cookie_length>0) && (cookie==NULL))
                || (cookie_length>HTLS_DTLS_COOKIE_MAX_LENGTH)
                || (context->dtls_state==NULL))
        {
            return false;
        }
        context->dtls_state->cookie_length=cookie_length;
        if(cookie_length>0)
        {
            memcpy(context->dtls_state->htls_dtls_cookie,cookie,cookie_length);
        }
    }
    uint16_t cipher_list_length=htls_reader_u16(&reader);
    const uint8_t *cipher_list=htls_reader_bytes(&reader,cipher_list_length);
    if(!reader.flags.ok || (cipher_list==NULL) || ((cipher_list_length%2)!=0))
    {
        return false;
    }
    {
        bool has_fallback_scsv=false;
        bool has_renegotiation_scsv=false;
        for(size_t i=0; (i+1)<cipher_list_length; i+=2)
        {
            uint16_t suite=(uint16_t)(((uint16_t)cipher_list[i]<<8)|cipher_list[i+1]);
            if(suite==0x5600)
            {
                has_fallback_scsv=true;
            }
            if(suite==0x00FF)
            {
                has_renegotiation_scsv=true;
            }
        }
        context->flags.reneg_client_supported=has_renegotiation_scsv;
        if(has_fallback_scsv && (context->max_version>version))
        {
            htls_set_error(context,HTLS_ERROR_PROTOCOL);
            return false;
        }
    }

    uint8_t compression_length=htls_reader_u8(&reader);
    const uint8_t *compression_methods=htls_reader_bytes(&reader,compression_length);
    if(!reader.flags.ok || ((compression_length>0) && (compression_methods==NULL)))
    {
        return false;
    }
    bool null_compression_supported=false;
    for(size_t i=0; i<compression_length; i++)
    {
        if(compression_methods[i]==0)
        {
            null_compression_supported=true;
        }
    }
    if(!null_compression_supported)
    {
        htls_set_error(context,HTLS_ERROR_PROTOCOL);
        return false;
    }

    uint16_t offered_curves[32];
    size_t offered_curve_count=0;
    bool offered_ffdhe2048=false;
    bool offered_ffdhe3072=false;
    bool offered_ffdhe4096=false;
    bool offered_ffdhe6144=false;
    bool offered_ffdhe8192=false;
    bool has_supported_groups=false;
    bool supports_rsa_sha1=false;
    bool supports_rsa_sha256=false;
    bool supports_rsa_sha384=false;
    bool supports_rsa_sha512=false;
    bool supports_ecdsa_sha1=false;
    bool supports_ecdsa_sha256=false;
    bool supports_ecdsa_sha384=false;
    bool supports_ecdsa_sha512=false;
    bool supports_rsa_pss_sha256=false;
    bool supports_rsa_pss_sha384=false;
    bool supports_rsa_pss_sha512=false;
    bool supports_rsa_pss_pss_sha256=false;
    bool supports_rsa_pss_pss_sha384=false;
    bool supports_rsa_pss_pss_sha512=false;
    bool supports_ed25519=false;
    bool supports_ed448=false;
    bool supports_pq=false;
    bool supports_gost256=false;
    bool supports_gost512=false;
    bool has_ec_point_formats=false;
    bool supports_uncompressed=false;
    bool has_signature_algorithms_extension=false;
    bool reneg_ext_seen=false;
    bool has_srp_username=false;
    bool supports_dsa=false;
    bool supports_dsa_sha1=false;
    bool supports_dsa_sha256=false;
    bool reneg_previous_ems=context->flags.renegotiating && context->flags.use_extended_master_secret;
    context->flags.use_extended_master_secret=false;
    context->flags.peer_encrypt_then_mac=false;
    context->flags.encrypt_then_mac=false;
    bool has_server_type_extension=false;
    bool has_client_type_extension=false;
    const uint8_t *peer_server_certificate_types=NULL;
    size_t peer_server_certificate_type_count=0;
    const uint8_t *peer_client_certificate_types=NULL;
    size_t peer_client_certificate_type_count=0;
    size_t extensions_remaining=reader.htls_tls_length-reader.htls_tls_offset;
    if(extensions_remaining==1)
    {
        htls_set_error(context,HTLS_ERROR_DECODE);
        return false;
    }
    if(extensions_remaining>=2)
    {
        uint16_t extensions_length=htls_reader_u16(&reader);
        const uint8_t *extensions=htls_reader_bytes(&reader,extensions_length);
        if(!reader.flags.ok || (extensions==NULL))
        {
            htls_set_error(context,HTLS_ERROR_DECODE);
            return false;
        }
        htls_reader_t ext_reader;
        htls_reader_init(&ext_reader,extensions,extensions_length);
        uint16_t custom_seen[8];
        size_t custom_seen_count=0;
        uint64_t known_seen=0;
        while(ext_reader.htls_tls_offset+4 <= ext_reader.htls_tls_length)
        {
            uint16_t ext_type=htls_reader_u16(&ext_reader);
            uint16_t ext_length=htls_reader_u16(&ext_reader);
            const uint8_t *ext_data=htls_reader_bytes(&ext_reader,ext_length);
            if(!ext_reader.flags.ok || (ext_data==NULL))
            {
                break;
            }
            if(!htls_extension_mark_known(&known_seen,ext_type))
            {
                htls_set_error(context,HTLS_ERROR_ILLEGAL_PARAMETER);
                return false;
            }
            if((ext_type==HTLS_EXTENSION_EXTENDED_MASTER_SECRET) && (context->negotiated_version>=HTLS_VERSION_TLS10))
                {
                    if(ext_length!=0)
                    {
                        htls_set_error(context,HTLS_ERROR_ILLEGAL_PARAMETER);
                        return false;
                    }
                    context->flags.use_extended_master_secret=true;
                }
                else if((ext_type==HTLS_EXTENSION_ENCRYPT_THEN_MAC) && (context->negotiated_version>=HTLS_VERSION_TLS10))
                {
                    if(ext_length!=0)
                    {
                        htls_set_error(context,HTLS_ERROR_ILLEGAL_PARAMETER);
                        return false;
                    }
                    context->flags.peer_encrypt_then_mac=true;
                }
                else if(ext_type==5)
                {
                    if(!htls_parse_status_request_extensions(context,ext_data,ext_length))
                    {
                        htls_set_error(context,HTLS_ERROR_DECODE);
                        return false;
                    }
                }
                else if(ext_type==18)
                {
                    if(ext_length!=0)
                    {
                        htls_set_error(context,HTLS_ERROR_ILLEGAL_PARAMETER);
                        return false;
                    }
                    context->flags.sct_requested=true;
                }
                else if(ext_type==HTLS_EXTENSION_SERVER_NAME)
                {
                    htls_reader_t sni_reader;
                    htls_reader_init(&sni_reader,ext_data,ext_length);
                    uint16_t server_name_list_length=htls_reader_u16(&sni_reader);
                    if(!htls_extension_vector_valid(server_name_list_length,ext_length,2,0))
                    {
                        htls_set_error(context,HTLS_ERROR_DECODE);
                        return false;
                    }
                    while(sni_reader.htls_tls_offset+3<=sni_reader.htls_tls_length)
                    {
                        uint8_t name_type=htls_reader_u8(&sni_reader);
                        uint16_t name_length=htls_reader_u16(&sni_reader);
                        const uint8_t *name=htls_reader_bytes(&sni_reader,name_length);
                        if(!sni_reader.flags.ok || (name==NULL))
                        {
                            break;
                        }
                        if((name_type==0) && (name_length>0) && (name_length<sizeof(context->server_name)))
                        {
                            memcpy(context->server_name,name,name_length);
                            context->server_name[name_length]='\0';
                            context->flags.server_name_set=true;
                            break;
                        }
                    }
                }
                else if((ext_type==35) && (context->ticket_state!=NULL))
                {
                    context->flags.ticket_requested=true;
                    context->client_ticket_length=ext_length;
                    if(context->client_ticket_length>sizeof(context->client_ticket))
                    {
                        context->client_ticket_length=sizeof(context->client_ticket);
                    }
                    memcpy(context->client_ticket,ext_data,context->client_ticket_length);
                    htls_ops_note_resume_offered(context);
                }
                else if(ext_type==HTLS_EXTENSION_ALPN)
                {
                    if(!htls_parse_alpn_offer(context,ext_data,ext_length))
                    {
                        return false;
                    }
                }
                else if(ext_type==HTLS_EXTENSION_SUPPORTED_GROUPS)
                {
                    has_supported_groups=true;
                    htls_reader_t group_reader;
                    htls_reader_init(&group_reader,ext_data,ext_length);
                    uint16_t group_list_length=htls_reader_u16(&group_reader);
                    if(!htls_extension_vector_valid(group_list_length,ext_length,2,2))
                    {
                        htls_set_error(context,HTLS_ERROR_DECODE);
                        return false;
                    }
                    while(group_reader.htls_tls_offset+2 <= group_reader.htls_tls_length)
                    {
                        uint16_t group=htls_reader_u16(&group_reader);
                        if(group==HTLS_FFDHE2048)
                        {
                            offered_ffdhe2048=true;
                        }
                        else if(group==HTLS_FFDHE3072)
                        {
                            offered_ffdhe3072=true;
                        }
                        else if(group==HTLS_FFDHE4096)
                        {
                            offered_ffdhe4096=true;
                        }
                        else if(group==HTLS_FFDHE6144)
                        {
                            offered_ffdhe6144=true;
                        }
                        else if(group==HTLS_FFDHE8192)
                        {
                            offered_ffdhe8192=true;
                        }
                        if((htls_ec_field_bytes(group)!=0)
                                && (group!=HTLS_NAMED_CURVE_BRAINPOOLP256R1_TLS13)
                                && (group!=HTLS_NAMED_CURVE_BRAINPOOLP384R1_TLS13)
                                && (group!=HTLS_NAMED_CURVE_BRAINPOOLP512R1_TLS13)
                                && (offered_curve_count<(sizeof(offered_curves)/sizeof(offered_curves[0]))))
                        {
                            offered_curves[offered_curve_count++]=group;
                        }
                    }
                }
                else if(ext_type==HTLS_EXTENSION_USE_SRTP)
                {
                    if(!context->flags.dtls || context->flags.quic)
                    {
                        htls_set_error(context,HTLS_ERROR_ILLEGAL_PARAMETER);
                        return false;
                    }
                    if((context->srtp_profile_count>0)
                            && !htls_srtp_parse_offer(context,ext_data,ext_length))
                    {
                        return false;
                    }
                }
                else if(ext_type==HTLS_EXTENSION_SRP)
                {
                    size_t username_length=(ext_length>0)?ext_data[0]:0;
                    if((ext_length<2) || (username_length==0) || ((username_length+1)!=(size_t)ext_length)
                            || !htls_srp_server_set_username(context,ext_data+1,username_length))
                    {
                        htls_set_error(context,HTLS_ERROR_UNKNOWN_PSK_IDENTITY);
                        return false;
                    }
                    has_srp_username=true;
                }
                else if(ext_type==HTLS_EXTENSION_POST_HANDSHAKE_AUTH)
                {
                    if(ext_length!=0)
                    {
                        htls_set_error(context,HTLS_ERROR_ILLEGAL_PARAMETER);
                        return false;
                    }
                    context->flags.tls13_pha_offered=true;
                }
                else if(ext_type==HTLS_EXTENSION_SIGNATURE_ALGORITHMS)
                {
                    has_signature_algorithms_extension=true;
                    htls_reader_t algorithm_reader;
                    htls_reader_init(&algorithm_reader,ext_data,ext_length);
                    uint16_t algorithm_list_length=htls_reader_u16(&algorithm_reader);
                    if(!htls_extension_vector_valid(algorithm_list_length,ext_length,2,2))
                    {
                        htls_set_error(context,HTLS_ERROR_DECODE);
                        return false;
                    }
                    while(algorithm_reader.htls_tls_offset+2 <= algorithm_reader.htls_tls_length)
                    {
                        uint16_t algorithm=htls_reader_u16(&algorithm_reader);
                        if(algorithm==HTLS_SIGNATURE_ALGORITHM_RSA_SHA1)
                        {
                            supports_rsa_sha1=true;
                        }
                        if(algorithm==HTLS_SIGNATURE_ALGORITHM_RSA_SHA256)
                        {
                            supports_rsa_sha256=true;
                        }
                        if(algorithm==HTLS_SIGNATURE_ALGORITHM_RSA_SHA384)
                        {
                            supports_rsa_sha384=true;
                        }
                        if(algorithm==HTLS_SIGNATURE_ALGORITHM_RSA_SHA512)
                        {
                            supports_rsa_sha512=true;
                        }
                        if(algorithm==HTLS_SIGNATURE_ALGORITHM_ECDSA_SHA1)
                        {
                            supports_ecdsa_sha1=true;
                        }
                        if((algorithm==HTLS_SIGNATURE_ALGORITHM_DSA_SHA1)
                                || (algorithm==HTLS_SIGNATURE_ALGORITHM_DSA_SHA256)
                                || (algorithm==HTLS_SIGNATURE_ALGORITHM_DSA_SHA384)
                                || (algorithm==HTLS_SIGNATURE_ALGORITHM_DSA_SHA512))
                        {
                            supports_dsa=true;
                            supports_dsa_sha1=supports_dsa_sha1 || (algorithm==HTLS_SIGNATURE_ALGORITHM_DSA_SHA1);
                            supports_dsa_sha256=supports_dsa_sha256 || (algorithm==HTLS_SIGNATURE_ALGORITHM_DSA_SHA256);
                        }
                        if(algorithm==HTLS_SIGNATURE_ALGORITHM_ECDSA_SHA256)
                        {
                            supports_ecdsa_sha256=true;
                        }
                        if(algorithm==HTLS_SIGNATURE_ALGORITHM_ECDSA_SHA384)
                        {
                            supports_ecdsa_sha384=true;
                        }
                        if(algorithm==HTLS_SIGNATURE_ALGORITHM_ECDSA_SHA512)
                        {
                            supports_ecdsa_sha512=true;
                        }
                        if(algorithm==HTLS_SIGNATURE_ALGORITHM_RSA_PSS_RSAE_SHA256)
                        {
                            supports_rsa_pss_sha256=true;
                        }
                        if(algorithm==HTLS_SIGNATURE_ALGORITHM_RSA_PSS_RSAE_SHA384)
                        {
                            supports_rsa_pss_sha384=true;
                        }
                        if(algorithm==HTLS_SIGNATURE_ALGORITHM_RSA_PSS_RSAE_SHA512)
                        {
                            supports_rsa_pss_sha512=true;
                        }
                        if(algorithm==HTLS_SIGNATURE_ALGORITHM_RSA_PSS_PSS_SHA256)
                        {
                            supports_rsa_pss_pss_sha256=true;
                        }
                        if(algorithm==HTLS_SIGNATURE_ALGORITHM_RSA_PSS_PSS_SHA384)
                        {
                            supports_rsa_pss_pss_sha384=true;
                        }
                        if(algorithm==HTLS_SIGNATURE_ALGORITHM_RSA_PSS_PSS_SHA512)
                        {
                            supports_rsa_pss_pss_sha512=true;
                        }
                        if(algorithm==HTLS_SIGNATURE_ALGORITHM_ED25519)
                        {
                            supports_ed25519=true;
                        }
                        if(algorithm==HTLS_SIGNATURE_ALGORITHM_ED448)
                        {
                            supports_ed448=true;
                        }
                        if(algorithm==HTLS_SIGNATURE_ALGORITHM_GOST_2012_256)
                        {
                            supports_gost256=true;
                        }
                        if(algorithm==HTLS_SIGNATURE_ALGORITHM_GOST_2012_512)
                        {
                            supports_gost512=true;
                        }
                        if(htls_pq_from_tls_scheme(algorithm)!=HTLS_PQ_SIGNATURE_ALGORITHM_NONE)
                        {
                            supports_pq=true;
                        }
                    }
                }
                else if(ext_type==HTLS_EXTENSION_MAX_FRAGMENT_LENGTH)
                {
                    if(ext_length==1)
                    {
                        uint8_t code=ext_data[0];
                        size_t size=htls_max_fragment_length_size(code);
                        if(size!=0)
                        {
                            context->peer_max_fragment_length_code=code;
                            if(size<context->peer_max_record_size)
                            {
                                context->peer_max_record_size=size;
                            }
                        }
                    }
                }
                else if(ext_type==HTLS_EXTENSION_RECORD_SIZE_LIMIT)
                {
                    if(ext_length==2)
                    {
                        htls_reader_t record_size_reader;
                        htls_reader_init(&record_size_reader,ext_data,ext_length);
                        uint16_t record_size_limit=htls_reader_u16(&record_size_reader);
                        if(record_size_reader.flags.ok && (record_size_limit>=64) && (record_size_limit<=HTLS_MAX_PLAINTEXT))
                        {
                            context->peer_max_record_size=record_size_limit;
                            context->flags.peer_record_size_limit_set=true;
                        }
                    }
                }
                else if(ext_type==HTLS_EXTENSION_EC_POINT_FORMATS)
                {
                    has_ec_point_formats=true;
                    htls_reader_t format_reader;
                    htls_reader_init(&format_reader,ext_data,ext_length);
                    uint8_t format_list_length=htls_reader_u8(&format_reader);
                    if(!format_reader.flags.ok
                            || !htls_extension_vector_valid(format_list_length,ext_length,1,1))
                    {
                        htls_set_error(context,HTLS_ERROR_DECODE);
                        return false;
                    }
                    while(format_reader.htls_tls_offset < format_reader.htls_tls_length)
                    {
                        uint8_t format=htls_reader_u8(&format_reader);
                        if(format==0)
                        {
                            supports_uncompressed=true;
                        }
                        else if((format==1) || (format==2))
                        {
                            context->peer_supports_compressed=true;
                        }
                    }
                    context->peer_point_formats_set=true;
                    context->peer_supports_uncompressed=supports_uncompressed;
                }
                else if((ext_type==HTLS_EXTENSION_SERVER_CERTIFICATE_TYPE)
                        || (ext_type==HTLS_EXTENSION_CLIENT_CERTIFICATE_TYPE))
                {
                    const uint8_t *certificate_types=NULL;
                    size_t certificate_type_count=0;
                    if(!htls_certificate_type_extension_parse_list(ext_data,ext_length,
                            &certificate_types,&certificate_type_count))
                    {
                        htls_set_error(context,HTLS_ERROR_DECODE);
                        return false;
                    }
                    if(ext_type==HTLS_EXTENSION_SERVER_CERTIFICATE_TYPE)
                    {
                        has_server_type_extension=true;
                        peer_server_certificate_types=certificate_types;
                        peer_server_certificate_type_count=certificate_type_count;
                    }
                    else
                    {
                        has_client_type_extension=true;
                        peer_client_certificate_types=certificate_types;
                        peer_client_certificate_type_count=certificate_type_count;
                    }
                }
                else if(ext_type==HTLS_EXTENSION_RENEGOTIATION_INFO)
                {
                    reneg_ext_seen=true;
                    if(context->flags.renegotiating)
                    {
                        if((ext_length!=13) || (ext_data[0]!=12)
                                || !context->flags.reneg_client_verify_set
                                || (memcmp(ext_data+1,context->reneg_client_verify,12)!=0))
                        {
                            /* RFC5746 4.3：重协商ClientHello必须携带正确的client verify_data。 */
                            htls_set_error(context,HTLS_ERROR_PROTOCOL);
                            return false;
                        }
                        context->flags.reneg_client_supported=true;
                    }
                    else
                    {
                        if((ext_length!=1) || (ext_data[0]!=0))
                        {
                            /* RFC5746 4.1：首次握手的renegotiated_connection必须为空。 */
                            htls_set_error(context,HTLS_ERROR_PROTOCOL);
                            return false;
                        }
                        context->flags.reneg_client_supported=true;
                    }
                }
                else
                {
                    int custom_result=htls_custom_extension_parse_message(context,HTLS_CUSTOM_EXTENSION_CLIENT_HELLO,ext_type,ext_data,ext_length);
                    if(custom_result<0)
                    {
                        htls_set_error(context,HTLS_ERROR_PROTOCOL);
                        return false;
                    }
                    if(custom_result>0)
                    {
                        for(size_t i=0;i<custom_seen_count;i++)
                        {
                            if(custom_seen[i]==ext_type)
                            {
                                htls_set_error(context,HTLS_ERROR_PROTOCOL);
                                return false;
                            }
                        }
                        if(custom_seen_count<sizeof(custom_seen)/sizeof(custom_seen[0]))
                        {
                            custom_seen[custom_seen_count++]=ext_type;
                        }
                        htls_custom_extension_mark_offered(context,ext_type);
                    }
                }
            }
        if(!htls_extensions_finish(context,&ext_reader,&reader))
        {
            return false;
        }
    }
    htls_server_reconcile_certificate_types(context,
            has_server_type_extension,peer_server_certificate_types,peer_server_certificate_type_count,
            has_client_type_extension,peer_client_certificate_types,peer_client_certificate_type_count);

    if(context->flags.renegotiating && !reneg_ext_seen)
    {
        /* RFC5746 4.4：重协商必须携带renegotiation_info扩展，仅SCSV不足。 */
        htls_set_error(context,HTLS_ERROR_PROTOCOL);
        return false;
    }
    if(context->flags.renegotiating && (context->flags.use_extended_master_secret!=reneg_previous_ems))
    {
        /* RFC7627 5.3：重协商必须继承原会话的EMS状态。 */
        htls_set_error(context,HTLS_ERROR_PROTOCOL);
        return false;
    }

    uint8_t signature_key_types=0;
    if(supports_ecdsa_sha256 || supports_ecdsa_sha384 || supports_ecdsa_sha512)
    {
        signature_key_types|=HTLS_CERTIFICATE_KEY_MASK_EC;
    }
    if(supports_ed25519)
    {
        signature_key_types|=HTLS_CERTIFICATE_KEY_MASK_ED25519;
    }
    if(supports_ed448)
    {
        signature_key_types|=HTLS_CERTIFICATE_KEY_MASK_ED448;
    }
    if(supports_pq)
    {
        signature_key_types|=HTLS_CERTIFICATE_KEY_MASK_PQ;
    }
    if(supports_rsa_pss_pss_sha256 || supports_rsa_pss_pss_sha384 || supports_rsa_pss_pss_sha512)
    {
        signature_key_types|=HTLS_CERTIFICATE_KEY_MASK_RSA_PSS;
    }
    if(supports_rsa_sha256 || supports_rsa_sha384 || supports_rsa_sha512
            || supports_rsa_pss_sha256 || supports_rsa_pss_sha384 || supports_rsa_pss_sha512)
    {
        signature_key_types|=HTLS_CERTIFICATE_KEY_MASK_RSA;
    }
    if(supports_gost256 || supports_gost512)
    {
        signature_key_types|=HTLS_CERTIFICATE_KEY_MASK_GOST;
    }
    context->peer_gost_sig_capabilities=(uint8_t)((supports_gost256?(HTLS_GOST_SIG_CAP_GC256A|HTLS_GOST_SIG_CAP_GC256B|HTLS_GOST_SIG_CAP_GC256C|HTLS_GOST_SIG_CAP_GC256D):0)
            |(supports_gost512?(HTLS_GOST_SIG_CAP_GC512A|HTLS_GOST_SIG_CAP_GC512B|HTLS_GOST_SIG_CAP_GC512C|HTLS_GOST_SIG_CAP_512_TEST):0));

    uint8_t cipher_key_types=0;
    bool static_rsa_offered=false;
    bool static_ecdh_offered=false;
    bool static_dh_offered=false;
    for(size_t i=0; (i+1)<cipher_list_length; i+=2)
    {
        uint16_t suite=(uint16_t)(((uint16_t)cipher_list[i]<<8)|cipher_list[i+1]);
        if(!htls_cipher_suite_supported(suite) || !htls_cipher_suite_allowed(context,suite))
        {
            continue;
        }
        const htls_cipher_suite_info_t *info=htls_cipher_suite_info_get(suite);
        if((info==NULL) || info->flags.tls13)
        {
            continue;
        }
        if(info->key_exchange==HTLS_KEY_EXCHANGE_ECDHE_ECDSA)
        {
            cipher_key_types|=HTLS_CERTIFICATE_KEY_MASK_EC
                              |HTLS_CERTIFICATE_KEY_MASK_ED25519
                              |HTLS_CERTIFICATE_KEY_MASK_ED448;
        }
        else if(htls_key_exchange_is_static_ecdh(info->key_exchange))
        {
            /* 静态ECDH使用EC证书中的静态公钥，证书签名算法不受握手签名约束。 */
            cipher_key_types|=HTLS_CERTIFICATE_KEY_MASK_EC;
            static_ecdh_offered=true;
        }
        else if(htls_key_exchange_is_static_dh(info->key_exchange))
        {
            /* 静态DH使用DH证书中的静态公钥，证书签名算法不受握手签名约束。 */
            cipher_key_types|=HTLS_CERTIFICATE_KEY_MASK_DH;
            static_dh_offered=true;
        }
        else if(info->key_exchange==HTLS_KEY_EXCHANGE_GOST)
        {
            cipher_key_types|=HTLS_CERTIFICATE_KEY_MASK_GOST;
        }
        else if((info->key_exchange==HTLS_KEY_EXCHANGE_ECDHE_RSA)
                || (info->key_exchange==HTLS_KEY_EXCHANGE_DHE_RSA))
        {
            cipher_key_types|=HTLS_CERTIFICATE_KEY_MASK_RSA
                              |HTLS_CERTIFICATE_KEY_MASK_RSA_PSS;
        }
        else if(info->key_exchange==HTLS_KEY_EXCHANGE_RSA_PSK)
        {
            cipher_key_types|=HTLS_CERTIFICATE_KEY_MASK_RSA;
        }
        else if(info->key_exchange==HTLS_KEY_EXCHANGE_SRP_RSA)
        {
            cipher_key_types|=HTLS_CERTIFICATE_KEY_MASK_RSA;
        }
        else if(info->key_exchange==HTLS_KEY_EXCHANGE_RSA)
        {
            cipher_key_types|=HTLS_CERTIFICATE_KEY_MASK_RSA;
            static_rsa_offered=true;
        }
    }
    uint8_t peer_certificate_key_types=0;
    if(signature_key_types==0)
    {
        peer_certificate_key_types=cipher_key_types;
    }
    else
    {
        peer_certificate_key_types=(uint8_t)(signature_key_types & cipher_key_types);
        if(static_rsa_offered)
        {
            /* 静态RSA密钥交换不使用签名算法扩展约束证书公钥类型。 */
            peer_certificate_key_types|=HTLS_CERTIFICATE_KEY_MASK_RSA;
        }
        if(static_ecdh_offered)
        {
            /* 静态ECDH只要求EC证书，证书签名算法不参与握手签名协商。 */
            peer_certificate_key_types|=HTLS_CERTIFICATE_KEY_MASK_EC;
        }
        if(static_dh_offered)
        {
            /* 静态DH只要求DH证书，证书签名算法不参与握手签名协商。 */
            peer_certificate_key_types|=HTLS_CERTIFICATE_KEY_MASK_DH;
        }
        if((peer_certificate_key_types==0) && (cipher_key_types!=0))
        {
            /* 有可用密码套件但无可兼容证书，显式标记失败。 */
            context->peer_certificate_key_types_mismatch=true;
        }
    }
    context->peer_certificate_key_types=peer_certificate_key_types;

#if HTLS_ENABLE_INTERNAL_TEST_API
    if(context->forced_dh_group_valid)
    {
        /* 测试/显式配置优先。 */
    }
    else
#endif
    if(offered_ffdhe2048)
    {
        context->dh_server_group=HTLS_FFDHE2048;
    }
    else if(offered_ffdhe3072)
    {
        context->dh_server_group=HTLS_FFDHE3072;
    }
    else if(offered_ffdhe4096)
    {
        context->dh_server_group=HTLS_FFDHE4096;
    }
    else if(offered_ffdhe6144)
    {
        context->dh_server_group=HTLS_FFDHE6144;
    }
    else if(offered_ffdhe8192)
    {
        context->dh_server_group=HTLS_FFDHE8192;
    }

    if((context->htls_tls_config.sni_callback!=NULL) && context->flags.server_name_set)
    {
        if(!context->htls_tls_config.sni_callback(context,context->server_name,context->htls_tls_config.sni_usr))
        {
            htls_set_error(context,HTLS_ERROR_BAD_CERTIFICATE);
            return false;
        }
    }

    if(htls_session_ticket_enabled(&context->htls_tls_config) && context->flags.ticket_requested && (context->client_ticket_length>0))
    {
        htls_session_entry_t entry;
        if(htls_ticket_decrypt(context,context->client_ticket,context->client_ticket_length,&entry))
        {
            bool offered=false;
            for(size_t i=0; (i+1)<cipher_list_length; i+=2)
            {
                uint16_t suite=(uint16_t)(((uint16_t)cipher_list[i]<<8)|cipher_list[i+1]);
                if(suite==entry.cipher_suite)
                {
                    offered=true;
                    break;
                }
            }
            if(offered
                    && htls_cipher_suite_supported(entry.cipher_suite)
                    && htls_cipher_suite_allowed(context,entry.cipher_suite)
                    && htls_cipher_suite_setup(context,entry.cipher_suite)
                    && htls_negotiate_encrypt_then_mac(context,entry.cipher_suite,context->flags.peer_encrypt_then_mac)
                    && (context->flags.use_extended_master_secret==entry.flags.use_extended_master_secret)
                    && htls_session_revocation_valid(context,&entry)
                    && htls_session_entry_binding_matches(context,&entry))
            {
                context->flags.resuming=true;
                /* RFC 5077：票据恢复时回显客户端ClientHello中的Session ID。 */
                context->resume_cipher_suite=entry.cipher_suite;
                context->resume_prf_hash=entry.prf_hash;
                memcpy(context->resume_master_secret,entry.master_secret,sizeof(context->resume_master_secret));
                context->flags.resume_use_extended_master_secret=entry.flags.use_extended_master_secret;
                context->flags.use_extended_master_secret=entry.flags.use_extended_master_secret;
                return true;
            }
        }
    }

    if((context->htls_tls_config.session_cache!=NULL) && (context->session_id_length>0))
    {
        htls_session_entry_t entry;
        if(htls_session_cache_get_by_id(context->htls_tls_config.session_cache,context->session_id,context->session_id_length,&entry)
                && entry.flags.valid)
        {
            bool offered=false;
            for(size_t i=0; (i+1)<cipher_list_length; i+=2)
            {
                uint16_t suite=(uint16_t)(((uint16_t)cipher_list[i]<<8)|cipher_list[i+1]);
                if(suite==entry.cipher_suite)
                {
                    offered=true;
                    break;
                }
            }
            if(offered
                    && htls_cipher_suite_supported(entry.cipher_suite)
                    && htls_cipher_suite_allowed(context,entry.cipher_suite)
                    && htls_cipher_suite_setup(context,entry.cipher_suite)
                    && htls_negotiate_encrypt_then_mac(context,entry.cipher_suite,context->flags.peer_encrypt_then_mac)
                    && (context->flags.use_extended_master_secret==entry.flags.use_extended_master_secret)
                    && htls_session_revocation_valid(context,&entry)
                    && htls_session_entry_binding_matches(context,&entry))
            {
                context->flags.resuming=true;
                context->resume_cipher_suite=entry.cipher_suite;
                context->resume_prf_hash=entry.prf_hash;
                memcpy(context->resume_master_secret,entry.master_secret,sizeof(context->resume_master_secret));
                context->flags.resume_use_extended_master_secret=entry.flags.use_extended_master_secret;
                context->flags.use_extended_master_secret=entry.flags.use_extended_master_secret;
                return true;
            }
        }
    }

    bool server_has_certificate=((context->htls_tls_config.certificate!=NULL)
                                 && (context->htls_tls_config.certificate_length>0))
                                || ((context->htls_tls_config.certificate_chain!=NULL)
                                    && (context->htls_tls_config.certificate_chain_count>0));
    bool anonymous_only=false;
    for(size_t i=0; (i<context->htls_tls_config.cipher_suite_count) && (context->htls_tls_config.cipher_suites!=NULL); i++)
    {
        const htls_cipher_suite_info_t *info=htls_cipher_suite_info_get(context->htls_tls_config.cipher_suites[i]);
        if((info==NULL) || !htls_key_exchange_is_anonymous(info->key_exchange))
        {
            anonymous_only=false;
            break;
        }
        anonymous_only=true;
    }
    if(anonymous_only)
    {
        /* 仅配置匿名套件时不使用证书，也不发送Certificate。 */
        context->certificate_key_type=HTLS_CERTIFICATE_KEY_NONE;
        context->flags.certificate_is_ec=false;
        context->certificate_ec_named_curve=0;
        context->certificate_pq_algorithm=HTLS_PQ_SIGNATURE_ALGORITHM_NONE;
        memset(&context->certificate_pss,0,sizeof(context->certificate_pss));
    }
    else if(server_has_certificate
            || (context->htls_tls_config.srp_verifier_callback==NULL))
    {
        if(!htls_context_apply_server_certificate(context,context->flags.server_name_set?context->server_name:NULL,false))
        {
            return false;
        }
    }
    else
    {
        /* 纯SRP_SHA服务端无需证书。 */
        context->certificate_key_type=HTLS_CERTIFICATE_KEY_NONE;
        context->flags.certificate_is_ec=false;
        context->certificate_ec_named_curve=0;
        context->certificate_pq_algorithm=HTLS_PQ_SIGNATURE_ALGORITHM_NONE;
        memset(&context->certificate_pss,0,sizeof(context->certificate_pss));
    }

    if((context->negotiated_version>=HTLS_VERSION_TLS12) && !has_signature_algorithms_extension)
    {
        /* RFC5246：未发送signature_algorithms时按SHA1处理。 */
        supports_rsa_sha1=true;
        supports_ecdsa_sha1=true;
        supports_dsa=true;
        supports_dsa_sha1=true;
    }
    if(context->negotiated_version<=HTLS_VERSION_TLS11)
    {
        /* TLS1.0/1.1没有signature_algorithms扩展，按传统规则接受签名算法。 */
        supports_rsa_sha256=true;
        supports_rsa_sha384=true;
        supports_rsa_sha512=true;
        supports_ecdsa_sha256=true;
        supports_ecdsa_sha384=true;
        supports_ecdsa_sha512=true;
        supports_rsa_pss_sha256=true;
        supports_rsa_pss_sha384=true;
        supports_rsa_pss_sha512=true;
        supports_rsa_pss_pss_sha256=true;
        supports_rsa_pss_pss_sha384=true;
        supports_rsa_pss_pss_sha512=true;
        supports_ed25519=true;
        supports_ed448=true;
        supports_dsa=true;
        supports_dsa_sha1=true;
        has_ec_point_formats=false;
        if(offered_curve_count==0)
        {
            offered_curves[0]=HTLS_NAMED_CURVE_SECP256R1;
            offered_curve_count=1;
        }
    }

    uint16_t selected=0;
    uint16_t selected_curve=0;
    for(size_t i=0; (i+1)<cipher_list_length; i+=2)
    {
        uint16_t suite=(uint16_t)(((uint16_t)cipher_list[i]<<8)|cipher_list[i+1]);
        if(!htls_cipher_suite_supported(suite) || !htls_cipher_suite_allowed(context,suite))
        {
            continue;
        }
        const htls_cipher_suite_info_t *info=htls_cipher_suite_info_get(suite);
        if((info==NULL) || info->flags.tls13)
        {
            continue;
        }
        if(((info->key_exchange==HTLS_KEY_EXCHANGE_DHE_RSA) || (info->key_exchange==HTLS_KEY_EXCHANGE_DHE_DSS) || (info->key_exchange==HTLS_KEY_EXCHANGE_DHE_PSK) || (info->key_exchange==HTLS_KEY_EXCHANGE_DH_ANON))
                && (context->negotiated_version>=HTLS_VERSION_TLS12)
                && has_supported_groups
                && !offered_ffdhe2048 && !offered_ffdhe3072 && !offered_ffdhe4096
                && !offered_ffdhe6144 && !offered_ffdhe8192)
        {
            /* RFC7919：客户端声明了组列表但未包含FFDHE组时不得选择FFDHE。 */
            continue;
        }
#if !HTLS_ENABLE_INSECURE_MTE
        /* 安全构建只支持EtM CBC；对端不支持EtM时继续尝试下一个套件（PSK套件同样适用）。 */
        if((info->htls_tls_protection==HTLS_PROTECTION_CBC) && !context->flags.peer_encrypt_then_mac)
        {
            continue;
        }
#else
        if((info->htls_tls_protection==HTLS_PROTECTION_CBC)
                && (context->htls_tls_config.encrypt_then_mac==HTLS_ETM_REQUIRE)
                && !context->flags.peer_encrypt_then_mac)
        {
            continue;
        }
#endif
        if((info->key_exchange==HTLS_KEY_EXCHANGE_PSK) || (info->key_exchange==HTLS_KEY_EXCHANGE_ECDHE_PSK)
                || (info->key_exchange==HTLS_KEY_EXCHANGE_DHE_PSK)
                || (info->key_exchange==HTLS_KEY_EXCHANGE_RSA_PSK))
        {
            if(!htls_tls_config_has_psk(&context->htls_tls_config))
            {
                continue;
            }
            if((info->key_exchange==HTLS_KEY_EXCHANGE_RSA_PSK)
                    && (context->certificate_key_type!=HTLS_CERTIFICATE_KEY_RSA))
            {
                continue;
            }
            if(info->key_exchange==HTLS_KEY_EXCHANGE_ECDHE_PSK)
            {
                if(offered_curve_count==0)
                {
                    if(context->negotiated_version<=HTLS_VERSION_TLS11)
                    {
                        offered_curves[0]=HTLS_NAMED_CURVE_SECP256R1;
                        offered_curve_count=1;
                    }
                    else
                    {
                        continue;
                    }
                }
                selected_curve=offered_curves[0];
                if(has_ec_point_formats && !supports_uncompressed)
                {
                    continue;
                }
            }
            selected=suite;
            break;
        }
        if((info->key_exchange==HTLS_KEY_EXCHANGE_SRP)
                || (info->key_exchange==HTLS_KEY_EXCHANGE_SRP_RSA)
                || (info->key_exchange==HTLS_KEY_EXCHANGE_SRP_DSS))
        {
            if((context->negotiated_version<HTLS_VERSION_TLS12) || !has_srp_username
                    || (context->srp_state==NULL))
            {
                continue;
            }
            if(info->key_exchange==HTLS_KEY_EXCHANGE_SRP_RSA)
            {
                if((context->certificate_key_type!=HTLS_CERTIFICATE_KEY_RSA)
                        && (context->certificate_key_type!=HTLS_CERTIFICATE_KEY_RSA_PSS))
                {
                    continue;
                }
                uint16_t scheme=0;
                if(context->certificate_key_type==HTLS_CERTIFICATE_KEY_RSA_PSS)
                {
                    if(supports_rsa_pss_pss_sha256)
                    {
                        scheme=HTLS_SIGNATURE_ALGORITHM_RSA_PSS_PSS_SHA256;
                    }
                    else if(supports_rsa_pss_pss_sha384)
                    {
                        scheme=HTLS_SIGNATURE_ALGORITHM_RSA_PSS_PSS_SHA384;
                    }
                    else if(supports_rsa_pss_pss_sha512)
                    {
                        scheme=HTLS_SIGNATURE_ALGORITHM_RSA_PSS_PSS_SHA512;
                    }
                }
                else if(supports_rsa_sha256)
                {
                    scheme=HTLS_SIGNATURE_ALGORITHM_RSA_SHA256;
                }
                else if(supports_rsa_sha384)
                {
                    scheme=HTLS_SIGNATURE_ALGORITHM_RSA_SHA384;
                }
                else if(supports_rsa_sha512)
                {
                    scheme=HTLS_SIGNATURE_ALGORITHM_RSA_SHA512;
                }
                else if(supports_rsa_sha1)
                {
                    scheme=HTLS_SIGNATURE_ALGORITHM_RSA_SHA1;
                }
                if(scheme==0)
                {
                    continue;
                }
                context->selected_signature_algorithm=scheme;
            }
            else if(info->key_exchange==HTLS_KEY_EXCHANGE_SRP_DSS)
            {
                if((context->certificate_key_type!=HTLS_CERTIFICATE_KEY_DSA) || !supports_dsa)
                {
                    continue;
                }
                context->selected_signature_algorithm=HTLS_SIGNATURE_ALGORITHM_DSA_SHA256;
            }
            selected=suite;
            break;
        }
        if(htls_key_exchange_is_static_dh(info->key_exchange))
        {
            if(!htls_server_static_dh_ready(context,info->key_exchange))
            {
                continue;
            }
            selected=suite;
            break;
        }
        if(htls_key_exchange_is_static_ecdh(info->key_exchange))
        {
            /* 静态ECDH：曲线由服务端证书决定，客户端必须在supported_groups中声明该曲线。 */
            if((offered_curve_count==0) || (has_ec_point_formats && !supports_uncompressed))
            {
                continue;
            }
            uint16_t static_curve=0;
            if(!htls_server_static_ecdh_ready(context,&static_curve))
            {
                continue;
            }
            bool curve_offered=false;
            for(size_t j=0; j<offered_curve_count; j++)
            {
                if(offered_curves[j]==static_curve)
                {
                    curve_offered=true;
                    break;
                }
            }
            if(!curve_offered)
            {
                continue;
            }
            selected_curve=static_curve;
            selected=suite;
            break;
        }
        if(htls_key_exchange_is_anonymous(info->key_exchange))
        {
            if(info->key_exchange==HTLS_KEY_EXCHANGE_ECDH_ANON)
            {
                if(offered_curve_count==0)
                {
                    continue;
                }
                if(has_ec_point_formats && !supports_uncompressed)
                {
                    continue;
                }
                selected_curve=offered_curves[0];
            }
            selected=suite;
            break;
        }
        if(info->key_exchange==HTLS_KEY_EXCHANGE_DHE_DSS)
        {
            if((context->certificate_key_type!=HTLS_CERTIFICATE_KEY_DSA) || !supports_dsa)
            {
                continue;
            }
            if(context->negotiated_version<=HTLS_VERSION_TLS11)
            {
                context->selected_signature_algorithm=HTLS_SIGNATURE_ALGORITHM_DSA_SHA1;
            }
            else if(supports_dsa_sha256)
            {
                context->selected_signature_algorithm=HTLS_SIGNATURE_ALGORITHM_DSA_SHA256;
            }
            else if(supports_dsa_sha1)
            {
                context->selected_signature_algorithm=HTLS_SIGNATURE_ALGORITHM_DSA_SHA1;
            }
            else
            {
                continue;
            }
            selected=suite;
            break;
        }
        if(info->key_exchange==HTLS_KEY_EXCHANGE_GOST)
        {
            if((context->certificate_key_type!=HTLS_CERTIFICATE_KEY_GOST_256)
                    && (context->certificate_key_type!=HTLS_CERTIFICATE_KEY_GOST_512))
            {
                continue;
            }
            selected=suite;
            break;
        }
        if(info->key_exchange==HTLS_KEY_EXCHANGE_ECDHE_ECDSA)
        {
            if(context->certificate_key_type==HTLS_CERTIFICATE_KEY_EC)
            {
                if(offered_curve_count==0)
                {
                    continue;
                }
                selected_curve=offered_curves[0];
                bool signature_matches=supports_ecdsa_sha256 || supports_ecdsa_sha384
                                       || supports_ecdsa_sha512 || supports_ecdsa_sha1;
                if(!signature_matches)
                {
                    continue;
                }
                if(((context->certificate_ec_named_curve==HTLS_NAMED_CURVE_SECP384R1)
                        || (context->certificate_ec_named_curve==HTLS_NAMED_CURVE_BRAINPOOLP384R1))
                        && supports_ecdsa_sha384)
                {
                    context->selected_signature_algorithm=HTLS_SIGNATURE_ALGORITHM_ECDSA_SHA384;
                }
                else if(((context->certificate_ec_named_curve==HTLS_NAMED_CURVE_SECP521R1)
                         || (context->certificate_ec_named_curve==HTLS_NAMED_CURVE_BRAINPOOLP512R1))
                        && supports_ecdsa_sha512)
                {
                    context->selected_signature_algorithm=HTLS_SIGNATURE_ALGORITHM_ECDSA_SHA512;
                }
                else if(supports_ecdsa_sha256)
                {
                    context->selected_signature_algorithm=HTLS_SIGNATURE_ALGORITHM_ECDSA_SHA256;
                }
                else if(supports_ecdsa_sha384)
                {
                    context->selected_signature_algorithm=HTLS_SIGNATURE_ALGORITHM_ECDSA_SHA384;
                }
                else if(supports_ecdsa_sha512)
                {
                    context->selected_signature_algorithm=HTLS_SIGNATURE_ALGORITHM_ECDSA_SHA512;
                }
                else if(supports_ecdsa_sha1)
                {
                    context->selected_signature_algorithm=HTLS_SIGNATURE_ALGORITHM_ECDSA_SHA1;
                }
                else
                {
                    continue;
                }
            }
            else if(context->certificate_key_type==HTLS_CERTIFICATE_KEY_ED25519)
            {
                if(!supports_ed25519)
                {
                    continue;
                }
                context->selected_signature_algorithm=HTLS_SIGNATURE_ALGORITHM_ED25519;
            }
            else if(context->certificate_key_type==HTLS_CERTIFICATE_KEY_ED448)
            {
                if(!supports_ed448)
                {
                    continue;
                }
                context->selected_signature_algorithm=HTLS_SIGNATURE_ALGORITHM_ED448;
            }
            else
            {
                continue;
            }
        }
        else
        {
            if((context->certificate_key_type!=HTLS_CERTIFICATE_KEY_RSA)
                    && (context->certificate_key_type!=HTLS_CERTIFICATE_KEY_RSA_PSS))
            {
                continue;
            }
            if((info->key_exchange==HTLS_KEY_EXCHANGE_RSA)
                    && (context->certificate_key_type==HTLS_CERTIFICATE_KEY_RSA_PSS))
            {
                continue;
            }
        }
        if((info->key_exchange==HTLS_KEY_EXCHANGE_ECDHE_RSA) || (info->key_exchange==HTLS_KEY_EXCHANGE_ECDHE_ECDSA))
        {
            if((info->key_exchange==HTLS_KEY_EXCHANGE_ECDHE_RSA)
                    || (context->certificate_key_type!=HTLS_CERTIFICATE_KEY_EC))
            {
                selected_curve=offered_curve_count>0?offered_curves[0]:0;
            }
            if(selected_curve==0)
            {
                continue;
            }
            if(has_ec_point_formats && !supports_uncompressed)
            {
                continue;
            }
        }
        if((info->key_exchange==HTLS_KEY_EXCHANGE_ECDHE_RSA) || (info->key_exchange==HTLS_KEY_EXCHANGE_DHE_RSA))
        {
            bool rsa_only_sha1=(!supports_rsa_pss_sha256 && !supports_rsa_pss_sha384 && !supports_rsa_pss_sha512
                                && !supports_rsa_sha256 && !supports_rsa_sha384 && !supports_rsa_sha512
                                && supports_rsa_sha1);
            if(rsa_only_sha1)
            {
                context->selected_signature_algorithm=HTLS_SIGNATURE_ALGORITHM_RSA_SHA1;
            }
            else if(context->certificate_key_type==HTLS_CERTIFICATE_KEY_RSA_PSS)
            {
                uint16_t scheme=0;
                if(context->certificate_pss.flags.has_parameters)
                {
                    if((context->certificate_pss.htls_tls_hash==HPSS_HASH_SHA256) && supports_rsa_pss_pss_sha256)
                    {
                        scheme=HTLS_SIGNATURE_ALGORITHM_RSA_PSS_PSS_SHA256;
                    }
                    else if((context->certificate_pss.htls_tls_hash==HPSS_HASH_SHA384) && supports_rsa_pss_pss_sha384)
                    {
                        scheme=HTLS_SIGNATURE_ALGORITHM_RSA_PSS_PSS_SHA384;
                    }
                    else if((context->certificate_pss.htls_tls_hash==HPSS_HASH_SHA512) && supports_rsa_pss_pss_sha512)
                    {
                        scheme=HTLS_SIGNATURE_ALGORITHM_RSA_PSS_PSS_SHA512;
                    }
                }
                else
                {
                    if(supports_rsa_pss_pss_sha256)
                    {
                        scheme=HTLS_SIGNATURE_ALGORITHM_RSA_PSS_PSS_SHA256;
                    }
                    else if(supports_rsa_pss_pss_sha384)
                    {
                        scheme=HTLS_SIGNATURE_ALGORITHM_RSA_PSS_PSS_SHA384;
                    }
                    else if(supports_rsa_pss_pss_sha512)
                    {
                        scheme=HTLS_SIGNATURE_ALGORITHM_RSA_PSS_PSS_SHA512;
                    }
                }
                if(scheme==0)
                {
                    continue;
                }
                context->selected_signature_algorithm=scheme;
            }
            else if(context->htls_tls_config.rsa_signature==HTLS_RSA_SIGNATURE_PSS)
            {
                if(supports_rsa_pss_sha256)
                {
                    context->selected_signature_algorithm=HTLS_SIGNATURE_ALGORITHM_RSA_PSS_RSAE_SHA256;
                }
                else if(supports_rsa_pss_sha384)
                {
                    context->selected_signature_algorithm=HTLS_SIGNATURE_ALGORITHM_RSA_PSS_RSAE_SHA384;
                }
                else if(supports_rsa_pss_sha512)
                {
                    context->selected_signature_algorithm=HTLS_SIGNATURE_ALGORITHM_RSA_PSS_RSAE_SHA512;
                }
                else
                {
                    continue;
                }
            }
            else if(context->htls_tls_config.rsa_signature==HTLS_RSA_SIGNATURE_AUTO)
            {
                if(supports_rsa_pss_sha256)
                {
                    context->selected_signature_algorithm=HTLS_SIGNATURE_ALGORITHM_RSA_PSS_RSAE_SHA256;
                }
                else if(supports_rsa_pss_sha384)
                {
                    context->selected_signature_algorithm=HTLS_SIGNATURE_ALGORITHM_RSA_PSS_RSAE_SHA384;
                }
                else if(supports_rsa_pss_sha512)
                {
                    context->selected_signature_algorithm=HTLS_SIGNATURE_ALGORITHM_RSA_PSS_RSAE_SHA512;
                }
                else if(supports_rsa_sha256)
                {
                    context->selected_signature_algorithm=HTLS_SIGNATURE_ALGORITHM_RSA_SHA256;
                }
                else if(supports_rsa_sha384)
                {
                    context->selected_signature_algorithm=HTLS_SIGNATURE_ALGORITHM_RSA_SHA384;
                }
                else if(supports_rsa_sha512)
                {
                    context->selected_signature_algorithm=HTLS_SIGNATURE_ALGORITHM_RSA_SHA512;
                }
                else
                {
                    continue;
                }
            }
            else
            {
                if(supports_rsa_sha256)
                {
                    context->selected_signature_algorithm=HTLS_SIGNATURE_ALGORITHM_RSA_SHA256;
                }
                else if(supports_rsa_sha384)
                {
                    context->selected_signature_algorithm=HTLS_SIGNATURE_ALGORITHM_RSA_SHA384;
                }
                else if(supports_rsa_sha512)
                {
                    context->selected_signature_algorithm=HTLS_SIGNATURE_ALGORITHM_RSA_SHA512;
                }
                else
                {
                    continue;
                }
            }
        }
#if HTLS_ENABLE_INTERNAL_TEST_API
        if(context->forced_signature_algorithm!=0)
        {
            context->selected_signature_algorithm=context->forced_signature_algorithm;
        }
#endif
        selected=suite;
        break;
    }
    if(selected==0)
    {
        htls_set_error(context,HTLS_ERROR_NO_CIPHER);
        return false;
    }
    bool setup_ok=htls_cipher_suite_setup(context,selected);
    bool etm_ok=setup_ok && htls_negotiate_encrypt_then_mac(context,selected,context->flags.peer_encrypt_then_mac);
    if(!setup_ok)
    {
        htls_set_error(context,HTLS_ERROR_NO_CIPHER);
        return false;
    }
    if(!etm_ok)
    {
        htls_set_error(context,HTLS_ERROR_NO_CIPHER);
        return false;
    }
    context->ec_named_curve=selected_curve;
    return true;
}

static bool htls_client_offered_cipher_suite(const htls_context_t *context,uint16_t suite)
{
    for(size_t i=0; i<context->offered_cipher_suite_count; i++)
    {
        if(context->offered_cipher_suites[i]==suite)
        {
            return true;
        }
    }
    return false;
}

static bool htls_parse_server_hello(htls_context_t *context,const uint8_t *body,size_t body_length)
{
    context->flags.srtp_negotiated=false;
    context->srtp_selected_profile=0;
    context->srtp_negotiated_mki_length=0;
    htls_reset_certificate_type_negotiation(context);
    htls_reader_t reader;
    htls_reader_init(&reader,body,body_length);
    uint16_t version=htls_handshake_tls_version(context,htls_reader_u16(&reader));
    if(!reader.flags.ok || (version < context->min_version) || (version > context->max_version))
    {
        htls_set_error(context,HTLS_ERROR_PROTOCOL);
        return false;
    }
    context->negotiated_version=version;
    const uint8_t *random=htls_reader_bytes(&reader,sizeof(context->server_random));
    if(random==NULL)
    {
        return false;
    }
    if((context->max_version>=HTLS_VERSION_TLS13) && (version<HTLS_VERSION_TLS13)
            && htls_tls13_downgrade_marker_present(random))
    {
        /* RFC 8446 4.1.3：客户端检测到降级标记必须拒绝。 */
        htls_set_error(context,HTLS_ERROR_PROTOCOL);
        return false;
    }
    memcpy(context->server_random,random,sizeof(context->server_random));

    uint8_t session_id_length=htls_reader_u8(&reader);
    const uint8_t *session_id=htls_reader_bytes(&reader,session_id_length);
    if(!reader.flags.ok || (session_id_length>32) || ((session_id_length>0) && (session_id==NULL)))
    {
        htls_set_error(context,HTLS_ERROR_DECODE);
        return false;
    }
    bool session_id_matches=context->flags.resume_requested
                            && (context->session_id_length==session_id_length)
                            && (session_id_length>0)
                            && (memcmp(context->session_id,session_id,session_id_length)==0);
    context->session_id_length=session_id_length;
    if(session_id_length>0)
    {
        memcpy(context->session_id,session_id,session_id_length);
    }
    uint16_t suite=htls_reader_u16(&reader);
    uint8_t compression=htls_reader_u8(&reader);
    if(!reader.flags.ok)
    {
        htls_set_error(context,HTLS_ERROR_DECODE);
        return false;
    }
    if((compression!=0) || !htls_cipher_suite_supported(suite)
            || !htls_cipher_suite_allowed(context,suite)
            || !htls_client_offered_cipher_suite(context,suite))
    {
        /* RFC 5246 7.4.1.3：服务端选中的套件必须是客户端提供的。 */
        htls_set_error(context,HTLS_ERROR_ILLEGAL_PARAMETER);
        return false;
    }
    if(!htls_cipher_suite_setup(context,suite))
    {
        htls_set_error(context,HTLS_ERROR_NO_CIPHER);
        return false;
    }
    context->flags.resuming=session_id_matches && (suite==context->resume_cipher_suite);
    if(context->flags.resuming)
    {
        memcpy(context->master_secret,context->resume_master_secret,sizeof(context->master_secret));
    }

    bool reneg_previous_ems=context->flags.renegotiating && context->flags.use_extended_master_secret;
    context->flags.use_extended_master_secret=false;
    context->flags.encrypt_then_mac=false;
    bool has_server_type_extension=false;
    bool has_client_type_extension=false;
    size_t extensions_remaining=reader.htls_tls_length-reader.htls_tls_offset;
    if(extensions_remaining==1)
    {
        htls_set_error(context,HTLS_ERROR_DECODE);
        return false;
    }
    if(extensions_remaining>=2)
    {
        uint16_t extensions_length=htls_reader_u16(&reader);
        const uint8_t *extensions=htls_reader_bytes(&reader,extensions_length);
        if(!reader.flags.ok || (extensions==NULL))
        {
            htls_set_error(context,HTLS_ERROR_DECODE);
            return false;
        }
        {
            htls_reader_t ext_reader;
            htls_reader_init(&ext_reader,extensions,extensions_length);
            uint16_t custom_seen[8];
            size_t custom_seen_count=0;
            bool reneg_ext_seen=false;
            while(ext_reader.htls_tls_offset+4 <= ext_reader.htls_tls_length)
            {
                size_t extension_offset=ext_reader.htls_tls_offset;
                uint16_t ext_type=htls_reader_u16(&ext_reader);
                uint16_t ext_length=htls_reader_u16(&ext_reader);
                const uint8_t *ext_data=htls_reader_bytes(&ext_reader,ext_length);
                if(!ext_reader.flags.ok || (ext_data==NULL))
                {
                    break;
                }
                if(htls_extension_duplicate_before(extensions,extension_offset,ext_type))
                {
                    htls_set_error(context,HTLS_ERROR_ILLEGAL_PARAMETER);
                    return false;
                }
                if(!htls_extension_offered(context,ext_type))
                {
                    htls_set_error(context,HTLS_ERROR_UNSUPPORTED_EXTENSION);
                    return false;
                }
                if((ext_type==HTLS_EXTENSION_EXTENDED_MASTER_SECRET) && (context->negotiated_version>=HTLS_VERSION_TLS10))
                {
                    if(ext_length!=0)
                    {
                        htls_set_error(context,HTLS_ERROR_ILLEGAL_PARAMETER);
                        return false;
                    }
                    context->flags.use_extended_master_secret=true;
                }
                else if((ext_type==HTLS_EXTENSION_ENCRYPT_THEN_MAC) && (context->negotiated_version>=HTLS_VERSION_TLS10))
                {
                    if(ext_length!=0)
                    {
                        htls_set_error(context,HTLS_ERROR_ILLEGAL_PARAMETER);
                        return false;
                    }
                    context->flags.encrypt_then_mac=true;
                }
                else if(ext_type==HTLS_EXTENSION_RECORD_SIZE_LIMIT)
                {
                    if(ext_length!=2)
                    {
                        htls_set_error(context,HTLS_ERROR_ILLEGAL_PARAMETER);
                        return false;
                    }
                    htls_reader_t record_size_reader;
                    htls_reader_init(&record_size_reader,ext_data,ext_length);
                    uint16_t record_size_limit=htls_reader_u16(&record_size_reader);
                    if(!record_size_reader.flags.ok || (record_size_limit<64) || (record_size_limit>HTLS_MAX_PLAINTEXT))
                    {
                        htls_set_error(context,HTLS_ERROR_ILLEGAL_PARAMETER);
                        return false;
                    }
                    context->peer_max_record_size=record_size_limit;
                    context->flags.peer_record_size_limit_set=true;
                }
                else if(ext_type==HTLS_EXTENSION_RENEGOTIATION_INFO)
                {
                    reneg_ext_seen=true;
                    if(context->flags.renegotiating)
                    {
                        if((ext_length!=25) || (ext_data[0]!=24)
                                || !context->flags.reneg_client_verify_set
                                || !context->flags.reneg_server_verify_set
                                || (memcmp(ext_data+1,context->reneg_client_verify,12)!=0)
                                || (memcmp(ext_data+13,context->reneg_server_verify,12)!=0))
                        {
                            /* RFC5746 4.3：ServerHello必须回显client+server verify_data。 */
                            htls_set_error(context,HTLS_ERROR_PROTOCOL);
                            return false;
                        }
                    }
                    else
                    {
                        if((ext_length!=1) || (ext_data[0]!=0))
                        {
                            htls_set_error(context,HTLS_ERROR_PROTOCOL);
                            return false;
                        }
                    }
                    context->flags.reneg_server_supported=true;
                }
                else if(ext_type==35)
                {
                    if(ext_length!=0)
                    {
                        htls_set_error(context,HTLS_ERROR_ILLEGAL_PARAMETER);
                        return false;
                    }
                    context->flags.ticket_supported=true;
                }
                else if(ext_type==HTLS_EXTENSION_USE_SRTP)
                {
                    if(!context->flags.dtls || context->flags.quic)
                    {
                        htls_set_error(context,HTLS_ERROR_ILLEGAL_PARAMETER);
                        return false;
                    }
                    if(!htls_srtp_parse_response(context,ext_data,ext_length))
                    {
                        return false;
                    }
                }
                else if(ext_type==HTLS_EXTENSION_SERVER_NAME)
                {
                    if(ext_length!=0)
                    {
                        htls_set_error(context,HTLS_ERROR_ILLEGAL_PARAMETER);
                        return false;
                    }
                }
                else if(ext_type==HTLS_EXTENSION_ALPN)
                {
                    if(!htls_parse_alpn_selection(context,ext_data,ext_length))
                    {
                        return false;
                    }
                }
                else if((ext_type==HTLS_EXTENSION_SERVER_CERTIFICATE_TYPE)
                        || (ext_type==HTLS_EXTENSION_CLIENT_CERTIFICATE_TYPE))
                {
                    if(!htls_client_parse_certificate_type_extension(context,ext_type,ext_data,ext_length))
                    {
                        return false;
                    }
                    if(ext_type==HTLS_EXTENSION_SERVER_CERTIFICATE_TYPE)
                    {
                        has_server_type_extension=true;
                    }
                    else
                    {
                        has_client_type_extension=true;
                    }
                }
                else
                {
                    if(!htls_server_extension_check(context,ext_type,HTLS_EXTENSION_MESSAGE_TLS12_SERVER_HELLO))
                    {
                        return false;
                    }
                    int custom_result=htls_custom_extension_parse_message(context,HTLS_CUSTOM_EXTENSION_SERVER_HELLO,ext_type,ext_data,ext_length);
                    if(custom_result<0)
                    {
                        htls_set_error(context,HTLS_ERROR_PROTOCOL);
                        return false;
                    }
                    if(custom_result>0)
                    {
                        for(size_t i=0;i<custom_seen_count;i++)
                        {
                            if(custom_seen[i]==ext_type)
                            {
                                htls_set_error(context,HTLS_ERROR_PROTOCOL);
                                return false;
                            }
                        }
                        if(custom_seen_count<sizeof(custom_seen)/sizeof(custom_seen[0]))
                        {
                            custom_seen[custom_seen_count++]=ext_type;
                        }
                    }
                }
            }
            if(context->flags.renegotiating && !reneg_ext_seen)
            {
                /* RFC5746 4.3：重协商ServerHello必须携带renegotiation_info。 */
                htls_set_error(context,HTLS_ERROR_PROTOCOL);
                return false;
            }
            if(!htls_extensions_finish(context,&ext_reader,&reader))
            {
                return false;
            }
        }
    }
    htls_client_finalize_certificate_types(context,has_server_type_extension,has_client_type_extension);
    if(context->flags.renegotiating && (context->flags.use_extended_master_secret!=reneg_previous_ems))
    {
        /* RFC7627 5.3：重协商必须继承原会话的EMS状态。 */
        htls_set_error(context,HTLS_ERROR_PROTOCOL);
        return false;
    }
    if(context->flags.resuming
            && (context->flags.use_extended_master_secret!=context->flags.resume_use_extended_master_secret))
    {
        /* RFC7627 5.3：恢复时ServerHello的EMS必须与缓存会话一致。 */
        htls_set_error(context,HTLS_ERROR_PROTOCOL);
        return false;
    }
    if(!htls_negotiate_encrypt_then_mac(context,suite,context->flags.encrypt_then_mac))
    {
        htls_set_error(context,HTLS_ERROR_NO_CIPHER);
        return false;
    }
    if((context->htls_tls_role==HTLS_ROLE_CLIENT) && context->flags.dtls
            && (context->srtp_profile_count>0) && !context->flags.srtp_negotiated)
    {
        htls_set_error(context,HTLS_ERROR_INSUFFICIENT_SECURITY);
        return false;
    }
    return true;
}

static bool htls_dsa_sign_config(htls_context_t *context,const uint8_t *input,size_t input_length,
                                 hx509_signature_algorithm_t algorithm,uint8_t *signature,size_t *signature_length)
{
    if((context==NULL) || (input==NULL) || (signature==NULL) || (signature_length==NULL))
    {
        return false;
    }
    const htls_tls_config_t *config=&context->htls_tls_config;
    if(config->hsm_key!=NULL)
    {
        hx509_private_key_t key;
        memset(&key,0,sizeof(key));
        key.hsm_key=config->hsm_key;
        bool ok=htls_tls_sign_key(context,algorithm,input,input_length,&key,signature,signature_length);
        hsecure_zero(&key,sizeof(key));
        return ok;
    }
    if((config->dsa_p==NULL) || (config->dsa_q==NULL) || (config->dsa_g==NULL) || (config->dsa_x==NULL)
            || (config->dsa_p_length>HDSA_MAX_P_BYTES) || (config->dsa_q_length>HDSA_MAX_Q_BYTES)
            || (config->dsa_g_length>HDSA_MAX_P_BYTES) || (config->dsa_x_length>HDSA_MAX_Q_BYTES))
    {
        return false;
    }
    hdsa_key_t dsa;
    memset(&dsa,0,sizeof(dsa));
    memcpy(dsa.p,config->dsa_p,config->dsa_p_length);
    dsa.p_length=config->dsa_p_length;
    memcpy(dsa.q,config->dsa_q,config->dsa_q_length);
    dsa.q_length=config->dsa_q_length;
    memcpy(dsa.g,config->dsa_g,config->dsa_g_length);
    dsa.g_length=config->dsa_g_length;
    memcpy(dsa.x,config->dsa_x,config->dsa_x_length);
    dsa.x_length=config->dsa_x_length;
    hx509_private_key_t key;
    memset(&key,0,sizeof(key));
    key.dsa_key=&dsa;
    bool ok=htls_tls_sign_key(context,algorithm,input,input_length,&key,signature,signature_length);
    hsecure_zero(&dsa,sizeof(dsa));
    hsecure_zero(&key,sizeof(key));
    return ok;
}

static bool htls_srp_ske_sign(htls_context_t *context,const uint8_t *params,size_t params_length,
                              uint8_t *signature,size_t *signature_length,
                              uint8_t *hash_algorithm_value,uint8_t *signature_algorithm_value)
{
    if((context==NULL) || (params==NULL) || (signature==NULL) || (signature_length==NULL)
            || (hash_algorithm_value==NULL) || (signature_algorithm_value==NULL))
    {
        return false;
    }
    uint8_t signature_input[2048];
    if((64+params_length)>sizeof(signature_input))
    {
        return false;
    }
    memcpy(signature_input,context->client_random,32);
    memcpy(signature_input+32,context->server_random,32);
    memcpy(signature_input+64,params,params_length);
    size_t input_length=64+params_length;
    if((context->suite_info!=NULL) && (context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_SRP_DSS))
    {
        if(!htls_dsa_sign_config(context,signature_input,input_length,HX509_SIGNATURE_ALGORITHM_DSA_SHA256,signature,signature_length))
        {
            return false;
        }
        *hash_algorithm_value=4;
        *signature_algorithm_value=2;
        return true;
    }
    hx509_private_key_t key;
    memset(&key,0,sizeof(key));
    if(context->htls_tls_config.hsm_key!=NULL)
    {
        key.hsm_key=context->htls_tls_config.hsm_key;
    }
    else
    {
        key.rsa_n=context->htls_tls_config.rsa_n;
        key.rsa_n_length=context->htls_tls_config.rsa_n_length;
        key.rsa_e=context->htls_tls_config.rsa_e;
        key.rsa_e_length=context->htls_tls_config.rsa_e_length;
        key.rsa_d=context->htls_tls_config.rsa_d;
        key.rsa_d_length=context->htls_tls_config.rsa_d_length;
        htls_rsa_crt_set_key(&key,&context->htls_tls_config);
        if((key.rsa_n==NULL) || (key.rsa_d==NULL))
        {
            return false;
        }
    }
    uint16_t scheme=context->selected_signature_algorithm;
    hx509_signature_algorithm_t algorithm=HX509_SIGNATURE_ALGORITHM_RSA_SHA256;
    *hash_algorithm_value=4;
    *signature_algorithm_value=1;
    if(htls_pss_scheme_is_pss(scheme))
    {
        uint8_t scheme_hash=htls_pss_hash_from_scheme(scheme);
        key.pss_hash=scheme_hash;
        key.pss_mgf1_hash=scheme_hash;
        key.pss_salt_length=hpss_hash_length(scheme_hash);
        algorithm=HX509_SIGNATURE_ALGORITHM_RSA_PSS;
        *hash_algorithm_value=HTLS_SIGNATURE_ALGORITHM_INTRINSIC_HASH;
        if(htls_pss_scheme_is_pss_pss(scheme))
        {
            *signature_algorithm_value=(scheme==HTLS_SIGNATURE_ALGORITHM_RSA_PSS_PSS_SHA384)?10:((scheme==HTLS_SIGNATURE_ALGORITHM_RSA_PSS_PSS_SHA512)?11:9);
        }
        else
        {
            *signature_algorithm_value=(scheme==HTLS_SIGNATURE_ALGORITHM_RSA_PSS_RSAE_SHA384)?5:((scheme==HTLS_SIGNATURE_ALGORITHM_RSA_PSS_RSAE_SHA512)?6:4);
        }
    }
    else if(scheme==HTLS_SIGNATURE_ALGORITHM_RSA_SHA384)
    {
        algorithm=HX509_SIGNATURE_ALGORITHM_RSA_SHA384;
        *hash_algorithm_value=5;
    }
    else if(scheme==HTLS_SIGNATURE_ALGORITHM_RSA_SHA512)
    {
        algorithm=HX509_SIGNATURE_ALGORITHM_RSA_SHA512;
        *hash_algorithm_value=6;
    }
    else if(scheme==HTLS_SIGNATURE_ALGORITHM_RSA_SHA1)
    {
        algorithm=HX509_SIGNATURE_ALGORITHM_RSA_SHA1;
        *hash_algorithm_value=2;
    }
    bool ok=htls_tls_sign_key(context,algorithm,signature_input,input_length,&key,signature,signature_length);
    htls_secure_zero(&key,sizeof(key));
    return ok;
}

static bool htls_srp_ske_verify(htls_context_t *context,const uint8_t *params,size_t params_length,
                                uint8_t hash_algorithm_value,uint8_t signature_algorithm_value,
                                const uint8_t *signature,size_t signature_length)
{
    if((context==NULL) || (params==NULL) || (signature==NULL))
    {
        return false;
    }
    uint8_t signature_input[2048];
    if((64+params_length)>sizeof(signature_input))
    {
        return false;
    }
    memcpy(signature_input,context->client_random,32);
    memcpy(signature_input+32,context->server_random,32);
    memcpy(signature_input+64,params,params_length);
    size_t input_length=64+params_length;
    if((context->suite_info!=NULL) && (context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_SRP_DSS))
    {
        if((context->peer_key_type!=HTLS_CERTIFICATE_KEY_DSA)
                || (context->peer_key.ec.spki_length==0)
                || (signature_algorithm_value!=2) || (hash_algorithm_value!=4))
        {
            return false;
        }
        static const uint8_t dsa_sha256_alg[]={0x30,0x0B,0x06,0x09,0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x03,0x02};
        return hx509_public_key_verify(context->peer_key.ec.spki,context->peer_key.ec.spki_length,
                                       dsa_sha256_alg,sizeof(dsa_sha256_alg),signature,signature_length,
                                       signature_input,input_length);
    }
    if(context->peer_key_type==HTLS_CERTIFICATE_KEY_RSA_PSS)
    {
        if(hash_algorithm_value!=HTLS_SIGNATURE_ALGORITHM_INTRINSIC_HASH)
        {
            return false;
        }
    }
    else if(context->peer_key_type!=HTLS_CERTIFICATE_KEY_RSA)
    {
        return false;
    }
    if(hash_algorithm_value==HTLS_SIGNATURE_ALGORITHM_INTRINSIC_HASH)
    {
        if((signature_algorithm_value<4) || (signature_algorithm_value>6))
        {
            if((signature_algorithm_value<9) || (signature_algorithm_value>11))
            {
                return false;
            }
            if(context->peer_key_type!=HTLS_CERTIFICATE_KEY_RSA_PSS)
            {
                return false;
            }
        }
        hpss_hash_algorithm_t pss_hash=HPSS_HASH_SHA256;
        if((signature_algorithm_value==5)||(signature_algorithm_value==10))
        {
            pss_hash=HPSS_HASH_SHA384;
        }
        else if((signature_algorithm_value==6)||(signature_algorithm_value==11))
        {
            pss_hash=HPSS_HASH_SHA512;
        }
        return htls_rsa_pss_verify_dynamic(context->peer_key.rsa.n,context->peer_key.rsa.n_length,
                                           context->peer_key.rsa.e,context->peer_key.rsa.e_length,
                                           pss_hash,pss_hash,signature_input,input_length,
                                           signature,signature_length,0,false);
    }
    if(signature_algorithm_value!=1)
    {
        return false;
    }
    return htls_rsa_verify_message(hash_algorithm_value,context->peer_key.rsa.n,context->peer_key.rsa.n_length,
                                   context->peer_key.rsa.e,context->peer_key.rsa.e_length,
                                   signature_input,input_length,signature,signature_length);
}

static bool htls_build_server_key_exchange(htls_context_t *context,uint8_t *body,size_t capacity,size_t *body_length)
{
    if((context->suite_info!=NULL)
            && ((context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_SRP)
                || (context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_SRP_RSA)
                || (context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_SRP_DSS)))
    {
        uint8_t params[800];
        size_t params_length=0;
        if(!htls_srp_server_generate(context,params,sizeof(params),&params_length))
        {
            return false;
        }
        htls_writer_t writer;
        htls_writer_init(&writer,body,capacity);
        htls_writer_bytes(&writer,params,params_length);
        if(context->suite_info->key_exchange!=HTLS_KEY_EXCHANGE_SRP)
        {
            uint8_t *signature=NULL;
            size_t signature_capacity=0;
            bool signature_is_rsa=(context->suite_info->key_exchange!=HTLS_KEY_EXCHANGE_SRP_DSS);
            if(!htls_signature_buffer_alloc(context,signature_is_rsa?HTLS_CERTIFICATE_KEY_RSA:HTLS_CERTIFICATE_KEY_DSA,&signature,&signature_capacity))
            {
                hsecure_zero(params,sizeof(params));
                return false;
            }
            size_t signature_length=signature_capacity;
            uint8_t hash_algorithm_value=0;
            uint8_t signature_algorithm_value=0;
            if(!htls_srp_ske_sign(context,params,params_length,signature,&signature_length,
                                  &hash_algorithm_value,&signature_algorithm_value))
            {
                htls_signature_buffer_free(signature,signature_capacity);
                hsecure_zero(params,sizeof(params));
                return false;
            }
            htls_writer_u8(&writer,hash_algorithm_value);
            htls_writer_u8(&writer,signature_algorithm_value);
            htls_writer_u16(&writer,(uint16_t)signature_length);
            htls_writer_bytes(&writer,signature,signature_length);
            htls_signature_buffer_free(signature,signature_capacity);
        }
        hsecure_zero(params,sizeof(params));
        if(!writer.flags.ok)
        {
            return false;
        }
        *body_length=writer.htls_tls_length;
        return true;
    }
    if((context->suite_info!=NULL) && (context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_ECDH_ANON))
    {
        size_t field_bytes=htls_ec_field_bytes(context->ec_named_curve);
        if(field_bytes==0)
        {
            return false;
        }
        uint8_t compressed[67];
        if(!htls_ec_keygen(context->ec_named_curve,compressed,context->ec_private))
        {
            return false;
        }
        size_t point_length=0;
        size_t public_length=HTLS_EC_GROUP_IS_RAW(context->ec_named_curve)?field_bytes:(field_bytes+1);
        if(!htls_ec_public_uncompress(context->ec_named_curve,compressed,public_length,context->ec_public_state.public_key.htls_tls_data,&point_length))
        {
            return false;
        }
        context->ec_public_state.public_key.htls_tls_length=point_length;
        htls_writer_t writer;
        htls_writer_init(&writer,body,capacity);
        htls_writer_u8(&writer,3);
        htls_writer_u16(&writer,context->ec_named_curve);
        htls_writer_u8(&writer,(uint8_t)context->ec_public_state.public_key.htls_tls_length);
        htls_writer_bytes(&writer,context->ec_public_state.public_key.htls_tls_data,context->ec_public_state.public_key.htls_tls_length);
        if(!writer.flags.ok)
        {
            return false;
        }
        *body_length=writer.htls_tls_length;
        return true;
    }
    if((context->suite_info!=NULL) && (context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_ECDHE_PSK))
    {
        size_t field_bytes=htls_ec_field_bytes(context->ec_named_curve);
        if(field_bytes==0)
        {
            return false;
        }
        uint8_t compressed[67];
        if(!htls_ec_keygen(context->ec_named_curve,compressed,context->ec_private))
        {
            return false;
        }
        size_t point_length=0;
        size_t public_length=HTLS_EC_GROUP_IS_RAW(context->ec_named_curve)?field_bytes:(field_bytes+1);
        if(!htls_ec_public_uncompress(context->ec_named_curve,compressed,public_length,context->ec_public_state.public_key.htls_tls_data,&point_length))
        {
            return false;
        }
        context->ec_public_state.public_key.htls_tls_length=point_length;
        htls_writer_t writer;
        htls_writer_init(&writer,body,capacity);
        const uint8_t *hint=NULL;
        size_t hint_length=0;
        const uint8_t *hint_psk=NULL;
        size_t hint_psk_length=0;
        (void)htls_tls_config_psk_select(&context->htls_tls_config,&hint,&hint_length,&hint_psk,&hint_psk_length);
        if(hint_length>0xFFFF)
        {
            return false;
        }
        htls_writer_u16(&writer,(uint16_t)hint_length);
        if(hint_length>0)
        {
            htls_writer_bytes(&writer,hint,hint_length);
        }
        htls_writer_u8(&writer,3);
        htls_writer_u16(&writer,context->ec_named_curve);
        htls_writer_u8(&writer,(uint8_t)context->ec_public_state.public_key.htls_tls_length);
        htls_writer_bytes(&writer,context->ec_public_state.public_key.htls_tls_data,context->ec_public_state.public_key.htls_tls_length);
        if(!writer.flags.ok)
        {
            return false;
        }
        *body_length=writer.htls_tls_length;
        return true;
    }
    if((context->suite_info!=NULL) && (context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_DH_ANON))
    {
        if(!htls_dh_generate_key(context))
        {
            return false;
        }
        htls_writer_t writer;
        htls_writer_init(&writer,body,capacity);
        htls_writer_u16(&writer,(uint16_t)context->dh_state->prime_length);
        htls_writer_bytes(&writer,context->dh_state->htls_tls_prime,context->dh_state->prime_length);
        htls_writer_u16(&writer,1);
        htls_writer_u8(&writer,2);
        htls_writer_u16(&writer,(uint16_t)context->dh_state->public_key_length);
        htls_writer_bytes(&writer,context->dh_state->public_key,context->dh_state->public_key_length);
        if(!writer.flags.ok)
        {
            return false;
        }
        *body_length=writer.htls_tls_length;
        return true;
    }
    if((context->suite_info!=NULL) && (context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_DHE_PSK))
    {
        if(!htls_dh_generate_key(context))
        {
            return false;
        }
        htls_writer_t writer;
        htls_writer_init(&writer,body,capacity);
        const uint8_t *hint=NULL;
        size_t hint_length=0;
        const uint8_t *hint_psk=NULL;
        size_t hint_psk_length=0;
        (void)htls_tls_config_psk_select(&context->htls_tls_config,&hint,&hint_length,&hint_psk,&hint_psk_length);
        if(hint_length>0xFFFF)
        {
            return false;
        }
        htls_writer_u16(&writer,(uint16_t)hint_length);
        if(hint_length>0)
        {
            htls_writer_bytes(&writer,hint,hint_length);
        }
        htls_writer_u16(&writer,(uint16_t)context->dh_state->prime_length);
        htls_writer_bytes(&writer,context->dh_state->htls_tls_prime,context->dh_state->prime_length);
        htls_writer_u16(&writer,1);
        htls_writer_u8(&writer,2);
        htls_writer_u16(&writer,(uint16_t)context->dh_state->public_key_length);
        htls_writer_bytes(&writer,context->dh_state->public_key,context->dh_state->public_key_length);
        if(!writer.flags.ok)
        {
            return false;
        }
        *body_length=writer.htls_tls_length;
        return true;
    }
    if((context->suite_info!=NULL)
            && ((context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_DHE_RSA)
                || (context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_DHE_DSS)))
    {
        if(!htls_dh_generate_key(context))
        {
            return false;
        }
        uint8_t parameters[2+1024+2+1+2+1024];
        htls_writer_t parameters_writer;
        htls_writer_init(&parameters_writer,parameters,sizeof(parameters));
        htls_writer_u16(&parameters_writer,(uint16_t)context->dh_state->prime_length);
        htls_writer_bytes(&parameters_writer,context->dh_state->htls_tls_prime,context->dh_state->prime_length);
        htls_writer_u16(&parameters_writer,1);
        htls_writer_u8(&parameters_writer,2);
        htls_writer_u16(&parameters_writer,(uint16_t)context->dh_state->public_key_length);
        htls_writer_bytes(&parameters_writer,context->dh_state->public_key,context->dh_state->public_key_length);
        if(!parameters_writer.flags.ok)
        {
            return false;
        }
        {
        uint8_t signature_input[64+2+1024+2+1+2+1024];
        if((64+parameters_writer.htls_tls_length)>sizeof(signature_input))
        {
            return false;
        }
        memcpy(signature_input,context->client_random,32);
        memcpy(signature_input+32,context->server_random,32);
        memcpy(signature_input+64,parameters,parameters_writer.htls_tls_length);
        uint8_t *signature=NULL;
        size_t signature_capacity=0;
        bool is_dss=(context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_DHE_DSS);
        if(!htls_signature_buffer_alloc(context,is_dss?HTLS_CERTIFICATE_KEY_DSA:HTLS_CERTIFICATE_KEY_RSA,&signature,&signature_capacity))
        {
            return false;
        }
        bool sign_ok=false;
        size_t signature_length=signature_capacity;
        uint8_t hash_algorithm_value=4;
        uint8_t signature_algorithm_value=1;
        if(context->negotiated_version<=HTLS_VERSION_TLS11)
        {
            if(is_dss)
            {
                if(!htls_dsa_sign_config(context,signature_input,64+parameters_writer.htls_tls_length,
                                         HX509_SIGNATURE_ALGORITHM_DSA_SHA1,signature,&signature_length))
                {
                    goto dhe_ske_sign_done;
                }
            }
            else
            {
            if(context->htls_tls_config.hsm_key!=NULL)
            {
                htls_hsm_record_error(context,HHSM_ERR_NOT_SUPPORTED);
                goto dhe_ske_sign_done;
            }
            hmd5_md5_t md5_hash;
            hsha1_sha_t sha1_hash;
            uint8_t md5_sha1[36];
            if((hmd5_md5(signature_input,64+parameters_writer.htls_tls_length,md5_hash)!=0)
                    || (hsha1_sha(signature_input,64+parameters_writer.htls_tls_length,sha1_hash)!=0))
            {
                goto dhe_ske_sign_done;
            }
            memcpy(md5_sha1,md5_hash,16);
            memcpy(md5_sha1+16,sha1_hash,20);
            if(!htls_rsa_sign_raw_config(&context->htls_tls_config,md5_sha1,sizeof(md5_sha1),signature,&signature_length))
            {
                goto dhe_ske_sign_done;
            }
            }
        }
        else
        {
            if(is_dss)
            {
                uint16_t scheme=context->selected_signature_algorithm;
                if(scheme==HTLS_SIGNATURE_ALGORITHM_DSA_SHA1)
                {
                    hash_algorithm_value=2;
                }
                else
                {
                    scheme=HTLS_SIGNATURE_ALGORITHM_DSA_SHA256;
                    hash_algorithm_value=4;
                }
                hx509_signature_algorithm_t algorithm=(scheme==HTLS_SIGNATURE_ALGORITHM_DSA_SHA1)
                                                      ?HX509_SIGNATURE_ALGORITHM_DSA_SHA1
                                                      :HX509_SIGNATURE_ALGORITHM_DSA_SHA256;
                signature_algorithm_value=2;
                if(!htls_dsa_sign_config(context,signature_input,64+parameters_writer.htls_tls_length,
                                         algorithm,signature,&signature_length))
                {
                    goto dhe_ske_sign_done;
                }
            }
            else
            {
            hx509_private_key_t key;
            memset(&key,0,sizeof(key));
            if(context->htls_tls_config.hsm_key!=NULL)
            {
                key.hsm_key=context->htls_tls_config.hsm_key;
            }
            else
            {
                key.rsa_n=context->htls_tls_config.rsa_n;
                key.rsa_n_length=context->htls_tls_config.rsa_n_length;
                key.rsa_e=context->htls_tls_config.rsa_e;
                key.rsa_e_length=context->htls_tls_config.rsa_e_length;
                key.rsa_d=context->htls_tls_config.rsa_d;
                key.rsa_d_length=context->htls_tls_config.rsa_d_length;
                htls_rsa_crt_set_key(&key,&context->htls_tls_config);
                if((key.rsa_n==NULL) || (key.rsa_d==NULL))
                {
                    goto dhe_ske_sign_done;
                }
            }
            uint16_t scheme=context->selected_signature_algorithm;
            if(htls_pss_scheme_is_pss(scheme))
            {
                uint8_t scheme_hash=htls_pss_hash_from_scheme(scheme);
                key.pss_hash=scheme_hash;
                key.pss_mgf1_hash=scheme_hash;
                key.pss_salt_length=hpss_hash_length(scheme_hash);
                if(!htls_tls_sign_key(context,HX509_SIGNATURE_ALGORITHM_RSA_PSS,signature_input,64+parameters_writer.htls_tls_length,&key,signature,&signature_length))
                {
                    htls_secure_zero(&key,sizeof(key));
                    goto dhe_ske_sign_done;
                }
                hash_algorithm_value=HTLS_SIGNATURE_ALGORITHM_INTRINSIC_HASH;
                if(htls_pss_scheme_is_pss_pss(scheme))
                {
                    signature_algorithm_value=(scheme==HTLS_SIGNATURE_ALGORITHM_RSA_PSS_PSS_SHA384)?10:((scheme==HTLS_SIGNATURE_ALGORITHM_RSA_PSS_PSS_SHA512)?11:9);
                }
                else
                {
                    signature_algorithm_value=(scheme==HTLS_SIGNATURE_ALGORITHM_RSA_PSS_RSAE_SHA384)?5:((scheme==HTLS_SIGNATURE_ALGORITHM_RSA_PSS_RSAE_SHA512)?6:4);
                }
            }
            else
            {
                hx509_signature_algorithm_t algorithm=HX509_SIGNATURE_ALGORITHM_RSA_SHA256;
                if(scheme==HTLS_SIGNATURE_ALGORITHM_RSA_SHA384)
                {
                    algorithm=HX509_SIGNATURE_ALGORITHM_RSA_SHA384;
                    hash_algorithm_value=5;
                }
                else if(scheme==HTLS_SIGNATURE_ALGORITHM_RSA_SHA512)
                {
                    algorithm=HX509_SIGNATURE_ALGORITHM_RSA_SHA512;
                    hash_algorithm_value=6;
                }
                else if(scheme==HTLS_SIGNATURE_ALGORITHM_RSA_SHA1)
                {
                    algorithm=HX509_SIGNATURE_ALGORITHM_RSA_SHA1;
                    hash_algorithm_value=2;
                }
                if(!htls_tls_sign_key(context,algorithm,signature_input,64+parameters_writer.htls_tls_length,&key,signature,&signature_length))
                {
                    htls_secure_zero(&key,sizeof(key));
                    goto dhe_ske_sign_done;
                }
            }
            htls_secure_zero(&key,sizeof(key));
            }
        }
        {
        htls_writer_t writer;
        htls_writer_init(&writer,body,capacity);
        htls_writer_bytes(&writer,parameters,parameters_writer.htls_tls_length);
        if(context->negotiated_version>=HTLS_VERSION_TLS12)
        {
            htls_writer_u8(&writer,hash_algorithm_value);
            htls_writer_u8(&writer,signature_algorithm_value);
        }
        htls_writer_u16(&writer,(uint16_t)signature_length);
        htls_writer_bytes(&writer,signature,signature_length);
        if(writer.flags.ok)
        {
            *body_length=writer.htls_tls_length;
            sign_ok=true;
        }
        }
dhe_ske_sign_done:
        htls_signature_buffer_free(signature,signature_capacity);
        if(!sign_ok)
        {
            return false;
        }
        }
        return true;
    }
    size_t field_bytes=htls_ec_field_bytes(context->ec_named_curve);
    if(field_bytes==0)
    {
        return false;
    }
    uint8_t compressed[67];
    if(!htls_ec_keygen(context->ec_named_curve,compressed,context->ec_private))
    {
        return false;
    }
    size_t point_length=0;
    size_t public_length=HTLS_EC_GROUP_IS_RAW(context->ec_named_curve)?field_bytes:(field_bytes+1);
    if(!htls_ec_public_uncompress(context->ec_named_curve,compressed,public_length,context->ec_public_state.public_key.htls_tls_data,&point_length))
    {
        return false;
    }
    context->ec_public_state.public_key.htls_tls_length=point_length;

    uint8_t parameters[1+2+1+133];
    parameters[0]=3;
    parameters[1]=(uint8_t)(context->ec_named_curve>>8);
    parameters[2]=(uint8_t)context->ec_named_curve;
    parameters[3]=(uint8_t)context->ec_public_state.public_key.htls_tls_length;
    memcpy(parameters+4,context->ec_public_state.public_key.htls_tls_data,context->ec_public_state.public_key.htls_tls_length);
    size_t parameters_length=4+context->ec_public_state.public_key.htls_tls_length;

    uint8_t signature_input[32+32+sizeof(parameters)];
    memcpy(signature_input,context->client_random,32);
    memcpy(signature_input+32,context->server_random,32);
    memcpy(signature_input+64,parameters,parameters_length);
    size_t signature_input_length=64+parameters_length;

    if(context->negotiated_version<=HTLS_VERSION_TLS11)
    {
        uint8_t *legacy_signature=NULL;
        size_t legacy_signature_capacity=0;
        if(!htls_signature_buffer_alloc(context,context->certificate_key_type,&legacy_signature,&legacy_signature_capacity))
        {
            return false;
        }
        bool legacy_ok=false;
        size_t legacy_signature_length=legacy_signature_capacity;
        if(context->certificate_key_type==HTLS_CERTIFICATE_KEY_EC)
        {
            hx509_private_key_t legacy_key;
            memset(&legacy_key,0,sizeof(legacy_key));
            hx509_signature_algorithm_t algorithm=HX509_SIGNATURE_ALGORITHM_ECDSA_SHA1;
            switch(context->certificate_ec_named_curve)
            {
            case HTLS_NAMED_CURVE_SECP384R1:
                legacy_key.ec_curve=HX509_EC_CURVE_P384;
                break;
            case HTLS_NAMED_CURVE_SECP521R1:
                legacy_key.ec_curve=HX509_EC_CURVE_P521;
                break;
            case HTLS_NAMED_CURVE_SECP224R1:
                legacy_key.ec_curve=HX509_EC_CURVE_P224;
                break;
            case HTLS_NAMED_CURVE_SECP256K1:
                legacy_key.ec_curve=HX509_EC_CURVE_SECP256K1;
                break;
            case HTLS_NAMED_CURVE_BRAINPOOLP256R1:
                legacy_key.ec_curve=HX509_EC_CURVE_BRAINPOOL_P256R1;
                break;
            case HTLS_NAMED_CURVE_BRAINPOOLP384R1:
                legacy_key.ec_curve=HX509_EC_CURVE_BRAINPOOL_P384R1;
                break;
            case HTLS_NAMED_CURVE_BRAINPOOLP512R1:
                legacy_key.ec_curve=HX509_EC_CURVE_BRAINPOOL_P512R1;
                break;
            default:
                legacy_key.ec_curve=HX509_EC_CURVE_P256;
                break;
            }
            if(context->htls_tls_config.hsm_key!=NULL)
            {
                legacy_key.hsm_key=context->htls_tls_config.hsm_key;
            }
            else
            {
                legacy_key.ec_private_key=context->htls_tls_config.ec_private_key;
                legacy_key.ec_private_key_length=context->htls_tls_config.ec_private_key_length;
            }
            if(!htls_tls_sign_key(context,algorithm,signature_input,signature_input_length,&legacy_key,legacy_signature,&legacy_signature_length))
            {
                goto legacy_ske_sign_done;
            }
        }
        else
        {
            if(context->htls_tls_config.hsm_key!=NULL)
            {
                htls_hsm_record_error(context,HHSM_ERR_NOT_SUPPORTED);
                goto legacy_ske_sign_done;
            }
            uint8_t md5_sha1[36];
            hmd5_md5_t md5_hash;
            hsha1_sha_t sha1_hash;
            if((hmd5_md5(signature_input,signature_input_length,md5_hash)!=0)
                    || (hsha1_sha(signature_input,signature_input_length,sha1_hash)!=0))
            {
                goto legacy_ske_sign_done;
            }
            memcpy(md5_sha1,md5_hash,16);
            memcpy(md5_sha1+16,sha1_hash,20);
            if(!htls_rsa_sign_raw_config(&context->htls_tls_config,md5_sha1,sizeof(md5_sha1),legacy_signature,&legacy_signature_length))
            {
                goto legacy_ske_sign_done;
            }
        }
        {
        htls_writer_t legacy_writer;
        htls_writer_init(&legacy_writer,body,capacity);
        htls_writer_bytes(&legacy_writer,parameters,parameters_length);
        htls_writer_u16(&legacy_writer,(uint16_t)legacy_signature_length);
        htls_writer_bytes(&legacy_writer,legacy_signature,legacy_signature_length);
        if(legacy_writer.flags.ok)
        {
            *body_length=legacy_writer.htls_tls_length;
            legacy_ok=true;
        }
        }
legacy_ske_sign_done:
        htls_signature_buffer_free(legacy_signature,legacy_signature_capacity);
        return legacy_ok;
    }

    hx509_private_key_t key;
    memset(&key,0,sizeof(key));
    uint8_t signature_algorithm_value=1;
    uint8_t hash_algorithm_value=4;
    hx509_signature_algorithm_t signature_algorithm=HX509_SIGNATURE_ALGORITHM_RSA_SHA256;
    if(context->htls_tls_config.hsm_key!=NULL)
    {
        key.hsm_key=context->htls_tls_config.hsm_key;
    }
    if(context->certificate_key_type==HTLS_CERTIFICATE_KEY_EC)
    {
        if((context->htls_tls_config.hsm_key==NULL)
                && ((context->htls_tls_config.ec_private_key==NULL) || (context->htls_tls_config.ec_private_key_length==0)))
        {
            return false;
        }
        if(context->certificate_ec_named_curve==HTLS_NAMED_CURVE_SECP384R1)
        {
            key.ec_curve=HX509_EC_CURVE_P384;
            signature_algorithm=HX509_SIGNATURE_ALGORITHM_ECDSA_SHA384;
            hash_algorithm_value=5;
        }
        else if(context->certificate_ec_named_curve==HTLS_NAMED_CURVE_SECP521R1)
        {
            key.ec_curve=HX509_EC_CURVE_P521;
            signature_algorithm=HX509_SIGNATURE_ALGORITHM_ECDSA_SHA512;
            hash_algorithm_value=6;
        }
        else if(context->certificate_ec_named_curve==HTLS_NAMED_CURVE_SECP224R1)
        {
            key.ec_curve=HX509_EC_CURVE_P224;
            signature_algorithm=HX509_SIGNATURE_ALGORITHM_ECDSA_SHA256;
            hash_algorithm_value=4;
        }
        else if(context->certificate_ec_named_curve==HTLS_NAMED_CURVE_SECP256K1)
        {
            key.ec_curve=HX509_EC_CURVE_SECP256K1;
            signature_algorithm=HX509_SIGNATURE_ALGORITHM_ECDSA_SHA256;
            hash_algorithm_value=4;
        }
        else if(context->certificate_ec_named_curve==HTLS_NAMED_CURVE_BRAINPOOLP256R1)
        {
            key.ec_curve=HX509_EC_CURVE_BRAINPOOL_P256R1;
            signature_algorithm=HX509_SIGNATURE_ALGORITHM_ECDSA_SHA256;
            hash_algorithm_value=4;
        }
        else if(context->certificate_ec_named_curve==HTLS_NAMED_CURVE_BRAINPOOLP384R1)
        {
            key.ec_curve=HX509_EC_CURVE_BRAINPOOL_P384R1;
            signature_algorithm=HX509_SIGNATURE_ALGORITHM_ECDSA_SHA384;
            hash_algorithm_value=5;
        }
        else if(context->certificate_ec_named_curve==HTLS_NAMED_CURVE_BRAINPOOLP512R1)
        {
            key.ec_curve=HX509_EC_CURVE_BRAINPOOL_P512R1;
            signature_algorithm=HX509_SIGNATURE_ALGORITHM_ECDSA_SHA512;
            hash_algorithm_value=6;
        }
        else
        {
            key.ec_curve=HX509_EC_CURVE_P256;
            signature_algorithm=HX509_SIGNATURE_ALGORITHM_ECDSA_SHA256;
            hash_algorithm_value=4;
        }
        if(context->htls_tls_config.hsm_key==NULL)
        {
            key.ec_private_key=context->htls_tls_config.ec_private_key;
            key.ec_private_key_length=context->htls_tls_config.ec_private_key_length;
        }
        signature_algorithm_value=3;
        uint16_t ecdsa_scheme=context->selected_signature_algorithm;
        if(ecdsa_scheme==HTLS_SIGNATURE_ALGORITHM_ECDSA_SHA1)
        {
            signature_algorithm=HX509_SIGNATURE_ALGORITHM_ECDSA_SHA1;
            hash_algorithm_value=2;
        }
        else if(ecdsa_scheme==HTLS_SIGNATURE_ALGORITHM_ECDSA_SHA384)
        {
            signature_algorithm=HX509_SIGNATURE_ALGORITHM_ECDSA_SHA384;
            hash_algorithm_value=5;
        }
        else if(ecdsa_scheme==HTLS_SIGNATURE_ALGORITHM_ECDSA_SHA512)
        {
            signature_algorithm=HX509_SIGNATURE_ALGORITHM_ECDSA_SHA512;
            hash_algorithm_value=6;
        }
        else if(ecdsa_scheme==HTLS_SIGNATURE_ALGORITHM_ECDSA_SHA256)
        {
            signature_algorithm=HX509_SIGNATURE_ALGORITHM_ECDSA_SHA256;
            hash_algorithm_value=4;
        }
    }
    else if(context->certificate_key_type==HTLS_CERTIFICATE_KEY_ED25519)
    {
        if(context->htls_tls_config.hsm_key==NULL)
        {
            key.eddsa_secret=context->htls_tls_config.eddsa_private_key;
            key.eddsa_secret_length=context->htls_tls_config.eddsa_private_key_length;
        }
        signature_algorithm=HX509_SIGNATURE_ALGORITHM_ED25519;
        hash_algorithm_value=HTLS_SIGNATURE_ALGORITHM_INTRINSIC_HASH;
        signature_algorithm_value=7;
    }
    else if(context->certificate_key_type==HTLS_CERTIFICATE_KEY_ED448)
    {
        if(context->htls_tls_config.hsm_key==NULL)
        {
            key.eddsa_secret=context->htls_tls_config.eddsa_private_key;
            key.eddsa_secret_length=context->htls_tls_config.eddsa_private_key_length;
        }
        signature_algorithm=HX509_SIGNATURE_ALGORITHM_ED448;
        hash_algorithm_value=HTLS_SIGNATURE_ALGORITHM_INTRINSIC_HASH;
        signature_algorithm_value=8;
    }
    else
    {
        if(context->htls_tls_config.hsm_key==NULL)
        {
            key.rsa_n=context->htls_tls_config.rsa_n;
            key.rsa_n_length=context->htls_tls_config.rsa_n_length;
            key.rsa_e=context->htls_tls_config.rsa_e;
            key.rsa_e_length=context->htls_tls_config.rsa_e_length;
            key.rsa_d=context->htls_tls_config.rsa_d;
            key.rsa_d_length=context->htls_tls_config.rsa_d_length;
            htls_rsa_crt_set_key(&key,&context->htls_tls_config);
        }
        uint16_t scheme=context->selected_signature_algorithm;
        if(htls_pss_scheme_is_pss(scheme))
        {
            signature_algorithm=HX509_SIGNATURE_ALGORITHM_RSA_PSS;
            uint8_t scheme_hash=htls_pss_hash_from_scheme(scheme);
            key.pss_hash=scheme_hash;
            if((context->certificate_key_type==HTLS_CERTIFICATE_KEY_RSA_PSS)
                    && context->certificate_pss.flags.has_parameters)
            {
                key.pss_hash=context->certificate_pss.htls_tls_hash;
                key.pss_mgf1_hash=context->certificate_pss.mgf_hash;
                key.pss_salt_length=context->certificate_pss.salt_length;
            }
            else
            {
                key.pss_mgf1_hash=scheme_hash;
                key.pss_salt_length=hpss_hash_length(scheme_hash);
            }
            if(htls_pss_scheme_is_pss_pss(scheme))
            {
                if(scheme==HTLS_SIGNATURE_ALGORITHM_RSA_PSS_PSS_SHA384)
                {
                    signature_algorithm_value=10;
                }
                else if(scheme==HTLS_SIGNATURE_ALGORITHM_RSA_PSS_PSS_SHA512)
                {
                    signature_algorithm_value=11;
                }
                else
                {
                    signature_algorithm_value=9;
                }
            }
            else
            {
                if(scheme==HTLS_SIGNATURE_ALGORITHM_RSA_PSS_RSAE_SHA384)
                {
                    signature_algorithm_value=5;
                }
                else if(scheme==HTLS_SIGNATURE_ALGORITHM_RSA_PSS_RSAE_SHA512)
                {
                    signature_algorithm_value=6;
                }
                else
                {
                    signature_algorithm_value=4;
                }
            }
            hash_algorithm_value=HTLS_SIGNATURE_ALGORITHM_INTRINSIC_HASH;
        }
        else
        {
            signature_algorithm_value=1;
            if(scheme==HTLS_SIGNATURE_ALGORITHM_RSA_SHA1)
            {
                signature_algorithm=HX509_SIGNATURE_ALGORITHM_RSA_SHA1;
                hash_algorithm_value=2;
            }
            else if(scheme==HTLS_SIGNATURE_ALGORITHM_RSA_SHA384)
            {
                signature_algorithm=HX509_SIGNATURE_ALGORITHM_RSA_SHA384;
                hash_algorithm_value=5;
            }
            else if(scheme==HTLS_SIGNATURE_ALGORITHM_RSA_SHA512)
            {
                signature_algorithm=HX509_SIGNATURE_ALGORITHM_RSA_SHA512;
                hash_algorithm_value=6;
            }
            else
            {
                signature_algorithm=HX509_SIGNATURE_ALGORITHM_RSA_SHA256;
                hash_algorithm_value=4;
            }
        }
    }
    uint8_t *signature=NULL;
    size_t signature_capacity=0;
    if(!htls_signature_buffer_alloc(context,context->certificate_key_type,&signature,&signature_capacity))
    {
        return false;
    }
    size_t signature_length=signature_capacity;
    if((context->negotiated_version>=HTLS_VERSION_TLS12)
            && (context->certificate_key_type==HTLS_CERTIFICATE_KEY_EC)
            && (context->selected_signature_algorithm==HTLS_SIGNATURE_ALGORITHM_ECDSA_SHA1))
    {
        signature_algorithm=HX509_SIGNATURE_ALGORITHM_ECDSA_SHA1;
        hash_algorithm_value=2;
    }
    bool ok=htls_tls_sign_key(context,signature_algorithm,signature_input,signature_input_length,&key,signature,&signature_length);
    htls_secure_zero(&key,sizeof(key));
    if(ok)
    {
        htls_writer_t writer;
        htls_writer_init(&writer,body,capacity);
        htls_writer_bytes(&writer,parameters,parameters_length);
        htls_writer_u8(&writer,hash_algorithm_value);
        htls_writer_u8(&writer,signature_algorithm_value);
        htls_writer_u16(&writer,(uint16_t)signature_length);
        htls_writer_bytes(&writer,signature,signature_length);
        if(writer.flags.ok)
        {
            *body_length=writer.htls_tls_length;
        }
        else
        {
            ok=false;
        }
    }
    htls_signature_buffer_free(signature,signature_capacity);
    return ok;
}

static bool htls_parse_server_key_exchange(htls_context_t *context,const uint8_t *body,size_t body_length)
{
    htls_reader_t reader;
    htls_reader_init(&reader,body,body_length);
    if((context->suite_info!=NULL)
            && ((context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_SRP)
                || (context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_SRP_RSA)
                || (context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_SRP_DSS)))
    {
        uint16_t modulus_length=htls_reader_u16(&reader);
        const uint8_t *modulus=htls_reader_bytes(&reader,modulus_length);
        uint16_t generator_length=htls_reader_u16(&reader);
        const uint8_t *generator=htls_reader_bytes(&reader,generator_length);
        uint8_t salt_length=htls_reader_u8(&reader);
        const uint8_t *salt=htls_reader_bytes(&reader,salt_length);
        uint16_t server_public_length=htls_reader_u16(&reader);
        const uint8_t *server_public=htls_reader_bytes(&reader,server_public_length);
        if(!reader.flags.ok || (modulus==NULL) || (generator==NULL) || (salt==NULL) || (server_public==NULL)
                || (salt_length==0) || (generator_length!=1) || (generator[0]!=2))
        {
            htls_set_error(context,HTLS_ERROR_DECODE);
            return false;
        }
        size_t params_length=reader.htls_tls_offset;
        uint16_t bits=0;
        if(!htls_srp_group_identify(modulus,modulus_length,&bits))
        {
            htls_set_error(context,HTLS_ERROR_UNSUPPORTED);
            return false;
        }
        if(context->suite_info->key_exchange!=HTLS_KEY_EXCHANGE_SRP)
        {
            uint8_t hash_algorithm_value=htls_reader_u8(&reader);
            uint8_t signature_algorithm_value=htls_reader_u8(&reader);
            uint16_t signature_length=htls_reader_u16(&reader);
            const uint8_t *signature=htls_reader_bytes(&reader,signature_length);
            if(!reader.flags.ok || (signature==NULL))
            {
                htls_set_error(context,HTLS_ERROR_DECODE);
                return false;
            }
            if(!htls_tls12_signature_scheme_offered(context,(uint16_t)(((uint16_t)hash_algorithm_value<<8)|signature_algorithm_value)))
            {
                htls_set_error(context,HTLS_ERROR_UNSUPPORTED);
                return false;
            }
            if(!htls_srp_ske_verify(context,body,params_length,hash_algorithm_value,signature_algorithm_value,
                                    signature,signature_length))
            {
                htls_set_error(context,HTLS_ERROR_DECRYPT);
                return false;
            }
        }
        if(reader.htls_tls_offset!=reader.htls_tls_length)
        {
            htls_set_error(context,HTLS_ERROR_DECODE);
            return false;
        }
        if(!htls_srp_client_compute(context,modulus,modulus_length,generator,generator_length,
                                    salt,salt_length,server_public,server_public_length))
        {
            htls_set_error(context,HTLS_ERROR_ILLEGAL_PARAMETER);
            return false;
        }
        return true;
    }
    if((context->suite_info!=NULL)
            && ((context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_PSK)
                || (context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_RSA_PSK)))
    {
        uint16_t hint_length=htls_reader_u16(&reader);
        if(!reader.flags.ok || ((hint_length>0) && (htls_reader_bytes(&reader,hint_length)==NULL))
                || (reader.htls_tls_offset!=reader.htls_tls_length))
        {
            htls_set_error(context,HTLS_ERROR_DECODE);
            return false;
        }
        return true;
    }
    if((context->suite_info!=NULL) && (context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_ECDH_ANON))
    {
        uint8_t curve_type=htls_reader_u8(&reader);
        uint16_t named_curve=htls_reader_u16(&reader);
        uint8_t point_length=htls_reader_u8(&reader);
        const uint8_t *point=htls_reader_bytes(&reader,point_length);
        if(!reader.flags.ok || (point==NULL) || (curve_type!=3) || (htls_ec_field_bytes(named_curve)==0)
                || (reader.htls_tls_offset!=reader.htls_tls_length))
        {
            htls_set_error(context,HTLS_ERROR_UNSUPPORTED);
            return false;
        }
        if(!HTLS_EC_GROUP_IS_RAW(named_curve)
                && !htls_ec_point_format_allowed(point[0],context->local_point_formats_set,
                                                 context->local_supports_uncompressed,context->local_supports_compressed))
        {
            htls_set_error(context,HTLS_ERROR_ILLEGAL_PARAMETER);
            return false;
        }
        if((context->tls13_state!=NULL) && (context->tls13_supported_group_count>0)
                && !htls_tls13_client_supports_group(context,named_curve))
        {
            htls_set_error(context,HTLS_ERROR_ILLEGAL_PARAMETER);
            return false;
        }
        context->ec_named_curve=named_curve;
        if(!htls_ec_public_compress(named_curve,point,point_length,context->ec_public_state.peer_public_key.htls_tls_data,&context->ec_public_state.peer_public_key.htls_tls_length))
        {
            htls_set_error(context,HTLS_ERROR_UNSUPPORTED);
            return false;
        }
        return true;
    }
    if((context->suite_info!=NULL) && (context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_ECDHE_PSK))
    {
        uint16_t hint_length=htls_reader_u16(&reader);
        if((hint_length>0) && (htls_reader_bytes(&reader,hint_length)==NULL))
        {
            htls_set_error(context,HTLS_ERROR_DECODE);
            return false;
        }
        uint8_t curve_type=htls_reader_u8(&reader);
        uint16_t named_curve=htls_reader_u16(&reader);
        uint8_t point_length=htls_reader_u8(&reader);
        const uint8_t *point=htls_reader_bytes(&reader,point_length);
        if(!reader.flags.ok || (point==NULL) || (reader.htls_tls_offset!=reader.htls_tls_length))
        {
            htls_set_error(context,HTLS_ERROR_DECODE);
            return false;
        }
        if((curve_type!=3) || (htls_ec_field_bytes(named_curve)==0))
        {
            htls_set_error(context,HTLS_ERROR_UNSUPPORTED);
            return false;
        }
        if(!HTLS_EC_GROUP_IS_RAW(named_curve)
                && !htls_ec_point_format_allowed(point[0],context->local_point_formats_set,
                                                 context->local_supports_uncompressed,context->local_supports_compressed))
        {
            htls_set_error(context,HTLS_ERROR_ILLEGAL_PARAMETER);
            return false;
        }
        if((context->tls13_state!=NULL) && (context->tls13_supported_group_count>0)
                && !htls_tls13_client_supports_group(context,named_curve))
        {
            htls_set_error(context,HTLS_ERROR_ILLEGAL_PARAMETER);
            return false;
        }
        context->ec_named_curve=named_curve;
        if(!htls_ec_public_compress(named_curve,point,point_length,context->ec_public_state.peer_public_key.htls_tls_data,&context->ec_public_state.peer_public_key.htls_tls_length))
        {
            htls_set_error(context,HTLS_ERROR_UNSUPPORTED);
            return false;
        }
        size_t field_bytes=htls_ec_field_bytes(named_curve);
        uint8_t compressed[67];
        if((field_bytes==0) || !htls_ec_keygen(named_curve,compressed,context->ec_private))
        {
            htls_set_error(context,HTLS_ERROR_INTERNAL);
            return false;
        }
        size_t public_length=HTLS_EC_GROUP_IS_RAW(named_curve)?field_bytes:(field_bytes+1);
        if((context->dh_state==NULL)
                || !htls_ec_public_uncompress(named_curve,compressed,public_length,context->dh_state->public_key,&context->dh_state->public_key_length))
        {
            htls_set_error(context,HTLS_ERROR_INTERNAL);
            return false;
        }
        uint8_t shared[66];
        size_t shared_length=0;
        if(!htls_ec_shared_secret(named_curve,context->ec_public_state.peer_public_key.htls_tls_data,context->ec_private,shared,&shared_length))
        {
            htls_set_error(context,HTLS_ERROR_DECRYPT);
            return false;
        }
        bool ok=htls_psk_build_premaster(context,shared,shared_length);
        htls_secure_zero(shared,sizeof(shared));
        if(!ok)
        {
            htls_set_error(context,HTLS_ERROR_INTERNAL);
            return false;
        }
        return true;
    }
    if((context->suite_info!=NULL) && (context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_DH_ANON))
    {
        uint16_t prime_length=htls_reader_u16(&reader);
        const uint8_t *prime=htls_reader_bytes(&reader,prime_length);
        uint16_t generator_length=htls_reader_u16(&reader);
        const uint8_t *generator=htls_reader_bytes(&reader,generator_length);
        uint16_t peer_public_length=htls_reader_u16(&reader);
        const uint8_t *peer_public=htls_reader_bytes(&reader,peer_public_length);
        if(!reader.flags.ok || (prime==NULL) || (generator==NULL) || (peer_public==NULL)
                || (generator_length!=1) || (generator[0]!=2)
                || (reader.htls_tls_offset!=reader.htls_tls_length))
        {
            htls_set_error(context,HTLS_ERROR_DECODE);
            return false;
        }
        uint16_t group=0;
        if((prime_length==sizeof(htls_ffdhe2048_p)) && (memcmp(htls_ffdhe2048_p,prime,prime_length)==0))
        {
            group=HTLS_FFDHE2048;
        }
        else if((prime_length==sizeof(htls_ffdhe3072_p)) && (memcmp(htls_ffdhe3072_p,prime,prime_length)==0))
        {
            group=HTLS_FFDHE3072;
        }
        else if((prime_length==sizeof(htls_ffdhe4096_p)) && (memcmp(htls_ffdhe4096_p,prime,prime_length)==0))
        {
            group=HTLS_FFDHE4096;
        }
        else if((prime_length==sizeof(htls_ffdhe6144_p)) && (memcmp(htls_ffdhe6144_p,prime,prime_length)==0))
        {
            group=HTLS_FFDHE6144;
        }
        else if((prime_length==sizeof(htls_ffdhe8192_p)) && (memcmp(htls_ffdhe8192_p,prime,prime_length)==0))
        {
            group=HTLS_FFDHE8192;
        }
        else if((prime_length==sizeof(htls_modp2048_p)) && (memcmp(htls_modp2048_p,prime,prime_length)==0))
        {
            group=HTLS_MODP2048;
        }
        if((group==0) || (peer_public_length==0) || (peer_public_length>sizeof(context->dh_state->peer_public)))
        {
            htls_set_error(context,HTLS_ERROR_UNSUPPORTED);
            return false;
        }
        if(!htls_dh_setup(context,group))
        {
            return false;
        }
        memcpy(context->dh_state->peer_public,peer_public,peer_public_length);
        context->dh_state->peer_public_length=peer_public_length;
        /* htls_dh_compute_secret校验1 < Ys < p-1。 */
        if(!htls_dh_generate_key(context) || !htls_dh_compute_secret(context))
        {
            htls_set_error(context,HTLS_ERROR_ILLEGAL_PARAMETER);
            return false;
        }
        return true;
    }
    if((context->suite_info!=NULL) && (context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_DHE_PSK))
    {
        uint16_t hint_length=htls_reader_u16(&reader);
        if((hint_length>0) && (htls_reader_bytes(&reader,hint_length)==NULL))
        {
            htls_set_error(context,HTLS_ERROR_DECODE);
            return false;
        }
        uint16_t prime_length=htls_reader_u16(&reader);
        const uint8_t *prime=htls_reader_bytes(&reader,prime_length);
        uint16_t generator_length=htls_reader_u16(&reader);
        const uint8_t *generator=htls_reader_bytes(&reader,generator_length);
        uint16_t peer_public_length=htls_reader_u16(&reader);
        const uint8_t *peer_public=htls_reader_bytes(&reader,peer_public_length);
        if(!reader.flags.ok || (prime==NULL) || (generator==NULL) || (peer_public==NULL)
                || (generator_length!=1) || (generator[0]!=2)
                || (reader.htls_tls_offset!=reader.htls_tls_length))
        {
            htls_set_error(context,HTLS_ERROR_DECODE);
            return false;
        }
        uint16_t group=0;
        if((prime_length==sizeof(htls_ffdhe2048_p)) && (memcmp(htls_ffdhe2048_p,prime,prime_length)==0))
        {
            group=HTLS_FFDHE2048;
        }
        else if((prime_length==sizeof(htls_ffdhe3072_p)) && (memcmp(htls_ffdhe3072_p,prime,prime_length)==0))
        {
            group=HTLS_FFDHE3072;
        }
        else if((prime_length==sizeof(htls_ffdhe4096_p)) && (memcmp(htls_ffdhe4096_p,prime,prime_length)==0))
        {
            group=HTLS_FFDHE4096;
        }
        else if((prime_length==sizeof(htls_ffdhe6144_p)) && (memcmp(htls_ffdhe6144_p,prime,prime_length)==0))
        {
            group=HTLS_FFDHE6144;
        }
        else if((prime_length==sizeof(htls_ffdhe8192_p)) && (memcmp(htls_ffdhe8192_p,prime,prime_length)==0))
        {
            group=HTLS_FFDHE8192;
        }
        else if((prime_length==sizeof(htls_modp2048_p)) && (memcmp(htls_modp2048_p,prime,prime_length)==0))
        {
            group=HTLS_MODP2048;
        }
        else if((prime_length==sizeof(htls_modp1024_p)) && (memcmp(htls_modp1024_p,prime,prime_length)==0))
        {
            group=HTLS_MODP1024;
        }
        if((group==0) || (group==HTLS_MODP1024) || (peer_public_length>sizeof(context->dh_state->peer_public)))
        {
            htls_set_error(context,HTLS_ERROR_UNSUPPORTED);
            return false;
        }
        if(!htls_dh_setup(context,group))
        {
            return false;
        }
        memcpy(context->dh_state->peer_public,peer_public,peer_public_length);
        context->dh_state->peer_public_length=peer_public_length;
        if(!htls_dh_generate_key(context) || !htls_dh_compute_secret(context))
        {
            htls_set_error(context,HTLS_ERROR_INTERNAL);
            return false;
        }
        uint8_t shared[1024];
        size_t shared_length=context->dh_state->secret_length;
        if(shared_length>sizeof(shared))
        {
            htls_set_error(context,HTLS_ERROR_INTERNAL);
            return false;
        }
        memcpy(shared,context->dh_state->htls_tls_secret,shared_length);
        bool ok=htls_psk_build_premaster(context,shared,shared_length);
        htls_secure_zero(shared,sizeof(shared));
        if(!ok)
        {
            htls_set_error(context,HTLS_ERROR_INTERNAL);
            return false;
        }
        return true;
    }
    if((context->suite_info!=NULL)
            && ((context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_DHE_RSA)
                || (context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_DHE_DSS)))
    {
        uint16_t prime_length=htls_reader_u16(&reader);
        const uint8_t *prime=htls_reader_bytes(&reader,prime_length);
        uint16_t generator_length=htls_reader_u16(&reader);
        const uint8_t *generator=htls_reader_bytes(&reader,generator_length);
        uint16_t peer_public_length=htls_reader_u16(&reader);
        const uint8_t *peer_public=htls_reader_bytes(&reader,peer_public_length);
        if(!reader.flags.ok || (prime==NULL) || (generator==NULL) || (peer_public==NULL)
                || (generator_length!=1) || (generator[0]!=2))
        {
            htls_set_error(context,HTLS_ERROR_DECODE);
            return false;
        }
        uint16_t group=0;
        const uint8_t *expected_prime=NULL;
        size_t expected_prime_length=0;
        if((prime_length==sizeof(htls_ffdhe2048_p))
                && (memcmp(htls_ffdhe2048_p,prime,prime_length)==0))
        {
            group=HTLS_FFDHE2048;
            expected_prime=htls_ffdhe2048_p;
            expected_prime_length=sizeof(htls_ffdhe2048_p);
        }
        else if((prime_length==sizeof(htls_ffdhe3072_p))
                && (memcmp(htls_ffdhe3072_p,prime,prime_length)==0))
        {
            group=HTLS_FFDHE3072;
            expected_prime=htls_ffdhe3072_p;
            expected_prime_length=sizeof(htls_ffdhe3072_p);
        }
        else if((prime_length==sizeof(htls_ffdhe4096_p))
                && (memcmp(htls_ffdhe4096_p,prime,prime_length)==0))
        {
            group=HTLS_FFDHE4096;
            expected_prime=htls_ffdhe4096_p;
            expected_prime_length=sizeof(htls_ffdhe4096_p);
        }
        else if((prime_length==sizeof(htls_ffdhe6144_p))
                && (memcmp(htls_ffdhe6144_p,prime,prime_length)==0))
        {
            group=HTLS_FFDHE6144;
            expected_prime=htls_ffdhe6144_p;
            expected_prime_length=sizeof(htls_ffdhe6144_p);
        }
        else if((prime_length==sizeof(htls_ffdhe8192_p))
                && (memcmp(htls_ffdhe8192_p,prime,prime_length)==0))
        {
            group=HTLS_FFDHE8192;
            expected_prime=htls_ffdhe8192_p;
            expected_prime_length=sizeof(htls_ffdhe8192_p);
        }
        else if((prime_length==sizeof(htls_modp2048_p))
                && (memcmp(htls_modp2048_p,prime,prime_length)==0))
        {
            group=HTLS_MODP2048;
            expected_prime=htls_modp2048_p;
            expected_prime_length=sizeof(htls_modp2048_p);
        }
        else if((prime_length==sizeof(htls_modp1024_p))
                && (memcmp(htls_modp1024_p,prime,prime_length)==0))
        {
            group=HTLS_MODP1024;
            expected_prime=htls_modp1024_p;
            expected_prime_length=sizeof(htls_modp1024_p);
        }
        if((group==0) || (group==HTLS_MODP1024) || (expected_prime_length!=prime_length) || (memcmp(expected_prime,prime,prime_length)!=0))
        {
            htls_set_error(context,HTLS_ERROR_UNSUPPORTED);
            return false;
        }
        size_t parameters_length=reader.htls_tls_offset;
        uint16_t signature_length=0;
        const uint8_t *signature=NULL;
        uint8_t hash_algorithm=0;
        uint8_t signature_algorithm=0;
        if(context->negotiated_version>=HTLS_VERSION_TLS12)
        {
            hash_algorithm=htls_reader_u8(&reader);
            signature_algorithm=htls_reader_u8(&reader);
        }
        signature_length=htls_reader_u16(&reader);
        signature=htls_reader_bytes(&reader,signature_length);
        if(!reader.flags.ok || (signature==NULL) || (reader.htls_tls_offset!=reader.htls_tls_length))
        {
            htls_set_error(context,HTLS_ERROR_DECODE);
            return false;
        }
        if((context->negotiated_version>=HTLS_VERSION_TLS12)
                && !htls_tls12_signature_scheme_offered(context,(uint16_t)(((uint16_t)hash_algorithm<<8)|signature_algorithm)))
        {
            htls_set_error(context,HTLS_ERROR_UNSUPPORTED);
            return false;
        }
        uint8_t signature_input[64+2+1024+2+1+2+1024];
        if((64+parameters_length)>sizeof(signature_input))
        {
            htls_set_error(context,HTLS_ERROR_INTERNAL);
            return false;
        }
        memcpy(signature_input,context->client_random,32);
        memcpy(signature_input+32,context->server_random,32);
        memcpy(signature_input+64,body,parameters_length);
        bool verified=false;
        bool dhe_dss=(context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_DHE_DSS);
        if(dhe_dss)
        {
            if(context->peer_key_type!=HTLS_CERTIFICATE_KEY_DSA)
            {
                htls_set_error(context,HTLS_ERROR_BAD_CERTIFICATE);
                return false;
            }
            static const uint8_t dsa_sha1_alg[]={0x30,0x09,0x06,0x07,0x2a,0x86,0x48,0xce,0x38,0x04,0x03};
            static const uint8_t dsa_sha256_alg[]={0x30,0x0B,0x06,0x09,0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x03,0x02};
            const uint8_t *algorithm=dsa_sha1_alg;
            size_t algorithm_length=sizeof(dsa_sha1_alg);
            if(context->negotiated_version>=HTLS_VERSION_TLS12)
            {
                if((hash_algorithm==4) && (signature_algorithm==2))
                {
                    algorithm=dsa_sha256_alg;
                    algorithm_length=sizeof(dsa_sha256_alg);
                }
                else if((hash_algorithm==2) && (signature_algorithm==2))
                {
                    algorithm=dsa_sha1_alg;
                }
                else
                {
                    htls_set_error(context,HTLS_ERROR_UNSUPPORTED);
                    return false;
                }
            }
            verified=hx509_public_key_verify(context->peer_key.ec.spki,context->peer_key.ec.spki_length,
                                             algorithm,algorithm_length,signature,signature_length,
                                             signature_input,64+parameters_length);
        }
        else if(context->negotiated_version<=HTLS_VERSION_TLS11)
        {
            uint8_t md5_sha1[36];
            hmd5_md5_t md5_hash;
            hsha1_sha_t sha1_hash;
            if((hmd5_md5(signature_input,64+parameters_length,md5_hash)==0)
                    && (hsha1_sha(signature_input,64+parameters_length,sha1_hash)==0))
            {
                memcpy(md5_sha1,md5_hash,16);
                memcpy(md5_sha1+16,sha1_hash,20);
                verified=htls_rsa_verify_raw(context->peer_key.rsa.n,context->peer_key.rsa.n_length,
                                             context->peer_key.rsa.e,context->peer_key.rsa.e_length,
                                             md5_sha1,sizeof(md5_sha1),signature,signature_length);
            }
        }
        else
        {
            bool intrinsic_hash=(hash_algorithm==HTLS_SIGNATURE_ALGORITHM_INTRINSIC_HASH);
            if(intrinsic_hash && ((signature_algorithm==4)||(signature_algorithm==5)||(signature_algorithm==6)
                                  ||(signature_algorithm==9)||(signature_algorithm==10)||(signature_algorithm==11)))
            {
                hpss_hash_algorithm_t pss_hash=HPSS_HASH_SHA256;
                if((signature_algorithm==5)||(signature_algorithm==10))
                {
                    pss_hash=HPSS_HASH_SHA384;
                }
                else if((signature_algorithm==6)||(signature_algorithm==11))
                {
                    pss_hash=HPSS_HASH_SHA512;
                }
                verified=htls_rsa_pss_verify_dynamic(context->peer_key.rsa.n,context->peer_key.rsa.n_length,
                                                     context->peer_key.rsa.e,context->peer_key.rsa.e_length,
                                                     pss_hash,pss_hash,signature_input,64+parameters_length,
                                                     signature,signature_length,0,false);
            }
            else if(signature_algorithm==1)
            {
                verified=htls_rsa_verify_message(hash_algorithm,context->peer_key.rsa.n,context->peer_key.rsa.n_length,
                                                 context->peer_key.rsa.e,context->peer_key.rsa.e_length,
                                                 signature_input,64+parameters_length,signature,signature_length);
            }
        }
        if(!verified)
        {
            htls_set_error(context,HTLS_ERROR_DECRYPT);
            return false;
        }
        if((peer_public_length==0) || (peer_public_length>sizeof(context->dh_state->peer_public)))
        {
            htls_set_error(context,HTLS_ERROR_DECODE);
            return false;
        }
        if(!htls_dh_setup(context,group))
        {
            return false;
        }
        memcpy(context->dh_state->peer_public,peer_public,peer_public_length);
        context->dh_state->peer_public_length=peer_public_length;
        if(!htls_dh_generate_key(context) || !htls_dh_compute_secret(context))
        {
            htls_set_error(context,HTLS_ERROR_INTERNAL);
            return false;
        }
        return true;
    }
    uint8_t curve_type=htls_reader_u8(&reader);
    uint16_t named_curve=htls_reader_u16(&reader);
    uint8_t point_length=htls_reader_u8(&reader);
    const uint8_t *point=htls_reader_bytes(&reader,point_length);
    if(!reader.flags.ok || (point==NULL) || (curve_type!=3) || (htls_ec_field_bytes(named_curve)==0))
    {
        htls_set_error(context,HTLS_ERROR_UNSUPPORTED);
        return false;
    }
    if(!HTLS_EC_GROUP_IS_RAW(named_curve)
            && !htls_ec_point_format_allowed(point[0],context->local_point_formats_set,
                                             context->local_supports_uncompressed,context->local_supports_compressed))
    {
        htls_set_error(context,HTLS_ERROR_ILLEGAL_PARAMETER);
        return false;
    }
    if((context->tls13_state!=NULL) && (context->tls13_supported_group_count>0)
            && !htls_tls13_client_supports_group(context,named_curve))
    {
        htls_set_error(context,HTLS_ERROR_ILLEGAL_PARAMETER);
        return false;
    }
    context->ec_named_curve=named_curve;
    size_t parameters_length=reader.htls_tls_offset;
    if(context->negotiated_version<=HTLS_VERSION_TLS11)
    {
        uint16_t legacy_signature_length=htls_reader_u16(&reader);
        const uint8_t *legacy_signature=htls_reader_bytes(&reader,legacy_signature_length);
        if(!reader.flags.ok || (legacy_signature==NULL) || (reader.htls_tls_offset!=reader.htls_tls_length))
        {
            htls_set_error(context,HTLS_ERROR_DECODE);
            return false;
        }
        uint8_t legacy_signature_input[64+2+1024+2+1+2+1024];
        if((64+parameters_length)>sizeof(legacy_signature_input))
        {
            htls_set_error(context,HTLS_ERROR_INTERNAL);
            return false;
        }
        memcpy(legacy_signature_input,context->client_random,32);
        memcpy(legacy_signature_input+32,context->server_random,32);
        memcpy(legacy_signature_input+64,body,parameters_length);
        bool legacy_verified=false;
        bool legacy_ecdsa=(context->suite_info!=NULL) && (context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_ECDHE_ECDSA);
        if(legacy_ecdsa)
        {
            static const uint8_t signature_algorithm_der_sha1[]=
            {
                0x30,0x09,0x06,0x07,0x2a,0x86,0x48,0xce,0x3d,0x04,0x01
            };
            legacy_verified=hx509_public_key_verify(context->peer_key.ec.spki,context->peer_key.ec.spki_length,
                                                    signature_algorithm_der_sha1,sizeof(signature_algorithm_der_sha1),
                                                    legacy_signature,legacy_signature_length,
                                                    legacy_signature_input,64+parameters_length);
        }
        else
        {
            hmd5_md5_t legacy_md5;
            hsha1_sha_t legacy_sha1;
            uint8_t legacy_hash[36];
            if((hmd5_md5(legacy_signature_input,64+parameters_length,legacy_md5)==0)
                    && (hsha1_sha(legacy_signature_input,64+parameters_length,legacy_sha1)==0))
            {
                memcpy(legacy_hash,legacy_md5,16);
                memcpy(legacy_hash+16,legacy_sha1,20);
                legacy_verified=htls_rsa_verify_raw(context->peer_key.rsa.n,context->peer_key.rsa.n_length,
                                                    context->peer_key.rsa.e,context->peer_key.rsa.e_length,
                                                    legacy_hash,sizeof(legacy_hash),legacy_signature,legacy_signature_length);
            }
        }
        if(!legacy_verified)
        {
            htls_set_error(context,HTLS_ERROR_DECRYPT);
            return false;
        }
        if(!htls_ec_public_compress(context->ec_named_curve,point,point_length,context->ec_public_state.peer_public_key.htls_tls_data,&context->ec_public_state.peer_public_key.htls_tls_length))
        {
            htls_set_error(context,HTLS_ERROR_UNSUPPORTED);
            return false;
        }
        return true;
    }
    uint8_t hash_algorithm=htls_reader_u8(&reader);
    uint8_t signature_algorithm=htls_reader_u8(&reader);
    uint16_t signature_length=htls_reader_u16(&reader);
    const uint8_t *signature=htls_reader_bytes(&reader,signature_length);
    if(!reader.flags.ok || (signature==NULL) || (reader.htls_tls_offset!=reader.htls_tls_length))
    {
        htls_set_error(context,HTLS_ERROR_DECODE);
        return false;
    }
    if((context->negotiated_version>=HTLS_VERSION_TLS12)
            && !htls_tls12_signature_scheme_offered(context,(uint16_t)(((uint16_t)hash_algorithm<<8)|signature_algorithm)))
    {
        htls_set_error(context,HTLS_ERROR_UNSUPPORTED);
        return false;
    }
    bool ecdsa_suite=(context->suite_info!=NULL) && (context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_ECDHE_ECDSA);
    bool rsa_suite=!ecdsa_suite;
    bool use_ecdsa=false;
    bool use_ed25519=false;
    bool use_ed448=false;
    bool use_rsa_pkcs1=false;
    uint8_t rsa_pkcs1_hash=4;
    bool use_rsa_pss=false;
    bool use_rsa_pss_pss=false;
    hpss_hash_algorithm_t pss_hash=HPSS_HASH_SHA256;
    if(rsa_suite)
    {
        if((signature_algorithm==1) && ((hash_algorithm==2) || (hash_algorithm==4) || (hash_algorithm==5) || (hash_algorithm==6)))
        {
            use_rsa_pkcs1=true;
            rsa_pkcs1_hash=hash_algorithm;
        }
        else if((hash_algorithm==HTLS_SIGNATURE_ALGORITHM_INTRINSIC_HASH) && (signature_algorithm==4))
        {
            use_rsa_pss=true;
            pss_hash=HPSS_HASH_SHA256;
        }
        else if((hash_algorithm==HTLS_SIGNATURE_ALGORITHM_INTRINSIC_HASH) && (signature_algorithm==5))
        {
            use_rsa_pss=true;
            pss_hash=HPSS_HASH_SHA384;
        }
        else if((hash_algorithm==HTLS_SIGNATURE_ALGORITHM_INTRINSIC_HASH) && (signature_algorithm==6))
        {
            use_rsa_pss=true;
            pss_hash=HPSS_HASH_SHA512;
        }
        else if((hash_algorithm==HTLS_SIGNATURE_ALGORITHM_INTRINSIC_HASH) && (signature_algorithm==9))
        {
            use_rsa_pss=true;
            use_rsa_pss_pss=true;
            pss_hash=HPSS_HASH_SHA256;
        }
        else if((hash_algorithm==HTLS_SIGNATURE_ALGORITHM_INTRINSIC_HASH) && (signature_algorithm==10))
        {
            use_rsa_pss=true;
            use_rsa_pss_pss=true;
            pss_hash=HPSS_HASH_SHA384;
        }
        else if((hash_algorithm==HTLS_SIGNATURE_ALGORITHM_INTRINSIC_HASH) && (signature_algorithm==11))
        {
            use_rsa_pss=true;
            use_rsa_pss_pss=true;
            pss_hash=HPSS_HASH_SHA512;
        }
        else
        {
            htls_set_error(context,HTLS_ERROR_UNSUPPORTED);
            return false;
        }
        if(use_rsa_pss_pss && context->peer_pss.flags.has_parameters
                && (context->peer_pss.htls_tls_hash!=pss_hash))
        {
            htls_set_error(context,HTLS_ERROR_UNSUPPORTED);
            return false;
        }
        if(use_rsa_pkcs1)
        {
            if(context->peer_key_type!=HTLS_CERTIFICATE_KEY_RSA)
            {
                htls_set_error(context,HTLS_ERROR_BAD_CERTIFICATE);
                return false;
            }
        }
        else
        {
            if(use_rsa_pss_pss)
            {
                if(context->peer_key_type!=HTLS_CERTIFICATE_KEY_RSA_PSS)
                {
                    htls_set_error(context,HTLS_ERROR_BAD_CERTIFICATE);
                    return false;
                }
            }
            else
            {
                if(context->peer_key_type!=HTLS_CERTIFICATE_KEY_RSA)
                {
                    htls_set_error(context,HTLS_ERROR_BAD_CERTIFICATE);
                    return false;
                }
            }
        }
    }
    else
    {
        if((hash_algorithm==2) && (signature_algorithm==3))
        {
            use_ecdsa=true;
        }
        else if((hash_algorithm==4) && (signature_algorithm==3))
        {
            use_ecdsa=true;
        }
        else if((hash_algorithm==5) && (signature_algorithm==3))
        {
            use_ecdsa=true;
        }
        else if((hash_algorithm==6) && (signature_algorithm==3))
        {
            use_ecdsa=true;
        }
        else if((hash_algorithm==HTLS_SIGNATURE_ALGORITHM_INTRINSIC_HASH) && (signature_algorithm==7))
        {
            use_ed25519=true;
        }
        else if((hash_algorithm==HTLS_SIGNATURE_ALGORITHM_INTRINSIC_HASH) && (signature_algorithm==8))
        {
            use_ed448=true;
        }
        else
        {
            htls_set_error(context,HTLS_ERROR_UNSUPPORTED);
            return false;
        }
        if(use_ecdsa && (context->peer_key_type!=HTLS_CERTIFICATE_KEY_EC))
        {
            htls_set_error(context,HTLS_ERROR_BAD_CERTIFICATE);
            return false;
        }
        if(use_ed25519 && (context->peer_key_type!=HTLS_CERTIFICATE_KEY_ED25519))
        {
            htls_set_error(context,HTLS_ERROR_BAD_CERTIFICATE);
            return false;
        }
        if(use_ed448 && (context->peer_key_type!=HTLS_CERTIFICATE_KEY_ED448))
        {
            htls_set_error(context,HTLS_ERROR_BAD_CERTIFICATE);
            return false;
        }
    }

    uint8_t signature_input[64+2+1024+2+1+2+1024];
    if((64+parameters_length) > sizeof(signature_input))
    {
        htls_set_error(context,HTLS_ERROR_INTERNAL);
        return false;
    }
    memcpy(signature_input,context->client_random,32);
    memcpy(signature_input+32,context->server_random,32);
    memcpy(signature_input+64,body,parameters_length);
    bool verified=false;
    if(use_ecdsa)
    {
        static const uint8_t signature_algorithm_der_sha1[]=
        {
            0x30,0x09,0x06,0x07,0x2a,0x86,0x48,0xce,0x3d,0x04,0x01
        };
        static const uint8_t signature_algorithm_der_sha256[]=
        {
            0x30,0x0a,0x06,0x08,0x2a,0x86,0x48,0xce,0x3d,0x04,0x03,0x02
        };
        static const uint8_t signature_algorithm_der_sha384[]=
        {
            0x30,0x0a,0x06,0x08,0x2a,0x86,0x48,0xce,0x3d,0x04,0x03,0x03
        };
        static const uint8_t signature_algorithm_der_sha512[]=
        {
            0x30,0x0a,0x06,0x08,0x2a,0x86,0x48,0xce,0x3d,0x04,0x03,0x04
        };
        const uint8_t *signature_algorithm_der=signature_algorithm_der_sha256;
        size_t signature_algorithm_der_length=sizeof(signature_algorithm_der_sha256);
        if(hash_algorithm==2)
        {
            signature_algorithm_der=signature_algorithm_der_sha1;
            signature_algorithm_der_length=sizeof(signature_algorithm_der_sha1);
        }
        else if(hash_algorithm==5)
        {
            signature_algorithm_der=signature_algorithm_der_sha384;
            signature_algorithm_der_length=sizeof(signature_algorithm_der_sha384);
        }
        else if(hash_algorithm==6)
        {
            signature_algorithm_der=signature_algorithm_der_sha512;
            signature_algorithm_der_length=sizeof(signature_algorithm_der_sha512);
        }
        verified=hx509_public_key_verify(context->peer_key.ec.spki,context->peer_key.ec.spki_length,signature_algorithm_der,signature_algorithm_der_length,signature,signature_length,signature_input,64+parameters_length);
    }
    else if(use_ed25519 || use_ed448)
    {
        static const uint8_t signature_algorithm_der_ed25519[]=
        {
            0x30,0x05,0x06,0x03,0x2b,0x65,0x70
        };
        static const uint8_t signature_algorithm_der_ed448[]=
        {
            0x30,0x05,0x06,0x03,0x2b,0x65,0x71
        };
        const uint8_t *signature_algorithm_der=use_ed25519?signature_algorithm_der_ed25519:signature_algorithm_der_ed448;
        size_t signature_algorithm_der_length=use_ed25519?sizeof(signature_algorithm_der_ed25519):sizeof(signature_algorithm_der_ed448);
        verified=hx509_public_key_verify(context->peer_key.ec.spki,context->peer_key.ec.spki_length,signature_algorithm_der,signature_algorithm_der_length,signature,signature_length,signature_input,64+parameters_length);
    }
    else if(use_rsa_pss)
    {
        hpss_hash_algorithm_t pss_mgf_hash=pss_hash;
        if((context->peer_key_type==HTLS_CERTIFICATE_KEY_RSA_PSS) && context->peer_pss.flags.has_parameters)
        {
            pss_mgf_hash=(hpss_hash_algorithm_t)context->peer_pss.mgf_hash;
        }
        verified=htls_rsa_pss_verify_dynamic(context->peer_key.rsa.n,context->peer_key.rsa.n_length,
                                             context->peer_key.rsa.e,context->peer_key.rsa.e_length,
                                             pss_hash,pss_mgf_hash,signature_input,64+parameters_length,
                                             signature,signature_length,0,false);
    }
    else
    {
        verified=htls_rsa_verify_message(rsa_pkcs1_hash,context->peer_key.rsa.n,context->peer_key.rsa.n_length,context->peer_key.rsa.e,context->peer_key.rsa.e_length,signature_input,64+parameters_length,signature,signature_length);
    }
    if(!verified)
    {
        htls_set_error(context,HTLS_ERROR_DECRYPT);
        return false;
    }
    if(!htls_ec_public_compress(context->ec_named_curve,point,point_length,context->ec_public_state.peer_public_key.htls_tls_data,&context->ec_public_state.peer_public_key.htls_tls_length))
    {
        htls_set_error(context,HTLS_ERROR_UNSUPPORTED);
        return false;
    }
    return true;
}

static bool htls_build_certificate_status(htls_context_t *context,uint8_t *body,size_t capacity,size_t *body_length)
{
    if((context->htls_tls_config.ocsp_response==NULL) || (context->htls_tls_config.ocsp_response_length==0)
            || (context->htls_tls_config.ocsp_response_length>0xFFFFFF))
    {
        return false;
    }
    htls_writer_t writer;
    htls_writer_init(&writer,body,capacity);
    htls_writer_u8(&writer,1);
    htls_writer_u24(&writer,(uint32_t)context->htls_tls_config.ocsp_response_length);
    htls_writer_bytes(&writer,context->htls_tls_config.ocsp_response,context->htls_tls_config.ocsp_response_length);
    if(!writer.flags.ok)
    {
        return false;
    }
    *body_length=writer.htls_tls_length;
    return true;
}

static bool htls_parse_certificate_status(htls_context_t *context,const uint8_t *body,size_t body_length)
{
    htls_reader_t reader;
    htls_reader_init(&reader,body,body_length);
    uint8_t status_type=htls_reader_u8(&reader);
    uint32_t response_length=htls_reader_u24(&reader);
    const uint8_t *response=htls_reader_bytes(&reader,response_length);
    if(!reader.flags.ok || (status_type!=1) || (response==NULL)
            || (reader.htls_tls_offset!=reader.htls_tls_length))
    {
        htls_set_error(context,HTLS_ERROR_DECODE);
        return false;
    }
    context->flags.ocsp_status_received=true;
    if(context->htls_tls_config.flags.verify_ocsp_stapling)
    {
        if((context->peer_leaf_certificate==NULL) || (context->peer_issuer_certificate==NULL))
        {
            htls_set_error(context,HTLS_ERROR_BAD_CERTIFICATE);
            return false;
        }
        hx509_ocsp_cert_status_t status=HX509_OCSP_STATUS_UNKNOWN;
        if(!hx509_certificate_check_ocsp(context->peer_leaf_certificate,context->peer_leaf_certificate_length,
                                         context->peer_issuer_certificate,context->peer_issuer_certificate_length,
                                         response,response_length,&status)
                || (status!=HX509_OCSP_STATUS_GOOD))
        {
            htls_set_error(context,HTLS_ERROR_BAD_CERTIFICATE);
            return false;
        }
    }
    if(context->htls_tls_config.ocsp_response_callback!=NULL)
    {
        context->htls_tls_config.ocsp_response_callback(context,response,response_length,context->htls_tls_config.ocsp_response_usr);
    }
    return true;
}

static bool htls_build_certificate_request(htls_context_t *context,uint8_t *body,size_t capacity,size_t *body_length)
{
    htls_writer_t writer;
    bool gost_requested=htls_gost_context_selected_suite(context);
    htls_writer_init(&writer,body,capacity);
    if(gost_requested)
    {
        /* GOST profile仅允许证书类型67/68。 */
        htls_writer_u8(&writer,2);
        htls_writer_u8(&writer,67);
        htls_writer_u8(&writer,68);
    }
    else
    {
        htls_writer_u8(&writer,3);
        htls_writer_u8(&writer,1);
        htls_writer_u8(&writer,2);
        htls_writer_u8(&writer,64);
    }
    if(context->negotiated_version>=HTLS_VERSION_TLS12)
    {
        if(gost_requested)
        {
            /* GOST TLS1.2 CertificateRequest仅通告GOST签名算法(8,64)/(8,65)。 */
            htls_writer_u16(&writer,4);
            htls_writer_u16(&writer,HTLS_SIGNATURE_ALGORITHM_GOST_2012_256);
            htls_writer_u16(&writer,HTLS_SIGNATURE_ALGORITHM_GOST_2012_512);
        }
        else if(context->htls_tls_config.flags.omit_signature_algorithms)
        {
            /* RFC5246：空列表表示仅支持默认SHA1算法。 */
            htls_writer_u16(&writer,0);
        }
        else
        {
            htls_writer_u16(&writer,54);
            htls_writer_u16(&writer,HTLS_SIGNATURE_ALGORITHM_RSA_SHA256);
            htls_writer_u16(&writer,HTLS_SIGNATURE_ALGORITHM_RSA_SHA384);
            htls_writer_u16(&writer,HTLS_SIGNATURE_ALGORITHM_RSA_SHA512);
            htls_writer_u16(&writer,HTLS_SIGNATURE_ALGORITHM_RSA_PSS_RSAE_SHA256);
            htls_writer_u16(&writer,HTLS_SIGNATURE_ALGORITHM_RSA_PSS_RSAE_SHA384);
            htls_writer_u16(&writer,HTLS_SIGNATURE_ALGORITHM_RSA_PSS_RSAE_SHA512);
            htls_writer_u16(&writer,HTLS_SIGNATURE_ALGORITHM_RSA_PSS_PSS_SHA256);
            htls_writer_u16(&writer,HTLS_SIGNATURE_ALGORITHM_RSA_PSS_PSS_SHA384);
            htls_writer_u16(&writer,HTLS_SIGNATURE_ALGORITHM_RSA_PSS_PSS_SHA512);
            htls_writer_u16(&writer,HTLS_SIGNATURE_ALGORITHM_ECDSA_SHA256);
            htls_writer_u16(&writer,HTLS_SIGNATURE_ALGORITHM_ECDSA_SHA384);
            htls_writer_u16(&writer,HTLS_SIGNATURE_ALGORITHM_ECDSA_SHA512);
            htls_writer_u16(&writer,HTLS_SIGNATURE_ALGORITHM_ED25519);
            htls_writer_u16(&writer,HTLS_SIGNATURE_ALGORITHM_ED448);
            htls_writer_u16(&writer,HTLS_SIGNATURE_ALGORITHM_DSA_SHA256);
            htls_writer_u16(&writer,HTLS_SIGNATURE_ALGORITHM_DSA_SHA384);
            htls_writer_u16(&writer,HTLS_SIGNATURE_ALGORITHM_DSA_SHA512);
            htls_writer_u16(&writer,HTLS_SIGNATURE_ALGORITHM_SM2_SM3);
            htls_writer_u16(&writer,HTLS_SIGNATURE_ALGORITHM_RSA_SHA3_256);
            htls_writer_u16(&writer,HTLS_SIGNATURE_ALGORITHM_RSA_SHA3_384);
            htls_writer_u16(&writer,HTLS_SIGNATURE_ALGORITHM_RSA_SHA3_512);
            htls_writer_u16(&writer,HTLS_SIGNATURE_ALGORITHM_ECDSA_SHA3_256);
            htls_writer_u16(&writer,HTLS_SIGNATURE_ALGORITHM_ECDSA_SHA3_384);
            htls_writer_u16(&writer,HTLS_SIGNATURE_ALGORITHM_ECDSA_SHA3_512);
            htls_writer_u16(&writer,HTLS_SIGNATURE_ALGORITHM_ECDSA_BRAINPOOLP256R1TLS13_SHA256);
            htls_writer_u16(&writer,HTLS_SIGNATURE_ALGORITHM_ECDSA_BRAINPOOLP384R1TLS13_SHA384);
            htls_writer_u16(&writer,HTLS_SIGNATURE_ALGORITHM_ECDSA_BRAINPOOLP512R1TLS13_SHA512);
        }
    }

    {
        uint8_t authorities[2048];
        htls_writer_t authorities_writer;
        htls_writer_init(&authorities_writer,authorities,sizeof(authorities));
        if((context->htls_tls_config.client_trust_anchors!=NULL) && (context->htls_tls_config.client_trust_anchor_count>0))
        {
            for(size_t i=0; i<context->htls_tls_config.client_trust_anchor_count; i++)
            {
                const htls_certificate_t *anchor=&context->htls_tls_config.client_trust_anchors[i];
                if((anchor->der==NULL) || (anchor->length==0))
                {
                    continue;
                }
                hasn1_file_pem_object_t certificate_object;
                if(!hasn1_file_pem_parse_object(anchor->der,anchor->length,"CERTIFICATE",&certificate_object,NULL,NULL)
                        || (certificate_object.type!=HASN1_FILE_PEM_OBJECT_TYPE_CERTIFICATE))
                {
                    continue;
                }
                const hasn1_file_pem_slice_t *subject=&certificate_object.data.certificate.subject;
                if((subject->data==NULL) || (subject->length==0) || (subject->length>0xFFFF))
                {
                    continue;
                }
                htls_writer_u16(&authorities_writer,(uint16_t)subject->length);
                htls_writer_bytes(&authorities_writer,subject->data,subject->length);
                if(!authorities_writer.flags.ok)
                {
                    break;
                }
            }
        }
        htls_writer_u16(&writer,(uint16_t)authorities_writer.htls_tls_length);
        htls_writer_bytes(&writer,authorities,authorities_writer.htls_tls_length);
    }
    if(!writer.flags.ok)
    {
        return false;
    }
    *body_length=writer.htls_tls_length;
    return true;
}

static bool htls_parse_certificate_request(htls_context_t *context,const uint8_t *body,size_t body_length)
{
    if(context->flags.client_certificate_type_mismatch)
    {
        htls_set_error(context,HTLS_ERROR_WRONG_CERTIFICATE_TYPE);
        return false;
    }
    htls_reader_t reader;
    htls_reader_init(&reader,body,body_length);
    uint8_t certificate_types_length=htls_reader_u8(&reader);
    const uint8_t *certificate_types=htls_reader_bytes(&reader,certificate_types_length);
    uint16_t signature_algorithms_length=0;
    const uint8_t *signature_algorithms=NULL;
    if(context->negotiated_version>=HTLS_VERSION_TLS12)
    {
        signature_algorithms_length=htls_reader_u16(&reader);
        signature_algorithms=htls_reader_bytes(&reader,signature_algorithms_length);
    }
    uint16_t authorities_length=htls_reader_u16(&reader);
    const uint8_t *authorities=htls_reader_bytes(&reader,authorities_length);
    if(!reader.flags.ok || (certificate_types==NULL)
            || ((signature_algorithms_length>0) && (signature_algorithms==NULL))
            || ((authorities_length>0) && (authorities==NULL)))
    {
        htls_set_error(context,HTLS_ERROR_DECODE);
        return false;
    }
    bool supports_rsa_sign=false;
    bool supports_ecdsa_sign=false;
    bool supports_dsa_sign=false;
    bool supports_gost256_sign=false;
    bool supports_gost512_sign=false;
    bool supports_dsa_sha256=false;
    bool supports_dsa_sha384=false;
    bool supports_dsa_sha512=false;
    bool supports_sm2_sm3=false;
    bool supports_rsa_sha3_256=false;
    bool supports_rsa_sha3_384=false;
    bool supports_rsa_sha3_512=false;
    bool supports_ecdsa_sha3_256=false;
    bool supports_ecdsa_sha3_384=false;
    bool supports_ecdsa_sha3_512=false;
    for(size_t i=0; i<certificate_types_length; i++)
    {
        if(certificate_types[i]==1)
        {
            supports_rsa_sign=true;
        }
        if(certificate_types[i]==64)
        {
            supports_ecdsa_sign=true;
        }
        if(certificate_types[i]==2)
        {
            supports_dsa_sign=true;
        }
        if(certificate_types[i]==67)
        {
            supports_gost256_sign=true;
        }
        if(certificate_types[i]==68)
        {
            supports_gost512_sign=true;
        }
    }
    bool supports_rsa_sha1=false;
    bool supports_ecdsa_sha1=false;
    bool supports_rsa_sha256=false;
    bool supports_rsa_sha384=false;
    bool supports_rsa_sha512=false;
    bool supports_rsa_pss_sha256=false;
    bool supports_rsa_pss_sha384=false;
    bool supports_rsa_pss_sha512=false;
    bool supports_rsa_pss_pss_sha256=false;
    bool supports_rsa_pss_pss_sha384=false;
    bool supports_rsa_pss_pss_sha512=false;
    bool supports_ecdsa_sha256=false;
    bool supports_ecdsa_sha384=false;
    bool supports_ecdsa_sha512=false;
    bool supports_ed25519=false;
    bool supports_ed448=false;
    bool supports_gost256=false;
    bool supports_gost512=false;
    if(context->negotiated_version<=HTLS_VERSION_TLS11)
    {
        supports_rsa_sha1=true;
        supports_ecdsa_sha1=true;
        supports_rsa_sha256=true;
        supports_rsa_sha384=true;
        supports_rsa_sha512=true;
        supports_ecdsa_sha256=true;
        supports_ecdsa_sha384=true;
        supports_ecdsa_sha512=true;
    }
    for(size_t i=0; (i+1)<signature_algorithms_length; i+=2)
    {
        uint16_t algorithm=(uint16_t)(((uint16_t)signature_algorithms[i]<<8)|signature_algorithms[i+1]);
        if(algorithm==HTLS_SIGNATURE_ALGORITHM_RSA_SHA1)
        {
            supports_rsa_sha1=true;
        }
        if(algorithm==HTLS_SIGNATURE_ALGORITHM_ECDSA_SHA1)
        {
            supports_ecdsa_sha1=true;
        }
        if(algorithm==HTLS_SIGNATURE_ALGORITHM_RSA_SHA256)
        {
            supports_rsa_sha256=true;
        }
        if(algorithm==HTLS_SIGNATURE_ALGORITHM_RSA_SHA384)
        {
            supports_rsa_sha384=true;
        }
        if(algorithm==HTLS_SIGNATURE_ALGORITHM_RSA_SHA512)
        {
            supports_rsa_sha512=true;
        }
        if(algorithm==HTLS_SIGNATURE_ALGORITHM_RSA_PSS_RSAE_SHA256)
        {
            supports_rsa_pss_sha256=true;
        }
        if(algorithm==HTLS_SIGNATURE_ALGORITHM_RSA_PSS_RSAE_SHA384)
        {
            supports_rsa_pss_sha384=true;
        }
        if(algorithm==HTLS_SIGNATURE_ALGORITHM_RSA_PSS_RSAE_SHA512)
        {
            supports_rsa_pss_sha512=true;
        }
        if(algorithm==HTLS_SIGNATURE_ALGORITHM_RSA_PSS_PSS_SHA256)
        {
            supports_rsa_pss_pss_sha256=true;
        }
        if(algorithm==HTLS_SIGNATURE_ALGORITHM_RSA_PSS_PSS_SHA384)
        {
            supports_rsa_pss_pss_sha384=true;
        }
        if(algorithm==HTLS_SIGNATURE_ALGORITHM_RSA_PSS_PSS_SHA512)
        {
            supports_rsa_pss_pss_sha512=true;
        }
        if(algorithm==HTLS_SIGNATURE_ALGORITHM_ECDSA_SHA256)
        {
            supports_ecdsa_sha256=true;
        }
        if(algorithm==HTLS_SIGNATURE_ALGORITHM_ECDSA_SHA384)
        {
            supports_ecdsa_sha384=true;
        }
        if(algorithm==HTLS_SIGNATURE_ALGORITHM_ECDSA_SHA512)
        {
            supports_ecdsa_sha512=true;
        }
        if(algorithm==HTLS_SIGNATURE_ALGORITHM_ED25519)
        {
            supports_ed25519=true;
        }
        if(algorithm==HTLS_SIGNATURE_ALGORITHM_ED448)
        {
            supports_ed448=true;
        }
        if(algorithm==HTLS_SIGNATURE_ALGORITHM_GOST_2012_256)
        {
            supports_gost256=true;
        }
        if(algorithm==HTLS_SIGNATURE_ALGORITHM_GOST_2012_512)
        {
            supports_gost512=true;
        }
        if(algorithm==HTLS_SIGNATURE_ALGORITHM_DSA_SHA256)
        {
            supports_dsa_sha256=true;
        }
        if(algorithm==HTLS_SIGNATURE_ALGORITHM_DSA_SHA384)
        {
            supports_dsa_sha384=true;
        }
        if(algorithm==HTLS_SIGNATURE_ALGORITHM_DSA_SHA512)
        {
            supports_dsa_sha512=true;
        }
        if(algorithm==HTLS_SIGNATURE_ALGORITHM_SM2_SM3)
        {
            supports_sm2_sm3=true;
        }
        if(algorithm==HTLS_SIGNATURE_ALGORITHM_RSA_SHA3_256) supports_rsa_sha3_256=true;
        if(algorithm==HTLS_SIGNATURE_ALGORITHM_RSA_SHA3_384) supports_rsa_sha3_384=true;
        if(algorithm==HTLS_SIGNATURE_ALGORITHM_RSA_SHA3_512) supports_rsa_sha3_512=true;
        if(algorithm==HTLS_SIGNATURE_ALGORITHM_ECDSA_SHA3_256) supports_ecdsa_sha3_256=true;
        if(algorithm==HTLS_SIGNATURE_ALGORITHM_ECDSA_SHA3_384) supports_ecdsa_sha3_384=true;
        if(algorithm==HTLS_SIGNATURE_ALGORITHM_ECDSA_SHA3_512) supports_ecdsa_sha3_512=true;
    }
    if((context->negotiated_version>=HTLS_VERSION_TLS12) && (signature_algorithms_length==0))
    {
        /* RFC5246：CertificateRequest未携带signature_algorithms时默认SHA1。 */
        supports_rsa_sha1=true;
        supports_ecdsa_sha1=true;
    }
    context->flags.client_certificate_rsa_allowed=supports_rsa_sign && supports_rsa_sha256;
    context->flags.client_certificate_rsa_sha1_allowed=supports_rsa_sign && supports_rsa_sha1;
    context->flags.client_certificate_rsa_sha384_allowed=supports_rsa_sign && supports_rsa_sha384;
    context->flags.client_certificate_rsa_sha512_allowed=supports_rsa_sign && supports_rsa_sha512;
    context->flags.client_certificate_rsa_sha3_256_allowed=supports_rsa_sign && supports_rsa_sha3_256;
    context->flags.client_certificate_rsa_sha3_384_allowed=supports_rsa_sign && supports_rsa_sha3_384;
    context->flags.client_certificate_rsa_sha3_512_allowed=supports_rsa_sign && supports_rsa_sha3_512;
    context->flags.client_certificate_rsa_pss_sha256_allowed=supports_rsa_sign && supports_rsa_pss_sha256;
    context->flags.client_certificate_rsa_pss_sha384_allowed=supports_rsa_sign && supports_rsa_pss_sha384;
    context->flags.client_certificate_rsa_pss_sha512_allowed=supports_rsa_sign && supports_rsa_pss_sha512;
    context->flags.client_certificate_rsa_pss_pss_sha256_allowed=supports_rsa_sign && supports_rsa_pss_pss_sha256;
    context->flags.client_certificate_rsa_pss_pss_sha384_allowed=supports_rsa_sign && supports_rsa_pss_pss_sha384;
    context->flags.client_certificate_rsa_pss_pss_sha512_allowed=supports_rsa_sign && supports_rsa_pss_pss_sha512;
    context->flags.client_certificate_ecdsa_sha1_allowed=supports_ecdsa_sign && supports_ecdsa_sha1;
    context->flags.client_certificate_ecdsa_sha256_allowed=supports_ecdsa_sign && supports_ecdsa_sha256;
    context->flags.client_certificate_ecdsa_sha384_allowed=supports_ecdsa_sign && supports_ecdsa_sha384;
    context->flags.client_certificate_ecdsa_sha512_allowed=supports_ecdsa_sign && supports_ecdsa_sha512;
    context->flags.client_certificate_ecdsa_sha3_256_allowed=supports_ecdsa_sign && supports_ecdsa_sha3_256;
    context->flags.client_certificate_ecdsa_sha3_384_allowed=supports_ecdsa_sign && supports_ecdsa_sha3_384;
    context->flags.client_certificate_ecdsa_sha3_512_allowed=supports_ecdsa_sign && supports_ecdsa_sha3_512;
    context->flags.client_certificate_ecdsa_allowed=context->flags.client_certificate_ecdsa_sha1_allowed
                                              || context->flags.client_certificate_ecdsa_sha256_allowed
                                              || context->flags.client_certificate_ecdsa_sha384_allowed
                                              || context->flags.client_certificate_ecdsa_sha512_allowed;
    context->flags.client_certificate_dsa_allowed=supports_dsa_sign && (supports_dsa_sha256 || supports_dsa_sha384 || supports_dsa_sha512);
    context->flags.client_certificate_sm2_allowed=supports_ecdsa_sign && supports_sm2_sm3;
    context->flags.client_certificate_ed25519_allowed=supports_ecdsa_sign && supports_ed25519;
    context->flags.client_certificate_ed448_allowed=supports_ecdsa_sign && supports_ed448;
    context->flags.client_certificate_gost_256_allowed=supports_gost256_sign && supports_gost256;
    context->flags.client_certificate_gost_512_allowed=supports_gost512_sign && supports_gost512;
    bool rsa_pss_allowed=context->flags.client_certificate_rsa_pss_sha256_allowed
                         || context->flags.client_certificate_rsa_pss_sha384_allowed
                         || context->flags.client_certificate_rsa_pss_sha512_allowed;
    bool rsa_pss_pss_allowed=context->flags.client_certificate_rsa_pss_pss_sha256_allowed
                             || context->flags.client_certificate_rsa_pss_pss_sha384_allowed
                             || context->flags.client_certificate_rsa_pss_pss_sha512_allowed;
    if(!context->flags.client_certificate_rsa_allowed
            && !context->flags.client_certificate_rsa_sha384_allowed
            && !context->flags.client_certificate_rsa_sha512_allowed
            && !rsa_pss_allowed && !rsa_pss_pss_allowed
            && !context->flags.client_certificate_ecdsa_allowed
            && !context->flags.client_certificate_ed25519_allowed
            && !context->flags.client_certificate_ed448_allowed
            && !context->flags.client_certificate_gost_256_allowed
            && !context->flags.client_certificate_gost_512_allowed)
    {
        htls_set_error(context,HTLS_ERROR_UNSUPPORTED);
        return false;
    }
    bool ca_allowed=true;
    if(authorities_length>0)
    {
        const uint8_t *client_certificate=context->htls_tls_config.certificate;
        size_t client_certificate_length=context->htls_tls_config.certificate_length;
        if((context->htls_tls_config.certificate_chain!=NULL) && (context->htls_tls_config.certificate_chain_count>0))
        {
            client_certificate=context->htls_tls_config.certificate_chain[0].der;
            client_certificate_length=context->htls_tls_config.certificate_chain[0].length;
        }
        if((client_certificate!=NULL) && (client_certificate_length>0))
        {
            hasn1_file_pem_object_t client_certificate_object;
            if(hasn1_file_pem_parse_object(client_certificate,client_certificate_length,"CERTIFICATE",&client_certificate_object,NULL,NULL)
                    && (client_certificate_object.type==HASN1_FILE_PEM_OBJECT_TYPE_CERTIFICATE))
            {
                const hasn1_file_pem_slice_t *issuer=&client_certificate_object.data.certificate.issuer;
                ca_allowed=false;
                size_t offset=0;
                while((offset+2)<=authorities_length)
                {
                    uint16_t name_length=(uint16_t)(((uint16_t)authorities[offset]<<8)|authorities[offset+1]);
                    offset+=2;
                    if((offset+name_length)>authorities_length)
                    {
                        break;
                    }
                    if((name_length==issuer->length)
                            && (issuer->data!=NULL)
                            && (memcmp(authorities+offset,issuer->data,name_length)==0))
                    {
                        ca_allowed=true;
                        break;
                    }
                    offset+=name_length;
                }
            }
        }
    }
    context->flags.client_certificate_ca_allowed=ca_allowed;
    context->flags.client_certificate_requested=true;
    return true;
}

static bool htls_client_certificate_compatible(const htls_context_t *context)
{
    if(context->flags.client_certificate_type_mismatch)
    {
        return false;
    }
    {
        const uint8_t *certificate_types=NULL;
        size_t certificate_type_count=0;
        htls_tls_config_effective_certificate_types(&context->htls_tls_config,false,
                &certificate_types,&certificate_type_count);
        if(!htls_certificate_type_list_contains(certificate_types,certificate_type_count,context->client_certificate_type))
        {
            return false;
        }
    }
    if(context->htls_tls_config.flags.require_client_ca_match && !context->flags.client_certificate_ca_allowed)
    {
        return false;
    }
    {
        const uint8_t *leaf=context->htls_tls_config.certificate;
        size_t leaf_length=context->htls_tls_config.certificate_length;
        if((context->htls_tls_config.certificate_chain!=NULL) && (context->htls_tls_config.certificate_chain_count>0))
        {
            leaf=context->htls_tls_config.certificate_chain[0].der;
            leaf_length=context->htls_tls_config.certificate_chain[0].length;
        }
        if((leaf!=NULL) && (leaf_length>0) && !htls_tls13_client_cert_signature_allowed(context,leaf,leaf_length))
        {
            return false;
        }
    }
    switch(context->certificate_key_type)
    {
    case HTLS_CERTIFICATE_KEY_ED25519:
        return context->flags.client_certificate_ed25519_allowed;
    case HTLS_CERTIFICATE_KEY_ED448:
        return context->flags.client_certificate_ed448_allowed;
    case HTLS_CERTIFICATE_KEY_RSA_PSS:
        if(context->certificate_pss.flags.has_parameters)
        {
            if(context->certificate_pss.htls_tls_hash==HPSS_HASH_SHA256)
            {
                return context->flags.client_certificate_rsa_pss_pss_sha256_allowed;
            }
            if(context->certificate_pss.htls_tls_hash==HPSS_HASH_SHA384)
            {
                return context->flags.client_certificate_rsa_pss_pss_sha384_allowed;
            }
            if(context->certificate_pss.htls_tls_hash==HPSS_HASH_SHA512)
            {
                return context->flags.client_certificate_rsa_pss_pss_sha512_allowed;
            }
            return false;
        }
        return context->flags.client_certificate_rsa_pss_pss_sha256_allowed
               || context->flags.client_certificate_rsa_pss_pss_sha384_allowed
               || context->flags.client_certificate_rsa_pss_pss_sha512_allowed;
    case HTLS_CERTIFICATE_KEY_DSA:
        return context->flags.client_certificate_dsa_allowed;
    case HTLS_CERTIFICATE_KEY_SM2:
        return context->flags.client_certificate_sm2_allowed;
    case HTLS_CERTIFICATE_KEY_GOST_256:
    case HTLS_CERTIFICATE_KEY_GOST_512:
    {
        if(context->flags.tls13)
        {
            if((uint8_t)context->htls_tls_config.gost_curve>(uint8_t)HTLS_GOST_CURVE_GC512C)
            {
                return false;
            }
            uint16_t scheme=(uint16_t)(HTLS_SIGNATURE_SCHEME_GOST_2012_256A+(uint16_t)context->htls_tls_config.gost_curve);
            return htls_tls13_peer_sig_alg_present(context,scheme);
        }
        return (context->certificate_key_type==HTLS_CERTIFICATE_KEY_GOST_256)
               ?context->flags.client_certificate_gost_256_allowed
               :context->flags.client_certificate_gost_512_allowed;
    }
    case HTLS_CERTIFICATE_KEY_PQ:
    {
        uint16_t scheme=htls_pq_tls_scheme(context->certificate_pq_algorithm);
        return (scheme!=0) && htls_tls13_peer_sig_alg_present(context,scheme);
    }
    case HTLS_CERTIFICATE_KEY_STATEFUL:
    {
        uint16_t scheme=htls_hsm_stateful_tls_scheme(&context->htls_tls_config);
        return (scheme!=0) && htls_tls13_peer_sig_alg_present(context,scheme);
    }
    case HTLS_CERTIFICATE_KEY_RSA:
        if(context->flags.tls13)
        {
            return context->flags.client_certificate_rsa_pss_sha256_allowed
                   || context->flags.client_certificate_rsa_pss_sha384_allowed
                   || context->flags.client_certificate_rsa_pss_sha512_allowed;
        }
        return context->flags.client_certificate_rsa_allowed
               || context->flags.client_certificate_rsa_sha1_allowed
               || context->flags.client_certificate_rsa_sha384_allowed
               || context->flags.client_certificate_rsa_sha512_allowed
               || context->flags.client_certificate_rsa_sha3_256_allowed
               || context->flags.client_certificate_rsa_sha3_384_allowed
               || context->flags.client_certificate_rsa_sha3_512_allowed;
    case HTLS_CERTIFICATE_KEY_EC:
    {
        uint16_t curve=context->certificate_ec_named_curve;
        if((curve==HTLS_NAMED_CURVE_SECP256R1) || (curve==HTLS_NAMED_CURVE_SECP224R1)
                || (curve==HTLS_NAMED_CURVE_SECP256K1) || (curve==HTLS_NAMED_CURVE_BRAINPOOLP256R1))
        {
            return context->flags.client_certificate_ecdsa_sha256_allowed
                   || context->flags.client_certificate_ecdsa_sha1_allowed
                   || context->flags.client_certificate_ecdsa_sha3_256_allowed;
        }
        if((curve==HTLS_NAMED_CURVE_SECP384R1) || (curve==HTLS_NAMED_CURVE_BRAINPOOLP384R1))
        {
            return context->flags.client_certificate_ecdsa_sha384_allowed
                   || context->flags.client_certificate_ecdsa_sha1_allowed
                   || context->flags.client_certificate_ecdsa_sha3_384_allowed;
        }
        if((curve==HTLS_NAMED_CURVE_SECP521R1) || (curve==HTLS_NAMED_CURVE_BRAINPOOLP512R1))
        {
            return context->flags.client_certificate_ecdsa_sha512_allowed
                   || context->flags.client_certificate_ecdsa_sha1_allowed
                   || context->flags.client_certificate_ecdsa_sha3_512_allowed;
        }
        return context->flags.client_certificate_ecdsa_allowed;
    }
    default:
        return false;
    }
}

static bool htls_build_certificate_verify_with_buffer(htls_context_t *context,uint8_t *body,size_t capacity,size_t *body_length,uint8_t *signature,size_t signature_capacity)
{
    size_t signature_length=signature_capacity;
    uint8_t hash_algorithm=0;
    uint8_t signature_algorithm=0;
    if(context->negotiated_version<=HTLS_VERSION_TLS11)
    {
        if(context->certificate_key_type==HTLS_CERTIFICATE_KEY_EC)
        {
            if((context->htls_tls_config.hsm_key==NULL)
                    && ((context->htls_tls_config.ec_private_key==NULL) || (context->htls_tls_config.ec_private_key_length==0)))
            {
                return false;
            }
            uint16_t legacy_curve=htls_ec_named_curve_from_config(context->htls_tls_config.ec_curve);
            if((context->htls_tls_config.hsm_key!=NULL) && (context->certificate_ec_named_curve!=0))
            {
                legacy_curve=context->certificate_ec_named_curve;
            }
            if(legacy_curve==0)
            {
                legacy_curve=context->certificate_ec_named_curve;
            }
            if(context->htls_tls_config.hsm_key!=NULL)
            {
                if((legacy_curve==0) || (context->transcript_buffer==NULL) || context->flags.transcript_overflow)
                {
                    return false;
                }
                hx509_private_key_t key;
                memset(&key,0,sizeof(key));
                key.hsm_key=context->htls_tls_config.hsm_key;
                if(!htls_tls_sign_key(context,HX509_SIGNATURE_ALGORITHM_ECDSA_SHA1,
                                      context->transcript_buffer,context->transcript_length,
                                      &key,signature,&signature_length))
                {
                    htls_secure_zero(&key,sizeof(key));
                    return false;
                }
                htls_secure_zero(&key,sizeof(key));
            }
            else
            {
                uint8_t legacy_hash[20];
                if((legacy_curve==0) || !htls_transcript_hash_sha1(context,legacy_hash))
                {
                    return false;
                }
                if(!htls_ecdsa_sign_hash(legacy_curve,context->htls_tls_config.ec_private_key,context->htls_tls_config.ec_private_key_length,
                                         legacy_hash,sizeof(legacy_hash),signature,&signature_length))
                {
                    return false;
                }
            }
        }
        else if(context->certificate_key_type==HTLS_CERTIFICATE_KEY_RSA)
        {
            if(context->htls_tls_config.hsm_key!=NULL)
            {
                htls_hsm_record_error(context,HHSM_ERR_NOT_SUPPORTED);
                return false;
            }
            uint8_t legacy_hash[36];
            if(!htls_transcript_hash_md5_sha1(context,legacy_hash))
            {
                return false;
            }
            if(!htls_rsa_sign_raw_config(&context->htls_tls_config,legacy_hash,sizeof(legacy_hash),signature,&signature_length))
            {
                return false;
            }
        }
        else
        {
            return false;
        }
        htls_writer_t legacy_writer;
        htls_writer_init(&legacy_writer,body,capacity);
        htls_writer_u16(&legacy_writer,(uint16_t)signature_length);
        htls_writer_bytes(&legacy_writer,signature,signature_length);
        if(!legacy_writer.flags.ok)
        {
            return false;
        }
        *body_length=legacy_writer.htls_tls_length;
        return true;
    }
    if((context->certificate_key_type==HTLS_CERTIFICATE_KEY_GOST_256)
            || (context->certificate_key_type==HTLS_CERTIFICATE_KEY_GOST_512))
    {
        bool is512=(context->certificate_key_type==HTLS_CERTIFICATE_KEY_GOST_512);
        const hgost_curve_t *curve=htls_gost_curve_from_index((uint8_t)context->htls_tls_config.gost_curve);
        if((curve==NULL) || (curve->bytes!=(is512?64u:32u))
                || (context->transcript_buffer==NULL) || context->flags.transcript_overflow
                || (signature_length<(2*curve->bytes)))
        {
            return false;
        }
        if(context->htls_tls_config.hsm_key!=NULL)
        {
            if(!htls_hsm_sign_gost(context,is512,context->transcript_buffer,context->transcript_length,signature,&signature_length))
            {
                return false;
            }
        }
        else
        {
            uint8_t private_key_le[64];
            if(!htls_gost_config_private_le(&context->htls_tls_config,curve,private_key_le))
            {
                htls_secure_zero(private_key_le,sizeof(private_key_le));
                return false;
            }
            if(!htls_gost_sign_message(curve,private_key_le,context->transcript_buffer,context->transcript_length,signature))
            {
                htls_secure_zero(private_key_le,sizeof(private_key_le));
                return false;
            }
            htls_secure_zero(private_key_le,sizeof(private_key_le));
            signature_length=2*curve->bytes;
        }
        hash_algorithm=HTLS_SIGNATURE_ALGORITHM_INTRINSIC_HASH;
        signature_algorithm=is512?65:64;
    }
    else if((context->certificate_key_type==HTLS_CERTIFICATE_KEY_ED25519)
            || (context->certificate_key_type==HTLS_CERTIFICATE_KEY_ED448))
    {
        bool ed25519=(context->certificate_key_type==HTLS_CERTIFICATE_KEY_ED25519);
        if((ed25519 && !context->flags.client_certificate_ed25519_allowed)
                || (!ed25519 && !context->flags.client_certificate_ed448_allowed)
                || ((context->htls_tls_config.hsm_key==NULL) && (context->htls_tls_config.eddsa_private_key==NULL))
                || (context->transcript_buffer==NULL)
                || context->flags.transcript_overflow)
        {
            return false;
        }
        hx509_private_key_t key;
        memset(&key,0,sizeof(key));
        if(context->htls_tls_config.hsm_key!=NULL)
        {
            key.hsm_key=context->htls_tls_config.hsm_key;
        }
        else
        {
            key.eddsa_secret=context->htls_tls_config.eddsa_private_key;
            key.eddsa_secret_length=context->htls_tls_config.eddsa_private_key_length;
        }
        hx509_signature_algorithm_t algorithm=ed25519?HX509_SIGNATURE_ALGORITHM_ED25519:HX509_SIGNATURE_ALGORITHM_ED448;
        if(!htls_tls_sign_key(context,algorithm,context->transcript_buffer,context->transcript_length,&key,signature,&signature_length))
        {
            htls_secure_zero(&key,sizeof(key));
            return false;
        }
        htls_secure_zero(&key,sizeof(key));
        hash_algorithm=HTLS_SIGNATURE_ALGORITHM_INTRINSIC_HASH;
        signature_algorithm=ed25519?7:8;
    }
    else if(context->certificate_key_type==HTLS_CERTIFICATE_KEY_DSA)
    {
        const htls_tls_config_t *config=&context->htls_tls_config;
        if(!context->flags.client_certificate_dsa_allowed
                || ((config->hsm_key==NULL)
                    && ((config->dsa_p==NULL) || (config->dsa_q==NULL) || (config->dsa_g==NULL) || (config->dsa_x==NULL)
                        || (config->dsa_p_length>HDSA_MAX_P_BYTES) || (config->dsa_q_length>HDSA_MAX_Q_BYTES)
                        || (config->dsa_g_length>HDSA_MAX_P_BYTES) || (config->dsa_x_length>HDSA_MAX_Q_BYTES)))
                || (context->transcript_buffer==NULL) || context->flags.transcript_overflow)
        {
            return false;
        }
        if(!htls_dsa_sign_config(context,context->transcript_buffer,context->transcript_length,
                                 HX509_SIGNATURE_ALGORITHM_DSA_SHA256,signature,&signature_length))
        {
            return false;
        }
        hash_algorithm=4;
        signature_algorithm=2;
    }
    else if(context->certificate_key_type==HTLS_CERTIFICATE_KEY_SM2)
    {
        if(!context->flags.client_certificate_sm2_allowed
                || ((context->htls_tls_config.hsm_key==NULL)
                    && ((context->htls_tls_config.sm2_private_key==NULL)
                        || (context->htls_tls_config.sm2_private_key_length!=HSM2_BYTES)))
                || (context->transcript_buffer==NULL) || context->flags.transcript_overflow)
        {
            return false;
        }
        hx509_private_key_t key;
        memset(&key,0,sizeof(key));
        if(context->htls_tls_config.hsm_key!=NULL)
        {
            key.hsm_key=context->htls_tls_config.hsm_key;
        }
        else
        {
            key.sm2_private_key=context->htls_tls_config.sm2_private_key;
            key.sm2_private_key_length=context->htls_tls_config.sm2_private_key_length;
        }
        if(!htls_tls_sign_key(context,HX509_SIGNATURE_ALGORITHM_SM2_SM3,context->transcript_buffer,context->transcript_length,&key,signature,&signature_length))
        {
            htls_secure_zero(&key,sizeof(key));
            return false;
        }
        htls_secure_zero(&key,sizeof(key));
        hash_algorithm=HTLS_SIGNATURE_ALGORITHM_INTRINSIC_HASH;
        signature_algorithm=12;
    }
    else if(context->certificate_key_type==HTLS_CERTIFICATE_KEY_RSA_PSS)
    {
        uint16_t scheme=0;
        if(context->certificate_pss.flags.has_parameters)
        {
            if((context->certificate_pss.htls_tls_hash==HPSS_HASH_SHA256) && context->flags.client_certificate_rsa_pss_pss_sha256_allowed)
            {
                scheme=HTLS_SIGNATURE_ALGORITHM_RSA_PSS_PSS_SHA256;
            }
            else if((context->certificate_pss.htls_tls_hash==HPSS_HASH_SHA384) && context->flags.client_certificate_rsa_pss_pss_sha384_allowed)
            {
                scheme=HTLS_SIGNATURE_ALGORITHM_RSA_PSS_PSS_SHA384;
            }
            else if((context->certificate_pss.htls_tls_hash==HPSS_HASH_SHA512) && context->flags.client_certificate_rsa_pss_pss_sha512_allowed)
            {
                scheme=HTLS_SIGNATURE_ALGORITHM_RSA_PSS_PSS_SHA512;
            }
        }
        else
        {
            if(context->flags.client_certificate_rsa_pss_pss_sha256_allowed)
            {
                scheme=HTLS_SIGNATURE_ALGORITHM_RSA_PSS_PSS_SHA256;
            }
            else if(context->flags.client_certificate_rsa_pss_pss_sha384_allowed)
            {
                scheme=HTLS_SIGNATURE_ALGORITHM_RSA_PSS_PSS_SHA384;
            }
            else if(context->flags.client_certificate_rsa_pss_pss_sha512_allowed)
            {
                scheme=HTLS_SIGNATURE_ALGORITHM_RSA_PSS_PSS_SHA512;
            }
        }
        if((scheme==0)
                || (context->transcript_buffer==NULL)
                || context->flags.transcript_overflow
                || ((context->htls_tls_config.hsm_key==NULL)
                    && ((context->htls_tls_config.rsa_n==NULL) || (context->htls_tls_config.rsa_d==NULL))))
        {
            return false;
        }
        hx509_private_key_t key;
        memset(&key,0,sizeof(key));
        if(context->htls_tls_config.hsm_key!=NULL)
        {
            key.hsm_key=context->htls_tls_config.hsm_key;
        }
        else
        {
            key.rsa_n=context->htls_tls_config.rsa_n;
            key.rsa_n_length=context->htls_tls_config.rsa_n_length;
            key.rsa_e=context->htls_tls_config.rsa_e;
            key.rsa_e_length=context->htls_tls_config.rsa_e_length;
            key.rsa_d=context->htls_tls_config.rsa_d;
            key.rsa_d_length=context->htls_tls_config.rsa_d_length;
            htls_rsa_crt_set_key(&key,&context->htls_tls_config);
        }
        key.pss_hash=htls_pss_hash_from_scheme(scheme);
        key.pss_mgf1_hash=(context->certificate_pss.flags.has_parameters)
                           ?context->certificate_pss.mgf_hash
                           :key.pss_hash;
        key.pss_salt_length=(context->certificate_pss.flags.has_parameters)
                             ?context->certificate_pss.salt_length
                             :hpss_hash_length(key.pss_hash);
        if(!htls_tls_sign_key(context,HX509_SIGNATURE_ALGORITHM_RSA_PSS,context->transcript_buffer,context->transcript_length,&key,signature,&signature_length))
        {
            htls_secure_zero(&key,sizeof(key));
            return false;
        }
        htls_secure_zero(&key,sizeof(key));
        hash_algorithm=HTLS_SIGNATURE_ALGORITHM_INTRINSIC_HASH;
        if(scheme==HTLS_SIGNATURE_ALGORITHM_RSA_PSS_PSS_SHA384)
        {
            signature_algorithm=10;
        }
        else if(scheme==HTLS_SIGNATURE_ALGORITHM_RSA_PSS_PSS_SHA512)
        {
            signature_algorithm=11;
        }
        else
        {
            signature_algorithm=9;
        }
    }
    else if(context->certificate_key_type==HTLS_CERTIFICATE_KEY_EC)
    {
        if(((context->htls_tls_config.hsm_key==NULL)
                && ((context->htls_tls_config.ec_private_key==NULL) || (context->htls_tls_config.ec_private_key_length==0)))
                || !context->flags.client_certificate_ecdsa_allowed)
        {
            return false;
        }
        uint16_t named_curve=htls_ec_named_curve_from_config(context->htls_tls_config.ec_curve);
        if((context->htls_tls_config.hsm_key!=NULL) && (context->certificate_ec_named_curve!=0))
        {
            named_curve=context->certificate_ec_named_curve;
        }
        uint8_t hash[64];
        size_t hash_length=0;
        if(context->htls_tls_config.flags.prefer_sha3_signatures
                && (((named_curve==HTLS_NAMED_CURVE_SECP256R1) || (named_curve==HTLS_NAMED_CURVE_SECP224R1)
                        || (named_curve==HTLS_NAMED_CURVE_SECP256K1) || (named_curve==HTLS_NAMED_CURVE_BRAINPOOLP256R1))
                        ? context->flags.client_certificate_ecdsa_sha3_256_allowed
                        : (((named_curve==HTLS_NAMED_CURVE_SECP384R1) || (named_curve==HTLS_NAMED_CURVE_BRAINPOOLP384R1))
                           ? context->flags.client_certificate_ecdsa_sha3_384_allowed
                           : context->flags.client_certificate_ecdsa_sha3_512_allowed)))
        {
            hx509_private_key_t key;
            memset(&key,0,sizeof(key));
            if(context->htls_tls_config.hsm_key!=NULL)
            {
                key.hsm_key=context->htls_tls_config.hsm_key;
            }
            else
            {
                key.ec_curve=htls_hx509_ec_curve(named_curve);
                key.ec_private_key=context->htls_tls_config.ec_private_key;
                key.ec_private_key_length=context->htls_tls_config.ec_private_key_length;
            }
            hx509_signature_algorithm_t sha3_alg=HX509_SIGNATURE_ALGORITHM_ECDSA_SHA3_256;
            if((named_curve==HTLS_NAMED_CURVE_SECP384R1) || (named_curve==HTLS_NAMED_CURVE_BRAINPOOLP384R1))
            {
                sha3_alg=HX509_SIGNATURE_ALGORITHM_ECDSA_SHA3_384;
                hash_algorithm=0x0B;
            }
            else if((named_curve==HTLS_NAMED_CURVE_SECP521R1) || (named_curve==HTLS_NAMED_CURVE_BRAINPOOLP512R1))
            {
                sha3_alg=HX509_SIGNATURE_ALGORITHM_ECDSA_SHA3_512;
                hash_algorithm=0x0C;
            }
            else
            {
                hash_algorithm=0x0A;
            }
            if(!htls_tls_sign_key(context,sha3_alg,context->transcript_buffer,context->transcript_length,&key,signature,&signature_length))
            {
                htls_secure_zero(&key,sizeof(key));
                return false;
            }
            htls_secure_zero(&key,sizeof(key));
            signature_algorithm=3;
            goto ec_signature_done;
        }
        if(((named_curve==HTLS_NAMED_CURVE_SECP256R1)
                || (named_curve==HTLS_NAMED_CURVE_SECP224R1)
                || (named_curve==HTLS_NAMED_CURVE_SECP256K1)
                || (named_curve==HTLS_NAMED_CURVE_BRAINPOOLP256R1))
                && context->flags.client_certificate_ecdsa_sha256_allowed)
        {
            if(!htls_transcript_hash_sha256(context,hash)) return false;
            hash_length=32;
            hash_algorithm=4;
        }
        else if(((named_curve==HTLS_NAMED_CURVE_SECP384R1) || (named_curve==HTLS_NAMED_CURVE_BRAINPOOLP384R1)) && context->flags.client_certificate_ecdsa_sha384_allowed)
        {
            if(!htls_transcript_hash_sha384(context,hash)) return false;
            hash_length=48;
            hash_algorithm=5;
        }
        else if(((named_curve==HTLS_NAMED_CURVE_SECP521R1) || (named_curve==HTLS_NAMED_CURVE_BRAINPOOLP512R1)) && context->flags.client_certificate_ecdsa_sha512_allowed)
        {
            if(!htls_transcript_hash_sha512(context,hash)) return false;
            hash_length=64;
            hash_algorithm=6;
        }
        else if(context->flags.client_certificate_ecdsa_sha1_allowed)
        {
            if(!htls_transcript_hash_sha1(context,hash)) return false;
            hash_length=20;
            hash_algorithm=2;
        }
        else
        {
            return false;
        }
        if(context->htls_tls_config.hsm_key!=NULL)
        {
            if((context->transcript_buffer==NULL) || context->flags.transcript_overflow)
            {
                htls_hsm_record_error(context,HHSM_ERR_INVALID_STATE);
                return false;
            }
            hx509_signature_algorithm_t ecdsa_algorithm=HX509_SIGNATURE_ALGORITHM_ECDSA_SHA256;
            if(hash_algorithm==2)
            {
                ecdsa_algorithm=HX509_SIGNATURE_ALGORITHM_ECDSA_SHA1;
            }
            else if(hash_algorithm==5)
            {
                ecdsa_algorithm=HX509_SIGNATURE_ALGORITHM_ECDSA_SHA384;
            }
            else if(hash_algorithm==6)
            {
                ecdsa_algorithm=HX509_SIGNATURE_ALGORITHM_ECDSA_SHA512;
            }
            hx509_private_key_t key;
            memset(&key,0,sizeof(key));
            key.hsm_key=context->htls_tls_config.hsm_key;
            if(!htls_tls_sign_key(context,ecdsa_algorithm,context->transcript_buffer,context->transcript_length,&key,signature,&signature_length))
            {
                htls_secure_zero(&key,sizeof(key));
                return false;
            }
            htls_secure_zero(&key,sizeof(key));
        }
        else if(!htls_ecdsa_sign_hash(named_curve,context->htls_tls_config.ec_private_key,context->htls_tls_config.ec_private_key_length,hash,hash_length,signature,&signature_length))
        {
            return false;
        }
        signature_algorithm=3;
ec_signature_done:
        ;
    }
    else if(context->certificate_key_type==HTLS_CERTIFICATE_KEY_RSA)
    {
        if((context->htls_tls_config.hsm_key==NULL)
                && ((context->htls_tls_config.rsa_n==NULL) || (context->htls_tls_config.rsa_n_length==0)
                    || (context->htls_tls_config.rsa_d==NULL) || (context->htls_tls_config.rsa_d_length==0)))
        {
            return false;
        }
        uint8_t hash[64];
        size_t hash_length=0;
        if(context->htls_tls_config.flags.prefer_sha3_signatures && context->flags.client_certificate_rsa_sha3_256_allowed)
        {
            if(!htls_transcript_hash(context,hash,&hash_length)) return false;
            hash_algorithm=0x0A;
        }
        else if(context->flags.client_certificate_rsa_allowed)
        {
            if(!htls_transcript_hash_sha256(context,hash)) return false;
            hash_length=32;
            hash_algorithm=4;
        }
        else if(context->flags.client_certificate_rsa_sha384_allowed)
        {
            if(!htls_transcript_hash_sha384(context,hash)) return false;
            hash_length=48;
            hash_algorithm=5;
        }
        else if(context->flags.client_certificate_rsa_sha512_allowed)
        {
            if(!htls_transcript_hash_sha512(context,hash)) return false;
            hash_length=64;
            hash_algorithm=6;
        }
        else if(context->flags.client_certificate_rsa_sha1_allowed)
        {
            if(!htls_transcript_hash_sha1(context,hash)) return false;
            hash_length=20;
            hash_algorithm=2;
        }
        else
        {
            return false;
        }
        if(context->htls_tls_config.hsm_key!=NULL)
        {
            if((context->transcript_buffer==NULL) || context->flags.transcript_overflow)
            {
                htls_hsm_record_error(context,HHSM_ERR_INVALID_STATE);
                return false;
            }
            hx509_private_key_t key;
            memset(&key,0,sizeof(key));
            key.hsm_key=context->htls_tls_config.hsm_key;
            hx509_signature_algorithm_t rsa_algorithm=HX509_SIGNATURE_ALGORITHM_RSA_SHA256;
            if(hash_algorithm==0x0A)
            {
                rsa_algorithm=HX509_SIGNATURE_ALGORITHM_RSA_SHA3_256;
            }
            else if(hash_algorithm==2)
            {
                rsa_algorithm=HX509_SIGNATURE_ALGORITHM_RSA_SHA1;
            }
            else if(hash_algorithm==5)
            {
                rsa_algorithm=HX509_SIGNATURE_ALGORITHM_RSA_SHA384;
            }
            else if(hash_algorithm==6)
            {
                rsa_algorithm=HX509_SIGNATURE_ALGORITHM_RSA_SHA512;
            }
            if(!htls_tls_sign_key(context,rsa_algorithm,context->transcript_buffer,context->transcript_length,&key,signature,&signature_length))
            {
                htls_secure_zero(&key,sizeof(key));
                return false;
            }
            htls_secure_zero(&key,sizeof(key));
        }
        else if(hash_algorithm==0x0A)
        {
            hx509_private_key_t key;
            memset(&key,0,sizeof(key));
            key.rsa_n=context->htls_tls_config.rsa_n;
            key.rsa_n_length=context->htls_tls_config.rsa_n_length;
            key.rsa_e=context->htls_tls_config.rsa_e;
            key.rsa_e_length=context->htls_tls_config.rsa_e_length;
            key.rsa_d=context->htls_tls_config.rsa_d;
            key.rsa_d_length=context->htls_tls_config.rsa_d_length;
            htls_rsa_crt_set_key(&key,&context->htls_tls_config);
            if(!htls_tls_sign_key(context,HX509_SIGNATURE_ALGORITHM_RSA_SHA3_256,context->transcript_buffer,context->transcript_length,&key,signature,&signature_length))
            {
                htls_secure_zero(&key,sizeof(key));
                return false;
            }
            htls_secure_zero(&key,sizeof(key));
        }
        else if(!htls_rsa_sign_hash_config(&context->htls_tls_config,hash_algorithm,hash,hash_length,signature,&signature_length))
        {
            return false;
        }
        signature_algorithm=1;
    }
    else
    {
        return false;
    }
    htls_writer_t writer;
    htls_writer_init(&writer,body,capacity);
    htls_writer_u8(&writer,hash_algorithm);
    htls_writer_u8(&writer,signature_algorithm);
    htls_writer_u16(&writer,(uint16_t)signature_length);
    htls_writer_bytes(&writer,signature,signature_length);
    if(!writer.flags.ok)
    {
        return false;
    }
    *body_length=writer.htls_tls_length;
    return true;
}

static bool htls_build_certificate_verify(htls_context_t *context,uint8_t *body,size_t capacity,size_t *body_length)
{
    if(context==NULL)
    {
        return false;
    }
    uint8_t *signature=NULL;
    size_t signature_capacity=0;
    if(!htls_signature_buffer_alloc(context,context->certificate_key_type,&signature,&signature_capacity))
    {
        return false;
    }
    bool ok=htls_build_certificate_verify_with_buffer(context,body,capacity,body_length,signature,signature_capacity);
    htls_signature_buffer_free(signature,signature_capacity);
    return ok;
}

static bool htls_parse_certificate_verify(htls_context_t *context,const uint8_t *body,size_t body_length)
{
    htls_reader_t reader;
    htls_reader_init(&reader,body,body_length);
    if(context->negotiated_version<=HTLS_VERSION_TLS11)
    {
        uint16_t legacy_signature_length=htls_reader_u16(&reader);
        const uint8_t *legacy_signature=htls_reader_bytes(&reader,legacy_signature_length);
        if(!reader.flags.ok || (legacy_signature==NULL))
        {
            htls_set_error(context,HTLS_ERROR_DECODE);
            return false;
        }
        bool legacy_verified=false;
        if(context->peer_client_key_type==HTLS_CERTIFICATE_KEY_EC)
        {
            uint8_t legacy_sha1[20];
            if(htls_transcript_hash_sha1(context,legacy_sha1))
            {
                legacy_verified=htls_ecdsa_verify_hash(context->peer_client_key.ec.htls_tls_curve,
                                                       context->peer_client_key.ec.public_key,context->peer_client_key.ec.public_key_length,
                                                       legacy_sha1,sizeof(legacy_sha1),legacy_signature,legacy_signature_length);
            }
        }
        else if(context->peer_client_key_type==HTLS_CERTIFICATE_KEY_RSA)
        {
            uint8_t legacy_hash[36];
            if(htls_transcript_hash_md5_sha1(context,legacy_hash))
            {
                legacy_verified=htls_rsa_verify_raw(context->peer_client_key.rsa.n,context->peer_client_key.rsa.n_length,
                                                    context->peer_client_key.rsa.e,context->peer_client_key.rsa.e_length,
                                                    legacy_hash,sizeof(legacy_hash),legacy_signature,legacy_signature_length);
            }
        }
        if(!legacy_verified)
        {
            htls_set_error(context,HTLS_ERROR_DECRYPT);
            return false;
        }
        return true;
    }
    uint8_t hash_algorithm=htls_reader_u8(&reader);
    uint8_t signature_algorithm=htls_reader_u8(&reader);
    uint16_t signature_length=htls_reader_u16(&reader);
    const uint8_t *signature=htls_reader_bytes(&reader,signature_length);
    if(!reader.flags.ok || (signature==NULL))
    {
        htls_set_error(context,HTLS_ERROR_DECODE);
        return false;
    }
    bool intrinsic_hash=(hash_algorithm==HTLS_SIGNATURE_ALGORITHM_INTRINSIC_HASH);
    if(intrinsic_hash && ((signature_algorithm==64) || (signature_algorithm==65)))
    {
        bool is512=(signature_algorithm==65);
        uint8_t expected_type=is512?HTLS_CERTIFICATE_KEY_GOST_512:HTLS_CERTIFICATE_KEY_GOST_256;
        const hgost_curve_t *curve=htls_gost_curve_from_index(context->peer_client_gost_curve);
        if((context->peer_client_key_type!=expected_type) || (curve==NULL) || (curve->bytes!=(is512?64u:32u))
                || (context->transcript_buffer==NULL) || context->flags.transcript_overflow)
        {
            htls_set_error(context,HTLS_ERROR_UNSUPPORTED);
            return false;
        }
        if(!htls_gost_verify_message(curve,context->peer_client_gost_public_key,
                                     context->transcript_buffer,context->transcript_length,
                                     signature,signature_length))
        {
            htls_set_error(context,HTLS_ERROR_DECRYPT);
            return false;
        }
        return true;
    }
    if(intrinsic_hash && (signature_algorithm==7))
    {
        if(context->peer_client_key_type!=HTLS_CERTIFICATE_KEY_ED25519)
        {
            htls_set_error(context,HTLS_ERROR_UNSUPPORTED);
            return false;
        }
        static const uint8_t signature_algorithm_der_ed25519[]=
        {
            0x30,0x05,0x06,0x03,0x2b,0x65,0x70
        };
        if((context->transcript_buffer==NULL) || context->flags.transcript_overflow)
        {
            htls_set_error(context,HTLS_ERROR_INTERNAL);
            return false;
        }
        if(!hx509_public_key_verify(context->peer_client_spki,context->peer_client_spki_length,
                                   signature_algorithm_der_ed25519,sizeof(signature_algorithm_der_ed25519),
                                   signature,signature_length,context->transcript_buffer,context->transcript_length))
        {
            htls_set_error(context,HTLS_ERROR_DECRYPT);
            return false;
        }
        return true;
    }
    if(intrinsic_hash && (signature_algorithm==8))
    {
        if(context->peer_client_key_type!=HTLS_CERTIFICATE_KEY_ED448)
        {
            htls_set_error(context,HTLS_ERROR_UNSUPPORTED);
            return false;
        }
        static const uint8_t signature_algorithm_der_ed448[]=
        {
            0x30,0x05,0x06,0x03,0x2b,0x65,0x71
        };
        if((context->transcript_buffer==NULL) || context->flags.transcript_overflow)
        {
            htls_set_error(context,HTLS_ERROR_INTERNAL);
            return false;
        }
        if(!hx509_public_key_verify(context->peer_client_spki,context->peer_client_spki_length,
                                   signature_algorithm_der_ed448,sizeof(signature_algorithm_der_ed448),
                                   signature,signature_length,context->transcript_buffer,context->transcript_length))
        {
            htls_set_error(context,HTLS_ERROR_DECRYPT);
            return false;
        }
        return true;
    }
    if((signature_algorithm==2) && !intrinsic_hash
            && ((hash_algorithm==2) || (hash_algorithm==4) || (hash_algorithm==5) || (hash_algorithm==6)))
    {
        if((context->peer_client_key_type!=HTLS_CERTIFICATE_KEY_DSA)
                || (context->peer_client_spki_length==0)
                || (context->transcript_buffer==NULL) || context->flags.transcript_overflow)
        {
            htls_set_error(context,HTLS_ERROR_UNSUPPORTED);
            return false;
        }
        static const uint8_t dsa_sha1_alg[]={0x30,0x09,0x06,0x07,0x2A,0x86,0x48,0xCE,0x38,0x04,0x03};
        static const uint8_t dsa_sha256_alg[]={0x30,0x0B,0x06,0x09,0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x03,0x02};
        static const uint8_t dsa_sha384_alg[]={0x30,0x0B,0x06,0x09,0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x03,0x03};
        static const uint8_t dsa_sha512_alg[]={0x30,0x0B,0x06,0x09,0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x03,0x04};
        const uint8_t *alg=dsa_sha256_alg;
        size_t alg_length=sizeof(dsa_sha256_alg);
        if(hash_algorithm==2)
        {
            alg=dsa_sha1_alg;
            alg_length=sizeof(dsa_sha1_alg);
        }
        else if(hash_algorithm==5)
        {
            alg=dsa_sha384_alg;
            alg_length=sizeof(dsa_sha384_alg);
        }
        else if(hash_algorithm==6)
        {
            alg=dsa_sha512_alg;
            alg_length=sizeof(dsa_sha512_alg);
        }
        if(!hx509_public_key_verify(context->peer_client_spki,context->peer_client_spki_length,
                                    alg,alg_length,signature,signature_length,context->transcript_buffer,context->transcript_length))
        {
            htls_set_error(context,HTLS_ERROR_DECRYPT);
            return false;
        }
        return true;
    }
    if((signature_algorithm==12) && intrinsic_hash)
    {
        static const uint8_t sm2_sm3_alg[]={0x30,0x0A,0x06,0x08,0x2A,0x81,0x1C,0xCF,0x55,0x01,0x83,0x75};
        if((context->peer_client_key_type!=HTLS_CERTIFICATE_KEY_SM2)
                || (context->peer_client_spki_length==0)
                || (context->transcript_buffer==NULL) || context->flags.transcript_overflow)
        {
            htls_set_error(context,HTLS_ERROR_UNSUPPORTED);
            return false;
        }
        if(!hx509_public_key_verify(context->peer_client_spki,context->peer_client_spki_length,
                                    sm2_sm3_alg,sizeof(sm2_sm3_alg),signature,signature_length,context->transcript_buffer,context->transcript_length))
        {
            htls_set_error(context,HTLS_ERROR_DECRYPT);
            return false;
        }
        return true;
    }
    if(intrinsic_hash && ((signature_algorithm==4) || (signature_algorithm==5) || (signature_algorithm==6)
                          || (signature_algorithm==9) || (signature_algorithm==10) || (signature_algorithm==11)))
    {
        bool pss_pss=(signature_algorithm>=9);
        if(pss_pss)
        {
            if(context->peer_client_key_type!=HTLS_CERTIFICATE_KEY_RSA_PSS)
            {
                htls_set_error(context,HTLS_ERROR_UNSUPPORTED);
                return false;
            }
        }
        else
        {
            if(context->peer_client_key_type!=HTLS_CERTIFICATE_KEY_RSA)
            {
                htls_set_error(context,HTLS_ERROR_UNSUPPORTED);
                return false;
            }
        }
        if((context->transcript_buffer==NULL) || context->flags.transcript_overflow)
        {
            htls_set_error(context,HTLS_ERROR_INTERNAL);
            return false;
        }
        hpss_hash_algorithm_t pss_hash=HPSS_HASH_SHA256;
        if((signature_algorithm==5) || (signature_algorithm==10))
        {
            pss_hash=HPSS_HASH_SHA384;
        }
        else if((signature_algorithm==6) || (signature_algorithm==11))
        {
            pss_hash=HPSS_HASH_SHA512;
        }
        if(pss_pss && context->peer_client_pss.flags.has_parameters
                && (context->peer_client_pss.htls_tls_hash!=pss_hash))
        {
            htls_set_error(context,HTLS_ERROR_UNSUPPORTED);
            return false;
        }
        hpss_hash_algorithm_t pss_mgf_hash=pss_hash;
        if((context->peer_client_key_type==HTLS_CERTIFICATE_KEY_RSA_PSS) && context->peer_client_pss.flags.has_parameters)
        {
            pss_mgf_hash=(hpss_hash_algorithm_t)context->peer_client_pss.mgf_hash;
        }
        bool verified=htls_rsa_pss_verify_dynamic(context->peer_client_key.rsa.n,context->peer_client_key.rsa.n_length,
                                                  context->peer_client_key.rsa.e,context->peer_client_key.rsa.e_length,
                                                  pss_hash,pss_mgf_hash,context->transcript_buffer,context->transcript_length,
                                                  signature,signature_length,0,false);
        if(!verified)
        {
            htls_set_error(context,HTLS_ERROR_DECRYPT);
            return false;
        }
        return true;
    }
    if((hash_algorithm==2) && !context->htls_tls_config.flags.omit_signature_algorithms)
    {
        htls_set_error(context,HTLS_ERROR_UNSUPPORTED);
        return false;
    }
    if(((hash_algorithm==0x0A) || (hash_algorithm==0x0B) || (hash_algorithm==0x0C))
            && ((signature_algorithm==1) || (signature_algorithm==3)))
    {
        static const uint8_t rsa_sha3_256_alg[]={0x30,0x0B,0x06,0x09,0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x03,0x0E};
        static const uint8_t rsa_sha3_384_alg[]={0x30,0x0B,0x06,0x09,0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x03,0x0F};
        static const uint8_t rsa_sha3_512_alg[]={0x30,0x0B,0x06,0x09,0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x03,0x10};
        static const uint8_t ecdsa_sha3_256_alg[]={0x30,0x0B,0x06,0x09,0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x03,0x0A};
        static const uint8_t ecdsa_sha3_384_alg[]={0x30,0x0B,0x06,0x09,0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x03,0x0B};
        static const uint8_t ecdsa_sha3_512_alg[]={0x30,0x0B,0x06,0x09,0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x03,0x0C};
        const uint8_t *alg=NULL;
        size_t alg_length=0;
        if(signature_algorithm==1)
        {
            if(context->peer_client_key_type!=HTLS_CERTIFICATE_KEY_RSA)
            {
                htls_set_error(context,HTLS_ERROR_UNSUPPORTED);
                return false;
            }
            if(hash_algorithm==0x0A) { alg=rsa_sha3_256_alg; alg_length=sizeof(rsa_sha3_256_alg); }
            else if(hash_algorithm==0x0B) { alg=rsa_sha3_384_alg; alg_length=sizeof(rsa_sha3_384_alg); }
            else { alg=rsa_sha3_512_alg; alg_length=sizeof(rsa_sha3_512_alg); }
        }
        else
        {
            if(context->peer_client_key_type!=HTLS_CERTIFICATE_KEY_EC)
            {
                htls_set_error(context,HTLS_ERROR_UNSUPPORTED);
                return false;
            }
            if(hash_algorithm==0x0A) { alg=ecdsa_sha3_256_alg; alg_length=sizeof(ecdsa_sha3_256_alg); }
            else if(hash_algorithm==0x0B) { alg=ecdsa_sha3_384_alg; alg_length=sizeof(ecdsa_sha3_384_alg); }
            else { alg=ecdsa_sha3_512_alg; alg_length=sizeof(ecdsa_sha3_512_alg); }
        }
        if((context->transcript_buffer==NULL) || context->flags.transcript_overflow
                || !hx509_public_key_verify(context->peer_client_spki,context->peer_client_spki_length,
                                            alg,alg_length,signature,signature_length,context->transcript_buffer,context->transcript_length))
        {
            htls_set_error(context,HTLS_ERROR_DECRYPT);
            return false;
        }
        return true;
    }
    uint8_t hash[64];
    size_t hash_length=0;
    if(hash_algorithm==2)
    {
        if(!htls_transcript_hash_sha1(context,hash)) return false;
        hash_length=20;
    }
    else if(hash_algorithm==4)
    {
        if(!htls_transcript_hash_sha256(context,hash)) return false;
        hash_length=32;
    }
    else if(hash_algorithm==5)
    {
        if(!htls_transcript_hash_sha384(context,hash)) return false;
        hash_length=48;
    }
    else if(hash_algorithm==6)
    {
        if(!htls_transcript_hash_sha512(context,hash)) return false;
        hash_length=64;
    }
    else
    {
        htls_set_error(context,HTLS_ERROR_UNSUPPORTED);
        return false;
    }
    if(signature_algorithm==1)
    {
        if(context->peer_client_key_type!=HTLS_CERTIFICATE_KEY_RSA)
        {
            htls_set_error(context,HTLS_ERROR_UNSUPPORTED);
            return false;
        }
        if(!htls_rsa_verify_hash(hash_algorithm,context->peer_client_key.rsa.n,context->peer_client_key.rsa.n_length,context->peer_client_key.rsa.e,context->peer_client_key.rsa.e_length,hash,hash_length,signature,signature_length))
        {
            htls_set_error(context,HTLS_ERROR_DECRYPT);
            return false;
        }
        return true;
    }
    if(signature_algorithm==3)
    {
        if(context->peer_client_key_type!=HTLS_CERTIFICATE_KEY_EC)
        {
            htls_set_error(context,HTLS_ERROR_UNSUPPORTED);
            return false;
        }
        if(!htls_ecdsa_verify_hash(context->peer_client_key.ec.htls_tls_curve,context->peer_client_key.ec.public_key,context->peer_client_key.ec.public_key_length,hash,hash_length,signature,signature_length))
        {
            htls_set_error(context,HTLS_ERROR_DECRYPT);
            return false;
        }
        return true;
    }
    htls_set_error(context,HTLS_ERROR_UNSUPPORTED);
    return false;
}

static htls_result_t htls_send_new_session_ticket(htls_context_t *context)
{
    if((!context->flags.ticket_requested) || !htls_session_ticket_enabled(&context->htls_tls_config) || (context->session_id_length==0))
    {
        return HTLS_OK;
    }
    htls_session_entry_t entry;
    memset(&entry,0,sizeof(entry));
    memcpy(entry.id,context->session_id,context->session_id_length);
    entry.id_length=context->session_id_length;
    memcpy(entry.master_secret,context->master_secret,sizeof(entry.master_secret));
    entry.cipher_suite=context->cipher_suite;
    entry.prf_hash=context->prf_hash;
    entry.flags.use_extended_master_secret=context->flags.use_extended_master_secret;
    entry.htls_tls_timestamp=htls_time_now();
    htls_session_entry_set_revocation(context,&entry);
    uint8_t ticket[HTLS_MAX_SESSION_TICKET];
    size_t ticket_length=0;
    if(!htls_ticket_encrypt(context,&entry,ticket,&ticket_length))
    {
        return HTLS_OK;
    }
    uint8_t body[HTLS_MAX_SESSION_TICKET+64];
    htls_writer_t writer;
    htls_writer_init(&writer,body,sizeof(body));
    htls_writer_u8(&writer,0);
    htls_writer_u8(&writer,0x01);
    htls_writer_u8(&writer,0x51);
    htls_writer_u8(&writer,0x80);
    htls_writer_u16(&writer,(uint16_t)ticket_length);
    htls_writer_bytes(&writer,ticket,ticket_length);
    if(!writer.flags.ok)
    {
        return HTLS_OK;
    }
    htls_result_t result=htls_send_handshake(context,HTLS_HANDSHAKE_NEW_SESSION_TICKET,body,writer.htls_tls_length);
    if(result!=HTLS_ERROR)
    {
        htls_ops_emit_ticket_issued(context);
    }
    return result;
}

static htls_result_t htls_tls13_send_new_session_ticket(htls_context_t *context)
{
    if(!htls_session_ticket_enabled(&context->htls_tls_config)
            || !context->flags.tls13_peer_psk_modes
            || (context->tls13_state==NULL) || (context->tls13_state->psk_state==NULL)
            || (context->tls13_resumption_secret_length==0))
    {
        return HTLS_OK;
    }
    htls_session_entry_t entry;
    memset(&entry,0,sizeof(entry));
    entry.flags.tls13=true;
    entry.prf_hash=context->prf_hash;
    entry.cipher_suite=context->cipher_suite;
    memcpy(entry.resumption_secret,context->tls13_resumption_secret,context->tls13_resumption_secret_length);
    entry.ticket_nonce_length=8;
    htls_random(context,entry.ticket_nonce,entry.ticket_nonce_length);
    uint8_t random_age_add[4];
    htls_random(context,random_age_add,sizeof(random_age_add));
    entry.ticket_age_add=((uint32_t)random_age_add[0]<<24)|((uint32_t)random_age_add[1]<<16)|((uint32_t)random_age_add[2]<<8)|random_age_add[3];
    entry.ticket_lifetime=context->htls_tls_config.session_ticket_lifetime;
    if(entry.ticket_lifetime==0)
    {
        entry.ticket_lifetime=86400;
    }
    if(entry.ticket_lifetime>604800)
    {
        entry.ticket_lifetime=604800;
    }
    entry.max_early_data=0;
    if((context->htls_tls_config.early_data_replay_check!=NULL)
            || context->htls_tls_config.flags.early_data_replay_cache)
    {
        entry.max_early_data=context->htls_tls_config.max_early_data_size;
        if(entry.max_early_data>HTLS_MAX_EARLY_DATA)
        {
            entry.max_early_data=HTLS_MAX_EARLY_DATA;
        }
    }
    entry.htls_tls_timestamp=htls_time_now();
    htls_session_entry_set_revocation(context,&entry);
    uint8_t ticket[HTLS_MAX_SESSION_TICKET];
    size_t ticket_length=0;
    if(!htls_ticket_encrypt(context,&entry,ticket,&ticket_length))
    {
        return HTLS_OK;
    }
    uint8_t body[HTLS_MAX_SESSION_TICKET+64];
    htls_writer_t writer;
    htls_writer_init(&writer,body,sizeof(body));
    htls_writer_u32(&writer,entry.ticket_lifetime);
    htls_writer_u32(&writer,entry.ticket_age_add);
    htls_writer_u8(&writer,(uint8_t)entry.ticket_nonce_length);
    htls_writer_bytes(&writer,entry.ticket_nonce,entry.ticket_nonce_length);
    htls_writer_u16(&writer,(uint16_t)ticket_length);
    htls_writer_bytes(&writer,ticket,ticket_length);
    if(entry.max_early_data>0)
    {
        htls_writer_u16(&writer,8);
        htls_writer_u16(&writer,HTLS_EXTENSION_EARLY_DATA);
        htls_writer_u16(&writer,4);
        htls_writer_u32(&writer,entry.max_early_data);
    }
    else
    {
        htls_writer_u16(&writer,0);
    }
    if(!writer.flags.ok)
    {
        return HTLS_OK;
    }
    memcpy(context->tls13_nst_nonce,entry.ticket_nonce,entry.ticket_nonce_length);
    context->tls13_nst_nonce_length=entry.ticket_nonce_length;
    htls_result_t result=htls_send_post_handshake(context,HTLS_HANDSHAKE_NEW_SESSION_TICKET,body,writer.htls_tls_length);
    if(result!=HTLS_ERROR)
    {
        htls_ops_emit_ticket_issued(context);
    }
    return result;
}

static bool htls_tls13_suites_digest_available(const htls_context_t *context,const uint16_t *suites,size_t suite_count,uint8_t prf_hash)
{
    if((context==NULL) || (suites==NULL))
    {
        return false;
    }
    for(size_t i=0; i<suite_count; i++)
    {
        uint16_t suite=suites[i];
        const htls_cipher_suite_info_t *info=htls_cipher_suite_info_get(suite);
        if((info==NULL) || !info->flags.tls13 || (info->prf_hash!=prf_hash))
        {
            continue;
        }
        if(htls_tls13_cipher_suite_supported(suite) && htls_cipher_suite_allowed(context,suite))
        {
            return true;
        }
    }
    return false;
}

static bool htls_tls13_context_resume_digest_available(const htls_context_t *context,uint8_t prf_hash)
{
    if(context==NULL)
    {
        return false;
    }
    const uint16_t *suites=context->htls_tls_config.cipher_suites;
    size_t suite_count=context->htls_tls_config.cipher_suite_count;
    if((suites==NULL) || (suite_count==0))
    {
        if(context->flags.dtls13)
        {
            suites=htls_dtls13_default_cipher_suites;
            suite_count=sizeof(htls_dtls13_default_cipher_suites)/sizeof(htls_dtls13_default_cipher_suites[0]);
        }
        else
        {
            suites=htls_tls13_default_cipher_suites;
            suite_count=sizeof(htls_tls13_default_cipher_suites)/sizeof(htls_tls13_default_cipher_suites[0]);
        }
    }
    return htls_tls13_suites_digest_available(context,suites,suite_count,prf_hash);
}

static bool htls_tls13_resume_ticket_time_valid(const htls_context_t *context,int64_t now)
{
    if(context==NULL)
    {
        return false;
    }
    uint32_t lifetime=context->tls13_resume_lifetime;
    if(lifetime==0)
    {
        return false;
    }
    if(lifetime>HTLS_TLS13_TICKET_MAX_LIFETIME)
    {
        lifetime=HTLS_TLS13_TICKET_MAX_LIFETIME;
    }
    int64_t timestamp=context->tls13_resume_timestamp;
    if((timestamp>0) && (now>=timestamp)
            && ((uint64_t)(now-timestamp)>(uint64_t)lifetime))
    {
        return false;
    }
    return true;
}

static bool htls_build_client_hello(htls_context_t *context,uint8_t *body,size_t capacity,size_t *body_length)
{
    uint16_t combined_suites[HTLS_MAX_CIPHER_SUITES];
    uint16_t quic_suites[HTLS_MAX_CIPHER_SUITES];
    context->offered_cipher_suite_count=0;
    const uint16_t *suites=context->htls_tls_config.cipher_suites;
    size_t suite_count=context->htls_tls_config.cipher_suite_count;
    bool tls12_offered=(context->min_version<=HTLS_VERSION_TLS12) && (context->max_version>=HTLS_VERSION_TLS12);
    bool legacy_offered=(context->min_version<=HTLS_VERSION_TLS11) && (context->max_version>=HTLS_VERSION_TLS10);
    if((suites==NULL) || (suite_count==0))
    {
        suite_count=0;
        if(context->max_version>=HTLS_VERSION_TLS13 && context->min_version<=HTLS_VERSION_TLS13)
        {
            const uint16_t *default_suites=context->flags.dtls13
                                           ?htls_dtls13_default_cipher_suites
                                           :htls_tls13_default_cipher_suites;
            size_t default_count=context->flags.dtls13
                                 ?(sizeof(htls_dtls13_default_cipher_suites)/sizeof(htls_dtls13_default_cipher_suites[0]))
                                 :(sizeof(htls_tls13_default_cipher_suites)/sizeof(htls_tls13_default_cipher_suites[0]));
            for(size_t i=0; (i<default_count) && (suite_count<sizeof(combined_suites)/sizeof(combined_suites[0])); i++)
            {
                combined_suites[suite_count++]=default_suites[i];
            }
        }
        if(tls12_offered)
        {
            for(size_t i=0; (i<(sizeof(htls_default_cipher_suites)/sizeof(htls_default_cipher_suites[0]))) && (suite_count<sizeof(combined_suites)/sizeof(combined_suites[0])); i++)
            {
                bool duplicate=false;
                for(size_t j=0; j<suite_count; j++)
                {
                    if(combined_suites[j]==htls_default_cipher_suites[i])
                    {
                        duplicate=true;
                        break;
                    }
                }
                if(!duplicate)
                {
                    combined_suites[suite_count++]=htls_default_cipher_suites[i];
                }
            }
        }
        if(legacy_offered && !tls12_offered)
        {
            /* TLS1.0/1.1-only：默认TLS1.2套件不适用，使用CBC-SHA套件避免空列表。 */
            for(size_t i=0; (i<(sizeof(htls_legacy_default_cipher_suites)/sizeof(htls_legacy_default_cipher_suites[0]))) && (suite_count<sizeof(combined_suites)/sizeof(combined_suites[0])); i++)
            {
                bool duplicate=false;
                for(size_t j=0; j<suite_count; j++)
                {
                    if(combined_suites[j]==htls_legacy_default_cipher_suites[i])
                    {
                        duplicate=true;
                        break;
                    }
                }
                if(!duplicate)
                {
                    combined_suites[suite_count++]=htls_legacy_default_cipher_suites[i];
                }
            }
        }
        if(htls_tls_config_has_psk(&context->htls_tls_config) && (tls12_offered || legacy_offered))
        {
            for(size_t i=0; (i<(sizeof(htls_psk_cipher_suites)/sizeof(htls_psk_cipher_suites[0]))) && (suite_count<sizeof(combined_suites)/sizeof(combined_suites[0])); i++)
            {
                bool duplicate=false;
                for(size_t j=0; j<suite_count; j++)
                {
                    if(combined_suites[j]==htls_psk_cipher_suites[i])
                    {
                        duplicate=true;
                        break;
                    }
                }
                if(!duplicate)
                {
                    combined_suites[suite_count++]=htls_psk_cipher_suites[i];
                }
            }
        }
        suites=combined_suites;
    }
    if(suite_count > 0x7FFF)
    {
        return false;
    }
    if(context->flags.quic)
    {
        /* QUIC ClientHello不得下发CCM/CCM_8/SM4等非QUIC套件。 */
        size_t filtered_count=0;
        for(size_t i=0; (i<suite_count) && (filtered_count<sizeof(quic_suites)/sizeof(quic_suites[0])); i++)
        {
            if(htls_quic_cipher_suite_allowed(suites[i]))
            {
                quic_suites[filtered_count++]=suites[i];
            }
        }
        suites=quic_suites;
        suite_count=filtered_count;
    }
    else if(context->flags.dtls)
    {
        /* DTLS不得下发随后会被allowed()拒绝的CBC/RC4/NULL及DTLS1.3不允许的套件。 */
        size_t filtered_count=0;
        for(size_t i=0; (i<suite_count) && (filtered_count<sizeof(quic_suites)/sizeof(quic_suites[0])); i++)
        {
            if(htls_cipher_suite_allowed(context,suites[i]))
            {
                quic_suites[filtered_count++]=suites[i];
            }
        }
        suites=quic_suites;
        suite_count=filtered_count;
    }
    if(suite_count==0)
    {
        /* 不得发送空套件列表；无法得到任何套件时直接失败。 */
        return false;
    }
    {
        size_t cache_count=suite_count;
        if(cache_count>sizeof(context->offered_cipher_suites)/sizeof(context->offered_cipher_suites[0]))
        {
            cache_count=sizeof(context->offered_cipher_suites)/sizeof(context->offered_cipher_suites[0]);
        }
        for(size_t i=0; i<cache_count; i++)
        {
            context->offered_cipher_suites[i]=suites[i];
        }
        context->offered_cipher_suite_count=cache_count;
    }
    bool offer_srp=false;
    for(size_t i=0; i<suite_count; i++)
    {
        const htls_cipher_suite_info_t *info=htls_cipher_suite_info_get(suites[i]);
        if((info!=NULL) && ((info->key_exchange==HTLS_KEY_EXCHANGE_SRP)
                            || (info->key_exchange==HTLS_KEY_EXCHANGE_SRP_RSA)
                            || (info->key_exchange==HTLS_KEY_EXCHANGE_SRP_DSS)))
        {
            offer_srp=true;
            break;
        }
    }
    bool offer_tls13=false;
    for(size_t i=0; i<suite_count; i++)
    {
        if(htls_tls13_cipher_suite_supported(suites[i]) && htls_cipher_suite_allowed(context,suites[i]))
        {
            offer_tls13=true;
            break;
        }
    }
    if(offer_tls13 && (context->max_version<HTLS_VERSION_TLS13 || context->min_version>HTLS_VERSION_TLS13))
    {
        offer_tls13=false;
    }
    context->flags.tls13_offered=offer_tls13;
    context->flags.tls13_psk_offered=false;
    context->tls13_psk_source=HTLS_TLS13_PSK_SOURCE_NONE;
    context->flags.tls13_early_data_offered=false;
    bool resumption_offer=false;
    bool resumption_early_cipher=false;
    if(offer_tls13 && context->flags.tls13_resume_requested
            && (context->tls13_state!=NULL) && (context->tls13_state->psk_state!=NULL)
            && (context->client_ticket_length>0) && (context->tls13_resume_nonce_length>0)
            && htls_tls13_resume_ticket_time_valid(context,htls_time_now())
            && htls_tls13_suites_digest_available(context,suites,suite_count,context->tls13_resume_prf_hash))
    {
        size_t hash_length=htls_hash_length(context->tls13_resume_prf_hash);
        if((hash_length>0) && (hash_length<=HTLS_MAX_HASH_LENGTH)
                && htls_tls13_derive_psk(context->flags.dtls13,context->tls13_resume_prf_hash,
                                         context->tls13_resume_secret,hash_length,
                                         context->tls13_resume_nonce,context->tls13_resume_nonce_length,
                                         context->tls13_psk,&context->tls13_psk_length)
                && (context->tls13_psk_length==hash_length))
        {
            resumption_offer=true;
            for(size_t i=0; i<suite_count; i++)
            {
                uint16_t suite=suites[i];
                const htls_cipher_suite_info_t *info=htls_cipher_suite_info_get(suite);
                if((suite==context->tls13_resume_cipher_suite)
                        && htls_tls13_cipher_suite_supported(suite)
                        && htls_cipher_suite_allowed(context,suite)
                        && (info!=NULL) && info->flags.tls13
                        && (info->prf_hash==context->tls13_resume_prf_hash))
                {
                    resumption_early_cipher=true;
                    break;
                }
            }
        }
        else
        {
            context->tls13_psk_length=0;
            htls_secure_zero(context->tls13_psk,sizeof(context->tls13_psk));
        }
    }
    bool early_data_offer=resumption_offer && resumption_early_cipher
                           && (context->tls13_max_early_data>0)
                           && context->htls_tls_config.flags.early_data
                           && context->flags.tls13_resume_binding_ok
                           && !context->flags.tls13_hrr_received
                           && htls_tls13_resume_ticket_time_valid(context,htls_time_now());
    size_t psk_binders_length_offset=(size_t)-1;
    size_t psk_binder_offset=(size_t)-1;
    uint8_t psk_binder_prf_hash=0;
    bool psk_binder_external=false;
    bool has_external_psk=false;
    const uint8_t *external_psk=NULL;
    size_t external_psk_length=0;
    const uint8_t *external_psk_identity=NULL;
    size_t external_psk_identity_length=0;
    uint8_t external_psk_modes=0;
    if(offer_tls13 && !context->flags.tls13_resume_requested
            && htls_tls_config_psk_select(&context->htls_tls_config,&external_psk_identity,&external_psk_identity_length,&external_psk,&external_psk_length)
            && (external_psk!=NULL) && (external_psk_length>0) && (external_psk_length<=sizeof(context->tls13_psk)))
    {
        has_external_psk=true;
        external_psk_modes=context->htls_tls_config.psk_key_exchange_modes;
        if((external_psk_modes&(HTLS_TLS13_PSK_KE|HTLS_TLS13_PSK_DHE_KE))==0)
        {
            external_psk_modes=HTLS_TLS13_PSK_DHE_KE|HTLS_TLS13_PSK_KE;
        }
    }
    context->client_hello_version=htls_handshake_wire_version(context,(context->max_version>HTLS_VERSION_TLS12)?HTLS_VERSION_TLS12:context->max_version);
    htls_writer_t writer;
    htls_writer_init(&writer,body,capacity);
    htls_writer_u16(&writer,context->client_hello_version);
    htls_writer_bytes(&writer,context->client_random,sizeof(context->client_random));
    htls_writer_u8(&writer,(uint8_t)context->session_id_length);
    htls_writer_bytes(&writer,context->session_id,context->session_id_length);
    if(context->flags.dtls)
    {
        size_t cookie_length=0;
        if(!context->flags.dtls13 && (context->dtls_state!=NULL))
        {
            cookie_length=context->dtls_state->cookie_length;
            if(cookie_length>HTLS_DTLS_COOKIE_MAX_LENGTH)
            {
                return false;
            }
        }
        htls_writer_u8(&writer,(uint8_t)cookie_length);
        if(cookie_length>0)
        {
            htls_writer_bytes(&writer,context->dtls_state->htls_dtls_cookie,cookie_length);
        }
    }
    size_t written_suite_count=suite_count;
    if(context->htls_tls_config.flags.send_fallback_scsv)
    {
        written_suite_count++;
    }
    htls_writer_u16(&writer,(uint16_t)(written_suite_count*2));
    for(size_t i=0; i<suite_count; i++)
    {
        htls_writer_u16(&writer,suites[i]);
    }
    if(context->htls_tls_config.flags.send_fallback_scsv)
    {
        htls_writer_u16(&writer,0x5600);
    }
    htls_writer_u8(&writer,1);
    htls_writer_u8(&writer,0);

    uint8_t extensions[4096];
    htls_writer_t ext_writer;
    htls_writer_init(&ext_writer,extensions,sizeof(extensions));
    if((context->htls_tls_config.server_name!=NULL) && (context->htls_tls_config.server_name[0]!='\0'))
    {
        size_t name_length=strlen(context->htls_tls_config.server_name);
        if(name_length > 255)
        {
            return false;
        }
        htls_writer_u16(&ext_writer,HTLS_EXTENSION_SERVER_NAME);
        htls_writer_u16(&ext_writer,(uint16_t)(5+name_length));
        htls_writer_u16(&ext_writer,(uint16_t)(3+name_length));
        htls_writer_u8(&ext_writer,0);
        htls_writer_u16(&ext_writer,(uint16_t)name_length);
        htls_writer_bytes(&ext_writer,(const uint8_t *)context->htls_tls_config.server_name,name_length);
    }
    if(offer_srp && tls12_offered
            && (context->htls_tls_config.srp_username!=NULL)
            && (context->htls_tls_config.srp_password!=NULL)
            && (context->htls_tls_config.srp_username[0]!='\0'))
    {
        size_t username_length=strlen(context->htls_tls_config.srp_username);
        if(username_length>255)
        {
            return false;
        }
        htls_writer_u16(&ext_writer,HTLS_EXTENSION_SRP);
        htls_writer_u16(&ext_writer,(uint16_t)(1+username_length));
        htls_writer_u8(&ext_writer,(uint8_t)username_length);
        htls_writer_bytes(&ext_writer,(const uint8_t *)context->htls_tls_config.srp_username,username_length);
    }
    if(context->flags.dtls13 && (context->dtls_state!=NULL)
            && (context->dtls_state->dtls13_local_cid_length>0))
    {
        htls_writer_u16(&ext_writer,HTLS_EXTENSION_CONNECTION_ID);
        htls_writer_u16(&ext_writer,(uint16_t)(1+context->dtls_state->dtls13_local_cid_length));
        htls_writer_u8(&ext_writer,(uint8_t)context->dtls_state->dtls13_local_cid_length);
        htls_writer_bytes(&ext_writer,context->dtls_state->dtls13_local_cid,context->dtls_state->dtls13_local_cid_length);
    }
    if(context->flags.quic && (context->htls_tls_config.quic_transport_parameters!=NULL)
            && (context->htls_tls_config.quic_transport_parameters_length>0)
            && (context->htls_tls_config.quic_transport_parameters_length<=0xFFFF))
    {
        htls_writer_u16(&ext_writer,HTLS_EXTENSION_QUIC_TRANSPORT_PARAMETERS);
        htls_writer_u16(&ext_writer,(uint16_t)context->htls_tls_config.quic_transport_parameters_length);
        htls_writer_bytes(&ext_writer,context->htls_tls_config.quic_transport_parameters,context->htls_tls_config.quic_transport_parameters_length);
    }
    if(offer_tls13)
    {
        htls_writer_u16(&ext_writer,HTLS_EXTENSION_SUPPORTED_VERSIONS);
        htls_writer_u16(&ext_writer,(uint16_t)(1+(tls12_offered?4:2)));
        htls_writer_u8(&ext_writer,(uint8_t)(tls12_offered?4:2));
        htls_writer_u16(&ext_writer,htls_supported_version_wire(context,HTLS_VERSION_TLS13));
        if(tls12_offered)
        {
            htls_writer_u16(&ext_writer,htls_supported_version_wire(context,HTLS_VERSION_TLS12));
        }

        uint16_t default_key_share_groups[8];
        size_t default_key_share_group_count=0;
        bool gost_tls13_share=htls_gost_context_offers_tls13_suite(context);
        if(gost_tls13_share)
        {
            uint8_t gost_curve_index=(uint8_t)context->htls_tls_config.gost_curve;
            if(gost_curve_index>(uint8_t)HTLS_GOST_CURVE_GC512C)
            {
                gost_curve_index=(uint8_t)HTLS_GOST_CURVE_GC256A;
            }
            default_key_share_groups[default_key_share_group_count++]=(uint16_t)(HTLS_NAMED_CURVE_GC256A+gost_curve_index);
        }
        uint16_t hybrid_key_share_group=htls_tls13_hybrid_client_group(context);
        if(hybrid_key_share_group!=0)
        {
            default_key_share_groups[default_key_share_group_count++]=hybrid_key_share_group;
        }
        default_key_share_groups[default_key_share_group_count++]=HTLS_NAMED_CURVE_X25519;
        default_key_share_groups[default_key_share_group_count++]=HTLS_NAMED_CURVE_SECP256R1;
        uint16_t ffdhe_key_share_group=htls_tls13_ffdhe_client_group(context);
        if(ffdhe_key_share_group!=0)
        {
            default_key_share_groups[default_key_share_group_count++]=ffdhe_key_share_group;
        }
        uint16_t hrr_key_share_group[1]= {0};
        const uint16_t *key_share_groups=default_key_share_groups;
        size_t key_share_group_count=default_key_share_group_count;
        if(context->flags.tls13_hrr_received && (context->tls13_hrr_group!=0))
        {
            hrr_key_share_group[0]=context->tls13_hrr_group;
            key_share_groups=hrr_key_share_group;
            key_share_group_count=1;
        }
        context->tls13_key_share_count=0;
        size_t key_share_list_length=0;
        for(size_t i=0; i<key_share_group_count; i++)
        {
            uint16_t key_share_group=key_share_groups[i];
            if(htls_tls13_is_gost_group(key_share_group))
            {
                const hgost_curve_t *gost_curve=htls_gost_curve_from_tls13_group(key_share_group);
                if((gost_curve==NULL) || (i>=(sizeof(context->tls13_key_share_groups)/sizeof(context->tls13_key_share_groups[0]))))
                {
                    return false;
                }
                uint8_t gost_private[64];
                uint8_t gost_public[128];
                if(!hgost_keygen(gost_curve,gost_public,gost_private))
                {
                    return false;
                }
                context->tls13_key_share_groups[i]=key_share_group;
                memcpy(context->tls13_key_share_private[i],gost_private,gost_curve->bytes);
                context->tls13_key_share_private_lengths[i]=gost_curve->bytes;
                memcpy(context->tls13_key_share_public[i],gost_public,2*gost_curve->bytes);
                context->tls13_key_share_public_lengths[i]=2*gost_curve->bytes;
                context->tls13_key_share_count++;
                key_share_list_length+=4+2*gost_curve->bytes;
                htls_secure_zero(gost_private,sizeof(gost_private));
                continue;
            }
            if(HTLS_EC_GROUP_IS_HYBRID(key_share_group))
            {
                if(!htls_tls13_hybrid_client_keygen(context,key_share_group))
                {
                    return false;
                }
                const htls_tls13_hybrid_group_info_t *group_info=htls_tls13_hybrid_group_info(key_share_group);
                if(group_info==NULL)
                {
                    return false;
                }
                size_t hybrid_share_length=group_info->client_share_bytes;
#if HTLS_ENABLE_INTERNAL_TEST_API
                if(context->hybrid_test_mode==4)
                {
                    hybrid_share_length--;
                }
#endif
                context->tls13_key_share_groups[i]=key_share_group;
                context->tls13_key_share_private_lengths[i]=0;
                context->tls13_key_share_public_lengths[i]=hybrid_share_length;
                context->tls13_key_share_count++;
                key_share_list_length+=4+hybrid_share_length;
                continue;
            }
            if(htls_tls13_is_ffdhe_group(key_share_group))
            {
                if(!htls_tls13_ffdhe_client_keygen(context,key_share_group))
                {
                    return false;
                }
                size_t ffdhe_share_length=context->dh_state->public_key_length;
                context->tls13_key_share_groups[i]=key_share_group;
                context->tls13_key_share_private_lengths[i]=0;
                context->tls13_key_share_public_lengths[i]=ffdhe_share_length;
                context->tls13_key_share_count++;
                key_share_list_length+=4+ffdhe_share_length;
                continue;
            }
            uint8_t compressed[67];
            if(!htls_ec_keygen(key_share_group,compressed,context->tls13_key_share_private[i]))
            {
                return false;
            }
            size_t private_length=htls_ec_field_bytes(key_share_group);
            size_t compressed_public_length=private_length;
            if(!HTLS_EC_GROUP_IS_RAW(key_share_group))
            {
                compressed_public_length+=1;
            }
            size_t actual_public_length=0;
            if(!htls_ec_public_uncompress(key_share_group,compressed,compressed_public_length,
                                          context->tls13_key_share_public[i],&actual_public_length))
            {
                return false;
            }
            context->tls13_key_share_groups[i]=key_share_group;
            context->tls13_key_share_private_lengths[i]=private_length;
            context->tls13_key_share_public_lengths[i]=actual_public_length;
            context->tls13_key_share_count++;
            key_share_list_length+=4+actual_public_length;
            if((context->ec_named_curve==0) || HTLS_EC_GROUP_IS_HYBRID(context->ec_named_curve))
            {
                context->ec_named_curve=key_share_group;
            }
        }
        if(context->tls13_key_share_count==0)
        {
            return false;
        }
        if(HTLS_EC_GROUP_IS_HYBRID(context->ec_named_curve))
        {
            context->ec_named_curve=0;
        }
        htls_writer_u16(&ext_writer,HTLS_EXTENSION_KEY_SHARE);
        htls_writer_u16(&ext_writer,(uint16_t)(2+key_share_list_length));
        htls_writer_u16(&ext_writer,(uint16_t)key_share_list_length);
        for(size_t i=0; i<context->tls13_key_share_count; i++)
        {
            htls_writer_u16(&ext_writer,context->tls13_key_share_groups[i]);
            htls_writer_u16(&ext_writer,(uint16_t)context->tls13_key_share_public_lengths[i]);
            if(HTLS_EC_GROUP_IS_HYBRID(context->tls13_key_share_groups[i]))
            {
                htls_tls13_hybrid_state_t *state=(context->tls13_state!=NULL)?context->tls13_state->hybrid_state:NULL;
                if(state==NULL)
                {
                    return false;
                }
                htls_writer_bytes(&ext_writer,state->client_public,context->tls13_key_share_public_lengths[i]);
            }
            else if(htls_tls13_is_ffdhe_group(context->tls13_key_share_groups[i]))
            {
                if((context->dh_state==NULL)
                        || (context->dh_state->public_key_length!=context->tls13_key_share_public_lengths[i]))
                {
                    return false;
                }
                htls_writer_bytes(&ext_writer,context->dh_state->public_key,context->tls13_key_share_public_lengths[i]);
            }
            else
            {
                htls_writer_bytes(&ext_writer,context->tls13_key_share_public[i],context->tls13_key_share_public_lengths[i]);
            }
        }
        if(context->tls13_hrr_cookie_length>0)
        {
            htls_writer_u16(&ext_writer,HTLS_EXTENSION_COOKIE);
            htls_writer_u16(&ext_writer,(uint16_t)(2+context->tls13_hrr_cookie_length));
            htls_writer_u16(&ext_writer,(uint16_t)context->tls13_hrr_cookie_length);
            htls_writer_bytes(&ext_writer,context->tls13_hrr_cookie,context->tls13_hrr_cookie_length);
        }
        context->flags.tls13_psk_ke_offered=false;
        {
            uint8_t modes[2];
            size_t mode_count=0;
            if(has_external_psk)
            {
                if((external_psk_modes&HTLS_TLS13_PSK_DHE_KE)!=0)
                {
                    modes[mode_count++]=1;
                }
                if((external_psk_modes&HTLS_TLS13_PSK_KE)!=0)
                {
                    modes[mode_count++]=0;
                    context->flags.tls13_psk_ke_offered=true;
                }
            }
            if(mode_count==0)
            {
                modes[mode_count++]=1;
            }
#if HTLS_ENABLE_INTERNAL_TEST_API
            if(!context->test_omit_psk_modes_extension)
#endif
            {
                htls_writer_u16(&ext_writer,HTLS_EXTENSION_PSK_KEY_EXCHANGE_MODES);
                htls_writer_u16(&ext_writer,(uint16_t)(1+mode_count));
                htls_writer_u8(&ext_writer,(uint8_t)mode_count);
                for(size_t i=0; i<mode_count; i++)
                {
                    htls_writer_u8(&ext_writer,modes[i]);
                }
            }
        }
    }
    if((tls12_offered || offer_tls13)
            && ((context->htls_tls_config.server_certificate_type_count>0)
                || context->htls_tls_config.flags.raw_public_key))
    {
        const uint8_t *certificate_types=NULL;
        size_t certificate_type_count=0;
        htls_tls_config_effective_certificate_types(&context->htls_tls_config,true,
                &certificate_types,&certificate_type_count);
        if((certificate_types==NULL) || (certificate_type_count==0) || (certificate_type_count>HTLS_MAX_CERTIFICATE_TYPES))
        {
            return false;
        }
        htls_writer_u16(&ext_writer,HTLS_EXTENSION_SERVER_CERTIFICATE_TYPE);
        htls_writer_u16(&ext_writer,(uint16_t)(1+certificate_type_count));
        htls_writer_u8(&ext_writer,(uint8_t)certificate_type_count);
        htls_writer_bytes(&ext_writer,certificate_types,certificate_type_count);
    }
    if((tls12_offered || offer_tls13) && (context->htls_tls_config.client_certificate_type_count>0))
    {
        const uint8_t *certificate_types=NULL;
        size_t certificate_type_count=0;
        htls_tls_config_effective_certificate_types(&context->htls_tls_config,false,
                &certificate_types,&certificate_type_count);
        if((certificate_types==NULL) || (certificate_type_count==0) || (certificate_type_count>HTLS_MAX_CERTIFICATE_TYPES))
        {
            return false;
        }
        htls_writer_u16(&ext_writer,HTLS_EXTENSION_CLIENT_CERTIFICATE_TYPE);
        htls_writer_u16(&ext_writer,(uint16_t)(1+certificate_type_count));
        htls_writer_u8(&ext_writer,(uint8_t)certificate_type_count);
        htls_writer_bytes(&ext_writer,certificate_types,certificate_type_count);
    }
    if(offer_tls13 && context->htls_tls_config.flags.post_handshake_auth)
    {
        htls_writer_u16(&ext_writer,HTLS_EXTENSION_POST_HANDSHAKE_AUTH);
        htls_writer_u16(&ext_writer,0);
    }
    htls_writer_u16(&ext_writer,HTLS_EXTENSION_COMPRESS_CERTIFICATE);
    htls_writer_u16(&ext_writer,3);
    htls_writer_u8(&ext_writer,2);
    htls_writer_u16(&ext_writer,1);
    {
        uint16_t supported_groups[32];
        size_t supported_group_count=0;
        if(offer_tls13 && htls_gost_context_offers_tls13_suite(context))
        {
            for(uint16_t group=HTLS_NAMED_CURVE_GC256A; (group<=HTLS_NAMED_CURVE_GC512C)
                    && (supported_group_count<(sizeof(supported_groups)/sizeof(supported_groups[0]))); group++)
            {
                supported_groups[supported_group_count++]=group;
            }
        }
        if(offer_tls13)
        {
            /* TLS1.2-only客户端不应通告混合KEM组。 */
            const uint16_t *hybrid_groups=NULL;
            size_t hybrid_group_count=htls_tls13_hybrid_config_groups(context,&hybrid_groups);
            for(size_t i=0; (i<hybrid_group_count)
                    && (supported_group_count<(sizeof(supported_groups)/sizeof(supported_groups[0]))); i++)
            {
                supported_groups[supported_group_count++]=hybrid_groups[i];
            }
        }
        supported_groups[supported_group_count++]=HTLS_NAMED_CURVE_X25519;
        supported_groups[supported_group_count++]=HTLS_NAMED_CURVE_SECP256R1;
        supported_groups[supported_group_count++]=HTLS_NAMED_CURVE_SECP384R1;
        supported_groups[supported_group_count++]=HTLS_NAMED_CURVE_SECP521R1;
        supported_groups[supported_group_count++]=HTLS_NAMED_CURVE_X448;
        if(offer_tls13)
        {
            const uint16_t *ffdhe_groups=NULL;
            size_t ffdhe_group_count=htls_tls13_ffdhe_config_groups(context,&ffdhe_groups);
            for(size_t i=0; (i<ffdhe_group_count)
                    && (supported_group_count<(sizeof(supported_groups)/sizeof(supported_groups[0]))); i++)
            {
                supported_groups[supported_group_count++]=ffdhe_groups[i];
            }
        }
        if((tls12_offered || legacy_offered) && !offer_tls13)
        {
            /*
             * 仅TLS1.2及以下通告FFDHE组。TLS1.3的key_share/HRR路径不支持FFDHE，
             * 同时提供TLS1.3时若仍通告FFDHE，服务端可能选择FFDHE而握手无法完成。
             */
            static const uint16_t default_ffdhe_groups[]=
            {
                HTLS_FFDHE2048,HTLS_FFDHE3072,HTLS_FFDHE4096,HTLS_FFDHE6144,HTLS_FFDHE8192
            };
            const uint16_t *ffdhe_groups=default_ffdhe_groups;
            size_t ffdhe_group_count=sizeof(default_ffdhe_groups)/sizeof(default_ffdhe_groups[0]);
#if HTLS_ENABLE_INTERNAL_TEST_API
            if(context->test_client_ffdhe_group_count>0)
            {
                ffdhe_groups=context->test_client_ffdhe_groups;
                ffdhe_group_count=context->test_client_ffdhe_group_count;
            }
#endif
            for(size_t i=0; (i<ffdhe_group_count)
                    && (supported_group_count<(sizeof(supported_groups)/sizeof(supported_groups[0]))); i++)
            {
                supported_groups[supported_group_count++]=ffdhe_groups[i];
            }
        }
        if(offer_tls13)
        {
            supported_groups[supported_group_count++]=HTLS_NAMED_CURVE_BRAINPOOLP256R1_TLS13;
            supported_groups[supported_group_count++]=HTLS_NAMED_CURVE_BRAINPOOLP384R1_TLS13;
            supported_groups[supported_group_count++]=HTLS_NAMED_CURVE_BRAINPOOLP512R1_TLS13;
        }
        if(tls12_offered)
        {
            supported_groups[supported_group_count++]=HTLS_NAMED_CURVE_SECP224R1;
            supported_groups[supported_group_count++]=HTLS_NAMED_CURVE_SECP256K1;
            supported_groups[supported_group_count++]=HTLS_NAMED_CURVE_BRAINPOOLP256R1;
            supported_groups[supported_group_count++]=HTLS_NAMED_CURVE_BRAINPOOLP384R1;
            supported_groups[supported_group_count++]=HTLS_NAMED_CURVE_BRAINPOOLP512R1;
        }
        htls_writer_u16(&ext_writer,HTLS_EXTENSION_SUPPORTED_GROUPS);
        htls_writer_u16(&ext_writer,(uint16_t)(2+2*supported_group_count));
        htls_writer_u16(&ext_writer,(uint16_t)(2*supported_group_count));
        for(size_t i=0; i<supported_group_count; i++)
        {
            htls_writer_u16(&ext_writer,supported_groups[i]);
        }
        if(context->tls13_state!=NULL)
        {
            /* 保存实际发出的supported_groups，接收HRR时校验服务端请求的组。 */
            size_t store_count=supported_group_count;
            if(store_count>sizeof(context->tls13_supported_groups)/sizeof(context->tls13_supported_groups[0]))
            {
                store_count=sizeof(context->tls13_supported_groups)/sizeof(context->tls13_supported_groups[0]);
            }
            for(size_t i=0; i<store_count; i++)
            {
                context->tls13_supported_groups[i]=supported_groups[i];
            }
            context->tls13_supported_group_count=store_count;
        }
        context->local_point_formats_set=true;
        context->local_supports_uncompressed=true;
        context->local_supports_compressed=false;
    }
    if(context->htls_tls_config.max_record_size!=0)
    {
        uint8_t max_fragment_length_code=htls_max_fragment_length_code(context->htls_tls_config.max_record_size);
        if(max_fragment_length_code!=0)
        {
            htls_writer_u16(&ext_writer,HTLS_EXTENSION_MAX_FRAGMENT_LENGTH);
            htls_writer_u16(&ext_writer,1);
            htls_writer_u8(&ext_writer,max_fragment_length_code);
        }
        htls_writer_u16(&ext_writer,HTLS_EXTENSION_RECORD_SIZE_LIMIT);
        htls_writer_u16(&ext_writer,2);
        htls_writer_u16(&ext_writer,context->htls_tls_config.max_record_size);
    }
    if((!offer_tls13) || tls12_offered)
    {
        htls_writer_u16(&ext_writer,HTLS_EXTENSION_EC_POINT_FORMATS);
        htls_writer_u16(&ext_writer,2);
        htls_writer_u8(&ext_writer,1);
        htls_writer_u8(&ext_writer,0);
    }
    if(!context->htls_tls_config.flags.omit_signature_algorithms)
    {
        static const uint16_t sha3_signature_algorithms[]=
        {
            HTLS_SIGNATURE_ALGORITHM_RSA_SHA3_256,
            HTLS_SIGNATURE_ALGORITHM_RSA_SHA3_384,
            HTLS_SIGNATURE_ALGORITHM_RSA_SHA3_512,
            HTLS_SIGNATURE_ALGORITHM_ECDSA_SHA3_256,
            HTLS_SIGNATURE_ALGORITHM_ECDSA_SHA3_384,
            HTLS_SIGNATURE_ALGORITHM_ECDSA_SHA3_512
        };
        const uint16_t *signature_algorithms=htls_tls12_default_signature_algorithms;
        size_t signature_algorithm_count=sizeof(htls_tls12_default_signature_algorithms)/sizeof(htls_tls12_default_signature_algorithms[0]);
        bool custom_algorithms=false;
        if((context->htls_tls_config.signature_algorithms!=NULL) && (context->htls_tls_config.signature_algorithm_count>0))
        {
            signature_algorithms=context->htls_tls_config.signature_algorithms;
            signature_algorithm_count=context->htls_tls_config.signature_algorithm_count;
            custom_algorithms=true;
        }
        size_t sha3_count=context->htls_tls_config.flags.prefer_sha3_signatures
                          ?(sizeof(sha3_signature_algorithms)/sizeof(sha3_signature_algorithms[0])):0;
        size_t additional_sha3_count=0;
        for(size_t i=0; i<sha3_count; i++)
        {
            bool present=false;
            for(size_t j=0; j<signature_algorithm_count; j++)
            {
                if(signature_algorithms[j]==sha3_signature_algorithms[i])
                {
                    present=true;
                    break;
                }
            }
            if(!present)
            {
                additional_sha3_count++;
            }
        }
        /*
         * DTLS1.3默认不附加PQ签名方案：部分实现（如wolfSSL 5.9.1）
         * 将signature_algorithms扩展限制为44字节。需要时可通过
         * signature_algorithms显式配置PQ方案。
         */
        size_t pq_count=(offer_tls13 && !context->flags.dtls && !custom_algorithms)
                         ?(sizeof(htls_tls13_default_pq_signature_algorithms)/sizeof(htls_tls13_default_pq_signature_algorithms[0])):0;
        size_t additional_pq_count=0;
        for(size_t i=0; i<pq_count; i++)
        {
            bool present=false;
            for(size_t j=0; j<signature_algorithm_count; j++)
            {
                if(signature_algorithms[j]==htls_tls13_default_pq_signature_algorithms[i])
                {
                    present=true;
                    break;
                }
            }
            if(!present)
            {
                additional_pq_count++;
            }
        }
        static const uint16_t gost_tls12_signature_algorithms[]=
        {
            HTLS_SIGNATURE_ALGORITHM_GOST_2012_256,
            HTLS_SIGNATURE_ALGORITHM_GOST_2012_512
        };
        static const uint16_t gost_tls13_signature_algorithms[]=
        {
            HTLS_SIGNATURE_SCHEME_GOST_2012_256A,
            HTLS_SIGNATURE_SCHEME_GOST_2012_256B,
            HTLS_SIGNATURE_SCHEME_GOST_2012_256C,
            HTLS_SIGNATURE_SCHEME_GOST_2012_256D,
            HTLS_SIGNATURE_SCHEME_GOST_2012_512A,
            HTLS_SIGNATURE_SCHEME_GOST_2012_512B,
            HTLS_SIGNATURE_SCHEME_GOST_2012_512C
        };
        bool gost12_available=htls_gost_context_offers_tls12_suite(context);
        bool gost13_available=offer_tls13 && htls_gost_context_offers_tls13_suite(context);
        size_t additional_gost_count=0;
        if(!custom_algorithms)
        {
            if(gost12_available)
            {
                additional_gost_count+=sizeof(gost_tls12_signature_algorithms)/sizeof(gost_tls12_signature_algorithms[0]);
            }
            if(gost13_available)
            {
                additional_gost_count+=sizeof(gost_tls13_signature_algorithms)/sizeof(gost_tls13_signature_algorithms[0]);
            }
        }
        uint16_t local_stateful_scheme=(offer_tls13)?htls_hsm_stateful_tls_scheme(&context->htls_tls_config):0;
        bool offer_all_stateful=offer_tls13 && !custom_algorithms && !context->flags.dtls;
        size_t stateful_count=0;
        for(size_t i=0; i<(sizeof(htls_hsm_stateful_tls_schemes)/sizeof(htls_hsm_stateful_tls_schemes[0])); i++)
        {
            uint16_t stateful_scheme=htls_hsm_stateful_tls_schemes[i];
            if(!offer_all_stateful && ((local_stateful_scheme==0) || (stateful_scheme!=local_stateful_scheme)))
            {
                continue;
            }
            bool present=false;
            for(size_t j=0; j<signature_algorithm_count; j++)
            {
                if(signature_algorithms[j]==stateful_scheme)
                {
                    present=true;
                    break;
                }
            }
            if(!present)
            {
                stateful_count++;
            }
        }
        size_t total_count=signature_algorithm_count+additional_sha3_count+additional_pq_count+additional_gost_count+stateful_count;
        if(total_count>(0xFFFF/2))
        {
            return false;
        }
        htls_writer_u16(&ext_writer,HTLS_EXTENSION_SIGNATURE_ALGORITHMS);
        htls_writer_u16(&ext_writer,(uint16_t)(2+2*total_count));
        htls_writer_u16(&ext_writer,(uint16_t)(2*total_count));
        for(size_t i=0; i<signature_algorithm_count; i++)
        {
            htls_writer_u16(&ext_writer,signature_algorithms[i]);
        }
        for(size_t i=0; i<sha3_count; i++)
        {
            bool present=false;
            for(size_t j=0; j<signature_algorithm_count; j++)
            {
                if(signature_algorithms[j]==sha3_signature_algorithms[i])
                {
                    present=true;
                    break;
                }
            }
            if(!present)
            {
                htls_writer_u16(&ext_writer,sha3_signature_algorithms[i]);
            }
        }
        for(size_t i=0; i<pq_count; i++)
        {
            bool present=false;
            for(size_t j=0; j<signature_algorithm_count; j++)
            {
                if(signature_algorithms[j]==htls_tls13_default_pq_signature_algorithms[i])
                {
                    present=true;
                    break;
                }
            }
            if(!present)
            {
                htls_writer_u16(&ext_writer,htls_tls13_default_pq_signature_algorithms[i]);
            }
        }
        if(!custom_algorithms && gost12_available)
        {
            for(size_t i=0; i<(sizeof(gost_tls12_signature_algorithms)/sizeof(gost_tls12_signature_algorithms[0])); i++)
            {
                htls_writer_u16(&ext_writer,gost_tls12_signature_algorithms[i]);
            }
        }
        if(!custom_algorithms && gost13_available)
        {
            for(size_t i=0; i<(sizeof(gost_tls13_signature_algorithms)/sizeof(gost_tls13_signature_algorithms[0])); i++)
            {
                htls_writer_u16(&ext_writer,gost_tls13_signature_algorithms[i]);
            }
        }
        for(size_t i=0; i<(sizeof(htls_hsm_stateful_tls_schemes)/sizeof(htls_hsm_stateful_tls_schemes[0])); i++)
        {
            uint16_t stateful_scheme=htls_hsm_stateful_tls_schemes[i];
            if(!offer_all_stateful && ((local_stateful_scheme==0) || (stateful_scheme!=local_stateful_scheme)))
            {
                continue;
            }
            bool present=false;
            for(size_t j=0; j<signature_algorithm_count; j++)
            {
                if(signature_algorithms[j]==stateful_scheme)
                {
                    present=true;
                    break;
                }
            }
            if(!present)
            {
                htls_writer_u16(&ext_writer,stateful_scheme);
            }
        }
    }
    if(context->tls13_state!=NULL)
    {
        static const uint16_t default_cert_sig_algs[]=
        {
            HTLS_SIGNATURE_ALGORITHM_RSA_PSS_RSAE_SHA256,
            HTLS_SIGNATURE_ALGORITHM_RSA_PSS_RSAE_SHA384,
            HTLS_SIGNATURE_ALGORITHM_RSA_PSS_RSAE_SHA512,
            HTLS_SIGNATURE_ALGORITHM_RSA_PSS_PSS_SHA256,
            HTLS_SIGNATURE_ALGORITHM_RSA_PSS_PSS_SHA384,
            HTLS_SIGNATURE_ALGORITHM_RSA_PSS_PSS_SHA512,
            HTLS_SIGNATURE_ALGORITHM_RSA_SHA256,
            HTLS_SIGNATURE_ALGORITHM_RSA_SHA384,
            HTLS_SIGNATURE_ALGORITHM_RSA_SHA512,
            HTLS_SIGNATURE_ALGORITHM_ECDSA_SHA256,
            HTLS_SIGNATURE_ALGORITHM_ECDSA_SHA384,
            HTLS_SIGNATURE_ALGORITHM_ECDSA_SHA512,
            HTLS_SIGNATURE_ALGORITHM_ECDSA_BRAINPOOLP256R1TLS13_SHA256,
            HTLS_SIGNATURE_ALGORITHM_ECDSA_BRAINPOOLP384R1TLS13_SHA384,
            HTLS_SIGNATURE_ALGORITHM_ECDSA_BRAINPOOLP512R1TLS13_SHA512,
            HTLS_SIGNATURE_ALGORITHM_ED25519,
            HTLS_SIGNATURE_ALGORITHM_ED448,
            HTLS_SIGNATURE_ALGORITHM_ML_DSA_44,
            HTLS_SIGNATURE_ALGORITHM_ML_DSA_65,
            HTLS_SIGNATURE_ALGORITHM_ML_DSA_87,
            HTLS_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_128S,
            HTLS_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_128F,
            HTLS_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_192S,
            HTLS_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_192F,
            HTLS_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_256S,
            HTLS_SIGNATURE_ALGORITHM_SLH_DSA_SHA2_256F,
            HTLS_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_128S,
            HTLS_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_128F,
            HTLS_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_192S,
            HTLS_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_192F,
            HTLS_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_256S,
            HTLS_SIGNATURE_ALGORITHM_SLH_DSA_SHAKE_256F
        };
        uint16_t default_cert_sig_algs_ext[(sizeof(default_cert_sig_algs)/sizeof(default_cert_sig_algs[0]))
                +(sizeof(htls_hsm_stateful_tls_schemes)/sizeof(htls_hsm_stateful_tls_schemes[0]))];
        uint16_t gost_cert_sig_algs[48];
        const uint16_t *cert_sig_algs=default_cert_sig_algs;
        size_t cert_sig_alg_count=sizeof(default_cert_sig_algs)/sizeof(default_cert_sig_algs[0]);
        if((context->htls_tls_config.certificate_signature_algorithms!=NULL) && (context->htls_tls_config.certificate_signature_algorithm_count>0))
        {
            cert_sig_algs=context->htls_tls_config.certificate_signature_algorithms;
            cert_sig_alg_count=context->htls_tls_config.certificate_signature_algorithm_count;
        }
        else
        {
            bool include_all_stateful=!context->flags.dtls;
            uint16_t local_stateful_scheme=htls_hsm_stateful_tls_scheme(&context->htls_tls_config);
            if(include_all_stateful || (local_stateful_scheme!=0))
            {
                size_t extended_count=0;
                for(size_t i=0; i<cert_sig_alg_count; i++)
                {
                    default_cert_sig_algs_ext[extended_count++]=cert_sig_algs[i];
                }
                for(size_t i=0; i<(sizeof(htls_hsm_stateful_tls_schemes)/sizeof(htls_hsm_stateful_tls_schemes[0])); i++)
                {
                    uint16_t stateful_scheme=htls_hsm_stateful_tls_schemes[i];
                    if(!include_all_stateful && (stateful_scheme!=local_stateful_scheme))
                    {
                        continue;
                    }
                    default_cert_sig_algs_ext[extended_count++]=stateful_scheme;
                }
                cert_sig_algs=default_cert_sig_algs_ext;
                cert_sig_alg_count=extended_count;
            }
            if(htls_gost_context_offers_tls13_suite(context)
                    && (cert_sig_alg_count+7<=sizeof(gost_cert_sig_algs)/sizeof(gost_cert_sig_algs[0])))
            {
                memcpy(gost_cert_sig_algs,cert_sig_algs,cert_sig_alg_count*sizeof(uint16_t));
                cert_sig_alg_count+=7;
                for(size_t i=0; i<7; i++)
                {
                    gost_cert_sig_algs[cert_sig_alg_count-7+i]=(uint16_t)(HTLS_SIGNATURE_SCHEME_GOST_2012_256A+i);
                }
                cert_sig_algs=gost_cert_sig_algs;
            }
        }
        if(cert_sig_alg_count>(0xFFFF/2))
        {
            return false;
        }
        htls_writer_u16(&ext_writer,HTLS_EXTENSION_SIGNATURE_ALGORITHMS_CERT);
        htls_writer_u16(&ext_writer,(uint16_t)(2+cert_sig_alg_count*2));
        htls_writer_u16(&ext_writer,(uint16_t)(cert_sig_alg_count*2));
        context->tls13_cert_sig_alg_count=0;
        for(size_t i=0; (i<cert_sig_alg_count) && (context->tls13_cert_sig_alg_count<sizeof(context->tls13_cert_sig_algs)/sizeof(context->tls13_cert_sig_algs[0])); i++)
        {
            htls_writer_u16(&ext_writer,cert_sig_algs[i]);
            context->tls13_cert_sig_algs[context->tls13_cert_sig_alg_count++]=cert_sig_algs[i];
        }
        context->flags.tls13_cert_sig_algs_set=(context->tls13_cert_sig_alg_count>0);
    }
    if((context->htls_tls_config.alpn_protocols!=NULL) && (context->htls_tls_config.alpn_protocol_count>0))
    {
        size_t alpn_list_length=0;
        for(size_t i=0; i<context->htls_tls_config.alpn_protocol_count; i++)
        {
            if(context->htls_tls_config.alpn_protocols[i]==NULL)
            {
                return false;
            }
            size_t protocol_length=strlen(context->htls_tls_config.alpn_protocols[i]);
            if((protocol_length==0) || (protocol_length>255))
            {
                return false;
            }
            alpn_list_length+=1+protocol_length;
        }
        if(alpn_list_length>0xFFFF)
        {
            return false;
        }
        htls_writer_u16(&ext_writer,HTLS_EXTENSION_ALPN);
        htls_writer_u16(&ext_writer,(uint16_t)(2+alpn_list_length));
        htls_writer_u16(&ext_writer,(uint16_t)alpn_list_length);
        for(size_t i=0; i<context->htls_tls_config.alpn_protocol_count; i++)
        {
            size_t protocol_length=strlen(context->htls_tls_config.alpn_protocols[i]);
            htls_writer_u8(&ext_writer,(uint8_t)protocol_length);
            htls_writer_bytes(&ext_writer,(const uint8_t *)context->htls_tls_config.alpn_protocols[i],protocol_length);
        }
    }
    if(context->flags.dtls && !context->flags.quic && (context->srtp_profile_count>0))
    {
        if(!htls_srtp_write_extension(&ext_writer,false,context))
        {
            return false;
        }
    }
    if(context->flags.ticket_requested && (tls12_offered || !offer_tls13))
    {
        htls_writer_u16(&ext_writer,35);
        htls_writer_u16(&ext_writer,(uint16_t)context->client_ticket_length);
        htls_writer_bytes(&ext_writer,context->client_ticket,context->client_ticket_length);
    }
    if(context->htls_tls_config.flags.request_ocsp_stapling)
    {
        uint8_t nonce_ext[96];
        size_t nonce_ext_length=0;
        if((context->htls_tls_config.ocsp_nonce!=NULL) && (context->htls_tls_config.ocsp_nonce_length>0))
        {
            if(context->htls_tls_config.ocsp_nonce_length>64)
            {
                return false;
            }
            static const uint8_t ocsp_nonce_oid[]={0x2b,0x06,0x01,0x05,0x05,0x07,0x30,0x01,0x02};
            size_t nonce_length=context->htls_tls_config.ocsp_nonce_length;
            nonce_ext[0]=0x30;
            nonce_ext[1]=(uint8_t)(13+nonce_length);
            nonce_ext[2]=0x06;
            nonce_ext[3]=0x09;
            memcpy(nonce_ext+4,ocsp_nonce_oid,sizeof(ocsp_nonce_oid));
            nonce_ext[13]=0x04;
            nonce_ext[14]=(uint8_t)nonce_length;
            memcpy(nonce_ext+15,context->htls_tls_config.ocsp_nonce,nonce_length);
            nonce_ext_length=15+nonce_length;
        }
        htls_writer_u16(&ext_writer,5);
        htls_writer_u16(&ext_writer,(uint16_t)(5+nonce_ext_length));
        htls_writer_u8(&ext_writer,1);
        htls_writer_u16(&ext_writer,0);
        htls_writer_u16(&ext_writer,(uint16_t)nonce_ext_length);
        if(nonce_ext_length>0)
        {
            htls_writer_bytes(&ext_writer,nonce_ext,nonce_ext_length);
        }
    }
    if(context->htls_tls_config.flags.request_sct)
    {
        htls_writer_u16(&ext_writer,18);
        htls_writer_u16(&ext_writer,0);
    }
    if((!offer_tls13) || tls12_offered)
    {
        if(tls12_offered || legacy_offered)
        {
#if HTLS_ENABLE_INTERNAL_TEST_API
            if((context->htls_tls_config.encrypt_then_mac!=HTLS_ETM_DISABLED) && !context->test_omit_etm_extension)
#else
            if(context->htls_tls_config.encrypt_then_mac!=HTLS_ETM_DISABLED)
#endif
            {
                htls_writer_u16(&ext_writer,HTLS_EXTENSION_ENCRYPT_THEN_MAC);
                htls_writer_u16(&ext_writer,0);
            }
            if(tls12_offered)
            {
                bool offer_ems=!context->flags.renegotiating || context->flags.use_extended_master_secret;
#if HTLS_ENABLE_INTERNAL_TEST_API
                if(offer_ems && !context->test_omit_ems_extension)
#else
                if(offer_ems)
#endif
                {
                    htls_writer_u16(&ext_writer,HTLS_EXTENSION_EXTENDED_MASTER_SECRET);
                    htls_writer_u16(&ext_writer,0);
                }
            }
        }
        htls_writer_u16(&ext_writer,HTLS_EXTENSION_RENEGOTIATION_INFO);
#if HTLS_ENABLE_INTERNAL_TEST_API
        uint8_t reneg_mode=context->renegotiation_test_mode;
#else
        uint8_t reneg_mode=0;
#endif
        if(context->flags.renegotiating && context->flags.reneg_client_verify_set && (reneg_mode!=1))
        {
            uint8_t verify_data[12];
            memcpy(verify_data,context->reneg_client_verify,sizeof(verify_data));
            if(reneg_mode==2)
            {
                verify_data[0]^=0xFF;
            }
            htls_writer_u16(&ext_writer,13);
            htls_writer_u8(&ext_writer,12);
            htls_writer_bytes(&ext_writer,verify_data,12);
        }
        else if(!context->flags.renegotiating && (reneg_mode==3))
        {
            static const uint8_t bogus_verify[12]={0};
            htls_writer_u16(&ext_writer,13);
            htls_writer_u8(&ext_writer,12);
            htls_writer_bytes(&ext_writer,bogus_verify,12);
        }
        else
        {
            htls_writer_u16(&ext_writer,1);
            htls_writer_u8(&ext_writer,0);
        }
    }
    if(offer_tls13 && early_data_offer)
    {
        htls_writer_u16(&ext_writer,HTLS_EXTENSION_EARLY_DATA);
        htls_writer_u16(&ext_writer,0);
        context->flags.tls13_early_data_offered=true;
        htls_ops_note_early_data_offered(context);
    }
    if(context->flags.tls13_ech_inner_build)
    {
        /* ClientHelloInner的encrypted_client_hello(type=inner)参与PSK binder计算。 */
        htls_writer_u16(&ext_writer,HTLS_EXTENSION_ENCRYPTED_CLIENT_HELLO);
        htls_writer_u16(&ext_writer,1);
        htls_writer_u8(&ext_writer,1);
    }
    /* pre_shared_key必须位于扩展列表末尾。 */
    if(!htls_custom_extension_build_message(context,HTLS_CUSTOM_EXTENSION_CLIENT_HELLO,&ext_writer,false))
    {
        return false;
    }
    if(offer_tls13 && resumption_offer)
    {
        size_t hash_length=htls_hash_length(context->tls13_resume_prf_hash);
        size_t identities_length=2+context->client_ticket_length+4;
        size_t binders_length=1+hash_length;
        size_t psk_data_length=2+identities_length+2+binders_length;
        if(psk_data_length>0xFFFF)
        {
            return false;
        }
        htls_writer_u16(&ext_writer,HTLS_EXTENSION_PRE_SHARED_KEY);
        htls_writer_u16(&ext_writer,(uint16_t)psk_data_length);
        htls_writer_u16(&ext_writer,(uint16_t)identities_length);
        htls_writer_u16(&ext_writer,(uint16_t)context->client_ticket_length);
        htls_writer_bytes(&ext_writer,context->client_ticket,context->client_ticket_length);
        uint32_t ticket_age_ms=0;
        if(context->tls13_resume_timestamp!=0)
        {
            uint64_t now=htls_time_now();
            if(now>context->tls13_resume_timestamp)
            {
                uint64_t age_seconds=(uint64_t)(now-context->tls13_resume_timestamp);
                uint64_t age_ms=age_seconds*1000ULL;
                if(age_ms>UINT32_MAX)
                {
                    age_ms=UINT32_MAX;
                }
                ticket_age_ms=(uint32_t)age_ms;
            }
        }
#if HTLS_ENABLE_INTERNAL_TEST_API
        if(context->tls13_test_resume_age_offset_ms!=0)
        {
            uint64_t offset_age=(uint64_t)ticket_age_ms+context->tls13_test_resume_age_offset_ms;
            ticket_age_ms=(offset_age>UINT32_MAX)?UINT32_MAX:(uint32_t)offset_age;
        }
#endif
        htls_writer_u32(&ext_writer,context->tls13_resume_age_add+ticket_age_ms);
        psk_binders_length_offset=ext_writer.htls_tls_length;
        htls_writer_u16(&ext_writer,(uint16_t)binders_length);
        psk_binder_offset=ext_writer.htls_tls_length;
        htls_writer_u8(&ext_writer,(uint8_t)hash_length);
        for(size_t i=0; i<hash_length; i++)
        {
            htls_writer_u8(&ext_writer,0);
        }
        psk_binder_prf_hash=context->tls13_resume_prf_hash;
        context->flags.tls13_psk_offered=true;
        context->tls13_psk_source=HTLS_TLS13_PSK_SOURCE_RESUMPTION;
    }
    else if(offer_tls13 && has_external_psk)
    {
        const size_t hash_length=32;
        size_t identities_length=2+external_psk_identity_length+4;
        size_t binders_length=1+hash_length;
        size_t psk_data_length=2+identities_length+2+binders_length;
        if(psk_data_length<=0xFFFF)
        {
            htls_writer_u16(&ext_writer,HTLS_EXTENSION_PRE_SHARED_KEY);
            htls_writer_u16(&ext_writer,(uint16_t)psk_data_length);
            htls_writer_u16(&ext_writer,(uint16_t)identities_length);
            htls_writer_u16(&ext_writer,(uint16_t)external_psk_identity_length);
            if(external_psk_identity_length>0)
            {
                htls_writer_bytes(&ext_writer,external_psk_identity,external_psk_identity_length);
            }
            htls_writer_u32(&ext_writer,0);
            psk_binders_length_offset=ext_writer.htls_tls_length;
            htls_writer_u16(&ext_writer,(uint16_t)binders_length);
            psk_binder_offset=ext_writer.htls_tls_length;
            htls_writer_u8(&ext_writer,(uint8_t)hash_length);
            for(size_t i=0; i<hash_length; i++)
            {
                htls_writer_u8(&ext_writer,0);
            }
            memcpy(context->tls13_psk,external_psk,external_psk_length);
            context->tls13_psk_length=external_psk_length;
            psk_binder_prf_hash=HTLS_PRF_SHA256;
            psk_binder_external=true;
            context->flags.tls13_psk_offered=true;
            context->tls13_psk_source=HTLS_TLS13_PSK_SOURCE_EXTERNAL;
        }
    }
    else if((context->tls13_state!=NULL) && (context->tls13_state->psk_state!=NULL))
    {
        context->tls13_psk_length=0;
        context->flags.tls13_psk_offered=false;
        context->tls13_psk_source=HTLS_TLS13_PSK_SOURCE_NONE;
    }
    if(!ext_writer.flags.ok)
    {
        return false;
    }
    context->offered_extension_count=0;
    size_t offered_offset=0;
    while((offered_offset+4)<=ext_writer.htls_tls_length)
    {
        uint16_t extension_type=(uint16_t)(((uint16_t)extensions[offered_offset]<<8)|extensions[offered_offset+1]);
        uint16_t extension_length=(uint16_t)(((uint16_t)extensions[offered_offset+2]<<8)|extensions[offered_offset+3]);
        if(((size_t)extension_length>(ext_writer.htls_tls_length-offered_offset-4)))
        {
            return false;
        }
        if(!htls_offered_extension_add(context,extension_type))
        {
            return false;
        }
        offered_offset+=4+(size_t)extension_length;
    }
    if(offered_offset!=ext_writer.htls_tls_length)
    {
        return false;
    }
    size_t extensions_start=writer.htls_tls_length;
    htls_writer_u16(&writer,(uint16_t)ext_writer.htls_tls_length);
    htls_writer_bytes(&writer,extensions,ext_writer.htls_tls_length);
    if(!writer.flags.ok)
    {
        return false;
    }
    if(psk_binders_length_offset!=(size_t)-1)
    {
        size_t hash_length=htls_hash_length(psk_binder_prf_hash);
        size_t prefix_length=extensions_start+2+psk_binders_length_offset;
        size_t binder_offset=extensions_start+2+psk_binder_offset+1;
        if((hash_length==0) || (prefix_length>writer.htls_tls_length) || ((binder_offset+hash_length)>writer.htls_tls_length))
        {
            return false;
        }
        uint8_t transcript_hash[HTLS_MAX_HASH_LENGTH];
        size_t transcript_hash_length=0;
        if(!htls_tls13_client_hello_prefix_hash(context,psk_binder_prf_hash,body,writer.htls_tls_length,prefix_length,
                                                transcript_hash,&transcript_hash_length)
                || (transcript_hash_length!=hash_length))
        {
            return false;
        }
        uint8_t binder[HTLS_MAX_HASH_LENGTH];
        if(!htls_tls13_binder_from_hash(context->flags.dtls13,psk_binder_prf_hash,
                                        context->tls13_psk,context->tls13_psk_length,
                                        transcript_hash,transcript_hash_length,psk_binder_external?"ext binder":"res binder",binder))
        {
            return false;
        }
        memcpy(body+binder_offset,binder,hash_length);
    }
    *body_length=writer.htls_tls_length;
    return true;
}

static bool htls_build_server_hello(htls_context_t *context,uint8_t *body,size_t capacity,size_t *body_length)
{
    htls_writer_t writer;
    htls_writer_init(&writer,body,capacity);
    htls_writer_u16(&writer,htls_handshake_wire_version(context,(context->negotiated_version!=0)?context->negotiated_version:HTLS_VERSION_TLS12));
    htls_writer_bytes(&writer,context->server_random,sizeof(context->server_random));
    htls_writer_u8(&writer,(uint8_t)context->session_id_length);
    htls_writer_bytes(&writer,context->session_id,context->session_id_length);
    htls_writer_u16(&writer,context->cipher_suite);
    htls_writer_u8(&writer,0);

    uint8_t extensions[512];
    htls_writer_t ext_writer;
    htls_writer_init(&ext_writer,extensions,sizeof(extensions));
    bool send_server_certificate_type=false;
    bool send_client_certificate_type=false;
    if(!htls_server_prepare_certificate_type_extensions(context,false,
            &send_server_certificate_type,&send_client_certificate_type))
    {
        return false;
    }
    if(send_server_certificate_type)
    {
        htls_server_write_certificate_type_extension(&ext_writer,HTLS_EXTENSION_SERVER_CERTIFICATE_TYPE,
                context->server_certificate_type);
    }
    if(send_client_certificate_type)
    {
        htls_server_write_certificate_type_extension(&ext_writer,HTLS_EXTENSION_CLIENT_CERTIFICATE_TYPE,
                context->client_certificate_type);
    }
    if(context->flags.ticket_requested && htls_session_ticket_enabled(&context->htls_tls_config))
    {
        htls_writer_u16(&ext_writer,35);
        htls_writer_u16(&ext_writer,0);
    }
    if(context->flags.ocsp_stapling_requested
            && (context->htls_tls_config.ocsp_response!=NULL)
            && (context->htls_tls_config.ocsp_response_length>0))
    {
        /* 发送CertificateStatus时必须在ServerHello中回送空status_request扩展。 */
        htls_writer_u16(&ext_writer,5);
        htls_writer_u16(&ext_writer,0);
    }
    if(context->alpn_protocol[0]!='\0')
    {
        size_t protocol_length=strlen(context->alpn_protocol);
        htls_writer_u16(&ext_writer,HTLS_EXTENSION_ALPN);
        htls_writer_u16(&ext_writer,(uint16_t)(3+protocol_length));
        htls_writer_u16(&ext_writer,(uint16_t)(1+protocol_length));
        htls_writer_u8(&ext_writer,(uint8_t)protocol_length);
        htls_writer_bytes(&ext_writer,(const uint8_t *)context->alpn_protocol,protocol_length);
    }
    if(context->flags.dtls && !context->flags.dtls13 && context->flags.srtp_negotiated)
    {
        if(!htls_srtp_write_extension(&ext_writer,true,context))
        {
            return false;
        }
    }
    if((context->peer_max_fragment_length_code!=0)
            && (context->htls_tls_config.max_record_size==0
                || (context->htls_tls_config.max_record_size>=htls_max_fragment_length_size(context->peer_max_fragment_length_code))))
    {
        htls_writer_u16(&ext_writer,HTLS_EXTENSION_MAX_FRAGMENT_LENGTH);
        htls_writer_u16(&ext_writer,1);
        htls_writer_u8(&ext_writer,context->peer_max_fragment_length_code);
    }
    if(context->flags.peer_record_size_limit_set && (context->htls_tls_config.max_record_size!=0))
    {
        htls_writer_u16(&ext_writer,HTLS_EXTENSION_RECORD_SIZE_LIMIT);
        htls_writer_u16(&ext_writer,2);
        htls_writer_u16(&ext_writer,context->htls_tls_config.max_record_size);
    }
    bool include_ems=context->flags.use_extended_master_secret;
#if HTLS_ENABLE_INTERNAL_TEST_API
    if(context->test_omit_ems_extension)
    {
        include_ems=false;
    }
    if(context->test_force_ems_extension)
    {
        include_ems=true;
    }
#endif
    if(include_ems)
    {
        htls_writer_u16(&ext_writer,HTLS_EXTENSION_EXTENDED_MASTER_SECRET);
        htls_writer_u16(&ext_writer,0);
    }
    if(context->flags.encrypt_then_mac)
    {
        htls_writer_u16(&ext_writer,HTLS_EXTENSION_ENCRYPT_THEN_MAC);
        htls_writer_u16(&ext_writer,0);
    }
    htls_writer_u16(&ext_writer,HTLS_EXTENSION_RENEGOTIATION_INFO);
    if(context->flags.renegotiating && context->flags.reneg_client_verify_set && context->flags.reneg_server_verify_set)
    {
        htls_writer_u16(&ext_writer,25);
        htls_writer_u8(&ext_writer,24);
        htls_writer_bytes(&ext_writer,context->reneg_client_verify,12);
        htls_writer_bytes(&ext_writer,context->reneg_server_verify,12);
    }
    else
    {
        htls_writer_u16(&ext_writer,1);
        htls_writer_u8(&ext_writer,0);
    }
    if(!htls_custom_extension_build_message(context,HTLS_CUSTOM_EXTENSION_SERVER_HELLO,&ext_writer,true))
    {
        return false;
    }
    if(!ext_writer.flags.ok)
    {
        return false;
    }
    htls_writer_u16(&writer,(uint16_t)ext_writer.htls_tls_length);
    htls_writer_bytes(&writer,extensions,ext_writer.htls_tls_length);
    if(!writer.flags.ok)
    {
        return false;
    }
    *body_length=writer.htls_tls_length;
    return true;
}

static bool htls_build_certificate(htls_context_t *context,uint8_t *body,size_t capacity,size_t *body_length)
{
    const htls_certificate_t *chain=context->htls_tls_config.certificate_chain;
    size_t chain_count=context->htls_tls_config.certificate_chain_count;
    htls_certificate_t single;
    if((chain==NULL) || (chain_count==0))
    {
        single.der=context->htls_tls_config.certificate;
        single.length=context->htls_tls_config.certificate_length;
        chain=&single;
        chain_count=1;
    }
    bool use_rpk=(context->htls_tls_role==HTLS_ROLE_SERVER)
                ?(context->server_certificate_type==HTLS_CERTIFICATE_TYPE_RAW_PUBLIC_KEY)
                :(context->client_certificate_type==HTLS_CERTIFICATE_TYPE_RAW_PUBLIC_KEY);
    if(use_rpk)
    {
        const uint8_t *spki_data=NULL;
        size_t spki_length=0;
        if((chain[0].der==NULL) || (chain[0].length==0)
                || !htls_certificate_spki(chain[0].der,chain[0].length,&spki_data,&spki_length)
                || (spki_length==0) || (spki_length>0xFFFFFF))
        {
            return false;
        }
        htls_writer_t rpk_writer;
        htls_writer_init(&rpk_writer,body,capacity);
        htls_writer_u24(&rpk_writer,(uint32_t)spki_length);
        htls_writer_bytes(&rpk_writer,spki_data,spki_length);
        if(!rpk_writer.flags.ok)
        {
            return false;
        }
        *body_length=rpk_writer.htls_tls_length;
        return true;
    }
    size_t list_length=0;
    for(size_t i=0; i<chain_count; i++)
    {
        if((chain[i].der==NULL) || (chain[i].length==0) || (chain[i].length>0xFFFFFF))
        {
            return false;
        }
        list_length+=3+chain[i].length;
        if(list_length>0xFFFFFF)
        {
            return false;
        }
    }
    htls_writer_t writer;
    htls_writer_init(&writer,body,capacity);
    htls_writer_u24(&writer,(uint32_t)list_length);
    for(size_t i=0; i<chain_count; i++)
    {
        htls_writer_u24(&writer,(uint32_t)chain[i].length);
        htls_writer_bytes(&writer,chain[i].der,chain[i].length);
    }
    if(!writer.flags.ok)
    {
        return false;
    }
    *body_length=writer.htls_tls_length;
    return true;
}

static bool htls_build_client_key_exchange(htls_context_t *context,uint8_t *body,size_t capacity,size_t *body_length)
{
    htls_writer_t writer;
    if((context->suite_info!=NULL) && (context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_GOST))
    {
        if(context->peer_gost_public_key_length==0)
        {
            return false;
        }
        const hgost_curve_t *curve=htls_gost_curve_from_index(context->peer_gost_curve);
        if(curve==NULL)
        {
            return false;
        }
        uint8_t ephemeral_private[64];
        uint8_t ephemeral_public[128];
        if(!hgost_keygen(curve,ephemeral_public,ephemeral_private))
        {
            return false;
        }
        uint8_t secret[32];
        htls_random(context,secret,sizeof(secret));
        uint8_t hash[32];
        bool ok=htls_gost_hash_randoms(context,hash);

        if(ok && (context->suite_info->htls_tls_protection==HTLS_PROTECTION_GOST_CTR_OMAC))
        {
            bool kuz=(context->cipher_suite==HTLS_CIPHER_GOSTR341112_256_WITH_KUZNYECHIK_CTR_OMAC);
            hgost_cipher_t cipher=kuz?HGOST_CIPHER_KUZNYECHIK:HGOST_CIPHER_MAGMA;
            size_t block_size=hgost_block_size(cipher);
            uint8_t export_keys[64];
            uint8_t exported[48];
            size_t exported_length=sizeof(exported);
            if(!htls_gost_keg(curve,ephemeral_private,context->peer_gost_public_key,hash,export_keys)
                    || !htls_gost_kexp15(cipher,secret,export_keys,export_keys+32,hash+24,block_size/2,exported,&exported_length)
                    || !htls_gost_build_key_transport_omac(curve,ephemeral_public,exported,exported_length,body,capacity,body_length))
            {
                ok=false;
            }
            htls_secure_zero(export_keys,sizeof(export_keys));
            htls_secure_zero(exported,sizeof(exported));
        }
        else if(ok && (context->suite_info->htls_tls_protection==HTLS_PROTECTION_GOST_CNT_IMIT))
        {
            uint8_t key_exp[32];
            uint8_t exported[44];
            if(!htls_gost_keg_28147(curve,ephemeral_private,context->peer_gost_public_key,hash,key_exp)
                    || !htls_gost_kexp28147(secret,key_exp,hash,exported)
                    || !htls_gost_build_key_transport_28147(curve,ephemeral_public,exported,body,capacity,body_length))
            {
                ok=false;
            }
            htls_secure_zero(key_exp,sizeof(key_exp));
            htls_secure_zero(exported,sizeof(exported));
        }
        else
        {
            ok=false;
        }
        if(ok)
        {
            memcpy(context->premaster_secret,secret,sizeof(secret));
            context->premaster_length=sizeof(secret);
        }
        htls_secure_zero(ephemeral_private,sizeof(ephemeral_private));
        htls_secure_zero(secret,sizeof(secret));
        htls_secure_zero(hash,sizeof(hash));
        return ok;
    }
    if((context->suite_info!=NULL)
            && ((context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_SRP)
                || (context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_SRP_RSA)
                || (context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_SRP_DSS)))
    {
        const uint8_t *client_public=NULL;
        size_t client_public_length=0;
        if(!htls_srp_client_public(context,&client_public,&client_public_length)
                || (client_public_length==0) || (client_public_length>0xFFFF))
        {
            return false;
        }
        htls_writer_init(&writer,body,capacity);
        htls_writer_u16(&writer,(uint16_t)client_public_length);
        htls_writer_bytes(&writer,client_public,client_public_length);
        if(!writer.flags.ok)
        {
            return false;
        }
        *body_length=writer.htls_tls_length;
        return true;
    }
    if((context->suite_info!=NULL) && (context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_RSA_PSK))
    {
        uint16_t client_version=(context->client_hello_version!=0)?context->client_hello_version:context->max_version;
        context->premaster_secret[0]=(uint8_t)(client_version>>8);
        context->premaster_secret[1]=(uint8_t)client_version;
        htls_random(context,context->premaster_secret+2,46);
        context->premaster_length=48;
        size_t cipher_capacity=0;
        if(!htls_rsa_key_size(context->peer_key.rsa.n,context->peer_key.rsa.n_length,&cipher_capacity))
        {
            return false;
        }
        uint8_t *cipher=(uint8_t *)hmalloc(cipher_capacity);
        if(cipher==NULL)
        {
            return false;
        }
        memset(cipher,0,cipher_capacity);
        bool ok=false;
        size_t cipher_length=0;
        if(htls_rsa_encrypt_premaster(context->peer_key.rsa.n,context->peer_key.rsa.n_length,
                                      context->peer_key.rsa.e,context->peer_key.rsa.e_length,
                                      context->premaster_secret,cipher,&cipher_length)
                && htls_psk_build_premaster(context,context->premaster_secret,48))
        {
            const uint8_t *psk_identity=context->htls_tls_config.psk_identity;
            size_t identity_length=context->htls_tls_config.psk_identity_length;
            if((context->dh_state!=NULL) && (context->dh_state->htls_tls_identity!=NULL))
            {
                psk_identity=context->dh_state->htls_tls_identity;
                identity_length=context->dh_state->identity_length;
            }
            if((identity_length<=0xFFFF) && ((identity_length==0) || (psk_identity!=NULL)))
            {
                htls_writer_init(&writer,body,capacity);
                htls_writer_u16(&writer,(uint16_t)identity_length);
                if(identity_length>0)
                {
                    htls_writer_bytes(&writer,psk_identity,identity_length);
                }
                htls_writer_u16(&writer,(uint16_t)cipher_length);
                htls_writer_bytes(&writer,cipher,cipher_length);
                if(writer.flags.ok)
                {
                    *body_length=writer.htls_tls_length;
                    ok=true;
                }
            }
        }
        htls_secure_zero(cipher,cipher_capacity);
        hfree(cipher);
        return ok;
    }
    if((context->suite_info!=NULL)
            && ((context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_PSK)
                || (context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_ECDHE_PSK)
                || (context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_DHE_PSK)))
    {
        const uint8_t *psk_identity=context->htls_tls_config.psk_identity;
        size_t identity_length=context->htls_tls_config.psk_identity_length;
        if((context->dh_state!=NULL) && (context->dh_state->htls_tls_identity!=NULL))
        {
            psk_identity=context->dh_state->htls_tls_identity;
            identity_length=context->dh_state->identity_length;
        }
        if((identity_length>0xFFFF) || ((identity_length>0) && (psk_identity==NULL)))
        {
            return false;
        }
        if(context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_PSK)
        {
            if(!htls_psk_build_premaster(context,NULL,0))
            {
                return false;
            }
        }
        else if((context->dh_state==NULL) || (context->dh_state->secret_length==0))
        {
            return false;
        }
        htls_writer_init(&writer,body,capacity);
        htls_writer_u16(&writer,(uint16_t)identity_length);
        if(identity_length>0)
        {
            htls_writer_bytes(&writer,psk_identity,identity_length);
        }
        if(context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_ECDHE_PSK)
        {
            if((context->dh_state==NULL) || (context->dh_state->public_key_length==0))
            {
                return false;
            }
            htls_writer_u8(&writer,(uint8_t)context->dh_state->public_key_length);
            htls_writer_bytes(&writer,context->dh_state->public_key,context->dh_state->public_key_length);
        }
        else if(context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_DHE_PSK)
        {
            if((context->dh_state==NULL) || (context->dh_state->public_key_length==0))
            {
                return false;
            }
            htls_writer_u16(&writer,(uint16_t)context->dh_state->public_key_length);
            htls_writer_bytes(&writer,context->dh_state->public_key,context->dh_state->public_key_length);
        }
        if(!writer.flags.ok)
        {
            return false;
        }
        *body_length=writer.htls_tls_length;
        return true;
    }
    if((context->suite_info!=NULL) && htls_key_exchange_is_static_dh(context->suite_info->key_exchange))
    {
        if((context->dh_state==NULL) || (context->dh_state->prime_length==0)
                || (context->dh_state->peer_public_length==0)
                || !htls_dh_generate_key(context) || !htls_dh_compute_secret(context))
        {
            return false;
        }
        htls_writer_init(&writer,body,capacity);
        htls_writer_u16(&writer,(uint16_t)context->dh_state->public_key_length);
        htls_writer_bytes(&writer,context->dh_state->public_key,context->dh_state->public_key_length);
        if(!writer.flags.ok)
        {
            return false;
        }
        *body_length=writer.htls_tls_length;
        return true;
    }
    if(((context->suite_info!=NULL) && ((context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_ECDHE_RSA) || (context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_ECDHE_ECDSA) || (context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_ECDH_ANON) || htls_key_exchange_is_static_ecdh(context->suite_info->key_exchange))))
    {
        size_t field_bytes=htls_ec_field_bytes(context->ec_named_curve);
        if(field_bytes==0)
        {
            return false;
        }
        uint8_t compressed[67];
        if(!htls_ec_keygen(context->ec_named_curve,compressed,context->ec_private))
        {
            return false;
        }
        uint8_t point[133];
        size_t point_length=0;
        size_t public_length=HTLS_EC_GROUP_IS_RAW(context->ec_named_curve)?field_bytes:(field_bytes+1);
        if(!htls_ec_public_uncompress(context->ec_named_curve,compressed,public_length,point,&point_length))
        {
            return false;
        }
        if(!htls_ec_shared_secret(context->ec_named_curve,context->ec_public_state.peer_public_key.htls_tls_data,context->ec_private,context->premaster_secret,&context->premaster_length))
        {
            return false;
        }
        htls_writer_init(&writer,body,capacity);
        htls_writer_u8(&writer,(uint8_t)point_length);
        htls_writer_bytes(&writer,point,point_length);
        if(!writer.flags.ok)
        {
            return false;
        }
        *body_length=writer.htls_tls_length;
        return true;
    }
    if((context->suite_info!=NULL)
            && ((context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_DHE_RSA)
                || (context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_DHE_DSS)
                || (context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_DH_ANON)))
    {
        if((context->dh_state==NULL) || (context->dh_state->public_key_length==0)
                || (context->dh_state->secret_length==0))
        {
            return false;
        }
        htls_writer_init(&writer,body,capacity);
        htls_writer_u16(&writer,(uint16_t)context->dh_state->public_key_length);
        htls_writer_bytes(&writer,context->dh_state->public_key,context->dh_state->public_key_length);
        if(!writer.flags.ok)
        {
            return false;
        }
        *body_length=writer.htls_tls_length;
        return true;
    }

    size_t cipher_capacity=0;
    if(!htls_rsa_key_size(context->peer_key.rsa.n,context->peer_key.rsa.n_length,&cipher_capacity))
    {
        return false;
    }
    uint8_t *cipher=(uint8_t *)hmalloc(cipher_capacity);
    if(cipher==NULL)
    {
        return false;
    }
    memset(cipher,0,cipher_capacity);
    bool ok=false;
    size_t cipher_length=0;
    context->premaster_length=48;
    if(htls_rsa_encrypt_premaster(context->peer_key.rsa.n,context->peer_key.rsa.n_length,context->peer_key.rsa.e,context->peer_key.rsa.e_length,context->premaster_secret,cipher,&cipher_length))
    {
        htls_writer_init(&writer,body,capacity);
        htls_writer_u16(&writer,(uint16_t)cipher_length);
        htls_writer_bytes(&writer,cipher,cipher_length);
        if(writer.flags.ok)
        {
            *body_length=writer.htls_tls_length;
            ok=true;
        }
    }
    htls_secure_zero(cipher,cipher_capacity);
    hfree(cipher);
    return ok;
}

static bool htls_parse_client_key_exchange(htls_context_t *context,const uint8_t *body,size_t body_length)
{
    htls_reader_t reader;
    htls_reader_init(&reader,body,body_length);
    if((context->suite_info!=NULL) && (context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_GOST))
    {
        const hgost_curve_t *curve=htls_gost_curve_from_index((uint8_t)context->htls_tls_config.gost_curve);
        if(curve==NULL)
        {
            htls_set_error(context,HTLS_ERROR_INTERNAL);
            return false;
        }
        uint8_t private_key_le[64];
        memset(private_key_le,0,sizeof(private_key_le));
        if((context->htls_tls_config.hsm_key==NULL)
                && !htls_gost_config_private_le(&context->htls_tls_config,curve,private_key_le))
        {
            htls_set_error(context,HTLS_ERROR_INTERNAL);
            return false;
        }
        uint8_t hash[32];
        uint8_t secret[32];
        bool ok=htls_gost_hash_randoms(context,hash);
        if(ok && (context->suite_info->htls_tls_protection==HTLS_PROTECTION_GOST_CTR_OMAC))
        {
            const uint8_t *key_exp=NULL;
            size_t key_exp_length=0;
            uint8_t peer_curve=0;
            uint8_t peer_public[128];
            size_t peer_public_length=0;
            if(!htls_gost_parse_key_transport_omac(body,body_length,&key_exp,&key_exp_length,
                                                   &peer_curve,peer_public,&peer_public_length)
                    || (peer_curve!=(uint8_t)context->htls_tls_config.gost_curve))
            {
                ok=false;
            }
            else
            {
                bool kuz=(context->cipher_suite==HTLS_CIPHER_GOSTR341112_256_WITH_KUZNYECHIK_CTR_OMAC);
                hgost_cipher_t cipher=kuz?HGOST_CIPHER_KUZNYECHIK:HGOST_CIPHER_MAGMA;
                size_t block_size=hgost_block_size(cipher);
                uint8_t export_keys[64];
                ok=(context->htls_tls_config.hsm_key!=NULL
                        ?htls_hsm_gost_keg(context,curve,peer_public,hash,export_keys)
                        :htls_gost_keg(curve,private_key_le,peer_public,hash,export_keys))
                   && htls_gost_kimp15(cipher,key_exp,key_exp_length,export_keys,export_keys+32,hash+24,block_size/2,secret);
                htls_secure_zero(export_keys,sizeof(export_keys));
            }
        }
        else if(ok && (context->suite_info->htls_tls_protection==HTLS_PROTECTION_GOST_CNT_IMIT))
        {
            uint8_t exported[44];
            uint8_t peer_curve=0;
            uint8_t peer_public[128];
            size_t peer_public_length=0;
            if(!htls_gost_parse_key_transport_28147(body,body_length,exported,&peer_curve,peer_public,&peer_public_length)
                    || (peer_curve!=(uint8_t)context->htls_tls_config.gost_curve))
            {
                ok=false;
            }
            else
            {
                uint8_t key_exp[32];
                ok=(context->htls_tls_config.hsm_key!=NULL
                        ?htls_hsm_gost_keg_28147(context,curve,peer_public,hash,key_exp)
                        :htls_gost_keg_28147(curve,private_key_le,peer_public,hash,key_exp))
                   && htls_gost_kimp28147(exported,key_exp,hash,secret);
                htls_secure_zero(key_exp,sizeof(key_exp));
            }
        }
        else
        {
            ok=false;
        }

        if(ok)
        {
            memcpy(context->premaster_secret,secret,sizeof(secret));
            context->premaster_length=sizeof(secret);
        }
        else
        {
            htls_set_error(context,HTLS_ERROR_DECRYPT);
        }
        htls_secure_zero(private_key_le,sizeof(private_key_le));
        htls_secure_zero(hash,sizeof(hash));
        htls_secure_zero(secret,sizeof(secret));
        return ok;
    }
    if((context->suite_info!=NULL)
            && ((context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_SRP)
                || (context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_SRP_RSA)
                || (context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_SRP_DSS)))
    {
        uint16_t client_public_length=htls_reader_u16(&reader);
        const uint8_t *client_public=htls_reader_bytes(&reader,client_public_length);
        if(!reader.flags.ok || (client_public==NULL) || (client_public_length==0)
                || (reader.htls_tls_offset!=reader.htls_tls_length))
        {
            htls_set_error(context,HTLS_ERROR_DECODE);
            return false;
        }
        if(!htls_srp_server_compute(context,client_public,client_public_length))
        {
            htls_set_error(context,HTLS_ERROR_ILLEGAL_PARAMETER);
            return false;
        }
        return true;
    }
    if((context->suite_info!=NULL) && htls_key_exchange_is_static_dh(context->suite_info->key_exchange))
    {
        uint16_t peer_public_length=htls_reader_u16(&reader);
        const uint8_t *peer_public=htls_reader_bytes(&reader,peer_public_length);
        if(!reader.flags.ok || (peer_public==NULL) || (peer_public_length==0)
                || (reader.htls_tls_offset!=reader.htls_tls_length)
                || (context->dh_state==NULL) || (context->dh_state->prime_length==0)
                || ((context->dh_state->private_key_length==0)
                    && !((context->htls_tls_config.hsm_key!=NULL) && context->dh_state->flags.static_key)))
        {
            htls_set_error(context,HTLS_ERROR_DECODE);
            return false;
        }
        if((peer_public_length>sizeof(context->dh_state->peer_public))
                || !htls_dh_peer_public_valid(peer_public,peer_public_length,
                                              context->dh_state->htls_tls_prime,context->dh_state->prime_length))
        {
            htls_set_error(context,HTLS_ERROR_ILLEGAL_PARAMETER);
            return false;
        }
        memcpy(context->dh_state->peer_public,peer_public,peer_public_length);
        context->dh_state->peer_public_length=peer_public_length;
        if(!htls_dh_compute_secret(context))
        {
            htls_set_error(context,HTLS_ERROR_DECRYPT);
            return false;
        }
        return true;
    }
    if((context->suite_info!=NULL) && (context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_RSA_PSK))
    {
        uint16_t identity_length=htls_reader_u16(&reader);
        const uint8_t *identity=htls_reader_bytes(&reader,identity_length);
        if(!reader.flags.ok || ((identity_length>0) && (identity==NULL)) || (context->dh_state==NULL))
        {
            htls_set_error(context,HTLS_ERROR_DECODE);
            return false;
        }
        const uint8_t *selected_psk=NULL;
        size_t selected_psk_length=0;
        if(!htls_tls_config_psk_lookup(&context->htls_tls_config,identity,identity_length,&selected_psk,&selected_psk_length))
        {
            htls_set_error(context,HTLS_ERROR_UNKNOWN_PSK_IDENTITY);
            return false;
        }
        context->dh_state->psk=selected_psk;
        context->dh_state->psk_length=selected_psk_length;
        uint16_t cipher_length=htls_reader_u16(&reader);
        const uint8_t *cipher=htls_reader_bytes(&reader,cipher_length);
        if(!reader.flags.ok || (cipher==NULL) || (cipher_length==0))
        {
            htls_set_error(context,HTLS_ERROR_DECODE);
            return false;
        }
        context->premaster_length=48;
        uint8_t fallback_premaster[48];
        htls_random(context,fallback_premaster,sizeof(fallback_premaster));
        bool decrypt_ok=false;
        if(context->htls_tls_config.hsm_key!=NULL)
        {
            hhsm_error_t hsm_error=HHSM_OK;
            decrypt_ok=htls_hsm_rsa_decrypt_premaster(context,cipher,cipher_length,context->premaster_secret,&hsm_error);
            if(!decrypt_ok && (hsm_error!=HHSM_ERR_AUTHENTICATION))
            {
                htls_secure_zero(fallback_premaster,sizeof(fallback_premaster));
                return false;
            }
        }
        else
        {
            decrypt_ok=htls_rsa_decrypt_premaster_config(&context->htls_tls_config,cipher,cipher_length,context->premaster_secret);
        }
        if(!decrypt_ok
                || ((context->client_hello_version!=0)
                    && ((context->premaster_secret[0]!=(uint8_t)(context->client_hello_version>>8))
                        || (context->premaster_secret[1]!=(uint8_t)context->client_hello_version))))
        {
            memcpy(context->premaster_secret,fallback_premaster,sizeof(fallback_premaster));
        }
        htls_secure_zero(fallback_premaster,sizeof(fallback_premaster));
        if(!htls_psk_build_premaster(context,context->premaster_secret,48))
        {
            htls_set_error(context,HTLS_ERROR_INTERNAL);
            return false;
        }
        return true;
    }
    if((context->suite_info!=NULL)
            && ((context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_PSK)
                || (context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_ECDHE_PSK)
                || (context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_DHE_PSK)))
    {
        uint16_t identity_length=htls_reader_u16(&reader);
        const uint8_t *identity=htls_reader_bytes(&reader,identity_length);
        if(!reader.flags.ok || ((identity_length>0) && (identity==NULL)) || (context->dh_state==NULL))
        {
            htls_set_error(context,HTLS_ERROR_DECODE);
            return false;
        }
        const uint8_t *selected_psk=NULL;
        size_t selected_psk_length=0;
        if(!htls_tls_config_psk_lookup(&context->htls_tls_config,identity,identity_length,&selected_psk,&selected_psk_length))
        {
            htls_set_error(context,HTLS_ERROR_UNKNOWN_PSK_IDENTITY);
            return false;
        }
        context->dh_state->psk=selected_psk;
        context->dh_state->psk_length=selected_psk_length;
        if(context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_PSK)
        {
            if(!htls_psk_build_premaster(context,NULL,0))
            {
                htls_set_error(context,HTLS_ERROR_INTERNAL);
                return false;
            }
            return true;
        }
        if(context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_DHE_PSK)
        {
            uint16_t peer_public_length=htls_reader_u16(&reader);
            const uint8_t *peer_public=htls_reader_bytes(&reader,peer_public_length);
            if(!reader.flags.ok || (peer_public==NULL)
                    || (context->dh_state==NULL) || (peer_public_length>sizeof(context->dh_state->peer_public)))
            {
                htls_set_error(context,HTLS_ERROR_DECODE);
                return false;
            }
            memcpy(context->dh_state->peer_public,peer_public,peer_public_length);
            context->dh_state->peer_public_length=peer_public_length;
            if(!htls_dh_compute_secret(context))
            {
                htls_set_error(context,HTLS_ERROR_DECRYPT);
                return false;
            }
            uint8_t shared[1024];
            size_t shared_length=context->dh_state->secret_length;
            if(shared_length>sizeof(shared))
            {
                htls_set_error(context,HTLS_ERROR_INTERNAL);
                return false;
            }
            memcpy(shared,context->dh_state->htls_tls_secret,shared_length);
            bool ok=htls_psk_build_premaster(context,shared,shared_length);
            htls_secure_zero(shared,sizeof(shared));
            if(!ok)
            {
                htls_set_error(context,HTLS_ERROR_INTERNAL);
                return false;
            }
            return true;
        }
        uint8_t point_length=htls_reader_u8(&reader);
        const uint8_t *point=htls_reader_bytes(&reader,point_length);
        if(!reader.flags.ok || (point==NULL) || (point_length==0))
        {
            htls_set_error(context,HTLS_ERROR_DECODE);
            return false;
        }
        if(!HTLS_EC_GROUP_IS_RAW(context->ec_named_curve)
                && !htls_ec_point_format_allowed(point[0],context->peer_point_formats_set,
                                                 context->peer_supports_uncompressed,context->peer_supports_compressed))
        {
            htls_set_error(context,HTLS_ERROR_ILLEGAL_PARAMETER);
            return false;
        }
        uint8_t compressed[67];
        size_t compressed_length=0;
        if(!htls_ec_public_compress(context->ec_named_curve,point,point_length,compressed,&compressed_length))
        {
            htls_set_error(context,HTLS_ERROR_UNSUPPORTED);
            return false;
        }
        uint8_t shared[66];
        size_t shared_length=0;
        if(!htls_ec_shared_secret(context->ec_named_curve,compressed,context->ec_private,shared,&shared_length))
        {
            htls_set_error(context,HTLS_ERROR_DECRYPT);
            return false;
        }
        bool ok=htls_psk_build_premaster(context,shared,shared_length);
        htls_secure_zero(shared,sizeof(shared));
        if(!ok)
        {
            htls_set_error(context,HTLS_ERROR_INTERNAL);
            return false;
        }
        return true;
    }
    if((context->suite_info!=NULL) && htls_key_exchange_is_static_ecdh(context->suite_info->key_exchange))
    {
        /* 静态ECDH：客户端发送临时EC公钥，服务端用证书私钥计算共享密钥。 */
        uint8_t point_length=htls_reader_u8(&reader);
        const uint8_t *point=htls_reader_bytes(&reader,point_length);
        if(!reader.flags.ok || (point==NULL) || (point_length==0)
                || (reader.htls_tls_offset!=reader.htls_tls_length))
        {
            htls_set_error(context,HTLS_ERROR_DECODE);
            return false;
        }
        if(!HTLS_EC_GROUP_IS_RAW(context->ec_named_curve)
                && !htls_ec_point_format_allowed(point[0],context->peer_point_formats_set,
                                                 context->peer_supports_uncompressed,context->peer_supports_compressed))
        {
            htls_set_error(context,HTLS_ERROR_ILLEGAL_PARAMETER);
            return false;
        }
        size_t field_bytes=htls_ec_field_bytes(context->ec_named_curve);
        const uint8_t *private_key=context->htls_tls_config.ec_private_key;
        size_t private_key_length=context->htls_tls_config.ec_private_key_length;
        if((field_bytes==0)
                || ((context->htls_tls_config.hsm_key==NULL)
                    && ((private_key==NULL) || (private_key_length!=field_bytes)))
                || !htls_ec_public_validate(context->ec_named_curve,point,point_length))
        {
            htls_set_error(context,HTLS_ERROR_ILLEGAL_PARAMETER);
            return false;
        }
        uint8_t compressed[67];
        size_t compressed_length=0;
        if(!htls_ec_public_compress(context->ec_named_curve,point,point_length,compressed,&compressed_length))
        {
            htls_set_error(context,HTLS_ERROR_ILLEGAL_PARAMETER);
            return false;
        }
        uint8_t shared[66];
        size_t shared_length=sizeof(shared);
        bool ok=false;
        if(context->htls_tls_config.hsm_key!=NULL)
        {
            ok=htls_hsm_ecdh(context,context->ec_named_curve,compressed,compressed_length,shared,&shared_length);
        }
        else
        {
            shared_length=0;
            ok=htls_ec_shared_secret(context->ec_named_curve,compressed,private_key,shared,&shared_length);
        }
        htls_secure_zero(compressed,sizeof(compressed));
        if(!ok || (shared_length==0) || (shared_length>sizeof(context->premaster_secret)))
        {
            htls_secure_zero(shared,sizeof(shared));
            htls_set_error(context,HTLS_ERROR_DECRYPT);
            return false;
        }
        memcpy(context->premaster_secret,shared,shared_length);
        context->premaster_length=shared_length;
        htls_secure_zero(shared,sizeof(shared));
        return true;
    }
    if((context->suite_info!=NULL)
            && ((context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_DHE_RSA)
                || (context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_DHE_DSS)
                || (context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_DH_ANON)))
    {
        uint16_t peer_public_length=htls_reader_u16(&reader);
        const uint8_t *peer_public=htls_reader_bytes(&reader,peer_public_length);
        if(!reader.flags.ok || (peer_public==NULL)
                || (context->dh_state==NULL) || (peer_public_length>sizeof(context->dh_state->peer_public)))
        {
            htls_set_error(context,HTLS_ERROR_DECODE);
            return false;
        }
        memcpy(context->dh_state->peer_public,peer_public,peer_public_length);
        context->dh_state->peer_public_length=peer_public_length;
        if(!htls_dh_compute_secret(context))
        {
            htls_set_error(context,HTLS_ERROR_DECRYPT);
            return false;
        }
        return true;
    }
    if(((context->suite_info!=NULL) && ((context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_ECDHE_RSA) || (context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_ECDHE_ECDSA) || (context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_ECDH_ANON))))
    {
        uint8_t point_length=htls_reader_u8(&reader);
        const uint8_t *point=htls_reader_bytes(&reader,point_length);
        if(!reader.flags.ok || (point==NULL) || (point_length==0))
        {
            htls_set_error(context,HTLS_ERROR_DECODE);
            return false;
        }
        if(!HTLS_EC_GROUP_IS_RAW(context->ec_named_curve)
                && !htls_ec_point_format_allowed(point[0],context->peer_point_formats_set,
                                                 context->peer_supports_uncompressed,context->peer_supports_compressed))
        {
            htls_set_error(context,HTLS_ERROR_ILLEGAL_PARAMETER);
            return false;
        }
        uint8_t compressed[67];
        size_t compressed_length=0;
        if(!htls_ec_public_compress(context->ec_named_curve,point,point_length,compressed,&compressed_length))
        {
            htls_set_error(context,HTLS_ERROR_UNSUPPORTED);
            return false;
        }
        return htls_ec_shared_secret(context->ec_named_curve,compressed,context->ec_private,context->premaster_secret,&context->premaster_length);
    }

    uint16_t cipher_length=htls_reader_u16(&reader);
    const uint8_t *cipher=htls_reader_bytes(&reader,cipher_length);
    if(!reader.flags.ok || (cipher==NULL) || (cipher_length==0))
    {
        htls_set_error(context,HTLS_ERROR_DECODE);
        return false;
    }
    uint8_t fallback_premaster[48];
    htls_random(context,fallback_premaster,sizeof(fallback_premaster));
    context->premaster_length=48;
    bool decrypt_ok=false;
    if(context->htls_tls_config.hsm_key!=NULL)
    {
        hhsm_error_t hsm_error=HHSM_OK;
        decrypt_ok=htls_hsm_rsa_decrypt_premaster(context,cipher,cipher_length,context->premaster_secret,&hsm_error);
        if(!decrypt_ok && (hsm_error!=HHSM_ERR_AUTHENTICATION))
        {
            htls_secure_zero(fallback_premaster,sizeof(fallback_premaster));
            return false;
        }
    }
    else
    {
        decrypt_ok=htls_rsa_decrypt_premaster_config(&context->htls_tls_config,cipher,cipher_length,context->premaster_secret);
    }
    if(!decrypt_ok
            || ((context->client_hello_version!=0)
                && ((context->premaster_secret[0]!=(uint8_t)(context->client_hello_version>>8))
                    || (context->premaster_secret[1]!=(uint8_t)context->client_hello_version))))
    {
        memcpy(context->premaster_secret,fallback_premaster,sizeof(fallback_premaster));
    }
    htls_secure_zero(fallback_premaster,sizeof(fallback_premaster));
    return true;
}

static bool htls_finished_verify_data(htls_context_t *context,const char *label,uint8_t *verify_data,size_t verify_data_length)
{
    uint8_t hash[48];
    size_t hash_length=0;
    if(context->negotiated_version<=HTLS_VERSION_TLS11)
    {
        uint8_t md5_sha1[36];
        if(!htls_transcript_hash_md5_sha1(context,md5_sha1))
        {
            return false;
        }
        return htls_prf(context->prf_hash,context->master_secret,sizeof(context->master_secret),label,md5_sha1,sizeof(md5_sha1),NULL,0,verify_data,verify_data_length);
    }
    if(!htls_transcript_hash(context,hash,&hash_length))
    {
        return false;
    }
    return htls_prf(context->prf_hash,context->master_secret,sizeof(context->master_secret),label,hash,hash_length,NULL,0,verify_data,verify_data_length);
}

static bool htls_client_store_new_session_ticket(htls_context_t *context,const uint8_t *body,size_t body_length)
{
    if((context->ticket_state==NULL) || (body==NULL) || (body_length<6))
    {
        return false;
    }
    uint16_t ticket_length=(uint16_t)(((uint16_t)body[4]<<8)|body[5]);
    if(((size_t)6+ticket_length>body_length) || (ticket_length>sizeof(context->ticket_state->htls_tls_ticket)))
    {
        return false;
    }
    if(ticket_length>0)
    {
        memcpy(context->ticket_state->htls_tls_ticket,body+6,ticket_length);
    }
    context->ticket_state->htls_tls_length=ticket_length;
    context->ticket_state->flags.nst_received=true;
    htls_ops_emit_ticket_received(context);
    return true;
}

static void htls_tls13_clear_for_tls12_server_hello(htls_context_t *context)
{
    context->flags.tls13=false;
    context->flags.tls13_psk_selected=false;
    context->flags.tls13_psk_ke=false;
    context->tls13_psk_source=HTLS_TLS13_PSK_SOURCE_NONE;
}

#if HTLS_ENABLE_INTERNAL_TEST_API
bool htls_internal_test_hrr_tls12_clear(htls_context_t *context)
{
    if(context==NULL)
    {
        return false;
    }
    context->flags.tls13=true;
    context->flags.tls13_hrr_received=true;
    htls_tls13_clear_for_tls12_server_hello(context);
    return !context->flags.tls13;
}
#endif



/* ===== RFC 9849 ECH：ClientHello outer/inner 与 accept confirmation ===== */

static bool htls_ech_ch_extents_impl(const uint8_t *body,size_t length,size_t *length_offset,
                                     size_t *extensions_start,size_t *body_length)
{
    if((body==NULL) || (length_offset==NULL) || (extensions_start==NULL) || (body_length==NULL) || (length<34))
    {
        return false;
    }
    size_t offset=34; /* legacy_version(2) + random(32) */
    uint8_t session_id_length=body[offset++];
    if((offset+session_id_length)>length)
    {
        return false;
    }
    offset+=session_id_length;
    if((offset+2)>length)
    {
        return false;
    }
    uint16_t cipher_suites_length=(uint16_t)(((uint16_t)body[offset]<<8)|body[offset+1]);
    offset+=2;
    if((offset+cipher_suites_length)>length)
    {
        return false;
    }
    offset+=cipher_suites_length;
    if(offset>=length)
    {
        return false;
    }
    uint8_t compression_length=body[offset++];
    if((offset+compression_length)>length)
    {
        return false;
    }
    offset+=compression_length;
    if((offset+2)>length)
    {
        return false;
    }
    uint16_t extensions_length=(uint16_t)(((uint16_t)body[offset]<<8)|body[offset+1]);
    if(((size_t)extensions_length>(length-offset-2)))
    {
        return false;
    }
    *length_offset=offset;
    *extensions_start=offset+2;
    *body_length=offset+2+(size_t)extensions_length;
    return true;
}

static bool htls_ech_ch_extents(const uint8_t *body,size_t length,size_t *length_offset,size_t *extensions_start)
{
    size_t body_length=0;
    if(!htls_ech_ch_extents_impl(body,length,length_offset,extensions_start,&body_length))
    {
        return false;
    }
    return body_length==length;
}

static bool htls_ech_find_extension(const uint8_t *body,size_t length,uint16_t type,
                                    const uint8_t **data,size_t *data_length,size_t *data_offset)
{
    size_t length_offset=0;
    size_t start=0;
    if(!htls_ech_ch_extents(body,length,&length_offset,&start))
    {
        return false;
    }
    size_t offset=start;
    while((offset+4)<=length)
    {
        uint16_t current_type=(uint16_t)(((uint16_t)body[offset]<<8)|body[offset+1]);
        uint16_t current_length=(uint16_t)(((uint16_t)body[offset+2]<<8)|body[offset+3]);
        if((offset+4+current_length)>length)
        {
            return false;
        }
        if(current_type==type)
        {
            if(data!=NULL) *data=body+offset+4;
            if(data_length!=NULL) *data_length=current_length;
            if(data_offset!=NULL) *data_offset=offset+4;
            return true;
        }
        offset+=4+current_length;
    }
    return false;
}

static bool htls_ech_rebuild_body(const uint8_t *body,size_t length,size_t length_offset,
                                  const uint8_t *extensions,size_t extensions_length,
                                  uint8_t *output,size_t capacity,size_t *output_length)
{
    if((body==NULL) || (extensions==NULL) || (output==NULL) || (output_length==NULL)
            || (length_offset>length) || (extensions_length>0xFFFF))
    {
        return false;
    }
    size_t total=length_offset+2+extensions_length;
    if((total>capacity) || (total<(length_offset+2)))
    {
        return false;
    }
    memcpy(output,body,length_offset);
    output[length_offset]=(uint8_t)(extensions_length>>8);
    output[length_offset+1]=(uint8_t)extensions_length;
    memcpy(output+length_offset+2,extensions,extensions_length);
    *output_length=total;
    return true;
}

static bool htls_ech_rebuild_body_with_session_id(const uint8_t *body,size_t length,size_t length_offset,
                                                  const uint8_t *session_id,uint8_t session_id_length,
                                                  const uint8_t *extensions,size_t extensions_length,
                                                  uint8_t *output,size_t capacity,size_t *output_length)
{
    if((body==NULL) || (output==NULL) || (output_length==NULL)
            || (length<35) || (length_offset>length) || (extensions_length>0xFFFF)
            || (session_id_length>32) || ((session_id_length>0) && (session_id==NULL)))
    {
        return false;
    }
    uint8_t inner_session_id_length=body[34];
    size_t tail_start=35+(size_t)inner_session_id_length;
    if((tail_start>length_offset) || (tail_start>length))
    {
        return false;
    }
    size_t tail_length=length_offset-tail_start;
    size_t total=35+(size_t)session_id_length+tail_length+2+extensions_length;
    if((total>capacity) || (total<(35+(size_t)session_id_length)))
    {
        return false;
    }
    memcpy(output,body,34);
    output[34]=session_id_length;
    if(session_id_length>0)
    {
        memcpy(output+35,session_id,session_id_length);
    }
    size_t output_offset=35+(size_t)session_id_length;
    if(tail_length>0)
    {
        memcpy(output+output_offset,body+tail_start,tail_length);
        output_offset+=tail_length;
    }
    output[output_offset]=(uint8_t)(extensions_length>>8);
    output[output_offset+1]=(uint8_t)extensions_length;
    output_offset+=2;
    if(extensions_length>0)
    {
        memcpy(output+output_offset,extensions,extensions_length);
        output_offset+=extensions_length;
    }
    *output_length=output_offset;
    return true;
}

static bool htls_ech_compress_inner(htls_context_t *context,const uint8_t *inner,size_t inner_length,
                                    uint8_t *compressed,size_t capacity,size_t *compressed_length)
{
    (void)context;
    size_t length_offset=0;
    size_t start=0;
    if(!htls_ech_ch_extents(inner,inner_length,&length_offset,&start))
    {
        return false;
    }
    static const uint16_t candidates[]={HTLS_EXTENSION_SUPPORTED_VERSIONS,HTLS_EXTENSION_KEY_SHARE,
                                        HTLS_EXTENSION_SIGNATURE_ALGORITHMS,HTLS_EXTENSION_SUPPORTED_GROUPS};
    uint16_t compressed_type=0;
    for(size_t i=0; (i<sizeof(candidates)/sizeof(candidates[0])) && (compressed_type==0); i++)
    {
        const uint8_t *data=NULL;
        size_t data_length=0;
        if(htls_ech_find_extension(inner,inner_length,candidates[i],&data,&data_length,NULL))
        {
            compressed_type=candidates[i];
        }
    }
    if(compressed_type==0)
    {
        return false;
    }
    uint8_t *extensions=(uint8_t *)hmalloc(HTLS_MAX_HANDSHAKE);
    if(extensions==NULL)
    {
        return false;
    }
    size_t extensions_length=0;
    size_t offset=start;
    bool inserted=false;
    while((offset+4)<=inner_length)
    {
        uint16_t type=(uint16_t)(((uint16_t)inner[offset]<<8)|inner[offset+1]);
        uint16_t type_length=(uint16_t)(((uint16_t)inner[offset+2]<<8)|inner[offset+3]);
        if((offset+4+type_length)>inner_length)
        {
            hfree(extensions);
            return false;
        }
        if(type==compressed_type)
        {
            if(!inserted)
            {
                /* ech_outer_extensions: type(0xfd00) + 2字节类型列表 */
                extensions[extensions_length++]=HTLS_EXTENSION_ECH_OUTER_EXTENSIONS>>8;
                extensions[extensions_length++]=HTLS_EXTENSION_ECH_OUTER_EXTENSIONS&0xFF;
                extensions[extensions_length++]=0;
                extensions[extensions_length++]=2;
                extensions[extensions_length++]=(uint8_t)(compressed_type>>8);
                extensions[extensions_length++]=(uint8_t)compressed_type;
                inserted=true;
            }
        }
        else
        {
            memcpy(extensions+extensions_length,inner+offset,4+type_length);
            extensions_length+=4+type_length;
        }
        offset+=4+type_length;
    }
    if(!inserted)
    {
        hfree(extensions);
        return false;
    }
    bool ok=htls_ech_rebuild_body_with_session_id(inner,inner_length,length_offset,NULL,0,
                                                  extensions,extensions_length,
                                                  compressed,capacity,compressed_length);
    hfree(extensions);
    return ok;
}

static bool htls_ech_confirmation(htls_context_t *context,const uint8_t *transcript_hash,size_t transcript_hash_length,uint8_t output[8])
{
    size_t hash_length=htls_hash_length(context->prf_hash);
    if((hash_length==0) || (hash_length>HTLS_MAX_HASH_LENGTH) || (transcript_hash_length!=hash_length))
    {
        return false;
    }
    uint8_t salt[HTLS_MAX_HASH_LENGTH];
    memset(salt,0,sizeof(salt));
    uint8_t secret[HTLS_MAX_HASH_LENGTH];
    if(!htls_hkdf_extract(context->prf_hash,salt,hash_length,context->client_random,32,secret))
    {
        return false;
    }
    bool ok=htls_hkdf_expand_label(context->flags.dtls13,context->prf_hash,secret,hash_length,
                                   "ech accept confirmation",transcript_hash,transcript_hash_length,output,8);
    htls_secure_zero(secret,sizeof(secret));
    return ok;
}

typedef struct
{
    hsha2_sha256_context_t sha256;
    hsha2_sha384_context_t sha384;
    hsha2_sha512_context_t sha512;
    hmd5_context_t md5;
    hsha1_context_t sha1;
    hsm3_context_t sm3;
    hstreebog256_context_t gost;
    size_t transcript_length;
    bool overflow;
}   htls_ech_transcript_snapshot_t;

static void htls_ech_transcript_snapshot(const htls_context_t *context,htls_ech_transcript_snapshot_t *snapshot)
{
    snapshot->sha256=context->transcript_sha256;
    snapshot->sha384=context->transcript_sha384;
    snapshot->sha512=context->transcript_sha512;
    snapshot->md5=context->transcript_md5;
    snapshot->sha1=context->transcript_sha1;
    snapshot->sm3=context->transcript_sm3;
    snapshot->gost=context->transcript_gost;
    snapshot->transcript_length=context->transcript_length;
    snapshot->overflow=context->flags.transcript_overflow;
}

static void htls_ech_transcript_restore(htls_context_t *context,const htls_ech_transcript_snapshot_t *snapshot)
{
    context->transcript_sha256=snapshot->sha256;
    context->transcript_sha384=snapshot->sha384;
    context->transcript_sha512=snapshot->sha512;
    context->transcript_md5=snapshot->md5;
    context->transcript_sha1=snapshot->sha1;
    context->transcript_sm3=snapshot->sm3;
    context->transcript_gost=snapshot->gost;
    context->transcript_length=snapshot->transcript_length;
    context->flags.transcript_overflow=snapshot->overflow;
}

#if HTLS_ENABLE_INTERNAL_TEST_API
bool htls_internal_test_ech_transcript_snapshot_roundtrip(htls_context_t *context)
{
    if(context==NULL)
    {
        return false;
    }
    uint8_t before[HTLS_MAX_HASH_LENGTH];
    size_t before_length=0;
    if(!htls_transcript_hash(context,before,&before_length))
    {
        return false;
    }
    htls_ech_transcript_snapshot_t snapshot;
    htls_ech_transcript_snapshot(context,&snapshot);
    static const uint8_t extra[4]={HTLS_HANDSHAKE_FINISHED,0,0,0};
    bool updated=htls_transcript_update(context,extra,sizeof(extra));
    if(updated)
    {
        htls_ech_transcript_restore(context,&snapshot);
    }
    htls_secure_zero(&snapshot,sizeof(snapshot));
    if(!updated)
    {
        return false;
    }
    uint8_t after[HTLS_MAX_HASH_LENGTH];
    size_t after_length=0;
    if(!htls_transcript_hash(context,after,&after_length))
    {
        return false;
    }
    return (before_length==after_length) && (before_length>0)
           && (memcmp(before,after,before_length)==0);
}
#endif

typedef struct
{
    uint16_t group;
    uint8_t client_public[HTLS_HYBRID_MAX_CLIENT_SHARE_BYTES];
    uint8_t secret_key[HTLS_HYBRID_MAX_SECRET_KEY_BYTES];
}   htls_ech_hybrid_keys_t;

static htls_tls13_hybrid_state_t *htls_ech_hybrid_state(htls_context_t *context)
{
    if((context==NULL) || (context->tls13_state==NULL))
    {
        return NULL;
    }
    return context->tls13_state->hybrid_state;
}

static bool htls_ech_hybrid_keys_save(htls_context_t *context,htls_ech_hybrid_keys_t *keys)
{
    htls_tls13_hybrid_state_t *state=htls_ech_hybrid_state(context);
    if((state==NULL) || (keys==NULL))
    {
        return false;
    }
    keys->group=state->group;
    memcpy(keys->client_public,state->client_public,sizeof(keys->client_public));
    memcpy(keys->secret_key,state->secret_key,sizeof(keys->secret_key));
    return true;
}

static bool htls_ech_hybrid_keys_restore(htls_context_t *context,const htls_ech_hybrid_keys_t *keys)
{
    htls_tls13_hybrid_state_t *state=htls_ech_hybrid_state(context);
    if((state==NULL) || (keys==NULL))
    {
        return false;
    }
    state->group=keys->group;
    memcpy(state->client_public,keys->client_public,sizeof(state->client_public));
    memcpy(state->secret_key,keys->secret_key,sizeof(state->secret_key));
    return true;
}

static void htls_ech_hybrid_keys_clear(htls_ech_hybrid_keys_t *keys)
{
    if(keys!=NULL)
    {
        htls_secure_zero(keys,sizeof(*keys));
    }
}

typedef struct
{
    bool valid;
    htls_dh_state_t state;
}   htls_ech_ffdhe_keys_t;

static bool htls_ech_ffdhe_keys_save(htls_context_t *context,htls_ech_ffdhe_keys_t *keys)
{
    if((context==NULL) || (context->dh_state==NULL) || (keys==NULL))
    {
        return false;
    }
    keys->state=*context->dh_state;
    keys->valid=true;
    return true;
}

static bool htls_ech_ffdhe_keys_restore(htls_context_t *context,const htls_ech_ffdhe_keys_t *keys)
{
    if((context==NULL) || (context->dh_state==NULL) || (keys==NULL) || !keys->valid)
    {
        return false;
    }
    *context->dh_state=keys->state;
    return true;
}

static void htls_ech_ffdhe_keys_clear(htls_ech_ffdhe_keys_t *keys)
{
    if(keys!=NULL)
    {
        htls_secure_zero(keys,sizeof(*keys));
    }
}

static bool htls_ech_hybrid_fallback(htls_context_t *context,htls_ech_hybrid_keys_t *keys)
{
    htls_tls13_hybrid_state_t *state=htls_ech_hybrid_state(context);
    if((state==NULL) || (keys==NULL))
    {
        htls_set_error(context,HTLS_ERROR_PROTOCOL);
        return false;
    }
    /* ServerHello已按inner解析，保留server_share，仅恢复outer客户端密钥。 */
    uint8_t server_share[HTLS_HYBRID_MAX_SERVER_SHARE_BYTES];
    size_t server_share_length=state->server_share_length;
    if(server_share_length>sizeof(server_share))
    {
        htls_set_error(context,HTLS_ERROR_PROTOCOL);
        return false;
    }
    memcpy(server_share,state->server_share,server_share_length);
    if(!htls_ech_hybrid_keys_restore(context,keys))
    {
        return false;
    }
    memcpy(state->server_share,server_share,server_share_length);
    state->server_share_length=server_share_length;
    htls_secure_zero(server_share,sizeof(server_share));
    htls_ech_hybrid_keys_clear(keys);
    return true;
}

typedef struct
{
    htls_ech_transcript_snapshot_t pre_ch;
    uint8_t *outer_ch;
    size_t outer_ch_length;
    uint8_t *retry_configs;
    size_t retry_configs_length;
    uint16_t outer_key_share_groups[5];
    uint8_t outer_key_share_private[5][66];
    size_t outer_key_share_private_lengths[5];
    uint8_t outer_key_share_public[5][133];
    size_t outer_key_share_public_lengths[5];
    size_t outer_key_share_count;
    htls_ech_hybrid_keys_t *outer_hybrid;
    htls_ech_ffdhe_keys_t *outer_ffdhe;
    /* HRR + ECH：跨第一/第二ClientHello保留HPKE上下文与参数。 */
    hhpke_context_ex_t hpke;
    bool hpke_ready;
    bool hpke_is_sender;
    uint16_t hpke_kdf_id;
    uint16_t hpke_aead_id;
    uint8_t hpke_config_id;
    uint8_t inner_random[32];
    uint8_t outer_random[32];
    uint8_t outer_session_id[32];
    uint8_t outer_session_id_length;
    bool hrr_accepted;
}   htls_ech_handshake_state_t;

static htls_ech_handshake_state_t *htls_ech_state_get(htls_context_t *context,bool create)
{
    if((context==NULL) || (context->tls13_state==NULL))
    {
        return NULL;
    }
    htls_ech_handshake_state_t *state=(htls_ech_handshake_state_t *)context->tls13_state->ech_state;
    if((state==NULL) && create)
    {
        state=(htls_ech_handshake_state_t *)hmalloc(sizeof(*state));
        if(state!=NULL)
        {
            memset(state,0,sizeof(*state));
            context->tls13_state->ech_state=state;
        }
    }
    return state;
}

/* ECH结果未定时，ServerHello/HRR可能回显inner或outer的session_id。 */
static bool htls_ech_session_id_matches(const htls_context_t *context,const uint8_t *session_id,uint8_t session_id_length)
{
    if((session_id_length==context->session_id_length)
            && ((session_id_length==0) || ((session_id!=NULL) && (memcmp(session_id,context->session_id,session_id_length)==0))))
    {
        return true;
    }
    if((context->tls13_state!=NULL) && context->tls13_state->ech_offered
            && !context->tls13_state->ech_rejected && !context->tls13_state->ech_accepted)
    {
        const htls_ech_handshake_state_t *state=(const htls_ech_handshake_state_t *)context->tls13_state->ech_state;
        if((state!=NULL) && (session_id_length==state->outer_session_id_length)
                && ((session_id_length==0) || ((session_id!=NULL) && (memcmp(session_id,state->outer_session_id,session_id_length)==0))))
        {
            return true;
        }
    }
    return false;
}

void htls_ech_context_cleanup(htls_context_t *context)
{
    if((context==NULL) || (context->tls13_state==NULL))
    {
        return;
    }
    htls_ech_handshake_state_t *state=(htls_ech_handshake_state_t *)context->tls13_state->ech_state;
    if(state==NULL)
    {
        return;
    }
    if(state->outer_ch!=NULL)
    {
        htls_secure_zero(state->outer_ch,state->outer_ch_length);
        hfree(state->outer_ch);
    }
    if(state->retry_configs!=NULL)
    {
        htls_secure_zero(state->retry_configs,state->retry_configs_length);
        hfree(state->retry_configs);
    }
    if(state->hpke_ready)
    {
        hhpke_cleanup_ex(&state->hpke);
    }
    if(state->outer_hybrid!=NULL)
    {
        htls_ech_hybrid_keys_clear(state->outer_hybrid);
        hfree(state->outer_hybrid);
        state->outer_hybrid=NULL;
    }
    if(state->outer_ffdhe!=NULL)
    {
        htls_ech_ffdhe_keys_clear(state->outer_ffdhe);
        hfree(state->outer_ffdhe);
        state->outer_ffdhe=NULL;
    }
    htls_secure_zero(state,sizeof(*state));
    hfree(state);
    context->tls13_state->ech_state=NULL;
}

static bool h_htls_ech_get_retry_configs(const htls_context_t *context,const uint8_t **retry_configs,size_t *retry_configs_length)
{
    if((context==NULL) || (context->tls13_state==NULL) || (retry_configs==NULL) || (retry_configs_length==NULL))
    {
        return false;
    }
    const htls_ech_handshake_state_t *state=(const htls_ech_handshake_state_t *)context->tls13_state->ech_state;
    if((state==NULL) || (state->retry_configs==NULL) || (state->retry_configs_length==0))
    {
        return false;
    }
    *retry_configs=state->retry_configs;
    *retry_configs_length=state->retry_configs_length;
    return true;
}

/* ECH被拒切换到outer握手后，后续keylog与导出使用outer ClientHello random。 */
static void htls_ech_client_switch_outer_random(htls_context_t *context)
{
    if(context==NULL)
    {
        return;
    }
    htls_ech_handshake_state_t *ech_state=htls_ech_state_get(context,false);
    if(ech_state!=NULL)
    {
        memcpy(context->client_random,ech_state->outer_random,sizeof(context->client_random));
    }
}

/* ECH被拒后切换到outer：丢弃inner PSK与0-RTT早期密钥，后续以1-RTT重发。 */
static void htls_ech_client_discard_early_state(htls_context_t *context)
{
    if((context==NULL) || (context->tls13_state==NULL))
    {
        return;
    }
    htls_tls13_state_t *state=context->tls13_state;
    context->flags.tls13_psk_selected=false;
    context->flags.tls13_psk_ke=false;
    context->flags.tls13_psk_ke_offered=false;
    context->flags.tls13_psk_offered=false;
    context->tls13_psk_source=HTLS_TLS13_PSK_SOURCE_NONE;
    context->flags.tls13_early_data_offered=false;
    context->flags.tls13_early_data_accepted=false;
    context->flags.tls13_early_data_sent=false;
    if(state->psk_state!=NULL)
    {
        htls_secure_zero(state->psk_state->psk,sizeof(state->psk_state->psk));
        state->psk_state->psk_length=0;
    }
    htls_secure_zero(state->early_secret,sizeof(state->early_secret));
    htls_secure_zero(state->early_traffic_secret,sizeof(state->early_traffic_secret));
    htls_secure_zero(state->early_key,sizeof(state->early_key));
    htls_secure_zero(state->early_sn_key,sizeof(state->early_sn_key));
    htls_secure_zero(state->early_write_iv,sizeof(state->early_write_iv));
    htls_secure_zero(state->early_read_iv,sizeof(state->early_read_iv));
    htls_secure_zero(&state->early_protection,sizeof(state->early_protection));
    state->early_key_length=0;
    state->early_write_sequence=0;
    state->early_read_sequence=0;
    state->early_flags.initialized=false;
    state->secret_flags.early_ready=false;
}

static htls_result_t htls_ech_client_send_hello(htls_context_t *context,bool second,bool transcript_inner)
{
    const htls_ech_client_config_t *ech=(const htls_ech_client_config_t *)context->htls_tls_config.ech_config;
    if((ech==NULL) || (ech->count==0) || (context->tls13_state==NULL))
    {
        htls_set_error(context,HTLS_ERROR_INVALID_ARGUMENT);
        return HTLS_ERROR;
    }
    const htls_ech_config_t *config=&ech->configs[0];
    if((config->raw_length==0) || (config->public_name_length==0))
    {
        htls_set_error(context,HTLS_ERROR_DECODE);
        return HTLS_ERROR;
    }
    bool hybrid_kem=context->htls_tls_config.flags.hybrid_kem;
    htls_ech_handshake_state_t *ech_state=htls_ech_state_get(context,true);
    if(ech_state==NULL)
    {
        htls_set_error(context,HTLS_ERROR_INTERNAL);
        return HTLS_ERROR;
    }
    if(second)
    {
        if(!ech_state->hpke_ready || !ech_state->hpke_is_sender)
        {
            htls_set_error(context,HTLS_ERROR_INVALID_STATE);
            return HTLS_ERROR;
        }
    }
    else
    {
        htls_ech_transcript_snapshot(context,&ech_state->pre_ch);
    }
    const char *saved_server_name=context->htls_tls_config.server_name;
    uint8_t saved_session_id_length=context->session_id_length;
    bool saved_resume=context->flags.tls13_resume_requested;
    bool saved_ticket=context->flags.ticket_requested;
    bool saved_early=context->htls_tls_config.flags.early_data;
    const uint8_t *saved_config_psk=context->htls_tls_config.psk;
    size_t saved_config_psk_length=context->htls_tls_config.psk_length;
    const htls_psk_entry_t *saved_config_psk_entries=context->htls_tls_config.psk_entries;
    size_t saved_config_psk_entry_count=context->htls_tls_config.psk_entry_count;
    uint8_t inner_psk[sizeof(context->tls13_psk)];
    size_t inner_psk_length=0;
    bool inner_psk_ke_offered=false;
    bool inner_psk_offered=false;
    uint8_t inner_psk_source=HTLS_TLS13_PSK_SOURCE_NONE;
    bool inner_early_data_offered=false;
    memset(inner_psk,0,sizeof(inner_psk));
    htls_result_t result=HTLS_ERROR;
    size_t work_size=HTLS_MAX_HANDSHAKE*5+128;
    if(hybrid_kem)
    {
        work_size+=sizeof(htls_ech_hybrid_keys_t);
    }
    uint8_t *work=(uint8_t *)hmalloc(work_size);
    uint8_t *compressed=(work!=NULL)?work:NULL;
    uint8_t *extensions=(work!=NULL)?(work+HTLS_MAX_HANDSHAKE):NULL;
    uint8_t *outer_body=(work!=NULL)?(work+HTLS_MAX_HANDSHAKE*2):NULL;
    uint8_t *sealed=(work!=NULL)?(work+HTLS_MAX_HANDSHAKE*3):NULL;
    htls_ech_hybrid_keys_t *inner_hybrid=NULL;
    if((work!=NULL) && hybrid_kem)
    {
        inner_hybrid=(htls_ech_hybrid_keys_t *)(work+HTLS_MAX_HANDSHAKE*5+128);
    }
    if(work==NULL)
    {
        goto done;
    }
    /* inner ClientHello */
    uint8_t *inner=context->handshake_buffer;
    size_t inner_length=0;
    context->htls_tls_config.server_name=saved_server_name;
    context->flags.tls13_ech_inner_build=true;
    bool inner_built=htls_build_client_hello(context,inner,context->handshake_capacity,&inner_length);
    context->flags.tls13_ech_inner_build=false;
    if(!inner_built)
    {
        goto done;
    }
    uint16_t inner_offered[HTLS_MAX_OFFERED_EXTENSIONS];
    size_t inner_offered_count=context->offered_extension_count;
    if(inner_offered_count>HTLS_MAX_OFFERED_EXTENSIONS)
    {
        inner_offered_count=HTLS_MAX_OFFERED_EXTENSIONS;
    }
    memcpy(inner_offered,context->offered_extensions,inner_offered_count*sizeof(uint16_t));
    /* inner的真实PSK/early_data状态不能泄漏到outer，构建outer后按需恢复。 */
    if((context->tls13_state!=NULL) && (context->tls13_state->psk_state!=NULL))
    {
        inner_psk_length=context->tls13_psk_length;
        if(inner_psk_length>sizeof(inner_psk))
        {
            inner_psk_length=sizeof(inner_psk);
        }
        if(inner_psk_length>0)
        {
            memcpy(inner_psk,context->tls13_psk,inner_psk_length);
        }
    }
    inner_psk_ke_offered=context->flags.tls13_psk_ke_offered;
    inner_psk_offered=context->flags.tls13_psk_offered;
    inner_psk_source=context->tls13_psk_source;
    inner_early_data_offered=context->flags.tls13_early_data_offered;
    size_t compressed_length=0;
    if(!htls_ech_compress_inner(context,inner,inner_length,compressed,HTLS_MAX_HANDSHAKE,&compressed_length))
    {
        goto done;
    }
    {
        uint8_t padding_mode=0;
#if HTLS_ENABLE_INTERNAL_TEST_API
        padding_mode=htls_ech_padding_mode_flag;
#endif
        if(padding_mode!=0)
        {
            const size_t padding_length=32;
            if((compressed_length+padding_length)>HTLS_MAX_HANDSHAKE)
            {
                goto done;
            }
            memset(compressed+compressed_length,(padding_mode==1)?0:0xAA,padding_length);
            compressed_length+=padding_length;
        }
    }
    /* 保存inner的key_share；outer构建会重新生成，必须恢复以匹配inner transcript/密钥。 */
    uint16_t saved_key_share_groups[5];
    uint8_t saved_key_share_private[5][66];
    size_t saved_key_share_private_lengths[5];
    uint8_t saved_key_share_public[5][133];
    size_t saved_key_share_public_lengths[5];
    size_t saved_key_share_count=context->tls13_state->key_share_count;
    if(saved_key_share_count>5)
    {
        saved_key_share_count=5;
    }
    memcpy(saved_key_share_groups,context->tls13_state->key_share_groups,sizeof(saved_key_share_groups));
    memcpy(saved_key_share_private,context->tls13_state->key_share_private,sizeof(saved_key_share_private));
    memcpy(saved_key_share_private_lengths,context->tls13_state->key_share_private_lengths,sizeof(saved_key_share_private_lengths));
    memcpy(saved_key_share_public,context->tls13_state->key_share_public,sizeof(saved_key_share_public));
    memcpy(saved_key_share_public_lengths,context->tls13_state->key_share_public_lengths,sizeof(saved_key_share_public_lengths));
    if(hybrid_kem && !htls_ech_hybrid_keys_save(context,inner_hybrid))
    {
        goto done;
    }
    htls_ech_ffdhe_keys_t inner_ffdhe;
    memset(&inner_ffdhe,0,sizeof(inner_ffdhe));
    if(context->htls_tls_config.flags.tls13_ffdhe && (context->dh_state!=NULL))
    {
        if(!htls_ech_ffdhe_keys_save(context,&inner_ffdhe))
        {
            goto done;
        }
    }
    /* outer ClientHello（SNI=public_name）：不携带真实PSK/early_data，legacy_session_id按RFC复制。 */
    context->htls_tls_config.server_name=config->public_name;
    if(saved_session_id_length>32)
    {
        goto done;
    }
    memset(ech_state->outer_session_id,0,sizeof(ech_state->outer_session_id));
    ech_state->outer_session_id_length=saved_session_id_length;
    context->session_id_length=saved_session_id_length;
    if(saved_session_id_length>0)
    {
        memcpy(ech_state->outer_session_id,context->session_id,saved_session_id_length);
    }
    context->flags.tls13_resume_requested=false;
    context->flags.ticket_requested=false;
    context->htls_tls_config.flags.early_data=false;
    context->htls_tls_config.psk=NULL;
    context->htls_tls_config.psk_length=0;
    context->htls_tls_config.psk_entries=NULL;
    context->htls_tls_config.psk_entry_count=0;
    uint8_t *outer=context->message_buffer+4;
    size_t outer_length=0;
    if(!htls_build_client_hello(context,outer,context->message_capacity-4,&outer_length))
    {
        goto done;
    }
    for(size_t i=0; i<inner_offered_count; i++)
    {
        if(!htls_offered_extension_add(context,inner_offered[i]))
        {
            goto done;
        }
    }
    if(!htls_offered_extension_add(context,HTLS_EXTENSION_ENCRYPTED_CLIENT_HELLO))
    {
        goto done;
    }
    if(transcript_inner)
    {
        if((context->tls13_state!=NULL) && (context->tls13_state->psk_state!=NULL))
        {
            context->tls13_psk_length=inner_psk_length;
            if(inner_psk_length>0)
            {
                memcpy(context->tls13_psk,inner_psk,inner_psk_length);
            }
        }
        context->flags.tls13_psk_ke_offered=inner_psk_ke_offered;
        context->flags.tls13_psk_offered=inner_psk_offered;
        context->tls13_psk_source=inner_psk_source;
        context->flags.tls13_early_data_offered=inner_early_data_offered;
    }
    else
    {
        if((context->tls13_state!=NULL) && (context->tls13_state->psk_state!=NULL))
        {
            context->tls13_psk_length=0;
        }
        context->flags.tls13_psk_ke_offered=false;
        context->flags.tls13_psk_offered=false;
        context->tls13_psk_source=HTLS_TLS13_PSK_SOURCE_NONE;
        context->flags.tls13_early_data_offered=false;
        context->flags.tls13_early_data_accepted=false;
    }
    if(!second)
    {
        ech_state->outer_key_share_count=context->tls13_state->key_share_count;
        if(ech_state->outer_key_share_count>5)
        {
            ech_state->outer_key_share_count=5;
        }
        memcpy(ech_state->outer_key_share_groups,context->tls13_state->key_share_groups,sizeof(ech_state->outer_key_share_groups));
        memcpy(ech_state->outer_key_share_private,context->tls13_state->key_share_private,sizeof(ech_state->outer_key_share_private));
        memcpy(ech_state->outer_key_share_private_lengths,context->tls13_state->key_share_private_lengths,sizeof(ech_state->outer_key_share_private_lengths));
        memcpy(ech_state->outer_key_share_public,context->tls13_state->key_share_public,sizeof(ech_state->outer_key_share_public));
        memcpy(ech_state->outer_key_share_public_lengths,context->tls13_state->key_share_public_lengths,sizeof(ech_state->outer_key_share_public_lengths));
        if(hybrid_kem)
        {
            if(ech_state->outer_hybrid==NULL)
            {
                ech_state->outer_hybrid=(htls_ech_hybrid_keys_t *)hmalloc(sizeof(*ech_state->outer_hybrid));
                if(ech_state->outer_hybrid==NULL)
                {
                    htls_set_error(context,HTLS_ERROR_INTERNAL);
                    goto done;
                }
            }
            if(!htls_ech_hybrid_keys_save(context,ech_state->outer_hybrid))
            {
                htls_set_error(context,HTLS_ERROR_INTERNAL);
                goto done;
            }
        }
        if(context->htls_tls_config.flags.tls13_ffdhe && (context->dh_state!=NULL))
        {
            if(ech_state->outer_ffdhe==NULL)
            {
                ech_state->outer_ffdhe=(htls_ech_ffdhe_keys_t *)hmalloc(sizeof(*ech_state->outer_ffdhe));
                if(ech_state->outer_ffdhe==NULL)
                {
                    htls_set_error(context,HTLS_ERROR_INTERNAL);
                    goto done;
                }
                memset(ech_state->outer_ffdhe,0,sizeof(*ech_state->outer_ffdhe));
            }
            if(!htls_ech_ffdhe_keys_save(context,ech_state->outer_ffdhe))
            {
                htls_set_error(context,HTLS_ERROR_INTERNAL);
                goto done;
            }
        }
    }
    if(transcript_inner)
    {
        context->tls13_state->key_share_count=saved_key_share_count;
        memcpy(context->tls13_state->key_share_groups,saved_key_share_groups,sizeof(saved_key_share_groups));
        memcpy(context->tls13_state->key_share_private,saved_key_share_private,sizeof(saved_key_share_private));
        memcpy(context->tls13_state->key_share_private_lengths,saved_key_share_private_lengths,sizeof(saved_key_share_private_lengths));
        memcpy(context->tls13_state->key_share_public,saved_key_share_public,sizeof(saved_key_share_public));
        memcpy(context->tls13_state->key_share_public_lengths,saved_key_share_public_lengths,sizeof(saved_key_share_public_lengths));
        if(hybrid_kem && !htls_ech_hybrid_keys_restore(context,inner_hybrid))
        {
            goto done;
        }
        if(inner_ffdhe.valid && !htls_ech_ffdhe_keys_restore(context,&inner_ffdhe))
        {
            goto done;
        }
    }
    htls_ech_ffdhe_keys_clear(&inner_ffdhe);
    uint8_t outer_random[32];
    htls_random(context,outer_random,sizeof(outer_random));
    memcpy(outer+2,outer_random,sizeof(outer_random));
    memcpy(ech_state->outer_random,outer_random,sizeof(ech_state->outer_random));
    uint16_t kdf_id=ech_state->hpke_kdf_id;
    uint16_t aead_id=ech_state->hpke_aead_id;
    uint8_t config_id=ech_state->hpke_config_id;
    uint8_t enc[HTLS_ECH_PUBLIC_KEY_MAX];
    size_t enc_length=0;
    memset(enc,0,sizeof(enc));
    if(!second)
    {
        if(!htls_ech_hpke_sender_init(&ech_state->hpke,config,NULL,0,enc,sizeof(enc),&enc_length,&kdf_id,&aead_id))
        {
            goto done;
        }
        ech_state->hpke_ready=true;
        ech_state->hpke_is_sender=true;
        ech_state->hpke_kdf_id=kdf_id;
        ech_state->hpke_aead_id=aead_id;
        ech_state->hpke_config_id=config->config_id;
        config_id=config->config_id;
    }
    size_t sealed_length=compressed_length+16;
    if(second)
    {
        enc_length=0;
    }
    size_t ech_header_length=1+4+1+2+enc_length+2;
    size_t ech_payload_length=ech_header_length+sealed_length;
    if((sealed_length>0xFFFF) || (ech_payload_length>0xFFFF)
            || ((4+ech_payload_length)>HTLS_MAX_HANDSHAKE))
    {
        goto done;
    }
    size_t outer_length_offset=0;
    size_t outer_extensions_start=0;
    if(!htls_ech_ch_extents(outer,outer_length,&outer_length_offset,&outer_extensions_start))
    {
        goto done;
    }
    size_t old_extensions_length=outer_length-outer_extensions_start;
    size_t new_extensions_length=old_extensions_length+4+ech_payload_length;
    if((new_extensions_length>0xFFFF) || (new_extensions_length>HTLS_MAX_HANDSHAKE))
    {
        goto done;
    }
    memcpy(extensions,outer+outer_extensions_start,old_extensions_length);
    size_t ext_offset=old_extensions_length;
    extensions[ext_offset++]=(uint8_t)(HTLS_EXTENSION_ENCRYPTED_CLIENT_HELLO>>8);
    extensions[ext_offset++]=(uint8_t)(HTLS_EXTENSION_ENCRYPTED_CLIENT_HELLO&0xFF);
    extensions[ext_offset++]=(uint8_t)(ech_payload_length>>8);
    extensions[ext_offset++]=(uint8_t)ech_payload_length;
    extensions[ext_offset++]=0; /* outer */
    extensions[ext_offset++]=(uint8_t)(kdf_id>>8);
    extensions[ext_offset++]=(uint8_t)kdf_id;
    extensions[ext_offset++]=(uint8_t)(aead_id>>8);
    extensions[ext_offset++]=(uint8_t)aead_id;
    extensions[ext_offset++]=config_id;
    extensions[ext_offset++]=(uint8_t)(enc_length>>8);
    extensions[ext_offset++]=(uint8_t)enc_length;
    if(enc_length>0)
    {
        memcpy(extensions+ext_offset,enc,enc_length);
        ext_offset+=enc_length;
    }
    extensions[ext_offset++]=(uint8_t)(sealed_length>>8);
    extensions[ext_offset++]=(uint8_t)sealed_length;
    memset(extensions+ext_offset,0,sealed_length);
    ext_offset+=sealed_length;
    if(ext_offset!=new_extensions_length)
    {
        goto done;
    }
    size_t outer_body_length=0;
    if(!htls_ech_rebuild_body(outer,outer_length,outer_length_offset,extensions,new_extensions_length,
                              outer_body,HTLS_MAX_HANDSHAKE,&outer_body_length))
    {
        goto done;
    }
    size_t ech_data_offset=outer_body_length-ech_payload_length;
    size_t payload_offset=ech_data_offset+ech_header_length;
    if((payload_offset+sealed_length)>outer_body_length)
    {
        goto done;
    }
    if(!hhpke_seal_ex(&ech_state->hpke,outer_body,outer_body_length,compressed,compressed_length,sealed))
    {
        goto done;
    }
    memcpy(outer_body+payload_offset,sealed,sealed_length);
    uint8_t corrupt_mode=0;
#if HTLS_ENABLE_INTERNAL_TEST_API
    corrupt_mode=second?0:htls_ech_corrupt_mode_flag;
#endif
    if(corrupt_mode==1)
    {
        outer_body[payload_offset]^=0xFF;
    }
    else if(corrupt_mode==2)
    {
        /* config_id不匹配：服务端必须无法选择配置而拒绝。 */
        outer_body[ech_data_offset+3]^=0xFF;
    }
    else if(corrupt_mode==3)
    {
        /* outer冒充inner：服务端必须拒绝。 */
        outer_body[ech_data_offset]=1;
    }
    else if(corrupt_mode==4)
    {
        /* 空payload：payload长度置0，服务端必须拒绝。 */
        outer_body[payload_offset-2]=0;
        outer_body[payload_offset-1]=0;
    }
    if(!second)
    {
        ech_state->outer_ch=(uint8_t *)hmalloc(4+outer_body_length);
        if(ech_state->outer_ch==NULL)
        {
            goto done;
        }
        ech_state->outer_ch[0]=HTLS_HANDSHAKE_CLIENT_HELLO;
        ech_state->outer_ch[1]=(uint8_t)(outer_body_length>>16);
        ech_state->outer_ch[2]=(uint8_t)(outer_body_length>>8);
        ech_state->outer_ch[3]=(uint8_t)outer_body_length;
        memcpy(ech_state->outer_ch+4,outer_body,outer_body_length);
        ech_state->outer_ch_length=4+outer_body_length;
    }
    result=htls_send_handshake_internal(context,HTLS_HANDSHAKE_CLIENT_HELLO,outer_body,outer_body_length,false);
    if(result!=HTLS_ERROR)
    {
        uint8_t header[4];
        header[0]=HTLS_HANDSHAKE_CLIENT_HELLO;
        if(transcript_inner)
        {
            header[1]=(uint8_t)(inner_length>>16);
            header[2]=(uint8_t)(inner_length>>8);
            header[3]=(uint8_t)inner_length;
            if(!htls_transcript_update(context,header,sizeof(header))
                    || !htls_transcript_update(context,inner,inner_length))
            {
                result=HTLS_ERROR;
            }
        }
        else
        {
            header[1]=(uint8_t)(outer_body_length>>16);
            header[2]=(uint8_t)(outer_body_length>>8);
            header[3]=(uint8_t)outer_body_length;
            if(!htls_transcript_update(context,header,sizeof(header))
                    || !htls_transcript_update(context,outer_body,outer_body_length))
            {
                result=HTLS_ERROR;
            }
        }
        if((result!=HTLS_ERROR) && !second)
        {
            context->tls13_state->ech_offered=true;
        }
    }
done:
    context->htls_tls_config.server_name=saved_server_name;
    context->session_id_length=saved_session_id_length;
    context->flags.tls13_resume_requested=saved_resume;
    context->flags.ticket_requested=saved_ticket;
    context->htls_tls_config.flags.early_data=saved_early;
    context->htls_tls_config.psk=saved_config_psk;
    context->htls_tls_config.psk_length=saved_config_psk_length;
    context->htls_tls_config.psk_entries=saved_config_psk_entries;
    context->htls_tls_config.psk_entry_count=saved_config_psk_entry_count;
    htls_secure_zero(inner_psk,sizeof(inner_psk));
    if(work!=NULL)
    {
        htls_secure_zero(work,work_size);
        hfree(work);
    }
    return result;
}

static bool htls_ech_output_has_extension(const uint8_t *extensions,size_t extensions_length,uint16_t type)
{
    size_t offset=0;
    while(offset<extensions_length)
    {
        if((offset+4)>extensions_length)
        {
            return true;
        }
        uint16_t current_type=(uint16_t)(((uint16_t)extensions[offset]<<8)|extensions[offset+1]);
        uint16_t current_length=(uint16_t)(((uint16_t)extensions[offset+2]<<8)|extensions[offset+3]);
        if(((size_t)current_length>(extensions_length-offset-4)))
        {
            return true;
        }
        if(current_type==type)
        {
            return true;
        }
        offset+=4+(size_t)current_length;
    }
    return offset!=extensions_length;
}

static bool htls_ech_expand_inner(htls_context_t *context,const uint8_t *outer,size_t outer_length,
                                  const uint8_t *inner,size_t inner_length,
                                  uint8_t *output,size_t capacity,size_t *output_length)
{
    (void)context;
    if((outer==NULL) || (inner==NULL) || (output==NULL) || (output_length==NULL))
    {
        return false;
    }
    size_t outer_length_offset=0;
    size_t outer_extensions_start=0;
    size_t outer_body_length=0;
    if(!htls_ech_ch_extents_impl(outer,outer_length,&outer_length_offset,&outer_extensions_start,&outer_body_length)
            || (outer_body_length!=outer_length))
    {
        return false;
    }
    (void)outer_length_offset;
    if(outer_length<35)
    {
        return false;
    }
    uint8_t outer_session_id_length=outer[34];
    if((outer_session_id_length>32) || (((size_t)35+(size_t)outer_session_id_length)>outer_length))
    {
        return false;
    }
    size_t outer_scan=outer_extensions_start;
    size_t outer_ech_count=0;
    while(outer_scan<outer_length)
    {
        if((outer_scan+4)>outer_length)
        {
            return false;
        }
        uint16_t outer_type=(uint16_t)(((uint16_t)outer[outer_scan]<<8)|outer[outer_scan+1]);
        uint16_t outer_ext_length=(uint16_t)(((uint16_t)outer[outer_scan+2]<<8)|outer[outer_scan+3]);
        if(((size_t)outer_ext_length>(outer_length-outer_scan-4)))
        {
            return false;
        }
        if(outer_type==HTLS_EXTENSION_ECH_OUTER_EXTENSIONS)
        {
            return false;
        }
        if(outer_type==HTLS_EXTENSION_ENCRYPTED_CLIENT_HELLO)
        {
            outer_ech_count++;
            if(outer_ech_count>1)
            {
                return false;
            }
        }
        outer_scan+=4+(size_t)outer_ext_length;
    }
    if(outer_scan!=outer_length)
    {
        return false;
    }
    size_t length_offset=0;
    size_t start=0;
    size_t inner_body_end=0;
    if(!htls_ech_ch_extents_impl(inner,inner_length,&length_offset,&start,&inner_body_end))
    {
        return false;
    }
    for(size_t i=inner_body_end; i<inner_length; i++)
    {
        if(inner[i]!=0)
        {
            return false;
        }
    }
    size_t inner_ech_count=0;
    size_t inner_outer_extensions_count=0;
    size_t offset=start;
    while(offset<inner_body_end)
    {
        if((offset+4)>inner_body_end)
        {
            return false;
        }
        uint16_t type=(uint16_t)(((uint16_t)inner[offset]<<8)|inner[offset+1]);
        uint16_t type_length=(uint16_t)(((uint16_t)inner[offset+2]<<8)|inner[offset+3]);
        if(((size_t)type_length>(inner_body_end-offset-4)))
        {
            return false;
        }
        if(type==HTLS_EXTENSION_ENCRYPTED_CLIENT_HELLO)
        {
            inner_ech_count++;
            if((type_length!=1) || (inner[offset+4]!=1))
            {
                return false;
            }
        }
        else if(type==HTLS_EXTENSION_ECH_OUTER_EXTENSIONS)
        {
            inner_outer_extensions_count++;
            if((type_length<2) || (type_length>254) || ((type_length%2)!=0))
            {
                return false;
            }
        }
        offset+=4+(size_t)type_length;
    }
    if((offset!=inner_body_end) || (inner_ech_count!=1) || (inner_outer_extensions_count>1))
    {
        return false;
    }
    uint8_t *extensions=(uint8_t *)hmalloc(HTLS_MAX_HANDSHAKE);
    if(extensions==NULL)
    {
        return false;
    }
    size_t extensions_length=0;
    size_t outer_cursor=outer_extensions_start;
    bool ok=true;
    offset=start;
    while(ok && (offset<inner_body_end))
    {
        uint16_t type=(uint16_t)(((uint16_t)inner[offset]<<8)|inner[offset+1]);
        uint16_t type_length=(uint16_t)(((uint16_t)inner[offset+2]<<8)|inner[offset+3]);
        if(((size_t)type_length>(inner_body_end-offset-4)))
        {
            ok=false;
            break;
        }
        if(type==HTLS_EXTENSION_ECH_OUTER_EXTENSIONS)
        {
            uint16_t seen[127];
            size_t seen_count=0;
            for(size_t list_offset=0; ok && (list_offset<type_length); list_offset+=2)
            {
                uint16_t referenced=(uint16_t)(((uint16_t)inner[offset+4+list_offset]<<8)
                                               |inner[offset+5+list_offset]);
                if((referenced==HTLS_EXTENSION_ENCRYPTED_CLIENT_HELLO)
                        || (referenced==HTLS_EXTENSION_ECH_OUTER_EXTENSIONS))
                {
                    ok=false;
                    break;
                }
                for(size_t i=0; i<seen_count; i++)
                {
                    if(seen[i]==referenced)
                    {
                        ok=false;
                        break;
                    }
                }
                if(!ok)
                {
                    break;
                }
                if(seen_count>=(sizeof(seen)/sizeof(seen[0])))
                {
                    ok=false;
                    break;
                }
                seen[seen_count++]=referenced;
                bool found=false;
                const uint8_t *referenced_data=NULL;
                uint16_t referenced_length=0;
                while(outer_cursor<outer_length)
                {
                    if((outer_cursor+4)>outer_length)
                    {
                        ok=false;
                        break;
                    }
                    uint16_t outer_type=(uint16_t)(((uint16_t)outer[outer_cursor]<<8)|outer[outer_cursor+1]);
                    uint16_t outer_ext_length=(uint16_t)(((uint16_t)outer[outer_cursor+2]<<8)|outer[outer_cursor+3]);
                    if(((size_t)outer_ext_length>(outer_length-outer_cursor-4)))
                    {
                        ok=false;
                        break;
                    }
                    if(outer_type==HTLS_EXTENSION_ECH_OUTER_EXTENSIONS)
                    {
                        ok=false;
                        break;
                    }
                    if(outer_type==referenced)
                    {
                        referenced_data=outer+outer_cursor+4;
                        referenced_length=outer_ext_length;
                        found=true;
                        outer_cursor+=4+(size_t)outer_ext_length;
                        break;
                    }
                    outer_cursor+=4+(size_t)outer_ext_length;
                }
                if(!ok || !found)
                {
                    ok=false;
                    break;
                }
                if(htls_ech_output_has_extension(extensions,extensions_length,referenced)
                        || ((extensions_length+4+(size_t)referenced_length)>HTLS_MAX_HANDSHAKE))
                {
                    ok=false;
                    break;
                }
                extensions[extensions_length++]=(uint8_t)(referenced>>8);
                extensions[extensions_length++]=(uint8_t)referenced;
                extensions[extensions_length++]=(uint8_t)(referenced_length>>8);
                extensions[extensions_length++]=(uint8_t)referenced_length;
                memcpy(extensions+extensions_length,referenced_data,referenced_length);
                extensions_length+=referenced_length;
            }
        }
        else
        {
            if(htls_ech_output_has_extension(extensions,extensions_length,type)
                    || ((extensions_length+4+(size_t)type_length)>HTLS_MAX_HANDSHAKE))
            {
                ok=false;
                break;
            }
            memcpy(extensions+extensions_length,inner+offset,4+(size_t)type_length);
            extensions_length+=4+(size_t)type_length;
        }
        offset+=4+(size_t)type_length;
    }
    if(ok && (offset==inner_body_end))
    {
        ok=htls_ech_rebuild_body_with_session_id(inner,inner_length,length_offset,
                                                 (outer_session_id_length>0)?(outer+35):NULL,
                                                 outer_session_id_length,
                                                 extensions,extensions_length,
                                                 output,capacity,output_length);
    }
    else
    {
        ok=false;
    }
    hfree(extensions);
    return ok;
}

static bool htls_ech_payload_length_ok(const htls_context_t *context,uint16_t payload_length,size_t *inner_length)
{
    if((context==NULL) || (inner_length==NULL) || (payload_length<HTLS_ECH_HPKE_TAG_LENGTH))
    {
        return false;
    }
    size_t encoded_length=(size_t)payload_length-(size_t)HTLS_ECH_HPKE_TAG_LENGTH;
    size_t max_length=HTLS_MAX_HANDSHAKE;
    if(context->handshake_capacity>4)
    {
        size_t inner_capacity=context->handshake_capacity-4;
        if(inner_capacity<max_length)
        {
            max_length=inner_capacity;
        }
    }
    if(encoded_length>max_length)
    {
        return false;
    }
    *inner_length=encoded_length;
    return true;
}

static bool htls_ech_server_process_second(htls_context_t *context,const uint8_t *outer,size_t outer_length,
                                           const uint8_t **inner_body,size_t *inner_body_length,bool *fatal)
{
    if(fatal!=NULL)
    {
        *fatal=true;
    }
    htls_ech_handshake_state_t *ech_state=htls_ech_state_get(context,false);
    if((ech_state==NULL) || !ech_state->hpke_ready || ech_state->hpke_is_sender)
    {
        htls_set_error(context,HTLS_ERROR_PROTOCOL);
        return false;
    }
    const uint8_t *ech_data=NULL;
    size_t ech_length=0;
    size_t ech_offset=0;
    if(!htls_ech_find_extension(outer,outer_length,HTLS_EXTENSION_ENCRYPTED_CLIENT_HELLO,&ech_data,&ech_length,&ech_offset))
    {
        /* RFC 9849 7.1.1：第二次ClientHelloOuter必须携带ECH扩展。 */
        htls_set_error(context,HTLS_ERROR_MISSING_EXTENSION);
        return false;
    }
    size_t offset=0;
    if((ech_length<1) || (ech_data[0]!=0))
    {
        htls_set_error(context,HTLS_ERROR_ILLEGAL_PARAMETER);
        return false;
    }
    offset=1;
    if((offset+4+1+2+2)>ech_length)
    {
        htls_set_error(context,HTLS_ERROR_ILLEGAL_PARAMETER);
        return false;
    }
    uint16_t kdf_id=(uint16_t)(((uint16_t)ech_data[offset]<<8)|ech_data[offset+1]);
    offset+=2;
    uint16_t aead_id=(uint16_t)(((uint16_t)ech_data[offset]<<8)|ech_data[offset+1]);
    offset+=2;
    uint8_t config_id=ech_data[offset++];
    uint16_t enc_length=(uint16_t)(((uint16_t)ech_data[offset]<<8)|ech_data[offset+1]);
    offset+=2;
    if((offset+enc_length+2)>ech_length)
    {
        htls_set_error(context,HTLS_ERROR_ILLEGAL_PARAMETER);
        return false;
    }
    const uint8_t *enc=ech_data+offset;
    offset+=enc_length;
    uint16_t payload_length=(uint16_t)(((uint16_t)ech_data[offset]<<8)|ech_data[offset+1]);
    offset+=2;
    if((offset+payload_length)!=ech_length)
    {
        htls_set_error(context,HTLS_ERROR_ILLEGAL_PARAMETER);
        return false;
    }
    if((kdf_id!=ech_state->hpke_kdf_id) || (aead_id!=ech_state->hpke_aead_id)
            || (config_id!=ech_state->hpke_config_id) || (enc_length!=0) || (payload_length==0))
    {
        htls_set_error(context,HTLS_ERROR_ILLEGAL_PARAMETER);
        return false;
    }
    if(payload_length<HTLS_ECH_HPKE_TAG_LENGTH)
    {
        htls_set_error(context,HTLS_ERROR_DECRYPT);
        return false;
    }
    size_t inner_encoded_length=0;
    if(!htls_ech_payload_length_ok(context,payload_length,&inner_encoded_length))
    {
        htls_set_error(context,HTLS_ERROR_ILLEGAL_PARAMETER);
        return false;
    }
    const uint8_t *payload=ech_data+offset;
    uint8_t *aad=(uint8_t *)hmalloc(outer_length+1);
    uint8_t *inner_encoded=(uint8_t *)hmalloc(HTLS_MAX_HANDSHAKE);
    uint8_t *inner_expanded=(uint8_t *)hmalloc(HTLS_MAX_HANDSHAKE);
    bool ok=(aad!=NULL) && (inner_encoded!=NULL) && (inner_expanded!=NULL);
    if(ok)
    {
        memcpy(aad,outer,outer_length);
        memset(aad+ech_offset+offset,0,payload_length);
        ok=hhpke_open_ex(&ech_state->hpke,aad,outer_length,payload,payload_length,inner_encoded);
    }
    if(!ok)
    {
        htls_set_error(context,HTLS_ERROR_DECRYPT);
    }
    size_t inner_expanded_length=0;
    if(ok)
    {
        ok=htls_ech_expand_inner(context,outer,outer_length,inner_encoded,inner_encoded_length,
                                 inner_expanded,HTLS_MAX_HANDSHAKE,&inner_expanded_length);
        if(!ok)
        {
            htls_set_error(context,HTLS_ERROR_ILLEGAL_PARAMETER);
        }
    }
    if(ok)
    {
        if((inner_expanded_length+4)>context->handshake_capacity)
        {
            htls_set_error(context,HTLS_ERROR_INTERNAL);
            ok=false;
        }
        else
        {
            context->handshake_buffer[0]=HTLS_HANDSHAKE_CLIENT_HELLO;
            context->handshake_buffer[1]=(uint8_t)(inner_expanded_length>>16);
            context->handshake_buffer[2]=(uint8_t)(inner_expanded_length>>8);
            context->handshake_buffer[3]=(uint8_t)inner_expanded_length;
            memcpy(context->handshake_buffer+4,inner_expanded,inner_expanded_length);
            *inner_body=context->handshake_buffer+4;
            *inner_body_length=inner_expanded_length;
            context->tls13_state->ech_accepted=true;
            context->tls13_state->ech_offered=true;
            ech_state->hrr_accepted=true;
            if(fatal!=NULL)
            {
                *fatal=false;
            }
        }
    }
    (void)enc;
    if(aad!=NULL)
    {
        htls_secure_zero(aad,outer_length+1);
        hfree(aad);
    }
    if(inner_encoded!=NULL)
    {
        htls_secure_zero(inner_encoded,HTLS_MAX_HANDSHAKE);
        hfree(inner_encoded);
    }
    if(inner_expanded!=NULL)
    {
        htls_secure_zero(inner_expanded,HTLS_MAX_HANDSHAKE);
        hfree(inner_expanded);
    }
    return ok;
}

static bool htls_ech_server_process(htls_context_t *context,const uint8_t *outer,size_t outer_length,
                                    const uint8_t **inner_body,size_t *inner_body_length,bool *fatal)
{
    if(fatal!=NULL)
    {
        *fatal=false;
    }
    const uint8_t *ech_data=NULL;
    size_t ech_length=0;
    size_t ech_offset=0;
    if(!htls_ech_find_extension(outer,outer_length,HTLS_EXTENSION_ENCRYPTED_CLIENT_HELLO,&ech_data,&ech_length,&ech_offset))
    {
        return false;
    }
    if((ech_length<1) || (ech_data[0]!=0))
    {
        if(fatal!=NULL)
        {
            *fatal=true;
        }
        htls_set_error(context,HTLS_ERROR_ILLEGAL_PARAMETER);
        return false;
    }
    const htls_ech_server_config_t *server_config=(const htls_ech_server_config_t *)context->htls_tls_config.ech_config;
    if((server_config==NULL) || (context->tls13_state==NULL) || server_config->reject_all)
    {
        return false;
    }
    htls_ech_handshake_state_t *ech_state=htls_ech_state_get(context,true);
    if(ech_state==NULL)
    {
        if(fatal!=NULL)
        {
            *fatal=true;
        }
        htls_set_error(context,HTLS_ERROR_INTERNAL);
        return false;
    }
    size_t offset=1;
    if((offset+4+1+2+2)>ech_length)
    {
        return false;
    }
    uint16_t client_kdf_id=(uint16_t)(((uint16_t)ech_data[offset]<<8)|ech_data[offset+1]);
    offset+=2;
    uint16_t client_aead_id=(uint16_t)(((uint16_t)ech_data[offset]<<8)|ech_data[offset+1]);
    offset+=2;
    uint8_t config_id=ech_data[offset++];
    uint16_t enc_length=(uint16_t)(((uint16_t)ech_data[offset]<<8)|ech_data[offset+1]);
    offset+=2;
    if((offset+enc_length+2)>ech_length)
    {
        return false;
    }
    const uint8_t *enc=ech_data+offset;
    offset+=enc_length;
    uint16_t payload_length=(uint16_t)(((uint16_t)ech_data[offset]<<8)|ech_data[offset+1]);
    offset+=2;
    if((offset+payload_length)!=ech_length)
    {
        return false;
    }
    if(payload_length<HTLS_ECH_HPKE_TAG_LENGTH)
    {
        htls_set_error(context,HTLS_ERROR_DECRYPT);
        return false;
    }
    size_t inner_encoded_length=0;
    if(!htls_ech_payload_length_ok(context,payload_length,&inner_encoded_length))
    {
        htls_set_error(context,HTLS_ERROR_ILLEGAL_PARAMETER);
        return false;
    }
    const uint8_t *payload=ech_data+offset;
    const htls_ech_server_config_entry_t *entry=htls_ech_server_config_find(server_config,config_id);
    if(entry==NULL)
    {
        return false;
    }
    if(!htls_ech_config_suite_supported(&entry->config,client_kdf_id,client_aead_id)
            || (enc_length!=hhpke_kem_enc_length(entry->config.kem_id)))
    {
        return false;
    }
    uint8_t *aad=(uint8_t *)hmalloc(outer_length+1);
    uint8_t *inner_encoded=(uint8_t *)hmalloc(HTLS_MAX_HANDSHAKE);
    uint8_t *inner_expanded=(uint8_t *)hmalloc(HTLS_MAX_HANDSHAKE);
    bool ok=(aad!=NULL) && (inner_encoded!=NULL) && (inner_expanded!=NULL);
    bool opened=false;
    if(ok)
    {
        memcpy(aad,outer,outer_length);
        memset(aad+ech_offset+offset,0,payload_length);
        ok=htls_ech_hpke_receiver_init(&ech_state->hpke,&entry->config,
                                       entry->private_key,entry->private_key_length,
                                       enc,enc_length,client_kdf_id,client_aead_id);
        if(ok)
        {
            ech_state->hpke_ready=true;
            ech_state->hpke_is_sender=false;
            ech_state->hpke_config_id=config_id;
            ech_state->hpke_kdf_id=client_kdf_id;
            ech_state->hpke_aead_id=client_aead_id;
            ok=hhpke_open_ex(&ech_state->hpke,aad,outer_length,payload,payload_length,inner_encoded);
        }
        opened=ok;
    }
    size_t inner_expanded_length=0;
    if(ok)
    {
        ok=htls_ech_expand_inner(context,outer,outer_length,inner_encoded,inner_encoded_length,
                                 inner_expanded,HTLS_MAX_HANDSHAKE,&inner_expanded_length);
    }
    if(ok)
    {
        if((inner_expanded_length+4)>context->handshake_capacity)
        {
            ok=false;
        }
        else
        {
            context->handshake_buffer[0]=HTLS_HANDSHAKE_CLIENT_HELLO;
            context->handshake_buffer[1]=(uint8_t)(inner_expanded_length>>16);
            context->handshake_buffer[2]=(uint8_t)(inner_expanded_length>>8);
            context->handshake_buffer[3]=(uint8_t)inner_expanded_length;
            memcpy(context->handshake_buffer+4,inner_expanded,inner_expanded_length);
            *inner_body=context->handshake_buffer+4;
            *inner_body_length=inner_expanded_length;
            context->tls13_state->ech_accepted=true;
            context->tls13_state->ech_offered=true;
            if(inner_expanded_length>=2+32)
            {
                memcpy(ech_state->inner_random,inner_expanded+2,32);
            }
        }
    }
    if(aad!=NULL)
    {
        htls_secure_zero(aad,outer_length+1);
        hfree(aad);
    }
    if(inner_encoded!=NULL)
    {
        htls_secure_zero(inner_encoded,HTLS_MAX_HANDSHAKE);
        hfree(inner_encoded);
    }
    if(inner_expanded!=NULL)
    {
        htls_secure_zero(inner_expanded,HTLS_MAX_HANDSHAKE);
        hfree(inner_expanded);
    }
    if(!ok && opened && (fatal!=NULL))
    {
        /* HPKE已成功认证内层CH；之后的展开/长度错误属于协议错误，不得降级到outer。 */
        htls_set_error(context,HTLS_ERROR_ILLEGAL_PARAMETER);
        *fatal=true;
    }
    return ok;
}

bool htls_renegotiation_client_start(htls_context_t *context)
{
    if((context==NULL) || (context->htls_tls_state!=HTLS_STATE_CONNECTED)
            || context->flags.tls13 || context->flags.dtls
            || context->htls_tls_config.flags.no_renegotiation
            || context->flags.renegotiating
            || !context->flags.reneg_server_supported
            || !context->flags.reneg_client_verify_set
            || !htls_renegotiation_suite_supported(context))
    {
        return false;
    }
    if(!htls_renegotiation_prepare(context))
    {
        return false;
    }
    context->flags.renegotiating=true;
    context->flags.resume_requested=false;
    context->flags.resuming=false;
    context->flags.ticket_requested=false;
    if(context->ticket_state!=NULL)
    {
        context->client_ticket_length=0;
    }
    context->flags.client_certificate_requested=false;
    context->flags.client_certificate_present=false;
    context->flags.tls12_nst_sent=true;
    context->session_id_length=0;
    htls_random(context,context->client_random,sizeof(context->client_random));
    context->handshake_length=0;
    context->application_offset=0;
    context->application_length=0;
    context->htls_tls_state=HTLS_STATE_CLIENT_HELLO;
    return true;
}

bool htls_renegotiation_server_accept(htls_context_t *context)
{
    if((context==NULL) || (context->htls_tls_state!=HTLS_STATE_CONNECTED)
            || context->flags.tls13 || context->flags.dtls
            || context->htls_tls_config.flags.no_renegotiation
            || context->flags.renegotiating
            || !context->flags.reneg_client_supported
            || !htls_renegotiation_suite_supported(context))
    {
        return false;
    }
    if(!htls_renegotiation_prepare(context))
    {
        return false;
    }
    context->flags.renegotiating=true;
    context->flags.tls12_nst_sent=true;
    context->htls_tls_state=HTLS_STATE_SERVER_CLIENT_HELLO;
    return true;
}

void htls_renegotiation_finish(htls_context_t *context)
{
    if(context==NULL)
    {
        return;
    }
    if((context->renegotiation_keys!=NULL) && context->renegotiation_keys->have_new)
    {
        if(!context->renegotiation_keys->read_switched || !context->renegotiation_keys->write_switched)
        {
            /* 正常流程两侧CCS均已处理；仅在异常路径下补齐并切换。 */
            context->renegotiation_keys->read_switched=true;
            context->renegotiation_keys->write_switched=true;
            htls_reneg_compose(context);
        }
    }
    htls_renegotiation_free(context);
    context->flags.renegotiating=false;
    context->flags.reneg_read_switched=false;
    context->flags.reneg_write_switched=false;
    context->flags.sent_change_cipher_spec=false;
    context->flags.peer_change_cipher_spec=false;
}

static htls_result_t htls_client_step(htls_context_t *context)
{
    if(context->flags.tls13 && (context->htls_tls_state!=HTLS_STATE_CLIENT_SERVER_HELLO))
    {
        return htls_tls13_client_step(context);
    }
    switch(context->htls_tls_state)
    {
    case HTLS_STATE_CLIENT_HELLO:
    {
        if(context->htls_tls_config.flags.ech_enabled && (context->htls_tls_config.ech_config!=NULL)
                && (context->tls13_state!=NULL)
                && (context->min_version>=HTLS_VERSION_TLS13) && (context->max_version>=HTLS_VERSION_TLS13))
        {
            htls_result_t ech_result=htls_ech_client_send_hello(context,false,true);
            if(ech_result==HTLS_ERROR)
            {
                return HTLS_ERROR;
            }
            if(context->flags.tls13_early_data_offered)
            {
                if(!htls_tls13_derive_early_keys(context))
                {
                    return HTLS_ERROR;
                }
            }
            context->htls_tls_state=HTLS_STATE_CLIENT_SERVER_HELLO;
            return ech_result;
        }
        size_t body_length=0;
        if(!htls_build_client_hello(context,context->message_buffer+4,context->message_capacity-4,&body_length))
        {
            return HTLS_ERROR;
        }
        htls_result_t result=htls_send_handshake(context,HTLS_HANDSHAKE_CLIENT_HELLO,context->message_buffer+4,body_length);
        if((result!=HTLS_ERROR) && context->flags.tls13_early_data_offered)
        {
            if(!htls_tls13_derive_early_keys(context))
            {
                return HTLS_ERROR;
            }
        }
        context->htls_tls_state=HTLS_STATE_CLIENT_SERVER_HELLO;
        return result;
    }
    case HTLS_STATE_CLIENT_SERVER_HELLO:
    {
        uint8_t type=0;
        const uint8_t *body=NULL;
        size_t body_length=0;
        size_t total_length=0;
        int result=htls_handshake_peek(context,&type,&body,&body_length,&total_length);
        if(result!=0)
        {
            return (result==HTLS_WANT_READ)?HTLS_WANT_READ:HTLS_ERROR;
        }
        if(context->flags.dtls && (type==HTLS_HANDSHAKE_HELLO_VERIFY_REQUEST))
        {
            htls_reader_t reader;
            htls_reader_init(&reader,body,body_length);
            (void)htls_reader_u16(&reader);
            uint8_t cookie_length=htls_reader_u8(&reader);
            const uint8_t *cookie=htls_reader_bytes(&reader,cookie_length);
            if(!reader.flags.ok || (cookie_length==0) || (cookie==NULL)
                    || (cookie_length>HTLS_DTLS_COOKIE_MAX_LENGTH)
                    || (context->dtls_state==NULL)
                    || context->dtls_state->flags.cookie_sent)
            {
                htls_set_error(context,HTLS_ERROR_PROTOCOL);
                return HTLS_ERROR;
            }
            memcpy(context->dtls_state->htls_dtls_cookie,cookie,cookie_length);
            context->dtls_state->cookie_length=cookie_length;
            context->dtls_state->flags.cookie_sent=true;
            htls_handshake_drop(context,total_length);
            if(!htls_transcript_reset(context))
            {
                htls_set_error(context,HTLS_ERROR_INTERNAL);
                return HTLS_ERROR;
            }
            size_t retry_body_length=0;
            if(!htls_build_client_hello(context,context->message_buffer+4,context->message_capacity-4,&retry_body_length))
            {
                return HTLS_ERROR;
            }
            return htls_send_handshake(context,HTLS_HANDSHAKE_CLIENT_HELLO,context->message_buffer+4,retry_body_length);
        }
        if(type!=HTLS_HANDSHAKE_SERVER_HELLO)
        {
            return HTLS_ERROR;
        }
        bool tls13=htls_tls13_server_hello_selected(context,body,body_length);
        if(tls13 && htls_tls13_is_hello_retry_request(body,body_length))
        {
            if(context->flags.tls13_hrr_received)
            {
                htls_set_error(context,HTLS_ERROR_PROTOCOL);
                return HTLS_ERROR;
            }
            bool ech_offered=(context->tls13_state!=NULL) && context->tls13_state->ech_offered;
            htls_ech_handshake_state_t *ech_state=NULL;
            bool hrr_ech_present=false;
            const uint8_t *hrr_ech_data=NULL;
            size_t hrr_ech_length=0;
            if(ech_offered)
            {
                ech_state=htls_ech_state_get(context,false);
                if(ech_state==NULL)
                {
                    htls_set_error(context,HTLS_ERROR_PROTOCOL);
                    return HTLS_ERROR;
                }
                hrr_ech_present=htls_ech_hrr_find_extension(body,body_length,&hrr_ech_data,&hrr_ech_length);
                if(hrr_ech_present && (hrr_ech_length!=8))
                {
                    htls_set_error(context,HTLS_ERROR_DECODE);
                    return HTLS_ERROR;
                }
            }
            if(!htls_tls13_parse_hello_retry_request(context,body,body_length))
            {
                return HTLS_ERROR;
            }
            context->flags.tls13_hrr_received=true;
            if(!ech_offered)
            {
                if(!htls_transcript_message_hash(context)
                        || !htls_transcript_update(context,context->handshake_buffer,total_length))
                {
                    return HTLS_ERROR;
                }
                htls_handshake_drop(context,total_length);
                size_t retry_body_length=0;
                if(!htls_build_client_hello(context,context->message_buffer+4,context->message_capacity-4,&retry_body_length))
                {
                    return HTLS_ERROR;
                }
                htls_result_t retry_result=htls_send_handshake(context,HTLS_HANDSHAKE_CLIENT_HELLO,context->message_buffer+4,retry_body_length);
                context->htls_tls_state=HTLS_STATE_CLIENT_SERVER_HELLO;
                return retry_result;
            }
            bool hrr_accepted=false;
            if(hrr_ech_present)
            {
                /* transcript_hrr_ech_conf = message_hash(CH1) || HRR(ECH payload置零)。 */
                if(!htls_transcript_message_hash(context))
                {
                    return HTLS_ERROR;
                }
                htls_ech_transcript_snapshot_t snapshot;
                htls_ech_transcript_snapshot(context,&snapshot);
                uint8_t saved_confirmation[8];
                memcpy(saved_confirmation,hrr_ech_data,sizeof(saved_confirmation));
                memset((uint8_t *)hrr_ech_data,0,sizeof(saved_confirmation));
                uint8_t transcript_hash[HTLS_MAX_HASH_LENGTH];
                size_t transcript_hash_length=0;
                uint8_t expected_confirmation[8];
                bool ok=htls_transcript_update(context,context->handshake_buffer,total_length)
                        && htls_transcript_hash(context,transcript_hash,&transcript_hash_length)
                        && htls_ech_hrr_confirmation(context,context->client_random,transcript_hash,transcript_hash_length,expected_confirmation);
                memcpy((uint8_t *)hrr_ech_data,saved_confirmation,sizeof(saved_confirmation));
                htls_ech_transcript_restore(context,&snapshot);
                if(!ok)
                {
                    return HTLS_ERROR;
                }
                hrr_accepted=htls_secure_equal(saved_confirmation,expected_confirmation,sizeof(expected_confirmation));
            }
            if(!hrr_accepted)
            {
                /* RFC 9849 6.1.4：无ECH扩展或confirmation不匹配均视为ECH被拒。 */
                if(!context->htls_tls_config.flags.ech_fallback)
                {
                    htls_set_error(context,HTLS_ERROR_ECH_REJECTED);
                    return HTLS_ERROR;
                }
                htls_ech_transcript_restore(context,&ech_state->pre_ch);
                if(!htls_transcript_update(context,ech_state->outer_ch,ech_state->outer_ch_length)
                        || !htls_transcript_message_hash(context)
                        || !htls_transcript_update(context,context->handshake_buffer,total_length))
                {
                    return HTLS_ERROR;
                }
                htls_handshake_drop(context,total_length);
                htls_ech_client_discard_early_state(context);
                htls_result_t retry_result=htls_ech_client_send_hello(context,true,false);
                if(retry_result==HTLS_ERROR)
                {
                    return HTLS_ERROR;
                }
                htls_ech_client_switch_outer_random(context);
                context->tls13_state->ech_rejected=true;
                context->tls13_state->ech_accepted=false;
                ech_state->hrr_accepted=false;
                context->htls_tls_state=HTLS_STATE_CLIENT_SERVER_HELLO;
                return retry_result;
            }
            /* ECH已在HRR中确认接受；transcript继续使用inner。 */
            if(!htls_transcript_update(context,context->handshake_buffer,total_length))
            {
                return HTLS_ERROR;
            }
            htls_handshake_drop(context,total_length);
            ech_state->hrr_accepted=true;
            htls_result_t retry_result=htls_ech_client_send_hello(context,true,true);
            if(retry_result==HTLS_ERROR)
            {
                return HTLS_ERROR;
            }
            context->htls_tls_state=HTLS_STATE_CLIENT_SERVER_HELLO;
            return retry_result;
        }
        bool ech_transcript_updated=false;
        if(tls13)
        {
            if(!htls_tls13_parse_server_hello(context,body,body_length))
            {
                return HTLS_ERROR;
            }
            if((context->tls13_state!=NULL) && context->tls13_state->ech_offered
                    && !context->tls13_state->ech_rejected)
            {
                htls_ech_handshake_state_t *sh_ech_state=htls_ech_state_get(context,false);
                bool hrr_confirmed=(sh_ech_state!=NULL) && sh_ech_state->hrr_accepted;
                if(total_length>context->message_capacity)
                {
                    htls_set_error(context,HTLS_ERROR_PROTOCOL);
                    return HTLS_ERROR;
                }
                uint8_t received_confirmation[8];
                memcpy(received_confirmation,context->server_random+24,sizeof(received_confirmation));
                memcpy(context->message_buffer,context->handshake_buffer,total_length);
                memset(context->message_buffer+4+2+24,0,8);
                htls_ech_transcript_snapshot_t snapshot;
                htls_ech_transcript_snapshot(context,&snapshot);
                uint8_t transcript_hash[HTLS_MAX_HASH_LENGTH];
                size_t transcript_hash_length=0;
                uint8_t expected_confirmation[8];
                bool ok=htls_transcript_update(context,context->message_buffer,total_length)
                        && htls_transcript_hash(context,transcript_hash,&transcript_hash_length)
                        && htls_ech_confirmation(context,transcript_hash,transcript_hash_length,expected_confirmation);
                htls_ech_transcript_restore(context,&snapshot);
                if(!ok)
                {
                    htls_set_error(context,HTLS_ERROR_PROTOCOL);
                    return HTLS_ERROR;
                }
                if(!htls_secure_equal(received_confirmation,expected_confirmation,sizeof(received_confirmation)))
                {
                    if(hrr_confirmed)
                    {
                        /* RFC 9849 6.1.5：HRR已确认ECH接受，后续ServerHello必须同样确认，否则abort。 */
                        htls_set_error(context,HTLS_ERROR_ILLEGAL_PARAMETER);
                        return HTLS_ERROR;
                    }
                    /* ECH被拒：切换到outer transcript/key_share，继续outer握手以获取retry_configs并认证public_name。 */
                    htls_ech_handshake_state_t *ech_state=sh_ech_state;
                    if((ech_state==NULL) || (ech_state->outer_ch==NULL))
                    {
                        htls_set_error(context,HTLS_ERROR_PROTOCOL);
                        return HTLS_ERROR;
                    }
                    htls_ech_transcript_restore(context,&ech_state->pre_ch);
                    if(!htls_transcript_update(context,ech_state->outer_ch,ech_state->outer_ch_length)
                            || !htls_transcript_update(context,context->handshake_buffer,total_length))
                    {
                        return HTLS_ERROR;
                    }
                    context->tls13_state->key_share_count=ech_state->outer_key_share_count;
                    memcpy(context->tls13_state->key_share_groups,ech_state->outer_key_share_groups,sizeof(ech_state->outer_key_share_groups));
                    memcpy(context->tls13_state->key_share_private,ech_state->outer_key_share_private,sizeof(ech_state->outer_key_share_private));
                    memcpy(context->tls13_state->key_share_private_lengths,ech_state->outer_key_share_private_lengths,sizeof(ech_state->outer_key_share_private_lengths));
                    memcpy(context->tls13_state->key_share_public,ech_state->outer_key_share_public,sizeof(ech_state->outer_key_share_public));
                    memcpy(context->tls13_state->key_share_public_lengths,ech_state->outer_key_share_public_lengths,sizeof(ech_state->outer_key_share_public_lengths));
                    /* parse_server_hello已用inner key_share算过shared secret，需用outer重算。 */
                    if(htls_tls13_is_ffdhe_group(context->tls13_peer_group))
                    {
                        if((ech_state->outer_ffdhe==NULL) || (context->dh_state==NULL))
                        {
                            htls_set_error(context,HTLS_ERROR_PROTOCOL);
                            return HTLS_ERROR;
                        }
                        uint8_t peer_public[1024];
                        size_t peer_public_length=context->dh_state->peer_public_length;
                        if((peer_public_length==0) || (peer_public_length>sizeof(peer_public)))
                        {
                            htls_set_error(context,HTLS_ERROR_PROTOCOL);
                            return HTLS_ERROR;
                        }
                        memcpy(peer_public,context->dh_state->peer_public,peer_public_length);
                        if(!htls_ech_ffdhe_keys_restore(context,ech_state->outer_ffdhe))
                        {
                            htls_set_error(context,HTLS_ERROR_INTERNAL);
                            return HTLS_ERROR;
                        }
                        memcpy(context->dh_state->peer_public,peer_public,peer_public_length);
                        context->dh_state->peer_public_length=peer_public_length;
                        htls_secure_zero(peer_public,sizeof(peer_public));
                        htls_ech_ffdhe_keys_clear(ech_state->outer_ffdhe);
                        hfree(ech_state->outer_ffdhe);
                        ech_state->outer_ffdhe=NULL;
                        if(!htls_tls13_ffdhe_client_finish(context,context->tls13_peer_group))
                        {
                            return HTLS_ERROR;
                        }
                        context->ec_named_curve=0;
                    }
                    else if(HTLS_EC_GROUP_IS_HYBRID(context->tls13_peer_group))
                    {
                        if(!htls_ech_hybrid_fallback(context,ech_state->outer_hybrid))
                        {
                            return HTLS_ERROR;
                        }
                        hfree(ech_state->outer_hybrid);
                        ech_state->outer_hybrid=NULL;
                        if(!htls_tls13_hybrid_client_finish(context))
                        {
                            return HTLS_ERROR;
                        }
                        context->ec_named_curve=0;
                    }
                    else
                    {
                        uint8_t compressed_peer[67];
                        size_t compressed_peer_length=0;
                        bool derived=false;
                        if(htls_ec_public_compress(context->tls13_peer_group,context->tls13_peer_public_key,
                                                   context->tls13_peer_public_key_length,compressed_peer,&compressed_peer_length))
                        {
                            for(size_t i=0; i<ech_state->outer_key_share_count; i++)
                            {
                                if(ech_state->outer_key_share_groups[i]==context->tls13_peer_group)
                                {
                                    derived=htls_ec_shared_secret(context->tls13_peer_group,compressed_peer,
                                                                  ech_state->outer_key_share_private[i],
                                                                  context->tls13_shared_secret,&context->tls13_shared_secret_length);
                                    break;
                                }
                            }
                        }
                        if(!derived)
                        {
                            htls_set_error(context,HTLS_ERROR_DECRYPT);
                            return HTLS_ERROR;
                        }
                        context->ec_named_curve=context->tls13_peer_group;
                    }
                    if(context->flags.tls13_psk_selected)
                    {
                        /* outer握手不得恢复PSK（RFC 9849 6.1.2）。 */
                        htls_set_error(context,HTLS_ERROR_ILLEGAL_PARAMETER);
                        return HTLS_ERROR;
                    }
                    htls_ech_client_discard_early_state(context);
                    htls_ech_client_switch_outer_random(context);
                    context->tls13_state->ech_rejected=true;
                    context->tls13_state->ech_accepted=false;
                    ech_transcript_updated=true;
                }
                else
                {
                    context->tls13_state->ech_accepted=true;
                }
            }
        }
        else
        {
            /* HRR后若回退到TLS1.2 ServerHello，必须清除TLS1.3标志。 */
            htls_tls13_clear_for_tls12_server_hello(context);
            if(!htls_parse_server_hello(context,body,body_length))
            {
                return HTLS_ERROR;
            }
        }
        if(!ech_transcript_updated && !htls_transcript_update(context,context->handshake_buffer,total_length))
        {
            return HTLS_ERROR;
        }
        htls_handshake_drop(context,total_length);
        htls_result_t ccs_result=HTLS_OK;
        if(tls13)
        {
            ccs_result=htls_send_compat_change_cipher_spec(context);
            if(ccs_result==HTLS_ERROR)
            {
                return HTLS_ERROR;
            }
            if((ccs_result==HTLS_WANT_WRITE) && !context->flags.nonblocking)
            {
                return HTLS_ERROR;
            }
            if(!htls_tls13_derive_client_handshake_keys(context))
            {
                return HTLS_ERROR;
            }
            context->htls_tls_state=HTLS_STATE_CLIENT_TLS13_WAIT_ENCRYPTED_EXTENSIONS;
        }
        else if(context->flags.resuming)
        {
            if(!htls_renegotiation_derive_keys(context))
            {
                return HTLS_ERROR;
            }
            context->htls_tls_state=HTLS_STATE_CLIENT_RESUME_WAIT_CHANGE_CIPHER_SPEC;
        }
        else
        {
            if((context->suite_info!=NULL)
                    && (context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_PSK))
            {
                context->htls_tls_state=HTLS_STATE_CLIENT_CERTIFICATE_REQUEST;
            }
            else if((context->suite_info!=NULL)
                    && ((context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_ECDHE_PSK)
                        || (context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_DHE_PSK)
                        || (context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_SRP)
                        || htls_key_exchange_is_anonymous(context->suite_info->key_exchange)))
            {
                context->htls_tls_state=HTLS_STATE_CLIENT_SERVER_KEY_EXCHANGE;
            }
            else
            {
                context->htls_tls_state=HTLS_STATE_CLIENT_CERTIFICATE;
            }
        }
        if((ccs_result==HTLS_WANT_WRITE) && context->flags.nonblocking)
        {
            return HTLS_WANT_WRITE;
        }
        return HTLS_OK;
    }
    case HTLS_STATE_CLIENT_CERTIFICATE:
    {
        uint8_t type=0;
        const uint8_t *body=NULL;
        size_t body_length=0;
        size_t total_length=0;
        int result=htls_handshake_peek(context,&type,&body,&body_length,&total_length);
        if(result!=0)
        {
            return (result==HTLS_WANT_READ)?HTLS_WANT_READ:HTLS_ERROR;
        }
        if((type!=HTLS_HANDSHAKE_CERTIFICATE) || !htls_parse_certificate(context,body,body_length))
        {
            return HTLS_ERROR;
        }
        if(!htls_transcript_update(context,context->handshake_buffer,total_length))
        {
            return HTLS_ERROR;
        }
        htls_handshake_drop(context,total_length);
        context->htls_tls_state=HTLS_STATE_CLIENT_CERTIFICATE_STATUS;
        return HTLS_OK;
    }
    case HTLS_STATE_CLIENT_CERTIFICATE_STATUS:
    {
        uint8_t type=0;
        const uint8_t *body=NULL;
        size_t body_length=0;
        size_t total_length=0;
        int result=htls_handshake_peek(context,&type,&body,&body_length,&total_length);
        if(result!=0)
        {
            return (result==HTLS_WANT_READ)?HTLS_WANT_READ:HTLS_ERROR;
        }
        if(type==HTLS_HANDSHAKE_CERTIFICATE_STATUS)
        {
            if(!htls_parse_certificate_status(context,body,body_length))
            {
                return HTLS_ERROR;
            }
            if(!htls_transcript_update(context,context->handshake_buffer,total_length))
            {
                return HTLS_ERROR;
            }
            htls_handshake_drop(context,total_length);
        }
        if(context->htls_tls_config.flags.verify_ocsp_stapling && context->htls_tls_config.flags.request_ocsp_stapling
                && !context->flags.resuming && !context->flags.ocsp_status_received)
        {
            htls_set_error(context,HTLS_ERROR_BAD_CERTIFICATE);
            return HTLS_ERROR;
        }
        if(((context->suite_info!=NULL) && ((context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_ECDHE_RSA) || (context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_ECDHE_ECDSA) || (context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_DHE_RSA) || (context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_DHE_DSS) || (context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_SRP_RSA) || (context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_SRP_DSS))))
        {
            context->htls_tls_state=HTLS_STATE_CLIENT_SERVER_KEY_EXCHANGE;
        }
        else
        {
            context->htls_tls_state=HTLS_STATE_CLIENT_CERTIFICATE_REQUEST;
        }
        return HTLS_OK;
    }
    case HTLS_STATE_CLIENT_SERVER_KEY_EXCHANGE:
    {
        uint8_t type=0;
        const uint8_t *body=NULL;
        size_t body_length=0;
        size_t total_length=0;
        int result=htls_handshake_peek(context,&type,&body,&body_length,&total_length);
        if(result!=0)
        {
            return (result==HTLS_WANT_READ)?HTLS_WANT_READ:HTLS_ERROR;
        }
        if((type!=HTLS_HANDSHAKE_SERVER_KEY_EXCHANGE) || !htls_parse_server_key_exchange(context,body,body_length))
        {
            return HTLS_ERROR;
        }
        if(!htls_transcript_update(context,context->handshake_buffer,total_length))
        {
            return HTLS_ERROR;
        }
        htls_handshake_drop(context,total_length);
        context->htls_tls_state=HTLS_STATE_CLIENT_CERTIFICATE_REQUEST;
        return HTLS_OK;
    }
    case HTLS_STATE_CLIENT_CERTIFICATE_REQUEST:
    {
        uint8_t type=0;
        const uint8_t *body=NULL;
        size_t body_length=0;
        size_t total_length=0;
        int result=htls_handshake_peek(context,&type,&body,&body_length,&total_length);
        if(result!=0)
        {
            return (result==HTLS_WANT_READ)?HTLS_WANT_READ:HTLS_ERROR;
        }
        if((type==HTLS_HANDSHAKE_SERVER_KEY_EXCHANGE)
                && (context->suite_info!=NULL)
                && ((context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_PSK)
                    || (context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_RSA_PSK)))
        {
            if(!htls_parse_server_key_exchange(context,body,body_length))
            {
                return HTLS_ERROR;
            }
            if(!htls_transcript_update(context,context->handshake_buffer,total_length))
            {
                return HTLS_ERROR;
            }
            htls_handshake_drop(context,total_length);
            return HTLS_OK;
        }
        if(type==HTLS_HANDSHAKE_CERTIFICATE_REQUEST)
        {
            if((context->suite_info!=NULL) && htls_key_exchange_is_anonymous(context->suite_info->key_exchange))
            {
                /* 匿名套件不要求客户端证书。 */
                htls_set_error(context,HTLS_ERROR_PROTOCOL);
                return HTLS_ERROR;
            }
            if(!htls_parse_certificate_request(context,body,body_length))
            {
                return HTLS_ERROR;
            }
            if(!htls_transcript_update(context,context->handshake_buffer,total_length))
            {
                return HTLS_ERROR;
            }
            htls_handshake_drop(context,total_length);
        }
        else if(type!=HTLS_HANDSHAKE_SERVER_HELLO_DONE)
        {
            return HTLS_ERROR;
        }
        context->htls_tls_state=HTLS_STATE_CLIENT_SERVER_HELLO_DONE;
        return HTLS_OK;
    }
    case HTLS_STATE_CLIENT_SERVER_HELLO_DONE:
    {
        uint8_t type=0;
        const uint8_t *body=NULL;
        size_t body_length=0;
        size_t total_length=0;
        int result=htls_handshake_peek(context,&type,&body,&body_length,&total_length);
        if(result!=0)
        {
            return (result==HTLS_WANT_READ)?HTLS_WANT_READ:HTLS_ERROR;
        }
        if(type!=HTLS_HANDSHAKE_SERVER_HELLO_DONE)
        {
            return HTLS_ERROR;
        }
        if(!htls_transcript_update(context,context->handshake_buffer,total_length))
        {
            return HTLS_ERROR;
        }
        htls_handshake_drop(context,total_length);
        context->htls_tls_state=HTLS_STATE_CLIENT_KEY_EXCHANGE;
        return HTLS_OK;
    }
    case HTLS_STATE_CLIENT_KEY_EXCHANGE:
    {
        context->flags.client_certificate_present=false;
        htls_result_t result=HTLS_OK;
        if(context->flags.client_certificate_requested)
        {
            bool has_client_certificate=((context->htls_tls_config.certificate_chain_count>0)
                                         || ((context->htls_tls_config.certificate!=NULL) && (context->htls_tls_config.certificate_length>0)))
                                         && htls_client_certificate_compatible(context);
            if(has_client_certificate)
            {
                size_t certificate_body_length=0;
                if(!htls_build_certificate(context,context->message_buffer+4,context->message_capacity-4,&certificate_body_length))
                {
                    return HTLS_ERROR;
                }
                result=htls_send_handshake(context,HTLS_HANDSHAKE_CERTIFICATE,context->message_buffer+4,certificate_body_length);
                context->flags.client_certificate_present=true;
            }
            else
            {
                static const uint8_t empty_certificate[3]= {0,0,0};
                result=htls_send_handshake(context,HTLS_HANDSHAKE_CERTIFICATE,empty_certificate,sizeof(empty_certificate));
            }
            if(result==HTLS_ERROR)
            {
                return HTLS_ERROR;
            }
        }
        context->htls_tls_state=HTLS_STATE_CLIENT_KEY_EXCHANGE_CONTINUE;
        return result;
    }
    case HTLS_STATE_CLIENT_KEY_EXCHANGE_CONTINUE:
    {
        if((context->suite_info==NULL) || (context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_RSA))
        {
            uint16_t client_version=(context->client_hello_version!=0)?context->client_hello_version:context->max_version;
            context->premaster_secret[0]=(uint8_t)(client_version>>8);
            context->premaster_secret[1]=(uint8_t)client_version;
            htls_random(context,context->premaster_secret+2,46);
            context->premaster_length=48;
        }
        size_t body_length=0;
        if(!htls_build_client_key_exchange(context,context->message_buffer+4,context->message_capacity-4,&body_length))
        {
            return HTLS_ERROR;
        }
        htls_result_t result=htls_send_handshake(context,HTLS_HANDSHAKE_CLIENT_KEY_EXCHANGE,context->message_buffer+4,body_length);
        if(result==HTLS_ERROR)
        {
            return HTLS_ERROR;
        }
        if(!htls_derive_master_secret(context) || !htls_renegotiation_derive_keys(context))
        {
            return HTLS_ERROR;
        }
        if(context->flags.client_certificate_present)
        {
            context->htls_tls_state=HTLS_STATE_CLIENT_CERTIFICATE_VERIFY;
        }
        else
        {
            context->htls_tls_state=HTLS_STATE_CLIENT_CHANGE_CIPHER_SPEC;
        }
        return result;
    }
    case HTLS_STATE_CLIENT_CERTIFICATE_VERIFY:
    {
        size_t body_length=0;
        if(!htls_build_certificate_verify(context,context->message_buffer+4,context->message_capacity-4,&body_length))
        {
            return HTLS_ERROR;
        }
        htls_result_t result=htls_send_handshake(context,HTLS_HANDSHAKE_CERTIFICATE_VERIFY,context->message_buffer+4,body_length);
        if(result==HTLS_ERROR)
        {
            return HTLS_ERROR;
        }
        context->htls_tls_state=HTLS_STATE_CLIENT_CHANGE_CIPHER_SPEC;
        return result;
    }
    case HTLS_STATE_CLIENT_CHANGE_CIPHER_SPEC:
    {
        htls_result_t result=htls_send_change_cipher_spec(context);
        if(result==HTLS_ERROR)
        {
            return HTLS_ERROR;
        }
        context->htls_tls_state=HTLS_STATE_CLIENT_FINISHED;
        return result;
    }
    case HTLS_STATE_CLIENT_FINISHED:
    {
        uint8_t verify_data[32];
        size_t verify_data_length=htls_tls12_finished_length(context);
        if(!htls_finished_verify_data(context,"client finished",verify_data,verify_data_length))
        {
            return HTLS_ERROR;
        }
        memcpy(context->reneg_client_verify,verify_data,verify_data_length<sizeof(context->reneg_client_verify)?verify_data_length:sizeof(context->reneg_client_verify));
        context->flags.reneg_client_verify_set=true;
        htls_result_t result=htls_send_handshake(context,HTLS_HANDSHAKE_FINISHED,verify_data,verify_data_length);
        if(result==HTLS_ERROR)
        {
            return HTLS_ERROR;
        }
        context->htls_tls_state=HTLS_STATE_CLIENT_WAIT_CHANGE_CIPHER_SPEC;
        return result;
    }
    case HTLS_STATE_CLIENT_WAIT_CHANGE_CIPHER_SPEC:
    {
        size_t header_length=htls_handshake_header_length(context);
        if(context->handshake_length>=header_length)
        {
            size_t message_length=((size_t)context->handshake_buffer[1]<<16)|((size_t)context->handshake_buffer[2]<<8)|context->handshake_buffer[3];
            if((context->handshake_buffer[0]==HTLS_HANDSHAKE_NEW_SESSION_TICKET)
                    && (context->handshake_length>=(header_length+message_length)))
            {
                if(!htls_client_store_new_session_ticket(context,context->handshake_buffer+header_length,message_length))
                {
                    return HTLS_ERROR;
                }
                if(!htls_transcript_update(context,context->handshake_buffer,header_length+message_length))
                {
                    return HTLS_ERROR;
                }
                htls_handshake_drop(context,header_length+message_length);
                return HTLS_OK;
            }
        }
        if(context->flags.peer_change_cipher_spec)
        {
            context->htls_tls_state=HTLS_STATE_CLIENT_WAIT_FINISHED;
            return HTLS_OK;
        }
        int result=htls_pump(context);
        if(result!=0)
        {
            return (result==HTLS_WANT_READ)?HTLS_WANT_READ:HTLS_ERROR;
        }
        return HTLS_OK;
    }
    case HTLS_STATE_CLIENT_WAIT_FINISHED:
    {
        uint8_t type=0;
        const uint8_t *body=NULL;
        size_t body_length=0;
        size_t total_length=0;
        int result=htls_handshake_peek(context,&type,&body,&body_length,&total_length);
        if(result!=0)
        {
            return (result==HTLS_WANT_READ)?HTLS_WANT_READ:HTLS_ERROR;
        }
        size_t verify_data_length=htls_tls12_finished_length(context);
        if((type!=HTLS_HANDSHAKE_FINISHED) || (body_length!=verify_data_length))
        {
            return HTLS_ERROR;
        }
        uint8_t verify_data[32];
        if(!htls_finished_verify_data(context,"server finished",verify_data,verify_data_length))
        {
            return HTLS_ERROR;
        }
        if(!htls_secure_equal(verify_data,body,verify_data_length))
        {
            /* Finished校验失败属于握手密码校验失败，使用decrypt_error(51)。 */
            htls_set_error(context,HTLS_ERROR_DECRYPT);
            return HTLS_ERROR;
        }
        memcpy(context->reneg_server_verify,body,verify_data_length<sizeof(context->reneg_server_verify)?verify_data_length:sizeof(context->reneg_server_verify));
        context->flags.reneg_server_verify_set=true;
        if(!htls_transcript_update(context,context->handshake_buffer,total_length))
        {
            return HTLS_ERROR;
        }
        htls_handshake_drop(context,total_length);
        bool have_client_ticket=(context->ticket_state!=NULL) && context->ticket_state->flags.nst_received
                                && (context->client_ticket_length>0);
        if((context->htls_tls_config.session_cache!=NULL) && ((context->session_id_length>0) || have_client_ticket))
        {
            htls_session_entry_t entry;
            memset(&entry,0,sizeof(entry));
            if(context->htls_tls_config.server_name!=NULL)
            {
                (void)htls_copy_host(entry.htls_tls_host,sizeof(entry.htls_tls_host),
                                     context->htls_tls_config.server_name);
            }
            if(context->session_id_length>0)
            {
                memcpy(entry.id,context->session_id,context->session_id_length);
                entry.id_length=context->session_id_length;
            }
            else
            {
                entry.id_length=32;
                htls_random(context,entry.id,entry.id_length);
            }
            memcpy(entry.master_secret,context->master_secret,sizeof(entry.master_secret));
            entry.cipher_suite=context->cipher_suite;
            entry.prf_hash=context->prf_hash;
            entry.flags.use_extended_master_secret=context->flags.use_extended_master_secret;
            if(context->ticket_state->flags.nst_received && (context->client_ticket_length>0))
            {
                memcpy(entry.htls_tls_ticket,context->client_ticket,context->client_ticket_length);
                entry.ticket_length=context->client_ticket_length;
                entry.flags.has_ticket=true;
            }
            htls_session_entry_set_binding(context,&entry);
            htls_session_entry_set_revocation(context,&entry);
            (void)htls_session_cache_put(context->htls_tls_config.session_cache,&entry);
        }
        if(context->flags.renegotiating)
        {
            htls_renegotiation_finish(context);
        }
        context->htls_tls_state=HTLS_STATE_CONNECTED;
        return HTLS_OK;
    }
    case HTLS_STATE_CLIENT_RESUME_WAIT_CHANGE_CIPHER_SPEC:
    {
        size_t header_length=htls_handshake_header_length(context);
        if(context->handshake_length>=header_length)
        {
            size_t message_length=((size_t)context->handshake_buffer[1]<<16)|((size_t)context->handshake_buffer[2]<<8)|context->handshake_buffer[3];
            if((context->handshake_buffer[0]==HTLS_HANDSHAKE_NEW_SESSION_TICKET)
                    && (context->handshake_length>=(header_length+message_length)))
            {
                if(!htls_client_store_new_session_ticket(context,context->handshake_buffer+header_length,message_length))
                {
                    return HTLS_ERROR;
                }
                if(!htls_transcript_update(context,context->handshake_buffer,header_length+message_length))
                {
                    return HTLS_ERROR;
                }
                htls_handshake_drop(context,header_length+message_length);
                return HTLS_OK;
            }
        }
        if(context->flags.peer_change_cipher_spec)
        {
            context->htls_tls_state=HTLS_STATE_CLIENT_RESUME_WAIT_FINISHED;
            return HTLS_OK;
        }
        int result=htls_pump(context);
        if(result!=0)
        {
            return (result==HTLS_WANT_READ)?HTLS_WANT_READ:HTLS_ERROR;
        }
        return HTLS_OK;
    }
    case HTLS_STATE_CLIENT_RESUME_WAIT_FINISHED:
    {
        uint8_t type=0;
        const uint8_t *body=NULL;
        size_t body_length=0;
        size_t total_length=0;
        int result=htls_handshake_peek(context,&type,&body,&body_length,&total_length);
        if(result!=0)
        {
            return (result==HTLS_WANT_READ)?HTLS_WANT_READ:HTLS_ERROR;
        }
        size_t verify_data_length=htls_tls12_finished_length(context);
        if((type!=HTLS_HANDSHAKE_FINISHED) || (body_length!=verify_data_length))
        {
            return HTLS_ERROR;
        }
        uint8_t verify_data[32];
        if(!htls_finished_verify_data(context,"server finished",verify_data,verify_data_length))
        {
            return HTLS_ERROR;
        }
        if(!htls_secure_equal(verify_data,body,verify_data_length))
        {
            /* Finished校验失败属于握手密码校验失败，使用decrypt_error(51)。 */
            htls_set_error(context,HTLS_ERROR_DECRYPT);
            return HTLS_ERROR;
        }
        memcpy(context->reneg_server_verify,body,verify_data_length<sizeof(context->reneg_server_verify)?verify_data_length:sizeof(context->reneg_server_verify));
        context->flags.reneg_server_verify_set=true;
        if(!htls_transcript_update(context,context->handshake_buffer,total_length))
        {
            return HTLS_ERROR;
        }
        htls_handshake_drop(context,total_length);
        context->htls_tls_state=HTLS_STATE_CLIENT_RESUME_SEND_CHANGE_CIPHER_SPEC;
        return HTLS_OK;
    }
    case HTLS_STATE_CLIENT_RESUME_SEND_CHANGE_CIPHER_SPEC:
    {
        htls_result_t result=htls_send_change_cipher_spec(context);
        if(result==HTLS_ERROR)
        {
            return HTLS_ERROR;
        }
        context->htls_tls_state=HTLS_STATE_CLIENT_RESUME_SEND_FINISHED;
        return result;
    }
    case HTLS_STATE_CLIENT_RESUME_SEND_FINISHED:
    {
        uint8_t verify_data[32];
        size_t verify_data_length=htls_tls12_finished_length(context);
        if(!htls_finished_verify_data(context,"client finished",verify_data,verify_data_length))
        {
            return HTLS_ERROR;
        }
        memcpy(context->reneg_client_verify,verify_data,verify_data_length<sizeof(context->reneg_client_verify)?verify_data_length:sizeof(context->reneg_client_verify));
        context->flags.reneg_client_verify_set=true;
        htls_result_t result=htls_send_handshake(context,HTLS_HANDSHAKE_FINISHED,verify_data,verify_data_length);
        if(result==HTLS_ERROR)
        {
            return HTLS_ERROR;
        }
        if((context->htls_tls_config.session_cache!=NULL) && (context->session_id_length>0))
        {
            htls_session_entry_t entry;
            if(htls_session_cache_get_by_id(context->htls_tls_config.session_cache,context->session_id,context->session_id_length,&entry))
            {
                if(context->ticket_state->flags.nst_received && (context->client_ticket_length>0))
                {
                    memcpy(entry.htls_tls_ticket,context->client_ticket,context->client_ticket_length);
                    entry.ticket_length=context->client_ticket_length;
                    entry.flags.has_ticket=true;
                }
                entry.htls_tls_timestamp=htls_time_now();
                htls_session_entry_set_revocation(context,&entry);
                (void)htls_session_cache_put(context->htls_tls_config.session_cache,&entry);
            }
        }
        if(context->flags.renegotiating)
        {
            htls_renegotiation_finish(context);
        }
        context->htls_tls_state=HTLS_STATE_CONNECTED;
        return result;
    }
    default:
        break;
    }
    return HTLS_ERROR;
}

static htls_result_t htls_server_step(htls_context_t *context)
{
    if(context->flags.tls13 && (context->htls_tls_state!=HTLS_STATE_SERVER_CLIENT_HELLO))
    {
        return htls_tls13_server_step(context);
    }
    switch(context->htls_tls_state)
    {
    case HTLS_STATE_SERVER_CLIENT_HELLO:
    {
        uint8_t type=0;
        const uint8_t *body=NULL;
        size_t body_length=0;
        size_t total_length=0;
        int result=htls_handshake_peek(context,&type,&body,&body_length,&total_length);
        if(result!=0)
        {
            return (result==HTLS_WANT_READ)?HTLS_WANT_READ:HTLS_ERROR;
        }
        if(type!=HTLS_HANDSHAKE_CLIENT_HELLO)
        {
            return HTLS_ERROR;
        }
        bool tls13=htls_tls13_client_hello_offers(context,body,body_length);
        if(tls13 && context->htls_tls_config.flags.ech_enabled
                && (context->htls_tls_config.ech_config!=NULL) && (context->tls13_state!=NULL))
        {
            const uint8_t *ech_inner_body=NULL;
            size_t ech_inner_length=0;
            bool ech_fatal=false;
            bool ech_processed=false;
            bool second_hello=context->flags.tls13_hrr_sent;
            if(second_hello)
            {
                htls_ech_handshake_state_t *ech_state=htls_ech_state_get(context,false);
                if(context->tls13_state->ech_accepted)
                {
                    if((ech_state==NULL) || !ech_state->hpke_ready || ech_state->hpke_is_sender)
                    {
                        htls_set_error(context,HTLS_ERROR_PROTOCOL);
                        return HTLS_ERROR;
                    }
                    /* RFC 9849 7.1.1：第二个ClientHelloOuter不重复选择配置，复用HPKE上下文解密。 */
                    ech_processed=htls_ech_server_process_second(context,body,body_length,&ech_inner_body,&ech_inner_length,&ech_fatal);
                }
                else
                {
                    /* 第一次已拒绝ECH：第二个ClientHelloOuter不再解密payload。 */
                    ech_processed=false;
                    ech_fatal=false;
                }
            }
            else
            {
                ech_processed=htls_ech_server_process(context,body,body_length,&ech_inner_body,&ech_inner_length,&ech_fatal);
            }
            if(ech_processed)
            {
                body=ech_inner_body;
                body_length=ech_inner_length;
                total_length=4+ech_inner_length;
                /* 用inner替换outer后，缓冲区有效长度也必须同步，避免残留outer字节。 */
                context->handshake_length=total_length;
            }
            else if(ech_fatal)
            {
                return HTLS_ERROR;
            }
            else if(!second_hello)
            {
                if(htls_ech_find_extension(body,body_length,HTLS_EXTENSION_ENCRYPTED_CLIENT_HELLO,NULL,NULL,NULL))
                {
                    context->tls13_state->ech_rejected=true;
                }
                context->tls13_state->ech_accepted=false;
            }
        }
        if(tls13)
        {
            if(!htls_tls13_parse_client_hello(context,body,body_length))
            {
                return HTLS_ERROR;
            }
        }
        else if(!htls_parse_client_hello(context,body,body_length))
        {
            return HTLS_ERROR;
        }
        if(tls13 && (context->tls13_state!=NULL)
                && context->tls13_state->ech_rejected
                && !context->tls13_state->ech_accepted)
        {
            /* ECH拒绝时outer不携带early_data，但客户端可能已发送0-RTT；
               在客户端CCS前丢弃这些记录，避免以1-RTT密钥误解密。 */
            context->tls13_state->ech_reject_early_skip=true;
        }
        if(context->flags.dtls && !context->flags.dtls13 && (context->dtls_state!=NULL)
                && !context->dtls_state->flags.cookie_verified)
        {
            if(context->dtls_cookie_secret_length>0)
            {
                uint8_t expected_cookie[32];
                size_t expected_cookie_length=0;
                htls_dtls_cookie_compute(context,context->client_random,expected_cookie,&expected_cookie_length);
                bool cookie_match=(expected_cookie_length>0)
                                  && (context->dtls_state->cookie_length==expected_cookie_length)
                                  && htls_secure_equal(expected_cookie,context->dtls_state->htls_dtls_cookie,expected_cookie_length);
                if(!cookie_match)
                {
                    if(context->dtls_state->flags.cookie_sent
                            || ((context->message_capacity-4)<(3+expected_cookie_length)))
                    {
                        htls_set_error(context,HTLS_ERROR_PROTOCOL);
                        return HTLS_ERROR;
                    }
                    uint8_t *hvr_body=context->message_buffer+4;
                    hvr_body[0]=0xFE;
                    hvr_body[1]=0xFF;
                    hvr_body[2]=(uint8_t)expected_cookie_length;
                    memcpy(hvr_body+3,expected_cookie,expected_cookie_length);
                    htls_handshake_drop(context,total_length);
                    context->dtls_state->flags.cookie_sent=true;
                    return htls_send_post_handshake(context,HTLS_HANDSHAKE_HELLO_VERIFY_REQUEST,hvr_body,3+expected_cookie_length);
                }
            }
            context->dtls_state->flags.cookie_verified=true;
        }
        if(!htls_transcript_update(context,context->handshake_buffer,total_length))
        {
            return HTLS_ERROR;
        }
        htls_handshake_drop(context,total_length);
        if(tls13)
        {
            context->flags.tls13=true;
            if(context->flags.tls13_early_data_offered && (context->tls13_max_early_data>0))
            {
                if(!htls_tls13_derive_early_keys(context))
                {
                    return HTLS_ERROR;
                }
            }
#if HTLS_ENABLE_INTERNAL_TEST_API
            if((context->forced_hrr_group!=0) && !context->flags.tls13_hrr_sent)
            {
                context->tls13_hrr_group=context->forced_hrr_group;
                context->flags.tls13_hrr_needed=true;
            }
#endif
            if(context->flags.tls13_hrr_needed)
            {
                if(!htls_transcript_message_hash(context))
                {
                    return HTLS_ERROR;
                }
                context->tls13_hrr_cookie_length=32;
                if(context->flags.dtls13 && (context->dtls_cookie_secret_length>0))
                {
                    size_t cookie_length=0;
                    htls_dtls_cookie_compute(context,context->client_random,context->tls13_hrr_cookie,&cookie_length);
                    context->tls13_hrr_cookie_length=cookie_length;
                }
                else
                {
                    htls_random(context,context->tls13_hrr_cookie,context->tls13_hrr_cookie_length);
                }
                size_t hrr_body_length=0;
                if(!htls_tls13_build_hello_retry_request(context,context->message_buffer+4,context->message_capacity-4,&hrr_body_length))
                {
                    return HTLS_ERROR;
                }
                htls_result_t hrr_result=htls_send_handshake(context,HTLS_HANDSHAKE_SERVER_HELLO,context->message_buffer+4,hrr_body_length);
                if(hrr_result==HTLS_ERROR)
                {
                    return HTLS_ERROR;
                }
                context->flags.tls13_hrr_sent=true;
                context->flags.tls13_hrr_needed=false;
                context->htls_tls_state=HTLS_STATE_SERVER_CLIENT_HELLO;
                return hrr_result;
            }
            if(context->flags.tls13_early_data_replay_pending)
            {
                bool replay_ok=htls_early_data_replay_check(context,context->tls13_replay_nonce,context->tls13_replay_nonce_length);
                context->flags.tls13_early_data_replay_pending=false;
                context->flags.tls13_early_data_replay_ok=replay_ok;
                if(replay_ok && context->flags.tls13_early_data_offered
                        && (context->tls13_max_early_data>0)
                        && (context->htls_tls_config.max_early_data_size>0))
                {
                    context->flags.tls13_early_data_accepted=true;
                }
                else
                {
                    context->flags.tls13_early_data_accepted=false;
                }
            }
            context->htls_tls_state=HTLS_STATE_SERVER_TLS13_SEND_SERVER_HELLO;
        }
        else
        {
            htls_random(context,context->server_random,sizeof(context->server_random));
            if(context->max_version>=HTLS_VERSION_TLS13)
            {
                htls_tls13_apply_downgrade_marker(context->negotiated_version,context->server_random);
            }
            context->htls_tls_state=HTLS_STATE_SERVER_SERVER_HELLO;
        }
        return HTLS_OK;
    }
    case HTLS_STATE_SERVER_SERVER_HELLO:
    {
        if(!context->flags.resuming)
        {
            /* 未恢复会话时不能回显客户端提供的会话ID。 */
            context->session_id_length=0;
            if((context->htls_tls_config.session_cache!=NULL)
                    || (htls_session_ticket_enabled(&context->htls_tls_config) && context->flags.ticket_requested))
            {
                context->session_id_length=32;
                htls_random(context,context->session_id,context->session_id_length);
            }
        }
        size_t body_length=0;
        if(!htls_build_server_hello(context,context->message_buffer+4,context->message_capacity-4,&body_length))
        {
            return HTLS_ERROR;
        }
        htls_result_t result=htls_send_handshake(context,HTLS_HANDSHAKE_SERVER_HELLO,context->message_buffer+4,body_length);
        if(result==HTLS_ERROR)
        {
            return HTLS_ERROR;
        }
        if(context->flags.resuming)
        {
            memcpy(context->master_secret,context->resume_master_secret,sizeof(context->master_secret));
            context->flags.use_extended_master_secret=context->flags.resume_use_extended_master_secret;
            if(!htls_renegotiation_derive_keys(context))
            {
                return HTLS_ERROR;
            }
            context->htls_tls_state=HTLS_STATE_SERVER_RESUME_SEND_CHANGE_CIPHER_SPEC;
        }
        else if((context->suite_info!=NULL)
                && (context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_PSK))
        {
            context->htls_tls_state=HTLS_STATE_SERVER_HELLO_DONE;
        }
        else if((context->suite_info!=NULL)
                && ((context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_ECDHE_PSK)
                    || (context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_DHE_PSK)
                    || (context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_SRP)
                    || htls_key_exchange_is_anonymous(context->suite_info->key_exchange)))
        {
            context->htls_tls_state=HTLS_STATE_SERVER_SERVER_KEY_EXCHANGE;
        }
        else
        {
            context->htls_tls_state=HTLS_STATE_SERVER_CERTIFICATE;
        }
        return result;
    }
    case HTLS_STATE_SERVER_CERTIFICATE:
    {
        size_t body_length=0;
        if(!htls_build_certificate(context,context->message_buffer+4,context->message_capacity-4,&body_length))
        {
            return HTLS_ERROR;
        }
        htls_result_t result=htls_send_handshake(context,HTLS_HANDSHAKE_CERTIFICATE,context->message_buffer+4,body_length);
        if(result==HTLS_ERROR)
        {
            return HTLS_ERROR;
        }
        if((context->htls_tls_config.ocsp_response!=NULL) && (context->htls_tls_config.ocsp_response_length>0) && context->flags.ocsp_stapling_requested)
        {
            context->htls_tls_state=HTLS_STATE_SERVER_CERTIFICATE_STATUS;
        }
        else if(((context->suite_info!=NULL) && ((context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_ECDHE_RSA) || (context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_ECDHE_ECDSA) || (context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_DHE_RSA) || (context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_DHE_DSS) || (context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_SRP_RSA) || (context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_SRP_DSS))))
        {
            context->htls_tls_state=HTLS_STATE_SERVER_SERVER_KEY_EXCHANGE;
        }
        else
        {
            context->htls_tls_state=htls_tls12_server_requests_client_certificate(context)?HTLS_STATE_SERVER_CERTIFICATE_REQUEST:HTLS_STATE_SERVER_HELLO_DONE;
        }
        return result;
    }
    case HTLS_STATE_SERVER_CERTIFICATE_STATUS:
    {
        size_t body_length=0;
        if(!htls_build_certificate_status(context,context->message_buffer+4,context->message_capacity-4,&body_length))
        {
            return HTLS_ERROR;
        }
        htls_result_t result=htls_send_handshake(context,HTLS_HANDSHAKE_CERTIFICATE_STATUS,context->message_buffer+4,body_length);
        if(result==HTLS_ERROR)
        {
            return HTLS_ERROR;
        }
        if(((context->suite_info!=NULL) && ((context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_ECDHE_RSA) || (context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_ECDHE_ECDSA) || (context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_DHE_RSA) || (context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_DHE_DSS) || (context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_SRP_RSA) || (context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_SRP_DSS))))
        {
            context->htls_tls_state=HTLS_STATE_SERVER_SERVER_KEY_EXCHANGE;
        }
        else
        {
            context->htls_tls_state=htls_tls12_server_requests_client_certificate(context)?HTLS_STATE_SERVER_CERTIFICATE_REQUEST:HTLS_STATE_SERVER_HELLO_DONE;
        }
        return result;
    }
    case HTLS_STATE_SERVER_SERVER_KEY_EXCHANGE:
    {
        size_t body_length=0;
        if(!htls_build_server_key_exchange(context,context->message_buffer+4,context->message_capacity-4,&body_length))
        {
            return HTLS_ERROR;
        }
        htls_result_t result=htls_send_handshake(context,HTLS_HANDSHAKE_SERVER_KEY_EXCHANGE,context->message_buffer+4,body_length);
        if(result==HTLS_ERROR)
        {
            return HTLS_ERROR;
        }
        if((context->suite_info!=NULL)
                && ((context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_PSK)
                    || (context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_ECDHE_PSK)
                    || (context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_DHE_PSK)
                    || htls_key_exchange_is_anonymous(context->suite_info->key_exchange)))
        {
            context->htls_tls_state=HTLS_STATE_SERVER_HELLO_DONE;
        }
        else
        {
            context->htls_tls_state=htls_tls12_server_requests_client_certificate(context)?HTLS_STATE_SERVER_CERTIFICATE_REQUEST:HTLS_STATE_SERVER_HELLO_DONE;
        }
        return result;
    }
    case HTLS_STATE_SERVER_CERTIFICATE_REQUEST:
    {
        size_t body_length=0;
        if(!htls_build_certificate_request(context,context->message_buffer+4,context->message_capacity-4,&body_length))
        {
            return HTLS_ERROR;
        }
        htls_result_t result=htls_send_handshake(context,HTLS_HANDSHAKE_CERTIFICATE_REQUEST,context->message_buffer+4,body_length);
        if(result==HTLS_ERROR)
        {
            return HTLS_ERROR;
        }
        context->flags.client_certificate_requested=true;
        context->htls_tls_state=HTLS_STATE_SERVER_HELLO_DONE;
        return result;
    }
    case HTLS_STATE_SERVER_HELLO_DONE:
    {
        htls_result_t result=htls_send_handshake(context,HTLS_HANDSHAKE_SERVER_HELLO_DONE,NULL,0);
        if(result==HTLS_ERROR)
        {
            return HTLS_ERROR;
        }
        if((context->suite_info!=NULL)
                && ((context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_PSK)
                    || (context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_ECDHE_PSK)
                    || (context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_DHE_PSK)
                    || htls_key_exchange_is_anonymous(context->suite_info->key_exchange)))
        {
            context->htls_tls_state=HTLS_STATE_SERVER_CLIENT_KEY_EXCHANGE;
        }
        else
        {
            context->htls_tls_state=htls_tls12_server_requests_client_certificate(context)?HTLS_STATE_SERVER_CLIENT_CERTIFICATE:HTLS_STATE_SERVER_CLIENT_KEY_EXCHANGE;
        }
        return result;
    }
    case HTLS_STATE_SERVER_CLIENT_CERTIFICATE:
    {
        uint8_t type=0;
        const uint8_t *body=NULL;
        size_t body_length=0;
        size_t total_length=0;
        int result=htls_handshake_peek(context,&type,&body,&body_length,&total_length);
        if(result!=0)
        {
            return (result==HTLS_WANT_READ)?HTLS_WANT_READ:HTLS_ERROR;
        }
        if((type!=HTLS_HANDSHAKE_CERTIFICATE) || !htls_parse_client_certificate(context,body,body_length))
        {
            htls_ops_emit_client_certificate(context,false,(uint32_t)((context->htls_tls_error!=HTLS_ERROR_NONE)?context->htls_tls_error:HTLS_ERROR_BAD_CERTIFICATE));
            return HTLS_ERROR;
        }
        htls_ops_emit_client_certificate(context,true,0);
        if(!htls_transcript_update(context,context->handshake_buffer,total_length))
        {
            return HTLS_ERROR;
        }
        htls_handshake_drop(context,total_length);
        context->htls_tls_state=HTLS_STATE_SERVER_CLIENT_KEY_EXCHANGE;
        return HTLS_OK;
    }
    case HTLS_STATE_SERVER_CLIENT_KEY_EXCHANGE:
    {
        uint8_t type=0;
        const uint8_t *body=NULL;
        size_t body_length=0;
        size_t total_length=0;
        int result=htls_handshake_peek(context,&type,&body,&body_length,&total_length);
        if(result!=0)
        {
            return (result==HTLS_WANT_READ)?HTLS_WANT_READ:HTLS_ERROR;
        }
        if((type!=HTLS_HANDSHAKE_CLIENT_KEY_EXCHANGE) || !htls_parse_client_key_exchange(context,body,body_length))
        {
            return HTLS_ERROR;
        }
        if(!htls_transcript_update(context,context->handshake_buffer,total_length))
        {
            return HTLS_ERROR;
        }
        htls_handshake_drop(context,total_length);
        if(!htls_derive_master_secret(context) || !htls_renegotiation_derive_keys(context))
        {
            return HTLS_ERROR;
        }
        context->htls_tls_state=context->flags.client_certificate_present?HTLS_STATE_SERVER_CLIENT_CERTIFICATE_VERIFY:HTLS_STATE_SERVER_WAIT_CHANGE_CIPHER_SPEC;
        return HTLS_OK;
    }
    case HTLS_STATE_SERVER_CLIENT_CERTIFICATE_VERIFY:
    {
        uint8_t type=0;
        const uint8_t *body=NULL;
        size_t body_length=0;
        size_t total_length=0;
        int result=htls_handshake_peek(context,&type,&body,&body_length,&total_length);
        if(result!=0)
        {
            return (result==HTLS_WANT_READ)?HTLS_WANT_READ:HTLS_ERROR;
        }
        if((type!=HTLS_HANDSHAKE_CERTIFICATE_VERIFY) || !htls_parse_certificate_verify(context,body,body_length))
        {
            htls_ops_emit_cert_verify_failure(context,(uint32_t)((context->htls_tls_error!=HTLS_ERROR_NONE)?context->htls_tls_error:HTLS_ERROR_BAD_CERTIFICATE),HTLS_OPS_REASON_VERIFY);
            return HTLS_ERROR;
        }
        if(!htls_transcript_update(context,context->handshake_buffer,total_length))
        {
            return HTLS_ERROR;
        }
        htls_handshake_drop(context,total_length);
        context->htls_tls_state=HTLS_STATE_SERVER_WAIT_CHANGE_CIPHER_SPEC;
        return HTLS_OK;
    }
    case HTLS_STATE_SERVER_WAIT_CHANGE_CIPHER_SPEC:
    {
        if(context->flags.peer_change_cipher_spec)
        {
            context->htls_tls_state=HTLS_STATE_SERVER_WAIT_FINISHED;
            return HTLS_OK;
        }
        int result=htls_pump(context);
        if(result!=0)
        {
            return (result==HTLS_WANT_READ)?HTLS_WANT_READ:HTLS_ERROR;
        }
        return HTLS_OK;
    }
    case HTLS_STATE_SERVER_WAIT_FINISHED:
    {
        uint8_t type=0;
        const uint8_t *body=NULL;
        size_t body_length=0;
        size_t total_length=0;
        int result=htls_handshake_peek(context,&type,&body,&body_length,&total_length);
        if(result!=0)
        {
            return (result==HTLS_WANT_READ)?HTLS_WANT_READ:HTLS_ERROR;
        }
        size_t verify_data_length=htls_tls12_finished_length(context);
        if((type!=HTLS_HANDSHAKE_FINISHED) || (body_length!=verify_data_length))
        {
            return HTLS_ERROR;
        }
        uint8_t verify_data[32];
        if(!htls_finished_verify_data(context,"client finished",verify_data,verify_data_length))
        {
            return HTLS_ERROR;
        }
#if HTLS_ENABLE_INTERNAL_TEST_API
        if(context->test_corrupt_client_finished)
        {
            verify_data[0]^=0xFF;
        }
#endif
        if(!htls_secure_equal(verify_data,body,verify_data_length))
        {
            /* Finished校验失败属于握手密码校验失败，使用decrypt_error(51)。 */
            htls_set_error(context,HTLS_ERROR_DECRYPT);
            return HTLS_ERROR;
        }
        memcpy(context->reneg_client_verify,body,verify_data_length<sizeof(context->reneg_client_verify)?verify_data_length:sizeof(context->reneg_client_verify));
        context->flags.reneg_client_verify_set=true;
        if(!htls_transcript_update(context,context->handshake_buffer,total_length))
        {
            return HTLS_ERROR;
        }
        htls_handshake_drop(context,total_length);
        context->htls_tls_state=HTLS_STATE_SERVER_CHANGE_CIPHER_SPEC;
        return HTLS_OK;
    }
    case HTLS_STATE_SERVER_CHANGE_CIPHER_SPEC:
    {
        if(!context->flags.tls12_nst_sent)
        {
            context->flags.tls12_nst_sent=true;
            htls_result_t ticket_result=htls_send_new_session_ticket(context);
            if(ticket_result==HTLS_ERROR)
            {
                return HTLS_ERROR;
            }
            if(ticket_result==HTLS_WANT_WRITE)
            {
                return ticket_result;
            }
        }
        htls_result_t result=htls_send_change_cipher_spec(context);
        if(result==HTLS_ERROR)
        {
            return HTLS_ERROR;
        }
        context->htls_tls_state=HTLS_STATE_SERVER_FINISHED;
        return result;
    }
    case HTLS_STATE_SERVER_FINISHED:
    {
        uint8_t verify_data[32];
        size_t verify_data_length=htls_tls12_finished_length(context);
        if(!htls_finished_verify_data(context,"server finished",verify_data,verify_data_length))
        {
            return HTLS_ERROR;
        }
        memcpy(context->reneg_server_verify,verify_data,verify_data_length<sizeof(context->reneg_server_verify)?verify_data_length:sizeof(context->reneg_server_verify));
        context->flags.reneg_server_verify_set=true;
        htls_result_t result=htls_send_handshake(context,HTLS_HANDSHAKE_FINISHED,verify_data,verify_data_length);
        if(result==HTLS_ERROR)
        {
            return HTLS_ERROR;
        }
        if((context->htls_tls_config.session_cache!=NULL) && (context->session_id_length>0))
        {
            htls_session_entry_t entry;
            memset(&entry,0,sizeof(entry));
            /* 服务器端缓存按会话ID查找,不使用主机名,避免同一SNI下会话互相覆盖。 */
            memcpy(entry.id,context->session_id,context->session_id_length);
            entry.id_length=context->session_id_length;
            memcpy(entry.master_secret,context->master_secret,sizeof(entry.master_secret));
            entry.cipher_suite=context->cipher_suite;
            entry.prf_hash=context->prf_hash;
            entry.flags.use_extended_master_secret=context->flags.use_extended_master_secret;
            htls_session_entry_set_binding(context,&entry);
            htls_session_entry_set_revocation(context,&entry);
            (void)htls_session_cache_put(context->htls_tls_config.session_cache,&entry);
        }
        if(context->flags.renegotiating)
        {
            htls_renegotiation_finish(context);
        }
        context->htls_tls_state=HTLS_STATE_CONNECTED;
        return result;
    }
    case HTLS_STATE_SERVER_RESUME_SEND_CHANGE_CIPHER_SPEC:
    {
        if(!context->flags.tls12_nst_sent)
        {
            context->flags.tls12_nst_sent=true;
            htls_result_t ticket_result=htls_send_new_session_ticket(context);
            if(ticket_result==HTLS_ERROR)
            {
                return HTLS_ERROR;
            }
            if(ticket_result==HTLS_WANT_WRITE)
            {
                return ticket_result;
            }
        }
        htls_result_t result=htls_send_change_cipher_spec(context);
        if(result==HTLS_ERROR)
        {
            return HTLS_ERROR;
        }
        context->htls_tls_state=HTLS_STATE_SERVER_RESUME_SEND_FINISHED;
        return result;
    }
    case HTLS_STATE_SERVER_RESUME_SEND_FINISHED:
    {
        uint8_t verify_data[32];
        size_t verify_data_length=htls_tls12_finished_length(context);
        if(!htls_finished_verify_data(context,"server finished",verify_data,verify_data_length))
        {
            return HTLS_ERROR;
        }
        memcpy(context->reneg_server_verify,verify_data,verify_data_length<sizeof(context->reneg_server_verify)?verify_data_length:sizeof(context->reneg_server_verify));
        context->flags.reneg_server_verify_set=true;
        htls_result_t result=htls_send_handshake(context,HTLS_HANDSHAKE_FINISHED,verify_data,verify_data_length);
        if(result==HTLS_ERROR)
        {
            return HTLS_ERROR;
        }
        context->htls_tls_state=HTLS_STATE_SERVER_RESUME_WAIT_CHANGE_CIPHER_SPEC;
        return result;
    }
    case HTLS_STATE_SERVER_RESUME_WAIT_CHANGE_CIPHER_SPEC:
    {
        if(context->flags.peer_change_cipher_spec)
        {
            context->htls_tls_state=HTLS_STATE_SERVER_RESUME_WAIT_FINISHED;
            return HTLS_OK;
        }
        int result=htls_pump(context);
        if(result!=0)
        {
            return (result==HTLS_WANT_READ)?HTLS_WANT_READ:HTLS_ERROR;
        }
        return HTLS_OK;
    }
    case HTLS_STATE_SERVER_RESUME_WAIT_FINISHED:
    {
        uint8_t type=0;
        const uint8_t *body=NULL;
        size_t body_length=0;
        size_t total_length=0;
        int result=htls_handshake_peek(context,&type,&body,&body_length,&total_length);
        if(result!=0)
        {
            return (result==HTLS_WANT_READ)?HTLS_WANT_READ:HTLS_ERROR;
        }
        size_t verify_data_length=htls_tls12_finished_length(context);
        if((type!=HTLS_HANDSHAKE_FINISHED) || (body_length!=verify_data_length))
        {
            return HTLS_ERROR;
        }
        uint8_t verify_data[32];
        if(!htls_finished_verify_data(context,"client finished",verify_data,verify_data_length))
        {
            return HTLS_ERROR;
        }
        if(!htls_secure_equal(verify_data,body,verify_data_length))
        {
            /* Finished校验失败属于握手密码校验失败，使用decrypt_error(51)。 */
            htls_set_error(context,HTLS_ERROR_DECRYPT);
            return HTLS_ERROR;
        }
        memcpy(context->reneg_client_verify,body,verify_data_length<sizeof(context->reneg_client_verify)?verify_data_length:sizeof(context->reneg_client_verify));
        context->flags.reneg_client_verify_set=true;
        if(!htls_transcript_update(context,context->handshake_buffer,total_length))
        {
            return HTLS_ERROR;
        }
        htls_handshake_drop(context,total_length);
        if(context->flags.renegotiating)
        {
            htls_renegotiation_finish(context);
        }
        context->htls_tls_state=HTLS_STATE_CONNECTED;
        return HTLS_OK;
    }
    default:
        break;
    }
    return HTLS_ERROR;
}

/*
 * TLS 1.3 基础实现：完整握手（无 PSK/0-RTT/客户端认证/KeyUpdate）。
 */

static bool htls_tls13_build_hello_retry_request(htls_context_t *context,uint8_t *body,size_t capacity,size_t *body_length)
{
    static const uint8_t hrr_random[32]=HTLS_TLS13_HRR_RANDOM;
    uint8_t extensions[512];
    htls_writer_t ext_writer;
    htls_writer_init(&ext_writer,extensions,sizeof(extensions));
    htls_writer_u16(&ext_writer,HTLS_EXTENSION_SUPPORTED_VERSIONS);
    htls_writer_u16(&ext_writer,2);
    htls_writer_u16(&ext_writer,htls_supported_version_wire(context,HTLS_VERSION_TLS13));
    if(context->tls13_hrr_group!=0)
    {
        htls_writer_u16(&ext_writer,HTLS_EXTENSION_KEY_SHARE);
        htls_writer_u16(&ext_writer,2);
        htls_writer_u16(&ext_writer,context->tls13_hrr_group);
    }
    if(context->tls13_hrr_cookie_length>0)
    {
        htls_writer_u16(&ext_writer,HTLS_EXTENSION_COOKIE);
        htls_writer_u16(&ext_writer,(uint16_t)(2+context->tls13_hrr_cookie_length));
        htls_writer_u16(&ext_writer,(uint16_t)context->tls13_hrr_cookie_length);
        htls_writer_bytes(&ext_writer,context->tls13_hrr_cookie,context->tls13_hrr_cookie_length);
    }
    bool ech_hrr=false;
    uint8_t hrr_mode=0;
#if HTLS_ENABLE_INTERNAL_TEST_API
    hrr_mode=htls_ech_hrr_mode_flag;
#endif
    if((context->tls13_state!=NULL) && context->tls13_state->ech_accepted)
    {
        htls_ech_handshake_state_t *ech_state=htls_ech_state_get(context,false);
        if((ech_state!=NULL) && ech_state->hpke_ready && (hrr_mode!=2))
        {
            /* RFC 9849 7.2.1：HRR中的ECH扩展先填8字节零，再计算confirmation。 */
            ech_hrr=true;
            htls_writer_u16(&ext_writer,HTLS_EXTENSION_ENCRYPTED_CLIENT_HELLO);
            htls_writer_u16(&ext_writer,8);
            uint8_t zeros[8];
            memset(zeros,0,sizeof(zeros));
            htls_writer_bytes(&ext_writer,zeros,sizeof(zeros));
        }
    }
    if(!ext_writer.flags.ok)
    {
        return false;
    }
    htls_writer_t writer;
    htls_writer_init(&writer,body,capacity);
    htls_writer_u16(&writer,htls_handshake_wire_version(context,HTLS_VERSION_TLS12));
    htls_writer_bytes(&writer,hrr_random,sizeof(hrr_random));
    htls_writer_u8(&writer,(uint8_t)context->session_id_length);
    htls_writer_bytes(&writer,context->session_id,context->session_id_length);
    htls_writer_u16(&writer,context->cipher_suite);
    htls_writer_u8(&writer,0);
    htls_writer_u16(&writer,(uint16_t)ext_writer.htls_tls_length);
    htls_writer_bytes(&writer,extensions,ext_writer.htls_tls_length);
    if(!writer.flags.ok)
    {
        return false;
    }
    *body_length=writer.htls_tls_length;
    if(ech_hrr)
    {
        htls_ech_handshake_state_t *ech_state=htls_ech_state_get(context,false);
        if((ech_state==NULL) || !ech_state->hpke_ready || (*body_length<8))
        {
            htls_set_error(context,HTLS_ERROR_INTERNAL);
            return false;
        }
        htls_ech_transcript_snapshot_t snapshot;
        htls_ech_transcript_snapshot(context,&snapshot);
        uint8_t header[4];
        header[0]=HTLS_HANDSHAKE_SERVER_HELLO;
        header[1]=(uint8_t)((*body_length)>>16);
        header[2]=(uint8_t)((*body_length)>>8);
        header[3]=(uint8_t)(*body_length);
        uint8_t transcript_hash[HTLS_MAX_HASH_LENGTH];
        size_t transcript_hash_length=0;
        uint8_t confirmation[8];
        bool ok=htls_transcript_update(context,header,sizeof(header))
                && htls_transcript_update(context,body,*body_length)
                && htls_transcript_hash(context,transcript_hash,&transcript_hash_length)
                && htls_ech_hrr_confirmation(context,ech_state->inner_random,transcript_hash,transcript_hash_length,confirmation);
        htls_ech_transcript_restore(context,&snapshot);
        if(!ok)
        {
            htls_set_error(context,HTLS_ERROR_INTERNAL);
            return false;
        }
#if HTLS_ENABLE_INTERNAL_TEST_API
        if(hrr_mode==1)
        {
            confirmation[0]^=0xFF;
        }
#endif
        memcpy(body+(*body_length)-8,confirmation,sizeof(confirmation));
    }
    return true;
}

static bool htls_tls13_selected_identity_valid(const htls_context_t *context,uint16_t selected_identity)
{
    size_t psk_length=((context->tls13_state!=NULL) && (context->tls13_state->psk_state!=NULL))
                      ?context->tls13_state->psk_state->psk_length:0;
    return (selected_identity==0) && (psk_length>0);
}

#if HTLS_ENABLE_INTERNAL_TEST_API
bool htls_internal_test_selected_identity_valid(htls_context_t *context,uint16_t selected_identity)
{
    return htls_tls13_selected_identity_valid(context,selected_identity);
}

bool htls_internal_test_selected_identity_value(uint16_t selected_identity,bool psk_available)
{
    return (selected_identity==0) && psk_available;
}
#endif

static bool htls_tls13_peer_sig_alg_present(const htls_context_t *context,uint16_t algorithm)
{
    for(size_t i=0; i<context->tls13_peer_sig_alg_count; i++)
    {
        if(context->tls13_peer_sig_algs[i]==algorithm)
        {
            return true;
        }
    }
    return false;
}

static void htls_tls13_add_peer_sig_alg(htls_context_t *context,uint16_t algorithm)
{
    if(context->tls13_peer_sig_alg_count<sizeof(context->tls13_peer_sig_algs)/sizeof(context->tls13_peer_sig_algs[0]))
    {
        context->tls13_peer_sig_algs[context->tls13_peer_sig_alg_count++]=algorithm;
    }
    switch(algorithm)
    {
    case HTLS_SIGNATURE_ALGORITHM_RSA_SHA256:
    case HTLS_SIGNATURE_ALGORITHM_RSA_SHA384:
    case HTLS_SIGNATURE_ALGORITHM_RSA_SHA512:
    case HTLS_SIGNATURE_ALGORITHM_RSA_SHA3_256:
    case HTLS_SIGNATURE_ALGORITHM_RSA_SHA3_384:
    case HTLS_SIGNATURE_ALGORITHM_RSA_SHA3_512:
        context->peer_certificate_key_types|=HTLS_CERTIFICATE_KEY_MASK_RSA;
        break;
    case HTLS_SIGNATURE_ALGORITHM_RSA_PSS_RSAE_SHA256:
    case HTLS_SIGNATURE_ALGORITHM_RSA_PSS_RSAE_SHA384:
    case HTLS_SIGNATURE_ALGORITHM_RSA_PSS_RSAE_SHA512:
        context->peer_certificate_key_types|=HTLS_CERTIFICATE_KEY_MASK_RSA;
        break;
    case HTLS_SIGNATURE_ALGORITHM_RSA_PSS_PSS_SHA256:
    case HTLS_SIGNATURE_ALGORITHM_RSA_PSS_PSS_SHA384:
    case HTLS_SIGNATURE_ALGORITHM_RSA_PSS_PSS_SHA512:
        context->peer_certificate_key_types|=HTLS_CERTIFICATE_KEY_MASK_RSA_PSS;
        break;
    case HTLS_SIGNATURE_ALGORITHM_ECDSA_SHA256:
    case HTLS_SIGNATURE_ALGORITHM_ECDSA_SHA384:
    case HTLS_SIGNATURE_ALGORITHM_ECDSA_SHA512:
    case HTLS_SIGNATURE_ALGORITHM_ECDSA_BRAINPOOLP256R1TLS13_SHA256:
    case HTLS_SIGNATURE_ALGORITHM_ECDSA_BRAINPOOLP384R1TLS13_SHA384:
    case HTLS_SIGNATURE_ALGORITHM_ECDSA_BRAINPOOLP512R1TLS13_SHA512:
    case HTLS_SIGNATURE_ALGORITHM_ECDSA_SHA3_256:
    case HTLS_SIGNATURE_ALGORITHM_ECDSA_SHA3_384:
    case HTLS_SIGNATURE_ALGORITHM_ECDSA_SHA3_512:
        context->peer_certificate_key_types|=HTLS_CERTIFICATE_KEY_MASK_EC;
        break;
    case HTLS_SIGNATURE_ALGORITHM_ED25519:
        context->peer_certificate_key_types|=HTLS_CERTIFICATE_KEY_MASK_ED25519;
        break;
    case HTLS_SIGNATURE_ALGORITHM_ED448:
        context->peer_certificate_key_types|=HTLS_CERTIFICATE_KEY_MASK_ED448;
        break;
    case HTLS_SIGNATURE_SCHEME_GOST_2012_256A:
    case HTLS_SIGNATURE_SCHEME_GOST_2012_256B:
    case HTLS_SIGNATURE_SCHEME_GOST_2012_256C:
    case HTLS_SIGNATURE_SCHEME_GOST_2012_256D:
    case HTLS_SIGNATURE_SCHEME_GOST_2012_512A:
    case HTLS_SIGNATURE_SCHEME_GOST_2012_512B:
    case HTLS_SIGNATURE_SCHEME_GOST_2012_512C:
        context->peer_certificate_key_types|=HTLS_CERTIFICATE_KEY_MASK_GOST;
        context->peer_gost_sig_capabilities|=(uint8_t)(1u<<(algorithm-HTLS_SIGNATURE_SCHEME_GOST_2012_256A));
        break;
    case HTLS_SIGNATURE_SCHEME_HSM_LMS:
        context->peer_certificate_key_types|=HTLS_CERTIFICATE_KEY_MASK_STATEFUL_LMS;
        break;
    case HTLS_SIGNATURE_SCHEME_HSM_HSS:
        context->peer_certificate_key_types|=HTLS_CERTIFICATE_KEY_MASK_STATEFUL_HSS;
        break;
    case HTLS_SIGNATURE_SCHEME_HSM_XMSS:
        context->peer_certificate_key_types|=HTLS_CERTIFICATE_KEY_MASK_STATEFUL_XMSS;
        break;
    default:
        if(htls_pq_from_tls_scheme(algorithm)!=HTLS_PQ_SIGNATURE_ALGORITHM_NONE)
        {
            context->peer_certificate_key_types|=HTLS_CERTIFICATE_KEY_MASK_PQ;
        }
        break;
    }
}

static bool htls_tls13_client_hello_offers(htls_context_t *context,const uint8_t *body,size_t body_length)
{
    if((context->max_version<HTLS_VERSION_TLS13) || (context->min_version>HTLS_VERSION_TLS13))
    {
        return false;
    }
    htls_reader_t reader;
    htls_reader_init(&reader,body,body_length);
    (void)htls_reader_u16(&reader);
    const uint8_t *random=htls_reader_bytes(&reader,32);
    uint8_t session_id_length=htls_reader_u8(&reader);
    (void)htls_reader_bytes(&reader,session_id_length);
    if(context->flags.dtls)
    {
        uint8_t cookie_length=htls_reader_u8(&reader);
        (void)htls_reader_bytes(&reader,cookie_length);
    }
    uint16_t cipher_length=htls_reader_u16(&reader);
    const uint8_t *cipher_list=htls_reader_bytes(&reader,cipher_length);
    uint8_t compression_length=htls_reader_u8(&reader);
    (void)htls_reader_bytes(&reader,compression_length);
    if(!reader.flags.ok || (random==NULL) || (cipher_list==NULL) || ((cipher_length%2)!=0))
    {
        return false;
    }
    bool has_version=false;
    bool has_key_share=false;
    bool has_tls13_suite=false;
    for(size_t i=0; (i+1)<cipher_length; i+=2)
    {
        uint16_t suite=(uint16_t)(((uint16_t)cipher_list[i]<<8)|cipher_list[i+1]);
        if(htls_tls13_cipher_suite_supported(suite) && htls_cipher_suite_allowed(context,suite))
        {
            has_tls13_suite=true;
            break;
        }
    }
    uint16_t extensions_length=htls_reader_u16(&reader);
    const uint8_t *extensions=htls_reader_bytes(&reader,extensions_length);
    if(reader.flags.ok && (extensions!=NULL))
    {
        htls_reader_t ext_reader;
        htls_reader_init(&ext_reader,extensions,extensions_length);
        while(ext_reader.htls_tls_offset+4<=ext_reader.htls_tls_length)
        {
            uint16_t ext_type=htls_reader_u16(&ext_reader);
            uint16_t ext_length=htls_reader_u16(&ext_reader);
            const uint8_t *ext_data=htls_reader_bytes(&ext_reader,ext_length);
            if(!ext_reader.flags.ok || (ext_data==NULL))
            {
                break;
            }
            if(ext_type==HTLS_EXTENSION_SUPPORTED_VERSIONS)
            {
                htls_reader_t version_reader;
                htls_reader_init(&version_reader,ext_data,ext_length);
                uint8_t list_length=htls_reader_u8(&version_reader);
                (void)list_length;
                while(version_reader.htls_tls_offset+2<=version_reader.htls_tls_length)
                {
                    if(htls_supported_version_matches(context,htls_reader_u16(&version_reader),HTLS_VERSION_TLS13))
                    {
                        has_version=true;
                    }
                }
            }
            else if(ext_type==HTLS_EXTENSION_KEY_SHARE)
            {
                has_key_share=(ext_length>=4);
            }
        }
    }
    (void)has_key_share;
    return has_tls13_suite && has_version;
}

static bool htls_tls13_server_hello_selected(const htls_context_t *context,const uint8_t *body,size_t body_length)
{
    if(!context->flags.tls13_offered)
    {
        return false;
    }
    htls_reader_t reader;
    htls_reader_init(&reader,body,body_length);
    (void)htls_reader_u16(&reader);
    (void)htls_reader_bytes(&reader,32);
    uint8_t session_id_length=htls_reader_u8(&reader);
    (void)htls_reader_bytes(&reader,session_id_length);
    (void)htls_reader_u16(&reader);
    (void)htls_reader_u8(&reader);
    uint16_t extensions_length=htls_reader_u16(&reader);
    const uint8_t *extensions=htls_reader_bytes(&reader,extensions_length);
    if(!reader.flags.ok || (extensions==NULL))
    {
        return false;
    }
    htls_reader_t ext_reader;
    htls_reader_init(&ext_reader,extensions,extensions_length);
    while(ext_reader.htls_tls_offset+4<=ext_reader.htls_tls_length)
    {
        uint16_t ext_type=htls_reader_u16(&ext_reader);
        uint16_t ext_length=htls_reader_u16(&ext_reader);
        const uint8_t *ext_data=htls_reader_bytes(&ext_reader,ext_length);
        if(!ext_reader.flags.ok || (ext_data==NULL))
        {
            break;
        }
        if((ext_type==HTLS_EXTENSION_SUPPORTED_VERSIONS) && (ext_length==2))
        {
            uint16_t version=(uint16_t)(((uint16_t)ext_data[0]<<8)|ext_data[1]);
            if(htls_supported_version_matches(context,version,HTLS_VERSION_TLS13))
            {
                return true;
            }
        }
    }
    return false;
}

static bool htls_tls13_client_hello_prefix_hash(htls_context_t *context,uint8_t prf_hash,const uint8_t *body,size_t body_length,size_t prefix_length,uint8_t *hash,size_t *hash_length)
{
    if((context==NULL) || (body==NULL) || (hash==NULL) || (hash_length==NULL) || (prefix_length>body_length))
    {
        return false;
    }
    uint8_t header[4];
    header[0]=HTLS_HANDSHAKE_CLIENT_HELLO;
    header[1]=(uint8_t)(body_length>>16);
    header[2]=(uint8_t)(body_length>>8);
    header[3]=(uint8_t)body_length;
    if(prf_hash==HTLS_PRF_GOST)
    {
        hstreebog256_context_t hash_context=context->transcript_gost;
        hstreebog256_hash_t digest;
        if((hstreebog256_update(&hash_context,header,sizeof(header))!=0)
                || (hstreebog256_update(&hash_context,body,prefix_length)!=0)
                || (hstreebog256_finish(&hash_context,digest)!=0))
        {
            return false;
        }
        memcpy(hash,digest,sizeof(digest));
        *hash_length=sizeof(digest);
        return true;
    }
    if(prf_hash==HTLS_PRF_SHA384)
    {
        hsha2_sha384_context_t hash_context=context->transcript_sha384;
        hsha2_sha384_t digest;
        if((hsha2_sha384_update(&hash_context,header,sizeof(header))!=0)
                || (hsha2_sha384_update(&hash_context,body,prefix_length)!=0)
                || (hsha2_sha384_finish(&hash_context,digest)!=0))
        {
            return false;
        }
        memcpy(hash,digest,sizeof(digest));
        *hash_length=sizeof(digest);
        return true;
    }
    if(prf_hash==HTLS_PRF_SM3)
    {
        hsm3_context_t hash_context=context->transcript_sm3;
        hsm3_sm3_t digest;
        if((hsm3_update(&hash_context,header,sizeof(header))!=0)
                || (hsm3_update(&hash_context,body,prefix_length)!=0)
                || (hsm3_finish(&hash_context,digest)!=0))
        {
            return false;
        }
        memcpy(hash,digest,sizeof(digest));
        *hash_length=sizeof(digest);
        return true;
    }
    hsha2_sha256_context_t hash_context=context->transcript_sha256;
    hsha2_sha256_t digest;
    if((hsha2_sha256_update(&hash_context,header,sizeof(header))!=0)
            || (hsha2_sha256_update(&hash_context,body,prefix_length)!=0)
            || (hsha2_sha256_finish(&hash_context,digest)!=0))
    {
        return false;
    }
    memcpy(hash,digest,sizeof(digest));
    *hash_length=sizeof(digest);
    return true;
}

#if HTLS_ENABLE_INTERNAL_TEST_API
bool htls_internal_test_tls13_client_hello_prefix_hash(htls_context_t *context,uint8_t prf_hash,const uint8_t *body,size_t body_length,size_t prefix_length,
        uint8_t *hash,size_t *hash_length)
{
    return htls_tls13_client_hello_prefix_hash(context,prf_hash,body,body_length,prefix_length,hash,hash_length);
}
#endif

static bool htls_tls13_ticket_age_valid_at(const htls_context_t *context,const htls_session_entry_t *entry,uint32_t obfuscated_age,uint64_t now)
{
    if((context==NULL) || (entry==NULL) || (entry->ticket_lifetime==0))
    {
        return false;
    }
    uint64_t timestamp=(entry->htls_tls_timestamp>0)?(uint64_t)entry->htls_tls_timestamp:0;
    uint64_t lifetime_ms=(uint64_t)entry->ticket_lifetime*1000ULL;
    uint32_t ticket_age=obfuscated_age-entry->ticket_age_add;
    if((uint64_t)ticket_age>lifetime_ms)
    {
        return false;
    }
    if((now==0) || (timestamp==0))
    {
        /* 时钟缺失：无法判断ticket age，不因此误拒恢复/0-RTT。 */
        return true;
    }
    uint64_t expected_age_ms=(now>timestamp)?((now-timestamp)*1000ULL):0;
    if(now<timestamp)
    {
        /* 时钟回退：按可用信息接受，避免误拒。 */
        return true;
    }
    if(expected_age_ms>lifetime_ms)
    {
        return false;
    }
    uint64_t tolerance=context->htls_tls_config.ticket_age_tolerance_ms;
    if(tolerance==0)
    {
        tolerance=10000;
    }
    uint64_t difference=(ticket_age>expected_age_ms)?(ticket_age-expected_age_ms):(expected_age_ms-ticket_age);
    return difference<=tolerance;
}

static bool htls_tls13_ticket_age_valid(const htls_context_t *context,const htls_session_entry_t *entry,uint32_t obfuscated_age)
{
    return htls_tls13_ticket_age_valid_at(context,entry,obfuscated_age,(uint64_t)htls_time_now());
}

#if HTLS_ENABLE_INTERNAL_TEST_API
bool htls_internal_test_ticket_age_valid(htls_context_t *context,const htls_session_entry_t *entry,uint32_t obfuscated_age,uint64_t now)
{
    return htls_tls13_ticket_age_valid_at(context,entry,obfuscated_age,now);
}
#endif

static bool htls_tls13_parse_client_hello(htls_context_t *context,const uint8_t *body,size_t body_length)
{
    context->flags.srtp_negotiated=false;
    context->srtp_selected_profile=0;
    context->srtp_negotiated_mki_length=0;
    context->flags.tls13_early_data_offered=false;
    context->flags.tls13_early_data_accepted=false;
    context->flags.tls13_early_data_replay_ok=false;
    context->flags.tls13_peer_psk_modes=false;
    context->flags.tls13_psk_offered=false;
    context->tls13_psk_source=HTLS_TLS13_PSK_SOURCE_NONE;
    htls_reset_certificate_type_negotiation(context);
    if(context->flags.quic)
    {
        context->quic_peer_transport_parameters_length=0;
    }
    htls_reader_t reader;
    htls_reader_init(&reader,body,body_length);
    uint16_t legacy_version=htls_reader_u16(&reader);
    const uint8_t *random=htls_reader_bytes(&reader,32);
    uint8_t session_id_length=htls_reader_u8(&reader);
    const uint8_t *session_id=htls_reader_bytes(&reader,session_id_length);
    if(context->flags.dtls)
    {
        uint8_t cookie_length=htls_reader_u8(&reader);
        (void)htls_reader_bytes(&reader,cookie_length);
    }
    uint16_t cipher_length=htls_reader_u16(&reader);
    const uint8_t *cipher_list=htls_reader_bytes(&reader,cipher_length);
    uint8_t compression_length=htls_reader_u8(&reader);
    const uint8_t *compression=htls_reader_bytes(&reader,compression_length);
    if(!reader.flags.ok || (random==NULL) || (cipher_list==NULL) || (compression==NULL)
            || (legacy_version!=htls_handshake_wire_version(context,HTLS_VERSION_TLS12)) || (session_id_length>32)
            || ((session_id_length>0) && (session_id==NULL)) || ((cipher_length%2)!=0))
    {
        htls_set_error(context,HTLS_ERROR_PROTOCOL);
        return false;
    }
    bool null_compression=false;
    for(size_t i=0; i<compression_length; i++)
    {
        if(compression[i]==0)
        {
            null_compression=true;
        }
    }
    if(!null_compression)
    {
        htls_set_error(context,HTLS_ERROR_PROTOCOL);
        return false;
    }
    memcpy(context->client_random,random,32);
    context->session_id_length=session_id_length;
    if(session_id_length>0)
    {
        memcpy(context->session_id,session_id,session_id_length);
    }
    for(size_t i=0; (i+1)<cipher_length; i+=2)
    {
        uint16_t suite=(uint16_t)(((uint16_t)cipher_list[i]<<8)|cipher_list[i+1]);
        if(suite==0x5600)
        {
            htls_set_error(context,HTLS_ERROR_PROTOCOL);
            return false;
        }
    }
    context->tls13_peer_sig_alg_count=0;
    context->tls13_supported_group_count=0;
    context->tls13_cert_sig_alg_count=0;
    context->flags.tls13_cert_sig_algs_set=false;
    if((context->tls13_state!=NULL) && (context->tls13_state->psk_state!=NULL))
    {
        context->tls13_psk_length=0;
    }
    context->flags.tls13_psk_selected=false;
    context->tls13_psk_source=HTLS_TLS13_PSK_SOURCE_NONE;
    context->peer_certificate_key_types=0;
    context->peer_gost_sig_capabilities=0;
    context->peer_certificate_key_types_mismatch=false;
    context->flags.server_name_set=false;
    context->flags.ocsp_stapling_requested=false;
    bool has_key_share=false;
    bool has_ffdhe_key_share=false;
    uint16_t ffdhe_key_share_group=0;
    const uint8_t *ffdhe_key_share_key=NULL;
    size_t ffdhe_key_share_key_length=0;
    size_t ffdhe_key_share_priority=(size_t)-1;
    uint16_t seen_ffdhe_groups[HTLS_MAX_TLS13_FFDHE_GROUPS];
    size_t seen_ffdhe_group_count=0;
    bool has_key_share_extension=false;
    bool has_supported_groups_extension=false;
    bool has_supported_version=false;
    bool has_psk=false;
    bool has_cookie=false;
    bool has_psk_modes_extension=false;
    bool psk_modes_empty=false;
    bool psk_modes_ke=false;
    bool psk_modes_dhe=false;
    bool has_quic_transport_parameters=false;
    bool has_external_psk=false;
    const uint8_t *external_psk=NULL;
    size_t external_psk_length=0;
    const uint8_t *psk_ticket=NULL;
    size_t psk_ticket_length=0;
    uint32_t psk_ticket_age=0;
    size_t psk_prefix_length=0;
    const uint8_t *psk_binder=NULL;
    size_t psk_binder_length=0;
    bool has_server_type_extension=false;
    bool has_client_type_extension=false;
    const uint8_t *peer_server_certificate_types=NULL;
    size_t peer_server_certificate_type_count=0;
    const uint8_t *peer_client_certificate_types=NULL;
    size_t peer_client_certificate_type_count=0;
    uint16_t extensions_length=htls_reader_u16(&reader);
    const uint8_t *extensions=htls_reader_bytes(&reader,extensions_length);
    if(!reader.flags.ok || (extensions==NULL))
    {
        htls_set_error(context,HTLS_ERROR_DECODE);
        return false;
    }
    {
        htls_reader_t ext_reader;
        htls_reader_init(&ext_reader,extensions,extensions_length);
        uint16_t custom_seen[8];
        size_t custom_seen_count=0;
        uint64_t known_seen=0;
        while(ext_reader.htls_tls_offset+4<=ext_reader.htls_tls_length)
        {
            uint16_t ext_type=htls_reader_u16(&ext_reader);
            uint16_t ext_length=htls_reader_u16(&ext_reader);
            const uint8_t *ext_data=htls_reader_bytes(&ext_reader,ext_length);
            if(!ext_reader.flags.ok || (ext_data==NULL))
            {
                break;
            }
            if(!htls_extension_mark_known(&known_seen,ext_type))
            {
                htls_set_error(context,HTLS_ERROR_ILLEGAL_PARAMETER);
                return false;
            }
            if(ext_type==HTLS_EXTENSION_SUPPORTED_VERSIONS)
            {
                htls_reader_t version_reader;
                htls_reader_init(&version_reader,ext_data,ext_length);
                uint8_t list_length=htls_reader_u8(&version_reader);
                if(!version_reader.flags.ok
                        || !htls_extension_vector_valid(list_length,ext_length,1,2))
                {
                    htls_set_error(context,HTLS_ERROR_DECODE);
                    return false;
                }
                while(version_reader.htls_tls_offset+2<=version_reader.htls_tls_length)
                {
                    if(htls_supported_version_matches(context,htls_reader_u16(&version_reader),HTLS_VERSION_TLS13))
                    {
                        has_supported_version=true;
                    }
                }
            }
            else if(ext_type==HTLS_EXTENSION_KEY_SHARE)
            {
                htls_reader_t share_reader;
                htls_reader_init(&share_reader,ext_data,ext_length);
                uint16_t shares_length=htls_reader_u16(&share_reader);
                if(!share_reader.flags.ok
                        || !htls_extension_vector_valid(shares_length,ext_length,2,0))
                {
                    htls_set_error(context,HTLS_ERROR_DECODE);
                    return false;
                }
                has_key_share_extension=true;
                size_t hybrid_priority=(size_t)-1;
                while(share_reader.htls_tls_offset+4<=share_reader.htls_tls_length)
                {
                    uint16_t group=htls_reader_u16(&share_reader);
                    uint16_t key_length=htls_reader_u16(&share_reader);
                    const uint8_t *key=htls_reader_bytes(&share_reader,key_length);
                    if(!htls_tls13_hrr_key_share_group_allowed(context,group))
                    {
                        /* RFC 8446 4.1.2：HRR后key_share必须使用请求的group。 */
                        htls_set_error(context,HTLS_ERROR_PROTOCOL);
                        return false;
                    }
                    if(!share_reader.flags.ok || (key==NULL))
                    {
                        break;
                    }
                    if(htls_tls13_is_gost_group(group))
                    {
                        const hgost_curve_t *gost_curve=htls_gost_curve_from_tls13_group(group);
                        if((gost_curve==NULL) || (key_length!=(2*gost_curve->bytes))
                                || (key_length>sizeof(context->tls13_peer_public_key))
                                || !hgost_public_key_check(gost_curve,key))
                        {
                            htls_set_error(context,HTLS_ERROR_ILLEGAL_PARAMETER);
                            return false;
                        }
                        bool have_preferred=(context->htls_tls_config.gost_private_key!=NULL)
                                             && ((uint8_t)context->htls_tls_config.gost_curve<=(uint8_t)HTLS_GOST_CURVE_GC512C);
                        if(!has_key_share || (have_preferred && ((uint16_t)context->tls13_peer_group!=(uint16_t)(HTLS_NAMED_CURVE_GC256A+context->htls_tls_config.gost_curve))
                                && (group==(uint16_t)(HTLS_NAMED_CURVE_GC256A+context->htls_tls_config.gost_curve))))
                        {
                            memcpy(context->tls13_peer_public_key,key,key_length);
                            context->tls13_peer_public_key_length=key_length;
                            context->tls13_peer_group=group;
                            has_key_share=true;
                        }
                        continue;
                    }
                    if(HTLS_EC_GROUP_IS_HYBRID(group))
                    {
                        const htls_tls13_hybrid_group_info_t *group_info=htls_tls13_hybrid_group_info(group);
                        if((group_info==NULL) || !htls_tls13_hybrid_group_enabled(context,group))
                        {
                            /* 未配置/不支持的混合组：忽略该key_share。 */
                            continue;
                        }
                        if(key_length!=group_info->client_share_bytes)
                        {
                            htls_set_error(context,HTLS_ERROR_ILLEGAL_PARAMETER);
                            return false;
                        }
                        size_t priority=htls_tls13_hybrid_group_priority(context,group);
                        if((priority<hybrid_priority)
                                || context->flags.tls13_hrr_sent
                                || ((context->tls13_state->hybrid_state==NULL)
                                    || (context->tls13_state->hybrid_state->peer_public_length==0)))
                        {
                            htls_tls13_hybrid_state_t *state=htls_tls13_hybrid_alloc(context);
                            if(state==NULL)
                            {
                                htls_set_error(context,HTLS_ERROR_INTERNAL);
                                return false;
                            }
                            memcpy(state->peer_public,key,key_length);
                            state->peer_public_length=key_length;
                            state->group=group;
                            hybrid_priority=priority;
                            context->tls13_peer_public_key_length=0;
                            context->tls13_peer_group=group;
                            has_key_share=true;
                        }
                        continue;
                    }
                    if(htls_tls13_is_ffdhe_group(group))
                    {
                        for(size_t seen_index=0; seen_index<seen_ffdhe_group_count; seen_index++)
                        {
                            if(seen_ffdhe_groups[seen_index]==group)
                            {
                                htls_set_error(context,HTLS_ERROR_ILLEGAL_PARAMETER);
                                return false;
                            }
                        }
                        if(seen_ffdhe_group_count>=sizeof(seen_ffdhe_groups)/sizeof(seen_ffdhe_groups[0]))
                        {
                            htls_set_error(context,HTLS_ERROR_ILLEGAL_PARAMETER);
                            return false;
                        }
                        seen_ffdhe_groups[seen_ffdhe_group_count++]=group;
                        if(!htls_tls13_ffdhe_group_enabled(context,group))
                        {
                            /* 未配置/不支持的FFDHE组：忽略该key_share。 */
                            continue;
                        }
                        if(!htls_tls13_ffdhe_peer_key_valid(group,key,key_length))
                        {
                            htls_set_error(context,HTLS_ERROR_ILLEGAL_PARAMETER);
                            return false;
                        }
                        size_t priority=htls_tls13_ffdhe_group_priority(context,group);
                        if(!has_ffdhe_key_share || (priority<ffdhe_key_share_priority))
                        {
                            has_ffdhe_key_share=true;
                            ffdhe_key_share_group=group;
                            ffdhe_key_share_key=key;
                            ffdhe_key_share_key_length=key_length;
                            ffdhe_key_share_priority=priority;
                        }
                        continue;
                    }
                    if(!has_key_share && (htls_ec_field_bytes(group)!=0)
                            && (group!=HTLS_NAMED_CURVE_BRAINPOOLP256R1)
                            && (group!=HTLS_NAMED_CURVE_BRAINPOOLP384R1)
                            && (group!=HTLS_NAMED_CURVE_BRAINPOOLP512R1)
                            && (key_length<=sizeof(context->tls13_peer_public_key)))
                    {
                        size_t expected=htls_ec_field_bytes(group);
                        bool valid_length=(key_length==expected) || (key_length==expected+1) || (key_length==1+2*expected);
                        if(valid_length)
                        {
                            memcpy(context->tls13_peer_public_key,key,key_length);
                            context->tls13_peer_public_key_length=key_length;
                            context->tls13_peer_group=group;
                            has_key_share=true;
                        }
                    }
                }
                if(!share_reader.flags.ok || (share_reader.htls_tls_offset!=share_reader.htls_tls_length))
                {
                    htls_set_error(context,HTLS_ERROR_DECODE);
                    return false;
                }
            }
            else if(ext_type==HTLS_EXTENSION_SUPPORTED_GROUPS)
            {
                has_supported_groups_extension=true;
                htls_reader_t group_reader;
                htls_reader_init(&group_reader,ext_data,ext_length);
                uint16_t list_length=htls_reader_u16(&group_reader);
                if(!group_reader.flags.ok
                        || !htls_extension_vector_valid(list_length,ext_length,2,2))
                {
                    htls_set_error(context,HTLS_ERROR_DECODE);
                    return false;
                }
                while(group_reader.htls_tls_offset+2<=group_reader.htls_tls_length)
                {
                    uint16_t group=htls_reader_u16(&group_reader);
                    if(context->tls13_supported_group_count<sizeof(context->tls13_supported_groups)/sizeof(context->tls13_supported_groups[0]))
                    {
                        context->tls13_supported_groups[context->tls13_supported_group_count++]=group;
                    }
                }
            }
            else if(ext_type==HTLS_EXTENSION_SIGNATURE_ALGORITHMS)
            {
                htls_reader_t alg_reader;
                htls_reader_init(&alg_reader,ext_data,ext_length);
                uint16_t list_length=htls_reader_u16(&alg_reader);
                if(!alg_reader.flags.ok
                        || !htls_extension_vector_valid(list_length,ext_length,2,2))
                {
                    htls_set_error(context,HTLS_ERROR_DECODE);
                    return false;
                }
                while(alg_reader.htls_tls_offset+2<=alg_reader.htls_tls_length)
                {
                    htls_tls13_add_peer_sig_alg(context,htls_reader_u16(&alg_reader));
                }
            }
            else if(ext_type==HTLS_EXTENSION_COOKIE)
            {
                htls_reader_t cookie_reader;
                htls_reader_init(&cookie_reader,ext_data,ext_length);
                uint16_t cookie_length=htls_reader_u16(&cookie_reader);
                const uint8_t *cookie=htls_reader_bytes(&cookie_reader,cookie_length);
                if(!cookie_reader.flags.ok || (cookie==NULL)
                        || !htls_extension_vector_valid(cookie_length,ext_length,2,0))
                {
                    htls_set_error(context,HTLS_ERROR_DECODE);
                    return false;
                }
                if(cookie_length<=sizeof(context->tls13_hrr_cookie))
                {
                    if(context->flags.tls13_hrr_sent)
                    {
                        if((cookie_length!=context->tls13_hrr_cookie_length)
                                || (memcmp(cookie,context->tls13_hrr_cookie,cookie_length)!=0))
                        {
                            htls_set_error(context,HTLS_ERROR_PROTOCOL);
                            return false;
                        }
                        has_cookie=true;
                    }
                }
            }
            else if((ext_type==HTLS_EXTENSION_CONNECTION_ID) && context->flags.dtls13 && (context->dtls_state!=NULL))
            {
                htls_reader_t cid_reader;
                htls_reader_init(&cid_reader,ext_data,ext_length);
                uint8_t cid_length=htls_reader_u8(&cid_reader);
                const uint8_t *cid=htls_reader_bytes(&cid_reader,cid_length);
                if(!cid_reader.flags.ok || (cid==NULL) || (cid_length>HTLS_DTLS13_CID_MAX)
                        || !htls_extension_vector_valid(cid_length,ext_length,1,0))
                {
                    htls_set_error(context,HTLS_ERROR_DECODE);
                    return false;
                }
                memcpy(context->dtls_state->dtls13_peer_cid,cid,cid_length);
                context->dtls_state->dtls13_peer_cid_length=cid_length;
                context->dtls_state->flags.dtls13_peer_cid_offered=true;
            }
            else if((ext_type==HTLS_EXTENSION_QUIC_TRANSPORT_PARAMETERS) && context->flags.quic)
            {
                if(ext_length>sizeof(context->quic_peer_transport_parameters))
                {
                    htls_set_error(context,HTLS_ERROR_ILLEGAL_PARAMETER);
                    return false;
                }
                memcpy(context->quic_peer_transport_parameters,ext_data,ext_length);
                context->quic_peer_transport_parameters_length=ext_length;
                has_quic_transport_parameters=true;
            }
            else if(ext_type==HTLS_EXTENSION_COMPRESS_CERTIFICATE)
            {
                htls_reader_t comp_reader;
                htls_reader_init(&comp_reader,ext_data,ext_length);
                uint8_t algorithms_length=htls_reader_u8(&comp_reader);
                if(!comp_reader.flags.ok
                        || !htls_extension_vector_valid(algorithms_length,ext_length,1,2))
                {
                    htls_set_error(context,HTLS_ERROR_DECODE);
                    return false;
                }
                while(comp_reader.htls_tls_offset+2<=comp_reader.htls_tls_length)
                {
                    if(htls_reader_u16(&comp_reader)==1)
                    {
                        context->flags.tls13_peer_zlib_cert=true;
                    }
                }
            }
            else if(ext_type==HTLS_EXTENSION_PSK_KEY_EXCHANGE_MODES)
            {
                has_psk_modes_extension=true;
                htls_reader_t mode_reader;
                htls_reader_init(&mode_reader,ext_data,ext_length);
                uint8_t mode_length=htls_reader_u8(&mode_reader);
                if(!mode_reader.flags.ok
                        || !htls_extension_vector_valid(mode_length,ext_length,1,1))
                {
                    htls_set_error(context,HTLS_ERROR_DECODE);
                    return false;
                }
                psk_modes_empty=(mode_length==0);
                while(mode_reader.htls_tls_offset+1<=mode_reader.htls_tls_length)
                {
                    uint8_t mode=htls_reader_u8(&mode_reader);
                    if(mode==0)
                    {
                        psk_modes_ke=true;
                    }
                    else if(mode==1)
                    {
                        psk_modes_dhe=true;
                    }
                }
            }
            else if(ext_type==HTLS_EXTENSION_USE_SRTP)
            {
                if(!context->flags.dtls || context->flags.quic)
                {
                    htls_set_error(context,HTLS_ERROR_ILLEGAL_PARAMETER);
                    return false;
                }
                if((context->srtp_profile_count>0)
                        && !htls_srtp_parse_offer(context,ext_data,ext_length))
                {
                    return false;
                }
            }
            else if((ext_type==HTLS_EXTENSION_SERVER_CERTIFICATE_TYPE)
                    || (ext_type==HTLS_EXTENSION_CLIENT_CERTIFICATE_TYPE))
            {
                const uint8_t *certificate_types=NULL;
                size_t certificate_type_count=0;
                if(!htls_certificate_type_extension_parse_list(ext_data,ext_length,
                        &certificate_types,&certificate_type_count))
                {
                    htls_set_error(context,HTLS_ERROR_DECODE);
                    return false;
                }
                if(ext_type==HTLS_EXTENSION_SERVER_CERTIFICATE_TYPE)
                {
                    has_server_type_extension=true;
                    peer_server_certificate_types=certificate_types;
                    peer_server_certificate_type_count=certificate_type_count;
                }
                else
                {
                    has_client_type_extension=true;
                    peer_client_certificate_types=certificate_types;
                    peer_client_certificate_type_count=certificate_type_count;
                }
            }
            else if(ext_type==HTLS_EXTENSION_POST_HANDSHAKE_AUTH)
            {
                if(ext_length!=0)
                {
                    htls_set_error(context,HTLS_ERROR_ILLEGAL_PARAMETER);
                    return false;
                }
                context->flags.tls13_pha_offered=true;
            }
            else if(ext_type==HTLS_EXTENSION_EARLY_DATA)
            {
                if(ext_length!=0)
                {
                    htls_set_error(context,HTLS_ERROR_ILLEGAL_PARAMETER);
                    return false;
                }
                context->flags.tls13_early_data_offered=true;
                htls_ops_note_early_data_offered(context);
            }
            else if(ext_type==HTLS_EXTENSION_PRE_SHARED_KEY)
            {
                /* 重复的pre_shared_key扩展属于非法编码。 */
                if((ext_reader.htls_tls_offset!=ext_reader.htls_tls_length) || has_psk)
                {
                    htls_set_error(context,HTLS_ERROR_DECODE);
                    return false;
                }
                htls_reader_t psk_reader;
                htls_reader_init(&psk_reader,ext_data,ext_length);
                uint16_t identities_length=htls_reader_u16(&psk_reader);
                const uint8_t *identities=htls_reader_bytes(&psk_reader,identities_length);
                uint16_t binders_length=htls_reader_u16(&psk_reader);
                const uint8_t *binders=htls_reader_bytes(&psk_reader,binders_length);
                if(!psk_reader.flags.ok || (identities==NULL) || (binders==NULL)
                        || (identities_length<2) || (binders_length<2)
                        || (psk_reader.htls_tls_offset!=psk_reader.htls_tls_length))
                {
                    htls_set_error(context,HTLS_ERROR_DECODE);
                    return false;
                }
                /* 完整校验identities列表，避免截断/多余字节被静默忽略。 */
                htls_reader_t identity_reader;
                htls_reader_init(&identity_reader,identities,identities_length);
                size_t identity_count=0;
                uint16_t first_ticket_length=0;
                const uint8_t *first_ticket=NULL;
                uint32_t first_ticket_age=0;
                while(identity_reader.htls_tls_offset<identity_reader.htls_tls_length)
                {
                    uint16_t ticket_length=htls_reader_u16(&identity_reader);
                    const uint8_t *ticket=htls_reader_bytes(&identity_reader,ticket_length);
                    uint32_t ticket_age=htls_reader_u32(&identity_reader);
                    if(!identity_reader.flags.ok || (ticket==NULL) || (ticket_length==0))
                    {
                        htls_set_error(context,HTLS_ERROR_DECODE);
                        return false;
                    }
                    if(identity_count==0)
                    {
                        first_ticket=ticket;
                        first_ticket_length=ticket_length;
                        first_ticket_age=ticket_age;
                    }
                    identity_count++;
                }
                /* 完整校验binders列表，并要求与identity数量一致。 */
                htls_reader_t binder_reader;
                htls_reader_init(&binder_reader,binders,binders_length);
                size_t binder_count=0;
                uint16_t first_binder_length=0;
                const uint8_t *first_binder=NULL;
                while(binder_reader.htls_tls_offset<binder_reader.htls_tls_length)
                {
                    uint8_t binder_length=htls_reader_u8(&binder_reader);
                    const uint8_t *binder=htls_reader_bytes(&binder_reader,binder_length);
                    if(!binder_reader.flags.ok || (binder==NULL) || (binder_length==0))
                    {
                        htls_set_error(context,HTLS_ERROR_DECODE);
                        return false;
                    }
                    if(binder_count==0)
                    {
                        first_binder=binder;
                        first_binder_length=binder_length;
                    }
                    binder_count++;
                }
                if((identity_count==0) || (binder_count!=identity_count))
                {
                    htls_set_error(context,HTLS_ERROR_DECODE);
                    return false;
                }
                psk_ticket=first_ticket;
                psk_ticket_length=first_ticket_length;
                psk_ticket_age=first_ticket_age;
                psk_prefix_length=(size_t)(ext_data-body)+2+identities_length;
                psk_binder=first_binder;
                psk_binder_length=first_binder_length;
                has_psk=true;
                has_external_psk=htls_tls_config_psk_lookup(&context->htls_tls_config,first_ticket,first_ticket_length,&external_psk,&external_psk_length)
                                 && (external_psk!=NULL) && (external_psk_length>0);
            }
            else if(ext_type==HTLS_EXTENSION_SIGNATURE_ALGORITHMS_CERT)
            {
                htls_reader_t cert_alg_reader;
                htls_reader_init(&cert_alg_reader,ext_data,ext_length);
                uint16_t list_length=htls_reader_u16(&cert_alg_reader);
                if(!cert_alg_reader.flags.ok
                        || !htls_extension_vector_valid(list_length,ext_length,2,2))
                {
                    htls_set_error(context,HTLS_ERROR_DECODE);
                    return false;
                }
                context->tls13_cert_sig_alg_count=0;
                while((cert_alg_reader.htls_tls_offset+2<=cert_alg_reader.htls_tls_length)
                        && (context->tls13_cert_sig_alg_count<sizeof(context->tls13_cert_sig_algs)/sizeof(context->tls13_cert_sig_algs[0])))
                {
                    context->tls13_cert_sig_algs[context->tls13_cert_sig_alg_count++]=htls_reader_u16(&cert_alg_reader);
                }
                context->flags.tls13_cert_sig_algs_set=(context->tls13_cert_sig_alg_count>0);
            }
            else if(ext_type==HTLS_EXTENSION_SERVER_NAME)
            {
                htls_reader_t sni_reader;
                htls_reader_init(&sni_reader,ext_data,ext_length);
                uint16_t list_length=htls_reader_u16(&sni_reader);
                if(!sni_reader.flags.ok
                        || !htls_extension_vector_valid(list_length,ext_length,2,0))
                {
                    htls_set_error(context,HTLS_ERROR_DECODE);
                    return false;
                }
                while(sni_reader.htls_tls_offset+3<=sni_reader.htls_tls_length)
                {
                    uint8_t name_type=htls_reader_u8(&sni_reader);
                    uint16_t name_length=htls_reader_u16(&sni_reader);
                    const uint8_t *name=htls_reader_bytes(&sni_reader,name_length);
                    if(!sni_reader.flags.ok || (name==NULL))
                    {
                        break;
                    }
                    if((name_type==0) && (name_length>0) && (name_length<sizeof(context->server_name)))
                    {
                        memcpy(context->server_name,name,name_length);
                        context->server_name[name_length]='\0';
                        context->flags.server_name_set=true;
                        break;
                    }
                }
            }
            else if(ext_type==HTLS_EXTENSION_ALPN)
            {
                if(!htls_parse_alpn_offer(context,ext_data,ext_length))
                {
                    return false;
                }
            }
            else if(ext_type==5)
            {
                if(!htls_parse_status_request_extensions(context,ext_data,ext_length))
                {
                    htls_set_error(context,HTLS_ERROR_DECODE);
                    return false;
                }
            }
            else if(ext_type==18)
            {
                if(ext_length!=0)
                {
                    htls_set_error(context,HTLS_ERROR_ILLEGAL_PARAMETER);
                    return false;
                }
                context->flags.sct_requested=true;
            }
            else if(ext_type==HTLS_EXTENSION_RECORD_SIZE_LIMIT)
            {
                if(ext_length==2)
                {
                    uint16_t limit=(uint16_t)(((uint16_t)ext_data[0]<<8)|ext_data[1]);
                    if((limit>=64) && (limit<=HTLS_MAX_PLAINTEXT))
                    {
                        context->peer_max_record_size=limit;
                        context->flags.peer_record_size_limit_set=true;
                    }
                }
            }
            else
            {
                int custom_result=htls_custom_extension_parse_message(context,HTLS_CUSTOM_EXTENSION_CLIENT_HELLO,ext_type,ext_data,ext_length);
                if(custom_result<0)
                {
                    htls_set_error(context,HTLS_ERROR_PROTOCOL);
                    return false;
                }
                if(custom_result>0)
                {
                    for(size_t i=0;i<custom_seen_count;i++)
                    {
                        if(custom_seen[i]==ext_type)
                        {
                            htls_set_error(context,HTLS_ERROR_PROTOCOL);
                            return false;
                        }
                    }
                    if(custom_seen_count<sizeof(custom_seen)/sizeof(custom_seen[0]))
                    {
                        custom_seen[custom_seen_count++]=ext_type;
                    }
                    htls_custom_extension_mark_offered(context,ext_type);
                }
            }
        }
        if(!htls_extensions_finish(context,&ext_reader,&reader))
        {
            return false;
        }
    }
    htls_server_reconcile_certificate_types(context,
            has_server_type_extension,peer_server_certificate_types,peer_server_certificate_type_count,
            has_client_type_extension,peer_client_certificate_types,peer_client_certificate_type_count);
    context->flags.tls13_peer_psk_modes=has_psk_modes_extension && (psk_modes_ke || psk_modes_dhe);
    if(context->flags.quic && !has_quic_transport_parameters)
    {
        htls_set_error(context,HTLS_ERROR_MISSING_EXTENSION);
        return false;
    }
    if(context->flags.tls13_hrr_sent && !has_cookie)
    {
        htls_set_error(context,HTLS_ERROR_PROTOCOL);
        return false;
    }
    if(has_supported_groups_extension != has_key_share_extension)
    {
        /* RFC 8446 9.2：supported_groups与key_share必须同时出现；空key_share允许。 */
        htls_set_error(context,HTLS_ERROR_MISSING_EXTENSION);
        return false;
    }
    if(!has_supported_version || (!has_psk && (context->tls13_supported_group_count==0)))
    {
        /* RFC 8446 9.2：仅完整握手的ClientHello强制supported_groups。 */
        htls_set_error(context,HTLS_ERROR_MISSING_EXTENSION);
        return false;
    }
    bool missing_signature_algorithms=(context->tls13_peer_sig_alg_count==0);
    if(has_psk)
    {
        /* RFC 8446 4.2.9：使用PSK时必须协商密钥交换模式，不能静默回退完整握手。 */
        if(!has_psk_modes_extension)
        {
            htls_set_error(context,HTLS_ERROR_MISSING_EXTENSION);
            return false;
        }
        if(psk_modes_empty || (!psk_modes_ke && !psk_modes_dhe))
        {
            htls_set_error(context,HTLS_ERROR_ILLEGAL_PARAMETER);
            return false;
        }
    }
    if(has_psk && psk_modes_dhe && !psk_modes_ke && !has_key_share_extension)
    {
        /* psk_dhe_ke要求ClientHello提供key_share。 */
        htls_set_error(context,HTLS_ERROR_MISSING_EXTENSION);
        return false;
    }
    if(has_ffdhe_key_share
            && !htls_tls13_client_supports_group(context,ffdhe_key_share_group))
    {
        htls_set_error(context,HTLS_ERROR_ILLEGAL_PARAMETER);
        return false;
    }
    if(has_key_share)
    {
        bool group_offered=false;
        for(size_t i=0; i<context->tls13_supported_group_count; i++)
        {
            if(context->tls13_supported_groups[i]==context->tls13_peer_group)
            {
                group_offered=true;
                break;
            }
        }
        if(!group_offered)
        {
            htls_set_error(context,HTLS_ERROR_PROTOCOL);
            return false;
        }
    }
    bool psk_verified=false;
    bool external_psk_verified=false;
    uint16_t psk_suite=0;
    if(has_psk && (psk_binder_length>0))
    {
        if(has_external_psk)
        {
            uint16_t candidate=0;
            for(size_t i=0; (i+1)<cipher_length; i+=2)
            {
                uint16_t suite=(uint16_t)(((uint16_t)cipher_list[i]<<8)|cipher_list[i+1]);
                const htls_cipher_suite_info_t *info=htls_cipher_suite_info_get(suite);
                if(htls_tls13_cipher_suite_supported(suite) && htls_cipher_suite_allowed(context,suite)
                        && (info!=NULL) && info->flags.tls13 && (info->prf_hash==HTLS_PRF_SHA256))
                {
                    candidate=suite;
                    break;
                }
            }
            if((candidate!=0) && (psk_binder_length==32))
            {
                uint8_t transcript_hash[32];
                size_t transcript_hash_length=0;
                uint8_t expected_binder[32];
                if(htls_tls13_client_hello_prefix_hash(context,HTLS_PRF_SHA256,body,body_length,psk_prefix_length,
                                                       transcript_hash,&transcript_hash_length)
                        && (transcript_hash_length==32)
                        && htls_tls13_binder_from_hash(context->flags.dtls13,HTLS_PRF_SHA256,external_psk,external_psk_length,
                                                       transcript_hash,transcript_hash_length,"ext binder",expected_binder)
                        && htls_secure_equal(expected_binder,psk_binder,32))
                {
                    memcpy(context->tls13_psk,external_psk,external_psk_length);
                    context->tls13_psk_length=external_psk_length;
                    context->flags.tls13_psk_offered=true;
                    context->tls13_psk_source=HTLS_TLS13_PSK_SOURCE_EXTERNAL;
                    context->tls13_max_early_data=0;
                    psk_suite=candidate;
                    psk_verified=true;
                    external_psk_verified=true;
                }
                htls_secure_zero(expected_binder,sizeof(expected_binder));
            }
        }
        if(!psk_verified && psk_modes_dhe && has_key_share && htls_session_ticket_enabled(&context->htls_tls_config))
        {
            htls_session_entry_t psk_entry;
            memset(&psk_entry,0,sizeof(psk_entry));
            if(htls_ticket_decrypt(context,psk_ticket,psk_ticket_length,&psk_entry)
                    && psk_entry.flags.tls13 && psk_entry.flags.valid
                    && htls_session_revocation_valid(context,&psk_entry)
                    && htls_session_entry_binding_matches(context,&psk_entry)
                    && htls_tls13_ticket_age_valid(context,&psk_entry,psk_ticket_age))
            {
                uint8_t psk[HTLS_MAX_HASH_LENGTH];
                size_t psk_length=0;
                uint8_t transcript_hash[HTLS_MAX_HASH_LENGTH];
                size_t transcript_hash_length=0;
                uint8_t expected_binder[HTLS_MAX_HASH_LENGTH];
                if(htls_tls13_derive_psk(context->flags.dtls13,psk_entry.prf_hash,psk_entry.resumption_secret,htls_hash_length(psk_entry.prf_hash),
                                          psk_entry.ticket_nonce,psk_entry.ticket_nonce_length,psk,&psk_length)
                        && (psk_length==psk_binder_length)
                        && htls_tls13_client_hello_prefix_hash(context,psk_entry.prf_hash,body,body_length,psk_prefix_length,
                                                               transcript_hash,&transcript_hash_length)
                        && htls_tls13_binder_from_hash(context->flags.dtls13,psk_entry.prf_hash,psk,psk_length,transcript_hash,transcript_hash_length,"res binder",expected_binder)
                        && htls_secure_equal(expected_binder,psk_binder,psk_binder_length))
                {
                    memcpy(context->tls13_psk,psk,psk_length);
                    context->tls13_psk_length=psk_length;
                    context->flags.tls13_psk_offered=true;
                    context->tls13_psk_source=HTLS_TLS13_PSK_SOURCE_RESUMPTION;
                    context->tls13_max_early_data=psk_entry.max_early_data;
                    context->flags.tls13_early_data_replay_ok=false;
                    if(context->flags.tls13_early_data_offered && (psk_entry.max_early_data>0))
                    {
                        if(context->flags.dtls13 && (context->tls13_state!=NULL))
                        {
                            /* DTLS1.3 cookie/HRR完成后才做ticket重放检查，避免首个CH误消费ticket。 */
                            size_t nonce_length=(psk_entry.ticket_nonce_length<=sizeof(context->tls13_replay_nonce))?psk_entry.ticket_nonce_length:sizeof(context->tls13_replay_nonce);
                            memcpy(context->tls13_replay_nonce,psk_entry.ticket_nonce,nonce_length);
                            context->tls13_replay_nonce_length=nonce_length;
                            context->flags.tls13_early_data_replay_pending=true;
                        }
                        else
                        {
                            context->flags.tls13_early_data_replay_ok=
                                htls_early_data_replay_check(context,psk_entry.ticket_nonce,psk_entry.ticket_nonce_length);
                        }
                    }
                    context->tls13_resume_cipher_suite=psk_entry.cipher_suite;
                    context->tls13_resume_prf_hash=psk_entry.prf_hash;
                    psk_suite=psk_entry.cipher_suite;
                    psk_verified=true;
                }
                htls_secure_zero(psk,sizeof(psk));
                htls_secure_zero(expected_binder,sizeof(expected_binder));
            }
        }
    }
    uint16_t selected=0;
    if(psk_verified)
    {
        for(size_t i=0; (i+1)<cipher_length; i+=2)
        {
            uint16_t suite=(uint16_t)(((uint16_t)cipher_list[i]<<8)|cipher_list[i+1]);
            if((suite==psk_suite) && htls_tls13_cipher_suite_supported(suite) && htls_cipher_suite_allowed(context,suite))
            {
                selected=suite;
                break;
            }
        }
    }
    if(selected==0)
    {
        for(size_t i=0; (i+1)<cipher_length; i+=2)
        {
            uint16_t suite=(uint16_t)(((uint16_t)cipher_list[i]<<8)|cipher_list[i+1]);
            if(htls_tls13_cipher_suite_supported(suite) && htls_cipher_suite_allowed(context,suite))
            {
                selected=suite;
                break;
            }
        }
    }
    if(selected==0)
    {
        htls_set_error(context,HTLS_ERROR_NO_CIPHER);
        return false;
    }
    if(!htls_tls13_cipher_suite_setup(context,selected))
    {
        htls_set_error(context,HTLS_ERROR_NO_CIPHER);
        return false;
    }
    bool psk_ke_selected=false;
    const htls_cipher_suite_info_t *psk_info=htls_cipher_suite_info_get(psk_suite);
    bool psk_same_hash=psk_verified && (psk_info!=NULL) && psk_info->flags.tls13
                      && (psk_info->prf_hash==context->prf_hash);
    bool psk_exact_suite=psk_verified && (selected==psk_suite);
    if(psk_same_hash)
    {
        bool mode_ok=true;
#if HTLS_ENABLE_INTERNAL_TEST_API
        if(context->forced_server_psk_ke && psk_verified)
        {
            context->flags.tls13_psk_ke=true;
            psk_ke_selected=true;
        }
        else
#endif
        if(psk_modes_dhe && has_key_share)
        {
            context->flags.tls13_psk_ke=false;
        }
        else if(external_psk_verified && psk_modes_ke)
        {
            context->flags.tls13_psk_ke=true;
            psk_ke_selected=true;
        }
        else
        {
            mode_ok=false;
        }
        if(mode_ok)
        {
            context->flags.tls13_psk_selected=true;
            if(psk_ke_selected)
            {
                context->tls13_shared_secret_length=0;
            }
            /* RFC 9846 4.3.10：仅当所选套件与票据套件一致时才接受0-RTT。 */
            if(psk_exact_suite && context->flags.tls13_early_data_offered && (context->tls13_max_early_data>0)
                    && (context->htls_tls_config.max_early_data_size>0) && context->flags.tls13_early_data_replay_ok)
            {
                context->flags.tls13_early_data_accepted=true;
            }
            else
            {
                context->flags.tls13_early_data_accepted=false;
            }
        }
        else
        {
            psk_verified=false;
        }
    }
    if(!(psk_verified && psk_same_hash))
    {
        if((context->tls13_state!=NULL) && (context->tls13_state->psk_state!=NULL))
        {
            context->tls13_psk_length=0;
        }
        context->flags.tls13_psk_selected=false;
        context->flags.tls13_psk_ke=false;
        context->tls13_psk_source=HTLS_TLS13_PSK_SOURCE_NONE;
    }
    if(missing_signature_algorithms && !(psk_verified && psk_same_hash))
    {
        /* 仅PSK恢复可省略signature_algorithms，完整握手仍然必需。 */
        htls_set_error(context,HTLS_ERROR_MISSING_EXTENSION);
        return false;
    }
    if((context->htls_tls_config.sni_callback!=NULL) && context->flags.server_name_set)
    {
        if(!context->htls_tls_config.sni_callback(context,context->server_name,context->htls_tls_config.sni_usr))
        {
            htls_set_error(context,HTLS_ERROR_BAD_CERTIFICATE);
            return false;
        }
    }
    if(!htls_context_apply_server_certificate(context,context->flags.server_name_set?context->server_name:NULL,true))
    {
        return false;
    }
    if(context->flags.dtls13 && (context->dtls_cookie_secret_length>0) && !has_cookie)
    {
        if(context->flags.tls13_hrr_sent)
        {
            htls_set_error(context,HTLS_ERROR_PROTOCOL);
            return false;
        }
        uint8_t expected_cookie[32];
        size_t expected_cookie_length=0;
        htls_dtls_cookie_compute(context,context->client_random,expected_cookie,&expected_cookie_length);
        if((expected_cookie_length==0) || (expected_cookie_length>sizeof(context->tls13_hrr_cookie)))
        {
            htls_set_error(context,HTLS_ERROR_INTERNAL);
            return false;
        }
        memcpy(context->tls13_hrr_cookie,expected_cookie,expected_cookie_length);
        context->tls13_hrr_cookie_length=expected_cookie_length;
        context->flags.tls13_hrr_needed=true;
        context->flags.tls13_early_data_accepted=false;
        context->flags.tls13=true;
        context->negotiated_version=HTLS_VERSION_TLS13;
        return true;
    }
    if(!context->flags.tls13_psk_ke)
    {
        uint16_t preferred_hybrid_group=htls_tls13_hybrid_server_preferred_group(context);
        if((preferred_hybrid_group!=0)
                && (!has_key_share || (context->tls13_peer_group!=preferred_hybrid_group)))
        {
            /* 客户端支持配置的混合组但未提供对应key_share：发送HRR索取。 */
            if(context->flags.tls13_hrr_sent)
            {
                htls_set_error(context,HTLS_ERROR_PROTOCOL);
                return false;
            }
            context->tls13_hrr_group=preferred_hybrid_group;
            context->flags.tls13_hrr_needed=true;
            context->flags.tls13_early_data_accepted=false;
            context->flags.tls13=true;
            context->negotiated_version=HTLS_VERSION_TLS13;
            return true;
        }
        if(preferred_hybrid_group==0)
        {
            uint16_t preferred_ffdhe_group=htls_tls13_ffdhe_server_preferred_group(context);
            if(preferred_ffdhe_group!=0)
            {
                if(!has_ffdhe_key_share || (ffdhe_key_share_group!=preferred_ffdhe_group))
                {
                    /* 客户端支持配置的FFDHE组但未提供对应key_share：发送HRR索取。 */
                    if(context->flags.tls13_hrr_sent)
                    {
                        htls_set_error(context,HTLS_ERROR_PROTOCOL);
                        return false;
                    }
                    context->tls13_hrr_group=preferred_ffdhe_group;
                    context->flags.tls13_hrr_needed=true;
                    context->flags.tls13_early_data_accepted=false;
                    context->flags.tls13=true;
                    context->negotiated_version=HTLS_VERSION_TLS13;
                    return true;
                }
                context->tls13_peer_group=ffdhe_key_share_group;
                context->tls13_peer_public_key_length=0;
                has_key_share=true;
            }
        }
    }
    if(!has_key_share && !context->flags.tls13_psk_ke)
    {
        if(context->flags.tls13_hrr_sent)
        {
            htls_set_error(context,HTLS_ERROR_PROTOCOL);
            return false;
        }
        uint16_t retry_group=htls_tls13_choose_hrr_group(context);
        if(retry_group==0)
        {
            /* 没有双方都支持且允许用于TLS1.3的组：安全强度不足。 */
            htls_set_error(context,HTLS_ERROR_INSUFFICIENT_SECURITY);
            return false;
        }
        context->tls13_hrr_group=retry_group;
        context->flags.tls13_hrr_needed=true;
        context->flags.tls13_early_data_accepted=false;
        context->flags.tls13=true;
        context->negotiated_version=HTLS_VERSION_TLS13;
        return true;
    }
    if(context->flags.tls13_psk_ke)
    {
        context->tls13_shared_secret_length=0;
        context->ec_named_curve=0;
        context->flags.tls13=true;
        context->negotiated_version=HTLS_VERSION_TLS13;
        htls_random(context,context->server_random,sizeof(context->server_random));
        return true;
    }
    uint16_t group=context->tls13_peer_group;
    if(htls_tls13_is_ffdhe_group(group))
    {
        if(!has_ffdhe_key_share || (ffdhe_key_share_group!=group)
                || !htls_tls13_ffdhe_server_respond(context,group,ffdhe_key_share_key,ffdhe_key_share_key_length))
        {
            return false;
        }
        context->ec_named_curve=0;
        context->flags.tls13=true;
        context->negotiated_version=HTLS_VERSION_TLS13;
        htls_random(context,context->server_random,sizeof(context->server_random));
        return true;
    }
    if(HTLS_EC_GROUP_IS_HYBRID(group))
    {
        if(!htls_tls13_hybrid_server_respond(context))
        {
            return false;
        }
        context->ec_named_curve=0;
        context->flags.tls13=true;
        context->negotiated_version=HTLS_VERSION_TLS13;
        htls_random(context,context->server_random,sizeof(context->server_random));
        return true;
    }
    if(htls_tls13_is_gost_group(group))
    {
        const hgost_curve_t *gost_curve=htls_gost_curve_from_tls13_group(group);
        if(gost_curve==NULL)
        {
            htls_set_error(context,HTLS_ERROR_ILLEGAL_PARAMETER);
            return false;
        }
        if(!hgost_public_key_check(gost_curve,context->tls13_peer_public_key)
                || (context->tls13_peer_public_key_length!=(2*gost_curve->bytes)))
        {
            htls_set_error(context,HTLS_ERROR_ILLEGAL_PARAMETER);
            return false;
        }
        uint8_t server_private[64];
        uint8_t server_public[128];
        if(!hgost_keygen(gost_curve,server_public,server_private))
        {
            htls_set_error(context,HTLS_ERROR_INTERNAL);
            return false;
        }
        uint8_t shared[64];
        bool ok=hgost_ecdh(gost_curve,server_private,context->tls13_peer_public_key,shared);
        if(!ok)
        {
            htls_secure_zero(server_private,sizeof(server_private));
            htls_secure_zero(shared,sizeof(shared));
            htls_set_error(context,HTLS_ERROR_DECRYPT);
            return false;
        }
        memcpy(context->tls13_private_key,server_private,gost_curve->bytes);
        context->tls13_private_key_length=gost_curve->bytes;
        memcpy(context->tls13_public_key,server_public,2*gost_curve->bytes);
        context->tls13_public_key_length=2*gost_curve->bytes;
        memcpy(context->tls13_shared_secret,shared,gost_curve->bytes);
        context->tls13_shared_secret_length=gost_curve->bytes;
        context->ec_named_curve=group;
        context->flags.tls13=true;
        context->negotiated_version=HTLS_VERSION_TLS13;
        htls_random(context,context->server_random,sizeof(context->server_random));
        htls_secure_zero(server_private,sizeof(server_private));
        htls_secure_zero(shared,sizeof(shared));
        return true;
    }
    size_t field_bytes=htls_ec_field_bytes(group);
    uint8_t compressed_peer[67];
    size_t compressed_peer_length=0;
    if(!htls_ec_public_compress(group,context->tls13_peer_public_key,context->tls13_peer_public_key_length,compressed_peer,&compressed_peer_length))
    {
        htls_set_error(context,HTLS_ERROR_BAD_CERTIFICATE);
        return false;
    }
    uint8_t server_compressed[67];
    if(!htls_ec_keygen(group,server_compressed,context->tls13_private_key))
    {
        htls_set_error(context,HTLS_ERROR_INTERNAL);
        return false;
    }
    context->tls13_private_key_length=field_bytes;
    size_t compressed_public_length=field_bytes;
    if(!HTLS_EC_GROUP_IS_RAW(group))
    {
        compressed_public_length+=1;
    }
    context->tls13_public_key_length=0;
    if(!htls_ec_public_uncompress(group,server_compressed,compressed_public_length,
                                  context->tls13_public_key,&context->tls13_public_key_length))
    {
        htls_set_error(context,HTLS_ERROR_INTERNAL);
        return false;
    }
    if(!htls_ec_shared_secret(group,compressed_peer,context->tls13_private_key,
                              context->tls13_shared_secret,&context->tls13_shared_secret_length))
    {
        htls_set_error(context,HTLS_ERROR_DECRYPT);
        return false;
    }
    context->ec_named_curve=group;
    context->flags.tls13=true;
    context->negotiated_version=HTLS_VERSION_TLS13;
    htls_random(context,context->server_random,sizeof(context->server_random));
    return true;
}

static bool htls_tls13_is_hello_retry_request(const uint8_t *body,size_t body_length)
{
    static const uint8_t hrr_random[32]=HTLS_TLS13_HRR_RANDOM;
    return (body!=NULL) && (body_length>=34) && (memcmp(body+2,hrr_random,sizeof(hrr_random))==0);
}

static bool htls_tls13_parse_hello_retry_request(htls_context_t *context,const uint8_t *body,size_t body_length)
{
    htls_reader_t reader;
    htls_reader_init(&reader,body,body_length);
    uint16_t legacy_version=htls_reader_u16(&reader);
    const uint8_t *random=htls_reader_bytes(&reader,32);
    uint8_t session_id_length=htls_reader_u8(&reader);
    const uint8_t *session_id=htls_reader_bytes(&reader,session_id_length);
    uint16_t suite=htls_reader_u16(&reader);
    uint8_t compression=htls_reader_u8(&reader);
    if(!reader.flags.ok || (random==NULL) || (legacy_version!=htls_handshake_wire_version(context,HTLS_VERSION_TLS12))
            || (compression!=0) || !htls_ech_session_id_matches(context,session_id,session_id_length)
            || !htls_tls13_is_hello_retry_request(body,body_length)
            || !htls_tls13_cipher_suite_supported(suite) || !htls_cipher_suite_allowed(context,suite))
    {
        htls_set_error(context,HTLS_ERROR_PROTOCOL);
        return false;
    }
    if(!htls_tls13_cipher_suite_setup(context,suite))
    {
        htls_set_error(context,HTLS_ERROR_NO_CIPHER);
        return false;
    }
    bool has_version=false;
    bool has_key_share=false;
    bool has_cookie=false;
    context->tls13_hrr_group=0;
    context->tls13_hrr_cookie_length=0;
    uint16_t extensions_length=htls_reader_u16(&reader);
    const uint8_t *extensions=htls_reader_bytes(&reader,extensions_length);
    if(!reader.flags.ok || (extensions==NULL))
    {
        htls_set_error(context,HTLS_ERROR_DECODE);
        return false;
    }
    {
        htls_reader_t ext_reader;
        htls_reader_init(&ext_reader,extensions,extensions_length);
        while(ext_reader.htls_tls_offset+4<=ext_reader.htls_tls_length)
        {
            size_t extension_offset=ext_reader.htls_tls_offset;
            uint16_t ext_type=htls_reader_u16(&ext_reader);
            uint16_t ext_length=htls_reader_u16(&ext_reader);
            const uint8_t *ext_data=htls_reader_bytes(&ext_reader,ext_length);
            if(!ext_reader.flags.ok || (ext_data==NULL))
            {
                break;
            }
            if(htls_extension_duplicate_before(extensions,extension_offset,ext_type))
            {
                htls_set_error(context,HTLS_ERROR_ILLEGAL_PARAMETER);
                return false;
            }
            if((ext_type!=HTLS_EXTENSION_COOKIE) && !htls_extension_offered(context,ext_type))
            {
                htls_set_error(context,HTLS_ERROR_UNSUPPORTED_EXTENSION);
                return false;
            }
            if(ext_type==HTLS_EXTENSION_SUPPORTED_VERSIONS)
            {
                if(ext_length!=2)
                {
                    htls_set_error(context,HTLS_ERROR_ILLEGAL_PARAMETER);
                    return false;
                }
                uint16_t version=(uint16_t)(((uint16_t)ext_data[0]<<8)|ext_data[1]);
                has_version=htls_supported_version_matches(context,version,HTLS_VERSION_TLS13);
            }
            else if(htls_custom_extension_registered(context,HTLS_CUSTOM_EXTENSION_SERVER_HELLO,ext_type))
            {
                /* TLS1.3 ServerHello不允许自定义扩展。 */
                htls_set_error(context,HTLS_ERROR_ILLEGAL_PARAMETER);
                return false;
            }
            else if(ext_type==HTLS_EXTENSION_KEY_SHARE)
            {
                if(ext_length!=2)
                {
                    htls_set_error(context,HTLS_ERROR_ILLEGAL_PARAMETER);
                    return false;
                }
                context->tls13_hrr_group=(uint16_t)(((uint16_t)ext_data[0]<<8)|ext_data[1]);
                if(!htls_tls13_hrr_group_allowed(context->tls13_hrr_group))
                {
                    htls_set_error(context,HTLS_ERROR_ILLEGAL_PARAMETER);
                    return false;
                }
                if((context->tls13_supported_group_count>0)
                        && !htls_tls13_client_supports_group(context,context->tls13_hrr_group))
                {
                    /* RFC 8446 4.1.4：HRR组必须是客户端在supported_groups中提供的。 */
                    htls_set_error(context,HTLS_ERROR_ILLEGAL_PARAMETER);
                    return false;
                }
                has_key_share=true;
            }
            else if(ext_type==HTLS_EXTENSION_COOKIE)
            {
                htls_reader_t cookie_reader;
                htls_reader_init(&cookie_reader,ext_data,ext_length);
                uint16_t cookie_length=htls_reader_u16(&cookie_reader);
                const uint8_t *cookie=htls_reader_bytes(&cookie_reader,cookie_length);
                if(!cookie_reader.flags.ok || (cookie==NULL) || (cookie_length==0)
                        || (cookie_length>sizeof(context->tls13_hrr_cookie))
                        || (cookie_reader.htls_tls_offset!=cookie_reader.htls_tls_length))
                {
                    htls_set_error(context,HTLS_ERROR_PROTOCOL);
                    return false;
                }
                memcpy(context->tls13_hrr_cookie,cookie,cookie_length);
                context->tls13_hrr_cookie_length=cookie_length;
                has_cookie=true;
            }
            else if(!htls_server_extension_check(context,ext_type,HTLS_EXTENSION_MESSAGE_TLS13_HELLO_RETRY_REQUEST))
            {
                return false;
            }
        }
        if(!htls_extensions_finish(context,&ext_reader,&reader))
        {
            return false;
        }
    }
    if(!has_version || (!has_key_share && !(context->flags.dtls13 && has_cookie))
            || (has_key_share && (htls_ec_field_bytes(context->tls13_hrr_group)==0)
                && !HTLS_EC_GROUP_IS_HYBRID(context->tls13_hrr_group)
                && !htls_tls13_is_ffdhe_group(context->tls13_hrr_group)
                && !htls_tls13_is_gost_group(context->tls13_hrr_group)))
    {
        htls_set_error(context,HTLS_ERROR_PROTOCOL);
        return false;
    }
    context->flags.tls13=true;
    context->negotiated_version=HTLS_VERSION_TLS13;
    return true;
}

static bool htls_tls13_parse_server_hello(htls_context_t *context,const uint8_t *body,size_t body_length)
{
    htls_reader_t reader;
    htls_reader_init(&reader,body,body_length);
    uint16_t legacy_version=htls_reader_u16(&reader);
    const uint8_t *random=htls_reader_bytes(&reader,32);
    uint8_t session_id_length=htls_reader_u8(&reader);
    const uint8_t *session_id=htls_reader_bytes(&reader,session_id_length);
    uint16_t suite=htls_reader_u16(&reader);
    uint8_t compression=htls_reader_u8(&reader);
    if(!reader.flags.ok || (random==NULL) || (legacy_version!=htls_handshake_wire_version(context,HTLS_VERSION_TLS12))
            || (compression!=0) || !htls_ech_session_id_matches(context,session_id,session_id_length))
    {
        htls_set_error(context,HTLS_ERROR_PROTOCOL);
        return false;
    }
    if(!htls_tls13_cipher_suite_supported(suite) || !htls_cipher_suite_allowed(context,suite)
            || !htls_client_offered_cipher_suite(context,suite))
    {
        /* RFC 8446 4.1.3：服务端选中的套件必须是客户端提供的。 */
        htls_set_error(context,HTLS_ERROR_ILLEGAL_PARAMETER);
        return false;
    }
    if(context->flags.tls13_hrr_received && (suite!=context->cipher_suite))
    {
        /* RFC 8446 4.1.4：HRR之后的ServerHello必须沿用HRR选择的套件。 */
        htls_set_error(context,HTLS_ERROR_PROTOCOL);
        return false;
    }
    memcpy(context->server_random,random,32);
    if(!htls_tls13_cipher_suite_setup(context,suite))
    {
        htls_set_error(context,HTLS_ERROR_NO_CIPHER);
        return false;
    }
    bool has_version=false;
    bool has_key_share=false;
    bool has_psk=false;
    uint16_t extensions_length=htls_reader_u16(&reader);
    const uint8_t *extensions=htls_reader_bytes(&reader,extensions_length);
    if(!reader.flags.ok || (extensions==NULL))
    {
        htls_set_error(context,HTLS_ERROR_DECODE);
        return false;
    }
    {
        htls_reader_t ext_reader;
        htls_reader_init(&ext_reader,extensions,extensions_length);
        while(ext_reader.htls_tls_offset+4<=ext_reader.htls_tls_length)
        {
            size_t extension_offset=ext_reader.htls_tls_offset;
            uint16_t ext_type=htls_reader_u16(&ext_reader);
            uint16_t ext_length=htls_reader_u16(&ext_reader);
            const uint8_t *ext_data=htls_reader_bytes(&ext_reader,ext_length);
            if(!ext_reader.flags.ok || (ext_data==NULL))
            {
                break;
            }
            if(htls_extension_duplicate_before(extensions,extension_offset,ext_type))
            {
                htls_set_error(context,HTLS_ERROR_ILLEGAL_PARAMETER);
                return false;
            }
            if(!htls_extension_offered(context,ext_type))
            {
                htls_set_error(context,HTLS_ERROR_UNSUPPORTED_EXTENSION);
                return false;
            }
            if(ext_type==HTLS_EXTENSION_SUPPORTED_VERSIONS)
            {
                if(ext_length!=2)
                {
                    htls_set_error(context,HTLS_ERROR_ILLEGAL_PARAMETER);
                    return false;
                }
                uint16_t version=(uint16_t)(((uint16_t)ext_data[0]<<8)|ext_data[1]);
                has_version=htls_supported_version_matches(context,version,HTLS_VERSION_TLS13);
            }
            else if(ext_type==HTLS_EXTENSION_PRE_SHARED_KEY)
            {
                if(ext_length!=2)
                {
                    htls_set_error(context,HTLS_ERROR_ILLEGAL_PARAMETER);
                    return false;
                }
                uint16_t selected_identity=(uint16_t)(((uint16_t)ext_data[0]<<8)|ext_data[1]);
                if(!htls_tls13_selected_identity_valid(context,selected_identity))
                {
                    htls_set_error(context,HTLS_ERROR_PROTOCOL);
                    return false;
                }
                has_psk=true;
            }
            else if(ext_type==HTLS_EXTENSION_KEY_SHARE)
            {
                if(ext_length<4)
                {
                    htls_set_error(context,HTLS_ERROR_ILLEGAL_PARAMETER);
                    return false;
                }
                uint16_t group=(uint16_t)(((uint16_t)ext_data[0]<<8)|ext_data[1]);
                uint16_t key_length=(uint16_t)(((uint16_t)ext_data[2]<<8)|ext_data[3]);
                if(HTLS_EC_GROUP_IS_HYBRID(group))
                {
                    const htls_tls13_hybrid_group_info_t *group_info=htls_tls13_hybrid_group_info(group);
                    if((group_info==NULL)
                            || !htls_tls13_hybrid_group_enabled(context,group)
                            || (key_length!=group_info->server_share_bytes)
                            || ((4+key_length)!=ext_length))
                    {
                        htls_set_error(context,HTLS_ERROR_ILLEGAL_PARAMETER);
                        return false;
                    }
                    htls_tls13_hybrid_state_t *state=htls_tls13_hybrid_alloc(context);
                    if(state==NULL)
                    {
                        htls_set_error(context,HTLS_ERROR_INTERNAL);
                        return false;
                    }
                    if(state->group!=group)
                    {
                        /* 服务端选择了客户端未生成key_share的混合组。 */
                        htls_set_error(context,HTLS_ERROR_PROTOCOL);
                        return false;
                    }
                    memcpy(state->server_share,ext_data+4,key_length);
                    state->server_share_length=key_length;
                    context->tls13_peer_public_key_length=0;
                    context->tls13_peer_group=group;
                    has_key_share=true;
                }
                else if(htls_tls13_is_ffdhe_group(group))
                {
                    size_t prime_length=htls_tls13_ffdhe_prime_length(group);
                    if((prime_length==0) || (key_length!=prime_length) || ((4+key_length)!=ext_length)
                            || !htls_tls13_ffdhe_peer_key_valid(group,ext_data+4,key_length)
                            || (context->dh_state==NULL)
                            || (context->dh_state->htls_tls_group!=group)
                            || (context->dh_state->prime_length!=prime_length))
                    {
                        htls_set_error(context,HTLS_ERROR_ILLEGAL_PARAMETER);
                        return false;
                    }
                    memcpy(context->dh_state->peer_public,ext_data+4,key_length);
                    context->dh_state->peer_public_length=key_length;
                    context->tls13_peer_public_key_length=0;
                    context->tls13_peer_group=group;
                    has_key_share=true;
                }
                else if(htls_tls13_is_gost_group(group))
                {
                    const hgost_curve_t *gost_curve=htls_gost_curve_from_tls13_group(group);
                    if((gost_curve==NULL) || (key_length!=(2*gost_curve->bytes))
                            || ((4+key_length)!=ext_length)
                            || (key_length>sizeof(context->tls13_peer_public_key))
                            || !hgost_public_key_check(gost_curve,ext_data+4))
                    {
                        htls_set_error(context,HTLS_ERROR_ILLEGAL_PARAMETER);
                        return false;
                    }
                    memcpy(context->tls13_peer_public_key,ext_data+4,key_length);
                    context->tls13_peer_public_key_length=key_length;
                    context->tls13_peer_group=group;
                    has_key_share=true;
                }
                else if(((4+key_length)==ext_length) && (key_length<=sizeof(context->tls13_peer_public_key)))
                {
                    memcpy(context->tls13_peer_public_key,ext_data+4,key_length);
                    context->tls13_peer_public_key_length=key_length;
                    context->tls13_peer_group=group;
                    has_key_share=true;
                }
                else
                {
                    htls_set_error(context,HTLS_ERROR_ILLEGAL_PARAMETER);
                    return false;
                }
            }
            else if((ext_type==HTLS_EXTENSION_CONNECTION_ID) && context->flags.dtls13 && (context->dtls_state!=NULL))
            {
                htls_reader_t cid_reader;
                htls_reader_init(&cid_reader,ext_data,ext_length);
                uint8_t cid_length=htls_reader_u8(&cid_reader);
                const uint8_t *cid=htls_reader_bytes(&cid_reader,cid_length);
                if(!cid_reader.flags.ok || (cid==NULL) || (cid_length>HTLS_DTLS13_CID_MAX)
                        || !htls_extension_vector_valid(cid_length,ext_length,1,0))
                {
                    htls_set_error(context,HTLS_ERROR_DECODE);
                    return false;
                }
                memcpy(context->dtls_state->dtls13_peer_cid,cid,cid_length);
                context->dtls_state->dtls13_peer_cid_length=cid_length;
            }
            else if(!htls_server_extension_check(context,ext_type,HTLS_EXTENSION_MESSAGE_TLS13_SERVER_HELLO))
            {
                return false;
            }
        }
        if(!htls_extensions_finish(context,&ext_reader,&reader))
        {
            return false;
        }
    }
    bool psk_ke=has_psk && !has_key_share;
    if(!has_version || (!has_key_share && !psk_ke))
    {
        htls_set_error(context,HTLS_ERROR_PROTOCOL);
        return false;
    }
    if(has_psk)
    {
        if(context->tls13_psk_length==0)
        {
            htls_set_error(context,HTLS_ERROR_PROTOCOL);
            return false;
        }
        if(psk_ke && !context->flags.tls13_psk_ke_offered)
        {
            htls_set_error(context,HTLS_ERROR_PROTOCOL);
            return false;
        }
        context->flags.tls13_psk_selected=true;
        context->flags.tls13_psk_ke=psk_ke;
    }
    else
    {
        context->flags.tls13_psk_selected=false;
        context->flags.tls13_psk_ke=false;
        context->tls13_psk_source=HTLS_TLS13_PSK_SOURCE_NONE;
        if((context->tls13_state!=NULL) && (context->tls13_state->psk_state!=NULL))
        {
            context->tls13_psk_length=0;
        }
    }
    if(psk_ke)
    {
        context->tls13_shared_secret_length=0;
        context->ec_named_curve=0;
        context->flags.tls13=true;
        context->negotiated_version=HTLS_VERSION_TLS13;
        return true;
    }
    size_t selected_key_share=context->tls13_key_share_count;
    for(size_t i=0; i<context->tls13_key_share_count; i++)
    {
        if(context->tls13_key_share_groups[i]==context->tls13_peer_group)
        {
            selected_key_share=i;
            break;
        }
    }
    if(selected_key_share>=context->tls13_key_share_count)
    {
        htls_set_error(context,HTLS_ERROR_PROTOCOL);
        return false;
    }
    if(HTLS_EC_GROUP_IS_HYBRID(context->tls13_peer_group))
    {
        if(!htls_tls13_hybrid_client_finish(context))
        {
            return false;
        }
        context->ec_named_curve=0;
        context->flags.tls13=true;
        context->negotiated_version=HTLS_VERSION_TLS13;
        return true;
    }
    if(htls_tls13_is_ffdhe_group(context->tls13_peer_group))
    {
        if(!htls_tls13_ffdhe_client_finish(context,context->tls13_peer_group))
        {
            return false;
        }
        context->ec_named_curve=0;
        context->flags.tls13=true;
        context->negotiated_version=HTLS_VERSION_TLS13;
        return true;
    }
    if(htls_tls13_is_gost_group(context->tls13_peer_group))
    {
        const hgost_curve_t *gost_curve=htls_gost_curve_from_tls13_group(context->tls13_peer_group);
        const uint8_t *private_key=context->tls13_key_share_private[selected_key_share];
        if((gost_curve==NULL) || (context->tls13_key_share_private_lengths[selected_key_share]!=gost_curve->bytes)
                || !hgost_ecdh(gost_curve,private_key,context->tls13_peer_public_key,context->tls13_shared_secret))
        {
            htls_set_error(context,HTLS_ERROR_DECRYPT);
            return false;
        }
        context->tls13_shared_secret_length=gost_curve->bytes;
        context->ec_named_curve=context->tls13_peer_group;
        context->flags.tls13=true;
        context->negotiated_version=HTLS_VERSION_TLS13;
        return true;
    }
    uint8_t compressed_peer[67];
    size_t compressed_peer_length=0;
    if(!htls_ec_public_compress(context->tls13_peer_group,context->tls13_peer_public_key,
                                context->tls13_peer_public_key_length,compressed_peer,&compressed_peer_length))
    {
        htls_set_error(context,HTLS_ERROR_DECRYPT);
        return false;
    }
    if(!htls_ec_shared_secret(context->tls13_peer_group,compressed_peer,
                              context->tls13_key_share_private[selected_key_share],
                              context->tls13_shared_secret,&context->tls13_shared_secret_length))
    {
        htls_set_error(context,HTLS_ERROR_DECRYPT);
        return false;
    }
    context->ec_named_curve=context->tls13_peer_group;
    context->flags.tls13=true;
    context->negotiated_version=HTLS_VERSION_TLS13;
    return true;
}

static bool htls_tls13_derive_server_handshake_keys(htls_context_t *context)
{
    if(!htls_tls13_derive_handshake_secrets(context,context->tls13_shared_secret,context->tls13_shared_secret_length))
    {
        return false;
    }
    if(!htls_tls13_install_traffic_keys(context,true,context->tls13_server_hs_secret,context->tls13_hash_length)
            || !htls_tls13_install_traffic_keys(context,false,context->tls13_client_hs_secret,context->tls13_hash_length))
    {
        return false;
    }
    context->read_sequence=0;
    context->write_sequence=0;
    context->flags.read_encrypted=true;
    context->flags.write_encrypted=true;
    if(context->flags.dtls13 && (context->dtls_state!=NULL))
    {
        context->dtls_state->dtls13_read_epoch=2;
        context->dtls_state->dtls13_write_epoch=2;
    }
    return true;
}

static bool htls_tls13_derive_client_handshake_keys(htls_context_t *context)
{
    if(!htls_tls13_derive_handshake_secrets(context,context->tls13_shared_secret,context->tls13_shared_secret_length))
    {
        return false;
    }
    if(!htls_tls13_install_traffic_keys(context,true,context->tls13_client_hs_secret,context->tls13_hash_length)
            || !htls_tls13_install_traffic_keys(context,false,context->tls13_server_hs_secret,context->tls13_hash_length))
    {
        return false;
    }
    context->read_sequence=0;
    context->write_sequence=0;
    context->flags.read_encrypted=true;
    context->flags.write_encrypted=true;
    if(context->flags.dtls13 && (context->dtls_state!=NULL))
    {
        context->dtls_state->dtls13_read_epoch=2;
        context->dtls_state->dtls13_write_epoch=2;
    }
    return true;
}

static bool htls_tls13_build_server_hello(htls_context_t *context,uint8_t *body,size_t capacity,size_t *body_length)
{
    htls_writer_t writer;
    htls_writer_init(&writer,body,capacity);
    htls_writer_u16(&writer,htls_handshake_wire_version(context,HTLS_VERSION_TLS12));
    htls_writer_bytes(&writer,context->server_random,sizeof(context->server_random));
    htls_writer_u8(&writer,(uint8_t)context->session_id_length);
    htls_writer_bytes(&writer,context->session_id,context->session_id_length);
    htls_writer_u16(&writer,context->cipher_suite);
    htls_writer_u8(&writer,0);
    uint8_t extensions[4096];
    htls_writer_t ext_writer;
    htls_writer_init(&ext_writer,extensions,sizeof(extensions));
    htls_writer_u16(&ext_writer,HTLS_EXTENSION_SUPPORTED_VERSIONS);
    htls_writer_u16(&ext_writer,2);
    htls_writer_u16(&ext_writer,htls_supported_version_wire(context,HTLS_VERSION_TLS13));
    if(context->flags.dtls13 && (context->dtls_state!=NULL) && context->dtls_state->flags.dtls13_peer_cid_offered)
    {
        htls_writer_u16(&ext_writer,HTLS_EXTENSION_CONNECTION_ID);
        htls_writer_u16(&ext_writer,(uint16_t)(1+context->dtls_state->dtls13_local_cid_length));
        htls_writer_u8(&ext_writer,(uint8_t)context->dtls_state->dtls13_local_cid_length);
        if(context->dtls_state->dtls13_local_cid_length>0)
        {
            htls_writer_bytes(&ext_writer,context->dtls_state->dtls13_local_cid,context->dtls_state->dtls13_local_cid_length);
        }
    }
    if(!context->flags.tls13_psk_ke)
    {
        const uint8_t *key_share_data=context->tls13_public_key;
        size_t key_share_length=context->tls13_public_key_length;
        if(HTLS_EC_GROUP_IS_HYBRID(context->tls13_peer_group))
        {
            htls_tls13_hybrid_state_t *state=(context->tls13_state!=NULL)?context->tls13_state->hybrid_state:NULL;
            if(state==NULL)
            {
                return false;
            }
            key_share_data=state->server_share;
            key_share_length=state->server_share_length;
#if HTLS_ENABLE_INTERNAL_TEST_API
            if(context->hybrid_test_mode==3)
            {
                key_share_length--;
            }
#endif
        }
        else if(htls_tls13_is_ffdhe_group(context->tls13_peer_group))
        {
            if((context->dh_state==NULL) || (context->dh_state->public_key_length==0))
            {
                return false;
            }
            key_share_data=context->dh_state->public_key;
            key_share_length=context->dh_state->public_key_length;
        }
        htls_writer_u16(&ext_writer,HTLS_EXTENSION_KEY_SHARE);
        htls_writer_u16(&ext_writer,(uint16_t)(4+key_share_length));
        htls_writer_u16(&ext_writer,context->tls13_peer_group);
        htls_writer_u16(&ext_writer,(uint16_t)key_share_length);
        htls_writer_bytes(&ext_writer,key_share_data,key_share_length);
    }
    if(context->flags.tls13_psk_selected)
    {
        htls_writer_u16(&ext_writer,HTLS_EXTENSION_PRE_SHARED_KEY);
        htls_writer_u16(&ext_writer,2);
        htls_writer_u16(&ext_writer,0);
    }
    if(!ext_writer.flags.ok)
    {
        return false;
    }
    htls_writer_u16(&writer,(uint16_t)ext_writer.htls_tls_length);
    htls_writer_bytes(&writer,extensions,ext_writer.htls_tls_length);
    if(!writer.flags.ok)
    {
        return false;
    }
    *body_length=writer.htls_tls_length;
    return true;
}

static bool htls_tls13_build_encrypted_extensions(htls_context_t *context,uint8_t *body,size_t capacity,size_t *body_length)
{
    uint8_t extensions[4096];
    htls_writer_t ext_writer;
    htls_writer_init(&ext_writer,extensions,sizeof(extensions));
    bool send_server_type=false;
    bool send_client_type=false;
    if(!htls_server_prepare_certificate_type_extensions(context,true,&send_server_type,&send_client_type))
    {
        return false;
    }
    if(context->flags.tls13_early_data_accepted)
    {
        htls_writer_u16(&ext_writer,HTLS_EXTENSION_EARLY_DATA);
        htls_writer_u16(&ext_writer,0);
    }
    if(send_server_type)
    {
        htls_server_write_certificate_type_extension(&ext_writer,HTLS_EXTENSION_SERVER_CERTIFICATE_TYPE,
                context->server_certificate_type);
    }
    if(send_client_type)
    {
        htls_server_write_certificate_type_extension(&ext_writer,HTLS_EXTENSION_CLIENT_CERTIFICATE_TYPE,
                context->client_certificate_type);
    }
    if(context->flags.peer_record_size_limit_set && (context->htls_tls_config.max_record_size!=0))
    {
        htls_writer_u16(&ext_writer,HTLS_EXTENSION_RECORD_SIZE_LIMIT);
        htls_writer_u16(&ext_writer,2);
        htls_writer_u16(&ext_writer,context->htls_tls_config.max_record_size);
    }
    if(context->alpn_protocol[0]!='\0')
    {
        size_t protocol_length=strlen(context->alpn_protocol);
        htls_writer_u16(&ext_writer,HTLS_EXTENSION_ALPN);
        htls_writer_u16(&ext_writer,(uint16_t)(3+protocol_length));
        htls_writer_u16(&ext_writer,(uint16_t)(1+protocol_length));
        htls_writer_u8(&ext_writer,(uint8_t)protocol_length);
        htls_writer_bytes(&ext_writer,(const uint8_t *)context->alpn_protocol,protocol_length);
    }
    if(context->flags.dtls && context->flags.dtls13 && context->flags.srtp_negotiated)
    {
        if(!htls_srtp_write_extension(&ext_writer,true,context))
        {
            return false;
        }
    }
    if(context->flags.quic && (context->htls_tls_config.quic_transport_parameters!=NULL)
            && (context->htls_tls_config.quic_transport_parameters_length>0)
            && (context->htls_tls_config.quic_transport_parameters_length<=0xFFFF))
    {
        htls_writer_u16(&ext_writer,HTLS_EXTENSION_QUIC_TRANSPORT_PARAMETERS);
        htls_writer_u16(&ext_writer,(uint16_t)context->htls_tls_config.quic_transport_parameters_length);
        htls_writer_bytes(&ext_writer,context->htls_tls_config.quic_transport_parameters,context->htls_tls_config.quic_transport_parameters_length);
    }
    if((context->tls13_state!=NULL) && context->tls13_state->ech_rejected
            && (context->htls_tls_config.ech_config!=NULL))
    {
        const htls_ech_server_config_t *ech_server=(const htls_ech_server_config_t *)context->htls_tls_config.ech_config;
        if(ech_server->count>0)
        {
            size_t config_count=ech_server->count;
            if(config_count>HTLS_ECH_CONFIG_MAX)
            {
                config_count=HTLS_ECH_CONFIG_MAX;
            }
            htls_ech_config_t *configs=(htls_ech_config_t *)hmalloc(sizeof(htls_ech_config_t)*config_count);
            uint8_t retry_configs[2048];
            size_t retry_configs_length=0;
            if(configs!=NULL)
            {
                for(size_t i=0; i<config_count; i++)
                {
                    configs[i]=ech_server->entries[i].config;
                }
                if(htls_ech_config_list_encode(configs,config_count,retry_configs,sizeof(retry_configs),&retry_configs_length))
                {
                    htls_writer_u16(&ext_writer,HTLS_EXTENSION_ENCRYPTED_CLIENT_HELLO);
                    htls_writer_u16(&ext_writer,(uint16_t)retry_configs_length);
                    htls_writer_bytes(&ext_writer,retry_configs,retry_configs_length);
                }
                htls_secure_zero(configs,sizeof(htls_ech_config_t)*config_count);
                hfree(configs);
            }
        }
    }
    if(!htls_custom_extension_build_message(context,HTLS_CUSTOM_EXTENSION_ENCRYPTED_EXTENSIONS,&ext_writer,true))
    {
        return false;
    }
    if(!ext_writer.flags.ok)
    {
        return false;
    }
    htls_writer_t writer;
    htls_writer_init(&writer,body,capacity);
    htls_writer_u16(&writer,(uint16_t)ext_writer.htls_tls_length);
    htls_writer_bytes(&writer,extensions,ext_writer.htls_tls_length);
    if(!writer.flags.ok)
    {
        return false;
    }
    *body_length=writer.htls_tls_length;
    return true;
}

static bool htls_tls13_parse_encrypted_extensions(htls_context_t *context,const uint8_t *body,size_t body_length)
{
    context->flags.srtp_negotiated=false;
    context->srtp_selected_profile=0;
    context->srtp_negotiated_mki_length=0;
    htls_reset_certificate_type_negotiation(context);
    if(context->flags.quic)
    {
        context->quic_peer_transport_parameters_length=0;
    }
    htls_reader_t reader;
    htls_reader_init(&reader,body,body_length);
    uint16_t extensions_length=htls_reader_u16(&reader);
    const uint8_t *extensions=htls_reader_bytes(&reader,extensions_length);
    if(!reader.flags.ok || (extensions==NULL))
    {
        htls_set_error(context,HTLS_ERROR_DECODE);
        return false;
    }
    htls_reader_t ext_reader;
    htls_reader_init(&ext_reader,extensions,extensions_length);
    uint16_t custom_seen[8];
    size_t custom_seen_count=0;
    bool has_quic_transport_parameters=false;
    bool has_server_type_extension=false;
    bool has_client_type_extension=false;
    while(ext_reader.htls_tls_offset+4<=ext_reader.htls_tls_length)
    {
        size_t extension_offset=ext_reader.htls_tls_offset;
        uint16_t ext_type=htls_reader_u16(&ext_reader);
        uint16_t ext_length=htls_reader_u16(&ext_reader);
        const uint8_t *ext_data=htls_reader_bytes(&ext_reader,ext_length);
        if(!ext_reader.flags.ok || (ext_data==NULL))
        {
            break;
        }
        if(htls_extension_duplicate_before(extensions,extension_offset,ext_type))
        {
            htls_set_error(context,HTLS_ERROR_ILLEGAL_PARAMETER);
            return false;
        }
        if(!htls_extension_offered(context,ext_type))
        {
            htls_set_error(context,HTLS_ERROR_UNSUPPORTED_EXTENSION);
            return false;
        }
        if(ext_type==HTLS_EXTENSION_EARLY_DATA)
        {
            if(ext_length!=0)
            {
                htls_set_error(context,HTLS_ERROR_ILLEGAL_PARAMETER);
                return false;
            }
            if(!context->flags.tls13_early_data_offered)
            {
                /* 客户端未提供0-RTT时服务端不得回送early_data。 */
                htls_set_error(context,HTLS_ERROR_UNSUPPORTED_EXTENSION);
                return false;
            }
            context->flags.tls13_early_data_accepted=true;
        }
        else if(ext_type==HTLS_EXTENSION_USE_SRTP)
        {
            if(!context->flags.dtls || context->flags.quic)
            {
                htls_set_error(context,HTLS_ERROR_ILLEGAL_PARAMETER);
                return false;
            }
            if(!htls_srtp_parse_response(context,ext_data,ext_length))
            {
                return false;
            }
        }
        else if((ext_type==HTLS_EXTENSION_SERVER_CERTIFICATE_TYPE)
                || (ext_type==HTLS_EXTENSION_CLIENT_CERTIFICATE_TYPE))
        {
            if(!htls_client_parse_certificate_type_extension(context,ext_type,ext_data,ext_length))
            {
                return false;
            }
            if(ext_type==HTLS_EXTENSION_SERVER_CERTIFICATE_TYPE)
            {
                has_server_type_extension=true;
            }
            else
            {
                has_client_type_extension=true;
            }
        }
        else if((ext_type==HTLS_EXTENSION_QUIC_TRANSPORT_PARAMETERS) && context->flags.quic)
        {
            if(ext_length>sizeof(context->quic_peer_transport_parameters))
            {
                htls_set_error(context,HTLS_ERROR_ILLEGAL_PARAMETER);
                return false;
            }
            memcpy(context->quic_peer_transport_parameters,ext_data,ext_length);
            context->quic_peer_transport_parameters_length=ext_length;
            has_quic_transport_parameters=true;
        }
        else if(ext_type==HTLS_EXTENSION_ENCRYPTED_CLIENT_HELLO)
        {
            if((context->tls13_state==NULL) || !context->tls13_state->ech_offered
                    || context->tls13_state->ech_accepted)
            {
                htls_set_error(context,HTLS_ERROR_PROTOCOL);
                return false;
            }
            htls_ech_config_t *retry_configs=(htls_ech_config_t *)hmalloc(sizeof(htls_ech_config_t)*HTLS_ECH_CONFIG_MAX);
            if(retry_configs==NULL)
            {
                htls_set_error(context,HTLS_ERROR_INTERNAL);
                return false;
            }
            size_t retry_config_count=0;
            bool retry_ok=htls_ech_config_list_parse(ext_data,ext_length,retry_configs,HTLS_ECH_CONFIG_MAX,&retry_config_count);
            htls_secure_zero(retry_configs,sizeof(htls_ech_config_t)*HTLS_ECH_CONFIG_MAX);
            hfree(retry_configs);
            if(!retry_ok)
            {
                htls_set_error(context,HTLS_ERROR_DECODE);
                return false;
            }
            htls_ech_handshake_state_t *ech_state=htls_ech_state_get(context,true);
            if((ech_state==NULL) || (ech_state->retry_configs!=NULL))
            {
                htls_set_error(context,HTLS_ERROR_PROTOCOL);
                return false;
            }
            ech_state->retry_configs=(uint8_t *)hmalloc(ext_length);
            if(ech_state->retry_configs==NULL)
            {
                htls_set_error(context,HTLS_ERROR_INTERNAL);
                return false;
            }
            memcpy(ech_state->retry_configs,ext_data,ext_length);
            ech_state->retry_configs_length=ext_length;
            context->tls13_state->ech_rejected=true;
        }
        else if(ext_type==HTLS_EXTENSION_RECORD_SIZE_LIMIT)
        {
            if(ext_length!=2)
            {
                htls_set_error(context,HTLS_ERROR_ILLEGAL_PARAMETER);
                return false;
            }
            uint16_t limit=(uint16_t)(((uint16_t)ext_data[0]<<8)|ext_data[1]);
            if((limit<64) || (limit>HTLS_MAX_PLAINTEXT))
            {
                htls_set_error(context,HTLS_ERROR_ILLEGAL_PARAMETER);
                return false;
            }
            context->peer_max_record_size=limit;
            context->flags.peer_record_size_limit_set=true;
        }
        else if(ext_type==HTLS_EXTENSION_SERVER_NAME)
        {
            if(ext_length!=0)
            {
                htls_set_error(context,HTLS_ERROR_ILLEGAL_PARAMETER);
                return false;
            }
        }
        else if(ext_type==HTLS_EXTENSION_ALPN)
        {
            if(!htls_parse_alpn_selection(context,ext_data,ext_length))
            {
                return false;
            }
        }
        else
        {
            if(!htls_server_extension_check(context,ext_type,HTLS_EXTENSION_MESSAGE_TLS13_ENCRYPTED_EXTENSIONS))
            {
                return false;
            }
            if(htls_custom_extension_registered(context,HTLS_CUSTOM_EXTENSION_ENCRYPTED_EXTENSIONS,ext_type)
                    && !htls_custom_extension_offered(context,ext_type))
            {
                htls_set_error(context,HTLS_ERROR_ILLEGAL_PARAMETER);
                return false;
            }
            int custom_result=htls_custom_extension_parse_message(context,HTLS_CUSTOM_EXTENSION_ENCRYPTED_EXTENSIONS,ext_type,ext_data,ext_length);
            if(custom_result<0)
            {
                htls_set_error(context,HTLS_ERROR_PROTOCOL);
                return false;
            }
            if(custom_result>0)
            {
                for(size_t i=0;i<custom_seen_count;i++)
                {
                    if(custom_seen[i]==ext_type)
                    {
                        htls_set_error(context,HTLS_ERROR_PROTOCOL);
                        return false;
                    }
                }
                if(custom_seen_count<sizeof(custom_seen)/sizeof(custom_seen[0]))
                {
                    custom_seen[custom_seen_count++]=ext_type;
                }
            }
        }
    }
    if(!htls_extensions_finish(context,&ext_reader,&reader))
    {
        return false;
    }
    htls_client_finalize_certificate_types(context,has_server_type_extension,has_client_type_extension);
    if(context->flags.quic && !has_quic_transport_parameters)
    {
        htls_set_error(context,HTLS_ERROR_MISSING_EXTENSION);
        return false;
    }
    if((context->htls_tls_role==HTLS_ROLE_CLIENT) && context->flags.dtls
            && (context->srtp_profile_count>0) && !context->flags.srtp_negotiated)
    {
        htls_set_error(context,HTLS_ERROR_INSUFFICIENT_SECURITY);
        return false;
    }
    return true;
}

#if HTLS_ENABLE_INTERNAL_TEST_API
bool htls_internal_test_srtp_build_offer(const htls_context_t *context,uint8_t *output,size_t capacity,size_t *length)
{
    return htls_srtp_build_offer(context,output,capacity,length);
}
bool htls_internal_test_srtp_build_response(const htls_context_t *context,uint8_t *output,size_t capacity,size_t *length)
{
    return htls_srtp_build_response(context,output,capacity,length);
}
bool htls_internal_test_srtp_parse_offer(htls_context_t *context,const uint8_t *data,size_t length)
{
    return htls_srtp_parse_offer(context,data,length);
}
bool htls_internal_test_srtp_parse_response(htls_context_t *context,const uint8_t *data,size_t length)
{
    return htls_srtp_parse_response(context,data,length);
}
bool htls_internal_test_parse_encrypted_extensions(htls_context_t *context,const uint8_t *body,size_t body_length)
{
    return htls_tls13_parse_encrypted_extensions(context,body,body_length);
}

bool htls_internal_test_parse_tls13_client_hello(htls_context_t *context,const uint8_t *body,size_t body_length)
{
    return htls_tls13_parse_client_hello(context,body,body_length);
}

void htls_internal_test_set_offered_cipher_suites(htls_context_t *context,const uint16_t *suites,size_t count)
{
    if(context==NULL)
    {
        return;
    }
    size_t limit=sizeof(context->offered_cipher_suites)/sizeof(context->offered_cipher_suites[0]);
    if(count>limit)
    {
        count=limit;
    }
    for(size_t i=0; i<count; i++)
    {
        context->offered_cipher_suites[i]=suites[i];
    }
    context->offered_cipher_suite_count=count;
}

bool htls_internal_test_parse_client_hello(htls_context_t *context,const uint8_t *body,size_t body_length)
{
    return htls_parse_client_hello(context,body,body_length);
}

bool htls_internal_test_parse_server_hello(htls_context_t *context,const uint8_t *body,size_t body_length)
{
    return htls_parse_server_hello(context,body,body_length);
}

bool htls_internal_test_parse_tls13_server_hello(htls_context_t *context,const uint8_t *body,size_t body_length)
{
    return htls_tls13_parse_server_hello(context,body,body_length);
}

bool htls_internal_test_parse_tls13_certificate_request(htls_context_t *context,const uint8_t *body,size_t body_length)
{
    return htls_tls13_parse_certificate_request(context,body,body_length);
}

bool htls_internal_test_parse_tls13_certificate_verify(htls_context_t *context,const uint8_t *body,size_t body_length)
{
    return htls_tls13_parse_certificate_verify(context,body,body_length);
}

bool htls_internal_test_parse_tls13_client_certificate_verify(htls_context_t *context,const uint8_t *body,size_t body_length)
{
    return htls_tls13_parse_client_certificate_verify(context,body,body_length);
}

bool htls_internal_test_parse_certificate_status(htls_context_t *context,const uint8_t *body,size_t body_length)
{
    return htls_parse_certificate_status(context,body,body_length);
}

void htls_internal_test_mark_extension_offered(htls_context_t *context,uint16_t type)
{
    if(context!=NULL)
    {
        (void)htls_offered_extension_add(context,type);
    }
}

bool htls_internal_test_parse_server_key_exchange(htls_context_t *context,const uint8_t *body,size_t body_length)
{
    return htls_parse_server_key_exchange(context,body,body_length);
}

bool htls_internal_test_parse_client_key_exchange(htls_context_t *context,const uint8_t *body,size_t body_length)
{
    return htls_parse_client_key_exchange(context,body,body_length);
}

void htls_internal_test_set_peer_point_formats(htls_context_t *context,bool formats_set,bool uncompressed,bool compressed)
{
    if(context!=NULL)
    {
        context->peer_point_formats_set=formats_set;
        context->peer_supports_uncompressed=uncompressed;
        context->peer_supports_compressed=compressed;
    }
}

void htls_internal_test_set_local_point_formats(htls_context_t *context,bool formats_set,bool uncompressed,bool compressed)
{
    if(context!=NULL)
    {
        context->local_point_formats_set=formats_set;
        context->local_supports_uncompressed=uncompressed;
        context->local_supports_compressed=compressed;
    }
}

bool htls_internal_test_hrr_group_allowed(uint16_t group)
{
    return htls_tls13_hrr_group_allowed(group);
}

bool htls_internal_test_dtls13_send_ticket(htls_context_t *context)
{
    if((context==NULL) || !context->flags.dtls13)
    {
        return false;
    }
    return htls_tls13_send_new_session_ticket(context)!=HTLS_ERROR;
}

bool htls_internal_test_tls13_external_psk_binder(htls_context_t *context,const uint8_t *body,size_t body_length,size_t prefix_length,
        const uint8_t *psk,size_t psk_length,uint8_t *binder,size_t *binder_length)
{
    if((context==NULL) || (body==NULL) || (psk==NULL) || (binder==NULL) || (binder_length==NULL))
    {
        return false;
    }
    uint8_t transcript_hash[HTLS_MAX_HASH_LENGTH];
    size_t transcript_hash_length=0;
    if(!htls_tls13_client_hello_prefix_hash(context,HTLS_PRF_SHA256,body,body_length,prefix_length,
                                             transcript_hash,&transcript_hash_length))
    {
        return false;
    }
    *binder_length=transcript_hash_length;
    return htls_tls13_binder_from_hash(context->flags.dtls13,HTLS_PRF_SHA256,psk,psk_length,
                                       transcript_hash,transcript_hash_length,"ext binder",binder);
}
#endif

static void htls_tls13_set_client_signature_algorithms(htls_context_t *context,const uint8_t *data,size_t length)
{
    bool supports_rsa_sign=false;
    bool supports_ecdsa_sign=false;
    bool supports_rsa_sha256=false;
    bool supports_rsa_sha384=false;
    bool supports_rsa_sha512=false;
    bool supports_rsa_pss_sha256=false;
    bool supports_rsa_pss_sha384=false;
    bool supports_rsa_pss_sha512=false;
    bool supports_rsa_pss_pss_sha256=false;
    bool supports_rsa_pss_pss_sha384=false;
    bool supports_rsa_pss_pss_sha512=false;
    bool supports_ecdsa_sha256=false;
    bool supports_ecdsa_sha384=false;
    bool supports_ecdsa_sha512=false;
    bool supports_ed25519=false;
    bool supports_ed448=false;
    for(size_t i=0; (i+1)<length; i+=2)
    {
        uint16_t algorithm=(uint16_t)(((uint16_t)data[i]<<8)|data[i+1]);
        switch(algorithm)
        {
        case HTLS_SIGNATURE_ALGORITHM_RSA_SHA256: supports_rsa_sign=true; supports_rsa_sha256=true; break;
        case HTLS_SIGNATURE_ALGORITHM_RSA_SHA384: supports_rsa_sign=true; supports_rsa_sha384=true; break;
        case HTLS_SIGNATURE_ALGORITHM_RSA_SHA512: supports_rsa_sign=true; supports_rsa_sha512=true; break;
        case HTLS_SIGNATURE_ALGORITHM_RSA_PSS_RSAE_SHA256: supports_rsa_sign=true; supports_rsa_pss_sha256=true; break;
        case HTLS_SIGNATURE_ALGORITHM_RSA_PSS_RSAE_SHA384: supports_rsa_sign=true; supports_rsa_pss_sha384=true; break;
        case HTLS_SIGNATURE_ALGORITHM_RSA_PSS_RSAE_SHA512: supports_rsa_sign=true; supports_rsa_pss_sha512=true; break;
        case HTLS_SIGNATURE_ALGORITHM_RSA_PSS_PSS_SHA256: supports_rsa_sign=true; supports_rsa_pss_pss_sha256=true; break;
        case HTLS_SIGNATURE_ALGORITHM_RSA_PSS_PSS_SHA384: supports_rsa_sign=true; supports_rsa_pss_pss_sha384=true; break;
        case HTLS_SIGNATURE_ALGORITHM_RSA_PSS_PSS_SHA512: supports_rsa_sign=true; supports_rsa_pss_pss_sha512=true; break;
        case HTLS_SIGNATURE_ALGORITHM_ECDSA_SHA256: supports_ecdsa_sign=true; supports_ecdsa_sha256=true; break;
        case HTLS_SIGNATURE_ALGORITHM_ECDSA_SHA384: supports_ecdsa_sign=true; supports_ecdsa_sha384=true; break;
        case HTLS_SIGNATURE_ALGORITHM_ECDSA_SHA512: supports_ecdsa_sign=true; supports_ecdsa_sha512=true; break;
        case HTLS_SIGNATURE_ALGORITHM_ECDSA_BRAINPOOLP256R1TLS13_SHA256: supports_ecdsa_sign=true; supports_ecdsa_sha256=true; break;
        case HTLS_SIGNATURE_ALGORITHM_ECDSA_BRAINPOOLP384R1TLS13_SHA384: supports_ecdsa_sign=true; supports_ecdsa_sha384=true; break;
        case HTLS_SIGNATURE_ALGORITHM_ECDSA_BRAINPOOLP512R1TLS13_SHA512: supports_ecdsa_sign=true; supports_ecdsa_sha512=true; break;
        case HTLS_SIGNATURE_ALGORITHM_ED25519: supports_ecdsa_sign=true; supports_ed25519=true; break;
        case HTLS_SIGNATURE_ALGORITHM_ED448: supports_ecdsa_sign=true; supports_ed448=true; break;
        default: break;
        }
    }
    context->flags.client_certificate_rsa_allowed=supports_rsa_sign && supports_rsa_sha256;
    context->flags.client_certificate_rsa_sha1_allowed=false;
    context->flags.client_certificate_rsa_sha384_allowed=supports_rsa_sign && supports_rsa_sha384;
    context->flags.client_certificate_rsa_sha512_allowed=supports_rsa_sign && supports_rsa_sha512;
    context->flags.client_certificate_rsa_pss_sha256_allowed=supports_rsa_sign && supports_rsa_pss_sha256;
    context->flags.client_certificate_rsa_pss_sha384_allowed=supports_rsa_sign && supports_rsa_pss_sha384;
    context->flags.client_certificate_rsa_pss_sha512_allowed=supports_rsa_sign && supports_rsa_pss_sha512;
    context->flags.client_certificate_rsa_pss_pss_sha256_allowed=supports_rsa_sign && supports_rsa_pss_pss_sha256;
    context->flags.client_certificate_rsa_pss_pss_sha384_allowed=supports_rsa_sign && supports_rsa_pss_pss_sha384;
    context->flags.client_certificate_rsa_pss_pss_sha512_allowed=supports_rsa_sign && supports_rsa_pss_pss_sha512;
    context->flags.client_certificate_ecdsa_sha1_allowed=false;
    context->flags.client_certificate_ecdsa_sha256_allowed=supports_ecdsa_sign && supports_ecdsa_sha256;
    context->flags.client_certificate_ecdsa_sha384_allowed=supports_ecdsa_sign && supports_ecdsa_sha384;
    context->flags.client_certificate_ecdsa_sha512_allowed=supports_ecdsa_sign && supports_ecdsa_sha512;
    context->flags.client_certificate_ecdsa_allowed=context->flags.client_certificate_ecdsa_sha256_allowed
                                              || context->flags.client_certificate_ecdsa_sha384_allowed
                                              || context->flags.client_certificate_ecdsa_sha512_allowed;
    context->flags.client_certificate_ed25519_allowed=supports_ecdsa_sign && supports_ed25519;
    context->flags.client_certificate_ed448_allowed=supports_ecdsa_sign && supports_ed448;
}

static bool htls_tls13_build_certificate_request(htls_context_t *context,uint8_t *body,size_t capacity,size_t *body_length)
{
    uint8_t extensions[1024];
    htls_writer_t ext_writer;
    htls_writer_init(&ext_writer,extensions,sizeof(extensions));
    bool gost_request=htls_gost_context_selected_suite(context);
    if(gost_request)
    {
        /* GOST profile仅通告RFC 9367 GOST签名方案。 */
        htls_writer_u16(&ext_writer,HTLS_EXTENSION_SIGNATURE_ALGORITHMS);
        htls_writer_u16(&ext_writer,16);
        htls_writer_u16(&ext_writer,14);
        for(size_t i=0; i<7; i++)
        {
            htls_writer_u16(&ext_writer,(uint16_t)(HTLS_SIGNATURE_SCHEME_GOST_2012_256A+i));
        }
        htls_writer_u16(&ext_writer,HTLS_EXTENSION_SIGNATURE_ALGORITHMS_CERT);
        htls_writer_u16(&ext_writer,16);
        htls_writer_u16(&ext_writer,14);
        for(size_t i=0; i<7; i++)
        {
            htls_writer_u16(&ext_writer,(uint16_t)(HTLS_SIGNATURE_SCHEME_GOST_2012_256A+i));
        }
    }
    else
    {
        uint16_t stateful_scheme_count=(uint16_t)(sizeof(htls_hsm_stateful_tls_schemes)/sizeof(htls_hsm_stateful_tls_schemes[0]));
        uint16_t signature_list_length=(uint16_t)(64U+2U*stateful_scheme_count);
        uint16_t cert_signature_list_length=(uint16_t)(58U+2U*stateful_scheme_count);
        htls_writer_u16(&ext_writer,HTLS_EXTENSION_SIGNATURE_ALGORITHMS);
        htls_writer_u16(&ext_writer,(uint16_t)(2U+signature_list_length));
        htls_writer_u16(&ext_writer,signature_list_length);
        htls_writer_u16(&ext_writer,HTLS_SIGNATURE_ALGORITHM_RSA_PSS_RSAE_SHA256);
        htls_writer_u16(&ext_writer,HTLS_SIGNATURE_ALGORITHM_RSA_PSS_RSAE_SHA384);
        htls_writer_u16(&ext_writer,HTLS_SIGNATURE_ALGORITHM_RSA_PSS_RSAE_SHA512);
        htls_writer_u16(&ext_writer,HTLS_SIGNATURE_ALGORITHM_RSA_PSS_PSS_SHA256);
        htls_writer_u16(&ext_writer,HTLS_SIGNATURE_ALGORITHM_RSA_PSS_PSS_SHA384);
        htls_writer_u16(&ext_writer,HTLS_SIGNATURE_ALGORITHM_RSA_PSS_PSS_SHA512);
        htls_writer_u16(&ext_writer,HTLS_SIGNATURE_ALGORITHM_RSA_SHA256);
        htls_writer_u16(&ext_writer,HTLS_SIGNATURE_ALGORITHM_RSA_SHA384);
        htls_writer_u16(&ext_writer,HTLS_SIGNATURE_ALGORITHM_RSA_SHA512);
        htls_writer_u16(&ext_writer,HTLS_SIGNATURE_ALGORITHM_ECDSA_SHA256);
        htls_writer_u16(&ext_writer,HTLS_SIGNATURE_ALGORITHM_ECDSA_SHA384);
        htls_writer_u16(&ext_writer,HTLS_SIGNATURE_ALGORITHM_ECDSA_SHA512);
        htls_writer_u16(&ext_writer,HTLS_SIGNATURE_ALGORITHM_ECDSA_BRAINPOOLP256R1TLS13_SHA256);
        htls_writer_u16(&ext_writer,HTLS_SIGNATURE_ALGORITHM_ECDSA_BRAINPOOLP384R1TLS13_SHA384);
        htls_writer_u16(&ext_writer,HTLS_SIGNATURE_ALGORITHM_ECDSA_BRAINPOOLP512R1TLS13_SHA512);
        htls_writer_u16(&ext_writer,HTLS_SIGNATURE_ALGORITHM_ED25519);
        htls_writer_u16(&ext_writer,HTLS_SIGNATURE_ALGORITHM_ED448);
        for(size_t i=0; i<(sizeof(htls_tls13_default_pq_signature_algorithms)/sizeof(htls_tls13_default_pq_signature_algorithms[0])); i++)
        {
            htls_writer_u16(&ext_writer,htls_tls13_default_pq_signature_algorithms[i]);
        }
        for(size_t i=0; i<(sizeof(htls_hsm_stateful_tls_schemes)/sizeof(htls_hsm_stateful_tls_schemes[0])); i++)
        {
            htls_writer_u16(&ext_writer,htls_hsm_stateful_tls_schemes[i]);
        }
        htls_writer_u16(&ext_writer,HTLS_EXTENSION_SIGNATURE_ALGORITHMS_CERT);
        htls_writer_u16(&ext_writer,(uint16_t)(2U+cert_signature_list_length));
        htls_writer_u16(&ext_writer,cert_signature_list_length);
        htls_writer_u16(&ext_writer,HTLS_SIGNATURE_ALGORITHM_RSA_PSS_RSAE_SHA256);
        htls_writer_u16(&ext_writer,HTLS_SIGNATURE_ALGORITHM_RSA_PSS_RSAE_SHA384);
        htls_writer_u16(&ext_writer,HTLS_SIGNATURE_ALGORITHM_RSA_PSS_RSAE_SHA512);
        htls_writer_u16(&ext_writer,HTLS_SIGNATURE_ALGORITHM_RSA_PSS_PSS_SHA256);
        htls_writer_u16(&ext_writer,HTLS_SIGNATURE_ALGORITHM_RSA_PSS_PSS_SHA384);
        htls_writer_u16(&ext_writer,HTLS_SIGNATURE_ALGORITHM_RSA_PSS_PSS_SHA512);
        htls_writer_u16(&ext_writer,HTLS_SIGNATURE_ALGORITHM_RSA_SHA256);
        htls_writer_u16(&ext_writer,HTLS_SIGNATURE_ALGORITHM_RSA_SHA384);
        htls_writer_u16(&ext_writer,HTLS_SIGNATURE_ALGORITHM_RSA_SHA512);
        htls_writer_u16(&ext_writer,HTLS_SIGNATURE_ALGORITHM_ECDSA_SHA256);
        htls_writer_u16(&ext_writer,HTLS_SIGNATURE_ALGORITHM_ECDSA_SHA384);
        htls_writer_u16(&ext_writer,HTLS_SIGNATURE_ALGORITHM_ECDSA_SHA512);
        htls_writer_u16(&ext_writer,HTLS_SIGNATURE_ALGORITHM_ED25519);
        htls_writer_u16(&ext_writer,HTLS_SIGNATURE_ALGORITHM_ED448);
        for(size_t i=0; i<(sizeof(htls_tls13_default_pq_signature_algorithms)/sizeof(htls_tls13_default_pq_signature_algorithms[0])); i++)
        {
            htls_writer_u16(&ext_writer,htls_tls13_default_pq_signature_algorithms[i]);
        }
        for(size_t i=0; i<(sizeof(htls_hsm_stateful_tls_schemes)/sizeof(htls_hsm_stateful_tls_schemes[0])); i++)
        {
            htls_writer_u16(&ext_writer,htls_hsm_stateful_tls_schemes[i]);
        }
    }
    if(context->flags.tls13_peer_zlib_cert)
    {
        htls_writer_u16(&ext_writer,HTLS_EXTENSION_COMPRESS_CERTIFICATE);
        htls_writer_u16(&ext_writer,3);
        htls_writer_u8(&ext_writer,2);
        htls_writer_u16(&ext_writer,1);
    }
    if((context->htls_tls_config.client_trust_anchors!=NULL) && (context->htls_tls_config.client_trust_anchor_count>0))
    {
        uint8_t authorities[2048];
        htls_writer_t authority_writer;
        htls_writer_init(&authority_writer,authorities,sizeof(authorities));
        for(size_t i=0; i<context->htls_tls_config.client_trust_anchor_count; i++)
        {
            const htls_certificate_t *anchor=&context->htls_tls_config.client_trust_anchors[i];
            if((anchor->der==NULL) || (anchor->length==0))
            {
                continue;
            }
            hasn1_file_pem_object_t certificate_object;
            if(!hasn1_file_pem_parse_object(anchor->der,anchor->length,"CERTIFICATE",&certificate_object,NULL,NULL)
                    || (certificate_object.type!=HASN1_FILE_PEM_OBJECT_TYPE_CERTIFICATE))
            {
                continue;
            }
            const hasn1_file_pem_slice_t *subject=&certificate_object.data.certificate.subject;
            if((subject->data==NULL) || (subject->length==0) || (subject->length>0xFFFF))
            {
                continue;
            }
            htls_writer_u16(&authority_writer,(uint16_t)subject->length);
            htls_writer_bytes(&authority_writer,subject->data,subject->length);
            if(!authority_writer.flags.ok)
            {
                break;
            }
        }
        if(authority_writer.htls_tls_length>0)
        {
            htls_writer_u16(&ext_writer,HTLS_EXTENSION_CERTIFICATE_AUTHORITIES);
            htls_writer_u16(&ext_writer,(uint16_t)(2+authority_writer.htls_tls_length));
            htls_writer_u16(&ext_writer,(uint16_t)authority_writer.htls_tls_length);
            htls_writer_bytes(&ext_writer,authorities,authority_writer.htls_tls_length);
        }
    }
    if(!ext_writer.flags.ok)
    {
        return false;
    }
    htls_writer_t writer;
    htls_writer_init(&writer,body,capacity);
    if(context->flags.tls13_pha_active && (context->tls13_state!=NULL) && (context->tls13_state->pha_context_length>0))
    {
        htls_writer_u8(&writer,(uint8_t)context->tls13_state->pha_context_length);
        htls_writer_bytes(&writer,context->tls13_state->pha_context,context->tls13_state->pha_context_length);
    }
    else
    {
        htls_writer_u8(&writer,0);
    }
    htls_writer_u16(&writer,(uint16_t)ext_writer.htls_tls_length);
    htls_writer_bytes(&writer,extensions,ext_writer.htls_tls_length);
    if(!writer.flags.ok)
    {
        return false;
    }
    *body_length=writer.htls_tls_length;
    return true;
}

static bool htls_tls13_parse_certificate_request(htls_context_t *context,const uint8_t *body,size_t body_length)
{
    if(context->flags.client_certificate_type_mismatch)
    {
        htls_set_error(context,HTLS_ERROR_WRONG_CERTIFICATE_TYPE);
        return false;
    }
    htls_reader_t reader;
    htls_reader_init(&reader,body,body_length);
    uint8_t request_context_length=htls_reader_u8(&reader);
    const uint8_t *request_context=htls_reader_bytes(&reader,request_context_length);
    uint16_t extensions_length=htls_reader_u16(&reader);
    const uint8_t *extensions=htls_reader_bytes(&reader,extensions_length);
    if(!reader.flags.ok || ((request_context_length>0) && (request_context==NULL)) || (extensions==NULL))
    {
        htls_set_error(context,HTLS_ERROR_DECODE);
        return false;
    }
    if((request_context_length!=0)
            && !((context->tls13_state!=NULL)
                && (context->tls13_state->pha_context_length==request_context_length)
                && (memcmp(context->tls13_state->pha_context,request_context,request_context_length)==0)))
    {
        /* 初始握手的CertificateRequest context必须为空。 */
        htls_set_error(context,HTLS_ERROR_PROTOCOL);
        return false;
    }
    context->flags.client_certificate_ca_allowed=true;
    context->flags.client_certificate_requested=true;
    context->tls13_client_cert_sig_alg_count=0;
    context->flags.tls13_client_cert_sig_algs_set=false;
    context->flags.tls13_client_cert_zlib=false;
    context->tls13_peer_sig_alg_count=0;
    htls_reader_t ext_reader;
    htls_reader_init(&ext_reader,extensions,extensions_length);
    while(ext_reader.htls_tls_offset+4<=ext_reader.htls_tls_length)
    {
        size_t extension_offset=ext_reader.htls_tls_offset;
        uint16_t ext_type=htls_reader_u16(&ext_reader);
        uint16_t ext_length=htls_reader_u16(&ext_reader);
        const uint8_t *ext_data=htls_reader_bytes(&ext_reader,ext_length);
        if(!ext_reader.flags.ok || (ext_data==NULL))
        {
            break;
        }
        if(htls_extension_duplicate_before(extensions,extension_offset,ext_type))
        {
            htls_set_error(context,HTLS_ERROR_ILLEGAL_PARAMETER);
            return false;
        }
        if(ext_type==HTLS_EXTENSION_SIGNATURE_ALGORITHMS)
        {
            htls_reader_t alg_reader;
            htls_reader_init(&alg_reader,ext_data,ext_length);
            uint16_t list_length=htls_reader_u16(&alg_reader);
            if(!alg_reader.flags.ok || !htls_extension_vector_valid(list_length,ext_length,2,2)
                    || (list_length<2))
            {
                htls_set_error(context,HTLS_ERROR_DECODE);
                return false;
            }
            const uint8_t *list=htls_reader_bytes(&alg_reader,list_length);
            if(!alg_reader.flags.ok || (list==NULL)
                    || (alg_reader.htls_tls_offset!=alg_reader.htls_tls_length))
            {
                htls_set_error(context,HTLS_ERROR_DECODE);
                return false;
            }
            htls_tls13_set_client_signature_algorithms(context,list,list_length);
            for(size_t i=0; (i+1)<list_length; i+=2)
            {
                htls_tls13_add_peer_sig_alg(context,(uint16_t)(((uint16_t)list[i]<<8)|list[i+1]));
            }
        }
        else if(ext_type==HTLS_EXTENSION_SIGNATURE_ALGORITHMS_CERT)
        {
            htls_reader_t cert_alg_reader;
            htls_reader_init(&cert_alg_reader,ext_data,ext_length);
            uint16_t list_length=htls_reader_u16(&cert_alg_reader);
            if(!cert_alg_reader.flags.ok || !htls_extension_vector_valid(list_length,ext_length,2,2)
                    || (list_length<2))
            {
                htls_set_error(context,HTLS_ERROR_DECODE);
                return false;
            }
            const uint8_t *list=htls_reader_bytes(&cert_alg_reader,list_length);
            if(!cert_alg_reader.flags.ok || (list==NULL)
                    || (cert_alg_reader.htls_tls_offset!=cert_alg_reader.htls_tls_length))
            {
                htls_set_error(context,HTLS_ERROR_DECODE);
                return false;
            }
            context->tls13_client_cert_sig_alg_count=0;
            for(size_t i=0; (i+1)<list_length; i+=2)
            {
                if(context->tls13_client_cert_sig_alg_count<sizeof(context->tls13_client_cert_sig_algs)/sizeof(context->tls13_client_cert_sig_algs[0]))
                {
                    context->tls13_client_cert_sig_algs[context->tls13_client_cert_sig_alg_count++]=(uint16_t)(((uint16_t)list[i]<<8)|list[i+1]);
                }
            }
            context->flags.tls13_client_cert_sig_algs_set=(context->tls13_client_cert_sig_alg_count>0);
        }
        else if(ext_type==HTLS_EXTENSION_COMPRESS_CERTIFICATE)
        {
            htls_reader_t comp_reader;
            htls_reader_init(&comp_reader,ext_data,ext_length);
            uint8_t algorithms_length=htls_reader_u8(&comp_reader);
            if(!comp_reader.flags.ok || !htls_extension_vector_valid(algorithms_length,ext_length,1,2)
                    || (algorithms_length==0))
            {
                htls_set_error(context,HTLS_ERROR_DECODE);
                return false;
            }
            const uint8_t *algorithms=htls_reader_bytes(&comp_reader,algorithms_length);
            if(!comp_reader.flags.ok || (algorithms==NULL)
                    || (comp_reader.htls_tls_offset!=comp_reader.htls_tls_length))
            {
                htls_set_error(context,HTLS_ERROR_DECODE);
                return false;
            }
            for(size_t i=0; (i+1)<algorithms_length; i+=2)
            {
                if(((uint16_t)(((uint16_t)algorithms[i]<<8)|algorithms[i+1]))==1)
                {
                    context->flags.tls13_client_cert_zlib=true;
                }
            }
        }
        else if(ext_type==HTLS_EXTENSION_CERTIFICATE_AUTHORITIES)
        {
            htls_reader_t authority_reader;
            htls_reader_init(&authority_reader,ext_data,ext_length);
            uint16_t authorities_length=htls_reader_u16(&authority_reader);
            const uint8_t *authorities=htls_reader_bytes(&authority_reader,authorities_length);
            if(!authority_reader.flags.ok || !htls_extension_vector_valid(authorities_length,ext_length,2,0)
                    || (authorities==NULL) || (authorities_length==0))
            {
                htls_set_error(context,HTLS_ERROR_DECODE);
                return false;
            }
            const uint8_t *client_certificate=context->htls_tls_config.certificate;
            size_t client_certificate_length=context->htls_tls_config.certificate_length;
            if((context->htls_tls_config.certificate_chain!=NULL) && (context->htls_tls_config.certificate_chain_count>0))
            {
                client_certificate=context->htls_tls_config.certificate_chain[0].der;
                client_certificate_length=context->htls_tls_config.certificate_chain[0].length;
            }
            bool ca_allowed=false;
            const uint8_t *issuer_data=NULL;
            size_t issuer_length=0;
            if((client_certificate!=NULL) && (client_certificate_length>0))
            {
                hasn1_file_pem_object_t client_certificate_object;
                if(hasn1_file_pem_parse_object(client_certificate,client_certificate_length,"CERTIFICATE",&client_certificate_object,NULL,NULL)
                        && (client_certificate_object.type==HASN1_FILE_PEM_OBJECT_TYPE_CERTIFICATE))
                {
                    issuer_data=client_certificate_object.data.certificate.issuer.data;
                    issuer_length=client_certificate_object.data.certificate.issuer.length;
                }
            }
            size_t offset=0;
            while(offset<authorities_length)
            {
                if((offset+2)>authorities_length)
                {
                    htls_set_error(context,HTLS_ERROR_DECODE);
                    return false;
                }
                uint16_t name_length=(uint16_t)(((uint16_t)authorities[offset]<<8)|authorities[offset+1]);
                offset+=2;
                if((name_length==0) || ((size_t)name_length>(authorities_length-offset)))
                {
                    htls_set_error(context,HTLS_ERROR_DECODE);
                    return false;
                }
                if((name_length==issuer_length) && (issuer_data!=NULL)
                        && (memcmp(authorities+offset,issuer_data,name_length)==0))
                {
                    ca_allowed=true;
                }
                offset+=name_length;
            }
            context->flags.client_certificate_ca_allowed=ca_allowed;
        }
    }
    if(!htls_extensions_finish(context,&ext_reader,&reader))
    {
        return false;
    }
    return true;
}

static bool htls_tls13_build_certificate(htls_context_t *context,uint8_t *body,size_t capacity,size_t *body_length)
{
    const htls_certificate_t *chain=context->htls_tls_config.certificate_chain;
    size_t chain_count=context->htls_tls_config.certificate_chain_count;
    htls_certificate_t single;
    if((chain==NULL) || (chain_count==0))
    {
        single.der=context->htls_tls_config.certificate;
        single.length=context->htls_tls_config.certificate_length;
        chain=&single;
        chain_count=1;
    }
    bool use_rpk=(context->htls_tls_role==HTLS_ROLE_SERVER)
                ?(context->server_certificate_type==HTLS_CERTIFICATE_TYPE_RAW_PUBLIC_KEY)
                :(context->client_certificate_type==HTLS_CERTIFICATE_TYPE_RAW_PUBLIC_KEY);
    if(use_rpk)
    {
        const uint8_t *spki_data=NULL;
        size_t spki_length=0;
        if((chain[0].der==NULL) || (chain[0].length==0)
                || !htls_certificate_spki(chain[0].der,chain[0].length,&spki_data,&spki_length))
        {
            return false;
        }
        single.der=spki_data;
        single.length=spki_length;
        chain=&single;
        chain_count=1;
    }
    bool ocsp=(context->flags.ocsp_stapling_requested && (context->htls_tls_config.ocsp_response!=NULL) && (context->htls_tls_config.ocsp_response_length>0));
    if(ocsp && (context->htls_tls_config.ocsp_response_length>(0xFFFF-4)))
    {
        /* CertificateEntry扩展长度为16位，超长必须失败关闭而不是截断。 */
        return false;
    }
    if(context->flags.sct_requested && (context->htls_tls_config.signed_certificate_timestamp!=NULL)
            && (context->htls_tls_config.signed_certificate_timestamp_length>0xFFFF))
    {
        /* 已配置SCT但超出16位扩展上限：拒绝而不是静默忽略。 */
        return false;
    }
    bool sct=(context->flags.sct_requested && (context->htls_tls_config.signed_certificate_timestamp!=NULL)
              && (context->htls_tls_config.signed_certificate_timestamp_length>0)
              && (context->htls_tls_config.signed_certificate_timestamp_length<=0xFFFF));
    uint8_t custom_certificate_extensions[2048];
    htls_writer_t custom_certificate_writer;
    htls_writer_init(&custom_certificate_writer,custom_certificate_extensions,sizeof(custom_certificate_extensions));
    if(!htls_custom_extension_build_message(context,HTLS_CUSTOM_EXTENSION_CERTIFICATE,&custom_certificate_writer,true))
    {
        return false;
    }
    size_t custom_certificate_extensions_length=custom_certificate_writer.htls_tls_length;
    if(custom_certificate_extensions_length>0xFFFF)
    {
        return false;
    }
    size_t list_length=0;
    for(size_t i=0; i<chain_count; i++)
    {
        if((chain[i].der==NULL) || (chain[i].length==0) || (chain[i].length>0xFFFFFF))
        {
            return false;
        }
        size_t extensions_length=0;
        if((i==0) && ocsp)
        {
            extensions_length=4+4+context->htls_tls_config.ocsp_response_length;
        }
        if((i==0) && sct)
        {
            extensions_length+=4+context->htls_tls_config.signed_certificate_timestamp_length;
        }
        if(i==0)
        {
            extensions_length+=custom_certificate_extensions_length;
        }
        if(extensions_length>0xFFFF)
        {
            return false;
        }
        list_length+=3+chain[i].length+2+extensions_length;
        if(list_length>0xFFFFFF)
        {
            return false;
        }
    }
    htls_writer_t writer;
    htls_writer_init(&writer,body,capacity);
    if(context->flags.tls13_pha_active && (context->tls13_state!=NULL) && (context->tls13_state->pha_context_length>0))
    {
        htls_writer_u8(&writer,(uint8_t)context->tls13_state->pha_context_length);
        htls_writer_bytes(&writer,context->tls13_state->pha_context,context->tls13_state->pha_context_length);
    }
    else
    {
        htls_writer_u8(&writer,0);
    }
    htls_writer_u24(&writer,(uint32_t)list_length);
    for(size_t i=0; i<chain_count; i++)
    {
        htls_writer_u24(&writer,(uint32_t)chain[i].length);
        htls_writer_bytes(&writer,chain[i].der,chain[i].length);
        size_t extensions_length=0;
        if((i==0) && ocsp)
        {
            extensions_length=4+4+context->htls_tls_config.ocsp_response_length;
        }
        if((i==0) && sct)
        {
            extensions_length+=4+context->htls_tls_config.signed_certificate_timestamp_length;
        }
        if(i==0)
        {
            extensions_length+=custom_certificate_extensions_length;
        }
        if(extensions_length>0xFFFF)
        {
            return false;
        }
        htls_writer_u16(&writer,(uint16_t)extensions_length);
        if((i==0) && ocsp)
        {
            htls_writer_u16(&writer,5);
            htls_writer_u16(&writer,(uint16_t)(1+3+context->htls_tls_config.ocsp_response_length));
            htls_writer_u8(&writer,1);
            htls_writer_u24(&writer,(uint32_t)context->htls_tls_config.ocsp_response_length);
            htls_writer_bytes(&writer,context->htls_tls_config.ocsp_response,context->htls_tls_config.ocsp_response_length);
        }
        if((i==0) && sct)
        {
            htls_writer_u16(&writer,18);
            htls_writer_u16(&writer,(uint16_t)context->htls_tls_config.signed_certificate_timestamp_length);
            htls_writer_bytes(&writer,context->htls_tls_config.signed_certificate_timestamp,context->htls_tls_config.signed_certificate_timestamp_length);
        }
        if(i==0)
        {
            htls_writer_bytes(&writer,custom_certificate_extensions,custom_certificate_extensions_length);
        }
    }
    if(!writer.flags.ok)
    {
        return false;
    }
    *body_length=writer.htls_tls_length;
    return true;
}

static bool htls_tls13_extract_server_peer_key_spki(htls_context_t *context,const uint8_t *spki_data,size_t spki_length)
{
    return htls_peer_key_set_from_spki(context,spki_data,spki_length);
}

static bool htls_tls13_extract_server_peer_key(htls_context_t *context,const uint8_t *certificate,size_t certificate_length)
{
    return htls_peer_key_set_from_certificate(context,certificate,certificate_length);
}

static bool htls_tls13_validate_server_certificate(htls_context_t *context,const hx509_certificate_der_t *certificates,size_t certificate_count,const uint8_t *ocsp_response,size_t ocsp_response_length)
{
    htls_verify_mode_t verify_mode=context->htls_tls_config.verify_mode;
    /* 安全默认：DEFAULT与PEER都验证；仅显式NONE跳过。无信任锚时验证失败。 */
    bool verify_peer=(verify_mode!=HTLS_VERIFY_NONE);
    if(verify_peer)
    {
        hx509_certificate_der_t anchors[8];
        size_t anchor_count=0;
        if((context->htls_tls_config.trust_anchors!=NULL) && (context->htls_tls_config.trust_anchor_count>0))
        {
            anchor_count=context->htls_tls_config.trust_anchor_count;
            if(anchor_count>sizeof(anchors)/sizeof(anchors[0]))
            {
                anchor_count=sizeof(anchors)/sizeof(anchors[0]);
            }
            for(size_t i=0; i<anchor_count; i++)
            {
                anchors[i].der=context->htls_tls_config.trust_anchors[i].der;
                anchors[i].length=context->htls_tls_config.trust_anchors[i].length;
            }
        }
        else if((context->htls_tls_config.trust_anchor!=NULL) && (context->htls_tls_config.trust_anchor_length>0))
        {
            anchors[0].der=context->htls_tls_config.trust_anchor;
            anchors[0].length=context->htls_tls_config.trust_anchor_length;
            anchor_count=1;
        }
        if(anchor_count==0)
        {
            htls_set_error(context,HTLS_ERROR_UNKNOWN_CA);
            htls_ops_emit_cert_verify_failure(context,(uint32_t)context->htls_tls_error,HTLS_OPS_REASON_UNKNOWN_CA);
            return false;
        }
        hx509_path_validation_params_t params;
        htls_revocation_data_t revocation_data;
        htls_prepare_validation_params(context,certificates,certificate_count,&params,&revocation_data);
        params.trust_anchors=anchors;
        params.trust_anchor_count=anchor_count;
        hx509_path_validation_result_t validation_result=hx509_path_validate(certificates[0].der,certificates[0].length,
                certificates+1,certificate_count-1,&params);
        htls_revocation_data_cleanup(&revocation_data);
        if(validation_result!=HX509_PATH_VALIDATION_OK)
        {
#if HTLS_ENABLE_OPS_HOOKS
            uint32_t reason=HTLS_OPS_REASON_VERIFY;
#endif
            switch(validation_result)
            {
            case HX509_PATH_VALIDATION_ERROR_EXPIRED:
            case HX509_PATH_VALIDATION_ERROR_NOT_YET_VALID:
                htls_set_error(context,HTLS_ERROR_CERTIFICATE_EXPIRED);
#if HTLS_ENABLE_OPS_HOOKS
            reason=HTLS_OPS_REASON_EXPIRED;
#endif
                break;
            case HX509_PATH_VALIDATION_ERROR_ISSUER_NOT_FOUND:
                htls_set_error(context,HTLS_ERROR_UNKNOWN_CA);
#if HTLS_ENABLE_OPS_HOOKS
            reason=HTLS_OPS_REASON_UNKNOWN_CA;
#endif
                break;
            default:
                htls_set_error(context,HTLS_ERROR_BAD_CERTIFICATE);
                break;
            }
            htls_ops_emit_cert_verify_failure(context,(uint32_t)context->htls_tls_error,reason);
            return false;
        }
        if(context->htls_tls_config.flags.require_hostname)
        {
            const char *expected_hostname=context->htls_tls_config.server_name;
            if((context->tls13_state!=NULL) && context->tls13_state->ech_rejected
                    && (context->htls_tls_config.ech_config!=NULL))
            {
                const htls_ech_client_config_t *ech_client=(const htls_ech_client_config_t *)context->htls_tls_config.ech_config;
                if(ech_client->count>0)
                {
                    expected_hostname=ech_client->configs[0].public_name;
                }
            }
            if((expected_hostname==NULL) || (expected_hostname[0]=='\0')
                    || !hx509_certificate_match_hostname(certificates[0].der,certificates[0].length,expected_hostname))
            {
                htls_set_error(context,HTLS_ERROR_HOSTNAME_MISMATCH);
                htls_ops_emit_cert_verify_failure(context,(uint32_t)context->htls_tls_error,HTLS_OPS_REASON_HOSTNAME_MISMATCH);
                return false;
            }
        }
    }
    if((context->htls_tls_config.verify_callback!=NULL)
            && !context->htls_tls_config.verify_callback(context,certificates[0].der,certificates[0].length,context->htls_tls_config.verify_usr))
    {
        htls_set_error(context,HTLS_ERROR_BAD_CERTIFICATE);
        htls_ops_emit_cert_verify_failure(context,(uint32_t)context->htls_tls_error,HTLS_OPS_REASON_VERIFY);
        return false;
    }
    if(context->htls_tls_config.flags.verify_ocsp_stapling)
    {
        if((ocsp_response==NULL) || (ocsp_response_length==0))
        {
            htls_set_error(context,HTLS_ERROR_BAD_CERTIFICATE);
            htls_ops_emit_cert_verify_failure(context,(uint32_t)context->htls_tls_error,HTLS_OPS_REASON_VERIFY);
            return false;
        }
        size_t issuer_index=(certificate_count>1)?1:0;
        hx509_ocsp_cert_status_t status=HX509_OCSP_STATUS_UNKNOWN;
        if(!hx509_certificate_check_ocsp(certificates[0].der,certificates[0].length,
                                         certificates[issuer_index].der,certificates[issuer_index].length,
                                         ocsp_response,ocsp_response_length,&status)
                || (status!=HX509_OCSP_STATUS_GOOD))
        {
            htls_set_error(context,HTLS_ERROR_BAD_CERTIFICATE);
            return false;
        }
    }
    if((context->htls_tls_config.ocsp_response_callback!=NULL) && (ocsp_response!=NULL) && (ocsp_response_length>0))
    {
        context->htls_tls_config.ocsp_response_callback(context,ocsp_response,ocsp_response_length,context->htls_tls_config.ocsp_response_usr);
    }
    return htls_tls13_extract_server_peer_key(context,certificates[0].der,certificates[0].length);
}

static bool htls_tls13_parse_certificate(htls_context_t *context,const uint8_t *body,size_t body_length)
{
    if(context->flags.server_certificate_type_mismatch)
    {
        htls_set_error(context,HTLS_ERROR_UNSUPPORTED_CERTIFICATE);
        htls_ops_emit_cert_verify_failure(context,(uint32_t)context->htls_tls_error,HTLS_OPS_REASON_VERIFY);
        return false;
    }
    htls_reader_t reader;
    htls_reader_init(&reader,body,body_length);
    uint8_t request_context_length=htls_reader_u8(&reader);
    (void)htls_reader_bytes(&reader,request_context_length);
    uint32_t list_length=htls_reader_u24(&reader);
    if(!reader.flags.ok || (list_length==0) || (list_length>(reader.htls_tls_length-reader.htls_tls_offset)))
    {
        htls_set_error(context,HTLS_ERROR_DECODE);
        return false;
    }
    hx509_certificate_der_t certificates[HTLS_MAX_CERTIFICATE_CHAIN];
    size_t certificate_count=0;
    const uint8_t *ocsp_response=NULL;
    size_t ocsp_response_length=0;
    size_t consumed=0;
    while(consumed<list_length)
    {
        size_t max_chain=htls_certificate_chain_limit(&context->htls_tls_config);
        if(certificate_count>=max_chain)
        {
            htls_set_error(context,HTLS_ERROR_CERTIFICATE_CHAIN_TOO_LONG);
            htls_ops_emit_cert_verify_failure(context,(uint32_t)context->htls_tls_error,HTLS_OPS_REASON_VERIFY);
            return false;
        }
        uint32_t certificate_length=htls_reader_u24(&reader);
        const uint8_t *certificate=htls_reader_bytes(&reader,certificate_length);
        uint16_t extensions_length=htls_reader_u16(&reader);
        const uint8_t *extensions=htls_reader_bytes(&reader,extensions_length);
        if(!reader.flags.ok || (certificate==NULL) || ((extensions_length>0) && (extensions==NULL)))
        {
            htls_set_error(context,HTLS_ERROR_DECODE);
            return false;
        }
        if((certificate_count==0) && (extensions_length>0))
        {
            htls_reader_t ext_reader;
            htls_reader_init(&ext_reader,extensions,extensions_length);
            uint16_t custom_seen[8];
            size_t custom_seen_count=0;
            while(ext_reader.htls_tls_offset+4<=ext_reader.htls_tls_length)
            {
                uint16_t ext_type=htls_reader_u16(&ext_reader);
                uint16_t ext_length=htls_reader_u16(&ext_reader);
                const uint8_t *ext_data=htls_reader_bytes(&ext_reader,ext_length);
                if(!ext_reader.flags.ok || (ext_data==NULL))
                {
                    break;
                }
                if((ext_type==5) && (ext_length>=4) && (ext_data[0]==1))
                {
                    uint32_t response_length=((uint32_t)ext_data[1]<<16)|((uint32_t)ext_data[2]<<8)|ext_data[3];
                    if((4+response_length)<=ext_length)
                    {
                        ocsp_response=ext_data+4;
                        ocsp_response_length=response_length;
                        context->flags.ocsp_status_received=true;
                    }
                }
                else if(ext_type==18)
                {
                    if((context->htls_tls_sct==NULL) || (ext_length>context->htls_tls_sct_capacity))
                    {
                        htls_set_error(context,HTLS_ERROR_DECODE);
                        return false;
                    }
                    memcpy(context->htls_tls_sct,ext_data,ext_length);
                    context->htls_tls_sct_length=ext_length;
                    context->flags.sct_received=true;
                }
                else
                {
                    if(htls_custom_extension_registered(context,HTLS_CUSTOM_EXTENSION_CERTIFICATE,ext_type)
                            && !htls_custom_extension_offered(context,ext_type))
                    {
                        htls_set_error(context,HTLS_ERROR_ILLEGAL_PARAMETER);
                        return false;
                    }
                    int custom_result=htls_custom_extension_parse_message(context,HTLS_CUSTOM_EXTENSION_CERTIFICATE,ext_type,ext_data,ext_length);
                    if(custom_result<0)
                    {
                        htls_set_error(context,HTLS_ERROR_PROTOCOL);
                        return false;
                    }
                    if(custom_result>0)
                    {
                        for(size_t i=0;i<custom_seen_count;i++)
                        {
                            if(custom_seen[i]==ext_type)
                            {
                                htls_set_error(context,HTLS_ERROR_PROTOCOL);
                                return false;
                            }
                        }
                        if(custom_seen_count<sizeof(custom_seen)/sizeof(custom_seen[0]))
                        {
                            custom_seen[custom_seen_count++]=ext_type;
                        }
                    }
                }
            }
        }
        certificates[certificate_count].der=certificate;
        certificates[certificate_count].length=certificate_length;
        certificate_count++;
        consumed+=3+certificate_length+2+extensions_length;
    }
    if((certificate_count==0) || (consumed!=list_length))
    {
        htls_set_error(context,HTLS_ERROR_BAD_CERTIFICATE);
        return false;
    }
    if(context->server_certificate_type==HTLS_CERTIFICATE_TYPE_RAW_PUBLIC_KEY)
    {
        if(certificate_count!=1)
        {
            htls_set_error(context,HTLS_ERROR_BAD_CERTIFICATE);
            return false;
        }
        return htls_tls13_extract_server_peer_key_spki(context,certificates[0].der,certificates[0].length);
    }
    if(context->server_certificate_type!=HTLS_CERTIFICATE_TYPE_X509)
    {
        htls_set_error(context,HTLS_ERROR_UNSUPPORTED_CERTIFICATE);
        return false;
    }
    for(size_t i=0; i<certificate_count; i++)
    {
        if(!htls_tls13_cert_signature_allowed(context,certificates[i].der,certificates[i].length))
        {
            htls_set_error(context,HTLS_ERROR_BAD_CERTIFICATE);
            return false;
        }
    }
    return htls_tls13_validate_server_certificate(context,certificates,certificate_count,ocsp_response,ocsp_response_length);
}

static bool htls_tls13_extract_client_peer_key(htls_context_t *context,const uint8_t *certificate,size_t certificate_length)
{
    return htls_peer_client_key_set_from_certificate(context,certificate,certificate_length);
}

static bool htls_tls13_parse_client_certificate(htls_context_t *context,const uint8_t *body,size_t body_length)
{
    htls_reader_t reader;
    htls_reader_init(&reader,body,body_length);
    uint8_t request_context_length=htls_reader_u8(&reader);
    const uint8_t *request_context=htls_reader_bytes(&reader,request_context_length);
    uint32_t list_length=htls_reader_u24(&reader);
    if(!reader.flags.ok || ((request_context_length>0) && (request_context==NULL)) || (list_length>(reader.htls_tls_length-reader.htls_tls_offset)))
    {
        htls_set_error(context,HTLS_ERROR_DECODE);
        return false;
    }
    if((!context->flags.tls13_pha_pending) && (request_context_length!=0))
    {
        htls_set_error(context,HTLS_ERROR_PROTOCOL);
        return false;
    }
    htls_client_peer_key_clear(context);
    context->flags.client_certificate_present=false;
    if(list_length==0)
    {
        if(context->htls_tls_config.flags.require_client_certificate)
        {
            htls_set_error(context,HTLS_ERROR_BAD_CERTIFICATE);
            htls_ops_emit_cert_verify_failure(context,(uint32_t)context->htls_tls_error,HTLS_OPS_REASON_CERTIFICATE_REQUIRED);
            return false;
        }
        return true;
    }
    hx509_certificate_der_t certificates[HTLS_MAX_CERTIFICATE_CHAIN];
    size_t certificate_count=0;
    size_t consumed=0;
    while(consumed<list_length)
    {
        size_t max_chain=htls_certificate_chain_limit(&context->htls_tls_config);
        if(certificate_count>=max_chain)
        {
            htls_set_error(context,HTLS_ERROR_CERTIFICATE_CHAIN_TOO_LONG);
            htls_ops_emit_cert_verify_failure(context,(uint32_t)context->htls_tls_error,HTLS_OPS_REASON_VERIFY);
            return false;
        }
        uint32_t certificate_length=htls_reader_u24(&reader);
        const uint8_t *certificate=htls_reader_bytes(&reader,certificate_length);
        uint16_t extensions_length=htls_reader_u16(&reader);
        (void)htls_reader_bytes(&reader,extensions_length);
        if(!reader.flags.ok || (certificate==NULL))
        {
            htls_set_error(context,HTLS_ERROR_DECODE);
            return false;
        }
        certificates[certificate_count].der=certificate;
        certificates[certificate_count].length=certificate_length;
        certificate_count++;
        consumed+=3+certificate_length+2+extensions_length;
    }
    if((certificate_count==0) || (consumed!=list_length))
    {
        htls_set_error(context,HTLS_ERROR_BAD_CERTIFICATE);
        return false;
    }
    if(context->client_certificate_type==HTLS_CERTIFICATE_TYPE_RAW_PUBLIC_KEY)
    {
        if(certificate_count!=1)
        {
            htls_set_error(context,HTLS_ERROR_BAD_CERTIFICATE);
            return false;
        }
        if((context->htls_tls_config.verify_callback!=NULL)
                && !context->htls_tls_config.verify_callback(context,certificates[0].der,certificates[0].length,context->htls_tls_config.verify_usr))
        {
            htls_set_error(context,HTLS_ERROR_BAD_CERTIFICATE);
            return false;
        }
        if(!htls_peer_client_key_set_from_spki(context,certificates[0].der,certificates[0].length))
        {
            return false;
        }
        context->flags.client_certificate_present=true;
        return true;
    }
    if(context->client_certificate_type!=HTLS_CERTIFICATE_TYPE_X509)
    {
        htls_set_error(context,HTLS_ERROR_UNSUPPORTED_CERTIFICATE);
        htls_ops_emit_cert_verify_failure(context,(uint32_t)context->htls_tls_error,HTLS_OPS_REASON_VERIFY);
        return false;
    }
    if((context->htls_tls_config.client_trust_anchors==NULL) || (context->htls_tls_config.client_trust_anchor_count==0))
    {
        htls_set_error(context,HTLS_ERROR_UNKNOWN_CA);
        htls_ops_emit_cert_verify_failure(context,(uint32_t)context->htls_tls_error,HTLS_OPS_REASON_UNKNOWN_CA);
        return false;
    }
    hx509_certificate_der_t trust_anchors[8];
    size_t trust_anchor_count=context->htls_tls_config.client_trust_anchor_count;
    if(trust_anchor_count>sizeof(trust_anchors)/sizeof(trust_anchors[0]))
    {
        trust_anchor_count=sizeof(trust_anchors)/sizeof(trust_anchors[0]);
    }
    for(size_t i=0; i<trust_anchor_count; i++)
    {
        trust_anchors[i].der=context->htls_tls_config.client_trust_anchors[i].der;
        trust_anchors[i].length=context->htls_tls_config.client_trust_anchors[i].length;
    }
    hx509_path_validation_params_t params;
    htls_revocation_data_t revocation_data;
    htls_prepare_validation_params(context,certificates,certificate_count,&params,&revocation_data);
    params.trust_anchors=trust_anchors;
    params.trust_anchor_count=trust_anchor_count;
    params.purpose=HX509_PURPOSE_CLIENT_AUTH;
    hx509_path_validation_result_t validation_result=hx509_path_validate(certificates[0].der,certificates[0].length,
            certificates+1,certificate_count-1,&params);
    htls_revocation_data_cleanup(&revocation_data);
    if(validation_result!=HX509_PATH_VALIDATION_OK)
    {
#if HTLS_ENABLE_OPS_HOOKS
        uint32_t reason=HTLS_OPS_REASON_VERIFY;
#endif
        switch(validation_result)
        {
        case HX509_PATH_VALIDATION_ERROR_EXPIRED:
        case HX509_PATH_VALIDATION_ERROR_NOT_YET_VALID:
            htls_set_error(context,HTLS_ERROR_CERTIFICATE_EXPIRED);
#if HTLS_ENABLE_OPS_HOOKS
            reason=HTLS_OPS_REASON_EXPIRED;
#endif
            break;
        case HX509_PATH_VALIDATION_ERROR_ISSUER_NOT_FOUND:
            htls_set_error(context,HTLS_ERROR_UNKNOWN_CA);
#if HTLS_ENABLE_OPS_HOOKS
            reason=HTLS_OPS_REASON_UNKNOWN_CA;
#endif
            break;
        default:
            htls_set_error(context,HTLS_ERROR_BAD_CERTIFICATE);
            break;
        }
        htls_ops_emit_cert_verify_failure(context,(uint32_t)context->htls_tls_error,reason);
        return false;
    }
    if((context->htls_tls_config.verify_callback!=NULL)
            && !context->htls_tls_config.verify_callback(context,certificates[0].der,certificates[0].length,context->htls_tls_config.verify_usr))
    {
        htls_set_error(context,HTLS_ERROR_BAD_CERTIFICATE);
        htls_ops_emit_cert_verify_failure(context,(uint32_t)context->htls_tls_error,HTLS_OPS_REASON_VERIFY);
        return false;
    }
    if(!htls_tls13_extract_client_peer_key(context,certificates[0].der,certificates[0].length))
    {
        return false;
    }
    context->flags.client_certificate_present=true;
    return true;
}

static bool htls_tls13_parse_client_certificate_verify(htls_context_t *context,const uint8_t *body,size_t body_length)
{
    htls_reader_t reader;
    htls_reader_init(&reader,body,body_length);
    uint16_t scheme=htls_reader_u16(&reader);
    uint16_t signature_length=htls_reader_u16(&reader);
    const uint8_t *signature=htls_reader_bytes(&reader,signature_length);
    if(!reader.flags.ok || (signature==NULL) || (reader.htls_tls_offset!=reader.htls_tls_length))
    {
        htls_set_error(context,HTLS_ERROR_DECODE);
        return false;
    }
    if(!htls_tls13_peer_sig_alg_present(context,scheme))
    {
        htls_set_error(context,HTLS_ERROR_UNSUPPORTED);
        return false;
    }
    uint8_t content[256];
    size_t content_length=0;
    if(!htls_tls13_certificate_verify_content(context,"TLS 1.3, client CertificateVerify",content,&content_length))
    {
        return false;
    }
    bool verified=false;
    if((scheme==HTLS_SIGNATURE_SCHEME_HSM_LMS)
            || (scheme==HTLS_SIGNATURE_SCHEME_HSM_HSS)
            || (scheme==HTLS_SIGNATURE_SCHEME_HSM_XMSS))
    {
        verified=(context->peer_client_key_type==HTLS_CERTIFICATE_KEY_STATEFUL)
                 && htls_hsm_stateful_verify_spki(context->peer_client_spki,context->peer_client_spki_length,
                                                  scheme,signature,signature_length,content,content_length);
    }
    else if(htls_pq_from_tls_scheme(scheme)!=HTLS_PQ_SIGNATURE_ALGORITHM_NONE)
    {
        htls_pq_signature_algorithm_t pq_algorithm=htls_pq_from_tls_scheme(scheme);
        if((context->peer_client_key_type!=HTLS_CERTIFICATE_KEY_PQ) || (context->peer_client_pq_algorithm!=pq_algorithm))
        {
            htls_set_error(context,HTLS_ERROR_UNSUPPORTED);
            return false;
        }
        verified=htls_pq_verify(pq_algorithm,context->peer_client_spki,context->peer_client_spki_length,
                                signature,signature_length,content,content_length);
    }
    else if(htls_tls13_is_gost_sig_scheme(scheme))
    {
        uint8_t curve_index=(uint8_t)(scheme-HTLS_SIGNATURE_SCHEME_GOST_2012_256A);
        const hgost_curve_t *curve=htls_gost_curve_from_index(curve_index);
        bool is512=(curve_index>=4);
        uint8_t expected_type=is512?HTLS_CERTIFICATE_KEY_GOST_512:HTLS_CERTIFICATE_KEY_GOST_256;
        verified=(curve!=NULL) && (context->peer_client_key_type==expected_type)
                 && (context->peer_client_gost_curve==curve_index)
                 && htls_gost_verify_message(curve,context->peer_client_gost_public_key,content,content_length,signature,signature_length);
    }
    else if(scheme==HTLS_SIGNATURE_ALGORITHM_ED25519)
    {
        static const uint8_t oid[]= {0x30,0x05,0x06,0x03,0x2b,0x65,0x70};
        verified=(context->peer_client_key_type==HTLS_CERTIFICATE_KEY_ED25519)
                 && hx509_public_key_verify(context->peer_client_spki,context->peer_client_spki_length,oid,sizeof(oid),signature,signature_length,content,content_length);
    }
    else if(scheme==HTLS_SIGNATURE_ALGORITHM_ED448)
    {
        static const uint8_t oid[]= {0x30,0x05,0x06,0x03,0x2b,0x65,0x71};
        verified=(context->peer_client_key_type==HTLS_CERTIFICATE_KEY_ED448)
                 && hx509_public_key_verify(context->peer_client_spki,context->peer_client_spki_length,oid,sizeof(oid),signature,signature_length,content,content_length);
    }
    else if((scheme==HTLS_SIGNATURE_ALGORITHM_ECDSA_SHA256)
            || (scheme==HTLS_SIGNATURE_ALGORITHM_ECDSA_SHA384)
            || (scheme==HTLS_SIGNATURE_ALGORITHM_ECDSA_SHA512)
            || (scheme==HTLS_SIGNATURE_ALGORITHM_ECDSA_BRAINPOOLP256R1TLS13_SHA256)
            || (scheme==HTLS_SIGNATURE_ALGORITHM_ECDSA_BRAINPOOLP384R1TLS13_SHA384)
            || (scheme==HTLS_SIGNATURE_ALGORITHM_ECDSA_BRAINPOOLP512R1TLS13_SHA512))
    {
        static const uint8_t oid_sha256[]= {0x30,0x0a,0x06,0x08,0x2a,0x86,0x48,0xce,0x3d,0x04,0x03,0x02};
        static const uint8_t oid_sha384[]= {0x30,0x0a,0x06,0x08,0x2a,0x86,0x48,0xce,0x3d,0x04,0x03,0x03};
        static const uint8_t oid_sha512[]= {0x30,0x0a,0x06,0x08,0x2a,0x86,0x48,0xce,0x3d,0x04,0x03,0x04};
        const uint8_t *oid=oid_sha256;
        size_t oid_length=sizeof(oid_sha256);
        if((scheme==HTLS_SIGNATURE_ALGORITHM_ECDSA_SHA384) || (scheme==HTLS_SIGNATURE_ALGORITHM_ECDSA_BRAINPOOLP384R1TLS13_SHA384))
        {
            oid=oid_sha384;
            oid_length=sizeof(oid_sha384);
        }
        else if((scheme==HTLS_SIGNATURE_ALGORITHM_ECDSA_SHA512) || (scheme==HTLS_SIGNATURE_ALGORITHM_ECDSA_BRAINPOOLP512R1TLS13_SHA512))
        {
            oid=oid_sha512;
            oid_length=sizeof(oid_sha512);
        }
        bool scheme_matches_curve=htls_tls13_ecdsa_scheme_matches_curve(scheme,context->peer_client_spki,context->peer_client_spki_length);
        verified=(context->peer_client_key_type==HTLS_CERTIFICATE_KEY_EC) && scheme_matches_curve
                 && hx509_public_key_verify(context->peer_client_spki,context->peer_client_spki_length,oid,oid_length,signature,signature_length,content,content_length);
    }
    else if((scheme==HTLS_SIGNATURE_ALGORITHM_RSA_PSS_RSAE_SHA256)
            || (scheme==HTLS_SIGNATURE_ALGORITHM_RSA_PSS_RSAE_SHA384)
            || (scheme==HTLS_SIGNATURE_ALGORITHM_RSA_PSS_RSAE_SHA512)
            || (scheme==HTLS_SIGNATURE_ALGORITHM_RSA_PSS_PSS_SHA256)
            || (scheme==HTLS_SIGNATURE_ALGORITHM_RSA_PSS_PSS_SHA384)
            || (scheme==HTLS_SIGNATURE_ALGORITHM_RSA_PSS_PSS_SHA512))
    {
        bool pss_pss=(scheme>=HTLS_SIGNATURE_ALGORITHM_RSA_PSS_PSS_SHA256);
        hpss_hash_algorithm_t pss_hash=htls_pss_hash_from_scheme(scheme);
        if((pss_pss && (context->peer_client_key_type!=HTLS_CERTIFICATE_KEY_RSA_PSS))
                || ((!pss_pss) && (context->peer_client_key_type!=HTLS_CERTIFICATE_KEY_RSA))
                || (pss_hash==0))
        {
            htls_set_error(context,HTLS_ERROR_UNSUPPORTED);
            return false;
        }
        /* RFC8446: TLS1.3 RSA-PSS签名盐长固定为摘要输出长度;证书参数hash/MGF1必须与方案匹配。 */
        if(pss_pss && context->peer_client_pss.flags.has_parameters
                && ((context->peer_client_pss.htls_tls_hash!=pss_hash)
                    || (context->peer_client_pss.mgf_hash!=pss_hash)))
        {
            htls_set_error(context,HTLS_ERROR_DECRYPT);
            return false;
        }
        hpss_hash_algorithm_t pss_mgf_hash=pss_hash;
        size_t pss_expected_salt_length=hpss_hash_length(pss_hash);
        verified=htls_rsa_pss_verify_dynamic(context->peer_client_key.rsa.n,context->peer_client_key.rsa.n_length,
                                             context->peer_client_key.rsa.e,context->peer_client_key.rsa.e_length,
                                             pss_hash,pss_mgf_hash,content,content_length,
                                             signature,signature_length,pss_expected_salt_length,true);
    }
    if(!verified)
    {
        htls_set_error(context,HTLS_ERROR_DECRYPT);
        return false;
    }
    return true;
}

static bool htls_tls13_certificate_verify_content(htls_context_t *context,const char *label,uint8_t *content,size_t *content_length)
{
    uint8_t transcript_hash[HTLS_MAX_HASH_LENGTH];
    size_t hash_length=0;
    if(!htls_transcript_hash(context,transcript_hash,&hash_length))
    {
        return false;
    }
    size_t label_length=strlen(label);
    if((64+label_length+1+hash_length)>256)
    {
        return false;
    }
    memset(content,0x20,64);
    memcpy(content+64,label,label_length);
    content[64+label_length]=0;
    memcpy(content+65+label_length,transcript_hash,hash_length);
    *content_length=65+label_length+hash_length;
    return true;
}

static uint16_t htls_tls13_choose_server_sig_alg(htls_context_t *context)
{
#if HTLS_ENABLE_INTERNAL_TEST_API
    if(context->forced_signature_algorithm!=0)
    {
        return context->forced_signature_algorithm;
    }
#endif
    switch(context->certificate_key_type)
    {
    case HTLS_CERTIFICATE_KEY_RSA:
    {
        static const uint16_t candidates[]=
        {
            HTLS_SIGNATURE_ALGORITHM_RSA_PSS_RSAE_SHA256,
            HTLS_SIGNATURE_ALGORITHM_RSA_PSS_RSAE_SHA384,
            HTLS_SIGNATURE_ALGORITHM_RSA_PSS_RSAE_SHA512
        };
        for(size_t i=0; i<sizeof(candidates)/sizeof(candidates[0]); i++)
        {
            if(htls_tls13_peer_sig_alg_present(context,candidates[i]))
            {
                return candidates[i];
            }
        }
        break;
    }
    case HTLS_CERTIFICATE_KEY_RSA_PSS:
    {
        if(context->certificate_pss.flags.has_parameters)
        {
            uint16_t candidate=0;
            if(context->certificate_pss.htls_tls_hash==HPSS_HASH_SHA256)
            {
                candidate=HTLS_SIGNATURE_ALGORITHM_RSA_PSS_PSS_SHA256;
            }
            else if(context->certificate_pss.htls_tls_hash==HPSS_HASH_SHA384)
            {
                candidate=HTLS_SIGNATURE_ALGORITHM_RSA_PSS_PSS_SHA384;
            }
            else if(context->certificate_pss.htls_tls_hash==HPSS_HASH_SHA512)
            {
                candidate=HTLS_SIGNATURE_ALGORITHM_RSA_PSS_PSS_SHA512;
            }
            if((candidate!=0) && htls_tls13_peer_sig_alg_present(context,candidate))
            {
                return candidate;
            }
            break;
        }
        static const uint16_t candidates[]=
        {
            HTLS_SIGNATURE_ALGORITHM_RSA_PSS_PSS_SHA256,
            HTLS_SIGNATURE_ALGORITHM_RSA_PSS_PSS_SHA384,
            HTLS_SIGNATURE_ALGORITHM_RSA_PSS_PSS_SHA512
        };
        for(size_t i=0; i<sizeof(candidates)/sizeof(candidates[0]); i++)
        {
            if(htls_tls13_peer_sig_alg_present(context,candidates[i]))
            {
                return candidates[i];
            }
        }
        break;
    }
    case HTLS_CERTIFICATE_KEY_EC:
    {
        uint16_t candidate=0;
        if(context->certificate_ec_named_curve==HTLS_NAMED_CURVE_BRAINPOOLP256R1)
        {
            candidate=HTLS_SIGNATURE_ALGORITHM_ECDSA_BRAINPOOLP256R1TLS13_SHA256;
        }
        else if(context->certificate_ec_named_curve==HTLS_NAMED_CURVE_BRAINPOOLP384R1)
        {
            candidate=HTLS_SIGNATURE_ALGORITHM_ECDSA_BRAINPOOLP384R1TLS13_SHA384;
        }
        else if(context->certificate_ec_named_curve==HTLS_NAMED_CURVE_BRAINPOOLP512R1)
        {
            candidate=HTLS_SIGNATURE_ALGORITHM_ECDSA_BRAINPOOLP512R1TLS13_SHA512;
        }
        else if(context->certificate_ec_named_curve==HTLS_NAMED_CURVE_SECP256R1)
        {
            candidate=HTLS_SIGNATURE_ALGORITHM_ECDSA_SHA256;
        }
        else if(context->certificate_ec_named_curve==HTLS_NAMED_CURVE_SECP384R1)
        {
            candidate=HTLS_SIGNATURE_ALGORITHM_ECDSA_SHA384;
        }
        else if(context->certificate_ec_named_curve==HTLS_NAMED_CURVE_SECP521R1)
        {
            candidate=HTLS_SIGNATURE_ALGORITHM_ECDSA_SHA512;
        }
        if((candidate!=0) && htls_tls13_peer_sig_alg_present(context,candidate))
        {
            return candidate;
        }
        break;
    }
    case HTLS_CERTIFICATE_KEY_GOST_256:
    case HTLS_CERTIFICATE_KEY_GOST_512:
    {
        bool is512=(context->certificate_key_type==HTLS_CERTIFICATE_KEY_GOST_512);
        if(((uint8_t)context->htls_tls_config.gost_curve>(uint8_t)HTLS_GOST_CURVE_GC512C)
                || (is512 != (context->htls_tls_config.gost_curve>=HTLS_GOST_CURVE_GC512A)))
        {
            break;
        }
        uint16_t candidate=(uint16_t)(HTLS_SIGNATURE_SCHEME_GOST_2012_256A+(uint16_t)context->htls_tls_config.gost_curve);
        if(htls_tls13_peer_sig_alg_present(context,candidate))
        {
            return candidate;
        }
        break;
    }
    case HTLS_CERTIFICATE_KEY_ED25519:
        if(htls_tls13_peer_sig_alg_present(context,HTLS_SIGNATURE_ALGORITHM_ED25519))
        {
            return HTLS_SIGNATURE_ALGORITHM_ED25519;
        }
        break;
    case HTLS_CERTIFICATE_KEY_ED448:
        if(htls_tls13_peer_sig_alg_present(context,HTLS_SIGNATURE_ALGORITHM_ED448))
        {
            return HTLS_SIGNATURE_ALGORITHM_ED448;
        }
        break;
    case HTLS_CERTIFICATE_KEY_PQ:
    {
        uint16_t scheme=htls_pq_tls_scheme(context->certificate_pq_algorithm);
        if((scheme!=0) && htls_tls13_peer_sig_alg_present(context,scheme))
        {
            return scheme;
        }
        break;
    }
    case HTLS_CERTIFICATE_KEY_STATEFUL:
    {
        uint16_t candidate=0;
        if(context->htls_tls_config.hsm_stateful_algorithm==HTLS_HSM_STATEFUL_LMS)
        {
            candidate=HTLS_SIGNATURE_SCHEME_HSM_LMS;
        }
        else if(context->htls_tls_config.hsm_stateful_algorithm==HTLS_HSM_STATEFUL_HSS)
        {
            candidate=HTLS_SIGNATURE_SCHEME_HSM_HSS;
        }
        else if(context->htls_tls_config.hsm_stateful_algorithm==HTLS_HSM_STATEFUL_XMSS)
        {
            candidate=HTLS_SIGNATURE_SCHEME_HSM_XMSS;
        }
        if((candidate!=0) && htls_tls13_peer_sig_alg_present(context,candidate))
        {
            return candidate;
        }
        break;
    }
    default:
        break;
    }
    return 0;
}

static bool htls_tls13_build_certificate_verify_with_buffer(htls_context_t *context,const char *label,uint8_t *body,size_t capacity,size_t *body_length,uint8_t *signature,size_t signature_capacity)
{
#if HTLS_ENABLE_INTERNAL_TEST_API
    uint16_t scheme=(context->htls_tls_role==HTLS_ROLE_CLIENT)?context->forced_signature_algorithm:0;
#else
    uint16_t scheme=0;
#endif
    if(scheme==0)
    {
        scheme=htls_tls13_choose_server_sig_alg(context);
    }
    if(scheme==0)
    {
        htls_set_error(context,HTLS_ERROR_UNSUPPORTED);
        return false;
    }
    uint8_t content[256];
    size_t content_length=0;
    if(!htls_tls13_certificate_verify_content(context,label,content,&content_length))
    {
        return false;
    }
    size_t signature_length=signature_capacity;
    bool ok=false;
    if((scheme==HTLS_SIGNATURE_SCHEME_HSM_LMS)
            || (scheme==HTLS_SIGNATURE_SCHEME_HSM_HSS)
            || (scheme==HTLS_SIGNATURE_SCHEME_HSM_XMSS))
    {
        htls_hsm_stateful_algorithm_t expected=HTLS_HSM_STATEFUL_NONE;
        if(scheme==HTLS_SIGNATURE_SCHEME_HSM_LMS)
        {
            expected=HTLS_HSM_STATEFUL_LMS;
        }
        else if(scheme==HTLS_SIGNATURE_SCHEME_HSM_HSS)
        {
            expected=HTLS_HSM_STATEFUL_HSS;
        }
        else
        {
            expected=HTLS_HSM_STATEFUL_XMSS;
        }
        if((context->certificate_key_type!=HTLS_CERTIFICATE_KEY_STATEFUL)
                || (context->htls_tls_config.hsm_key==NULL)
                || (context->htls_tls_config.hsm_stateful_algorithm!=expected))
        {
            htls_set_error(context,HTLS_ERROR_BAD_CERTIFICATE);
            return false;
        }
        ok=htls_hsm_sign_stateful(context,content,content_length,signature,&signature_length);
    }
    else if(htls_pq_from_tls_scheme(scheme)!=HTLS_PQ_SIGNATURE_ALGORITHM_NONE)
    {
        htls_pq_signature_algorithm_t pq_algorithm=htls_pq_from_tls_scheme(scheme);
        if((context->certificate_key_type!=HTLS_CERTIFICATE_KEY_PQ)
                || (context->certificate_pq_algorithm!=pq_algorithm)
                || ((context->htls_tls_config.hsm_key==NULL) && (context->htls_tls_config.pq_private_key==NULL)))
        {
            htls_set_error(context,HTLS_ERROR_BAD_CERTIFICATE);
            return false;
        }
        if(context->htls_tls_config.hsm_key!=NULL)
        {
            ok=htls_hsm_sign_pq(context,pq_algorithm,content,content_length,signature,&signature_length);
        }
        else
        {
            ok=htls_pq_sign(pq_algorithm,content,content_length,
                            context->htls_tls_config.pq_private_key,context->htls_tls_config.pq_private_key_length,
                            signature,&signature_length);
        }
    }
    else if((scheme==HTLS_SIGNATURE_ALGORITHM_ED25519) || (scheme==HTLS_SIGNATURE_ALGORITHM_ED448))
    {
        if((context->htls_tls_config.hsm_key==NULL)
                && ((context->htls_tls_config.eddsa_private_key==NULL) || (context->htls_tls_config.eddsa_private_key_length==0)))
        {
            return false;
        }
        hx509_private_key_t key;
        memset(&key,0,sizeof(key));
        if(context->htls_tls_config.hsm_key!=NULL)
        {
            key.hsm_key=context->htls_tls_config.hsm_key;
        }
        else
        {
            key.eddsa_secret=context->htls_tls_config.eddsa_private_key;
            key.eddsa_secret_length=context->htls_tls_config.eddsa_private_key_length;
        }
        hx509_signature_algorithm_t algorithm=(scheme==HTLS_SIGNATURE_ALGORITHM_ED25519)?HX509_SIGNATURE_ALGORITHM_ED25519:HX509_SIGNATURE_ALGORITHM_ED448;
        ok=htls_tls_sign_key(context,algorithm,content,content_length,&key,signature,&signature_length);
        htls_secure_zero(&key,sizeof(key));
    }
    else if(htls_tls13_is_gost_sig_scheme(scheme))
    {
        uint8_t curve_index=(uint8_t)(scheme-HTLS_SIGNATURE_SCHEME_GOST_2012_256A);
        const hgost_curve_t *curve=htls_gost_curve_from_index(curve_index);
        bool is512=(curve_index>=4);
        if((curve==NULL) || ((uint8_t)context->htls_tls_config.gost_curve!=curve_index)
                || ((context->certificate_key_type!=HTLS_CERTIFICATE_KEY_GOST_256) && (context->certificate_key_type!=HTLS_CERTIFICATE_KEY_GOST_512))
                || (is512!=(context->certificate_key_type==HTLS_CERTIFICATE_KEY_GOST_512))
                || (signature_capacity<(2*curve->bytes))
                || ((context->htls_tls_config.hsm_key==NULL) && (context->htls_tls_config.gost_private_key==NULL)))
        {
            htls_set_error(context,HTLS_ERROR_BAD_CERTIFICATE);
            return false;
        }
        if(context->htls_tls_config.hsm_key!=NULL)
        {
            ok=htls_hsm_sign_gost(context,is512,content,content_length,signature,&signature_length);
        }
        else
        {
            uint8_t private_key_le[64];
            if(!htls_gost_config_private_le(&context->htls_tls_config,curve,private_key_le))
            {
                htls_secure_zero(private_key_le,sizeof(private_key_le));
                htls_set_error(context,HTLS_ERROR_BAD_CERTIFICATE);
                return false;
            }
            ok=htls_gost_sign_message(curve,private_key_le,content,content_length,signature);
            htls_secure_zero(private_key_le,sizeof(private_key_le));
            if(ok)
            {
                signature_length=2*curve->bytes;
            }
        }
    }
    else if((scheme==HTLS_SIGNATURE_ALGORITHM_ECDSA_SHA256)
            || (scheme==HTLS_SIGNATURE_ALGORITHM_ECDSA_SHA384)
            || (scheme==HTLS_SIGNATURE_ALGORITHM_ECDSA_SHA512)
            || (scheme==HTLS_SIGNATURE_ALGORITHM_ECDSA_BRAINPOOLP256R1TLS13_SHA256)
            || (scheme==HTLS_SIGNATURE_ALGORITHM_ECDSA_BRAINPOOLP384R1TLS13_SHA384)
            || (scheme==HTLS_SIGNATURE_ALGORITHM_ECDSA_BRAINPOOLP512R1TLS13_SHA512))
    {
        if(context->htls_tls_config.hsm_key!=NULL)
        {
            hx509_signature_algorithm_t ecdsa_algorithm=HX509_SIGNATURE_ALGORITHM_ECDSA_SHA256;
            if((scheme==HTLS_SIGNATURE_ALGORITHM_ECDSA_SHA384) || (scheme==HTLS_SIGNATURE_ALGORITHM_ECDSA_BRAINPOOLP384R1TLS13_SHA384))
            {
                ecdsa_algorithm=HX509_SIGNATURE_ALGORITHM_ECDSA_SHA384;
            }
            else if((scheme==HTLS_SIGNATURE_ALGORITHM_ECDSA_SHA512) || (scheme==HTLS_SIGNATURE_ALGORITHM_ECDSA_BRAINPOOLP512R1TLS13_SHA512))
            {
                ecdsa_algorithm=HX509_SIGNATURE_ALGORITHM_ECDSA_SHA512;
            }
            hx509_private_key_t key;
            memset(&key,0,sizeof(key));
            key.hsm_key=context->htls_tls_config.hsm_key;
            ok=htls_tls_sign_key(context,ecdsa_algorithm,content,content_length,&key,signature,&signature_length);
            htls_secure_zero(&key,sizeof(key));
        }
        else
        {
            uint8_t hash[64];
            size_t hash_length=0;
            if((scheme==HTLS_SIGNATURE_ALGORITHM_ECDSA_SHA256) || (scheme==HTLS_SIGNATURE_ALGORITHM_ECDSA_BRAINPOOLP256R1TLS13_SHA256))
            {
                (void)hsha2_sha256(content,content_length,hash);
                hash_length=32;
            }
            else if((scheme==HTLS_SIGNATURE_ALGORITHM_ECDSA_SHA384) || (scheme==HTLS_SIGNATURE_ALGORITHM_ECDSA_BRAINPOOLP384R1TLS13_SHA384))
            {
                (void)hsha2_sha384(content,content_length,hash);
                hash_length=48;
            }
            else
            {
                (void)hsha2_sha512(content,content_length,hash);
                hash_length=64;
            }
            uint16_t named_curve=htls_ec_named_curve_from_config(context->htls_tls_config.ec_curve);
            ok=htls_ecdsa_sign_hash(named_curve,context->htls_tls_config.ec_private_key,context->htls_tls_config.ec_private_key_length,
                                    hash,hash_length,signature,&signature_length);
        }
    }
    else
    {
        if((context->htls_tls_config.hsm_key==NULL)
                && ((context->htls_tls_config.rsa_n==NULL) || (context->htls_tls_config.rsa_d==NULL)))
        {
            return false;
        }
        uint8_t scheme_hash=htls_pss_hash_from_scheme(scheme);
        if(scheme_hash==0)
        {
            return false;
        }
        bool scheme_pss_pss=htls_pss_scheme_is_pss_pss(scheme);
        if((scheme_pss_pss && (context->certificate_key_type!=HTLS_CERTIFICATE_KEY_RSA_PSS))
                || ((!scheme_pss_pss) && (context->certificate_key_type!=HTLS_CERTIFICATE_KEY_RSA)))
        {
            return false;
        }
        hpss_hash_algorithm_t pss_hash=scheme_hash;
        hpss_hash_algorithm_t pss_mgf1_hash=scheme_hash;
        size_t pss_salt_length=hpss_hash_length(scheme_hash);
        if(scheme_pss_pss && context->certificate_pss.flags.has_parameters)
        {
            bool mismatch=(context->certificate_pss.htls_tls_hash!=scheme_hash)
                          ||(context->certificate_pss.mgf_hash!=scheme_hash);
#if HTLS_ENABLE_INTERNAL_TEST_API
            bool test_override=(context->tls13_test_pss_hash_override!=0)
                               ||(context->tls13_test_pss_mgf_override!=0)
                               ||context->tls13_test_pss_salt_override_set;
#else
            bool test_override=false;
#endif
            if(mismatch && !test_override)
            {
                htls_set_error(context,HTLS_ERROR_UNSUPPORTED);
                return false;
            }
        }
#if HTLS_ENABLE_INTERNAL_TEST_API
        if(context->tls13_test_pss_hash_override!=0)
        {
            pss_hash=context->tls13_test_pss_hash_override;
        }
        if(context->tls13_test_pss_mgf_override!=0)
        {
            pss_mgf1_hash=context->tls13_test_pss_mgf_override;
        }
        if(context->tls13_test_pss_salt_override_set && (context->tls13_test_pss_salt_override>=0))
        {
            pss_salt_length=(size_t)context->tls13_test_pss_salt_override;
        }
#endif
        hx509_private_key_t key;
        memset(&key,0,sizeof(key));
        if(context->htls_tls_config.hsm_key!=NULL)
        {
            key.hsm_key=context->htls_tls_config.hsm_key;
        }
        else
        {
            key.rsa_n=context->htls_tls_config.rsa_n;
            key.rsa_n_length=context->htls_tls_config.rsa_n_length;
            key.rsa_e=context->htls_tls_config.rsa_e;
            key.rsa_e_length=context->htls_tls_config.rsa_e_length;
            key.rsa_d=context->htls_tls_config.rsa_d;
            key.rsa_d_length=context->htls_tls_config.rsa_d_length;
            htls_rsa_crt_set_key(&key,&context->htls_tls_config);
        }
        key.pss_hash=pss_hash;
        key.pss_mgf1_hash=pss_mgf1_hash;
        key.pss_salt_length=pss_salt_length;
        ok=htls_tls_sign_key(context,HX509_SIGNATURE_ALGORITHM_RSA_PSS,content,content_length,&key,signature,&signature_length);
        htls_secure_zero(&key,sizeof(key));
    }
    if(!ok)
    {
        return false;
    }
#if HTLS_ENABLE_INTERNAL_TEST_API
    if((context->tls13_test_cv_corrupt_mode==1) && (signature_length>0))
    {
        signature[0]^=0x01;
    }
    if(htls_tls13_test_cv_capture_hook!=NULL)
    {
        htls_tls13_test_cv_capture_hook(htls_tls13_test_cv_capture_usr,content,content_length,signature,signature_length);
    }
#endif
    htls_writer_t writer;
    htls_writer_init(&writer,body,capacity);
    htls_writer_u16(&writer,scheme);
    htls_writer_u16(&writer,(uint16_t)signature_length);
    htls_writer_bytes(&writer,signature,signature_length);
    if(!writer.flags.ok)
    {
        return false;
    }
    *body_length=writer.htls_tls_length;
    return true;
}

static bool htls_tls13_build_certificate_verify(htls_context_t *context,const char *label,uint8_t *body,size_t capacity,size_t *body_length)
{
    if(context==NULL)
    {
        return false;
    }
    uint8_t *signature=NULL;
    size_t signature_capacity=0;
    if(!htls_signature_buffer_alloc(context,context->certificate_key_type,&signature,&signature_capacity))
    {
        return false;
    }
    bool ok=htls_tls13_build_certificate_verify_with_buffer(context,label,body,capacity,body_length,signature,signature_capacity);
    htls_signature_buffer_free(signature,signature_capacity);
    return ok;
}

static bool htls_tls13_parse_certificate_verify(htls_context_t *context,const uint8_t *body,size_t body_length)
{
    htls_reader_t reader;
    htls_reader_init(&reader,body,body_length);
    uint16_t scheme=htls_reader_u16(&reader);
    uint16_t signature_length=htls_reader_u16(&reader);
    const uint8_t *signature=htls_reader_bytes(&reader,signature_length);
    if(!reader.flags.ok || (signature==NULL) || (reader.htls_tls_offset!=reader.htls_tls_length))
    {
        htls_set_error(context,HTLS_ERROR_DECODE);
        return false;
    }
    if(!htls_tls12_signature_scheme_offered(context,scheme))
    {
        htls_set_error(context,HTLS_ERROR_UNSUPPORTED);
        return false;
    }
    uint8_t content[256];
    size_t content_length=0;
    if(!htls_tls13_certificate_verify_content(context,"TLS 1.3, server CertificateVerify",content,&content_length))
    {
        return false;
    }
    bool verified=false;
    if((scheme==HTLS_SIGNATURE_SCHEME_HSM_LMS)
            || (scheme==HTLS_SIGNATURE_SCHEME_HSM_HSS)
            || (scheme==HTLS_SIGNATURE_SCHEME_HSM_XMSS))
    {
        verified=(context->peer_key_type==HTLS_CERTIFICATE_KEY_STATEFUL)
                 && htls_hsm_stateful_verify_spki(context->peer_key.ec.spki,context->peer_key.ec.spki_length,
                                                  scheme,signature,signature_length,content,content_length);
    }
    else if(htls_pq_from_tls_scheme(scheme)!=HTLS_PQ_SIGNATURE_ALGORITHM_NONE)
    {
        htls_pq_signature_algorithm_t pq_algorithm=htls_pq_from_tls_scheme(scheme);
        if((context->peer_key_type!=HTLS_CERTIFICATE_KEY_PQ) || (context->peer_pq_algorithm!=pq_algorithm))
        {
            htls_set_error(context,HTLS_ERROR_UNSUPPORTED);
            return false;
        }
        verified=htls_pq_verify(pq_algorithm,context->peer_key.ec.spki,context->peer_key.ec.spki_length,
                                signature,signature_length,content,content_length);
    }
    else if(htls_tls13_is_gost_sig_scheme(scheme))
    {
        uint8_t curve_index=(uint8_t)(scheme-HTLS_SIGNATURE_SCHEME_GOST_2012_256A);
        const hgost_curve_t *curve=htls_gost_curve_from_index(curve_index);
        bool is512=(curve_index>=4);
        uint8_t expected_type=is512?HTLS_CERTIFICATE_KEY_GOST_512:HTLS_CERTIFICATE_KEY_GOST_256;
        verified=(curve!=NULL) && (context->peer_key_type==expected_type)
                 && (context->peer_gost_curve==curve_index)
                 && htls_gost_verify_message(curve,context->peer_gost_public_key,content,content_length,signature,signature_length);
    }
    else if(scheme==HTLS_SIGNATURE_ALGORITHM_ED25519)
    {
        static const uint8_t oid[]= {0x30,0x05,0x06,0x03,0x2b,0x65,0x70};
        verified=(context->peer_key_type==HTLS_CERTIFICATE_KEY_ED25519)
                 && hx509_public_key_verify(context->peer_key.ec.spki,context->peer_key.ec.spki_length,oid,sizeof(oid),signature,signature_length,content,content_length);
    }
    else if(scheme==HTLS_SIGNATURE_ALGORITHM_ED448)
    {
        static const uint8_t oid[]= {0x30,0x05,0x06,0x03,0x2b,0x65,0x71};
        verified=(context->peer_key_type==HTLS_CERTIFICATE_KEY_ED448)
                 && hx509_public_key_verify(context->peer_key.ec.spki,context->peer_key.ec.spki_length,oid,sizeof(oid),signature,signature_length,content,content_length);
    }
    else if((scheme==HTLS_SIGNATURE_ALGORITHM_ECDSA_SHA256)
            || (scheme==HTLS_SIGNATURE_ALGORITHM_ECDSA_SHA384)
            || (scheme==HTLS_SIGNATURE_ALGORITHM_ECDSA_SHA512)
            || (scheme==HTLS_SIGNATURE_ALGORITHM_ECDSA_BRAINPOOLP256R1TLS13_SHA256)
            || (scheme==HTLS_SIGNATURE_ALGORITHM_ECDSA_BRAINPOOLP384R1TLS13_SHA384)
            || (scheme==HTLS_SIGNATURE_ALGORITHM_ECDSA_BRAINPOOLP512R1TLS13_SHA512))
    {
        static const uint8_t oid_sha256[]= {0x30,0x0a,0x06,0x08,0x2a,0x86,0x48,0xce,0x3d,0x04,0x03,0x02};
        static const uint8_t oid_sha384[]= {0x30,0x0a,0x06,0x08,0x2a,0x86,0x48,0xce,0x3d,0x04,0x03,0x03};
        static const uint8_t oid_sha512[]= {0x30,0x0a,0x06,0x08,0x2a,0x86,0x48,0xce,0x3d,0x04,0x03,0x04};
        const uint8_t *oid=oid_sha256;
        size_t oid_length=sizeof(oid_sha256);
        if((scheme==HTLS_SIGNATURE_ALGORITHM_ECDSA_SHA384) || (scheme==HTLS_SIGNATURE_ALGORITHM_ECDSA_BRAINPOOLP384R1TLS13_SHA384))
        {
            oid=oid_sha384;
            oid_length=sizeof(oid_sha384);
        }
        else if((scheme==HTLS_SIGNATURE_ALGORITHM_ECDSA_SHA512) || (scheme==HTLS_SIGNATURE_ALGORITHM_ECDSA_BRAINPOOLP512R1TLS13_SHA512))
        {
            oid=oid_sha512;
            oid_length=sizeof(oid_sha512);
        }
        bool scheme_matches_curve=htls_tls13_ecdsa_scheme_matches_curve(scheme,context->peer_key.ec.spki,context->peer_key.ec.spki_length);
        verified=(context->peer_key_type==HTLS_CERTIFICATE_KEY_EC) && scheme_matches_curve
                 && hx509_public_key_verify(context->peer_key.ec.spki,context->peer_key.ec.spki_length,oid,oid_length,signature,signature_length,content,content_length);
    }
    else if((scheme==HTLS_SIGNATURE_ALGORITHM_RSA_PSS_RSAE_SHA256)
            || (scheme==HTLS_SIGNATURE_ALGORITHM_RSA_PSS_RSAE_SHA384)
            || (scheme==HTLS_SIGNATURE_ALGORITHM_RSA_PSS_RSAE_SHA512)
            || (scheme==HTLS_SIGNATURE_ALGORITHM_RSA_PSS_PSS_SHA256)
            || (scheme==HTLS_SIGNATURE_ALGORITHM_RSA_PSS_PSS_SHA384)
            || (scheme==HTLS_SIGNATURE_ALGORITHM_RSA_PSS_PSS_SHA512))
    {
        bool pss_pss=(scheme>=HTLS_SIGNATURE_ALGORITHM_RSA_PSS_PSS_SHA256);
        hpss_hash_algorithm_t pss_hash=htls_pss_hash_from_scheme(scheme);
        if((pss_pss && (context->peer_key_type!=HTLS_CERTIFICATE_KEY_RSA_PSS))
                || ((!pss_pss) && (context->peer_key_type!=HTLS_CERTIFICATE_KEY_RSA))
                || (pss_hash==0))
        {
            htls_set_error(context,HTLS_ERROR_UNSUPPORTED);
            return false;
        }
        /* RFC8446: TLS1.3 RSA-PSS签名盐长固定为摘要输出长度;证书参数hash/MGF1必须与方案匹配。 */
        if(pss_pss && context->peer_pss.flags.has_parameters
                && ((context->peer_pss.htls_tls_hash!=pss_hash)
                    || (context->peer_pss.mgf_hash!=pss_hash)))
        {
            htls_set_error(context,HTLS_ERROR_DECRYPT);
            return false;
        }
        hpss_hash_algorithm_t pss_mgf_hash=pss_hash;
        size_t pss_expected_salt_length=hpss_hash_length(pss_hash);
        verified=htls_rsa_pss_verify_dynamic(context->peer_key.rsa.n,context->peer_key.rsa.n_length,
                                             context->peer_key.rsa.e,context->peer_key.rsa.e_length,
                                             pss_hash,pss_mgf_hash,content,content_length,
                                             signature,signature_length,pss_expected_salt_length,true);
    }
    if(!verified)
    {
        htls_set_error(context,HTLS_ERROR_DECRYPT);
        return false;
    }
    return true;
}

static bool htls_tls13_finished_verify_data(htls_context_t *context,bool server,uint8_t *verify_data)
{
    uint8_t transcript_hash[HTLS_MAX_HASH_LENGTH];
    size_t hash_length=0;
    if(!htls_transcript_hash(context,transcript_hash,&hash_length))
    {
        return false;
    }
    const uint8_t *finished_key=server?context->tls13_server_finished_key:context->tls13_client_finished_key;
    return htls_hmac_by_hash(context->prf_hash,finished_key,hash_length,transcript_hash,hash_length,NULL,0,verify_data);
}

static bool htls_tls13_pha_finished_verify_data(htls_context_t *context,bool server,uint8_t *verify_data)
{
    uint8_t transcript_hash[HTLS_MAX_HASH_LENGTH];
    size_t hash_length=0;
    if(!htls_transcript_hash(context,transcript_hash,&hash_length))
    {
        return false;
    }
    const uint8_t *secret=server?context->tls13_server_ap_secret:context->tls13_client_ap_secret;
    uint8_t finished_key[HTLS_MAX_HASH_LENGTH];
    if(!htls_hkdf_expand_label(context->flags.dtls13,context->prf_hash,secret,hash_length,"finished",NULL,0,finished_key,hash_length))
    {
        return false;
    }
    bool ok=htls_hmac_by_hash(context->prf_hash,finished_key,hash_length,transcript_hash,hash_length,NULL,0,verify_data);
    htls_secure_zero(finished_key,sizeof(finished_key));
    return ok;
}

static htls_result_t htls_tls13_pha_client_continue(htls_context_t *context)
{
    if((context==NULL) || (context->htls_tls_role!=HTLS_ROLE_CLIENT)
            || !context->flags.tls13_pha_active || (context->tls13_state==NULL)
            || (context->htls_tls_state!=HTLS_STATE_CONNECTED))
    {
        return HTLS_OK;
    }
    htls_result_t result=htls_flush(context);
    if(result!=HTLS_OK)
    {
        return result;
    }
    if(context->flags.dtls)
    {
        result=h_htls_dtls_resume_handshake_send(context);
        if(result!=HTLS_OK)
        {
            return result;
        }
    }
    uint8_t request_context_length=(uint8_t)context->tls13_state->pha_context_length;
    while(context->tls13_state->pha_step<3)
    {
        uint8_t step=context->tls13_state->pha_step;
        if(step==0)
        {
            size_t body_length=0;
            if(context->flags.client_certificate_present)
            {
                if(!htls_tls13_build_certificate(context,context->message_buffer+4,context->message_capacity-4,&body_length))
                {
                    context->flags.tls13_pha_active=false;
                    htls_ops_emit_pha(context,false,(uint32_t)((context->htls_tls_error!=HTLS_ERROR_NONE)?context->htls_tls_error:HTLS_ERROR_INTERNAL));
                    return HTLS_ERROR;
                }
            }
            else
            {
                uint8_t *body=context->message_buffer+4;
                if(((size_t)1+request_context_length+3)>context->message_capacity)
                {
                    context->flags.tls13_pha_active=false;
                    htls_ops_emit_pha(context,false,(uint32_t)((context->htls_tls_error!=HTLS_ERROR_NONE)?context->htls_tls_error:HTLS_ERROR_INTERNAL));
                    return HTLS_ERROR;
                }
                body[0]=request_context_length;
                if(request_context_length>0)
                {
                    memcpy(body+1,context->tls13_state->pha_context,request_context_length);
                }
                body[1+request_context_length]=0;
                body[2+request_context_length]=0;
                body[3+request_context_length]=0;
                body_length=1+request_context_length+3;
            }
            result=htls_send_handshake(context,HTLS_HANDSHAKE_CERTIFICATE,context->message_buffer+4,body_length);
            if(result!=HTLS_ERROR)
            {
                context->tls13_state->pha_step=1;
            }
        }
        else if(step==1)
        {
            if(context->flags.client_certificate_present)
            {
                size_t body_length=0;
                if(!htls_tls13_build_certificate_verify(context,"TLS 1.3, client CertificateVerify",context->message_buffer+4,context->message_capacity-4,&body_length))
                {
                    context->flags.tls13_pha_active=false;
                    htls_ops_emit_pha(context,false,(uint32_t)((context->htls_tls_error!=HTLS_ERROR_NONE)?context->htls_tls_error:HTLS_ERROR_INTERNAL));
                    return HTLS_ERROR;
                }
                result=htls_send_handshake(context,HTLS_HANDSHAKE_CERTIFICATE_VERIFY,context->message_buffer+4,body_length);
                if(result!=HTLS_ERROR)
                {
                    context->tls13_state->pha_step=2;
                }
            }
            else
            {
                context->tls13_state->pha_step=2;
                result=HTLS_OK;
            }
        }
        else
        {
            uint8_t verify_data[HTLS_MAX_HASH_LENGTH];
            if((context->tls13_hash_length==0) || (context->tls13_hash_length>sizeof(verify_data))
                    || !htls_tls13_pha_finished_verify_data(context,false,verify_data))
            {
                context->flags.tls13_pha_active=false;
                return HTLS_ERROR;
            }
            result=htls_send_handshake(context,HTLS_HANDSHAKE_FINISHED,verify_data,context->tls13_hash_length);
            if(result!=HTLS_ERROR)
            {
                context->tls13_state->pha_step=3;
            }
        }
        if(result==HTLS_ERROR)
        {
            context->flags.tls13_pha_active=false;
            return HTLS_ERROR;
        }
        if(result!=HTLS_OK)
        {
            bool pending=(context->flags.dtls) && (context->dtls_state!=NULL)
                         && context->dtls_state->flags.handshake_tx_pending;
            if((context->tls13_state->pha_step>=3) && !pending)
            {
                context->flags.tls13_pha_active=false;
                if(!context->flags.tls13_pha_complete)
                {
                    context->flags.tls13_pha_complete=true;
                    htls_ops_emit_pha(context,true,0);
                }
            }
            return result;
        }
    }
    context->flags.tls13_pha_active=false;
    if(!context->flags.tls13_pha_complete)
    {
        context->flags.tls13_pha_complete=true;
        htls_ops_emit_pha(context,true,0);
    }
    return HTLS_OK;
}

static bool htls_tls13_pha_client_handle(htls_context_t *context,const uint8_t *message,size_t message_length)
{
    if((context==NULL) || (message==NULL) || (message_length<4) || (context->tls13_state==NULL))
    {
        return false;
    }
    htls_reader_t reader;
    htls_reader_init(&reader,message+4,message_length-4);
    uint8_t request_context_length=htls_reader_u8(&reader);
    const uint8_t *request_context=htls_reader_bytes(&reader,request_context_length);
    uint16_t extensions_length=htls_reader_u16(&reader);
    (void)htls_reader_bytes(&reader,extensions_length);
    if(!reader.flags.ok || (request_context_length>sizeof(context->tls13_state->pha_context))
            || ((request_context_length>0) && (request_context==NULL)))
    {
        htls_set_error(context,HTLS_ERROR_DECODE);
        return false;
    }
    if(!htls_tls13_pha_prepare(context))
    {
        return false;
    }
    memcpy(context->tls13_state->pha_context,request_context,request_context_length);
    context->tls13_state->pha_context_length=request_context_length;
    if(!htls_tls13_parse_certificate_request(context,message+4,message_length-4))
    {
        return false;
    }
    if(!htls_transcript_update(context,message,message_length))
    {
        return false;
    }
    bool has_certificate=((context->htls_tls_config.certificate_chain_count>0)
                          || ((context->htls_tls_config.certificate!=NULL) && (context->htls_tls_config.certificate_length>0)))
                         && htls_client_certificate_compatible(context);
    context->flags.client_certificate_present=has_certificate;
    context->flags.tls13_pha_active=true;
    context->flags.tls13_pha_complete=false;
    context->tls13_state->pha_step=0;
    htls_result_t result=htls_tls13_pha_client_continue(context);
    if(result==HTLS_ERROR)
    {
        htls_ops_emit_pha(context,false,(uint32_t)((context->htls_tls_error!=HTLS_ERROR_NONE)?context->htls_tls_error:HTLS_ERROR_INTERNAL));
        return false;
    }
    return true;
}

static bool htls_tls13_pha_server_handle(htls_context_t *context,const uint8_t *message,size_t message_length)
{
    if((context==NULL) || (message==NULL) || (message_length<4) || (context->tls13_state==NULL))
    {
        return false;
    }
    if(!context->flags.tls13_pha_pending)
    {
        return false;
    }
    uint8_t type=message[0];
    size_t body_length=message_length-4;
    if(((type==HTLS_HANDSHAKE_CERTIFICATE) || (type==HTLS_HANDSHAKE_COMPRESSED_CERTIFICATE))
            && (context->tls13_state->pha_step==0))
    {
        bool certificate_ok=false;
        if(type==HTLS_HANDSHAKE_CERTIFICATE)
        {
            certificate_ok=htls_tls13_parse_client_certificate(context,message+4,body_length);
        }
        else if(body_length>=8)
        {
            uint16_t algorithm=(uint16_t)(((uint16_t)message[4]<<8)|message[5]);
            uint32_t uncompressed_length=((uint32_t)message[6]<<16)|((uint32_t)message[7]<<8)|message[8];
            uint32_t compressed_length=((uint32_t)message[9]<<16)|((uint32_t)message[10]<<8)|message[11];
            if((algorithm==1) && (uncompressed_length<=context->message_capacity) && (uncompressed_length>0)
                    && (compressed_length>0) && ((8+compressed_length)==body_length))
            {
                unsigned long actual_length=uncompressed_length;
                if(hzlib_uncompress(context->message_buffer,&actual_length,message+12,compressed_length)
                        && (actual_length==uncompressed_length))
                {
                    certificate_ok=htls_tls13_parse_client_certificate(context,context->message_buffer,actual_length);
                }
            }
        }
        if(!certificate_ok)
        {
            htls_ops_emit_client_certificate(context,false,(uint32_t)((context->htls_tls_error!=HTLS_ERROR_NONE)?context->htls_tls_error:HTLS_ERROR_BAD_CERTIFICATE));
            return false;
        }
        htls_ops_emit_client_certificate(context,true,0);
        if(!htls_transcript_update(context,message,message_length))
        {
            return false;
        }
        context->tls13_state->pha_step=context->flags.client_certificate_present?1:2;
        return true;
    }
    if((type==HTLS_HANDSHAKE_CERTIFICATE_VERIFY) && (context->tls13_state->pha_step==1))
    {
        if(!htls_tls13_parse_client_certificate_verify(context,message+4,body_length))
        {
            return false;
        }
        if(!htls_transcript_update(context,message,message_length))
        {
            return false;
        }
        context->tls13_state->pha_step=2;
        return true;
    }
    if((type==HTLS_HANDSHAKE_FINISHED) && (context->tls13_state->pha_step==2))
    {
        if((context->tls13_hash_length==0) || (body_length!=context->tls13_hash_length))
        {
            htls_set_error(context,HTLS_ERROR_DECODE);
            return false;
        }
        uint8_t verify_data[HTLS_MAX_HASH_LENGTH];
        if(!htls_tls13_pha_finished_verify_data(context,false,verify_data)
                || !htls_secure_equal(verify_data,message+4,context->tls13_hash_length))
        {
            htls_set_error(context,HTLS_ERROR_DECRYPT);
            return false;
        }
        if(!htls_transcript_update(context,message,message_length))
        {
            return false;
        }
        context->flags.tls13_pha_pending=false;
        context->flags.tls13_pha_complete=true;
        context->tls13_state->pha_step=3;
        htls_ops_emit_pha(context,true,0);
        return true;
    }
    htls_set_error(context,HTLS_ERROR_PROTOCOL);
    return false;
}

static void htls_tls13_apply_compressed_certificate_test_mode(htls_context_t *context,uint8_t *body,size_t compressed_length)
{
#if HTLS_ENABLE_INTERNAL_TEST_API
    uint8_t mode=context->compressed_certificate_test_mode;
#else
    uint8_t mode=0;
    (void)context;
#endif
    if((mode==0) || (body==NULL) || (compressed_length==0))
    {
        return;
    }
    switch(mode)
    {
    case 1:
    {
        /* 声明的解压长度比实际大1。 */
        uint32_t length=((uint32_t)body[2]<<16)|((uint32_t)body[3]<<8)|body[4];
        length++;
        body[2]=(uint8_t)(length>>16);
        body[3]=(uint8_t)(length>>8);
        body[4]=(uint8_t)length;
        break;
    }
    case 2:
    {
        /* 声明的压缩长度比实际大1。 */
        uint32_t length=((uint32_t)body[5]<<16)|((uint32_t)body[6]<<8)|body[7];
        length++;
        body[5]=(uint8_t)(length>>16);
        body[6]=(uint8_t)(length>>8);
        body[7]=(uint8_t)length;
        break;
    }
    case 3:
        /* 破坏zlib流。 */
        body[8]^=0xFF;
        break;
    case 4:
        /* 解压炸弹：声明超大长度。 */
        body[2]=0xFF;
        body[3]=0xFF;
        body[4]=0xFF;
        break;
    case 5:
        /* 不支持的压缩算法。 */
        body[0]=0;
        body[1]=2;
        break;
    default:
        break;
    }
}

static htls_result_t htls_tls13_client_step(htls_context_t *context)
{
    switch(context->htls_tls_state)
    {
    case HTLS_STATE_CLIENT_TLS13_WAIT_ENCRYPTED_EXTENSIONS:
    {
        uint8_t type=0;
        const uint8_t *body=NULL;
        size_t body_length=0;
        size_t total_length=0;
        int result=htls_handshake_peek(context,&type,&body,&body_length,&total_length);
        if(result!=0)
        {
            return (result==HTLS_WANT_READ)?HTLS_WANT_READ:HTLS_ERROR;
        }
        if((type!=HTLS_HANDSHAKE_ENCRYPTED_EXTENSIONS) || !htls_tls13_parse_encrypted_extensions(context,body,body_length))
        {
            return HTLS_ERROR;
        }
        if(!htls_transcript_update(context,context->handshake_buffer,total_length))
        {
            return HTLS_ERROR;
        }
        htls_handshake_drop(context,total_length);
        context->htls_tls_state=context->flags.tls13_psk_selected?HTLS_STATE_CLIENT_TLS13_WAIT_FINISHED:HTLS_STATE_CLIENT_TLS13_WAIT_CERTIFICATE_REQUEST;
        return HTLS_OK;
    }
    case HTLS_STATE_CLIENT_TLS13_WAIT_CERTIFICATE_REQUEST:
    {
        uint8_t type=0;
        const uint8_t *body=NULL;
        size_t body_length=0;
        size_t total_length=0;
        int result=htls_handshake_peek(context,&type,&body,&body_length,&total_length);
        if(result!=0)
        {
            return (result==HTLS_WANT_READ)?HTLS_WANT_READ:HTLS_ERROR;
        }
        if(type==HTLS_HANDSHAKE_CERTIFICATE_REQUEST)
        {
            if(!htls_tls13_parse_certificate_request(context,body,body_length))
            {
                return HTLS_ERROR;
            }
            if(!htls_transcript_update(context,context->handshake_buffer,total_length))
            {
                return HTLS_ERROR;
            }
            htls_handshake_drop(context,total_length);
        }
        context->htls_tls_state=HTLS_STATE_CLIENT_TLS13_WAIT_CERTIFICATE;
        return HTLS_OK;
    }
    case HTLS_STATE_CLIENT_TLS13_WAIT_CERTIFICATE:
    {
        uint8_t type=0;
        const uint8_t *body=NULL;
        size_t body_length=0;
        size_t total_length=0;
        int result=htls_handshake_peek(context,&type,&body,&body_length,&total_length);
        if(result!=0)
        {
            return (result==HTLS_WANT_READ)?HTLS_WANT_READ:HTLS_ERROR;
        }
        bool certificate_ok=false;
        if(type==HTLS_HANDSHAKE_CERTIFICATE)
        {
            certificate_ok=htls_tls13_parse_certificate(context,body,body_length);
        }
        else if((type==HTLS_HANDSHAKE_COMPRESSED_CERTIFICATE) && (body_length>=8))
        {
            uint16_t algorithm=(uint16_t)(((uint16_t)body[0]<<8)|body[1]);
            uint32_t uncompressed_length=((uint32_t)body[2]<<16)|((uint32_t)body[3]<<8)|body[4];
            uint32_t compressed_length=((uint32_t)body[5]<<16)|((uint32_t)body[6]<<8)|body[7];
            if((algorithm==1) && (uncompressed_length<=context->message_capacity) && (uncompressed_length>0)
                    && (compressed_length>0) && ((8+compressed_length)==body_length))
            {
                unsigned long actual_length=uncompressed_length;
                if(hzlib_uncompress(context->message_buffer,&actual_length,body+8,compressed_length)
                        && (actual_length==uncompressed_length))
                {
                    certificate_ok=htls_tls13_parse_certificate(context,context->message_buffer,actual_length);
                }
            }
        }
        if(!certificate_ok)
        {
            htls_set_error(context,HTLS_ERROR_BAD_CERTIFICATE);
            return HTLS_ERROR;
        }
        if(!htls_transcript_update(context,context->handshake_buffer,total_length))
        {
            return HTLS_ERROR;
        }
        htls_handshake_drop(context,total_length);
        context->htls_tls_state=HTLS_STATE_CLIENT_TLS13_WAIT_CERTIFICATE_VERIFY;
        return HTLS_OK;
    }
    case HTLS_STATE_CLIENT_TLS13_WAIT_CERTIFICATE_VERIFY:
    {
        uint8_t type=0;
        const uint8_t *body=NULL;
        size_t body_length=0;
        size_t total_length=0;
        int result=htls_handshake_peek(context,&type,&body,&body_length,&total_length);
        if(result!=0)
        {
            return (result==HTLS_WANT_READ)?HTLS_WANT_READ:HTLS_ERROR;
        }
        if((type!=HTLS_HANDSHAKE_CERTIFICATE_VERIFY) || !htls_tls13_parse_certificate_verify(context,body,body_length))
        {
            return HTLS_ERROR;
        }
        if(!htls_transcript_update(context,context->handshake_buffer,total_length))
        {
            return HTLS_ERROR;
        }
        htls_handshake_drop(context,total_length);
        context->htls_tls_state=HTLS_STATE_CLIENT_TLS13_WAIT_FINISHED;
        return HTLS_OK;
    }
    case HTLS_STATE_CLIENT_TLS13_WAIT_FINISHED:
    {
        uint8_t type=0;
        const uint8_t *body=NULL;
        size_t body_length=0;
        size_t total_length=0;
        int result=htls_handshake_peek(context,&type,&body,&body_length,&total_length);
        if(result!=0)
        {
            return (result==HTLS_WANT_READ)?HTLS_WANT_READ:HTLS_ERROR;
        }
        if((type!=HTLS_HANDSHAKE_FINISHED) || (body_length!=context->tls13_hash_length))
        {
            return HTLS_ERROR;
        }
        uint8_t verify_data[HTLS_MAX_HASH_LENGTH];
        if(!htls_tls13_finished_verify_data(context,true,verify_data)
                || !htls_secure_equal(verify_data,body,context->tls13_hash_length))
        {
            htls_set_error(context,HTLS_ERROR_DECRYPT);
            return HTLS_ERROR;
        }
        if(!htls_transcript_update(context,context->handshake_buffer,total_length))
        {
            return HTLS_ERROR;
        }
        htls_handshake_drop(context,total_length);
        if(!htls_tls13_derive_application_secrets(context)
                || !htls_tls13_install_traffic_keys(context,false,context->tls13_server_ap_secret,context->tls13_hash_length))
        {
            return HTLS_ERROR;
        }
        memcpy(context->tls13_read_traffic_secret,context->tls13_server_ap_secret,context->tls13_hash_length);
        memcpy(context->tls13_write_traffic_secret,context->tls13_client_ap_secret,context->tls13_hash_length);
        context->read_sequence=0;
        if(context->flags.dtls13 && (context->dtls_state!=NULL))
        {
            context->dtls_state->dtls13_read_epoch=3;
        }
        context->htls_tls_state=context->flags.client_certificate_requested?HTLS_STATE_CLIENT_TLS13_SEND_CERTIFICATE:HTLS_STATE_CLIENT_TLS13_SEND_FINISHED;
        return HTLS_OK;
    }
    case HTLS_STATE_CLIENT_TLS13_SEND_CERTIFICATE:
    {
        bool has_certificate=((context->htls_tls_config.certificate_chain_count>0)
                              || ((context->htls_tls_config.certificate!=NULL) && (context->htls_tls_config.certificate_length>0)))
                             && htls_client_certificate_compatible(context);
        htls_result_t result=HTLS_OK;
        context->flags.client_certificate_present=false;
        if(has_certificate)
        {
            size_t body_length=0;
            if(!htls_tls13_build_certificate(context,context->message_buffer+4,context->message_capacity-4,&body_length))
            {
                return HTLS_ERROR;
            }
            bool compressed=false;
            if(context->flags.tls13_client_cert_zlib && !HTLS_TLS13_CERT_COMPRESSION_DISABLED(context) && (body_length>=16))
            {
                unsigned long compressed_length=context->handshake_capacity;
                if(hzlib_compress2(context->handshake_buffer,&compressed_length,context->message_buffer+4,body_length,6)
                        && ((compressed_length+8)<body_length))
                {
                    uint8_t *body=context->message_buffer+4;
                    body[0]=0;
                    body[1]=1;
                    body[2]=(uint8_t)(body_length>>16);
                    body[3]=(uint8_t)(body_length>>8);
                    body[4]=(uint8_t)body_length;
                    body[5]=(uint8_t)(compressed_length>>16);
                    body[6]=(uint8_t)(compressed_length>>8);
                    body[7]=(uint8_t)compressed_length;
                    memcpy(body+8,context->handshake_buffer,compressed_length);
                    htls_tls13_apply_compressed_certificate_test_mode(context,body,compressed_length);
                    result=htls_send_handshake(context,HTLS_HANDSHAKE_COMPRESSED_CERTIFICATE,body,8+compressed_length);
                    compressed=true;
                }
            }
            if(!compressed)
            {
                result=htls_send_handshake(context,HTLS_HANDSHAKE_CERTIFICATE,context->message_buffer+4,body_length);
            }
            context->flags.client_certificate_present=true;
        }
        else
        {
            static const uint8_t empty_certificate[4]={0,0,0,0};
            result=htls_send_handshake(context,HTLS_HANDSHAKE_CERTIFICATE,empty_certificate,sizeof(empty_certificate));
        }
        if(result==HTLS_ERROR)
        {
            return HTLS_ERROR;
        }
        context->htls_tls_state=context->flags.client_certificate_present?HTLS_STATE_CLIENT_TLS13_SEND_CERTIFICATE_VERIFY:HTLS_STATE_CLIENT_TLS13_SEND_FINISHED;
        return result;
    }
    case HTLS_STATE_CLIENT_TLS13_SEND_CERTIFICATE_VERIFY:
    {
        size_t body_length=0;
        if(!htls_tls13_build_certificate_verify(context,"TLS 1.3, client CertificateVerify",context->message_buffer+4,context->message_capacity-4,&body_length))
        {
            return HTLS_ERROR;
        }
        htls_result_t result=htls_send_handshake(context,HTLS_HANDSHAKE_CERTIFICATE_VERIFY,context->message_buffer+4,body_length);
        if(result==HTLS_ERROR)
        {
            return HTLS_ERROR;
        }
        context->htls_tls_state=HTLS_STATE_CLIENT_TLS13_SEND_FINISHED;
        return result;
    }
    case HTLS_STATE_CLIENT_TLS13_SEND_FINISHED:
    {
        if(!context->flags.dtls13 && !context->flags.quic && context->flags.tls13_early_data_offered && context->flags.tls13_early_data_accepted
                && !context->flags.tls13_early_data_ended)
        {
            htls_result_t end_result=htls_send_handshake_early(context,HTLS_HANDSHAKE_END_OF_EARLY_DATA,NULL,0);
            if(end_result==HTLS_ERROR)
            {
                return HTLS_ERROR;
            }
            context->flags.tls13_early_data_ended=true;
        }
        uint8_t verify_data[HTLS_MAX_HASH_LENGTH];
        if(!htls_tls13_finished_verify_data(context,false,verify_data))
        {
            return HTLS_ERROR;
        }
        htls_result_t result=htls_send_handshake(context,HTLS_HANDSHAKE_FINISHED,verify_data,context->tls13_hash_length);
        if(result==HTLS_ERROR)
        {
            return HTLS_ERROR;
        }
        if(!htls_tls13_derive_resumption_master_secret(context))
        {
            return HTLS_ERROR;
        }
        if(!htls_tls13_install_traffic_keys(context,true,context->tls13_client_ap_secret,context->tls13_hash_length))
        {
            return HTLS_ERROR;
        }
        memcpy(context->tls13_write_traffic_secret,context->tls13_client_ap_secret,context->tls13_hash_length);
        context->write_sequence=0;
        if(context->flags.dtls13 && (context->dtls_state!=NULL))
        {
            context->dtls_state->dtls13_write_epoch=3;
            context->flags.tls13_early_data_ended=true;
        }
        if(context->flags.quic)
        {
            context->flags.tls13_early_data_ended=true;
        }
        if((context->tls13_state!=NULL) && context->tls13_state->ech_rejected
                && !context->htls_tls_config.flags.ech_fallback)
        {
            /* RFC 9849 6.1.6：ECH被拒且策略为abort，完成outer认证后以ech_required终止。 */
            htls_set_error(context,HTLS_ERROR_ECH_REJECTED);
            return HTLS_ERROR;
        }
        context->htls_tls_state=HTLS_STATE_CONNECTED;
        return result;
    }
    default:
        break;
    }
    return HTLS_ERROR;
}

static htls_result_t htls_tls13_server_step(htls_context_t *context)
{
    switch(context->htls_tls_state)
    {
    case HTLS_STATE_SERVER_TLS13_SEND_SERVER_HELLO:
    {
        bool ech_accepted=(context->tls13_state!=NULL) && context->tls13_state->ech_accepted;
        uint8_t saved_server_random[32];
        if(ech_accepted)
        {
            memcpy(saved_server_random,context->server_random,sizeof(saved_server_random));
            memset(context->server_random+24,0,8);
        }
        size_t body_length=0;
        if(!htls_tls13_build_server_hello(context,context->message_buffer+4,context->message_capacity-4,&body_length))
        {
            return HTLS_ERROR;
        }
        if(ech_accepted)
        {
            htls_ech_transcript_snapshot_t snapshot;
            htls_ech_transcript_snapshot(context,&snapshot);
            uint8_t header[4];
            header[0]=HTLS_HANDSHAKE_SERVER_HELLO;
            header[1]=(uint8_t)(body_length>>16);
            header[2]=(uint8_t)(body_length>>8);
            header[3]=(uint8_t)body_length;
            uint8_t transcript_hash[HTLS_MAX_HASH_LENGTH];
            size_t transcript_hash_length=0;
            uint8_t confirmation[8];
            bool ok=htls_transcript_update(context,header,sizeof(header))
                    && htls_transcript_update(context,context->message_buffer+4,body_length)
                    && htls_transcript_hash(context,transcript_hash,&transcript_hash_length)
                    && htls_ech_confirmation(context,transcript_hash,transcript_hash_length,confirmation);
            htls_ech_transcript_restore(context,&snapshot);
            if(!ok)
            {
                return HTLS_ERROR;
            }
#if HTLS_ENABLE_INTERNAL_TEST_API
            if(htls_ech_corrupt_confirmation_flag)
            {
                confirmation[0]^=0xFF;
            }
#endif
            memcpy(context->server_random,saved_server_random,sizeof(saved_server_random));
            memcpy(context->server_random+24,confirmation,8);
            memcpy(context->message_buffer+4+2+24,confirmation,8);
        }
        htls_result_t result=htls_send_handshake(context,HTLS_HANDSHAKE_SERVER_HELLO,context->message_buffer+4,body_length);
        if(result==HTLS_ERROR)
        {
            return HTLS_ERROR;
        }
        context->htls_tls_state=HTLS_STATE_SERVER_TLS13_SEND_SERVER_HELLO_FINALIZE;
        return result;
    }
    case HTLS_STATE_SERVER_TLS13_SEND_SERVER_HELLO_FINALIZE:
    {
        htls_result_t result=HTLS_OK;
        htls_result_t ccs_result=htls_send_compat_change_cipher_spec(context);
        if(ccs_result==HTLS_ERROR)
        {
            return HTLS_ERROR;
        }
        if((ccs_result==HTLS_WANT_WRITE) && !context->flags.nonblocking)
        {
            return HTLS_ERROR;
        }
        if(!htls_tls13_derive_server_handshake_keys(context))
        {
            return HTLS_ERROR;
        }
        context->htls_tls_state=HTLS_STATE_SERVER_TLS13_SEND_ENCRYPTED_EXTENSIONS;
        if((ccs_result==HTLS_WANT_WRITE) && context->flags.nonblocking)
        {
            result=HTLS_WANT_WRITE;
        }
        return result;
    }
    case HTLS_STATE_SERVER_TLS13_SEND_ENCRYPTED_EXTENSIONS:
    {
        size_t body_length=0;
        if(!htls_tls13_build_encrypted_extensions(context,context->message_buffer+4,context->message_capacity-4,&body_length))
        {
            return HTLS_ERROR;
        }
        htls_result_t result=htls_send_handshake(context,HTLS_HANDSHAKE_ENCRYPTED_EXTENSIONS,context->message_buffer+4,body_length);
        if(result==HTLS_ERROR)
        {
            return HTLS_ERROR;
        }
        if(context->flags.tls13_psk_selected)
        {
            context->htls_tls_state=HTLS_STATE_SERVER_TLS13_SEND_FINISHED;
        }
        else
        {
            context->htls_tls_state=htls_tls13_server_requests_client_certificate(context)?HTLS_STATE_SERVER_TLS13_SEND_CERTIFICATE_REQUEST:HTLS_STATE_SERVER_TLS13_SEND_CERTIFICATE;
        }
        return result;
    }
    case HTLS_STATE_SERVER_TLS13_SEND_CERTIFICATE_REQUEST:
    {
        size_t body_length=0;
        if(!htls_tls13_build_certificate_request(context,context->message_buffer+4,context->message_capacity-4,&body_length))
        {
            return HTLS_ERROR;
        }
        htls_result_t result=htls_send_handshake(context,HTLS_HANDSHAKE_CERTIFICATE_REQUEST,context->message_buffer+4,body_length);
        if(result==HTLS_ERROR)
        {
            return HTLS_ERROR;
        }
        context->flags.client_certificate_requested=true;
        context->htls_tls_state=HTLS_STATE_SERVER_TLS13_SEND_CERTIFICATE;
        return result;
    }
    case HTLS_STATE_SERVER_TLS13_SEND_CERTIFICATE:
    {
        size_t body_length=0;
        if(!htls_tls13_build_certificate(context,context->message_buffer+4,context->message_capacity-4,&body_length))
        {
            return HTLS_ERROR;
        }
        htls_result_t result=HTLS_OK;
        bool compressed=false;
        if(context->flags.tls13_peer_zlib_cert && !HTLS_TLS13_CERT_COMPRESSION_DISABLED(context) && (body_length>=16))
        {
            unsigned long compressed_length=context->handshake_capacity;
            if(hzlib_compress2(context->handshake_buffer,&compressed_length,context->message_buffer+4,body_length,6)
                    && ((compressed_length+8)<body_length))
            {
                uint8_t *body=context->message_buffer+4;
                body[0]=0;
                body[1]=1;
                body[2]=(uint8_t)(body_length>>16);
                body[3]=(uint8_t)(body_length>>8);
                body[4]=(uint8_t)body_length;
                body[5]=(uint8_t)(compressed_length>>16);
                body[6]=(uint8_t)(compressed_length>>8);
                body[7]=(uint8_t)compressed_length;
                memcpy(body+8,context->handshake_buffer,compressed_length);
                htls_tls13_apply_compressed_certificate_test_mode(context,body,compressed_length);
                result=htls_send_handshake(context,HTLS_HANDSHAKE_COMPRESSED_CERTIFICATE,body,8+compressed_length);
                compressed=true;
            }
        }
        if(!compressed)
        {
            result=htls_send_handshake(context,HTLS_HANDSHAKE_CERTIFICATE,context->message_buffer+4,body_length);
        }
        if(result==HTLS_ERROR)
        {
            return HTLS_ERROR;
        }
        context->htls_tls_state=HTLS_STATE_SERVER_TLS13_SEND_CERTIFICATE_VERIFY;
        return result;
    }
    case HTLS_STATE_SERVER_TLS13_SEND_CERTIFICATE_VERIFY:
    {
        size_t body_length=0;
        if(!htls_tls13_build_certificate_verify(context,"TLS 1.3, server CertificateVerify",context->message_buffer+4,context->message_capacity-4,&body_length))
        {
            return HTLS_ERROR;
        }
        htls_result_t result=htls_send_handshake(context,HTLS_HANDSHAKE_CERTIFICATE_VERIFY,context->message_buffer+4,body_length);
        if(result==HTLS_ERROR)
        {
            return HTLS_ERROR;
        }
        context->htls_tls_state=HTLS_STATE_SERVER_TLS13_SEND_FINISHED;
        return result;
    }
    case HTLS_STATE_SERVER_TLS13_SEND_FINISHED:
    {
        uint8_t verify_data[HTLS_MAX_HASH_LENGTH];
        if(!htls_tls13_finished_verify_data(context,true,verify_data))
        {
            return HTLS_ERROR;
        }
        htls_result_t result=htls_send_handshake(context,HTLS_HANDSHAKE_FINISHED,verify_data,context->tls13_hash_length);
        if(result==HTLS_ERROR)
        {
            return HTLS_ERROR;
        }
        if(!htls_tls13_derive_application_secrets(context)
                || !htls_tls13_install_traffic_keys(context,true,context->tls13_server_ap_secret,context->tls13_hash_length))
        {
            return HTLS_ERROR;
        }
        memcpy(context->tls13_write_traffic_secret,context->tls13_server_ap_secret,context->tls13_hash_length);
        memcpy(context->tls13_read_traffic_secret,context->tls13_client_ap_secret,context->tls13_hash_length);
        context->write_sequence=0;
        if(context->flags.dtls13 && (context->dtls_state!=NULL))
        {
            context->dtls_state->dtls13_write_epoch=3;
        }
        context->htls_tls_state=context->flags.client_certificate_requested?HTLS_STATE_SERVER_TLS13_WAIT_CLIENT_CERTIFICATE:HTLS_STATE_SERVER_TLS13_WAIT_FINISHED;
        return result;
    }
    case HTLS_STATE_SERVER_TLS13_WAIT_CLIENT_CERTIFICATE:
    {
        uint8_t type=0;
        const uint8_t *body=NULL;
        size_t body_length=0;
        size_t total_length=0;
        int result=htls_handshake_peek(context,&type,&body,&body_length,&total_length);
        if(result!=0)
        {
            return (result==HTLS_WANT_READ)?HTLS_WANT_READ:HTLS_ERROR;
        }
        bool certificate_ok=false;
        if(type==HTLS_HANDSHAKE_CERTIFICATE)
        {
            certificate_ok=htls_tls13_parse_client_certificate(context,body,body_length);
        }
        else if((type==HTLS_HANDSHAKE_COMPRESSED_CERTIFICATE) && (body_length>=8))
        {
            uint16_t algorithm=(uint16_t)(((uint16_t)body[0]<<8)|body[1]);
            uint32_t uncompressed_length=((uint32_t)body[2]<<16)|((uint32_t)body[3]<<8)|body[4];
            uint32_t compressed_length=((uint32_t)body[5]<<16)|((uint32_t)body[6]<<8)|body[7];
            if((algorithm==1) && (uncompressed_length<=context->message_capacity) && (uncompressed_length>0)
                    && (compressed_length>0) && ((8+compressed_length)==body_length))
            {
                unsigned long actual_length=uncompressed_length;
                if(hzlib_uncompress(context->message_buffer,&actual_length,body+8,compressed_length)
                        && (actual_length==uncompressed_length))
                {
                    certificate_ok=htls_tls13_parse_client_certificate(context,context->message_buffer,actual_length);
                }
            }
        }
        if(!certificate_ok)
        {
            if(context->htls_tls_error==HTLS_ERROR_NONE)
            {
                htls_set_error(context,HTLS_ERROR_BAD_CERTIFICATE);
            }
            htls_ops_emit_client_certificate(context,false,(uint32_t)context->htls_tls_error);
            return HTLS_ERROR;
        }
        htls_ops_emit_client_certificate(context,true,0);
        if(!htls_transcript_update(context,context->handshake_buffer,total_length))
        {
            return HTLS_ERROR;
        }
        htls_handshake_drop(context,total_length);
        context->htls_tls_state=context->flags.client_certificate_present?HTLS_STATE_SERVER_TLS13_WAIT_CLIENT_CERTIFICATE_VERIFY:HTLS_STATE_SERVER_TLS13_WAIT_FINISHED;
        return HTLS_OK;
    }
    case HTLS_STATE_SERVER_TLS13_WAIT_CLIENT_CERTIFICATE_VERIFY:
    {
        uint8_t type=0;
        const uint8_t *body=NULL;
        size_t body_length=0;
        size_t total_length=0;
        int result=htls_handshake_peek(context,&type,&body,&body_length,&total_length);
        if(result!=0)
        {
            return (result==HTLS_WANT_READ)?HTLS_WANT_READ:HTLS_ERROR;
        }
        if((type!=HTLS_HANDSHAKE_CERTIFICATE_VERIFY) || !htls_tls13_parse_client_certificate_verify(context,body,body_length))
        {
            htls_ops_emit_cert_verify_failure(context,(uint32_t)((context->htls_tls_error!=HTLS_ERROR_NONE)?context->htls_tls_error:HTLS_ERROR_BAD_CERTIFICATE),HTLS_OPS_REASON_VERIFY);
            return HTLS_ERROR;
        }
        if(!htls_transcript_update(context,context->handshake_buffer,total_length))
        {
            return HTLS_ERROR;
        }
        htls_handshake_drop(context,total_length);
        context->htls_tls_state=HTLS_STATE_SERVER_TLS13_WAIT_FINISHED;
        return HTLS_OK;
    }
    case HTLS_STATE_SERVER_TLS13_WAIT_FINISHED:
    {
        uint8_t type=0;
        const uint8_t *body=NULL;
        size_t body_length=0;
        size_t total_length=0;
        int result=htls_handshake_peek(context,&type,&body,&body_length,&total_length);
        if(result!=0)
        {
            return (result==HTLS_WANT_READ)?HTLS_WANT_READ:HTLS_ERROR;
        }
        if(type==HTLS_HANDSHAKE_END_OF_EARLY_DATA)
        {
            if(!htls_transcript_update(context,context->handshake_buffer,total_length))
            {
                return HTLS_ERROR;
            }
            htls_handshake_drop(context,total_length);
            context->flags.tls13_early_data_ended=true;
            return HTLS_OK;
        }
        if(context->flags.dtls13 || context->flags.quic)
        {
            /* DTLS1.3/QUIC没有EndOfEarlyData。 */
            context->flags.tls13_early_data_ended=true;
        }
        if(context->flags.tls13_early_data_accepted && !context->flags.tls13_early_data_ended)
        {
            return htls_protocol_fail(context,HTLS_ERROR_PROTOCOL);
        }
        if((type!=HTLS_HANDSHAKE_FINISHED) || (body_length!=context->tls13_hash_length))
        {
            return HTLS_ERROR;
        }
        uint8_t verify_data[HTLS_MAX_HASH_LENGTH];
        if(!htls_tls13_finished_verify_data(context,false,verify_data)
                || !htls_secure_equal(verify_data,body,context->tls13_hash_length))
        {
            htls_set_error(context,HTLS_ERROR_DECRYPT);
            return HTLS_ERROR;
        }
        if(!htls_transcript_update(context,context->handshake_buffer,total_length))
        {
            return HTLS_ERROR;
        }
        htls_handshake_drop(context,total_length);
        if(!htls_tls13_derive_resumption_master_secret(context))
        {
            return HTLS_ERROR;
        }
        if(!htls_tls13_install_traffic_keys(context,false,context->tls13_client_ap_secret,context->tls13_hash_length))
        {
            return HTLS_ERROR;
        }
        memcpy(context->tls13_read_traffic_secret,context->tls13_client_ap_secret,context->tls13_hash_length);
        context->read_sequence=0;
        if(context->flags.dtls13 && (context->dtls_state!=NULL))
        {
            context->dtls_state->dtls13_read_epoch=3;
        }
        htls_result_t ticket_result=htls_tls13_send_new_session_ticket(context);
        if(ticket_result==HTLS_ERROR)
        {
            return HTLS_ERROR;
        }
        context->htls_tls_state=HTLS_STATE_CONNECTED;
        return HTLS_OK;
    }
    default:
        break;
    }
    return HTLS_ERROR;
}
