/***************************************************************
 * Name:      htls_dtls.c
 * Purpose:   实现htls DTLS基础接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-06
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "htls_dtls.h"
#include "htls_internal.h"
#include "../../hdefaults.h"
#include "string.h"

static uint16_t htls_dtls_read_u16(const uint8_t *data)
{
    return (uint16_t)(((uint16_t)data[0]<<8)|data[1]);
}

static uint32_t htls_dtls_read_u24(const uint8_t *data)
{
    return ((uint32_t)data[0]<<16)|((uint32_t)data[1]<<8)|data[2];
}

static uint64_t htls_dtls_read_u48(const uint8_t *data)
{
    uint64_t value=0;
    for(size_t i=0; i<6; i++)
    {
        value=(value<<8)|data[i];
    }
    return value;
}

bool htls_dtls_record_header_parse(const uint8_t *data,size_t length,htls_dtls_record_header_t *header)
{
    if((data==NULL) || (header==NULL) || (length<HTLS_DTLS_RECORD_HEADER_LENGTH))
    {
        return false;
    }
    header->type=data[0];
    header->version=htls_dtls_read_u16(data+1);
    header->epoch=htls_dtls_read_u16(data+3);
    header->sequence=htls_dtls_read_u48(data+5);
    header->length=htls_dtls_read_u16(data+11);
    if(header->sequence>(0xFFFFFFFFFFFFULL))
    {
        return false;
    }
    return true;
}

bool htls_dtls_record_header_build(uint8_t *output,size_t capacity,const htls_dtls_record_header_t *header,size_t *written)
{
    if((output==NULL) || (header==NULL) || (written==NULL) || (capacity<HTLS_DTLS_RECORD_HEADER_LENGTH))
    {
        return false;
    }
    if(header->sequence>(0xFFFFFFFFFFFFULL))
    {
        return false;
    }
    output[0]=header->type;
    output[1]=(uint8_t)(header->version>>8);
    output[2]=(uint8_t)header->version;
    output[3]=(uint8_t)(header->epoch>>8);
    output[4]=(uint8_t)header->epoch;
    for(size_t i=0; i<6; i++)
    {
        output[5+i]=(uint8_t)(header->sequence>>((5-i)*8));
    }
    output[11]=(uint8_t)(header->length>>8);
    output[12]=(uint8_t)header->length;
    *written=HTLS_DTLS_RECORD_HEADER_LENGTH;
    return true;
}

bool htls_dtls_handshake_header_parse(const uint8_t *data,size_t length,htls_dtls_handshake_header_t *header)
{
    if((data==NULL) || (header==NULL) || (length<HTLS_DTLS_HANDSHAKE_HEADER_LENGTH))
    {
        return false;
    }
    header->type=data[0];
    header->length=htls_dtls_read_u24(data+1);
    header->message_seq=htls_dtls_read_u16(data+4);
    header->fragment_offset=htls_dtls_read_u24(data+6);
    header->fragment_length=htls_dtls_read_u24(data+9);
    if((header->fragment_offset>header->length)
            || (header->fragment_length>(header->length-header->fragment_offset)))
    {
        return false;
    }
    return true;
}

bool htls_dtls_handshake_header_build(uint8_t *output,size_t capacity,const htls_dtls_handshake_header_t *header,size_t *written)
{
    if((output==NULL) || (header==NULL) || (written==NULL) || (capacity<HTLS_DTLS_HANDSHAKE_HEADER_LENGTH))
    {
        return false;
    }
    if((header->length>0xFFFFFF)
            || (header->fragment_offset>0xFFFFFF)
            || (header->fragment_length>0xFFFFFF)
            || (header->fragment_offset>header->length)
            || (header->fragment_length>(header->length-header->fragment_offset)))
    {
        return false;
    }
    output[0]=header->type;
    output[1]=(uint8_t)(header->length>>16);
    output[2]=(uint8_t)(header->length>>8);
    output[3]=(uint8_t)header->length;
    output[4]=(uint8_t)(header->message_seq>>8);
    output[5]=(uint8_t)header->message_seq;
    output[6]=(uint8_t)(header->fragment_offset>>16);
    output[7]=(uint8_t)(header->fragment_offset>>8);
    output[8]=(uint8_t)header->fragment_offset;
    output[9]=(uint8_t)(header->fragment_length>>16);
    output[10]=(uint8_t)(header->fragment_length>>8);
    output[11]=(uint8_t)header->fragment_length;
    *written=HTLS_DTLS_HANDSHAKE_HEADER_LENGTH;
    return true;
}

bool htls_dtls_config_check(const htls_dtls_config_t *config)
{
    if(config==NULL)
    {
        return false;
    }
    if((config->dtls_version!=HTLS_DTLS_VERSION_1_2)
            && (config->dtls_version!=HTLS_DTLS_VERSION_1_3))
    {
        return false;
    }
    if(config->max_datagram_size<256)
    {
        return false;
    }
    if((config->dtls_version==HTLS_DTLS_VERSION_1_2)
            && ((config->tls.min_version!=HTLS_VERSION_TLS12)
                || (config->tls.max_version!=HTLS_VERSION_TLS12)))
    {
        return false;
    }
    if((config->dtls_version==HTLS_DTLS_VERSION_1_3)
            && ((config->tls.min_version!=HTLS_VERSION_TLS13)
                || (config->tls.max_version!=HTLS_VERSION_TLS13)))
    {
        return false;
    }
    if((config->anti_replay_window==0) || (config->anti_replay_window>64))
    {
        return false;
    }
    if((config->tls.cipher_suites!=NULL) && (config->tls.cipher_suite_count>0))
    {
        for(size_t i=0; i<config->tls.cipher_suite_count; i++)
        {
            if(htls_cipher_suite_is_gost_suite(config->tls.cipher_suites[i]))
            {
                /* DTLS不协商GOST套件。 */
                return false;
            }
            const htls_cipher_suite_info_t *info=NULL;
            for(size_t j=0; j<sizeof(htls_cipher_suite_infos)/sizeof(htls_cipher_suite_infos[0]); j++)
            {
                if(htls_cipher_suite_infos[j].htls_tls_identifier==config->tls.cipher_suites[i])
                {
                    info=&htls_cipher_suite_infos[j];
                    break;
                }
            }
            if((info!=NULL) && ((info->htls_tls_protection==HTLS_PROTECTION_CBC)
                    || (info->htls_tls_protection==HTLS_PROTECTION_RC4)))
            {
                bool srp_dtls12=(config->dtls_version==HTLS_DTLS_VERSION_1_2)
                                && htls_key_exchange_is_srp(info->key_exchange)
                                && (info->htls_tls_protection==HTLS_PROTECTION_CBC);
                if(!srp_dtls12)
                {
                    return false;
                }
            }
            if((info!=NULL) && htls_key_exchange_is_srp(info->key_exchange)
                    && (config->dtls_version==HTLS_DTLS_VERSION_1_3))
            {
                return false;
            }
            if((config->dtls_version==HTLS_DTLS_VERSION_1_3)
                    && (config->tls.cipher_suites[i]==HTLS_CIPHER_AES_128_CCM_8_SHA256))
            {
                /* DTLS1.3显式配置CCM_8时直接拒绝。 */
                return false;
            }
            if((config->dtls_version==HTLS_DTLS_VERSION_1_3) && (info!=NULL)
                    && ((info->htls_tls_protection==HTLS_PROTECTION_SM4_GCM)
                        || (info->htls_tls_protection==HTLS_PROTECTION_SM4_CCM)))
            {
                /* DTLS1.3不协商SM4-GCM/CCM。 */
                return false;
            }
            if((config->dtls_version==HTLS_DTLS_VERSION_1_3) && (info!=NULL)
                    && (info->htls_tls_protection==HTLS_PROTECTION_INTEGRITY_ONLY))
            {
                /* 仅完整性套件仅用于TLS1.3记录层。 */
                return false;
            }
        }
    }
    if((config->tls.single_cipher_suite!=0)
            && htls_cipher_suite_is_gost_suite(config->tls.single_cipher_suite))
    {
        /* DTLS不协商GOST套件。 */
        return false;
    }
    if((config->dtls_version==HTLS_DTLS_VERSION_1_3)
            && (config->tls.single_cipher_suite==HTLS_CIPHER_AES_128_CCM_8_SHA256))
    {
        return false;
    }
    if((config->dtls_version==HTLS_DTLS_VERSION_1_3)
            && ((config->tls.single_cipher_suite==HTLS_CIPHER_SM4_GCM_SM3)
                || (config->tls.single_cipher_suite==HTLS_CIPHER_SM4_CCM_SM3)))
    {
        /* DTLS1.3不协商SM4-GCM/CCM。 */
        return false;
    }
    if((config->dtls_version==HTLS_DTLS_VERSION_1_3)
            && ((config->tls.single_cipher_suite==HTLS_CIPHER_TLS_SHA256_SHA256)
                || (config->tls.single_cipher_suite==HTLS_CIPHER_TLS_SHA384_SHA384)))
    {
        /* 仅完整性套件仅用于TLS1.3记录层。 */
        return false;
    }
    if((config->cookie_secret==NULL) && (config->cookie_secret_length>0))
    {
        return false;
    }
    if(((config->connection_id==NULL) && (config->connection_id_length>0))
            || (config->connection_id_length>HTLS_DTLS13_CID_MAX))
    {
        return false;
    }
    if((config->srtp_policy!=HTLS_SRTP_POLICY_SERVER_PREFERENCE)
            && (config->srtp_policy!=HTLS_SRTP_POLICY_CLIENT_PREFERENCE))
    {
        return false;
    }
    if((config->srtp_profile_count>HTLS_SRTP_MAX_PROFILES)
            || (config->srtp_mki_length>HTLS_SRTP_MAX_MKI_LENGTH))
    {
        return false;
    }
    for(size_t i=0; i<config->srtp_profile_count; i++)
    {
        if(htls_srtp_profile_key_material_length(config->srtp_profiles[i])==0)
        {
            return false;
        }
        for(size_t j=0; j<i; j++)
        {
            if(config->srtp_profiles[j]==config->srtp_profiles[i])
            {
                return false;
            }
        }
    }
    return htls_tls_config_check(&config->tls);
}

bool htls_dtls_record_encode(uint8_t *output,size_t capacity,uint16_t version,uint16_t epoch,uint64_t sequence,uint8_t type,const uint8_t *payload,size_t payload_length,size_t *written)
{
    if((output==NULL) || ((payload==NULL) && (payload_length>0)) || (written==NULL) || (payload_length>0xFFFF))
    {
        return false;
    }
    if(capacity<(HTLS_DTLS_RECORD_HEADER_LENGTH+payload_length))
    {
        return false;
    }
    htls_dtls_record_header_t header;
    memset(&header,0,sizeof(header));
    header.type=type;
    header.version=version;
    header.epoch=epoch;
    header.sequence=sequence;
    header.length=(uint16_t)payload_length;
    size_t header_length=0;
    if(!htls_dtls_record_header_build(output,capacity,&header,&header_length))
    {
        return false;
    }
    if(payload_length>0)
    {
        memcpy(output+header_length,payload,payload_length);
    }
    *written=header_length+payload_length;
    return true;
}

bool htls_dtls_record_decode(const uint8_t *data,size_t length,htls_dtls_record_header_t *header,const uint8_t **payload,size_t *payload_length,size_t *consumed)
{
    if((data==NULL) || (header==NULL) || (payload==NULL) || (payload_length==NULL) || (consumed==NULL))
    {
        return false;
    }
    if(!htls_dtls_record_header_parse(data,length,header))
    {
        return false;
    }
    size_t total=HTLS_DTLS_RECORD_HEADER_LENGTH+header->length;
    if(length<total)
    {
        return false;
    }
    *payload=data+HTLS_DTLS_RECORD_HEADER_LENGTH;
    *payload_length=header->length;
    *consumed=total;
    return true;
}

bool htls_dtls_handshake_encode(uint8_t *output,size_t capacity,uint8_t type,uint16_t message_seq,const uint8_t *body,size_t body_length,size_t *written)
{
    if((output==NULL) || ((body==NULL) && (body_length>0)) || (written==NULL) || (body_length>0xFFFFFF))
    {
        return false;
    }
    if(capacity<(HTLS_DTLS_HANDSHAKE_HEADER_LENGTH+body_length))
    {
        return false;
    }
    htls_dtls_handshake_header_t header;
    memset(&header,0,sizeof(header));
    header.type=type;
    header.length=(uint32_t)body_length;
    header.message_seq=message_seq;
    header.fragment_offset=0;
    header.fragment_length=(uint32_t)body_length;
    size_t header_length=0;
    if(!htls_dtls_handshake_header_build(output,capacity,&header,&header_length))
    {
        return false;
    }
    if(body_length>0)
    {
        memcpy(output+header_length,body,body_length);
    }
    *written=header_length+body_length;
    return true;
}

bool htls_dtls_handshake_decode(const uint8_t *data,size_t length,htls_dtls_handshake_header_t *header,const uint8_t **body,size_t *body_length,size_t *consumed)
{
    if((data==NULL) || (header==NULL) || (body==NULL) || (body_length==NULL) || (consumed==NULL))
    {
        return false;
    }
    if(!htls_dtls_handshake_header_parse(data,length,header))
    {
        return false;
    }
    if((header->fragment_offset!=0) || (header->fragment_length!=header->length))
    {
        return false;
    }
    size_t total=HTLS_DTLS_HANDSHAKE_HEADER_LENGTH+header->length;
    if(length<total)
    {
        return false;
    }
    *body=data+HTLS_DTLS_HANDSHAKE_HEADER_LENGTH;
    *body_length=header->length;
    *consumed=total;
    return true;
}

bool htls_dtls13_record_header_parse(const uint8_t *data,size_t length,const uint8_t *connection_id,size_t connection_id_length,htls_dtls13_record_header_t *header)
{
    if((data==NULL) || (header==NULL) || (length<1))
    {
        return false;
    }
    uint8_t flags=data[0];
    if((flags&0xE0)!=0x20)
    {
        return false;
    }
    memset(header,0,sizeof(*header));
    header->epoch=(uint16_t)(flags&0x03);
    header->has_sequence16=((flags&0x08)!=0);
    header->has_length=((flags&0x04)!=0);
    size_t offset=1;
    if((flags&0x10)!=0)
    {
        if((connection_id==NULL) || (connection_id_length>HTLS_DTLS13_CID_MAX)
                || ((offset+connection_id_length)>length)
                || (memcmp(data+offset,connection_id,connection_id_length)!=0))
        {
            return false;
        }
        header->connection_id=connection_id;
        header->connection_id_length=connection_id_length;
        offset+=connection_id_length;
    }
    if(header->has_sequence16)
    {
        if((offset+2)>length)
        {
            return false;
        }
        header->sequence=htls_dtls_read_u16(data+offset);
        offset+=2;
    }
    else
    {
        if((offset+1)>length)
        {
            return false;
        }
        header->sequence=data[offset];
        offset+=1;
    }
    if(header->has_length)
    {
        if((offset+2)>length)
        {
            return false;
        }
        header->length=htls_dtls_read_u16(data+offset);
        offset+=2;
    }
    else
    {
        header->length=length-offset;
    }
    if((offset+header->length)>length)
    {
        return false;
    }
    header->header_length=offset;
    return true;
}

bool htls_dtls13_record_header_build(uint8_t *output,size_t capacity,uint16_t epoch,uint64_t sequence,const uint8_t *connection_id,size_t connection_id_length,size_t payload_length,bool include_length,size_t *written)
{
    if((output==NULL) || (written==NULL) || (connection_id_length>HTLS_DTLS13_CID_MAX)
            || ((connection_id==NULL) && (connection_id_length>0))
            || (include_length && (payload_length>0xFFFF)))
    {
        return false;
    }
    size_t offset=1+connection_id_length+2+(include_length?2:0);
    if(capacity<offset)
    {
        return false;
    }
    uint8_t flags=0x20;
    if(connection_id_length>0)
    {
        flags|=0x10;
    }
    flags|=0x08;
    if(include_length)
    {
        flags|=0x04;
    }
    flags|=(uint8_t)(epoch&0x03);
    output[0]=flags;
    size_t position=1;
    if(connection_id_length>0)
    {
        memcpy(output+position,connection_id,connection_id_length);
        position+=connection_id_length;
    }
    output[position]=(uint8_t)(sequence>>8);
    output[position+1]=(uint8_t)sequence;
    position+=2;
    if(include_length)
    {
        output[position]=(uint8_t)(payload_length>>8);
        output[position+1]=(uint8_t)payload_length;
        position+=2;
    }
    *written=position;
    return true;
}

struct htls_dtls_context
{
    htls_context_t *htls_dtls_tls;
    htls_dtls_config_t htls_dtls_config;
    struct
    {
        unsigned heap_allocated:1;
    } flags;
};

static size_t htls_dtls_flight_datagram_size(const htls_dtls_config_t *config)
{
    size_t size=config->max_datagram_size;
    if(size<256)
    {
        size=256;
    }
    if(size>HTLS_DTLS_FLIGHT_DATAGRAM_SIZE)
    {
        size=HTLS_DTLS_FLIGHT_DATAGRAM_SIZE;
    }
    return size;
}

static size_t htls_dtls_pending_message_capacity(const htls_dtls_config_t *config)
{
    size_t handshake_size=(config->tls.max_handshake_size==0)?HTLS_MAX_HANDSHAKE:config->tls.max_handshake_size;
    return handshake_size+16;
}

static size_t htls_dtls_extra_size(const htls_dtls_config_t *config)
{
    size_t alignment=sizeof(uint64_t);
    size_t size=(sizeof(htls_dtls_state_t)+alignment-1)&(~(alignment-1));
    size+=htls_dtls_flight_datagram_size(config)*HTLS_DTLS_FLIGHT_MAX_DATAGRAMS;
    size+=htls_dtls_pending_message_capacity(config);
    return size;
}

size_t htls_dtls_context_size(void)
{
    return sizeof(htls_dtls_context_t);
}

size_t htls_dtls_context_buffer_size(const htls_dtls_config_t *config)
{
    if(config==NULL)
    {
        return 0;
    }
    size_t tls_size=htls_context_buffer_size(&config->tls);
    if(tls_size==0)
    {
        return 0;
    }
    size_t alignment=sizeof(uint64_t);
    size_t offset=(sizeof(htls_dtls_context_t)+alignment-1)&(~(alignment-1));
    offset+=tls_size;
    offset=(offset+alignment-1)&(~(alignment-1));
    return offset+htls_dtls_extra_size(config);
}

htls_dtls_context_t *htls_dtls_context_init(void *buffer,size_t buffer_size,const htls_dtls_config_t *config)
{
    if((buffer==NULL) || (config==NULL) || !htls_dtls_config_check(config))
    {
        return NULL;
    }
    size_t alignment=sizeof(uint64_t);
    if(((uintptr_t)buffer)%alignment!=0)
    {
        return NULL;
    }
    size_t offset=(sizeof(htls_dtls_context_t)+alignment-1)&(~(alignment-1));
    size_t tls_size=htls_context_buffer_size(&config->tls);
    if((tls_size==0) || (buffer_size<(offset+tls_size)))
    {
        return NULL;
    }
    htls_dtls_context_t *context=(htls_dtls_context_t *)buffer;
    /*
     * 不同运行时/分配器不保证调用方缓冲区为零，统一清零以避免依赖未初始化内存。
     */
    memset(buffer,0,buffer_size);
    memset(context,0,sizeof(*context));
    context->htls_dtls_config=*config;
    uint8_t *tls_buffer=(uint8_t *)buffer+offset;
    offset=htls_dtls_context_buffer_size(config)-htls_dtls_extra_size(config);
    if(buffer_size<offset+htls_dtls_extra_size(config))
    {
        memset(context,0,sizeof(*context));
        return NULL;
    }
    htls_dtls_state_t *state=(htls_dtls_state_t *)((uint8_t *)buffer+offset);
    memset(state,0,sizeof(*state));
    state->flight_capacity=htls_dtls_flight_datagram_size(config)*HTLS_DTLS_FLIGHT_MAX_DATAGRAMS;
    state->flight_data=(uint8_t *)state+((sizeof(htls_dtls_state_t)+alignment-1)&(~(alignment-1)));
    state->flight_inline=state->flight_data;
    state->flight_inline_capacity=state->flight_capacity;
    state->flight_extra=NULL;
    state->handshake_tx_buffer=state->flight_data+state->flight_capacity;
    state->handshake_tx_capacity=htls_dtls_pending_message_capacity(config);
    state->dtls13_local_cid_length=config->connection_id_length;
    if((config->connection_id!=NULL) && (config->connection_id_length>0))
    {
        memcpy(state->dtls13_local_cid,config->connection_id,config->connection_id_length);
    }
    state->dtls13_peer_cid_length=0;
    state->dtls13_spare_cid_length=0;
    state->dtls13_read_epoch=0;
    state->dtls13_write_epoch=0;
    context->htls_dtls_tls=htls_context_init(tls_buffer,tls_size,&config->tls);
    if(context->htls_dtls_tls==NULL)
    {
        memset(context,0,sizeof(*context));
        return NULL;
    }
    context->htls_dtls_tls->flags.dtls=true;
    context->htls_dtls_tls->flags.dtls13=(config->dtls_version==HTLS_DTLS_VERSION_1_3);
    context->htls_dtls_tls->dtls_epoch=0;
    context->htls_dtls_tls->dtls_read_sequence=0;
    context->htls_dtls_tls->dtls_write_sequence=0;
    context->htls_dtls_tls->dtls_read_message_seq=0;
    context->htls_dtls_tls->dtls_write_message_seq=0;
    context->htls_dtls_tls->dtls_state=state;
    context->htls_dtls_tls->dtls_max_datagram_size=config->max_datagram_size;
    context->htls_dtls_tls->dtls_anti_replay_window=config->anti_replay_window;
    context->htls_dtls_tls->dtls_retransmit_timeout_ms=config->retransmit_timeout_ms;
    context->htls_dtls_tls->dtls_max_retransmit=config->max_retransmit;
    context->htls_dtls_tls->dtls_cookie_secret=config->cookie_secret;
    context->htls_dtls_tls->dtls_cookie_secret_length=config->cookie_secret_length;
    context->htls_dtls_tls->srtp_policy=config->srtp_policy;
    context->htls_dtls_tls->srtp_profile_count=config->srtp_profile_count;
    if(config->srtp_profile_count>0)
    {
        memcpy(context->htls_dtls_tls->srtp_profiles,config->srtp_profiles,
               config->srtp_profile_count*sizeof(config->srtp_profiles[0]));
    }
    context->htls_dtls_tls->srtp_mki_length=config->srtp_mki_length;
    if(config->srtp_mki_length>0)
    {
        memcpy(context->htls_dtls_tls->srtp_mki,config->srtp_mki,config->srtp_mki_length);
    }
    state->rto_ms=config->retransmit_timeout_ms;
    return context;
}

htls_dtls_context_t *htls_dtls_context_create(const htls_dtls_config_t *config)
{
    size_t buffer_size=htls_dtls_context_buffer_size(config);
    if(buffer_size==0)
    {
        return NULL;
    }
    void *buffer=hmalloc(buffer_size);
    if(buffer==NULL)
    {
        return NULL;
    }
    htls_dtls_context_t *context=htls_dtls_context_init(buffer,buffer_size,config);
    if(context==NULL)
    {
        hfree(buffer);
        return NULL;
    }
    context->flags.heap_allocated=true;
    return context;
}

static void h_htls_dtls_context_deinit(htls_dtls_context_t *context)
{
    if(context==NULL)
    {
        return;
    }
    if(context->htls_dtls_tls!=NULL)
    {
        htls_dtls13_clear_old_read_keys(context->htls_dtls_tls);
        if((context->htls_dtls_tls->dtls_state!=NULL)
                && (context->htls_dtls_tls->dtls_state->flight_extra!=NULL))
        {
            hfree(context->htls_dtls_tls->dtls_state->flight_extra);
            context->htls_dtls_tls->dtls_state->flight_extra=NULL;
            context->htls_dtls_tls->dtls_state->flight_data=context->htls_dtls_tls->dtls_state->flight_inline;
            context->htls_dtls_tls->dtls_state->flight_capacity=context->htls_dtls_tls->dtls_state->flight_inline_capacity;
        }
        h_htls_context_deinit(context->htls_dtls_tls);
        context->htls_dtls_tls=NULL;
    }
    context->htls_dtls_config.tls.lock_callback=NULL;
    context->htls_dtls_config.tls.unlock_callback=NULL;
    context->htls_dtls_config.tls.lock_usr=NULL;
}

static void h_htls_dtls_set_nonblocking(htls_dtls_context_t *context,bool nonblocking)
{
    if((context==NULL) || (context->htls_dtls_tls==NULL))
    {
        return;
    }
    h_htls_set_nonblocking(context->htls_dtls_tls,nonblocking);
}

static bool h_htls_dtls_is_nonblocking(const htls_dtls_context_t *context)
{
    return (context!=NULL)&&h_htls_is_nonblocking(context->htls_dtls_tls);
}

static htls_result_t h_htls_dtls_connect(htls_dtls_context_t *context)
{
    if((context==NULL) || (context->htls_dtls_tls==NULL))
    {
        return HTLS_ERROR;
    }
    return h_htls_connect(context->htls_dtls_tls);
}

static htls_result_t h_htls_dtls_check_timers(htls_dtls_context_t *context)
{
    if((context==NULL) || (context->htls_dtls_tls==NULL))
    {
        return HTLS_ERROR;
    }
    return htls_internal_dtls_check_timers(context->htls_dtls_tls);
}

static htls_result_t h_htls_dtls_read(htls_dtls_context_t *context,uint8_t *buffer,size_t length,size_t *read_length)
{
    if((context==NULL) || (context->htls_dtls_tls==NULL))
    {
        return HTLS_ERROR;
    }
    return h_htls_read(context->htls_dtls_tls,buffer,length,read_length);
}

static htls_result_t h_htls_dtls_write(htls_dtls_context_t *context,const uint8_t *buffer,size_t length,size_t *written_length)
{
    if((context==NULL) || (context->htls_dtls_tls==NULL))
    {
        return HTLS_ERROR;
    }
    return h_htls_write(context->htls_dtls_tls,buffer,length,written_length);
}

static htls_result_t h_htls_dtls_shutdown(htls_dtls_context_t *context)
{
    if((context==NULL) || (context->htls_dtls_tls==NULL))
    {
        return HTLS_ERROR;
    }
    return h_htls_shutdown(context->htls_dtls_tls);
}

static uint16_t h_htls_dtls_get_version(const htls_dtls_context_t *context)
{
    if((context==NULL) || (context->htls_dtls_tls==NULL))
    {
        return 0;
    }
    return h_htls_get_version(context->htls_dtls_tls);
}

static bool h_htls_dtls_is_connected(const htls_dtls_context_t *context)
{
    if((context==NULL) || (context->htls_dtls_tls==NULL))
    {
        return false;
    }
    return context->htls_dtls_tls->htls_tls_state==HTLS_STATE_CONNECTED;
}

static htls_context_t *h_htls_dtls_get_tls_context(htls_dtls_context_t *context)
{
    if(context==NULL)
    {
        return NULL;
    }
    return context->htls_dtls_tls;
}

static htls_result_t h_htls_dtls13_request_connection_id(htls_dtls_context_t *context,uint8_t num_cids)
{
    if((context==NULL) || (context->htls_dtls_tls==NULL) || !context->htls_dtls_tls->flags.dtls13
            || (context->htls_dtls_tls->dtls_state==NULL) || (context->htls_dtls_tls->htls_tls_state!=HTLS_STATE_CONNECTED))
    {
        return HTLS_ERROR;
    }
    uint8_t body=num_cids;
    return htls_send_post_handshake(context->htls_dtls_tls,HTLS_HANDSHAKE_REQUEST_CONNECTION_ID,&body,1);
}

static bool h_htls_dtls13_get_peer_connection_id(const htls_dtls_context_t *context,const uint8_t **connection_id,size_t *connection_id_length)
{
    if((context==NULL) || (context->htls_dtls_tls==NULL) || (context->htls_dtls_tls->dtls_state==NULL)
            || (connection_id==NULL) || (connection_id_length==NULL))
    {
        return false;
    }
    *connection_id=context->htls_dtls_tls->dtls_state->dtls13_peer_cid;
    *connection_id_length=context->htls_dtls_tls->dtls_state->dtls13_peer_cid_length;
    return true;
}

static uint16_t h_htls_dtls_get_srtp_profile(const htls_dtls_context_t *context)
{
    if((context==NULL) || (context->htls_dtls_tls==NULL) || !context->htls_dtls_tls->flags.srtp_negotiated)
    {
        return 0;
    }
    return context->htls_dtls_tls->srtp_selected_profile;
}

static bool h_htls_dtls_get_srtp_mki(const htls_dtls_context_t *context,const uint8_t **mki,size_t *mki_length)
{
    if((context==NULL) || (context->htls_dtls_tls==NULL) || (mki==NULL) || (mki_length==NULL)
            || !context->htls_dtls_tls->flags.srtp_negotiated)
    {
        return false;
    }
    *mki=(context->htls_dtls_tls->srtp_negotiated_mki_length>0)?context->htls_dtls_tls->srtp_negotiated_mki:NULL;
    *mki_length=context->htls_dtls_tls->srtp_negotiated_mki_length;
    return true;
}

size_t htls_dtls_srtp_keying_material_length(uint16_t profile)
{
    return htls_srtp_profile_key_material_length(profile);
}

static bool h_htls_dtls_export_srtp_keying_material(const htls_dtls_context_t *context,uint8_t *output,size_t output_length)
{
    if((context==NULL) || (context->htls_dtls_tls==NULL) || (output==NULL)
            || (context->htls_dtls_tls->htls_tls_state!=HTLS_STATE_CONNECTED)
            || !context->htls_dtls_tls->flags.srtp_negotiated)
    {
        return false;
    }
    uint16_t profile=context->htls_dtls_tls->srtp_selected_profile;
    size_t expected=htls_srtp_profile_key_material_length(profile);
    if((expected==0) || (output_length!=expected))
    {
        return false;
    }
    if(context->htls_dtls_tls->flags.tls13)
    {
        return h_htls_export_keying_material(context->htls_dtls_tls,"EXTRACTOR-dtls_srtp",NULL,0,output,output_length);
    }
    return htls_prf(context->htls_dtls_tls->prf_hash,context->htls_dtls_tls->master_secret,
                    sizeof(context->htls_dtls_tls->master_secret),"EXTRACTOR-dtls_srtp",
                    context->htls_dtls_tls->client_random,sizeof(context->htls_dtls_tls->client_random),
                    context->htls_dtls_tls->server_random,sizeof(context->htls_dtls_tls->server_random),
                    output,output_length);
}


static int h_dtls_lock(const htls_dtls_context_t *context)
{
    if(context==NULL)
    {
        return 0;
    }
    return htls_lock_acquire(context->htls_dtls_config.tls.lock_callback,context->htls_dtls_config.tls.unlock_callback,context->htls_dtls_config.tls.lock_usr);
}

static void h_dtls_unlock(int lock_token,const htls_dtls_context_t *context)
{
    if(context==NULL)
    {
        return;
    }
    if(lock_token!=0)
    {
        htls_lock_release(lock_token,context->htls_dtls_config.tls.unlock_callback,context->htls_dtls_config.tls.lock_usr);
    }
#if HTLS_ENABLE_OPS_HOOKS
    if(context->htls_dtls_tls!=NULL)
    {
        htls_ops_flush(context->htls_dtls_tls);
    }
#endif
}
void htls_dtls_set_nonblocking(htls_dtls_context_t *context,bool nonblocking)
{
    int lock_token=h_dtls_lock(context);
    h_htls_dtls_set_nonblocking(context,nonblocking);
    h_dtls_unlock(lock_token,context);
}
bool htls_dtls_is_nonblocking(const htls_dtls_context_t *context)
{
    int lock_token=h_dtls_lock(context);
    bool result=h_htls_dtls_is_nonblocking(context);
    h_dtls_unlock(lock_token,context);
    return result;
}
htls_result_t htls_dtls_connect(htls_dtls_context_t *context)
{
    int lock_token=h_dtls_lock(context);
    htls_result_t result=h_htls_dtls_connect(context);
    h_dtls_unlock(lock_token,context);
    return result;
}
htls_result_t htls_dtls_check_timers(htls_dtls_context_t *context)
{
    int lock_token=h_dtls_lock(context);
    htls_result_t result=h_htls_dtls_check_timers(context);
    h_dtls_unlock(lock_token,context);
    return result;
}
htls_result_t htls_dtls_read(htls_dtls_context_t *context,uint8_t *buffer,size_t length,size_t *read_length)
{
    int lock_token=h_dtls_lock(context);
    htls_result_t result=h_htls_dtls_read(context,buffer,length,read_length);
    h_dtls_unlock(lock_token,context);
    return result;
}
htls_result_t htls_dtls_write(htls_dtls_context_t *context,const uint8_t *buffer,size_t length,size_t *written_length)
{
    int lock_token=h_dtls_lock(context);
    htls_result_t result=h_htls_dtls_write(context,buffer,length,written_length);
    h_dtls_unlock(lock_token,context);
    return result;
}
htls_result_t htls_dtls_shutdown(htls_dtls_context_t *context)
{
    int lock_token=h_dtls_lock(context);
    htls_result_t result=h_htls_dtls_shutdown(context);
    h_dtls_unlock(lock_token,context);
    return result;
}
uint16_t htls_dtls_get_version(const htls_dtls_context_t *context)
{
    int lock_token=h_dtls_lock(context);
    uint16_t result=h_htls_dtls_get_version(context);
    h_dtls_unlock(lock_token,context);
    return result;
}
bool htls_dtls_is_connected(const htls_dtls_context_t *context)
{
    int lock_token=h_dtls_lock(context);
    bool result=h_htls_dtls_is_connected(context);
    h_dtls_unlock(lock_token,context);
    return result;
}
hhsm_error_t htls_dtls_get_hsm_error(const htls_dtls_context_t *context)
{
    int lock_token=h_dtls_lock(context);
    hhsm_error_t result=((context!=NULL) && (context->htls_dtls_tls!=NULL))
                        ?context->htls_dtls_tls->hsm_error
                        :HHSM_ERR_INVALID_ARGUMENT;
    h_dtls_unlock(lock_token,context);
    return result;
}
htls_context_t *htls_dtls_get_tls_context(htls_dtls_context_t *context)
{
    int lock_token=h_dtls_lock(context);
    htls_context_t *result=h_htls_dtls_get_tls_context(context);
    h_dtls_unlock(lock_token,context);
    return result;
}
htls_result_t htls_dtls13_request_connection_id(htls_dtls_context_t *context,uint8_t num_cids)
{
    int lock_token=h_dtls_lock(context);
    htls_result_t result=h_htls_dtls13_request_connection_id(context,num_cids);
    h_dtls_unlock(lock_token,context);
    return result;
}
bool htls_dtls13_get_peer_connection_id(const htls_dtls_context_t *context,const uint8_t **connection_id,size_t *connection_id_length)
{
    int lock_token=h_dtls_lock(context);
    bool result=h_htls_dtls13_get_peer_connection_id(context,connection_id,connection_id_length);
    h_dtls_unlock(lock_token,context);
    return result;
}
uint16_t htls_dtls_get_srtp_profile(const htls_dtls_context_t *context)
{
    int lock_token=h_dtls_lock(context);
    uint16_t result=h_htls_dtls_get_srtp_profile(context);
    h_dtls_unlock(lock_token,context);
    return result;
}
bool htls_dtls_get_srtp_mki(const htls_dtls_context_t *context,const uint8_t **mki,size_t *mki_length)
{
    int lock_token=h_dtls_lock(context);
    bool result=h_htls_dtls_get_srtp_mki(context,mki,mki_length);
    h_dtls_unlock(lock_token,context);
    return result;
}
bool htls_dtls_export_srtp_keying_material(const htls_dtls_context_t *context,uint8_t *output,size_t output_length)
{
    int lock_token=h_dtls_lock(context);
    bool result=h_htls_dtls_export_srtp_keying_material(context,output,output_length);
    h_dtls_unlock(lock_token,context);
    return result;
}
void htls_dtls_context_deinit(htls_dtls_context_t *context)
{
    if(context==NULL)
    {
        return;
    }
    htls_lock_callback_t lock_callback=context->htls_dtls_config.tls.lock_callback;
    htls_unlock_callback_t unlock_callback=context->htls_dtls_config.tls.unlock_callback;
    void *lock_usr=context->htls_dtls_config.tls.lock_usr;
    int lock_token=htls_lock_acquire(lock_callback,unlock_callback,lock_usr);
#if HTLS_ENABLE_OPS_HOOKS
    const htls_ops_hooks_t *ops_hooks=NULL;
    htls_ops_event_t ops_event;
    htls_ops_capture_destroy(context->htls_dtls_tls,&ops_hooks,&ops_event);
#endif
    h_htls_dtls_context_deinit(context);
    htls_lock_release(lock_token,unlock_callback,lock_usr);
#if HTLS_ENABLE_OPS_HOOKS
    htls_ops_dispatch_destroy(ops_hooks,&ops_event);
#endif
}

void htls_dtls_context_free(htls_dtls_context_t *context)
{
    if(context==NULL)
    {
        return;
    }
    htls_lock_callback_t lock_callback=context->htls_dtls_config.tls.lock_callback;
    htls_unlock_callback_t unlock_callback=context->htls_dtls_config.tls.unlock_callback;
    void *lock_usr=context->htls_dtls_config.tls.lock_usr;
    int lock_token=htls_lock_acquire(lock_callback,unlock_callback,lock_usr);
    bool heap_allocated=context->flags.heap_allocated;
#if HTLS_ENABLE_OPS_HOOKS
    const htls_ops_hooks_t *ops_hooks=NULL;
    htls_ops_event_t ops_event;
    htls_ops_capture_destroy(context->htls_dtls_tls,&ops_hooks,&ops_event);
#endif
#if HTLS_ENABLE_OPS_HOOKS
    h_htls_dtls_context_deinit(context);
    htls_lock_release(lock_token,unlock_callback,lock_usr);
    htls_ops_dispatch_destroy(ops_hooks,&ops_event);
    if(heap_allocated)
    {
        hfree(context);
    }
#else
    h_htls_dtls_context_deinit(context);
    if(heap_allocated)
    {
        hfree(context);
    }
    htls_lock_release(lock_token,unlock_callback,lock_usr);
#endif
}
