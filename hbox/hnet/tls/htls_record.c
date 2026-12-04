/***************************************************************
 * Name:      htls_record.c
 * Purpose:   实现htls记录层
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-04
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
/* 本文件由htls.c包含,不单独编译。 */
#include "htls_internal.h"

static bool htls_tx_reserve(htls_context_t *context,size_t length)
{
    return (context->tx_length+length) <= context->tx_capacity;
}

static void htls_record_sequence_bytes(uint64_t sequence,uint8_t output[8])
{
    for(size_t i=0; i<8; i++)
    {
        output[7-i]=(uint8_t)(sequence>>(i*8));
    }
}

static void htls_record_aad(uint64_t sequence,uint8_t type,uint16_t version,size_t length,uint8_t output[13])
{
    htls_record_sequence_bytes(sequence,output);
    output[8]=type;
    output[9]=(uint8_t)(version>>8);
    output[10]=(uint8_t)version;
    output[11]=(uint8_t)(length>>8);
    output[12]=(uint8_t)length;
}

static bool htls_cbc_padding_check(const uint8_t *plain,size_t cipher_length,size_t *padding_total)
{
    if((plain==NULL) || (cipher_length==0) || (padding_total==NULL))
    {
        return false;
    }
    uint8_t padding_length=plain[cipher_length-1];
    size_t total=(size_t)padding_length+1;
    uint8_t padding_difference=0;
    for(size_t i=0; i<256; i++)
    {
        size_t index=(i<cipher_length)?(cipher_length-1-i):0;
        uint8_t in_range=(i<total)?0xFF:0x00;
        uint8_t valid=(i<cipher_length)?0xFF:0x00;
        padding_difference|=(uint8_t)((plain[index]^padding_length)&in_range&valid);
    }
    if((padding_difference!=0) || (total>cipher_length))
    {
        return false;
    }
    *padding_total=total;
    return true;
}

static bool htls_record_protect_cbc(htls_context_t *context,uint8_t type,const uint8_t *fragment,size_t fragment_length,uint8_t *output,size_t output_capacity,size_t *output_length)
{
    if(context->encrypt_then_mac)
    {
        size_t content_length=fragment_length;
        size_t padding_length=(16-((content_length+1)%16))%16;
        size_t padded_length=content_length+1+padding_length;
        size_t total_length=16+padded_length+context->mac_key_length;
        if(total_length > output_capacity)
        {
            return false;
        }
        uint8_t *plain=output+16;
        memcpy(plain,fragment,fragment_length);
        for(size_t i=0; i<=padding_length; i++)
        {
            plain[content_length+i]=(uint8_t)padding_length;
        }
        htls_random(context,context->iv_buffer,sizeof(context->iv_buffer));
        memcpy(output,context->iv_buffer,sizeof(context->iv_buffer));
        haes_cbc_encrypt(plain,plain,padded_length,&context->protection.cbc.write_aes,context->iv_buffer,true);
        if(!htls_mac_compute(context,context->protection.cbc.write_mac,context->mac_key_length,context->write_sequence,type,context->max_version,output,16+padded_length,output+16+padded_length))
        {
            return false;
        }
        *output_length=total_length;
        context->write_sequence++;
        return true;
    }

    size_t content_length=fragment_length+context->mac_key_length;
    size_t padding_length=(16-((content_length+1)%16))%16;
    size_t padded_length=content_length+1+padding_length;
    if((16+padded_length) > output_capacity)
    {
        return false;
    }
    uint8_t *plain=output+16;
    memcpy(plain,fragment,fragment_length);
    if(!htls_mac_compute(context,context->protection.cbc.write_mac,context->mac_key_length,context->write_sequence,type,context->max_version,fragment,fragment_length,plain+fragment_length))
    {
        return false;
    }
    for(size_t i=0; i<=padding_length; i++)
    {
        plain[content_length+i]=(uint8_t)padding_length;
    }
    htls_random(context,context->iv_buffer,sizeof(context->iv_buffer));
    memcpy(output,context->iv_buffer,sizeof(context->iv_buffer));
    haes_cbc_encrypt(plain,plain,padded_length,&context->protection.cbc.write_aes,context->iv_buffer,true);
    *output_length=16+padded_length;
    context->write_sequence++;
    return true;
}

static bool htls_record_protect_gcm(htls_context_t *context,uint8_t type,const uint8_t *fragment,size_t fragment_length,uint8_t *output,size_t output_capacity,size_t *output_length)
{
    if((8+fragment_length+context->tag_length) > output_capacity)
    {
        return false;
    }
    uint8_t explicit_nonce[8];
    htls_record_sequence_bytes(context->write_sequence,explicit_nonce);
    memcpy(output,explicit_nonce,sizeof(explicit_nonce));
    uint8_t nonce[12];
    memcpy(nonce,context->write_iv,4);
    memcpy(nonce+4,explicit_nonce,sizeof(explicit_nonce));
    uint8_t aad[13];
    htls_record_aad(context->write_sequence,type,context->max_version,fragment_length,aad);
    uint8_t *ciphertext=output+8;
    uint8_t *tag=ciphertext+fragment_length;
    if(!haes_gcm_encrypt(&context->protection.gcm.write,nonce,sizeof(nonce),aad,sizeof(aad),fragment,fragment_length,ciphertext,tag))
    {
        return false;
    }
    *output_length=8+fragment_length+context->tag_length;
    context->write_sequence++;
    return true;
}

static bool htls_record_protect_chacha20_poly1305(htls_context_t *context,uint8_t type,const uint8_t *fragment,size_t fragment_length,uint8_t *output,size_t output_capacity,size_t *output_length)
{
    if((fragment_length+context->tag_length) > output_capacity)
    {
        return false;
    }
    uint8_t nonce[12];
    memcpy(nonce,context->write_iv,sizeof(nonce));
    uint8_t sequence[8];
    htls_record_sequence_bytes(context->write_sequence,sequence);
    for(size_t i=0; i<sizeof(sequence); i++)
    {
        nonce[4+i]^=sequence[i];
    }
    uint8_t aad[13];
    htls_record_aad(context->write_sequence,type,context->max_version,fragment_length,aad);
    if(!hchacha20_poly1305_encrypt(context->write_enc_key,nonce,aad,sizeof(aad),fragment,fragment_length,output,output+fragment_length))
    {
        return false;
    }
    *output_length=fragment_length+context->tag_length;
    context->write_sequence++;
    return true;
}

static bool htls_record_protect(htls_context_t *context,uint8_t type,const uint8_t *fragment,size_t fragment_length,uint8_t *output,size_t output_capacity,size_t *output_length)
{
    if(!context->write_encrypted)
    {
        if(fragment_length > output_capacity)
        {
            return false;
        }
        if(fragment_length > 0)
        {
            memcpy(output,fragment,fragment_length);
        }
        *output_length=fragment_length;
        return true;
    }
    if(context->suite_info==NULL)
    {
        return false;
    }
    switch(context->suite_info->protection)
    {
    case HTLS_PROTECTION_CBC:
        return htls_record_protect_cbc(context,type,fragment,fragment_length,output,output_capacity,output_length);
    case HTLS_PROTECTION_GCM:
        return htls_record_protect_gcm(context,type,fragment,fragment_length,output,output_capacity,output_length);
    case HTLS_PROTECTION_CHACHA20_POLY1305:
        return htls_record_protect_chacha20_poly1305(context,type,fragment,fragment_length,output,output_capacity,output_length);
    default:
        break;
    }
    return false;
}

static bool htls_record_unprotect_cbc(htls_context_t *context,uint8_t type,uint16_t version,const uint8_t *payload,size_t payload_length,const uint8_t **fragment,size_t *fragment_length)
{
    if(context->encrypt_then_mac)
    {
        if(payload_length < (16+context->mac_key_length))
        {
            htls_set_error(context,HTLS_ERROR_DECRYPT);
            return false;
        }
        size_t cipher_length=payload_length-16-context->mac_key_length;
        if((cipher_length==0) || ((cipher_length%16)!=0))
        {
            htls_set_error(context,HTLS_ERROR_DECRYPT);
            return false;
        }
        uint8_t iv[16];
        memcpy(iv,payload,sizeof(iv));
        const uint8_t *received_mac=payload+16+cipher_length;
        uint8_t mac[HTLS_MAX_HASH_LENGTH];
        if(!htls_mac_compute(context,context->protection.cbc.read_mac,context->mac_key_length,context->read_sequence,type,version,payload,16+cipher_length,mac))
        {
            htls_set_error(context,HTLS_ERROR_DECRYPT);
            return false;
        }
        if(!htls_secure_equal(mac,received_mac,context->mac_key_length))
        {
            htls_set_error(context,HTLS_ERROR_DECRYPT);
            return false;
        }
        uint8_t *plain=(uint8_t *)(payload+16);
        haes_cbc_encrypt(plain,plain,cipher_length,&context->protection.cbc.read_aes,iv,false);
        size_t padding_total=0;
        if(!htls_cbc_padding_check(plain,cipher_length,&padding_total))
        {
            htls_set_error(context,HTLS_ERROR_DECRYPT);
            return false;
        }
        size_t data_length=cipher_length-padding_total;
        context->read_sequence++;
        if((type==HTLS_CONTENT_APPLICATION_DATA) && (context->state==HTLS_STATE_CONNECTED))
        {
            if(data_length>context->handshake_capacity)
            {
                htls_set_error(context,HTLS_ERROR_DECRYPT);
                return false;
            }
            memcpy(context->handshake_buffer,plain,data_length);
            *fragment=context->handshake_buffer;
        }
        else
        {
            *fragment=plain;
        }
        *fragment_length=data_length;
        return true;
    }
    if((payload_length < 16) || (((payload_length-16)%16)!=0) || (payload_length==16))
    {
        htls_set_error(context,HTLS_ERROR_DECRYPT);
        return false;
    }
    uint8_t iv[16];
    memcpy(iv,payload,sizeof(iv));
    size_t cipher_length=payload_length-16;
    uint8_t *plain=(uint8_t *)(payload+16);
    haes_cbc_encrypt(plain,plain,cipher_length,&context->protection.cbc.read_aes,iv,false);
    size_t padding_total=0;
    if(!htls_cbc_padding_check(plain,cipher_length,&padding_total))
    {
        htls_set_error(context,HTLS_ERROR_DECRYPT);
        return false;
    }
    size_t content_length=cipher_length-padding_total;
    if(content_length < context->mac_key_length)
    {
        htls_set_error(context,HTLS_ERROR_DECRYPT);
        return false;
    }
    size_t data_length=content_length-context->mac_key_length;
    uint8_t mac[HTLS_MAX_HASH_LENGTH];
    if(!htls_mac_compute(context,context->protection.cbc.read_mac,context->mac_key_length,context->read_sequence,type,version,plain,data_length,mac))
    {
        htls_set_error(context,HTLS_ERROR_DECRYPT);
        return false;
    }
    if(!htls_secure_equal(mac,plain+data_length,context->mac_key_length))
    {
        htls_set_error(context,HTLS_ERROR_DECRYPT);
        return false;
    }
    context->read_sequence++;
    if((type==HTLS_CONTENT_APPLICATION_DATA) && (context->state==HTLS_STATE_CONNECTED))
    {
        if(data_length>context->handshake_capacity)
        {
            htls_set_error(context,HTLS_ERROR_DECRYPT);
            return false;
        }
        memcpy(context->handshake_buffer,plain,data_length);
        *fragment=context->handshake_buffer;
    }
    else
    {
        *fragment=plain;
    }
    *fragment_length=data_length;
    return true;
}

static bool htls_record_unprotect_gcm(htls_context_t *context,uint8_t type,uint16_t version,const uint8_t *payload,size_t payload_length,const uint8_t **fragment,size_t *fragment_length)
{
    if(payload_length < (8+(size_t)context->tag_length))
    {
        htls_set_error(context,HTLS_ERROR_DECRYPT);
        return false;
    }
    const uint8_t *explicit_nonce=payload;
    size_t cipher_length=payload_length-8-context->tag_length;
    const uint8_t *tag=payload+8+cipher_length;
    uint8_t nonce[12];
    memcpy(nonce,context->read_iv,4);
    memcpy(nonce+4,explicit_nonce,8);
    uint8_t aad[13];
    htls_record_aad(context->read_sequence,type,version,cipher_length,aad);
    uint8_t *plain=(uint8_t *)(payload+8);
    if(!haes_gcm_decrypt(&context->protection.gcm.read,nonce,sizeof(nonce),aad,sizeof(aad),payload+8,cipher_length,tag,plain))
    {
        htls_set_error(context,HTLS_ERROR_DECRYPT);
        return false;
    }
    context->read_sequence++;
    if((type==HTLS_CONTENT_APPLICATION_DATA) && (context->state==HTLS_STATE_CONNECTED))
    {
        if(cipher_length>context->handshake_capacity)
        {
            htls_set_error(context,HTLS_ERROR_DECRYPT);
            return false;
        }
        memcpy(context->handshake_buffer,plain,cipher_length);
        *fragment=context->handshake_buffer;
    }
    else
    {
        *fragment=plain;
    }
    *fragment_length=cipher_length;
    return true;
}

static bool htls_record_unprotect_chacha20_poly1305(htls_context_t *context,uint8_t type,uint16_t version,const uint8_t *payload,size_t payload_length,const uint8_t **fragment,size_t *fragment_length)
{
    if(payload_length < (size_t)context->tag_length)
    {
        htls_set_error(context,HTLS_ERROR_DECRYPT);
        return false;
    }
    size_t cipher_length=payload_length-context->tag_length;
    const uint8_t *tag=payload+cipher_length;
    uint8_t nonce[12];
    memcpy(nonce,context->read_iv,sizeof(nonce));
    uint8_t sequence[8];
    htls_record_sequence_bytes(context->read_sequence,sequence);
    for(size_t i=0; i<sizeof(sequence); i++)
    {
        nonce[4+i]^=sequence[i];
    }
    uint8_t aad[13];
    htls_record_aad(context->read_sequence,type,version,cipher_length,aad);
    uint8_t *plain=(uint8_t *)payload;
    if(!hchacha20_poly1305_decrypt(context->read_enc_key,nonce,aad,sizeof(aad),payload,cipher_length,tag,plain))
    {
        htls_set_error(context,HTLS_ERROR_DECRYPT);
        return false;
    }
    context->read_sequence++;
    if((type==HTLS_CONTENT_APPLICATION_DATA) && (context->state==HTLS_STATE_CONNECTED))
    {
        if(cipher_length>context->handshake_capacity)
        {
            htls_set_error(context,HTLS_ERROR_DECRYPT);
            return false;
        }
        memcpy(context->handshake_buffer,plain,cipher_length);
        *fragment=context->handshake_buffer;
    }
    else
    {
        *fragment=plain;
    }
    *fragment_length=cipher_length;
    return true;
}

static bool htls_record_unprotect(htls_context_t *context,uint8_t type,uint16_t version,const uint8_t *payload,size_t payload_length,const uint8_t **fragment,size_t *fragment_length)
{
    if(!context->read_encrypted)
    {
        *fragment=payload;
        *fragment_length=payload_length;
        return true;
    }
    if(context->suite_info==NULL)
    {
        htls_set_error(context,HTLS_ERROR_DECRYPT);
        return false;
    }
    switch(context->suite_info->protection)
    {
    case HTLS_PROTECTION_CBC:
        return htls_record_unprotect_cbc(context,type,version,payload,payload_length,fragment,fragment_length);
    case HTLS_PROTECTION_GCM:
        return htls_record_unprotect_gcm(context,type,version,payload,payload_length,fragment,fragment_length);
    case HTLS_PROTECTION_CHACHA20_POLY1305:
        return htls_record_unprotect_chacha20_poly1305(context,type,version,payload,payload_length,fragment,fragment_length);
    default:
        break;
    }
    htls_set_error(context,HTLS_ERROR_DECRYPT);
    return false;
}

static size_t htls_tx_record_size(const htls_context_t *context)
{
    size_t size=context->max_record_size;
    if(context->peer_max_record_size < size)
    {
        size=context->peer_max_record_size;
    }
    if(size==0)
    {
        size=HTLS_MAX_PLAINTEXT;
    }
    return size;
}

static bool htls_record_append(htls_context_t *context,uint8_t type,const uint8_t *fragment,size_t fragment_length)
{
    if(fragment_length > htls_tx_record_size(context))
    {
        htls_set_error(context,HTLS_ERROR_RECORD_TOO_LARGE);
        return false;
    }
    size_t max_body=fragment_length+context->mac_key_length+64;
    if(!htls_tx_reserve(context,5+max_body))
    {
        return false;
    }
    uint8_t *record=context->tx_buffer+context->tx_length;
    size_t body_length=0;
    if(!htls_record_protect(context,type,fragment,fragment_length,record+5,context->tx_capacity-context->tx_length-5,&body_length))
    {
        return false;
    }
    record[0]=type;
    record[1]=0x03;
    record[2]=0x03;
    record[3]=(uint8_t)(body_length>>8);
    record[4]=(uint8_t)body_length;
    context->tx_length+=5+body_length;
    return true;
}

static htls_result_t htls_flush(htls_context_t *context)
{
    while(context->tx_offset < context->tx_length)
    {
        size_t remaining=context->tx_length-context->tx_offset;
        int written=context->config.write_callback(context,context->tx_buffer+context->tx_offset,remaining);
        if(written < 0)
        {
            htls_set_error(context,HTLS_ERROR_IO);
            context->state=HTLS_STATE_ERROR;
            return HTLS_ERROR;
        }
        if(written == 0)
        {
            return HTLS_WANT_WRITE;
        }
        if((size_t)written > remaining)
        {
            written=(int)remaining;
        }
        context->tx_offset+=(size_t)written;
    }
    context->tx_length=0;
    context->tx_offset=0;
    return HTLS_OK;
}

static htls_result_t htls_send_handshake(htls_context_t *context,uint8_t type,const uint8_t *body,size_t body_length)
{
    uint8_t *message=context->message_buffer;
    if(body_length+4 > context->message_capacity)
    {
        return HTLS_ERROR;
    }
    if((body!=NULL) && (body_length>0) && (body!=(message+4)))
    {
        memmove(message+4,body,body_length);
    }
    message[0]=type;
    message[1]=(uint8_t)(body_length>>16);
    message[2]=(uint8_t)(body_length>>8);
    message[3]=(uint8_t)body_length;
    size_t total=body_length+4;
    if(!htls_transcript_update(context,message,total))
    {
        htls_set_error(context,HTLS_ERROR_INTERNAL);
        return HTLS_ERROR;
    }
    size_t offset=0;
    while(offset < total)
    {
        size_t chunk=total-offset;
        size_t tx_record_size=htls_tx_record_size(context);
        if(chunk > tx_record_size)
        {
            chunk=tx_record_size;
        }
        if(!htls_record_append(context,HTLS_CONTENT_HANDSHAKE,message+offset,chunk))
        {
            htls_set_error(context,HTLS_ERROR_INTERNAL);
            return HTLS_ERROR;
        }
        offset+=chunk;
    }
    return htls_flush(context);
}

static htls_result_t htls_send_change_cipher_spec(htls_context_t *context)
{
    uint8_t value=1;
    if(!htls_record_append(context,HTLS_CONTENT_CHANGE_CIPHER_SPEC,&value,1))
    {
        htls_set_error(context,HTLS_ERROR_INTERNAL);
        return HTLS_ERROR;
    }
    context->write_encrypted=true;
    context->write_sequence=0;
    context->sent_change_cipher_spec=true;
    return htls_flush(context);
}

static uint8_t htls_alert_from_error(htls_error_t error)
{
    switch(error)
    {
    case HTLS_ERROR_BAD_CERTIFICATE:
    case HTLS_ERROR_HOSTNAME_MISMATCH:
    case HTLS_ERROR_CERTIFICATE_CHAIN_TOO_LONG:
        return 42; /* bad_certificate */
    case HTLS_ERROR_CERTIFICATE_EXPIRED:
        return 45; /* certificate_expired */
    case HTLS_ERROR_UNKNOWN_CA:
        return 48; /* unknown_ca */
    case HTLS_ERROR_DECRYPT:
        return 51; /* decrypt_error */
    case HTLS_ERROR_DECODE:
    case HTLS_ERROR_HANDSHAKE_TOO_LARGE:
        return 50; /* decode_error */
    case HTLS_ERROR_RECORD_TOO_LARGE:
        return 22; /* record_overflow */
    case HTLS_ERROR_UNSUPPORTED:
    case HTLS_ERROR_NO_CIPHER:
        return 40; /* handshake_failure */
    case HTLS_ERROR_PROTOCOL:
        return 10; /* unexpected_message */
    case HTLS_ERROR_ALERT_RECEIVED:
        return 0;
    default:
        break;
    }
    return 80; /* internal_error */
}

static htls_result_t htls_send_alert(htls_context_t *context,uint8_t level,uint8_t description)
{
    uint8_t alert[2]= {level,description};
    if(!htls_record_append(context,HTLS_CONTENT_ALERT,alert,sizeof(alert)))
    {
        htls_set_error(context,HTLS_ERROR_INTERNAL);
        return HTLS_ERROR;
    }
    return htls_flush(context);
}

static void htls_try_send_fatal_alert(htls_context_t *context)
{
    if((context==NULL) || context->alert_sent || context->peer_fatal_alert)
    {
        return;
    }
    uint8_t description=htls_alert_from_error(context->error);
    if(description==0)
    {
        return;
    }
    context->alert_sent=true;
    (void)htls_send_alert(context,2,description);
}


static int htls_process_record(htls_context_t *context,uint8_t type,uint16_t version,const uint8_t *payload,size_t payload_length)
{
    if(type==HTLS_CONTENT_CHANGE_CIPHER_SPEC)
    {
        if((payload_length!=1) || (payload[0]!=1))
        {
            return htls_protocol_fail(context,HTLS_ERROR_PROTOCOL);
        }
        if(context->read_encrypted)
        {
            /*
             * 不支持重协商。
             */
            return htls_protocol_fail(context,HTLS_ERROR_PROTOCOL);
        }
        context->read_encrypted=true;
        context->read_sequence=0;
        context->peer_change_cipher_spec=true;
        return 0;
    }

    const uint8_t *data=payload;
    size_t data_length=payload_length;

    if(!htls_record_unprotect(context,type,version,payload,payload_length,&data,&data_length))
    {
        return -1;
    }
    if(data_length > context->max_record_size)
    {
        return htls_protocol_fail(context,HTLS_ERROR_RECORD_TOO_LARGE);
    }

    if(type==HTLS_CONTENT_ALERT)
    {
        if(data_length < 2)
        {
            return htls_protocol_fail(context,HTLS_ERROR_PROTOCOL);
        }
        if(data[1]==0)
        {
            context->closed=true;
            context->state=HTLS_STATE_CLOSED;
            return 0;
        }
        context->peer_fatal_alert=true;
        context->state=HTLS_STATE_ERROR;
        return htls_protocol_fail(context,HTLS_ERROR_ALERT_RECEIVED);
    }

    if(type==HTLS_CONTENT_HANDSHAKE)
    {
        if(context->state==HTLS_STATE_CONNECTED)
        {
            /*
             * 握手完成后的NewSessionTicket消息。
             */
            size_t offset=0;
            while((offset+4)<=data_length)
            {
                uint8_t handshake_type=data[offset];
                size_t handshake_length=((size_t)data[offset+1]<<16)|((size_t)data[offset+2]<<8)|data[offset+3];
                if((offset+4+handshake_length)>data_length)
                {
                    break;
                }
                if((handshake_type==HTLS_HANDSHAKE_NEW_SESSION_TICKET) && (handshake_length>=6))
                {
                    const uint8_t *ticket_data=data+offset+4;
                    uint16_t ticket_length=(uint16_t)(((uint16_t)ticket_data[4]<<8)|ticket_data[5]);
                    if((6+ticket_length)<=handshake_length
                            && (ticket_length>0)
                            && (context->config.session_cache!=NULL)
                            && (context->config.server_name!=NULL))
                    {
                        (void)htls_session_cache_update_ticket(context->config.session_cache,context->config.server_name,ticket_data+6,ticket_length);
                    }
                }
                offset+=4+handshake_length;
            }
            return 0;
        }
        if((context->handshake_length+data_length) > context->handshake_capacity)
        {
            return htls_protocol_fail(context,HTLS_ERROR_DECODE);
        }
        if(data_length > 0)
        {
            memcpy(context->handshake_buffer+context->handshake_length,data,data_length);
            context->handshake_length+=data_length;
        }
        return 0;
    }

    if(type==HTLS_CONTENT_APPLICATION_DATA)
    {
        if(context->state!=HTLS_STATE_CONNECTED)
        {
            return htls_protocol_fail(context,HTLS_ERROR_PROTOCOL);
        }
        context->application_offset=0;
        context->application_length=data_length;
        return 0;
    }

    return 0;
}

static int htls_pump(htls_context_t *context)
{
    if(context->rx_length >= 5)
    {
        size_t record_length=((size_t)context->rx_buffer[3]<<8)|context->rx_buffer[4];
        if(record_length > (context->rx_capacity-5))
        {
            return htls_protocol_fail(context,HTLS_ERROR_RECORD_TOO_LARGE);
        }
        if(context->rx_length >= (5+record_length))
        {
            uint8_t type=context->rx_buffer[0];
            uint16_t version=(uint16_t)(((uint16_t)context->rx_buffer[1]<<8)|context->rx_buffer[2]);
            int result=htls_process_record(context,type,version,context->rx_buffer+5,record_length);
            size_t consumed=5+record_length;
            if(context->rx_length > consumed)
            {
                memmove(context->rx_buffer,context->rx_buffer+consumed,context->rx_length-consumed);
            }
            context->rx_length-=consumed;
            return result;
        }
    }

    size_t space=context->rx_capacity-context->rx_length;
    if(space==0)
    {
        return htls_protocol_fail(context,HTLS_ERROR_DECODE);
    }
    int read_length=context->config.read_callback(context,context->rx_buffer+context->rx_length,space);
    if(read_length < 0)
    {
        return htls_protocol_fail(context,HTLS_ERROR_IO);
    }
    if(read_length==0)
    {
        return HTLS_WANT_READ;
    }
    if((size_t)read_length > space)
    {
        read_length=(int)space;
    }
    context->rx_length+=(size_t)read_length;
    return 0;
}
