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

static int htls_handshake_need(htls_context_t *context)
{
    for(;;)
    {
        if(context->handshake_length >= 4)
        {
            size_t message_length=((size_t)context->handshake_buffer[1]<<16)|((size_t)context->handshake_buffer[2]<<8)|context->handshake_buffer[3];
            if(message_length > (context->handshake_capacity-4))
            {
                return htls_protocol_fail(context,HTLS_ERROR_HANDSHAKE_TOO_LARGE);
            }
            if(context->handshake_length >= (4+message_length))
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
    size_t message_length=((size_t)context->handshake_buffer[1]<<16)|((size_t)context->handshake_buffer[2]<<8)|context->handshake_buffer[3];
    *type=context->handshake_buffer[0];
    *body=context->handshake_buffer+4;
    *body_length=message_length;
    *total_length=4+message_length;
    return 0;
}

static void htls_handshake_drop(htls_context_t *context,size_t total_length)
{
    if(context->handshake_length > total_length)
    {
        memmove(context->handshake_buffer,context->handshake_buffer+total_length,context->handshake_length-total_length);
    }
    context->handshake_length-=total_length;
}

static bool htls_parse_client_hello(htls_context_t *context,const uint8_t *body,size_t body_length)
{
    htls_reader_t reader;
    htls_reader_init(&reader,body,body_length);
    uint16_t version=htls_reader_u16(&reader);
    if(!reader.ok || (version < context->min_version) || (version > context->max_version))
    {
        return false;
    }
    const uint8_t *random=htls_reader_bytes(&reader,sizeof(context->client_random));
    if(random==NULL)
    {
        return false;
    }
    memcpy(context->client_random,random,sizeof(context->client_random));

    uint8_t session_id_length=htls_reader_u8(&reader);
    const uint8_t *session_id=htls_reader_bytes(&reader,session_id_length);
    if(!reader.ok || (session_id_length>32) || ((session_id_length>0) && (session_id==NULL)))
    {
        return false;
    }
    context->session_id_length=session_id_length;
    if(session_id_length>0)
    {
        memcpy(context->session_id,session_id,session_id_length);
    }
    uint16_t cipher_list_length=htls_reader_u16(&reader);
    const uint8_t *cipher_list=htls_reader_bytes(&reader,cipher_list_length);
    if(!reader.ok || (cipher_list==NULL) || ((cipher_list_length%2)!=0))
    {
        return false;
    }
    uint8_t compression_length=htls_reader_u8(&reader);
    const uint8_t *compression_methods=htls_reader_bytes(&reader,compression_length);
    if(!reader.ok || ((compression_length>0) && (compression_methods==NULL)))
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

    uint16_t offered_curves[8];
    size_t offered_curve_count=0;
    bool supports_rsa_sha256=false;
    bool supports_rsa_sha384=false;
    bool supports_rsa_sha512=false;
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
    bool has_ec_point_formats=false;
    bool supports_uncompressed=false;
    context->use_extended_master_secret=false;
    context->peer_encrypt_then_mac=false;
    context->encrypt_then_mac=false;
    if(reader.offset+2 <= reader.length)
    {
        uint16_t extensions_length=htls_reader_u16(&reader);
        const uint8_t *extensions=htls_reader_bytes(&reader,extensions_length);
        if(reader.ok && (extensions!=NULL))
        {
            htls_reader_t ext_reader;
            htls_reader_init(&ext_reader,extensions,extensions_length);
            while(ext_reader.offset+4 <= ext_reader.length)
            {
                uint16_t ext_type=htls_reader_u16(&ext_reader);
                uint16_t ext_length=htls_reader_u16(&ext_reader);
                const uint8_t *ext_data=htls_reader_bytes(&ext_reader,ext_length);
                if(!ext_reader.ok || (ext_data==NULL))
                {
                    break;
                }
                if(ext_type==HTLS_EXTENSION_EXTENDED_MASTER_SECRET)
                {
                    context->use_extended_master_secret=true;
                }
                else if(ext_type==HTLS_EXTENSION_ENCRYPT_THEN_MAC)
                {
                    context->peer_encrypt_then_mac=true;
                }
                else if(ext_type==5)
                {
                    context->ocsp_stapling_requested=true;
                }
                else if(ext_type==HTLS_EXTENSION_SERVER_NAME)
                {
                    htls_reader_t sni_reader;
                    htls_reader_init(&sni_reader,ext_data,ext_length);
                    uint16_t server_name_list_length=htls_reader_u16(&sni_reader);
                    (void)server_name_list_length;
                    while(sni_reader.offset+3<=sni_reader.length)
                    {
                        uint8_t name_type=htls_reader_u8(&sni_reader);
                        uint16_t name_length=htls_reader_u16(&sni_reader);
                        const uint8_t *name=htls_reader_bytes(&sni_reader,name_length);
                        if(!sni_reader.ok || (name==NULL))
                        {
                            break;
                        }
                        if((name_type==0) && (name_length>0) && (name_length<sizeof(context->server_name)))
                        {
                            memcpy(context->server_name,name,name_length);
                            context->server_name[name_length]='\0';
                            context->server_name_set=true;
                            break;
                        }
                    }
                }
                else if(ext_type==35)
                {
                    context->ticket_requested=true;
                    context->client_ticket_length=ext_length;
                    if(context->client_ticket_length>sizeof(context->client_ticket))
                    {
                        context->client_ticket_length=sizeof(context->client_ticket);
                    }
                    memcpy(context->client_ticket,ext_data,context->client_ticket_length);
                }
                else if(ext_type==HTLS_EXTENSION_ALPN)
                {
                    htls_reader_t alpn_reader;
                    htls_reader_init(&alpn_reader,ext_data,ext_length);
                    uint16_t alpn_list_length=htls_reader_u16(&alpn_reader);
                    (void)alpn_list_length;
                    while(alpn_reader.offset+1<=alpn_reader.length)
                    {
                        uint8_t protocol_length=htls_reader_u8(&alpn_reader);
                        const uint8_t *protocol=htls_reader_bytes(&alpn_reader,protocol_length);
                        if(!alpn_reader.ok || (protocol==NULL))
                        {
                            break;
                        }
                        if((context->config.alpn_protocols!=NULL) && (context->config.alpn_protocol_count>0))
                        {
                            for(size_t j=0; j<context->config.alpn_protocol_count; j++)
                            {
                                if(context->config.alpn_protocols[j]==NULL)
                                {
                                    continue;
                                }
                                size_t configured_length=strlen(context->config.alpn_protocols[j]);
                                if((configured_length==protocol_length) && (memcmp(context->config.alpn_protocols[j],protocol,protocol_length)==0))
                                {
                                    memcpy(context->alpn_protocol,protocol,protocol_length);
                                    context->alpn_protocol[protocol_length]='\0';
                                    break;
                                }
                            }
                            if(context->alpn_protocol[0]!='\0')
                            {
                                break;
                            }
                        }
                    }
                }
                else if(ext_type==HTLS_EXTENSION_SUPPORTED_GROUPS)
                {
                    htls_reader_t group_reader;
                    htls_reader_init(&group_reader,ext_data,ext_length);
                    uint16_t group_list_length=htls_reader_u16(&group_reader);
                    (void)group_list_length;
                    while(group_reader.offset+2 <= group_reader.length)
                    {
                        uint16_t group=htls_reader_u16(&group_reader);
                        if((htls_ec_field_bytes(group)!=0) && (offered_curve_count<(sizeof(offered_curves)/sizeof(offered_curves[0]))))
                        {
                            offered_curves[offered_curve_count++]=group;
                        }
                    }
                }
                else if(ext_type==HTLS_EXTENSION_SIGNATURE_ALGORITHMS)
                {
                    htls_reader_t algorithm_reader;
                    htls_reader_init(&algorithm_reader,ext_data,ext_length);
                    uint16_t algorithm_list_length=htls_reader_u16(&algorithm_reader);
                    (void)algorithm_list_length;
                    while(algorithm_reader.offset+2 <= algorithm_reader.length)
                    {
                        uint16_t algorithm=htls_reader_u16(&algorithm_reader);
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
                        if(record_size_reader.ok && (record_size_limit>=64) && (record_size_limit<=HTLS_MAX_PLAINTEXT))
                        {
                            context->peer_max_record_size=record_size_limit;
                            context->peer_record_size_limit_set=true;
                        }
                    }
                }
                else if(ext_type==HTLS_EXTENSION_EC_POINT_FORMATS)
                {
                    has_ec_point_formats=true;
                    htls_reader_t format_reader;
                    htls_reader_init(&format_reader,ext_data,ext_length);
                    uint8_t format_list_length=htls_reader_u8(&format_reader);
                    (void)format_list_length;
                    while(format_reader.offset < format_reader.length)
                    {
                        if(htls_reader_u8(&format_reader)==0)
                        {
                            supports_uncompressed=true;
                        }
                    }
                }
            }
        }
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
    if(supports_rsa_pss_pss_sha256 || supports_rsa_pss_pss_sha384 || supports_rsa_pss_pss_sha512)
    {
        signature_key_types|=HTLS_CERTIFICATE_KEY_MASK_RSA_PSS;
    }
    if(supports_rsa_sha256 || supports_rsa_sha384 || supports_rsa_sha512
            || supports_rsa_pss_sha256 || supports_rsa_pss_sha384 || supports_rsa_pss_sha512)
    {
        signature_key_types|=HTLS_CERTIFICATE_KEY_MASK_RSA;
    }

    uint8_t cipher_key_types=0;
    bool static_rsa_offered=false;
    for(size_t i=0; (i+1)<cipher_list_length; i+=2)
    {
        uint16_t suite=(uint16_t)(((uint16_t)cipher_list[i]<<8)|cipher_list[i+1]);
        if(!htls_cipher_suite_supported(suite) || !htls_cipher_suite_allowed(context,suite))
        {
            continue;
        }
        const htls_cipher_suite_info_t *info=htls_cipher_suite_info_get(suite);
        if(info==NULL)
        {
            continue;
        }
        if(info->key_exchange==HTLS_KEY_EXCHANGE_ECDHE_ECDSA)
        {
            cipher_key_types|=HTLS_CERTIFICATE_KEY_MASK_EC
                              |HTLS_CERTIFICATE_KEY_MASK_ED25519
                              |HTLS_CERTIFICATE_KEY_MASK_ED448;
        }
        else if(info->key_exchange==HTLS_KEY_EXCHANGE_ECDHE_RSA)
        {
            cipher_key_types|=HTLS_CERTIFICATE_KEY_MASK_RSA
                              |HTLS_CERTIFICATE_KEY_MASK_RSA_PSS;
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
        if((peer_certificate_key_types==0) && (cipher_key_types!=0))
        {
            /* 有可用密码套件但无可兼容证书,使用不可能匹配的掩码以明确失败。 */
            peer_certificate_key_types=0x80;
        }
    }
    context->peer_certificate_key_types=peer_certificate_key_types;

    if((context->config.sni_callback!=NULL) && context->server_name_set)
    {
        if(!context->config.sni_callback(context,context->server_name,context->config.sni_usr))
        {
            htls_set_error(context,HTLS_ERROR_BAD_CERTIFICATE);
            return false;
        }
    }

    if(htls_session_ticket_enabled(&context->config) && context->ticket_requested && (context->client_ticket_length>0))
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
                    && htls_negotiate_encrypt_then_mac(context,entry.cipher_suite,context->peer_encrypt_then_mac)
                    && htls_session_revocation_valid(context,&entry))
            {
                context->resuming=true;
                context->session_id_length=entry.id_length;
                memcpy(context->session_id,entry.id,entry.id_length);
                context->resume_cipher_suite=entry.cipher_suite;
                context->resume_prf_hash=entry.prf_hash;
                memcpy(context->resume_master_secret,entry.master_secret,sizeof(context->resume_master_secret));
                context->resume_use_extended_master_secret=entry.use_extended_master_secret;
                context->use_extended_master_secret=entry.use_extended_master_secret;
                return true;
            }
        }
    }

    if((context->config.session_cache!=NULL) && (context->session_id_length>0))
    {
        htls_session_entry_t entry;
        if(htls_session_cache_get_by_id(context->config.session_cache,context->session_id,context->session_id_length,&entry)
                && entry.valid)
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
                    && htls_negotiate_encrypt_then_mac(context,entry.cipher_suite,context->peer_encrypt_then_mac)
                    && htls_session_revocation_valid(context,&entry))
            {
                context->resuming=true;
                context->resume_cipher_suite=entry.cipher_suite;
                context->resume_prf_hash=entry.prf_hash;
                memcpy(context->resume_master_secret,entry.master_secret,sizeof(context->resume_master_secret));
                context->resume_use_extended_master_secret=entry.use_extended_master_secret;
                context->use_extended_master_secret=entry.use_extended_master_secret;
                return true;
            }
        }
    }

    if(!htls_context_apply_server_certificate(context,context->server_name_set?context->server_name:NULL))
    {
        return false;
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
        if(info==NULL)
        {
            continue;
        }
        if((info->protection==HTLS_PROTECTION_CBC)
                && (context->config.encrypt_then_mac==HTLS_ETM_REQUIRE)
                && !context->peer_encrypt_then_mac)
        {
            continue;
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
                bool signature_matches=false;
                if(context->certificate_ec_named_curve==HTLS_NAMED_CURVE_SECP256R1)
                {
                    signature_matches=supports_ecdsa_sha256;
                }
                else if(context->certificate_ec_named_curve==HTLS_NAMED_CURVE_SECP384R1)
                {
                    signature_matches=supports_ecdsa_sha384;
                }
                else if(context->certificate_ec_named_curve==HTLS_NAMED_CURVE_SECP521R1)
                {
                    signature_matches=supports_ecdsa_sha512;
                }
                else if((context->certificate_ec_named_curve==HTLS_NAMED_CURVE_SECP224R1)
                        || (context->certificate_ec_named_curve==HTLS_NAMED_CURVE_SECP256K1)
                        || (context->certificate_ec_named_curve==HTLS_NAMED_CURVE_BRAINPOOLP256R1))
                {
                    signature_matches=supports_ecdsa_sha256;
                }
                if(!signature_matches)
                {
                    continue;
                }
                if(context->certificate_ec_named_curve==HTLS_NAMED_CURVE_SECP384R1)
                {
                    context->selected_signature_algorithm=HTLS_SIGNATURE_ALGORITHM_ECDSA_SHA384;
                }
                else if(context->certificate_ec_named_curve==HTLS_NAMED_CURVE_SECP521R1)
                {
                    context->selected_signature_algorithm=HTLS_SIGNATURE_ALGORITHM_ECDSA_SHA512;
                }
                else
                {
                    context->selected_signature_algorithm=HTLS_SIGNATURE_ALGORITHM_ECDSA_SHA256;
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
        if(info->key_exchange==HTLS_KEY_EXCHANGE_ECDHE_RSA)
        {
            if(context->certificate_key_type==HTLS_CERTIFICATE_KEY_RSA_PSS)
            {
                uint16_t scheme=0;
                if(context->certificate_pss.has_parameters)
                {
                    if((context->certificate_pss.hash==HPSS_HASH_SHA256) && supports_rsa_pss_pss_sha256)
                    {
                        scheme=HTLS_SIGNATURE_ALGORITHM_RSA_PSS_PSS_SHA256;
                    }
                    else if((context->certificate_pss.hash==HPSS_HASH_SHA384) && supports_rsa_pss_pss_sha384)
                    {
                        scheme=HTLS_SIGNATURE_ALGORITHM_RSA_PSS_PSS_SHA384;
                    }
                    else if((context->certificate_pss.hash==HPSS_HASH_SHA512) && supports_rsa_pss_pss_sha512)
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
            else if(context->config.rsa_signature==HTLS_RSA_SIGNATURE_PSS)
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
            else if(context->config.rsa_signature==HTLS_RSA_SIGNATURE_AUTO)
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
        selected=suite;
        break;
    }
    if(selected==0)
    {
        htls_set_error(context,HTLS_ERROR_NO_CIPHER);
        return false;
    }
    if(!htls_cipher_suite_setup(context,selected))
    {
        htls_set_error(context,HTLS_ERROR_NO_CIPHER);
        return false;
    }
    if(!htls_negotiate_encrypt_then_mac(context,selected,context->peer_encrypt_then_mac))
    {
        htls_set_error(context,HTLS_ERROR_NO_CIPHER);
        return false;
    }
    context->ec_named_curve=selected_curve;
    return true;
}

static bool htls_parse_server_hello(htls_context_t *context,const uint8_t *body,size_t body_length)
{
    htls_reader_t reader;
    htls_reader_init(&reader,body,body_length);
    uint16_t version=htls_reader_u16(&reader);
    if(!reader.ok || (version < context->min_version) || (version > context->max_version))
    {
        htls_set_error(context,HTLS_ERROR_PROTOCOL);
        return false;
    }
    const uint8_t *random=htls_reader_bytes(&reader,sizeof(context->server_random));
    if(random==NULL)
    {
        return false;
    }
    memcpy(context->server_random,random,sizeof(context->server_random));

    uint8_t session_id_length=htls_reader_u8(&reader);
    const uint8_t *session_id=htls_reader_bytes(&reader,session_id_length);
    if(!reader.ok || (session_id_length>32) || ((session_id_length>0) && (session_id==NULL)))
    {
        htls_set_error(context,HTLS_ERROR_DECODE);
        return false;
    }
    bool session_id_matches=context->resume_requested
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
    if(!reader.ok || (compression!=0) || !htls_cipher_suite_supported(suite) || !htls_cipher_suite_allowed(context,suite))
    {
        htls_set_error(context,HTLS_ERROR_NO_CIPHER);
        return false;
    }
    if(!htls_cipher_suite_setup(context,suite))
    {
        htls_set_error(context,HTLS_ERROR_NO_CIPHER);
        return false;
    }
    context->resuming=session_id_matches && (suite==context->resume_cipher_suite);
    if(context->resuming)
    {
        memcpy(context->master_secret,context->resume_master_secret,sizeof(context->master_secret));
    }

    context->use_extended_master_secret=false;
    context->encrypt_then_mac=false;
    if(reader.offset+2 <= reader.length)
    {
        uint16_t extensions_length=htls_reader_u16(&reader);
        const uint8_t *extensions=htls_reader_bytes(&reader,extensions_length);
        if(reader.ok && (extensions!=NULL))
        {
            htls_reader_t ext_reader;
            htls_reader_init(&ext_reader,extensions,extensions_length);
            while(ext_reader.offset+4 <= ext_reader.length)
            {
                uint16_t ext_type=htls_reader_u16(&ext_reader);
                uint16_t ext_length=htls_reader_u16(&ext_reader);
                const uint8_t *ext_data=htls_reader_bytes(&ext_reader,ext_length);
                if(!ext_reader.ok)
                {
                    break;
                }
                (void)ext_data;
                if(ext_type==HTLS_EXTENSION_EXTENDED_MASTER_SECRET)
                {
                    context->use_extended_master_secret=true;
                }
                else if(ext_type==HTLS_EXTENSION_ENCRYPT_THEN_MAC)
                {
                    context->encrypt_then_mac=true;
                }
                else if(ext_type==HTLS_EXTENSION_RECORD_SIZE_LIMIT)
                {
                    if(ext_length==2)
                    {
                        htls_reader_t record_size_reader;
                        htls_reader_init(&record_size_reader,ext_data,ext_length);
                        uint16_t record_size_limit=htls_reader_u16(&record_size_reader);
                        if(record_size_reader.ok && (record_size_limit>=64) && (record_size_limit<=HTLS_MAX_PLAINTEXT))
                        {
                            context->peer_max_record_size=record_size_limit;
                            context->peer_record_size_limit_set=true;
                        }
                    }
                }
                else if(ext_type==35)
                {
                    context->ticket_supported=true;
                }
                else if(ext_type==HTLS_EXTENSION_ALPN)
                {
                    htls_reader_t alpn_reader;
                    htls_reader_init(&alpn_reader,ext_data,ext_length);
                    uint16_t list_length=htls_reader_u16(&alpn_reader);
                    (void)list_length;
                    uint8_t protocol_length=htls_reader_u8(&alpn_reader);
                    const uint8_t *protocol=htls_reader_bytes(&alpn_reader,protocol_length);
                    if(alpn_reader.ok && (protocol!=NULL) && (protocol_length>0))
                    {
                        memcpy(context->alpn_protocol,protocol,protocol_length);
                        context->alpn_protocol[protocol_length]='\0';
                    }
                }
            }
        }
    }
    if(!htls_negotiate_encrypt_then_mac(context,suite,context->encrypt_then_mac))
    {
        htls_set_error(context,HTLS_ERROR_NO_CIPHER);
        return false;
    }
    return true;
}

static bool htls_build_server_key_exchange(htls_context_t *context,uint8_t *body,size_t capacity,size_t *body_length)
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
    size_t public_length=(context->ec_named_curve==HTLS_NAMED_CURVE_X25519)?field_bytes:(field_bytes+1);
    if(!htls_ec_public_uncompress(context->ec_named_curve,compressed,public_length,context->ec_public_state.public_key.data,&point_length))
    {
        return false;
    }
    context->ec_public_state.public_key.length=point_length;

    uint8_t parameters[1+2+1+133];
    parameters[0]=3;
    parameters[1]=(uint8_t)(context->ec_named_curve>>8);
    parameters[2]=(uint8_t)context->ec_named_curve;
    parameters[3]=(uint8_t)context->ec_public_state.public_key.length;
    memcpy(parameters+4,context->ec_public_state.public_key.data,context->ec_public_state.public_key.length);
    size_t parameters_length=4+context->ec_public_state.public_key.length;

    uint8_t signature_input[32+32+sizeof(parameters)];
    memcpy(signature_input,context->client_random,32);
    memcpy(signature_input+32,context->server_random,32);
    memcpy(signature_input+64,parameters,parameters_length);
    size_t signature_input_length=64+parameters_length;

    hx509_private_key_t key;
    memset(&key,0,sizeof(key));
    uint8_t signature_algorithm_value=1;
    uint8_t hash_algorithm_value=4;
    hx509_signature_algorithm_t signature_algorithm=HX509_SIGNATURE_ALGORITHM_RSA_SHA256;
    if(context->certificate_key_type==HTLS_CERTIFICATE_KEY_EC)
    {
        if((context->config.ec_private_key==NULL) || (context->config.ec_private_key_length==0))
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
        else
        {
            key.ec_curve=HX509_EC_CURVE_P256;
            signature_algorithm=HX509_SIGNATURE_ALGORITHM_ECDSA_SHA256;
            hash_algorithm_value=4;
        }
        key.ec_private_key=context->config.ec_private_key;
        key.ec_private_key_length=context->config.ec_private_key_length;
        signature_algorithm_value=3;
    }
    else if(context->certificate_key_type==HTLS_CERTIFICATE_KEY_ED25519)
    {
        key.eddsa_secret=context->config.eddsa_private_key;
        key.eddsa_secret_length=context->config.eddsa_private_key_length;
        signature_algorithm=HX509_SIGNATURE_ALGORITHM_ED25519;
        hash_algorithm_value=HTLS_SIGNATURE_ALGORITHM_INTRINSIC_HASH;
        signature_algorithm_value=7;
    }
    else if(context->certificate_key_type==HTLS_CERTIFICATE_KEY_ED448)
    {
        key.eddsa_secret=context->config.eddsa_private_key;
        key.eddsa_secret_length=context->config.eddsa_private_key_length;
        signature_algorithm=HX509_SIGNATURE_ALGORITHM_ED448;
        hash_algorithm_value=HTLS_SIGNATURE_ALGORITHM_INTRINSIC_HASH;
        signature_algorithm_value=8;
    }
    else
    {
        key.rsa_n=context->config.rsa_n;
        key.rsa_n_length=context->config.rsa_n_length;
        key.rsa_e=context->config.rsa_e;
        key.rsa_e_length=context->config.rsa_e_length;
        key.rsa_d=context->config.rsa_d;
        key.rsa_d_length=context->config.rsa_d_length;
        htls_rsa_crt_set_key(&key,&context->config);
        uint16_t scheme=context->selected_signature_algorithm;
        if(htls_pss_scheme_is_pss(scheme))
        {
            signature_algorithm=HX509_SIGNATURE_ALGORITHM_RSA_PSS;
            uint8_t scheme_hash=htls_pss_hash_from_scheme(scheme);
            key.pss_hash=scheme_hash;
            if((context->certificate_key_type==HTLS_CERTIFICATE_KEY_RSA_PSS)
                    && context->certificate_pss.has_parameters)
            {
                key.pss_hash=context->certificate_pss.hash;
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
            if(scheme==HTLS_SIGNATURE_ALGORITHM_RSA_SHA384)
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
    uint8_t signature[512];
    size_t signature_length=sizeof(signature);
    if(!hx509_tbs_sign(signature_algorithm,signature_input,signature_input_length,&key,signature,&signature_length))
    {
        return false;
    }

    htls_writer_t writer;
    htls_writer_init(&writer,body,capacity);
    htls_writer_bytes(&writer,parameters,parameters_length);
    htls_writer_u8(&writer,hash_algorithm_value);
    htls_writer_u8(&writer,signature_algorithm_value);
    htls_writer_u16(&writer,(uint16_t)signature_length);
    htls_writer_bytes(&writer,signature,signature_length);
    if(!writer.ok)
    {
        return false;
    }
    *body_length=writer.length;
    return true;
}

static bool htls_parse_server_key_exchange(htls_context_t *context,const uint8_t *body,size_t body_length)
{
    htls_reader_t reader;
    htls_reader_init(&reader,body,body_length);
    uint8_t curve_type=htls_reader_u8(&reader);
    uint16_t named_curve=htls_reader_u16(&reader);
    uint8_t point_length=htls_reader_u8(&reader);
    const uint8_t *point=htls_reader_bytes(&reader,point_length);
    if(!reader.ok || (point==NULL) || (curve_type!=3) || (htls_ec_field_bytes(named_curve)==0))
    {
        htls_set_error(context,HTLS_ERROR_UNSUPPORTED);
        return false;
    }
    context->ec_named_curve=named_curve;
    size_t parameters_length=reader.offset;
    uint8_t hash_algorithm=htls_reader_u8(&reader);
    uint8_t signature_algorithm=htls_reader_u8(&reader);
    uint16_t signature_length=htls_reader_u16(&reader);
    const uint8_t *signature=htls_reader_bytes(&reader,signature_length);
    if(!reader.ok || (signature==NULL))
    {
        htls_set_error(context,HTLS_ERROR_DECODE);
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
        if((signature_algorithm==1) && ((hash_algorithm==4) || (hash_algorithm==5) || (hash_algorithm==6)))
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
        if(use_rsa_pss_pss && context->peer_pss.has_parameters
                && (context->peer_pss.hash!=pss_hash))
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
        if((hash_algorithm==4) && (signature_algorithm==3))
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

    uint8_t signature_input[512];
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
        if(hash_algorithm==5)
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
        hpss_key_t pss_key;
        memset(&pss_key,0,sizeof(pss_key));
        if((context->peer_key.rsa.n_length>sizeof(pss_key.n))
                || (context->peer_key.rsa.e_length>sizeof(pss_key.e)))
        {
            htls_set_error(context,HTLS_ERROR_BAD_CERTIFICATE);
            return false;
        }
        memcpy(pss_key.n,context->peer_key.rsa.n,context->peer_key.rsa.n_length);
        pss_key.n_length=context->peer_key.rsa.n_length;
        memcpy(pss_key.e,context->peer_key.rsa.e,context->peer_key.rsa.e_length);
        pss_key.e_length=context->peer_key.rsa.e_length;
        hpss_hash_algorithm_t pss_mgf_hash=pss_hash;
        if((context->peer_key_type==HTLS_CERTIFICATE_KEY_RSA_PSS) && context->peer_pss.has_parameters)
        {
            pss_mgf_hash=(hpss_hash_algorithm_t)context->peer_pss.mgf_hash;
        }
        hpss_context_t *pss_context=(hpss_context_t *)hmalloc(sizeof(hpss_context_t));
        if(pss_context==NULL)
        {
            htls_set_error(context,HTLS_ERROR_INTERNAL);
            return false;
        }
        memset(pss_context,0,sizeof(hpss_context_t));
        verified=hpss_verify_ex(pss_context,pss_hash,pss_mgf_hash,signature_input,64+parameters_length,&pss_key,signature,signature_length);
        htls_secure_zero(pss_context,sizeof(hpss_context_t));
        hfree(pss_context);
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
    if(!htls_ec_public_compress(context->ec_named_curve,point,point_length,context->ec_public_state.peer_public_key.data,&context->ec_public_state.peer_public_key.length))
    {
        htls_set_error(context,HTLS_ERROR_UNSUPPORTED);
        return false;
    }
    return true;
}

static bool htls_build_certificate_status(htls_context_t *context,uint8_t *body,size_t capacity,size_t *body_length)
{
    if((context->config.ocsp_response==NULL) || (context->config.ocsp_response_length==0)
            || (context->config.ocsp_response_length>0xFFFFFF))
    {
        return false;
    }
    htls_writer_t writer;
    htls_writer_init(&writer,body,capacity);
    htls_writer_u8(&writer,1);
    htls_writer_u24(&writer,(uint32_t)context->config.ocsp_response_length);
    htls_writer_bytes(&writer,context->config.ocsp_response,context->config.ocsp_response_length);
    if(!writer.ok)
    {
        return false;
    }
    *body_length=writer.length;
    return true;
}

static bool htls_parse_certificate_status(htls_context_t *context,const uint8_t *body,size_t body_length)
{
    htls_reader_t reader;
    htls_reader_init(&reader,body,body_length);
    uint8_t status_type=htls_reader_u8(&reader);
    uint32_t response_length=htls_reader_u24(&reader);
    const uint8_t *response=htls_reader_bytes(&reader,response_length);
    if(!reader.ok || (status_type!=1) || (response==NULL))
    {
        htls_set_error(context,HTLS_ERROR_DECODE);
        return false;
    }
    context->ocsp_status_received=true;
    if(context->config.verify_ocsp_stapling)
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
    if(context->config.ocsp_response_callback!=NULL)
    {
        context->config.ocsp_response_callback(context,response,response_length,context->config.ocsp_response_usr);
    }
    return true;
}

static bool htls_build_certificate_request(htls_context_t *context,uint8_t *body,size_t capacity,size_t *body_length)
{
    htls_writer_t writer;
    htls_writer_init(&writer,body,capacity);
    htls_writer_u8(&writer,2);
    htls_writer_u8(&writer,1);
    htls_writer_u8(&writer,64);
    htls_writer_u16(&writer,28);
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

    uint8_t authorities[2048];
    htls_writer_t authorities_writer;
    htls_writer_init(&authorities_writer,authorities,sizeof(authorities));
    if((context->config.client_trust_anchors!=NULL) && (context->config.client_trust_anchor_count>0))
    {
        for(size_t i=0; i<context->config.client_trust_anchor_count; i++)
        {
            const htls_certificate_t *anchor=&context->config.client_trust_anchors[i];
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
            if(!authorities_writer.ok)
            {
                break;
            }
        }
    }
    htls_writer_u16(&writer,(uint16_t)authorities_writer.length);
    htls_writer_bytes(&writer,authorities,authorities_writer.length);
    if(!writer.ok)
    {
        return false;
    }
    *body_length=writer.length;
    return true;
}

static bool htls_parse_certificate_request(htls_context_t *context,const uint8_t *body,size_t body_length)
{
    htls_reader_t reader;
    htls_reader_init(&reader,body,body_length);
    uint8_t certificate_types_length=htls_reader_u8(&reader);
    const uint8_t *certificate_types=htls_reader_bytes(&reader,certificate_types_length);
    uint16_t signature_algorithms_length=htls_reader_u16(&reader);
    const uint8_t *signature_algorithms=htls_reader_bytes(&reader,signature_algorithms_length);
    uint16_t authorities_length=htls_reader_u16(&reader);
    const uint8_t *authorities=htls_reader_bytes(&reader,authorities_length);
    if(!reader.ok || (certificate_types==NULL) || (signature_algorithms==NULL)
            || ((authorities_length>0) && (authorities==NULL)))
    {
        htls_set_error(context,HTLS_ERROR_DECODE);
        return false;
    }
    bool supports_rsa_sign=false;
    bool supports_ecdsa_sign=false;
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
    }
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
    for(size_t i=0; (i+1)<signature_algorithms_length; i+=2)
    {
        uint16_t algorithm=(uint16_t)(((uint16_t)signature_algorithms[i]<<8)|signature_algorithms[i+1]);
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
    }
    context->client_certificate_rsa_allowed=supports_rsa_sign && supports_rsa_sha256;
    context->client_certificate_rsa_sha384_allowed=supports_rsa_sign && supports_rsa_sha384;
    context->client_certificate_rsa_sha512_allowed=supports_rsa_sign && supports_rsa_sha512;
    context->client_certificate_rsa_pss_sha256_allowed=supports_rsa_sign && supports_rsa_pss_sha256;
    context->client_certificate_rsa_pss_sha384_allowed=supports_rsa_sign && supports_rsa_pss_sha384;
    context->client_certificate_rsa_pss_sha512_allowed=supports_rsa_sign && supports_rsa_pss_sha512;
    context->client_certificate_rsa_pss_pss_sha256_allowed=supports_rsa_sign && supports_rsa_pss_pss_sha256;
    context->client_certificate_rsa_pss_pss_sha384_allowed=supports_rsa_sign && supports_rsa_pss_pss_sha384;
    context->client_certificate_rsa_pss_pss_sha512_allowed=supports_rsa_sign && supports_rsa_pss_pss_sha512;
    context->client_certificate_ecdsa_sha256_allowed=supports_ecdsa_sign && supports_ecdsa_sha256;
    context->client_certificate_ecdsa_sha384_allowed=supports_ecdsa_sign && supports_ecdsa_sha384;
    context->client_certificate_ecdsa_sha512_allowed=supports_ecdsa_sign && supports_ecdsa_sha512;
    context->client_certificate_ecdsa_allowed=context->client_certificate_ecdsa_sha256_allowed
                                              || context->client_certificate_ecdsa_sha384_allowed
                                              || context->client_certificate_ecdsa_sha512_allowed;
    context->client_certificate_ed25519_allowed=supports_ecdsa_sign && supports_ed25519;
    context->client_certificate_ed448_allowed=supports_ecdsa_sign && supports_ed448;
    bool rsa_pss_allowed=context->client_certificate_rsa_pss_sha256_allowed
                         || context->client_certificate_rsa_pss_sha384_allowed
                         || context->client_certificate_rsa_pss_sha512_allowed;
    bool rsa_pss_pss_allowed=context->client_certificate_rsa_pss_pss_sha256_allowed
                             || context->client_certificate_rsa_pss_pss_sha384_allowed
                             || context->client_certificate_rsa_pss_pss_sha512_allowed;
    if(!context->client_certificate_rsa_allowed
            && !context->client_certificate_rsa_sha384_allowed
            && !context->client_certificate_rsa_sha512_allowed
            && !rsa_pss_allowed && !rsa_pss_pss_allowed
            && !context->client_certificate_ecdsa_allowed
            && !context->client_certificate_ed25519_allowed
            && !context->client_certificate_ed448_allowed)
    {
        htls_set_error(context,HTLS_ERROR_UNSUPPORTED);
        return false;
    }
    bool ca_allowed=true;
    if(authorities_length>0)
    {
        const uint8_t *client_certificate=context->config.certificate;
        size_t client_certificate_length=context->config.certificate_length;
        if((context->config.certificate_chain!=NULL) && (context->config.certificate_chain_count>0))
        {
            client_certificate=context->config.certificate_chain[0].der;
            client_certificate_length=context->config.certificate_chain[0].length;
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
    context->client_certificate_ca_allowed=ca_allowed;
    context->client_certificate_requested=true;
    return true;
}

static bool htls_client_certificate_compatible(const htls_context_t *context)
{
    if(context->config.require_client_ca_match && !context->client_certificate_ca_allowed)
    {
        return false;
    }
    switch(context->certificate_key_type)
    {
    case HTLS_CERTIFICATE_KEY_ED25519:
        return context->client_certificate_ed25519_allowed;
    case HTLS_CERTIFICATE_KEY_ED448:
        return context->client_certificate_ed448_allowed;
    case HTLS_CERTIFICATE_KEY_RSA_PSS:
        if(context->certificate_pss.has_parameters)
        {
            if(context->certificate_pss.hash==HPSS_HASH_SHA256)
            {
                return context->client_certificate_rsa_pss_pss_sha256_allowed;
            }
            if(context->certificate_pss.hash==HPSS_HASH_SHA384)
            {
                return context->client_certificate_rsa_pss_pss_sha384_allowed;
            }
            if(context->certificate_pss.hash==HPSS_HASH_SHA512)
            {
                return context->client_certificate_rsa_pss_pss_sha512_allowed;
            }
            return false;
        }
        return context->client_certificate_rsa_pss_pss_sha256_allowed
               || context->client_certificate_rsa_pss_pss_sha384_allowed
               || context->client_certificate_rsa_pss_pss_sha512_allowed;
    case HTLS_CERTIFICATE_KEY_RSA:
        return context->client_certificate_rsa_allowed
               || context->client_certificate_rsa_sha384_allowed
               || context->client_certificate_rsa_sha512_allowed;
    case HTLS_CERTIFICATE_KEY_EC:
        return context->client_certificate_ecdsa_allowed;
    default:
        return false;
    }
}

static bool htls_build_certificate_verify(htls_context_t *context,uint8_t *body,size_t capacity,size_t *body_length)
{
    uint8_t signature[512];
    size_t signature_length=sizeof(signature);
    uint8_t hash_algorithm=0;
    uint8_t signature_algorithm=0;
    if((context->certificate_key_type==HTLS_CERTIFICATE_KEY_ED25519)
            || (context->certificate_key_type==HTLS_CERTIFICATE_KEY_ED448))
    {
        bool ed25519=(context->certificate_key_type==HTLS_CERTIFICATE_KEY_ED25519);
        if((ed25519 && !context->client_certificate_ed25519_allowed)
                || (!ed25519 && !context->client_certificate_ed448_allowed)
                || (context->config.eddsa_private_key==NULL)
                || (context->transcript_buffer==NULL)
                || context->transcript_overflow)
        {
            return false;
        }
        hx509_private_key_t key;
        memset(&key,0,sizeof(key));
        key.eddsa_secret=context->config.eddsa_private_key;
        key.eddsa_secret_length=context->config.eddsa_private_key_length;
        hx509_signature_algorithm_t algorithm=ed25519?HX509_SIGNATURE_ALGORITHM_ED25519:HX509_SIGNATURE_ALGORITHM_ED448;
        if(!hx509_tbs_sign(algorithm,context->transcript_buffer,context->transcript_length,&key,signature,&signature_length))
        {
            return false;
        }
        hash_algorithm=HTLS_SIGNATURE_ALGORITHM_INTRINSIC_HASH;
        signature_algorithm=ed25519?7:8;
    }
    else if(context->certificate_key_type==HTLS_CERTIFICATE_KEY_RSA_PSS)
    {
        uint16_t scheme=0;
        if(context->certificate_pss.has_parameters)
        {
            if((context->certificate_pss.hash==HPSS_HASH_SHA256) && context->client_certificate_rsa_pss_pss_sha256_allowed)
            {
                scheme=HTLS_SIGNATURE_ALGORITHM_RSA_PSS_PSS_SHA256;
            }
            else if((context->certificate_pss.hash==HPSS_HASH_SHA384) && context->client_certificate_rsa_pss_pss_sha384_allowed)
            {
                scheme=HTLS_SIGNATURE_ALGORITHM_RSA_PSS_PSS_SHA384;
            }
            else if((context->certificate_pss.hash==HPSS_HASH_SHA512) && context->client_certificate_rsa_pss_pss_sha512_allowed)
            {
                scheme=HTLS_SIGNATURE_ALGORITHM_RSA_PSS_PSS_SHA512;
            }
        }
        else
        {
            if(context->client_certificate_rsa_pss_pss_sha256_allowed)
            {
                scheme=HTLS_SIGNATURE_ALGORITHM_RSA_PSS_PSS_SHA256;
            }
            else if(context->client_certificate_rsa_pss_pss_sha384_allowed)
            {
                scheme=HTLS_SIGNATURE_ALGORITHM_RSA_PSS_PSS_SHA384;
            }
            else if(context->client_certificate_rsa_pss_pss_sha512_allowed)
            {
                scheme=HTLS_SIGNATURE_ALGORITHM_RSA_PSS_PSS_SHA512;
            }
        }
        if((scheme==0)
                || (context->transcript_buffer==NULL)
                || context->transcript_overflow
                || (context->config.rsa_n==NULL)
                || (context->config.rsa_d==NULL))
        {
            return false;
        }
        hx509_private_key_t key;
        memset(&key,0,sizeof(key));
        key.rsa_n=context->config.rsa_n;
        key.rsa_n_length=context->config.rsa_n_length;
        key.rsa_e=context->config.rsa_e;
        key.rsa_e_length=context->config.rsa_e_length;
        key.rsa_d=context->config.rsa_d;
        key.rsa_d_length=context->config.rsa_d_length;
        htls_rsa_crt_set_key(&key,&context->config);
        key.pss_hash=htls_pss_hash_from_scheme(scheme);
        key.pss_mgf1_hash=(context->certificate_pss.has_parameters)
                           ?context->certificate_pss.mgf_hash
                           :key.pss_hash;
        key.pss_salt_length=(context->certificate_pss.has_parameters)
                             ?context->certificate_pss.salt_length
                             :hpss_hash_length(key.pss_hash);
        if(!hx509_tbs_sign(HX509_SIGNATURE_ALGORITHM_RSA_PSS,context->transcript_buffer,context->transcript_length,&key,signature,&signature_length))
        {
            return false;
        }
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
        if((context->config.ec_private_key==NULL) || (context->config.ec_private_key_length==0)
                || !context->client_certificate_ecdsa_allowed)
        {
            return false;
        }
        uint16_t named_curve=htls_ec_named_curve_from_config(context->config.ec_curve);
        uint8_t hash[64];
        size_t hash_length=0;
        if(((named_curve==HTLS_NAMED_CURVE_SECP256R1)
                || (named_curve==HTLS_NAMED_CURVE_SECP224R1)
                || (named_curve==HTLS_NAMED_CURVE_SECP256K1)
                || (named_curve==HTLS_NAMED_CURVE_BRAINPOOLP256R1))
                && context->client_certificate_ecdsa_sha256_allowed)
        {
            if(!htls_transcript_hash_sha256(context,hash)) return false;
            hash_length=32;
            hash_algorithm=4;
        }
        else if((named_curve==HTLS_NAMED_CURVE_SECP384R1) && context->client_certificate_ecdsa_sha384_allowed)
        {
            if(!htls_transcript_hash_sha384(context,hash)) return false;
            hash_length=48;
            hash_algorithm=5;
        }
        else if((named_curve==HTLS_NAMED_CURVE_SECP521R1) && context->client_certificate_ecdsa_sha512_allowed)
        {
            if(!htls_transcript_hash_sha512(context,hash)) return false;
            hash_length=64;
            hash_algorithm=6;
        }
        else
        {
            return false;
        }
        if(!htls_ecdsa_sign_hash(named_curve,context->config.ec_private_key,context->config.ec_private_key_length,hash,hash_length,signature,&signature_length))
        {
            return false;
        }
        signature_algorithm=3;
    }
    else if(context->certificate_key_type==HTLS_CERTIFICATE_KEY_RSA)
    {
        if((context->config.rsa_n==NULL) || (context->config.rsa_n_length==0)
                || (context->config.rsa_d==NULL) || (context->config.rsa_d_length==0))
        {
            return false;
        }
        uint8_t hash[64];
        size_t hash_length=0;
        if(context->client_certificate_rsa_allowed)
        {
            if(!htls_transcript_hash_sha256(context,hash)) return false;
            hash_length=32;
            hash_algorithm=4;
        }
        else if(context->client_certificate_rsa_sha384_allowed)
        {
            if(!htls_transcript_hash_sha384(context,hash)) return false;
            hash_length=48;
            hash_algorithm=5;
        }
        else if(context->client_certificate_rsa_sha512_allowed)
        {
            if(!htls_transcript_hash_sha512(context,hash)) return false;
            hash_length=64;
            hash_algorithm=6;
        }
        else
        {
            return false;
        }
        if(!htls_rsa_sign_hash_config(&context->config,hash_algorithm,hash,hash_length,signature,&signature_length))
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
    if(!writer.ok)
    {
        return false;
    }
    *body_length=writer.length;
    return true;
}

static bool htls_parse_certificate_verify(htls_context_t *context,const uint8_t *body,size_t body_length)
{
    htls_reader_t reader;
    htls_reader_init(&reader,body,body_length);
    uint8_t hash_algorithm=htls_reader_u8(&reader);
    uint8_t signature_algorithm=htls_reader_u8(&reader);
    uint16_t signature_length=htls_reader_u16(&reader);
    const uint8_t *signature=htls_reader_bytes(&reader,signature_length);
    if(!reader.ok || (signature==NULL))
    {
        htls_set_error(context,HTLS_ERROR_DECODE);
        return false;
    }
    bool intrinsic_hash=(hash_algorithm==HTLS_SIGNATURE_ALGORITHM_INTRINSIC_HASH);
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
        if((context->transcript_buffer==NULL) || context->transcript_overflow)
        {
            htls_set_error(context,HTLS_ERROR_INTERNAL);
            return false;
        }
        if(!hx509_public_key_verify(context->peer_client_key.eddsa.spki,context->peer_client_key.eddsa.spki_length,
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
        if((context->transcript_buffer==NULL) || context->transcript_overflow)
        {
            htls_set_error(context,HTLS_ERROR_INTERNAL);
            return false;
        }
        if(!hx509_public_key_verify(context->peer_client_key.eddsa.spki,context->peer_client_key.eddsa.spki_length,
                                   signature_algorithm_der_ed448,sizeof(signature_algorithm_der_ed448),
                                   signature,signature_length,context->transcript_buffer,context->transcript_length))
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
        if((context->transcript_buffer==NULL) || context->transcript_overflow)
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
        if(pss_pss && context->peer_client_pss.has_parameters
                && (context->peer_client_pss.hash!=pss_hash))
        {
            htls_set_error(context,HTLS_ERROR_UNSUPPORTED);
            return false;
        }
        hpss_key_t pss_key;
        memset(&pss_key,0,sizeof(pss_key));
        if((context->peer_client_key.rsa.n_length>sizeof(pss_key.n))
                || (context->peer_client_key.rsa.e_length>sizeof(pss_key.e)))
        {
            htls_set_error(context,HTLS_ERROR_BAD_CERTIFICATE);
            return false;
        }
        memcpy(pss_key.n,context->peer_client_key.rsa.n,context->peer_client_key.rsa.n_length);
        pss_key.n_length=context->peer_client_key.rsa.n_length;
        memcpy(pss_key.e,context->peer_client_key.rsa.e,context->peer_client_key.rsa.e_length);
        pss_key.e_length=context->peer_client_key.rsa.e_length;
        hpss_hash_algorithm_t pss_mgf_hash=pss_hash;
        if((context->peer_client_key_type==HTLS_CERTIFICATE_KEY_RSA_PSS) && context->peer_client_pss.has_parameters)
        {
            pss_mgf_hash=(hpss_hash_algorithm_t)context->peer_client_pss.mgf_hash;
        }
        hpss_context_t *pss_context=(hpss_context_t *)hmalloc(sizeof(hpss_context_t));
        if(pss_context==NULL)
        {
            htls_set_error(context,HTLS_ERROR_INTERNAL);
            return false;
        }
        memset(pss_context,0,sizeof(hpss_context_t));
        bool verified=hpss_verify_ex(pss_context,pss_hash,pss_mgf_hash,context->transcript_buffer,context->transcript_length,&pss_key,signature,signature_length);
        htls_secure_zero(pss_context,sizeof(hpss_context_t));
        hfree(pss_context);
        if(!verified)
        {
            htls_set_error(context,HTLS_ERROR_DECRYPT);
            return false;
        }
        return true;
    }
    uint8_t hash[64];
    size_t hash_length=0;
    if(hash_algorithm==4)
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
        if(!htls_ecdsa_verify_hash(context->peer_client_key.ec.curve,context->peer_client_key.ec.public_key,context->peer_client_key.ec.public_key_length,hash,hash_length,signature,signature_length))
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
    if((!context->ticket_requested) || !htls_session_ticket_enabled(&context->config) || (context->session_id_length==0))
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
    entry.use_extended_master_secret=context->use_extended_master_secret;
    entry.timestamp=htls_time_now();
    htls_session_entry_set_revocation(context,&entry);
    uint8_t ticket[256];
    size_t ticket_length=0;
    if(!htls_ticket_encrypt(context,&entry,ticket,&ticket_length))
    {
        return HTLS_OK;
    }
    uint8_t body[512];
    htls_writer_t writer;
    htls_writer_init(&writer,body,sizeof(body));
    htls_writer_u8(&writer,0);
    htls_writer_u8(&writer,0x01);
    htls_writer_u8(&writer,0x51);
    htls_writer_u8(&writer,0x80);
    htls_writer_u16(&writer,(uint16_t)ticket_length);
    htls_writer_bytes(&writer,ticket,ticket_length);
    if(!writer.ok)
    {
        return HTLS_OK;
    }
    return htls_send_handshake(context,HTLS_HANDSHAKE_NEW_SESSION_TICKET,body,writer.length);
}

static bool htls_build_client_hello(htls_context_t *context,uint8_t *body,size_t capacity,size_t *body_length)
{
    const uint16_t *suites=context->config.cipher_suites;
    size_t suite_count=context->config.cipher_suite_count;
    if((suites==NULL) || (suite_count==0))
    {
        suites=htls_default_cipher_suites;
        suite_count=sizeof(htls_default_cipher_suites)/sizeof(htls_default_cipher_suites[0]);
    }
    if(suite_count > 0x7FFF)
    {
        return false;
    }
    htls_writer_t writer;
    htls_writer_init(&writer,body,capacity);
    htls_writer_u16(&writer,context->max_version);
    htls_writer_bytes(&writer,context->client_random,sizeof(context->client_random));
    htls_writer_u8(&writer,(uint8_t)context->session_id_length);
    htls_writer_bytes(&writer,context->session_id,context->session_id_length);
    htls_writer_u16(&writer,(uint16_t)(suite_count*2));
    for(size_t i=0; i<suite_count; i++)
    {
        htls_writer_u16(&writer,suites[i]);
    }
    htls_writer_u8(&writer,1);
    htls_writer_u8(&writer,0);

    uint8_t extensions[512];
    htls_writer_t ext_writer;
    htls_writer_init(&ext_writer,extensions,sizeof(extensions));
    if((context->config.server_name!=NULL) && (context->config.server_name[0]!='\0'))
    {
        size_t name_length=strlen(context->config.server_name);
        if(name_length > 255)
        {
            return false;
        }
        htls_writer_u16(&ext_writer,HTLS_EXTENSION_SERVER_NAME);
        htls_writer_u16(&ext_writer,(uint16_t)(5+name_length));
        htls_writer_u16(&ext_writer,(uint16_t)(3+name_length));
        htls_writer_u8(&ext_writer,0);
        htls_writer_u16(&ext_writer,(uint16_t)name_length);
        htls_writer_bytes(&ext_writer,(const uint8_t *)context->config.server_name,name_length);
    }
    htls_writer_u16(&ext_writer,HTLS_EXTENSION_SUPPORTED_GROUPS);
    htls_writer_u16(&ext_writer,16);
    htls_writer_u16(&ext_writer,14);
    htls_writer_u16(&ext_writer,HTLS_NAMED_CURVE_X25519);
    htls_writer_u16(&ext_writer,HTLS_NAMED_CURVE_SECP256R1);
    htls_writer_u16(&ext_writer,HTLS_NAMED_CURVE_SECP384R1);
    htls_writer_u16(&ext_writer,HTLS_NAMED_CURVE_SECP521R1);
    htls_writer_u16(&ext_writer,HTLS_NAMED_CURVE_SECP224R1);
    htls_writer_u16(&ext_writer,HTLS_NAMED_CURVE_SECP256K1);
    htls_writer_u16(&ext_writer,HTLS_NAMED_CURVE_BRAINPOOLP256R1);
    if(context->config.max_record_size!=0)
    {
        uint8_t max_fragment_length_code=htls_max_fragment_length_code(context->config.max_record_size);
        if(max_fragment_length_code!=0)
        {
            htls_writer_u16(&ext_writer,HTLS_EXTENSION_MAX_FRAGMENT_LENGTH);
            htls_writer_u16(&ext_writer,1);
            htls_writer_u8(&ext_writer,max_fragment_length_code);
        }
        htls_writer_u16(&ext_writer,HTLS_EXTENSION_RECORD_SIZE_LIMIT);
        htls_writer_u16(&ext_writer,2);
        htls_writer_u16(&ext_writer,context->config.max_record_size);
    }
    htls_writer_u16(&ext_writer,HTLS_EXTENSION_EC_POINT_FORMATS);
    htls_writer_u16(&ext_writer,2);
    htls_writer_u8(&ext_writer,1);
    htls_writer_u8(&ext_writer,0);
    htls_writer_u16(&ext_writer,HTLS_EXTENSION_SIGNATURE_ALGORITHMS);
    htls_writer_u16(&ext_writer,30);
    htls_writer_u16(&ext_writer,28);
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
    if((context->config.alpn_protocols!=NULL) && (context->config.alpn_protocol_count>0))
    {
        size_t alpn_list_length=0;
        for(size_t i=0; i<context->config.alpn_protocol_count; i++)
        {
            if(context->config.alpn_protocols[i]==NULL)
            {
                return false;
            }
            size_t protocol_length=strlen(context->config.alpn_protocols[i]);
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
        for(size_t i=0; i<context->config.alpn_protocol_count; i++)
        {
            size_t protocol_length=strlen(context->config.alpn_protocols[i]);
            htls_writer_u8(&ext_writer,(uint8_t)protocol_length);
            htls_writer_bytes(&ext_writer,(const uint8_t *)context->config.alpn_protocols[i],protocol_length);
        }
    }
    if(context->ticket_requested)
    {
        htls_writer_u16(&ext_writer,35);
        htls_writer_u16(&ext_writer,(uint16_t)context->client_ticket_length);
        htls_writer_bytes(&ext_writer,context->client_ticket,context->client_ticket_length);
    }
    if(context->config.request_ocsp_stapling)
    {
        htls_writer_u16(&ext_writer,5);
        htls_writer_u16(&ext_writer,5);
        htls_writer_u8(&ext_writer,1);
        htls_writer_u16(&ext_writer,0);
        htls_writer_u16(&ext_writer,0);
    }
    if(context->config.encrypt_then_mac!=HTLS_ETM_DISABLED)
    {
        htls_writer_u16(&ext_writer,HTLS_EXTENSION_ENCRYPT_THEN_MAC);
        htls_writer_u16(&ext_writer,0);
    }
    htls_writer_u16(&ext_writer,HTLS_EXTENSION_EXTENDED_MASTER_SECRET);
    htls_writer_u16(&ext_writer,0);
    htls_writer_u16(&ext_writer,HTLS_EXTENSION_RENEGOTIATION_INFO);
    htls_writer_u16(&ext_writer,1);
    htls_writer_u8(&ext_writer,0);
    if(!ext_writer.ok)
    {
        return false;
    }
    htls_writer_u16(&writer,(uint16_t)ext_writer.length);
    htls_writer_bytes(&writer,extensions,ext_writer.length);
    if(!writer.ok)
    {
        return false;
    }
    *body_length=writer.length;
    return true;
}

static bool htls_build_server_hello(htls_context_t *context,uint8_t *body,size_t capacity,size_t *body_length)
{
    htls_writer_t writer;
    htls_writer_init(&writer,body,capacity);
    htls_writer_u16(&writer,context->max_version);
    htls_writer_bytes(&writer,context->server_random,sizeof(context->server_random));
    htls_writer_u8(&writer,(uint8_t)context->session_id_length);
    htls_writer_bytes(&writer,context->session_id,context->session_id_length);
    htls_writer_u16(&writer,context->cipher_suite);
    htls_writer_u8(&writer,0);

    uint8_t extensions[512];
    htls_writer_t ext_writer;
    htls_writer_init(&ext_writer,extensions,sizeof(extensions));
    if(context->ticket_requested && htls_session_ticket_enabled(&context->config))
    {
        htls_writer_u16(&ext_writer,35);
        htls_writer_u16(&ext_writer,0);
    }
    if(context->ocsp_stapling_requested
            && (context->config.ocsp_response!=NULL)
            && (context->config.ocsp_response_length>0))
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
    if((context->peer_max_fragment_length_code!=0)
            && (context->config.max_record_size==0
                || (context->config.max_record_size>=htls_max_fragment_length_size(context->peer_max_fragment_length_code))))
    {
        htls_writer_u16(&ext_writer,HTLS_EXTENSION_MAX_FRAGMENT_LENGTH);
        htls_writer_u16(&ext_writer,1);
        htls_writer_u8(&ext_writer,context->peer_max_fragment_length_code);
    }
    if(context->peer_record_size_limit_set && (context->config.max_record_size!=0))
    {
        htls_writer_u16(&ext_writer,HTLS_EXTENSION_RECORD_SIZE_LIMIT);
        htls_writer_u16(&ext_writer,2);
        htls_writer_u16(&ext_writer,context->config.max_record_size);
    }
    if(context->use_extended_master_secret)
    {
        htls_writer_u16(&ext_writer,HTLS_EXTENSION_EXTENDED_MASTER_SECRET);
        htls_writer_u16(&ext_writer,0);
    }
    if(context->encrypt_then_mac)
    {
        htls_writer_u16(&ext_writer,HTLS_EXTENSION_ENCRYPT_THEN_MAC);
        htls_writer_u16(&ext_writer,0);
    }
    htls_writer_u16(&ext_writer,HTLS_EXTENSION_RENEGOTIATION_INFO);
    htls_writer_u16(&ext_writer,1);
    htls_writer_u8(&ext_writer,0);
    if(!ext_writer.ok)
    {
        return false;
    }
    htls_writer_u16(&writer,(uint16_t)ext_writer.length);
    htls_writer_bytes(&writer,extensions,ext_writer.length);
    if(!writer.ok)
    {
        return false;
    }
    *body_length=writer.length;
    return true;
}

static bool htls_build_certificate(htls_context_t *context,uint8_t *body,size_t capacity,size_t *body_length)
{
    const htls_certificate_t *chain=context->config.certificate_chain;
    size_t chain_count=context->config.certificate_chain_count;
    htls_certificate_t single;
    if((chain==NULL) || (chain_count==0))
    {
        single.der=context->config.certificate;
        single.length=context->config.certificate_length;
        chain=&single;
        chain_count=1;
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
    if(!writer.ok)
    {
        return false;
    }
    *body_length=writer.length;
    return true;
}

static bool htls_build_client_key_exchange(htls_context_t *context,uint8_t *body,size_t capacity,size_t *body_length)
{
    htls_writer_t writer;
    if(((context->suite_info!=NULL) && ((context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_ECDHE_RSA) || (context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_ECDHE_ECDSA))))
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
        size_t public_length=(context->ec_named_curve==HTLS_NAMED_CURVE_X25519)?field_bytes:(field_bytes+1);
        if(!htls_ec_public_uncompress(context->ec_named_curve,compressed,public_length,point,&point_length))
        {
            return false;
        }
        if(!htls_ec_shared_secret(context->ec_named_curve,context->ec_public_state.peer_public_key.data,context->ec_private,context->premaster_secret,&context->premaster_length))
        {
            return false;
        }
        htls_writer_init(&writer,body,capacity);
        htls_writer_u8(&writer,(uint8_t)point_length);
        htls_writer_bytes(&writer,point,point_length);
        if(!writer.ok)
        {
            return false;
        }
        *body_length=writer.length;
        return true;
    }

    uint8_t cipher[512];
    size_t cipher_length=0;
    context->premaster_length=48;
    if(!htls_rsa_encrypt_premaster(context->peer_key.rsa.n,context->peer_key.rsa.n_length,context->peer_key.rsa.e,context->peer_key.rsa.e_length,context->premaster_secret,cipher,&cipher_length))
    {
        return false;
    }
    htls_writer_init(&writer,body,capacity);
    htls_writer_u16(&writer,(uint16_t)cipher_length);
    htls_writer_bytes(&writer,cipher,cipher_length);
    if(!writer.ok)
    {
        return false;
    }
    *body_length=writer.length;
    return true;
}

static bool htls_parse_client_key_exchange(htls_context_t *context,const uint8_t *body,size_t body_length)
{
    htls_reader_t reader;
    htls_reader_init(&reader,body,body_length);
    if(((context->suite_info!=NULL) && ((context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_ECDHE_RSA) || (context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_ECDHE_ECDSA))))
    {
        uint8_t point_length=htls_reader_u8(&reader);
        const uint8_t *point=htls_reader_bytes(&reader,point_length);
        if(!reader.ok || (point==NULL))
        {
            htls_set_error(context,HTLS_ERROR_DECODE);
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
    if(!reader.ok || (cipher==NULL) || (cipher_length==0))
    {
        htls_set_error(context,HTLS_ERROR_DECODE);
        return false;
    }
    uint8_t fallback_premaster[48];
    htls_random(context,fallback_premaster,sizeof(fallback_premaster));
    context->premaster_length=48;
    if(!htls_rsa_decrypt_premaster_config(&context->config,cipher,cipher_length,context->premaster_secret))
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
    if(!htls_transcript_hash(context,hash,&hash_length))
    {
        return false;
    }
    return htls_prf(context->prf_hash,context->master_secret,sizeof(context->master_secret),label,hash,hash_length,NULL,0,verify_data,verify_data_length);
}

static htls_result_t htls_client_step(htls_context_t *context)
{
    switch(context->state)
    {
    case HTLS_STATE_CLIENT_HELLO:
    {
        size_t body_length=0;
        if(!htls_build_client_hello(context,context->message_buffer+4,context->message_capacity-4,&body_length))
        {
            return HTLS_ERROR;
        }
        htls_result_t result=htls_send_handshake(context,HTLS_HANDSHAKE_CLIENT_HELLO,context->message_buffer+4,body_length);
        context->state=HTLS_STATE_CLIENT_SERVER_HELLO;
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
        if((type!=HTLS_HANDSHAKE_SERVER_HELLO) || !htls_parse_server_hello(context,body,body_length))
        {
            return HTLS_ERROR;
        }
        if(!htls_transcript_update(context,context->handshake_buffer,total_length))
        {
            return HTLS_ERROR;
        }
        htls_handshake_drop(context,total_length);
        if(context->resuming)
        {
            if(!htls_derive_keys(context))
            {
                return HTLS_ERROR;
            }
            context->state=HTLS_STATE_CLIENT_RESUME_WAIT_CHANGE_CIPHER_SPEC;
        }
        else
        {
            context->state=HTLS_STATE_CLIENT_CERTIFICATE;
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
        context->state=HTLS_STATE_CLIENT_CERTIFICATE_STATUS;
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
        if(context->config.verify_ocsp_stapling && context->config.request_ocsp_stapling
                && !context->resuming && !context->ocsp_status_received)
        {
            htls_set_error(context,HTLS_ERROR_BAD_CERTIFICATE);
            return HTLS_ERROR;
        }
        if(((context->suite_info!=NULL) && ((context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_ECDHE_RSA) || (context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_ECDHE_ECDSA))))
        {
            context->state=HTLS_STATE_CLIENT_SERVER_KEY_EXCHANGE;
        }
        else
        {
            context->state=HTLS_STATE_CLIENT_CERTIFICATE_REQUEST;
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
        context->state=HTLS_STATE_CLIENT_CERTIFICATE_REQUEST;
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
        if(type==HTLS_HANDSHAKE_CERTIFICATE_REQUEST)
        {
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
        context->state=HTLS_STATE_CLIENT_SERVER_HELLO_DONE;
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
        context->state=HTLS_STATE_CLIENT_KEY_EXCHANGE;
        return HTLS_OK;
    }
    case HTLS_STATE_CLIENT_KEY_EXCHANGE:
    {
        context->client_certificate_present=false;
        if(context->client_certificate_requested)
        {
            bool has_client_certificate=((context->config.certificate_chain_count>0)
                                         || ((context->config.certificate!=NULL) && (context->config.certificate_length>0)))
                                         && htls_client_certificate_compatible(context);
            htls_result_t certificate_result=HTLS_OK;
            if(has_client_certificate)
            {
                size_t certificate_body_length=0;
                if(!htls_build_certificate(context,context->message_buffer+4,context->message_capacity-4,&certificate_body_length))
                {
                    return HTLS_ERROR;
                }
                certificate_result=htls_send_handshake(context,HTLS_HANDSHAKE_CERTIFICATE,context->message_buffer+4,certificate_body_length);
                context->client_certificate_present=true;
            }
            else
            {
                static const uint8_t empty_certificate[3]= {0,0,0};
                certificate_result=htls_send_handshake(context,HTLS_HANDSHAKE_CERTIFICATE,empty_certificate,sizeof(empty_certificate));
            }
            if(certificate_result==HTLS_ERROR)
            {
                return HTLS_ERROR;
            }
        }
        if((context->suite_info==NULL) || (context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_RSA))
        {
            context->premaster_secret[0]=0x03;
            context->premaster_secret[1]=0x03;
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
        if(!htls_derive_master_secret(context) || !htls_derive_keys(context))
        {
            return HTLS_ERROR;
        }
        if(context->client_certificate_present)
        {
            context->state=HTLS_STATE_CLIENT_CERTIFICATE_VERIFY;
        }
        else
        {
            context->state=HTLS_STATE_CLIENT_CHANGE_CIPHER_SPEC;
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
        context->state=HTLS_STATE_CLIENT_CHANGE_CIPHER_SPEC;
        return result;
    }
    case HTLS_STATE_CLIENT_CHANGE_CIPHER_SPEC:
    {
        htls_result_t result=htls_send_change_cipher_spec(context);
        if(result==HTLS_ERROR)
        {
            return HTLS_ERROR;
        }
        context->state=HTLS_STATE_CLIENT_FINISHED;
        return result;
    }
    case HTLS_STATE_CLIENT_FINISHED:
    {
        uint8_t verify_data[12];
        if(!htls_finished_verify_data(context,"client finished",verify_data,sizeof(verify_data)))
        {
            return HTLS_ERROR;
        }
        htls_result_t result=htls_send_handshake(context,HTLS_HANDSHAKE_FINISHED,verify_data,sizeof(verify_data));
        if(result==HTLS_ERROR)
        {
            return HTLS_ERROR;
        }
        context->state=HTLS_STATE_CLIENT_WAIT_CHANGE_CIPHER_SPEC;
        return result;
    }
    case HTLS_STATE_CLIENT_WAIT_CHANGE_CIPHER_SPEC:
    {
        if(context->peer_change_cipher_spec)
        {
            context->state=HTLS_STATE_CLIENT_WAIT_FINISHED;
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
        if((type!=HTLS_HANDSHAKE_FINISHED) || (body_length!=12))
        {
            return HTLS_ERROR;
        }
        uint8_t verify_data[12];
        if(!htls_finished_verify_data(context,"server finished",verify_data,sizeof(verify_data)))
        {
            return HTLS_ERROR;
        }
        if(!htls_secure_equal(verify_data,body,sizeof(verify_data)))
        {
            return HTLS_ERROR;
        }
        if(!htls_transcript_update(context,context->handshake_buffer,total_length))
        {
            return HTLS_ERROR;
        }
        htls_handshake_drop(context,total_length);
        if((context->config.session_cache!=NULL) && (context->session_id_length>0))
        {
            htls_session_entry_t entry;
            memset(&entry,0,sizeof(entry));
            if(context->config.server_name!=NULL)
            {
                snprintf(entry.host,sizeof(entry.host),"%s",context->config.server_name);
            }
            memcpy(entry.id,context->session_id,context->session_id_length);
            entry.id_length=context->session_id_length;
            memcpy(entry.master_secret,context->master_secret,sizeof(entry.master_secret));
            entry.cipher_suite=context->cipher_suite;
            entry.prf_hash=context->prf_hash;
            entry.use_extended_master_secret=context->use_extended_master_secret;
            htls_session_entry_set_revocation(context,&entry);
            (void)htls_session_cache_put(context->config.session_cache,&entry);
        }
        context->state=HTLS_STATE_CONNECTED;
        return HTLS_OK;
    }
    case HTLS_STATE_CLIENT_RESUME_WAIT_CHANGE_CIPHER_SPEC:
    {
        if(context->peer_change_cipher_spec)
        {
            context->state=HTLS_STATE_CLIENT_RESUME_WAIT_FINISHED;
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
        if((type!=HTLS_HANDSHAKE_FINISHED) || (body_length!=12))
        {
            return HTLS_ERROR;
        }
        uint8_t verify_data[12];
        if(!htls_finished_verify_data(context,"server finished",verify_data,sizeof(verify_data)))
        {
            return HTLS_ERROR;
        }
        if(!htls_secure_equal(verify_data,body,sizeof(verify_data)))
        {
            return HTLS_ERROR;
        }
        if(!htls_transcript_update(context,context->handshake_buffer,total_length))
        {
            return HTLS_ERROR;
        }
        htls_handshake_drop(context,total_length);
        context->state=HTLS_STATE_CLIENT_RESUME_SEND_CHANGE_CIPHER_SPEC;
        return HTLS_OK;
    }
    case HTLS_STATE_CLIENT_RESUME_SEND_CHANGE_CIPHER_SPEC:
    {
        htls_result_t result=htls_send_change_cipher_spec(context);
        if(result==HTLS_ERROR)
        {
            return HTLS_ERROR;
        }
        context->state=HTLS_STATE_CLIENT_RESUME_SEND_FINISHED;
        return result;
    }
    case HTLS_STATE_CLIENT_RESUME_SEND_FINISHED:
    {
        uint8_t verify_data[12];
        if(!htls_finished_verify_data(context,"client finished",verify_data,sizeof(verify_data)))
        {
            return HTLS_ERROR;
        }
        htls_result_t result=htls_send_handshake(context,HTLS_HANDSHAKE_FINISHED,verify_data,sizeof(verify_data));
        if(result==HTLS_ERROR)
        {
            return HTLS_ERROR;
        }
        if((context->config.session_cache!=NULL) && (context->session_id_length>0))
        {
            htls_session_entry_t entry;
            if(htls_session_cache_get_by_id(context->config.session_cache,context->session_id,context->session_id_length,&entry))
            {
                entry.timestamp=htls_time_now();
                htls_session_entry_set_revocation(context,&entry);
                (void)htls_session_cache_put(context->config.session_cache,&entry);
            }
        }
        context->state=HTLS_STATE_CONNECTED;
        return result;
    }
    default:
        break;
    }
    return HTLS_ERROR;
}

static htls_result_t htls_server_step(htls_context_t *context)
{
    switch(context->state)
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
        if((type!=HTLS_HANDSHAKE_CLIENT_HELLO) || !htls_parse_client_hello(context,body,body_length))
        {
            return HTLS_ERROR;
        }
        if(!htls_transcript_update(context,context->handshake_buffer,total_length))
        {
            return HTLS_ERROR;
        }
        htls_handshake_drop(context,total_length);
        htls_random(context,context->server_random,sizeof(context->server_random));
        context->state=HTLS_STATE_SERVER_SERVER_HELLO;
        return HTLS_OK;
    }
    case HTLS_STATE_SERVER_SERVER_HELLO:
    {
        if(!context->resuming)
        {
            /* 未恢复会话时不能回显客户端提供的会话ID。 */
            context->session_id_length=0;
            if((context->config.session_cache!=NULL)
                    || (htls_session_ticket_enabled(&context->config) && context->ticket_requested))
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
        if(context->resuming)
        {
            memcpy(context->master_secret,context->resume_master_secret,sizeof(context->master_secret));
            context->use_extended_master_secret=context->resume_use_extended_master_secret;
            if(!htls_derive_keys(context))
            {
                return HTLS_ERROR;
            }
            context->state=HTLS_STATE_SERVER_RESUME_SEND_CHANGE_CIPHER_SPEC;
        }
        else
        {
            context->state=HTLS_STATE_SERVER_CERTIFICATE;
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
        if((context->config.ocsp_response!=NULL) && (context->config.ocsp_response_length>0) && context->ocsp_stapling_requested)
        {
            context->state=HTLS_STATE_SERVER_CERTIFICATE_STATUS;
        }
        else if(((context->suite_info!=NULL) && ((context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_ECDHE_RSA) || (context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_ECDHE_ECDSA))))
        {
            context->state=HTLS_STATE_SERVER_SERVER_KEY_EXCHANGE;
        }
        else
        {
            context->state=context->config.request_client_certificate?HTLS_STATE_SERVER_CERTIFICATE_REQUEST:HTLS_STATE_SERVER_HELLO_DONE;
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
        if(((context->suite_info!=NULL) && ((context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_ECDHE_RSA) || (context->suite_info->key_exchange==HTLS_KEY_EXCHANGE_ECDHE_ECDSA))))
        {
            context->state=HTLS_STATE_SERVER_SERVER_KEY_EXCHANGE;
        }
        else
        {
            context->state=context->config.request_client_certificate?HTLS_STATE_SERVER_CERTIFICATE_REQUEST:HTLS_STATE_SERVER_HELLO_DONE;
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
        context->state=context->config.request_client_certificate?HTLS_STATE_SERVER_CERTIFICATE_REQUEST:HTLS_STATE_SERVER_HELLO_DONE;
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
        context->client_certificate_requested=true;
        context->state=HTLS_STATE_SERVER_HELLO_DONE;
        return result;
    }
    case HTLS_STATE_SERVER_HELLO_DONE:
    {
        htls_result_t result=htls_send_handshake(context,HTLS_HANDSHAKE_SERVER_HELLO_DONE,NULL,0);
        if(result==HTLS_ERROR)
        {
            return HTLS_ERROR;
        }
        context->state=context->config.request_client_certificate?HTLS_STATE_SERVER_CLIENT_CERTIFICATE:HTLS_STATE_SERVER_CLIENT_KEY_EXCHANGE;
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
            return HTLS_ERROR;
        }
        if(!htls_transcript_update(context,context->handshake_buffer,total_length))
        {
            return HTLS_ERROR;
        }
        htls_handshake_drop(context,total_length);
        context->state=HTLS_STATE_SERVER_CLIENT_KEY_EXCHANGE;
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
        if(!htls_derive_master_secret(context) || !htls_derive_keys(context))
        {
            return HTLS_ERROR;
        }
        context->state=context->client_certificate_present?HTLS_STATE_SERVER_CLIENT_CERTIFICATE_VERIFY:HTLS_STATE_SERVER_WAIT_CHANGE_CIPHER_SPEC;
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
            return HTLS_ERROR;
        }
        if(!htls_transcript_update(context,context->handshake_buffer,total_length))
        {
            return HTLS_ERROR;
        }
        htls_handshake_drop(context,total_length);
        context->state=HTLS_STATE_SERVER_WAIT_CHANGE_CIPHER_SPEC;
        return HTLS_OK;
    }
    case HTLS_STATE_SERVER_WAIT_CHANGE_CIPHER_SPEC:
    {
        if(context->peer_change_cipher_spec)
        {
            context->state=HTLS_STATE_SERVER_WAIT_FINISHED;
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
        if((type!=HTLS_HANDSHAKE_FINISHED) || (body_length!=12))
        {
            return HTLS_ERROR;
        }
        uint8_t verify_data[12];
        if(!htls_finished_verify_data(context,"client finished",verify_data,sizeof(verify_data)))
        {
            return HTLS_ERROR;
        }
        if(!htls_secure_equal(verify_data,body,sizeof(verify_data)))
        {
            return HTLS_ERROR;
        }
        if(!htls_transcript_update(context,context->handshake_buffer,total_length))
        {
            return HTLS_ERROR;
        }
        htls_handshake_drop(context,total_length);
        context->state=HTLS_STATE_SERVER_CHANGE_CIPHER_SPEC;
        return HTLS_OK;
    }
    case HTLS_STATE_SERVER_CHANGE_CIPHER_SPEC:
    {
        htls_result_t result=htls_send_change_cipher_spec(context);
        if(result==HTLS_ERROR)
        {
            return HTLS_ERROR;
        }
        context->state=HTLS_STATE_SERVER_FINISHED;
        return result;
    }
    case HTLS_STATE_SERVER_FINISHED:
    {
        uint8_t verify_data[12];
        if(!htls_finished_verify_data(context,"server finished",verify_data,sizeof(verify_data)))
        {
            return HTLS_ERROR;
        }
        htls_result_t result=htls_send_handshake(context,HTLS_HANDSHAKE_FINISHED,verify_data,sizeof(verify_data));
        if(result==HTLS_ERROR)
        {
            return HTLS_ERROR;
        }
        if((context->config.session_cache!=NULL) && (context->session_id_length>0))
        {
            htls_session_entry_t entry;
            memset(&entry,0,sizeof(entry));
            /* 服务器端缓存按会话ID查找,不使用主机名,避免同一SNI下会话互相覆盖。 */
            memcpy(entry.id,context->session_id,context->session_id_length);
            entry.id_length=context->session_id_length;
            memcpy(entry.master_secret,context->master_secret,sizeof(entry.master_secret));
            entry.cipher_suite=context->cipher_suite;
            entry.prf_hash=context->prf_hash;
            entry.use_extended_master_secret=context->use_extended_master_secret;
            htls_session_entry_set_revocation(context,&entry);
            (void)htls_session_cache_put(context->config.session_cache,&entry);
        }
        htls_result_t ticket_result=htls_send_new_session_ticket(context);
        context->state=HTLS_STATE_CONNECTED;
        if(ticket_result==HTLS_WANT_WRITE)
        {
            return ticket_result;
        }
        return result;
    }
    case HTLS_STATE_SERVER_RESUME_SEND_CHANGE_CIPHER_SPEC:
    {
        htls_result_t result=htls_send_change_cipher_spec(context);
        if(result==HTLS_ERROR)
        {
            return HTLS_ERROR;
        }
        context->state=HTLS_STATE_SERVER_RESUME_SEND_FINISHED;
        return result;
    }
    case HTLS_STATE_SERVER_RESUME_SEND_FINISHED:
    {
        uint8_t verify_data[12];
        if(!htls_finished_verify_data(context,"server finished",verify_data,sizeof(verify_data)))
        {
            return HTLS_ERROR;
        }
        htls_result_t result=htls_send_handshake(context,HTLS_HANDSHAKE_FINISHED,verify_data,sizeof(verify_data));
        if(result==HTLS_ERROR)
        {
            return HTLS_ERROR;
        }
        context->state=HTLS_STATE_SERVER_RESUME_WAIT_CHANGE_CIPHER_SPEC;
        return result;
    }
    case HTLS_STATE_SERVER_RESUME_WAIT_CHANGE_CIPHER_SPEC:
    {
        if(context->peer_change_cipher_spec)
        {
            context->state=HTLS_STATE_SERVER_RESUME_WAIT_FINISHED;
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
        if((type!=HTLS_HANDSHAKE_FINISHED) || (body_length!=12))
        {
            return HTLS_ERROR;
        }
        uint8_t verify_data[12];
        if(!htls_finished_verify_data(context,"client finished",verify_data,sizeof(verify_data)))
        {
            return HTLS_ERROR;
        }
        if(!htls_secure_equal(verify_data,body,sizeof(verify_data)))
        {
            return HTLS_ERROR;
        }
        if(!htls_transcript_update(context,context->handshake_buffer,total_length))
        {
            return HTLS_ERROR;
        }
        htls_handshake_drop(context,total_length);
        htls_result_t ticket_result=htls_send_new_session_ticket(context);
        context->state=HTLS_STATE_CONNECTED;
        if(ticket_result==HTLS_WANT_WRITE)
        {
            return ticket_result;
        }
        return HTLS_OK;
    }
    default:
        break;
    }
    return HTLS_ERROR;
}
