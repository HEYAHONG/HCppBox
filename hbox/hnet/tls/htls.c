/***************************************************************
 * Name:      htls.c
 * Purpose:   实现htls接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-04
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "htls_internal.h"

#include "htls_util.c"
#include "htls_crypto.c"
#include "htls_session.c"
#include "htls_certificate.c"
#include "htls_record.c"
#include "htls_handshake.c"
#include "htls_config.c"
#include "htls_credentials.c"

static bool htls_config_get_certificate_info(const htls_config_t *config,uint8_t *certificate_key_type,uint16_t *certificate_ec_named_curve,htls_rsa_pss_info_t *certificate_pss)
{
    *certificate_key_type=HTLS_CERTIFICATE_KEY_NONE;
    *certificate_ec_named_curve=0;
    memset(certificate_pss,0,sizeof(*certificate_pss));
    bool is_server=(config->role==HTLS_ROLE_SERVER);
    const uint8_t *leaf_certificate=config->certificate;
    size_t leaf_certificate_length=config->certificate_length;
    bool has_certificate=(config->certificate_chain_count>0)
                         || ((leaf_certificate!=NULL) && (leaf_certificate_length>0));
    if(!is_server && !has_certificate)
    {
        return true;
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
    if(algorithm_type==HASN1_FILE_PEM_PKEY_ALGORITHM_RSA)
    {
        if((config->rsa_n==NULL) || (config->rsa_n_length==0) || (config->rsa_d==NULL) || (config->rsa_d_length==0))
        {
            return false;
        }
        if(htls_pss_info_from_algorithm(&key_object.data.pkey.algorithm,certificate_pss))
        {
            if(certificate_pss->has_parameters)
            {
                if((certificate_pss->hash==0) || (htls_pss_pss_scheme(certificate_pss->hash)==0))
                {
                    return false;
                }
                if(certificate_pss->salt_length>HPSS_MAX_SALT_BYTES)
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
        if((named_curve==0) || (config->ec_private_key==NULL) || (config->ec_private_key_length==0))
        {
            return false;
        }
        *certificate_ec_named_curve=named_curve;
        *certificate_key_type=HTLS_CERTIFICATE_KEY_EC;
        return true;
    }
    if(algorithm_type==HASN1_FILE_PEM_PKEY_ALGORITHM_ED25519)
    {
        if((config->eddsa_private_key==NULL)
                || (config->eddsa_private_key_length!=HED25519_EDSIGN_SECRET_KEY_SIZE)
                || (config->eddsa_algorithm!=HTLS_EDDSA_ED25519))
        {
            return false;
        }
        *certificate_key_type=HTLS_CERTIFICATE_KEY_ED25519;
        return true;
    }
    if(algorithm_type==HASN1_FILE_PEM_PKEY_ALGORITHM_ED448)
    {
        if((config->eddsa_private_key==NULL)
                || (config->eddsa_private_key_length!=HED448_SECRET_KEY_SIZE)
                || (config->eddsa_algorithm!=HTLS_EDDSA_ED448))
        {
            return false;
        }
        *certificate_key_type=HTLS_CERTIFICATE_KEY_ED448;
        return true;
    }
    return false;
}

bool htls_config_check(const htls_config_t *config)
{
    if((config==NULL) || (config->read_callback==NULL) || (config->write_callback==NULL))
    {
        return false;
    }
    if((config->role!=HTLS_ROLE_CLIENT) && (config->role!=HTLS_ROLE_SERVER))
    {
        return false;
    }
    if((config->cipher_suite_count>0) && (config->cipher_suites==NULL))
    {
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
    uint16_t min_version=(config->min_version==0)?0x0303:config->min_version;
    uint16_t max_version=(config->max_version==0)?0x0303:config->max_version;
    if((min_version!=0x0303) || (max_version!=0x0303))
    {
        return false;
    }
    if((config->role==HTLS_ROLE_CLIENT)
            && (config->verify_mode==HTLS_VERIFY_PEER)
            && ((config->trust_anchor==NULL) || (config->trust_anchor_length==0)))
    {
        return false;
    }
    if((config->alpn_protocol_count>0) && (config->alpn_protocols==NULL))
    {
        return false;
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
    uint8_t certificate_key_type=HTLS_CERTIFICATE_KEY_NONE;
    uint16_t certificate_ec_named_curve=0;
    htls_rsa_pss_info_t certificate_pss;
    if(!htls_config_get_certificate_info(config,&certificate_key_type,&certificate_ec_named_curve,&certificate_pss))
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

static bool htls_context_layout(const htls_config_t *config,size_t *rx_capacity,size_t *tx_capacity,size_t *handshake_capacity,size_t *message_capacity,size_t *transcript_capacity,size_t *total_size)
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
    (void)htls_config_get_certificate_info(config,&certificate_key_type,&certificate_ec_named_curve,&certificate_pss);
    bool need_transcript=(config->role==HTLS_ROLE_CLIENT)
                         && ((certificate_key_type==HTLS_CERTIFICATE_KEY_ED25519)
                             || (certificate_key_type==HTLS_CERTIFICATE_KEY_ED448)
                             || (certificate_key_type==HTLS_CERTIFICATE_KEY_RSA_PSS));
    if((config->role==HTLS_ROLE_SERVER) && (config->request_client_certificate || config->require_client_certificate))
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
    size_t total=sizeof(htls_context_t);
    total=htls_align_size(total)+rx;
    total=htls_align_size(total)+tx;
    total=htls_align_size(total)+handshake;
    total=htls_align_size(total)+message;
    total=htls_align_size(total)+transcript;
    total=htls_align_size(total);
    *rx_capacity=rx;
    *tx_capacity=tx;
    *handshake_capacity=handshake;
    *message_capacity=message;
    *transcript_capacity=transcript;
    *total_size=total;
    return true;
}

size_t htls_context_buffer_size(const htls_config_t *config)
{
    size_t rx_capacity=0;
    size_t tx_capacity=0;
    size_t handshake_capacity=0;
    size_t message_capacity=0;
    size_t transcript_capacity=0;
    size_t total_size=0;
    if(!htls_context_layout(config,&rx_capacity,&tx_capacity,&handshake_capacity,&message_capacity,&transcript_capacity,&total_size))
    {
        return 0;
    }
    return total_size;
}

htls_context_t *htls_context_init(void *buffer,size_t buffer_size,const htls_config_t *config)
{
    size_t rx_capacity=0;
    size_t tx_capacity=0;
    size_t handshake_capacity=0;
    size_t message_capacity=0;
    size_t transcript_capacity=0;
    size_t total_size=0;
    if((buffer==NULL) || (config==NULL))
    {
        return NULL;
    }
    if((((uintptr_t)buffer)%htls_context_alignment())!=0)
    {
        return NULL;
    }
    if(!htls_context_layout(config,&rx_capacity,&tx_capacity,&handshake_capacity,&message_capacity,&transcript_capacity,&total_size))
    {
        return NULL;
    }
    if(buffer_size<total_size)
    {
        return NULL;
    }
    if(!htls_config_check(config))
    {
        return NULL;
    }
    uint8_t certificate_key_type=HTLS_CERTIFICATE_KEY_NONE;
    uint16_t certificate_ec_named_curve=0;
    htls_rsa_pss_info_t certificate_pss;
    memset(&certificate_pss,0,sizeof(certificate_pss));
    if(!htls_config_get_certificate_info(config,&certificate_key_type,&certificate_ec_named_curve,&certificate_pss))
    {
        return NULL;
    }
    htls_context_t *context=(htls_context_t *)buffer;
    memset(context,0,sizeof(*context));
    size_t offset=htls_align_size(sizeof(htls_context_t));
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
    }
    offset=htls_align_size(offset+transcript_capacity);
    context->total_size=total_size;
    context->max_record_size=(config->max_record_size==0)?HTLS_MAX_PLAINTEXT:config->max_record_size;
    context->max_handshake_size=(config->max_handshake_size==0)?HTLS_MAX_HANDSHAKE:config->max_handshake_size;

    context->config=*config;
    if(config->single_cipher_suite!=0)
    {
        context->single_cipher_suite=config->single_cipher_suite;
        context->config.cipher_suites=&context->single_cipher_suite;
        context->config.cipher_suite_count=1;
    }
    context->role=config->role;
    context->state=(config->role==HTLS_ROLE_CLIENT)?HTLS_STATE_CLIENT_HELLO:HTLS_STATE_SERVER_CLIENT_HELLO;
    context->error=HTLS_ERROR_NONE;
    context->min_version=(config->min_version==0)?0x0303:config->min_version;
    context->max_version=(config->max_version==0)?0x0303:config->max_version;
    context->prf_hash=HTLS_PRF_SHA256;
    context->certificate_is_ec=(certificate_key_type==HTLS_CERTIFICATE_KEY_EC);
    context->certificate_key_type=certificate_key_type;
    context->certificate_ec_named_curve=certificate_ec_named_curve;
    context->certificate_pss=certificate_pss;
    context->heap_allocated=false;
    if(config->role==HTLS_ROLE_CLIENT)
    {
        if((config->session_cache!=NULL) && (config->server_name!=NULL))
        {
            htls_session_entry_t *entry=htls_session_cache_find_by_host(config->session_cache,config->server_name);
            if((entry!=NULL) && entry->valid)
            {
                memcpy(context->session_id,entry->id,entry->id_length);
                context->session_id_length=entry->id_length;
                memcpy(context->resume_master_secret,entry->master_secret,sizeof(context->resume_master_secret));
                context->resume_cipher_suite=entry->cipher_suite;
                context->resume_prf_hash=entry->prf_hash;
                context->resume_use_extended_master_secret=entry->use_extended_master_secret;
                context->resume_requested=true;
                if(entry->has_ticket && (entry->ticket_length>0) && (entry->ticket_length<=sizeof(context->client_ticket)))
                {
                    memcpy(context->client_ticket,entry->ticket,entry->ticket_length);
                    context->client_ticket_length=entry->ticket_length;
                    context->ticket_requested=true;
                }
            }
        }
        if(config->request_session_ticket)
        {
            context->ticket_requested=true;
        }
    }
    if(!htls_random_init(context))
    {
        htls_secure_zero(context,total_size);
        return NULL;
    }
    if((hsha2_sha256_starts(&context->transcript_sha256)!=0)
            || (hsha2_sha384_starts(&context->transcript_sha384)!=0)
            || (hsha2_sha512_starts(&context->transcript_sha512)!=0))
    {
        htls_secure_zero(context,total_size);
        return NULL;
    }
    if(config->role==HTLS_ROLE_CLIENT)
    {
        htls_random(context,context->client_random,sizeof(context->client_random));
    }
    return context;
}

htls_context_t *htls_context_create(const htls_config_t *config)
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
    context->heap_allocated=true;
    return context;
}

void htls_context_deinit(htls_context_t *context)
{
    if(context!=NULL)
    {
        size_t total_size=context->total_size;
        if(total_size<sizeof(*context))
        {
            total_size=sizeof(*context);
        }
        htls_secure_zero(context,total_size);
    }
}

void htls_context_free(htls_context_t *context)
{
    if(context!=NULL)
    {
        bool heap_allocated=context->heap_allocated;
        htls_context_deinit(context);
        if(heap_allocated)
        {
            hfree(context);
        }
    }
}

void *htls_context_get_io_usr(const htls_context_t *context)
{
    if(context==NULL)
    {
        return NULL;
    }
    return context->config.io_usr;
}

htls_error_t htls_get_error(const htls_context_t *context)
{
    if(context==NULL)
    {
        return HTLS_ERROR_INVALID_ARGUMENT;
    }
    return context->error;
}

htls_result_t htls_connect(htls_context_t *context)
{
    if(context==NULL)
    {
        return HTLS_ERROR;
    }
    if(context->state==HTLS_STATE_CONNECTED)
    {
        return htls_flush(context);
    }
    if((context->state==HTLS_STATE_CLOSED) || context->closed)
    {
        return HTLS_CLOSED;
    }
    if(context->state==HTLS_STATE_ERROR)
    {
        return HTLS_ERROR;
    }

    for(;;)
    {
        htls_result_t result=htls_flush(context);
        if(result!=HTLS_OK)
        {
            return result;
        }
        if(context->state==HTLS_STATE_CONNECTED)
        {
            return HTLS_OK;
        }
        if((context->state==HTLS_STATE_CLOSED) || context->closed)
        {
            return HTLS_CLOSED;
        }
        if(context->state==HTLS_STATE_ERROR)
        {
            return HTLS_ERROR;
        }
        result=(context->role==HTLS_ROLE_CLIENT)?htls_client_step(context):htls_server_step(context);
        if(result!=HTLS_OK)
        {
            if(result==HTLS_ERROR)
            {
                if(context->error==HTLS_ERROR_NONE)
                {
                    htls_set_error(context,HTLS_ERROR_INTERNAL);
                }
                htls_try_send_fatal_alert(context);
            }
            return result;
        }
    }
}

htls_result_t htls_read(htls_context_t *context,uint8_t *buffer,size_t length,size_t *read_length)
{
    if((context==NULL) || (buffer==NULL) || (read_length==NULL))
    {
        return HTLS_ERROR;
    }
    *read_length=0;
    if(context->state!=HTLS_STATE_CONNECTED)
    {
        htls_set_error(context,HTLS_ERROR_INVALID_STATE);
        return (context->state==HTLS_STATE_CLOSED)?HTLS_CLOSED:HTLS_ERROR;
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
            if(context->state!=HTLS_STATE_CLOSED)
            {
                if(context->error==HTLS_ERROR_NONE)
                {
                    htls_set_error(context,HTLS_ERROR_PROTOCOL);
                }
                htls_try_send_fatal_alert(context);
            }
            return (context->state==HTLS_STATE_CLOSED)?HTLS_CLOSED:HTLS_ERROR;
        }
        if(context->state==HTLS_STATE_CLOSED)
        {
            return HTLS_CLOSED;
        }
    }
}

htls_result_t htls_write(htls_context_t *context,const uint8_t *buffer,size_t length,size_t *written_length)
{
    if((context==NULL) || ((buffer==NULL) && (length>0)) || (written_length==NULL))
    {
        return HTLS_ERROR;
    }
    *written_length=0;
    if(context->state!=HTLS_STATE_CONNECTED)
    {
        htls_set_error(context,HTLS_ERROR_INVALID_STATE);
        return (context->state==HTLS_STATE_CLOSED)?HTLS_CLOSED:HTLS_ERROR;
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
        if(chunk > context->max_record_size)
        {
            chunk=context->max_record_size;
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

htls_result_t htls_shutdown(htls_context_t *context)
{
    if(context==NULL)
    {
        return HTLS_ERROR;
    }
    if(context->state==HTLS_STATE_CLOSED)
    {
        return HTLS_OK;
    }
    if(context->state==HTLS_STATE_CONNECTED)
    {
        if(!context->closed)
        {
            if(!htls_record_append(context,HTLS_CONTENT_ALERT,(const uint8_t *)"\x01\x00",2))
            {
                htls_set_error(context,HTLS_ERROR_INTERNAL);
                return HTLS_ERROR;
            }
            context->closed=true;
        }
        htls_result_t result=htls_flush(context);
        if(result!=HTLS_OK)
        {
            return result;
        }
    }
    context->state=HTLS_STATE_CLOSED;
    return HTLS_OK;
}

uint16_t htls_get_cipher_suite(const htls_context_t *context)
{
    if(context==NULL)
    {
        return 0;
    }
    return context->cipher_suite;
}

const char *htls_get_alpn_protocol(const htls_context_t *context)
{
    if((context==NULL) || (context->alpn_protocol[0]=='\0'))
    {
        return NULL;
    }
    return context->alpn_protocol;
}

bool htls_is_session_reused(const htls_context_t *context)
{
    if(context==NULL)
    {
        return false;
    }
    return context->resuming;
}

const char *htls_get_server_name(const htls_context_t *context)
{
    if(context==NULL)
    {
        return NULL;
    }
    if(context->server_name_set)
    {
        return context->server_name;
    }
    return context->config.server_name;
}
